/* [W5b] Mega Man 5's Wily Press (Wily 3 = crossover 74, MM5 stage $0E, the Press room = MM5 screen 4, H5's exit
 * pad lands the player at (20, B4) on its page). Research: tools/crossover/mm5/MM5_ENDGAME_BOSSES.md 3.5. MM5 code:
 * 02:$A61A ($A0: intro, pick $A675, patrol $A69F, hold / slam / rise $A719, the split every frame $A781), 02:$A7AA
 * ($A1 underside), 0A:$A000 ($AC death: the pod), 0A:$A056 ($AD: the blackout tail), 1C:$90BA ($30 explosion
 * spawner), 1C:$8420 (fade_and_fill), 1C:$84A6 (boss_freeze), 1C:$84D5 (split_on), F:$C6DB (the collision
 * offset). Every table (patrol lengths 02:$A7D5 / $A7D9, shapes 02:$A77C + sub, the palette 02:$A7BD, the strobe
 * 0A:$A2B1, explosion offsets F:$EB62 / $EBBC, shape boxes F:$F0F1 / $F0B1) is read from the player's MM5 ROM.
 *
 * The head is BACKGROUND: MM5 draws screen 7 into its spare nametable and runs IRQ mode 5 with `$FA = $C8 - y`
 * (top y), `$78 = $80 - x` (top x) and a split at line `$9B + 1` (`$9B = $D7 - y`) to the stage's floor rows
 * 192-239 (48 lines), after which the picture wraps into the spare nametable's row 0 (the pillars). Here: the
 * layer (mm6_layer4.h) with top = 1, y = $FA, top_x = $78, split 1 at $9B + 1 to the stage nametable row 192 and
 * split 2 48 lines later to the layer's row 0. The floor rises with the head: MM5 adds `$79 = $BF - $9B` (= y -
 * 24, 0..64) to every terrain probe at y >= $60 on stage $0E (F:$C6DB); here the layer's probe rule does that.
 *
 * Objects: the list's $A0 (screen 4, x $80, y $18, code $5D) is the controller and the hit target, in slot 8
 * (MM6's bar). Children are $A0-kind objects with a role in O_PHASE: the underside $A1 (box $1D, every shot
 * bounces, contact 6, rides at the head + 32), the slam effect $6D (sub $5A at y $80), the explosions $2F (sub
 * $42). The sprites ride on the head (sub $55 / $56 / $57; the pod sub $59 after the death).
 * Rules (1.5 / 1.6): shootable only in sub $57 (shape $C9; $89 otherwise: every shot bounces), 48-f window,
 * themed row B5W_PRESS (mm6_weak.c k_mm5x).
 *
 * State: Obj fields of the controller (o->phase = state, o->timer = frames in the state / since the death,
 * o->aux) and en_stage_ram() bytes 0-14 on Wily 3 while the Press room's objects live (SR_*; the controller
 * sets them on its first frame; nothing else on Wily 3 uses the stage RAM). QA: MM6_B5W_TRACE=1 (events),
 * MM6_PRESS_HP=n (the bar is set to n when it is full: short fights). */
#include "mm6_boss5w_w5b.h"
#include "mm6_crossover5.h"
#include "mm6_layer4.h"
#include "mm6_music.h"
#include "mm6_wily5.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>

#define TRACE(...) do { if (w5b_tracing()) fprintf(stderr, __VA_ARGS__); } while (0)

enum { T_A0 = 0xA0, T_A1 = 0xA1, T_6D = 0x6D, T_AC = 0xAC, T_AD = 0xAD, T_2F = 0x2F };
/* controller states (o->phase; < $D0: the base's ranges are not used) */
enum { P_INIT, P_WAIT, P_REDRAW, P_FADE, P_FILL, P_PICK, P_PATROL, P_HOLD, P_KILLED, P_DEAD, P_VICTORY, P_OUT };
/* child roles (o->phase of a child, set by the parent) */
enum { R_UNDER = 0x80, R_SLAM = 0x90, R_BOOM = 0xA0 };
/* stage RAM (Wily 3) */
enum { SR_FL, SR_LEN_LO, SR_LEN_HI, SR_T98, SR_DIR, SR_SUB, SR_SUBN, SR_OFF, SR_FA, SR_78, SR_9B, SR_CLK, SR_LVL,
       SR_BOOMS, SR_TAIL };
enum { FL_INIT = 0x80, FL_LAYER = 1, FL_WHITE = 2, FL_POD = 4, FL_TAIL2 = 8 };

static uint8_t *sr(void) { return en_stage_ram(); }
static uint8_t r02(unsigned a) { return b5w_rd(0x02, a); }
static uint8_t r0a(unsigned a) { return b5w_rd(0x0A, a); }
static uint8_t fx(unsigned a) { return b5w_rd(0x1F, a); }
int b5w_player_free(void);       /* mm6_boss5w.c (D5a): MM5 player state 0, not READY / beaming in */

/* the palette 02:$A7BD: [BG1 BG2 BG3 SP2 SP3] x 4 colours; colours 1-3 of BG rows 1-3 / sprite rows 2-3 */
static void target(uint8_t c9[9], uint8_t c6[6])
{
    for (int r = 0; r < 3; ++r) for (int i = 0; i < 3; ++i) c9[3 * r + i] = r02(0xA7BDu + 4u * (unsigned)r + 1u + (unsigned)i) & 0x3F;
    for (int r = 0; r < 2; ++r) for (int i = 0; i < 3; ++i) c6[3 * r + i] = r02(0xA7BDu + 12u + 4u * (unsigned)r + 1u + (unsigned)i) & 0x3F;
}
/* fade_and_fill's palette step (1C:$8420): target - level, below 0 -> $0F (sprites too) */
static void fade_step(int k, int level)
{
    uint8_t c9[9], c6[6], o9[9], o6[6];
    target(c9, c6);
    b5w_bg_fade(c9, level, o9);
    for (int i = 0; i < 6; ++i) { int v = c6[i] - level; o6[i] = v < 0 ? 0x0F : (uint8_t)v; }
    b5w_bg_rows(k, o9);
    b5w_spr_rows(o6, 0);
}
/* MM5's BG-boss whiteout (F:$E208): BG rows 1-3 colours 1-3 = $30 on the window's flash frames */
static void whiteout(int k)
{
    uint8_t *m = sr();
    int white = b5w_flash_white(), was = (m[SR_FL] & FL_WHITE) != 0;
    if (!white && !was) return;
    uint8_t c9[9], c6[6];
    target(c9, c6);
    if (white) for (int i = 0; i < 9; ++i) c9[i] = 0x30;
    b5w_bg_rows(k, c9);
    m[SR_FL] = (uint8_t)(white ? m[SR_FL] | FL_WHITE : m[SR_FL] & ~FL_WHITE);
}

/* ---- the layer and the collision ------------------------------------------------------------------- */
static void ask_layer(int k)
{
    uint8_t *m = sr();
    Mm6x4Layer l = {0};
    l.top = 1; l.y = m[SR_FA]; l.topx = 1; l.top_x = m[SR_78];
    l.screen = 7;
    int n = 0, a = m[SR_9B] + 1, b = a + 48;
    if (a >= 3 && a <= 238) { Mm6x4Split s = {(uint8_t)a, 0, 192, 1, 0}; l.split[n++] = s; }
    if (n && b <= 238) { Mm6x4Split s = {(uint8_t)b, 1, 0, 0, 0}; l.split[n++] = s; }
    l.nsplit = (uint8_t)n;
    mm6x4_layer(k, &l);
}
/* F:$C6DB: on stage $0E while $46 != 0, a probe at y >= $60 looks up y + $79 */
static int probe(int x, int y)
{
    (void)x;
    uint8_t *m = sr();
    if (!(m[SR_FL] & FL_INIT) || y < 0x60) return y;
    int v = y + m[SR_OFF];
    return v > 239 ? 239 : v;
}
/* LA781: the split values from the head's position */
static void split_vars(const Obj *o)
{
    uint8_t *m = sr();
    int x = px(o->x) & 0xFF, y = px(o->y);
    m[SR_FA] = (uint8_t)(0xC8 - y);
    m[SR_78] = (uint8_t)(0x80 - x);
    m[SR_9B] = (uint8_t)(0xD7 - y);
    m[SR_OFF] = (uint8_t)(0xBF - m[SR_9B]);
}

/* ---- children ----------------------------------------------------------------------------------- */
static int child(Obj *o, int role, int x, int y)                 /* x, y world px */
{
    int s = en_spawn(o->stage, T_A0, x, y, 0);
    if (s < 0) return -1;
    W(O_PHASE + s, role); W(O_TIMER + s, 0); W(O_AUX + s, 0);
    en_run_now(s);
    return s;
}
/* fixed $EAF5: the spawn offset table entry i (x $EB62, y $EBBC, signed) */
static void offset_of(int i, int *dx, int *dy) { *dx = (int8_t)fx(0xEB62u + (unsigned)i); *dy = (int8_t)fx(0xEBBCu + (unsigned)i); }

static void ai_child(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    o->right = 0;
    switch (o->phase & 0xF0) {
    case R_UNDER: {                                               /* 02:$A7AA: at the head + 32 */
        if (R(O_TYPE + 8) == 0 || en_slot_kind(8) != T_A0 || R(O_PHASE + 8) >= P_KILLED) { o->fate = 2; return; }
        o->x = en_get_x(8); o->y = en_get_y(8) + (32 << 8);
        int w, h; b5w_shape_box(0xDD, &w, &h);
        o->hitbox = (uint8_t)en_hitbox(w, h);
        o->cls = (uint8_t)(0x60 | (b5w_contact(T_A1) & 0x0F));   /* row all 0, bit 6 set: every shot bounces */
        en_anim(o, 0x62, o->timer + 1, 1);
        break;
    }
    case R_BOOM: w5b_boom(o); return;                             /* $2F sub $42 + its pieces */
    case R_SLAM: {                                                /* $6D sub $5A: its anim once */
        int id = 0x5A;
        o->cls = 0;
        if (o->timer + 1 >= en_anim_len(o, id)) { o->fate = 2; return; }
        en_anim(o, id, o->timer + 1, 0);
        break;
    }
    default: o->fate = 2; return;
    }
    o->timer = o->timer < 255 ? o->timer + 1 : 255;
}

/* ---- the controller ------------------------------------------------------------------------------ */
static void set_sub(int sub) { sr()[SR_SUB] = (uint8_t)sub; sr()[SR_SUBN] = 0; }
/* MM5's "sub := s when the current anim reached phase 2" (the anim ticks after the AI: phase p shows from
 * frame p * d - 1 after the set, and the AI sees it the frame after) */
static int phase2(const Obj *o) { int len = en_anim_len(o, sr()[SR_SUB]), n = en_anim_frames(o, sr()[SR_SUB]);
                                  return n > 0 && len > 0 && sr()[SR_SUBN] >= 2 * (len / n); }
static void pick(Obj *o)                                          /* $A675: the patrol length */
{
    uint8_t *m = sr();
    int i = en_rng4_mix(0, 2, 2) & 3;                             /* $E6 = $E4 + $E6 (carry 0: traced) */
    m[SR_LEN_LO] = r02(0xA7D5u + (unsigned)i); m[SR_LEN_HI] = r02(0xA7D9u + (unsigned)i);
    o->vy = 0x200;                                                /* yvel 2.00 */
    o->phase = P_PATROL;
    TRACE("[press] frame %u pick %d: patrol %d frames\n", (unsigned)cyc_ring_frame, i, m[SR_LEN_LO] | m[SR_LEN_HI] << 8);
}
static void face_player(Obj *o)                                   /* F:$EC16 (ties: left) */
{
    int ppx, ppy; en_player_pos(&ppx, &ppy);
    sr()[SR_DIR] = px(o->x) < ppx ? 1 : 2;
}
static void hold(Obj *o)                                          /* $A719 */
{
    uint8_t *m = sr();
    if (m[SR_SUB] != 0x57 && phase2(o)) set_sub(0x57);
    if (m[SR_T98]) {
        if (--m[SR_T98] == 0) { m[SR_LEN_LO] = 0x20; m[SR_DIR] ^= 0x0C; }
        return;
    }
    o->y += (m[SR_DIR] & 4) ? o->vy : -o->vy;                     /* F:$EA86 */
    if (--m[SR_LEN_LO]) return;
    m[SR_T98] = 20;
    if (!(m[SR_DIR] & 8)) {                                       /* the bottom: the slam effect at y $80 */
        child(o, R_SLAM, px(o->x), 0x80);
        TRACE("[press] frame %u slam (head y %d, floor +%d)\n", (unsigned)cyc_ring_frame, px(o->y), px(o->y) - 24);
        return;
    }
    o->phase = P_PICK;                                            /* the top: the pick next frame, sub $56 */
    set_sub(0x56);
}
static void patrol(Obj *o)                                        /* $A69F */
{
    uint8_t *m = sr();
    if (m[SR_SUB] != 0x55 && phase2(o)) set_sub(0x55);
    if (!m[SR_T98]) { m[SR_T98] = 20; face_player(o); }
    int vx = b5w_code_xvel(0x5D);                                 /* the spawn code's speed (3.00) */
    if (vx < 0) vx = 0x300;
    if ((m[SR_DIR] & 3) == 0) {} else if (m[SR_DIR] & 1) o->x += vx; else o->x -= vx;
    int x = px(o->x) & 0xFF;
    if ((m[SR_DIR] & 1) ? x >= 0xC8 : x < 0x39) m[SR_DIR] ^= 3;
    --m[SR_T98];
    int len = (m[SR_LEN_LO] | m[SR_LEN_HI] << 8) - 1;
    m[SR_LEN_LO] = (uint8_t)len; m[SR_LEN_HI] = (uint8_t)(len >> 8);
    if (len & 0xFFFF) return;
    m[SR_DIR] = 8; m[SR_T98] = 50;                                /* the hold: 50 f, then the slam */
    o->phase = P_HOLD;
    set_sub(0x56);
    TRACE("[press] frame %u hold at x %d\n", (unsigned)cyc_ring_frame, x);
    hold(o);
}

/* the death: $AC (the pod) and $AD (the blackout tail) with the $30 spawner, run by the controller */
static void death(Obj *o)
{
    int k = o->stage;
    uint8_t *m = sr();
    if (o->phase == P_KILLED) {                                   /* 0A:$A000 (the next frame: the type change) */
        SOUND(0xF2);                                              /* clear_field: music $F0 */
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
            if (s != o->slot && R(O_TYPE + s)) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); }
        o->phase = P_DEAD; o->timer = 0; o->aux = 60;
        o->vy = 0x180;                                            /* the pod: yvel $01.80 up after 60 f */
        m[SR_FL] |= FL_POD; m[SR_BOOMS] = 0; m[SR_TAIL] = 0x80;
        m[SR_FL] &= (uint8_t)~FL_TAIL2;
        /* $AD's first frame: pal / CHR anims off, BG rows 1-3 black, the spawner */
        mm6x5_bg_chr(k, -1, -1, 0);
        static const uint8_t k_black[9] = {0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F};
        b5w_bg_rows(k, k_black);
        TRACE("[press] frame %u death ($AC / $AD)\n", (unsigned)cyc_ring_frame);
    }
    if (m[SR_FL] & FL_POD) {                                      /* 0A:$A03D: 60 f, then up until off the top */
        if (o->aux) --o->aux;                                     /* (the move starts on the frame it reaches 0) */
        if (!o->aux) { o->y -= o->vy; if (o->y < 0) { m[SR_FL] &= (uint8_t)~FL_POD; o->y = 8 << 8; W(0x0642, 0); } }   /* (the bar goes with the pod) */
    }
    /* the $30 spawner (1C:$90BA): a $2F every 16 f (sound $2C) at offset $19 + n, 5 of them */
    if (m[SR_BOOMS] < 5 && (o->timer & 15) == 0) {
        int dx, dy; offset_of(0x19 + m[SR_BOOMS], &dx, &dy);
        mm6_music_mm5_sfx(0x2C);
        int hx = (px(o->x) & ~0xFF) + ((0x80 - m[SR_78]) & 0xFF), hy = (0xC8 - m[SR_FA]) & 0xFF;   /* the head at the kill */
        child(o, R_BOOM, hx + dx, hy + dy);
        ++m[SR_BOOMS];
    }
    /* the $AD tail: the backdrop strobe 0A:$A2B1 every 8 f for 128 f, then 128 f */
    if (o->timer >= 1 && !(m[SR_FL] & FL_TAIL2)) {
        if (!(m[SR_TAIL] & 7)) {
            uint8_t c16[16];
            for (int i = 0; i < 16; ++i) c16[i] = R(0x0360 + i) & 0x3F;
            c16[0] = r0a(0xA2B1u + ((m[SR_TAIL] >> 3) & 1u)) & 0x3F;
            mm6x5_bg_set(k, c16, -1);
        }
        if (--m[SR_TAIL] == 0) { m[SR_FL] |= FL_TAIL2; m[SR_TAIL] = 0x80; }
    } else if (m[SR_FL] & FL_TAIL2) {
        if (m[SR_TAIL]) --m[SR_TAIL];
        if (!m[SR_TAIL] && b5w_player_standing() && b5w_player_free()) {   /* (MM5: player state 0) */
            o->phase = P_VICTORY; o->aux = 0xFF;
            SOUND(0x13);                                          /* the victory ($30 = $18, fanfare $11) */
            TRACE("[press] frame %u victory\n", (unsigned)cyc_ring_frame);
        }
    }
    if (o->timer < 255) ++o->timer;
}

static void controller(Obj *o)
{
    int k = o->stage;
    uint8_t *m = sr();
    if (b5w_moved_now(o)) return;
    o->right = 0;
    switch (o->phase) {
    case P_INIT:                                                  /* the list's $A0 */
        for (int i = 0; i < 15; ++i) m[i] = 0;
        m[SR_FL] = FL_INIT;
        set_sub(0x55);
        split_vars(o);
        o->phase = P_WAIT; o->timer = 0; o->aux = 0; o->vx = 0; o->vy = 0;
        if (o->slot != 8) { o->slot = b5w_to_slot8(o->slot); return; }
        break;
    case P_WAIT:                                                  /* $A61A boss_freeze: player state 0 */
        if (!b5w_player_free() || !b5w_player_standing()) break;
        b5w_lock_input(1);
        b5w_boss_music(k);
        o->phase = P_REDRAW; o->timer = 0;
        TRACE("[press] frame %u freeze, redraw screen 7\n", (unsigned)cyc_ring_frame);
        break;
    case P_REDRAW:                                                /* $A631: the redraw takes 16 frames */
        b5w_lock_input(1);
        if (++o->timer < 17) break;
        m[SR_FL] |= FL_LAYER;                                     /* split_on: mode 5, $9D = 0 */
        m[SR_CLK] = 0; m[SR_LVL] = 0x30;
        o->phase = P_FADE;
        TRACE("[press] frame %u split on\n", (unsigned)cyc_ring_frame);
        /* fall through: the fade's first step is this frame */
    case P_FADE:                                                  /* $A64D: fade_and_fill */
        b5w_lock_input(1);
        if (o->phase == P_FADE) {
            if (m[SR_CLK] & 3) break;
            fade_step(k, m[SR_LVL]);
            if (m[SR_LVL] >= 0x10) { m[SR_LVL] -= 0x10; break; }
            o->phase = P_FILL;
            b5w_start_bar(o);
        }
        /* fall through: the fill's first step is the same frame */
    case P_FILL: {
        b5w_lock_input(1);
        if (!b5w_fill_bar(o, m[SR_CLK])) break;
        const char *e = getenv("MM6_PRESS_HP");                   /* QA: a short fight */
        if (e && *e) { int v = atoi(e); if (v >= 1 && v <= 28) o->hp = v - 1; }
        b5w_lock_input(0);
        int s = child(o, R_UNDER, px(o->x), px(o->y) + 32);       /* $A1 (sub $62, shape $DD) */
        TRACE("[press] frame %u bar full: underside slot %d\n", (unsigned)cyc_ring_frame, s);
        pick(o);
        break;
    }
    case P_PICK: pick(o); break;
    case P_PATROL: patrol(o); split_vars(o); break;
    case P_HOLD: hold(o); if (o->phase == P_HOLD || o->phase == P_PICK) split_vars(o); break;
    case P_KILLED: case P_DEAD: death(o); break;
    case P_VICTORY:                                               /* state $18: the pose, then the teleport */
        b5w_lock_input(1);
        if (o->aux) { --o->aux; break; }
        o->phase = P_OUT;
        W(0x0642, 0);
        b5w_lock_input(0);
        w5b_beam_out();
        mm6_wily5_boss_down(k, 120);
        TRACE("[press] frame %u teleport out\n", (unsigned)cyc_ring_frame);
        break;
    default: break;
    }
    if (m[SR_FL] & FL_LAYER) { ask_layer(k); m[SR_CLK]++; }
    if (m[SR_SUBN] < 255) m[SR_SUBN]++;
    /* the hit target: shape 02:$A77C[sub] (bit 6 = shootable) */
    int st = o->phase;
    if (st >= P_PATROL && st <= P_HOLD) {
        int shape = r02(0xA77Cu + m[SR_SUB]), shoot = (shape & 0x40) != 0, w, h;
        b5w_shape_box(shape, &w, &h);
        o->hitbox = (uint8_t)en_hitbox(w, h);
        o->cls = (uint8_t)((shoot ? 0x10 : 0x60) | (b5w_contact(T_A0) & 0x0F));
        int r = b5w_hits(o, T_A0, B5W_PRESS, shoot);
        if (r == B5W_KILLED) {
            o->phase = P_KILLED; o->cls = 0; o->flash = 0;
            W(0x0640, 0);
            TRACE("[press] frame %u killed\n", (unsigned)cyc_ring_frame);
        }
        whiteout(k);
    } else if (st <= P_FILL) {
        int shape = r02(0xA77Cu + 0x55), w, h;                    /* the intro: contact only */
        b5w_shape_box(shape, &w, &h);
        o->hitbox = (uint8_t)en_hitbox(w, h);
        o->cls = (uint8_t)(0x60 | (b5w_contact(T_A0) & 0x0F));
        W(O_INBOX + o->slot, 0);
    } else {
        o->cls = 0; W(O_INBOX + o->slot, 0);
        if (st >= P_KILLED && m[SR_FL] & FL_WHITE) { m[SR_FL] &= (uint8_t)~FL_WHITE; }
    }
    if (o->hp > 0x7F) o->hp -= 0x100;
    if (st >= P_VICTORY) W(O_HP + 8, 0);
    /* the sprites: the head's sub, the pod (sub $59) after the death */
    if (st >= P_KILLED) {
        o->hidden = !(m[SR_FL] & FL_POD);
        if (!o->hidden) en_anim(o, 0x59, o->timer + 1, 1);
    } else {
        o->hidden = 0;
        en_anim(o, m[SR_SUB], m[SR_SUBN], 1);
    }
}

static void ai(Obj *o)
{
    if (o->stage != W5B_W3) { o->fate = 2; return; }
    if (o->phase >= R_UNDER && o->phase < 0xD0 && o->slot != 8) { ai_child(o); return; }
    controller(o);
}
AiFn w5b_press_ai(uint8_t type) { return type == T_A0 ? ai : NULL; }

/* the anims the $A0 kind shows (type whose anim bank holds it, sub, id) */
int w5b_press_kind(int k, int type, En5xAnim *extra, int cap)
{
    if (k != W5B_W3 || type != T_A0) return -1;
    static const uint8_t k_a0[][3] = { {T_A0, 0x55, 0x55}, {T_A0, 0x56, 0x56}, {T_A0, 0x57, 0x57}, {T_AC, 0x59, 0x59},
                                       {T_A1, 0x62, 0x62}, {T_6D, 0x5A, 0x5A}, {T_2F, 0x42, 0x42} };
    return w5b_put_anims(k_a0, (int)(sizeof k_a0 / sizeof k_a0[0]), extra, cap);
}
void w5b_press_frame(int k)
{
    if (k == W5B_W3) mm6x4_layer_probe(k, probe);                 /* (a registration, not state) */
}
