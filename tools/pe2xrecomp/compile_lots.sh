#!/usr/bin/env bash
# Compile les lots de C traduit, 12 à la fois, en sautant ceux dont ni le contenu ni la commande
# n'ont changé (empreinte dans <objets>/<lot>.empreinte).
# Usage : bash tools/pe2xrecomp/compile_lots.sh <dossier split> <dossier objets> <commande de compilation...>
set -euo pipefail
SPLIT=$1; OBJ=$2; shift 2
export OBJ CMD="$*"
# En-têtes inclus de force dans chaque lot, et recomp_types.h : leur contenu compte aussi.
export ENTETES=$({ printf '%s\n' "$@" | grep -E '\.h$'; for d in "$@"; do [ ! -f "$d/recomp_types.h" ] || echo "$d/recomp_types.h"; done; } \
  | xargs -r cat | sha1sum | cut -c1-40)
for o in "$OBJ"/part_*.o; do [ -e "$SPLIT/$(basename "$o" .o).c" ] || rm -f "$o" "${o%.o}.empreinte"; done
ls "$SPLIT"/part_*.c | xargs -P 12 -I{} bash -c '
  b=$(basename "$1" .c); e=$({ echo "$CMD $ENTETES"; cat "$1"; } | sha1sum | cut -c1-40)
  [ -f "$OBJ/$b.o" ] && [ "$(cat "$OBJ/$b.empreinte" 2>/dev/null)" = "$e" ] && exit 0
  rm -f "$OBJ/$b.o"; if $CMD -c "$1" -o "$OBJ/$b.o"; then echo "$e" > "$OBJ/$b.empreinte"; echo "$b"; else echo "ÉCHEC $b"; fi' _ {} \
  | awk '/ÉCHEC/{print; k=1; next} {n++} END{printf "  %d lot(s) compilé(s)\n", n; exit k}'
