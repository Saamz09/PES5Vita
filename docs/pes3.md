# PES 3 : le deuxième jeu du portage (22 décembre 2026)

Pro Evolution Soccer 3 (PC, 2003) partage son moteur avec PES 5 : même rendu Direct3D 8, même boucle
principale, mêmes bibliothèques, à d'autres adresses. Le portage reprend donc tout le travail fait pour PES 5
(traducteur, runtime Windows, Direct3D 8 sur OpenGL, couche Vita) et n'ajoute que ce qui change.

## Choisir le jeu

Tous les scripts prennent la variable `JEU` : `pes5` par défaut, `pes3` pour PES 3.

```bash
JEU=pes3 bash tools/pe2xrecomp/rebuild_all.sh                  # traduction, puis version PC
JEU=pes3 bash runtime/pc/build_port_pc.sh                      # version PC seule : work/pes3/pes3_port.exe
REBUILD_GUEST=1 JEU=pes3 bash runtime/vita/build_vita.sh       # paquet Vita : work/pes3/vita/pes3.vpk
```

- **Côté scripts** : `tools/pe2xrecomp/jeu.sh` donne le dossier de travail (`work/pes3/`), l'exe, l'identifiant et
  le nom sur la Vita (PESV00003, ProEvoSoccer3).
- **Côté C** : `runtime/common/jeu.h` donne les noms, les dossiers et la fonction WinMain, selon `-DJEU_PES3`.
- **Fichiers propres à un jeu** : sans suffixe pour PES 5, avec `_pes3` pour PES 3 (`patch_c_pes3.py`,
  `seeds_observed_pes3.txt`, `faux_debuts_pes3.txt`, `native_functions_pes3.txt`, `hot_functions_pes3.txt`).

`construire.sh` ne construit encore que PES 5.

## L'exe de référence

La traduction part de `work/pes3/pes3.exe`, une copie de travail de l'exe du jeu, sans kitserver. Aucun fichier du
jeu, ni aucun fichier qui en est tiré (C traduit, eboot, vpk), n'est versionné ni distribué.

**Version expérimentale** : ce portage n'a été fait et essayé qu'avec un seul exe. Les adresses des fichiers `_pes3` et
de `host_native.c` ne valent que pour lui. Avec une autre édition ou un autre correctif du jeu, la traduction ne
marchera sans doute pas telle quelle, et aucun script ne le vérifie pour l'instant.

PES 3 écrit à côté de son exe (`option.dat`, `save\`). Le runtime ne lit que `dat\` dans le dossier du jeu et
envoie toutes les écritures dans le dossier de sauvegarde (`JEU_ECRIT_CHEZ_LUI`, `host_port_files.c`).

## Ce qui a demandé du travail

### Fausses fonctions au milieu d'une instruction

Le désassembleur prend parfois pour un début de fonction une adresse qui tombe au milieu d'une instruction. La
vraie fonction est alors coupée en deux, et la première moitié rend la main trop tôt, avec une pile fausse. Dans
PES 3, l'une de ces coupures (`00670010`, dans `0066FCF0`) arrêtait le jeu au coup d'envoi.

`faux_debuts.py` les cherche après chaque désassemblage : un début jamais appelé, au milieu d'une instruction d'une
autre fonction, est refusé d'office s'il n'est pas aligné ou si l'autre fonction, elle, est appelée. Les adresses
refusées sont dans `faux_debuts_pes3.txt`.

L'inverse existe aussi : une fonction appelée seulement par une table de pointeurs, cachée derrière une table de
saut prise pour du code (`0056C3D0`). C'était la dernière de ce genre dans les tables de PES 3 ; elle est dans
`seeds_observed_pes3.txt`.

Pour retrouver une fonction qui rend mal ses registres, la version PC construite avec `DIAG=abi` contrôle `esp`,
`ebx`, `esi`, `edi` et `ebp` à chaque appel.

### DirectMusic au complet

PES 5 ne se sert de DirectMusic que pour quelques sons. PES 3 lui confie tous les sons des menus, du match et du
public : une table de 139 sons, joués surtout comme des motifs (`Motif`) d'un style, avec des banques DLS.

- `host_dmotifs.c` : segments, styles, motifs et chemins audio ;
- `host_dmsynth.c` : synthétiseur (banques DLS, enveloppes, filtre passe-bas, 64 voix) ;
- `host_riff.h` : lecture des fichiers RIFF, partagée par les deux.

Sur les 2 211 notes des motifs, 2 182 trouvent leur son. Les 29 autres désignent des sons qui n'existent pas non
plus dans les banques du jeu.

### Rythme des images, 16/9, fonctions natives

Ce sont les corrections de PES 5, aux adresses de PES 3 :

| | PES 5 | PES 3 |
|---|---|---|
| Régulateur d'images | `00410930` | `00428AE0` |
| Boucle principale | `00401BB0` | `00402150` |
| Plans de vue (hors champ) | `00425B10` | `00416BE0` |
| Matrices de la caméra | `0042DCA0` | `004259C0` |
| Texture à palette | `0042C360` | `0041FDC0` |
| `_ftol2` / `floor` | `0089F498` / `008A6FBD` | `0043BE30` / `00444791` |

PES 3 dessine la scène du match droit sur l'écran, alors que PES 5 passe par une texture : le 16/9 n'a donc pas
de surface intermédiaire à suivre. Un fichier `format_4_3.txt` dans `ux0:data/pes3/` remet le 4/3.

### Le match ralentissait au lieu de sauter des images

Au premier essai sur la Vita, la boucle du jeu tournait exactement au rythme de l'affichage : à 45 images/s, tout le
match était joué à 75 % de sa vitesse. PES 3 sait pourtant sauter des images, comme PES 5, mais `sub_00402150` y met
deux conditions que PES 5 n'a plus :

- **la qualité** : le saut n'est permis que si le réglage « Quality » de `setting.exe` est sur Low (octet 10 de
  `option.dat`, `0xCC7EFA` = 0). Le réglage par défaut est Medium ;
- **une tolérance** : une image en retard ne compte pas si les deux précédentes étaient à l'heure (`0xACCA2C`). Le
  régulateur corrigé compte les tranches exactement et reporte le retard : à 45 ou 50 images/s, tous les retards
  tombaient dans ce cas.

`patch_c_pes3.py` lève les deux. Mesuré sur PC en allongeant chaque image affichée (`PES5_RALENTIR`) :

| Durée ajoutée par image | Images/s | Boucle du jeu |
|---|---|---|
| 19 ms | 49 | 60 tours/s |
| 22 ms | 42 | 60 tours/s |
| 30 ms | 31 | 60 tours/s |

Deux images au plus sont sautées de suite, comme dans PES 5 : sous 20 images/s, le match ralentit quand même.

### Vitesse du code du jeu

- `hot_functions_pes3.txt` : les 960 fonctions vues par le profileur PC pendant deux matchs, regroupées en mémoire.
- Rapports arrondis à n décimales (`sub_004661A0` et ses copies) : ils refaisaient 10^n par multiplications 64 bits,
  puis deux divisions 64 bits émulées. Ces quatre fonctions, 8 % du code du jeu en match sur PC, sont natives, comme
  `D3DXVec4Transform`. `PES5_NATIVE_TEST=1` les compare à leur traduction : 200 000 et 40 000 appels, aucun écart.
- Test de visibilité des boîtes (`00416EB0`), 8 % du code du jeu en match sur la Vita : natif, 60 000 appels comparés,
  aucun écart.

### Arrêts de 0,7 s pendant le match

Le profil du deuxième essai sur la Vita en donne la cause : à chaque joueur qui entre en scène (coup de pied arrêté,
tir au but, remplacement), le jeu écrit son nom sur son maillot. `0050F480` y dessine chaque lettre en la tournant
(`00843DB0`), pour chaque taille de la texture, puis range l'image en 16 couleurs (`00844120`). Les textures passent
ensuite en 32 bits (`0041F400`, `0041FFA0`). Le dessin des noms fait 40 % du calcul de ces arrêts, les palettes 10 %.

- Les deux boucles du dessin sont remplacées dans la traduction (`patch_c_pes3.py`, correction 5) par une version
  écrite à la main (`host_native.c`). Avec `PES5_NATIVE_TEST=1`, la version PC compare les deux sur les vrais noms :
  446 lettres et 100 textures, aucun écart.
- Les deux conversions sont natives : 3 000 appels comparés chacune, aucun écart.
- `d3dx8` cherche une fonction de mise au point (`DebugSetMute`) à chaque texture créée : la réponse est immédiate.

### Puce graphique

La puce graphique limitait l'affichage : au troisième essai, elle prenait 20 ms par image en match, pour 16,7 ms
disponibles. `PES5_BILAN` (plus bas) compte 2,4 à 3,3 millions de pixels par image en jeu, 4,5 à 6,3 fois l'écran,
dont la moitié pour les couches transparentes de la pelouse, et près de 5 millions sur les gros plans.

Un fichier `mesure_gpu.txt` vide dans `ux0:data/pes3/` mesure la puce sur une image sur 20, en changeant de réglage à
chaque fois : les réglages sont comparés dans le même match, au prix d'à peu près une image perdue par mesure. Temps
de la puce par image, médianes en match :

| Réglage | 4e essai (157 mesures) | 5e essai (182 mesures) |
|---|---|---|
| Pixels en 32 bits | 22,2 ms | |
| Pixels en 16 bits | 19,3 ms | 16,9 ms |
| Pixels en 16 bits, programmes courts | | **10,5 ms** |
| Le même, avec le test alpha sur la pelouse | 20,6 ms (programmes longs) | 13,3 ms |
| Textures rangées par lignes, comme le fait vitaGL | 19,3 ms | |
| Sommets seuls | | 3,9 ms |
| Copie de l'image à l'écran, en plus | | 2,3 ms |

(Les deux matchs diffèrent : seules les valeurs d'une même colonne se comparent.)

- **Pixels en 16 bits** (`half`, `hfs_generate`) : 3 ms de gagnées. Si le compilateur de la console refuse cette
  forme, le jeu revient seul au 32 bits et le note dans le journal. Il refuse la virgule fixe sur 10 bits (`fixed`).
- **Programmes courts** : 6,4 ms de gagnées, le plus gros gain. Les anciens faisaient 9 à 13 instructions par pixel,
  16 à 24 avec le test alpha, pour une simple texture multipliée par une couleur, avec brouillard (le nombre est dans
  l'en-tête des programmes compilés, gardés dans `ux0:data/shader_cache/PESV00003/`). Désormais :
  - la couleur et l'alpha sont calculés ensemble quand c'est possible ;
  - les valeurs ne sont ramenées entre 0 et 1 que si elles peuvent en sortir et servent encore ;
  - la part de couleur du brouillard est calculée par sommet : il reste une multiplication et une addition par pixel.

  Sur PC, en match, quelques pixels par image diffèrent de l'ancienne forme, d'un cran sur 255, dans PES 3 comme dans
  PES 5.
- **Test alpha de la pelouse enlevé** (`rejet_inutile`) : 2,8 ms de gagnées avec les programmes courts. Ce test oblige
  la puce à attendre la couleur de chaque pixel avant de décider de sa profondeur. Sur l'herbe et l'éclairage du
  terrain, il n'écarte que des pixels invisibles : ni la profondeur ni le stencil ne changent sur 58 images de match,
  et aucun pixel ne diffère sur 44 autres. Les petits motifs posés au sol gardent leur test, car leur profondeur
  changerait. PES 5 n'est pas concerné.
- **Textures entrelacées** : essayées puis retirées. Aucun gain à l'affichage, et des chargements plus longs.

### Envoi des textures

Au quatrième essai, des images de 0,6 à 1,3 s envoyaient une centaine de textures (16 Mo) d'un coup, aux changements
de scène. L'entrelacement et sa mesure en doublaient le coût ; ils sont retirés. Le portage faisait aussi, pour chaque
texture d'au moins 256 x 256, une miniature floue qui sert aux bords des images fixes en 16/9, avec plusieurs divisions
par pixel, que le processeur de la Vita n'a pas en matériel. Elle se fait maintenant sans division par pixel, et le
flou attend d'être utile.

Au cinquième essai, ces images durent 0,4 à 0,5 s : 0,2 à 0,35 s de textures, pendant que le jeu prépare la scène. Le
journal donne le nombre de textures envoyées et le temps de conversion de chaque image longue.

## Essais sur PC

Les variables `PES5_…` du runtime valent aussi pour PES 3 (`PES5_KEYS`, `PES5_SHOTS`, `PES5_MUTE`…).
`PES5_VITE=n` accélère l'horloge du jeu n fois, pour atteindre un match plus vite ; le son garde sa vitesse.
`PES5_VITE=n@image` rend sa vitesse normale au jeu à cette image, pour mesurer le rythme sans attendre.
Les durées du journal sont alors en temps de jeu : à `PES5_VITE=10`, « 5 000 ms » font une demi-seconde.
PES 5 accéléré montre un écran noir de quelques secondes avant le coup d'envoi ; il n'existe pas à vitesse normale.
`PES5_NATIVE_TEST=1` compare les fonctions natives à leur traduction.
`PES5_SOURIS="4200:690:213,4500:700:94:10"` clique : image, x et y sur l'écran 960×544, durée en images.
`PES5_LIRE=<adresse>,…@<image>` note dans le journal ces mots de la mémoire du jeu, à cette image.
`PES5_BILAN="6300,6700"` détaille ces images dans le journal : pixels calculés et gardés, par groupe de dessins.
`PES5_COMPARE=n@image` dessine deux fois une image sur 50, à partir de celle-ci, et note l'écart avec le réglage n
de la mesure (1 : avec le test alpha sur la pelouse).

Essayé sur PC, en français et en 16/9 (22 décembre 2026) :

- un match Exhibition de 5 minutes, du coup d'envoi au retour aux menus : buts, ralentis, mi-temps, pause ;
- la séance de tirs au but et l'entraînement libre ;
- la Ligue des Masters : nouvelle partie, formation, réglages du premier match (les deux bonnes équipes),
  sauvegarde et rechargement ;
- les premiers écrans de la Ligue, de la Coupe, du mode Modifier et des options.

## Installer sur la Vita

Premier essai sur une console le 22 décembre 2026 : deux matchs, environ 82 000 images, aucune erreur, sortie
normale. En match et en 16/9 : 53 images/s en médiane, 38 % des fenêtres de 300 images sous 50, 18 ms de code du jeu
par image, et un match ralenti avec l'affichage.

Deuxième essai le même soir, avec le saut d'images, les fonctions chaudes et les entiers 64 bits (version de profil) :

| En match, 16/9 | 1er essai | 2e essai | 3e essai | 4e essai | 5e essai |
|---|---|---|---|---|---|
| Vitesse du match (tours/s, médiane) | 54,3 | 59,9 | 59,9 | 59,2 | 60,0 |
| Fenêtres de 300 images sous 50 tours/s | 30 % | 3 % | 1 % | 9 % | 4 % |
| Images/s (médiane) | 54,3 | 53,2 | 47,3 | 45,9 | 57,3 |
| Fenêtres sous 50 images/s | 30 % | 25 % | 69 % | 81 % | 17 % |
| Code du jeu par image | 18,2 ms | 15,6 ms | 15,3 ms | 17,0 ms | 17,7 ms |
| Rendu par image | 15,4 ms | 17,2 ms | 18,5 ms | 18,1 ms | 13,7 ms |
| Images de plus de 0,5 s (après l'image 6 000) | 18 | 27 | 3 | 15 | 5 |
| dont code du jeu de plus de 0,5 s | 11 | 25 | 0 | 1 | 0 |

(Fenêtres de 300 à 1 300 dessins par shader par image, pauses comprises.) Le troisième essai avait les noms natifs et
les pixels en 16 bits : les longs arrêts ont disparu, mais l'image est moins fluide. Le quatrième, avec les textures
entrelacées et la mesure de la puce, est un essai de mesure : ses à-coups et ses longs envois de textures viennent en
partie de là. Le cinquième (23 décembre) a les programmes de pixels courts, avec la mesure encore en marche ; quatre
de ses cinq arrêts de plus de 0,5 s attendent surtout la compilation des nouveaux shaders. C'est maintenant le code du
jeu qui limite, de peu, les passages les plus chargés. Aucune erreur du jeu dans les cinq.

1. Installer `work/pes3/vita/pes3.vpk` avec VitaShell. PES 5 reste installé à côté.
2. Copier dans `ux0:data/pes3/` : l'exe de référence, sous le nom `PES3.exe`, et un dossier `dat/` avec
   `data_f.afs` (français, 553 Mo) et `over.afs`. Les autres langues sont dans `data_e`, `data_g`, `data_i` et
   `data_s.afs`. Sur PC, le jeu français tourne avec ces deux seuls fichiers.
3. Vérifier que `ur0:data/libshacccg.suprx` est présent, comme pour PES 5.

Les touches se changent à la croix ou en touchant l'écran, comme dans les deux autres jeux (voir
[portage-vita.md](portage-vita.md#changer-les-touches-23-décembre-2026)).

Sauvegardes : `ux0:data/pes3/sauvegarde/`. Journal : `ux0:data/pes3/journal.txt`.
