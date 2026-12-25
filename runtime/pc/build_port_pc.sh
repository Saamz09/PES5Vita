#!/usr/bin/env bash
# Construit work/pes5/pes5_port.exe : le code traduit de PES5 (lots x86 de pes5_pc.exe) +
# la couche Windows portable de la Vita (runtime/port), avec le plan mémoire de la Vita.
# Sert à mettre au point la couche portable sur PC avant de l'essayer sur la console.
# Prérequis : bash runtime/pc/build_pc.sh déjà passé (work/pes5/obj32/part_*.o, entry_hooked.o…).
# Usage : bash runtime/pc/build_port_pc.sh            (JEU=pes3 : work/pes3/pes3_port.exe)
#   DIAG=abi : version de diagnostic à part (<jeu>_port_abi.exe), qui vérifie après chaque appel que la
#     fonction a rendu ebx, esi, edi et la pile (journal : « registres mal rendus par… »)
#   REBUILD_GUEST=1 : compile aussi les lots du jeu (PES3 n'a pas d'exe de type pes5_pc.exe)
set -euo pipefail
cd "$(dirname "$0")/../.."
source tools/pe2xrecomp/jeu.sh

ZIG="tools/venv/Scripts/python.exe -m ziglang"
CC="$ZIG cc -target x86-windows-gnu -O1 -std=gnu11 -msse2 -mfpmath=sse -DHOST_LAYOUT_VITA -Wno-date-time $JDEF"
INC="-I runtime/common -I runtime/port -I runtime/pc -I tools/research/xboxrecomp/templates/runtime"
GUEST=$W/obj32
OBJ=$W/obj_port
if [ "${DIAG:-}" = "abi" ]; then
  GUEST=${GUEST}_abi; OBJ=${OBJ}_abi; JDEF="$JDEF -DRECOMP_ABI_CHECK"; CC="$CC -DRECOMP_ABI_CHECK"
fi
mkdir -p $OBJ $GUEST

if [ "${REBUILD_GUEST:-0}" = "1" ]; then
  echo "Lots du jeu (parallèle)..."
  GCC="$ZIG cc -target x86-windows-gnu -O1 -std=gnu11 -msse2 -mfpmath=sse $JDEF"
  bash tools/pe2xrecomp/compile_lots.sh $W/c/split $GUEST $GCC -w $INC -include $W/gen/missing_decls.h
  $GCC -c -I runtime/common $W/gen/dispatch_table.c -o $GUEST/dispatch_table.o
  $GCC -c $W/gen/missing_stubs.c -o $GUEST/missing_stubs.o
  ENTRY_C=$(grep -l '^void xbe_entry_point(void)$' $W/c/split/part_*.c)
  $GCC -w $INC -include $W/gen/missing_decls.h -D$WINMAIN=host_winmain_hook -c "$ENTRY_C" -o $GUEST/entry_hooked.o
fi
rm -f $OBJ/*.o

echo "Couche portable pour PC..."
for f in host_runtime host_heap host_native host_dsound host_dmusic host_dmsynth host_dmotifs; do
  $CC $INC -Wall -Wno-unused-function -c runtime/common/$f.c -o $OBJ/rt_$f.o
done
echo "Tables Direct3D 8 (générées)..."
tools/venv/Scripts/python.exe -I tools/pe2xrecomp/gen_com_stubs.py \
  tools/venv/Lib/site-packages/ziglang/lib/libc/include/any-windows-any runtime/port/gen_d3d8_stubs.c d3d8
tools/venv/Scripts/python.exe -I tools/pe2xrecomp/gen_com_stubs.py   tools/venv/Lib/site-packages/ziglang/lib/libc/include/any-windows-any runtime/port/gen_dmusic_stubs.c dmusic
for f in host_port_imports host_port_kernel32 host_port_files host_port_user32 host_port_system host_port_d3d8 \
         host_port_d3d8_dev host_port_d3d8_shader gen_d3d8_stubs gen_dmusic_stubs host_port_dinput8 host_port_net host_port_settings host_port_touches host_port_main; do
  $CC $INC -Wall -Wno-unused-function -c runtime/port/$f.c -o $OBJ/rt_$f.o
done
for f in host_os_win host_os_win_gfx host_pad_pc host_port_profile host_audio_pc port_test_main; do
  $CC $INC -Wall -Wno-unused-function -c runtime/pc/$f.c -o $OBJ/rt_$f.o
done

echo "Édition de liens..."
ENTRY=$(basename "$(grep -l '^void xbe_entry_point(void)$' $W/c/split/part_*.c)" .c)
GOBJS=$(ls $GUEST/part_*.o | grep -v "${ENTRY}\.o\$")
$CC $OBJ/rt_*.o $GUEST/entry_hooked.o $GOBJS $GUEST/dispatch_table.o $GUEST/missing_stubs.o \
    -Wl,--stack,67108864 -lopengl32 -lgdi32 -luser32 -lwinmm -o $W/${JEU}_port${DIAG:+_$DIAG}.exe
ls -la $W/${JEU}_port${DIAG:+_$DIAG}.exe
