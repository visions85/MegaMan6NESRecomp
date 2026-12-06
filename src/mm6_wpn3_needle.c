/* MM3's Needle Cannon (init_needle_cannon $D1FB, straight mover routine $01;
 * MM3_WEAPONS.md). A new B press fires; holding B fires again every 8 frames
 * (MM3's $1F counter, here W_TIMER: $E0 while B is up, +$20 per held frame,
 * a wrap to 0 is a shot). At most 3 out, 1 unit per 4 shots. Spawned at
 * x +$0F / -$10 and Mega Man's y -2 / +2, alternating per shot (MM3's $3B,
 * here W_CHARGE); flies 4.00 straight. One 16x8 frame. */
#include "mm6_weapons_ai.h"

static int fire(int k)
{
    int held = (wpn_buttons_held() & 0x40) != 0, press = (wpn_buttons_new() & 0x40) != 0;
    if (!held) { W(W_TIMER, 0xE0); return 0; }
    W(W_TIMER, R(W_TIMER) + 0x20);
    if (!press && R(W_TIMER) != 0) return 0;
    if (wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, 0) >= 3) return 0;
    int x, y, face = wpn_player_right();
    wpn_player_pos(&x, &y);
    int par = R(W_CHARGE) & 1;
    int s = wpn_spawn(k, 0, x + (face ? 15 : -16), y + (par ? 2 : -2), face, 0xE1, wpn_hitbox(16, 8), 1, 3);
    if (s < 0) return 0;
    W(W_CHARGE, R(W_CHARGE) + 1);
    wpn_set_speed(s, face ? 0x400 : -0x400, 0);
    wpn_use_every(k, 4);
    return 1;
}
static void shot(Shot *o)
{
    o->x += o->vx;
    o->anim = 0;
}
static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn3_needle(void) { return &k_def; }
