/* Fonctions natives (host_native.c) selon le jeu : lesquelles existent, et à quelles adresses.
 *
 * Les trois jeux partagent la bibliothèque C de Microsoft, D3DX et une partie du moteur de Konami.
 * Dans host_native.c, une fonction commune porte son adresse dans PES5 ou, si PES5 ne l'a pas, dans
 * PES3 ; ce fichier lui donne son adresse dans le jeu construit. */
#ifndef HOST_NATIVE_JEU_H
#define HOST_NATIVE_JEU_H

#if defined(JEU_PES3)

#define host_native_0089F498 host_native_0043BE30        /* _ftol2 */
#define sub_0089F498 sub_0043BE30
#define host_native_008A6FBD host_native_00444791        /* floor */
#define sub_008A6FBD sub_00444791
#define host_native_008C3CE0 host_native_004070B0        /* D3DXMatrixMultiply */
#define sub_008C3CE0 sub_004070B0
#define host_native_008C39E0 host_native_00406DB0        /* D3DXVec3TransformNormal */
#define sub_008C39E0 sub_00406DB0
#define host_native_008C3A90 host_native_00406E60        /* D3DXVec3Transform */
#define sub_008C3A90 sub_00406E60
#define host_native_008C4DF0 host_native_004081C0        /* D3DXQuaternionMultiply */
#define sub_008C4DF0 sub_004081C0
#define host_native_0042C360 host_native_0041FDC0        /* texture à palette */
#define sub_0042C360 sub_0041FDC0
#define sub_0042B9A0 host_native_0041F400                /* palette de cette conversion */
#define RETOUR_PALETTE    0x0041FDD8u
#define SIGNES_QUATERNION 0x00F03100u
#define ORDRE_PALETTE     0x008EBDF0u
#define NATIF_VEC4        1                             /* D3DXVec4Transform */
#define NATIF_ENTIERS64   1                             /* __allmul, __aulldiv, __aulldvrm */
#define NATIF_PALETTE     1                             /* palette de 256 couleurs */
#define NATIF_NOMS        1                             /* noms sur les maillots */
#define NOM_MATRICE       0x00CC7890u
#define NATIF_PES3        1                             /* puissance, 16 couleurs, boîtes */

#elif defined(JEU_PES4)

#define host_native_0089F498 host_native_008ED448        /* _ftol2 */
#define sub_0089F498 sub_008ED448
#define host_native_008A6FBD host_native_008F691D        /* floor */
#define sub_008A6FBD sub_008F691D
#define host_native_008C3CE0 host_native_00910260        /* D3DXMatrixMultiply */
#define sub_008C3CE0 sub_00910260
#define host_native_008C39E0 host_native_0090FF60        /* D3DXVec3TransformNormal */
#define sub_008C39E0 sub_0090FF60
#define host_native_008C3A90 host_native_00910010        /* D3DXVec3Transform */
#define sub_008C3A90 sub_00910010
#define host_native_008C4DF0 host_native_00911370        /* D3DXQuaternionMultiply */
#define sub_008C4DF0 sub_00911370
#define host_native_00407000 host_native_009101B0        /* D3DXVec4Transform */
#define sub_00407000 sub_009101B0
#define host_native_0043D330 host_native_008ED990        /* __allmul */
#define sub_0043D330 sub_008ED990
#define host_native_008569A0 host_native_008EE4D0        /* __aulldiv */
#define sub_008569A0 sub_008EE4D0
#define host_native_004481C0 host_native_008EE430        /* __aulldvrm */
#define sub_004481C0 sub_008EE430
#define host_native_0042F740 host_native_0044AAE0        /* texture par blocs de 16 x 16 */
#define sub_0042F740 sub_0044AAE0
#define host_native_0042C360 host_native_00443140        /* texture à palette */
#define sub_0042C360 sub_00443140
#define host_native_0041F400 host_native_00442780        /* palette de cette conversion */
#define sub_0041F400 sub_00442780
#define sub_0042B9A0 host_native_0041F400
#define host_native_00426C00 host_native_0044A4C0        /* test de visibilité (SSE) */
#define sub_00426C00 sub_0044A4C0
#define host_native_004195F0 host_native_0067B290        /* nombre en virgule fixe */
#define sub_004195F0 sub_0067B290
#define RETOUR_PALETTE    0x00443158u
#define SIGNES_QUATERNION 0x04E5F100u
#define ORDRE_PALETTE     0x00A04F98u
#define ORDRE_BLOCS       0x00A05370u
#define VIS_MATRICE       0x0223ED60u
#define VIS_CONSTANTES    0x00A05330u
#define DEUX_PUISSANCE_32 0x009A57DCu
#define NATIF_VEC4        1
#define NATIF_ENTIERS64   1
#define NATIF_PALETTE     1
#define NATIF_NOMS        1
#define NOM_MATRICE       0x023816F0u
#define NATIF_BLOCS       1                             /* texture par blocs de 16 x 16 */
#define NATIF_MOTEUR3D    1                             /* visibilité SSE, virgule fixe */
#define host_native_00606860 host_native_006B75E0        /* direction entre deux points */
#define sub_00606860 sub_006B75E0
#define host_native_005B5410 host_native_0068DDE0        /* direction d'un vecteur entier */
#define sub_005B5410 sub_0068DDE0
#define host_native_00643C40 host_native_006B7610        /* carré d'une distance (adresse de PES3) */
#define sub_00643C40 sub_006B7610
#define NATIF_PLACEMENT   1                             /* placement des joueurs aux arrêts de jeu */
#define TABLE_DIRECTION   0x009DB770u
#define MATCH             0x00ABEA70u                    /* pointeurs : état du match, pas de jeu, ballon */
#define MATCH_PAS         0x00ABEA74u
#define BALLON            0x00ABECBCu
#define JOUEURS           0x04E3C3A0u                    /* arbitre, puis 2 x 11 joueurs de 0x278 octets */
#define LIGNE_DE_BUT      0x009AFB50u
#define POTEAU_RAYON2     0x009DCE78u
#define PIQUET_RAYON2     0x009AFA78u

#else                                                   /* PES5 */

#define RETOUR_PALETTE    0x0042C378u
#define SIGNES_QUATERNION 0x03C18100u
#define ORDRE_BLOCS       0x00B12FE8u
#define VIS_MATRICE       0x00F75AB0u
#define VIS_CONSTANTES    0x00B12C50u
#define DEUX_PUISSANCE_32 0x00ACEA84u
#define NATIF_BLOCS       1
#define NATIF_MOTEUR3D    1

#endif
#endif
