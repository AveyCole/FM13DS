#!/bin/sh
# Build every port (the kit ports and JIANT) and the launcher (3dsx + cia) with devkitPro.
# Windows: run from C:\devkitPro\msys2\usr\bin\bash.exe -l
#   PYTHON=/c/path/to/python.exe ./build-all.sh
set -e
cd "$(dirname "$0")"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="$DEVKITPRO/devkitARM"
export PATH="$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH"
PY="${PYTHON:-python3}"
mkdir -p out
for p in sloop-2.8.5 hortator tonitor ghoulbox skiff coralflower; do
  make -C ports/$p PYTHON="$PY"
  make -C ports/$p cia PYTHON="$PY"
  cp ports/$p/*.cia ports/$p/*.3dsx out/
done
for p in jiant obervave melodee x0x amb loom; do
  make -C ports/$p
  make -C ports/$p cia
  cp ports/$p/$p-3ds.cia ports/$p/$p-3ds.3dsx out/
done
make -C launcher
make -C launcher cia
cp launcher/fm13ds.cia launcher/fm13ds.3dsx out/
ls -l out
