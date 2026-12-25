"""
Corrections ciblées du C traduit de PES4 (work/pes4/c/split), appliquées après chaque traduction.

Usage :
    python -I tools/pe2xrecomp/patch_c_pes4.py work/pes4/c/split

Mêmes règles que patch_c.py (PES5), où chaque correction est expliquée. PES4 a le régulateur, la
boucle principale et le calcul des plans de vue de PES5, à d'autres adresses :

1. Rythme des images : sub_0042E120 (sub_00410930 de PES5, identique instruction par instruction).
2. Compteur de tours de la boucle du jeu : sub_004019D0 (sub_00401BB0 de PES5).
3. Format 16/9 : plans de vue sub_004493D0 (largeur en 0x238136C) et matrices de la caméra
   sub_0091E870 (0x23815B0 : vue x projection, utilisée seulement par le test « hors champ »).
   sub_006806E0 dessine la file des objets texte (sub_0059E620 de PES5) : les deux objets du texte
   défilant du bas des menus (sub_0059C8B0, pointeurs en 0x22EE5FC et 0x22EE608) restent découpés
   au bord de l'image 4/3.
   sub_004AE790 bloque au bord de l'écran le repère du joueur dirigé (sub_009B53C0 de PES5) ;
   sub_004AD9A0 y garde son étiquette. Le bord est écrit en dur, 236 sur une demi-largeur de 256 :
   en 16/9, la demi-largeur est élargie et la marge de 20 est gardée (BORD).

4. Noms sur les maillots (sub_008D1700, sub_008D1B10 : sub_00843DB0 et sub_00844120 de PES3) : les
   boucles sont remplacées par host_native.c. Elles faisaient une partie des arrêts du match.

5. Placement des joueurs : à chaque arrêt de jeu passé vite, le jeu simule jusqu'à 1000 pas de match
   dans une seule image (sub_00745AA0, sub_00744530, sub_00702640). Les repères de chaque joueur
   (sub_007471D0), les paires de joueurs éloignées (sub_006DD710) et le ballon loin des poteaux
   (sub_0069BE60) passent par host_native.c ; le calcul et ses résultats ne changent pas.

Les sauts qui liraient un registre déjà réécrit sont corrigés par cherche_zf_jonction.py.
"""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from patch_c import LATE, apply  # noqa: E402

TARD = "/* (corrigé) en retard : tranches passées comptées, sans attendre la suivante */"
BORD = "(236.0f + 256.0f * (float)(g_pes5_largeur - 1.0))"


def bord(func, label, ancien, valeur, nouveau):
    """Ligne `ancien` où `valeur` (±236) devient le bord de l'image élargie."""
    assert ancien.count(valeur) == 1
    return (func, label, ancien, ancien.replace(valeur, nouveau) + " /* (corrigé) bord en 16/9 */")


def compare(valeur):
    return (f"    g_fp_cmp = RECOMP_FCMP(fp_top(), MEMF({valeur})); g_fp_cc = RECOMP_FCMP_CC(g_fp_cmp); fp_pop();"
            f" /* fcomp dword ptr [{valeur.lower()}] */")


PATCHES = [
    ("sub_0042E120", None,
     "    int _cf = 0; /* carry flag */",
     "    int _cf = 0; /* carry flag */"
     " uint32_t _sv_t0 = 0, _sv_t1 = 0, _sv_r0 = 0, _sv_r1 = 0; /* (corrigé) heure cible avant la tranche essayée */"),
    # Horloge QueryPerformanceCounter : heure cible [esp+0x28..0x2C], reste de la division esi:ebx.
    ("sub_0042E120", "loc_0042E1F0",
     "    eax = MEM32(0x215D730);",
     "    _sv_t0 = MEM32(esp + 0x28); _sv_t1 = MEM32(esp + 0x2C); _sv_r0 = esi; _sv_r1 = ebx; /* (corrigé) */"
     " eax = MEM32(0x215D730);"),
    ("sub_0042E120", "loc_0042E248",
     "    edx = MEM32(esp + 0x18);",
     f"    if ({LATE}) {{ MEM32(esp + 0x28) = _sv_t0; MEM32(esp + 0x2C) = _sv_t1; esi = _sv_r0; ebx = _sv_r1;"
     f" goto loc_0042E2F6; }} {TARD} edx = MEM32(esp + 0x18);"),
    # Horloge timeGetTime : heure cible esi, reste edi.
    ("sub_0042E120", "loc_0042E34F",
     "    edi = edi + 0x3E8;",
     "    _sv_r0 = esi; _sv_t0 = edi; /* (corrigé) */ edi = edi + 0x3E8;"),
    ("sub_0042E120", "loc_0042E36A",
     "    edx = MEM32(esp + 0x18);",
     f"    if ({LATE}) {{ esi = _sv_r0; edi = _sv_t0; goto loc_0042E3B6; }} {TARD} edx = MEM32(esp + 0x18);"),
    ("sub_004019D0", "loc_00401BAF",
     "    PUSH32(esp, 0x00401BC2u); RECOMP_ABI_CALL(0x0056E970u, sub_0056E970); /* call 0x0056E970 */",
     "    { extern volatile uint32_t g_pes5_tours; g_pes5_tours++; } /* (ajout) tours de la boucle du jeu */"
     " PUSH32(esp, 0x00401BC2u); RECOMP_ABI_CALL(0x0056E970u, sub_0056E970); /* call 0x0056E970 */"),
    # Format 16/9 : test « hors champ » élargi.
    # Noms sur les maillots : boucles remplacées par host_native.c.
    ("sub_008D1700", "loc_008D183D",
     "    /* nop */",
     "    { extern int host_nom_lettre(uint32_t, uint32_t); if (host_nom_lettre(esp, ebp)) goto loc_008D1AFF; } /* (ajout) */"),
    ("sub_008D1700", "loc_008D1AFF",
     "    POP32(esp, edi);",
     "    { extern void host_noms_fin(void); host_noms_fin(); } POP32(esp, edi); /* (ajout) */"),
    ("sub_008D1B10", "loc_008D1B3C",
     "    MEM32(esp + 0x14) = ebp;",
     "    MEM32(esp + 0x14) = ebp;"
     " { extern int host_nom_texture(uint32_t); if (host_nom_texture(esp)) goto loc_008D1BFF; } /* (ajout) */"),
    ("sub_008D1B10", "loc_008D1BFF",
     "    POP32(esp, edi);",
     "    { extern void host_noms_fin(void); host_noms_fin(); } POP32(esp, edi); /* (ajout) */"),
    # Placement des joueurs aux arrêts de jeu : calculs remplacés par host_native.c.
    ("sub_007471D0", "loc_007471E3",
     "    eax = MEM32(0xABECBC);",
     "    { extern int host_joueur(uint32_t); if (host_joueur(esp)) goto loc_007476C2; } /* (ajout) */"
     " eax = MEM32(0xABECBC);"),
    ("sub_007471D0", "loc_007473A2",
     "    eax = MEM32(esp + 0x1C);",
     "    { extern int host_joueur(uint32_t); if (host_joueur(esp + 12u)) { esp = esp + 12; goto loc_007476C2; } }"
     " /* (ajout) */ eax = MEM32(esp + 0x1C);"),
    ("sub_007471D0", "loc_007476C2",
     "    POP32(esp, edi);",
     "    { extern void host_joueur_fin(void); host_joueur_fin(); } POP32(esp, edi); /* (ajout) */"),
    ("sub_006DD710", "loc_006DD7A0",
     "    ecx = MEM32(edi + 4);",
     "    { extern uint32_t host_joueurs_loin(uint32_t, uint32_t, uint32_t); uint32_t _n = MEM32(esp + 0x18),"
     " _k = host_joueurs_loin(edi, esi, _n); if (_k) { edi = edi + 0x278u * _k; if (_k == _n) goto loc_006DDE6A;"
     " MEM32(esp + 0x18) = _n - _k; } } /* (ajout) */ ecx = MEM32(edi + 4);"),
    ("sub_006DD710", "loc_006DD7F7",
     "    SET_LO8(edx, MEM8(esi + -215));",
     "    { extern void host_joueur_pres(uint32_t); host_joueur_pres(edi); } /* (ajout) */"
     " SET_LO8(edx, MEM8(esi + -215));"),
    ("sub_0069BE60", "loc_0069BEA1",
     "    ebx = 1;",
     "    { extern int host_balle_libre(void); if (host_balle_libre()) goto loc_0069C148; } /* (ajout) */ ebx = 1;"),
    ("sub_0069BE60", "loc_0069BFEE",
     "    eax = MEM32(0xABECBC);",
     "    { extern void host_balle_touche(void); host_balle_touche(); } /* (ajout) */"
     " eax = MEM32(0xABECBC);"),
    ("sub_0069BE60", "loc_0069C649",
     "    edx = MEM32(0xABECBC);",
     "    { extern void host_balle_touche(void); host_balle_touche(); } /* (ajout) */"
     " edx = MEM32(0xABECBC);"),
    ("sub_0069BE60", "loc_0069CB39",
     "    ecx = MEM32(0xABECBC);",
     "    { extern void host_balle_touche(void); host_balle_touche(); } /* (ajout) */"
     " ecx = MEM32(0xABECBC);"),
    ("sub_0069BE60", "loc_0069CD06",
     "    edx = MEM32(0xABECBC);",
     "    { extern void host_balle_touche(void); host_balle_touche(); } /* (ajout) */"
     " edx = MEM32(0xABECBC);"),
    ("sub_004493D0", None,
     "    uint32_t _fa = 0, _fb = 0;",
     "    uint32_t _fa = 0, _fb = 0; extern volatile double g_pes5_largeur; /* (ajout) */"),
    ("sub_004493D0", "loc_004493D0",
     "    fp_push((double)SMEM32(0x238136C)); /* fild */",
     "    fp_push((double)SMEM32(0x238136C) * g_pes5_largeur); /* fild, (corrigé) largeur de vue 16/9 */"),
    ("sub_0091E870", "loc_0091ECD5",
     "    POP32(esp, edi);",
     "    { extern volatile double g_pes5_largeur; float _k = (float)(1.0 / g_pes5_largeur); MEMF(0x23815B0) *= _k;"
     " MEMF(0x23815C0) *= _k; MEMF(0x23815D0) *= _k; MEMF(0x23815E0) *= _k; } /* (ajout) largeur de vue 16/9 */"
     " POP32(esp, edi);"),
    # Format 16/9 : bords gauche et droit du repère du joueur dirigé et de son étiquette.
    ("sub_004AE790", None,
     "    uint32_t _fa = 0, _fb = 0;",
     "    uint32_t _fa = 0, _fb = 0; extern volatile double g_pes5_largeur; /* (ajout) */"),
    bord("sub_004AE790", "loc_004AE928", compare("0x9BA710"), "MEMF(0x9BA710)", BORD),
    bord("sub_004AE790", "loc_004AE939", "    MEM32(esp + 0x14) = 0x436C0000;",
         "MEM32(esp + 0x14) = 0x436C0000", f"MEMF(esp + 0x14) = {BORD}"),
    bord("sub_004AE790", "loc_004AE948", compare("0x9BA714"), "MEMF(0x9BA714)", f"-{BORD}"),
    bord("sub_004AE790", "loc_004AE959", "    MEM32(esp + 0x14) = 0xC36C0000u;",
         "MEM32(esp + 0x14) = 0xC36C0000u", f"MEMF(esp + 0x14) = -{BORD}"),
    ("sub_004AD9A0", None,
     "    uint32_t _fa = 0, _fb = 0;",
     "    uint32_t _fa = 0, _fb = 0; extern volatile double g_pes5_largeur; /* (ajout) */"),
    bord("sub_004AD9A0", "loc_004AD9A0", compare("0x9BA714"), "MEMF(0x9BA714)", f"-{BORD}"),
    bord("sub_004AD9A0", "loc_004ADA0E",
         "    fp_top() = RECOMP_FP_PC(fp_top() + MEMF(0x9BA710)); /* fadd dword ptr [0x9ba710] */",
         "MEMF(0x9BA710)", BORD),
    bord("sub_004AD9A0", "loc_004ADA1C", compare("0x9BA710"), "MEMF(0x9BA710)", BORD),
    bord("sub_004AD9A0", "loc_004ADA2D", "    fp_push(MEMF(0x9BA710)); /* fld float */", "MEMF(0x9BA710)", BORD),
    # Format 16/9 : texte défilant du bas des menus, découpé au bord de l'image 4/3.
    ("sub_006806E0", "loc_006806F0",
     "    ecx = MEM32(eax + 4);",
     "    ecx = MEM32(eax + 4); { extern volatile uint32_t g_pes5_decoupe;"
     " g_pes5_decoupe = ecx != 0 && (ecx == MEM32(0x22EE5FCu) || ecx == MEM32(0x22EE608u)); } /* (ajout) */"),
    ("sub_006806E0", "loc_006806FD",
     "    eax = MEM32(edi);",
     "    { extern volatile uint32_t g_pes5_decoupe; g_pes5_decoupe = 0; } /* (ajout) */ eax = MEM32(edi);"),
]

if __name__ == "__main__":
    sys.exit(apply(pathlib.Path(sys.argv[1]), PATCHES))
