#!/bin/sh
# Download AmiSSL 5 (OS3 user files and SDK) from its official GitHub releases into
# ~/.cache/dash-amissl and extract it there (x/AmiSSL). Nothing of it goes to git.
# Programs that use tls_* need it to compile (headers) and to run (libraries, AmiSSL:).
# AMISSL_VERSION=6.1 brings AmiSSL 6 (OpenSSL 4) into x6/AmiSSL: tools/amissl_doble.py needs both SDKs to make
# runtime/amissl/dash_amissl.h, and the emulator tests run with each one alone.
set -e
version=${AMISSL_VERSION:-5.27}
dir=${DASH_AMISSL_DIR:-$HOME/.cache/dash-amissl}
x=x
case "$version" in 6*) x=x6 ;; esac
mkdir -p "$dir/dl" "$dir/$x"
for part in OS3 SDK; do
  f="AmiSSL-$version-$part.lha"
  [ -f "$dir/dl/$f" ] || curl -sfL -o "$dir/dl/$f" "https://github.com/jens-maus/amissl/releases/download/$version/$f"
done
if [ "$version" = 5.27 ]; then
  (cd "$dir/dl" && sha256sum -c - <<EOS
722476cfbf21c0caf6ff4a77e32ee8baf67d3045db0e9ff2ccce6c782bed5847  AmiSSL-5.27-OS3.lha
5003bef8c5930354d16b0ce7196d71b2811891c42fad38a9238c5ce4098ad42a  AmiSSL-5.27-SDK.lha
EOS
  )
elif [ "$version" = 6.1 ]; then
  (cd "$dir/dl" && sha256sum -c - <<EOS
fe1113de6ee31a88ca1f46e44a3ec429a2f9e076623cf743fccb081f7f192f6f  AmiSSL-6.1-OS3.lha
4bad86512fd062cad7d82cd933e439eb6d4c2a6f9fbd7ae7c605981f8320953e  AmiSSL-6.1-SDK.lha
EOS
  )
fi
lha=${LHA:-/opt/amiga/bin/lha}
(cd "$dir/$x" && for f in "$dir"/dl/AmiSSL-$version-*.lha; do "$lha" xqf "$f"; done)
echo "AmiSSL $version in $dir/$x/AmiSSL (SDK: $dir/$x/AmiSSL/Developer)"
