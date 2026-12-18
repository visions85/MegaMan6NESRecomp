/* MM5 enemies of Gravity Man's stage (crossover stage 24; mm6_enemies_ai.h, MM5 section;
 * owners of shared types: tools/crossover/enemies/MM6_OBJECT_NOTES.md section 11).
 * Numbers: tools/crossover/mm5/MM5_ENEMIES_0-3.md (addresses below), checked against the
 * MM5 code where noted.
 *
 * Types written here: $06 / $07 / $08 gravity switch zones, $20 Power Muscler (also Gyro,
 * Napalm, Crystal), $23 swinging arm (also Wave), $28 flipping pod + its $29 blob, $36
 * flipping double-shot turret + its $58 shot, $3A stretching walker, $60 pop-up gun + its
 * $61 shot, $66 bobbing diver (also Gyro).
 *
 * Placed variants: MM5 tells some placements apart by their list code (upside-down arms
 * and turrets, the visible zone, Gyro's diver sub-type). The code is not in our object
 * lists, so g5_code() finds the object's MM5 list entry (stage bank $AA00-$AB80) at run
 * time and the spawn tables (1B:$9A42 flags, $9AD2 type) give its flags.
 *
 * RAM: phase = state (bit 7: a child; G_INIT = the first frame done), timer = frames in
 * the state, aux = a per-type counter / child slot. */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include "mm6_crossover5.h"
#include "mm6_crossover.h"   /* [E5] mm6x_mm5_stage */
#include <stddef.h>
#include <stdlib.h>

/* ---- shared helpers ------------------------------------------------------ */
static int pl_x(void) { int x, y; en_player_pos(&x, &y); return x; }
static int pl_y(void) { int x, y; en_player_pos(&x, &y); return y; }
static int dx_player(const Obj *o) { return abs(pl_x() - px(o->x)); }
static int dy_player(const Obj *o) { return abs(pl_y() - px(o->y)); }
/* an MM5 anim phase lasts (ticks + 1) frames: d = en_anim_len / en_anim_frames */
static int anim_tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
/* MM5 shape size index -> MM6 hitbox: the contact table (fixed $F0F1 / $F0B1) less the
 * buster's reduce (5, 10), doubled (the framework's convention for the kinds' boxes) */
static int hb_shape(int size)
{
    static const uint8_t k[][2] = {
        [0x00] = {16, 20}, [0x01] = {14, 18}, [0x04] = {16, 60}, [0x07] = {10, 14}, [0x0A] = {14, 14},
        [0x0C] = {18, 24}, [0x0D] = {20, 20}, [0x10] = {14, 24}, [0x11] = {16, 16}, [0x13] = {14, 28},
        [0x14] = {14, 32}, [0x15] = {14, 36}, [0x2E] = {24, 36}, [0x30] = {14, 20},
    };
    if (size < 0 || size >= (int)(sizeof k / sizeof k[0]) || !k[size][0]) size = 0;
    int w = 2 * (k[size][0] - 5), h = 2 * (k[size][1] - 10);
    return en_hitbox(w < 4 ? 4 : w, h < 4 ? 4 : h);
}
/* the MM5 list code of a placed object (its entry in the stage bank's list at $AA00 / $AA80 /
 * $AB00 / $AB80, matched by MM5 screen, x, y and type), -1 when not found */
static int g5_code(const Obj *o)
{
    const M4Layout *L = mm6x5_layout(mm6x_mm5_stage(o->stage));   /* [E5] castle stages too */
    const uint8_t *m = en_mm5();
    int x = px(o->x), y = px(o->y), page = x >> 8;
    if (!L || !m || page < 0 || page >= L->pages || L->screen[page] < 0) return -1;
    const uint8_t *b = m + (unsigned)(mm6x_mm5_stage(o->stage)) * 0x2000u, *t = m + 0x1Bu * 0x2000u;   /* [E5] castle stages too */
    for (int i = 0; i < 128 && b[0x0A00 + i] != 0xFF; ++i) {
        int c = b[0x0B80 + i];
        if (b[0x0A00 + i] == (uint8_t)L->screen[page] && b[0x0A80 + i] == (x & 255) && b[0x0B00 + i] == y && c < 0xC0 &&
            t[0x1AD2 + c] == o->kd->type)
            return c;
    }
    return -1;
}
static int g5_flags(int code) { return code < 0 || !en_mm5() ? 0 : en_mm5()[0x1Bu * 0x2000u + 0x1A42u + (unsigned)code]; }
/* MM5 fixed ECC2: the 16-way angle to the player (0 up, 4 right, 8 down, 12 left) */
static int angle16(const Obj *o)
{
    int dy = pl_y() - px(o->y), dx = pl_x() - px(o->x), y = 0;
    int a = abs(dy) & 0xFF, b = abs(dx) & 0xFF;
    if (dy < 0) y = 4;
    if (dx < 0) y += 2;
    if (b < a) { int t = a; a = b; b = t; ++y; }        /* b = the bigger one */
    int f = 0;
    if ((b >> 2) < a) { f = 1; if ((b >> 1) < a) f = 2; }
    const uint8_t *m = en_mm5();                         /* fixed $ED2B */
    return m ? m[0x1Fu * 0x2000u + 0x0D2Bu + (unsigned)(y * 4 + f)] & 15 : 0;
}
/* MM5 fixed F470: velocity of speed row `row` at angle a (tables $F49E / $F4EE, dir $ED4B) */
static void f470(Obj *o, int a, int row)
{
    const uint8_t *f = en_mm5() + 0x1Fu * 0x2000u - 0xE000u;
    if (!en_mm5()) return;
    int i = (a & 7) | row, dir = f[0xED4B + (a & 15)];
    int mx = f[0xF4EE + i] << 8 | f[0xF49E + i], my = f[0xF4EE + (i ^ 4)] << 8 | f[0xF49E + (i ^ 4)];
    o->vx = dir & 1 ? mx : dir & 2 ? -mx : 0;
    o->vy = dir & 4 ? my : dir & 8 ? -my : 0;
}
static int solid5(const Obj *o, int dx, int dy)
{
    int c = en4_coll(o->stage, px(o->x) + dx, px(o->y) + dy);
    return c > 0 && (c & 1);
}
static int my_child(const Obj *o, int s, int role)
{
    return s >= FIRST_SLOT && s <= LAST_SLOT && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == role;
}

/* ---- $06 / $07 / $08 gravity switch zones (05:A000 / 05:A035) -------------
 * Invisible (code $44: a $06 drawn with anim $62); no contact, never hit. While the
 * player overlaps its shape box (codes $42 / $43 shape $04: 16 x 60; $44 / $45 shape $02:
 * 16 x 116; $46 shape $03: 120 x 20): $06 flips him when he is right of it (x >= zone),
 * $07 when he is left of it, $08 when he is above it (y < zone); else normal gravity.
 * The flip flag is the framework's (en5_set_flipped); the player's inverted physics are
 * Gravity Man's worker's. MM5 plays sound $3F on a change (no MM6 counterpart: none).
 * phase = G_INIT | box index (0: 16x60, 1: 16x116, 2: 120x20) | $10 drawn. */
enum { G_INIT = 0x40 };
static void zone(Obj *o)
{
    static const uint8_t k_box[3][2] = {{16, 60}, {16, 116}, {120, 20}};
    W(O_INBOX + o->slot, 0);
    o->cls = 0;
    if (!(o->phase & G_INIT)) {
        int c = g5_code(o), box = o->kd->type == 0x08 ? 2 : 0;
        if (c == 0x44 || c == 0x45) box = 1;
        o->phase = G_INIT | box | (c == 0x44 ? 0x10 : 0);
    }
    if (o->phase & 0x10) en_anim(o, 0x62, R(0xF3), 1); else o->hidden = 1;
    const uint8_t *b = k_box[o->phase & 3];
    int x = pl_x(), y = pl_y();
    if (abs(x - px(o->x)) >= b[0] || abs(y - px(o->y)) >= b[1]) return;
    int f = o->kd->type == 0x06 ? x >= px(o->x) : o->kd->type == 0x07 ? x < px(o->x) : y < px(o->y);
    en5_set_flipped(f);
}

/* ---- $20 Power Muscler (1C:9264) --------------------------------------------
 * WAIT: anim $39 phase 0 held, 60 frames the first time (42 later). JUMP: xvel 1.766
 * toward the player, yvel 5.656 up, anim $39 phase 1 held. AIRBORNE: each frame, the
 * 16-way angle to the player exactly 8 (straight below) -> STOMP; else the gravity move
 * (probe $0F: y+28 at x -15 / 0 / +15) and the terrain-checked x move (probe $12: x+-16,
 * rows -27 -12 3 18 27; a wall turns it round); landed -> LAND. STOMP: hangs 10 frames
 * (at 4 left: the effect $01 sub $3B at its position), then drops 4 px/f (no gravity)
 * until it lands. LAND: anim $3A (sound $36: none in MM6), at phase 3's step -> WAIT 42.
 * hp 13, contact 8, shape $EE. aux = the wait length. Child: effect (anim $3B, once). */
enum { PM_WAIT = 0, PM_AIR, PM_STOMP, PM_DROP, PM_LAND, PM_FX = 0x80 };
static void muscler_fx(Obj *o)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (o->timer >= en_anim_len(o, 0x3B)) { o->fate = 2; return; }
    en_anim(o, 0x3B, o->timer++, 0);
}
static void muscler(Obj *o)
{
    static const int8_t k_xs[3] = {-15, 0, 15}, k_ys[5] = {-27, -12, 3, 18, 27};
    if (o->phase == PM_FX) { muscler_fx(o); return; }
    if (!(o->phase & G_INIT)) { o->phase = G_INIT | PM_WAIT; o->aux = 60; o->timer = 0; }
    int st = o->phase & 7;
    switch (st) {
    case PM_WAIT:
        en_anim_hold(o, 0x39, 0);
        if (++o->timer < o->aux) break;
        en_face_player(o);                                 /* EC16 + EC30 */
        o->vx = o->right ? 0x1C4 : -0x1C4; o->vy = -0x5A8;
        o->phase = G_INIT | PM_AIR; o->timer = 0;
        en_anim_hold(o, 0x39, 1);
        break;
    case PM_AIR: {
        en_anim_hold(o, 0x39, 1);
        if (angle16(o) == 8) { o->phase = G_INIT | PM_STOMP; o->timer = 10; break; }
        int landed = en_fall4(o, 28, -28, k_xs, 3) == 1;
        if (en_walk4(o, 16, k_ys, 5)) { o->vx = -o->vx; o->right = o->vx > 0; }
        if (landed) { o->phase = G_INIT | PM_LAND; o->timer = 0; }
        break;
    }
    case PM_STOMP:
        en_anim_hold(o, 0x39, 1);
        if (o->timer == 4) {
            int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), o->right);
            if (s >= 0) W(O_PHASE + s, PM_FX);
        }
        if (--o->timer <= 0) { o->phase = G_INIT | PM_DROP; o->vy = 0x400; }
        break;
    case PM_DROP:                                          /* E747: 4 px/f down, terrain-checked */
        en_anim_hold(o, 0x39, 1);
        o->vy = 0x400;
        if (en_fall4(o, 28, -28, k_xs, 3) == 1) { o->phase = G_INIT | PM_LAND; o->timer = 0; }
        break;
    case PM_LAND: {
        int d = anim_tick(o, 0x3A);
        en_anim(o, 0x3A, o->timer, 1);
        if (o->timer++ == 4 * d - 1) { o->phase = G_INIT | PM_WAIT; o->timer = 0; o->aux = 42; o->vx = 0; }
        break;
    }
    }
    en_take_hits(o);
}

/* ---- $23 swinging arm (1C:95A8) ----------------------------------------------
 * Indestructible, its body harmless (shape $01 without the contact bit). Anim $4C (10
 * phases) loops; on the last frame of phase 9 it flips its hflip, so the next swing goes
 * to the other side (sound $38 at phase 2: none in MM6). The hurt point is the arm's tip:
 * MM5 moves its position by dy $9635[p] (down; up when mounted upside down, code $0F /
 * flags $C8) and dx $963F[p] (right with hflip, else left) and tests the player against
 * shape $01 (14 x 18), contact 4. Here an invisible child at that point (class $D, contact
 * 4). The arm's hflip starts clear (flags bit 7: no facing at spawn).
 * phase = G_INIT (| $10 upside down); timer = anim clock; aux = tip slot + 1. */
enum { ARM_TIP = 0x81 };
static void arm_tip(Obj *o)
{
    int p = o->aux - 1;
    o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    o->cls = 0xD0 | 4;
    o->hitbox = (uint8_t)en_hitbox(2 * (14 - 8), 2 * (18 - 12));   /* MM5 contact |dx| < 14, |dy| < 18 */
    if (p < FIRST_SLOT || p > LAST_SLOT || R(O_TYPE + p) != R(O_TYPE + o->slot) || R(O_AUX + p) != o->slot + 1) o->fate = 2;
}
static void arm(Obj *o)
{
    static const uint8_t k_dy[10] = {52, 36, 8, 8, 8, 8, 8, 8, 8, 36}, k_dx[10] = {0, 28, 44, 44, 44, 44, 44, 44, 44, 28};
    if (o->phase == ARM_TIP) { arm_tip(o); return; }
    if (!(o->phase & G_INIT)) {
        o->phase = G_INIT | ((g5_flags(g5_code(o)) & 0x40) ? 0x10 : 0);
        o->right = 0; o->timer = 0; o->aux = 0;
    }
    o->up = (o->phase & 0x10) != 0;
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    int d = anim_tick(o, 0x4C), len = 10 * d, t = o->timer;
    en_anim(o, 0x4C, t, 1);
    int p = (t / d) % 10;
    if (t == len - 1) o->right = !o->right;
    o->timer = (t + 1) % len;
    /* the tip */
    int s = o->aux - 1;
    if (!my_child(o, s, ARM_TIP) || R(O_AUX + s) != o->slot + 1) {
        s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), 0);
        if (s < 0) { o->aux = 0; return; }
        W(O_PHASE + s, ARM_TIP); W(O_AUX + s, o->slot + 1);
        o->aux = s + 1;
    }
    int x = px(o->x) + (o->right ? k_dx[p] : -k_dx[p]), y = px(o->y) + (o->up ? -k_dy[p] : k_dy[p]);
    if (y < 0) y = 0;
    W(O_XPAGE + s, x >> 8); W(O_X + s, x); W(O_Y + s, y); W(O_YPAGE + s, 0);
}

/* ---- $28 pod (1C:9875) and its $29 blob (1C:98F9) ----------------------------
 * The pod never moves; anim $53 held. While its vflip equals the player's gravity state it
 * keeps one blob: when the last is gone it drops a new one at (0, +20) (flipped: (0, -20)),
 * as its child (flags & $40 copied). When the player's gravity differs it shows anim phase
 * 1, 9 frames later turns over (vflip) and goes on. hp 3, contact 4, shape $D0.
 * Blob $29 (hp 1, contact 3, shape $C7): falls (yvel FF.00, gravity; flipped: up, reverse
 * gravity; probe $13 / $14: y +-4) with its anim held; deleted when it leaves the screen
 * vertically; on landing its anim runs (phases 1-3) and phase 4's frame id 0 despawns it.
 * pod: phase = G_INIT | $10 flipped | $20 turning; timer = turning clock; aux = blob slot + 1.
 * blob: phase BLOB | $40 landed; timer = frames since landing. */
enum { BLOB = 0x82 };
static void blob(Obj *o)
{
    static const int8_t k_x0[1] = {0};
    o->cls = 0x10 | 3;
    o->hitbox = (uint8_t)hb_shape(0x07);
    if (!(o->phase & 0x20)) { o->phase |= 0x20; o->hp = 1; }   /* its own hp */
    if (hits_self(o, 0x29)) return;                        /* and its own tables ($28's differ) */
    if (o->phase & 0x40) {
        if (o->timer >= 3 * anim_tick(o, 0x54)) { o->fate = 2; return; }
        en_anim_hold(o, 0x54, 1 + o->timer++ / anim_tick(o, 0x54));
        return;
    }
    en_anim_hold(o, 0x54, 0);
    if (en_fall5(o, 4, -4, k_x0, 1) == 1) { o->phase |= 0x40; o->timer = 0; o->vy = 0; return; }
    if (px(o->y) < 0 || px(o->y) >= 0xF0) o->fate = 2;
}
static void pod(Obj *o)
{
    if ((o->phase & ~0x60) == BLOB) { blob(o); return; }
    if (!(o->phase & G_INIT)) { o->phase = G_INIT; o->timer = 0; o->aux = 0; }
    o->up = (o->phase & 0x10) != 0;
    int d = anim_tick(o, 0x53);
    if (o->phase & 0x20) {                                 /* 1C:98D0: phase 1 runs to var3 8 */
        en_anim_hold(o, 0x53, 1);
        if (++o->timer >= d) { o->phase ^= 0x10 | 0x20; o->up = !o->up; }
    } else if (o->up != en5_flipped()) {
        o->phase |= 0x20; o->timer = 0;
        en_anim_hold(o, 0x53, 1);
    } else {
        int s = o->aux - 1;
        if (!(s >= FIRST_SLOT && s <= LAST_SLOT && R(O_TYPE + s) == R(O_TYPE + o->slot) && (R(O_PHASE + s) & ~0x60) == BLOB)) {
            s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) + (o->up ? -20 : 20), 0);
            o->aux = 0;
            if (s >= 0) {
                W(O_PHASE + s, BLOB);
                W(O_FLAGS + s, R(O_FLAGS + s) | (o->up ? 0x80 : 0));
                en_set_speed(s, 0, o->up ? -0x100 : 0x100);   /* yvel FF.00 / 01.00 */
                o->aux = s + 1;
            }
        }
    }
    en_take_hits(o);
}

/* ---- $36 turret (1C:8CC2) and its $58 shot (1C:8DE2) --------------------------
 * INIT: remembers the player's gravity state, timer 60. IDLE (anim $0A): faces the player;
 * outside 96 x 32 the timer is reloaded to 60, else counted down; at 0 -> FIRE (anim $0C):
 * phase 0's step (var3 4): two shots $58 at (+-16, 0), 2 px/f right / left; phase 1's step
 * -> IDLE (timer 60). The player's gravity changes -> FLIP (anim $0D): yvel +1.00 up when on
 * the floor (FF.00 down when on the ceiling), toggles its vflip at phase 0's var3 8, anim
 * $0A again at phase 1's var3 8; it moves every frame of the flip: down with gravity
 * (probe $21: y+12, x -7 / +7) or up with reverse gravity (probe $22: y-12) until it
 * reaches the floor / ceiling -> LAND (anim $0B), when its anim leaves phase 0 -> INIT.
 * Code $1A (flags $40) starts upside down on a ceiling. hp 3, contact 4, shape $F0.
 * Shot $58: anim $0E, raw 2 px/f, contact 2, not shootable, drawn with the turret's vflip;
 * tables 0 (shots pass) but Water Wave / Star Crash $80: deleted (wiped5 / class5).
 * phase = G_INIT | state | $10 upside down; timer; aux = the gravity state seen + 1. */
enum { TU_IDLE = 0, TU_FIRE, TU_FLIP, TU_LAND, TU_SHOT = 0x83 };
static void turret_shot(Obj *o)
{
    if (wiped5(o, 0x58)) { o->fate = 2; return; }
    class5(o, 0x58, 2);
    o->hitbox = (uint8_t)hb_shape(0x07);
    en_anim(o, 0x0E, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);
}
/* 1 = reached the floor (going down) or the ceiling (going up) */
static int turret_move(Obj *o)
{
    o->y += o->vy;
    if (o->vy >= 0) {
        if (solid5(o, -7, 12) || solid5(o, 7, 12)) { o->y = (int32_t)(((px(o->y) + 12) & ~15) - 12) << 8; return 1; }
        o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
    } else {
        if (solid5(o, -7, -12) || solid5(o, 7, -12)) { o->y = (int32_t)((((px(o->y) - 12) & ~15) + 16) + 12) << 8; return 1; }
        o->vy -= 0x40; if (o->vy < -0x700) o->vy = -0x700;
    }
    return 0;
}
static void turret(Obj *o)
{
    if (o->phase == TU_SHOT) { turret_shot(o); return; }
    if (!(o->phase & G_INIT)) {
        o->phase = G_INIT | ((g5_flags(g5_code(o)) & 0x40) ? 0x10 : 0) | TU_IDLE;
        o->timer = 60; o->aux = en5_flipped() + 1;
    }
    o->up = (o->phase & 0x10) != 0;
    int st = o->phase & 3, t = o->timer;
    switch (st) {
    case TU_IDLE:
        en_anim(o, 0x0A, R(0xF3), 1);
        en_face_player(o);
        if (en5_flipped() + 1 != o->aux) {
            o->phase = (o->phase & ~3) | TU_FLIP; o->timer = 0;
            o->vy = o->up ? 0x100 : -0x100;               /* EA29 / EA1E */
            break;
        }
        if (dx_player(o) >= 0x60 || dy_player(o) >= 0x20) o->timer = 60;
        if (--o->timer <= 0) { o->phase = (o->phase & ~3) | TU_FIRE; o->timer = 0; }
        break;
    case TU_FIRE: {
        int d = anim_tick(o, 0x0C);
        en_anim(o, 0x0C, t, 1);
        if (t == d - 1)
            for (int i = 0; i < 2; ++i) {
                int s = en_spawn(o->stage, o->kd->type, px(o->x) + (i ? 16 : -16), px(o->y), i);
                if (s < 0) break;
                en_set_speed(s, i ? 0x200 : -0x200, 0);
                W(O_PHASE + s, TU_SHOT);
                W(O_FLAGS + s, R(O_FLAGS + s) | (o->up ? 0x80 : 0));
            }
        o->timer = t + 1;
        if (t == 2 * d - 1) { o->phase = (o->phase & ~3) | TU_IDLE; o->timer = 60; }
        break;
    }
    case TU_FLIP: case TU_LAND:
        if (st == TU_LAND) {
            en_anim(o, 0x0B, t, 1);
            o->timer = t + 1;
            if (o->timer >= anim_tick(o, 0x0B)) {
                o->phase = (o->phase & ~3) | TU_IDLE; o->timer = 60; o->aux = en5_flipped() + 1;
            }
            break;
        }
        {
            int d = anim_tick(o, 0x0D);
            if (t < 2 * d) en_anim(o, 0x0D, t, 1); else en_anim(o, 0x0A, R(0xF3), 1);
            if (t == d - 1) { o->phase ^= 0x10; o->up = !o->up; }
            if (t < 255) o->timer = t + 1;
            if (turret_move(o)) { o->phase = (o->phase & ~3) | TU_LAND; o->timer = 0; o->vy = 0; }
        }
        break;
    }
    en_take_hits(o);
}

/* ---- $3A stretching walker (1C:97F6) ---------------------------------------------
 * WALK (anim $67): raw x move at 0.5 px/f the way it faced at spawn (toward the player), no
 * gravity, no walls; 48 frames the first time, 96 later -> STRETCH (anim $68, 17 phases):
 * on each phase's last frame: phase 16 -> WALK, turned round, shape $C0; odd phases
 * 1..15: y += -4 -4 -4 -4 +4 +4 +4 +4 and shape $C0 $D0 $D3 $D4 $D5 $D4 $D3 $D0 (its
 * hitbox grows upward and back). hp 4, contact 4. timer = frames in the state. */
enum { SW_WALK = 0, SW_STRETCH };
static void stretcher(Obj *o)
{
    static const int8_t k_dy[8] = {-4, -4, -4, -4, 4, 4, 4, 4};
    static const uint8_t k_sh[8] = {0x00, 0x10, 0x13, 0x14, 0x15, 0x14, 0x13, 0x10};
    if (!(o->phase & G_INIT)) {
        o->phase = G_INIT | SW_WALK; o->timer = 0; o->aux = 48;
        en_face_player(o);
        o->vx = o->right ? 0x80 : -0x80;
        o->hitbox = (uint8_t)hb_shape(0x00);
    }
    if ((o->phase & 1) == SW_WALK) {
        en_anim(o, 0x67, o->timer, 1);
        en_move_free(o);
        if (++o->timer >= o->aux) { o->phase = G_INIT | SW_STRETCH; o->timer = 0; }
    } else {
        int d = anim_tick(o, 0x68), t = o->timer++;
        en_anim(o, 0x68, t, 0);
        if (t % d == d - 1) {
            int p = t / d;
            if (p == 16) {
                o->phase = G_INIT | SW_WALK; o->timer = 0; o->aux = 96;
                o->hitbox = (uint8_t)hb_shape(0x00);
                o->vx = -o->vx; o->right = o->vx > 0;
            } else if (p & 1) {
                o->y += k_dy[p >> 1] * 256;
                o->hitbox = (uint8_t)hb_shape(k_sh[p >> 1]);
            }
        }
    }
    en_take_hits(o);
}

/* ---- $60 pop-up gun (1D:A6DA) and its $61 shot (1C:8CBC) ---------------------------
 * HIDDEN (anim $89 held at phase 0, shape $CA: contact and shootable even hidden): waits
 * for |dx| < 64 and |dy| < 16. Then the anim runs (it faces the player every frame); each
 * phase's step (var3 4; the first at once): phases 0-2 rise 4 px with shape $D1 / $C0 /
 * $CC; phase 9 fires a shot $61 at (+-12, -4), 2 px/f the way it faces; phases 16-18 sink
 * 4 px with shape $C0 / $D1 / $CA; phase 19 -> 30 frames held (anim at phase 0), HIDDEN.
 * hp 2, contact 4. Shot $61: tables 0 (shots pass) but Water Wave / Star Crash $80: deleted
 * (wiped5 / class5). timer = frames since the trigger (phase p's step at 5p). */
enum { PG_HIDDEN = 0, PG_UP, PG_SHOT = 0x84 };
static void popgun_shot(Obj *o)
{
    if (wiped5(o, 0x61)) { o->fate = 2; return; }
    class5(o, 0x61, 4);
    o->hitbox = (uint8_t)hb_shape(0x07);
    en_anim(o, 0x8A, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);
}
static void popgun(Obj *o)
{
    static const uint8_t k_rise[3] = {0x11, 0x00, 0x0C}, k_sink[3] = {0x00, 0x11, 0x0A};
    if (o->phase == PG_SHOT) { popgun_shot(o); return; }
    if (!(o->phase & G_INIT)) { o->phase = G_INIT | PG_HIDDEN; o->timer = 0; o->hitbox = (uint8_t)hb_shape(0x0A); }
    if ((o->phase & 1) == PG_HIDDEN) {
        en_anim_hold(o, 0x89, 0);
        if (o->timer) --o->timer;
        else if (dx_player(o) < 0x40 && dy_player(o) < 0x10) { o->phase = G_INIT | PG_UP; o->timer = 0; }
    }
    if ((o->phase & 1) == PG_UP) {
        int d = anim_tick(o, 0x89), t = o->timer++;
        int ph = t ? (t + d - 1) / d : 0;
        en_face_player(o);
        if (ph < 19 || (ph == 19 && t == 19 * d)) en_anim_hold(o, 0x89, ph); else en_anim_hold(o, 0x89, 0);
        if (t % d == 0 && t <= 19 * d) {
            if (ph <= 2) { o->y -= 4 << 8; o->hitbox = (uint8_t)hb_shape(k_rise[ph]); }
            else if (ph == 9) {
                int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 12 : -12), px(o->y) - 4, o->right);
                if (s >= 0) { en_set_speed(s, o->right ? 0x200 : -0x200, 0); W(O_PHASE + s, PG_SHOT); }
            } else if (ph >= 16 && ph <= 18) { o->y += 4 << 8; o->hitbox = (uint8_t)hb_shape(k_sink[ph - 16]); }
        }
        if (t == 19 * d + 30) { o->phase = G_INIT | PG_HIDDEN; o->timer = 0; }
    }
    en_take_hits(o);
}

/* ---- $66 bobbing diver (1D:A965) ---------------------------------------------------
 * HOVER (anim phase 0 held, shape $D1): 0.5 px/f vertically, up first, the direction
 * reversed every 8 frames; after 8 reversals (64 frames) -> DIVE (phase 1 held, shape
 * $C0): 32 frames at 1.598 px/f toward the player (16-way angle, F470 speed row $18),
 * then HOVER again where it stopped. No terrain. hp 2, contact 3. Gravity's code $3F has
 * anim $86, Gyro's $36 anim $1C. timer = frames in the state; aux = the anim id. */
enum { DV_HOVER = 0, DV_DIVE };
static void diver(Obj *o)
{
    if (!(o->phase & G_INIT)) {
        o->phase = G_INIT | DV_HOVER; o->timer = 0;
        o->aux = g5_code(o) == 0x36 || !en_anim_frames(o, 0x86) ? 0x1C : 0x86;
    }
    if ((o->phase & 1) == DV_HOVER) {
        en_anim_hold(o, o->aux, 0);
        o->hitbox = (uint8_t)hb_shape(0x11);
        int t = o->timer++;
        o->vx = 0; o->vy = (t >> 3) & 1 ? 0x80 : -0x80;
        en_move_free(o);
        if (o->timer >= 64) {
            o->phase = G_INIT | DV_DIVE; o->timer = 0;
            f470(o, angle16(o), 0x18);
        }
    } else {
        en_anim_hold(o, o->aux, 1);
        o->hitbox = (uint8_t)hb_shape(0x00);
        en_move_free(o);
        if (++o->timer >= 32) { o->phase = G_INIT | DV_HOVER; o->timer = 0; o->vx = o->vy = 0; }
    }
    en_take_hits(o);
}

AiFn mm6_ai5_gravity(uint8_t mm5)
{
    switch (mm5) {
    case 0x06: case 0x07: case 0x08: return zone;
    case 0x20: return muscler;
    case 0x23: return arm;
    case 0x28: return pod;
    case 0x36: return turret;
    case 0x3A: return stretcher;
    case 0x60: return popgun;
    case 0x66: return diver;
    default: return NULL;
    }
}

/* once per frame while the stage is in play (stage-wide state: en_stage_ram() bytes 0-14) */
void mm6_tick5_gravity(void)
{
}
