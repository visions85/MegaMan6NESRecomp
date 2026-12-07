/* Mega Man 1 Robot Master: Bomb Man (crossover stage 34; body = pseudo type $82,
 * k_mm2_boss[34]). MM1's handler 7:DFF0, line by line, from MM1's seq_step 5 (the first AI frame
 * after MM6's intro): state table 7:E0ED, no hit reaction. RAM layout and helpers:
 * mm6_boss1_kit.h; conventions: mm6_enemies_ai.h (MM1 section). Every number is read from the
 * MM1 PRG.
 *
 * States (seq_step):
 *  5 face the player; rng bit 0 picks the hop $E03B[0 / 1]: (13, anim $28, 2.90, 7.60 up) or
 *    (22, anim $29, 1.09, 5.B0 up).
 *  13 / 22 hop until landed: anim $1D, x 0, -> 12 / 21.
 *  12 / 21 random_mod 6: odd -> 11 / 20 (three bombs), 0 or 4 -> 9 / 18 (two), 2 -> 7 / 16
 *    (one); each windup is anim $2B with anim_ctrl $1F ($2C for 15 frames).
 *  odd 7-11 / 16-20 throw (after the windup): record 0 (anim $27, flags $13: gravity, tiles,
 *    contact; 5.B0 up, 11 px up, 8 px ahead) at x speed (|dx| - 24, or |dx| when that is
 *    negative) * 256 / 51; $44 + 1.
 *  even 8-10 / 17-19: wait for the bomb ($44 = 0), then the next windup.
 *  6 / 15: wait for the bomb, -> 5 / 14.
 *  14 leap away: turned away from the player, hop $E03B[2] (13, anim $2A, 1.09, 5.B0 up).
 *  The throw / roll / wait states 7-12 and 16-21 first check |dx| < $30: then -> 5 at once.
 * Bomb: any reaction (landing, a wall, the screen edge) bursts it ($44 - 1, sound $12) into 12
 * pieces of shrapnel (anim $39, flags $0A | the direction's, 7:F88A-F8BA, anim_frame $10): the
 * bomb's own slot becomes the first, the others take free slots (none left: dropped, as MM1).
 * Shrapnel: at the end of its anim it becomes dust ($54) and moves on; at the dust's end, or
 * leaving the screen, gone. Contact $FEBB[2] = 4 (dust too: it keeps flags $0A).
 * MM1's intro toss (record 12 at the intro anim's $0441 = $3C) belongs to MM6's intro and is
 * not shown (MM6 holds the pose; the bomb would vanish before the fight anyway). */
#include "mm6_boss1_kit.h"

#define BOMB 0x27
#define SHRAP 0x39
#define DUST 0x54

static void variant(Obj *o, int x)                   /* bombman_jump_variant */
{
    k_set_seq(o, en1_rd(7, 0xE03Bu + (unsigned)x));
    k_set_anim(en1_rd(7, 0xE03Eu + (unsigned)x));
    o->vx = en1_rd(7, 0xE044u + (unsigned)x) << 8 | en1_rd(7, 0xE041u + (unsigned)x);
    o->vy = -(int16_t)(en1_rd(7, 0xE04Au + (unsigned)x) << 8 | en1_rd(7, 0xE047u + (unsigned)x));
}
static void windup(Obj *o)                           /* bombman_windup */
{
    k_set_seq(o, k_seq(o) - 1);
    k_set_anim(0x2B);
    o->timer = 0; o->aux = 0x1F;
}

static void state(Obj *o)
{
    uint8_t *r = k_ram();
    int seq = k_seq(o), adx = 0;
    /* bombman_guard_range: in the throw / roll / wait states, |dx| < $30 -> 5 (the caller stops) */
    if ((seq >= 7 && seq <= 12) || (seq >= 16 && seq <= 21)) {
        adx = k_face(o);
        if (adx < 0x30) { k_set_seq(o, 5); return; }
    }
    switch (seq) {
    case 5:                                          /* bombman_jump_pick */
        k_update_facing(o);
        o->timer = 0; o->aux = 0;
        variant(o, en1_rng() & 1);
        break;
    case 6: case 15:                                 /* bombman_wait_bomb */
        if (!r[K_44]) k_set_seq(o, seq - 1);
        break;
    case 7: case 9: case 11: case 16: case 18: case 20: {   /* bombman_throw */
        if (o->aux) break;                           /* the windup */
        k_set_seq(o, seq - 1);
        int d = adx >= 0x18 ? adx - 0x18 : adx;
        int v = k_div16(d, 0, 0x33);
        int s = k_spawn(o, 0);
        if (s < 0) break;
        W(O_VX + s, v >> 8); W(O_VXSUB + s, v);
        r[K_44]++;
        break;
    }
    case 8: case 10: case 17: case 19:               /* bombman_land_throw */
        if (!r[K_44]) windup(o);
        break;
    case 12: case 21: {                              /* bombman_pattern_roll */
        int v = k_random(6);
        if (!(v & 1)) {
            k_set_seq(o, k_seq(o) - 2);
            if (v & 2) k_set_seq(o, k_seq(o) - 2);
        }
        windup(o);
        break;
    }
    case 13: case 22:                                /* bombman_walk_idle */
        if (!(k_walk_tick(o) & EN1_LANDED)) break;
        k_set_anim(0x1D);
        o->vx = 0;
        k_set_seq(o, seq - 1);
        break;
    case 14:                                         /* bombman_leap_away */
        k_set_seq(o, seq - 1);
        k_update_facing(o);
        k_set_dir(o, !k_dir(o));
        o->timer = 0; o->aux = 0;
        variant(o, 2);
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
        r[K_ANIM] = (uint8_t)(en1_rd(7, 0xED91u + 2u) - 1); r[K_44] = 0; r[K_3F] = 0; r[K_43] = 0;
    }
    state(o);
    o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
    k_body_draw(o);
}

/* spread_shot_spawn(_alt) 7:F841 / F853: direction i of the 12-way table into slot s */
static void shrapnel(int s, int i)
{
    int xv = en1_rd(7, 0xF896u + (unsigned)i) << 8 | en1_rd(7, 0xF88Au + (unsigned)i);
    int yv = (int16_t)(en1_rd(7, 0xF8AEu + (unsigned)i) << 8 | en1_rd(7, 0xF8A2u + (unsigned)i));
    int f = en1_rd(7, 0xF8BAu + (unsigned)i) | 0x0A;
    k_write(s, f, SHRAP, 0x10, (f & 0x40) != 0, xv, -yv);
}
/* the reactions 05:$99BB: $27 react_boss_bomb, $39 react_shrapnel, $54 (default) */
static void react(Obj *o, int reason)
{
    if (o->aux == BOMB) {
        uint8_t *r = k_ram();
        r[K_44]--;
        /* the burst: the bomb's own slot becomes direction 11, then 10..0 into free slots */
        int x = px(o->x), y = px(o->y), s = o->slot;
        W(O_XPAGE + s, x >> 8); W(O_X + s, x); W(O_Y + s, y);
        for (int i = 0x0B; i >= 0; --i) {
            int t = i == 0x0B ? s : en_spawn(o->stage, o->kd->type, x, y, 0);
            if (t < 0) continue;
            if (t != s) { W(O_XSUB + t, (uint8_t)o->x); W(O_YSUB + t, (uint8_t)o->y); }
            shrapnel(t, i);
        }
        mm6_music_mm1_sfx(0x12);
        /* this slot is shrapnel now: reload it (speeds, facing, flags, anim) */
        o->phase = R(O_PHASE + s); o->aux = R(O_AUX + s); o->timer = R(O_TIMER + s);
        o->right = (R(O_FLAGS + s) & 0x40) != 0;
        o->vx = (int16_t)(R(O_VX + s) << 8 | R(O_VXSUB + s));
        o->vy = (int16_t)(R(O_VY + s) << 8 | R(O_VYSUB + s));
        return;
    }
    if (o->aux == SHRAP && reason == KR_DONE) { o->aux = DUST; return; }   /* dust, moving on */
    o->fate = 2;                                     /* react_shrapnel's vanish / react_default */
}

static void ai(Obj *o)
{
    if (o->slot == 8 && !(o->phase & K_PROJ)) body(o);
    else k_proj(o, react);                           /* bomb, shrapnel, dust, the spark ($19: default) */
}

AiFn mm6_boss1_bomb(uint8_t type)
{
    return type == 0x82 ? ai : NULL;
}
