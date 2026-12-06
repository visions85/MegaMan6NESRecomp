/* MM4's Pharaoh Shot (weapon 26; mm4_weapons.json "Pharaoh Shot", special AI
 * 3A:8F25). In slots 1-3:
 * - A B press throws the small shot (sub $47, cost 1) and starts the ball
 *   over Mega Man's head (sub $4F, 28 px up, following him): its 15 growth
 *   frames take 6 frames each; at frame 14 it is full (sub $49's loop).
 * - Releasing B throws the ball: full = sub $49 (cost 2, MM4's "double"),
 *   frame 11 or more = sub $48 (cost 1), else it fizzles.
 * - Thrown shots fly at 05.00 px per frame, or 03.89 x and 03.89 y with Up /
 *   Down held at the throw. Shot bytes $E1 / $E2 / $E3 (MM4 enemies: MM4's
 *   Pharaoh table, the full one 3 times it; others the nibble). MM6 deletes
 *   them off screen; above / below the screen they go too.
 * The ball is harmless (shot byte 0). State: the ball's Shot.phase = HELD,
 * Shot.timer = frames held (to 90). */
#include "mm6_weapons_ai.h"

enum { THROWN = 0, HELD = 1 };
enum { K_BALL = 0, K_SMALL = 1, K_MID = 2, K_FULL = 3 };
#define TICKS 6
#define FULL_AT 14

static int throw_shot(int k, int kind, int cost)
{
    if (!wpn4_can_pay(k, cost) || !wpn_can_shoot()) return 0;
    int x, y, right = wpn_player_right(), ud = wpn_buttons_held() & 0x0C;
    wpn_player_pos(&x, &y);
    static const int k_w[4] = {0, 8, 12, 16};
    int s = wpn_spawn(k, kind, x + (right ? 16 : -15), y - 1, right, (uint8_t)(0xE0 | kind), wpn_hitbox(k_w[kind], k_w[kind]), 1, 3);
    if (s < 0) return 0;
    if (ud) wpn_set_speed(s, right ? 0x389 : -0x389, ud & 0x08 ? -0x389 : 0x389);
    else wpn_set_speed(s, right ? 0x500 : -0x500, 0);
    wpn_use(k, cost);
    return 1;
}

static int fire(int k)
{
    int ball = wpn_find(k, -1, HELD);
    if (ball >= 0) {
        if (wpn_buttons_held() & 0x40) return 0;
        int f = R(0x0624 + ball) / TICKS;
        wpn_kill(ball);
        if (f >= FULL_AT) return throw_shot(k, K_FULL, 2);
        if (f >= 11) return throw_shot(k, K_MID, 1);
        return 0;
    }
    if (!(wpn_buttons_new() & 0x40) || wpn_count(k, -1) >= 3) return 0;
    if (!throw_shot(k, K_SMALL, 1)) return 0;
    int x, y;
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, K_BALL, x, y - 28, wpn_player_right(), 0, wpn_hitbox(16, 16), 1, 3);
    if (s >= 0) W(0x060D + s, HELD);
    return 1;
}

static void shot(Shot *o)
{
    if (o->phase == HELD) {
        if (wpn_sel_k() != 26) { o->fate = 2; return; }
        int x, y;
        wpn_player_pos(&x, &y);
        o->x = (int32_t)x << 8; o->y = (int32_t)(y - 28) << 8; o->right = wpn_player_right();
        o->shot = 0; o->nohit = 1;
        if (o->timer < FULL_AT * TICKS) ++o->timer;
        int f = o->timer / TICKS;
        if (f >= FULL_AT) {
            if (o->kind != K_FULL) wpn_set_kind(o, K_FULL);
            o->loop = 1;
        } else o->anim = f;
        return;
    }
    o->x += o->vx; o->y += o->vy;
    o->loop = 1;
    if (wpx(o->y) < 4 || wpx(o->y) > 0xEC) o->fate = 2;
}

static const WpnDef k_def = {fire, shot, 0, 0, 0};
const WpnDef *mm6_wpn4_pharaoh(void) { return &k_def; }
