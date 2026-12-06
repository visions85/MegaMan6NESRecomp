/* MM2's Quick Boomerang (fire_weapon_quick $DB3B, quick_boomerang_ai $DFCE;
 * MM2_WEAPONS.md). A new B press fires at once; while B stays held a counter
 * (MM2's $AB, here W_TIMER, cleared while B is up) runs to $0B and then
 * fires: one shot every 12 frames, or as soon as a slot frees. At most 4
 * out, 1 unit per 8 shots. Spawned 16 px ahead at Mega Man's y with x 4.71,
 * y 2.AA up; y speed -= 00.4B per frame for states 0-$11, at state $12 it
 * turns round, then += 00.4B; gone at state $23 (35 frames). No terrain
 * check. One 8x8 tile spinning through its 4 flip frames. */
#include "mm6_weapons_ai.h"

static int fire(int k)
{
    int held = (wpn_buttons_held() & 0x40) != 0, press = (wpn_buttons_new() & 0x40) != 0;
    if (!held) { W(W_TIMER, 0); return 0; }
    if (wpn_energy(k) < 0 || !wpn_can_shoot()) return 0;     /* MM2's dispatch refuses: no count */
    if (!press && R(W_TIMER) != 0x0B) { W(W_TIMER, R(W_TIMER) + 1); return 0; }
    if (wpn_count(k, 0) >= 4) return 0;                       /* counter stays at $0B: fires when one frees */
    int x, y, face = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x + (face ? 16 : -16), y, face, 0xE1, wpn_hitbox(8, 8), 1, 4);
    if (s < 0) return 0;
    wpn_set_speed(s, face ? 0x471 : -0x471, -0x2AA);
    wpn_use_every(k, 8);
    W(W_TIMER, 0);
    return 1;
}

static void shot(Shot *s)
{
    /* s->phase = MM2's ent_state */
    if (s->phase < 0x12) s->vy += 0x4B;                       /* MM2: y_vel -= 00.4B (up +) */
    else {
        if (s->phase == 0x12) { s->right = !s->right; s->vx = -s->vx; }
        if (s->phase >= 0x23) { s->fate = 2; return; }
        s->vy -= 0x4B;
    }
    s->phase++;
    s->x += s->vx; s->y += s->vy;
    s->loop = 1;
}

static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn_quick(void) { return &k_def; }
