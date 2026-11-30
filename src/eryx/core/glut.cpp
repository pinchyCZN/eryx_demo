#include "glut.h"

#include <math.h>

#include "gl1.h"

/* OURS. The retained shapes' keys (gl1::RetainedDraw). */
static const char k_solidCube[] = "glutSolidCube";
static const char k_wireCube[] = "glutWireCube";
static const char k_solidTorus[] = "glutSolidTorus";

/*
 * OURS, from GLUT 3.7's drawBox: six faces from the last to the first,
 * one normal each. Its tables are at glut32.dll+0x30aec and +0x30b34;
 * glutSolidCube passes GL_QUADS and glutWireCube GL_LINE_LOOP.
 */
static void drawBox(GLfloat size, GLenum type)
{
	static const GLfloat n[6][3] = {
		{ -1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f },
		{ 0.0f, -1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, -1.0f }
	};
	static const int faces[6][4] = {
		{ 0, 1, 2, 3 }, { 3, 2, 6, 7 }, { 7, 6, 5, 4 },
		{ 4, 5, 1, 0 }, { 5, 6, 2, 1 }, { 7, 4, 0, 3 }
	};
	GLfloat v[8][3];
	int     i;

	v[0][0] = v[1][0] = v[2][0] = v[3][0] = -size / 2;
	v[4][0] = v[5][0] = v[6][0] = v[7][0] = size / 2;
	v[0][1] = v[1][1] = v[4][1] = v[5][1] = -size / 2;
	v[2][1] = v[3][1] = v[6][1] = v[7][1] = size / 2;
	v[0][2] = v[3][2] = v[4][2] = v[7][2] = -size / 2;
	v[1][2] = v[2][2] = v[5][2] = v[6][2] = size / 2;
	for (i = 5; i >= 0; i--) {
		gl1::Begin(type);
		gl1::Normal3fv(n[i]);
		gl1::Vertex3fv(v[faces[i][0]]);
		gl1::Vertex3fv(v[faces[i][1]]);
		gl1::Vertex3fv(v[faces[i][2]]);
		gl1::Vertex3fv(v[faces[i][3]]);
		gl1::End();
	}
}

/*
 * OURS, from GLUT 3.7's doughnut: rings quad strips from the last ring
 * to the first, nsides + 1 pairs each, every value a GLfloat.
 */
static void doughnut(GLfloat r, GLfloat R, GLint nsides, GLint rings)
{
	GLfloat theta, phi, theta1, cosTheta, sinTheta, cosTheta1, sinTheta1;
	GLfloat ringDelta, sideDelta;
	int     i, j;

	ringDelta = (GLfloat)(2.0 * 3.14159265358979323846 / rings);
	sideDelta = (GLfloat)(2.0 * 3.14159265358979323846 / nsides);
	theta = 0.0f;
	cosTheta = 1.0f;
	sinTheta = 0.0f;
	for (i = rings - 1; i >= 0; i--) {
		theta1 = theta + ringDelta;
		cosTheta1 = (GLfloat)cos(theta1);
		sinTheta1 = (GLfloat)sin(theta1);
		gl1::Begin(GL_QUAD_STRIP);
		phi = 0.0f;
		for (j = nsides; j >= 0; j--) {
			GLfloat cosPhi, sinPhi, dist;

			phi += sideDelta;
			cosPhi = (GLfloat)cos(phi);
			sinPhi = (GLfloat)sin(phi);
			/* x87: the exact product, one rounding at the store */
			dist = (GLfloat)((double)R + (double)r * (double)cosPhi);
			gl1::Normal3f(cosTheta1 * cosPhi, -sinTheta1 * cosPhi, sinPhi);
			gl1::Vertex3f(cosTheta1 * dist, -sinTheta1 * dist, r * sinPhi);
			gl1::Normal3f(cosTheta * cosPhi, -sinTheta * cosPhi, sinPhi);
			gl1::Vertex3f(cosTheta * dist, -sinTheta * dist, r * sinPhi);
		}
		gl1::End();
		theta = theta1;
		cosTheta = cosTheta1;
		sinTheta = sinTheta1;
	}
}

/* OURS, GLUT 3.7's glutSolidCube */
void glut_SolidCube(double size)
{
	if (!gl1::RetainedDraw(k_solidCube, size, 0.0, 0, 0)) {
		gl1::RetainedBegin(k_solidCube, size, 0.0, 0, 0);
		drawBox((GLfloat)size, GL_QUADS);
		gl1::RetainedEnd();
	}
}

/* OURS, GLUT 3.7's glutWireCube */
void glut_WireCube(double size)
{
	if (!gl1::RetainedDraw(k_wireCube, size, 0.0, 0, 0)) {
		gl1::RetainedBegin(k_wireCube, size, 0.0, 0, 0);
		drawBox((GLfloat)size, GL_LINE_LOOP);
		gl1::RetainedEnd();
	}
}

/* OURS, GLUT 3.7's glutSolidTorus */
void glut_SolidTorus(double innerRadius, double outerRadius, int nsides, int rings)
{
	if (!gl1::RetainedDraw(k_solidTorus, innerRadius, outerRadius, nsides, rings)) {
		gl1::RetainedBegin(k_solidTorus, innerRadius, outerRadius, nsides, rings);
		doughnut((GLfloat)innerRadius, (GLfloat)outerRadius, nsides, rings);
		gl1::RetainedEnd();
	}
}
