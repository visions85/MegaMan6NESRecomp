/* MM4's Dust Crusher (weapon 28; mm4_weapons.json "Dust Crusher", special AI
 * 3A:8E6F). A B press with none out throws one block (sub $4A, cost 1) at
 * x +16 / -15, y -1, at 04.00 px per frame, through terrain:
 * - On touching a target it hits it (shot byte $E1: MM4 enemies take MM4's
 *   Dust table, others 1), stops there and plays its burst (anim 1-4, 3
 *   frames each),
 * - then bursts into 4 shards (subs $4B up-left, $4C up-right, $4D
 *   down-left, $4E down-right, never mirrored) moving 04.3E px per frame on
 *   both axes; each is an ordinary shot (shot byte $E1) that MM6 deletes on a
 *   hit or off screen.
 * State: Shot.phase (FLY, BURST, SHARD), Shot.timer. */
#include "mm6_weapons_ai.h"

enum { FLY = 0, BURST = 1, SHARD = 2 };
enum { K_BLOCK = 0 };
#define SHARD_V 0x43E

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || !wpn4_can_pay(k, 1) || !wpn_can_shoot() || wpn_count(k, K_BLOCK)) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, K_BLOCK, x + (right ? 16 : -15), y - 1, right, 0, wpn_hitbox(16, 16), 1, 3);
    if (s < 0) return 0;
    wpn_set_speed(s, right ? 0x400 : -0x400, 0);
    wpn_use(k, 1);
    return 1;
}

static void shards(const Shot *o)
{
    static const int k_dx[4] = {-1, 1, -1, 1}, k_dy[4] = {-1, -1, 1, 1};
    for (int i = 0; i < 4; ++i) {
        int s = wpn_spawn(o->k, 1 + i, wpx(o->x), wpx(o->y), 0, 0xE1, wpn_hitbox(8, 8), 1, 7);
        if (s < 0) return;
        W(0x060D + s, SHARD);
        wpn_set_speed(s, k_dx[i] * SHARD_V, k_dy[i] * SHARD_V);
    }
}

static void shot(Shot *o)
{
    switch (o->phase) {
    case FLY: {
        o->anim = 0; o->shot = 0;                 /* MM6 deletes it off screen; hits are ours */
        o->x += o->vx;
        int t = wpn_target(o, 0x15);
        if (t >= 0) { wpn_hit(t, 0xE1); o->phase = BURST; o->timer = 0; o->vx = 0; o->nohit = 1; }
        break;
    }
    case BURST:
        o->shot = 0; o->nohit = 1;
        o->anim = 1 + o->timer / 3;
        if (++o->timer >= 12) { o->fate = 2; shards(o); }
        break;
    default:
        o->x += o->vx; o->y += o->vy;
        o->anim = 0; o->right = 0;
        if (wpx(o->y) < 0 || wpx(o->y) > 0xEF) o->fate = 2;
        break;
    }
}

static const WpnDef k_def = {fire, shot, 0, 0, 0};
const WpnDef *mm6_wpn4_dust(void) { return &k_def; }
