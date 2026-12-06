/* Mega Man 2's Quick Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/bosses/MM2_BOSSES.md). Body: kind $84; projectile: $A0 =
 * MM2 $59 Quick Boomerang.
 *
 * MM2 (bank0B $87AC-$894B): three jumps toward Mega Man (arc rng mod 3: y vel
 * 7/8/4 px/f, x vel = d/56, (d+32)/64 or (d+32-64)/32 so he lands on, past or
 * short of him), the next one the frame after landing; at the apex of the
 * second jump he throws three boomerangs aimed at the player's y - 24, y and
 * y + 24 (4 px/f); after the third landing he runs at him for 62 frames, then
 * jumps again. A deflected hit (a weapon that does 0) stuns him for 62
 * frames, then he turns to the player and starts a new jump cycle. Gravity
 * $41, probes x 8 / y 12, x clamped to 8..248 of the room. */
#include "mm6_enemies_ai.h"
#include <stdlib.h>

enum { BODY = 0x84, BOOM = 0xA0 };
enum { JUMP = 0, AIR = 1, RUN = 2, STUN = 3, RECOVER = 4 };
#define HX 8
#define HY 12

static int solid(const Obj *o, int x, int y) { return en_solid(en_tile(o->stage, x, y)); }

/* calc_velocity_toward_player $A38C / calc_entity_velocity: sp on the major axis (ties: y) */
static void aim(int dx, int dy, int sp, int *vx, int *vy)
{
    int ax = abs(dx), ay = abs(dy);
    int mx = ay < ax ? sp : (ay ? sp * ax / ay : 0);
    int my = ay < ax ? sp * ay / ax : sp;
    *vx = dx >= 0 ? mx : -mx;
    *vy = dy >= 0 ? my : -my;
}

/* boss_wall_collision_check ($A2D4) with x 8 / y 12: wall on the facing side
 * snaps x; then the floor (falling) or ceiling (rising) snaps y and sets the
 * y speed to 0.25 px/f down. 1 = landed. */
static int probe(Obj *o)
{
    int x = px(o->x), y = px(o->y);
    int edge = o->right ? x + HX + 1 : x - HX - 1;
    if (solid(o, edge, y)) {
        x = o->right ? (edge & ~15) - HX - 1 : (edge | 15) + HX + 2;
        o->x = (int32_t)x << 8;
    }
    if (o->vy > 0 && (solid(o, x - HX, y + HY) || solid(o, x + HX, y + HY))) {
        o->y = (int32_t)(((y + HY) & ~15) - HY) << 8;
        o->vy = 0x40;
        return 1;
    }
    if (o->vy <= 0 && (solid(o, x - HX, y - HY) || solid(o, x + HX, y - HY))) {   /* MM2: 0 counts as rising */
        o->y = (int32_t)(((y - HY) | 15) + 1 + HY) << 8;
        o->vy = 0x40;
    }
    return 0;
}

/* boss_apply_movement_physics $A14F: move, gravity $41, x clamped to 8..248 */
static void physics(Obj *o)
{
    o->x += o->vx;
    int room = px(o->x) & ~0xFF, x = px(o->x) - room;
    if (x < 8) o->x = (int32_t)(room + 8) << 8;
    if (x > 248) o->x = (int32_t)(room + 248) << 8;
    o->y += o->vy;
    o->vy += 0x41;
}

/* MM2 stuns him with every hit that is deflected (0 damage): with MM6's
 * weapons that is weapon 9 (en_boss_hits gives it no damage here) */
static int deflected(const Obj *o)
{
    uint8_t v = R(O_INBOX + o->slot);
    return !R(0x0640) && v && (v >> 4) == 9;
}

static void throw_boomerangs(Obj *o)
{
    int x, y; en_player_pos(&x, &y);
    for (int i = 0; i < 3; ++i) {
        int s = en_spawn(o->stage, BOOM, px(o->x), px(o->y), o->right);
        if (s < 0) break;
        int vx, vy;
        aim(x - px(o->x), y - 24 + 24 * i - px(o->y), 0x400, &vx, &vy);
        en_set_speed(s, vx, vy);
        W(O_TIMER + s, 0x25);
    }
}

static void ai_quick(Obj *o)
{
    int stun = deflected(o);
    if (en_boss_hits(o) == 2) return;
    if (stun) {
        o->vx = 0; o->vy = 0x40;
        o->phase = STUN; o->timer = 0x3E;
    }
    switch (o->phase) {
    case JUMP: {                                              /* $87AC state 0: pick the arc */
        en_face_player(o);
        int x, y; en_player_pos(&x, &y);
        int d = abs(px(o->x) - x); if (d > 255) d = 255;
        int arc = R(0xDF) % 3, t1 = (d + 0x20) & 0xFF, t2 = t1 >= 0x40 ? t1 - 0x40 : 0;
        static const int vy[3] = {7, 8, 4}, div[3] = {0x38, 0x40, 0x20};
        int src = arc == 0 ? d : arc == 1 ? t1 : t2;
        int vx = (src << 8) / div[arc];
        o->vx = o->right ? vx : -vx;
        o->vy = -(vy[arc] << 8);
        o->timer++;                                           /* jumps this cycle */
        o->phase = AIR; o->aux = 0;
    }   /* fall through: the same frame */
    case AIR: {
        int falling = o->vy > 0;
        if (probe(o) && falling) {
            if (o->timer >= 3) {                              /* third landing: run */
                o->phase = RUN; o->timer = 0; o->aux = 0;
                en_face_player(o);
                int sub = abs(o->vx) & 0xFF;                  /* MM2 only sets the whole byte */
                o->vx = o->right ? 0x200 | sub : -(0x200 | sub);
                o->timer = 0x3E;
                en_hold(o, BOSS_QUICK_58);
                physics(o);
                return;
            }
            o->phase = JUMP;
        }
        int before = o->vy;
        physics(o);
        if (before <= 0 && o->vy > 0 && o->timer == 2 && o->phase == AIR) {   /* apex of jump 2 */
            throw_boomerangs(o);
            o->aux = 1;
        }
        if (o->aux) { en_hold(o, BOSS_QUICK_55 + 1); if (++o->aux > 7) o->aux = 0; }   /* throw pose, 7 f */
        else en_hold(o, BOSS_QUICK_55);
        break;
    }
    case RUN:                                                 /* $88C1: sprite $58, 62 frames */
        if (--o->timer <= 0) { o->phase = JUMP; o->timer = 0; o->aux = 0; en_hold(o, BOSS_QUICK_55); break; }
        en_cycle(o, BOSS_QUICK_58, BOSS_QUICK_58 + 3, o->aux++);
        probe(o);
        physics(o);
        break;
    case STUN:                                                /* $88B8: sprite $57, 62 frames */
        en_hold(o, BOSS_QUICK_57);
        if (--o->timer <= 0) { o->phase = RECOVER; o->timer = 0; en_hold(o, BOSS_QUICK_56); break; }
        probe(o);
        physics(o);
        break;
    case RECOVER:                                             /* $8899: one frame, face him */
        en_face_player(o);
        en_hold(o, BOSS_QUICK_56);
        o->phase = JUMP; o->timer = 0; o->aux = 0;
        break;
    }
}

/* $59 Quick Boomerang (bank0E $B6E3): flies 36 frames, stops for 31, then
 * goes straight at Mega Man at 4 px/f; only leaving the screen removes it */
static void ai_boom(Obj *o)
{
    o->cls = 0xD4;
    en_loop_all(o);
    if (o->phase == 0 && --o->timer <= 0) { o->phase = 1; o->timer = 0x1F; o->vx = o->vy = 0; }
    else if (o->phase == 1 && --o->timer <= 0) {
        o->phase = 2;
        int x, y; en_player_pos(&x, &y);
        aim(x - px(o->x), y - px(o->y), 0x400, &o->vx, &o->vy);
    }
    o->x += o->vx; o->y += o->vy;
    int sx = px(o->x) - CAM_X;
    if (sx < 8 || sx >= 248 || px(o->y) >= 240) o->fate = 2;
}

AiFn mm6_boss_quick(uint8_t kind)
{
    switch (kind) {
    case BODY: return ai_quick;
    case BOOM: return ai_boom;
    default: return NULL;
    }
}
