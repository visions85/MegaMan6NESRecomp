/* Mega Man 4's Skull Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm4/MM4_BOSSES.md section 7). Body: MM4 type $71, one kind
 * holding every anim of the fight by MM4 sub-type ($02 watch / brake, $03
 * dash, $04 stand, $05 crouch-and-fire, $06 leap, $08 the shot, $01 the
 * barrier, $4B the intro pose MM6's intro object shows).
 *
 * bank38 $A800-$AA69 (the body), $AA64 (shot $72), bank3A $8823 (barrier $81,
 * an inert RTS: it only animates where it was put):
 * - WATCH ($A800, sub $02): reads the controller. Left/right held -> CROUCH;
 *   else a new B press -> LEAP. Streaks: ent_angle counts leaps, var1 crouches;
 *   the 3rd of the same answer in a row gives the other one instead.
 * - CROUCH ($A95C, sub $05, 11 phases): at anim phases 2, 5, 8 it skips the
 *   phase (INC), faces the player and fires a $72 shot (spawn offset $2F/$30:
 *   x -16/+16, y -4; 16-dir aim by entity_distance_calc, speeds $AA1C-$AA5B,
 *   direction $F796; straight up / down = horizontal in its facing); at phase
 *   10 -> WATCH (sub $02, facing the player, timers cleared).
 * - LEAP (sub $06): xvel / yvel by |dx| class (>= 0/32/64/128, $AA08/$AA0C);
 *   phase 0 is the crouch; at phase 1 it skips to phase 2, rises 7 px, faces
 *   the player and flies ($A874: gravity probe $08, wall probe $14, the anim
 *   held); landed -> phase 3; at phase 4 it faces the player -> STAND.
 * - STAND (sub $04, 9 phases): at phase 5 (skipped) the SKULL BARRIER (type
 *   $81, sub $01, shape $94: contact damage 0, deflects shots) appears on him;
 *   at phase 8 the hold time $AA5C[rnd & 7] -> HOLD.
 * - HOLD ($A8E4): faces the player, anim held; 30 frames before the end the
 *   barrier goes; at the end DASH (sub $03, 3.00 px/f toward the player for
 *   |dx|/4 frames, wall probe $14, turning at walls), then 32 frames of sub
 *   $02 (BRAKE), then WATCH.
 * Shot $72: shape $8F (contact 4, box [11, 15], not shootable: shots pass),
 * flies straight, no terrain; MM4's Skull Barrier ($FF) destroys it and
 * breaks. The body: shape $F6 throughout (contact 8, shootable).
 *
 * The barrier is CLS_DEFLECT (mm6_enemies_ai.h): shots that reach its weapon
 * box (18 x 18) bounce off, the player passes through it (MM4's contact damage
 * 0); it sits in a higher slot than the body, so shots meet it first. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

#define NES_B 0x40                        /* MM6 pads: $40 held, $42 new presses */
#define NES_LR 0x03
enum { S_INIT, S_WATCH, S_CROUCH, S_LEAP, S_STAND, S_HOLD, S_DASH, S_BRAKE };
enum { C_SHOT = 0x81, C_BARRIER = 0x82 };  /* children: O_PHASE from their first frame on */
enum { M_SHOT = 0x40, M_BARRIER = 0x20 };  /* and their mark (O_HP) from the body: shot | right << 4 | 16-dir */
#define A_BARRIER 0x01
#define A_WATCH 0x02
#define A_DASH 0x03
#define A_STAND 0x04
#define A_CROUCH 0x05
#define A_LEAP 0x06
#define A_SHOT 0x08

/* MM4 tables, read from the player's ROM (headerless PRG offsets) */
#define T_LEAP_THR 0x70A08u               /* bank38 $AA08: 4 |dx| thresholds */
#define T_LEAP_VEL 0x70A0Cu               /* $AA0C: x sub, x px, y sub, y px (4 each) */
#define T_SHOT_VEL 0x70A1Cu               /* $AA1C: x sub, x px, y sub, y px (16 each) */
#define T_HOLD 0x70A5Cu                   /* $AA5C: 8 hold times */
#define T_DIR16 0x7F776u                  /* fixed $F776: quadrant*4 + step -> 16-dir */
#define T_DIRBYTE 0x7F796u                /* fixed $F796: 16-dir -> dir byte */
static uint8_t rom(uint32_t off) { const uint8_t *m = en_mm4(); return m ? m[off] : 0; }

static const int8_t k_rows14[3] = {-11, 0, 11};   /* wall probe $14: x +12 */
static const int8_t k_feet08[3] = {-11, 0, 11};   /* gravity probe $08: y +12, rising $09: y -8 */

/* body state: phase = state | leap streak << 4 | crouch streak << 6; timer = MM4
 * anim phase (or the hold / dash / brake count); aux = the anim tick (var3) */
static int st(const Obj *o) { return o->phase & 0x0F; }
static void go(Obj *o, int s) { o->phase = (o->phase & 0xF0) | s; o->timer = 0; o->aux = 0; }
static int dur(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
/* MM4's anim step (the renderer after the AI): var3 == ticks -> next phase */
static void step(Obj *o, int id)
{
    int n = en_anim_frames(o, id);
    if (o->aux >= dur(o, id) - 1) { o->aux = 0; if (++o->timer >= n) o->timer = 0; }
    else o->aux++;
}
static int dist_x(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)) & 0xFF; }

static int body_alive(const Obj *o) { return R(O_TYPE + 8) == R(O_TYPE + o->slot) && R(O_BANK + 8) == 0x39; }
static int find_child(const Obj *o, int role)
{
    for (int s = LAST_SLOT; s > 8; --s)
        if (R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == role) return s;
    return -1;
}

/* $A8CC: the barrier on him */
static void summon(Obj *o)
{
    int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), o->right);
    if (s >= 0) { W(O_HP + s, M_BARRIER); W(O_CLASS + s, 0); }
}
/* $A900: the first sub-$01 entity goes */
static void unsummon(Obj *o)
{
    int s = find_child(o, C_BARRIER);
    if (s >= 0) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); }
}

/* $A990: one aimed shot */
static void fire(Obj *o)
{
    en_face_player(o);
    int x, y;
    en_player_pos(&x, &y);
    /* entity_distance_calc ($F71E): from the player to Skull */
    int dy = y - px(o->y), dx = x - px(o->x), q = 0;
    if (dy < 0) { dy = -dy; q = 4; }
    if (dx < 0) { dx = -dx; q += 2; }
    dx &= 0xFF; dy &= 0xFF;
    int major = dx, minor = dy;
    if (dx < dy) { major = dy; minor = dx; q += 1; }
    int a = major >> 2, sub = 0;
    if (a < minor) { sub = 1; if ((a << 1) < minor) sub = 2; }
    int i = rom(T_DIR16 + (unsigned)(q * 4 + sub)) & 0x0F;
    int sp = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 16 : -16), px(o->y) - 4, o->right);
    if (sp < 0) return;
    W(O_HP + sp, M_SHOT | (o->right ? 0x10 : 0) | i);   /* the framework clears the rest of a boss-kind child */
    W(O_CLASS + sp, 0xD4); W(O_HITBOX + sp, en_hitbox(6, 6));
}
/* the shot's vector: 16-dir i, the speeds $AA1C-$AA5B, direction $F796 (straight
 * up / down: Skull's facing, so horizontal) */
static void aim(Obj *o, int i, int right)
{
    int vxm = rom(T_SHOT_VEL + 16 + (unsigned)i) << 8 | rom(T_SHOT_VEL + (unsigned)i);
    int vym = rom(T_SHOT_VEL + 48 + (unsigned)i) << 8 | rom(T_SHOT_VEL + 32 + (unsigned)i);
    int dir = rom(T_DIRBYTE + (unsigned)i);
    if (!(dir & 3)) dir = right ? 1 : 2;
    o->vx = dir & 1 ? vxm : dir & 2 ? -vxm : 0;
    o->vy = dir & 4 ? vym : dir & 8 ? -vym : 0;
}

/* $A9EB: the leap by range class */
static void leap(Obj *o)
{
    int d = dist_x(o), c = 3;
    while (c > 0 && d < rom(T_LEAP_THR + (unsigned)c)) --c;
    o->vx = rom(T_LEAP_VEL + 4 + (unsigned)c) << 8 | rom(T_LEAP_VEL + (unsigned)c);          /* magnitude */
    o->vy = -(rom(T_LEAP_VEL + 12 + (unsigned)c) << 8 | rom(T_LEAP_VEL + 8 + (unsigned)c));  /* MM4 up */
    go(o, S_LEAP);
}
static void crouch(Obj *o) { go(o, S_CROUCH); }
static int streak_leap(const Obj *o) { return (o->phase >> 4) & 3; }
static int streak_crouch(const Obj *o) { return (o->phase >> 6) & 3; }
static void set_streaks(Obj *o, int l, int c) { o->phase = (o->phase & 0x0F) | (l & 3) << 4 | (c & 3) << 6; }
/* L_A836 / L_A855: the answers with their streak rule */
static void answer(Obj *o, int b)
{
    for (int k = 0; k < 3; ++k, b = !b) {
        if (b) {                                          /* B: leap */
            int l = streak_leap(o) + 1;
            set_streaks(o, l, 0);
            if (l == 3) continue;                         /* 3rd leap: crouch instead */
            leap(o);
        } else {                                          /* L/R: crouch */
            int c = streak_crouch(o) + 1;
            set_streaks(o, 0, c);
            if (c == 3) continue;                         /* 3rd crouch: leap instead */
            crouch(o);
        }
        return;
    }
}
/* L_A974: back to watching */
static void watch(Obj *o) { en_face_player(o); go(o, S_WATCH); o->vx = o->vy = 0; }

static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    switch (st(o)) {
    case S_INIT:                                          /* morph: sub $02 */
        o->vx = o->vy = 0;
        go(o, S_WATCH);
        /* fall through */
    case S_WATCH:                                         /* $A82A */
        en_anim_hold(o, A_WATCH, 0);
        if (R(0x40) & NES_LR) answer(o, 0);
        else if (R(0x42) & NES_B) answer(o, 1);
        if (st(o) == S_CROUCH) en_anim_hold(o, A_CROUCH, 0);
        else if (st(o) == S_LEAP) en_anim_hold(o, A_LEAP, 0);
        break;
    case S_CROUCH:                                        /* $A95C */
        if (o->timer == 2 || o->timer == 5 || o->timer == 8) { o->timer++; fire(o); }
        else if (o->timer >= 10) { watch(o); en_anim_hold(o, A_WATCH, 0); break; }
        step(o, A_CROUCH);
        en_anim_hold(o, A_CROUCH, o->timer);
        break;
    case S_LEAP:                                          /* $A800 (sub $06) / $A874 */
        if (o->timer == 1) {                              /* stand up and go */
            o->timer = 2;
            o->y -= 7 << 8;
            en_face_player(o);
            if (!o->right) o->vx = -o->vx;
        } else if (o->timer == 2) {                       /* in the air */
            if (en_fall4(o, 12, -8, k_feet08, 3) == 1) { o->timer = 3; o->aux = 0; }
            else { en_walk4(o, 12, k_rows14, 3); o->aux = 0; }
        } else if (o->timer >= 4) {                       /* settled: stand */
            en_face_player(o);
            o->vx = o->vy = 0;
            go(o, S_STAND);
            en_anim_hold(o, A_STAND, 0);
            break;
        }
        if (o->timer == 2) o->aux = 0;                    /* held */
        step(o, A_LEAP);
        en_anim_hold(o, A_LEAP, o->timer);
        break;
    case S_STAND:                                         /* $A8A7 */
        if (o->timer == 5) { o->timer++; summon(o); }
        else if (o->timer == 8) {
            int t = rom(T_HOLD + (unsigned)(en_rng4_mix(0, 2, 2) & 7));   /* $E6 = $E4 + $E6 */
            go(o, S_HOLD); o->timer = t ? t : 1;
            en_anim_hold(o, A_STAND, 8);
            break;
        }
        step(o, A_STAND);
        en_anim_hold(o, A_STAND, o->timer);
        break;
    case S_HOLD:                                          /* $A8E4 */
        en_face_player(o);
        en_anim_hold(o, A_STAND, 8);
        if (--o->timer == 0) {                            /* $A918: the dash */
            int n = dist_x(o) >> 2;
            o->vx = o->right ? 0x300 : -0x300;
            unsummon(o);
            if (n) { go(o, S_DASH); o->timer = n; en_anim(o, A_DASH, 0, 1); }
            else { go(o, S_BRAKE); o->timer = 32; en_anim_hold(o, A_WATCH, 0); }
        } else if (o->timer == 30) unsummon(o);
        break;
    case S_DASH:                                          /* $A93A */
        if (en_walk4(o, 12, k_rows14, 3)) { o->right = !o->right; o->vx = -o->vx; }
        en_anim(o, A_DASH, ++o->aux, 1);
        if (--o->timer <= 0) { o->vx = 0; go(o, S_BRAKE); o->timer = 32; en_anim_hold(o, A_WATCH, 0); }
        break;
    case S_BRAKE:                                         /* $A953 */
        en_anim_hold(o, A_WATCH, 0);
        if (--o->timer <= 0) watch(o);
        break;
    default:
        go(o, S_WATCH);
        break;
    }
    o->cls = 0x10 | 8;                                    /* shape $F6 throughout (contact 8, shootable) */
}

/* $AA64: straight on its vector; MM4's Skull Barrier ($FF) destroys it */
static void shot(Obj *o)
{
    if (!body_alive(o)) { o->fate = 2; return; }
    o->cls = 0xD4;                                        /* shape $8F: contact 4, shots pass */
    o->hitbox = (uint8_t)en_hitbox(6, 6);                 /* contact box [11, 15] */
    W(O_INBOX + o->slot, 0);
    en_move_free(o);
    o->right = o->vx > 0;
    en_anim_hold(o, A_SHOT, 0);
    int x = px(o->x), y = px(o->y), sx = x - CAM_X;
    if (sx < 0 || sx > 255 || y < 0 || y >= 0xF0) { o->fate = 2; return; }
    /* the player's Skull Barrier deletes it (mm6_wpn4_skull.c: class $D boss shots) */
}

/* bank3A $8823: an RTS; the anim runs where it was put */
static void barrier(Obj *o)
{
    if (!body_alive(o)) { o->fate = 2; return; }
    o->cls = CLS_DEFLECT; o->hitbox = (uint8_t)en_hitbox(36, 36);   /* shape $94: its weapon box 18 x 18 */
    W(O_INBOX + o->slot, 0);
    en_anim(o, A_BARRIER, o->aux, 1);
    o->aux = (o->aux + 1) & 0xFF;
}

static void ai(Obj *o)
{
    if (o->slot != 8 && !o->phase) {                      /* a child's first frame */
        if ((o->hp & 0xE0) == M_SHOT) { o->phase = C_SHOT; aim(o, o->hp & 0x0F, (o->hp & 0x10) != 0); }
        else if (o->hp == M_BARRIER) o->phase = C_BARRIER;
    }
    if (o->slot == 8) body(o);
    else if (o->phase == C_SHOT) shot(o);
    else if (o->phase == C_BARRIER) barrier(o);
    else o->fate = 2;
}

AiFn mm6_boss4_skull(uint8_t mm4)
{
    return mm4 == 0x71 ? ai : NULL;
}
