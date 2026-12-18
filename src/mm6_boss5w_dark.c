/* [D5a] Dark Man 1 (crossover 68, MM5 stage $08) and Dark Man 2 (69, stage $09) on the MM5 castle base
 * (mm6_boss5w.h); MM5_ENDGAME_BOSSES.md 2.0-2.2. Both are placed as the intro shell $B3 (codes $6C / $6A at
 * (216, 0) of screens $16 / $17): b5w_shell runs MM5's shell, then the same object (slot 8) runs the body.
 * One kind ($B3 on that stage) holds every anim: the shell's sub, the body's, the children's.
 * The shell on 70 / 71 (Dark Man 3 / 4) is D5b's, on 74 (Wily 3's refights) H5's: forwarded.
 *
 * Dark Man 1 = MM5 type $96 (09:$A2EB), read from the ROM (bank $09):
 *   $A2EB init: last hp $04B0 = 28, shot timer $0480 = 60; falls into the walk.
 *   $A2FF walk: a turn pause $0468 running: -1, and (not at 0) only "last hp = hp"; at 0 face the player
 *     (EC16 + EC30), sub $53. Shot timer -1: at 0 a straight shot ($0498 = 0) -> $A364. Else hp != last hp
 *     (a hit): hp < 18 -> xvel hi = 1 (the hp < 8 branch at $A32E falls through to the same store: 1.50 too),
 *     an aimed shot ($0498 = $FF) -> $A364. Else EA65 (raw x move at xvel, the spawn code's 0.50), EC16 (dir
 *     only); a changed dir -> pause 30 (sub $52, the old flip kept until the pause ends). Last hp = hp.
 *   $A364 shoot: face (EC16 + EC30), sub $54 (once); at anim tick 4: a $97 (shape $87, dir = his, spawn offset
 *     $40 / $41: x -24 / +24, y 0; sub $51), xvel 3.00 in his dir; aimed: F470 speed set $10 toward ECC2's
 *     16-way direction from him. Then $A3D1 (tick 0).
 *   $A3D1 wait: while a $97 exists: nothing (hits are not answered). Then face, shot timer 60, sub $53, walk,
 *     last hp = hp.
 *   $97 (09:$A2CE): raw x + y moves (EA65 / EA86), gone off screen; contact 4, not shootable; row 0x8A7:
 *     Water Wave / Star Crash $80 delete it, Power Stone 1 (tink), else 0 (pass): class5 / wiped5.
 * Dark Man 2 = MM5 type $91 (09:$A05C):
 *   init: two $92 (09:$A000 with $0D = $57): shape $A0, sub $46, flags | 8, dir 2 at offset $59 (x +16) and dir 1
 *     at $58 (x -16), y = his y, $0468 = 64, $0480 = his slot, xvel 0.50; then the main loop the same frame.
 *   $A06D main: $0480 = x. Stop timer $0468 running: -1, and (not at 0) nothing more; at 0 sub = the saved one
 *     ($04B0), face (EC16 + EC30). Speed step: index $0498, thresholds 09:$A0E1 (26 23 20 17 14, 0 end), subs
 *     09:$A0E7: when hp <= the threshold, sub = the table's (written directly: anim phase + 1 & 3, tick 0),
 *     xvel + 0.25, index + 1. EA65 (raw x move), EC16 (dir only): a changed dir -> $04B0 = sub, stop 120, sub $41.
 *   $92 (09:$A0ED): 8541 (raw x move at 0.50, flags kept); $0468 - 1, at 0: 64, dir ^= 3 (852F). Deleted if the
 *     parent ($0480) is no longer $91; else x += the parent's x - its $0480 (its x when its frame began).
 *     Contact 5, shape $A0 (not shootable): only the buster bounces, every other weapon passes (b5w_barrier_class).
 * Damage rows read at run time (b5w_row: $96 w=0 file 0x8A6, $91 0x8A1); themed picks B5W_DM1 / B5W_DM2.
 * Death: $B4 (b5w_boss_death) -> mm6_wily5_boss_down.
 *
 * State (object fields only):
 *   DM1 body: phase 1 walk / 2 shoot / 3 wait (0 = init); timer = frames since the sub-type was set (MM5's
 *     anim phase / tick); aux = shot timer; vy = pause (bits 0-7) | last hp (bits 8-12, MM5 hp) | aimed (bit 13);
 *     vx = MM5's xvel (8.8, unsigned: the dir is o->right).
 *   DM2 body: phase 1 + the anim frame count since the sub was set (0 = init); timer = stop timer; aux = speed
 *     index; vy = his x (px, 16 bits) when his frame began (MM5's $0480, the pieces read it); vx = xvel.
 *   DM1 shot (phase $80): vx / vy its speed. DM2 piece (phase $81): timer = reversal timer, aux = anim frames. */
#include "mm6_boss5w.h"
#include "mm6_enemies5x.h"
#include "mm6_enemies5_shots.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>

#define K_DM1 (MM6X_DARK5_FIRST + 0)
#define K_DM2 (MM6X_DARK5_FIRST + 1)
enum { T_SHELL = 0xB3, T_DM1 = 0x96, T_SHOT1 = 0x97, T_DM2 = 0x91, T_PIECE = 0x92 };
enum { R_SHOT = 0x80, R_PIECE = 0x81 };
#define TR(...) do { if (b5w_tracing()) fprintf(stderr, __VA_ARGS__); } while (0)

/* ---- kinds (mm6_enemies5x.h) ---- */
int en5x_d5a_kind(int k, int type, En5xAnim *x, int cap)
{
    if (type != T_SHELL || (k != K_DM1 && k != K_DM2)) return -1;
    static const uint8_t dm1[] = {0x51, 0x52, 0x53, 0x54}, dm2[] = {0x41, 0x42, 0x43, 0x44, 0x45, 0x46};
    const uint8_t *s = k == K_DM1 ? dm1 : dm2;
    int n = k == K_DM1 ? (int)sizeof dm1 : (int)sizeof dm2;
    int body = k == K_DM1 ? T_DM1 : T_DM2;
    int m = 0;
    for (int i = 0; i < n && m < cap; ++i, ++m) { x[m].type = (uint8_t)body; x[m].sub = s[i]; x[m].id = s[i]; }
    if (m < cap) { x[m].type = 0x03; x[m].sub = B5W_PIECE_ANIM; x[m].id = B5W_PIECE_ANIM; ++m; }   /* the death's pieces */
    return m;
}

/* ---- MM5 fixed-bank helpers (as mm6_boss5_crystal.c) ---- */
static uint8_t fx5(unsigned a) { return b5w_rd(0x1F, a); }
static uint8_t b09(unsigned a) { return b5w_rd(0x09, a); }
static int mag(int i) { return fx5(0xF4EE + i) << 8 | fx5(0xF49E + i); }   /* fixed $F49E/$F4EE */
static void dir_speed(int d, int *vx, int *vy)                              /* F470, speed set $10 */
{
    int b = fx5(0xED4B + (d & 15));
    int mx = mag((d & 7) | 0x10), my = mag(((d & 7) ^ 4) | 0x10);
    *vx = b & 1 ? mx : b & 2 ? -mx : 0;
    *vy = b & 4 ? my : b & 8 ? -my : 0;
}
static int aim16(const Obj *o)                                              /* ECC2 */
{
    int x, y; en_player_pos(&x, &y);
    int Y = 0, dy = y - px(o->y), dx = x - px(o->x);
    int s0 = abs(dy), s1 = abs(dx);
    if (dy < 0) Y = 4;
    if (dx < 0) Y += 2;
    if (s1 < s0) { int t = s0; s0 = s1; s1 = t; ++Y; }
    int q = 0, a = s1 >> 2;
    if (a < s0) { q = 1; if ((a << 1) < s0) q = 2; }
    return fx5(0xED2B + Y * 4 + q) & 15;
}
static int player_right_of(const Obj *o) { int x, y; en_player_pos(&x, &y); return x >= px(o->x); }   /* EC16 */
static void move_x(Obj *o) { o->x += o->right ? o->vx : -o->vx; }      /* EA65: raw x move, no terrain */
static int body_alive(const Obj *o)
{
    uint8_t p = R(O_PHASE + 8);
    return R(O_TYPE + 8) == R(O_TYPE + o->slot) && p < B5W_PH_SHELL && R(O_HP + 8) != 0xFF;
}
static void set_box(Obj *o, int shape)
{
    int w, h; b5w_shape_box(shape, &w, &h);
    o->hitbox = (uint8_t)en_hitbox(w, h);
}
static int count_role(const Obj *o, int role)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == role) ++n;
    return n;
}

/* ================= Dark Man 1 ================= */
#define D1_PAUSE(o) ((o)->vy & 0xFF)
#define D1_LAST(o) (((o)->vy >> 8) & 0x1F)
#define D1_AIMED(o) (((o)->vy >> 13) & 1)
static void d1_pack(Obj *o, int pause, int last, int aimed) { o->vy = (pause & 0xFF) | (last & 0x1F) << 8 | (aimed & 1) << 13; }
enum { D1_INIT = 0, D1_WALK = 1, D1_SHOOT = 2, D1_WAIT = 3 };
static void d1_sub(Obj *o, int sub) { (void)sub; o->timer = 0; }   /* EA98: phase / tick 0 (the sub is the state's) */
static void d1_shot(Obj *o)                                        /* $97 */
{
    if (!body_alive(o)) { o->fate = 2; return; }
    if (o->timer) { o->fate = 2; return; }                        /* [G1] left last frame (see below) */
    if (wiped5(o, T_SHOT1)) { o->fate = 2; return; }
    class5(o, T_SHOT1, b5w_contact(T_SHOT1));
    o->hitbox = (uint8_t)en_hitbox(4, 4);                         /* shape $87 */
    en_anim(o, 0x51, o->aux, 1);
    o->aux = (o->aux + 1) & 0xFF;
    en_move_free(o);
    /* [G1] MM5's DFC3: off its screen (no margin), deleted at the frame's end, after the body ran. MM6
     * runs the slots downwards (this one before the body's): kept, hidden, one more frame so the body's
     * $A3D1 "while a $97 exists" still sees it this frame */
    int sx = px(o->x) - (R(0x57) << 8 | R(0x56)), y = px(o->y);
    if (sx < 0 || sx > 255 || y < 0 || y > 239) { o->timer = 1; o->hidden = 1; o->cls = 0; }
}
static void d1_fire(Obj *o)                                        /* $A37E at tick 4 */
{
    int aimed = D1_AIMED(o);
    int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 24 : -24), px(o->y), o->right);
    if (s < 0) return;
    W(O_PHASE + s, R_SHOT); W(O_TIMER + s, 0); W(O_AUX + s, 0);
    int vx = o->right ? 0x300 : -0x300, vy = 0;
    if (aimed) dir_speed(aim16(o), &vx, &vy);
    en_set_speed(s, vx, vy);
    TR("[dm1] frame %u %s shot (slot %d) v %d,%d\n", (unsigned)cyc_ring_frame, aimed ? "aimed" : "straight", s, vx, vy);
    if (s > o->slot) en_run_now(s);                               /* [G1] MM5 runs a new object the frame it spawns (higher slot) */
}
static void d1_shoot_start(Obj *o, int aimed)                     /* $A364 entry */
{
    en_face_player(o);
    o->phase = D1_SHOOT;
    d1_sub(o, 0x54);
    d1_pack(o, 0, D1_LAST(o), aimed);
}
static void d1_body(Obj *o)
{
    if (b5w_moved_now(o)) return;
    if (b5w_dying(o)) return;
    int r = b5w_hits(o, T_DM1, B5W_DM1, 1);
    if (r == B5W_KILLED) { TR("[dm1] frame %u killed\n", (unsigned)cyc_ring_frame); b5w_boss_death(o); return; }
    int hp5 = o->hp + 1;                                           /* MM5's hp */
    switch (o->phase) {
    case D1_INIT:                                                  /* $A2EB */
        o->aux = 60; d1_pack(o, 0, 28, 0);
        o->phase = D1_WALK; o->timer = 0;
        /* fall through: $A2FF the same frame */
    case D1_WALK: {
        int pause = D1_PAUSE(o);
        if (pause) {
            if (--pause) { d1_pack(o, pause, hp5, 0); break; }
            en_face_player(o);
            d1_pack(o, 0, D1_LAST(o), 0);
            d1_sub(o, 0x53);
        }
        if (--o->aux <= 0) { o->aux = 0; d1_shoot_start(o, 0); goto shoot; }
        if (hp5 != D1_LAST(o)) {                                   /* a hit: the counter-shot */
            if (hp5 < 18) o->vx = 0x100 | (o->vx & 0xFF);
            TR("[dm1] frame %u hit (hp %d): counter-shot, xvel $%03X\n", (unsigned)cyc_ring_frame, hp5, o->vx);
            d1_shoot_start(o, 1);
            goto shoot;
        }
        move_x(o);
        if (player_right_of(o) != o->right) {                     /* EC16 changed dir: the turn (flip kept) */
            d1_pack(o, 30, hp5, 0);
            d1_sub(o, 0x52);
            break;
        }
        d1_pack(o, 0, hp5, 0);
        break;
    }
    case D1_SHOOT:
    shoot:
        en_face_player(o);                                         /* EC16 + EC30 every frame */
        if (o->timer % 9 == 4) {                                   /* sub $54: 1 phase x 9; tick 4 */
            d1_fire(o);
            o->phase = D1_WAIT; o->timer = 0;
            goto wait;
        }
        break;
    case D1_WAIT:
    wait:
        if (count_role(o, R_SHOT)) break;
        en_face_player(o);
        o->aux = 60; o->phase = D1_WALK;
        d1_sub(o, 0x53);
        d1_pack(o, 0, hp5, 0);
        break;
    default:
        o->phase = D1_WALK;
    }
    /* anim (shown after the AI, as MM5's engine; timer = frames since the sub was set) */
    int sub = o->phase == D1_WALK ? (D1_PAUSE(o) ? 0x52 : 0x53) : 0x54;
    if (o->phase == D1_WALK && D1_PAUSE(o)) {                      /* the old flip until the pause ends */
        int r0 = o->right; en_anim(o, sub, o->timer, 1); o->right = r0;
    } else en_anim(o, sub, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    o->cls = 0x10 | 5;                                             /* shape $CB: shootable, contact 5 */
    set_box(o, 0xCB);
}

/* ================= Dark Man 2 ================= */
static int d2_sub_now(const Obj *o)                                /* the walk sub of speed index aux */
{
    return o->aux ? b09(0xA0E7u + (unsigned)(o->aux - 1)) : 0x42;
}
static int d2_dur(int sub) { return sub == 0x42 ? 13 : sub == 0x43 ? 10 : sub == 0x44 ? 7 : 4; }
static void add_x(int s, int d)                                    /* [G1] slot s's x += d (1/256 px) */
{
    int32_t x = (int32_t)(R(O_XPAGE + s) << 16 | R(O_X + s) << 8 | R(O_XSUB + s)) + d;
    W(O_XPAGE + s, x >> 16); W(O_X + s, x >> 8); W(O_XSUB + s, x);
}
static void d2_spawn_pieces(Obj *o)                                /* 09:$A000 with $0D = $57 */
{
    for (int e = 1; e >= 0; --e) {
        int dir = e + 1;                                           /* 2 left, then 1 right */
        int idx = 0x57 + dir;
        int dx = (int8_t)fx5(0xEB62u + (unsigned)idx);            /* EAF5's x offset (fixed $EB62) */
        int s = en_spawn(o->stage, o->kd->type, px(o->x) + dx, px(o->y), dir == 1);
        if (s < 0) continue;
        W(O_PHASE + s, R_PIECE); W(O_TIMER + s, 0x40); W(O_AUX + s, 0);
        en_set_speed(s, 0, 0);                                     /* (y = his y: d2_piece) */
        en_run_now(s);                                             /* [G1] MM5 runs it this frame (a higher slot); */
    }                                                              /* the carry: d2_carry after his move */
}
static void d2_carry(const Obj *o, int d)                          /* [G1] the pieces' $A0ED carry: his x - $0480 */
{
    if (!d) return;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == R_PIECE) add_x(s, d * 256);
}
static void d2_piece(Obj *o)                                       /* 09:$A0ED */
{
    if (!body_alive(o)) { o->fate = 2; return; }                  /* the parent is no longer $91 */
    W(O_INBOX + o->slot, 0);
    o->x += o->right ? 0x80 : -0x80;                               /* 8541: 0.50 */
    if (--o->timer <= 0) { o->timer = 0x40; o->right = !o->right; }   /* 852F: dir ^= 3 */
    /* [G1] the carry (his x - $0480) is added by d2_carry when he moves: MM6 runs this slot before his */
    o->y = en_get_y(8);
    en_anim(o, 0x46, o->aux, 1);
    o->aux = (o->aux + 1) & 0xFF;
    b5w_barrier_class(o, b5w_contact(T_PIECE));
    set_box(o, 0xA0);
}
static void d2_body(Obj *o)
{
    if (b5w_moved_now(o)) return;
    if (b5w_dying(o)) return;
    int r = b5w_hits(o, T_DM2, B5W_DM2, 1);
    if (r == B5W_KILLED) { TR("[dm2] frame %u killed\n", (unsigned)cyc_ring_frame); b5w_boss_death(o); return; }
    int hp5 = o->hp + 1;
    int t = o->phase ? o->phase - 1 : 0;                           /* anim frames since the sub was set */
    if (!o->phase) {                                               /* $A05C */
        d2_spawn_pieces(o);
        o->timer = 0; o->aux = 0; t = 0;
        TR("[dm2] frame %u init: pieces, xvel $%03X\n", (unsigned)cyc_ring_frame, o->vx);
    }
    o->vy = px(o->x) & 0xFFFF;                                     /* $0480 = x */
    int stopped = 0;
    if (o->timer) {
        if (--o->timer) stopped = 1;
        else { t = 0; en_face_player(o); }                         /* sub = $04B0, EC16 + EC30 */
    }
    if (!stopped) {
        int thr = b09(0xA0E1u + (unsigned)o->aux);
        if (thr && thr >= hp5) {                                   /* a speed step */
            int ph = (t / d2_dur(d2_sub_now(o)) + 1) & 3;
            ++o->aux;
            t = ph * d2_dur(d2_sub_now(o));
            o->vx += 0x40;
            TR("[dm2] frame %u hp %d: step %d, sub $%02X, xvel $%03X\n", (unsigned)cyc_ring_frame, hp5, o->aux, d2_sub_now(o), o->vx);
        }
        move_x(o);
        d2_carry(o, (px(o->x) - o->vy) & 0xFFFF ? (int16_t)((px(o->x) - o->vy) & 0xFFFF) : 0);   /* [G1] */
        if (player_right_of(o) != o->right) {                     /* EC16: stop 120, sub $41 (flip kept) */
            o->timer = 120; t = 0; stopped = 1;
        }
    }
    int sub = stopped ? 0x41 : d2_sub_now(o);
    if (!stopped) t %= 4 * d2_dur(sub);
    en_anim(o, sub, t, 1);
    o->phase = 1 + (stopped ? 0 : (t + 1) % (4 * d2_dur(sub)));
    o->cls = 0x10 | 5;                                             /* shape $D2: shootable, contact 5 */
    set_box(o, 0xD2);
}

/* ================= the shell, dispatch ================= */
static void shell_ai(Obj *o)
{
    int k = o->stage;
    if (k == MM6X_DARK5_FIRST + 2 || k == MM6X_DARK5_FIRST + 3) {   /* [D5b] Dark Man 3 / 4 */
        AiFn f = b5w_d5b_ai(T_SHELL);
        if (f) f(o);
        return;
    }
    if (k == MM6X_WILY5X_FIRST + 2) {                              /* [H5] Wily 3's refight shells */
        AiFn f = b5w_h5_ai(T_SHELL);
        if (f) f(o);
        return;
    }
    if (k != K_DM1 && k != K_DM2) { o->fate = 2; return; }
    if (b5w_dying(o)) return;
    if (o->slot != 8 && o->phase == R_SHOT) { d1_shot(o); return; }
    if (o->slot != 8 && o->phase == R_PIECE) { d2_piece(o); return; }
    b5w_shell(o, k == K_DM1 ? d1_body : d2_body);
}
AiFn b5w_d5a_ai(uint8_t type) { return type == T_SHELL ? shell_ai : NULL; }
