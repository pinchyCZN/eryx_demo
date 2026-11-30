#include "crt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "types.h"

/* holdrand, 0x00457118: 1 until srand. */
static u32 s_holdrand = 1;

/* ORIGIN 0x00433f8a srand */
void Crt_Srand(unsigned seed)
{
	s_holdrand = seed;
}

/* ORIGIN 0x00433f94 rand */
int Crt_Rand(void)
{
	s_holdrand = s_holdrand * 0x343fdu + 0x269ec3u;
	return (int)((s_holdrand >> 16) & 0x7fff);
}

/*
 * ORIGIN 0x0044041a _gcvt, Visual Studio 2003's. The decimal exponent
 * of the 17-digit _fltout picks the form: E (_cftoe, ndigit - 1
 * decimals, a sign and three exponent digits: "7.3425e-002") below
 * 0.1 or from 10^ndigit, F (_cftof, ndigit - decpt decimals) between;
 * then the zeros before the 'e' or the end are dropped, the point kept
 * ("1."). Divergence: the digits are the host printf's, correctly
 * rounded, where the CRT rounded its own 17-digit string.
 */
char *Crt_Gcvt(double value, int ndigit, char *buf)
{
	char  e[40];
	char *p, *stop, *q;
	int   decpt;

	sprintf(e, "%.16e", value);
	decpt = atoi(strchr(e, 'e') + 1) + 1;
	if (value == 0.0) {
		decpt = 0;
	}
	if (decpt - 1 < -1 || decpt - 1 > ndigit - 1) {
		int x;

		sprintf(e, "%.*e", ndigit - 1, value);
		p = strchr(e, 'e');
		x = atoi(p + 1);
		*p = '\0';
		sprintf(buf, "%se%c%03d", e, x < 0 ? '-' : '+', x < 0 ? -x : x);
	} else {
		sprintf(buf, "%.*f", ndigit - decpt, value);
	}
	p = strchr(buf, '.');
	if (p != NULL) {
		stop = p + 1;
		while (*stop != '\0' && *stop != 'e') {
			stop++;
		}
		q = stop - 1;
		while (*q == '0') {
			q--;
		}
		memmove(q + 1, stop, strlen(stop) + 1);
	}
	return buf;
}
