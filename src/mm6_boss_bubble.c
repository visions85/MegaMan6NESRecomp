/* Mega Man 2's Bubble Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/bosses/MM2_BOSSES.md). Body: kind $83; projectiles:
 * $9C = MM2 $5A buster pellet, $9D = MM2 $5B Bubble Lead.
 *
 * MM2 (bank0B $8664-$879B): on the floor he waits until Mega Man is level
 * with him (|dy| < 3, i.e. standing on the floor), fires 1-3 Bubble Leads 31
 * frames apart, then swims up in a straight line toward (player x, y $50) at
 * 1.375 px/f on the major axis, stops at y < $50 and sinks 1 px/f back to the
 * floor. While swimming he fires bursts of four pellets (18 frames apart)
 * whenever Mega Man is level with him. He ignores gravity; no shield, no
 * flinch, standard 18-frame hit timer.
 *
 * Water: in MM2 the whole fight is underwater. Water does three things there
 * (bank0E $8A6D table, player_ground_collision $8A84): player gravity $1E
 * instead of $40, a higher jump ($05.80), gravity $1F for every object with
 * gravity, and frame_skip 4: after every 4 logic frames the game waits one
 * extra video frame, so everything runs at 4/5 speed (48 Hz). MM6 handles the
 * player's own water physics (the room's tiles are water, type 8) at full
 * speed; for Bubble Man and his projectiles we reproduce the slowdown by
 * running their logic on 4 of every 5 frames (MM6 frame counter $F3), so they
 * move and fire at MM2's real-time pace. The Bubble Lead uses water gravity
 * $1F. Hits are still checked every frame. */
#include "mm6_enemies_ai.h"
#include <stdlib.h>

enum { BODY = 0x83, PELLET = 0x9C, LEAD = 0x9D };
/* phase: bits 0-1 state, bits 2-4 pellets left in the current burst */
enum { FLOOR = 0, RISE = 1, SINK = 2 };
#define HX 9
#define HY 12

/* MM2's water frame skip: logic runs on 4 frames out of 5 */
static int water_skip(void) { return R(0xF3) % 5 == 4; }
static int solid(const Obj *o, int x, int y) { return en_solid(en_tile(o->stage, x, y)); }

/* calc_velocity_toward_player $A38C: speed sp on the major axis (ties: y) */
static void aim(int dx, int dy, int sp, int *vx, int *vy)
{
    int ax = abs(dx), ay = abs(dy);
    int mx = ay < ax ? sp : (ay ? sp * ax / ay : 0);
    int my = ay < ax ? sp * ay / ax : sp;
    *vx = dx >= 0 ? mx : -mx;
    *vy = dy >= 0 ? my : -my;
}

static void clamp_x(Obj *o)                                   /* MM2: on-screen x 8..248 */
{
    int room = px(o->x) & ~0xFF, x = px(o->x) - room;
    if (x < 8) o->x = (int32_t)(room + 8) << 8;
    if (x > 248) o->x = (int32_t)(room + 248) << 8;
}

static void ai_bubble(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    if (water_skip()) return;
    int px0, py0; en_player_pos(&px0, &py0);
    int state = o->phase & 3, left = o->phase >> 2 & 7;
    int level = abs(px(o->y) - py0) < 3;
    en_face_player(o);
    switch (state) {
    case FLOOR:                                               /* sprite $61 */
        o->vx = o->vy = 0;
        /* MM6's intro leaves him a few px above MM2's floor y (180): settle on the floor */
        for (int i = 0; i < 16 && !solid(o, px(o->x) - HX, px(o->y) + HY) && !solid(o, px(o->x) + HX, px(o->y) + HY); ++i)
            o->y += 0x100;
        o->y = (int32_t)(((px(o->y) + HY) & ~15) - HY) << 8;
        level = abs(px(o->y) - py0) < 3;
        if (!o->aux && level) { o->aux = R(0xDF) % 3 + 1; o->timer = 1; }
        if (o->aux && --o->timer <= 0) {
            o->timer = 31;
            int s = en_spawn(o->stage, LEAD, px(o->x), px(o->y), o->right);
            if (s >= 0) en_set_speed(s, o->right ? 0x100 : -0x100, -0x376);
            if (--o->aux == 0) {                              /* last lead: swim up */
                aim(px0 - px(o->x), 0x50 - px(o->y), 0x160, &o->vx, &o->vy);
                o->phase = RISE; o->timer = 0; o->aux = 0;
                en_hold(o, BOSS_BUBBLE_62);
                return;
            }
        }
        en_hold(o, BOSS_BUBBLE_61 + (o->aux && o->timer > 22)); /* anim 1 (9 f) after each lead */
        return;
    case RISE: {
        o->x += o->vx; clamp_x(o);
        int edge = px(o->x) + (o->vx > 0 ? HX : -HX);         /* a wall only snaps x */
        if (o->vx && solid(o, edge, px(o->y)))
            o->x = (int32_t)(o->vx > 0 ? (edge & ~15) - HX - 1 : (edge | 15) + 1 + HX) << 8;
        o->y += o->vy;
        if (px(o->y) < 0x50) { o->vx = 0; o->vy = 0x100; state = SINK; }
        break;
    }
    case SINK:
        o->y += o->vy;
        if (solid(o, px(o->x) - HX, px(o->y) + HY) || solid(o, px(o->x) + HX, px(o->y) + HY)) {
            o->y = (int32_t)(((px(o->y) + HY) & ~15) - HY) << 8;
            o->vx = o->vy = 0;
            o->phase = FLOOR; o->timer = 0; o->aux = 0;
            en_hold(o, BOSS_BUBBLE_61);
            return;
        }
        break;
    }
    /* swimming ($870E): 4-pellet bursts, 18 frames apart, while level with Mega Man */
    if (!left && level) { left = 4; o->timer = 1; }
    if (left && --o->timer <= 0) {
        o->timer = 18;
        int s = en_spawn(o->stage, PELLET, px(o->x), px(o->y), o->right);
        if (s >= 0) en_set_speed(s, o->right ? 0x440 : -0x440, 0);
        o->aux = 0x80;                                        /* anims 3,4,5 */
        left--;
    }
    o->phase = state | left << 2;
    if (o->aux >= 0x80) {
        int k = o->aux++ - 0x80;
        en_hold(o, BOSS_BUBBLE_62 + 3 + k / 6);
        if (k >= 17) o->aux = 0;
    } else {
        en_hold(o, BOSS_BUBBLE_62 + (o->aux / 6) % 2);        /* swim 0/1, 6 f each */
        o->aux = (o->aux + 1) % 12;
    }
}

/* $5A buster pellet: straight at 4.25 px/f, no terrain, gone off screen */
static void ai_pellet(Obj *o)
{
    o->cls = 0xD2;
    en_loop_all(o);
    if (water_skip()) return;
    o->x += o->vx;
}

/* $5B Bubble Lead (bank0E $B720): gravity, bounces off the floor with the
 * same 3.46 px/f every time; a wall pops it. (MM2's wall probe uses a stale
 * half-width by a bug; we use the intended 7.) */
static void ai_lead(Obj *o)
{
    o->cls = 0xD4;
    en_loop_all(o);
    if (water_skip()) return;
    int x = px(o->x), y = px(o->y);
    if (o->vy > 0 && solid(o, x, y + 8)) {
        o->y = (int32_t)(((y + 8) & ~15) - 8) << 8;
        o->vy = -0x376;
    }
    if (solid(o, x + (o->vx < 0 ? -7 : 7), y)) { o->fate = 2; return; }
    o->x += o->vx; o->y += o->vy;
    o->vy += 0x1F;                                            /* water gravity for objects */
}

AiFn mm6_boss_bubble(uint8_t kind)
{
    switch (kind) {
    case BODY: return ai_bubble;
    case PELLET: return ai_pellet;
    case LEAD: return ai_lead;
    default: return NULL;
    }
}
