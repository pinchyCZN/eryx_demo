/*
 * The one place the core opens files (CLAUDE.md rule 20). Paths are
 * the release's own, relative to the working directory on Windows and
 * to the preloaded filesystem in the browser. JPEGs are decoded here on
 * both hosts by jpgd, as the exe's own copy decodes them
 * (docs/subsystems/port.txt 4).
 */
#ifndef ERYX_FILE_H
#define ERYX_FILE_H

#include <vector>

#include "types.h"

bool File_Read(const char *path, std::vector<u8> &out);

/* RGBA8, rows in the file's order, top first. */
struct Image {
	int             width;
	int             height;
	std::vector<u8> rgba;
};

bool Image_LoadJpeg(const char *path, Image &out);

#endif
