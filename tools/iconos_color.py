#!/usr/bin/env python3
"""Los iconos de color, para AmigaOS 4 y para AmigaOS 3.5 a 3.2. Cada uno, con su dibujo y el elegido: oscuro y con halo.

El .info sigue siendo el de siempre (tools/iconos_wb.py: con AmigaOS 3.1 se ve su dibujo de cuatro colores) y detrás
lleva un FORM ICON:
  - AmigaOS 4 (os4=True): 64×64 con transparencia, dos imágenes ARGB comprimidas con zlib;
  - AmigaOS 3.5 a 3.2 y la icon.library de PeterK (CoffinOS): 48×48, dos imágenes IMAG de hasta 64 colores, con su
    paleta y sin medias transparencias. En un Workbench de cuatro colores, el sistema las rebaja a esos cuatro.
Los dibujos son SVG (paquete/iconos/ de cada proyecto) y los pinta rsvg-convert.

    from iconos_color import poner
    poner("Dash.info", info(cajon(), WBDRAWER), "paquete/iconos/dash.svg", 0, 0, os4, ventana=(6, 2))

    python3 tools/iconos_color.py muestra.png a.svg b.svg...     una lámina, para verlos
"""

import io
import struct
import subprocess
import sys
import zlib
from pathlib import Path

LADO = 64                   # AmigaOS 4
LADO3 = 48                  # AmigaOS 3
CASILLA = {True: (100, 92), False: (84, 72)}        # lo que ocupa cada icono con su nombre: os4, y AmigaOS 3
GRIS = (149, 149, 149)      # el fondo del Workbench 3.x: con él se mezclan los bordes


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


def _tapa(im):
    """Lo opaco del dibujo, sin medias transparencias"""
    return im.getchannel("A").point(lambda v: 255 if v >= 110 else 0)


def _dos_opacas(svg):
    """El dibujo y el elegido de AmigaOS 3: cada uno, sus colores y qué puntos tapa"""
    Image, ImageEnhance, ImageFilter = _pillow()
    d = Image.new("RGBA", (LADO3, LADO3), (0, 0, 0, 0))
    d.paste(pinta(svg, LADO3 - 4), (2, 2))              # (con sitio para el halo)
    fondo = Image.new("RGBA", d.size, GRIS + (255,))
    fondo.alpha_composite(d)
    dentro = _tapa(d).filter(ImageFilter.MaxFilter(3))
    halo = Image.new("RGB", d.size, (255, 170, 0))
    halo.paste((255, 238, 120), (0, 0), dentro)
    halo = halo.convert("RGBA")
    oscuro = ImageEnhance.Contrast(ImageEnhance.Brightness(d.convert("RGB")).enhance(.62)).enhance(1.2).convert("RGBA")
    oscuro.putalpha(d.getchannel("A"))
    halo.alpha_composite(oscuro)
    return (fondo.convert("RGB"), _tapa(d)), (halo.convert("RGB"), dentro.filter(ImageFilter.MaxFilter(3)))


def _imag(im, tapa, colores=63):
    """El trozo IMAG de una imagen (sin comprimir: el .lha ya lo hace) y sus colores; el 0 es el transparente"""
    Image, _, _ = _pillow()
    tapa = tapa.tobytes()
    crudo = im.tobytes()
    vistos = b"".join(crudo[3 * i:3 * i + 3] for i, t in enumerate(tapa) if t)      # (la paleta, solo con lo que se ve)
    base = Image.frombytes("RGB", (len(vistos) // 3, 1), vistos).quantize(colores, method=Image.Quantize.MEDIANCUT,
                                                                          dither=Image.Dither.NONE)
    paleta = base.getpalette()[:3 * colores]
    n = len(paleta) // 3
    puntos = im.quantize(palette=base, dither=Image.Dither.NONE).tobytes()
    datos = bytes(p + 1 if t else 0 for p, t in zip(puntos, tapa))
    tabla = bytes(GRIS) + bytes(paleta)
    # transparente, colores menos 1, marcas (hay transparente y paleta), imagen y paleta sin comprimir, planos
    return _trozo(b"IMAG", struct.pack(">BBBBBBHH", 0, n, 3, 0, 0, 8, len(datos) - 1, len(tabla) - 1) + datos + tabla), n + 1


def con_color(icono, svg, os4, ventana=None):
    """El .info con sus dos imágenes de color detrás. ventana: la de un cajón, para esas columnas y filas de iconos
    (y, si se quiere, su x y su y)"""
    if ventana:
        ancho, alto = CASILLA[os4]
        columnas, filas, *sitio = ventana
        x, y = sitio or (60, 40)
        # (su NewWindow, tras el DiskObject; con sitio para el título y las barras)
        icono = icono[:78] + struct.pack(">hhhh", x, y, 56 + columnas * ancho, (62 if os4 else 46) + filas * alto) + icono[86:]
    # FACE: ancho y alto menos 1, marcas, proporción y bytes de la paleta más larga menos 1
    if os4:
        c = _trozo(b"FACE", bytes([LADO - 1, LADO - 1, 2, 0, 0, 1])) + _argb(normal(svg)) + _argb(elegido(svg))
    else:
        (a, na), (b, nb) = (_imag(*x) for x in _dos_opacas(svg))
        c = _trozo(b"FACE", struct.pack(">BBBBH", LADO3 - 1, LADO3 - 1, 0, 0x11, 3 * max(na, nb) - 1)) + a + b
    c = b"ICON" + c
    return icono + b"FORM" + struct.pack(">I", len(c)) + c


def situar(icono, columna, fila, os4):
    """El icono en su casilla del cajón: son más grandes que los de cuatro colores y se tapaban los nombres"""
    ancho, alto = CASILLA[os4]
    b = bytearray(icono)
    b[58:66] = struct.pack(">ii", 14 + columna * ancho, 8 + fila * alto)
    return bytes(b)


def poner(fichero, icono, svg, columna, fila, os4, ventana=None):
    """Escribe el .info: con su color y en su casilla"""
    Path(fichero).write_bytes(situar(con_color(icono, svg, os4, ventana), columna, fila, os4))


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
