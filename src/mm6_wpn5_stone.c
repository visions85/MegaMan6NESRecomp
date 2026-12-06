/* MM5's Power Stone (weapon 35; mm5_weapons.json id 6, fire 1B:$9416, AI
 * 1D:$B679). A B press with no shot out (cost 1) puts 3 stones (sub $AF) at
 * (+20, +16), (-20, +16) and (0, -24) from Mega Man with angles 2, 6 and 12
 * (16 directions, 0 = up, clockwise).
 * - Each stone moves at 8.00 px per frame (F:$F470 speed row $48) along its
 *   angle for `period` frames, then turns one step counter-clockwise; every
 *   4 steps the period grows by 1, so they circle the point they were thrown
 *   from in a widening spiral. No terrain.
 * - It goes once the period reaches 8 and it is off screen (MM6's own
 *   off-screen deletion is skipped until then).
 * - Anim: frames 0-3 of 5, then it holds frame 3 (1D:$B6AA).
 * - Hits through MM6's shot test (shot byte $E2: MM5 objects take MM5's
 *   Stone table, others 2), consumed by what it hits.
 * State: Shot.timer = frames left on this heading, Shot.phase = period,
 * Shot.aux = angle | age (frames, up to 15) << 4. */
#include "mm6_weapons_ai.h"

static const int k_row48[5] = {0, 783, 1448, 1892, 2048};      /* 0, 3.06, 5.66, 7.39, 8.00 */

static int fire(int k)
{
    static const int8_t dx[3] = {20, -20, 0}, dy[3] = {16, 16, -24};
    static const uint8_t ang[3] = {2, 6, 12};
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int x, y, right = wpn_player_right(), n = 0;
    wpn_player_pos(&x, &y);
    for (int i = 0; i < 3; ++i) {
        int s = wpn_spawn(k, 0, x + dx[i], y + dy[i], right, 0xE2, wpn_hitbox(16, 16), 1, 3);
        if (s < 0) break;
        W(0x03E6 + s - 1, ang[i]);                             /* S_AUX */
        W(0x060D + s, 1);                                      /* period */
        ++n;
    }
    if (!n) return 0;
    wpn_use(k, 1);
    return 1;
}

static void shot(Shot *o)
{
    int a = o->aux & 15, age = o->aux >> 4;
    int x = wpx(o->x), y = wpx(o->y);
    int off = !wpn_on_screen_x(x, 0) || y < 0 || y > 0xEF;
    if (!o->timer) {
        wpn5_vel16(a, k_row48, &o->vx, &o->vy);
        a = (a - 1) & 15;
        if (!(a & 3)) ++o->phase;
        o->timer = o->phase;
        if (o->phase >= 8 && off) { o->fate = 2; return; }
    }
    o->x += o->vx; o->y += o->vy;
    --o->timer;
    if (age < 15) ++age;
    o->aux = a | age << 4;
    o->anim = age / 5 < 3 ? age / 5 : 3;
    o->nohit = off;                                            /* MM5 keeps it off screen until the period is 8 */
}

static const WpnDef k_def = {fire, shot, 0, 0, 0, 0};
const WpnDef *mm6_wpn5_stone(void) { return &k_def; }
