/* Mega Man 5's Wave Man in MM6 (crossover stage 25; see mm6_enemies_ai.h, MM5 section,
 * and tools/crossover/mm5/MM5_BOSSES.md section 1). Body: MM5 type $86, one kind holding
 * every anim of the fight by MM5 sub-type ($2A stand, $2B harpoon throw, $29 jump, $2C / $2D /
 * $2E the water spout $88 rising / full / sinking, $2F the harpoon $87; $30 the intro pose
 * MM6's intro object shows).
 *
 * 07:$A45B:
 * - STAND (sub $2A): faces the player; at phase 0 tick 2 it records the player's x; at phase 3 a
 *   WATER SPOUT ($88, shape $87, sub $2C) at y $BC, x = that x + $A585/$A58D[(E4 = E7 + E4) & 7]
 *   (+32 -16 +16 -32 +32 -64 +64 -16), the index stepped until the x is on the player's screen in
 *   [$18, $E8).
 * - SPOUT WAIT (07:A4DA): sub $2A held on phase 3 until the spout is gone, then sub $2B.
 * - HARPOON (07:A4FC): faces the player; tick 4: a harpoon ($87, shape $8A, contact 4) at x -30 /
 *   +30, 2.00 px/f in his direction, no terrain; tick 8: a jump at the player (1C:854D, Y = E6 & 1:
 *   yvel $05.AB / $07.12, xvel by |dx| >= $80 / $50 / $20 / less), sub $29.
 * - JUMP (07:A54F): phase 0 held (crouch); phase 1 (held): E7B7 gravity with the floor probe $1C
 *   (y + 16) and EA3F's wall probe $1E (x +- 12); landed: phase 2, at its tick 8 back to STAND.
 * - Spout (07:A598): sub $2C, every phase's tick 2 y -= 4 and shape $A605[phase] ($81, $9B,
 *   $9C: the column grows); at phase 2 sub $2D for 60 frames, then sub $2E with y += 4, shape $9B,
 *   each phase's tick 2 shape $A608[phase] ($81, $87, $00) and y += 4; gone at the anim's end.
 *   Contact 3, not shootable (shape bit 6 clear): its tables are 0 but the buster's 1 (and Charge
 *   Kick's $80, which deletes nothing): the buster tinks, the other weapons pass (wiped5 / class5).
 * - Harpoon: tables 0 but Water Wave / Star Crash $80: they delete it, every other shot passes.
 *
 * RAM (body): phase = state; timer = anim frame count; aux = anim sub; vx = the recorded player x
 * (STAND) / the spout's slot (SPOUT WAIT) / the jump's x speed (JUMP); vy = y speed (+ down).
 * Children: phase $80 spout (vx = $0498 count | shape << 8), $81 harpoon. */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include <stddef.h>
#include <stdlib.h>

enum { S_STAND, S_SPOUT_WAIT, S_HARPOON, S_JUMP };
enum { SPOUT = 0x80, HARPOON = 0x81 };
#define CONTACT 5

static const uint8_t *m5(unsigned b, unsigned a) { const uint8_t *p = en_mm5(); return p ? p + b * 0x2000u + (a & 0x1FFFu) : NULL; }
static uint8_t tab(unsigned b, unsigned a, int i) { const uint8_t *p = m5(b, a); return p ? p[i] : 0; }

/* MM5 anim emulation: phase ($0540) / tick ($0570) of sub o->aux */
static int dur(const Obj *o) { int n = en_anim_frames(o, o->aux); return n ? en_anim_len(o, o->aux) / n : 1; }
static int nph(const Obj *o) { int n = en_anim_frames(o, o->aux); return n ? n : 1; }
static int aphase(const Obj *o) { return (o->timer / dur(o)) % nph(o); }
static int atick(const Obj *o) { return o->timer % dur(o); }
static void set_sub(Obj *o, int id) { o->aux = id; o->timer = 0; }
static void hold_tick0(Obj *o) { o->timer = aphase(o) * dur(o); }
static void anim_step(Obj *o)
{
    en_anim(o, o->aux, o->timer, 1);
    if (++o->timer >= dur(o) * nph(o)) o->timer = 0;
}

static int ppx(void) { int x, y; en_player_pos(&x, &y); return x; }
static void face(Obj *o) { o->right = ppx() > px(o->x); }    /* EC16 + EC30 */

/* ---- children ------------------------------------------------------------------ */
static void spout_shape(Obj *o, int shape)
{
    o->vx = (o->vx & 0xFF) | shape << 8;
    int idx = shape & 0x3F;
    if (!(shape & 0x80)) { o->cls = 0; return; }
    class5(o, 0x88, 3);                                   /* contact 3, not shootable: buster tinks, the rest pass */
    o->hitbox = (uint8_t)(idx == 0x1B ? en_hitbox(4, 12) : idx == 0x1C ? en_hitbox(4, 24) :
                          idx == 0x01 ? en_hitbox(12, 12) : en_hitbox(4, 4));
}
static void spout(Obj *o)
{
    W(O_INBOX + o->slot, 0);                              /* $88: no bit 7 for Water Wave / Star Crash */
    if (!o->aux) { set_sub(o, 0x2C); o->vx = 0; spout_shape(o, 0x87); }
    else spout_shape(o, o->vx >> 8 & 0xFF);
    int ph = aphase(o), tk = atick(o), n = o->vx & 0xFF;
    switch (o->aux) {
    case 0x2C:                                            /* 07:A598 */
        if (tk != 2) break;
        o->y -= 4 << 8;
        spout_shape(o, tab(7, 0xA605, ph));
        if (ph != 2) break;
        set_sub(o, 0x2D);
        /* fall through */
    case 0x2D:                                            /* 07:A5C4 */
        if (++n != 60) { o->vx = (o->vx & ~0xFF) | n; break; }
        o->vx &= ~0xFF;
        set_sub(o, 0x2E);
        o->y += 4 << 8;
        spout_shape(o, 0x9B);
        break;
    case 0x2E:                                            /* 07:A5EB */
        if (o->timer >= en_anim_len(o, 0x2E)) { o->fate = 2; return; }   /* frame id 0: gone */
        if (tk == 2) { spout_shape(o, tab(7, 0xA608, ph)); o->y += 4 << 8; }
        en_anim(o, o->aux, o->timer, 0);
        ++o->timer;
        return;
    }
    anim_step(o);
}
static void harpoon(Obj *o)
{
    if (wiped5(o, 0x87)) { o->fate = 2; return; }
    class5(o, 0x87, 4);                                   /* shape $8A: contact 4, not shootable */
    o->hitbox = (uint8_t)en_hitbox(12, 4);
    en_anim(o, 0x2F, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    o->x += o->right ? 0x200 : -0x200;                    /* 07:A595: EA65, no terrain */
    int sx = px(o->x) - CAM_X;
    if (sx < -8 || sx > 263) o->fate = 2;
}

/* ---- the body ------------------------------------------------------------------------ */
static void spawn_spout(Obj *o)                           /* 07:A478 */
{
    int page = ppx() & ~0xFF, rec = o->vx & 0xFF, x = 0;
    int i = en_rng4_mix(3, 0, 0) & 7;                     /* E4 = E7 + E4 */
    for (int tries = 0; tries < 256; ++tries, i = (i + 1) & 7) {
        int off = (int8_t)tab(7, 0xA585, i);
        x = page + rec + off;
        if ((x & ~0xFF) == page && (x & 0xFF) >= 0x18 && (x & 0xFF) < 0xE8) break;
    }
    int s = en_spawn(o->stage, o->kd->type, x, 0xBC, o->right);
    if (s >= 0) W(O_PHASE + s, SPOUT);
    o->vx = s >= 0 ? s : 0xFF;
}
static int spout_alive(const Obj *o)
{
    int s = o->vx & 0xFF;
    return s >= FIRST_SLOT && s <= LAST_SLOT && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == SPOUT;
}
static void start_jump(Obj *o)                            /* 1C:854D */
{
    int y = en_rng4(2) & 1, dx = abs(ppx() - px(o->x)) & 0xFF;
    o->vy = -(tab(0x1C, 0x8580, y) << 8 | tab(0x1C, 0x857E, y));
    int c = y * 4 + (dx >= 0x80 ? 0 : dx >= 0x50 ? 1 : dx >= 0x20 ? 2 : 3);
    int xv = tab(0x1C, 0x858A, c) << 8 | tab(0x1C, 0x8582, c);
    o->vx = o->right ? xv : -xv;
    set_sub(o, 0x29);
    o->phase = S_JUMP;
}
static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    o->cls = 0x10 | CONTACT;                              /* shape $CB all fight */
    o->hitbox = (uint8_t)en_hitbox(24, 24);
    if (!o->aux) set_sub(o, 0x2A);                        /* the morph: sub $2A */
    switch (o->phase) {
    case S_STAND:                                         /* 07:A45B */
        face(o);
        if (aphase(o) == 0) {
            if (atick(o) == 2) o->vx = ppx() & 0xFF;      /* $0330 of the player */
            break;
        }
        if (aphase(o) != 3) break;
        o->phase = S_SPOUT_WAIT;
        spawn_spout(o);
        break;
    case S_SPOUT_WAIT:                                    /* 07:A4DA */
        face(o);
        hold_tick0(o);
        if (spout_alive(o)) break;
        set_sub(o, 0x2B);
        o->phase = S_HARPOON;
        /* fall through */
    case S_HARPOON: {                                     /* 07:A4FC */
        face(o);
        int tk = atick(o);
        if (tk == 4 && o->timer == 4) {
            int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 30 : -30), px(o->y), o->right);
            if (s >= 0) W(O_PHASE + s, HARPOON);
        } else if (tk == 8) start_jump(o);
        break;
    }
    case S_JUMP: {                                        /* 07:A54F */
        static const int8_t k_row[1] = {0};
        int ph = aphase(o);
        if (ph == 0) break;
        if (ph == 1) {
            hold_tick0(o);
            int32_t y0 = o->y;
            o->y += o->vy;                                /* E7B7, probe $1C / $1D */
            o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
            if (o->vy > 0 && en_solid(en_tile(o->stage, px(o->x), px(o->y) + 16))) {
                o->y = (int32_t)((((px(o->y) + 16) & ~15) - 16) << 8);
                o->vy = 0;
                o->timer = 2 * dur(o);                    /* phase 2 */
                break;
            }
            if (o->vy < 0 && en_solid(en_tile(o->stage, px(o->x), px(o->y) - 16))) { o->y = y0; o->vy = 0; }
            int vy = o->vy;
            o->vy = 0;
            en_walk4(o, 12, k_row, 1);                    /* EA3F, probe $1E / $1F */
            o->vy = vy;
            break;
        }
        if (atick(o) == 8) { o->vx = 0; set_sub(o, 0x2A); o->phase = S_STAND; }
        break;
    }
    default:
        o->phase = S_STAND;
    }
    anim_step(o);
}

static void ai(Obj *o)
{
    if (o->slot == 8) { body(o); return; }
    switch (o->phase) {
    case SPOUT: spout(o); break;
    case HARPOON: harpoon(o); break;
    default: o->fate = 2;
    }
}

AiFn mm6_boss5_wave(uint8_t mm5)
{
    return mm5 == 0x86 ? ai : NULL;
}
