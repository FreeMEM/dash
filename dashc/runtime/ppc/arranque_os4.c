/* El arranque de un programa de Dash en AmigaOS 4 y lo poco que el runtime usa de la biblioteca de C, para que dashc
   enlace solo con código de Dash (y de libgcc): ni crtbegin.o ni libc.a del SDK, y el programa no pide newlib.library.
   Va solo en rt.o (tools/ppc_kit.py). Un programa con C propio (@link) lo enlaza gcc con newlib, y esto no entra.
   Con DASH_ORDEN es el arranque de la orden dash: la memoria, los ficheros y printf son los de libc_os4.c. */
#undef __USE_INLINE__                        /* (aquí, las llamadas con su interfaz: IExec->...) */
#include <exec/exec.h>
#include <dos/dosextens.h>
#include <workbench/startup.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <stdarg.h>
#include <setjmp.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

struct ExecBase *SysBase;
struct DosLibrary *DOSBase;
struct Library *UtilityBase;
struct ExecIFace *IExec;
struct DOSIFace *IDOS;
struct UtilityIFace *IUtility;               /* (estas dos, de _dash_init) */

int main(int argc, char **argv);

/* --- setjmp, longjmp ---------------------------------------------------------------------------------------------- */

__asm__(
    "    .text\n    .balign 4\n    .globl setjmp\n    .type setjmp, @function\nsetjmp:\n"
    "    stw 1, 0(3)\n    stw 2, 4(3)\n    mflr 0\n    stw 0, 8(3)\n    mfcr 0\n    stw 0, 12(3)\n    stmw 13, 16(3)\n"
    "    .irp n, 14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n    stfd \\n, (96 + (\\n - 14) * 8)(3)\n    .endr\n"
    "    li 3, 0\n    blr\n    .size setjmp, .-setjmp\n"
    "    .balign 4\n    .globl longjmp\n    .type longjmp, @function\nlongjmp:\n"
    "    .irp n, 14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n    lfd \\n, (96 + (\\n - 14) * 8)(3)\n    .endr\n"
    "    lmw 13, 16(3)\n    lwz 0, 12(3)\n    mtcrf 0x38, 0\n    lwz 0, 8(3)\n    mtlr 0\n    lwz 2, 4(3)\n    lwz 1, 0(3)\n"
    "    mr. 3, 4\n    bnelr\n    li 3, 1\n    blr\n    .size longjmp, .-longjmp\n");

/* --- memoria y textos --------------------------------------------------------------------------------------------- */

static APTR montones;

#ifdef DASH_ORDEN
#define malloc dash_pide
#define free dash_suelta
#endif

void *malloc(size_t n)
{
    return IExec->AllocVecPooled(montones, n ? n : 1);
}

void free(void *p)
{
    if (p) IExec->FreeVecPooled(montones, p);
}

typedef ULONG palabra __attribute__((may_alias, aligned(1)));      /* (un PowerPC lee palabras en cualquier dirección) */

void *memcpy(void *a, const void *b, size_t n)
{
    unsigned char *d = a;
    const unsigned char *s = b;
    if (n >= 512) {                                                /* (la del sistema, hecha para cada procesador) */
        IExec->CopyMem((APTR)b, a, n);
        return a;
    }
    for (; n >= 16; n -= 16, d += 16, s += 16) {
        ULONG x = ((const palabra *)s)[0], y = ((const palabra *)s)[1], z = ((const palabra *)s)[2], w = ((const palabra *)s)[3];
        ((palabra *)d)[0] = x;
        ((palabra *)d)[1] = y;
        ((palabra *)d)[2] = z;
        ((palabra *)d)[3] = w;
    }
    for (; n >= 4; n -= 4, d += 4, s += 4) *(palabra *)d = *(const palabra *)s;
    while (n--) *d++ = *s++;
    return a;
}

void *memmove(void *a, const void *b, size_t n)
{
    unsigned char *d = a;
    const unsigned char *s = b;
    if ((size_t)(d - s) >= n) {                                    /* hacia delante, sin pisar lo que falta por leer */
        if ((size_t)(s - d) >= n) return memcpy(a, b, n);
        for (; n >= 4; n -= 4, d += 4, s += 4) *(palabra *)d = *(const palabra *)s;
        while (n--) *d++ = *s++;
        return a;
    }
    d += n;
    s += n;
    for (; n >= 4; n -= 4) {
        d -= 4;
        s -= 4;
        *(palabra *)d = *(const palabra *)s;
    }
    while (n--) *--d = *--s;
    return a;
}

void *memset(void *a, int c, size_t n)
{
    unsigned char *d = a;
    ULONG v = (c & 255) * 0x01010101UL;
    for (; n && ((ULONG)d & 3); n--) *d++ = c;
    for (; n >= 32; n -= 32, d += 32) {
        palabra *p = (palabra *)d;
        p[0] = v; p[1] = v; p[2] = v; p[3] = v; p[4] = v; p[5] = v; p[6] = v; p[7] = v;
    }
    for (; n >= 4; n -= 4, d += 4) *(palabra *)d = v;
    while (n--) *d++ = c;
    return a;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *x = a, *y = b;
    for (; n >= 4 && *(const palabra *)x == *(const palabra *)y; n -= 4, x += 4, y += 4) ;
    for (; n; n--, x++, y++)
        if (*x != *y) return *x - *y;
    return 0;
}

size_t strlen(const char *s)
{
    const char *p = s;
    for (; (ULONG)p & 3; p++)
        if (!*p) return p - s;
    for (;; p += 4) {                                              /* (una palabra con algún byte a 0) */
        ULONG v = *(const palabra *)p;
        if ((v - 0x01010101UL) & ~v & 0x80808080UL) break;
    }
    while (*p) p++;
    return p - s;
}

int strncmp(const char *a, const char *b, size_t n)
{
    for (; n; n--, a++, b++) {
        if (*a != *b) return *(const unsigned char *)a - *(const unsigned char *)b;
        if (!*a) break;
    }
    return 0;
}

int strcmp(const char *a, const char *b)
{
    return strncmp(a, b, (size_t)-1);
}

char *strcpy(char *a, const char *b)
{
    return memcpy(a, b, strlen(b) + 1);
}

char *strncpy(char *a, const char *b, size_t n)
{
    size_t i = 0;
    for (; i < n && b[i]; i++) a[i] = b[i];
    for (; i < n; i++) a[i] = 0;
    return a;
}

char *strcat(char *a, const char *b)
{
    strcpy(a + strlen(a), b);
    return a;
}

char *strchr(const char *s, int c)
{
    for (; *s != (char)c; s++)
        if (!*s) return NULL;
    return (char *)s;
}

char *strrchr(const char *s, int c)
{
    const char *r = NULL;
    do {
        if (*s == (char)c) r = s;
    } while (*s++);
    return (char *)r;
}

char *strstr(const char *s, const char *q)
{
    size_t n = strlen(q);
    if (!n) return (char *)s;
    for (; (s = strchr(s, *q)) != NULL; s++)
        if (!strncmp(s, q, n)) return (char *)s;
    return NULL;
}

/* --- números ------------------------------------------------------------------------------------------------------ */

static int cifra(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return 99;
}

long long strtoll(const char *s, char **fin, int base)
{
    const char *p = s;
    unsigned long long v = 0, tope = 0x7FFFFFFFFFFFFFFFULL;
    int menos = 0, algo = 0, c;
    while (*p == ' ' || (*p >= 9 && *p <= 13)) p++;
    if (*p == '-' || *p == '+') menos = *p++ == '-';
    if ((base == 0 || base == 16) && *p == '0' && (p[1] | 32) == 'x' && cifra(p[2]) < 16) {
        p += 2;
        base = 16;
    }
    if (!base) base = *p == '0' ? 8 : 10;
    if (menos) tope++;
    for (; (c = cifra(*p)) < base; p++, algo = 1) {
        if (v > (tope - c) / base) v = tope;                       /* (se queda en el mayor) */
        else v = v * base + c;
    }
    if (fin) *fin = (char *)(algo ? p : s);
    return menos ? -(long long)v : (long long)v;
}

long strtol(const char *s, char **fin, int base)
{
    long long v = strtoll(s, fin, base);
    return v > 0x7FFFFFFF ? 0x7FFFFFFF : v < -0x7FFFFFFFLL - 1 ? -0x7FFFFFFF - 1 : (long)v;
}

#ifndef DASH_ORDEN
/* sprintf, con lo que usa el runtime: %s %c %d %u %x %X, con l, ancho, 0, - y precisión en los textos */
int sprintf(char *o, const char *f, ...)
{
    char *o0 = o, b[16];
    va_list va;
    va_start(va, f);
    for (; *f; f++) {
        int cero = 0, izq = 0, ancho = 0, prec = -1, n = 0, i;
        const char *t = b;
        if (*f != '%') {
            *o++ = *f;
            continue;
        }
        for (f++; *f == '0' || *f == '-'; f++) *(*f == '0' ? &cero : &izq) = 1;
        for (; *f >= '0' && *f <= '9'; f++) ancho = ancho * 10 + *f - '0';
        if (*f == '.')
            for (f++, prec = 0; *f >= '0' && *f <= '9'; f++) prec = prec * 10 + *f - '0';
        while (*f == 'l') f++;                                     /* (long e int, los dos de 32 bits) */
        if (*f == 's') {
            t = va_arg(va, const char *);
            while (n != prec && t[n]) n++;
        } else if (*f == 'c') {
            b[n++] = va_arg(va, int);
        } else if (*f == '%') {
            b[n++] = '%';
        } else {
            ULONG v = va_arg(va, ULONG), base = *f == 'x' || *f == 'X' ? 16 : 10;
            char *p = b + sizeof b;
            int menos = *f == 'd' && (LONG)v < 0;
            if (menos) v = -v;
            do *--p = (*f == 'X' ? "0123456789ABCDEF" : "0123456789abcdef")[v % base]; while (v /= base);
            if (menos && cero) {
                *o++ = '-';
                ancho--;
            } else if (menos) *--p = '-';
            t = p;
            n = b + sizeof b - p;
        }
        for (i = n; !izq && i < ancho; i++) *o++ = cero ? '0' : ' ';
        for (i = 0; i < n; i++) *o++ = t[i];
        for (; izq && i < ancho; i++) *o++ = ' ';
    }
    va_end(va);
    *o = 0;
    return o - o0;
}

/* sscanf, con lo que usa nanosvg en los colores: %u y %Nx */
int sscanf(const char *s, const char *f, ...)
{
    int n = 0;
    va_list va;
    va_start(va, f);
    for (; *f; f++) {
        if (*f == ' ') {
            while (*s == ' ' || (*s >= 9 && *s <= 13)) s++;
        } else if (*f != '%') {
            if (*s++ != *f) break;
        } else {
            int max = 0, base, k;
            ULONG v = 0;
            for (f++; *f >= '0' && *f <= '9'; f++) max = max * 10 + *f - '0';
            base = *f == 'x' ? 16 : 10;
            while (*s == ' ' || (*s >= 9 && *s <= 13)) s++;
            for (k = 0; (!max || k < max) && cifra(*s) < base; k++) v = v * base + cifra(*s++);
            if (!k) break;
            *va_arg(va, ULONG *) = v;
            n++;
        }
    }
    va_end(va);
    return n;
}

#endif

/* qsort por montículo: sin pila ni memoria aparte, y nunca se hace lento */
static void cambia(char *a, char *b, size_t t)
{
    for (; t >= 4; t -= 4, a += 4, b += 4) {
        ULONG x = *(palabra *)a;
        *(palabra *)a = *(palabra *)b;
        *(palabra *)b = x;
    }
    for (; t; t--, a++, b++) {
        char x = *a;
        *a = *b;
        *b = x;
    }
}

void qsort(void *base, size_t n, size_t t, int (*cmp)(const void *, const void *))
{
    char *v = base;
    size_t ini = n / 2, fin = n;
    if (n < 2) return;
    for (;;) {
        size_t r, h;
        if (ini) ini--;
        else {
            if (!--fin) return;
            cambia(v, v + fin * t, t);
        }
        for (r = ini; (h = 2 * r + 1) < fin; r = h) {
            if (h + 1 < fin && cmp(v + h * t, v + (h + 1) * t) < 0) h++;
            if (cmp(v + r * t, v + h * t) >= 0) break;
            cambia(v + r * t, v + h * t, t);
        }
    }
}

#ifndef DASH_ORDEN
/* nanosvg también sabe leer de un fichero: el runtime le da siempre la memoria, y esto nadie lo llama */
FILE *fopen(const char *n, const char *m) { return NULL; }
int fclose(FILE *f) { return 0; }
int fseek(FILE *f, long p, int d) { return -1; }
long ftell(FILE *f) { return -1; }
size_t fread(void *p, size_t t, size_t n, FILE *f) { return 0; }
#endif

/* --- el arranque -------------------------------------------------------------------------------------------------- */

static jmp_buf salida;                        /* (64 doubles: se usan 30) */
static int codigo;

void exit(int c)
{
    codigo = c;
    longjmp(salida, 1);
}

/* La línea del Shell en trozos: separados por espacios; entre comillas, enteros, con *" *N *E y ** */
static int trocea(char *l, char **v)
{
    int n = 0;
    for (;;) {
        char *o;
        while (*l == ' ' || *l == '\t' || *l == '\n' || *l == '\r') l++;
        if (!*l) return n;
        if (*l != '"') {
            if (v) v[n] = l;
            while (*l && *l != ' ' && *l != '\t' && *l != '\n' && *l != '\r') l++;
            if (*l && v) *l++ = 0;
        } else {
            o = ++l;
            if (v) v[n] = o;
            for (; *l && *l != '"'; l++) {
                char c = *l;
                if (c == '*' && l[1]) {
                    c = *++l;
                    if ((c | 32) == 'n') c = '\n';
                    else if ((c | 32) == 'e') c = 27;
                }
                if (v) *o = c;
                o++;
            }
            if (*l) l++;
            if (v) *o = 0;
        }
        n++;
    }
}

int _start(char *args, int largo, struct ExecBase *sys)
{
    struct Process *yo;
    struct WBStartup *wb = NULL;
    static char nombre[256];
    int rc = 20;
    SysBase = sys;
    IExec = (struct ExecIFace *)sys->MainInterface;
    IExec->Obtain();
    yo = (struct Process *)IExec->FindTask(NULL);
    if (!yo->pr_CLI) {                                             /* del Workbench */
        IExec->WaitPort(&yo->pr_MsgPort);
        wb = (struct WBStartup *)IExec->GetMsg(&yo->pr_MsgPort);
    }
    DOSBase = (struct DosLibrary *)IExec->OpenLibrary("dos.library", 50);
    if (DOSBase) IDOS = (struct DOSIFace *)IExec->GetInterface((struct Library *)DOSBase, "main", 1, NULL);
    /* (compartido por las tareas del programa: con su semáforo) */
    montones = IExec->AllocSysObjectTags(ASOT_MEMPOOL, ASOPOOL_MFlags, MEMF_PRIVATE, ASOPOOL_Puddle, 65536, ASOPOOL_Threshold, 32768,
                                         ASOPOOL_Protected, TRUE, TAG_DONE);
    if (IDOS && montones) {
        char **v = NULL, *l = NULL;
        int n = 0;
        if (!wb) {
            l = malloc(largo + 1);
            if (l) {
                memcpy(l, args, largo);
                l[largo] = 0;
                n = trocea(l, NULL);
                v = malloc((n + 2) * sizeof *v);
            }
            if (v) {
                if (!IDOS->GetCliProgramName(nombre, sizeof nombre)) nombre[0] = 0;
                v[0] = nombre;
                trocea(l, v + 1);
                v[++n] = NULL;
            }
        }
#ifdef DASH_ORDEN
        dash_libc_ini();
#endif
        if (wb || v) rc = setjmp(salida) ? codigo : main(n, wb ? (char **)wb : v);
#ifdef DASH_ORDEN
        dash_libc_fin();
#endif
    }
    if (montones) IExec->FreeSysObject(ASOT_MEMPOOL, montones);
    if (IDOS) IExec->DropInterface((struct Interface *)IDOS);
    if (DOSBase) IExec->CloseLibrary((struct Library *)DOSBase);
    if (wb) {
        IExec->Forbid();                                           /* (hasta el final: el Workbench quita el programa) */
        IExec->ReplyMsg((struct Message *)wb);
    }
    return rc;
}
