#!/usr/bin/env python3
"""Compila un programa Dash para DashOS por el camino de C (docs/AARCH64_LOOP.md, fase A2) y lo ejecuta en el PC
con qemu-aarch64. Para probar: la plataforma es la de Linux (runtime/dashos/plat.c con DASH_PLAT_LINUX).

Lo nativo de DashOS es little-endian; con --be, big-endian (las bibliotecas de la caja Amiga), en qemu-aarch64_be.

    python3 tools/dashos_run.py prog.dash            # compila, ejecuta y enseña la salida
    python3 tools/dashos_run.py prog.dash -o prog    # además deja el ELF
    python3 tools/dashos_run.py prog.dash --dashos -o prog   # el ELF para DashOS de verdad (no se ejecuta)

Sale con el código del programa. Necesita clang (objetivos aarch64-none-elf y aarch64_be-none-elf), ld.lld,
qemu-aarch64 y qemu-aarch64_be."""
import argparse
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
ANF = REPO / "runtime" / "anfitrion"
sys.path.insert(0, str(REPO))
# (-ffp-contract=off: sin FMA, como el 68k, el directo y el escritorio, tools/anfitrion.py; si no, clang junta z * 50.0 +
# 40.0 en una fmadd y el resultado cambia en el último bit: test_float_literal_double)
CFLAGS = ["--target=aarch64-none-elf", "-ffreestanding", "-fno-builtin", "-O2", "-fPIE", "-ffp-contract=off",
          # con la FPU y SIMD: DashOS guarda sus registros por hilo (C28)
          "-march=armv8-a",
          "-fno-delete-null-pointer-checks", "-fno-strict-aliasing", "-Wno-unknown-attributes", "-Wno-pointer-sign",
          "-Werror=implicit-function-declaration", "-Werror=int-conversion",
          "-Werror=pointer-to-int-cast", "-Werror=int-to-pointer-cast", "-Werror=incompatible-pointer-types",
          "-I" + str(RT / "include"), "-I" + str(RT)]


def x64():
    """¿DashOS en x86-64 (Dash 3.0, E12b: ./dash --dashos --x64)? Lo dice DASH_DASHOS_CPU=x64"""
    return os.environ.get("DASH_DASHOS_CPU") == "x64"


def cflags(be=False):
    """Las opciones de clang: little-endian (lo nativo de DashOS) o big-endian (la caja Amiga); en x86-64 (E12b), con
    SSE (DashOS guarda la FPU de cada hilo con XSAVE)"""
    if x64():
        return ["--target=x86_64-none-elf", *[f for f in CFLAGS[1:] if f != "-march=armv8-a"]]
    return ["--target=aarch64_be-none-elf", *CFLAGS[1:]] if be else CFLAGS


def out_dir(be=False):
    """Donde van las bibliotecas compiladas: build/dashos (little-endian), build/dashos/be o, en x86-64, build/dashos/x64"""
    return REPO / "build" / "dashos" / ("x64" if x64() else "be" if be else "")


_lib_lock = threading.Lock()


def library(name, be=False):
    """La biblioteca del runtime (compiler/clibs.py: zlib, ryu, fdlibm...) compilada para ARM, en build/dashos/"""
    with _lib_lock:   # (tests/dashos_tests.py compila en varios hilos)
        return _library(name, be)


def _library(name, be):
    from compiler.clibs import LIBRARIES
    spec = LIBRARIES[name]
    src_dir = REPO / "runtime" / name
    out = out_dir(be)
    out.mkdir(parents=True, exist_ok=True)
    lib = out / f"{name}.a"
    sources = [src_dir / s for s in spec["sources"]]
    newest = max(p.stat().st_mtime for p in sources + list(src_dir.rglob("*.h")) + list(RT.rglob("*.h")) +
                 [Path(__file__)])
    if lib.exists() and lib.stat().st_mtime >= newest:
        return lib
    flags = [f for f in cflags(be) if not f.startswith("-Werror")] + spec["defines"] + [f"-I{src_dir}"]
    with tempfile.TemporaryDirectory() as tmp:
        objs = []
        for s in sources:
            o = Path(tmp) / (s.stem + ".o")
            subprocess.run(["clang", *flags, "-w", "-c", str(s), "-o", str(o)], check=True)
            objs.append(str(o))
        part = Path(tmp) / lib.name
        subprocess.run(["llvm-ar", "rcs", str(part), *objs], check=True)
        shutil.move(str(part), str(lib))
    return lib


def _nombre(exe):
    """El nombre del programa para plat.c (dash_plat_program_path: PROGDIR:<nombre>.tooltypes de tooltype): el del
    ejecutable, que DashOS aún no le dice al programa"""
    n = re.sub(r"[^A-Za-z0-9_.+-]", "", Path(exe).name)
    return [f'-DDASH_PROGRAMA="{n}"'] if n else []


def link_flags(entry, stack, pie):
    """Las opciones de ld.lld: un ELF estático en 0x400000 (lo que carga hoy DashOS) o, con pie, un PIE estático
    (ET_DYN sin enlazador dinámico) que se reubica solo al arrancar (_dash_relocate de plat.c) y funciona cargado en
    cualquier dirección, también por encima de 4 GB. Cada segmento en sus páginas; la pila, en PT_GNU_STACK."""
    where = ["-pie", "--no-dynamic-linker", "-z", "text"] if pie else ["--image-base=0x400000"]
    return ["-static", *where, "-e", entry, "-z", "separate-loadable-segments", "-z", f"stack-size={stack}"]


def kit_c(be=False):
    """libkit_c.a de DashOS (las ventanas de mui_*: docs/DASHOS_VENTANAS_LOOP.md): la de $DASH_KIT_C, la que deja
    `make -C kernel kit-c` en $DASHOS_DIR/build (de serie ~/Projects/dashos) o la de cargo en kit-c/. Se copia a
    build/dashos/ con el memcpy de la biblioteca dashos débil (manda el de plat.c). Devuelve (ruta, error)"""
    if be:
        return None, "las ventanas (mui_*) en DashOS son de los programas nativos, no de la caja Amiga (--be)\n"
    dashos = Path(os.environ.get("DASHOS_DIR") or Path.home() / "Projects" / "dashos")
    cands = [Path(os.environ["DASH_KIT_C"])] if os.environ.get("DASH_KIT_C") else []
    if x64():       # (E12b: el de x86-64, de cargo build --target x86_64-unknown-none en kit-c/)
        cands += [dashos / "build" / "x64" / "libkit_c.a",
                  dashos / "kit-c" / "target" / "x86_64-unknown-none" / "release" / "libkit_c.a"]
    else:
        cands += [dashos / "build" / "libkit_c.a", dashos / "kit-c" / "target" / "aarch64-unknown-none" / "release" / "libkit_c.a"]
    src = next((c for c in cands if c.exists()), None)
    if not src and (REPO / "PAQUETE").exists() and (out_dir() / "libkit_c.a").exists():
        return out_dir() / "libkit_c.a", ""     # (el que trae el paquete: tools/paquete_pc.py)
    if not src:
        return None, (f"falta libkit_c.a de DashOS para las ventanas (mui_*): make -C kernel kit-c en DashOS, o "
                      f"DASHOS_DIR / DASH_KIT_C (buscado en {', '.join(map(str, cands))})\n")
    out = out_dir() / "libkit_c.a"
    with _lib_lock:
        if not out.exists() or out.stat().st_mtime < src.stat().st_mtime:
            out.parent.mkdir(parents=True, exist_ok=True)
            part = out.with_suffix(".part")
            subprocess.run(["llvm-objcopy", "--weaken-symbol=memcpy", str(src), str(part)], check=True)
            shutil.move(str(part), str(out))
    return out, ""


# Las ventanas piden pila: el kit dibuja letras y coloca grupos con recursión
UI_STACK = 262144


def build(src, exe, linux=True, memcheck=False, pie=False, be=False):
    """Transpila y enlaza; devuelve (ok, mensajes)"""
    with tempfile.TemporaryDirectory() as tmp:
        c = Path(tmp) / "prog.c"
        env = dict(os.environ, DASH_TARGET="dashos", **({"DASH_MEMCHECK_C": "1"} if memcheck else {}))
        r = subprocess.run([sys.executable, "-m", "compiler.main", str(src), "-o", str(c)], cwd=REPO, env=env,
                           capture_output=True, text=True)
        if r.returncode:
            return False, r.stdout + r.stderr
        text = c.read_text(encoding="latin-1")
        m = re.search(r"^#define DASH_STACK (\d+)", text, re.M)
        stack = max(int(m.group(1)) if m else 16384, 16384)
        objs = []
        # (con gráficos: intuition y graphics imitadas de E4, sin pantalla: amiga_gui.c con DASH_SIN_SDL; E12a C3)
        gui = '#include "amiga/amiga_gui.h"' in text
        extra = ["-I" + str(ANF)] if gui else []
        fuentes = [(c, ["-DDASH_MEMCHECK"] if memcheck else []), (RT / "plat.c", (["-DDASH_PLAT_LINUX"] if linux else []) + _nombre(exe))]
        if gui:
            fuentes.append((ANF / "amiga" / "amiga_gui.c", ["-DDASH_SIN_SDL"]))
            fuentes.append((ANF / "amiga" / "sdl_kit.c", ["-DDASH_SIN_SDL"]))
            fuentes.append((ANF / "amiga" / "amiga_audio.c", ["-DDASH_SIN_SDL"]))   # (el sonido: sdl_kit.c sobre kit-c)
        for f, defs in fuentes:
            o = Path(tmp) / (f.stem + ".o")
            r = subprocess.run(["clang", *cflags(be), *extra, *defs, "-c", str(f), "-o", str(o)], capture_output=True, text=True)
            if r.returncode:
                return False, r.stderr.replace(str(c), "prog.c")
            objs.append(str(o))
        from compiler.clibs import LIBRARIES, uses_library
        try:
            objs += [str(library(n, be)) for n in LIBRARIES if uses_library(n, text)]
        except subprocess.CalledProcessError as e:   # (una biblioteca de C que aún no compila para DashOS)
            return False, f"una biblioteca de C aún no está en DashOS: {' '.join(map(str, e.cmd[-3:]))}\n"
        if "dash_ui_" in text:                       # (mui_*: las ventanas de kit-c)
            ui, err = kit_c(be)
            if not ui:
                return False, err
            objs += [str(ui), "--undefined-glob=dash_ui_*"]
            stack = max(stack, UI_STACK)
        elif gui:                                    # (las ventanas y pantallas de amiga_gui.c: sdl_kit.c, si hay kit-c)
            objs += _kit_c_gui(be)
            stack = max(stack, UI_STACK)
        if not linux:
            con = _kit_c_con(objs, be)
            objs += con
            stack = max(stack, UI_STACK if con else 0)
        r = subprocess.run(["ld.lld", *link_flags("_start", stack, pie), *objs, "-o", str(exe)], capture_output=True, text=True)
        if r.returncode:
            return False, r.stderr
    return True, ""


# (lo de E4 que va en DashOS; las ventanas y las pantallas, con sdl_kit.c sobre kit-c)
GUI_SOURCES = ("amiga_gui.c", "amiga_gadtools.c", "amiga_motor_amiga.c", "amiga_faltan.c", "sdl_kit.c", "amiga_audio.c")


def _kit_c_gui(be):
    """Lo que enlaza un programa con gráficos para que sus ventanas y pantallas se vean (sdl_kit.c sobre kit-c): kit-c,
    si está. Sin él (o en la caja Amiga, --be) no se enlaza nada: las dash_ui_* de sdl_kit.c son débiles y el programa
    va sin pantalla, como antes."""
    ui, _ = kit_c(be) if not be else (None, "")
    return [str(ui), "--undefined-glob=dash_ui_*"] if ui else []


def _kit_c_con(libs, be):
    """Lo que enlaza un programa para DashOS mismo para hablar con el Shell que lo lanzó (sus argumentos, lo que escribe y
    su código al acabar: dash_con_* de kit-c, en runtime/dashos/plat.c y dos.c): kit-c, si está. Sin él va al registro.
    Si solo lo quiere para eso, sin lo que no usa (--gc-sections: un programa de consola no lleva las letras)."""
    ui, _ = kit_c(be) if not be else (None, "")
    return [*([] if str(ui) in libs else [str(ui), "--gc-sections"]), "--undefined-glob=dash_con_*"] if ui else []


def _link_inputs(enlaces, obj, tmp, be):
    """Lo de @link en DashOS (el motor 3D de Dash: lib/motor3d.dash, @link "motor3d_c.o"): su C (el .c al lado del .o,
    como en el escritorio) compilado con el clang de DashOS. El nombre de @extern que va con él pide lib<nombre>
    (.deplibs del objeto): una vacía, en un cajón con su -L. Devuelve (ok, lo que se enlaza o el error)"""
    files = [REPO / f for f in enlaces.read_text().split("\n") if f] if enlaces.exists() else []
    out = []
    for i, f in enumerate(files):
        if f.suffix == ".o" and f.with_suffix(".c").is_file():
            f = f.with_suffix(".c")
        if f.suffix != ".c":
            return False, f"@link: en DashOS solo C (un .c, o un .o con su .c al lado): {f}\n"
        ob = Path(tmp) / f"link{i}_{f.stem}.o"
        r = subprocess.run(["clang", *cflags(be), "-O2", f"-I{f.parent}", "-c", str(f), "-o", str(ob)],
                           capture_output=True, text=True)
        if r.returncode:
            return False, r.stderr
        out.append(str(ob))
    if out:
        d = Path(tmp) / "sin_lib"
        sec = Path(tmp) / "deplibs"
        r = subprocess.run(["llvm-objcopy", f"--dump-section=.deplibs={sec}", str(obj), str(Path(tmp) / "x.o")],
                           capture_output=True)
        for n in (sec.read_bytes().decode(errors="replace").split("\0") if not r.returncode and sec.exists() else []):
            if n:
                d.mkdir(exist_ok=True)
                subprocess.run(["llvm-ar", "rcs", str(d / f"lib{n}.a")], check=True)
        if d.exists():
            out.append(f"-L{d}")
    return True, out


def _direct_gui(nm, rt_build):
    """¿El objeto de dashc (sus símbolos sin definir, de llvm-nm -u) pide gráficos o ventanas?"""
    names = set(rt_build.portables(None, True)) - set(rt_build.portables(None, False))
    pide = {"db_" + n for n in names} | {"dl_window_open", "dl_event_next", "dl_win_member"}
    return any(ln.split()[-1] in pide for ln in nm.splitlines() if ln.strip())


def _no_core():
    import resource
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))   # (un volcado de qemu lleva el entorno: secretos)


def build_direct(src, exe, linux=True, memcheck=False, pie=False, be=False):
    """Por el compilador directo (dashc-a64: docs/AARCH64_LOOP.md, A4; en x86-64, dashc-x64), sin C: el objeto ELF
    del programa, enlazado con el runtime de dashc para DashOS (runtime/dashos/build.py)"""
    sys.path.insert(0, str(REPO / "dashc" / "runtime" / "dashos"))
    import build as rt_build
    dashc = REPO / "dashc" / ("dashc-x64" if x64() else "dashc-a64")   # (x86-64: el de escritorio, E2; E12b)
    with tempfile.TemporaryDirectory() as tmp:
        o = Path(tmp) / "prog.o"
        enlaces = Path(tmp) / "enlaces.txt"          # (lo de @link, que dashc escribe ahí)
        r = subprocess.run([str(dashc), str(src), "-o", str(o), "--enlaces", str(enlaces),
                            *(["--memcheck"] if memcheck else []),
                            *(["--be"] if be else []), *(["--dashos"] if x64() else [])],
                           cwd=REPO, capture_output=True, text=True)
        if r.returncode:
            return False, r.stdout + r.stderr
        ok, linked = _link_inputs(enlaces, o, tmp, be)
        if not ok:
            return False, linked
        with _lib_lock:
            rt = rt_build.build(memcheck, be)
        plat = Path(tmp) / "plat.o"
        r = subprocess.run(["clang", *cflags(be), *(["-DDASH_PLAT_LINUX"] if linux else []), *_nombre(exe), "-c", str(RT / "plat.c"),
                            "-o", str(plat)], capture_output=True, text=True)
        if r.returncode:
            return False, r.stderr
        libs = [str(library(n, be)) for n in ("ryu", "fdlibm", "zlib")]
        stack = 65536
        nm = subprocess.run(["llvm-nm", "-u", str(o)], capture_output=True, text=True).stdout
        # (con gráficos: el runtime con la graphics imitada de E4, sin pantalla, y amiga_gui.c con DASH_SIN_SDL; C3)
        if not be and _direct_gui(nm, rt_build):
            with _lib_lock:
                rt = rt_build.build(memcheck, be, gui=True)
            for f in GUI_SOURCES:
                go = Path(tmp) / (Path(f).stem + ".o")
                r = subprocess.run(["clang", *cflags(be), "-I" + str(ANF), "-DDASH_SIN_SDL", "-c", str(ANF / "amiga" / f),
                                    "-o", str(go)], capture_output=True, text=True)
                if r.returncode:
                    return False, r.stderr
                libs.insert(0, str(go))
        if "db_mui_" in nm:                          # (mui_*: las ventanas de kit-c)
            ui, err = kit_c(be)
            if not ui:
                return False, err
            libs += [str(ui), "--undefined-glob=dash_ui_*"]
            stack = UI_STACK
        elif not be and _direct_gui(nm, rt_build):   # (las ventanas y pantallas de amiga_gui.c: sdl_kit.c, si hay kit-c)
            libs += _kit_c_gui(be)
            stack = UI_STACK
        if not linux:
            con = _kit_c_con(libs, be)
            libs += con
            stack = max(stack, UI_STACK if con else 0)
        r = subprocess.run(["ld.lld", *link_flags("_dash_entry", stack, pie),
                            str(o), *linked, str(rt), str(plat), *libs, str(rt), "-o", str(exe)], capture_output=True, text=True)
        if r.returncode:
            return False, r.stderr
    return True, ""


def run(exe, timeout=30, cwd=None, env=None):
    """Lo ejecuta en qemu: (código, salida, errores). env, variables de más (DASH_LANGUAGE, DASH_LOCALE_DIR...)"""
    with open(exe, "rb") as f:
        cab = f.read(20)
    be = cab[5] == 2                                   # (EI_DATA)
    x86 = cab[18] == 62 and cab[19] == 0               # (e_machine: x86-64, tal cual en el PC; E12b)
    r = subprocess.run([*([] if x86 else ["qemu-aarch64_be" if be else "qemu-aarch64"]), str(Path(exe).resolve())],
                       capture_output=True,
                       timeout=timeout, preexec_fn=_no_core, cwd=cwd, env=dict(os.environ, **(env or {})))
    return r.returncode, r.stdout.decode("utf-8", "replace"), r.stderr.decode("utf-8", "replace")   # (DashOS: UTF-8)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("-o")
    ap.add_argument("--dashos", action="store_true", help="plataforma de DashOS (no se ejecuta)")
    ap.add_argument("--memcheck", action="store_true", help="como ./dash --memcheck")
    ap.add_argument("--directo", action="store_true", help="por el compilador directo (dashc-a64), sin C")
    ap.add_argument("--pie", action="store_true", help="PIE estático: se carga en cualquier dirección")
    ap.add_argument("--be", action="store_true", help="big-endian (bibliotecas de la caja Amiga)")
    a = ap.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(a.o) if a.o else Path(tmp) / "prog"
        ok, msg = (build_direct if a.directo else build)(Path(a.src).resolve(), exe.resolve(), linux=not a.dashos,
                                                         memcheck=a.memcheck, pie=a.pie, be=a.be)
        if not ok:
            sys.exit(msg)
        if a.dashos:
            return
        rc, out, err = run(exe)
        sys.stdout.write(out)
        sys.stderr.write(err)
        sys.exit(rc)


if __name__ == "__main__":
    import temporales
    temporales.preparar()
    main()
