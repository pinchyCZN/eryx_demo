/*
 * The music's output on Windows: WinMM's waveOut, fed from the decoded
 * PCM by a thread in chunks, so pausing, seeking and the volume act
 * within a few chunks. docs/subsystems/port.txt 2.
 */
#include <windows.h>
#include <mmsystem.h>
#include <string.h>

#include "../core/music.h"

enum { MUSIC_BUFFERS = 6, MUSIC_CHUNK = 2048 };

static HWAVEOUT         s_out;
static HANDLE           s_event;
static WAVEHDR          s_hdr[MUSIC_BUFFERS];
static short            s_chunk[MUSIC_BUFFERS][MUSIC_CHUNK * 2];
static unsigned         s_next;
static volatile LONG    s_volume = 256;
static volatile LONG    s_closing;
static bool             s_playing;
static CRITICAL_SECTION s_lock;   /* the feeder's fills against Music_Seek's and Music_Close's */

/* OURS. The next chunk into buffer i, stereo, scaled by the volume; silence past the end. */
static void fill(int i)
{
	const short *pcm = Music_Pcm();
	unsigned     frames = Music_Frames(), ch = (unsigned)Music_Channels(), k, c, f;
	LONG         vol = s_volume;
	short       *out = s_chunk[i];

	for (k = 0; k < MUSIC_CHUNK; k++) {
		f = s_next + k;
		for (c = 0; c < 2; c++) {
			out[k * 2 + c] = f < frames ? (short)((pcm[f * ch + c % ch] * vol) >> 8) : 0;
		}
	}
	s_next += MUSIC_CHUNK;
	s_hdr[i].dwFlags &= ~WHDR_DONE;
	waveOutWrite(s_out, &s_hdr[i], sizeof s_hdr[i]);
}

/* OURS. Refills each buffer WinMM hands back, until the music ends or is closed. */
static DWORD WINAPI feeder(LPVOID arg)
{
	int i;

	(void)arg;
	while (!s_closing) {
		WaitForSingleObject(s_event, INFINITE);
		EnterCriticalSection(&s_lock);
		for (i = 0; i < MUSIC_BUFFERS && !s_closing; i++) {
			if ((s_hdr[i].dwFlags & WHDR_DONE) && s_next < Music_Frames()) {
				fill(i);
			}
		}
		LeaveCriticalSection(&s_lock);
	}
	return 0;
}

/*
 * OURS. FSOUND_PlaySound and FSOUND_SetCurrentPosition: open the
 * device and play from seconds. Once only; false with no device.
 */
bool Music_Play(double seconds)
{
	WAVEFORMATEX fmt;
	int          i;

	if (s_playing) {
		return true;
	}
	if (Music_Pcm() == NULL) {
		return false;
	}
	memset(&fmt, 0, sizeof fmt);
	fmt.wFormatTag = WAVE_FORMAT_PCM;
	fmt.nChannels = 2;
	fmt.nSamplesPerSec = (DWORD)Music_Rate();
	fmt.wBitsPerSample = 16;
	fmt.nBlockAlign = 4;
	fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * 4;
	InitializeCriticalSection(&s_lock);
	s_event = CreateEventA(NULL, FALSE, FALSE, NULL);
	if (waveOutOpen(&s_out, WAVE_MAPPER, &fmt, (DWORD_PTR)s_event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
		return false;
	}
	s_next = (unsigned)(seconds * Music_Rate());
	for (i = 0; i < MUSIC_BUFFERS; i++) {
		memset(&s_hdr[i], 0, sizeof s_hdr[i]);
		s_hdr[i].lpData = (LPSTR)s_chunk[i];
		s_hdr[i].dwBufferLength = sizeof s_chunk[i];
		waveOutPrepareHeader(s_out, &s_hdr[i], sizeof s_hdr[i]);
		fill(i);
	}
	CloseHandle(CreateThread(NULL, 0, feeder, NULL, 0, NULL));
	s_playing = true;
	return true;
}

/* OURS. FSOUND_Close: the device stops at once. */
void Music_Close(void)
{
	if (!s_playing) {
		return;
	}
	EnterCriticalSection(&s_lock);
	InterlockedExchange(&s_closing, 1);
	waveOutReset(s_out);
	LeaveCriticalSection(&s_lock);
	SetEvent(s_event);
	s_playing = false;
}

/* OURS. Hold the device where it is, or let it run on. */
void Music_Pause(bool on)
{
	if (s_playing) {
		if (on) {
			waveOutPause(s_out);
		} else {
			waveOutRestart(s_out);
		}
	}
}

/* OURS. Play on from another position: the queued chunks are dropped and refilled; a pause holds. */
void Music_Seek(double seconds)
{
	int i;

	if (!s_playing) {
		return;
	}
	EnterCriticalSection(&s_lock);
	waveOutReset(s_out);
	s_next = seconds > 0.0 ? (unsigned)(seconds * Music_Rate()) : 0;
	for (i = 0; i < MUSIC_BUFFERS; i++) {
		if (s_next < Music_Frames()) {
			fill(i);
		}
	}
	LeaveCriticalSection(&s_lock);
}

/* OURS. FSOUND_SetVolume, 0 to 1; it reaches the speaker with the chunks still queued. */
void Music_SetVolume(double volume)
{
	InterlockedExchange(&s_volume, (LONG)(volume * 256.0 + 0.5));
}
