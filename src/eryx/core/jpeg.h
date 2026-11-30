/*
 * The exe's JPEG arithmetic that the current jpgd lacks: the MMX fast
 * IDCT and the quantisation scaling it needs
 * (docs/subsystems/libraries.txt 2). src/third_party/jpgd/jpgd.cpp
 * calls both.
 */
#ifndef ERYX_JPEG_H
#define ERYX_JPEG_H

#include "types.h"

s16  Jpeg_QuantMmx(unsigned q, int pos);
void Jpeg_IdctMmx(const s16 *coef, u8 *out);

#endif
