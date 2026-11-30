/*
 * Demo_Load and the loaders it calls: the .obj meshes, the JPEG
 * textures, map2.bmp and the random table (docs/formats/obj.txt,
 * docs/formats/map2.txt, docs/subsystems/port.txt 4).
 */
#include "demo.h"

#include <stdlib.h>
#include <string.h>

#include "../core/crt.h"
#include "../core/file.h"

/* ORIGIN 0x0040a830 Math_RandUnit. rand() times the double at 0x00444cd0, 1 / 32767. */
double Math_RandUnit(void)
{
	return (double)Crt_Rand() * 3.051850947599719e-05;
}

/* ORIGIN 0x0041af20 Tex_SetDefaultLinear. On whatever texture is bound: texture 0 at Demo_Init. */
void Tex_SetDefaultLinear(Eryx_Ctx *ctx)
{
	(void)ctx;
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (GLfloat)GL_LINEAR);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (GLfloat)GL_LINEAR);
}

/*
 * ORIGIN 0x0040f330 Tex_LoadJpeg. The decode's rows bottom first, R G B
 * of each four-byte pixel, uploaded once at GL_LINEAR. Divergences:
 * GL_RGB8 for the internal format 3 a core context refuses; no
 * Ctx_Progress swap; no texture-registry entry, which only the
 * developer asset list reads; the ctx.mipmaps branch is left out -
 * the byte is 0 (structs/ctx.txt).
 */
static bool Tex_LoadJpeg(Eryx_Ctx *ctx, const char *name, int id)
{
	Image           img;
	std::vector<u8> pixels;
	GLuint         *tex = &ctx->textures[ctx->textureBase + id];
	int             x, y;

	if (!Image_LoadJpeg(name, img)) {
		return false;
	}
	pixels.resize((size_t)img.width * img.height * 3);
	for (y = 0; y < img.height; y++) {
		const u8 *src = &img.rgba[(size_t)y * img.width * 4];
		u8       *dst = &pixels[(size_t)(img.height - 1 - y) * img.width * 3];

		for (x = 0; x < img.width; x++) {
			dst[x * 3 + 0] = src[x * 4 + 0];
			dst[x * 3 + 1] = src[x * 4 + 1];
			dst[x * 3 + 2] = src[x * 4 + 2];
		}
	}
	glGenTextures(1, tex);
	glBindTexture(GL_TEXTURE_2D, *tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, img.width, img.height, 0, GL_RGB, GL_UNSIGNED_BYTE,
	             &pixels[0]);
	return true;
}

/* The BITMAPINFOHEADER fields the BMP code reads. */
struct BmpInfo {
	int width;
	int height;
	int bitCount;
	int compression;
};

/* OURS */
static int le32(const u8 *p)
{
	return (int)((u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24);
}

/*
 * ORIGIN 0x0040ac00 Bmp_ReadFile. The 14-byte file header, then
 * bfOffBits - 14 bytes of info, then biSizeImage bytes of pixels - or,
 * when that is 0, |height| rows of (width * bits + 7) / 8 bytes. From a
 * buffer the caller read, not a FILE.
 */
static bool Bmp_ReadFile(const std::vector<u8> &file, BmpInfo &info, std::vector<u8> &pixels)
{
	const u8 *h;
	size_t    infoSize, size;

	if (file.size() < 14 || (size_t)le32(&file[10]) < 14 + 40) {
		return false;
	}
	infoSize = (size_t)le32(&file[10]) - 14;
	if (file.size() < 14 + infoSize) {
		return false;
	}
	h = &file[14];
	info.width = le32(h + 4);
	info.height = le32(h + 8);
	info.bitCount = h[14] | h[15] << 8;
	info.compression = le32(h + 16);
	size = (size_t)le32(h + 20);
	if (size == 0) {
		size = (size_t)abs(info.height) * (size_t)((info.width * info.bitCount + 7) / 8);
	}
	if (file.size() < 14 + infoSize + size) {
		return false;
	}
	pixels.assign(file.begin() + 14 + infoSize, file.begin() + 14 + infoSize + size);
	return true;
}

/*
 * ORIGIN 0x0040ad40 Bmp_ConvertRgb. B G R to R G B, rows kept bottom
 * first with the stride ((width + 1) * 3) & ~3 on both sides - the
 * exe's formula, 1200 for map2.bmp's 400. Anything but uncompressed
 * 24-bit comes back zeroed, as the original's calloc does.
 */
static void Bmp_ConvertRgb(const BmpInfo &info, const std::vector<u8> &src, std::vector<u8> &out)
{
	int stride = ((info.width + 1) * 3) & ~3;
	int x, y;

	out.assign((size_t)info.height * stride, 0);
	if (info.compression != 0 || info.bitCount != 24) {
		return;
	}
	for (y = 0; y < info.height; y++) {
		const u8 *s = &src[(size_t)y * stride];
		u8       *d = &out[(size_t)y * stride];

		for (x = 0; x < info.width; x++) {
			d[x * 3 + 0] = s[x * 3 + 2];
			d[x * 3 + 1] = s[x * 3 + 1];
			d[x * 3 + 2] = s[x * 3 + 0];
		}
	}
}

/*
 * ORIGIN 0x0040b0a0 Bmp_LoadRgb. Its second argument, a texture id, is
 * never read: nothing is uploaded.
 */
static bool Bmp_LoadRgb(const char *name, std::vector<u8> &out)
{
	std::vector<u8> file, pixels;
	BmpInfo         info;

	if (!File_Read(name, file) || !Bmp_ReadFile(file, info, pixels)) {
		return false;
	}
	Bmp_ConvertRgb(info, pixels, out);
	return out.size() >= 60000;
}

/*
 * OURS. The token reader Mesh_LoadObj's iostream calls amount to:
 * operator>> skips white space first, as std::ws.
 */
struct ObjReader {
	const char *p;
	const char *end;
	bool        fail;
};

/* OURS */
static void obj_skip(ObjReader &r)
{
	while (r.p < r.end && (*r.p == ' ' || *r.p == '\t' || *r.p == '\n' || *r.p == '\r' ||
	                       *r.p == '\v' || *r.p == '\f')) {
		r.p++;
	}
}

/* OURS. >> std::string: the next white-space-delimited token. */
static bool obj_token(ObjReader &r, const char **tok, size_t *len)
{
	obj_skip(r);
	*tok = r.p;
	while (r.p < r.end && *r.p != ' ' && *r.p != '\t' && *r.p != '\n' && *r.p != '\r' &&
	       *r.p != '\v' && *r.p != '\f') {
		r.p++;
	}
	*len = (size_t)(r.p - *tok);
	if (*len == 0) {
		r.fail = true;
	}
	return *len != 0;
}

/* OURS. >> char */
static char obj_char(ObjReader &r)
{
	obj_skip(r);
	if (r.p >= r.end) {
		r.fail = true;
		return 0;
	}
	return *r.p++;
}

/* OURS. >> int: an optional sign and decimal digits. */
static int obj_int(ObjReader &r)
{
	char *stop;
	long  v;

	obj_skip(r);
	v = strtol(r.p, &stop, 10);
	if (stop == r.p) {
		r.fail = true;
		return 0;
	}
	r.p = stop;
	return (int)v;
}

/* OURS. >> float: MSVC 7.1's _Stof, strtod then rounded to float. */
static float obj_float(ObjReader &r)
{
	char  *stop;
	double v;

	obj_skip(r);
	v = strtod(r.p, &stop);
	if (stop == r.p) {
		r.fail = true;
		return 0.0f;
	}
	r.p = stop;
	return (float)v;
}

/* OURS. The token is exactly s. */
static bool obj_is(const char *tok, size_t len, const char *s)
{
	return len == strlen(s) && memcmp(tok, s, len) == 0;
}

/* OURS. Global .obj index i (1-based) as a copy of its vertex. */
static Eryx_Vec4 obj_vertex(const std::vector<Eryx_Vec4> &verts, int i)
{
	Eryx_Vec4 zero = { 0, 0.0f, 0.0f, 0.0f };

	return i >= 1 && (size_t)i <= verts.size() ? verts[(size_t)i - 1] : zero;
}

/*
 * ORIGIN 0x00410d40 Mesh_LoadObj, per formats/obj.txt 2: for each
 * object, skip to a "v" token and read vertices while the next token is
 * "v"; skip to "f" and read faces of "a// b// c//", where the next
 * non-blank character, if a digit, is put back and read as a fourth
 * corner, and an 'o' ends the object; the end of the file ends the
 * last. Divergence: a missing file fails the load - the original spins
 * forever skipping tokens of a stream that never opened.
 */
static bool Mesh_LoadObj(Eryx_Mesh &mesh, const char *name)
{
	std::vector<u8>        file;
	std::vector<Eryx_Vec4> verts;
	ObjReader              r;
	const char            *tok;
	size_t                 len;

	if (!File_Read(name, file) || file.empty()) {
		return false;
	}
	r.p = (const char *)&file[0];
	r.end = r.p + file.size();
	r.fail = false;
	for (;;) {
		std::vector<Eryx_Face> faces;
		bool                   objectEnd = false;

		do {
			if (!obj_token(r, &tok, &len)) {
				return false;
			}
		} while (!obj_is(tok, len, "v"));
		for (;;) {
			Eryx_Vec4 v;

			v.w = 1;
			v.x = obj_float(r);
			v.y = obj_float(r);
			v.z = obj_float(r);
			obj_token(r, &tok, &len);
			verts.push_back(v);
			if (!obj_is(tok, len, "v")) {
				break;
			}
		}
		do {
			if (!obj_token(r, &tok, &len)) {
				return false;
			}
		} while (!obj_is(tok, len, "f"));
		do {
			Eryx_Face f;
			int       a, b, c;
			char      next;

			a = obj_int(r);
			obj_char(r);
			obj_char(r);
			b = obj_int(r);
			obj_char(r);
			obj_char(r);
			c = obj_int(r);
			obj_char(r);
			obj_char(r);
			next = obj_char(r);
			f.v[0] = obj_vertex(verts, a);
			f.v[1] = obj_vertex(verts, b);
			f.v[2] = obj_vertex(verts, c);
			if (next < '0' || next > '9') {
				f.v[3] = f.v[2];
			} else {
				r.p--;
				f.v[3] = obj_vertex(verts, obj_int(r));
				obj_char(r);
				obj_char(r);
				next = obj_char(r);
			}
			faces.push_back(f);
			if (r.p >= r.end) {
				mesh.push_back(faces);
				return true;
			}
			if (next == 'o') {
				objectEnd = true;
			}
		} while (!objectEnd);
		mesh.push_back(faces);
	}
}

/* The files, in Demo_Load's order, with the slot each fills. */
static const struct {
	const char *name;
	int         slot;
} k_meshes[MESH_SLOTS] = {
	{ "meshes/cube2.obj", MESH_CUBE2 },           { "meshes/light.obj", MESH_LIGHT },
	{ "meshes/tarkus1.obj", MESH_TARKUS1 },       { "meshes/gate.obj", MESH_GATE },
	{ "meshes/vase.obj", MESH_VASE },             { "meshes/fish.obj", MESH_FISH },
	{ "meshes/dome.obj", MESH_DOME },             { "meshes/enosi.obj", MESH_ENOSI },
	{ "meshes/twirl.obj", MESH_TWIRL },           { "meshes/xeria.obj", MESH_XERIA },
	{ "meshes/bridge.obj", MESH_BRIDGE },         { "meshes/compressor.obj", MESH_COMPRESSOR },
	{ "meshes/eryx.obj", MESH_ERYX },             { "meshes/roach.obj", MESH_ROACH },
	{ "meshes/entrance.obj", MESH_ENTRANCE },     { "meshes/wall.obj", MESH_WALL },
	{ "meshes/terminal.obj", MESH_TERMINAL },     { "meshes/finalle.obj", MESH_FINALLE },
	{ "meshes/computer.obj", MESH_COMPUTER }
};

/*
 * ORIGIN 0x00415960 Demo_Load, its live statements. Left out, as
 * nothing reads what they make (docs/overview.txt 5.5): the grid and
 * ripple objects, the four render targets, the projected texture, the
 * Cg programs, and the zeroes at +0x30 and +0x38. map2.bmp is read
 * once and copied, not read twice. The random table holds the 2,000,000 doubles the draws can index
 * (map cell 19,999 x 100 + 99), not the original's 6,000,000: the same
 * prefix of the same rand() sequence.
 */
bool Demo_Load(Eryx_Demo *demo, Eryx_Ctx *ctx, const char **error)
{
	int i;

	demo->clock = 0.0;
	demo->texBase = 0;
	for (i = 0; i < MESH_SLOTS; i++) {
		if (!Mesh_LoadObj(demo->meshes[k_meshes[i].slot], k_meshes[i].name)) {
			*error = k_meshes[i].name;
			return false;
		}
	}
	if (!Tex_LoadJpeg(ctx, "textures/blob41b.jpg", demo->texBase + 10)) {
		*error = "textures/blob41b.jpg";
		return false;
	}
	if (!Tex_LoadJpeg(ctx, "textures/stars.jpg", demo->texBase + 12)) {
		*error = "textures/stars.jpg";
		return false;
	}
	if (!Tex_LoadJpeg(ctx, "textures/gradient13.jpg", demo->texBase + 11)) {
		*error = "textures/gradient13.jpg";
		return false;
	}
	if (!Bmp_LoadRgb("textures/map2.bmp", demo->mapGrey)) {
		*error = "textures/map2.bmp";
		return false;
	}
	demo->mapKeys = demo->mapGrey;
	for (i = 0; i < 60000; i += 3) {
		u8 *p = &demo->mapGrey[(size_t)i];

		if (p[0] != p[1] || p[1] != p[2] || p[2] != p[0]) {
			p[0] = p[3];
			p[1] = p[4];
			p[2] = p[5];
		}
	}
	demo->randTable.resize(2000000);
	Crt_Srand(0x392fa);
	for (i = 0; i < 2000000; i++) {
		demo->randTable[(size_t)i] = Math_RandUnit();
	}
	demo->heights.assign(60000, 0.0);
	demo->clock = -5.0;
	g_rawClock = 0.0;
	return true;
}
