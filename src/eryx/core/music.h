/*
 * The music: FMOD's sample playback as the demo uses it. The file is
 * decoded once, at load, here (music.cpp, stb_vorbis); the output is the
 * host's (host/music_win32.cpp), behind the same calls on every host.
 * docs/subsystems/port.txt 2.
 */
#ifndef ERYX_MUSIC_H
#define ERYX_MUSIC_H

/* The whole file as 16-bit PCM, interleaved; false if it cannot be read or decoded. */
bool Music_Load(const char *path);

const short *Music_Pcm(void);
unsigned     Music_Frames(void);
int          Music_Channels(void);
int          Music_Rate(void);

/* The host's: start at a position (once), stop, and the keys' pause, seek and volume. */
bool Music_Play(double seconds);
void Music_Close(void);
void Music_Pause(bool on);
void Music_Seek(double seconds);
void Music_SetVolume(double volume);

#endif
