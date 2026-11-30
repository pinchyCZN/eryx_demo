/*
 * OURS. What shim.c offers the agent: its log, the pause it drives from
 * the keyboard, the fixed-step mode, the frame capture and the load
 * timing.
 */
#ifndef SHIM_H
#define SHIM_H

#define DEMO_TIME      0x0045a340   /* double, g_demoTime                  */
#define DEMO_OBJECT    0x0045a178   /* g_demo, the demo object             */
#define DEMO_CLOCK_OFF 0x28         /* double, the demo object's own clock */

void   shim_log(const char *fmt, ...);
void   shim_pause(int on);
int    shim_paused(void);
int    shim_music(void);
int    shim_fixed(void);
int    shim_held(void);
void   shim_quit_soon(void);

/* The demo object's clock C (docs/effects/level.txt 1); 0 if no object yet. */
int    shim_scene_clock(double *c);

/* Seconds from the shim's load to the first frame; 0 until then. */
double shim_load_seconds(void);

/* The frame SwapBuffers last showed, read back first when asked. */
void   shim_capture_next(void);
int    shim_captured(void);
void   shim_capture_get(const unsigned char **pixels, int *w, int *h);

#endif
