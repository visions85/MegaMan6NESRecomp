/* Mega Man 1 enemies of Guts Man's stage (crossover stage 37, MM1 stage 5): AIs by MM1
 * type, and the stage tick. Framework and conventions: mm6_enemies_ai.h (MM1 section).
 *
 * The Met ($01) is the MM1 template: a faithful line-by-line port of its MM1 routine
 * (bank 5 ai_shield_shooter $AB79). Other MM1 AIs follow the same shape: MM1's state in
 * Obj (anim_ctrl = timer, anim slot = phase here), MM1's numbers read from the MM1 PRG
 * with en1_rd / en1_row (never copied into the source), then MM1's tail calls in order:
 * guarded_hit_clank (en1_clank) or the damage step (en_take_hits), then motion_tick
 * (en1_motion). Kinds without an AI are not spawned. */
#include "mm6_enemies_ai.h"
#include "mm6_music.h"
#include <stdlib.h>

/* $01 Met (05:$AB79). Closed (anim slot 0): faces the player; its clock (anim_ctrl, here
 * timer) counts down; at 0, with the player within $58 px (MM1 compares the low byte of
 * |dx|), it opens for $20 frames. Open (slot 1): at clock $10 three $2D shots from y - 4
 * (sound $15 each), velocity rows $54 / $50 / $4C along its facing; at clock 0 it closes
 * for $ABEF[rng mod 3] ($1F / $3E / $9C) frames. While closed every shot clanks
 * (guarded_hit_clank 05:$AFA3: no damage, sound $1D; the shot is used up as on any hit,
 * a piercing MM1 weapon passes on: class 1 + en1_clank); open, MM1's damage. Spawn: flags
 * $06 (no gravity, no tile probes), row $08 (still), ctrl $1F (the framework set them). */
static void ai_met(Obj *o)
{
    if (en1_frozen(o)) {                                      /* frozen_check: motion_tick alone */
        en_take_hits(o);
        if (!o->fate) en1_motion(o, 0, 0, 0);
        return;
    }
    int open = o->phase != 0, next;
    if (open) {
        next = 1;
        if (o->timer == 0) {                                  /* shield_open_time */
            o->timer = en1_rd(5, 0xABEFu + (unsigned)en1_random(3));
            next = 0;
        } else if (o->timer == 0x10) {                        /* the volley */
            for (int i = 2; i >= 0; --i) {
                int s = en_spawn(o->stage, 0x2D, px(o->x), px(o->y) - 4, o->right);
                if (s < 0) break;
                mm6_music_mm1_sfx(0x15);
                int yv, xv;
                en1_row_raw(0x4C + 4 * i, &yv, &xv);
                en_set_speed(s, xv, -yv);
            }
        }
        o->timer = (o->timer - 1) & 0xFF;                     /* shield_clock */
    } else {
        int x, y; en_player_pos(&x, &y); (void)y;
        o->right = x - px(o->x) >= 0;                         /* player_dx_and_face */
        int dx = abs(x - px(o->x)) & 0xFF;
        next = 0;
        if (o->timer) o->timer = (o->timer - 1) & 0xFF;
        else if (dx < 0x58) { o->timer = 0x1F; next = 1; }   /* $20, then the clock's DEC */
    }
    o->phase = next;
    en_hold(o, next);
    o->cls = (uint8_t)(0x10 | (o->cls & 0x0F));               /* open: shootable, contact damage */
    if (!next) en1_clank(o);                                  /* guarded_hit_clank: closed */
    else en_take_hits(o);
    if (!o->fate) en1_motion(o, 0, 0, 0);                     /* flags $06: a floater (still) */
}

int mm6e2_anim_draw(Obj *o, int f);                         /* E2 helpers: mm6_enemies1_elec.c */
int mm6e2_face(Obj *o);

/* $15 Pickelman (05:$B23C ai_pacing_shooter). Flags $17 (gravity, tile collision,
 * shootable: buster 2, Thunder Beam 4, others 20; contact 3), row $C8, ctrl (timer) $20.
 * Faces the player every frame; landing zeroes its speeds, so it stands where it lands.
 * Anim slot 0 (the guard, ticks held): every shot clanks (guarded_hit_clank, sound $1D);
 * its clock counts down, then the throw poses for 5 or 10 throws (05:$B2C6, rng & 1): slot 1
 * then 2 (16 frames each, rate 15); at the first frame of slot 2 a $2E pickaxe (gravity, row
 * $70: 4.90 up, x speed |dx| / 39: an arc onto the player) and one throw is counted; at
 * slot 3 back to slot 1 while throws remain, else the guard for $3F or $BB frames ($B2C8).
 * phase = anim frame. */
static void ai_pickelman(Obj *o)
{
    int d = mm6e2_face(o), f = o->phase;
    if (!(f & 0xF0)) {                                        /* pacer_walk */
        f = 0;
        o->timer = (o->timer - 1) & 0xFF;
        if (!o->timer) { f = 0x10; o->timer = en1_rd(5, 0xB2C6u + (unsigned)(en1_rng() & 1)); }
    } else if (f == 0x20) {                                   /* the throw */
        int s = en_spawn(o->stage, 0x2E, px(o->x), px(o->y), o->right);
        if (s >= 0) {
            int yv, xv;
            en1_row_raw(0x70, &yv, &xv);
            en_set_speed(s, (d << 8) / 0x27, -yv);           /* divide_16: |dx| / 39 */
            W(O_PHASE + s, EN1_F_GRAVITY);
        }
        o->timer = (o->timer - 1) & 0xFF;
    } else if (f == 0x30) {                                   /* pacer_rest_check */
        if (o->timer) f = 0x10;
        else {
            o->timer = en1_rd(5, 0xB2C8u + (unsigned)(en1_rng() & 1));
            f = 0;
            o->timer = (o->timer - 1) & 0xFF;
        }
    }
    o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
    if (!(f & 0xF0)) en1_clank(o);                            /* guarded_hit_clank: the guard */
    else if (en_take_hits(o) == 2) return;
    if (en1_motion(o, EN1_F_TILE | EN1_F_GRAVITY, 0, 0) & EN1_LANDED) o->vx = o->vy = 0;
    if (o->fate) return;
    o->phase = mm6e2_anim_draw(o, f);
}

/* ---- $2E pickaxe (05:$B6C3 motion only) ---------------------------------------------- */
/* Contact 2, shots pass; ai_pickelman sets its arc (vx = |dx| / 39, row $70 up) and phase
 * EN1_F_GRAVITY (MM1 flags bit4: falls, no tile collision); its anim loops; gone below the
 * screen. */
static void ai_pickaxe(Obj *o)
{
    en_loop_all(o);
    W(O_INBOX + o->slot, 0);
    en1_motion(o, o->phase & (EN1_F_GRAVITY | EN1_F_TILE), 0, 0);
}

AiFn mm6_ai1_guts(uint8_t mm1)
{
    switch (mm1) {
    case 0x01: return ai_met;
    case 0x15: return ai_pickelman;
    case 0x2E: return ai_pickaxe;
    default: return NULL;
    }
}

void mm6_tick1_guts(void) {}
