"""
Lance l'étape de désassemblage / recherche de fonctions de xboxrecomp sur un exe PC.

Usage (Git Bash, après `source /c/Gxming/PS2VITA/env.sh`) :
    python -I tools/pe2xrecomp/run_disasm.py game/PES5.exe work/pes5/disasm [-v] [--seeds fichier.txt] [--faux fichier.txt]

--seeds : points d'entrée supplémentaires, une adresse hexadécimale par ligne. Ce sont des
adresses *observées* à l'exécution (work/pes5/seeds_observed.txt, écrit par le runtime) :
xboxrecomp les accepte même au milieu d'une fonction existante, qu'il coupe alors en deux.

--faux : débuts de fonction à refuser, même format (liste produite par faux_debuts.py).

Écrit dans le dossier de sortie : functions.json, labels.json, summary.json
(+ listings), comme `py -m tools.disasm` pour un exe Xbox.
"""
import json
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pe_adapter  # noqa: E402


def lire_adresses(path):
    if not os.path.exists(path):
        return []
    lignes = (l.split("#")[0].strip() for l in open(path, encoding="utf-8"))
    return sorted({int(l, 16) for l in lignes if l})


def refuser(faux):
    """Ces adresses ne sont ni redécodées ni retenues comme débuts de fonction."""
    from tools.disasm.engine import DisasmEngine
    from tools.disasm.functions import FunctionDetector
    probe, ajoute = DisasmEngine.probes_as_function_body, FunctionDetector._add_candidate
    DisasmEngine.probes_as_function_body = lambda self, a, *r, **k: a not in faux and probe(self, a, *r, **k)
    FunctionDetector._add_candidate = lambda self, a, *r, **k: None if a in faux else ajoute(self, a, *r, **k)


def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__)
        return 1
    pe_path, out_dir = sys.argv[1], sys.argv[2]
    verbose = "-v" in sys.argv[3:]
    seeds = []
    if "--seeds" in sys.argv[3:]:
        seeds = lire_adresses(sys.argv[sys.argv.index("--seeds") + 1])
        print(f"Points d'entrée observés : {len(seeds)} ({', '.join(hex(s) for s in seeds[:10])})")
    os.makedirs(out_dir, exist_ok=True)

    an = pe_adapter.install(pe_path)
    with open(os.path.join(out_dir, "pe_analysis.json"), "w", encoding="utf-8") as f:
        json.dump(an, f, indent=1)
    print(f"PE : {len(an['sections'])} sections, {len(an['kernel_imports'])} imports, "
          f"point d'entrée {an['entry_point']}")

    from tools.disasm import config as dcfg
    from tools.disasm.disasm import Disassembler
    if "--faux" in sys.argv[3:]:
        faux = set(lire_adresses(sys.argv[sys.argv.index("--faux") + 1]))
        print(f"Faux débuts refusés : {len(faux)}")
        refuser(faux)

    dcfg.configure_from_xbe(pe_path)
    t0 = time.time()
    ok = Disassembler(
        xbe_path=pe_path,
        analysis_json=None,
        output_dir=out_dir,
        text_only=True,
        stats_only=False,
        verbose=verbose,
        force=True,
        extra_sections=[],
        seed_functions=seeds,
        observed_seeds=set(seeds),
        skip_library_immediates=False,
    ).run()
    print(f"Désassemblage {'terminé' if ok else 'en échec'} en {time.time() - t0:.0f} s -> {out_dir}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
