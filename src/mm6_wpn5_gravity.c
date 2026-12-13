/* MM5's Gravity Hold (weapon 33; mm5_weapons.json id 7, fire 1B:$947B, AI
 * 1D:$B0F7). A B press with none out (cost 4, sound) puts the object (sub
 * $62, one tile) at the screen's centre, x = camera + $80, y $80, for 6
 * frames, and flashes the background colour white ($20) for those frames
 * (MM6 / MM2 / MM3 stages only: MM4's and MM5's palette runtimes own $0360).
 * MM5's hit index 7 covers the whole screen: every target on screen takes
 * one hit (shot byte $E3: MM5 objects take MM5's Gravity table through
 * mm6_weapons_mm5_damage, others 3). MM5 enemies it kills fall upward off
 * the screen (mm6_weapons_mm5_gravity_kill tells mm6_enemies.c). Never
 * consumed, no pose. State: Shot.timer (frames), Shot.aux = the BG colour
 * it replaced; W_MISC/+1 = targets hit. */
#include "mm6_weapons_ai.h"
#include "mm6_crossover.h"

#define LIFE 6
#define BG0 0x0360                                   /* MM6's palette buffer: BG colour 0 */

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int s = wpn_spawn(k, 0, wpn_cam_x() + 0x80, 0x80, wpn_player_right(), 0, wpn_hitbox(8, 8), 1, 1);
    if (s < 0) return 0;
    wpn_use(k, 4);
    wpn_mask_clear(W_MISC);
    SOUND(0x58);
    return 0;
}

static void shot(Shot *o)
{
    o->nohit = 1; o->shot = 0xE3; o->anim = 0;
    o->x = (int32_t)(wpn_cam_x() + 0x80) << 8;
    int flash = mm6_crossover_current() < 16 || mm6x_is_wily2(mm6_crossover_current());   /* not in MM4 / MM5 / MM1 stages: their palette runtimes own $0360 */
    if (o->timer == 0) { o->aux = R(BG0); if (flash) { W(BG0, 0x20); W(0x46, R(0x46) + 1); } }
    if (o->timer < LIFE) {
        for (int t = 0x15; t >= (wpn_foe() ? 0 : 8); --t) {   /* the whole screen, once each ([B1b] a foe's: Mega Man, "slot 0") */
            int m = R(W_MISC) | R(W_MISC + 1) << 8, b = t >= 8 ? t - 8 : 15;
            if ((m >> b & 1) || !wpn_hittable(t)) continue;
            int x = R(0x046F + t) << 8 | R(0x0486 + t);
            if (!wpn_on_screen_x(x, 0)) continue;
            m |= 1 << b;
            W(W_MISC, m); W(W_MISC + 1, m >> 8);
            wpn_hit(t, 0xE3);
        }
    }
    if (++o->timer >= LIFE || wpn_sel_k() != 33) {
        if (flash) { W(BG0, o->aux); W(0x46, R(0x46) + 1); }
        o->fate = 2;
    }
}

static const WpnDef k_def = {fire, shot, 1, 0, 0, 0};
const WpnDef *mm6_wpn5_gravity(void) { return &k_def; }
