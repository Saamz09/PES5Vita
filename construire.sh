#!/usr/bin/env bash
# Construit PES 5 pour la PS Vita à partir de sa propre copie du jeu.
#
# Usage, dans Git Bash, à la racine du projet :
#     bash construire.sh            # prépare ce qui manque, puis construit work/pes5/vita/pes5.vpk
#     bash construire.sh --refaire  # retraduit le jeu et recompile tout, même si rien n'a changé
#
# Avant : installer Git for Windows (pour Git Bash) et Python 3.11 ou plus récent (3.13
# conseillé), puis déposer son PES5.exe dans game/ (voir docs/installation.md).
#
# Étapes, chacune sautée si elle est déjà faite (le script peut être relancé sans risque) :
#   1. vérification de game/PES5.exe (version 1.0.0.1 sans kitserver, par son SHA-256) ;
#   2. environnement Python (tools/venv) : paquets aux versions testées ;
#   3. VitaSDK (vitasdk/, série 2026.08) et ses paquets : vitaGL, vitaShaRK, libmathneon,
#      SceShaccCgExt, taihen ;
#   4. vitaGL recompilé avec le cache des shaders (version testée) ;
#   5. traducteur xboxrecomp, version 0.17.0 ;
#   6. traduction du jeu en C (environ 15 minutes), refaite seulement si l'exe ou le
#      traducteur ont changé ;
#   7. paquet Vita (environ 10 minutes la première fois, puis une ou deux minutes).
# Téléchargements la première fois : environ 1 Go (VitaSDK, paquets Python, sources).
# Rien n'est installé hors de ce dossier. Le jeu n'est jamais envoyé nulle part.
set -euo pipefail
cd "$(dirname "$0")"
RACINE="$(pwd)"

# Versions testées.
EXE_SHA256=12d992482e8938d181cc5007de950fa2c9f748124fbde105ff70a396b6fe2d62
VITASDK_SERIE=2026.08
VITAGL_DEPOT=https://github.com/Rinnegatamante/vitaGL
VITAGL_COMMIT=152805be3d2de79c543ad367b3ca03195afc7ff8
XBOXRECOMP_DEPOT=https://github.com/sp00nznet/xboxrecomp
XBOXRECOMP_COMMIT=343b6d8901723b37ce568b2418c5df4e1fe1d223
PAQUETS_PYTHON="capstone==5.0.9 cmake==4.4.5 ninja==1.13.2 pefile==2024.8.26 pillow==13.0.0 ziglang==0.17.1"
PAQUETS_VITASDK="vitaGL vitaShaRK libmathneon SceShaccCgExt taihen"

REFAIRE=0
for a in "$@"; do
  case $a in
    --refaire) REFAIRE=1 ;;
    -h|--help) sed -n '2,22p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "option inconnue : $a (voir bash construire.sh --help)" >&2; exit 2 ;;
  esac
done

W=work/pes5
mkdir -p $W
etape() { printf '\n== %s ==\n' "$*"; }
ok() { printf '   %s\n' "$*"; }
echec() { printf '\n*** %s\n' "$*" >&2; exit 1; }
# Lance une commande longue avec son journal ; en cas d'échec, montre la fin du journal.
journalise() {
  local journal=$1; shift
  if ! "$@" > "$journal" 2>&1; then
    tail -n 25 "$journal" >&2
    echec "échec ; journal complet : $journal"
  fi
}

case "$(uname -s)" in
  MINGW*|MSYS*) ;;
  *) echec "ce script se lance dans Git Bash, sous Windows" ;;
esac

# ---- 1. L'exe du jeu ----
etape "1/7 Exécutable du jeu"
[ -f game/PES5.exe ] || echec "game/PES5.exe absent : y copier le PES5.exe de son installation de Pro Evolution Soccer 5 (voir docs/installation.md)"
sha=$(sha256sum game/PES5.exe | cut -d' ' -f1)
if [ "$sha" != "$EXE_SHA256" ]; then
  echec "game/PES5.exe n'est pas la version attendue (SHA-256 $sha).
    Il faut la version 1.0.0.1 sans kitserver (SHA-256 $EXE_SHA256).
    Un exe modifié par kitserver se restaure avec la fonction « Remove » de kitserver."
fi
ok "PES5.exe version 1.0.0.1 reconnu"

# ---- 2. Python ----
etape "2/7 Environnement Python (tools/venv)"
PY=tools/venv/Scripts/python.exe
if [ ! -x $PY ]; then
  base=""
  if command -v py >/dev/null 2>&1; then
    for v in 3.13 3.12 3.11; do py -$v -c "" >/dev/null 2>&1 && { base="py -$v"; break; }; done
  fi
  if [ -z "$base" ]; then
    for p in python3 python; do
      chemin=$(command -v $p 2>/dev/null || true)
      # L'alias « python » de Windows (WindowsApps) ouvre le Microsoft Store : écarté.
      [ -n "$chemin" ] && [[ "$chemin" != *WindowsApps* ]] || continue
      $p -c 'import sys; sys.exit(0 if sys.version_info >= (3, 11) else 1)' 2>/dev/null && { base=$p; break; }
    done
  fi
  [ -n "$base" ] || echec "Python 3.11 ou plus récent introuvable : l'installer depuis python.org (3.13 conseillé)"
  ok "création avec $base"
  $base -m venv tools/venv
fi
manque_py=0
for p in capstone cmake ninja pefile pillow ziglang; do $PY -m pip show $p >/dev/null 2>&1 || manque_py=1; done
if [ $manque_py = 1 ]; then
  ok "installation des paquets : $PAQUETS_PYTHON"
  journalise $W/construire_python.log $PY -m pip install --disable-pip-version-check $PAQUETS_PYTHON
fi
ok "$($PY --version), paquets présents"

# ---- 3. VitaSDK ----
etape "3/7 VitaSDK (vitasdk/, série $VITASDK_SERIE)"
if [ ! -x vitasdk/bin/arm-vita-eabi-gcc.exe ] && [ ! -x vitasdk/bin/arm-vita-eabi-gcc ]; then
  [ ! -e vitasdk ] || echec "vitasdk/ existe mais semble incomplet : le renommer ou le supprimer, puis relancer"
  ok "téléchargement et installation (plusieurs minutes)"
  mkdir -p tools/tmp
  journalise $W/construire_vitasdk.log env TMPDIR="$(cygpath -m "$RACINE/tools/tmp")" VITASDK="$RACINE/vitasdk" \
    VITASDK_CHANNEL=$VITASDK_SERIE bash tools/scripts/bootstrap-vitasdk-windows.sh
fi
source ./env.sh > /dev/null
manque=""
for lib in libvitaGL.a libvitashark.a libmathneon.a libSceShaccCgExt.a libtaihen_stub.a; do
  [ -f "$VITASDK/arm-vita-eabi/lib/$lib" ] || manque="$manque $lib"
done
if [ -n "$manque" ]; then
  ok "installation des paquets ($PAQUETS_VITASDK), il manquait :$manque"
  journalise $W/construire_vdpm.log env VDPM_NONINTERACTIVE=1 vdpm install $PAQUETS_VITASDK
  rm -f "$VITASDK/arm-vita-eabi/lib/.pes5_vitagl_cache"   # vitaGL du paquet : à recompiler (étape 4)
fi
ok "$(arm-vita-eabi-gcc --version | head -1)"

# ---- 4. vitaGL avec le cache des shaders ----
etape "4/7 vitaGL avec le cache des shaders"
# Le paquet vitaGL compile les shaders à chaque lancement (premier affichage d'un match figé
# plusieurs secondes) ; la version recompilée les garde dans ux0:data/shader_cache/.
marque="$VITASDK/arm-vita-eabi/lib/.pes5_vitagl_cache"
attendu="$VITAGL_COMMIT $(sha256sum "$VITASDK/arm-vita-eabi/lib/libvitaGL.a" | cut -d' ' -f1)"
if [ ! -f "$marque" ] || [ "$(cat "$marque")" != "$attendu" ]; then
  if [ ! -d tools/src/vitaGL/.git ]; then
    mkdir -p tools/src
    journalise $W/construire_vitagl_git.log git clone $VITAGL_DEPOT tools/src/vitaGL
  fi
  if [ "$(git -C tools/src/vitaGL rev-parse HEAD)" != "$VITAGL_COMMIT" ]; then
    [ -z "$(git -C tools/src/vitaGL status --porcelain)" ] || echec "tools/src/vitaGL a des modifications locales : les ranger avant de relancer"
    journalise $W/construire_vitagl_git.log sh -c "git -C tools/src/vitaGL fetch -q origin && git -C tools/src/vitaGL checkout -q $VITAGL_COMMIT"
  fi
  ok "compilation (quelques minutes)"
  journalise $W/construire_vitagl.log sh -c "make -C tools/src/vitaGL -j8 NO_DEBUG=1 HAVE_SHADER_CACHE=1 && make -C tools/src/vitaGL install"
  echo "$VITAGL_COMMIT $(sha256sum "$VITASDK/arm-vita-eabi/lib/libvitaGL.a" | cut -d' ' -f1)" > "$marque"
fi
ok "vitaGL ${VITAGL_COMMIT:0:7}, cache des shaders actif"

# ---- 5. xboxrecomp ----
etape "5/7 Traducteur xboxrecomp (version 0.17.0)"
X=tools/research/xboxrecomp
if [ ! -d $X/.git ]; then
  mkdir -p tools/research
  journalise $W/construire_xboxrecomp.log git clone $XBOXRECOMP_DEPOT $X
fi
if [ "$(git -C $X rev-parse HEAD)" != "$XBOXRECOMP_COMMIT" ]; then
  [ -z "$(git -C $X status --porcelain)" ] || echec "$X a des modifications locales : les ranger avant de relancer"
  journalise $W/construire_xboxrecomp.log sh -c "git -C $X fetch -q origin && git -C $X checkout -q $XBOXRECOMP_COMMIT"
fi
ok "xboxrecomp ${XBOXRECOMP_COMMIT:0:7}"

# ---- 6. Traduction ----
etape "6/7 Traduction du jeu en C"
# Empreinte de tout ce dont dépend le C traduit : l'exe, xboxrecomp, la chaîne de traduction et
# les points d'entrée notés depuis par le runtime PC (work/pes5/seeds_observed.txt).
empreinte=$( { echo "$sha $XBOXRECOMP_COMMIT"; cat tools/pe2xrecomp/*.py tools/pe2xrecomp/*.sh tools/pe2xrecomp/*.txt;
  [ -f $W/seeds_observed.txt ] && cat $W/seeds_observed.txt || true; } | sha256sum | cut -d' ' -f1)
retraduit=0
if [ $REFAIRE = 1 ] || [ ! -f $W/c/split/part_000.c ] || [ "$(cat $W/.empreinte_traduction 2>/dev/null)" != "$empreinte" ]; then
  ok "traduction, passes et version PC (environ 15 minutes ; journal : $W/construire_traduction.log)"
  rm -f $W/.empreinte_traduction
  journalise $W/construire_traduction.log bash tools/pe2xrecomp/rebuild_all.sh
  echo "$empreinte" > $W/.empreinte_traduction
  retraduit=1
else
  ok "déjà à jour (bash construire.sh --refaire pour la refaire)"
fi

# ---- 7. Paquet Vita ----
etape "7/7 Paquet Vita"
# Les 51 lots du jeu ne sont recompilés que si le C ou leurs réglages de compilation ont changé.
empreinte_lots=$( { echo "$empreinte"; cat runtime/vita/build_vita.sh runtime/vita/gen_recomp_cpu.py \
  runtime/vita/hot_functions.txt runtime/vita/native_functions.txt; } | sha256sum | cut -d' ' -f1)
if [ $REFAIRE = 1 ] || [ $retraduit = 1 ] || [ ! -f $W/obj_vita/dispatch_table.o ] \
   || [ "$(cat $W/.empreinte_lots_vita 2>/dev/null)" != "$empreinte_lots" ]; then
  ok "compilation des lots du jeu et du runtime (environ 10 minutes ; journal : $W/construire_vita.log)"
  rm -f $W/.empreinte_lots_vita
  journalise $W/construire_vita.log env REBUILD_GUEST=1 bash runtime/vita/build_vita.sh
  echo "$empreinte_lots" > $W/.empreinte_lots_vita
else
  ok "lots du jeu à jour : runtime seulement (journal : $W/construire_vita.log)"
  journalise $W/construire_vita.log bash runtime/vita/build_vita.sh
fi

cat <<EOF

Terminé : $W/vita/pes5.vpk

Sur la Vita (détails dans docs/installation.md, étape 6) :
  1. installer pes5.vpk avec VitaShell ;
  2. copier dans ux0:data/pes5/ : game/PES5.exe, et le dossier dat/ de l'installation du jeu
     (0_*.afs, plus f_*.afs pour le français, e_*.afs pour l'anglais…, et opmov) ;
  3. vérifier que ur0:data/libshacccg.suprx est présent (extrait avec ShaRKBR33D).
EOF
