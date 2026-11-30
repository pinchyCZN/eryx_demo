/*
 * The level map's two draws (docs/effects/level.txt 3, 4). The x87 runs
 * at 53-bit precision under MSVC's CRT, so the original's sums round as
 * these doubles do; where an expression's order is the original's, it
 * is kept. Every Math_RandUnit call is made whether or not its result
 * is used, as the original makes it: the sequence decides every cell.
 */
#include "demo.h"

#include <math.h>
#include <stdio.h>

#include "../core/crt.h"
#include "../core/gl1.h"
#include "../core/glut.h"
#include "../core/profile.h"

/* OURS. x to the n by repeated squaring, as MSVC inlines pow(x, int). */
double ipow(double x, unsigned n)
{
	double r = 1.0;

	for (;;) {
		if (n & 1) {
			r = r * x;
		}
		n >>= 1;
		if (n == 0) {
			break;
		}
		x = x * x;
	}
	return r;
}

/* OURS. The column a value lies in, as _ftol truncates, clamped to the map. */
static int column(double v)
{
	int c = (int)v;

	if (c < 400) {
		if (c < 0) {
			c = 0;
		}
	} else {
		c = 399;
	}
	return c;
}

/*
 * ORIGIN 0x00412120 Map_DrawCubes. Every cell of every column but the
 * last: a pulse and a wave from T, a cube where the grey map is above
 * 10, risen and fallen on timers seeded per cell, drawn when its column
 * is within X - 35 .. X + 45 and its height within -38 .. 38. The
 * heights of the cubes drawn go to demo->heights for Map_DrawObjects.
 */
void Map_DrawCubes(Eryx_Demo *demo, char wire)
{
	const double   pi = 3.141592653589793;
	double         glow, scroll;
	int            x0, x1, x, y;
	Profile::Scope scope(Profile::CUBES);

	Crt_Srand(0x392fa);
	scroll = demo->clock * 1.2;
	x0 = column(scroll - 35.0);
	x1 = column(scroll + 45.0);
	glow = Clamp01((g_rawClock - 31.0) * 0.2);
	for (x = 0; x < 399; x++) {
		double odds = 0.008, fx = (double)x, phase, pulse, p;
		float  r, g, b;

		phase = sin(fx * 0.282) * 0.3;
		p = sin(g_rawClock * pi + phase + 1.2);
		if (p < 0.0) {
			p = 0.0;
		}
		pulse = ipow(p, 8) * glow * 0.165;
		if (sin(g_rawClock * 12.0 + fx * 0.2) < 0.0) {
			pulse = 0.0;
		}
		if (80.0 <= fx) {
			if (236.0 <= fx) {
				odds = 0.0;
				if (!wire) {
					r = -0.86f, g = -0.9f, b = -0.97f;
				} else {
					r = (float)(pulse + 0.19), g = 0.14f, b = 0.13f;
				}
			} else if (!wire) {
				r = -1.0f, g = -0.9f, b = -0.7f;
			} else {
				r = 0.1f, g = 0.1f, b = (float)(pulse + 0.27);
			}
		} else {
			odds = 0.005;
			if (!wire) {
				r = -0.9f, g = -0.9f, b = -0.99f;
			} else {
				r = g = b = (float)(pulse + 0.15);
			}
		}
		gl1::Color3f(r, g, b);
		for (y = 49; y >= 0; y--) {
			size_t cell = (size_t)(49 - y) * 400 + (size_t)x;
			double s, a, c, wave, base, green, blue, offset;
			int    grey;

			s = sin((double)y * 0.261) * 0.3;
			a = sin(s + g_rawClock * pi + phase + 1.6);
			if (a < 0.0) {
				a = 0.0;
			}
			c = sin(g_rawClock * 6.283185307179586 + s + phase + 1.0);
			if (c < 0.0) {
				c = 0.0;
			}
			wave = ipow(a, 9) * glow * 0.7 - ipow(c, 5) * glow * 0.2;
			base = g_rawClock * pi + phase;
			a = sin(1.0 + base);
			if (a < 0.0) {
				a = 0.0;
			}
			green = ipow(a, 2) * glow * 0.0;
			a = sin(base + 1.2);
			if (a < 0.0) {
				a = 0.0;
			}
			blue = ipow(a, 3) * glow * 0.0;
			if (Math_RandUnit() < 0.8) {
				blue = 0.0;
			}
			if (Math_RandUnit() < odds) {
				if (!wire) {
					double v = wave * 0.3;

					gl1::Color3f((float)(v - 1.0), (float)((green + v) - 1.0),
					             (float)((blue + v) - 1.0));
				} else {
					double v = wave * 0.4;

					gl1::Color3f((float)(v + 0.1), (float)(0.25 + v), (float)(0.25 + v));
				}
			}
			offset = wire ? 0.02 : 0.0;
			grey = demo->mapGrey[cell * 3];
			if (10 < grey) {
				double tilt = ((double)grey - 128.0) * 0.04, h = 0.0, size, gate, t, f;
				double two = 2.0, ax, ay, lift;

				size = ipow(Math_RandUnit(), 3) * 3.0 + 1.0;
				gate = Clamp01((demo->clock * 0.5555555555555556 - 39.5) * 1.1);
				if (Math_RandUnit() < (1.0 - gate) * 0.35 + 0.6) {
					t = Clamp01((demo->clock * 0.404 - fx * 0.34) * size * 0.2);
					h = Math_Ease(&t, &two) * -40.0;
				}
				gate = Clamp01((demo->clock * 0.5555555555555556 - 144.0) * 0.4);
				if ((1.0 - gate) + 0.25 <= Math_RandUnit()) {
					f = h;
				} else {
					t = Clamp01((demo->clock * 0.404 - (double)(x - 24) * 0.34) * size * 0.2);
					f = (69.0 - Math_Ease(&t, &two) * 69.0) + h;
				}
				h = f + wave;
				ax = Math_RandUnit();
				ay = Math_RandUnit();
				Math_RandUnit();
				if (x0 < x && x < x1 && -38.0 < h && h < 38.0) {
					gl1::PushMatrix();
					lift = tilt * 0.5 + h + offset;
					gl1::Translatef((float)x, (float)lift, (float)((double)(y - 25) + offset));
					if (tilt < 0.0) {
						gl1::Translatef(0.0f, (float)(tilt * 0.5), 0.0f);
					}
					demo->heights[cell] = lift;
					gl1::Scalef(1.0f, (float)(fabs(tilt) + 1.0), 1.0f);
					if (-20.0 < tilt) {
						gl1::Rotatef((float)(h * 20.0), (float)ax, (float)ay, 0.0f);
					}
					if (!wire) {
						glut_SolidCube(1.0);
					} else {
						glut_WireCube(1.0);
					}
					gl1::PopMatrix();
				}
			}
		}
	}
}

/* OURS. When set, each object draw's arguments are written here (tools/framecheck.py --calls). */
FILE *g_objectLog;

/* The object keys, in Map_DrawObjects' order of testing (formats/map2.txt 4). */
static const unsigned char k_keys[25][3] = {
	{ 0xff, 0x00, 0x00 }, { 0x00, 0x00, 0xff }, { 0x00, 0xff, 0x00 }, { 0xff, 0xff, 0x00 },
	{ 0x00, 0xff, 0xff }, { 0xff, 0x00, 0xff }, { 0xff, 0x80, 0x80 }, { 0xc0, 0xff, 0x00 },
	{ 0xc0, 0xc0, 0xff }, { 0xff, 0xc0, 0x40 }, { 0x40, 0x40, 0xc0 }, { 0xff, 0x40, 0x40 },
	{ 0x80, 0xff, 0xc0 }, { 0xff, 0x40, 0xc0 }, { 0x40, 0xc0, 0xc0 }, { 0x40, 0xff, 0xff },
	{ 0xb4, 0xff, 0xff }, { 0xb4, 0x00, 0x40 }, { 0x00, 0x40, 0xb4 }, { 0x50, 0x00, 0x50 },
	{ 0x50, 0xff, 0x40 }, { 0x50, 0x40, 0x50 }, { 0x50, 0xff, 0x28 }, { 0x32, 0x50, 0x32 },
	{ 0x32, 0xff, 0x32 }
};

/*
 * ORIGIN 0x004180a0 Map_DrawObjects. The columns from X - 65 to X + 65
 * + 55 x clamp01((C - 120) x 0.4), rows 49 down to 0. A key pixel
 * names an object; ids 1, 3, 5, 13, 21, 25 outside X +- 26, and 2, 4,
 * 6, 10, 14, 16, 19, 20, 22, 23 outside X +- 35, end the column. Ids 9,
 * 12, 21, 22 move along x; the object stands on the cube heights there
 * - ids 1, 3, 6, 13 only, the rest at 1 - and the shadow pass flattens
 * it. The original's chain of key tests is the table k_keys; no two
 * keys are equal, so the last match it keeps is the only one. Left out:
 * the column and row it stores at demo+0x1586c, +0x15870, never read.
 */
void Map_DrawObjects(Eryx_Demo *demo, char wire, char shadow)
{
	double         scroll, ext;
	int            lo, hi, near0, near1, mid0, mid1, x, y, k;
	Profile::Scope scope(Profile::OBJECTS);

	Crt_Srand(0x392fa);
	scroll = demo->clock * 1.2;
	lo = column(scroll - 65.0);
	ext = Clamp01((demo->clock - 120.0) * 0.4);
	hi = column((double)(int)(ext * 55.0 + 65.0) + scroll);
	near0 = column(scroll - 26.0);
	near1 = column(scroll + 26.0);
	mid0 = column(scroll - 35.0);
	mid1 = column(scroll + 35.0);
	for (x = lo; x < hi; x++) {
		for (y = 49; y >= 0; y--) {
			const unsigned char *key = &demo->mapKeys[((size_t)(49 - y) * 400 + (size_t)x) * 3];
			size_t               row = (size_t)(49 - y) * 400;
			double               offset = wire ? 0.02 : 0.0, fx, s, a, b, h, h0, phase;
			int                  id = -1, cx;
			float                z;

			for (k = 0; k < 25; k++) {
				if (key[0] == k_keys[k][0] && key[1] == k_keys[k][1] && key[2] == k_keys[k][2]) {
					id = k + 1;
				}
			}
			if (id == 1 || id == 3 || id == 5 || id == 13 || id == 21 || id == 25) {
				if (x < near0 || x > near1) {
					break;
				}
			} else if (id == 2 || id == 4 || id == 6 || id == 10 || id == 14 || id == 16 ||
			           id == 19 || id == 20 || id == 22 || id == 23) {
				if (x < mid0 || x > mid1) {
					break;
				}
			}
			fx = (double)x;
			if (id == 22) {
				s = demo->clock * 0.5555555555555556;
				a = Clamp01((s - 130.0) * 0.3);
				b = Clamp01((s - 136.0) * 0.6);
				fx = (((a * 60.0 - b * 60.0) + 464.0) - demo->clock * 2.1) + fx;
			} else if (id == 21) {
				s = demo->clock * 0.5555555555555556;
				a = Clamp01((s - 130.0) * 0.3);
				b = Clamp01((s - 137.0) * 0.6);
				fx = (a * 0.0 - b * 0.0) + fx;
			} else if (id == 12) {
				fx = (216.0 - (sin((double)y * 1.32) * 0.3 + 1.2) * demo->clock * 0.73) + (double)x;
			} else if (id == 9) {
				fx = (212.0 - demo->clock * 0.8) + (double)x;
			}
			if (399.0 < fx) {
				fx = 399.0;
			} else if (fx < 0.0) {
				fx = 0.0;
			}
			cx = (int)fx;
			if (id < 0) {
				continue;
			}
			gl1::PushMatrix();
			if (!wire) {
				gl1::Color3f(-1.0f, -1.0f, -0.6f);
				if (id == 1) {
					gl1::Color3f(-1.0f, -1.0f, -0.6f);
				}
			}
			h0 = demo->heights[(size_t)cx + row];
			h = (fx - (double)cx) * (demo->heights[(size_t)cx + row + 1] - h0) + h0;
			z = (float)((double)(y - 25) + offset);
			if (!(id == 1 || id == 3 || id == 6 || id == 13)) {
				h = h * 0.0;
			}
			gl1::Translatef((float)fx, (float)(h + 1.0), z);
			if (shadow) {
				if (id == 22) {
					gl1::Scalef(1.0f, 2.0f, 1.0f);
					gl1::Translatef(-3.0f, 0.0f, -1.2f);
				} else if (id == 24) {
					gl1::Scalef(1.0f, 1.0f, 1.0f);
					gl1::Translatef(-1.8f, 0.0f, -1.8f);
				} else if (id == 20) {
					gl1::Translatef(0.0f, 0.0f, -1.2f);
				} else {
					float sy;

					if (id == 8) {
						gl1::Translatef(0.0f, 0.0f, -1.9f);
						sy = 1.9f;
					} else if (id == 7) {
						gl1::Translatef(-7.0f, 0.0f, -1.9f);
						sy = 1.1f;
					} else {
						gl1::Rotatef(60.0f, 0.0f, 0.0f, 1.0f);
						sy = 2.0f;
					}
					gl1::Scalef(1.0f, sy, 1.0f);
				}
				gl1::Color3f(0.3f, 0.3f, 0.3f);
			}
			phase = ((demo->clock * 1.2 - fx) - (double)y * 0.4 + 4.0) * -0.2;
			if (g_objectLog != NULL) {
				fprintf(g_objectLog, "%.17g %d %d %d %d\n", phase, y * 400 + x, id, wire,
				        shadow);
			}
			Obj_DrawById(demo, phase, y * 400 + x, id, wire, shadow);
			gl1::PopMatrix();
		}
	}
}
