/* Mega Man 2 enemies: Bubble Man's stage.
 * Framework and helpers: mm6_enemies_ai.h. */
#include "mm6_enemies_ai.h"
#include "mm6_world.h"
#include <stdlib.h>

/* ---- shared -------------------------------------------------------------- */
/* MM2: gravity is 0x1F/256 for every object while Mega Man's middle body tile is water. */
static void gravity(Obj *o)
{
    int x, y; en_player_pos(&x, &y);
    o->vy += en_tile(o->stage, x, y) == 8 ? 0x1F : 0x41;
    if (o->vy > 0x700) o->vy = 0x700;
}
/* MM2's enemy terrain test: odd collision types (solid, ice, spikes) stop it */
static int hard(const Obj *o, int x, int y) { return en_tile(o->stage, x, y) & 1; }
static int rnd(void) { return R(0xDF); }

/* BG palette 2, colours 1-3 (the BG-drawn Anko and the water around it) */
static void bg_pal2(uint8_t a, uint8_t b, uint8_t c)
{
    if (R(0x0369) == a && R(0x036A) == b && R(0x036B) == c) return;
    W(0x0369, a); W(0x036A, b); W(0x036B, c); W(0x46, 1);
}

/* MM6 keeps a "gone for good" bit per stage-list index in $0650-$065F */
static int gone(int id) { return id != 0xFF && (R(0x0650 + (id >> 3)) >> (id & 7) & 1); }
static void set_gone(int id) { if (id != 0xFF) W(0x0650 + (id >> 3), R(0x0650 + (id >> 3)) | 1 << (id & 7)); }
/* MM2 kind of stage-list entry id (matched by its placement), -1 if unknown */
static int list_kind(int stage, int id)
{
    Mm6WorldActor a;
    if (!mm6_world_actor(id, &a)) return -1;
    const Mm2Stage *g = &k_mm2_stage[stage];
    for (unsigned i = 0; i < g->nobj; ++i) {
        const Mm2Obj *m = &k_mm2_obj[g->obj + i];
        if (m->screen == a.x >> 8 && m->x == (a.x & 255) && m->y == a.y) return m->type;
    }
    return -1;
}

/* ---- Shrink $00 / $01 ---------------------------------------------------- */
/* Lunge (20 frames, aimed 3/4 of the time) / sink (25 or 74 frames); no terrain. */
static void ai_shrink(Obj *o)
{
    if (en_take_hits(o) == 2) return;
    if (o->phase != 1 && o->timer == 0) {                     /* lunge */
        o->phase = 1; o->timer = 20; o->aux = 0;
        int x, y; en_player_pos(&x, &y);
        en_face_player(o);
        if (rnd() & 3) {
            int dx = x - px(o->x), dy = y - px(o->y), ax = abs(dx), ay = abs(dy), sp = 0x20C;
            int vx = ax >= ay ? sp : (ay ? sp * ax / ay : 0), vy = ay > ax ? sp : (ax ? sp * ay / ax : 0);
            o->vx = o->right ? vx : -vx; o->vy = dy < 0 ? -vy : vy;
        } else { o->vx = o->right ? 0x1E3 : -0x1E3; o->vy = -0xC7; }
    } else if (o->phase == 1 && o->timer == 0) {              /* sink */
        o->phase = 2; o->aux = 0; o->vx = 0; o->vy = 0xC4;
        o->timer = rnd() & 1 ? 74 : 25;
    }
    o->timer--;
    if (o->phase == 1) en_hold(o, o->aux < 3 ? 5 : o->aux < 6 ? 6 : 7);
    else en_cycle(o, 0, 3, o->aux);
    o->aux = o->aux < 192 ? o->aux + 1 : o->aux - 119;      /* keeps the 12-frame swim loop */
    en_move_free(o);
}

/* ---- generators ---------------------------------------------------------- */
/* $03 / $07: ride along with the player at y=8, one child every `period`
 * frames while fewer than `max` are alive, alternately ahead / behind.
 * A terminator ($05 / $09) on screen removes them; a second one deletes itself. */
static void generator(Obj *o, uint8_t child, uint8_t term, int max, int period, int ahead, int behind)
{
    o->hidden = 1; o->cls = 0;
    if (en_count(o->stage, term)) { o->fate = 2; return; }
    if (!o->aux) {
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
            if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_AUX + s)) { o->fate = 2; return; }
        o->aux = 1;
    }
    int x, y; en_player_pos(&x, &y);
    if (x - CAM_X < 8 || x - CAM_X > 248) return;             /* player not placed yet (respawn) */
    o->x = (int32_t)x << 8; o->y = 8 << 8;
    if (o->timer == 0) {
        if (en_count(o->stage, child) < max) {
            int cx = x + (o->phase & 1 ? behind : ahead);
            if (cx >= 0 && en_spawn(o->stage, child, cx, 8, 0) >= 0) o->phase ^= 1;
        }
        o->timer = period;
    }
    o->timer--;
}
static void ai_m445_gen(Obj *o)
{
    generator(o, 0x04, 0x05, 3, 75, 80, -56);
    if (!o->fate) bg_pal2(0x11, 0x11, 0x11);                  /* keeps the Anko palette water blue */
}
static void ai_claw_gen(Obj *o) { generator(o, 0x08, 0x09, 2, 93, 48, -32); }
/* $05 / $09: present for two frames so every generator sees it, then gone. */
static void ai_terminator(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    if (o->phase++) o->fate = 2;
}

/* ---- M-445 $04 ----------------------------------------------------------- */
static void ai_m445(Obj *o)
{
    static const uint8_t wx[8] = {0x17, 0x5E, 0xAD, 0xE3, 0xE3, 0xAD, 0x5E, 0x17};
    static const uint8_t wy[8] = {0xF5, 0xE3, 0xAD, 0x5E, 0x5E, 0xAD, 0xE3, 0xF5};
    if (en_take_hits(o) == 2) return;
    en_loop_all(o);
    if (o->phase == 0) {                                      /* sink until level with the player */
        o->vx = 0; o->vy = 0xA3;
        int x, y; en_player_pos(&x, &y);
        if (abs((int8_t)(uint8_t)(y - px(o->y))) <= 2) { en_face_player(o); o->phase = 1; o->timer = 0; o->aux = 0; }
    }
    if (o->phase == 1) {                                      /* wave toward where he was */
        if (o->timer == 0) {
            int p = o->aux & 15;
            o->vx = o->right ? wx[p & 7] : -wx[p & 7];
            o->vy = p >= 4 && p < 12 ? wy[p & 7] : -wy[p & 7];
            o->aux = (p + 1) & 15; o->timer = 11;
        }
        o->timer--;
    }
    en_move_free(o);
}

/* ---- Claw $08 ------------------------------------------------------------ */
/* Falls from the ceiling, big hop, small hop toward the player, then crawls;
 * off a ledge it drops and hops again. aux = gravity on. */
static void ai_claw(Obj *o)
{
    if (en_take_hits(o) == 2) return;
    en_loop_all(o);
    if (o->phase == 0 && !o->aux && o->vy == 0) o->vy = 0x168;
    int x = px(o->x), y = px(o->y), down = o->vy > 0;
    int py = down ? y + 8 : y - 8;
    int hit = hard(o, x - 11, py) || hard(o, x + 11, py);
    if (hit) {
        o->y = (int32_t)(down ? (py & ~15) - 8 : (py | 15) + 1 + 8) << 8;
        if (o->aux) o->vy = 0x40;
        switch (o->phase) {
        case 0: o->phase = 1; o->vy = -0x376; o->aux = 1; en_face_player(o); break;
        case 1: o->phase = 2; o->vy = -0x200; break;
        case 2: o->phase = 3; o->vy = 0x40; o->vx = o->right ? 0xA3 : -0xA3; o->aux = 0; break;
        }
    } else if (o->phase == 3) { o->phase = 0; o->vx = 0; o->aux = 1; }
    if (o->aux) gravity(o);
    en_move_free(o);
}

/* ---- Tanishi $0A / bare snail $0B ---------------------------------------- */
static void ai_tanishi(Obj *o)
{
    int r = en_take_hits(o);
    if (r == 2) return;
    if (o->phase == 0) {
        en_cycle(o, 0, 1, o->aux); o->aux = (o->aux + 1) % 12;
        if (r == 1) {                                         /* survived a hit: the snail jumps out */
            int j = en_spawn(o->stage, 0x0B, px(o->x), px(o->y), !o->right);
            if (j >= 0) en_set_speed(j, o->right ? -0xC4 : 0xC4, -0x4E6);
            o->y += 8 << 8; o->phase = 1; o->aux = 0;
            o->hitbox = 0x4A;                              /* MM2 range of behaviour index 3: 24x8 */
        }
    }
    if (o->phase == 1) { en_cycle(o, 3, 4, o->aux); o->aux = (o->aux + 1) % 12; }
    int dir = o->right ? 1 : -1, x = px(o->x), y = px(o->y);
    if (hard(o, x + 12 * dir, y) || !hard(o, x + 12 * dir, y + (o->phase ? 4 : 12))) { o->right = !o->right; dir = -dir; }
    o->x += dir * (o->phase ? 0x147 : 0x83);
}
static void ai_bare_snail(Obj *o)
{
    if (en_take_hits(o) == 2) return;
    en_hold(o, 0);
    gravity(o);
    en_move_free(o);
}

/* ---- Kerog $0C / Petit Kerog $0D ----------------------------------------- */
static void ai_kerog(Obj *o)
{
    if (en_take_hits(o) == 2) return;
    en_face_player(o);
    if (o->phase == 0 && !en_count(o->stage, 0x0D)) { o->phase = 1; o->aux = 0; }
    if (o->phase == 0) {
        en_hold(o, o->aux / 7);
        if (++o->aux >= 8 * 7) o->aux = 0;
        return;
    }
    if (o->aux == 7) {                                        /* anim 10 starts: spit three */
        static const int sp[3] = {0x1A2, 0x28D, 0x415};
        for (int i = 0; i < 3; ++i) {
            int j = en_spawn(o->stage, 0x0D, px(o->x), px(o->y), o->right);
            if (j < 0) break;
            en_set_speed(j, o->right ? sp[i] : -sp[i], -0x4E6);
        }
    }
    en_hold(o, 9 + o->aux / 7);
    if (++o->aux >= 4 * 7) { o->phase = 0; o->aux = 0; }
}
static void ai_petit_kerog(Obj *o)
{
    if (en_take_hits(o) == 2) return;
    int dir = o->right ? 1 : -1, x = px(o->x), y = px(o->y);
    if (hard(o, x + 4 * dir, y)) {                            /* pushed out of the wall */
        o->x = (int32_t)(dir > 0 ? ((x + 4) & ~15) - 5 : ((x - 4) | 15) + 5) << 8;
        x = px(o->x);
    }
    int down = o->vy > 0, py = down ? y + 4 : y - 4;
    if (hard(o, x - 3, py) || hard(o, x + 3, py)) {
        o->y = (int32_t)(down ? (py & ~15) - 4 : (py | 15) + 1 + 4) << 8;
        o->vy = 0x40;
        if (o->phase == 0) { o->phase = 1; o->timer = 62; o->vx = 0; }
    }
    if (o->phase == 1 && --o->timer <= 0) {                   /* hop toward the player */
        o->phase = 0; en_face_player(o);
        o->vx = o->right ? 0x1E6 : -0x1E6; o->vy = -0x4C0;
    }
    en_hold(o, o->phase);
    gravity(o);
    en_move_free(o);
}

/* ---- Anko (lantern fish drawn in the BG) --------------------------------- */
/* $11 palette trigger: sets the Anko colours once and goes. Also used (aux
 * 1 / 5) as a one-frame helper that turns into an explosion (fate 1 / 5). */
static void ai_anko_trigger(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    if (o->aux == 1 || o->aux == 5) { o->fate = en_offscreen(o) ? 2 : o->aux; return; }
    bg_pal2(0x20, 0x15, 0x0F);
    o->fate = 2;
}
static void explode_at(Obj *o, int x, int y, int fate)
{
    int j = en_spawn(o->stage, 0x11, x, y, 0);
    if (j >= 0) W(O_AUX + j, fate);
}

/* $02 mouth: a Shrink every 49 frames while fewer than 2, else re-check in 98. */
static void ai_anko_mouth(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    if (gone(R(O_INDEX + o->slot))) { o->fate = 2; return; }
    if (o->timer == 0) {
        if (en_count(o->stage, 0x01) < 2) {
            en_spawn(o->stage, 0x01, px(o->x), px(o->y), o->right);
            o->timer = 49;
        } else o->timer = 98;
    }
    o->timer--;
}

/* $10 eye / teeth: anims 1-3 then 4 held, every 112 frames; immune to the buster. */
static void ai_anko_part(Obj *o)
{
    int id = R(O_INDEX + o->slot);
    if (gone(id)) { o->fate = 2; return; }
    if (en_take_hits(o) == 2) { set_gone(id); return; }
    if (o->timer == 0) { o->aux = 0; o->timer = 112; }
    o->timer--;
    en_hold(o, o->aux < 27 ? 1 + o->aux / 9 : 4);
    if (o->aux < 27) o->aux++;
}

/* $0F lantern: the shootable part. Hit flash and death fade on BG palette 2. */
static void ai_anko_head(Obj *o)
{
    static const int8_t bx[5][5] = {{-16, 0, 0, 16, 48}, {-32, -16, 16, 48, 64}, {-16, 0, 32, 32, 48},
                                    {-16, 0, 32, 32, 64}, {-16, 0, 16, 16, 48}};
    static const uint8_t by[5][5] = {{184, 136, 168, 168, 152}, {184, 136, 152, 136, 184}, {152, 184, 152, 184, 168},
                                     {168, 184, 152, 184, 168}, {184, 168, 136, 184, 184}};
    static const uint8_t fade[4][3] = {{0x31, 0x14, 0x0F}, {0x21, 0x13, 0x01}, {0x11, 0x11, 0x01}, {0x11, 0x11, 0x11}};
    if (o->phase == 0) {
        en_loop_all(o);
        int r = en_take_hits(o);
        if (r == 2) {
            o->fate = 0;
            explode_at(o, px(o->x), px(o->y), 1);             /* item_drop_rng */
            int me = R(O_INDEX + o->slot), page = px(o->x) >> 8;
            set_gone(me);
            for (int id = 0; id < 128; ++id) {                /* the whole group stays gone */
                Mm6WorldActor a;
                if (!mm6_world_actor(id, &a)) break;
                if (a.x >> 8 != page || id == me) continue;
                int k = list_kind(o->stage, id);
                if (k == 0x02 || k == 0x10 || k == 0x11) set_gone(id);
            }
            o->phase = 1; o->aux = 14; o->timer = 6;
        } else {
            if (r == 1) bg_pal2(0x20, 0x20, 0x0F); else bg_pal2(0x20, 0x15, 0x0F);
            return;
        }
    }
    /* death: 14 steps of 9 frames (the first 6): flashes, then 4 fade steps with explosions */
    o->hidden = 1; o->cls = 0;
    if (--o->timer == 0) {
        int c = o->aux;
        if (c >= 5) bg_pal2(0x20, 0x20, 0x0F);
        else bg_pal2(fade[4 - c][0], fade[4 - c][1], fade[4 - c][2]);
        if (c <= 5) {
            int base = px(o->x) - 120;
            for (int i = 0; i < 5; ++i) explode_at(o, base + 120 + bx[5 - c][i], by[5 - c][i], 5);   /* MM2 $06 */
        }
        o->aux = c - 1; o->timer = 9;
    } else if (o->aux >= 5) bg_pal2(0x20, 0x15, 0x0F);
    if (o->aux == 0) o->fate = 2;
}

/* ---- drop block $13 ------------------------------------------------------- */
/* One-way platform (MM2 platforms are landed on from above only); after 6
 * frames of being stood on (in total) it falls through
 * everything, carrying the player. timer = frames stood on. */
static void ai_drop_block(Obj *o)
{
    o->hitbox = 0x1B;                                         /* 16x8: 32 px wide, top at y-8 */
    en_hold(o, 0);
    int on = en_oneway(o);                                    /* MM2 platforms: landed on from above only */
    if (on && o->timer < 255) o->timer++;
    if (o->timer < 6) return;
    gravity(o);
    int32_t before = o->y;
    en_move_free(o);
    if (on) {
        int32_t p = en_get_y(0) + (o->y - before);
        W(O_YPAGE, (uint8_t)(p >> 16)); W(O_Y, (uint8_t)(p >> 8)); W(O_YSUB, (uint8_t)p);
    }
}

AiFn mm6_ai_bubble(uint8_t mm2)
{
    switch (mm2) {
    case 0x00: case 0x01: return ai_shrink;
    case 0x02: return ai_anko_mouth;
    case 0x03: return ai_m445_gen;
    case 0x04: return ai_m445;
    case 0x05: case 0x09: return ai_terminator;
    case 0x07: return ai_claw_gen;
    case 0x08: return ai_claw;
    case 0x0A: return ai_tanishi;
    case 0x0B: return ai_bare_snail;
    case 0x0C: return ai_kerog;
    case 0x0D: return ai_petit_kerog;
    case 0x0F: return ai_anko_head;
    case 0x10: return ai_anko_part;
    case 0x11: return ai_anko_trigger;
    case 0x13: return ai_drop_block;
    default: return NULL;
    }
}
