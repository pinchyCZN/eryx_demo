/*
 * The frame: Demo_Render's clock and camera, and Demo_DrawScene's
 * passes (docs/effects/level.txt 2). x87 sums of the original are
 * doubles here; where the order of an expression is the original's, it
 * is kept.
 */
#include "demo.h"

#include <math.h>

#include "../core/crt.h"
#include "../core/gl1.h"

/* 0x0068c628: the raw clock T, the sum of the frame times since Demo_Load. */
double g_rawClock;

/* OURS. A value clamped to 0..1, as each of the original's inline clamps does. */
double Clamp01(double v)
{
	if (1.0 < v || 0.0 <= v) {
		if (1.0 < v) {
			v = 1.0;
		}
	} else {
		v = 0.0;
	}
	return v;
}

/* ORIGIN 0x00401460 Math_Ease. (1 - ((cos(pi x) + 1) / 2)^((p - 1) / 2 + 1))^p, through pow. */
double Math_Ease(const double *x, const double *p)
{
	double a = (cos(*x * 3.141592653589793) + 1.0) * 0.5;

	return pow(1.0 - pow(a, (*p - 1.0) * 0.5 + 1.0), *p);
}

/*
 * ORIGIN 0x00418ff0 Demo_DrawScene. The pass order and state are
 * complete; the objects' passes are [open]. Left out: the scale written
 * into ctx.xform and Cg_DisableProfiles, which nothing reads or needs
 * (structs/ctx.txt 4, subsystems/framework.txt 10).
 */
static void Demo_DrawScene(Eryx_Demo *demo, Eryx_Ctx *ctx)
{
	double ease, dip, s, n, two = 2.0;
	double one = 1.0, zero = 0.0, tenth = 0.1;

	gl1::ClearColor(0.0f, 0.0f, 0.0f, 0.0f);
	gl1::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	gl1::Disable(GL_BLEND);
	gl1::PushMatrix();
	gl1::MatrixMode(GL_PROJECTION);
	ease = Clamp01((demo->clock * 0.5555555555555556 - 151.0) * 0.15);
	ease = Math_Ease(&ease, &two);
	dip = Clamp01((demo->clock * 0.5555555555555556 - 130.0) * 0.1);
	s = (ease * 4.0 - 14.0) - sin(dip * 3.141592653589793) * 4.0;
	gl1::LoadIdentity();
	n = Clamp01((demo->clock - -6.0) * 0.1);
	gl1::Ortho(s, s * -1.375, s, -s, (1.0 - n) * 160.0 - 98.5, 200.0);
	gl1::MatrixMode(GL_MODELVIEW);
	gl1::LoadIdentity();
	Ctx_ApplyCamera(ctx);
	Ctx_ResetState(ctx);
	gl1::MatrixMode(GL_TEXTURE);
	gl1::LoadIdentity();
	gl1::MatrixMode(GL_MODELVIEW);
	Ctx_ResetState(ctx);

	/* the starfield: each texture coordinate follows the vertex it was meant for */
	gl1::Enable(GL_TEXTURE_2D);
	Ctx_BindTexture(ctx, demo->texBase + 12);
	gl1::Color3f(0.5f, 0.5f, 0.5f);
	gl1::PushMatrix();
	gl1::Translatef(1640.0f, 0.0f, 0.0f);
	gl1::Begin(GL_QUADS);
	gl1::Vertex3f(-1000.0f, -1000.0f, 0.0f);
	gl1::TexCoord2f(0.0f, 0.0f);
	gl1::Vertex3f(1000.0f, -1000.0f, 0.0f);
	gl1::TexCoord2f(50.0f, 0.0f);
	gl1::Vertex3f(-1340.0f, 1000.0f, 0.0f);
	gl1::TexCoord2f(50.0f, 50.0f);
	gl1::Vertex3f(-3340.0f, 1000.0f, 0.0f);
	gl1::TexCoord2f(0.0f, 50.0f);
	gl1::End();
	gl1::PopMatrix();
	gl1::Disable(GL_TEXTURE_2D);

	/* the solid cubes */
	gl1::Enable(GL_DEPTH_TEST);
	gl1::Disable(GL_BLEND);
	gl1::Enable(GL_CULL_FACE);
	gl1::Color3f(1.0f, 1.0f, 1.0f);
	Crt_Srand(0x675ff);
	gl1::LineWidth(1.5f);
	Ctx_SetMaterial(ctx, &zero, &zero, &zero, &one, &one, &one);
	Ctx_SetLight(ctx, &zero, &tenth, &one, &one, &one, &one);
	Ctx_ApplyMaterial(ctx);
	Ctx_ApplyLight(ctx);
	gl1::Enable(GL_LIGHTING);
	gl1::Enable(GL_LIGHT0);
	gl1::Enable(GL_COLOR_MATERIAL);
	gl1::ColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT);
	Crt_Srand(0x3341);
	gl1::ShadeModel(GL_FLAT);
	Map_DrawCubes(demo, 0);

	/* the cubes again, additive and unlit */
	gl1::Disable(GL_CULL_FACE);
	gl1::Enable(GL_BLEND);
	gl1::BlendFunc(GL_ONE, GL_ONE);
	gl1::Disable(GL_LIGHTING);
	gl1::DepthMask(GL_FALSE);
	gl1::Color3f(0.1f, 0.1f, 0.2f);
	Map_DrawCubes(demo, 1);
	Crt_Srand(0x3341);

	/* the objects' shadows */
	gl1::DepthMask(GL_TRUE);
	gl1::Enable(GL_BLEND);
	gl1::DepthMask(GL_FALSE);
	gl1::BlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
	gl1::Disable(GL_LIGHTING);
	Map_DrawObjects(demo, 0, 1);

	/* the objects, solid */
	gl1::DepthMask(GL_TRUE);
	gl1::Enable(GL_DEPTH_TEST);
	gl1::Disable(GL_BLEND);
	gl1::Enable(GL_CULL_FACE);
	gl1::Color3f(1.0f, 1.0f, 1.0f);
	Crt_Srand(0x675ff);
	gl1::LineWidth(1.5f);
	Ctx_SetMaterial(ctx, &zero, &zero, &zero, &one, &one, &one);
	Ctx_SetLight(ctx, &zero, &tenth, &one, &one, &one, &one);
	Ctx_ApplyMaterial(ctx);
	Ctx_ApplyLight(ctx);
	gl1::Enable(GL_LIGHTING);
	gl1::Enable(GL_LIGHT0);
	gl1::Enable(GL_COLOR_MATERIAL);
	gl1::ColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT);
	Crt_Srand(0x3341);
	gl1::ShadeModel(GL_FLAT);
	Map_DrawObjects(demo, 0, 0);

	/* the objects again, outlined, additive */
	gl1::Disable(GL_CULL_FACE);
	gl1::PolygonMode(GL_FRONT_AND_BACK, GL_LINE);
	gl1::Enable(GL_BLEND);
	gl1::BlendFunc(GL_ONE, GL_ONE);
	gl1::Disable(GL_LIGHTING);
	gl1::DepthMask(GL_FALSE);
	gl1::Color3f(0.1f, 0.1f, 0.2f);
	Map_DrawObjects(demo, 1, 0);
	gl1::DepthMask(GL_TRUE);
	gl1::PolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	gl1::Enable(GL_BLEND);
	gl1::Enable(GL_DEPTH_TEST);
	gl1::Begin(GL_POINTS);
	gl1::Color3f(1.0f, 1.0f, 1.0f);
	gl1::End();
	gl1::Disable(GL_BLEND);
	gl1::PopMatrix();
}

/*
 * ORIGIN 0x00419740 Demo_Render. Advances C by dt x 1.8, 16 percent
 * faster from T = 160 s, sets the camera and draws the scene. Left out,
 * as they feed nothing (subsystems/framework.txt 4, structs/ctx.txt 4):
 * the mouse camera that the second Ctx_SetCamera overwrites, the copies
 * into demo+0xa30, ctx.savedCam and g_input, the frame count, the grid
 * cell, ctx.maybe_targetSize and Cg_DisableProfiles. The mouse's terms
 * in the camera are 0 x the mouse, and the mouse is 0.
 */
void Demo_Render(Eryx_Demo *demo, const double *frameDt, Eryx_Ctx *ctx)
{
	double ramp, look, back, scene, held, late, cube, x;
	double ex, ey, ez, cx, cy, cz, ux, uy, uz, one = 1.0;

	gl1::PushAttrib(GL_ALL_ATTRIB_BITS);
	demo->ctx = ctx;
	ramp = Clamp01((g_rawClock - 160.0) * 0.2);
	demo->clock = (ramp * 0.16 + 1.0) * *frameDt * 1.8 + demo->clock;
	g_rawClock = g_rawClock + *frameDt;
	ctx->zNear = 0.1;
	ctx->zFar = 1.0;
	Ctx_BeginFrame(ctx);
	gl1::PushMatrix();

	look = Clamp01((demo->clock * 0.5555555555555556 - 130.0) * 0.3);
	look = Math_Ease(&look, &one) * 128.0;
	back = Clamp01((demo->clock * 0.5555555555555556 - 136.0) * 0.6);
	look = look - Math_Ease(&back, &one) * 128.0;
	scene = demo->clock * 0.5555555555555556;
	held = scene - 136.0;
	if (held < 0.0) {
		held = 0.0;
	}
	late = (scene - 181.0) * 0.7;
	if (late < 0.0) {
		late = 0.0;
	}
	cube = late * (late * late);   /* pow(late, 3), as the compiler unrolled it */
	x = demo->clock * 1.2 + cube;
	ex = x - 5.0;
	ey = (10.0 - look * 0.01) + held * 0.0;
	ez = 10.0;
	cx = ((5.0 + x) - 5.0) + look;
	cy = 0.0;
	cz = 0.0;
	ux = 0.0;
	uy = 1.0;
	uz = 0.0;
	Ctx_SetCamera(ctx, &ex, &ey, &ez, &cx, &cy, &cz, &ux, &uy, &uz);
	Demo_DrawScene(demo, ctx);
	gl1::PopMatrix();
	gl1::PopAttrib();
	gl1::Flush();
}
