#!/usr/bin/env python3
"""OpenSSL y SDL3 estáticos para Linux (Dash 3.0, E12d): un programa hecho con ./dash --linux los lleva dentro y
arranca sin el OpenSSL ni el SDL3 del sistema, que cambian de una distribución a otra (este PC trae OpenSSL 4 y
Ubuntu 22.04, Debian 12 o Raspberry Pi OS el 3; SDL3 no viene en Ubuntu 22.04 ni en Debian 12). Se compilan aquí
de sus fuentes, con clang y la cabecera de glibc_viejo (tools/anfitrion.py), para que valgan con la glibc de
GLIBC_MIN; SDL3 sigue cargando lo del sistema que cambia según la máquina (X11, Wayland, PulseAudio, ALSA...) con
dlopen, como siempre. Lo pidió jefe-dash el 2026-12-08 para los paquetes de Linux de Tachyon y de Dash 3.0.

    python3 tools/estaticas_linux.py [x64|arm64]      (sin nada, el procesador de este PC)

Quedan en ~/.cache/dash-anfitrion/linux-<cpu>/estaticas/{openssl,sdl3} (include y lib), o en $DASH_ESTATICAS; las
fuentes, con su sha256 comprobado, en ~/.cache/dash-anfitrion/fuentes. tools/anfitrion.py las compila solo la
primera vez que un programa las pide (unos minutos) y las usa en vez de las del sistema."""
import fcntl
import hashlib
import os
import shutil
import subprocess
import sys
import tarfile
import urllib.request
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
FUENTES = {
    "openssl": ("openssl-4.1.0", "https://github.com/openssl/openssl/releases/download/openssl-4.1.0/openssl-4.1.0.tar.gz",
                "50c17baf54cb008f6ce42d50deb4b28050a1aad711636cabd4b241c7e90cc2fd"),
    "sdl3": ("SDL3-3.4.20", "https://github.com/libsdl-org/SDL/releases/download/release-3.4.20/SDL3-3.4.20.tar.gz",
             "f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f"),
}
CACHE = Path.home() / ".cache" / "dash-anfitrion"


def extraer(t, destino, members=None, filtro="tar"):
    """t.extractall con el filtro de tarfile; Python 3.10 y 3.11.2 (Ubuntu 22.04, Debian 12) no lo tienen, y ahí va
    sin él (lo bajado ya se comprobó por su SHA-256 o su firma)"""
    try:
        t.extractall(destino, members=members, filter=filtro)
    except TypeError:
        t.extractall(destino, members=members)
RECETA = 2      # (súbela al cambiar cómo se compilan: las ya hechas se rehacen)


def destino(cpu):
    base = os.environ.get("DASH_ESTATICAS")
    return Path(base) / f"linux-{cpu}" if base else CACHE / f"linux-{cpu}" / "estaticas"


def fuente(nombre):
    """La carpeta con las fuentes de nombre, bajadas una vez y con su sha256 comprobado"""
    carpeta, url, sha = FUENTES[nombre]
    d = CACHE / "fuentes"
    d.mkdir(parents=True, exist_ok=True)
    tgz = d / url.rsplit("/", 1)[1]
    if not tgz.exists() or hashlib.sha256(tgz.read_bytes()).hexdigest() != sha:
        datos = urllib.request.urlopen(url, timeout=300).read()
        if hashlib.sha256(datos).hexdigest() != sha:
            sys.exit(f"{tgz.name}: el sha256 no es el esperado")
        tgz.write_bytes(datos)
    return tgz, carpeta


def _abrir(nombre, obra):
    tgz, carpeta = fuente(nombre)
    shutil.rmtree(obra / carpeta, ignore_errors=True)
    with tarfile.open(tgz) as t:
        extraer(t, obra, filtro="data")
    return obra / carpeta


def _cc(cpu):
    sys.path.insert(0, str(REPO / "tools"))
    import anfitrion
    cc = ["clang", *anfitrion.cross("linux", cpu)]
    viejo = anfitrion.glibc_viejo(cpu)
    if viejo:
        # (sin los .symver en el ensamblador de OpenSSL: sus .S pasan también por el preprocesador)
        envuelta = CACHE / "obra" / f"linux-{cpu}" / "glibc_viejo_c.h"
        envuelta.parent.mkdir(parents=True, exist_ok=True)
        envuelta.write_text(f'#ifndef __ASSEMBLER__\n#include "{viejo}"\n#endif\n')
        viejo = envuelta
    # (C17: con C23, la glibc 2.38 cambia strtol, sscanf... por sus __isoc23_*, que una glibc vieja no tiene)
    flags = ["-O2", "-fPIC", "-std=gnu17", *(["-include", str(viejo)] if viejo else [])]
    return cc, flags


def openssl(cpu, obra):
    dest = destino(cpu) / "openssl"
    src = _abrir("openssl", obra)
    cc, flags = _cc(cpu)
    objetivo = {"x64": "linux-x86_64", "arm64": "linux-aarch64"}[cpu]
    # (los certificados, donde los tienen Debian, Ubuntu, Arch y Fedora: /etc/ssl; el runtime mira además los
    # ficheros de las demás, _dash_tls_ca de compiler/codegen.py)
    subprocess.run(["perl", "Configure", objetivo, "no-shared", "no-module", "no-tests", "no-docs", "no-apps",
                    "no-zlib", "no-dso", f"--prefix={dest}", "--libdir=lib", "--openssldir=/etc/ssl",
                    f"CC={' '.join(cc)}", f"CFLAGS={' '.join(flags)}"], cwd=src, check=True)
    subprocess.run(["make", f"-j{min(os.cpu_count() or 4, 16)}", "build_libs"], cwd=src, check=True)
    shutil.rmtree(dest, ignore_errors=True)
    subprocess.run(["make", "install_dev"], cwd=src, check=True)
    return dest


def sdl3(cpu, obra):
    dest = destino(cpu) / "sdl3"
    src = _abrir("sdl3", obra)
    cc, flags = _cc(cpu)
    b = src / "obra"
    # (todo lo que cambia según la máquina, con dlopen: SDL_*_SHARED, como el SDL3 de las distribuciones)
    entorno = dict(os.environ)
    if len(cc) > 1:
        # (de otro procesador: los .pc del sysroot, con sus rutas dentro de él; wayland-scanner, el de este PC)
        raiz = cc[2].split("=", 1)[1]
        entorno.update(PKG_CONFIG_SYSROOT_DIR=raiz, PKG_CONFIG_PATH="",
                       PKG_CONFIG_LIBDIR=f"{raiz}/usr/lib/pkgconfig:{raiz}/usr/share/pkgconfig")
    subprocess.run(["cmake", "-S", str(src), "-B", str(b), "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
                    f"-DCMAKE_C_COMPILER={cc[0]}", f"-DCMAKE_C_FLAGS={' '.join(cc[1:] + flags)}",
                    f"-DCMAKE_INSTALL_PREFIX={dest}", "-DCMAKE_INSTALL_LIBDIR=lib",
                    "-DSDL_SHARED=OFF", "-DSDL_STATIC=ON", "-DSDL_TEST_LIBRARY=OFF", "-DSDL_TESTS=OFF",
                    "-DSDL_EXAMPLES=OFF", "-DSDL_DEPS_SHARED=ON", "-DCMAKE_POSITION_INDEPENDENT_CODE=ON",
                    # (strlcpy y compañía son de la glibc 2.38: las de SDL, que las trae)
                    *(f"-DLIBC_HAS_{n}=OFF" for n in ("STRLCPY", "STRLCAT", "WCSLCPY", "WCSLCAT")),
                    "-DSDL_LIBURING=OFF",      # (E/S asíncrona con io_uring: Dash no la usa)
                    *([f"-DCMAKE_SYSROOT={cc[2].split('=', 1)[1]}", "-DCMAKE_SYSTEM_NAME=Linux",
                       "-DCMAKE_SYSTEM_PROCESSOR=aarch64", f"-DCMAKE_C_COMPILER_TARGET={cc[1].split('=', 1)[1]}",
                       "-DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld", "-DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=lld",
                       # (los programas, como wayland-scanner, de este PC; cabeceras y librerías, solo del sysroot)
                       "-DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER", "-DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY",
                       "-DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY", "-DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY"]
                      if len(cc) > 1 else [])], check=True, env=entorno)
    subprocess.run(["cmake", "--build", str(b)], check=True, env=entorno)
    shutil.rmtree(dest, ignore_errors=True)
    subprocess.run(["cmake", "--install", str(b)], check=True, stdout=subprocess.DEVNULL)
    return dest


def _licencia(nombre, d):
    """LICENSE.txt de las fuentes junto a include y lib (los paquetes de Dash la copian con ellas)"""
    if (d / "LICENSE.txt").exists():
        return
    tgz, carpeta = fuente(nombre)
    with tarfile.open(tgz) as t:
        (d / "LICENSE.txt").write_bytes(t.extractfile(f"{carpeta}/LICENSE.txt").read())


def asegurar(cpu, que=("openssl", "sdl3")):
    """Las de que para Linux cpu, compiladas si faltan (con cerrojo: dos ./dash a la vez no las hacen dos veces);
    devuelve {nombre: carpeta}"""
    d = destino(cpu)
    d.mkdir(parents=True, exist_ok=True)
    out = {}
    with open(d / ".cerrojo", "w") as cerrojo:
        fcntl.flock(cerrojo, fcntl.LOCK_EX)
        for n in que:
            hecho = d / n / ".version"
            sello = f"{FUENTES[n][0]} receta {RECETA}"
            if not (hecho.exists() and hecho.read_text().strip() == sello):
                print(f"dash: compilando {FUENTES[n][0]} estático para Linux {cpu} (solo la primera vez, unos minutos)",
                      file=sys.stderr)
                obra = CACHE / "obra" / f"linux-{cpu}"
                obra.mkdir(parents=True, exist_ok=True)
                with open(obra / f"{n}.log", "w") as log:
                    r = subprocess.run([sys.executable, __file__, "--uno", n, cpu], stdout=log, stderr=log)
                if r.returncode:
                    raise FileNotFoundError(f"no se pudo compilar {FUENTES[n][0]} para Linux {cpu}: {obra / (n + '.log')}")
                hecho.write_text(sello + "\n")
                shutil.rmtree(obra / FUENTES[n][0], ignore_errors=True)
            _licencia(n, d / n)
            out[n] = d / n
    return out


def main():
    if sys.argv[1:2] == ["--uno"]:
        n, cpu = sys.argv[2], sys.argv[3]
        obra = CACHE / "obra" / f"linux-{cpu}"
        {"openssl": openssl, "sdl3": sdl3}[n](cpu, obra)
        return
    sys.path.insert(0, str(REPO / "tools"))
    import anfitrion
    cpu = sys.argv[1] if len(sys.argv) > 1 else anfitrion.cpu_pc()
    for n, d in asegurar(cpu).items():
        print(n, d)


if __name__ == "__main__":
    main()
