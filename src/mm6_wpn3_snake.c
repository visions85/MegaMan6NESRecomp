/* MM3's Search Snake (init_search_snake $D2B4, main_search_snake $89C2 bank
 * $1C; MM3_WEAPONS.md). A new B press fires; at most 3 out, 1 unit per 2
 * shots; spawned at x +$0F / -$10, Mega Man's y.
 * - Hop (state 0): y speed 03.44 up with gravity 00.55 (MM3's entity
 *   gravity, cap 7.00 down), ceiling probe (y-4, x-3/+3) while rising, floor
 *   probe (y+4, x-3/+3) while falling; for 19 frames it also moves 1.00
 *   forward (no wall check), then falls straight.
 * - Landing: crawl (state 1) at 3.00 with MM3's direction bits (Shot.aux:
 *   bit0 right, bit2 down, bit3 up). Each frame it moves 3 px down (floor
 *   probe) or up (ceiling probe), snapping like MM3:
 *   - down onto a floor: 3 px along it with a wall probe (x+-4, y-3/+3); a
 *     wall flips it to up (climb);
 *   - up into a ceiling: deleted;
 *   - no contact: it tries the horizontal move (reversed when going down)
 *     and if that finds no wall it turns vertically: over the top of a wall
 *     onto the floor, or down the face of a ledge it walked off;
 *     everything else is restored as MM3 does (only the sprite's facing
 *     keeps the probe's direction).
 * - Anims: $A5 along a floor and in the hop, $A6 going down, $A7 going up
 *   (2 frames of 9). Off screen in y: deleted.
 * - Shot byte $E1 (MM3 enemies take MM3's Snake table; MM6/MM2 enemies 1). */
#include "mm6_weapons_ai.h"

enum { HOP = 0, CRAWL = 1 };
enum { K_FLAT = 0, K_DOWN = 1, K_UP = 2 };
enum { D_RIGHT = 1, D_LEFT = 2, D_DOWN = 4, D_UP = 8 };
#define S_KIND 0x05B2                 /* framework: per-slot sprite kind + 1 at $05B1 + slot (mm6_weapons.c) */

static void set_kind(Shot *o, int kind)
{
    if (kind == o->kind) return;
    W(S_KIND + o->slot - 1, k_wpn[o->k - 1].kind + kind + 1);
    o->kind = kind;
    o->hitbox = kind == K_FLAT ? wpn_hitbox(16, 8) : wpn_hitbox(8, 16);
}

/* MM3's tile probes: 16 px tiles, solid only on screen rows 0..$EF */
static int solid(int x, int y) { return y >= 0 && y < 0xF0 && wpn_solid(x, y); }
static int floor_at(const Shot *o, int dy) { int x = wpx(o->x), y = wpx(o->y) + dy; return solid(x - 3, y) || solid(x + 3, y); }
static int wall_at(const Shot *o, int dx) { int x = wpx(o->x) + dx, y = wpx(o->y); return solid(x, y - 3) || solid(x, y + 3); }
static void add_px(int32_t *v, int d) { *v += (int32_t)d << 8; }

/* move_down_collide / move_up_collide (3.00), with MM3's snaps */
static int move_down(Shot *o)
{
    add_px(&o->y, 3);
    if (!floor_at(o, 4)) return 0;
    add_px(&o->y, -((wpx(o->y) + 4) & 15));
    return 1;
}
static int move_up(Shot *o)
{
    add_px(&o->y, -3);
    if (!floor_at(o, -4)) return 0;
    add_px(&o->y, 16 - ((wpx(o->y) - 4) & 15));
    return 1;
}
/* search_snake_move_horizontal: 3 px along aux's direction with a wall
 * probe; a wall flips the vertical direction. The sprite faces the move. */
static int move_flat(Shot *o)
{
    set_kind(o, K_FLAT);
    int r = (o->aux & D_RIGHT) != 0, hit;
    o->right = r;
    if (r) {
        add_px(&o->x, 3);
        if ((hit = wall_at(o, 4))) add_px(&o->x, -((wpx(o->x) + 4) & 15));
    } else {
        add_px(&o->x, -3);
        if ((hit = wall_at(o, -4))) add_px(&o->x, 16 - ((wpx(o->x) - 4) & 15));
    }
    if (hit) o->aux ^= D_DOWN | D_UP;
    return hit;
}

/* move_vertical_gravity for a weapon slot: 1 = landed */
static int gravity(Shot *o)
{
    int v = -o->vy;                               /* MM3 convention, + = up */
    if (v >= 0) {
        o->y -= v;
        v -= 0x55;
        if (floor_at(o, -4)) { add_px(&o->y, 16 - ((wpx(o->y) - 4) & 15)); v = -0x55; }
        o->vy = -v;
        return 0;
    }
    o->y -= v;
    v -= 0x55;
    if (v < -0x700) v = -0x700;
    o->vy = -v;
    if (!floor_at(o, 4)) return 0;
    add_px(&o->y, -((wpx(o->y) + 4) & 15));
    o->vy = 0x55;
    return 1;
}

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40)) return 0;
    if (wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1) >= 3) return 0;
    int x, y, face = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, K_FLAT, x + (face ? 15 : -16), y, face, 0xE1, wpn_hitbox(16, 8), 1, 3);
    if (s < 0) return 0;
    wpn_set_speed(s, face ? 0x100 : -0x100, -0x344);
    wpn_use_every(k, 2);
    return 1;
}

static void shot(Shot *o)
{
    o->loop = 1;
    if (o->phase == HOP) {
        if (!o->aux) { o->aux = o->right ? D_RIGHT : D_LEFT; o->timer = 0x13; }
        if (!gravity(o)) {
            if (o->timer) { o->timer--; o->x += o->vx; }
        } else {
            o->vx = o->vy = 0x300;
            o->aux |= D_DOWN;
            o->phase = CRAWL;
        }
        if (o->phase == HOP) {
            if (o->y < 0 || o->y >= (240 << 8)) o->fate = 2;
            return;
        }
    }
    int hit;
    if (o->aux & D_UP) { hit = move_up(o); set_kind(o, K_UP); }
    else { hit = move_down(o); set_kind(o, K_DOWN); }
    if (o->y < 0 || o->y >= (240 << 8)) { o->fate = 2; return; }
    if (hit) {
        if (o->aux & D_UP) { o->fate = 2; return; }   /* up into a ceiling: dead end */
        move_flat(o);
        return;
    }
    /* at an edge: probe the horizontal move (reversed when going down) */
    int dir = o->aux, kind = o->kind;
    if (!(dir & D_UP)) o->aux ^= D_RIGHT | D_LEFT;
    hit = move_flat(o);
    o->aux = dir;
    set_kind(o, kind);
    if (!hit) o->aux ^= D_DOWN | D_UP;
}

static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn3_snake(void) { return &k_def; }
