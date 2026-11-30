/*
 * The outline font: Font_BuildOutlines' 123 glyph lists, and
 * Font_TextWidth and Font_Print over them; and the loading screen in
 * the same font. docs/effects/level.txt 4.1, docs/subsystems/port.txt
 * 3.3.
 */
#include "demo.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "../core/file.h"
#include "../core/gl1.h"
#include "../core/outline.h"

/*
 * ORIGIN 0x0040a700 Font_TextWidth. printf-style; the gmfCellIncX of
 * each character summed, -1 for no text. Divergence: a character above
 * 0x7f indexes the table unsigned, where the original's signed index
 * read before it.
 */
double Font_TextWidth(const Eryx_Ctx *ctx, const char *fmt, ...)
{
	char    text[256];
	va_list ap;
	double  w = 0.0;
	size_t  i;

	if (fmt == NULL) {
		return -1.0;
	}
	va_start(ap, fmt);
	vsprintf(text, fmt, ap);
	va_end(ap);
	for (i = 0; i < strlen(text); i++) {
		w = w + ctx->glyphs[(unsigned char)text[i]].gmfCellIncX;
	}
	return w;
}

/*
 * ORIGIN 0x0040a570 Font_Print. printf-style: shifts by the width *
 * -0.5 and then by the length * 0.03, and draws each character's list
 * followed by a -0.01 step. glListBase does not apply to glCallList,
 * so list c + 1 is character c only because the lists start at 1. A
 * NULL text leaves the matrix pushed, as the original does.
 */
void Font_Print(const Eryx_Ctx *ctx, const char *fmt, ...)
{
	char    text[256];
	va_list ap;
	double  w = 0.0;
	size_t  i, n;

	gl1::PushMatrix();
	if (fmt == NULL) {
		return;
	}
	va_start(ap, fmt);
	vsprintf(text, fmt, ap);
	va_end(ap);
	for (i = 0; i < strlen(text); i++) {
		w = w + ctx->glyphs[(unsigned char)text[i]].gmfCellIncX;
	}
	gl1::Translatef((float)(w * -0.5f), 0.0f, 0.0f);
	n = strlen(text);
	gl1::Translatef((float)((double)n * 0.03), 0.0f, 0.0f);
	gl1::PushAttrib(GL_LIST_BIT);
	gl1::ListBase(ctx->fontListBase);
	for (i = 0; i < strlen(text); i++) {
		gl1::PushAttrib(GL_ALL_ATTRIB_BITS);
		gl1::CallList((GLuint)((int)(signed char)text[i] + 1));
		gl1::PopAttrib();
		gl1::Translatef(-0.01f, 0.0f, 0.0f);
	}
	gl1::PopAttrib();
	gl1::PopMatrix();
}

/* The font both draw from: Liberation Mono Bold, which has Courier New's metrics. */
static const char k_fontFile[] = "fonts/LiberationMono-Bold.ttf";

/* OURS. A glyph's faces at depth z: front counter-clockwise, back (z < 0) reversed. */
static void glyph_faces(const Outline_Glyph &g, float z)
{
	size_t i;

	for (i = 0; i + 5 < g.faces.size(); i += 6) {
		if (z == 0.0f) {
			gl1::Vertex3f((float)g.faces[i], (float)g.faces[i + 1], z);
			gl1::Vertex3f((float)g.faces[i + 2], (float)g.faces[i + 3], z);
			gl1::Vertex3f((float)g.faces[i + 4], (float)g.faces[i + 5], z);
		} else {
			gl1::Vertex3f((float)g.faces[i], (float)g.faces[i + 1], z);
			gl1::Vertex3f((float)g.faces[i + 4], (float)g.faces[i + 5], z);
			gl1::Vertex3f((float)g.faces[i + 2], (float)g.faces[i + 3], z);
		}
	}
}

/*
 * OURS. A glyph's sides, from its front at 0 to its back at -depth:
 * each contour edge a quad facing out of the glyph - outer contours run
 * counter-clockwise, holes clockwise, so out is to each edge's right.
 */
static void glyph_sides(const Outline_Glyph &g, float depth)
{
	size_t c, i;

	for (c = 0; c < g.contours.size(); c++) {
		const std::vector<double> &r = g.contours[c];
		size_t                     n = r.size() / 2;

		for (i = 0; i < n; i++) {
			float ax = (float)r[i * 2], ay = (float)r[i * 2 + 1];
			float bx = (float)r[(i + 1) % n * 2], by = (float)r[(i + 1) % n * 2 + 1];

			gl1::Vertex3f(ax, ay, 0.0f);
			gl1::Vertex3f(ax, ay, -depth);
			gl1::Vertex3f(bx, by, -depth);
			gl1::Vertex3f(ax, ay, 0.0f);
			gl1::Vertex3f(bx, by, -depth);
			gl1::Vertex3f(bx, by, 0.0f);
		}
	}
}

/*
 * ORIGIN 0x0040a7c0 Font_BuildOutlines. glGenLists(256), then
 * characters 0 - 0x7a as lists, each its glyph extruded 0.1 and ending
 * in a translate by its advance, the metrics into ctx->glyphs.
 * Divergence: the font is Liberation Mono Bold, made into the lists
 * here, each curve a single line as the original's deviation of 100
 * made it, where wglUseFontOutlinesA made them from Courier New Bold;
 * the metrics are Courier New's, so the advances are the original's to
 * the bit (docs/subsystems/port.txt 3.3).
 */
bool Font_BuildOutlines(Eryx_Ctx *ctx)
{
	std::vector<u8> font;
	int             c;

	ctx->fontListBase = gl1::GenLists(0x100);
	if (!File_Read(k_fontFile, font)) {
		return false;
	}
	for (c = 0; c < 0x7b; c++) {
		Outline_Glyph      g;
		Eryx_GlyphMetrics &m = ctx->glyphs[c];

		if (!Outline_Glyph_Make(font, c, 1, g)) {
			return false;
		}
		m.gmfBlackBoxX = (float)(g.x1 - g.x0);
		m.gmfBlackBoxY = (float)(g.y1 - g.y0);
		m.gmfptGlyphOriginX = (float)g.x0;
		m.gmfptGlyphOriginY = (float)g.y1;
		m.gmfCellIncX = (float)g.advance;
		m.gmfCellIncY = 0.0f;
		gl1::NewList(ctx->fontListBase + (GLuint)c, GL_COMPILE);
		gl1::Begin(GL_TRIANGLES);
		glyph_faces(g, 0.0f);
		glyph_faces(g, -0.1f);
		glyph_sides(g, 0.1f);
		gl1::End();
		gl1::Translatef((float)g.advance, 0.0f, 0.0f);
		gl1::EndList();
	}
	return true;
}

/*
 * OURS. The loading screen: black, and "LOADING" in white across the
 * middle in the font, its curves smooth, a twelfth of the height per
 * cell. Without the font, black alone.
 */
void Font_DrawLoading(int width, int height)
{
	static const char text[] = "LOADING";
	std::vector<u8>   font;
	Outline_Glyph     g[sizeof text - 1];
	double            total = 0.0, top = 0.0, size = height / 12.0, pen = 0.0;
	size_t            i;
	bool              ok;

	gl1::Viewport(0, 0, width, height);
	gl1::ClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	gl1::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	ok = File_Read(k_fontFile, font);
	for (i = 0; ok && i < sizeof text - 1; i++) {
		ok = Outline_Glyph_Make(font, text[i], 8, g[i]);
		total += g[i].advance;
		top = g[i].y1 > top ? g[i].y1 : top;
	}
	if (ok) {
		gl1::MatrixMode(GL_PROJECTION);
		gl1::LoadIdentity();
		gl1::Ortho(0.0, width, 0.0, height, -1.0, 1.0);
		gl1::MatrixMode(GL_MODELVIEW);
		gl1::LoadIdentity();
		gl1::Disable(GL_DEPTH_TEST);
		gl1::Disable(GL_CULL_FACE);
		gl1::Disable(GL_LIGHTING);
		gl1::Disable(GL_TEXTURE_2D);
		gl1::Color3f(1.0f, 1.0f, 1.0f);
		gl1::Translatef((float)((width - total * size) / 2.0), (float)((height - top * size) / 2.0), 0.0f);
		gl1::Scalef((float)size, (float)size, 1.0f);
		for (i = 0; i < sizeof text - 1; i++) {
			gl1::PushMatrix();
			gl1::Translatef((float)pen, 0.0f, 0.0f);
			gl1::Begin(GL_TRIANGLES);
			glyph_faces(g[i], 0.0f);
			gl1::End();
			gl1::PopMatrix();
			pen += g[i].advance;
		}
	}
	gl1::Submit();
}
