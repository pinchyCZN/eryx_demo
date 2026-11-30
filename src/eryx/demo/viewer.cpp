/*
 * OURS. Camera mode: a camera in the world over the demo's, for
 * exploring the scene, paused or not. It changes no draw - gl1 makes the
 * scene's camera and projection the viewer's (gl1::SetViewer) - and with
 * it off the picture is the demo's exactly. It has no roll: yaw turns
 * about the world's vertical and pitch stops short of straight up or
 * down, so the horizon stays level. The free camera stays where it is
 * put; a rig (1 follow, 2 chase, 3 front) moves with the demo's camera,
 * the viewer's offset and look added to its own. docs/subsystems/port.txt
 * 2.
 */
#include "framework.h"

#include <math.h>
#include <stdio.h>

#include "../core/gl1.h"
#include "demo.h"

enum { PITCH_MAX = 85 };
static const double PI = 3.14159265358979323846;
static const double LOOK_DEGREES = 0.2;   /* a mouse pixel at zoom 1 */
static const double ZOOM_STEP = 1.25;     /* a wheel notch */
static const double ZOOM_IN = 20.0, ZOOM_OUT = 0.2;
static const double SPEED_MIN = 0.05, SPEED_MAX = 20.0;
static const double FLY = 10.0;           /* W A S D Q E: scene units a second */
static const double FLY_SLOW = 2.5;       /* the arrows */
static const double SPRINT = 4.0;         /* Shift held */

static bool   s_on, s_perspective = true, s_enter, s_adopting;
static int    s_rig;   /* gl1::VIEWER_FREE, or a rig: s_eye an offset, s_yaw and s_pitch added */
static double s_eye[3], s_yaw, s_pitch, s_zoom = 1.0, s_speed = 1.0;
static bool   s_held[2][6];   /* [normal, slow][forward, back, left, right, down, up] */

/*
 * OURS. Hands the viewer to gl1 before a frame. Entering camera mode,
 * or a reset, has gl1 take the frame's own scene camera as the pose -
 * its eye, looking where it looks - and the pose is read back here the
 * frame after.
 */
void Viewer_Apply(const Eryx_Ctx *ctx)
{
	double d[3];
	bool   adopt = s_enter && s_rig == gl1::VIEWER_FREE;

	d[0] = (double)ctx->centre.x - ctx->eye.x;
	d[1] = (double)ctx->centre.y - ctx->eye.y;
	d[2] = (double)ctx->centre.z - ctx->eye.z;
	if (s_enter) {
		s_enter = false;
		s_adopting = true;
		s_zoom = 1.0;
	} else if (s_adopting && gl1::ViewerPose(s_eye, &s_yaw, &s_pitch)) {
		s_adopting = false;
	}
	gl1::SetViewer(s_on, s_perspective, s_rig, s_eye, s_yaw, s_pitch, s_zoom,
	               sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), adopt);
}

/* OURS. C or a middle click: the free camera, each entry at the scene camera. */
void App_CameraToggle(void)
{
	s_on = !s_on;
	s_rig = gl1::VIEWER_FREE;
	s_enter = s_on;
}

/* OURS. 1, 2, 3: a rig, with no offset, look or zoom of the viewer's; 4 (rig -1): camera mode off. */
void App_CameraRig(int rig)
{
	s_on = rig >= 0;
	s_rig = rig >= 0 ? rig : gl1::VIEWER_FREE;
	s_enter = false;
	s_adopting = false;
	s_eye[0] = s_eye[1] = s_eye[2] = 0.0;
	s_yaw = s_pitch = 0.0;
	s_zoom = 1.0;
}

/* OURS */
bool App_CameraOn(void)
{
	return s_on;
}

/* OURS. X: the perspective lens or the demo's ortho box. */
void App_CameraLens(void)
{
	s_perspective = !s_perspective;
}

/* OURS. A right click: the free camera back to the scene camera, a rig's offset and look cleared. */
void App_CameraReset(void)
{
	if (s_rig == gl1::VIEWER_FREE) {
		s_enter = s_on;
	} else if (s_on) {
		App_CameraRig(s_rig);
	}
}

/* OURS. Z: level, looking at the horizon; in a rig, the pitch that cancels the rig's. */
void App_CameraLevel(void)
{
	double ry, rp;

	if (s_adopting) {
		return;
	}
	gl1::ViewerRig(&ry, &rp);
	s_pitch = s_rig == gl1::VIEWER_FREE ? 0.0 : -rp;
}

/* OURS. A flying key down or up. */
void App_CameraKey(int dir, bool slow, bool down)
{
	if (dir >= 0 && dir < 6) {
		s_held[slow ? 1 : 0][dir] = down;
	}
}

/* OURS. The mouse's look: right turns right, up looks up; slower when zoomed in. */
void App_CameraLook(int dx, int dy)
{
	double ry = 0.0, rp = 0.0;

	if (!s_on || s_adopting) {
		return;
	}
	if (s_rig != gl1::VIEWER_FREE) {
		gl1::ViewerRig(&ry, &rp);
	}
	s_yaw += dx * LOOK_DEGREES / s_zoom;
	s_pitch -= dy * LOOK_DEGREES / s_zoom;
	while (s_yaw > 180.0) {
		s_yaw -= 360.0;
	}
	while (s_yaw < -180.0) {
		s_yaw += 360.0;
	}
	if (rp + s_pitch > PITCH_MAX) {
		s_pitch = PITCH_MAX - rp;
	}
	if (rp + s_pitch < -PITCH_MAX) {
		s_pitch = -PITCH_MAX - rp;
	}
}

/* OURS. The wheel: a notch forward zooms in, or, with speed, flies faster. */
void App_CameraWheel(int notches, bool speed)
{
	double *v = speed ? &s_speed : &s_zoom;
	double  lo = speed ? SPEED_MIN : ZOOM_OUT, hi = speed ? SPEED_MAX : ZOOM_IN;

	if (!s_on) {
		return;
	}
	*v *= pow(ZOOM_STEP, notches);
	if (*v > hi) {
		*v = hi;
	}
	if (*v < lo) {
		*v = lo;
	}
}

/*
 * OURS. Flying, once a host frame on the host's own clock, so it flies
 * while the demo is paused: W and S along the view, pitch and all, A and
 * D sideways and level, Q and E down and up the world's vertical; the
 * arrows slowly; Shift faster; the wheel's speed on all of them. In a
 * rig the move, made along the look as seen, goes into the offset in
 * the rig's frame: its right, the world's up, its level forward.
 */
void App_CameraFly(double dt, bool sprint)
{
	double ry = 0.0, rp = 0.0, y, p, ahead = 0.0, side = 0.0, rise = 0.0, speed, m[3];
	int    i;

	if (!s_on || s_adopting) {
		return;
	}
	if (s_rig != gl1::VIEWER_FREE) {
		gl1::ViewerRig(&ry, &rp);
	}
	y = (ry + s_yaw) * PI / 180.0;
	p = (rp + s_pitch) * PI / 180.0;
	for (i = 0; i < 2; i++) {
		speed = (i == 0 ? FLY : FLY_SLOW) * s_speed * (sprint ? SPRINT : 1.0);
		ahead += ((s_held[i][0] ? 1.0 : 0.0) - (s_held[i][1] ? 1.0 : 0.0)) * speed;
		side += ((s_held[i][3] ? 1.0 : 0.0) - (s_held[i][2] ? 1.0 : 0.0)) * speed;
		rise += ((s_held[i][5] ? 1.0 : 0.0) - (s_held[i][4] ? 1.0 : 0.0)) * speed;
	}
	if (dt > 0.1) {
		dt = 0.1;
	}
	m[0] = (ahead * cos(p) * sin(y) + side * cos(y)) * dt;
	m[1] = (ahead * sin(p) + rise) * dt;
	m[2] = (-ahead * cos(p) * cos(y) + side * sin(y)) * dt;
	if (s_rig == gl1::VIEWER_FREE) {
		s_eye[0] += m[0];
		s_eye[1] += m[1];
		s_eye[2] += m[2];
	} else {
		ry *= PI / 180.0;
		s_eye[0] += m[0] * cos(ry) + m[2] * sin(ry);
		s_eye[1] += m[1];
		s_eye[2] += m[0] * sin(ry) - m[2] * cos(ry);
	}
}

/* OURS. Camera mode for the title, or "" when it is off. */
const char *App_CameraDescribe(void)
{
	static char text[192];

	if (!s_on) {
		return "";
	}
	static const char *const rig[4] = { "free", "follow", "chase", "front" };

	sprintf(text, " [camera %s %s %s %.1f %.1f %.1f, yaw %.0f, pitch %.0f, zoom %.2f, speed %.2f]",
	        rig[s_rig], s_perspective ? "perspective" : "ortho", s_rig == gl1::VIEWER_FREE ? "at" : "offset",
	        s_eye[0], s_eye[1], s_eye[2], s_yaw, s_pitch, s_zoom, s_speed);
	return text;
}
