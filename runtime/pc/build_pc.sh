#!/usr/bin/env bash
# Construit work/pes5/pes5_pc.exe : le code traduit de PES5 + le runtime hôte PC (Windows 32 bits).
# Prérequis : work/pes5/c/split/part_*.c et work/pes5/gen/* (voir docs/runtime-pc.md).
# Usage (depuis la racine du projet, dans Git Bash) :
#   bash runtime/pc/build_pc.sh                  # runtime + édition de liens
#   REBUILD_GUEST=1 bash runtime/pc/build_pc.sh  # recompile aussi les 51 lots du jeu (~1 min)
set -euo pipefail
cd "$(dirname "$0")/../.."

ZIG="tools/venv/Scripts/python.exe -m ziglang"
# SSE2 pour les calculs flottants de l'hôte : double précision exacte pour l'émulation
# de la FPU x87 du jeu, insensible au mode de précision que Direct3D impose à la FPU.
CC="$ZIG cc -target x86-windows-gnu -O1 -std=gnu11 -msse2 -mfpmath=sse"
INC="-I runtime/common -I runtime/pc -I tools/research/xboxrecomp/templates/runtime"
OBJ=work/pes5/obj32
mkdir -p $OBJ

if [ "${REBUILD_GUEST:-0}" = "1" ]; then
  echo "Lots du jeu (parallèle)..."
  ls work/pes5/c/split/part_*.c | xargs -P 12 -I{} sh -c \
    'b=$(basename {} .c); '"$CC"' -w '"$INC"' -include work/pes5/gen/missing_decls.h -c {} -o '"$OBJ"'/$b.o || echo "ÉCHEC $b"'
  $CC -c -I runtime/common work/pes5/gen/dispatch_table.c -o $OBJ/dispatch_table.o
  $CC -c work/pes5/gen/missing_stubs.c -o $OBJ/missing_stubs.o
fi

echo "Relais Direct3D 8 (généré)..."
tools/venv/Scripts/python.exe -I tools/pe2xrecomp/gen_d3d8_relay.py \
  tools/venv/Lib/site-packages/ziglang/lib/libc/include/any-windows-any/d3d8.h runtime/pc/gen_d3d8_relay.c

echo "Bouchons COM DirectMusic / DirectSound 3D (générés)..."
tools/venv/Scripts/python.exe -I tools/pe2xrecomp/gen_com_stubs.py \
  tools/venv/Lib/site-packages/ziglang/lib/libc/include/any-windows-any runtime/pc/gen_com_stubs.c

echo "Runtime hôte (commun + PC)..."
for f in host_runtime host_heap host_dsound host_dmusic host_dmsynth host_dmotifs; do
  $CC $INC -Wall -Wno-unused-function -c runtime/common/$f.c -o $OBJ/rt_$f.o
done
for f in host_os_win host_win32 host_user32 host_files host_d3d8 gen_d3d8_relay host_dinput8 host_pad_pc \
         host_pes5_settings host_net \
         gen_com_stubs check_dmusic_types host_audio_pc host_main; do
  $CC $INC -Wall -Wno-unused-function -c runtime/pc/$f.c -o $OBJ/rt_$f.o
done

ENTRY_C=$(grep -l '^void xbe_entry_point(void)$' work/pes5/c/split/part_*.c)
ENTRY=$(basename "$ENTRY_C" .c)
echo "Lot du point d'entrée ($ENTRY) avec le crochet WinMain..."
$CC -w $INC -include work/pes5/gen/missing_decls.h -Dsub_00401010=host_winmain_hook \
    -c "$ENTRY_C" -o $OBJ/entry_hooked.o

echo "Édition de liens..."
OBJS=$(ls $OBJ/part_*.o | grep -v "${ENTRY}\.o\$")
$CC $OBJ/rt_*.o $OBJ/entry_hooked.o $OBJS $OBJ/dispatch_table.o $OBJ/missing_stubs.o \
    -Wl,--stack,67108864 -luser32 -lgdi32 -ladvapi32 -lshell32 -lwinmm -lws2_32 -o work/pes5/pes5_pc.exe
ls -la work/pes5/pes5_pc.exe
