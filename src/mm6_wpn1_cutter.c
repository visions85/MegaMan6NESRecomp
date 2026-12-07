/* MM1's Rolling Cutter (weapon 43, MM1 id 1; MM1_WEAPONS.md 3.1: fire_cutter
 * 05:$A76D, cutter_flight 05:$A393, shotcoll_cutter 05:$A2AB).
 * - New B press, no cutter out (one at a time), energy left: cost 1. Record
 *   14: x +12, y -4, 2.00 forward and 2.00 up, MM6's shooting pose.
 * - Outbound for $2A frames: the y speed falls by 00.1A a frame (up +).
 * - Then it homes on Mega Man: speed 2.80 + 00.08 a frame on the dominant
 *   axis, the other axis in proportion (proportional_velocity F:$F8C6); the
 *   throw kick 2.80 decays by 00.20 a frame and pulls the y speed down. Caught
 *   within 12 px on both axes.
 * - No terrain; lost off the screen. Pierces: each enemy is hit once on the
 *   way out and once on the way back (MM1: once per overlap). Shot byte $E2:
 *   MM1 enemies take MM1's Cutter table, others 2. Hit box 16 x 16.
 * Not done: MM1's air throw pose (anim $6F) and the contact quirk of anims
 * $4C-$53 (05:$A1E5, uncertain). State: Shot.phase 0 out / 1 home, Shot.timer
 * = $61; W_MISC 0-1 the kick, 2-3 the return speed, 4-5 the hit mask. */
#include "mm6_weapons_ai.h"
#include <stdlib.h>

#define KICK W_MISC
#define SPEED (W_MISC + 2)
#define MASK (W_MISC + 4)

static int get16(int a) { return R(a) | R(a + 1) << 8; }
static void put16(int a, int v) { W(a, v); W(a + 1, v >> 8); }

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x + (right ? 12 : -12), y - 4, right, 0xE2, wpn_hitbox(16, 16), 1, 7);
    if (s < 0) return 0;
    wpn_set_speed(s, right ? 0x200 : -0x200, -0x200);
    put16(KICK, 0x280); put16(SPEED, 0); wpn_mask_clear(MASK);
    wpn_use(k, 1);
    return 1;
}

static void shot(Shot *o)
{
    o->loop = 1; o->nohit = 1;
    if (o->phase == 0) {
        if (o->timer >= 0x2A) { o->phase = 1; put16(SPEED, 0x280); wpn_mask_clear(MASK); }
        else { o->timer++; o->vy += 0x1A; }
    }
    if (o->phase == 1) {
        int px, py;
        wpn_player_pos(&px, &py);
        int dx = px - wpx(o->x), dy = wpx(o->y) - py;            /* dy > 0: below Mega Man */
        int adx = abs(dx), ady = abs(dy), sp = get16(SPEED) + 8;
        put16(SPEED, sp);
        o->right = dx >= 0;
        int vx, vy;                                                 /* proportional_velocity */
        if (adx >= ady) { vx = sp; vy = adx ? sp * ady / adx : 0; }
        else { vy = sp; vx = sp * adx / ady; }
        o->vx = o->right ? vx : -vx;
        o->vy = dy >= 0 ? -vy : vy;
        if (adx < 12 && ady < 12) { o->fate = 2; return; }          /* caught */
        int kick = get16(KICK);
        if (kick) { kick -= 0x20; if (kick < 0) kick = 0; put16(KICK, kick); o->vy += kick; }
    }
    o->x += o->vx; o->y += o->vy;
    if (wpn1_off(o)) { o->fate = 2; return; }
    wpn_hit_once(o, 0xE2, MASK);
}

static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn1_cutter(void) { return &k_def; }
