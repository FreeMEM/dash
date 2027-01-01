#!/usr/bin/env python3
"""El runtime de dashc para DashOS (docs/AARCH64_LOOP.md, fase A4), como build/dashos/dashc_rt.a (y
dashc_rt_mc.a, el de --memcheck); los de big-endian (--be, la caja Amiga), en build/dashos/be/.

Sale como el del 68000 (runtime/gen_lib.py): el C que genera el Dash de Python para una cocina que lo usa todo
(runtime/dashos/cocina.dash, sin ventanas), ahora para DashOS (DASH_TARGET=dashos), sin lo del programa; más las
envolturas dl_* de runtime/api.c que no tocan AmigaOS, con lo que devuelven como _DashP (un Int de C en w0 deja
la parte alta del registro sin definir, y el código de dashc usa los 64 bits); y runtime/dashos/start.c (arranque,
salida, Print). Se compila con clang como el resto de lo de DashOS (tools/dashos_run.py: sin FP ni SIMD).

    python3 runtime/dashos/build.py [--memcheck] [--be]   # (lo llama tools/dashos_run.py --directo cuando hace falta)
    python3 runtime/dashos/build.py --anfitrion linux-x64  # el de escritorio (Dash 3.0): la libc del sistema

El de escritorio (host: "linux-x64"...) sale igual, con DASH_HOST y las opciones de tools/anfitrion.py
(DASH_PLAT_POSIX), en build/anfitrion/<host>/; lleva además el main de C, que guarda los argumentos y entra en
_dashc_start.
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
DASHC = HERE.parent.parent
REPO = DASHC.parent
OUT = REPO / "build" / "dashos"
sys.path.insert(0, str(REPO / "tools"))

# las envolturas de api.c que van (por nombre); las de ventanas, eventos, menús, perfil... son de AmigaOS
SKIP = {"dl_window_open", "dl_init_area", "dl_forget", "dl_window_close", "dl_event_code", "dl_ac_loop",
        "dl_print_flush", "dl_close_windows", "dl_key_char", "dl_others", "dl_get_plain", "dl_fetch",
        "dl_wait_mask", "dl_event_take", "dl_get_gt", "dl_event_take_gt", "dl_event_gt_on", "dl_menu_begin",
        "dl_menu_next", "dl_event_next", "dl_event_next_timer", "dl_win_member", "dl_pc_frame", "dl_pc_sample",
        "dl_prof_tick", "dl_prof_start", "dl_prof_enter", "dl_prof_leave", "dl_prof_report"}


def host_out(host):
    import anfitrion
    return anfitrion.out_dir(*host.split("-"))


def portables(host=None, gui=False, tls=False):
    """Los builtins que compilan para DashOS o para el escritorio (runtime/dashos/portables.py, que se ejecuta si
    hace falta); con gui, también los de ventanas y gráficos del escritorio (fase E4: portables_gui.txt); con tls, los
    de TLS del escritorio, con el OpenSSL del sistema (E12c: portables_tls.txt)"""
    f = (host_out(host) if host else OUT) / "portables.txt"
    fuentes = [REPO / "compiler" / "codegen.py", REPO / "compiler" / "amiga_builtins.py", HERE / "portables.py",
               *(REPO / "runtime" / "dashos").glob("*.h"),
               *(REPO / "runtime" / "anfitrion" / "amiga").glob("*.h")]
    viejo = lambda: not f.exists() or f.stat().st_mtime < max(x.stat().st_mtime for x in fuentes)
    if viejo():   # (unos 30 s)
        # Con cerrojo: si muchos tests compilan a la vez, uno solo la rehace y los demás esperan y la leen. Sin él,
        # cada uno lanzaba su portables.py, que ya usa todos los núcleos (32 x 32 procesos, 33 GB de memoria).
        import fcntl
        f.parent.mkdir(parents=True, exist_ok=True)
        with open(f.with_name("portables.lock"), "w") as cerrojo:
            fcntl.flock(cerrojo, fcntl.LOCK_EX)
            if viejo():
                subprocess.run([sys.executable, str(HERE / "portables.py"), *(["--anfitrion", host] if host else [])],
                               check=True)
    names = [n for n in f.read_text().split() if n]
    if gui:
        names += [n for n in f.with_name("portables_gui.txt").read_text().split() if n]
    if tls and f.with_name("portables_tls.txt").exists():
        names += [n for n in f.with_name("portables_tls.txt").read_text().split() if n]
    return names


def runtime_c(memcheck, host=None, gui=False, tls=False):
    """El C del runtime: el de la cocina (más una llamada a cada builtin que se puede usar) sin lo del programa"""
    sys.path.insert(0, str(DASHC / "runtime"))
    import gen_lib
    bs = gen_lib.builtins(dashos=True)
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / "cocina.dash"
        src.write_text(cocina(gui) + (TAREA if host else "") + "\nfunc _cocina_builtins()\n" +
                       "".join(f"    {n}({', '.join('0' for _ in bs[n].params)})\n" for n in portables(host, gui, tls)) +
                       "end\n",
                       encoding="utf-8")
        c = Path(tmp) / "cocina.c"
        env = dict(os.environ, DASH_TARGET="dashos", **({"DASH_HOST": host.split("-")[0]} if host else {}))
        if memcheck:
            env["DASH_MEMCHECK_C"] = "1"
        r = subprocess.run([sys.executable, "-m", "compiler.main", str(src), "-o", str(c)],
                           cwd=REPO, capture_output=True, text=True, env=env)
        if r.returncode:
            sys.exit(f"dashos/build.py: no transpila la cocina:\n{r.stdout}{r.stderr}")
        text = c.read_text(encoding="utf-8")
    a = text.index("/* Struct Definitions */")
    b = text.index("static void _dash_exit_cleanup(void)", a)
    text = text[:a] + text[b:]
    text = text[:text.index("\nint main(")] + "\n"
    text, n = re.subn(r"static const char \*const _dash_srcfiles\[\] = \{[^\n]*\};", "extern const char *_dash_srcfiles[64];", text)
    assert n == 1, "no encuentro _dash_srcfiles"
    text = text.replace("static const char *_dash_mc_where = NULL;", "const char *_dash_mc_where = NULL;")
    if gui:      # (la ventana de la cocina: la del programa la abre y la cierra el código de dashc)
        text = "\n".join(ln for ln in text.split("\n") if "win_CocinaWin" not in ln)
    # @catalog: el nombre, la versión y el idioma propio los pone el programa al arrancar (como gen_lib.py)
    old = ("#ifndef _DASH_CATALOG_NAME\n#define _DASH_CATALOG_NAME NULL\n#define _DASH_CATALOG_VERSION 0\n"
           "#define _DASH_CATALOG_BUILTIN NULL\n#endif\n")
    if old in text:
        text = text.replace(old, "char *_dash_catalog_name;\nLONG _dash_catalog_version;\nchar *_dash_catalog_builtin;\n"
                            "#define _DASH_CATALOG_NAME _dash_catalog_name\n#define _DASH_CATALOG_VERSION _dash_catalog_version\n"
                            "#define _DASH_CATALOG_BUILTIN _dash_catalog_builtin\n")
    # @version: program_version() da lo que pone el programa al arrancar (como gen_lib.py)
    old = "static STRPTR _dash_program_version(void) { return (STRPTR)_DASH_VERSION; }"
    if old in text:
        text = text.replace(old, 'char *_dash_version = "";\n'
                            'static STRPTR _dash_program_version(void) { return (STRPTR)_dash_version; }')
    return text


# Lo que la variante con ventanas del escritorio sí lleva de SKIP: intuition está imitada (fase E4) y GadTools y los
# menús también (E8: runtime/anfitrion/amiga/amiga_gadtools.c); no el Ctrl-C del 68000 (TRAP #14) ni
# DASH_TEST_AUTOCLOSE
SKIP_GUI_OK = {n for n in SKIP if not n.startswith(("dl_pc_", "dl_prof_"))} - {"dl_ac_loop"}
GUI_NOT = {"dl_brk"}


def api_wrappers(gui=False):
    """Las funciones de api.c que no tocan AmigaOS, desde los textos hasta el final (sin lo del perfil); con gui (el
    escritorio con intuition y graphics imitadas), también las de las ventanas y su EventLoop"""
    whole = (DASHC / "runtime" / "api.c").read_text(encoding="latin-1")
    src = whole[whole.index("/* ---- textos ---- */"):]
    if gui:
        src = whole[whole.index("/* ---- ventanas (Window) y su EventLoop"):whole.index("/* ---- textos ---- */")] + src
    a = src.index("/* ---- --perfil")
    b = src.index("/* ---- diccionarios con una clave literal")
    src = src[:a] + src[b:]
    lines, out, i = src.split("\n"), [], 0
    while i < len(lines):
        ln = lines[i]
        j = i
        if re.match(r"^[A-Za-z_]", ln) and not ln.rstrip().endswith(";") and not re.search(r"\{.*\}\s*$", ln):
            while j < len(lines) and lines[j] != "}":     # hasta la } de la columna 0
                j += 1
        block = "\n".join(lines[i:j + 1])
        m = re.match(r"^[A-Za-z_][\w \*]*?\b(dl_\w+)\s*\(", ln)
        if not (m and (m.group(1) in SKIP and not (gui and m.group(1) in SKIP_GUI_OK) or gui and m.group(1) in GUI_NOT)):
            out.append(block)
        i = j + 1
    text = "\n".join(out)
    # lo que devuelven las dl_* de Int, Bool o ULONG: a _DashP
    text = re.sub(r"^(?:LONG|ULONG|BOOL) (dl_\w+\()", r"_DashP \1", text, flags=re.M)
    if gui:                                           # (las etiquetas en IPTR... como el C del escritorio)
        from compiler.codegen import CodeGenerator
        text = CodeGenerator._host_gui(CodeGenerator, text)
        text = text.replace("    return (LONG)w;\n", "    return (LONG)(_DashP)w;\n")   # (por debajo de 2 GB)
        text = text.replace("return (LONG)d->title;", "return (_DashP)d->title;")   # (un texto: puntero entero)
        text = text.replace("return (LONG)w->Title;", "return (_DashP)w->Title;")
    return text


# una tarea de valores (T2) y un canal (T3): el MSG_RUNTIME y el CHAN_RUNTIME de ./dash, solo en el escritorio (en DashOS las tareas aún comparten la
# memoria)
TAREA = """
func _cocina_tarea(s: String) -> String
    return s
end

func _cocina_tareas()
    ta = task_start(_cocina_tarea, "x")
    Print task_result(ta)
    task_free(ta)
    ch = channel(String)
    ch.send("x")
    Print "#{ch.receive()} #{ch.try_receive()} #{ch.pending()} #{ch.closed()} #{ch.signal()}"
    ch.close()
    for x in ch
        Print x
    end
end
"""


def cocina(gui=False):
    """El programa del que sale el runtime: el de DashOS; con gui, más la ventana y su EventLoop de la cocina del
    68000 (runtime/cocina.dash), para que entren las plantillas de ventanas"""
    text = (HERE / "cocina.dash").read_text(encoding="utf-8")
    if gui:
        amiga = (DASHC / "runtime" / "cocina.dash").read_text(encoding="utf-8")
        a = amiga.index("Window CocinaWin")
        b = amiga.index("    CocinaWin.close\nend\n", a) + len("    CocinaWin.close\nend\n")
        text += "\n" + amiga[a:b]
    return text


def builtin_wrappers(host=None, gui=False, tls=False):
    """Cada builtin que se puede usar como db_nombre(_DashP...), como gen_lib.builtin_wrappers pero de 64 bits"""
    from string import Template
    sys.path.insert(0, str(DASHC / "runtime"))
    import gen_lib
    bs = gen_lib.builtins(dashos=True)
    from compiler import amiga_builtins as ab
    out = ["\n/* ---- builtins (compiler/amiga_builtins.py) ---- */\n"
           "#pragma clang diagnostic ignored \"-Wint-conversion\"\n"
           "#pragma clang diagnostic ignored \"-Wint-to-pointer-cast\"\n"
           "#pragma clang diagnostic ignored \"-Wpointer-to-int-cast\"\n"
           "static inline float dl_fget(_DashP v) { union { unsigned u; float f; } x; x.u = (unsigned)v; return x.f; }\n"]
    from compiler.codegen import builtin_float_params
    for n in portables(host, gui, tls):
        b = bs[n]
        params = ", ".join(f"_DashP _a{i}" for i in range(len(b.params))) or "void"
        dp = gen_lib.double_params(n, b)
        fp = builtin_float_params(b)   # (gl_*: llegan los bits de un Float, como en el 68000)
        code = Template(ab.DASHOS_TEMPLATES.get(n, b.c_template)).substitute({p: f"dl_dget((STRPTR)_a{i})" if i in dp else
                                                  f"dl_fget(_a{i})" if i in fp else f"_a{i}"
                                                  for i, p in enumerate(b.params)})
        if b.return_type == "double":
            out.append(f"_DashP db_{n}({params}) {{ return (_DashP)dl_dbox({code}); }}\n")
        elif b.return_type == "void":
            out.append(f"_DashP db_{n}({params}) {{ {code}; return 0; }}\n")
        else:
            out.append(f"_DashP db_{n}({params}) {{ return (_DashP)({code}); }}\n")
    return "".join(out)


HOST_MAIN = """
/* el main de C del escritorio: los argumentos (arg, arg_count) y el código de dashc */
void _dashc_start(void);
int main(int argc, char **argv)
{
%s    _dashc_start();
    return 0;
}
"""


def build(memcheck=False, be=False, host=None, gui=False, tls=False):
    """El runtime de dashc (un .a). En el escritorio, con gui, el de los programas con ventanas: lleva además los
    builtins de intuition y graphics imitadas (runtime/anfitrion/amiga, fase E4), que piden SDL3"""
    import dashos_run
    import anfitrion
    out = host_out(host) if host else dashos_run.out_dir(be)
    out.mkdir(parents=True, exist_ok=True)
    gui = bool(gui and not be)       # (DashOS mismo: los gráficos sin pantalla, E12a C3; la caja Amiga, no)
    tls = bool(tls and host)         # (TLS: solo en el escritorio, en un runtime aparte que pide OpenSSL)
    lib = out / ("dashc_rt" + ("_gui" if gui else "") + ("_tls" if tls else "") + ("_mc" if memcheck else "") + ".a")
    srcs = [HERE / "cocina.dash", HERE / "start.c", DASHC / "runtime" / "api.c", Path(__file__),
            REPO / "compiler" / "codegen.py", REPO / "compiler" / "amiga_builtins.py", REPO / "compiler" / "latin1.py",
            REPO / "tools" / "dashos_run.py",
            REPO / "tools" / "anfitrion.py", REPO / "runtime" / "anfitrion" / "posix.h",
            *(REPO / "runtime" / "dashos").glob("*.h"),
            *((REPO / "runtime" / "anfitrion" / "amiga").glob("*.h") if gui else [])]
    if lib.exists() and lib.stat().st_mtime >= max(p.stat().st_mtime for p in srcs):
        return lib
    sys.path.insert(0, str(REPO))
    from compiler.latin1 import latin1_escapes_to_utf8      # (los textos de DashOS son UTF-8)
    # (con ventanas, las teclas de los gadgets, "_Vale": dl_event_gt_on(1) las mira, como en gen_lib.py)
    text = ("#define _DASH_GADGET_KEYS\n" if gui else "") + runtime_c(memcheck, host, gui, tls) + \
        "\n/* ---- runtime/api.c ---- */\n" + \
        latin1_escapes_to_utf8(api_wrappers(gui) + "\n" + (HERE / "start.c").read_text(encoding="utf-8")) + \
        builtin_wrappers(host, gui, tls)
    if host:
        text += HOST_MAIN % (("    _dash_argc = argc;\n    _dash_argv = argv;\n" if "_dash_argc" in text else
                              "    (void)argc; (void)argv;\n") +
                             # (tooltype lee NOMBRE=valor de los argumentos: HOST_CX_RUNTIME, E12e)
                             ("    _dash_cx_argc = argc;\n    _dash_cx_argv = argv;\n" if "_dash_cx_argc" in text else "") +
                             # (GadTools, que ./dash abre al empezar: la imitada no falla ni abre nada más)
                             ('    GadToolsBase = OpenLibrary((CONST_STRPTR)"gadtools.library", 37);\n'
                              if "struct Library *GadToolsBase" in text else "") +
                             # (graphics.library, que en el Amiga abre libnix: gfx_pens_draw mira su versión, E12e)
                             ('    GfxBase = (struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library", 37);\n'
                              if gui and "struct GfxBase *GfxBase" in text else ""))
    with tempfile.TemporaryDirectory() as tmp:
        c = Path(tmp) / "dashc_rt.c"
        c.write_text(text, encoding="utf-8")
        o = Path(tmp) / "dashc_rt.o"
        flags = [f for f in (anfitrion.cflags(*host.split("-")) if host else dashos_run.cflags(be))
                 if f != "-Werror=implicit-function-declaration"]
        cc = anfitrion.cc(*host.split("-")) if host else "clang"     # (Windows: el de llvm-mingw)
        # (en el escritorio, cada función en su sección: el enlace con --gc-sections deja fuera lo que el programa no
        # usa, como image_decode con su libwebp y stb_image: tools/anfitrion.py)
        r = subprocess.run([cc, *flags, *(["-DDASH_MEMCHECK"] if memcheck else []), "-Wno-unused-function",
                            *(["-ffunction-sections", "-fdata-sections"] if host else []),
                            *(["-I" + str(REPO / "runtime" / "anfitrion")] if gui else []),
                            "-c", str(c), "-o", str(o)], capture_output=True, text=True)
        if r.returncode:
            (out / "dashc_rt_error.c").write_text(text, encoding="utf-8")
            sys.exit(f"dashos/build.py: el runtime no compila (en {out / 'dashc_rt_error.c'}):\n{r.stderr[-6000:]}")
        part = Path(tmp) / lib.name
        subprocess.run(["llvm-ar", "rcs", str(part), str(o)], check=True)
        import shutil
        shutil.move(str(part), str(lib))
    return lib


if __name__ == "__main__":
    import temporales
    temporales.preparar()
    print(build("--memcheck" in sys.argv, "--be" in sys.argv,
                sys.argv[sys.argv.index("--anfitrion") + 1] if "--anfitrion" in sys.argv else None, "--gui" in sys.argv,
                "--tls" in sys.argv))
