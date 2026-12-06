/* Mega Man 4's Pharaoh Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm4/MM4_BOSSES.md). Body: MM4 type $84, one kind holding
 * every anim of the fight by MM4 sub-type ($39 idle, $3A fire, $3B / $3D jump
 * (looking ahead / back), $3C / $3E throw (ahead / back), $3F the fast shot,
 * $40 the aimed shot). Reference: Toad Man in mm6_boss4_toad.c.
 *
 * bank38 $B330-$B53B (action cycler, parameter blocks $B516):
 * - INIT ($B330): angle = left; action 2.
 * - IDLE ($B33A, sub $39): faces the player every frame (angle = his side);
 *   30 frames (ent_hp), then L_B71E: index = random & 7 + 8 * range class
 *   (|dx| >= 128: 2, >= 64: 1), action = $B4FE[index] (read from the MM4 PRG).
 * - Action load: sub, PC, yvel, throw countdown (var5) and hops (var6):
 *   0 FIRE  sub $3A, -, -, -;  1 LEAP sub $3B, 6.52 up, 24, 1;
 *   2 HOPS  sub $3B, 4.E5 up, 16, 2.  xvel = 2.00 for all.
 * - FIRE ($B387): faces the player; at anim phase $12 a fast shot (type $85:
 *   offset $2B/$2C = x -24/+24, 6.00 px/f straight, contact 6) and the anim
 *   skips to phase $13; at phase $15 -> IDLE.
 * - LEAP ($B3C9, once): xvel = |dx| / 50 (div16); |dx| < 128 cancels the
 *   throw (var5 = 0); then the air code the same frame.
 * - AIR ($B3F8): in a jump form ($3B / $3D) the side of the player is
 *   re-checked (L_B476) and a change swaps $3B <-> $3D (the travel direction
 *   and the sprite facing stay). Gravity probe $0A (y+16, x -11/0/11; ceiling
 *   y-8); landing: hops - 1, 0 -> IDLE, else a re-hop at 4.E5 with
 *   countdown 16. In the air: wall probe $32 (x+12, y -15/0/15), a wall sets
 *   hops = 1; else the countdown reaching 0 switches to the throw form
 *   (sub + 1, anim from the top). In a throw form: phase 2 throws the aimed
 *   shot (type $86: offset $4C/$4D, or $4E/$4F from $3E with the direction
 *   reversed = behind him; 4.00 px/f aimed at the player by entity_aim_setup,
 *   the horizontal side kept; contact 2) and the anim skips a phase; phase 4
 *   -> back to the jump form.
 * - Shape $E4 throughout (contact 4, shootable). Flash Stopper freezes him
 *   and his shots ($FF in MM4's table: mm6_weapons does it).
 *
 * RAM (body, slot 8): phase bits 0-1 = state (0 LEAP / fresh, 1 IDLE,
 * 2 FIRE, 3 AIR), bits 2-4 = sub - $39, bit 5 = angle (the player's side
 * last seen: 1 = right), bits 6-7 = hops left; timer = ent_hp (IDLE) / var5
 * (AIR); aux = anim frames; vx / vy = MM4's speeds (+ = right / down).
 * Children (any other slot): role in HP at spawn (1 fast, 2 aimed: the
 * framework's first frame of the boss kind clears phase / timer / speeds),
 * phase bit 7 once set up. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

enum { BODY_SLOT = 8, CHILD = 0x80, FAST = 1, AIMED = 2 };
enum { P_LEAP, P_IDLE, P_FIRE, P_AIR };
enum { A_IDLE = 0x39, A_FIRE = 0x3A, A_JUMP = 0x3B, A_THROW = 0x3C, A_JUMP_BACK = 0x3D, A_THROW_BACK = 0x3E,
       A_FAST = 0x3F, A_AIMED = 0x40 };
#define REMAP_OFF 0x714FEu                    /* bank38 $B4FE: the action remap (24 bytes) */

static int tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)) & 0xFF; }

/* Flash Stopper (MM4 table $FF: Pharaoh and his shots freeze): mm6_weapons stops the
 * boss kind while the stop runs (mm6_weapons_ai.h W_FROZEN = 2), except on a frame
 * with a hit pending, when the body runs only to take it (the pellets, shot byte $E1,
 * do MM4's buster damage in en_boss_hits). */
#define W_FROZEN 0x06C7
static int flash_stopped(void) { return R(W_FROZEN) == 2; }

/* ---- children --------------------------------------------------------------- */
static void child(Obj *o)
{
    if (R(O_BANK + BODY_SLOT) != 0x39 || R(O_TYPE + BODY_SLOT) != R(O_TYPE + o->slot)) { o->fate = 2; return; }
    W(O_INBOX + o->slot, 0);
    if (!(o->phase & CHILD)) {
        int role = o->hp & 3;
        o->phase = CHILD | role; o->aux = 0; o->hp = 0;
        if (role == FAST) { o->vx = o->right ? 0x600 : -0x600; o->vy = 0; }
        else {                                            /* entity_aim_setup, 4.00 px/f */
            int x, y;
            en_player_pos(&x, &y);
            int ax = abs(x - px(o->x)) & 0xFF, ay = abs(y - px(o->y)) & 0xFF, vx, vy;
            if (ay >= ax) { vy = 0x400; vx = ay ? 0x400 * ax / ay : 0; }
            else { vx = 0x400; vy = 0x400 * ay / ax; }
            o->vx = o->right ? vx : -vx;                  /* the throw side is kept */
            o->vy = y >= px(o->y) ? vy : -vy;
        }
    }
    int role = o->phase & 3, id = role == FAST ? A_FAST : A_AIMED;
    if (role == FAST) { o->cls = 0xD0 | 6; o->hitbox = (uint8_t)en_hitbox(16, 24); }   /* shape $91 */
    else { o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(6, 6); }                  /* shape $8F */
    o->x += o->vx; o->y += o->vy;
    int len = en_anim_len(o, id);
    en_anim(o, id, o->aux, 1);
    o->aux = len > 0 ? (o->aux + 1) % len : 0;
    int sx = px(o->x) - CAM_X, y = px(o->y);
    if (sx < -8 || sx > 263 || y < 0 || y > 0xEF) o->fate = 2;   /* $85: culled off screen; $86: y_screen != 0 */
}

static int spawn(Obj *o, int dx, int dy, int right, int role)
{
    int s = en_spawn(o->stage, o->kd->type, px(o->x) + dx, px(o->y) + dy, right);
    if (s >= 0) W(O_HP + s, role);
    return s;
}

/* ---- body ------------------------------------------------------------------- */
typedef struct { int st, sub, ang, hops; } Pf;
static void pack(Obj *o, const Pf *p) { o->phase = p->st | (p->sub - A_IDLE) << 2 | p->ang << 5 | p->hops << 6; }

static void to_idle(Obj *o, Pf *p)                     /* L_B417 */
{
    p->st = P_IDLE; p->sub = A_IDLE; p->hops = 0;
    o->timer = 30; o->aux = 0; o->vx = o->vy = 0;
}

static void action(Obj *o, Pf *p, int a)                /* L_B352: parameter block a */
{
    static const uint8_t k_sub[3] = {A_FIRE, A_JUMP, A_JUMP}, k_st[3] = {P_FIRE, P_LEAP, P_AIR};
    static const int k_vy[3] = {0, 0x652, 0x4E5}, k_count[3] = {0, 24, 16}, k_hops[3] = {0, 1, 2};
    p->sub = k_sub[a]; p->st = k_st[a]; p->hops = k_hops[a];
    o->aux = 0; o->vy = -k_vy[a]; o->timer = k_count[a];
    o->vx = o->right ? 0x200 : -0x200;
}

static void throw_aimed(Obj *o, const Pf *p)           /* L_B4A6 */
{
    int back = p->sub == A_THROW_BACK, right = o->right ^ back;
    /* entity_spawn_offset $4C-$4F: x -12/+12 (ahead), +8/-8 (behind), y +4 */
    int dx = back ? (right ? -8 : 8) : (right ? 12 : -12);
    spawn(o, dx, 4, right, AIMED);
}

static void body(Obj *o)
{
    static const int8_t k_feet[3] = {-11, 0, 11}, k_rows[3] = {-15, 0, 15};
    int frozen = flash_stopped();
    if (en_boss_hits(o) == 2) return;
    o->cls = 0x10 | 4;                                    /* shape $E4: contact 4, shootable */
    if (frozen) {                                         /* stun $82: the AI and the anim stop */
        en_anim(o, A_IDLE + ((o->phase >> 2) & 7), o->aux, 1);
        return;
    }
    Pf p = {o->phase & 3, A_IDLE + ((o->phase >> 2) & 7), (o->phase >> 5) & 1, o->phase >> 6};
    if (o->phase == 0) {                                  /* $B330: morph */
        p.ang = 0;                                        /* ent_angle = 2: left */
        action(o, &p, 2);
        goto show;
    }
    int d = tick(o, p.sub), ph = o->aux / d;
    switch (p.st) {
    case P_IDLE: {                                        /* $B33A */
        en_face_player(o);
        p.ang = o->right;
        if (--o->timer > 0) break;
        o->timer = 0;
        const uint8_t *rom = en_mm4();
        int dist = dx_player(o), cls = dist >= 128 ? 2 : dist >= 64 ? 1 : 0;
        int r = (en_rng4(3) + en_rng4(0) + en_rng4(1)) & 7;   /* L_B724: ($E7 + $E4 + $E5) & 7 */
        int a = rom ? rom[REMAP_OFF + (unsigned)(r + 8 * cls)] : 0;
        action(o, &p, a > 2 ? 0 : a);
        break;
    }
    case P_FIRE:                                          /* $B387 */
        en_face_player(o);
        if (ph == 0x12) {
            o->aux += d;                                  /* past the release */
            spawn(o, o->right ? 24 : -24, 0, o->right, FAST);
        } else if (ph == 0x15) to_idle(o, &p);
        break;
    case P_LEAP: {                                        /* $B3C9 */
        int dist = dx_player(o);
        if (dist < 128) o->timer = 0;
        int v = dist * 256 / 50;
        o->vx = o->right ? v : -v;
        p.st = P_AIR;
    }
        /* fall through */
    case P_AIR: {                                         /* $B3F8 */
        if (p.sub == A_JUMP || p.sub == A_JUMP_BACK) {    /* L_B476 */
            int x, y;
            en_player_pos(&x, &y);
            int side = x > px(o->x);
            if (side != p.ang) { p.ang = side; p.sub = p.sub == A_JUMP_BACK ? A_JUMP : A_JUMP_BACK; }
        }
        if (en_fall4(o, 16, -8, k_feet, 3) == 1) {        /* landed */
            if (--p.hops <= 0) { to_idle(o, &p); break; }
            o->vy = -0x4E5; o->timer = 16;
            break;
        }
        if (en_walk4(o, 12, k_rows, 3)) p.hops = 1;       /* a wall cuts the bounce short */
        else if (o->timer && --o->timer == 0) {           /* the throw form */
            p.sub++; o->aux = 0;
            break;
        }
        if (p.sub == A_THROW || p.sub == A_THROW_BACK) {  /* L_B455 */
            d = tick(o, p.sub); ph = o->aux / d;
            if (ph == 4) { p.sub--; o->aux = 0; }
            else if (ph == 2) { o->aux += d; throw_aimed(o, &p); }
        }
        break;
    }
    }
show:
    pack(o, &p);
    {
        int len = en_anim_len(o, p.sub);
        en_anim(o, p.sub, o->aux, 1);
        o->aux = len > 0 ? (o->aux + 1) % len : 0;
    }
}

static void ai(Obj *o) { if (o->slot == BODY_SLOT) body(o); else child(o); }

AiFn mm6_boss4_pharaoh(uint8_t mm4)
{
    return mm4 == 0x84 ? ai : NULL;
}
