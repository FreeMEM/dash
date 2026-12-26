#!/usr/bin/env python3
"""El paquete de Dash 2.0 para el Amiga: el compilador (la orden dash), que corre en el propio Amiga (68000, OS 2.0 o superior), con sus
runtimes, la carpeta lib/ de los import, los ejemplos que compila y el instalador.

    python3 tools/paquete_amiga.py        →  build/paquete_amiga/Dash/...  y  build/dash-<versión>-amiga.lha (.readme)
                                             y  build/dash-<versión>-amiga.tar (para el botón de actualizar de Forja)

El .readme (el de Aminet) sale de paquete/paquete.txt.

Con --aos4, el de AmigaOS 4 (PowerPC): build/dash-<versión>-os4.lha y .tar, con la orden dash, Forja, Inferencia y
dashgit compilados con ./dash --aos4, paquete/paquete_os4.txt y paquete/LEEME_OS4.txt (y README_OS4.txt).

Construye dashc para el Amiga (make -C dashc amiga, con el gcc de bebbo) y prueba qué ejemplos compila dashc (los
que llevan C no van). Necesita el lha de 68k (/opt/amiga/bin/lha) para que el archivo guarde bien los atributos.
"""

import gzip
import io
import os
import re
import shutil
import subprocess
import sys
import tarfile
from pathlib import Path

raiz = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(raiz / "tools"))
from iconos_wb import cajon, documento, instalador, info, WBDRAWER, WBPROJECT   # noqa: E402
from leeme import texto80   # noqa: E402
import iconos_os4   # noqa: E402
from paquete_aminet import leer_paquete, comprobar, readme   # noqa: E402


def situar(icono, x, y):
    """El icono en (x, y) de su cajón (do_CurrentX/Y; sin esto, el Workbench lo coloca donde quiere)."""
    b = bytearray(icono)
    b[58:62] = x.to_bytes(4, "big")
    b[62:66] = y.to_bytes(4, "big")
    return bytes(b)


def poner(fichero, icono, x, y, dibujo, columna, fila, os4):
    """El icono en su sitio: (x, y), o en AmigaOS 4 el de color, más grande, en su casilla"""
    if os4:
        icono = iconos_os4.situar(iconos_os4.con_color(icono, raiz / f"paquete/iconos/{dibujo}.svg"), columna, fila)
    else:
        icono = situar(icono, x, y)
    fichero.write_bytes(icono)


def programas_os4(caj):
    """La orden dash de AmigaOS 4 con sus runtimes"""
    import ppc_kit
    ok, msg = ppc_kit.dash_nativo("aos4", caj / "dash")
    if not ok:
        sys.exit(msg)
    lib, msg = ppc_kit.runtime("aos4", True)
    if not lib:
        sys.exit(msg)
    shutil.copy(lib.parent / "rt_mc.o", caj / "dash_mc.drt")


def ejemplos_os4():
    """Los ejemplos que no compilan para AmigaOS 4 (llevan C o ensamblador del 68000)"""
    import ppc_kit
    with __import__("tempfile").TemporaryDirectory() as tmp:
        fs = sorted((raiz / "examples").glob("*.dash"))
        return {Path(f).name for f in ppc_kit.build_many([(f, Path(tmp) / f.stem) for f in fs], "aos4")}


def main():
    os4 = "--aos4" in sys.argv
    compila = [str(raiz / "dash"), *(["--aos4"] if os4 else [])]
    if not os4:
        subprocess.run(["make", "-C", str(raiz / "dashc"), "amiga"], check=True, stdout=subprocess.DEVNULL)
    version = re.search(r"Dash (\S+)", subprocess.run([str(raiz / "dash"), "--version"], capture_output=True,
                                                      text=True).stdout).group(1)
    dest = raiz / ("build/paquete_os4" if os4 else "build/paquete_amiga")
    shutil.rmtree(dest, ignore_errors=True)
    caj = dest / "Dash"
    caj.mkdir(parents=True)
    # la ventana del cajón, con sitio para dos filas de iconos (cada uno en el suyo: si no, el Workbench pone
    # Forja e Inferencia uno encima de otro)
    poner(dest / "Dash.info", info(cajon(), WBDRAWER, ventana=iconos_os4.ventana(6, 2) if os4 else (60, 40, 440, 190)),
          10, 6, "dash", 0, 0, os4)
    b = raiz / "dashc/build"
    # (en el Amiga la orden se llama dash, como en el PC; sus runtimes, dash_*.drt)
    if os4:
        programas_os4(caj)
    else:
        shutil.copy(b / "dashc.amiga", caj / "dash")
        for drt in ("mc", "fpu", "fpu_mc"):
            shutil.copy(b / f"dashc_{drt}.drt", caj / f"dash_{drt}.drt")
    (caj / "dash").chmod(0o755)
    shutil.copytree(raiz / "lib", caj / "lib", ignore=shutil.ignore_patterns("__pycache__"))
    # los ejemplos que compila dashc (en el PC, con el mismo dashc)
    (caj / "examples").mkdir()
    fuera = []
    malos = ejemplos_os4() if os4 else set()
    with __import__("tempfile").TemporaryDirectory() as tmp:
        for f in sorted((raiz / "examples").iterdir()):
            if f.suffix == ".dashui":            # no se compila: lo importa su .dash (mui_navegador_editor)
                shutil.copy(f, caj / "examples" / f.name)
                continue
            if f.suffix != ".dash":
                continue
            if f.name not in malos and (os4 or subprocess.run([str(raiz / "dashc/dashc"), str(f), "-o", os.path.join(tmp, "x")],
                                                              cwd=raiz, capture_output=True).returncode == 0):
                shutil.copy(f, caj / "examples" / f.name)
            else:
                fuera.append(f.name)
    # Forja (el IDE de Dash) e Inferencia (la IA que programa en el Amiga por ARexx con Forja), empaquetadas aquí
    # mismo por su tools/paquete.py (con este Dash y la versión de su @version) en build/paquete/ de su proyecto (FORJA
    # e INFERENCIA, o ~/Projects/forja e inferencia): así van al día (un build/paquete viejo metía una Inferencia sin
    # ENCARGO, y el copiloto de Forja no iba; lo vio el vídeo de Forja). Sus cajones van dentro del de Dash, y el
    # instalador los copia con él. Si falta alguna, el paquete sale sin ella.
    for nombre, var in (("Forja", "FORJA"), ("Inferencia", "INFERENCIA")):
        proy = Path(os.environ.get(var) or Path.home() / "Projects" / nombre.lower())
        pq = proy / ("build/paquete-os4" if os4 else "build/paquete")
        if (proy / "tools/paquete.py").exists() and (proy / "src/main.dash").exists():
            v = re.search(r'^@version "\S+ (\S+)"', (proy / "src/main.dash").read_text(), re.M)
            r = subprocess.run([sys.executable, str(proy / "tools/paquete.py"), v.group(1) if v else "0.0", str(raiz), *compila[1:]],
                               cwd=proy, capture_output=True, text=True)
            if r.returncode:
                sys.exit(f"{nombre} no se empaqueta:\n{r.stdout}{r.stderr}")
        if (pq / nombre).is_dir():
            shutil.copytree(pq / nombre, caj / nombre)
            if (pq / f"{nombre}.info").exists():
                ico = (pq / f"{nombre}.info").read_bytes()         # (en AmigaOS 4, ya con su color)
                n = ("Forja", "Inferencia").index(nombre)
                (caj / f"{nombre}.info").write_bytes(iconos_os4.situar(ico, 1 + n, 0) if os4 else situar(ico, 250 + 80 * n, 6))
        else:
            print(f"sin {nombre}: falta {pq / nombre} (python3 tools/paquete.py en su proyecto)")
    # dashgit (un git escrito en Dash, GPLv2 como git: DASHGIT o ~/Projects/dashgit), compilado con este Dash: la
    # orden DASH:dashgit y su licencia al lado; sus fuentes, en su repositorio (lo dice el LEEME)
    dg = Path(os.environ.get("DASHGIT") or Path.home() / "Projects/dashgit")
    if (dg / "src/main.dash").exists():
        r = subprocess.run([*compila, "src/main.dash", "-o", str(caj / "dashgit")], cwd=dg,
                           capture_output=True, text=True)
        if r.returncode:
            sys.exit(f"dashgit no compila:\n{r.stdout}{r.stderr}")
        (caj / "dashgit").chmod(0o755)
        shutil.copy(dg / "LICENSE", caj / "dashgit.LICENSE")
    else:
        print(f"sin dashgit: falta {dg / 'src/main.dash'}")
    # el Amiga lee ISO-8859-1: el script (con el número de la versión) y los textos, de UTF-8 a Latin-1
    guion = (raiz / "paquete/Instalar").read_text().replace("@VERSION@", version)
    if os4:                                  # (sin --fpu ni --stack, que son del 68000; el LEEME, el suyo)
        # (la frase del final, en los ocho idiomas)
        guion, n = re.subn(r"--fpu \(68020 \S+ FPU\), --memcheck (\S+) --stack\.(.*?) DASH:(LEEME|README)\.",
                           r"--memcheck \1 --debug.\2 DASH:\3_OS4.", guion)
        if n != 8 or "--fpu" in guion or "--stack" in guion:
            sys.exit(f"paquete/Instalar ha cambiado: {n} frases de --fpu, no 8 (tools/paquete_amiga.py)")
        for n, col in (("LEEME_OS4", 3), ("README_OS4", 4)):
            (caj / n).write_bytes((raiz / f"paquete/{n}.txt").read_text().replace("@VERSION@", version).encode("latin-1"))
            poner(caj / f"{n}.info", info(documento(), WBPROJECT, herramienta="SYS:Utilities/MultiView"),
                  0, 0, "documento", col, 0, os4)
    (caj / "Instalar").write_bytes(guion.encode("latin-1"))
    poner(caj / "Instalar.info", info(instalador(), WBPROJECT, herramienta="Installer",
                                      tooltypes=["APPNAME=Dash", "MINUSER=AVERAGE", "DEFUSER=AVERAGE"]),
          10, 6, "instalar", 0, 0, os4)
    # los cajones de los ejemplos y de lib/, en la segunda fila
    poner(caj / "examples.info", info(cajon(), WBDRAWER), 10, 80, "examples", 0, 1, os4)
    poner(caj / "lib.info", info(cajon(), WBDRAWER), 90, 80, "lib", 1, 1, os4)
    # la ayuda (tools/gen_ayuda.py, docs/AYUDA_FORMATO.md): Dash.ayuda y Dash_en.ayuda para Forja, y los AmigaGuide
    # para MultiView, en DASH:Ayuda
    ayuda = caj / "Ayuda"
    subprocess.run([sys.executable, str(raiz / "tools/gen_ayuda.py"), "--salida", str(ayuda)], check=True,
                   stdout=subprocess.DEVNULL)
    poner(caj / "Ayuda.info", info(cajon(), WBDRAWER, ventana=iconos_os4.ventana(2, 1, 80, 50) if os4 else (80, 50, 240, 90)),
          170, 80, "ayuda", 2, 1, os4)
    for n, guia in enumerate(("Dash.guide", "Dash_en.guide")):
        poner(ayuda / f"{guia}.info", info(documento(), WBPROJECT, herramienta="SYS:Utilities/MultiView"),
              10 + 90 * n, 6, "documento", n, 0, os4)
    # los documentos de docs/ en DASH:Docs, en Markdown tal cual (con su índice y sus enlaces de vuelta,
    # tools/doc_indices.py): el datatype de Markdown del Amiga los lee (lo pidió Ferrán García). Sin las bitácoras de
    # las sesiones largas (*_LOOP.md), que son del desarrollo. Los nombres, en ASCII (DISEÑO: DISENO): el Amiga
    # los lee en Latin-1. Cada uno con su icono para MultiView, en tres columnas.
    docs = caj / "Docs"
    docs.mkdir()
    mds = [f for f in sorted((raiz / "docs").glob("*.md")) if not f.stem.endswith("_LOOP")]
    for n, f in enumerate(mds):
        nombre = f.name.replace("Ñ", "N")
        shutil.copy(f, docs / nombre)
        poner(docs / f"{nombre}.info", info(documento(), WBPROJECT, herramienta="SYS:Utilities/MultiView"),
              10 + 200 * (n % 3), 6 + 40 * (n // 3), "documento", 2 * (n % 3), n // 3, os4)   # (nombres largos: cada dos)
    poner(caj / "Docs.info", info(cajon(), WBDRAWER, ventana=iconos_os4.ventana(6, 4, 60, 30) if os4 else (60, 30, 620, 200)),
          250, 80, "docs", 3, 1, os4)
    # (a 80 columnas, como texto llano: en el Amiga no hay que desplazarse de lado, tools/leeme.py)
    (caj / "LEEME").write_bytes(texto80((raiz / "README.es.md").read_text()).encode("latin-1", "replace"))
    poner(caj / "LEEME.info", info(documento(), WBPROJECT, herramienta="SYS:Utilities/MultiView"), 90, 6, "documento", 4, 1, os4)
    (caj / "README").write_bytes(texto80((raiz / "README.md").read_text()).encode("latin-1", "replace"))
    poner(caj / "README.info", info(documento(), WBPROJECT, herramienta="SYS:Utilities/MultiView"), 170, 6, "documento", 5, 1, os4)
    shutil.copy(raiz / "LICENSE", caj / "LICENSE")
    # el .readme de Aminet en la raíz del .lha y al lado (tools/paquete_aminet.py)
    campos, desc = leer_paquete((raiz / ("paquete/paquete_os4.txt" if os4 else "paquete/paquete.txt")).read_text().replace("@VERSION@", version))
    faltas = comprobar(campos)
    if faltas:
        sys.exit("el .readme: " + "; ".join(faltas))
    leeme = readme(campos, desc).encode("latin-1")
    (dest / "Dash.readme").write_bytes(leeme)
    lha = raiz / f"build/dash-{version}-{'os4' if os4 else 'amiga'}.lha"
    lha.unlink(missing_ok=True)
    lha.with_suffix(".readme").write_bytes(leeme)
    ficheros = sorted(os.path.relpath(os.path.join(d, f), dest) for d, _, fs in os.walk(caj) for f in fs)
    subprocess.run(["/opt/amiga/bin/lha", "ao5q", str(lha), "Dash", "Dash.info", "Dash.readme"] + ficheros, cwd=dest,
                   check=True)
    print(lha)
    print(tar_actualizar(caj, lha.with_suffix(".tar")))
    if fuera:
        print("ejemplos fuera (llevan C):", " ".join(fuera))


def tar_actualizar(caj, tar):
    """Lo que baja Forja para poner Dash al día sin lha (que no todos los Amiga tienen): un tar ustar con cada fichero
    del cajón comprimido aparte con gzip, "Dash/<ruta>.gz". Así se descomprime de uno en uno, con poca memoria, con
    inflate_auto, y su CRC lo comprueba. Sin el instalador: el cajón ya está en su sitio. En el PC, tar x y gunzip -r."""
    tar.unlink(missing_ok=True)
    with tarfile.open(tar, "w", format=tarfile.USTAR_FORMAT) as t:
        for d, _, fs in sorted(os.walk(caj)):
            for f in sorted(fs):
                ruta = Path(d) / f
                rel = ruta.relative_to(caj).as_posix()
                if rel in ("Instalar", "Instalar.info"):
                    continue
                datos = gzip.compress(ruta.read_bytes(), compresslevel=9, mtime=0)
                info_t = tarfile.TarInfo("Dash/" + rel + ".gz")
                info_t.size = len(datos)
                info_t.mode = 0o644
                t.addfile(info_t, io.BytesIO(datos))
    return tar


if __name__ == "__main__":
    main()
