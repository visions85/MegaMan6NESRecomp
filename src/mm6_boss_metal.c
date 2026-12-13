/* Mega Man 2's Metal Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/bosses/MM2_BOSSES.md). Body: kind $86; Metal Blade: $A8.
 *
 * MM2 (bank0B $8B2E-$8CBA): he stands on the conveyor floor facing the
 * player. A B press or 187 standing frames make him jump straight up (one of
 * three heights, rng mod 3); a player closer than 72 px makes him leap across
 * the room. Falling, he hovers for a moment and throws a Metal Blade aimed at
 * the player, again every 18 (64 on the long leap) falling frames until he
 * lands. Every 375 frames the belt reverses and the backdrop flashes white.
 *
 * MM6's converted room has no conveyor tiles, so a hidden controller (a $A8
 * object with phase CTRL) keeps MM2's 16-bit flip counter and pushes the
 * player 1 px/f while he stands on the belt row. */
#include "mm6_enemies_ai.h"
#include "mm6_wily2.h"
#include <stdlib.h>

enum { BODY = 0x86, BLADE = 0xA8 };
enum { INIT = 0, STAND = 2, JUMP = 3, LEAP = 4 };         /* body phases = MM2's boss_phase */
enum { CTRL_LEFT = 1, CTRL_RIGHT = 2 };                   /* blade phase: belt controller */
#define CONTACT 6
#define BELT_Y 192                                        /* top of the belt row */

/* MM2 bank0F divide_16bit $C874, bug included: the low remainder byte is
 * stored to $09 instead of temp_0B, so it never shrinks. (b:a) / d -> 8.8 */
static unsigned mm2_div16(unsigned b, unsigned a, unsigned d)
{
    unsigned t10 = 0, t11 = 0;
    if (!(a | b | d)) return 0;
    for (int i = 0; i < 16; ++i) {
        unsigned c = t10 >> 7; t10 = (t10 << 1) & 0xFF;
        unsigned c2 = a >> 7; a = ((a << 1) | c) & 0xFF;
        unsigned c3 = b >> 7; b = ((b << 1) | c2) & 0xFF;
        t11 = ((t11 << 1) | c3) & 0xFF;
        int lo = (int)b - (int)(d & 0xFF), borrow = lo < 0;
        int hi = (int)t11 - (int)(d >> 8) - borrow;
        if (hi >= 0) { t11 = (unsigned)hi; t10 |= 1; }
    }
    return a << 8 | t10;
}

/* bank0B calc_velocity_toward_player $A38C with speed 4.00 */
static void aim_blade(int s, int bx, int by)
{
    int x, y; en_player_pos(&x, &y);
    int dx = abs((x & 0xFF) - (bx & 0xFF)) & 0xFF, dy = abs(y - by) & 0xFF;
    int right = (x & 0xFF) >= (bx & 0xFF), below = y >= by;
    int vx, vy;
    if (dy >= dx) { vy = 0x400; vx = (int)mm2_div16((unsigned)dx, 0, mm2_div16((unsigned)dy, 0, 0x400)); }
    else { vx = 0x400; vy = (int)mm2_div16((unsigned)dy, 0, mm2_div16((unsigned)dx, 0, 0x400)); }
    en_set_speed(s, right ? vx : -vx, below ? vy : -vy);
}

/* metalman_fire_blade $8B74: starts jump n (tables at $8BA1) */
static void start_jump(Obj *o, int n, int right)
{
    static const int vy[4] = {0x6ED, 0x5A8, 0x400, 0x800}, vx[4] = {0, 0, 0, 0x220};
    o->vy = -vy[n];
    o->vx = right ? vx[n] : -vx[n];
    o->phase = n == 3 ? LEAP : JUMP;
    o->timer = 1; o->aux = 0;
}

static void ai_metal(Obj *o)
{
    int hit = en_boss_hits(o);
    if (hit == 2) return;
    int x, y; en_player_pos(&x, &y);
    if (o->phase == INIT) {                                   /* first frame after the HP fill */
        int s = en_spawn(o->stage, BLADE, (px(o->x) & ~0xFF) + 128, 120, 0);
        if (s >= 0) { W(O_PHASE + s, CTRL_LEFT); W(O_TIMER + s, R(O_TYPE + o->slot)); }
        o->phase = STAND; o->timer = 0; o->aux = 0;
        o->cls = 0x10 | CONTACT;
    }
    switch (o->phase) {
    case STAND: {                                             /* $8B2E, sprite $64 anims 0-3, 7 f each */
        en_face_player(o);
        int dx = abs(x - px(o->x));
        if ((R(0x42) & 0x40) || o->timer == 0xBB) start_jump(o, R(0xDF) % 3, o->right);
        else if (dx < 0x48) start_jump(o, 3, (px(o->x) & 0xFF) < 0x80);
        o->timer = (o->timer + 1) & 0xFF;
        en_move_terrain(o, 7, 12);                            /* palette_flash: physics, gravity */
        o->vy += 0x41;
        if (o->phase == STAND) {
            en_hold(o, BOSS_METAL_64 + o->aux / 7);
            o->aux = (o->aux + 1) % 28;
        } else {
            en_hold(o, BOSS_METAL_65);
        }
        break;
    }
    case JUMP: case LEAP: {                                   /* $8BB5, sprite $65 */
        int32_t x0 = o->x;
        int landed = en_move_terrain(o, 7, 12);
        int sx = px(o->x) & 0xFF;                             /* MM2 clamps on-screen x to 8..248 */
        if (sx < 8 || sx > 248) o->x = x0;
        o->vy += 0x41;
        int falling = o->vy > 0;
        en_face_player(o);
        if (falling || landed) {
            if (--o->timer == 0) {                            /* hover and wind up */
                o->timer = o->phase == LEAP ? 64 : 18;
                o->vy = 0;
                o->aux = 9;
            }
            if (landed) {
                o->timer = 0; o->phase--; o->vx = 0; o->vy = 0x40; o->aux = 0;   /* MM2: y_vel $FF.C0 */
                en_hold(o, BOSS_METAL_64);
                break;
            }
        }
        if (o->aux == 18) {                                   /* first frame of anim 2: throw */
            int s = en_spawn(o->stage, BLADE, px(o->x), px(o->y), o->right);
            if (s >= 0) aim_blade(s, px(o->x), px(o->y));
        }
        en_hold(o, BOSS_METAL_65 + o->aux / 9);
        if (o->aux) o->aux = o->aux + 1 >= 27 ? 0 : o->aux + 1;
        break;
    }
    }
    o->timer &= 0xFF;
}

/* The belt: MM2's metalman_palette_flash counter ($05A7/$05A9) and the
 * player's conveyor push (bank0E player_handle_conveyor: +-1.00 px/f while
 * he stands or walks on it; the boss belt starts moving left). */
static void ai_belt(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (R(O_TYPE + 8) != o->timer) { o->fate = 2; return; }  /* the fight is over */
    if (o->hp == 0x30) { W(0x0360, 0x0F); W(0x46, 1); }       /* end of the one-frame flash */
    o->hp = 0;
    if (++o->vx >= 375) {                                     /* $0177: reverse, flash */
        o->vx = 0;
        o->phase = o->phase == CTRL_LEFT ? CTRL_RIGHT : CTRL_LEFT;
        W(0x0360, 0x30); W(0x46, 1); o->hp = 0x30;
    }
    int x, y; en_player_pos(&x, &y);
    int room = px(o->x) & ~0xFF;
    if (x < room || x > room + 255 || R(O_HP + 0) & 0x80) return;
    if (mm6_wily2_guest() >= 0) return;                     /* MM2's Wily 5 refight: the arena has no belt */
    if (y + PLAYER_FEET != BELT_Y || !en_solid(en_tile(o->stage, x, BELT_Y + 1))) return;
    if ((int8_t)R(O_VY + 0) < 0) return;                     /* leaving the floor */
    int dir = o->phase == CTRL_RIGHT ? 1 : -1;
    if (en_solid(en_tile(o->stage, x + dir * 8, y))) return;
    int32_t nx = en_get_x(0) + dir * 0x100;
    W(O_XPAGE, (uint8_t)(nx >> 16)); W(O_X, (uint8_t)(nx >> 8));
}

/* $5C Metal Blade: straight line at the aimed speed, through walls; gone
 * when y >= 240 or its screen x leaves 8..247. Shots pass through it. */
static void ai_blade(Obj *o)
{
    if (o->phase == CTRL_LEFT || o->phase == CTRL_RIGHT) { ai_belt(o); return; }
    o->cls = 0xD0 | 3;
    en_loop_all(o);
    en_move_free(o);
    int sx = px(o->x) - CAM_X, y = px(o->y);
    if (y >= 240 || y < 0 || sx < 8 || sx > 247) o->fate = 2;
}

AiFn mm6_boss_metal(uint8_t kind)
{
    switch (kind) {
    case BODY: return ai_metal;
    case BLADE: return ai_blade;
    default: return NULL;
    }
}
