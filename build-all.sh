#!/bin/sh
# Build every port and the launcher (3dsx + cia) with devkitPro.
# Windows: run from C:\devkitPro\msys2\usr\bin\bash.exe -l
#   PYTHON=/c/path/to/python.exe ./build-all.sh
set -e
cd "$(dirname "$0")"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="$DEVKITPRO/devkitARM"
export PATH="$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH"
PY="${PYTHON:-python3}"
mkdir -p out
for p in sloop-2.8.5 hortator tonitor; do
  make -C ports/$p PYTHON="$PY"
  make -C ports/$p cia PYTHON="$PY"
  cp ports/$p/*.cia ports/$p/*.3dsx out/
done
make -C launcher
make -C launcher cia
cp launcher/felucca.cia launcher/felucca.3dsx out/
ls -l out
