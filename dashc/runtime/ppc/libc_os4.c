/* La biblioteca de C de la orden dash en AmigaOS 4: ficheros, memoria, entorno y hora sobre dos.library y exec, para que
   la orden no lleve nada del SDK (los programas que hace ya no lo llevaban: arranque_os4.c). Los números, en libc_num.c;
   los textos, el arranque y setjmp, en arranque_os4.c. */
#undef __USE_INLINE__
#include <exec/exec.h>
#include <dos/dos.h>
#include <dos/datetime.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include "dash_libc.h"

/* --- memoria: con su tamaño delante, para realloc (el charco es de arranque_os4.c) --------------------------------- */

void *dash_pide(size_t n);
void dash_suelta(void *p);

void *malloc(size_t n)
{
    size_t *p;
    if (n > 0x7FFFFFF0 || !(p = dash_pide(n + 16))) return NULL;
    *p = n;
    return (char *)p + 16;
}

void free(void *p)
{
    if (p) dash_suelta((char *)p - 16);
}

void *calloc(size_t n, size_t t)
{
    void *p;
    if (t && n > 0x7FFFFFF0 / t) return NULL;
    p = malloc(n * t);
    return p ? memset(p, 0, n * t) : NULL;
}

void *realloc(void *p, size_t n)
{
    size_t antes = p ? *(size_t *)((char *)p - 16) : 0;
    void *q;
    if (p && n <= antes && n >= antes / 2) return p;
    if (!(q = malloc(n))) return NULL;
    if (p) {
        memcpy(q, p, antes < n ? antes : n);
        free(p);
    }
    return q;
}

/* --- textos ------------------------------------------------------------------------------------------------------- */

void *memchr(const void *a, int c, size_t n)
{
    const unsigned char *p = a;
    for (; n; n--, p++)
        if (*p == (unsigned char)c) return (void *)p;
    return NULL;
}

int strcasecmp(const char *a, const char *b)
{
    for (; tolower((unsigned char)*a) == tolower((unsigned char)*b); a++, b++)
        if (!*a) return 0;
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

char *strncat(char *a, const char *b, size_t n)
{
    char *p = a + strlen(a);
    while (n-- && *b) *p++ = *b++;
    *p = 0;
    return a;
}

char *strtok(char *s, const char *sep)
{
    static char *sigue;
    char *r;
    if (!s) s = sigue;
    if (!s) return NULL;
    while (*s && strchr(sep, *s)) s++;
    if (!*s) return sigue = NULL;
    for (r = s; *s && !strchr(sep, *s); s++) ;
    if (*s) *s++ = 0;
    sigue = s;
    return r;
}

int atoi(const char *s) { return (int)strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }

/* --- ficheros: con un búfer suyo, que se llena al leer o se vacía al escribir --------------------------------------- */

struct dash_file {
    BPTR fh;
    int escribe, consola, mal;
    long n, pos;                  /* al leer: lo que hay en b y por dónde va; al escribir: n, lo que espera */
    long sitio;                   /* dónde está el fichero (para ftell) */
    char b[8192];
};

static struct dash_file salida_f, error_f, *abiertos[16];
FILE *dash_stdout = &salida_f, *dash_stderr = &error_f;

void dash_libc_ini(void)
{
    salida_f.fh = IDOS->Output();
    error_f.fh = IDOS->ErrorOutput();
    if (!error_f.fh) error_f.fh = salida_f.fh;
    salida_f.escribe = error_f.escribe = salida_f.consola = error_f.consola = 1;
}

FILE *fopen(const char *n, const char *m)
{
    struct dash_file *f;
    int k, w = *m == 'w';
    if (*m != 'r' && !w) return NULL;                                 /* (solo leer o escribir de nuevo) */
    for (k = 0; abiertos[k]; k++)
        if (k == 15) return NULL;
    if (!(f = calloc(1, sizeof *f))) return NULL;
    f->escribe = w;
    f->fh = IDOS->Open(n, w ? MODE_NEWFILE : MODE_OLDFILE);
    if (!f->fh) {
        free(f);
        return NULL;
    }
    return abiertos[k] = f;
}

int fflush(FILE *f)
{
    char *p = f->b;
    if (!f->escribe) return 0;
    while (f->n > 0) {
        long k = f->fh ? IDOS->Write(f->fh, p, f->n) : f->n;          /* (sin salida, desde el Workbench: se pierde) */
        if (k <= 0) { f->mal = 1; f->n = 0; break; }
        p += k;
        f->n -= k;
        f->sitio += k;
    }
    return f->mal ? EOF : 0;
}

int fclose(FILE *f)
{
    int k, r = fflush(f);
    if (f->consola) return r;
    if (!IDOS->Close(f->fh)) r = EOF;
    for (k = 0; k < 16; k++) if (abiertos[k] == f) abiertos[k] = NULL;
    for (k = 0; k < 15; k++) if (!abiertos[k]) { abiertos[k] = abiertos[k + 1]; abiertos[k + 1] = NULL; }
    free(f);
    return r;
}

size_t fread(void *a, size_t t, size_t n, FILE *f)
{
    char *d = a;
    size_t falta = t * n, hecho = 0;
    if (!falta || f->escribe) return 0;
    while (hecho < falta) {
        size_t hay = f->n - f->pos, q = falta - hecho;
        long k;
        if (hay) {
            if (hay > q) hay = q;
            memcpy(d + hecho, f->b + f->pos, hay);
            f->pos += hay;
            hecho += hay;
            continue;
        }
        k = IDOS->Read(f->fh, q >= sizeof f->b ? d + hecho : f->b, q >= sizeof f->b ? (long)q : (long)sizeof f->b);
        if (k <= 0) { f->mal |= k < 0; break; }
        f->sitio += k;
        f->n = f->pos = 0;
        if (q >= sizeof f->b) hecho += k;
        else f->n = k;
    }
    return hecho / t;
}

size_t fwrite(const void *a, size_t t, size_t n, FILE *f)
{
    const char *s = a;
    size_t falta = t * n;
    int linea = f->consola && falta && memchr(s, '\n', falta) != NULL;
    if (!falta || !f->escribe) return 0;
    while (falta) {
        size_t k = sizeof f->b - f->n;
        if (k > falta) k = falta;
        memcpy(f->b + f->n, s, k);
        f->n += k;
        s += k;
        falta -= k;
        if (f->n == sizeof f->b && fflush(f)) return 0;
    }
    if ((linea || f == dash_stderr) && fflush(f)) return 0;
    return n;
}

long ftell(FILE *f) { return f->escribe ? f->sitio + f->n : f->sitio - (f->n - f->pos); }

int fseek(FILE *f, long p, int d)
{
    if (f->escribe) fflush(f);
    else if (d == SEEK_CUR) p -= f->n - f->pos;
    f->n = f->pos = 0;
    if (!IDOS->ChangeFilePosition(f->fh, p, d == SEEK_SET ? OFFSET_BEGINNING : d == SEEK_CUR ? OFFSET_CURRENT : OFFSET_END)) return -1;
    f->sitio = (long)IDOS->GetFilePosition(f->fh);
    return 0;
}

void rewind(FILE *f) { fseek(f, 0, SEEK_SET); }

int fputs(const char *s, FILE *f)
{
    size_t n = strlen(s);
    return !n || fwrite(s, 1, n, f) == n ? 0 : EOF;
}

int fputc(int c, FILE *f)
{
    char b = (char)c;
    return fwrite(&b, 1, 1, f) == 1 ? (unsigned char)b : EOF;
}

int putchar(int c) { return fputc(c, dash_stdout); }

int puts(const char *s) { return fputs(s, dash_stdout) || fputc('\n', dash_stdout) < 0 ? EOF : 0; }

int vfprintf(FILE *o, const char *f, va_list va)
{
    char b[1024], *p = b;
    va_list otra;
    int n;
    va_copy(otra, va);
    n = vsnprintf(b, sizeof b, f, va);
    if (n >= (int)sizeof b) {
        if (!(p = malloc(n + 1))) { va_end(otra); return -1; }
        vsnprintf(p, n + 1, f, otra);
    }
    va_end(otra);
    if (n > 0 && fwrite(p, 1, n, o) != (size_t)n) n = -1;
    if (p != b) free(p);
    return n;
}

int fprintf(FILE *o, const char *f, ...)
{
    va_list va;
    int n;
    va_start(va, f);
    n = vfprintf(o, f, va);
    va_end(va);
    return n;
}

int printf(const char *f, ...)
{
    va_list va;
    int n;
    va_start(va, f);
    n = vfprintf(dash_stdout, f, va);
    va_end(va);
    return n;
}

int snprintf(char *o, size_t cabe, const char *f, ...)
{
    va_list va;
    int n;
    va_start(va, f);
    n = vsnprintf(o, cabe, f, va);
    va_end(va);
    return n;
}

int sprintf(char *o, const char *f, ...)
{
    va_list va;
    int n;
    va_start(va, f);
    n = vsnprintf(o, 0x7FFFFFFF, f, va);
    va_end(va);
    return n;
}

/* (OS4 no ejecuta un fichero sin su permiso) */
int chmod(const char *n, int modo)
{
    return IDOS->SetProtection(n, modo & 0100 ? 0 : EXDF_NO_EXECUTE) ? 0 : -1;
}

/* --- entorno y hora ------------------------------------------------------------------------------------------------ */

char *getenv(const char *n)
{
    char b[1024], *r;
    if (IDOS->GetVar(n, b, sizeof b, 0) < 0) return NULL;
    r = malloc(strlen(b) + 1);                                        /* (se suelta con todo, al acabar) */
    return r ? strcpy(r, b) : NULL;
}

time_t time(time_t *t)
{
    struct DateStamp d;
    time_t v;
    IDOS->DateStamp(&d);
    v = 252460800L + d.ds_Days * 86400L + d.ds_Minute * 60L + d.ds_Tick / TICKS_PER_SECOND;     /* (de 1970 a 1978) */
    if (t) *t = v;
    return v;
}

clock_t clock(void)
{
    struct DateStamp d;
    IDOS->DateStamp(&d);
    return (clock_t)(d.ds_Minute * 60000UL + d.ds_Tick * (1000UL / TICKS_PER_SECOND));
}

struct tm *localtime(const time_t *t)
{
    static struct tm r;
    static const short hasta[] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365 };
    long d = *t / 86400, s = *t % 86400, a = 1970, m, b;
    r.tm_hour = s / 3600;
    r.tm_min = s / 60 % 60;
    r.tm_sec = s % 60;
    r.tm_wday = (d + 4) % 7;
    for (;; a++) {
        b = a % 4 == 0 && (a % 100 || a % 400 == 0);
        if (d < 365 + b) break;
        d -= 365 + b;
    }
    r.tm_year = a - 1900;
    r.tm_yday = d;
    for (m = 11; d < hasta[m] + (b && m > 1); m--) ;
    r.tm_mon = m;
    r.tm_mday = d - hasta[m] - (b && m > 1) + 1;
    return &r;
}

/* %Y %m %d %H %M %S */
size_t strftime(char *o, size_t cabe, const char *f, const struct tm *t)
{
    size_t n = 0;
    for (; *f && n < cabe; f++) {
        if (*f != '%') {
            o[n++] = *f;
            continue;
        }
        f++;
        n += snprintf(o + n, cabe - n, *f == 'Y' ? "%04d" : "%02d", *f == 'Y' ? t->tm_year + 1900 : *f == 'm' ? t->tm_mon + 1 :
                      *f == 'd' ? t->tm_mday : *f == 'H' ? t->tm_hour : *f == 'M' ? t->tm_min : t->tm_sec);
    }
    if (n >= cabe) return 0;
    o[n] = 0;
    return n;
}

/* --- el final ------------------------------------------------------------------------------------------------------ */

static void (*al_final[8])(void);
static int n_final;

int atexit(void (*f)(void))
{
    if (n_final == 8) return -1;
    al_final[n_final++] = f;
    return 0;
}

void dash_libc_fin(void)
{
    while (n_final) al_final[--n_final]();
    fflush(dash_stdout);
    fflush(dash_stderr);
    while (abiertos[0]) fclose(abiertos[0]);
}
