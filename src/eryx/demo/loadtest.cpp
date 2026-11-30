/*
 * OURS. What Demo_Load made, written to files for tools/loadcheck.py to
 * hold against the original's memory and textures: eryx.exe
 * --loadtest=DIR. Each mesh is its objects in turn, a u32 face count
 * then the Eryx_Face bytes, as the original's vectors hold them.
 */
#include "loadtest.h"

#include <stdio.h>
#include <string.h>

#include <string>

/* OURS */
static bool write_file(const std::string &path, const void *data, size_t n)
{
	FILE *f = fopen(path.c_str(), "wb");
	bool  ok;

	if (f == NULL) {
		return false;
	}
	ok = n == 0 || fwrite(data, 1, n, f) == n;
	fclose(f);
	return ok;
}

/* OURS. A texture's level 0 as the agent's TEXDUMP writes it: "RTEX", w, h, RGBA. */
static bool write_texture(const std::string &path, GLuint tex)
{
	std::vector<u8> px;
	GLint           w = 0, h = 0;
	FILE           *f;

	glBindTexture(GL_TEXTURE_2D, tex);
	glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w);
	glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &h);
	if (w <= 0 || h <= 0) {
		return false;
	}
	px.resize((size_t)w * h * 4);
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, &px[0]);
	glBindTexture(GL_TEXTURE_2D, 0);
	if ((f = fopen(path.c_str(), "wb")) == NULL) {
		return false;
	}
	fwrite("RTEX", 1, 4, f);
	fwrite(&w, 4, 1, f);
	fwrite(&h, 4, 1, f);
	fwrite(&px[0], 1, px.size(), f);
	fclose(f);
	return true;
}

/* OURS */
bool Demo_DumpLoad(const Eryx_Demo *demo, const Eryx_Ctx *ctx, const char *dir)
{
	std::string base = std::string(dir) + "/";
	char        name[64];
	int         i;

	for (i = 10; i <= 12; i++) {
		sprintf(name, "tex_%d.rtex", i);
		if (!write_texture(base + name, ctx->textures[ctx->textureBase + i])) {
			return false;
		}
	}
	if (!write_file(base + "map_grey.bin", &demo->mapGrey[0], demo->mapGrey.size()) ||
	    !write_file(base + "map_keys.bin", &demo->mapKeys[0], demo->mapKeys.size()) ||
	    !write_file(base + "rand.bin", &demo->randTable[0], demo->randTable.size() * sizeof(double))) {
		return false;
	}
	for (i = 0; i < MESH_SLOTS; i++) {
		std::vector<u8> out;
		size_t          k;

		for (k = 0; k < demo->meshes[i].size(); k++) {
			const std::vector<Eryx_Face> &obj = demo->meshes[i][k];
			u32                           n = (u32)obj.size();
			size_t                        at = out.size();

			out.resize(at + 4 + n * sizeof(Eryx_Face));
			memcpy(&out[at], &n, 4);
			if (n > 0) {
				memcpy(&out[at + 4], &obj[0], n * sizeof(Eryx_Face));
			}
		}
		sprintf(name, "mesh_%d.bin", i);
		if (!write_file(base + name, out.empty() ? NULL : &out[0], out.size())) {
			return false;
		}
	}
	return true;
}
