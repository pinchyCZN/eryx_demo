/*
 * The exe's own C runtime rand and srand: the demo seeds and draws from
 * them every frame, so the sequence must be MSVC's on every host. And
 * its _gcvt, whose text the 3D numbers print.
 */
#ifndef ERYX_CRT_H
#define ERYX_CRT_H

void Crt_Srand(unsigned seed);
int  Crt_Rand(void);
char *Crt_Gcvt(double value, int ndigit, char *buf);

#endif
