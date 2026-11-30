/*
 * The three GLUT shapes the release draws, on gl1. GLUT is a library
 * (glut32.dll), not ASD's code: these are GLUT 3.7's glut_shapes.c, the
 * code the release's DLL holds (docs/subsystems/port.txt 3).
 */
#ifndef ERYX_GLUT_H
#define ERYX_GLUT_H

void glut_SolidCube(double size);
void glut_WireCube(double size);
void glut_SolidTorus(double innerRadius, double outerRadius, int nsides, int rings);

#endif
