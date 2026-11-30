/*
 * The original's frame: docs/subsystems/framework.txt 1 - 7. Only what
 * reaches a frame is here (CLAUDE.md, "only what the release uses").
 */
#include "framework.h"

#include <stdio.h>
#include <string.h>

#include "../core/gl1.h"
#include "../core/music.h"
#include "../core/profile.h"
#include "demo.h"
#include "loadtest.h"

static Timer s_timer;
static bool  s_quit;

static Eryx_Ctx  g_ctx;
static Eryx_Demo g_demo;

static bool Demo_Init(const char **error);

/*
 * ORIGIN 0x00430ff0 Pbuffer_Create, its live half. The pbuffer is never
 * drawn to (subsystems/framework.txt 9), but its state reset runs on
 * the window's own context: it turns off GL_DEPTH_TEST, which GL_Init
 * turned on, so the starfield is drawn without depth. The other
 * disables, the pixel-transfer and pack values are GL's defaults or
 * caps the release never turns on.
 */
static void Pbuffer_Create(void)
{
	gl1::Disable(GL_BLEND);
	gl1::Disable(GL_DEPTH_TEST);
	gl1::Disable(GL_DITHER);
	gl1::Disable(GL_FOG);
	gl1::Disable(GL_LIGHTING);
	gl1::Disable(GL_TEXTURE_2D);
}

static double g_frameDt;
static double g_demoTime;
static double g_lastTimerSeconds;
static bool   g_ending;
static bool   g_musicOn;   /* 0x004530f0, the dialog's Music box */
static FILE  *s_profile;   /* OURS: --profile's frame lines */

/*
 * ORIGIN 0x00409d20 GL_Init. Divergence: no cgGLSetOptimalOptions - no
 * frame uses Cg (docs/subsystems/framework.txt 10).
 */
static bool GL_Init(const char **error)
{
	gl1::ShadeModel(GL_SMOOTH);
	gl1::ClearColor(0.0f, 0.0f, 0.0f, 0.5f);
	gl1::ClearDepth(1.0);
	gl1::Enable(GL_DEPTH_TEST);
	gl1::DepthFunc(GL_LEQUAL);
	gl1::Hint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);
	return Demo_Init(error);
}

/*
 * ORIGIN 0x00409990 Demo_Init, the release's path (maybe_g_partSelect
 * -1). Left out: the asset list and FPS log (their flags are 0), the
 * pbuffer, the GPU check, the fragment-program check, the schedule, the
 * spectrum buffer and the input block (docs/overview.txt 5.5).
 * wglSwapIntervalEXT(0) is the host's; Demo_Construct and g_demo[1] =
 * 1 set nothing a frame reads (demo.h). The music is decoded with the
 * load and started just before the timer reset, as FMOD's is.
 * Divergences: the retained shapes are recorded after the load
 * (Retained_Prepare); FSOUND_Init has no counterpart; with no sound
 * device the demo runs silent, where the original exits; a file that
 * will not load returns an error with the original's text.
 */
static bool Demo_Init(const char **error)
{
	Pbuffer_Create();
	g_ctx.textureBase = 0;
	Tex_SetDefaultLinear(&g_ctx);
	g_ctx.textureBase = 0;
	if (!Demo_Load(&g_demo, &g_ctx, error)) {
		return false;
	}
	Retained_Prepare(&g_demo);
	if (g_musicOn && !Music_Load("music//aMUSIC - Discordian Thoughts.ogg")) {
		*error = "Problem initializing FMod. \nNo sound file.";
		return false;
	}
	if (g_musicOn) {
		Music_Play(0.0);
	}
	s_timer.reset();
	g_lastTimerSeconds = s_timer.seconds();
	g_demoTime = 0.0;
	return true;
}

/* ORIGIN 0x004023f0 GL_ResizeScene. The WM_SIZE handler. */
static void GL_ResizeScene(int width, int height)
{
	if (height == 0) {
		height = 1;
	}
	gl1::Viewport(0, 0, width, height);
	gl1::MatrixMode(GL_PROJECTION);
	gl1::LoadIdentity();
	gl1::Perspective(45.0, (double)width / (double)height, (double)0.1f, 100.0);
	gl1::MatrixMode(GL_MODELVIEW);
	gl1::LoadIdentity();
}

/*
 * ORIGIN 0x00402ec0 Demo_DrawFrame. The live statements; the input, the
 * FMOD position, levels and spectrum, the schedule, the FPS log and the
 * developer seeks feed nothing and are left out (framework.txt 4).
 * Always returns TRUE: the original returns the byte at 0x0045a2c0 == 0,
 * which it zeroes first.
 */
static bool Demo_DrawFrame(void)
{
	g_frameDt = s_timer.seconds() - g_lastTimerSeconds;
	g_lastTimerSeconds = s_timer.seconds();
	if (g_frameDt < 0.0) {
		g_frameDt = 0.0;
	}
	g_demoTime = g_demoTime + g_frameDt;
	gl1::Clear(GL_COLOR_BUFFER_BIT);
	g_ctx.textureBase = 0;
	gl1::BlendFunc(GL_ONE, GL_ONE);
	gl1::Enable(GL_MULTISAMPLE);
	Demo_Render(&g_demo, &g_frameDt, &g_ctx);

	/* 184.5 is the double at 0x00444608. */
	if (184.5 < g_demoTime) {
		Music_Close();
		s_quit = true;
		return true;
	}
	/*
	 * The Esc ending. maybe_g_devMusicSync (0x004530fd) is 1, so the
	 * fade level is 1.0 on its first frame: the overlay is drawn fully
	 * black, the music's volume 0, and the demo quits before the frame is
	 * swapped. The port quits without drawing it; Clip_SetText is left
	 * out (framework.txt 7).
	 */
	if (g_ending) {
		Music_SetVolume(0.0);
		s_quit = true;
	}
	return true;
}

/*
 * ORIGIN 0x0040a350 WinMain, its idle pass. The message loop and
 * SwapBuffers are the host's. escape is g_keys[VK_ESCAPE]. No
 * g_endingStartTime: only the fade, which never runs, reads it. OURS:
 * camera mode is handed to gl1 first.
 */
bool App_Frame(bool active, bool escape)
{
	double from = Profile::clock != 0 ? Profile::clock() : 0.0;
	int    i;

	if (s_profile != NULL) {
		memset(Profile::ms, 0, sizeof Profile::ms);
		memset(Profile::count, 0, sizeof Profile::count);
	}
	Viewer_Apply(&g_ctx);
	if (((active && !Demo_DrawFrame()) || escape) && !g_ending) {
		g_ending = true;
	}
	gl1::Submit();
	if (s_profile != NULL) {
		fprintf(s_profile, "%.6f,%.6f,%.6f", g_demoTime, from, Profile::clock());
		for (i = 0; i < Profile::COUNTS; i++) {
			fprintf(s_profile, ",%lu", Profile::count[i]);
		}
		for (i = 0; i < Profile::SLOTS; i++) {
			fprintf(s_profile, ",%.4f", Profile::ms[i]);
		}
		fputc('\n', s_profile);
	}
	return !s_quit;
}

/* OURS. The host's GL_CreateWindow tail: GL_ResizeScene, then GL_Init. */
bool App_Init(int width, int height, Timer timer, bool music, const char **error)
{
	s_timer = timer;
	g_musicOn = music;
	Ctx_Construct(&g_ctx);
	if (!gl1::Reset()) {
		*error = "the fixed-function shader will not build";
		return false;
	}
	GL_ResizeScene(width, height);
	if (!GL_Init(error)) {
		return false;
	}
	if (!Font_BuildOutlines(&g_ctx)) {
		*error = "the font fonts/LiberationMono-Bold.ttf will not load";
		return false;
	}
	return true;
}

/* OURS. The loading screen, drawn before App_Init for the host to show: black, "LOADING". */
bool App_Loading(int width, int height)
{
	if (!gl1::Reset()) {
		return false;
	}
	Font_DrawLoading(width, height);
	return true;
}

/* OURS. WndProc's WM_SIZE. */
void App_Resize(int width, int height)
{
	GL_ResizeScene(width, height);
}

/* OURS. demo->heights as raw doubles, beside a --capture frame. */
bool App_WriteHeights(const char *path)
{
	FILE *f = fopen(path, "wb");
	bool  ok;

	if (f == NULL) {
		return false;
	}
	ok = fwrite(&g_demo.heights[0], sizeof(double), g_demo.heights.size(), f) ==
	     g_demo.heights.size();
	fclose(f);
	return ok;
}

/* OURS. The frame profile's file and clock; a header line first. */
void App_SetProfile(FILE *f, double (*clock)(void))
{
	int i;

	s_profile = f;
	Profile::clock = f != NULL ? clock : 0;
	if (f != NULL) {
		fprintf(f, "demo_time,t_from,t_to,vertices,ends,drawn,draws,by_key,by_matrices,by_submit,records,"
		           "end_ms,flush_ms,cubes_ms,objects_ms");
		for (i = 0; i < 26; i++) {
			fprintf(f, ",id%d_ms", i);
		}
		fputc('\n', f);
	}
}

/* OURS. Where Map_DrawObjects logs its object draws, or NULL. */
void App_SetObjectLog(FILE *f)
{
	g_objectLog = f;
}

/*
 * OURS. The skip keys' stops: the original's own developer start points
 * (g_startPoint, Demo_DrawFrame: the doubles at 0x00444630, 0x00444628,
 * 0x00444620), less 209.0 and 296.88, which lie past the end; and the
 * start. A skip back within SKIP_GRACE of a stop goes to the one before.
 */
static const double SKIP_STOPS[] = { 0.0, 32.2, 74.1, 130.0 };
static const double SKIP_GRACE = 1.0;

/*
 * OURS. ] (dir 1) and [ (-1): the demo at the next or previous stop.
 * Everything a frame draws follows from the clocks, so a skip sets them
 * as a run at 1/60 s a frame reaches the stop: Demo_Render's two clock
 * lines replayed from Demo_Load's start, drawing nothing, and g_demoTime
 * the same. The heights objects stand on behind the cubes' columns are
 * left as they are (docs/subsystems/port.txt 2). The new g_demoTime is
 * returned, for the host to seek the music to.
 */
double App_Skip(int dir)
{
	const int n = (int)(sizeof SKIP_STOPS / sizeof SKIP_STOPS[0]);
	double    to = g_demoTime, t = 0.0, c = -5.0, step;
	int       i;

	if (dir > 0) {
		for (i = 0; i < n && SKIP_STOPS[i] <= g_demoTime; i++) {
		}
		if (i == n) {
			return g_demoTime;
		}
		to = SKIP_STOPS[i];
	} else {
		for (i = n - 1; i > 0 && SKIP_STOPS[i] > g_demoTime - SKIP_GRACE; i--) {
		}
		to = SKIP_STOPS[i];
	}
	while (t < to) {
		step = to - t < 1.0 / 60.0 ? to - t : 1.0 / 60.0;
		c = (Clamp01((t - 160.0) * 0.2) * 0.16 + 1.0) * step * 1.8 + c;
		t = t + step;
	}
	g_demo.clock = c;
	g_rawClock = t;
	g_demoTime = t;
	return t;
}

/* OURS. g_demoTime, for the host's fixed-step capture. */
double App_DemoTime(void)
{
	return g_demoTime;
}

/* OURS. The browser has no glGetTexImage, and no loadtest.cpp. */
bool App_LoadTest(const char *dir)
{
#ifdef __EMSCRIPTEN__
	(void)dir;
	return false;
#else
	return Demo_DumpLoad(&g_demo, &g_ctx, dir);
#endif
}

/* OURS. The original's title. */
const char *App_Title(void)
{
	return " = Beyond the walls of Eryx. ASD 2007 = ";
}
