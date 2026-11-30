#include "file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#include "../../third_party/jpgd/jpgd.h"

#ifdef __EMSCRIPTEN__
#include <dirent.h>
#include <strings.h>

/*
 * OURS. path as a Windows file system finds it: each part matched to a
 * name in its folder without regard to case, the empty parts of a "//"
 * skipped. The browser's file system is case-sensitive, and the release
 * names "aMUSiC - Discordian Thoughts.ogg" where the code says aMUSIC.
 */
static bool file_fold(const char *path, std::string &out)
{
	const char *p = path;

	out.clear();
	while (*p != '\0') {
		const char *end = strchr(p, '/');
		size_t      n = end != NULL ? (size_t)(end - p) : strlen(p);

		if (n > 0) {
			std::string    part(p, n);
			DIR           *dir = opendir(out.empty() ? "." : out.c_str());
			struct dirent *ent;
			bool           found = false;

			if (dir == NULL) {
				return false;
			}
			while (!found && (ent = readdir(dir)) != NULL) {
				if (strcasecmp(ent->d_name, part.c_str()) == 0) {
					part = ent->d_name;
					found = true;
				}
			}
			closedir(dir);
			if (!found) {
				return false;
			}
			out += out.empty() ? part : "/" + part;
		}
		p += n;
		if (*p == '/') {
			p++;
		}
	}
	return !out.empty();
}
#endif

/* OURS. The whole file; in the browser, found as Windows finds it (file_fold). */
bool File_Read(const char *path, std::vector<u8> &out)
{
	FILE *f = fopen(path, "rb");
	long  size;

#ifdef __EMSCRIPTEN__
	std::string folded;

	if (f == NULL && file_fold(path, folded)) {
		f = fopen(folded.c_str(), "rb");
	}
#endif
	if (f == NULL) {
		return false;
	}
	fseek(f, 0, SEEK_END);
	size = ftell(f);
	fseek(f, 0, SEEK_SET);
	out.resize((size_t)size);
	if (size > 0 && fread(&out[0], 1, (size_t)size, f) != (size_t)size) {
		fclose(f);
		return false;
	}
	fclose(f);
	return true;
}

/*
 * OURS. jpgd as the exe calls it - jpeg_decoder(stream, use_mmx = 1),
 * four bytes a pixel - with the MMX IDCT and table scaling of
 * core/jpeg.cpp, box chroma filtering, and SIMD off, as the exe's copy
 * has none.
 */
bool Image_LoadJpeg(const char *path, Image &out)
{
	std::vector<u8> data;
	unsigned char  *px;
	int             w = 0, h = 0, comps = 0;

	if (!File_Read(path, data) || data.empty()) {
		return false;
	}
	px = jpgd::decompress_jpeg_image_from_memory(&data[0], (int)data.size(), &w, &h, &comps, 4,
	                                             jpgd::jpeg_decoder::cFlagBoxChromaFiltering
	                                             | jpgd::jpeg_decoder::cFlagDisableSIMD);
	if (px == NULL) {
		return false;
	}
	out.width = w;
	out.height = h;
	out.rgba.assign(px, px + (size_t)w * h * 4);
	free(px);
	return true;
}
