#!/usr/bin/env python3
"""Los tests de Dash en DashOS (docs/AARCH64_LOOP.md): cada tests/test_*.dash con "# expect-out:" se compila por
el camino de C para AArch64 little-endian (tools/dashos_run.py) y se ejecuta en qemu-aarch64. Su salida debe ser
la esperada, como en el A1200.

    python3 tests/dashos_tests.py              # recuento, y los errores de compilación más repetidos
    python3 tests/dashos_tests.py -k lista -v  # solo esos, con el detalle de cada fallo
    python3 tests/dashos_tests.py --lista      # qué da cada test (ok, build, salida, timeout, rc)
    python3 tests/dashos_tests.py --directo    # por el compilador directo (dashc-a64), sin C
    python3 tests/dashos_tests.py --pie        # enlazados como PIE
    python3 tests/dashos_tests.py --be         # en big-endian (la caja Amiga), en qemu-aarch64_be
    python3 tests/dashos_tests.py --anfitrion  # en este PC, por C con su libc (Dash 3.0: tools/anfitrion.py)
    python3 tests/dashos_tests.py --anfitrion --arm64   # Linux ARM64 (en un PC, qemu-aarch64; E12d)
    python3 tests/dashos_tests.py --anfitrion --directo   # en este PC, por el directo (dashc-x64)
    DASH_WINE_HOST=pegaso python3 tests/dashos_tests.py --windows   # .exe de Windows por C, con wine (aquí o por ssh)

Un test con "# expect-rc: N" debe acabar con ese código. "# emu-catalog: lib/x.ct" compila ese catálogo en
Catalogs/<idioma>/ de su cajón, con el idioma english; "# dashos-catalog: lib/x.ct", en UTF-8 en LOCALE:Catalogs/ y sin
idioma (el castellano de serie). En DashOS los textos son UTF-8 (en el Amiga, Latin-1): una
línea "# dashos-line N: texto" cambia la línea N de la salida esperada, y "# dashos-skip: motivo" deja fuera el test;
con --anfitrion, "# anfitrion-line N: texto" y "# anfitrion-skip: motivo" (el escritorio no tiene chip RAM...).
"# anfitrion-only: motivo" lo deja solo para el escritorio (las librerías del sistema...); "# no-dashos: motivo", para
el escritorio y el Amiga.
"# windows-skip: motivo" lo deja fuera solo en Windows.
En el escritorio, "<DH0:x.txt" en "# emu-args:" (la entrada redirigida en el Shell) es la entrada del programa, desde
el fichero de "# emu-file:" con ese nombre; sin él, la entrada está vacía.
"# anfitrion-env: VAR=valor" pone esa variable al ejecutarlo en el escritorio ({dir}: su cajón), p. ej.
DASH_EVENTS="close@500" o DASH_SHOT={dir}/foto.png para las ventanas (runtime/anfitrion/amiga/amiga_gui.c, sin
pantalla: SDL_VIDEO_DRIVER=offscreen).
Los de tests/dashos/ son solo de DashOS. Los que usan ventanas (mui_*) necesitan libkit_c.a de DashOS
(tools/dashos_run.py: $DASH_KIT_C o $DASHOS_DIR); sin ella salen como "sin-kit-c" y no cuentan como fallo."""
import argparse
import collections
import concurrent.futures as cf
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO / "tools"))
import dashos_run  # noqa: E402
import anfitrion  # noqa: E402


def marks(text, mark):
    return [l.split(mark, 1)[1].strip() for l in text.splitlines() if l.strip().startswith(mark)]


DIRECT = False
PIE = False
BE = False
HOST = False
X64 = False          # (DashOS en x86-64, E12b: con la plataforma de Linux, tal cual en el PC; la de DashOS, con --compilar)
COMPILAR = False     # (--compilar: solo se compila, con la plataforma de DashOS)
SISTEMA = "linux"
CPU = "x64"
QEMU = False
NATIVO = False


# Con --anfitrion, lo que es de una fase posterior de Dash 3.0 (docs/DASH3_LOOP.md): gráficos, ventanas, sonido,
# entrada, el chipset... Un test que lo usa y no compila sale como "posterior" (no cuenta como fallo de la fase 1)
POSTERIOR = re.compile(r"\b(?:mui|ra|gl|gfx|tilemap|wm|screen|rtg|gt|image|window|sprite|music|scroll|bob|font|sound|cx|"
                       r"input|menu|mouse|copper|bitmap|desktop|joy|gadget|icon|rexx|blit|key|clip|palette|textfield|"
                       r"color|tooltype|wb|soft_sprite|listview|button|checkbox|cycle|integer|radio|slider|number|"
                       r"dialog|app|check|wait|beam|vblank|tone|video|chipset|pistorm|usb|wifi|dev|handler|int_server|"
                       r"dbg|debug|cpu|task|tasks|ports|port|packet|resident|library|dos_requesters|event|close_window|"
                       r"notify|single_instance|fpu|net|tls|run)_?\w*\s*\(|^\s*(?:Window|Screen|EventLoop|asm)\b|"
                       r"@extern|^\s*@native|^\s*@header", re.M)


def with_imports(f, seen=None):
    """El texto de un test y el de los módulos que importa (sin comentarios), para POSTERIOR"""
    seen = seen if seen is not None else set()
    if f in seen or not f.exists():
        return ""
    seen.add(f)
    text = "\n".join(l.split("#")[0] for l in f.read_text(encoding="utf-8", errors="replace").splitlines())
    for m in re.findall(r'^\s*import\s+"([^"]+)"', text, re.M):
        for base in (f.parent, REPO / "tests", REPO):
            if (base / m).exists():
                text += "\n" + with_imports((base / m).resolve(), seen)
                break
    return text


import threading  # noqa: E402
_NET_LOCK = threading.Lock()


def _turno_de_red():
    """El turno de los puertos de red, el mismo que espera tests/run_tests.py con el Amiga emulado: sin él, estas
    pruebas salían como "puerto" (sin pasar) si había otra tanda a la vez"""
    sys.path.insert(0, str(REPO / "tests"))
    import run_tests
    return run_tests.net_lock()


def _servers(f):
    """En Linux, los servidores de "# emu-net:" y compañía (los del Amiga emulado, tests/run_tests.py: eco, eco con TLS,
    HTTP, certificados autofirmados) en 127.0.0.1 de este PC, para la red del escritorio (E12c); None si no lleva"""
    sys.path.insert(0, str(REPO / "tests"))
    import run_tests
    port = run_tests.emu_net_port(f)
    if port is None:
        return None
    certs = run_tests.emu_tls_certs(f)
    hurry = run_tests.emu_hurry_ports([f])
    return run_tests._EchoServer({port, *certs, *hurry}, tls_ports={port} if run_tests.emu_net_tls(f) else set(),
                                 http_ports={port} if run_tests.emu_http(f) else set(), cert_ports=certs,
                                 hurry_ports=hurry)


def one(f, tmp):
    k, m = _one(f, tmp)
    if (HOST and k in ("rc", "salida", "timeout") and POSTERIOR.search(with_imports(f.resolve()))
            and not any(m in f.read_text(encoding="utf-8", errors="replace") for m in ("# anfitrion-only:", "# no-dashos:"))):
        return "posterior", f"[{k}] {m}"             # (compila, pero lo que prueba es de una fase posterior)
    # En DashOS mismo, los gráficos de E4 van sin pantalla (E12a C3): un test del Amiga con ventanas, pantallas o
    # sonido compila, pero lo que prueba llega con las ventanas de DashOS. Los de tests/dashos/ sí cuentan
    if (not HOST and k in ("rc", "salida", "timeout") and f.resolve().parent != (REPO / "tests" / "dashos")
            and POSTERIOR.search(with_imports(f.resolve()))):
        return "posterior", f"[{k}] {m}"
    return k, m


def _one(f, tmp):
    text = f.read_text(encoding="utf-8", errors="replace")
    exe = Path(tmp) / (f.stem + (".exe" if SISTEMA == "windows" else ""))
    memcheck = any(l.strip() == "# memcheck" for l in text.splitlines())
    if HOST:
        ok, msg = (anfitrion.build_direct if DIRECT else anfitrion.build)(f.relative_to(REPO), exe, memcheck=memcheck,
                                                                          sistema=SISTEMA, cpu=CPU)
    else:
        ok, msg = (dashos_run.build_direct if DIRECT else dashos_run.build)(f.relative_to(REPO), exe, memcheck=memcheck,
                                                                            pie=PIE, be=BE,   # (relativo: como en los errores del A1200)
                                                                            **({"linux": False} if COMPILAR else {}))
    if not ok:
        if msg.startswith("falta libkit_c.a"):
            return "sin-kit-c", msg                  # (no cuenta como fallo: lo dice el recuento)
        if HOST and ("is only for DashOS" in msg or "es solo de DashOS" in msg):
            return "solo-dashos", msg                # (canales, llaves... de DashOS: no son del escritorio)
        if HOST and POSTERIOR.search(with_imports(f.resolve())):
            return "posterior", f"[build] {msg}"
        return "build", msg
    if COMPILAR:
        return "compila", ""
    # Cada test, en su cajón (PROGDIR:), con RAM:, T: y ENV: dentro (runtime/dashos/dos.c: $DASH_X_DIR)
    cwd = Path(tmp) / (f.stem + ".dir")
    vols = {}
    for v in ("RAM", "T", "ENV"):
        (cwd / v).mkdir(parents=True, exist_ok=True)
        vols[f"DASH_{v}_DIR"] = str(cwd / v)
    if HOST:
        vols["DASH_PROGDIR_DIR"] = str(cwd)          # (PROGDIR:, su cajón, como en Linux con qemu)
    env = dict(vols)
    # "# emu-catalog: lib/x.ct": compilado en Catalogs/<idioma>/ de su cajón (PROGDIR:), con el idioma del sistema
    # emulado del Amiga (english)
    cts = marks(text, "# emu-catalog:")
    if cts:
        sys.path.insert(0, str(REPO / "tools"))
        import catalogo
        for ct in cts:
            name, language, data = catalogo.build_catalog((f.parent / ct).read_text(encoding="utf-8"))
            (cwd / "Catalogs" / language).mkdir(parents=True, exist_ok=True)
            (cwd / "Catalogs" / language / name).write_bytes(data)
        env = {**vols, "DASH_LANGUAGE": "english", "DASH_LOCALE_DIR": str(cwd / "Locale")}
    # "# dashos-catalog: lib/x.ct": en UTF-8 (lo de DashOS) en LOCALE:Catalogs/<idioma>/, sin idioma del usuario (el
    # castellano de serie)
    cts = marks(text, "# dashos-catalog:")
    if cts:
        sys.path.insert(0, str(REPO / "tools"))
        import catalogo
        for ct in cts:
            name, language, data = catalogo.build_catalog((f.parent / ct).read_text(encoding="utf-8"), utf8=True)
            (cwd / "Locale" / "Catalogs" / language).mkdir(parents=True, exist_ok=True)
            (cwd / "Locale" / "Catalogs" / language / name).write_bytes(data)
        env = {**vols, "DASH_LANGUAGE": "", "DASH_LOCALE_DIR": str(cwd / "Locale")}
    nativo = False
    try:
        if HOST:      # ("# emu-args:", los argumentos del programa, como en el Shell; en inglés, como el Amiga emulado)
            import shlex
            env = {"LC_ALL": "en_US.UTF-8", "LANG": "en_US.UTF-8", "LANGUAGE": "", **env}
            # (ventanas sin pantalla: las de SDL3 de runtime/anfitrion/amiga/amiga_gui.c, fase E4; DASH_EVENTS...)
            env = {"SDL_VIDEO_DRIVER": "offscreen", **env}
            # (y los diálogos del sistema, que no salgan en la pantalla de quien prueba: zenity se los pide por D-Bus al
            # escritorio, aunque DISPLAY sea el de un Xvfb)
            if SISTEMA == "linux":
                env = {"DISPLAY": "", "WAYLAND_DISPLAY": "", "DBUS_SESSION_BUS_ADDRESS": "unix:path=/nonexistent", **env}
            # (en Windows, "offscreen" no tiene OpenGL: el 3D va en una ventana de verdad, en el escritorio de la
            # máquina de pruebas: DASH_WINDOWS_DESKTOP, tools/anfitrion.py)
            if SISTEMA == "windows" and '"lib/amiga/gl.dash"' in text:
                env["SDL_VIDEO_DRIVER"] = "windows"
            # (el servidor de "# emu-net-tls:" lleva un certificado de la CA de pruebas, como en el Amiga emulado)
            ca = Path.home() / ".cache" / "dash-amissl" / "testca" / "ca.pem"
            if "# emu-net-tls:" in text and ca.exists():
                env["SSL_CERT_FILE"] = str(ca)
            for m in marks(text, "# anfitrion-env:"):
                k, _, v = m.partition("=")
                env[k.strip()] = v.strip().replace("{dir}", str(cwd))
            # ("# windows-raton: <órdenes>": en el escritorio de Windows, con los controles nativos (el motor win32 de
            # GadTools) y tools/windows/raton.c en vez de DASH_EVENTS; "# windows-out:", la salida de ahí si cambia)
            if NATIVO and marks(text, "# windows-raton:"):
                env["SDL_VIDEO_DRIVER"] = "windows"
                env.pop("DASH_EVENTS", None)
                env["DASH_RATON"] = marks(text, "# windows-raton:")[0]
                nativo = True
            args = shlex.split((marks(text, "# emu-args:") or [""])[0])
            # ("<DH0:x.txt" en "# emu-args:", la entrada redirigida en el Shell del Amiga: aquí, la del programa, desde
            # el fichero de "# emu-file:" con ese nombre)
            stdin = None
            for a in [a for a in args if a.startswith("<")]:
                args.remove(a)
                name = a[1:].split(":")[-1]
                stdin = next((f.parent / e for e in marks(text, "# emu-file:") if Path(e).name == name), None)
            if SISTEMA == "linux" and "# emu-net" in text or "# emu-http:" in text:
                # (los puertos son fijos: un test de red a la vez, también con las demás baterías del PC; la CA de las pruebas, la del Amiga emulado)
                with _NET_LOCK, _turno_de_red():
                    try:
                        servers = _servers(f)
                    except OSError as e:     # (los usa otra batería, como los del Amiga emulado: no es un fallo)
                        return "puerto", f"puerto ocupado: {e}"
                    env["SSL_CERT_FILE"] = os.path.expanduser("~/.cache/dash-amissl/testca/ca.pem")
                    try:
                        rc, out, err = anfitrion.run(exe, timeout=30, cwd=cwd, env=env, args=args, stdin=stdin)
                    finally:
                        if servers:
                            servers.close()
            else:
                rc, out, err = anfitrion.run(exe, timeout=30, cwd=cwd, env=env, args=args, stdin=stdin)
        else:
            # ("# emu-args:", lo que su Shell le daría: runtime/dashos/dos.c; una entrada redirigida, no)
            args = (marks(text, "# emu-args:") or [""])[0]
            if args and "<" not in args:
                env = {**env, "DASH_ARGS": args}
            rc, out, err = dashos_run.run(exe, timeout=30, cwd=cwd, env=env)
    except subprocess.TimeoutExpired:
        return "timeout", ""
    want = marks(text, "# expect-out:")
    # (los textos del escritorio son UTF-8, como los de DashOS: sus líneas valen, y encima las del escritorio)
    for m in marks(text, "# dashos-line") + (marks(text, "# anfitrion-line") if HOST else []):
        n, line = m.split(":", 1)
        want[int(n) - 1] = line.strip()
    if nativo and marks(text, "# windows-out:"):
        want = marks(text, "# windows-out:")
    ignore = marks(text, "# ignore-out:")
    got = [l.rstrip() for l in out.splitlines() if not any(l.startswith(i) for i in ignore)]
    want = [l for l in want if not any(l.startswith(i) for i in ignore)]
    want_rc = int((marks(text, "# expect-rc:") or ["0"])[0])
    if rc != want_rc:
        return "rc", f"código {rc}, se esperaba {want_rc}\n{out[-400:]}{err[-400:]}"
    if got != want:
        return "salida", "esperada:\n  " + "\n  ".join(want[:12]) + "\nobtenida:\n  " + "\n  ".join(got[:12]) + err[-300:]
    return "ok", ""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-k", default="")
    ap.add_argument("-v", action="store_true")
    ap.add_argument("--lista", action="store_true")
    ap.add_argument("--directo", action="store_true")
    ap.add_argument("--pie", action="store_true", help="enlazados como PIE (qemu los carga en otra dirección)")
    ap.add_argument("--be", action="store_true", help="big-endian (la caja Amiga)")
    ap.add_argument("--x64", action="store_true", help="DashOS en x86-64 (E12b): en el PC, tal cual")
    ap.add_argument("--compilar", action="store_true", help="solo compila, con la plataforma de DashOS (no la de Linux)")
    ap.add_argument("--anfitrion", action="store_true", help="en este PC, por C con su libc (tools/anfitrion.py)")
    ap.add_argument("--windows", action="store_true",
                    help="con --anfitrion: .exe de Windows (llvm-mingw), con wine o en $DASH_WINE_HOST")
    ap.add_argument("--arm64", action="store_true",
                    help="con --anfitrion: Linux ARM64 (en un PC, qemu-aarch64 y tools/sysroot_linux.py)")
    a = ap.parse_args()
    global DIRECT, PIE, BE, HOST, SISTEMA, NATIVO, X64, COMPILAR, CPU, QEMU
    CPU = "arm64" if a.arm64 and a.anfitrion else anfitrion.cpu_pc() if a.anfitrion else "x64"
    # (ARM64 en un PC: con qemu-aarch64, sin binfmt ni OpenGL; lo que lo pide lleva "# qemu-skip:")
    QEMU = a.anfitrion and not a.windows and CPU != anfitrion.cpu_pc()
    X64 = a.x64
    COMPILAR = a.compilar
    if X64:
        os.environ["DASH_DASHOS_CPU"] = "x64"
    HOST = a.anfitrion or a.windows
    SISTEMA = "windows" if a.windows else "linux"
    NATIVO = SISTEMA == "windows" and bool(os.environ.get("DASH_WINDOWS_DESKTOP")) and bool(os.environ.get("DASH_WINDOWS_SSH"))
    DIRECT = a.directo
    PIE = a.pie
    BE = a.be
    fs = [f for f in sorted(REPO.glob("tests/test_*.dash")) + sorted(REPO.glob("tests/dashos/test_*.dash"))
          if a.k in f.name and "# expect-out:" in (t := f.read_text(encoding="utf-8", errors="replace"))
          and "# dashos-skip:" not in t and not (HOST and "# anfitrion-skip:" in t)
          and not (QEMU and "# qemu-skip:" in t)
          and not (SISTEMA == "windows" and "# windows-skip:" in t)
          and (HOST or "# anfitrion-only:" not in t and "# no-dashos:" not in t)]
    with tempfile.TemporaryDirectory() as tmp, cf.ThreadPoolExecutor(6 if SISTEMA == "windows" else os.cpu_count()) as ex:   # (ssh: pocas a la vez)
        res = dict(zip(fs, ex.map(lambda f: one(f, tmp), fs)))
    errs, dentro = collections.Counter(), collections.Counter()
    for f, (k, m) in res.items():
        if k == "posterior":                         # (qué da de verdad: uno que iba y deja de ir se ve comparando)
            dentro[m[1:m.index("]")]] += 1
        if a.lista:
            print(k + (" " + m[:m.index("]") + 1] if k == "posterior" else ""), f.relative_to(REPO))
        if a.v and k != "ok":
            print(f"--- {f.name}: {k}\n{m[:1500]}")
        if k == "build":
            for l in m.splitlines():
                mm = re.search(r"error: (.*?)(\[-W|$)", l) or re.search(r"(aún no está .*)", l)
                if mm:
                    errs[re.sub(r"'[^']*'", "'X'", mm.group(1))[:100]] += 1
    if not a.v:
        for e, n in errs.most_common(15):
            print(f"{n:5} {e}")
    c = collections.Counter(k for k, m in res.values())
    if not a.lista:
        for f, (k, m) in res.items():
            if k not in ("ok", "sin-kit-c", "posterior", "solo-dashos", "compila"):
                print(f"{k}: {f.relative_to(REPO)}")
    if dentro:
        print("posterior, por dentro:", " ".join(f"{k}={n}" for k, n in dentro.most_common()))
    print(" ".join(f"{k}={n}" for k, n in c.most_common()), f"de {len(fs)}")
    sys.exit(0 if c["ok"] + c["sin-kit-c"] + c["posterior"] + c["solo-dashos"] == len(fs) else 1)


if __name__ == "__main__":
    main()
