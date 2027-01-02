#!/usr/bin/env python3
"""Dash para AmigaOS 4 y MorphOS (docs/PPC_LOOP.md): dashc-ppc hace el objeto del programa, y aquí se enlaza con el
runtime y la libc de cada sistema, con su gcc:

    python3 tools/ppc_kit.py aos4 programa.dash -o programa [--memcheck]

El gcc (ppc-amigaos-gcc, ppc-morphos-gcc): el del PATH, el que digan DASH_AOS4_GCC o DASH_MOS_GCC, o el de un
contenedor de podman o docker (DASH_AOS4_IMAGEN, DASH_MOS_IMAGEN; las de walkero/amigagccondocker). Las cabeceras de
MUI, como para el 68000 (tools/get_mui_sdk.sh); las de AmiSSL, las del SDK de OS4 de ese gcc."""
import argparse
import hashlib
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
HERE = REPO / "dashc" / "runtime" / "ppc"
sys.path.insert(0, str(REPO))
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(REPO / "tools"))
import temporales  # noqa: E402

SISTEMAS = {
    "aos4": {"env": "DASH_AOS4", "gcc": "ppc-amigaos-gcc", "dir": "/opt/ppc-amigaos/bin",
             "imagen": "docker.io/walkero/amigagccondocker:os4-gcc11",
             "cflags": ["-mcrt=newlib", "-D__USE_INLINE__", "-D__USE_BASETYPE__", "-D__USE_OLD_TIMEVAL__"],
             "inc": ["/opt/ppc-amigaos/ppc-amigaos/SDK/local/common/include"], "ldflags": ["-mcrt=newlib"],
             "lib_cflags": ["-include", "exec/types.h", "-include", "dos/obsolete.h"]},
    "mos": {"env": "DASH_MOS", "gcc": "ppc-morphos-gcc", "dir": "/gg/bin",
            "imagen": "docker.io/walkero/amigagccondocker:mos-gcc11",
            "cflags": ["-noixemul"], "inc": [], "lib_cflags": [],
            # (el ld de su SDK pide su marca en cada objeto, y el del programa es de dashc)
            "ldflags": ["-noixemul", "-Wl,--allow-mixed-sdkid"],
            "libs": ["-lssl_sharedext", "-lcrypto_sharedext"]},      # (la OpenSSL del sistema: mos_rt.c)
}
# (-ffp-contract=off: sin fmadd, para que los decimales den lo mismo que en los otros procesadores)
CFLAGS = ["-O2", "-std=gnu99", "-fcommon", "-w", "-ffp-contract=off", "-fno-strict-aliasing", "-ffunction-sections",
          "-fdata-sections"]


# Fuera lo que no se usa, menos la marca $STACK de ppc_rt.c, que nadie nombra: sin ella, AmigaOS 4 abre el programa con la
# pila del icono, y con 64 KB uno con C propio (Tachyon) se caía
GC = ["-Wl,--gc-sections", "-Wl,-u,dash_stack_cookie"]


def mui_inc():
    from compiler.cflags import mui_sdk
    return os.path.join(mui_sdk(), "C", "include")


def ejecuta(sistema, ordenes):
    """Ejecuta las órdenes (listas; la primera palabra, gcc, ar, nm, strip...) a la vez; (bien, mensajes)"""
    s = SISTEMAS[sistema]
    prefijo = s["gcc"][:-3]
    propio = os.environ.get(s["env"] + "_GCC") or shutil.which(s["gcc"])
    donde = str(Path(propio).parent) if propio else s["dir"]
    with tempfile.TemporaryDirectory(dir=build_dir(sistema)) as tmp:
        for i, o in enumerate(ordenes):                  # (cada orden en su fichero: sin comillas dentro de comillas)
            (Path(tmp) / f"{i}.sh").write_text(shlex.join([f"{donde}/{prefijo}{o[0]}", *(str(x).replace("@GCC@", donde) for x in o[1:])]) + "\n")
        guion = f"seq 0 {len(ordenes) - 1} | xargs -P {os.cpu_count() or 4} -I@ sh {shlex.quote(tmp)}/@.sh"
        if propio:
            cmd = ["sh", "-c", guion]
        else:
            motor = shutil.which("podman") or shutil.which("docker")
            if not motor:
                return False, f"falta {s['gcc']} en el PATH (o podman para usar el del contenedor {s['imagen']})\n"
            montados = {str(REPO), str(Path(tempfile.gettempdir())), *(str(Path(p).resolve()) for p in (mui_inc(),))}
            for o in ordenes:                            # (los ficheros del usuario, en su misma ruta)
                montados |= {str(Path(a).parent) for a in map(str, o[1:]) if a.startswith("/") and Path(a).parent.is_dir()
                             and Path(a).parent != Path("/")}
            montados = [m for m in montados if os.path.isdir(m) and not m.startswith((s["dir"].rsplit("/", 1)[0], "/usr"))]
            # (DASH_CONTENEDOR: más opciones para él, como "--cpus 4": no hereda el tope de quien lo lanza)
            cmd = [motor, "run", "--rm", "--network=none", "--security-opt", "label=disable",
                   *shlex.split(os.environ.get("DASH_CONTENEDOR", "")),
                   *[x for m in sorted(montados) for x in ("-v", f"{m}:{m}")], "-w", str(REPO), "--entrypoint", "sh",
                   os.environ.get(s["env"] + "_IMAGEN") or s["imagen"], "-c", guion]
        r = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
    # (de los avisos, solo los errores, si los hay)
    msg = r.stdout + r.stderr
    malo = [x for x in msg.splitlines() if re.search(r"error:|undefined reference|cannot find|Error:", x)]
    if all("collect2" in x for x in malo):          # (el ld no pone "error:" en todos los suyos)
        malo = []
    return r.returncode == 0, "\n".join(malo) + "\n" if malo else msg


def build_dir(sistema):
    d = REPO / "dashc" / "build" / sistema
    d.mkdir(parents=True, exist_ok=True)
    return d


def runtime(sistema, memcheck=False):
    """La biblioteca del runtime, rehecha si cambió algo: (ruta, mensajes); ruta None si falla"""
    with temporales.cerrojo(build_dir(sistema) / "runtime.lock"):      # (dos compilaciones a la vez se la pisaban)
        return _runtime(sistema, memcheck)


def _runtime(sistema, memcheck):
    import adaptar
    from compiler.clibs import LIBRARIES
    s = SISTEMAS[sistema]
    d = build_dir(sistema)
    fuentes = [HERE / f for f in ("adaptar.py", "ppc_rt.c", "mos_rt.c", "arranque_os4.c", "perfil.c", "dash_ppc.h")] + [Path(__file__), REPO / "compiler" / "clibs.py"]
    fuentes += list((REPO / "compiler").glob("*.py")) + list((REPO / "dashc" / "runtime").glob("*.[ch]"))
    fuentes += list((REPO / "dashc" / "runtime").glob("*.py")) + list((REPO / "lib" / "amiga").glob("*.dash"))
    propias = [HERE / "dash_ppc.h", *(sorted((HERE / "mos").rglob("*.h")) if sistema == "mos" else [])]
    fuentes += propias
    for n in LIBRARIES:
        fuentes += [p for p in (REPO / "runtime" / n).rglob("*.[ch]")]
    marca = hashlib.md5()
    for f in sorted(set(fuentes)):
        marca.update(f.read_bytes())
    lib = d / f"libdash{'_mc' if memcheck else ''}.a"
    sello = lib.with_suffix(".md5")
    if lib.exists() and (sistema != "aos4" or (d / f"rt{'_mc' if memcheck else ''}.o").exists()) and sello.exists() and sello.read_text() == marca.hexdigest():
        return lib, ""
    tag = "_mc" if memcheck else ""
    gen = d / f"dashlib{tag}_68k.c"
    r = subprocess.run([sys.executable, str(REPO / "dashc" / "runtime" / "gen_lib.py"), str(gen)], capture_output=True, text=True)
    if r.returncode:
        return None, r.stdout + r.stderr
    c = d / f"dashlib{tag}.c"
    c.write_bytes(adaptar.adaptar(gen.read_text(encoding="latin-1"), sistema).encode("latin-1", "replace"))
    # (en MorphOS, MUI y lo demás es de su SDK, y HERE/mos lleva las cabeceras que allí se llaman de otra forma)
    inc = [f"-I{x}" for x in (*([HERE / "mos"] if sistema == "mos" else []), HERE, REPO / "dashc" / "runtime",
                              *([mui_inc()] if sistema == "aos4" else []), *s["inc"])]
    ordenes = [["gcc", *CFLAGS, *s["cflags"], *inc, *(["-DDASH_MEMCHECK"] if memcheck else []), "-c", c, "-o",
                d / f"dashlib{tag}.o"]]
    objs = [d / f"dashlib{tag}.o"]
    for n, spec in LIBRARIES.items():
        defs = [x for x in spec["defines"] if not x.startswith(("-m68", "-mnobitfield"))]
        for f in spec["sources"]:
            o = d / f"{n}{tag}_{f.replace('/', '_')[:-2]}.o"
            objs.append(o)
            ordenes.append(["gcc", *CFLAGS, *s["cflags"], *(s["lib_cflags"] if f.startswith("dash_") else []), *defs, f"-I{HERE}", f"-I{REPO / 'runtime' / n}", "-c", REPO / "runtime" / n / f,
                            "-o", o])
    # (solo los que cambian: la marca de cada uno, su orden y los ficheros de su carpeta)
    hechos = []
    for o in ordenes:
        m = hashlib.md5(" ".join(map(str, o)).encode())
        fte = Path(o[o.index("-c") + 1])
        for f in ([fte, *propias] if fte.parent == d else sorted((REPO / "runtime" / fte.relative_to(REPO / "runtime").parts[0]).rglob("*.[ch]"))):
            m.update(f.read_bytes())
        h = Path(str(o[-1]) + ".md5")
        if not (Path(o[-1]).exists() and h.exists() and h.read_text() == m.hexdigest()):
            hechos.append((o, h, m.hexdigest()))
            Path(o[-1]).unlink(missing_ok=True)
    if hechos:
        ok, msg = ejecuta(sistema, [o for o, _, _ in hechos])
        for o, h, m in hechos:
            if Path(o[-1]).exists():
                h.write_text(m)
        if not ok:
            return None, msg
    lib.unlink(missing_ok=True)
    ok, msg = ejecuta(sistema, [["ar", "rcs", lib, *objs]])
    if not ok:
        return None, msg
    if sistema == "aos4":
        # el runtime con lo que necesita, en un solo objeto: dashc lo enlaza con el programa él solo. Del SDK no lleva
        # nada: el arranque y lo que usa de la biblioteca de C son nuestros (arranque_os4.c); de gcc, solo libgcc
        rt = d / f"rt{tag}.o"
        rt.unlink(missing_ok=True)
        ok, msg = ejecuta(sistema, [["gcc", *CFLAGS, *s["cflags"], "-ffreestanding", "-fno-tree-loop-distribute-patterns", "-c",
                                     HERE / "arranque_os4.c", "-o", d / "arranque_os4.o"]])
        if ok:
            ok, msg = ejecuta(sistema, [["gcc", *s["ldflags"], "-r", "-nostdlib", "-Wl,-d,-x,-u,_start", d / "arranque_os4.o",
                                         "-Wl,--whole-archive", lib, "-Wl,--no-whole-archive", "-lgcc", "-o", rt]])
        if ok:
            # (sin la depuración que trae libgcc; y la marca de ppc_rt.c para el arranque de newlib, que aquí no está)
            ok, msg = ejecuta(sistema, [["objcopy", "--strip-debug", "--rename-section", ".__newlib_version=.rodata.fin", rt]])
        if not ok:
            return None, msg
    sello.write_text(marca.hexdigest())
    return lib, ""


def objeto(src, o, sistema, memcheck=False, extra=()):
    env = None
    try:
        src = Path(src).resolve().relative_to(REPO)      # (en los errores del programa, como con ./dash desde aquí)
        for l in (REPO / src).read_text(encoding="utf-8").splitlines():
            if l.strip().startswith("# autoclose:"):     # (los tests: acaba solo a los N segundos)
                env = dict(os.environ, DASH_TEST_AUTOCLOSE=l.split(":", 1)[1].strip())
    except (ValueError, OSError):
        pass
    dashc = REPO / "dashc" / "dashc-ppc"
    if not dashc.exists():
        r = subprocess.run(["make", "-C", str(REPO / "dashc"), "dashc-ppc"], capture_output=True, text=True)
        if r.returncode:
            return False, r.stdout + r.stderr
    r = subprocess.run([str(dashc), str(src), "-o", str(o), *(["--memcheck"] if memcheck else []), *extra], cwd=REPO, env=env,
                       capture_output=True, text=True, errors="replace")
    return r.returncode == 0, r.stdout + r.stderr


def enlaza_con_c(exe, links, lib, sistema):
    """Un programa con C propio (@link): el objeto que dashc ha dejado en exe, con ese C, el runtime y la biblioteca de C
    del SDK, por gcc. Un .o o un .a es el del Amiga de 68000: se coge el de este sistema, en su cajón ("lib/libx.a" es
    "lib/aos4/libx.a"), como en el escritorio (tools/anfitrion.py); un .c se compila"""
    s = SISTEMAS[sistema]
    with tempfile.TemporaryDirectory(dir=build_dir(sistema)) as tmp:
        ordenes, objs = [], []
        for i, f in enumerate(map(Path, links)):
            if f.suffix != ".c":
                propio = f.parent / sistema / f.name
                if not propio.is_file() and f.with_suffix(".c").is_file():
                    propio = f.with_suffix(".c")
                if not propio.is_file():
                    return False, f"@link: falta {propio}: el de {f.name} para este sistema\n"
                f = propio
            if not f.is_file():
                return False, f"@link: no existe {f}\n"
            if f.suffix == ".c":
                o = Path(tmp) / f"{i}.o"
                ordenes.append(["gcc", *CFLAGS, *s["cflags"], *s["lib_cflags"], f"-I{f.parent}", "-c", f, "-o", o])
                f = o
            objs.append(f)
        if ordenes:
            ok, msg = ejecuta(sistema, ordenes)
            if not ok:
                return False, msg
        prog = Path(tmp) / "prog.o"
        shutil.move(exe, prog)
        return ejecuta(sistema, [["gcc", *s["ldflags"], *GC, "-Wl,-S", "-Wl,-z,muldefs",
                                  prog, "-Wl,--start-group", *objs, lib, "-Wl,--end-group", *s.get("libs", ()), "-lm",
                                  "-o", Path(exe).resolve()]])


def build_many(pares, sistema, memcheck=False, debug=False, pila=0):
    """Compila varios programas, [(fuente, ejecutable)], enlazados a la vez; {fuente: mensajes} de los que fallan. pila: la
    de --stack (como @stack)"""
    from concurrent.futures import ThreadPoolExecutor
    lib, msg = runtime(sistema, memcheck)
    if not lib:
        return {src: msg for src, _ in pares}
    mal = {}
    mas = ["--stack", str(pila)] if pila else []
    s = SISTEMAS[sistema]
    if sistema == "aos4" and not os.environ.get("DASH_PPC_LD"):      # (dashc enlaza; DASH_PPC_LD=1: el ld del gcc)
        rt = lib.parent / f"rt{'_mc' if memcheck else ''}.o"
        with tempfile.TemporaryDirectory(dir=build_dir(sistema)) as tmp:
            enl = [Path(tmp) / f"{i}.txt" for i in range(len(pares))]
            with ThreadPoolExecutor() as ex:
                res = list(ex.map(lambda p: objeto(p[0][0], p[0][1], sistema, memcheck, ["--runtime", str(rt), "--enlaces", str(p[1]),
                                                                                       *(["--debug"] if debug else []), *mas]), zip(pares, enl)))
            for (src, exe), (ok, msg), e in zip(pares, res, enl):
                links = [str(REPO / x) for x in e.read_text().splitlines()] if e.exists() else []
                if ok and links:                         # (con C propio: dashc ha dejado el objeto)
                    ok, msg = enlaza_con_c(exe, links, lib, sistema)
                if ok:
                    os.chmod(exe, 0o755)
                else:
                    Path(exe).unlink(missing_ok=True)
                    mal[src] = msg
        return mal
    with tempfile.TemporaryDirectory(dir=build_dir(sistema)) as tmp:
        with ThreadPoolExecutor() as ex:
            res = list(ex.map(lambda p: objeto(p[1][0], Path(tmp) / f"{p[0]}.o", sistema, memcheck,
                                               ["--enlaces", f"{tmp}/{p[0]}.txt", *mas]), enumerate(pares)))
        ordenes = []
        for i, ((src, exe), (ok, msg)) in enumerate(zip(pares, res)):
            if not ok:
                mal[src] = msg
                continue
            Path(exe).unlink(missing_ok=True)
            e = Path(tmp) / f"{i}.txt"
            links = [str(REPO / x) for x in e.read_text().splitlines()] if e.exists() else []
            if links:
                shutil.copy(f"{tmp}/{i}.o", exe)
                ok, msg = enlaza_con_c(exe, links, lib, sistema)
                if not ok:
                    Path(exe).unlink(missing_ok=True)
                    mal[src] = msg
                continue
            ordenes.append(["gcc", *s["ldflags"], *GC, "-Wl,-S", f"{tmp}/{i}.o", lib, *s.get("libs", ()), "-lm", "-o", Path(exe).resolve()])
        if ordenes:
            ok, msg = ejecuta(sistema, ordenes)
            for src, exe in pares:
                if src not in mal and not Path(exe).exists():
                    mal[src] = msg
    return mal


def dash_nativo(sistema, out):
    """La orden dash para usarla en ese sistema (dashc-ppc compilado para él, con el runtime dentro)"""
    lib, msg = runtime(sistema)
    if not lib:
        return False, msg
    d = build_dir(sistema)
    dc = REPO / "dashc"
    r = subprocess.run(["make", "-C", str(dc), "dashc-ppc"], capture_output=True, text=True)
    if r.returncode:
        return False, r.stdout + r.stderr
    mk = (dc / "Makefile").read_text(encoding="utf-8")
    src = [dc / x for x in re.search(r"^SRC = (.*)", mk, re.M).group(1).split()]
    src += [dc / "src" / "elf.c", dc / "src" / "enlaza_ppc.c", dc / "build" / "builtins_tab.c", REPO / "runtime/ryu/dash_ryu.c"]
    src += [REPO / "runtime/zlib" / f"{x}.c" for x in ("inflate", "inftrees", "inffast", "zutil", "adler32", "crc32")]
    (d / "rt_ppc.S").write_text(f'''\t.section .rodata
\t.globl rt_ppc, rt_ppc_end
\t.balign 8
rt_ppc:
\t.incbin "{d}/rt.o"
rt_ppc_end:
\t.byte 0
''')
    s = SISTEMAS[sistema]
    cf = [x for x in s["cflags"] if x.startswith("-mcrt") or x.startswith("-noix") or "USE_" in x]
    defs = ["-DDASH_PPC", "-DDASH_RT_PPC", f"-fmacro-prefix-map={REPO}/=", f'-DDASH_FECHA="{time.strftime("%-d.%-m.%Y")}"',
            "-DZ_PREFIX", "-DNO_GZIP", f"-I{REPO}/runtime/ryu", f"-I{REPO}/runtime/zlib"]
    if sistema != "aos4":
        return ejecuta(sistema, [["gcc", "-O2", "-std=gnu99", "-Uamiga", *cf, *defs, *src, d / "rt_ppc.S",
                                  *s["ldflags"], "-Wl,-S", "-lm", "-o", out]])
    # en AmigaOS 4, sin nada del SDK: su biblioteca de C es la nuestra (libc_os4.c, con sus cabeceras en libc/); de gcc,
    # solo libgcc. En dash.map, de dónde sale cada trozo (de_fuera lo comprueba)
    gcc = "/opt/ppc-amigaos/lib/gcc/ppc-amigaos/11.5.0/include"
    sdk = ["-isystem", gcc, "-isystem", "/opt/ppc-amigaos/ppc-amigaos/SDK/include/include_h"]
    objs, ordenes = [], []
    for f in [*src, HERE / "libc_num.c", HERE / "libc_os4.c", HERE / "arranque_os4.c", d / "rt_ppc.S"]:
        objs.append(d / f"orden_{Path(f).stem}.o")
        propio = ["-ffreestanding", "-fno-tree-loop-distribute-patterns", "-DDASH_ORDEN"] if Path(f).parent == HERE else []
        ordenes.append(["gcc", "-O2", "-std=gnu99", "-Uamiga", *[x for x in cf if "USE_" in x], *defs, *propio, "-nostdinc", f"-I{HERE}/libc", *sdk, "-c", f, "-o", objs[-1]])
    ok, msg = ejecuta(sistema, ordenes)
    if not ok:
        return False, msg
    ok, msg2 = ejecuta(sistema, [["gcc", *cf, *s["ldflags"], "-nostdlib", "-Wl,-S", f"-Wl,-Map={d / 'dash.map'}", *objs, "-lgcc", "-o", out]])
    fuera = de_fuera(d / "dash.map") if ok else []
    if fuera:
        return False, "la orden dash lleva algo del SDK: " + ", ".join(fuera)
    return ok, msg + msg2


def de_fuera(mapa):
    """Los objetos que el enlace ha metido y que no son nuestros ni de libgcc, según su mapa"""
    texto = Path(mapa).read_text(encoding="utf-8", errors="replace")
    texto = texto[texto.index("Linker script and memory map"):]
    fs = {m[1] for m in re.finditer(r"0x[0-9a-f]+ +0x[0-9a-f]*[1-9a-f][0-9a-f]* +(\S.*)$", texto, re.M) if "/" in m[1] or m[1].endswith(".o")}
    return sorted(f for f in fs if "/libgcc.a(" not in f and not f.startswith(str(REPO)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("sistema", choices=SISTEMAS)
    ap.add_argument("src", nargs="?", help="el programa; sin él, la orden dash para ese sistema")
    ap.add_argument("-o", required=True)
    ap.add_argument("--memcheck", action="store_true")
    a = ap.parse_args()
    if not a.src:
        ok, msg = dash_nativo(a.sistema, Path(a.o).resolve())
        sys.stderr.write("" if ok else msg[-4000:])
        sys.exit(0 if ok else 1)
    mal = build_many([(Path(a.src).resolve(), Path(a.o).resolve())], a.sistema, a.memcheck)
    if mal:
        sys.exit("".join(mal.values())[-4000:])


if __name__ == "__main__":
    main()
