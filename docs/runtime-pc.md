# Runtime PC : faire tourner le code traduit de PES5 sur Windows (17 novembre 2026)

Objectif : vérifier sur PC, avant de toucher à la Vita, que le code de PES5.exe traduit en C par xboxrecomp ([adaptation-xboxrecomp.md](adaptation-xboxrecomp.md)) s'exécute correctement.

## Jalon 1 : atteint ✅

**Le démarrage du runtime Visual C++ de PES5, entièrement en code traduit, va jusqu'à `WinMain`, dès le premier lancement.**

```
Imports : 241 fonctions Windows, 108 implémentées
Lancement du point d'entrée traduit...
  -> KERNEL32.dll!GetVersionExA ... (149 appels de fonctions Windows)
=== JALON ATTEINT : WinMain(hInstance=0x00400000, hPrev=0, lpCmdLine="", nShowCmd=10) ===
  appels indirects au total : 198
```

En chemin, le code traduit a :
- initialisé le tas, les verrous, les variables d'environnement et les tables de caractères du runtime C ;
- exécuté les **constructeurs C++ globaux du jeu**.

Il n'y a eu aucun appel indirect non résolu et aucune instruction non traduite.

## Jalon 2 : la fenêtre du jeu, jusqu'à Direct3D ✅

Lancé avec `PES5_RUN_WINMAIN=1`, le `WinMain` traduit déroule le démarrage du jeu jusqu'à `Direct3DCreate8` :

1. `GetDriveTypeA`, puis lecture du registre `SOFTWARE\KONAMIPES5\PES5` → `installdir`, posé par le `.reg` du repack.
2. `CreateMutexA` / `GetLastError`, pour empêcher un double lancement.
3. `GetDC` / `GetDeviceCaps(BITSPIXEL)` pour connaître la profondeur de couleur de l'écran.
4. **`RegisterClassExA`** : classe `{FAD2F3FB-…}`, dont la procédure de fenêtre est la fonction 0x004017D0 du jeu.
5. **`CreateWindowExA`** : fenêtre « Pro Evolution Soccer 5 » de 660 × 523 pixels (640 × 480 plus les bordures). Pendant sa création, Windows appelle **la procédure de fenêtre traduite** via notre trampoline, et le jeu renvoie 19 messages à `DefWindowProcA`.
6. `CoInitialize`, `timeBeginPeriod`, puis la **boucle de messages** (`PeekMessageA` / `TranslateMessage` / `DispatchMessageA`, qui repasse par la procédure du jeu).
7. Relecture de `installdir`, puis `SetCurrentDirectoryA("..\Pro Evolution Soccer 5")`.
8. Dossier « Mes documents » via `SHGetMalloc` + `SHGetSpecialFolderLocation(CSIDL_PERSONAL)` + `SHGetPathFromIDListA`. La mémoire est ensuite libérée par **`IMalloc::Free` et `IMalloc::Release`, méthodes d'un objet COM fabriqué par l'hôte**.
9. Lecture des réglages `Documents\KONAMI\Pro Evolution Soccer 5\settings.dat`, ceux écrits par `settings.exe`.
10. `GetSystemMetrics(SM_CXSCREEN / SM_CYSCREEN)`.
11. **`Direct3DCreate8(220)`** (SDK DirectX 8.1) : premier appel non implémenté, prochain chantier.

Bilan : 316 appels indirects résolus, aucune instruction non traduite rencontrée, 195 des 241 imports implémentés.

## Jalon 3 : première image ✅ (17 novembre 2026)

**PES 5 affiche son écran de choix de la langue**, rendu par le code traduit à travers le relais Direct3D 8 : cadre, police, boutons, et « Français » présélectionné d'après le registre.

Pendant un test de 40 secondes, sans aucun arrêt :
- **plus de 2 100 images présentées**, soit plus de 50 images par seconde, chargement compris ;
- le seul échec Direct3D est `CheckDeviceFormat`, une sonde normale des formats disponibles.

La capture (`work/pes5/capture_00300.png`) reste dans `work/`, qui n'est pas publié, puisque c'est une image du jeu.

Déroulé après `Direct3DCreate8` :
1. `CreateDevice` 640 × 480 (A8R8G8B8, D24S8, traitement des sommets mixte), puis `Reset` à la résolution des réglages (1280 × 1024). Le plein écran demandé est forcé en fenêtré.
2. **DirectInput** (émulé) : énumération des claviers et des manettes, création du clavier, format de données, mode non exclusif au premier plan.
3. `CoCreateInstance(DirectSound8)` refusé : **le jeu continue sans son**.
4. **Threads et minuteurs** :
   - deux threads du jeu (0x0040F0D0, 0x0040F010) et trois threads du runtime C (`_threadstartex`, 0x008A14DC) ;
   - deux minuteurs périodiques de 16 ms et un minuteur ponctuel (0x00873180) qui se reprogramme à chaque image depuis le thread de minuteur de Windows ;
   - plus d'un million d'appels indirects.
5. D3DX (intégré à l'exe) lit `DisablePSGP` / `DisableD3DXPSGP`, puis `WSAStartup`, une nouvelle procédure de fenêtre (0x0040BD10) et les raccourcis clavier (simulés).
6. Images 1 à 60 : écran noir (chargement). À partir de l'image 300 : l'écran de choix de la langue, en attente d'une touche.

### Essayer soi-même

Le plus simple : double-cliquer sur **`lancer_pes5_pc.cmd`**, à la racine du projet.
- Le journal complet va dans `work/pes5/session.log`.
- **F11** dans le jeu enregistre une capture `work/pes5/capture_NNNNN.bmp`.

Ou, depuis `C:\Gxming\PS2VITA`, dans Git Bash :

```bash
PES5_RUN_WINMAIN=1 work/pes5/pes5_pc.exe game/PES5.exe
```

- Le clavier fonctionne quand la fenêtre a le focus : flèches, Entrée… Voir « Clavier » ci-dessous pour la correction du 17/11.
- Il n'y a pas encore de son, et la vidéo d'intro (DirectShow) n'est pas encore prise en charge.
- `PES5_SHOTS=300,1200` enregistre ces images en BMP dans `work/pes5/`.
- `PES5_FORMAT=4:3` (couche portable, `pes5_port.exe`) : image 4/3 d'origine au lieu du 16/9 ; c'est l'équivalent du
  fichier `format_4_3.txt` de la Vita.
- `PES5_TRACE_2D=5000` ou `PES5_TRACE_2D=4500-7500` (`pes5_port.exe`) : journalise les dessins 2D de ces images (une
  sur 60 pour une longue série) avec leur position, leur texture et les adresses de retour trouvées sur la pile du jeu.
  C'est ainsi qu'ont été trouvés le code du repère des joueurs et celui du texte défilant (voir portage-vita.md).
- `PES5_FULLSCREEN=1` autorise le vrai plein écran.

## Construction et lancement

Prérequis : les étapes de [adaptation-xboxrecomp.md](adaptation-xboxrecomp.md) (désassemblage, traduction, découpage dans `work/pes5/`).

**Raccourcis** (les étapes détaillées suivent) :
- `bash tools/pe2xrecomp/rebuild_all.sh` refait tout, du désassemblage à l'exe, en ~13 min.
- `bash runtime/pc/build_pc.sh` ne refait que le runtime et l'édition de liens.
- `REBUILD_GUEST=1 bash runtime/pc/build_pc.sh` recompile aussi les 51 lots du jeu.

```bash
# 1. Tables générées : dispatch (adresse -> fonction) et bouchons des cibles de saut inconnues
tools/venv/Scripts/python.exe -I tools/pe2xrecomp/gen_tables.py work/pes5/c/split work/pes5/gen
```

```bash
# 2. Compilation des 51 lots en Windows 32 bits (Zig, environ 1 min sur 12 cœurs)
ls work/pes5/c/split/part_*.c | xargs -P 12 -I{} sh -c 'b=$(basename {} .c); tools/venv/Scripts/python.exe -m ziglang cc -target x86-windows-gnu -O1 -std=gnu11 -w -c -I tools/research/xboxrecomp/templates/runtime -include work/pes5/gen/missing_decls.h {} -o work/pes5/obj32/$b.o'
```

```bash
# 3. Tables, runtime et édition de liens -> work/pes5/pes5_pc.exe
tools/venv/Scripts/python.exe -m ziglang cc -target x86-windows-gnu -O1 -c -I runtime/pc work/pes5/gen/dispatch_table.c -o work/pes5/obj32/dispatch_table.o
tools/venv/Scripts/python.exe -m ziglang cc -target x86-windows-gnu -O1 -c work/pes5/gen/missing_stubs.c -o work/pes5/obj32/missing_stubs.o
bash runtime/pc/build_pc.sh
```

```bash
# 4. Lancement (variables optionnelles, voir ci-dessous)
PES5_RUN_WINMAIN=1 PES5_TRACE_IMPORTS=1 work/pes5/pes5_pc.exe game/PES5.exe
```

| Variable | Effet |
|---|---|
| `PES5_RUN_WINMAIN=1` | continue dans `WinMain` au lieu de s'arrêter au jalon 1 |
| `PES5_TRACE_IMPORTS=1` | trace chaque fonction Windows appelée par le jeu, avec ses 3 premiers arguments |
| `PES5_TRACE_FILES=1` | trace chaque ouverture de fichier, et indique si elle passe par le bac à sable |
| `PES5_TRACE_MESSAGES=1` | trace chaque message reçu par la procédure de fenêtre du jeu |

Compilateur : **Zig 0.17.1** (paquet pip `ziglang` dans `tools/venv`), cible `x86-windows-gnu`. Il embarque Clang et les en-têtes Windows de MinGW, sans installation système.

## Comment ça marche (`runtime/pc/`)

| Fichier | Rôle |
|---|---|
| `host.h` | plan mémoire du jeu, conversions d'adresses `G2H`/`H2G`, lecture des arguments `ARG(n)`, retour `STDCALL_RET` |
| `host_main.c` | réserve 256 Mo, charge l'en-tête et les sections de l'exe à leur adresse, crée un faux TEB (`fs:`) et la pile du jeu, branche les imports, lance `xbe_entry_point`, et attrape les plantages en traduisant l'adresse fautive en adresse du jeu |
| `host_runtime.c` | registres x86, dispatch des appels indirects, `cpuid` (Pentium III : MMX + SSE, sans SSE2 ni 3DNow!), arrêts bruyants (instruction non traduite, saut inconnu…), `setjmp`/`longjmp` |
| `host_heap.c` | tas et `VirtualAlloc` du jeu, dans la mémoire du jeu (allocateur simple, à améliorer) |
| `host_win32.c` | kernel32, registre, temps ; table des imports, adresses synthétiques et fabrique d'objets COM (`host_com_object`) |
| `host_user32.c` | user32 / gdi32 : classes et fenêtres, **trampoline de procédure de fenêtre**, boucle de messages, clavier, écran |
| `host_files.c` | fichiers avec **bac à sable**, dossiers spéciaux (`SHGet…`), `IMalloc`, COM de base (`CoCreateInstance` journalisé, pas encore servi) |
| `host_d3d8.c` / `host_d3d8.h` | **relais Direct3D 8** vers le vrai `d3d8.dll` : enveloppes d'objets, `Lock` avec tampons miroirs, `CreateDevice`/`Reset` (fenêtré forcé, FPU préservée), `Present` (compteur, captures) |
| `gen_d3d8_relay.c` | **généré** par `tools/pe2xrecomp/gen_d3d8_relay.py` à partir de `d3d8.h` : 196 relais de méthodes (12 interfaces, 250 méthodes, dont 55 écrites à la main) |
| `host_dinput8.c` | **DirectInput 8 émulé** : clavier (état réel des touches si la fenêtre a le focus), souris ; réutilisable sur Vita |
| `host_net.c` | ws2_32 (importé par numéros : table des ordinaux) et iphlpapi : sockets relayés, DNS et cartes réseau indisponibles (hors ligne) |
| `build_pc.sh` | compile le runtime, recompile le lot du point d'entrée avec le crochet `WinMain`, lie le tout |

**Mémoire du jeu** (adresses du jeu ; adresse hôte = adresse du jeu + `g_xbox_mem_offset`) :

| Zone | Adresses |
|---|---|
| garde contre NULL (non engagée) | 0x00000000 – 0x0000FFFF |
| image de PES5.exe | 0x00400000 – 0x03C1A008 |
| tas | 0x04000000 – 0x0BFFFFFF |
| `VirtualAlloc` | 0x0C000000 – 0x0DFFFFFF |
| pile du thread principal | 0x0E000000 – 0x0E0FFFFF |
| faux TEB / PEB | 0x0E200000 / 0x0E201000 |
| adresses synthétiques des imports | 0xFE000000 + 4 × n° (pas de mémoire derrière) |

**Imports**
- Au chargement, chaque case de l'IAT reçoit une adresse synthétique.
- Le code traduit appelle `call [case]` → `RECOMP_ICALL` → `recomp_lookup_kernel` → notre fonction.
- Comme l'hôte est en **32 bits**, les structures Windows rangées dans la mémoire du jeu (sections critiques, `OSVERSIONINFO`, `CPINFO`…) ont la bonne disposition : on passe `G2H(adresse)` aux vraies fonctions Windows.
- Une fonction non écrite arrête le programme avec son nom et ses arguments, ce qui permet d'avancer par itérations.

**Écart volontaire** : `GetVersionExA` annonce Windows XP SP2, l'époque du jeu.

**Rappels du système vers le jeu** (`host_call_guest`, dans `host_runtime.c`) :
- On sauvegarde les registres x86, on empile les arguments et une adresse de retour sentinelle sous la pile courante du jeu, puis on appelle la fonction traduite. Ensuite on vérifie qu'elle a dépilé ses arguments (`__stdcall`) et on restaure l'état.
- La procédure de fenêtre passe par là : notre vraie classe Windows pointe vers `host_wndproc`, qui retrouve la procédure du jeu par fenêtre ou par classe.
- Les messages dont `lParam` pointe vers une structure (`WM_CREATE`, `WM_GETMINMAXINFO`, `WM_WINDOWPOSCHANGING`, `WM_NCCALCSIZE`, `WM_SIZING`…) sont recopiés dans la mémoire du jeu à l'aller et au retour. `DefWindowProcA` fait la conversion inverse.

**Objets COM fabriqués par l'hôte** (`host_com_object`) :
- L'objet vit dans la mémoire du jeu. Son premier mot pointe vers une table de méthodes, elle aussi dans la mémoire du jeu, dont chaque entrée est une adresse synthétique.
- Une seule table est créée par interface. Les méthodes sont des fonctions `__stdcall` avec `this` en premier argument.
- Premier client : `IMalloc`. **Direct3D 8, DirectInput 8 et DirectSound 8 utiliseront le même mécanisme.**

**Ce qui ne touche jamais le système de l'utilisateur** :
- registre : écritures ignorées ;
- fichiers : écritures redirigées vers `work/pes5/sandbox/<lecteur>/<chemin>`, avec copie préalable si le fichier existe. Les suppressions ne visent que le bac à sable ;
- raccourcis globaux (`RegisterHotKey`) et réglages `SystemParametersInfoA` en écriture : ignorés ;
- boîtes de message : écrites dans le journal au lieu d'être affichées.

### Clavier : diagnostic et correction (17 novembre 2026)

Symptôme : aucune touche ne fonctionnait.

Diagnostic, avec des compteurs sur toutes les voies de lecture :
- **Où le jeu lit le clavier.** Uniquement par `GetDeviceState(256)`, une fois par image, depuis le thread principal (`sub_004084C0`). `GetKeyState` ne sert qu'aux boutons de la souris.
- **Ce qu'il fait de l'état reçu.**
  - `sub_00408460` ne tient compte d'une touche que si son code DIK est inférieur à un compteur (`+0x216C` dans l'objet clavier du jeu).
  - Ce compteur est rempli par le **rappel d'`EnumObjects`** (`loc_00409B9D`), qui retient le plus grand code DIK énuméré avec `guidType = GUID_Key`.
  - Mon émulation n'énumérait rien : le compteur restait à 0 et toutes les touches étaient ignorées.

Correction : `EnumObjects` énumère les **110 touches** d'un clavier 105 touches, comme le vrai DirectInput (`GUID_Key`, `dwOfs` = code DIK, type bouton, nom de touche donné par Windows).

Vérification par touches scriptées :
1. 2 × flèche bas : « Français » → « Deutsch » → « Italiano ».
2. Entrée : écran suivant, « *Cartella 1 — Controllo Hard disk in corso…* », la vérification des sauvegardes.
3. Arrêt ensuite sur une fonction non traduite (0x00AC233E), notée pour la prochaine traduction.

### Jalon 4 : écran titre ✅ (17 novembre 2026)

Après intégration de la fonction 0x00AC233E (deuxième passage de `rebuild_all.sh`), avec une seule touche scriptée (Entrée sur « Français »), le jeu enchaîne sans arrêt, en français :
1. « Répertoire 1 — Vérification Disque dur… » ;
2. « Charger le fichier option — Fichier option chargé. » (options lues dans `Documents\KONAMI\Pro Evolution Soccer 5`, en lecture seule) ;
3. la vidéo d'intro est sautée, car `CoCreateInstance(FilterGraph)` est refusé et le jeu continue ;
4. le logo KONAMI en fondu ;
5. **l'écran titre** : jaquette de PES 5, « APPUYER SUR UNE TOUCHE », « © 2005 KONAMI ».

Aucune écriture dans le bac à sable à ce stade.

### Plantage au chargement du match : tables de `switch` > 256 entrées (17 novembre 2026)

Symptôme (ton test) : arrêt au chargement du match, sur un « appel indirect vers 0x00AC1BAF : aucune fonction traduite ».

Diagnostic :
- 0xAC1BAF est un `case` (`mov eax, 0x2300 ; ret`) du `switch` de `sub_00AC1AE0`, dont la table commence en 0xAC1BD0.
- Le registre d'index valait **381** au moment de l'arrêt, mais le traducteur de xboxrecomp **plafonne les tables à 256 entrées**.
- Les cas au-delà n'ont pas de `goto` correspondant : le code traduit tente alors un saut dynamique, qui échoue, puisque ce `case` n'est pas une fonction.

Correction :
- `pe_adapter._raise_jump_table_cap(2048)` relève le plafond au lancement : `Lifter._read_jump_table(_backward)`, et `discover_jump_table_entries` recompilée avec `4 * 2048`.
- La lecture d'une table reste bornée par sa première entrée hors de la fonction.
- Résultat : `sub_00AC1AE0` passe de « 256 entries, 32 targets » à « **427 entries, 36 targets** ».

Faux pas évité : déclarer ces `case` comme des fonctions (le seed 0xAC1BAF a été retiré).

Outil d'enquête ajouté : `tools/pe2xrecomp/find_entry_candidates.py` recense les adresses de code référencées qui ne sont pas des débuts de fonction. C'est utile pour comprendre une zone, mais trop bruité pour ajouter des seeds en masse.

`SKIP_DISASM=1 bash tools/pe2xrecomp/rebuild_all.sh` refait tout sauf le désassemblage (~6 min).

### Vers le match : mémoire et pointeurs de fonctions (17 novembre 2026)

Menus atteints par touches scriptées : titre → menu principal (MATCH, LIGUE DES MASTERS, LIGUE, COUPE…) → « SÉLECTIONNER MODE » → Démarrage express 1J → « Choisir une équipe ».

**Tas épuisé** (« 524 288 octets demandés ») :
- Cause : mon allocateur provisoire ne recyclait pas les blocs de plus de 1 Ko, et gardait les copies miroirs de toutes les textures.
- Corrections :
  - `host_heap.c` est réécrit : blocs avec en-têtes de bornage, classes par puissance de 2, fusion des voisins libres, et restitution de la fin du tas.
  - Les copies miroirs Direct3D sont libérées à l'`Unlock`, sauf pour les ressources `D3DUSAGE_DYNAMIC`.
  - La mémoire du jeu sur PC passe à 512 Mo (tas de 320 Mo).

**Rappel non traduit (0x0053FE90)** :
- C'est une vraie fonction, passée par `push offset` (rappel). Le désassembleur l'avait écartée car elle tombe dans l'étendue erronée d'une autre fonction (`sub_0053FE57`, 10 Ko).
- Le nouvel outil `tools/pe2xrecomp/find_imm_entries.py` recense les adresses de code utilisées comme constantes (`push` / `mov [x]`) qui ne sont pas des débuts de fonction. Il les filtre : alignement sur 16, pas un nombre rond, première instruction de prologue.
- Il en trouve **48**. Trois faux positifs au code incohérent sont écartés (0x640080, 0x650030, 0x6C0030), et les **45 autres** sont ajoutés aux points d'entrée : enveloppes `mov al, n ; jmp commun`, destructeurs `atexit`, rappels…
- `tools/pe2xrecomp/find_table_entries.py` (tables de pointeurs dans `.rdata`/`.data`) ne trouve, lui, aucune entrée manquante dans 735 tables.

### Jalon 5 : un match se joue ✅ (17 novembre 2026)

Après la retraduction avec ces points d'entrée (28 966 fonctions), le parcours scripté va jusqu'au bout, sans aucun arrêt en 4 minutes (14 100 images) :
1. démarrage express 1J ;
2. Autriche – Autriche, choisie par défaut des deux côtés ;
3. écran de composition (4-4-2) ;
4. **coup d'envoi**, puis **plus de 10 minutes de jeu** (« 1ère 10:34 », 0-0), joué par l'IA puisque personne ne touche au clavier.

On voit le radar, les noms des joueurs, les panneaux publicitaires, une touche avec le juge de ligne, et la tribune avec le public.

**Validé à la main le 17/11/2026 : un match entier joué au clavier, sans souci.**
- 64 200 images (~18 min), 564 millions d'appels indirects ;
- aucun arrêt, et aucune erreur Direct3D hors sondages de formats ;
- sortie propre par `ExitProcess(0)` ;
- le jeu a enregistré son fichier d'options (`save/folder1/KONAMI-WIN32PES5OPT`, 1,2 Mo) et `settings.dat` **dans le bac à sable** : les vrais fichiers de l'utilisateur sont intacts.

**Défaut de rendu connu** : la pelouse est uniforme (kaki), sans ses bandes de tonte.

### Jalon 6 : le son ✅ (17 novembre 2026)

Ce que fait le jeu (`sub_0040FE90`) : il ne se sert de **DirectMusic que pour mettre en place sa sortie audio**.
1. `CoCreateInstance(DirectMusicLoader)` et `CoCreateInstance(DirectMusicPerformance)` ;
2. `Performance8::InitAudio` (méthode n° 44), qui fournit le **DirectSound** du jeu ;
3. `GetDefaultAudioPath` (n° 51) → `AudioPath::GetObjectInPath(DMUS_PATH_PRIMARY_BUFFER, IID_IDirectSound3DListener)` → `Listener::GetAllParameters`.

Le son lui-même est **décodé par le jeu** (CRI ADX, dans le code traduit), puis écrit dans des tampons DirectSound en flux : 64 Ko mono et 128 Ko stéréo, à 44,1 kHz.

Ce qui a été écrit :
- **`host_dsound.c`, DirectSound 8 émulé** (et non relayé, pour servir aussi sur Vita) :
  - les tampons vivent dans la mémoire du jeu, et `Lock` renvoie directement leur adresse ;
  - **un mixeur portable** (`host_audio_mix`, C pur) gère volume et balance en centièmes de dB, le changement de fréquence par interpolation linéaire, la lecture en boucle ou unique, et les notifications (`IDirectSoundNotify`).
- **`host_dmusic.c`, DirectMusic minimal** : Loader, Performance (`InitAudio`, `GetDefaultAudioPath`), AudioPath (`GetObjectInPath` → écouteur 3D) et écouteur 3D (`GetAllParameters`). Le tampon 3D est accepté sans effet.
- **`gen_com_stubs.c`**, généré par `tools/pe2xrecomp/gen_com_stubs.py` à partir de `dmusici.h` et `dsound.h` : des tables complètes dont chaque méthode non écrite **dépile exactement ses arguments**, se signale une fois dans le journal et renvoie `E_NOTIMPL`. Seule `PChannelInfo` est appelée à ce jour, et le jeu s'en passe.
- **`host_audio_pc.c`, la sortie PC** : waveOut 44,1 kHz stéréo, 6 tampons de 1 024 trames. Sur Vita : `runtime/vita/host_audio_vita.c` (`sceAudioOut`).
- Depuis le 24/11/2026, `host_dsound.c`, `host_dmusic.c` et `host_dmsynth.c` sont dans `runtime/common/`, communs avec la Vita (voir `docs/portage-vita.md`, « Le son »).

Contrôle sans écouter, avec `PES5_MUTE=1 PES5_WAV=work/pes5/test_son.wav` :
- silence pendant la langue, les sauvegardes et le logo ;
- un son bref à la validation ;
- **puis de la musique continue sur l'écran titre** : volume moyen de 3 000 à 5 000, 1 400 à 4 000 passages par zéro par seconde.

| Variable | Effet |
|---|---|
| `PES5_MUTE=1` | pas de sortie audio (le mixeur tourne quand même au rythme réel) |
| `PES5_WAV=fichier.wav` | enregistre le son mixé (chemin rendu absolu au lancement) |
| `PES5_TRACE_SOUND=1` | journalise la création des tampons et les notifications |

### La pelouse : pas de défaut de rendu (17 novembre 2026)

Constat de départ : sur quelques captures de match, la pelouse paraissait d'un kaki uniforme, sans bandes de tonte.

Enquête, avec les outils décrits juste après :
- **La pelouse est un seul dessin** (1 845 triangles, shader de sommets 0x3 : couleur = couleur des sommets × `c72`, coordonnées de texture lues dans le tampon). Sa texture d'herbe (256×256, 4 niveaux) est correcte, ses mipmaps aussi.
- Elle est suivie de **4 voiles noirs transparents à environ 14 %** (shader 0x5 : alpha = `dot(position, c75)`). Ce sont les mêmes dans toutes les parties.
- **Sur 14 matchs lancés, 12 ont une pelouse correcte** (verte, grain d'herbe, bandes de tonte). La liste des dessins, les constantes, les couleurs des sommets et le post-traitement final sont identiques d'une partie à l'autre.
- Dans les 2 parties « kaki », **le jeu dessine en plus, en dernier, un objet transparent centré sur la caméra** : 22 triangles, texture 128×128, brouillard linéaire de 512 à 24 263, vue réduite à 0,2. Il voile la pelouse ; vue de près, celle-ci garde son grain.
- **L'utilisateur confirme que l'aspect de la pelouse dépend du stade** dans le jeu. Le stade du match amical est tiré au hasard, ce qui explique l'alternance d'une partie à l'autre.

Conclusion : **c'est l'apparence propre à certains stades, pas une erreur du relais Direct3D**. Rien n'a été modifié dans le rendu. Une comparaison avec le jeu d'origine, sur le même stade, permettrait d'en être tout à fait sûr.

### La manette ✅ (17 novembre 2026)

Ce que fait le jeu (code retrouvé par désassemblage) :
- il énumère les manettes (`EnumDevices`, classe 4) et lit leur **état complet** (`c_dfDIJoystick2`, 272 octets) ;
- son rappel d'`EnumObjects` (`sub_00408620`) compte les axes, les boutons, les chapeaux et les curseurs ;
- **`sub_00408970` numérote lui-même les commandes** : 0/1 axe Y −/+, 2/3 axe X −/+, puis les boutons à partir de 4, puis Z, Rx, Ry, Rz et les curseurs deux par deux, puis 4 directions par chapeau. Axes de 0 à 65535 (centre 32768), zone morte 0,5 ;
- **`settings.dat`** (écrit d'ordinaire par `settings.exe`) donne, pour chaque périphérique repéré par son GUID d'instance DirectInput, un **port** (joueur 0 à 7, 0xFF = aucun) et les **24 commandes PS2** : Select L3 R3 Start, croix, L2 R2 L1 R1, △ ○ × □, sticks. Un périphérique sans port est ignoré (`sub_00408060`).

Ce qui a été écrit :
- **`host_pad.h`**, une interface portable « manette virtuelle » (état au format XInput). Sur PC elle est remplie par **XInput** (`host_pad_pc.c`, jusqu'à 4 manettes) ; sur Vita, ce sera `sceCtrl`.
- **`host_dinput8.c`** présente chaque manette **comme une manette Xbox 360 vue par DirectInput** : axes X/Y (stick gauche), Z (gâchettes), Rx/Ry (stick droit), 10 boutons, la croix en chapeau. Elle gère `EnumObjects`, `GetCapabilities`, `GetProperty`/`SetProperty` (plage des axes), `Poll`, `Acquire`, et le débranchement.
- **`host_pes5_settings.c`** prépare, au lancement, la **copie du bac à sable** de `settings.dat` (le fichier de l'utilisateur n'est jamais modifié) :
  - une entrée par manette virtuelle, avec la disposition ci-dessous ;
  - **la première manette branchée devient le joueur 1**, le clavier le joueur suivant ; sans manette, le clavier reste le joueur 1 ;
  - la somme de contrôle est recalculée.

Disposition (celle de settings.exe pour une manette Xbox) :

| PS2 | Manette | PS2 | Manette |
|---|---|---|---|
| × | A | L1 / R1 | LB / RB |
| ○ | B | L2 / R2 | gâchettes LT / RT |
| □ | X | Select / Start | Back / Start |
| △ | Y | L3 / R3 | clic des sticks |
| croix | croix | sticks | sticks |

Vérifié par essais automatiques avec une manette simulée :
- menus parcourus à la croix, puis au stick gauche ;
- **match atteint et joué avec la manette seule** ;
- le clavier fonctionne toujours quand une manette est branchée (les menus acceptent tous les joueurs).

Premier essai de l'utilisateur avec une vraie manette : la manette est reconnue (joueur 1), mais le jeu s'arrête au chargement du match sur un **appel indirect vers 0x00961220, fonction jamais atteinte jusque-là**. Cause sans lien avec la manette. Cette fonction et sa voisine dans la même table de pointeurs (0x009613E0, table en 0x00D814E0) sont ajoutées aux graines, puis tout le jeu est retraduit. Un match automatique de 11 700 images passe sans arrêt.

**Confirmé par l'utilisateur avec une vraie manette : menus et match, tout fonctionne.**

Limite : seules les manettes **XInput** sont vues (Xbox et compatibles). Une manette uniquement DirectInput (vieil adaptateur PS2, certaines manettes génériques) ne l'est pas.

| Variable | Effet |
|---|---|
| `PES5_PAD="400:A,500:DOWN:10,…"` | appuis scriptés sur la manette 0 (A B X Y LB RB BACK START LS RS UP DOWN LEFT RIGHT LT RT LSUP LSDOWN LSLEFT LSRIGHT RSUP…) |
| `PES5_PAD_FAKE=1` | la manette 0 existe sans matériel (implicite avec `PES5_PAD`) |
| `PES5_PAD_PORTS=0` | ne touche pas à `settings.dat` |

### Outils de diagnostic Direct3D

Ajoutés pour l'enquête sur la pelouse. Ils sont générés dans le relais (`gen_d3d8_relay.py`) ou écrits dans `host_d3d8.c`.

| Variable | Effet |
|---|---|
| `PES5_TRACE_D3D_FRAME=N` | journalise **tous les appels de l'image N avec leurs arguments**, numérote les dessins, et ajoute : la description des textures liées, les matrices (`SetTransform`), les constantes de shader (`c58 = x y z w`), la description des tampons de sommets liés |
| `PES5_DUMP_TEX=1` | avec la trace : écrit les textures liées (3 premiers niveaux) en DDS, `work/pes5/tex_<objet>_<niveau>.dds`, lisibles par Pillow |
| `PES5_DUMP_VB=1` | avec la trace : écrit les tampons de sommets liés (hors pool par défaut), `work/pes5/vb_<objet>.bin` |
| `PES5_DUMP_SHADERS=1` | écrit chaque shader créé, `work/pes5/shader_<vs\|ps>_<poignée>.decl/.code` ; à désassembler avec `tools/scripts/vs11_disasm.py` |
| `PES5_SKIP_DRAW=a-b` | n'exécute pas les dessins a à b de chaque image |
| `PES5_SKIP_VS=h` | n'exécute pas les dessins faits avec le shader de sommets h |
| `PES5_SKIP_PLAN="6601:vs5,6603:1-9"` | sauts limités à certaines images. Le jeu n'est pas déterministe d'un lancement à l'autre (caméra, conditions du match) : on compare donc deux images **voisines d'une même partie** |

Séquence qui mène à un match amical (vue de diffusion vers l'image 5 000) :

```bash
K="400:RETURN,2300:RETURN,2600:RETURN,2900:DOWN,3050:RETURN"; for f in $(seq 3300 180 6000); do K="$K,$f:RETURN"; done
PES5_RUN_WINMAIN=1 PES5_MUTE=1 PES5_KEYS="$K" PES5_SHOTS=5600 PES5_TRACE_D3D_FRAME=5600 work/pes5/pes5_pc.exe game/PES5.exe > work/pes5/run.log
```

### Effets sonores : le synthétiseur DirectMusic ✅ (17 novembre 2026)

Constat : musique et commentaires fonctionnaient, mais **ni les bruits des menus, ni ceux du terrain (sifflet de l'arbitre…)**. Ces effets ne passent pas par les flux ADX : PES5 les joue avec **le synthétiseur DLS de DirectMusic**, comme des notes d'instruments.

Pourquoi c'était muet, en deux temps :
1. `Performance::PChannelInfo` renvoyait `E_NOTIMPL` : le jeu n'obtenait pas le port du synthé.
2. Sans **réverbération « Waves Reverb »**, tout le système d'effets se coupe. `sub_0040EF40` demande `AudioPath::GetObjectInPath(…, GUID_DSFX_WAVES_REVERB, IID_IDirectSoundFXWavesReverb8)`, puis `GetAllParameters` et `SetAllParameters` (2 000 ms). Au moindre échec, il remet à zéro l'interrupteur global **0xE95390**, que testent presque toutes les fonctions d'effets.

Ce que fait le jeu une fois ces deux points réglés :
- **Chargement** : il télécharge dans le port 85 échantillons DLS (PCM 16 bits mono, de 4 000 à 44 100 Hz) et 138 instruments. Chaque instrument a une seule région, avec une note de référence, une boucle éventuelle (ambiances) et une enveloppe : relâchement souvent de 40 s, c'est-à-dire « aller au bout du son », attaque lente pour certaines boucles.
- **Lecture** : il envoie des messages **MIDI immédiats** par `SendPMsg` : `PATCH` (choix de l'instrument), note-on `0x90` et note-off `0x80`, contrôleurs 7 (volume), 10 (panoramique) et 91 (réverbération), et pitch bend `0xE0`.

Ce qui a été écrit :
- **`host_dmsynth.c`, un synthétiseur DLS en C portable** :
  - `PortDownload` (AllocateBuffer, GetDLId, Download, Unload) analyse les tampons DLS : `DMUS_WAVE`, `DMUS_INSTRUMENT`, régions, `WSMP`/`WLOOP`, articulations DLS1 (`DMUS_ARTICPARAMS`) et DLS2 (connexions EG1) ;
  - 64 voix avec lecture à la bonne hauteur (note, accord fin, pitch bend, interpolation linéaire) ;
  - boucles DLS et enveloppe de volume DLS (attaque linéaire, déclin et relâchement linéaires en dB, maintien) ;
  - gain de vélocité, de volume et d'expression (courbes au carré, comme DLS), panoramique à puissance constante, pédale de maintien, groupes exclusifs, vol de voix ;
  - les tampons de téléchargement sont libérés quand le jeu les a déchargés **et** relâchés ;
  - le résultat est ajouté au mixeur DirectSound (`host_audio_mix` → `host_dmsynth_mix`).
- **`host_dmusic.c`** : l'objet réverbération (réglages conservés, pas encore appliqués), `PChannelInfo` et le graphe (`StampPMsg`).

Vérification par enregistrement (menus parcourus avec `PES5_KEYS`) :
- 12 notes jouées, toutes avec leur instrument ;
- l'effet de validation apparaît à 6,7 s, là où l'enregistrement était muet avant (crête 18 279) ;
- aucune saturation.

Le bilan du synthé est écrit dans le journal toutes les 46 s environ (`synthé : … notes …, voix actives …`).

**Confirmé par l'utilisateur, à l'oreille : tous les effets sonores sont bons, menus et match (sifflet, ballon, ambiances).**

Limite : la réverbération (CC91, que le jeu laisse à 0 dans les menus) n'est pas rendue.

**Touches scriptées** (essais automatiques) :
- `PES5_KEYS="400:DOWN,520:DOWN,640:RETURN:10"` donne pour chaque touche l'image de début, le nom de la touche (ou son code DIK) et, en option, le nombre d'images où elle reste enfoncée (6 par défaut).
- L'injection se fait dans l'état DirectInput, sans dépendre du focus.
- Noms reconnus : `ESCAPE RETURN SPACE UP DOWN LEFT RIGHT A C D E Q S W X Z TAB BACK`.

## Mécanismes ajoutés au jalon 3

- **Relais Direct3D 8**
  - Chaque objet D3D8 du jeu est un objet COM de l'hôte (`[table][vrai objet][infos]`). Une table de correspondance vrai objet → objet du jeu assure qu'un même objet garde la même adresse.
  - Les arguments sont convertis selon leur type : pointeurs de données avec `G2H`, objets avec désenveloppement, objets renvoyés avec enveloppement, et flottants passés bit à bit.
  - `Lock`/`LockRect` donnent au jeu un **tampon miroir dans sa mémoire**, recopié depuis le vrai à l'ouverture (sauf `DISCARD` ou écriture seule) et vers le vrai à `Unlock`. Les formats DXT sont gérés par blocs de 4 × 4.
- **Threads du jeu** : un vrai thread Windows par `CreateThread`, avec une pile et un faux TEB dans la mémoire du jeu. Les registres x86 sont déjà propres à chaque thread. Le tas du jeu est protégé par un verrou.
- **Rappels depuis des threads de Windows** (minuteur multimédia) : `host_ensure_guest_context` crée un contexte x86 au premier rappel.
- **Points d'entrée observés** :
  - Quand le runtime tombe sur une adresse de code sans traduction, il la note dans `work/pes5/seeds_observed.txt`.
  - `bash tools/pe2xrecomp/rebuild_all.sh` relance alors toute la chaîne (désassemblage avec ces seeds, traduction, découpage, tables, compilation : ~13 min).
  - Premier cas : `_threadstartex` (0x8A14DC), fusionné par le désassembleur avec la fonction précédente, qui se termine par un appel sans retour.

## Prochains jalons

1. **Jouer** : naviguer dans les menus, puis lancer un match, et corriger ce qui casse.
2. **Son** : DirectSound 8 (tampons → `waveOut`, ou relais vers le vrai DirectSound), puis DirectMusic.
3. **Vidéo d'intro** : DirectShow (`FilterGraph`) avec un décodeur MPEG-1, ou en la sautant.
4. ~~**Manette**~~ : fait le 17/11/2026 (voir « La manette »).
5. **Vers la Vita** : couche Direct3D 8 → OpenGL (vitaGL), en comparant les images avec ce relais.

## Choix faits pour Direct3D 8

Deux voies, complémentaires :
1. **Sur PC, passer par le vrai `d3d8.dll` de Windows.** Chaque objet D3D8 du jeu est un objet COM de l'hôte qui relaie vers le vrai objet. Il faut convertir les pointeurs, et prévoir des tampons dans la mémoire du jeu pour les `Lock`/`Unlock` de vertex buffers, index buffers et textures, puisque le jeu ne peut écrire que dans sa propre mémoire. C'est la voie la plus rapide pour **voir le jeu s'afficher sur PC** et valider tout le code traduit.
2. **Pour la Vita : une couche Direct3D 8 → OpenGL (vitaGL)**, en partant de celle de xboxrecomp, testable aussi sur PC avec OpenGL. La voie 1 servira de référence pour comparer les images.

Viendront aussi :
- les **threads** (`CreateThread`, `timeSetEvent`) : un thread hôte par thread du jeu, avec ses propres registres (TLS) et sa propre pile ;
- le **son** (`CoCreateInstance` de DirectSound 8 et DirectMusic, aujourd'hui refusé) ;
- la **vidéo d'intro** (DirectShow).
