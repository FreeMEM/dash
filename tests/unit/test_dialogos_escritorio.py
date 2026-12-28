"""dialog_file, dialog_file_at y dialog_drawer en un escritorio (runtime/anfitrion/dialogos.c): daban "" sin enseñar
nada (lo encontró la sesión de Tachyon). En Linux, con un zenity o un kdialog falso en el PATH que apunta sus
argumentos; en Windows, el diálogo de verdad con wine en un Xvfb, con Intro y Esc de tools/windows/raton.c. Por los dos
caminos (directo y --gcc)."""
import os
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DASH = [sys.executable, os.path.join(ROOT, "dash")]
sys.path.insert(0, os.path.join(ROOT, "tools"))
import anfitrion  # noqa: E402
import temporales  # noqa: E402

temporales.preparar()      # (su carpeta de wine, 380 MB: que no quede si se corta)

# (el título lleva lo que una shell ejecutaría; el segundo, en Latin-1, como lo guarda un programa del Amiga)
PROG = """Main
    Print "guardar [" + dialog_file_at("Guardar 'señal' $(touch HECHO) `x`", "#?.(lha|zip)", true, "{dir}/años", "../año; x.zip") + "]"
    Print "abrir [" + dialog_file(utf8_to_latin1("Canción"), "", false) + "]"
    Print "cajon [" + dialog_drawer("--help", "{dir}/años") + "]"
    if file_save_dialog("Partes", "#?")
        Print "partes [" + file_get_path() + "] [" + file_get_name() + "] [" + file_fullpath() + "]"
    end
end
"""
# Un zenity o kdialog falso: apunta sus argumentos (uno por línea) y contesta lo que dice el fichero "respuesta"
FALSO = """#!/bin/sh
echo "== $(basename "$0")" >> "{dir}/args"
for a in "$@"; do printf '%s\\n' "$a" >> "{dir}/args"; done
cat "{dir}/respuesta"
exit $(cat "{dir}/codigo")
"""
DIRECTO = os.path.exists(os.path.join(ROOT, "dashc", "dashc-x64"))
CAMINOS = [["--gcc"]] + ([[]] if DIRECTO else [])


def compila(sistema, fuente, exe, extra):
    r = subprocess.run([*DASH, sistema, *extra, fuente, "-o", exe], capture_output=True, text=True)
    if r.returncode:
        raise AssertionError(r.stdout + r.stderr)


@unittest.skipUnless(platform.machine() == "x86_64" and shutil.which("clang"), "solo en un PC x86-64 con clang")
class Linux(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.dir = d = cls.tmp.name
        os.mkdir(os.path.join(d, "años"))
        with open(os.path.join(d, "p.dash"), "w", encoding="utf-8") as f:
            f.write(PROG.replace("{dir}", d))
        cls.exes = []
        for i, extra in enumerate(CAMINOS):
            exe = os.path.join(d, f"p{i}")
            compila("--linux", os.path.join(d, "p.dash"), exe, extra)
            cls.exes.append(exe)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def ejecuta(self, exe, falsos, respuesta="", codigo=0, **env):
        """(salida, errores, lo que recibió cada diálogo) con esos programas falsos y ninguno más en el PATH"""
        d = self.dir
        ruta = os.path.join(d, "bin")
        shutil.rmtree(ruta, ignore_errors=True)
        os.mkdir(ruta)
        for n in ("sh", "cat", "basename"):
            os.symlink(shutil.which(n), os.path.join(ruta, n))
        for n in falsos:
            with open(os.path.join(ruta, n), "w") as f:
                f.write(FALSO.replace("{dir}", d))
            os.chmod(os.path.join(ruta, n), 0o755)
        for n, t in (("respuesta", respuesta), ("codigo", str(codigo)), ("args", "")):
            with open(os.path.join(d, n), "w", encoding="utf-8") as f:
                f.write(t)
        env = {"PATH": ruta, "HOME": d, "TMPDIR": d, "DISPLAY": ":99", "LANG": "es_ES.UTF-8", **env}
        r = subprocess.run([exe], capture_output=True, text=True, timeout=60, cwd=d, env=env)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertFalse(os.path.exists(os.path.join(d, "HECHO")), "el título ha pasado por una shell")
        with open(os.path.join(d, "args"), encoding="utf-8") as f:
            args = [t.splitlines() for t in f.read().split("== ")[1:]]
        return r.stdout, r.stderr, args

    def test_zenity(self):
        d = self.dir
        elegido = d + "/años/mi canción.zip"
        for exe in self.exes:
            out, err, args = self.ejecuta(exe, ["zenity", "kdialog"], elegido + "\n")
            self.assertEqual(out.splitlines(), [f"guardar [{elegido}]", f"abrir [{elegido}]", f"cajon [{elegido}]",
                                                f"partes [{d}/años] [mi canción.zip] [{elegido}]"])
            self.assertEqual(err, "")
            self.assertEqual(args[0], ["zenity", "--file-selection", "--title=Guardar 'señal' $(touch HECHO) `x`",
                                       f"--filename={d}/años/.._año; x.zip", "--save", "--confirm-overwrite",
                                       "--file-filter=*.lha *.zip | *.[lL][hH][aA] *.[zZ][iI][pP]",
                                       "--file-filter=Todos los ficheros | *"])
            # (sin cajón: el del último fichero, como el requester del Amiga)
            self.assertEqual(args[1], ["zenity", "--file-selection", "--title=Canción", f"--filename={d}/años/"])
            self.assertEqual(args[2], ["zenity", "--file-selection", "--title=--help", f"--filename={d}/años/", "--directory"])

    def test_kdialog_en_kde(self):
        for exe in self.exes:
            out, _, args = self.ejecuta(exe, ["zenity", "kdialog"], "/x/y.zip\n", XDG_CURRENT_DESKTOP="KDE")
            self.assertIn("guardar [/x/y.zip]", out)
            self.assertEqual(args[0], ["kdialog", "--title=Guardar 'señal' $(touch HECHO) `x`", "--getsavefilename",
                                       f"{self.dir}/años/.._año; x.zip", "*.lha *.zip (*.lha *.zip *.LHA *.ZIP)",
                                       "Todos los ficheros (*)"])
            self.assertEqual(args[1][:3], ["kdialog", "--title=Canción", "--getopenfilename"])
            self.assertEqual(args[2], ["kdialog", "--title=--help", "--getexistingdirectory", f"{self.dir}/años/"])

    def test_cancelar(self):
        for exe in self.exes:
            out, err, args = self.ejecuta(exe, ["zenity", "kdialog"], codigo=1)
            self.assertEqual((out, err), ("guardar []\nabrir []\ncajon []\n", ""))
            self.assertEqual([a[0] for a in args], ["zenity"] * 4)       # (cancelado: no se abre el otro)

    def test_sin_dialogo_avisa(self):
        """Sin zenity ni kdialog, sin sesión gráfica o si fallan: un aviso, no un "" callado"""
        for exe in self.exes:
            out, err, _ = self.ejecuta(exe, [])
            self.assertEqual(out, "guardar []\nabrir []\ncajon []\n")
            self.assertEqual(err.count("falta zenity o kdialog"), 4)
            self.assertIn("zenity or kdialog is missing", self.ejecuta(exe, [], LANG="en_US.UTF-8")[1])
            self.assertIn("no hay una sesión gráfica", self.ejecuta(exe, ["zenity"], DISPLAY="")[1])
            _, err, args = self.ejecuta(exe, ["zenity", "kdialog"], codigo=255)
            self.assertIn("zenity o kdialog han fallado", err)
            self.assertEqual([a[0] for a in args[:2]], ["zenity", "kdialog"])


WIN = """Main
    Print "guardar [" + dialog_file_at("Guardar", "#?.zip", true, "Z:{dir}/años", "año.zip") + "]"
    Print "abrir [" + dialog_file_at("Abrir", "#?.(lha|zip)", false, "Z:{dir}/años", "señal.zip") + "]"
    Print "cancelar [" + dialog_file_at("Cancelar", "", false, "Z:{dir}/años", "") + "]"
    Print "cajon [" + dialog_drawer("Un cajon", "Z:{dir}/años") + "]"
end
"""


@unittest.skipUnless(anfitrion.mingw() and shutil.which("wine") and shutil.which("Xvfb"), "falta llvm-mingw, wine o Xvfb")
class Windows(unittest.TestCase):
    def test_dialogo(self):
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as d:
            os.mkdir(os.path.join(d, "años"))
            open(os.path.join(d, "años", "señal.zip"), "w").close()
            with open(os.path.join(d, "p.dash"), "w", encoding="utf-8") as f:
                f.write(WIN.replace("{dir}", d))
            r, w = os.pipe()
            xvfb = subprocess.Popen(["Xvfb", "-displayfd", str(w), "-screen", "0", "1024x768x24", "-nolisten", "tcp"],
                                    pass_fds=(w,), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            os.close(w)
            with os.fdopen(r) as f:
                pantalla = ":" + f.readline().strip()
            env = {k: v for k, v in os.environ.items() if k not in ("WAYLAND_DISPLAY",)}
            env.update(DISPLAY=pantalla, WINEPREFIX=os.path.join(d, "wine"), WINEDEBUG="-all", LC_ALL="C.UTF-8",
                       WINEDLLOVERRIDES="mscoree,mshtml=")
            try:
                subprocess.run(["wineboot", "-i"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120)
                for i, extra in enumerate(CAMINOS):
                    exe = os.path.join(d, f"p{i}.exe")
                    compila("--windows", os.path.join(d, "p.dash"), exe, extra)
                    p = subprocess.Popen(["wine", exe], env=env, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
                    try:
                        for titulo, tecla in (("Guardar", 13), ("Abrir", 13), ("Cancelar", 27), ("Un cajon", 27)):
                            for _ in range(5):       # (raton.exe da 2 si en 5 s no ve la ventana)
                                q = subprocess.run(["wine", str(anfitrion.raton_exe()), "v", titulo, "w", "700",
                                                    "k", str(tecla)], env=env, stdout=subprocess.DEVNULL,
                                                   stderr=subprocess.DEVNULL, timeout=60)
                                if q.returncode != 2:
                                    break
                            self.assertEqual(q.returncode, 0, f"no sale el diálogo {titulo!r}")
                        out = p.communicate(timeout=20)[0].decode("utf-8").replace("\r\n", "\n")
                    finally:
                        p.kill()
                    self.assertEqual(out.splitlines(), [f"guardar [Z:{d}/años/año.zip]", f"abrir [Z:{d}/años/señal.zip]",
                                                        "cancelar []", "cajon []"])
            finally:
                subprocess.run(["wineserver", "-k"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                xvfb.terminate()
                xvfb.wait()


if __name__ == "__main__":
    unittest.main()
