/* Criptografía de curvas elípticas rápida para el TLS de Dash en un 68020/68030 (AmiSSL la hace con su
   aritmética genérica): X25519 (intercambio, en tiempo constante) y la verificación de firmas ECDSA de P-256 y
   P-384 (lo público, en tiempo variable). Palabras de 32 bits con el producto de 64 de mulu.l.

   Se compila aparte con -m68020 (compiler/clibs.py) y solo se llama en un 68020 o 68030. */
#include <string.h>
#include <stdint.h>

typedef uint32_t u32;
typedef int32_t s32;
typedef uint64_t u64;
typedef int64_t s64;

/* Lo básico, en ensamblador en un 68020 (lo de C, para probar en el PC):
   MAC: (c2:c1:c0) += x * y
   ACC_ADD / ACC_SUB: (hi:lo) += x o -= x, para las reducciones de P-256 y P-384 (tlsec_gen.h)
   mp_add / mp_sub: r = a ± b de n palabras; devuelven el acarreo
   mp_add1 / mp_sub1: r ± v (una palabra); devuelven el acarreo
   mp_mulw: r = a * m de n palabras; devuelve la palabra de más
   mp_dbl_diag: r (2n) = 2·r + los cuadrados a[i]² (el final de un cuadrado) */
#if defined(__mc68020__) || defined(__mc68030__) || defined(__mc68040__) || defined(__mc68060__)
#define MAC(x, y, c0, c1, c2) do { u32 lo_, hi_; \
        __asm__ ("mulul %5,%1:%0\n\taddl %0,%2\n\taddxl %1,%3\n\tmoveq #0,%0\n\taddxl %0,%4" \
                 : "=&d"(lo_), "=&d"(hi_), "+d"(c0), "+d"(c1), "+d"(c2) : "d"(y), "0"(x) : "cc"); } while (0)
/* (el cero, un registro propio: si fuera una entrada, gcc podría darle el de otro operando que también valga 0) */
#define ACC_ADD(x) do { u32 z_; __asm__ ("moveq #0,%2\n\taddl %3,%0\n\taddxl %2,%1" : "+d"(lo), "+d"(hi), "=&d"(z_) : "g"(x) : "cc"); } while (0)
#define ACC_SUB(x) do { u32 z_; __asm__ ("moveq #0,%2\n\tsubl %3,%0\n\tsubxl %2,%1" : "+d"(lo), "+d"(hi), "=&d"(z_) : "g"(x) : "cc"); } while (0)

static u32 mp_add(u32 *r, const u32 *a, const u32 *b, int n) {
    u32 t0, t1;
    n--;
    __asm__ volatile ("movel %0@+,%3\n\tmovel %1@+,%4\n\taddl %4,%3\n\tmovel %3,%2@+\n\tbras 2f\n"
                      "1:\tmovel %0@+,%3\n\tmovel %1@+,%4\n\taddxl %4,%3\n\tmovel %3,%2@+\n"
                      "2:\tdbf %5,1b\n\tmoveq #0,%3\n\taddxl %3,%3"
                      : "+a"(a), "+a"(b), "+a"(r), "=&d"(t0), "=&d"(t1), "+d"(n) : : "cc", "memory");
    return t0;
}

static u32 mp_sub(u32 *r, const u32 *a, const u32 *b, int n) {
    u32 t0, t1;
    n--;
    __asm__ volatile ("movel %0@+,%3\n\tmovel %1@+,%4\n\tsubl %4,%3\n\tmovel %3,%2@+\n\tbras 2f\n"
                      "1:\tmovel %0@+,%3\n\tmovel %1@+,%4\n\tsubxl %4,%3\n\tmovel %3,%2@+\n"
                      "2:\tdbf %5,1b\n\tmoveq #0,%3\n\taddxl %3,%3"
                      : "+a"(a), "+a"(b), "+a"(r), "=&d"(t0), "=&d"(t1), "+d"(n) : : "cc", "memory");
    return t0;
}

static u32 mp_add1(u32 *r, int n, u32 v) {
    u32 t0, z;
    n--;
    __asm__ volatile ("moveq #0,%3\n\tmovel %0@,%1\n\taddl %4,%1\n\tmovel %1,%0@+\n\tbras 2f\n"
                      "1:\tmovel %0@,%1\n\taddxl %3,%1\n\tmovel %1,%0@+\n"
                      "2:\tdbf %2,1b\n\tmoveq #0,%1\n\taddxl %1,%1"
                      : "+a"(r), "=&d"(t0), "+d"(n), "=&d"(z) : "d"(v) : "cc", "memory");
    return t0;
}

static u32 mp_sub1(u32 *r, int n, u32 v) {
    u32 t0, z;
    n--;
    __asm__ volatile ("moveq #0,%3\n\tmovel %0@,%1\n\tsubl %4,%1\n\tmovel %1,%0@+\n\tbras 2f\n"
                      "1:\tmovel %0@,%1\n\tsubxl %3,%1\n\tmovel %1,%0@+\n"
                      "2:\tdbf %2,1b\n\tmoveq #0,%1\n\taddxl %1,%1"
                      : "+a"(r), "=&d"(t0), "+d"(n), "=&d"(z) : "d"(v) : "cc", "memory");
    return t0;
}

static u32 mp_mulw(u32 *r, const u32 *a, int n, u32 m) {
    u32 lo, hi, c, z;
    n--;
    __asm__ volatile ("moveq #0,%5\n\tmoveq #0,%6\n"
                      "1:\tmovel %0@+,%3\n\tmulul %7,%4:%3\n\taddl %5,%3\n\taddxl %6,%4\n\tmovel %3,%1@+\n"
                      "\tmovel %4,%5\n\tdbf %2,1b"
                      : "+a"(a), "+a"(r), "+d"(n), "=&d"(lo), "=&d"(hi), "=&d"(c), "=&d"(z) : "d"(m) : "cc", "memory");
    return c;
}

static void mp_dbl_diag(u32 *r, const u32 *a, int n) {
    u32 t, lo, hi, *q = r;
    int k = 2 * n - 1, m = n - 1;
    __asm__ volatile ("subl %1,%1\n1:\tmovel %0@,%1\n\taddxl %1,%1\n\tmovel %1,%0@+\n\tdbf %2,1b"
                      : "+a"(q), "=&d"(t), "+d"(k) : : "cc", "memory");
    __asm__ volatile ("subl %2,%2\n1:\tmovel %1@+,%3\n\tmulul %3,%4:%3\n\tmovel %0@,%2\n\taddxl %3,%2\n\tmovel %2,%0@+\n"
                      "\tmovel %0@,%2\n\taddxl %4,%2\n\tmovel %2,%0@+\n\tdbf %5,1b"
                      : "+a"(r), "+a"(a), "=&d"(t), "=&d"(lo), "=&d"(hi), "+d"(m) : : "cc", "memory");
}
#else
#define MAC(x, y, c0, c1, c2) do { u64 t_ = (u64)(x) * (y); u64 s_ = (u64)(c0) + (u32)t_; c0 = (u32)s_; \
        s_ = (u64)(c1) + (u32)(t_ >> 32) + (u32)(s_ >> 32); c1 = (u32)s_; c2 += (u32)(s_ >> 32); } while (0)
#define ACC_ADD(x) do { u32 x_ = (x); lo += x_; hi += (lo < x_); } while (0)
#define ACC_SUB(x) do { u32 x_ = (x); hi -= (lo < x_); lo -= x_; } while (0)

static u32 mp_add(u32 *r, const u32 *a, const u32 *b, int n) {
    u64 c = 0;
    int i;
    for (i = 0; i < n; i++) { c += (u64)a[i] + b[i]; r[i] = (u32)c; c >>= 32; }
    return (u32)c;
}

static u32 mp_sub(u32 *r, const u32 *a, const u32 *b, int n) {
    s64 c = 0;
    int i;
    for (i = 0; i < n; i++) { c += (s64)a[i] - b[i]; r[i] = (u32)c; c >>= 32; }
    return (u32)(c & 1);
}

static u32 mp_add1(u32 *r, int n, u32 v) {
    u64 c = v;
    int i;
    for (i = 0; i < n; i++) { c += r[i]; r[i] = (u32)c; c >>= 32; }
    return (u32)c;
}

static u32 mp_sub1(u32 *r, int n, u32 v) {
    s64 c = -(s64)v;
    int i;
    for (i = 0; i < n; i++) { c += r[i]; r[i] = (u32)c; c >>= 32; }
    return (u32)(c & 1);
}

static u32 mp_mulw(u32 *r, const u32 *a, int n, u32 m) {
    u64 c = 0;
    int i;
    for (i = 0; i < n; i++) { c += (u64)a[i] * m; r[i] = (u32)c; c >>= 32; }
    return (u32)c;
}

static void mp_dbl_diag(u32 *r, const u32 *a, int n) {
    u64 c = 0, d;
    int i;
    for (i = 0; i < 2 * n; i++) { c += (u64)r[i] * 2; r[i] = (u32)c; c >>= 32; }
    c = 0;
    for (i = 0; i < n; i++) {
        d = (u64)a[i] * a[i];
        c += (u64)r[2 * i] + (u32)d; r[2 * i] = (u32)c; c >>= 32;
        c += (u64)r[2 * i + 1] + (u32)(d >> 32); r[2 * i + 1] = (u32)c; c >>= 32;
    }
}
#endif

/* ---------- números de N palabras (la de menos peso primero) ---------- */

static int mp_cmp(const u32 *a, const u32 *b, int n) {
    while (n--) {
        if (a[n] != b[n]) return a[n] > b[n] ? 1 : -1;
    }
    return 0;
}

static int mp_zero(const u32 *a, int n) {
    u32 z = 0;
    while (n--) z |= a[n];
    return z == 0;
}

static void mp_from_be(u32 *r, int n, const unsigned char *b, int len) {
    int i;
    memset(r, 0, n * 4);
    for (i = 0; i < len && i < n * 4; i++) r[i >> 2] |= (u32)b[len - 1 - i] << (8 * (i & 3));
}

/* r[2n] = a * b, por columnas */
static void mp_mul(u32 *r, const u32 *a, const u32 *b, int n) {
    u32 c0 = 0, c1 = 0, c2 = 0;
    int k, i, lo, hi;
    for (k = 0; k < 2 * n - 1; k++) {
        lo = k < n ? 0 : k - n + 1;
        hi = k < n ? k : n - 1;
        for (i = lo; i <= hi; i++) MAC(a[i], b[k - i], c0, c1, c2);
        r[k] = c0; c0 = c1; c1 = c2; c2 = 0;
    }
    r[2 * n - 1] = c0;
}

/* r[2n] = a²: los productos cruzados (i < j) por columnas, doblados, más la diagonal */
static void mp_sqr(u32 *r, const u32 *a, int n) {
    u32 c0 = 0, c1 = 0, c2 = 0;
    int k, i, j;
    r[0] = 0;
    for (k = 1; k < 2 * n - 2; k++) {
        i = k < n ? 0 : k - n + 1;
        j = k - i;
        for (; i < j; i++, j--) MAC(a[i], a[j], c0, c1, c2);
        r[k] = c0; c0 = c1; c1 = c2; c2 = 0;
    }
    r[2 * n - 2] = c0;
    r[2 * n - 1] = c1;
    mp_dbl_diag(r, a, n);
}

/* ---------- X25519 (RFC 7748), módulo 2^255 - 19, valores en [0, 2^256) ---------- */

typedef u32 fe[8];

/* r = t (16 palabras) mod p, sin acabar de reducir: 2^256 = 38 */
static void fe_red(u32 *r, const u32 *t) {
    u32 c = mp_mulw(r, t + 8, 8, 38);
    c = mp_add(r, r, t, 8) + c;
    r[0] += mp_add1(r, 8, c * 38) * 38;
}

static void fe_mul(u32 *r, const u32 *a, const u32 *b) {
    u32 t[16];
    mp_mul(t, a, b, 8);
    fe_red(r, t);
}

static void fe_sqr(u32 *r, const u32 *a) {
    u32 t[16];
    mp_sqr(t, a, 8);
    fe_red(r, t);
}

static void fe_add(u32 *r, const u32 *a, const u32 *b) {
    u32 c = mp_add(r, a, b, 8);
    r[0] += mp_add1(r, 8, c * 38) * 38;
}

static void fe_sub(u32 *r, const u32 *a, const u32 *b) {
    u32 c = mp_sub(r, a, b, 8);
    r[0] -= mp_sub1(r, 8, c * 38) * 38;
}

static void fe_mul_small(u32 *r, const u32 *a, u32 m) {
    u32 c = mp_mulw(r, a, 8, m);
    r[0] += mp_add1(r, 8, c * 38) * 38;
}

static void fe_cswap(u32 *a, u32 *b, u32 swap) {
    u32 m = -swap, t;
    int i;
    for (i = 0; i < 8; i++) {
        t = m & (a[i] ^ b[i]);
        a[i] ^= t;
        b[i] ^= t;
    }
}

static void fe_sqr_n(u32 *r, const u32 *a, int n) {
    fe_sqr(r, a);
    while (--n > 0) fe_sqr(r, r);
}

/* a^(p-2) */
static void fe_inv(u32 *r, const u32 *z) {
    fe z2, z9, z11, z5, z10, z20, z50, z100, t;
    fe_sqr(z2, z);
    fe_sqr_n(t, z2, 2);
    fe_mul(z9, t, z);
    fe_mul(z11, z9, z2);
    fe_sqr(t, z11);
    fe_mul(z5, t, z9);
    fe_sqr_n(t, z5, 5);
    fe_mul(z10, t, z5);
    fe_sqr_n(t, z10, 10);
    fe_mul(z20, t, z10);
    fe_sqr_n(t, z20, 20);
    fe_mul(t, t, z20);
    fe_sqr_n(t, t, 10);
    fe_mul(z50, t, z10);
    fe_sqr_n(t, z50, 50);
    fe_mul(z100, t, z50);
    fe_sqr_n(t, z100, 100);
    fe_mul(t, t, z100);
    fe_sqr_n(t, t, 50);
    fe_mul(t, t, z50);
    fe_sqr_n(t, t, 5);
    fe_mul(r, t, z11);
}

/* del todo reducido: dos restas de p sin saltos */
static void fe_final(u32 *r) {
    static const u32 p[8] = { 0xffffffed, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
                              0x7fffffff };
    u32 t[8], m;
    int k, i;
    for (k = 0; k < 2; k++) {
        m = mp_sub(t, r, p, 8) - 1;   /* sin préstamo: todo unos */
        for (i = 0; i < 8; i++) r[i] = (r[i] & ~m) | (t[i] & m);
    }
}

int dash_tlsec_x25519(unsigned char *out, const unsigned char *scalar, const unsigned char *point) {
    fe x1, x2, z2, x3, z3, a, aa, b, bb, e, c, d, da, cb;
    unsigned char k[32];
    u32 swap = 0, kt, z = 0;
    int i, t;
    memcpy(k, scalar, 32);
    k[0] &= 248; k[31] &= 127; k[31] |= 64;
    for (i = 0; i < 8; i++)
        x1[i] = (u32)point[4 * i] | (u32)point[4 * i + 1] << 8 | (u32)point[4 * i + 2] << 16 | (u32)point[4 * i + 3] << 24;
    x1[7] &= 0x7fffffff;
    memset(x2, 0, 32); x2[0] = 1;
    memset(z2, 0, 32);
    memcpy(x3, x1, 32);
    memset(z3, 0, 32); z3[0] = 1;
    for (t = 254; t >= 0; t--) {
        kt = (k[t >> 3] >> (t & 7)) & 1;
        swap ^= kt;
        fe_cswap(x2, x3, swap);
        fe_cswap(z2, z3, swap);
        swap = kt;
        fe_add(a, x2, z2);
        fe_sqr(aa, a);
        fe_sub(b, x2, z2);
        fe_sqr(bb, b);
        fe_sub(e, aa, bb);
        fe_add(c, x3, z3);
        fe_sub(d, x3, z3);
        fe_mul(da, d, a);
        fe_mul(cb, c, b);
        fe_add(x3, da, cb);
        fe_sqr(x3, x3);
        fe_sub(z3, da, cb);
        fe_sqr(z3, z3);
        fe_mul(z3, z3, x1);
        fe_mul(x2, aa, bb);
        fe_mul_small(z2, e, 121665);
        fe_add(z2, z2, aa);
        fe_mul(z2, z2, e);
    }
    fe_cswap(x2, x3, swap);
    fe_cswap(z2, z3, swap);
    fe_inv(z2, z2);
    fe_mul(x2, x2, z2);
    fe_final(x2);
    for (i = 0; i < 8; i++) {
        out[4 * i] = (unsigned char)x2[i];
        out[4 * i + 1] = (unsigned char)(x2[i] >> 8);
        out[4 * i + 2] = (unsigned char)(x2[i] >> 16);
        out[4 * i + 3] = (unsigned char)(x2[i] >> 24);
        z |= x2[i];
    }
    memset(k, 0, 32);
    return z != 0;
}

/* ---------- P-256 y P-384: verificar ECDSA ---------- */

/* el acarreo c que queda de una reducción (r + c·2^(32n)): cf tiene c·(2^(32n) mod p) para c = 1, 2... */
static void ec_tail(u32 *r, s32 c, const u32 *p, const u32 *cf, int n) {
    if (c > 0) {
        if (mp_add(r, r, cf + (c - 1) * n, n)) mp_sub(r, r, p, n);
    } else if (c < 0) {
        if (mp_sub(r, r, cf + (-c - 1) * n, n)) mp_add(r, r, p, n);
    }
    if (mp_cmp(r, p, n) >= 0) mp_sub(r, r, p, n);
}

#include "tlsec_gen.h"

#define MAXN 12
typedef struct {
    int n;                                  /* palabras */
    const u32 *p, *order, *b, *gtab;
    void (*red)(u32 *r, const u32 *c);
} curve;
static const curve c256 = { 8, p256_p, p256_n, p256_b, p256_gtab, p256_red };
static const curve c384 = { 12, p384_p, p384_n, p384_b, p384_gtab, p384_red };

static void m_mul(const curve *c, u32 *r, const u32 *a, const u32 *b) {
    u32 t[2 * MAXN];
    mp_mul(t, a, b, c->n);
    c->red(r, t);
}

static void m_sqr(const curve *c, u32 *r, const u32 *a) {
    u32 t[2 * MAXN];
    mp_sqr(t, a, c->n);
    c->red(r, t);
}

/* suma y resta módulo m, con a y b < m */
static void m_add(const u32 *m, int n, u32 *r, const u32 *a, const u32 *b) {
    if (mp_add(r, a, b, n) || mp_cmp(r, m, n) >= 0) mp_sub(r, r, m, n);
}

static void m_sub(const u32 *m, int n, u32 *r, const u32 *a, const u32 *b) {
    if (mp_sub(r, a, b, n)) mp_add(r, r, m, n);
}

/* r = a⁻¹ mod m (m impar, a en [1, m)): Euclides binario. Con a = 0, 0 */
static void m_inv(const u32 *m, int n, u32 *r, const u32 *a) {
    u32 u[MAXN], v[MAXN], x1[MAXN], x2[MAXN], one[MAXN];
    int i;
    if (mp_zero(a, n)) { memset(r, 0, n * 4); return; }   /* (no lo tiene: que no se quede dando vueltas) */
    memcpy(u, a, n * 4);
    memcpy(v, m, n * 4);
    memset(x1, 0, n * 4); x1[0] = 1;
    memset(x2, 0, n * 4);
    memset(one, 0, n * 4); one[0] = 1;
    while (mp_cmp(u, one, n) && mp_cmp(v, one, n)) {
        while (!(u[0] & 1)) {
            u32 cy = 0;
            for (i = n - 1; i >= 0; i--) { u32 w = u[i]; u[i] = (w >> 1) | cy; cy = w << 31; }
            cy = (x1[0] & 1) ? mp_add(x1, x1, m, n) : 0;
            for (i = n - 1; i >= 0; i--) { u32 w = x1[i]; x1[i] = (w >> 1) | (cy << 31); cy = w & 1; }
        }
        while (!(v[0] & 1)) {
            u32 cy = 0;
            for (i = n - 1; i >= 0; i--) { u32 w = v[i]; v[i] = (w >> 1) | cy; cy = w << 31; }
            cy = (x2[0] & 1) ? mp_add(x2, x2, m, n) : 0;
            for (i = n - 1; i >= 0; i--) { u32 w = x2[i]; x2[i] = (w >> 1) | (cy << 31); cy = w & 1; }
        }
        if (mp_cmp(u, v, n) >= 0) {
            mp_sub(u, u, v, n);
            m_sub(m, n, x1, x1, x2);
        } else {
            mp_sub(v, v, u, n);
            m_sub(m, n, x2, x2, x1);
        }
    }
    memcpy(r, mp_cmp(u, one, n) ? x2 : x1, n * 4);
}

/* r = a * b mod m (a, b < m), sumando y doblando: solo hace falta dos veces por firma */
static void m_mulmod(const u32 *m, int n, u32 *r, const u32 *a, const u32 *b) {
    u32 t[MAXN];
    int i;
    memset(t, 0, n * 4);
    for (i = n * 32 - 1; i >= 0; i--) {
        m_add(m, n, t, t, t);
        if ((b[i >> 5] >> (i & 31)) & 1) m_add(m, n, t, t, a);
    }
    memcpy(r, t, n * 4);
}

typedef struct { u32 x[MAXN], y[MAXN], z[MAXN]; int inf; } jpt;

/* a = -3: dbl-2001-b */
static void pt_dbl(const curve *c, jpt *r, const jpt *p) {
    int n = c->n;
    const u32 *m = c->p;
    u32 delta[MAXN], gamma[MAXN], beta[MAXN], alpha[MAXN], t1[MAXN], t2[MAXN];
    if (p->inf) { r->inf = 1; return; }
    m_sqr(c, delta, p->z);
    m_sqr(c, gamma, p->y);
    m_mul(c, beta, p->x, gamma);
    m_sub(m, n, t1, p->x, delta);
    m_add(m, n, t2, p->x, delta);
    m_mul(c, alpha, t1, t2);
    m_add(m, n, t1, alpha, alpha);
    m_add(m, n, alpha, t1, alpha);
    m_add(m, n, t1, p->y, p->z);
    m_sqr(c, t1, t1);
    m_sub(m, n, t1, t1, gamma);
    m_sub(m, n, r->z, t1, delta);
    m_add(m, n, beta, beta, beta);
    m_add(m, n, beta, beta, beta);           /* 4 beta */
    m_sqr(c, t1, alpha);
    m_add(m, n, t2, beta, beta);             /* 8 beta */
    m_sub(m, n, r->x, t1, t2);
    m_sub(m, n, t1, beta, r->x);
    m_mul(c, t1, alpha, t1);
    m_sqr(c, gamma, gamma);
    m_add(m, n, gamma, gamma, gamma);
    m_add(m, n, gamma, gamma, gamma);
    m_add(m, n, gamma, gamma, gamma);        /* 8 gamma² */
    m_sub(m, n, r->y, t1, gamma);
    r->inf = 0;
}

/* r = p + q; q afín si qz es NULL (suma mixta) */
static void pt_add(const curve *c, jpt *r, const jpt *p, const u32 *qx, const u32 *qy, const u32 *qz) {
    int n = c->n;
    const u32 *m = c->p;
    u32 z1z1[MAXN], z2z2[MAXN], u1[MAXN], u2[MAXN], s1[MAXN], s2[MAXN], h[MAXN], rr[MAXN], hh[MAXN], hhh[MAXN],
        v[MAXN], t[MAXN];
    if (p->inf) {
        memcpy(r->x, qx, n * 4);
        memcpy(r->y, qy, n * 4);
        if (qz) memcpy(r->z, qz, n * 4);
        else { memset(r->z, 0, n * 4); r->z[0] = 1; }
        r->inf = 0;
        return;
    }
    m_sqr(c, z1z1, p->z);
    if (qz) {
        m_sqr(c, z2z2, qz);
        m_mul(c, u1, p->x, z2z2);
        m_mul(c, s1, p->y, qz);
        m_mul(c, s1, s1, z2z2);
    } else {
        memcpy(u1, p->x, n * 4);
        memcpy(s1, p->y, n * 4);
    }
    m_mul(c, u2, qx, z1z1);
    m_mul(c, s2, qy, p->z);
    m_mul(c, s2, s2, z1z1);
    m_sub(m, n, h, u2, u1);
    m_sub(m, n, rr, s2, s1);
    if (mp_zero(h, n)) {
        if (mp_zero(rr, n)) {
            jpt q;
            memcpy(q.x, qx, n * 4);
            memcpy(q.y, qy, n * 4);
            if (qz) memcpy(q.z, qz, n * 4);
            else { memset(q.z, 0, n * 4); q.z[0] = 1; }
            q.inf = 0;
            pt_dbl(c, r, &q);
        } else r->inf = 1;
        return;
    }
    m_sqr(c, hh, h);
    m_mul(c, hhh, h, hh);
    m_mul(c, v, u1, hh);
    m_sqr(c, t, rr);
    m_sub(m, n, t, t, hhh);
    m_sub(m, n, t, t, v);
    m_sub(m, n, t, t, v);
    m_mul(c, s1, s1, hhh);
    m_sub(m, n, v, v, t);
    m_mul(c, v, rr, v);
    m_sub(m, n, r->y, v, s1);
    if (qz) {
        m_mul(c, z2z2, p->z, qz);
        m_mul(c, r->z, z2z2, h);
    } else m_mul(c, r->z, p->z, h);
    memcpy(r->x, t, n * 4);
    r->inf = 0;
}

/* wNAF de k (n palabras): dígitos impares en (-2^(w-1), 2^(w-1)), la de menos peso primero */
static int wnaf(signed char *out, const u32 *k, int n, int w) {
    u32 t[MAXN + 1];
    int len = 0, i;
    s32 d;
    memcpy(t, k, n * 4);
    t[n] = 0;
    while (!mp_zero(t, n + 1)) {
        if (t[0] & 1) {
            d = (s32)(t[0] & ((1 << w) - 1));
            if (d >= 1 << (w - 1)) d -= 1 << w;
            if (d > 0) {
                u32 b = (u32)d;
                for (i = 0; i <= n && b; i++) { u32 o = t[i]; t[i] -= b; b = t[i] > o; }
            } else {
                u32 a = (u32)-d;
                for (i = 0; i <= n && a; i++) { t[i] += a; a = t[i] < a; }
            }
        } else d = 0;
        out[len++] = (signed char)d;
        for (i = 0; i < n; i++) t[i] = (t[i] >> 1) | (t[i + 1] << 31);
        t[n] >>= 1;
    }
    return len;
}

#define GW 6
#define QW 4

/* 1 si la firma (r, s) de hash vale para la clave pública pub (04 || X || Y) */
static int ecdsa_verify(const curve *c, const unsigned char *pub, int publen, const unsigned char *hash, int hlen,
                        const unsigned char *rb, int rlen, const unsigned char *sb, int slen) {
    int n = c->n, nb = n * 4, i, l1, l2;
    u32 qx[MAXN], qy[MAXN], r[MAXN], s[MAXN], e[MAXN], w[MAXN], u1[MAXN], u2[MAXN], t[MAXN], t2[MAXN];
    signed char naf1[MAXN * 32 + 1], naf2[MAXN * 32 + 1];
    jpt qt[1 << (QW - 2)], q2, acc;
    if (publen != 1 + 2 * nb || pub[0] != 4 || rlen > nb || slen > nb) return 0;
    mp_from_be(qx, n, pub + 1, nb);
    mp_from_be(qy, n, pub + 1 + nb, nb);
    mp_from_be(r, n, rb, rlen);
    mp_from_be(s, n, sb, slen);
    if (mp_zero(r, n) || mp_zero(s, n) || mp_cmp(r, c->order, n) >= 0 || mp_cmp(s, c->order, n) >= 0) return 0;
    if (mp_cmp(qx, c->p, n) >= 0 || mp_cmp(qy, c->p, n) >= 0) return 0;
    /* la clave está en la curva: y² = x³ - 3x + b */
    m_sqr(c, t, qx);
    m_mul(c, t, t, qx);
    m_add(c->p, n, t2, qx, qx);
    m_add(c->p, n, t2, t2, qx);
    m_sub(c->p, n, t, t, t2);
    m_add(c->p, n, t, t, c->b);
    m_sqr(c, t2, qy);
    if (mp_cmp(t, t2, n)) return 0;
    /* e: los bits de más peso del hash, tantos como los del orden */
    mp_from_be(e, n, hash, hlen > nb ? nb : hlen);
    if (mp_cmp(e, c->order, n) >= 0) mp_sub(e, e, c->order, n);
    m_inv(c->order, n, w, s);
    m_mulmod(c->order, n, u1, e, w);
    m_mulmod(c->order, n, u2, r, w);
    /* u1·G + u2·Q a la vez */
    l1 = wnaf(naf1, u1, n, GW);
    l2 = wnaf(naf2, u2, n, QW);
    memcpy(qt[0].x, qx, nb);
    memcpy(qt[0].y, qy, nb);
    memset(qt[0].z, 0, nb); qt[0].z[0] = 1;
    qt[0].inf = 0;
    pt_dbl(c, &q2, &qt[0]);
    for (i = 1; i < 1 << (QW - 2); i++) pt_add(c, &qt[i], &q2, qt[i - 1].x, qt[i - 1].y, qt[i - 1].z);
    acc.inf = 1;
    for (i = (l1 > l2 ? l1 : l2) - 1; i >= 0; i--) {
        pt_dbl(c, &acc, &acc);
        if (i < l1 && naf1[i]) {
            int d = naf1[i], k = (d < 0 ? -d : d) >> 1;
            const u32 *gx = c->gtab + k * 2 * n, *gy = gx + n;
            if (d < 0) { mp_sub(t, c->p, gy, n); gy = t; }
            pt_add(c, &acc, &acc, gx, gy, NULL);
        }
        if (i < l2 && naf2[i]) {
            int d = naf2[i], k = (d < 0 ? -d : d) >> 1;
            const u32 *py = qt[k].y;
            if (d < 0) { mp_sub(t, c->p, py, n); py = t; }
            pt_add(c, &acc, &acc, qt[k].x, py, qt[k].z);
        }
    }
    if (acc.inf) return 0;
    /* x afín = X / Z² y, módulo el orden, igual a r */
    m_inv(c->p, n, t, acc.z);
    m_sqr(c, t2, t);
    m_mul(c, t, acc.x, t2);
    if (mp_cmp(t, c->order, n) >= 0) mp_sub(t, t, c->order, n);
    return mp_cmp(t, r, n) == 0;
}

/* Un INTEGER de DER: sin los ceros de delante. Devuelve lo que ocupa o 0. */
static int der_int(const unsigned char *p, int len, const unsigned char **v, int *vlen) {
    int l;
    if (len < 3 || p[0] != 2 || p[1] & 0x80) return 0;
    l = p[1];
    if (l == 0 || l + 2 > len || p[2] & 0x80) return 0;
    *v = p + 2;
    *vlen = l;
    while (*vlen > 1 && **v == 0) { (*v)++; (*vlen)--; }
    return l + 2;
}

/* bits: 256 o 384. sig en DER: SEQUENCE { r INTEGER, s INTEGER } */
int dash_tlsec_ecdsa(int bits, const unsigned char *pub, int publen, const unsigned char *hash, int hlen,
                     const unsigned char *sig, int siglen) {
    const unsigned char *r, *s, *p;
    int rl, sl, l, k, seq;
    if (siglen < 8 || sig[0] != 0x30) return 0;
    if (sig[1] & 0x80) {
        if (sig[1] != 0x81 || siglen < 3) return 0;
        seq = sig[2]; p = sig + 3;
    } else { seq = sig[1]; p = sig + 2; }
    if (p + seq != sig + siglen) return 0;
    k = der_int(p, seq, &r, &rl);
    if (!k) return 0;
    l = der_int(p + k, seq - k, &s, &sl);
    if (!l || k + l != seq) return 0;
    return ecdsa_verify(bits == 384 ? &c384 : &c256, pub, publen, hash, hlen, r, rl, s, sl);
}
