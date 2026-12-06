/* Mega Man 2's Crash Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/bosses/MM2_BOSSES.md). Body: kind $87; Crash Bomb: $AC;
 * its explosion: $AD.
 *
 * MM2 (bank0B $8CD1-$8DA6): he paces left and right between x 56 and 200 at
 * 1.277 px/f without looking at the player. A new B press (or, once he has
 * jumped, a 156-frame countdown) makes him jump at the player (6.926 px/f up,
 * x speed (|dx| +- 32) / 55 so he lands 32 px past or short of him); 7 frames
 * after the apex he throws one Crash Bomb at the player, which sticks where it
 * hits, blinks for 31 frames and then sends out 8 waves of blasts. */
#include "mm6_enemies_ai.h"

enum { BODY = 0x87, BOMB = 0xAC, BLAST = 0xAD };
/* body phase: low bits = state, bit 7 = walking direction (MM2's ai_state bit 6) */
enum { START = 0, WALK = 1, JUMP = 2, DIR_RIGHT = 0x80 };
#define CONTACT 4
#define WALK_SPEED 0x147
#define COUNTDOWN 0x9C
#define BOMB_SPEED 0x624
#define NES_B 0x40                    /* MM6 joypad bits: A $80, B $40, Select $20, Start $10 */

/* bank0F divide_16bit, bug included: [n:0] / d -> 8.8; the low byte of the
 * remainder is never written back (stx $09 instead of $0B). */
static int div16(int n, int d)
{
    uint8_t a = 0, b = (uint8_t)n, t10 = 0, t11 = 0;
    if (!n && !d) return 0;
    for (int i = 0; i < 16; ++i) {
        int c = t10 >> 7; t10 <<= 1;
        int c2 = a >> 7; a = (uint8_t)(a << 1 | c);
        c = b >> 7; b = (uint8_t)(b << 1 | c2);
        t11 = (uint8_t)(t11 << 1 | c);
        int lo = b - (d & 0xFF), borrow = lo < 0;
        int hi = t11 - (d >> 8) - borrow;
        if (hi >= 0) { t11 = (uint8_t)hi; t10 |= 1; }
    }
    return a << 8 | t10;
}

static int room_x(const Obj *o) { return px(o->x) & 0xFF; }

/* boss_wall_collision_check (half sizes 11, 12) + boss_floor_collision_check:
 * returns 1 when the floor/ceiling probe found a tile */
static int boss_collide(Obj *o)
{
    int x = px(o->x), y = px(o->y);
    if (o->vx) {
        int p = o->vx > 0 ? x + 12 : x - 12;
        if (en_solid(en_tile(o->stage, p, y)))
            x = o->vx > 0 ? x - (p & 15) : x + 16 - (p & 15);
        o->x = (int32_t)x << 8 | (o->x & 0xFF);
    }
    int p = o->vy > 0 ? y + 12 : y - 12;
    if (!en_solid(en_tile(o->stage, x + 11, p)) && !en_solid(en_tile(o->stage, x - 11, p))) return 0;
    y = o->vy > 0 ? y - (p & 15) : y + 16 - (p & 15);
    o->y = (int32_t)y << 8;
    o->vy = 0x40;                                             /* MM2: y_vel $FF.C0 */
    return 1;
}

/* boss_apply_movement_physics: move, gravity, x clamped to 8..248 of the room */
static void boss_physics(Obj *o, int gravity)
{
    o->x += o->vx; o->y += o->vy;
    if (gravity) o->vy += 0x41;
    int room = px(o->x) & ~0xFF, x = px(o->x) - room;
    if (x < 8) o->x = (int32_t)(room + 8) << 8;
    if (x > 248) o->x = (int32_t)(room + 248) << 8;
}

/* crashman_check_anim_fire: one bomb at the player, 06.24 on the major axis
 * (calc_velocity_toward_player $A38C) */
static void throw_bomb(Obj *o)
{
    if (en_count(o->stage, BOMB)) return;
    int s = en_spawn(o->stage, BOMB, px(o->x), px(o->y), o->right);
    if (s < 0) return;
    int x, y; en_player_pos(&x, &y);
    int dx = (x & 0xFF) - room_x(o), dy = y - px(o->y);
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, vx, vy;
    ax &= 0xFF; ay &= 0xFF;
    if (ay < ax) { vx = BOMB_SPEED; vy = div16(ay, div16(ax, BOMB_SPEED)); }
    else { vy = BOMB_SPEED; vx = div16(ax, div16(ay, BOMB_SPEED)); }
    en_set_speed(s, dx >= 0 ? vx : -vx, dy >= 0 ? vy : -vy);
}

static void ai_crash(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    int dir = o->phase & DIR_RIGHT;
    switch (o->phase & 0x7F) {
    case START: {                                             /* MM2 phase 2: start walking */
        /* MM6's intro leaves him 9 px above the floor (y 171); MM2's entrance
         * probe (half height 12) stands him at y 180. He walks without
         * gravity, so put his feet on the floor at the fight start (the only
         * START with the countdown at 0; landings set it to 156). */
        int x = px(o->x), y = px(o->y);
        for (int k = 0; k < 32 && !o->timer; ++k)
            if (en_solid(en_tile(o->stage, x, y + 12 + k))) { o->y = (int32_t)(((y + 12 + k) & ~15) - 12) << 8; break; }
        o->right = dir != 0;
        o->vx = o->right ? WALK_SPEED : -WALK_SPEED; o->vy = 0;
        o->aux = 0;
        en_hold(o, BOSS_CRASH_6A);
        boss_physics(o, 0);
        o->phase = WALK | dir;
        break;
    }
    case WALK: {                                              /* MM2 phase 3: $6A anims 0-3, 7 f each */
        int jump = (R(0x42) & NES_B) != 0;
        if (!jump && o->timer) jump = --o->timer == 0;
        if (jump) {
            en_face_player(o);                                /* calc_player_boss_distance */
            int x, y; en_player_pos(&x, &y);
            int d = (x & 0xFF) - room_x(o); if (d < 0) d = -d;
            int t = (d + 0x20) & 0xFF;
            if (R(0xDF) & 1) t = t >= 0x40 ? t - 0x40 : 0;
            int v = div16(t, 0x3700);
            o->vx = o->right ? v : -v; o->vy = -0x6ED;
            o->aux = 0;
            o->phase = JUMP | dir;
            en_hold(o, BOSS_CRASH_6B);
            boss_physics(o, 1);
            break;
        }
        int x = room_x(o);
        if (dir ? x >= 200 : x < 56) {                        /* turn */
            dir ^= DIR_RIGHT; o->right = !o->right; o->vx = -o->vx;
            o->phase = WALK | dir;
        }
        en_hold(o, BOSS_CRASH_6A + (o->aux / 7) % 4);
        o->aux = (o->aux + 1) % 28;
        boss_physics(o, 0);
        break;
    }
    case JUMP: {                                              /* MM2 phase 4: $6B */
        int pre = o->vy;
        if (o->aux) o->aux = o->aux < 255 ? o->aux + 1 : 255;
        boss_physics(o, 1);
        int floor = boss_collide(o);
        if (pre > 0) {                                        /* falling */
            if (floor) { o->phase = START | dir; o->timer = COUNTDOWN; }
            else if (o->aux == 8) throw_bomb(o);              /* first frame of anim 2 */
        } else if (o->vy > 0 && !o->aux) o->aux = 1;          /* apex: anim 1 */
        int a = o->aux == 0 || o->aux > 14 ? 0 : o->aux <= 7 ? 1 : 2;
        en_hold(o, BOSS_CRASH_6B + a);
        en_face_player(o);
        break;
    }
    }
}

/* $5E (crash_bomb_ai bank0E $B767): flies, sticks to the first solid tile
 * its corners touch (x +-7, y +-8 on the side it moves), blinks for 31
 * frames, then 8 waves of blasts 8 frames apart. Shots pass through. */
static void blast_wave(Obj *o)
{
    const uint8_t *rom = en_mm2();
    const uint8_t *ty = rom + 0x3E11F, *txl = rom + 0x3E12F, *txh = rom + 0x3E13F;
    int start = (o->timer >> 1) & 0x0C;
    /* ROM bug: count = start index; 0 means 256, i.e. until the slots run out
     * (MM2: indices 0-14, the bomb holds the 16th slot) */
    int n = start ? start : 15;
    int bx = px(o->x), scr = bx >> 8, by = px(o->y) & 0xFF;
    for (int i = start; n > 0; ++i, --n) {
        int sum = (bx & 0xFF) + txl[i & 0xFF];
        int xs = (scr + txh[i & 0xFF] + (sum >> 8)) & 0xFF;
        int y = (by + ty[i & 0xFF]) & 0xFF;
        if (xs != (scr & 0xFF) || y >= 240) continue;         /* MM2 deletes these on their first update */
        if (en_spawn(o->stage, BLAST, (scr << 8) | (sum & 0xFF), y, 0) < 0) break;
    }
}

static void ai_bomb(Obj *o)
{
    o->cls = 0xD0 | CONTACT;
    switch (o->phase) {
    case 0: {
        en_hold(o, 0);
        int x = px(o->x), y = px(o->y);
        int p = o->vy > 0 ? y + 8 : y - 8;
        if (en_solid(en_tile(o->stage, x + 7, p)) || en_solid(en_tile(o->stage, x - 7, p))) {
            y = o->vy > 0 ? y - (p & 15) : y + 16 - (p & 15);
            o->y = (int32_t)y << 8;
            o->vx = o->vy = 0;
            o->timer = 31; o->phase = 1; o->aux = 0;
            break;
        }
        en_move_free(o);
        int sx = px(o->x) & 0xFF, sy = px(o->y);
        if (sy < 0 || sy >= 240 || sx < 8 || sx > 247) o->fate = 2;
        return;
    }
    case 1:                                                   /* fuse */
        if (--o->timer > 0) break;
        o->phase = 2; o->timer = 56;
        /* fall through */
    case 2:                                                   /* waves at 56, 48, ... 0 */
        if (!(o->timer & 7)) blast_wave(o);
        if (o->timer-- == 0) { o->fate = 2; return; }
        break;
    }
    int c = o->aux++;                                         /* stuck: anim 1, then 2/3 blink, 5 f each */
    en_hold(o, c < 5 ? 1 : 2 + ((c - 5) / 5) % 2);
}

/* $5F: anims 0-3, one frame each, then gone. Shots pass through. */
static void ai_blast(Obj *o)
{
    o->cls = 0xD0 | CONTACT;
    if (o->aux >= 4) { o->fate = 2; return; }
    en_hold(o, o->aux++);
}

AiFn mm6_boss_crash(uint8_t kind)
{
    switch (kind) {
    case BODY: return ai_crash;
    case BOMB: return ai_bomb;
    case BLAST: return ai_blast;
    default: return NULL;
    }
}
