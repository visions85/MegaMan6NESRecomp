/* MM4's Drill Bomb (weapon 25; mm4_weapons.json "Drill Bomb", special AI
 * 3A:8E31). A B press with none out fires one drill (cost 1) at x +16 / -15,
 * y -1, flying at 04.00 px per frame (sub $46's 3-frame anim):
 * - It explodes on a new B press (from its third frame on), on a wall in
 *   front, or on touching an enemy (at the enemy's position, as MM4 moves the
 *   explosion onto what it hit). The drill itself does no damage.
 * - The explosion (MM6's small explosion, type $17's frames, sound $36) is a
 *   28 x 28 box that hits every target in it once (shot byte $E2: MM4 enemies
 *   take MM4's Drill table, others 2) and lasts the explosion's frames.
 * State: Shot.phase (FLY, BOOM), Shot.timer; W_MISC/+1 = targets hit. */
#include "mm6_weapons_ai.h"
#include "mm6_crossover.h"                                     /* MM2 Crash Bomber walls */

enum { FLY = 0, BOOM = 1 };

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || !wpn4_can_pay(k, 1) || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x + (right ? 16 : -15), y - 1, right, 0, wpn_hitbox(16, 8), 1, 3);
    if (s < 0) return 0;
    wpn_set_speed(s, right ? 0x400 : -0x400, 0);
    wpn_use(k, 1);
    return 1;
}

static void boom(Shot *o)
{
    o->phase = BOOM; o->timer = 0; o->vx = 0;
    o->hitbox = wpn_hitbox(28, 28);
    wpn_mask_clear(W_MISC);
    wpn_explode(o);
    int x = wpx(o->x), y = wpx(o->y);                 /* MM2 Crash Bomber walls: any explosion breaks them */
    mm6_crossover_crash_blast(x - 14, y - 14, x + 14, y + 14);
    SOUND(0x36);
}

static void shot(Shot *o)
{
    if (o->phase == FLY) {
        o->loop = 1; o->shot = 0;                     /* MM6 still deletes it off screen */
        if (o->timer < 0xFF) ++o->timer;
        int t = wpn_target(o, 0x15);
        int wall = wpn_solid(wpx(o->x) + (o->right ? 8 : -8), wpx(o->y));
        int press = o->timer > 2 && wpn_sel_k() == 25 && (wpn_buttons_new() & 0x40);
        if (t >= 0) {
            o->x = (int32_t)(R(0x046F + t) << 16 | R(0x0486 + t) << 8);
            o->y = (int32_t)R(0x04CB + t) << 8;
        }
        if (t >= 0 || wall || press) { boom(o); o->nohit = 1; o->shot = 0xE2; wpn_hit_once(o, 0xE2, W_MISC); return; }
        o->x += o->vx;
        return;
    }
    o->nohit = 1; o->shot = 0xE2;
    wpn_hit_once(o, 0xE2, W_MISC);
    if (++o->timer >= wpn_expl_frames()) o->fate = 2;
}

static const WpnDef k_def = {fire, shot, 0, 0, 0};
const WpnDef *mm6_wpn4_drill(void) { return &k_def; }
