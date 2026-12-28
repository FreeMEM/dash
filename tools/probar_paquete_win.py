#!/usr/bin/env python3
"""Prueba el paquete de Dash para Windows (tools/paquete_pc.py windows-x64) instalándolo desde cero en el Windows 11 de
QEMU (docs/DASH3_LOOP.md, "Máquinas de prueba"; tiene que estar arrancado: vm.py start): borra lo de una prueba
anterior, copia el zip, lo descomprime, ejecuta instalar.cmd y, en otra sesión (con el PATH nuevo), compila pruebas
para el Amiga y para Windows por los dos caminos, ejecuta las de Windows y trae los ejecutables del Amiga para
compararlos con los que hace el compilador de este PC (deben ser idénticos).

    python3 tools/probar_paquete_win.py build/paquete_pc/dash-3.0.0-windows-x64.zip
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
SSH = ["ssh", "-F", str(Path.home() / ".cache/dash-emu/win11/ssh_config"), "win11"]
SCP = ["scp", "-q", "-F", str(Path.home() / ".cache/dash-emu/win11/ssh_config")]

PRUEBAS = ["tests/test_list_methods.dash", "tests/dashos/test_anfitrion_ventana.dash",
           "tests/dashos/test_anfitrion_kit.dash", "paquete/pc/pruebas/tls.dash", "examples/hola.dash"]
# (lo que se ejecuta en Windows y lo que debe decir al final)
EJECUTA = {"test_list_methods": None, "tls": "conectado"}


def win(cmd, timeout=600):
    r = subprocess.run([*SSH, cmd], capture_output=True, timeout=timeout)
    return r.returncode, r.stdout.decode("utf-8", "replace") + r.stderr.decode("utf-8", "replace")


def main():
    z = Path(sys.argv[1]).resolve()
    nombre = z.stem
    bien, mal = 0, []

    def nota(ok, que, salida=""):
        nonlocal bien
        print(("ok    " if ok else "FALLO ") + que, flush=True)
        if ok:
            bien += 1
        else:
            mal.append(que)
            print(salida[-1500:])

    # (de cero: sin lo de una prueba anterior)
    win('powershell -NoProfile -Command "Remove-Item -Recurse -Force -ErrorAction SilentlyContinue '
        '$env:USERPROFILE\\r3, $env:LOCALAPPDATA\\Dash"')
    win("mkdir %USERPROFILE%\\r3\\fuentes")
    subprocess.run([*SCP, str(z), "win11:r3/"], check=True, timeout=900)
    with tempfile.TemporaryDirectory() as tmp:
        for p in PRUEBAS:
            subprocess.run(["cp", str(REPO / p), tmp], check=True)
        subprocess.run([*SCP, *[str(f) for f in Path(tmp).iterdir()], "win11:r3/fuentes/"], check=True)
    # (el tar de Windows 10 y 11; Expand-Archive tarda 15 minutos con los 10.000 ficheros)
    rc, out = win(f"cd %USERPROFILE%\\r3 && tar -xf {z.name}", timeout=1800)
    nota(rc == 0, "descomprimir", out)
    rc, out = win(f"cd %USERPROFILE%\\r3\\{nombre} && instalar.cmd", timeout=1800)
    nota(rc == 0 and "instalado" in out, "instalar.cmd", out)
    # (otra sesión de ssh: lee el PATH del usuario que dejó instalar.cmd)
    rc, out = win("dash --version")
    nota(rc == 0 and "Dash" in out, "dash --version (en el PATH)", out)
    for p in PRUEBAS:
        n = Path(p).stem
        rc, out = win(f"cd %USERPROFILE%\\r3\\fuentes && dash {n}.dash -o {n}.amiga")
        nota(rc == 0, f"Amiga {n}", out)
        for camino in ("", "--gcc"):
            rc, out = win(f"cd %USERPROFILE%\\r3\\fuentes && dash --windows {camino} {n}.dash -o {n}{camino}.exe")
            nota(rc == 0, f"Windows {camino or 'directo'} {n}", out)
            if n in EJECUTA and rc == 0:
                rc, out = win(f"cd %USERPROFILE%\\r3\\fuentes && {n}{camino}.exe", timeout=120)
                nota(rc == 0 and (EJECUTA[n] is None or EJECUTA[n] in out), f"ejecuta {n}{camino}.exe", out)
    # los del Amiga, idénticos a los del compilador de este PC
    with tempfile.TemporaryDirectory() as tmp:
        for p in PRUEBAS:
            n = Path(p).stem
            subprocess.run([*SCP, f"win11:r3/fuentes/{n}.amiga", tmp], timeout=120)
            # (desde la carpeta del fuente, como en Windows: el nombre del fichero va dentro del ejecutable)
            subprocess.run(["cp", str(REPO / p), tmp], check=True)
            subprocess.run([str(REPO / "dash"), "-q", f"{n}.dash", "-o", f"{n}.pc"], cwd=tmp, capture_output=True)
            a, b = Path(tmp, f"{n}.amiga"), Path(tmp, f"{n}.pc")
            nota(a.exists() and b.exists() and a.read_bytes() == b.read_bytes(), f"Amiga {n} idéntico al del PC")
    print(f"RESUMEN bien={bien} mal={len(mal)}")
    return 1 if mal else 0


if __name__ == "__main__":
    import temporales
    temporales.preparar()
    sys.exit(main())
