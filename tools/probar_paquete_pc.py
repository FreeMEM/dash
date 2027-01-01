#!/usr/bin/env python3
"""Prueba un paquete de Dash para Linux (tools/paquete_pc.py) instalándolo desde cero en contenedores limpios de
varias distribuciones (podman): instala lo que pide instalar.sh con el gestor de paquetes de cada una, instala Dash,
compila pruebas para cada destino por los dos caminos y ejecuta las de Linux allí mismo.

    python3 tools/probar_paquete_pc.py build/paquete_pc/dash-3.0.0-linux-x64.tar.gz [debian:12 ubuntu:22.04 ...]

Los ejecutables de otros destinos (Windows, DashOS, ARM64) quedan en build/paquete_pc/pruebas/<distro>/ para
probarlos en su sistema. Necesita red en los contenedores (para apt, dnf o pacman).

El paquete de ARM64, en un Debian 13 arm64 emulado (tools/vm_arm64.py), con "vm:debian13-arm64" como distro."""
import shlex
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent

DISTROS = {
    "debian:12": "apt-get update -qq && apt-get install -y -qq python3 clang lld llvm ca-certificates >/dev/null",
    "debian:trixie": "apt-get update -qq && apt-get install -y -qq python3 clang lld llvm ca-certificates >/dev/null",
    "ubuntu:22.04": "apt-get update -qq && apt-get install -y -qq python3 clang lld llvm ca-certificates >/dev/null",
    "ubuntu:24.04": "apt-get update -qq && apt-get install -y -qq python3 clang lld llvm ca-certificates >/dev/null",
    "registry.fedoraproject.org/fedora:43": "dnf install -y -q python3 clang lld llvm >/dev/null",
    "archlinux:latest": "pacman -Syu --noconfirm --needed python clang lld llvm >/dev/null",
}

# (programa, sale por la consola lo esperado: la última línea de su # expect-out)
PRUEBAS = ["tests/test_list_methods.dash", "tests/dashos/test_anfitrion_ventana.dash",
           "tests/dashos/test_anfitrion_kit.dash", "paquete/pc/pruebas/tls.dash", "tests/dashos/test_anfitrion_gl.dash"]

GUION = r"""
set -u
cd /tmp && tar xzf /paq/{tar} && cd {nombre} && ./instalar.sh || exit 90
export PATH="$HOME/.local/bin:$PATH"
cd /tmp
bien=0; mal=0
prueba() {{ if "$@" >/tmp/salida 2>&1; then bien=$((bien+1)); echo "ok    $*"; else mal=$((mal+1)); echo "FALLO $*"; tail -5 /tmp/salida; fi; }}
ejecuta() {{ if SDL_VIDEO_DRIVER=offscreen DASH_EVENTS="close@800" timeout 30 "$@" >/tmp/salida 2>&1; then bien=$((bien+1)); echo "ok    ejecuta $*"; else mal=$((mal+1)); echo "FALLO ejecuta $*"; tail -5 /tmp/salida; fi; }}
mkdir -p /salida
for p in {pruebas}; do
  n=$(basename $p .dash)
  for c in "" "--gcc"; do
    prueba dash --linux $c /fuentes/$p -o /salida/$n-linux$c
  done
  prueba dash /fuentes/$p -o /salida/$n-amiga
done
prueba dash /fuentes/examples/hola.dash -o /salida/hola-amiga
{x64}prueba dash --dashos /fuentes/tests/test_list_methods.dash -o /salida/lista-dashos
ejecuta /salida/test_list_methods-linux
ejecuta /salida/test_list_methods-linux--gcc
ejecuta /salida/test_anfitrion_ventana-linux
ejecuta /salida/tls-linux
ejecuta /salida/tls-linux--gcc
echo "RESUMEN bien=$bien mal=$mal"
"""

# (solo el paquete de x86-64 compila para Windows y DashOS x86-64)
X64 = r"""prueba dash --preparar windows
prueba dash --windows /fuentes/tests/test_list_methods.dash -o /salida/lista.exe
prueba dash --windows --gcc /fuentes/tests/dashos/test_anfitrion_ventana.dash -o /salida/ventana.exe
prueba dash --dashos --x64 /fuentes/tests/test_list_methods.dash -o /salida/lista-dashos-x64
"""

# Debian 13 arm64 en qemu-system-aarch64 (tools/vm_arm64.py), para el paquete de ARM64: lo mismo por ssh
VM_ARM64 = "vm:debian13-arm64"
VM_PREP = ("sudo apt-get update -qq && sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq python3 clang lld "
           "llvm >/dev/null && sudo mkdir -p /paq /fuentes /salida && sudo chown debian /paq /fuentes /salida")


def en_vm(tar, guion, salida):
    """El guion en la máquina ARM64 (arrancada de cero), con el paquete y las fuentes de prueba copiados por scp"""
    import vm_arm64
    vm_arm64.start()
    r = vm_arm64.ssh(VM_PREP, capture_output=True, text=True)
    if r.returncode:
        return r
    cfg = ["-F", str(vm_arm64.SSH_CONFIG)]
    subprocess.run(["scp", "-q", *cfg, str(tar), "arm64:/paq/"], check=True)
    fuentes = PRUEBAS + ["examples/hola.dash"]
    subprocess.run(f"tar cf - {' '.join(fuentes)} | ssh -F {vm_arm64.SSH_CONFIG} arm64 'tar xf - -C /fuentes'",
                   shell=True, cwd=REPO, check=True)
    r = vm_arm64.ssh("sh -c " + shlex.quote(guion), capture_output=True, text=True)
    subprocess.run(["scp", "-q", "-r", *cfg, "arm64:/salida/.", str(salida)])
    vm_arm64.stop()
    return r


def main():
    tar = Path(sys.argv[1]).resolve()
    distros = sys.argv[2:] or list(DISTROS)
    nombre = tar.name[:-len(".tar.gz")]
    pruebas = " ".join(PRUEBAS)
    resumen = []
    for d in distros:
        salida = REPO / "build" / "paquete_pc" / "pruebas" / d.split("/")[-1].replace(":", "-")
        salida.mkdir(parents=True, exist_ok=True)
        guion = GUION.format(tar=tar.name, nombre=nombre, pruebas=pruebas, x64="" if "arm64" in nombre else X64)
        print(f"== {d}", flush=True)
        if d == VM_ARM64:
            r = en_vm(tar, guion, salida)
        else:
            r = subprocess.run(["podman", "run", "--rm", "-v", f"{tar.parent}:/paq:ro", "-v", f"{REPO}:/fuentes:ro",
                                "-v", f"{salida}:/salida", d, "sh", "-c", DISTROS[d] + " || exit 91\n" + guion],
                               capture_output=True, text=True)
        print(r.stdout[-6000:], r.stderr[-2000:] if r.returncode else "", flush=True)
        linea = next((l for l in r.stdout.splitlines() if l.startswith("RESUMEN")), f"RESUMEN rc={r.returncode}")
        resumen.append(f"{d}: {linea}")
    print("\n".join(resumen))


if __name__ == "__main__":
    main()
