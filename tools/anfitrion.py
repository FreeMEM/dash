#!/usr/bin/env python3
"""Dash para un sistema de escritorio (Dash 3.0, docs/DASH3_LOOP.md): compila un programa por el camino de C con el
clang del sistema y su libc (runtime/anfitrion: DASH_PLAT_POSIX), y lo ejecuta.

    python3 tools/anfitrion.py prog.dash            # compila para este PC, ejecuta y enseña la salida
    python3 tools/anfitrion.py prog.dash -o prog    # además deja el ejecutable

El C es el mismo que el de DashOS (DASH_TARGET=dashos: punteros de 64 bits, textos en UTF-8); cambia la plataforma
de debajo: Linux (x86-64 y ARM64; desde un PC, ARM64 con tools/sysroot_linux.py) y Windows."""
import argparse
import atexit
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
RT = REPO / "runtime" / "dashos"
# Dash instalado de un paquete (tools/paquete_pc.py, docs/RELEASE3_LOOP.md): trae hechos el runtime, el kit de DashOS y lo
# de Windows (terceros/), y no se rehace nada con cargo ni se clona DashOS
PAQUETE = (REPO / "PAQUETE").exists()
TERCEROS = REPO / "terceros"
sys.path.insert(0, str(REPO))
sys.path.insert(0, str(REPO / "tools"))
import temporales  # noqa: E402

# (-ffp-contract=off: sin FMA, como el 68k y el directo; si no, clang junta z * 50.0 + 40.0 y el Float da otro valor)
CFLAGS = ["-O2", "-ffp-contract=off", "-fno-strict-aliasing", "-fno-delete-null-pointer-checks", "-fwrapv",
          "-Wno-unknown-attributes", "-Wno-pointer-sign", "-Wno-dangling-else", "-Wno-parentheses",
          "-Werror=implicit-function-declaration", "-Werror=int-conversion",
          "-Werror=pointer-to-int-cast", "-Werror=int-to-pointer-cast", "-Werror=incompatible-pointer-types",
          "-I" + str(REPO / "runtime" / "anfitrion" / "include"), "-I" + str(RT), "-DDASH_PLAT_POSIX"]


# el enlace: lld (lee .deplibs: las librerías del sistema de @extern) y la pila sin ejecutar
LINK = ["-fuse-ld=lld", "-Wl,-z,noexecstack"]


def cflags(sistema="linux", cpu="x64"):
    """Las opciones de clang para ese sistema y procesador (hoy, el del PC); en Windows, con las cabeceras de SDL3"""
    sdl = sdl3_mingw() if sistema == "windows" else None
    ssl = openssl_mingw() if sistema == "windows" else None        # (las cabeceras de OpenSSL, E12d)
    # (DASH_CFLAGS añade opciones, como en el Amiga: -g para depurar con gdb, -fsanitize=address...)
    viejo = glibc_viejo(cpu) if sistema == "linux" else None
    return CFLAGS + cross(sistema, cpu) + ([f"-I{sdl / 'include'}"] if sdl else []) + \
        ([f"-I{ssl / 'include'}"] if ssl else []) + (["-include", str(viejo)] if viejo else []) + \
        estaticas_include(sistema, cpu) + \
        os.environ.get("DASH_CFLAGS", "").split()


GLIBC_MIN = (2, 34)     # (Ubuntu 22.04 trae la 2.35; Debian 12 y Raspberry Pi OS, la 2.36)


def glibc_viejo(cpu="x64"):
    """Que lo hecho aquí arranque con una glibc más vieja que la de este PC (E12d): las funciones de libm que una glibc
    nueva rehízo con otra versión (acosf de la 2.43, hypot de la 2.35...: mismo prototipo, otros detalles de errno o
    redondeo) se piden con la suya de antes, la de GLIBC_MIN o anterior. Una cabecera con sus .symver, que va en
    todo el C (-include); None si no hay libm de glibc"""
    # (no _lib_lock: cflags se llama con él tomado, desde library)
    out_dir("linux", cpu).mkdir(parents=True, exist_ok=True)
    with temporales.cerrojo(out_dir("linux", cpu) / "glibc_viejo.lock"):
        out = out_dir("linux", cpu) / "glibc_viejo.h"
        s = sysroot("linux", cpu)
        r = subprocess.run(["clang", *([f"--target={TRIPLES[cpu]}", f"--sysroot={s}"] if s else []),
                            "-print-file-name=libm.so.6"], capture_output=True, text=True)
        libm = Path(r.stdout.strip())
        if not libm.is_absolute() or not libm.exists():
            return None
        if out.exists() and out.stat().st_mtime >= libm.stat().st_mtime:
            return out
        vers = {}
        dump = subprocess.run(["llvm-readelf", "--dyn-syms", str(libm)], capture_output=True, text=True).stdout
        for line in dump.splitlines():
            p = line.split()
            m = re.match(r"(\w+)(@@?)GLIBC_([\d.]+)$", p[7]) if len(p) >= 8 and p[6] != "UND" else None
            if m:
                vers.setdefault(m.group(1), {})[tuple(map(int, m.group(3).split(".")))] = m.group(2) == "@@"
        pins = []
        for n, v in sorted(vers.items()):
            nueva = [k for k, d in v.items() if d]
            viejas = [k for k in v if k <= GLIBC_MIN]
            # (fromfp y ufromfp cambiaron de prototipo en C23: esas no)
            if nueva and nueva[0] > GLIBC_MIN and viejas and "fromfp" not in n:
                pins.append(f'__asm__(".symver {n}, {n}@GLIBC_{".".join(map(str, max(viejas)))}");\n')
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text("/* hecho por tools/anfitrion.py (glibc_viejo): las de libm, con su versión de antes */\n" +
                       "".join(pins))
        return out


TRIPLES = {"x64": "x86_64-pc-linux-gnu", "arm64": "aarch64-unknown-linux-gnu"}


def cpu_pc():
    import platform
    return "arm64" if platform.machine() in ("aarch64", "arm64") else "x64"


def sysroot(sistema="linux", cpu="x64"):
    """Linux de otro procesador (E12d: ARM64 desde un PC): las bibliotecas de ese Linux (glibc, SDL3, OpenSSL), que
    monta tools/sysroot_linux.py; None si no hace falta (el del PC, o Windows)"""
    if sistema != "linux" or cpu == cpu_pc():
        return None
    sys.path.insert(0, str(REPO / "tools"))
    import sysroot_linux
    s = sysroot_linux.destino() / "sysroot"
    if not (s / "usr" / "lib" / "libc.so").exists():
        raise FileNotFoundError(f"faltan las bibliotecas de Linux {cpu} ({s}): python3 tools/sysroot_linux.py")
    return s


def cross(sistema="linux", cpu="x64"):
    """Las opciones de clang para compilar y enlazar para Linux de otro procesador"""
    s = sysroot(sistema, cpu)
    return [f"--target={TRIPLES[cpu]}", f"--sysroot={s}"] if s else []


def sdl3_mingw():
    """SDL3 para mingw (el paquete SDL3-devel-X-mingw de libsdl.org): $DASH_SDL3_MINGW o el más nuevo de
    ~/.local/opt/sdl3-mingw; su cajón x86_64-w64-mingw32 (include, lib, bin/SDL3.dll), o None"""
    if os.environ.get("DASH_SDL3_MINGW"):
        return Path(os.environ["DASH_SDL3_MINGW"])
    if (TERCEROS / "sdl3-mingw" / "lib").exists():
        return TERCEROS / "sdl3-mingw"
    found = sorted(Path.home().glob(".local/opt/sdl3-mingw/*/SDL3-*/x86_64-w64-mingw32"))
    return found[-1] if found else None


def sdl3_windows_link(exe):
    """Windows con ventanas: -lSDL3 y SDL3.dll junto al .exe (no viene con el sistema)"""
    sdl = sdl3_mingw()
    if not sdl:
        raise FileNotFoundError("falta SDL3 para mingw (SDL3-devel-X-mingw de libsdl.org en ~/.local/opt/sdl3-mingw, "
                                "o DASH_SDL3_MINGW)")
    shutil.copy(sdl / "bin" / "SDL3.dll", Path(exe).parent / "SDL3.dll")
    return [f"-L{sdl / 'lib'}", "-lSDL3", "-lcomctl32", "-lgdi32"]   # (los controles de GadTools, win32_gt.c)


def mingw():
    """El clang de llvm-mingw para Windows (fase E6): $DASH_MINGW, el del PATH o el de ~/.local/opt/toolchains"""
    if os.environ.get("DASH_MINGW"):
        return os.environ["DASH_MINGW"]
    cc = shutil.which("x86_64-w64-mingw32-clang")
    if cc:
        return cc
    # (el del paquete: dash --preparar windows lo baja a terceros/llvm-mingw)
    # (en Windows, el que trae el paquete de Windows, también en terceros/llvm-mingw)
    for n in ("x86_64-w64-mingw32-clang", "x86_64-w64-mingw32-clang.exe"):
        if (TERCEROS / "llvm-mingw" / "bin" / n).exists():
            return str(TERCEROS / "llvm-mingw" / "bin" / n)
    found = sorted(Path.home().glob(".local/opt/toolchains/llvm-mingw-*/bin/x86_64-w64-mingw32-clang"))
    return str(found[-1]) if found else None


def cc(sistema="linux", cpu="x64"):
    """El compilador de C para ese sistema"""
    if sistema == "windows":
        c = mingw()
        if not c:
            raise FileNotFoundError("falta llvm-mingw (x86_64-w64-mingw32-clang; o DASH_MINGW): docs/DASH3_LOOP.md, E6")
        return c
    sysroot(sistema, cpu)       # (Linux de otro procesador: sin sus bibliotecas, el error que dice cómo tenerlas)
    return "clang"


def subsystem_flags(sistema, ventanas):
    """En Windows, un programa con ventanas (MUI, GadTools, ReAction, gráficos, OpenGL) se enlaza como programa de
    ventanas: con doble clic no abre también una consola negra (lo vio rapido-tachyon con Tachyon.exe). La salida sigue
    llegando si se redirige (ssh, "> fichero"). Los demás, de consola, como siempre"""
    return ["-Wl,--subsystem,windows"] if sistema == "windows" and ventanas else []


def link_flags(sistema="linux", cpu="x64"):
    """Las opciones del enlace (en Windows, el lld de llvm-mingw lee las librerías de #pragma comment). En Windows,
    8 MB de pila para el hilo principal, como en Linux: con el 1 MB de siempre, lo que en Linux va (una recursión
    honda, el QuickJS de Tachyon) se quedaba sin pila en Windows (lo vio tachyon-wpt)"""
    return ["-Wl,--stack,8388608"] if sistema == "windows" else LINK + cross(sistema, cpu)


def estaticas(sistema="linux", cpu="x64", ssl=False, sdl=False):
    """Linux: OpenSSL y SDL3 dentro del programa (tools/estaticas_linux.py, compiladas la primera vez), para que
    arranque sin los del sistema (Ubuntu 22.04 y Debian 12 no traen SDL3 y su OpenSSL es el 3; lo pidió jefe-dash,
    2026-12-08). Sus cajones van antes en -L: -lssl, -lcrypto y el SDL3 de #pragma comment (.deplibs) cogen las .a
    de ahí. DASH_LINUX_SISTEMA=1: las del sistema, como antes. Devuelve las opciones del enlace"""
    if sistema != "linux" or not (ssl or sdl) or os.environ.get("DASH_LINUX_SISTEMA"):
        return []
    quiere = [n for n, si in (("openssl", ssl), ("sdl3", sdl)) if si]
    t = _terceros(cpu)
    if t:
        hechas = {n: t / n for n in quiere}
        falta = [str(d) for d in hechas.values() if not (d / "lib").is_dir()]
        if falta:
            raise FileNotFoundError(f"al paquete de Dash le falta {', '.join(falta)}")
    else:
        sys.path.insert(0, str(REPO / "tools"))
        import estaticas_linux
        hechas = estaticas_linux.asegurar(cpu, quiere)
    # (libSDL3.a también con su ruta, al principio: lo de .deplibs entra al final, tras la libc, y sus __isoc23_*
    # se quedarían con las de la glibc 2.38 en vez de las de libglibc_viejo.a)
    return [f"-L{d / 'lib'}" for d in hechas.values()] + \
        ([str(hechas["sdl3"] / "lib" / "libSDL3.a"), "-pthread"] if sdl else [])


def estaticas_include(sistema="linux", cpu="x64"):
    """Linux, en un Dash de paquete: las cabeceras de OpenSSL y SDL3 de terceros/linux-<cpu>, las de sus .a
    (estaticas), antes que las del sistema. Debian 12 y Ubuntu 22.04 no traen SDL3, y el paquete no pide libssl-dev.
    Fuera del paquete, las del sistema, como antes"""
    if sistema != "linux" or os.environ.get("DASH_LINUX_SISTEMA"):
        return []
    t = _terceros(cpu)
    if not t:
        return []
    return [f"-I{t / n / 'include'}" for n in ("openssl", "sdl3") if (t / n / "include").is_dir()]


def _terceros(cpu):
    """En un Dash de paquete (fichero PAQUETE en la raíz), terceros/linux-<cpu> si lo trae; si no, None"""
    t = REPO / "terceros" / f"linux-{cpu}"
    return t if (REPO / "PAQUETE").exists() and t.is_dir() else None


def estaticas_dir(cpu="x64", hacer=False):
    """La carpeta fija de OpenSSL y SDL3 estáticos para Linux cpu: dentro, openssl/ y sdl3/, cada una con include/,
    lib/ y LICENSE.txt. En un Dash de paquete, terceros/linux-<cpu>/ si lo trae; si no, la de
    tools/estaticas_linux.py (~/.cache/dash-anfitrion/linux-<cpu>/estaticas o $DASH_ESTATICAS/linux-<cpu>).
    hacer: compilarlas antes si faltan (tools/paquete_pc.py, para copiarlas al paquete en terceros/linux-<cpu>/)"""
    t = _terceros(cpu)
    if t:
        return t
    sys.path.insert(0, str(REPO / "tools"))
    import estaticas_linux
    if hacer:
        estaticas_linux.asegurar(cpu)
    return estaticas_linux.destino(cpu)


def win_resource(cpu="x64"):
    """El manifiesto de Windows compilado (runtime/anfitrion/win32.rc: los textos de Win32 en UTF-8), una vez"""
    with _lib_lock:
        rc = REPO / "runtime" / "anfitrion" / "win32.rc"
        out = out_dir("windows", cpu) / "win32.res.o"
        newest = max(rc.stat().st_mtime, (rc.parent / "win32.manifest").stat().st_mtime)
        if not out.exists() or out.stat().st_mtime < newest:
            out.parent.mkdir(parents=True, exist_ok=True)
            windres = str(Path(mingw()).with_name("x86_64-w64-mingw32-windres"))
            subprocess.run([windres, rc.name, "-O", "coff", "-o", str(out)], cwd=rc.parent, check=True)
        return out


def win_libz(cpu="x64"):
    """Windows no trae zlib: una libz.a (las fuentes de runtime/zlib, con sus nombres de siempre, sin el z_ del
    runtime; z_errmsg, que no lo lleva, con otro nombre) para @extern("z"), en el cajón que se da al enlazador con -L;
    devuelve ese cajón"""
    with _lib_lock:
        src = REPO / "runtime" / "zlib"
        out = out_dir("windows", cpu)
        lib = out / "libz.a"
        names = ["adler32.c", "crc32.c", "deflate.c", "inffast.c", "inflate.c", "inftrees.c", "trees.c", "zutil.c"]
        newest = max((src / n).stat().st_mtime for n in names)
        if not lib.exists() or lib.stat().st_mtime < newest:
            out.mkdir(parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory() as tmp:
                objs = []
                for n in names:
                    o = Path(tmp) / (n[:-2] + ".o")
                    subprocess.run([mingw(), "-O2", "-w", "-DNO_GZIP", "-Dz_errmsg=dash_libz_errmsg", f"-I{src}", "-c", str(src / n), "-o", str(o)],
                                   check=True)
                    objs.append(str(o))
                subprocess.run(["llvm-ar", "rcs", str(Path(tmp) / "libz.a"), *objs], check=True)
                shutil.move(str(Path(tmp) / "libz.a"), str(lib))
        return out


def plat_sources(sistema="linux"):
    """El C de la plataforma: plat.c, red.c (los sockets, E12c), dialogos.c (los diálogos de ficheros del sistema) y en
    Windows win32.c, aparte por windows.h"""
    return [RT / "plat.c", REPO / "runtime" / "anfitrion" / "red.c", REPO / "runtime" / "anfitrion" / "dialogos.c"] + \
        ([REPO / "runtime" / "anfitrion" / "win32.c"] if sistema == "windows" else [])


def out_dir(sistema="linux", cpu="x64"):
    return REPO / "build" / "anfitrion" / f"{sistema}-{cpu}"


_lib_lock = threading.Lock()

# lo que una biblioteca de compiler/clibs.py pide además en el escritorio: libwebp (imgdec), un config.h vacío para que
# no busque el SSE2 o el NEON del procesador (solo lleva su C)
HOST_DEFINES = {"imgdec": ["-DHAVE_CONFIG_H", "-I" + str(REPO / "runtime" / "anfitrion" / "webp")],
                # (las funciones de ryu con otro nombre: QuickJS trae su ryu con d2s y s2d, y Tachyon por el directo no
                # enlazaba con las dos; Dash solo usa las suyas, dash_ryu_*)
                "ryu": [f"-D{n}=_dash_ryu_{n}" for n in ("d2s", "d2s_buffered", "d2s_buffered_n", "s2d", "s2d_n",
                                                         "d2fixed", "d2fixed_buffered", "d2fixed_buffered_n", "d2exp",
                                                         "d2exp_buffered", "d2exp_buffered_n", "f2s", "f2s_buffered",
                                                         "f2s_buffered_n", "s2f", "s2f_n")],
                # font_from_ttf: un TextFont de la graphics imitada (E4), con exec/nodes.h y graphics/text.h de ahí
                "fontweb": ["-I" + str(REPO / "runtime" / "anfitrion" / "fontweb"),
                            "-I" + str(REPO / "runtime" / "anfitrion"), "-DDASH_SIN_LIB_SDL"]}


def library(name, sistema="linux", cpu="x64"):
    """La biblioteca del runtime (compiler/clibs.py: zlib, ryu, fdlibm...) compilada para el escritorio"""
    with _lib_lock:
        from compiler.clibs import LIBRARIES
        spec = LIBRARIES[name]
        src_dir = REPO / "runtime" / name
        out = out_dir(sistema, cpu)
        out.mkdir(parents=True, exist_ok=True)
        lib = out / f"{name}.a"
        sources = [src_dir / s for s in spec["sources"]]
        newest = max(p.stat().st_mtime for p in list(src_dir.rglob("*.[ch]")) + list(RT.rglob("*.h")) +
                     [Path(__file__)])
        if lib.exists() and lib.stat().st_mtime >= newest:
            return lib
        flags = [f for f in cflags(sistema, cpu) if not f.startswith("-Werror")] + HOST_DEFINES.get(name, []) + \
            spec["defines"] + [f"-I{src_dir}"]
        with tempfile.TemporaryDirectory() as tmp:
            objs = []
            for s in sources:
                o = Path(tmp) / (s.stem + ".o")
                subprocess.run([cc(sistema, cpu), *flags, "-w", "-c", str(s), "-o", str(o)], check=True,
                               capture_output=True, text=True)
                objs.append(str(o))
            part = Path(tmp) / lib.name
            subprocess.run(["llvm-ar", "rcs", str(part), *objs], check=True)
            shutil.move(str(part), str(lib))
        return lib


def system_lib(name, sistema="linux", cpu="x64"):
    """¿Tiene el sistema la librería lib<name> (la de @extern("name"))?"""
    for ext in ((".a", ".dll.a") if sistema == "windows" else (".so", ".a")):
        r = subprocess.run([cc(sistema, cpu), *cross(sistema, cpu), f"-print-file-name=lib{name}{ext}"], capture_output=True, text=True)
        f = r.stdout.strip()
        if os.path.isabs(f) and os.path.isfile(f):
            return True
    return False


def own_libs(names, linked, tmp, sistema="linux", cpu="x64"):
    """Las de @extern("name") que no son del sistema, en un programa con @link: su C está en lo enlazado (Tachyon:
    @extern("js"), su C en libpegamento.a, como en el Amiga, donde el nombre no busca nada). El enlace pide
    lib<name> (.deplibs): una vacía en un cajón aparte, con su -L. Devuelve las opciones del enlace"""
    if not linked:
        return []
    d = Path(tmp) / "sin_lib"
    for n in sorted(set(names)):
        if not system_lib(n, sistema, cpu):
            d.mkdir(exist_ok=True)
            subprocess.run(["llvm-ar", "rcs", str(d / f"lib{n}.a")], check=True)
    return [f"-L{d}"] if d.exists() else []


def deplibs(obj, sistema="linux"):
    """Las librerías del sistema que pide un objeto del directo: en ELF, su .deplibs; en COFF (Windows), los
    -defaultlib:nombre de su .drectve (dashc/src/coff.c)"""
    sec = ".drectve" if sistema == "windows" else ".deplibs"
    with tempfile.TemporaryDirectory() as tmp:
        f = Path(tmp) / "deplibs"
        r = subprocess.run(["llvm-objcopy", f"--dump-section={sec}={f}", str(obj), str(Path(tmp) / "x.o")],
                           capture_output=True)
        if r.returncode or not f.exists():
            return []
        text = f.read_bytes().decode(errors="replace")
        if sistema == "windows":
            return [t.split(":", 1)[1] for t in text.split() if t.lower().startswith(("-defaultlib:", "/defaultlib:"))]
        return [n for n in text.split("\0") if n]


def link_inputs(files, tmp, sistema="linux", cpu="x64"):
    """Lo de @link en el escritorio (E3): un .c se compila con el clang del sistema (en Windows, el de llvm-mingw),
    con su cajón en -I; un .o o un .a va tal cual. Un .o o .a compilado para otro sitio (el del Amiga) se busca
    antes en el cajón del sistema, junto a él: "lib/libx.a" es "lib/linux-x64/libx.a" en Linux x86-64 si existe
    (así un programa con @link a su C ya compilado, Tachyon, enlaza en el Amiga y en el escritorio sin cambiar el
    .dash). Un .o sin el del sistema pero con su .c al lado (lib/motor3d_c.o y motor3d_c.c, E12e) se hace de ese .c.
    Devuelve (ok, ficheros para el enlace o el error)"""
    out = []
    for i, f in enumerate(files):
        if not f.endswith(".c"):
            propio = Path(f).parent / f"{sistema}-{cpu}" / Path(f).name
            if propio.is_file():
                f = str(propio)
            elif f.endswith(".o") and Path(f).with_suffix(".c").is_file():
                f = str(Path(f).with_suffix(".c"))
        if not Path(f).is_file():
            return False, f"@link: no existe {f}\n"
        if not f.endswith(".c"):
            out.append(f)
            continue
        o = Path(tmp) / f"link{i}_{Path(f).stem}.o"
        r = subprocess.run([cc(sistema, cpu), *cross(sistema, cpu), "-O2", f"-I{Path(f).parent}", "-c", f, "-o", str(o)],
                           capture_output=True, text=True)
        if r.returncode:
            return False, r.stderr
        out.append(str(o))
    return True, out


# los mui_* con el kit de DashOS (E12a): su kit-c tal cual, con lo que usa de DashOS imitado (runtime/anfitrion/kit)
RUST_TARGETS = {("linux", "x64"): "x86_64-unknown-linux-gnu", ("linux", "arm64"): "aarch64-unknown-linux-gnu",
                ("windows", "x64"): "x86_64-pc-windows-gnullvm", ("windows", "arm64"): "aarch64-pc-windows-gnullvm"}


# El kit sale de main de DashOS, de un clon propio (superficial, unos 25 MB) en ~/.cache, y no de la copia de trabajo de
# quien desarrolla DashOS, que puede estar en otra rama: así la batería no depende de eso. $DASH_DASHOS_GIT es el
# repositorio; $DASH_DASHOS, otra copia de DashOS que manda sobre el clon (la de una rama que se prueba)
DASHOS_GIT = "git@github.com:FreeMEM/dashos.git"
DASHOS_CLON = Path.home() / ".cache" / "dash-anfitrion" / "dashos"
DASHOS_AL_DIA = 600          # (segundos entre dos fetch: una batería pide el kit en cada test)
_dashos_lock = threading.Lock()
_dashos_visto = False


def dashos_dir():
    """El repositorio de DashOS (su kit): $DASH_DASHOS o, sin ella, el clon de main de ~/.cache, puesto al día"""
    if os.environ.get("DASH_DASHOS"):
        return Path(os.environ["DASH_DASHOS"])
    global _dashos_visto
    with _dashos_lock:
        if not _dashos_visto:
            _dashos_al_dia()
            _dashos_visto = True
    return DASHOS_CLON


def _dashos_al_dia():
    """Clona main de DashOS en DASHOS_CLON si no está; si está, lo pone al día con fetch (como mucho cada DASHOS_AL_DIA
    segundos, entre procesos con un cerrojo de fichero). Sin red sigue con el que hay, con un aviso"""
    import fcntl
    import time
    git = os.environ.get("DASH_DASHOS_GIT", DASHOS_GIT)
    DASHOS_CLON.parent.mkdir(parents=True, exist_ok=True)
    with open(DASHOS_CLON.parent / "dashos.lock", "w") as cerrojo:
        fcntl.flock(cerrojo, fcntl.LOCK_EX)
        marca = DASHOS_CLON.parent / "dashos.fetch"
        if not (DASHOS_CLON / ".git").exists():
            r = subprocess.run(["git", "clone", "-q", "--depth", "1", "--single-branch", "--branch", "main", git,
                                str(DASHOS_CLON)], capture_output=True, text=True)
            if r.returncode:
                raise FileNotFoundError(f"no se pudo clonar DashOS ({git}) en {DASHOS_CLON}; o DASH_DASHOS:\n{r.stderr}")
            marca.touch()
            return
        if marca.exists() and time.time() - marca.stat().st_mtime < DASHOS_AL_DIA:
            return
        r = subprocess.run(["git", "-C", str(DASHOS_CLON), "fetch", "-q", "--depth", "1", "origin", "main"],
                           capture_output=True, text=True)
        if r.returncode:
            print(f"aviso: no se pudo poner al día DashOS ({git}); sigue el kit de {DASHOS_CLON}", file=sys.stderr)
            return
        subprocess.run(["git", "-C", str(DASHOS_CLON), "reset", "-q", "--hard", "FETCH_HEAD"], check=True)
        marca.touch()


def kit_c(sistema="linux", cpu="x64"):
    """libkit_c.a de DashOS para el escritorio: kit-c/src/lib.rs de DashOS como biblioteca, con el crate `dashos` de
    runtime/anfitrion/kit/dashos (canales, memoria y un compositor pequeño que enseña las ventanas con
    kit_ventanas.c). Se rehace con cargo si cambia algo (cargo lo sabe). Devuelve su ruta"""
    target = RUST_TARGETS[(sistema, cpu)]
    if PAQUETE:         # (el que trae el paquete, hecho al empaquetar)
        lib = out_dir(sistema, cpu) / "kit" / "target" / target / "release" / "libkit_c.a"
        if not lib.exists():
            raise FileNotFoundError(f"este paquete de Dash no trae el kit de las ventanas MUI para {sistema}-{cpu}")
        return _kit_viejo(lib, sistema, cpu)
    dashos = dashos_dir()
    if not (dashos / "kit-c" / "src" / "lib.rs").exists():
        raise FileNotFoundError(f"falta el kit de DashOS ({dashos}/kit-c): los mui_* en el escritorio lo usan")
    mio = REPO / "runtime" / "anfitrion" / "kit" / "dashos"
    with _lib_lock:
        d = out_dir(sistema, cpu) / "kit"
        (d / "dashos").mkdir(parents=True, exist_ok=True)
        (d / "kitc").mkdir(parents=True, exist_ok=True)
        archivos = {
            "Cargo.toml": '[workspace]\nmembers = ["dashos", "kitc"]\nresolver = "2"\n\n[profile.release]\npanic = "abort"\n'
                          'opt-level = "s"\n[profile.release.package."*"]\nopt-level = 3\n[profile.dev]\npanic = "abort"\n',
            "dashos/Cargo.toml": f'[package]\nname = "dash-dashos-anfitrion"\nversion = "0.0.1"\nedition = "2024"\n\n'
                                 f'[lib]\nname = "dashos"\npath = "{mio}/lib.rs"\n\n[dependencies]\n'
                                 f'kit = {{ package = "dashos-kit", path = "{dashos}/kit" }}\n'
                                 f'wayland = {{ package = "dashos-wayland", path = "{dashos}/wayland" }}\n',
            "kitc/Cargo.toml": f'[package]\nname = "dash-kit-c-anfitrion"\nversion = "0.0.1"\nedition = "2024"\n\n'
                               f'[lib]\nname = "kit_c"\npath = "{dashos}/kit-c/src/lib.rs"\ncrate-type = ["staticlib"]\n\n'
                               f'[dependencies]\nkit = {{ package = "dashos-kit", path = "{dashos}/kit" }}\n'
                               f'wayland = {{ package = "dashos-wayland", path = "{dashos}/wayland" }}\n'
                               f'dashos = {{ package = "dash-dashos-anfitrion", path = "../dashos" }}\n'
                               + (f'shell = {{ package = "dashos-shell", path = "{dashos}/shell" }}\n'
                                  if (dashos / "shell" / "Cargo.toml").exists() else ''),
        }
        for n, t in archivos.items():
            f = d / n
            if not f.exists() or f.read_text() != t:
                f.write_text(t)
        r = subprocess.run(["cargo", "+stable", "build", "--release", "--target", target, "--manifest-path", str(d / "Cargo.toml"),
                            "--target-dir", str(d / "target")], capture_output=True, text=True)
        if r.returncode:
            raise FileNotFoundError("el kit de DashOS no compila para el escritorio:\n" + r.stderr[-3000:])
        return _kit_viejo(d / "target" / target / "release" / "libkit_c.a", sistema, cpu)


def viejo_libs(sistema="linux", cpu="x64"):
    """Para el enlace en Linux: libglibc_viejo.a (runtime/anfitrion/glibc_viejo.c, las __isoc23_* de la glibc 2.38
    con las de siempre), a la que solo se le saca lo que se pide"""
    if sistema != "linux":
        return []
    src = REPO / "runtime" / "anfitrion" / "glibc_viejo.c"
    out_dir(sistema, cpu).mkdir(parents=True, exist_ok=True)
    with temporales.cerrojo(out_dir(sistema, cpu) / "libglibc_viejo.lock"):
        out = out_dir(sistema, cpu) / "libglibc_viejo.a"
        if not out.exists() or out.stat().st_mtime < src.stat().st_mtime:
            out.parent.mkdir(parents=True, exist_ok=True)
            o = out.with_suffix(".o")
            subprocess.run(["clang", *cross(sistema, cpu), "-O2", "-c", str(src), "-o", str(o)], check=True)
            out.unlink(missing_ok=True)
            subprocess.run(["llvm-ar", "rcs", str(out), str(o)], check=True)
    return [str(out)]


# las funciones de libm que el Rust del kit puede pedir y glibc_viejo fija: (devuelve, parámetros)
_VIEJO_PROTOS = {**{n: ("double", "double a, double b") for n in ("fmod", "hypot", "atan2", "remainder", "pow")},
                 **{n + "f": ("float", "float a, float b") for n in ("fmod", "hypot", "atan2", "remainder", "pow")},
                 **{n: ("double", "double a") for n in ("exp10", "exp", "log", "log2", "log10", "exp2")},
                 **{n + "f": ("float", "float a") for n in ("acos", "asin", "acosh", "atanh", "cosh", "sinh", "exp10",
                                                              "exp", "log", "log2", "log10", "exp2")}}


def _kit_viejo(lib, sistema, cpu):
    """El kit es Rust: no pasa por la cabecera de glibc_viejo. Lo que pide de libm con versión nueva (fmod de la
    2.38...) va, en una copia de la biblioteca, a _dash_v_<nombre>, de C y compilada con esa cabecera (E12d)"""
    h = glibc_viejo(cpu) if sistema == "linux" else None
    if not h:
        return lib
    with temporales.cerrojo(lib.with_name("kit_viejo.lock")):          # (dos compilaciones a la vez se la pisaban)
        return _hace_kit_viejo(lib, h, sistema, cpu)


def _hace_kit_viejo(lib, h, sistema, cpu):
    fijadas = set(re.findall(r"\.symver (\w+),", h.read_text()))
    nm = subprocess.run(["llvm-nm", str(lib)], capture_output=True, text=True).stdout
    pide = {l.split()[-1] for l in nm.splitlines() if l.strip().startswith("U ")}
    names = sorted(fijadas & pide & _VIEJO_PROTOS.keys())
    if not names:
        return lib
    out = lib.with_name("libkit_c_viejo.a")
    # (la copia vale si sale de esta misma biblioteca y de esta cabecera: con otro kit, DASH_DASHOS, la de cargo puede
    # tener una fecha de antes que la copia, y la copia se quedaba con el kit viejo)
    sello = out.with_suffix(".sello")
    huella = f"{lib.stat().st_size} {lib.stat().st_mtime_ns} {h.stat().st_mtime_ns}"
    if out.exists() and sello.exists() and sello.read_text() == huella:
        return out
    shim = lib.with_name("kit_viejo.c")
    shim.write_text("#include <math.h>\n" + "".join(
        f"{_VIEJO_PROTOS[n][0]} _dash_v_{n}({_VIEJO_PROTOS[n][1]}) "
        f"{{ return {n}({'a, b' if ', ' in _VIEJO_PROTOS[n][1] else 'a'}); }}\n" for n in names))
    tmp = out.with_suffix(".tmp")
    subprocess.run(["llvm-objcopy", *[f"--redefine-sym={n}=_dash_v_{n}" for n in names], str(lib), str(tmp)], check=True)
    subprocess.run([cc(sistema, cpu), *cflags(sistema, cpu), "-c", str(shim), "-o", str(shim.with_suffix(".o"))], check=True)
    subprocess.run(["llvm-ar", "rs", str(tmp), str(shim.with_suffix(".o"))], check=True, capture_output=True)
    tmp.replace(out)
    sello.write_text(huella)
    return out


# intuition y graphics imitadas sobre SDL3 (E4), y GadTools con su motor "amiga" (E8: amiga_motor.h)
GUI_SOURCES = ("amiga_gui.c", "amiga_gadtools.c", "amiga_motor_amiga.c", "amiga_motor_win32.c")


def gui_sources(sistema="linux"):
    """El C de las ventanas: el de GUI_SOURCES y, en Windows, los controles nativos de GadTools (win32_gt.c, aparte
    por windows.h)"""
    return [REPO / "runtime" / "anfitrion" / "amiga" / f for f in GUI_SOURCES] + \
        ([REPO / "runtime" / "anfitrion" / "win32_gt.c"] if sistema == "windows" else [])


def build(src, exe, memcheck=False, sistema="linux", cpu="x64"):
    """Transpila y enlaza; devuelve (ok, mensajes)"""
    with tempfile.TemporaryDirectory() as tmp:
        c = Path(tmp) / "prog.c"
        env = dict(os.environ, DASH_TARGET="dashos", DASH_HOST=sistema, **({"DASH_MEMCHECK_C": "1"} if memcheck else {}))
        r = subprocess.run([sys.executable, "-m", "compiler.main", str(src), "-o", str(c)], cwd=REPO, env=env,
                           capture_output=True, text=True)
        if r.returncode:
            return False, r.stdout + r.stderr
        text = c.read_text(encoding="latin-1")
        objs = []
        try:
            compiler = cc(sistema, cpu)
        except FileNotFoundError as e:
            return False, f"{e}\n"
        # (con ventanas o gráficos: intuition y graphics imitadas sobre SDL3, fase E4)
        gui = '#include "amiga/amiga_gui.h"' in text
        gl = '#include "amiga/amiga_gl.h"' in text      # (gl_*: el OpenGL del sistema, fase E5)
        audio = '#include "amiga/amiga_audio.h"' in text   # (sound_*: los canales de Paula sobre SDL3, E12e)
        extra = ["-I" + str(REPO / "runtime" / "anfitrion")] if gui or gl or audio else []
        # (@link: el C, el objeto o la biblioteca de fuera, y su cajón para las cabeceras de @header)
        from compiler.cflags import link_flags as dash_links
        try:
            link_inc, link_files = dash_links([text], drawer=f"{sistema}-{cpu}")
        except FileNotFoundError as e:
            return False, f"{e}\n"
        extra += link_inc
        kit = "dash_ui_app_begin" in text                # (mui_*: las ventanas del kit de DashOS, E12a)
        # (abre ventanas: el kit, OpenGL o el runtime de ventanas de codegen, que también llevan GadTools y ReAction; no
        # vale amiga_gui.h, que también lo incluye un programa que solo suena)
        ventanas = kit or gl or "/* Dash Window Runtime */" in text
        sources = [*((p, []) for p in plat_sources(sistema)),
                   *([(REPO / "runtime" / "anfitrion" / "kit_ventanas.c", [])] if kit else []),
                   *((f, []) for f in (gui_sources(sistema) if gui else [])),
                   *([(REPO / "runtime" / "anfitrion" / "amiga" / "amiga_gl.c", [])] if gl else []),
                   *([(REPO / "runtime" / "anfitrion" / "amiga" / "amiga_audio.c", [])] if audio else [])]
        for f, defs in ((c, ["-DDASH_MEMCHECK"] if memcheck else []), *sources):
            o = Path(tmp) / (f.stem + ".o")
            r = subprocess.run([compiler, *cflags(sistema, cpu), *extra, *defs, "-c", str(f), "-o", str(o)],
                               capture_output=True, text=True)
            if r.returncode:
                return False, r.stderr.replace(str(c), "prog.c")
            objs.append(str(o))
        from compiler.clibs import LIBRARIES, uses_library
        try:
            # (tlsec es la aritmética de curvas del 68020 para TLS: en el escritorio, _host_tls la quita)
            objs += [str(library(n, sistema, cpu)) for n in LIBRARIES if uses_library(n, text) and n != "tlsec"]
        except subprocess.CalledProcessError as e:      # (una librería de C que aún pide cabeceras del Amiga)
            return False, e.stderr or f"{e}\n"
        ok, linked = link_inputs(link_files, tmp, sistema, cpu)
        if not ok:
            return False, linked
        objs = objs + linked
        libs = []
        if kit:
            try:
                # (las dash_ui_* son débiles en el C: sin pedirlas, el enlazador no saca nada de la biblioteca)
                # (en Windows, lld no tiene --undefined-glob: una -u por cada dash_ui_* que nombra el programa)
                pedir = (["-Wl,--undefined-glob=dash_ui_*"] if sistema != "windows" else
                         [f"-Wl,-u,{n}" for n in sorted(set(re.findall(r"\bdash_ui_\w+", text)))])
                objs += [*pedir, str(kit_c(sistema, cpu))]
            except FileNotFoundError as e:
                return False, f"{e}\n"
            if sistema != "windows":
                libs.append("-lSDL3")
        if sistema == "windows":
            objs.append(str(win_resource(cpu)))
            # (clang con mingw no hace caso de #pragma comment(lib): las librerías de @extern, a mano)
            libs = sorted({f"-l{m}" for m in re.findall(r'^#pragma comment\(lib, "([^"]+)"\)', text, re.M)
                           if m != "c"}) + [f"-L{win_libz(cpu)}", "-lws2_32",     # (la libc es la ucrt; zlib, la de Dash)
                                              "-lcrypt32",            # (los certificados de win32.c)
                                              "-l:libwinpthread.a"]   # (hilos de POSIX de un C propio, como QuickJS: dentro del .exe)
            if kit:
                libs.append("-l:libunwind.a")      # (lo pide el core de Rust del kit; sin esto, libunwind.dll al lado)
            if gui or gl or kit or audio:
                try:
                    libs += sdl3_windows_link(exe)
                except FileNotFoundError as e:
                    return False, f"{e}\n"
        if "SSL_CTX_new(" in text:
            try:
                libs += tls_libs(sistema)
            except FileNotFoundError as e:
                return False, f"{e}\n"
        pedidas = re.findall(r'^#pragma comment\(lib, "([^"]+)"\)', text, re.M)
        if sistema == "windows":
            libs = [x for x in libs if not (x[2:] in pedidas and linked and not system_lib(x[2:], sistema, cpu))]
        else:
            libs += own_libs(pedidas, linked, tmp, sistema, cpu)
        try:
            est = estaticas(sistema, cpu, ssl="SSL_CTX_new(" in text, sdl=gui or gl or kit or audio)
        except FileNotFoundError as e:
            return False, f"{e}\n"
        r = subprocess.run([compiler, *link_flags(sistema, cpu), *subsystem_flags(sistema, ventanas), *est,
                            *os.environ.get("DASH_CFLAGS", "").split(), *objs, *libs, *viejo_libs(sistema, cpu), "-lm", "-o", str(exe)], capture_output=True,
                           text=True)
        if r.returncode:
            return False, r.stderr
    return True, ""


def build_direct(src, exe, memcheck=False, sistema="linux", cpu="x64"):
    """Por el compilador directo (dashc-x64: fase E2), sin C: el objeto del programa (ELF; en Windows, COFF), enlazado
    con el runtime de dashc para el escritorio (dashc/runtime/dashos/build.py --anfitrion) y la libc; devuelve (ok,
    mensajes)"""
    sys.path.insert(0, str(REPO / "dashc" / "runtime" / "dashos"))
    import build as rt_build
    dashc = REPO / "dashc" / (("dashc-a64" if cpu == "arm64" else f"dashc-{cpu}") + (".exe" if os.name == "nt" else ""))
    if not dashc.exists():
        return False, f"falta {dashc.name}: make -C dashc {dashc.name}\n"
    try:
        compiler = cc(sistema, cpu)
    except FileNotFoundError as e:
        return False, f"{e}\n"
    with tempfile.TemporaryDirectory() as tmp:
        o = Path(tmp) / "prog.o"
        links = Path(tmp) / "enlaces.txt"     # (lo de @link, que dashc escribe ahí)
        r = subprocess.run([str(dashc), str(src), "-o", str(o), "--enlaces", str(links),
                            *(["--memcheck"] if memcheck else []),
                            *(["--windows"] if sistema == "windows" else []),
                            *(["--escritorio"] if cpu == "arm64" else [])], cwd=REPO, capture_output=True, text=True)
        if r.returncode:
            return False, r.stdout + r.stderr
        ok, linked = link_inputs([str(REPO / f) for f in links.read_text().split("\n")[:-1]] if links.exists() else [],
                                 tmp, sistema, cpu)
        if not ok:
            return False, linked
        # con ventanas o gráficos (lo que pide el objeto: api.c de ventanas o builtins de portables_gui.txt), el
        # runtime con intuition y graphics imitadas sobre SDL3 (fase E4)
        gui = _direct_gui(o, sistema, cpu)
        kit = _direct_kit(o)                            # (mui_*: las ventanas del kit de DashOS, E12a)
        with _lib_lock:
            try:
                rt = rt_build.build(memcheck, host=f"{sistema}-{cpu}", gui=gui, tls=_direct_tls(o))
            except SystemExit as e:
                return False, f"{e}\n"
        plats = []
        primero = []
        amiga = REPO / "runtime" / "anfitrion" / "amiga"
        for p in (plat_sources(sistema) + ([REPO / "runtime" / "anfitrion" / "kit_ventanas.c"] if kit else []) +
                  (gui_sources(sistema) + [amiga / "amiga_gl.c", amiga / "amiga_faltan.c", amiga / "amiga_audio.c"] if gui else [])):
            po = Path(tmp) / (p.stem + ".o")
            r = subprocess.run([compiler, *cflags(sistema, cpu), "-I" + str(REPO / "runtime" / "anfitrion"), "-c",
                                str(p), "-o", str(po)], capture_output=True, text=True)
            if r.returncode:
                return False, r.stderr
            plats.append(str(po))
        # (imgdec y fontweb antes que fdlibm y zlib; de una .a solo se saca lo que se usa: font_from_ttf...)
        libs = [str(library(n, sistema, cpu)) for n in ("ryu", "imgdec", "fontweb", "fdlibm", "zlib")]
        extra = [str(win_resource(cpu)), f"-L{win_libz(cpu)}", "-lws2_32", "-lcrypt32", "-l:libwinpthread.a"] \
            if sistema == "windows" else []
        if kit:
            # (las dash_ui_* son débiles en el runtime: sin pedirlas, el enlazador no saca nada de la biblioteca;
            # en Windows, una -u por cada una, que lld no tiene --undefined-glob)
            try:
                kit_lib = kit_c(sistema, cpu)
            except FileNotFoundError as e:
                return False, f"{e}\n"
            if sistema == "windows":
                # (en el runtime son "weak externals" de COFF, y una -u no los saca de la biblioteca: un objeto que las
                # pide de verdad, las que hay en el kit)
                hay = subprocess.run(["llvm-nm", "--defined-only", str(kit_lib)], capture_output=True, text=True).stdout
                names = [n for n in _dash_ui_names() if re.search(rf" T {n}$", hay, re.M)]
                pide = Path(tmp) / "kit_pide.c"
                pide.write_text("".join(f"extern void {n}(void);\n" for n in names) +
                                "void *const _dash_ui_pide[] = {" + ", ".join(f"(void *){n}" for n in names) + "};\n")
                r = subprocess.run([compiler, *cflags(sistema, cpu), "-c", str(pide), "-o", str(pide.with_suffix(".o"))],
                                   capture_output=True, text=True)
                if r.returncode:
                    return False, r.stderr
                # (y antes que el runtime: con el kit leído después de las "weak", lld ya no lo saca)
                primero += [str(pide.with_suffix(".o")), str(kit_lib)]
            else:
                extra += ["-Wl,--undefined-glob=dash_ui_*", str(kit_lib)]
            extra += ["-lSDL3"] if sistema != "windows" else ["-l:libunwind.a"]
        if _direct_tls(o):
            try:
                extra += tls_libs(sistema)
            except FileNotFoundError as e:
                return False, f"{e}\n"
        if sistema == "windows" and (gui or kit):
            try:
                extra += sdl3_windows_link(exe)
            except FileNotFoundError as e:
                return False, f"{e}\n"
        # (en Windows también: @extern("js") de Tachyon pide libjs.a, que no existe; su C va en lo de @link)
        extra += own_libs(deplibs(o, sistema), linked, tmp, sistema, cpu)
        # (--gc-sections: sin lo del runtime que el programa no usa: dashc/runtime/dashos/build.py)
        try:
            est = estaticas(sistema, cpu, ssl=_direct_tls(o), sdl=gui or kit)
        except FileNotFoundError as e:
            return False, f"{e}\n"
        r = subprocess.run([compiler, *link_flags(sistema, cpu), *subsystem_flags(sistema, kit or _direct_ventanas(o, sistema, cpu)),
                            *est, "-Wl,--gc-sections", str(o), *primero, *linked, str(rt), *plats, *libs, str(rt),
                            *extra, *viejo_libs(sistema, cpu), "-lm", *os.environ.get("DASH_LDFLAGS", "").split(),
                            "-o", str(exe)], capture_output=True, text=True)
        if os.environ.get("DASH_GUARDAR_O"):
            import shutil; shutil.copy(o, os.environ["DASH_GUARDAR_O"])
        if r.returncode:
            return False, r.stderr
    return True, ""


def _direct_gui(obj, sistema, cpu):
    """¿El objeto de dashc pide algo de ventanas o gráficos? (sus símbolos sin definir)"""
    gui_file = out_dir(sistema, cpu) / "portables_gui.txt"
    if not gui_file.exists():
        sys.path.insert(0, str(REPO / "dashc" / "runtime" / "dashos"))
        import build as rt_build
        rt_build.portables(f"{sistema}-{cpu}")
    names = {"db_" + n for n in gui_file.read_text().split()} | {"dl_window_open", "dl_event_next", "dl_win_member"}
    r = subprocess.run(["llvm-nm", "-u", str(obj)], capture_output=True, text=True)
    return any(ln.split()[-1] in names for ln in r.stdout.splitlines() if ln.strip())


def _direct_ventanas(obj, sistema, cpu):
    """¿Abre ventanas o dibuja? Como _direct_gui, sin el sonido (sound_*, tone_play): un programa que solo suena sigue
    siendo de consola en Windows"""
    if not _direct_gui(obj, sistema, cpu):
        return False
    gui_file = out_dir(sistema, cpu) / "portables_gui.txt"
    names = {"db_" + n for n in gui_file.read_text().split() if not n.startswith(("sound_", "tone_"))} | \
        {"dl_window_open", "dl_event_next", "dl_win_member"}
    r = subprocess.run(["llvm-nm", "-u", str(obj)], capture_output=True, text=True)
    return any(ln.split()[-1] in names for ln in r.stdout.splitlines() if ln.strip())


def _direct_kit(obj):
    """¿El objeto de dashc usa mui_* (las ventanas del kit de DashOS)?"""
    r = subprocess.run(["llvm-nm", "-u", str(obj)], capture_output=True, text=True)
    return any(ln.split()[-1].startswith("db_mui_") for ln in r.stdout.splitlines() if ln.strip())


def _direct_tls(obj):
    """¿El objeto de dashc usa TLS? Entonces va con el runtime que la lleva (dashc_rt_tls.a: los builtins de
    portables_tls.txt) y el OpenSSL del sistema (E12c)"""
    r = subprocess.run(["llvm-nm", "-u", str(obj)], capture_output=True, text=True)
    return any(ln.split()[-1].startswith(("db_tls_", "db_net_bg_open_tls")) for ln in r.stdout.splitlines() if ln.strip())


def openssl_mingw():
    """OpenSSL para Windows (E12d; Windows no lo trae): el paquete clang64 de MSYS2 (mingw-w64-clang-x86_64-openssl)
    extraído en ~/.local/opt/openssl-mingw, o $DASH_OPENSSL_MINGW; su cajón clang64 (include, lib), o None"""
    if os.environ.get("DASH_OPENSSL_MINGW"):
        return Path(os.environ["DASH_OPENSSL_MINGW"])
    if (TERCEROS / "openssl-mingw" / "lib" / "libssl.a").exists():
        return TERCEROS / "openssl-mingw"
    d = Path.home() / ".local" / "opt" / "openssl-mingw" / "clang64"
    return d if (d / "lib" / "libssl.a").exists() else None


def tls_libs(sistema="linux"):
    """OpenSSL para TLS: en Linux, el del sistema (E12c); en Windows, el de openssl_mingw() enlazado dentro del .exe,
    con lo que pide de Win32 (E12d)"""
    if sistema != "windows":
        return ["-lssl", "-lcrypto"]
    o = openssl_mingw()
    if not o:
        raise FileNotFoundError("falta OpenSSL para mingw (mingw-w64-clang-x86_64-openssl de MSYS2 en "
                                "~/.local/opt/openssl-mingw, o DASH_OPENSSL_MINGW)")
    return [f"-L{o / 'lib'}", "-l:libssl.a", "-l:libcrypto.a", "-lws2_32", "-lcrypt32", "-lbcrypt", "-luser32",
            "-ladvapi32"]


def _dash_ui_names():
    """Las dash_ui_* que nombra el runtime de MUI de DashOS (compiler/codegen.py)"""
    text = (REPO / "compiler" / "codegen.py").read_text()
    return sorted(set(re.findall(r"\bdash_ui_\w+(?=\()", text)))


def _no_core():
    import resource
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))


def _dlls(exe):
    """Las DLL junto al .exe (SDL3.dll de los programas con ventanas): van con él"""
    return sorted(Path(exe).parent.glob("*.dll"))


# Quien cuida la pantalla de wine: la abre, dice su número y espera. Cuando este programa acaba (también si lo matan, que
# su tubería se cierra igual) para los programas de ese wine que queden, la pantalla, y borra la carpeta
_GUARDA_WINE = """Xvfb -displayfd "$1" -screen 0 1920x1200x24 -nolisten tcp >/dev/null 2>&1 &
x=$!
read fin
wineserver -k >/dev/null 2>&1
kill $x 2>/dev/null
wait $x 2>/dev/null
rm -rf "$WINEPREFIX"
"""
_wine = {}
_wine_uno = threading.Lock()


def entorno_wine():
    """El entorno para wine, sin enseñar nada en la pantalla del usuario: una pantalla virtual (Xvfb) y una carpeta de wine
    propias, las mismas para todo lo que lance este programa (un wineserver que ya esté en marcha en ~/.wine abriría las
    ventanas en la suya). Sin Xvfb, sin pantalla"""
    with _wine_uno:
        if not _wine:
            env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")}
            cajon = Path("~/.cache/dash-anfitrion/wine").expanduser()
            cajon.mkdir(parents=True, exist_ok=True)
            # (mscoree y mshtml: que no pregunte si instala Mono y Gecko)
            env.update(WINEPREFIX=tempfile.mkdtemp(prefix="w-", dir=cajon), WINEDEBUG="-all", WINEDLLOVERRIDES="mscoree,mshtml=")
            if shutil.which("Xvfb"):
                r, w = os.pipe()
                # (en su propia sesión: el Ctrl+C de la terminal no lo para antes de limpiar)
                guarda = subprocess.Popen(["sh", "-c", _GUARDA_WINE, "sh", str(w)], env=env, stdin=subprocess.PIPE, pass_fds=(w,),
                                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
                os.close(w)
                with os.fdopen(r) as f:
                    env["DISPLAY"] = ":" + f.readline().strip()
                atexit.register(lambda: (guarda.stdin.close(), guarda.wait()))
            else:
                atexit.register(shutil.rmtree, env["WINEPREFIX"], ignore_errors=True)
                atexit.register(subprocess.run, ["wineserver", "-k"], env=env, capture_output=True)
            # (hecha de una vez, antes de que la usen varios)
            subprocess.run(["wineboot", "-i"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300)
            _wine.update(env)
        return dict(_wine)


def run_windows(exe, timeout=30, cwd=None, env=None, args=(), stdin=None):
    """Un .exe con wine: el de este PC (en una pantalla virtual: entorno_wine) o, si no hay, el de $DASH_WINE_HOST por ssh
    (pegaso); (código, salida, errores). Por ssh, el cajón cwd se copia allí (y vuelve) y sus rutas en env se cambian por las de allí: wine ve
    las rutas de Unix por la unidad Z:"""
    env = dict(env or {})
    # (stdin: lo que va a la entrada del programa; por ssh, por la de ssh)
    data = Path(stdin).read_bytes() if stdin else b""
    if os.environ.get("DASH_WINDOWS_SSH"):
        return run_windows_ssh(exe, timeout, cwd, env, args, data)
    if shutil.which("wine"):
        r = subprocess.run(["wine", str(Path(exe).resolve()), *args], capture_output=True, timeout=timeout,
                           cwd=cwd, env=dict(entorno_wine(), **env), input=data)
    else:
        host = os.environ.get("DASH_WINE_HOST")
        if not host:
            return 127, "", "falta wine (o DASH_WINE_HOST, un equipo con wine por ssh)\n"
        import shlex
        import uuid
        d = f"/tmp/dash-wine-{uuid.uuid4().hex[:10]}"
        name = Path(exe).name
        where = d
        subprocess.run(["ssh", host, f"mkdir -p {d}"], check=True, timeout=30)
        subprocess.run(["scp", "-q", str(exe), *map(str, _dlls(exe)), f"{host}:{d}/"], check=True, timeout=60)
        if cwd:
            where = f"{d}/{Path(cwd).name}"
            subprocess.run(["scp", "-q", "-r", str(cwd), f"{host}:{d}/"], check=True, timeout=60)
            env = {k: v.replace(str(cwd), where) for k, v in env.items()}
        # (el locale de Unix lo usa wine para los nombres de fichero: uno que exista allí; el programa toma el
        # idioma de Windows, que wine saca de él)
        env.update({k: "C.UTF-8" for k in ("LC_ALL", "LANG") if k in env})
        sets = " ".join(f"{k}={shlex.quote(v)}" for k, v in env.items())
        cmd = f"cd {where} && env WINEDEBUG=-all {sets} timeout {int(timeout)} wine {d}/{name} " + \
              " ".join(shlex.quote(a) for a in args) + f"; rc=$?; rm -rf {d}; exit $rc"
        r = subprocess.run(["ssh", host, cmd], capture_output=True, timeout=timeout + 30, input=data)
    fix = lambda b: b.decode("utf-8", "replace").replace("\r\n", "\n")
    return r.returncode, fix(r.stdout), fix(r.stderr)


def run_windows_ssh(exe, timeout, cwd, env, args, data=b""):
    """Un .exe en un Windows de verdad por ssh: $DASH_WINDOWS_SSH son las opciones de ssh y el equipo ("-F
    ~/.cache/dash-emu/win11/ssh_config win11", docs/DASH3_LOOP.md). El shell de allí es cmd; todo va en un cajón
    dash-XXXX del usuario, que se borra al acabar"""
    import shlex
    import uuid
    ssh = shlex.split(os.path.expanduser(os.environ["DASH_WINDOWS_SSH"]))
    opts, host = ssh[:-1], ssh[-1]
    d = f"dash-{uuid.uuid4().hex[:10]}"
    name = Path(exe).name
    subprocess.run(["ssh", *opts, host, f"mkdir {d}"], check=True, timeout=30, capture_output=True)
    subprocess.run(["scp", "-q", *opts, str(exe), *map(str, _dlls(exe)), f"{host}:{d}/"], check=True, timeout=60)
    where = d
    if cwd:
        where = f"{d}\\{Path(cwd).name}"
        subprocess.run(["scp", "-q", "-r", *opts, str(cwd), f"{host}:{d}/"], check=True, timeout=60)
    raton = env.pop("DASH_RATON", None)       # (órdenes de tools/windows/raton.c: clics y teclas en el escritorio)
    if raton:
        subprocess.run(["scp", "-q", *opts, str(raton_exe()), f"{host}:{d}/"], check=True, timeout=60)
    home = "%USERPROFILE%\\" + where
    sets = "".join(f'set "{k}={v.replace(str(cwd), home) if cwd else v}" & ' for k, v in env.items()
                   if k not in ("LC_ALL", "LANG", "LANGUAGE"))
    quoted = " ".join('"' + a.replace('"', '\\"') + '"' if (" " in a or not a) else a for a in args)
    if os.environ.get("DASH_WINDOWS_DESKTOP") and env.get("SDL_VIDEO_DRIVER") == "windows":   # (ventanas de verdad)
        with _escritorio:     # (de una en una: las ventanas a la vez se quitan el foco, y los clics van a otra)
            return _run_windows_desktop(ssh, d, where, name, sets, quoted, timeout, raton)
    cmd = (f'cmd /v:on /c "cd /d %USERPROFILE%\\{where} & {sets}%USERPROFILE%\\{d}\\{name} {quoted} & '
           f'set RC=!errorlevel! & cd /d %USERPROFILE% & rmdir /s /q {d} & exit !RC!"')
    r = subprocess.run(["ssh", *opts, host, cmd], capture_output=True, timeout=timeout + 30, input=data)
    fix = lambda b: b.decode("utf-8", "replace").replace("\r\n", "\n")
    return r.returncode, fix(r.stdout), fix(r.stderr)


_escritorio = threading.Lock()


def raton_exe():
    """tools/windows/raton.c compilado (en ~/.cache/dash-emu), para los tests de ventanas nativas de Windows"""
    src = REPO / "tools" / "windows" / "raton.c"
    exe = Path.home() / ".cache" / "dash-emu" / "raton.exe"
    if not exe.exists() or exe.stat().st_mtime < src.stat().st_mtime:
        exe.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run([cc("windows"), "-O2", "-o", str(exe), str(src), "-luser32"], check=True)
    return exe


def _run_windows_desktop(ssh, d, where, name, sets, quoted, timeout, raton=None):
    """Lo de run_windows_ssh, en la sesión de escritorio del usuario, para lo que pide ventanas de verdad
    (SDL_VIDEO_DRIVER=windows) con DASH_WINDOWS_DESKTOP=1 (el equipo entra solo, con AutoAdminLogon): por ssh no hay
    escritorio, y OpenGL sin él no deja leer sus píxeles. Una tarea programada
    interactiva ejecuta un .bat que deja la salida, los errores y el código en ficheros del cajón"""
    import time
    opts, host = ssh[:-1], ssh[-1]
    task = f"dash-{d}"
    lineas = sets.replace(" & ", "\r\n")       # (sin \ dentro de la f-string: Python 3.10)
    bat = (f'@echo off\r\nchcp 65001 >nul\r\ncd /d %USERPROFILE%\\{where}\r\n{lineas}'
           + (f'start "" %USERPROFILE%\\{d}\\raton.exe {raton}\r\n' if raton else '') +
           f'%USERPROFILE%\\{d}\\{name} {quoted} > %USERPROFILE%\\{d}\\out.txt 2> %USERPROFILE%\\{d}\\err.txt\r\n'
           f'echo !errorlevel! > %USERPROFILE%\\{d}\\rc.tmp\r\nmove /y %USERPROFILE%\\{d}\\rc.tmp %USERPROFILE%\\{d}\\rc.txt >nul\r\n')
    bat = bat.replace("@echo off\r\n", "@echo off\r\nsetlocal enabledelayedexpansion\r\n", 1)
    with tempfile.TemporaryDirectory() as tmp:
        (Path(tmp) / "run.bat").write_bytes(bat.encode("utf-8"))
        subprocess.run(["scp", "-q", *opts, str(Path(tmp) / "run.bat"), f"{host}:{d}/"], check=True, timeout=60)
    ps = (f"$a = New-ScheduledTaskAction -Execute $env:USERPROFILE\\{d}\\run.bat; "
          f"$p = New-ScheduledTaskPrincipal -UserId $env:USERNAME -LogonType Interactive; "
          f"$s = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries; "
          f"Register-ScheduledTask -TaskName {task} -Action $a -Principal $p -Settings $s -Force | Out-Null; "
          f"Start-ScheduledTask -TaskName {task}")
    subprocess.run(["ssh", *opts, host, f'powershell -NoProfile -Command "{ps}"'], check=True, timeout=60,
                   capture_output=True)
    fix = lambda b: b.decode("utf-8", "replace").replace("\r\n", "\n")
    end = time.monotonic() + timeout
    rc = None
    while time.monotonic() < end:
        time.sleep(1)
        r = subprocess.run(["ssh", *opts, host, f"type {d}\\rc.txt"], capture_output=True, timeout=30)
        if r.returncode == 0 and r.stdout.strip():
            rc = int(r.stdout.strip())
            break
    out = subprocess.run(["ssh", *opts, host, f"type {d}\\out.txt"], capture_output=True, timeout=30).stdout
    err = subprocess.run(["ssh", *opts, host, f"type {d}\\err.txt"], capture_output=True, timeout=30).stdout
    # (schtasks /end acaba el .bat, no el programa: si sigue vivo, se mata)
    subprocess.run(["ssh", *opts, host, f'cmd /c "schtasks /end /tn {task} & taskkill /f /im {name} & taskkill /f /im raton.exe & '
                    f'schtasks /delete /f /tn {task} & rmdir /s /q {d}"'], capture_output=True, timeout=60)
    if rc is None:
        raise subprocess.TimeoutExpired(name, timeout)
    return rc, fix(out), fix(err)


def run(exe, timeout=30, cwd=None, env=None, args=(), stdin=None):
    """Lo ejecuta (con esos argumentos): (código, salida, errores). stdin: un fichero que va a su entrada (sin él, la
    entrada está vacía)"""
    if str(exe).endswith(".exe"):
        return run_windows(exe, timeout, cwd, env, args, stdin)
    env = dict(os.environ, **(env or {}))
    cmd = [str(Path(exe).resolve()), *args]
    with open(exe, "rb") as f:
        arm64 = f.read(20)[18:20] == b"\xb7\x00"       # (e_machine de ELF: EM_AARCH64)
    if arm64 and cpu_pc() != "arm64":
        # (ARM64 en un PC: con qemu-aarch64 y las bibliotecas de tools/sysroot_linux.py)
        env.setdefault("QEMU_LD_PREFIX", str(sysroot("linux", "arm64")))
        cmd = ["qemu-aarch64", *cmd]
    # (la salida, a ficheros y no a tuberías, y en un grupo de procesos propio: lo que el programa lanza y deja vivo,
    # como el "objetivo" de test_mui_canvas_drag_lento, hereda su salida; con tuberías, esperarlas colgaba la batería.
    # Al acabar el programa, o al pasarse de tiempo, se cierra todo el grupo)
    import signal
    with tempfile.TemporaryFile() as fo, tempfile.TemporaryFile() as fe:
        fi = open(stdin, "rb") if stdin else subprocess.DEVNULL
        try:
            p = subprocess.Popen(cmd, stdin=fi, stdout=fo, stderr=fe, preexec_fn=_no_core, start_new_session=True,
                                 cwd=cwd, env=env)
        finally:
            if stdin:
                fi.close()
        try:
            p.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            os.killpg(p.pid, signal.SIGKILL)
            p.wait()
            raise
        finally:
            try:
                os.killpg(p.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
        fo.seek(0)
        fe.seek(0)
        return p.returncode, fo.read().decode("utf-8", "replace"), fe.read().decode("utf-8", "replace")


def main():
    if sys.argv[1:2] == ["--glibc-viejo"]:
        # (para el C de otros, como el de Tachyon: tools/build_anfitrion.sh; "linux-arm64" o "linux-x64")
        h = glibc_viejo(sys.argv[2].split("-")[1] if len(sys.argv) > 2 else cpu_pc())
        print(f"-include {h}" if h else "")
        return
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("-o")
    ap.add_argument("--memcheck", action="store_true")
    ap.add_argument("--directo", action="store_true", help="por el compilador directo (dashc-x64), sin C")
    ap.add_argument("--windows", action="store_true", help="un .exe de Windows (llvm-mingw), ejecutado con wine")
    ap.add_argument("--arm64", action="store_true", help="Linux ARM64 (en un PC, con qemu-aarch64)")
    a = ap.parse_args()
    sistema = "windows" if a.windows else "linux"
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(a.o) if a.o else Path(tmp) / ("prog.exe" if a.windows else "prog")
        ok, msg = (build_direct if a.directo else build)(Path(a.src).resolve(), exe.resolve(), memcheck=a.memcheck,
                                                         sistema=sistema, cpu="arm64" if a.arm64 else cpu_pc())
        if not ok:
            sys.exit(msg)
        rc, out, err = run(exe)
        sys.stdout.write(out)
        sys.stderr.write(err)
        sys.exit(rc)


if __name__ == "__main__":
    temporales.preparar()
    main()
