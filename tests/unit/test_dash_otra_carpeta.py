"""./dash --gcc usa siempre su compilador, también si se lanza desde una carpeta que tiene otro compiler/ (otra copia de
Dash). Antes cogía el de la carpeta y el programa salía hecho con el Dash equivocado, sin avisar."""
import os
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


@unittest.skipIf(sys.version_info < (3, 11), "PYTHONSAFEPATH es de Python 3.11")
class OtraCarpeta(unittest.TestCase):
    def test_compilador_propio(self):
        with tempfile.TemporaryDirectory() as d:
            os.mkdir(os.path.join(d, "compiler"))
            for f, texto in (("compiler/__init__.py", ""), ("compiler/main.py", "print('EL DE OTRA CARPETA')\n"),
                             ("p.dash", 'Main\n    Print noexiste\nend\n')):
                with open(os.path.join(d, f), "w", encoding="utf-8") as g:
                    g.write(texto)
            r = subprocess.run([sys.executable, os.path.join(ROOT, "dash1"), "--check", "p.dash"], cwd=d,
                               capture_output=True, text=True)
            self.assertNotIn("EL DE OTRA CARPETA", r.stdout + r.stderr)
            self.assertIn("noexiste", r.stdout + r.stderr)


if __name__ == "__main__":
    unittest.main()
