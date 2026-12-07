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
 * 06:$A1F8 (read from the ROM; anim phase / tick are modelled by Obj.timer = frames since the
 * sub-type was set, as MM5's anim engine counts them after the AI):
 * - CHOOSE (PC $A1F8, every frame): face the player (EC16 + EC30); |dx| < 61 -> WALK; else
 *   the stand counter ($0468; set to 30 with sub $19 when it is 0, kept across states) counts
 *   down and at 0 -> CHARGE the same frame. The counter is not reset when he walks away.
 * - CHARGE (A21C): sub $1B, still shootable; at its tick 6: sub $1C, face the player, y += 4,
 *   xvel 3.00, shape $80, v5 = |dx| / 3 (at least 1); each frame EA3F probe $1E (x +-12; a
 *   wall turns him, EC4A), v5 -= 1, at 0 -> end; else at anim phase 0 tick 0 a smoke puff
 *   ($6D sub $21, shape 0) at spawn offset $3A / $3B (x -4 / +4, y -32: the smokestack).
 *   End (A2AB): y -= 4, sub $19, shape $C0, face the player, 28 frames (A2D3), then WALK
 *   (not CHOOSE).
 * - WALK (A2DD): xvel $01.33, sub $1A, 120 frames counting this one; faces the player at
 *   frames 44 and 89 ($04B0 = 45); a wall (probe $1E) turns him (EC4A); at frame 119 (no move)
 *   (E6 - E4) & 3 == 0 -> CHARGE, else SUMMON.
 * - SUMMON (A33F, sub $1D, shape $80): faces the player every frame; at phase $0A a coal
 *   carrier ($6C sub $1E, shape $87, 8.00 px/f up, offset $3A / $3B); phase $0A is held
 *   while any $6C (the carrier or its falling coals) exists, then phase $0B; at phase $0E tick
 *   2 -> CHOOSE (sub $19, shape $C0). MM5's sound $42 is not played (no MM6 equivalent).
 * - The morph's shape $D7 (contact [18, 28], hitbox [20, 32]) stays until the first shape $80.
 * - Carrier (06:$A3C5): rises until y < 8, hides; 28 frames later the row (E7 - E4) & 7, which
 *   is stored back to $E4, of 06:$A43D gives 3 falling coals ($6C sub $22, shape $80: contact
 *   4, hitbox [16, 16]) at y 8, yvel FF.C0 then gravity (E968); the carrier deletes itself.
 * - Carrier and coals: not shootable, tables 0: shots pass; Water Wave / Star Crash ($80 in
 *   the $6C tables) delete them (wiped5 / class5). The boss's death deletes every other object (1C:84BF). */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include "mm6_weapons.h"
#include <stddef.h>
#include <stdlib.h>

enum { C_CHOOSE, C_PRE, C_CHARGE, C_RECOVER, C_WALK, C_SUMMON };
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
/* Obj.vy (he never moves vertically): low byte = the stand counter $0468, bit 8 = the
 * morph's shape $D7 has been replaced */
#define STAND_T(o) ((o)->vy & 0xFF)
#define SHAPED 0x100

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
    if (s >= 0) { W(O_PHASE + s, role); W(O_TIMER + s, 0); W(O_AUX + s, 0); }
    return s;
}
static int body_alive(const Obj *o)
{
    return R(O_TYPE + 8) == R(O_TYPE + o->slot) && !(R(O_PHASE + 8) & 0x80) && R(O_HP + 8) != 0xFF;
}
/* $6C (shape $80 / $87): not shootable; Water Wave / Star Crash (table $80) delete it */
static int coal_hits(Obj *o, int w, int h)
{
    if (wiped5(o, 0x6C)) { o->fate = 2; return 1; }
    class5(o, 0x6C, 4);                                   /* contact 4; tables 0: shots pass */
    o->hitbox = (uint8_t)en_hitbox(w, h);
    return 0;
}

/* ---- children -------------------------------------------------------------- */
static void puff(Obj *o)                                  /* $6D: effect only */
{
    if (!body_alive(o)) { o->fate = 2; return; }
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    en_anim(o, A_PUFF, o->timer, 0);
    if (++o->timer >= en_anim_len(o, A_PUFF)) o->fate = 2;
}
static void coal(Obj *o)
{
    if (!body_alive(o)) { o->fate = 2; return; }
    if (coal_hits(o, 16, 16)) return;                     /* shape $80 */
    en_anim(o, A_COAL, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_gravity4(o);                                       /* E968: yvel -= $40, no terrain */
    en_move_free(o);
    if (px(o->y) >= 0xF0) o->fate = 2;
}
static void carrier(Obj *o)                               /* 06:$A3C5 */
{
    if (!body_alive(o)) { o->fate = 2; return; }
    if (!o->aux) {                                        /* rising at 8.00 px/f (E94A) */
        if (coal_hits(o, 4, 4)) return;                   /* shape $87 */
        en_anim(o, A_CARRIER, o->timer, 1);
        o->timer = (o->timer + 1) & 0xFF;
        o->vx = 0; o->vy = -0x800;
        en_move_free(o);
        if (px(o->y) >= 8) return;
        o->aux = 1; o->timer = 28;                        /* hidden (flags bit 2), t = $1C */
    }
    W(O_INBOX + o->slot, 0);
    o->hidden = 1; o->cls = 0;
    if (--o->timer > 0) return;
    const uint8_t *m5 = en_mm5();
    uint8_t v = (uint8_t)(en_rng4(3) - en_rng4(0));       /* E7 - E4, stored to $E4 */
    W(EN_RNG4_E4, v);
    int row = v & 7, page = px(o->x) & ~0xFF;
    for (int i = 0; i < 3 && m5; ++i) {
        int x = m5[0x06u * 0x2000u + 0x043Du + 3u * (unsigned)row + (unsigned)i];   /* 06:$A43D */
        int s = spawn(o, COAL, page + x, 8);
        if (s < 0) break;
        en_set_speed(s, 0, 0x40);                         /* EA34: FF.C0 */
    }
    o->fate = 2;
}

/* ---- the body ----------------------------------------------------------------- */
static void face(Obj *o) { en_face_player(o); }          /* EC16 + EC30 */
static void choose(Obj *o)
{
    o->phase = C_CHOOSE; o->timer = 0; o->aux = 0; o->vx = 0; o->vy |= SHAPED;
    en_anim(o, A_STAND, 0, 1);
}
static void charge_start(Obj *o)                          /* A21C */
{
    o->phase = C_PRE; o->timer = 0; o->vx = 0;
    en_anim(o, A_CHARGE0, 0, 0);
}
static void charge_step(Obj *o)                           /* A272 */
{
    static const int8_t k_row[1] = {0};
    if (en_walk4(o, 12, k_row, 1)) { o->right = !o->right; o->vx = -o->vx; }   /* EC4A */
    int len = en_anim_len(o, A_CHARGE), t = o->timer;
    en_anim(o, A_CHARGE, t, 1);
    o->timer = (t + 1) & 0xFF;
    if (--o->aux <= 0) {                                  /* A2AB */
        o->y -= 4 << 8; o->vx = 0;
        face(o);
        o->phase = C_RECOVER; o->aux = 28 - 1;            /* A2D3 runs the same frame */
        en_anim(o, A_STAND, 0, 1);
        return;
    }
    if (len && t % len == 0) spawn(o, PUFF, px(o->x) + (o->right ? 4 : -4), px(o->y) - 32);
}
static void walk_step(Obj *o)                             /* A300 */
{
    static const int8_t k_row[1] = {0};
    int k = o->timer;
    if (k >= 119) {                                       /* $0498 ran out */
        o->vx = 0;
        if (!((uint8_t)(en_rng4(2) - en_rng4(0)) & 3)) charge_start(o);   /* (E6 - E4) & 3 */
        else { o->phase = C_SUMMON; o->timer = 0; o->aux = 0; o->vy |= SHAPED; en_anim(o, A_SUMMON, 0, 0); }
        return;
    }
    if (k == 44 || k == 89) face(o);                      /* $04B0 */
    o->vx = o->right ? 0x133 : -0x133;
    if (en_walk4(o, 12, k_row, 1)) { o->right = !o->right; o->vx = -o->vx; }   /* EC4A */
    en_anim(o, A_WALK, k, 1);
    o->timer = k + 1;
}
static void walk_start(Obj *o)                            /* A2DD */
{
    o->phase = C_WALK; o->timer = 0;
    walk_step(o);
}
static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    int shootable = 1;
    switch (o->phase) {
    case C_CHOOSE:                                        /* 06:$A1F8 */
        face(o);
        if (dx_player(o) < 61) { walk_start(o); break; }
        {
            int t = STAND_T(o);
            if (!t) { t = 30; en_anim(o, A_STAND, 0, 1); }
            --t;
            o->vy = (o->vy & ~0xFF) | t;
            if (!t) charge_start(o);
        }
        break;
    case C_PRE: {                                         /* A22B: sub $1B until its tick 6 */
        int t = ++o->timer;
        if (t < 6) { en_anim(o, A_CHARGE0, t, 0); break; }
        face(o);
        o->y += 4 << 8;
        o->vx = o->right ? 0x300 : -0x300;
        o->vy |= SHAPED;
        int n = dx_player(o) / 3;                         /* F207 */
        o->aux = n ? n : 1;
        o->phase = C_CHARGE; o->timer = 0;
        charge_step(o);
        break;
    }
    case C_CHARGE:
        charge_step(o);
        break;
    case C_RECOVER:                                       /* A2D3 */
        en_anim(o, A_STAND, 0, 1);
        if (--o->aux <= 0) walk_start(o);
        break;
    case C_WALK:
        walk_step(o);
        break;
    case C_SUMMON: {                                      /* A33F / A383 / A3A2 */
        face(o);
        int t = ++o->timer, ph = t / 3;
        if (!o->aux && ph == 0x0A) {                      /* phase $0A: the carrier */
            spawn(o, CARRIER, px(o->x) + (o->right ? 4 : -4), px(o->y) - 32);
            o->aux = 1;
        }
        if (o->aux && ph < 0x0B) {
            if (count(o, CARRIER) || count(o, COAL)) { o->timer = 0x0A * 3; en_anim_hold(o, A_SUMMON, 0x0A); break; }
            o->timer = t = 0x0B * 3;
        }
        if (t == 0x0E * 3 + 2) { choose(o); break; }
        en_anim(o, A_SUMMON, t, 0);
        break;
    }
    default:
        choose(o);
    }
    if (o->phase == C_CHARGE || o->phase == C_SUMMON) shootable = 0;   /* shape $80 */
    o->cls = (uint8_t)((shootable ? 0x10 : 0x60) | CONTACT);
    o->hitbox = (uint8_t)(o->vy & SHAPED ? en_hitbox(16, 16) : en_hitbox(20, 32));   /* $C0 / $80, or $D7 */
}

static void ai(Obj *o)
{
    if (o->slot == 8 && !(o->phase & 0x80)) { body(o); return; }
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
