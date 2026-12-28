#!/usr/bin/env python3
"""runtime/amissl/dash_amissl.h: las funciones de AmiSSL que usa el runtime de Dash, para AmiSSL 5 y AmiSSL 6 a la vez.

AmiSSL 5 es OpenSSL 3 (amissl_v3xx.library) y AmiSSL 6 es OpenSSL 4 (amissl_v41x.library, sin ninguna API de la 5):
cada una tiene su tabla de funciones, con las mismas funciones en sitios distintos. Las cabeceras del SDK llaman con
el sitio fijo (inline/amissl.h: LPn(0x2250, ...)). Esta cabecera, incluida después de <proto/amissl.h>, redefine
cada función que usa el runtime para que llame al sitio de la 6 o al de la 5 según la que abrió _dash_tls_init
(_dash_tls_v4). Así un programa de Dash funciona con AmiSSL 5 sola y con AmiSSL 6 sola.

Las funciones salen del propio runtime: se preprocesan con el SDK 5 sus trozos que llaman a AmiSSL (el TLS y el de la
tarea de la red) y se miran los nombres que dejan las macros LPn en sus variables (_SSL_new_re...). Si una no está en la 6,
la herramienta falla (hay que escribir esa parte con otra que esté en las dos). Una que falte en la cabecera llama, con la 6,
a otra función: el Amiga se estrella. Lo mira tests/unit/test_amissl_doble.py, con --comprobar.

    python3 tools/amissl_doble.py            (SDK 5: DASH_AMISSL_SDK o ~/.cache/dash-amissl/x/AmiSSL/Developer;
                                              SDK 6: DASH_AMISSL6_SDK o ~/.cache/dash-amissl/x6/AmiSSL/Developer)
    python3 tools/amissl_doble.py --comprobar      no escribe: falla si la cabecera no está al día
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GCC = "/opt/amiga/bin/m68k-amigaos-gcc"
SDK5 = Path(os.environ.get("DASH_AMISSL_SDK") or os.path.expanduser("~/.cache/dash-amissl/x/AmiSSL/Developer"))
SDK6 = Path(os.environ.get("DASH_AMISSL6_SDK") or os.path.expanduser("~/.cache/dash-amissl/x6/AmiSSL/Developer"))
OUT = ROOT / "runtime" / "amissl" / "dash_amissl.h"


def fd_offsets(fd: Path) -> dict:
    """{función: su sitio (positivo)} de un fichero .fd"""
    r, off = {}, None
    for line in fd.read_text(encoding="latin-1").splitlines():
        line = line.strip()
        m = re.match(r"##bias\s+(\d+)", line)
        if m:
            off = int(m.group(1))
            continue
        if not line or line.startswith("*") or line.startswith("##"):
            continue
        m = re.match(r"(\w+)\(", line)
        if m and off is not None:
            r[m.group(1)] = off
            off += 6
    return r


def macros(inline: Path) -> dict:
    """{función: (parámetros, cuerpo)} de las #define de inline/amissl.h (el cuerpo, en una línea)"""
    text = inline.read_text(encoding="latin-1").replace("\\\n", " ")
    r = {}
    for m in re.finditer(r"^#define (\w+)\(([^)]*)\)\s+(.*)$", text, re.M):
        r[m.group(1)] = (m.group(2), re.sub(r"\s+", " ", m.group(3)).strip())
    return r


def usadas() -> list:
    """Las funciones de amissl_lib que llama el runtime (compiler/codegen.py: TLS_RUNTIME y los demás trozos que las usan)"""
    sys.path.insert(0, str(ROOT))
    from compiler import codegen
    nombres = set(fd_offsets(SDK5 / "fd" / "amissl_lib.fd")) | set(fd_offsets(SDK5 / "fd" / "amisslext_lib.fd"))
    trozos = {n: v for n, v in vars(codegen.CTemplates).items()
              if isinstance(v, str) and nombres.intersection(re.findall(r"\b(\w+)\(", v))}
    if "TLS_RUNTIME" not in trozos:
        sys.exit("no encuentro TLS_RUNTIME en compiler/codegen.py")
    # (el primero, que trae las cabeceras; y sin la nuestra: se mira lo que pide el código)
    tls = trozos.pop("TLS_RUNTIME") + "\n" + "\n".join(trozos.values())
    tls = tls.replace("#include <dash_amissl.h>", "")
    with tempfile.TemporaryDirectory() as d:
        c = Path(d) / "tls.c"
        c.write_text("#include <exec/types.h>\n#include <proto/exec.h>\n#include <proto/socket.h>\n"
                     "#include <sys/socket.h>\n#include <netinet/in.h>\n#include <string.h>\n" + tls)
        r = subprocess.run([GCC, "-E", "-noixemul", "-I" + str(SDK5 / "include"), str(c)], capture_output=True,
                           text=True)
        if r.returncode:
            sys.exit("falla el preprocesado:\n" + r.stderr[-3000:])
        vistos = set(re.findall(r"\b_(\w+?)_re\b", r.stdout)) | set(re.findall(r"\b_(\w+?)_bn\b", r.stdout))
    return sorted(n for n in vistos if n in nombres)


def main():
    for sdk in (SDK5, SDK6):
        if not (sdk / "fd" / "amissl_lib.fd").is_file():
            sys.exit(f"no está el SDK de AmiSSL en {sdk} (tools/get_amissl.sh; AMISSL_VERSION=6.1 para la 6)")
    off5 = fd_offsets(SDK5 / "fd" / "amissl_lib.fd")
    off6 = fd_offsets(SDK6 / "fd" / "amissl_lib.fd")
    mac = macros(SDK5 / "include" / "inline" / "amissl.h")
    # (las de OpenSSL 3 que AmiSSL 5 tiene en su segunda tabla, AmiSSLExtBase: los proveedores, OSSL_PARAM...;
    # AmiSSL 6 las tiene todas en la primera)
    ext5 = fd_offsets(SDK5 / "fd" / "amisslext_lib.fd")
    mac_ext = macros(SDK5 / "include" / "inline" / "amisslext.h")
    lista = usadas()
    faltan = [n for n in lista if n not in off6]
    if faltan:
        sys.exit("no están en AmiSSL 6 (escribir esa parte con otras funciones): " + ", ".join(faltan))
    lineas = ["/* runtime/amissl/dash_amissl.h: hecho por tools/amissl_doble.py, no se toca a mano. Las funciones de",
              "   AmiSSL que usa el runtime de Dash llaman al sitio de AmiSSL 6 (OpenSSL 4, amissl_v41x.library) o al de",
              "   AmiSSL 5 (OpenSSL 3) según la que abrió _dash_tls_init (_dash_tls_v4). Va después de <proto/amissl.h>. */",
              "#ifndef DASH_AMISSL_H", "#define DASH_AMISSL_H", "",
              "/* (la API de AmiSSL 6.1, la siguiente a la última del SDK 5) */",
              "#define DASH_AMISSL_V41X (AMISSL_V362 + 1)", ""]
    for n in lista:
        ext = n not in off5
        if n not in (mac_ext if ext else mac):
            sys.exit(f"{n}: sin su macro en inline/{'amisslext' if ext else 'amissl'}.h del SDK 5")
        params, cuerpo = (mac_ext if ext else mac)[n]
        h5 = "0x%x" % (ext5 if ext else off5)[n]
        if h5.lower() not in cuerpo.lower():
            sys.exit(f"{n}: su macro no lleva el sitio {h5}")
        c6 = re.sub(re.escape(h5), "0x%x" % off6[n], cuerpo, count=1, flags=re.I)
        if ext:
            if "AMISSLEXT_BASE_NAME" not in c6:
                sys.exit(f"{n}: su macro no llama a AMISSLEXT_BASE_NAME")
            c6 = c6.replace("AMISSLEXT_BASE_NAME", "AMISSL_BASE_NAME")
        lineas.append(f"#undef {n}")
        lineas.append(f"#define {n}({params}) (_dash_tls_v4 ? {c6} : {cuerpo})")
    lineas += ["", "#endif", ""]
    if "--comprobar" in sys.argv[1:]:
        if OUT.read_text() != "\n".join(lineas):
            tiene = set(re.findall(r"^#undef (\w+)", OUT.read_text(), re.M))
            sys.exit(f"{OUT.relative_to(ROOT)} no está al día: pasar python3 tools/amissl_doble.py"
                     + (f" (faltan {', '.join(n for n in lista if n not in tiene)})" if set(lista) - tiene else ""))
        return
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text("\n".join(lineas))
    print(f"{OUT.relative_to(ROOT)}: {len(lista)} funciones")


if __name__ == "__main__":
    main()
