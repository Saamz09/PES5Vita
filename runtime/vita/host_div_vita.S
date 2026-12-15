@ Divisions 64 bits plus rapides quand les nombres tiennent en 32 bits (Vita).
@
@ Le code traduit écrit chaque division x86 (div, idiv : edx:eax divisé par un registre) comme
@ une division 64 bits en C. Le Cortex-A9 n'a pas d'instruction de division : GCC appelle
@ alors __aeabi_uldivmod ou __aeabi_ldivmod (libgcc), lentes, même quand edx vaut 0 ou
@ prolonge seulement le signe de eax (presque toujours : xor edx, edx ou cdq).
@
@ L'édition de liens (-Wl,--wrap, voir build_vita.sh) envoie ces appels ici. Quand le
@ dividende et le diviseur tiennent en 32 bits (et que le diviseur n'est pas nul), on passe
@ par la division 32 bits de libgcc, nettement plus courte ; le résultat est le même au bit
@ près. Les autres cas (diviseur nul, INT_MIN / -1, nombres plus grands) vont à la
@ version d'origine (__real_…). Contrat AEABI : dividende r0:r1, diviseur r2:r3 ; quotient
@ rendu dans r0:r1, reste dans r2:r3. Vérifié au lancement par host_div_selftest
@ (host_vita_main.c), qui compare les deux versions.

    .syntax unified
    .thumb
    .text

    .global __wrap___aeabi_uldivmod
    .type   __wrap___aeabi_uldivmod, %function
    .thumb_func
__wrap___aeabi_uldivmod:
    orrs    ip, r1, r3              @ une partie haute non nulle : version d'origine
    bne     1f
    cbz     r2, 1f                  @ diviseur nul : version d'origine
    push    {r4, lr}
    mov     r1, r2
    bl      __aeabi_uidivmod        @ r0 = quotient, r1 = reste
    mov     r2, r1
    movs    r1, #0
    movs    r3, #0
    pop     {r4, pc}
1:  push    {r4, lr}
    bl      __real___aeabi_uldivmod
    pop     {r4, pc}
    .size   __wrap___aeabi_uldivmod, . - __wrap___aeabi_uldivmod

    .global __wrap___aeabi_ldivmod
    .type   __wrap___aeabi_ldivmod, %function
    .thumb_func
__wrap___aeabi_ldivmod:
    cmp     r1, r0, asr #31         @ dividende sur 32 bits signés ?
    bne     2f
    cmp     r3, r2, asr #31         @ diviseur sur 32 bits signés ?
    bne     2f
    cbz     r2, 2f                  @ diviseur nul
    cmn     r2, #1                  @ INT_MIN / -1 : quotient hors des 32 bits
    bne     3f
    cmp     r0, #0x80000000
    beq     2f
3:  push    {r4, lr}
    mov     r1, r2
    bl      __aeabi_idivmod         @ r0 = quotient, r1 = reste (signés)
    mov     r2, r1
    asrs    r1, r0, #31
    asrs    r3, r2, #31
    pop     {r4, pc}
2:  push    {r4, lr}
    bl      __real___aeabi_ldivmod
    pop     {r4, pc}
    .size   __wrap___aeabi_ldivmod, . - __wrap___aeabi_ldivmod
