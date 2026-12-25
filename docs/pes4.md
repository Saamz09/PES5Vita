# PES 4 : le troisième jeu du portage (23 décembre 2026)

Pro Evolution Soccer 4 (PC, 2004) est, dans son code, l'intermédiaire entre PES 3 et PES 5 : 5 597 de ses fonctions
sont identiques à celles de PES 5 aux adresses près, et 2 463 à celles de PES 3. Le portage reprend donc tout le
travail des deux autres (traducteur, runtime Windows, Direct3D 8 sur OpenGL, couche Vita). [pes3.md](pes3.md)
explique le choix du jeu et les réglages d'essai communs.

```bash
JEU=pes4 bash tools/pe2xrecomp/rebuild_all.sh                  # traduction, puis version PC
JEU=pes4 bash runtime/pc/build_port_pc.sh                      # version PC seule : work/pes4/pes4_port.exe
REBUILD_GUEST=1 JEU=pes4 bash runtime/vita/build_vita.sh       # paquet Vita : work/pes4/vita/pes4.vpk
```

**Version expérimentale** : ce portage n'a été fait et essayé qu'avec un seul exe (`work/pes4/pes4.exe`, une copie de
travail sans kitserver). Les adresses des fichiers `_pes4` et de `host_native_jeu.h` ne valent que pour lui. Aucun
fichier du jeu, ni aucun fichier qui en est tiré, n'est versionné ni distribué. `construire.sh` ne construit que PES 5.

## Ce qui a demandé du travail

### Mémoire

L'image de PES 4 occupe 78 Mo, dont 71 Mo de données fixes, contre 59 Mo pour PES 5. Elle débordait sur le tas du jeu.
Tout ce qui suit l'image est décalé de 18 Mo (`GUEST_DECALAGE`, `host.h`) : 178 Mo en tout au lieu de 160.

### Fonctions invisibles au désassembleur

Le jeu s'arrêtait sur des adresses jamais traduites : la fonction de démarrage des fils (`008EEE78`) et les deux fins
de la copie de mémoire à reculons de Microsoft (`008EC718`, `008EC744`), atteintes seulement en match. Elles sont dans
`seeds_observed_pes4.txt`, avec les pointeurs de fonctions trouvés par les outils `find_*.py`.

Une adresse de cette liste ne doit jamais être une branche de `switch`. Le désassembleur la prend pour un début de
fonction et coupe en deux celle qui la contient : les autres branches deviennent introuvables, et le jeu s'arrête sur la
première qu'il prend. Une première version de la liste en contenait une trentaine, d'où 157 branches perdues. Le
contrôle se fait sur le C produit : pour chaque `jmp [r*4 + table]`, chaque branche réelle doit être une étiquette du
saut ou une fonction. Il n'en manque plus aucune.

Le même contrôle vaut pour les tables de fonctions rangées dans les données. Celle de `00ABF100` donne une fonction par
étape du match ; la seule qui manquait, `0079C2A0`, arrêtait le jeu peu après la mi-temps. Seul un match joué jusqu'au
bout la fait apparaître.

### Rythme des images, 16/9, fonctions natives

Ce sont les corrections de PES 5, aux adresses de PES 4 :

| | PES 5 | PES 4 |
|---|---|---|
| Régulateur d'images | `00410930` | `0042E120` |
| Boucle principale | `00401BB0` | `004019D0` |
| Plans de vue (hors champ) | `00425B10` | `004493D0` |
| Matrices de la caméra | `0042DCA0` | `0091E870` |
| Repère du joueur dirigé, étiquette | `009B53C0`, `009B4490` | `004AE790`, `004AD9A0` |
| Texte défilant des menus | `0059E620` | `006806E0` |
| Calendrier de la Ligue des Masters | `009EAA40` | `004C8510` |

- **Repère du joueur** : PES 5 calcule le bord de l'écran d'après la largeur de l'image ; PES 4 l'écrit en dur, à 236
  pour une demi-largeur de 256. La marge de 20 est gardée au bord de l'image élargie.
- **Éléments cachés** : PES 4 range hors de l'image 4/3 ce qu'il ne montre pas encore (pions du terrain, cadres de la
  Ligue des Masters). En 16/9, ils réapparaissaient sur les côtés. Dans un menu, la couche Direct3D ne dessine donc
  plus un élément 2D entièrement hors de l'image 4/3 ; pendant une scène 3D, c'est un repère ou un nom de joueur, et
  il est gardé (`s_cache`, `host_port_d3d8_dev.c`). La règle vaut pour les trois jeux.
- **Ligue des Masters** : le bug de traduction qui opposait une équipe à elle-même dans PES 5 est trouvé et corrigé
  ici d'office (`cherche_zf_jonction.py`, sept sauts).
- **Vingt fonctions natives**, dont `_ftol2`, D3DX, les conversions de textures, les entiers 64 bits et le test de
  visibilité. `PES5_NATIVE_TEST=1` les compare à leur traduction : 150 000 opérations entières, 60 000 tests du moteur
  3D, 260 000 appels de D3DX et 9 000 conversions, aucun écart.
- `hot_functions_pes4.txt` : les 959 fonctions vues par le profileur PC pendant quatre matchs.

Le match garde sa vitesse quand l'affichage ralentit. Mesuré sur PC en allongeant chaque image (`PES5_RALENTIR`) :

| Durée ajoutée par image | Images/s | Boucle du jeu |
|---|---|---|
| 0 | 60 | 60 tours/s |
| 19 ms | 48 | 60 tours/s |
| 22 ms | 39 à 42 | 57 à 60 tours/s |
| 30 ms | 30 | 59 à 60 tours/s |

### Langues

Le jeu lit les textes d'une première langue avant même de demander laquelle choisir, et attend sans fin un fichier
absent. Le registre simulé ne déclare plus que les langues dont les fichiers sont dans `dat/` : le jeu ne propose que
celles-là. La règle vaut aussi pour PES 5. Le journal donne la liste (« Langues installées »).

### Manette

Le jeu cherche `settings.dat` à côté de l'exe avec `FindFirstFileA` avant de l'ouvrir. La recherche simulée regardait
dans le dossier du jeu, alors que le fichier préparé par le portage est dans celui des sauvegardes : le jeu repartait de
ses réglages d'usine, avec le clavier seul, et la manette ne répondait pas. Un nom exact est maintenant cherché par le
même chemin que pour l'ouvrir (`host_port_files.c`).

L'écran « Configuration des touches » affichait des « ? » : les trois jeux demandent la version Unicode de DirectInput
et recevaient des noms de 8 bits. Ils y lisent maintenant les vrais noms, sans accent car le jeu ne sait pas les
afficher.

Changer un bouton sur cet écran demande une souris, que le portage ne fournissait pas : c'était impossible sur la Vita.
L'écran tactile et la croix en tiennent lieu maintenant, dans les trois jeux (voir
[portage-vita.md](portage-vita.md#changer-les-touches-23-décembre-2026)).

## Essais sur PC

Les variables `PES5_…` décrites dans [pes3.md](pes3.md) valent aussi pour PES 4. Essayé en français et en 16/9
(23 décembre 2026) :

- dix matchs Exhibition joués par des touches au hasard, la plupart jusqu'au coup de sifflet final : buts, ralentis et
  leur sauvegarde, mi-temps, résultat, retour aux menus ou deuxième match à la suite ;
- les menus, avec une manette simulée seule (`PES5_PAD`) ;
- l'écran des touches, à la manette et avec des clics simulés (`PES5_SOURIS`), depuis les options et depuis la pause d'un match :
  échange de deux boutons, « Standard », enregistrement, relecture au lancement suivant ;
- l'entraînement, les premiers écrans du jeu en ligne, du mode Modifier et des options ;
- une nouvelle Ligue (match A.S. Roma – Palermo, formation) et la Coupe (choix des équipes) ;
- la Ligue des Masters : nouvelle partie, formation, premier match avec les deux bonnes équipes, sauvegarde et
  rechargement.

PES 3 et PES 5 ont été reconstruits et rejoués sur PC avec le code partagé, au clavier et à la manette simulée.

## Installer sur la Vita

Essayé sur une console le 23 décembre 2026, en 16/9 : le jeu démarre, la manette répond, les menus sont à 60 images/s.
Mesures en match au deuxième essai, une fois les shaders compilés, sur 93 fenêtres de 300 images et sans compter les
pauses :

| | PES 4 |
|---|---|
| Images/s (médiane) | 57,9 |
| Fenêtres sous 50 images/s | 20 % |
| Vitesse du match, en tours par seconde (médiane, 60 = normale) | 59,9 |
| Fenêtres sous 50 tours par seconde | 10 % |
| Code du jeu par image | 17,7 ms |
| Rendu par image | 12,9 ms |
| Arrêts de plus de 0,5 s | 12, jusqu'à 1 s |

Les arrêts viennent par groupes de deux à quatre images, dans le code du jeu, presque sans lecture de fichier ni envoi de
texture. Le troisième essai, le même jour, en montre autant : six images de 0,7 à 0,9 s en deux fois moins de temps. Trouvé sur PC
avec le classement des seules images longues (`PES5_PROFILE_LONGUES`), leur cause est celle de PES 3 : le jeu écrit le
nom d'un joueur sur son maillot (`008D1C10`), lettre par lettre (`008D1700`) et pour chaque taille de la texture
(`008D1B10`). Le dessin natif de PES 3 est repris, avec les adresses et les deux détails propres à PES 4
(`host_native.c`, `patch_c_pes4.py`, correction 4). `PES5_NATIVE_TEST=1` compare 161 lettres et 50 textures de vrais
noms par match : aucun écart. Sur PC, l'image où un nom est dessiné passe d'environ 40 ms de calcul à moins de 10.

Sur la Vita, au quatrième essai (23 décembre, 23 h 35, 754 s de jeu mesurées), il reste cinq arrêts de 0,7 à 1,4 s :
environ 0,4 par minute, contre 0,9 et 1,0 aux deux essais précédents.

**Placement des joueurs (24 décembre 2026).** La version de profil a noté le détail de chaque arrêt d'un match dans
`profil_arrets.txt` (`host_profile_vita.c`). Sur 38 arrêts, 16 viennent du même calcul, dont tous ceux de plus de
0,6 s. Quand un arrêt de jeu est passé vite (faute, corner, sortie de but), le jeu simule d'un coup jusqu'à
1 000 pas de match, pour que les joueurs aillent se placer pendant une seule image : `00745AA0`, `00744530` et
`00702640` appellent `006C0F00` en boucle. Chaque pas prend environ 0,7 ms sur la Vita, dont 62 % en distances et en
directions entre joueurs. Le nombre de pas reste celui du jeu, sinon les joueurs seraient placés autrement ; ce sont
ces calculs qui passent en natif (`host_native.c`, `NATIF_PLACEMENT` ; `patch_c_pes4.py`, correction 5) :

| Fonction | Rôle | Version native |
|---|---|---|
| `006B75E0`, `0068DDE0`, `006B7610` | direction et distance entre deux points | mêmes registres et mêmes arrondis |
| `007471D0` | pour chaque joueur : ballon, buts, autres joueurs triés par distance | 8 à 9 fois plus rapide sur PC |
| `006DD710` | contacts entre joueurs, 231 paires | les paires éloignées sont sautées d'un coup |
| `0069BE60` | trajet du ballon contre poteaux, barre et piquet de corner, 128 points | un seul test quand le ballon en est loin |

Avec `PES5_NATIVE_TEST=1`, la traduction fait tout le travail et chaque appel réel du match est comparé, sur le joueur
entier (632 octets) : au moins 98 304 joueurs sur deux matchs, aucun écart. L'autotest compare 1,2 million d'appels sur des
valeurs au hasard, sans écart non plus. Sur PC, dans un match joué avec les mêmes touches, l'image la plus longue due au
calcul du jeu passe de 166 à 44 ms. PES 3 et PES 5 n'ont pas ce calcul sous la même forme et ne changent pas.

Sur la Vita, au sixième essai (25 décembre 2026), ces arrêts sont environ deux fois plus courts. Images de 0,25 s ou plus
en match, dues au calcul du jeu :

| | Avant (5e essai) | Après (6e essai) |
|---|---|---|
| Nombre | 17 | 10 |
| Durée médiane | 0,68 s | 0,37 s |
| La plus longue | 0,98 s | 0,46 s |

Le 5e essai portait la version de profil, un peu plus lente ; au 4e, sans profil, la plus longue durait 0,95 s. Le match
tourne à 58,2 images/s en médiane, à sa vitesse normale.

Toutes causes confondues, il reste trois arrêts de plus de 0,5 s (0,52 s au plus), contre onze. L'un ajoute au calcul
l'envoi de 4,4 Mo de textures. Les deux autres sont des attentes du fil de rendu, qui ne calcule rien pendant ce temps.
Leur cause n'est pas connue : aucun shader n'a été ajouté au cache pendant cet essai, et aucune texture n'est envoyée à
ce moment. Les journaux de PES 3 en montrent aussi quelques-unes.

Un passage de deux minutes du quatrième essai est resté à 34 images/s, avec 945 dessins par image sans variation et le jeu à sa
vitesse normale ; la scène affichée à ce moment n'est pas connue.

1. Installer `work/pes4/vita/pes4.vpk` avec VitaShell. Les autres jeux restent installés à côté.
2. Copier dans `ux0:data/pes4/` : l'exe de référence, sous le nom `PES4.exe`, et un dossier `dat/` avec `0_sound.afs`,
   `0_text.afs`, `over.afs`, le dossier `patch1_10/`, et les deux fichiers de la langue : `f_sound.afs` et `f_text.afs`
   pour le français. Il faut environ 830 Mo libres. Sur PC, le jeu français tourne avec ces seuls fichiers.
3. Vérifier que `ur0:data/libshacccg.suprx` est présent, comme pour PES 5.

Sauvegardes : `ux0:data/pes4/sauvegarde/`. Journal : `ux0:data/pes4/journal.txt`.
