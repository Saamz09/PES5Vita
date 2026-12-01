# Environnement de développement PS Vita (VitaSDK, vitaGL, outils)

Environnement VitaSDK + vitaGL natif Windows, utilisé depuis **Git Bash**. Pas besoin de WSL ni de MSYS2, et rien n'est installé en dehors de ce dossier.

## Contenu

| Dossier | Contenu |
|---|---|
| `vitasdk/` | VitaSDK série 2026.08 (GCC 15.2, newlib, vita-headers), géré par `vdpm` |
| `tools/bin/make.exe` | GNU make 4.4.1 (paquet officiel MSYS2), sous licence GPL version 3 ou ultérieure ; sources : voir « Logiciels tiers » plus bas |
| `tools/venv/` | cmake 4.4.5, ninja 1.13, pefile, capstone et Zig 0.17.1 (compilateur C Windows 32 bits), installés avec pip |
| `tools/src/vitaGL/` | sources de vitaGL, pour le recompiler avec d'autres options |
| `tools/scripts/` | `inspect_pe.py` (analyse d'un exe Windows, voir plus bas) et script d'installation de VitaSDK adapté à cette machine |
| `projects/hello_vitagl/` | projet test (CMake) : un triangle vitaGL qui tourne, START pour quitter |
| `tools/research/` | dépôts tiers clonés (repentogxm, xboxrecomp) ; la chaîne de traduction utilise xboxrecomp (voir « Suivi de version ») |
| `tools/pe2xrecomp/` | adaptateur exe PC pour xboxrecomp (`run_disasm.py`, `run_recomp.py`, `split_c.py`), passes sur le C traduit (`patch_c.py`, `x87_regs.py`, `regs_locaux.py`, `prof_marks.py`), test différentiel (`test_x87_regs.py`) ; chaîne complète : `rebuild_all.sh` |
| `runtime/common/` | cœur commun au PC et à la Vita : registres, répartition, tas, son (DirectSound, DirectMusic, synthétiseur DLS), fonctions natives |
| `runtime/port/` | couche Windows portable : fichiers, threads, fenêtre, Direct3D 8 sur OpenGL/vitaGL, DirectInput (voir `docs/portage-vita.md`) |
| `runtime/vita/` | couche PS Vita (`build_vita.sh`), profileur, son et manette de la Vita |
| `runtime/pc/` | runtime hôte Windows 32 bits pour le code traduit de PES5 (voir `docs/runtime-pc.md`) |
| `work/` | sorties d'analyse, C traduit et `pes5_pc.exe` (dérivés du jeu, exclus de git) |
| `docs/runtime-pc.md` | runtime PC : construction, fonctionnement, jalons |
| `construire.sh` | **construit PES 5 pour la Vita en une commande** à partir de son propre `game/PES5.exe` : environnement, traduction, paquet (voir `docs/installation.md`) |
| `docs/installation.md` | **installer PES 5 sur la Vita à partir de sa propre copie du jeu** : environnement, traduction, paquet, données, commandes |
| `docs/portage-vita.md` | portage Vita : mesures, plan et étapes |
| `docs/adaptation-xboxrecomp.md` | adaptation de xboxrecomp et résultats sur PES5 |
| `docs/PES5.md` | analyse de PES 5 et feuille de route |
| `docs/etude-recompilateurs.md` | étude de repentogxm et xboxrecomp pour PES 5 |
| `env.sh` | variables d'environnement à charger dans chaque terminal |
| `lancer_pes5_pc.cmd` | lance PES5 traduit sur PC (double-clic) ; journal dans `work/pes5/session.log`, F11 = capture |

Paquets VitaSDK installés en plus du cœur : `vitaGL`, `vitaShaRK`, `libmathneon`, `SceShaccCgExt`, `taihen`, `sdl2_vitagl` (SDL2 avec rendu vitaGL, utile pour les ports PC).

## Suivi de version

Le dossier est un dépôt git (branche `main`, depuis le 25 novembre 2026). Il est publié sur GitHub depuis le 1er décembre 2026 : https://github.com/Saamz09/PES5Vita (dépôt distant `origin`), d'abord en privé, puis en public le même jour.
- **Versionnés** : le traducteur et ses passes (`tools/pe2xrecomp/`), les runtimes (`runtime/`), la documentation (`docs/`), les scripts et l'environnement (`env.sh`, `tools/scripts/`, `tools/bin/make.exe`).
- **Jamais versionnés** (`.gitignore`) : les fichiers du jeu (`game/`, `*.afs`), propriété de Konami ; le code traduit et les sorties de travail (`work/`), dérivés du jeu ; le VitaSDK et les outils réinstallables (`vitasdk/`, `tools/venv/`, `tools/src/`, `tools/research/`) ; les sorties de compilation.
- **xboxrecomp**, utilisé par la chaîne de traduction, n'est pas versionné ici. Il s'agit de la version publiée v0.17.0, sans modification locale : `git clone https://github.com/sp00nznet/xboxrecomp tools/research/xboxrecomp`, puis `git -C tools/research/xboxrecomp checkout 343b6d8`.
- **Fins de ligne** : `.gitattributes` impose LF, quel que soit le réglage `core.autocrlf` de la machine. Les scripts bash ne supportent pas les CRLF.
- Auteur des commits (réglage propre à ce dépôt) : `svmue <svmue@localhost>`.

## Logiciels tiers

`tools/bin/make.exe` est GNU make 4.4.1, compilé par MSYS2 et distribué ici sans modification, sous licence GPL version 3 ou ultérieure (https://www.gnu.org/licenses/gpl-3.0.html). Ses sources :
- GNU make 4.4.1 : https://ftp.gnu.org/gnu/make/make-4.4.1.tar.gz ;
- la recette de compilation et les correctifs de MSYS2 : https://github.com/msys2/MSYS2-packages/tree/master/make ;
- les archives des sources des paquets MSYS2 : https://repo.msys2.org/msys/sources/.

Il a besoin de `msys-2.0.dll`, qui n'est pas fourni ici : elle vient de Git for Windows.

Aucun autre logiciel tiers n'est inclus. Le VitaSDK, vitaGL, xboxrecomp et les paquets Python sont téléchargés depuis leurs sources officielles par `construire.sh`, ou à la main selon `docs/installation.md`.

## Utilisation

Dans chaque nouveau terminal **Git Bash** (pas PowerShell : `make.exe` a besoin de `msys-2.0.dll`, qui vient de Git) :

```bash
source /c/Gxming/PS2VITA/env.sh
```

Compiler le projet test :

```bash
cd /c/Gxming/PS2VITA/projects/hello_vitagl
cmake -S . -B build -G Ninja
cmake --build build
```

Résultat : `build/hello_vitagl.vpk`, à installer sur la Vita avec VitaShell.

Installer un paquet VitaSDK. Sans la variable `VDPM_NONINTERACTIVE`, pacman attend une confirmation qui n'arrive jamais hors terminal interactif :

```bash
VDPM_NONINTERACTIVE=1 vdpm install <paquet>
```

```bash
vdpm search <terme>
```

Recompiler vitaGL avec d'autres options (la liste complète est dans `tools/src/vitaGL/Makefile`). `make install` remplace la version du paquet :

```bash
cd /c/Gxming/PS2VITA/tools/src/vitaGL && git pull && make -j8 NO_DEBUG=1 && make install
```

## Analyser un exe Windows (PES5.exe)

`inspect_pe` lit l'exe sans le modifier. Il affiche :
- la version, le compilateur et le SHA-256 du fichier ;
- les sections et leur entropie ;
- les indices de protection ou de compression (SecuROM, SafeDisc, StarForce, UPX…) ;
- les DLL importées, classées par rôle (graphismes, son, entrées…) ;
- des statistiques sur le code x86 (volume, x87, SSE, appels indirects) ;
- ce que tout cela implique pour un port Vita.

Pour le lancer :

```bash
inspect_pe "/c/chemin/vers/PES5.exe"
```

Pour garder aussi le rapport complet en JSON :

```bash
inspect_pe "/c/chemin/vers/PES5.exe" --json pes5-rapport.json
```

D'autres options : `--all-imports` liste toutes les fonctions importées, et `--no-disasm` saute l'analyse du code. L'analyse complète d'un exe de 6 Mo prend environ 3 secondes.

## Particularités de cette machine

1. **Avast analyse le HTTPS.** Il re-signe les certificats avec sa propre autorité, que Windows accepte mais pas le pacman embarqué dans VitaSDK. Pour contourner ça, `vitasdk/etc/pacman.conf` contient sous `[options]` :
   ```
   XferCommand = C:/Windows/System32/curl.exe --silent --show-error -L -C - -f -o %o %u
   ```
   Le `curl.exe` de Windows utilise le magasin de certificats Windows. Les paquets restent vérifiés par pacman avec les sommes de contrôle de la base signée. Si un `vdpm refresh` réécrit ce fichier et que les téléchargements échouent avec `unable to get local issuer certificate`, il suffit de remettre cette ligne.
2. **Réinstaller VitaSDK.** Le script officiel ne marche pas tel quel ici. `tools/scripts/bootstrap-vitasdk-windows.sh` est le script officiel avec deux corrections : `tar --force-local`, et la ligne `XferCommand` ci-dessus. Le mode d'emploi est en tête du fichier.
3. **GCC 15 est plus strict.** Une fonction appelée sans déclaration est désormais une erreur. Du vieux code homebrew peut donc échouer, par exemple avec `memcpy` sans `#include <string.h>` (c'est le cas de l'exemple `rotating_cube` de vitaGL). Il faut ajouter l'include manquant, ou en dernier recours compiler avec `-fpermissive`.

## Côté Vita

- Une console sous HENkaku/Ensō avec VitaShell, pour installer les `.vpk`.
- **`libshacccg.suprx`** : vitaGL compile ses shaders sur la console et a besoin de ce module. Il s'extrait avec ShaRKF00D (https://github.com/OsirizX/ShaRKF00D).
- **kubridge** : nécessaire pour les ports par recompilation qui chargent le code à une adresse fixe (c'est le cas de repentogxm).
- Pour tester sans console : l'émulateur Vita3K (https://vita3k.org).
