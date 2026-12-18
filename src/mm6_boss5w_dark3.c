/* [D5b] Dark Man 3 (crossover 70, MM5 stage $0A, screen $1D) on the MM5 castle base (mm6_boss5w.h);
 * MM5_ENDGAME_BOSSES.md 2.3. Placed as the intro shell $B3 (code $6B at (216, 0)): b5w_shell runs MM5's shell
 * (0A:$A2B3, t = 10), then the same object (slot 8) runs the body, MM5 type $93 (09:$A12F, read from the ROM):
 *   $A12F decide: a pause ($0498) running: -1, nothing else. The player paralysed ($54) -> jump. Else face him
 *     (EC16 + EC30); |dx| (EC94) < $40 -> bubbles (sub $4E, $A255 the same frame). Else r = |dx| + $E7 + 1 (the
 *     CMP's carry) -> $E6; r & 3 = 0 -> jump, else walk: xvel 1.00, sub $4D, 15 frames, $A238 the same frame.
 *   $A238 walk: x move with wall probe $1E (EA3F; a wall reverses him, EC4A); after 15 frames the 16-frame pause,
 *     sub $4B, -> decide.
 *   $A255 bubbles: face him every frame; at tick 4 of phase 8 three $95 (shape $06, sub $50, from his centre) in
 *     the 16-way directions aim - 1, aim, aim + 1 at speed set $08 (2.0 px/f); at tick 4 of phase 9: sub $4B and
 *     wait ($A2B5) until no $95 is left, then decide.
 *   $A184 jump: 1C:$8550 with |dx| / 2, Y = 1: yvel 1C:$857E/$8580[1] (7.07 up), xvel 1C:$8582/$858A[4 + class]
 *     (class by |dx| / 2 >= $80 / $50 / $20: 2.65 / 1.77 / 1.06 / 0.56; |dx| / 2 < $80 always: 1.77 / 1.06 /
 *     0.56); sub $4C. $A19C: phase 0 of sub $4C (9 frames): still. Then (MM5 yvel >= 0, rising) the move: tick
 *     held at 0 (phase 1), gravity + floor probe $1C (E7B7), x with probe $1E; landed: phase 2, at tick 8 decide.
 *     Once the yvel turns down: the apex ($A1B2): sub $4F (10 phases x 5), no move, faces him (850B: the move
 *     direction kept); at tick 4 of the even phases 0-8 a $94 (shape $86, sub $51) at x -16 / +16 (EAF5 offsets
 *     $13 / $14 by his facing), aimed 16-way at speed set $10 (4.0); at tick 4 of phase 9: sub $4C phase 1, the
 *     fall goes on.
 *   $95 (09:$A2D4): raw moves; touching the player (F:$EF87, his state < 6) -> 09:$A662: sprite palettes 0-1
 *     colours 2-3 = $20 and $54 = $FF. The player's code (1B:$800C) does not run while $54 != 0, $54 - 1 a frame,
 *     at 0 the palette back (F:$F3BF); being hurt clears it (1B:$82F1); the pause menu is blocked (F:$DE89).
 *     Contact 0. $94 (09:$A2CE): raw moves, contact 4. Water Wave / Star Crash delete both (rows 0x8A5 / 0x8A4).
 * Damage: b5w_row(w, $93) (w=0 file 0x8A3) and the themed row B5W_DM3. Death: $B4 (b5w_boss_death) ->
 * mm6_wily5_boss_down.
 *
 * The paralysis in MM6: as mm6_boss4_bright.c's quake stun (MM4's quake_stun is the same player-side skip): a
 * helper object (role R_STOP) parks the player's coroutine on MM6's idle loop 39:8003 for 255 frames, tests the
 * body / $94 contact itself and lets him go for a frame to be hurt (being hurt ends it); the palette bytes are
 * MM6's sprite palette 0-1 colours 2-3 ($0372 / $0373 / $0376 / $0377), saved in the stage RAM; START's new
 * press ($42 / $43 bit 4) is masked while it runs (MM5's blocked pause).
 *
 * State (RAM only):
 *   body (slot 8): phase = state (1 decide .. 7 fall), timer = frames since the sub-type was set (MM5's anim phase /
 *     tick: t / d, t % d), aux = the pause / the walk count, vx / vy = MM5's xvel / yvel (MM6 signs).
 *   $94 (R_SHOT) / $95 (R_BUBBLE): vx / vy, timer = anim frames. R_STOP: vx / vy = the player's saved
 *     continuation, timer = frames left ($54), aux = the hurt check.
 *   en_stage_ram() bytes 8-11 = the 4 palette bytes, 12 = 1 while saved (stage 70 only). */
#include "mm6_boss5w_d5b.h"
#include "mm6_enemies5_shots.h"
#include "cyc_ring.h"
#include <stdio.h>

enum { T_SHELL = 0xB3, T_DM3 = 0x93, T_SHOT = 0x94, T_BUBBLE = 0x95 };
enum { R_SHOT = 0x80, R_BUBBLE = 0x81, R_STOP = 0x82 };
enum { S_DECIDE = 1, S_WALK, S_BUBBLES, S_BWAIT, S_AIR, S_APEX, S_FALL };
enum { A_STAND = 0x4B, A_JUMP = 0x4C, A_WALK = 0x4D, A_BUBBLES = 0x4E, A_APEX = 0x4F, A_BUBBLE = 0x50, A_SHOT = 0x51 };
enum { SR_PAL = 8, SR_SAVED = 12 };
#define IDLE_BANK 0x39
#define IDLE_HI 0x80
#define IDLE_LO 0x03

int d5b_dm3_kind(int type, En5xAnim *x, int cap)
{
    if (type != T_SHELL) return -1;
    static const uint8_t k_sub[][2] = {{T_DM3, A_STAND}, {T_DM3, A_JUMP}, {T_DM3, A_WALK}, {T_DM3, A_BUBBLES},
                                       {T_DM3, A_APEX}, {T_BUBBLE, A_BUBBLE}, {T_SHOT, A_SHOT},
        {0x03, B5W_PIECE_ANIM}};   /* the death's pieces (b5w_boss_death) */
    int n = 0;
    for (unsigned i = 0; i < sizeof k_sub / sizeof k_sub[0] && n < cap; ++i, ++n) {
        x[n].type = k_sub[i][0]; x[n].sub = k_sub[i][1]; x[n].id = k_sub[i][1];
    }
    return n;
}

static int body_alive(void)
{
    return R(O_TYPE + 8) && en_slot_kind(8) >= 0 && R(O_PHASE + 8) < B5W_PH_SHELL && R(O_HP + 8) != 0xFF;
}

/* ================= the paralysis ================= */
static int player_parked(void) { return R(O_BANK) == IDLE_BANK && R(O_CONT_HI) == IDLE_HI && R(O_CONT_LO) == IDLE_LO; }
static void park(Obj *h)
{
    if (player_parked() || (int8_t)R(O_HP) <= 0) return;
    h->vx = (int16_t)(R(O_CONT_HI) << 8 | R(O_CONT_LO));
    h->vy = (int16_t)(R(O_BANK) << 8);
    W(O_BANK, IDLE_BANK); W(O_CONT_HI, IDLE_HI); W(O_CONT_LO, IDLE_LO);
}
static void unpark(Obj *h)
{
    if (player_parked() && (h->vx || h->vy)) {
        W(O_BANK, (uint8_t)(h->vy >> 8)); W(O_CONT_HI, (uint8_t)(h->vx >> 8)); W(O_CONT_LO, (uint8_t)h->vx);
    }
    h->vx = h->vy = 0;
}
static const uint16_t k_pal[4] = {0x0372, 0x0373, 0x0376, 0x0377};   /* MM5 $0612/$0613/$0616/$0617 */
static void pal_white(void)
{
    uint8_t *m = en_stage_ram();
    if (!m[SR_SAVED]) { for (int i = 0; i < 4; ++i) m[SR_PAL + i] = R(k_pal[i]); m[SR_SAVED] = 1; }
    int ch = 0;
    for (int i = 0; i < 4; ++i) if (R(k_pal[i]) != 0x20) { W(k_pal[i], 0x20); ch = 1; }
    if (ch) W(0x46, 1);
}
static void pal_back(void)                                            /* F:$F3BF */
{
    uint8_t *m = en_stage_ram();
    if (!m[SR_SAVED]) return;
    for (int i = 0; i < 4; ++i) W(k_pal[i], m[SR_PAL + i]);
    m[SR_SAVED] = 0;
    W(0x46, 1);
}
static int touches_attacker(void)              /* the body ($CB) or a $94 ($86): what would hurt him */
{
    if (R(0xA2)) return 0;
    for (int s = 8; s <= LAST_SLOT; ++s) {
        if (R(O_TYPE + s) != R(O_TYPE + 8) || en_slot_kind(s) < 0) continue;
        Obj t; t.x = en_get_x(s); t.y = en_get_y(s);
        if (s == 8 && (R(O_CLASS + 8) & 0x0F) && d5b_touches(&t, 0xCB)) return 1;
        if (s != 8 && R(O_PHASE + s) == R_SHOT && d5b_touches(&t, 0x86)) return 1;
    }
    return 0;
}
static void stop_end(Obj *h, int restore)
{
    if (restore) unpark(h); else h->vx = h->vy = 0;
    pal_back();
    h->fate = 2;
    D5B_TR("[dm3] frame %u paralysis ends (%s)\n", (unsigned)cyc_ring_frame, restore ? "time" : "hurt");
}
static void stopper(Obj *h)
{
    h->cls = 0; h->hidden = 1;
    W(O_INBOX + h->slot, 0);
    if (!body_alive() || (int8_t)R(O_HP) <= 0) { stop_end(h, 1); return; }
    if (!(h->aux & 0x100) && h->phase == R_STOP && h->vx == 0 && h->vy == 0 && !player_parked()) park(h);
    if (h->aux) {                                                      /* let go last frame to be hit */
        int hurt = (int8_t)R(O_HP) < h->aux - 1;
        h->aux = 0;
        if (hurt) { stop_end(h, 0); return; }                         /* 1B:$82F1: hurt clears $54 */
        park(h);
    }
    if (!h->timer) { stop_end(h, 1); return; }
    --h->timer;
    pal_white();
    W(0x42, R(0x42) & ~0x10); W(0x43, R(0x43) & ~0x10);              /* F:$DE89: no pause */
    if (player_parked() && R(0xA2)) W(0xA2, R(0xA2) - 1);
    if (player_parked() && touches_attacker()) { h->aux = R(O_HP) + 1; unpark(h); }
}
static int stopper_slot(void)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != 8 && R(O_TYPE + s) == R(O_TYPE + 8) && en_slot_kind(s) >= 0 && R(O_PHASE + s) == R_STOP) return s;
    return -1;
}
static void paralyse(const Obj *b)                                    /* 09:$A662 + sty $54 ($FF) */
{
    int s = stopper_slot();
    if (s >= 0) { W(O_TIMER + s, 0xFF); return; }
    s = en_spawn(b->stage, b->kd->type, px(b->x), px(b->y), 0);
    if (s < 0) return;
    W(O_PHASE + s, R_STOP); W(O_TIMER + s, 0xFF); W(O_AUX + s, 0);
    en_set_speed(s, 0, 0);
    pal_white();
    D5B_TR("[dm3] frame %u player paralysed (slot %d)\n", (unsigned)cyc_ring_frame, s);
}
static void release_all(void)                                         /* before the base's death clears the slots */
{
    int s = stopper_slot();
    if (s < 0) return;
    if (player_parked() && (R(O_VX + s) || R(O_VXSUB + s) || R(O_VY + s))) {
        W(O_BANK, R(O_VY + s)); W(O_CONT_HI, R(O_VX + s)); W(O_CONT_LO, R(O_VXSUB + s));
    }
    pal_back();
}

/* ================= children ================= */
static void shot(Obj *o)                                              /* $94 09:$A2CE */
{
    if (!body_alive() || wiped5(o, T_SHOT)) { o->fate = 2; return; }
    class5(o, T_SHOT, b5w_contact(T_SHOT));
    d5b_set_box(o, 0x86);
    en_anim(o, A_SHOT, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);
    if (d5b_offscreen(o)) o->fate = 2;
}
static void bubble(Obj *o)                                            /* $95 09:$A2D4 */
{
    if (!body_alive() || wiped5(o, T_BUBBLE) || o->aux) { o->fate = 2; return; }   /* [G1] aux: left last frame */
    class5(o, T_BUBBLE, 0);
    o->cls = 0;                                                       /* contact 0: it only paralyses */
    W(O_INBOX + o->slot, 0);
    d5b_set_box(o, 0x06);
    en_anim(o, A_BUBBLE, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);
    /* [G1] MM5's DFC3 deletes it at the frame's end, after the body's $A2B5 "while a $95 exists" ran;
     * MM6 runs this slot first: kept (hidden, no contact) one more frame */
    if (d5b_offscreen(o)) { o->aux = 1; o->hidden = 1; W(O_INBOX + o->slot, 0); return; }
    if ((int8_t)R(O_HP) > 0 && d5b_touches(o, 0x06)) paralyse(o);
}
static void fire_shot(Obj *o)                                         /* $A1C7 */
{
    int d = d5b_aim16(o), i = o->right ? 0x14 : 0x13;
    int s = en_spawn(o->stage, o->kd->type, px(o->x) + d5b_off_x(i), px(o->y) + d5b_off_y(i), o->right);
    if (s < 0) return;
    W(O_PHASE + s, R_SHOT); W(O_TIMER + s, 0); W(O_AUX + s, 0);
    int vx, vy; d5b_dir_speed(d, 0x10, &vx, &vy);
    en_set_speed(s, vx, vy);
    if (s > o->slot) en_run_now(s);                                   /* [G1] MM5 runs it the frame it spawns */
    D5B_TR("[dm3] frame %u $94 dir %d\n", (unsigned)cyc_ring_frame, d);
}
static void fire_bubbles(Obj *o)                                      /* $A26C */
{
    int d0 = d5b_aim16(o) - 1;
    for (int k = 0; k < 3; ++k) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), o->right);
        if (s < 0) return;
        W(O_PHASE + s, R_BUBBLE); W(O_TIMER + s, 0); W(O_AUX + s, 0);
        int vx, vy; d5b_dir_speed((d0 + k) & 15, 0x08, &vx, &vy);
        en_set_speed(s, vx, vy);
        if (s > o->slot) en_run_now(s);                               /* [G1] MM5 runs it the frame it spawns */
    }
    D5B_TR("[dm3] frame %u bubbles, dir %d..%d\n", (unsigned)cyc_ring_frame, (d0) & 15, (d0 + 2) & 15);
}

/* ================= the body ================= */
static int sub_of(const Obj *o)
{
    switch (o->phase) {
    case S_WALK: return A_WALK;
    case S_BUBBLES: return A_BUBBLES;
    case S_AIR: case S_FALL: return A_JUMP;
    case S_APEX: return A_APEX;
    default: return A_STAND;
    }
}
static void set_sub(Obj *o, int st) { o->phase = st; o->timer = 0; }
static void jump(Obj *o)                                              /* $A184 */
{
    int a = d5b_dx_abs(o) >> 1, y = 1;
    o->vy = -(int)(b5w_rd(0x1C, 0x8580u + (unsigned)y) << 8 | b5w_rd(0x1C, 0x857Eu + (unsigned)y));
    int i = y * 4 + (a >= 0x80 ? 0 : a >= 0x50 ? 1 : a >= 0x20 ? 2 : 3);
    int xv = b5w_rd(0x1C, 0x858Au + (unsigned)i) << 8 | b5w_rd(0x1C, 0x8582u + (unsigned)i);
    o->vx = o->vx < 0 ? -xv : o->vx > 0 ? xv : o->right ? xv : -xv;   /* $0420: the direction last set */
    set_sub(o, S_AIR);
    D5B_TR("[dm3] frame %u jump: |dx|/2 %d, xvel $%03X\n", (unsigned)cyc_ring_frame, a, xv);
}
static void decide(Obj *o)                                            /* $A12F */
{
    if (o->aux) { --o->aux; return; }
    if (stopper_slot() >= 0) { jump(o); return; }
    en_face_player(o);                                                /* EC16 (direction) + EC30 (facing) */
    o->vx = o->right ? 1 : -1;
    int dx = d5b_dx_abs(o);
    if (dx < 0x40) { set_sub(o, S_BUBBLES); return; }
    int r = (dx + en_rng4(3) + 1) & 0xFF;                             /* ADC $E7, carry set */
    W(EN_RNG4_E6, (uint8_t)r);
    if (!(r & 3)) { jump(o); return; }
    o->vx = o->right ? 0x100 : -0x100;
    set_sub(o, S_WALK); o->aux = 15;
}
static void body(Obj *o)
{
    static const int8_t k0[1] = {0};
    if (b5w_moved_now(o)) return;
    if (b5w_dying(o)) return;
    int r = b5w_hits(o, T_DM3, B5W_DM3, 1);
    if (r == B5W_KILLED) {
        D5B_TR("[dm3] frame %u killed\n", (unsigned)cyc_ring_frame);
        release_all();
        b5w_boss_death(o);
        return;
    }
    if (o->phase < S_DECIDE || o->phase > S_FALL) { o->phase = S_DECIDE; o->timer = 0; o->aux = 0; }
    int again = 1;
    for (int n = 0; again && n < 3; ++n) {                            /* MM5's "jmp" into the next PC the same frame */
        again = 0;
        int sub = sub_of(o), d = d5b_dur(o, sub), t = o->timer, ph = t / d, tick = t % d;
        switch (o->phase) {
        case S_DECIDE: {
            int st0 = o->phase;
            decide(o);
            again = o->phase != st0 && o->phase != S_AIR;             /* bubbles / walk run the same frame */
            break;
        }
        case S_WALK: {                                                /* $A238 */
            int vx0 = o->vx;
            if (en_walk4(o, 12, k0, 1)) { o->vx = -vx0; o->right = !o->right; }   /* EC4A */
            if (--o->aux <= 0) { o->aux = 16; set_sub(o, S_DECIDE); }
            break;
        }
        case S_BUBBLES:                                               /* $A255 */
            en_face_player(o);
            if (tick != 4) break;
            if (ph == 9) { set_sub(o, S_BWAIT); again = 1; break; }
            if (ph == 8) fire_bubbles(o);
            break;
        case S_BWAIT:                                                 /* $A2B5 */
            if (!d5b_count(o, R_BUBBLE)) { o->phase = S_DECIDE; o->aux = 0; }
            break;
        case S_AIR:                                                   /* $A19C */
            if (ph == 0) break;                                       /* the crouch */
            if (o->vy > 0) { set_sub(o, S_APEX); again = 1; break; } /* MM5 yvel < 0: the apex */
            /* fall through: $A211 */
        case S_FALL:                                                  /* $A211 */
            if (ph == 2) { if (tick == 8) { o->phase = S_DECIDE; o->aux = 0; o->timer = 0; } break; }
            o->timer = d;                                             /* tick held at 0 (phase 1) */
            int32_t ysub = (o->y + o->vy) & 0xFF;                     /* [G1] MM5's floor snap keeps the y sub */
            if (en_fall4(o, 16, -16, k0, 1) == 1) { o->y = (o->y & ~0xFF) | ysub; o->timer = 2 * d; o->vy = 0; break; }
            en_walk4(o, 12, k0, 1);
            break;
        case S_APEX: {                                                /* $A1B2 */
            int r0 = o->vx;
            en_face_player(o);                                        /* 850B: the move direction kept */
            o->vx = r0;
            if (tick != 4) break;
            if (ph == 9) { o->phase = S_FALL; o->timer = d5b_dur(o, A_JUMP) - 1; again = 1; break; }  /* sub $4C phase 1, PC $A211 */
                                                                      /* [G1] the same frame (MM5 moves at once) */
            if (!(ph & 1)) fire_shot(o);
            break;
        }
        default:
            o->phase = S_DECIDE;
        }
    }
    int sub = sub_of(o);
    if (o->phase == S_DECIDE && o->aux) sub = A_STAND;
    en_anim(o, sub, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    o->cls = 0x10 | (b5w_contact(T_DM3) & 0x0F);                      /* shape $CB: shootable */
    d5b_set_box(o, 0xCB);
}

void d5b_dm3_shell(Obj *o)
{
    if (b5w_dying(o)) return;
    if (o->slot != 8) {
        if (o->phase == R_SHOT) { shot(o); return; }
        if (o->phase == R_BUBBLE) { bubble(o); return; }
        if (o->phase == R_STOP) { stopper(o); return; }
    }
    b5w_shell(o, body);
}
