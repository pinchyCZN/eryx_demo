/*
 * OURS. The gl1test cases, each written once against G(name) - glName on
 * the driver, gl1::Name on the port's layer - and GLUT_X(...), the
 * release's glut32.dll or src/eryx/core/glut.cpp. Every call is one the
 * release makes, with arguments of the kinds it passes
 * (docs/subsystems/port.txt 3). Included twice by gl1test.cpp.
 */

/* OURS. A camera and a cleared frame, as every case starts. */
static void SCENE(begin)(int w, int h)
{
	G(Viewport)(0, 0, w, h);
	G(ClearColor)(0.0f, 0.0f, 0.0f, 0.0f);
	G(Clear)(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	G(Enable)(GL_DEPTH_TEST);
	G(DepthFunc)(GL_LEQUAL);
	G(MatrixMode)(GL_PROJECTION);
	G(LoadIdentity)();
	PERSPECTIVE(45.0, (double)w / (double)h, 0.1, 100.0);
	G(MatrixMode)(GL_MODELVIEW);
	G(LoadIdentity)();
	LOOKAT(0.0, 2.0, 5.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0);
}

/* OURS. Ctx_ApplyMaterial's sequence, then Ctx_ApplyLight's. */
static void SCENE(material_light)(void)
{
	GLfloat pos[4] = { 1.0f, 1.0f, 0.6f, 0.0f };
	GLfloat amb[4] = { 0.3f, 0.25f, 0.2f, 0.0f };

	G(Enable)(GL_COLOR_MATERIAL);
	G(ColorMaterial)(GL_FRONT_AND_BACK, GL_AMBIENT);
	G(Color4f)(0.2f, 0.3f, 0.4f, 1.0f);
	G(ColorMaterial)(GL_FRONT_AND_BACK, GL_DIFFUSE);
	G(Color4f)(0.9f, 0.8f, 0.7f, 1.0f);
	G(Disable)(GL_COLOR_MATERIAL);
	G(Lightfv)(GL_LIGHT0, GL_POSITION, pos);
	G(LightModelfv)(GL_LIGHT_MODEL_AMBIENT, amb);
	G(Enable)(GL_LIGHTING);
	G(Enable)(GL_LIGHT0);
}

/* OURS. Flat lit cubes: negative ambient tracking, a stretched cube. */
static void SCENE(lit_cubes)(int w, int h)
{
	SCENE(begin)(w, h);
	SCENE(material_light)();
	G(Enable)(GL_COLOR_MATERIAL);
	G(ColorMaterial)(GL_FRONT_AND_BACK, GL_AMBIENT);
	G(ShadeModel)(GL_FLAT);
	G(Enable)(GL_CULL_FACE);
	G(PushMatrix)();
	G(Translatef)(-1.1f, 0.0f, 0.0f);
	G(Rotatef)(30.0f, 0.3f, 1.0f, 0.2f);
	G(Scalef)(1.0f, 1.8f, 1.0f);
	G(Color3f)(-0.9f, -0.9f, -0.99f);
	GLUT_SOLIDCUBE(1.0);
	G(PopMatrix)();
	G(PushMatrix)();
	G(Translatef)(1.1f, 0.0f, 0.0f);
	G(Rotatef)(-50.0f, 1.0f, 0.4f, 0.0f);
	G(Color3f)(0.4f, 0.1f, 0.6f);
	GLUT_SOLIDCUBE(1.2);
	G(PopMatrix)();
}

/* OURS. A smooth lit torus, colour material on the diffuse. */
static void SCENE(torus)(int w, int h)
{
	SCENE(begin)(w, h);
	SCENE(material_light)();
	G(Enable)(GL_COLOR_MATERIAL);
	G(ColorMaterial)(GL_FRONT_AND_BACK, GL_DIFFUSE);
	G(ShadeModel)(GL_SMOOTH);
	G(Rotatef)(60.0f, 1.0f, 0.2f, 0.0f);
	G(Color3f)(0.8f, 0.5f, 0.2f);
	GLUT_SOLIDTORUS(0.3, 1.2, 12, 24);
}

/* OURS. Quads in GL_LINE, flat, additive, culled; one of them faces away. */
static void SCENE(line_quads)(int w, int h)
{
	int i;

	SCENE(begin)(w, h);
	G(Enable)(GL_BLEND);
	G(BlendFunc)(GL_ONE, GL_ONE);
	G(DepthMask)(GL_FALSE);
	G(PolygonMode)(GL_FRONT_AND_BACK, GL_LINE);
	G(ShadeModel)(GL_FLAT);
	G(Enable)(GL_CULL_FACE);
	G(Begin)(GL_QUADS);
	for (i = 0; i < 3; i++) {
		GLfloat x = -1.8f + 1.2f * (GLfloat)i;

		G(Color3f)(1.0f, 0.2f, 0.1f);
		G(Vertex3f)(x, -0.5f, 0.0f);
		G(Color3f)(0.1f, 1.0f, 0.2f);
		G(Vertex3f)(x + 1.0f, -0.5f, 0.0f);
		G(Color3f)(0.2f, 0.1f, 1.0f);
		G(Vertex3f)(x + 1.0f, 0.5f, 0.0f);
		G(Color3f)(0.6f, 0.6f, 0.6f);
		G(Vertex3f)(x, 0.5f + (i == 1 ? 0.0f : 0.3f), 0.0f);
	}
	G(Color3f)(1.0f, 1.0f, 0.0f);
	G(Vertex3f)(-0.5f, 1.0f, 0.0f);
	G(Vertex3f)(-0.5f, 1.5f, 0.0f);
	G(Vertex3f)(0.5f, 1.5f, 0.0f);
	G(Vertex3f)(0.5f, 1.0f, 0.0f);
	G(End)();
	G(Disable)(GL_CULL_FACE);
	G(Color3f)(0.1f, 0.1f, 0.2f);
	G(Translatef)(0.0f, -1.2f, 0.0f);
	GLUT_SOLIDCUBE(0.8);
	G(PolygonMode)(GL_FRONT_AND_BACK, GL_FILL);
	G(DepthMask)(GL_TRUE);
}

/* OURS. Demo_DrawScene's background quad: texture coordinates after their vertex. */
static void SCENE(background)(int w, int h, GLuint tex)
{
	SCENE(begin)(w, h);
	G(MatrixMode)(GL_PROJECTION);
	G(LoadIdentity)();
	G(Ortho)(-14.0, 19.25, -14.0, 14.0, -100.0, 200.0);
	G(MatrixMode)(GL_MODELVIEW);
	G(LoadIdentity)();
	G(Enable)(GL_TEXTURE_2D);
	G(BindTexture)(GL_TEXTURE_2D, tex);
	G(Color3f)(0.5f, 0.5f, 0.5f);
	G(PushMatrix)();
	G(Scalef)(0.01f, 0.01f, 1.0f);
	G(Translatef)(1640.0f, 0.0f, 0.0f);
	G(Begin)(GL_QUADS);
	G(Vertex3f)(-1000.0f, -1000.0f, 0.0f);
	G(TexCoord2f)(0.0f, 0.0f);
	G(Vertex3f)(1000.0f, -1000.0f, 0.0f);
	G(TexCoord2f)(50.0f, 0.0f);
	G(Vertex3f)(-1340.0f, 1000.0f, 0.0f);
	G(TexCoord2f)(50.0f, 50.0f);
	G(Vertex3f)(-3340.0f, 1000.0f, 0.0f);
	G(TexCoord2f)(0.0f, 50.0f);
	G(End)();
	G(PopMatrix)();
	G(Disable)(GL_TEXTURE_2D);
}

/* OURS. A wire cube, smooth and flat lines at 1.5, points, an empty GL_POINTS. */
static void SCENE(lines)(int w, int h)
{
	SCENE(begin)(w, h);
	G(LineWidth)(1.5f);
	G(Color3f)(0.3f, 0.9f, 0.4f);
	G(PushMatrix)();
	G(Rotatef)(25.0f, 0.0f, 1.0f, 0.0f);
	GLUT_WIRECUBE(1.5);
	G(PopMatrix)();
	G(ShadeModel)(GL_SMOOTH);
	G(Begin)(GL_LINE_STRIP);
	G(Color3f)(1.0f, 0.0f, 0.0f);
	G(Vertex3f)(-2.0f, -1.5f, 0.0f);
	G(Color3f)(0.0f, 1.0f, 0.0f);
	G(Vertex3f)(-1.0f, 1.5f, 0.0f);
	G(Color3f)(0.0f, 0.0f, 1.0f);
	G(Vertex3f)(0.0f, -1.5f, 0.5f);
	G(End)();
	G(ShadeModel)(GL_FLAT);
	G(LineWidth)(1.0f);
	G(Begin)(GL_LINES);
	G(Color3f)(1.0f, 1.0f, 0.0f);
	G(Vertex3f)(1.0f, -1.5f, 0.0f);
	G(Color3f)(0.0f, 1.0f, 1.0f);
	G(Vertex3f)(2.0f, 1.5f, 0.0f);
	G(End)();
	G(Begin)(GL_POINTS);
	G(Color3f)(1.0f, 1.0f, 1.0f);
	G(Vertex3f)(0.5f, 1.0f, 0.0f);
	G(Vertex3f)(0.7f, 1.1f, 0.0f);
	G(End)();
	G(Begin)(GL_POINTS);
	G(Color3f)(1.0f, 0.5f, 0.5f);
	G(End)();
	G(Begin)(GL_POINTS);
	G(Vertex3f)(0.9f, 1.2f, 0.0f);
	G(End)();
}

/* OURS. Strips, smooth and unlit, then lit with a normal per vertex. */
static void SCENE(strips)(int w, int h)
{
	int i;

	SCENE(begin)(w, h);
	G(ShadeModel)(GL_SMOOTH);
	G(Begin)(GL_QUAD_STRIP);
	for (i = 0; i <= 4; i++) {
		GLfloat x = -2.0f + (GLfloat)i;

		G(Color3f)((GLfloat)i * 0.25f, 0.2f, 1.0f - (GLfloat)i * 0.25f);
		G(Vertex3f)(x, 0.2f, 0.0f);
		G(Color3f)(0.9f, (GLfloat)i * 0.2f, 0.1f);
		G(Vertex3f)(x, 1.4f, (GLfloat)(i & 1) * 0.5f);
	}
	G(End)();
	SCENE(material_light)();
	G(Enable)(GL_COLOR_MATERIAL);
	G(ColorMaterial)(GL_FRONT_AND_BACK, GL_AMBIENT);
	G(Begin)(GL_TRIANGLE_STRIP);
	for (i = 0; i <= 5; i++) {
		GLfloat x = -2.0f + 0.8f * (GLfloat)i;

		G(Normal3f)(0.0f, 0.6f, 0.8f - 0.1f * (GLfloat)i);
		G(Color3f)(-0.5f, 0.2f * (GLfloat)i, 0.3f);
		G(Vertex3f)(x, -1.4f + (GLfloat)(i & 1) * 1.0f, 0.0f);
	}
	G(End)();
}

/* OURS. glPushAttrib(GL_ALL_ATTRIB_BITS) around a change of everything, then a lit cube. */
static void SCENE(attrib)(int w, int h)
{
	SCENE(begin)(w, h);
	SCENE(material_light)();
	G(ShadeModel)(GL_SMOOTH);
	G(PushAttrib)(GL_ALL_ATTRIB_BITS);
	G(Disable)(GL_LIGHTING);
	G(Enable)(GL_BLEND);
	G(BlendFunc)(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
	G(ShadeModel)(GL_FLAT);
	G(PolygonMode)(GL_FRONT_AND_BACK, GL_LINE);
	G(DepthMask)(GL_FALSE);
	G(Color3f)(0.0f, 1.0f, 0.0f);
	G(PopAttrib)();
	G(Rotatef)(35.0f, 1.0f, 1.0f, 0.0f);
	GLUT_SOLIDCUBE(1.6);
}

/* OURS. Smooth quads whose corner colours are not planar: the split shows. */
static void SCENE(smooth_quads)(int w, int h)
{
	SCENE(begin)(w, h);
	G(ShadeModel)(GL_SMOOTH);
	G(Begin)(GL_QUADS);
	G(Color3f)(1.0f, 0.0f, 0.0f);
	G(Vertex3f)(-2.0f, -1.5f, 0.0f);
	G(Color3f)(0.0f, 0.0f, 0.0f);
	G(Vertex3f)(0.0f, -1.5f, 0.0f);
	G(Color3f)(1.0f, 0.0f, 0.0f);
	G(Vertex3f)(0.0f, 1.5f, 0.0f);
	G(Color3f)(0.0f, 1.0f, 1.0f);
	G(Vertex3f)(-2.0f, 1.5f, 0.0f);
	G(End)();
	G(PolygonMode)(GL_FRONT_AND_BACK, GL_LINE);
	G(Begin)(GL_QUADS);
	G(Color3f)(1.0f, 1.0f, 0.0f);
	G(Vertex3f)(0.3f, -1.5f, 0.0f);
	G(Color3f)(0.0f, 0.0f, 1.0f);
	G(Vertex3f)(2.0f, -1.5f, 0.0f);
	G(Color3f)(1.0f, 0.0f, 1.0f);
	G(Vertex3f)(2.0f, 1.5f, 0.0f);
	G(Color3f)(0.0f, 1.0f, 0.0f);
	G(Vertex3f)(0.3f, 1.5f, 0.0f);
	G(End)();
	G(PolygonMode)(GL_FRONT_AND_BACK, GL_FILL);
}

/* OURS. Demo_DrawScene's starfield at C = 13, its own numbers: clipped, minified 50 times. */
static void SCENE(starfield)(int w, int h, GLuint tex)
{
	G(Viewport)(0, 0, w, h);
	G(ClearColor)(0.0f, 0.0f, 0.0f, 0.0f);
	G(Clear)(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	G(MatrixMode)(GL_PROJECTION);
	G(LoadIdentity)();
	G(Ortho)(-14.0, -14.0 * -1.375, -14.0, 14.0, -98.5, 200.0);
	G(MatrixMode)(GL_MODELVIEW);
	G(LoadIdentity)();
	LOOKAT(10.6f, 10.0f, 10.0f, 15.6f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
	G(Enable)(GL_TEXTURE_2D);
	G(BindTexture)(GL_TEXTURE_2D, tex);
	G(Color3f)(0.5f, 0.5f, 0.5f);
	G(PushMatrix)();
	G(Translatef)(1640.0f, 0.0f, 0.0f);
	G(Begin)(GL_QUADS);
	G(Vertex3f)(-1000.0f, -1000.0f, 0.0f);
	G(TexCoord2f)(0.0f, 0.0f);
	G(Vertex3f)(1000.0f, -1000.0f, 0.0f);
	G(TexCoord2f)(50.0f, 0.0f);
	G(Vertex3f)(-1340.0f, 1000.0f, 0.0f);
	G(TexCoord2f)(50.0f, 50.0f);
	G(Vertex3f)(-3340.0f, 1000.0f, 0.0f);
	G(TexCoord2f)(0.0f, 50.0f);
	G(End)();
	G(PopMatrix)();
	G(Disable)(GL_TEXTURE_2D);
}
