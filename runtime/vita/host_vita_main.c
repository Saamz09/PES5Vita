/* Point d'entrée sur la PS Vita : tout le démarrage est dans la couche portable
 * (runtime/port/host_port_main.c), au-dessus de host_os_vita.c. */
#include "host_port.h"
#include <psp2/power.h>

/* Tas de la bibliothèque C (newlib) : petits objets de l'hôte seulement, la mémoire du
 * jeu étant un bloc à part (host_os_alloc_guest). Le plus gros : la lecture de PES5.exe
 * au démarrage (10 Mo, rendus aussitôt) et la conversion d'une texture 1024x1024 (4 Mo). */
int _newlib_heap_size_user = 24 * 1024 * 1024;

/* Divisions 64 bits (host_div_vita.S) : compare le raccourci 32 bits à la version de libgcc
 * (__real_…, qui rend le quotient ; le reste est vérifié par le calcul) sur des valeurs
 * particulières et pseudo-aléatoires, et note le résultat au journal. Environ 10 ms. */
uint64_t __real___aeabi_uldivmod(uint64_t a, uint64_t b);
int64_t __real___aeabi_ldivmod(int64_t a, int64_t b);

static uint32_t div_rnd(uint32_t *s) {
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}

static uint64_t div_val(uint32_t *s) {
    static const int32_t spec[] = { 0, 1, 2, 3, 7, 10, 100000, 0x7FFFFFFF, (int32_t)0x80000000, (int32_t)0x80000001, -1, -2 };
    uint32_t x = div_rnd(s), y = div_rnd(s);
    switch (y & 7u) {
    case 0: case 1: case 2: return x;                                          /* 32 bits non signés */
    case 3: case 4: return (uint64_t)(int64_t)(int32_t)x;                      /* 32 bits signés */
    case 5: return (uint64_t)(int64_t)((int32_t)(x % 2001u) - 1000);           /* petits */
    case 6: return y & 8u ? (uint64_t)(uint32_t)spec[x % 12u] : (uint64_t)(int64_t)spec[x % 12u];
    default: return (uint64_t)y << 32 | x;                                      /* 64 bits */
    }
}

static void host_div_selftest(void) {
    uint32_t s = 0x2545F491u, n = 0, bad = 0;
    for (int i = 0; i < 20000; i++) {
        uint64_t a = div_val(&s), b = div_val(&s);
        if (!b) b = 3;
        volatile uint64_t va = a, vb = b;
        uint64_t q = va / vb, r = va % vb, qr = __real___aeabi_uldivmod(a, b);
        bad += q != qr || r != a - qr * b;
        int64_t sa = (int64_t)a, sb = (int64_t)b;
        if (!(sa == INT64_MIN && sb == -1)) {
            volatile int64_t vsa = sa, vsb = sb;
            int64_t sq = vsa / vsb, sr = vsa % vsb, sqr = __real___aeabi_ldivmod(sa, sb);
            bad += sq != sqr || sr != (int64_t)((uint64_t)sa - (uint64_t)sqr * (uint64_t)sb);
            n++;
        }
        n++;
    }
    host_log("Divisions 64 bits (raccourci 32 bits) : %u cas comparés à libgcc, %u écart(s)", n, bad);
}

/* Fréquences maximales prévues par la console (par défaut : 333 MHz). Elles ne valent
 * que pour cette application et disparaissent à sa fermeture. */
int main(void) {
    host_cpu_enter();
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    host_log("Fréquences : processeur %d MHz, bus %d MHz, processeur graphique %d MHz",
             scePowerGetArmClockFrequency(), scePowerGetBusClockFrequency(), scePowerGetGpuClockFrequency());
    host_div_selftest();
    return host_port_main();
}
