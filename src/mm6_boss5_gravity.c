/* Mega Man 5's Gravity Man in MM6 (crossover stage 24; see mm6_enemies_ai.h, MM5 section,
 * and tools/crossover/mm5/MM5_BOSSES.md section 0). Body: MM5 type $81, one kind holding
 * every anim of the fight by MM5 sub-type ($01 stand / crouch, $02 run, $04 flip pose, $05
 * shoot, $31 airborne, $07 the shot $82; $03 the intro pose MM6's intro object shows).
 *
 * 07:$A000, a fixed 12-step script (no RNG); step t: dir $A245[t], sub $A251[t], xvel
 * $A25D/$A269[t], target x $A275[t]; the handler by sub >> 1:
 * - FLIP (sub 4, 07:A032): once sub 4 reaches phase 1, sub $31, $AF ^= 1 (the player's gravity:
 *   en5_set_flipped, mm6_gravity5.c), then he flies to the other surface: from the floor yvel
 *   +1.00 and reversed gravity (+$40 / f, cap 7) up to the ceiling probe $1D (y - 16); from the
 *   ceiling yvel FF.00 and gravity down to the floor probe $1C (y + 16); his own vflip changes
 *   when he crosses y $70. Landed: sub 4 until phase 1, next step.
 * - RUN (sub 2, 07:A0D0): x by xvel (2.00) in the step's direction, no terrain, until x passes
 *   the target (snapped to it), next step. No shooting.
 * - JUMP (sub 1, 07:A0FF): 20 frames of sub 1, sub 4 until phase 1, then sub $31, yvel $04.79
 *   (step 5, from the ceiling: $FB.1A, away from it), x by the step's xvel (3.10 / 2.3C);
 *   lands at y $B0 (floor) / $30 (ceiling), x = target; sub 4 until phase 1, then sub 1, 20
 *   frames in all, next step.
 * - SHOOT (07:A1D0, during the flights and jumps): faces the player; cadence $A287 (80, 20, 20)
 *   -> sub 5; at its tick 8 a shot $82 (shape $87, contact 4) from x -24 / +24 aimed with
 *   fixed ECC2 (16 directions) at speed set $10 (4.0 px/f, F470); at tick $10 sub $31.
 * Start: MM5's intro shell flips the player to the ceiling before the drop (0A:A2B3); MM6's
 * intro runs on the floor, so the flip is done on the body's first frame and the script starts
 * once the player stands on the ceiling (or after 120 frames). Death: $AF = 0 (0A:A129).
 *
 * RAM: phase = state | step << 4; timer = anim frame count; aux = anim sub; vy = yvel (+ down; the intro
 * wait count while the player falls to the ceiling);
 * vx = $0498 cadence count (bits 0-7) | cadence index $04B0 (8-9) | $0480 timer (10-14).
 * Children (the shot) have phase $80. */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include <stddef.h>
#include <stdlib.h>

enum { S_INTRO, S_INIT, S_FLIP, S_FLY_DOWN, S_FLY_UP, S_FLIP_LAND, S_RUN, S_CROUCH, S_AIR, S_LAND };
#define SHOT 0x80
#define CONTACT 5

/* MM5 PRG: bank b at CPU a (bank window), fixed $C000-$FFFF = banks $1E/$1F */
static const uint8_t *m5(unsigned b, unsigned a) { const uint8_t *p = en_mm5(); return p ? p + b * 0x2000u + (a & 0x1FFFu) : NULL; }
static const uint8_t *fx(unsigned a) { const uint8_t *p = en_mm5(); return p ? p + 0x3C000u + (a - 0xC000u) : NULL; }
static uint8_t tab(unsigned a, int i) { const uint8_t *p = m5(7, a); return p ? p[i] : 0; }

/* ---- MM5 anim emulation: phase ($0540) / tick ($0570) of sub o->aux ------------------------ */
static int dur(const Obj *o) { int n = en_anim_frames(o, o->aux); return n ? en_anim_len(o, o->aux) / n : 1; }
static int nph(const Obj *o) { int n = en_anim_frames(o, o->aux); return n ? n : 1; }
static int aphase(const Obj *o) { return (o->timer / dur(o)) % nph(o); }
static int atick(const Obj *o) { return o->timer % dur(o); }
static void set_sub(Obj *o, int id) { o->aux = id; o->timer = 0; }
static void anim_step(Obj *o)
{
    en_anim(o, o->aux, o->timer, 1);
    if (++o->timer >= dur(o) * nph(o)) o->timer = 0;
}

/* packed fields in vx */
static int v6(const Obj *o) { return o->vx & 0xFF; }
static int cidx(const Obj *o) { return o->vx >> 8 & 3; }
static int t480(const Obj *o) { return o->vx >> 10 & 31; }
static void pack(Obj *o, int v, int c, int t) { o->vx = (v & 0xFF) | (c & 3) << 8 | (t & 31) << 10; }

static int state(const Obj *o) { return o->phase & 15; }
static int step(const Obj *o) { return o->phase >> 4 & 15; }
static void go(Obj *o, int s) { o->phase = (o->phase & 0xF0) | s; }

static int ppx(void) { int x, y; en_player_pos(&x, &y); return x; }
static int ppy(void) { int x, y; en_player_pos(&x, &y); return y; }

/* ---- the shot $82 ------------------------------------------------------------- *
 * Shape $87: contact 4, not shootable; tables 0 but Water Wave / Star Crash $80: every other shot
 * passes, those two delete it (wiped5 / class5). */
static void shot(Obj *o)
{
    if (wiped5(o, 0x82)) { o->fate = 2; return; }
    class5(o, 0x82, 4);
    o->hitbox = (uint8_t)en_hitbox(4, 4);
    en_anim(o, 0x07, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);                                      /* 07:A28A: EA86 + EA65, no terrain */
    int sx = px(o->x) - CAM_X, sy = px(o->y);
    if (sx < -8 || sx > 263 || sy < -8 || sy > 247) o->fate = 2;
}
/* fixed ECC2 from the shot at (x, y) to the player, then F470 with speed set $10 */
static void aim(int slot, int x, int y, int *vx, int *vy)
{
    int ddy = ppy() - y, ddx = ppx() - x, idx = 0;
    int a = abs(ddy) & 0xFF, b = abs(ddx) & 0xFF;          /* 8-bit distances, as MM5's */
    if (ddy < 0) idx = 4;
    if (ddx < 0) idx += 2;
    if (b < a) { int t = a; a = b; b = t; ++idx; }        /* $01 = the larger */
    int k = 0;
    if ((b >> 2) < a) { ++k; if (((b >> 2) << 1) < a) ++k; }
    const uint8_t *t2b = fx(0xED2B), *dirs = fx(0xED4B), *lo = fx(0xF49E), *hi = fx(0xF4EE);
    (void)slot;
    if (!t2b) { *vx = *vy = 0; return; }
    int d16 = t2b[idx * 4 + k], dir = dirs[d16], i = (d16 & 7) | 0x10;
    int mx = hi[i] << 8 | lo[i], my = hi[i ^ 4] << 8 | lo[i ^ 4];
    *vx = dir & 1 ? mx : dir & 2 ? -mx : 0;
    *vy = dir & 4 ? my : dir & 8 ? -my : 0;
}

/* ---- the body --------------------------------------------------------------------- */
static void next_step(Obj *o)                              /* 07:A1B6 */
{
    int t = step(o) + 1;
    if (t >= 12) t = 0;
    o->phase = t << 4 | S_INIT;
}
static void shoot(Obj *o)                                  /* 07:A1D0 */
{
    o->right = ppx() > px(o->x);                          /* 850B: face the player, dir kept */
    if (o->aux == 0x05) {
        int tk = atick(o);
        if (tk == 8) {
            int x = px(o->x) + (o->right ? 24 : -24), y = px(o->y);
            int s = en_spawn(o->stage, o->kd->type, x, y, o->right);
            if (s >= 0) {
                int vx, vy;
                W(O_PHASE + s, SHOT);
                aim(s, x, y, &vx, &vy);
                en_set_speed(s, vx, vy);
            }
        } else if (tk == 0x10) set_sub(o, 0x31);
        return;
    }
    int v = v6(o), c = cidx(o);
    if (!v) { v = tab(0xA287, c); if (++c >= 3) c = 0; }
    pack(o, --v, c, t480(o));
    if (!v) set_sub(o, 0x05);
}
static int solid_at(const Obj *o, int dy) { return en_solid(en_tile(o->stage, px(o->x), px(o->y) + dy)); }
static void land_flip(Obj *o) { set_sub(o, 0x04); o->vy = 0; go(o, S_FLIP_LAND); }

static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) { en5_set_flipped(0); return; }  /* 0A:A129: $AF = 0 */
    o->cls = 0x10 | CONTACT;                              /* shape $CB all fight */
    o->hitbox = (uint8_t)en_hitbox(24, 24);
    int t = step(o);
    switch (state(o)) {
    case S_INTRO:                                         /* 0A:A2B3: the player to the ceiling first */
        if (!en_player_placed()) { o->vy = 0; break; }       /* a restart in the room: wait for him */
        if (!o->vy) { en5_set_flipped(1); set_sub(o, 0x01); o->up = 0; o->vx = 0; }
        ++o->vy;                                          /* frames waited */
        o->right = ppx() > px(o->x);
        if (!((o->vy > 4 && R(0xAD) && ppy() < 0x60) || o->vy >= 120)) break;
        o->vy = 0; o->vx = 0; o->phase = S_INIT;
        /* fall through */
    case S_INIT: {                                        /* 07:A000 */
        int sub = tab(0xA251, t), dir = tab(0xA245, t);
        (void)dir;
        set_sub(o, sub);
        o->vx = (o->vx & ~0x7C00);                        /* $0480 = 0 (its handlers set it) */
        go(o, sub == 1 ? S_CROUCH : sub == 2 ? S_RUN : S_FLIP);
        if (sub == 2) o->right = (tab(0xA245, t) & 1) != 0;   /* EA65: hflip by dir */
        if (state(o) == S_RUN) goto run;
        if (state(o) == S_CROUCH) goto crouch;
    }   /* fall through */
    case S_FLIP:                                          /* 07:A032 */
        if (aphase(o) == 0) break;
        set_sub(o, 0x31);
        en5_set_flipped(!en5_flipped());
        if (o->up) { o->vy = 0x100; go(o, S_FLY_DOWN); goto fly_down; }   /* EA1E: FF.00 */
        o->vy = -0x100; go(o, S_FLY_UP);                  /* EA29: +1.00 */
        /* fall through */
    case S_FLY_UP:                                        /* 07:A08F / A0A8 */
        if (px(o->y) < 0x70) o->up = 1;
        shoot(o);
        o->vy -= 0x40; if (o->vy < -0x700) o->vy = -0x700;    /* E9E1 */
        o->y += o->vy;                                    /* E999 */
        if (solid_at(o, -16)) {                           /* E7A8, probe $1D */
            int c = px(o->y) - 16;
            o->y = (int32_t)(((c | 15) + 1 + 16) << 8);
            land_flip(o);
        }
        break;
    case S_FLY_DOWN:
    fly_down:                                             /* 07:A05E / A077 */
        if (px(o->y) >= 0x70) o->up = 0;
        shoot(o);
        o->y += o->vy;                                    /* E7B7, probe $1C */
        o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        if (solid_at(o, 16)) {
            int c = px(o->y) + 16;
            o->y = (int32_t)(((c & ~15) - 16) << 8);
            land_flip(o);
        }
        break;
    case S_FLIP_LAND:                                     /* 07:A0C7 */
        if (aphase(o) != 0) next_step(o);
        break;
    case S_RUN:
    run: {                                                /* 07:A0D0 */
        int xv = tab(0xA269, t) << 8 | tab(0xA25D, t), tx = tab(0xA275, t);
        int page = px(o->x) & ~0xFF;
        o->x += o->right ? xv : -xv;
        int x = px(o->x) & 0xFF;
        if (o->right ? x > tx : x < tx) { o->x = (int32_t)((page | tx) << 8); next_step(o); }
        break;
    }
    case S_CROUCH:
    crouch: {                                             /* 07:A0FF */
        if (o->aux == 0x01) {
            int n = t480(o);
            if (!n) n = 20;
            pack(o, v6(o), cidx(o), --n);
            if (n) break;
            set_sub(o, 0x04);
        }
        if (aphase(o) == 0) break;
        set_sub(o, 0x31);
        o->vy = t == 5 ? 0x4E6 : -0x479;                  /* $FB.1A / $04.79 (+ = up in MM5) */
        go(o, S_AIR);
    }   /* fall through */
    case S_AIR: {                                         /* 07:A150 */
        int xv = tab(0xA269, t) << 8 | tab(0xA25D, t);
        int dir = tab(0xA245, t), landed = -1;
        o->x += dir & 1 ? xv : -xv;                       /* EA65 */
        shoot(o);
        if (!o->up) {                                     /* E968 */
            o->y += o->vy;
            o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
            if (px(o->y) > 0xB0) landed = 0xB0;
        } else if (o->vy > 0) {                           /* moving away from the ceiling */
            o->y += o->vy;
            o->vy -= 0x40; if (o->vy < -0x700) o->vy = -0x700;
        } else {
            o->y += o->vy;
            o->vy -= 0x40; if (o->vy < -0x700) o->vy = -0x700;
            if (px(o->y) <= 0x30) landed = 0x30;
        }
        if (landed < 0) break;
        o->y = (int32_t)(landed << 8);                    /* 07:A180 */
        o->x = (int32_t)(((px(o->x) & ~0xFF) | tab(0xA275, t)) << 8);
        o->vy = 0;
        o->right = (dir & 1) != 0;
        pack(o, v6(o), cidx(o), 20);
        go(o, S_LAND);
        set_sub(o, 0x04);
        break;
    }
    case S_LAND: {                                        /* 07:A1A0 */
        if (o->aux != 0x01) {
            if (aphase(o) == 0) break;
            set_sub(o, 0x01);
        }
        int n = t480(o) - 1;
        pack(o, v6(o), cidx(o), n);
        if (n <= 0) next_step(o);
        break;
    }
    default:
        o->phase = S_INIT;
    }
    anim_step(o);
}

static void ai(Obj *o)
{
    if (o->slot == 8) { body(o); return; }
    if (o->phase == SHOT) shot(o);
    else o->fate = 2;
}

AiFn mm6_boss5_gravity(uint8_t mm5)
{
    return mm5 == 0x81 ? ai : NULL;
}
