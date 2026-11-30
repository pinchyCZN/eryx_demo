/*
 * The core's face to a host: the original's WinMain, GL_Init,
 * GL_ResizeScene, Demo_Init and Demo_DrawFrame without the window. The
 * host owns the window, the context and the clock (CLAUDE.md rule 20).
 */
#ifndef ERYX_FRAMEWORK_H
#define ERYX_FRAMEWORK_H

#include <stdio.h>

#include <vector>

/* The host's Timer_Seconds and Timer_Reset (docs/subsystems/framework.txt 5). */
struct Timer {
	double (*seconds)(void);
	void (*reset)(void);
};

/* False, with what failed in error, when the demo cannot start; music is g_musicOn. */
bool App_Init(int width, int height, Timer timer, bool music, const char **error);
void App_Resize(int width, int height);
bool App_Frame(bool active, bool escape);
const char *App_Title(void);

/* OURS. The loading screen in the current context, before App_Init; the host shows it. */
bool App_Loading(int width, int height);

/* OURS. Camera mode, the viewer's (demo/viewer.cpp): the host's keys and mouse. */
enum { CAM_FORWARD, CAM_BACK, CAM_LEFT, CAM_RIGHT, CAM_DOWN, CAM_UP };
void        App_CameraToggle(void);
void        App_CameraRig(int rig);
bool        App_CameraOn(void);
void        App_CameraLens(void);
void        App_CameraReset(void);
void        App_CameraLevel(void);
void        App_CameraKey(int dir, bool slow, bool down);
void        App_CameraLook(int dx, int dy);
void        App_CameraWheel(int notches, bool speed);
void        App_CameraFly(double dt, bool sprint);
const char *App_CameraDescribe(void);

/* OURS. Writes what Demo_Load made to dir (docs/subsystems/port.txt 2). */
bool App_LoadTest(const char *dir);

/* OURS. ] and [: the next or previous stop; the new g_demoTime, for the music. */
double App_Skip(int dir);

/* OURS. g_demoTime, read only. */
double App_DemoTime(void);

/* OURS. Where Map_DrawObjects logs its object draws, or NULL. */
void App_SetObjectLog(FILE *f);

/* OURS. --profile's frame lines into f (port.txt 3.2), on clock; NULL stops them. */
void App_SetProfile(FILE *f, double (*clock)(void));

/* OURS. demo->heights, raw, for tools/framecheck.py. */
bool App_WriteHeights(const char *path);

#endif
