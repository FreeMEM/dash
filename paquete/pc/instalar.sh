#!/bin/sh
# Instala Dash @VERSION@ (@PLAT@) para este usuario: Dash en ~/.local/share/dash-@VERSION@ y la orden en
# ~/.local/bin/dash. No necesita sudo. Para quitarlo: rm -r ~/.local/share/dash-@VERSION@ ~/.local/bin/dash
set -e
aqui=$(cd "$(dirname "$0")" && pwd)
destino="$HOME/.local/share/dash-@VERSION@"
bin="$HOME/.local/bin"

# lo que Dash pide al sistema: Python 3 y clang con lld y las herramientas de llvm
falta=""
command -v python3 >/dev/null 2>&1 || falta="$falta python3"
command -v clang >/dev/null 2>&1 || falta="$falta clang"
command -v ld.lld >/dev/null 2>&1 || falta="$falta lld"
for h in llvm-nm llvm-ar llvm-objcopy llvm-readelf; do
    command -v $h >/dev/null 2>&1 || { falta="$falta llvm"; break; }
done
if [ -n "$falta" ]; then
    echo "Dash necesita:$falta"
    echo "Instálalo con la orden de tu sistema y vuelve a lanzar ./instalar.sh:"
    echo "  Debian, Ubuntu, Raspberry Pi OS:  sudo apt install python3 clang lld llvm"
    echo "  Fedora:                           sudo dnf install python3 clang lld llvm"
    echo "  Arch, CachyOS, Manjaro:           sudo pacman -S --needed python clang lld llvm"
    echo "  openSUSE:                         sudo zypper install python3 clang lld llvm"
    exit 1
fi
if ! python3 -c 'import sys; sys.exit(sys.version_info < (3, 10))'; then
    echo "Dash necesita Python 3.10 o más nuevo (este es $(python3 --version))"
    exit 1
fi

if [ "$aqui" != "$destino" ]; then
    rm -rf "$destino"
    mkdir -p "$(dirname "$destino")"
    cp -a "$aqui" "$destino"
fi
mkdir -p "$bin"
ln -sf "$destino/dash" "$bin/dash"

echo "Dash @VERSION@ instalado en $destino"
case ":$PATH:" in
    *":$bin:"*) ;;
    *) echo "Añade $bin al PATH (por ejemplo, en ~/.profile: export PATH=\"\$HOME/.local/bin:\$PATH\") y abre otra terminal." ;;
esac
echo "Pruébalo:  dash --linux $destino/examples/hola.dash -o hola && ./hola"
