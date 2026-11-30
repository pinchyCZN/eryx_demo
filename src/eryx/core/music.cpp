#include "music.h"

#include <stdlib.h>
#include <vector>

#include "file.h"

extern "C" int stb_vorbis_decode_memory(const unsigned char *mem, int len, int *channels,
                                        int *sample_rate, short **output);

static short   *s_pcm;
static unsigned s_frames;
static int      s_channels, s_rate;

/*
 * OURS. FSOUND_Sample_Load's decode: the whole Ogg into memory, once,
 * at load (CLAUDE.md rule 15). Mono or stereo.
 */
bool Music_Load(const char *path)
{
	std::vector<u8> file;
	int             frames;

	if (!File_Read(path, file) || file.empty()) {
		return false;
	}
	free(s_pcm);
	s_pcm = NULL;
	frames = stb_vorbis_decode_memory(&file[0], (int)file.size(), &s_channels, &s_rate, &s_pcm);
	if (frames <= 0 || s_pcm == NULL || s_channels < 1 || s_channels > 2) {
		return false;
	}
	s_frames = (unsigned)frames;
	return true;
}

/* OURS */
const short *Music_Pcm(void)
{
	return s_pcm;
}

/* OURS */
unsigned Music_Frames(void)
{
	return s_frames;
}

/* OURS */
int Music_Channels(void)
{
	return s_channels;
}

/* OURS */
int Music_Rate(void)
{
	return s_rate;
}
