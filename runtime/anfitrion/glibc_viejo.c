/* Las funciones __isoc23_* que glibc 2.38 pone en lugar de strtol, sscanf... cuando se compila con _GNU_SOURCE (el
   C de otros, como el de Tachyon) o en C23. No tienen versión de antes: aquí se definen llamando a las de siempre,
   que solo difieren en aceptar el prefijo 0b y %b. Así un programa hecho en este PC arranca con una glibc anterior
   a la 2.38 (Ubuntu 22.04, Debian 12, Raspberry Pi OS). Va en una biblioteca: solo entra lo que se pide.
   (Dash 3.0, E12d; tools/anfitrion.py, glibc_viejo) */
#undef _GNU_SOURCE
#undef _ISOC2X_SOURCE
#undef _ISOC23_SOURCE
#define _DEFAULT_SOURCE 1
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <inttypes.h>

long __isoc23_strtol(const char *s, char **e, int b) { return strtol(s, e, b); }
long long __isoc23_strtoll(const char *s, char **e, int b) { return strtoll(s, e, b); }
unsigned long __isoc23_strtoul(const char *s, char **e, int b) { return strtoul(s, e, b); }
unsigned long long __isoc23_strtoull(const char *s, char **e, int b) { return strtoull(s, e, b); }
intmax_t __isoc23_strtoimax(const char *s, char **e, int b) { return strtoimax(s, e, b); }
uintmax_t __isoc23_strtoumax(const char *s, char **e, int b) { return strtoumax(s, e, b); }
long __isoc23_wcstol(const wchar_t *s, wchar_t **e, int b) { return wcstol(s, e, b); }
unsigned long __isoc23_wcstoul(const wchar_t *s, wchar_t **e, int b) { return wcstoul(s, e, b); }

int __isoc23_vsscanf(const char *s, const char *f, va_list ap) { return vsscanf(s, f, ap); }
int __isoc23_vfscanf(FILE *fp, const char *f, va_list ap) { return vfscanf(fp, f, ap); }
int __isoc23_vscanf(const char *f, va_list ap) { return vscanf(f, ap); }

int __isoc23_sscanf(const char *s, const char *f, ...)
{
    va_list ap;
    int r;
    va_start(ap, f);
    r = vsscanf(s, f, ap);
    va_end(ap);
    return r;
}

int __isoc23_fscanf(FILE *fp, const char *f, ...)
{
    va_list ap;
    int r;
    va_start(ap, f);
    r = vfscanf(fp, f, ap);
    va_end(ap);
    return r;
}

int __isoc23_scanf(const char *f, ...)
{
    va_list ap;
    int r;
    va_start(ap, f);
    r = vscanf(f, ap);
    va_end(ap);
    return r;
}
