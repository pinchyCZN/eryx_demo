/*
 * The object draws (docs/effects/level.txt 4) and the two mesh draws
 * they share (docs/formats/obj.txt 4). The x87 runs at 53-bit
 * precision under MSVC's CRT, so the original's sums round as these
 * doubles do, and a float field is rounded where the original stores
 * it. Each draw takes the phase Map_DrawObjects computes, the map cell
 * (the random table's row) and the wire and shadow flags of the pass.
 */
#include "demo.h"

#include <math.h>

#include "../core/crt.h"
#include "../core/gl1.h"
#include "../core/glut.h"
#include "../core/profile.h"

typedef std::vector<Eryx_Face> FaceList;

/* OURS. Mesh_Draw's face normal: -cross(normalise(v0 - v1), normalise(v2 - v1)), not normalised. */
static void face_normal(const Eryx_Vec4 *v0, const Eryx_Vec4 *v1, const Eryx_Vec4 *v2)
{
	Eryx_Vec4 e2, e0, n;
	float     minus = -1.0f;

	Vec4_Sub(v2, v1, &e2);
	Vec4_Sub(v0, v1, &e0);
	Vec4_Normalize(&e2);
	Vec4_Normalize(&e0);
	Vec4_Cross(&e0, &e2, &n);
	Vec4_Scale(&n, &minus, &n);
	gl1::Normal3f(n.x, n.y, n.z);
}

/*
 * ORIGIN 0x0040baf0 Mesh_Draw. One object as GL_QUADS, a normal per
 * face. Divergence: the object is a retained shape - its faces go to
 * the GPU once and are drawn from there (gl1::RetainedDraw).
 */
static void Mesh_Draw(const FaceList &obj)
{
	size_t i;

	if (gl1::RetainedDraw(&obj, 0.0, 0.0, 0, 0)) {
		return;
	}
	gl1::RetainedBegin(&obj, 0.0, 0.0, 0, 0);
	gl1::Begin(GL_QUADS);
	for (i = 0; i < obj.size(); i++) {
		const Eryx_Vec4 *v = obj[i].v;

		face_normal(&v[0], &v[1], &v[2]);
		gl1::Vertex3f(v[0].x, v[0].y, v[0].z);
		gl1::Vertex3f(v[1].x, v[1].y, v[1].z);
		gl1::Vertex3f(v[2].x, v[2].y, v[2].z);
		gl1::Vertex3f(v[3].x, v[3].y, v[3].z);
	}
	gl1::End();
	gl1::RetainedEnd();
}

/*
 * ORIGIN 0x0040b760 Mesh_DrawBuildUp. As Mesh_Draw, face i of N moved
 * (1 - clamp01(t - 3i / N)) x 15: even faces back in z, odd faces up in
 * y, so the object assembles from its first face as t rises.
 */
static void Mesh_DrawBuildUp(const FaceList &obj, const double *t)
{
	double inv = 1.0 / (double)(unsigned)obj.size();
	size_t i;
	int    k;

	gl1::Begin(GL_QUADS);
	for (i = 0; i < obj.size(); i++) {
		Eryx_Vec4 v[4];
		double    f = Clamp01(*t - (double)(int)i * inv * 3.0);

		for (k = 0; k < 4; k++) {
			v[k] = obj[i].v[k];
		}
		f = (1.0 - f) * 15.0;
		for (k = 0; k < 4; k++) {
			if ((i & 1) == 0) {
				v[k].z = (float)((double)v[k].z - f);
			} else {
				v[k].y = (float)((double)v[k].y + f);
			}
		}
		face_normal(&v[0], &v[1], &v[2]);
		gl1::Vertex3f(v[0].x, v[0].y, v[0].z);
		gl1::Vertex3f(v[1].x, v[1].y, v[1].z);
		gl1::Vertex3f(v[2].x, v[2].y, v[2].z);
		gl1::Vertex3f(v[3].x, v[3].y, v[3].z);
	}
	gl1::End();
}

/* OURS. Object k of a mesh slot - what [demo + slot + 4] + 16 k points at. */
static const FaceList &object(const Eryx_Demo *demo, int slot, int k)
{
	return demo->meshes[slot][(size_t)k];
}

/* OURS. The most draws' colour preamble: the solid colour, or the wire colour in the wire pass. */
static void colours(char wire, char shadow, float r, float g, float b, float wr, float wg, float wb)
{
	if (!shadow) {
		gl1::Color3f(r, g, b);
	}
	if (wire) {
		gl1::Color3f(wr, wg, wb);
	}
}

/* OURS. The build-up time most draws take: (2 - 2 x phase) + lead, not below 0. */
static double build_time(double phase, double lead)
{
	double t = (2.0 - (phase + phase)) + lead;

	if (t < 0.0) {
		t = 0.0;
	}
	return t;
}

/* OURS. A sawtooth: the fraction of v (truncated), rising over 0.75 and falling over 0.25. */
static double sawtooth(double v)
{
	double f = v - (double)(int)v;

	if (f <= 0.75) {
		return f * 1.3333333333333333;
	}
	return 1.0 - (f - 0.75) * 4.0;
}

/* ORIGIN 0x00413020 Obj_DrawCube2. A red pillar, pulsing upward. */
static void Obj_DrawCube2(Eryx_Demo *demo, double phase, int cell, char wire, char shadow)
{
	double d, s;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -4.0f, -4.0f, -4.0f, 0.2f, 0.2f, 0.3f);
	d = Clamp01(2.0 - phase);
	gl1::Rotatef((float)(demo->randTable[(size_t)cell * 100] * demo->clock * 0.0), 0.0f, 1.0f, 0.0f);
	s = sin(demo->clock * 3.141592653589793 + (double)cell * 0.1);
	s = s * s;
	gl1::Scalef(1.0f, (float)d, 1.0f);
	gl1::Translatef(0.0f, (float)(s * 5.0), 0.0f);
	Mesh_Draw(object(demo, MESH_CUBE2, 0));
	gl1::PopMatrix();
}

/* ORIGIN 0x00414990 Obj_DrawGate */
static void Obj_DrawGate(Eryx_Demo *demo, double phase, char wire, char shadow)
{
	double t;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -0.9f, -0.9f, -0.9f, 0.25f, 0.25f, 0.25f);
	t = build_time(phase, 5.5);
	gl1::Translatef(0.5f, -0.4f, 0.5f);
	Mesh_DrawBuildUp(object(demo, MESH_GATE, 0), &t);
	gl1::PopMatrix();
}

/* ORIGIN 0x00414b10 Obj_DrawTwirl. Its second half turns at 54 C (1 - 0.3 r) degrees. */
static void Obj_DrawTwirl(Eryx_Demo *demo, double phase, int cell, char wire, char shadow)
{
	double t;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -1.3f, -1.5f, -1.5f, 0.2f, 0.2f, 0.3f);
	t = build_time(phase, 5.5);
	gl1::Translatef(0.0f, -1.4f, 0.0f);
	gl1::Scalef(2.0f, 2.0f, 2.0f);
	Mesh_DrawBuildUp(object(demo, MESH_TWIRL, 1), &t);
	gl1::Rotatef((float)((1.0 - demo->randTable[(size_t)cell * 100] * 0.3) * demo->clock * 54.0),
	             0.0f, 1.0f, 0.0f);
	Mesh_DrawBuildUp(object(demo, MESH_TWIRL, 0), &t);
	gl1::PopMatrix();
}

/* ORIGIN 0x00415320 Obj_DrawBridge. Its top spins on a sawtooth of C / 10. */
static void Obj_DrawBridge(Eryx_Demo *demo, double phase, char wire, char shadow)
{
	double t, f;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -2.2f, -2.5f, -2.5f, 0.2f, 0.2f, 0.3f);
	t = build_time(phase, 5.5);
	gl1::Translatef(0.0f, 0.4f, 0.0f);
	gl1::Scalef(2.0f, 2.0f, 2.0f);
	Mesh_DrawBuildUp(object(demo, MESH_BRIDGE, 1), &t);
	f = demo->clock * 0.1;
	gl1::Rotatef((float)(((1.0 - sawtooth(f)) + f) * 360.0), 0.0f, 1.0f, 0.0f);
	Mesh_Draw(object(demo, MESH_BRIDGE, 0));
	gl1::PopMatrix();
}

/* ORIGIN 0x00415480 Obj_DrawCompressor. A piston: its top drops on a sawtooth and kicks up. */
static void Obj_DrawCompressor(Eryx_Demo *demo, int cell, char wire, char shadow)
{
	double x, e, f, drop, one = 1.0;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -4.0f, -4.0f, -2.8f, 0.15f, 0.15f, 0.25f);
	gl1::Translatef(0.0f, -0.2f, 0.0f);
	gl1::Scalef(1.0f, 1.0f, 1.0f);
	x = 1.0 - sawtooth(demo->clock * 0.4 + demo->randTable[(size_t)cell * 100]);
	e = Math_Ease(&x, &one);
	f = Clamp01(e - 0.9);
	drop = 9.0 - e * 10.0;
	gl1::Translatef(0.0f, (float)(sin(-f * 10.0 * 1.5707963267948966) * 0.3 * 1.4), 0.0f);
	Mesh_Draw(object(demo, MESH_COMPRESSOR, 1));
	gl1::Translatef(0.0f, (float)drop, 0.0f);
	Mesh_Draw(object(demo, MESH_COMPRESSOR, 0));
	gl1::PopMatrix();
}

/* ORIGIN 0x004151b0 Obj_DrawXeria. Two pairs of parts circling at pi C, a third turning. */
static void Obj_DrawXeria(Eryx_Demo *demo, char wire, char shadow)
{
	double a;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -0.8f, -0.8f, -0.8f, 0.2f, 0.2f, 0.3f);
	gl1::Scalef(1.0f, 1.0f, 1.0f);
	gl1::PushMatrix();
	a = demo->clock * 3.141592653589793;
	gl1::Translatef(0.0f, (float)(cos(a) * 3.4 + 0.8400000000000001), (float)(sin(a) * 3.4 + 0.2));
	Mesh_Draw(object(demo, MESH_XERIA, 2));
	Mesh_Draw(object(demo, MESH_XERIA, 4));
	gl1::PopMatrix();
	gl1::PushMatrix();
	a = (demo->clock + 1.0) * 3.141592653589793;
	/* the original adds 0 x the mouse's third value; the mouse is 0 */
	gl1::Translatef(0.0f, (float)(cos(a) * 3.4 + 0.2), (float)(sin(a) * 3.4));
	Mesh_Draw(object(demo, MESH_XERIA, 1));
	Mesh_Draw(object(demo, MESH_XERIA, 0));
	gl1::PopMatrix();
	gl1::Rotatef((float)(demo->clock * 180.0), 1.0f, 0.0f, 0.0f);
	Mesh_Draw(object(demo, MESH_XERIA, 3));
	gl1::PopMatrix();
}

/* ORIGIN 0x00412a80 Obj_DrawEryx. The title ship: two halves easing out along z. */
static void Obj_DrawEryx(Eryx_Demo *demo, double phase, char wire, char shadow)
{
	double t, back, front, one = 1.0;

	if (shadow) {
		return;
	}
	gl1::PushMatrix();
	gl1::Color3f(-0.9f, -0.8f, -0.9f);
	gl1::Color3f(0.0f, -0.2f, -0.1f);
	if (wire) {
		gl1::Color3f(0.2f, 0.2f, 0.3f);
	}
	t = build_time(phase, 2.6);
	if (15.0 < demo->clock) {
		t = 4.0 - Clamp01((demo->clock - 15.0) * 0.07) * 4.0;
	}
	back = Clamp01((2.0 - phase * 0.7) - 0.8);
	back = Math_Ease(&back, &one);
	front = Clamp01(2.0 - phase);
	front = Math_Ease(&front, &one);
	gl1::PushMatrix();
	gl1::Scalef(1.0f, 1.0f, (float)front);
	gl1::Translatef(0.0f, 1.8f, 0.0f);
	Mesh_DrawBuildUp(object(demo, MESH_ERYX, 0), &t);
	gl1::PopMatrix();
	gl1::PushMatrix();
	gl1::Scalef(1.0f, 1.0f, (float)back);
	gl1::Translatef(0.0f, 0.6f, 0.0f);
	gl1::Color3f(-0.2f, -0.2f, 0.1f);
	if (wire) {
		gl1::Color3f(0.2f, 0.2f, 0.3f);
	}
	Mesh_DrawBuildUp(object(demo, MESH_ERYX, 1), &t);
	gl1::PopMatrix();
	gl1::PopMatrix();
}

/* ORIGIN 0x00414a50 Obj_DrawEntrance */
static void Obj_DrawEntrance(Eryx_Demo *demo, double phase, char wire, char shadow)
{
	double t;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -0.9f, -0.9f, -0.9f, 0.24f, 0.22f, 0.22f);
	t = build_time(phase, 3.0);
	gl1::Scalef(0.7f, 0.7f, 0.7f);
	Mesh_DrawBuildUp(object(demo, MESH_ENTRANCE, 0), &t);
	gl1::PopMatrix();
}

/*
 * ORIGIN 0x00413d90 Obj_DrawRoach. A body, six legs swinging on their
 * own phases (two random numbers per cell), and in the wire pass two
 * textured wings, gradient13, drawn filled and smooth.
 */
static void Obj_DrawRoach(Eryx_Demo *demo, int cell, char wire, char shadow)
{
	const double *r = &demo->randTable[(size_t)cell * 100];
	int           k, w;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -0.9f, -0.9f, -0.9f, 0.192f, 0.184f, 0.176f);
	gl1::Translatef(0.0f, 0.8f, 0.0f);
	Mesh_Draw(object(demo, MESH_ROACH, 2));
	if (!shadow) {
		for (k = -3; k < 3; k++) {
			double lead = (r[0] * 0.3 + 1.0) * (double)k * 1.3;
			double a = demo->clock * 3.0 + r[1] * 50.0 + lead;

			gl1::PushMatrix();
			gl1::Translatef((float)((double)k * 0.6 + 0.4), -0.6f,
			                (float)(cos((double)(k + 3) * 0.16666666666666666 * 6.283185307179586) * -0.3));
			gl1::Rotatef((float)(cos(a) * 20.0), -1.37f, 0.0f, 1.0f);
			gl1::Translatef(0.0f, (float)(sin(a) * 0.07), 0.0f);
			Mesh_Draw(object(demo, MESH_ROACH, 1));
			gl1::PopMatrix();
		}
	}
	if (wire) {
		gl1::PushMatrix();
		gl1::Enable(GL_TEXTURE_2D);
		Ctx_BindTexture(demo->ctx, demo->texBase + 11);
		gl1::PolygonMode(GL_FRONT_AND_BACK, GL_FILL);
		gl1::ShadeModel(GL_SMOOTH);
		gl1::Translatef(-2.0f, 0.89333f, 1.2f);
		for (w = 0; w < 2; w++) {
			if (w == 1) {
				gl1::Translatef(0.0f, 0.0f, -0.8f);
			}
			gl1::Disable(GL_CULL_FACE);
			gl1::Begin(GL_QUADS);
			gl1::Color3f(0.4f, 0.4f, 0.4f);
			gl1::TexCoord2f(0.0f, 0.0f);
			gl1::Vertex3f(0.0f, 0.0f, 0.0f);
			gl1::TexCoord2f(1.0f, 0.0f);
			gl1::Vertex3f(0.0f, 1.0f, 0.0f);
			gl1::Color3f(0.0f, 0.0f, 0.0f);
			gl1::TexCoord2f(1.0f, 1.0f);
			gl1::Vertex3f(-11.0f, 4.0f, 0.0f);
			gl1::TexCoord2f(0.0f, 1.0f);
			gl1::Vertex3f(-11.0f, -3.0f, 0.0f);
			gl1::End();
		}
		gl1::PopMatrix();
		gl1::ShadeModel(GL_FLAT);
		gl1::PolygonMode(GL_FRONT_AND_BACK, GL_LINE);
		gl1::Disable(GL_TEXTURE_2D);
	}
	gl1::PopMatrix();
}

/*
 * ORIGIN 0x00412d30 Obj_DrawLight. A lamp, its shade breathing and
 * turning at 180 C, and in the wire pass a textured glow, blob41b.
 * Divergence: the two Math_Ease results it computes and never uses are
 * not computed.
 */
static void Obj_DrawLight(Eryx_Demo *demo, char wire, char shadow)
{
	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	if (!shadow) {
		gl1::Color3f(-0.9f, -0.8f, -0.9f);
		gl1::Color3f(-0.9f, -0.9f, -0.9f);
	}
	if (wire) {
		gl1::Color3f(0.25f, 0.25f, 0.25f);
	}
	gl1::PushMatrix();
	gl1::Scalef(1.0f, (float)(sin(demo->clock * 3.0) * 0.1 + 0.9), 1.0f);
	gl1::Rotatef((float)(demo->clock * 180.0), 0.0f, 1.0f, 0.0f);
	Mesh_Draw(object(demo, MESH_LIGHT, 0));
	gl1::PopMatrix();
	gl1::PushMatrix();
	Mesh_Draw(object(demo, MESH_LIGHT, 1));
	gl1::PopMatrix();
	if (wire) {
		gl1::PushMatrix();
		gl1::Enable(GL_TEXTURE_2D);
		Ctx_BindTexture(demo->ctx, demo->texBase + 10);
		gl1::PolygonMode(GL_FRONT_AND_BACK, GL_FILL);
		gl1::ShadeModel(GL_SMOOTH);
		gl1::Translatef(0.0f, 3.0f, 0.0f);
		gl1::Color3f(0.6f, 0.6f, 0.65f);
		gl1::Begin(GL_QUADS);
		gl1::TexCoord2f(0.0f, 0.0f);
		gl1::Vertex3f(-3.0f, -5.0f, 0.0f);
		gl1::TexCoord2f(1.0f, 0.0f);
		gl1::Vertex3f(3.0f, -5.0f, 0.0f);
		gl1::TexCoord2f(1.0f, 1.0f);
		gl1::Vertex3f(3.0f, 5.0f, 0.0f);
		gl1::TexCoord2f(0.0f, 1.0f);
		gl1::Vertex3f(-3.0f, 5.0f, 0.0f);
		gl1::End();
		gl1::PopMatrix();
		gl1::ShadeModel(GL_FLAT);
		gl1::PolygonMode(GL_FRONT_AND_BACK, GL_LINE);
		gl1::Disable(GL_TEXTURE_2D);
	}
	gl1::PopMatrix();
}

/* ORIGIN 0x00413c20 Obj_DrawWall. Its second plate turns at 20 C degrees. */
static void Obj_DrawWall(Eryx_Demo *demo, char wire, char shadow)
{
	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -4.0f, -4.0f, -4.0f, 0.2f, 0.2f, 0.3f);
	gl1::Translatef(0.5f, -0.2f, 0.5f);
	Mesh_Draw(object(demo, MESH_WALL, 1));
	gl1::Rotatef((float)(demo->clock * 20.0), 1.0f, 0.0f, 0.0f);
	Mesh_Draw(object(demo, MESH_WALL, 0));
	gl1::PopMatrix();
}

/* ORIGIN 0x00413cd0 maybe_Obj_DrawWallFlipped. The wall's plate 1, mirrored in z, lowered. */
static void maybe_Obj_DrawWallFlipped(Eryx_Demo *demo, char wire, char shadow)
{
	if (shadow) {
		return;
	}
	gl1::PushMatrix();
	gl1::Color3f(-4.0f, -4.0f, -4.0f);
	if (wire) {
		gl1::Color3f(0.2f, 0.2f, 0.3f);
	}
	gl1::Scalef(1.0f, 1.0f, -1.0f);
	gl1::Translatef(0.5f, -9.2f, 0.5f);
	Mesh_Draw(object(demo, MESH_WALL, 1));
	gl1::PushMatrix();
	gl1::Rotatef((float)(demo->clock * 20.0), 1.0f, 0.0f, 0.0f);
	gl1::PopMatrix();
	gl1::PopMatrix();
}

/* ORIGIN 0x00413180 Obj_DrawTerminal */
static void Obj_DrawTerminal(Eryx_Demo *demo, char wire, char shadow)
{
	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -4.0f, -4.0f, -4.0f, 0.2f, 0.2f, 0.3f);
	gl1::Translatef(0.5f, -0.48f, 0.5f);
	Mesh_Draw(object(demo, MESH_TERMINAL, 0));
	gl1::PopMatrix();
}

/* ORIGIN 0x00413b80 maybe_Obj_DrawTerminalWide. The terminal, widened and mirrored in z. */
static void maybe_Obj_DrawTerminalWide(Eryx_Demo *demo, char wire, char shadow)
{
	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -4.0f, -4.0f, -4.0f, 0.2f, 0.2f, 0.3f);
	gl1::Translatef(0.5f, -0.48f, 0.5f);
	gl1::Scalef(2.0f, 1.5f, -1.0f);
	Mesh_Draw(object(demo, MESH_TERMINAL, 0));
	gl1::PopMatrix();
}

/* ORIGIN 0x00413210 Obj_DrawEnosi */
static void Obj_DrawEnosi(Eryx_Demo *demo, double phase, char wire, char shadow)
{
	double t;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -2.7f, -2.0f, -2.0f, 0.2f, 0.2f, 0.3f);
	t = build_time(phase, 5.5);
	gl1::Translatef(0.5f, 0.22f, 0.5f);
	Mesh_DrawBuildUp(object(demo, MESH_ENOSI, 0), &t);
	gl1::PopMatrix();
}

/*
 * ORIGIN 0x00411eb0 Obj_DrawTorusRow. Seven GLUT tori in a row (one in
 * the shadow pass), turning alternately at -+10 C degrees, the odd ones
 * pulsing on sin(5 C + 20 degrees x i) squared.
 */
static void Obj_DrawTorusRow(Eryx_Demo *demo, char wire, char shadow)
{
	int n, i;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -4.0f, -4.0f, -4.0f, 0.2f, 0.2f, 0.23f);
	n = shadow ? 1 : 7;
	for (i = 0; i < n; i++) {
		if (!wire && !shadow) {
			float r, g, b;

			if (i % 2 == 0) {
				r = -1.0f, g = -1.0f, b = -0.8f;
			} else {
				double s = sin(demo->clock * 5.0 + (double)i * 0.3490658503988659);
				double p = s * s;

				b = (float)(p * 0.2 - 0.6);
				g = (float)(p * 0.2 - 1.5);
				r = (float)(p * 0.2 - 1.5);
			}
			gl1::Color3f(r, g, b);
		}
		gl1::PushMatrix();
		gl1::Translatef((float)((double)i * 0.9), -0.48f, 0.5f);
		gl1::Rotatef((float)((double)((i % 2) * 2 - 1) * demo->clock * 10.0), 1.0f, 0.0f, 0.0f);
		if (i == 3) {
			gl1::Rotatef((float)(demo->clock * 5.0), 1.0f, 0.0f, 0.0f);
		}
		gl1::Rotatef(90.0f, 0.0f, 1.0f, 0.0f);
		glut_SolidTorus(4.0, 6.0, 10, 40);
		gl1::PopMatrix();
	}
	gl1::PopMatrix();
}

/*
 * ORIGIN 0x00416e00 Obj_DrawPipePath (effects/level.txt 4.2). Divergence:
 * an ease and a side vector it computes and never uses are not computed.
 */
static void Obj_DrawPipePath(Eryx_Demo *demo, double phase, int cell, char wire, char shadow)
{
	const double *r = &demo->randTable[(size_t)cell * 100];
	Eryx_Vec4     dir = { 1, -0.5f, 0.0f, 0.0f }, pos = { 1, 0.0f, 0.0f, 0.0f }, tmp;
	Eryx_Vec4     up = { 1, 0.0f, 1.0f, 0.0f };
	Eryx_Spline   sp;
	double        grow, length, t0 = 0.0, zero = 0.0, one = 1.0;
	unsigned      i;

	if (wire) {
		return;
	}
	gl1::PushMatrix();
	if (!shadow) {
		gl1::Color3f(-0.9f, -0.8f, -0.9f);
		gl1::Color3f(-0.3f, -0.3f, -0.4f);
	}
	grow = Clamp01(2.0 - phase);
	grow = Math_Ease(&grow, &one);
	gl1::Translatef(0.0f, 1.4f, 0.0f);
	gl1::PushMatrix();
	Spline_Construct(&sp);
	Spline_Clear(&sp);
	sp.closed = 0;
	length = grow * 50.0;
	for (i = 0; (double)(int)i < length; i++) {
		if (i % 2 == 0 && r[i] < 0.38) {
			double turn = r[99 - (int)i] >= 0.5 ? -0.7853981633974483 : 0.7853981633974483;

			Vec4_RotateEuler(&dir, &zero, &turn, &zero);
		}
		Vec4_Add(&pos, &dir, &pos);
		Eryx_Vec4 lift = { 1, 0.0f, (float)(Clamp01((double)(int)i * 0.36) * 3.0 - 3.0), 0.0f };

		sp.points.push_back(*Vec4_Add(&pos, &lift, &tmp));
		sp.radii.push_back(pos);
		sp.third.push_back(pos);
		sp.count++;
	}
	for (i = 0; i < sp.radii.size(); i++) {
		Eryx_Vec4 radius = { 1, 0.2f, 0.0f, 0.0f };

		sp.radii[i] = radius;
	}
	Spline_DrawTube(&sp, &up, &t0, &length, (int)length, shadow ? 3 : 7);
	gl1::PopMatrix();
	gl1::PopMatrix();
}

/*
 * OURS. Vase's and Tarkus1's strand j (effects/level.txt 4.3): 20 points
 * from the origin along dir, which turns on table rates; phi's sine
 * runs at w C + o. The spline as their inline clear leaves it: open,
 * three channels, radii and third zero until the caller sets the radii.
 */
static void grow_strand(const Eryx_Demo *demo, const double *r, int j, Eryx_Vec4 dir, double w,
                        double o, char shadow, Eryx_Spline *sp)
{
	Eryx_Vec4 pos = { 1, 0.0f, 0.0f, 0.0f }, zero4 = { 1, 0.0f, 0.0f, 0.0f };
	double    a = r[j], b = r[j + 1], c = r[j + 2], d = r[j + 102] * 1.2, zero = 0.0;
	int       i;

	sp->count = 0;
	sp->channels = 3;
	sp->third.clear();
	sp->radii.clear();
	sp->points.clear();
	sp->closed = 0;
	for (i = 0; i < 20; i++) {
		double s = 1.0 - (double)i * 0.05;
		double p, phi, ay, az;

		Vec4_Add(&pos, &dir, &pos);
		b = b + s * 0.0018;
		a = s * 0.0018 + a;
		p = ipow(sin(demo->clock * w + o), 4);
		phi = p * (double)i + p * (double)i;
		az = b * 0.0 + cos(d * demo->clock + phi) * 0.04;
		ay = a * 0.0 + sin(c * demo->clock + phi) * 0.04;
		Vec4_RotateEuler(&dir, &zero, &ay, &az);

		Eryx_Vec4 point = pos;

		if (pos.y < 1.2) {
			point.y = 1.2f;
		}
		point.x = (float)((double)pos.x * 1.3);
		if (shadow) {
			point.y = (float)((double)point.y - 3.4);
		}
		sp->points.push_back(point);
		sp->radii.push_back(zero4);
		sp->third.push_back(zero4);
		sp->count++;
		az = cos(a * demo->clock + (double)j) * 0.15;
		ay = sin(b * demo->clock + (double)j) * 0.15;
		Vec4_RotateEuler(&dir, &zero, &ay, &az);
	}
}

/*
 * ORIGIN 0x004165b0 Obj_DrawTarkus1 (effects/level.txt 4.2): the
 * creature and seven tentacles; in the wire pass two gradient13 beams,
 * which leave GL_CULL_FACE disabled.
 */
static void Obj_DrawTarkus1(Eryx_Demo *demo, int cell, char wire, char shadow)
{
	const double *r = &demo->randTable[(size_t)cell * 100];
	Eryx_Vec4     dir = { 1, 1.0f, 0.0f, 0.0f }, up = { 1, 0.0f, 1.0f, 0.0f };
	Eryx_Spline   sp;
	double        t0, t1;
	int           j, i, b;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -0.88f, -0.9f, -0.9f, 0.24f, 0.22f, 0.23f);
	gl1::Translatef(0.0f, -0.8f, 0.0f);
	gl1::PushMatrix();
	gl1::Translatef(-1.8f, 0.0f, 0.0f);
	Mesh_Draw(object(demo, MESH_TARKUS1, 0));
	gl1::PopMatrix();
	Spline_Construct(&sp);
	for (j = 0; j < 7; j++) {
		grow_strand(demo, r, j, dir, 0.6, (double)j * 0.1, shadow, &sp);
		for (i = 0; i < 20; i++) {
			sp.radii[(size_t)i].x = (float)(ipow(1.0 - (double)i * 0.05, 2) * 1.4);
		}
		t1 = 20.0;
		t0 = 0.0;
		Spline_DrawTube(&sp, &up, &t0, &t1, 20, 5);
	}
	if (wire) {
		gl1::PushMatrix();
		gl1::Enable(GL_TEXTURE_2D);
		Ctx_BindTexture(demo->ctx, demo->texBase + 11);
		gl1::PolygonMode(GL_FRONT_AND_BACK, GL_FILL);
		gl1::ShadeModel(GL_SMOOTH);
		gl1::Translatef(-4.0f, 2.2f, 1.2f);
		for (b = 0; b < 2; b++) {
			if (b == 1) {
				gl1::Translatef(0.0f, 0.0f, -1.4f);
			}
			gl1::Disable(GL_CULL_FACE);
			gl1::Begin(GL_QUADS);
			gl1::Color3f(0.7f, 0.8f, 1.0f);
			gl1::TexCoord2f(0.0f, 0.0f);
			gl1::Vertex3f(0.0f, -0.3f, 0.0f);
			gl1::TexCoord2f(1.0f, 0.0f);
			gl1::Vertex3f(0.0f, 1.3f, 0.0f);
			gl1::Color3f(0.0f, 0.0f, 0.0f);
			gl1::TexCoord2f(1.0f, 1.0f);
			gl1::Vertex3f(-15.0f, 4.0f, 0.0f);
			gl1::TexCoord2f(0.0f, 1.0f);
			gl1::Vertex3f(-15.0f, -3.0f, 0.0f);
			gl1::End();
		}
		gl1::PopMatrix();
		gl1::ShadeModel(GL_FLAT);
		gl1::PolygonMode(GL_FRONT_AND_BACK, GL_LINE);
		gl1::Disable(GL_TEXTURE_2D);
	}
	gl1::PopMatrix();
}

/* ORIGIN 0x00415f10 Obj_DrawVase (effects/level.txt 4.2): the vase and three strands. */
static void Obj_DrawVase(Eryx_Demo *demo, int cell, char wire, char shadow)
{
	const double *r = &demo->randTable[(size_t)cell * 100];
	Eryx_Vec4     dir = { 1, 0.0f, 1.0f, 0.0f }, up = { 1, 1.0f, 0.0f, 0.0f };
	Eryx_Spline   sp;
	double        t0, t1;
	int           j, i;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -4.0f, -4.0f, -4.0f, 0.25f, 0.2f, 0.2f);
	gl1::Translatef(0.5f, 0.6f, 0.5f);
	gl1::PushMatrix();
	Mesh_Draw(object(demo, MESH_VASE, 0));
	gl1::PopMatrix();
	gl1::Translatef(0.0f, -0.8f, 0.0f);
	Spline_Construct(&sp);
	for (j = 0; j < 3; j++) {
		grow_strand(demo, r, j, dir, 0.3, (double)cell, shadow, &sp);
		for (i = 0; i < 20; i++) {
			sp.radii[(size_t)i].x = (float)(ipow(1.0 - (double)i * 0.05, 2) * 1.3);
		}
		t1 = 20.0;
		t0 = 0.0;
		Spline_DrawTube(&sp, &up, &t0, &t1, 20, 6);
	}
	gl1::PopMatrix();
}

/*
 * ORIGIN 0x004174c0 Obj_DrawComputer (effects/level.txt 4.2): the
 * computer built up, and five cables from (3.2, 4.6 r100, 8.9 r200 -
 * 5.6) - read past the cell's 100 doubles - that keep level (dir's y
 * zeroed each step), rise into place on the ease and plunge at the end.
 */
static void Obj_DrawComputer(Eryx_Demo *demo, double phase, int cell, char wire, char shadow)
{
	const double *r = &demo->randTable[(size_t)cell * 100];
	Eryx_Vec4     up = { 1, 0.0f, 1.0f, 0.0f }, zero4 = { 1, 0.0f, 0.0f, 0.0f };
	Eryx_Spline   sp;
	double        t, rise, t0, t1, zero = 0.0, one = 1.0;
	int           j, i;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -1.0f, -0.9f, -0.8f, 0.2f, 0.2f, 0.3f);
	t = build_time(phase, 5.5);
	rise = Clamp01((2.0 - phase) + 0.6);
	rise = Math_Ease(&rise, &one);
	gl1::Translatef(0.5f, 1.12f, 0.5f);
	Mesh_DrawBuildUp(object(demo, MESH_COMPUTER, 0), &t);
	if (wire) {
		gl1::Color3f(0.2f, 0.22f, 0.28f);
	}
	Spline_Construct(&sp);
	for (j = 0; j < 5; j++) {
		const double *rj = r + j;
		Eryx_Vec4     pos = { 1, 0.0f, (float)(rj[100] * 4.6), (float)(rj[200] * 8.9 - 5.6) };
		Eryx_Vec4     dir = { 1, 1.0f, 0.0f, 0.0f };
		double        a = rj[0], b = rj[1], c = rj[2], d = rj[102] * 1.2;

		sp.count = 0;
		sp.channels = 3;
		sp.third.clear();
		sp.radii.clear();
		sp.points.clear();
		sp.closed = 0;
		for (i = 0; i < 20; i++) {
			double q = (double)i * 0.05, s = 1.0 - q;
			double p, phi, ay, az, y, e;

			Vec4_Add(&pos, &dir, &pos);
			b = b + s * 0.01;
			a = s * 0.01 + a;
			p = ipow(sin(demo->clock * 0.2), 6);
			phi = p * (double)i + p * (double)i;
			az = b * 0.0 + cos(d * demo->clock + phi) * 0.04;
			ay = a * 0.0 + sin(c * demo->clock + phi) * 0.04;
			Vec4_RotateEuler(&dir, &zero, &ay, &az);
			dir.y = 0.0f;
			y = 1.2 <= pos.y ? (double)pos.y : 1.2;
			if (shadow) {
				y = y - 3.4;
			}
			e = Clamp01(rise);
			if (q < 0.0) {
				q = 0.0;
			}
			q = q * q * q * q;

			Eryx_Vec4 point = { pos.w, (float)((double)pos.x * 1.3 + 3.2),
			                    (float)(((e * 9.0 + y) - 9.0) - q * q * 128.0), pos.z };

			sp.points.push_back(point);
			sp.radii.push_back(zero4);
			sp.third.push_back(zero4);
			sp.count++;
			az = cos(a * demo->clock + (double)j) * 0.15;
			ay = sin(b * demo->clock + (double)j) * 0.15;
			Vec4_RotateEuler(&dir, &zero, &ay, &az);
		}
		for (i = 0; i < 20; i++) {
			sp.radii[(size_t)i].x =
			        (float)(sin(((double)j * 0.3 + 6.0) * demo->clock + (double)i) * 0.2 + 0.7);
		}
		t1 = 20.0;
		t0 = 0.0;
		Spline_DrawTube(&sp, &up, &t0, &t1, 20, 8);
	}
	gl1::PopMatrix();
}

/*
 * ORIGIN 0x00411a90 Obj_DrawBandPath (effects/level.txt 4.2): an unlit
 * GL_QUAD_STRIP one unit wide. Leaves GL_CULL_FACE disabled.
 * Divergence: the ease of (2 - 0.7 phase) - 0.8 it computes and never
 * uses is not computed.
 */
static void Obj_DrawBandPath(Eryx_Demo *demo, double phase, int cell, char wire, char shadow)
{
	Eryx_Vec4 dir = { 1, -0.1f, 0.0f, 0.0f }, pos = { 1, 0.0f, 0.0f, 0.0f };
	Eryx_Vec4 up = { 1, 0.0f, 1.0f, 0.0f };
	double    grow, zero = 0.0, one = 1.0;
	float     half = 0.5f;
	int       i;

	if (shadow || wire) {
		return;
	}
	gl1::PushMatrix();
	gl1::Color3f(-0.9f, -0.8f, -0.9f);
	gl1::Color3f(-0.2f, -0.2f, 0.1f);
	grow = Clamp01(1.0 - phase * 0.5);
	grow = Math_Ease(&grow, &one);
	gl1::Translatef(0.0f, -0.4f, 0.0f);
	gl1::DepthMask(GL_TRUE);
	gl1::PushMatrix();
	gl1::Disable(GL_CULL_FACE);
	gl1::Disable(GL_LIGHTING);
	gl1::Color3f(0.3f, (float)(demo->randTable[(size_t)cell * 100] * 0.6), 0.8f);
	gl1::Begin(GL_QUAD_STRIP);
	for (i = 0; (double)i < grow * 500.0; i++) {
		const double *row = &demo->randTable[(size_t)(cell / 20 + i) * 100];

		if (i % 10 == 0 && row[0] < 0.08) {
			double turn = 0.5 <= row[1] ? -1.5707963267948966 : 1.5707963267948966;

			Vec4_RotateEuler(&dir, &zero, &turn, &zero);
		}
		Vec4_Add(&pos, &dir, &pos);

		Eryx_Vec4 d = dir, side, s, v0, v1;

		Vec4_Cross(Vec4_Normalize(&d), &up, &side);
		Vec4_Add(&pos, Vec4_Scale(&side, &half, &s), &v0);
		Vec4_Sub(&pos, Vec4_Scale(&side, &half, &s), &v1);
		gl1::Vertex3f(v0.x, v0.y, v0.z);
		gl1::Vertex3f(v1.x, v1.y, v1.z);
	}
	gl1::End();
	gl1::Enable(GL_LIGHTING);
	gl1::PopMatrix();
	gl1::PopMatrix();
}

/*
 * OURS. A Dome vertex: normalised, then scaled by min(len, R) (0 if
 * that is negative) times the wobble 1 + 0.02 sin(2C + 10 y), y its
 * normalised y, inside radius 16.
 */
static void dome_vertex(const Eryx_Demo *demo, Eryx_Vec4 *v, double len, const double *R)
{
	double y, wob, m;
	float  scale;

	Vec4_Normalize(v);
	y = v->w == 0 ? 0.0 : ((double)v->z + v->x) * 0.0 + v->y;
	if (16.0 <= len) {
		wob = 1.0;
	} else {
		wob = sin(demo->clock + demo->clock + y * 10.0) * 0.02 + 1.0;
	}
	m = len <= *R ? len : *R;
	if (m < 0.0) {
		m = 0.0;
	}
	scale = (float)(m * wob);
	Vec4_Scale(v, &scale, v);
}

/* OURS. |v| summed x, y, z. */
static double length3(const Eryx_Vec4 *v)
{
	return sqrt(((double)v->x * v->x + (double)v->y * v->y) + (double)v->z * v->z);
}

/*
 * ORIGIN 0x00414100 Obj_DrawDome (effects/level.txt 4.2): dome.obj
 * object 0, each vertex pulled onto a sphere of radius R, R = 40 before
 * C / 1.8 = 140 s and then regrowing face by face from 16. The normal
 * is taken from the unmoved face.
 */
static void Obj_DrawDome(Eryx_Demo *demo, double phase, char wire, char shadow)
{
	const FaceList &obj = object(demo, MESH_DOME, 0);
	double          p, f, e, one = 1.0;
	size_t          k;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -0.8f, -0.8f, -0.8f, 0.28f, 0.27f, 0.27f);
	p = Clamp01(2.0 - phase);
	f = demo->clock * 0.3;
	f = f - (double)(int)f;
	if (f <= 0.85) {
		f = f * 1.1764705882352942;
	} else {
		f = 1.0 - (f - 0.85) * 6.666666666666667;
	}
	e = 1.0 - f;
	e = Math_Ease(&e, &one);
	if (demo->clock * 0.5555555555555556 < 140.0) {
		float s = (float)(sin(demo->clock + demo->clock) * 0.04 + 1.0);

		gl1::Scalef(s, s, s);
	}
	gl1::Translatef(0.0f, (float)(p - 2.0), 0.0f);
	gl1::Rotatef((float)(e * p * 8.2), -0.1f, 1.0f, 0.0f);
	gl1::Begin(GL_QUADS);
	for (k = 0; k < obj.size(); k++) {
		Eryx_Vec4 v[4], e2, e0, n;
		double    len[4], R, x0;
		float     minus = -1.0f;
		int       c;

		for (c = 0; c < 4; c++) {
			v[c] = obj[k].v[c];
			len[c] = length3(&v[c]);
		}
		Vec4_Sub(&v[2], &v[1], &e2);
		Vec4_Sub(&v[0], &v[1], &e0);
		Vec4_Normalize(&e2);
		Vec4_Cross(Vec4_Normalize(&e0), &e2, &n);
		Vec4_Scale(&n, &minus, &n);
		R = 40.0;
		{
			Eryx_Vec4 c0 = v[0];

			Vec4_Normalize(&c0);
			x0 = c0.w == 0 ? 0.0 : (double)(float)(((double)c0.z + c0.y) * 0.0 + c0.x);
		}
		if (!(demo->clock * 0.5555555555555556 < 140.0)) {
			R = (((demo->clock - 56.0) - x0 * 27.0) - 240.0);
			R = R + R;
			if (R < 0.0) {
				R = 0.0;
			}
			R = R + 16.0;
		}
		for (c = 0; c < 4; c++) {
			dome_vertex(demo, &v[c], len[c], &R);
		}
		gl1::Normal3f(n.x, n.y, n.z);
		for (c = 0; c < 4; c++) {
			gl1::Vertex3f(v[c].x, v[c].y, v[c].z);
		}
	}
	gl1::End();
	gl1::PopMatrix();
}

/*
 * OURS. A Fish vertex's bend: A = max((x + 6) 0.05, 0.3)^3, B =
 * |z / 8|^3, K = max((3 - y) / 3, 0)^2 where x < -1.5, a = 0.8 K + B +
 * A; y += 2 a sin(((2C - a) - 2B) - 8K). The constants are the floats
 * 0.05 and 1/3 widened.
 */
static void fish_bend(const Eryx_Demo *demo, Eryx_Vec4 *v)
{
	double A = ((double)v->x + 6.0) * 0.05000000074505806;
	double B = ipow(fabs((double)v->z * 0.125), 3);
	double K = (3.0 - (double)v->y) * 0.3333333432674408;
	double a, s;

	if (A < 0.3) {
		A = 0.3;
	}
	A = ipow(A, 3);
	if (K < 0.0) {
		K = 0.0;
	}
	K = ipow(K, 2);
	if (-1.5 <= v->x) {
		K = 0.0;
	}
	a = K * 0.8 + B + A;
	s = sin(((demo->clock + demo->clock - a) - (B + B)) - K * 8.0);
	v->y = (float)(s * a + s * a + (double)v->y);
}

/*
 * ORIGIN 0x004132d0 Obj_DrawFish (effects/level.txt 4.2): fish.obj
 * object 0, bent by a swimming wave, normals from the bent face.
 */
static void Obj_DrawFish(Eryx_Demo *demo, char wire, char shadow)
{
	const FaceList &obj = object(demo, MESH_FISH, 0);
	size_t          k;
	int             c;

	if (shadow && wire) {
		return;
	}
	gl1::PushMatrix();
	colours(wire, shadow, -1.0f, -1.0f, -0.9f, 0.24f, 0.22f, 0.2f);
	gl1::Translatef((float)(0.5 - demo->clock * 0.0),
	                (float)(sin(demo->clock + demo->clock) * 0.1 + 1.52), 0.5f);
	gl1::Rotatef((float)(cos(demo->clock + demo->clock) * 3.0), 0.0f, 0.0f, 1.0f);
	gl1::Rotatef((float)(cos(demo->clock) * 5.0), 1.0f, 0.0f, 0.0f);
	gl1::Begin(GL_QUADS);
	for (k = 0; k < obj.size(); k++) {
		Eryx_Vec4 v[4];

		for (c = 0; c < 4; c++) {
			v[c] = obj[k].v[c];
			fish_bend(demo, &v[c]);
		}
		face_normal(&v[0], &v[1], &v[2]);
		for (c = 0; c < 4; c++) {
			gl1::Vertex3f(v[c].x, v[c].y, v[c].z);
		}
	}
	gl1::End();
	gl1::PopMatrix();
}

/*
 * ORIGIN 0x00415660 Obj_DrawDimension (effects/level.txt 4.1): its
 * build-up value v, printed by _gcvt, in the outline font between
 * arrows (rand * 7 + 1) * v long, unlit, in the solid pass only. Leaves
 * the line width 1.5. The std::string the text is copied into is the
 * buffer here.
 */
static void Obj_DrawDimension(Eryx_Demo *demo, double phase, int cell, char wire, char shadow)
{
	const double *r = &demo->randTable[(size_t)cell * 100];
	char          text[20];
	double        v, w, len, a, b, right;
	float         x, y, c;

	if (shadow || wire) {
		return;
	}
	gl1::PushMatrix();
	gl1::Disable(GL_LIGHTING);
	gl1::Color3f((float)(r[0] + r[0]), (float)(r[1] + r[1]), (float)(r[2] + r[2]));
	v = Clamp01(2.0 - phase);
	Crt_Gcvt(v, 5, text);
	w = Font_TextWidth(demo->ctx, text);
	len = (Math_RandUnit() * 7.0 + 1.0) * v;
	gl1::LineWidth(1.0f);
	gl1::Begin(GL_LINES);
	a = w * -0.5;
	gl1::Vertex3f((float)a, 0.0f, 0.0f);
	x = (float)(a - len);
	gl1::Vertex3f(x, 0.0f, 0.0f);
	b = w * 0.5;
	gl1::Vertex3f((float)b, 0.0f, 0.0f);
	right = b + len;
	y = (float)right;
	gl1::Vertex3f(y, 0.0f, 0.0f);
	gl1::Vertex3f(x, 0.0f, 0.0f);
	c = (float)(0.3 - right);
	gl1::Vertex3f(c, 0.3f, 0.0f);
	gl1::Vertex3f(x, 0.0f, 0.0f);
	gl1::Vertex3f(c, -0.3f, 0.0f);
	gl1::Vertex3f(y, 0.0f, 0.0f);
	c = (float)(right - 0.3);
	gl1::Vertex3f(c, 0.3f, 0.0f);
	gl1::Vertex3f(y, 0.0f, 0.0f);
	gl1::Vertex3f(c, -0.3f, 0.0f);
	gl1::Vertex3f(y, -0.3f, 0.0f);
	gl1::Vertex3f(y, 0.3f, 0.0f);
	gl1::Vertex3f(x, -0.3f, 0.0f);
	gl1::Vertex3f(x, 0.3f, 0.0f);
	gl1::End();
	gl1::LineWidth(1.5f);
	gl1::Scalef(0.7f, 0.7f, 0.1f);
	Font_Print(demo->ctx, text);
	gl1::PopMatrix();
	gl1::Enable(GL_LIGHTING);
}

/*
 * ORIGIN 0x00414c30 Obj_DrawFinalle (effects/level.txt 4.4): finalle.obj
 * at y 8.6 turning -10 C degrees about x and, in the solid pass, the
 * spiral portal with the lightning drawn once per sector. Leaves rand
 * seeded 0x5b7f. Divergence: the empty shift loop after Math_Ease is
 * not transcribed.
 */
static void Obj_DrawFinalle(Eryx_Demo *demo, double phase, char wire, char shadow)
{
	double e, one = 1.0, zero = 0.0;
	int    k, i, s, seed, j;

	if (shadow) {
		return;
	}
	gl1::PushMatrix();
	gl1::Color3f(-1.3f, -1.5f, -1.5f);
	if (wire) {
		gl1::Color3f(0.2f, 0.2f, 0.3f);
	}
	e = Clamp01(2.0 - phase);
	e = Math_Ease(&e, &one);
	gl1::Translatef(0.0f, 8.6f, 0.0f);
	gl1::PushMatrix();
	gl1::Translatef(0.0f, 0.0f, 0.0f);
	gl1::Rotatef((float)(demo->clock * -10.0), 1.0f, 0.0f, 0.0f);
	Mesh_Draw(object(demo, MESH_FINALLE, 0));
	gl1::PopMatrix();
	if (!wire) {
		gl1::Disable(GL_LIGHTING);
		gl1::Disable(GL_CULL_FACE);
		for (k = 0; k < 12; k++) {
			double a0 = (double)k * 0.5235987755982988;
			double a1 = (double)(k + 1) * 0.5235987755982988;

			gl1::Begin(GL_QUAD_STRIP);
			for (i = 0; i < 100; i++) {
				double d = (double)i * 0.12;
				double di = (double)i * 0.02617993877991494;
				double t0 = (a0 + di) + demo->clock;
				double t1 = (a1 + di) + demo->clock;
				double h = ipow(1.0 - d * 0.08333333333333333, 4) * e;
				double g;
				float  x;

				h = h + h;
				g = 2.0 - h * 1.3;
				if (g < 0.1) {
					g = 0.1;
				}
				gl1::Color3f((float)g, (float)g, (float)g);
				if (k % 2 == 0) {
					gl1::Color3f(0.0f, 0.0f, 0.0f);
				}
				x = (float)(h * 4.2);
				gl1::Vertex3f(x, (float)(sin(t0) * d), (float)(cos(t0) * d));
				gl1::Vertex3f(x, (float)(sin(t1) * d), (float)(cos(t1) * d));
			}
			gl1::End();
			Crt_Srand(0x392fa);
			gl1::Color3f(1.0f, 1.0f, 0.0f);
			for (s = 0, seed = 0; seed < 0x477b88; s++, seed += 0x392fa) {
				Eryx_Vec4 dir = { 1, 0.12f, 0.0f, 0.0f }, pos = { 1, 8.0f, 0.0f, 0.0f };
				double    q, len, start;

				Crt_Srand((unsigned)seed);
				gl1::Begin(GL_LINE_STRIP);
				q = ((demo->clock * 0.5555555555555556 - 180.0) - (double)s * 0.1) * 0.4;
				if (q < 0.0) {
					q = 0.0;
				}
				q = q * q;
				len = q * q * 100.0;
				start = len - 1500.0;
				if (start < 0.0) {
					start = 0.0;
				}
				for (j = (int)start; (double)j < len; j++) {
					float grey;

					if (Math_RandUnit() < 0.02) {
						double turn = Math_RandUnit() < 0.5 ? 1.5707963267948966 : -1.5707963267948966;

						Vec4_RotateEuler(&dir, &zero, &zero, &turn);
					}
					Vec4_Add(&pos, &dir, &pos);
					grey = (float)Clamp01((double)j * 0.02);
					gl1::Color3f(grey, grey, grey);
					gl1::Vertex3f(pos.x, pos.y, pos.z);
				}
				gl1::End();
			}
		}
		Crt_Srand(0x5b7f);
		gl1::Enable(GL_CULL_FACE);
		gl1::Enable(GL_LIGHTING);
	}
	gl1::PopMatrix();
}

/*
 * OURS. Records every retained shape at load (gl1::RetainedPrepare):
 * each object of each mesh, and the GLUT shapes the draws make -
 * Map_DrawCubes' cube of 1 solid and wire, Obj_DrawTorusRow's torus
 * (4, 6, 10, 40) - flat and smooth, filled and outlined; then has the
 * driver ready its programs for them (gl1::RetainedWarm).
 */
void Retained_Prepare(const Eryx_Demo *demo)
{
	static const GLenum shade[2] = { GL_FLAT, GL_SMOOTH }, mode[2] = { GL_FILL, GL_LINE };
	int                 a, b, slot;
	size_t              k;

	gl1::PushAttrib(GL_ALL_ATTRIB_BITS);
	gl1::Disable(GL_TEXTURE_2D);
	gl1::RetainedPrepare(true);
	for (a = 0; a < 2; a++) {
		for (b = 0; b < 2; b++) {
			gl1::ShadeModel(shade[a]);
			gl1::PolygonMode(GL_FRONT_AND_BACK, mode[b]);
			for (slot = 0; slot < MESH_SLOTS; slot++) {
				for (k = 0; k < demo->meshes[slot].size(); k++) {
					Mesh_Draw(demo->meshes[slot][k]);
				}
			}
			glut_SolidCube(1.0);
			glut_WireCube(1.0);
			glut_SolidTorus(4.0, 6.0, 10, 40);
		}
	}
	gl1::RetainedPrepare(false);
	gl1::PopAttrib();
	gl1::RetainedWarm();
}

/*
 * ORIGIN 0x00417ce0 Obj_DrawById. The map key's id to its draw
 * (formats/map2.txt 4).
 */
void Obj_DrawById(Eryx_Demo *demo, double phase, int cell, int id, char wire, char shadow)
{
	Profile::Scope scope(Profile::ID0 + (id >= 0 && id < 26 ? id : 0));

	switch (id) {
	case 1:  Obj_DrawCube2(demo, phase, cell, wire, shadow); break;
	case 2:  Obj_DrawDimension(demo, phase, cell, wire, shadow); break;
	case 3:  Obj_DrawGate(demo, phase, wire, shadow); break;
	case 4:  Obj_DrawTwirl(demo, phase, cell, wire, shadow); break;
	case 5:  Obj_DrawBridge(demo, phase, wire, shadow); break;
	case 6:  Obj_DrawCompressor(demo, cell, wire, shadow); break;
	case 7:  Obj_DrawDome(demo, phase, wire, shadow); break;
	case 8:  Obj_DrawXeria(demo, wire, shadow); break;
	case 9:  Obj_DrawTarkus1(demo, cell, wire, shadow); break;
	case 10: Obj_DrawEryx(demo, phase, wire, shadow); break;
	case 11: Obj_DrawEntrance(demo, phase, wire, shadow); break;
	case 12: Obj_DrawRoach(demo, cell, wire, shadow); break;
	case 13: Obj_DrawLight(demo, wire, shadow); break;
	case 14: Obj_DrawWall(demo, wire, shadow); break;
	case 15: maybe_Obj_DrawWallFlipped(demo, wire, shadow); break;
	case 16: Obj_DrawTerminal(demo, wire, shadow); break;
	case 17: maybe_Obj_DrawTerminalWide(demo, wire, shadow); break;
	case 18: Obj_DrawFinalle(demo, phase, wire, shadow); break;
	case 20: Obj_DrawPipePath(demo, phase, cell, wire, shadow); break;
	case 19: Obj_DrawBandPath(demo, phase, cell, wire, shadow); break;
	case 21: Obj_DrawVase(demo, cell, wire, shadow); break;
	case 22: Obj_DrawFish(demo, wire, shadow); break;
	case 23: Obj_DrawTorusRow(demo, wire, shadow); break;
	case 24: Obj_DrawComputer(demo, phase, cell, wire, shadow); break;
	case 25: Obj_DrawEnosi(demo, phase, wire, shadow); break;
	}
}
