"""./dash --gcc --fpu: the check of the FPU at the start is Dash's (runtime/fpu/fpucheck.s), not libnix's, which does not take a
68040 without its 68040.library (AFF_FPU40 alone): the program ended with code 20 and wrote nothing."""
import os
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GCC = "/opt/amiga/bin/m68k-amigaos-gcc"

LOOKS_AT_FPU40 = bytes.fromhex("08000006")     # btst #6,d0


@unittest.skipUnless(os.path.exists(GCC), "no m68k-amigaos-gcc")
class TestDashFpuCheck(unittest.TestCase):
    def test_takes_a_68040(self):
        with tempfile.TemporaryDirectory() as tmp:
            src, out = os.path.join(tmp, "fpu_check_prog.dash"), os.path.join(tmp, "prog")
            with open(src, "w") as f:
                f.write("Main\n    x = 1.5\n    Print Int(x * 2.0)\nend\n")
            r = subprocess.run([sys.executable, os.path.join(ROOT, "dash"), "--gcc", "--fpu", src, "-o", out],
                               capture_output=True, text=True, cwd=ROOT)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            with open(out, "rb") as f:
                code = f.read()
            self.assertEqual(code.count(LOOKS_AT_FPU40), 1)
            self.assertEqual(code.count(bytes.fromhex("223c00068881")), 1)     # move.l #$68881,d1: only one check


if __name__ == "__main__":
    unittest.main()
