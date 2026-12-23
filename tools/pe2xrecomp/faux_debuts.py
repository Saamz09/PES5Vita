"""
Débuts de fonction que le désassemblage a placés au milieu d'une instruction.

    python -I -X utf8 tools/pe2xrecomp/faux_debuts.py <functions.json> <exe> [--ecrire <liste.txt>]

Un octet E8 pris pour un « call » dans des données ou au milieu d'une instruction donne une fausse
cible, donc une fausse fonction : la vraie fonction qui la contient est coupée et perd sa fin
(epilogue compris : pile et registres mal rendus, le plantage arrive bien plus tard). Cas trouvé
dans PES3 : 0086123E, au milieu du call de 0086123A.

On suit les chemins d'exécution depuis le début de chaque fonction (sauts et suites, sans dépasser
64 Ko) : un début situé à l'intérieur d'une instruction ainsi atteinte est faux. --ecrire : liste
lue par run_disasm.py (faux_debuts_<jeu>.txt), qui les retire.
"""
import bisect
import json
import sys

import capstone
import pefile


def main():
    fn = json.load(open(sys.argv[1], encoding="utf-8"))
    pe = pefile.PE(sys.argv[2], fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    img = bytes(pe.get_memory_mapped_image())
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    infos = {int(x["start"], 16): x for x in fn}
    debuts = sorted(infos)
    vus, tailles = {}, {}                        # instruction atteinte -> fonction d'origine ; -> taille
    for d in debuts:
        if infos[d]["detection_method"] in ("gap_prologue", "imm_ref_target", "call_target", "jump_table_follower"):
            pile = [d]
            while pile:
                a = pile.pop()
                while a not in vus and 0 <= a - d < 0x10000:
                    ins = next(md.disasm_lite(img[a - base:a - base + 16], a), None)
                    if ins is None:
                        break
                    _, taille, nom, args = ins
                    vus[a], tailles[a] = d, taille
                    if nom.startswith("ret") or nom in ("int3", "hlt"):
                        break
                    if nom.startswith("j"):
                        if args.startswith("0x"):
                            pile.append(int(args, 16))
                        if nom == "jmp":
                            break
                    a += taille
    atteintes = sorted(vus)
    faux = []
    for d in debuts:
        for a in atteintes[max(0, bisect.bisect_left(atteintes, d) - 15):bisect.bisect_left(atteintes, d)]:
            if a < d < a + tailles[a] and vus[a] != d:
                faux.append((d, a, vus[a]))
                break
    # Deux lectures décalées qui se coupent l'une l'autre : la fausse est celle que personne n'appelle,
    # si elle n'est pas alignée ou si l'autre, elle, est appelée (00670010 dans PES3, pris pour une
    # méthode virtuelle, coupait 0066FCF0 : plantage au coup d'envoi). Dans le doute, on la signale
    # sans l'écrire.
    def appelee(a):
        return bool(infos[a]["called_by"]) and infos[a]["detection_method"] == "call_target"
    surs = [f for f in faux if not infos[f[0]]["called_by"] and (f[0] % 16 or appelee(f[2]))]
    for d, a, f in faux:
        x = infos[d]
        print(f'{d:08X} ({x["detection_method"]}, appelants {len(x["called_by"])}) au milieu de {a:08X}, '
              f'fonction {f:08X} ({infos[f]["detection_method"]}){"" if (d, a, f) in surs else "  — douteux"}')
    print(f"{len(faux)} débuts au milieu d'une instruction, {len(surs)} sûrs")
    if "--ecrire" in sys.argv:
        with open(sys.argv[sys.argv.index("--ecrire") + 1], "w", encoding="utf-8", newline="\n") as s:
            s.write("# Faux débuts de fonction (faux_debuts.py) : adresse, instruction coupée, vraie fonction\n")
            s.writelines(f"{d:08X}  # au milieu de {a:08X}, dans {f:08X}\n" for d, a, f in surs)


if __name__ == "__main__":
    main()
