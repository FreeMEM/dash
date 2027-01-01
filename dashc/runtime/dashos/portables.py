#!/usr/bin/env python3
"""Qué builtins de Dash se pueden usar en DashOS hoy: para cada uno, un programa que lo llama, transpilado para
DashOS (DASH_TARGET=dashos) y compilado con clang como lo hace tools/dashos_run.py. Los que compilan van en
build/dashos/portables.txt (runtime/dashos/build.py los mete en el runtime del camino directo).

    python3 dashc/runtime/dashos/portables.py
    python3 dashc/runtime/dashos/portables.py --anfitrion linux-x64   # los del escritorio (Dash 3.0), con la libc
"""
import concurrent.futures as cf
import os
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO))
sys.path.insert(0, str(REPO / "dashc" / "runtime"))
sys.path.insert(0, str(REPO / "tools"))
import gen_lib  # noqa: E402
import dashos_run  # noqa: E402
import anfitrion  # noqa: E402

HOST = sys.argv[sys.argv.index("--anfitrion") + 1] if "--anfitrion" in sys.argv else ""


GUI_INCLUDE = '#include "amiga/amiga_gui.h"'
GL_INCLUDE = '#include "amiga/amiga_gl.h"'       # (gl_*, fase E5: van con los de ventanas)
AUDIO_INCLUDE = '#include "amiga/amiga_audio.h"'  # (sound_*, E12e: Paula sobre SDL3, también con los de ventanas)


def try_one(name, b, tmp):
    """0 si no compila; 1 si compila; 2 si compila con intuition y graphics imitadas (amiga_gui.h, fase E4 de Dash
    3.0): van en el runtime de los programas con ventanas"""
    # (TLS en el escritorio: en un runtime de un solo objeto, la tabla de limpiezas la deja viva en todos los programas,
    # y todos pedirían libssl; en el Amiga lo evita hunk.c. Va en un runtime aparte, el de los que la usan: 3. En
    # Windows, con el OpenSSL de MSYS2 si está: anfitrion.openssl_mingw)
    tls = name.startswith("tls_") or name == "net_bg_open_tls"
    # (en DashOS mismo aún no hay: tls_connect da -1, codegen.DASHOS_STUBBED, y va con los demás)
    if tls and HOST.startswith("windows") and not anfitrion.openssl_mingw():
        return 0
    # (las fuentes web, en DashOS mismo no: runtime/fontweb aún no compila para él, y su limpieza al salir las pediría
    # en todos los programas)
    if not HOST and (name == "font_from_ttf" or name.startswith("font_ttf_")):
        return 0
    d = Path(tempfile.mkdtemp(dir=tmp))
    src = d / "p.dash"
    src.write_text("Main\n    " + f"{name}({', '.join('0' for _ in b.params)})\n" + "end\n", encoding="utf-8")
    c = d / "p.c"
    r = subprocess.run([sys.executable, "-m", "compiler.main", str(src), "-o", str(c)], cwd=REPO,
                       env=dict(os.environ, DASH_TARGET="dashos", **({"DASH_HOST": HOST.split("-")[0]} if HOST else {})),
                       capture_output=True, text=True)
    if r.returncode:
        return 0
    flags = anfitrion.cflags(*HOST.split("-")) if HOST else dashos_run.CFLAGS
    cc = anfitrion.cc(*HOST.split("-")) if HOST else "clang"         # (Windows: el de llvm-mingw)
    text = c.read_text(encoding="latin-1")
    # (en DashOS mismo también, sin pantalla: E12a C3)
    gui = GUI_INCLUDE in text or GL_INCLUDE in text or AUDIO_INCLUDE in text
    extra = ["-I" + str(REPO / "runtime" / "anfitrion")] if gui else []
    r = subprocess.run([cc, *flags, *extra, "-c", str(c), "-o", str(d / "p.o")], capture_output=True)
    return 0 if r.returncode else 3 if tls and HOST else 2 if gui else 1


def main():
    bs = gen_lib.builtins(dashos=True)
    with tempfile.TemporaryDirectory() as tmp, cf.ThreadPoolExecutor(os.cpu_count()) as ex:
        res = dict(zip(bs, ex.map(lambda n: try_one(n, bs[n], tmp), bs)))
    ok = sorted(n for n, v in res.items() if v == 1)
    gui = sorted(n for n, v in res.items() if v == 2)
    out = (anfitrion.out_dir(*HOST.split("-")) if HOST else REPO / "build" / "dashos") / "portables.txt"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(ok) + "\n")
    out.with_name("portables_gui.txt").write_text("\n".join(gui) + "\n")
    out.with_name("portables_tls.txt").write_text("".join(n + "\n" for n, v in sorted(res.items()) if v == 3))
    print(f"{len(ok)} de {len(bs)} builtins compilan para DashOS: {out}; {len(gui)} más con ventanas o gráficos")


if __name__ == "__main__":
    import temporales
    temporales.preparar()
    main()
