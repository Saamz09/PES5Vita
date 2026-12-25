#!/usr/bin/env bash
# Relance toute la chaîne de traduction de PES5.exe puis reconstruit pes5_pc.exe
# (JEU=pes3 ou pes4 : pesN.exe, puis work/pesN/pesN_port.exe ; voir jeu.sh) :
# désassemblage (avec les points d'entrée observés) -> traduction -> découpage -> tables -> compilation.
# Durée : ~15 min. Usage (racine du projet, Git Bash) : bash tools/pe2xrecomp/rebuild_all.sh
# SKIP_RECOMP=1 : repart du C brut existant (découpage et passes, ~20 s, puis compilation des lots modifiés).
# SKIP_DISASM=1 : réutilise le désassemblage existant (~6 min), utile quand seul le traducteur change.
set -euo pipefail
cd "$(dirname "$0")/../.."
PY="tools/venv/Scripts/python.exe -I -X utf8"
source tools/pe2xrecomp/jeu.sh
export JEU_NOM
# Fichiers propres au jeu : sans suffixe pour PES5, « _pes3 » pour PES3, « _pes4 » pour PES4.
SUF=""; [ "$JEU" = pes5 ] || SUF="_$JEU"
mkdir -p $W

# Points d'entrée observés : la liste versionnée (tools/pe2xrecomp/seeds_observed.txt), plus
# les adresses que le runtime PC a notées depuis dans $W/seeds_observed.txt.
SEEDS=$W/seeds_tous.txt
{ cat tools/pe2xrecomp/seeds_observed$SUF.txt; [ -f $W/seeds_observed.txt ] && cat $W/seeds_observed.txt || true; } \
  | tr -d '\r' | sed -e '/^#/d' -e '/^[[:space:]]*$/d' | tr 'a-f' 'A-F' | sed 's/^0X/0x/' | sort -u > $SEEDS

if [ "${SKIP_DISASM:-0}" = "1" ] || [ "${SKIP_RECOMP:-0}" = "1" ]; then
  echo "== 1/5 Désassemblage : sauté (SKIP_DISASM=1, sortie existante réutilisée) =="
else
  echo "== 1/5 Désassemblage =="
  $PY tools/pe2xrecomp/run_disasm.py $EXE $W/disasm --seeds $SEEDS \
    --faux tools/pe2xrecomp/faux_debuts$SUF.txt > $W/disasm.log 2>&1
  tail -3 $W/disasm.log
  # Il ne doit plus rester de faux début « sûr » ; sinon, l'ajouter à faux_debuts$SUF.txt.
  $PY tools/pe2xrecomp/faux_debuts.py $W/disasm/functions.json $EXE | tail -1
fi

if [ "${SKIP_RECOMP:-0}" = "1" ]; then
  echo "== 2/5 Traduction en C : sautée (SKIP_RECOMP=1) =="
  rm -rf $W/c/split
else
echo "== 2/5 Traduction en C =="
rm -rf $W/c && mkdir -p $W/c
$PY tools/pe2xrecomp/run_recomp.py $EXE $W/disasm --all -o $W/c > $W/recomp_all.log 2>&1
grep -E 'functions \(|Translation Complete' $W/recomp_all.log | tail -2
fi

echo "== 3/5 Découpage =="
$PY tools/pe2xrecomp/split_c.py $W/c/recompiled.c $W/c/split 4
[ ! -f tools/pe2xrecomp/patch_c$SUF.py ] || $PY tools/pe2xrecomp/patch_c$SUF.py $W/c/split
# Sauts qui liraient un registre déjà réécrit au lieu du drapeau Z (sur le C brut).
$PY tools/pe2xrecomp/cherche_zf_jonction.py $W/c/split --corriger
# Pile x87 en variables locales (registres) ; vérifiable avec test_x87_regs.py sur une copie
# du C d'avant cette étape.
$PY tools/pe2xrecomp/x87_regs.py $W/c/split
# Registres x86 en variables locales de chaque fonction (même vérification).
$PY tools/pe2xrecomp/regs_locaux.py $W/c/split

echo "== 4/5 Tables =="
$PY tools/pe2xrecomp/gen_tables.py $W/c/split $W/gen

echo "== 5/5 Compilation =="
rm -f $W/obj32/part_*.o
if [ "$JEU" = pes5 ]; then
  REBUILD_GUEST=1 bash runtime/pc/build_pc.sh
else
  REBUILD_GUEST=1 bash runtime/pc/build_port_pc.sh
fi
