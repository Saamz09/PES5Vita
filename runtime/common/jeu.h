/* Ce qui change d'un jeu à l'autre : noms, dossiers, registre, adresses du code traduit.
 * PES5 par défaut ; -DJEU_PES3 construit PES3, -DJEU_PES4 PES4 (voir tools/pe2xrecomp/jeu.sh). */
#ifndef JEU_H
#define JEU_H

#if defined(JEU_PES3)

#define JEU_TITRE          "PES 3"
#define JEU_EXE            "PES3.exe"
#define JEU_DOSSIER        "C:\\PES3"                      /* dossier d'installation vu par le jeu */
#define JEU_CLE_REGISTRE   "SOFTWARE\\KONAMI\\PES3"
#define JEU_FICHIER_LANGUE "dat/data_%c.afs"    /* textes d'une langue : e, f, g, i ou s */
#define JEU_VITA_DATA      "ux0:data/pes3"
#define JEU_WINMAIN_VA     0x00402760u
#define JEU_WINMAIN        sub_00402760
#define JEU_DISPOSITION    0x008EC050u         /* manette : disposition « Standard » (24 octets) */
#define JEU_PC_EXE         "work\\pes3\\pes3.exe"          /* PC : exe chargé et données, par défaut */
#define JEU_PC_DONNEES     "C:\\Gxming\\Pro Evolution Soccer 3"
/* PES3 écrit à côté de son exe (option.dat, save\) : seul dat\ est lu dans le dossier du
 * jeu, tout le reste va dans le dossier de sauvegarde (host_port_files.c). */
#define JEU_ECRIT_CHEZ_LUI 1

#elif defined(JEU_PES4)

#define JEU_TITRE          "PES 4"
#define JEU_EXE            "PES4.exe"
#define JEU_DOSSIER        "C:\\PES4"
#define JEU_CLE_REGISTRE   "SOFTWARE\\KONAMI\\PES4"
#define JEU_FICHIER_LANGUE "dat/%c_text.afs"    /* textes d'une langue : e, f, g, i ou s */
#define JEU_VITA_DATA      "ux0:data/pes4"
#define JEU_WINMAIN_VA     0x00401D20u
#define JEU_WINMAIN        sub_00401D20
#define JEU_DISPOSITION    0x009FC0D4u
#define JEU_PC_EXE         "work\\pes4\\pes4.exe"
#define JEU_PC_DONNEES     "C:\\Gxming\\Pro Evolution Soccer 4"
/* Comme PES3 : settings.dat et les sauvegardes sont dans le dossier du jeu. */
#define JEU_ECRIT_CHEZ_LUI 1

#else

#define JEU_PES5           1
#define JEU_TITRE          "PES 5"
#define JEU_EXE            "PES5.exe"
#define JEU_DOSSIER        "C:\\PES5"
#define JEU_CLE_REGISTRE   "SOFTWARE\\KONAMIPES5\\PES5"
#define JEU_FICHIER_LANGUE "dat/%c_text.afs"    /* textes d'une langue : e, f, g, i ou s */
#define JEU_VITA_DATA      "ux0:data/pes5"
#define JEU_WINMAIN_VA     0x00401010u
#define JEU_WINMAIN        sub_00401010
#define JEU_DISPOSITION    0x00B0E1A4u
#define JEU_PC_EXE         "game\\PES5.exe"
#define JEU_PC_DONNEES     "C:\\Gxming\\Pro Evolution Soccer 5"

#endif
#endif
