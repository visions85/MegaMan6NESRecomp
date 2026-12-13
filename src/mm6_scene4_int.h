/* Internal to mm6_scene4.c / mm6_ending4.c: a small model of MM4's machine for its cutscene code.
 *
 * MM4's cutscene code (bank $39 maps and saucer, bank $1B ending) is transcribed into C against a
 * 2 KB copy of MM4's RAM (Q4.ram, MM4's own addresses: OAM $0200, entities $0300-$05CF, palette
 * $0600 / fade target $0620, PPU write buffer $0780 ...), with MM4's fixed-bank routines (fades,
 * OAM clear, visual-set loader, nametable column streamer, the entity animation / sprite renderer,
 * sound queue) as C functions and frame_wait as a return from a resumable script (a protothread:
 * Q4.pc is where the script resumes). At each frame m4_nmi() does what MM4's NMI does (OAM DMA,
 * nametable buffer / column, palette, scroll, PPUCTRL / PPUMASK, sound queue) into a model of
 * MM4's PPU (nametables Q4.ciram, CHR RAM Q4.chr: MM4 has no CHR ROM); the host hands the picture
 * to MM6. Everything that changes is in Q4, the savestate record "mm6.scene4". */
#ifndef MM6_SCENE4_INT_H
#define MM6_SCENE4_INT_H
#include <stdint.h>

enum { M4_OFF, M4_PENDING, M4_RUN, M4_SELECT };

typedef struct {
    uint8_t ram[0x800];         /* MM4 RAM */
    uint8_t ciram[0x800];       /* MM4's nametables (MM4's mirroring) */
    uint8_t chr[0x2000];        /* MM4's CHR RAM */
    uint8_t mir;                /* MMC3 mirroring: 0 vertical, 1 horizontal ($A000) */
    /* the picture MM4's last NMI set up */
    uint8_t oam[256], pal[32];
    uint8_t sx, sy, ctrl, mask, mode, line, irq_on;
    uint8_t dirty_nt, dirty_chr;
    /* script */
    uint8_t phase, scene, arg, fin;
    uint16_t pc, pc2;
    uint8_t l[16], l2[16];      /* script locals kept across yields */
    uint32_t frames;
    uint8_t saved[9];           /* MM6 bytes restored at the end */
    uint8_t nsnd, snd[8];       /* MM4 sound ids for the mod's MM4 driver */
    uint8_t pad;                /* MM6 buttons this frame (ending: START returns) */
    uint8_t narm, arm[4];       /* the split armed at the last frame_end (line, nt, y, x) */
    uint16_t fw_t;              /* ending: frames since the fireworks started */
} M4;
extern M4 Q4;

#define R4(a) (Q4.ram[(a) & 0x7FF])
#define W4(a, v) (Q4.ram[(a) & 0x7FF] = (uint8_t)(v))

/* MM4 RAM (include/zeropage.inc, constants.inc) */
enum {
    Z_PAL_DIRTY = 0x18, Z_NT_DIRTY = 0x19, Z_COL_DIRTY = 0x1A, Z_JOY = 0x14, Z_JOYH = 0x16,
    Z_STAGE = 0x22, Z_SCREEN = 0x2A, Z_COL = 0x24, Z_ATTR_I = 0x29,
    Z_TICK = 0x95, Z_SLOT = 0x96, Z_OAMC = 0x97, Z_SKIP = 0x9A, Z_IRQ_EN = 0x9B,
    Z_FRAME = 0x92, Z_AA = 0xAA, Z_A9 = 0xA9,
    Z_QUICK = 0xEA, Z_MODE = 0xF0, Z_LINE = 0xF1, Z_CAMS = 0xF9, Z_SY = 0xFA, Z_CAMX = 0xFC, Z_CAMH = 0xFD,
    Z_MASK = 0xFE, Z_CTRL = 0xFF,
    E_TYPE = 0x300, E_XSUB = 0x318, E_X = 0x330, E_XS = 0x348, E_YSUB = 0x360, E_Y = 0x378, E_YS = 0x390,
    E_XV_S = 0x3A8, E_XV = 0x3C0, E_YV_S = 0x3D8, E_YV = 0x3F0, E_DIR = 0x420, E_SPAWN = 0x438,
    E_EHP = 0x450, E_HP = 0x468, E_V5 = 0x480, E_V6 = 0x498, E_ANG = 0x4B0, E_V1 = 0x4C8, E_V2 = 0x4E0,
    E_FLAGS = 0x528, E_PHASE = 0x540, E_SUB = 0x558, E_V3 = 0x570, E_PC_HI = 0x5A0, E_STUN = 0x5B8,
    PAL = 0x600, PAL_T = 0x620,
};

/* protothread yields: a frame of MM4 (frame_wait). Use only directly in a script function body. */
#define M4_YIELD_(n) do { Q4.pc = (n); return; case (n):; } while (0)
#define M4_YIELD() M4_YIELD_(__COUNTER__ + 1)
#define M4_YIELD2_(n) do { Q4.pc2 = (n); return; case (n):; } while (0)
#define M4_YIELD2() M4_YIELD2_(__COUNTER__ + 1)

const uint8_t *m4_prg(unsigned bank8, unsigned addr);    /* MM4 PRG byte pointer (8 KB bank, CPU address) */
uint8_t m4_b(unsigned bank8, unsigned addr);
void m4_snd(uint8_t id);                                  /* queue_sound F6BE */
void m4_snd_param(uint8_t id);                            /* queue_sound_param F6BC */
void m4_oam_clear(void);                                  /* C421 */
void m4_entity_clear_all(void);                           /* C438 */
void m4_disable_rendering(void);                          /* C369 */
void m4_enable_rendering(void);                           /* C373 */
void m4_visuals(uint8_t x);                               /* stage_init_visuals DA05 (rendering off) */
unsigned m4_visual_lag(uint8_t x);                        /* frames MM4 loses to that copy (NMIs inside it) */
/* stage_init_visuals with rendering off, then the frames its copy costs MM4 (l[11]) */
#define M4_VISUALS(x) do { m4_disable_rendering(); m4_visuals(x);                          \
        for (Q4.l[11] = (uint8_t)m4_visual_lag(x); Q4.l[11]; --Q4.l[11]) M4_YIELD();      \
        m4_enable_rendering(); } while (0)
void m4_nt_column(void);                                  /* nametable_write_setup CFB1 */
unsigned m4_layout_ptr(uint8_t screen);                   /* L_D2CE: screen layout pointer (stage | $20 bank) */
void m4_decode_metatiles(unsigned lay);                   /* L_D17F: block $29 -> $06C0 tiles, $10 attr */
void m4_menu_reset(void);                                 /* 39:L_85AD */
void m4_fade_step(void);                                  /* C462: one fade step (amount in $0F) */
void m4_entity_tick(void);                                /* DB3A: entity anim + sprites (before frame_wait) */
void m4_set_sub(int x, uint8_t a);                        /* entity_set_subtype F446 */
void m4_init_pos(int x, int y, uint8_t a);                /* entity_init_pos F452 */
void m4_deactivate(int y);                                /* entity_deactivate_y FCCF */
void m4_fill_nt(uint8_t hi, uint8_t tile, uint8_t attr);  /* ppu_fill_nametable C3D5 (rendering off) */
void m4_ppu_write(unsigned a, uint8_t v);                 /* a PPU data write with rendering off */

/* palette_fade_out / palette_fade_in (C457 / C451), 4 steps of 4 frames: locals l[13..15]. As in
 * MM4 fade-in ends with X = $F0, which L_83E8 uses (see there). */
#define M4_FADE(start, step) do {                                                    \
        Q4.l[15] = (start); Q4.l[14] = (step);                                        \
        do {                                                                          \
            W4(0x0F, Q4.l[15]); m4_fade_step();                                       \
            for (Q4.l[13] = 4; Q4.l[13]; --Q4.l[13]) M4_YIELD();                      \
            Q4.l[15] = (uint8_t)(Q4.l[15] + Q4.l[14]);                                \
        } while (Q4.l[15] != 0x50 && !(Q4.l[15] & 0x80));                            \
        W4(0x64, 0);                                                                  \
    } while (0)
#define M4_FADE_OUT() M4_FADE(0x10, 0x10)
#define M4_FADE_IN() M4_FADE(0x30, 0xF0)
/* frame_wait_x (FF15): X frames (0 = 256), local l[12] */
#define M4_WAIT(x) do { Q4.l[12] = (uint8_t)(x); do M4_YIELD(); while (--Q4.l[12]); } while (0)
/* entity_tick_save_banks (FCE7) with oam_cursor already set: OAM clear, entities, frame */
#define M4_ETICK() do { m4_oam_clear(); m4_entity_tick(); W4(Z_SKIP, 0); M4_YIELD(); W4(Z_SKIP, R4(Z_SKIP) + 1); } while (0)

/* the same macros for a sub-script (mm6_ending4.c) that resumes through Q4.pc2 */
#define M4_FADE2(start, step) do {                                                   \
        Q4.l2[15] = (start); Q4.l2[14] = (step);                                      \
        do {                                                                          \
            W4(0x0F, Q4.l2[15]); m4_fade_step();                                      \
            for (Q4.l2[13] = 4; Q4.l2[13]; --Q4.l2[13]) M4_YIELD2();                  \
            Q4.l2[15] = (uint8_t)(Q4.l2[15] + Q4.l2[14]);                             \
        } while (Q4.l2[15] != 0x50 && !(Q4.l2[15] & 0x80));                           \
        W4(0x64, 0);                                                                  \
    } while (0)
#define M4_FADE_OUT2() M4_FADE2(0x10, 0x10)
#define M4_FADE_IN2() M4_FADE2(0x30, 0xF0)
#define M4_WAIT2(x) do { Q4.l2[12] = (uint8_t)(x); do M4_YIELD2(); while (--Q4.l2[12]); } while (0)
#define M4_ETICK2() do { m4_oam_clear(); m4_entity_tick(); W4(Z_SKIP, 0); M4_YIELD2(); W4(Z_SKIP, R4(Z_SKIP) + 1); } while (0)

/* mm6_ending4.c */
void m4_ending_start(void);
unsigned m4_ending_yields(void);
void m4_ending_step(void);
#endif
