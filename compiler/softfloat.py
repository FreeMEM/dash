"""Software floating point objects for programs that use Float.

See runtime/softfloat/README.md: GCC's fp-bit.c compiled for single precision
(with its add/sub/mul renamed to __dash_fb_*) plus fastfp.c, faster add/sub/mul
for the common case on 68000 that falls back to fp-bit for the rest. Linked
before -lm so Float never goes through mathieeesingbas.library.
"""

import os
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC_DIR = ROOT / "runtime" / "softfloat"
FPBIT = SRC_DIR / "fp-bit.c"
FASTFP = SRC_DIR / "fastfp.c"

# Marker that the Float runtime leaves in the generated C
FLOAT_MARKER = "/* Dash Float Runtime */"
# ... and the Double runtime (Lorraine D1)
DOUBLE_MARKER = "/* Dash Double Runtime */"

# fp-bit's versions keep working as the exact fallback of fastfp.c
RENAMES = {"___addsf3": "___dash_fb_addsf3", "___subsf3": "___dash_fb_subsf3",
           "___mulsf3": "___dash_fb_mulsf3"}


# ... and image_decode's (Dash 2.0): its SVG is drawn with float and double maths (nanosvg)
IMGDEC_MARKER = "/* Dash Image Decode Runtime */"
# ... and font_from_ttf's (stb_truetype draws with float and double)
FONTWEB_MARKER = "/* Dash Web Font Runtime */"


def uses_float(c_code: str) -> bool:
    return FLOAT_MARKER in c_code or IMGDEC_MARKER in c_code or FONTWEB_MARKER in c_code


def uses_double(c_code: str) -> bool:
    return DOUBLE_MARKER in c_code or IMGDEC_MARKER in c_code or FONTWEB_MARKER in c_code


def softfloat_double_objects(gcc: str, build_dir: Path = ROOT / "build") -> list:
    """fp-bit.c compiled for double (Lorraine D1), and the single precision objects: __adddf3, __muldf3,
    __divdf3, the comparisons and conversions. Without them GCC's calls go to libnix's libm, that is to mathieeedoubbas.library of
    the ROM, and that one's single sibling hangs in FS-UAE with Kickstart 3.1 (see the top)."""
    build_dir = Path(build_dir)
    build_dir.mkdir(parents=True, exist_ok=True)
    obj = build_dir / "dash_softfloat_df.o"
    if _stale(obj, FPBIT, Path(__file__)):
        tmp = build_dir / f"dash_softfloat_df.{os.getpid()}.o"
        subprocess.run([gcc, "-O2", f"-I{SRC_DIR / 'stub'}", f"-I{SRC_DIR}", "-c", str(FPBIT), "-o", str(tmp)],
                       check=True, capture_output=True, text=True)
        tmp.replace(obj)
    # (its __truncdfsf2, Double to Float, packs with the single precision's __make_fp)
    return [str(obj)] + softfloat_objects(gcc, build_dir)


def _stale(obj: Path, *sources: Path) -> bool:
    return not obj.exists() or any(obj.stat().st_mtime < s.stat().st_mtime for s in sources)


DIV64 = [ROOT / "runtime" / "fpu" / f for f in ("div64.s", "bits64.c")]


def cpu020_objects(gcc: str, build_dir: Path = ROOT / "build") -> list:
    """For 68020 or more: the 64 bit division without the bfffo that the 68k emulator of AmigaOS 4 gets wrong."""
    from compiler.cflags import opt_flags, cpu_flags
    build_dir = Path(build_dir)
    build_dir.mkdir(parents=True, exist_ok=True)
    lib = build_dir / "libdash_div64.a"          # (an archive: only in the programs that divide 64 bits)
    if _stale(lib, *DIV64, ROOT / "compiler" / "emu68" / "as"):
        tmp = build_dir / f"libdash_div64.{os.getpid()}.a"
        for src in DIV64:
            obj = build_dir / f"dash_{src.stem}.{os.getpid()}.o"
            subprocess.run([gcc, *opt_flags(), "-fno-builtin", *cpu_flags("68020"), "-c", str(src), "-o", str(obj)],
                           check=True, capture_output=True, text=True)
            subprocess.run([gcc[:-3] + "ar", "rcs", str(tmp), str(obj)], check=True, capture_output=True, text=True)
            obj.unlink()
        tmp.replace(lib)
    return [str(lib)]


FPU_FIXUNS = ROOT / "runtime" / "fpu" / "fixuns.s"
FPU_CHECK = ROOT / "runtime" / "fpu" / "fpucheck.s"


def fpu_objects(gcc: str, build_dir: Path = ROOT / "build") -> list:
    """With --fpu: __fixunsdfsi and __fixunsdfdi that truncate (libgcc's for the 68881 round to nearest: __fixdfdi
    of 1709164800000.0 gave 2^32 too much; lo vio Tachyon). Linked before libgcc, which then uses them too.
    And the check of the FPU at the start, that also takes a 68040 without its 68040.library (libnix's does not)."""
    build_dir = Path(build_dir)
    build_dir.mkdir(parents=True, exist_ok=True)
    objs = []
    for source, name in ((FPU_FIXUNS, "fixuns"), (FPU_CHECK, "check")):
        obj = build_dir / f"dash_fpu_{name}.o"
        if _stale(obj, source):
            subprocess.run([gcc, "-m68020", "-m68881", "-c", str(source), "-o", str(obj)], check=True,
                           capture_output=True, text=True)
        objs.append(str(obj))
    return objs


def softfloat_objects(gcc: str, build_dir: Path = ROOT / "build") -> list:
    """Paths of the compiled objects, rebuilt when a source is newer."""
    build_dir = Path(build_dir)
    build_dir.mkdir(parents=True, exist_ok=True)
    fpbit = build_dir / "dash_softfloat.o"
    fast = build_dir / "dash_fastfp.o"
    if _stale(fpbit, FPBIT, Path(__file__)):
        tmp = build_dir / "dash_softfloat_raw.o"
        subprocess.run([gcc, "-O2", "-DFLOAT", "-DFLOAT_ONLY", f"-I{SRC_DIR / 'stub'}", f"-I{SRC_DIR}",
                        "-c", str(FPBIT), "-o", str(tmp)], check=True, capture_output=True, text=True)
        objcopy = str(Path(gcc).with_name(Path(gcc).name.replace("gcc", "objcopy")))
        args = [objcopy]
        for old, new in RENAMES.items():
            args += ["--redefine-sym", f"{old}={new}"]
        subprocess.run(args + [str(tmp), str(fpbit)], check=True, capture_output=True, text=True)
    if _stale(fast, FASTFP):
        subprocess.run([gcc, "-O2", "-c", str(FASTFP), "-o", str(fast)], check=True,
                       capture_output=True, text=True)
    return [str(fpbit), str(fast)]


