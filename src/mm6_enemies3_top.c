/* MM3 enemies of Top Man's stage (mm6_enemies_ai.h).
 *
 * $20 Bolton & Nutton (also in Spark Man's stage), $27 spinning-top platforms,
 * $62 Komasaburo, and the Tama mini-boss ($77 drop-in, $72/$75 parts, $73 head,
 * $76 paw). Numbers from MM3 bank $1D (main_bolton_and_nutton, main_nutton,
 * main_top_man_platform, main_komasaburo, main_routine_42, init_tama,
 * main_tama_A/B and their projectiles); MM3 y speeds (+ = up) are negated. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

/* ---- helpers ------------------------------------------------------------- */
static int my_type(const Obj *o) { return R(O_TYPE + o->slot); }
static void kill_slot(int s) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF); }
static void move_player(int32_t dx, int32_t dy)
{
    int32_t x = en_get_x(0) + dx, y = en_get_y(0) + dy;
    W(O_XPAGE, (uint8_t)(x >> 16)); W(O_X, (uint8_t)(x >> 8)); W(O_XSUB, (uint8_t)x);
    W(O_YPAGE, (uint8_t)(y >> 16)); W(O_Y, (uint8_t)(y >> 8)); W(O_YSUB, (uint8_t)y);
}
/* MM3 one-way platform (flags bit0: CLS_ONEWAY), 16x8 half size with its top
 * 8 px above y. Returns 1 while he stands on it (inbox of the previous frame). */
static int oneway(Obj *o)
{
    o->hitbox = 0x1B;
    return en_oneway(o);
}
/* move by vx only, MM3 move_*_collide (wall at +-hx); 1 = hit a wall */
static int move_x_walls(Obj *o, int hx, int hy)
{
    int vy = o->vy; int32_t x0 = o->x;
    o->vy = 0; en_move_terrain(o, hx, hy); o->vy = vy;
    return o->vx && o->x == x0;
}
/* gravity fall with a floor probe at +hy (MM3 move_vertical_gravity); 1 = on the floor */
static int fall(Obj *o, int hx, int hy)
{
    int vx = o->vx;
    en_gravity3(o);
    o->vx = 0; int landed = en_move_terrain(o, hx, hy); o->vx = vx;
    return landed;
}

/* ---- $20 Bolton & Nutton ---------------------------------------------------
 * The bolt waits invisible until the player is within 68 px; then, if it is in the
 * right half of the screen and fewer than 3 other bolts exist, it appears (blinking,
 * shots bounce) and the Nutton flies in from the left edge at 4 px/f to its left side,
 * screws in (8 steps of 1 px, one per 9-frame anim tick) and vanishes; the bolt then
 * homes on the player at 0.4 px/f per axis through walls (1 hp, no item drop).
 * In the left half (or with 3 others) it despawns instead.
 * Bolt: phase BN_WAIT (aux 0 hidden, 1 shown), BN_DOCK (timer = anim counter), BN_HOME.
 * Nutton: phase BN_NUT / BN_NUT_DOCK, aux = bolt slot, timer = anim counter. */
enum { BN_WAIT, BN_DOCK, BN_HOME, BN_NUT = 0x80, BN_NUT_DOCK };
static void nutton(Obj *o)
{
    int p = o->aux;
    o->cls = 0; W(O_INBOX + o->slot, 0);                  /* hitbox 0: harmless, shots pass */
    if (p < FIRST_SLOT || p > LAST_SLOT || R(O_TYPE + p) != my_type(o) ||
        R(O_PHASE + p) != (o->phase == BN_NUT ? BN_WAIT : BN_DOCK)) { o->fate = 2; return; }
    int32_t target = en_get_x(p) - (8 << 8);
    o->right = 0;                                         /* init_child_entity copies the bolt's hflip: 0 */
    if (o->phase == BN_NUT) {
        en_anim_hold(o, 0x2E, 0);
        o->x += 0x400;
        if (o->x >= target) {
            o->x = target; o->phase = BN_NUT_DOCK; o->timer = 0;
            W(O_PHASE + p, BN_DOCK); W(O_TIMER + p, 0);
        }
        return;
    }
    /* t = 0 the frame after docking. MM3's anim engine ticks after the AI: the docking frame
     * resets the tick, so state k shows from t = 9k - 2 and each 1 px step comes the frame after
     * a state change (t = 8, 17 .. 71); docks when the AI next sees state 0 (t = 107). */
    int t = o->timer;
    en_anim(o, 0x2E, t + 2, 1);
    if (t < 72 && t % 9 == 8) o->x += 0x100;
    if (t >= 107) {                                       /* both anims back at state 0 */
        W(O_PHASE + p, BN_HOME); W(O_HP + p, 1);
        o->fate = 2; return;
    }
    o->timer = t + 1;
}
static void bolton(Obj *o)
{
    if (o->phase >= BN_NUT) { nutton(o); return; }
    int x, y; en_player_pos(&x, &y);
    o->hitbox = (uint8_t)en_hitbox(30, 20);
    switch (o->phase) {
    case BN_WAIT:
        W(O_INBOX + o->slot, 0);                          /* shown: shots bounce (class 6) */
        if (!o->aux) {
            o->hidden = 1; o->cls = 0;
            if (abs(x - px(o->x)) >= 68) return;
            int sx = px(o->x) - CAM_X;
            int others = 0;
            for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
                if (s != o->slot && R(O_TYPE + s) == my_type(o) && R(O_PHASE + s) < BN_NUT) ++others;
            if (sx < 0x80 || others >= 3) { o->fate = 2; return; }
            int c = CAM_X + 4;
            int j = en_spawn(o->stage, o->kd->type, c, px(o->y), 1);
            if (j < 0) { o->fate = 2; return; }
            W(O_PHASE + j, BN_NUT); W(O_AUX + j, o->slot); W(O_XPAGE + j, c >> 8); W(O_X + j, c);
            o->aux = 1;
        }
        en_anim_hold(o, 0x30, 0);
        o->right = 0;                                     /* MM3 flags $94: never flipped until it homes */
        o->hidden = (R(0xF3) & 4) != 0;
        o->cls = o->hidden ? 0 : 0x60 | 2;
        return;
    case BN_DOCK:
        W(O_INBOX + o->slot, 0);
        o->cls = 0x60 | 2; o->right = 0;
        en_anim(o, 0x30, o->timer + 2, 1);               /* in step with the nut (timer 0 = docking frame + 1) */
        if (o->timer < 255) o->timer++;
        return;
    default: {                                            /* BN_HOME */
        o->cls = 0x10 | 2; o->hitbox = (uint8_t)en_hitbox(22, 20);
        en_anim_hold(o, 0x2F, 0);
        int dx = x - px(o->x), dy = y - px(o->y);
        if (dx > 0) { o->x += 0x66; o->right = 1; }
        else if (dx < 0) { o->x -= 0x66; o->right = 0; }
        if (dy > 0) o->y += 0x66; else if (dy < 0) o->y -= 0x66;
        if (en_take_hits(o) == 2) o->fate = 5;           /* $71, routine $00: no item drop */
        return;
    }
    }
}

/* ---- $27 spinning-top platform ----------------------------------------------
 * One-way platform looping through its screen at 1 px/f: spawned at y >= $88 it rises,
 * else it sinks; it wraps 0 <-> 255 (re-enters from the other edge). While the player
 * is within 22 x 21 px it pushes him sideways at 1 px/f, reversing every 16 frames of
 * contact. phase 1 up / 2 down (| 0x10 = pushing left), aux = virtual y (0-255, hidden
 * and intangible below $F8, which MM6 treats as off screen), timer = push timer. */
static void top_platform(Obj *o)
{
    if (o->phase == 0) {
        o->phase = px(o->y) >= 0x88 ? 1 : 2;
        o->aux = px(o->y) & 0xFF; o->timer = 16;
    }
    int x, y; en_player_pos(&x, &y);
    if (abs(x - px(o->x)) < 22 && abs(y - px(o->y)) < 21 && !o->hidden) {
        int dir = (o->phase & 0x10) ? -1 : 1;
        int nx = x + dir * 9;
        if (!en_solid(en_tile(o->stage, nx, y - 8)) && !en_solid(en_tile(o->stage, nx, y)) && !en_solid(en_tile(o->stage, nx, y + 8)))
            move_player(dir * 0x100, 0);
        if (--o->timer <= 0) { o->timer = 16; o->phase ^= 0x10; }
    }
    int down = (o->phase & 3) == 2;
    int vy = o->aux;
    o->aux = (vy + (down ? 1 : -1)) & 0xFF;
    int32_t y0 = o->y;
    int ny = o->aux < 0xF8 ? o->aux : 0xF7;
    o->y = (int32_t)ny << 8;
    o->hidden = o->aux >= 0xF0;
    en_anim(o, 0x91, R(0xF3), 1);
    int on = oneway(o);
    /* a rider whose head reaches a ceiling (or the top of the screen) is not pushed into
     * it (MM6 would crush him): the top passes through him instead */
    int feet = y + PLAYER_FEET, top = px(o->y) - 8;
    int blocked = !down && abs(x - px(o->x)) < 24 && feet >= top - 2 && feet <= top + 8 &&
                  (y - 14 < 8 || en_solid(en_tile(o->stage, x - 6, y - 14)) || en_solid(en_tile(o->stage, x + 6, y - 14)));
    if (o->hidden || blocked) o->cls = 0;
    else if (on && o->aux > 0 && o->aux < 0xF0 && vy < 0xF0) move_player(0, o->y - y0);
}

/* ---- $62 Komasaburo ---------------------------------------------------------
 * Stationary; every 54 idle frames it launches a spinning top (then holds its firing
 * frame 16 frames); after 3 tops it waits until fewer than 3 of the stage's tops exist
 * (then 56 frames). phase 1 idle / 2 firing, timer = fire delay, aux = pose timer,
 * vx = tops fired, vy = idle anim counter. Top: phase KOMA_TOP, timer = life,
 * aux = refilled once. */
enum { KOMA_TOP = 0x80 };
static void koma_top(Obj *o)
{
    if (o->aux & 2) {                                     /* first frame: as main_routine_42 init */
        o->aux = 0; o->hp = 1; o->timer = 240;
        o->vx = o->right ? 0x200 : -0x200; o->vy = 0x55;
    }
    o->cls = 0x10 | 2; o->hitbox = (uint8_t)en_hitbox(22, 20);
    en_anim(o, 0xE2, 255 - o->timer, 1);
    if (fall(o, 7, 8) && move_x_walls(o, 8, 7)) { o->vx = -o->vx; o->right = !o->right; }
    if (en_take_hits(o) == 2) return;
    if (--o->timer <= 0) { o->fate = 6; return; }        /* $71, routine $00, hitbox kept: no drop */
    if (!o->aux && o->timer == 180) { o->timer = 240; o->aux = 1; }
}
static void komasaburo(Obj *o)
{
    if (o->phase == KOMA_TOP) { koma_top(o); return; }
    o->cls = 0x10 | 6;
    if (o->phase == 0) { en_face_player(o); o->phase = 1; o->timer = 54; o->aux = 16; o->vx = 0; o->vy = 0; }
    if (o->phase == 1) {
        if (o->vx >= 3) {
            int n = 0;
            for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
                n += R(O_TYPE + s) == my_type(o) && R(O_PHASE + s) == KOMA_TOP;
            if (n != 3) o->vx--;
            o->timer = 56;
        } else if (--o->timer <= 0) {
            int j = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) + 4, o->right);
            if (j >= 0) { W(O_PHASE + j, KOMA_TOP); W(O_AUX + j, 2); }
            o->vx++; o->timer = 54; o->phase = 2;
        }
    }
    if (o->phase == 2) {
        en_anim_hold(o, 0xD6, 0);
        if (--o->aux <= 0) { o->aux = 16; o->phase = 1; o->vy = 0; }
    }
    if (o->phase == 1) en_anim(o, 0xC6, o->vy++ & 0xFF, 1);
    en_take_hits(o);
}

/* ---- Tama (screens $0B and $0E) ---------------------------------------------
 * $77 drop-in falls from the top to the floor ($48 on screen $0B, else $78), plays its
 * anim, colours BG palette 3 (the cat is background art, black until now: 20 37 17)
 * and activates the other parts, then stays as an invisible solid block.
 * Hidden parts wait in phase 0 with vx = $77xx (the drop-in's signature to find them).
 * Turn flag ($54 in MM3) = en_stage_ram()[0]: 0 = Tama A's turn, 1 = Tama B's.
 * $73 Tama A (10 hp): waits until no yarn ball / flea exists and it is its turn; then
 * throws a yarn ball, waits 60 frames, throws another, and passes the turn.
 * $76 Tama B (harmless): on its turn, once no ball / flea exists, launches 3 fleas.
 * Tama A's death clears the room's enemies and fades the cat out with 4 explosions. */
enum { TAMA_HIDDEN, TAMA_ACTIVE, TAMA_FIRE, TAMA_DYING, TAMA_YARN = 0xF0, TAMA_FLEA = 0xF1 };
static void tama_hidden(Obj *o)
{
    o->hidden = 1; o->cls = 0; o->vx = 0x7700 | o->kd->type; o->vy = 0;
    W(O_INBOX + o->slot, 0);
}
static int tama_shots_alive(const Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (R(O_TYPE + s) && R(O_SPRBANK + s) == R(O_SPRBANK + o->slot) &&
            (R(O_PHASE + s) == TAMA_YARN || R(O_PHASE + s) == TAMA_FLEA)) return 1;
    return 0;
}
static void bg_pal3(uint8_t a, uint8_t b, uint8_t c) { W(0x036D, a); W(0x036E, b); W(0x036F, c); W(0x46, 1); }

static void tama_dropin(Obj *o)
{
    uint8_t *ram = en_stage_ram();
    o->hitbox = 0x5D; o->cls = 0x50;                      /* solid (flags $92), 32x32 */
    W(O_INBOX + o->slot, 0);
    if (o->phase == 0) {
        ram[0] = 0;
        int floor = (px(o->x) >> 8) == 0x0B ? 0x48 : 0x78;
        if (px(o->y) < floor) {
            if (o->vy == 0) o->vy = 0x55;
            en_gravity3(o); o->y += o->vy;
            en_anim_hold(o, 0xB0, 0);
            return;
        }
        o->y = (int32_t)floor << 8; o->vy = 0;
        en_anim(o, 0xB0, o->aux, 0);
        if (++o->aux < 8) return;                         /* anim_state 2, anim_frame 2 */
        bg_pal3(0x20, 0x37, 0x17);
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
            if (R(O_TYPE + s) && R(O_SPRBANK + s) == R(O_SPRBANK + o->slot) && R(O_VX + s) == 0x77 && R(O_PHASE + s) == 0)
                W(O_PHASE + s, TAMA_ACTIVE);
        o->phase = 1;
    }
    o->hidden = 1;                                        /* anim 0: not drawn, still solid */
}
static void tama_part(Obj *o)
{
    if (o->phase == TAMA_HIDDEN) { tama_hidden(o); return; }
    o->vx = 0; o->cls = 0; W(O_INBOX + o->slot, 0);
    en_anim(o, o->kd->type == 0x72 ? 0xCA : 0xCD, o->aux++ & 0xFF, 1);
}

/* yarn ball: bounces forever (lands -> 3.27 px/f up), 1 px/f, reverses on walls; 8 hp */
static void tama_yarn(Obj *o)
{
    if (!o->timer) { o->timer = 1; o->hp = 8; }
    o->cls = 0x10 | 3; o->hitbox = (uint8_t)en_hitbox(22, 20);
    en_anim_hold(o, 0xCF, 0);
    if (fall(o, 7, 8)) o->vy = -0x344;
    if (move_x_walls(o, 8, 7)) { o->vx = -o->vx; o->right = !o->right; }
    en_take_hits(o);
}
static void tama_a(Obj *o)
{
    if (o->phase == TAMA_YARN) { tama_yarn(o); return; }
    if (o->phase == TAMA_HIDDEN) { tama_hidden(o); return; }
    uint8_t *ram = en_stage_ram();
    o->vx = 0; o->right = 0;
    if (o->phase == TAMA_DYING) {                         /* main_penpen death part ($63) */
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        if (o->timer) { o->timer--; return; }
        static const int8_t dx[4] = {-16, 32, -24, 16}, dy[4] = {-16, 16, 16, -48};
        static const uint8_t pal[4][3] = {{0x20, 0x37, 0x17}, {0x10, 0x27, 0x07}, {0x0F, 0x17, 0x0F}, {0x0F, 0x0F, 0x0F}};
        int i = o->aux & 3;
        int j = en_spawn(o->stage, o->kd->type, px(o->x) + dx[i], px(o->y) + dy[i], 0);
        if (j >= 0) W(O_PHASE + j, TAMA_DYING + 1);
        bg_pal3(pal[i][0], pal[i][1], pal[i][2]);
        if (++o->aux >= 4) { o->fate = 2; return; }
        o->timer = 10;
        return;
    }
    if (o->phase == TAMA_DYING + 1) { o->fate = 5; return; }   /* an explosion ($71) of the death */
    o->cls = 0x10 | 8; o->hitbox = (uint8_t)en_hitbox(30, 20);
    if (en_take_hits(o) == 2) {
        o->fate = 0; o->hp = 0;
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
            if (s != o->slot && R(O_TYPE + s) && R(O_SPRBANK + s) == R(O_SPRBANK + o->slot)) kill_slot(s);
        o->phase = TAMA_DYING; o->timer = 0; o->aux = 0; o->hidden = 1; o->cls = 0;
        return;
    }
    if (o->phase == TAMA_ACTIVE) {                        /* state 0: anim frozen */
        en_anim_hold(o, 0xCB, 0);
        if (!tama_shots_alive(o) && !ram[0]) { o->phase = TAMA_FIRE; o->aux = 1; o->timer = 0; o->vy = 0; }
        return;
    }
    /* state 1: aux = anim counter, timer = cooldown, vy = volleys counted */
    if (o->timer) { o->timer--; en_anim_hold(o, 0xCB, 0); return; }
    int len = en_anim_len(o, 0xCB);
    if (o->aux >= len) {                                  /* anim wrapped: one volley */
        o->aux = 0;
        if (++o->vy >= 2) { o->phase = TAMA_ACTIVE; o->vy = 0; ram[0] = 1; en_anim_hold(o, 0xCB, 0); return; }
        o->timer = 60; en_anim_hold(o, 0xCB, 0); o->aux = 1;
        return;
    }
    en_anim(o, 0xCB, o->aux, 0);
    if (o->aux == 18) {                                   /* anim_state 2, anim_frame 0 */
        int x, y; en_player_pos(&x, &y);
        int r = x > px(o->x);
        int j = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), r);
        if (j >= 0) { W(O_PHASE + j, TAMA_YARN); en_set_speed(j, r ? 0x100 : -0x100, -0x400); }
    }
    o->aux++;
}

/* flea: 30 frames of free flight (gravity, no terrain), then hops: grounded for 30
 * frames, then jumps (5.66 px/f up, 0.94 px/f toward the player) every 60 grounded frames.
 * timer = flight timer, aux = grounded countdown. */
static void tama_flea(Obj *o)
{
    if (!o->aux) { o->aux = 30; o->hp = 1; }
    o->cls = 0x10 | 2; o->hitbox = (uint8_t)en_hitbox(10, 8);
    if (o->timer) {
        o->timer--;
        en_gravity3(o); en_move_free(o);
        en_anim_hold(o, 0xD0, 1);
    } else {
        int landed = fall(o, 3, 4);
        en_anim_hold(o, 0xD0, landed ? 0 : 1);
        if (landed) {
            if (--o->aux <= 0) {
                int x, y; en_player_pos(&x, &y);
                o->aux = 60; o->vy = -0x5A8; o->right = x > px(o->x); o->vx = o->right ? 0xF1 : -0xF1;
            }
        } else if (move_x_walls(o, 4, 3)) { o->vx = -o->vx; o->right = !o->right; }
    }
    en_take_hits(o);
}
static void tama_b(Obj *o)
{
    if (o->phase == TAMA_FLEA) { tama_flea(o); return; }
    if (o->phase == TAMA_HIDDEN) { tama_hidden(o); return; }
    uint8_t *ram = en_stage_ram();
    o->vx = 0; o->cls = 0; W(O_INBOX + o->slot, 0); o->right = 0;
    if (o->phase == TAMA_ACTIVE) {
        en_anim_hold(o, 0xCE, 0);
        if (!tama_shots_alive(o) && ram[0]) { o->phase = TAMA_FIRE; o->aux = 1; }
        return;
    }
    if (o->aux >= en_anim_len(o, 0xCE)) { o->phase = TAMA_ACTIVE; en_anim_hold(o, 0xCE, 0); return; }
    en_anim(o, 0xCE, o->aux, 0);
    if (o->aux == 18) {                                   /* anim_state 2: 3 fleas */
        static const int16_t k_v[3][2] = {{0x139, 0x344}, {0x155, 0x400}, {0x18C, 0x52A}};
        int x, y; en_player_pos(&x, &y);
        int r = x > px(o->x);
        for (int i = 2; i >= 0; --i) {
            int j = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), r);
            if (j < 0) break;
            W(O_PHASE + j, TAMA_FLEA); W(O_TIMER + j, 30);
            en_set_speed(j, r ? k_v[i][0] : -k_v[i][0], -k_v[i][1]);
        }
        ram[0] = 0;
    }
    o->aux++;
}

AiFn mm6_ai3_top(uint8_t mm3)
{
    switch (mm3) {
    case 0x20: return bolton;
    case 0x27: return top_platform;
    case 0x62: return komasaburo;
    case 0x72: case 0x75: return tama_part;
    case 0x73: return tama_a;
    case 0x76: return tama_b;
    case 0x77: return tama_dropin;
    default: return NULL;
    }
}
/* Palette animation $0B (bank $09) in the rooms using room data 1 (screens 0-3, 7-9,
 * 16-21): BG palette 3 = 31 31 21 / 31 36 21 / 31 39 21 / 31 30 21, every 5 frames.
 * en_stage_ram: [0] Tama's turn flag, [2] frame counter, [3] step. */
void mm6_tick3_top(void)
{
    uint8_t *ram = en_stage_ram();
    int page = R(0x57);
    if (!(page <= 3 || (page >= 7 && page <= 9) || (page >= 16 && page <= 21))) return;
    if (++ram[2] < 5) return;
    static const uint8_t k_c2[4] = {0x31, 0x36, 0x39, 0x30};
    ram[2] = 0; ram[3] = (ram[3] + 1) & 3;
    W(0x036D, 0x31); W(0x036E, k_c2[ram[3]]); W(0x036F, 0x21); W(0x46, 1);
}
