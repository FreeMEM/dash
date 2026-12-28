"""gcc options for the generated C, shared by ./dash and tests/run_tests.py."""

# -O2 by default: tested in FS-UAE (Kickstart 3.1) with the 30 examples and the
# emu tests, same output as -O0 and about half the size.
# -fomit-frame-pointer: no link/unlk in every function, one more address register.
# -fbbb without some passes: bebbo's optimizer (run after GCC's own passes) gave
# wrong code twice, found by tools/fuzz_refcount.py in --memcheck builds on the A1200:
#   - "r" (register renaming) with "e": a value kept in a1 across calls that change
#     a1; the list literal [Punto(1, 1), L[2], L[0]] got L[0] as 0.
#   - "e" alone (remove dead assignments and "redundant" loads): a sum read a stale
#     value (139 instead of 144, seed 12).
#   - "s" (removes a copy between registers when the copied one looks unused): in dashweb's
#     lib/maqueta.dash (_absoluto, inlined in _bloque_en) "if w > cw then w = cw" became
#     "move.l d2,(-172,a5)" instead of "move.l d2,d7 / move.l d7,(-172,a5)", but d7 (w) was
#     still read after the jge that follows (it tests the flags of that store): an absolute
#     box with right: 0 came out 1 pixel wide (test_maqueta_cajas of dashweb, 2026-10-16;
#     a Print after the call hid it). No small Dash case found: 240 random programs, none
#     changed by "s".
#   - "p" (moves a pointer copy out of a loop), for 68020 or more: it corrects the jump out of the loop by the
#     size of the wrong operand, so after "while (*p) n += *p++" p was still at the start, or one too far.
#     Found by DeltaSoft-Amiga, with its cause in gcc/bbb-opts.c (Tachyon's issue 54): tests/test_gcc_bbb.dash.
#   - "b" (base register for several reads of a global), with -m68881: fabs or a change of sign of two or more
#     global doubles read from address 8 (found in Tachyon, 2026-12-28): 25 of 400 random C programs, none without
#     it, none for the other CPUs. Same test.
# The default is "abcefhilmnprsz0"; without "e", "r" and "s" the benchmarks keep their
# speed and size, and "p" and "b" change almost nothing in the runtime.
BBB = "-fbbb=acfhilmnz0"
# Address 0 is readable memory on an Amiga, and nil is C NULL. Without these, GCC
# turns a read through a pointer it knows is NULL ("var n: Nodo = nil" then n.valor)
# into a trap instruction (the program crashes instead of reading garbage), and drops
# NULL checks that come after a dereference.
NULL_OK = ["-fno-isolate-erroneous-paths-dereference", "-fno-delete-null-pointer-checks"]
# -fno-branch-count-reg: no DBcc with a condition (dbls, dbne...). Amiberry 8.2.2's JIT on x86-64 lost the high
# half of its host PC pointer after the dbls of zlib's inflate in Tachyon 0.8.0 and the whole emulator aborted
# (2026-11-02, https://github.com/BlitterStudio/amiberry/issues/2591). It also drops gcc's dbra loops: up to 10 %
# slower in tight loops on the A500, no clear change on the A1200 (tools/bench.py), 0.13 % smaller.
NO_DBCC = ["-fno-branch-count-reg"]
# -fwrapv: an Int goes round when it overflows, as in dashc and on the PC (tools/anfitrion.py); without it gcc takes
# out checks like "n < 0" after n * 16 + digit (test_http_malo of dashweb: a chunk size of ffffffff)
WRAP = ["-fwrapv"]
OPTIMIZE = ["-O2", "-fomit-frame-pointer", BBB] + NULL_OK + NO_DBCC + WRAP
SMALL = ["-Os", "-fomit-frame-pointer", BBB] + NULL_OK + NO_DBCC + WRAP
DEBUG = ["-O0"]


# ./dash --cpu: 68020 code tuned for each CPU. The toolchain has libnix only for the 68000 and the 68020
# (-m68040 alone would link the 68000 one), so it is always -m68020 plus -mtune. With -mtune=68060 GCC
# avoids the 64-bit muls.l/divs.l that the 68060 lacks (68060.library emulates them, one trap each), and
# defines __mc68060__ instead of __mc68020__: the runtime checks every CPU macro (_DASH_68020).
CPUS = ("68000", "68020", "68030", "68040", "68060")


# -mnobitfield, for 68020 or more: no bfextu, bfins, bftst... The JIT of UAE (FS-UAE, Amiberry) does not translate
# them: it leaves its code and interprets each one (measured in Tachyon, 2026-12-27: they were among the hottest
# addresses of a page load). Shifts and masks do the same work.
NO_BITFIELD = "-mnobitfield"


def cpu_flags(cpu: str = None, fpu: bool = False) -> list:
    """gcc options for ./dash --cpu and --fpu (--fpu alone: 68020 + 68881, as before)."""
    flags = []
    if cpu and cpu != "68000":
        flags = ["-m68020"] + ([f"-mtune={cpu}"] if cpu in ("68030", "68040", "68060") else [])
    elif fpu:
        flags = ["-m68020"]
    if fpu:
        flags.append("-m68881")
    if "-m68020" in flags:
        flags.append(NO_BITFIELD)
    return flags + emu68_flags(flags)


def emu68_flags(flags: list) -> list:
    """For 68020 or more: gcc -B compiler/emu68/, whose "as" puts a move.l dN,dN after every 32-bit muls.l/mulu.l
    (the JIT of Emu68 1.1.0-beta.1 got (a * b) >> n wrong: see compiler/emu68/as). Nothing for the 68000."""
    import os
    if "-m68020" not in flags:
        return []
    return ["-B" + os.path.join(os.path.dirname(os.path.abspath(__file__)), "emu68") + os.sep]


def opt_flags(no_optimize: bool = False, small: bool = False):
    return list(DEBUG if no_optimize else SMALL if small else OPTIMIZE)


# MUI: the SDK headers are not in the toolchain and may not go in git (license), so
# tools/get_mui_sdk.sh unpacks them in ~/.cache/dash-mui; DASH_MUI_SDK = its SDK/MUI.
MUI_MARK = "#include <libraries/mui.h>"


def mui_sdk() -> str:
    import os
    return os.environ.get("DASH_MUI_SDK") or os.path.expanduser("~/.cache/dash-mui/x/SDK/MUI")


def mui_flags(sources) -> list:
    """-I for the MUI SDK when one of the C sources uses MUI; FileNotFoundError without it."""
    import os
    if not any(MUI_MARK in s for s in sources):
        return []
    include = os.path.join(mui_sdk(), "C", "include")
    if not os.path.isfile(os.path.join(include, "libraries", "mui.h")):
        raise FileNotFoundError(f"MUI SDK not found in {mui_sdk()}: run tools/get_mui_sdk.sh or set DASH_MUI_SDK")
    return ["-I" + include]


# AmiSSL (dashweb D11): its SDK headers come from tools/get_amissl.sh (~/.cache/dash-amissl);
# DASH_AMISSL_SDK = its AmiSSL/Developer directory.
AMISSL_MARK = "#include <amissl/amissl.h>"


def amissl_flags(sources) -> list:
    """-I for the AmiSSL SDK when one of the C sources uses TLS; FileNotFoundError without it."""
    import os
    if not any(AMISSL_MARK in s for s in sources):
        return []
    sdk = os.environ.get("DASH_AMISSL_SDK") or os.path.expanduser("~/.cache/dash-amissl/x/AmiSSL/Developer")
    include = os.path.join(sdk, "include")
    if not os.path.isfile(os.path.join(include, "amissl", "amissl.h")):
        raise FileNotFoundError(f"AmiSSL SDK not found in {sdk}: run tools/get_amissl.sh or set DASH_AMISSL_SDK")
    # (runtime/amissl: dash_amissl.h, the functions for AmiSSL 5 and 6 at once; tools/amissl_doble.py)
    return ["-I" + include, "-I" + os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "runtime", "amissl")]


# C from outside (dashweb D10): each "@link file" of the program is written in the C as
# "/* dash-link: /full/path */"; gcc gets the file after the C sources, and its directory
# with -I (a library's headers usually sit next to it).
LINK_MARK = "/* dash-link: "


def link_flags(sources, drawer: str = "") -> tuple:
    """(-I options, files to link) of the @link lines in the C sources; FileNotFoundError if one is missing.
    drawer (a desktop, Dash 3.0: "linux-x64"): a .a or .o is taken from that drawer next to it if it is there
    (lib/libx.a is lib/linux-x64/libx.a), with the headers of both drawers."""
    import os
    files = []
    for s in sources:
        for line in s.splitlines():
            if line.startswith(LINK_MARK) and line.endswith(" */"):
                path = line[len(LINK_MARK):-3]
                if path not in files:
                    files.append(path)
    includes = []
    for k, path in enumerate(files):
        own = os.path.join(os.path.dirname(path), drawer, os.path.basename(path)) if drawer else ""
        if own and not path.endswith(".c") and os.path.isfile(own):
            includes.append("-I" + os.path.dirname(own))
            files[k] = own
        elif not os.path.isfile(path):
            raise FileNotFoundError(f"@link: {path} not found")
        d = "-I" + os.path.dirname(path)
        if d not in includes:
            includes.append(d)
    return includes, files


def link_args(files) -> list:
    """The gcc arguments for the files of @link, as the direct compiler links them: the objects as they are; the
    libraries in any order (a group: one may call another written before it) and only what the program uses
    (--gc-sections: a library compiled with -ffunction-sections can carry functions that call what is not
    there, which ./dash never takes). Tachyon's libpegamento.a by ./dash --gcc."""
    objs = [f for f in files if not f.endswith(".a")]
    libs = [f for f in files if f.endswith(".a")]
    if not libs:
        return objs
    return objs + ["-Wl,--gc-sections", "-Wl,--start-group", *libs, "-Wl,--end-group"]


# ./dash --debug: the zeroed globals (.bss) go in the hunk of .data, after its own. The DWARF keeps
# the addresses of the ELF the linker made the hunk file from (.data after .text, .bss after .data)
# and gdb places them with the offsets bgdbserver gives (qOffsets); gdb takes one offset for .data
# and .bss together, and on the Amiga they are two hunks anywhere in memory: with a single hunk,
# tools/gdb_relay.py makes the one offset right for both. The program is bigger by its .bss.
BSS_IN_DATA = "    *(.bss)\n    *(.bss.*)\n    *(COMMON)\n"


def debug_link_flags(ld: str, build_dir: str) -> list:
    """-T with the toolchain's own linker script but .bss in .data (written to build_dir)."""
    import os
    import subprocess
    text = subprocess.run([ld, "--verbose"], capture_output=True, text=True).stdout
    parts = text.split("=" * 50)
    if len(parts) < 3 or BSS_IN_DATA not in parts[1] or "    __edata = .;\n" not in parts[1]:
        return []                                  # another linker: as it is (globals in .bss misplaced)
    script = parts[1].strip("\n").replace(BSS_IN_DATA, "", 1)
    script = script.replace("    __edata = .;\n", BSS_IN_DATA + "    __edata = .;\n", 1)
    path = os.path.join(build_dir, "dash_debug.x")
    with open(path, "w") as f:
        f.write(script + "\n")
    return ["-Wl,-T," + path]


def fix_chip_hunks(c_texts, exe_path) -> None:
    """After gcc's link: the hunks of .datachip and .bsschip (asm blocks with section data_c, bss_c) in chip memory.
    This ld keeps them apart, last (after .text, .data and .bss, as its script orders them), but drops their
    MEMF_CHIP: it is set here in the table of the HUNK_HEADER (bit 30 of each size), as dashc writes it."""
    import struct
    texts = list(c_texts)
    want = [k for k in (".datachip", ".bsschip") if any(f".section {k}" in t for t in texts)]
    if not want:
        return
    with open(exe_path, "rb") as f:
        data = bytearray(f.read())
    if len(data) < 20 or struct.unpack(">I", data[:4])[0] != 0x3F3 or struct.unpack(">I", data[4:8])[0] != 0:
        return
    first, last = struct.unpack(">II", data[12:20])
    count = last - first + 1
    for k in range(count - len(want), count):
        at = 20 + 4 * k
        size = struct.unpack(">I", data[at:at + 4])[0]
        data[at:at + 4] = struct.pack(">I", (size & 0x3FFFFFFF) | 0x40000000)
    with open(exe_path, "wb") as f:
        f.write(data)
