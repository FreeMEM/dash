"""Los números de la biblioteca de C de la orden dash en AmigaOS 4 (dashc/runtime/ppc/libc_num.c), contra los del PC:
strtod con medio millón de textos (cortos, de 18 a 900 cifras, justo en la mitad de dos double, muy grandes y muy
pequeños), y vsnprintf con cada formato, ancho y precisión. Lo que saliera mal aquí saldría en los programas de la gente."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[2]

PRUEBA = r'''
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <stdarg.h>
#define strtod mi_strtod
#define vsnprintf mi_vsnprintf
#include "libc_num.c"
#undef strtod
#undef vsnprintf
static uint64_t x = 88172645463325252ULL;
static uint64_t azar(void) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; return x; }
static long mal, hechas;
static void una(const char *t)
{
    char *a, *b;
    double p = strtod(t, &a), q = mi_strtod(t, &b);
    hechas++;
    if ((memcmp(&p, &q, 8) || a != b) && ++mal < 10) printf("strtod %.60s: %.17g y %.17g, fin %d y %d\n", t, p, q, (int)(a - t), (int)(b - t));
}
static void fmt(const char *f, ...)
{
    char a[400], b[400];
    va_list v, w;
    int i, j;
    va_start(v, f);
    va_copy(w, v);
    memset(a, 1, sizeof a);
    memset(b, 1, sizeof b);
    i = vsnprintf(a, 60, f, v);
    j = mi_vsnprintf(b, 60, f, w);
    hechas++;
    if ((i != j || strcmp(a, b)) && ++mal < 10) printf("printf %s: [%s] y [%s], %d y %d\n", f, a, b, i, j);
    va_end(v);
    va_end(w);
}
int main(void)
{
    static const char *sueltos[] = { "0", "-0", "0.0", ".5", "5.", ".", "-", "", "  12.5x", "1e", "1e+", "1e5", "1E-5z", "+3", "00001.5", "0.000001",
        "1e400", "-1e400", "1e-400", "1e99999999999", "0e99999", "4.9e-324", "2.4703282292062327e-324", "2.4703282292062328e-324",
        "1.7976931348623157e308", "1.7976931348623158e308", "1.7976931348623159e308", "2.2250738585072011e-308", "2.2250738585072014e-308",
        "9007199254740993", "9007199254740992.99999999999999999", "9007199254740993.00000000000000000001", "0.1", "0.3", "3.14159265358979323846",
        "123456789012345678901234567890", "99999999999999999999", "0.99999999999999999999", "179769313486231580793728971405303415079934132710037826936173778980444968292764750946649017977587207096330286416692887910946555547851940402630657488671505820681908902000708383676273854845817711531764475730270069855571366959622842914819860834936475292719074168444365510704342711559699508093042880", "1.2.3", "1e-5e", "7e-1000", "0.00000000000000000000000000000000000000000000001" };
    unsigned i;
    long k;
    char t[2200];
    for (i = 0; i < sizeof sueltos / sizeof *sueltos; i++) una(sueltos[i]);
    for (k = 0; k < 400000; k++) {
        uint64_t b = azar();
        double d;
        int n = 1 + azar() % 25, j, p = 0;
        memcpy(&d, &b, 8);
        if (isfinite(d)) { sprintf(t, "%.*e", (int)(azar() % 30), d); una(t); }
        if (azar() & 1) t[p++] = '-';
        for (j = 0; j < n; j++) { if (j == (int)(b % 25)) t[p++] = '.'; t[p++] = '0' + azar() % 10; }
        if (azar() & 1) p += sprintf(t + p, "e%d", (int)(azar() % 80) - 40);
        t[p] = 0;
        una(t);
    }
    for (k = 0; k < 6000; k++) {                       /* la mitad exacta de dos seguidos, y un poco más y menos */
        uint64_t b = azar() & 0x7FFFFFFFFFFFFFFFULL, c;
        long double h;
        double d, e;
        char *q;
        if (k % 3 == 0) b &= 0x000FFFFFFFFFFFFFULL;    /* (de los más pequeños) */
        c = b + 1;
        memcpy(&d, &b, 8);
        memcpy(&e, &c, 8);
        if (!isfinite(d) || !isfinite(e)) continue;
        h = ((long double)d + (long double)e) / 2;
        sprintf(t, "%.1100Le", h);                     /* (exacto: glibc escribe todas las cifras) */
        una(t);
        q = strchr(t, 'e');
        q[-1] = '1';
        una(t);
        if (k % 2) { for (q = strchr(t, 'e') - 1; *q == '0' || *q == '1'; q--) ; if (*q > '1') --*q; una(t); }
    }
    {
        static const char *ban[] = { "", "-", "0", "+", " ", "#", "-0", "+0", "-+", " 0", "#0", "-#" }, *anc[] = { "", "1", "5", "12", "30" },
            *pre[] = { "", ".", ".0", ".1", ".4", ".12" };
        unsigned a, b, c, d;
        char f[40];
        for (a = 0; a < 12; a++) for (b = 0; b < 5; b++) for (c = 0; c < 6; c++) for (k = 0; k < 12; k++) {
            uint64_t v = k == 0 ? 0 : k == 1 ? (uint64_t)-1 : k == 2 ? 0x80000000U : k == 3 ? 1ULL << 63 : azar() >> (azar() & 63);
            static const char *conv[] = { "d", "i", "u", "x", "X", "o" };
            for (d = 0; d < 6; d++) {
                if ((ban[a][0] == '#' || ban[a][1] == '#') && d < 3) continue;
                if (d >= 2 && strpbrk(ban[a], "+ ")) continue;
                sprintf(f, "<%%%s%s%s%s>", ban[a], anc[b], pre[c], conv[d]); fmt(f, (int)v);
                sprintf(f, "<%%%s%s%sl%s>", ban[a], anc[b], pre[c], conv[d]); fmt(f, (long)v);
                sprintf(f, "<%%%s%s%sll%s>", ban[a], anc[b], pre[c], conv[d]); fmt(f, (long long)v);
                sprintf(f, "<%%%s%s%shh%s>", ban[a], anc[b], pre[c], conv[d]); fmt(f, (int)v);
                sprintf(f, "<%%%s%s%sh%s>", ban[a], anc[b], pre[c], conv[d]); fmt(f, (int)v);
            }
            if (!strpbrk(ban[a], "0+ #")) {
                sprintf(f, "<%%%s%s%ss>", ban[a], anc[b], pre[c]); fmt(f, k & 1 ? "hola, qué tal" : "");
                sprintf(f, "<%%%s%sc>", ban[a], anc[b]); fmt(f, 'a' + (int)k);
            }
        }
        fmt("%*d|%-*d|%.*s|100 %%", 7, 42, -9, 43, 3, "abcdef");
        fmt("%s %s %d %c", "una frase larga que no cabe en el sitio que se le da, y se corta", "aquí", 5, 'x');
    }
    printf("hechas %ld, mal %ld\n", hechas, mal);
    return mal != 0;
}
'''


@unittest.skipUnless(shutil.which("cc"), "sin compilador de C")
class LibcOs4(unittest.TestCase):
    def test_numeros(self):
        with tempfile.TemporaryDirectory() as tmp:
            c, exe = Path(tmp) / "p.c", Path(tmp) / "p"
            c.write_text(PRUEBA, encoding="utf-8")
            r = subprocess.run(["cc", "-O2", "-w", f"-I{RAIZ}/dashc/runtime/ppc", f"-I{RAIZ}/runtime/ryu", str(c),
                                str(RAIZ / "runtime/ryu/dash_ryu.c"), "-lm", "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            r = subprocess.run([str(exe)], capture_output=True)
            self.assertEqual(r.returncode, 0, r.stdout.decode("utf-8", "replace"))
            print(r.stdout.decode().strip())


if __name__ == "__main__":
    unittest.main()
