/* MM1's Ice Slasher (weapon 45, MM1 id 2; MM1_WEAPONS.md 3.2: fire_ice_slasher
 * 05:$A784, shotcoll_ice 05:$A2B1).
 * - New B press, no slasher out (MM1's slot 5), energy left: cost 1. Record
 *   5: x +16, Mega Man's y, 4.00 forward. Passes walls and enemies; lost off
 *   the screen.
 * - It only freezes: any object it touches stops for 255 frames (ent_timer =
 *   $FF; here mm6_weapons_mm1_freeze: no AI, as Time Stopper), contact-only
 *   objects too (Fire Man's flame pillars, which turn solid: the stage's
 *   side; a pillar gets its own freeze timer, O_AUX = $FF, as its AI runs
 *   while frozen). MM1 freezes nothing during a boss fight: Robot Masters are not
 *   frozen; they get one hit per pass (shot byte $E1) when the hit can hurt
 *   them: an MM1 boss (its dmg1 row: Fire Man 4, others 0) or a boss whose
 *   weakness-chart MM1 pick is the Ice Slasher (mm6_weak.c). MM1's table is 0
 *   for every enemy, so other enemies take no damage; but each hit is still MM1's
 *   shot hit (F:$C8B2 enemy_hit_check: damage pending, sound $1B; the enemy's AI
 *   applies the 0): an MM1 enemy gets the Ice Slasher in its inbox (en_take_hits:
 *   sound $1B, no damage; a closed pose clanks), every other frame per slot as
 *   MM1 checks half the slots a frame. Not the flame pillars (a gimmick, no AI hit).
 * Hit box 16 x 16 (MM1 half 8 x 8). W_MISC 0-1: the bosses hit this pass. */
#include "mm6_weapons_ai.h"
int b2w_slot_boss(int t);   /* [A] mm6_boss2w.c */
#include "mm6_crossover.h"
#include "mm6_enemies.h"
#include "mm6_weak.h"
#include "mm6_weapons.h"

#define K 45
#define MASK W_MISC
enum { O_TYPE = 0x03A0, O_AUX = 0x03CE };

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x + (right ? 16 : -16), y, right, 0, wpn_hitbox(16, 16), 1, 7);
    if (s < 0) return 0;
    wpn_set_speed(s, right ? 0x400 : -0x400, 0);
    wpn_mask_clear(MASK);
    wpn_use(k, 1);
    return 1;
}

/* a Robot Master (MM1 freezes nothing in a boss fight): the crossover stage's
 * boss kind, or anything while MM6 shows a boss bar; *hurts = a hit can hurt it */
static int boss(int t, int *hurts)
{
    int st = mm6_crossover_current();
    *hurts = 0;
    if (st >= 0 && R(0x51) == 0) {
        if (mm6x_is_wily1(st) && R(0x0642)) { *hurts = 1; return 1; }   /* [B1a] an MM1 castle fight: no freeze, MM1's 0 hit */
        if (mm6x_is_mm5x(st) && R(0x0642)) { *hurts = 1; return 1; }    /* [G3] an MM5 castle fight: no freeze; b5w_shot_dmg rates it */
        int fb = b2w_slot_boss(t);                            /* [A] MM2's fortress bosses: their chart row */
        if (fb >= 0) { *hurts = mm6_weak_fortress_pick(fb, 1) == K; return 1; }
        if (mm6_enemies_boss_type(st) < 0 || R(O_TYPE + t) != mm6_enemies_boss_type(st)) return 0;
        *hurts = mm6x_is_mm1(st) || mm6_weak_pick(st, 1) == K;   /* [S1] */
        return 1;
    }
    if (!R(0x0642)) return 0;
    *hurts = mm6_weak_pick(MM6_WEAK_MM6 + R(0x063D), 1) == K;
    return 1;
}

static void shot(Shot *o)
{
    o->loop = 1; o->nohit = 1; o->shot = 0;
    o->x += o->vx;
    if (wpn1_off(o)) { o->fate = 2; return; }
    if (wpn_foe()) { o->shot = 0xE1; return; }               /* [B1b] a foe's slasher hurts by its shot byte, freezes nothing */
    int x = wpx(o->x), y = wpx(o->y), m = R(MASK) | R(MASK + 1) << 8, hurts;
    for (int t = wpn_target_box(x, y, 8, 8, 0x15, 1); t >= 0; t = wpn_target_box(x, y, 8, 8, t - 1, 1)) {
        if (!boss(t, &hurts)) {
            /* a flame pillar ($0F): MM1's flame AI keeps running frozen (the frozen pose,
             * its platform record, the resume): its own timer (mm6_gimmick1.c), not W's freeze */
            int t1 = mm6_enemies_mm1_type(t);
            if (t1 == 0x0F) { W(O_AUX + t, 0xFF); continue; }
            mm6_weapons_mm1_freeze(t, 0xFF);
            if (t1 >= 0 && !((R(0xF3) ^ t) & 1) && wpn_hittable(t)) wpn_hit(t, 0xE1);
            continue;
        }
        if (!hurts || (m >> (t - 8) & 1) || !wpn_hittable(t)) continue;
        m |= 1 << (t - 8);
        wpn_hit(t, 0xE1);
    }
    W(MASK, m); W(MASK + 1, m >> 8);
}

static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn1_ice(void) { return &k_def; }
