"""./dash --linux con OpenSSL y SDL3 dentro (tools/estaticas_linux.py; lo pidió jefe-dash el 2026-12-08 para los
paquetes de Linux de Tachyon): un programa con TLS y ventanas, por los dos caminos, no pide libssl, libcrypto ni
libSDL3 al sistema, y de la glibc nada posterior a GLIBC_MIN (Ubuntu 22.04, Debian 12, Raspberry Pi OS). La primera
vez compila OpenSSL y SDL3 de sus fuentes (unos minutos)."""
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import anfitrion  # noqa: E402

DASH = [sys.executable, os.path.join(ROOT, "dash")]
PROG = """Main
    tls_trust("00")
    gfx_pen(1)
    Print "ok"
end
"""
TOOLS = all(shutil.which(t) for t in ("clang", "ld.lld", "llvm-readelf", "cmake", "ninja", "perl"))


@unittest.skipUnless(TOOLS and platform.machine() == "x86_64", "solo en un PC x86-64 con clang, lld, cmake, ninja y perl")
class Estaticas(unittest.TestCase):
    def comprobar(self, extra):
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = os.path.join(tmp, "p.dash"), os.path.join(tmp, "p")
            with open(src, "w") as f:
                f.write(PROG)
            env = {k: v for k, v in os.environ.items() if k != "DASH_LINUX_SISTEMA"}
            r = subprocess.run([*DASH, "--linux", *extra, src, "-o", exe], capture_output=True, text=True, env=env)
            self.assertEqual(r.returncode, 0, r.stderr)
            d = subprocess.run(["llvm-readelf", "-d", "--dyn-syms", "-V", exe], capture_output=True, text=True).stdout
            pide = re.findall(r"\(NEEDED\)\s+Shared library: \[([^\]]+)\]", d)
            self.assertTrue(pide, d[:2000])
            for lib in pide:
                self.assertFalse(lib.startswith(("libssl", "libcrypto", "libSDL3")), pide)
            # (SSL y SDL de verdad dentro: lo que el programa usa de ellas)
            syms = subprocess.run(["llvm-nm", exe], capture_output=True, text=True).stdout
            self.assertIn("SSL_CTX_new", syms)
            self.assertIn("SDL_CreateWindow", syms)
            versiones = {tuple(map(int, v.split("."))) for v in re.findall(r"GLIBC_(\d+\.\d+(?:\.\d+)?)", d)}
            self.assertLessEqual(max(versiones), anfitrion.GLIBC_MIN, sorted(versiones)[-3:])

    @unittest.skipUnless(os.path.exists(os.path.join(ROOT, "dashc", "dashc-x64")), "falta make -C dashc dashc-x64")
    def test_directo(self):
        self.comprobar(["--x64"])

    def test_por_c(self):
        self.comprobar(["--gcc", "--x64"])

    def test_consola_sin_sdl3(self):
        """Un programa de consola no pide SDL3 al enlazar: font_from_ttf (fontweb.a, siempre en el enlace del directo)
        no lleva SDL3 en .deplibs, que en un Linux sin SDL3 paraba el enlace (lo vio dash3-release en Debian 12)"""
        lib = anfitrion.library("fontweb", "linux", "x64")
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run(["llvm-ar", "x", str(lib)], cwd=tmp, check=True)
            for o in os.listdir(tmp):
                r = subprocess.run(["llvm-readelf", "-p", ".deplibs", o], cwd=tmp, capture_output=True, text=True)
                self.assertNotIn("SDL3", r.stdout, o)

    def test_terceros_del_paquete(self):
        """En un Dash de paquete (PAQUETE en la raíz), las estáticas salen de terceros/linux-<cpu>"""
        with tempfile.TemporaryDirectory() as tmp:
            raiz = anfitrion.REPO
            try:
                anfitrion.REPO = anfitrion.Path(tmp)
                open(os.path.join(tmp, "PAQUETE"), "w").close()
                t = os.path.join(tmp, "terceros", "linux-x64")
                for n in ("openssl", "sdl3"):
                    os.makedirs(os.path.join(t, n, "lib"))
                self.assertEqual(str(anfitrion.estaticas_dir("x64")), t)
                self.assertIn(f"-L{t}/openssl/lib", anfitrion.estaticas("linux", "x64", ssl=True))
            finally:
                anfitrion.REPO = raiz


if __name__ == "__main__":
    unittest.main()
