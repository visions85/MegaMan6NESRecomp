/* [D5b] Dark Man 4's room (crossover 71, MM5 stage $0B, screen 3): the fake Proto Man scene, Dark Man 4 and the
 * aftermath; MM5_ENDGAME_BOSSES.md 2.4. One placement, MM5 type $A2 (code $5E at (212, 180), bank $03 $A000), is
 * this file's kind: it holds every anim of the scene and the fight (one kind, children told apart by phase).
 *
 * MM5 (read from the ROM, bank $03 unless said):
 *   $A000 retry ($69 = 4, the scene seen this visit): the object becomes the intro shell $B3 with t = 11
 *     (0A:$A2B3: drop to 0A:$A3B4[11], bar, morph to 0A:$A3D8[11] = $98, sub $A3CC[11] = $47, shape $A3E4[11] = $CC,
 *     hp 28): here the same steps in this file (b5w_shell would show the code's sub $9E, Proto Man).
 *   $A01C scene start (player state 0): $69 = 4, player faces right, saved hp = $B0, player state $11 (walks
 *     right to x $84, then $12), sound $2F. $A05A at player x $84: 60 f, sub $A0. $A076 sub $A1, walks left
 *     (only on anim phase 0 frames, the spawn code's xvel) to x $AC, sub $A0, 28 f. $A0B2 a $A3 (sub $A6) at x $A4,
 *     4.00 left; 40 f. $A0F0 walks left to $A4, sub $A0. $A126 sound $30; 60 f; $A137 sub $9F; 225 f. $A157 the real
 *     Proto Man $A4 (sub $A2) at (36, 0) facing right. $A192 when he has landed (sub $A4): sub $A1, walks right
 *     (facing left) to x $D4, sub $A0, 30 f, a $A3 (sub $A6) at x $C4, 4.00 x / 1.52 y up-left. $A216: sub $9E.
 *   $A26C $A3: raw moves. Sub $A6 (the fake's): touching the player -> gone, sound $1C, player hp $B0 = $81 (1).
 *     Sub $A5 (the real's): at x >= $D0 the fake goes (sub 0) and runs $A22E, the reveal: 20 f, then 4 steps of 8 f
 *     (sub / y from $A260 / $A268, idx 3..0: Proto Man $9E y $B4 / Dark Man 4 $47 y $B0), then type $98 (shape 0).
 *   $A2DF $A4: falls (E968) to y $84, sub $A4; $A300 60 f once the fake is at x $D4: sub $A3, a $A3 sub $A5 at x
 *     $2C (4.00 x / 1.31 y down-right), hops (yvel 5.18); lands at $84 ($A35F): sub $A4; $A390 once the fake is
 *     $98: hops right (1.13 x, 2.83 y) to y $94, drops a $6D (sub $63) at y $98, 30 f, sub $A2, rises (E9E1 /
 *     E94A) off the top: player state $13.
 *   Player state $13 (1B:$88CA): hops to x $40, takes the item, faces right, hp +1 every 4th frame (sound $26) up to
 *     the saved hp; then 1B:$8919 every 4th frame one of 10 records 1B:$8F7F + 6 i (i 9..0): sound $2B, an
 *     explosion at (x = [5], y = [4]) and metatile [3] written at that cell (the left ledge opens); then state 0.
 *     F:$D474 writes the same cells again when the stage loads with $69 = 4 (a retry).
 *   Dark Man 4 $98 (09:$A405): own intro (hp != 28): player state 0 and y >= $B4 -> boss freeze (1C:$84A6), the
 *     bar (1C:$8477), shape $CC. $A42E: two $99 (09:$A000, $0D = $3B: offsets $3C / $3D, x -32 / +32, sub $46,
 *     shape $A0, xvel 1.00), 32 f facing him ($A444), then $E5 = $E5 + $E6 (the carry EC30 left: 0), bit 0: 1 ->
 *     volley ($A4ED, sub $49: at tick 8 of phases 1 / 3 / 5 a $9A at offset $51 / $52 (x -28 / +28, y -6), sub $4A,
 *     straight 4.00; phase 7 -> back), 0 -> 20 f, jump ($A480, 1C:$854D Y = 1 with |dx|: yvel 7.07, xvel 2.65 /
 *     1.77 / 1.06 / 0.56), sub $48, land (probe $1C), tick 8 of phase 2: sub $47, mode 2 until both $99 are back.
 *     $99 (09:$A545) by the boss's mode ($0480): 0 raw move at 1.00 (toward him); 3: 2.00, reversing every 32 f
 *     (first 16); 1: 4.00 outward until off his page, parked at x $10 / $F0 of the next, reversed; 2: back at
 *     4.00 until within 32 px of him ($0498 = $FF). Only the buster bounces off them (b5w_barrier_class).
 *   Death $B4 (b5w_boss_death) -> victory (state $18) -> state $14 (1B:$898B): the player walks to x $38, faces
 *     right, then state $10: here MM6's teleport and mm6_wily5_boss_down (the flow's Wily reveal).
 *
 * MM6 differences (explained): the player's scripted walks / hop are MM6's own walk and jump driven by the pad
 * (as mm6_boss4w_catcher.c); [G1] his MM5 poses (stand 1, step back $0D, hit $11, startled $1F, hop 7) are drawn
 * from MM5's own player frames by mm6_pose5.c, and the hop's take-off speed / the step back are MM5's; the
 * explosions are MM6's small explosion. $69 is the stage RAM flag below (cleared when another stage is entered;
 * MM5 clears it when the stage starts afresh); the retry restart room is MM6's checkpoint $0684 = the room's page.
 *
 * State (RAM only):
 *   main object: phase = step (F_* the fake, B_* the boss, RS_* the retry shell; >= $D0 the base's death,
 *     $F0 the aftermath); timer = frames since its sub was set; aux = MM5's $0468 timer; hp = its sub (scene) /
 *     the bar (boss); vx / vy = velocities (vy = the reveal index during the reveal).
 *   children (phase >= $80): see the roles; hp = sub, timer = anim frames, aux = timer, vx / vy.
 *   en_stage_ram() (stage 71): 8 = flags (bit 0 the scene seen = MM5 $69 = 4), 9 = saved hp, 10 = player state
 *     ($11 / $12 / $13, 0), 11 = state $13's step / record index (bytes 0-7: the crusher). */
#include "mm6_boss5w_d5b.h"
#include "mm6_enemies5_shots.h"
#include "mm6_music.h"
#include "mm6_wily5.h"
#include "cyc_ring.h"
#include "mm6_pose5.h"                                            /* [G1] MM5 player poses */
#include <stdio.h>

enum { T_FAKE = 0xA2, T_PSHOT = 0xA3, T_REAL = 0xA4, T_DM4 = 0x98, T_PIECE = 0x99, T_VSHOT = 0x9A, T_ITEM = 0x6D };
enum { A_STAND = 0x47, A_JUMP = 0x48, A_VOLLEY = 0x49, A_VSHOT = 0x4A, A_PIECE = 0x46,
       A_P_STAND = 0x9E, A_P_STARTLED = 0x9F, A_P_POSE = 0xA0, A_P_WALK = 0xA1, A_R_BEAM = 0xA2, A_R_SHOOT = 0xA3,
       A_R_STAND = 0xA4, A_SHOT_REAL = 0xA5, A_SHOT_FAKE = 0xA6, A_ITEM = 0x63 };
/* the fake */
enum { F_START = 1, F_WAITX, F_WAIT60, F_WALKL, F_SHOOT1, F_WALK2, F_WHISTLE, F_WAIT60B, F_WAIT225, F_WAITREAL,
       F_WALKR, F_SHOOT2, F_POSE, F_IDLE, F_REVEAL };
/* the boss */
enum { B_INTRO = 0x20, B_FILL, B_MODE0, B_JWAIT, B_AIR, B_BACK, B_VOLLEY };
/* the retry shell */
enum { RS_WAIT = 0x30, RS_FALL, RS_FILL };
enum { PH_AFTER = 0xF0, PH_AFTER_STAND = 0xF1 };
/* children */
enum { R_FSHOT = 0x80, R_RSHOT, R_ITEM = 0x83, R_PIECE, R_VSHOT, R_FX };
/* the real Proto Man: one role per step */
enum { R_REAL_FALL = 0x88, R_REAL_WAIT, R_REAL_HOP, R_REAL_WAIT98, R_REAL_HOP2, R_REAL_STAY, R_REAL_LEAVE };
/* stage RAM */
enum { SR_FLAGS = 8, SR_HP = 9, SR_PST = 10, SR_STEP = 11 };
enum { PS_WALK = 0x11, PS_WATCH = 0x12, PS_HOP = 0x13 };
enum { HOP_AIR = 0x20 };                                           /* [G1] SR_STEP: in the air after the take-off */

int d5b_dm4_kind(int type, En5xAnim *x, int cap)
{
    if (type != T_FAKE) return -1;
    static const uint8_t k_sub[][2] = {
        {T_FAKE, A_P_STARTLED}, {T_FAKE, A_P_POSE}, {T_FAKE, A_P_WALK},
        {T_PSHOT, A_SHOT_REAL}, {T_PSHOT, A_SHOT_FAKE},
        {T_REAL, A_R_BEAM}, {T_REAL, A_R_SHOOT}, {T_REAL, A_R_STAND},
        {T_DM4, A_STAND}, {T_DM4, A_JUMP}, {T_DM4, A_VOLLEY}, {T_PIECE, A_PIECE}, {T_VSHOT, A_VSHOT},
        {T_ITEM, A_ITEM},
        {0x03, B5W_PIECE_ANIM}};   /* the death's pieces (b5w_boss_death) */
    int n = 0;
    for (unsigned i = 0; i < sizeof k_sub / sizeof k_sub[0] && n < cap; ++i, ++n) {
        x[n].type = k_sub[i][0]; x[n].sub = k_sub[i][1]; x[n].id = k_sub[i][1];
    }
    return n;
}

#define SUB(o) ((o)->hp & 0xFF)                                 /* O_HP reads back sign-extended */
static uint8_t b03(unsigned a) { return b5w_rd(0x03, a); }
static uint8_t *sram(void) { return en_stage_ram(); }
static int room_page(void) { int p = mm6_wily5_page_of(K_DM4, 3); return p < 0 ? 0 : p; }
static int lx(const Obj *o) { return px(o->x) - room_page() * 256; }          /* MM5 $0330 in the room */
static void set_lx(Obj *o, int x) { o->x = (int32_t)(room_page() * 256 + x) << 8; }
static int player_lx(void) { int x, y; en_player_pos(&x, &y); return x - room_page() * 256; }
static int player_y(void) { int x, y; en_player_pos(&x, &y); return y & 0xFF; }
static void pad(uint8_t held, uint8_t pressed)                     /* as mm6_boss4w_catcher.c */
{
    W(0x40, held); W(0x42, pressed); W(0x41, 0); W(0x43, 0);
    W(0x99, held & 0x0F); W(0x9A, pressed & 0x80); W(0x9E, 0);
}
static void sub_set(Obj *o, int sub)                               /* EA98 (scene objects: hp = MM5 sub) */
{
    o->hp = sub; o->timer = 0;
    if (sub && !en_anim_frames(o, sub)) D5B_TR("[dm4] frame %u slot %d: no anim $%02X in the kind\n", (unsigned)cyc_ring_frame, o->slot, sub);
}
static int anim_phase(const Obj *o) { int d = d5b_dur(o, SUB(o)); return SUB(o) ? o->timer / d : 0; }
static int anim_tick(const Obj *o) { int d = d5b_dur(o, SUB(o)); return SUB(o) ? o->timer % d : 0; }
static void show_sub(Obj *o)
{
    if (!SUB(o)) { o->hidden = 1; return; }
    int n = en_anim_frames(o, SUB(o)), d = d5b_dur(o, SUB(o));
    if (n && o->timer >= n * d) o->timer %= n * d;
    en_anim(o, SUB(o), o->timer, 1);
    o->timer = n ? (o->timer + 1) % (n * d) : (o->timer + 1) & 0xFF;   /* MM5's phase / tick wrap */
}
static int child(Obj *o, int role, int x, int y, int right, int sub)
{
    int s = en_spawn(o->stage, o->kd->type, x, y, right);
    if (s < 0) return -1;
    W(O_PHASE + s, role); W(O_TIMER + s, 0); W(O_AUX + s, 0); W(O_HP + s, (uint8_t)sub);
    en_set_speed(s, 0, 0);
    return s;
}
static int find_role(int type_slot, int role)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (R(O_TYPE + s) == R(O_TYPE + type_slot) && en_slot_kind(s) >= 0 && R(O_PHASE + s) == role) return s;
    return -1;
}
static int main_slot(void)                                         /* the fake / the boss */
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        if (!R(O_TYPE + s) || en_slot_kind(s) < 0) continue;
        uint8_t p = R(O_PHASE + s);
        if (p < 0x80 || p >= B5W_PH_SHELL) return s;
    }
    return -1;
}
static int boss_mode(int s)                                        /* MM5 $0480 of the boss */
{
    uint8_t p = R(O_PHASE + s);
    return p == B_JWAIT || p == B_AIR ? 1 : p == B_BACK ? 2 : p == B_VOLLEY ? 3 : 0;
}
static int is_boss(int s) { return s >= 0 && R(O_PHASE + s) >= B_MODE0 && R(O_PHASE + s) <= B_VOLLEY; }
static void fx(Obj *o, int x, int y)                               /* an MM5 explosion: MM6's small one */
{
    int s = child(o, R_FX, x, y, 0, 0);
    (void)s;
}

/* ================= the ledge (1B:$8919 / F:$D474) ================= */
void d5b_dm4_ledge(int i);                                         /* mm6_set5_crusher.c: record i's cell */

/* ================= the player's scripted states ================= */
static void player_script(Obj *o)
{
    uint8_t *m = sram();
    switch (m[SR_PST]) {
    case PS_WALK: {                                                /* state $11: walk right to x $84 */
        int x = player_lx();
        if (x < 0x84 - 1) { pad(0x01, 0); break; }
        W(O_X, 0x84); W(O_XSUB, 0); W(O_XPAGE, room_page());
        pad(0, 0);
        W(O_FLAGS, R(O_FLAGS) | 0x40);                             /* faces right */
        mm6_pose5_set(1);                                          /* [G1] L8881: anim 1 */
        m[SR_PST] = PS_WATCH;
        D5B_TR("[dm4] frame %u player at $84 (state $12)\n", (unsigned)cyc_ring_frame);
        break;
    }
    case PS_WATCH:                                                 /* state $12 (1B:$8898) */
        b5w_lock_input(1);
        if (mm6_pose5_anim() == 0x11) {                            /* [G1] the hit pose: anim 1 at its frame 9 */
            if (mm6_pose5_phase() == 9) mm6_pose5_set(1);
        } else if (mm6_pose5_anim() == 0x0D && mm6_pose5_phase() == 0) {   /* [G1] E904: a step back (1.4C), facing right */
            int32_t x = (int32_t)(R(O_XPAGE) << 16 | R(O_X) << 8 | R(O_XSUB)) - 0x14C;
            if (((x >> 8) & 0xFF) <= 0x5C) { x = (x & ~0xFF00) | 0x5C00; mm6_pose5_set(1); }
            W(O_XPAGE, x >> 16); W(O_X, x >> 8); W(O_XSUB, x);
        }
        break;
    case PS_HOP: {                                                 /* state $13 */
        int step = m[SR_STEP];
        if (step == 0) {                                           /* the hop to x $40 */
            b5w_lock_input(0);
            pad(0x02, 0x80);
            m[SR_STEP] = 1;
            mm6_pose5_set(7);                                      /* [G1] anim 7 */
            break;
        }
        if (step == 1 || step == HOP_AIR) {
            int x = player_lx(), air = R(0x94) == 7;
            if (air && step == 1) {                                /* [G1] MM6's take-off frame: MM5's hop, 4.7E up, */
                int vy6 = (int16_t)(R(0x05C8) << 8 | R(0x05B1));   /* (MM6 moved by its own yvel this frame) */
                int32_t y = (int32_t)(R(O_Y) << 8 | R(O_YSUB)) - vy6 - 0x47E;
                W(O_Y, y >> 8); W(O_YSUB, y);
                W(0x05C8, (-0x47E >> 8) & 0xFF); W(0x05B1, -0x47E & 0xFF);   /* gravity $40 a frame from here, as MM5 */
                m[SR_STEP] = HOP_AIR;
            }
            if (air && step == HOP_AIR && !R(0x05C8) && !R(0x05B1)) air = 0;   /* [G1] MM6 zeroes the yvel at the landing */
            if (air) { pad(0x82, 0); break; }                     /* [G1] MM5 moves left 1.4C every frame in the air */
            if (step == 1 || x > 0x40 + 1) {                       /* (MM6's jump: again from the ground until he is up) */
                if (R(0xF3) & 1) pad(0x02, 0); else pad(0x82, 0x80);
                break;
            }
            W(O_X, 0x40);                                          /* [G1] (MM5 keeps the sub-pixel) */
            mm6_pose5_set(1);                                      /* [G1] L88E2: anim 1 */
            pad(0, 0);
            W(O_FLAGS, R(O_FLAGS) | 0x40);                         /* faces right */
            int it = find_role(o->slot, R_ITEM);
            if (it >= 0) { W(O_TYPE + it, 0); W(O_INDEX + it, 0xFF); }   /* F2FE: the item taken */
            m[SR_STEP] = 2 + 9;                                    /* then the records 9..0 */
            D5B_TR("[dm4] frame %u player took the item: refill to %d\n", (unsigned)cyc_ring_frame, m[SR_HP]);
            break;
        }
        b5w_lock_input(0);                                         /* [G1] MM6's physics on, no input: an opened */
        pad(0, 0);                                                 /* cell under him drops him as MM5's E7B7 / E708 */
        if (R(0x94) == 7) {                                        /* [G1] in the air: 1.4C left a frame, no refill / record */
            int32_t x = (int32_t)(R(O_XPAGE) << 16 | R(O_X) << 8 | R(O_XSUB)) - 0x14C;
            W(O_XPAGE, x >> 16); W(O_X, x >> 8); W(O_XSUB, x);
            break;
        }
        W(O_X, 0x40);                                              /* [G1] L88E2 on the ground: x $40 */
        if (R(0xF3) & 3) break;                                    /* $9D & 3 */
        if ((int8_t)R(O_HP) < (int8_t)m[SR_HP]) { W(O_HP, R(O_HP) + 1); mm6_music_mm5_sfx(0x26); break; }
        int i = step - 2;
        int y = b5w_rd(0x1B, 0x8F7Fu + 6u * (unsigned)i + 4u), x = b5w_rd(0x1B, 0x8F7Fu + 6u * (unsigned)i + 5u);
        mm6_music_mm5_sfx(0x2B);
        fx(o, room_page() * 256 + x, y);
        d5b_dm4_ledge(i);
        if (i == 0) {
            m[SR_PST] = 0; m[SR_STEP] = 0;
            b5w_lock_input(0);
            mm6_pose5_set(0);                                      /* [G1] state 0: MM6's own frames */
            D5B_TR("[dm4] frame %u the ledge is open: player state 0\n", (unsigned)cyc_ring_frame);
        } else m[SR_STEP] = (uint8_t)(step - 1);
        break;
    }
    default: break;
    }
}

/* ================= the scene's children ================= */
static void fake_shot(Obj *o)                                      /* $A3 03:$A26C */
{
    o->hp = A_SHOT_FAKE;                                           /* (the spawn's O_HP is the kind's: the sub by role) */
    o->cls = 0; W(O_INBOX + o->slot, 0);
    o->hitbox = (uint8_t)en_hitbox(8, 8);
    en_move_free(o);
    show_sub(o);
    if (d5b_offscreen(o)) { o->fate = 2; return; }
    if (SUB(o) != A_SHOT_FAKE) return;
    if (!d5b_touches(o, 0x00) || (int8_t)R(O_HP) <= 0) return;      /* EF87; [G1] shape $0408 = 0 (read in the MM5 port: 16 x 20) */
    o->fate = 2;
    mm6_music_mm5_sfx(0x1C);
    if (mm6_pose5_anim() == 0x11) return;                          /* [G1] (MM5: already hit, no new hp) */
    mm6_pose5_set(0x11);                                           /* [G1] the player's anim $11 */
    if (R(O_HP) != 1) W(O_HP, 1);                                  /* $B0 = $81 */
    D5B_TR("[dm4] frame %u the fake's shot: player hp 1\n", (unsigned)cyc_ring_frame);
}
static void real_shot(Obj *o)                                      /* $A3 sub $A5: 03:$A297 */
{
    o->hp = A_SHOT_REAL;
    o->cls = 0; W(O_INBOX + o->slot, 0);
    en_move_free(o);
    show_sub(o);
    if (lx(o) < 0xD0) { if (d5b_offscreen(o)) o->fate = 2; return; }
    int f = main_slot();
    fx(o, px(o->x), px(o->y));
    if (f >= 0 && R(O_PHASE + f) < F_REVEAL) {
        W(O_PHASE + f, F_REVEAL); W(O_HP + f, 0); W(O_AUX + f, 0x14);
        W(O_VY + f, 0); W(O_VYSUB + f, 3);                          /* the reveal index 3 */
    }
    pad(0, 0);
    W(O_FLAGS, R(O_FLAGS) & ~0x40);                                /* the player faces left */
    mm6_pose5_set(1);                                              /* [G1] $A2C9: anim 1 */
    o->fate = 2;
    D5B_TR("[dm4] frame %u the real shot hits the fake: the reveal\n", (unsigned)cyc_ring_frame);
}
static void fall(Obj *o) { o->y += o->vy; o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700; }   /* E968 */
static int real_slot(void)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (R(O_TYPE + s) && en_slot_kind(s) >= 0 && R(O_PHASE + s) >= R_REAL_FALL && R(O_PHASE + s) <= R_REAL_LEAVE) return s;
    return -1;
}
static void real(Obj *o)                                           /* $A4 03:$A2DF */
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    int f = main_slot();
    switch (o->phase) {
    case R_REAL_FALL:                                              /* $A2DF */
        if (SUB(o) != A_R_BEAM) sub_set(o, A_R_BEAM);
        fall(o);
        if (px(o->y) <= 0x84) break;
        o->y = 0x84 << 8; o->vy = 0;
        sub_set(o, A_R_STAND); o->aux = 0x3C; o->phase = R_REAL_WAIT;
        D5B_TR("[dm4] frame %u the real Proto Man lands\n", (unsigned)cyc_ring_frame);
        /* fall through ($A300 the same frame) */
    case R_REAL_WAIT:                                              /* $A300 */
        if (f < 0 || lx(&(Obj){.x = en_get_x(f)}) != 0xD4) break;
        if (--o->aux > 0) break;
        sub_set(o, A_R_SHOOT);
        {
            int s = child(o, R_RSHOT, room_page() * 256 + 0x2C, px(o->y), 1, A_SHOT_REAL);
            if (s >= 0) en_set_speed(s, 0x400, 0x150);             /* dir 5: 4.00 right, 1.31 down */
        }
        o->vy = -0x52F;                                            /* the hop: 5.18 up */
        o->phase = R_REAL_HOP;
        D5B_TR("[dm4] frame %u the real Proto Man shoots\n", (unsigned)cyc_ring_frame);
        /* fall through: $A35F */
    case R_REAL_HOP:                                               /* $A35F */
        fall(o);
        if (px(o->y) <= 0x84) break;
        o->y = 0x84 << 8;
        o->phase = R_REAL_WAIT98; sub_set(o, A_R_STAND);
        o->vx = 0x120; o->vy = -0x2D4;
        break;
    case R_REAL_WAIT98:                                            /* $A390 */
        if (f < 0 || !(R(O_PHASE + f) >= B_INTRO && R(O_PHASE + f) < RS_WAIT)) break;
        o->phase = R_REAL_HOP2;
        /* fall through */
    case R_REAL_HOP2:
        fall(o);
        o->x += o->vx;                                             /* E8E6 */
        if (px(o->y) <= 0x94) break;
        o->y = 0x94 << 8;
        sub_set(o, A_R_STAND);
        child(o, R_ITEM, px(o->x), 0x98, 0, A_ITEM);
        o->vx = o->vy = 0; o->aux = 0x1E; o->phase = R_REAL_STAY;
        D5B_TR("[dm4] frame %u the real Proto Man drops the item\n", (unsigned)cyc_ring_frame);
        break;
    case R_REAL_STAY:                                              /* $A3EA */
        if (--o->aux > 0) break;
        sub_set(o, A_R_BEAM); o->phase = R_REAL_LEAVE;
        /* fall through */
    case R_REAL_LEAVE:                                             /* E9E1 / E94A: up and off the top */
        o->vy -= 0x40; if (o->vy < -0x700) o->vy = -0x700;
        o->y += o->vy;
        if (o->y >= 0) break;
        o->fate = 2;
        sram()[SR_PST] = PS_HOP; sram()[SR_STEP] = 0;
        D5B_TR("[dm4] frame %u the real Proto Man has left: player state $13\n", (unsigned)cyc_ring_frame);
        return;
    default: break;
    }
    show_sub(o);
}
static void item(Obj *o) { o->hp = A_ITEM; o->cls = 0; W(O_INBOX + o->slot, 0); show_sub(o); }
static void fx_ai(Obj *o) { o->cls = 0; W(O_INBOX + o->slot, 0); o->fate = 5; }

/* ================= Dark Man 4's children ================= */
static int boss_slot(void) { int s = main_slot(); return is_boss(s) ? s : -1; }
static void piece_face_boss(Obj *o, int b)                         /* $A62C: EC16 with the boss's x */
{
    int right = px(o->x) < px(en_get_x(b));
    o->vx = right ? 0x100 : -0x100;
    o->vy = 0; o->aux = 0;
}
enum { PS_CONV = 0, PS_SWING = 1, PS_OUT = 2, PS_PARK = 3 };      /* piece step (vy bits 8-15), back flag (vy bits 0-7) */
static void piece(Obj *o)                                          /* $99 09:$A545 */
{
    int b = main_slot();
    if (!is_boss(b)) { o->fate = 2; return; }                     /* the parent is not $98 (F2C4) */
    b5w_barrier_class(o, b5w_contact(T_PIECE));
    d5b_set_box(o, 0xA0);
    int mode = boss_mode(b), step = o->vy >> 8, back = o->vy & 0xFF;
    switch (step) {
    case PS_CONV:                                                  /* $A545 */
        o->x += o->vx;                                             /* 8541 */
        if (mode == 1) {                                           /* $A574 */
            o->vx = o->vx < 0 ? -0x400 : 0x400; step = PS_OUT;
            goto out;
        }
        if (mode == 3) {                                           /* $A555: xvel hi + 1, 16 f */
            o->vx = o->vx < 0 ? o->vx - 0x100 : o->vx + 0x100;
            o->aux = 0x10; step = PS_SWING;
            goto swing;
        }
        break;
    case PS_SWING:                                                 /* $A60A */
    swing:
        if (mode == 0) { piece_face_boss(o, b); step = PS_CONV; back = 0; break; }
        o->x += o->vx;                                             /* 8541 */
        if (--o->aux <= 0) { o->aux = 0x20; o->vx = -o->vx; }      /* 852F */
        break;
    case PS_OUT:                                                   /* $A583 */
    out: {
        o->x += o->vx;                                             /* EA65 */
        int x, y; en_player_pos(&x, &y);
        if ((px(o->x) >> 8) == (x >> 8)) break;
        int page = px(o->x) >> 8, l = px(o->x) & 0xFF;
        if (o->vx > 0) { if (l <= 0x10) break; l = 0x10; }
        else { if (l >= 0xF0) break; l = 0xF0; }
        o->x = (int32_t)(page * 256 + l) << 8;
        o->vx = o->vx > 0 ? -0x400 : 0x400;                        /* 852F, 4.00 */
        step = PS_PARK; back = 0;
        break;
    }
    case PS_PARK:                                                  /* $A5BF */
        if (mode == 0) { piece_face_boss(o, b); step = PS_CONV; back = 0; break; }
        if (mode != 2 || back) break;
        o->x += o->vx;
        if (abs(px(en_get_x(b)) - px(o->x)) < 0x20) back = 0xFF;
        break;
    }
    o->vy = step << 8 | back;
    en_anim(o, A_PIECE, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
}
static void vshot(Obj *o)                                          /* $9A 09:$A65F */
{
    int b = main_slot();
    if (b < 0 || R(O_PHASE + b) >= B5W_PH_SHELL || wiped5(o, T_VSHOT)) { o->fate = 2; return; }
    class5(o, T_VSHOT, b5w_contact(T_VSHOT));
    d5b_set_box(o, 0x87);
    o->x += o->vx;                                                 /* EA65 */
    en_anim(o, A_VSHOT, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    if (d5b_offscreen(o)) o->fate = 2;
}
static void spawn_pieces(Obj *o)                                   /* 09:$A000, $0D = $3B */
{
    for (int e = 1; e >= 0; --e) {
        int dir = e + 1, idx = dir + 0x3B;                         /* 2 (left) at $3D, then 1 (right) at $3C */
        int s = child(o, R_PIECE, px(o->x) + d5b_off_x(idx), px(o->y), dir == 1, 0);
        if (s < 0) continue;
        W(O_AUX + s, 0x40);
        en_set_speed(s, dir == 1 ? 0x100 : -0x100, 0);             /* xvel 1.00 ($98 is not $91); vy = step 0 */
    }
}

/* ================= Dark Man 4 ================= */
static int bsub(const Obj *o) { return o->phase == B_AIR ? A_JUMP : o->phase == B_VOLLEY ? A_VOLLEY : A_STAND; }
static int btimer(const Obj *o) { return o->aux & 0xFF; }
static void set_btimer(Obj *o, int t) { o->aux = t & 0xFF; }
static void boss_jump(Obj *o)                                      /* 1C:$854D Y = 1 */
{
    int a = d5b_dx_abs(o), y = 1;
    o->vy = -(int)(b5w_rd(0x1C, 0x8580u + (unsigned)y) << 8 | b5w_rd(0x1C, 0x857Eu + (unsigned)y));
    int i = y * 4 + (a >= 0x80 ? 0 : a >= 0x50 ? 1 : a >= 0x20 ? 2 : 3);
    int xv = b5w_rd(0x1C, 0x858Au + (unsigned)i) << 8 | b5w_rd(0x1C, 0x8582u + (unsigned)i);
    o->vx = o->right ? xv : -xv;
    D5B_TR("[dm4] frame %u jump |dx| %d xvel $%03X\n", (unsigned)cyc_ring_frame, a, xv);
}
static void to_mode0(Obj *o)                                       /* $A52B */
{
    o->phase = B_MODE0; set_btimer(o, 0x20); o->timer = 0;
}
static int pieces_back(const Obj *o)                               /* $A4D7 */
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && en_slot_kind(s) >= 0 && R(O_PHASE + s) == R_PIECE
            && !R(O_VYSUB + s)) return 0;
    return 1;
}
static void aftermath(Obj *o);
static void boss(Obj *o)
{
    static const int8_t k0[1] = {0};
    if (b5w_moved_now(o)) return;
    if (o->phase == B5W_PH_DEATH + 2 && o->aux == 0) {             /* the victory's last frame: state $14 */
        o->phase = PH_AFTER; o->timer = 0;
        b5w_lock_input(0);
        D5B_TR("[dm4] frame %u state $14: walk to x $38\n", (unsigned)cyc_ring_frame);
    }
    if (o->phase >= PH_AFTER) { aftermath(o); return; }
    if (b5w_dying(o)) return;
    if (o->phase == B_INTRO) {                                     /* 09:$A405 */
        o->cls = 0; W(O_INBOX + o->slot, 0); o->hitbox = 0;
        en_anim(o, A_STAND, 0, 1);
        if (sram()[SR_PST] || !b5w_player_free() || player_y() < 0xB4) return;
        b5w_lock_input(1);
        b5w_boss_music(o->stage);
        b5w_start_bar(o);
        o->phase = B_FILL;
        D5B_TR("[dm4] frame %u Dark Man 4: boss freeze, the bar\n", (unsigned)cyc_ring_frame);
        W(O_PHASE + o->slot, B_FILL); W(O_HP + o->slot, 0xFF);    /* (the move copies RAM: the new step first) */
        int n = b5w_to_slot8(o->slot);
        if (n != o->slot) return;
    }
    if (o->phase == B_FILL) {                                      /* 1C:$8477 */
        o->cls = 0; W(O_INBOX + o->slot, 0);
        b5w_lock_input(1);
        en_anim(o, A_STAND, 0, 1);
        if (!b5w_fill_bar(o, R(0xF3))) return;
        b5w_lock_input(0);
        o->phase = 0;                                              /* $A42E */
    }
    if (o->phase == 0) {                                           /* $A42E: the pieces, mode 0 */
        spawn_pieces(o);
        to_mode0(o);
        o->vx = 0; o->vy = 0;
    }
    int r = b5w_hits(o, T_DM4, B5W_DM4, 1);
    if (r == B5W_KILLED) { D5B_TR("[dm4] frame %u killed\n", (unsigned)cyc_ring_frame); b5w_boss_death(o); return; }
    int sub = bsub(o), d = d5b_dur(o, sub), ph = o->timer / d, tick = o->timer % d;
    switch (o->phase) {
    case B_MODE0:                                                  /* $A444 */
        en_face_player(o);
        set_btimer(o, btimer(o) - 1);
        if (btimer(o)) break;
        {
            int e5 = (en_rng4(1) + en_rng4(2)) & 0xFF;            /* ADC $E6 with C = 0 (EC30) */
            W(EN_RNG4_E5, (uint8_t)e5);
            if (e5 & 1) { o->phase = B_VOLLEY; o->timer = 0; D5B_TR("[dm4] frame %u volley\n", (unsigned)cyc_ring_frame); break; }
        }
        o->phase = B_JWAIT; set_btimer(o, 0x14);
        /* fall through: $A480 */
    case B_JWAIT:
        set_btimer(o, btimer(o) - 1);
        if (btimer(o)) break;
        en_face_player(o);
        boss_jump(o);
        o->phase = B_AIR; o->timer = 0;
        break;                                                     /* ($A49F: phase 0 the same frame: nothing) */
    case B_AIR:                                                    /* $A49F */
        if (ph == 0) break;
        if (ph != 2) {
            o->timer = d;                                          /* tick held at 0 */
            if (en_fall4(o, 16, -16, k0, 1) == 1) { o->timer = 2 * d; o->vy = 0; break; }
            en_walk4(o, 12, k0, 1);
            break;
        }
        if (tick != 8) break;                                      /* $A4BE */
        o->phase = B_BACK; o->timer = 0;
        /* fall through: $A4D7 */
    case B_BACK:
        if (pieces_back(o)) to_mode0(o);
        break;
    case B_VOLLEY:                                                 /* $A4ED */
        if (ph == 7) { to_mode0(o); break; }
        if (!(ph & 1) || tick != 8) break;
        {
            int idx = 0x51 + (o->right ? 1 : 0);
            int s = child(o, R_VSHOT, px(o->x) + d5b_off_x(idx), px(o->y) + d5b_off_y(idx), o->right, 0);
            if (s >= 0) en_set_speed(s, o->right ? 0x400 : -0x400, 0);
        }
        break;
    default: to_mode0(o); break;
    }
    sub = bsub(o);
    en_anim(o, sub, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    o->cls = 0x10 | (b5w_contact(T_DM4) & 0x0F);                   /* shape $CC: shootable */
    d5b_set_box(o, 0xCC);
}
static void beam_out(void)                                         /* MM6's teleport on slot 0 (mm6_boss5w.c's) */
{
    int air = R(0x05C8) != 0 || R(0x05B1) != 0 || R(0x94) > 2;
    W(0x060D, 0); W(0x0624, 0);
    W(0x05DF, 0); W(0x05F6, 0); W(0x05B1, 0); W(0x05C8, 0);
    W(O_CONT_HI, 0x92); W(O_CONT_LO, air ? 0x08 : 0x3A);
}
static void aftermath(Obj *o)                                      /* state $14, 1B:$898B */
{
    o->cls = 0; o->hidden = 1; W(O_INBOX + o->slot, 0);
    if (o->phase == PH_AFTER) {
        int x = player_lx();
        if (R(0x94) == 7) { pad(0, 0); return; }
        if (abs(x - 0x38) > 1) { pad(x < 0x38 ? 0x01 : 0x02, 0); return; }
        W(O_X, 0x38); W(O_XSUB, 0);
        pad(0, 0);
        W(O_FLAGS, R(O_FLAGS) | 0x40);                             /* faces right, stands */
        o->phase = PH_AFTER_STAND;
        return;
    }
    pad(0, 0);
    if (o->phase == PH_AFTER_STAND) {                              /* state $10: the teleport -> the reveal */
        o->phase = PH_AFTER_STAND + 1;
        W(0x0642, 0);
        beam_out();
        mm6_wily5_boss_down(o->stage, 120);
        D5B_TR("[dm4] frame %u teleport out: the Wily reveal\n", (unsigned)cyc_ring_frame);
    }
}

/* ================= the retry shell ($69 = 4: 03:$A000 -> 0A:$A2B3 t 11) ================= */
static void retry_shell(Obj *o)
{
    W(O_INBOX + o->slot, 0); o->cls = 0;
    int t = mm6x_mm5_stage(o->stage);
    int sub = b5w_shell_sub(o->stage);                             /* 0A:$A3CC[11] = $47 */
    switch (o->phase) {
    case RS_WAIT: {                                                /* 0A:$A2CC */
        o->hidden = 1;
        int y = player_y();
        if (!b5w_player_free() || (y >= 0x40 && y < 0xA0)) return;
        o->hidden = 0; o->phase = RS_FALL; o->vx = 0;
        o->y += 0x100; o->vy = 0x140;                              /* [G1] as b5w_shell: E968 runs this frame (yvel 1.00 down) */
        b5w_lock_input(1);
        b5w_boss_music(o->stage);
        en_anim_hold(o, sub, 0);
        D5B_TR("[dm4] frame %u retry: the shell appears\n", (unsigned)cyc_ring_frame);
        W(O_PHASE + o->slot, RS_FALL);                             /* (the move copies RAM: the new step first) */
        int n = b5w_to_slot8(o->slot);
        if (n != o->slot) return;
        return;
    }
    case RS_FALL: {
        if (b5w_moved_now(o)) return;
        b5w_lock_input(1);
        o->y += o->vy;                                             /* [G1] E968: move, then gravity */
        o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        int land = b5w_rd(0x0A, 0xA3B4u + (unsigned)t);
        en_anim_hold(o, sub, 0);
        if (px(o->y) < land) return;
        o->y = (int32_t)land << 8; o->vy = 0;
        o->phase = RS_FILL;
        b5w_start_bar(o);
    }   /* fall through */
    case RS_FILL:
        if (b5w_moved_now(o)) return;
        b5w_lock_input(1);
        en_anim_hold(o, sub, b5w_rd(0x0A, 0xA3C0u + (unsigned)t));
        if (!b5w_fill_bar(o, R(0xF3))) return;
        b5w_lock_input(0);
        o->hp = 0x1B; o->phase = 0;                                /* the morph: hp 28 -> $A42E */
        D5B_TR("[dm4] frame %u retry: Dark Man 4 (hp 28)\n", (unsigned)cyc_ring_frame);
        return;
    }
}

/* ================= the fake ================= */
static void fake_walk(Obj *o, int dir)                              /* E90C / E8E6 on anim phase 0 only */
{
    if (anim_phase(o)) return;
    int xv = b5w_code_xvel(mm6_en5x_code_of(o->stage, T_FAKE));
    if (xv < 0) xv = 0x100;
    o->x += dir > 0 ? xv : -xv;
}
static void fake(Obj *o)
{
    uint8_t *m = sram();
    o->cls = 0; W(O_INBOX + o->slot, 0);
    switch (o->phase) {
    case F_START: {                                                /* $A01C */
        if (!b5w_player_free() || R(0x94) == 7) break;
        m[SR_FLAGS] |= 1;                                          /* $69 = 4 */
        m[SR_HP] = R(O_HP);
        m[SR_PST] = PS_WALK; m[SR_STEP] = 0;
        mm6_music_mm5_sfx(0x2F);
        o->phase = F_WAITX;
        D5B_TR("[dm4] frame %u scene: fake whistle, player state $11 (hp %d saved)\n", (unsigned)cyc_ring_frame, m[SR_HP]);
        break;
    }
    case F_WAITX:                                                  /* $A05A */
        if (player_lx() != 0x84) break;
        o->aux = 0x3C; sub_set(o, A_P_POSE); o->phase = F_WAIT60;
        break;
    case F_WAIT60:                                                 /* $A076 */
        if (o->aux && --o->aux) break;
        sub_set(o, A_P_WALK); o->phase = F_WALKL;
        mm6_pose5_set(0x0D);                                       /* [G1] the player's anim $0D (EAE9): he steps back */
        /* fall through */
    case F_WALKL:                                                  /* $A08C */
        if (anim_phase(o)) break;
        fake_walk(o, -1);
        if (lx(o) > 0xAC) break;
        set_lx(o, 0xAC); sub_set(o, A_P_POSE); o->aux = 0x1C; o->phase = F_SHOOT1;
        /* fall through: $A0B2 */
    case F_SHOOT1:
        if (o->aux) { --o->aux; break; }
        {
            int s = child(o, R_FSHOT, room_page() * 256 + 0xA4, px(o->y), 0, A_SHOT_FAKE);
            if (s >= 0) en_set_speed(s, -0x400, 0);
        }
        o->aux = 0x28 - 1; o->phase = F_WALK2;
        D5B_TR("[dm4] frame %u the fake shoots\n", (unsigned)cyc_ring_frame);
        break;
    case F_WALK2:                                                  /* $A0F0 */
        if (o->aux) { --o->aux; break; }
        if (SUB(o) != A_P_WALK) sub_set(o, A_P_WALK);
        if (anim_phase(o)) break;
        fake_walk(o, -1);
        if (lx(o) > 0xA4) break;
        set_lx(o, 0xA4); sub_set(o, A_P_POSE); o->phase = F_WHISTLE; o->aux = 0x3C;
        break;
    case F_WHISTLE:                                                /* $A126 */
        mm6_music_mm5_sfx(0x30);
        o->phase = F_WAIT60B; o->aux = 0x3C;
        D5B_TR("[dm4] frame %u the real whistle\n", (unsigned)cyc_ring_frame);
        break;
    case F_WAIT60B:                                                /* $A137 */
        if (o->aux) { --o->aux; break; }
        sub_set(o, A_P_STARTLED); o->phase = F_WAIT225; o->aux = 0xE1 - 1;
        mm6_pose5_set(0x1F);                                       /* [G1] the player's anim $1F */
        break;
    case F_WAIT225:                                                /* $A157 */
        if (o->aux) { --o->aux; break; }
        {
            int s = child(o, R_REAL_FALL, room_page() * 256 + 0x24, 0, 1, A_R_BEAM);
            if (s < 0) { o->aux = 0; break; }
            en_set_speed(s, 0, 0x40);                              /* [G1] EAA4's yvel: 0.25 down (MM5 y 0.25 on the spawn frame) */
        }
        o->phase = F_WAITREAL;
        D5B_TR("[dm4] frame %u the real Proto Man drops in\n", (unsigned)cyc_ring_frame);
        /* fall through: $A192 */
    case F_WAITREAL: {
        int r = real_slot();
        if (r < 0 || R(O_HP + r) != A_R_STAND) break;
        sub_set(o, A_P_WALK); o->phase = F_WALKR;
    }   /* fall through: $A1AB */
    case F_WALKR:
        if (anim_phase(o)) break;
        fake_walk(o, 1);
        o->right = 0;                                              /* faces left */
        if (lx(o) <= 0xD4) break;                                  /* [G1] $A1BD: stops when x > $D4 (bcs), then x = $D4 */
        set_lx(o, 0xD4); sub_set(o, A_P_POSE); o->aux = 0x1E; o->phase = F_SHOOT2;
        /* fall through: $A1D9 */
    case F_SHOOT2:
        if (--o->aux > 0) break;
        {
            int s = child(o, R_FSHOT, room_page() * 256 + 0xC4, px(o->y), 0, A_SHOT_FAKE);
            if (s >= 0) en_set_speed(s, -0x400, -0x186);           /* dir $0A: up-left, 4.00 / 1.52 */
        }
        o->phase = F_POSE;
        break;
    case F_POSE:                                                   /* $A216 */
        if (anim_phase(o) || anim_tick(o)) break;
        sub_set(o, A_P_STAND); o->phase = F_IDLE;
        break;
    case F_IDLE: break;
    case F_REVEAL: {                                               /* $A22E */
        if (--o->aux > 0) break;
        int i = o->vy & 0xFF;
        int sub = b03(0xA260u + (unsigned)i), y = b03(0xA268u + (unsigned)i);
        sub_set(o, sub);
        o->y = (int32_t)y << 8;
        o->aux = 8;
        if (i == 0) {                                              /* F2C4, type $98, shape 0 */
            o->phase = B_INTRO; o->vy = 0; o->vx = 0; o->hp = 0; o->aux = 0;
            D5B_TR("[dm4] frame %u Dark Man 4\n", (unsigned)cyc_ring_frame);
            en_anim(o, A_STAND, 0, 1);
            return;
        }
        o->vy = i - 1;
        break;
    }
    default: break;
    }
    show_sub(o);
}

/* ================= dispatch ================= */
void d5b_dm4_main(Obj *o)
{
    if (o->stage != K_DM4) { o->hidden = 1; o->cls = 0; return; }
    if (o->slot != 8 && o->phase >= 0x80 && o->phase < B5W_PH_SHELL) {
        switch (o->phase) {
        case R_FSHOT: fake_shot(o); return;
        case R_RSHOT: real_shot(o); return;
        case R_ITEM: item(o); return;
        case R_PIECE: piece(o); return;
        case R_VSHOT: vshot(o); return;
        case R_FX: fx_ai(o); return;
        default:
            if (o->phase >= R_REAL_FALL && o->phase <= R_REAL_LEAVE) { real(o); return; }
            o->fate = 2; return;
        }
    }
    if (o->slot != 8 || !b5w_moved_now(o)) player_script(o);
    if (o->phase == 0 && o->slot != 8) {                           /* fresh from the list: $A000 */
        if (sram()[SR_FLAGS] & 1) { o->phase = RS_WAIT; d5b_dm4_ledge(-1); }
        else { o->phase = F_START; sub_set(o, A_P_STAND); o->right = 0; }
    }
    if (o->phase >= RS_WAIT && o->phase <= RS_FILL) { retry_shell(o); return; }
    if (o->phase >= F_START && o->phase <= F_REVEAL) { fake(o); return; }
    boss(o);
}
