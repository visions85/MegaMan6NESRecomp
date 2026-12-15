/* MM5's Napalm Bomb (weapon 39; mm5_weapons.json id 4, fire 1B:$9394, AI
 * 1D:$B35F). A B press with a free shot slot (at most 3; cost 1) drops a
 * bomb (sub $B1) from x +20 / -20, y -1 (at Mega Man's x if that is inside a
 * wall, 1B:$951C): x speed 01.00, y speed 00.40 down, then gravity.
 * - On the floor it bounces at 01.80 up, or 02.80 if it fell faster than
 *   03.00; at a wall it turns round.
 * - It explodes after 120 frames or on touching a target: MM5's explosion
 *   (sub $42, 5 frames of 3), a 24 x 24 box that hits each target in it
 *   once (shot byte $E3: MM5 objects take MM5's Napalm table, others 3).
 *   MM6 sound $36.
 * State: Shot.phase (BOMB, BOOM), Shot.timer = fuse / explosion frames;
 * W_MISC/+1 = targets hit by the latest explosion. */
#include "mm6_weapons_ai.h"
#include "mm6_crossover.h"                                     /* MM2 Crash Bomber walls */

enum { BOMB = 0, BOOM = 1 };
enum { K_BOMB = 0, K_BOOM = 1 };
#define FUSE 120

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, K_BOMB) >= 3) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int bx = x + (right ? 20 : -20);
    if (wpn_solid(bx, y - 1)) bx = x;
    int s = wpn_spawn(k, K_BOMB, bx, y - 1, right, 0, wpn_hitbox(16, 16), 1, 3);
    if (s < 0) return 0;
    wpn_set_speed(s, right ? 0x100 : -0x100, 0x40);
    W(0x0624 + s, FUSE);
    wpn_use(k, 1);
    return 1;
}

static void boom(Shot *o)
{
    o->phase = BOOM; o->timer = 0; o->vx = o->vy = 0;
    wpn_set_kind(o, K_BOOM);
    o->anim = 0;
    o->hitbox = wpn_hitbox(24, 24);
    wpn_mask_clear(W_MISC);
    SOUND(0x36);
    int x = wpx(o->x), y = wpx(o->y);                 /* MM2 Crash Bomber walls: any explosion breaks them */
    mm6_crossover_crash_blast(x - 12, y - 12, x + 12, y + 12);
}

static void shot(Shot *o)
{
    o->nohit = 1;
    if (o->phase == BOMB) {
        o->loop = 1; o->shot = 0;
        int fell = o->vy;
        o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        int x = wpx(o->x), y = wpx(o->y);
        if (o->vy > 0 && wpn_solid(x, y + 8 + (o->vy >> 8))) {
            int g = y + 8 + (o->vy >> 8);
            while (g > y + 8 && wpn_solid(x, g - 1)) --g;
            o->y = (int32_t)(g - 8) << 8;
            o->vy = fell > 0x300 ? -0x280 : -0x180;
        } else o->y += o->vy;
        if (wpn_solid(x + (o->vx > 0 ? 8 : -8), wpx(o->y))) {
            int wx = x + (o->vx > 0 ? 8 : -8), wy = wpx(o->y);   /* a Crash Bomber wall: blow up on it */
            if (mm6_crossover_crash_wall_closed(mm6_crossover_current(), wx, wy & ~15, (wy & ~15) + 1)) { o->x += o->vx; boom(o); goto exploding; }
            o->vx = -o->vx; o->right = !o->right;
        }
        o->x += o->vx;
        if (--o->timer <= 0 || wpn_target(o, 0x15) >= 0) { boom(o); }
        else if (!wpn_on_screen_x(wpx(o->x), 0) || wpx(o->y) > 0xF0) o->fate = 2;
        if (o->phase == BOMB) return;
    }
exploding:
    o->shot = 0xE3;
    wpn_hit_once(o, 0xE3, W_MISC);
    o->anim = o->timer / 3;
    if (++o->timer >= 15) o->fate = 2;
}

static const WpnDef k_def = {fire, shot, 0, 0, 0, 0};
const WpnDef *mm6_wpn5_napalm(void) { return &k_def; }
