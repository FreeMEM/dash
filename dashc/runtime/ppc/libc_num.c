/* Los números de la biblioteca de C de la orden dash en AmigaOS 4: strtod y la familia de printf. Es C sin nada del
   Amiga: tests/unit/test_libc_os4.py la compila en el PC y la compara con la de allí. strtod da el double más cercano,
   también con más de 17 cifras; sin hexadecimales ni "inf" o "nan", que dashc no le pasa. printf, sin %e, %f ni %g. */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

int dash_ryu_s2d(const char *s, int len, double *out);                /* runtime/ryu/dash_ryu.c: hasta 17 cifras */

/* --- strtod ------------------------------------------------------------------------------------------------------- */

#define GN 200                                                        /* (palabras: 6400 bits, y hacen falta 5000) */
typedef struct { uint32_t v[GN]; int n; } Grande;

static void g_mul(Grande *g, uint32_t m, uint32_t mas)
{
    uint64_t c = mas;
    int i;
    for (i = 0; i < g->n; i++) {
        c += (uint64_t)g->v[i] * m;
        g->v[i] = (uint32_t)c;
        c >>= 32;
    }
    if (c && g->n < GN) g->v[g->n++] = (uint32_t)c;
}

static void g_pot10(Grande *g, int e)
{
    for (; e >= 9; e -= 9) g_mul(g, 1000000000, 0);
    while (e-- > 0) g_mul(g, 10, 0);
}

static void g_pot2(Grande *g, int e)
{
    for (; e >= 31; e -= 31) g_mul(g, 0x80000000U, 0);
    if (e > 0) g_mul(g, 1U << e, 0);
}

static int g_cmp(const Grande *a, const Grande *b)
{
    int i;
    if (a->n != b->n) return a->n < b->n ? -1 : 1;
    for (i = a->n - 1; i >= 0; i--)
        if (a->v[i] != b->v[i]) return a->v[i] < b->v[i] ? -1 : 1;
    return 0;
}

/* v * 10^e, con v de 17 cifras como mucho */
static double corto(uint64_t v, int e)
{
    char b[32], *p = b + sizeof b;
    double d = 0;
    int n = e < 0 ? -e : e;
    if (v == 100000000000000000ULL) {
        v /= 10;
        e++;
        n = e < 0 ? -e : e;
    }
    if (n > 999) {
        if (e < 0) return 0;
        n = 999;
    }
    do *--p = '0' + n % 10; while (n /= 10);
    if (e < 0) *--p = '-';
    *--p = 'e';
    do *--p = '0' + (int)(v % 10); while (v /= 10);
    dash_ryu_s2d(p, (int)(b + sizeof b - p), &d);
    return d;
}

double strtod(const char *s, char **fin)
{
    const char *p = s, *cif, *q;
    uint64_t v = 0, bits, m;
    int menos = 0, algo = 0, punto = 0, n = 0, total = 0, e = 0, resto = 0, e2, c;
    double d, alto;
    while (*p == ' ' || (*p >= 9 && *p <= 13)) p++;
    if (*p == '-' || *p == '+') menos = *p++ == '-';
    cif = p;
    for (;; p++) {                                                    /* las 17 primeras cifras, en v */
        if (*p == '.' && !punto) { punto = 1; continue; }
        if (*p < '0' || *p > '9') break;
        algo = 1;
        if (punto) e--;
        if (!total && *p == '0') continue;
        total++;
        if (n < 17) { v = v * 10 + (*p - '0'); n++; }
        else {
            e++;
            if (*p != '0') resto = 1;
        }
    }
    if (!algo) {
        if (fin) *fin = (char *)s;
        return 0;
    }
    q = p;
    if (*q == 'e' || *q == 'E') {
        int x = 0, xm = 0;
        q++;
        if (*q == '-' || *q == '+') xm = *q++ == '-';
        if (*q >= '0' && *q <= '9') {
            for (; *q >= '0' && *q <= '9'; q++) if (x < 100000) x = x * 10 + (*q - '0');
            e += xm ? -x : x;
            p = q;
        }
    }
    if (fin) *fin = (char *)p;
    d = v ? corto(v, e) : 0;
    if (resto && (alto = corto(v + 1, e)) != d) {
        /* entre dos double seguidos: a qué lado de la mitad cae, con todas las cifras (con más de 800 basta saber que
           hay algo más que ceros: la mitad de dos double tiene como mucho 767) */
        Grande a = { { 0 }, 0 }, b = { { 0 }, 0 };
        int usadas = 0, e10 = e;
        for (q = cif; usadas < total && usadas < 800; q++) {
            if (*q == '.' || (!usadas && *q == '0')) continue;
            g_mul(&a, 10, *q - '0');
            usadas++;
            if (usadas > 17) e10--;
        }
        for (c = 0; usadas < total; q++) {                            /* (lo que hay detrás de esas 800) */
            if (*q == '.') continue;
            if (*q != '0') c = 1;
            usadas++;
        }
        if (c) { g_mul(&a, 10, 1); e10--; }
        memcpy(&bits, &d, 8);
        e2 = (int)(bits >> 52);
        m = bits & 0xFFFFFFFFFFFFFULL;
        if (e2) m |= 0x10000000000000ULL;
        else e2 = 1;
        e2 -= 1076;                                                   /* (la mitad: (2m + 1) * 2^e2) */
        m = 2 * m + 1;
        b.v[0] = (uint32_t)m;
        b.v[1] = (uint32_t)(m >> 32);
        b.n = b.v[1] ? 2 : 1;
        if (e10 >= 0) g_pot10(&a, e10); else g_pot10(&b, -e10);
        if (e2 >= 0) g_pot2(&b, e2); else g_pot2(&a, -e2);
        c = g_cmp(&a, &b);
        if (c > 0 || (!c && (bits & 1))) d = alto;                    /* (justo en la mitad, el par) */
    }
    return menos ? -d : d;
}

/* --- printf ------------------------------------------------------------------------------------------------------- */

typedef struct { char *o; size_t cabe, n; } Salida;

static void pon(Salida *s, const char *t, size_t n)
{
    size_t hay = s->n < s->cabe ? s->cabe - s->n : 0;
    if (hay) memcpy(s->o + s->n, t, n < hay ? n : hay);
    s->n += n;
}

static void relleno(Salida *s, char c, int n)
{
    while (n-- > 0) pon(s, &c, 1);
}

/* %d %i %u %x %X %o %c %s %p %%, con - 0 + espacio y #, ancho y precisión (también *) y hh h l ll z j t */
int vsnprintf(char *o, size_t cabe, const char *f, va_list va)
{
    Salida s;
    s.o = o;
    s.cabe = cabe ? cabe - 1 : 0;
    s.n = 0;
    while (*f) {
        const char *t = f;
        int izq = 0, cero = 0, mas = 0, esp = 0, alt = 0, ancho = 0, prec = -1, largo = 0, n, ceros = 0;
        char b[24], pre[3], *p = b + sizeof b;
        int np = 0;
        while (*f && *f != '%') f++;
        if (f != t) pon(&s, t, f - t);
        if (!*f) break;
        for (f++;; f++) {
            if (*f == '-') izq = 1;
            else if (*f == '0') cero = 1;
            else if (*f == '+') mas = 1;
            else if (*f == ' ') esp = 1;
            else if (*f == '#') alt = 1;
            else break;
        }
        if (*f == '*') {
            ancho = va_arg(va, int);
            if (ancho < 0) { izq = 1; ancho = -ancho; }
            f++;
        } else while (*f >= '0' && *f <= '9') ancho = ancho * 10 + (*f++ - '0');
        if (*f == '.') {
            f++;
            prec = 0;
            if (*f == '*') { prec = va_arg(va, int); f++; }
            else while (*f >= '0' && *f <= '9') prec = prec * 10 + (*f++ - '0');
        }
        for (;; f++) {
            if (*f == 'l') largo++;
            else if (*f == 'h') largo--;
            else if (*f == 'z' || *f == 't') largo = sizeof(size_t) == 8 ? 2 : 0;
            else if (*f == 'j') largo = 2;
            else break;
        }
        if (!*f) break;
        if (*f == 's') {
            t = va_arg(va, const char *);
            if (!t) t = "(null)";
            for (n = 0; n != prec && t[n]; n++) ;
        } else if (*f == 'c') {
            *--p = (char)va_arg(va, int);
            t = p;
            n = 1;
        } else if (*f == 'd' || *f == 'i' || *f == 'u' || *f == 'x' || *f == 'X' || *f == 'o' || *f == 'p') {
            int con = *f == 'd' || *f == 'i', base = *f == 'o' ? 8 : con || *f == 'u' ? 10 : 16;
            unsigned long long v;
            if (*f == 'p') { v = (uintptr_t)va_arg(va, void *); alt = 1; }
            else if (con) {
                long long w = largo >= 2 ? va_arg(va, long long) : largo == 1 ? va_arg(va, long) : va_arg(va, int);
                if (largo == -1) w = (short)w;
                if (largo <= -2) w = (signed char)w;
                if (w < 0) pre[np++] = '-';
                else if (mas || esp) pre[np++] = mas ? '+' : ' ';
                v = w < 0 ? -(unsigned long long)w : (unsigned long long)w;
            } else {
                v = largo >= 2 ? va_arg(va, unsigned long long) : largo == 1 ? va_arg(va, unsigned long) : va_arg(va, unsigned);
                if (largo == -1) v = (unsigned short)v;
                if (largo <= -2) v = (unsigned char)v;
            }
            if (alt && base == 16 && (v || *f == 'p')) { pre[np++] = '0'; pre[np++] = *f == 'X' ? 'X' : 'x'; }
            if (v || prec) {
                do *--p = (*f == 'X' ? "0123456789ABCDEF" : "0123456789abcdef")[v % base]; while (v /= base);
            }
            if (alt && base == 8 && (p == b + sizeof b || *p != '0')) *--p = '0';
            t = p;
            n = (int)(b + sizeof b - p);
            if (prec > n) ceros = prec - n;
            if (prec < 0 && cero && !izq && ancho > n + np) ceros = ancho - n - np;
        } else {                                                      /* %% y lo que no se conoce: tal cual */
            t = f;
            n = 1;
        }
        f++;
        if (!izq) relleno(&s, ' ', ancho - n - np - ceros);
        pon(&s, pre, np);
        relleno(&s, '0', ceros);
        pon(&s, t, n);
        if (izq) relleno(&s, ' ', ancho - n - np - ceros);
    }
    if (cabe) o[s.n < s.cabe ? s.n : s.cabe] = 0;
    return (int)s.n;
}
