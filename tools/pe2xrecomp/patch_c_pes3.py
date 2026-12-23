"""
Corrections ciblées du C traduit de PES3 (même principe et mêmes règles que patch_c.py).

Usage :
    python -I tools/pe2xrecomp/patch_c_pes3.py work/pes3/c/split

1. Rythme des images (sub_00428AE0) : la même fonction que sub_00410930 de PES5, à d'autres
   adresses. En mode « strict » et en retard, les tranches de 1/60 s déjà écoulées sont comptées,
   mais la suivante n'est plus attendue (explication complète : correction 1 de patch_c.py).
2. Compteur de tours de la boucle du jeu (sub_00402150), pour mesurer la vitesse du match.
3. Format 16/9 : test « hors champ » élargi de g_pes5_largeur, comme la correction 3 de patch_c.py :
   plans de vue calculés à partir de la largeur (0xCC793C, sub_00416BE0) et colonne x de la matrice
   du test par boîte (0xCC7B80, sub_004259C0).
4. Saut d'images (sub_00402150) : PES 3 ne saute des images pour garder la vitesse du match qu'en
   qualité « Low » (option.dat, 0xCC7EFA = 0) ; en Medium et High, un appareil trop lent ralentit le
   match. Et il tolère une image en retard quand les deux précédentes étaient à l'heure (0xACCA2C) :
   avec la correction 1, qui compte les tranches exactement, tous les retards tombaient dans ce cas.
   Le saut est maintenant permis dans les trois qualités, dès la première image en retard.
5. Noms sur les maillots (sub_00843DB0, sub_00844120) : les boucles qui tournent chaque lettre et
   rangent l'image en 16 couleurs passent par une version écrite à la main (host_native.c). Elles
   faisaient 40 % du calcul des arrêts de 0,7 s du match sur la Vita.
"""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from patch_c import LATE, apply  # noqa: E402

TARD = "/* (corrigé) en retard : tranches passées comptées, sans attendre la suivante */"
PATCHES = [
    ("sub_00428AE0", None,
     "    int _cf = 0; /* carry flag */",
     "    int _cf = 0; /* carry flag */"
     " uint32_t _sv_t0 = 0, _sv_t1 = 0, _sv_r0 = 0, _sv_r1 = 0; /* (corrigé) heure cible avant la tranche essayée */"),
    # Horloge QueryPerformanceCounter : heure cible [esp+0x28..0x2C], reste de la division esi:ebx.
    ("sub_00428AE0", "loc_00428BB1",
     "    eax = MEM32(0xCC7E90);",
     "    _sv_t0 = MEM32(esp + 0x28); _sv_t1 = MEM32(esp + 0x2C); _sv_r0 = esi; _sv_r1 = ebx; /* (corrigé) */"
     " eax = MEM32(0xCC7E90);"),
    ("sub_00428AE0", "loc_00428C09",
     "    edx = MEM32(esp + 0x18);",
     f"    if ({LATE}) {{ MEM32(esp + 0x28) = _sv_t0; MEM32(esp + 0x2C) = _sv_t1; esi = _sv_r0; ebx = _sv_r1;"
     f" goto loc_00428CB7; }} {TARD} edx = MEM32(esp + 0x18);"),
    # Horloge timeGetTime : heure cible esi, reste edi.
    ("sub_00428AE0", "loc_00428D10",
     "    edi = edi + 0x3E8;",
     "    _sv_r0 = esi; _sv_t0 = edi; /* (corrigé) */ edi = edi + 0x3E8;"),
    ("sub_00428AE0", "loc_00428D2B",
     "    edx = MEM32(esp + 0x18);",
     f"    if ({LATE}) {{ esi = _sv_r0; edi = _sv_t0; goto loc_00428D77; }} {TARD} edx = MEM32(esp + 0x18);"),
    ("sub_00402150", "loc_004022B9",
     "    PUSH32(esp, 0x004022CCu); RECOMP_ABI_CALL(0x0042B040u, sub_0042B040); /* call 0x0042B040 */",
     "    { extern volatile uint32_t g_pes5_tours; g_pes5_tours++; } /* (ajout) tours de la boucle du jeu */"
     " PUSH32(esp, 0x004022CCu); RECOMP_ABI_CALL(0x0042B040u, sub_0042B040); /* call 0x0042B040 */"),
    ("sub_00402150", "loc_004022E8",
     "    if (CMP_NE(_fa, _fb)) goto loc_004023B7; /* jne: not equal / not zero */",
     "    /* (corrigé) saut d'images permis dans les trois qualités, pas seulement en Low */"),
    ("sub_00402150", "loc_00402362",
     "    if (CMP_NE(_fa, _fb)) goto loc_00402381; /* jne: not equal / not zero */",
     "    goto loc_00402381; /* (corrigé) pas de retard toléré : le pas de jeu serait perdu */"),
    # Noms sur les maillots : boucles remplacées par host_native.c.
    ("sub_00843DB0", "loc_00843EDB",
     "    goto loc_00843EE0;",
     "    { extern int host_nom_lettre(uint32_t, uint32_t); if (host_nom_lettre(esp, ebp)) goto loc_00844119; }"
     " goto loc_00843EE0; /* (ajout) */"),
    ("sub_00843DB0", "loc_00844119",
     "    POP32(esp, edi);",
     "    { extern void host_noms_fin(void); host_noms_fin(); } POP32(esp, edi); /* (ajout) */"),
    ("sub_00844120", "loc_0084417B",
     "    MEM32(esp + 0x14) = ebp;",
     "    MEM32(esp + 0x14) = ebp;"
     " { extern int host_nom_texture(uint32_t); if (host_nom_texture(esp)) goto loc_0084423E; } /* (ajout) */"),
    ("sub_00844120", "loc_0084423E",
     "    POP32(esp, ebp);",
     "    { extern void host_noms_fin(void); host_noms_fin(); } POP32(esp, ebp); /* (ajout) */"),
    # Format 16/9 : test « hors champ » élargi.
    ("sub_00416BE0", None,
     "    uint32_t _fa = 0, _fb = 0;",
     "    uint32_t _fa = 0, _fb = 0; extern volatile double g_pes5_largeur; /* (ajout) */"),
    ("sub_00416BE0", "loc_00416BE0",
     "    fp_push((double)SMEM32(0xCC793C)); /* fild */",
     "    fp_push((double)SMEM32(0xCC793C) * g_pes5_largeur); /* fild, (corrigé) largeur de vue 16/9 */"),
    ("sub_004259C0", "loc_00425DBB",
     "    POP32(esp, edi);",
     "    { extern volatile double g_pes5_largeur; float _k = (float)(1.0 / g_pes5_largeur); MEMF(0xCC7B80) *= _k;"
     " MEMF(0xCC7B90) *= _k; MEMF(0xCC7BA0) *= _k; MEMF(0xCC7BB0) *= _k; } /* (ajout) largeur de vue 16/9 */"
     " POP32(esp, edi);"),
]

if __name__ == "__main__":
    sys.exit(apply(pathlib.Path(sys.argv[1]), PATCHES))
