/*
 * OURS. A stand-in glut32.dll that patches the running demo.
 *
 * Windows loads it from the exe's folder before WinMain runs. On attach
 * it opens a console, checks every byte it is about to change against
 * the database's listing, and only if all of them match applies:
 *
 *   g_musicOn       0 - THE DEMO RUNS WITHOUT MUSIC unless
 *                   ERYX_SHIM_MUSIC=1; the dialog's Music box is
 *                   unticked and disabled
 *   Timer_Seconds   replaced by a copy that can hold the clock still;
 *                   the keys and the agent are served from it, once a
 *                   frame
 *   the dialog      ticks Windowed
 *   SwapBuffers     can read the frame back first, for the agent's DUMP
 *   ShowWindow, SetForegroundWindow, SetFocus
 *                   fixed-step mode: the window opens without taking
 *                   the focus, and there is no console (shim.log only)
 *
 * tools/README-agent.txt is the reference: the run folder, the keys,
 * the environment switches and the commands. agent.c is the pipe a
 * client drives it through, started with the first frame.
 *
 * Keys: Space pauses and resumes the demo clock (and the music, when
 * ERYX_SHIM_MUSIC=1 let it play).
 *
 * FIXED-STEP MODE, with ERYX_SHIM_FIXED=1 in the environment (as
 * tools/agentctl.py launch starts it): the setup dialog is skipped -
 * the release's own defaults are 1024 x 768 windowed - and
 * Timer_Seconds advances by exactly one step per frame, so g_demoTime
 * moves by a fixed dt per frame from 0. The demo is held at the start
 * of each frame, inside Timer_Seconds, serving the agent and the
 * window, until the agent gives it a step; it starts held before its
 * first frame. WinMain's g_active test and its Esc test are jumped, so
 * the demo draws in the background and Esc does not start the ending.
 */
#include <windows.h>
#include <intrin.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <GL/gl.h>
#pragma comment(lib, "opengl32.lib")

#include "agent.h"
#include "shim.h"
#include "watch.h"

/*
 * The exe imports exactly these three names from glut32.dll [verified,
 * its import table]. They are forwarded to the release's own DLL,
 * renamed glut32_orig.dll in the run folder, so no shim code runs on
 * them.
 */
#pragma comment(linker, "/EXPORT:glutSolidCube=glut32_orig.glutSolidCube")
#pragma comment(linker, "/EXPORT:glutWireCube=glut32_orig.glutWireCube")
#pragma comment(linker, "/EXPORT:glutSolidTorus=glut32_orig.glutSolidTorus")

/* The demo's addresses. Fixed: the image has no relocations. */
#define DEMO_IMAGE_BASE       0x00400000
#define DEMO_TIMER_SECONDS    0x004014b0   /* Timer_Seconds                          */
#define DEMO_FRAME_TIMER_RA   0x00402eed   /* after Demo_DrawFrame's first call of it */
#define DEMO_LAST_QPC         0x00458358   /* LONGLONG, the counter at the last call */
#define DEMO_TIMER_COPY       0x00458360   /* double, a copy of the total            */
#define DEMO_TIMER_TOTAL      0x00458368   /* double, the accumulated seconds        */
#define DEMO_MUSIC_ON         0x004530f0   /* byte, g_musicOn                        */
#define DEMO_SHOW_DIALOG      0x004530fc   /* byte, g_showSetupDialog                */
#define DEMO_KEY_ESCAPE       0x0045a1db   /* byte, g_keys[VK_ESCAPE]                */
#define DEMO_ACTIVE_JZ        0x0040a3f5   /* WinMain: JZ over Demo_DrawFrame        */
#define DEMO_ESC_JZ           0x0040a407   /* WinMain: JZ over the ending on Esc     */
#define DEMO_IAT_SWAPBUFFERS  0x00444014   /* GDI32 SwapBuffers                      */
#define DEMO_IAT_CHECKDLGBTN  0x0044425c   /* USER32 CheckDlgButton                  */
#define DEMO_IAT_SETFOCUS     0x0044427c   /* USER32 SetFocus                        */
#define DEMO_IAT_SETFOREGND   0x00444280   /* USER32 SetForegroundWindow             */
#define DEMO_IAT_SHOWWINDOW   0x00444284   /* USER32 ShowWindow                      */
#define DLG_ID_MUSIC          0x3f3
#define DLG_ID_WINDOWED       0x3f4

/* FMOD 3: FSOUND_ALL names every channel; F_API is __stdcall. */
#define FSOUND_ALL (-3)

typedef signed char (__stdcall *FSOUND_SetFlag)(int channel, signed char on);
typedef BOOL (WINAPI *CheckDlgButton_Fn)(HWND dlg, int id, UINT check);
typedef BOOL (WINAPI *SwapBuffers_Fn)(HDC dc);
typedef BOOL (WINAPI *ShowWindow_Fn)(HWND wnd, int cmd);
typedef BOOL (WINAPI *SetForegroundWindow_Fn)(HWND wnd);
typedef HWND (WINAPI *SetFocus_Fn)(HWND wnd);
typedef BOOL (WINAPI *SwapInterval_Fn)(int interval);
typedef int  (WINAPI *GetSwapInterval_Fn)(void);

typedef struct Patch {
	DWORD               addr;
	int                 len;
	unsigned char       expect[8];
	unsigned char       write[8];      /* filled in by shim_install */
} Patch;

static FILE                  *g_log;
static int                    g_paused;
static int                    g_music;
static int                    g_titleDirty = 1;
static int                    g_keyDown[256];
static FSOUND_SetFlag         g_setPaused;
static char                   g_title[256];
static HWND                   g_titleWnd;
static CheckDlgButton_Fn      g_checkDlgButton;
static SwapBuffers_Fn         g_swapBuffers;
static ShowWindow_Fn          g_showWindow;
static SetForegroundWindow_Fn g_setForeground;
static SetFocus_Fn            g_setFocus;
static HWND                   g_prevForeground;
static int                    g_fixed;
static int                    g_noVsync;
static int                    g_held;
static int                    g_captureNext;
static int                    g_captured;
static int                    g_firstSwap = 1;
static unsigned char         *g_pixels;
static int                    g_pixelsW;
static int                    g_pixelsH;
static int                    g_firstFrame;
static LARGE_INTEGER          g_qpcFreq;
static LONGLONG               g_attachQpc;
static double                 g_loadSeconds;

/* Every byte the shim changes, as the database lists it. */
static Patch g_patches[] = {
	{ DEMO_TIMER_SECONDS,   5, { 0x83, 0xec, 0x10, 0x56, 0x8d } },
	{ DEMO_IAT_CHECKDLGBTN, 4, { 0 } },   /* expect: GetProcAddress, at install */
	{ DEMO_IAT_SWAPBUFFERS, 4, { 0 } },   /* expect: GetProcAddress, at install */
	{ DEMO_IAT_SHOWWINDOW,  4, { 0 } },   /* expect: GetProcAddress, at install */
	{ DEMO_IAT_SETFOREGND,  4, { 0 } },   /* expect: GetProcAddress, at install */
	{ DEMO_IAT_SETFOCUS,    4, { 0 } }    /* expect: GetProcAddress, at install */
};
#define PATCH_COUNT (sizeof g_patches / sizeof g_patches[0])

/* g_musicOn: the release's 1 becomes 0. */
static Patch g_musicPatch = { DEMO_MUSIC_ON, 1, { 0x01 }, { 0x00 } };

/* Fixed-step mode only: no dialog, and WinMain's two tests jumped. */
static Patch g_fixedPatches[] = {
	{ DEMO_SHOW_DIALOG, 1, { 0x01 },       { 0x00 } },
	{ DEMO_ACTIVE_JZ,   2, { 0x74, 0x09 }, { 0x90, 0x90 } },
	{ DEMO_ESC_JZ,      1, { 0x74 },       { 0xeb } }
};
#define FIXED_PATCH_COUNT (sizeof g_fixedPatches / sizeof g_fixedPatches[0])

/* OURS. One line to the console and to shim.log. */
void shim_log(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	printf("shim: ");
	vprintf(fmt, ap);
	printf("\n");
	fflush(stdout);
	va_end(ap);
	if (g_log != NULL) {
		va_start(ap, fmt);
		vfprintf(g_log, fmt, ap);
		fputc('\n', g_log);
		fflush(g_log);
		va_end(ap);
	}
}

/* OURS. The shim's console; none in fixed-step mode, as AllocConsole takes the focus. */
static void console_open(void)
{
	if (!AllocConsole()) {
		return;
	}
	SetConsoleTitleA("eryx shim - closing this window ends the demo");
	freopen("CONOUT$", "w", stdout);
	freopen("CONOUT$", "w", stderr);
}

/* OURS. Seconds in a performance-counter difference. */
static double qpc_seconds(LONGLONG ticks)
{
	return (double)ticks / (double)g_qpcFreq.QuadPart;
}

/*
 * ORIGIN 0x004014b0 Timer_Seconds. The performance-counter delta over
 * the frequency, accumulated into the total and copied, returned on
 * the x87 stack as a cdecl double is.
 *
 * Divergence: while g_paused the delta is read and dropped, so
 * g_demoTime and the demo object's clock receive a zero frame time.
 */
static double timer_seconds(void)
{
	LARGE_INTEGER now;
	LARGE_INTEGER freq;
	LONGLONG      delta;
	LONGLONG     *lastQpc = (LONGLONG *)DEMO_LAST_QPC;
	double       *total = (double *)DEMO_TIMER_TOTAL;

	QueryPerformanceCounter(&now);
	QueryPerformanceFrequency(&freq);
	delta = now.QuadPart - *lastQpc;
	*lastQpc = now.QuadPart;
	if (g_paused) {
		delta = 0;
	}
	*total = (double)delta / (double)freq.QuadPart + *total;
	*(double *)DEMO_TIMER_COPY = *total;
	return *total;
}

/* OURS. FMOD's pause, for a run that ERYX_SHIM_MUSIC let play. */
static int fmod_bind(void)
{
	HMODULE fmod;

	if (g_setPaused != NULL) {
		return 1;
	}
	fmod = GetModuleHandleA("fmod.dll");
	if (fmod == NULL) {
		return 0;
	}
	g_setPaused = (FSOUND_SetFlag)GetProcAddress(fmod, "_FSOUND_SetPaused@8");
	return g_setPaused != NULL;
}

/* OURS. Holds the demo clock still, or lets it run. */
void shim_pause(int on)
{
	if (on == g_paused) {
		return;
	}
	g_paused = on;
	if (g_music && !g_fixed && fmod_bind()) {
		g_setPaused(FSOUND_ALL, (signed char)on);
	}
	shim_log("%s at g_demoTime %.3f", on ? "pause" : "resume", *(double *)DEMO_TIME);
	g_titleDirty = 1;
}

/* OURS */
int shim_paused(void)
{
	return g_paused;
}

/* OURS */
int shim_music(void)
{
	return g_music;
}

/* OURS */
int shim_fixed(void)
{
	return g_fixed;
}

/* OURS. True while fixed-step mode holds the demo at a frame's start. */
int shim_held(void)
{
	return g_held;
}

/* OURS */
int shim_scene_clock(double *c)
{
	BYTE *demo = *(BYTE **)DEMO_OBJECT;

	if (demo == NULL) {
		return 0;
	}
	*c = *(double *)(demo + DEMO_CLOCK_OFF);
	return 1;
}

/* OURS */
double shim_load_seconds(void)
{
	return g_loadSeconds;
}

/* OURS. Reads back the next frame SwapBuffers shows. */
void shim_capture_next(void)
{
	g_captured = 0;
	g_captureNext = 1;
}

/* OURS */
int shim_captured(void)
{
	return g_captured;
}

/* OURS */
void shim_capture_get(const unsigned char **pixels, int *w, int *h)
{
	*pixels = g_pixels;
	*w = g_pixelsW;
	*h = g_pixelsH;
}

/* OURS. The foreground window, if it belongs to this process. */
static HWND demo_window(void)
{
	HWND  wnd = GetForegroundWindow();
	DWORD pid = 0;

	if (wnd == NULL) {
		return NULL;
	}
	GetWindowThreadProcessId(wnd, &pid);
	return pid == GetCurrentProcessId() ? wnd : NULL;
}

/* OURS. Tags the window caption with the shim's state. */
static void title_update(HWND wnd)
{
	char text[320];

	if (g_titleWnd != wnd) {
		g_titleWnd = wnd;
		GetWindowTextA(wnd, g_title, sizeof g_title);
	}
	strcpy(text, g_title);
	if (g_fixed) {
		strcat(text, "  [fixed step]");
	}
	if (g_paused) {
		strcat(text, "  [paused]");
	}
	strcat(text, g_music ? "  [music]" : "  [no music]");
	SetWindowTextA(wnd, text);
}

/* OURS. True once per press of vk. */
static int key_pressed(int vk)
{
	int down = (GetAsyncKeyState(vk) & 0x8000) != 0;
	int pressed = down && !g_keyDown[vk];

	g_keyDown[vk] = down;
	return pressed;
}

/* OURS */
static void keys_poll(void)
{
	HWND wnd = demo_window();

	if (wnd != NULL && key_pressed(VK_SPACE)) {
		shim_pause(!g_paused);
	}
	if (g_titleDirty && (wnd != NULL || g_titleWnd != NULL)) {
		g_titleDirty = 0;
		title_update(wnd != NULL ? wnd : g_titleWnd);
	}
}

static void __cdecl shim_exit(int code);

/* OURS. The window's messages while the demo is held; a WM_QUIT ends it here. */
static void messages_pump(void)
{
	MSG msg;

	while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
		if (msg.message == WM_QUIT) {
			shim_exit(0);
		}
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}
}

/*
 * OURS. Fixed-step mode at the start of a frame: hold here, serving
 * the agent, the keys and the window, until the agent gives a step;
 * then advance the timer total by it. An Esc that arrived while held
 * is cleared, so WinMain's ending test never sees it.
 */
static void fixed_frame_start(void)
{
	double step;

	g_held = 1;
	for (;;) {
		agent_service();
		keys_poll();
		step = agent_fixed_advance();
		if (step > 0.0) {
			break;
		}
		messages_pump();
		Sleep(1);
	}
	g_held = 0;
	*(BYTE *)DEMO_KEY_ESCAPE = 0;
	*(double *)DEMO_TIMER_TOTAL += step;
	agent_frame();
	shim_capture_next();
}

/* OURS. The load report, on the first frame. */
static void load_report(void)
{
	LARGE_INTEGER now;

	QueryPerformanceCounter(&now);
	g_loadSeconds = qpc_seconds(now.QuadPart - g_attachQpc);
	shim_log("load: %.2f s from the shim's load to the first frame", g_loadSeconds);
}

/*
 * OURS. What the patched entry of Timer_Seconds jumps to. Demo_DrawFrame
 * calls it twice a frame - the frame time is the second call's value
 * last frame subtracted from the first call's this frame - and the
 * agent and the keys run on the first. In fixed-step mode only that
 * first call moves the clock, so the frame time is exactly the step.
 * Timer_Reset (0x00401440) writes the total and the counter directly
 * and is left alone.
 */
static double __cdecl timer_hook(void)
{
	double *total = (double *)DEMO_TIMER_TOTAL;

	if ((DWORD)_ReturnAddress() == DEMO_FRAME_TIMER_RA) {
		if (!g_firstFrame) {
			g_firstFrame = 1;
			load_report();
			agent_start();
		}
		if (g_fixed) {
			fixed_frame_start();
		} else {
			agent_frame();
			agent_service();
			keys_poll();
		}
	}
	if (g_fixed) {
		*(double *)DEMO_TIMER_COPY = *total;
		return *total;
	}
	return timer_seconds();
}

/* OURS. The agent's QUIT and a WM_QUIT seen while held end the process here. */
static void __cdecl shim_exit(int code)
{
	shim_log("exit %d", code);
	if (g_log != NULL) {
		fclose(g_log);
		g_log = NULL;
	}
	ExitProcess((UINT)code);
}

/*
 * OURS. Stands in for CheckDlgButton in the exe's import table. The
 * setup dialog's WM_INITDIALOG ticks Music (0x3f3) and nothing else
 * (Setup_DialogProc 0x004042b0). This leaves Music unticked and
 * disabled unless ERYX_SHIM_MUSIC let it play, and ticks Windowed; Run
 * reads both boxes.
 */
static BOOL WINAPI check_dlg_button(HWND dlg, int id, UINT check)
{
	BOOL ok;

	if (id != DLG_ID_MUSIC) {
		return g_checkDlgButton(dlg, id, check);
	}
	ok = g_checkDlgButton(dlg, id, g_music ? check : BST_UNCHECKED);
	if (!g_music) {
		EnableWindow(GetDlgItem(dlg, DLG_ID_MUSIC), FALSE);
	}
	g_checkDlgButton(dlg, DLG_ID_WINDOWED, BST_CHECKED);
	return ok;
}

/*
 * OURS. On the first swap, with the demo's context current: logs the
 * swap interval the context starts with and, under ERYX_SHIM_NOVSYNC,
 * sets it to 0. The demo itself never sets one.
 */
static void vsync_first_swap(void)
{
	SwapInterval_Fn    set = (SwapInterval_Fn)wglGetProcAddress("wglSwapIntervalEXT");
	GetSwapInterval_Fn get = (GetSwapInterval_Fn)wglGetProcAddress("wglGetSwapIntervalEXT");

	if (set == NULL || get == NULL) {
		shim_log("vsync: no WGL_EXT_swap_control - the interval is the driver's");
		return;
	}
	shim_log("vsync: the context starts with swap interval %d", get());
	if (g_noVsync) {
		set(0);
		shim_log("vsync: ERYX_SHIM_NOVSYNC - swap interval now %d", get());
	}
}

/*
 * OURS. Stand in for ShowWindow, SetForegroundWindow and SetFocus in
 * the exe's import table. In fixed-step mode the demo window opens
 * without taking the focus, and the focus goes back to the window that
 * had it when the demo started, so keys meant for it stay there.
 */
static BOOL WINAPI show_window(HWND wnd, int cmd)
{
	static int armed;
	BOOL       ok;

	if (!armed) {
		armed = 1;
		watch_arm_env();
	}
	if (!g_fixed) {
		return g_showWindow(wnd, cmd);
	}
	ok = g_showWindow(wnd, cmd == SW_SHOW ? SW_SHOWNA : cmd);
	if (g_prevForeground != NULL && IsWindow(g_prevForeground)) {
		g_setForeground(g_prevForeground);
	}
	return ok;
}

/* OURS */
static BOOL WINAPI set_foreground_window(HWND wnd)
{
	return g_fixed ? TRUE : g_setForeground(wnd);
}

/* OURS */
static HWND WINAPI set_focus(HWND wnd)
{
	return g_fixed ? GetFocus() : g_setFocus(wnd);
}

/*
 * OURS. Stands in for SwapBuffers in the exe's import table. When a
 * capture is asked for, reads the back buffer of the window's client
 * area first, as RGBA rows bottom up.
 */
static BOOL WINAPI swap_buffers(HDC dc)
{
	RECT r;
	int  w;
	int  h;

	if (g_firstSwap) {
		g_firstSwap = 0;
		vsync_first_swap();
	}
	if (g_captureNext && GetClientRect(WindowFromDC(dc), &r)) {
		w = r.right - r.left;
		h = r.bottom - r.top;
		if (w > 0 && h > 0 && (w != g_pixelsW || h != g_pixelsH || g_pixels == NULL)) {
			free(g_pixels);
			g_pixels = (unsigned char *)malloc((size_t)w * h * 4);
			g_pixelsW = w;
			g_pixelsH = h;
		}
		if (g_pixels != NULL) {
			glReadBuffer(GL_BACK);
			glPixelStorei(GL_PACK_ALIGNMENT, 1);
			glReadPixels(0, 0, g_pixelsW, g_pixelsH, GL_RGBA, GL_UNSIGNED_BYTE, g_pixels);
			g_captured = 1;
		}
		g_captureNext = 0;
	}
	return g_swapBuffers(dc);
}

#pragma warning(push)
#pragma warning(disable: 4702)

/* OURS. The quitting thread: lets the QUIT reply reach the client first. */
static DWORD WINAPI quit_thread(void *param)
{
	(void)param;
	Sleep(300);
	shim_exit(0);
	return 0;
}
#pragma warning(pop)

/* OURS. QUIT: ends the process shortly. */
void shim_quit_soon(void)
{
	HANDLE thread = CreateThread(NULL, 0, quit_thread, NULL, 0, NULL);

	if (thread != NULL) {
		CloseHandle(thread);
	}
}

/* OURS. A 5-byte E8 / E9 rel32 from addr to target. */
static void rel32_encode(unsigned char *out, unsigned char op, DWORD addr, const void *target)
{
	LONG rel = (LONG)((DWORD)target - (addr + 5));

	out[0] = op;
	memcpy(out + 1, &rel, 4);
}

/* OURS */
static int patch_write(const Patch *p)
{
	DWORD old;

	if (!VirtualProtect((void *)p->addr, p->len, PAGE_EXECUTE_READWRITE, &old)) {
		return 0;
	}
	memcpy((void *)p->addr, p->write, p->len);
	VirtualProtect((void *)p->addr, p->len, old, &old);
	FlushInstructionCache(GetCurrentProcess(), (void *)p->addr, p->len);
	return 1;
}

/* OURS */
static int patch_matches(const Patch *p)
{
	return memcmp((void *)p->addr, p->expect, p->len) == 0;
}

/* OURS. An environment switch set to 1. */
static int env_on(const char *name)
{
	char value[8];

	return GetEnvironmentVariableA(name, value, sizeof value) > 0 && value[0] == '1';
}

/*
 * OURS. Fixed-step mode's patches, all or none, each checked first.
 * Without them the demo would not stay held, so a mismatch turns the
 * mode off rather than half-applying it.
 */
static void fixed_install(void)
{
	unsigned int i;

	for (i = 0; i < FIXED_PATCH_COUNT; i++) {
		if (!patch_matches(&g_fixedPatches[i])) {
			shim_log("fixed-step patch at 0x%08lx differs - fixed-step mode off",
			         g_fixedPatches[i].addr);
			return;
		}
	}
	for (i = 0; i < FIXED_PATCH_COUNT; i++) {
		if (!patch_write(&g_fixedPatches[i])) {
			shim_log("VirtualProtect failed at 0x%08lx - fixed-step mode half on",
			         g_fixedPatches[i].addr);
			return;
		}
	}
	g_fixed = 1;
	g_paused = 1;
	shim_log("fixed-step mode: no dialog (1024x768 windowed), held before the first frame");
	shim_log("fixed-step mode: draws in the background; Esc does not end the demo");
}

/*
 * OURS. Refuses to patch anything but the image the addresses came
 * from: the exe at its base, every expected byte in place. All the
 * patches go in, or none.
 */
static void shim_install(void)
{
	char                   path[MAX_PATH];
	char                  *slash;
	unsigned int           i;
	CheckDlgButton_Fn      dlgValue = check_dlg_button;
	SwapBuffers_Fn         swapValue = swap_buffers;
	ShowWindow_Fn          showValue = show_window;
	SetForegroundWindow_Fn fgValue = set_foreground_window;
	SetFocus_Fn            focusValue = set_focus;
	HMODULE                user32 = GetModuleHandleA("user32.dll");
	LARGE_INTEGER          now;

	QueryPerformanceFrequency(&g_qpcFreq);
	QueryPerformanceCounter(&now);
	g_attachQpc = now.QuadPart;
	GetModuleFileNameA(NULL, path, sizeof path);
	slash = strrchr(path, '\\');
	strcpy(slash != NULL ? slash + 1 : path, "shim.log");
	g_log = fopen(path, "w");

	if ((DWORD)GetModuleHandleA(NULL) != DEMO_IMAGE_BASE) {
		shim_log("exe is not at 0x00400000 - not patching");
		return;
	}
	g_checkDlgButton = (CheckDlgButton_Fn)GetProcAddress(user32, "CheckDlgButton");
	g_showWindow = (ShowWindow_Fn)GetProcAddress(user32, "ShowWindow");
	g_setForeground = (SetForegroundWindow_Fn)GetProcAddress(user32, "SetForegroundWindow");
	g_setFocus = (SetFocus_Fn)GetProcAddress(user32, "SetFocus");
	g_swapBuffers = (SwapBuffers_Fn)GetProcAddress(GetModuleHandleA("gdi32.dll"), "SwapBuffers");
	if (g_checkDlgButton == NULL || g_swapBuffers == NULL || g_showWindow == NULL
	    || g_setForeground == NULL || g_setFocus == NULL) {
		shim_log("an entry point the shim wraps is missing - not patching");
		return;
	}
	memcpy(g_patches[1].expect, &g_checkDlgButton, 4);
	memcpy(g_patches[2].expect, &g_swapBuffers, 4);
	memcpy(g_patches[3].expect, &g_showWindow, 4);
	memcpy(g_patches[4].expect, &g_setForeground, 4);
	memcpy(g_patches[5].expect, &g_setFocus, 4);
	for (i = 0; i < PATCH_COUNT; i++) {
		if (!patch_matches(&g_patches[i])) {
			shim_log("bytes at 0x%08lx differ - not ASD-Beyond the walls of Eryx.exe,"
			         " not patching", g_patches[i].addr);
			return;
		}
	}
	g_music = env_on("ERYX_SHIM_MUSIC");
	if (!g_music && !patch_matches(&g_musicPatch)) {
		shim_log("g_musicOn at 0x%08lx is not 1 - not patching", g_musicPatch.addr);
		return;
	}
	rel32_encode(g_patches[0].write, 0xe9, DEMO_TIMER_SECONDS, (const void *)timer_hook);
	memcpy(g_patches[1].write, &dlgValue, 4);
	memcpy(g_patches[2].write, &swapValue, 4);
	memcpy(g_patches[3].write, &showValue, 4);
	memcpy(g_patches[4].write, &fgValue, 4);
	memcpy(g_patches[5].write, &focusValue, 4);
	for (i = 0; i < PATCH_COUNT; i++) {
		if (!patch_write(&g_patches[i])) {
			shim_log("VirtualProtect failed at 0x%08lx", g_patches[i].addr);
			return;
		}
	}
	if (!g_music && !patch_write(&g_musicPatch)) {
		shim_log("VirtualProtect failed at 0x%08lx", g_musicPatch.addr);
		return;
	}
	shim_log("patched: Timer_Seconds, CheckDlgButton, SwapBuffers, ShowWindow,"
	         " SetForegroundWindow, SetFocus");
	shim_log(g_music ? "music: ERYX_SHIM_MUSIC=1 - the dialog's Music box decides"
	                 : "music: OFF (g_musicOn 0); ERYX_SHIM_MUSIC=1 allows it");
	shim_log("keys: Space pauses the demo clock");
	g_noVsync = env_on("ERYX_SHIM_NOVSYNC");
	if (env_on("ERYX_SHIM_FIXED")) {
		fixed_install();
	}
}

/* OURS */
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
	(void)reserved;
	if (reason == DLL_PROCESS_ATTACH) {
		DisableThreadLibraryCalls(inst);
		g_prevForeground = GetForegroundWindow();
		if (!env_on("ERYX_SHIM_FIXED")) {
			console_open();
		}
		shim_install();
		if (g_fixed && g_prevForeground != NULL) {
			SetForegroundWindow(g_prevForeground);
		}
	} else if (reason == DLL_PROCESS_DETACH && g_log != NULL) {
		fclose(g_log);
		g_log = NULL;
	}
	return TRUE;
}
