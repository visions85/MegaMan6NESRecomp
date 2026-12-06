/* MM4 enemies of Drill Man's stage (mm6_enemies_ai.h; owners of shared types:
 * tools/crossover/enemies/MM6_OBJECT_NOTES.md). This file owns $50 / $56 / $5C
 * (the Met routine 3B:$A558; $56 / $5C also in Dust), $46 (also Dust, Dive),
 * and Drill's own $40, $5B, $6D, $B0. Drill's $10 and $8E are in
 * mm6_enemies4_pharaoh.c, $A1 in mm6_enemies4_ring.c.
 *
 * Met ($50) is the reference for the MM4 AI files: phases in RAM, MM4 anims by
 * MM4 anim id (sub-type), MM4's "step moment" (ent_var3 == ticks) as a frame
 * count, a child ($51, its spread shot) spawned as the parent's type and told
 * apart by phase, MM4 speeds converted to ours (+ = right / down), MM4's probes
 * through en_fall4 / en_walk4. Numbers: bank3B.asm:686-866 ($A558). */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

/* ---- shared helpers ------------------------------------------------------ */
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
/* MM4 anims run (ticks + 1) frames per phase: phase / step moment of an anim t frames in */
static int anim_tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }

/* ---- $50 Met (pop-up hard hat) ------------------------------------------
 * HIDE  (sub $86 held at phase 0, shape $A0/$80: shots bounce): faces where
 *       it was set; the player within 64 px -> RISE.
 * RISE  (sub $86 running, shape $C0 shootable): the last frame of phase 1
 *       lifts it 3 px; the last frame of phase 4 fires the 3-way spread ->
 *       WALK with a 64-frame timer.
 * WALK  (sub $89): gravity (probe v$1D: y+9, x -7/+7); on the ground walks at
 *       its spawn speed $01.33 (h$2A: x+-8, y -8/0/8); a wall -> SINK at
 *       once; the timer out -> face the player, fire again, SINK.
 * SINK  (sub $8F, shape $A0): last frame of phase 1 lowers it 3 px; the last
 *       frame of phase 3 -> HOLD 64 frames (sub $86 phase 0), then face the
 *       player and HIDE.
 * Shot $51 (sub $18, contact 2, shots pass through): straight 1.50 px/f, or
 * 1.06 px/f on both axes up / down; spawned 8 px ahead, no terrain. */
enum { MET_HIDE, MET_RISE, MET_WALK, MET_SINK, MET_HOLD, MET_SWIM, MET_VOLLEY, MET_SHOT = 0x80 };
#define MET_HIDDEN 0x86
#define MET_JUMP 0x87
#define MET_FIRE 0x88
#define MET_OUT 0x89
#define MET_IN 0x8F
#define MET_FLY 0x18

/* The shot $51 (anim $18) is spawned as the parent's type when its kind holds the
 * anim, else as the stage's kind that does (Drill's $56 lacks it: $50; Dust's $5C: $56). */
static int met_shot_spawn(Obj *o, int x, int y)
{
    if (en_anim_frames(o, MET_FLY)) return en_spawn(o->stage, o->kd->type, x, y, o->right);
    int s = en_spawn(o->stage, 0x50, x, y, o->right);
    return s >= 0 ? s : en_spawn(o->stage, 0x56, x, y, o->right);
}

static void met_fire_n(Obj *o, int first)
{
    /* L_A5FE: shots index 2 (down), 1 (up), 0 (straight); $A694 sub / $A697 px / $A69A dir;
     * $5C's volleys enter at L_A604 with index 0 only */
    static const int16_t k_v[3] = {0x180, 0x10F, 0x10F}, k_vy[3] = {0, -0x10F, 0x10F};
    for (int i = first; i >= 0; --i) {
        int s = met_shot_spawn(o, px(o->x) + (o->right ? 8 : -8), px(o->y));
        if (s < 0) break;
        en_set_speed(s, o->right ? k_v[i] : -k_v[i], k_vy[i]);
        W(O_PHASE + s, MET_SHOT);
    }
}
static void met_fire(Obj *o) { met_fire_n(o, 2); }
static void met_shot(Obj *o)
{
    o->cls = 0xD0 | 2;                                    /* contact 2, shots pass through */
    o->hitbox = (uint8_t)en_hitbox(10, 10);
    en_anim(o, MET_FLY, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);
    W(O_INBOX + o->slot, 0);
}
static void met(Obj *o)
{
    static const int8_t k_feet[2] = {-7, 7}, k_rows[3] = {-8, 0, 8};
    if (o->phase == MET_SHOT) { met_shot(o); return; }
    int t;
    switch (o->phase) {
    case MET_HIDE:                                        /* $A558 */
        if (!o->aux) { en_face_player(o); o->aux = 1; }   /* spawn: entity_set_facing */
        o->cls = 0x60 | 3;                                /* shape $A0: helmet, shots bounce */
        en_anim_hold(o, MET_HIDDEN, 0);
        if (dx_player(o) < 64) { o->phase = MET_RISE; o->timer = 0; o->vy = 0x100; }
        break;
    case MET_RISE:
        o->cls = 0x10 | 3;                                /* shape $C0: shootable */
        t = o->timer++;
        en_anim(o, MET_HIDDEN, t, 0);
        if (t == 2 * anim_tick(o, MET_HIDDEN) - 1) o->y -= 3 << 8;          /* phase 1, var3 == 4 */
        if (t == 5 * anim_tick(o, MET_HIDDEN) - 1) {                        /* phase 4, var3 == 4 */
            if (o->kd->type != 0x5C) met_fire(o);
            o->aux = 0;
            if (o->kd->type == 0x56) {                                      /* L_A5B2: swim away */
                o->phase = MET_SWIM; o->timer = 0;
                o->vy = en_rng4_mix(2, 1, 1) & 1 ? -0x400 : -0x32C;        /* $E5 = $E6 + $E5; $A690/$A692: 3.17 or 4.00 up */
                o->vx = o->right ? 0xCC : -0xCC;
            } else if (o->kd->type == 0x5C) {                               /* $A705: three volleys */
                o->phase = MET_VOLLEY; o->timer = 0; o->aux = 3;
            } else {
                o->phase = MET_WALK; o->timer = 64;
                o->vx = o->right ? 0x133 : -0x133;
            }
        }
        break;
    case MET_WALK:                                        /* $A69D */
        o->cls = 0x10 | 3;
        en_anim(o, MET_OUT, o->aux, 1);
        o->aux = (o->aux + 1) & 0xFF;
        if (!en_fall4(o, 9, -9, k_feet, 2)) break;        /* in the air: nothing else */
        o->vx = o->right ? 0x133 : -0x133;
        if (!en_walk4(o, 8, k_rows, 3) && --o->timer > 0) break;
        if (o->timer <= 0) { en_face_player(o); met_fire(o); }
        o->phase = MET_SINK; o->timer = 0; o->vx = 0;
        break;
    case MET_SINK:                                        /* $A649 / L_A665 */
        o->cls = 0x60 | 3;                                /* shape $A0 */
        t = o->timer++;
        en_anim(o, MET_IN, t, 0);
        if (t == 2 * anim_tick(o, MET_IN) - 1) o->y += 3 << 8;
        if (t == 4 * anim_tick(o, MET_IN) - 1) { o->phase = MET_HOLD; o->timer = 64; }
        break;
    case MET_SWIM:                                        /* $56 $A6D3 (sub $87): timer = anim frames */
        o->cls = 0x10 | 3;
        t = o->timer;
        if (t < anim_tick(o, MET_JUMP)) {                 /* phase 0: the take-off frame */
            en_anim(o, MET_JUMP, t, 0); o->timer++;
            break;
        }
        if (t < 4 * anim_tick(o, MET_JUMP)) {             /* phase 1 held while airborne */
            en_anim_hold(o, MET_JUMP, 1);
            if (en_fall4(o, 9, -9, k_feet, 2)) { o->timer = 4 * anim_tick(o, MET_JUMP); o->vx = 0; }
            else en_walk4(o, 8, k_rows, 3);
            break;
        }
        en_anim_hold(o, MET_JUMP, 4);                     /* landed: phase 4, retract at var3 == 4 */
        if (++o->timer >= 5 * anim_tick(o, MET_JUMP) - 1) { o->phase = MET_SINK; o->timer = 0; o->vx = o->vy = 0; }
        break;
    case MET_VOLLEY:                                      /* $5C $A705 (sub $88): timer = delay, aux = volleys */
        o->cls = 0x10 | 3;
        en_anim(o, MET_FIRE, R(0xF3), 1);
        if (o->timer && --o->timer) break;
        en_face_player(o);
        met_fire_n(o, 0);
        if (--o->aux > 0) { o->timer = 40; break; }
        o->phase = MET_SINK; o->timer = 0;
        break;
    case MET_HOLD:                                        /* var5: 64 frames hidden (shape $80) */
        o->cls = 0x60 | 3;
        en_anim_hold(o, MET_HIDDEN, 0);
        if (--o->timer <= 0) { o->phase = MET_HIDE; o->aux = 1; en_face_player(o); }
        break;
    }
    en_take_hits(o);                                      /* class 6 phases: en_take_hits ignores the bounced shots */
}

/* ---- shared MM4 helpers ---------------------------------------------------- */
int mm6_weapons_mm4_damage(int mm4_type, uint8_t shot);
/* en_take_hits for a child spawned as its parent's kind: MM4 damage of `type`, buster
 * damage `buster` per power unit (3A:8097: no invulnerability) */
static int hits_as(Obj *o, int type, int buster)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return 0;
    if ((R(O_CLASS + o->slot) >> 4) == 6) return 0;
    int w = v >> 4, dmg = w == 1 ? buster * (v & 0x0F) : (v & 0x0F), d4;
    if (v == 0x14) dmg = 2 * (buster ? buster : 1);
    else if (w == 0xE && (d4 = mm6_weapons_mm4_damage(type, v)) >= 0) dmg = d4 >= 0x80 ? 0 : d4;
    if (!dmg || (w == 1 && !buster)) return 0;
    o->flash = 1; SOUND(0x35);
    o->hp -= dmg;
    if (o->hp <= 0) { o->hp = 0; o->fate = 1; return 2; }
    return 1;
}
/* entity_distance_calc (fixed $F71E): the 16-way direction to the player (0 up, 4 right,
 * 8 down, 12 left) from the 8-bit distances, by major/4 and major/2 against minor */
static int dist16(const Obj *o)
{
    static const uint8_t k_oct[32] = {4, 5, 6, 4, 8, 7, 6, 4, 12, 11, 10, 4, 8, 9, 10, 4,
                                      4, 3, 2, 4, 0, 1, 2, 4, 12, 13, 14, 4, 0, 15, 14, 4};
    int x, y, f = 0; en_player_pos(&x, &y);
    int dy = y - px(o->y), dx = x - px(o->x);
    if (dy < 0) { dy = -dy; f |= 4; }
    if (dx < 0) { dx = -dx; f |= 2; }
    if (dx > 255) dx = 255;
    if (dy > 255) dy = 255;
    int maj = dx, mn = dy;
    if (dx < dy) { maj = dy; mn = dx; f |= 1; }
    int sub = (maj >> 2) >= mn ? 0 : ((maj >> 2) << 1) >= mn ? 1 : 2;
    return k_oct[f * 4 + sub];
}
/* entity_track_player ($F7A6): the angle turns one step toward dist16 */
static int track16(const Obj *o, int angle)
{
    int v = ((angle + 8) - dist16(o)) & 15;
    return v == 8 ? angle : v > 8 ? (angle - 1) & 15 : (angle + 1) & 15;
}
/* $F796: the direction byte of an angle (1 right, 2 left, 4 down, 8 up) */
static const uint8_t k_dir16[16] = {8, 9, 9, 9, 1, 5, 5, 5, 4, 6, 6, 6, 2, 10, 10, 10};
/* bank3A $90AA-$90E9: type $10's homing speeds by angle (x, y magnitudes, 8.8) */
static const uint16_t k_home_x[16] = {0x000, 0x080, 0x0B5, 0x0DC, 0x100, 0x0DC, 0x0B5, 0x080,
                                      0x000, 0x080, 0x0B5, 0x0DC, 0x100, 0x0C0, 0x0B5, 0x080};
static const uint16_t k_home_y[16] = {0x133, 0x108, 0x0DA, 0x099, 0x000, 0x066, 0x091, 0x0B0,
                                      0x0CC, 0x0B0, 0x091, 0x066, 0x000, 0x099, 0x0DA, 0x108};
/* speeds from a direction byte and magnitudes (entity_facing_dispatch / vert_dispatch_raw) */
static void dir_speed(Obj *o, int dir, int mx, int my)
{
    o->vx = dir & 1 ? mx : dir & 2 ? -mx : 0;
    o->vy = dir & 4 ? my : dir & 8 ? -my : 0;
    if (dir & 3) o->right = dir & 1;
}

/* ---- $46 big hopper (3B:$B9F4) -------------------------------------------
 * IDLE (sub $1F phase 0 held): faces the player; hop delay 31 frames (61 after a
 * landing). HOP: a coin flip; heads -> class by distance (>= 48: 2, >= 32: 1), tails
 * class 0; speeds $BA86-$BA91; anim phase 1 held in the air (probe v$32: y+28, x
 * -15/0/15; walls h$3C: x+-16, rows -27/-11/5/21/27). Landed -> sub $20 until its
 * phase 2 -> IDLE. Shape $D3: contact 7, shootable, 36x52. */
enum { HOP_IDLE, HOP_AIR, HOP_LAND };
static void hopper(Obj *o)
{
    static const int8_t k_feet[3] = {-15, 0, 15}, k_rows[5] = {-27, -11, 5, 21, 27};
    static const uint16_t k_vx[3] = {0x10F, 0x0E4, 0x139}, k_vy[3] = {0x2D4, 0x478, 0x4E5};
    o->cls = 0x10 | 7;
    switch (o->phase) {
    case HOP_IDLE:
        en_face_player(o);
        en_anim_hold(o, 0x1F, 0);
        if (!o->timer) o->timer = 31;
        if (--o->timer) break;
        {
            int c = 0;
            if (en_rng4_mix(1, 3, -1) & 1) { int d = dx_player(o); c = d >= 0x30 ? 2 : d >= 0x20 ? 1 : 0; }   /* ($E5 + $E7) & 1 */
            o->vx = o->right ? k_vx[c] : -k_vx[c];
            o->vy = -k_vy[c];
            o->phase = HOP_AIR;
        }
        /* fall through */
    case HOP_AIR:
        en_anim_hold(o, 0x1F, 1);
        if (en_fall4(o, 28, -28, k_feet, 3)) { o->phase = HOP_LAND; o->aux = 0; o->vx = 0; break; }
        en_walk4(o, 16, k_rows, 5);
        break;
    case HOP_LAND:
        en_anim(o, 0x20, o->aux, 0);
        if (++o->aux >= 2 * anim_tick(o, 0x20)) { o->phase = HOP_IDLE; o->timer = 61; }
        break;
    }
    en_take_hits(o);
}

/* ---- $40 invisible dropper (3B:$A1DE) and its block $98 / shards $41 -------
 * While the player is within 32 px: a block now, then one every 121 frames
 * (leaving the range resets it). Block (sub $67, hp 1, contact 6, shootable):
 * falls (v$0C: y+12; v$0D: y-16; x -11/0/11); landed -> sub $6C, 5 frames later
 * gone into 4 shards ($A287-$A29E: up 2.83/4.89/2.00/3.45, x 1.06/0.41/0.50 left,
 * 1.15 right; subs $68/$6A/$6B/$69; hp 1, contact 4) that fall (v$14: y+4) and
 * vanish on the ground or a wall (h$1E: x+-4). */
enum { DROP_WAIT, DROP_BLOCK = 0x80, DROP_BURST, DROP_SHARD };
static void dropper(Obj *o)
{
    static const int8_t k_x3[3] = {-11, 0, 11}, k_x1[1] = {0}, k_y1[1] = {0};
    switch (o->phase) {
    case DROP_WAIT:
        o->hidden = 1; o->cls = 0;
        W(O_INBOX + o->slot, 0);
        if (dx_player(o) >= 32) { o->timer = 0; return; }
        if (o->timer) { o->timer--; return; }
        o->timer = 120;
        {
            int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), 0);
            if (s >= 0) W(O_PHASE + s, DROP_BLOCK);
        }
        return;
    case DROP_BLOCK:
        if (!o->aux) { o->aux = 1; o->hp = 1; o->vy = 0; }
        o->cls = 0x10 | 6; o->hitbox = (uint8_t)en_hitbox(20, 20);
        en_anim_hold(o, 0x67, 0);
        if (en_fall4(o, 12, -16, k_x3, 3) == 1) { o->phase = DROP_BURST; o->timer = 0; }
        hits_as(o, 0x98, 1);
        return;
    case DROP_BURST:
        o->cls = 0x10 | 6;
        en_anim_hold(o, 0x6C, 0);
        if (++o->timer >= 5) {
            static const uint16_t k_vy[4] = {0x2D4, 0x4E5, 0x200, 0x374}, k_vx[4] = {0x10F, 0x068, 0x080, 0x126};
            for (int i = 3; i >= 0; --i) {
                int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), 0);
                if (s < 0) break;
                en_set_speed(s, i == 3 ? k_vx[i] : -k_vx[i], -k_vy[i]);
                W(O_PHASE + s, DROP_SHARD); W(O_TIMER + s, i);
            }
            o->fate = 2;
            W(O_INBOX + o->slot, 0);
            return;
        }
        hits_as(o, 0x98, 1);
        return;
    case DROP_SHARD:
        if (!o->aux) { o->aux = 1; o->hp = 1; }
        o->cls = 0x10 | 4; o->hitbox = (uint8_t)en_hitbox(10, 10);
        o->right = 0;                                     /* $A2B0: never flipped */
        {
            static const uint8_t k_sub[4] = {0x68, 0x6A, 0x6B, 0x69};
            en_anim_hold(o, k_sub[o->timer & 3], 0);
        }
        if (en_fall4(o, 4, 0, k_x1, 1) || en_walk4(o, 4, k_y1, 1)) { o->fate = 2; W(O_INBOX + o->slot, 0); return; }
        o->right = 0;
        hits_as(o, 0x41, 1);
        return;
    }
}

/* ---- $5B hidden-block switch (3D:$AD0C) -------------------------------------
 * Anim $71 held at phase 0 until the player touches it (shape $21: |dx| < 16,
 * |dy| < 14), then it runs to phase 2 and holds. No contact damage, shots pass.
 * The touch shows the hidden blocks (collision $70, switch group 4:
 * mm6x4_drill_blocks in mm6_crossover4.c, with the palette fade). */
void mm6x4_drill_blocks(int k);
static void block_switch(Obj *o)
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    if (!o->phase) {
        int x, y; en_player_pos(&x, &y);
        en_anim_hold(o, 0x71, 0);
        if (abs(x - px(o->x)) < 16 && abs(y - px(o->y)) < 14) { o->phase = 1; o->timer = 0; mm6x4_drill_blocks(o->stage); }
        return;
    }
    int d = anim_tick(o, 0x71);
    if (o->timer < 2 * d) o->timer++;
    en_anim_hold(o, 0x71, o->timer / d);
}

/* ---- $6D homing flyer -> turret (3B:$AD70) ---------------------------------
 * CHASE (sub $9A): every 9th frame turns one 1/16 step toward the player (the
 * angle starts up) with $10's homing speeds; else moves (raw), and lands when
 * both points of probe v$28 (y+48, x -6/+6) are solid. LAND: gravity (v$29: y+12,
 * x -6/+6) until the floor, then unfolds (sub $9B) to phase 6 -> TURRET: faces the
 * player; idle (sub $9C) 31 frames, then fires (sub $9D): a 2 px/f shot $6E (sub
 * $18, contact 2) from (-+4, -8) at phase 3, idle again at phase 8, 80 frames. */
enum { TF_CHASE, TF_LAND, TF_UNFOLD, TF_IDLE, TF_FIRE, TF_SHOT = 0x80 };
static void turret_flyer(Obj *o)
{
    static const int8_t k_x2[2] = {-6, 6};
    if (o->phase == TF_SHOT) {
        o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(10, 10);
        en_anim_hold(o, 0x18, 0);
        en_move_free(o);
        W(O_INBOX + o->slot, 0);
        return;
    }
    o->cls = 0x10 | 4;
    int d;
    switch (o->phase) {
    case TF_CHASE:                                        /* timer = re-aim count, aux = angle */
        en_anim(o, 0x9A, R(0xF3), 1);
        if (!o->timer) {
            o->timer = 8;
            o->aux = track16(o, o->aux);
            dir_speed(o, k_dir16[o->aux], k_home_x[o->aux], k_home_y[o->aux]);
            break;
        }
        o->timer--;
        o->y += o->vy;
        if (en_solid(en_tile_here(o, -6, 48)) && en_solid(en_tile_here(o, 6, 48))) { o->phase = TF_LAND; o->vy = 0; break; }
        o->x += o->vx;
        break;
    case TF_LAND:
        en_anim(o, 0x9A, R(0xF3), 1);
        if (en_fall4(o, 12, 6, k_x2, 2)) { o->phase = TF_UNFOLD; o->timer = 0; o->vx = o->vy = 0; }
        break;
    case TF_UNFOLD:
        d = anim_tick(o, 0x9B);
        en_anim(o, 0x9B, o->timer, 0);
        if (++o->timer >= 6 * d) { o->phase = TF_IDLE; o->timer = 31; o->aux = 0; }
        break;
    case TF_IDLE:
        en_face_player(o);
        en_anim(o, 0x9C, o->aux, 1);
        o->aux = (o->aux + 1) & 0xFF;
        if (--o->timer <= 0) { o->phase = TF_FIRE; o->timer = 0; }
        break;
    case TF_FIRE:
        en_face_player(o);
        d = anim_tick(o, 0x9D);
        en_anim(o, 0x9D, o->timer, 0);
        if (o->timer == 3 * d) {                          /* L_AE1D: the shot, phase 4 next */
            int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 4 : -4), px(o->y) - 8, o->right);
            if (s >= 0) { W(O_PHASE + s, TF_SHOT); en_set_speed(s, o->right ? 0x200 : -0x200, 0); }
            o->timer = 4 * d;
        } else if (++o->timer >= 8 * d) { o->phase = TF_IDLE; o->timer = 80; o->aux = 0; }
        break;
    }
    en_take_hits(o);
}

/* ---- $B0 wall turret (3B:$B598) -----------------------------------------------
 * Faces where it was set. Closed (anim $9F phase 0, shape $80: contact 4, shots
 * bounce) for 60 or 90 frames (none at spawn); open (shape $C0, shootable): a 1.5
 * px/f shot $B1 (sub $08, contact 2) from (-+8, 0) at the last frame of phase 1,
 * closed again at the last frame of phase 3. */
enum { WT_CLOSED, WT_OPEN, WT_SHOT = 0x80 };
static void wall_turret(Obj *o)
{
    if (o->phase == WT_SHOT) {
        o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(10, 10);
        en_anim_hold(o, 0x08, 0);
        en_move_free(o);
        W(O_INBOX + o->slot, 0);
        return;
    }
    if (!o->aux) { o->aux = 1; en_face_player(o); }      /* entity_set_facing at spawn */
    int d = anim_tick(o, 0x9F);
    if (o->phase == WT_CLOSED) {
        o->cls = 0x60 | 4;
        en_anim_hold(o, 0x9F, 0);
        if (o->timer && --o->timer) { en_take_hits(o); return; }
        o->phase = WT_OPEN; o->timer = d;                 /* anim phase 1 */
    }
    o->cls = 0x10 | 4;
    en_anim(o, 0x9F, o->timer, 0);
    if (o->timer == 2 * d - 1) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 8 : -8), px(o->y), o->right);
        if (s >= 0) { W(O_PHASE + s, WT_SHOT); en_set_speed(s, o->right ? 0x180 : -0x180, 0); }
    }
    if (++o->timer >= 4 * d) {
        o->phase = WT_CLOSED;
        o->timer = en_rng4_mix(3, 1, -1) & 1 ? 90 : 60;   /* ($E7 + $E5) & 1 -> $B61D */
    }
    en_take_hits(o);
}

AiFn mm6_ai4_drill(uint8_t mm4)
{
    switch (mm4) {
    case 0x50: case 0x56: case 0x5C: return met;
    case 0x40: return dropper;
    case 0x46: return hopper;
    case 0x5B: return block_switch;
    case 0x6D: return turret_flyer;
    case 0xB0: return wall_turret;
    default: return NULL;
    }
}
void mm6_tick4_drill(void) {}
