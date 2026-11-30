/*
 * OURS. The port's fixed-function layer held against the driver's own.
 *
 *     gl1test.exe [OUTDIR]
 *
 * Each case of scenes.inc is drawn twice at 256 x 256: in a legacy GL
 * context by the driver, with glu32 and the release's glut32.dll, and
 * in a 3.3 core context by src/eryx/core/gl1 and glut.cpp. The two
 * frames are compared; a case whose frames differ writes both, and
 * their difference, as OUTDIR/NAME_driver.ppm, _port.ppm, _diff.ppm.
 * Prints per case the pixels that differ at all and by more than 2,
 * and the largest channel difference. Exit status 0 when no pixel
 * differs by more than 2. docs/subsystems/port.txt 3.
 */
#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "../eryx/core/gl1.h"
#include "../eryx/core/glut.h"

#define WGL_CONTEXT_MAJOR_VERSION_ARB    0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB    0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB     0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x0001

typedef HGLRC (WINAPI *PFN_wglCreateContextAttribsARB)(HDC dc, HGLRC share, const int *attribs);
typedef void (APIENTRY *PFN_glutCube)(GLdouble size);
typedef void (APIENTRY *PFN_glutTorus)(GLdouble r, GLdouble R, GLint sides, GLint rings);

enum { W = 256, H = 256 };

static PFN_glutCube  p_glutSolidCube, p_glutWireCube;
static PFN_glutTorus p_glutSolidTorus;

/* The driver's side. */
#define SCENE(n) driver_##n
#define G(f) gl##f
#define PERSPECTIVE gluPerspective
#define LOOKAT gluLookAt
#define GLUT_SOLIDCUBE p_glutSolidCube
#define GLUT_WIRECUBE p_glutWireCube
#define GLUT_SOLIDTORUS p_glutSolidTorus
#include "scenes.inc"
#undef SCENE
#undef G
#undef PERSPECTIVE
#undef LOOKAT
#undef GLUT_SOLIDCUBE
#undef GLUT_WIRECUBE
#undef GLUT_SOLIDTORUS

/* The port's side. */
#define SCENE(n) port_##n
#define G(f) gl1::f
#define PERSPECTIVE gl1::Perspective
#define LOOKAT gl1::LookAt
#define GLUT_SOLIDCUBE glut_SolidCube
#define GLUT_WIRECUBE glut_WireCube
#define GLUT_SOLIDTORUS glut_SolidTorus
#include "scenes.inc"

/* OURS */
static void fail(const char *what)
{
	fprintf(stderr, "gl1test: %s\n", what);
	ExitProcess(2);
}

/* OURS. A visible window and a context: legacy, or 3.3 core made through create. */
static HDC window(HINSTANCE inst, bool core, PFN_wglCreateContextAttribsARB create)
{
	static const int attribs[] = {
		WGL_CONTEXT_MAJOR_VERSION_ARB, 3, WGL_CONTEXT_MINOR_VERSION_ARB, 3,
		WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB, 0
	};
	PIXELFORMATDESCRIPTOR pfd;
	RECT                  r = { 0, 0, W, H };
	HWND                  wnd;
	HDC                   dc;
	HGLRC                 rc;

	AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION, FALSE);
	wnd = CreateWindowA("gl1test", core ? "gl1test: port" : "gl1test: driver",
	                    WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE, core ? 400 : 100, 100,
	                    r.right - r.left, r.bottom - r.top, NULL, NULL, inst, NULL);
	dc = GetDC(wnd);
	memset(&pfd, 0, sizeof pfd);
	pfd.nSize = sizeof pfd;
	pfd.nVersion = 1;
	pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	pfd.iPixelType = PFD_TYPE_RGBA;
	pfd.cColorBits = 32;
	pfd.cAlphaBits = 8;
	pfd.cDepthBits = 24;
	if (!SetPixelFormat(dc, ChoosePixelFormat(dc, &pfd), &pfd)) {
		fail("no pixel format");
	}
	rc = core ? create(dc, NULL, attribs) : wglCreateContext(dc);
	if (rc == NULL || !wglMakeCurrent(dc, rc)) {
		fail(core ? "no 3.3 core context" : "no legacy context");
	}
	return dc;
}

/* OURS. A 64 x 64 RGB checker, as Tex_LoadJpeg uploads it. */
static GLuint checker(GLint internal)
{
	std::vector<unsigned char> px(64 * 64 * 3);
	GLuint                     tex;
	int                        x, y;

	for (y = 0; y < 64; y++) {
		for (x = 0; x < 64; x++) {
			unsigned char *p = &px[(size_t)(y * 64 + x) * 3];

			p[0] = (unsigned char)(((x ^ y) & 8) ? 220 : 40);
			p[1] = (unsigned char)(x * 4);
			p[2] = (unsigned char)(y * 4);
		}
	}
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexImage2D(GL_TEXTURE_2D, 0, internal, 64, 64, 0, GL_RGB, GL_UNSIGNED_BYTE, &px[0]);
	glBindTexture(GL_TEXTURE_2D, 0);
	return tex;
}

/* OURS. 1024 x 1024 RGB, one texel in 64 a star, as stars.jpg is sparse. */
static GLuint starmap(GLint internal)
{
	std::vector<unsigned char> px(1024 * 1024 * 3, 0);
	unsigned                   seed = 12345;
	GLuint                     tex;
	size_t                     i;

	for (i = 0; i < 1024 * 1024; i++) {
		seed = seed * 1103515245u + 12345u;
		if (((seed >> 16) & 63) == 0) {
			px[i * 3] = px[i * 3 + 1] = px[i * 3 + 2] = (unsigned char)(128 + ((seed >> 8) & 127));
		}
	}
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexImage2D(GL_TEXTURE_2D, 0, internal, 1024, 1024, 0, GL_RGB, GL_UNSIGNED_BYTE, &px[0]);
	glBindTexture(GL_TEXTURE_2D, 0);
	return tex;
}

/* OURS. One case on one side, drawn from fresh state; its pixels, RGB, bottom row first. */
static void draw(int which, bool port, GLuint tex, GLuint stars, std::vector<unsigned char> &out)
{
	if (port) {
		gl1::Reset();
	}
	switch (which) {
	case 0: port ? port_lit_cubes(W, H) : driver_lit_cubes(W, H); break;
	case 1: port ? port_torus(W, H) : driver_torus(W, H); break;
	case 2: port ? port_line_quads(W, H) : driver_line_quads(W, H); break;
	case 3: port ? port_background(W, H, tex) : driver_background(W, H, tex); break;
	case 4: port ? port_lines(W, H) : driver_lines(W, H); break;
	case 5: port ? port_strips(W, H) : driver_strips(W, H); break;
	case 6: port ? port_attrib(W, H) : driver_attrib(W, H); break;
	case 7: port ? port_smooth_quads(W, H) : driver_smooth_quads(W, H); break;
	case 8: port ? port_starfield(W, H, stars) : driver_starfield(W, H, stars); break;
	}
	if (port) {
		gl1::Submit();
	}
	glFinish();
	out.resize(W * H * 3);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(0, 0, W, H, GL_RGB, GL_UNSIGNED_BYTE, &out[0]);
}

/* OURS */
static void ppm(const std::string &path, const std::vector<unsigned char> &px)
{
	FILE *f = fopen(path.c_str(), "wb");
	int   y;

	if (f == NULL) {
		return;
	}
	fprintf(f, "P6\n%d %d\n255\n", W, H);
	for (y = H - 1; y >= 0; y--) {
		fwrite(&px[(size_t)y * W * 3], 1, W * 3, f);
	}
	fclose(f);
}

/* OURS */
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
	return DefWindowProcA(h, m, w, l);
}

/* OURS */
int main(int argc, char **argv)
{
	static const char *const names[] = {
		"lit_cubes", "torus", "line_quads", "background", "lines", "strips", "attrib",
		"smooth_quads", "starfield"
	};
	enum { CASES = sizeof names / sizeof names[0] };
	std::vector<unsigned char>      a[CASES], b[CASES];
	std::string                     out = argc > 1 ? argv[1] : ".";
	HINSTANCE                       inst = GetModuleHandleA(NULL);
	HMODULE                         glut;
	WNDCLASSA                       wc;
	HDC                             dc1, dc2;
	HGLRC                           rc1;
	PFN_wglCreateContextAttribsARB  create;
	GLuint                          tex1, tex2, stars1, stars2;
	int                             c, worst = 0;

	if ((glut = LoadLibraryA("glut32.dll")) == NULL) {
		fail("no glut32.dll beside gl1test.exe");
	}
	p_glutSolidCube = (PFN_glutCube)GetProcAddress(glut, "glutSolidCube");
	p_glutWireCube = (PFN_glutCube)GetProcAddress(glut, "glutWireCube");
	p_glutSolidTorus = (PFN_glutTorus)GetProcAddress(glut, "glutSolidTorus");
	if (!p_glutSolidCube || !p_glutWireCube || !p_glutSolidTorus) {
		fail("glut32.dll lacks a shape");
	}
	memset(&wc, 0, sizeof wc);
	wc.lpfnWndProc = proc;
	wc.hInstance = inst;
	wc.lpszClassName = "gl1test";
	RegisterClassA(&wc);
	dc1 = window(inst, false, NULL);
	rc1 = wglGetCurrentContext();
	create = (PFN_wglCreateContextAttribsARB)wglGetProcAddress("wglCreateContextAttribsARB");
	tex1 = checker(3);
	stars1 = starmap(3);
	for (c = 0; c < CASES; c++) {
		glPushAttrib(GL_ALL_ATTRIB_BITS);
		draw(c, false, tex1, stars1, a[c]);
		glPopAttrib();
	}
	if (create == NULL) {
		fail("no wglCreateContextAttribsARB");
	}
	dc2 = window(inst, true, create);
	if (!GlApi_Load() || !gl1::Reset()) {
		fail("the layer will not start");
	}
	tex2 = checker(GL_RGB8);
	stars2 = starmap(GL_RGB8);
	for (c = 0; c < CASES; c++) {
		draw(c, true, tex2, stars2, b[c]);
	}
	(void)dc1;
	(void)dc2;
	(void)rc1;
	for (c = 0; c < CASES; c++) {
		std::vector<unsigned char> d(a[c].size());
		size_t                     i;
		int                        any = 0, big = 0, max = 0;

		for (i = 0; i < a[c].size(); i += 3) {
			int m = 0, k;

			for (k = 0; k < 3; k++) {
				int v = abs((int)a[c][i + k] - (int)b[c][i + k]);

				m = v > m ? v : m;
				d[i + k] = (unsigned char)(v * 8 > 255 ? 255 : v * 8);
			}
			any += m > 0;
			big += m > 2;
			max = m > max ? m : max;
		}
		printf("%-12s %6d differ, %6d by more than 2, largest %3d\n", names[c], any, big, max);
		if (any > 0) {
			ppm(out + "/" + names[c] + "_driver.ppm", a[c]);
			ppm(out + "/" + names[c] + "_port.ppm", b[c]);
			ppm(out + "/" + names[c] + "_diff.ppm", d);
		}
		worst = big > worst ? big : worst;
	}
	printf(worst == 0 ? "ALL WITHIN 2\n" : "MISMATCH\n");
	return worst == 0 ? 0 : 1;
}
