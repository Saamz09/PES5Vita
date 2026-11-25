# Adapter xboxrecomp à PES5.exe (16 novembre 2026)

Suite de [etude-recompilateurs.md](etude-recompilateurs.md). On lit le cœur de xboxrecomp (`tools/research/xboxrecomp`, commit `343b6d8`) pour le faire fonctionner sur un exe PC, puis on le teste sur PES5.exe.

## Le pipeline de xboxrecomp

```
exe Xbox (XBE) ─ xbe_parser ─> JSON d'analyse ─ disasm ─> functions.json, labels.json
                                                 └─ func_id, abi_analysis (optionnels)
                                                         └─ recomp ─> C (un .c par lot de fonctions)
```

- **`disasm`** (environ 8 000 lignes) trouve les fonctions : balayage du code, cibles d'appels, tables de sauts, tables de méthodes.
- **`recomp`** (environ 12 000 lignes, dont `lifter.py` et `translator.py`) traduit chaque fonction en C. Seul `functions.json` est obligatoire, et l'option `-f ADRESSE` traduit une seule fonction.

## Dépendance au format Xbox : 4 points seulement

| Endroit | Rôle | Solution |
|---|---|---|
| `tools/disasm/config.configure_from_xbe` | sections, point d'entrée, table des imports | remplacé par une version qui lit le PE |
| `tools/disasm/loader.load_image` (et sa copie dans `disasm.py`) | lit l'exe et vérifie la signature `XBEH` | remplacé, sans vérification de signature |
| `tools/recomp/config.configure_from_xbe` | même chose pour le traducteur | remplacé |
| listes de sections de données | `.rsrc` n'y figure pas et passerait pour du code | `.rsrc`, `.idata`, `.reloc`… ajoutées |

Tout cela est fait dans **`tools/pe2xrecomp/pe_adapter.py`**, qui remplace ces fonctions au lancement, sans modifier le dépôt de xboxrecomp. Les imports Windows (cases de l'IAT) sont présentés comme les « imports noyau » de l'Xbox, car l'appel a la même forme : `call [case]`.

Scripts :
- `tools/pe2xrecomp/run_disasm.py <exe> <dossier>` : recherche des fonctions ;
- `tools/pe2xrecomp/run_recomp.py <exe> <dossier_disasm> [options]` : traduction en C.

Les sorties vont dans `work/`, exclu de git car elles dérivent du code du jeu.

## Ce que le C généré suppose

**Modèle mémoire, adapté à PES5**
- `MEM32(a) = *(volatile uint32_t *)((uint32_t)a + g_xbox_mem_offset)` : la mémoire du jeu est un bloc unique, décalé d'une valeur fixe, et aucune relocation n'est nécessaire.
- **À revoir pour la Vita** : le `volatile` interdit au compilateur de regrouper ou supprimer des accès mémoire, ce qui coûtera cher sur un Cortex-A9.

**Registres x86 : premier chantier de performance sur Vita**
- Le code généré utilise `eax`, `esp`… qui sont des `#define` vers des variables `__thread` (`g_eax`, `g_esp`…).
- Test fait avec notre compilateur Vita : une variable `__thread` y est **émulée**, et il faut appeler `__emutls_get_address` pour obtenir son adresse. Une variable globale ordinaire ne coûte qu'une instruction. En pratique, GCC ne fait cet appel qu'une fois par fonction et par registre (voir les résultats plus bas).
- Pistes, à mesurer :
  1. lire le registre de thread matériel de l'ARM (TPIDRURO) pour trouver un contexte de registres par thread (une instruction `mrc` puis une lecture). VitaSDK fournit `sceKernelGetTLSAddr(clé)` : il faut vérifier sur console s'il se ramène à TPIDRURO plus un décalage, ce qui permettrait de l'écrire en assembleur en ligne ;
  2. garder les registres en variables locales dans chaque fonction, et ne synchroniser qu'aux appels ;
  3. utiliser des globales ordinaires si un seul thread exécute du code du jeu. PES5 crée des threads, donc à vérifier.

**Imports et COM**
- Les appels au noyau Xbox passent par des adresses synthétiques (0xFE0000xx), reconnues par le dispatcher d'appels indirects (`RECOMP_ICALL`).
- Pour PES5 : au chargement, remplir chaque case de l'IAT avec une adresse synthétique, associée à une fonction Windows réimplémentée.
- Les objets COM (Direct3D 8, DirectSound, DirectInput) suivent le même principe via des tables de méthodes situées dans la mémoire du jeu. C'est déjà ce que fait la couche D3D8 de xboxrecomp.

**Instructions**
- Le traducteur gère `fsin`, `fcos`, `fpatan`, `fyl2x`, `fnsave`, `pushal`, MMX (avec une modélisation des registres mm0 à mm7) et `femms`, qui manquaient à repentogxm.
- Le **3DNow!** (`pfmul`…) n'est pas géré. Il faudra que `cpuid` annonce un processeur sans 3DNow!.
- `cpuid` est traduit en appel de `xbox_Cpuid(feuille, sous-feuille, sortie)`, une fonction du runtime : on contrôle entièrement le processeur annoncé au jeu. Le test de présence de `cpuid` via `pushfd`/`popfd` est géré.

**Direct3D 8**
- La couche de xboxrecomp (`src/d3d/`) suit les états de rendu, gère les ressources et émule le pipeline fixe avec des shaders. Son moteur principal est D3D11 ; la sortie OpenGL (`d3d8_gl.c`, environ 1 000 lignes) est plus partielle.
- Ses tables de méthodes suivent le D3D8 de l'**Xbox** (`d3d8_xbox.h`). Pour PES5, il faut celles du D3D8 du **PC**, dont l'ordre des méthodes est documenté dans `d3d8.h`.
- Les objets et leurs tables doivent vivre dans la mémoire du jeu (adresses 32 bits), et leurs méthodes être des adresses synthétiques.

**Compilateur**
- Le runtime prévoit GCC et Clang, en plus de MSVC.
- Les intrinsèques SSE ne sont utilisées que sur x86 ; ailleurs, il y a une version en C portable (prévue pour arm64).

## Résultats sur PES5.exe

### Recherche des fonctions (`run_disasm.py`, 6 minutes, 1,8 Go de mémoire)

| Mesure | Résultat |
|---|---|
| Instructions désassemblées | 2 378 606 |
| Tables de sauts reconnues dans le code | 3 782 |
| Fonctions trouvées | **28 878**, dont 21 914 cibles d'appels directs, 2 293 trouvées dans des tables de données, 1 953 dont l'adresse est prise comme constante, et 2 374 alias de sauts terminaux |
| Appels de fonctions Windows (via l'IAT) | 852 |
| Instructions atteignables en suivant le flux | 69,4 % |

Le traducteur a reconnu tout seul les mécanismes du runtime Visual C++ : `__SEH_prolog` (0x8A2ED8), `__SEH_epilog` (0x8A2F13), `setjmp` (0x89E56C) et `longjmp` (0x89E498).

**Anomalie à corriger** : 64 fonctions contiguës (0x8A7434 à 0x8A78B2, dans le runtime C) ont une fin calculée à 0xC3EECE, en plein dans les données. Elles ne sont pas traduites.

### Traduction du point d'entrée (0x89E231)

- 466 octets, 132 instructions x86 : **346 lignes de C lisibles**. C'est le démarrage standard du runtime Visual C++ (`GetVersionExA` via l'IAT, vérification des signatures `MZ`/`PE`…).
- **Compilé pour la Vita** (`arm-vita-eabi-gcc -O2`, avec `recomp_types.h` de xboxrecomp) : **aucune erreur, aucun avertissement**.
- Code machine obtenu : 1 010 instructions ARM, soit un facteur d'expansion de **7,7**. Ce chiffre est gonflé par l'instrumentation des appels indirects (trace, compteurs), à désactiver dans une version de production.
- Registres en TLS : **8 appels** à `__emutls_get_address` pour toute la fonction. GCC ne calcule l'adresse de chaque registre qu'une fois par fonction. Le surcoût existe donc à chaque appel de fonction, ce qui pèse surtout sur les petites fonctions très appelées, mais pas à chaque accès.

### Traduction de tout l'exe (`run_recomp.py --all`, 2 min de chargement + 98 s)

- **28 950 fonctions traduites sur 28 950**, aucun échec.
- Résultat : un seul `recompiled.c` de **200 Mo** (4,9 millions de lignes), découpé en 51 lots d'environ 4 Mo par `tools/pe2xrecomp/split_c.py`.
- Une instruction que le traducteur ne sait pas gérer n'est jamais ignorée en silence : elle devient `RECOMP_UNIMPL(...)`, qui la signale à l'exécution. **3 003 sites, dans seulement 106 fonctions (0,37 %)** :

| Fonctions | Contenu | Traitement |
|---|---|---|
| 72 | 3DNow! d'AMD (`pfmul` ×1 378, `pfadd` ×757, `pfsub`, `pfacc`, `pfrcp`…) | versions réservées aux processeurs AMD : `cpuid` annoncera un processeur sans 3DNow! |
| 6 | SSE2 / MMX pas encore gérés (`mulpd`, `andpd`, `orpd`, `movlpd`, `pshufd`, `psrlq`…) | les ajouter au traducteur, ou les éviter aussi via `cpuid` |
| 28 | données prises pour du code (`in al, 0x95`, `bound`, `lds`, `aaa`…) | jamais appelées : rien à faire |

**Conclusion : aucune instruction réellement utile au jeu ne manque**, pourvu que `cpuid` annonce le bon processeur.

Les fonctions traduites couvrent 7,37 Mo et 2 116 238 instructions x86. Ces chiffres comptent deux fois les zones partagées par une fonction et ses alias de sauts terminaux.

À noter : l'instrumentation des appels indirects (`g_icall_trace`, compteurs) n'a pas d'interrupteur. Il faudra en ajouter un pour la Vita.

### Compilation d'un lot pour la Vita

Lot `part_020.c` : 105 fonctions du jeu, 141 102 octets et 39 522 instructions x86, compilé avec `arm-vita-eabi-gcc -O2`.

| Mesure | Résultat |
|---|---|
| Erreurs / avertissements | **0 / 0** |
| Durée | 82 s pour ce lot de 4 Mo. Les 51 lots prendraient environ 70 min sur un cœur, à paralléliser. |
| Code ARM produit | 568 388 octets : **facteur 4,0** en taille, environ 3,6 instructions ARM par instruction x86 |
| Extrapolation à tout PES5 (7,13 Mo de x86) | **environ 29 Mo de code ARM**, instrumentation comprise. Pour comparaison, repentogxm fait 22 Mo pour Isaac. |

Avec l'image du jeu (59 Mo) et un tas mémoire, l'ensemble tient dans la mémoire d'une application Vita.

## Suite du chantier

**Bilan : la traduction de PES5.exe en C est faite et vérifiée sur le fond.** Il reste à écrire tout ce qui entoure ce code pour qu'il s'exécute.

1. **Runtime minimal sur Windows 32 bits (validation sur PC)** :
   - réserver un bloc pour la mémoire du jeu et y copier les sections de l'exe ;
   - fixer `g_xbox_mem_offset` ;
   - remplir l'IAT avec des adresses synthétiques et brancher les fonctions Windows, en traduisant les pointeurs à la frontière ;
   - objectif : faire tourner le démarrage du runtime C de PES5 jusqu'à `WinMain`.
2. **`xbox_Cpuid`** : annoncer un processeur sans 3DNow! (et peut-être sans SSE2), puis vérifier que le jeu prend bien ses versions de code génériques.
3. **Couche Windows** : les 204 fonctions système, plus COM (`CoCreateInstance` pour DirectSound 8, DirectMusic, DirectShow) et `Direct3DCreate8` / `DirectInput8Create`.
4. **Direct3D 8 du PC** : adapter la couche de xboxrecomp (tables de méthodes du PC, sortie vitaGL).
5. **Spécificités Vita** :
   - registres sans TLS émulée ;
   - accès mémoire sans `volatile` ;
   - interrupteur pour l'instrumentation ;
   - surveillance de la taille du code.
6. Corriger l'anomalie du désassembleur (64 fonctions mal délimitées).
