#!/bin/sh
# FM13DS All-in-One: every port in one app (fm13ds-all.cia / .3dsx). Build the ports first (build-all.sh, or each
# port's make): this takes their objects as they are.
#   each port: its objects -> one (ld -r), its RAM gathered into px_d_<id> / px_b_<id>, main renamed port_<id>_main,
#              every other name it defines made local (twelve ports define the same names: none of them meet)
#   then the hub (source/main.c) and the twelve, linked once against libctru.
# Windows: from C:\devkitPro\msys2\usr\bin\bash.exe -l
set -e
cd "$(dirname "$0")"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="$DEVKITPRO/devkitARM"
export PATH="$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH"
P=arm-none-eabi
ARCH="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft"
mkdir -p build
: > build/ports.inc
OBJS=""
# dir:id, in the menu's order
for e in sloop-2.8.5:sloop hortator:hortator tonitor:tonitor ghoulbox:ghoulbox skiff:skiff coralflower:coralflower \
         jiant:jiant obervave:obervave melodee:melodee x0x:x0x amb:amb loom:loom; do
  d=${e%%:*}; id=${e##*:}
  if [ -f ../ports/$d/build/fel_unity.o ]; then src="../ports/$d/build/fel_unity.o ../ports/$d/build/shell.o ../ports/$d/build/wifimidi.o"
  else src=$(ls ../ports/$d/build/*.o); fi
  cat > build/r_$id.ld <<EOF
SECTIONS {
  px_d_$id : { *(.data .data.* .sdata .sdata.* .pool .pool.*) }
  px_i_$id : { KEEP(*(.init_array .init_array.*)) }
  px_b_$id (NOLOAD) : { *(.bss .bss.* .sbss .sbss.* COMMON) }
}
EOF
  $P-ld -r -d -T build/r_$id.ld -o build/p_$id.o $src
  $P-objcopy --redefine-sym main=port_${id}_main --keep-global-symbol=port_${id}_main build/p_$id.o
  echo "PORT($id)" >> build/ports.inc
  OBJS="$OBJS build/p_$id.o"
  echo "  $id"
done
EXTRA=""; LEXTRA=""; if [ "$1" = selftest ]; then EXTRA="-DHUB_SELFTEST"; LEXTRA="-Wl,--wrap=aptMainLoop"; fi
$P-gcc -c -O2 -Wall $EXTRA $ARCH -D__3DS__ -mword-relocations -Ibuild -I$DEVKITPRO/libctru/include source/main.c -o build/hub.o
$P-gcc -specs=3dsx.specs $ARCH $LEXTRA -Wl,--gc-sections -Wl,-Map,build/fm13ds-all.map -o fm13ds-all.elf build/hub.o $OBJS \
  -L$DEVKITPRO/libctru/lib -lcitro2d -lcitro3d -lctru -lm
smdhtool --create "FM13DS All-in-One" "Every FM-1 firmware port in one app" "AveyCole" ../launcher/icon.png fm13ds-all.smdh
3dsxtool fm13ds-all.elf fm13ds-all.3dsx --smdh=fm13ds-all.smdh
# the CIA: the kit's RSF with New 3DS memory (all twelve ports sit in RAM at once)
sed -e 's/^\(\s*SystemModeExt\s*:\s*\).*/\1124MB/' ../kit/rsf/app.rsf > build/all.rsf
MAKEROM=$(ls ../kit/tools/makerom.exe 2>/dev/null || echo makerom)
$MAKEROM -f cia -o fm13ds-all.cia -rsf build/all.rsf -target t -exefslogo -elf fm13ds-all.elf -icon fm13ds-all.smdh \
  -DAPP_TITLE="FM13DS All" -DAPP_PRODUCT_CODE=CTR-P-FMAL -DAPP_UNIQUE_ID=0xF51FE
ls -l fm13ds-all.3dsx fm13ds-all.cia
