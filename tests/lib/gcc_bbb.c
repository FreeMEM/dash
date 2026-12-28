/* Dos fallos del optimizador de gcc 6.5.0b (-fbbb) en 68020 y FPU: tests/test_gcc_bbb.dash */
#include "gcc_bbb.h"
double fabs(double);

/* pasada "p" (DeltaSoft-Amiga, issue 54 de Tachyon): el puntero salía del bucle sin avanzar */
__attribute__((cold, noinline)) long bbb_suma(const unsigned char *s, long *len)
{
    const unsigned char *p = s;
    long n = 0;
    while (*p) n += *p++;
    *len = p - s;
    return n;
}

/* pasada "b": leía de la dirección 8 en vez de la matriz */
static double matriz[6];

__attribute__((noinline)) void bbb_pon(int i, double v) { matriz[i] = v; }

__attribute__((noinline)) static int mayor(int w, int recta, double v) { return recta ? w + (int)v : w - (int)v; }

__attribute__((noinline)) int bbb_recta(int w)
{
    const double *m = matriz;
    double e = fabs(m[0]) + fabs(m[1]);
    double f = fabs(m[2]) + fabs(m[3]);
    return mayor(w, e > f, e > f ? e : f);
}
