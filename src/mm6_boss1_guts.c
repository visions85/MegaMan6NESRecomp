/* Mega Man 1's Guts Man in MM6 (crossover stage 37, MM1 stage 5; body = pseudo type $85,
 * k_mm2_boss[37]). Conventions: mm6_enemies_ai.h (MM1 section); the MM1 helpers, RAM layout and
 * projectile pass: mm6_boss1_shots.h. MM1 code: 7:E56E (handler), states 7:E6CA
 * (tools/crossover/mm1/MM1_BOSSES.md "Guts Man").
 *
 * States (seq_step; every "landing" state waits for the quake to end first):
 * - 5 leap: anim $30 + anim_ctrl $1F (the crouch, anim $31, 15 frames), straight up at 4.30 -> 25.
 * - airborne (7 9 11 13 15 17 19 21; 25 without setting the speed): x speed 1.09 along $43; no
 *   move while the anim_ctrl runs; moves on 3 frames in 4 (frame counter & 3); landing: seq - 1,
 *   anim $25, the quake (shake_timer 32), sound $28.
 * - 25 (after the first leap): on landing also anim $2D and the ceiling rock (record 3: x = boss
 *   x -+ (-10), y $20, anim frame $19, gravity, no contact, one-shot), $44 += 1.
 * - 24: when the rock is caught ($44 == 0): anim $2E + anim_ctrl $1F (anim $2F: holding the rock,
 *   kept while the quake lasts) -> 23 once it is over. 23: when the anim_ctrl ran out: face the
 *   player, -> 22, the rock (record 2) thrown at 4.00 px/f at the player's y + 12
 *   (proportional_velocity 7:F8C6), $44 += 1.
 * - 22: when the rock is gone: face the player; random_mod 3: 0 -> 5; 1 -> leap toward him (15);
 *   2 -> leap away (21).
 * - 20: rng bit 0 set -> 5, else leap away -> 19. 18 / 14 / 12: hop again (face the player,
 *   leap) and come back to this state - 1. 16 / 6: -> 5. 10: rng bit 0 clear -> 5, else leap
 *   away -> 9. 8: leap away -> 7.
 * Rock (anim $32, 14 x 14, contact 7:FEBB[5] = 4): thrown (flags $03: tile collision, no gravity)
 * it breaks at a wall, the floor or ceiling, or off the screen (react_thrown_block 05:$99C2: $44 -= 1,
 * 4 fragments $56 at x +8 +24 +8 +24 / y +8 +8 +24 +24 with x px 4 4 3 3, y px 2 0 2 0 up, along
 * the rock's facing, 7:F826-F836); the ceiling rock (flags bit 3) just goes at its anim end
 * ($44 -= 1: caught).
 * The quake (MM1 NMI 7:D4A8, shake_timer $20): a helper object (phase $C0, timer = shake_timer,
 * aux = the stun) shakes the screen: MM1 adds 7:D583[k] to its x scroll and 7:D588[k] to its y
 * (k = (timer >> 1) & 3 on odd frames, else 4 = none; no carry into the nametable bit). MM6's NMI
 * scrolls by $F7 + $069D and $F9 + $069C, also without a carry, and MM6 itself leaves both at 0
 * here (its pause saves them), so the offsets go there (y: see shake()). On every quake frame it
 * stuns a grounded player (MM1 player state 2: 48 frames without control, a 0.E0 hop at its
 * start, drifting 0.125 px/f along his facing). */
#include "mm6_boss1_shots.h"
#include "mm6_crossover.h"   /* [B1c] mm6x_mm1_stage */

static const uint8_t k_anims[] = {0x25, 0x2D, 0x2E, 0x30};
#define NANIMS ((int)sizeof k_anims)
enum { A_IDLE = 0x25, A_LAND = 0x2D, A_HOLD = 0x2E, A_LEAP = 0x30, A_ROCK = 0x32 };
enum { REC_ROCK = 2, REC_CEILING = 3 };
#define SHAKE_Y 0x069C
#define SHAKE_X 0x069D
/* MM1's y offset $E8 (y scroll 232) wraps into the nametable below, which is MM1's own picture
 * (vertical mirroring) but MM6's free $2800 (horizontal mirroring: a black screen); both y phases
 * scroll up 8 as step D did, the x phases are MM1's bytes */
static void shake(int k)
{
    W(SHAKE_X, en1_rd(7, 0xD583u + (unsigned)k));
    W(SHAKE_Y, en1_rd(7, 0xD588u + (unsigned)k) ? 8 : 0);
}

/* ---- the quake ------------------------------------------------------------------ */
static int quake_slot(void)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != 8 && b1_is_boss_kind(s) && R(O_PHASE + s) == P1_HELPER) return s;
    return -1;
}
static int shake_timer(void) { int s = quake_slot(); return s < 0 ? 0 : R(O_TIMER + s); }
static void quake_start(const Obj *o)
{
    int s = quake_slot();
    if (s < 0) s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), 0);
    if (s < 0) return;
    W(O_PHASE + s, P1_HELPER); W(O_TIMER + s, 0x20);
}
static int player_alive(void) { return R(O_TYPE) && R(O_HP) && !(R(O_HP) & 0x80); }
/* no input reaches the player (as mm6_boss3_hard.c's stun: MM6 runs slot 0 last); release = the
 * first free frame: buttons still held are not new presses */
static void stun_input(int release)
{
    W(0x42, 0); W(0x43, 0); W(0x9A, 0);
    if (release) return;
    W(0x40, 0); W(0x41, 0); W(0x99, 0); W(0x9E, 0);
}
static void quake(Obj *o)
{
    o->cls = 0; o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    int sh = o->timer, stun = o->aux;
    if (!b1_body_alive() || !player_alive()) {
        if (stun) stun_input(1);
        shake(4); o->fate = 2;
        return;
    }
    if (sh) {                                                 /* NMI: DEC shake_timer */
        o->timer = sh - 1;
        int k = (sh & 1) ? (sh >> 1) & 3 : 4;
        shake(k);
        if (!stun && R(0xAD)) {                               /* a grounded player: state 2 */
            stun = 48;
            W(0x05C8, 0xFF); W(0x05B1, 0x20); W(0x94, 7); W(0xAD, 0);   /* yvel 0.E0 up */
        }
    } else shake(4);
    if (stun) {
        stun_input(--stun == 0);
        en_push_player(o->stage, (R(O_FLAGS) & 0x40) ? 0x20 : -0x20);
    }
    o->aux = stun;
    if (!o->timer && !stun) { shake(4); o->fate = 2; }
}

/* ---- the rock ------------------------------------------------------------------- */
static void react(Obj *o, int reason)
{
    (void)reason;
    if (o->aux != A_ROCK) { o->fate = 2; return; }            /* fragments: react_default */
    b1_dec44();
    o->fate = 2;
    if (o->phase & F1_ONESHOT) return;                        /* the ceiling rock: caught */
    int x = px(o->x), y = px(o->y) & 0xFF, anim = en1_rd(7, 0xF836u + (unsigned)mm6x_mm1_stage(o->stage))   /* [B1c] by current_stage (refights) */;
    for (unsigned i = 0; i < 4; ++i) {                        /* place_block_quarter 7:F826 */
        int fx = x + en1_rd(7, 0xF826u + i), fy = (y + en1_rd(7, 0xF82Au + i)) & 0xFF;
        int s = en_spawn(o->stage, o->kd->type, fx, fy, o->right);
        if (s < 0) break;
        b1_pwrite(s, F1_CONTACT, anim, 0, o->right, en1_rd(7, 0xF82Eu + i) << 8, -(en1_rd(7, 0xF832u + i) << 8));
    }
}

/* proportional_velocity 7:F8C6 at 4.00 px/f: the larger axis gets the speed, the other its share */
static void aim(int s, int adx, int from_y, int to_y)
{
    int below = to_y > from_y, ady = below ? to_y - from_y - 1 : from_y - to_y;   /* EOR #$FF on a borrow */
    int vx, vy, sp = 0x400;
    if (adx >= ady) { vx = sp; vy = adx ? sp * ady / adx : 0; }
    else { vy = sp; vx = sp * adx / ady; }
    en_set_speed(s, vx, below ? vy : -vy);
}

/* ---- the body ------------------------------------------------------------------- */
static void leap(Obj *o, B1 *b)                              /* gutsman_leap */
{
    b1_anim(o, b, A_LEAP, 1, 1);
    b->spd = 0; o->vy = -0x430;
    b->seq = 25;
}
static void leap_away(Obj *o, B1 *b)                         /* gutsman_leap_away */
{
    b1_update_facing(o, b);
    leap(o, b);
    b->dir = !b->dir;
    b->seq = 19;
}
/* gutsman_air_tick: 1 on landing */
static int air_tick(Obj *o, B1 *b)
{
    if (b1_ctl_on(o, b) || !(R(0xF3) & 3)) return 0;
    if (!(b1_walk_tick(o, b) & EN1_LANDED)) return 0;
    b->seq--;
    b1_anim(o, b, A_IDLE, 0, B1_KEEP);
    quake_start(o);
    mm6_music_mm1_sfx(0x28);
    return 1;
}

static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) { int s = quake_slot(); if (s >= 0) shake(4); return; }
    B1 b;
    b1_load(o, &b, k_anims);
    if (!b.seq) { b.seq = 5; b.anim = A_IDLE; b.ctl = 0; b.dir = 0; b.spd = 0; o->timer = 0; o->aux = 0; o->vy = 0; }
    int sh = shake_timer();
    switch (b.seq) {
    case 5:
        leap(o, &b);
        break;
    case 6: case 16:                                          /* gutsman_land_wait */
        if (!sh) b.seq = 5;
        break;
    case 7: case 9: case 11: case 13: case 15: case 17: case 19: case 21:   /* gutsman_airborne */
        b.spd = 0x109;
        air_tick(o, &b);
        break;
    case 8:                                                   /* gutsman_land_b */
        if (!sh) { leap_away(o, &b); b.seq = 7; }
        break;
    case 10:                                                  /* gutsman_land_a */
        if (sh) break;
        if (!(en1_rng() & 1)) b.seq = 5;
        else { leap_away(o, &b); b.seq = 9; }
        break;
    case 12: case 14: case 18: {                              /* gutsman_land_rehop */
        if (sh) break;
        int keep = b.seq;
        b1_update_facing(o, &b);
        leap(o, &b);
        b.seq = keep - 1;
        break;
    }
    case 20:                                                  /* gutsman_land_roll */
        if (sh) break;
        if (en1_rng() & 1) b.seq = 5;
        else leap_away(o, &b);
        break;
    case 22: {                                                /* gutsman_pattern_roll */
        if (o->aux) break;
        b1_update_facing(o, &b);
        int r = en1_random(3);
        if (r < 1) { b.seq = 5; break; }
        leap(o, &b);
        if (r == 1) b.seq = 15;
        else { b.seq = 21; b.dir = !b.dir; }
        break;
    }
    case 23: {                                                /* gutsman_throw_rock */
        if (b1_ctl_on(o, &b)) break;
        int adx = b1_face(o);
        b.seq--;
        int s = b1_spawn(o, REC_ROCK, px(o->x), R(O_Y + 8), o->right);
        if (s < 0) break;
        aim(s, adx, (R(O_Y + 8) - 0x18) & 0xFF, (b1_player_y() + 0x0C) & 0xFF);
        o->aux = (o->aux + 1) & 0xFF;
        break;
    }
    case 24:                                                  /* gutsman_windup */
        if (o->aux) break;
        b1_anim(o, &b, A_HOLD, 1, 1);
        if (!sh) b.seq--;
        break;
    case 25:                                                  /* gutsman_ceiling_rock */
        if (!air_tick(o, &b)) break;
        b1_anim(o, &b, A_LAND, 1, B1_KEEP);
        {
            int s = b1_spawn(o, REC_CEILING, px(o->x), R(O_Y + 8), o->right);
            if (s < 0) break;
            if (R(O_Y + 8) != 0xC0) W(O_TIMER + s, 0x19);
            W(O_Y + s, 0x20);
            o->aux = (o->aux + 1) & 0xFF;
        }
        break;
    default:
        b.seq = 5;
        break;
    }
    o->cls = (uint8_t)(0x10 | (o->kd->contact > 15 ? 15 : o->kd->contact));
    b1_show(o, &b);
    b1_save(o, &b, k_anims, NANIMS);
}

static void ai(Obj *o)
{
    if (o->slot == 8 && !(o->phase & P1_MARK)) body(o);
    else if (o->phase == P1_HELPER) quake(o);
    else b1_proj(o, react);
}

AiFn mm6_boss1_guts(uint8_t type)
{
    return type == 0x85 ? ai : NULL;
}
