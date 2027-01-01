"""Un programa compilado con la ruta entera de su fuente ("/home/...") no la lleva dentro: los avisos de error dicen
"tema.dash" o "../lib/x.dash", desde la carpeta del programa, y lo de Dash, "lib/...". Por los dos caminos."""
import os
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DASHC = os.path.join(ROOT, "dashc", "dashc")
CONV = "struct Conv\n    n: Int = 0\nend\n\nfunc %s(c: Conv) -> Int\n    return c.n\nend\n"
MAIN = 'import "tema.dash"\nimport "../lib/x.dash"\nimport "lib/json.dash"\n\nMain\n' \
       '    var c: Conv = nil\n    Print uno(c)\n    Print equis(4)\n    j = json_parse("{}")\n    Print json_length(j)\nend\n'


class TestRutas(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.d = os.path.realpath(self.tmp.name)
        for n, t in (("src/tema.dash", CONV % "uno"), ("lib/x.dash", "func equis(n: Int) -> Int\n    a = [1, 2]\n    return a[n]\nend\n"),
                     ("src/main.dash", MAIN)):
            os.makedirs(os.path.dirname(os.path.join(self.d, n)), exist_ok=True)
            with open(os.path.join(self.d, n), "w") as f:
                f.write(t)

    def tearDown(self):
        self.tmp.cleanup()

    def comprueba(self, datos, extra=()):
        self.assertNotIn(self.d.encode(), datos)
        self.assertNotIn(ROOT.encode() + b"/lib", datos)
        for n in (b"main.dash", b"tema.dash", b"../lib/x.dash", b"lib/json.dash"):
            self.assertRegex(datos, rb'[\0"]' + re.escape(n) + rb'[\0":]')

    @unittest.skipUnless(os.path.exists(DASHC), "falta dashc/dashc (make -C dashc)")
    def test_directo(self):
        for opt in ([], ["--memcheck"]):
            sal = os.path.join(self.d, "p")
            r = subprocess.run([DASHC, os.path.join(self.d, "src/main.dash"), "-o", sal, *opt], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            with open(sal, "rb") as f:
                self.comprueba(f.read())

    def test_por_c(self):
        for mc in ("0", "1"):
            sal = os.path.join(self.d, "p.c")
            r = subprocess.run([sys.executable, "-m", "compiler.main", os.path.join(self.d, "src/main.dash"), "-o", sal],
                               capture_output=True, text=True, cwd=ROOT, env=dict(os.environ, DASH_MEMCHECK_C=mc))
            self.assertEqual(r.returncode, 0, r.stderr)
            with open(sal, "rb") as f:
                c = b"".join(l for l in f if not l.startswith((b"/*", b"//", b" *")))
            self.comprueba(c)


if __name__ == "__main__":
    unittest.main()
