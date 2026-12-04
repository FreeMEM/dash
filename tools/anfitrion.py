#!/usr/bin/env python3
"""Dash para un sistema de escritorio (Dash 3.0, docs/DASH3_LOOP.md): compila un programa por el camino de C con el
clang del sistema y su libc (runtime/anfitrion: DASH_PLAT_POSIX), y lo ejecuta.

    python3 tools/anfitrion.py prog.dash            # compila para este PC, ejecuta y enseña la salida
    python3 tools/anfitrion.py prog.dash -o prog    # además deja el ejecutable

El C es el mismo que el de DashOS (DASH_TARGET=dashos: punteros de 64 bits, textos en UTF-8); cambia la plataforma
de debajo. Por ahora, Linux x86-64 (el del PC)."""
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
sys.path.insert(0, str(REPO))

CFLAGS = ["-O2", "-fno-strict-aliasing", "-fno-delete-null-pointer-checks", "-fwrapv",
          "-Wno-unknown-attributes", "-Wno-pointer-sign", "-Wno-dangling-else", "-Wno-parentheses",
          "-Werror=implicit-function-declaration", "-Werror=int-conversion",
          "-Werror=pointer-to-int-cast", "-Werror=int-to-pointer-cast", "-Werror=incompatible-pointer-types",
          "-I" + str(REPO / "runtime" / "anfitrion" / "include"), "-I" + str(RT), "-DDASH_PLAT_POSIX"]


# el enlace: lld (lee .deplibs: las librerías del sistema de @extern) y la pila sin ejecutar
LINK = ["-fuse-ld=lld", "-Wl,-z,noexecstack"]


def cflags(sistema="linux", cpu="x64"):
    """Las opciones de clang para ese sistema y procesador (hoy, el del PC)"""
    return CFLAGS


def out_dir(sistema="linux", cpu="x64"):
    return REPO / "build" / "anfitrion" / f"{sistema}-{cpu}"


_lib_lock = threading.Lock()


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
        newest = max(p.stat().st_mtime for p in sources + list(src_dir.rglob("*.h")) + list(RT.rglob("*.h")) +
                     [Path(__file__)])
        if lib.exists() and lib.stat().st_mtime >= newest:
            return lib
        flags = [f for f in cflags(sistema, cpu) if not f.startswith("-Werror")] + spec["defines"] + [f"-I{src_dir}"]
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
        for f, defs in ((c, ["-DDASH_MEMCHECK"] if memcheck else []), (RT / "plat.c", [])):
            o = Path(tmp) / (f.stem + ".o")
            r = subprocess.run(["clang", *cflags(sistema, cpu), *defs, "-c", str(f), "-o", str(o)],
                               capture_output=True, text=True)
            if r.returncode:
                return False, r.stderr.replace(str(c), "prog.c")
            objs.append(str(o))
        from compiler.clibs import LIBRARIES, uses_library
        objs += [str(library(n, sistema, cpu)) for n in LIBRARIES if uses_library(n, text)]
        r = subprocess.run(["clang", *LINK, *objs, "-lm", "-o", str(exe)], capture_output=True, text=True)
        if r.returncode:
            return False, r.stderr
    return True, ""


def build_direct(src, exe, memcheck=False, sistema="linux", cpu="x64"):
    """Por el compilador directo (dashc-x64: fase E2), sin C: el objeto ELF del programa, enlazado con el runtime de
    dashc para el escritorio (dashc/runtime/dashos/build.py --anfitrion) y la libc; devuelve (ok, mensajes)"""
    sys.path.insert(0, str(REPO / "dashc" / "runtime" / "dashos"))
    import build as rt_build
    dashc = REPO / "dashc" / f"dashc-{cpu}"
    if not dashc.exists():
        return False, f"falta {dashc.name}: make -C dashc {dashc.name}\n"
    with tempfile.TemporaryDirectory() as tmp:
        o = Path(tmp) / "prog.o"
        r = subprocess.run([str(dashc), str(src), "-o", str(o), *(["--memcheck"] if memcheck else [])],
                           cwd=REPO, capture_output=True, text=True)
        if r.returncode:
            return False, r.stdout + r.stderr
        with _lib_lock:
            rt = rt_build.build(memcheck, host=f"{sistema}-{cpu}")
        plat = Path(tmp) / "plat.o"
        r = subprocess.run(["clang", *cflags(sistema, cpu), "-c", str(RT / "plat.c"), "-o", str(plat)],
                           capture_output=True, text=True)
        if r.returncode:
            return False, r.stderr
        libs = [str(library(n, sistema, cpu)) for n in ("ryu", "fdlibm", "zlib")]
        r = subprocess.run(["clang", *LINK, str(o), str(rt), str(plat), *libs, str(rt), "-lm",
                            "-o", str(exe)], capture_output=True, text=True)
        if r.returncode:
            return False, r.stderr
    return True, ""


def _no_core():
    import resource
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))


def run(exe, timeout=30, cwd=None, env=None, args=()):
    """Lo ejecuta (con esos argumentos): (código, salida, errores)"""
    r = subprocess.run([str(Path(exe).resolve()), *args], capture_output=True, timeout=timeout, preexec_fn=_no_core,
                       cwd=cwd, env=dict(os.environ, **(env or {})))
    return r.returncode, r.stdout.decode("utf-8", "replace"), r.stderr.decode("utf-8", "replace")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("-o")
    ap.add_argument("--memcheck", action="store_true")
    ap.add_argument("--directo", action="store_true", help="por el compilador directo (dashc-x64), sin C")
    a = ap.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(a.o) if a.o else Path(tmp) / "prog"
        ok, msg = (build_direct if a.directo else build)(Path(a.src).resolve(), exe.resolve(), memcheck=a.memcheck)
        if not ok:
            sys.exit(msg)
        rc, out, err = run(exe)
        sys.stdout.write(out)
        sys.stderr.write(err)
        sys.exit(rc)


if __name__ == "__main__":
    main()
