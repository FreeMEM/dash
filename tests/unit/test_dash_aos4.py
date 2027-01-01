"""./dash --aos4: the whole runtime compiles for AmigaOS 4 (it is not run: there is no emulator of it here). Its headers are
not those of 3.x (there Text() gives nothing back), and a runtime that only the 68000 has compiled can break every program
there, even a Print."""
import importlib.util
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DASH = os.path.join(ROOT, "dash")

# (with C of its own the linker of gcc drops what nobody uses, and nobody names the mark)
WITH_C = "@link \"n.c\"\n@extern(\"n\") func n_of(n: Int) -> Int\n\nMain\n    Print n_of(2)\nend\n"
PROGRAM = "Main\n    var d: {String: Int} = {\"a\": 1}\n    Print \"hola #{d[\"a\"]}\"\nend\n"


def why_not():
    """What is missing to compile for AmigaOS 4 ("" if nothing): the direct compiler of PowerPC, and its gcc or its container"""
    if not os.path.exists(os.path.join(ROOT, "dashc", "dashc-ppc")):
        return "dashc-ppc not built (make -C dashc)"
    spec = importlib.util.spec_from_file_location("ppc_kit", os.path.join(ROOT, "tools", "ppc_kit.py"))
    kit = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(kit)
    s = kit.SISTEMAS["aos4"]
    if os.environ.get(s["env"] + "_GCC") or shutil.which(s["gcc"]):
        return ""
    engine = shutil.which("podman") or shutil.which("docker")
    image = os.environ.get(s["env"] + "_IMAGEN") or s["imagen"]
    if engine and subprocess.run([engine, "image", "inspect", image], capture_output=True).returncode == 0:
        return ""
    return f"no {s['gcc']} nor its container"


class TestDashAos4(unittest.TestCase):
    def test_compiles(self):
        why = why_not()
        if why:
            self.skipTest(why)
        with tempfile.TemporaryDirectory() as tmp:
            src, out = os.path.join(tmp, "prog.dash"), os.path.join(tmp, "prog")
            with open(src, "w") as f:
                f.write(PROGRAM)
            r = subprocess.run([sys.executable, DASH, "--aos4", src, "-o", out], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            with open(out, "rb") as f:
                head = f.read(20)
            self.assertEqual((head[:4], head[4], head[5], head[18:20]), (b"\x7fELF", 1, 2, b"\x00\x14"))   # 32-bit PowerPC

    def test_stack_mark(self):
        """The mark with the stack a program asks for is in it, with and without C of its own: without the mark, AmigaOS 4
        gives it the one of its icon, and Tachyon crashed when opened from the Workbench"""
        why = why_not()
        if why:
            self.skipTest(why)
        with tempfile.TemporaryDirectory() as tmp:
            with open(os.path.join(tmp, "n.c"), "w") as f:
                f.write("long n_of(long n) { return n; }\n")
            for name, text in (("plain", PROGRAM), ("with_c", WITH_C)):
                src, out = os.path.join(tmp, name + ".dash"), os.path.join(tmp, name)
                with open(src, "w") as f:
                    f.write(text)
                r = subprocess.run([sys.executable, DASH, "--aos4", src, "--stack", "300000", "-o", out], capture_output=True, text=True)
                self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
                with open(out, "rb") as f:
                    self.assertIn(b"$STACK:262144\0", f.read(), name)


if __name__ == "__main__":
    unittest.main()
