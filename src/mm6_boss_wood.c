/* Mega Man 2's Wood Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/bosses/MM2_BOSSES.md). Body: kind $82; Leaf Shield $98; leaf $99.
 *
 * MM2 (bank0B $8509), an endless cycle: he faces the player and raises the
 * Leaf Shield on himself, sends three leaves straight up (one per 18 frames);
 * when they are gone, four leaves start falling from the top of the room and
 * he throws the shield (4 px/f, the way he faced); then he hops (4.00 up,
 * 1.00 forward) and waits on the ground until every falling leaf is gone. */
#include "mm6_enemies_ai.h"

enum { BODY = 0x82, SHIELD = 0x98, LEAF = 0x99 };
enum { INIT = 0, SUMMON = 1, THROW = 2, JUMP = 3 };
#define BODY_SLOT 8

static int room_of(const Obj *o) { return px(o->x) & ~0xFF; }
static int body_alive(void) { return R(O_TYPE + BODY_SLOT) && R(O_BANK + BODY_SLOT) == 0x39; }

/* MM6's intro leaves him a few px above the floor: stand on it as MM2's entrance does (half height 16) */
static void snap_floor(Obj *o)
{
    for (int d = 0; d < 32; ++d) {
        int foot = px(o->y) + 16 + d;
        if (en_solid(en_tile(o->stage, px(o->x), foot))) { o->y = (int32_t)((foot & ~15) - 16) << 8; return; }
    }
}

/* woodman_spawn_multi_tornado: x $D0,$A0,$70,$40, y $20, facing right, x 2.00, y 2.00 down */
static void falling_leaves(Obj *o)
{
    static const uint8_t xs[4] = {0xD0, 0xA0, 0x70, 0x40};
    for (int i = 0; i < 4; ++i) {
        int s = en_spawn(o->stage, LEAF, room_of(o) + xs[i], 0x20, 1);
        if (s < 0) break;                                     /* MM2: a failed spawn skips the rest */
        en_set_speed(s, 0x200, 0x200);
        W(O_PHASE + s, 1);
    }
}

static void ai_wood(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    int c = o->aux < 255 ? o->aux++ : o->aux;
    switch (o->phase) {
    case INIT:
        snap_floor(o);
        o->vx = o->vy = 0; o->timer = 0;
        o->phase = SUMMON; o->aux = 1; c = 0;
        /* fall through */
    case SUMMON:                                              /* sprite $6D anims 0/1, 7 f each */
        en_face_player(o);
        en_hold(o, BOSS_WOOD_6D + (c / 7) % 2);
        if (c == 0) en_spawn(o->stage, SHIELD, px(o->x), px(o->y), o->right);
        else if (o->timer < 3) {                              /* three rising leaves, 18 f apart */
            if (c % 18 == 0) {
                int s = en_spawn(o->stage, LEAF, px(o->x), px(o->y), o->right);
                if (s >= 0) en_set_speed(s, 0, -0x400);
                o->timer++;
            }
        } else if (!en_count(o->stage, LEAF)) {
            falling_leaves(o);
            o->phase = THROW; o->aux = 0;
        }
        break;
    case THROW:                                               /* sprite $6F anims 0-3, 9 f each; the shield */
        en_hold(o, BOSS_WOOD_6F + c / 9);                     /* leaves on anim 2 (it reads aux 18) */
        if (c >= 27) { o->phase = JUMP; o->aux = 0; o->timer = 0; en_hold(o, BOSS_WOOD_6E); }
        break;
    case JUMP:                                                /* sprite $6E */
        if (o->timer == 0) {                                  /* anims 0,1 idle, then the hop on anim 2 */
            if (c < 14) { en_hold(o, BOSS_WOOD_6E + c / 7); break; }
            en_hold(o, BOSS_WOOD_6E + 2);
            if (c == 14) { o->vy = -0x400; o->vx = 0x100; }
            int v = o->vx, rising = o->vy < 0;
            o->vx = o->right ? v : -v;
            int landed = en_move_terrain(o, 15, 16);
            o->vx = v;
            int room = room_of(o), x = px(o->x) - room;       /* MM2 clamps x to 8..248 */
            if (x < 8) o->x = (int32_t)(room + 8) << 8;
            if (x > 248) o->x = (int32_t)(room + 248) << 8;
            if (landed && !rising) { o->vx = o->vy = 0; o->timer = 1; o->aux = 0; en_hold(o, BOSS_WOOD_6E + 3); }
            else o->vy += 0x41;
        } else {                                              /* anim 3 (7 f), then 4 until the leaves are gone */
            en_hold(o, BOSS_WOOD_6E + (c < 7 ? 3 : 4));
            if (c >= 7 && !en_count(o->stage, LEAF)) {
                o->phase = SUMMON; o->aux = 0; o->timer = 0;
                en_face_player(o);
                en_hold(o, BOSS_WOOD_6D);
                en_spawn(o->stage, SHIELD, px(o->x), px(o->y), o->right);   /* MM2: on that same frame */
                o->aux = 1;
            }
        }
        break;
    }
}

/* $61 Leaf Shield: 4 leaves drawn round Wood Man (anims 0-3 loop); every shot bounces
 * off. Held where it was made until Wood Man's throw (his anim 2), then 4 px/f his way. */
static void ai_shield(Obj *o)
{
    o->cls = 0x68;
    en_loop_all(o);
    if (!body_alive()) { o->fate = 2; return; }
    if (o->phase == 0) {
        int bp = R(O_PHASE + BODY_SLOT);
        if ((bp == THROW && R(O_AUX + BODY_SLOT) >= 18) || bp == JUMP) {
            o->right = (R(O_FLAGS + BODY_SLOT) & 0x40) != 0;
            o->vx = o->right ? 0x400 : -0x400;
            o->phase = 1;
        }
    }
    en_move_free(o);
    int x = px(o->x) & 0xFF;
    if (x < 8 || x >= 248) o->fate = 2;
}

/* $62 leaf (bank0E $B818). Phase 0: rises 4 px/f (anim 0) until off the top.
 * Phase 1: falls swaying: every 15 f (5 anims x 3 f) it turns round and its fall speed
 * is reset to 2.00, slowing by 0.125 per frame; 2 px/f sideways. Shots pass through. */
static void ai_leaf(Obj *o)
{
    o->cls = 0xD4;
    if (!body_alive()) { o->fate = 2; return; }
    if (o->phase == 0) {
        en_hold(o, 0);
    } else {
        en_loop_all(o);
        if (o->aux % 15 == 0) { o->right = !o->right; o->vy = 0x200; }
        o->aux = (o->aux + 1) % 15;
        o->vy -= 0x20;
        o->vx = o->right ? 0x200 : -0x200;
    }
    en_move_free(o);
    if (px(o->y) >= 240) o->fate = 2;
}

AiFn mm6_boss_wood(uint8_t kind)
{
    switch (kind) {
    case BODY: return ai_wood;
    case SHIELD: return ai_shield;
    case LEAF: return ai_leaf;
    default: return NULL;
    }
}
