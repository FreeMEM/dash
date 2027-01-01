#!/usr/bin/env python3
"""El paquete de Dash 3.0 para Linux (docs/RELEASE3_LOOP.md): el compilador y todo lo que pide, ya hecho, para que
quien lo baje compile sin construir nada.

    python3 tools/paquete_pc.py linux-x64     →  build/paquete_pc/dash-<versión>-linux-x64.tar.gz
    python3 tools/paquete_pc.py linux-arm64   →  build/paquete_pc/dash-<versión>-linux-arm64.tar.gz
    python3 tools/paquete_pc.py windows-x64   →  build/paquete_pc/dash-<versión>-windows-x64.zip  (antes, linux-x64)

El de Windows lleva además Python (el embebido de python.org) y llvm-mingw para Windows, así que no pide nada al
sistema; compila para el Amiga y para Windows. Su runtime es el de Windows del paquete de linux-x64 (el mismo
llvm-mingw), que tiene que estar hecho antes.

Lleva: la orden dash, los tres compiladores directos (dashc: Amiga; dashc-x64; dashc-a64) estáticos, el Dash de
Python con Lark dentro, lib/, los ejemplos, la documentación, y hecho de antemano el runtime de cada destino (con y sin
ventanas, TLS y --memcheck), el kit de las ventanas MUI (el de DashOS, en Rust) y, para Windows, SDL3 y OpenSSL. Al
instalarlo solo se piden python3, clang, lld y llvm (instalar.sh lo comprueba).

Destinos: desde linux-x64, Amiga, Linux x86-64 y ARM64, Windows x86-64 y DashOS (ARM64 y x86-64); desde linux-arm64,
Amiga, Linux ARM64 y DashOS ARM64.

Para hacerlo hace falta lo de compilar para todos esos destinos en este PC: clang, cargo con los destinos del kit, el
sysroot de Linux ARM64 (tools/sysroot_linux.py), llvm-mingw, SDL3 y OpenSSL de mingw (~/.local/opt) y un clon de
DashOS con su kit-c hecho (DASH_DASHOS, de serie ~/.cache/dash-anfitrion/dashos).
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO / "tools"))

# lo que va del repositorio (lo que sigue git; no van tests/, editor/, blixel/...)
INCLUIR = ["dash", "dash1", "compiler", "dashc", "runtime", "lib", "examples", "tools", "docs", "LICENSE",
           "README.md", "README.es.md", "SECURITY.md", "requirements.txt"]
# de dashc/, sin sus pruebas
FUERA = ("dashc/tests/",)

# los destinos de cada paquete (nombre del destino: opciones de dash)
DESTINOS = {
    "linux-x64": {"linux-x64": ["--linux", "--x64"], "linux-arm64": ["--linux", "--arm64"],
                  "windows-x64": ["--windows"], "dashos-arm64": ["--dashos"], "dashos-x64": ["--dashos", "--x64"]},
    "linux-arm64": {"linux-arm64": ["--linux", "--arm64"], "dashos-arm64": ["--dashos"]},
    "windows-x64": {"windows-x64": ["--windows"]},
}
# lo que se baja para el paquete de Windows (en ~/.cache/dash-paquete/dl), con su SHA-256
PYTHON_WIN = ("https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip",
              "4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3")
LLVM_MINGW_WIN = ("https://github.com/mstorsjo/llvm-mingw/releases/download/20261202/llvm-mingw-20261202-ucrt-x86_64.zip",
                  "89853ceeae5863c9e69b13576d0da910b586aff5b250a3a4c2951cd71b497158")
# programas que se compilan al empaquetar para dejar hechos los runtimes (uno por cada variante: consola, ventanas,
# MUI, TLS, 3D) y que luego prueban el paquete instalado
PRUEBAS_PC = ["tests/test_list_methods.dash", "tests/dashos/test_anfitrion_ventana.dash",
              "tests/dashos/test_anfitrion_kit.dash", "paquete/pc/pruebas/tls.dash",
              "tests/dashos/test_anfitrion_gl.dash"]
PRUEBAS_DASHOS = ["tests/test_list_methods.dash", "tests/dashos/test_dashos_gfx.dash",
                  "tests/dashos/test_dashos_menus.dash"]

DASHC_SRC = ["src/main.c", "src/util.c", "src/lexer.c", "src/parser.c", "src/gen68k.c", "src/hunk.c", "src/dashui.c",
             "src/asm68k.c"]
DASHC_BLOBS = ["build/rt_blob.c", "build/rt_fpu_blob.c", "build/rt_fpu_mc_blob.c", "build/builtins_tab.c"]
ZLIB = ["inflate.c", "inftrees.c", "inffast.c", "zutil.c", "adler32.c", "crc32.c"]


def sh(cmd, **kw):
    r = subprocess.run(cmd, **kw)
    if r.returncode:
        sys.exit(f"paquete_pc: falló {' '.join(map(str, cmd))}")
    return r


def version():
    out = subprocess.run([str(REPO / "dashc" / "dashc"), "--version"], capture_output=True, text=True).stdout
    return re.search(r"Dash (\S+)", out).group(1)


def copiar_repo(dest):
    """Los ficheros que sigue git de INCLUIR, como están en el árbol de trabajo"""
    files = subprocess.run(["git", "-C", str(REPO), "ls-files", "-z", *INCLUIR], capture_output=True,
                           text=True, check=True).stdout.split("\0")
    for f in files:
        if not f or f.startswith(FUERA) or not (REPO / f).is_file():
            continue
        (dest / f).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(REPO / f, dest / f)


def compiladores(dest, plat):
    """dashc, dashc-x64 y dashc-a64 para el procesador del paquete, estáticos (valen en cualquier Linux)"""
    d = REPO / "dashc"
    cpu = plat.split("-")[1]
    cc = ["clang", "-static", "-O2", "-std=c99"]
    exe = ""
    if plat.startswith("windows"):
        import anfitrion
        cc = [anfitrion.mingw(), "-static", "-O2", "-std=c99"]
        exe = ".exe"
    elif cpu == "arm64":
        import anfitrion
        cc += anfitrion.cross("linux", "arm64") + ["-fuse-ld=lld"]     # (el ld del sistema es solo de x86)
    fecha = subprocess.run(["date", "+%-d.%-m.%Y"], capture_output=True, text=True).stdout.strip()
    comun = [*cc, f"-DDASH_FECHA=\"{fecha}\"", *[str(d / s) for s in DASHC_SRC], *[str(d / b) for b in DASHC_BLOBS],
             f"-I{REPO / 'runtime/ryu'}", str(REPO / "runtime/ryu/dash_ryu.c"), "-DZ_PREFIX", "-DNO_GZIP",
             f"-I{REPO / 'runtime/zlib'}", *[str(REPO / "runtime/zlib" / z) for z in ZLIB]]
    for nombre, extra in (("dashc", []), ("dashc-a64", ["-DDASH_A64", str(d / "src/elf.c")]),
                          ("dashc-x64", ["-DDASH_A64", "-DDASH_X64", str(d / "src/elf.c"), str(d / "src/coff.c")])):
        if exe and nombre == "dashc-a64":
            continue            # (desde Windows: el Amiga y Windows)
        sh([*comun, *extra, "-o", str(dest / "dashc" / (nombre + exe))], stderr=subprocess.DEVNULL)
    # (los blobs del runtime del 68000, por si alguien rehace dashc con make: así no hace falta el gcc de bebbo)
    (dest / "dashc" / "build").mkdir(exist_ok=True)
    for b in DASHC_BLOBS:
        shutil.copy2(d / b, dest / "dashc" / b)


def lark(dest):
    import lark as l
    origen = Path(l.__file__).parent
    shutil.copytree(origen, dest / "lark", ignore=shutil.ignore_patterns("__pycache__"))
    lic = next(origen.parent.glob("lark-*.dist-info/licenses/LICENSE"), None) or \
        next(origen.parent.glob("lark-*.dist-info/LICENSE"), None)
    if lic:
        shutil.copy(lic, dest / "lark" / "LICENSE")


def terceros_windows(dest):
    """SDL3 y OpenSSL para los .exe (Windows no los trae): los de tools/anfitrion.py, con su licencia"""
    import anfitrion
    sdl, ssl = anfitrion.sdl3_mingw(), anfitrion.openssl_mingw()
    if not sdl or not ssl:
        sys.exit("paquete_pc: faltan SDL3 u OpenSSL de mingw (~/.local/opt: docs/DASH3_LOOP.md, E6 y E12d)")
    t = dest / "terceros"
    shutil.copytree(sdl, t / "sdl3-mingw", ignore=shutil.ignore_patterns("cmake", "pkgconfig", "share"))
    for lic in sdl.parent.glob("LICENSE*"):
        shutil.copy(lic, t / "sdl3-mingw" / "LICENSE.txt")
    (t / "openssl-mingw" / "lib").mkdir(parents=True)
    shutil.copytree(ssl / "include" / "openssl", t / "openssl-mingw" / "include" / "openssl")
    for a in ("libssl.a", "libcrypto.a"):
        shutil.copy(ssl / "lib" / a, t / "openssl-mingw" / "lib" / a)
    lic = next(ssl.glob("share/licenses/openssl/LICENSE*"), None)
    if lic:
        shutil.copy(lic, t / "openssl-mingw" / "LICENSE.txt")


def terceros_linux(dest, cpu):
    """OpenSSL y SDL3 estáticos para Linux cpu (tools/estaticas_linux.py), en terceros/linux-<cpu>: los programas los
    llevan dentro y arrancan en cualquier Linux, y quien instala Dash no necesita los de su sistema"""
    import anfitrion
    origen = anfitrion.estaticas_dir(cpu, hacer=True)
    for parte in ("openssl", "sdl3"):
        for d in ("include", "lib"):
            shutil.copytree(origen / parte / d, dest / "terceros" / f"linux-{cpu}" / parte / d,
                            ignore=shutil.ignore_patterns("cmake", "pkgconfig"))
        shutil.copy(origen / parte / "LICENSE.txt", dest / "terceros" / f"linux-{cpu}" / parte / "LICENSE.txt")


def calentar(dest, plat):
    """Compila las pruebas para cada destino y por los dos caminos, con y sin --memcheck: deja hechos en build/ los
    runtimes, las bibliotecas y el kit. Devuelve los fallos"""
    env = dict(os.environ)
    dashos = Path(os.environ.get("DASH_DASHOS") or Path.home() / ".cache" / "dash-anfitrion" / "dashos")
    env["DASH_DASHOS"] = str(dashos)     # (el kit del escritorio, con cargo)
    env["DASHOS_DIR"] = str(dashos)      # (el de DashOS, ya hecho con cargo en su kit-c/)
    fallos = []
    with tempfile.TemporaryDirectory() as tmp:
        for destino, opts in DESTINOS[plat].items():
            pruebas = PRUEBAS_DASHOS if destino.startswith("dashos") else PRUEBAS_PC
            for prog in pruebas:
                for camino in ([], ["--gcc"]):
                    for mc in ([], ["--memcheck"]):
                        out = Path(tmp) / "p"
                        r = subprocess.run([sys.executable, str(dest / "dash"), *opts, *camino, *mc, str(REPO / prog),
                                            "-o", str(out)], env=env, capture_output=True, text=True)
                        etiqueta = f"{destino} {' '.join(camino + mc)} {prog}"
                        print(("ok    " if r.returncode == 0 else "FALLO ") + etiqueta, flush=True)
                        if r.returncode:
                            fallos.append(etiqueta + "\n" + (r.stdout + r.stderr)[-1500:])
    return fallos


def podar(dest):
    """De lo hecho, fuera lo que no se usa al compilar: los objetos de cargo (solo queda libkit_c.a), los .lock"""
    for kit in (dest / "build" / "anfitrion").glob("*/kit"):
        for target in (kit / "target").glob("*/release"):
            for p in target.iterdir():
                if p.name not in ("libkit_c.a", "libkit_c_viejo.a", "libkit_c_viejo.sello", "kit_viejo.c",
                                  "kit_viejo.o"):
                    shutil.rmtree(p) if p.is_dir() else p.unlink()
        for p in (kit / "target").iterdir():
            if p.is_dir() and not (p / "release").exists():
                shutil.rmtree(p)
            elif p.is_file():
                p.unlink()
    for p in (dest / "build").rglob("*.lock"):
        p.unlink()
    for p in dest.rglob("__pycache__"):
        shutil.rmtree(p)


def bajar(url_sha):
    sys.path.insert(0, str(REPO / "tools"))
    import preparar
    url, sha = url_sha
    f = Path.home() / ".cache" / "dash-paquete" / "dl" / url.rsplit("/", 1)[1]
    preparar.bajar(url, f, sha)
    return f


def windows(dest, base, ver):
    """Lo propio del paquete de Windows: Python embebido, llvm-mingw para Windows y el runtime de Windows ya hecho (el
    del paquete de linux-x64)"""
    import zipfile
    linux = base / f"dash-{ver}-linux-x64"
    if not (linux / "build" / "anfitrion" / "windows-x64" / "dashc_rt.a").exists():
        sys.exit("paquete_pc: antes, python3 tools/paquete_pc.py linux-x64 (de ahí sale el runtime de Windows)")
    shutil.copytree(linux / "build" / "anfitrion" / "windows-x64", dest / "build" / "anfitrion" / "windows-x64")
    with zipfile.ZipFile(bajar(PYTHON_WIN)) as z:
        z.extractall(dest / "python")
    pth = next((dest / "python").glob("python3*._pth"))
    # (el embebido solo mira lo de su ._pth: también la carpeta de Dash, donde están compiler/ y lark/)
    pth.write_text(pth.read_text().replace(".\n", ".\n..\n", 1))
    with zipfile.ZipFile(bajar(LLVM_MINGW_WIN)) as z, tempfile.TemporaryDirectory(dir=dest) as tmp:
        z.extractall(tmp)
        next(Path(tmp).iterdir()).rename(dest / "terceros" / "llvm-mingw")
    for f in ("dash.cmd", "instalar.cmd"):
        texto = (REPO / "paquete" / "pc" / f).read_text().replace("@VERSION@", ver)
        (dest / f).write_bytes(texto.replace("\r\n", "\n").replace("\n", "\r\n").encode("utf-8"))


def instalador(dest, ver, plat):
    if plat.startswith("windows"):
        leeme = (REPO / "paquete" / "pc" / "LEEME-windows.txt").read_text().replace("@VERSION@", ver)
        (dest / "LEEME.txt").write_bytes(leeme.replace("\n", "\r\n").encode("utf-8"))
        return
    plantilla = (REPO / "paquete" / "pc" / "instalar.sh").read_text()
    (dest / "instalar.sh").write_text(plantilla.replace("@VERSION@", ver).replace("@PLAT@", plat))
    (dest / "instalar.sh").chmod(0o755)
    leeme = (REPO / "paquete" / "pc" / "LEEME.txt").read_text()
    (dest / "LEEME.txt").write_text(leeme.replace("@VERSION@", ver).replace("@PLAT@", plat))


def main():
    plat = sys.argv[1] if len(sys.argv) > 1 else "linux-x64"
    if plat not in DESTINOS:
        sys.exit(f"uso: paquete_pc.py {' | '.join(DESTINOS)}")
    sh(["make", "-C", str(REPO / "dashc"), "dashc"], stdout=subprocess.DEVNULL)
    ver = version()
    nombre = f"dash-{ver}-{plat}"
    base = REPO / "build" / "paquete_pc"
    dest = base / nombre
    shutil.rmtree(dest, ignore_errors=True)
    dest.mkdir(parents=True)
    print(f"{nombre}: copiando", flush=True)
    copiar_repo(dest)
    compiladores(dest, plat)
    lark(dest)
    if "windows-x64" in DESTINOS[plat]:
        terceros_windows(dest)
    for d in DESTINOS[plat]:
        if d.startswith("linux-"):
            terceros_linux(dest, d.split("-")[1])
    if plat.startswith("windows"):
        # (en Windows no se puede calentar aquí: el runtime es el del paquete de linux-x64)
        windows(dest, base, ver)
        podar(dest)
        (dest / "PAQUETE").write_text(f"Dash {ver} para {plat}: el runtime y el kit van hechos (tools/paquete_pc.py)\n")
        instalador(dest, ver, plat)
        zipf = base / f"{nombre}.zip"
        zipf.unlink(missing_ok=True)
        sh(["zip", "-qr9", str(zipf), nombre], cwd=base)
        print(f"{zipf} ({zipf.stat().st_size // (1024 * 1024)} MB)")
        return
    if plat != "linux-x64":
        # (calentar ejecuta dashc aquí: los del PC, mientras; luego, los del paquete)
        propios = {n: (dest / "dashc" / n).read_bytes() for n in ("dashc", "dashc-x64", "dashc-a64")}
        for n in propios:
            shutil.copy2(REPO / "dashc" / n, dest / "dashc" / n)
    fallos = calentar(dest, plat)
    if plat != "linux-x64":
        for n, b in propios.items():
            (dest / "dashc" / n).write_bytes(b)
    podar(dest)
    (dest / "PAQUETE").write_text(f"Dash {ver} para {plat}: el runtime y el kit van hechos (tools/paquete_pc.py)\n")
    instalador(dest, ver, plat)
    if fallos:
        print("\n".join(fallos))
        sys.exit(f"paquete_pc: {len(fallos)} compilaciones fallan; el paquete no se cierra")
    tar = base / f"{nombre}.tar.gz"
    sh(["tar", "czf", str(tar), "--owner=0", "--group=0", "-C", str(base), nombre])
    print(f"{tar} ({tar.stat().st_size // (1024 * 1024)} MB)")


if __name__ == "__main__":
    main()
