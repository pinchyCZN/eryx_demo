#include "gl1.h"

#include "profile.h"

#include <math.h>
#include <string.h>

#include <map>
#include <vector>

namespace gl1 {

/* Deeper than GL 1.1 guarantees for projection and texture, so no push
 * the original's driver kept is dropped. */
enum { DEPTH = 32, ATTRIB_DEPTH = 16 };

struct Stack {
	GLfloat m[DEPTH][16];
	int     top;
};

struct Material {
	GLfloat ambient[4];
	GLfloat diffuse[4];
	GLfloat emission[4];
};

/* Everything glPushAttrib(GL_ALL_ATTRIB_BITS) saves that the release sets. */
struct State {
	bool     lighting, light0, colorMaterial, texture2d, fog;
	bool     depthTest, blend, cullFace, multisample, dither;
	GLenum   shadeModel, matrixMode, cmMode, polygonMode;
	GLfloat  color[4], normal[3], texcoord[2];
	Material material;
	GLfloat  sceneAmbient[4];
	GLfloat  light0Pos[4], light0Ambient[4], light0Diffuse[4];
	GLfloat  lineWidth, clearColor[4];
	GLdouble clearDepth;
	GLboolean depthMask;
	GLenum   depthFunc, blendSrc, blendDst;
	GLuint   texture;
	GLint    viewport[4];
	GLuint   listBase;
};

/* One vertex as glVertex captures it, and the batch matrix it is drawn with. */
struct Vertex {
	GLfloat pos[3], normal[3], color[4], tex[2], matrix;
};

/* Matrices one batch can carry: 32 x (mat4 + mat3) is 224 of WebGL 2's 256 uniform vectors. */
enum { BATCH_MATRICES = 32 };

/* Every uniform but the matrices: a batch holds primitives whose key is the same. */
struct Key {
	GLenum  prim;
	int     lighting, light0, cmMode, texture, cull;
	GLfloat sceneAmbient[4], lightPos[4], lightAmbient[4], lightDiffuse[4];
	GLfloat matAmbient[4], matDiffuse[4], matEmission[4];
};

static Stack               s_modelview, s_projection, s_texture;
static Stack              *s_current;
static State               s;
static State               s_attrib[ATTRIB_DEPTH];
static GLbitfield          s_attribMask[ATTRIB_DEPTH];
static int                 s_attribTop;
static GLenum              s_mode;
static bool                s_inBegin;
static std::vector<Vertex> s_verts, s_out;
static GLuint              s_program, s_vao, s_vbo;
static std::vector<Vertex> s_batch;
static Key                 s_batchKey;
static GLfloat             s_batchMvp[BATCH_MATRICES][16], s_batchNormal[BATCH_MATRICES][9];
static int                 s_batchMatrices;
static GLuint              s_programR, s_instanceVbo;
static GLint               s_uR[16];

/* One retained instance: its matrices and colour, as the RETAINED shader reads them. */
struct Instance {
	GLfloat mvp[16], nm[9], color[4];
};

/* An outlined polygon's line vertex: the vertex, and its polygon's four corners (a triangle repeats its last). */
struct OVertex {
	Vertex  v;
	GLfloat c[12];
};

/* A shape's identity: what drew it, its parameters, and the shade model it was recorded under. */
struct RetainKey {
	const void *what;
	double      a, b;
	int         c, d;
	GLenum      shade, mode;

	bool operator<(const RetainKey &o) const
	{
		if (what != o.what) {
			return what < o.what;
		}
		if (a != o.a) {
			return a < o.a;
		}
		if (b != o.b) {
			return b < o.b;
		}
		if (c != o.c) {
			return c < o.c;
		}
		if (d != o.d) {
			return d < o.d;
		}
		if (shade != o.shade) {
			return shade < o.shade;
		}
		return mode < o.mode;
	}
};

/* A recorded shape: End's output for it, in its own coordinates, on the GPU. */
struct Retained {
	bool    ok;          /* false: drawn as it is every time */
	GLenum  prim;        /* GL_TRIANGLES or GL_LINES */
	bool    outline;     /* polygons outlined under GL_LINE: culled on the GPU */
	GLuint  vbo, vao;
	GLsizei count;
	GLfloat normal[3];   /* the current normal the shape leaves */
};

static std::map<RetainKey, Retained> s_retained;
static Retained                     *s_instMesh;   /* the shape the pending instances draw */
static Key                           s_instKey;
static std::vector<Instance>         s_instances;
static RetainKey                     s_recKey;
static bool                          s_recording, s_recOk, s_recDiscard, s_recHaveKey;
static GLfloat                       s_recMv[16], s_recColor[4];
static GLenum                        s_recPrim;
static bool                          s_recOutline;
static std::vector<OVertex>          s_recOutlines;
static bool                          s_preparing;   /* RetainedPrepare: record, draw nothing */
static Key                           s_recKeyNow;
static std::vector<Vertex>           s_recVerts;

/* One call a display list holds: glBegin, glVertex3f, glEnd or glTranslatef. */
struct ListOp {
	enum { BEGIN, VERTEX, END, TRANSLATE } op;
	GLenum  mode;
	GLfloat v[3];
};

static std::vector< std::vector<ListOp> > s_lists;   /* list n at n - 1 */
static std::vector<ListOp>                *s_compiling;

static void flush(void);
static void flush_instances(void);

enum {
	U_MVP, U_NORMAL, U_LIGHTING, U_LIGHT0, U_CMMODE, U_TEXTURE, U_SAMPLER,
	U_SCENE_AMBIENT, U_LIGHT_POS, U_LIGHT_AMBIENT, U_LIGHT_DIFFUSE, U_MAT_AMBIENT,
	U_MAT_DIFFUSE, U_MAT_EMISSION, U_CULL, U_COUNT
};
static GLint s_u[U_COUNT];
static const char *const k_uniforms[U_COUNT] = {
	"u_mvp", "u_normal", "u_lighting", "u_light0", "u_cmMode", "u_texture",
	"u_sampler", "u_sceneAmbient", "u_lightPos", "u_lightAmbient", "u_lightDiffuse",
	"u_matAmbient", "u_matDiffuse", "u_matEmission", "u_cull"
};

/*
 * OURS. GL 1.x per-vertex lighting for one light at infinity, as the
 * GL specification writes it: emission + scene ambient x material
 * ambient + light ambient x material ambient + max(n . L, 0) x light
 * diffuse x material diffuse, alpha the material diffuse's, clamped.
 * n is NOT normalised (GL_NORMALIZE is never on). There is no specular
 * term: the material's specular stays GL's (0, 0, 0). With colour
 * material on, the tracked parameters are the vertex colour.
 */
static const char k_vertex[] =
    "in vec3 a_pos;\n"
    "in vec3 a_normal;\n"
    "in vec2 a_tex;\n"
    "#ifdef RETAINED\n"
    "in vec4 i_mvp0, i_mvp1, i_mvp2, i_mvp3;\n"
    "in vec3 i_nm0, i_nm1, i_nm2;\n"
    "in vec4 i_color;\n"
    "in vec4 a_c0, a_c1, a_c2;\n"
    "uniform bool u_cull;\n"
    "#define COLOR i_color\n"
    "#define MVP mat4(i_mvp0, i_mvp1, i_mvp2, i_mvp3)\n"
    "#define NM mat3(i_nm0, i_nm1, i_nm2)\n"
    "#else\n"
    "in vec4 a_color;\n"
    "in float a_matrix;\n"
    "uniform mat4 u_mvp[32];\n"
    "uniform mat3 u_normal[32];\n"
    "#define COLOR a_color\n"
    "#define MVP u_mvp[int(a_matrix)]\n"
    "#define NM u_normal[int(a_matrix)]\n"
    "#endif\n"
    "uniform bool u_lighting, u_light0;\n"
    "uniform int u_cmMode;\n"
    "uniform vec4 u_sceneAmbient, u_lightPos, u_lightAmbient, u_lightDiffuse;\n"
    "uniform vec4 u_matAmbient, u_matDiffuse, u_matEmission;\n"
    "out vec4 v_color;\n"
    "out vec2 v_tex;\n"
    "void main()\n"
    "{\n"
    "#ifdef RETAINED\n"
    "   if (u_cull) {\n"
    "       vec3 q[4];\n"
    "       vec2 p[4];\n"
    "       float area = 0.0;\n"
    "       q[0] = a_c0.xyz;\n"
    "       q[1] = vec3(a_c0.w, a_c1.xy);\n"
    "       q[2] = vec3(a_c1.zw, a_c2.x);\n"
    "       q[3] = a_c2.yzw;\n"
    "       for (int i = 0; i < 4; i++) {\n"
    "           vec4 w = MVP * vec4(q[i], 1.0);\n"
    "           p[i] = w.w != 0.0 ? w.xy / w.w : w.xy;\n"
    "       }\n"
    "       for (int i = 0; i < 4; i++) {\n"
    "           int j = (i + 1) % 4;\n"
    "           area += p[i].x * p[j].y - p[j].x * p[i].y;\n"
    "       }\n"
    "       if (!(area > 0.0)) {\n"
    "           v_color = vec4(0.0);\n"
    "           v_tex = vec2(0.0);\n"
    "           gl_PointSize = 1.0;\n"
    "           gl_Position = vec4(0.0, 0.0, 2.0, 1.0);\n"
    "           return;\n"
    "       }\n"
    "   }\n"
    "#endif\n"
    "   vec4 c = COLOR;\n"
    "   if (u_lighting) {\n"
    "       vec4 amb = (u_cmMode == 1 || u_cmMode == 3) ? COLOR : u_matAmbient;\n"
    "       vec4 dif = (u_cmMode == 2 || u_cmMode == 3) ? COLOR : u_matDiffuse;\n"
    "       c = u_matEmission + u_sceneAmbient * amb;\n"
    "       if (u_light0) {\n"
    "           vec3 n = NM * a_normal;\n"
    "           c += u_lightAmbient * amb\n"
    "              + max(dot(n, normalize(u_lightPos.xyz)), 0.0) * u_lightDiffuse * dif;\n"
    "       }\n"
    "       c.a = dif.a;\n"
    "   }\n"
    "   v_color = clamp(c, 0.0, 1.0);\n"
    "   v_tex = a_tex;\n"
    "   gl_PointSize = 1.0;\n"
    "   gl_Position = MVP * vec4(a_pos, 1.0);\n"
    "}\n";

/* OURS. GL_MODULATE: the colour times the texel. */
static const char k_fragment[] =
    "in vec4 v_color;\n"
    "in vec2 v_tex;\n"
    "uniform bool u_texture;\n"
    "uniform sampler2D u_sampler;\n"
    "out vec4 o_color;\n"
    "void main()\n"
    "{\n"
    "   o_color = u_texture ? v_color * texture(u_sampler, v_tex) : v_color;\n"
    "}\n";

#ifdef __EMSCRIPTEN__
static const char k_prelude[] = "#version 300 es\nprecision highp float;\n";
#else
static const char k_prelude[] = "#version 330 core\n";
#endif

/* OURS */
static void identity(GLfloat *m)
{
	memset(m, 0, 16 * sizeof *m);
	m[0] = m[5] = m[10] = m[15] = 1.0f;
}

/* OURS. r = a * b, column-major. */
static void mat_mult(GLfloat *r, const GLfloat *a, const GLfloat *b)
{
	GLfloat t[16];
	int     i, j;

	for (i = 0; i < 4; i++) {
		for (j = 0; j < 4; j++) {
			t[j * 4 + i] = a[0 * 4 + i] * b[j * 4 + 0] + a[1 * 4 + i] * b[j * 4 + 1] +
			               a[2 * 4 + i] * b[j * 4 + 2] + a[3 * 4 + i] * b[j * 4 + 3];
		}
	}
	memcpy(r, t, sizeof t);
}

/* OURS. top = top * m, as glMultMatrix. */
static void mult(const GLfloat *m)
{
	GLfloat *t = s_current->m[s_current->top];

	mat_mult(t, t, m);
}

/* OURS. The inverse transpose of m's upper 3 x 3, which GL turns normals by. */
static void normal_matrix(const GLfloat *m, GLfloat *out)
{
	double a = m[0], b = m[4], c = m[8];
	double d = m[1], e = m[5], f = m[9];
	double g = m[2], h = m[6], i = m[10];
	double det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);

	if (det == 0.0) {
		memset(out, 0, 9 * sizeof *out);
		return;
	}
	/* column-major: out[col * 3 + row] = cofactor(row, col) / det */
	out[0] = (GLfloat)((e * i - f * h) / det);
	out[1] = (GLfloat)(-(b * i - c * h) / det);
	out[2] = (GLfloat)((b * f - c * e) / det);
	out[3] = (GLfloat)(-(d * i - f * g) / det);
	out[4] = (GLfloat)((a * i - c * g) / det);
	out[5] = (GLfloat)(-(a * f - c * d) / det);
	out[6] = (GLfloat)((d * h - e * g) / det);
	out[7] = (GLfloat)(-(a * h - b * g) / det);
	out[8] = (GLfloat)((a * e - b * d) / det);
}

/* OURS */
static void set4(GLfloat *v, GLfloat a, GLfloat b, GLfloat c, GLfloat d)
{
	v[0] = a;
	v[1] = b;
	v[2] = c;
	v[3] = d;
}

/* OURS. Colour material: the tracked parameters take the current colour. */
static void color_material_apply(void)
{
	if (!s.colorMaterial) {
		return;
	}
	if (s.cmMode == GL_AMBIENT || s.cmMode == GL_AMBIENT_AND_DIFFUSE) {
		memcpy(s.material.ambient, s.color, sizeof s.color);
	}
	if (s.cmMode == GL_DIFFUSE || s.cmMode == GL_AMBIENT_AND_DIFFUSE) {
		memcpy(s.material.diffuse, s.color, sizeof s.color);
	}
	if (s.cmMode == GL_EMISSION) {
		memcpy(s.material.emission, s.color, sizeof s.color);
	}
}

/* OURS. A driver cap, or one only the shader reads (NULL). */
static bool *cap_field(GLenum cap, bool *driver)
{
	*driver = true;
	switch (cap) {
	case GL_DEPTH_TEST:
		return &s.depthTest;
	case GL_BLEND:
		return &s.blend;
	case GL_CULL_FACE:
		return &s.cullFace;
	case GL_DITHER:
		return &s.dither;
#ifndef __EMSCRIPTEN__
	case GL_MULTISAMPLE:
		return &s.multisample;
#endif
	}
	*driver = false;
	switch (cap) {
	case GL_LIGHTING:
		return &s.lighting;
	case GL_LIGHT0:
		return &s.light0;
	case GL_COLOR_MATERIAL:
		return &s.colorMaterial;
	case GL_TEXTURE_2D:
		return &s.texture2d;
	case GL_FOG:
		return &s.fog;
	}
	return NULL;
}

/* OURS. Every piece of the state the driver holds, from s. */
static void driver_apply(void)
{
	GLenum caps[] = { GL_DEPTH_TEST, GL_BLEND, GL_CULL_FACE, GL_DITHER
#ifndef __EMSCRIPTEN__
	                  , GL_MULTISAMPLE
#endif
					};
	size_t i;
	bool   driver;

	for (i = 0; i < sizeof caps / sizeof caps[0]; i++) {
		if (*cap_field(caps[i], &driver)) {
			glEnable(caps[i]);
		} else {
			glDisable(caps[i]);
		}
	}
	glDepthMask(s.depthMask);
	glDepthFunc(s.depthFunc);
	glBlendFunc(s.blendSrc, s.blendDst);
	glClearColor(s.clearColor[0], s.clearColor[1], s.clearColor[2], s.clearColor[3]);
	glClearDepth(s.clearDepth);
	glViewport(s.viewport[0], s.viewport[1], s.viewport[2], s.viewport[3]);
	glLineWidth(s.lineWidth);
	glBindTexture(GL_TEXTURE_2D, s.texture);
}

/* OURS. One driver cap from was to now, if it differs. */
static void driver_cap(GLenum cap, bool was, bool now)
{
	if (was != now) {
		if (now) {
			glEnable(cap);
		} else {
			glDisable(cap);
		}
	}
}

/*
 * OURS. The driver's state brought from was to s: what was batched is
 * drawn first, under was, which the driver still holds; then only what
 * differs is sent.
 */
static void driver_sync(const State &was)
{
	if (was.depthTest == s.depthTest && was.blend == s.blend && was.cullFace == s.cullFace
	    && was.dither == s.dither && was.multisample == s.multisample && was.depthMask == s.depthMask
	    && was.depthFunc == s.depthFunc && was.blendSrc == s.blendSrc && was.blendDst == s.blendDst
	    && memcmp(was.clearColor, s.clearColor, sizeof s.clearColor) == 0
	    && was.clearDepth == s.clearDepth && memcmp(was.viewport, s.viewport, sizeof s.viewport) == 0
	    && was.lineWidth == s.lineWidth && was.texture == s.texture) {
		return;
	}
	flush();
	driver_cap(GL_DEPTH_TEST, was.depthTest, s.depthTest);
	driver_cap(GL_BLEND, was.blend, s.blend);
	driver_cap(GL_CULL_FACE, was.cullFace, s.cullFace);
	driver_cap(GL_DITHER, was.dither, s.dither);
#ifndef __EMSCRIPTEN__
	driver_cap(GL_MULTISAMPLE, was.multisample, s.multisample);
#endif
	if (was.depthMask != s.depthMask) {
		glDepthMask(s.depthMask);
	}
	if (was.depthFunc != s.depthFunc) {
		glDepthFunc(s.depthFunc);
	}
	if (was.blendSrc != s.blendSrc || was.blendDst != s.blendDst) {
		glBlendFunc(s.blendSrc, s.blendDst);
	}
	if (memcmp(was.clearColor, s.clearColor, sizeof s.clearColor) != 0) {
		glClearColor(s.clearColor[0], s.clearColor[1], s.clearColor[2], s.clearColor[3]);
	}
	if (was.clearDepth != s.clearDepth) {
		glClearDepth(s.clearDepth);
	}
	if (memcmp(was.viewport, s.viewport, sizeof s.viewport) != 0) {
		glViewport(s.viewport[0], s.viewport[1], s.viewport[2], s.viewport[3]);
	}
	if (was.lineWidth != s.lineWidth) {
		glLineWidth(s.lineWidth);
	}
	if (was.texture != s.texture) {
		glBindTexture(GL_TEXTURE_2D, s.texture);
	}
}

/* OURS */
static GLuint shader(GLenum type, const char *defines, const char *body)
{
	const GLchar *src[3] = { k_prelude, defines, body };
	GLuint        sh = glCreateShader(type);
	GLint         ok = 0;

	glShaderSource(sh, 3, src, NULL);
	glCompileShader(sh);
	glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		glDeleteShader(sh);
		return 0;
	}
	return sh;
}

/* OURS. A program from k_vertex and k_fragment with the defines given, attributes bound. */
static GLuint program_link(const char *defines)
{
	static const char *const names[] = {
		"a_pos", "a_normal", "a_color", "a_tex", "a_matrix", "i_mvp0", "i_mvp1", "i_mvp2",
		"i_mvp3", "i_nm0", "i_nm1", "i_nm2", "i_color", "a_c0", "a_c1", "a_c2"
	};
	GLuint vs = shader(GL_VERTEX_SHADER, defines, k_vertex);
	GLuint fs = shader(GL_FRAGMENT_SHADER, defines, k_fragment);
	GLuint p;
	GLint  ok = 0;
	int    i;

	if (vs == 0 || fs == 0) {
		return 0;
	}
	p = glCreateProgram();
	glAttachShader(p, vs);
	glAttachShader(p, fs);
	for (i = 0; i < 16; i++) {
		glBindAttribLocation(p, (GLuint)i, names[i]);
	}
	glLinkProgram(p);
	glGetProgramiv(p, GL_LINK_STATUS, &ok);
	glDeleteShader(vs);
	glDeleteShader(fs);
	return ok ? p : 0;
}

/*
 * OURS. The two programs: the immediate one, attributes 0 - 4, and the
 * retained one, whose matrices and colour are per instance at 5 - 12.
 */
static bool program_make(void)
{
	int i;

	s_program = program_link("");
	s_programR = program_link("#define RETAINED\n");
	if (s_program == 0 || s_programR == 0) {
		return false;
	}
	for (i = 0; i < U_COUNT; i++) {
		s_u[i] = glGetUniformLocation(s_program, k_uniforms[i]);
		s_uR[i] = glGetUniformLocation(s_programR, k_uniforms[i]);
	}
	glGenVertexArrays(1, &s_vao);
	glBindVertexArray(s_vao);
	glGenBuffers(1, &s_vbo);
	glBindBuffer(GL_ARRAY_BUFFER, s_vbo);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, pos));
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, normal));
	glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, color));
	glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, tex));
	glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, matrix));
	for (i = 0; i < 5; i++) {
		glEnableVertexAttribArray((GLuint)i);
	}
	glGenBuffers(1, &s_instanceVbo);
	return true;
}

/* OURS. A fresh context's state, as GL 1.1 defines it. */
bool Reset(void)
{
	s_modelview.top = s_projection.top = s_texture.top = 0;
	identity(s_modelview.m[0]);
	identity(s_projection.m[0]);
	identity(s_texture.m[0]);
	s_current = &s_modelview;
	s_attribTop = 0;
	s_inBegin = false;
	s_lists.clear();
	s_compiling = NULL;
	s_batch.clear();
	s_batchMatrices = 0;
	memset(&s, 0, sizeof s);
	s.dither = true;
#ifndef __EMSCRIPTEN__
	s.multisample = true;
#endif
	s.shadeModel = GL_SMOOTH;
	s.matrixMode = GL_MODELVIEW;
	s.cmMode = GL_AMBIENT_AND_DIFFUSE;
	s.polygonMode = GL_FILL;
	set4(s.color, 1.0f, 1.0f, 1.0f, 1.0f);
	s.normal[2] = 1.0f;
	set4(s.material.ambient, 0.2f, 0.2f, 0.2f, 1.0f);
	set4(s.material.diffuse, 0.8f, 0.8f, 0.8f, 1.0f);
	set4(s.material.emission, 0.0f, 0.0f, 0.0f, 1.0f);
	set4(s.sceneAmbient, 0.2f, 0.2f, 0.2f, 1.0f);
	set4(s.light0Pos, 0.0f, 0.0f, 1.0f, 0.0f);
	set4(s.light0Ambient, 0.0f, 0.0f, 0.0f, 1.0f);
	set4(s.light0Diffuse, 1.0f, 1.0f, 1.0f, 1.0f);
	s.lineWidth = 1.0f;
	s.clearDepth = 1.0;
	s.depthMask = GL_TRUE;
	s.depthFunc = GL_LESS;
	s.blendSrc = GL_ONE;
	s.blendDst = GL_ZERO;
	glGetIntegerv(GL_VIEWPORT, s.viewport);
	driver_apply();
	return s_program != 0 || program_make();
}

/* OURS. Names range lists from the next free one; a fresh context's first is 1. */
GLuint GenLists(GLsizei range)
{
	GLuint first = (GLuint)s_lists.size() + 1;

	s_lists.resize(s_lists.size() + (size_t)range);
	return first;
}

/*
 * OURS. GL_COMPILE only, and only glBegin, glVertex3f, glEnd and
 * glTranslatef are recorded - what the font's lists hold; any other
 * call made while compiling acts at once.
 */
void NewList(GLuint list, GLenum mode)
{
	(void)mode;
	if (list >= 1 && list <= s_lists.size()) {
		s_compiling = &s_lists[list - 1];
		s_compiling->clear();
	}
}

/* OURS */
void EndList(void)
{
	s_compiling = NULL;
}

/* OURS. Replays the list's calls; a name with no list does nothing, as in GL. */
void CallList(GLuint list)
{
	size_t i;

	if (s_compiling != NULL || list < 1 || list > s_lists.size()) {
		return;
	}
	const std::vector<ListOp> &l = s_lists[list - 1];

	for (i = 0; i < l.size(); i++) {
		switch (l[i].op) {
		case ListOp::BEGIN:     Begin(l[i].mode); break;
		case ListOp::VERTEX:    Vertex3f(l[i].v[0], l[i].v[1], l[i].v[2]); break;
		case ListOp::END:       End(); break;
		case ListOp::TRANSLATE: Translatef(l[i].v[0], l[i].v[1], l[i].v[2]); break;
		}
	}
}

/* OURS. Kept, and saved by GL_LIST_BIT; glCallList does not apply it (glCallLists would). */
void ListBase(GLuint base)
{
	s.listBase = base;
}

/*
 * OURS. Enabling colour material applies the current colour at once. A
 * cap the driver holds flushes what is batched when it changes; one only
 * the shader reads is in each batch's key, so it needs none.
 */
void Enable(GLenum cap)
{
	bool  driver;
	bool *f = cap_field(cap, &driver);

	if (f == NULL) {
		return;
	}
	if (driver && !*f) {
		flush();
		glEnable(cap);
	}
	*f = true;
	if (cap == GL_COLOR_MATERIAL) {
		color_material_apply();
	}
}

/* OURS */
void Disable(GLenum cap)
{
	bool  driver;
	bool *f = cap_field(cap, &driver);

	if (f == NULL) {
		return;
	}
	if (driver && *f) {
		flush();
		glDisable(cap);
	}
	*f = false;
}

/* OURS */
bool IsEnabled(GLenum cap)
{
	bool  driver;
	bool *f = cap_field(cap, &driver);

	return f != NULL && *f;
}

/* OURS. GL_FLAT takes each primitive's provoking vertex's colour. */
void ShadeModel(GLenum mode)
{
	s.shadeModel = mode;
}

/* OURS. GL_PERSPECTIVE_CORRECTION_HINT has no core counterpart; a 3.3
 * rasteriser is always perspective-correct, which GL_NICEST asks for. */
void Hint(GLenum target, GLenum mode)
{
	(void)target;
	(void)mode;
}

/* OURS */
void ClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a)
{
	if (s.clearColor[0] == r && s.clearColor[1] == g && s.clearColor[2] == b && s.clearColor[3] == a) {
		return;
	}
	set4(s.clearColor, r, g, b, a);
	glClearColor(r, g, b, a);
}

/* OURS */
void ClearDepth(GLdouble depth)
{
	if (s.clearDepth == depth) {
		return;
	}
	s.clearDepth = depth;
	glClearDepth(depth);
}

/* OURS */
void Clear(GLbitfield mask)
{
	flush();
	glClear(mask);
}

/* OURS */
void DepthFunc(GLenum func)
{
	if (s.depthFunc == func) {
		return;
	}
	flush();
	s.depthFunc = func;
	glDepthFunc(func);
}

/* OURS */
void DepthMask(GLboolean flag)
{
	if (s.depthMask == flag) {
		return;
	}
	flush();
	s.depthMask = flag;
	glDepthMask(flag);
}

/* OURS */
void BlendFunc(GLenum sfactor, GLenum dfactor)
{
	if (s.blendSrc == sfactor && s.blendDst == dfactor) {
		return;
	}
	flush();
	s.blendSrc = sfactor;
	s.blendDst = dfactor;
	glBlendFunc(sfactor, dfactor);
}

/* OURS */
void Viewport(GLint x, GLint y, GLsizei w, GLsizei h)
{
	if (s.viewport[0] == x && s.viewport[1] == y && s.viewport[2] == w && s.viewport[3] == h) {
		return;
	}
	flush();
	s.viewport[0] = x;
	s.viewport[1] = y;
	s.viewport[2] = w;
	s.viewport[3] = h;
	glViewport(x, y, w, h);
}

/* OURS. Only GL_FRONT_AND_BACK is called; End draws GL_LINE itself. */
void PolygonMode(GLenum face, GLenum mode)
{
	(void)face;
	s.polygonMode = mode;
}

/* OURS. [open] the browser has no line wider than 1. */
void LineWidth(GLfloat width)
{
	if (s.lineWidth == width) {
		return;
	}
	flush();
	s.lineWidth = width;
	glLineWidth(width);
}

/* OURS */
void BindTexture(GLenum target, GLuint texture)
{
	if (s.texture == texture) {
		return;
	}
	flush();
	s.texture = texture;
	glBindTexture(target, texture);
}

/* OURS. The two masks the release pushes: GL_ALL_ATTRIB_BITS and GL_LIST_BIT. */
void PushAttrib(GLbitfield mask)
{
	if (s_attribTop < ATTRIB_DEPTH) {
		s_attrib[s_attribTop] = s;
		s_attribMask[s_attribTop] = mask;
		s_attribTop++;
	}
}

/* OURS */
void PopAttrib(void)
{
	State was = s;

	if (s_attribTop == 0) {
		return;
	}
	s_attribTop--;
	if (s_attribMask[s_attribTop] == GL_LIST_BIT) {
		s.listBase = s_attrib[s_attribTop].listBase;
		return;
	}
	s = s_attrib[s_attribTop];
	MatrixMode(s.matrixMode);
	driver_sync(was);
}

/* OURS */
void Flush(void)
{
	flush();
	glFlush();
}

/* OURS */
void MatrixMode(GLenum mode)
{
	s.matrixMode = mode;
	s_current = mode == GL_PROJECTION ? &s_projection : mode == GL_TEXTURE ? &s_texture
	                                                                       : &s_modelview;
}

/* OURS */
void LoadIdentity(void)
{
	identity(s_current->m[s_current->top]);
}

/* OURS */
void LoadMatrixf(const GLfloat *m)
{
	memcpy(s_current->m[s_current->top], m, 16 * sizeof *m);
}

/* OURS */
void MultMatrixf(const GLfloat *m)
{
	mult(m);
}

/* OURS. Rounded to float on the way in, as a float-matrix driver does. */
void MultMatrixd(const GLdouble *m)
{
	GLfloat f[16];
	int     i;

	for (i = 0; i < 16; i++) {
		f[i] = (GLfloat)m[i];
	}
	mult(f);
}

/* OURS. An overflow is ignored, as GL ignores the call with GL_STACK_OVERFLOW. */
void PushMatrix(void)
{
	if (s_current->top + 1 < DEPTH) {
		memcpy(s_current->m[s_current->top + 1], s_current->m[s_current->top],
		       16 * sizeof(GLfloat));
		s_current->top++;
	}
}

/* OURS */
void PopMatrix(void)
{
	if (s_current->top > 0) {
		s_current->top--;
	}
}

/* OURS */
void Translatef(GLfloat x, GLfloat y, GLfloat z)
{
	GLfloat m[16];

	if (s_compiling != NULL) {
		ListOp o = { ListOp::TRANSLATE, 0, { x, y, z } };

		s_compiling->push_back(o);
		return;
	}
	identity(m);
	m[12] = x;
	m[13] = y;
	m[14] = z;
	mult(m);
}

/* OURS */
void Translated(GLdouble x, GLdouble y, GLdouble z)
{
	Translatef((GLfloat)x, (GLfloat)y, (GLfloat)z);
}

/* OURS. The glRotate matrix of the GL 1.1 specification, axis normalised. */
void Rotatef(GLfloat angle, GLfloat x, GLfloat y, GLfloat z)
{
	GLfloat m[16];
	GLfloat len = (GLfloat)sqrt(x * x + y * y + z * z);
	GLfloat a = angle * (GLfloat)(3.14159265358979323846 / 180.0);
	GLfloat c = (GLfloat)cos(a), sn = (GLfloat)sin(a), t = 1.0f - c;

	if (len == 0.0f) {
		return;
	}
	x /= len;
	y /= len;
	z /= len;
	identity(m);
	m[0] = x * x * t + c;
	m[1] = y * x * t + z * sn;
	m[2] = x * z * t - y * sn;
	m[4] = x * y * t - z * sn;
	m[5] = y * y * t + c;
	m[6] = y * z * t + x * sn;
	m[8] = x * z * t + y * sn;
	m[9] = y * z * t - x * sn;
	m[10] = z * z * t + c;
	mult(m);
}

/* OURS */
void Scalef(GLfloat x, GLfloat y, GLfloat z)
{
	GLfloat m[16];

	identity(m);
	m[0] = x;
	m[5] = y;
	m[10] = z;
	mult(m);
}

/*
 * OURS. The viewer: camera mode's world camera and lens, which LookAt
 * and Ortho apply to the scene's camera and projection (SetViewer).
 */
static struct {
	bool   on, perspective, adopt;
	int    rig;
	double eye[3], yaw, pitch, zoom, focus;
	double rigYaw, rigPitch;   /* the last frame's rig, its look in degrees */
} s_viewer;

/* How far behind the viewer's eye the perspective lens looks from: the ortho box also shows what is behind it. */
static const double VIEWER_BACK = 30.0;

/*
 * OURS. Camera mode on or off. A camera in the world: its eye, its yaw
 * about the world's vertical (0 looks along -z, positive turns right
 * towards +x) and its pitch (up), in degrees - no roll, so the horizon
 * stays level. The lens is the demo's ortho box or a perspective one;
 * zoom narrows it; focus is the distance from the scene camera's eye to
 * what it looks at, where the perspective lens frames what the box
 * frames. adopt has the next scene camera taken as the viewer's pose
 * (ViewerPose). A rig other than VIEWER_FREE makes the pose relative to
 * a camera moving with the demo's (ViewerRig): eye an offset along the
 * rig's right, the world's up and the rig's level forward, yaw and pitch
 * added to the rig's own.
 */
void SetViewer(bool on, bool perspective, int rig, const double *eye, double yaw, double pitch,
               double zoom, double focus, bool adopt)
{
	s_viewer.rig = rig;
	if (adopt) {
		s_viewer.adopt = true;
	}
	if (s_viewer.adopt) {
		s_viewer.on = on;
		s_viewer.perspective = perspective;
		s_viewer.zoom = zoom;
		s_viewer.focus = focus;
		return;
	}
	s_viewer.on = on;
	s_viewer.perspective = perspective;
	s_viewer.eye[0] = eye[0];
	s_viewer.eye[1] = eye[1];
	s_viewer.eye[2] = eye[2];
	s_viewer.yaw = yaw;
	s_viewer.pitch = pitch;
	s_viewer.zoom = zoom;
	s_viewer.focus = focus;
}

/* OURS. The yaw and pitch, in degrees, of the rig the last frame was seen from. */
void ViewerRig(double *yaw, double *pitch)
{
	*yaw = s_viewer.rigYaw;
	*pitch = s_viewer.rigPitch;
}

/* OURS. The viewer's pose; false while an adopt is still waiting for the scene camera. */
bool ViewerPose(double *eye, double *yaw, double *pitch)
{
	if (s_viewer.adopt) {
		return false;
	}
	eye[0] = s_viewer.eye[0];
	eye[1] = s_viewer.eye[1];
	eye[2] = s_viewer.eye[2];
	*yaw = s_viewer.yaw;
	*pitch = s_viewer.pitch;
	return true;
}

/*
 * OURS. The scene's projection under camera mode. Ortho: the box
 * narrowed by the zoom about its centre. Perspective: the frustum that
 * frames the box at the focus distance, seen from VIEWER_BACK further
 * back.
 */
static void viewer_projection(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f)
{
	double   cx = (l + r) / 2.0, cy = (b + t) / 2.0, hx = (r - l) / 2.0, hy = (t - b) / 2.0;
	double   z = s_viewer.zoom;
	GLdouble m[16];

	memset(m, 0, sizeof m);
	if (s_viewer.perspective) {
		double zn = 0.5, zf = 2000.0, sc = zn / ((s_viewer.focus + VIEWER_BACK) * z);
		double fl = (cx - hx) * sc, fr = (cx + hx) * sc, fb = (cy - hy) * sc, ft = (cy + hy) * sc;

		m[0] = 2.0 * zn / (fr - fl);
		m[5] = 2.0 * zn / (ft - fb);
		m[8] = (fr + fl) / (fr - fl);
		m[9] = (ft + fb) / (ft - fb);
		m[10] = -(zf + zn) / (zf - zn);
		m[11] = -1.0;
		m[14] = -2.0 * zf * zn / (zf - zn);
	} else {
		m[0] = z / hx;
		m[5] = z / hy;
		m[10] = -2.0 / (f - n);
		m[12] = -cx * z / hx;
		m[13] = -cy * z / hy;
		m[14] = -(f + n) / (f - n);
		m[15] = 1.0;
	}
	MultMatrixd(m);
}

/*
 * OURS. The glOrtho matrix of the GL 1.1 specification; in camera mode
 * the viewer's projection instead (viewer_projection).
 */
void Ortho(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f)
{
	GLdouble m[16];

	if (s_viewer.on && s.matrixMode == GL_PROJECTION) {
		viewer_projection(l, r, b, t, n, f);
		return;
	}
	memset(m, 0, sizeof m);
	m[0] = 2.0 / (r - l);
	m[5] = 2.0 / (t - b);
	m[10] = -2.0 / (f - n);
	m[12] = -(r + l) / (r - l);
	m[13] = -(t + b) / (t - b);
	m[14] = -(f + n) / (f - n);
	m[15] = 1.0;
	MultMatrixd(m);
}

/* OURS. GL_MODELVIEW_MATRIX and GL_PROJECTION_MATRIX. */
void GetFloatv(GLenum pname, GLfloat *out)
{
	const GLfloat *m = pname == GL_PROJECTION_MATRIX ? Projection() : Modelview();

	memcpy(out, m, 16 * sizeof *m);
}

/*
 * OURS. GL_LIGHT0's position, through the modelview current now, as GL
 * stores it in eye coordinates. The release sets nothing else of it.
 */
void Lightfv(GLenum light, GLenum pname, const GLfloat *p)
{
	const GLfloat *m = Modelview();
	int            i;

	if (light != GL_LIGHT0 || pname != GL_POSITION) {
		return;
	}
	for (i = 0; i < 4; i++) {
		s.light0Pos[i] = m[0 * 4 + i] * p[0] + m[1 * 4 + i] * p[1] + m[2 * 4 + i] * p[2] +
		                 m[3 * 4 + i] * p[3];
	}
}

/* OURS. GL_LIGHT_MODEL_AMBIENT. */
void LightModelfv(GLenum pname, const GLfloat *p)
{
	if (pname == GL_LIGHT_MODEL_AMBIENT) {
		memcpy(s.sceneAmbient, p, sizeof s.sceneAmbient);
	}
}

/* OURS. With colour material on, the newly tracked parameter takes the current colour at once. */
void ColorMaterial(GLenum face, GLenum mode)
{
	(void)face;
	s.cmMode = mode;
	color_material_apply();
}

/* OURS */
void Begin(GLenum mode)
{
	if (s_compiling != NULL) {
		ListOp o = { ListOp::BEGIN, mode, { 0.0f, 0.0f, 0.0f } };

		s_compiling->push_back(o);
		return;
	}
	s_mode = mode;
	s_inBegin = true;
	s_verts.clear();
}

/* OURS. A vertex takes the current normal, colour and texture coordinate. */
void Vertex3f(GLfloat x, GLfloat y, GLfloat z)
{
	Vertex v;

	if (s_compiling != NULL) {
		ListOp o = { ListOp::VERTEX, 0, { x, y, z } };

		s_compiling->push_back(o);
		return;
	}
	if (!s_inBegin) {
		return;
	}
	Profile::count[Profile::VERTICES]++;
	v.pos[0] = x;
	v.pos[1] = y;
	v.pos[2] = z;
	memcpy(v.normal, s.normal, sizeof v.normal);
	memcpy(v.color, s.color, sizeof v.color);
	memcpy(v.tex, s.texcoord, sizeof v.tex);
	s_verts.push_back(v);
}

/* OURS */
void Vertex3fv(const GLfloat *v)
{
	Vertex3f(v[0], v[1], v[2]);
}

/* OURS */
void Normal3f(GLfloat x, GLfloat y, GLfloat z)
{
	s.normal[0] = x;
	s.normal[1] = y;
	s.normal[2] = z;
}

/* OURS */
void Normal3fv(const GLfloat *n)
{
	Normal3f(n[0], n[1], n[2]);
}

/* OURS */
void Color3f(GLfloat r, GLfloat g, GLfloat b)
{
	Color4f(r, g, b, 1.0f);
}

/* OURS. Unclamped, as GL keeps it: the release's negative colours are ambients. */
void Color4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a)
{
	set4(s.color, r, g, b, a);
	color_material_apply();
}

/* OURS */
void TexCoord2f(GLfloat st, GLfloat t)
{
	s.texcoord[0] = st;
	s.texcoord[1] = t;
}

/* OURS */
static void poly(std::vector<int> &idx, std::vector<int> &size, std::vector<int> &prov,
                 const int *p, int n, int provoking)
{
	idx.insert(idx.end(), p, p + n);
	size.push_back(n);
	prov.push_back(provoking);
}

/*
 * OURS. What glBegin's vertices make, as GL orders them, with each
 * one's provoking vertex (the GL 2.1 specification's table 2.12).
 * triangles false: the polygons GL_LINE outlines. triangles true: the
 * triangles a fill draws, split as the driver splits them: every quad
 * and polygon as a fan from its first vertex - a quad (0, 1, 2)
 * (0, 2, 3), a quad strip's quad 2i, 2i+1, 2i+3, 2i+2 likewise [observed,
 * tools gl1test against the driver: the split shows wherever a quad's
 * colours or texture coordinates are not planar].
 */
static void primitives(bool triangles, std::vector<int> &idx, std::vector<int> &size,
                       std::vector<int> &prov)
{
	int n = (int)s_verts.size();
	int i;

	switch (s_mode) {
	case GL_TRIANGLES:
		for (i = 0; i + 2 < n; i += 3) {
			int p[3] = { i, i + 1, i + 2 };

			poly(idx, size, prov, p, 3, i + 2);
		}
		break;
	case GL_TRIANGLE_STRIP:
		for (i = 0; i + 2 < n; i++) {
			int p[3] = { (i & 1) ? i + 1 : i, (i & 1) ? i : i + 1, i + 2 };

			poly(idx, size, prov, p, 3, i + 2);
		}
		break;
	case GL_TRIANGLE_FAN:
		for (i = 1; i + 1 < n; i++) {
			int p[3] = { 0, i, i + 1 };

			poly(idx, size, prov, p, 3, i + 1);
		}
		break;
	case GL_QUADS:
		for (i = 0; i + 3 < n; i += 4) {
			int q[4] = { i, i + 1, i + 2, i + 3 };
			int t[6] = { i, i + 1, i + 2, i, i + 2, i + 3 };

			if (triangles) {
				poly(idx, size, prov, t, 3, i + 3);
				poly(idx, size, prov, t + 3, 3, i + 3);
			} else {
				poly(idx, size, prov, q, 4, i + 3);
			}
		}
		break;
	case GL_QUAD_STRIP:
		for (i = 0; i + 3 < n; i += 2) {
			int q[4] = { i, i + 1, i + 3, i + 2 };
			int t[6] = { i, i + 1, i + 3, i, i + 3, i + 2 };

			if (triangles) {
				poly(idx, size, prov, t, 3, i + 3);
				poly(idx, size, prov, t + 3, 3, i + 3);
			} else {
				poly(idx, size, prov, q, 4, i + 3);
			}
		}
		break;
	case GL_POLYGON:
		if (n < 3) {
			break;
		}
		if (triangles) {
			for (i = 1; i + 1 < n; i++) {
				int p[3] = { 0, i, i + 1 };

				poly(idx, size, prov, p, 3, 0);
			}
		} else {
			static std::vector<int> all;

			all.clear();
			for (i = 0; i < n; i++) {
				all.push_back(i);
			}
			poly(idx, size, prov, &all[0], n, 0);
		}
		break;
	}
}

/* OURS. Window-space winding of a polygon: true when counter-clockwise, GL's front. */
static bool front_facing(const int *p, int k)
{
	GLfloat mvp[16];
	double  area = 0.0, x[64], y[64];
	int     i;

	mat_mult(mvp, Projection(), Modelview());
	for (i = 0; i < k && i < 64; i++) {
		const GLfloat *v = s_verts[(size_t)p[i]].pos;
		double         cx = mvp[0] * v[0] + mvp[4] * v[1] + mvp[8] * v[2] + mvp[12];
		double         cy = mvp[1] * v[0] + mvp[5] * v[1] + mvp[9] * v[2] + mvp[13];
		double         cw = mvp[3] * v[0] + mvp[7] * v[1] + mvp[11] * v[2] + mvp[15];

		x[i] = cw != 0.0 ? cx / cw : cx;
		y[i] = cw != 0.0 ? cy / cw : cy;
	}
	for (i = 0; i < k && i < 64; i++) {
		int j = (i + 1) % k;

		area += x[i] * y[j] - x[j] * y[i];
	}
	return area > 0.0;
}

/*
 * OURS. v as drawn: with GL_FLAT it takes its primitive's provoking
 * vertex's normal and colour - with one light at infinity and no
 * specular term they light to that vertex's colour wherever v is.
 */
static void emit(const Vertex &v, const Vertex &prov, bool flat)
{
	Vertex e = v;

	if (flat) {
		memcpy(e.normal, prov.normal, sizeof prov.normal);
		memcpy(e.color, prov.color, sizeof prov.color);
	}
	s_out.push_back(e);
}

/* OURS. Every uniform but the matrices, from the state now. */
static void key_now(Key &k, GLenum prim)
{
	memset(&k, 0, sizeof k);
	k.prim = prim;
	k.lighting = s.lighting;
	k.light0 = s.light0;
	if (s.colorMaterial) {
		k.cmMode = s.cmMode == GL_AMBIENT ? 1 : s.cmMode == GL_DIFFUSE ? 2
		         : s.cmMode == GL_AMBIENT_AND_DIFFUSE ? 3 : 0;
	}
	k.texture = s.texture2d && s.texture != 0;
	k.cull = s.cullFace;
	memcpy(k.sceneAmbient, s.sceneAmbient, sizeof k.sceneAmbient);
	memcpy(k.lightPos, s.light0Pos, sizeof k.lightPos);
	memcpy(k.lightAmbient, s.light0Ambient, sizeof k.lightAmbient);
	memcpy(k.lightDiffuse, s.light0Diffuse, sizeof k.lightDiffuse);
	memcpy(k.matAmbient, s.material.ambient, sizeof k.matAmbient);
	memcpy(k.matDiffuse, s.material.diffuse, sizeof k.matDiffuse);
	memcpy(k.matEmission, s.material.emission, sizeof k.matEmission);
	if (k.cmMode == 1 || k.cmMode == 3) {
		memset(k.matAmbient, 0, sizeof k.matAmbient);
	}
	if (k.cmMode == 2 || k.cmMode == 3) {
		memset(k.matDiffuse, 0, sizeof k.matDiffuse);
	}
	if (!k.lighting) {
		k.light0 = 0;
		k.cmMode = 0;
		memset(k.sceneAmbient, 0, sizeof k.sceneAmbient * 7);
	} else if (!k.light0) {
		memset(k.lightPos, 0, sizeof k.lightPos * 3);
	}
}

/*
 * OURS. Draws the batch: the primitives since the last flush whose
 * uniforms match, each vertex naming its matrix. The driver state they
 * share is the driver's now - every call that changes it flushes first.
 */
static void flush(void)
{
	const Key &k = s_batchKey;

	flush_instances();
	if (s_batch.empty()) {
		return;
	}
	Profile::Scope scope(Profile::FLUSH);

	Profile::count[Profile::DRAWS]++;
	Profile::count[Profile::DRAWN] += (unsigned long)s_batch.size();
	glUseProgram(s_program);
	glUniformMatrix4fv(s_u[U_MVP], s_batchMatrices, GL_FALSE, &s_batchMvp[0][0]);
	glUniformMatrix3fv(s_u[U_NORMAL], s_batchMatrices, GL_FALSE, &s_batchNormal[0][0]);
	glUniform1i(s_u[U_LIGHTING], k.lighting);
	glUniform1i(s_u[U_LIGHT0], k.light0);
	glUniform1i(s_u[U_CMMODE], k.cmMode);
	glUniform1i(s_u[U_TEXTURE], k.texture);
	glUniform1i(s_u[U_SAMPLER], 0);
	glUniform4fv(s_u[U_SCENE_AMBIENT], 1, k.sceneAmbient);
	glUniform4fv(s_u[U_LIGHT_POS], 1, k.lightPos);
	glUniform4fv(s_u[U_LIGHT_AMBIENT], 1, k.lightAmbient);
	glUniform4fv(s_u[U_LIGHT_DIFFUSE], 1, k.lightDiffuse);
	glUniform4fv(s_u[U_MAT_AMBIENT], 1, k.matAmbient);
	glUniform4fv(s_u[U_MAT_DIFFUSE], 1, k.matDiffuse);
	glUniform4fv(s_u[U_MAT_EMISSION], 1, k.matEmission);
	glBindVertexArray(s_vao);
	glBindBuffer(GL_ARRAY_BUFFER, s_vbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(s_batch.size() * sizeof(Vertex)), &s_batch[0],
	             GL_STREAM_DRAW);
	glDrawArrays(k.prim, 0, (GLsizei)s_batch.size());
	s_batch.clear();
	s_batchMatrices = 0;
}

/*
 * OURS. The pending instances, as one instanced draw of their shape
 * under their key: the RETAINED program, the shape's vertices, and the
 * instances' matrices and colours streamed beside them.
 */
static void flush_instances(void)
{
	const Key &k = s_instKey;

	if (s_instances.empty()) {
		return;
	}
	Profile::Scope scope(Profile::FLUSH);

	Profile::count[Profile::DRAWS]++;
	Profile::count[Profile::DRAWN] += (unsigned long)s_instMesh->count * (unsigned long)s_instances.size();
	glUseProgram(s_programR);
	glUniform1i(s_uR[U_LIGHTING], k.lighting);
	glUniform1i(s_uR[U_LIGHT0], k.light0);
	glUniform1i(s_uR[U_CMMODE], k.cmMode);
	glUniform1i(s_uR[U_TEXTURE], k.texture);
	glUniform1i(s_uR[U_SAMPLER], 0);
	glUniform4fv(s_uR[U_SCENE_AMBIENT], 1, k.sceneAmbient);
	glUniform4fv(s_uR[U_LIGHT_POS], 1, k.lightPos);
	glUniform4fv(s_uR[U_LIGHT_AMBIENT], 1, k.lightAmbient);
	glUniform4fv(s_uR[U_LIGHT_DIFFUSE], 1, k.lightDiffuse);
	glUniform4fv(s_uR[U_MAT_AMBIENT], 1, k.matAmbient);
	glUniform4fv(s_uR[U_MAT_DIFFUSE], 1, k.matDiffuse);
	glUniform4fv(s_uR[U_MAT_EMISSION], 1, k.matEmission);
	glUniform1i(s_uR[U_CULL], s_instMesh->outline && k.cull);
	glBindVertexArray(s_instMesh->vao);
	glBindBuffer(GL_ARRAY_BUFFER, s_instanceVbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(s_instances.size() * sizeof(Instance)), &s_instances[0],
	             GL_STREAM_DRAW);
	glDrawArraysInstanced(s_instMesh->prim, 0, s_instMesh->count, (GLsizei)s_instances.size());
	s_instances.clear();
}

/*
 * OURS. End's output while a shape is recorded. The recording holds
 * only if the shape is the same every time it is drawn: one primitive
 * and one key throughout, no matrix change inside, every vertex in the
 * colour current at its start, no texture. Polygons outlined under
 * GL_LINE depend on the matrices - their culling - so they discard the
 * recording without keeping it.
 */
static void record(GLenum prim, bool lineOutlines)
{
	Key    k;
	size_t i;

	if (s_recDiscard || !s_recOk || lineOutlines) {
		return;
	}
	if (s_recOutline) {
		s_recOk = false;
		return;
	}
	key_now(k, prim);
	if (s_recHaveKey && (prim != s_recPrim || memcmp(&k, &s_recKeyNow, sizeof k) != 0)) {
		s_recOk = false;
	}
	if (k.texture || memcmp(Modelview(), s_recMv, sizeof s_recMv) != 0) {
		s_recOk = false;
	}
	for (i = 0; i < s_out.size() && s_recOk; i++) {
		if (memcmp(s_out[i].color, s_recColor, sizeof s_recColor) != 0) {
			s_recOk = false;
		}
	}
	if (!s_recOk) {
		return;
	}
	s_recHaveKey = true;
	s_recPrim = prim;
	s_recKeyNow = k;
	s_recVerts.insert(s_recVerts.end(), s_out.begin(), s_out.end());
}

/*
 * OURS. A recording's polygons outlined under GL_LINE: every polygon's
 * edges, culled or not, each line vertex carrying its polygon's corners
 * for the GPU to cull by, as End would have by front_facing. Up to four
 * corners; a polygon with more makes the shape one drawn as it is.
 */
static void record_outlines(const std::vector<int> &idx, const std::vector<int> &size,
                            const std::vector<int> &provs, bool flat)
{
	Key    k;
	size_t i, at = 0;
	int    j, n;

	if (s_recDiscard || !s_recOk) {
		return;
	}
	key_now(k, GL_LINES);
	if ((s_recHaveKey && (!s_recOutline || memcmp(&k, &s_recKeyNow, sizeof k) != 0)) || k.texture
	    || memcmp(Modelview(), s_recMv, sizeof s_recMv) != 0) {
		s_recOk = false;
		return;
	}
	s_recHaveKey = true;
	s_recOutline = true;
	s_recPrim = GL_LINES;
	s_recKeyNow = k;
	for (i = 0; i < size.size(); i++) {
		const int    *p = &idx[at];
		const Vertex &prov = s_verts[(size_t)provs[i]];
		OVertex       o;

		n = size[i];
		at += (size_t)n;
		if (n > 4) {
			s_recOk = false;
			return;
		}
		for (j = 0; j < 4; j++) {
			memcpy(&o.c[j * 3], s_verts[(size_t)p[j < n ? j : n - 1]].pos, 3 * sizeof(GLfloat));
		}
		for (j = 0; j < n; j++) {
			int e[2] = { p[j], p[(j + 1) % n] };
			int m;

			for (m = 0; m < 2; m++) {
				o.v = s_verts[(size_t)e[m]];
				if (flat) {
					memcpy(o.v.normal, prov.normal, sizeof prov.normal);
					memcpy(o.v.color, prov.color, sizeof prov.color);
				}
				if (memcmp(o.v.color, s_recColor, sizeof s_recColor) != 0) {
					s_recOk = false;
					return;
				}
				s_recOutlines.push_back(o);
			}
		}
	}
}

/* OURS. The key a shape is found by. */
static RetainKey retain_key(const void *what, double a, double b, int c, int d)
{
	RetainKey key;

	memset(&key, 0, sizeof key);
	key.what = what;
	key.a = a;
	key.b = b;
	key.c = c;
	key.d = d;
	key.shade = s.shadeModel;
	key.mode = s.polygonMode;
	return key;
}

/*
 * OURS. Draws the shape what, with its parameters, if it has been
 * recorded and can be drawn as recorded now: an instance under the
 * current matrices, colour and key, and the current normal left as the
 * shape leaves it. False: the caller draws it with glBegin, recording it
 * between RetainedBegin and RetainedEnd.
 */
bool RetainedDraw(const void *what, double a, double b, int c, int d)
{
	std::map<RetainKey, Retained>::iterator it;
	Instance                                in;
	Key                                     k;

	if (s_compiling != NULL || s_inBegin || s_recording) {
		return false;
	}
	it = s_retained.find(retain_key(what, a, b, c, d));
	if (it == s_retained.end() || !it->second.ok) {
		return false;
	}
	Retained &r = it->second;

	if (s_preparing) {
		return true;
	}
	key_now(k, r.prim);
	if (k.texture) {
		return false;
	}
	if (!s_batch.empty()) {
		flush();
	}
	if (!s_instances.empty() && (s_instMesh != &r || memcmp(&k, &s_instKey, sizeof k) != 0)) {
		Profile::count[Profile::BY_KEY]++;
		flush_instances();
	}
	if (s_instances.size() >= 8192) {
		flush_instances();
	}
	s_instMesh = &r;
	s_instKey = k;
	mat_mult(in.mvp, Projection(), Modelview());
	normal_matrix(Modelview(), in.nm);
	memcpy(in.color, s.color, sizeof in.color);
	s_instances.push_back(in);
	memcpy(s.normal, r.normal, sizeof s.normal);
	return true;
}

/*
 * OURS. While on, the retained shapes the core draws are recorded and
 * nothing is drawn: their recordings made at load, not on the frame
 * each first appears in.
 */
void RetainedPrepare(bool on)
{
	flush();
	s_preparing = on;
}

/*
 * OURS. Draws every recorded shape once, and a triangle through the
 * immediate program, with colour and depth writes off, and waits for
 * them: the driver finishes each program and vertex layout now rather
 * than on the first frame that uses it.
 */
void RetainedWarm(void)
{
	std::map<RetainKey, Retained>::iterator it;
	Instance                                in;
	Vertex                                  tri[3];

	flush();
	memset(&in, 0, sizeof in);
	identity(in.mvp);
	in.nm[0] = in.nm[4] = in.nm[8] = 1.0f;
	glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
	glDepthMask(GL_FALSE);
	glUseProgram(s_programR);
	glBindBuffer(GL_ARRAY_BUFFER, s_instanceVbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof in, &in, GL_STREAM_DRAW);
	for (it = s_retained.begin(); it != s_retained.end(); ++it) {
		if (it->second.ok) {
			glUniform1i(s_uR[U_CULL], it->second.outline);
			glBindVertexArray(it->second.vao);
			glDrawArraysInstanced(it->second.prim, 0, it->second.count, 1);
		}
	}
	memset(tri, 0, sizeof tri);
	glUseProgram(s_program);
	glBindVertexArray(s_vao);
	glBindBuffer(GL_ARRAY_BUFFER, s_vbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof tri, tri, GL_STREAM_DRAW);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glDepthMask(s.depthMask);
	glFinish();
}

/* OURS. Starts recording the shape what, unless it is known already. */
void RetainedBegin(const void *what, double a, double b, int c, int d)
{
	RetainKey key = retain_key(what, a, b, c, d);

	if (s_compiling != NULL || s_recording || s_retained.find(key) != s_retained.end()) {
		return;
	}
	s_recording = true;
	s_recKey = key;
	s_recOk = true;
	s_recDiscard = false;
	s_recHaveKey = false;
	s_recOutline = false;
	s_recVerts.clear();
	s_recOutlines.clear();
	memcpy(s_recMv, Modelview(), sizeof s_recMv);
	memcpy(s_recColor, s.color, sizeof s_recColor);
}

/*
 * OURS. Ends a recording: a shape that held goes to the GPU, one that
 * did not is drawn with glBegin from now on, and one discarded is tried
 * again next time.
 */
void RetainedEnd(void)
{
	Retained r;
	int      i;

	if (!s_recording) {
		return;
	}
	s_recording = false;
	if (s_recDiscard) {
		return;
	}
	memset(&r, 0, sizeof r);
	Profile::count[Profile::RECORDS]++;
	r.outline = s_recOutline;
	r.ok = s_recOk && (r.outline ? !s_recOutlines.empty() : !s_recVerts.empty());
	memcpy(r.normal, s.normal, sizeof r.normal);
	if (r.ok) {
		GLsizei stride = r.outline ? (GLsizei)sizeof(OVertex) : (GLsizei)sizeof(Vertex);

		r.prim = s_recPrim;
		r.count = (GLsizei)(r.outline ? s_recOutlines.size() : s_recVerts.size());
		glGenVertexArrays(1, &r.vao);
		glBindVertexArray(r.vao);
		glGenBuffers(1, &r.vbo);
		glBindBuffer(GL_ARRAY_BUFFER, r.vbo);
		if (r.outline) {
			glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(s_recOutlines.size() * sizeof(OVertex)),
			             &s_recOutlines[0], GL_STATIC_DRAW);
			for (i = 0; i < 3; i++) {
				glVertexAttribPointer((GLuint)(13 + i), 4, GL_FLOAT, GL_FALSE, stride,
				                      (void *)(offsetof(OVertex, c) + i * 4 * sizeof(GLfloat)));
				glEnableVertexAttribArray((GLuint)(13 + i));
			}
		} else {
			glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(s_recVerts.size() * sizeof(Vertex)), &s_recVerts[0],
			             GL_STATIC_DRAW);
		}
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void *)offsetof(Vertex, pos));
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void *)offsetof(Vertex, normal));
		glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, stride, (void *)offsetof(Vertex, tex));
		glEnableVertexAttribArray(0);
		glEnableVertexAttribArray(1);
		glEnableVertexAttribArray(3);
		glBindBuffer(GL_ARRAY_BUFFER, s_instanceVbo);
		for (i = 0; i < 4; i++) {
			glVertexAttribPointer((GLuint)(5 + i), 4, GL_FLOAT, GL_FALSE, sizeof(Instance),
			                      (void *)(offsetof(Instance, mvp) + i * 4 * sizeof(GLfloat)));
		}
		for (i = 0; i < 3; i++) {
			glVertexAttribPointer((GLuint)(9 + i), 3, GL_FLOAT, GL_FALSE, sizeof(Instance),
			                      (void *)(offsetof(Instance, nm) + i * 3 * sizeof(GLfloat)));
		}
		glVertexAttribPointer(12, 4, GL_FLOAT, GL_FALSE, sizeof(Instance), (void *)offsetof(Instance, color));
		for (i = 5; i <= 12; i++) {
			glEnableVertexAttribArray((GLuint)i);
			glVertexAttribDivisor((GLuint)i, 1);
		}
		glBindVertexArray(s_vao);
	}
	s_retained[s_recKey] = r;
}

/* OURS. s_out into the batch, under the matrices current now. */
static void batch_add(GLenum prim)
{
	Key     k;
	GLfloat mvp[16], nm[9];
	int     m;
	size_t  i;

	flush_instances();
	key_now(k, prim);
	if (!s_batch.empty() && memcmp(&k, &s_batchKey, sizeof k) != 0) {
		Profile::count[Profile::BY_KEY]++;
		flush();
	}
	s_batchKey = k;
	mat_mult(mvp, Projection(), Modelview());
	normal_matrix(Modelview(), nm);
	m = s_batchMatrices - 1;
	if (m < 0 || memcmp(mvp, s_batchMvp[m], sizeof mvp) != 0 ||
	    memcmp(nm, s_batchNormal[m], sizeof nm) != 0) {
		if (s_batchMatrices == BATCH_MATRICES) {
			Profile::count[Profile::BY_MATRICES]++;
			flush();
			s_batchKey = k;
		}
		m = s_batchMatrices++;
		memcpy(s_batchMvp[m], mvp, sizeof mvp);
		memcpy(s_batchNormal[m], nm, sizeof nm);
	}
	for (i = 0; i < s_out.size(); i++) {
		s_out[i].matrix = (GLfloat)m;
	}
	s_batch.insert(s_batch.end(), s_out.begin(), s_out.end());
}

/* OURS. Draws what is batched: before a buffer is read or swapped. */
void Submit(void)
{
	if (!s_batch.empty()) {
		Profile::count[Profile::BY_SUBMIT]++;
	}
	flush();
}

/*
 * OURS. Turns what glBegin collected into triangles, lines or points
 * and draws them (primitives). GL_LINE draws each polygon's outline,
 * culled on its window-space winding when GL_CULL_FACE is on.
 */
void End(void)
{
	static std::vector<int> idx, size, provs;
	GLenum                  prim;
	bool             flat = s.shadeModel == GL_FLAT;
	size_t           i, at = 0;
	int              k, j;

	if (s_compiling != NULL) {
		ListOp o = { ListOp::END, 0, { 0.0f, 0.0f, 0.0f } };

		s_compiling->push_back(o);
		return;
	}
	Profile::Scope scope(Profile::END);

	Profile::count[Profile::ENDS]++;
	if (!s_inBegin) {
		return;
	}
	s_inBegin = false;
	s_out.clear();
	idx.clear();
	size.clear();
	provs.clear();
	if (s_mode == GL_POINTS || s_mode == GL_LINES || s_mode == GL_LINE_STRIP ||
	    s_mode == GL_LINE_LOOP) {
		int n = (int)s_verts.size();

		prim = s_mode == GL_POINTS ? GL_POINTS : GL_LINES;
		if (s_mode == GL_POINTS) {
			s_out = s_verts;
		} else {
			/* each segment's provoking vertex is its second */
			for (k = 0; k + 1 < n; k += s_mode == GL_LINES ? 2 : 1) {
				emit(s_verts[(size_t)k], s_verts[(size_t)k + 1], flat);
				emit(s_verts[(size_t)k + 1], s_verts[(size_t)k + 1], flat);
			}
			if (s_mode == GL_LINE_LOOP && n >= 2) {
				emit(s_verts[(size_t)n - 1], s_verts[0], flat);
				emit(s_verts[0], s_verts[0], flat);
			}
		}
	} else {
		prim = s.polygonMode == GL_LINE ? GL_LINES : GL_TRIANGLES;
		primitives(prim == GL_TRIANGLES, idx, size, provs);
		if (s_recording && prim == GL_LINES) {
			record_outlines(idx, size, provs, flat);
		}
		for (i = 0; i < size.size(); i++) {
			const int    *p = &idx[at];
			const Vertex &prov = s_verts[(size_t)provs[i]];

			at += (size_t)size[i];
			if (prim == GL_TRIANGLES) {
				for (j = 0; j < 3; j++) {
					emit(s_verts[(size_t)p[j]], prov, flat);
				}
				continue;
			}
			if (s.cullFace && !front_facing(p, size[i])) {
				continue;
			}
			for (j = 0; j < size[i]; j++) {
				emit(s_verts[(size_t)p[j]], prov, flat);
				emit(s_verts[(size_t)p[(j + 1) % size[i]]], prov, flat);
			}
		}
	}
	if (s_out.empty()) {
		return;
	}
	if (s_recording) {
		record(prim, prim == GL_LINES && s_mode != GL_LINES && s_mode != GL_LINE_STRIP
		                 && s_mode != GL_LINE_LOOP);
	}
	if (s_preparing) {
		return;
	}
	batch_add(prim);
}

/* OURS. gluPerspective's matrix, in double, multiplied in. */
void Perspective(GLdouble fovy, GLdouble aspect, GLdouble zNear, GLdouble zFar)
{
	GLdouble m[16];
	GLdouble half = fovy / 2.0 * 3.14159265358979323846 / 180.0;
	GLdouble dz = zFar - zNear;
	GLdouble sn = sin(half);

	if (dz == 0.0 || sn == 0.0 || aspect == 0.0) {
		return;
	}
	memset(m, 0, sizeof m);
	m[5] = cos(half) / sn;
	m[0] = m[5] / aspect;
	m[10] = -(zFar + zNear) / dz;
	m[11] = -1.0;
	m[14] = -2.0 * zNear * zFar / dz;
	MultMatrixd(m);
}

/* OURS. gluLookAt: the view basis, then the eye moved to the origin. */
static void look_at(GLdouble eyeX, GLdouble eyeY, GLdouble eyeZ, GLdouble cX, GLdouble cY, GLdouble cZ,
                    GLdouble upX, GLdouble upY, GLdouble upZ)
{
	GLdouble f[3] = { cX - eyeX, cY - eyeY, cZ - eyeZ };
	GLdouble up[3] = { upX, upY, upZ };
	GLdouble sd[3], u[3], m[16], len;
	int      i;

	len = sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
	if (len == 0.0) {
		return;
	}
	for (i = 0; i < 3; i++) {
		f[i] /= len;
	}
	sd[0] = f[1] * up[2] - f[2] * up[1];
	sd[1] = f[2] * up[0] - f[0] * up[2];
	sd[2] = f[0] * up[1] - f[1] * up[0];
	len = sqrt(sd[0] * sd[0] + sd[1] * sd[1] + sd[2] * sd[2]);
	if (len == 0.0) {
		return;
	}
	for (i = 0; i < 3; i++) {
		sd[i] /= len;
	}
	u[0] = sd[1] * f[2] - sd[2] * f[1];
	u[1] = sd[2] * f[0] - sd[0] * f[2];
	u[2] = sd[0] * f[1] - sd[1] * f[0];
	memset(m, 0, sizeof m);
	for (i = 0; i < 3; i++) {
		m[i * 4 + 0] = sd[i];
		m[i * 4 + 1] = u[i];
		m[i * 4 + 2] = -f[i];
	}
	m[15] = 1.0;
	MultMatrixd(m);
	Translated(-eyeX, -eyeY, -eyeZ);
}

/*
 * OURS. A rig's pose this frame, from the scene camera's eye and centre:
 * VIEWER_FOLLOW is the scene camera; VIEWER_CHASE is the demo's own
 * look-ahead at its fullest, held - from X - 5 to 128 columns ahead
 * (effects/level.txt 2, P = 128); VIEWER_FRONT is 40 columns ahead and
 * above, looking back at the scroll, where the columns come into the
 * drawn strip. X is the scroll position, the scene eye's x + 5. The
 * viewer's offset and look are added in the rig's frame.
 */
static void viewer_rig(double ex, double ey, double ez, double cx, double cy, double cz, double *pose,
                       double *yaw, double *pitch)
{
	const double k = 3.14159265358979323846 / 180.0;
	double       base[3], at[3], d[3], len, by, bp, p;

	if (s_viewer.rig == VIEWER_CHASE) {
		base[0] = ex;
		base[1] = 10.0 - 128.0 * 0.01;
		base[2] = 10.0;
		at[0] = ex + 5.0 + 128.0;
		at[1] = 0.0;
		at[2] = 0.0;
	} else if (s_viewer.rig == VIEWER_FRONT) {
		base[0] = ex + 5.0 + 40.0;
		base[1] = 12.0;
		base[2] = 18.0;
		at[0] = ex + 5.0 - 20.0;
		at[1] = 0.0;
		at[2] = 0.0;
	} else {
		base[0] = ex;
		base[1] = ey;
		base[2] = ez;
		at[0] = cx;
		at[1] = cy;
		at[2] = cz;
	}
	d[0] = at[0] - base[0];
	d[1] = at[1] - base[1];
	d[2] = at[2] - base[2];
	len = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
	by = atan2(d[0], -d[2]);
	bp = len > 0.0 ? asin(d[1] / len) : 0.0;
	s_viewer.rigYaw = by / k;
	s_viewer.rigPitch = bp / k;
	pose[0] = base[0] + s_viewer.eye[0] * cos(by) + s_viewer.eye[2] * sin(by);
	pose[1] = base[1] + s_viewer.eye[1];
	pose[2] = base[2] + s_viewer.eye[0] * sin(by) - s_viewer.eye[2] * cos(by);
	*yaw = s_viewer.rigYaw + s_viewer.yaw;
	p = s_viewer.rigPitch + s_viewer.pitch;
	*pitch = p > 85.0 ? 85.0 : p < -85.0 ? -85.0 : p;
}

/*
 * OURS. gluLookAt. In camera mode the scene's camera - the one LookAt a
 * frame makes, under which every draw sits - is the viewer's instead:
 * from its eye along its yaw and pitch - or a rig's, made from this
 * call's camera (viewer_rig) - the world's y up; the perspective lens
 * from VIEWER_BACK behind that eye. An adopt takes this call's eye and
 * direction as the free viewer's pose first.
 */
void LookAt(GLdouble eyeX, GLdouble eyeY, GLdouble eyeZ, GLdouble cX, GLdouble cY, GLdouble cZ,
            GLdouble upX, GLdouble upY, GLdouble upZ)
{
	const double k = 3.14159265358979323846 / 180.0;
	double       d[3], e[3], pose[3], back, yaw, pitch;
	int          i;

	if (!s_viewer.on || s.matrixMode != GL_MODELVIEW) {
		look_at(eyeX, eyeY, eyeZ, cX, cY, cZ, upX, upY, upZ);
		return;
	}
	if (s_viewer.adopt && s_viewer.rig == VIEWER_FREE) {
		double len;

		d[0] = cX - eyeX;
		d[1] = cY - eyeY;
		d[2] = cZ - eyeZ;
		len = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
		if (len > 0.0) {
			s_viewer.adopt = false;
			s_viewer.eye[0] = eyeX;
			s_viewer.eye[1] = eyeY;
			s_viewer.eye[2] = eyeZ;
			s_viewer.yaw = atan2(d[0], -d[2]) / k;
			s_viewer.pitch = asin(d[1] / len) / k;
		}
	}
	if (s_viewer.rig == VIEWER_FREE) {
		pose[0] = s_viewer.eye[0];
		pose[1] = s_viewer.eye[1];
		pose[2] = s_viewer.eye[2];
		yaw = s_viewer.yaw;
		pitch = s_viewer.pitch;
	} else {
		viewer_rig(eyeX, eyeY, eyeZ, cX, cY, cZ, pose, &yaw, &pitch);
	}
	d[0] = cos(pitch * k) * sin(yaw * k);
	d[1] = sin(pitch * k);
	d[2] = -cos(pitch * k) * cos(yaw * k);
	back = s_viewer.perspective ? VIEWER_BACK : 0.0;
	for (i = 0; i < 3; i++) {
		e[i] = pose[i] - d[i] * back;
	}
	look_at(e[0], e[1], e[2], e[0] + d[0], e[1] + d[1], e[2] + d[2], 0.0, 1.0, 0.0);
}

/* OURS */
const GLfloat *Modelview(void)
{
	return s_modelview.m[s_modelview.top];
}

/* OURS */
const GLfloat *Projection(void)
{
	return s_projection.m[s_projection.top];
}

}
