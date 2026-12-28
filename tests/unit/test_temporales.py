"""tools/temporales.py: la carpeta temporal de una tanda se borra al acabar, al pararla y, si murió de golpe, en la siguiente.

    python3 -m unittest tests/unit/test_temporales.py      (tests/run_tests.py lo corre también)"""
import os
import signal
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent.parent
DENTRO = f"""import os, subprocess, sys, tempfile, time
sys.path.insert(0, {str(RAIZ / 'tools')!r})
import temporales
temporales.preparar()
d = tempfile.mkdtemp()
open(os.path.join(d, "resto"), "w").write("x")
"""


def como_en_la_terminal():
    """Lo lanzado en segundo plano o con nohup hereda SIGINT o SIGHUP sin efecto, y aquí se prueban las dos"""
    for s in (signal.SIGINT, signal.SIGHUP):
        signal.signal(s, signal.SIG_DFL)


@unittest.skipIf(os.name == "nt", "en Windows no cambia nada")
class Temporales(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.tmp = Path(t.name)
        self.cajon = self.tmp / f"dash-tmp-{os.getuid()}"
        self.env = {k: v for k, v in os.environ.items() if k != "DASH_TEMPORAL"}
        self.env["TMPDIR"] = t.name

    def lanza(self, fin):
        p = subprocess.Popen([sys.executable, "-c", DENTRO + fin], env=self.env, stdout=subprocess.PIPE,
                             stderr=subprocess.DEVNULL, text=True, preexec_fn=como_en_la_terminal)
        self.addCleanup(p.stdout.close)
        return p

    def viva(self):
        """Una tanda en marcha, ya con su carpeta"""
        p = self.lanza("print(d, flush=True)\ntime.sleep(60)")
        self.addCleanup(p.wait)
        self.addCleanup(p.kill)
        d = p.stdout.readline().strip()
        self.assertTrue(os.path.isfile(os.path.join(d, "resto")), d)
        self.assertEqual(Path(d).parent.parent, self.cajon)
        return p

    def quedan(self):
        return [x.name for x in self.cajon.iterdir()]

    def test_al_acabar(self):
        for fin, rc in (("", 0), ("sys.exit(3)", 3), ("raise ValueError", 1)):
            p = subprocess.run([sys.executable, "-c", DENTRO + fin], env=self.env, stderr=subprocess.DEVNULL)
            self.assertEqual((p.returncode, self.quedan()), (rc, []), fin)

    def test_al_pararla(self):
        for s in (signal.SIGTERM, signal.SIGHUP, signal.SIGINT):
            p = self.viva()
            p.send_signal(s)
            self.assertEqual(p.wait(10), -s)
            self.assertEqual(self.quedan(), [], s)

    def test_de_golpe_y_la_siguiente(self):
        muerta, otra = self.viva(), self.viva()
        muerta.kill()
        muerta.wait()
        self.assertEqual(len(self.quedan()), 2)
        self.assertEqual(self.lanza("").wait(), 0)
        self.assertEqual(len(self.quedan()), 1)         # (la que sigue viva, no la toca)
        self.assertIsNone(otra.poll())
        self.assertTrue((self.cajon / self.quedan()[0] / "cerrojo").exists())

    def test_uno_dentro_de_otro(self):
        fin = (f"r = subprocess.run([sys.executable, '-c', {DENTRO + 'print(d)'!r}], capture_output=True, text=True)\n"
               "print(os.path.dirname(d) == os.path.dirname(r.stdout.strip()), os.path.exists(r.stdout.strip()))")
        p = self.lanza(fin)
        self.assertEqual(p.stdout.read().strip(), "True True")      # (la borra el de fuera)
        p.wait()
        self.assertEqual(self.quedan(), [])

    def test_en_otro_sitio(self):
        otro = self.tmp / "otro"
        (otro / "de_antes").mkdir(parents=True)
        fin = f"c = temporales.carpeta({str(otro)!r})\nprint(c, flush=True)\ntime.sleep(60)"
        for s in (signal.SIGTERM, signal.SIGKILL):
            p = self.lanza(fin)
            c = Path(p.stdout.readline().strip())
            self.assertTrue(c.is_dir() and c.parent == otro, c)
            p.send_signal(s)
            p.wait()
            self.assertEqual(c.exists(), s == signal.SIGKILL)
        p = self.lanza(f"temporales.carpeta({str(otro)!r})")
        p.wait()
        self.assertEqual([x.name for x in otro.iterdir()], ["de_antes"])       # (lo que no es suyo no se toca)

    def test_a_medias(self):
        self.cajon.mkdir(0o700)
        vieja, nueva = self.cajon / "nueva-vieja", self.cajon / "nueva-nueva"
        vieja.mkdir()
        nueva.mkdir()
        hace = time.time() - 7200
        os.utime(vieja, (hace, hace))
        self.lanza("").wait()
        self.assertEqual(self.quedan(), ["nueva-nueva"])

    def test_cajon_de_otro(self):
        fuera = self.tmp / "fuera"
        fuera.mkdir()
        self.cajon.symlink_to(fuera)
        p = self.lanza("print(d)")
        self.assertEqual(Path(p.stdout.read().strip()).parent, self.tmp)     # (sin la carpeta de la tanda, como antes)
        p.wait()
        self.assertEqual(list(fuera.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
