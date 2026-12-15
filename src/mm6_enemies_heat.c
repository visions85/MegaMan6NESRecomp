/* Mega Man 2 enemies: Heat Man's stage, and the kinds other stages share with
 * it (Telly, Fly Boy, Springer, Sniper Armor / Joe and their shot).
 * Framework and helpers: mm6_enemies_ai.h. */
#include "mm6_enemies_ai.h"
#include <stdio.h>
#include <stdlib.h>

/* ---- Heat Man ----------------------------------------------------------- */
/* $21 / $2B: invisible spawners, one attempt every `period` frames, `max` alive. */
static void spawner(Obj *o, uint8_t child, int max, int period)
{
    o->hidden = 1; o->cls = 0;
    if (o->timer == 0) {
        if (en_count(o->stage, child) < max) en_spawn(o->stage, child, px(o->x), px(o->y), 0);
        o->timer = period;
    }
    o->timer--;
}
static void ai_telly_spawner(Obj *o) { spawner(o, 0x22, 3, 218); }
static void ai_fly_boy_spawner(Obj *o) { spawner(o, 0x2C, 2, 125); }

/* $22 Telly: re-aims every 16 frames at 0.258 px/f (max-norm), flies through walls. */
static void ai_telly(Obj *o)
{
    en_take_hits(o);
    if (o->timer == 0) {
        int x, y; en_player_pos(&x, &y);
        int dx = x - px(o->x), dy = y - px(o->y), ax = abs(dx), ay = abs(dy), sp = 0x42;
        int vx = ax >= ay ? sp : (ay ? sp * ax / ay : 0), vy = ay > ax ? sp : (ax ? sp * ay / ax : 0);
        o->vx = dx < 0 ? -vx : vx; o->vy = dy < 0 ? -vy : vy;
        o->right = dx > 0;
        o->timer = 0x10;
    }
    o->timer--;
    en_move_free(o);
    en_loop_all(o);
}

/* $2C Fly Boy: drop, spin up, rise, leap at the player. */
static void ai_fly_boy(Obj *o)
{
    if (en_take_hits(o) == 2) return;
    switch (o->phase) {
    case 0: o->vy = 0xA3; o->phase = 1; /* fall through */
    case 1:
        en_hold(o, 0);
        en_gravity(o);
        if (en_move_terrain(o, 8, 20)) { o->vx = o->vy = 0; o->phase = 2; o->aux = 0; }
        break;
    case 2:                                                   /* ids 0-8 once */
        en_cycle(o, 0, 8, o->aux);
        if (++o->aux >= 9 * 5) { o->vy = -0xE5; o->timer = 71; o->phase = 3; o->aux = 0; }
        break;
    case 3:                                                   /* rise, ids 9-10 */
        en_cycle(o, 9, 10, o->aux++);
        en_move_free(o);
        if (--o->timer <= 0) {
            int x, y; en_player_pos(&x, &y);
            int dx = abs(x - px(o->x));
            en_face_player(o);
            o->vx = (o->right ? 1 : -1) * dx * 8;
            o->vy = -0x376;
            o->phase = 1;
        }
        break;
    }
}

/* $46 Springer: patrols its ledge, dashes on the player's level, springs up close. */
static void ai_springer(Obj *o)
{
    en_take_hits(o);
    int x, y; en_player_pos(&x, &y);
    if (o->phase == 0) {
        en_hold(o, 0);
        int dir = o->right ? 1 : -1;
        if (!en_tile(o->stage, px(o->x) + 8 * dir, px(o->y) + 9) || (en_tile(o->stage, px(o->x) + 8 * dir, px(o->y)) & ~8))
            { o->right = !o->right; dir = -dir; }
        int level = abs((y + PLAYER_FEET) - (px(o->y) + 8)) < 6;
        o->vx = dir * (level ? 0x200 : 0x41);
        if (level && abs(x - px(o->x)) < 17) {
            o->y -= 8 << 8; o->timer = 112; o->phase = 1; o->aux = 0; o->vx = 0;
        }
        o->x += o->vx;
    } else {
        en_cycle(o, 1, 4, o->aux++);
        if (--o->timer <= 0) { o->phase = 0; o->y += 8 << 8; }
    }
}

/* A block that appears inside the player: MM6's solid-object code would shove him down
 * (into the pit, or into the floor where the crush check 38:8836 kills him). Push him out
 * sideways instead, to the side of the block his middle is on (back the way he came), or
 * the other side if a wall is there. Standing on the block's top is left to MM6 (he lands),
 * and so is a spot where neither side has room for his whole body. */
static int body_free(int stage, int x, int y)
{
    for (int dy = -11; dy <= PLAYER_FEET - 1; dy += 11)
        if (en_solid(en_tile(stage, x - 7, y + dy)) || en_solid(en_tile(stage, x + 7, y + dy))) return 0;
    return 1;
}
static void block_eject(const Obj *o)
{
    if (!en_player_placed()) return;
    int x, y; en_player_pos(&x, &y);
    int bx = px(o->x), by = px(o->y), dx = x - bx;
    if (dx <= -16 || dx >= 16 || y + PLAYER_FEET <= by - 8 + 3 || y - 12 >= by + 8) return;
    for (int pass = 0; pass < 2; ++pass) {
        int right = (dx >= 0) != pass, nx = right ? bx + 16 : bx - 16;
        if (!body_free(o->stage, nx, y)) continue;
        int32_t want = (int32_t)nx << 8;
        W(O_XPAGE, (uint8_t)(want >> 16)); W(O_X, (uint8_t)(want >> 8)); W(O_XSUB, 0);
        if (en_trace()) fprintf(stderr, "[enemies] heat block at %d,%d pushed the player %s to x %d (y %d)\n", bx, by, right ? "right" : "left", nx, y);
        return;
    }
}

/* $53/$54/$55 appearing blocks: hidden D frames, then 125 shown (solid), 125 hidden. */
static void appearing_block(Obj *o, int delay)
{
    if (o->phase == 0) {                                      /* the MM2 tile cell it stands for */
        o->x = (int32_t)((px(o->x) & ~15) + 8) << 8;
        o->y = (int32_t)((px(o->y) & ~15) + 8) << 8;
        o->timer = delay; o->phase = 1;
    }
    if (o->phase == 1) {
        o->hidden = 1; o->cls = 0;
        if (o->timer == 0) { o->phase = 2; o->timer = 0x7D; SOUND(0x3B); }
    }
    if (o->phase == 2) {
        int t = 0x7D - o->timer;
        en_hold(o, t / 7 < 5 ? t / 7 : 5);
        o->cls = 0x50;                                        /* solid, like MM6's appearing block */
        /* MM2 makes the block a solid 16x16 tile cell; the kind's MM2 contact box
         * is 16x32, which as a solid reached 8 px above the cell and walled off jumps */
        o->hitbox = (uint8_t)en_hitbox(16, 16);
        if (t == 0) block_eject(o);
        if (o->timer == 0) { o->phase = 1; o->timer = 0x7D; o->hidden = 1; o->cls = 0; }
    }
    o->timer--;
}
static void ai_block_a(Obj *o) { appearing_block(o, 125); }
static void ai_block_b(Obj *o) { appearing_block(o, 187); }
static void ai_block_c(Obj *o) { appearing_block(o, 250); }

/* $35 generic enemy shot: straight line. */
static void ai_shot(Obj *o) { en_take_hits(o); en_move_free(o); en_hold(o, 0); }

/* $4E Sniper Armor: hops at the player; level with him, fires a fan of 5. */
static void ai_sniper_armor(Obj *o)
{
    if (en_take_hits(o) == 2) {
        int j = en_spawn(o->stage, 0x4F, px(o->x), px(o->y), o->right);
        if (j >= 0) { en_set_speed(j, 0, -0x2D4); W(O_TIMER + j, 0x7E); }
        return;
    }
    static const int16_t fan[5][2] = {{0x68C, 0x496}, {0x74E, 0x360}, {0x79A, 0x278}, {0x7C2, 0x1EE}, {0x7D2, 0x0A8}};
    switch (o->phase) {
    case 0:
        if (o->timer) { en_hold(o, 0); o->timer--; break; }
        en_cycle(o, 0, 2, o->aux++);
        if (o->aux >= 2 * 9) {
            en_face_player(o);
            o->vy = -0x478; o->vx = o->right ? 0x1C9 : -0x1C9; o->phase = 1; o->aux = 0;
        }
        break;
    case 1:
        en_hold(o, 2);
        en_gravity(o);
        if (en_move_terrain(o, 15, 28)) {
            int x, y; en_player_pos(&x, &y);
            o->vx = o->vy = 0; o->timer = 0x3E; o->phase = 0; o->aux = 0;
            if (abs((y + PLAYER_FEET) - (px(o->y) + 28)) < 4) { o->timer = 0x12; o->phase = 2; }
        }
        break;
    default:                                                  /* 2..6: fire */
        en_hold(o, 0);
        if (o->timer == 0) {
            en_face_player(o);
            int j = en_spawn(o->stage, 0x35, px(o->x), px(o->y), o->right);
            if (j >= 0) en_set_speed(j, o->right ? fan[o->phase - 2][0] : -fan[o->phase - 2][0], fan[o->phase - 2][1]);
            if (o->phase == 6) { o->phase = 0; o->timer = 0x3F; }
            else { o->phase++; o->timer = 0x12; }
        } else o->timer--;
        break;
    }
}

/* $4F Sniper Joe: guards behind his shield, then fires 3 shots. */
static void ai_sniper_joe(Obj *o)
{
    en_face_player(o);
    o->cls = (uint8_t)(0x10 | (o->cls & 0x0F));
    if (o->phase == 0) en_shield(o);                          /* guarding: MM2 shield (flags bit 3), every side */
    if (en_take_hits(o) == 2) return;
    en_gravity(o);
    en_move_terrain(o, 11, 12);
    en_hold(o, o->phase);
    if (--o->timer > 0) return;
    if (o->phase == 0) { o->phase = 1; o->timer = 0x1F; return; }
    int j = en_spawn(o->stage, 0x35, px(o->x), px(o->y), o->right);
    if (j >= 0) en_set_speed(j, o->right ? 0x200 : -0x200, 0);
    if (++o->aux >= 3) { o->aux = 0; o->phase = 0; o->timer = 0x7E; }
    else o->timer = 0x1F;
}

AiFn mm6_ai_heat(uint8_t mm2)
{
    switch (mm2) {
    case 0x21: return ai_telly_spawner;
    case 0x22: return ai_telly;
    case 0x2B: return ai_fly_boy_spawner;
    case 0x2C: return ai_fly_boy;
    case 0x35: return ai_shot;
    case 0x46: return ai_springer;
    case 0x4E: return ai_sniper_armor;
    case 0x4F: return ai_sniper_joe;
    case 0x53: return ai_block_a;
    case 0x54: return ai_block_b;
    case 0x55: return ai_block_c;
    default: return NULL;
    }
}
