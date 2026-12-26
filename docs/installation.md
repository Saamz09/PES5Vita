# Installer PES 5 sur PS Vita, à partir de sa propre copie du jeu

Ce projet ne contient **aucun fichier du jeu** et n'en distribuera jamais. Le paquet Vita (`eboot.bin`) contient le code du jeu, traduit en C puis compilé pour la Vita : il est donc, lui aussi, dérivé du jeu. Chacun le reconstruit sur son propre PC, à partir de **sa propre copie** de *Pro Evolution Soccer 5* pour PC, obtenue légitimement.

Durée totale : environ une heure, dont 25 minutes de traduction et de compilation sans intervention.

## 1. Ce qu'il faut

**Le jeu**
- *Pro Evolution Soccer 5* pour PC, **version 1.0.0.1**, installé.
- L'exécutable `PES5.exe` **sans kitserver** : SHA-256 `12d992482e8938d181cc5007de950fa2c9f748124fbde105ff70a396b6fe2d62` (10 174 464 octets). Le traducteur ne connaît que cette version. Un exe modifié par kitserver (qui charge `kitserver\kload.dll`) diffère de quelques octets et ne convient pas : utiliser la fonction « Remove » de kitserver, ou l'exe d'origine.
- Les archives de données du dossier `dat` de l'installation (voir l'étape 6).

**La console**
- Une PS Vita sous HENkaku/Ensō, avec VitaShell.
- Environ 1,5 Go libres sur la carte (français et anglais), plus quelques centaines de Mo pour chaque langue en plus.
- Le module `libshacccg.suprx` de Sony, extrait de la console elle-même avec ShaRKBR33D (ou ShaRKF00D), dans `ur0:data/libshacccg.suprx`. vitaGL en a besoin pour compiler les shaders. Ce module n'est pas fourni ici.

**Le PC** : Windows 64 bits avec :
- Git for Windows, dont le terminal **Git Bash** sert à tout ;
- Python 3.13 ;
- environ 6 Go libres : outils, code traduit et objets compilés.

## La méthode simple : `construire.sh`

1. Installer **Git for Windows** (qui fournit le terminal Git Bash) et **Python** 3.11 ou plus récent depuis python.org (3.13 conseillé).
2. Récupérer ce projet, avec `git clone` ou en archive ZIP, dans un dossier dont le chemin ne contient pas d'espaces.
3. Copier son `PES5.exe` dans le dossier `game/` du projet.
4. Ouvrir Git Bash dans le dossier du projet et lancer :

```bash
bash construire.sh
```

Le script fait tout ce que décrivent les étapes 2 à 5 ci-dessous :
- il vérifie l'exe ;
- il installe, dans le dossier du projet seulement, l'environnement Python, le VitaSDK, vitaGL avec le cache des shaders et le traducteur ;
- il traduit le jeu et construit `work/pes5/vita/pes5.vpk`.

La première fois, il faut compter environ 1 Go de téléchargements et 45 minutes. On peut relancer le script sans risque, car les étapes déjà faites sont sautées. `bash construire.sh --refaire` force une nouvelle traduction et une compilation complète. Ensuite, passer directement à l'étape 6 (installer sur la Vita).

Les étapes 2 à 5 décrivent ce que fait le script : elles servent à le faire à la main, ou à comprendre une erreur. En cas d'échec, le script affiche la fin du journal de l'étape en cause (`work/pes5/construire_*.log`).

## 2. Préparer l'environnement (une fois)

Toutes les commandes se tapent dans **Git Bash**, à la racine du projet.

```bash
# Le projet
git clone https://github.com/Saamz09/PES5Vita PS2VITA && cd PS2VITA

# Le traducteur xboxrecomp, version 0.17.0 (utilisé sans modification)
git clone https://github.com/sp00nznet/xboxrecomp tools/research/xboxrecomp
git -C tools/research/xboxrecomp checkout 343b6d8

# Python : outils de compilation (cmake, ninja), analyse de l'exe, compilateur Zig pour PC
py -3.13 -m venv tools/venv
tools/venv/Scripts/python.exe -m pip install capstone==5.0.9 cmake==4.4.5 ninja==1.13.2 \
    pefile==2024.8.26 pillow==13.0.0 ziglang==0.17.1
```

**Le VitaSDK**, dans `vitasdk/` : suivre le mode d'emploi en tête de `tools/scripts/bootstrap-vitasdk-windows.sh`, puis installer les paquets utilisés par le portage.

```bash
source ./env.sh
VDPM_NONINTERACTIVE=1 vdpm install vitaGL vitaShaRK libmathneon SceShaccCgExt taihen
```

**Recommandé : vitaGL avec le cache des shaders.** Sans lui, chaque lancement recompile les shaders, et le premier affichage d'un match se fige plusieurs secondes.

```bash
git clone https://github.com/Rinnegatamante/vitaGL tools/src/vitaGL
make -C tools/src/vitaGL -j8 NO_DEBUG=1 HAVE_SHADER_CACHE=1 && make -C tools/src/vitaGL install
```

Dans chaque nouveau terminal : `source ./env.sh`.

## 3. Copier l'exécutable du jeu

```bash
mkdir -p game && cp "/c/chemin/vers/Pro Evolution Soccer 5/PES5.exe" game/
sha256sum game/PES5.exe      # doit donner 12d99248…2d62
```

Le contenu du dossier `game/` n'est jamais versionné, à part son `LISEZMOI.txt` (voir `.gitignore`). Si `game/PES5.exe` manque, `construire.sh` cherche un `PES5.exe` de la bonne version à la racine du dossier, dans le dossier au-dessus, dans le dossier d'installation noté par le jeu dans le registre et aux emplacements d'installation habituels. Il le copie alors dans `game/`.

**Facultatif : le fond du LiveArea.** La bulle du jeu reprend l'icône de `PES5.exe`, lue au moment de la construction. Pour le fond, on peut poser dans `game/` une image `livearea_fond.png`, par exemple une capture de l'écran titre prise sur la Vita avec PS + Start (elle se trouve dans `ux0:picture/SCREENSHOT/`). Les bandes noires sont retirées, et le « 5 » du titre tombe dans le cadre du bouton Démarrer. Sans cette image, le fond est un dégradé sombre avec le titre du jeu. Voir `runtime/vita/make_livearea.py`.

## 4. Traduire le jeu en C (environ 15 minutes)

```bash
bash tools/pe2xrecomp/rebuild_all.sh
```

Les étapes :
1. **Désassemblage** de `PES5.exe`, avec les points d'entrée observés de `tools/pe2xrecomp/seeds_observed.txt`.
2. **Traduction en C**, puis **découpage** en 51 lots.
3. **Passes sur le C traduit** :
   - `patch_c.py` : rythme des images, compteur de tours, format 16/9, et six sauts mal traduits (dont celui du calendrier de la Ligue des Masters) ;
   - `x87_regs.py` : pile x87 en registres ;
   - `regs_locaux.py` : registres x86 en variables locales.
4. **Tables de répartition**.
5. **Compilation de `work/pes5/pes5_pc.exe`**, la version PC, utile pour vérifier la traduction (`lancer_pes5_pc.cmd`).

Le résultat est dans `work/pes5/`, qui n'est jamais versionné.

## 5. Construire le paquet Vita (environ 10 minutes)

```bash
REBUILD_GUEST=1 bash runtime/vita/build_vita.sh
```

Le résultat est `work/pes5/vita/pes5.vpk`, dont l'identifiant est `PESV00005` ; sa fiche sur la Vita porte la version de la release (01.20 pour la v1.2, `VERSION_VITA` dans `tools/pe2xrecomp/jeu.sh`). Pour les reconstructions suivantes, quand seul le runtime change, `bash runtime/vita/build_vita.sh` suffit (une à deux minutes).

## 6. Installer sur la Vita

1. **Paquet** : copier `pes5.vpk` sur la carte avec VitaShell (USB ou FTP), puis l'installer depuis VitaShell.
2. **Données** : créer `ux0:data/pes5/` et y copier :
   - `PES5.exe`, le même exe que dans `game/` : le runtime y lit les données du jeu ;
   - le dossier `dat/`, avec au minimum :

| Fichiers de `dat/` | Rôle |
|---|---|
| `0_sound.afs`, `0_text.afs` | communs à toutes les langues |
| `f_sound.afs`, `f_text.afs` | français |
| `e_sound.afs`, `e_text.afs` | anglais |
| `g_*`, `i_*`, `s_*` | allemand, italien, espagnol (facultatifs ; essayés sur la console) |
| `opmov` | vidéo d'intro : jamais jouée sur la Vita ; à copier quand même, le jeu sans ce fichier n'a pas été essayé |

3. Vérifier la présence de `ur0:data/libshacccg.suprx`.

Les sauvegardes et le fichier d'options sont créés dans `ux0:data/pes5/sauvegarde/` : le jeu ne touche à rien d'autre. Le journal de chaque partie est écrit dans `ux0:data/pes5/journal.txt`.

## 7. Premier lancement

- Le jeu demande la langue, puis le nom du joueur, et crée son fichier d'options (1,25 Mo).
- La vidéo d'intro est sautée.
- Les premiers écrans compilent les shaders, d'où quelques secondes figées. Avec le cache (étape 2), les lancements suivants les relisent dans `ux0:data/shader_cache/PESV00005/`.

## Commandes

| PS2 | Vita |
|---|---|
| ✕ ○ □ △ | ✕ ○ □ △ |
| L1 / R1 | L / R |
| Start / Select | Start / Select |
| croix, sticks | croix, sticks |
| L2 / R2 | surface tactile arrière, moitié gauche / moitié droite |
| L3 / R3 | coins bas de l'écran tactile, à gauche / à droite |

Pour changer les touches : Options, « Configuration des touches » (aussi dans la pause d'un match), puis ✕ sur la manette. Choisir la ligne à changer avec la croix, appuyer sur ✕, puis sur le nouveau bouton. Aller sur « OK » et appuyer sur ✕ pour finir ; « Standard » revient aux touches de départ. On peut aussi toucher les lignes à l'écran. « OK » ouvre ensuite l'écran des actions : pour échanger tir et passe courte, par exemple, appuyer sur ✕ sur la première, puis sur ✕ sur la seconde, et finir par « OK ».

Pour quitter : « FERMER » dans le menu principal, puis « Oui ».

## Fichiers de réglage facultatifs

Un fichier de ce nom dans `ux0:data/pes5/`, même vide, change le comportement suivant :

| Fichier | Effet |
|---|---|
| `tactile_arriere_off.txt` | coupe la surface arrière (L2/R2), si elle se déclenche en tenant la console |
| `son_coupe.txt` | coupe la sortie du son |
| `journal_immediat.txt` | écrit chaque ligne du journal tout de suite (pour chercher un plantage ; plus lent) |
| `rendu_direct.txt` | dessine dans le thread du jeu au lieu d'un second cœur (comparaison, plus lent) |
| `format_4_3.txt` | image 4/3 d'origine, avec des bandes noires, au lieu du 16/9 (voir [portage-vita.md](portage-vita.md#format-169-7-décembre-2026)) |
| `captures.txt` | captures BMP aux numéros d'image listés, séparés par des virgules (diagnostic : chaque capture fige le jeu ~1 s) |
| `attentes.txt` | journalise les attentes du thread du jeu à partir des images listées (diagnostic) |
| `arret_winmain` | arrête le jeu juste avant `WinMain` (débogage du démarrage) |
| `registre.txt` | ajoute ou remplace des valeurs du registre Windows simulé, une par ligne : `nom=texte` ou `nom=dword:123` |

## En cas de problème

- **Écran noir au lancement** : le journal indique « libshacccg.suprx introuvable ». Le module doit être dans `ur0:data/`.
- **Arrêt avec « appel indirect vers 0x… : aucune fonction traduite »** : le jeu a atteint du code que le désassemblage n'avait pas vu. L'adresse est notée dans `ux0:data/pes5/seeds_observed.txt`. Il faut l'ajouter à `tools/pe2xrecomp/seeds_observed.txt`, puis refaire les étapes 4 et 5.
- **Le jeu s'arrête juste après le démarrage** : un fichier `arret_winmain` est présent dans `ux0:data/pes5/`.
- Le **journal** (`ux0:data/pes5/journal.txt`) décrit le démarrage, puis donne toutes les 5 secondes la vitesse du jeu et l'usage de la mémoire.

## Ce qui ne fonctionne pas encore

Voir `docs/portage-vita.md` pour le détail :
- la vidéo d'intro, sautée (abandonnée : elle ne sera pas jouée) ;
- le jeu en ligne, désactivé ;
- quelques brefs arrêts aux changements de scène pendant les matchs, au moment des chargements.

La mise en veille de la console en pleine partie fonctionne.
