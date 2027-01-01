#!/usr/bin/env python3
"""Un Debian 13 arm64 en qemu-system-aarch64, para probar el paquete de Dash para Linux ARM64 instalándolo desde cero
(docs/RELEASE3_LOOP.md). La imagen genericcloud de Debian (comprobada con su SHA512SUMS), un disco nuevo encima en
cada arranque (lo de la vez anterior no queda) y cloud-init con una clave de ssh propia.

    python3 tools/vm_arm64.py start     # arranca (disco nuevo) y espera al ssh; ~/.cache/dash-emu/debian13-arm64
    python3 tools/vm_arm64.py ssh 'uname -a'
    python3 tools/vm_arm64.py stop

Sin aceleración (este PC es x86-64): todo va emulado, unas 10-20 veces más lento que el PC."""
import hashlib
import os
import signal
import subprocess
import sys
import time
import urllib.request
from pathlib import Path

DIR = Path.home() / ".cache" / "dash-emu" / "debian13-arm64"
URL = "https://cloud.debian.org/images/cloud/trixie/latest/"
IMAGEN = "debian-13-genericcloud-arm64.qcow2"
PUERTO = 2223
EFI = "/usr/share/edk2/aarch64/QEMU_EFI.fd"
SSH_CONFIG = DIR / "ssh_config"


def imagen():
    img = DIR / IMAGEN
    if img.exists():
        return img
    DIR.mkdir(parents=True, exist_ok=True)
    sumas = urllib.request.urlopen(URL + "SHA512SUMS").read().decode()
    esperada = next(l.split()[0] for l in sumas.splitlines() if l.endswith(" " + IMAGEN))
    print(f"bajando {IMAGEN}", flush=True)
    parte = img.with_suffix(".parte")
    with urllib.request.urlopen(URL + IMAGEN) as r, open(parte, "wb") as f:
        while trozo := r.read(1 << 20):
            f.write(trozo)
    h = hashlib.sha512(parte.read_bytes()).hexdigest()
    if h != esperada:
        parte.unlink()
        sys.exit("vm_arm64: la imagen no es la que dice SHA512SUMS")
    parte.replace(img)
    return img


def semilla():
    """El disco de cloud-init: el usuario debian con la clave de DIR/clave, sin contraseña"""
    clave = DIR / "clave"
    if not clave.exists():
        subprocess.run(["ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-f", str(clave)], check=True)
    pub = (DIR / "clave.pub").read_text().strip()
    s = DIR / "semilla"
    s.mkdir(exist_ok=True)
    (s / "meta-data").write_text("instance-id: dash-arm64\nlocal-hostname: dash-arm64\n")
    (s / "user-data").write_text(f"""#cloud-config
users:
  - name: debian
    sudo: ALL=(ALL) NOPASSWD:ALL
    shell: /bin/bash
    ssh_authorized_keys: [{pub}]
growpart: {{mode: auto, devices: ['/']}}
""")
    iso = DIR / "semilla.iso"
    subprocess.run(["xorriso", "-as", "mkisofs", "-quiet", "-o", str(iso), "-V", "cidata", "-J", "-r",
                    str(s / "meta-data"), str(s / "user-data")], check=True)
    SSH_CONFIG.write_text(f"""Host arm64
  HostName 127.0.0.1
  Port {PUERTO}
  User debian
  IdentityFile {clave}
  StrictHostKeyChecking no
  UserKnownHostsFile /dev/null
  LogLevel ERROR
  ServerAliveInterval 30
""")
    return iso


def ssh(cmd, timeout=None, **kw):
    return subprocess.run(["ssh", "-F", str(SSH_CONFIG), "arm64", cmd], timeout=timeout, **kw)


def start():
    stop()
    img = imagen()
    iso = semilla()
    disco = DIR / "disco.qcow2"
    disco.unlink(missing_ok=True)
    subprocess.run(["qemu-img", "create", "-q", "-f", "qcow2", "-F", "qcow2", "-b", str(img), str(disco), "20G"],
                   check=True)
    vars_ = DIR / "efivars.fd"
    vars_.write_bytes(b"\0" * (64 << 20))
    efi = DIR / "efi.fd"
    datos = Path(EFI).read_bytes()
    efi.write_bytes(datos + b"\0" * ((64 << 20) - len(datos)))
    subprocess.run(["qemu-system-aarch64", "-M", "virt", "-cpu", "max", "-smp", "4", "-m", "4096",
                    "-drive", f"if=pflash,format=raw,readonly=on,file={efi}",
                    "-drive", f"if=pflash,format=raw,file={vars_}",
                    "-drive", f"if=virtio,format=qcow2,file={disco}",
                    "-drive", f"if=virtio,format=raw,readonly=on,file={iso}",
                    "-netdev", f"user,id=n0,hostfwd=tcp:127.0.0.1:{PUERTO}-:22", "-device", "virtio-net-pci,netdev=n0",
                    "-display", "none", "-serial", f"file:{DIR / 'consola.log'}",
                    "-pidfile", str(DIR / "qemu.pid"), "-daemonize"], check=True)
    fin = time.time() + 1200
    while time.time() < fin:
        r = ssh("cloud-init status --wait >/dev/null 2>&1; echo listo", timeout=600, capture_output=True, text=True)
        if "listo" in r.stdout:
            print("arm64 listo (ssh -F %s arm64)" % SSH_CONFIG)
            return
        time.sleep(10)
    sys.exit("vm_arm64: no contesta por ssh (mira %s)" % (DIR / "consola.log"))


def stop():
    pid = DIR / "qemu.pid"
    if pid.exists():
        try:
            os.kill(int(pid.read_text()), signal.SIGTERM)
        except (ProcessLookupError, ValueError):
            pass
        pid.unlink(missing_ok=True)


if __name__ == "__main__":
    orden = sys.argv[1] if len(sys.argv) > 1 else ""
    if orden == "start":
        start()
    elif orden == "stop":
        stop()
    elif orden == "ssh":
        sys.exit(ssh(" ".join(sys.argv[2:])).returncode)
    else:
        sys.exit(__doc__)
