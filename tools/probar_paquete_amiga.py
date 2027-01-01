#!/usr/bin/env python3
"""Prueba el paquete del Amiga (tools/paquete_amiga.py) en FS-UAE: descomprime el .lha en el PC, monta lo que sale
como Proyecto:, lo instala y, en el Amiga emulado, compila con la orden dash instalada unos programas y los ejecuta.
Lo compilado allí tiene que ser idéntico, byte a byte, a lo que hace ./dash en el PC (docs/RELEASE3_LOOP.md).

    python3 tools/probar_paquete_amiga.py build/dash-3.0.0-amiga.lha [--machine a1200]

Por omisión, en el Amiga de CoffinOS (--machine coffin: 68040 con JIT; $DASH_EMU_DISK_COFFIN y $DASH_KICKSTART_32), y
con su Installer: quita el DASH: que ya tenga, ejecuta paquete/Instalar como usuario nuevo y pulsa sus botones con el
ratón (input_click), como una persona; luego mira el Assign y S:User-Startup. Con otra máquina (A1200, A500, que no
traen Installer), solo el Assign DASH: que hace el instalador."""
import argparse
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
# (Installer como un usuario: cada 3 s, en su ventana, un clic en "Seguir": el de la izquierda de la fila de arriba
# en las de dos filas, y el del centro abajo en la última, que solo tiene ese)
INSTALADOR = """Main
    r = run_start("Execute Proyecto:instalar.script", 0)
    vueltas = 0
    clics = 0
    while not run_ready(r) and vueltas < 60
        Wait 3
        vueltas = vueltas + 1
        n = wm_read()
        for i in (0..n - 1)
            if "Instalar" in wm_title(i)
                if wm_activate(wm_id(i))
                    Wait 1
                    w = wm_box(i, 2)
                    h = wm_box(i, 3)
                    clics = clics + 1
                    if clics % 2 == 1
                        input_click(w / 4, h - 29, 0)
                    else
                        input_click(w / 2, h - 12, 0)
                    end
                end
                break
            end
        end
    end
    Print("instalador acabado: #{run_ready(r)}, #{clics} clics")
    Print(run_capture("Assign DASH: EXISTS", 5000))
    Print(run_capture("Search S:User-Startup DASH NONUM", 5000))"""
PRUEBAS = ["examples/hola.dash", "tests/test_list_methods.dash", "examples/test_struct_methods.dash"]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("lha")
    ap.add_argument("--machine", default="coffin")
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
        # (el programa que hace en el Amiga lo de un usuario: instalar, compilar y ejecutar)
        if args.machine == "coffin":
            (caja / "instalar.script").write_text(
                "Assign DASH: REMOVE\nCD Proyecto:Dash\n"
                "Installer Instalar APPNAME Dash MINUSER NOVICE DEFUSER NOVICE LOGFILE RAM:instalar.log\n")
            lineas = INSTALADOR.splitlines()
        else:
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
        if args.machine == "coffin":
            for que, ok in (("el Installer acaba", "instalador acabado: true" in r.stdout),
                            ("Assign DASH: al cajón instalado", "DASH:sys:dash" in r.stdout.replace(" ", "").lower()
                             or "dashsystem:dash" in r.stdout.replace(" ", "").lower()),
                            ("S:User-Startup con el Assign y el Path", 'Assign DASH: "SYS:Dash"' in r.stdout
                             and "Path DASH: ADD" in r.stdout)):
                bien, mal = bien + ok, mal + (not ok)
                print(f"{'ok   ' if ok else 'FALLO'} {que}")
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
    import temporales
    temporales.preparar()
    main()
