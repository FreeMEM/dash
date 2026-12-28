#!/usr/bin/env python3
"""Run Dash programs inside FS-UAE and collect their output.

Uses the Kickstart ROM in $DASH_KICKSTART (or --kickstart), or the AROS
replacement built into FS-UAE when none is given, and SDL's offscreen
video driver, so no window appears. All the
programs run in one boot: a host directory is mounted as DH0: and its
S:Startup-Sequence runs each program with its output redirected to a file.

    tools/emu_run.py prog.dash [otro.dash ...]   # compile and run
    tools/emu_run.py --opt prog.dash             # compile with -O
    tools/emu_run.py --dash2 prog.dash           # compile with ./dash (without --gcc; with C in it, through C)
    tools/emu_run.py bin/programa                # already compiled

    tools/emu_run.py --autoclose 3 ventana.dash  # ends by itself after 3 s
    tools/emu_run.py --autoclose 20 --screenshot 15 shot.png ventana.dash   # picture of the screen
    tools/emu_run.py --autoclose 600 --screenshot 120 a.png --screenshot 300 b.png video.dash   # several

Libraries that are not in the Kickstart ROM (asl.library, diskfont.library...)
come from $DASH_EMU_SYS (or --system): a directory with Libs/, C/ (Assign, MakeDir)
and Classes/ (ReAction) taken from a Workbench disk (see tools/emu_sys_from_hdf.sh).
Any other drawer in it is copied too, and the lines of its S/Startup-Extra run after
the assigns (MUI: see tools/emu_sys_mui.sh).

    tools/emu_run.py --kickstart kick323.rom --system ~/.cache/dash-emu/sys32 --workbench prog.dash

--machine a1200|a500|a1200-32|rtg|coffin takes the ROM, Workbench files and options of a machine of the
test runner from its variables ($DASH_KICKSTART_A500, $DASH_EMU_SYS_32...); --emulator amiberry runs
it in Amiberry (A1200, A500) instead of FS-UAE; --window shows the emulator's window (no time limit);
--follow prints the programs' output while they run (and compiles .dash with DASH_PRINT_FLUSH=1, so
each Print goes out at once). The VS Code extension runs programs this way.

    tools/emu_run.py --machine a500 --window --follow prog.dash

--dbgserver PORT runs the first program (built with ./dash --debug) under tools/amiga/dbgserver.dash, the
debugger of Dash 2.0 (the dbg_* builtins) on the network: the PC connects to 127.0.0.1:PORT and drives it with
lines of text (the VS Code extension does, editor/vscode/dashDebug.js; dashc/tests/depurar_vscode.py tests it).

--workbench runs C:LoadWB from those files before the programs, as on a real Amiga:
in AmigaOS 3.2 window.class (ReAction) waits for the Workbench when it is opened.

--debug CMD (repeatable) talks to FS-UAE's debugger: a program that calls debug_break()
stops the emulated machine there, each CMD is sent in turn while the debugger waits
("r" registers, "m addr n" memory, "d addr n" disassembly, "t" one instruction, "H n"
history...), then "g" so the program goes on. What the debugger said is printed at the end.

    tools/emu_run.py --debug r --debug "m 4 2" prog.dash

A program that never ends (an EventLoop waiting for the close gadget
without --autoclose, a crash) stops the boot: it and the ones after it are reported as TIMEOUT.
"""

import argparse
import contextlib
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

import temporales

ROOT = Path(__file__).resolve().parent.parent

FSUAE_CONFIG = """\
[fs-uae]
amiga_model = A1200
fast_memory = 8192
hard_drive_0 = {hd}
hard_drive_0_label = DH0
fullscreen = 0
floppy_drive_volume = 0
volume = 0
uae_sound_output = interrupts
automatic_input_grab = 0
uae_cpu_speed = max
{kickstart}"""


# The machine of CoffinOS (Amiberry's and FS-UAE's coffin configurations): 68040 with JIT at full speed, 8 MB of
# Chip, 512 MB of Zorro III Fast, uaegfx on Zorro III (32-bit RTG), the PC's bsdsocket
COFFIN_CONFIG = ("cpu = 68040-NOMMU\njit_compiler = 1\nuae_cpu_speed = max\nchip_memory = 8192\n"
                 "zorro_iii_memory = 524288\ngraphics_card = uaegfx-z3\ngraphics_memory = 65536\n"
                 "bsdsocket_library = 1\nuae_rtg_modes = 0x112\n")
# and the same in Amiberry: the whole configuration, from tools/coffin/coffin.uae.in (Amiberry's own keys, as in
# ~/Amiberry/Configurations/coffin.uae; with only the -s options of a quickstart A1200 the Workbench stays on AGA)
COFFIN_AMIBERRY = ROOT / "tools" / "coffin" / "coffin.uae.in"


# --machine: the emulated machines of the test runner, each with its ROM and Workbench files from the
# environment (the same variables as tests/run_tests.py) and its FS-UAE options
MACHINES = {
    "a1200": dict(rom="DASH_KICKSTART", system="DASH_EMU_SYS", config="", workbench=False, model="A1200"),
    "a500": dict(rom="DASH_KICKSTART_A500", system="DASH_EMU_SYS", config="amiga_model = A500\n",
                 workbench=False, model="A500"),
    "a1200-32": dict(rom="DASH_KICKSTART_32", system="DASH_EMU_SYS_32", config="", workbench=True, model="A1200"),
    "rtg": dict(rom="DASH_KICKSTART_32", system="DASH_EMU_SYS_32_RTG", workbench=False, model="A1200",
                config="cpu = 68040\nfpu = 68040\njit_compiler = 1\nuae_cpu_speed = max\n"
                       "zorro_iii_memory = 131072\ngraphics_card = uaegfx\n"),
    # an Amiga like CoffinOS (docs/COFFIN_EMU_LOOP.md): it boots its own disk ($DASH_EMU_DISK_COFFIN, a copy
    # each time) with the Workbench, Trasfondo, MUI...; the programs come from DASHRUN: (see run_programs)
    "coffin": dict(rom="DASH_KICKSTART_32", system=None, disk="DASH_EMU_DISK_COFFIN", workbench=False, model="A1200",
                   config=COFFIN_CONFIG),
}


FLUSH_PRINT = False      # set by --follow (compile_dash builds with DASH_PRINT_FLUSH)
DASH2 = False            # set by --dash2: .dash with ./dash, not ./dash --gcc


def _stop_on_signal(*_):
    """Stopped from outside (a VS Code task, a terminal closed): the finally that kills the emulator runs."""
    raise SystemExit(130)


class EmuResults(list):
    """The EmuResult of each program; debugger: what FS-UAE's debugger printed (--debug)."""
    debugger = ""


def _debugger_session(proc, commands, transcript):
    """Read FS-UAE's console; each time its debugger waits (a '>' prompt after it was
    activated), send the next command, or "g" once they are used up."""
    pending = list(commands)
    active = False
    since = b""
    while True:
        try:
            chunk = os.read(proc.stdout.fileno(), 4096)
        except OSError:
            break
        if not chunk:
            break
        transcript.append(chunk)
        since += chunk
        active = active or b"activate_console" in since or b"Next PC:" in since
        if active and since.endswith(b">"):
            command = pending.pop(0) if pending else "g"
            try:
                proc.stdin.write((command + "\n").encode())
                proc.stdin.flush()
            except OSError:
                break
            transcript.append(command.encode() + b"\n")
            since = b""


class EmuResult:
    def __init__(self, name, output, rc):
        self.name = name
        self.output = output   # text the program printed (None if it never ran)
        self.rc = rc           # return code, or None on timeout

    @property
    def timed_out(self):
        return self.rc is None


def compile_dash(src: Path, exe: Path, optimize: bool, autoclose: int = 0, fpu: bool = False) -> None:
    opts = (["-O"] if optimize else []) + (["--fpu"] if fpu else [])
    env = dict(os.environ)
    if autoclose:
        env["DASH_TEST_AUTOCLOSE"] = str(autoclose)
    if FLUSH_PRINT:
        env["DASH_PRINT_FLUSH"] = "1"          # --follow: each Print goes out at once
    # --dash2: ./dash (its own compiler; a program with C, or an option only the C path has, goes through C with
    # gcc by itself); else ./dash --gcc (the tests of the C path)
    cmd = [sys.executable, str(ROOT / "dash")] + ([] if DASH2 else ["--gcc"]) + [str(src), "-o", str(exe)] + opts
    result = subprocess.run(cmd, capture_output=True, text=True, env=env)
    if result.returncode != 0 or not exe.exists():
        raise RuntimeError(f"{src}: compile failed\n{result.stdout}{result.stderr}")


SHOT_SOURCE = Path(__file__).resolve().parent / "amiga" / "shot.c"


def shot_tool() -> Path:
    """tools/amiga/shot.c built with the Amiga toolchain (cached next to the emulator files, by the
    source's hash: other checkouts may have another version)."""
    import hashlib
    key = hashlib.sha1(SHOT_SOURCE.read_bytes()).hexdigest()[:12]
    exe = Path(os.path.expanduser(f"~/.cache/dash-emu/shot_{key}"))
    if not exe.exists():
        exe.parent.mkdir(parents=True, exist_ok=True)
        gcc = "/opt/amiga/bin/m68k-amigaos-gcc"
        build = subprocess.run([gcc, "-O2", "-noixemul", "-o", str(exe), str(SHOT_SOURCE)],
                               capture_output=True, text=True)
        if build.returncode != 0:
            raise RuntimeError(f"cannot build {SHOT_SOURCE}: {build.stderr[-300:]}")
    return exe


def _ppm_complete(ppm: Path) -> bool:
    """The PPM from shot.c is all there (it is written with one Write, but may be seen half-way)."""
    try:
        data = ppm.read_bytes()
        parts = data.split(b"\n", 3)
        width, height = map(int, parts[1].split())
        return len(parts) == 4 and len(parts[3]) >= width * height * 3
    except (OSError, ValueError, IndexError):
        return False


def planar_complete(dsh: Path) -> bool:
    """The planes of tools/amiga/shot.c (FILE.dsh) are all there."""
    try:
        data = dsh.read_bytes()
        head, _, _ = data.partition(b"\n")
        _, w, h, depth, bpr = head.split()
        return len(data) == len(head) + 1 + 3 * (1 << int(depth)) + int(h) * int(depth) * int(bpr)
    except (OSError, ValueError):
        return False


def planar_to_png(dsh: Path, png: Path):
    """The planes and palette of tools/amiga/shot.c (FILE.dsh) to PNG."""
    data = dsh.read_bytes()
    head, _, rest = data.partition(b"\n")
    _, w, h, depth, bpr = (int(x) if x.isdigit() else x for x in head.split())
    n = 1 << depth
    pal = rest[:3 * n]
    planes = rest[3 * n:]
    # each pixel's colour index from its bit in each plane, a byte of 8 pixels at a time
    spread = [bytes(((b >> (7 - i)) & 1) for i in range(8)) for b in range(256)]
    rows = bytearray()
    for y in range(h):
        index = bytearray(bpr * 8)
        base = y * depth * bpr
        for plane in range(depth):
            bits = planes[base + plane * bpr: base + (plane + 1) * bpr]
            weight = 1 << plane
            row = b"".join(spread[b] for b in bits)
            for x, v in enumerate(row):
                if v:
                    index[x] += weight
        rows.append(0)
        for i in index[:w]:
            rows += pal[3 * i: 3 * i + 3]
    _write_png(png, w, h, bytes(rows))


def _write_png(png: Path, width: int, height: int, rows: bytes):
    """RGB rows, each with its filter byte (0) first, as a PNG, without extra Python packages."""
    import struct
    import zlib

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xffffffff)
    png.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                    + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def ppm_to_png(ppm: Path, png: Path):
    """Binary PPM (P6) from shot.c to PNG."""
    data = ppm.read_bytes()
    parts = data.split(b"\n", 3)
    width, height = map(int, parts[1].split())
    pixels = parts[3]
    _write_png(png, width, height, b"".join(b"\0" + pixels[y * width * 3:(y + 1) * width * 3] for y in range(height)))


def _free_port():
    """A free port of the PC under 32768 (bgdbserver takes it as a signed 16-bit number)."""
    import random
    import socket
    for _ in range(200):
        port = random.randint(20000, 32000)
        with socket.socket() as s:
            try:
                s.bind(("127.0.0.1", port))
            except OSError:
                continue
            return port
    raise RuntimeError("no free port for bgdbserver")


def _wait_listening(port, timeout=600):
    """Until something listens on this port of the PC (read from /proc: a connection would take
    bgdbserver's only one)."""
    hexport = ":%04X" % port
    deadline = time.time() + timeout
    while time.time() < deadline:
        for name in ("/proc/net/tcp", "/proc/net/tcp6"):
            try:
                rows = Path(name).read_text().splitlines()[1:]
            except OSError:
                continue
            if any(len(c) > 3 and c[1].endswith(hexport) and c[3] == "0A" for c in (r.split() for r in rows)):
                return
        time.sleep(0.1)


def time_limit(args, argv) -> float:
    """The seconds a run may last (0: no limit). --timeout if it is given; else 60, but no limit with the window
    or a debugger (--gdbserver): someone is there, and a debug session lasts what it lasts."""
    if any(a == "--timeout" or a.startswith("--timeout=") for a in argv):
        return args.timeout
    return 0 if args.window or args.gdbserver or getattr(args, "dbgserver", None) else args.timeout


def run_programs(programs, timeout: float = 60.0, optimize: bool = False,
                 kickstart: str = None, autoclose: int = 0, extra_config: str = "",
                 keep: str = None, fpu: bool = False, system: str = None, workbench: bool = False,
                 screenshot: tuple = None, args: list = None, background: list = None,
                 debug: list = None, window: bool = False, follow=None, emulator: str = "fs-uae",
                 model: str = "A1200", gdbserver: int = 0, relay: bool = True, on_disk=None,
                 dbgserver: int = 0, disk: str = None, amiberry_config: Path = None, stall: float = 0,
                 cd: str = None):
    """programs: list of .dash sources or Amiga executables. system: Workbench
    files directory (default $DASH_EMU_SYS). screenshot: (seconds, file.png) saves the
    front screen that many seconds after boot; a list of them takes several in the same run. background: (program, arguments) pairs
    started with Run before the programs, e.g. one that clicks in their windows; their
    output goes to DH0:bg<i>.txt (keep= to read it). debug: commands for FS-UAE's debugger
    when a program calls debug_break() (see --debug). Returns one EmuResult per program, in
    order, in an EmuResults list (.debugger: the debugger's text). window: the emulator's window
    on the screen (and its sound), not hidden; follow(index, text): called with what each program
    writes while it runs. emulator: "fs-uae" or "amiberry" (model A1200 or A500; its own options,
    so extra_config, screenshots and debug are FS-UAE's only). on_disk(hd): called with the emulated
    disk's directory (DH0: on the PC) once it is ready, before the emulator starts: to add files there and
    talk to the programs through it while they run (tools/emu_preview.py). dbgserver: a port; the first
    program runs under tools/amiga/dbgserver.dash, which listens there (see --dbgserver). disk: a hard disk image
    with a whole system (--machine coffin) that boots instead of the Workbench files, from a copy (reflink where the
    file system allows it) thrown away afterwards; the programs then come from a host directory mounted as DASHRUN:,
    whose Run-Sequence that system's Startup-Sequence runs after LoadWB. amiberry_config: that machine in Amiberry, a
    .uae with {kickstart}, {disk} and {run} in it. stall: seconds without a program ending (once the first one
    started) after which the run stops, as if the time were up (the runner then boots again from the next one).
    cd: a directory of the PC mounted as Proyecto: (read and write), the current directory of the programs: they
    find their files with a relative path, as Forja runs them in the drawer of their .dash."""
    if not shutil.which(emulator):
        raise RuntimeError(f"{emulator} not found")
    if disk and not Path(disk).is_file():
        raise RuntimeError(f"disk image not found: {disk}")
    if emulator == "amiberry" and (debug is not None or extra_config.strip() or screenshot and not disk):
        raise RuntimeError("amiberry: --debug, --screenshot and FS-UAE options (--set, --machine rtg) need FS-UAE "
                           "(--screenshot works with --machine coffin)")
    with tempfile.TemporaryDirectory(prefix="dash_emu_") as tmp:
        tmp = Path(tmp)
        hd = tmp / "hd"
        (hd / "S").mkdir(parents=True)
        # Optional mini system from a Workbench disk ($DASH_EMU_SYS): Libs/ (asl,
        # diskfont... are not in the ROM) and C/ (Assign, MakeDir). The boot
        # volume's drawers are LIBS:, C:, FONTS:...; with C:Assign the volumes the
        # Workbench Startup-Sequence assigns are created too, or the first Lock on
        # ENV: or LOCALE: opens a "please insert volume" requester and waits.
        for drawer in ("Fonts", "Locale", "Devs/Keymaps"):
            (hd / drawer).mkdir(parents=True)
        lines = []
        names = []
        inner_port = (_free_port() if relay else gdbserver) if gdbserver else 0
        system = None if disk else system or os.environ.get("DASH_EMU_SYS")
        if system:
            if not Path(system).is_dir():
                raise RuntimeError(f"Workbench files directory not found: {system}")
            for sub in sorted(Path(system).iterdir()):   # Libs, C, Classes, MUI...
                if sub.is_dir() and sub.name != "S":
                    shutil.copytree(sub, hd / sub.name, dirs_exist_ok=True)
            if (hd / "C" / "Assign").exists() and (hd / "C" / "MakeDir").exists():
                lines += ["C:MakeDir RAM:T RAM:ENV RAM:ENV/Sys RAM:Clipboards",
                          "C:Assign ENV: RAM:ENV", "C:Assign T: RAM:T", "C:Assign CLIPS: RAM:Clipboards",
                          "C:Assign LOCALE: SYS:Locale", "C:Assign KEYMAPS: DEVS:Keymaps"]
                if (hd / "Classes").is_dir():   # window.class, gadgets/layout.gadget...
                    lines.append("C:Assign LIBS: SYS:Classes ADD")
                if (hd / "C" / "AddDataTypes").exists() and (hd / "Devs" / "DataTypes").is_dir():
                    lines.append("C:AddDataTypes REFRESH QUIET")   # picture formats (MUI Dtpic)
            # Extra boot commands of that system (MUI: its assigns, see tools/emu_sys_mui.sh)
            extra = Path(system) / "S" / "Startup-Extra"
            if extra.is_file():
                lines += [l for l in extra.read_text().splitlines() if l.strip()]
        # A 68040/68060 leaves some FPU instructions (fsin, fintrz...) to 68040.library, which
        # SetPatch loads: without it a --fpu program stops at the first one
        if re.search(r"^\s*cpu\s*=\s*680[46]0", extra_config, re.M) and not disk:
            if any("SetPatch" in l for l in lines):
                pass   # the system's Startup-Extra runs it already
            elif (hd / "C" / "SetPatch").exists():
                lines.insert(0, "C:SetPatch QUIET")
            else:
                print("68040/68060 without C/SetPatch and Libs/68040.library in the Workbench files: "
                      "--fpu programs may hang (tools/emu_sys_from_hdf.sh copies them)", file=sys.stderr)
        if workbench and not disk:   # a system disk loads its own Workbench
            if not (hd / "C" / "LoadWB").exists():
                raise RuntimeError("--workbench needs C/LoadWB in the Workbench files (tools/emu_sys_from_hdf.sh)")
            lines.append("C:LoadWB")
        # one (seconds, file) pair or a list of them; each one its own dash_shot waiting from here
        shots = [] if not screenshot else [screenshot] if isinstance(screenshot[0], (int, float, str)) \
            else list(screenshot)
        if shots:
            (hd / "C").mkdir(exist_ok=True)
            shutil.copy(shot_tool(), hd / "C" / "dash_shot")
            for i, (seconds, _) in enumerate(shots):
                lines.append(f"Run >NIL: C:dash_shot {int(float(seconds) * 50)} DH0:shot{i}.ppm")
        for i, (prog, bg_args) in enumerate(background or []):
            prog = Path(prog)
            exe = hd / f"b{i}"
            if prog.suffix == ".dash":
                compile_dash(prog, exe, optimize, 0, fpu)
            else:
                shutil.copy(prog, exe)
            # the redirection after the command is the program's (before it, only Run's message)
            lines.append(f"Run >NIL: DH0:b{i} >DH0:bg{i}.txt{' ' + bg_args if bg_args else ''}")
        if cd:
            lines.append("CD Proyecto:")
        for i, prog in enumerate(programs):
            prog = Path(prog)
            exe = hd / f"p{i}"
            if prog.suffix == ".dash":
                compile_dash(prog, exe, optimize, autoclose, fpu)
            else:
                shutil.copy(prog, exe)
            names.append(prog.name)
            extra = f" {args[i]}" if args and i < len(args) and args[i] else ""   # Shell arguments
            if gdbserver and i == 0:
                # the first program under bgdbserver (tools/get_bgdbserver.sh): gdb connects to this port
                # of the PC (the emulator's bsdsocket uses the PC's sockets) and runs it
                # bgdbserver gives the program the boot console: a ./dash --debug program writes where
                # DASH_OUT says instead (the disk of the PC: --follow reads it)
                lines.append('Echo >ENV:DASH_OUT "DH0:dashout.txt" NOLINE')
                # bgdbserver listens on a port of its own; gdb's goes through tools/gdb_relay.py (globals)
                lines.append(f"C:bgdbserver :{inner_port} DH0:p{i}{extra} >DH0:out{i}.txt")
            elif dbgserver and i == 0:
                # the program waits for whoever connects to dbgserver (its arguments come with its "start")
                lines.append(f"C:dbgserver {dbgserver} DH0:p{i} >DH0:out{i}.txt")
            else:
                lines.append(f"DH0:p{i}{extra} >DH0:out{i}.txt")
            lines.append(f'Echo "$RC" >DH0:rc{i}.txt')
        if gdbserver and relay:
            sys.path.insert(0, str(Path(__file__).resolve().parent))
            from gdb_relay import relay as start_relay
            threading.Thread(target=start_relay, args=(gdbserver, "127.0.0.1", inner_port, hd / "p0",
                                                       lambda: _wait_listening(inner_port)), daemon=True).start()
        if gdbserver:
            server = Path(os.environ.get("DASH_BGDBSERVER", Path.home() / ".cache/dash-debug/x/bgdbserver/bgdbserver"))
            if not server.is_file():
                raise RuntimeError(f"bgdbserver not found: {server} (tools/get_bgdbserver.sh, or $DASH_BGDBSERVER)")
            (hd / "C").mkdir(exist_ok=True)
            shutil.copy(server, hd / "C" / "bgdbserver")
            if emulator == "fs-uae" and "bsdsocket_library" not in extra_config:
                extra_config += "bsdsocket_library = 1\n"
        if dbgserver:
            # the debugger of Dash 2.0, built with ./dash (dashc) each time: a moment
            (hd / "C").mkdir(exist_ok=True)
            built = subprocess.run([sys.executable, str(ROOT / "dash"), str(ROOT / "tools" / "amiga" / "dbgserver.dash"),
                                    "-o", str(hd / "C" / "dbgserver")], capture_output=True, text=True)
            if built.returncode:
                raise RuntimeError("tools/amiga/dbgserver.dash does not build: " + (built.stderr or built.stdout).strip())
            if emulator == "fs-uae" and "bsdsocket_library" not in extra_config:
                extra_config += "bsdsocket_library = 1\n"
        lines.append('Echo "fin" >DH0:done.txt')
        # FailAt 1000000: a program that ends with 20 (a runtime error, Dash's TRAP_RUNTIME) or more (127 of the C
        # abort, exit(n) of a C library) does not stop the script, so the next programs run and the end is
        # signalled (its code is in rcN.txt)
        (hd / "S" / "Startup-Sequence").write_text("\n".join(["FailAt 1000000"] + lines) + "\n")
        if disk:
            # the system on the disk runs DASHRUN:Run-Sequence (its own C: has no dash_shot or dbgserver)
            # libraries put in DASHRUN:Libs (--lib, or the runner's on_disk: minigl.library) go to LIBS: of the copy
            text = "\n".join(["FailAt 1000000", "If EXISTS DASHRUN:Libs", "Copy DASHRUN:Libs/#? LIBS: QUIET",
                              "EndIf"] + lines) + "\n"
            for tool in ("dash_shot", "bgdbserver", "dbgserver"):
                text = text.replace(f"C:{tool} ", f"DH0:C/{tool} ")
            (hd / "Run-Sequence").write_text(text.replace("DH0:", "DASHRUN:"), encoding="latin-1")
            # (beside the disk, not in /tmp: it is gigabytes; removed even if this program is killed)
            copy_dir = Path(temporales.carpeta(Path(disk).parent / ".dash_emu"))
            disk_copy = copy_dir / Path(disk).name
            subprocess.run(["cp", "--reflink=auto", str(disk), str(disk_copy)], check=True)
        if on_disk is not None:
            on_disk(hd)
        config = tmp / "run.fs-uae"
        kickstart = kickstart or os.environ.get("DASH_KICKSTART")
        if kickstart and not Path(kickstart).is_file():
            raise RuntimeError(f"Kickstart ROM not found: {kickstart}")
        ks_line = f"kickstart_file = {kickstart}\n" if kickstart else ""
        base = FSUAE_CONFIG.format(hd=hd, kickstart=ks_line)
        if disk:   # DH0-DH2 are the disk's partitions: DASHRUN: is DH9
            base = base.replace(f"hard_drive_0 = {hd}\nhard_drive_0_label = DH0\n",
                                f"hard_drive_0 = {disk_copy}\nhard_drive_9 = {hd}\nhard_drive_9_label = DASHRUN\n"
                                "hard_drive_9_priority = -128\n").replace("fast_memory = 8192\n", "")
        if cd:   # (DH8: DH0-DH2 can be a disk's partitions and DH9 DASHRUN:)
            base += f"hard_drive_8 = {Path(cd).resolve()}\nhard_drive_8_label = Proyecto\nhard_drive_8_priority = -128\n"
        if window:   # to be seen and heard
            base = base.replace("volume = 0\n", "").replace("floppy_drive_volume = 0\n", "floppy_drive_volume = 0\n")
        config.write_text(base + extra_config)

        # DASH_EMU_SDL_VIDEO: otro controlador de vídeo de SDL sin ventana; "x11" bajo xvfb-run con el FS-UAE 3.1 de
        # Ubuntu, que necesita OpenGL y no arranca con "offscreen" (un servidor)
        env = dict(os.environ) if window else \
            dict(os.environ, SDL_VIDEODRIVER=os.environ.get("DASH_EMU_SDL_VIDEO", "offscreen"), SDL_AUDIODRIVER="dummy",
                 ALSOFT_DRIVERS="null")
        transcript = []
        command = ["fs-uae", str(config)]
        if threading.current_thread() is threading.main_thread():   # (tools/emu_preview.py runs it in a thread)
            for sig in (signal.SIGTERM, signal.SIGHUP):
                signal.signal(sig, _stop_on_signal)
        if emulator == "amiberry":
            if not kickstart:
                raise RuntimeError("amiberry needs a Kickstart ROM (--kickstart or the machine's variable)")
            if disk and amiberry_config:
                uae = tmp / "run.uae"
                uae.write_text(Path(amiberry_config).read_text().replace("{kickstart}", kickstart)
                               .replace("{disk}", str(disk_copy)).replace("{run}", str(hd)) +
                               (f"\nfilesystem2=rw,DH8:Proyecto:{Path(cd).resolve()},-128\n" if cd else ""))
                command = ["amiberry", "-f", str(uae), "-G"]
                if not window and shutil.which("xvfb-run"):
                    # with SDL's offscreen driver Amiberry leaves out the graphics card (the Workbench stays on AGA):
                    # a virtual X display of its own instead
                    command = ["xvfb-run", "-a", "-s", "-screen 0 1920x1200x24 -nolisten tcp"] + command
                    env = dict(env, SDL_VIDEODRIVER="x11", TMPDIR=str(tmp))      # (its own folder: stopped, it stays)
                    env.pop("WAYLAND_DISPLAY", None)
                elif window and env.get("WAYLAND_DISPLAY") and env.get("DISPLAY"):
                    # Amiberry 8.5 on Wayland also leaves the Workbench on AGA: through X (XWayland), as the video
                    # of Forja does (its tools/video/preparar.py)
                    env = dict(env, SDL_VIDEODRIVER="x11")
                    env.pop("WAYLAND_DISPLAY", None)
            else:
                command = ["amiberry", "-G", "--model", model, "-r", kickstart,
                           "-s", f"filesystem2=rw,DH0:DH0:{hd},10", "-s", "bsdsocket_emu=true", "-s", "fastmem_size=8"]
                if cd:
                    command += ["-s", f"filesystem2=rw,DH8:Proyecto:{Path(cd).resolve()},-128"]
            proc = subprocess.Popen(command,
                                    cwd=tmp, env=env, stdin=subprocess.DEVNULL,
                                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
        elif debug is not None:   # the debugger talks on FS-UAE's stdin/stdout
            proc = subprocess.Popen(command, cwd=tmp, env=env,
                                    stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                    start_new_session=True)
            reader = threading.Thread(target=_debugger_session, args=(proc, debug, transcript), daemon=True)
            reader.start()
        else:
            # no stdin: a debug_break() without --debug must not wait for commands from the terminal
            proc = subprocess.Popen(command, cwd=tmp, env=env, stdin=subprocess.DEVNULL,
                                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                    start_new_session=True)
        try:
            deadline = time.time() + (timeout if timeout and timeout > 0 else 10 ** 9)
            shown = [0] * len(names)
            def follow_outputs():
                for i in range(len(names)):
                    out_file = hd / ("dashout.txt" if gdbserver and i == 0 else f"out{i}.txt")
                    if follow is not None and out_file.exists():
                        data = out_file.read_bytes()
                        if len(data) > shown[i]:
                            follow(i, data[shown[i]:].decode("latin-1"))
                            shown[i] = len(data)
            ended, progress = -1, time.time()
            while time.time() < deadline and not (hd / "done.txt").exists():
                if proc.poll() is not None:
                    break
                if stall:
                    now = sum((hd / f"rc{i}.txt").exists() for i in range(len(names)))
                    if now != ended or not (hd / "out0.txt").exists():
                        ended, progress = now, time.time()   # (the boot itself is not counted)
                    elif time.time() - progress > stall:
                        break
                follow_outputs()
                time.sleep(0.2)
            time.sleep(0.3)
            follow_outputs()
            # screenshots still to come or being written: wait for them (a picture taken after the
            # programs ended shows the screen without them, but it is what was asked for)
            while time.time() < deadline and proc.poll() is None and \
                    not all(_ppm_complete(hd / f"shot{i}.ppm") for i in range(len(shots))):
                time.sleep(0.2)
            time.sleep(0.3)  # let the last file be flushed to the host
        finally:
            if command[0] == "xvfb-run":
                # with SIGKILL, Xvfb leaves its .X<n>-lock in /tmp, and nobody uses that number again
                with contextlib.suppress(ProcessLookupError, subprocess.TimeoutExpired):
                    os.killpg(proc.pid, signal.SIGTERM)
                    proc.wait(5)
            try:
                os.killpg(proc.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            proc.wait()
            if disk:
                shutil.rmtree(copy_dir, ignore_errors=True)

        if keep:
            shutil.copytree(hd, keep, dirs_exist_ok=True)
        for i, (seconds, png) in enumerate(shots):
            if (hd / f"shot{i}.ppm").exists():
                ppm_to_png(hd / f"shot{i}.ppm", Path(png))
            else:
                print(f"no screenshot at {seconds} s (did a program still run then?)", file=sys.stderr)
        results = EmuResults()
        text = b"".join(transcript).decode("latin-1")
        start = text.find("activate_console")
        if start >= 0:   # from the first stop on, without the stub's note
            text = text[text.find("\n", start) + 1:]
            results.debugger = "\n".join(l for l in text.splitlines()
                                         if not l.startswith(("UAE: ", " -- stub --")))
        for i, name in enumerate(names):
            out_file, rc_file = hd / f"out{i}.txt", hd / f"rc{i}.txt"
            output = out_file.read_text(encoding="latin-1") if out_file.exists() else None  # AmigaOS texts
            rc = None
            if rc_file.exists():
                try:
                    rc = int(rc_file.read_text().strip() or "0")
                except ValueError:
                    rc = None
            results.append(EmuResult(name, output, rc))
        return results


def _put_files(hd, files, libs):
    """--file: next to the programs; --lib: in DASHRUN:Libs, which a disk's Run-Sequence copies to LIBS:"""
    for f in files:
        shutil.copy(f, Path(hd) / Path(f).name)
    if libs:
        (Path(hd) / "Libs").mkdir(exist_ok=True)
        for f in libs:
            shutil.copy(f, Path(hd) / "Libs" / Path(f).name)


def main():
    parser = argparse.ArgumentParser(description="Run Dash programs in FS-UAE (AROS ROM)")
    parser.add_argument("programs", nargs="+")
    parser.add_argument("--opt", "-O", action="store_true", help="compile with -O")
    parser.add_argument("--timeout", type=float, default=60.0)
    parser.add_argument("--autoclose", type=int, default=0, metavar="SECONDS",
                        help="compile .dash in test mode: the program ends by itself after SECONDS "
                             "(for programs that wait for the close gadget)")
    parser.add_argument("--kickstart", help="Kickstart ROM (default: $DASH_KICKSTART, else AROS)")
    parser.add_argument("--fpu", action="store_true", help="compile .dash with --fpu (use --set fpu=68882)")
    parser.add_argument("--system", metavar="DIR", help="Workbench files (Libs/, C/, Classes/; default: $DASH_EMU_SYS)")
    parser.add_argument("--workbench", action="store_true", help="run C:LoadWB first (AmigaOS 3.2 ReAction needs it)")
    parser.add_argument("--keep", metavar="DIR", help="copy the emulated disk (outputs, files the programs wrote) to DIR")
    parser.add_argument("--file", action="append", default=[], metavar="PATH",
                        help="copy a file to the emulated disk, where the programs run (repeatable): the sprites "
                             "and maps a program loads by their name (the VS Code extension's Ver en Amiga)")
    parser.add_argument("--lib", action="append", default=[], metavar="PATH",
                        help="with --machine coffin: a library copied to LIBS: of the disk's copy before the programs "
                             "(repeatable), e.g. minigl.library")
    parser.add_argument("--cd", metavar="DIR",
                        help="mount DIR as Proyecto: and run the programs there, so they find their files with a "
                             "relative path (the VS Code extension: the folder of the .dash)")
    parser.add_argument("--screenshot", nargs=2, action="append", metavar=("SECONDS", "FILE.png"),
                        help="save the front screen SECONDS after boot (tools/amiga/shot.c); repeatable "
                             "for several in the same run; use --autoclose so the program is still open then")
    parser.add_argument("--debug", action="append", metavar="CMD",
                        help="FS-UAE debugger command when a program calls debug_break() "
                             "(repeatable; then \"g\": see the help at the top of this file)")
    parser.add_argument("--set", action="append", default=[], metavar="KEY=VALUE",
                        help="extra FS-UAE option, e.g. --set amiga_model=A500 (repeatable)")
    parser.add_argument("--machine", choices=sorted(MACHINES),
                        help="an emulated machine of the test runner: its ROM and Workbench files from "
                             "$DASH_KICKSTART(_A500/_32) and $DASH_EMU_SYS(_32/_32_RTG), and its options")
    parser.add_argument("--emulator", choices=["fs-uae", "amiberry"], default="fs-uae",
                        help="amiberry: its own bsdsocket (with socket events), A1200 or A500 only")
    parser.add_argument("--window", action="store_true",
                        help="show the emulator's window (and play its sound); no time limit unless --timeout")
    parser.add_argument("--follow", action="store_true", help="print what the programs write while they run")
    parser.add_argument("--dash2", action="store_true",
                        help="compile .dash with ./dash (its own compiler); with C in it or -O, through C with gcc")
    parser.add_argument("--gdbserver", type=int, metavar="PORT",
                        help="run the first program under bgdbserver (tools/get_bgdbserver.sh): m68k-amigaos-gdb "
                             "connects with target remote :PORT (build it with ./dash --debug; tools/gdb_relay.py "
                             "in between, so gdb finds the globals); no time limit unless --timeout")
    parser.add_argument("--dbgserver", type=int, metavar="PORT",
                        help="run the first program (built with ./dash --debug) under tools/amiga/dbgserver.dash, "
                             "Dash 2.0's debugger, listening on PORT of the PC; no time limit unless --timeout")
    parser.add_argument("--no-relay", action="store_true",
                        help="with --gdbserver: bgdbserver itself on PORT, as on a real Amiga (gdb then needs "
                             "tools/gdb_relay.py in between for the globals; the VS Code extension puts it)")
    args = parser.parse_args()
    machine = MACHINES.get(args.machine) if args.machine else None
    kickstart = args.kickstart or (os.environ.get(machine["rom"]) if machine else None)
    system = args.system or (os.environ.get(machine["system"]) if machine and machine["system"] else None)
    disk = os.environ.get(machine["disk"]) if machine and machine.get("disk") else None
    if machine and machine.get("disk") and not disk:
        print(f"--machine {args.machine} needs ${machine['disk']} (its disk image)", file=sys.stderr)
        return 2
    amiberry_disk = bool(disk) and args.emulator == "amiberry"
    if machine and not kickstart:
        print(f"--machine {args.machine} needs ${machine['rom']} (or --kickstart)", file=sys.stderr)
        return 2
    timeout = time_limit(args, sys.argv)
    global FLUSH_PRINT, DASH2
    FLUSH_PRINT = args.follow
    DASH2 = args.dash2
    follow = None
    if args.follow:
        def follow(i, text):
            sys.stdout.write(text)
            sys.stdout.flush()
    try:
        results = run_programs(args.programs, timeout, args.opt, kickstart,
                               args.autoclose,
                               (machine["config"] if machine and not amiberry_disk else "") +
                               "".join(f"{kv.split('=', 1)[0].strip()} = {kv.split('=', 1)[1].strip()}\n"
                                       for kv in args.set),
                               args.keep, args.fpu, system, args.workbench or bool(machine and machine["workbench"]),
                               args.screenshot, debug=args.debug, window=args.window, follow=follow,
                               emulator=args.emulator, model=machine["model"] if machine else "A1200",
                               gdbserver=args.gdbserver or 0, relay=not args.no_relay,
                               dbgserver=args.dbgserver or 0, disk=disk,
                               amiberry_config=COFFIN_AMIBERRY if amiberry_disk else None, cd=args.cd,
                               on_disk=(lambda hd: _put_files(hd, args.file, args.lib))
                               if args.file or args.lib else None)
    except RuntimeError as e:
        print(e, file=sys.stderr)
        return 2
    failed = 0
    for r in results:
        status = "TIMEOUT" if r.timed_out else f"RC={r.rc}"
        if args.follow:                      # the output is already out
            print(f"=== {r.name}: {status}")
        else:
            print(f"=== {r.name}: {status}")
            if r.output:
                print(r.output, end="" if r.output.endswith("\n") else "\n")
        if r.timed_out or r.rc != 0:
            failed += 1
    if args.debug is not None:
        print("=== debugger")
        print(results.debugger or "(no program called debug_break)")
    return 1 if failed else 0


if __name__ == "__main__":
    temporales.preparar()
    sys.exit(main())
