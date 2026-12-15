"""
Cherche, dans le C traduit, les sauts qui testent un registre directement (« if ((r != 0)) »)
alors que ce registre a été réécrit depuis l'instruction qui a fixé les drapeaux.

Usage :
    python -I -X utf8 tools/pe2xrecomp/cherche_zf_jonction.py work/pes5/c/split

À une jonction dont les arrivées fixent le drapeau Z sur le même registre par des opérations
différentes (« and r » d'un côté, « inc r » de l'autre), xboxrecomp teste le registre lui-même
(« __zf_from_dest »). Si une instruction qui ne touche pas aux drapeaux (mov, movzx, cdq…) réécrit
ce registre entre la jonction et le saut, le saut lit la nouvelle valeur au lieu du drapeau.
Voir la correction 4 de patch_c.py.

Pour chaque saut de cette forme, le script remonte le C jusqu'à la dernière écriture de _fa (le
drapeau gardé par l'instruction qui l'a fixé), sur le chemin qui tombe dans le bloc et sur ceux
qui y sautent, et signale toute écriture du registre rencontrée en route. Code de sortie 1 s'il
en reste.
"""
import pathlib
import re
import sys

SAUT = re.compile(r'if \(\((\w+) (!=|==) 0\)\) goto (loc_[0-9A-F]+); /\* (j\w+)')
ETIQUETTE = re.compile(r'^(loc_[0-9A-F]{8}): ;')
DRAPEAU = re.compile(r'\b_fa = ')
TEMPORAIRES = {'_fa', '_fb', '_fas', '_fbs', '_flags', '_cf'}


def ecrit(ligne, reg):
    r = re.escape(reg)
    motifs = (rf'(?<![\w.>])\b{r}\s*(=(?!=)|\+=|-=|\*=|/=|&=|\|=|\^=|<<=|>>=)',
              rf'\bSET_(LO8|HI8|LO16)\({r},', rf'\bPOP32\([^,]+,\s*{r}\)',
              rf'\b{r}(\+\+|--)', rf'(\+\+|--){r}\b')
    return any(re.search(m, ligne) for m in motifs)


def remonter(lignes, k, reg):
    """Remonte depuis la ligne k jusqu'à une écriture de _fa : écritures de reg, étiquettes."""
    ecritures, etiquettes = [], []
    for j in range(k - 1, -1, -1):
        ligne = lignes[j]
        if ligne.startswith('void sub_'):
            break
        m = ETIQUETTE.match(ligne)
        if m:
            etiquettes.append(m.group(1))
        if DRAPEAU.search(ligne):
            break
        if ecrit(ligne, reg):
            ecritures.append(ligne.strip())
    return ecritures, etiquettes


def main(dossier):
    examines, defauts = 0, 0
    for f in sorted(pathlib.Path(dossier).glob('part_*.c')):
        lignes = f.read_text(encoding='utf-8').split('\n')
        debut = 0
        for k, ligne in enumerate(lignes):
            if ligne.startswith('void sub_') and ligne.endswith('(void)'):
                debut = k
            m = SAUT.search(ligne)
            if not m or m.group(1) in TEMPORAIRES:
                continue
            examines += 1
            reg = m.group(1)
            ecritures, etiquettes = remonter(lignes, k, reg)
            fin = next((i for i in range(k, len(lignes)) if lignes[i] == '}'), len(lignes))
            for etiquette in etiquettes:
                for i in range(debut, fin):
                    if f'goto {etiquette};' in lignes[i]:
                        ecritures += remonter(lignes, i + 1, reg)[0]
            if ecritures:
                defauts += 1
                print(f'{f.name}:{k + 1} {lignes[debut][5:17]} {m.group(4)} sur {reg}, réécrit par : '
                      f'{ecritures[0][:70]}')
    print(f'{examines} sauts sur un registre examinés, {defauts} à corriger')
    return 1 if defauts else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1]))
