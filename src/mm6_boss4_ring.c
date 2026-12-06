/* Mega Man 4's Ring Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm4/MM4_BOSSES.md). Body: MM4 type $75, one kind holding
 * every anim of the fight by MM4 sub-type ($09 stand, $0A run, $0B run-throw,
 * $0C jump, $0D air throw, $11 throw, $10 the blade). Reference: Toad Man in
 * mm6_boss4_toad.c.
 *
 * bank38 $AA6A-$AD27:
 * - STAND ($AA6A, sub $09): a pause (ent_hp) counts down to the JUMP (yvel
 *   6.52 up, sub $0C). With no pause: fewer than 2 blades out (L_ABEC) ->
 *   the throw (sub $11; phase 2 releases a blade facing the player, phase 4
 *   -> sub $09), then 30 frames; 2 out -> just the 30 frames.
 * - JUMP ($AABB, sub $0C): phase 1 lifts y by 8 (and skips to phase 2);
 *   phase 2 held while rising (gravity probe $0C: y+12, x -11/0/11; ceiling
 *   y-16); falling at phase 2 -> AIR THROW; phase 3 held until it lands ->
 *   phase 4; phase 5: faces the player and RUNS for ((|dx| + 32) & $FF) / 2
 *   frames, with a trigger count ($E6 - $E5 - borrow) & 3 (0 -> 1).
 * - AIR THROW ($AB3D, sub $0D): gravity every frame; phase 2 throws (facing
 *   the player first; MM4 skips only the anim phase with 2 blades out, so the
 *   blade always flies); phase 4 -> sub $0C at phase 3.
 * - RUN ($AB63, sub $0A): 2.00 px/f (the shell's xvel), wall probe $14 (x+12,
 *   y -11/0/11). A wall or the run time out -> PAUSE (32 frames facing the
 *   player, sub $09) -> STAND. Each new B press counts; on the trigger count,
 *   with fewer than 2 blades out and the player ahead -> RUN-THROW (sub $0B,
 *   the anim goes on from the run's phase): phase 6 throws (no turn), phase 8
 *   -> sub $0A at phase 3. He keeps running through it.
 * - Blade (type $76, $AC6C): offset $2B/$2C (x -24/+24), 6.00 px/f straight
 *   ahead for ((|dx| + 32) & $FF) / 6 + 1 frames (div8), then 8 frames still;
 *   then it aims at Ring (entity_distance_from_y, 16 directions, speed set
 *   $10 = 6 px/f, MM4's sine table) for 2 * out frames, re-aiming every frame
 *   unless MM4's axis check refuses (the target index & 3 against the
 *   outbound direction bits), 8 frames still between legs. Within 20 px of
 *   Ring on both axes it is caught (deleted). No terrain; shape $80 (contact
 *   4, shots pass through).
 * - Shape $E3 throughout (contact 8, shootable).
 *
 * RAM (body, slot 8): phase bits 0-2 = state, bits 4-6 = sub index (k_sub);
 * timer = ent_hp (STAND) / var5 (RUN) / var1 (PAUSE); aux = anim frames;
 * vx = the run speed; vy = the fall speed, or in RUN the B-press count (low
 * byte) and the trigger (high byte). Blades (any other slot): the outbound
 * time in HP at spawn (the framework's first frame of the boss kind clears
 * phase / timer / speeds); then phase = $80 | leg | var5's horizontal bits
 * << 2, timer = the leg's count, hp = the turn allowance (2 * out). */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

enum { BODY_SLOT = 8, CHILD = 0x80 };
enum { R_STAND, R_JUMP, R_AIR, R_RUN, R_PAUSE };
enum { B_OUT, B_HOVER, B_RETURN };
enum { A_STAND = 0x09, A_RUN = 0x0A, A_RUN_THROW = 0x0B, A_JUMP = 0x0C, A_AIR_THROW = 0x0D, A_BLADE = 0x10,
       A_THROW = 0x11 };
static const uint8_t k_sub[6] = {A_STAND, A_RUN, A_RUN_THROW, A_JUMP, A_AIR_THROW, A_THROW};
#define NES_B 0x40                            /* MM6 new presses ($42): B */
/* fixed bank tables (MM4 PRG offsets): $F776 octant -> 16-dir, $F796 16-dir -> dir byte,
 * $FD45 / $FD5D the speed sine table (lo / hi) */
#define T_OCT 0x7F776u
#define T_DIR 0x7F796u
#define T_SIN_LO 0x7FD45u
#define T_SIN_HI 0x7FD5Du

static int tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)) & 0xFF; }

/* L_ABEC: blades out (our type in any slot but the body's) */
static int blades(void)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != BODY_SLOT && R(O_TYPE + s) && R(O_TYPE + s) == R(O_TYPE + BODY_SLOT) && R(O_BANK + s) == 0x39) ++n;
    return n;
}

/* ---- the blade ($76) -------------------------------------------------------- */
/* entity_distance_from_y: the 16-direction index from the blade to the body */
static int dir16(const Obj *o, const uint8_t *rom)
{
    int bx = px(en_get_x(BODY_SLOT)), by = px(en_get_y(BODY_SLOT)), f = 0;
    int ady = (by - px(o->y)) & 0xFF, dx = bx - px(o->x), adx;
    if (by < px(o->y)) { ady = (px(o->y) - by) & 0xFF; f = 4; }
    adx = abs(dx) & 0xFF;
    if (dx < 0) f += 2;
    int major = adx, minor = ady;
    if (adx < ady) { major = ady; minor = adx; f |= 1; }
    int sub = (major >> 2) >= minor ? 0 : ((major >> 2) << 1) >= minor ? 1 : 2;
    return rom[T_OCT + (unsigned)(f * 4 + sub)] & 15;
}
/* entity_set_dir_velocity with speed set $10 (6 px/f): dir byte and speeds */
static int set_dir_velocity(Obj *o, const uint8_t *rom, int idx)
{
    int dir = rom[T_DIR + (unsigned)idx], k = (idx & 7) | 0x10;
    int xm = rom[T_SIN_HI + (unsigned)k] << 8 | rom[T_SIN_LO + (unsigned)k];
    int ym = rom[T_SIN_HI + (unsigned)(k ^ 4)] << 8 | rom[T_SIN_LO + (unsigned)(k ^ 4)];
    o->vx = dir & 1 ? xm : dir & 2 ? -xm : 0;
    o->vy = dir & 4 ? ym : dir & 8 ? -ym : 0;
    if (dir & 3) o->right = dir & 1;                      /* entity_facing_dispatch's flip */
    return dir;
}

static void blade(Obj *o)
{
    const uint8_t *rom = en_mm4();
    if (!rom || R(O_BANK + BODY_SLOT) != 0x39 || R(O_TYPE + BODY_SLOT) != R(O_TYPE + o->slot)) { o->fate = 2; return; }
    W(O_INBOX + o->slot, 0);
    o->cls = 0xD0 | 4; o->hitbox = (uint8_t)en_hitbox(16, 16);   /* shape $80 */
    if (!(o->phase & CHILD)) {                            /* L_AC07's set-up */
        int out = o->hp & 0xFF;
        o->timer = out; o->hp = (2 * out) & 0x7F;
        o->phase = CHILD | B_OUT | (o->right ? 1 : 2) << 2;   /* var5 = the outbound dir */
        o->vx = o->right ? 0x600 : -0x600; o->vy = 0; o->aux = 0;
    }
    int leg = o->phase & 3, h = (o->phase >> 2) & 3, move = 1;
    if (leg == B_OUT) {                                   /* $AC6C */
        o->x += o->vx; o->y += o->vy;
        move = 0;
        if (--o->timer <= 0) { leg = B_HOVER; o->timer = 8; }
    } else {
        int steer = 0, idx = 0;
        if (leg == B_HOVER) {                             /* $AC87 */
            if (--o->timer > 0) move = 0;
            else {
                leg = B_RETURN;
                idx = dir16(o, rom);
                o->timer = o->hp;                         /* the turn allowance */
                steer = 1;
            }
        }
        if (move && !steer) {                             /* $ACA6: the axis check (var5's vertical bits stay 0) */
            idx = dir16(o, rom);
            int th = idx & 3;
            steer = 1;
            if (h && th) {
                if (th != h) steer = 0;
                else h = th;
            }
        }
        if (move) {
            if (steer) set_dir_velocity(o, rom, idx);
            o->x += o->vx; o->y += o->vy;                 /* $ACE9 */
            if (--o->timer <= 0) { leg = B_HOVER; o->timer = 8; }
            int bx = px(en_get_x(BODY_SLOT)), by = px(en_get_y(BODY_SLOT));
            if ((abs(px(o->x) - bx) & 0xFF) < 20 && (abs(px(o->y) - by) & 0xFF) < 20) { o->fate = 2; return; }   /* caught */
        }
    }
    o->phase = CHILD | leg | h << 2;
    int len = en_anim_len(o, A_BLADE);
    en_anim(o, A_BLADE, o->aux, 1);
    o->aux = len > 0 ? (o->aux + 1) % len : 0;
    int sx = px(o->x) - CAM_X, y = px(o->y);
    if (sx < -44 || sx > 303 || y < 0 || y > 0xEF) o->fate = 2;   /* wide range: 48 px off screen */
}

/* ---- body ------------------------------------------------------------------- */
static int sub_index(int id) { for (int i = 0; i < 6; ++i) if (k_sub[i] == id) return i; return 0; }

/* L_AC07 (turn = 1) / L_AC0D: the blade, past the release frame */
static void throw_blade(Obj *o, int turn, int d)
{
    if (turn) en_face_player(o);
    o->aux += d;
    int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 24 : -24), px(o->y), o->right);
    if (s < 0) return;
    W(O_HP + s, ((dx_player(o) + 32) & 0xFF) / 6 + 1);  /* div8, quotient + 1 */
}

static void body(Obj *o)
{
    static const int8_t k_feet[3] = {-11, 0, 11}, k_rows[3] = {-11, 0, 11};
    if (en_boss_hits(o) == 2) return;
    o->cls = 0x10 | 8;                                    /* shape $E3: contact 8, shootable */
    int st = o->phase & 7, sub = k_sub[(o->phase >> 4) & 7], d = tick(o, sub), ph = o->aux / d;
    switch (st) {
    case R_STAND:                                         /* $AA6A */
        if (o->timer) {
            if (--o->timer == 0) { o->vy = -0x652; st = R_JUMP; sub = A_JUMP; o->aux = 0; }
            break;
        }
        if (sub != A_THROW) {
            if (blades() >= 2) o->timer = 30;
            else { sub = A_THROW; o->aux = 0; }
            break;
        }
        if (ph == 2) throw_blade(o, 1, d);
        else if (ph == 4) { sub = A_STAND; o->aux = 0; o->timer = 30; }
        break;
    case R_JUMP:                                          /* $AABB */
        if (ph == 3 || (ph == 2 && o->vy <= 0)) {         /* held: rising / landing */
            o->aux = ph * d;
            if (en_fall4(o, 12, -16, k_feet, 3)) o->aux = (ph + 1) * d;
        } else if (ph == 2) { st = R_AIR; sub = A_AIR_THROW; o->aux = 0; }   /* falling: air throw */
        else if (ph == 1) { o->aux += d; o->y -= 8 << 8; }
        else if (ph == 5) {                               /* the run */
            en_face_player(o);
            int v = (dx_player(o) + 32) & 0xFF, trig = (en_rng4(2) - en_rng4(1) - !(v & 1)) & 3;   /* $E6 - $E5, the carry from LSR */
            o->timer = v >> 1;
            o->vy = (trig ? trig : 1) << 8;               /* press count 0, trigger */
            o->vx = o->right ? 0x200 : -0x200;
            st = R_RUN; sub = A_RUN; o->aux = 0;
        }
        break;
    case R_AIR:                                           /* $AB3D */
        en_fall4(o, 12, -16, k_feet, 3);
        if (ph == 2) throw_blade(o, 1, d);
        else if (ph == 4) { st = R_JUMP; sub = A_JUMP; o->aux = 3 * tick(o, A_JUMP) + o->aux % d; }
        break;
    case R_PAUSE:                                         /* $AB63, var1 */
        en_face_player(o);
        if (--o->timer <= 0) { o->timer = 0; st = R_STAND; }
        break;
    case R_RUN: {
        int wall = en_walk4(o, 12, k_rows, 3), check = 0;
        if (sub != A_RUN) check = 1;
        else if (wall || (o->timer = (o->timer - 1) & 0xFF) == 0) {   /* the pause */
            o->timer = 32; st = R_PAUSE; sub = A_STAND; o->aux = 0; o->vx = 0; o->vy = 0;
        } else if (R(0x42) & NES_B) {                     /* reads the controller */
            int n = ((o->vy & 0xFF) + 1) & 0xFF, trig = (o->vy >> 8) & 3;
            o->vy = trig << 8 | n;
            if (n != trig) check = 1;
            else if (blades() < 2) {
                int x, y;
                en_player_pos(&x, &y);
                int me = px(o->x) & 0xFF, him = x & 0xFF;
                if (o->right ? me < him : me >= him) sub = A_RUN_THROW;   /* the player ahead */
            }
        }
        if (check) {                                      /* L_ABD8 */
            d = tick(o, sub); ph = o->aux / d;
            if (ph == 6) throw_blade(o, 0, d);
            else if (ph == 8) { sub = A_RUN; o->aux = 3 * tick(o, A_RUN) + o->aux % d; }
        }
        break;
    }
    }
    o->phase = st | sub_index(sub) << 4;
    int len = en_anim_len(o, sub);
    en_anim(o, sub, o->aux, 1);
    o->aux = len > 0 ? (o->aux + 1) % len : 0;
}

static void ai(Obj *o) { if (o->slot == BODY_SLOT) body(o); else blade(o); }

AiFn mm6_boss4_ring(uint8_t mm4)
{
    return mm4 == 0x75 ? ai : NULL;
}
