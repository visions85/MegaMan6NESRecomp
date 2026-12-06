/* Mega Man 5's Charge Man in MM6 (crossover stage 29; see mm6_enemies_ai.h, MM5
 * section, and tools/crossover/mm5/MM5_BOSSES.md section 5). Body: MM5 type $6B, one
 * kind holding every anim of the fight by MM5 sub-type ($19 stand, $1A walk, $1B / $1C
 * charge, $1D coal summon, $1E coal carrier, $22 falling coal, $21 smoke puff, $20 the
 * intro pose MM6's intro object shows).
 *
 * This is the reference for the MM5 boss files. The fight flow:
 * - Start: MM6's boss room runs the intro (the drop to MM5's land_y, anim $20 held at
 *   its phase 12, the bar fill); then the body's AI runs in slot 8 from phase 0 (MM5's
 *   "morph": the type's initial PC), hp = the bar (MM5 hp - 1, see en_boss_hits).
 * - Hits: en_boss_hits() every frame (buster 1 / full charge 3, MM5 weapons by
 *   k_mm2_boss[29].dmg5, the MM6 weakness, 48 frames of stun, fate 4 when the hp goes
 *   negative: MM6's death rings, victory and teleport; the weapon get shows W's
 *   boss_weapon(29) once it is set).
 * - Shape bit 6 clear (not shootable: charging, summoning) = class 6 (shots bounce).
 * - Children (carrier, coals, puffs) are spawned as the body's type and told apart by
 *   their phase (| $80): the framework clears only slot 8's state on its first frame.
 *   A boss-kind object is never culled off screen: children delete themselves.
 *
 * 06:$A1F8 (states as MM5_BOSSES.md):
 * - CHOOSE (sub $19): face the player; |dx| < 61 -> WALK, else stand 30 frames -> CHARGE.
 * - CHARGE: sub $1B for its 7 frames, then sub $1C, y 4 px down, xvel 3.00, shape $80
 *   for |dx| / 3 frames (|dx| at the start); a smoke puff ($6D sub $21) each anim cycle;
 *   a wall (probe $1E / $1F: x +-12) turns him round; then sub $19, y back, shape $C0,
 *   28 frames -> CHOOSE.
 * - WALK (sub $1A): xvel $01.33, 120 frames, faces the player every 45; then
 *   (E6 - E4) & 3 == 0 -> CHARGE, else SUMMON.
 * - SUMMON (sub $1D, shape $80): at phase $0A a coal carrier ($6C sub $1E, shape $87,
 *   8.00 px/f up, from x -4 / +4, y -32); the anim holds until the carrier is gone; the
 *   second frame of phase $0E -> CHOOSE.
 * - Carrier (06:$A3C5): rises until y < 8, hides; 28 frames later 3 falling coals (sub
 *   $22, shape $80, contact 4) at y 8, x from 06:$A43D row (E7 - E4) & 7, yvel FF.C0
 *   then gravity; the carrier deletes itself. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

enum { C_CHOOSE, C_STAND, C_CHARGE, C_RECOVER, C_WALK, C_SUMMON };
enum { CARRIER = 0x80, COAL = 0x81, PUFF = 0x82 };
#define A_STAND 0x19
#define A_WALK 0x1A
#define A_CHARGE0 0x1B
#define A_CHARGE 0x1C
#define A_SUMMON 0x1D
#define A_CARRIER 0x1E
#define A_PUFF 0x21
#define A_COAL 0x22
#define CONTACT 5

static int tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int count(const Obj *o, int role)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == role) ++n;
    return n;
}
static int spawn(Obj *o, int role, int x, int y)
{
    int s = en_spawn(o->stage, o->kd->type, x, y, o->right);
    if (s >= 0) W(O_PHASE + s, role);
    return s;
}

/* ---- children -------------------------------------------------------------- */
static void puff(Obj *o)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    en_anim(o, A_PUFF, o->timer, 0);
    if (++o->timer >= en_anim_len(o, A_PUFF)) o->fate = 2;
}
static void coal(Obj *o)
{
    o->cls = 0x60 | 4;                                    /* shape $80: contact 4, shots bounce */
    o->hitbox = (uint8_t)en_hitbox(10, 10);
    W(O_INBOX + o->slot, 0);
    en_anim(o, A_COAL, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_gravity4(o);                                       /* E968: yvel -= $40, no terrain */
    en_move_free(o);
    if (px(o->y) >= 0xF0) o->fate = 2;
}
static void carrier(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    if (!o->aux) {                                        /* rising at 8.00 px/f */
        o->cls = 0x60 | 4;                                /* shape $87: contact 4, shots bounce */
        o->hitbox = (uint8_t)en_hitbox(4, 4);
        en_anim(o, A_CARRIER, o->timer, 1);
        o->timer = (o->timer + 1) & 0xFF;
        o->vx = 0; o->vy = -0x800;
        en_move_free(o);
        if (px(o->y) < 8) { o->aux = 1; o->timer = 0; }
        return;
    }
    o->hidden = 1; o->cls = 0;                            /* flags bit 2: hidden */
    if (++o->timer < 28) return;
    const uint8_t *m5 = en_mm5();
    int row = (uint8_t)(en_rng4(3) - en_rng4(0)) & 7;    /* (E7 - E4) & 7 */
    for (int i = 0; i < 3 && m5; ++i) {
        int x = m5[0x06u * 0x2000u + 0x043Du + 3u * (unsigned)row + (unsigned)i];   /* 06:$A43D */
        int s = spawn(o, COAL, (CAM_X & ~0xFF) + x, 8);
        if (s >= 0) en_set_speed(s, 0, 0x40);             /* EA34: FF.C0 */
    }
    o->fate = 2;
}

/* ---- the body ----------------------------------------------------------------- */
static void choose(Obj *o) { o->phase = C_CHOOSE; o->timer = 0; o->aux = 0; }
static void start_charge(Obj *o)
{
    en_face_player(o);
    o->phase = C_CHARGE; o->aux = 0;
    o->timer = dx_player(o) / 3;                          /* frames of the charge */
}
static void body(Obj *o)
{
    static const int8_t k_row[1] = {0};
    if (en_boss_hits(o) == 2) return;
    o->cls = 0x10 | CONTACT;                              /* shape $C0: contact 5, shootable */
    o->hitbox = (uint8_t)en_hitbox(16, 16);
    switch (o->phase) {
    case C_CHOOSE:                                        /* 06:$A1F8 */
        o->vx = o->vy = 0;
        en_face_player(o);
        en_anim(o, A_STAND, 0, 1);
        if (dx_player(o) < 61) { o->phase = C_WALK; o->timer = 0; o->aux = 0; }
        else { o->phase = C_STAND; o->timer = 30; }
        break;
    case C_STAND:
        en_anim(o, A_STAND, 0, 1);
        if (--o->timer <= 0) start_charge(o);
        break;
    case C_CHARGE: {
        int t = o->aux++, d0 = en_anim_len(o, A_CHARGE0);
        o->cls = 0x60 | CONTACT;                          /* shape $80: shots bounce */
        if (t < d0) { en_anim(o, A_CHARGE0, t, 0); break; }
        if (t == d0) o->y += 4 << 8;                      /* sub $1C, y += 4 */
        int c = t - d0, len = en_anim_len(o, A_CHARGE);
        en_anim(o, A_CHARGE, c, 1);
        if (len && c % len == 0) spawn(o, PUFF, px(o->x), px(o->y));   /* a puff each cycle */
        o->vx = o->right ? 0x300 : -0x300;
        if (en_walk4(o, 12, k_row, 1)) { o->right = !o->right; o->vx = -o->vx; }   /* a wall turns him */
        if (o->timer-- <= 0) {
            o->vx = 0; o->y -= 4 << 8;
            o->phase = C_RECOVER; o->timer = 28;
            en_anim(o, A_STAND, 0, 1);
        }
        break;
    }
    case C_RECOVER:
        en_anim(o, A_STAND, 0, 1);
        if (--o->timer <= 0) choose(o);
        break;
    case C_WALK: {
        static const int8_t k_rows[3] = {-12, 0, 12};
        int t = o->timer++;
        if (t % 45 == 0) en_face_player(o);
        en_anim(o, A_WALK, t, 1);
        o->vx = o->right ? 0x133 : -0x133;
        en_walk4(o, 12, k_rows, 3);
        if (t + 1 >= 120) {
            o->vx = 0;
            if (!((uint8_t)(en_rng4(2) - en_rng4(0)) & 3)) start_charge(o);   /* (E6 - E4) & 3 */
            else { o->phase = C_SUMMON; o->timer = 0; o->aux = 0; }
        }
        break;
    }
    case C_SUMMON: {
        int d = tick(o, A_SUMMON), t = o->timer;
        o->cls = 0x60 | CONTACT;                          /* shape $80 */
        int ph = t / d;
        if (ph == 0x0A && t % d == 0 && !o->aux) {        /* phase $0A: the carrier */
            int s = spawn(o, CARRIER, px(o->x) + (o->right ? 4 : -4), px(o->y) - 32);
            o->aux = 1;
            (void)s;
        }
        if (ph == 0x0A && count(o, CARRIER)) { en_anim_hold(o, A_SUMMON, ph); break; }   /* until the carrier is gone */
        en_anim_hold(o, A_SUMMON, ph);
        if (ph == 0x0E && t % d == 1) { choose(o); break; }
        o->timer++;
        break;
    }
    default:
        choose(o);
    }
}

static void ai(Obj *o)
{
    if (o->slot == 8) { body(o); return; }
    switch (o->phase) {
    case CARRIER: carrier(o); break;
    case COAL: coal(o); break;
    case PUFF: puff(o); break;
    default: o->fate = 2;
    }
}

AiFn mm6_boss5_charge(uint8_t mm5)
{
    return mm5 == 0x6B ? ai : NULL;
}
