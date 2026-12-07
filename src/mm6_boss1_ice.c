/* Mega Man 1 Robot Master: Ice Man (crossover stage 33; body = pseudo type $81,
 * k_mm2_boss[33]). MM1's handler 7:E111, line by line, from MM1's seq_step 5 (the first AI frame
 * after MM6's intro): state table 7:E2A2, deterministic (no RNG), no hit reaction. RAM layout
 * and helpers: mm6_boss1_kit.h; conventions: mm6_enemies_ai.h (MM1 section). Every number is
 * read from the MM1 PRG.
 *
 * States (seq_step); q = $44 / 3 (divide_16), $44 the cycle count (0-9):
 *  5 a leg: anim $3B, 1.20 px/f, facing waypoint $E2C8[$43 & 15] (208 168 128 168).
 *  6 walk to it; within 2 px: the stance anim $3C (anim_ctrl $1F: $3D for 15 frames), 0.10 px/f.
 *  7 creep while anim_ctrl runs.
 *  8 hop: 4.DF up, x 0, facing the player.
 *  9 / 11 / 13: falling at or below y $E1EB[] (148, 164, 180): y speed $E2DC[q] (FF.60 FF.50
 *    FF.2C FE.E0), gravity off (flags bit 4).
 *  10 / 12 / 14 / 17 / 19 / 21 fire: record 5 (anim $3A, flags $02, 2 px up, 8 px ahead) at
 *    $E2CC[q] px/f (1.60 1.80 2.00 2.E0), anim_ctrl $26 ($3E for 6 frames), sound $2A.
 *  15 hover $E2D8[q] frames (48 46 38 27); 16 counts it down (no physics), then the y speed is
 *    negated (MM1's EOR / +1 on the low byte only).
 *  18 / 20 rise until y < $E267[] (165, 149).
 *  22 gravity on, 2.C0 up; 23 landing: $44 + 1 (up to 9), the next waypoint (mod 4), -> 5.
 * Shot: contact $FEBB[1] = 10, not shootable, gone at the screen edge. */
#include "mm6_boss1_kit.h"

static int wp_x(void) { return en1_rd(7, 0xE2C8u + (k_ram()[K_43] & 0x0F)); }
static int q3(void) { return k_div16(k_ram()[K_44], 0, 3) >> 8; }
static int walk(Obj *o, int face) { return face ? k_walk_tick(o) : k_walk(o); }

static void state(Obj *o)
{
    uint8_t *r = k_ram();
    int seq = k_seq(o);
    switch (seq) {
    case 5:                                          /* iceman_leg_start */
        o->timer = 0; o->aux = 0;
        k_set_anim(0x3B);
        o->vx = 0x120;
        k_update_facing_x(o, wp_x());
        k_set_seq(o, seq + 1);
        break;
    case 6:                                          /* iceman_leg_walk */
        if (k_face_x(o, wp_x()) < 2) {
            k_set_anim(k_anim() + 1);
            o->aux = 0x1F; o->timer = 0; o->vx = 0x10;
            k_set_seq(o, seq + 1);
        } else walk(o, 0);
        break;
    case 7:                                          /* iceman_stance_wait */
        if (o->aux) walk(o, 0);
        else k_set_seq(o, seq + 1);
        break;
    case 8:                                          /* iceman_hop_up */
        k_face(o);
        o->vx = 0; o->vy = -0x4DF;
        k_set_seq(o, seq + 1);
        break;
    case 9: case 11: case 13: {                      /* iceman_rise */
        walk(o, 1);
        if (o->vy <= 0) break;                       /* MM1 yvel >= 0: still rising */
        if (k_y(o) < en1_rd(7, 0xE1EBu + (unsigned)((seq & 7) >> 1))) break;
        int i = 2 * q3();
        o->vy = -(int16_t)k_pxsub(0xE2DCu + (unsigned)i);
        o->phase |= K_NOGRAV;
        k_set_seq(o, seq + 1);
        break;
    }
    case 10: case 12: case 14: case 17: case 19: case 21: {   /* iceman_fire */
        k_face(o);
        int s = k_spawn(o, 5);
        if (s >= 0) {
            int v = k_pxsub(0xE2CCu + 2u * (unsigned)q3());
            W(O_VX + s, v >> 8); W(O_VXSUB + s, v);
            o->aux = 0x26;
            mm6_music_mm1_sfx(0x2A);
        }
        k_set_seq(o, seq + 1);
        break;
    }
    case 15:                                         /* iceman_set_timer */
        k_set_seq(o, seq + 1);
        r[K_3F] = en1_rd(7, 0xE2D8u + (unsigned)q3());
        break;
    case 16:                                         /* iceman_arc_reverse */
        k_update_facing(o);
        if (--r[K_3F]) break;
        {
            int yv = -o->vy;                         /* MM1 yvel: px EOR $FF, sub EOR $FF + 1 */
            int px8 = (~(yv >> 8)) & 0xFF, sub = ((~yv & 0xFF) + 1) & 0xFF;
            o->vy = -(int16_t)(px8 << 8 | sub);
        }
        k_set_seq(o, seq + 1);
        break;
    case 18: case 20:                                /* iceman_fall_floor (rising, gravity off) */
        walk(o, 1);
        if (k_y(o) >= en1_rd(7, 0xE267u + (unsigned)((seq & 7) >> 2))) break;
        k_set_seq(o, seq + 1);
        break;
    case 22:                                         /* iceman_drop_through */
        o->phase &= ~K_NOGRAV;
        o->vy = -0x2C0;
        k_set_seq(o, seq + 1);
        break;
    case 23:                                         /* iceman_wall_step: landed */
        if (!(walk(o, 1) & EN1_LANDED)) break;
        k_set_seq(o, 5);
        if (r[K_44] != 9) r[K_44]++;
        r[K_43] = (uint8_t)((r[K_43] + 1) & 0x0F);
        if (r[K_43] == 4) r[K_43] = 0;
        break;
    default:
        k_set_seq(o, 5);
    }
}

static void body(Obj *o)
{
    if (k_hits(o) == 2) return;
    if (!o->phase) {                                 /* MM1 seq_step 5: idle (the intro anim - 1) */
        uint8_t *r = k_ram();
        o->phase = 5; o->timer = 0; o->aux = 0; o->vx = 0; o->vy = 0x40;   /* row $C4: yvel FF.C0 */
        r[K_ANIM] = (uint8_t)(en1_rd(7, 0xED91u + 1u) - 1); r[K_44] = 0; r[K_3F] = 0; r[K_43] = 0;
    }
    state(o);
    o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
    k_body_draw(o);
}

static void ai(Obj *o)
{
    if (o->slot == 8 && !(o->phase & K_PROJ)) body(o);
    else k_proj(o, NULL);                            /* the shot ($3A) and the spark ($19): react_default */
}

AiFn mm6_boss1_ice(uint8_t type)
{
    return type == 0x81 ? ai : NULL;
}
