#!/usr/bin/env python3
"""
Dash Language Test Runner

Runs all .dash test files and reports results.
Tests pass if they:
1. Transpile to C without errors
2. Compile to Amiga executable without errors

Usage:
    python3 tests/run_tests.py           # Run all tests
    python3 tests/run_tests.py test_x    # Run specific test
    python3 tests/run_tests.py --verbose # Show detailed output
    python3 tests/run_tests.py --emu     # Also run tests with "# expect-out:" in FS-UAE
    python3 tests/run_tests.py --emu --emu-a500 --emu-32   # on all three emulated machines

A test can list the exact output it must print when run on the Amiga with
"# expect-out: <line>" lines (one per printed line, in order; "# expect-rc: N" the return code, 0 if not
given; "# no-memcheck" leaves the test out of --memcheck runs). With --emu
those tests run in FS-UAE (tools/emu_run.py, Kickstart from $DASH_KICKSTART
or the AROS ROM built into FS-UAE) and their output is compared.
"# emu-needs: asl.library" runs a test only when $DASH_EMU_SYS has Libs/asl.library ("Keymaps/e": Devs/Keymaps/e)
(Devs/ for a .device, Classes/ for a .class, .gadget or .image; tools/emu_sys_from_hdf.sh extracts them
from a Workbench hard file).

Machines (EMU_MACHINES): --emu is an A1200 with Kickstart 3.1, --emu-a500 an A500
(68000) with 3.1 ($DASH_KICKSTART_A500), --emu-32 an A1200 with AmigaOS 3.2
($DASH_KICKSTART_32 and $DASH_EMU_SYS_32: the files of a 3.2 Workbench).
Tests with "# emu-net: PORT" run in their own boot with FS-UAE's bsdsocket.library (the PC's
network) and an echo server on 127.0.0.1:PORT of the PC (one line in, "eco: <line>" out);
"# emu-net-tls: PORT" makes it a TLS server, "# emu-http: PORT" an HTTP server that answers every request with JSON:
its method, path, Content-Type, X-Prueba header and body (lib/red/http.dash); "# emu-net-tls-cert: PORT FILE"
(repeatable) one more TLS echo server with the certificate of FILE (tests/certs: self-signed); "# emu-net-tls-hurry:
PORT" one more that hangs up if the TLS hello has not come 4 s after connecting. Tests with "# emu-needs: amisslmaster.library" boot
the system in $DASH_EMU_SYS_SSL / $DASH_EMU_SYS_32_SSL (tools/emu_sys_amissl.sh), not on the A500.
Tests with "# emu-needs: muimaster.library" run in a second boot with MUI 5 installed
($DASH_EMU_SYS_MUI, $DASH_EMU_SYS_32_MUI: tools/emu_sys_mui.sh); not on the A500 (MUI needs a 68020).
Tests with "# emu-needs: minigl.library" (gl_*) run on --emu-coffin with $DASH_EMU_MINIGL, a minigl.library 29 or
newer that goes to LIBS: of the disk's copy (MiniGL Classic over its Wazp3D); the other machines skip them.
"# emu-catalog: lib/x.ct" (repeatable) compiles that .ct with tools/catalogo.py into DH0:Catalogs/<language>/ (the
test's PROGDIR:) before the boot (dashweb D71). "# emu-file: data/x.txt" (repeatable) copies that file to DH0:;
with "# emu-args: <DH0:x.txt" it is the program's input.
"# emu-shot: SECONDS X Y RRGGBB" (repeatable) runs a test in its own boot with a screenshot that many
seconds after boot (tools/emu_run.py --screenshot, all of them in the same run): pixel X,Y of the front
screen must have that colour. Not on the A500 (reading the screen takes seconds there).
"# fpu" builds a test as ./dash --fpu and runs it on a 68040 (with C:SetPatch and 68040.library from the
Workbench files, tools/emu_sys_from_hdf.sh); not on the A500.
"# dash-direct: <options>" runs, in the emulator, the program built by ./dash straight to hunk with those options
(the C of ./dash --gcc must still compile): for what only the direct path does.
"# workbench" runs a test only on the machines that load the Workbench first (--emu-32).
"# rtg" runs a test only with --emu-32, in its own boot on a 68040 with a graphics card (FS-UAE's uaegfx and
Picasso96) and the files of $DASH_EMU_SYS_32_RTG (a 3.2 Workbench on a 16-bit RTG screen: dashweb's
tools/emu_sys_rtg.sh); skipped without it.
"""

import contextlib
import os
import sys
import re
import shutil
import subprocess
import argparse
import tempfile
from pathlib import Path
from dataclasses import dataclass
from typing import List, Optional
import time

try:
    import fcntl
except ImportError:
    fcntl = None        # (Windows: no emulated Amiga tests there)

# Add project root to path
PROJECT_ROOT = Path(__file__).parent.parent
NET_WAIT = 600          # seconds a run waits for a port of the network tests that another program has
sys.path.insert(0, str(PROJECT_ROOT))


@dataclass
class TestResult:
    """Result of a single test."""
    name: str
    passed: bool
    transpile_ok: bool
    compile_ok: bool
    error_message: Optional[str] = None
    duration: float = 0.0
    compile_skipped: bool = False


def find_tests(test_dir: Path, pattern: Optional[str] = None) -> List[Path]:
    """Find all test files."""
    tests = []
    for f in sorted(test_dir.glob("*.dash")):
        if pattern is None or pattern in f.stem:
            tests.append(f)
    return tests


def autoclose_seconds(test_file: Path) -> str:
    """'# autoclose: N': built in test mode (DASH_TEST_AUTOCLOSE, as tools/emu_run.py --autoclose)."""
    for l in test_file.read_text().splitlines():
        if l.strip().startswith("# autoclose:"):
            return l.split("# autoclose:", 1)[1].strip()
    return ""


def wants_profile(test_file: Path) -> bool:
    """'# profile': built as ./dash --profile (dashweb D23)."""
    return any(l.strip() == "# profile" for l in test_file.read_text().splitlines())


def expected_rc(test_file: Path) -> int:
    """'# expect-rc: N': the program's return code in the emulator (0 if not given; 20: a runtime error)."""
    for l in test_file.read_text().splitlines():
        if l.strip().startswith("# expect-rc:"):
            return int(l.split("# expect-rc:", 1)[1].strip())
    return 0


def ignored_output(test_file: Path) -> List[str]:
    """'# ignore-out: <prefix>': output lines starting so are not compared (they change run to run)."""
    return [l.split("# ignore-out:", 1)[1].strip()
            for l in test_file.read_text().splitlines() if l.strip().startswith("# ignore-out:")]


def wants_workbench(test_file: Path) -> bool:
    """'# workbench': only on the machines that load the Workbench before the programs (--emu-32)."""
    return any(l.strip() == "# workbench" for l in test_file.read_text().splitlines())


def wants_rtg(test_file: Path) -> bool:
    """'# rtg': with --emu, run only on the 3.2 machine with a graphics card (D50)."""
    return any(l.strip() == "# rtg" for l in test_file.read_text().splitlines())


def wants_fpu(test_file: Path) -> bool:
    """'# fpu': built as ./dash --fpu (68020 + 68881 code) and, with --emu, run on a 68040 (D46)."""
    return any(l.strip() == "# fpu" for l in test_file.read_text().splitlines())


def direct_options(test_file: Path) -> Optional[List[str]]:
    """'# dash-direct: <options>': the program the emulator runs is built by ./dash straight to hunk (dashc), with
    those options, instead of ./dash --gcc (the C build must still compile). For what only the direct path does."""
    for l in test_file.read_text().splitlines():
        if l.startswith("# dash-direct:"):
            return l.split(":", 1)[1].split()
    return None


def wants_memcheck(test_file: Path) -> bool:
    """'# memcheck': the test itself is about --memcheck (its summary is expected output)."""
    return any(l.strip() == "# memcheck" for l in test_file.read_text().splitlines())


def skips_memcheck(test_file: Path) -> bool:
    """'# no-memcheck': not run by run_tests.py --memcheck, whose build behaves otherwise on purpose (a field of
    nil stops the normal build, --memcheck reports it and goes on)."""
    return any(l.strip().startswith("# no-memcheck") for l in test_file.read_text().splitlines())


def check_memcheck(lines: List[str], cut_short: bool = False) -> Optional[str]:
    """--memcheck run of a test: no warnings, and nothing alive at exit but what escaped. cut_short: the program ends
    half way (Ctrl-C, program_exit, an error: "# expect-rc: 5"), with what it was using still alive."""
    import re
    errors = [l for l in lines if l.startswith("memcheck: ERROR")]
    if errors:
        return errors[0]
    summary = [l for l in lines if l.startswith("memcheck: vivos")]
    if not summary:
        return None if cut_short else "memcheck: no exit summary"
    m = re.match(r"memcheck: vivos (\d+) objetos y (\d+) strings \(escapados (\d+) y (\d+)\), errores (\d+)",
                 summary[-1])
    if not m:
        return f"memcheck: unreadable summary {summary[-1]!r}"
    objs, strs, obj_esc, str_esc, errs = map(int, m.groups())
    if errs or not cut_short and (objs > obj_esc or strs > str_esc):
        return summary[-1]
    return None


def run_test(test_file: Path, verbose: bool = False, memcheck: bool = False) -> TestResult:
    """Run a single test."""
    name = test_file.stem
    start_time = time.time()

    build_dir = PROJECT_ROOT / "build"
    bin_dir = PROJECT_ROOT / "bin"
    build_dir.mkdir(exist_ok=True)
    bin_dir.mkdir(exist_ok=True)

    c_file = build_dir / f"{name}.c"
    exe_file = bin_dir / f"test_{name}"

    # Step 1: Transpile to C
    transpile_cmd = [
        sys.executable, "-m", "compiler.main",
        str(test_file), "-o", str(c_file)
    ]

    try:
        mc = memcheck or wants_memcheck(test_file)
        result = subprocess.run(
            transpile_cmd,
            capture_output=True,
            text=True,
            cwd=str(PROJECT_ROOT),
            timeout=30,
            env=dict(os.environ, DASH_MEMCHECK_C="1" if mc else "0",
                     DASH_PROFILE="1" if wants_profile(test_file) else "0",
                     DASH_TEST_AUTOCLOSE=autoclose_seconds(test_file))
        )
        transpile_ok = result.returncode == 0

        if not transpile_ok:
            duration = time.time() - start_time
            error_msg = result.stderr.strip() if result.stderr else "Transpilation failed"
            if verbose:
                print(f"  Transpile error: {error_msg}")
            return TestResult(
                name=name,
                passed=False,
                transpile_ok=False,
                compile_ok=False,
                error_message=error_msg,
                duration=duration
            )
    except subprocess.TimeoutExpired:
        return TestResult(
            name=name,
            passed=False,
            transpile_ok=False,
            compile_ok=False,
            error_message="Transpilation timeout",
            duration=30.0
        )
    except Exception as e:
        return TestResult(
            name=name,
            passed=False,
            transpile_ok=False,
            compile_ok=False,
            error_message=str(e),
            duration=time.time() - start_time
        )

    # Step 1b: lines '# expect-c: <text>' must appear in the generated C, and
    # '# expect-no-c: <text>' must not ("\\n" in it stands for a line break)
    c_text = c_file.read_text(errors="replace")
    # with --memcheck the C has its checks (_DASH_NN...): the expected C is the normal one
    for line in ([] if memcheck and not wants_memcheck(test_file) else test_file.read_text().splitlines()):
        problem = None
        if line.startswith("# expect-c:"):
            wanted = line[len("# expect-c:"):].strip()
            if wanted not in c_text:
                problem = f"generated C lacks: {wanted}"
        elif line.startswith("# expect-no-c:"):
            unwanted = line[len("# expect-no-c:"):].strip().replace("\\n", "\n")
            if unwanted in c_text:
                problem = f"generated C has: {unwanted}"
        if problem:
            return TestResult(
                name=name,
                passed=False,
                transpile_ok=True,
                compile_ok=False,
                error_message=problem,
                duration=time.time() - start_time
            )

    # Step 2: Compile C to Amiga executable
    gcc_path = "/opt/amiga/bin/m68k-amigaos-gcc"
    if not os.path.exists(gcc_path):
        # Skip compilation if GCC not available
        duration = time.time() - start_time
        if verbose:
            print(f"  GCC not found, skipping compilation")
        return TestResult(
            name=name,
            passed=True,  # Pass if transpilation worked
            transpile_ok=True,
            compile_ok=False,
            duration=duration,
            compile_skipped=True
        )

    from compiler.cflags import opt_flags
    compile_cmd = [
        gcc_path,
        "-noixemul",
        *opt_flags(),  # same as ./dash by default (compiler/cflags.py)
        # a runtime call without its prototype (a header missing): a stack call to a register library, or
        # libamiga's stub at best (GetVPModeID in the MUI runtime, docs/IDE_VIDEO_LOOP.md v9)
        "-Werror=implicit-function-declaration",
        "-I/opt/amiga/m68k-amigaos/ndk-include",
        "-L/opt/amiga/m68k-amigaos/lib",
        str(c_file),
        "-o", str(exe_file),
        "-lm",
    ]
    # '# memcheck' (or run_tests.py --memcheck): built as ./dash --memcheck
    if memcheck or wants_memcheck(test_file):
        compile_cmd.insert(1, "-DDASH_MEMCHECK")
    from compiler.cflags import cpu_flags
    if wants_fpu(test_file):   # as ./dash --fpu
        compile_cmd[1:1] = cpu_flags("68020", True)
    from compiler.cflags import mui_flags
    try:   # MUI SDK headers (tools/get_mui_sdk.sh), same as ./dash
        compile_cmd[1:1] = mui_flags([c_file.read_text()])
        from compiler.cflags import amissl_flags   # AmiSSL SDK (tools/get_amissl.sh)
        compile_cmd[1:1] = amissl_flags([c_file.read_text()])
        from compiler.cflags import link_flags     # @link (dashweb D10), as ./dash
        link_includes, link_files = link_flags([c_file.read_text()])
        compile_cmd[1:1] = link_includes
        from compiler.cflags import link_args
        compile_cmd[compile_cmd.index(str(c_file)) + 1:compile_cmd.index(str(c_file)) + 1] = link_args(link_files)
    except FileNotFoundError as e:
        return TestResult(name=name, passed=False, transpile_ok=True, compile_ok=False,
                          error_message=str(e), duration=time.time() - start_time)
    from compiler.softfloat import softfloat_objects, uses_float
    if uses_float(c_file.read_text()) and not wants_fpu(test_file):
        compile_cmd[-3:-3] = softfloat_objects(gcc_path)  # same as ./dash
    from compiler.softfloat import softfloat_double_objects, uses_double
    if uses_double(c_file.read_text()) and not wants_fpu(test_file):   # Double (Lorraine D1)
        compile_cmd[-3:-3] = [o for o in softfloat_double_objects(gcc_path) if o not in compile_cmd]
    from compiler.clibs import libraries_for    # zlib, Ryu (Lorraine D6, D1), as ./dash
    compile_cmd[-3:-3] = libraries_for([c_file.read_text()], gcc_path,
                                       cpu_flags("68020", True) if wants_fpu(test_file) else [])

    try:
        result = subprocess.run(
            compile_cmd,
            capture_output=True,
            text=True,
            timeout=60
        )
        compile_ok = result.returncode == 0
        if compile_ok:
            from compiler.cflags import fix_chip_hunks   # asm data_c/bss_c, as ./dash
            fix_chip_hunks([c_file.read_text()], exe_file)

        if not compile_ok:
            duration = time.time() - start_time
            error_msg = result.stderr.strip() if result.stderr else "Compilation failed"
            if verbose:
                print(f"  Compile error: {error_msg}")
            return TestResult(
                name=name,
                passed=False,
                transpile_ok=True,
                compile_ok=False,
                error_message=error_msg,
                duration=duration
            )
    except subprocess.TimeoutExpired:
        return TestResult(
            name=name,
            passed=False,
            transpile_ok=True,
            compile_ok=False,
            error_message="Compilation timeout",
            duration=60.0
        )
    except Exception as e:
        return TestResult(
            name=name,
            passed=False,
            transpile_ok=True,
            compile_ok=False,
            error_message=str(e),
            duration=time.time() - start_time
        )

    direct = direct_options(test_file)
    if direct is not None and (PROJECT_ROOT / "dashc" / "dashc").exists():
        # (--memcheck as the C build, -DDASH_MEMCHECK: the program only, not its handler)
        mc = ["--memcheck"] if (memcheck or wants_memcheck(test_file)) and "--memcheck" not in direct else []
        result = subprocess.run([str(PROJECT_ROOT / "dash"), str(test_file), "-o", str(exe_file), *direct, *mc],
                                capture_output=True, text=True, cwd=str(PROJECT_ROOT), timeout=60)
        if result.returncode != 0:
            return TestResult(name=name, passed=False, transpile_ok=True, compile_ok=False,
                              error_message="./dash: " + (result.stdout + result.stderr).strip()[:300],
                              duration=time.time() - start_time)

    handler = emu_handler(test_file)
    if handler is not None:
        # '# emu-handler: x.dash': that DOS handler, built the same way as the test (--gcc, or ./dash with its
        # dash-direct options), goes to the emulated disk as DH0:h_<test> (run_emu_boot)
        cmd = [str(PROJECT_ROOT / "dash"), "--handler", str(PROJECT_ROOT / handler), "-o", str(bin_dir / f"h_{name}")]
        cmd[1:1] = ["--gcc"] if direct is None else []
        cmd += direct or (["--fpu"] if wants_fpu(test_file) else [])
        result = subprocess.run(cmd, capture_output=True, text=True, cwd=str(PROJECT_ROOT), timeout=120,
                                env={k: v for k, v in os.environ.items() if k != "DASH_TEST_AUTOCLOSE"})
        if result.returncode != 0:
            return TestResult(name=name, passed=False, transpile_ok=True, compile_ok=False,
                              error_message="handler: " + (result.stdout + result.stderr).strip()[-300:],
                              duration=time.time() - start_time)

    duration = time.time() - start_time
    return TestResult(
        name=name,
        passed=True,
        transpile_ok=True,
        compile_ok=True,
        duration=duration
    )


def emu_handler(test_file: Path) -> Optional[str]:
    """'# emu-handler: examples/handler_ram.dash': a DOS handler the test mounts (docs/HANDLER_LOOP.md)"""
    for l in test_file.read_text().splitlines():
        if l.startswith("# emu-handler:"):
            return l.split(":", 1)[1].strip()
    return None


def emu_hardfile(test_file: Path) -> bool:
    """'# emu-hardfile': a raw disk on uaehf.device unit 1 (FS-UAE hard_drive_1, nothing mounted), 256 blocks of 512
    bytes, each block i starting with "BLOQ" and i in four digits (the handler tests read it with dev_read)"""
    return any(l.strip() == "# emu-hardfile" for l in test_file.read_text().splitlines())


def hardfile_config() -> str:
    image = PROJECT_ROOT / "build" / "emu_bloques.img"
    image.parent.mkdir(exist_ok=True)
    data = bytearray(512 * 256)
    for i in range(256):
        data[i * 512:i * 512 + 8] = b"BLOQ%04d" % i
    image.write_bytes(bytes(data))
    return f"hard_drive_1 = {image}\nhard_drive_1_type = rdb\n"


def run_error_test(test_file: Path) -> TestResult:
    """Run a test that must fail to transpile with an expected message.

    The file declares the message with a line '# expect: <text>'.
    """
    name = f"errors/{test_file.stem}"
    start_time = time.time()
    expected = None
    for line in test_file.read_text().splitlines():
        if line.startswith("# expect:"):
            expected = line[len("# expect:"):].strip()
            break

    result = subprocess.run(
        [sys.executable, "-m", "compiler.main", str(test_file),
         "-o", str(PROJECT_ROOT / "build" / f"err_{test_file.stem}.c")],
        capture_output=True, text=True, cwd=str(PROJECT_ROOT), timeout=30
    )
    output = result.stdout + result.stderr
    duration = time.time() - start_time

    if expected is None:
        error = "missing '# expect:' line"
    elif result.returncode == 0:
        error = f"transpiled but should fail with: {expected}"
    elif expected not in output:
        error = f"expected '{expected}', got: {output.strip()[:200]}"
    else:
        error = None

    # '# expect-dash: <text>': ./dash (straight to hunk) must fail too, with that text
    expected_dash = next((l[len("# expect-dash:"):].strip() for l in test_file.read_text().splitlines()
                          if l.startswith("# expect-dash:")), None)
    if error is None and expected_dash is not None and (PROJECT_ROOT / "dashc" / "dashc").exists():
        direct = subprocess.run(
            [str(PROJECT_ROOT / "dash"), str(test_file),
             "-o", str(PROJECT_ROOT / "build" / f"err_{test_file.stem}")],
            capture_output=True, text=True, cwd=str(PROJECT_ROOT), timeout=60
        )
        out = direct.stdout + direct.stderr
        if direct.returncode == 0:
            error = f"./dash compiled it but should fail with: {expected_dash}"
        elif expected_dash not in out:
            error = f"./dash: expected '{expected_dash}', got: {out.strip()[:200]}"

    return TestResult(name=name, passed=error is None, transpile_ok=False,
                      compile_ok=False, error_message=error, duration=duration)


def run_runtime_host_test() -> Optional[TestResult]:
    """Build and run tests/runtime/host_harness.c with the host gcc.
    Returns None when no host gcc is available."""
    import shutil
    if not shutil.which("gcc"):
        return None
    from compiler.codegen import CTemplates
    start_time = time.time()
    harness = (PROJECT_ROOT / "tests" / "runtime" / "host_harness.c").read_text()
    runtime = "".join([CTemplates.MEMORY_RUNTIME, CTemplates.ARRAY_RUNTIME,
                       CTemplates.STRING_RUNTIME, CTemplates.TEXT_RUNTIME, CTemplates.REFCOUNT_RUNTIME,
                       CTemplates.FIXED_RUNTIME])
    build_dir = PROJECT_ROOT / "build"
    build_dir.mkdir(exist_ok=True)
    src = build_dir / "runtime_host.c"
    exe = build_dir / "runtime_host"
    src.write_text(harness.replace("/*RUNTIME*/", runtime))
    # normal build, then the --memcheck build with AddressSanitizer (catches a
    # runtime that reads or writes outside its blocks) when the host gcc has it
    error = None
    for flags in ([], ["-DDASH_MEMCHECK", "-fsanitize=address,undefined", "-g"]):
        build = subprocess.run(["gcc", "-std=gnu99", "-Wall", "-Wno-unused-function", *flags, "-o", str(exe), str(src), "-lm"],
                               capture_output=True, text=True)
        if build.returncode != 0 and flags:
            build = subprocess.run(["gcc", "-std=gnu99", "-Wall", "-Wno-unused-function", "-DDASH_MEMCHECK",
                                    "-o", str(exe), str(src), "-lm"], capture_output=True, text=True)
        tag = " (memcheck)" if flags else ""
        if build.returncode != 0:
            error = f"host build failed{tag}: " + build.stderr.strip()[:200]
            break
        # the pool is deleted at exit without freeing each block: not leaks
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=60,
                             env=dict(os.environ, ASAN_OPTIONS="detect_leaks=0"))
        if run.returncode != 0:
            error = (run.stdout.strip() + " " + run.stderr.strip())[:300] + tag
            break
    return TestResult(name="runtime/host", passed=error is None, transpile_ok=True,
                      compile_ok=error is None, error_message=error,
                      duration=time.time() - start_time)


def run_multifile_test(test_file: Path) -> TestResult:
    """Transpile a test that imports modules with --multifile and compile every .c."""
    import shutil
    name = f"multifile/{test_file.stem}"
    start_time = time.time()
    out_dir = PROJECT_ROOT / "build" / f"{test_file.stem}_multi"
    shutil.rmtree(out_dir, ignore_errors=True)
    result = subprocess.run(
        [sys.executable, "-m", "compiler.main", str(test_file), "-o", str(out_dir), "--multifile"],
        capture_output=True, text=True, cwd=str(PROJECT_ROOT), timeout=60
    )
    error = None
    if result.returncode != 0:
        error = (result.stderr or "multifile transpile failed").strip()[:200]
    else:
        gcc_path = "/opt/amiga/bin/m68k-amigaos-gcc"
        if os.path.exists(gcc_path):
            c_files = [str(f) for f in sorted(out_dir.glob("*.c"))]
            from compiler.softfloat import softfloat_objects, uses_float
            softfloat = (softfloat_objects(gcc_path)
                         if any(uses_float(Path(f).read_text()) for f in c_files) else [])
            from compiler.softfloat import softfloat_double_objects, uses_double
            if any(uses_double(Path(f).read_text()) for f in c_files):
                softfloat += [o for o in softfloat_double_objects(gcc_path) if o not in softfloat]
            from compiler.clibs import libraries_for
            softfloat += libraries_for((Path(f).read_text() for f in c_files), gcc_path)
            from compiler.cflags import mui_flags
            from compiler.cflags import link_flags
            from compiler.cflags import amissl_flags
            try:   # MUI SDK headers when a module uses MUI; AmiSSL's for TLS; @link files (dashweb D10)
                mui = mui_flags(Path(f).read_text() for f in c_files)
                mui += amissl_flags([Path(f).read_text() for f in c_files])
                link_includes, link_files = link_flags([Path(f).read_text() for f in c_files])
            except FileNotFoundError as e:
                mui, link_includes, link_files, error = [], [], [], str(e)
            build = subprocess.run(
                [gcc_path, "-noixemul", "-O2", "-I/opt/amiga/m68k-amigaos/ndk-include", f"-I{out_dir}", *mui,
                 *link_includes, "-L/opt/amiga/m68k-amigaos/lib", *c_files, *link_files, *softfloat,
                 "-o", str(out_dir / "a.out"), "-lm"],
                capture_output=True, text=True, timeout=120
            )
            if build.returncode != 0 and not error:
                error = build.stderr.strip()[:200]
            elif build.returncode == 0:
                from compiler.cflags import fix_chip_hunks   # asm data_c/bss_c, as ./dash
                fix_chip_hunks((Path(f).read_text() for f in c_files), out_dir / "a.out")
    return TestResult(name=name, passed=error is None, transpile_ok=error is None,
                      compile_ok=error is None, error_message=error,
                      duration=time.time() - start_time)


def expected_output(test_file: Path) -> Optional[List[str]]:
    """Lines declared with '# expect-out:', or None if the test declares none."""
    lines = [l.split("# expect-out:", 1)[1].strip()
             for l in test_file.read_text().splitlines() if l.strip().startswith("# expect-out:")]
    return lines or None


# Emulated machines: option, result prefix, label, Kickstart and Workbench files
# variables (None: FS-UAE's defaults), FS-UAE options, timeout for the whole boot (all
# the tests of a machine run in one boot; --memcheck builds are slower, and other
# sessions may be running emulators at the same time; it is for 250 tests, and grows with
# more of them: with 557 it was not enough on a busy PC, and the one of the moment failed) and stall, the most seconds one test
# may take: past it, it counts as hung and the machine boots again with the ones after it
EMU_MACHINES = [
    dict(option="emu", prefix="emu", label="FS-UAE A1200", rom_env=None, sys_env="DASH_EMU_SYS",
         mui_sys_env="DASH_EMU_SYS_MUI", config="", timeout=720, stall=300, workbench=False),
    # 68000: catches what a 68020 forgives (libgcc calls for 32-bit mul/div/mod, odd addresses)
    dict(option="emu_a500", prefix="emu500", label="FS-UAE A500", rom_env="DASH_KICKSTART_A500",
         sys_env="DASH_EMU_SYS", mui_sys_env=None, config="amiga_model = A500\n", timeout=1400, stall=600, workbench=False),
    # AmigaOS 3.2: the current system, and the only one with ReAction. Its window.class
    # waits for the Workbench, so LoadWB runs first, as on a real Amiga
    dict(option="emu_32", prefix="emu32", label="FS-UAE A1200 OS 3.2", rom_env="DASH_KICKSTART_32",
         sys_env="DASH_EMU_SYS_32", mui_sys_env="DASH_EMU_SYS_32_MUI", config="", timeout=780, stall=300, workbench=True),
    # an Amiga like CoffinOS (docs/COFFIN_EMU_LOOP.md): 68040 with JIT, RTG in 32 bits, its own disk with MUI,
    # AmiSSL, Trasfondo, DOpus5...; every test in one boot from a copy of $DASH_EMU_DISK_COFFIN
    dict(option="emu_coffin", prefix="emucoffin", label="FS-UAE CoffinOS (68040, RTG)", rom_env="DASH_KICKSTART_32",
         sys_env=None, disk_env="DASH_EMU_DISK_COFFIN", mui_sys_env=None, config="", timeout=900, stall=120, workbench=True),
]


def emu_needs(test_file: Path) -> List[str]:
    return [l.split("# emu-needs:", 1)[1].strip()
            for l in test_file.read_text().splitlines() if l.startswith("# emu-needs:")]


def emu_args(test_file: Path) -> str:
    """'# emu-args: uno "dos tres"': what follows the program name in the Shell (dashweb D19)."""
    for l in test_file.read_text().splitlines():
        if l.startswith("# emu-args:"):
            return l.split(":", 1)[1].strip()
    return ""


def emu_files(test_file: Path) -> List[Path]:
    """'# emu-file: data/x.txt' (repeatable): that file, relative to the test, copied to DH0: (the test's PROGDIR:)
    before the boot; with '# emu-args: <DH0:x.txt', the program's input (console_read_line)"""
    return [test_file.parent / l.split(":", 1)[1].strip()
            for l in test_file.read_text().splitlines() if l.startswith("# emu-file:")]


def emu_catalogs(test_file: Path) -> List[Path]:
    """'# emu-catalog: data/x_english.ct' (dashweb D71): .ct files compiled with tools/catalogo.py into
    DH0:Catalogs/<language>/ (the test's PROGDIR:) before the boot"""
    return [test_file.parent / l.split(":", 1)[1].strip()
            for l in test_file.read_text().splitlines() if l.startswith("# emu-catalog:")]


def emu_shots(test_file: Path) -> List[tuple]:
    """'# emu-shot: SECONDS X Y RRGGBB' lines: (seconds, x, y, colour)."""
    shots = []
    for l in test_file.read_text().splitlines():
        if l.startswith("# emu-shot:"):
            seconds, x, y, rgb = l.split(":", 1)[1].split()
            shots.append((float(seconds), int(x), int(y), int(rgb, 16)))
    return shots


def png_pixel(png: Path, x: int, y: int) -> int:
    """0xRRGGBB of a pixel of a PNG made by tools/emu_run.py (8-bit RGB, filter 0 on every row)."""
    import struct
    import zlib
    data = png.read_bytes()
    width = struct.unpack(">I", data[16:20])[0]
    pos, idat = 8, b""
    while pos < len(data):
        size = struct.unpack(">I", data[pos:pos + 4])[0]
        if data[pos + 4:pos + 8] == b"IDAT":
            idat += data[pos + 8:pos + 8 + size]
        pos += 12 + size
    rows = zlib.decompress(idat)
    at = y * (1 + width * 3) + 1 + x * 3
    return (rows[at] << 16) | (rows[at + 1] << 8) | rows[at + 2]


def emu_net_port(test_file: Path) -> Optional[int]:
    """'# emu-net: PORT' (dashweb D8): the test uses the network. It runs in a boot with FS-UAE's
    bsdsocket.library (the PC's network) and, on 127.0.0.1:PORT of the PC, an echo server that
    reads one line and answers "eco: <line>" before closing."""
    for l in test_file.read_text().splitlines():
        if l.startswith("# emu-net:") or l.startswith("# emu-net-tls:") or l.startswith("# emu-http:") or \
                l.startswith("# emu-net-tls-cert:") or l.startswith("# emu-net-tls-hurry:") or \
                l.startswith("# emu-partidas:"):
            return int(l.split(":", 1)[1].split()[0])
    return None


def emu_tls_certs(test_file: Path) -> dict:
    """'# emu-net-tls-cert: PORT FILE' (tls_trust): one more TLS echo server, on PORT, with the certificate and key
    of FILE (a PEM of tests/certs, self-signed: AmiSSL cannot verify it). A test may have several."""
    out = {}
    for l in test_file.read_text().splitlines():
        if l.startswith("# emu-net-tls-cert:"):
            port, name = l.split(":", 1)[1].split()
            out[int(port)] = PROJECT_ROOT / name
    return out


def emu_hurry_ports(tests) -> set:
    """'# emu-net-tls-hurry: PORT' (dashweb D87): one more TLS echo server, on PORT (the certificate of
    '# emu-net-tls:'), that hangs up if the client's hello has not come 4 s after connecting, as some HTTPS servers
    do (nginx, 5 s)."""
    return {int(l.split(":", 1)[1].split()[0]) for t in tests for l in t.read_text().splitlines()
            if l.startswith("# emu-net-tls-hurry:")}


def emu_cert_ports(tests) -> dict:
    out = {}
    for t in tests:
        out.update(emu_tls_certs(t))
    return out


def emu_http(test_file: Path) -> bool:
    """'# emu-http: PORT' (lib/red/http.dash): the server on PORT speaks HTTP/1.1 and answers each request with
    JSON of what it got ({"method", "path", "type", "x", "auth", "body"}), Content-Length and Connection: close;
    /redir-mismo and /redir-fuera redirect to /eco on 127.0.0.1 and on localhost; /trozo-falso and /grande, answers
    that a client must not swallow (a chunk size that wraps round, 300 KB); /gzip-bomba, 600 KB in 1 KB of gzip."""
    return any(l.startswith("# emu-http:") for l in test_file.read_text().splitlines())


def emu_net_tls(test_file: Path) -> bool:
    """'# emu-net-tls: PORT' (dashweb D11): the echo server speaks TLS, with a certificate for
    127.0.0.1 and localhost signed by the test CA of tools/emu_sys_amissl.sh."""
    return any(l.startswith("# emu-net-tls:") for l in test_file.read_text().splitlines())


def emu_partidas(test_file: Path) -> bool:
    """'# emu-partidas: PORT' (lib/red/partidas.dash): the game server of ~/Projects/partidas, open to everyone, on
    PORT of the PC (TCP and UDP, all addresses: the test also looks for it by broadcast). The binary is
    $DASH_PARTIDAS, or partidas in the PATH, or ~/Projects/partidas/target/release/partidas; without it, a SKIP."""
    return any(l.startswith("# emu-partidas:") for l in test_file.read_text().splitlines())


def partidas_binary() -> Optional[str]:
    for b in (os.environ.get("DASH_PARTIDAS"), shutil.which("partidas"),
              str(Path.home() / "Projects/partidas/target/release/partidas")):
        if b and Path(b).is_file() and os.access(b, os.X_OK):
            return b
    return None


class _PartidasServer:
    """The servers of '# emu-partidas:' tests, while the emulator runs."""
    def __init__(self, ports):
        self.dir = tempfile.TemporaryDirectory(prefix="dash-partidas-")
        self.procs = []
        for port in ports:
            conf = Path(self.dir.name) / f"{port}.toml"
            conf.write_text(f'modo = "abierto"\nescucha = "0.0.0.0:{port}"\nnombre = "Pruebas de Dash"\n'
                            f'[[juego]]\nnombre = "titan-kaizark"\n')
            self.procs.append(subprocess.Popen([partidas_binary(), "servir", str(conf)],
                                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
        time.sleep(0.3)

    def close(self):
        for p in self.procs:
            p.terminate()
            try:
                p.wait(5)
            except subprocess.TimeoutExpired:
                p.kill()
        self.dir.cleanup()


def net_servers(tests) -> list:
    """The PC servers these network tests need: echo, TLS and HTTP (_EchoServer) and partidas"""
    echo = [t for t in tests if not emu_partidas(t)]
    games = sorted({emu_net_port(t) for t in tests if emu_partidas(t)})
    out = []
    if echo:
        out.append(_EchoServer(sorted({emu_net_port(t) for t in echo}), {emu_net_port(t) for t in echo if emu_net_tls(t)},
                               {emu_net_port(t) for t in echo if emu_http(t)}, emu_cert_ports(echo),
                               emu_hurry_ports(echo)))
    if games:
        try:
            out.append(_PartidasServer(games))
        except OSError:
            for server in out:
                server.close()
            raise
    return out


def _net_lock_is_ours(path) -> bool:
    """Whether a program this one comes from already holds the lock: `flock FILE python3 tests/run_tests.py ...`"""
    pid = os.getpid()
    while pid > 1:
        try:
            for fd in os.listdir(f"/proc/{pid}/fd"):
                with contextlib.suppress(OSError):
                    if os.path.samefile(f"/proc/{pid}/fd/{fd}", path):
                        return True
            pid = int(Path(f"/proc/{pid}/stat").read_text().rsplit(")", 1)[1].split()[1])
        except (OSError, ValueError):
            return False
    return False


@contextlib.contextmanager
def net_lock():
    """The turn for the ports of the network tests, which are fixed: only one run of the PC at a time has it (the lock is a
    file, the one the other sessions use too), and the others wait. tests/dashos_tests.py uses it too"""
    user = Path(f"/run/user/{os.getuid()}") if hasattr(os, "getuid") else None
    path = (user if user and user.is_dir() else Path(tempfile.gettempdir())) / "dash-emu-red.lock"
    if not fcntl or _net_lock_is_ours(path):
        yield
        return
    with open(path, "a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        yield


@contextlib.contextmanager
def net_turn(tests):
    """The servers of these network tests, while it lasts, in their turn (net_lock). Gives None, or what went wrong if
    another program keeps a port"""
    with net_lock():
        started, problem = [], None
        limit, told = time.time() + NET_WAIT, False
        while True:
            try:
                started = net_servers(tests)
                break
            except OSError as e:
                if time.time() > limit:
                    problem = f"the servers of the network tests: {e}"
                    break
                if not told:
                    print(f"  (waiting for a port another program has: {e})", flush=True)
                    told = True
            time.sleep(3)
        try:
            yield problem
        finally:
            for server in started:
                server.close()


class _EchoServer:
    """The server of '# emu-net:' tests, in a thread while the emulator runs (TLS on tls_ports)."""
    def __init__(self, ports, tls_ports=(), http_ports=(), cert_ports=None, hurry_ports=()):
        import http.server
        import json
        import socketserver
        import threading
        context = self._tls_context() if tls_ports or hurry_ports else None

        class HTTPHandler(http.server.BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def answer(self):
                n = int(self.headers.get("Content-Length") or 0)
                body = self.rfile.read(n).decode("latin-1") if n else ""
                if self.path.startswith("/flujo"):
                    # an answer read as it comes (lib/red/http.dash, http_flujo_leer): SSE events, chunked, in three
                    # pieces with pauses between them; X-Prueba: the encoding asked for
                    import time
                    self.send_response(200)
                    self.send_header("Content-Type", "text/event-stream")
                    self.send_header("Transfer-Encoding", "chunked")
                    self.send_header("X-Prueba", self.headers.get("Accept-Encoding") or "")
                    self.send_header("Connection", "close")
                    self.end_headers()
                    for piece in (b"data: uno\n\n", b"data: dos\n\ndata: tr", b"es\n\n"):
                        self.wfile.write(b"%x\r\n%s\r\n" % (len(piece), piece))
                        self.wfile.flush()
                        time.sleep(0.6)
                    self.wfile.write(b"0\r\n\r\n")
                    return
                if self.path.startswith("/lento"):
                    # a server that thinks before it answers (Ollama with a long prompt): quiet before the answer
                    # (/lento) or after its headers (/lento-flujo); the network task must not close it at its 2 s
                    # (8 s of the PC: the emulated clock goes slower, 3 s were less than 2 s there)
                    import time
                    out = b'{"ok": true}'
                    if not self.path.startswith("/lento-flujo"):
                        time.sleep(8)
                    self.send_response(200)
                    self.send_header("Content-Type", "application/json")
                    self.send_header("Transfer-Encoding", "chunked")
                    self.send_header("Connection", "close")
                    self.end_headers()
                    self.wfile.flush()
                    if self.path.startswith("/lento-flujo"):
                        time.sleep(8)
                    self.wfile.write(b"%x\r\n%s\r\n0\r\n\r\n" % (len(out), out))
                    return
                if self.path.startswith("/trozo-falso"):
                    # (lib/red/http.dash) a chunk of 7fffffff or 7ffffff0 bytes that is not there
                    self.send_response(200)
                    self.send_header("Transfer-Encoding", "chunked")
                    self.send_header("Connection", "close")
                    self.end_headers()
                    size = b"7ffffff0" if self.path.endswith("0") else b"7fffffff"
                    self.wfile.write(b"5\r\nhola \r\n" + size + b"\r\nadios")
                    return
                if self.path.startswith("/grande"):
                    # 300 KB without Content-Length, for a client with a small red_max_bytes (it hangs up half way)
                    self.send_response(200)
                    self.send_header("Connection", "close")
                    self.end_headers()
                    try:
                        for _ in range(300):
                            self.wfile.write(b"x" * 1024)
                    except OSError:
                        pass
                    self.close_connection = True
                    return
                if self.path.startswith("/gzip-bomba"):
                    # 600 KB of zeros in less than 1 KB of gzip, for a client with a small http_max_inflado
                    import gzip
                    out = gzip.compress(b"0" * 614400)
                    self.send_response(200)
                    self.send_header("Content-Encoding", "gzip")
                    self.send_header("Content-Length", str(len(out)))
                    self.send_header("Connection", "close")
                    self.end_headers()
                    self.wfile.write(out)
                    return
                if self.path.startswith("/redir-"):
                    # a redirect to this server (/redir-mismo) or to the same port by another name (/redir-fuera,
                    # localhost: another origin, where Authorization must not go)
                    host = "localhost" if self.path.startswith("/redir-fuera") else "127.0.0.1"
                    self.send_response(302)
                    self.send_header("Location", "http://%s:%d/eco" % (host, self.server.server_address[1]))
                    self.send_header("Content-Length", "0")
                    self.send_header("Connection", "close")
                    self.end_headers()
                    return
                if self.path.startswith("/error"):
                    out = b'{"error": {"message": "sin cuota"}}'
                    self.send_response(400)
                    self.send_header("Content-Type", "application/json")
                    self.send_header("Content-Length", str(len(out)))
                    self.send_header("Connection", "close")
                    self.end_headers()
                    self.wfile.write(out)
                    return
                out = json.dumps({"method": self.command, "path": self.path,
                                  "type": self.headers.get("Content-Type") or "",
                                  "x": self.headers.get("X-Prueba") or "",
                                  "auth": self.headers.get("Authorization") or "", "body": body}).encode()
                self.send_response(200)
                self.send_header("Content-Type", "application/json; charset=utf-8")
                self.send_header("Content-Length", str(len(out)))
                self.send_header("Connection", "close")
                self.end_headers()
                self.wfile.write(out)

            do_GET = do_POST = do_PUT = do_DELETE = answer

            def log_message(self, *args):
                pass

        class Handler(socketserver.StreamRequestHandler):
            def handle(self):
                line = self.rfile.readline()
                self.wfile.write(b"eco: " + line)
                if line.startswith(b"adios") and hasattr(self.connection, "unwrap"):
                    # (TLS that says it closes, close_notify; without this, the connection is just cut)
                    self.connection.settimeout(10)
                    try:
                        self.connection.unwrap()
                    except OSError:
                        pass

        class TLSServer(socketserver.ThreadingTCPServer):
            context = None
            hurry = None

            def get_request(self):
                sock, addr = super().get_request()
                if self.hurry:   # (emu-net-tls-hurry: without the hello in time, it hangs up)
                    import select
                    if not select.select([sock], [], [], self.hurry)[0]:
                        sock.close()
                        raise OSError("no hello in time")
                return (self.context or context).wrap_socket(sock, server_side=True), addr

            def handle_error(self, request, client_address):
                pass   # a client that refuses the certificate (a test of that) is not an error here

        socketserver.ThreadingTCPServer.allow_reuse_address = True
        self.servers = [(TLSServer if port in tls_ports else socketserver.ThreadingTCPServer)(
                            ("127.0.0.1", port), HTTPHandler if port in http_ports else Handler)
                        for port in ports if port not in (cert_ports or {}) and port not in hurry_ports]
        import ssl
        for port, pem in (cert_ports or {}).items():   # '# emu-net-tls-cert:' servers, each with its certificate
            server = TLSServer(("127.0.0.1", port), Handler)
            server.context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            server.context.load_cert_chain(pem)
            self.servers.append(server)
        for port in hurry_ports:
            server = TLSServer(("127.0.0.1", port), Handler)
            server.hurry = 4
            self.servers.append(server)
        for server in self.servers:
            threading.Thread(target=server.serve_forever, daemon=True).start()

    @staticmethod
    def _tls_context():
        """A certificate for 127.0.0.1/localhost signed by an intermediate CA of the test CA, as real servers have
        (Dash remembers the intermediate CAs it verified), made each run (openssl on the PC). The server sends
        both."""
        import ssl
        import subprocess
        ca = Path(os.path.expanduser("~/.cache/dash-amissl/testca"))
        tmp = Path(tempfile.mkdtemp(prefix="dash_tls_"))
        subprocess.run(["openssl", "req", "-newkey", "rsa:2048", "-nodes", "-subj", "/CN=Dash pruebas intermedia",
                        "-keyout", tmp / "int.key", "-out", tmp / "int.csr"], check=True, capture_output=True)
        (tmp / "int.cnf").write_text("basicConstraints=critical,CA:TRUE\nkeyUsage=critical,keyCertSign,cRLSign\n")
        subprocess.run(["openssl", "x509", "-req", "-in", tmp / "int.csr", "-CA", ca / "ca.pem", "-CAkey",
                        ca / "ca.key", "-CAcreateserial", "-CAserial", tmp / "ca.srl", "-days", "2",
                        "-extfile", tmp / "int.cnf", "-out", tmp / "int.pem"], check=True, capture_output=True)
        subprocess.run(["openssl", "req", "-newkey", "rsa:2048", "-nodes", "-subj", "/CN=localhost",
                        "-keyout", tmp / "srv.key", "-out", tmp / "srv.csr"], check=True, capture_output=True)
        (tmp / "ext.cnf").write_text("subjectAltName=DNS:localhost,IP:127.0.0.1\n")
        subprocess.run(["openssl", "x509", "-req", "-in", tmp / "srv.csr", "-CA", tmp / "int.pem", "-CAkey",
                        tmp / "int.key", "-CAcreateserial", "-CAserial", tmp / "int.srl", "-days", "2",
                        "-extfile", tmp / "ext.cnf", "-out", tmp / "srv.pem"], check=True, capture_output=True)
        (tmp / "cadena.pem").write_text((tmp / "srv.pem").read_text() + (tmp / "int.pem").read_text())
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(tmp / "cadena.pem", tmp / "srv.key")
        return context

    def close(self):
        for server in self.servers:
            server.shutdown()
            server.server_close()


def emu_needs_met(test_file: Path, system: Optional[str], prefix: str = "emu") -> bool:
    """'# emu-needs: x.library': run only if the Workbench files have it (they are not
    in the Kickstart ROM): Libs/x.library (or MUI/Libs), Devs/x.device, or Classes/... for a class, gadget or image."""
    needs = emu_needs(test_file)

    def found(name):
        if name == "AGA":                   # (the chipset, not a file: run_emu_tests gives them their boot)
            return True
        if not system:
            return False
        if name.endswith(".library"):
            return any((Path(system) / d / name).exists() for d in ("Libs", "MUI/Libs", "AmiSSL/Libs"))
        if name.endswith(".device"):
            return (Path(system) / "Devs" / name).exists()
        if name.startswith("Keymaps/"):     # a keymap (only the CoffinOS disk has them: "Keymaps/e")
            return (Path(system) / "Devs" / name).exists()
        if name.startswith("C/"):           # a command ("C/Mount": the handler tests)
            return (Path(system) / name).exists()
        return any(p.name.lower() == name.lower() for p in (Path(system) / "Classes").rglob("*"))

    missing = [n for n in needs if not found(n)]
    if missing:
        print(f"  {prefix}/{test_file.stem}: SKIP (needs {', '.join(missing)} in the Workbench files)")
    return not missing


def run_emu_tests(tests: List[Path], compiled: set, machine: dict = EMU_MACHINES[0],
                  memcheck: bool = False) -> List[TestResult]:
    """Run the compiled tests that declare '# expect-out:' in FS-UAE, all in one boot
    (and the MUI ones, '# emu-needs: muimaster.library', in a second boot with MUI installed)."""
    prefix = machine["prefix"]
    rom = os.environ.get(machine["rom_env"]) if machine["rom_env"] else None
    if machine["rom_env"] and not rom:
        return [TestResult(name=prefix, passed=False, transpile_ok=True, compile_ok=True,
                           error_message=f"--{machine['option'].replace('_', '-')} needs ${machine['rom_env']}")]
    runnable = [t for t in tests if t.stem in compiled and expected_output(t)]
    # "# anfitrion-only: motivo" (tests/dashos_tests.py): solo para el escritorio, no para el Amiga
    for t in [t for t in runnable if "# anfitrion-only:" in t.read_text(encoding="utf-8", errors="replace")]:
        print(f"  {prefix}/{t.stem}: SKIP (desktop only: # anfitrion-only)")
    runnable = [t for t in runnable if "# anfitrion-only:" not in t.read_text(encoding="utf-8", errors="replace")]
    if machine.get("disk_env"):
        return run_disk_tests(runnable, machine, rom, memcheck)
    if memcheck:
        for t in [t for t in runnable if skips_memcheck(t)]:
            print(f"  {prefix}/{t.stem}: SKIP (its output is the normal build's: # no-memcheck)")
        runnable = [t for t in runnable if not skips_memcheck(t)]
    if not machine["workbench"]:
        for t in [t for t in runnable if wants_workbench(t)]:
            print(f"  {prefix}/{t.stem}: SKIP (needs the Workbench: --emu-32)")
        runnable = [t for t in runnable if not wants_workbench(t)]
    shot_tests = [t for t in runnable if emu_shots(t)]
    rtg_tests = [t for t in runnable if wants_rtg(t)]
    runnable = [t for t in runnable if t not in rtg_tests]
    shot_tests = [t for t in shot_tests if t not in rtg_tests]
    fpu_tests = [t for t in runnable if wants_fpu(t) and t not in shot_tests]
    runnable = [t for t in runnable if t not in shot_tests and t not in fpu_tests]
    # '# emu-needs: AGA' (8 planes...): a boot of its own, where the program turns AGA on (SetChipRev) and it stays
    # on for the next ones (the emulated A1200 starts without SetPatch: graphics as on ECS); not on the A500
    aga = [t for t in runnable if "AGA" in emu_needs(t)]
    runnable = [t for t in runnable if t not in aga]
    if aga and "A500" in machine["config"]:
        for t in aga:
            print(f"  {prefix}/{t.stem}: SKIP (needs AGA)")
        aga = []
    mui = [t for t in runnable if "muimaster.library" in emu_needs(t)]
    net = [t for t in runnable if emu_net_port(t) is not None and t not in mui]
    # the DOS handlers (# emu-handler) in a boot of their own: their devices and volumes stay mounted, and the tests
    # that look at every disk (test_meter_disks) would see them
    handlers = [t for t in runnable if emu_handler(t) is not None and t not in mui and t not in net]
    results = run_emu_boot([t for t in runnable if t not in mui and t not in net and t not in handlers], machine,
                           rom, os.environ.get(machine["sys_env"]), memcheck)
    if handlers:
        results += run_emu_boot(handlers, machine, rom, os.environ.get(machine["sys_env"]), memcheck)
    if aga:
        results += run_emu_boot(aga, machine, rom, os.environ.get(machine["sys_env"]), memcheck)
    if net:
        # AmiSSL (tls_*): a system with it installed, $<sys_env>_SSL (tools/emu_sys_amissl.sh); 68020+
        ssl_tests = [t for t in net if "amisslmaster.library" in emu_needs(t)]
        plain = [t for t in net if t not in ssl_tests]
        ssl_system = os.environ.get(machine["sys_env"] + "_SSL")
        if ssl_tests and "A500" in machine["config"]:
            for t in ssl_tests:
                print(f"  {prefix}/{t.stem}: SKIP (AmiSSL needs a 68020)")
            ssl_tests = []
        elif ssl_tests and not ssl_system:
            for t in ssl_tests:
                print(f"  {prefix}/{t.stem}: SKIP (needs ${machine['sys_env']}_SSL, see tools/emu_sys_amissl.sh)")
            ssl_tests = []
        if not partidas_binary():
            for t in [t for t in plain if emu_partidas(t)]:
                print(f"  {prefix}/{t.stem}: SKIP (needs the partidas server: $DASH_PARTIDAS)")
            plain = [t for t in plain if not emu_partidas(t)]
        servers = plain + ssl_tests
        if servers:
            with net_turn(servers) as problem:
                if problem:
                    results += show([TestResult(name=f"{prefix}/{t.stem}", passed=False, transpile_ok=True,
                                                compile_ok=True, error_message=problem) for t in servers])
                    plain = ssl_tests = []
                if plain:
                    results += run_emu_boot(plain, machine, rom, os.environ.get(machine["sys_env"]), memcheck,
                                            extra_config="bsdsocket_library = 1\n")
                if ssl_tests:
                    results += run_emu_boot(ssl_tests, machine, rom, ssl_system, memcheck,
                                            extra_config="bsdsocket_library = 1\n")
    if mui and not machine["mui_sys_env"]:
        for t in mui:   # MUI 5 for AmigaOS 3 is built for the 68020
            print(f"  {prefix}/{t.stem}: SKIP (MUI needs a 68020)")
    elif mui:
        mui_system = os.environ.get(machine["mui_sys_env"])
        if not mui_system:
            for t in mui:
                print(f"  {prefix}/{t.stem}: SKIP (needs ${machine['mui_sys_env']}, see tools/emu_sys_mui.sh)")
        else:
            results += run_emu_boot(mui, machine, rom, mui_system, memcheck)
    if shot_tests and "A500" in machine["config"]:
        # on the 68000 reading the screen takes seconds (the picture changes half-way) and the boot
        # shell's console window comes in front: not a place for timed pictures
        for t in shot_tests:
            print(f"  {prefix}/{t.stem}: SKIP (screenshots are not timed on the A500)")
        shot_tests = []
    if fpu_tests:
        # '# fpu': a 68040, whose FPU leaves some instructions to 68040.library (C:SetPatch loads it,
        # tools/emu_run.py runs it on a 68040; tools/emu_sys_from_hdf.sh copies both)
        system = os.environ.get(machine["sys_env"])
        fpu_machine = dict(machine, config=machine["config"] + "cpu = 68040\nfpu = 68040\n")
        if "A500" in machine["config"]:
            for t in fpu_tests:
                print(f"  {prefix}/{t.stem}: SKIP (--fpu is 68020 code)")
            fpu_tests = []
        elif not system or not (Path(system) / "C" / "SetPatch").exists():
            for t in fpu_tests:
                print(f"  {prefix}/{t.stem}: SKIP (needs C/SetPatch and Libs/68040.library in "
                      f"${machine['sys_env']}, see tools/emu_sys_from_hdf.sh)")
            fpu_tests = []
        if fpu_tests:
            results += run_emu_boot(fpu_tests, fpu_machine, rom, system, memcheck)
    if rtg_tests:
        # '# rtg': a 68040 with FS-UAE's graphics card, the Workbench screen in 16 bits (Picasso96)
        rtg_system = os.environ.get("DASH_EMU_SYS_32_RTG")
        if machine["option"] != "emu_32":
            for t in rtg_tests:
                print(f"  {prefix}/{t.stem}: SKIP (RTG is tried on --emu-32)")
        elif not rtg_system:
            for t in rtg_tests:
                print(f"  {prefix}/{t.stem}: SKIP (needs $DASH_EMU_SYS_32_RTG, see dashweb's tools/emu_sys_rtg.sh)")
        else:
            rtg_machine = dict(machine, config=machine["config"] + "cpu = 68040\nfpu = 68040\njit_compiler = 1\n"
                               "uae_cpu_speed = max\nzorro_iii_memory = 131072\ngraphics_card = uaegfx\n")
            results += run_emu_boot(rtg_tests, rtg_machine, rom, rtg_system, memcheck)
    for t in shot_tests:   # each in its own boot: the screenshots are timed from the boot
        system = os.environ.get(machine["mui_sys_env"] if "muimaster.library" in emu_needs(t) else machine["sys_env"])
        results += run_emu_boot([t], machine, rom, system, memcheck, shots=emu_shots(t))
    return results


# Tests that do not fit the CoffinOS machine: they expect the plain systems of the other machines
COFFIN_SKIP = {
    **{t: "the system is in Spanish; it expects English" for t in
       ("test_catalog", "test_catalog_fresh", "test_clock", "test_locale_numeros")},
    "test_cpu_shared": "Trasfondo already owns the dash.cpu semaphore",
    "test_rexx_port": "Trasfondo's bar already has the TRASFONDO port",
    **{t: "Trasfondo's window manager places and sizes the windows" for t in ("test_wm", "test_window_box_pending")},
    "test_string_memory": "the resident programs use memory meanwhile",
    **{t: "the default screen is RTG, not AGA" for t in
       ("test_copper", "test_bobs", "test_blend", "test_gfx_pen_cache", "test_gfx_pens_draw", "test_image",
        "test_image_rgb", "test_load_colors", "test_sprite_load", "test_sprite_rgb8", "test_screen_mode",
        "test_mui_canvas_update")},
    **{t: "its clicks are placed for the 640-pixel screens of the other machines" for t in
       ("test_gt_events", "test_gt_more", "test_gt_paste", "test_ra_menus", "test_ra_more", "test_dialogs",
        "test_dialogs_asl", "test_reaction_paste", "test_mui_paste", "test_mui_context_menu",
        "test_mui_canvas_qualifiers")},
    **{t: "MUI 3.8, not MUI 5" for t in ("test_mui_open", "test_mui_fullscreen")},
    **{t: "Poseidon is installed" for t in ("test_usb_hid", "test_mouse_curve")},
    "test_sysinfo": "a 68040, not a 68020",
    **{t: "minigl.library is there for the gl_* tests when $DASH_EMU_MINIGL is set" for t in
       ("test_gl_sin", "test_gl_sin_directo")},
    "test_task": "with the JIT the task ends before the main loop turns twice",
    "test_meter_disks": "its bsdsocket.library counts as a running network stack",
    **{t: "its Workbench keeps the backdrop window when it leaves backdrop mode; the test does not find it again"
       for t in ("test_desktop_canvas_modes", "test_desktop_canvas_modes_rtg")},
    "test_desktop_canvas_otro": "Trasfondo's canvas goes to the test's backdrop window too",
    "test_desktop_canvas_rtg": "after the other canvas tests of the boot its last update repaints more than it "
                               "expects (alone it passes)",
}


def minigl_library() -> Optional[Path]:
    """$DASH_EMU_MINIGL: a minigl.library for the tests of gl_* (MiniGL Classic, over the Wazp3D of the CoffinOS
    disk), if it is there"""
    f = os.environ.get("DASH_EMU_MINIGL")
    return Path(f) if f and Path(f).is_file() else None


def run_disk_tests(runnable: List[Path], machine: dict, rom: Optional[str], memcheck: bool) -> List[TestResult]:
    """A machine with a whole system on its disk (--emu-coffin): MUI, AmiSSL, the Workbench, a 68040 and a
    graphics card are all there, so every test runs in one boot (with the servers of the network tests)."""
    prefix = machine["prefix"]
    disk = os.environ.get(machine["disk_env"])
    if not disk or not Path(disk).is_file():
        return [TestResult(name=prefix, passed=False, transpile_ok=True, compile_ok=True,
                           error_message=f"--{machine['option'].replace('_', '-')} needs ${machine['disk_env']}")]
    if memcheck:
        for t in [t for t in runnable if skips_memcheck(t)]:
            print(f"  {prefix}/{t.stem}: SKIP (its output is the normal build's: # no-memcheck)")
        runnable = [t for t in runnable if not skips_memcheck(t)]
    for t in [t for t in runnable if emu_shots(t)]:
        print(f"  {prefix}/{t.stem}: SKIP (its pixels are those of the other machines' screens)")
    runnable = [t for t in runnable if not emu_shots(t)]
    def unfit(t):
        return COFFIN_SKIP.get(t.stem)
    for t in [t for t in runnable if unfit(t)]:
        print(f"  {prefix}/{t.stem}: SKIP ({unfit(t)})")
    runnable = [t for t in runnable if not unfit(t)]
    # MiniGL is not on the disk: $DASH_EMU_MINIGL, a minigl.library (29+), goes to LIBS: of the copy (run_emu_boot)
    if not minigl_library():
        for t in [t for t in runnable if "minigl.library" in emu_needs(t)]:
            print(f"  {prefix}/{t.stem}: SKIP (needs $DASH_EMU_MINIGL, a minigl.library 29 or newer)")
        runnable = [t for t in runnable if "minigl.library" not in emu_needs(t)]
    sys.path.insert(0, str(PROJECT_ROOT / "tools"))
    from emu_run import COFFIN_CONFIG
    machine = dict(machine, config=COFFIN_CONFIG)
    if not partidas_binary():
        for t in [t for t in runnable if emu_partidas(t)]:
            print(f"  {prefix}/{t.stem}: SKIP (needs the partidas server: $DASH_PARTIDAS)")
        runnable = [t for t in runnable if not emu_partidas(t)]
    net = [t for t in runnable if emu_net_port(t) is not None]
    if not net:
        return run_emu_boot(runnable, machine, rom, None, memcheck, disk=disk)
    results = []
    with net_turn(net) as problem:
        if problem:
            results = show([TestResult(name=f"{prefix}/{t.stem}", passed=False, transpile_ok=True, compile_ok=True,
                                       error_message=problem) for t in net])
            runnable = [t for t in runnable if t not in net]
        return results + run_emu_boot(runnable, machine, rom, None, memcheck, disk=disk)


def show(results: List[TestResult]) -> List[TestResult]:
    """Print these results of the emulator as soon as they are known: a run cut short keeps them"""
    for r in results:
        print(f"  {r.name}: {'OK' if r.passed else 'FAIL  ' + (r.error_message or '')[:200]}", flush=True)
    return results


def run_emu_boot(tests: List[Path], machine: dict, rom: Optional[str], system: Optional[str],
                 memcheck: bool, extra_config: str = "", shots: List[tuple] = (), disk: str = None,
                 stall: float = None) -> List[TestResult]:
    """Run these tests in one boot of the machine with these Workbench files (shots: emu_shots of
    the only test, checked after it). One that takes more than stall seconds (default: the machine's) or is
    still running when the boot's time is up goes again, the first of another boot; if it does not end there either, it
    counts as hung, and the machine boots again with the ones after it, so that it does not leave them without their turn."""
    sys.path.insert(0, str(PROJECT_ROOT / "tools"))
    from emu_run import run_programs
    prefix = machine["prefix"]
    selected = [(t, expected_output(t)) for t in tests if disk or emu_needs_met(t, system, prefix)]
    if not selected:
        return []
    start_time = time.time()
    shot_dir = PROJECT_ROOT / "build" / "shots"
    shot_files = [shot_dir / f"{prefix}_{selected[0][0].stem}_{i}.png" for i in range(len(shots))]
    if shots:
        shot_dir.mkdir(parents=True, exist_ok=True)
        for f in shot_files:
            f.unlink(missing_ok=True)
    def catalogs(hd, batch):
        sys.path.insert(0, str(PROJECT_ROOT / "tools"))
        from catalogo import build_catalog
        import shutil
        for t, _ in batch:
            if emu_handler(t) is not None:   # its handler, as DH0:h_<test>
                shutil.copy(PROJECT_ROOT / "bin" / f"h_{t.stem}", Path(hd) / f"h_{t.stem}")
            for f in emu_files(t):
                shutil.copy(f, Path(hd) / f.name)
            for ct in emu_catalogs(t):
                name, language, data = build_catalog(ct.read_text(encoding="utf-8"))
                out = Path(hd) / "Catalogs" / language / name
                out.parent.mkdir(parents=True, exist_ok=True)
                out.write_bytes(data)
        if disk and minigl_library() and any("minigl.library" in emu_needs(t) for t, _ in batch):
            (Path(hd) / "Libs").mkdir(exist_ok=True)   # (emu_run: DASHRUN:Libs goes to LIBS:)
            import shutil
            shutil.copy(minigl_library(), Path(hd) / "Libs" / "minigl.library")
    if not disk and any(emu_hardfile(t) for t, _ in selected):
        extra_config += hardfile_config()
    if stall is None:   # ($DASH_EMU_STALL: another one, to try it)
        stall = float(os.environ.get("DASH_EMU_STALL") or machine.get("stall", 0))
    runs, todo = [], selected
    while todo:
        try:
            batch = run_programs([PROJECT_ROOT / "bin" / f"test_{t.stem}" for t, _ in todo],
                                 args=[emu_args(t) for t, _ in todo],
                                 timeout=machine["timeout"] * max(1, len(todo) / 250), kickstart=rom,
                                 extra_config=machine["config"] + extra_config,
                                 system=system, workbench=machine["workbench"],
                                 screenshot=[(s[0], f) for s, f in zip(shots, shot_files)] or None,
                                 on_disk=lambda hd, todo=todo: catalogs(hd, todo), disk=disk, stall=stall)
        except RuntimeError as e:
            return show([TestResult(name=prefix, passed=False, transpile_ok=True, compile_ok=True,
                                    error_message=str(e))])
        hung = next((i for i, r in enumerate(batch) if r.timed_out), None)
        # (the first one never started: the machine did not boot, and would not boot the next time either)
        if hung is None or hung == 0 and batch[0].output is None:
            runs += batch
            break
        name, after = f"{prefix}/{todo[hung][0].stem}", len(todo) - hung - 1
        if hung:   # others ran before it: maybe the time of the boot was up, on a busy PC
            print(f"  {name} did not end: booting again with it first, and the {after} after it", file=sys.stderr)
            runs += batch[:hung]
            todo = todo[hung:]
            continue
        print(f"  {name} hung: booting again with the {after} after it", file=sys.stderr)
        runs += batch[:1]
        todo = todo[1:]
    duration = (time.time() - start_time) / len(selected)
    results = []
    for (test_file, wanted), run in zip(selected, runs):
        got = [l.rstrip() for l in (run.output or "").splitlines()]
        # places in the output (--memcheck errors say file:line) relative to the repository, however it was run
        got = [l.replace(str(PROJECT_ROOT.resolve()) + "/", "") for l in got]
        mc_error = None
        if memcheck and not wants_memcheck(test_file):
            uses_memory = "#define _DASH_MEMORY_RUNTIME" in (PROJECT_ROOT / "build" / f"{test_file.stem}.c").read_text()
            mc_error = (check_memcheck(got, expected_rc(test_file) != 0) if uses_memory and not run.timed_out
                        else None)
            got = [l for l in got if not l.startswith("memcheck:")]
        for prefix_ignored in ignored_output(test_file):
            got = [l for l in got if not l.startswith(prefix_ignored)]
        if run.timed_out:
            error = "timeout (program did not end)"
        elif run.rc != expected_rc(test_file):
            error = f"return code {run.rc}"
        elif got != wanted:
            diff = next((i for i, (a, b) in enumerate(zip(got, wanted)) if a != b), min(len(got), len(wanted)))
            error = (f"output line {diff + 1}: got {got[diff] if diff < len(got) else '<end>'!r}, "
                     f"expected {wanted[diff] if diff < len(wanted) else '<end>'!r}")
        else:
            error = mc_error
        for (seconds, x, y, rgb), f in zip(shots, shot_files):
            if error:
                break
            if not f.exists():
                error = f"no screenshot at {seconds} s"
            elif png_pixel(f, x, y) != rgb:
                error = f"screenshot at {seconds} s: pixel {x},{y} is {png_pixel(f, x, y):06x}, expected {rgb:06x}"
        results.append(TestResult(name=f"{prefix}/{test_file.stem}", passed=error is None,
                                  transpile_ok=True, compile_ok=True,
                                  error_message=error, duration=duration))
    return show(results)


def print_results(results: List[TestResult]):
    """Print test results summary."""
    passed = sum(1 for r in results if r.passed)
    failed = len(results) - passed
    skipped = sum(1 for r in results if r.compile_skipped)

    print("\n" + "=" * 60)
    print("TEST RESULTS")
    print("=" * 60)

    # Show failed tests first
    for r in results:
        if not r.passed:
            print(f"  FAIL: {r.name}")
            if r.error_message:
                # Truncate long error messages
                msg = r.error_message[:100] + "..." if len(r.error_message) > 100 else r.error_message
                print(f"        {msg}")

    # Show passed tests
    for r in results:
        if r.passed:
            tag = "PASS (transpile only)" if r.compile_skipped else "PASS"
            print(f"  {tag}: {r.name} ({r.duration:.2f}s)")

    print("-" * 60)
    print(f"Total: {len(results)} | Passed: {passed} | Failed: {failed}")

    if failed == 0:
        print("\n✓ All tests passed!")
    else:
        print(f"\n✗ {failed} test(s) failed")

    if skipped:
        print(f"\n! GCC not found: {skipped} test(s) only transpiled, C not compiled")

    return failed == 0


def main():
    parser = argparse.ArgumentParser(description="Dash Language Test Runner")
    parser.add_argument("pattern", nargs="?", help="Test name pattern to filter")
    parser.add_argument("-v", "--verbose", action="store_true", help="Verbose output")
    parser.add_argument("--emu", action="store_true",
                        help="Also run tests with '# expect-out:' lines in FS-UAE")
    parser.add_argument("--emu-a500", action="store_true",
                        help="Also run them on an emulated A500 (68000; needs $DASH_KICKSTART_A500)")
    parser.add_argument("--emu-32", action="store_true",
                        help="Also run them on an A1200 with AmigaOS 3.2 (needs $DASH_KICKSTART_32 "
                             "and $DASH_EMU_SYS_32)")
    parser.add_argument("--emu-coffin", action="store_true",
                        help="Also run them on an Amiga like CoffinOS: 68040, RTG, its own system disk (needs "
                             "$DASH_KICKSTART_32 and $DASH_EMU_DISK_COFFIN, see tools/coffin/README.md)")
    parser.add_argument("--memcheck", action="store_true",
                        help="Build every test as ./dash --memcheck; with --emu, a test also fails on a memory "
                             "warning or on objects/strings alive at exit that did not escape")
    parser.add_argument("--parte", metavar="I/N", default="1/1",
                        help="Only part I of N (1/4, 2/4...), to share a long run out. Each part in a worktree of its own: "
                             "they all write to bin/ and build/. Part 1 also has what is not a .dash test")
    args = parser.parse_args()
    m = re.fullmatch(r"(\d+)/(\d+)", args.parte)
    if not m or not 1 <= int(m.group(1)) <= int(m.group(2)):
        parser.error("--parte I/N, with I from 1 to N")
    part, parts = int(m.group(1)), int(m.group(2))

    test_dir = PROJECT_ROOT / "tests"

    if not test_dir.exists():
        print(f"Error: Test directory not found: {test_dir}")
        sys.exit(1)

    tests = find_tests(test_dir, args.pattern)[part - 1::parts]

    if not tests and not list((test_dir / "errors").glob("*.dash")):
        print("No tests found")
        sys.exit(1)

    print(f"Running {len(tests)} test(s)...")
    print("-" * 60)

    results = []
    for test_file in tests:
        print(f"Testing: {test_file.stem}...", end=" ", flush=True)
        result = run_test(test_file, verbose=args.verbose, memcheck=args.memcheck)
        results.append(result)

        if result.passed and result.compile_skipped:
            print("OK (transpile only)")
        elif result.passed:
            print("OK")
        else:
            print("FAIL")

    error_dir = test_dir / "errors"
    for test_file in find_tests(error_dir, args.pattern)[part - 1::parts] if error_dir.exists() else []:
        print(f"Testing: errors/{test_file.stem}...", end=" ", flush=True)
        result = run_error_test(test_file)
        results.append(result)
        print("OK" if result.passed else "FAIL")

    # Tests that import modules are also built in --multifile mode
    for test_file in tests:
        if "import " not in test_file.read_text():
            continue
        print(f"Testing: multifile/{test_file.stem}...", end=" ", flush=True)
        result = run_multifile_test(test_file)
        results.append(result)
        print("OK" if result.passed else "FAIL")

    first = part == 1
    if first and (args.pattern is None or args.pattern in "docs/builtins"):
        print("Testing: docs/builtins...", end=" ", flush=True)
        start_time = time.time()
        check = subprocess.run([sys.executable, str(PROJECT_ROOT / "tools" / "gen_builtins_doc.py"), "--check"],
                               capture_output=True, text=True)
        results.append(TestResult(name="docs/builtins", passed=check.returncode == 0,
                                  transpile_ok=True, compile_ok=True,
                                  error_message=check.stdout.strip() or None,
                                  duration=time.time() - start_time))
        print("OK" if check.returncode == 0 else "FAIL")

    # the index and the links back to it in docs/*.md (tools/doc_indices.py)
    if first and (args.pattern is None or args.pattern in "docs/indices"):
        print("Testing: docs/indices...", end=" ", flush=True)
        start_time = time.time()
        check = subprocess.run([sys.executable, str(PROJECT_ROOT / "tools" / "doc_indices.py"), "--check"],
                               capture_output=True, text=True)
        results.append(TestResult(name="docs/indices", passed=check.returncode == 0,
                                  transpile_ok=True, compile_ok=True,
                                  error_message=check.stdout.strip() or None,
                                  duration=time.time() - start_time))
        print("OK" if check.returncode == 0 else "FAIL")

    # Python tests: the language server (tests/lsp) and parts of the compiler and tools (tests/unit),
    # tests/<dir>/test_*.py, one result per test
    py_tests = sorted((PROJECT_ROOT / "tests" / "lsp").glob("test_*.py")) + \
        sorted((PROJECT_ROOT / "tests" / "unit").glob("test_*.py"))
    for lsp_file in py_tests[part - 1::parts]:
        group = lsp_file.parent.name
        if args.pattern is not None and args.pattern not in f"{group}/{lsp_file.stem}" and not args.pattern.startswith(group):
            continue
        print(f"Testing: {group}/{lsp_file.stem}...", end=" ", flush=True)
        start_time = time.time()
        # (con --emu, DASH_TEST_EMU=1: los que también prueban en el emulador, como tests/unit/test_gen_ayuda.py)
        orden = [sys.executable, "-m", "unittest", "-v", str(lsp_file.relative_to(PROJECT_ROOT))]
        try:
            run = subprocess.run(orden, cwd=PROJECT_ROOT, capture_output=True, text=True, timeout=600,
                                 env=dict(os.environ, DASH_TEST_EMU="1") if args.emu else None)
        except subprocess.TimeoutExpired as e:        # (un fallo de esa prueba, no el final de la batería)
            dicho = e.stderr or b""
            dicho = dicho.decode("utf-8", "replace") if isinstance(dicho, bytes) else dicho
            run = subprocess.CompletedProcess(orden, 1, "", f"{dicho}\nno acabó en 600 segundos\n")
            results.append(TestResult(name=f"{group}/{lsp_file.stem} (tiempo)", passed=False, transpile_ok=True, compile_ok=True,
                                      error_message=run.stderr[-400:], duration=600))
        cases = re.findall(r"^(test_\w+) \(.*?\)(?:\n.*?)? ?\.\.\. (ok|FAIL|ERROR)$", run.stderr, re.M)
        for name, status in cases:
            detail = None
            if status != "ok":
                m = re.search(rf"^(?:FAIL|ERROR): {name} .*?(?=^(?:FAIL|ERROR):|^-{{50,}}\nRan )", run.stderr, re.M | re.S)
                detail = (m.group(0) if m else run.stderr)[-400:]
            results.append(TestResult(name=f"{group}/{name}", passed=status == "ok", transpile_ok=True, compile_ok=True,
                                      error_message=detail, duration=(time.time() - start_time) / max(1, len(cases))))
        if not cases:
            results.append(TestResult(name=f"{group}/{lsp_file.stem}", passed=False, transpile_ok=True, compile_ok=True,
                                      error_message=run.stderr[-400:], duration=time.time() - start_time))
        print("OK" if run.returncode == 0 and cases else "FAIL")

    if first and (args.pattern is None or args.pattern in "editor/tmgrammar"):
        # the colours of VS Code come from the compiler (tools/gen_tmgrammar.py)
        print("Testing: editor/tmgrammar...", end=" ", flush=True)
        start_time = time.time()
        check = subprocess.run([sys.executable, str(PROJECT_ROOT / "tools" / "gen_tmgrammar.py"), "--check"],
                               capture_output=True, text=True)
        results.append(TestResult(name="editor/tmgrammar", passed=check.returncode == 0,
                                  transpile_ok=True, compile_ok=True,
                                  error_message=(check.stdout + check.stderr).strip() or None,
                                  duration=time.time() - start_time))
        print("OK" if check.returncode == 0 else "FAIL")

    if first and (args.pattern is None or args.pattern in "runtime"):
        print("Testing: runtime/host...", end=" ", flush=True)
        result = run_runtime_host_test()
        if result is None:
            print("SKIP (no host gcc)")
        else:
            results.append(result)
            print("OK" if result.passed else "FAIL")

    compiled = {r.name for r in results if r.passed and r.compile_ok}
    for machine in EMU_MACHINES:
        if not getattr(args, machine["option"]):
            continue
        print(f"Testing: emu ({machine['label']})...", flush=True)
        results += run_emu_tests(tests, compiled, machine, args.memcheck)

    success = print_results(results)
    sys.exit(0 if success else 1)


if __name__ == "__main__":
    sys.path.insert(0, str(PROJECT_ROOT / "tools"))
    import temporales
    temporales.preparar()
    main()
