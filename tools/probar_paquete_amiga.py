#!/usr/bin/env python3
"""Prueba el paquete del Amiga (tools/paquete_amiga.py) en FS-UAE: descomprime el .lha en el PC, monta lo que sale
como Proyecto:, hace el Assign DASH: que deja el instalador y, en el Amiga emulado, compila con la orden dash del
paquete unos programas y los ejecuta. Lo compilado allí tiene que ser idéntico, byte a byte, a lo que hace ./dash en
el PC (docs/RELEASE3_LOOP.md).

    python3 tools/probar_paquete_amiga.py build/dash-3.0.0-amiga.lha [--machine a500]

El Installer (paquete/Instalar) no se ejecuta: pide clics. Usa $DASH_KICKSTART (o el de la máquina) como emu_run."""
import argparse
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
PRUEBAS = ["examples/hola.dash", "tests/test_list_methods.dash", "examples/test_struct_methods.dash"]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("lha")
    ap.add_argument("--machine", default="a1200")
    args = ap.parse_args()
    lha = Path(args.lha).resolve()
    bien = mal = 0
    with tempfile.TemporaryDirectory() as tmp:
        t = Path(tmp)
        caja = t / "proyecto"
        caja.mkdir()
        subprocess.run(["lha", "xqw=" + str(caja), str(lha)], check=True)
        if not (caja / "Dash" / "dash").exists():
            sys.exit(f"el .lha no trae Dash/dash: {sorted(p.name for p in caja.iterdir())}")
        nombres = []
        for p in PRUEBAS:
            shutil.copy(REPO / p, caja)
            nombres.append(Path(p).stem)
        # (el programa que hace en el Amiga lo de un usuario tras instalar: Assign DASH:, compilar y ejecutar)
        lineas = ["Main", '    run_command("Assign DASH: Proyecto:Dash")']
        for n in nombres:
            lineas += [f'    rc = run_command("DASH:dash {n}.dash -o {n}.amiga")',
                       f'    Print("compilar {n}: #{{rc}}")',
                       f'    rc = run_command("{n}.amiga")',
                       f'    Print("ejecutar {n}: #{{rc}}")']
        lineas.append("end")
        (caja / "prueba.dash").write_text("\n".join(lineas) + "\n")
        r = subprocess.run([sys.executable, str(REPO / "tools" / "emu_run.py"), "--machine", args.machine,
                            "--timeout", "900", "--cd", str(caja), str(caja / "prueba.dash")],
                           capture_output=True, text=True)
        print(r.stdout[-4000:], r.stderr[-2000:])
        for n in nombres:
            for paso in ("compilar", "ejecutar"):
                ok = f"{paso} {n}: 0" in r.stdout
                bien, mal = bien + ok, mal + (not ok)
                print(f"{'ok   ' if ok else 'FALLO'} {paso} {n} en el Amiga")
            # (desde la carpeta del fuente, como en el Amiga: el nombre del fichero va dentro del ejecutable)
            pc = t / "pc"
            pc.mkdir(exist_ok=True)
            shutil.copy(caja / f"{n}.dash", pc)
            subprocess.run([str(REPO / "dash"), "-q", f"{n}.dash", "-o", f"{n}.pc"], cwd=pc, capture_output=True)
            a, b = caja / f"{n}.amiga", pc / f"{n}.pc"
            ok = a.exists() and b.exists() and a.read_bytes() == b.read_bytes()
            bien, mal = bien + ok, mal + (not ok)
            print(f"{'ok   ' if ok else 'FALLO'} {n}: idéntico al del PC")
    print(f"RESUMEN bien={bien} mal={mal}")
    sys.exit(1 if mal else 0)


if __name__ == "__main__":
    main()
