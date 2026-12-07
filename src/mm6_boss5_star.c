/* Mega Man 5's Star Man in MM6 (crossover stage 28; see mm6_enemies_ai.h, MM5 section,
 * and tools/crossover/mm5/MM5_BOSSES.md section 4). Body: MM5 type $8D, one kind holding
 * every anim of the fight by MM5 sub-type ($3B stand, $3C crouch / jump, $3D throw, $3F
 * the star shield, $40 the shield forming, $3E the intro pose MM6's intro object shows).
 * The reference is mm6_boss5_charge.c.
 *
 * 08:$A1CE-$A3AD (read from the ROM; MM5 anim phase = t / d, tick = t % d):
 * - SPAWN ($A1CE): a star shield (type $8E sub $40) at Star's position, linked; no free
 *   slot: try again next frame. Then CHOOSE in the same frame.
 * - CHOOSE ($A1ED): face the player. A stand count ($0480, 20 after a far jump, sub $3B)
 *   counts down first; at 0 sub $3C. |dx| >= $50: FAR jump (8592 Y0: yvel $05.AB, xvel
 *   |dx| / 45); else NEAR jump (8592 Y3: yvel $07.12, xvel (|dx| / 2) / 56). The jump
 *   waits for sub $3C's phase 1 (the crouch, phase 0), then holds phase 1 in the air:
 *   gravity with probe $1C (y +-16), x in the jump direction with probe $1E (x +-12),
 *   the facing kept.
 * - NEAR, first falling frame: (yvel hi ($FF) + $E7 + carry) & 1 (carry taken as 0: $E7
 *   even) -> THROW (sub $3D, no movement: Star hangs in the air facing the player); the
 *   shield is thrown at sub $3D phase 2; phase $0C is held while the shield exists (the
 *   thrown shield lives until it leaves the screen); then sub $3C phase 1 and the fall
 *   goes on. Else the plain fall.
 * - LAND ($A2AD, phase 2 of $3C, tick 8): far -> sub $3B, 20 frames -> CHOOSE. Near: no
 *   shield -> SPAWN; else ($E6 + $E4 + 1) & 3 == 0 -> CHOOSE, else a HOP (yvel 2.00, no
 *   x) whose first falling frame throws as above (no x movement); landing -> SPAWN.
 * - Shield ($A35F): copies Star's x / y while linked; sub $40 (shape 0: no contact, shots
 *   pass) until its phase 2, then sub $3F, shape $E4 (contact 4, box 32 x 32, every shot
 *   tinks: its table is 0 but Water Wave's $80, which deletes it). Thrown: 16-direction
 *   aim at the player (ECC2), speed set $08 (2.0 px/f, F470), raw moves, deleted off
 *   screen.
 * - Body: shape $C8 (contact 5, shootable, hitbox 20 x 20) throughout.
 *
 * RAM. Body (slot 8): phase = state, timer = anim t (the stand count in CHOOSE with sub
 * $3B), aux = sub index (bits 0-1) | near (bit 2) | jump direction right (bit 3).
 * Shield (any other slot): phase = $80 | linked 0 / thrown 1, timer = anim t, aux = 1
 * once formed (sub $3F). */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include "mm6_weapons.h"
#include <stddef.h>
#include <stdlib.h>

enum { BODY = 8, ROLE = 0x80, SH_LINKED = 0x80, SH_THROWN = 0x81 };
enum { S_SPAWN, S_CHOOSE, S_FAR, S_NEAR, S_THROW, S_FALL, S_LAND, S_HOP, S_HOPTHROW, S_HOPFALL };
#define A_STAND 0x3B
#define A_JUMP 0x3C
#define A_THROW 0x3D
#define A_SHIELD 0x3F
#define A_FORM 0x40
#define CONTACT 5
#define FIX(a) (0x1Fu * 0x2000u + ((unsigned)(a) - 0xE000u))   /* MM5 fixed bank 1F in en_mm5() */
static const uint8_t k_sub[3] = {A_STAND, A_JUMP, A_THROW};
static const int8_t k_zero[1] = {0};

static int tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int dx_player(const Obj *o)
{
    int x, y; en_player_pos(&x, &y);
    return abs(x - px(o->x)) & 0xFF;                      /* EC94: the low byte */
}
static int shield_slot(const Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != BODY && R(O_TYPE + s) && R(O_TYPE + s) == R(O_TYPE + o->slot) && (R(O_PHASE + s) & 0xFE) == ROLE)
            return s;
    return -1;
}
/* 1C:8592: yvel table Y, xvel = (A << 8) / divisor (F22D) */
static void jump8592(Obj *o, int y, int a, int right)
{
    static const int k_vy[4] = {0x5AB, 0x77B, 0x4E6, 0x712}, k_div[4] = {45, 59, 39, 56};
    o->vy = -k_vy[y];
    int v = (a << 8) / k_div[y];
    o->vx = right ? v : -v;
}

/* ---- the shield ($8E, 08:$A35F) --------------------------------------------- */
/* ECC2: 16-direction index from the object to the player; F470 with speed set $08 */
static void aim(Obj *o)
{
    const uint8_t *m5 = en_mm5();
    if (!m5) { o->vx = o->right ? 0x200 : -0x200; o->vy = 0; return; }
    int x, y; en_player_pos(&x, &y);
    int ady = (y & 0xFF) - (px(o->y) & 0xFF), f = 0;
    if (ady < 0) { ady = -ady; f = 4; }
    int adx = x - px(o->x);
    if (adx < 0) { adx = -adx; f += 2; }
    adx &= 0xFF;
    int major = adx, minor = ady;
    if (adx < ady) { major = ady; minor = adx; f += 1; }
    int sub = (major >> 2) >= minor ? 0 : ((major >> 2) << 1) >= minor ? 1 : 2;
    int d16 = m5[FIX(0xED2B) + (unsigned)(f * 4 + sub)] & 15;
    int dir = m5[FIX(0xED4B) + (unsigned)d16], k = (d16 & 7) | 0x08;
    int xm = m5[FIX(0xF4EE) + (unsigned)k] << 8 | m5[FIX(0xF49E) + (unsigned)k];
    int ym = m5[FIX(0xF4EE) + (unsigned)(k ^ 4)] << 8 | m5[FIX(0xF49E) + (unsigned)(k ^ 4)];
    o->vx = dir & 1 ? xm : dir & 2 ? -xm : 0;
    o->vy = dir & 4 ? ym : dir & 8 ? -ym : 0;
}
static void shield(Obj *o)
{
    if (wiped5(o, 0x8E) && o->aux) { o->fate = 2; return; }   /* 1C:80BF: Water Wave's $80 deletes it */
    if (R(O_TYPE + BODY) != R(O_TYPE + o->slot)) { o->fate = 2; return; }
    if (o->phase == SH_LINKED) {
        o->x = en_get_x(BODY); o->y = en_get_y(BODY);
        if (!o->aux && o->timer / tick(o, A_FORM) == 2) { o->aux = 1; o->timer = 0; }   /* sub $3F, shape $E4 */
        int bsub = k_sub[R(O_AUX + BODY) & 3], bst = R(O_PHASE + BODY);
        if (bsub == A_THROW && (bst == S_THROW || bst == S_HOPTHROW) &&
            R(O_TIMER + BODY) / tick(o, A_THROW) == 2) {  /* thrown */
            aim(o);
            o->phase = SH_THROWN;
        }
    }
    if (o->phase == SH_THROWN) {                          /* 8541 + EA86: raw moves */
        en_move_free(o);
        int sx = px(o->x) - (CAM_X & ~0xFF), y = px(o->y);
        if (sx < 0 || sx > 255 || y < 0 || y > 239) { o->fate = 2; return; }
    }
    if (o->aux) {
        o->cls = 0x60 | 4;                                /* shape $E4: contact 4, shots tink (tables 0) */
        if (wash5(0x8E)) { o->cls = 0x10 | 4; o->hp = 0; }   /* Water Wave: class 1 so its shot reaches it */
        o->hitbox = (uint8_t)en_hitbox(32, 32);
        en_anim(o, A_SHIELD, o->timer, 1);
        o->timer = (o->timer + 1) % (en_anim_len(o, A_SHIELD) ? en_anim_len(o, A_SHIELD) : 1);
    } else {
        o->cls = 0;                                       /* shape 0: forming */
        o->hitbox = (uint8_t)en_hitbox(32, 32);
        en_anim(o, A_FORM, o->timer, 0);
        o->timer++;
    }
}

/* ---- the body ----------------------------------------------------------------- */
static int spawn_shield(Obj *o)
{
    int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), o->right);
    if (s < 0) return 0;
    W(O_PHASE + s, SH_LINKED);
    return 1;
}
static void set_sub(Obj *o, int i) { o->aux = (o->aux & ~3) | i; o->timer = 0; }
/* $A28D: phase 1 held; gravity, probe $1C (y +-16); x in the jump direction, probe $1E
 * (x +-12), the facing kept (851A). 1 = landed (phase 2, tick 0) */
static int fall_move(Obj *o, int right, int d)
{
    o->timer = d;
    if (en_fall4(o, 16, -16, k_zero, 1) == 1) { o->timer = 2 * d; o->vx = 0; return 1; }
    o->vx = right ? abs(o->vx) : -abs(o->vx);
    en_walk4(o, 12, k_zero, 1);
    return 0;
}

static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    o->cls = 0x10 | CONTACT;                              /* shape $C8 */
    o->hitbox = (uint8_t)en_hitbox(20, 20);
    int sub = k_sub[o->aux & 3], d = tick(o, sub), ph = o->timer / d, tk = o->timer % d;
    int right = (o->aux >> 3) & 1, hold = 0, again;
    do {
        again = 0;
        switch (o->phase) {
        case S_SPAWN:                                     /* $A1CE */
            if (!spawn_shield(o)) break;
            o->phase = S_CHOOSE; again = 1;
            break;
        case S_CHOOSE:                                    /* $A1ED */
            en_face_player(o);
            if (sub == A_STAND) {                         /* the stand count */
                if (--o->timer > 0) { hold = 2; break; }
                set_sub(o, 1); sub = A_JUMP; d = tick(o, sub); ph = tk = 0;
            }
            right = o->right;
            if (dx_player(o) >= 0x50) { o->aux &= ~4; jump8592(o, 0, dx_player(o), right); o->phase = S_FAR; }
            else { o->aux |= 4; jump8592(o, 3, dx_player(o) >> 1, right); o->phase = S_NEAR; }
            o->aux = (o->aux & ~8) | right << 3;
            again = 1;
            break;
        case S_FAR:                                       /* $A288 */
            if (ph == 0) break;
            o->phase = S_FALL; again = 1;
            break;
        case S_NEAR:                                      /* $A236 */
            if (ph == 0) break;
            if (o->vy <= 0) { if (fall_move(o, right, d)) o->phase = S_LAND; break; }   /* rising: $A28D */
            if (((0xFF + en_rng4(3)) & 1) == 0) {         /* $A240: (yvel hi + $E7) & 1 */
                o->phase = S_FALL; o->timer = d;          /* $A275: sub $3C, phase 1; returns */
                break;
            }
            set_sub(o, 2); sub = A_THROW; d = tick(o, sub); ph = tk = 0;
            o->phase = S_THROW; again = 1;
            break;
        case S_THROW:                                     /* $A25B / $A324 */
        case S_HOPTHROW:
            en_face_player(o);                            /* 850B: the look only */
            if (shield_slot(o) >= 0) {
                if (ph == 0x0C) o->timer = ph * d;        /* hold the last phase */
                break;
            }
            set_sub(o, 1); o->timer = tick(o, A_JUMP);    /* sub $3C, phase 1 */
            sub = A_JUMP; d = tick(o, sub); ph = 1; tk = 0;
            o->phase = o->phase == S_THROW ? S_FALL : S_HOPFALL;
            again = o->phase == S_HOPFALL;                /* $A275 returns; $A33E runs $A350 */
            break;
        case S_FALL:                                      /* $A28D */
            if (fall_move(o, right, d)) { o->phase = S_LAND; again = 1; }
            break;
        case S_LAND:                                      /* $A2AD */
            if (o->timer % d != 8) break;
            if (!(o->aux & 4)) { set_sub(o, 0); o->timer = 20; o->phase = S_CHOOSE; hold = 2; break; }
            if (shield_slot(o) < 0) { o->phase = S_SPAWN; break; }
            if (!((en_rng4(2) + en_rng4(0) + 1) & 3)) { o->phase = S_CHOOSE; break; }   /* carry set by CMP */
            o->vy = -0x200; o->vx = 0;                    /* the hop */
            o->timer = d;                                 /* sub $3C, phase 1 */
            o->phase = S_HOP; again = 1;
            break;
        case S_HOP:                                       /* $A310 */
            if (o->vy > 0) {                              /* falling: throw */
                set_sub(o, 2); sub = A_THROW; d = tick(o, sub); ph = tk = 0;
                o->phase = S_HOPTHROW; again = 1;
                break;
            }
            /* fall through: $A350 */
        case S_HOPFALL:                                   /* $A350 */
            o->timer = ph * d;
            if (en_fall4(o, 16, -16, k_zero, 1) == 1) o->phase = S_SPAWN;   /* $A2F0 (phase 1 kept) */
            break;
        default:
            o->phase = S_SPAWN;
        }
        if (again) { sub = k_sub[o->aux & 3]; d = tick(o, sub); ph = o->timer / d; tk = o->timer % d; }
    } while (again);
    (void)tk;
    sub = k_sub[o->aux & 3];
    if (hold == 2) { en_anim(o, A_STAND, 0, 1); return; }  /* timer is the stand count */
    int len = en_anim_len(o, sub);
    en_anim(o, sub, o->timer, 1);
    o->timer = len > 0 ? (o->timer + 1) % len : 0;
}

static void ai(Obj *o)
{
    if (o->slot == BODY) { body(o); return; }
    if ((o->phase & 0xFE) == ROLE) shield(o);
    else o->fate = 2;
}

AiFn mm6_boss5_star(uint8_t mm5)
{
    return mm5 == 0x8D ? ai : NULL;
}
