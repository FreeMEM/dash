#!/usr/bin/env python3
"""Genera runtime/tlsec/tlsec_gen.h (python3 tools/gen_tlsec.py): la reducción rápida (Solinas) de P-256 y P-384 en palabras de 32 bits, y las tablas de
múltiplos impares del generador de cada curva (afines, para la suma mixta)."""
import sys
from pathlib import Path

CURVES = {
    "p256": dict(
        p=2**256 - 2**224 + 2**192 + 2**96 - 1,
        n=0xffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551,
        gx=0x6b17d1f2e12c4247f8bce6e563a440f277037d812deb33a0f4a13945d898c296,
        gy=0x4fe342e2fe1a7f9b8ee7eb4a7c0f9e162bce33576b315ececbb6406837bf51f5,
        b=0x5ac635d8aa3a93e7b3ebbd55769886bc651d06b0cc53b0f63bce3c3e27d2604b,
        N=8),
    "p384": dict(
        p=2**384 - 2**128 - 2**96 + 2**32 - 1,
        n=0xffffffffffffffffffffffffffffffffffffffffffffffffc7634d81f4372ddf581a0db248b0a77aecec196accc52973,
        gx=0xaa87ca22be8b05378eb1c71ef320ad746e1d3b628ba79b9859f741e082542a385502f25dbf55296c3a545e3872760ab7,
        gy=0x3617de4a96262c6f5d9e98bf9292dc29f8f41dbd289a147ce9da3113b5f0b8c00a60b1ce1d7e819d7a431d7c90ea0e5f,
        b=0xb3312fa7e23ee7e4988e056be3f82d19181d9c6efe8141120314088f5013875ac656398d8a2ed19d2a85c8edd3ec2aef,
        N=12),
}
W = 6   # ventana del generador: 2^(W-2) múltiplos impares


def words(x, n):
    return [(x >> (32 * i)) & 0xffffffff for i in range(n)]


def fold_vec(p, N):
    """2^(32N) mod p como combinación de palabras con coeficientes pequeños (con signo)."""
    r = (2 ** (32 * N)) % p
    # p = 2^(32N) - r, con r de pocas palabras ±1 en estas curvas
    if N == 8:
        f = {7: 1, 6: -1, 3: -1, 0: 1}
    else:
        f = {4: 1, 3: 1, 1: -1, 0: 1}
    assert sum(c * 2 ** (32 * k) for k, c in f.items()) % p == r
    return f


def coeffs(p, N):
    f = fold_vec(p, N)
    v = []
    for i in range(2 * N):
        if i < N:
            v.append({i: 1})
        else:
            acc = {}
            for k, c in f.items():
                for j, d in v[i - N + k].items():
                    acc[j] = acc.get(j, 0) + c * d
            v.append({j: c for j, c in acc.items() if c})
        assert sum(c * 2 ** (32 * j) for j, c in v[i].items()) % p == 2 ** (32 * i) % p
        assert all(j < N for j in v[i])
    return f, v


def gen_red(name, p, N):
    f, v = coeffs(p, N)
    M = 2 ** 32 - 1
    out = [f"static void {name}_red(u32 *r, const u32 *c) {{",
           "    u32 lo, hi;", "    s32 carry = 0;"]
    cmin = cmax = 0
    for j in range(N):
        plus, minus = [], []
        for i in range(2 * N):
            k = v[i].get(j, 0)
            for _ in range(abs(k)):
                (plus if k > 0 else minus).append(i)
        out.append("    lo = (u32)carry; hi = (u32)(carry >> 31);")
        out += [f"    ACC_ADD(c[{i}]);" for i in plus] + [f"    ACC_SUB(c[{i}]);" for i in minus]
        out.append(f"    r[{j}] = lo; carry = (s32)hi;")
        cmin, cmax = (cmin - len(minus) * M) >> 32, (cmax + len(plus) * M) >> 32
    out.append(f"    ec_tail(r, carry, {name}_p, {name}_cf, {N});")
    out.append("}")
    F = 2 ** (32 * N) % p
    cf = []
    for k in range(1, max(cmax, -cmin) + 1):
        assert k * F < 2 ** (32 * N) and k * F < p
        cf += words(k * F, N)
    return arr(f"{name}_cf", cf) + "\n".join(out) + "\n"


def arr(name, ws):
    return f"static const u32 {name}[{len(ws)}] = {{" + ", ".join(f"0x{w:08x}" for w in ws) + "};\n"


def ec_add(P, Q, p):
    if P is None:
        return Q
    if Q is None:
        return P
    (x1, y1), (x2, y2) = P, Q
    if x1 == x2 and (y1 + y2) % p == 0:
        return None
    if P == Q:
        l = (3 * x1 * x1 - 3) * pow(2 * y1, -1, p) % p
    else:
        l = (y2 - y1) * pow(x2 - x1, -1, p) % p
    x3 = (l * l - x1 - x2) % p
    return (x3, (l * (x1 - x3) - y1) % p)


def main():
    o = ["/* Generado por tools/gen_tlsec.py: no editar a mano. */\n"]
    for name, c in CURVES.items():
        p, N = c["p"], c["N"]
        o.append(arr(f"{name}_p", words(p, N)))
        o.append(arr(f"{name}_n", words(c["n"], N)))
        o.append(arr(f"{name}_b", words(c["b"], N)))
        G = (c["gx"], c["gy"])
        G2 = ec_add(G, G, p)
        pts, P = [], G
        for k in range(2 ** (W - 2)):
            pts += words(P[0], N) + words(P[1], N)
            P = ec_add(P, G2, p)
        o.append(arr(f"{name}_gtab", pts))
        o.append(gen_red(name, p, N))
    (Path(__file__).resolve().parent.parent / "runtime" / "tlsec" / "tlsec_gen.h").write_text("\n".join(o))


main()
