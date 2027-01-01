"""./dash --linux --cabecera, dashc-x64 --cabecera (Dash 3.0): the header for the C of @link must lay out the structs as the x86-64 straight compiler
does (each field 8 bytes, a number widened to 64 bits) and give the list getters at pointer size. Before, it was the
68000 header (4 bytes a field) and a C built with it read the wrong fields (Tachyon by the straight path on Linux: every
size measured from JavaScript was 0). The two sides are compared: the C checks its offsets against dashc's rule
(field_off, 8 * i), then reads what Dash wrote and writes what Dash reads, in a program built by the straight path."""
import os
import platform
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DASHC_X64 = os.path.join(ROOT, "dashc", "dashc-x64")
DASH = os.path.join(ROOT, "dash")
sys.path.insert(0, os.path.join(ROOT, "tools"))

PROGRAM = '''@link "c.o"

@extern("") func c_lee(c: Caja) -> String
@extern("") func c_escribe(c: Caja)

struct Caja
    v: Int
    b: Bool
    f: Float
    d: Double
    nombre: String
    l: [String]
    hija: Caja
    ultimo: Int
end

Main
    c = Caja(-7, true, 1.5, 2.25, "hola", ["a", "bb"], nil, 12345)
    c.hija = Caja(3, false, 0.0, 0.0, "hija", [], nil, -1)
    Print c_lee(c)
    c_escribe(c)
    Print "#{c.v} #{c.b} #{c.f} #{c.nombre} #{c.hija.v} #{c.ultimo}"
end
'''

C = r'''#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "tipos.h"

/* the offsets of dashc-x64 (field_off: 8 * i) */
_Static_assert(offsetof(_Dash_Caja, v) == 0, "v");
_Static_assert(offsetof(_Dash_Caja, b) == 8, "b");
_Static_assert(offsetof(_Dash_Caja, f) == 16, "f");
_Static_assert(offsetof(_Dash_Caja, d) == 24, "d");
_Static_assert(offsetof(_Dash_Caja, nombre) == 32, "nombre");
_Static_assert(offsetof(_Dash_Caja, l) == 40, "l");
_Static_assert(offsetof(_Dash_Caja, hija) == 48, "hija");
_Static_assert(offsetof(_Dash_Caja, ultimo) == 56, "ultimo");
_Static_assert(sizeof(_Dash_Caja) == 64, "size");
_Static_assert(sizeof(DL_P) == sizeof(void *), "DL_P");

static float de_bits(uint64_t b) { ULONG w = (ULONG)b; float x; memcpy(&x, &w, 4); return x; }
static uint64_t a_bits(float x) { ULONG w; memcpy(&w, &x, 4); return w; }

STRPTR c_lee(_Dash_Caja *c)
{
    static char t[200];
    STRPTR segundo = (STRPTR)dl_arr_get(c->l, 1);
    snprintf(t, sizeof t, "%ld %d %.2f %s %ld %s %ld %ld", (long)c->v, (int)c->b, de_bits(c->f), (char *)c->nombre,
             (long)dl_arr_length(c->l), (char *)segundo, (long)c->hija->v, (long)c->ultimo);
    return (STRPTR)t;
}

void c_escribe(_Dash_Caja *c)
{
    LONG menos = -123456;
    c->v = menos;
    c->b = 0;
    c->f = a_bits(2.5f);
    dl_str_free(c->nombre);
    c->nombre = dl_str_dup((STRPTR)"adios");
    c->hija->v = 99;
    c->ultimo = -2;
}
'''


@unittest.skipUnless(os.path.exists(DASHC_X64), "falta dashc/dashc-x64 (make -C dashc dashc-x64)")
@unittest.skipUnless(sys.platform == "linux" and platform.machine() == "x86_64", "solo en Linux x86-64")
class TestCabeceraX64(unittest.TestCase):
    def header(self, tmp):
        src = os.path.join(tmp, "p.dash")
        with open(src, "w") as f:
            f.write(PROGRAM)
        h = os.path.join(tmp, "tipos.h")
        # (./dash --linux --cabecera: la de dashc-x64, la del camino directo)
        r = subprocess.run([sys.executable, DASH, "--linux", "--x64", src, "--cabecera", h], capture_output=True,
                           text=True, cwd=tmp)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        with open(h) as f:
            return src, f.read()

    def test_text(self):
        with tempfile.TemporaryDirectory() as tmp:
            _, t = self.header(tmp)
            self.assertIn("    int64_t v;\n", t)
            self.assertIn("    int64_t /* Bool: 0 o 1 */ b;\n", t)
            self.assertIn("    uint64_t /* Float: sus bits, en los 32 de abajo */ f;\n", t)
            self.assertIn("    STRPTR /* Double: su caja */ d;\n", t)
            self.assertIn("DL_P dl_arr_get(DashArray *a, LONG i);", t)
            self.assertIn("#define DL_P intptr_t\n", t)

    def test_both_sides_agree(self):
        import anfitrion
        with tempfile.TemporaryDirectory() as tmp:
            src, _ = self.header(tmp)
            c = os.path.join(tmp, "pegamento.c")   # (no c.c: con él al lado, el enlace rehace c.o sin estas -I)
            with open(c, "w") as f:
                f.write(C)
            inc = [f"-I{tmp}", f"-I{os.path.join(ROOT, 'runtime', 'anfitrion', 'include')}",
                   f"-I{os.path.join(ROOT, 'runtime', 'dashos')}"]
            r = subprocess.run([anfitrion.cc(), "-O2", "-Werror", *inc, "-c", c, "-o", os.path.join(tmp, "c.o")],
                               capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            exe = os.path.join(tmp, "p")
            cwd = os.getcwd()
            os.chdir(tmp)                   # (@link "c.o": junto al programa)
            try:
                ok, msg = anfitrion.build_direct(src, exe)
            finally:
                os.chdir(cwd)
            self.assertTrue(ok, msg)
            r = subprocess.run([exe], capture_output=True, text=True, timeout=30)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertEqual(r.stdout.splitlines(), ["-7 1 1.50 hola 2 bb 3 12345",
                                                     "-123456 false 2.5 adios 99 -2"])


if __name__ == "__main__":
    unittest.main()
