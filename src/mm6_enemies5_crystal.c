/* MM5 enemies of Crystal Man's stage (crossover stage 31; mm6_enemies_ai.h, MM5 section;
 * owners of shared types: tools/crossover/enemies/MM6_OBJECT_NOTES.md section 11).
 * Numbers: tools/crossover/mm5/MM5_ENEMIES_4-7.md, read again from the MM5 code (addresses below).
 * Shared types placed here belong to other files: $17 $22 $2E $53 (stone), $20 (gravity). This file
 * owns $10 rider carrier (+ $11 rider), $13 bomber (+ $14 bomb), $18 shield walker, $26 falling
 * crystal, $2A crystal shooter (+ $2D shot), $31 triple-shot walker (+ $32 pellets) and $67 walker.
 * Conventions as mm6_enemies5_napalm.c (anim t, shapes from MM5's range tables, children = the
 * parent's type with phase = role | $80 (| $40 once initialised), aux = the parent's slot). Probes
 * (fixed $C807 / $C8E2): V$07 y+6 x -5/5, V$15 y+12 x -11/0/11, V$20 y+54 x 0; H$0E x+6 y -5/5,
 * H$16 x+12 y -11/0/11, H$18 x+7 y -11/0/11. Spawn x speeds: bank 1B $9D12 / $9DA2 / $9DAA. */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include <stddef.h>
#include <stdlib.h>

/* ---- shared helpers ------------------------------------------------------ */
static int m5(int bank, int a) { const uint8_t *p = en_mm5(); return p ? p[bank * 0x2000 + (a & 0x1FFF)] : 0; }
static int s8(int v) { return v > 127 ? v - 256 : v; }
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int tick_of(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static void shape(Obj *o, int sh, int contact)
{
    int i = sh & 0x3F;
    o->cls = (uint8_t)(((sh & 0x40) ? 0x10 : 0x60) | ((sh & 0x80) ? contact : 0));
    if (!(sh & 0xC0)) o->cls = 0;
    o->hitbox = (uint8_t)en_hitbox(2 * (m5(0x1F, 0xF0F1 + i) - 5), 2 * (m5(0x1F, 0xF0B1 + i) - 10));
}
static int speed_of(int a, int row, int *sx, int *sy)
{
    int i = (a & 7) | row;
    *sx = m5(0x1F, 0xF4EE + i) << 8 | m5(0x1F, 0xF49E + i);
    *sy = m5(0x1F, 0xF4EE + (i ^ 4)) << 8 | m5(0x1F, 0xF49E + (i ^ 4));
    return m5(0x1F, 0xED4B + (a & 15));
}
static int off_x(int i) { return s8(m5(0x1F, 0xEB62 + i)); }
static int off_y(int i) { return s8(m5(0x1F, 0xEBBC + i)); }
static int spawn_child(Obj *o, int role, int x, int y, int right)
{
    int s = en_spawn(o->stage, o->kd->type, x, y, right);
    if (s >= 0) { W(O_PHASE + s, role); W(O_AUX + s, o->slot); W(O_TIMER + s, 0); }
    return s;
}
static int child_alive(const Obj *o, int role)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && (R(O_PHASE + s) & 0xBF) == role
            && R(O_AUX + s) == o->slot) return 1;
    return 0;
}
/* the parent (slot p) is still there: same type, not a child */
static int parent_alive(const Obj *o, int p)
{
    return p >= FIRST_SLOT && p <= LAST_SLOT && R(O_TYPE + p) == R(O_TYPE + o->slot) && !(R(O_PHASE + p) & 0x80);
}
static int first(Obj *o) { if (o->phase & 0x40) return 0; o->phase |= 0x40; return 1; }
static void turn(Obj *o) { o->right = !o->right; o->vx = -o->vx; }
/* MM5's solid rule at an offset (collision nibble bit 0; MM6's map where there is no MM5 cell) */
static int solid5(const Obj *o, int dx, int dy)
{
    int x = px(o->x) + dx, y = px(o->y) + dy, c = en4_coll(o->stage, x, y);
    return c < 0 ? en_solid(en_tile(o->stage, x, y)) : (c & 1);
}

/* ---- $10 rider carrier (1C:$8A65) + $11 rider (1C:$8B12) -------------------
 * Carrier (shape $80, hp 2, contact 3; it tests the shots itself, EFF8 + 809D: shootable here):
 *      spawns its rider $11 (shape $C1, hp 3, sub $47, wide) 24 px above, yvel 2.00 up, xvel 1.414,
 *      a 20-frame counter; moves raw at 0.797 px/f (spawn speed index 1), turning every 60 frames;
 *      when the rider is gone it explodes (A54D, no drop). Killed: the rider takes its dir and hops
 *      off (PC $8B42, yvel FF.C0).
 * Rider: x and facing copied from the carrier each frame; raw vertical move at 2.00 px/f, the
 *      direction reversed every 20 frames. HOP: E7B7 probe $07, landing -> yvel 5.A8 up; EA3F probe
 *      $0E at 1.414 px/f, a wall turns it round with yvel FF.00.
 * RAM: carrier aux = rider slot (0 before), timer = the 60 counter; rider aux = carrier slot,
 *      timer = the 20 counter. */
enum { RC_MOVE = 1, RC_RIDER = 0x80, RC_HOP = 0x81 };
static void rider(Obj *o)
{
    static const int8_t k_x[2] = {-5, 5};
    if (first(o)) o->hp = 3;
    shape(o, 0xC1, 3);
    if (hits_self(o, 0x11) >= 2) return;                 /* $11's own tables, not the carrier's */
    if ((o->phase & 0xBF) == RC_HOP) {
        en_anim(o, 0x47, R(0xF3), 1);
        if (en_fall4(o, 6, -6, k_x, 2) == 1) o->vy = -0x5A8;
        o->vx = o->right ? 0x16A : -0x16A;
        if (en_walk4(o, 6, k_x, 2)) { turn(o); o->vy = 0x100; }
        return;
    }
    int p = o->aux;
    en_anim(o, 0x47, R(0xF3), 1);
    if (parent_alive(o, p)) {
        o->x = en_get_x(p);
        o->right = !(R(O_VX + p) & 0x80);                  /* the carrier's facing: its x speed's sign */
    }
    if (!o->vy) o->vy = -0x200;
    if (!o->timer) o->timer = 20;
    if (!--o->timer) { o->timer = 20; o->vy = -o->vy; }
    o->vx = 0;
    en_move_free(o);
}
static void carrier(Obj *o)
{
    if ((o->phase & 0xBF) >= RC_RIDER) { rider(o); return; }
    shape(o, 0xC0, 3);                                    /* shape $80 + the AI's own shot test */
    if (!o->phase) {
        o->phase = RC_MOVE; o->timer = 60;
        en_face_player(o);
        int s = spawn_child(o, RC_RIDER, px(o->x), px(o->y) - 24, o->right);
        if (s >= 0) { en_set_speed(s, 0, -0x200); W(O_TIMER + s, 20); }
        o->aux = s < 0 ? 0 : s;
    }
    o->vx = o->right ? 0xCC : -0xCC;
    int r = en_take_hits(o);
    if (r == 2) {                                         /* 1C:$8AF0: the rider hops off */
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
            if (R(O_TYPE + s) == R(O_TYPE + o->slot) && (R(O_PHASE + s) & 0xBF) == RC_RIDER && R(O_AUX + s) == o->slot) {
                W(O_PHASE + s, RC_HOP | 0x40);
                en_set_speed(s, o->right ? 0x16A : -0x16A, 0x40);
            }
        return;
    }
    en_anim(o, 0x48, R(0xF3), 1);
    if (!child_alive(o, RC_RIDER)) { o->fate = 5; SOUND(0x35); return; }
    o->vy = 0;
    en_move_free(o);
    if (!--o->timer) { o->timer = 60; turn(o); }
}

/* ---- $13 bomber (1C:$8DE5) + $14 bomb (1C:$8E57) -----------------------------
 * FLY (sub $27): raw move at 1.50 px/f the way it faced at spawn; |dx| < 8 -> DROP (sub $28, 12 x
 *      3 frames, no move): the last frame of phase 7 drops a bomb $14 (sub $2B, shape $C1, hp 1, y +
 *      16, yvel FF.C0) and a type $01 effect (sub $2A, 3 x 5 frames, at the bomber, no contact; $01's
 *      routine is an RTS: frame id 0 deletes it); the last frame of phase 11 -> sub $29 (PC $8E53:
 *      EA65 only) and it flies on for good.
 * Bomb: E7B7 probe $07; landing -> explodes (A54D, no drop). */
enum { BO_FLY = 1, BO_DROP, BO_GONE, BO_BOMB = 0x80, BO_FX = 0x81 };
static void bomber(Obj *o)
{
    static const int8_t k_x[2] = {-5, 5};
    if ((o->phase & 0xBF) == BO_FX) {
        o->cls = 0;
        W(O_INBOX + o->slot, 0);
        int n = en_anim_frames(o, 0x2A);
        if (o->timer >= (n - 1) * tick_of(o, 0x2A)) { o->fate = 2; return; }   /* phase 3: frame id 0 */
        en_anim(o, 0x2A, o->timer++, 0);
        return;
    }
    if ((o->phase & 0xBF) == BO_BOMB) {
        if (first(o)) o->hp = 1;
        shape(o, 0xC1, 6);
        if (hits_self(o, 0x14) >= 2) return;             /* $14's own tables */
        en_anim(o, 0x2B, 0, 1);
        if (en_fall4(o, 6, -6, k_x, 2) == 1) { o->fate = 5; SOUND(0x35); }
        return;
    }
    shape(o, 0xC0, 5);
    if (!o->phase) { o->phase = BO_FLY; en_face_player(o); }
    if (en_take_hits(o) == 2) return;
    switch (o->phase) {
    case BO_FLY: case BO_GONE:
        en_anim(o, o->phase == BO_GONE ? 0x29 : 0x27, R(0xF3), 1);
        o->vx = o->right ? 0x180 : -0x180; o->vy = 0;
        en_move_free(o);
        if (o->phase == BO_FLY && dx_player(o) < 8) { o->phase = BO_DROP; o->timer = 0; }
        return;
    case BO_DROP: {
        int t = o->timer, d = tick_of(o, 0x28);
        en_anim_hold(o, 0x28, t / d);
        o->timer = (o->timer + 1) & 0xFF;
        if (t % d != d - 1) return;
        if (t / d == 7) {
            int s = spawn_child(o, BO_BOMB, px(o->x), px(o->y) + 16, o->right);
            if (s >= 0) en_set_speed(s, 0, 0x40);
            if (s >= 0) spawn_child(o, BO_FX, px(o->x), px(o->y), o->right);   /* 1C:$8E44: only after the bomb */
        }
        if (t / d == 11) o->phase = BO_GONE;
        return;
    }
    default:
        o->fate = 2;
    }
}

/* ---- $18 shield walker (1D:$A43D) ------------------------------------------
 * WALK (sub $23): EA3F probe $18 (x +- 7) at 2.00 px/f; then V$20 (54 px below its centre) must be
 *      solid; a wall or no floor there -> TURN (sub $24, 5 x 5): the last frame of phase 2 turns it,
 *      of phase 4 -> WALK. Shots: it is shootable only by a shot moving the way it faces (from
 *      behind, EFF8 dir test), frontal shots tink: MM6's class 3 (shield in front). Contact 6, hp 6. */
enum { SW_WALK = 1, SW_TURN };
static void shield_walker(Obj *o)
{
    static const int8_t k_y[3] = {-11, 0, 11};
    if (!o->phase) { o->phase = SW_WALK; en_face_player(o); }
    shape(o, 0xD2, 6);
    o->cls = 0x30 | 6;
    if (en_take_hits(o) == 2) return;
    if (o->phase == SW_WALK) {
        en_anim(o, 0x23, R(0xF3), 1);
        o->vx = o->right ? 0x200 : -0x200;
        if (!en_walk4(o, 7, k_y, 3) && solid5(o, 0, 54)) return;
        o->phase = SW_TURN; o->timer = 0;
    }
    int t = o->timer, d = tick_of(o, 0x24);
    en_anim_hold(o, 0x24, t / d);
    o->timer = (o->timer + 1) & 0xFF;
    if (t % d != d - 1) return;
    if (t / d == 2) turn(o);
    if (t / d == 4) o->phase = SW_WALK;
}

/* ---- $26 falling crystal (1D:$A7BE) ------------------------------------------
 * FALL: from y $30 at its spawn x, yvel FF.00 then gravity (E968: raw move, then yvel - $40, no
 *      terrain), shown (shape $96: contact 4). y >= $E8 -> WAIT: hidden, y $30,
 *      $A82E[($E6 += $E5) & 3] = 10 / 60 / 120 / 10 frames, then FALL again.
 * Shots (1C:809D): shape bit 6 clear and every table 0 -> no effect, shots pass through (class
 *      $D); Water Wave / Star Crash have $80 (1C:80BF): deleted outright (en_take_hits; the list
 *      entry comes back), the wave going on, the Star Crash spent (class5's class 1).
 * RAM: phase = state; aux = the wait. */
enum { FC_FALL = 1, FC_WAIT };
static void crystal(Obj *o)
{
    if (!o->phase) { o->phase = FC_FALL; o->vy = 0x100; o->vx = 0; }
    if (o->phase == FC_WAIT) {
        W(O_INBOX + o->slot, 0);
        o->hidden = 1; o->cls = 0;
        if (--o->aux > 0) return;
        o->phase = FC_FALL; o->vy = 0x100;
    }
    if (en_take_hits(o) == 2) return;                     /* the framework's bit-7 rule: $26 is the kind */
    shape(o, 0x96, 4);
    class5(o, 0x26, o->cls & 0x0F);
    en_anim(o, 0x22, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    o->vx = 0;
    en_move_free(o);
    en_gravity4(o);
    if (px(o->y) < 0xE8) return;
    o->aux = m5(0x1D, 0xA82E + (en_rng4_mix(2, 1, 2) & 3));
    o->phase = FC_WAIT; o->hidden = 1; o->cls = 0;
    o->y = 0x30 << 8; o->vy = 0;
}

/* ---- $2A crystal shooter (1C:$8E61) + $2D shot (1C:$8F13) ----------------------
 * CLOSED (sub $4D, shape $88, then $80 after the first cycle: not shootable): a cooldown (var3,
 *      120 after a cycle, facing the player meanwhile); var0 counts up: below 8 it faces the player,
 *      at 8 a shot $2D (shape $87, sub $5A, dir as its own, offset $2A / $2B: x -+20, y - 4, xvel
 *      2.00), at 60 -> OPEN (sub $7D 5 x 5, shape $C0: shootable).
 * OPEN: the last frame of phase 4 holds the anim (frame 4) while its shot lives; then CLOSED, var0
 *      0, cooldown 120.
 * Shot: sub $5A to its end (6 x 3), then sub $7C (shape $85) waiting; the parent gone -> explodes;
 *      the parent open -> sub $96 and a raw flight at 2.00 px/f. Contact 8, not shootable (shapes
 *      $87 / $85): the buster and Power Stone (table 1) tink, the other weapons pass (table 0),
 *      Water Wave / Star Crash ($80, 1C:80BF) delete it outright (wiped5 / class5, $2D's tables).
 * RAM: phase = state | $20 after the first cycle; timer = var0 / anim t; aux = cooldown. */
enum { CS_CLOSED = 1, CS_OPEN, CS_HOLD, CS_CYCLED = 0x20, CS_SHOT = 0x80, CS_WAIT = 0x81, CS_FLY = 0x82 };
static void cs_shape(Obj *o, int sh)
{
    shape(o, sh, 8);
    class5(o, 0x2D, o->cls & 0x0F);
}
static void cs_shot(Obj *o)
{
    first(o);
    if (wiped5(o, 0x2D)) { o->fate = 2; return; }
    int st = o->phase & 0xBF, p = o->aux;
    if (st == CS_SHOT) {
        cs_shape(o, 0x87);
        int len = en_anim_len(o, 0x5A);
        en_anim(o, 0x5A, o->timer, 0);
        if (++o->timer < len) return;
        o->phase = CS_WAIT | 0x40; o->timer = 0; st = CS_WAIT;
    }
    if (st == CS_WAIT) {
        cs_shape(o, 0x85);
        en_anim(o, 0x7C, o->timer, 1);
        o->timer = (o->timer + 1) & 0xFF;
        if (!parent_alive(o, p)) { o->fate = 5; SOUND(0x35); return; }
        int ps = R(O_PHASE + p) & ~CS_CYCLED;
        if (ps != CS_OPEN && ps != CS_HOLD) return;
        o->phase = CS_FLY | 0x40; o->timer = 0;
    }
    cs_shape(o, 0x85);
    en_anim(o, 0x96, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    o->vx = o->right ? 0x200 : -0x200; o->vy = 0;
    en_move_free(o);
}
static void shooter(Obj *o)
{
    if (o->phase & 0x80) { cs_shot(o); return; }
    if (!o->phase) { o->phase = CS_CLOSED; o->timer = 0; o->aux = 0; en_face_player(o); }
    int st = o->phase & ~CS_CYCLED, cyc = o->phase & CS_CYCLED;
    if (st == CS_CLOSED) shape(o, cyc ? 0x80 : 0x88, 6); else shape(o, 0xC0, 6);
    if (en_take_hits(o) == 2) return;
    switch (st) {
    case CS_CLOSED:
        en_anim(o, 0x4D, R(0xF3), 1);
        if (o->aux) { en_face_player(o); if (--o->aux) return; }
        ++o->timer;
        if (o->timer < 8) { en_face_player(o); return; }
        if (o->timer == 8) {
            int i = o->right ? 0x2B : 0x2A;
            spawn_child(o, CS_SHOT, px(o->x) + off_x(i), px(o->y) + off_y(i), o->right);
            return;
        }
        if (o->timer != 60) return;
        o->phase = CS_OPEN | cyc; o->timer = 0;
        shape(o, 0xC0, 6);
        /* fall through */
    case CS_OPEN: {
        int t = o->timer, d = tick_of(o, 0x7D);
        en_anim_hold(o, 0x7D, t / d);
        o->timer = (o->timer + 1) & 0xFF;
        if (t != 4 * d + d - 1) return;
        o->phase = CS_HOLD | cyc;
    }
        /* fall through */
    case CS_HOLD:
        en_anim_hold(o, 0x7D, 4);
        if (child_alive(o, CS_SHOT) || child_alive(o, CS_WAIT) || child_alive(o, CS_FLY)) return;
        o->phase = CS_CLOSED | CS_CYCLED; o->timer = 0; o->aux = 120;
        return;
    default:
        o->fate = 2;
    }
}

/* ---- $31 triple-shot walker (1C:$9C08) + $32 pellets (1C:$9C80) ----------------
 * Sub $01 (12 x 3) loops; on frame 2 of each cycle var0 counts up and on every second cycle it
 *      fires 3 pellets $32 (shape $C7, hp 1, sub 4 / 3 / 2 at angles $02 / $00 / $0E: up-right, up,
 *      up-left, F470 row $10 = 4.00 px/f, offset $55 / $56: x -+4, y - 12). Moves: E7B7 probe $15;
 *      the probe point under its leading foot (x +- 11) must be solid, then EA3F probe $16 (x +- 12)
 *      at 0.50 px/f; no floor there (or in the air) or a wall turns it (dir only).
 * Pellet: raw move up by its y speed and sideways by its x speed (no terrain), drawn unflipped.
 * RAM: timer = anim t (0-35); aux = var0. */
enum { TW_WALK = 1, TW_PELLET = 0x80 };
static void triple(Obj *o)
{
    static const int8_t k_x[3] = {-11, 0, 11};
    if ((o->phase & 0xBF) == TW_PELLET) {
        if (first(o)) o->hp = 1;
        shape(o, 0xC7, 3);
        if (hits_self(o, 0x32) >= 2) return;             /* $32's own tables, not the walker's */
        en_anim(o, o->timer, 0, 1);                       /* the sub (2-4) kept in timer */
        o->right = 0;
        en_move_free(o);
        return;
    }
    if (!o->phase) { o->phase = TW_WALK; o->timer = 0; o->aux = 0; en_face_player(o); }
    shape(o, 0xC8, 7);
    if (en_take_hits(o) == 2) return;
    int len = en_anim_len(o, 0x01);
    if (len <= 0) len = 36;
    int t = o->timer;
    en_anim(o, 0x01, t, 1);
    o->timer = (t + 1) % len;
    if (t == 2 && !(++o->aux & 1)) {
        static const uint8_t k_ang[3] = {0x0E, 0x00, 0x02};
        for (int n = 2; n >= 0; --n) {
            int i = o->right ? 0x56 : 0x55;
            int s = spawn_child(o, TW_PELLET, px(o->x) + off_x(i), px(o->y) + off_y(i), 0);
            if (s < 0) break;
            int sx, sy, dir = speed_of(k_ang[n], 0x10, &sx, &sy);
            en_set_speed(s, (dir & 1) ? sx : (dir & 2) ? -sx : 0, -sy);   /* E94A: always up */
            W(O_TIMER + s, 2 + n);
        }
    }
    int landed = en_fall4(o, 12, -12, k_x, 3) == 1;
    o->vx = o->right ? 0x80 : -0x80;
    if (landed && solid5(o, o->right ? 11 : -11, 12)) {
        static const int8_t k_y[3] = {-11, 0, 11};
        if (!en_walk4(o, 12, k_y, 3)) return;
    }
    turn(o);
}

/* ---- $67 walker (1D:$AB13) ----------------------------------------------------
 * E7B7 probe $15; on the floor EA3F probe $16 at 1.00 px/f, a wall turns it round. Sub $8F. */
static void walker(Obj *o)
{
    static const int8_t k_x[3] = {-11, 0, 11};
    if (!o->phase) { o->phase = 1; en_face_player(o); }
    shape(o, 0xC0, 3);
    if (en_take_hits(o) == 2) return;
    en_anim(o, 0x8F, R(0xF3), 1);
    if (en_fall4(o, 12, -12, k_x, 3) != 1) return;
    o->vx = o->right ? 0x100 : -0x100;
    if (en_walk4(o, 12, k_x, 3)) turn(o);
}

AiFn mm6_ai5_crystal(uint8_t mm5)
{
    switch (mm5) {
    case 0x10: return carrier;
    case 0x13: return bomber;
    case 0x18: return shield_walker;
    case 0x26: return crystal;
    case 0x2A: return shooter;
    case 0x31: return triple;
    case 0x67: return walker;
    default: return NULL;
    }
}

/* once per frame while the stage is in play (stage-wide state: en_stage_ram() bytes 0-14) */
void mm6_tick5_crystal(void)
{
}
