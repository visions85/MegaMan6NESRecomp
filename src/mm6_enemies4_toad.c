/* MM4 enemies of Toad Man's stage (mm6_enemies_ai.h; owners of shared types:
 * tools/crossover/enemies/MM6_OBJECT_NOTES.md: $70 is also Dive's).
 * Numbers: tools/crossover/mm4/MM4_ENEMIES_0-3.md and the MM4 disassembly
 * (bank3A / 3B / 3D, cited per type). Conventions as mm6_enemies4_bright.c:
 * - MM4 anims are stepped as MM4's engine does: a phase lasts d frames (the kind's
 *   frame duration), the behaviour sees var3 = 0..d-1.
 * - phase 0 = the object's first frame: it sets MM4's hp (kd->hp); children are
 *   spawned as the parent's type with phase >= $80 (their role).
 * - MM4 y speeds are + = up; ours (Obj.vy) + = down.
 *
 * The stage's player pushes run in the tick (MM4_ENEMIES_0-3.md section 7):
 * - toad_wind (bank3C L_92C5): camera screen < 8: pushed left 0.50 px/f,
 *   terrain-checked (MM4 skips it while he stands on a platform; there is
 *   none on those screens).
 * - toad_currents (bank3C L_9314): camera screen >= 8: the MM4 collision at
 *   the player ($80 right / $A0 left 0.50 px/f; $C0 pulls him down: y speed
 *   + $4C/256 each frame). The stage step maps these cells to air.
 * - toad_rain (fixed $CFA1): in sections 1, 2, 3, 7, 8 every sprite is drawn
 *   behind the BG (weather_split_y 1): flags bit $20 on every object. */
#include "mm6_enemies_ai.h"
#include "mm6_crossover4.h"
#include <stddef.h>
#include <stdlib.h>

#define TOAD_STAGE 17
#define P_VYSUB 0x05B1                        /* the player's y speed, + = down */
#define P_VY 0x05C8

/* mm6_crossover4.c: set BG palette row `row` colours 1-3 as MM4's palette writes do
 * (kept by its palette refresh). Not in mm6_crossover4.h: declared here. */
void mm6x4_bg_row(int k, int row, const uint8_t c[3]);

/* stage RAM: [0] page + 1 of the awake Escaroo (its $CD body part wakes), [1] his last
 * action (0 throw / 1 fly), [2] run length, [3] block counter, [15] rain applied */
enum { M_AWAKE, M_LAST, M_RUN, M_BLOCK, M_RAIN = 15 };

/* ---- shared helpers ------------------------------------------------------ */
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
/* positions of Escaroo's death blasts (MM4 places them with fixed offsets from its slot
 * $16; not MM4's RNG) */
static unsigned rnd(const Obj *o, int salt)
{
    unsigned v = R(0xF3) * 0x9Du + (unsigned)o->slot * 0x3Bu + (unsigned)salt * 0x61u + (unsigned)px(o->x);
    v ^= v >> 4; v *= 0x2Du; v ^= v >> 5;
    return v & 0xFF;
}
/* MM4 entity probes: collision bit 4 (nibble bit 0) = solid for every probe, spikes too
 * (as en_fall4 / en_walk4; Toad has no switched cells) */
static int solid4(const Obj *o, int dx, int dy)
{
    int c = en4_coll(o->stage, px(o->x) + dx, px(o->y) + dy);
    return c > 0 && (c & 1);
}
/* entity_horiz_dispatch: |speed| mag in the facing, probe at x +- hx, rows ys; 1 = wall */
static int walk_dir(Obj *o, int mag, int hx, const int8_t *ys, int n)
{
    int v = o->right ? mag : -mag;
    o->x += v;
    int e = v > 0 ? hx : -hx;
    for (int i = 0; i < n; ++i)
        if (solid4(o, e, ys[i])) {
            int x = px(o->x) + e;
            o->x = (int32_t)(v > 0 ? (x & ~15) - 1 - hx : (x | 15) + 1 + hx) << 8;
            return 1;
        }
    return 0;
}
static int child(const Obj *o, int role, int x, int y, int right, int vx, int vy)
{
    int s = en_spawn(o->stage, o->kd->type, x, y, right);
    if (s < 0) return -1;
    W(O_PHASE + s, role);
    en_set_speed(s, vx, vy);
    return s;
}
/* entity_distance_calc: the 16-way angle to the player, 0 = up, 4 = right, 8 = down */
static int angle16(const Obj *o)
{
    int x, y; en_player_pos(&x, &y);
    int dx = x - px(o->x), dy = y - px(o->y), ax = abs(dx) * 256, ay = abs(dy);
    /* sector from the vertical: tan 11.25 / 33.75 / 56.25 / 78.75 degrees */
    int k = ax < ay * 51 ? 0 : ax < ay * 171 ? 1 : ax < ay * 383 ? 2 : ax < ay * 1287 ? 3 : 4;
    if (dx >= 0) return dy <= 0 ? k : 8 - k;
    return dy > 0 ? 8 + k : (16 - k) & 15;
}
enum { FX = 0x80, FOLLOWER, MINION, BOMB, BURST };
/* MM4's explosion / debris sub $62, or the effect sub-type in aux (the $A4 splash):
 * harmless, then gone */
static void fx(Obj *o)
{
    o->cls = 0; o->vx = o->vy = 0;
    W(O_INBOX + o->slot, 0);
    int id = o->aux && en_anim_frames(o, o->aux) ? o->aux : 0x62, len = id == 0x62 ? 18 : en_anim_len(o, id);
    en_anim(o, id, o->timer, 0);
    if (++o->timer >= len) o->fate = 2;
}

/* ---- $18 swooping leader / $19 follower (3A:$96A2, $9766) -------------------
 * Leader (hp 2, contact 4, 52x20): the first frame yvel 1.F0 (MM4 integrates
 * y += yvel here, + = down), swoop 66 frames at 1.33 px/f with yvel - $10 each
 * frame; every 16 frames one of 3 followers enters at the screen edge (camera x
 * + 1 moving right, + 255 left) at the leader's first y, with the leader's
 * remaining swoop time; then a 3.00 px/f dash (sub $2F). Followers (hp 1,
 * contact 3, 12x12) swoop the same arc until their time ends, then aim once
 * (16 ways, ~2.4 px/f) and fly straight with the aimed sprite ($97D3: subs $31-$35).
 * RAM: leader phase 1 swoop / 2 dash, timer = swoop time, aux = followers left
 * << 4 | interval, vx = the first y (px); follower phase FOLLOWER, timer = time,
 * aux 0 swoop / the aimed sub-type with vx/vy. */
static void swoop(Obj *o)
{
    o->x += o->right ? 0x133 : -0x133;
    o->y += o->vy;
    o->vy -= 0x10;
}
static void follower(Obj *o)
{
    static const int16_t k_v[5] = {0, 0xEA, 0x1B3, 0x236, 0x266};   /* 0, .914, 1.699, 2.211, 2.398 */
    static const uint8_t k_sub[16] = {0x34, 0x35, 0x35, 0x35, 0x31, 0x33, 0x33, 0x33,   /* $97D3: sprite by angle */
                                      0x32, 0x33, 0x33, 0x33, 0x31, 0x35, 0x35, 0x35};
    o->cls = 0x10 | 3; o->hitbox = (uint8_t)en_hitbox(12, 12);
    if (o->hp > 1 || o->hp <= 0) o->hp = 1;
    if (!o->aux) {
        if (o->timer > 0) { --o->timer; swoop(o); }
        else {                                                /* aim once */
            int a = angle16(o), k = (a & 7) <= 4 ? (a & 7) : 8 - (a & 7);
            int sx = a > 0 && a < 8 ? 1 : a > 8 ? -1 : 0, sy = a > 4 && a < 12 ? 1 : (a < 4 || a > 12) ? -1 : 0;
            o->vx = sx * k_v[k]; o->vy = sy * k_v[4 - k];
            if (sx) o->right = sx > 0;
            o->aux = en_anim_frames(o, k_sub[a & 15]) ? k_sub[a & 15] : 0x31;
        }
    }
    if (o->aux) { o->x += o->vx; o->y += o->vy; }
    en_anim(o, o->aux ? o->aux : 0x31, R(0xF3), 1);
    en_take_hits(o);
}
static void leader(Obj *o)
{
    if (o->phase == FOLLOWER) { follower(o); return; }
    o->cls = 0x10 | 4; o->hitbox = (uint8_t)en_hitbox(52, 20);
    if (o->phase == 0) {
        o->phase = 1; o->hp = o->kd->hp; o->vy = 0x1F0; o->timer = 66; o->aux = 3 << 4; o->vx = px(o->y);
        en_face_player(o);                                     /* the spawn's entity_set_facing */
    }
    if (o->phase == 1) {
        swoop(o);
        int left = o->aux >> 4, iv = (o->aux & 15) + 1;
        if (iv >= 16) {
            iv = 0;
            if (left) {
                --left;
                int s = child(o, FOLLOWER, CAM_X + (o->right ? 1 : 255), o->vx, o->right, 0, 0x1F0);
                if (s >= 0) W(O_TIMER + s, o->timer - 1);
            }
        }
        o->aux = left << 4 | iv;
        if (--o->timer <= 0) { o->phase = 2; }
        en_anim(o, 0x30, R(0xF3), 1);
    } else {
        o->x += o->right ? 0x300 : -0x300;
        en_anim(o, 0x2F, R(0xF3), 1);
    }
    en_take_hits(o);
}

/* ---- $35 ceiling lurker (3A:$9D6C) / $36 minion (3A:$9E3C) ------------------
 * LURK (inert, unseen) until |dx| < 60; DROP at 1.50 px/f (v0A: y+16, x -11/0/11);
 * landed: sub $5D facing the player; at its phase 7 sub $60: phase 8 var3 2
 * launches the minion (+-36, +4; 2.00 px/f raw; hp 1, contact 2, 20x12), phase 9
 * var3 2: y + 8, the crawler (sub $5F; gravity v0E y+8 x +-7, 1.00 px/f with
 * h18 x +-8 y +-7, turning at walls). hp 4, contact 4.
 * RAM: phase 1 lurk / 2 drop / 3 unfold / 4 open / 5 crawl, timer = anim t. */
static void minion(Obj *o)
{
    o->cls = 0x10 | 2; o->hitbox = (uint8_t)en_hitbox(20, 12);
    if (o->hp > 1 || o->hp <= 0) o->hp = 1;
    o->x += o->vx;
    en_anim(o, 0x61, 0, 1);
    en_take_hits(o);
}
static void lurker(Obj *o)
{
    static const int8_t k_x3[3] = {-11, 0, 11}, k_x2[2] = {-7, 7}, k_ys[2] = {-7, 7};
    if (o->phase == MINION) { minion(o); return; }
    if (o->phase == 0) { o->phase = 1; o->hp = o->kd->hp; o->timer = 0; }
    if (o->phase == 1) {
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        if (dx_player(o) < 60) { o->phase = 2; o->vy = 0x180; }
        return;
    }
    o->cls = 0x10 | 4; o->hitbox = (uint8_t)en_hitbox(20, 36);
    int t = o->timer;
    switch (o->phase) {
    case 2:
        o->y += 0x180;
        for (int i = 0; i < 3; ++i)
            if (solid4(o, k_x3[i], 16)) {
                o->y = (int32_t)(((px(o->y) + 16) & ~15) - 16) << 8;
                o->phase = 3; t = -1; en_face_player(o); break;
            }
        en_anim(o, o->phase == 2 ? 0x5C : 0x5D, t < 0 ? 0 : t, 1);
        break;
    case 3:
        if (t / 5 >= 7) { o->phase = 4; t = 0; }
        en_anim(o, o->phase == 3 ? 0x5D : 0x60, t, 0);
        break;
    case 4:
        if (t == 8 * 3 + 2) child(o, MINION, px(o->x) + (o->right ? 36 : -36), px(o->y) + 4, o->right, o->right ? 0x200 : -0x200, 0);
        if (t == 9 * 3 + 2) { o->y += 8 << 8; o->phase = 5; t = 0; o->vy = 0x100; }
        en_anim(o, o->phase == 4 ? 0x60 : 0x5F, t, 0);
        break;
    default:
        o->hitbox = (uint8_t)en_hitbox(20, 20);                /* shape $C0 */
        if (en_fall4(o, 8, -8, k_x2, 2) == 1 && walk_dir(o, 0x100, 8, k_ys, 2)) o->right = !o->right;
        en_anim(o, 0x5F, t, 1);
        break;
    }
    o->timer = (t + 1) & 0xFF;
    en_take_hits(o);
}

/* ---- $1F hopping chaser (3A:$9A76) -----------------------------------------
 * Faces the player once. HOP SETUP: yvel 4.CC / 4.00 / 3.6D / 4.00 (random) up,
 * x 1.00; CROUCH 32 frames at sub $51 phase 0, then phase 1 runs (10 frames);
 * phase 2 airborne (held): gravity v0C (y+12, x -11/0/11), while in the air
 * 1.00 px/f (h14), a wall stops x; landed: phase 3 runs, at its var3 9 a stopped
 * hop turns round, then a new hop. hp 2, contact 4, 28x28.
 * RAM: phase 1 crouch / 2 rise / 3 air / 4 land, timer = frames, aux = wall. */
static void kerone(Obj *o)
{
    static const int16_t k_vy[4] = {0x4CC, 0x400, 0x36D, 0x400};
    static const int8_t k_x3[3] = {-11, 0, 11}, k_ys[2] = {-8, 8};
    o->cls = 0x10 | 4; o->hitbox = (uint8_t)en_hitbox(28, 28);
    if (o->phase == 0) { o->hp = o->kd->hp; en_face_player(o); o->phase = 5; }
    if (o->phase == 5) {                                       /* L_9A7C: $E6 = $E6 + $E4, & 3 */
        o->vy = -k_vy[en_rng4_mix(2, 0, 2) & 3]; o->timer = 0; o->aux = 0; o->phase = 1;
    }
    int ph = 0;
    switch (o->phase) {
    case 1: ph = 0; if (++o->timer >= 32) { o->phase = 2; o->timer = 0; } break;
    case 2: ph = 1; if (++o->timer >= 10) { o->phase = 3; o->timer = 0; } break;
    case 3:
        ph = 2;
        if (en_fall4(o, 12, -12, k_x3, 3) == 1) { o->phase = 4; o->timer = 0; }
        else if (!o->aux && walk_dir(o, 0x100, 12, k_ys, 2)) o->aux = 1;
        break;
    case 4:
        ph = 3;
        if (++o->timer >= 10) { if (o->aux) o->right = !o->right; o->phase = 5; }
        break;
    }
    en_anim_hold(o, 0x51, ph);
    en_take_hits(o);
}

/* ---- $61 ceiling crawler (3B:$A9A7) ----------------------------------------
 * PATROL on the ceiling (sub $90): |dx| < 64 -> ATTACK down. Else alternating 20
 * frames crawling toward the player (0.CC px/f, h2C/h2D x +-12 y -2, walls and
 * the ceiling's end turn it) and 20 frames still, pressed up at 1 px/f (v22:
 * y-5, x -11/0/11). ATTACK (sub $91 down / $93 up): phase 0 plays, then the body
 * flips 8 px and moves (down: gravity v21 y+5 / v22 from 1 px/f; up: 2.00 px/f)
 * to the floor / ceiling; phase 3 plays; at phase 4 FLOOR (sub $92, facing the
 * player: gravity, crawl 0.CC, |dx| >= 64 -> ATTACK up) or PATROL. Never
 * mirrored. hp 2, contact 4, 20x20.
 * RAM: phase 1 patrol / 2 attack / 3 floor, timer = leg timer or anim t, aux bit0
 * moving, bit1 right, bit2 attacking up, bits 4-6 attack anim phase. */
static void crawler(Obj *o)
{
    static const int8_t k_x3[3] = {-11, 0, 11}, k_y1[1] = {-2};
    o->cls = 0x10 | 4; o->hitbox = (uint8_t)en_hitbox(20, 20);
    if (o->phase == 0) { o->phase = 1; o->hp = o->kd->hp; o->timer = 0; o->aux = 0; o->vy = 0x100; }
    int mv = o->aux & 1, right = (o->aux >> 1) & 1, up = (o->aux >> 2) & 1, ap = (o->aux >> 4) & 7;
    int px0, py0; en_player_pos(&px0, &py0);
    switch (o->phase) {
    case 1:
        if (dx_player(o) < 64) { o->phase = 2; up = 0; ap = 0; o->timer = 0; o->vy = 0x100; break; }
        if (o->timer > 0) {
            --o->timer;
            o->y -= 0x100;                                     /* pressed to the ceiling */
            for (int i = 0; i < 3; ++i)
                if (solid4(o, k_x3[i], -5)) { o->y = (int32_t)((((px(o->y) - 5) & ~15) + 16) + 5) << 8; break; }
            if (mv) {
                o->right = right;
                if (!solid4(o, right ? 11 : -11, -6)) right = !right;
                else if (walk_dir(o, 0xCC, 12, k_y1, 1)) right = !right;
            }
        } else {
            o->timer = 20;
            if (mv) mv = 0; else { mv = 1; right = px0 > px(o->x); }
        }
        en_anim(o, 0x90, R(0xF3), 1);
        break;
    case 2: {
        int d = up ? 9 : 17, id = up ? 0x93 : 0x91;
        if (ap == 0 || ap == 3) {
            if (++o->timer >= d) {
                o->timer = 0;
                if (ap == 0) { ap = 2; o->y += up ? -(8 << 8) : 8 << 8; }
                else {                                         /* phase 4 */
                    if (!up) { o->phase = 3; right = px0 > px(o->x); }
                    else { o->phase = 1; o->timer = 0; mv = 0; o->vy = 0x100; }
                }
            }
        } else if (!up) {
            if (en_fall4(o, 5, -5, k_x3, 3) == 1) { ap = 3; o->timer = 0; }
        } else {
            o->y += o->vy;
            for (int i = 0; i < 3; ++i)
                if (solid4(o, k_x3[i], -5)) {
                    o->y = (int32_t)((((px(o->y) - 5) & ~15) + 16) + 5) << 8; ap = 3; o->timer = 0; break;
                }
        }
        en_anim_hold(o, id, ap == 2 ? 2 : ap == 3 ? 3 : 0);
        break;
    }
    default:
        if (dx_player(o) >= 64) { o->phase = 2; up = 1; ap = 0; o->timer = 0; o->vy = -0x200; break; }
        if (en_fall4(o, 5, -5, k_x3, 3) == 1) { o->right = right; if (walk_dir(o, 0xCC, 12, k_y1, 1)) right = !right; }
        en_anim(o, 0x92, R(0xF3), 1);
        break;
    }
    o->right = 0;
    o->aux = mv | right << 1 | up << 2 | ap << 4;
    en_take_hits(o);
}

/* ---- $70 leaping swimmer (3B:$AE4F; also Dive's) ---------------------------
 * PATROL (sub $98): 2.00 px/f (h1C/h1D x +-12, y +-7), walls turn it, then it
 * faces the player; y fixed. |dx| < 64 -> LEAP: 6.52 up, x 1.33 raw, gravity;
 * the MM4 collision band at its centre (nibble & $E) is watched until it is
 * back below its start: entering the water band ($6) -> DIVE: when below the
 * start y, y = start, SWIM 1.33 in the leap direction to a wall, then PATROL.
 * Each band change makes a splash ($80 sub $A4, at its row; leaving the water a
 * row lower; never flipped). hp 1, contact 4, 20x20.
 * RAM: phase 1 patrol / 2 leap / 3 dive / 4 swim, aux = start y, timer = band |
 * $80 once the check stopped. */
static void swimmer(Obj *o)
{
    static const int8_t k_ys[2] = {-7, 7};
    if (o->phase == FX) { fx(o); return; }
    o->cls = 0x10 | 4; o->hitbox = (uint8_t)en_hitbox(20, 20);
    if (o->phase == 0) { o->phase = 1; o->hp = o->kd->hp; }
    switch (o->phase) {
    case 1:
        if (walk_dir(o, 0x200, 12, k_ys, 2)) o->right = !o->right;
        en_face_player(o);
        if (dx_player(o) < 64) { o->phase = 2; o->vy = -0x652; o->aux = px(o->y); o->timer = 6; }
        en_anim(o, 0x98, R(0xF3), 1);
        break;
    case 2: case 3:
        o->y += o->vy; o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        o->x += o->right ? 0x133 : -0x133;
        if (o->phase == 2 && !(o->timer & 0x80)) {
            int c = en4_coll(o->stage, px(o->x), px(o->y));
            int band = c > 0 ? c & 0xE : 0;
            if (band != o->timer) {
                o->timer = band;
                int s = child(o, FX, px(o->x), (px(o->y) & ~15) + (band == 6 ? 0 : 16), 0, 0, 0);
                if (s >= 0) W(O_AUX + s, 0xA4);
                if (band == 6) o->phase = 3;
            }
            else if (px(o->y) > o->aux) o->timer |= 0x80;
        }
        if (o->phase == 3 && px(o->y) > o->aux) { o->y = (int32_t)o->aux << 8; o->vy = 0; o->phase = 4; }
        en_anim(o, 0x99, R(0xF3), 1);
        break;
    default:
        if (walk_dir(o, 0x133, 12, k_ys, 2)) o->phase = 1;
        en_anim(o, 0x98, R(0xF3), 1);
        break;
    }
    en_take_hits(o);
}

/* ---- $2B Escaroo (3D:$A602) -------------------------------------------------
 * INTRO: the player frozen; falls (1 px/f, gravity) to y $7F; sub $5B runs to its
 * phase 3, then one 32x32 BG block per frame, six (cols 5-7, rows 3-4 of the
 * screen: x 160-255, y 96-159) copied from MM4 screen $1C; then sub $36 at x $B0,
 * the player free, the platform placers on, BG rows 1-2 = (20,32,13 / 13,29,19),
 * 140 frames. Shootable only on sub $36's phases $0B-$14 (else shots pass).
 * MAIN: the delay out -> throw (3 in 4) or fly, never 4 of the same in a row.
 * THROW: bomb $2C from ($D4, $60): 4.E5 up, left 1.A1 / 2.72 / 3.43 by |dx|
 * (< $41 / < $61 / else); hp 2, contact 2, 12x12; on the floor or a wall it
 * bursts ($83: contact 2, 52x52, ~8 frames). FLY: by the 16-way angle 9-15 to
 * the player (else nothing, rolled again next frame) ~4 px/f; heading left it
 * bounces (20 frames still, both directions reversed) at x <= $10, y <= $10,
 * y > $D0; heading right at x > $B0 it perches again (x $B0, y $80, 140 frames).
 * hp 16, contact 4, 36x20. DEATH ($2D): the six blocks redrawn from the stage
 * screen, every other enemy removed, five blasts ($3C).
 * RAM: phase 1 fall / 2 draw / 3 main / 4 flight / 5 death / 6 blasts, timer =
 * delay, aux = sub $36's anim t (0-146) or the intro anim t; stage RAM M_*. */
static void draw_block(const Obj *o, int b, int dead)
{
    static const uint8_t k_blk[6] = {0x1D, 0x1E, 0x1F, 0x25, 0x26, 0x27};
    int base = px(o->x) & ~0xFF, col = k_blk[b] & 7, row = k_blk[b] >> 3;
    for (int i = 0; i < 4; ++i) {
        int x16 = col * 2 + (i & 1), y16 = row * 2 + (i >> 1);
        uint8_t t[4], pal = 0;
        int ok = dead ? mm6x4_cell(1, base >> 8, x16, y16, t, &pal) >= 0 : en4_metatile(o->stage, 0x1C, x16, y16, t, &pal) >= 0;
        if (ok) en_put_cell(base + x16 * 16, y16 * 16, t, pal);
    }
}
static void freeze_player(void)
{
    W(0x42, 0); W(0x43, 0); W(0x9A, 0);
    W(0x40, 0); W(0x41, 0); W(0x99, 0); W(0x9E, 0);
}
static void bomb(Obj *o)
{
    if (o->phase == BURST) {
        o->vx = o->vy = 0;
        o->cls = o->timer < 8 ? 0xD0 | 2 : 0; o->hitbox = (uint8_t)en_hitbox(52, 52);
        en_anim(o, 0x62, o->timer, 0);
        if (++o->timer >= 18) o->fate = 2;
        return;
    }
    o->cls = 0x10 | 2; o->hitbox = (uint8_t)en_hitbox(12, 12);
    if (o->timer == 0) { o->hp = 2; o->timer = 1; }
    o->y += o->vy; o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
    int hit = o->vy > 0 && solid4(o, 0, 0);
    if (!hit) { o->x += o->vx; hit = solid4(o, o->vx > 0 ? 4 : -4, 0); }
    en_anim(o, 0x39, R(0xF3), 1);
    if (hit) { o->phase = BURST; o->timer = 0; W(O_INBOX + o->slot, 0); return; }
    en_take_hits(o);
}
static void escaroo(Obj *o)
{
    static const int16_t k_fy[7] = {0x3B2, 0x2D4, 0x187, 0, -0x187, -0x2D4, -0x3B2};   /* + = down */
    static const int16_t k_fx[7] = {0x187, 0x2D4, 0x3B2, 0x400, 0x3B2, 0x2D4, 0x187};
    static const uint8_t k_r1[3] = {0x20, 0x32, 0x13}, k_r2[3] = {0x13, 0x29, 0x19};
    if (o->phase == BOMB || o->phase == BURST) { bomb(o); return; }
    if (o->phase == FX) { fx(o); return; }
    uint8_t *m = en_stage_ram();
    int base = px(o->x) & ~0xFF;
    if (o->phase == 0) { o->phase = 1; o->hp = o->kd->hp; o->vy = 0x100; o->aux = 0; m[M_BLOCK] = 0; }
    o->hitbox = (uint8_t)en_hitbox(36, 20);
    switch (o->phase) {
    case 1:                                                    /* fall */
        freeze_player();
        o->cls = 0;
        o->y += o->vy; o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        if (px(o->y) > 0x7F) { o->y = 0x7F << 8; o->vy = 0; o->phase = 2; o->aux = 0; }
        en_anim_hold(o, 0x5B, 0);
        return;
    case 2:                                                    /* sub $5B to phase 3, the blocks */
        freeze_player();
        o->cls = 0;
        if (o->aux < 9) { ++o->aux; en_anim(o, 0x5B, o->aux - 1, 0); return; }
        en_anim_hold(o, 0x5B, 3);
        if (m[M_BLOCK] < 6) { draw_block(o, m[M_BLOCK]++, 0); return; }
        o->x = (int32_t)(base + 0xB0) << 8; o->phase = 3; o->timer = 140; o->aux = 0;
        m[M_LAST] = 0; m[M_RUN] = 0; m[M_AWAKE] = (uint8_t)((base >> 8) + 1);
        en4_placers_on(o->stage);
        mm6x4_bg_row(TOAD_STAGE, 1, k_r1); mm6x4_bg_row(TOAD_STAGE, 2, k_r2);
        return;
    case 5:                                                    /* $2D: redraw, clear the enemies */
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        if (m[M_BLOCK] < 6) { draw_block(o, m[M_BLOCK]++, 1); return; }
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
            if (s != o->slot && R(O_TYPE + s)) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF); }
        m[M_AWAKE] = 0; o->phase = 6; o->timer = 0; o->aux = 0;
        return;
    case 6:                                                    /* $3C: five blasts */
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        if (++o->timer >= 8) {
            o->timer = 0;
            child(o, FX, base + 160 + (int)(rnd(o, o->aux) % 96), 96 + (int)(rnd(o, o->aux + 9) % 64), 0, 0, 0);
            if (++o->aux >= 5) o->fate = 2;
        }
        return;
    }
    /* MAIN / FLIGHT: sub $36 runs; shootable on its phases $0B-$14 (L_A7CD) */
    int ph = o->aux / 7;
    o->cls = (uint8_t)(ph >= 0x0B ? 0x10 | 4 : 0xD0 | 4);
    en_anim(o, 0x36, o->aux, 1);
    if (++o->aux >= 147) o->aux = 0;
    if (o->phase == 3) {
        if (o->timer > 0) --o->timer;
        else {
            int fly = !(en_rng4_mix(0, 1, 0) & 3);                 /* $E4 = $E4 + $E5 */
            if (!fly) { if (m[M_LAST] == 1) m[M_RUN] = 0; else if (!(m[M_RUN] = (m[M_RUN] + 1) & 3)) fly = 1; }
            else { if (m[M_LAST] == 0) m[M_RUN] = 0; else if (!(m[M_RUN] = (m[M_RUN] + 1) & 3)) fly = 0; }
            if (!fly) {
                m[M_LAST] = 0; o->timer = 140;
                int d = dx_player(o), vx = d < 0x41 ? 0x1A1 : d < 0x61 ? 0x272 : 0x343;
                int s = child(o, BOMB, base + 0xD4, 0x60, 0, -vx, -0x4E5);
                (void)s;
            } else {
                m[M_LAST] = 1;
                int a = angle16(o);
                if (a >= 9) {
                    o->vx = -k_fx[a - 9]; o->vy = k_fy[a - 9]; o->phase = 4; o->timer = 0;
                }
            }
        }
    } else {                                                   /* flight (3D:A75F) */
        if (o->timer > 0) --o->timer;
        else {
            o->x += o->vx; o->y += o->vy;
            int x = px(o->x) - base, y = px(o->y), bounce = 0;
            if (o->vx < 0) {
                if (x <= 0x10) { o->x = (int32_t)(base + 0x10) << 8; bounce = 1; }
                else if (y <= 0x10) { o->y = 0x10 << 8; bounce = 1; }
                else if (y > 0xD0) { o->y = 0xD0 << 8; bounce = 1; }
                if (bounce) { o->timer = 20; o->vx = -o->vx; o->vy = -o->vy; }
            } else if (x > 0xB0) {
                o->x = (int32_t)(base + 0xB0) << 8; o->y = 0x80 << 8; o->timer = 140; o->phase = 3; o->aux = 0;
            }
        }
    }
    o->right = 0;
    if (en_take_hits(o) == 2) { o->fate = 0; o->phase = 5; m[M_BLOCK] = 0; o->hidden = 1; }
}

/* ---- $CD body part / contact zone (3A:$8824) -------------------------------
 * Sub $38 (the one above y 140): inert and unseen until its Escaroo wakes, then
 * contact 4 (68x68), shown. Sub 0 (y 152): never drawn, contact 4 (20x20). */
static void helper(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    o->hidden = 1;
    if (px(o->y) >= 140) { o->cls = 0xD0 | 4; o->hitbox = (uint8_t)en_hitbox(20, 20); return; }
    if (en_stage_ram()[M_AWAKE] != (px(o->x) >> 8) + 1) { o->cls = 0; return; }
    o->hidden = 0; o->cls = 0xD0 | 4; o->hitbox = (uint8_t)en_hitbox(68, 68);
    en_anim_hold(o, 0x38, 0);
}

AiFn mm6_ai4_toad(uint8_t mm4)
{
    switch (mm4) {
    case 0x18: return leader;
    case 0x1F: return kerone;
    case 0x2B: return escaroo;
    case 0x35: return lurker;
    case 0x61: return crawler;
    case 0x70: return swimmer;
    case 0xCD: return helper;
    default: return NULL;
    }
}
static void rain(const M4Layout *l, int page)
{
    uint8_t *m = en_stage_ram();
    int s = l->section[page], on = s == 1 || s == 2 || s == 3 || s == 7 || s == 8;
    if (!on && !m[M_RAIN]) return;
    for (int i = 0; i <= LAST_SLOT; ++i) {
        if (!R(O_TYPE + i)) continue;
        uint8_t f = R(O_FLAGS + i);
        W(O_FLAGS + i, on ? f | 0x20 : f & ~0x20);
    }
    m[M_RAIN] = (uint8_t)on;
}
void mm6_tick4_toad(void)
{
    const M4Layout *l = mm6x4_layout(1);
    int page = R(0x57);
    if (!l || page < 0 || page >= l->pages) return;
    rain(l, page);
    if (R(O_TYPE + 0) != 0x04) return;                                         /* Mega Man in control (3 = READY) */
    int x, y; en_player_pos(&x, &y);
    if (l->screen[page] < 8) { en_push_player(TOAD_STAGE, -0x80); return; }
    int c = en4_coll(TOAD_STAGE, x, y + 8);
    if (c == 0x8) en_push_player(TOAD_STAGE, 0x80);
    else if (c == 0xA) en_push_player(TOAD_STAGE, -0x80);
    else if (c == 0xC) {
        int v = (int16_t)(R(P_VY) << 8 | R(P_VYSUB)) + 0x4C;
        if (v > 0x700) v = 0x700;
        W(P_VY, (uint8_t)(v >> 8)); W(P_VYSUB, (uint8_t)v);
    }
}
