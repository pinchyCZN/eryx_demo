/*
 * OURS. The browser host: a WebGL 2 context on #canvas, the browser's
 * animation frame as the loop, and its clock. Its page is index.html
 * beside it, which calls the web_* functions below and is called back
 * through Module.eryx*; tools/build_web.sh builds both. The keys and the
 * mouse are host_win32.cpp's, but F and Enter, the page's fullscreen.
 *
 * The page's click (web_begin) starts it: a frame shows the loading
 * screen, the next loads under it (the load holds the browser for its
 * length), then the clock waits at 0 until the browser has decoded the
 * music and started it, so the music's 0 is g_demoTime's 0 as FMOD's
 * was. docs/subsystems/port.txt 2.
 */
#include <emscripten.h>
#include <emscripten/html5.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "../core/glapi.h"
#include "../core/music.h"
#include "../demo/framework.h"

extern "C" int music_web_state(void);

enum Phase { WAITING, SHOW_LOADING, LOADING, MUSIC, RUNNING, ENDED };

static Phase  s_phase = WAITING;
static int    s_width = 1024, s_height = 768;
static double s_total, s_last, s_musicWait;
static bool   s_clockOn, s_paused, s_muted, s_escape, s_shift, s_fast;
static const double FAST_SPEED = 5.0;   /* G held */
static int    s_volume = 10, s_steps;
static bool   s_dragging;
static long   s_mouseX, s_mouseY;
static double s_flyLast;

/* OURS. The browser's clock in seconds. */
static double now_seconds(void)
{
	return emscripten_get_now() / 1000.0;
}

/*
 * ORIGIN 0x004014b0 Timer_Seconds. The deltas of the browser's clock
 * summed. Divergence: they are dropped until the music has started and
 * while paused, and count FAST_SPEED times while G is held.
 */
static double Timer_Seconds(void)
{
	double t = now_seconds();

	if (s_clockOn && !s_paused) {
		s_total += s_fast ? (t - s_last) * FAST_SPEED : t - s_last;
	}
	s_last = t;
	return s_total;
}

/* ORIGIN 0x00401440 Timer_Reset */
static void Timer_Reset(void)
{
	s_total = 0.0;
	s_last = now_seconds();
}

/* OURS. The music's level: the page's volume in tenths, or nothing while muted. */
static void volume_apply(void)
{
	Music_SetVolume(s_muted ? 0.0 : s_volume / 10.0);
}

/* OURS. The window title, as host_win32.cpp's: the demo's, what the keys have set, the camera. */
static void title_update(void)
{
	static std::string shown;
	std::string        text = App_Title();

	if (s_paused) {
		text += " [paused]";
	}
	if (s_muted) {
		text += " [muted]";
	}
	if (s_fast) {
		text += " [fast]";
	}
	text += App_CameraDescribe();
	if (text != shown) {
		shown = text;
		emscripten_set_window_title(text.c_str());
	}
}

/* OURS. Holds or releases the clock and the music; the music plays on from g_demoTime. */
static void pause_set(bool on)
{
	s_paused = on;
	if (on) {
		Music_Pause(true);
	} else {
		Music_Seek(App_DemoTime());
		Music_Pause(false);
	}
}

/* OURS. G down or up, as host_win32.cpp's fast_set. */
static void fast_set(bool on)
{
	if (on == s_fast) {
		return;
	}
	s_fast = on;
	if (on) {
		Music_Pause(true);
	} else {
		Music_Seek(App_DemoTime());
		Music_Pause(s_paused);
	}
}

/*
 * OURS. The demo has ended: no more frames and no more input, and the
 * page told (Module.eryxEnded), which closes the audio and the context
 * and offers to watch again. The browser cannot close the tab.
 */
static void park(void)
{
	s_phase = ENDED;
	emscripten_cancel_main_loop();
	Music_Close();
	emscripten_run_script("Module.eryxEnded && Module.eryxEnded()");
}

/* OURS. One frame, called by the browser. */
static void frame(void)
{
	const char *error = "";
	Timer       timer;
	double      t = now_seconds();

	switch (s_phase) {
	case WAITING:
	case ENDED:
		return;
	case SHOW_LOADING:
		App_Loading(s_width, s_height);
		s_phase = LOADING;
		return;
	case LOADING:
		App_Loading(s_width, s_height);
		timer.seconds = Timer_Seconds;
		timer.reset = Timer_Reset;
		if (!App_Init(s_width, s_height, timer, true, &error)) {
			printf("%s\n", error);
			park();
			return;
		}
		volume_apply();
		s_musicWait = t;
		s_phase = MUSIC;
		return;
	case MUSIC:
		if (music_web_state() == 0 && t - s_musicWait < 20.0) {
			return;
		}
		Timer_Reset();
		s_clockOn = true;
		s_flyLast = t;
		s_phase = RUNNING;
		emscripten_run_script("Module.eryxRunning && Module.eryxRunning()");
		break;
	case RUNNING:
		break;
	}
	App_CameraFly(t - s_flyLast, s_shift);
	s_flyLast = t;
	if (s_steps > 0) {
		s_total += 1.0 / 60.0;
		s_steps--;
	}
	if (!App_Frame(true, s_escape)) {
		park();
		return;
	}
	title_update();
}

extern "C" {

/* OURS. The page's click: the loading screen at the next frame, the load at the one after. */
EMSCRIPTEN_KEEPALIVE void web_begin(void)
{
	if (s_phase == WAITING) {
		s_phase = SHOW_LOADING;
	}
}

/* OURS. g_demoTime, for host/music.js to start the music where the picture is. */
EMSCRIPTEN_KEEPALIVE double web_clock(void)
{
	return s_phase == RUNNING ? App_DemoTime() : 0.0;
}

/* OURS. The page's Muted box, read every half second and set when clicked. */
EMSCRIPTEN_KEEPALIVE int web_muted(void)
{
	return s_muted ? 1 : 0;
}

/* OURS */
EMSCRIPTEN_KEEPALIVE void web_set_muted(int muted)
{
	s_muted = muted != 0;
	volume_apply();
}

/* OURS. The page's volume slider, in tenths, the same way. */
EMSCRIPTEN_KEEPALIVE int web_volume(void)
{
	return s_volume;
}

/* OURS */
EMSCRIPTEN_KEEPALIVE void web_set_volume(int tenths)
{
	s_volume = tenths < 0 ? 0 : tenths > 10 ? 10 : tenths;
	volume_apply();
}

}

/* OURS. A flying key down or up: W S A D Q E, the arrows slow; false for any other key. */
static bool fly_key(const char *code, bool down)
{
	static const struct {
		const char *code;
		int         dir;
		bool        slow;
	} k[] = {
		{ "KeyW", CAM_FORWARD, false }, { "KeyS", CAM_BACK, false }, { "KeyA", CAM_LEFT, false },
		{ "KeyD", CAM_RIGHT, false }, { "KeyQ", CAM_DOWN, false }, { "KeyE", CAM_UP, false },
		{ "ArrowUp", CAM_FORWARD, true }, { "ArrowDown", CAM_BACK, true },
		{ "ArrowLeft", CAM_LEFT, true }, { "ArrowRight", CAM_RIGHT, true }
	};
	size_t i;

	for (i = 0; i < sizeof k / sizeof k[0]; i++) {
		if (strcmp(code, k[i].code) == 0) {
			App_CameraKey(k[i].dir, k[i].slow, down);
			return true;
		}
	}
	return false;
}

/*
 * OURS. host_win32.cpp's keys by the key's place on the keyboard: Space,
 * '.' (repeating), M, C, X, Z, 1 - 4, [ ], Esc; G and the flying keys
 * while held.
 * F, Enter, Alt, Meta and Ctrl stay the browser's and the page's.
 */
static EM_BOOL on_key(int type, const EmscriptenKeyboardEvent *e, void *user)
{
	const char *c = e->code;
	bool        down = type == EMSCRIPTEN_EVENT_KEYDOWN;

	(void)user;
	if (strncmp(c, "Shift", 5) == 0) {
		s_shift = down;
		return EM_FALSE;
	}
	if (e->altKey || e->metaKey || e->ctrlKey || s_phase != RUNNING) {
		return EM_FALSE;
	}
	if (fly_key(c, down)) {
		return EM_TRUE;
	}
	if (strcmp(c, "KeyG") == 0) {
		fast_set(down);
		return EM_TRUE;
	}
	if (strcmp(c, "Escape") == 0) {
		s_escape = down;
		return EM_FALSE;
	}
	if (!down || (e->repeat && strcmp(c, "Period") != 0)) {
		return strcmp(c, "Space") == 0 ? EM_TRUE : EM_FALSE;
	}
	if (strcmp(c, "Space") == 0) {
		pause_set(!s_paused);
	} else if (strcmp(c, "Period") == 0) {
		if (!s_paused) {
			pause_set(true);
		}
		s_steps++;
	} else if (strcmp(c, "KeyM") == 0) {
		s_muted = !s_muted;
		volume_apply();
	} else if (strcmp(c, "BracketRight") == 0 || strcmp(c, "BracketLeft") == 0) {
		Music_Seek(App_Skip(c[7] == 'R' ? 1 : -1));
	} else if (strcmp(c, "KeyC") == 0) {
		App_CameraToggle();
	} else if (strcmp(c, "KeyX") == 0) {
		App_CameraLens();
	} else if (strcmp(c, "KeyZ") == 0) {
		App_CameraLevel();
	} else if (c[0] == 'D' && strncmp(c, "Digit", 5) == 0 && c[5] >= '1' && c[5] <= '4' && c[6] == '\0') {
		App_CameraRig(c[5] == '4' ? -1 : c[5] - '0');
	} else {
		return EM_FALSE;
	}
	return EM_TRUE;
}

/* OURS. The left button looks by dragging, the middle is C, the right resets the view. */
static EM_BOOL on_mouse_down(int type, const EmscriptenMouseEvent *e, void *user)
{
	(void)type;
	(void)user;
	if (e->button == 0) {
		s_dragging = true;
		s_mouseX = e->screenX;
		s_mouseY = e->screenY;
	} else if (e->button == 1) {
		App_CameraToggle();
	} else if (e->button == 2) {
		App_CameraReset();
	}
	return EM_TRUE;
}

/* OURS. A drag, followed outside the canvas as SetCapture follows it. */
static EM_BOOL on_mouse_move(int type, const EmscriptenMouseEvent *e, void *user)
{
	(void)type;
	(void)user;
	if (!s_dragging) {
		return EM_FALSE;
	}
	if ((e->buttons & 1) == 0) {
		s_dragging = false;
		return EM_FALSE;
	}
	App_CameraLook((int)(e->screenX - s_mouseX), (int)(e->screenY - s_mouseY));
	s_mouseX = e->screenX;
	s_mouseY = e->screenY;
	return EM_TRUE;
}

/* OURS */
static EM_BOOL on_mouse_up(int type, const EmscriptenMouseEvent *e, void *user)
{
	(void)type;
	(void)user;
	if (e->button == 0) {
		s_dragging = false;
	}
	return EM_FALSE;
}

/* OURS. One notch per wheel event; Ctrl sets the flying speed; the page does not scroll. */
static EM_BOOL on_wheel(int type, const EmscriptenWheelEvent *e, void *user)
{
	(void)type;
	(void)user;
	if (e->deltaY != 0.0) {
		App_CameraWheel(e->deltaY < 0.0 ? 1 : -1, e->mouse.ctrlKey != 0);
	}
	return EM_TRUE;
}

/* OURS. The page lost the keyboard: every flying key let go, as WM_KILLFOCUS. */
static EM_BOOL on_blur(int type, const EmscriptenFocusEvent *e, void *user)
{
	int d;

	(void)type;
	(void)e;
	(void)user;
	s_dragging = false;
	fast_set(false);
	for (d = 0; d < 6; d++) {
		App_CameraKey(d, false, false);
		App_CameraKey(d, true, false);
	}
	return EM_FALSE;
}

/*
 * OURS. The render size and antialiasing are the page's choice
 * (Module.eryxWidth, eryxHeight, eryxAntialias): 1024 x 768, the
 * original's default, if it made none. Antialiasing is the exe's
 * multisampling; off is the older-machines build.
 */
int main(void)
{
	EmscriptenWebGLContextAttributes attr;
	EMSCRIPTEN_WEBGL_CONTEXT_HANDLE  gl;

	s_width = emscripten_run_script_int("Module.eryxWidth | 0");
	s_height = emscripten_run_script_int("Module.eryxHeight | 0");
	if (s_width < 320 || s_height < 200 || s_width > 4096 || s_height > 4096) {
		s_width = 1024;
		s_height = 768;
	}
	s_muted = emscripten_run_script_int("Module.eryxMuted | 0") != 0;
	emscripten_set_canvas_element_size("#canvas", s_width, s_height);
	emscripten_webgl_init_context_attributes(&attr);
	attr.majorVersion = 2;
	attr.minorVersion = 0;
	attr.alpha = EM_FALSE;
	attr.depth = EM_TRUE;
	attr.antialias = emscripten_run_script_int("Module.eryxAntialias === 0 ? 0 : 1") ? EM_TRUE : EM_FALSE;
	gl = emscripten_webgl_create_context("#canvas", &attr);
	if (gl <= 0) {
		printf("this browser has no WebGL 2\n");
		return 1;
	}
	emscripten_webgl_make_context_current(gl);
	emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_TRUE, on_key);
	emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_TRUE, on_key);
	emscripten_set_mousedown_callback("#canvas", NULL, EM_TRUE, on_mouse_down);
	emscripten_set_mousemove_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_TRUE, on_mouse_move);
	emscripten_set_mouseup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_TRUE, on_mouse_up);
	emscripten_set_wheel_callback("#canvas", NULL, EM_TRUE, on_wheel);
	emscripten_set_blur_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_TRUE, on_blur);
	emscripten_run_script("Module.eryxWaiting && Module.eryxWaiting()");
	emscripten_set_main_loop(frame, 0, 1);
	return 0;
}
