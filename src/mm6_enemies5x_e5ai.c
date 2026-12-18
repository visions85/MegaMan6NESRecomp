/* [E5] MM5 castle-only ordinary enemies: Wily 2's wheel mine $9E + its shots $9F and bubbles $BF, and Dark Man
 * 1's circler $5C. Every MM5 table is read from the ROM at run time (addresses below); MM5 RAM meanings from
 * tools/crossover/mm5/MM5_ENEMIES_0-3.md ("Entity RAM"). Kinds: mm6_enemies5x_e5.c / e5_castle_kind.
 *
 * $9E wheel mine (1C:$99FE; spawn code $29: shape $91, sub $99, hp 1; contact 5): a spiked mine on a valve wheel in
 * Wily 2's flooded pipe rooms. MM5 anim phases are emulated per object (sub, phase, tick; the AI's "lda #0 / sta
 * $0570" holds; the anim update after the AI advances the tick, durations from the descriptor).
 *   A WAIT ($99FE): anim $99 held at phase 0, faces the player; |dx| < $40 -> the anim runs, shape $C1 (shootable).
 *     At phase 3: timer ($0468) 12, JUMP (L9B86): yvel 2.58 up (02.95), faces the player, anim $9A -> B.
 *   B RISE ($9A30): timer counts down; at 0 it fires 3 shots $9F (L9B35) unless the middle one of the last volley
 *     is still out. Gravity step L9B17 (E7B7 with $A1 = $15, water gravity, probe $23: y + 8; while rising, a probe
 *     cell that is not water ($10 != $80) -> yvel FF.00: it never leaves the water). Rising: stay. Falling: on a
 *     solid cell -> C (anim $98, xvel 0); else -> D (anim held at phase 0, timer 12).
 *   C LAND ($9A9E): anim $98 held at phase 3; gravity; on the floor -> D (same frame).
 *   D ($9ABC): anim $98: at phase 3, $04B0 = 64 and shape $91 (closed); then 64 frames held -> A (anim $99).
 *     anim $9A (sinking): held; timer -1; at 0: timer 32, RNG ($E7 = $E6 + $E7) bit 0 clear -> JUMP; else
 *     gravity, landing -> anim $98.
 *   Bubbles (L9BA5, every state): every 120 / 40 frames alternately ($9BF1) a $BF (sub $8C) at x -+8 / y -8 (offsets
 *     $EB62 / $EBBC [$46 + right]), rising 1.00; $BF (1C:$9BF3) moves up (probe 6) and is deleted on a solid or
 *     non-water cell.
 *   Shots $9F (1C:$8CBC: raw x / y move; shape $86, contact 2, not shootable): anim $9C, angles 2 / 4 / 6 facing
 *     right (10 / 12 / 14 facing left) at F470 row $18 (1.598 px/f).
 *   RAM: phase = state (bits 0-1) | anim (bits 2-3: 0 $99, 1 $9A, 2 $98) | anim phase (bits 4-5) | bubble toggle
 *     (bit 6); timer = $0468 / $04B0; aux = the bubble timer ($0498); vx = the middle shot's slot | anim tick << 8
 *     | $1000 while the shape is $C1;
 *     vy = MM5's yvel (+ = down). Shots phase $80, bubbles $81.
 *
 * $5C circler (1C:$9C8A; spawn code $38: shape $C1, sub $6B, hp 5; contact 5): flies at 2.00 px/f (F470 row $08)
 *   toward a point 32 px above the player (the 16-way angle ECC2 re-aimed every frame) until within 3 px on both
 *   axes; then it snaps there and circles: angle 12 (left), every 6 frames (the first leg 3) the angle - 1 (12, 11,
 *   ... counter-clockwise on screen), carried by the player's own move each frame ($3C-$3E: his position at the
 *   end of the last frame, fixed $DEE2); after the angle has come round to 12 five more times ($0498 6) it flies on
 *   at angle 12 (left) for good (PC $9CB3).
 *   RAM: phase 0 init / 1 home / 2 circle / 3 away; timer = $0480; aux = angle ($0468) | circles left ($0498) << 4;
 *   vx / vy = the player's x / y (px) at the end of the last frame.
 *
 * State: the objects' fields only (NES RAM). MM6_E5_TRACE=1 prints [e5] lines per object per frame. */
#include "mm6_enemies5x_e5.h"
#include "mm6_enemies5_shots.h"
#include "mm6_crossover.h"
#include <stdio.h>
#include <stdlib.h>

static int trace_on(void) { const char *e = getenv("MM6_E5_TRACE"); return e && *e == '1'; }
#define TRACE(...) do { if (trace_on()) fprintf(stderr, __VA_ARGS__); } while (0)

static uint8_t fx(unsigned a) { const uint8_t *m = en_mm5(); return m ? m[0x3C000u + (a - 0xC000u)] : 0; }   /* fixed bank */
static uint8_t b1c(unsigned a) { const uint8_t *m = en_mm5(); return m ? m[0x1Cu * 0x2000u + (a & 0x1FFFu)] : 0; }
static void pl(int *x, int *y) { en_player_pos(x, y); }
/* fixed ECC2: the 16-way angle from (x, y) to (tx, ty) (0 up, 4 right, 8 down, 12 left; table $ED2B) */
static int angle16(int x, int y, int tx, int ty)
{
    int dy = ty - y, dx = tx - x, i = 0;
    int a = abs(dy) & 0xFF, b = abs(dx) & 0xFF;
    if (dy < 0) i = 4;
    if (dx < 0) i += 2;
    if (b < a) { int t = a; a = b; b = t; ++i; }
    int f = 0;
    if ((b >> 2) < a) { f = 1; if ((b >> 1) < a) f = 2; }
    return fx(0xED2Bu + (unsigned)(i * 4 + f)) & 15;
}
/* fixed F470: velocity of speed row `row` at angle a (magnitudes $F49E / $F4EE, dir $ED4B: bit 0 right, 1 left,
 * 2 down, 3 up); *right = the dir's right bit (EA65's hflip), unchanged without an x part */
static void f470(int a, int row, int *vx, int *vy, int *right)
{
    int i = (a & 7) | row, dir = fx(0xED4Bu + (unsigned)(a & 15));
    int mx = fx(0xF4EEu + (unsigned)i) << 8 | fx(0xF49Eu + (unsigned)i);
    int my = fx(0xF4EEu + (unsigned)(i ^ 4)) << 8 | fx(0xF49Eu + (unsigned)(i ^ 4));
    *vx = dir & 1 ? mx : dir & 2 ? -mx : 0;
    *vy = dir & 4 ? my : dir & 8 ? -my : 0;
    if (right && (dir & 3)) *right = (dir & 1) != 0;
}
/* contact-only MM5 box (shape size s: |dx| < $F0F1[s], |dy| < $F0B1[s]) as an MM6 hitbox (the player's half 8 x 12) */
static int box(int shape)
{
    int s = shape & 0x3F, w = 2 * (fx(0xF0F1u + (unsigned)s) - 8), h = 2 * (fx(0xF0B1u + (unsigned)s) - 12);
    return en_hitbox(w < 8 ? 8 : w, h < 8 ? 8 : h);
}
static int contact_of(const Obj *o) { return o->kd->contact > 15 ? 15 : o->kd->contact ? o->kd->contact : 1; }
static int water_at(const Obj *o, int dx, int dy) { return en4_coll(o->stage, px(o->x) + dx, px(o->y) + dy) == 8; }

/* ---- $9E wheel mine ---------------------------------------------------------------------------- */
enum { WM_WAIT, WM_RISE, WM_LAND, WM_SINK };
enum { WM_SHOT = 0x80, WM_BUBBLE = 0x81 };
enum { T_MINE = 0x9E, T_SHOT = 0x9F, T_BUBBLE = 0xBF, A_SHOT = 0x9C, A_BUBBLE = 0x8C };
static const uint8_t k_wm_anim[3] = {0x99, 0x9A, 0x98};
#define WM_ST(o) ((o)->phase & 3)
#define WM_AN(o) ((o)->phase >> 2 & 3)
#define WM_PH(o) ((o)->phase >> 4 & 3)
#define WM_OPEN 0x1000                               /* vx: shape $C1 (else $91) */
static void wm_set_anim(Obj *o, int an)              /* EA98: new sub, phase 0, tick 0 */
{
    o->phase = (o->phase & 0x43) | an << 2;
    o->vx &= 0xFF | WM_OPEN;
}
static void wm_state(Obj *o, int st) { o->phase = (o->phase & ~3) | st; }
static void wm_hold(Obj *o) { o->vx &= 0xFF | WM_OPEN; }   /* sta $0570 = 0 */
static void mine_shot(Obj *o)
{
    if (wiped5(o, T_SHOT)) { o->fate = 2; return; }
    class5(o, T_SHOT, 2);                                         /* shape $86: contact 2, not shootable */
    o->hitbox = (uint8_t)box(0x86);
    en_anim(o, A_SHOT, R(0xF3), 1);
    en_move_free(o);
}
static void mine_bubble(Obj *o)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    en_anim(o, A_BUBBLE, R(0xF3), 1);
    o->y -= 0x100;                                                /* E780 (probe 6): up 1.00 */
    if (px(o->y) < 8 || en_solid(en_tile(o->stage, px(o->x), px(o->y) - 6)) || !water_at(o, 0, -6)) o->fate = 2;
}
static void mine_bubbles(Obj *o)                                  /* L9BA5 */
{
    if (o->aux) { --o->aux; return; }
    int t = o->phase >> 6 & 1;
    o->aux = b1c(0x9BF1u + (unsigned)t);                          /* 120 / 40 */
    o->phase ^= 0x40;
    int i = 0x46 + (o->right ? 1 : 0);
    int s = en_spawn(o->stage, o->kd->type, px(o->x) + (int8_t)fx(0xEB62u + (unsigned)i), px(o->y) + (int8_t)fx(0xEBBCu + (unsigned)i), o->right);
    if (s < 0) return;
    W(O_PHASE + s, WM_BUBBLE);
}
static void mine_fire(Obj *o)                                     /* L9B35 */
{
    int base = o->right ? 0 : 8;
    for (int n = 2; n >= 0; --n) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), o->right);
        if (s < 0) return;
        base += 2;
        int vx, vy, r = o->right;
        f470(base, 0x18, &vx, &vy, &r);
        en_set_speed(s, vx, vy);
        W(O_PHASE + s, WM_SHOT);
        if (n == 1) o->vx = (o->vx & ~0xFF) | s;          /* $04E0: the middle one */
    }
}
static int mine_shot_out(const Obj *o)
{
    int s = o->vx & 0xFF;
    return s >= FIRST_SLOT && s <= LAST_SLOT && s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == WM_SHOT;
}
static void mine_jump(Obj *o)                                     /* L9B86 */
{
    o->vy = -0x295;
    wm_state(o, WM_RISE);
    en_face_player(o);
    wm_set_anim(o, 1);
}
static int mine_gravity(Obj *o)                                   /* L9B17: 1 = on the floor */
{
    static const int8_t k_x0[1] = {0};
    int r = en_fall4(o, 8, -8, k_x0, 1);
    if (!r) o->vy -= 0x40 - 0x15;                                 /* $A1 = $15 instead of $40 */
    if (o->vy < 0 && !water_at(o, 0, -8)) o->vy = 0x100;          /* rising out of the water: yvel FF.00 */
    return r == 1;
}
static void mine(Obj *o)
{
    if (o->phase == WM_SHOT) { mine_shot(o); return; }
    if (o->phase == WM_BUBBLE) { mine_bubble(o); return; }
    int shape = o->vx & WM_OPEN ? 0xC1 : 0x91;
    mine_bubbles(o);
    int ph = WM_PH(o);
    switch (WM_ST(o)) {
    case WM_WAIT:
        if (!ph) {
            wm_hold(o);
            en_face_player(o);
            int x, y; pl(&x, &y);
            if (abs(x - px(o->x)) < 0x40) { o->phase = (o->phase & ~0x30) | 1 << 4; ph = 1; shape = 0xC1; }
        } else if (ph == 3) { o->timer = 12; mine_jump(o); }
        break;
    case WM_RISE: {
        if (o->timer && !--o->timer && !mine_shot_out(o)) mine_fire(o);
        int fl = mine_gravity(o);
        if (o->vy <= 0) break;                                    /* rising */
        if (fl) {
            wm_state(o, WM_LAND); wm_set_anim(o, 2); o->timer = 0;
        } else {
            wm_state(o, WM_SINK); o->phase &= ~0x30; wm_hold(o); o->timer = 12;
        }
        break;
    }
    case WM_LAND:
        if (ph == 3) wm_hold(o);
        if (!mine_gravity(o)) break;
        wm_state(o, WM_SINK);
        /* fall through: $9ABC the same frame */
    case WM_SINK:
        if (WM_AN(o) == 2) {
            if (o->timer) {
                wm_hold(o);
                if (!--o->timer) { wm_state(o, WM_WAIT); wm_set_anim(o, 0); }
            } else if (WM_PH(o) == 3) { o->timer = 64; shape = 0x91; }
        } else {
            wm_hold(o);
            if (!--o->timer) {
                o->timer = 32;
                if (!(en_rng4_mix(2, 3, 3) & 1)) mine_jump(o);
                break;
            }
            if (mine_gravity(o)) wm_set_anim(o, 2);
        }
        break;
    }
    /* draw, then MM5's anim update (tick + 1; at the descriptor's duration the next phase) */
    int an = k_wm_anim[WM_AN(o)], n = en_anim_frames(o, an), d = n ? en_anim_len(o, an) / n : 1;
    en_anim_hold(o, an, WM_PH(o));
    int tick = (o->vx >> 8 & 0x0F) + 1;
    if (tick >= d) { tick = 0; o->phase = (o->phase & ~0x30) | ((WM_PH(o) + 1) % (n ? n : 1) & 3) << 4; }
    o->vx = (o->vx & 0xFF) | tick << 8 | (shape == 0xC1 ? WM_OPEN : 0);
    /* shape: $91 closed (contact 5, the buster passes / tinks by the table), $C1 open (contact 5, shootable) */
    o->hitbox = (uint8_t)box(shape);
    if (shape == 0xC1) { o->cls = (uint8_t)(0x10 | contact_of(o)); en_take_hits(o); }
    else { if (wiped5(o, T_MINE)) { o->fate = 2; return; } class5(o, T_MINE, contact_of(o)); }
    TRACE("[e5] $9E slot %d %d,%d st %d anim $%02X ph %d tick %d timer %d vy %d shape $%02X\n", o->slot, px(o->x), px(o->y),
          WM_ST(o), an, WM_PH(o), o->vx >> 8 & 0x0F, o->timer, o->vy, shape);
}

/* ---- $5C circler --------------------------------------------------------------------------------- */
enum { CI_INIT, CI_HOME, CI_CIRCLE, CI_AWAY };
static void circler(Obj *o)
{
    int x, y; pl(&x, &y);
    int vx, vy;
    if (o->phase == CI_INIT) { o->phase = CI_HOME; o->vx = x; o->vy = y; }
    int tx = x, ty = y - 32 < 0 ? 0 : y - 32;
    switch (o->phase) {
    case CI_HOME:
        if (abs(tx - px(o->x)) >= 3 || abs(ty - px(o->y)) >= 3) {
            f470(angle16(px(o->x), px(o->y), tx, ty), 0x08, &vx, &vy, &o->right);
            o->x += vx; o->y += vy;
            break;
        }
        o->x = (int32_t)tx << 8 | (o->x & 0xFF); o->y = (int32_t)ty << 8 | (o->y & 0xFF);
        o->phase = CI_CIRCLE; o->timer = 3; o->aux = 12 | 5 << 4;   /* $0498 6, less the start's pass at 12 */
        goto move;
    case CI_CIRCLE:
        if (!o->timer) {
            o->timer = 6;
            int a = ((o->aux & 15) - 1) & 15, c = o->aux >> 4;
            if (a == 12 && !--c) { o->phase = CI_AWAY; o->aux = 12; goto away; }
            o->aux = a | c << 4;
        }
    move:
        f470(o->aux & 15, 0x08, &vx, &vy, &o->right);
        o->x += vx; o->y += vy;
        --o->timer;
        if (y != o->vy) o->y += (int32_t)(y - o->vy) << 8;      /* his move since the last frame ($3E, $3C/$3D) */
        if (x != o->vx) o->x += (int32_t)(x - o->vx) << 8;
        break;
    case CI_AWAY:
    away:
        f470(12, 0x08, &vx, &vy, &o->right);
        o->x += vx; o->y += vy;
        break;
    }
    o->vx = x; o->vy = y;
    en_anim(o, 0x6B, R(0xF3), 1);
    o->cls = (uint8_t)(0x10 | contact_of(o));                     /* shape $C1: contact, shootable */
    o->hitbox = (uint8_t)box(0xC1);
    en_take_hits(o);
    TRACE("[e5] $5C slot %d %d,%d phase %d timer %d angle %d circles %d\n", o->slot, px(o->x), px(o->y), o->phase,
          o->timer, o->aux & 15, o->aux >> 4);
}

/* ---- registration ------------------------------------------------------------------------------- */
int e5_castle_kind(int k, int type, En5xAnim *x, int cap)
{
    static const uint8_t k_mine[][2] = {{T_MINE, 0x99}, {T_MINE, 0x9A}, {T_MINE, 0x98}, {T_SHOT, A_SHOT}, {T_BUBBLE, A_BUBBLE}};
    (void)k;
    if (type == 0x5C) return 0;                                   /* the spawn anim $6B only */
    if (type != T_MINE) return -1;
    int n = 0;
    for (unsigned i = 0; i < sizeof k_mine / sizeof k_mine[0] && n < cap; ++i, ++n) {
        x[n].type = k_mine[i][0]; x[n].sub = k_mine[i][1]; x[n].id = k_mine[i][1];
    }
    return n;
}
AiFn b5w_e5_ai(uint8_t type)
{
    switch (type) {
    case T_MINE: return mine;
    case 0x5C: return circler;
    default: return NULL;
    }
}
