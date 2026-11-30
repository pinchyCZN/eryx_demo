/*
 * The Vec4 and 3x3 rotation helpers of the linked maths code
 * (subsystems/libraries.txt): x87 at 53-bit precision, so each result
 * is a double rounded to float where it is stored.
 */
#include "demo.h"

#include <math.h>

/* ORIGIN 0x00432b10 Vec4_Sub */
Eryx_Vec4 *Vec4_Sub(const Eryx_Vec4 *a, const Eryx_Vec4 *b, Eryx_Vec4 *out)
{
	if (a->w != 0 && b->w != 0) {
		out->x = (float)((double)a->x - b->x);
		out->y = (float)((double)a->y - b->y);
		out->w = 1;
		out->z = (float)((double)a->z - b->z);
		return out;
	}
	out->w = 1;
	out->x = out->y = out->z = 0.0f;
	return out;
}

/* ORIGIN 0x00432b90 Vec4_Cross. Each component rounded once, at its store. */
Eryx_Vec4 *Vec4_Cross(const Eryx_Vec4 *a, const Eryx_Vec4 *b, Eryx_Vec4 *out)
{
	if (a->w != 0 && b->w != 0) {
		out->x = (float)((double)b->z * a->y - (double)b->y * a->z);
		out->y = (float)((double)b->x * a->z - (double)a->x * b->z);
		out->w = 1;
		out->z = (float)((double)a->x * b->y - (double)b->x * a->y);
		return out;
	}
	out->w = 1;
	out->x = out->y = out->z = 0.0f;
	return out;
}

/*
 * ORIGIN 0x00432ca0 Vec4_Normalize. Only a w of 1 is normalised, and w
 * becomes 2. The squares are summed z, y, x; below 1e-08 (0x004443d8)
 * the vector is zeroed.
 */
Eryx_Vec4 *Vec4_Normalize(Eryx_Vec4 *v)
{
	double len, inv;

	if (v->w != 1) {
		return v;
	}
	len = sqrt(((double)v->z * v->z + (double)v->y * v->y) + (double)v->x * v->x);
	if (len < 1e-08) {
		v->x = v->y = v->z = 0.0f;
		v->w = 2;
		return v;
	}
	inv = 1.0 / len;
	v->w = 2;
	v->x = (float)(inv * v->x);
	v->y = (float)(inv * v->y);
	v->z = (float)(inv * v->z);
	return v;
}

/* ORIGIN 0x00432c30 Vec4_Scale */
Eryx_Vec4 *Vec4_Scale(const Eryx_Vec4 *a, const float *s, Eryx_Vec4 *out)
{
	if (a->w != 0) {
		out->x = (float)((double)a->x * *s);
		out->y = (float)((double)a->y * *s);
		out->z = (float)((double)a->z * *s);
		out->w = a->w;
		return out;
	}
	out->w = 1;
	out->x = out->y = out->z = 0.0f;
	return out;
}

/* ORIGIN 0x00432a90 Vec4_Add */
Eryx_Vec4 *Vec4_Add(const Eryx_Vec4 *a, const Eryx_Vec4 *b, Eryx_Vec4 *out)
{
	if (a->w != 0 && b->w != 0) {
		out->x = (float)((double)a->x + b->x);
		out->y = (float)((double)a->y + b->y);
		out->w = 1;
		out->z = (float)((double)a->z + b->z);
		return out;
	}
	out->w = 1;
	out->x = out->y = out->z = 0.0f;
	return out;
}

/*
 * ORIGIN 0x00432730 Mat3_FromEuler. The rows of a 4 x 4 double matrix
 * (only the upper 3 x 3 written): Rx(a) Ry(b) Rz(c) in the form the code
 * multiplies it out.
 */
void Mat3_FromEuler(double *m, double a, double b, double c)
{
	double c1 = cos(a), s1 = sin(a), c2 = cos(b), s2 = sin(b), c3 = cos(c), s3 = sin(c);
	double s3s2 = s3 * s2;

	m[0] = c3 * c2;
	m[1] = -(s3 * c2);
	m[2] = s2;
	m[4] = c3 * s2 * s1 + s3 * c1;
	m[5] = c3 * c1 - s3s2 * s1;
	m[6] = -(c2 * s1);
	m[8] = s3 * s1 - c3 * s2 * c1;
	m[9] = s3s2 * c1 + c3 * s1;
	m[10] = c2 * c1;
}

/* ORIGIN 0x004329b0 maybe_Mat4d_MulVec4. v by the upper 3 x 3; w becomes 1. */
Eryx_Vec4 *maybe_Mat4d_MulVec4(const double *m, const Eryx_Vec4 *v, Eryx_Vec4 *out)
{
	float x = (float)(((double)v->y * m[1] + (double)v->z * m[2]) + (double)v->x * m[0]);
	float y = (float)(((double)v->y * m[5] + (double)v->x * m[4]) + (double)v->z * m[6]);
	float z = (float)(((double)v->y * m[9] + (double)v->x * m[8]) + (double)v->z * m[10]);

	out->w = 1;
	out->x = x;
	out->y = y;
	out->z = z;
	return out;
}

/* ORIGIN 0x00432a30 maybe_Mat4d_TransformVec4 */
Eryx_Vec4 *maybe_Mat4d_TransformVec4(const double *m, Eryx_Vec4 *out, const Eryx_Vec4 *v)
{
	Eryx_Vec4 r;

	*out = *maybe_Mat4d_MulVec4(m, v, &r);
	return out;
}

/* ORIGIN 0x004013d0 Vec4_RotateEuler. v in place by Mat3_FromEuler(a, b, c). */
void Vec4_RotateEuler(Eryx_Vec4 *v, const double *a, const double *b, const double *c)
{
	double    m[16];
	Eryx_Vec4 r;

	Mat3_FromEuler(m, *a, *b, *c);
	*v = *maybe_Mat4d_TransformVec4(m, &r, v);
}
