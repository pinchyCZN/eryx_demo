/*
 * The shared context's camera, light, material and state calls
 * (docs/structs/ctx.txt). Each is __thiscall on g_ctx in the original.
 */
#include "demo.h"

#include "../core/gl1.h"

/* OURS */
static void vec4(Eryx_Vec4 *v, float x, float y, float z)
{
	v->w = 1;
	v->x = x;
	v->y = y;
	v->z = z;
}

/*
 * ORIGIN 0x004085e0 Ctx_Construct, the members the port keeps; the rest
 * of the 2.2 MB object is unused (structs/ctx.txt 4).
 */
void Ctx_Construct(Eryx_Ctx *ctx)
{
	int i;

	vec4(&ctx->lightPos, 1.0f, 0.0f, 0.0f);
	vec4(&ctx->eye, 0.0f, 2.0f, 0.0f);
	vec4(&ctx->centre, 0.0f, 0.0f, 0.0f);
	vec4(&ctx->up, 0.0f, 0.0f, 1.0f);
	for (i = 0; i < 3; i++) {
		ctx->lightAmbient[i] = 1.0;
		ctx->matAmbient[i] = 0.1;
	}
	ctx->matDiffuse[0] = 0.3;
	ctx->matDiffuse[1] = 0.6;
	ctx->matDiffuse[2] = 1.0;
	ctx->alpha = 1.0;
	for (i = 0; i < 32; i++) {
		ctx->textures[i] = 0;
	}
	ctx->textureBase = 0;
	ctx->fovAdd = 0.0;
	ctx->zNear = 1.5;
	ctx->zFar = 100.0;
}

/* ORIGIN 0x00411600 Ctx_SetCamera. Eye, centre and up, each rounded to float. */
void Ctx_SetCamera(Eryx_Ctx *ctx, const double *ex, const double *ey, const double *ez,
                   const double *cx, const double *cy, const double *cz, const double *ux,
                   const double *uy, const double *uz)
{
	vec4(&ctx->eye, (float)*ex, (float)*ey, (float)*ez);
	vec4(&ctx->centre, (float)*cx, (float)*cy, (float)*cz);
	vec4(&ctx->up, (float)*ux, (float)*uy, (float)*uz);
}

/* ORIGIN 0x00411810 Ctx_ApplyCamera */
void Ctx_ApplyCamera(Eryx_Ctx *ctx)
{
	gl1::LookAt(ctx->eye.x, ctx->eye.y, ctx->eye.z, ctx->centre.x, ctx->centre.y,
	            ctx->centre.z, ctx->up.x, ctx->up.y, ctx->up.z);
}

/* ORIGIN 0x00411770 Ctx_SetLight. The direction as floats, the ambient as doubles. */
void Ctx_SetLight(Eryx_Ctx *ctx, const double *x, const double *y, const double *z,
                  const double *ar, const double *ag, const double *ab)
{
	vec4(&ctx->lightPos, (float)*x, (float)*y, (float)*z);
	ctx->lightAmbient[0] = *ar;
	ctx->lightAmbient[1] = *ag;
	ctx->lightAmbient[2] = *ab;
}

/*
 * ORIGIN 0x0040a850 Ctx_ApplyLight. GL_LIGHT0 at infinity (w 0) along
 * lightPos, the scene ambient from lightAmbient (alpha 0).
 */
void Ctx_ApplyLight(Eryx_Ctx *ctx)
{
	GLfloat pos[4], amb[4];

	amb[0] = (GLfloat)ctx->lightAmbient[0];
	pos[0] = ctx->lightPos.x;
	pos[1] = ctx->lightPos.y;
	amb[1] = (GLfloat)ctx->lightAmbient[1];
	pos[2] = ctx->lightPos.z;
	amb[2] = (GLfloat)ctx->lightAmbient[2];
	pos[3] = 0.0f;
	amb[3] = 0.0f;
	gl1::Lightfv(GL_LIGHT0, GL_POSITION, pos);
	gl1::LightModelfv(GL_LIGHT_MODEL_AMBIENT, amb);
	gl1::Enable(GL_LIGHTING);
	gl1::Enable(GL_LIGHT0);
}

/* ORIGIN 0x004116d0 Ctx_SetMaterial */
void Ctx_SetMaterial(Eryx_Ctx *ctx, const double *ar, const double *ag, const double *ab,
                     const double *dr, const double *dg, const double *db)
{
	ctx->matAmbient[0] = *ar;
	ctx->matAmbient[1] = *ag;
	ctx->matAmbient[2] = *ab;
	ctx->matDiffuse[0] = *dr;
	ctx->matDiffuse[1] = *dg;
	ctx->matDiffuse[2] = *db;
}

/*
 * ORIGIN 0x0040a8e0 Ctx_ApplyMaterial. The material is set through colour
 * material: ambient, then diffuse, with alpha.
 */
void Ctx_ApplyMaterial(Eryx_Ctx *ctx)
{
	gl1::Enable(GL_COLOR_MATERIAL);
	gl1::ColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT);
	gl1::Color4f((float)ctx->matAmbient[0], (float)ctx->matAmbient[1], (float)ctx->matAmbient[2],
	             (float)ctx->alpha);
	gl1::ColorMaterial(GL_FRONT_AND_BACK, GL_DIFFUSE);
	gl1::Color4f((float)ctx->matDiffuse[0], (float)ctx->matDiffuse[1], (float)ctx->matDiffuse[2],
	             (float)ctx->alpha);
	gl1::Disable(GL_COLOR_MATERIAL);
}

/* ORIGIN 0x0041b160 Ctx_ResetState */
void Ctx_ResetState(Eryx_Ctx *ctx)
{
	(void)ctx;
	gl1::Disable(GL_BLEND);
	gl1::Disable(GL_LIGHTING);
	gl1::Disable(GL_COLOR_MATERIAL);
	gl1::Disable(GL_LIGHT0);
	gl1::Disable(GL_TEXTURE_2D);
	gl1::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
	gl1::Disable(GL_FOG);
}

/*
 * ORIGIN 0x0041aed0 Ctx_BindTexture. Ids below 85000 are relative to
 * textureBase. Divergence: no absolute ids (85000 up, the 3DS
 * materials'); the release binds only texBase + 10 - 12.
 */
void Ctx_BindTexture(Eryx_Ctx *ctx, int id)
{
	gl1::BindTexture(GL_TEXTURE_2D, ctx->textures[ctx->textureBase + id]);
}

/*
 * ORIGIN 0x0041b1b0 Ctx_BeginFrame. A perspective Demo_DrawScene
 * replaces before anything is drawn. Divergence: no wglMakeCurrent of
 * the window's own context - the host's.
 */
void Ctx_BeginFrame(Eryx_Ctx *ctx)
{
	gl1::MatrixMode(GL_PROJECTION);
	gl1::LoadIdentity();
	gl1::Perspective(ctx->fovAdd + 75.0, 1.0, ctx->zNear, ctx->zFar);
	gl1::MatrixMode(GL_MODELVIEW);
	gl1::LoadIdentity();
}
