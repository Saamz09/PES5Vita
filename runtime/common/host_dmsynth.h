/* Entrées du synthétiseur (host_dmsynth.c) utilisées par les motifs DirectMusic
 * (host_dmotifs.c). Les fonctions « synth_ » s'appellent verrou pris (host_dmsynth_lock). */
#pragma once
#include <stdint.h>

typedef struct SynthBanque SynthBanque;

void host_dmsynth_lock(void);
void host_dmsynth_unlock(void);

/* Banque DLS complète lue en mémoire (fichier RIFF « DLS ») ; les échantillons sont copiés
 * dans la mémoire du jeu. À appeler sans le verrou. NULL si elle n'est pas lisible. */
SynthBanque *host_dmsynth_banque(const uint8_t *riff, uint32_t taille);
void host_dmsynth_banque_fin(SynthBanque *b);

/* Joue une note d'une banque dans `retard` trames, pendant `duree` trames.
 * proprio : identifie la lecture (synth_relacher) ; voie : volume commun (synth_volume). */
#define SYNTH_VOIES 64
void synth_note(SynthBanque *b, uint32_t patch, int note, int velocite, int volume, int panoramique,
                int32_t duree, int32_t retard, uint32_t proprio, int voie);
void synth_relacher(uint32_t proprio);
void synth_volume(int voie, float gain);

/* Fourni par host_dmotifs.c : appelé par le mixage, verrou pris, avant de rendre `frames` trames. */
void host_dmotifs_avance(int frames, int rate);
