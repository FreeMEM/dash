"""TLS en Windows (HOST_TLS_HEAD de compiler/codegen.py y runtime/anfitrion/win32.c): lo que OpenSSL no verifica se lo
pregunta a Windows, y su respuesta vale para esa conexión y ninguna otra. Con wine: la raíz de prueba en el almacén ROOT
y la intermedia en el de CA, que solo mira Windows, y servidores que mandan su certificado sin la intermedia (lo que le
falta a un Windows recién instalado con github.com). Lo vio la sesión de funciones de Tachyon."""
import contextlib
import glob
import os
import shutil
import ssl
import socket
import subprocess
import sys
import tempfile
import threading
import unittest

ROOT = os.environ.get("DASH_RAIZ") or os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import anfitrion  # noqa: E402
import temporales  # noqa: E402

temporales.preparar()      # (su carpeta de wine, 380 MB: que no quede si se corta)

# (nombre del caso, certificado, nombre que se pide, si tiene que entrar; None: da igual)
CASOS = [
    ("CA de mentira antes de nada", "falso", "banco.ejemplo", False),
    ("sin_intermedia", "bueno", "localhost", True),
    ("autofirmado tras un si", "auto", "localhost", False),
    ("otra vez el bueno", "bueno", "localhost", True),
    ("de otra web", "otra", "localhost", False),
    ("por la direccion IP", "bueno", "127.0.0.1", False),
    ("cadena con CA de mentira", "trampa", "malo.ejemplo", None),
    ("firmado por la CA de mentira", "falso", "banco.ejemplo", False),
    ("autofirmado al final", "auto", "localhost", False),
]
PROG = """func probar(nombre: String, puerto: Int, quien: String)
    s = net_connect("127.0.0.1", puerto, 5000)
    t = tls_connect(s, quien)
    if t >= 0
        Print nombre + ": entra"
        tls_close(t)
    else
        Print nombre + ": no (" + net_error() + ")"
    end
    net_close(s)
end

Main
{casos}end
"""
ALMACEN = r"""
#include <windows.h>
#include <wincrypt.h>
#include <stdio.h>
int main(int n, char **v) {   /* almacen ROOT|CA fichero.der */
    static unsigned char b[9000];
    FILE *f = fopen(v[2], "rb");
    int k = (int)fread(b, 1, sizeof b, f);
    HCERTSTORE h = CertOpenStore(CERT_STORE_PROV_SYSTEM_A, 0, 0, CERT_SYSTEM_STORE_CURRENT_USER, v[1]);
    return h && CertAddEncodedCertificateToStore(h, X509_ASN_ENCODING, b, k, CERT_STORE_ADD_ALWAYS, NULL) && CertCloseStore(h, 0) ? 0 : 1;
}
"""


def clang():
    try:
        return anfitrion.compilador("windows") if hasattr(anfitrion, "compilador") else anfitrion.mingw()
    except (FileNotFoundError, AttributeError):
        c = sorted(glob.glob(os.path.expanduser("~/.local/opt/toolchains/llvm-mingw-*/bin/x86_64-w64-mingw32-clang")))
        return c[-1] if c else None


@unittest.skipUnless(shutil.which("wine") and shutil.which("openssl") and clang() and anfitrion.openssl_mingw(),
                     "sin wine, openssl, llvm-mingw u OpenSSL para mingw")
class TlsWindows(unittest.TestCase):
    def ssl(self, *a):
        r = subprocess.run(["openssl", *a], cwd=self.d, capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)

    def cert(self, nombre, sujeto, firma=None, ca=False, san=None, pub=None):
        """nombre.crt y nombre.key; firma: quién lo firma (None: él mismo); pub: con la clave pública de otro"""
        d = self.d
        with open(os.path.join(d, nombre + ".ext"), "w") as f:
            f.write(f"basicConstraints=critical,CA:{'TRUE' if ca else 'FALSE'}\n" +
                    ("keyUsage=critical,keyCertSign,cRLSign\n" if ca else "extendedKeyUsage=serverAuth\n") +
                    (f"subjectAltName=DNS:{san}\n" if san else ""))
        self.ssl("genpkey", "-algorithm", "RSA", "-pkeyopt", "rsa_keygen_bits:2048", "-out", nombre + ".key")
        self.ssl("req", "-new", "-key", nombre + ".key", "-subj", "/CN=" + sujeto, "-out", nombre + ".csr")
        con = ["-CA", firma + ".crt", "-CAkey", firma + ".key", "-CAcreateserial"] if firma else ["-signkey", nombre + ".key"]
        if pub:
            self.ssl("pkey", "-in", pub + ".key", "-pubout", "-out", pub + ".pub")
            con += ["-force_pubkey", pub + ".pub"]
        self.ssl("x509", "-req", "-in", nombre + ".csr", *con, "-days", "30", "-extfile", nombre + ".ext", "-out", nombre + ".crt")

    def servidor(self, cadena, clave):
        with open(os.path.join(self.d, "c.pem"), "w") as f:
            for c in cadena:
                with open(os.path.join(self.d, c + ".crt")) as g:
                    f.write(g.read())
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.load_cert_chain(os.path.join(self.d, "c.pem"), os.path.join(self.d, clave + ".key"))
        s = socket.create_server(("127.0.0.1", 0))
        self.addCleanup(s.close)

        def atiende():
            while True:
                try:
                    c, _ = s.accept()
                except OSError:
                    return
                try:
                    c.settimeout(5)
                    with ctx.wrap_socket(c, server_side=True) as t:
                        t.recv(1)
                except OSError:
                    pass
        threading.Thread(target=atiende, daemon=True).start()
        return s.getsockname()[1]

    def test_cada_conexion_lo_suyo(self):
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as d, contextlib.ExitStack() as al_salir:
            self.d = d
            self.cert("raiz", "Raiz de prueba", ca=True)
            self.cert("inter", "Intermedia de prueba", "raiz", ca=True)
            self.cert("bueno", "localhost", "inter", san="localhost")
            self.cert("auto", "localhost", san="localhost")
            self.cert("otra", "otra.ejemplo", "inter", san="otra.ejemplo")
            # la trampa: un certificado bueno de malo.ejemplo, y por encima una cadena inventada hasta una CA del atacante
            self.cert("trampa", "malo.ejemplo", "inter", san="malo.ejemplo")
            self.cert("f4", "CA inventada 4", ca=True)
            self.cert("f3", "CA inventada 3", "f4", ca=True)
            self.cert("f2", "CA inventada 2", "f3", ca=True)
            self.cert("f1", "Intermedia de prueba", "f2", ca=True, pub="inter")
            self.cert("falso", "banco.ejemplo", "f2", san="banco.ejemplo")
            p = {"bueno": self.servidor(["bueno"], "bueno"), "auto": self.servidor(["auto"], "auto"),
                 "otra": self.servidor(["otra"], "otra"), "trampa": self.servidor(["trampa", "f1", "f2", "f3"], "trampa"),
                 "falso": self.servidor(["falso", "f2"], "falso")}
            env = dict(os.environ, WINEPREFIX=os.path.join(d, "wine"), WINEDEBUG="-all", WINEDLLOVERRIDES="mscoree,mshtml=")
            env.pop("DISPLAY", None)
            env.pop("WAYLAND_DISPLAY", None)
            # (antes de borrar la carpeta, que es la suya)
            al_salir.callback(subprocess.run, ["wineserver", "-k"], env=env, capture_output=True)
            with open(os.path.join(d, "almacen.c"), "w") as f:
                f.write(ALMACEN)
            subprocess.run([clang(), "almacen.c", "-o", "almacen.exe", "-lcrypt32"], cwd=d, check=True)
            for almacen, c in (("ROOT", "raiz"), ("CA", "inter")):
                self.ssl("x509", "-in", c + ".crt", "-outform", "DER", "-out", c + ".der")
                r = subprocess.run(["wine", "almacen.exe", almacen, c + ".der"], cwd=d, env=env, capture_output=True, timeout=120)
                self.assertEqual(r.returncode, 0, r.stderr)
            with open(os.path.join(d, "p.dash"), "w", encoding="utf-8") as f:
                f.write(PROG.replace("{casos}", "".join(f'    probar("{n}", {p[c]}, "{h}")\n' for n, c, h, _ in CASOS)))
            for camino in ([], ["--gcc"]):
                r = subprocess.run([sys.executable, os.path.join(ROOT, "dash"), "--windows", *camino, "p.dash", "-o", "p.exe"],
                                   cwd=d, capture_output=True, text=True)
                self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
                r = subprocess.run(["wine", "p.exe"], cwd=d, env=env, capture_output=True, text=True, timeout=120)
                if os.environ.get("DASH_VER"):
                    print(camino, r.stdout)
                sale = dict(x.split(": ", 1) for x in r.stdout.splitlines() if ": " in x)
                for n, _, _, entra in CASOS:
                    with self.subTest(camino=camino, caso=n):
                        self.assertIn(n, sale, r.stdout + r.stderr)
                        if entra is not None:
                            self.assertEqual(sale[n] == "entra", entra, r.stdout)


if __name__ == "__main__":
    unittest.main()
