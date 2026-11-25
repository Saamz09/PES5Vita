# Étude : quel recompilateur pour PES 5 ? (16 novembre 2026)

Deux projets ont été clonés dans `tools/research/` et lus, sans rien exécuter :
- **repentogxm** : https://github.com/0xl0cal/repentogxm, commit `421e9bb`, v0.2.0-alpha du 13/11/2026 ;
- **xboxrecomp** : https://github.com/sp00nznet/xboxrecomp, commit `343b6d8`, v0.17.0 de novembre 2026.

## En bref

- **repentogxm prouve que la méthode fonctionne sur Vita** : un exe PC x86 traduit en C et compilé pour la Vita, avec 50 à 60 images par seconde à 500 MHz pour Isaac. Mais son outillage est taillé pour Isaac, et il **repose sur les relocations de l'exe, que PES5.exe n'a pas**. Il ne se réutilise donc pas tel quel.
- **xboxrecomp est la meilleure base de départ** :
  - il est générique ;
  - il est sous licence MIT ;
  - son modèle mémoire (adresse du jeu + décalage) **ne demande pas de relocations** ;
  - il a déjà une couche **Direct3D 8**, avec une sortie OpenGL.

  Il faudra lui ajouter la lecture des exe PC et l'adapter à la Vita, une machine 32 bits.
- **La plupart des instructions de PES5 sont déjà gérées** par ces traducteurs (99,8 % en nombre de mnémoniques chez repentogxm). Le reste est connu et limité.

## repentogxm en détail

**Fonctionnement**
- `recomp/gen_all.py` traduit environ 15 000 fonctions d'Isaac en C.
- Le C est compilé avec VitaSDK en variante *softfp* (et non la variante standard) et chargé à une adresse fixe grâce à kubridge.
- Le rendu OpenGL du jeu va vers vitaGL, le son vers OpenAL.
- Des fonctions « chaudes » sont remplacées par du code natif, avec repli sur le code traduit en cas de doute.

**Points forts réutilisables**
- Le cœur du traducteur x86-32 vers C (`trans.py`, `emit.py`, environ 3 000 lignes) :
  - il lit les opérandes à partir des structures de capstone, sans analyser le texte du désassemblage ;
  - il ne calcule les indicateurs du processeur (flags) que lorsqu'ils servent ;
  - il gère la pile x87 en double précision et le SSE ;
  - une instruction inconnue n'est jamais devinée : la fonction qui la contient devient un « bouchon bruyant » qui signale l'erreur à l'exécution.
- Une grosse expérience de l'intégration sur Vita : kubridge, correctifs vitaGL, threads, tas mémoire, mesures de performance.

**Ce qui bloque pour PES 5**

| Problème | Détail |
|---|---|
| Relocations obligatoires | `image.py` déplace l'image du jeu grâce à la section `.reloc`, puis une adresse du jeu est utilisée telle quelle comme adresse Vita. PES5.exe n'a pas de relocations. |
| Outillage spécifique à Isaac | `gen_all.py` fait 27 916 lignes et contient 1 727 adresses d'Isaac écrites en dur, plus de 1 000 références au moteur du jeu (KAGE) et 390 à Lua. La recherche des fonctions s'appuie aussi sur les symboles de la version Switch d'Isaac. |
| Pas de Direct3D | Isaac est en OpenGL. Aucun code Direct3D 8, DirectSound, DirectInput, DirectShow ni COM. |
| Peu de MMX, pas de 3DNow! | 1 seule mention de MMX dans le cœur du traducteur. |
| Licence | GPL-2.0 : réutiliser son code impose de publier le port sous GPL. |

**Mesures sur PES5.exe**

Le script de mesure n'a exécuté aucun code de repentogxm. Il croise la liste des mnémoniques que nomme son traducteur avec un désassemblage de PES5 :

| Mesure | Résultat |
|---|---|
| Instructions de PES5 dont le mnémonique est connu du traducteur | **99,82 %** (2 374 387 sur 2 378 606) |
| Manquants : 3DNow! et MMX | environ 2 650 nommés manquants, sur 6 303 instructions MMX au total |
| Manquants : x87 | 339 sur 113 946 : `fsin`, `fcos`, `fpatan`, `fyl2x`, sauvegarde de l'état FPU (`fnsave`, `fnstenv`…), `fcmov` |
| Manquants : autres | `pushal`/`popal`, et des artefacts du désassemblage linéaire (`lcall`, `ljmp`, `les`, `lds`) |
| Fonctions Windows de PES5 citées dans son runtime | 99 sur 241 (41 %). Rien pour Direct3D 8, le registre, `CoCreateInstance` ni le réseau. |

## xboxrecomp en détail

**Ce que c'est** : une boîte à outils de recompilation statique des jeux Xbox (x86 32 bits, 2001-2005) vers Windows, Linux et macOS. Elle se présente comme générique : tout se déduit de l'exe, sans adresses écrites en dur. La licence est MIT.

**Pourquoi c'est plus proche de PES 5**
- **Mémoire** : `XBOX_PTR(adresse) = adresse + g_xbox_mem_offset`. La mémoire du jeu est un seul bloc, décalé d'une valeur fixe. Pas besoin de relocations, ce qui colle à PES5.exe. Sur ARM, ce décalage ne coûte presque rien : il peut rester dans un registre, et l'adressage registre + registre est gratuit.
- **Direct3D 8** : une couche d'environ 9 400 lignes (`src/d3d/`). Les appels du jeu passent par des tables de méthodes COM recréées, avec deux sorties : D3D11, et OpenGL (`d3d8_gl.c`). Le pipeline fixe de D3D8 y est reproduit avec des shaders.
- **Traducteur** : environ 100 tests sur les cas délicats, dont plusieurs présents dans PES5 : x87 avec trigonométrie, `fcmov` et arrondis, `pushal`, `cpuid`, SSE, tables de sauts, appels indirects. Le banc de conformité couvre aussi le MMX.

**Ce qu'il faudra adapter**

| Point | Travail |
|---|---|
| Format d'entrée | Il lit des XBE (exe Xbox, proches du PE). Il faut un lecteur de PE, pefile sait déjà le faire. |
| Direct3D de l'Xbox | Le D3D8 de l'Xbox est une variante, avec des extensions propres à son GPU. Le D3D8 PC de PES5 est l'API standard, ce qui devrait plutôt simplifier les choses. |
| Sortie OpenGL | Elle utilise GLSL 330 et les VAO. vitaGL n'accepte qu'un sous-ensemble : il faudra réécrire les shaders en GLSL ancien ou en CG pour vitaGL. |
| Machines visées | Uniquement des machines 64 bits (x86-64, arm64). Il faut vérifier que le C produit fonctionne sur l'ARM 32 bits de la Vita. |
| Spécificités Xbox | Noyau Xbox, GPU NV2A, son de l'Xbox : à remplacer par une couche Win32, DirectSound et DirectInput. |

## Recommandation

1. **Partir de xboxrecomp** (MIT) pour le traducteur et la couche Direct3D 8. Ajouter un lecteur de PE et viser d'abord **Windows 32 bits**, pour valider la traduction de PES5 sur PC.
2. **Reprendre de repentogxm** ses idées et mesures sur Vita : kubridge, vitaGL, threads, performances. Ne pas copier son code sans accepter la GPL.
3. **`cpuid`** : faire répondre au jeu qu'il tourne sur un processeur sans MMX ni 3DNow!. Ainsi, le code de D3DX et du décodeur ADX choisira sa version x87 générique. À vérifier : il faut que cette version existe pour chaque routine.

## Prochaines étapes concrètes

1. Lire le cœur de xboxrecomp (`tools/recomp/translator.py`, `lifter.py`, `disasm.py`), pour repérer ce qui dépend du format XBE et ce qui suppose une machine 64 bits.
2. Écrire le lecteur de PE et lancer la recherche de fonctions sur PES5.exe. Points d'entrée possibles : cibles des `call` directs, tables de méthodes dans `.rdata`, tables de sauts, et tableaux d'initialisation du runtime C.
3. Traduire une première fonction simple de PES5 en C et la compiler.
