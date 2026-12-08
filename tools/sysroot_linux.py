#!/usr/bin/env python3
"""Las bibliotecas de Linux ARM64 para compilar desde un PC x86-64 (Dash 3.0, E12d): glibc, SDL3 y OpenSSL de Arch
Linux ARM, con su firma comprobada, en ~/.cache/dash-anfitrion/linux-arm64 (o $DASH_SYSROOT_ARM64). Lo usa
tools/anfitrion.py con clang --target=aarch64-unknown-linux-gnu --sysroot; en un ARM de verdad no hace falta.

    python3 tools/sysroot_linux.py

La firma se comprueba con el anillo de claves de Arch Linux ARM: $DASH_ARCHARM_KEYRING (archlinuxarm.gpg, del paquete
archlinuxarm-keyring) o el de la caja Linux de DashOS (~/.cache/dashos-caja-linux/arch/claves)."""
import hashlib
import io
import os
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
from pathlib import Path

ESPEJO = "http://mirror.archlinuxarm.org/aarch64"      # (sin https: su certificado no casa; vale la firma)
# (gcc solo por crtbegin.o y libgcc.a: sus ficheros de usr/lib/gcc/, sin los programas, cc1...)
PAQUETES = {"core": ["glibc", "linux-api-headers", "gcc", "libgcc", "openssl", "zlib", "brotli", "zstd", "dbus",
                     "systemd-libs", "libffi", "expat"],
            "extra": ["sdl3",
                      # (solo por sus cabeceras y su .pc: SDL3 estático, tools/estaticas_linux.py, compila sus partes
                      # de X11, Wayland, ALSA, PulseAudio, PipeWire, OpenGL y KMSDRM, que cargan esas librerías con
                      # dlopen en la máquina donde se ejecuta)
                      "libx11", "xorgproto", "libxext", "libxcursor", "libxi", "libxfixes", "libxrandr", "libxrender",
                      "libxss", "libxtst", "libxcb", "libxau", "libxdmcp", "libxkbcommon", "wayland",
                      "wayland-protocols", "libdecor", "alsa-lib", "libpulse", "pipewire", "libpipewire", "libglvnd", "mesa",
                      "libdrm"]}
SOLO = {"gcc": ("usr/lib/gcc/",)}


def extraer(t, destino, members=None, filtro="tar"):
    """t.extractall con el filtro de tarfile; Python 3.10 y 3.11.2 (Ubuntu 22.04, Debian 12) no lo tienen, y ahí va
    sin él (lo bajado ya se comprobó por su SHA-256 o su firma)"""
    try:
        t.extractall(destino, members=members, filter=filtro)
    except TypeError:
        t.extractall(destino, members=members)
ANILLO = [os.environ.get("DASH_ARCHARM_KEYRING", ""),
          str(Path.home() / ".cache/dashos-caja-linux/arch/claves/usr/share/pacman/keyrings/archlinuxarm.gpg")]


def destino():
    return Path(os.environ.get("DASH_SYSROOT_ARM64") or Path.home() / ".cache" / "dash-anfitrion" / "linux-arm64")


def bajar(url):
    with urllib.request.urlopen(url, timeout=120) as r:
        return r.read()


def base(repo):
    """{nombre: {CAMPO: [valores]}} de la base del repositorio"""
    out = {}
    with tarfile.open(fileobj=io.BytesIO(bajar(f"{ESPEJO}/{repo}/{repo}.db"))) as t:
        for m in t.getmembers():
            if m.name.endswith("/desc"):
                campos, k = {}, None
                for linea in t.extractfile(m).read().decode().splitlines():
                    if linea.startswith("%") and linea.endswith("%"):
                        k = linea.strip("%")
                        campos[k] = []
                    elif linea and k:
                        campos[k].append(linea)
                out[campos["NAME"][0]] = campos
    return out


def main():
    anillo = next((Path(a) for a in ANILLO if a and Path(a).is_file()), None)
    if not anillo:
        sys.exit("falta el anillo de claves de Arch Linux ARM (archlinuxarm.gpg): DASH_ARCHARM_KEYRING")
    dest = destino()
    raiz = dest / "sysroot"
    hecho = dest / "paquetes.txt"
    with tempfile.TemporaryDirectory() as gpg:
        entorno = dict(os.environ, GNUPGHOME=gpg)
        subprocess.run(["gpg", "-q", "--import", str(anillo)], env=entorno, check=True, capture_output=True)
        nombres = []
        for repo, quiero in PAQUETES.items():
            db = base(repo)
            for n in quiero:
                d = db[n]
                fichero = d["FILENAME"][0]
                nombres.append(fichero)
                if hecho.exists() and fichero in hecho.read_text().split():
                    continue
                print("bajando", fichero, flush=True)
                datos = bajar(f"{ESPEJO}/{repo}/{fichero}")
                if hashlib.sha256(datos).hexdigest() != d["SHA256SUM"][0]:
                    sys.exit(f"la suma de {fichero} no casa con la de la base de {repo}")
                with tempfile.TemporaryDirectory() as tmp:
                    f = Path(tmp) / fichero
                    f.write_bytes(datos)
                    Path(str(f) + ".sig").write_bytes(bajar(f"{ESPEJO}/{repo}/{fichero}.sig"))
                    r = subprocess.run(["gpg", "--status-fd", "1", "--verify", str(f) + ".sig", str(f)], env=entorno,
                                       capture_output=True, text=True)
                    if "[GNUPG:] VALIDSIG" not in r.stdout:
                        sys.exit(f"la firma de {fichero} no es de una clave de Arch Linux ARM:\n{r.stdout}{r.stderr}")
                    raiz.mkdir(parents=True, exist_ok=True)
                    solo = SOLO.get(n)
                    with tarfile.open(f) as t:
                        miembros = [m for m in t.getmembers() if not m.name.startswith(".") and
                                    (not solo or m.name.startswith(solo) and
                                                  (m.name.endswith((".o", ".a")) or m.isdir()))]
                        extraer(t, raiz, members=miembros)
    for enlace in ("lib", "lib64"):          # (como el paquete filesystem: /lib es usr/lib; ahí va ld-linux)
        if not (raiz / enlace).exists():
            (raiz / enlace).symlink_to("usr/lib")
    hecho.write_text("\n".join(nombres) + "\n")
    print(f"listo: {raiz}")


if __name__ == "__main__":
    main()
