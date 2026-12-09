"""./dash --linux (Dash 3.0, docs/DASH3_LOOP.md): un programa de consola para Linux ARM64 por los dos caminos (directo
y --gcc), ejecutado con qemu-aarch64, y para x86-64 por los dos caminos con la libc del PC; --windows --gcc, un .exe
(PE de x86-64) por los dos caminos, que se ejecuta con wine si lo hay (aquí o en $DASH_WINE_HOST) o en un Windows
por ssh ($DASH_WINDOWS_SSH); y lo que aún no está hecho da un error claro."""
import platform
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DASH = [sys.executable, os.path.join(ROOT, "dash")]
PROG = """Main
    n = 0
    for i in (1..10)
        n = n + i
    end
    Print "Hola desde Linux: " + n
end
"""
TOOLS = all(shutil.which(t) for t in ("clang", "ld.lld", "qemu-aarch64"))


@unittest.skipUnless(TOOLS, "faltan clang, ld.lld o qemu-aarch64")
class Linux(unittest.TestCase):
    def build_run(self, extra, machine=183, run=("qemu-aarch64",)):
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = os.path.join(tmp, "hola.dash"), os.path.join(tmp, "hola")
            with open(src, "w") as f:
                f.write(PROG)
            r = subprocess.run([*DASH, "--linux", *extra, src, "-o", exe], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            with open(exe, "rb") as f:
                head = f.read(20)
            self.assertEqual(head[:4], b"\x7fELF")
            self.assertEqual(int.from_bytes(head[18:20], "little"), machine)      # EM_AARCH64, EM_X86_64
            env = dict(os.environ)
            if machine == 183:      # (con las bibliotecas de tools/sysroot_linux.py, ARM64 es dinámico: E12d)
                try:
                    env["QEMU_LD_PREFIX"] = str(anfitrion.sysroot("linux", "arm64") or "/")
                except FileNotFoundError:
                    pass            # (sin ellas, el ELF estático de antes)
            r = subprocess.run([*run, exe], capture_output=True, text=True, timeout=60, env=env)
            self.assertEqual((r.returncode, r.stdout), (0, "Hola desde Linux: 55\n"))

    @unittest.skipUnless(os.path.exists(os.path.join(ROOT, "dashc", "dashc-a64")), "falta make -C dashc dashc-a64")
    def test_directo(self):
        self.build_run(["--arm64"])

    def test_por_c(self):
        self.build_run(["--gcc", "--arm64"])

    @unittest.skipUnless(platform.machine() == "x86_64" and os.path.exists(os.path.join(ROOT, "dashc", "dashc-x64")),
                         "solo en un PC x86-64, con make -C dashc dashc-x64")
    def test_x64_directo(self):
        self.build_run(["--x64"], machine=62, run=())

    @unittest.skipUnless(platform.machine() == "x86_64", "solo en un PC x86-64")
    def test_x64_por_c(self):
        self.build_run(["--x64", "--gcc"], machine=62, run=())


sys.path.insert(0, os.path.join(ROOT, "tools"))
import anfitrion  # noqa: E402


@unittest.skipUnless(anfitrion.mingw(), "falta llvm-mingw (x86_64-w64-mingw32-clang o DASH_MINGW)")
class Windows(unittest.TestCase):
    def test_por_c(self):
        self.build_run(["--gcc"])

    @unittest.skipUnless(os.path.exists(os.path.join(ROOT, "dashc", "dashc-x64")), "falta make -C dashc dashc-x64")
    def test_directo(self):
        self.build_run([])

    def build_run(self, extra):
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = os.path.join(tmp, "hola.dash"), os.path.join(tmp, "hola")
            with open(src, "w") as f:
                f.write(PROG)
            r = subprocess.run([*DASH, "--windows", *extra, src, "-o", exe], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            with open(exe + ".exe", "rb") as f:       # (le pone .exe)
                head = f.read(0x200)
            pe = int.from_bytes(head[0x3C:0x40], "little")
            self.assertEqual((head[:2], head[pe:pe + 4]), (b"MZ", b"PE\0\0"))
            self.assertEqual(int.from_bytes(head[pe + 4:pe + 6], "little"), 0x8664)      # IMAGE_FILE_MACHINE_AMD64
            if shutil.which("wine") or os.environ.get("DASH_WINE_HOST") or os.environ.get("DASH_WINDOWS_SSH"):
                rc, out, err = anfitrion.run(exe + ".exe", timeout=60)
                self.assertEqual((rc, out), (0, "Hola desde Linux: 55\n"), err)


SONIDO = """Main
    tone_play(0, 440, 32, 10)
    Print "suena"
end
"""


@unittest.skipUnless(anfitrion.mingw(), "falta llvm-mingw (x86_64-w64-mingw32-clang o DASH_MINGW)")
class WindowsSubsistema(unittest.TestCase):
    """Un .exe con ventanas o gráficos es un programa de ventanas (subsistema 2: con doble clic no abre también una
    consola); uno de consola o que solo suena, de consola (3), por los dos caminos"""

    def subsistema(self, texto, extra):
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = os.path.join(tmp, "p.dash"), os.path.join(tmp, "p.exe")
            with open(src, "w") as f:
                f.write(texto)
            r = subprocess.run([*DASH, "--windows", *extra, src, "-o", exe], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            with open(exe, "rb") as f:
                d = f.read(0x400)
            pe = int.from_bytes(d[0x3C:0x40], "little")
            return int.from_bytes(d[pe + 24 + 68:pe + 24 + 70], "little")      # (OptionalHeader.Subsystem)

    def comprobar(self, extra):
        with open(os.path.join(ROOT, "tests", "dashos", "test_anfitrion_ventana.dash"), encoding="utf-8") as f:
            ventana = f.read()
        self.assertEqual(self.subsistema(PROG, extra), 3)
        self.assertEqual(self.subsistema(SONIDO, extra), 3)
        self.assertEqual(self.subsistema(ventana, extra), 2)

    def test_por_c(self):
        self.comprobar(["--gcc"])

    @unittest.skipUnless(os.path.exists(os.path.join(ROOT, "dashc", "dashc-x64")), "falta make -C dashc dashc-x64")
    def test_directo(self):
        self.comprobar([])


class Pendientes(unittest.TestCase):
    def test_sin_hacer(self):
        r = subprocess.run([*DASH, "--macos", "x.dash", "-o", "x"], capture_output=True, text=True)
        self.assertEqual(r.returncode, 1)
        self.assertIn("aún no está hecho", r.stderr)


if __name__ == "__main__":
    unittest.main()
