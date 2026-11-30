/*
 * The demo's data: its vector and face types, the shared context's
 * texture table, and the demo object g_demo - the members the release
 * reaches, each with its offset in the original (Eryx_Demo, Eryx_Ctx in
 * reverse/exports/eryx/struct_map.txt). The rest of both is left out
 * (docs/overview.txt 5.5).
 */
#ifndef ERYX_DEMO_H
#define ERYX_DEMO_H

#include <stdio.h>

#include <vector>

#include "../core/glapi.h"
#include "../core/types.h"

/* Eryx_Vec4: w tags state - 1 from Mesh_LoadObj, 2 once normalised. */
struct Eryx_Vec4 {
	int   w;
	float x, y, z;
};

/* Eryx_Face: four corners, copies; a triangle repeats its third. */
struct Eryx_Face {
	Eryx_Vec4 v[4];
};

/* A mesh slot: one face list per .obj object. */
typedef std::vector<std::vector<Eryx_Face> > Eryx_Mesh;

/*
 * Eryx_Spline (0x4c bytes, Spline_Construct): points, radii (in x) and a
 * third list, the channels Spline_EvalPointRadius evaluates, and the
 * point count. A fourth list at +0x30 is never filled.
 */
struct Eryx_Spline {
	std::vector<Eryx_Vec4> points;   /* +0x04 */
	std::vector<Eryx_Vec4> radii;    /* +0x14 */
	std::vector<Eryx_Vec4> third;    /* +0x24 */
	int                    channels; /* +0x40 */
	char                   closed;   /* +0x44 */
	int                    count;    /* +0x48 */
};

/* GLYPHMETRICSFLOAT, as wglUseFontOutlinesA fills it. */
struct Eryx_GlyphMetrics {
	float gmfBlackBoxX, gmfBlackBoxY, gmfptGlyphOriginX, gmfptGlyphOriginY;
	float gmfCellIncX, gmfCellIncY;
};

/*
 * Eryx_Ctx. textures is +0x13638, indexed by textureBase + id for ids
 * below 85000; the release uses 10 - 12. Divergence: 32 entries, not
 * the original's 300,000.
 */
struct Eryx_Ctx {
	Eryx_GlyphMetrics glyphs[256];   /* +0x1c */
	GLuint            fontListBase;  /* +0x181c */
	Eryx_Vec4 lightPos;          /* +0x1820 */
	double    lightAmbient[3];   /* +0x1830 */
	Eryx_Vec4 eye;               /* +0x1848 */
	Eryx_Vec4 centre;            /* +0x1858 */
	Eryx_Vec4 up;                /* +0x1868 */
	double    matAmbient[3];     /* +0x18d8 */
	double    matDiffuse[3];     /* +0x18f0 */
	double    alpha;             /* +0x1988 */
	GLuint    textures[32];      /* +0x13638 */
	int       textureBase;       /* +0x1385b8 */
	double    fovAdd;            /* +0x231630 */
	double    zNear, zFar;       /* +0x231638 */
};

/* Ctx_Construct's values (0x004085e0) for the members above (structs/ctx.txt). */
void Ctx_Construct(Eryx_Ctx *ctx);

void Ctx_SetCamera(Eryx_Ctx *ctx, const double *ex, const double *ey, const double *ez,
                   const double *cx, const double *cy, const double *cz, const double *ux,
                   const double *uy, const double *uz);
void Ctx_ApplyCamera(Eryx_Ctx *ctx);
void Ctx_SetLight(Eryx_Ctx *ctx, const double *x, const double *y, const double *z,
                  const double *ar, const double *ag, const double *ab);
void Ctx_ApplyLight(Eryx_Ctx *ctx);
void Ctx_SetMaterial(Eryx_Ctx *ctx, const double *ar, const double *ag, const double *ab,
                     const double *dr, const double *dg, const double *db);
void Ctx_ApplyMaterial(Eryx_Ctx *ctx);
void Ctx_ResetState(Eryx_Ctx *ctx);
void Ctx_BindTexture(Eryx_Ctx *ctx, int id);
void Ctx_BeginFrame(Eryx_Ctx *ctx);

bool   Font_BuildOutlines(Eryx_Ctx *ctx);
void   Font_DrawLoading(int width, int height);
double Font_TextWidth(const Eryx_Ctx *ctx, const char *fmt, ...);
void   Viewer_Apply(const Eryx_Ctx *ctx);
void   Retained_Prepare(const struct Eryx_Demo *demo);
void   Font_Print(const Eryx_Ctx *ctx, const char *fmt, ...);

enum { MESH_SLOTS = 19 };

/*
 * Eryx_Demo, the demo object (0x15878 bytes in the original). No
 * Demo_Construct (0x004094e0): no member it sets is read by a frame,
 * and +0x4, +0x30 and +0x38 are written and never read
 * (docs/subsystems/framework.txt 9).
 */
struct Eryx_Demo {
	std::vector<double> randTable;   /* +0x8   100 Math_RandUnit doubles per map cell */
	std::vector<u8>     mapGrey;     /* +0x10  map2.bmp, its coloured pixels rewritten */
	std::vector<u8>     mapKeys;     /* +0x14  map2.bmp as read: the object keys */
	std::vector<double> heights;     /* +0x18  Map_DrawCubes' per-cell heights */
	double              clock;       /* +0x28  C, scene time x 1.8 */
	int                 texBase;     /* +0xe64 */
	Eryx_Mesh           meshes[MESH_SLOTS];   /* +0x1573c, 16 bytes apart */
	Eryx_Ctx           *ctx;         /* +0x156d4  &g_ctx, stored by Demo_Render */
};

/* The mesh slots, by their offset in the original. */
enum {
	MESH_CUBE2, MESH_GATE, MESH_TERMINAL, MESH_TWIRL, MESH_ENOSI, MESH_COMPRESSOR, MESH_DOME,
	MESH_XERIA, MESH_TARKUS1, MESH_ERYX, MESH_ENTRANCE, MESH_VASE, MESH_ROACH, MESH_LIGHT,
	MESH_WALL, MESH_FISH, MESH_BRIDGE, MESH_FINALLE, MESH_COMPUTER
};

/* False, with what failed in error, when a file the release ships is missing or bad. */
bool Demo_Load(Eryx_Demo *demo, Eryx_Ctx *ctx, const char **error);
void Demo_Render(Eryx_Demo *demo, const double *frameDt, Eryx_Ctx *ctx);

/* 0x0068c628: T, the frame times summed since Demo_Load. */
extern double g_rawClock;

double Math_RandUnit(void);
Eryx_Vec4 *Vec4_Sub(const Eryx_Vec4 *a, const Eryx_Vec4 *b, Eryx_Vec4 *out);
Eryx_Vec4 *Vec4_Add(const Eryx_Vec4 *a, const Eryx_Vec4 *b, Eryx_Vec4 *out);
Eryx_Vec4 *Vec4_Cross(const Eryx_Vec4 *a, const Eryx_Vec4 *b, Eryx_Vec4 *out);
Eryx_Vec4 *Vec4_Normalize(Eryx_Vec4 *v);
Eryx_Vec4 *Vec4_Scale(const Eryx_Vec4 *a, const float *s, Eryx_Vec4 *out);
void       Mat3_FromEuler(double *m, double a, double b, double c);
Eryx_Vec4 *maybe_Mat4d_MulVec4(const double *m, const Eryx_Vec4 *v, Eryx_Vec4 *out);
Eryx_Vec4 *maybe_Mat4d_TransformVec4(const double *m, Eryx_Vec4 *out, const Eryx_Vec4 *v);
void       Vec4_RotateEuler(Eryx_Vec4 *v, const double *a, const double *b, const double *c);
void       Spline_Construct(Eryx_Spline *sp);
void       Spline_Clear(Eryx_Spline *sp);
void       Spline_Eval(const Eryx_Spline *sp, float t, Eryx_Vec4 *out);
void       Spline_EvalPointRadius(const Eryx_Spline *sp, float t, Eryx_Vec4 *point,
                                  Eryx_Vec4 *radius, Eryx_Vec4 *third);
void       Spline_DrawTube(Eryx_Spline *sp, const Eryx_Vec4 *up, const double *t0, const double *t1,
                           int segments, int sides);
double Math_Ease(const double *x, const double *p);
double ipow(double x, unsigned n);
double Clamp01(double v);
void   Map_DrawCubes(Eryx_Demo *demo, char wire);
void   Map_DrawObjects(Eryx_Demo *demo, char wire, char shadow);
void   Obj_DrawById(Eryx_Demo *demo, double phase, int cell, int id, char wire, char shadow);

/* OURS. When set, Map_DrawObjects writes each object draw's arguments here. */
extern FILE *g_objectLog;
void Tex_SetDefaultLinear(Eryx_Ctx *ctx);

#endif
