/*
 * OURS. The original's fixed-function GL 1.x, over a 3.3 core / ES 3.0
 * context: each gl1:: call has the shape and the GL_ enums of the GL or
 * GLU call it stands for, so a transcription reads as the original
 * does. It keeps GL 1.x's state - current colour, normal and texture
 * coordinate, matrices, the light, the material and colour material,
 * the enables - and draws each glBegin ... glEnd with one shader that
 * does GL's per-vertex lighting. docs/subsystems/port.txt 3.
 *
 * It covers what the release calls (docs/subsystems/port.txt 3): one
 * light, GL_LIGHT0, of which only the position is set; the material
 * only through colour material; the texture environment GL_MODULATE.
 * Display lists record only what the font's lists hold (gl1.cpp).
 * [open] wide lines in the browser.
 */
#ifndef ERYX_GL1_H
#define ERYX_GL1_H

#include "glapi.h"

#ifndef GL_SMOOTH
#define GL_QUADS                       0x0007
#define GL_QUAD_STRIP                  0x0008
#define GL_POLYGON                     0x0009
#define GL_FLAT                        0x1d00
#define GL_SMOOTH                      0x1d01
#define GL_MODELVIEW                   0x1700
#define GL_PROJECTION                  0x1701
#define GL_TEXTURE                     0x1702
#define GL_MODELVIEW_MATRIX            0x0ba6
#define GL_PROJECTION_MATRIX           0x0ba7
#define GL_PERSPECTIVE_CORRECTION_HINT 0x0c50
#define GL_LIGHTING                    0x0b50
#define GL_LIGHT0                      0x4000
#define GL_COLOR_MATERIAL              0x0b57
#define GL_FOG                         0x0b60
#define GL_NORMALIZE                   0x0ba1
#define GL_POSITION                    0x1203
#define GL_AMBIENT                     0x1200
#define GL_DIFFUSE                     0x1201
#define GL_SPECULAR                    0x1202
#define GL_EMISSION                    0x1600
#define GL_AMBIENT_AND_DIFFUSE         0x1602
#define GL_LIGHT_MODEL_AMBIENT         0x0b53
#define GL_POINT                       0x1b00
#define GL_LINE                        0x1b01
#define GL_FILL                        0x1b02
#define GL_ALL_ATTRIB_BITS             0xffffffff
#define GL_LIST_BIT                    0x00020000
#define GL_COMPILE                     0x1300
#endif

namespace gl1 {

/* A fresh context's state; makes the shader. False if it will not build. */
bool Reset(void);

void Enable(GLenum cap);
void Disable(GLenum cap);
bool IsEnabled(GLenum cap);

void ShadeModel(GLenum mode);
void Hint(GLenum target, GLenum mode);
void ClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
void ClearDepth(GLdouble depth);
void Clear(GLbitfield mask);
void DepthFunc(GLenum func);
void DepthMask(GLboolean flag);
void BlendFunc(GLenum sfactor, GLenum dfactor);
void Viewport(GLint x, GLint y, GLsizei w, GLsizei h);
void PolygonMode(GLenum face, GLenum mode);
void LineWidth(GLfloat width);
void BindTexture(GLenum target, GLuint texture);
void PushAttrib(GLbitfield mask);
void PopAttrib(void);
void Flush(void);

/* Draws what is batched; before the frame is read or swapped. */
void Submit(void);

void MatrixMode(GLenum mode);
void LoadIdentity(void);
void LoadMatrixf(const GLfloat *m);
void MultMatrixf(const GLfloat *m);
void MultMatrixd(const GLdouble *m);
void PushMatrix(void);
void PopMatrix(void);
void Translatef(GLfloat x, GLfloat y, GLfloat z);
void Translated(GLdouble x, GLdouble y, GLdouble z);
void Rotatef(GLfloat angle, GLfloat x, GLfloat y, GLfloat z);
void Scalef(GLfloat x, GLfloat y, GLfloat z);
void Ortho(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f);
enum { VIEWER_FREE, VIEWER_FOLLOW, VIEWER_CHASE, VIEWER_FRONT };
void SetViewer(bool on, bool perspective, int rig, const double *eye, double yaw, double pitch,
               double zoom, double focus, bool adopt);
void ViewerRig(double *yaw, double *pitch);
bool ViewerPose(double *eye, double *yaw, double *pitch);
void GetFloatv(GLenum pname, GLfloat *out);

void Lightfv(GLenum light, GLenum pname, const GLfloat *params);
void LightModelfv(GLenum pname, const GLfloat *params);
void ColorMaterial(GLenum face, GLenum mode);

GLuint GenLists(GLsizei range);
void   NewList(GLuint list, GLenum mode);
void   EndList(void);
void   CallList(GLuint list);
void   ListBase(GLuint base);

/* OURS. Retained shapes (docs/subsystems/port.txt 3): RetainedDraw, else glBegin between Begin and End. */
bool RetainedDraw(const void *what, double a, double b, int c, int d);
void RetainedBegin(const void *what, double a, double b, int c, int d);
void RetainedEnd(void);
void RetainedPrepare(bool on);
void RetainedWarm(void);

void Begin(GLenum mode);
void End(void);
void Vertex3f(GLfloat x, GLfloat y, GLfloat z);
void Vertex3fv(const GLfloat *v);
void Normal3f(GLfloat x, GLfloat y, GLfloat z);
void Normal3fv(const GLfloat *n);
void Color3f(GLfloat r, GLfloat g, GLfloat b);
void Color4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
void TexCoord2f(GLfloat s, GLfloat t);

/* GLU */
void Perspective(GLdouble fovy, GLdouble aspect, GLdouble zNear, GLdouble zFar);
void LookAt(GLdouble eyeX, GLdouble eyeY, GLdouble eyeZ, GLdouble cX, GLdouble cY, GLdouble cZ,
            GLdouble upX, GLdouble upY, GLdouble upZ);

/* The current modelview and projection, column-major as GL keeps them. */
const GLfloat *Modelview(void);
const GLfloat *Projection(void);

}

#endif
