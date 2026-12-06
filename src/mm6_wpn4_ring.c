/* MM4's Ring Boomerang (weapon 27; mm4_weapons.json "Ring Boomerang", special
 * AI 3A:8D9E). A B press with none out throws one ring (cost 1) at x +16 /
 * -15, y -1:
 * - OUT: 06.00 px per frame forward for 11 frames,
 * - HOVER: 8 frames in place,
 * - STEER: 22 frames at 6 px per frame toward where Mega Man was when it
 *   started (aimed once: it does not turn round when it passes him), then
 *   HOVER and STEER again.
 * It goes when it touches Mega Man while steering, or 48 px outside the
 * screen. It pierces: each target in its way takes one hit per OUT / STEER
 * leg (shot byte $E1: MM4 enemies take MM4's Ring table, others 1; shields
 * tink). State: Shot.phase, Shot.timer, Shot.vx/vy; W_MISC/+1 = targets hit
 * this leg. */
#include "mm6_weapons_ai.h"
#include <math.h>
#include <stdlib.h>

enum { OUT = 0, HOVER = 1, STEER = 2 };
#define SPEED 0x600

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || !wpn4_can_pay(k, 1) || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x + (right ? 16 : -15), y - 1, right, 0xE1, wpn_hitbox(16, 16), 1, 3);
    if (s < 0) return 0;
    wpn_set_speed(s, right ? SPEED : -SPEED, 0);
    wpn_mask_clear(W_MISC);
    wpn_use(k, 1);
    return 1;
}

static void shot(Shot *o)
{
    int px, py;
    wpn_player_pos(&px, &py);
    o->loop = 1; o->nohit = 1; o->shot = 0xE1;
    switch (o->phase) {
    case OUT:
        o->x += o->vx;
        if (++o->timer >= 11) { o->phase = HOVER; o->timer = 0; }
        break;
    case HOVER:
        if (++o->timer >= 8) {
            double dx = px - wpx(o->x), dy = py - wpx(o->y), d = sqrt(dx * dx + dy * dy);
            if (d < 1) d = 1;
            o->vx = (int)lround(SPEED * dx / d); o->vy = (int)lround(SPEED * dy / d);
            o->phase = STEER; o->timer = 0;
            wpn_mask_clear(W_MISC);
        }
        break;
    default:
        o->x += o->vx; o->y += o->vy;
        if (abs(px - wpx(o->x)) < 12 && abs(py - wpx(o->y)) < 16) { o->fate = 2; return; }
        if (++o->timer >= 22) { o->phase = HOVER; o->timer = 0; }
        break;
    }
    int y = wpx(o->y);
    if (!wpn_on_screen_x(wpx(o->x), 48) || y < -48 || y > 240 + 48) { o->fate = 2; return; }
    o->hidden = y < 0 || y > 0xEF;
    if (!o->hidden) wpn_hit_once(o, 0xE1, W_MISC);
}

static const WpnDef k_def = {fire, shot, 0, 0, 0};
const WpnDef *mm6_wpn4_ring(void) { return &k_def; }
