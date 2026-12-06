/* MM5's Crystal Eye (weapon 40; mm5_weapons.json id 3, fire 1B:$923B, AI
 * 1D:$B3B4). A B press with no shot out (cost 1) fires one crystal (sub
 * $AC) from x +20 / -20, y -1 (at Mega Man's x if that is inside a wall),
 * at 04.00 px per frame.
 * - At a wall it splits into 3 shards (sub $AD): straight back at 04.00,
 *   back-up and back-down at 02.D4 / 02.D4. Shards bounce off walls, floors
 *   and ceilings and live 120 frames (MM5 then shows a harmless puff).
 * - Crystal and shards hit through MM6's shot test (shot byte $E2 / $E1:
 *   MM5 objects take MM5's Crystal table, others 2 / 1), consumed by what
 *   they hit.
 * - Tiles: the crystal (set 0, 12 tiles) and the shards (set 1) never live
 *   together, so they share $71-$7F (tileset()).
 * State: Shot.timer = shard life. */
#include "mm6_weapons_ai.h"

#define K 40
enum { K_EYE = 0, K_SHARD = 1 };
#define LIFE 120

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int ex = x + (right ? 20 : -20);
    if (wpn_solid(ex, y - 1)) ex = x;
    int s = wpn_spawn(k, K_EYE, ex, y - 1, right, 0xE2, wpn_hitbox(16, 16), 1, 1);
    if (s < 0) return 0;
    wpn_set_speed(s, right ? 0x400 : -0x400, 0);
    wpn_use(k, 1);
    return 1;
}

static void shot(Shot *o)
{
    int x = wpx(o->x), y = wpx(o->y);
    if (o->kind == K_EYE) {
        o->loop = 1;
        if (!wpn_solid(x + (o->vx > 0 ? 8 : -8), y)) { o->x += o->vx; return; }
        /* split: this object becomes the straight shard, two more go up and down */
        int back = o->vx > 0 ? -1 : 1;
        for (int i = 0; i < 2; ++i) {
            int s = wpn_spawn(K, K_SHARD, x, y, back > 0, 0xE1, wpn_hitbox(8, 8), 1, 3);
            if (s < 0) break;
            wpn_set_speed(s, back * 0x2D4, i ? 0x2D4 : -0x2D4);
            W(0x0624 + s, LIFE);
        }
        wpn_set_kind(o, K_SHARD);
        o->loop = 1; o->shot = 0xE1; o->hitbox = wpn_hitbox(8, 8);
        o->vx = back * 0x400; o->vy = 0; o->right = back > 0; o->timer = LIFE;
        return;
    }
    o->loop = 1;
    if (o->vx && wpn_solid(x + (o->vx > 0 ? 4 : -4), y)) o->vx = -o->vx;
    if (o->vy && wpn_solid(x, y + (o->vy > 0 ? 4 : -4))) o->vy = -o->vy;
    o->x += o->vx; o->y += o->vy;
    if (--o->timer <= 0) o->fate = 2;
}

static int tileset(void) { return wpn_find(K, K_SHARD, -1) >= 0; }

static const WpnDef k_def = {fire, shot, 0, 0, 0, tileset};
const WpnDef *mm6_wpn5_crystal(void) { return &k_def; }
