/* Lecture des fichiers RIFF (banques DLS, styles et segments DirectMusic). */
#pragma once
#include <stdint.h>
#include <string.h>

typedef struct { const uint8_t *p; uint32_t n; char t[5]; } RiffBloc;

static inline uint32_t riff_u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline uint16_t riff_u16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }

/* Bloc suivant de [*pos, fin). Pour LIST et RIFF, le type et le contenu sont ceux de la liste. */
static inline int riff_suivant(const uint8_t *d, uint32_t *pos, uint32_t fin, RiffBloc *b) {
    if (*pos > fin || fin - *pos < 8) return 0;
    uint32_t n = riff_u32(d + *pos + 4), liste = !memcmp(d + *pos, "RIFF", 4) || !memcmp(d + *pos, "LIST", 4);
    if (n > fin - *pos - 8 || (liste && n < 4)) return 0;
    memcpy(b->t, d + *pos + (liste ? 8 : 0), 4);
    b->t[4] = 0;
    b->p = d + *pos + (liste ? 12 : 8);
    b->n = liste ? n - 4 : n;
    *pos += 8 + n + (n & 1);
    return 1;
}
#define RIFF_EST(b, nom) (!memcmp((b).t, nom, 4))
#define RIFF_PARCOURS(b, d, n) for (uint32_t pos_ = 0; riff_suivant(d, &pos_, n, &(b));)

/* Contenu d'un fichier « RIFF <type> » en mémoire ; 0 si ce n'en est pas un. */
static inline int riff_ouvre(const uint8_t *d, uint32_t taille, const char *type, RiffBloc *b) {
    uint32_t pos = 0;
    if (taille < 12 || memcmp(d, "RIFF", 4) || memcmp(d + 8, type, 4)) return 0;
    uint32_t n = riff_u32(d + 4) + 8;
    return riff_suivant(d, &pos, n < taille ? n : taille, b);
}
