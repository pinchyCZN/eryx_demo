/*
 * OURS. A TrueType font's glyphs as wglUseFontOutlinesA made them for
 * the demo's 3D text - flat faces triangulated, holes and all - for the
 * font of docs/subsystems/port.txt 3.3. Coordinates are in the font's
 * cell height (winAscent + winDescent) on a 2048 grid, as the original's
 * lists were, so a Courier New metric font advances exactly as Courier
 * New did.
 */
#ifndef ERYX_OUTLINE_H
#define ERYX_OUTLINE_H

#include <vector>

#include "types.h"

struct Outline_Glyph {
	std::vector<std::vector<double> > contours;   /* x, y pairs, closed implicitly */
	std::vector<double>               faces;      /* x, y triangles, counter-clockwise */
	double                            advance;
	double                            x0, y0, x1, y1;   /* the black box */
};

/*
 * The font file's bytes in, codepoint c's glyph out. steps: the lines a
 * curve becomes - 1 keeps only its end point, as the original's
 * deviation of 100 did. False if the font or the glyph cannot be read.
 */
bool Outline_Glyph_Make(const std::vector<u8> &font, int c, int steps, Outline_Glyph &out);

#endif
