/*
 * The spline the tube objects build (effects/level.txt 4.3): Catmull-Rom
 * through a list of points, a radius per point in a second list, swept
 * into a tube by Spline_DrawTube. The fraction stays in an x87 register
 * at double precision; only its square is stored, as a float.
 */
#include "demo.h"

#include <math.h>

#include "../core/gl1.h"

/* the ring tables Spline_DrawTube fills: 0x0068c648, 0x0068d5e8 */
static float g_tubeSin[1000];
static float g_tubeCos[1000];

/* ORIGIN 0x00402020 Spline_Construct. Closed until a caller says not. */
void Spline_Construct(Eryx_Spline *sp)
{
	Spline_Clear(sp);
	sp->closed = 1;
}

/* ORIGIN 0x00401cf0 Spline_Clear. No points, three channels. */
void Spline_Clear(Eryx_Spline *sp)
{
	sp->count = 0;
	sp->channels = 3;
	sp->third.clear();
	sp->radii.clear();
	sp->points.clear();
}

/*
 * OURS. List element k. Past the end only for two points, where
 * Spline_EvalPointRadius's s = 0 case reads element 2 - beyond the
 * vector in the original too - with a fraction of 0, which multiplies
 * it out of the result.
 */
static const Eryx_Vec4 &at(const std::vector<Eryx_Vec4> &v, unsigned k)
{
	static const Eryx_Vec4 none = { 1, 0.0f, 0.0f, 0.0f };

	return k < v.size() ? v[k] : none;
}

/* OURS. One Catmull-Rom component, tangents 0.5, in the code's order. */
static float catmull(double frac, float f2, float a, float p1, float p2, float b)
{
	double m1 = ((double)p2 - a) * 0.5;
	double m2 = ((double)b - p1) * 0.5;
	double A = ((((double)p1 + p1) - ((double)p2 + p2)) + m2) + m1;
	double B = (((double)p2 * 3.0 - (double)p1 * 3.0) - (m1 + m1)) - m2;

	return (float)((m1 * frac + (B + A * frac) * f2) + p1);
}

/* OURS. x, y and z of out from list l at indices i0 .. i3; w untouched. */
static void curve(const std::vector<Eryx_Vec4> &l, unsigned i0, unsigned i1, unsigned i2,
                  unsigned i3, double frac, float f2, Eryx_Vec4 *out)
{
	const Eryx_Vec4 &a = at(l, i0), &p1 = at(l, i1), &p2 = at(l, i2), &b = at(l, i3);

	out->x = catmull(frac, f2, a.x, p1.x, p2.x, b.x);
	out->y = catmull(frac, f2, a.y, p1.y, p2.y, b.y);
	out->z = catmull(frac, f2, a.z, p1.z, p2.z, b.z);
}

/* OURS. The open spline's index clamp: min(k, n - 1), then below 1 is 0. */
static unsigned clamp_index(int k, int n)
{
	int v = n - 1 <= k ? n - 1 : k;

	return (unsigned short)(v < 1 ? 0 : v);
}

/*
 * ORIGIN 0x00431210 Spline_Eval. The point at t. Open: indices clamped,
 * past the last point the last point, before 0 the first. Closed (and
 * near either end): t moved by 10000 n and indices taken mod n.
 */
void Spline_Eval(const Eryx_Spline *sp, float t, Eryx_Vec4 *out)
{
	int      n = sp->count;
	int      i, s;
	unsigned i0, i1, i2, i3;
	double   frac;
	float    f2;

	if (!sp->closed) {
		i = (int)t;
		frac = (double)t - (double)i;
		s = i;
		if ((double)(n - 2) <= t || t <= 2.0f) {
			if ((float)n < t) {
				frac = 1.0;
			}
			if (t < 0.0f) {
				frac = 0.0;
			}
			s = clamp_index(i, n);
		}
	} else if ((double)(n - 2) <= t || t <= 2.0f) {
		double x = (double)(n * 10000) + t;

		/* the index from the unrounded sum, the fraction from its float */
		t = (float)x;
		i = (int)x;
		s = i % n;
		frac = (double)t - (double)i;
	} else {
		i = (int)t;
		s = i;
		frac = (double)t - (double)i;
	}
	short ss = (short)s;

	if (!sp->closed) {
		i0 = clamp_index(ss - 1, n);
		i1 = clamp_index(ss, n);
		i2 = clamp_index(ss + 1, n);
		i3 = clamp_index(ss + 2, n);
	} else if (ss < n - 2 && ss > 0) {
		i0 = (unsigned short)(s - 1), i1 = (unsigned short)s;
		i2 = (unsigned short)(s + 1), i3 = (unsigned short)(s + 2);
	} else if (ss == 0) {
		i0 = (unsigned short)((i - 1) % n), i1 = 0, i2 = 1, i3 = 2;
	} else {
		i0 = (unsigned short)(s - 1), i1 = (unsigned short)s;
		i2 = (unsigned short)((ss + 1) % n), i3 = (unsigned short)((ss + 2) % n);
	}
	f2 = (float)(frac * frac);
	curve(sp->points, i0, i1, i2, i3, frac, f2, out);
	if (!sp->closed) {
		if ((float)n < t) {
			*out = sp->points[(unsigned)(n - 1)];
		}
		if (t < 0.0f) {
			*out = sp->points[0];
		}
	}
}

/*
 * ORIGIN 0x00431680 Spline_EvalPointRadius. The point, and by the
 * channel count the radius vector and the third list's, at t - always
 * as a closed spline: within 2 of either end t is moved by 10000 n,
 * unrounded here, and the indices wrap. No points: all three are
 * (100, 0, 0).
 */
void Spline_EvalPointRadius(const Eryx_Spline *sp, float t, Eryx_Vec4 *point, Eryx_Vec4 *radius,
                            Eryx_Vec4 *third)
{
	int      n = sp->count;
	int      i, s;
	unsigned i0, i1, i2, i3;
	double   frac;
	float    f2;

	if (sp->points.empty()) {
		static const Eryx_Vec4 none = { 1, 100.0f, 0.0f, 0.0f };

		*point = *radius = *third = none;
		return;
	}
	if (n <= 1) {
		return;
	}
	if ((double)(n - 2) <= t || t <= 2.0f) {
		double x = (double)(n * 10000) + t;

		i = (int)x;
		s = i % n;
		frac = x - (double)i;
	} else {
		i = (int)t;
		s = i;
		frac = (double)t - (double)i;
	}
	short ss = (short)s;

	if (ss < n - 2 && ss > 0) {
		i0 = (unsigned short)(s - 1), i1 = (unsigned short)s;
		i2 = (unsigned short)(s + 1), i3 = (unsigned short)(s + 2);
	} else if (ss == 0) {
		i0 = (unsigned short)((i - 1) % n), i1 = 0, i2 = 1, i3 = 2;
	} else {
		i0 = (unsigned short)(s - 1), i1 = (unsigned short)s;
		i2 = (unsigned short)((ss + 1) % n), i3 = (unsigned short)((ss + 2) % n);
	}
	f2 = (float)(frac * frac);
	curve(sp->points, i0, i1, i2, i3, frac, f2, point);
	if (2 < sp->channels) {
		curve(sp->third, i0, i1, i2, i3, frac, f2, third);
	}
	if (1 < sp->channels) {
		curve(sp->radii, i0, i1, i2, i3, frac, f2, radius);
	}
}

/* OURS. A ring's frame: binormal = norm(T x up), then n = T x b, b = n x T, both normalised. */
static void frame(const Eryx_Vec4 *tangent, const Eryx_Vec4 *up, Eryx_Vec4 *n, Eryx_Vec4 *b)
{
	Eryx_Vec4 r;

	*n = *up;
	*b = *Vec4_Cross(tangent, n, &r);
	*b = *Vec4_Normalize(b);
	*n = *Vec4_Cross(tangent, b, &r);
	*b = *Vec4_Cross(n, tangent, &r);
	*n = *Vec4_Normalize(n);
	*b = *Vec4_Normalize(b);
}

/* OURS. base + n s + b c, summed in the code's order. */
static Eryx_Vec4 ring_point(const Eryx_Vec4 *base, const Eryx_Vec4 *n, const Eryx_Vec4 *b, float s,
                            float c)
{
	Eryx_Vec4 ns, bc, sum, out;

	Vec4_Scale(b, &c, &bc);
	Vec4_Scale(n, &s, &ns);
	Vec4_Add(base, &ns, &sum);
	Vec4_Add(&sum, &bc, &out);
	return out;
}

/*
 * ORIGIN 0x00419f40 Spline_DrawTube. A tube of `sides` sides along the
 * spline from t0 to t1 in `segments` steps: per step one
 * GL_TRIANGLE_STRIP joining a ring at t (point and radius by
 * Spline_EvalPointRadius) to one at t + dt (the point by Spline_Eval,
 * the radius by Spline_EvalPointRadius), each framed by its own tangent
 * and up. Steps: segments + segments (t1 - trunc t1) / t1, truncated.
 */
void Spline_DrawTube(Eryx_Spline *sp, const Eryx_Vec4 *up, const double *t0, const double *t1,
                     int segments, int sides)
{
	int       t1i = (int)*t1, t0i = (int)*t0;
	double    frac1 = *t1 - (double)t1i;
	double    step = -6.283185307179586 / (double)sides;
	double    dt, ta, tb, tc, r0, r1;
	Eryx_Vec4 p0 = { 1, 0.0f, 0.0f, 0.0f }, p1 = p0, rad = p0, third = p0, r;
	int       k, rings;

	for (k = 0; k < sides + 1; k++) {
		g_tubeSin[k] = (float)sin((double)k * step);
		g_tubeCos[k] = (float)cos((double)k * step);
	}
	dt = (double)(t1i - t0i) / (double)segments;
	ta = *t0;
	tb = dt + *t0;
	tc = (dt + dt) + *t0;
	rings = (int)(((double)segments / *t1) * frac1 + (double)segments);
	for (; rings > 0; rings--) {
		Eryx_Vec4 t0v, n0, b0, t1v, n1, b1, n0u, b0u, n1u, b1u;
		float     f;

		sp->channels = 2;
		Spline_EvalPointRadius(sp, (float)ta, &p0, &rad, &third);
		r0 = rad.x;
		Spline_EvalPointRadius(sp, (float)tb, &p1, &rad, &third);
		r1 = rad.x;
		Spline_Eval(sp, (float)tb, &p1);
		Spline_Eval(sp, (float)tc, &rad);
		t0v = *Vec4_Sub(&p1, &p0, &r);
		Vec4_Normalize(&t0v);
		frame(&t0v, up, &n0, &b0);
		t1v = *Vec4_Sub(&rad, &p1, &r);
		Vec4_Normalize(&t1v);
		frame(&t1v, up, &n1, &b1);
		b0u = b0, n0u = n0, n1u = n1, b1u = b1;
		f = (float)r0;
		Vec4_Scale(&n0, &f, &n0);
		f = (float)r1;
		Vec4_Scale(&n1, &f, &n1);
		f = (float)r0;
		Vec4_Scale(&b0, &f, &b0);
		f = (float)r1;
		Vec4_Scale(&b1, &f, &b1);
		ta += dt;
		tb += dt;
		tc += dt;
		gl1::Begin(GL_TRIANGLE_STRIP);
		for (k = 0; k < sides + 1; k++) {
			float     s = g_tubeSin[k], c = g_tubeCos[k];
			Eryx_Vec4 v0 = ring_point(&p0, &n0, &b0, s, c);
			Eryx_Vec4 v1 = ring_point(&p1, &n1, &b1, s, c);
			Eryx_Vec4 a, b, m0, m1;

			Vec4_Add(Vec4_Scale(&n0u, &s, &a), Vec4_Scale(&b0u, &c, &b), &m0);
			Vec4_Add(Vec4_Scale(&n1u, &s, &a), Vec4_Scale(&b1u, &c, &b), &m1);
			gl1::Normal3f(m0.x, m0.y, m0.z);
			gl1::Vertex3f(v0.x, v0.y, v0.z);
			gl1::Normal3f(m1.x, m1.y, m1.z);
			gl1::Vertex3f(v1.x, v1.y, v1.z);
		}
		gl1::End();
	}
}
