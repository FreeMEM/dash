#!/usr/bin/env python3
"""dash --preparar: baja lo que un destino necesita y no viene en el paquete de Dash (docs/RELEASE3_LOOP.md).

    dash --preparar windows        llvm-mingw (el compilador y el enlazador para Windows) en terceros/llvm-mingw
    dash --preparar linux-arm64    las bibliotecas de Linux ARM64 (tools/sysroot_linux.py), para compilar desde un PC

Cada descarga se comprueba con su SHA-256 antes de usarla."""
import hashlib
import platform
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
TERCEROS = REPO / "terceros"

LLVM_MINGW = "20261202"
# (el paquete de llvm-mingw para el procesador de este Linux; SHA-256 de los de su release en GitHub)
LLVM_MINGW_LINUX = {
    "x86_64": ("ubuntu-22.04-x86_64", "a6e2251b0e80035795726afe6b8f5be7c095826ff28434188ce18c4b82f0802b"),
    "aarch64": ("ubuntu-22.04-aarch64", "b2cf20bc5e8ca2a1c9a15b4d060ab8de51cde47df4c98dd3eb4e7fab755bf4b7"),
}


def bajar(url, destino, sha256):
    """Baja url a destino (si no está ya) y comprueba su SHA-256; si no cuadra, lo borra y para"""
    destino.parent.mkdir(parents=True, exist_ok=True)
    if not destino.exists():
        print(f"bajando {url}")
        parte = destino.with_suffix(destino.suffix + ".parte")
        with urllib.request.urlopen(url) as r, open(parte, "wb") as f:
            shutil.copyfileobj(r, f)
        parte.replace(destino)
    h = hashlib.sha256()
    with open(destino, "rb") as f:
        for trozo in iter(lambda: f.read(1 << 20), b""):
            h.update(trozo)
    if h.hexdigest() != sha256:
        destino.unlink()
        sys.exit(f"dash --preparar: {destino.name} no es el que debe (SHA-256 distinto); borrado, prueba otra vez")


def windows():
    maq = platform.machine()
    if maq not in LLVM_MINGW_LINUX:
        sys.exit(f"dash --preparar windows: no hay llvm-mingw para este procesador ({maq})")
    final = TERCEROS / "llvm-mingw"
    if (final / "bin" / "x86_64-w64-mingw32-clang").exists():
        print(f"llvm-mingw ya está en {final}")
        return 0
    sufijo, sha = LLVM_MINGW_LINUX[maq]
    nombre = f"llvm-mingw-{LLVM_MINGW}-ucrt-{sufijo}.tar.xz"
    tar = TERCEROS / "dl" / nombre
    bajar(f"https://github.com/mstorsjo/llvm-mingw/releases/download/{LLVM_MINGW}/{nombre}", tar, sha)
    print("descomprimiendo llvm-mingw (unos 600 MB)")
    with tempfile.TemporaryDirectory(dir=TERCEROS) as tmp, tarfile.open(tar) as t:
        t.extractall(tmp, filter="tar")
        (Path(tmp) / nombre[:-len(".tar.xz")]).rename(final)
    tar.unlink()
    print(f"listo: dash --windows usa {final}")
    return 0


def linux_arm64():
    return subprocess.call([sys.executable, str(REPO / "tools" / "sysroot_linux.py")])


def main(args):
    que = args[0] if args else ""
    if que == "windows":
        return windows()
    if que == "linux-arm64":
        return linux_arm64()
    print(__doc__.strip())
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
