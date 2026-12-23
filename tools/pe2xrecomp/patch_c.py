"""
Corrections ciblées du C traduit (work/pes5/c/split), appliquées après chaque traduction.

Usage :
    python -I tools/pe2xrecomp/patch_c.py work/pes5/c/split

Chaque correction remplace une ligne exacte, à l'intérieur d'une étiquette précise (ou du
début de la fonction, avant sa première étiquette) : si le texte attendu n'est pas trouvé
(traducteur modifié…), le script s'arrête au lieu de compiler un jeu différent sans le
dire. Une correction déjà appliquée est reconnue.

Corrections :

1. Rythme des images (sub_00410930, appelée juste avant chaque Present).
   Le jeu compte des tranches de 1/60 s (QueryPerformanceCounter, ou timeGetTime). Avant
   d'afficher une image, il avance son heure cible d'une tranche, puis attend qu'elle arrive.
   Il retient le nombre de tranches écoulées (0xE953CC) : la boucle du jeu (sub_00401BB0)
   saute alors l'affichage d'autant d'images moins une (deux au plus), pour que le match
   garde sa vitesse normale même quand l'appareil est trop lent.
   - En mode « automatique » ([esp+0x24] = 0, menus), une image trop longue fait recaler
     l'heure cible sur l'heure actuelle (0x410AFB), sans attendre.
   - En mode « strict » ([esp+0x24] = 1, matchs), il ajoute des tranches jusqu'à en trouver
     une dans le futur, puis l'attend : une image de 40 ms dure 50 ms. Sur la Vita, cette
     attente coûtait 7 à 10 ms par image affichée, et plafonnait le match à 20 images/s.
   Correction : en mode strict, une fois les tranches demandées passées sans attente (en
   retard), le jeu compte encore les tranches déjà écoulées, mais n'attend plus la suivante :
   l'heure cible reste sur la dernière tranche passée (le retard de moins d'une tranche est
   gardé pour l'image suivante). Le nombre de tranches est donc exact, et le saut d'images
   du jeu garde la vitesse du match. Quand le jeu est en avance (PC), rien ne change.
   (Une première version recalait l'heure cible comme le mode automatique : le jeu affichait
   alors toutes les images, mais le match ralentissait d'autant.)

2. Compteur de tours de la boucle du jeu (sub_00401BB0, un tour = un pas du match, affiché
   ou non) : g_pes5_tours, défini dans runtime/common/host_runtime.c, sert à mesurer la
   vitesse réelle du match (60 tours/s = vitesse normale).

3. Format 16/9 : élargit le test « hors champ » du jeu de g_pes5_largeur (1 en 4:3, défini dans
   runtime/common/host_runtime.c), pour que les objets des côtés ajoutés soient dessinés.
   - sub_00425B10 calcule à chaque image les plans de vue à partir de la largeur (0xE97CFC),
     la hauteur et la focale : test par sphère (sub_00425CC0) ;
   - sub_0042DCA0 calcule les matrices de la caméra ; 0xE97EC0 (vue x projection) ne sert
     qu'au test par boîte (sub_00426D50) : sa colonne x est divisée par g_pes5_largeur.
   - sub_009B53C0 bloque au bord de l'écran le repère du joueur dirigé (numéro et flèche) quand
     le joueur sort de l'image ; sub_009B4490 y garde son étiquette. Le bord est la moitié de la
     largeur logique (0x3B796C4, 512), élargie elle aussi.
   - sub_0059E620 dessine la file des objets texte : g_pes5_decoupe signale à la couche Direct3D
     les deux objets du texte défilant du bas des menus (sub_00461D50, pointeurs en 0xF7C15C et
     0xF7C168), qu'elle découpe au bord de l'image 4/3 comme à l'origine.
   L'image elle-même est élargie par la couche Direct3D (host_port_d3d8_dev.c).

4. Drapeau Z lu dans un registre déjà réécrit (Ligue des Masters : formation inaccessible, même
   équipe des deux côtés du match).
   Pour le reste signé d'une division par 2, le compilateur du jeu écrit
   « and r, 0x80000001 ; jns 1f ; dec r ; or r, -2 ; inc r ; 1: », charge ensuite une autre
   valeur dans r (mov, movzx ou cdq, qui ne touchent pas aux drapeaux), puis saute selon le
   drapeau Z du reste. À cette jonction, xboxrecomp teste r lui-même (« __zf_from_dest »), donc
   la nouvelle valeur. Les deux chemins (and, inc) gardent déjà le reste dans _fa : le saut le
   lit là. Six sauts ont cette forme dans tout le C traduit (tools/pe2xrecomp/cherche_zf_jonction.py).
   sub_009EAA40 donne l'équipe à domicile ou à l'extérieur d'un match du calendrier : elle
   rendait toujours celle à domicile. La Ligue des Masters ne trouvait donc jamais le match du
   joueur, mettait deux fois la même équipe dans le match et n'y donnait de manette à personne.
"""
import pathlib
import re
import sys

# Tranche suivante dans le futur, alors que le jeu est en retard (mode strict, tranches
# demandées déjà passées) : condition commune aux deux horloges.
LATE = "MEM32(esp + 0x24) != 0 && (int32_t)MEM32(esp + 0x14) >= (int32_t)MEM32(esp + 0x1C)"


def zf_reste(func, label, reg, op, cible, desc):
    """Correction 4 : le saut lit le drapeau Z du reste dans _fa, pas le registre réécrit."""
    return (func, label,
            f"    if (({reg} {op} 0)) goto {cible}; /* {desc} */",
            f"    if ((_fa {op} 0)) goto {cible}; /* {desc}, (corrigé) Z du reste, pas {reg} réécrit */")

PATCHES = [
    # (fonction, étiquette ou None pour le début de la fonction, ligne d'origine, ligne corrigée)
    ("sub_00410930", None,
     "    int _cf = 0; /* carry flag */",
     "    int _cf = 0; /* carry flag */"
     " uint32_t _sv_t0 = 0, _sv_t1 = 0, _sv_r0 = 0, _sv_r1 = 0; /* (corrigé) heure cible avant la tranche essayée */"),
    # Horloge QueryPerformanceCounter : heure cible [esp+0x28..0x2C], reste de la division esi:ebx.
    ("sub_00410930", "loc_00410A00",
     "    eax = MEM32(0xE953F0);",
     "    _sv_t0 = MEM32(esp + 0x28); _sv_t1 = MEM32(esp + 0x2C); _sv_r0 = esi; _sv_r1 = ebx; /* (corrigé) */"
     " eax = MEM32(0xE953F0);"),
    ("sub_00410930", "loc_00410A58",
     "    edx = MEM32(esp + 0x18);",
     f"    if ({LATE}) {{ MEM32(esp + 0x28) = _sv_t0; MEM32(esp + 0x2C) = _sv_t1; esi = _sv_r0; ebx = _sv_r1;"
     " goto loc_00410B06; } /* (corrigé) en retard : tranches passées comptées, sans attendre la suivante */"
     " edx = MEM32(esp + 0x18);"),
    # Horloge timeGetTime : heure cible esi, reste edi.
    ("sub_00410930", "loc_00410B5F",
     "    edi = edi + 0x3E8;",
     "    _sv_r0 = esi; _sv_t0 = edi; /* (corrigé) */ edi = edi + 0x3E8;"),
    ("sub_00410930", "loc_00410B7A",
     "    edx = MEM32(esp + 0x18);",
     f"    if ({LATE}) {{ esi = _sv_r0; edi = _sv_t0; goto loc_00410BC6; }}"
     " /* (corrigé) en retard : tranches passées comptées, sans attendre la suivante */"
     " edx = MEM32(esp + 0x18);"),
    ("sub_00401BB0", "loc_00401D2F",
     "    PUSH32(esp, 0x00401D42u); RECOMP_ABI_CALL(0x00431D90u, sub_00431D90); /* call 0x00431D90 */",
     "    { extern volatile uint32_t g_pes5_tours; g_pes5_tours++; } /* (ajout) tours de la boucle du jeu */"
     " PUSH32(esp, 0x00401D42u); RECOMP_ABI_CALL(0x00431D90u, sub_00431D90); /* call 0x00431D90 */"),
    # Format 16/9 : test « hors champ » élargi.
    ("sub_00425B10", None,
     "    uint32_t _fa = 0, _fb = 0;",
     "    uint32_t _fa = 0, _fb = 0; extern volatile double g_pes5_largeur; /* (ajout) */"),
    ("sub_00425B10", "loc_00425B10",
     "    fp_push((double)SMEM32(0xE97CFC)); /* fild */",
     "    fp_push((double)SMEM32(0xE97CFC) * g_pes5_largeur); /* fild, (corrigé) largeur de vue 16/9 */"),
    ("sub_0042DCA0", "loc_0042E0C6",
     "    POP32(esp, edi);",
     "    { extern volatile double g_pes5_largeur; float _k = (float)(1.0 / g_pes5_largeur); MEMF(0xE97EC0) *= _k;"
     " MEMF(0xE97ED0) *= _k; MEMF(0xE97EE0) *= _k; MEMF(0xE97EF0) *= _k; } /* (ajout) largeur de vue 16/9 */"
     " POP32(esp, edi);"),
    # Format 16/9 : bords gauche et droit du repère du joueur dirigé et de son étiquette.
    ("sub_009B53C0", "loc_009B55AC",
     "    ecx = (uint32_t)(int32_t)SMEM16(0x3B796C4);",
     "    { extern volatile double g_pes5_largeur;"
     " ecx = (uint32_t)(int32_t)(SMEM16(0x3B796C4) * g_pes5_largeur + 0.5); } /* (corrigé) bords en 16/9 */"),
    ("sub_009B4490", "loc_009B4490",
     "    eax = (uint32_t)(int32_t)SMEM16(0x3B796C4);",
     "    { extern volatile double g_pes5_largeur;"
     " eax = (uint32_t)(int32_t)(SMEM16(0x3B796C4) * g_pes5_largeur + 0.5); } /* (corrigé) bords en 16/9 */"),
    # Format 16/9 : texte défilant du bas des menus, découpé au bord de l'image 4/3.
    ("sub_0059E620", "loc_0059E6BB",
     "    ecx = MEM32(ebp + 4);",
     "    ecx = MEM32(ebp + 4); { extern volatile uint32_t g_pes5_decoupe;"
     " g_pes5_decoupe = ecx != 0 && (ecx == MEM32(0xF7C15Cu) || ecx == MEM32(0xF7C168u)); } /* (ajout) */"),
    ("sub_0059E620", "loc_0059E6C2",
     "    edx = MEM32(ebp + 0x18);",
     "    { extern volatile uint32_t g_pes5_decoupe; g_pes5_decoupe = 0; } /* (ajout) */ edx = MEM32(ebp + 0x18);"),
    # Drapeau Z du reste signé par 2, relu après un mov, movzx ou cdq dans le même registre.
    zf_reste("sub_00586BA0", "loc_00586BDE", "eax", "==", "loc_00586C17", "je: equal / zero"),
    zf_reste("sub_00586BA0", "loc_00586D8F", "eax", "==", "loc_00586E2A", "je: equal / zero"),
    zf_reste("sub_00586BA0", "loc_00586EF2", "eax", "==", "loc_00586FA0", "je: equal / zero"),
    zf_reste("sub_00684690", "loc_006847AE", "edx", "!=", "loc_006847C6", "jne: not equal / not zero"),
    zf_reste("sub_00852260", "loc_00852304", "edx", "!=", "loc_0085230D", "jne: not equal / not zero"),
    zf_reste("sub_009EAA40", "loc_009EAB50", "eax", "!=", "loc_009EAB6F", "jne: not equal / not zero"),
]

LABEL = re.compile(r"^loc_[0-9A-F]{8}: ;$")


def apply(split_dir: pathlib.Path, patches=PATCHES) -> int:
    files = sorted(split_dir.glob("part_*.c"))
    cache = {}
    done = 0
    for func, label, old, new in patches:
        target = None
        for f in files:
            text = cache.get(f) or f.read_text(encoding="utf-8")
            if re.search(rf"^void {func}\(void\)$", text, re.M):
                target, src = f, text
                break
        if target is None:
            sys.exit(f"correction impossible : {func} introuvable")
        lines = src.split("\n")
        where = label or "début"
        try:
            start = lines.index(f"void {func}(void)")
            if label:
                lab = lines.index(f"{label}: ;", start)
                end = lab + 1
            else:
                lab = end = start + 1
        except ValueError:
            sys.exit(f"correction impossible : {func} / {where} introuvable")
        while end < len(lines) and not LABEL.match(lines[end]) and lines[end] != "}":
            end += 1
        block = lines[lab:end]
        if new in block:
            print(f"  {func} {where} : déjà corrigé")
            cache[target] = src
            continue
        if block.count(old) != 1:
            sys.exit(f"correction impossible : ligne attendue absente dans {func} {where}")
        lines[lab + block.index(old)] = new
        cache[target] = "\n".join(lines)
        print(f"  {func} {where} : corrigé ({target.name})")
        done += 1
    for f, text in cache.items():
        if text != f.read_text(encoding="utf-8"):
            f.write_text(text, encoding="utf-8", newline="\n")
    print(f"{done} correction(s) appliquée(s)")
    return 0


if __name__ == "__main__":
    sys.exit(apply(pathlib.Path(sys.argv[1])))
