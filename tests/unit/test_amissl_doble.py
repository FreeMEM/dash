"""runtime/amissl/dash_amissl.h lleva todas las funciones de AmiSSL que usa el runtime (tools/amissl_doble.py): con una de
menos, el programa llama con AmiSSL 6 a otra función y el Amiga se estrella (SSL_want, en la tarea de la red: lo contó
Ferrán García). Necesita los dos SDK de AmiSSL (tools/get_amissl.sh)."""
import os
import subprocess
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools"))

import amissl_doble                                                # noqa: E402

FALTA = [str(s) for s in (amissl_doble.SDK5, amissl_doble.SDK6) if not (s / "fd" / "amissl_lib.fd").is_file()]
if not os.path.exists(amissl_doble.GCC):
    FALTA.append(amissl_doble.GCC)


@unittest.skipIf(FALTA, "falta " + ", ".join(FALTA))
class AmisslDoble(unittest.TestCase):
    def test_al_dia(self):
        r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "amissl_doble.py"), "--comprobar"],
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)

    def test_la_de_la_tarea_de_la_red(self):
        self.assertIn("SSL_want", amissl_doble.usadas())


if __name__ == "__main__":
    unittest.main()
