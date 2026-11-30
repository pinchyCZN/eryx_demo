/*
 * OURS. The music in the browser: core/music.h's calls over Web Audio
 * (host/music.js, linked by tools/build_web.sh). The browser decodes
 * the Ogg itself, so stb_vorbis's decode is not built here and the PCM
 * calls have nothing to give. docs/subsystems/port.txt 2.
 */
#include "../core/music.h"

#include <vector>

#include "../core/file.h"

extern "C" {
void music_web_load(const unsigned char *p, int n);
int  music_web_play(double at);
void music_web_close(void);
void music_web_pause(int on);
void music_web_seek(double at);
void music_web_volume(double v);
}

/* OURS. The file's bytes to the browser to decode, as FSOUND_Sample_Load's decode. */
bool Music_Load(const char *path)
{
	std::vector<u8> file;

	if (!File_Read(path, file) || file.empty()) {
		return false;
	}
	music_web_load(&file[0], (int)file.size());
	return true;
}

/* OURS */
const short *Music_Pcm(void)
{
	return NULL;
}

/* OURS */
unsigned Music_Frames(void)
{
	return 0;
}

/* OURS */
int Music_Channels(void)
{
	return 0;
}

/* OURS */
int Music_Rate(void)
{
	return 0;
}

/* OURS. FSOUND_PlaySound: plays from seconds once the browser has decoded it. */
bool Music_Play(double seconds)
{
	return music_web_play(seconds) != 0;
}

/* OURS. FSOUND_Close */
void Music_Close(void)
{
	music_web_close();
}

/* OURS */
void Music_Pause(bool on)
{
	music_web_pause(on ? 1 : 0);
}

/* OURS */
void Music_Seek(double seconds)
{
	music_web_seek(seconds);
}

/* OURS. FSOUND_SetVolume, 0 to 1. */
void Music_SetVolume(double volume)
{
	music_web_volume(volume);
}
