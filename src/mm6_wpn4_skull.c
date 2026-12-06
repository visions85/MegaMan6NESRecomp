/* MM4's Skull Barrier (weapon 30; mm4_weapons.json "Skull Barrier", special
 * AI 3A:8FE7). A B press with none out raises the barrier (sub $50's loop,
 * cost 2, no shooting pose: MM4 does not change Mega Man's pose for it):
 * - It stays on Mega Man (pinned to his position every frame) as a 44 x 44
 *   box; the first target it touches takes a hit (shot byte $E2: MM4 objects
 *   take MM4's Skull table, where values >= $80 mean the object is simply
 *   destroyed: mm6_enemies.c; others 2; shields tink) and the barrier is
 *   gone. MM6's own off-screen deletion and deflection are not used.
 * - An MM4 Robot Master's shot (class $D: MM6's shots pass it) breaks it
 *   too, and goes with it when its Skull value is >= $80 (3A:810B; all but
 *   Drill Man's blast; wpn4_barrier_boss_shot).
 * - It goes when another weapon is selected. */
#include "mm6_weapons_ai.h"

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || !wpn4_can_pay(k, 2) || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int x, y;
    wpn_player_pos(&x, &y);
    if (wpn_spawn(k, 0, x, y, wpn_player_right(), 0xE2, wpn_hitbox(44, 44), 1, 3) < 0) return 0;
    wpn_use(k, 2);
    SOUND(0x23);
    return 0;                                          /* no pose */
}

static void shot(Shot *o)
{
    if (wpn_sel_k() != 30) { o->fate = 2; return; }
    int x, y;
    wpn_player_pos(&x, &y);
    o->x = (int32_t)x << 8; o->y = (int32_t)y << 8;
    o->loop = 1; o->nohit = 1;
    int t = wpn_target(o, 0x15), destroy;
    if (t >= 0) { wpn_hit(t, 0xE2); o->fate = 2; return; }
    t = wpn4_barrier_boss_shot(o, &destroy);              /* a boss's shot (MM6 class $D) */
    if (t < 0) return;
    if (destroy) { W(0x03A0 + t, 0); W(0x03FC + t, 0xFF); W(0x03E5 + t, 0xFF); }   /* entity_deactivate (as 3F:E456) */
    o->fate = 2;
}

static const WpnDef k_def = {fire, shot, 1, 0, 0};
const WpnDef *mm6_wpn4_skull(void) { return &k_def; }
