"""C libraries of the runtime compiled apart: zlib (Lorraine D6), Ryu (Lorraine D1, D3) and fdlibm (Lorraine D4).

Each lives unchanged in runtime/<name> with Dash's entry points (dash_*.c) next to it, and is compiled
once for each set of CPU options into a library in build/. The generated C leaves a marker (the first
line of the runtime template that calls the library) and the CLI and the test runner link the library
of each marker found. A library pulls only the objects a program calls.

    zlib: inflate, deflate, crc32 (runtime/zlib/README.md). Z_PREFIX: zlib's names start with z_, so a
          program may have its own inflate or crc32.
    ryu:  a double to its shortest decimal and back (runtime/ryu/LEEME).
    fdlibm: sqrt, pow, sin... of a double (runtime/fdlibm/README.md).
    fontweb: font_from_ttf, TrueType, WOFF and WOFF2 fonts with stb_truetype and Brotli (runtime/fontweb/LEEME).
    imgdec: image_decode, JPEG with TJpgDec, WebP with libwebp, SVG with nanosvg, PNG, GIF, BMP with stb_image
            (runtime/imgdec/LEEME).
    tlsec: X25519 and ECDSA P-256/P-384 verification for TLS on a 68020 or 68030 (runtime/tlsec/LEEME). Always
           68020 code (mulu.l of 64 bits), whatever the program's CPU: the runtime calls it only on those CPUs.
"""

import hashlib
import os
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

LIBRARIES = {
    # (in link order: one that uses another goes before it, fontweb before zlib and fdlibm)
    "fontweb": {
        "marker": "/* Dash Web Font Runtime */",
        # Brotli: only its decoder (common, dec), for WOFF2; its malloc and free to exec (dash_fontweb.c)
        "sources": ["dash_fontweb.c"] +
                   sorted(str(p.relative_to(ROOT / "runtime" / "fontweb"))
                          for d in ("common", "dec")
                          for p in (ROOT / "runtime" / "fontweb" / "brotli" / d).glob("*.c")),
        "defines": [f"-I{ROOT / 'runtime' / 'fontweb' / 'brotli' / 'include'}", "-DNDEBUG",
                    "-Dmalloc=dash_fontweb_malloc", "-Dfree=dash_fontweb_free_mem"],
    },
    "imgdec": {
        "marker": "/* Dash Image Decode Runtime */",
        # libwebp: only its decoder (src/dec, src/dsp, src/utils), its memory through dash_imgdec.c (exec)
        "sources": ["dash_imgdec.c", "stb_image_dash.c", "tjpgd.c", "nanosvg_dash.c", "dash_imgdec_mathf.c"] +
                   sorted(str(p.relative_to(ROOT / "runtime" / "imgdec"))
                          for d in ("dec", "dsp", "utils")
                          for p in (ROOT / "runtime" / "imgdec" / "libwebp" / "src" / d).glob("*.c")),
        "defines": [f"-I{ROOT / 'runtime' / 'imgdec' / 'libwebp'}", "-DNDEBUG", "-Dmalloc=dash_imgdec_malloc",
                    "-Dcalloc=dash_imgdec_calloc", "-Drealloc=dash_imgdec_realloc", "-Dfree=dash_imgdec_free_mem"],
    },
    "zlib": {
        # (font_from_ttf's WOFF uses it too)
        "marker": ("/* Dash zlib Runtime */", "/* Dash Web Font Runtime */"),
        "sources": ["adler32.c", "crc32.c", "deflate.c", "inffast.c", "inflate.c", "inftrees.c", "trees.c",
                    "zutil.c", "dash_inflate.c", "dash_deflate.c", "dash_crc32.c"],
        # NO_GZIP: inflate without the gzip header code; Z_TESTW=0: crc32 a byte at a time with one table of
        # 1 KB (the "braided" one adds 20 KB of tables, for 64-bit machines)
        "defines": ["-DZ_PREFIX", "-DNO_GZIP", "-DZ_TESTW=0"],
    },
    "tlsec": {
        "marker": "/* Dash TLS Runtime */",
        "sources": ["dash_tlsec.c"],
        "defines": ["-m68020", "-mnobitfield"],
    },
    "ryu": {
        "marker": "/* Dash Double Runtime */",
        "sources": ["dash_ryu.c"],
        "defines": ["-DNDEBUG"],
    },
    "fdlibm": {
        # (image_decode's SVG uses it too: runtime/imgdec/dash_imgdec_mathf.c)
        "marker": ("/* Dash Math Runtime */", "/* Dash Image Decode Runtime */", "/* Dash Web Font Runtime */"),
        "sources": ["e_acos.c", "e_asin.c", "e_atan2.c", "e_exp.c", "e_fmod.c", "e_log.c", "e_log10.c", "e_pow.c",
                    "e_rem_pio2.c", "e_sqrt.c", "k_cos.c", "k_rem_pio2.c", "k_sin.c", "k_tan.c", "s_atan.c",
                    "s_ceil.c", "s_copysign.c", "s_cos.c", "s_fabs.c", "s_floor.c", "s_scalbn.c", "s_sin.c",
                    "s_tan.c"],
        # it reads a double's halves through an int pointer (__HI, __LO)
        "defines": ["-fno-strict-aliasing"],
    },
}


# Not in LIBRARIES, which ./dash and the desktop go through too: only what ./dash --gcc for the Amiga links after the C of
# an @link (names of the direct runtime it may ask for)
LINK_LIBRARY = "enlace"
_LINK_SPEC = {"sources": ["dash_enlace.c"], "defines": []}


def uses_library(name: str, c_code: str) -> bool:
    m = LIBRARIES[name]["marker"]
    return any(x in c_code for x in (m if isinstance(m, tuple) else (m,)))


def library(name: str, gcc: str, cpu_flags: list = (), build_dir: Path = ROOT / "build") -> str:
    """Path of the compiled library for these CPU options, rebuilt when a source is newer."""
    from compiler.cflags import opt_flags
    spec = _LINK_SPEC if name == LINK_LIBRARY else LIBRARIES[name]
    src_dir = ROOT / "runtime" / name
    build_dir = Path(build_dir)
    build_dir.mkdir(parents=True, exist_ok=True)
    flags = opt_flags() + list(cpu_flags) + spec["defines"]
    tag = hashlib.md5(" ".join(flags).encode()).hexdigest()[:8]
    lib = build_dir / f"dash_{name}_{tag}.a"
    sources = [src_dir / s for s in spec["sources"]]
    newest = max(p.stat().st_mtime for p in sources + list(src_dir.rglob("*.h")) + [Path(__file__)])
    if lib.exists() and lib.stat().st_mtime >= newest:
        return str(lib)
    objs = []
    for src in sources:
        obj = build_dir / f"dash_{name}_{tag}_{os.getpid()}_{src.stem}.o"   # (runs in parallel)
        subprocess.run([gcc, "-noixemul", *flags, f"-I{src_dir}", "-c", str(src), "-o", str(obj)],
                       check=True, capture_output=True, text=True)
        objs.append(str(obj))
    ar = str(Path(gcc).with_name(Path(gcc).name.replace("gcc", "ar")))
    tmp = lib.with_suffix(f".{os.getpid()}.tmp")
    tmp.unlink(missing_ok=True)
    subprocess.run([ar, "rcs", str(tmp), *objs], check=True, capture_output=True, text=True)
    tmp.replace(lib)
    for obj in objs:
        os.unlink(obj)
    return str(lib)


def libraries_for(c_codes, gcc: str, cpu_flags: list = (), build_dir: Path = ROOT / "build") -> list:
    """The libraries the C sources need (one list of C texts), compiled for these CPU options."""
    codes = list(c_codes)
    from compiler.cflags import LINK_MARK
    names = [name for name in LIBRARIES if any(uses_library(name, c) for c in codes)]
    if any(LINK_MARK in c for c in codes):
        names.append(LINK_LIBRARY)
    return [library(name, gcc, cpu_flags, build_dir) for name in names]
