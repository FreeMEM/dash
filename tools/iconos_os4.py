#!/usr/bin/env python3
"""Los iconos de color de AmigaOS 4: 64×64 con transparencia, y el elegido, oscuro y con halo, como los del sistema.

El .info sigue siendo el de siempre (tools/iconos_wb.py: los otros Amiga ven su dibujo de cuatro colores) y detrás
lleva un FORM ICON con dos imágenes ARGB comprimidas (zlib), que es lo que lee la icon.library de AmigaOS 4. Los
dibujos son SVG (paquete/iconos/ de cada proyecto) y los pinta rsvg-convert.

    from iconos_os4 import con_color, situar
    con_color(info(cajon(), WBDRAWER), "paquete/iconos/dash.svg")

    python3 tools/iconos_os4.py muestra.png a.svg b.svg...     una lámina, para verlos
"""

import io
import struct
import subprocess
import sys
import zlib
from pathlib import Path

LADO = 64


def _pillow():
    try:
        from PIL import Image, ImageEnhance, ImageFilter
    except ImportError:
        sys.exit("los iconos de AmigaOS 4 necesitan Pillow (python3 -m pip install pillow)")
    return Image, ImageEnhance, ImageFilter


def pinta(svg, lado=LADO):
    Image, _, _ = _pillow()
    try:
        r = subprocess.run(["rsvg-convert", "-w", str(lado), "-h", str(lado), str(svg)], capture_output=True)
    except FileNotFoundError:
        sys.exit("los iconos de AmigaOS 4 necesitan rsvg-convert (el paquete librsvg)")
    if r.returncode:
        sys.exit(f"{svg}: {r.stderr.decode(errors='replace').strip()}")
    return Image.open(io.BytesIO(r.stdout)).convert("RGBA")


def _silueta(im, color, fuerza, radio, dx=0, dy=0):
    """La forma del dibujo, desenfocada: la sombra y el halo"""
    Image, _, ImageFilter = _pillow()
    m = Image.new("L", im.size)
    m.paste(im.getchannel("A"), (dx, dy))
    m = m.filter(ImageFilter.GaussianBlur(radio)).point(lambda v: min(255, int(v * fuerza)))
    r = Image.new("RGBA", im.size, color + (0,))
    r.putalpha(m)
    return r


def normal(svg):
    d = pinta(svg)
    r = _silueta(d, (0, 0, 0), .55, 1.3, 1, 2)
    r.alpha_composite(d)
    return r


def elegido(svg):
    _, ImageEnhance, _ = _pillow()
    d = pinta(svg)
    r = _silueta(d, (255, 200, 0), 2.2, 1.7)
    o = ImageEnhance.Contrast(ImageEnhance.Brightness(d.convert("RGB")).enhance(.5)).enhance(1.25).convert("RGBA")
    o.putalpha(d.getchannel("A"))
    r.alpha_composite(o)
    return r


def _trozo(tipo, datos):
    return tipo + struct.pack(">I", len(datos)) + datos + (b"\0" if len(datos) & 1 else b"")


def _argb(im):
    Image, _, _ = _pillow()
    r, g, b, a = im.split()
    z = zlib.compress(Image.merge("RGBA", (a, r, g, b)).tobytes(), 9)
    return _trozo(b"ARGB", struct.pack(">IIH", 1, len(z) - 1, 0) + z)


def con_color(icono, svg, sitio=None):
    """El .info con sus dos imágenes de color detrás; sitio: la ventana de un cajón (x, y, ancho y alto)"""
    if sitio:
        icono = icono[:78] + struct.pack(">hhhh", *sitio) + icono[86:]      # (su NewWindow, tras el DiskObject)
    # FACE: ancho y alto menos 1, marcas, proporción y colores de la paleta (no hay)
    cara = _trozo(b"FACE", bytes([LADO - 1, LADO - 1, 2, 0, 0, 1]))
    c = b"ICON" + cara + _argb(normal(svg)) + _argb(elegido(svg))
    return icono + b"FORM" + struct.pack(">I", len(c)) + c


def situar(icono, columna, fila, ancho=100, alto=92):
    """El icono en su casilla del cajón: con 64 de lado, los de siempre (cada 80) se tapan el nombre"""
    b = bytearray(icono)
    b[58:66] = struct.pack(">ii", 14 + columna * ancho, 8 + fila * alto)
    return bytes(b)


def ventana(columnas, filas, x=60, y=40, ancho=100, alto=92):
    """La ventana de un cajón con sitio para esas casillas (con su título y sus barras)"""
    return (x, y, 56 + columnas * ancho, 62 + filas * alto)


def main():
    Image, _, _ = _pillow()
    svgs = [Path(a) for a in sys.argv[2:]]
    r = Image.new("RGBA", (len(svgs) * 76 + 12, 164), (100, 130, 145, 255))
    for n, s in enumerate(svgs):
        r.alpha_composite(normal(s), (12 + n * 76, 12))
        r.alpha_composite(elegido(s), (12 + n * 76, 88))
    r.save(sys.argv[1])


if __name__ == "__main__":
    main()
