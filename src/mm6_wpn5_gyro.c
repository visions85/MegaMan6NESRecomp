/* MM5's Gyro Attack (weapon 36; mm5_weapons.json id 2, fire 1B:$923B, AI
 * 1D:$B44B). A B press with no shot out (cost 1) throws one propeller (sub
 * $AA) from x +20 / -20, y -1, at 03.00 px per frame forward.
 * - Steering: the first frame Up or Down is held it turns straight up or
 *   down at 03.00 and keeps that course (MM5 then switches to $B45E).
 * - No terrain; MM6 deletes it off screen.
 * - Hits through MM6's shot test (shot byte $E2: MM5 objects take MM5's
 *   Gyro table, others 2), consumed by what it hits.
 * - Its 4 frames (2 each) use 18 tiles: one tile set per frame (tileset()).
 *   MM5 repeats sound $41 every 36 frames in flight; MM6 has none like it.
 * State: Shot.phase = age (anim), Shot.aux = 1 once steered. */
#include "mm6_weapons_ai.h"

#define K 36

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x + (right ? 20 : -20), y - 1, right, 0xE2, wpn_hitbox(16, 16), 1, 1);
    if (s < 0) return 0;
    wpn_set_speed(s, right ? 0x300 : -0x300, 0);
    wpn_use(k, 1);
    return 1;
}

static void shot(Shot *o)
{
    if (!o->aux && (wpn_buttons_held() & 0x0C) && wpn_sel_k() == K) {
        o->vx = 0; o->vy = (wpn_buttons_held() & 0x08) ? -0x300 : 0x300;
        o->aux = 1;
    }
    o->x += o->vx; o->y += o->vy;
    o->phase = (o->phase + 1) & 7;
    o->anim = o->phase >> 1;
}

static int tileset(void)
{
    int s = wpn_find(K, 0, -1);
    return s < 0 ? 0 : (R(0x060D + s) >> 1) & 3;
}

static const WpnDef k_def = {fire, shot, 0, 0, 0, tileset};
const WpnDef *mm6_wpn5_gyro(void) { return &k_def; }
