# Choix du jeu à construire, à inclure par les scripts : JEU=pes5 (par défaut), pes4 ou pes3.
#   W      : dossier de travail (désassemblage, C traduit, objets, exécutables)
#   EXE    : exe de référence à traduire
#   JDEF   : option de compilation du runtime (runtime/common/jeu.h)
#   WINMAIN: fonction traduite remplacée par host_winmain_hook (la même que dans jeu.h)
JEU=${JEU:-pes5}
W=work/$JEU
case "$JEU" in
  pes5) EXE=game/PES5.exe; JDEF=""; WINMAIN=sub_00401010; JEU_NOM="Pro Evolution Soccer 5"
        TITRE_VITA=ProEvoSoccer5; ID_VITA=PESV00005; VERSION_VITA=01.10; FOND=game/livearea_fond.png ;;
  pes3) EXE=work/pes3/pes3.exe; JDEF="-DJEU_PES3"; WINMAIN=sub_00402760; JEU_NOM="Pro Evolution Soccer 3"
        TITRE_VITA=ProEvoSoccer3; ID_VITA=PESV00003; VERSION_VITA=01.00; FOND=work/pes3/livearea_fond.png ;;
  pes4) EXE=work/pes4/pes4.exe; JDEF="-DJEU_PES4"; WINMAIN=sub_00401D20; JEU_NOM="Pro Evolution Soccer 4"
        TITRE_VITA=ProEvoSoccer4; ID_VITA=PESV00004; VERSION_VITA=01.00; FOND=work/pes4/livearea_fond.png ;;
  *) echo "JEU=$JEU inconnu (pes5, pes4 ou pes3)" >&2; exit 1 ;;
esac
