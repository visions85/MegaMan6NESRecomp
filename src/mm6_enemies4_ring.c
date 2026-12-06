/* MM4 enemies of Ring Man's stage (mm6_enemies_ai.h; owners of shared types:
 * tools/crossover/enemies/MM6_OBJECT_NOTES.md). This file owns $1A, $20-$23 (the
 * bridges), $30, $42 Eddie (also Dust, Dive, Skull), $64, $A1 (also Drill), $B7 (also
 * Dive). Numbers: mm4/src bank3A.asm ($1A $97E3, $30-$32 $9B07), bank3B.asm ($42/$44
 * $A2B9, $64 $ABD5, $A1 $B37E, $B7 $B780), bank3D.asm ($20-$23 $A000).
 *
 * MM4 conventions used below: ent_dir bits 1 right, 2 left, 4 down, 8 up (speeds are
 * magnitudes, the bits give the signs); 16-direction angles 0 = up, clockwise;
 * entity_track_player turns ent_angle one step toward the player per call.
 *
 * Also $24 (the pillar mid-boss of screens 5 / 11) with its $25 minions and $26 segments
 * (bank3D.asm $A33B-$A5CE): the machine is MM4 screen $1A drawn on the split layer
 * (mm6_layer4.h; MM6_OBJECT_NOTES.md section 10). */
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mm6_crossover4.h"
#include "mm6_layer4.h"
#include "mm6_weapons.h"
#include <stddef.h>
#include <stdlib.h>

/* ---- shared helpers ------------------------------------------------------ */
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int dy_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(y - px(o->y)); }
static int anim_tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }

/* entity_distance_calc ($F71E -> table $F776): the 16-direction angle from the object
 * to the player (8-bit distances, major/4 and major/2 against minor) */
static int angle_to_player(const Obj *o)
{
    static const uint8_t k_dir[8][3] = {{4, 5, 6}, {8, 7, 6}, {12, 11, 10}, {8, 9, 10},
                                        {4, 3, 2}, {0, 1, 2}, {12, 13, 14}, {0, 15, 14}};
    int x, y; en_player_pos(&x, &y);
    int dy = y - px(o->y), dx = x - px(o->x), f = 0;
    if (dy < 0) { dy = -dy; f |= 4; }
    if (dx < 0) { dx = -dx; f |= 2; }
    dx &= 0xFF; dy &= 0xFF;
    int maj = dx, min = dy;
    if (dx < dy) { maj = dy; min = dx; f |= 1; }
    int q = maj >> 2, sub = 0;
    if (q < min) { sub = 1; if ((q << 1) < min) sub = 2; }
    return k_dir[f][sub];
}
/* entity_track_player ($F7A6): one step of ent_angle toward the player */
static int track(const Obj *o, int angle)
{
    int d = ((angle + 8 - angle_to_player(o)) & 15) - 8;
    if (d > 0) --angle; else if (d < 0) ++angle;
    return angle & 15;
}
/* $F796: direction bits by angle */
static const uint8_t k_angle_dir[16] = {8, 9, 9, 9, 1, 5, 5, 5, 4, 6, 6, 6, 2, 10, 10, 10};
static void set_dir_speed(Obj *o, int dir, int mx, int my)
{
    o->vx = dir & 1 ? mx : dir & 2 ? -mx : 0;
    o->vy = dir & 4 ? my : dir & 8 ? -my : 0;
}
static int player_in_box(const Obj *o, int hx, int hy)
{
    int x, y; en_player_pos(&x, &y);
    return abs(x - px(o->x)) < hx && abs(y - px(o->y)) < hy;
}
/* Turn this object into one of MM6's own items (as mm6_enemies3_gemini.c) */
static void become_mm6_item(Obj *o, int t)
{
    size_t n = 0;
    uint8_t *prg = cyc_mod_prg_data_rw(&n);
    if (!prg || n < 0x7E000) { o->fate = 2; return; }
    int s = o->slot;
    W(O_TYPE + s, t);
    W(O_CONT_LO + s, prg[0x742C9 + t]); W(O_CONT_HI + s, prg[0x743C9 + t]);
    W(O_BANK + s, prg[0x744C9 + t]); W(O_SPRBANK + s, prg[0x745C9 + (t >> 4)]);
    W(O_INDEX + s, 0xFF); W(O_INBOX + s, 0);
    o->cls = 0; o->hitbox = 0; o->phase = o->timer = o->aux = 0; o->vx = o->vy = 0;
    o->hidden = 1; o->right = 0; o->fs = -1; o->hp = 0;
}

/* ---- $20-$23 self-drawing bridges (3D:$A000) ------------------------------
 * One routine; the type's variant and the MM4 screen pick an 8-byte record ($A257
 * bases by screen, $A26B records: +2 dormant X, +4 direction 1 right / 2 left,
 * +5 first cell (row << 4 | column), +6 cell count, +7 origin X).
 * DORMANT: an invisible head at the dormant X; the player standing on the bridge
 *   (shape = cell count: |dx| < $F9F4[n], |dy| < $F9B4[n], and above it) -> ERASE.
 * ERASE: the head walks from the origin at its spawn speed (codes 08-0B 1.60 px/f,
 *   0C-0E 2.00; 4 px/f off camera); at each next cell centre the cell is erased
 *   (MM4: its $0680 bit set, metatile 0 drawn; here mm6_crossover_switch, group 5);
 *   one centre past the last -> RESTORE (sub $4B unless $2A): back to the origin.
 * RESTORE: the same walk, drawing the cells back (mm6_crossover_unswitch); past the
 *   last -> DORMANT. While ERASE / RESTORE the head is a solid platform (flags bit1).
 * MM4 skips the player's crush check on this stage; here a cell the player is inside
 *   waits until he has left it.
 * Phase = state, timer = record + 1 (0 = not found yet), aux = cells done. Active
 * records are listed in en_stage_ram() so that the stage tick can restore the cells
 * of a bridge that disappeared halfway (off screen, the player's death). */
enum { BR_DORMANT, BR_ERASE, BR_RESTORE };
#define BR_NREC 25
static const uint8_t *br_rec(int r)
{
    const uint8_t *m = en_mm4();
    return m ? m + 0x3D * 0x2000u + (0xA26Bu - 0xA000u) + (unsigned)r * 8u : NULL;
}
static int br_find(const Obj *o)
{
    const uint8_t *m = en_mm4();
    if (!m) return -1;
    const uint8_t *base = m + 0x3D * 0x2000u + (0xA257u - 0xA000u);
    int v = o->kd->type & 3, x = px(o->x) & 0xFF, row = px(o->y) >> 4;
    for (int sc = 0; sc < 20; ++sc) {
        int r = base[sc] / 8 + v;
        if (r >= BR_NREC) continue;
        const uint8_t *c = br_rec(r);
        if (c[2] == x && c[5] >> 4 == row) return r;
    }
    return -1;
}
/* world px of cell i of a record on a page */
static void br_cell(const uint8_t *c, int page, int i, int *x, int *y)
{
    int col = (c[5] & 15) + (c[4] & 2 ? -i : i);
    *x = page * 256 + col * 16 + 8;
    *y = (c[5] >> 4) * 16 + 8;
}
static int player_in_cell(int cx, int cy)
{
    int x, y; en_player_pos(&x, &y);
    return abs(x - cx) < 8 + 8 && abs(y - cy) < 8 + PLAYER_FEET;
}
/* en_stage_ram: [0..5] this frame's active bridges (record + 1, page) x 3, [6..11] the
 * previous frame's */
static void br_mark(int rec, int page)
{
    uint8_t *r = en_stage_ram();
    for (int i = 0; i < 3; ++i)
        if (!r[2 * i] || (r[2 * i] == rec + 1 && r[2 * i + 1] == page)) { r[2 * i] = (uint8_t)(rec + 1); r[2 * i + 1] = (uint8_t)page; return; }
}
static int br_restore(int k, int rec, int page)
{
    const uint8_t *c = br_rec(rec);
    int left = 0;
    for (int i = 0; c && i < c[6]; ++i) {
        int x, y, on = 0;
        br_cell(c, page, i, &x, &y);
        int cell = mm6_crossover_cell_at(k, x, y, 5, &on);
        if (cell < 0 || !on) continue;
        if (player_in_cell(x, y)) { left = 1; continue; }
        mm6_crossover_unswitch(k, cell);
    }
    return left;
}
static void bridge(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    o->cls = 0;
    if (!o->timer) {
        int r = br_find(o);
        if (r < 0) { o->fate = 2; return; }
        o->timer = r + 1; o->phase = BR_DORMANT; o->aux = 0;
    }
    int rec = o->timer - 1;
    const uint8_t *c = br_rec(rec), *m = en_mm4();
    if (!c) { o->fate = 2; return; }
    int page = px(o->x) >> 8, n = c[6], step = c[4] & 2 ? -1 : 1;
    int sub = rec >= 17 ? 0x2A : 0x29;                    /* spawn codes 0C-0E: sub $2A, 2.00 px/f */
    int spd = rec >= 17 ? 0x200 : 0x199;
    o->right = 0;
    if (o->phase == BR_DORMANT) {
        o->x = (int32_t)(page * 256 + c[2]) << 8;
        en_anim(o, sub, R(0xF3), 1);
        int x, y; en_player_pos(&x, &y);
        int hx = m[0x7C000 + (0xF9F4 - 0xC000) + n], hy = m[0x7C000 + (0xF9B4 - 0xC000) + n];
        if (abs(x - px(o->x)) < hx && abs(y - px(o->y)) < hy && y < px(o->y)) {
            o->phase = BR_ERASE; o->aux = 0;
            o->x = (int32_t)(page * 256 + c[7]) << 8;
        }
        return;
    }
    br_mark(rec, page);
    o->cls = 0x50;                                        /* solid platform */
    o->hitbox = (uint8_t)en_hitbox(16, 16);
    en_anim(o, o->phase == BR_RESTORE && sub != 0x2A ? 0x4B : sub, R(0xF3), 1);
    int sx = px(o->x) - CAM_X;
    o->x += step * (sx < 0 || sx > 255 ? 0x400 : spd);    /* rushes off camera */
    int target = page * 256 + c[7] + step * 16 * (o->aux + 1), x = px(o->x);
    if (step > 0 ? x < target : x > target) return;
    if (o->aux >= n) {
        if (o->phase == BR_ERASE) { o->phase = BR_RESTORE; o->x = (int32_t)(page * 256 + c[7]) << 8; }
        else o->phase = BR_DORMANT;
        o->aux = 0;
        return;
    }
    int cx, cy, on = 0;
    br_cell(c, page, o->aux, &cx, &cy);
    int cell = mm6_crossover_cell_at(o->stage, cx, cy, 5, &on);
    if (o->phase == BR_ERASE) {
        if (cell >= 0 && !on) mm6_crossover_switch(o->stage, cell);
    } else if (cell >= 0 && on) {
        if (player_in_cell(cx, cy)) { o->x -= step * spd; return; }   /* wait: no crush */
        mm6_crossover_unswitch(o->stage, cell);
    }
    ++o->aux;
}
void mm6_tick4_ring(void)
{
    uint8_t *r = en_stage_ram();
    int k = 20;
    /* bridges active last frame but not this one: draw their cells back */
    for (int i = 0; i < 3; ++i) {
        int rec = r[6 + 2 * i] - 1, page = r[7 + 2 * i], live = 0;
        if (rec < 0) continue;
        for (int j = 0; j < 3; ++j) live |= r[2 * j] == rec + 1 && r[2 * j + 1] == page;
        if (!live && br_restore(k, rec, page)) br_mark(rec, page);   /* retry while the player is inside */
    }
    for (int i = 0; i < 6; ++i) { r[6 + i] = r[i]; r[i] = 0; }
}

/* ---- $1A aiming turret (3A:$97E3) ------------------------------------------
 * Every 8 frames (unless a recoil pose is held) it turns its aim one step toward the
 * player (straight up / down -> 1 / 15, 7 / 9 by facing), pose $98DD[aim].
 * IDLE: 60-frame rounds; at the end a 1-in-4 roll fires, the 3rd idle round always;
 * a volley is $98D5[rnd & 7] = 3,3,2,1,3,3,2,3 shots, 60 frames of wind-up, then one
 * every 30: recoil pose (+1) held 16 frames; shot $1B (sub $18, shape $8F: contact 2,
 * shots pass) at the muzzle ($9915 -> entity_spawn_offset), 2.00 px/f by aim.
 * phase bit0 = volley, bit4 = recoil pose; timer = var5; aux = angle | aim << 4;
 * vx = var1 (pose hold), vy = idle rounds / shots left (the turret never moves). */
#define TUR_SHOT 0x80
static const uint8_t k_tur_pose[16] = {0x00, 0x3A, 0x3C, 0x3E, 0x40, 0x42, 0x44, 0x46, 0x00, 0x46, 0x44, 0x42, 0x40, 0x3E, 0x3C, 0x3A};
static const int16_t k_tur_mag[8] = {0x000, 0x0C2, 0x16A, 0x1DB, 0x200, 0x1DB, 0x16A, 0x0C2};   /* $98ED/$9901 */
static const int8_t k_tur_muzzle[16][2] = {{0, 0}, {12, -20}, {20, -20}, {24, -12}, {24, 0}, {24, 8}, {20, 16}, {12, 20},
                                           {0, 0}, {-12, 20}, {-20, 16}, {-24, 8}, {-24, 0}, {-24, -12}, {-20, -20}, {-12, -20}};
static void turret_aim(Obj *o)
{
    if (o->vx > 0 && --o->vx > 0) return;
    int angle = track(o, o->aux & 15), aim = angle;
    if (aim == 0) aim = o->right ? 1 : 15;
    else if (aim == 8) aim = o->right ? 7 : 9;
    o->aux = angle | aim << 4;
    o->phase &= ~0x10;
    o->vx = 8;
}
static void turret_shot(Obj *o)
{
    o->cls = 0xD0 | 2;
    o->hitbox = (uint8_t)en_hitbox(8, 8);
    en_anim(o, 0x18, 0, 1);
    en_move_free(o);
    W(O_INBOX + o->slot, 0);
}
static void turret(Obj *o)
{
    if (o->phase == TUR_SHOT) { turret_shot(o); return; }
    if (!(o->phase & 0x40)) { en_face_player(o); o->phase = 0x40; o->timer = 0; o->vx = o->vy = 0; o->aux = 0; }
    o->cls = 0x10 | 4;
    turret_aim(o);
    if (!(o->phase & 1)) {                                /* IDLE */
        if (o->timer) --o->timer;
        else {                                            /* L_97EF: $E6 = $E4 + $E6, & 3 */
            int a = en_rng4_mix(0, 2, 2) & 3, forced = a && ++o->vy == 3;
            if (!a || forced) {                           /* L_9809: A + $E5 (+1: CMP #3 set the carry) */
                static const uint8_t k_volley[8] = {3, 3, 2, 1, 3, 3, 2, 3};
                o->vy = k_volley[(forced ? 4 + en_rng4(1) : en_rng4(1)) & 7];
                o->timer = 60; o->phase |= 1;
            } else o->timer = 60;
        }
    } else if (o->timer && !--o->timer) {                 /* VOLLEY: a shot */
        int aim = o->aux >> 4;
        o->phase |= 0x10;
        int s = en_spawn(o->stage, o->kd->type, px(o->x) + k_tur_muzzle[aim][0], px(o->y) + k_tur_muzzle[aim][1], 0);
        if (s >= 0) {
            Obj t = {0};
            set_dir_speed(&t, k_angle_dir[aim], k_tur_mag[aim & 7], k_tur_mag[(aim + 4) & 7]);
            en_set_speed(s, t.vx, t.vy);
            W(O_PHASE + s, TUR_SHOT);
        }
        o->vx = 16; o->timer = 30;
        if (--o->vy <= 0) { o->vy = 0; o->timer = 0; o->phase &= ~1; o->aux &= 15; }
    }
    int aim = o->aux >> 4;
    en_anim(o, k_tur_pose[aim] + (o->phase & 0x10 ? 1 : 0), R(0xF3), 1);
    en_take_hits(o);
}

/* ---- $64 slow homing drifter (3B:$ABD5) ------------------------------------
 * Spawned moving 1.00 px/f toward the player; every 8th frame (counter in ent_hp)
 * it turns one step toward him and takes the quarter-sine speeds ($AC01: 0, .25,
 * .35, .43, .50 per axis) for that frame without moving; else it moves, through walls.
 * phase 1 = started, timer = counter, aux = angle. */
static void drifter(Obj *o)
{
    static const int16_t k_sin[8] = {0x00, 0x40, 0x5A, 0x6E, 0x80, 0x6E, 0x5A, 0x40};
    if (!o->phase) { en_face_player(o); o->vx = o->right ? 0x100 : -0x100; o->vy = 0; o->timer = 0; o->aux = 0; o->phase = 1; }
    o->cls = 0x10 | 4;
    en_anim(o, 0x97, R(0xF3), 1);
    o->timer = (o->timer + 1) & 0xFF;
    if (!(o->timer & 7)) {
        int a = track(o, o->aux);
        o->aux = a;
        set_dir_speed(o, k_angle_dir[a], k_sin[a & 7], k_sin[(a + 4) & 7]);
        if (o->vx) o->right = o->vx > 0;
    } else en_move_free(o);
    en_take_hits(o);
}

/* ---- $A1 charging walker (3B:$B37E) -----------------------------------------
 * WALK (sub $67, shape $CD): gravity (v$08: y+12, x -11/0/+11); on the ground walks
 *   1.00 px/f (h$14: x+-12, y -11/0/+11), turns at walls; the player within 48 px ->
 *   10 frames of wind-up (anim held), then DASH: face him, sub $68, shape $8D (shots
 *   bounce), 2.00 px/f for 32 frames, a 30-frame pause, turn, 32 frames more; then
 *   WALK again at 1.00 facing him.
 * phase 0 walk / 1 dash, timer = wind-up (walk) or leg (dash), aux = dashes left
 * (bits 0-1, 3 = -1) | pause << 2. */
static void charger(Obj *o)
{
    static const int8_t k_xs[3] = {-11, 0, 11}, k_ys[3] = {-11, 0, 11};
    if (!(o->phase & 0x40)) { en_face_player(o); o->phase = 0x40; o->timer = 0; o->aux = 0; }
    if (!(o->phase & 1)) {                                /* WALK */
        o->cls = 0x10 | 4;
        if (o->timer) {
            en_anim_hold(o, 0x67, 0);                     /* wind-up: anim held */
            if (!--o->timer) {
                o->phase |= 1; o->aux = 1; o->timer = 32;
                en_face_player(o);
                o->cls = 0x60 | 4;
            }
            en_take_hits(o);
            return;
        }
        en_anim(o, 0x67, R(0xF3), 1);
        if (en_fall4(o, 12, -12, k_xs, 3)) {
            o->vx = o->right ? 0x100 : -0x100;
            if (en_walk4(o, 12, k_ys, 3)) o->right ^= 1;
            else if (dx_player(o) < 48) o->timer = 10;
        }
        en_take_hits(o);
        return;
    }
    o->cls = 0x60 | 4;                                    /* DASH: shape $8D */
    en_anim(o, 0x68, R(0xF3), 1);
    int pause = o->aux >> 2, left = o->aux & 3;
    if (pause) {
        if (--pause) { o->aux = left | pause << 2; en_take_hits(o); return; }
        o->aux = left; o->timer = 32; o->right ^= 1;
    }
    if (en_fall4(o, 12, -12, k_xs, 3)) {
        o->vx = o->right ? 0x200 : -0x200;
        if (en_walk4(o, 12, k_ys, 3)) o->right ^= 1;
        else if (!--o->timer) {
            left = (left - 1) & 3;
            if (left == 3) { o->phase &= ~1; o->timer = 0; o->aux = 0; en_face_player(o); o->cls = 0x10 | 4; }
            else o->aux = left | 30 << 2;
        }
    }
    en_take_hits(o);
}

/* ---- $B7 floor skater (3B:$B780) --------------------------------------------
 * 0.75 px/f, 2.00 while the player is level with it (|dy| < 8); gravity (v$0E:
 * y+8, x -7/+7); turns where the floor ahead (the probe point on its side) is not
 * solid, and at walls (h$18: x+-8, y -7/+7). The sprite never flips.
 * aux: bit0 = moving left, bit7 = started. */
static void skater(Obj *o)
{
    static const int8_t k_xs[2] = {-7, 7}, k_ys[2] = {-7, 7};
    if (!(o->aux & 0x80)) { en_face_player(o); o->aux = 0x80 | (o->right ? 0 : 1); }
    o->cls = 0x10 | 2;
    en_anim(o, 0xA9, R(0xF3), 1);
    int mag = dy_player(o) < 8 ? 0x200 : 0xC0, left = o->aux & 1;
    en_fall4(o, 8, -8, k_xs, 2);
    int turn = !en_solid(en_tile_here(o, left ? -7 : 7, 8));
    if (!turn) { o->vx = left ? -mag : mag; turn = en_walk4(o, 8, k_ys, 2); }
    if (turn) o->aux ^= 1;
    o->right = 0;
    en_take_hits(o);
}

/* ---- $42 Eddie (3B:$A2B9) and $44 his tossed item (3B:$A3D5) ----------------
 * WALK (sub $5A): gravity (v$0E: y+8, x -7/+7); on the ground walks 1.00 px/f (h$22:
 *   x+-8, y -9/0/+7), turns at walls; the player within 32 px -> REAR (sub $59: 8
 *   frames x3): its anim phase 4 tosses the item (and skips to phase 5), phase 7 ->
 *   WAIT (sub $58) 80 frames -> FLY (sub $6D, held at phase 4): rises accelerating
 *   0.25 px/f each frame until off the top.
 * Item: sub $A3B5[rnd & 15] (life / weapon energy / 1-up), from 12 px above him,
 *   1.00 px/f forward, 4.00 up, gravity (v$0E); a wall stops it horizontally; on
 *   landing (or touching the player) it becomes MM6's own item.
 * phase: 0 walk, 1 rear, 2 wait, 3 fly, $80 item; timer = anim counter / wait;
 * aux = item sub (item). */
enum { ED_WALK, ED_REAR, ED_WAIT, ED_FLY, ED_ITEM = 0x80 };
static void eddie_item(Obj *o)
{
    static const int8_t k_xs[2] = {-7, 7}, k_ys[2] = {-7, 7};
    o->cls = 0; o->right = 0;
    W(O_INBOX + o->slot, 0);
    en_anim(o, o->aux, o->timer++, 1);
    int t;
    switch (o->aux) { case 0x1A: t = 0x39; break; case 0x1C: t = 0x4A; break; case 0x1E: t = 0x37; break; default: t = 0x1D; }
    if (player_in_box(o, 16, 20)) { become_mm6_item(o, t); return; }
    if (en_fall4(o, 8, -8, k_xs, 2) == 1) { become_mm6_item(o, t); return; }
    if (o->vx && en_walk4(o, 8, k_ys, 2)) o->vx = 0;
}
static void eddie(Obj *o)
{
    static const int8_t k_xs[2] = {-7, 7}, k_ys[3] = {-9, 0, 7};
    static const uint8_t k_item[16] = {0x1E, 0x1F, 0x1C, 0x1A, 0x1A, 0x1C, 0x1E, 0x1F, 0x1C, 0x1A, 0x1F, 0x1C, 0x1A, 0x1E, 0x1C, 0x1A};
    if (o->phase == ED_ITEM) { eddie_item(o); return; }
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (!(o->aux & 0x80)) { en_face_player(o); o->aux = 0x80; }
    switch (o->phase) {
    case ED_WALK:
        en_anim(o, 0x5A, R(0xF3), 1);
        if (!en_fall4(o, 8, -8, k_xs, 2)) break;
        o->vx = o->right ? 0x100 : -0x100;
        if (en_walk4(o, 8, k_ys, 3)) o->right ^= 1;
        if (dx_player(o) < 32) { o->phase = ED_REAR; o->timer = 0; o->vx = 0; }
        break;
    case ED_REAR: {
        int d = anim_tick(o, 0x59), t = o->timer++;
        en_anim(o, 0x59, t, 0);
        if (t == 4 * d) {                                 /* phase 4: toss */
            o->timer = 5 * d;
            int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) - 12, o->right);
            if (s >= 0) {
                en_set_speed(s, o->right ? 0x100 : -0x100, -0x400);
                W(O_PHASE + s, ED_ITEM); W(O_AUX + s, k_item[en_rng4_mix(1, 3, 3) & 15]);   /* $E7 = $E5 + $E7 */
            }
        } else if (t >= 7 * d) { o->phase = ED_WAIT; o->timer = 80; o->vy = 0; }
        break;
    }
    case ED_WAIT:
        en_anim(o, 0x58, 80 - o->timer, 1);
        if (!--o->timer) { o->phase = ED_FLY; o->timer = 0; }
        break;
    case ED_FLY: {
        int d = anim_tick(o, 0x6D);
        if (o->timer < 4 * d) ++o->timer;
        en_anim(o, 0x6D, o->timer, 0);
        o->vy -= 0x40;
        o->y += o->vy;
        break;
    }
    }
}

/* ---- $30 swarm hive, $31 core, $32 bits (3A:$9B07 / $9B56 / $9C33) -------------
 * HIVE (sub $52, shape $93: contact 8, shots bounce): 121 frames, then OPEN (sub $53,
 *   faces the player, shape $C2: shootable) and the core comes out (sub $54, shape
 *   $82: contact 8, shots pass), then nothing more.
 * CORE: at tick 4 of its anim phase 0 it sends six bits (offsets $9C0F, speeds and
 *   directions $9C15-$9C2D: 6.93 px/f sideways and/or 8.00 / 4.00 vertical) for a
 *   random 6/10/16/16 frames out and as many back, and SLEEPS (inert: no contact);
 *   the first bit home deletes itself and wakes it at anim phase 1, tick 0; at tick 4
 *   the core goes and the hive closes (sub $52, shape $93, its 121 frames again).
 * phase: 0 closed, 1 open; $80 core out, $81 asleep, $82 closing; $C0 | dir bit:
 * timer = frames left, aux = duration (bit 7: returning). */
enum { HV_CLOSED, HV_OPEN, HV_CORE = 0x80, HV_SLEEP, HV_CLOSE, HV_BIT = 0xC0 };
static int find_same(const Obj *o, int phase)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == phase) return s;
    return -1;
}
static void hive_bit(Obj *o)
{
    o->cls = 0xD0 | 4;
    o->hitbox = (uint8_t)en_hitbox(24, 24);
    o->right = 0;
    en_anim(o, 0x55, 0, 1);
    W(O_INBOX + o->slot, 0);
    en_move_free(o);
    if (--o->timer > 0) return;
    if (!(o->aux & 0x80)) { o->aux |= 0x80; o->timer = o->aux & 0x7F; o->vx = -o->vx; o->vy = -o->vy; return; }
    o->fate = 2;
    int s = find_same(o, HV_SLEEP);
    if (s >= 0) { W(O_PHASE + s, HV_CLOSE); W(O_TIMER + s, 0); }
}
static void hive_core(Obj *o)
{
    o->right = 0;
    o->hitbox = (uint8_t)en_hitbox(24, 16);
    W(O_INBOX + o->slot, 0);
    int d = anim_tick(o, 0x54);
    if (o->phase == HV_SLEEP) { o->cls = 0; en_anim_hold(o, 0x54, 0); return; }
    o->cls = 0xD0 | 8;
    int t = o->timer++;
    if (o->phase == HV_CLOSE) {
        en_anim(o, 0x54, d + t, 0);
        if (t != 4) return;
        o->fate = 2;
        int s = find_same(o, HV_OPEN);
        if (s >= 0) { W(O_PHASE + s, HV_CLOSED); W(O_TIMER + s, 0); }
        return;
    }
    en_anim(o, 0x54, t, 0);
    if (t != 4) return;
    static const uint8_t k_dur[4] = {6, 10, 16, 16};
    static const int8_t k_off[6][2] = {{0, -16}, {16, -8}, {16, 8}, {0, 16}, {-16, -8}, {-16, 8}};   /* $9C0F: 02 0B 0C 0F 0D 0E */
    static const int16_t k_vx[6] = {0, 0x6ED, 0x6ED, 0, 0x6ED, 0x6ED}, k_vy[6] = {0x800, 0x400, 0x400, 0x800, 0x400, 0x400};
    static const uint8_t k_dir6[6] = {8, 9, 5, 4, 6, 10};
    int dur = k_dur[en_rng4_mix(1, 3, 3) & 3];                /* $E7 = $E5 + $E7 -> $9B52 */
    o->phase = HV_SLEEP; o->timer = 0;
    for (int i = 5; i >= 0; --i) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x) + k_off[i][0], px(o->y) + k_off[i][1], 0);
        if (s < 0) break;
        Obj b = {0};
        set_dir_speed(&b, k_dir6[i], k_vx[i], k_vy[i]);
        en_set_speed(s, b.vx, b.vy);
        W(O_PHASE + s, HV_BIT); W(O_TIMER + s, dur); W(O_AUX + s, dur);
    }
}
static void hive(Obj *o)
{
    if (o->phase >= HV_BIT) { hive_bit(o); return; }
    if (o->phase >= HV_CORE) { hive_core(o); return; }
    if (o->phase == HV_CLOSED) {
        o->cls = 0x60 | 8;                                /* shape $93 */
        o->right = 0;
        en_anim(o, 0x52, o->aux++, 1);
        if (++o->timer >= 121) {
            o->phase = HV_OPEN; o->timer = 0;
            en_face_player(o);
            int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), 0);
            if (s >= 0) W(O_PHASE + s, HV_CORE);
        }
    } else {
        o->cls = 0x10 | 8;                                /* shape $C2 */
        en_anim(o, 0x53, o->timer++, 1);
    }
    en_take_hits(o);
}

/* ---- $24 pillar mid-boss, $25 minions, $26 segments (3D:$A33B-$A5CE) ----------
 * Placed on screens 5 / $0B at (184, 220), sub $0C, inert, with a $80 sub $0D part at
 * (184, $44) (the framework's placer, woken at the landing) and five $26 segments at
 * (184, 117 + 16 i): invisible solid platforms (20 x 20) that make the pillar.
 * WAIT (MM4 waits for its redraw of screen $1A, ~16 frames; here also for the camera to
 *   settle on the room), the player frozen (state 9) until the fight.
 * RISE: game mode 1 (the split, line = y - 36); inert, 0.5 px/f up until y $44, then
 *   sub $5B at y 0.
 * DROP: gravity (from 1 px/f, + 0.25, cap 7) to y $44 (the split line stays where the
 *   rise left it); anim phase 3 -> sub $0C, BG palette 0 = $A59D (20 22 13), the part wakes.
 * BOB: y +1 x3, -1 x3 (part along), then FIGHT and the player is free.
 * FIGHT: at the first frame of anim phases 6 / 8 a $25 minion at offset $10 (-18, +12)
 *   unless 2 are out. Each segment (slot order $15..$11 = ours, rising): breaking and
 *   at anim phase 5 -> recycle; below y $B6 -> raise; else player shots touching it
 *   (weapon range 10 x 10 + the shot's) are used up and add $A5B5[weapon] (+1 for a
 *   full charge); 2 -> break (sub $17, a $24 child shows it).
 *   Recycle: boss y += 16 (part too), the segment to boss y + $71, segments above the
 *   broken one +16, rise delay 120. Raise: after the delay, while the segment is not
 *   below the screen and above $C6, the segments, part and boss go up 1 px.
 * The boss itself: hp 16, contact 4, 100 x 68 (shape $D8), MM4's weapon table. Death
 *   (transform $4B, 3D:$AA67): every enemy removed, game mode 0 (the layer goes), slot
 *   $16 (the rider, at the boss) becomes the $3C spawner (3A:$9FE8): at once and then
 *   every 6 frames a $3B multi-explosion (3A:$9F85) with sound $28 at offsets $25-$28,
 *   $1C (5 in all); each $3B plays $28 too and lays a chain of 9 debris blasts (type
 *   $80 sub $62, harmless) at offsets $9FDF (1, then 2 every 2 frames). Offsets are
 *   entity_spawn_offset's tables (fixed $F50B x, $F5DB y), read from the MM4 PRG.
 *   MM4's $28 is MM6's $36 (the same effect data: packets, gates, notes, loop; the
 *   instruments byte-equal).
 * Minion $25: hp 1, contact 2, 12 x 12, 2.00 px/f left; a 320-frame life during which
 *   every 8th frame it turns one step toward the player (velocity set 0, 2.00 px/f) and
 *   takes pose $A5A5[angle]; afterwards it keeps flying; deleted off screen.
 * Display: layer = screen $1A; two mod-written splits (mm6_layer4.h) as MM4's chain: from
 *   line S + 1 the layer at px 34 (MM4's $2880 = row 4 + 2, x 0), from line 192 the stage at
 *   px 194 (MM4's $2300 at its line $BE, x 0). Above S + 1 the room's own screen, untouched.
 * RAM: boss phase = state, timer = anim clock / wait, aux = bob counter, vy = fall
 *   speed; segment phase bit0 started, bit1 breaking, timer = break clock / rise delay,
 *   aux = damage, vy = its true y (it can be below the screen; drawn at most at 247);
 *   children (boss type) phase $80 | angle new minion, $C0 | angle minion (life =
 *   aux:timer), $90 break (aux = segment slot), $A0 death spawner ($3C), $B0 | started
 *   $3B (aux = chain stage, timer = wave delay), $D0 debris (timer = anim clock);
 *   en_stage_ram [12] segment type, [14] split line. */
enum { PL_CAM, PL_WAIT, PL_RISE, PL_DROP, PL_BOB, PL_FIGHT };
enum { PR_MINION = 0x80, PR_BREAK = 0x90, PR_DEATH = 0xA0, PR_BLAST = 0xB0, PR_MINION_ON = 0xC0, PR_DEBRIS = 0xD0 };
enum { PL_RAM_SEG = 12, PL_RAM_LINE = 14 };
#define PL_SCREEN 0x1A
void mm6x4_bg_row(int k, int row, const uint8_t c[3]);
static void freeze_player(void)
{
    W(0x42, 0); W(0x43, 0); W(0x9A, 0);
    W(0x40, 0); W(0x41, 0); W(0x99, 0); W(0x9E, 0);
}
static uint8_t rom3d(unsigned a) { const uint8_t *m = en_mm4(); return m ? m[0x3D * 0x2000u + (a - 0xA000u)] : 0; }
static int is_seg(int s) { uint8_t t = en_stage_ram()[PL_RAM_SEG]; return t && R(O_TYPE + s) == t; }
static int seg_y(int s)
{
    if (!(R(O_PHASE + s) & 1)) return R(O_Y + s);
    return (int16_t)(R(O_VY + s) << 8 | R(O_VYSUB + s));
}
static void seg_set_y(int s, int y)
{
    W(O_VY + s, y >> 8); W(O_VYSUB + s, y); W(O_PHASE + s, R(O_PHASE + s) | 1);
    W(O_Y + s, y > 247 ? 247 : y < 0 ? 0 : y); W(O_YSUB + s, 0);
}
static int pl_rider(const Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) && R(O_TYPE + s) != R(O_TYPE + o->slot) && !is_seg(s) &&
            R(O_AUX + s) == 0x0D && abs(px(en_get_x(s)) - px(o->x)) < 2) return s;
    return -1;
}
static void pl_set_rider(const Obj *o, int y)
{
    int s = pl_rider(o);
    if (s >= 0) { W(O_Y + s, y); W(O_YSUB + s, 0); }
}
/* the five segments, highest slot first (MM4 walks $15 down to $11) */
static int pl_segs(const Obj *o, int out[5])
{
    int n = 0;
    for (int s = LAST_SLOT; s >= FIRST_SLOT && n < 5; --s)
        if (is_seg(s) && abs(px(en_get_x(s)) - px(o->x)) < 2) out[n++] = s;
    return n;
}
static int pl_count(const Obj *o, int role)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && (R(O_PHASE + s) & 0xB0) == role) ++n;
    return n;
}
static void pl_layer(const Obj *o)
{
    int S = en_stage_ram()[PL_RAM_LINE];
    if (S < 2) S = 2;
    if (S > 189) S = 189;
    Mm6x4Layer l = {.top = 0, .y = 0, .screen = PL_SCREEN, .nsplit = 2,
                    .split = {{.line = (uint8_t)(S + 1), .layer = 1, .y = 34, .x = 0},
                              {.line = 192, .layer = 0, .y = 194, .x = 0}}};
    mm6x4_layer(o->stage, &l);
}
static void pl_line(Obj *o) { en_stage_ram()[PL_RAM_LINE] = (uint8_t)(px(o->y) - 0x24); }
/* a player shot touching segment s: used up, its $A5B5 damage (-1 = none) */
static int pl_shot(int s)
{
    int x = px(en_get_x(s)), y = R(O_Y + s);
    for (int w = 1; w <= 3; ++w) {
        uint8_t v = R(O_CLASS + w);
        if (!R(O_TYPE + w) || !v) continue;
        if (abs(px(en_get_x(w)) - x) >= 10 + 6 || abs(px(en_get_y(w)) - y) >= 10 + 4) continue;
        int k = v >> 4, d;
        if (k == 1) d = rom3d(0xA5B5) + ((v & 15) >= 3);              /* charged sub $23: +1 */
        else if (k == 0xE) { int i = mm6_weapons_mm4_index(); d = i >= 0 && i < 16 ? rom3d(0xA5B5u + (unsigned)i) : 1; }
        else d = (k == 0x9 || k == 0xC) ? 0 : 1;
        W(O_TYPE + w, 0); W(O_INDEX + w, 0xFF); W(O_HP + w, 0xFF);
        return d;
    }
    return -1;
}
static void pl_recycle(Obj *o, int s, int segs[5], int n)
{
    int old = seg_y(s);
    W(O_PHASE + s, R(O_PHASE + s) & ~2); W(O_TIMER + s, 120);
    o->y += 16 << 8;
    pl_set_rider(o, px(o->y));
    seg_set_y(s, px(o->y) + 0x71);
    for (int i = 0; i < n; ++i) {
        int t = segs[i], y = seg_y(t);
        if (t != s && y < 256 && y < old) seg_set_y(t, y + 16);
    }
}
static void pl_raise(Obj *o, int s, int segs[5], int n)
{
    int d = R(O_TIMER + s);
    if (d) { W(O_TIMER + s, --d); if (d) return; }
    int y = seg_y(s);
    if (y >= 256 || y >= 0xC6) return;
    for (int i = 0; i < n; ++i) seg_set_y(segs[i], seg_y(segs[i]) - 1);
    o->y -= 1 << 8;
    pl_set_rider(o, px(o->y));
}
static void pl_segments(Obj *o)
{
    int segs[5], n = pl_segs(o, segs);
    for (int i = 0; i < n; ++i) {
        int s = segs[i], ph = R(O_PHASE + s);
        if (ph & 2) {
            int d = anim_tick(o, 0x17);
            if (R(O_TIMER + s) >= 5 * d) { pl_recycle(o, s, segs, n); continue; }
        }
        int y = seg_y(s);
        if (y >= 0xB6) { if (!(ph & 2)) pl_raise(o, s, segs, n); continue; }
        int dmg;
        while ((dmg = pl_shot(s)) >= 0) {
            int a = R(O_AUX + s) + dmg;
            if (a < 2) { W(O_AUX + s, a); continue; }
            W(O_AUX + s, 0);
            W(O_PHASE + s, R(O_PHASE + s) | 2); W(O_TIMER + s, 0);
            int c = en_spawn(o->stage, o->kd->type, px(o->x), y, 0);
            if (c >= 0) { W(O_PHASE + c, PR_BREAK); W(O_AUX + c, s); W(O_TIMER + c, 0); }
            break;
        }
    }
}
/* entity_spawn_offset (fixed $F49C): a child of role `role` at the offset of table entry i
 * (x $F50B, y $F5DB; signed, the screen bytes $F573 / $F643 are their sign) */
static int pl_spawn_off(const Obj *o, int i, int role)
{
    const uint8_t *m = en_mm4();
    int dx = m ? (int8_t)m[0x3F * 0x2000u + 0x150Bu + (unsigned)i] : 0, dy = m ? (int8_t)m[0x3F * 0x2000u + 0x15DBu + (unsigned)i] : 0;
    int c = en_spawn(o->stage, o->kd->type, px(o->x) + dx, px(o->y) + dy, 0);
    if (c >= 0) { W(O_PHASE + c, role); W(O_TIMER + c, 0); W(O_AUX + c, 0); }
    return c;
}
static void pl_die(Obj *o)
{
    int t = R(O_TYPE + o->slot), r = pl_rider(o);
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && (R(O_TYPE + s) == t || is_seg(s) || s == r)) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); }
    int c = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), 0);
    if (c >= 0) { W(O_PHASE + c, PR_DEATH); W(O_TIMER + c, 0); W(O_AUX + c, 0); }
    o->fate = 2;
}
static void pl_child(Obj *o)
{
    int role = o->phase & 0xF0;
    W(O_INBOX + o->slot, 0);
    if (role == PR_MINION || role == PR_MINION_ON) {
        static const int16_t k_mag[8] = {0x000, 0x0C3, 0x16A, 0x1D9, 0x200, 0x1D9, 0x16A, 0x0C3};
        int a = o->phase & 15;
        if (role == PR_MINION) { o->hp = 1; o->phase = PR_MINION_ON | a; }
        o->cls = 0x10 | 2;
        o->hitbox = (uint8_t)en_hitbox(12, 12);
        int life = o->aux << 8 | o->timer;
        if (life) {
            --life;
            if (!(life & 7)) {
                a = track(o, a);
                o->phase = PR_MINION_ON | a;
                set_dir_speed(o, k_angle_dir[a], k_mag[a & 7], k_mag[(a + 4) & 7]);
            }
            o->timer = life & 0xFF; o->aux = life >> 8;
        }
        if (o->vx) o->right = o->vx > 0;
        en_anim(o, rom3d(0xA5A5u + (unsigned)a), R(0xF3), 1);
        en_move_free(o);
        en_take_hits(o);
        return;
    }
    o->cls = 0;
    if (role == PR_BREAK) {                               /* sub $17 on the segment */
        int s = o->aux;
        o->right = 0;
        en_anim(o, 0x17, o->timer, 0);
        if (s >= FIRST_SLOT && s <= LAST_SLOT && is_seg(s)) o->y = (int32_t)R(O_Y + s) << 8;
        if (++o->timer > 5 * anim_tick(o, 0x17)) o->fate = 2;
        return;
    }
    o->hidden = 1;
    if (role == PR_DEATH) {                               /* $3C: five $3B, 6 frames apart */
        static const uint8_t k_off[5] = {0x25, 0x26, 0x27, 0x28, 0x1C};   /* $A02B */
        if (o->timer && --o->timer) return;
        if (pl_spawn_off(o, k_off[o->aux], PR_BLAST) < 0) return;          /* no slot: again next frame */
        SOUND(0x36);
        o->timer = 6;
        if (++o->aux >= 5) o->fate = 2;
        return;
    }
    if (role == PR_BLAST) {                               /* $3B: 9 debris blasts, 1 then 2 per 2 frames */
        static const uint8_t k_off[9] = {0x1C, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x02, 0x0F};   /* $9FDF */
        if (!(o->phase & 1)) { o->phase |= 1; SOUND(0x36); }
        int n = 1;
        if (o->timer) { if (--o->timer) return; n = 2; }
        for (int i = 0; i < n && o->aux < 9; ++i) {
            if (pl_spawn_off(o, k_off[o->aux], PR_DEBRIS) < 0) return;   /* no slot: 1 more next frame */
            ++o->aux;
        }
        o->timer = 2;
        if (o->aux >= 9) o->fate = 2;
        return;
    }
    o->hidden = 0;                                        /* PR_DEBRIS: type $80 sub $62 once */
    en_anim(o, 0x62, o->timer, 0);
    if (++o->timer >= en_anim_len(o, 0x62)) o->fate = 2;
}
static void segment(Obj *o)
{
    if (!(o->phase & 1)) { o->phase |= 1; o->vy = px(o->y); o->aux = 0; o->timer = 0; }
    en_stage_ram()[PL_RAM_SEG] = R(O_TYPE + o->slot);
    o->hidden = 1;
    o->cls = 0x50;
    o->hitbox = (uint8_t)en_hitbox(20, 20);
    W(O_INBOX + o->slot, 0);
    if (o->phase & 2) o->timer = (o->timer + 1) & 0xFF;
}
static void pillar(Obj *o)
{
    if (o->phase & 0x80) { pl_child(o); return; }
    o->right = 0;
    o->hitbox = (uint8_t)en_hitbox(100, 68);
    if (o->phase < PL_DROP) { o->cls = 0; o->hidden = 1; W(O_INBOX + o->slot, 0); }
    else o->cls = 0x10 | 4;
    if (o->phase < PL_FIGHT) freeze_player();
    switch (o->phase) {
    case PL_CAM:                                          /* the room scrolled in */
        if (CAM_X == (px(o->x) & ~0xFF)) { o->phase = PL_WAIT; o->timer = 16; }
        return;
    case PL_WAIT:                                         /* MM4's redraw of screen $1A */
        if (--o->timer > 0) return;
        o->phase = PL_RISE; pl_line(o);
        break;
    case PL_RISE:
        o->y -= 0x80;
        if (px(o->y) == 0x44) { o->phase = PL_DROP; o->y = 0; o->vy = 0x100; o->timer = 0; }
        else pl_line(o);
        break;
    case PL_DROP: {
        int d = anim_tick(o, 0x5B);
        if (o->vy) {                                      /* falling (0 = landed) */
            o->y += o->vy; o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
            if (px(o->y) <= 0x44) { en_anim_hold(o, 0x5B, 0); o->timer = 0; break; }
            o->vy = 0;
        }
        o->y = 0x44 << 8;
        en_anim(o, 0x5B, o->timer, 0);
        if (o->timer++ < 3 * d) break;
        static const uint8_t k_pal[3] = {0x20, 0x22, 0x13};
        uint8_t c[3];
        for (int i = 0; i < 3; ++i) c[i] = rom3d(0xA59Eu + (unsigned)i);
        mm6x4_bg_row(o->stage, 0, c[0] ? c : k_pal);
        en4_placers_on(o->stage);
        o->phase = PL_BOB; o->aux = 0; o->timer = 0;
        pl_line(o);
        break;
    }
    case PL_BOB:
        en_anim_hold(o, 0x0C, 0);
        o->y += (o->aux++ < 3 ? 1 : -1) << 8;
        pl_set_rider(o, px(o->y));
        pl_line(o);
        if (o->aux == 6) { o->phase = PL_FIGHT; o->timer = 0; }
        break;
    case PL_FIGHT: {
        int d = anim_tick(o, 0x0C), len = en_anim_len(o, 0x0C), t = o->timer;
        en_anim(o, 0x0C, t, 1);
        if (d && (t == 6 * d || t == 8 * d) && pl_count(o, PR_MINION) < 2) {
            int s = en_spawn(o->stage, o->kd->type, px(o->x) - 18, px(o->y) + 12, 0);
            if (s >= 0) { en_set_speed(s, -0x200, 0); W(O_PHASE + s, PR_MINION | 0x0C); W(O_TIMER + s, 0x40); W(O_AUX + s, 0x01); }
        }
        o->timer = len > 0 ? (t + 1) % len : 0;
        pl_segments(o);
        pl_line(o);
        break;
    }
    }
    if (o->phase >= PL_RISE) pl_layer(o);
    if (o->phase >= PL_DROP && en_take_hits(o) == 2) pl_die(o);
}

AiFn mm6_ai4_ring(uint8_t mm4)
{
    switch (mm4) {
    case 0x1A: return turret;
    case 0x20: case 0x21: case 0x22: case 0x23: return bridge;
    case 0x24: return pillar;
    case 0x26: return segment;
    case 0x30: return hive;
    case 0x42: return eddie;
    case 0x64: return drifter;
    case 0xA1: return charger;
    case 0xB7: return skater;
    default: return NULL;
    }
}
