# PES 5 sur PS Vita : état des lieux (novembre 2026)

## Ce qui existe déjà

- **Aucune décompilation ni aucun port connu** de PES 5, sur aucune plateforme. Les projets communautaires existants sont autour du jeu, pas dedans :
  - kitserver (juce) : se greffe sur `PES5.exe` ;
  - fiveserver : serveur en ligne pour PES5/PES6 ;
  - outils d'édition comme dkz studio.
- **PES 5 est sorti sur PSP** (fin 2005), et l'adaptateur PSP de la Vita (Adrenaline) devrait le faire tourner tel quel. Compatibilité non vérifiée. C'est une version allégée, différente de la version PS2/PC.

## PC ou PS2 ?

| | PC (`PES5.exe`) | PS2 |
|---|---|---|
| Processeur | x86 32 bits | MIPS R5900 (Emotion Engine) avec unités vectorielles VU0/VU1 |
| Rendu | Direct3D 8 (confirmé par l'analyse) | microcode VU1 qui pilote directement le GS |
| Outils de recompilation | il existe un précédent sur Vita (repentogxm) | PS2Recomp : expérimental, cible le PC, aucun jeu jouable début 2026 |
| Difficulté | très élevée, mais réaliste | extrême : il faudrait en pratique réécrire un rendu GS sur vitaGL |

**Choix retenu : la version PC.** L'analyse ci-dessous le confirme.

## Analyse de PES5.exe (16 novembre 2026)

**Exe de référence pour le port : `game/PES5.exe`**, sans kitserver.
- SHA-256 : `12d992482e8938d181cc5007de950fa2c9f748124fbde105ff70a396b6fe2d62`
- Taille : 10 174 464 octets.
- Vrai point d'entrée : RVA 0x49E231.

C'est le `PES5.exe` du repack communautaire installé dans `C:\Gxming\Pro Evolution Soccer 5`, copié après le « Remove » de kitserver. L'exe du dossier de jeu, lui, a de nouveau kitserver ; il diffère de la référence de 39 octets seulement. Les rapports complets sont dans [pes5-rapport.txt](pes5-rapport.txt) et [pes5-rapport.json](pes5-rapport.json).

| Point | Constat | Conséquence pour le port |
|---|---|---|
| Exe | PES 5 v1.0.0.1, x86 32 bits, compilé le 01/09/2005 avec Visual Studio .NET 2002 | code C/C++ classique pour l'époque |
| Protection | aucun indice ; le code est lisible tel quel (entropie 6,78) | la recompilation statique est possible |
| Modification | l'exe du jeu est détourné par kitserver (il charge `kitserver\kload.dll` avant le jeu) ; la copie de référence est propre | toujours partir de `game/PES5.exe` |
| Rendu | Direct3D 8 uniquement (`Direct3DCreate8`) ; D3DX est intégré à l'exe | couche Direct3D 8 vers vitaGL, le plus gros chantier (Halo CE Vita a traité le même problème) |
| Son | CRI ADX (ADXT 9.40, ADXF 7.28) intégré à l'exe, avec sortie vers DirectSound 8 via COM ; DirectMusic (Performance, Loader) est aussi référencé | le décodage ADX sera recompilé avec le jeu ; il reste à émuler les tampons DirectSound 8 vers l'audio Vita. Le rôle de DirectMusic est à éclaircir |
| Vidéo | intro `dat/opmov` en MPEG-1, lue par DirectShow | petit décodeur MPEG-1 logiciel (pl_mpeg par exemple), ou conversion en H.264 pour le décodeur matériel de la Vita |
| Entrées | DirectInput 8 | simple à brancher sur la manette Vita |
| Fichiers | archives AFS de CRI, environ 1,1 Go avec une seule langue (`0_*`, `f_*` et `opmov`) | rediriger les accès fichiers vers `ux0:data/…` |
| Réseau | Winsock (24 fonctions) et iphlpapi | à neutraliser au début ; jeu en ligne envisageable plus tard via fiveserver |
| Mémoire | image fixe à 0x400000, sans relocations, 58,8 Mo en mémoire (dont 51 Mo de données) | adresse fixe (kubridge) ou décalage de base ; tient dans la mémoire de la Vita |
| Volume de code | environ 2,38 millions d'instructions, environ 22 600 fonctions | gros mais automatisable : le vrai travail est de rendre la recompilation correcte |
| Flottants | environ 114 000 instructions x87 (4,8 %), 6 300 MMX, 2 900 SSE, 17 `cpuid` | gérer la pile x87. Piste à vérifier : faire répondre à `cpuid` « ni MMX ni SSE », pour que le jeu prenne ses chemins x87 génériques |
| Windows | 204 fonctions système (fichiers, threads, registre, fenêtre) | couche Win32 minimale, avec des valeurs de registre fixes |

## Feuille de route proposée

0. ~~Récupérer l'exe sans kitserver.~~ **Fait le 16/11/2026** : `game/PES5.exe` (SHA-256 plus haut).
1. ~~Étudier le recompilateur de repentogxm.~~ **Fait le 16/11/2026**, voir [etude-recompilateurs.md](etude-recompilateurs.md). Conclusion : partir de xboxrecomp (générique, MIT, sans besoin de relocations, couche Direct3D 8 existante) et s'inspirer de repentogxm pour la partie Vita.
2. **Recompiler l'exe en C et valider sur PC d'abord.** *Traduction faite le 16/11/2026* : 28 950 fonctions, et un lot compile pour la Vita sans erreur, voir [adaptation-xboxrecomp.md](adaptation-xboxrecomp.md). Validation sur PC, voir [runtime-pc.md](runtime-pc.md) :
- **jalon 1 atteint le 17/11/2026** : le démarrage traduit va jusqu'à `WinMain` ;
- **jalon 2 atteint le 17/11/2026** : fenêtre créée, procédure de fenêtre du jeu appelée, réglages lus, jusqu'à `Direct3DCreate8` ;
- **jalon 3 atteint le 17/11/2026 : première image**. L'écran de choix de la langue s'affiche à plus de 50 images par seconde, via le relais Direct3D 8, avec threads, minuteurs et DirectInput émulé.

- **jalon 4 atteint le 17/11/2026 : écran titre**. Clavier réparé (énumération des touches DirectInput), vérification des sauvegardes, chargement des options, logo KONAMI, puis « APPUYER SUR UNE TOUCHE ».

- **jalon 5 atteint le 17/11/2026 : un match se joue**, avec plus de 10 minutes de jeu sans plantage, après plusieurs corrections :
  - tables de `switch` de plus de 256 entrées ;
  - un vrai allocateur de tas ;
  - 45 fonctions passées en rappel, ajoutées aux points d'entrée.

  La pelouse qui paraissait parfois uniforme n'est pas un défaut : son aspect dépend du stade, tiré au hasard (enquête du 17/11/2026 dans runtime-pc.md).

  **Confirmé par l'utilisateur : un match entier joué au clavier, sans souci** (~18 min, sortie propre, sauvegardes dans le bac à sable).
- **jalon 6 atteint le 17/11/2026 : le son**. DirectSound 8 est émulé avec un mixeur portable, réutilisable sur Vita, et DirectMusic est réduit à la mise en place de la sortie audio. Musique de l'écran titre vérifiée par enregistrement.
- **Effets sonores (17/11/2026)** : les bruits des menus et du terrain passent par le **synthétiseur DLS de DirectMusic**. Il est maintenant émulé en C portable (`host_dmsynth.c`) : 85 échantillons, 138 instruments, notes MIDI mixées avec le reste. Vérifié par enregistrement, puis **confirmé à l'oreille par l'utilisateur, menus et match**.

- **Manette (17/11/2026)** : manettes XInput présentées au jeu comme une manette Xbox 360 DirectInput (`host_pad.h`, `host_pad_pc.c`), déclarées dans la copie du bac à sable de `settings.dat` ; la première manette branchée est le joueur 1. Match joué à la manette simulée, puis **confirmé par l'utilisateur avec une vraie manette**.

Prochains jalons : la vidéo d'intro, puis la Vita. On compile le C obtenu pour Windows 32 bits, avec les vraies API Windows et Direct3D 8. Si le jeu tourne, la recompilation est juste, indépendamment de la Vita.
3. **Vita, première étape** : couche Win32 et redirection des fichiers, jusqu'au premier écran, sans son.
4. Direct3D 8 vers vitaGL.
5. Son (DirectSound 8), manette, vidéo d'intro.
6. Performances : c'est la grande inconnue, avec un processeur Vita à 444 MHz.

## Le précédent à étudier : repentogxm

Port de *The Binding of Isaac: Repentance* (exécutable PC) sur Vita, par 0xl0cal, sous licence GPL-2.0 : https://github.com/0xl0cal/repentogxm

- L'exe PC est **traduit à l'avance en C** par des outils Python (capstone pour désassembler, pefile pour lire l'exe), puis ce C est compilé pour l'ARM de la Vita.
- Le rendu passe par vitaGL. Côté console, il faut kubridge (chargement à adresse fixe) et `libshacccg.suprx`.
- Le dépôt ne contient aucun code ni fichier du jeu : chacun fournit sa propre copie.
- Projets de référence cités : XenonRecomp (hedge-dev), xboxrecomp (sp00nznet) et M-HT/SR (recompilation statique de jeux x86 vers ARM).

À regarder aussi : Halo CE Vita (https://github.com/BirchWoodGod/halo-ce-vita). Il part d'une **décompilation** du jeu Xbox (x86, Direct3D 8), pas d'une recompilation binaire, mais sa traduction du rendu Direct3D 8 vers le GPU Vita est directement utile pour PES 5.

## Côté légal

- Ne jamais distribuer de code ou de fichiers du jeu : le port doit demander à chacun sa propre copie (même modèle que repentogxm et 2Ship2Harkinian).
- La recompilation doit partir d'une copie du jeu obtenue légitimement.
