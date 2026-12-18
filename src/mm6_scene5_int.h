/* Internal to mm6_scene5.c / mm6_ending5.c: a small model of MM5's machine for its cutscene code.
 *
 * MM5's cutscene code (bank $17 at $8000: select centre, maps, Wily reveal; bank $0E at $A000: the
 * ending) is transcribed into C against a 2 KB copy of MM5's RAM (Q5.ram, MM5's own addresses: OAM
 * $0200, entities $0300-$05CF, palette $0600 / fade target $0620, PPU write buffer $0780 ...), with
 * MM5's fixed-bank routines (fades C3F1/C3EB, screen drawers DAFC/DB23, the entity renderer DF5E,
 * movement, sound queue EC5B) as C functions and frame_wait (FF22) as a return from a resumable
 * script (a protothread: Q5.pc, Q5.pc2 for the ending). At each frame m5_nmi() does what MM5's NMI
 * (fixed C000) does into a model of MM5's PPU: nametables Q5.ciram, palette, OAM, scroll, and the
 * MMC3 CHR registers it latches from $EA-$EF (MM5 has CHR ROM: the 8 KB pattern picture is rebuilt
 * from those banks for MM6's CHR RAM). Everything that changes is in Q5, the savestate record
 * "mm6.scene5". Addresses: MM5's (fixed bank $1E/$1F as F:$xxxx, others bank:$xxxx). */
#ifndef MM6_SCENE5_INT_H
#define MM6_SCENE5_INT_H
#include <stdint.h>

enum { M5_OFF, M5_PENDING, M5_RUN, M5_SELECT };

typedef struct {
    uint8_t ram[0x800];         /* MM5 RAM */
    uint8_t ciram[0x800];       /* MM5's nametables (MM5's mirroring) */
    uint8_t bank[6];            /* the MMC3 CHR registers MM5's NMI last wrote (R0-R5 = $EA-$EF) */
    uint8_t mir;                /* MMC3 mirroring: 0 vertical, 1 horizontal ($A000 / $2C) */
    uint8_t vaddr_hi;           /* unused (kept for the record's layout) */
    /* the picture MM5's last NMI set up */
    uint8_t oam[256], pal[32];
    uint8_t sx, sy, ctrl, mask, mode, line, irq_on, spl_x;
    uint8_t dirty_nt, dirty_chr;
    /* script */
    uint8_t phase, scene, arg, fin;
    uint16_t pc, pc2;
    uint8_t l[16], l2[16];      /* script locals kept across yields */
    uint32_t frames;
    uint8_t saved[9];           /* MM6 bytes restored at the end */
    uint8_t nsnd, snd[8];       /* MM5 sound ids for the mod's MM5 driver */
    uint8_t pad;                /* MM6 buttons this frame (ending: START returns) */
    uint8_t narm, arm[4];       /* the split armed at the last frame_end (line, nt, y, x) */
    uint16_t end_t;             /* ending: frames on the last screen */
} M5;
extern M5 Q5;

#define R5(a) (Q5.ram[(a) & 0x7FF])
#define W5(a, v) (Q5.ram[(a) & 0x7FF] = (uint8_t)(v))

/* MM5 RAM */
enum {
    Z_PAL_DIRTY = 0x18, Z_NT_DIRTY = 0x19, Z_COL_DIRTY = 0x1A, Z_FADING = 0x1B, Z_NT2_DIRTY = 0x1C,
    Z_JOY = 0x14, Z_STRIP = 0x1E, Z_BLOCK = 0x22, Z_SCREEN = 0x23, Z_STAGE = 0x26, Z_STAGE2 = 0x27,
    Z_MIRROR = 0x2C, Z_STATE = 0x30, Z_BOSS = 0x56, Z_MODE = 0x99, Z_LINE = 0x9B, Z_TICK = 0x9D,
    Z_OAMC = 0x9F, Z_SKIPMASK = 0xA9, Z_FRAME = 0x92, Z_BUSY = 0x95, Z_IRQ = 0x96,
    Z_BANK0 = 0xEA, Z_OFF = 0xF0, Z_PRG8 = 0xF5, Z_PRGA = 0xF6, Z_CAMS = 0xF9, Z_SY = 0xFA, Z_CAMX = 0xFC,
    Z_NTSEL = 0xFD, Z_MASK = 0xFE, Z_CTRL = 0xFF,
    E_TYPE = 0x300, E_XSUB = 0x318, E_X = 0x330, E_XS = 0x348, E_YSUB = 0x360, E_Y = 0x378, E_YS = 0x390,
    E_XV_S = 0x3A8, E_XV = 0x3C0, E_YV_S = 0x3D8, E_YV = 0x3F0, E_DIR = 0x420, E_SPAWN = 0x438,
    E_EHP = 0x450, E_T1 = 0x468, E_T2 = 0x480, E_V5 = 0x498, E_V6 = 0x4B0,
    E_FLAGS = 0x528, E_PHASE = 0x540, E_SUB = 0x558, E_TIMER = 0x570, E_PC_HI = 0x5A0, E_STUN = 0x5B8,
    PAL = 0x600, PAL_T = 0x620,
};

/* protothread yields: a frame of MM5 (frame_wait FF22). Use only directly in a script function body. */
#define M5_YIELD_(n) do { Q5.pc = (n); return; case (n):; } while (0)
#define M5_YIELD() M5_YIELD_(__COUNTER__ + 1)
#define M5_YIELD2_(n) do { Q5.pc2 = (n); return; case (n):; } while (0)
#define M5_YIELD2() M5_YIELD2_(__COUNTER__ + 1)

const uint8_t *m5_prg(unsigned bank8, unsigned addr);    /* MM5 PRG byte pointer (8 KB bank, CPU address) */
uint8_t m5_b(unsigned bank8, unsigned addr);
uint8_t m5_rd(unsigned addr);                             /* a CPU read as MM5 maps it ($F5 at $8000, $F6 at $A000) */
void m5_snd(uint8_t id);                                  /* queue_sound EC5D */
void m5_snd_param(uint8_t id);                            /* queue_sound_param EC5B */
void m5_oam_clear(unsigned from);                         /* C38F / C391 */
void m5_entity_clear(void);                               /* C39D */
void m5_scroll_reset(void);                               /* C3B8 */
void m5_render_off(void);                                 /* C2D1 */
void m5_render_on(void);                                  /* C2DB */
void m5_mirror(uint8_t v);                                /* FFB7 */
void m5_draw_screen(void);                                /* DAFC (rendering off) */
unsigned m5_draw_lag(void);                               /* frames MM5 loses to DAFC (NMIs inside it) */
void m5_strip(void);                                      /* DA47: one strip of DB23 */
void m5_flush(unsigned x);                                /* C29C: a write-buffer list, rendering off */
void m5_fill_nt(uint8_t hi, uint8_t tile, uint8_t attr);  /* C343 */
void m5_fade_step(void);                                  /* C3FE's body: one fade step (amount $0F) */
void m5_render(unsigned oam_from, int clear_from);        /* F34A / F36F / F391: OAM clear + DF5E */
void m5_set_sub(int x, uint8_t a);                        /* EA98 */
void m5_spawn_at(int x, int y, uint8_t a);                /* EAA4 */
void m5_move_dir_x(int x);                                /* EA65 */
void m5_move_dir_y(int x);                                /* EA86 */
void m5_move_up(int x);                                   /* E94A */
void m5_move_down(int x);                                 /* E92A */
void m5_move_left(int x);                                 /* E90C */
void m5_set_dir(int x, uint8_t y, uint8_t a);             /* F470 */
void m5_idle(void);                                       /* DB6C: palette / CHR animation (idle thread) */

/* C3F1 / C3EB: fade out / in, 4 frames a step: locals l[13..15] (a sub-script: l2) */
#define M5_FADE_(L, Y, start, step) do {                                             \
        L[15] = (start); L[14] = (step); W5(Z_FADING, R5(Z_FADING) + 1);              \
        for (;;) {                                                                    \
            W5(0x0F, L[15]); m5_fade_step();                                          \
            for (L[13] = 4; L[13]; --L[13]) Y();                                      \
            L[15] = (uint8_t)(L[15] + L[14]);                                         \
            if (L[15] == 0x50 || (L[15] & 0x80)) break;                               \
        }                                                                             \
        W5(Z_SKIPMASK, 0); W5(Z_FADING, R5(Z_FADING) - 1);                            \
    } while (0)
#define M5_FADE_OUT() M5_FADE_(Q5.l, M5_YIELD, 0x10, 0x10)
#define M5_FADE_IN() M5_FADE_(Q5.l, M5_YIELD, 0x30, 0xF0)
#define M5_FADE_OUT2() M5_FADE_(Q5.l2, M5_YIELD2, 0x10, 0x10)
#define M5_FADE_IN2() M5_FADE_(Q5.l2, M5_YIELD2, 0x30, 0xF0)
/* FF24: X frames (0 = 256), local l[12] */
#define M5_WAIT(x) do { Q5.l[12] = (uint8_t)(x); do M5_YIELD(); while (--Q5.l[12]); } while (0)
#define M5_WAIT2(x) do { Q5.l2[12] = (uint8_t)(x); do M5_YIELD2(); while (--Q5.l2[12]); } while (0)
/* DAFC with rendering off, then the frames its work costs MM5 (local l[11]) */
#define M5_DRAW_SCREEN_(L, Y) do { m5_draw_screen(); for (L[11] = (uint8_t)m5_draw_lag(); L[11]; --L[11]) Y(); } while (0)
#define M5_DRAW_SCREEN() M5_DRAW_SCREEN_(Q5.l, M5_YIELD)
#define M5_DRAW_SCREEN2() M5_DRAW_SCREEN_(Q5.l2, M5_YIELD2)
/* DB23: the screen strip by strip with rendering on, a frame each */
#define M5_DRAW_LIVE() do { W5(Z_STRIP, 0x80); do { m5_strip(); M5_YIELD(); } while (R5(Z_STRIP)); } while (0)
/* F363: entities drawn from OAM 4 (all cleared), then a frame */
#define M5_RENDER() do { m5_render(4, 0); M5_YIELD(); } while (0)
#define M5_RENDER2() do { m5_render(4, 0); M5_YIELD2(); } while (0)

/* mm6_ending5.c */
void m5_ending_start(void);
unsigned m5_ending_yields(void);
void m5_ending_step(void);
#endif
