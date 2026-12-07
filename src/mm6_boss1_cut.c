/* Mega Man 1 Robot Master: Cut Man (crossover stage 32; body = pseudo type $80,
 * k_mm2_boss[32]). MM1's handler 7:DC8B, line by line, from MM1's seq_step 5 (the first AI frame
 * after MM6's intro): state table 7:DFC0, the Rolling Cutter's tracking in the pre-dispatch, the
 * flinch hop, MM1's anims ($0441 / $0641 exactly). RAM layout and helpers: mm6_boss1_kit.h;
 * conventions: mm6_enemies_ai.h (MM1 section). Every number is read from the MM1 PRG.
 *
 * States (seq_step):
 *  5 retarget: |dx| >= $40 -> 6; else 7 when level with the player or he is in the air, else $18.
 *  6 walk (anim $3F, 1.20 toward him): a wall -> 7, else retarget.
 *  7 jump (anim $41, 6.40 up): random_mod 6 picks $DFEA / $DFED (target |dx| - 32, |dx|, |dx| + 32
 *    in 8 bits, negated when bit 7 is set), xvel = that * 256 / 50.
 *  8 / 9 / 12: one frame: random_mod 3 even and the cutter home -> a throw in the air ($3F timer).
 *  10 descend: landed close (|dx| < 14) -> rehop 4.E0 / 0.C0 (or the air throw 20); far -> 5.
 *  11 / 13 / 14: landing -> 5 / rng bit 0 / the throw stance (anim $43) or the wait $18.
 *  15 throw: the cutter at $0441 == $10, back to 5 when the anim wraps.
 *  16-23 air throws: $3F frames, anim $43, the cutter at $10, landing -> $DF47 or $18.
 *  24 wait (anim $46, sound $26): $3F = 63 frames (or level with a grounded player), then
 *    the throw stance once the cutter is home.
 *  hit (iframes >= $1F): the flinch hop (anim $57, turned away, 1.40 up / 1.20), then $0E.
 * Rolling Cutter (record 6, anim $45, flags $02): aimed at 2.60 from 10 px above him (sound
 * $25); outbound it turns at y < $18 / >= $D8, x < $18 / >= $E8 ($44 = 2, y speed negated);
 * returning, every 4th frame its speed grows by 4/256 and it re-aims at him; within 8 px on
 * both axes it is caught (gone, $44 = 0). While it is out he is drawn armless (anim_ctrl $12:
 * the anim id + 1). Contact $FEBB[0] = 4.
 *
 * Differs from MM1: if the cutter disappears without being caught (it can leave the screen
 * only through a degenerate aim, |dx| 0 and |dy| 1), $44 is cleared (MM1 would track a
 * garbage slot). MM1's world freeze ($06A1) is not modelled (MM6 has none in a fight). */
#include "mm6_boss1_kit.h"

#define CUTTER 0x45
#define SPEED0 0x0260                               /* cutman_throw_cutter / the turn: 2.60 */

/* cutman_throw_cutter: record 6, aimed at the player from boss y - 10 */
static void throw_cutter(Obj *o)
{
    int s = k_spawn(o, 6);
    if (s < 0) return;
    int adx = k_face(o), t = (k_y(o) - 0x0A) & 0xFF, py = k_player_y();
    int dy = (t - py) & 0xFF, xv, yv;
    k_aim(adx, &dy, t >= py, SPEED0, &xv, &yv);
    en_set_speed(s, xv, -yv);
    k_ram()[K_44]++;
    mm6_music_mm1_sfx(0x25);
}

/* the pre-dispatch's cutter tracking (7:DCA6) */
static void track_cutter(Obj *o)
{
    uint8_t *r = k_ram();
    o->aux = 0x12;                                   /* armless */
    int s = k_find(o, CUTTER);
    if (s < 0) { r[K_44] = 0; return; }              /* (see the header) */
    int cx = R(O_X + s), cy = R(O_Y + s);
    if (r[K_44] != 2) {
        if (cy < 0x18 || cy >= 0xD8 || cx < 0x18 || cx >= 0xE8) {
            r[K_44]++;                                   /* returning */
            W(O_FLAGS + s, R(O_FLAGS + s) ^ 0x40);
            int yv = -(int16_t)(R(O_VY + s) << 8 | R(O_VYSUB + s));   /* MM1 yvel */
            /* EOR $FF on the px byte, EOR $FF + 1 on the sub byte (no carry between them) */
            int px8 = (~(yv >> 8)) & 0xFF, sub = ((~yv & 0xFF) + 1) & 0xFF;
            en_set_speed(s, R(O_VX + s) << 8 | R(O_VXSUB + s), -(int16_t)(px8 << 8 | sub));
            W(O_HP + s, 0);                              /* speed = 2.60 */
        }
        return;
    }
    if (R(0xF3) & 3) return;                         /* every 4th frame */
    int bx = k_x(o), right = bx >= cx, adx = right ? bx - cx : cx - bx;
    W(O_FLAGS + s, (R(O_FLAGS + s) & ~0x40) | (right ? 0x40 : 0));
    int n = R(O_HP + s) + 1;
    if (n > 0x7F) n = 0x7F;                          /* (MM1 adds without end; it is home long before) */
    W(O_HP + s, n);
    int by = k_y(o), dy = (cy - by) & 0xFF, xv, yv;
    k_aim(adx, &dy, cy >= by, SPEED0 + 4 * n, &xv, &yv);
    en_set_speed(s, xv, -yv);
    if (dy < 8 && adx < 8) { k_kill(s); r[K_44] = 0; o->aux = 0; }   /* caught */
}

static void retarget(Obj *o)                         /* 5 */
{
    int seq = 6;
    if (k_face(o) < 0x40) {
        seq = 7;
        if (!k_level(o) && !k_player_air()) seq = 0x18;
    }
    k_set_seq(o, seq);
}
static void throw_stance(Obj *o)                     /* $43, stopped, then the next state */
{
    k_set_anim(0x43);
    o->vx = 0; o->aux = 0;
    k_set_seq(o, k_seq(o) + 1);
}
static int air_roll(Obj *o)                          /* cutman_walk_random */
{
    k_walk_tick(o);
    return k_random(3);
}
static void state(Obj *o)
{
    uint8_t *r = k_ram();
    int seq = k_seq(o), lr;
    switch (seq) {
    case 5: retarget(o); break;
    case 6:                                          /* walk */
        k_update_facing(o);
        if (k_anim() != 0x3F) {
            k_set_anim(0x3F);
            o->timer = 0; o->aux = 0; o->vx = 0x120;
            if (r[K_44]) o->aux = 0x11;
        }
        if (k_walk_tick(o) & EN1_WALL) k_set_seq(o, 7);
        else retarget(o);
        break;
    case 7: {                                        /* jump */
        k_update_facing(o);
        k_set_anim(0x41);
        o->aux = 0; o->timer = 0;
        if (r[K_44]) o->aux = 0x1F;
        int v = k_random(6), y = (v & 1) ? 2 : (v & 2) ? 0 : 1;
        k_set_seq(o, en1_rd(7, 0xDFEAu + (unsigned)y));
        o->vy = -0x640;
        int d = (k_face(o) + en1_rd(7, 0xDFEDu + (unsigned)y)) & 0xFF;
        if (d & 0x80) d = (-d) & 0xFF;
        o->vx = k_div16(d, 0, 0x32);
        break;
    }
    case 8:                                          /* cutman_air_high */
        if (!(air_roll(o) & 1) && !r[K_44]) { k_set_seq(o, 0x10); r[K_3F] = 8; }
        else k_set_seq(o, 0x0E);
        break;
    case 9:                                          /* cutman_air_flip */
        lr = air_roll(o);
        k_set_seq(o, 10);
        if (!(lr & 1) && !r[K_44]) { k_set_seq(o, 0x12); r[K_3F] = 0x12; }
        break;
    case 10:                                         /* descend */
        if (!(k_walk_tick(o) & EN1_LANDED)) break;
        k_set_seq(o, 11);
        if (k_face(o) >= 0x0E) { k_set_seq(o, 5); break; }
        if ((k_random(3) & 1) && !r[K_44]) { k_set_seq(o, 0x14); r[K_3F] = 0x12; }
        o->vy = -0x4E0; o->vx = 0xC0;
        break;
    case 11:                                         /* walk until landed */
        if (k_walk_tick(o) & EN1_LANDED) k_set_seq(o, 5);
        break;
    case 12:                                         /* cutman_air_land */
        if (!(air_roll(o) & 1) && !r[K_44]) { k_set_seq(o, 0x16); r[K_3F] = 0x15; }
        else k_set_seq(o, 0x0D);
        break;
    case 13:                                         /* landing: coin flip */
        if (!(k_walk_tick(o) & EN1_LANDED)) break;
        k_set_seq(o, (en1_rng() & 1) ? 5 : 14);
        break;
    case 14:                                         /* land, settle into the throw */
        if (!(k_walk_tick(o) & EN1_LANDED)) break;
        if (r[K_44]) { k_set_seq(o, 5); break; }
        if (k_level(o) || k_player_air()) throw_stance(o);
        else k_set_seq(o, 0x18);
        break;
    case 15:                                         /* throw windup */
        k_walk_tick(o);
        if (o->timer == 0) k_set_seq(o, 5);
        else if (o->timer == 0x10) throw_cutter(o);
        break;
    case 16: case 18: case 20: case 22:              /* timed pose */
        k_walk_tick(o);
        r[K_3F]--;
        if (r[K_3F]) break;
        k_set_anim(0x43);
        o->timer = 0; o->aux = 0;
        k_set_seq(o, seq + 1);
        break;
    case 17: case 19: case 21: case 23:              /* throw in the air, land */
        if (o->timer == 0) k_set_anim(0x41);
        else if (o->timer == 0x10) throw_cutter(o);
        if (!(k_walk_tick(o) & EN1_LANDED)) break;
        if (k_level(o) || k_player_air()) k_set_seq(o, en1_rd(7, 0xDF47u + (unsigned)((seq & 7) >> 1)));
        else k_set_seq(o, 0x18);
        break;
    case 24:                                         /* wait for the player */
        if (k_anim() != 0x46) {
            k_set_anim(0x46);
            r[K_3F] = 0x3F;
            o->timer = 0; o->vx = 0;
            mm6_music_mm1_sfx(0x26);
        }
        k_walk_tick(o);
        if (!k_level(o) || k_player_air()) {
            if (r[K_3F]) { if (--r[K_3F]) break; }
        }
        if (r[K_44]) break;
        k_set_seq(o, 0x0E);
        throw_stance(o);
        break;
    case 25:                                         /* hit: boss_anim_hop $57 */
        if (k_anim() != 0x57) {
            k_set_anim(0x57);
            k_update_facing(o);                          /* boss_turn_hop */
            k_set_dir(o, !k_dir(o));
            o->vy = -0x140; o->vx = 0x120; o->timer = 0;
            k_set_seq(o, 0x0E);
        }
        k_walk_tick(o);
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
        r[K_ANIM] = (uint8_t)(en1_rd(7, 0xED91u) - 1); r[K_44] = 0; r[K_3F] = 0; r[K_43] = 0;
    }
    int t = R(0x0640), hit = t >= 0x1F;
    if (k_ram()[K_44]) track_cutter(o);
    if (hit) { int keep = k_seq(o); k_set_seq(o, 25); state(o); if (k_seq(o) == 25) k_set_seq(o, keep); }
    else state(o);
    o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
    k_body_draw(o);
}

static void proj(Obj *o)
{
    k_proj(o, NULL);                                 /* the cutter ($45) and the spark ($19): react_default */
}

static void ai(Obj *o)
{
    if (o->slot == 8 && !(o->phase & K_PROJ)) body(o);
    else proj(o);
}

AiFn mm6_boss1_cut(uint8_t type)
{
    return type == 0x80 ? ai : NULL;
}
