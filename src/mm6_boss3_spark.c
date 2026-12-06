/* Mega Man 3's Spark Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm3/MM3_BOSSES.md). Body and projectiles: MM3 type $4D.
 *
 * MM3 (bank07 spark_man_state_dispatch, routine $D2): he hops between eight
 * fixed x positions (x snapped on every landing; the room's steps decide the
 * landing height), 1-4 hops at a time, then throws 8 small sparks in all
 * directions (anim $38) and a spark ball aimed at the player (anim $39), and
 * stands for 100 frames.
 *
 * RAM: body phase bits 0-2 = var1 (next waypoint; 0-3 move left, 4-7 right),
 * bits 3-5 = var2 (hops left), bit 6 = attack phase. aux = anim ticks; bit 7
 * = landed (phase 0) / big spark anim $39 (phase 1). timer = cooldown.
 * Children (any slot but 8, phase bit 7): role in HP at spawn (0-7 small spark
 * direction, 8 ball), because the framework's first-frame init of the boss
 * kind clears phase / speeds / timer / aux. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

enum { TYPE = 0x4D, BODY_SLOT = 8, ATTACK = 0x40, LANDED = 0x80, BIG = 0x80, CHILD = 0x80, BALL = 8 };
enum { A_JUMP = 0x37, A_SMALL = 0x38, A_BIG = 0x39, A_SPARK = 0x3A, A_BALL = 0x3C };

static const uint8_t k_wp_x[8] = {0xA8, 0x80, 0x58, 0x20, 0x58, 0x80, 0xA8, 0xE0};
static const int k_wp_vx[4] = {0x16D, 0x105, 0x105, 0x16D};
/* 8-way sparks (bank07 $A4F3): x magnitude, signed y (+ = down), facing right */
static const int k_spark_vx[8] = {0, 0x16A, 0x200, 0x16A, 0, 0x16A, 0x200, 0x16A};
static const int k_spark_vy[8] = {-0x200, -0x16A, 0, 0x16A, 0x200, 0x16A, 0, -0x16A};

static int solid(const Obj *o, int x, int y)
{
    if (y < 0) y = 0;
    if (y > 0xEF) y = 0xEF;
    return en_solid(en_tile(o->stage, x, y));
}
/* MM3 check_tile_horiz at y + dy, points x -15 / 0 / +15 */
static int floor_hit(const Obj *o, int dy)
{
    int x = px(o->x), y = px(o->y) + dy;
    return solid(o, x - 15, y) || solid(o, x, y) || solid(o, x + 15, y);
}
/* MM3 move_vertical_gravity, probes $1E / $1F (y +16 / -16); 1 = landed */
static int move_gravity(Obj *o)
{
    o->y += o->vy;
    int y = px(o->y);
    if (o->vy > 0 && floor_hit(o, 16)) {
        o->y = (int32_t)(((y + 16) & ~15) - 16) << 8;
        o->vy = 0x55;
        return 1;
    }
    if (o->vy < 0 && floor_hit(o, -16)) {
        o->y = (int32_t)((((y - 16) & ~15) + 16) + 16) << 8;
        o->vy = 0x55;
        return 0;
    }
    en_gravity3(o);
    return 0;
}
/* MM3 move_left/right_collide with $20/$21: x +-16, y -15 / 0 / +15; snaps to the wall */
static void move_x(Obj *o, int right)
{
    o->x += right ? o->vx : -o->vx;
    int ex = px(o->x) + (right ? 16 : -16), y = px(o->y);
    if (solid(o, ex, y - 15) || solid(o, ex, y) || solid(o, ex, y + 15)) {
        if (right) o->x -= (int32_t)(ex & 15) << 8;
        else o->x += (int32_t)(16 - (ex & 15)) << 8;
    }
}
static int rnd(const Obj *o)
{
    int x, y;
    en_player_pos(&x, &y);
    int r = R(0xDF) + R(0xF3) + x + (x >> 3) + y + px(o->y);   /* $DF: MM6's random byte, read only */
    return r ^ (r >> 2);
}
static void face_player_sprite(Obj *o) { en_face_player(o); }   /* MM3 preserves the move facing: ours is var1 */

/* ---- children ------------------------------------------------------------ */
static int offscreen(const Obj *o)
{
    int sx = px(o->x) - CAM_X, y = px(o->y);
    return sx < 0 || sx > 255 || y < 0 || y > 0xEF;
}
static void child(Obj *o)
{
    if ((R(O_BANK + BODY_SLOT) != 0x39) || R(O_TYPE + BODY_SLOT) != R(O_TYPE + o->slot)) { o->fate = 2; return; }   /* boss dead: MM3 clears the slots */
    W(O_INBOX + o->slot, 0);
    if (!(o->phase & CHILD)) {                           /* first frame */
        int role = o->hp & 0x0F;
        o->phase = CHILD | role; o->aux = 0;
        if (role < BALL) {                               /* routine $43 linear mover */
            o->vx = o->right ? k_spark_vx[role] : -k_spark_vx[role];
            o->vy = k_spark_vy[role];
        } else {
            /* calc_homing_velocity at 2 px/f from where Spark Man threw it (x -+32) */
            int x, y;
            en_player_pos(&x, &y);
            int dx = x - (px(o->x) - (o->right ? 32 : -32)), dy = y - px(o->y);
            int ax = abs(dx) & 0xFF, ay = abs(dy) & 0xFF, vx, vy;
            if (ay >= ax) { vy = 0x200; vx = ay ? 0x200 * ax / ay : 0; }
            else { vx = 0x200; vy = 0x200 * ay / ax; }
            o->right = dx >= 0;
            o->vx = o->right ? vx : -vx;
            o->vy = dy >= 0 ? vy : -vy;
        }
    }
    int role = o->phase & 0x0F;
    if (role < BALL) {
        o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(8, 8);
        en_anim(o, A_SPARK, o->aux, 1);
    } else {
        o->cls = 0xD0 | 4; o->hitbox = (uint8_t)en_hitbox(32, 32);
        en_anim(o, A_BALL, o->aux, 1);
    }
    o->aux = (o->aux + 1) & 0x7F;
    en_move_free(o);
    if (offscreen(o)) o->fate = 2;
}

static void spawn_sparks(Obj *o)
{
    for (int i = 7; i >= 0; --i) {
        int s = en_spawn(o->stage, TYPE, px(o->x), px(o->y) - 8, i >= 4);
        if (s < 0) break;
        W(O_HP + s, i);
    }
}
static void spawn_ball(Obj *o)
{
    int x, y;
    en_player_pos(&x, &y);
    int right = x >= px(o->x);
    int s = en_spawn(o->stage, TYPE, px(o->x) + (right ? 32 : -32), px(o->y) + 5, right);
    if (s >= 0) W(O_HP + s, BALL);
}

/* ---- body ------------------------------------------------------------------ */
static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    o->cls = 0x10 | 4;
    int var1 = o->phase & 7, var2 = (o->phase >> 3) & 7;
    int move_right = var1 >= 4;
    if (!(o->phase & ATTACK)) {
        if (o->timer) {                                  /* cooldown: stand, sprite faces the player */
            --o->timer;
            face_player_sprite(o);
            en_anim_hold(o, A_JUMP, 1);
            o->aux = 0;
        } else if (o->aux & LANDED) {                    /* landing pose for 8 frames */
            o->aux = (o->aux + 1) | LANDED;
            en_anim_hold(o, A_JUMP, 1);
            if ((o->aux & 0x7F) == 8) {
                if (--var2 == 0) {                       /* last hop: attack */
                    o->phase = ATTACK | var1;
                    o->aux = 0;
                    face_player_sprite(o);
                    en_anim(o, A_SMALL, 0, 0);
                    return;
                }
                o->vy = -0x688;
                o->aux = 0;
            }
        } else {                                         /* jumping */
            if (!var2) {                                 /* first hop of a series: 1-4 hops */
                var2 = (rnd(o) & 3) + 1;
                o->vy = -0x688;
                o->right = move_right;
            }
            en_anim_hold(o, A_JUMP, 0);
            if (move_gravity(o)) {                       /* landed: snap to the waypoint */
                o->x = (int32_t)((px(o->x) & ~0xFF) + k_wp_x[var1]) << 8;
                var1 = (var1 + 1) & 7;
                if (!(var1 & 3)) o->right = !o->right;
                o->aux = LANDED;
                en_anim_hold(o, A_JUMP, 1);
            } else {
                o->vx = k_wp_vx[var1 & 3];
                o->right = move_right;
                move_x(o, move_right);
            }
        }
        o->phase = (o->phase & ATTACK) | var1 | var2 << 3;
        return;
    }
    /* attack: small sparks (anim $38, at state 3), then the ball (anim $39, at state 10) */
    face_player_sprite(o);
    int big = (o->aux & BIG) != 0, t = (o->aux & 0x7F) + 1;
    int id = big ? A_BIG : A_SMALL, n = en_anim_frames(o, id), len = en_anim_len(o, id);
    int dur = n > 0 ? len / n : (big ? 5 : 9);
    if (len <= 0) len = big ? 70 : 54;
    if (t >= len) {
        if (!big) { o->aux = BIG; en_anim(o, A_BIG, 0, 0); return; }
        o->phase = var1;                                 /* var2 is 0: phase 0, cooldown */
        o->timer = 100; o->aux = 0;
        en_anim_hold(o, A_JUMP, 1);
        return;
    }
    o->aux = (big ? BIG : 0) | t;
    en_anim(o, id, t, 0);
    if (!big && t == 3 * dur) spawn_sparks(o);
    if (big && t == 10 * dur) spawn_ball(o);
}

static void ai(Obj *o)
{
    if (o->slot != BODY_SLOT) child(o);
    else body(o);
}

AiFn mm6_boss3_spark(uint8_t mm3)
{
    return mm3 == TYPE ? ai : NULL;
}
