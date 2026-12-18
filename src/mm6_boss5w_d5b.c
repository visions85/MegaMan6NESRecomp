/* [D5b] Registration of D5b's castle objects (crossover 70 Dark Man 3, 71 Dark Man 4) with the MM5 castle
 * kinds (mm6_enemies5x.h, D5a) and the castle base's AI lookup (mm6_boss5w.h, D5a): see mm6_boss5w_d5b.h.
 *   k 70: $B3 the intro shell (code $6B) -> Dark Man 3 (mm6_boss5w_dark3.c); D5a's shell AI forwards it here.
 *   k 71: $A2 the fake Proto Man (code $5E, screen 3) -> the scene / the retry shell / Dark Man 4
 *         (mm6_boss5w_dark4.c); $49 the crusher (screen 0, mm6_set5_crusher.c). */
#include "mm6_boss5w_d5b.h"
#include <stdio.h>

int d5b_tracing(void) { return b5w_tracing(); }

int en5x_d5b_kind(int k, int type, En5xAnim *x, int cap)
{
    if (k == K_DM3) return d5b_dm3_kind(type, x, cap);
    if (k == K_DM4) return type == 0x49 ? 0 : d5b_dm4_kind(type, x, cap);
    return -1;
}
int en5x_d5b_types(int k, En5xType *out, int cap) { (void)k; (void)out; (void)cap; return 0; }

AiFn b5w_d5b_ai(uint8_t type)
{
    switch (type) {
    case 0xB3: return d5b_dm3_shell;          /* (reached through D5a's shell AI on k 70 only) */
    case 0xA2: return d5b_dm4_main;
    case 0x49: return d5b_crusher;
    default: return NULL;
    }
}
void b5w_d5b_frame(int k)
{
    if (k == K_DM4) d5b_crusher_frame(k);
}
