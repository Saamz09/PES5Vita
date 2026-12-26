# Portage Vita : état des lieux et plan (17 novembre 2026)

Point de départ : la version PC (`runtime/pc/`) fait tourner tout le jeu à partir du code traduit, avec l'image, le son, le clavier et la manette, sur des matchs complets confirmés par l'utilisateur. Le portage Vita réutilise ce code traduit tel quel et remplace la couche « hôte » Windows par une couche Vita.

## Mesures faites sur PC

| Poste | Mesure | Conséquence pour la Vita |
|---|---|---|
| Image du jeu | 0x00400000 à 0x03C1B108 : **56 Mo**, dont 49 Mo de `.data` non initialisées (6,8 Mo de code x86, 2,6 Mo de données dans le fichier) | à réserver tels quels, aux mêmes adresses relatives |
| Tas du jeu (`host_heap.c`) | match complet de 14 100 images : **pic 41 Mo**, étendue 41 Mo | une réserve de 64 Mo laisse de la marge |
| `VirtualAlloc` et piles des threads | **5,2 Mo** | une réserve de 16 Mo suffit |
| **Espace mémoire du jeu au total** | environ **110 Mo** au lieu des 512 Mo réservés sur PC | tient dans la mémoire d'une application Vita, avec de la place pour vitaGL |
| Code traduit compilé pour ARM | lot 1 sur 51 : **compile sans modification** avec `arm-vita-eabi-gcc -O2`, en 79 s, pour 688 Ko de code | environ **35 Mo de code** au total, moins de 10 min de compilation sur 12 cœurs |
| Registres x86 émulés (`__thread`) | sur la Vita, chaque accès passe par `__emutls_get_address` : **5 329 appels dans ce seul lot** | premier chantier de performance (voir plus bas) |

Pas encore mesuré : la mémoire des textures et des tampons Direct3D, aujourd'hui gardée par le pilote du PC. Sur la Vita, elle sera prise par vitaGL. Il faudra la compter dans le relais avant de fixer le budget.

## Ce qui se réutilise tel quel

Ces parties sont déjà écrites en C portable :
- le code traduit (51 lots) et les tables de répartition ;
- le tas du jeu (`host_heap.c`) ;
- le mixeur DirectSound (`host_audio_mix`) et le synthétiseur DirectMusic DLS (`host_dmsynth.c`) ;
- l'émulation DirectInput et l'interface « manette virtuelle » (`host_pad.h`) ;
- la préparation de `settings.dat`, qui devient la création d'un fichier de réglages propre à la Vita.

## Ce qu'il faut écrire pour la Vita

| Couche PC | Remplacement Vita | Difficulté |
|---|---|---|
| bloc mémoire de 512 Mo (`VirtualAlloc`) | un bloc d'environ 128 Mo alloué par `sceKernelAllocMemBlock`, couvrant les adresses 0 à 0x08000000 du jeu | faible : il faut resserrer la carte mémoire de `host.h` |
| `host_audio_pc.c` (waveOut) | une boucle `sceAudioOut` en 44,1 kHz stéréo | faible |
| `host_pad_pc.c` (XInput) | `sceCtrlPeekBufferPositive` vers `HostPad` | faible |
| fichiers et bac à sable | données du jeu dans `ux0:data/pes5/`, sauvegardes à côté | moyenne : chemins Windows vers chemins Vita, `FindFirstFile` |
| `host_win32.c` (threads, événements, sections critiques, temps) | threads `sceKernel` (ou pthread de newlib), sémaphores, `sceKernelGetProcessTimeWide` | moyenne |
| registre, réseau, `user32` (fenêtre, messages) | réponses fixes ; pas de réseau ; une « fenêtre » virtuelle | moyenne |
| **relais Direct3D 8 vers le pilote** | **une implémentation de Direct3D 8 au-dessus de vitaGL** : états, textures (DXT, A8R8G8B8…), tampons, transformations, brouillard, éclairage fixe, et les **shaders vs.1.1** du jeu (36 shaders de sommets, 5 de pixels) à traduire en shaders GXM via vitaShaRK | **élevée : le plus gros chantier** |
| `host_main.c` (chargement de PES5.exe) | même principe : copier les sections de l'exe depuis `ux0:data/pes5/` | faible |

## Performances : la grande inconnue

La Vita a un processeur ARM Cortex-A9 à 444 MHz (jusqu'à 4 cœurs, dont 3 utilisables par une application), loin d'un PC. Sur PC, une session compte plus d'un milliard d'appels indirects. Les leviers, dans l'ordre :
1. **Les registres** ✅ (voir « Performances : premier passage ») : supprimer `emutls`. Les registres vivraient dans une structure par thread, accessible sans appel de fonction, ou dans des variables globales tant qu'un seul thread exécute du code du jeu.
2. **Les appels indirects** : la recherche dans la table de répartition (28 964 fonctions) ; un cache ou une table directe par adresse.
3. **Le code traduit** : `-O2`/`-O3`, Thumb-2 ou ARM, et des simplifications du traducteur (indicateurs du x86 calculés seulement quand ils servent).
4. **Le rendu** : regrouper les changements d'état avant vitaGL ; réduire la résolution interne si besoin (le jeu dessine en 640×480, l'écran de la Vita fait 960×544).

## Étapes proposées

1. **Premier démarrage** : construire un `eboot.bin` / `.vpk` avec le code traduit et une couche Vita minimale (mémoire, fichiers, threads, journal dans `ux0:data/pes5/journal.txt`), sans image ni son. Objectif : arriver à `WinMain`, puis à la création du périphérique Direct3D, comme le jalon 2 du PC.
2. **Premier écran** ✅ : le Direct3D 8 sur vitaGL, d'abord pour l'interface en 2D (écran de la langue, menus).
3. **Son et manette** : brancher `sceAudioOut` et `sceCtrl`. Les parties portables existent déjà.
4. **Le match** ✅ : la 3D, les shaders vs.1.1, le brouillard, les ombres.
5. **Les performances**, mesurées dès la première étape, puis optimisées.

## Étape 1 : premier démarrage (17 novembre 2026)

Organisation du code :
- **`runtime/common/`** contient le cœur commun au PC et à la Vita : `host.h` (avec deux plans mémoire, PC et Vita), `host_runtime.c` (registres, recherche des fonctions traduites, journal, arrêts), `host_heap.c` (tas du jeu), `host_pad.h`. Le tout s'appuie sur une petite interface système, **`host_os.h`** (verrous, temps, journal, fichiers de travail).
- **`runtime/pc/host_os_win.c`** implémente `host_os.h` pour Windows. Le reste du runtime PC n'a pas changé. Après le découpage, la version PC a été reconstruite et revérifiée (menus à la manette, mêmes mesures mémoire).
- **`runtime/vita/`** contient :
  - `host_os_vita.c` : verrous `sceKernelLwMutex` récursifs, temps `sceKernelGetProcessTimeWide`, journal dans `ux0:data/pes5/journal.txt` ;
  - `host_vita_main.c` : un bloc de 160 Mo pour la mémoire du jeu (`sceKernelAllocMemBlock`), le chargement de `PES5.exe`, un thread avec 32 Mo de pile hôte, le faux TEB et l'arrêt à `WinMain` ;
  - `host_vita_imports.c` : la table des imports, lue directement dans l'en-tête PE ;
  - `host_vita_kernel32.c` : `kernel32` réécrit en C. On y trouve les 33 fonctions appelées avant `WinMain` (mesuré sur PC : 149 appels), la page de code Windows-1252 (conversions, classes de caractères, majuscules et minuscules), les sections critiques sur verrous de l'hôte, le TLS, le temps et les chaînes ;
  - `build_vita.sh` et `make_livearea.py` : la construction du `.vpk`.

Construction :

```bash
bash runtime/vita/build_vita.sh
```

Le résultat est `work/pes5/vita/pes5.vpk` (identifiant `PESV00005`). Ses images LiveArea sont originales : du texte sur des bandes vertes.

Installation sur la Vita (HENkaku/Enso + VitaShell) :
1. copier `pes5.vpk` sur la console, par FTP ou USB depuis VitaShell, puis l'installer ;
2. créer le dossier `ux0:data/pes5/` et y copier **`C:\Gxming\PS2VITA\game\PES5.exe`**. C'est la copie de référence, celle qui a été traduite. Le `PES5.exe` du dossier du jeu, lui, contient les modifications de kitserver ;
3. lancer la bulle « PES 5 - portage ». Rien ne s'affiche encore : le programme s'arrête à `WinMain` et rend la main ;
4. lire `ux0:data/pes5/journal.txt` avec VitaShell (ou le copier sur le PC). Si l'étape est atteinte, il contient `=== JALON VITA ATTEINT : WinMain(...)`.

Pour aller au-delà de `WinMain` lors des étapes suivantes : créer un fichier vide `ux0:data/pes5/continuer`. *Depuis le 30 novembre 2026, c'est l'inverse : le jeu démarre normalement, et un fichier `ux0:data/pes5/arret_winmain` l'arrête juste avant `WinMain`, pour le débogage ; `continuer` ne sert plus.*

### Résultat sur une vraie Vita ✅ (17 novembre 2026)

**Jalon atteint du premier coup** : `=== JALON VITA ATTEINT : WinMain(hInstance=0x00400000, hPrev=0, lpCmdLine="", nShowCmd=10) ===`.
- **Mémoire** : les 160 Mo de mémoire du jeu ont été obtenus (en 0x86600000), ainsi que le thread avec 32 Mo de pile hôte.
- **Imports** : 241 fonctions Windows importées, dont 97 déjà écrites pour la Vita.
- **Exécution identique au PC** : **198 appels indirects** dans les deux cas, avec les mêmes registres à l'arrivée (`eax=00400000 ecx=00000065 edx=00000050 edi=FE000110`). Seule la pile diffère, puisque son adresse dépend du plan mémoire. Le code traduit et compilé pour ARM se comporte donc exactement comme sur PC, accès non alignés compris.
- **Temps** : 4,8 s du lancement à `WinMain`. Ce temps comprend la lecture de `PES5.exe` (10 Mo) sur la carte mémoire, la mise à zéro des 160 Mo et le démarrage du runtime C. À mesurer en détail plus tard.

## Étape 2 : jusqu'à Direct3D ✅ (17 novembre 2026)

But : entrer dans `WinMain` et aller jusqu'à `IDirect3D8::CreateDevice`, comme le jalon 2 du PC.

**La couche Windows devient portable : `runtime/port/`.** Le même code tourne sur la Vita et sur PC (`pes5_port.exe`, construit par `runtime/pc/build_port_pc.sh` avec le plan mémoire de la Vita). On peut ainsi le mettre au point sans la console. Il repose sur `host_os.h`, élargi aux fichiers 64 bits, aux dossiers, aux dates, à la mémoire du jeu et au thread à grande pile. Cette interface est implémentée par `runtime/pc/host_os_win.c` et `runtime/vita/host_os_vita.c` (`sceIo`, `sceRtc`, `sceKernel`).

| Fichier | Contenu |
|---|---|
| `host_port_imports.c` | table des imports (plusieurs tables de fonctions) |
| `host_port_kernel32.c` | système, pages de code, mémoire, TLS, sections critiques, **objets du noyau** (mutex, événements, sémaphores, attentes par sondage d'1 ms), temps |
| `host_port_files.c` | **chemins** : `C:\PES5\…` → `ux0:data/pes5/…`, `C:\Documents\…` → `ux0:data/pes5/sauvegarde/…`, le reste → `sauvegarde/autres/`. Il gère aussi les fichiers (64 bits, lectures « recouvrées » faites sur-le-champ), `FindFirstFile` avec jokers, les dossiers et le dossier courant |
| `host_port_user32.c` | **fenêtre virtuelle** : `WM_NCCREATE`/`WM_CREATE` à la création, puis `WM_ACTIVATEAPP`/`WM_ACTIVATE`/`WM_SETFOCUS`/`WM_SIZE` à l'activation, file de messages ; écran 960×544 en 32 bits ; `wsprintfA` |
| `host_port_system.c` | **registre simulé** (`installdir` = `C:\PES5\`, langues = 1 ; un fichier facultatif `registre.txt` peut ajouter des valeurs, la clé CD n'est jamais fournie), dossier « Documents », `IMalloc`, ole32 |
| `host_port_d3d8.c` | **objet `IDirect3D8`** : adaptateur, 8 modes (640×480 à 1024×768, X8R8G8B8/R5G6B5), formats, capacités reprises de la vraie carte du PC avec des textures limitées à 4096. `CreateDevice` marque l'étape |
| `host_port_main.c` | démarrage commun |

Résultats, identiques sur PC et sur Vita :
- `WinMain` lit `installdir`, crée sa fenêtre et reçoit l'activation. Il se place dans `C:\PES5` (`ux0:data/pes5`) et cherche `settings.dat` (absent : réglages par défaut). Puis il crée Direct3D et interroge modes, formats et capacités ;
- **`CreateDevice` est atteint sur la Vita** : tampon arrière 640×480 A8R8G8B8, fenêtré, profondeur D24S8, avec **345 appels indirects et les mêmes registres que sur PC** ;
- **temps sur la Vita** : 2,3 s jusqu'à `WinMain`, 2,7 s jusqu'à `CreateDevice`.

Boucle d'essai : `build_vita.sh`, puis copie de `eboot.bin` dans `D:\app\PESV00005\` (la Vita branchée en USB depuis VitaShell). On lance la bulle, puis on lit `D:\data\pes5\journal.txt`.

## Étape 3 : premier écran ✅ (18 novembre 2026)

**Le premier menu du jeu s'affiche sur la Vita** : l'écran de choix de la langue, identique à celui du PC, avec « Français » présélectionné (capture `capture_00300.bmp`).

### Le périphérique Direct3D 8 sur OpenGL (`runtime/port/host_port_d3d8_dev.c`)

Le même code sert sur la Vita (vitaGL) et sur PC (`pes5_port.exe`, fenêtre OpenGL de 960×544), ce qui permet de le mettre au point sans la console. `host_gl.h` choisit les en-têtes.
- **Ressources** : textures, surfaces, tampons de sommets et d'index dans une table ; objets COM `[vtable][n° de ressource]`, méthodes générées par `gen_com_stubs.py` puis remplacées une à une.
- **Textures** : une texture GL, plus une copie de chaque niveau dans la mémoire du jeu pour `LockRect`, envoyée à `UnlockRect` après conversion en RGBA8 (DXT envoyé compressé, R5G6B5 converti). Les surfaces de profondeur sont des renderbuffers `GL_DEPTH24_STENCIL8`.
- **Rendu** : tout se dessine dans des FBO, tampon arrière compris ; `Present` l'étire à l'écran en gardant le format 4:3. Ligne 0 de toute image = haut de l'image Direct3D.
- **Sommets** : les sommets déjà transformés (RHW) sont convertis en coordonnées de découpage sur le processeur, avec le décalage d'un demi-pixel de Direct3D. Les autres passent par les matrices du jeu (chargées transposées, avec une matrice de correction pour l'axe Y et la profondeur).
- **États** : profondeur, élimination des faces, test alpha, mélange, stencil, masque de couleur, brouillard ; étages de texture traduits en `GL_COMBINE`. vitaGL gère tout cela : sources, opérandes, échelles ×2/×4, couleur constante (vérifié dans ses sources).
- **Pas encore** : les shaders de sommets et de pixels (dessins ignorés et signalés une fois), donc la 3D des matchs.
- **Captures** : `captures.txt` (dans `ux0:data/pes5/`) donne des n° d'images, par exemple `300,900`, à enregistrer en BMP à côté du journal.

### Ce que la Vita demande en plus

- **`libshacccg.suprx`** : vitaGL compile ses shaders sur la console avec ce module de Sony. On l'extrait de sa propre Vita avec **ShaRKBR33D** (Rinnegatamante), qui l'écrit dans `ur0:data/libshacccg.suprx`. vitaGL ne le cherche que là et dans `ur0:data/external/`. Sans lui, le portage s'arrête proprement avec un message dans le journal.
- **`vglInitExtended` ne renvoie pas un succès** : `GL_TRUE` veut dire que la résolution demandée était trop grande et a été réduite. Le premier essai s'arrêtait à tort sur ce point.
- **Mémoire principale** (mesurée avant vitaGL : 103 Mo libres sur la console, en plus des 112 Mo de CDRAM) : mémoire du jeu 160 Mo, tas C 24 Mo, pile du thread principal 32 Mo ; vitaGL prend le reste moins une réserve de 32 Mo pour les piles des threads créés ensuite (2 Mo chacune, `HOST_THREAD_STACK`). Avec 4 Mo par thread et une réserve de 16 Mo, le 5e thread du jeu ne pouvait pas être créé.
- **Mesure des piles** : chaque thread remplit le bas de sa pile d'un motif ; le journal donne la profondeur atteinte. Thread principal : **36 Ko utilisés sur 32 Mo** au menu. Sa pile pourra être réduite, ce qui rendra près de 28 Mo.
- **Threads** : créés par pthread, pour que les registres x86 émulés (`__thread`, donc emutls sur la Vita) soient propres à chaque thread ; vérifié au démarrage (« Variables propres à chaque thread : séparées (ok) »). Les minuteurs multimédia passent tous par un seul thread, comme sous Windows (un thread par minuteur épuisait la mémoire).
- **Journal** : un verrou par ligne ; sans lui, les lignes des threads s'entremêlaient caractère par caractère sur la Vita.
- **Langue** : la couche se présente comme un Windows français (LCID 0x040C).

### Les threads du son tournaient à vide (aussi sur PC)

Sur la Vita, le jeu restait bloqué après l'ouverture de `0_SOUND.AFS`. Le **chien de garde** ajouté pour l'occasion (`host_port_kernel32.c`) a donné la réponse. Si aucune image ne sort pendant 4 s, il écrit pour chaque thread du jeu ce qu'il attend (objet, section critique et son détenteur, Sleep, suspension), son état pour la Vita (en cours, prêt sans cœur libre, en attente ; priorité, cœur) et le temps de calcul consommé. `PES5_VEILLE=1` force ces rapports sur PC.

Les trois threads du son de PES5 consommaient **chacun 100 % d'un cœur**, ce qui occupait les trois cœurs laissés au jeu par la Vita. Sur PC, cela passait inaperçu. Deux fonctions de Windows étaient mal imitées :
- **`SuspendThread`** : le thread de mixage (`sub_00872A60`) se suspend lui-même après chaque tour, et le minuteur le relance par `ResumeThread`. Ignorer la suspension le faisait boucler. Le compteur de suspension est maintenant réel ; un thread qui se suspend lui-même attend vraiment.
- **`PulseEvent`** : les deux autres attendent un événement « manuel » que le minuteur déclenche par `PulseEvent`. Traité comme `SetEvent`, il restait signalé pour toujours. Il ne libère plus que les threads qui attendent à cet instant, puis repasse à zéro (un seul thread pour un événement automatique), comme sous Windows.

Sur PC, ces threads consomment désormais 0 ms, et le nombre d'appels indirects tombe de **35 millions à 250 000 toutes les 2 s** dans les menus.

### Résultats sur la Vita

- `vitaGL : prêt` avec 84 Mo de mémoire vidéo libre ; périphérique créé sur le SGX543MP4+, tampon arrière 640×480 affiché en 960×544.
- **Première image 7,8 s après le lancement** ; écran de la langue correct.
- **5,2 images/s** sur les 300 premières images, chargement compris (60 sur PC). C'est le prochain chantier (voir « Performances ») : d'abord mesurer la part du rendu et celle du code traduit, puis supprimer emutls.

Données copiées sur la Vita pour cette étape (`ux0:data/pes5/dat/`) : `0_*`, `e_*`, `f_*` et `opmov`, soit 1,3 Go. Les menus lisent `0_TEXT`, `E_TEXT`, `F_TEXT` et les trois `*_SOUND` ; les fichiers allemands, italiens et espagnols ne sont pas lus avec le jeu en français.

## Performances : premier passage (18 novembre 2026)

Mesures sur la Vita, à l'écran de la langue. Le journal donne le détail toutes les 300 images.

| Version | Images/s | Temps par image | Dont dessins | Dont reste (code du jeu, attentes) |
|---|---|---|---|---|
| Départ (`emutls` de libgcc, 333 MHz) | 5,2 (chargement compris) | environ 190 ms | non mesuré | non mesuré |
| `emutls` remplacé | 9,1 | 110,1 ms | 19,8 ms | 89,5 ms |
| 444 MHz, registres réservés, `-mtune=cortex-a9` | **19,4** | **51,7 ms** | 13,4 ms | 37,6 ms |

Les captures des images 300 et 900 sont identiques au pixel près à celles d'avant ces changements. Le premier affichage arrive après 6,5 s au lieu de 7,8 s, et `eboot.bin` passe de 22,3 à 15,5 Mo.

Ce qui a changé :
- **`host_emutls_vita.c`** remplace `__emutls_get_address` de libgcc (cinq appels imbriqués, une barrière mémoire, une liste chaînée). Le tableau de variables de chaque thread est rangé dans la case TLS `0xF0` de la Vita, lue à partir du registre `TPIDRURO`. Cela reste utile pour les variables `__thread` de la couche portable.
- **`gen_recomp_cpu.py`** produit, dans `work/pes5/gen/vita_inc/`, une copie de `recomp_types.h` où `r10` pointe sur un bloc de registres x86 propre au thread et où `r9` contient l'adresse de la mémoire du jeu. Le modèle d'origine et la version PC ne changent pas. Un accès à un registre émulé coûte désormais autant qu'une variable ordinaire (22,9 ns contre 23,0 ns, appel de mesure compris ; une variable `__thread` : 98,6 ns).
- **Règles à respecter avec `r9` et `r10`** : tous les fichiers C sont compilés avec `-include recomp_cpu_reg.h`, et tout changement de ces options impose `REBUILD_GUEST=1`. Chaque thread de l'hôte passe par `host_cpu_thread_run`, qui crée son bloc et rend les deux registres à pthread en sortant. Aucune bibliothèque ne doit rappeler du code qui touche à l'état du jeu.
- **Fréquences** : processeur 444 MHz, bus 222 MHz, processeur graphique 222 MHz, le temps que l'application tourne.

À suivre :
- le thread de rendu ne calcule que 78 % du temps : environ 11 ms par image sont donc des attentes. L'image dure presque exactement trois périodes de 16,7 ms, ce qui suggère que le jeu se cale sur son minuteur de 16 ms (hypothèse à vérifier). Si c'est le cas, passer sous 33 ms de calcul donnerait directement 30 images/s ;
- les dessins (13,4 ms pour un écran simple) : compter les appels et les changements d'état envoyés à vitaGL ;
- le code du jeu : profiler les fonctions les plus coûteuses ;
- ces mesures portent sur un menu. Celles qui comptent viendront du match, qui attend encore les shaders.

## La manette ✅ (18 novembre 2026)

**Sur la Vita, la manette fait avancer le jeu** : choix de la langue, saisie du nom sur le clavier à l'écran, enregistrement du fichier d'options (1,25 Mo dans `ux0:data/pes5/sauvegarde/`), logos, écran-titre (capture de l'image 1500) et menu principal, où l'option FERMER quitte proprement le jeu (confirmé par l'utilisateur). Sur PC, la même couche atteint le menu principal avec des appuis simulés (`PES5_PAD`).

- **`settings.dat`** : le jeu ignore tout périphérique sans « port », et ce fichier n'existait pas sur la Vita. `host_port_settings.c` l'écrit avant le lancement du jeu. La manette devient le joueur 1 ; le format et les règles sont partagés avec la version PC (`runtime/common/host_settings_dat.h`).
- **« Pas assez d'espace sur le disque dur »** : ce message venait d'un bug de chemins. Pour `C:` seul, `win_normalize` lisait au-delà de la chaîne ; la création du dossier de sauvegarde, faite élément par élément depuis le lecteur, échouait. Le dossier `autres/C` représente maintenant la racine du lecteur.
- **Journal** : une ligne identique n'est plus écrite que trois fois. Pendant un chargement, le jeu répétait `LoadLibraryA("d3d8.dll")` des centaines de fois, soit une centaine de lignes par seconde écrites sur la carte, alors que l'image restait figée plus de 12 s. Le gain sur ce chargement reste à mesurer.

Boutons : ✕ ○ □ △, L, R, Select, Start, croix et sticks correspondent à leurs équivalents PS2.

**L2, R2, L3 et R3** (30 novembre 2026, `runtime/vita/host_pad_vita.c`) : la Vita n'a ni gâchettes ni clics de sticks. `settings.dat` associe déjà L2/R2 aux gâchettes (axe Z, comme une manette Xbox 360) et L3/R3 aux clics des sticks. Sur la Vita, ces commandes viennent des surfaces tactiles :
- **L2 / R2** : surface tactile arrière, moitié gauche / moitié droite ;
- **L3 / R3** : coins bas de l'écran tactile, à gauche / à droite (15 % de la largeur, 25 % de la hauteur) ;
- un fichier `ux0:data/pes5/tactile_arriere_off.txt` coupe la surface arrière, si elle se déclenche en tenant la console ;
- le journal indique le réglage au démarrage, puis la première utilisation de chacune des quatre commandes.

Essayé sur la console : L2/R2 le 30 novembre 2026, L3/R3 le 1er décembre 2026. Tout fonctionne.

**Mise en veille** (essayée le 1er décembre 2026) : mettre la console en veille en pleine partie, puis la rallumer, fonctionne.

**Diagnostics** (30 novembre 2026) : `captures.txt` est renommé en `captures.txt.desactive` sur la Vita. Ces captures BMP bloquaient le jeu de 0,4 à 1,8 s chacune ; remettre le nom d'origine les réactive.

### Changer les touches (23 décembre 2026)

L'écran « Réglages des touches » des trois jeux n'accepte que la souris pour choisir le bouton à changer. Le portage répondait « position 0, aucun clic » : le changement était impossible. L'écran tactile sert maintenant de souris, bouton gauche enfoncé tant que le doigt est posé, sauf dans les deux coins de L3 et R3 (`host_os_pointer`, puis `host_port_user32.c`) :
- **survol avant le clic** : les jeux choisissent la ligne au survol, puis lisent le clic. Un doigt arrive et appuie en même temps ; PES 4 rangeait alors le bouton hors de sa table, dans l'identifiant de la manette, et l'écran restait bloqué. Le clic n'est donné que deux images après la position, et dure au moins autant ;
- **surface arrière** : tant qu'un doigt touche l'écran, et jusqu'à ce qu'elle soit relâchée, elle ne donne ni L2 ni R2. Sinon, la main qui tient la console choisirait L2 ou R2 à la place du bouton voulu ;
- **« Standard »** : la disposition d'usine des jeux est prévue pour d'autres manettes (Start sur L2, par exemple). `host_port_settings.c` la remplace en mémoire par celle du portage, avant le démarrage du jeu.

**Premier essai sur la console, dans PES 4 : échec.** Les 65 touchers sont bien arrivés, mais aucune touche n'a changé. Rejoués sur PC, ils montrent deux raisons :
- après le choix d'une ligne, le jeu attend un bouton et ignore tous les autres clics gauches, même sur « OK ». Seul un clic droit y renonce, et la Vita n'en avait pas ;
- les lignes font 3 mm de haut, et un toucher juste sous « OK » ne compte pas.

`host_port_touches.c` rend l'écran utilisable sans souris. Il lit dans la mémoire du jeu les zones cliquables et l'état de l'écran, donc il n'agit nulle part ailleurs :
- **à la manette** : la croix ou le stick gauche mène la flèche de ligne en ligne, ✕ clique. Le jeu voit pendant ce temps une manette au repos ;
- **au doigt** : un toucher vise la zone la plus proche, et un toucher pendant l'attente envoie d'abord le clic droit ;
- **boutons déjà tenus** : le ✕ du clic, ou un doigt posé derrière la console, ne compte comme nouveau bouton qu'une fois relâché puis appuyé de nouveau.

Essayé sur PC dans les trois jeux, à la manette simulée et avec des clics simulés : échange de deux boutons depuis les options et depuis la pause d'un match, « Standard », message du jeu quand une direction manque, changement de ligne pendant l'attente. L'échange est relu au lancement suivant dans PES 3 et PES 4.

Sur la console, le 23 décembre au soir : la croix change de ligne (PES 3) et ✕ sur « OK » referme l'écran (PES 3 et PES 4). Au quatrième essai de PES 4, le même soir, « Accélération » et « Commandes spéciales » ont été échangées (R1 et R2) dans le second écran, décrit ci-dessous, et l'échange est dans le fichier d'options. Dans le premier écran, aucun bouton n'a encore été changé sur la console.

« OK » mène à un second écran, « Configuration des touches », qui échange deux actions (tir, passe courte…) : ✕ sur la première, ✕ sur la seconde. Il est fait pour la manette et marche sans rien ajouter : échange et enregistrement vérifiés sur PC dans les trois jeux. C'est pour y aller d'un seul ✕ que la flèche du premier écran part de « OK ». La faire partir de la première ligne a été essayé et abandonné : un double appui sur ✕ y donnait ✕ à une autre ligne.

## La 3D des matchs ✅ (18 novembre 2026)

**La 3D du jeu s'affiche sur la Vita** : stade, public, panneaux, joueurs animés et interface, dans une scène de tir au but (captures des images 2700, 3600 et 4500). Aucune erreur de compilation de shader. Sur PC, la même couche affiche un match complet, de 534 dessins par shader par image, à 56 images/s.

Ce que le jeu demande, mesuré sur une image de match : environ 670 dessins et 47 000 triangles, 50 shaders de sommets vs.1.1 (une dizaine d'instructions différentes : `mov add mul mad dp3 dp4 max lit m4x4 m4x3 m3x3`, adressage relatif pour les squelettes), jusqu'à 9 flux de sommets, 6 combinaisons d'étages de texture. **Aucun shader de pixels n'est utilisé en match.**

- **`host_port_d3d8_shader.c`** traduit les jetons de chaque shader, à sa création, en un texte compilé par le pilote : GLSL 1.20 sur PC, Cg sur la Vita, avec le même corps. La position reçoit la correction déjà utilisée par le pipeline fixe (demi-pixel, axe Y, profondeur).
- **Programme de pixels** : avec un shader de sommets, vitaGL n'applique plus son pipeline fixe. Un programme est donc généré pour chaque combinaison d'étages de texture, de test alpha, de brouillard et de couleur spéculaire.
- **Tampons** : sommets et indices sont copiés dans des tampons du processeur graphique, seulement quand le jeu les a modifiés (`Unlock`). Sur les images mesurées, presque rien n'est renvoyé.
- **Mémoire** : garder une copie de chaque texture faisait déborder le tas du jeu au chargement d'un match (77 Mo sur 80). La copie est rendue après l'envoi, mais avec un délai de 16 textures, car le jeu relit le niveau 0 pour calculer les suivants.
- **Deux règles de Direct3D à reproduire** : une chaîne de niveaux incomplète est valide (sur PC : `GL_TEXTURE_MAX_LEVEL`, sinon texture noire), et un étage sans texture laisse passer la couleur courante.
- **Diagnostic** : `PES5_VS_SKIP="5602:5,5603:7+9"` saute des shaders à des images choisies, ce qui permet de comparer deux images voisines d'une même partie. Sur la Vita, les erreurs du compilateur de shaders vont dans le journal.

Mesures sur la Vita, scène de tir au but (par image) :

| Moment | Images/s | Temps | Dessins | Code du jeu et attentes | Dessins par shader |
|---|---|---|---|---|---|
| Premières images, shaders compilés à la volée | 8,2 | 122,5 ms | 61,5 ms | 58,2 ms | 171 |
| Régime établi | 14 à 15,5 | 65 à 71 ms | 11 à 12 ms | 52 à 58 ms | 174 à 244 |

Le thread de rendu calcule 86 à 90 % du temps : **c'est le code du jeu qui limite**, pas le processeur graphique. Un match complet, avec deux fois plus de dessins et 22 joueurs, n'a pas encore été mesuré sur la console.

À suivre : profiler le code du jeu, réduire le coût des changements d'état par dessin, et conserver les shaders compilés pour supprimer le blocage du premier affichage.

## Performances : second passage (23 novembre 2026)

But : accélérer le code du jeu, qui prenait 52 à 58 ms par image dans une scène de tir au but.

**Profileur** (`runtime/pc/host_port_profile.c`, PC seulement ; avec `PES5_PROFILE_LONGUES=22`, seules les images de 22 ms ou plus sont comptées, pour trouver la cause d'un arrêt, et leurs fonctions appelantes sont classées dans `profil_appels.txt` ; à lancer machine libre, car des essais en parallèle allongent les images) : `PES5_PROFILE=5000-7400` interrompt le thread principal à intervalles irréguliers de 0,5 à 1,5 ms (un `Sleep` se calerait sur le rythme du jeu), note la fonction traduite en cours et écrit `profil.txt`. En match, le coût est très étalé : 47 fonctions font la moitié du temps du jeu, 258 en font 80 %. En tête : `_ftol2` (6 %), puis un arrondi de la bibliothèque C (environ 4 % avec ses sous-fonctions) et des calculs de matrices de D3DX.

Ce qui a changé :
- **Registres gardés dans le processeur** : le code traduit est compilé avec `-fstrict-aliasing`, et les registres x86 sont déclarés `unsigned long` et `long` alors que la mémoire du jeu reste en `uint32_t` et `int` (`gen_recomp_cpu.py`). GCC sait alors qu'une écriture en mémoire du jeu, toujours faite par un accès `volatile`, ne touche pas `eax` ou `esp`. Il les garde dans de vrais registres au lieu de les relire après chaque accès. Code du jeu : 32,0 Mo au lieu de 37,7 Mo.
- **Fonctions chaudes regroupées** : les 797 fonctions vues par le profileur en match sont déclarées `hot` (`runtime/vita/hot_functions.txt`) ; GCC les range ensemble dans `.text.hot`.
- **Fonctions natives** (`runtime/common/host_native.c`, liste dans `runtime/vita/native_functions.txt`) : `_ftol2` et `floor` sont écrites à la main au lieu de passer par la pile x87 émulée. Le code traduit les appelle par un nom redirigé, et la version traduite reste compilée en symbole faible. `PES5_NATIVE_TEST=1` (PC) compare chaque version native à sa traduction sur 400 000 valeurs : 0 écart. Ce test a d'ailleurs révélé que la seconde fonction était `floor`, et non un arrondi au plus proche comme supposé.
- **Appels indirects** : table de hachage construite au démarrage (`host_dispatch_build`) au lieu d'une recherche dichotomique ; les adresses de la couche hôte sont écartées tout de suite.
- **Sections critiques** : un verrou libre est pris sans suivi pour le chien de garde (`host_lock_try`).
- **Dessins** : les états de rendu, le programme, la zone d'affichage et les entrées de sommets ne sont renvoyés à OpenGL que s'ils ont changé. Sur PC, le temps des dessins par image est divisé par deux.

Mesures sur la Vita, scène de tir au but (par image, régime établi) :

| Version | Images/s | Temps | Dessins | Code du jeu et attentes |
|---|---|---|---|---|
| Premier passage | 14 à 15,5 | 65 à 71 ms | 11 à 12 ms | 52 à 58 ms |
| **Second passage** | **21,5** | **46,4 ms** | **8,4 à 8,8 ms** | **37,0 à 37,4 ms** |

Les menus montent à environ 55 images/s. Les captures sont correctes : chargement, tireur et gardien, menu principal. Restent à traiter :
- la compilation des shaders au premier affichage : 55 ms de dessins par image en moyenne sur les 300 premières images du match ;
- le code du jeu, encore 37 ms par image.

## Performances : troisième passage et premier match complet (23 novembre 2026)

Ce qui a changé :
- **Shaders gardés sur la carte** : vitaGL est recompilé avec `HAVE_SHADER_CACHE=1` (`make -j8 NO_DEBUG=1 HAVE_SHADER_CACHE=1 && make install` dans `tools/src/vitaGL`). Chaque shader compilé est enregistré dans `ux0:data/shader_cache/PESV00005/v3/` et rechargé aux lancements suivants. L'ancienne bibliothèque est gardée dans `work/pes5/vita/libvitaGL_sans_cache.a`.
- **Trois fonctions D3DX natives**, versions SSE de d3dx8 émulées lentement une fois traduites : `D3DXMatrixMultiply` (0x8C3CE0), `D3DXVec3TransformNormal` (0x8C39E0) et `D3DXQuaternionMultiply` (0x8C4DF0). Comparées à leur traduction sur 160 000 appels, y compris quand la sortie est aussi une entrée : 0 écart au bit près.
- **Réveils** : un thread qui attend un objet du noyau est réveillé dès qu'un autre thread le signale (`host_os_wake_all`, sur `SceKernelLwCond` pour la Vita et `CONDITION_VARIABLE` pour PC), au lieu de vérifier toutes les millisecondes.
- **Mesure des attentes** : le journal donne, par image, le nombre d'attentes du thread principal et leur durée.

**Premier match complet sur la Vita** (Espagne-Angleterre, joué à la manette du début à la fin) : l'affichage est correct et la partie ne plante pas.

| Moments du match (moyennes sur 300 images) | Images/s | Temps | Dessins | Code du jeu |
|---|---|---|---|---|
| Jeu courant | 14 à 17 | 58 à 71 ms | 11 à 14 ms | 45 à 55 ms |
| Scènes plus légères | 24 à 28 | 35 à 41 ms | 7 à 11 ms | 27 à 32 ms |
| Premier affichage (shaders compilés puis enregistrés) | 7,6 | 131 ms | 85 ms | 38 ms |

Ce que montrent ces mesures :
- **Le jeu se cale sur des tranches de 16,7 ms.** Le thread principal attend une fois par image le prochain top du minuteur (environ 7 ms d'attente). Les durées d'image se regroupent autour de 4 tranches (66,7 ms, soit 15 images/s), 3 tranches (50 ms, 20 images/s) ou 2 tranches (33 ms, 30 images/s).
- **La logique du jeu avance d'un pas par image.** L'horloge du match progresse de 7,5 minutes de jeu pour 900 images, soit à peu près le même rythme par image que sur PC. À 15 images/s, **le match se joue donc environ 4 fois plus lentement que prévu.** Pour la vitesse normale, il faudrait 60 images/s, ou au moins une méthode pour faire avancer la logique sans tout redessiner.
- **Le code du jeu reste l'essentiel** (45 à 55 ms en jeu courant), avec environ 10 000 appels indirects et 250 dessins par image.
- **Ralenti confirmé par l'utilisateur** : le match se joue bien au ralenti.
- **Pas de réglage du jeu pour alléger le calcul** : dans `settings.dat`, seules la résolution et deux options d'affichage sont lues (octet 9, transmis au moteur de rendu par `sub_00528620`, et octet 10, qui active un état de rendu au démarrage dans `sub_00401240`). Le programme de réglages de PES 5 propose aussi une option « Quality », mais aucune lecture correspondante n'a été trouvée côté jeu.
- **La logique et le rendu sont imbriqués** : le jeu appelle `BeginScene` dès le début de chaque image, puis calcule et dessine au fil de l'eau. Une bonne part du coût est d'ailleurs le code de rendu du jeu lui-même (gestion des états, matrices, appels au périphérique). Envoyer les dessins depuis un autre cœur ne retirerait donc que la part d'OpenGL (11 à 14 ms par image).

## Rendu sur un autre cœur (24 novembre 2026)

But : sortir les appels à OpenGL (11 à 14 ms par image en match) du thread du jeu.

**Fonctionnement** (`runtime/port/host_port_d3d8_dev.c`) :
- **Côté jeu** : le thread du jeu garde son exemplaire de l'état Direct3D, pour répondre aux lectures (`Get…`). Chaque changement d'état et chaque dessin s'inscrit dans une file de commandes (anneau de 2 Mo), avec une copie de ce que le jeu peut réécrire juste après l'appel :
  - les sommets et indices des dessins du pipeline fixe et des dessins « UP » ;
  - la zone verrouillée d'un tampon à chaque `Unlock` ;
  - les pixels d'une texture à chaque `UnlockRect` (dans un bloc à part, pris dans le tas du jeu, au-delà de 64 Ko) ;
  - les constantes des shaders.
- **Fil de rendu** : il vide la file avec son propre exemplaire de l'état et fait seul tous les appels à OpenGL, de la création du contexte jusqu'à la compilation des shaders. Une case de ressource libérée par le jeu ne redevient libre qu'une fois ses objets OpenGL détruits par lui.
- **Rythme** : le jeu a au plus une image d'avance. À `Present`, il attend que l'image précédente soit affichée.
- **Réveils** : le fil de rendu dort par tranches de 2 ms. Il est réveillé à chaque `Present`, après 64 Ko de commandes, ou quand le jeu attend de la place. `host_os_event_*` repose sur un sémaphore sur la Vita et sur un événement Windows sur PC.
- **Sur PC**, la fenêtre appartient au fil de rendu, qui en traite les messages (`host_os_gfx_idle`).
- **Mode direct, pour comparer** : `PES5_RENDU=direct` (PC) ou un fichier `rendu_direct.txt` dans `ux0:data/pes5/` (Vita). Chaque commande s'exécute alors aussitôt dans le thread du jeu, par le même chemin.
- **Mesures** : le journal donne, toutes les 300 images, le temps d'enregistrement des dessins et d'attente du rendu côté jeu, le travail du fil de rendu, la part de calcul de chaque cœur et le volume de la file.

**Vérification sur PC** : match scripté de 7 500 images, 60 images/s, images correctes.
- Les captures ne se comparent pas au pixel près d'un essai à l'autre : le jeu tire au hasard la météo et les conditions du match, et deux essais en mode direct diffèrent autant entre eux.
- Une capture du même écran (image 3300) est identique au pixel près dans les deux modes.
- Un seul thread du jeu appelle Direct3D : le contrôle prévu, qui l'aurait signalé dans le journal, ne s'est pas déclenché.

**Sur la Vita**, match complet joué à la manette (journal `work/pes5/vita/journal_fil2.txt`, 26 700 images, sortie normale par le menu du jeu). Seules les fenêtres de 300 images du match lui-même sont comptées, sans les scènes d'avant et d'après :

| Version | Images/s en match (médiane) | Quart bas – quart haut | Thread du jeu | Fil de rendu |
|---|---|---|---|---|
| Avant (troisième passage) | 15,6 | 14,9 – 17,2 | tout (58 à 71 ms par image) | — |
| **Rendu sur un autre cœur** | **19,3** | **18,3 – 21,0** | 43 à 55 ms par image, calcul 76 à 88 % | 8 à 12 ms par image, calcul 22 à 25 % |

Avant et après le match (entrée des joueurs, ralentis, menus), le jeu tourne à 28 à 37 images/s au lieu de 24 à 28.

- Le code du jeu, lui, n'a pas accéléré (43 à 55 ms par image). Le thread du jeu attend encore une fois par image le prochain top du minuteur (7 à 10 ms).
- La file transporte 80 à 90 Ko par image en match. Côté jeu, l'enregistrement des dessins coûte 0,6 à 1,2 ms par image.
- Le match reste environ 3 fois trop lent : pour aller plus loin, c'est le code du jeu lui-même qu'il faut accélérer.

**Plantage corrigé : cas particuliers de la bibliothèque mathématique.** Après environ 14 700 images, le jeu s'est arrêté sur « appel indirect vers 0x008A6914 : aucune fonction traduite », sans lien avec le fil de rendu.
- La fonction mathématique x87 de la bibliothèque C (répartiteur `0x8A6877`, table `0xC3E610`) classe ses deux opérandes (`fxam` : zéro, infini, NaN…), puis saute par `jmp [ebx]` vers le traitement du cas.
- Les cas rares ne sont atteints que pour des valeurs particulières : le désassembleur ne les voyait pas.
- `tools/pe2xrecomp/find_math_table_entries.py` calcule tous les décalages possibles (table `xlat` en `0xC3EE4C`) et lit chaque cible. Deux étaient absentes, `0x008A6914` et `0x008A69B6` ; elles sont ajoutées à `seeds_observed.txt` avant la retraduction. Le répartiteur à un opérande (`0x8A6810`) n'est appelé nulle part.
- Après retraduction, le match complet mesuré ci-dessus est passé sans arrêt.

## Le son ✅ (24 novembre 2026)

Le son de la version PC (DirectSound et DirectMusic émulés, mixeur et synthétiseur DLS, voir `docs/runtime-pc.md`) sert maintenant aussi au portage.

**Code commun** : `host_dsound.c`, `host_dmusic.c` et `host_dmsynth.c` sont passés de `runtime/pc/` à `runtime/common/`, sans plus rien de Windows.
- **Verrous** : `HostLock` à la place des sections critiques.
- **Notifications de position** : `host_sound_signal(événement)`, fourni par chaque plateforme. Dans pes5_pc.exe, c'est un vrai `SetEvent` ; dans la couche portable, l'événement émulé du jeu (`host_port_signal_event`).
- **Méthodes COM non écrites** : `host_com_stub_hit` est fourni par la plateforme (`runtime/pc/host_files.c`, `runtime/port/host_port_system.c`). Les tables de DirectMusic sont générées pour la couche portable dans `runtime/port/gen_dmusic_stubs.c`, comme celles de Direct3D.
- **Structures de DirectMusic et de DLS** que le synthétiseur lit dans la mémoire du jeu : redéfinies dans `runtime/common/host_dmusic_types.h`.
  - `runtime/pc/check_dmusic_types.c`, compilé avec pes5_pc.exe, vérifie champ par champ qu'elles ont la même disposition que dans les en-têtes de Windows.
  - Cette vérification a trouvé que `WAVEFORMATEX` est compacté (18 octets).
- **Création des objets** : dans la couche portable, `CoCreateInstance` crée DirectSound, `DirectMusicLoader` et `DirectMusicPerformance`.

**Sortie de la Vita** (`runtime/vita/host_audio_vita.c`) :
- un port « BGM » de `sceAudioOut`, 44 100 Hz stéréo, par blocs de 1 024 trames ;
- le thread de sortie a la priorité 96, plus haute que celle des threads du jeu (159) ;
- un fichier `son_coupe.txt` dans `ux0:data/pes5/` coupe la sortie (le mixeur tourne quand même).

Le portage PC (`pes5_port.exe`) utilise la sortie waveOut de pes5_pc.exe ; `PES5_MUTE` et `PES5_WAV` y fonctionnent de la même façon.

**Défaut corrigé à la fermeture** (présent aussi dans pes5_pc.exe) :
- « FERMER », puis « Oui », laissait le jeu tourner sans fin.
- Le profileur PC (`PES5_PROFILE=3501` pendant le blocage) a montré la cause, `sub_0040F1F0` :
  - à la fermeture, le jeu redemande chaque son chargé au port du synthétiseur (`IDirectMusicPortDownload::GetBuffer`, par identifiant), puis le décharge ;
  - s'il n'obtient pas le même tampon, il s'arrête volontairement dans une boucle sans fin (`jmp $`).
- `GetBuffer` rend maintenant le tampon téléchargé sous cet identifiant.
- Le script `work/pes5/essai_fermer.sh` refait ce parcours sur PC (menu principal → FERMER → Oui).

**Vérifications** :
- **PC**, son enregistré pendant un match scripté :
  - l'effet de validation (crête 18 279), puis la musique de l'écran titre ;
  - pendant le match, 163 notes et jusqu'à 45 voix ;
  - quelques échantillons écrêtent aux moments les plus forts, comme dans pes5_pc.exe.
- **Vita**, avec un match joué :
  - le synthétiseur a joué 1 536 notes et jusqu'à 48 voix ;
  - « FERMER » quitte proprement.
- **Vitesse en match** (fenêtres de 300 images, médiane) : 20,8 images/s avec le son, contre 19,3 sans, sur deux matchs différents. Le son ne coûte rien de mesurable.

## Accélérer le jeu : le rythme des images (24 novembre 2026)

**Constat** : sur la Vita, le thread du jeu attendait 7 à 10 ms à chaque image, alors que chaque image dépassait déjà 1/60 s. `PES5_TRACE_WAITS=<image>` (PC) journalise les attentes du thread principal ; il montre un `Sleep` de 11 à 13 ms suivi de `Sleep(0)` en boucle, appelés depuis `sub_00410930`.

**Ce que fait `sub_00410930`** (appelée juste avant chaque Present, par `sub_0040EAF0`) :
- le jeu découpe le temps en tranches de 1/60 s, mesurées avec QueryPerformanceCounter (ou timeGetTime) ;
- avant d'afficher une image, il avance son heure cible d'une tranche et attend qu'elle arrive ;
- il retient le nombre de tranches écoulées (`0xE953CC`). La boucle du jeu (`sub_00401BB0`) **saute alors l'affichage** d'autant d'images moins une, deux au plus (`sub_004108A0`). Chaque tour de boucle fait avancer le match d'un pas, affiché ou non : le match garde sa vitesse tant que l'appareil affiche au moins 20 images/s ;
- en mode « automatique » (menus), une image trop longue recale l'heure cible sur l'heure actuelle, sans attente (0x410AFB) ;
- en mode « strict », celui des matchs, il ajoute des tranches jusqu'à en trouver une dans le futur, puis l'attend. Une image de 40 ms durait donc 50 ms (3 tranches) : c'est le plafond de 20 images/s observé en match, avec 7 à 10 ms d'attente par image.

**Première correction, abandonnée** : recaler l'heure cible comme en mode automatique. Le jeu ne comptait plus qu'une tranche par image et ne sautait plus d'images. Sur la Vita, il affichait 46 à 54 images/s en match, mais chaque image n'avançait le match que d'un pas : le match tournait à 77-90 % de sa vitesse normale.

**Correction retenue** (`tools/pe2xrecomp/patch_c.py`, appliqué au C traduit par `rebuild_all.sh`) :
- en mode strict, une fois les tranches demandées passées sans attente, le jeu compte encore les tranches déjà écoulées, mais n'attend plus la suivante ;
- l'heure cible reste sur la dernière tranche passée : le retard de moins d'une tranche est reporté sur l'image suivante. Le nombre de tranches est donc exact, et le saut d'images du jeu garde la vitesse du match ;
- le script vérifie le texte exact du C avant de le modifier, et s'arrête si le traducteur a changé ;
- quand le jeu est en avance (PC), rien ne change.

**Mesure de la vitesse du match** : `patch_c.py` ajoute aussi un compteur des tours de la boucle du jeu (`g_pes5_tours`, dans `runtime/common/host_runtime.c`). La ligne de mesure toutes les 300 images indique maintenant « boucle du jeu : N tours/s (vitesse du match N %) » ; 60 tours/s correspondent à la vitesse normale.

**Vérification sur PC** : `PES5_RALENTIR=<ms>[@<image>]` allonge chaque image affichée par une attente active, à partir de l'image donnée. Les images sautées par le jeu ne sont pas ralenties, comme sur la Vita où l'affichage coûte cher.

| Essai sur PC (match scripté) | Images/s | Tours de boucle/s | Attentes par image |
|---|---|---|---|
| Sans ralentissement | 60 | 60 | 0,9 |
| 35 ms de plus par image affichée (`35@3300`) | **26,2** (le rythme strict d'origine : 20) | **60** (vitesse normale) | 0 |

**Les pas perdus sur la Vita** : avec la correction retenue, le match ne tournait encore qu'à 55 tours/s environ. Les nouvelles lignes de mesure (voir plus bas) ont montré que :
- le jeu restait en rythme strict, saut d'images autorisé, et comptait bien 60 tranches par seconde ;
- mais une image par fenêtre de 300 comptait d'un coup 30 à 35 tranches. Le saut d'images étant limité à deux images, une telle image fait perdre une trentaine de pas.

La cause : le contrôle des piles (`host_os_stack_report`, toutes les 300 images, dans le thread du jeu) relisait mot à mot toute la partie inutilisée des piles des threads de l'hôte. Cela représentait environ 48 Mo, dont 32 Mo pour le thread du jeu, et un blocage d'environ 0,5 s. La relecture repart maintenant du point le plus profond déjà atteint, et s'arrête après 16 Ko intacts.

**L'écriture du journal** : sur la Vita, chaque ligne écrite sur la carte mémoire coûtait 5 à 8 ms au thread qui l'écrivait. Les 8 à 10 lignes de mesure toutes les 300 images bloquaient donc le thread du jeu 50 à 65 ms, soit un à-coup toutes les 5 secondes. Les captures d'écran BMP (`captures.txt`) le bloquaient, elles, de 0,4 à 1,8 s chacune.

Désormais, les lignes sont copiées dans un tampon en mémoire, qu'un thread à part (`pes5_journal`) écrit sur la carte toutes les 100 ms (`host_os_log_write`, `runtime/vita/host_os_vita.c`). `host_os_exit` écrit ce qui reste avant de quitter. Un plantage brutal peut perdre les 100 dernières ms du journal : pour chercher un plantage, créer `ux0:data/pes5/journal_immediat.txt` rétablit l'écriture immédiate de chaque ligne.

**Lignes de diagnostic du rythme** (toutes les 300 images) :
- « rythme du jeu » : tranches comptées par seconde, puis nombre d'images affichées par mode (automatique, ou strict à 1, 2, 3, 4 tranches et plus). Une image à 4 tranches ou plus fait perdre des pas au match ;
- « saut d'images possible sur N images » : les conditions du saut d'images de `sub_00401BB0` (partie, vitesse, tranches demandées, mode) ;
- « boucle du jeu : N tours/s » : la vitesse réelle du match ;
- « mesures de la fenêtre précédente : N ms dans le thread du jeu » : le coût des mesures elles-mêmes. S'y ajoute « piles et mémoire : N ms » quand le contrôle des piles et du tas dépasse 5 ms ;
- `PES5_TRACE_WAITS=<images>` sur PC, ou le fichier `ux0:data/pes5/attentes.txt` sur la Vita (jusqu'à 8 numéros d'image) : journalise 40 attentes du thread principal à partir de chacune de ces images, avec leur durée et l'adresse de l'appelant. Ces lignes coûtent elles-mêmes du temps : retirer le fichier après usage.

**Mesures sur la Vita** (médianes des fenêtres de 300 images, match seulement) :

| Version | Images/s en match | Vitesse du match |
|---|---|---|
| Avec le son, rythme d'origine (`journal_son1`) | 22,2 | normale (saut d'images) |
| Première correction (`journal_rythme1`) | 51,5 | 77 à 90 % (pas de saut d'images) |
| Correction retenue (`journal_rythme2`) | 47,2 | 54,7 tours/s (91 %) |
| + relecture des piles incrémentale (`journal_pile1`) | 45,4 | **59,6 tours/s** ; 71 fenêtres sur 95 à 59 ou plus |
| + journal écrit par un thread à part (`journal_journal1`) | 41,0 (match plus chargé) | **59,8 tours/s** ; 46 fenêtres sur 73 à 59 ou plus |

Avec le journal écrit à part, les mesures ne coûtent plus que 3 ms au thread du jeu toutes les 300 images, au lieu de 50 à 65 ms. L'à-coup régulier a disparu : 34 fenêtres de match sur 73 n'ont plus aucune image de 4 tranches ou plus, contre 4 sur 95 avant. Le journal reste complet jusqu'à `ExitProcess`. Les images par seconde varient d'un match à l'autre (équipes, stade, phases de jeu) : les deux derniers matchs ne se comparent que sur la vitesse.

Ce qui reste : dans les phases chargées du match, le code du jeu prend à lui seul 25 à 35 ms par image affichée (calcul à 98 % dans le thread du jeu). Des images de plus de 3 tranches font alors encore perdre quelques pas : quelques fenêtres restent à 45-55 tours/s, et l'affichage descend à 25-35 images/s. Pour gagner encore, il faudra accélérer le code traduit lui-même.

**Pile x87, en complément** : sur la Vita, l'arrondi à 24 bits des opérations flottantes (`RECOMP_FP_PC`) appelait `frexp` et `ldexp` dans son cas rare. Pour GCC, cet appel pouvait toucher toute la mémoire : il réécrivait la pile x87 émulée avant chaque opération. Le cas rare est maintenant une fonction à part déclarée `const` (`gen_recomp_cpu.py`). Une fonction de mise à l'échelle de vecteurs (`sub_008703C0`) perd ainsi 12 % de ses instructions ARM. Le gain reste limité tant que l'index de la pile x87 est calculé à l'exécution.

## Accélérer le code du jeu : la pile x87 en registres (24 novembre 2026)

**Constat** : le jeu calcule en flottant avec la FPU x87, une pile de 8 valeurs. Le traducteur la représente par un tableau de 8 doubles (`g_fp_stack`) et un index (`g_fp_top`), rangés dans le bloc de registres du thread :
- chaque `fld`, `fmul` ou `fstp` recalcule l'index, puis écrit et relit la mémoire ;
- l'index n'étant connu qu'à l'exécution, GCC ne peut garder aucune valeur dans un registre du processeur.

Sur PC, en match, environ la moitié du temps passé dans le code traduit l'est dans des fonctions qui calculent sur cette pile. Il y en a 4 687, et ce coût pèse plus lourd sur ARM.

**Ce qui a changé** : `tools/pe2xrecomp/x87_regs.py` réécrit le C traduit après `patch_c.py` (ajouté à `rebuild_all.sh`). Dans chaque bloc de base, c'est-à-dire entre deux étiquettes, sauts ou appels :
- la profondeur de la pile par rapport au début du bloc est connue à la traduction. `fp_top()`, `fp_st1()` et `st(i)` désignent donc une case fixe, gardée dans l'une des variables locales `_x87_0` à `_x87_7`. GCC les place dans les registres VFP ;
- une case n'est lue en mémoire qu'à sa première lecture dans le bloc. Une valeur dépilée est abandonnée, comme une case vide du vrai x87 ;
- avant une étiquette, un saut, un retour, un appel ou une ligne non reconnue, les cases modifiées encore sur la pile sont écrites, et `g_fp_top` est mis à jour. La mémoire redevient la référence pour le code appelé.

Les lignes non reconnues restent telles quelles et travaillent sur la mémoire, mise à jour juste avant. Il y en a 41 : empilement sous condition (`fsincos`, `fptan`), `fnsave`, blocs conditionnels sur plusieurs lignes. Au total, 115 117 lignes sont réécrites dans les 4 687 fonctions.

Exemple : `sub_008703C0`, qui multiplie un vecteur par 4×4 valeurs, ne touche plus du tout à la pile en mémoire.

**Vérification** (`tools/pe2xrecomp/test_x87_regs.py`, sur PC) : chaque fonction feuille réécrite est compilée deux fois, avant et après la réécriture. Les deux versions s'exécutent sur les mêmes registres, la même pile x87 et la même mémoire, puis on compare le résultat. Une fonction feuille est une fonction qui n'appelle rien ; il y en a 587.
- La mémoire du jeu est une réserve de 4 Go, dont chaque page est remplie de façon déterministe au premier accès. Ce remplissage mélange des pointeurs, des flottants, de petits entiers et des valeurs quelconques.
- Chaque essai tourne dans son propre thread. Une boucle trop longue, une division par zéro ou trop de pages touchées arrêtent l'essai ; seul l'arrêt est alors comparé.
- **Résultat : 23 480 essais (40 par fonction), 0 écart.** Le contrôle, qui compare le code d'origine à lui-même, donne aussi 0 écart.
- Deux NaN sont tenus pour équivalents quelle que soit leur charge. Sur x86, la charge d'un résultat dont les deux opérandes sont des NaN dépend de leur ordre, et le compilateur peut l'inverser (`a + b` ou `b + a`). Deux compilations du même code d'origine divergeaient déjà sur ce seul point.
- Les essais dont la pile déborderait, ou se viderait plus que vide, sont écartés : un vrai x87 les refuserait, et le jeu ne passe pas par ces chemins. Il n'y en a eu aucun.

**Sur PC** : `pes5_port.exe` perd 1,5 Mo de code. Le match scripté tourne à 60 images/s et 60 pas/s, avec des images correctes. La capture stable du menu (image 3300) est identique au pixel près.

**Sur la Vita**, match complet joué à la manette (journal `journal_x87`, sortie normale par `ExitProcess`). Le code ARM du jeu passe de 28,3 à 27,4 Mo, et `sub_008703C0` de 915 à 777 instructions.

Les matchs ne se ressemblent pas (équipes, stade, phases de jeu) : ce match-ci avait des scènes un peu plus légères (204 dessins par image en médiane, contre 244 à 256). La comparaison se fait donc à charge égale, par nombre de dessins par image (médianes des fenêtres de 300 images) :

| Dessins par image | Avant (`journal_pile1`) | Avant (`journal_journal1`) | **Pile x87 en registres** |
|---|---|---|---|
| 100 à 200 | 50,1 images/s | 57,9 | **60,0** (plafond) |
| 200 à 250 | 48,6 | 42,9 | **55,6** |
| 250 à 300 | 37,1 | 36,4 | **50,5** |
| 300 à 400 | 37,1 | 35,2 | **45,5** |
| 400 à 700 | 32,6 | 40,9 | **44,9** |

- **À charge égale, de 15 à 39 % d'images en plus.** Sur tout le match : 57,0 images/s en médiane (quart bas 51,7), contre 41 à 45 avant.
- **Vitesse du match** : 60,0 tours/s en médiane, 58,7 en moyenne. Il ne reste que 10 fenêtres sur 85 sous 57 tours/s, contre 19 à 20 avant.
- Dans les scènes de 200 à 300 dessins, le thread du jeu calcule encore à 99 % : c'est toujours le code du jeu qui limite.

## Profileur sur la Vita, registres x86 en variables locales (24 novembre 2026)

**Profileur sur la Vita** : le profileur PC ne sert plus à grand-chose, car sur PC le thread du jeu attend 95 % du temps. Les coûts n'y sont d'ailleurs pas ceux d'ARM. La version de profil se construit avec `PROFIL=1 bash runtime/vita/build_vita.sh`, dans des dossiers à part (`split_profil`, `obj_vita_profil`, `vita_profil`), sans toucher à la version normale.
- `tools/pe2xrecomp/prof_marks.py` copie le C traduit en ajoutant une écriture de l'adresse de la fonction dans la case 376 du bloc de registres du thread, libre jusque-là. Cette écriture a lieu à l'entrée de chaque fonction et après chaque appel.
- `recomp_lookup_kernel` y écrit aussi l'adresse 0xFE…… des fonctions de la couche hôte (Direct3D, fichiers…).
- `runtime/vita/host_profile_vita.c` (avec `PES5_PROFIL`) lit cette case pour le thread du jeu toutes les 0,5 à 1,5 ms. Les échantillons en match sont ceux des fenêtres à plus de 100 dessins par shader. Le classement est écrit toutes les 10 s dans `ux0:data/pes5/profil.txt`, avec le nom des fonctions de la couche hôte.
- Arrêts (depuis le 23 décembre 2026) : quand une image du match dure plus de 150 ms, chaque échantillon relève aussi les fonctions appelantes, d'après les adresses de retour de la pile du jeu. À la fin de l'arrêt, le détail est ajouté à `profil_arrets.txt`, un bloc par arrêt.

**Registres x86 en variables locales** (`tools/pe2xrecomp/regs_locaux.py`, après `x87_regs.py` dans `rebuild_all.sh`) :
- dans le C traduit, `eax`, `esp`… sont des variables globales, et GCC ne sait pas reporter leur écriture d'un bloc de base à l'autre. Chaque affectation devenait donc une écriture dans le bloc de registres : 8 % des instructions ARM du code traduit écrivaient dans ce bloc, et 5 % le relisaient ;
- la passe donne à chaque fonction des copies locales des registres. Les lignes qui appellent, retournent ou nomment un registre global travaillent sur les globaux : les copies y sont écrites juste avant et relues juste après. Un `goto` dans une telle ligne relit d'abord les copies, et une fonction qui se termine sans `return` les écrit avant l'accolade finale ;
- mesuré sur 5 lots, la variante qui rend locaux les 7 registres est contre-productive : +17 % d'instructions dans les fonctions chaudes, GCC manquant de registres ARM (r9 et r10 sont réservés). Avec `esp` et `eax` seulement, on a −2,8 % d'instructions et −27 % de débordements sur la pile ARM ; c'est la variante retenue ;
- **vérification** : test différentiel de 113 140 essais sur les 5 657 fonctions feuilles modifiées, 0 écart. Le test a d'abord trouvé l'oubli de l'écriture des registres en fin de fonction sans `return`, aujourd'hui corrigé. Le match scripté sur PC se joue normalement, et la capture stable est identique au pixel près ;
- code ARM du jeu : 27,35 Mo au lieu de 27,41. Le gain attendu, de quelques pour cent, est plus petit que l'écart entre deux matchs : il n'est pas mesuré seul.

**Premier profil d'un match sur la Vita** (`work/pes5/vita/profil1.txt`, 583 649 échantillons en match, avec la passe des registres) :

| Part du temps du thread du jeu en match | % |
|---|---|
| Code traduit du jeu | 69,2 (dont 14,7 dans la bibliothèque, 0x890000-0x8E0000) |
| Couche hôte (Direct3D surtout), hors `Sleep` | 14,4 |
| `Sleep` (jeu en avance, scènes légères) | 11,7 |

En tête du code traduit, deux « fonctions » de 10 lignes : 0x8B24C3 (3,7 %) et 0x8B3757 (3,2 %).
- Ce sont des relais de d3dx8 : la bibliothèque choisit au démarrage la version de chaque fonction selon le processeur, puis y saute par une table (0xC3F840…). `PES5_LIRE=<adresses>@<image>` (PC) lit cette table pendant un match.
- Ces deux relais mènent à `D3DXMatrixMultiply` et `D3DXQuaternionMultiply`, deux des versions natives, qui ne marquent pas le profil : leur temps est compté au relais.

Côté Direct3D, `DrawIndexedPrimitive` (3,0 %) et `SetVertexShaderConstant` (2,9 %) dominent, alors qu'ils ne font qu'écrire quelques mots dans la file de commandes.

**Corrections tirées de ce profil** :
- **File de commandes** (`host_port_d3d8_dev.c`). Chaque accès `__ATOMIC_SEQ_CST` coûte sur ARM une ou deux barrières `dmb` : il y en avait quatre par commande côté jeu et deux côté rendu.
  - Le jeu publie sa position d'écriture (en mode « release ») par paquets de 4 Ko, tout de suite pour `Present`, et avant toute attente. Il ne relit la position du fil de rendu (« acquire ») que si l'anneau semble plein.
  - Le fil de rendu publie sa position toutes les 32 commandes et à la fin de chaque paquet.
  - Le réveil du fil de rendu garde une barrière complète, mais seulement aux publications.
  - Sur PC, l'ordre des accès mémoire est strict : ces erreurs-là ne s'y verraient pas, et l'ordre de chaque échange a donc été revu à la main. Les matchs scriptés sur PC, en rendu sur un autre thread et en rendu direct, donnent des images correctes ; la capture stable est identique.
- **Horloge** : le temps d'enregistrement des dessins était mesuré dans chaque dessin, soit deux lectures de l'horloge par dessin (plus de 1 300 par image). Cette mesure est désormais faite sur PC seulement ; sur la Vita, « enregistrement des dessins » vaut 0. Le journal donne au démarrage le coût d'une lecture de l'horloge (« Horloge : N ns par lecture » ; 22 ns sur PC).
- **Fonctions natives de D3DX** (`host_native.c`) :
  - les opérandes sont copiés d'un bloc, au lieu d'accès `volatile` mot à mot ;
  - `D3DXMatrixMultiply` passe par NEON (sans multiplication-addition fusionnée sur le Cortex-A9, donc même arrondi), vérifiée au premier appel contre la version scalaire ;
  - nouvelle version native de 0x8C3A90 (`D3DXVec3Transform`, 1,6 % du match) ;
  - les quatre relais les plus utilisés appellent directement la version native quand la table la désigne.
  - `PES5_NATIVE_TEST=1` (PC) : 220 000 appels comparés à la traduction, 0 écart.

**Résultat sur la Vita** (journal `journal_lot1`, 25 novembre 2026). Le match a été joué à la manette, avec la passe des registres et les trois corrections ; il s'est terminé par une sortie normale. Le journal confirme : « Horloge : 710 ns par lecture » (22 ns sur PC), ce qui faisait de 1 à 2 ms par image pour les seules mesures des dessins, et « D3DXMatrixMultiply : version NEON vérifiée ».

| Dessins par image (médianes des fenêtres de match) | Pile x87 en registres (`journal_x87`) | **Ces corrections (`journal_lot1`)** |
|---|---|---|
| 100 à 200 | 60,0 images/s (calcul du jeu 95 %) | **60,0** (80 %) |
| 200 à 250 | 55,6 (99 %) | **59,9** (89 %) |
| 250 à 300 | 50,5 (90 %) | **57,8** (95 %) |
| 300 à 400 | 45,5 (99 %) | **53,5** (89 %) |
| 400 à 700 | 44,9 (91 %) | **52,0** (83 %) |

- Sur tout le match : **59,9 images/s en médiane** (quart bas 58,0), contre 57,0. Le thread du jeu calcule à 85 % en médiane au lieu de 95 %.
- Vitesse : 60,0 tours/s en médiane, 58,5 en moyenne.
- Ce qui reste : 25 fenêtres sur 149 sous 57 tours/s. Le jeu n'y calcule qu'à 60-90 % : la plupart des images y prennent une tranche, mais 3 à 8 images par fenêtre en prennent 4 ou plus. Ces arrêts coïncident avec des envois de textures (2 à 4 ms par image côté rendu, contre 0,2) : ce sont des changements de scène où le jeu charge des données. Le saut d'images étant limité à 2, ces arrêts font perdre des pas. C'est la piste suivante : les lectures de fichiers et l'envoi des textures pendant le match.

## Brefs arrêts et scènes lourdes : diagnostic (1er décembre 2026)

**Images longues** (`host_port_d3d8_dev.c`, toujours actif) : chaque image de plus de 50 ms est détaillée dans le journal, sur une ligne « image longue ». La ligne donne les lectures de fichiers (la plus longue : fichier, taille, adresse dans le jeu), les attentes du thread du jeu (y compris les sections critiques), l'attente du fil de rendu et les textures envoyées. Le coût est d'une lecture d'horloge par image.

**Résultat** (`journal_longues1`, un match d'environ 6 minutes) : 83 images longues en match, dont 38 de 50 à 100 ms, 27 de 0,1 à 0,3 s et 18 de 0,3 à 1 s.
- Les lectures pèsent peu : 0,4 s en tout, par blocs de 16 à 100 Ko dans `0_SOUND.AFS` et `0_TEXT.AFS`. Les attentes ne pèsent presque rien.
- Le reste, 18,4 s, est du calcul du thread du jeu, sans aucune pause. Le temps de calcul des threads ne le montrait pas : la Vita ne le met à jour qu'au moment où un thread cède son cœur (`journal_longues2`).

**Profil des images longues** (profileur, colonne « images longues » : échantillons du match pris pendant une image qui dure déjà depuis plus de 40 ms ; `vita_profil/profil_longues1.txt`) :
- `0042F740` (12 %) remet en lignes une texture 8 bits stockée par blocs de 16×16 (format PS2), octet par octet, avec la table 0xB12FE8 ;
- `0042C360` (7,5 %) convertit une texture à palette en 32 bits ; la palette est préparée par `0042B9A0` ;
- `00640690` (4,5 %) fait des calculs x87 ; `IDirect3DTexture8::LockRect` et `UnlockRect` font 4 %.

Ce sont des conversions de textures au chargement, pendant les changements de scène.

**Versions natives des deux conversions** (`host_native.c`, `native_functions.txt`) :
- `0042F740` : les décalages des 64 octets d'un groupe sont calculés une fois par appel, puis copiés par pointeurs directs ;
- `0042C360` : la palette reste préparée par la fonction traduite `0042B9A0`, et la conversion écrit 4 octets d'un coup ;
- en sortie, `ebp` repart de `g_seh_ebp`, comme dans la traduction (fonction sans cadre de pile) ;
- `PES5_NATIVE_TEST=1` (PC) : 6 000 appels comparés à la traduction (tailles nulles ou négatives, destinations non alignées), sans écart dans la mémoire ni dans les registres ;
- une ligne `[textures]` du journal, toutes les 1 500 images, donne les appels, les volumes et le temps passé.

| Mesure sur la Vita | Blocs 16×16 | Palette |
|---|---|---|
| traduction (profil) | environ 0,65 s par minute de jeu pour les deux | |
| première version native (`journal_natives_tex2`) | 41 ns par octet | 32 ns par pixel |
| **version retenue** (`journal_natives_tex3`) | **31 ns par octet** | **22 ns par pixel** |

La première version native allait déjà deux fois plus vite que la traduction (0,33 s par minute). Le reste du temps passe sans doute dans les accès à la mémoire, les textures fraîchement chargées n'étant pas en cache. Le temps total des arrêts ne baisse pas de façon visible : d'un match à l'autre, il varie plus que ce gain, d'environ 0,4 s par minute. Un match avec les natives (`journal_natives_tex1`) a d'ailleurs connu deux autres arrêts :
- 2,7 s d'attente du rendu, sans doute la compilation de shaders à leur premier usage ;
- 4 images d'environ 840 ms dans le code du jeu, de cause inconnue.

**Scènes lourdes** : le profil du match est très étalé. La fonction la plus coûteuse (`0041A8B0`) ne pèse que 3,6 %, et il faut 51 fonctions pour la moitié du temps. Essai : les 553 fonctions les plus utilisées, regroupées en 1,4 Mo au début du code (sections `.text.sorted.*`), au lieu d'être éparpillées dans 29 Mo. Le résultat n'est pas mesurable : 23 % des fenêtres du match sous 57 images/s (`journal_chaudes2`), contre 14 à 30 % avant selon les matchs. L'essai a été retiré. Au passage, l'option `--section-ordering-file` de ld fait échouer `vita-elf-create` sans message.

**Vidéo d'intro** : abandonnée. Elle reste sautée.

**Les cinq langues** : l'allemand, l'italien et l'espagnol ont été essayés sur la console le 1er décembre 2026 (`g_*`, `i_*` et `s_*` copiés dans `ux0:data/pes5/dat/`, 978 Mo). Les menus et les commentaires étaient dans la bonne langue, et il n'y a eu aucun plantage. La partie en italien (`journal_langues1`) lit `I_TEXT.AFS` et `I_SOUND.AFS` et se termine par une sortie normale.
- Elle montre aussi la scène la plus lente vue jusqu'ici : 18 images/s pendant une vingtaine de secondes, en match, vers l'image 6000. On y compte 500 à 580 dessins par shader et par image (contre 100 à 300 d'ordinaire), et 22 000 appels indirects par image. Le rendu prend 24 à 28 ms par image et le thread du jeu 54 ms.
- Le saut d'images garde le jeu à 50-57 tours/s. La scène n'a pas été identifiée.

## Format 16/9 (7 décembre 2026)

Le jeu ne connaît que le 4/3 (640×480). Jusqu'ici, l'image était posée au centre de l'écran de la Vita, avec des bandes noires. Elle occupe maintenant tout l'écran 16/9, à 960×544. Le fichier `format_4_3.txt` dans `ux0:data/pes5/` (`PES5_FORMAT=4:3` sur PC) rend l'ancien affichage.

**Principe : élargir le champ, sans rien étirer.**

Le jeu dessine chaque image, menus compris, dans une texture de scène, qu'il pose ensuite sur le tampon arrière avec un rectangle plein écran. En 16/9 (`runtime/port/host_port_d3d8_dev.c`) :

- le tampon arrière et les textures de scène ont la taille de l'écran ; on les reconnaît à leur surface de profondeur (0xE95468) ;
- l'abscisse de découpage des dessins 3D est multipliée par 1/s, avec s = (960/544)/(4/3) = 1,32 (uniforme `hfix` des shaders, matrice de projection du pipeline fixe) ;
- l'image 4/3 d'origine occupe donc le centre sans déformation, et ce qui dépassait de chaque côté devient visible : 32 % de champ en plus.

**Ce que le jeu ne dessinait pas.** Le jeu écarte les objets hors champ ; il faut donc élargir son test en même temps que l'image. `g_pes5_largeur` vaut s en 16/9 et 1 en 4/3, et `tools/pe2xrecomp/patch_c.py` corrige le C traduit en trois points :

- `sub_00425B10` calcule les plans de vue à partir de la largeur de vue (0xE97CFC), pour le test par sphère ;
- `sub_0042DCA0` calcule la matrice vue × projection 0xE97EC0, qui ne sert qu'au test par boîte (`sub_00426D50`) : sa colonne x est divisée par s ;
- `sub_009B53C0` bloque le repère du joueur dirigé (numéro et flèche) au bord de l'écran quand le joueur sort de l'image, et `sub_009B4490` y garde son étiquette. Le bord vaut la moitié de la largeur logique (0x3B796C4, 512), élargie elle aussi. Sans cela, le repère restait au bord 4/3 alors que le joueur était visible dans le côté ajouté. Ce code a été trouvé en relevant qui appelle `sub_0059EFF0` (position d'un sprite) avec exactement ±256.

**Les dessins 2D** (sommets déjà transformés) gardent leur place et leurs proportions dans l'image 4/3 centrale : score, radar, noms, repères. Quatre cas sont traités à part :

| Dessin | Exemple | Traitement |
|---|---|---|
| couvre toute la largeur | fondus, voiles, pose de la scène, fonds des menus | étiré jusqu'aux bords |
| bandeau (au moins 1/8 de la largeur, 3 fois plus large que haut) qui touche l'ancien bord ou le dépasse d'au plus 64 | titre des menus, barres des noms d'équipes | ce bord rejoint celui de l'écran |
| image fixe plein écran (texture d'au moins 256×256 posée exactement sur tout l'écran) | logo Konami, écran JFA, écran titre | gardée en 4/3 au centre, côtés remplis (voir plus bas) |
| texte défilant du bas des menus | aide de chaque menu | découpé au bord de l'image 4/3, comme à l'origine |

- **Côtés d'une image fixe.** Au chargement d'une telle texture, le fil de rendu en garde une miniature floue de 64 pixels de large. Si la colonne du bord est unie, elle est prolongée : le blanc du logo Konami va jusqu'aux bords. Sinon, la miniature est étirée sur tout l'écran et assombrie, comme une image 4/3 à la télévision. Étirer l'écran titre aurait élargi les visages et les logos de 32 %.
- **Texte défilant.** `sub_00461D50` fait défiler deux objets texte (pointeurs en 0xF7C15C et 0xF7C168). `patch_c.py` signale à la couche Direct3D (`g_pes5_decoupe`) le moment où `sub_0059E620` dessine l'un d'eux. Ses lettres sont alors découpées au bord 4/3 ; sans cela, elles sortaient de leur cadre et défilaient dans les côtés.

**Vérifications sur PC** (`pes5_port.exe`, match scripté) :

- matchs, menus, écran titre et logos capturés en 16/9 ;
- en 4/3, le menu stable (image 3300) est identique au pixel près à la version d'avant ; les seuls écarts tombent pendant les fondus d'entrée, qui ne tombent pas exactement sur la même image d'une partie à l'autre ;
- seules les lignes corrigées changent dans le C traduit.

Le diagnostic `PES5_TRACE_2D` (voir runtime-pc.md) a servi à reconnaître chaque dessin.

Les textes des shaders ont changé : à la première partie après la mise à jour, la Vita les compile une fois de plus.

**Piège de l'empaquetage.** Avec ce code en plus, `vita-elf-create` s'arrêtait sans message (code 127). Il range ses tables entre la fin du segment de code et le segment de données, placé au bloc de 64 Ko suivant, et il ne restait que 2 120 octets entre les deux : 3 Ko ne suffisent pas, 7 Ko oui. Ni le code ni les fonctions de la libm n'y étaient pour rien, puisque 4 Ko de remplissage ajoutés à l'ancien runtime le faisaient aussi planter. `runtime/vita/build_vita.sh` mesure maintenant cet écart après l'édition de liens. Sous 16 Ko, il ajoute une marge dans `.rodata` qui pousse les données au bloc suivant, puis refait l'édition de liens.

## Vitesse du 16/9 (15 décembre 2026)

**Le coût du 16/9.** Avec 32 % de champ en plus, le jeu dessine plus d'objets : 301 dessins par image au lieu de 218 à 225 sur un match complet. La puce graphique suit, mais pas le fil du jeu, qui prépare chaque objet : son code passait de 15–16 ms à 19,5 ms par image, au-delà des 16,7 ms d'un rafraîchissement. Le match gardait sa vitesse (58,5 tours/s), mais le jeu sautait des images : 52,7 images/s en médiane au lieu de 59,9, et 38 % des fenêtres de 5 s sous 50 images/s.

**Le profil** (version de profil, match complet en 16/9, comparé à celui du 1er décembre en 4/3) ne montrait pas de goulet unique : le moteur 3D du jeu prenait 24 % de temps en plus, les appels Direct3D de la couche du portage 19 % de plus. Trois changements, qui profitent aussi au 4/3 :

- **Divisions** (`runtime/vita/host_div_vita.S`). Le code traduit contient 4 137 divisions x86 (`div`, `idiv`), écrites comme des divisions 64 bits en C. Le Cortex-A9 n'a pas d'instruction de division, et GCC appelait donc `__aeabi_uldivmod` ou `__aeabi_ldivmod` de libgcc, lentes, même quand edx vaut 0 ou prolonge seulement le signe de eax (`xor edx, edx`, `cdq` : presque toujours). L'édition de liens (`-Wl,--wrap`) envoie maintenant ces appels vers un raccourci. Quand le dividende et le diviseur tiennent en 32 bits, il passe par la division 32 bits de libgcc ; sinon (diviseur nul, INT_MIN / -1, grands nombres), il appelle la version d'origine. Le code traduit n'est pas touché. Au lancement, `host_div_selftest` compare les deux versions sur 40 000 cas et note le résultat au journal.
- **Réglages Direct3D en double** (`runtime/port/host_port_d3d8_dev.c`). Les constantes de shader, flux de sommets, index, matrices et pixel shader déjà en place ne sont plus inscrits dans la file du fil de rendu : la copie de l'état côté jeu (D) le reflète exactement, y compris à la libération d'un tampon. Le jeu renvoie les mêmes constantes à chaque modèle (brouillard, lumières) ; `SetVertexShaderConstant` coûtait à lui seul 33 ms par seconde de match.
- **Deux fonctions natives** (`runtime/common/host_native.c`, liste dans `runtime/vita/native_functions.txt`) :
  - `sub_00426C00`, le test de visibilité de chaque objet, en SSE : les coins de sa boîte passent par la matrice 0xF75AB0 ;
  - `sub_004195F0`, qui décode les coordonnées compactées des sprites et du texte, avec deux divisions et des calculs x87.

  Mêmes opérations dans le même ordre, donc mêmes résultats au bit près. Sur PC, `PES5_NATIVE_TEST=1` compare 60 000 appels à la traduction, sans écart ; un premier essai avait trouvé le cas d'un objet sans coin, où l'original laisse dans edx le dernier mot de matrice lu.

**Vérifications sur PC** : autotest des natives sans écart, et un match scripté en 16/9 qui s'affiche correctement (terrain, joueurs, ombres, tribunes, interface).

**Résultats sur la Vita** (match complet, fenêtres de 300 images où le jeu dessine en 3D) :

| | 4/3 (1er décembre) | 16/9 avant | 16/9 maintenant |
|---|---|---|---|
| Images/s (médiane) | 59,9 | 52,7 | 59,9 |
| Fenêtres à 58 images/s ou plus | 75 à 84 % | 22 % | 74 % |
| Fenêtres sous 50 images/s | 6 à 9 % | 38 % | 16 % |
| Code du jeu par image | 15,3 à 16,3 ms | 19,5 ms | 14,5 ms |
| Images de plus de 200 ms, pour 100 fenêtres | 27 | 50 | 16 |

Le code du jeu par image est maintenant plus court qu'en 4/3 avant ces changements. Les fenêtres encore sous 50 images/s sont des scènes très chargées, avec 625 dessins par image en moyenne (gros plans sur le public, par exemple). Le fil de rendu y est lui aussi au-delà de 16,7 ms : 17 ms de dessins.

## Ligue des Masters : un saut mal traduit (15 décembre 2026)

**Le défaut** (signalé sur la Vita, reproduit sur PC avec la même sauvegarde) : dans la Ligue des Masters, le vestiaire ne donnait pas accès à la formation (l'écran s'ouvrait et se refermait aussitôt), et le match opposait deux fois le même club. Il existait depuis la v1.0, sans lien avec le 16/9 ni avec les optimisations.

**La recherche.** Une version de diagnostic du jeu PC (non versionnée) note la première exécution de chaque fonction, surveille des zones de mémoire et suit, bloc par bloc, les fonctions choisies. Le chemin :
- l'écran de formation se referme parce qu'aucune des deux fiches d'équipe du match n'a de manette (octet 0xFF) ;
- `sub_00A1F000` prépare ces fiches à partir des deux équipes du prochain match, 0x399B78C et 0x399B78D, que `sub_00A10550` cherche dans le calendrier de la journée ;
- ces deux octets restaient à 0 : pour chaque match de la journée, `sub_009EAA40` rendait la même équipe à domicile et à l'extérieur, et aucun match n'était retenu.

**La cause.** Pour le reste signé d'une division par 2, le compilateur du jeu écrit `and eax, 0x80000001 ; jns 1f ; dec eax ; or eax, -2 ; inc eax ; 1:`. Dans `sub_009EAA40`, il charge ensuite le côté demandé par `mov al, [esp+0x20]`, qui ne touche pas aux drapeaux, puis saute selon le drapeau Z du reste. À cette jonction, les deux arrivées (`and`, `inc`) fixent Z sur eax par des opérations différentes. xboxrecomp teste alors eax lui-même (`__zf_from_dest`), donc après le `mov` : le saut suivait le côté demandé au lieu de la parité, et les deux côtés lisaient la même case.

**La correction** (`tools/pe2xrecomp/patch_c.py`, correction 4) : le saut lit `_fa`, où les deux arrivées ont déjà gardé le résultat. `tools/pe2xrecomp/cherche_zf_jonction.py` cherche cette forme dans tout le C traduit : six sauts (`sub_00586BA0` trois fois, `sub_00684690`, `sub_00852260`, `sub_009EAA40`), tous après ce même calcul de parité suivi d'un `mov`, `movzx` ou `cdq` dans le même registre. Les autres conditions qui lisent un registre sont saines : sauts juste après leur `bt`, `setne` juste à la jonction.

**Vérifications sur PC** : la chaîne de traduction refaite (découpage, `patch_c.py`, `x87_regs.py`, `regs_locaux.py`) redonne le C d'avant à ces six lignes près. Avec la sauvegarde de la Vita, la formation s'ouvre depuis le vestiaire et avant le coup d'envoi, et le match oppose AZ à Auxerre, chaque club avec ses maillots et son écusson.

## PES 5 avec le code partagé (25 décembre 2026)

Premier match de PES 5 sur la console depuis l'arrivée de PES 3 et de PES 4 : programmes de pixels courts et en 16 bits,
touches modifiables, textures envoyées plus vite. Aucune erreur, sauvegarde écrite. Fenêtres de 300 images de plus de 100 dessins par
image :

| | v1.1 (15 décembre, plusieurs matchs) | Cette version (un match) |
|---|---|---|
| Images/s (médiane) | 59,9 | 59,5 |
| Fenêtres sous 50 images/s | 16 % | 17 % |
| Tours par seconde (médiane) | 59,9 | 60,0 |

- **Shaders** : 34 programmes recompilés pendant cet essai, dont une attente de 10 s à l'entrée du match et six de 1,3 à 2,3 s
  ensuite. Ils sont dans le cache pour les fois suivantes.
- **Arrêts de calcul** : 22 images de 0,25 s ou plus, 0,33 s en médiane, 1,1 s au plus, comme avant (1,0 et 1,3 s au plus aux
  essais des 7 et 15 décembre). Des calculs de distance et de direction entre joueurs (`0077CBD0`, `005B5410`, `005C8B20`) sont en
  tête de l'ancien profil des images longues, comme dans PES 4, mais avec une part bien plus faible : environ 20 %.
- **Scène à 17 images/s** : elle suit la fin du match, entre l'écriture des options et celle de la sauvegarde, et dure une
  quinzaine de secondes. Aucun dessin par shader, mais 51 ms de dessins et 53 ms de calcul par image. L'écran affiché n'est pas
  identifié.

## Matériel d'essai

Il faut une Vita avec HENkaku/Enso (homebrew) et VitaShell pour installer le `.vpk`, ainsi que les données du jeu copiées sur la carte. L'émulateur Vita3K peut servir pour les premières étapes, mais ses performances ne disent rien de celles de la vraie console.
