/* [W5b] Mega Man 5's final scene on Wily 4 (crossover 75, MM5 stage $0F) after the capsule's death, in the stage as
 * MM5 plays it: MM5 player states $1C-$23 (1B:$8B64-$8EFF), Wily $BA (0D:$A09C), the cage / Dr. Light $B9 (0D:$A000,
 * the list's, screen $0A), the debris $C1 (0D:$A25D), the explosions $2F, the collapse picture (screen $0B in the
 * layer, IRQ mode 5) and the nametable patches (1B:$901F, 12 x 6 bytes: metatiles drawn by F:$D7DB), then C5's ending
 * through mm6_wily5_boss_down. Tables (the room palette 1B:$8FF3, explosion spots 1B:$9007, patches 1B:$901F,
 * metatiles (stage bank $AD00-$B100), spawn offsets F:$EB62 / $EBBC) are read from the player's MM5 ROM.
 *
 * MM5 frames (the capsule killed at K): K the walk to x $2C (state $1C); K+254 split off; K+374 the room switch
 * (palette, music $4A, the camera free to the right: MM6's $71 = 1); the walk to screen $0A x $80 (state $1D, music
 * $15, 256 f); the jump onto the cage ($1E); 120 f ($1F), screen $0B drawn, 12 explosions every 16 f; the collapse
 * picture comes down ($20, shake) until Wily has run off; 12 patches + debris every 8 f ($21); the walk off ($22);
 * 60 f, the picture -8 px / f to $50, 60 f ($23) -> the ending.
 *
 * The player: input locked; walks are MM6's own (the virtual pad held right / left, as mm6_boss4w_capsule.c), so his
 * speed is MM6's (MM5 walks at 1.30 px/f); the jump in state $1E is MM5's (yvel $06.A4 up, xvel $02.6A, gravity
 * $40, turning left at the top), its position written at the frame end.
 * Driver: a hidden $A5-kind object (role R_DIRECTOR, kept on the camera) runs the states (the pad has to be written
 * from an object AI, after the NMI's joypad read); the frame hook keeps the layer and the jump.
 * State: en_stage_ram() bytes on Wily 4 (SC_*; mm6_boss5w_wm5.c's bytes it does not use while its tail runs). */
#include "mm6_boss5w_w5b.h"
#include "mm6_crossover5.h"
#include "mm6_layer4.h"
#include "mm6_music.h"
#include "mm6_wily5.h"
#include "mm6_pose5.h"                                            /* [G2] MM5 player poses (G1) */
#include "mod_function_hooks.h"                                   /* [G2] the sprite order hook */
#include "cyc_core.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>

#define TRACE(...) do { if (w5b_tracing()) fprintf(stderr, __VA_ARGS__); } while (0)

enum { T_A5 = 0xA5, T_BA = 0xBA, T_B9 = 0xB9, T_C1 = 0xC1, T_01 = 0x01 };
enum { R_DIRECTOR = 0xB0, R_BOOM = 0x70, R_DEBRIS = 0xC0 };
/* stage RAM (Wily 4): mm6_boss5w_wm5.c's SR_FL (0, bit 0 = its layer), SR_PAGE (1), SR_FA / SR_78 (8 / 9, the
 * capsule's tail); the scene's: */
/* (while the capsule's tail runs, state $1C, the scene uses only bytes 3-7 and 14: its own 3 (SR_LVL, done with),
 * 4-7 (the machine's timers) and 14 (SR_SCENE: the tail's 120 frames handed over); 10-13 from the jump on) */
enum { SR_FL = 0, SR_PAGE = 1, SC_CLK = 2, SC_ST = 3, SC_T = 4, SC_T2 = 5, SC_T3 = 6, SC_FL = 7, SC_FA = 8, SC_78 = 9,
       SC_YVL = 10, SC_YVH = 11, SC_DIR = 12, SC_WAIT = 14 };
enum { FL_CAPLAYER = 1 };                       /* SR_FL bit 0: the capsule's layer (mm6_boss5w_wm5.c FL_LAYER) */
enum { SF_LAYER = 1, SF_FD = 2, SF_DONE = 8, SF_PAD = 0x10, SF_JUMPED = 0x20 };
enum { S_1C = 0x1C, S_1D, S_1E, S_1F, S_20, S_21, S_22, S_23, S_END };

static uint8_t *sr(void) { return en_stage_ram(); }
static uint8_t r1b(unsigned a) { return b5w_rd(0x1B, a); }
static uint8_t r0f(unsigned a) { return b5w_rd(0x0F, a); }
static uint8_t fx(unsigned a) { return b5w_rd(0x1F, a); }
static int on_w4(void) { return mm6_crossover_current() == W5B_W4; }
static int base_of(int screen)                                    /* world x of an MM5 screen of Wily 4 */
{
    int p = mm6_wily5_page_of(W5B_W4, screen);
    return p < 0 ? -1 : p * 256;
}
static int scr_x(int wx, int screen) { int b = base_of(screen); return b < 0 ? -1000 : wx - b; }
int w5b_scene_running(void) { return on_w4() && sr()[SC_ST] >= S_1C; }

static void pad(uint8_t held, uint8_t pressed)                   /* as mm6_boss4w_capsule.c */
{
    W(0x40, held); W(0x42, pressed); W(0x41, 0); W(0x43, 0);
    W(0x99, held & 0x0F); W(0x9A, pressed & 0x80); W(0x9E, 0);
}
static int live(uint8_t type)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) if (R(O_TYPE + s) && en_slot_kind(s) == type) return s;
    return -1;
}
static int spawn_boom(int k, int role, int x, int y)
{
    int s = en_spawn(k, T_A5, x, y, 0);
    if (s < 0) return -1;
    W(O_PHASE + s, role); W(O_TIMER + s, 0); W(O_AUX + s, 0);
    en_run_now(s);
    return s;
}

void w5b_scene_begin(int k, int wily_slot)
{
    (void)wily_slot;
    uint8_t *m = sr();
    m[SC_ST] = S_1C; m[SC_T] = 0; m[SC_T2] = 0; m[SC_T3] = 0; m[SC_FL] = 0; m[SC_WAIT] = 0;
    int s = en_spawn(k, T_A5, CAM_X + 128, 120, 0);               /* the director */
    if (s >= 0) { W(O_PHASE + s, R_DIRECTOR); W(O_TIMER + s, 0); W(O_AUX + s, 0); }
    W(0x05B1, 0x4C); W(0x05C8, 0x01);                             /* 0A:$A291: the player's xvel $01.4C */
    TRACE("[scene] frame %u state $1C (director slot %d)\n", (unsigned)cyc_ring_frame, s);
}

/* ---- the collapse picture (screen $0B in the layer, mode 5 from state $20) ---- */
static void ask_layer(int k)
{
    uint8_t *m = sr();
    Mm6x4Layer l = {0};
    l.top = 1; l.y = m[SC_FA]; l.topx = 1; l.top_x = m[SC_78];
    l.screen = 0x0B;
    Mm6x4Split s = {192, 0, 192, 1, 0};
    l.split[0] = s; l.nsplit = 1;
    mm6x4_layer(k, &l);
}

/* ---- the player's MM5 jump (state $1E) ---- */
static int player_x(void) { return R(O_XPAGE) * 256 + R(O_X); }
/* [G2] MM5's walk in the scene (F:$E8DE right / $E904 left at his walk speed $01.4C, 1.30 px/f measured in the MM5 port): the
 * player is moved here with the pad empty, so the timeline keeps MM5's 1.30 px/f (MM6's own walk was +9-11 f
 * late by $1E); returns the new x (whole pixels) */
static int walk5(int dir)
{
    int32_t xs = (int32_t)player_x() * 256 + R(O_XSUB) + (dir > 0 ? 0x14C : -0x14C);
    W(O_XPAGE, (uint8_t)(xs >> 16)); W(O_X, (uint8_t)(xs >> 8)); W(O_XSUB, (uint8_t)xs);
    W(O_FLAGS, dir > 0 ? (R(O_FLAGS) | 0x40) : (R(O_FLAGS) & ~0x40));
    return (int)(xs >> 8);
}
static void put_x(int x) { W(O_X, (uint8_t)x); W(O_XPAGE, (uint8_t)(x >> 8)); }
static void jump_frame(int k)
{
    uint8_t *m = sr();
    int yv = (int16_t)(m[SC_YVH] << 8 | m[SC_YVL]);              /* MM5: + = up */
    int32_t y = (int32_t)R(O_Y) * 256 + R(O_YSUB) - yv;
    int x = player_x();
    int32_t xs = (int32_t)x * 256 + R(O_XSUB);
    int dir = m[SC_DIR];
    if (dir & 1) xs += 0x26A; else if (dir & 2) xs -= 0x26A;
    yv -= 0x40; if (yv < -0x700) yv = -0x700;
    if (yv < 0 && (dir & 1)) dir = m[SC_DIR] = 2;                 /* 1B:$8C6B: falling -> left */
    int ny = (int)(y >> 8), nx = (int)(xs >> 8);
    int landed = 0;
    if (yv < 0 && ny + PLAYER_FEET < 240 && en_solid(en_tile(k, nx, ny + PLAYER_FEET))) {
        ny = ((ny + PLAYER_FEET) & ~15) - PLAYER_FEET; y = (int32_t)ny << 8; yv = 0; landed = 1;
    }
    W(O_XPAGE, (uint8_t)(xs >> 16)); W(O_X, (uint8_t)(xs >> 8)); W(O_XSUB, (uint8_t)xs);
    W(O_Y, (uint8_t)ny); W(O_YSUB, (uint8_t)y);
    W(O_VY, 0); W(O_VYSUB, 0); W(O_VX, 0); W(O_VXSUB, 0);
    m[SC_YVL] = (uint8_t)yv; m[SC_YVH] = (uint8_t)(yv >> 8);
    int cage = live(T_B9);
    if (cage >= 0 && !(dir & 1)) {                                /* the cage below him */
        int cx = nx - 0x14;
        W(O_XPAGE + cage, (uint8_t)(cx >> 8)); W(O_X + cage, (uint8_t)cx); W(O_Y + cage, (uint8_t)ny);
    }
    if (landed) {
        m[SC_FL] |= SF_JUMPED;
        m[SC_ST] = S_1F; m[SC_T] = 120; m[SC_T2] = 0;
        mm6_music_mm5_scene(0x4A);
        TRACE("[scene] frame %u landed at (%d, %d): state $1F\n", (unsigned)cyc_ring_frame, nx, ny);
    }
}

/* ---- the director (an $A5-kind object kept on the camera) ---- */
static void dim_rows13(int k)                                     /* 1B:$8CC7: BG rows 1 and 3 - $10 */
{
    uint8_t c16[16];
    for (int i = 0; i < 16; ++i) c16[i] = R(0x0360 + i) & 0x3F;
    for (int r = 1; r <= 3; r += 2)
        for (int i = 0; i < 4; ++i) { int v = c16[4 * r + i] - 0x10; c16[4 * r + i] = v < 0 ? 0x0F : (uint8_t)v; }
    mm6x5_bg_set(k, c16, -1);
}
static void director(Obj *o)
{
    int k = o->stage;
    uint8_t *m = sr();
    o->x = (int32_t)(CAM_X + 128) << 8; o->y = 120 << 8;
    o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
    int px_ = player_x(), walk = 0;
    switch (m[SC_ST]) {
    case S_1C: {                                                  /* walk to x $2C (screen 7), then the wait */
        int b = base_of(7), tx = b + 0x2C;
        pad(0, 0);
        if (!b5w_player_standing()) { mm6_pose5_show(7); break; }   /* [G2] 1B:$8B66: E7B7 airborne -> anim 7 */
        if (px_ != tx && !(m[SC_FL] & SF_PAD)) {                  /* [G2] anim 4, E8DE / E904 to $2C */
            mm6_pose5_show(4);
            int nx = walk5(px_ < tx ? 1 : -1); walk = 1;
            if ((px_ < tx) != (nx < tx) || nx == tx) { put_x(tx); m[SC_FL] |= SF_PAD; mm6_pose5_set(1); W(O_FLAGS, R(O_FLAGS) | 0x40); }
            break;
        }
        m[SC_FL] |= SF_PAD;
        mm6_pose5_set(1);                                         /* [G2] 1B:$8BB7: anim 1 */
        if (sr()[SR_FL] & FL_CAPLAYER) break;                     /* the capsule's tail: $99 != 0 */
        if (!m[SC_WAIT]) m[SC_WAIT] = 120;
        if (--m[SC_WAIT]) break;
        /* the room switch (1B:$8BC3): palette 1B:$8FF3, pal-anim $9A on row 3, music $4A, the bar off */
        uint8_t c16[16];
        for (int i = 0; i < 16; ++i) c16[i] = r1b(0x8FF3u + (unsigned)i) & 0x3F;
        mm6x5_bg_set(k, c16, -1);
        mm6x5_bg_anim(k, 3, 0x9A);
        W(0x0642, 0);
        mm6_music_mm5_scene(0x4A);
        W(0x71, 1);                                               /* the camera may scroll right (MM5 $2A = 3) */
        mm6_pose5_set(4);                                         /* [G2] 1B:$8BF8: anim 4 */
        m[SC_ST] = S_1D;
        TRACE("[scene] frame %u state $1D (room switch)\n", (unsigned)cyc_ring_frame);
        break;
    }
    case S_1D: {                                                  /* walk to screen $0A x $80, 256 f, the jump */
        int tx = base_of(0x0A) + 0x80;
        if (!(m[SC_FL] & SF_DONE)) {
            pad(0, 0);
            if (walk5(1) <= tx) { W(0x71, 1); mm6_pose5_show(4); walk = 1; break; }   /* [G2] E8DE, then x > $80 on screen $0A */
            put_x(tx);
            mm6_pose5_set(1);                                     /* [G2] 1B:$8C20: anim 1 */
            m[SC_FL] |= SF_DONE; m[SC_T] = 0; m[SC_T2] = 1;
            W(0x71, 0);                                           /* (MM5's camera stays on screen $0A) */
            mm6_music_mm5_scene(0x15);
            TRACE("[scene] frame %u at screen $0A x $80\n", (unsigned)cyc_ring_frame);
            break;
        }
        pad(0, 0);
        if (m[SC_T2]) { m[SC_T2] = 0; m[SC_T] = 0xFF; break; }    /* (256 f: $0468 0 -> dec) */
        if (--m[SC_T]) break;
        m[SC_FL] &= (uint8_t)~SF_DONE;
        m[SC_DIR] = 1; m[SC_YVL] = 0xA4; m[SC_YVH] = 0x06;
        mm6x5_bg_anim(k, 3, 0);                                   /* $05F3 = 0 */
        m[SC_ST] = S_1E; m[SC_T] = 0;
        pad(0, 0);
        mm6_pose5_set(7);                                         /* [G2] 1B:$8C51: anim 7 (the jump) */
        TRACE("[scene] frame %u jump (state $1E)\n", (unsigned)cyc_ring_frame);
        break;
    }
    case S_1E:
        pad(0, 0);
        if (!(++m[SC_T] & 7)) dim_rows13(k);
        break;
    case S_1F:                                                    /* 120 f, screen $0B, 12 explosions every 16 f */
        pad(0, 0);
        if (!(m[SC_FL] & SF_DONE)) {
            if (--m[SC_T]) break;
            mm6_pose5_set(0x1F);                                  /* [G2] 1B:$8D10: anim $1F */
            m[SC_FL] |= SF_DONE; m[SC_T2] = 0;
            TRACE("[scene] frame %u state $1F: screen $0B, explosions\n", (unsigned)cyc_ring_frame);
        }
        if (m[SC_T]++ & 0x0F) break;
        {
            int i = m[SC_T2], b = base_of(0x0A);
            spawn_boom(k, R_BOOM, b + r1b(0x9008u + (unsigned)i), r1b(0x9007u + (unsigned)i));
            m[SC_T2] = (uint8_t)(i + 2);
            if (m[SC_T2] != 0x18) break;
        }
        m[SC_FL] &= (uint8_t)~SF_DONE;
        m[SC_T] = m[SC_T2] = m[SC_T3] = 0; m[SC_FA] = 0; m[SC_78] = 0;
        m[SC_FL] |= SF_LAYER;
        m[SC_ST] = S_20;
        TRACE("[scene] frame %u state $20: the collapse\n", (unsigned)cyc_ring_frame);
        break;
    case S_20: {                                                  /* 1B:$8D7B */
        pad(0, 0);
        int v = (m[SC_T2] << 8 | m[SC_T]) + 0x40;
        if (v > 0x800) v = 0x800;
        m[SC_T] = (uint8_t)v; m[SC_T2] = (uint8_t)(v >> 8);
        int acc = (m[SC_FA] << 8 | m[SC_T3]) - v;
        if (acc < 0) { acc -= 0x1000; m[SC_FL] |= SF_FD; }
        m[SC_FA] = (uint8_t)(acc >> 8); m[SC_T3] = (uint8_t)acc;
        if (!(m[SC_FL] & SF_FD) || m[SC_FA] > 0x66) break;
        m[SC_FA] = 0x66;
        m[SC_78] = (uint8_t)(m[SC_CLK] & 2);                      /* the shake */
        mm6_pose5_show(0xC4);                                     /* [G2] 1B:$8DC7: anim $C4 (surprised) */
        if (live(T_BA) >= 0) break;
        m[SC_T] = 1; m[SC_T2] = 0; m[SC_T3] = 0; m[SC_78] = 0;
        mm6_music_mm5_scene(0x4A);
        m[SC_ST] = S_21;
        TRACE("[scene] frame %u state $21: Wily gone\n", (unsigned)cyc_ring_frame);
        break;
    }
    case S_21: {                                                  /* 1B:$8DEE */
        pad(0, 0);
        int acc = (m[SC_FA] << 8 | m[SC_T3]) + 0x40;
        if ((acc >> 8) > 0x6E) acc = 0x6E << 8;
        m[SC_FA] = (uint8_t)(acc >> 8); m[SC_T3] = (uint8_t)acc;
        if (--m[SC_T]) break;
        m[SC_T] = 8;
        unsigned i = m[SC_T2];
        int t = r1b(0x9022u + i), dy = r1b(0x9023u + i), dx = r1b(0x9024u + i), b = base_of(0x0A);
        mm6_music_mm5_sfx(0x2B);
        uint8_t tiles[4] = {r0f(0xAD00u + (unsigned)t), r0f(0xAE00u + (unsigned)t), r0f(0xAF00u + (unsigned)t), r0f(0xB000u + (unsigned)t)};
        en_put_cell(b + dx, dy, tiles, r0f(0xB100u + (unsigned)t) & 3);   /* F:$D7DB at the debris spot */
        int s = spawn_boom(k, R_DEBRIS, b + dx, 0xB2);            /* $C1 -> type $01 at y $B2, sub $42 */
        (void)s;
        m[SC_T2] = (uint8_t)(i + 6);
        if (m[SC_T2] != 0x48) break;
        mm6_pose5_set(4);                                         /* [G2] 1B:$8E7F: anim 4 */
        m[SC_ST] = S_22; m[SC_T] = 0;
        TRACE("[scene] frame %u state $22: the walk off\n", (unsigned)cyc_ring_frame);
        break;
    }
    case S_22:                                                    /* walk right until screen $0B; Light gone -> $23 */
        pad(0, 0);                                                /* [G2] 1B:$8E96: anim 4 / 7, E8DE until screen $0B */
        mm6_pose5_show(b5w_player_standing() ? 4 : 7);
        if (px_ < base_of(0x0A) + 0x100) { walk5(1); walk = 1; }
        if (live(T_B9) >= 0) break;
        m[SC_ST] = S_23; m[SC_T] = 60; m[SC_T2] = 60;
        TRACE("[scene] frame %u state $23\n", (unsigned)cyc_ring_frame);
        break;
    case S_23:                                                    /* 60 f, the picture down to $50, 60 f */
        pad(0, 0);
        if (m[SC_T] && --m[SC_T]) break;
        m[SC_FA] = (uint8_t)(m[SC_FA] - 8);
        if (m[SC_FA] > 0x50) break;
        m[SC_FA] = 0x50;
        if (--m[SC_T2]) break;
        m[SC_ST] = S_END;
        mm6_pose5_set(0);                                         /* [G2] */
        b5w_lock_input(0);
        mm6_wily5_boss_down(k, 1);                                /* (JMP 1B:$851C: the ending) */
        TRACE("[scene] frame %u the ending\n", (unsigned)cyc_ring_frame);
        break;
    default: pad(0, 0); break;
    }
    /* MM6's player is moved by walk5 with the pad empty, unlocked so MM6's scroll follows him (the lock parks him:
     * no scroll); he is parked while he waits and jumps */
    if (m[SC_ST] < S_END) b5w_lock_input(!walk);
}
static void ai_debris(Obj *o)                                     /* the $C1's type $01 sub $42, once */
{
    W(O_INBOX + o->slot, 0);
    o->cls = 0;
    if (o->timer + 1 >= en_anim_len(o, 0x42)) { o->fate = 2; return; }
    en_anim(o, 0x42, o->timer + 1, 0);
    o->timer = (o->timer + 1) & 0xFF;
}

/* ---- Wily ($BA, 0D:$A09C) ---- */
enum { W_FALL, W_WAIT1D, W_RUN, W_HOP, W_STAND, W_BEG, W_PACE, W_SNEAK0, W_SNEAK, W_FLEE, W_WHISTLE, W_GONE };
static const int8_t k_xs[2] = {-4, 4};
static int ppx_screen(void) { return R(O_X); }                    /* MM5 compares the player's in-screen x ($0330) */
static void ai_wily(Obj *o)
{
    int k = o->stage;
    uint8_t *m = sr();
    W(O_INBOX + o->slot, 0);
    o->cls = 0;
    int sub = 0x6E;
    switch (o->phase) {
    case W_FALL: {                                                /* jump out of the capsule to x $D4 (screen 7) */
        sub = 0x6C;
        o->x += o->vx; o->right = 0;
        int b = base_of(7);
        if (px(o->x) > b + 0xD4) o->x = (int32_t)(b + 0xD4) << 8;
        int vx = o->vx; o->vx = 0;
        int land = en_fall4(o, 12, 12, k_xs, 2) == 1 && px(o->y) > 0;
        o->vx = vx;
        if (land) { o->x = (int32_t)(b + 0xD4) << 8; o->vx = 0x14C; o->phase = W_WAIT1D; sub = 0x6E; }
        break;
    }
    case W_WAIT1D:                                                /* 0D:$A0D9 */
        if (m[SC_ST] != S_1D || ppx_screen() < 0x80) break;
        o->phase = W_RUN;
        /* fall through */
    case W_RUN:                                                   /* runs right (1.30) to screen $0A x $80, hops */
        sub = 0x6D; o->right = 1; o->x += 0x14C;
        if (scr_x(px(o->x), 0x0A) > 0x80) {
            o->x = (int32_t)(base_of(0x0A) + 0x80) << 8; o->vy = -0x400; o->phase = W_HOP;
        }
        break;
    case W_HOP: {
        sub = 0x6D; o->right = 1;
        int land = en_fall4(o, 12, 12, k_xs, 2) == 1;
        o->x += 0x14C;
        if (land) { o->phase = W_STAND; sub = 0x6E; o->right = 0; }
        break;
    }
    case W_STAND:                                                 /* 0D:$A140: the player at x >= $80 -> begging */
        o->right = 0;
        if (ppx_screen() >= 0x80 && m[SC_ST] >= S_1D) o->phase = W_BEG;
        break;
    case W_BEG:                                                   /* 0D:$A157: state $1F, 120 f */
        sub = 0x70;
        if (m[SC_ST] < S_1F) break;
        if (!o->timer) { o->timer = 120; break; }
        if (--o->timer) break;
        o->phase = W_PACE; o->aux = 1; o->timer = 0x30; sub = 0x6E;
        break;
    case W_PACE:                                                  /* 0D:$A191: paces at 1.00, turning every 48 f */
        if (m[SC_ST] == S_20 && o->timer == 0x30 && (o->aux & 1)) {
            o->phase = W_SNEAK0; o->timer = 60; o->right = 0;
            break;
        }
        o->right = o->aux & 1;
        o->x += (o->aux & 1) ? 0x100 : -0x100;
        if (--o->timer == 0) { o->aux ^= 3; o->timer = 0x30; }
        break;
    case W_SNEAK0:                                                /* 0D:$A1E3: the shake, 60 f */
        o->right = 0;
        if (m[SC_ST] < S_20 || !(m[SC_FL] & SF_FD) || m[SC_FA] != 0x66) break;
        if (--o->timer) break;
        o->phase = W_SNEAK; o->timer = 0;
        /* fall through */
    case W_SNEAK: {                                               /* 0D:$A1FE: tiptoes right on anim phase 0 */
        sub = 0x6F; o->right = 1;
        int len = en_anim_len(o, 0x6F), n = en_anim_frames(o, 0x6F), d = n > 0 ? len / n : 1;
        if (d < 1) d = 1;
        if ((o->timer / d) % (n > 0 ? n : 1) == 0) o->x += 0x80;
        o->timer = (o->timer + 1) & 0xFF;
        if (scr_x(px(o->x), 0x0A) < 0xCC) break;
        o->phase = W_FLEE;
        break;
    }
    case W_FLEE:                                                  /* 0D:$A227: runs at 1.50 to screen $0B */
        sub = 0x6D; o->right = 1; o->x += 0x180;
        if (scr_x(px(o->x), 0x0A) < 0x100) break;
        o->phase = W_WHISTLE; o->timer = 120; o->hidden = 1;
        break;
    case W_WHISTLE:                                               /* 120 f, the whistle ($30), 256 f */
        o->hidden = 1;
        if (--o->timer) return;
        mm6_music_mm5_sfx(0x30);
        o->phase = W_GONE; o->timer = 0;
        return;
    case W_GONE:
        o->hidden = 1;
        if (++o->timer >= 256) o->fate = 2;
        return;
    }
    o->hidden = px(o->y) < 0;
    if (!o->hidden) en_anim(o, sub, cyc_ring_frame & 0xFF, 1);
}

/* ---- the cage / Dr. Light ($B9, 0D:$A000; the list's, screen $0A) ---- */
static void ai_light(Obj *o)
{
    uint8_t *m = sr();
    W(O_INBOX + o->slot, 0);
    o->cls = 0;
    int sub = b5w_code_sub(0x72);
    if (o->stage != W5B_W4 || m[SC_ST] < S_1C) { o->hidden = 0; en_anim(o, sub, cyc_ring_frame & 0xFF, 1); return; }
    switch (o->phase) {
    case 0:                                                       /* the cage: 120 f after state $1F */
        if (m[SC_ST] < S_1F) break;
        o->phase = 1; o->timer = 120;
        /* fall through */
    case 1:
        if (--o->timer) break;
        o->phase = 2; o->aux = 2; o->timer = 0x20;
        /* fall through */
    case 2:                                                       /* Dr. Light: paces at 0.5 px/f */
        if (m[SC_ST] >= S_22) { o->phase = 3; break; }
        if (m[SC_ST] == S_20 && m[SC_78] != 0) { sub = 0x66; o->right = 1; break; }   /* (the shake: he looks) */
        sub = 0x67;
        o->right = o->aux & 1;
        o->x += (o->aux & 1) ? 0x80 : -0x80;
        if (--o->timer == 0) { o->aux ^= 3; o->timer = 0x20; }
        break;
    case 3: {                                                     /* walks right off at 1.30 */
        sub = 0x67; o->right = 1;
        static const int8_t xs[2] = {-4, 4};
        en_fall4(o, 12, 12, xs, 2);
        o->x += 0x14C;
        break;
    }
    }
    if (o->phase >= 2) sub = sub == b5w_code_sub(0x72) ? 0x67 : sub;
    en_anim(o, sub, cyc_ring_frame & 0xFF, 1);
}

/* ---- dispatch ---- */
static void ai_a5_scene(Obj *o)
{
    switch (o->phase & 0xF0) {
    case R_DIRECTOR: director(o); return;
    case R_DEBRIS: ai_debris(o); return;
    default: w5b_boom(o); return;
    }
}
int w5b_scene_role(Obj *o)                                        /* mm6_boss5w_wm5.c: an $A5-kind object of the scene */
{
    int r = o->phase & 0xF0;
    if (o->slot == 8 || (r != R_DIRECTOR && r != R_DEBRIS && !(r == R_BOOM && w5b_scene_running()))) return 0;
    ai_a5_scene(o);
    return 1;
}
AiFn w5b_scene_ai(uint8_t type)
{
    if (type == T_BA) return ai_wily;
    if (type == T_B9) return ai_light;
    return NULL;
}
/* [G2] 3F:E200: MM6 has built this frame's slot order at $07D9 (the pass reads it from $07D9[$16] down, its
 * order alternating by $F3 bit 0: the flicker). In the scene Wily ($BA) and Dr. Light ($B9) go to the front, so
 * the collapse's explosions ($2F / $C1), not they, drop out past eight sprites on a line; the rest keep MM6's order. */
static int on_order(uint16_t a)
{
    (void)a;
    if (cyc_mod_isolated() || mm6_crossover_current() != W5B_W4) return 0;
    uint8_t *m = sr();
    if (m[SC_ST] < S_1C || m[SC_ST] > S_END) return 0;
    uint8_t o[0x17], front[0x17]; int n = 0, f = 0;
    for (int y = 0x16; y >= 0; --y) {
        uint8_t sl = R(0x07D9 + y); int t = en_slot_kind(sl);
        if (t == T_BA || t == T_B9) front[f++] = sl; else o[n++] = sl;
    }
    if (!f) return 0;
    int y = 0x16;
    for (int i = 0; i < f; ++i) W(0x07D9 + y--, front[i]);
    for (int i = 0; i < n; ++i) W(0x07D9 + y--, o[i]);
    return 0;
}
__attribute__((constructor)) static void scene_register(void)
{
    if (!nes_mod_register_function_entry_plugin("mm6.b5w.order", 0xE200, on_order) ||
        !nes_mod_set_function_hook_enabled("mm6.b5w.order", 1))
        fprintf(stderr, "[scene] hook mm6.b5w.order not registered\n");
}
void w5b_scene_frame(int k)
{
    if (k != W5B_W4) return;
    uint8_t *m = sr();
    if (m[SC_ST] < S_1C || m[SC_ST] > S_END) return;
    m[SC_CLK]++;
    if (m[SC_ST] == S_1E) jump_frame(k);
    if (m[SC_ST] >= S_1D) mm6x5_bg_chr(k, 0xBC, 0xBE, -1);       /* (MM5 keeps $EA / $EB through the scene) */
    if ((m[SC_FL] & SF_LAYER) && (m[SC_FL] & SF_FD)) ask_layer(k);
}
int w5b_scene_kind(int k, int type, En5xAnim *extra, int cap)
{
    if (k != W5B_W4) return -1;
    if (type == T_BA) {
        static const uint8_t a[][3] = { {T_BA, 0x6C, 0x6C}, {T_BA, 0x6D, 0x6D}, {T_BA, 0x6E, 0x6E}, {T_BA, 0x6F, 0x6F}, {T_BA, 0x70, 0x70} };
        return w5b_put_anims(a, 5, extra, cap);
    }
    if (type == T_B9) {
        static const uint8_t a[][3] = { {T_B9, 0x66, 0x66}, {T_B9, 0x67, 0x67} };
        return w5b_put_anims(a, 2, extra, cap);
    }
    return -1;
}
int w5b_scene_types(int k, En5xType *out, int cap)
{
    if (k != W5B_W4) return 0;
    static const uint8_t t[][2] = { {T_BA, 7}, {T_BA, 8}, {T_BA, 0x0A}, {T_A5, 8}, {T_A5, 0x0A} };
    int n = 0;
    for (unsigned i = 0; i < sizeof t / sizeof t[0] && n < cap; ++i) { out[n].type = t[i][0]; out[n].screen = t[i][1]; ++n; }
    return n;
}
