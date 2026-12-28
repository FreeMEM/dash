#!/usr/bin/env python3
"""Prueba runtime/tlsec contra la biblioteca cryptography de Python: productos y cuadrados de 8 y 12 palabras, las
reducciones de P-256 y P-384, inversos, el campo de 25519, X25519 (RFC 7748 y claves al azar) y firmas ECDSA buenas
y malas de P-256 y P-384 con SHA-256 y SHA-384.

    python3 tools/prueba_tlsec.py            (en el PC: el C de dash_tlsec.c sin ensamblador)
    python3 tools/prueba_tlsec.py --amiga    (en FS-UAE, el de 68020; menos pruebas: allí cada firma tarda segundos)
"""
import random, subprocess, sys, hashlib, tempfile, os
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "runtime" / "tlsec"
from cryptography.hazmat.primitives.asymmetric import ec, x25519
from cryptography.hazmat.primitives.asymmetric.utils import decode_dss_signature, encode_dss_signature
from cryptography.hazmat.primitives import hashes, serialization
sys.path.insert(0, '.')
P256 = 2**256 - 2**224 + 2**192 + 2**96 - 1
P384 = 2**384 - 2**128 - 2**96 + 2**32 - 1
N256 = 0xffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551
N384 = 0xffffffffffffffffffffffffffffffffffffffffffffffffc7634d81f4372ddf581a0db248b0a77aecec196accc52973
AMIGA = "--amiga" in sys.argv
import temporales
temporales.preparar()
tmp = Path(tempfile.mkdtemp())
if AMIGA:
    subprocess.run(["/opt/amiga/bin/m68k-amigaos-gcc", "-O2", "-m68020", "-noixemul", f"-I{SRC}", "-o", str(tmp / "prueba68k"),
                    str(SRC / "prueba_tlsec.c")], check=True)
else:
    subprocess.run(["gcc", "-O2", f"-I{SRC}", "-o", str(tmp / "prueba"), str(SRC / "prueba_tlsec.c")], check=True)
prog = [str(tmp / "prueba")]
lines, expect = [], []
R = random.Random(1)
def hx(x, n): return format(x, '0%dx' % (2 * n))
for _ in range(60 if AMIGA else 300):
    for n in (8, 12):
        a = R.choice([R.getrandbits(32*n), 2**(32*n)-1, R.getrandbits(32)])
        b = R.choice([R.getrandbits(32*n), 2**(32*n)-1])
        lines.append(f"mul {n} {hx(a,4*n)} {hx(b,4*n)}"); expect.append(hx(a*b, 8*n))
        lines.append(f"sqr {n} {hx(a,4*n)} {hx(a,4*n)}"); expect.append(hx(a*a, 8*n))
    for bits, p in ((256, P256), (384, P384)):
        nb = bits // 8
        x = R.choice([R.getrandbits(2*bits), (p-1)**2, R.getrandbits(bits), 2**(2*bits)-1, p * R.getrandbits(bits)])
        lines.append(f"red {bits} {hx(x, 2*nb)}"); expect.append(hx(x % p, nb))
    for bits, nn in ((256, N256), (384, N384)):
        x = R.randrange(1, nn)
        lines.append(f"inv {bits} {hx(x, bits//8)}"); expect.append(hx(pow(x, -1, nn), bits//8))
# campo de 25519
P25 = 2**255 - 19
for _ in range(60 if AMIGA else 400):
    a = R.choice([R.getrandbits(256), 2**256 - 1, 2**256 - 1 - R.getrandbits(8), R.getrandbits(8), P25, P25 + 1, 0])
    b = R.choice([R.getrandbits(256), 2**256 - 1, 2**256 - 1 - R.getrandbits(8), R.getrandbits(8), P25, 0])
    for f, v in (("add", a + b), ("sub", a - b), ("mul", a * b), ("sqr", a * a), ("small", a * 121665)):
        lines.append(f"fe {f} {hx(a, 32)} {hx(b, 32)}"); expect.append(hx(v % P25, 32))
# X25519
vec = [("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4", "e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c", "c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552"),
       ("4b66e9d4d1b4673c5ad22691957d6af5c11b6421e0ea01d42ca4169e7918ba0d", "e5210f12786811d3f4b7959d0538ae2c31dbe7106fc03c3efc4cd549c715a493", "95cbde9476e8907d7aade45cb4b873f88b595a68799fa152e6f8f7647aac7957")]
for k, u, r in vec:
    lines.append(f"x25519 {k} {u}"); expect.append(r + " 1")
for _ in range(30 if AMIGA else 40):
    a = x25519.X25519PrivateKey.generate(); b = x25519.X25519PrivateKey.generate()
    kb = a.private_bytes(serialization.Encoding.Raw, serialization.PrivateFormat.Raw, serialization.NoEncryption())
    ub = b.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)
    lines.append(f"x25519 {kb.hex()} {ub.hex()}"); expect.append(a.exchange(b.public_key()).hex() + " 1")
# u sin reducir (mayor que p) y con el bit alto puesto: se toma módulo p y sin ese bit (RFC 7748)
for u in (bytes([0xff] * 32), bytes([0xee] + [0xff] * 30 + [0x7f]), bytes([0xf0] + [0xff] * 31)):
    k = bytes(range(32))
    try:
        ref = x25519.X25519PrivateKey.from_private_bytes(k).exchange(x25519.X25519PublicKey.from_public_bytes(u))
    except ValueError:
        continue
    lines.append(f"x25519 {k.hex()} {u.hex()}"); expect.append(ref.hex() + " 1")
# ECDSA
for _ in range(1 if AMIGA else 60):
    for curve, bits in ((ec.SECP256R1(), 256), (ec.SECP384R1(), 384)):
        key = ec.generate_private_key(curve)
        pub = key.public_key().public_bytes(serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint)
        for hname, h in (("sha256", hashes.SHA256()), ("sha384", hashes.SHA384())):
            msg = R.getrandbits(256).to_bytes(32, 'big')
            dig = hashlib.new(hname, msg).digest()
            from cryptography.hazmat.primitives.asymmetric.utils import Prehashed
            sig = key.sign(dig, ec.ECDSA(Prehashed(h)))
            lines.append(f"ecdsa {bits} {pub.hex()} {dig.hex()} {sig.hex()}"); expect.append("1")
            bad = bytearray(dig); bad[3] ^= 1
            lines.append(f"ecdsa {bits} {pub.hex()} {bytes(bad).hex()} {sig.hex()}"); expect.append("0")
            r, s = decode_dss_signature(sig)
            nn = N256 if bits == 256 else N384
            sig2 = encode_dss_signature(r, nn - s)   # (s y n-s valen las dos en ECDSA)
            lines.append(f"ecdsa {bits} {pub.hex()} {dig.hex()} {sig2.hex()}"); expect.append("1")
            sig3 = encode_dss_signature(r, (s + 1) % nn)
            lines.append(f"ecdsa {bits} {pub.hex()} {dig.hex()} {sig3.hex()}"); expect.append("0")
if AMIGA:
    (tmp / "vectors.txt").write_text("\n".join(lines) + "\n")
    o = subprocess.run([sys.executable, str(ROOT / "tools" / "emu_run.py"), "--follow", "--timeout", "900",
                        "--file", str(tmp / "vectors.txt"), str(tmp / "prueba68k")], capture_output=True, text=True).stdout
    out = o.split("== inicio\n", 1)[1].split("\n") if "== inicio" in o else [o[-2000:]]
else:
    out = subprocess.run(prog, input="\n".join(lines) + "\n", capture_output=True, text=True).stdout.split("\n")
bad = 0
for l, e, o in zip(lines, expect, out):
    if e != o:
        bad += 1
        if bad < 25: print("MAL", l[:60], "\n  esperado", e, "\n  sale    ", o)
print(len(lines), "pruebas,", bad, "mal")
sys.exit(1 if bad or len(out) < len(lines) else 0)
