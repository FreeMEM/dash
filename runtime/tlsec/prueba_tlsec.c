/* Prueba de runtime/tlsec en el PC (C) o en el emulador (ensamblador de 68020): tools/prueba_tlsec.py. Lee
   operaciones por la entrada (o de vectors.txt en el Amiga) y escribe sus resultados. */
#include <stdio.h>
#include <stdlib.h>
#include "dash_tlsec.c"
static int nib(char c) { return c <= '9' ? c - '0' : (c | 32) - 'a' + 10; }
static int hex(unsigned char *o, const char *s) { int n = 0; while (s[0] && s[1] && s[0] != '\n') { o[n++] = nib(s[0]) * 16 + nib(s[1]); s += 2; } return n; }
static void words_from_hex(u32 *w, int n, const char *s) { unsigned char b[200]; int l = hex(b, s); mp_from_be(w, n, b, l); }
static void pw(const u32 *w, int n) { while (n--) printf("%08lx", (unsigned long)w[n]); printf("\n"); }
int main(void) {
#ifdef __amigaos__
    FILE *vf = fopen("vectors.txt", "r");
    if (vf) { fclose(vf); freopen("vectors.txt", "r", stdin); printf("== inicio\n"); }
#endif
    char op[16], a[400], b[400], c[400], d[400];
    while (scanf("%15s", op) == 1) {
        if (!strcmp(op, "mul") || !strcmp(op, "sqr")) {
            int n; u32 x[12], y[12], r[24];
            scanf("%d %s %s", &n, a, b);
            words_from_hex(x, n, a); words_from_hex(y, n, b);
            if (op[0] == 'm') mp_mul(r, x, y, n); else mp_sqr(r, x, n);
            pw(r, 2 * n);
        } else if (!strcmp(op, "red")) {
            int bits; u32 x[24], r[12];
            scanf("%d %s", &bits, a);
            if (bits == 256) { words_from_hex(x, 16, a); p256_red(r, x); pw(r, 8); }
            else { words_from_hex(x, 24, a); p384_red(r, x); pw(r, 12); }
        } else if (!strcmp(op, "inv")) {
            int bits; u32 x[12], r[12];
            scanf("%d %s", &bits, a);
            const curve *cv = bits == 256 ? &c256 : &c384;
            words_from_hex(x, cv->n, a); m_inv(cv->order, cv->n, r, x); pw(r, cv->n);
        } else if (!strcmp(op, "fe")) {
            char f[8]; u32 x[8], y[8], r[8];
            scanf("%7s %s %s", f, a, b);
            words_from_hex(x, 8, a); words_from_hex(y, 8, b);
            if (!strcmp(f, "add")) fe_add(r, x, y);
            else if (!strcmp(f, "sub")) fe_sub(r, x, y);
            else if (!strcmp(f, "mul")) fe_mul(r, x, y);
            else if (!strcmp(f, "sqr")) fe_sqr(r, x);
            else fe_mul_small(r, x, 121665);
            fe_final(r);
            pw(r, 8);
        } else if (!strcmp(op, "x25519")) {
            unsigned char k[32], u[32], o[32]; int i;
            scanf("%s %s", a, b); hex(k, a); hex(u, b);
            i = dash_tlsec_x25519(o, k, u);
            for (int j = 0; j < 32; j++) printf("%02x", o[j]); printf(" %d\n", i);
        } else if (!strcmp(op, "ecdsa")) {
            int bits; unsigned char pub[100], h[64], s[120]; int pl, hl, sl;
            scanf("%d %s %s %s", &bits, a, b, c);
            pl = hex(pub, a); hl = hex(h, b); sl = hex(s, c);
            printf("%d\n", dash_tlsec_ecdsa(bits, pub, pl, h, hl, s, sl));
        }
        fflush(stdout);
    }
    return 0;
}
