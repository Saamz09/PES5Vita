# PES 5 sur PS Vita

[English](README.md) | **Français**

Un portage natif de **Pro Evolution Soccer 5** (PC, 2005, version 1.0.0.1) sur PS Vita, par recompilation statique.
Le code x86 du jeu PC est traduit en C par [xboxrecomp](https://github.com/sp00nznet/xboxrecomp), avec un adaptateur
pour les exécutables Windows, puis compilé pour le processeur ARM de la Vita. Direct3D 8 passe par le processeur
graphique de la Vita (vitaGL), et Windows, DirectSound, DirectMusic et DirectInput sont réécrits pour la console. Ce
n'est pas un émulateur.

**Ce dépôt ne contient aucun fichier du jeu ni aucun paquet tout prêt.** Le paquet Vita contient le code du jeu
lui-même, traduit et compilé : il n'est donc jamais diffusé. Chacun le construit sur son propre PC, à partir de **sa
propre copie** de PES 5 pour PC, en une seule commande (voir [Construire le paquet](#construire-le-paquet)).

Ce projet d'amateur n'est pas officiel. Il n'est ni lié à Konami, ni approuvé par Konami.

<p align="center">
  <img src="docs/captures/titre.jpg" width="49%" alt="Écran titre">
  <img src="docs/captures/menu.jpg" width="49%" alt="Menu principal">
  <img src="docs/captures/equipes.jpg" width="49%" alt="Réglages des équipes avant un match">
  <img src="docs/captures/match.jpg" width="49%" alt="Un match sur un terrain enneigé">
</p>
<p align="center"><sub>Captures prises sur une PS Vita.</sub></p>

## Ce qui marche

- Le jeu, du choix de la langue et des menus jusqu'aux matchs complets, avec son fichier d'options enregistré sur la
  carte. Les modes de jeu sont le code du jeu PC lui-même ; les matchs amicaux sont ceux essayés jusqu'ici.
- La musique, les commentaires et les bruitages.
- Les cinq langues de la version PC : anglais, français, allemand, italien et espagnol (chacune demande ses propres
  fichiers de données, voir [Fichiers du jeu](#fichiers-du-jeu)).
- Les boutons et les sticks de la Vita. La surface tactile arrière donne L2 et R2, et les coins bas de l'écran tactile
  donnent L3 et R3.
- La mise en veille de la console en plein match, puis la reprise.
- Tout l'écran 16/9 de la Vita, à sa propre définition (960×544). Les matchs montrent plus de terrain de chaque côté,
  sans rien étirer ; le score, le radar et les noms gardent leur place et leurs proportions. Les images plein écran
  (logo Konami, écran titre) restent sans déformation au centre, et leurs bords sont prolongés sur les côtés. Un
  fichier `format_4_3.txt` rend l'image 4/3 d'origine.

Les matchs tournent à environ 60 images par seconde la plupart du temps (59,9 en médiane sur un match complet), à la
vitesse normale du jeu. Dans les moments les plus chargés, l'affichage descend, et le jeu saute des images pour garder
le match à sa vitesse normale. De brefs arrêts, de 0,1 à 1 seconde, se produisent aux changements de scène pendant
les matchs, quand le jeu convertit ses textures.

## Ce qui ne marche pas

- La vidéo d'intro est sautée.
- Le jeu en ligne est désactivé.
- Les brefs arrêts aux changements de scène, décrits plus haut.

## Pro Evolution Soccer 3 (expérimental)

Les mêmes outils et le même runtime construisent aussi **Pro Evolution Soccer 3** (PC, 2003), qui partage son moteur
avec PES 5. Sur la Vita, en 16/9 et en français, des matchs complets tournent à la vitesse normale du jeu, à 57 images
par seconde en médiane ; à certains changements de scène, l'image s'arrête environ 0,4 s. `construire.sh` ne le
construit pas encore : les commandes, et ce qui a été essayé, sont dans [docs/pes3.md](docs/pes3.md).

Il a été fait et essayé avec un seul `PES3.exe`. Une autre édition ou un autre correctif du jeu ne marchera sans doute
pas tel quel.

## Pro Evolution Soccer 4 (expérimental)

**Pro Evolution Soccer 4** (PC, 2004) est le troisième jeu construit par les mêmes outils et le même runtime. Sur la
Vita, en 16/9 et en français, des matchs complets tournent à la vitesse normale du jeu, à 58 images par seconde en
médiane. Quand une faute ou une touche est passée vite, l'image se fige 0,3 à 0,5 s, le temps que le jeu replace tous
les joueurs. Comme pour PES 3, `construire.sh` ne le construit pas encore : voir [docs/pes4.md](docs/pes4.md).

Il a été fait et essayé avec un seul `PES4.exe` : la même réserve s'applique.

## Ce qu'il faut

**Le jeu**
- Pro Evolution Soccer 5 pour PC, **version 1.0.0.1**, installé à partir de sa propre copie.
- Son `PES5.exe`, **sans kitserver** : SHA-256 `12d992482e8938d181cc5007de950fa2c9f748124fbde105ff70a396b6fe2d62`
  (10 174 464 octets). La traduction ne connaît que cette version. Un exe modifié par kitserver diffère de quelques
  octets : utiliser la fonction « Remove » de kitserver, ou l'exe d'origine.
- Les archives de données du dossier `dat` de l'installation.

**La console**
- Une PS Vita sous HENkaku / Ensō, avec VitaShell.
- Environ 1,5 Go libres sur `ux0:` pour le français et l'anglais, plus quelques centaines de Mo pour chaque autre
  langue.
- Le module `libshacccg.suprx` de Sony, extrait de sa propre console avec
  [ShaRKF00D](https://github.com/OsirizX/ShaRKF00D), dans `ur0:data/libshacccg.suprx`. vitaGL en a besoin pour
  compiler les shaders. Il n'est pas fourni ici.

**Le PC**
- Windows 64 bits.
- [Git for Windows](https://gitforwindows.org/), dont le terminal **Git Bash** sert à la construction.
- [Python](https://www.python.org/) 3.11 ou plus récent (3.13 conseillé).
- Environ 6 Go libres, et environ 1 Go de téléchargements la première fois.

## Construire le paquet

1. Récupérer ce dépôt, avec `git clone https://github.com/Saamz09/PES5Vita` ou en archive ZIP, dans un dossier dont le
   chemin ne contient pas d'espaces.
2. Copier son `PES5.exe` dans le dossier `game/` du dépôt (à côté de `LISEZMOI.txt`). S'il n'y est pas, le script le
   cherche à côté du dossier du dépôt et dans le dossier d'installation du jeu. Facultatif : une capture de l'écran titre prise sur la
   Vita (PS + Start), enregistrée sous `game/livearea_fond.png`, devient le fond du LiveArea du jeu.
3. Ouvrir Git Bash dans le dossier du dépôt et lancer :

```bash
bash construire.sh
```

Le script vérifie l'exe et installe tout ce qu'il lui faut, dans le dossier du dépôt seulement : un environnement
Python, le VitaSDK, vitaGL avec son cache des shaders, et le traducteur. Il traduit ensuite le jeu et construit
`work/pes5/vita/pes5.vpk`. La première fois, il faut compter environ 45 minutes. On peut relancer le script sans
risque, car les étapes déjà faites sont sautées. `bash construire.sh --refaire` force une nouvelle traduction et une
compilation complète.

Le guide pas à pas, pour construire à la main ou comprendre une erreur, est
[docs/installation.md](docs/installation.md).

## Installer sur la Vita

1. Copier `pes5.vpk` sur la console avec VitaShell (USB ou FTP), puis l'installer depuis VitaShell.
2. Créer `ux0:data/pes5/` et y copier :
   - `PES5.exe`, le même exe que dans `game/` (le jeu y lit ses données) ;
   - le dossier `dat/` de l'installation PC, avec au minimum les fichiers ci-dessous.
3. Vérifier la présence de `ur0:data/libshacccg.suprx`.
4. Lancer **ProEvoSoccer5** depuis le LiveArea.

### Fichiers du jeu

| Fichiers de `dat/` | Rôle |
|---|---|
| `0_sound.afs`, `0_text.afs` | communs à toutes les langues |
| `e_sound.afs`, `e_text.afs` | anglais |
| `f_sound.afs`, `f_text.afs` | français |
| `g_*`, `i_*`, `s_*` | allemand, italien, espagnol (facultatifs) |
| `opmov` | vidéo d'intro : jamais jouée sur la Vita, mais à copier quand même (le jeu sans ce fichier n'a pas été essayé) |

Le premier lancement demande la langue, puis le nom du joueur, et crée le fichier d'options. Les premiers écrans
compilent leurs shaders, d'où quelques secondes figées ; les lancements suivants les relisent dans
`ux0:data/shader_cache/PESV00005/`.

Les sauvegardes et les options vont dans `ux0:data/pes5/sauvegarde/` : le jeu ne touche à rien d'autre. Le journal de
chaque partie est écrit dans `ux0:data/pes5/journal.txt`.

## Commandes

| Manette PS2 / PC | Vita |
|---|---|
| ✕ ○ □ △ | ✕ ○ □ △ |
| L1 / R1 | L / R |
| Start / Select | Start / Select |
| croix, sticks | croix, sticks |
| L2 / R2 | surface tactile arrière, moitié gauche / moitié droite |
| L3 / R3 | coins bas de l'écran tactile, à gauche / à droite |

Pour changer les touches : Options, « Configuration des touches », puis ✕ sur la manette. Choisissez la ligne à changer
avec la croix, appuyez sur ✕, puis sur le nouveau bouton. Terminez par ✕ sur « OK » ; « Standard » revient aux touches
de départ. Les lignes peuvent aussi être touchées à l'écran. « OK » mène à l'écran des actions : ✕ sur une action (tir,
passe courte…), puis ✕ sur une autre, les échange.

Pour quitter : « FERMER » dans le menu principal, puis « Oui ».

## Fichiers de réglage facultatifs

Un fichier de ce nom dans `ux0:data/pes5/`, même vide, change le comportement suivant :

| Fichier | Effet |
|---|---|
| `tactile_arriere_off.txt` | coupe la surface arrière (L2/R2), si elle se déclenche en tenant la console |
| `son_coupe.txt` | coupe le son |
| `journal_immediat.txt` | écrit chaque ligne du journal tout de suite (pour chercher un plantage ; plus lent) |
| `rendu_direct.txt` | dessine dans le thread du jeu au lieu d'un second cœur (comparaison ; plus lent) |
| `format_4_3.txt` | image 4/3 d'origine, avec des bandes noires, au lieu du 16/9 |

Les autres fichiers de diagnostic sont décrits dans [docs/installation.md](docs/installation.md).

## En cas de problème

- **Écran noir au lancement** : le journal indique que `libshacccg.suprx` est introuvable. Le module doit être dans
  `ur0:data/`.
- **Arrêt avec « appel indirect vers 0x… : aucune fonction traduite »** : le jeu a atteint du code que le
  désassemblage n'avait pas vu. L'adresse est notée dans `ux0:data/pes5/seeds_observed.txt`. Il faut l'ajouter à
  `tools/pe2xrecomp/seeds_observed.txt`, puis lancer `bash construire.sh --refaire`.
- Le **journal** (`ux0:data/pes5/journal.txt`) décrit le démarrage, puis donne toutes les 5 secondes la vitesse du jeu
  et l'usage de la mémoire.

## Comment ça marche

1. **Désassemblage** de `PES5.exe` par xboxrecomp, à partir de ses points d'entrée et de ceux observés en jouant.
2. **Traduction en C**, découpée en 51 lots, puis trois passes sur le C : le rythme des images et un compteur de tours
   (`patch_c.py`), la pile x87 en registres (`x87_regs.py`), et les registres x86 en variables locales
   (`regs_locaux.py`).
3. **Le runtime**, écrit à la main : mémoire, threads, fichiers, Direct3D 8 sur vitaGL avec les dessins sur un second
   cœur, DirectSound et un synthétiseur DirectMusic, DirectInput, et quelques fonctions du jeu réécrites en natif
   (matrices, conversions de textures), chacune comparée à sa traduction.
4. **Le paquet**, construit avec le VitaSDK.

Le même code traduit tourne aussi sur PC, ce qui aide à vérifier la traduction. Le détail :
- [docs/portage-vita.md](docs/portage-vita.md) : le portage Vita, étape par étape, avec ses mesures ;
- [docs/adaptation-xboxrecomp.md](docs/adaptation-xboxrecomp.md) : l'adaptation de xboxrecomp à un exe Windows ;
- [docs/runtime-pc.md](docs/runtime-pc.md) : le runtime PC ;
- [docs/pes3.md](docs/pes3.md) : PES 3, le deuxième jeu ;
- [docs/pes4.md](docs/pes4.md) : PES 4, le troisième jeu ;
- [docs/environnement.md](docs/environnement.md) : l'environnement de développement.

Les changements de chaque version : [CHANGELOG.md](CHANGELOG.md) (en anglais).

## Remerciements et licence

- [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) de sp00nz (licence MIT), le traducteur sur lequel repose ce
  portage. Il est téléchargé, pas inclus.
- Le [VitaSDK](https://vitasdk.org/), ainsi que [vitaGL](https://github.com/Rinnegatamante/vitaGL), vitaShaRK et
  libmathneon de Rinnegatamante.
- [capstone](https://www.capstone-engine.org/) et [pefile](https://github.com/erocarrera/pefile) pour lire l'exe,
  [Zig](https://ziglang.org/) pour la version PC.
- `tools/bin/make.exe` est GNU make 4.4.1, compilé par MSYS2, sous licence GPL version 3 ou ultérieure. Ses sources
  sont indiquées dans [docs/environnement.md](docs/environnement.md#logiciels-tiers).

Le code de ce dépôt est sous [licence MIT](LICENSE). Elle ne couvre ni le jeu ni ce qui en est tiré : Pro Evolution
Soccer 3, 4 et 5 sont © Konami, et leurs fichiers, leur code et les paquets Vita construits à partir d'eux ne font pas
partie de ce projet.
