/* Progressive JPEG, already reduced while it decodes (Dash's image_decode; dash_imgdec.c includes this file).
   stb_image decodes one at its full size and dash_imgdec.c reduces it after: a 1900 x 1425 photograph seen at
   187 pixels took 24 MB and seconds on a 68040. Here the picture comes out at N/8 of its size (N from 1 to 6, the
   smallest that still covers maxw x maxh), and only what that size needs is kept: the N x N lowest frequencies of
   each block. A progressive file has them in order, so most of it is not even read: the scans with only higher
   frequencies are skipped, and also the last refinements when what they add cannot be seen.

   Baseline JPEG goes to TJpgDec; what this file does not take (12 bits, CMYK, arithmetic, more than half size)
   gives NULL and goes to stb_image, as before. No static state: several run at once in their own processes. */

typedef struct {
    UBYTE bits[17];              /* how many codes of each length */
    UBYTE sym[256];
    UWORD fast[512];             /* 9 bits -> length << 8 | symbol; 0: longer */
    LONG maxcode[18], delta[17];
    int ok;
} JpHuff;

typedef struct {
    int id, h, v, tq;
    LONG bw, bh;                 /* blocks, whole MCUs */
    LONG rw, rh;                 /* blocks of a scan of its own */
    int nx, ny, rx, ry;          /* pixels of a block, and how many times each is repeated (1 << r) */
    WORD *coef;                  /* nx * ny per block, row after row */
    ULONG *hist;                 /* 2 per block: which of the 64 are not zero (NULL if no refinement is read) */
    WORD *q;                     /* nx * ny: the quantizer in the same order */
    WORD *half;                  /* and half of what the skipped refinements would add */
    UBYTE pos[64];               /* zigzag -> place in coef; 255: not kept */
    UBYTE al[64];                /* bits still missing of each */
    int done, refina;            /* no more refinements for it; some are read */
    WORD tx[8][8], ty[8][8];     /* 1D transforms, * 4096 */
    LONG dcpred;
} JpComp;

/* A scan: its components and its band; lee: it has to be read */
typedef struct {
    UBYTE n, ci[3], td[3], ta[3], ss, se, ah, al, lee;
} JpScan;

#define JP_SCANS 200

typedef struct {
    const UBYTE *data, *p, *end;
    LONG len;
    ULONG acc;                   /* bits, from the top */
    int n, mark, sobra;          /* sobra: bytes asked for after the end of the scan */
    LONG w, h, mcux, mcuy;
    int nc, hmax, vmax, N, restart, adobe;
    LONG eobrun;
    UWORD qt[4][64];
    JpHuff dc[4], ac[4];
    JpComp c[3];
    LONG crr[256], cbb[256], crg[256], cbg[256];
    JpScan scan[JP_SCANS];
    int scans;
} JpDec;

static const UBYTE jp_zz[64] = {
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63
};

/* cos(i * pi / 2n) * 0.5 * 4096, i from 0 to n, for each size n of 1 to 8 (0: 1 / sqrt(8), the constant term) */
static const WORD jp_cos[9][9] = {
    {0},
    {2048, 0},
    {2048, 1448, 0},
    {2048, 1774, 1024, 0},
    {2048, 1892, 1448, 784, 0},
    {2048, 1948, 1657, 1204, 633, 0},
    {2048, 1978, 1774, 1448, 1024, 530, 0},
    {2048, 1997, 1845, 1601, 1277, 889, 456, 0},
    {2048, 2009, 1892, 1703, 1448, 1138, 784, 400, 0}
};

/* cos(k * pi / 2n) * 2048 */
static WORD jp_coseno(int n, int k)
{
    k %= 4 * n;
    if (k > 2 * n) k = 4 * n - k;
    return k > n ? -jp_cos[n][2 * n - k] : jp_cos[n][k];
}

static void jp_tabla(WORD t[8][8], int n)
{
    int x, u;
    for (x = 0; x < n; x++)
        for (u = 0; u < n; u++) t[x][u] = u ? jp_coseno(n, (2 * x + 1) * u) : 1448;
}

static void jp_llena(JpDec *j)
{
    while (j->n <= 24) {
        ULONG c = 0;
        if (j->mark) j->sobra++;
        else {
            if (j->p >= j->end) j->mark = 1;
            else if ((c = *j->p++) == 0xFF) {
                while (j->p < j->end && *j->p == 0xFF) j->p++;
                if (j->p < j->end && *j->p == 0) j->p++;
                else {
                    j->p--;      /* (a marker: zeros from here on) */
                    j->mark = 1;
                    c = 0;
                }
            }
        }
        j->acc |= c << (24 - j->n);
        j->n += 8;
    }
}

#define JP_PIDE(j, k) if ((j)->n < (k)) jp_llena(j)

static LONG jp_bits(JpDec *j, int k)
{
    LONG v;
    if (!k) return 0;
    JP_PIDE(j, k);
    v = (LONG)(j->acc >> (32 - k));
    j->acc <<= k;
    j->n -= k;
    return v;
}

static int jp_bit(JpDec *j)
{
    int v;
    JP_PIDE(j, 1);
    v = (int)(j->acc >> 31);
    j->acc <<= 1;
    j->n--;
    return v;
}

/* The next symbol; -1 if there is no such code */
static int jp_huff(JpDec *j, JpHuff *h)
{
    int k;
    LONG c;
    JP_PIDE(j, 16);
    k = h->fast[j->acc >> 23];
    if (k) {
        j->acc <<= k >> 8;
        j->n -= k >> 8;
        return k & 255;
    }
    c = (LONG)(j->acc >> 16);
    for (k = 10; k <= 16; k++)
        if (c < h->maxcode[k]) break;
    if (k > 16) return -1;
    c = (LONG)(j->acc >> (32 - k)) + h->delta[k];
    j->acc <<= k;
    j->n -= k;
    return c >= 0 && c < 256 ? h->sym[c] : -1;
}

static LONG jp_signo(LONG v, int s)
{
    return s && v < (1L << (s - 1)) ? v - (1L << s) + 1 : v;
}

static int jp_dht(JpDec *j, const UBYTE *p, LONG n)
{
    while (n >= 17) {
        JpHuff *h = (p[0] >> 4) & 1 ? &j->ac[p[0] & 3] : &j->dc[p[0] & 3];
        LONG total = 0, code = 0;
        int k, i, s;
        if ((p[0] & 15) > 3 || p[0] > 31) return 0;
        for (k = 1; k <= 16; k++) total += h->bits[k] = p[k];
        if (total > 256 || n < 17 + total) return 0;
        memset(h->sym, 0, 256);
        memcpy(h->sym, p + 17, total);
        memset(h->fast, 0, sizeof h->fast);
        for (k = 1, s = 0; k <= 16; k++) {
            h->delta[k] = s - code;
            if (code + h->bits[k] > (1L << k)) return 0;
            for (i = 0; i < h->bits[k]; i++, s++, code++)
                if (k <= 9) {
                    LONG a = code << (9 - k), b = a + (1L << (9 - k));
                    for (; a < b; a++) h->fast[a] = (UWORD)(k << 8 | h->sym[s]);
                }
            h->maxcode[k] = code << (16 - k);
            code <<= 1;
        }
        h->ok = 1;
        p += 17 + total;
        n -= 17 + total;
    }
    return 1;
}

static int jp_dqt(JpDec *j, const UBYTE *p, LONG n)
{
    while (n > 0) {
        int t = p[0] & 15, w = p[0] >> 4, i;
        LONG largo = 1 + (w ? 128 : 64);
        if (t > 3 || w > 1 || n < largo) return 0;
        for (i = 0; i < 64; i++) j->qt[t][i] = w ? p[1 + i * 2] << 8 | p[2 + i * 2] : p[1 + i];
        p += largo;
        n -= largo;
    }
    return 1;
}

/* The header of the frame: sizes and what is kept of each component. 0 if it is not for here */
static int jp_sof(JpDec *j, const UBYTE *p, LONG n, LONG maxw, LONG maxh)
{
    int i, k;
    if (j->nc || n < 6 || p[0] != 8) return 0;
    j->h = p[1] << 8 | p[2];
    j->w = p[3] << 8 | p[4];
    j->nc = p[5];
    if (!j->w || !j->h || (j->nc != 1 && j->nc != 3) || n < 6 + 3 * j->nc) return 0;
    for (k = 1; k <= 6; k++)
        if ((j->w * k + 7) / 8 >= maxw && (j->h * k + 7) / 8 >= maxh) break;
    if (k > 6) return 0;
    j->N = k;
    j->hmax = j->vmax = 1;
    for (i = 0; i < j->nc; i++) {
        JpComp *c = &j->c[i];
        c->id = p[6 + i * 3];
        c->h = p[7 + i * 3] >> 4;
        c->v = p[7 + i * 3] & 15;
        c->tq = p[8 + i * 3];
        if (c->h < 1 || c->h > 4 || c->v < 1 || c->v > 4 || c->tq > 3) return 0;
        if (j->nc == 1) c->h = c->v = 1;
        if (c->h > j->hmax) j->hmax = c->h;
        if (c->v > j->vmax) j->vmax = c->v;
    }
    j->mcux = (j->w + 8 * j->hmax - 1) / (8 * j->hmax);
    j->mcuy = (j->h + 8 * j->vmax - 1) / (8 * j->vmax);
    for (i = 0; i < j->nc; i++) {
        JpComp *c = &j->c[i];
        if (j->hmax % c->h || j->vmax % c->v || j->hmax / c->h == 3 || j->vmax / c->v == 3) return 0;
        c->bw = j->mcux * c->h;
        c->bh = j->mcuy * c->v;
        c->rw = ((j->w * c->h + j->hmax - 1) / j->hmax + 7) / 8;
        c->rh = ((j->h * c->v + j->vmax - 1) / j->vmax + 7) / 8;
        /* (a colour kept at half the size has its block at twice N: as sharp as the rest, with nothing to stretch) */
        c->nx = j->N * (j->hmax / c->h);
        c->ny = j->N * (j->vmax / c->v);
        while (c->nx > 8) c->nx >>= 1, c->rx++;
        while (c->ny > 8) c->ny >>= 1, c->ry++;
        for (k = 0; k < 64; k++) {
            int x = jp_zz[k] & 7, y = jp_zz[k] >> 3;
            c->pos[k] = x < c->nx && y < c->ny ? y * c->nx + x : 255;
        }
        jp_tabla(c->tx, c->nx);
        jp_tabla(c->ty, c->ny);
    }
    return 1;
}

static int jp_sos(JpDec *j, const UBYTE *p, LONG n, JpScan *s)
{
    int i, k;
    if (n < 1 || !j->nc) return 0;
    s->n = p[0];
    if (s->n < 1 || s->n > j->nc || n < 4 + 2 * s->n) return 0;
    for (i = 0; i < s->n; i++) {
        for (k = 0; k < j->nc && j->c[k].id != p[1 + i * 2]; k++) ;
        if (k == j->nc) return 0;
        s->ci[i] = k;
        s->td[i] = p[2 + i * 2] >> 4;
        s->ta[i] = p[2 + i * 2] & 15;
        if (s->td[i] > 3 || s->ta[i] > 3) return 0;
    }
    p += 1 + 2 * s->n;
    s->ss = p[0];
    s->se = p[1];
    s->ah = p[2] >> 4;
    s->al = p[2] & 15;
    if (s->ss > s->se || s->se > 63 || s->al > 13 || (s->ss == 0) != (s->se == 0) || (s->ss && s->n > 1)) return 0;
    return 1;
}

/* Which scans to read. Not a band above what is kept, nor the refinements from the one that adds less than JP_SE_VE on
   (of the 8 * 255 that go from black to white). But a refinement is written in terms of what was not zero: the ones
   before it in its band are read too, though nothing of them is kept */
#define JP_SE_VE 8

static void jp_elige(JpDec *j)
{
    ULONG pide[3][2];
    int i, k;
    for (i = 0; i < j->scans; i++) {
        JpScan *s = &j->scan[i];
        JpComp *c = &j->c[s->ci[0]];
        LONG mas = 0;
        s->lee = !s->ss;
        if (!s->ss || (s->ah && c->done)) continue;
        for (k = s->ss; k <= s->se; k++)
            if (c->pos[k] != 255 && mas < j->qt[c->tq][k]) mas = j->qt[c->tq][k];
        if (mas && s->ah && ((1L << s->ah) - 1) * mas <= JP_SE_VE) c->done = 1;
        else if (mas) s->lee = 1;
    }
    memset(pide, 0, sizeof pide);
    for (i = j->scans - 1; i >= 0; i--) {
        JpScan *s = &j->scan[i];
        ULONG *q = pide[s->ci[0]], banda[2] = {0, 0};
        if (!s->ss) continue;
        for (k = s->ss; k <= s->se; k++) banda[k >> 5] |= 1UL << (k & 31);
        if ((banda[0] & q[0]) | (banda[1] & q[1])) s->lee = 1;
        if (s->lee && s->ah) {
            q[0] |= banda[0];
            q[1] |= banda[1];
            j->c[s->ci[0]].refina = 1;
        }
    }
}

static const UBYTE *jp_tras(const UBYTE *p, const UBYTE *end)
{
    while (p + 1 < end) {
        if (*p == 0xFF && p[1] && p[1] != 0xFF && (p[1] < 0xD0 || p[1] > 0xD7)) return p;
        p++;
    }
    return end;
}

static void jp_reinicia(JpDec *j)
{
    j->acc = 0;
    j->n = j->mark = j->sobra = 0;
    j->eobrun = 0;
    j->c[0].dcpred = j->c[1].dcpred = j->c[2].dcpred = 0;
}

/* The DC of a block */
static int jp_dc(JpDec *j, JpScan *s, JpComp *c, JpHuff *h, WORD *b)
{
    if (s->ah) {
        if (jp_bit(j)) b[0] |= 1 << s->al;
    } else {
        int t = jp_huff(j, h);
        if (t < 0 || t > 15) return 0;
        if (t) c->dcpred += jp_signo(jp_bits(j, t), t);
        b[0] = (WORD)((ULONG)c->dcpred << s->al);
    }
    return 1;
}

/* A band of a block, the first time */
static int jp_ac1(JpDec *j, JpScan *s, JpComp *c, JpHuff *h, WORD *b, ULONG *hist)
{
    int k = s->ss, rs, r, t;
    while (k <= s->se) {
        if ((rs = jp_huff(j, h)) < 0) return 0;
        r = rs >> 4;
        t = rs & 15;
        if (!t) {
            if (r < 15) {
                j->eobrun = (1L << r) - 1 + jp_bits(j, r);
                break;
            }
            k += 16;
        } else {
            LONG v = jp_signo(jp_bits(j, t), t);
            k += r;
            if (k > 63) return 0;
            if (c->pos[k] != 255) b[c->pos[k]] = (WORD)(v * (1L << s->al));
            if (hist) hist[k >> 5] |= 1UL << (k & 31);
            k++;
        }
    }
    return 1;
}

/* The next bit of the ones that already were, from k on, until nz zeros have gone by */
static int jp_sigue(JpDec *j, JpScan *s, JpComp *c, WORD *b, ULONG *hist, int k, int nz)
{
    for (; k <= s->se; k++) {
        if (hist[k >> 5] & (1UL << (k & 31))) {
            if (jp_bit(j) && c->pos[k] != 255) {
                WORD *q = b + c->pos[k];
                if (!(*q & (1 << s->al))) *q += *q < 0 ? -(1 << s->al) : 1 << s->al;
            }
        } else if (nz-- == 0) break;
    }
    return k;
}

static int jp_ac2(JpDec *j, JpScan *s, JpComp *c, JpHuff *h, WORD *b, ULONG *hist)
{
    int k = s->ss, rs, r, t;
    if (j->eobrun) {
        j->eobrun--;
        jp_sigue(j, s, c, b, hist, k, 64);
        return 1;
    }
    while (k <= s->se) {
        int mas = 0;
        if ((rs = jp_huff(j, h)) < 0) return 0;
        r = rs >> 4;
        t = rs & 15;
        if (!t) {
            if (r < 15) {
                j->eobrun = (1L << r) - 1 + jp_bits(j, r);
                jp_sigue(j, s, c, b, hist, k, 64);
                break;
            }
        } else {
            if (t != 1) return 0;
            mas = jp_bit(j) ? 1 : -1;
        }
        k = jp_sigue(j, s, c, b, hist, k, r);
        if (mas && k <= s->se) {
            if (c->pos[k] != 255) b[c->pos[k]] = (WORD)(mas * (1 << s->al));
            hist[k >> 5] |= 1UL << (k & 31);
        }
        k++;
    }
    return 1;
}

/* Is it over before its time? (a broken file of 900 bytes may say that it is 37837 x 37838: the rest stays as it is) */
#define JP_ACABA(j) (dash_imgdec_stopped || ((j)->sobra > 8 && !(j)->restart))

/* The restart marker (RSTn) between two intervals; 0: something else comes, the scan is over */
static int jp_rst(JpDec *j)
{
    const UBYTE *p = j->p;
    while (p + 1 < j->end && !(*p == 0xFF && p[1] && p[1] != 0xFF)) p++;
    if (p + 1 >= j->end || p[1] < 0xD0 || p[1] > 0xD7) return 0;
    j->p = p + 2;
    jp_reinicia(j);
    return 1;
}

static void jp_lee(JpDec *j, JpScan *s)
{
    LONG x, y, quedan = j->restart;
    int i, bx, by;
    jp_reinicia(j);
    for (i = 0; i < s->n; i++)
        if (s->ss ? !j->ac[s->ta[i]].ok : !s->ah && !j->dc[s->td[i]].ok) return;
    if (s->n == 1) {
        JpComp *c = &j->c[s->ci[0]];
        JpHuff *dc = &j->dc[s->td[0]], *ac = &j->ac[s->ta[0]];
        int nn = c->nx * c->ny;
        for (y = 0; y < c->rh; y++) {
            WORD *b = c->coef + y * c->bw * nn;
            ULONG *hist = c->hist ? c->hist + y * c->bw * 2 : NULL;
            if (JP_ACABA(j)) return;
            for (x = 0; x < c->rw; x++, b += nn) {
                if (j->restart && !quedan--) {
                    if (!jp_rst(j)) return;
                    quedan = j->restart - 1;
                }
                if (!s->ss) {
                    if (!jp_dc(j, s, c, dc, b)) return;
                } else if (s->ah) {
                    if (!jp_ac2(j, s, c, ac, b, hist + x * 2)) return;
                } else if (j->eobrun) j->eobrun--;
                else if (!jp_ac1(j, s, c, ac, b, hist ? hist + x * 2 : NULL)) return;
            }
        }
        return;
    }
    for (y = 0; y < j->mcuy && !JP_ACABA(j); y++)
        for (x = 0; x < j->mcux; x++) {
            if (j->restart && !quedan--) {
                if (!jp_rst(j)) return;
                quedan = j->restart - 1;
            }
            for (i = 0; i < s->n; i++) {
                JpComp *c = &j->c[s->ci[i]];
                for (by = 0; by < c->v; by++)
                    for (bx = 0; bx < c->h; bx++)
                        if (!jp_dc(j, s, c, &j->dc[s->td[i]],
                                   c->coef + ((y * c->v + by) * c->bw + x * c->h + bx) * c->nx * c->ny)) return;
            }
        }
}

#define JP_TOPE(v) ((v) < 0 ? 0 : (v) > 255 ? 255 : (v))

/* A block at nx x ny into d, a row every paso bytes */
static void jp_bloque(JpComp *c, WORD *b, UBYTE *d, LONG paso)
{
    int nx = c->nx, ny = c->ny, x, y, u, algo = 0;
    LONG f[64], t[64], m[8];
    for (u = 1; u < nx * ny; u++)
        if (b[u]) {
            algo = 1;
            break;
        }
    if (!algo) {
        x = (int)(((LONG)b[0] * c->q[0] + 4) >> 3) + 128;
        x = JP_TOPE(x);
        for (y = 0; y < ny; y++, d += paso)
            for (u = 0; u < nx; u++) d[u] = x;
        return;
    }
    for (u = 0; u < nx * ny; u++) {
        LONG v = b[u];
        f[u] = !v ? 0 : v < 0 ? v * c->q[u] - c->half[u] : v * c->q[u] + c->half[u];
    }
    if (nx == 2 && ny == 2) {
        LONG a = f[0] + (128 << 3) + 4, p = f[1], q = f[2], r = f[3], v;
        v = (a + p + q + r) >> 3;
        d[0] = JP_TOPE(v);
        v = (a - p + q - r) >> 3;
        d[1] = JP_TOPE(v);
        d += paso;
        v = (a + p - q - r) >> 3;
        d[0] = JP_TOPE(v);
        v = (a - p - q + r) >> 3;
        d[1] = JP_TOPE(v);
        return;
    }
    /* columns first; each half is the even terms plus or minus the odd ones */
    for (u = 0; u < nx; u++) {
        int k, hasta = ny;
        while (hasta > 1 && !f[(hasta - 1) * nx + u]) hasta--;
        if (hasta == 1) {
            LONG v = (f[u] * 1448 + 256) >> 9;
            for (y = 0; y < ny; y++) t[y * nx + u] = v;
            continue;
        }
        for (k = 0; k < hasta; k++) m[k] = f[k * nx + u];
        for (y = 0; y < (ny + 1) >> 1; y++) {
            WORD *r = c->ty[y];
            LONG p = m[0] * 1448 + 256, i = 0;
            for (k = 1; k < hasta; k += 2) i += m[k] * r[k];
            for (k = 2; k < hasta; k += 2) p += m[k] * r[k];
            t[y * nx + u] = (p + i) >> 9;
            t[(ny - 1 - y) * nx + u] = (p - i) >> 9;
        }
    }
    for (y = 0; y < ny; y++, d += paso) {
        LONG *g = t + y * nx;
        for (x = 0; x < (nx + 1) >> 1; x++) {
            WORD *r = c->tx[x];
            LONG p = g[0] * 1448 + (1L << 14) + (128L << 15), i = 0, v;
            for (u = 1; u < nx; u += 2) i += g[u] * r[u];
            for (u = 2; u < nx; u += 2) p += g[u] * r[u];
            v = (p + i) >> 15;
            d[x] = JP_TOPE(v);
            v = (p - i) >> 15;
            d[nx - 1 - x] = JP_TOPE(v);
        }
    }
}

/* The picture from what was kept, a row of MCUs at a time */
static DashImgDec *jp_pinta(JpDec *j)
{
    LONG w = (j->w * j->N + 7) / 8, h = (j->h * j->N + 7) / 8, y, fila = j->N * j->vmax, x;
    LONG ancho[3];
    UBYTE *plano[3] = {NULL, NULL, NULL}, *todo;
    int i, k, rgb = 0;
    DashImgDec *img;
    LONG total = 0;
    for (i = 0; i < j->nc; i++) {
        JpComp *c = &j->c[i];
        ancho[i] = c->bw * c->nx;
        total += ancho[i] * c->ny * c->v;
        for (k = 0; k < 64; k++)
            if (c->pos[k] != 255) {
                c->q[c->pos[k]] = (WORD)j->qt[c->tq][k];
                c->half[c->pos[k]] = k && c->al[k] < 14 ? (WORD)((((1L << c->al[k]) - 1) * j->qt[c->tq][k]) >> 1) : 0;
            }
    }
    if (j->nc == 3) rgb = j->adobe == 0 || (j->adobe < 0 && j->c[0].id == 'R' && j->c[1].id == 'G' && j->c[2].id == 'B');
    if (!(img = dash_imgdec_new(w, h, 0))) return NULL;
    if (!(todo = (UBYTE *)AllocVec(total, MEMF_ANY))) {
        dash_imgdec_free(img);
        return NULL;
    }
    for (i = 0, total = 0; i < j->nc; i++) {
        plano[i] = todo + total;
        total += ancho[i] * j->c[i].ny * j->c[i].v;
    }
    for (i = 0; i < 256; i++) {
        LONG v = i - 128;
        j->crr[i] = (91881 * v + 32768) >> 16;
        j->cbb[i] = (116130 * v + 32768) >> 16;
        j->crg[i] = -46802 * v + 32768;
        j->cbg[i] = -22554 * v;
    }
    for (y = 0; y < j->mcuy && !dash_imgdec_stopped; y++) {
        LONG l, tope = h - y * fila;
        for (i = 0; i < j->nc; i++) {
            JpComp *c = &j->c[i];
            int nn = c->nx * c->ny;
            for (k = 0; k < c->v; k++) {
                WORD *b = c->coef + (y * c->v + k) * c->bw * nn;
                UBYTE *d = plano[i] + k * c->ny * ancho[i];
                for (x = 0; x < c->bw; x++, b += nn, d += c->nx) jp_bloque(c, b, d, ancho[i]);
            }
        }
        if (tope > fila) tope = fila;
        for (l = 0; l < tope; l++) {
            UBYTE *d = img->px + (y * fila + l) * w * 3, *a = plano[0] + (l >> j->c[0].ry) * ancho[0];
            if (j->nc == 1) {
                for (x = 0; x < w; x++, d += 3) d[0] = d[1] = d[2] = a[x];
                continue;
            }
            {
                UBYTE *cb = plano[1] + (l >> j->c[1].ry) * ancho[1], *cr = plano[2] + (l >> j->c[2].ry) * ancho[2];
                int ra = j->c[0].rx, rb = j->c[1].rx, rr = j->c[2].rx;
                if (rgb) {
                    for (x = 0; x < w; x++, d += 3) d[0] = a[x >> ra], d[1] = cb[x >> rb], d[2] = cr[x >> rr];
                } else if (!(ra | rb | rr)) {
                    for (x = 0; x < w; x++, d += 3) {
                        LONG lu = *a++, u = *cb++, v = *cr++, q;
                        q = lu + j->crr[v];
                        d[0] = JP_TOPE(q);
                        q = lu + ((j->crg[v] + j->cbg[u]) >> 16);
                        d[1] = JP_TOPE(q);
                        q = lu + j->cbb[u];
                        d[2] = JP_TOPE(q);
                    }
                } else {
                    for (x = 0; x < w; x++, d += 3) {
                        LONG lu = a[x >> ra], u = cb[x >> rb], v = cr[x >> rr], q;
                        q = lu + j->crr[v];
                        d[0] = JP_TOPE(q);
                        q = lu + ((j->crg[v] + j->cbg[u]) >> 16);
                        d[1] = JP_TOPE(q);
                        q = lu + j->cbb[u];
                        d[2] = JP_TOPE(q);
                    }
                }
            }
        }
    }
    FreeVec(todo);
    return img;
}

/* Through the file. leer 0: the frame, the quantizers and the list of its scans; 1: reads the ones to read. 0 if it is
   not for here */
static int jp_recorre(JpDec *j, LONG maxw, LONG maxh, int leer)
{
    const UBYTE *p = j->data + 2, *end = j->data + j->len;
    int va = 0, i, k;
    while (p + 4 <= end) {
        int m;
        LONG n;
        if (*p != 0xFF) {
            p++;
            continue;
        }
        m = p[1];
        if (m == 0xFF || !m || m == 1 || (m >= 0xD0 && m <= 0xD8)) {
            p += m == 0xFF ? 1 : 2;
            continue;
        }
        if (m == 0xD9) break;
        n = (p[2] << 8 | p[3]) - 2;
        p += 4;
        if (n < 0 || n > end - p) break;
        if (m == 0xC4) {
            if (leer && !jp_dht(j, p, n)) break;
        } else if (m == 0xDB) {
            if (!leer && !jp_dqt(j, p, n)) break;
        } else if (m == 0xDD && n >= 2) j->restart = p[0] << 8 | p[1];
        else if (m == 0xEE && n >= 12 && !memcmp(p, "Adobe", 5)) j->adobe = p[11];
        else if (m == 0xC2) {
            if (!leer && !jp_sof(j, p, n, maxw, maxh)) return 0;
        } else if (m >= 0xC0 && m <= 0xCF && m != 0xC8 && m != 0xCC) return 0;
        else if (m == 0xDA) {
            JpScan *s = &j->scan[va];
            if (leer ? va == j->scans : va == JP_SCANS || !jp_sos(j, p, n, s)) break;
            va++;
            p += n;
            if (leer && s->lee) {
                j->p = p;
                j->end = end;
                jp_lee(j, s);
                if (dash_imgdec_stopped) return 0;
                for (i = 0; i < s->n; i++)
                    for (k = s->ss; k <= s->se; k++) j->c[s->ci[i]].al[k] = s->al;
                if (j->p > p) p = j->p;
            }
            p = jp_tras(p, end);
            continue;
        }
        p += n;
    }
    if (!leer) j->scans = va;
    return va > 0;
}

/* A progressive JPEG covering maxw x maxh, at 6/8 of its size or less; NULL if it is not one, if it has to be bigger or
   if there is no memory */
static DashImgDec *dash_imgdec_jprog(UBYTE *data, LONG len, LONG maxw, LONG maxh)
{
    JpDec *j = (JpDec *)AllocVec(sizeof(JpDec), MEMF_ANY | MEMF_CLEAR);
    DashImgDec *img = NULL;
    LONG k = 1;
    int i;
    if (!j) return NULL;
    j->data = data;
    j->len = len;
    j->adobe = -1;
    if (jp_recorre(j, maxw, maxh, 0)) {
        jp_elige(j);
        for (i = 0; i < j->nc; i++) {
            JpComp *c = &j->c[i];
            LONG nn = c->nx * c->ny, bloques;
            if (c->bw > 0x3FFFFFF / c->bh) break;
            bloques = c->bw * c->bh;
            if (bloques > 0x3FFFFFFF / (nn * 2 + 8)) break;
            /* (in one piece: the coefficients, the quantizer and the halves) */
            if (!(c->coef = (WORD *)AllocVec((bloques + 2) * nn * 2, MEMF_ANY | MEMF_CLEAR))) break;
            c->q = c->coef + bloques * nn;
            c->half = c->q + nn;
            if (c->refina && !(c->hist = (ULONG *)AllocVec(bloques * 8, MEMF_ANY | MEMF_CLEAR))) break;
            memset(c->al, 14, 64);
        }
        j->restart = 0;
        if (i == j->nc && jp_recorre(j, maxw, maxh, 1)) img = jp_pinta(j);
        for (i = 0; i < 3; i++) {
            if (j->c[i].coef) FreeVec(j->c[i].coef);
            if (j->c[i].hist) FreeVec(j->c[i].hist);
        }
    }
    FreeVec(j);
    if (img) {
        while (img->w / (k + 1) >= maxw && img->h / (k + 1) >= maxh) k++;
        dash_imgdec_reduce(img, k);
    }
    return img;
}
