"""./dash --linux (Dash 3.0, docs/DASH3_LOOP.md): un programa de consola para Linux ARM64 por los dos caminos (directo
y --gcc), ejecutado con qemu-aarch64; y los sistemas que aún no están hechos dan un error claro."""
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
    def build_run(self, extra):
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = os.path.join(tmp, "hola.dash"), os.path.join(tmp, "hola")
            with open(src, "w") as f:
                f.write(PROG)
            r = subprocess.run([*DASH, "--linux", *extra, src, "-o", exe], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            with open(exe, "rb") as f:
                head = f.read(20)
            self.assertEqual(head[:4], b"\x7fELF")
            self.assertEqual(int.from_bytes(head[18:20], "little"), 183)          # EM_AARCH64
            r = subprocess.run(["qemu-aarch64", exe], capture_output=True, text=True, timeout=60)
            self.assertEqual((r.returncode, r.stdout), (0, "Hola desde Linux: 55\n"))

    @unittest.skipUnless(os.path.exists(os.path.join(ROOT, "dashc", "dashc-a64")), "falta make -C dashc dashc-a64")
    def test_directo(self):
        self.build_run([])

    def test_por_c(self):
        self.build_run(["--gcc", "--arm64"])


class Pendientes(unittest.TestCase):
    def test_sin_hacer(self):
        for extra in (["--windows"], ["--macos"], ["--linux", "--x64"]):
            r = subprocess.run([*DASH, *extra, "x.dash", "-o", "x"], capture_output=True, text=True)
            self.assertEqual(r.returncode, 1)
            self.assertIn("aún no está hecho", r.stderr)


if __name__ == "__main__":
    unittest.main()
