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
from iconos_color import poner, situar   # noqa: E402
from paquete_aminet import leer_paquete, comprobar, readme   # noqa: E402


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

    def ico(fichero, icono, dibujo, columna, fila, ventana=None):
        """El .info, con su color (tools/iconos_color.py) y en su casilla del cajón"""
        poner(fichero, icono, raiz / f"paquete/iconos/{dibujo}.svg", columna, fila, os4, ventana)

    ver = info(documento(), WBPROJECT, herramienta="SYS:Utilities/MultiView")
    shutil.rmtree(dest, ignore_errors=True)
    caj = dest / "Dash"
    caj.mkdir(parents=True)
    # la ventana del cajón, con sitio para dos filas de iconos (cada uno en el suyo: si no, el Workbench pone
    # Forja e Inferencia uno encima de otro)
    ico(dest / "Dash.info", info(cajon(), WBDRAWER), "dash", 0, 0, ventana=(6 if os4 else 5, 2))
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
                # (ya con su color: lo pone su tools/paquete.py)
                (caj / f"{nombre}.info").write_bytes(situar((pq / f"{nombre}.info").read_bytes(),
                                                            1 if nombre == "Forja" else 2, 0, os4))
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
            ico(caj / f"{n}.info", ver, "documento", col, 0)
    (caj / "Instalar").write_bytes(guion.encode("latin-1"))
    ico(caj / "Instalar.info", info(instalador(), WBPROJECT, herramienta="Installer",
                                    tooltypes=["APPNAME=Dash", "MINUSER=AVERAGE", "DEFUSER=AVERAGE"]), "instalar", 0, 0)
    # los cajones de los ejemplos y de lib/, en la segunda fila
    ico(caj / "examples.info", info(cajon(), WBDRAWER), "examples", 0, 1)
    ico(caj / "lib.info", info(cajon(), WBDRAWER), "lib", 1, 1)
    # la ayuda (tools/gen_ayuda.py, docs/AYUDA_FORMATO.md): Dash.ayuda y Dash_en.ayuda para Forja, y los AmigaGuide
    # para MultiView, en DASH:Ayuda
    ayuda = caj / "Ayuda"
    subprocess.run([sys.executable, str(raiz / "tools/gen_ayuda.py"), "--salida", str(ayuda)], check=True,
                   stdout=subprocess.DEVNULL)
    ico(caj / "Ayuda.info", info(cajon(), WBDRAWER), "ayuda", 2, 1, ventana=(2, 1, 80, 50))
    for n, guia in enumerate(("Dash.guide", "Dash_en.guide")):
        ico(ayuda / f"{guia}.info", ver, "documento", n, 0)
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
        ico(docs / f"{nombre}.info", ver, "documento", 2 * (n % 3), n // 3)     # (nombres largos: cada dos casillas)
    ico(caj / "Docs.info", info(cajon(), WBDRAWER), "docs", 3, 1, ventana=(6, 4 if os4 else 2, 60, 30))
    # (a 80 columnas, como texto llano: en el Amiga no hay que desplazarse de lado, tools/leeme.py)
    (caj / "LEEME").write_bytes(texto80((raiz / "README.es.md").read_text()).encode("latin-1", "replace"))
    ico(caj / "LEEME.info", ver, "documento", *((4, 1) if os4 else (3, 0)))
    (caj / "README").write_bytes(texto80((raiz / "README.md").read_text()).encode("latin-1", "replace"))
    ico(caj / "README.info", ver, "documento", *((5, 1) if os4 else (4, 0)))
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
