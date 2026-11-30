/*
 * The Windows host: the window, a 3.3 core context on the original's
 * pixel format, WinMain's message loop and the clock. Everything the
 * demo draws is the core's (demo/framework.h).
 *
 *     eryx.exe [--no-multisample] [--size=WxH] [--loadtest=DIR]
 *              [--capture=SECONDS,FILE] [--capture-loading=FILE] [--camera[=ortho]]
 *
 * With no option it opens the original's setup dialog (eryx.rc); with
 * any it starts windowed at once. --no-multisample is the
 * older-machines build (docs/overview.txt 3), the dialog's Antialiased
 * box unticked.
 * --size sets the drawing area. --loadtest=DIR writes what Demo_Load
 * made to DIR and exits, 0 on success (tools/loadcheck.py).
 * --capture steps the clock 1/60 s a frame, the last step shortened to
 * land on SECONDS of g_demoTime, as the shim's RUN_TO clock=X exact
 * does, writes that frame to FILE as RTEX and exits
 * (tools/framecheck.py); beside it, FILE.perf: the mean time of a frame
 * on the CPU (App_Frame) and to the GPU's finish, and the worst.
 * --profile, with --capture, writes FILE.frames: a line per frame of
 * timings and gl1's counts (App_SetProfile).
 * --capture-loading=FILE writes the loading screen to FILE and exits.
 * --camera starts in camera mode, =ortho with the ortho lens, --rig=N
 * in rig N (1 - 3); with
 * --capture it enters on the frame written, from that frame's camera.
 * Keys, ours: Space pauses and resumes, '.' steps one 1/60 s frame
 * (pausing first), M mutes and unmutes, G held runs five times as fast,
 * ] and [ skip to the next and previous stop (App_Skip). Camera mode, ours: C or a
 * middle click, the free camera; 1 follow, 2 chase and 3 front, rigs
 * moving with the demo's camera; 4 off. A left drag looks, a right
 * click resets; W S A D Q E fly (forward, back, left, right, down,
 * up), the arrows slowly,
 * Shift faster; the wheel zooms, or with Ctrl sets the speed; Z
 * levels the view, X switches the lens.
 * [open] the agent pipe.
 */
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "../core/glapi.h"
#include "../core/music.h"
#include "../demo/framework.h"

#define WGL_DRAW_TO_WINDOW_ARB           0x2001
#define WGL_ACCELERATION_ARB             0x2003
#define WGL_SUPPORT_OPENGL_ARB           0x2010
#define WGL_DOUBLE_BUFFER_ARB            0x2011
#define WGL_COLOR_BITS_ARB               0x2014
#define WGL_ALPHA_BITS_ARB               0x201b
#define WGL_DEPTH_BITS_ARB               0x2022
#define WGL_STENCIL_BITS_ARB             0x2023
#define WGL_FULL_ACCELERATION_ARB        0x2027
#define WGL_SAMPLE_BUFFERS_ARB           0x2041
#define WGL_SAMPLES_ARB                  0x2042
#define WGL_CONTEXT_MAJOR_VERSION_ARB    0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB    0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB     0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x0001

typedef BOOL (WINAPI *PFN_wglChoosePixelFormatARB)(HDC dc, const int *iattribs,
                                                   const FLOAT *fattribs, UINT max,
                                                   int *formats, UINT *count);
typedef HGLRC (WINAPI *PFN_wglCreateContextAttribsARB)(HDC dc, HGLRC share, const int *attribs);
typedef BOOL (WINAPI *PFN_wglSwapIntervalEXT)(int interval);

/* 0x004530d8, 0x004530dc: the default the setup dialog starts from. */
static int  g_screenWidth = 1024;
static int  g_screenHeight = 768;
static bool g_active = true;
static bool g_fullscreen;              /* 0x0045a300 */
static bool g_musicOn = true;          /* 0x004530f0 */
static bool s_multisample = true;      /* OURS: false is the older-machines build */
static bool g_keys[256];

static HWND  g_hWnd;
static HDC   g_hDC;
static HGLRC g_hRC;

static LARGE_INTEGER s_timerLast, s_timerFreq;
static double        s_timerTotal;
static bool          s_fixed;   /* --capture: the host sets the total */
static bool          s_quiet;   /* a test run: never take the focus */
static HWND          s_prevForeground;
static char          s_loadingCapture[260];   /* OURS: --capture-loading's FILE */
static bool          s_paused, s_muted;   /* OURS: the keys */
static bool          s_fast;              /* OURS: G held - the clock at FAST_SPEED */
static const double  FAST_SPEED = 5.0;
static int           s_steps;             /* OURS: '.' presses not yet stepped */
static POINT         s_dragFrom;          /* OURS: a left drag's last point, while captured */

/* OURS. A test run says why on stderr: a message box would take the focus and wait. */
__declspec(noreturn) static void fail(const char *what)
{
	if (s_quiet) {
		fprintf(stderr, "eryx: %s\n", what);
		ExitProcess(1);
	}
	MessageBoxA(NULL, what, "ERROR", MB_OK | MB_ICONEXCLAMATION);
	ExitProcess(1);
}

/*
 * ORIGIN 0x004014b0 Timer_Seconds. QueryPerformanceCounter deltas
 * summed into a double. Divergence: while paused the delta is read and
 * dropped; while G is held it counts FAST_SPEED times.
 */
static double Timer_Seconds(void)
{
	LARGE_INTEGER now;
	double        delta;

	if (s_fixed) {
		return s_timerTotal;
	}
	QueryPerformanceCounter(&now);
	delta = (double)(now.QuadPart - s_timerLast.QuadPart) / (double)s_timerFreq.QuadPart;
	s_timerLast = now;
	if (!s_paused) {
		s_timerTotal += s_fast ? delta * FAST_SPEED : delta;
	}
	return s_timerTotal;
}

/* ORIGIN 0x00401440 Timer_Reset */
static void Timer_Reset(void)
{
	s_timerTotal = 0.0;
	QueryPerformanceCounter(&s_timerLast);
}

/* OURS. The title with what the keys have set. */
static void title_update(void)
{
	std::string text = App_Title();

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
	SetWindowTextA(g_hWnd, text.c_str());
}

/*
 * OURS. Holds or releases the clock and the music. The music plays on
 * from g_demoTime, which frame steps have moved.
 */
static void pause_set(bool on)
{
	s_paused = on;
	if (on) {
		Music_Pause(true);
	} else {
		Music_Seek(App_DemoTime());
		Music_Pause(false);
	}
	title_update();
}

/*
 * OURS. G down or up: the clock at FAST_SPEED while held, the music
 * held meanwhile and played on from g_demoTime after, unless paused.
 */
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
	title_update();
}

/* OURS. Space, '.', M, the camera's keys, and [ and ], the skips. */
static void keys_ours(WPARAM key)
{
	if (key == VK_SPACE) {
		pause_set(!s_paused);
	} else if (key == VK_OEM_PERIOD) {
		if (!s_paused) {
			pause_set(true);
		}
		s_steps++;
	} else if (key == 'M') {
		s_muted = !s_muted;
		Music_SetVolume(s_muted ? 0.0 : 1.0);
		title_update();
	} else if (key == 'C') {
		App_CameraToggle();
	} else if (key == 'X') {
		App_CameraLens();
	} else if (key == 'Z') {
		App_CameraLevel();
	} else if (key == VK_OEM_4 || key == VK_OEM_6) {
		Music_Seek(App_Skip(key == VK_OEM_6 ? 1 : -1));
	} else if (key >= '1' && key <= '4') {
		App_CameraRig(key == '4' ? -1 : (int)(key - '0'));
	}
}

/* OURS. A flying key down or up: W S A D Q E, the arrows slow. False for any other key. */
static bool fly_key(WPARAM key, bool down)
{
	switch (key) {
	case 'W':      App_CameraKey(CAM_FORWARD, false, down); return true;
	case 'S':      App_CameraKey(CAM_BACK, false, down); return true;
	case 'A':      App_CameraKey(CAM_LEFT, false, down); return true;
	case 'D':      App_CameraKey(CAM_RIGHT, false, down); return true;
	case 'Q':      App_CameraKey(CAM_DOWN, false, down); return true;
	case 'E':      App_CameraKey(CAM_UP, false, down); return true;
	case VK_UP:    App_CameraKey(CAM_FORWARD, true, down); return true;
	case VK_DOWN:  App_CameraKey(CAM_BACK, true, down); return true;
	case VK_LEFT:  App_CameraKey(CAM_LEFT, true, down); return true;
	case VK_RIGHT: App_CameraKey(CAM_RIGHT, true, down); return true;
	}
	return false;
}

/*
 * ORIGIN 0x00408e80 WndProc. Divergence: the mouse, the wheel and the
 * middle-click clipboard copy are left out - they feed nothing
 * (docs/subsystems/framework.txt 4, 7). OURS: a key's first
 * WM_KEYDOWN also goes to keys_ours, and so does every auto-repeat of
 * '.', so a held '.' steps at the keyboard's repeat rate; the flying
 * keys and the mouse drive camera mode.
 */
static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg) {
	case WM_ACTIVATE:
		g_active = HIWORD(wParam) == 0;
		return 0;
	case WM_SYSCOMMAND:
		if (wParam == SC_SCREENSAVE || wParam == SC_MONITORPOWER) {
			return 0;
		}
		break;
	case WM_CLOSE:
		PostQuitMessage(0);
		return 0;
	case WM_KEYDOWN:
		g_keys[wParam & 0xff] = true;
		if (fly_key(wParam, true)) {
			return 0;
		}
		if (wParam == 'G') {
			fast_set(true);
			return 0;
		}
		if ((lParam & 0x40000000) == 0 || wParam == VK_OEM_PERIOD) {
			keys_ours(wParam);
		}
		return 0;
	case WM_KEYUP:
		g_keys[wParam & 0xff] = false;
		fly_key(wParam, false);
		if (wParam == 'G') {
			fast_set(false);
		}
		return 0;
	case WM_KILLFOCUS:
		fast_set(false);
		break;
	case WM_MBUTTONDOWN:
		App_CameraToggle();
		return 0;
	case WM_RBUTTONDOWN:
		App_CameraReset();
		return 0;
	case WM_LBUTTONDOWN:
		SetCapture(hWnd);
		s_dragFrom.x = (short)LOWORD(lParam);
		s_dragFrom.y = (short)HIWORD(lParam);
		return 0;
	case WM_MOUSEMOVE:
		if (GetCapture() == hWnd && (wParam & MK_LBUTTON)) {
			int x = (short)LOWORD(lParam), y = (short)HIWORD(lParam);

			App_CameraLook(x - s_dragFrom.x, y - s_dragFrom.y);
			s_dragFrom.x = x;
			s_dragFrom.y = y;
		}
		return 0;
	case WM_LBUTTONUP:
		ReleaseCapture();
		return 0;
	case WM_MOUSEWHEEL:
		App_CameraWheel(GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA, (wParam & MK_CONTROL) != 0);
		return 0;
	case WM_SIZE:
		App_Resize(LOWORD(lParam), HIWORD(lParam));
		return 0;
	}
	return DefWindowProcA(hWnd, msg, wParam, lParam);
}

/* OURS. A throwaway window and legacy context, to reach the WGL extensions. */
static void wgl_entry_points(HINSTANCE hInst, PFN_wglChoosePixelFormatARB *choose,
                             PFN_wglCreateContextAttribsARB *create, PFN_wglSwapIntervalEXT *swap)
{
	PIXELFORMATDESCRIPTOR pfd;
	HWND                  wnd;
	HDC                   dc;
	HGLRC                 rc;

	wnd = CreateWindowA("OpenGL", "", WS_POPUP, 0, 0, 1, 1, NULL, NULL, hInst, NULL);
	dc = GetDC(wnd);
	memset(&pfd, 0, sizeof pfd);
	pfd.nSize = sizeof pfd;
	pfd.nVersion = 1;
	pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	pfd.iPixelType = PFD_TYPE_RGBA;
	pfd.cColorBits = 32;
	pfd.cDepthBits = 24;
	if (!SetPixelFormat(dc, ChoosePixelFormat(dc, &pfd), &pfd) ||
	    (rc = wglCreateContext(dc)) == NULL || !wglMakeCurrent(dc, rc)) {
		fail("No OpenGL driver.");
	}
	*choose = (PFN_wglChoosePixelFormatARB)wglGetProcAddress("wglChoosePixelFormatARB");
	*create = (PFN_wglCreateContextAttribsARB)wglGetProcAddress("wglCreateContextAttribsARB");
	*swap = (PFN_wglSwapIntervalEXT)wglGetProcAddress("wglSwapIntervalEXT");
	wglMakeCurrent(NULL, NULL);
	wglDeleteContext(rc);
	ReleaseDC(wnd, dc);
	DestroyWindow(wnd);
}

/*
 * ORIGIN 0x004010a0 GL_InitMultisample. The exe's attribute list: 4
 * samples, then 2. Divergence: with neither, the format without
 * multisampling (the older-machines build's) instead of failing.
 */
static int GL_InitMultisample(PFN_wglChoosePixelFormatARB choose, bool multisample)
{
	int  attribs[] = {
		WGL_DRAW_TO_WINDOW_ARB, GL_TRUE,
		WGL_SUPPORT_OPENGL_ARB, GL_TRUE,
		WGL_ACCELERATION_ARB, WGL_FULL_ACCELERATION_ARB,
		WGL_COLOR_BITS_ARB, 32,
		WGL_ALPHA_BITS_ARB, 8,
		WGL_DEPTH_BITS_ARB, 24,
		WGL_STENCIL_BITS_ARB, 8,
		WGL_DOUBLE_BUFFER_ARB, GL_TRUE,
		WGL_SAMPLE_BUFFERS_ARB, GL_TRUE,
		WGL_SAMPLES_ARB, 4,
		0, 0
	};
	int  format = 0;
	UINT count = 0;

	if (multisample) {
		if (choose(g_hDC, attribs, NULL, 1, &format, &count) && count > 0) {
			return format;
		}
		attribs[19] = 2;
		if (choose(g_hDC, attribs, NULL, 1, &format, &count) && count > 0) {
			return format;
		}
	}
	attribs[16] = 0;
	if (choose(g_hDC, attribs, NULL, 1, &format, &count) && count > 0) {
		return format;
	}
	fail("Can't Set The PixelFormat.");
}

/*
 * OURS. Sizes in real pixels on every monitor, so a fullscreen window
 * is the monitor's resolution exactly: per-monitor where Windows has it
 * (-4 is DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2, 10 1703 on), else
 * system-wide.
 */
static void dpi_aware(void)
{
	typedef BOOL (WINAPI *Context_Fn)(HANDLE context);
	Context_Fn set = (Context_Fn)GetProcAddress(GetModuleHandleA("user32.dll"),
	                                            "SetProcessDpiAwarenessContext");

	if (set == NULL || !set((HANDLE)-4)) {
		SetProcessDPIAware();
	}
}

/* One display mode of the dialog's list. */
struct DisplayMode {
	int width, height;
};

/* 0x0045a3b0 g_displayModes: its vector at +4. */
static std::vector<DisplayMode> g_displayModes;

/* OURS. The monitor the dialog is on: its handle, rectangles, device and own resolution. */
static HMONITOR    s_monitor;
static RECT        s_monitorRect, s_monitorWork;
static char        s_monitorDevice[CCHDEVICENAME];
static DisplayMode s_native;
static DisplayMode s_keep;   /* the windowed size last chosen, kept across refills */

/* OURS. The monitor a window is mostly on, or the primary one, and its current resolution. */
static void monitor_of(HWND wnd)
{
	MONITORINFOEXA mi;
	DEVMODEA       dm;
	POINT          origin = { 0, 0 };

	s_monitor = wnd != NULL ? MonitorFromWindow(wnd, MONITOR_DEFAULTTONEAREST)
	                        : MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
	mi.cbSize = sizeof mi;
	GetMonitorInfoA(s_monitor, (MONITORINFO *)&mi);
	s_monitorRect = mi.rcMonitor;
	s_monitorWork = mi.rcWork;
	strcpy(s_monitorDevice, mi.szDevice);
	memset(&dm, 0, sizeof dm);
	dm.dmSize = sizeof dm;
	if (EnumDisplaySettingsA(s_monitorDevice, ENUM_CURRENT_SETTINGS, &dm)) {
		s_native.width = (int)dm.dmPelsWidth;
		s_native.height = (int)dm.dmPelsHeight;
	} else {
		s_native.width = mi.rcMonitor.right - mi.rcMonitor.left;
		s_native.height = mi.rcMonitor.bottom - mi.rcMonitor.top;
	}
}

/*
 * ORIGIN 0x00408d00 Setup_EnumDisplayModes. Each distinct mode of 24
 * bits or more whose height is at most its width and whose sides are
 * within 1.8 of each other. EnumDisplaySettingsA fills a zeroed buffer
 * whose dmSize is 0, as the original's calloc(500, 4) is; the failing
 * last call leaves the previous mode, a duplicate. Divergences: the
 * modes are the named monitor's, where the original asks for the
 * primary's (NULL); the screen DC and the GetDeviceCaps calls whose
 * results it discards are not made.
 */
static void Setup_EnumDisplayModes(const char *device)
{
	static DWORD buf[500];
	DEVMODEA    *dm = (DEVMODEA *)buf;
	DWORD        mode = 0;
	BOOL         more;

	memset(buf, 0, sizeof buf);
	g_displayModes.clear();
	do {
		more = EnumDisplaySettingsA(device, mode, dm);
		int    w = (int)dm->dmPelsWidth, h = (int)dm->dmPelsHeight;
		double fw = (double)w, fh = (double)h;

		if ((int)dm->dmBitsPerPel > 23) {
			bool   seen = false;
			size_t i;

			for (i = 0; i < g_displayModes.size(); i++) {
				if (g_displayModes[i].width == w && g_displayModes[i].height == h) {
					seen = true;
				}
			}
			if (!seen && fh <= fw && fh / fw <= 1.8 && fw / fh <= 1.8) {
				DisplayMode m = { w, h };

				g_displayModes.push_back(m);
			}
		}
		mode++;
	} while (more);
}

/*
 * OURS. The dialog's list for its monitor. Windowed: the modes,
 * labelled as Setup_DialogProc labels them, the size kept from before
 * selected, else 1024 x 768 if listed. Fullscreen: one entry, the
 * monitor's own resolution, and the list disabled.
 */
static void setup_fill(HWND dlg)
{
	HWND   combo = GetDlgItem(dlg, 0x3f5);
	WPARAM sel = 0;
	size_t i;
	char   text[64];

	SendMessageA(combo, CB_RESETCONTENT, 0, 0);
	if (IsDlgButtonChecked(dlg, 0x3f4) == 0) {
		sprintf(text, " %d x %d  (this monitor)", s_native.width, s_native.height);
		SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM)text);
		SendMessageA(combo, CB_SETCURSEL, 0, 0);
		EnableWindow(combo, FALSE);
		return;
	}
	EnableWindow(combo, TRUE);
	for (i = 0; i < g_displayModes.size(); i++) {
		const DisplayMode &m = g_displayModes[i];
		double             aspect = (double)m.width / (double)m.height;
		bool               wide = fabs(aspect - 1.7777777777777777) < 0.01;

		if (fabs(aspect - 1.6) < 0.01) {
			sprintf(text, " %d x %d  (16:10)", m.width, m.height);
		} else if (!wide) {
			sprintf(text, " %d x %d  (4:3)", m.width, m.height);
		} else {
			sprintf(text, " %d x %d  (16:9)", m.width, m.height);
		}
		SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM)text);
		if (m.width == s_keep.width && m.height == s_keep.height) {
			sel = i;
		}
	}
	SendMessageA(combo, CB_SETCURSEL, sel, 0);
}

/* OURS. Remembers the windowed size the list shows, if it is showing the modes. */
static void setup_remember(HWND dlg)
{
	LRESULT sel = SendDlgItemMessageA(dlg, 0x3f5, CB_GETCURSEL, 0, 0);

	if (IsWindowEnabled(GetDlgItem(dlg, 0x3f5)) && sel >= 0 && (size_t)sel < g_displayModes.size()) {
		s_keep = g_displayModes[(size_t)sel];
	}
}

/*
 * ORIGIN 0x004042b0 Setup_DialogProc. Music ticked, the modes listed
 * with their aspect and 1024 x 768 selected if listed; Run reads the
 * boxes and the mode, Quit exits. The radio buttons 0x3ea - 0x3ec it
 * sets and reads are in no dialog. Divergences, ours: the Antialiased
 * box, ticked, read into s_multisample; fullscreen is the dialog's
 * monitor, borderless at its own resolution, the list then showing
 * only that and disabled; the list follows the monitor the dialog is
 * moved to and is refilled whenever Windowed changes, so the one-time
 * flag g_setupFillModes (0x004530e0) is not kept; the selection it
 * stores at 0x0045a32c is never read and is not kept either.
 */
static INT_PTR CALLBACK Setup_DialogProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
	HMONITOR was;

	(void)lParam;
	if (msg == WM_INITDIALOG) {
		CheckRadioButton(dlg, 0x3ea, 0x3eb, 0x3eb);
		CheckDlgButton(dlg, 0x3f3, BST_CHECKED);
		CheckDlgButton(dlg, 0x3f6, BST_CHECKED);
		s_keep.width = 1024;
		s_keep.height = 768;
		monitor_of(dlg);
		Setup_EnumDisplayModes(s_monitorDevice);
		setup_fill(dlg);
	} else if (msg == WM_EXITSIZEMOVE) {
		was = s_monitor;
		monitor_of(dlg);
		if (s_monitor != was) {
			setup_remember(dlg);
			Setup_EnumDisplayModes(s_monitorDevice);
			setup_fill(dlg);
		}
		return TRUE;
	} else if (msg == WM_COMMAND) {
		if (LOWORD(wParam) == 0x3f4 && HIWORD(wParam) == BN_CLICKED) {
			setup_remember(dlg);
			setup_fill(dlg);
			return TRUE;
		}
		if (LOWORD(wParam) == 1) {
			IsDlgButtonChecked(dlg, 0x3eb);
			IsDlgButtonChecked(dlg, 0x3ea);
			IsDlgButtonChecked(dlg, 0x3ec);
			g_musicOn = IsDlgButtonChecked(dlg, 0x3f3) != 0;
			g_fullscreen = IsDlgButtonChecked(dlg, 0x3f4) == 0;
			s_multisample = IsDlgButtonChecked(dlg, 0x3f6) != 0;
			monitor_of(dlg);
			setup_remember(dlg);
			if (g_fullscreen) {
				g_screenWidth = s_native.width;
				g_screenHeight = s_native.height;
			} else if (s_keep.width > 0) {
				g_screenWidth = s_keep.width;
				g_screenHeight = s_keep.height;
			}
			EndDialog(dlg, (INT_PTR)wParam);
			return TRUE;
		}
		if (LOWORD(wParam) == 2) {
			EndDialog(dlg, (INT_PTR)wParam);
			_exit(0);
		}
	}
	return FALSE;
}

static bool rtex_write(const char *path);

/*
 * ORIGIN 0x00409d90 GL_CreateWindow. Class, windowed style and
 * messages are the original's; a 3.3 core context replaces its legacy
 * one, and the swap interval Demo_Init sets (0) is set here, where WGL
 * is. Divergences: fullscreen is a borderless WS_POPUP over the
 * dialog's monitor at its own resolution, with no display mode change
 * - the original's ChangeDisplaySettingsA at the chosen mode moves
 * every other window; the windowed frame is at (50, 50) in that
 * monitor's work area. Divergence: under --capture, --loadtest or --agent the window
 * opens without taking the focus, as the shim's fixed-step mode does,
 * so keys typed elsewhere stay there. Divergence: the frame is sized
 * with WS_CAPTION, which Windows adds to the original's windowed style
 * anyway, so the client is width x height; the original's comes out
 * smaller.
 */
static void GL_CreateWindow(HINSTANCE hInst, const char *title, int width, int height,
                            bool fullscreen, bool multisample)
{
	static const int ctx[] = {
		WGL_CONTEXT_MAJOR_VERSION_ARB, 3,
		WGL_CONTEXT_MINOR_VERSION_ARB, 3,
		WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
		0
	};
	WNDCLASSA                      wc;
	RECT                           r;
	PIXELFORMATDESCRIPTOR          pfd;
	PFN_wglChoosePixelFormatARB    choose;
	PFN_wglCreateContextAttribsARB create;
	PFN_wglSwapIntervalEXT         swap;
	DWORD                          style = WS_SYSMENU;
	int                            format, x, y;
	Timer                          timer;
	const char                    *error = "";

	memset(&wc, 0, sizeof wc);
	wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
	wc.lpfnWndProc = WndProc;
	wc.hInstance = hInst;
	wc.hIcon = LoadIconA(NULL, IDI_WINLOGO);
	wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
	wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
	wc.lpszClassName = "OpenGL";
	if (!RegisterClassA(&wc)) {
		fail("Failed To Register The Window Class.");
	}
	wgl_entry_points(hInst, &choose, &create, &swap);
	if (choose == NULL || create == NULL) {
		fail("The driver cannot make an OpenGL 3.3 core context.");
	}
	r.left = 0;
	r.top = 0;
	r.right = width;
	r.bottom = height;
	g_fullscreen = fullscreen;
	if (g_fullscreen) {
		style = WS_POPUP;
		r = s_monitorRect;
		x = r.left;
		y = r.top;
		ShowCursor(FALSE);
	} else {
		AdjustWindowRectEx(&r, style | WS_CAPTION, FALSE, WS_EX_APPWINDOW);
		x = s_monitorWork.left + 50;
		y = s_monitorWork.top + 50;
	}
	g_hWnd = CreateWindowExA(WS_EX_APPWINDOW, "OpenGL", title,
	                         style | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, x, y, r.right - r.left,
	                         r.bottom - r.top, NULL, NULL, hInst, NULL);
	if (g_hWnd == NULL) {
		fail("Window Creation Error.");
	}
	g_hDC = GetDC(g_hWnd);
	format = GL_InitMultisample(choose, multisample);
	DescribePixelFormat(g_hDC, format, sizeof pfd, &pfd);
	if (!SetPixelFormat(g_hDC, format, &pfd)) {
		fail("Can't Set The PixelFormat.");
	}
	if ((g_hRC = create(g_hDC, NULL, ctx)) == NULL) {
		fail("Can't Create A GL Rendering Context.");
	}
	if (!wglMakeCurrent(g_hDC, g_hRC)) {
		fail("Can't Activate The GL Rendering Context.");
	}
	if (!GlApi_Load()) {
		fail("The driver lacks an OpenGL 3.3 entry point.");
	}
	if (swap != NULL) {
		swap(0);
	}
	if (s_quiet) {
		ShowWindow(g_hWnd, SW_SHOWNA);
		if (GetForegroundWindow() == g_hWnd && IsWindow(s_prevForeground)) {
			SetForegroundWindow(s_prevForeground);
		}
	} else {
		ShowWindow(g_hWnd, SW_SHOW);
		SetForegroundWindow(g_hWnd);
		SetFocus(g_hWnd);
	}
	App_Loading(width, height);
	if (s_loadingCapture[0] != 0) {
		ExitProcess(rtex_write(s_loadingCapture) ? 0 : 2);
	}
	SwapBuffers(g_hDC);
	timer.seconds = Timer_Seconds;
	timer.reset = Timer_Reset;
	if (!App_Init(width, height, timer, g_musicOn, &error)) {
		char text[300];

		_snprintf(text, sizeof text - 1, "Initialization Failed.\n\n%s", error);
		text[sizeof text - 1] = '\0';
		fail(text);
	}
}

/* OURS. The back buffer, as the agent's DUMP writes it: "RTEX", w, h, RGBA. */
static bool rtex_write(const char *path)
{
	RECT            r;
	int             w, h;
	unsigned char  *px;
	FILE           *f;

	GetClientRect(g_hWnd, &r);
	w = r.right - r.left;
	h = r.bottom - r.top;
	px = (unsigned char *)malloc((size_t)w * h * 4);
	if (px == NULL || (f = fopen(path, "wb")) == NULL) {
		free(px);
		return false;
	}
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
	fwrite("RTEX", 1, 4, f);
	fwrite(&w, 4, 1, f);
	fwrite(&h, 4, 1, f);
	fwrite(px, 4, (size_t)w * h, f);
	fclose(f);
	free(px);
	return true;
}

/* OURS. The profile's clock: QueryPerformanceCounter in seconds, the clock Python's perf_counter reads. */
static double profile_clock(void)
{
	LARGE_INTEGER now;

	QueryPerformanceCounter(&now);
	return (double)now.QuadPart / (double)s_timerFreq.QuadPart;
}

/* OURS. --capture: frames at the fixed step until g_demoTime is at, then FILE. */
static int capture(double want, const char *path)
{
	const double  dt = 1.0 / 60.0, eps = 1e-9;
	MSG           msg;
	LARGE_INTEGER t0, t1, t2;
	double        cpu = 0.0, total = 0.0, worst = 0.0;
	long          frames = 0;

	for (;;) {
		double v = App_DemoTime();

		while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
			DispatchMessageA(&msg);
		}
		double step = want - v < dt ? want - v : dt;
		FILE  *calls = NULL;

		if (v + step >= want - eps) {
			std::string cp = std::string(path) + ".calls";

			App_CameraReset();

			calls = fopen(cp.c_str(), "w");
			App_SetObjectLog(calls);
		}
		s_timerTotal += step;
		QueryPerformanceCounter(&t0);
		if (!App_Frame(true, false)) {
			return 2;
		}
		QueryPerformanceCounter(&t1);
		glFinish();
		QueryPerformanceCounter(&t2);
		cpu += (double)(t1.QuadPart - t0.QuadPart) / (double)s_timerFreq.QuadPart;
		total += (double)(t2.QuadPart - t0.QuadPart) / (double)s_timerFreq.QuadPart;
		if ((double)(t2.QuadPart - t0.QuadPart) / (double)s_timerFreq.QuadPart > worst) {
			worst = (double)(t2.QuadPart - t0.QuadPart) / (double)s_timerFreq.QuadPart;
		}
		frames++;
		if (calls != NULL) {
			App_SetObjectLog(NULL);
			fclose(calls);
		}
		if (App_DemoTime() >= want - eps) {
			std::string hp = std::string(path) + ".heights";
			std::string pp = std::string(path) + ".perf";
			FILE       *pf = fopen(pp.c_str(), "w");

			if (pf != NULL) {
				fprintf(pf, "frames %ld\ncpu ms %.3f\nframe ms %.3f\nworst ms %.3f\n", frames,
				        cpu * 1000.0 / frames, total * 1000.0 / frames, worst * 1000.0);
				fclose(pf);
			}

			return rtex_write(path) && App_WriteHeights(hp.c_str()) ? 0 : 2;
		}
		SwapBuffers(g_hDC);
	}
}

/*
 * ORIGIN 0x0040a350 WinMain. The idle pass is App_Frame's; the end is
 * GL_KillWindow's (0x00402480), with no display mode to restore.
 * Divergences: the process is DPI-aware; the dialog shows when the
 * command line has no option,
 * not on g_showSetupDialog; a test run never shows it and has no
 * music.
 */
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmd, int show)
{
	MSG           msg;
	const char   *loadtest, *size, *cap;
	char          capPath[260];
	double        capAt = 0.0;
	LARGE_INTEGER now, flyLast;
	std::string   camera;

	(void)hPrev;
	(void)show;
	s_quiet = strstr(cmd, "--capture=") != NULL || strstr(cmd, "--loadtest=") != NULL
	          || strstr(cmd, "--agent") != NULL || strstr(cmd, "--capture-loading=") != NULL;
	if (strstr(cmd, "--capture-loading=") != NULL) {
		sscanf(strstr(cmd, "--capture-loading=") + 18, "%259s", s_loadingCapture);
	}
	s_prevForeground = GetForegroundWindow();
	dpi_aware();
	QueryPerformanceFrequency(&s_timerFreq);
	QueryPerformanceCounter(&s_timerLast);
	if ((size = strstr(cmd, "--size=")) != NULL &&
	    sscanf(size + 7, "%dx%d", &g_screenWidth, &g_screenHeight) != 2) {
		fail("--size=WxH");
	}
	if ((cap = strstr(cmd, "--capture=")) != NULL) {
		if (sscanf(cap + 10, "%lf,%259s", &capAt, capPath) != 2) {
			fail("--capture=SECONDS,FILE");
		}
		s_fixed = true;
	}
	if (strstr(cmd, "--no-multisample") != NULL) {
		s_multisample = false;
	}
	if (s_quiet) {
		g_musicOn = false;
	}
	monitor_of(NULL);
	if (strstr(cmd, "--") == NULL) {
		DialogBoxParamA(hInst, MAKEINTRESOURCEA(0x65), NULL, Setup_DialogProc, 0);
	}
	GL_CreateWindow(hInst, App_Title(), g_screenWidth, g_screenHeight, g_fullscreen,
	                s_multisample);
	if ((loadtest = strstr(cmd, "--loadtest=")) != NULL) {
		char dir[260];

		if (sscanf(loadtest + 11, "%259s", dir) != 1) {
			fail("--loadtest=DIR");
		}
		ExitProcess(App_LoadTest(dir) ? 0 : 2);
	}
	if (strstr(cmd, "--camera") != NULL) {
		App_CameraToggle();
		if (strstr(cmd, "--rig=") != NULL) {
			App_CameraRig(atoi(strstr(cmd, "--rig=") + 6));
		}
		if (strstr(cmd, "--camera=ortho") != NULL) {
			App_CameraLens();
		}
	}
	if (cap != NULL) {
		FILE *frames = NULL;

		if (strstr(cmd, "--profile") != NULL) {
			frames = fopen((std::string(capPath) + ".frames").c_str(), "w");
			App_SetProfile(frames, profile_clock);
		}
		int rc = capture(capAt, capPath);

		if (frames != NULL) {
			App_SetProfile(NULL, NULL);
			fclose(frames);
		}
		ExitProcess((UINT)rc);
	}
	QueryPerformanceCounter(&flyLast);
	for (;;) {
		if (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
			if (msg.message == WM_QUIT) {
				break;
			}
			TranslateMessage(&msg);
			DispatchMessageA(&msg);
			continue;
		}
		QueryPerformanceCounter(&now);
		App_CameraFly((double)(now.QuadPart - flyLast.QuadPart) / (double)s_timerFreq.QuadPart,
		              GetKeyState(VK_SHIFT) < 0);
		flyLast = now;
		if (camera != App_CameraDescribe()) {
			camera = App_CameraDescribe();
			title_update();
		}
		if (s_steps > 0) {
			s_timerTotal += 1.0 / 60.0;
			s_steps--;
		}
		if (!App_Frame(g_active, g_keys[VK_ESCAPE])) {
			break;
		}
		SwapBuffers(g_hDC);
	}
	if (g_fullscreen) {
		ShowCursor(TRUE);
	}
	wglMakeCurrent(NULL, NULL);
	wglDeleteContext(g_hRC);
	ReleaseDC(g_hWnd, g_hDC);
	DestroyWindow(g_hWnd);
	return 0;
}
