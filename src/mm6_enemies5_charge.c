/* MM5 enemies of Charge Man's stage (crossover stage 29; mm6_enemies_ai.h, MM5 section;
 * owners of shared types: tools/crossover/enemies/MM6_OBJECT_NOTES.md section 11).
 * Numbers: tools/crossover/mm5/MM5_ENEMIES_4-7.md, checked against the MM5 code (addresses
 * below). Owned here: $19 bomb-dropping flier (+ $1A bomb), $1D shelled walker (+ $55
 * shots, $2F explosion), $41 train parallax controller (split bands), and the shared $33
 * catapult (+ $34 bomb, $8C explosion; also Napalm) and $59 missile heavy (+ $62 homing
 * missile, its head; also Napalm) and $04, the drop trigger (the player's part:
 * mm6_train5.c). $17 / $56 / $68 are stone's, $5D gyro's.
 *
 * Children are spawned as the parent's kind and told apart by phase >= $80 (roles below);
 * a child whose MM5 type differs from the kind's takes its own MM5 damage (hits5). */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include "mm6_layer4.h"
#include <stddef.h>
#include <stdlib.h>


#define CHARGE 29
enum { CR_ON, CR_A78S, CR_A78, CR_A79S, CR_A79, CR_FRAME = 14 };   /* en_stage_ram() */

/* ---- shared helpers ------------------------------------------------------ */
#define FIXED(a) (0x3C000u + ((unsigned)(a) - 0xC000u))   /* MM5 fixed banks $1E/$1F */
static int pdx(const Obj *o) { int x, y; en_player_pos(&x, &y); return x - px(o->x); }
static int pdy(const Obj *o) { int x, y; en_player_pos(&x, &y); return y - px(o->y); }
static int tick_of(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
/* ECC2: 16-way angle to the player (0 up, 4 right, 8 down, 12 left), table $ED2B */
static int aim16(const Obj *o)
{
    int dy = pdy(o), dx = pdx(o), f = 0;
    if (dy < 0) { dy = -dy; f |= 4; }
    if (dx < 0) { dx = -dx; f |= 2; }
    if (dx > 255) dx = 255;
    if (dy > 255) dy = 255;
    int maj = dx, mn = dy;
    if (dx < dy) { maj = dy; mn = dx; f |= 1; }
    int sub = (maj >> 2) >= mn ? 0 : ((maj >> 2) << 1) >= mn ? 1 : 2;
    const uint8_t *m = en_mm5();
    return m ? m[FIXED(0xED2B) + f * 4 + sub] & 15 : 0;
}
/* F470: speeds from angle and speed row (MM5 tables $ED4B dir, $F49E / $F4EE magnitudes) */
static void f470(int *vx, int *vy, int angle, int row)
{
    const uint8_t *m = en_mm5();
    angle &= 15;
    if (!m) { *vx = *vy = 0; return; }
    int dir = m[FIXED(0xED4B) + angle], i = (angle & 7) | row, j = i ^ 4;
    int sx = m[FIXED(0xF4EE) + i] << 8 | m[FIXED(0xF49E) + i];
    int sy = m[FIXED(0xF4EE) + j] << 8 | m[FIXED(0xF49E) + j];
    *vx = dir & 1 ? sx : dir & 2 ? -sx : 0;
    *vy = dir & 4 ? sy : dir & 8 ? -sy : 0;
}
static int spawn_role(Obj *o, int role, int x, int y, int right)
{
    int s = en_spawn(o->stage, o->kd->type, x, y, right);
    if (s >= 0) W(O_PHASE + s, role);
    return s;
}
static int count_role(const Obj *o, int lo, int hi, int parent)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) >= lo && R(O_PHASE + s) <= hi &&
            (parent < 0 || R(O_AUX + s) == parent)) ++n;
    return n;
}
/* en_take_hits for an MM5 type other than the kind's (1C:809D): hp in *hp (the object's
 * own or its parent's); 0 none, 1 hurt, 2 killed, 3 deleted outright (1C:80B5: Water Wave /
 * Star Crash with bit 7 in the type's table, before the shield and stun checks, at any hp) */
static int hits5(Obj *o, int type, int *hp)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return 0;
    if ((v >> 4) == 0xE && wash5(type)) return 3;
    if ((R(O_CLASS + o->slot) >> 4) == 6 || R(O_CLASS + o->slot) == CLS_DEFLECT) return 0;
    if (R(O_FLAGS + o->slot) & EN5_STUN) return 0;
    const uint8_t *m = en_mm5();
    int w = v >> 4, dmg = w == 1 ? ((v & 0x0F) >= 3 ? 3 : 1) : (v & 0x0F), d5;
    if (v == 0x14) dmg = 2;
    else if (w == 0xE && (d5 = mm6_weapons_mm5_damage(type, v)) >= 0) dmg = d5 & 0x7F;
    if (w == 1 && m && !m[0x800 + type]) dmg = 0;          /* bank 0 $A800: buster table */
    if (!dmg) return 0;
    o->flash = 1; SOUND(0x35);
    W(O_FLAGS + o->slot, R(O_FLAGS + o->slot) | EN5_STUN);
    *hp -= dmg;
    if (*hp <= 0) { *hp = 0; return 2; }
    return 1;
}
static int hits_self(Obj *o, int type)
{
    int r = hits5(o, type, &o->hp);
    if (r == 3) o->fate = 2;
    if (r == 2) {
        if (mm6_weapons_mm5_gravity_kill(o->slot)) { o->phase = EN5_FALL_UP; o->timer = 0; o->vx = o->vy = 0; o->cls = 0; }
        else o->fate = 1;
    }
    return r;
}
/* a straight shot of MM5 type t (1C:$8CBC: raw move, no terrain; shape $87: not shootable),
 * anim in aux: class and Water Wave / Star Crash by t's tables (wiped5 / class5) */
static void straight_shot(Obj *o, int t, int contact)
{
    if (wiped5(o, t)) { o->fate = 2; return; }
    class5(o, t, contact);
    o->hitbox = (uint8_t)en_hitbox(10, 8);
    en_anim_hold(o, o->aux, 0);
    en_move_free(o);
}
/* 1C:$9066 ($2F harmless / $8C contact 5): ~10 type $01 explosions around it at the
 * $EB62 / $EBBC offsets $10..$18 (one, then two every 2 frames), while its own anim
 * $42 runs; then gone. RAM: timer = frames, aux = explosions spawned. */
enum { EXPL_SMALL = 0xF0 };
static void small_expl(Obj *o) { o->fate = 5; }
static void multi_expl(Obj *o, int contact)
{
    const uint8_t *m = en_mm5();
    W(O_INBOX + o->slot, 0);
    class5(o, 0x8C, contact);                             /* $2F / $8C: tables 0, shots pass */
    o->hitbox = (uint8_t)en_hitbox(30, 28);
    en_anim(o, 0x42, o->timer, 0);
    if (o->aux < 9 && m && (o->timer == 0 || !(o->timer & 1))) {
        for (int k = 0; k < (o->timer ? 2 : 1) && o->aux < 9; ++k, ++o->aux) {
            int dx = (int8_t)m[FIXED(0xEB62) + 0x10 + o->aux], dy = (int8_t)m[FIXED(0xEBBC) + 0x10 + o->aux];
            int s = en_spawn(o->stage, o->kd->type, px(o->x) + dx, px(o->y) + dy, 0);
            if (s >= 0) W(O_PHASE + s, EXPL_SMALL);
        }
    }
    if (++o->timer >= en_anim_len(o, 0x42) && o->aux >= 9) o->fate = 2;
}

/* ---- $19 bomb-dropping flier (1C:$8FA0) / $1A bomb (1C:$9011) ----------------
 * Flies at 1.20 px/f toward its spawn facing (anim $31). When the 16-way angle to the
 * player is 6 or 10: anim $32 (14 phases of 5 frames); at the last frame of phases
 * 4, 8 and $C a bomb $1A (anim $33, shape $CA: contact 6, shootable, hp 1) at y + 20
 * with yvel FF.C0 (falling 0.25), then gravity (probe v$06: the origin); landed ->
 * the type $01 explosion. At the last frame of phase $0D: anim $34, flies on.
 * RAM: phase = state (0 fly, 1 bomb, 2 leave), timer = frames in the anim. */
enum { FL_FLY, FL_BOMB, FL_LEAVE, FL_BOMBOBJ = 0x80 };
static void fl_bomb(Obj *o)
{
    static const int8_t k_x0[1] = {0};
    if (!(o->aux & 1)) { o->hp = 1; o->aux = 1; }
    o->cls = 0x10 | 6;
    o->hitbox = (uint8_t)en_hitbox(18, 8);
    if (hits_self(o, 0x1A)) return;
    en_anim_hold(o, 0x33, 0);
    if (en_fall4(o, 0, 0, k_x0, 1) == 1) o->fate = 5;
    else if (px(o->y) >= 0xF0) o->fate = 2;
}
static void flier(Obj *o)
{
    if (o->phase == FL_BOMBOBJ) { fl_bomb(o); return; }
    o->cls = 0x10 | 5;                                    /* shape $D2 */
    o->hitbox = (uint8_t)en_hitbox(22, 32);
    if (en_take_hits(o)) return;
    if (!(o->phase & 0x40)) { o->phase = 0x40 | FL_FLY; o->timer = 0; }
    int st = o->phase & 3;
    o->vx = o->right ? 0x133 : -0x133; o->vy = 0;
    en_move_free(o);
    if (st == FL_FLY) {
        en_anim(o, 0x31, o->timer, 1);
        int a = aim16(o);
        if (a == 6 || a == 10) { st = FL_BOMB; o->timer = 0; }
    }
    if (st == FL_BOMB) {
        int d = tick_of(o, 0x32), t = o->timer, ph = t / d;
        en_anim(o, 0x32, t, 0);
        if (t % d == d - 1) {
            if (ph == 4 || ph == 8 || ph == 12) {
                int s = spawn_role(o, FL_BOMBOBJ, px(o->x), px(o->y) + 20, o->right);
                if (s >= 0) { en_set_speed(s, 0, 0x40); W(O_AUX + s, 0); }
            } else if (ph == 13) { st = FL_LEAVE; o->timer = 0xFF; }
        }
    } else if (st == FL_LEAVE) en_anim(o, 0x34, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    o->phase = 0x40 | st;
}

/* ---- $1D shelled walker (1D:$A832) / $55 shots / $2F --------------------------
 * Walks at 0.5 px/f (anim $26, shape $89: contact 4, shots bounce) with gravity (probe
 * v$0D: y+16, x -15/0/15) and walls (h$10: x+-16, y -15/0/15): a wall -> anim $36 (shape
 * $91), turning round at the last frame of its phase 0 and resuming at the last frame of
 * phase 1. Closed and |dx| < $50, |dy| < $28: opens (anim $25, shape $C9 shootable, xvel
 * 2.00, life 240), fires 3 shots $55 (anim $9D, shape $87: contact 3) from y - 4 at angles
 * 2 / 4 / 6 (10 / 12 / 14 facing left), row $40 (2.5), then stands 60 frames. Shots $55:
 * tables 0, shots pass, but Power Stone tinks and Water Wave / Star Crash delete them
 * (wiped5 / class5). Life out: the harmless $2F multi-explosion. MM5's sound $3D on opening: none here.
 * RAM: phase = open | turning << 1 | anim frame count << 2; timer = the pause; aux = life. */
enum { SW_SHOT = 0x80, SW_EXPL = 0x81 };
static void walker(Obj *o)
{
    static const int8_t k_x3[3] = {-15, 0, 15};
    if (o->phase == SW_SHOT) { straight_shot(o, 0x55, 3); return; }
    if (o->phase == SW_EXPL) { multi_expl(o, 0); return; }
    if (o->phase == EXPL_SMALL) { small_expl(o); return; }
    int open = o->phase & 1, turn = o->phase >> 1 & 1, cnt = o->phase >> 2 & 31;
    if (!(o->phase & 0x80) && !o->vx) { en_face_player(o); o->vx = o->right ? 0x80 : -0x80; }
    o->cls = (uint8_t)(open && !turn ? 0x10 | 4 : 0x60 | 4);
    o->hitbox = (uint8_t)en_hitbox(30, 36);
    if (en_take_hits(o)) return;
    if (o->aux && !--o->aux) {                            /* A56C: -> $2F */
        o->phase = SW_EXPL; o->timer = 0; o->aux = 0; o->vx = o->vy = 0;
        return;
    }
    int stop = 0;
    if (turn) {
        if (cnt % 7 == 6) {
            if (cnt / 7 == 0) { o->right ^= 1; o->vx = -o->vx; stop = 1; }
            else { turn = 0; cnt = 0; }
        } else stop = 1;
    }
    if (!stop && o->timer) { if (--o->timer) stop = 1; }
    if (!stop) {
        if (en_fall4(o, 16, -16, k_x3, 3) == 1) {
            if (en_walk4(o, 16, k_x3, 3)) { turn = 1; cnt = 0; goto show; }
        }
        if (!open && abs(pdx(o)) < 0x50 && abs(pdy(o)) < 0x28) {
            open = 1; cnt = 0;
            o->aux = 240;
            o->vx = o->right ? 0x200 : -0x200;
            for (int i = 0; i < 3; ++i) {
                int s = spawn_role(o, SW_SHOT, px(o->x), px(o->y) - 4, o->right);
                if (s < 0) break;
                int vx, vy; f470(&vx, &vy, (o->right ? 0 : 8) + 2 + 2 * i, 0x40);
                en_set_speed(s, vx, vy);
                W(O_AUX + s, 0x9D);
            }
            o->timer = 60;
        }
    }
show:
    if (turn) en_anim_hold(o, 0x36, cnt / 7 > 1 ? 1 : cnt / 7);
    else en_anim(o, open ? 0x25 : 0x26, cnt, 1);
    cnt = turn ? cnt + 1 : (cnt + 1) % 28;
    if (cnt > 31) cnt = 31;
    o->phase = open | turn << 1 | cnt << 2;
}

/* ---- $33 catapult (1C:$9DDB, variant 1) / $34 bomb (1C:$9ED0) / $8C ----------
 * As Star's $3E with variant 1: anim $60 (6 phases of 9 frames), throws at the last
 * frame of phase 2, idles at the last frame of phase 5; the child $34 (anim $61, shape
 * $C1: contact 6, shootable, hp 1) from y - 24, yvel 5.AB up, xvel by |dx| (1C:$854D).
 * Bomb: gravity with terrain (probe v$07: y+6, x -5/+5) and walls (h$0E: x+-6, y
 * -5/+5); floor or wall -> the $8C multi-explosion (contact 5, 30 x 28). (The $5E fire
 * is only for the anim-$91 variant, not placed in these stages.) RAM: phase = state |
 * anim phase << 2, timer = tick, aux = base y. */
enum { CP_INIT, CP_IDLE, CP_THROW, CP_BOMB = 0x82, CP_EXPL = 0x83 };
static int lob_vx(const Obj *o)
{
    static const int16_t k[4] = {0x350, 0x235, 0x153, 0x0B5};
    int d = abs(pdx(o)), i = d >= 0x80 ? 0 : d >= 0x50 ? 1 : d >= 0x20 ? 2 : 3;
    return o->right ? k[i] : -k[i];
}
static void cp_bomb(Obj *o)
{
    static const int8_t k_x[2] = {-5, 5}, k_y[2] = {-5, 5};
    if (!o->timer) { o->hp = 1; o->timer = 1; }
    o->cls = 0x10 | 6;
    o->hitbox = (uint8_t)en_hitbox(18, 16);
    if (hits_self(o, 0x34)) return;
    en_anim_hold(o, 0x61, 0);
    if (en_fall4(o, 6, -6, k_x, 2) || en_walk4(o, 6, k_y, 2)) {
        o->phase = CP_EXPL; o->timer = 0; o->aux = 0; o->vx = o->vy = 0;
        return;
    }
    if (px(o->y) >= 0xF0) o->fate = 2;
}
static void catapult(Obj *o)
{
    if (o->phase == CP_BOMB) { cp_bomb(o); return; }
    if (o->phase == CP_EXPL) { multi_expl(o, 5); return; }
    if (o->phase == EXPL_SMALL) { small_expl(o); return; }
    o->cls = 0x10 | 6;                                    /* shape $CC */
    o->hitbox = (uint8_t)en_hitbox(26, 28);
    if (en_take_hits(o)) return;
    int st = o->phase & 3, ap = o->phase >> 2 & 15, d = tick_of(o, 0x60);
    if (st == CP_INIT) { o->aux = px(o->y); st = CP_IDLE; ap = 0; }
    if (st == CP_IDLE) {
        en_face_player(o);
        if (!count_role(o, CP_BOMB, CP_BOMB, o->slot)) { st = CP_THROW; ap = 1; o->timer = 0; }
    } else {
        if (o->timer == d - 1) {
            if (ap == 2) {
                int s = spawn_role(o, CP_BOMB, px(o->x), px(o->y) - 24, o->right);
                if (s >= 0) { en_set_speed(s, lob_vx(o), -0x5AB); W(O_AUX + s, o->slot); W(O_TIMER + s, 0); }
            } else if (ap == 5) st = CP_IDLE;
        }
        if (st == CP_THROW && ++o->timer >= d) { o->timer = 0; ap = (ap + 1) % 6; }
    }
    en_anim_hold(o, 0x60, ap);
    o->phase = st | ap << 2;
}

/* ---- $59 missile heavy (1D:$A9E0) / $62 homing missile (1D:$AABD) --------------
 * Faces the player every frame. The body only touches (shape $A4: contact 8, shots
 * bounce; Gravity Hold hits it); the head, 24 px above (shape $C1: 18 x 16), takes the
 * damage (a hidden child hurting the body's hp). Anim $61 (2 phases) while 2 missiles
 * fly; with fewer, anim $62 (20 phases of 4 frames, shape $25: 38 x 84): last frame of
 * phase 3 -> shape $24, of phase $0F -> a missile $62 (anim $87, shape $C5: contact 4,
 * shootable, hp 1, xvel 1.00 its way) at x -7 / +7, of phase $13 -> anim $61.
 * Missile: explodes when its parent is gone; flies raw; every 10 frames its angle turns
 * one step toward the player (ED5B), speed row $20 (1.0), anim and flips by angle
 * ($AAF3 / $AB03: $88 vertical, $87 horizontal, $64 diagonal).
 * RAM: body phase = anim $62, timer = its frame count; missile phase = $A0 | angle,
 * timer = turn delay, aux = parent slot. */
enum { MH_HEAD = 0x80, MH_MISSILE = 0xA0 };
static void mh_head(Obj *o)
{
    int ps = o->aux;
    if (ps < FIRST_SLOT || ps > LAST_SLOT || R(O_TYPE + ps) != R(O_TYPE + o->slot) || R(O_PHASE + ps) >= 0x80) { o->fate = 2; return; }
    o->hidden = 1;
    o->cls = 0x10 | 8;
    o->hitbox = (uint8_t)en_hitbox(18, 16);
    o->x = en_get_x(ps); o->y = en_get_y(ps) - (24 << 8);
    int hp = (int8_t)R(O_HP + ps);
    if (hits5(o, 0x59, &hp)) W(O_HP + ps, hp);
}
static void mh_missile(Obj *o)
{
    const uint8_t *m = en_mm5();                          /* 1D:$AAF3 flip flags, $AB03 anims by angle */
    if (!m) { o->fate = 2; return; }
    const uint8_t *k_flags = m + 0x1Du * 0x2000u + 0x0AF3u, *k_anim = m + 0x1Du * 0x2000u + 0x0B03u;
    int ps = o->aux;
    if (ps < FIRST_SLOT || ps > LAST_SLOT || R(O_TYPE + ps) != R(O_TYPE + o->slot) || R(O_PHASE + ps) >= 0x80) { o->fate = 5; return; }
    if (!(o->timer & 0x80)) { o->hp = 1; o->timer = 0x80 | 10; }   /* bit 7 set up, bit 6 turned, low: delay */
    o->cls = 0x10 | 4;
    o->hitbox = (uint8_t)en_hitbox(14, 12);
    if (hits_self(o, 0x62)) return;
    int a = o->phase & 15;
    en_move_free(o);
    if (!(--o->timer & 0x0F)) {
        int t = aim16(o), v = ((a + 8 - t) & 15) - 8;     /* ED5B: one step toward him */
        if (v > 0) a = (a - 1) & 15;
        else if (v < 0) a = (a + 1) & 15;
        f470(&o->vx, &o->vy, a, 0x20);
        o->phase = MH_MISSILE | a;
        o->timer = 0xC0 | 10;
    }
    if (o->timer & 0x40) { o->right = (k_flags[a] & 0x20) != 0; o->up = (k_flags[a] & 0x40) != 0; }
    else { o->right = o->vx > 0; o->up = 0; }             /* before its first turn: level, its way */
    en_anim(o, o->timer & 0x40 ? k_anim[a] : 0x87, en_stage_ram()[CR_FRAME], 1);
    if (px(o->y) >= 0xF0) o->fate = 2;
}
static void heavy(Obj *o)
{
    if ((o->phase & 0xF0) == MH_MISSILE) { mh_missile(o); return; }
    if (o->phase == MH_HEAD) { mh_head(o); return; }
    if (o->hp <= 0) { o->fate = 1; return; }               /* killed through its head */
    en_face_player(o);
    int a62 = o->phase & 1;
    o->cls = mm6_weapons_mm5_index() == 7 ? 0x10 | 8 : 0x60 | 8;   /* $AAB0: Gravity Hold hits the body */
    if (en_take_hits(o)) return;
    if (!(o->phase & 0x40)) { o->timer = 0; o->vx = o->vy = 0; }
    if (!count_role(o, MH_HEAD, MH_HEAD, o->slot)) {
        int s = spawn_role(o, MH_HEAD, px(o->x), px(o->y) - 24, o->right);
        if (s >= 0) W(O_AUX + s, o->slot);
    }
    if (a62) {
        int d = tick_of(o, 0x62), t = o->timer, ph = t / d;
        if (t % d == d - 1) {
            if (ph == 3) o->vy = 0;                       /* shape $24 */
            else if (ph == 15) {
                int s = spawn_role(o, MH_MISSILE, px(o->x) + (o->right ? 7 : -7), px(o->y), o->right);
                if (s >= 0) { en_set_speed(s, o->right ? 0x100 : -0x100, 0); W(O_AUX + s, o->slot); W(O_TIMER + s, 0); }
            } else if (ph == 19) { a62 = 0; o->timer = 0xFF; }
        }
        if (a62) en_anim(o, 0x62, t, 0);
    }
    if (!a62) {
        en_anim(o, 0x61, o->timer, 1);
        if (count_role(o, MH_MISSILE, MH_MISSILE | 15, o->slot) < 2) { a62 = 1; o->timer = 0xFF; o->vy = 1; }
    }
    o->hitbox = (uint8_t)(o->vy ? en_hitbox(38, 84) : en_hitbox(38, 36));   /* shape $25 / $24 */
    o->timer = (o->timer + 1) & 0xFF;
    o->phase = 0x40 | a62;
}

/* ---- $41 train parallax controller (05:$A414) ----------------------------------
 * MM5 IRQ mode 4: the top of the screen scrolls by $78, the band from line $41 (IRQ at
 * $40) for 16 lines by $79, then the stage's own scroll; each frame $78 += 3.00 and
 * $79 += 5.00, plus the player's walk speed (1.4C) while Right is held, minus it while
 * Left is. Here: the top part's x = $78 set by the NMI (layer `topx`, as MM5's NMI does),
 * then two splits {$41: x $79}, {$51: the camera}. en_stage_ram CR_A78 / CR_A79 (8.8). It follows the player's x
 * (MM5 does) and stops when the camera leaves its room (6 screens). MM5's train rumble
 * (sounds $33 / $34, and a 1-px shake only where no IRQ mode runs: the interior) is
 * not done: MM6 has no such sounds. */
static void parallax_layer(const uint8_t *r);
void mm6_charge5_parallax_hold(void);
void mm6_charge5_parallax_off(void);
static void parallax(Obj *o)
{
    uint8_t *r = en_stage_ram();
    o->cls = 0; o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    if (!o->aux) o->aux = (uint8_t)(px(o->x) >> 8) + 1;
    int p0 = o->aux - 1, cp = CAM_X >> 8;
    if (cp < p0 - 1 || cp > p0 + 6) { o->fate = 2; r[CR_ON] = 0; return; }
    int x, y; en_player_pos(&x, &y);
    o->x = (int32_t)x << 8;
    if (!r[CR_ON]) { r[CR_ON] = 1; r[CR_A78] = r[CR_A78S] = r[CR_A79] = r[CR_A79S] = 0; }
    int d1 = 0x300, d2 = 0x500, held = R(0x40) & 3;
    if (held & 1) { d1 += 0x14C; d2 += 0x14C; }
    else if (held & 2) { d1 -= 0x14C; d2 -= 0x14C; }
    int a = (r[CR_A78] << 8 | r[CR_A78S]) + d1, b = (r[CR_A79] << 8 | r[CR_A79S]) + d2;
    r[CR_A78] = (uint8_t)(a >> 8); r[CR_A78S] = (uint8_t)a;
    r[CR_A79] = (uint8_t)(b >> 8); r[CR_A79S] = (uint8_t)b;
    parallax_layer(r);
}
/* the drop's frozen frames (mm6_train5.c): the bands stay where they are; the scroll down into
 * the train removes the controller (MM6's transition clears the objects) */
void mm6_charge5_parallax_hold(void) { uint8_t *r = en_stage_ram(); if (r[CR_ON]) parallax_layer(r); }
void mm6_charge5_parallax_off(void) { en_stage_ram()[CR_ON] = 0; }
static void parallax_layer(const uint8_t *r)
{
    Mm6x4Layer l = {0};
    l.screen = -1;
    l.topx = 1; l.top_x = r[CR_A78];
    l.nsplit = 2;
    l.split[0] = (Mm6x4Split){.line = 0x41, .layer = 0, .y = 0x41, .cam = 0, .x = r[CR_A79]};
    l.split[1] = (Mm6x4Split){.line = 0x51, .layer = 0, .y = 0x51, .cam = 1};
    mm6x4_layer(CHARGE, &l);
}

/* ---- $04 train drop trigger (0A:$A676) -------------------------------------------
 * Invisible, harmless. When the player touches it (fixed EF87: shape 0 = |dx| < 16, |dy| <
 * 20; MM5's 13 for a sliding player cannot happen over the gap) and its y >= his: the drop
 * (player state 9, mm6_train5.c) from its x / y; it deletes itself (F2C4). Screens 10 and 25, x 240 y 192: the gap at the end of each
 * train roof. */
void mm6_train5_start(int x, int y);
void mm6_train5_tick(void);
int mm6_train5_frozen(void);
static void drop_trigger(Obj *o)
{
    o->cls = 0; o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    if (!en_player_placed() || (R(O_HP) & 0x80)) return;
    int x, y; en_player_pos(&x, &y);
    if (abs(x - px(o->x)) < 16 && abs(y - px(o->y)) < 20 && px(o->y) >= y) {
        mm6_train5_start(px(o->x), px(o->y));
        o->fate = 2;
    }
}

AiFn mm6_ai5_charge(uint8_t mm5)
{
    switch (mm5) {
    case 0x19: return flier;
    case 0x1D: return walker;
    case 0x33: return catapult;
    case 0x59: return heavy;
    case 0x41: return parallax;
    case 0x04: return drop_trigger;
    default: return NULL;
    }
}

/* once per frame while the stage is in play (stage-wide state: en_stage_ram() bytes 0-14) */
void mm6_tick5_charge(void)
{
    if (!mm6_train5_frozen()) ++en_stage_ram()[CR_FRAME];   /* MM5's fades stop the game */
    mm6_train5_tick();
}
