/* MM4's Dive Missile (weapon 29; mm4_weapons.json "Dive Missile", special AI
 * 3A:8CA4). A B press with none out fires one missile (cost 1) at x +16 /
 * -15, y -1, flying at 04.00 px per frame along one of 16 headings (0 = up,
 * 4 = right, 8 = down, 12 = left), through terrain:
 * - For 600 frames, every second frame it picks the target with the nearest
 *   x (|dx|) on screen and turns one step toward it: v = (heading + 8 -
 *   target heading) & 15; v < 8 turns +1, v > 8 turns -1, v = 8 keeps it;
 *   between two cardinal headings (heading & 3) it keeps turning the way it
 *   turned last.
 * - Sprite by heading (MM4's table 3A:8D8E): $40 up, $41 diagonal up, $42
 *   level, $43 diagonal down, $44 down; mirrored on the right half.
 * - Shot byte $E2 (MM4 enemies: MM4's Dive table; others 2): an ordinary
 *   shot that MM6 deletes on a hit or off screen.
 * State: Shot.aux = heading | last turn +1 (bit 4) | frames / 256 (bits
 * 5-6), Shot.timer = frames & $FF. */
#include "mm6_weapons_ai.h"
#include "mm6_crossover.h"                                     /* MM2 Crash Bomber walls */
#include <math.h>
#include <stdlib.h>

#define HOMING_FRAMES 600
static const uint8_t k_kind[16] = {0, 1, 1, 1, 2, 3, 3, 3, 4, 3, 3, 3, 2, 1, 1, 1};
/* 4.0 px per frame * sin(heading * 22.5 deg), 1/256 px */
static const int16_t k_sin[16] = {0, 392, 724, 946, 1024, 946, 724, 392, 0, -392, -724, -946, -1024, -946, -724, -392};

static void steer(Shot *o, int h)
{
    int kind = k_kind[h];
    o->vx = k_sin[h]; o->vy = -k_sin[(h + 4) & 15];
    if (h != 0 && h != 8) o->right = h < 8;
    if (kind != o->kind) wpn_set_kind(o, kind);
    o->loop = 1;
}

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || !wpn4_can_pay(k, 1) || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, k_kind[4], x + (right ? 16 : -15), y - 1, right, 0xE2, wpn_hitbox(12, 12), 1, 3);
    if (s < 0) return 0;
    W(0x03E5 + s, right ? 4 : 12);                    /* Shot.aux: the heading */
    wpn_set_speed(s, right ? 0x400 : -0x400, 0);
    wpn_use(k, 1);
    return 1;
}

/* the target with the nearest x on screen, or -1 */
static int nearest(const Shot *o)
{
    int best = -1, bd = 1 << 30, x = wpx(o->x);
    if (wpn_foe()) return wpn_hittable(0) && wpn_on_screen_x(R(0x046F) << 8 | R(0x0486), 0) ? 0 : -1;   /* [B1b] Mega Man */
    for (int t = 8; t <= 0x15; ++t) {
        if (!wpn_hittable(t)) continue;
        int tx = R(0x046F + t) << 8 | R(0x0486 + t);
        if (!wpn_on_screen_x(tx, 0) || abs(tx - x) >= bd) continue;
        bd = abs(tx - x); best = t;
    }
    return best;
}

static void shot(Shot *o)
{
    int h = o->aux & 15, turn = o->aux >> 4 & 1, n = (o->aux >> 5 & 3) << 8 | o->timer;
    if (n < HOMING_FRAMES) ++n;
    if (n < HOMING_FRAMES && !(n & 1)) {
        int t = nearest(o);
        if (t >= 0) {
            double dx = (R(0x046F + t) << 8 | R(0x0486 + t)) - wpx(o->x), dy = R(0x04CB + t) - wpx(o->y);
            int tgt = (int)lround(atan2(dx, -dy) / (M_PI / 8)) & 15;
            int v = (h + 8 - tgt) & 15;
            if (v != 8) {
                if (!(h & 3)) turn = v < 8;
                h = (h + (turn ? 1 : 15)) & 15;
            }
        }
    }
    steer(o, h);
    o->x += o->vx; o->y += o->vy;
    o->timer = n & 0xFF; o->aux = h | turn << 4 | (n >> 8) << 5;
    if (wpx(o->y) < 0 || wpx(o->y) > 0xEF) { o->fate = 2; return; }
    int x = wpx(o->x), y = wpx(o->y);                 /* MM2 Crash Bomber walls: it blows up on one */
    if (mm6_crossover_crash_blast(x - 6, y - 6, x + 6, y + 6)) {
        wpn_explosion_at(o->k, x, y);
        SOUND(0x36);
        o->fate = 2;
    }
}

static const WpnDef k_def = {fire, shot, 0, 0, 0};
const WpnDef *mm6_wpn4_dive(void) { return &k_def; }
