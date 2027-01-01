"""locale_language() y locale_date_order() en Windows (runtime/anfitrion/win32.c), con Wine: el idioma es el que el usuario
tiene puesto en Windows, y el orden de la fecha, el de su formato regional. Pueden ser distintos (lo contó la sesión de
Tachyon: un Windows en español con formato de Estados Unidos sacaba los programas en inglés)."""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import anfitrion  # noqa: E402
PROGRAMA = 'Main\n    Print locale_language() + " " + locale_date_order()\nend\n'


def locales():
    r = subprocess.run(["locale", "-a"], capture_output=True, text=True)
    return {x.lower() for x in r.stdout.split()}


def clang():
    try:
        return anfitrion.cc("windows")
    except (Exception, SystemExit):
        return None


@unittest.skipUnless(shutil.which("wine") and clang(), "sin wine o sin llvm-mingw")
@unittest.skipUnless({"es_es.utf8", "en_us.utf8"} <= locales(), "sin los locales es_ES y en_US")
class IdiomaWindows(unittest.TestCase):
    def test_idioma_y_formato(self):
        with tempfile.TemporaryDirectory() as d:
            p, exe = os.path.join(d, "i.dash"), os.path.join(d, "i.exe")
            with open(p, "w", encoding="utf-8") as f:
                f.write(PROGRAMA)
            r = subprocess.run([os.path.join(ROOT, "dash"), "--windows", p, "-o", exe], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            # (con su propio Wine: el formato regional lo guarda en su registro, y otra prueba a la vez lo cambiaría)
            propio = dict(WINEPREFIX=os.path.join(d, "wine"), WINEDEBUG="-all", WINEDLLOVERRIDES="mscoree,mshtml=")
            try:
                for idioma, formato, sale in (("es_ES", "en_US", "español MDY"), ("en_US", "es_ES", "english DMY")):
                    env = {k: v for k, v in os.environ.items() if k not in ("LC_ALL", "LANGUAGE", "DISPLAY", "WAYLAND_DISPLAY")}
                    env.update(propio, LANG=formato + ".UTF-8", LC_MESSAGES=idioma + ".UTF-8")
                    r = subprocess.run(["wine", exe], capture_output=True, env=env, timeout=120)
                    self.assertEqual(r.stdout.decode("utf-8", "replace").strip(), sale, f"{idioma} con formato {formato}")
            finally:
                # (antes de borrar la carpeta, que es la suya)
                subprocess.run(["wineserver", "-k"], env=dict(os.environ, **propio), capture_output=True)


if __name__ == "__main__":
    unittest.main()
