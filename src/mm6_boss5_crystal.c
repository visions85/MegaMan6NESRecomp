/* Mega Man 5's Crystal Man in MM6 (crossover stage 31; see mm6_enemies_ai.h, MM5 section,
 * and tools/crossover/mm5/MM5_BOSSES.md section 7). Body: MM5 type $83, one kind holding
 * every anim of the fight by MM5 sub-type ($24 stand / jump / land, $25 hover, $27 the
 * bouncing crystal, $26 the aimed crystal, $1F the intro pose MM6's intro object shows).
 * Fight flow as mm6_boss5_charge.c (the reference): MM6's intro, then the body's AI in slot 8
 * from MM5's morph (sub $24, shape $CC, PC 07:$A290), en_boss_hits every frame.
 *
 * 07:$A290 (read from the ROM; MM5 anim phase / tick are modelled by Obj.timer = frames since
 * the sub-type was set, as the anim engine counts them after the AI):
 * - STAND (sub $24): waits until the anim leaves phase 0 (9 frames), then (A2A2) dir toward
 *   the player (EC16 only: the sprite's facing is NOT turned), |dx| >= $50 -> FAR (yvel
 *   $06.ED, xvel $00.B8) else NEAR (yvel $05.A8, xvel $00.E2). In the air the anim tick is
 *   cleared every frame: phase 1 (record $45) is held.
 * - Air: E7B7 probe $1C (y +16 / -16, x 0), EA3F probe $1E (x +-12, y 0).
 *   FAR: on the first falling frame, if a crystal ($84 / $85) exists he just falls on (that
 *   frame without moving), else HOVER. NEAR: on the first falling frame ($E6 + $E5) & 1 == 0
 *   -> HOVER, else he falls on; a wall flips his direction (852F) and every air frame his
 *   facing turns to the player with the direction kept (850B).
 * - HOVER (sub $25, no movement): at phase 8 tick 0 (frame 40) FAR: four bouncing crystals
 *   ($84, sub $27, directions 2 6 10 14 at speed set $10 = 2.D4 / 2.D4); NEAR: one aimed
 *   crystal ($85, sub $26, ECC2's 16 directions at speed set $10). At tick 4 (frame 44): sub
 *   $24 phase 1 and the fall goes on.
 * - LAND: phase 2; when its tick reaches 8: sub $24; NEAR: up to 3 hops in a row (v6), each
 *   facing the player (EC16 + EC30) with the near speeds; else STAND.
 * - $84 (07:$A434): vertical move by its dir with probe $13 (y +-4; a hit flips the vertical
 *   dir and skips the horizontal move), else horizontal with probe $1A (x +-4; a hit flips
 *   it); t starts at 0 (EAA4 clears the $F0 written before it) and is decremented: deleted
 *   after 256 frames; touching the player (contact box 10 x 14) deletes it (82B8 hurts him
 *   unless he is invulnerable). Contact 3.
 * - $85 (07:$A28A): straight, no terrain, contact 4; deleted off screen.
 * Both crystals: shape $87, not shootable, tables 0 (shots pass); Water Wave / Star Crash ($80 in
 * their tables) delete them. The boss's death deletes every other object (1C:84BF). */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include "mm6_weapons.h"
#include <stddef.h>
#include <stdlib.h>

enum { S_STAND, S_FAR, S_FAR_FALL, S_NEAR, S_NEAR_FALL, S_HOVER, S_LAND };
enum { BOUNCE = 0x80, AIMED = 0x81 };
#define A_BODY 0x24
#define A_HOVER 0x25
#define A_AIMED 0x26
#define A_BOUNCE 0x27
#define CONTACT 5
/* aux: bit 0 = v5 (near jump), bits 1-2 = v6 (near hops in a row) */
#define NEAR 1
#define HOPS(o) (((o)->aux >> 1) & 3)

/* MM5's fixed bank (bank $1F at $E000), read from the player's ROM */
static uint8_t fx5(unsigned a) { const uint8_t *p = en_mm5(); return p ? p[0x1Fu * 0x2000u + (a & 0x1FFFu)] : 0; }
static int mag(int i) { return fx5(0xF4EE + i) << 8 | fx5(0xF49E + i); }   /* fixed $F49E/$F4EE */

/* F470: 16-direction d at speed set $10 */
static void dir_speed(int d, int *vx, int *vy)
{
    int b = fx5(0xED4B + (d & 15));                                       /* fixed $ED4B */
    int mx = mag((d & 7) | 0x10), my = mag(((d & 7) ^ 4) | 0x10);          /* speed set $10 */
    *vx = b & 1 ? mx : b & 2 ? -mx : 0;
    *vy = b & 4 ? my : b & 8 ? -my : 0;
}
/* ECC2: the 16-direction index toward the player */
static int aim16(const Obj *o)
{
    int x, y; en_player_pos(&x, &y);
    int Y = 0, dy = y - px(o->y), dx = x - px(o->x);
    int s0 = abs(dy), s1 = abs(dx);
    if (dy < 0) Y = 4;
    if (dx < 0) Y += 2;
    if (s1 < s0) { int t = s0; s0 = s1; s1 = t; ++Y; }
    int q = 0, a = s1 >> 2;
    if (a < s0) { q = 1; if ((a << 1) < s0) q = 2; }
    return fx5(0xED2B + Y * 4 + q) & 15;                                  /* fixed $ED2B */
}
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int player_right_of(const Obj *o) { int x, y; en_player_pos(&x, &y); return px(o->x) < x; }   /* EC16 */
static int touches(const Obj *o, int w, int h)
{
    int x, y; en_player_pos(&x, &y);
    return abs(x - px(o->x)) < w && abs(y - px(o->y)) < h;
}
static int count(const Obj *o, int role)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == role) ++n;
    return n;
}
static int spawn(Obj *o, int role, int d)
{
    int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), o->right);   /* EAA4: at the body */
    if (s < 0) return s;
    int vx, vy; dir_speed(d, &vx, &vy);
    W(O_PHASE + s, role); W(O_TIMER + s, 0); W(O_AUX + s, 0);
    en_set_speed(s, vx, vy);
    return s;
}
static int body_alive(const Obj *o)
{
    return R(O_TYPE + 8) == R(O_TYPE + o->slot) && !(R(O_PHASE + 8) & 0x80) && R(O_HP + 8) != 0xFF;
}
/* crystal of MM5 type t, shape $87: not shootable, tables 0 (shots pass); Water Wave / Star
 * Crash ($80) delete it (wiped5 / class5) */
static int crystal_hits(Obj *o, int t, int contact)
{
    if (wiped5(o, t)) { o->fate = 2; return 1; }
    class5(o, t, contact);
    o->hitbox = (uint8_t)en_hitbox(4, 4);
    return 0;
}
static int solid_at(const Obj *o, int dx, int dy)
{
    int x = px(o->x) + dx, y = px(o->y) + dy, c = en4_coll(o->stage, x, y);
    return c < 0 ? en_solid(en_tile(o->stage, x, y)) : (c & 1);
}

/* ---- the crystals ------------------------------------------------------------ */
static void bounce(Obj *o)                                /* $84, 07:$A434 */
{
    if (!body_alive(o)) { o->fate = 2; return; }
    if (o->aux) { o->fate = 2; return; }                  /* touched the player last frame */
    if (crystal_hits(o, 0x84, 3)) return;
    en_anim(o, A_BOUNCE, (256 - o->timer) & 0xFF, 1);    /* age = -t */
    int hit = 0;
    if (o->vy) {                                          /* EA52, probe $13 / $14 */
        o->y += o->vy;
        int off = o->vy > 0 ? 4 : -4, y = px(o->y) + off;
        if (solid_at(o, 0, off)) {
            o->y = (int32_t)(o->vy > 0 ? (y & ~15) - 4 : (y & ~15) + 16 + 4) << 8;
            o->vy = -o->vy; hit = 1;                      /* 8538: dir ^= $0C */
        }
    }
    if (!hit) {                                           /* 851A / EA3F, probe $1A / $1B */
        static const int8_t k_row[1] = {0};
        if (en_walk4(o, 4, k_row, 1)) o->vx = -o->vx;     /* 852F: dir ^= 3 */
    }
    o->timer = (o->timer - 1) & 0xFF;
    if (!o->timer) { o->fate = 2; return; }               /* 256 frames */
    if (touches(o, 10, 14)) o->aux = 1;                   /* EF87 -> 82B8, then deleted */
}
static void aimed(Obj *o)                                 /* $85, 07:$A28A */
{
    if (!body_alive(o)) { o->fate = 2; return; }
    if (crystal_hits(o, 0x85, 4)) return;
    en_anim(o, A_AIMED, 0, 1);
    en_move_free(o);
    int sx = px(o->x) - CAM_X, y = px(o->y);
    if (sx < -8 || sx > 263 || y < -8 || y > 247) o->fate = 2;
}

/* ---- the body ------------------------------------------------------------------ */
static void stand(Obj *o) { o->phase = S_STAND; o->timer = 0; o->vx = 0; }
/* A2A2: the jump (Y 0 far, 1 near), then the air handler the same frame */
static void air(Obj *o);
static void jump(Obj *o, int near)
{
    static const int k_yv[2] = {0x6ED, 0x5A8}, k_xv[2] = {0x0B8, 0x0E2};
    int r = player_right_of(o);                           /* dir (EC16) */
    o->vx = r ? k_xv[near] : -k_xv[near];
    o->vy = -k_yv[near];
    o->aux = (o->aux & ~NEAR) | (near ? NEAR : 0);
    o->phase = near ? S_NEAR : S_FAR;
    air(o);
}
static void land(Obj *o) { o->phase = S_LAND; o->timer = 0; en_anim_hold(o, A_BODY, 2); }
static void air(Obj *o)
{
    static const int8_t k_x0[1] = {0};
    en_anim_hold(o, A_BODY, 1);                           /* tick cleared: phase 1 held */
    if (o->phase == S_FAR && o->vy > 0) {                 /* A2D1: falling */
        if (count(o, BOUNCE) || count(o, AIMED)) o->phase = S_FAR_FALL;
        else { o->phase = S_HOVER; o->timer = 0; en_anim(o, A_HOVER, 0, 0); }
        return;
    }
    if (o->phase == S_NEAR && o->vy > 0) {                /* A315: ($E6 + $E5) & 1 */
        if (!(en_rng4_mix(2, 1, -1) & 1)) { o->phase = S_HOVER; o->timer = 0; en_anim(o, A_HOVER, 0, 0); return; }
        o->phase = S_NEAR_FALL;
    }
    if (en_fall4(o, 16, -16, k_x0, 1) == 1) { land(o); return; }   /* E7B7 probe $1C */
    int wall = en_walk4(o, 12, k_x0, 1);                  /* EA3F probe $1E */
    if (o->aux & NEAR) {
        if (wall) o->vx = -o->vx;                         /* 852F */
        o->right = player_right_of(o);                    /* 850B: face, dir kept */
    }
}
static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    o->cls = 0x10 | CONTACT;                              /* shape $CC: contact 5, shootable */
    o->hitbox = (uint8_t)en_hitbox(20, 24);
    switch (o->phase) {
    case S_STAND:                                         /* 07:$A290 */
        if (o->timer >= en_anim_len(o, A_BODY) / 3) {     /* phase 1 */
            jump(o, dx_player(o) < 0x50);
            break;
        }
        en_anim(o, A_BODY, o->timer, 1);
        o->timer++;
        break;
    case S_FAR: case S_FAR_FALL: case S_NEAR: case S_NEAR_FALL:
        air(o);
        break;
    case S_HOVER: {                                       /* 07:$A394 */
        int t = ++o->timer, d = en_anim_len(o, A_HOVER) / 9;
        en_anim(o, A_HOVER, t, 0);
        if (t == 8 * d) {                                 /* phase 8 tick 0: fire */
            if (!(o->aux & NEAR)) for (int k = 2; k <= 14; k += 4) { if (spawn(o, BOUNCE, k) < 0) break; }
            else spawn(o, AIMED, aim16(o));
        }
        if (t == 8 * d + 4) {                             /* tick 4: sub $24 phase 1, fall on */
            en_anim_hold(o, A_BODY, 1);
            o->phase = o->aux & NEAR ? S_NEAR_FALL : S_FAR_FALL;
        }
        break;
    }
    case S_LAND:                                          /* 07:$A359 */
        if (++o->timer < 8) { en_anim_hold(o, A_BODY, 2); break; }
        if (o->aux & NEAR) {
            int h = HOPS(o) + 1;
            if (h < 3) {
                o->aux = (o->aux & ~6) | (h << 1);
                o->right = player_right_of(o);            /* EC16 + EC30 */
                jump(o, 1);
                break;
            }
        }
        o->aux &= ~6;
        stand(o);                                         /* this frame was the anim's frame 0 */
        en_anim(o, A_BODY, 0, 1);
        o->timer = 1;
        break;
    default:
        stand(o);
    }
}

static void ai(Obj *o)
{
    if (o->slot == 8 && !(o->phase & 0x80)) { body(o); return; }
    switch (o->phase) {
    case BOUNCE: bounce(o); break;
    case AIMED: aimed(o); break;
    default: o->fate = 2;
    }
}

AiFn mm6_boss5_crystal(uint8_t mm5)
{
    return mm5 == 0x83 ? ai : NULL;
}
