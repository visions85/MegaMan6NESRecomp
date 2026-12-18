/* MM5's endgame cutscenes in the crossover (mm6_scene5.h): the select page's centre flash and
 * picture, the Dark Man castle map, Wily's reveal after Dark Man 4 and the Wily castle map (MM5 bank
 * $17 at $8000), and the host for the ending (mm6_ending5.c, bank $0E). C5 owns this file.
 * Research: tools/crossover/mm5/MM5_ENDGAME_STAGES.md section 5; design WILY5_DESIGN.md "Cutscenes".
 * The pattern is MM4's (mm6_scene4.c): MM5 runs MM4's engine.
 *
 * How it runs. The castle flow (S5's mm6_wily5.c) calls mm6_scene5_begin(scene, arg) and sets
 * $F0 = 4, so MM6 runs CDBD (its castle-map screen, 3B:BA9D). mm6_scene2.c's hook at 3B:BB4C asks
 * mm6_scene5_on_map(): the screen is taken over (MM6's bytes saved, "return" pushed to BB4E so MM6
 * continues at BB4F: LDA #$F0 / JSR C5F6). Its hook at 3E:C5F6 (from BB51) asks
 * mm6_scene5_on_wait(): one MM5 frame runs per MM6 frame wait (the return address is put back to
 * BB4E), and when the scene ends the return becomes BB9D, so MM6 RTSes out of the map routine and
 * CD49 loads the stage the castle flow chose ($51). After the ending, mm6_ending2.c's hook at
 * 3E:CDC0 asks mm6_scene5_on_select(): MM6's stage select (CD41) on the MM5 page. No new hooks.
 *
 * The MM5 side is a model of MM5's machine (mm6_scene5_int.h): MM5's code transcribed into C
 * against a copy of MM5's RAM; its fixed-bank routines and NMI as C functions. Every asset (screens
 * from pseudo-stage $10's layouts and Dark Man 4's screen 6, CHR banks, palettes, sprite lists, path
 * dots, marker frames, text, the saucer's script, entity animations, music ids) is read from the MM5
 * ROM at run time; addresses are MM5's (bank $17 at $8000 unless named; F: = fixed banks $1E/$1F at
 * $C000). MM5 has CHR ROM: the NMI's bank registers ($EA-$EF -> MMC3 R0-R5) pick the 8 KB picture
 * that goes to MM6's CHR RAM.
 *
 * Sound: MM5's queue ($DC-$E3) goes to the mod's MM5 driver (mm6_music_mm5_scene). MM6 is asked for
 * its silent track $1A when a scene starts. */
#include "mm6_scene5.h"
#include "mm6_scene5_int.h"
#include "mm6_scene1.h"
#include "mm6_crossover.h"
#include "mm6_crossover5.h"
#include "mm6_music.h"
#include "mm6_select.h"
#include "mm6_save.h"
#include "mm6_layer4.h"
#include "cyc_core.h"
#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_runtime.h"
#include "mod_savestate.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))

M5 Q5;
static int s_on;
static int dbg(void) { static int d = -1; if (d < 0) { const char *e = getenv("MM6_SCENE5_DEBUG"); d = e && *e ? 1 : 0; } return d; }

/* ---- MM5 labels (bank $17 at $8000 unless named) ---------------------------------------------- */
enum {
    A_MAP_CHR     = 0x9822,             /* L968A: per map (y 0 Dark Man, $12 Wily): R0, R1, 16 BG colours */
    A_MAP_SPAL    = 0x9846,             /* L968A: 16 sprite colours (both maps) */
    A_SPAL01      = 0x9856,             /* L96BB: sprite palettes 0-1 */
    A_MAP_OAM     = 0x985E,             /* L96CA: map sprites */
    A_PATH_PAL    = 0x98B6,             /* L97A3: the map palette once the path is shown (32) */
    A_SAUCER_SUB  = 0x98D5,             /* L9389: saucer part anims (slots 1, 2) */
    A_SAUCER_Y    = 0x98D7,             /* L9389: saucer part y */
    A_BOX_CLEAR   = 0x98DA,             /* L976F: text box clear records, $5C bytes */
    A_SAUCER_PATH = 0x9935,             /* L9508: saucer script: dir, ?, frames, phase (4 bytes a step) */
    A_LEG_LO      = 0x99D6,             /* L97A3 / L97EA: path legs (count, sprite bytes) */
    A_LEG_HI      = 0x99DE,
    A_MARK        = 0x9B22,             /* L9601: marker (OAM offset, frame list) by stage * 2 */
    A_MARK_N      = 0x9B42,             /* L961A: frames per list, frame index, sprite counts and tiles */
    A_MARK_F      = 0x9B43,
    A_MARK_C      = 0x9B50,
    A_MARK_T      = 0x9B51,
    A_MARK_A      = 0x9B52,
    A_TEXT_LO     = 0x9B7A,             /* L96DB: Wily's three messages */
    A_TEXT_HI     = 0x9B7D,
    A_CENTRE_NT   = 0x8E8F,             /* L8AF1: the centre's nametable patch (Dark Man's face) */
    A_CENTRE_OAM  = 0x8EB1,             /* L8AF1: its 8 sprites -> OAM $0220 */
    A_SEL_SET     = 0x8B74,             /* L89FC: select CHR banks (6) and palette (32), y = $26 */
    A_SEL_OAM     = 0x8C96,             /* L8A29: select sprites, y = $10, $E4 bytes */
};
enum { F_ANIM_BANK = 0xE33B, F_DIR_A = 0xED4B, F_DIR_V = 0xF49E, F_DIR_W = 0xF4EE,
       F_PAL_SPR01 = 0xD4B2, F_PAL_SPR23 = 0xD4BA, F_BLOCKMASK = 0xF2B2, F_BLOCKROW = 0xF2C2,
       F_W3_BANK = 0xD793, F_PA_SLOT = 0xDD01, F_PA_N = 0xDD21, F_PA_D = 0xDD22, F_PA_F = 0xDD23,
       F_PA_COL = 0xDC26, F_CA_SLOT = 0xDDB3, F_CA_N = 0xDDBB, F_CA_D = 0xDDBC, F_CA_REG = 0xDDBD,
       F_CA_BANK = 0xDDBE, F_ATTR_ROW = 0xDAF8, F_QUAD = 0xD78B };

/* MM6 RAM driven while a scene runs (restored at the end), as mm6_scene4.c */
enum { M_FB = 0xFB, M_FC = 0xFC, M_FA = 0xFA, M_F7 = 0xF7, M_F9 = 0xF9, M_F8 = 0xF8, M_F4 = 0xF4, M_FD = 0xFD,
       M_SY = 0x069C, M_SX = 0x069D };
static const uint16_t k_saved[9] = {M_FB, M_FC, M_FA, M_F7, M_F9, M_F8, M_F4, M_SY, M_SX};

/* ---- ROM access ------------------------------------------------------------------------------ */
const uint8_t *m5_prg(unsigned bank8, unsigned addr)
{
    const uint8_t *p = mm6_crossover_mm5();
    if (!p) return NULL;
    if (addr >= 0xC000) bank8 = addr >= 0xE000 ? 0x1F : 0x1E;
    return p + (bank8 & 0x1F) * 0x2000u + (addr & 0x1FFFu);
}
uint8_t m5_b(unsigned bank8, unsigned addr) { return m5_prg(bank8, addr)[0]; }
static uint8_t b17(unsigned a) { return m5_b(0x17, a); }
static uint8_t bf(unsigned a) { return m5_b(0x1F, a); }             /* fixed banks */
uint8_t m5_rd(unsigned a)
{
    a &= 0xFFFF;
    if (a < 0x800) return R5(a);
    if (a >= 0xC000) return bf(a);
    return m5_b(a < 0xA000 ? R5(Z_PRG8) : R5(Z_PRGA), a);
}
static uint8_t chr_rom(unsigned bank1k, unsigned off) { return mm6_crossover_mm5()[MM5_PRG_SIZE + (bank1k & 0xFF) * 0x400u + (off & 0x3FF)]; }

/* ---- MM5's routines on the RAM model --------------------------------------------------------- */
void m5_snd(uint8_t id)                                  /* queue_sound EC5D */
{
    uint8_t x = R5(0xDA);
    if (R5(0xDC + x) != 0x88) return;
    W5(0xDC + x, id);
    W5(0xDA, (x + 1) & 7);
}
void m5_snd_param(uint8_t id) { W5(0xD9, id); m5_snd(id); }
void m5_oam_clear(unsigned from)                         /* C38F (from 0) / C391 */
{
    unsigned x = from & 0xFF;
    do { W5(0x200 + x, 0xF8); x = (x + 4) & 0xFF; } while (x);
}
void m5_entity_clear(void)                               /* C39D */
{
    for (int x = 0x17; x > 0; --x) { W5(E_TYPE + x, 0); W5(E_PC_HI + x, 0); W5(E_STUN + x, 0); W5(E_EHP + x, 0); W5(E_SPAWN + x, 0xFF); }
    W5(0x74, 0);
}
void m5_scroll_reset(void)                               /* C3B8 */
{
    static const uint8_t z[] = {Z_MODE, 0x46, 0x78, 0x79, 0x7A, 0x7B, Z_SY, 0xFB, Z_CAMX, Z_NTSEL};
    for (unsigned i = 0; i < sizeof z; ++i) W5(z[i], 0);
    W5(Z_LINE, 0x88);
    for (int y = 0x3F; y >= 0; --y) W5(0x680 + y, 0);
    W5(0x58, 0); W5(0x57, 0x50);
    if (R5(Z_STAGE) == 0x0A) W5(0x43, 0);
}
static void vars_clear(void)                             /* F3F2 */
{
    uint8_t s0 = R5(0x30), s1 = R5(0x2D), s2 = R5(0x2E), s3 = R5(0x32), s4 = R5(0x50);
    for (int y = 0x0F; y >= 0; --y) { W5(0x30 + y, 0); W5(0x50 + y, 0); }
    static const uint16_t z[] = {0x25, 0xAF, 0x52, 0x43, Z_CAMX, Z_NTSEL, Z_SY, 0xFB, 0x5F0, 0x5F1, 0x5F2, 0x5F3, 0x5D0, 0x2D, 0x2E, 0x2F};
    for (unsigned i = 0; i < sizeof z / sizeof z[0]; ++i) W5(z[i], 0);
    for (int y = 0x3F; y >= 0; --y) { W5(0x6C0 + y, 0); if (y < 0x1F) W5(0x680 + y, 0); }
    W5(0x30, s0);
    if (s0 == 0x16 || s0 == 0x17) { W5(0x2D, s1); W5(0x2E, s2); W5(0x32, s3); W5(0x50, s4); }
}
void m5_render_off(void) { W5(Z_OFF, R5(Z_OFF) + 1); W5(Z_MASK, 0); Q5.mask = 0; }
void m5_render_on(void) { W5(Z_OFF, R5(Z_OFF) - 1); W5(Z_MASK, 0x18); Q5.mask = 0x18; }
void m5_mirror(uint8_t v) { W5(Z_MIRROR, v); if (Q5.mir != (v & 1)) { Q5.mir = v & 1; Q5.dirty_nt = 1; } }

void m5_fade_step(void)                                  /* C3FE's body */
{
    uint8_t skip = R5(Z_SKIPMASK);
    for (int y = 0x1F; y >= 0; --y) {
        if ((y & 3) == 3) {
            int c = skip & 1; skip >>= 1;
            if (c) { y -= 3; continue; }
        }
        uint8_t v = (uint8_t)(R5(PAL_T + y) - R5(0x0F));
        W5(PAL + y, (v & 0x80) ? 0x0F : v);
    }
    W5(0x610, R5(0x600));
    W5(Z_PAL_DIRTY, 0xFF);
}

/* the PPU as MM5's code writes it with rendering off (or from its NMI) */
static void ppu_write(unsigned a, uint8_t v)
{
    a &= 0x3FFF;
    if (a >= 0x3F00) { Q5.pal[a & 0x1F] = v; if (!(a & 3)) Q5.pal[(a & 0x1F) ^ 0x10] = v; return; }
    if (a < 0x2000) return;                              /* CHR ROM */
    unsigned n = (a >> 10) & 3, page = Q5.mir ? n >> 1 : n & 1;
    if (Q5.ciram[page * 0x400 + (a & 0x3FF)] != v) { Q5.ciram[page * 0x400 + (a & 0x3FF)] = v; Q5.dirty_nt = 1; }
}
static void flush_list(unsigned x, unsigned inc)         /* C29C (inc 1) / the column flush (inc 32) */
{
    while (x < 0x80 && !(R5(0x780 + x) & 0x80)) {
        unsigned a = (unsigned)R5(0x780 + x) << 8 | R5(0x781 + x);
        int y = R5(0x782 + x);
        do { ppu_write(a, R5(0x783 + x)); a += inc; ++x; } while (--y >= 0);
        x += 3;
    }
}
void m5_flush(unsigned x) { flush_list(x, 1); }
void m5_fill_nt(uint8_t hi, uint8_t tile, uint8_t attr)  /* C343 (a nametable: tiles, then attributes) */
{
    unsigned a = (unsigned)hi << 8;
    for (unsigned i = 0; i < 0x3C0; ++i) ppu_write(a + i, tile);
    for (unsigned i = 0x3C0; i < 0x400; ++i) ppu_write(a + i, attr);
}

/* ---- the screen decoder (F:D6C0-D7DA, D95D, DA08-DAF7, DAFC, DB23) ------------------------------ */
static void layout_ptr(uint8_t screen)                   /* D7A3: $20/$21 <- stage bank $26 $A900[screen] */
{
    W5(Z_PRGA, R5(Z_STAGE));
    uint8_t y = screen >= 0x80 ? 0 : screen;
    uint8_t id = m5_rd(0xA900 + y);
    W5(0x47, y);
    unsigned p = 0xB600 + (unsigned)id * 64;
    W5(0x20, p & 0xFF); W5(0x21, p >> 8);
}
static void block_ptr(void)                              /* D758: $00/$01 <- block $22's quad in bank $27 */
{
    if (R5(Z_STAGE) == 0x0E) W5(Z_STAGE2, bf(F_W3_BANK + R5(0x47)));
    W5(Z_PRGA, R5(Z_STAGE2));
    unsigned p = (unsigned)R5(0x20) | (unsigned)R5(0x21) << 8;
    unsigned id = m5_rd(p + R5(Z_BLOCK));
    unsigned q = 0xB200 + id * 4;
    W5(0x00, q & 0xFF); W5(0x01, q >> 8);
}
static uint8_t gone(uint8_t mt)                          /* D703: a destroyed block shows metatile 0 */
{
    if (R5(0x59)) return mt;
    for (uint8_t y = R5(0x43); y; y -= 4) {
        if (R5(0x6BC + y) == R5(0x47) && R5(0x6BD + y) == R5(Z_BLOCK) && R5(0x6BE + y) == R5(0x02)) return R5(0x6BF + y);
    }
    if (R5(Z_STRIP)) return mt;
    W5(0xE6, bf(F_BLOCKMASK + (((R5(Z_BLOCK) & 1) << 2) | R5(0x02))));
    uint8_t y = (uint8_t)((R5(Z_BLOCK) >> 1) | bf(F_BLOCKROW + (R5(0x47) & 1)));
    return (R5(0x680 + y) & R5(0xE6)) ? 0 : mt;
}
static void decode_block(void)                           /* D6C0: block $22 -> $05E0 tiles, $10 attribute */
{
    block_ptr();
    W5(0x10, 0);
    for (int q = 3; q >= 0; --q) {
        W5(0x02, q);
        unsigned x = bf(F_QUAD + q), p = (unsigned)R5(0x00) | (unsigned)R5(0x01) << 8;
        uint8_t mt = gone(m5_rd(p + q));
        W5(0x5E0 + x, m5_rd(0xAD00 + mt)); W5(0x5E1 + x, m5_rd(0xAE00 + mt));
        W5(0x5E4 + x, m5_rd(0xAF00 + mt)); W5(0x5E5 + x, m5_rd(0xB000 + mt));
        W5(0x10, R5(0x10) | (m5_rd(0xB100 + mt) & 3));
        if (q) W5(0x10, R5(0x10) << 2);
    }
}
static void block_records(void)                          /* D95D: block $22 into the write buffer */
{
    uint8_t b = R5(Z_BLOCK);
    unsigned a = 0x2000 + (unsigned)(b & 0xF8) * 16 + (b & 7) * 4;
    W5(0x780, (a >> 8) | R5(0x10)); W5(0x781, a & 0xFF);
    W5(0x788, (a + 0x20) & 0xFF); W5(0x78F, (a + 0x40) & 0xFF); W5(0x796, (a + 0x60) & 0xFF);
    W5(0x79D, b | 0xC0);
    W5(0x787, R5(0x780)); W5(0x78E, R5(0x780)); W5(0x795, R5(0x780));
    W5(0x79C, R5(0x780) | 3);
    W5(0x782, 3); W5(0x789, 3); W5(0x790, 3); W5(0x797, 3);
    W5(0x79E, 0);
    layout_ptr(R5(Z_SCREEN));
    decode_block();
    for (int x = 3; x >= 0; --x) {
        W5(0x783 + x, R5(0x5E0 + x)); W5(0x78A + x, R5(0x5E4 + x));
        W5(0x791 + x, R5(0x5E8 + x)); W5(0x798 + x, R5(0x5EC + x));
    }
    W5(0x79F, R5(0x10));
    W5(0x7A0, 0xFF);
    if ((b & 0x3F) >= 0x38)                              /* the last row: two tile rows and the attribute */
        for (int x = 4; x >= 0; --x) W5(0x78E + x, R5(0x79C + x));
    W5(Z_NT_DIRTY, 0xFF);
}
void m5_draw_screen(void)                                /* DAFC, rendering off */
{
    uint8_t f5 = R5(Z_PRG8), f6 = R5(Z_PRGA);
    for (int b = 0x3F; b >= 0; --b) {
        W5(Z_BLOCK, b);
        uint8_t keep = R5(0x10);
        block_records();
        W5(0x10, keep);
        W5(Z_NT_DIRTY, 0); flush_list(0, 1);             /* C298 */
    }
    W5(Z_BLOCK, 0);
    W5(Z_PRGA, f6); W5(Z_PRG8, f5);
}
/* DAFC runs with rendering off; MM5's thread then waits for the NMI after it, so the decode costs MM5
 * the frames that pass meanwhile. Fitted to the MM5 recomp (the maps' fade-in follows the fade-out). */
enum { DRAW_LAG = 3 };
unsigned m5_draw_lag(void) { return DRAW_LAG; }
static void strip_attr(void)                             /* DA08: the attribute rows from $0680 */
{
    W5(Z_STRIP, 0);
    W5(0x780, R5(0x10) | 3); W5(0x781, 0xC0); W5(0x782, 0x3F);
    for (int y = 0x3F; y >= 0; --y) { W5(0x783 + y, R5(0x680 + y)); W5(0x680 + y, 0); }
    W5(0x7C3, 0xFF);
    W5(Z_NT_DIRTY, 0xFF);
}
static void strip(void);
void m5_strip(void)                                      /* DB23's loop body: DA47 with $10, $F5 / $F6 kept */
{
    uint8_t n = R5(0x10), f5 = R5(Z_PRG8), f6 = R5(Z_PRGA);
    strip();
    W5(0x10, n); W5(Z_PRG8, f5); W5(Z_PRGA, f6);
}
static void strip(void)                                  /* DA47: 4 blocks of DB23's screen a frame */
{
    uint8_t s = R5(Z_STRIP);
    if (!s) return;
    if (s == 0x40) { strip_attr(); return; }
    W5(Z_STRIP, s & 0x7F);
    layout_ptr(R5(Z_SCREEN));
    uint8_t b = R5(Z_STRIP);
    W5(Z_BLOCK, b);
    unsigned a = 0x2000 + (unsigned)(b & 0xF8) * 16 + (b & 7) * 4;
    W5(0x780, (a >> 8) | R5(0x10)); W5(0x781, a & 0xFF);
    W5(0x794, (a + 0x20) & 0xFF); W5(0x7A7, (a + 0x40) & 0xFF); W5(0x7BA, (a + 0x60) & 0xFF);
    W5(0x793, R5(0x780)); W5(0x7A6, R5(0x780)); W5(0x7B9, R5(0x780));
    W5(0x782, 0x0F); W5(0x795, 0x0F); W5(0x7A8, 0x0F); W5(0x7BB, 0x0F);
    do {
        decode_block();
        unsigned y = bf(F_ATTR_ROW + (R5(Z_BLOCK) & 3));
        for (unsigned x = 0;;) {
            W5(0x780 + y, R5(0x5E0 + x)); ++y; ++x;
            if (x & 3) continue;
            y += 0x0F;
            W5(0x680 + R5(Z_BLOCK), R5(0x10));
            if (y >= 0x4C) break;
        }
        W5(Z_STRIP, R5(Z_STRIP) + 1);
        W5(Z_BLOCK, R5(Z_BLOCK) + 1);
    } while (R5(Z_BLOCK) & 3);
    W5(0x7CC, 0xFF);
    if (R5(Z_BLOCK) >= 0x39) W5(0x7A6, 0xFF);
    W5(Z_NT_DIRTY, 0xFF);
}

/* ---- entities: movement (F:E8E6-EAF4, F470) and the renderer (F:DF5E-E2E0) -------------------- */
void m5_move_left(int x)                                 /* E90C */
{
    int s = (int)R5(E_XSUB + x) - R5(E_XV_S + x);
    W5(E_XSUB + x, s);
    int p = (int)R5(E_X + x) - R5(E_XV + x) - (s < 0);
    W5(E_X + x, p);
    if (p < 0) W5(E_XS + x, R5(E_XS + x) - 1);
}
static void move_right(int x)                            /* E8E6 */
{
    unsigned s = (unsigned)R5(E_XSUB + x) + R5(E_XV_S + x);
    W5(E_XSUB + x, s);
    unsigned p = (unsigned)R5(E_X + x) + R5(E_XV + x) + (s >> 8);
    W5(E_X + x, p);
    if (p >> 8) W5(E_XS + x, R5(E_XS + x) + 1);
}
void m5_move_down(int x)                                 /* E92A */
{
    unsigned s = (unsigned)R5(E_YSUB + x) + R5(E_YV_S + x);
    W5(E_YSUB + x, s);
    unsigned p = (unsigned)R5(E_Y + x) + R5(E_YV + x) + (s >> 8);
    W5(E_Y + x, p);
    if ((uint8_t)p >= 0xF0 || (p >> 8)) {
        /* CMP #$F0 / BCC: a carry from the add or >= $F0 both land here; ADC #$0F with C = 1 */
        if ((uint8_t)p >= 0xF0) { W5(E_Y + x, (uint8_t)p + 0x10); W5(E_YS + x, R5(E_YS + x) + 1); }
    }
}
void m5_move_up(int x)                                   /* E94A */
{
    int s = (int)R5(E_YSUB + x) - R5(E_YV_S + x);
    W5(E_YSUB + x, s);
    int p = (int)R5(E_Y + x) - R5(E_YV + x) - (s < 0);
    W5(E_Y + x, p);
    if (p < 0) { W5(E_Y + x, (uint8_t)p - 0x10); W5(E_YS + x, R5(E_YS + x) - 1); }
}
void m5_move_dir_x(int x)                                /* EA65 */
{
    uint8_t d = R5(E_DIR + x) & 3;
    if (!d) return;
    if (d & 1) { W5(E_FLAGS + x, R5(E_FLAGS + x) | 0x20); move_right(x); }
    else { W5(E_FLAGS + x, R5(E_FLAGS + x) & 0xDF); m5_move_left(x); }
}
void m5_move_dir_y(int x)                                /* EA86 */
{
    uint8_t d = R5(E_DIR + x) & 0x0C;
    if (!d) return;
    if (d & 4) m5_move_down(x); else m5_move_up(x);
}
void m5_set_sub(int x, uint8_t a) { W5(E_SUB + x, a); W5(E_PHASE + x, 0); W5(E_TIMER + x, 0); }   /* EA98 */
void m5_spawn_at(int x, int y, uint8_t a)               /* EAA4 */
{
    W5(E_X + y, R5(E_X + x)); W5(E_XS + y, R5(E_XS + x)); W5(E_Y + y, R5(E_Y + x)); W5(E_YS + y, R5(E_YS + x));
    W5(E_FLAGS + y, R5(E_FLAGS + x) & 0x60);
    static const uint16_t z[] = {E_XSUB, E_YSUB, E_STUN, E_T1, E_T2, E_V5, E_V6, 0x4C8, 0x4E0, 0x4F8, 0x510};
    for (unsigned i = 0; i < sizeof z / sizeof z[0]; ++i) W5(z[i] + y, 0);
    m5_set_sub(y, a);
}
void m5_set_dir(int x, uint8_t y, uint8_t a)             /* F470: direction and speeds from the tables */
{
    W5(E_DIR + x, bf(F_DIR_A + y));
    unsigned i = (y & 7) | a;
    W5(E_XV_S + x, bf(F_DIR_V + i)); W5(E_XV + x, bf(F_DIR_W + i));
    i ^= 4;
    W5(E_YV_S + x, bf(F_DIR_V + i)); W5(E_YV + x, bf(F_DIR_W + i));
}

static void flash_palette(uint8_t a, uint8_t type)       /* E208: a boss's damage flash (C = bit 1) */
{
    W5(0x05, (uint8_t)(R5(0x05) >> 1 | (a & 2 ? 0x80 : 0)));
    unsigned base = type < 0x4F ? 1 : 5;
    for (int y = 2; y >= 0; --y)
        for (unsigned r = 0; r < 3; ++r) {
            unsigned o = base + r * 4 + (unsigned)y;
            W5(PAL + o, (R5(0x05) & 0x80) ? 0x30 : R5(PAL_T + o));
        }
    W5(Z_PAL_DIRTY, 0xFF);
}
static void bar(int i)                                   /* E27E: a meter (bars: $2D-$2F) */
{
    uint8_t v = R5(0x2D + i);
    if (!(v & 0x80)) return;
    W5(0x00, R5(0xB0 + (v & 0x7F)) & 0x7F);
    if (i == 2) W5(0x00, R5(E_EHP + R5(Z_BOSS)));
    W5(0x01, bf(0xE2E1 + i)); W5(0x02, bf(0xE2E4 + i));
    uint8_t x = R5(Z_OAMC);
    if (!x) return;
    for (W5(0x03, 0x48);;) {
        W5(0x200 + x, R5(0x03)); W5(0x203 + x, R5(0x02)); W5(0x202 + x, R5(0x01));
        uint8_t t = 4;
        int a = (int)R5(0x00) - 4;
        if (a < 0) { t = R5(0x00); a = 0; }
        W5(0x00, a);
        W5(0x201 + x, t | 0x60);
        x = (uint8_t)(x + 4);
        if (!x) break;
        W5(0x03, R5(0x03) - 8);
        if (R5(0x03) == 0x10) break;
    }
    W5(Z_OAMC, x);
}
static void deactivate(int x)                            /* E057 */
{
    uint8_t t = R5(E_TYPE + x);
    if (t == 0x4A || t == 0x4B || t == 0x78 || t == 0xAB || t == 0xBA) return;   /* (E08F with bit 7 clear: anim only) */
    W5(E_PC_HI + x, 0); W5(E_TYPE + x, 0); W5(E_STUN + x, 0); W5(E_EHP + x, 0); W5(E_SPAWN + x, 0xFF);
}
static void draw(int x);
static void entity_one(int x)                            /* DFC3 */
{
    W5(E_FLAGS + x, R5(E_FLAGS + x) & 0x7F);
    unsigned s = (unsigned)R5(E_X + x) - R5(Z_CAMX);
    W5(0x13, s);
    unsigned hi = (unsigned)R5(E_XS + x) - R5(Z_CAMS) - ((s >> 8) & 1);
    int carry = !(hi & 0x100);
    if (hi & 0xFF) {
        if (!(R5(E_FLAGS + x) & 0x08)) goto e057;
        uint8_t d = R5(0x13);
        if (!carry) d = (uint8_t)(~d + 1);
        if (d >= 0x30) goto e017;
        if (!R5(E_YS + x)) { draw(x); return; }
        if (!(R5(E_YS + x) & 0x80)) goto e017;
        goto e00d;
    }
    W5(0x12, R5(E_Y + x));
    if (!R5(E_YS + x)) {
        W5(E_FLAGS + x, R5(E_FLAGS + x) | 0x80);
        if (R5(E_FLAGS + x) & 0x04) return;
        draw(x);
        return;
    }
    if (!(R5(E_YS + x) & 0x80)) goto e017;
    if (x == 0 && R5(0xAF)) goto e01f;
e00d:
    if (R5(0x12) >= 0x80 || x == 0) { draw(x); return; }
e017:
    if (x) goto e057;
    if (R5(0xAF)) return;
e01f:
    if (R5(0x17) & 0x40) {                               /* E042 */
        W5(E_YV_S, 0);
        W5(E_YV, R5(0xAF) ? 0xF4 : 0x0C);
        return;
    }
    if (R5(Z_STATE) == 7) return;                        /* the player falls off: death (not in scenes) */
    W5(Z_STATE, 7); W5(E_T1, 0x2C); W5(E_T2, 1);
    m5_snd_param(0xF0); m5_snd(0x1D);
    return;
e057:
    deactivate(x);
    if (R5(E_TYPE + x)) draw(x);
}
static void draw(int x)                                  /* E08F */
{
    uint8_t type = R5(E_TYPE + x), bank = bf(F_ANIM_BANK + type);
    if (bank != R5(Z_PRG8)) { W5(Z_PRG8, bank); W5(Z_PRGA, bank + 1); }   /* FF3D */
    uint8_t f = (uint8_t)((R5(E_FLAGS + x) & 0x70) << 1);
    W5(0x10, f & 0xC0); W5(0x11, f & 0x20);
    uint8_t sub = R5(E_SUB + x);
    if (!sub) return;
    unsigned d = (unsigned)m5_rd(0x8600 + sub) | (unsigned)m5_rd(0x8700 + sub) << 8;
    W5(0x00, d & 0xFF); W5(0x01, d >> 8);
    W5(0x02, m5_rd(d)); W5(0x03, R5(0x02) & 0x7F);
    if (!(R5(E_STUN + x) & 0x80) && !R5(0x5A)) {
        uint8_t t = R5(E_TIMER + x);
        W5(E_TIMER + x, t + 1);
        if (t == m5_rd(d + 1)) {
            W5(E_TIMER + x, 0);
            uint8_t ph = R5(E_PHASE + x) & 0x7F;
            W5(E_PHASE + x, R5(E_PHASE + x) + 1);
            if (ph == R5(0x03)) W5(E_PHASE + x, 0);
        }
    }
    uint8_t st = R5(E_STUN + x) & 0x7F;
    W5(E_STUN + x, st);
    uint8_t rec_y = 0;
    int use_54 = 0;
    if (st) {
        W5(E_STUN + x, st - 1);
        if (type == 0x44 || type == 0x4F || type == 0x7C || type == 0xA0 || type == 0xA5 || type == 0xAA) {
            flash_palette((uint8_t)(st >> 2), type);
            if (R5(0x05) & 0x80) goto phase;
            if ((st >> 2) & 1) return;
        } else if (x != R5(Z_BOSS) || !(R5(0x2F) & 0x80)) {
            if ((st >> 2) & 1) return;
        } else {
            if (!((st >> 2) & 1)) goto phase;
            rec_y = 0x54; use_54 = 1;
        }
    }
phase:
    if (!use_54) {
        uint8_t id = m5_rd(d + 2 + (R5(E_PHASE + x) & 0x7F));
        if (!id) { deactivate(x); return; }
        rec_y = id;
        if (!(R5(E_FLAGS + x) & 0x80)) return;
    }
    unsigned rec;
    if (!use_54 && (R5(0x02) & 0x80)) rec = (unsigned)m5_rd(0x8100 + rec_y) | (unsigned)m5_rd(0x8300 + rec_y) << 8;
    else rec = (unsigned)m5_rd(0x8000 + rec_y) | (unsigned)m5_rd(0x8200 + rec_y) << 8;
    /* E165: the 1 KB sprite bank the record's tiles live in ($EC + bits 7-6 of its first tile) */
    unsigned r = (m5_rd(rec + 3) >> 6) & 3;
    if (r != 1) {
        if (R5(0xEC + r) & 0x80) W5(0xEC + r, m5_rd(rec));
        else if (R5(0xEC + r) != m5_rd(rec)) return;
    }
    W5(0x04, m5_rd(rec + 1));
    uint8_t pi = m5_rd(rec + 2);
    unsigned pos = (((unsigned)m5_rd(0x8400 + pi) | (unsigned)m5_rd(0x8500 + pi) << 8) - 3) & 0xFFFF;
    uint8_t o = R5(Z_OAMC);
    if (!o) return;
    unsigned y = 2;
    for (;;) {
        ++y;
        W5(0x201 + o, m5_rd(rec + y));
        uint8_t dy = m5_rd(pos + y);
        if (R5(0x10) & 0x80) dy = (uint8_t)(0xF8 - dy);
        unsigned s = (unsigned)R5(0x12) + dy;
        W5(0x200 + o, s);
        int hide = (dy & 0x80) ? !(s >> 8) : (s >> 8) != 0;
        if (hide) { ++y; goto hidden; }
        ++y;
        W5(0x202 + o, (m5_rd(rec + y) ^ R5(0x10)) | R5(0x11));
        {
            uint8_t dx = m5_rd(pos + y);
            if (R5(0x10) & 0x40) dx = (uint8_t)(0xF8 - dx);
            unsigned t = (unsigned)R5(0x13) + dx;
            W5(0x203 + o, t);
            hide = (dx & 0x80) ? !(t >> 8) : (t >> 8) != 0;
        }
        if (hide) goto hidden;
        o = (uint8_t)(o + 4);
        W5(Z_OAMC, o);
        if (!o) return;
        goto next;
    hidden:
        W5(0x200 + o, 0xF8);
    next:
        W5(0x04, R5(0x04) - 1);
        if (R5(0x04) & 0x80) return;
    }
}
static void entities(void)                               /* DF5E */
{
    W5(0xEC, 0xFF); W5(0xEE, 0xFF); W5(0xEF, 0xFF);
    /* $74 (the boss bar's slide, E2E7) is 0 in these scenes: C39D clears it */
    W5(Z_TICK, R5(Z_TICK) + 1);
    if (!(R5(Z_TICK) & 1)) {
        for (int i = 0; i < 3; ++i) bar(i);
        for (int x = 0; x < 0x18; ++x) { W5(0x9E, x); if (R5(E_TYPE + x)) entity_one(x); }
    } else {
        uint8_t bt = R5(E_TYPE + R5(Z_BOSS));
        if (bt == 0x6E) for (int i = 0; i < 3; ++i) bar(i);
        for (int x = 0x17; x >= 0; --x) { W5(0x9E, x); if (R5(E_TYPE + x)) entity_one(x); }
        if (bt != 0x6E) for (int i = 2; i >= 0; --i) bar(i);
    }
    if (R5(0xEF) & 0x80) W5(0xEF, R5(0xEE) + 1);
}
void m5_render(unsigned oam_from, int clear_from)        /* F34A (4, 0) / F36F ($44, $44) / F391 (4, -1) */
{
    uint8_t f5 = R5(Z_PRG8), f6 = R5(Z_PRGA);
    if (clear_from < 0) for (unsigned x = 0; x < 0xC0; x += 4) W5(0x200 + x, 0xF8);
    else m5_oam_clear((unsigned)clear_from);
    W5(Z_OAMC, oam_from);
    entities();
    W5(Z_PRG8, f5); W5(Z_PRGA, f6);
}

/* ---- the idle thread (F:DB46): RNG, palette and CHR animation (DB6C) -------------------------- */
static void pal_anim(uint8_t slot, uint8_t v)           /* DBD1 */
{
    uint8_t y = bf(F_PA_SLOT + v);
    uint8_t t = R5(0x5F8 + slot);
    W5(0x5F8 + slot, t + 1);
    if (t != bf(F_PA_D + y)) return;
    W5(0x5F8 + slot, 0);
    t = R5(0x5F4 + slot);
    W5(0x5F4 + slot, t + 1);
    if (t == bf(F_PA_N + y)) W5(0x5F4 + slot, 0);
    uint8_t xx = (uint8_t)(y + R5(0x5F4 + slot));
    uint8_t a = bf(F_PA_F + xx);
    if (!a) { W5(0x5F0 + slot, 0); return; }
    xx = (uint8_t)(a * 2 + a);
    unsigned o = slot * 4u;
    for (int i = 0; i < 3; ++i, ++o, ++xx) { W5(0x601 + o, bf(F_PA_COL + xx)); W5(0x621 + o, bf(F_PA_COL + xx)); }
    W5(0x01, R5(0x01) + 1);
}
void m5_idle(void)
{
    for (int x = 0; x < 4; ++x) {                        /* DB49: the RNG (unused by the scenes) */
        int c = ((R5(0xE4 + x) ^ R5(0xE5 + x)) & 2) != 0;
        W5(0xE4 + x, (uint8_t)(R5(0xE4 + x) >> 1 | (c ? 0x80 : 0)));
    }
    if (R5(Z_NT_DIRTY) | R5(Z_COL_DIRTY) | R5(Z_FADING)) return;
    W5(0xAB, 3);
    W5(0x01, R5(Z_PAL_DIRTY) & 1);
    W5(Z_PAL_DIRTY, 0);
    for (int x = 3; x >= 0; --x) {
        W5(0xAB, x);
        uint8_t v = R5(0x5F0 + x);
        if (v & 0x80) pal_anim((uint8_t)x, v & 0x7F);
    }
    W5(Z_PAL_DIRTY, R5(0x01));
    uint8_t v = R5(0x5D0);
    if (!(v & 0x80)) return;
    uint8_t y = bf(F_CA_SLOT + (v & 0x7F));
    uint8_t t = R5(0x5D2);
    W5(0x5D2, t + 1);
    if (t != bf(F_CA_D + y)) return;
    W5(0x5D2, 0);
    t = R5(0x5D1);
    W5(0x5D1, t + 1);
    if (t == bf(F_CA_N + y)) W5(0x5D1, 0);
    W5(Z_BANK0 + bf(F_CA_REG + y), bf(F_CA_BANK + (uint8_t)(y + R5(0x5D1))));
}

/* ---- MM5's NMI (fixed C000) on the model ------------------------------------------------------ */
static void m5_nmi(void)
{
    if (!R5(Z_OFF)) {
        if (!R5(Z_BUSY)) {
            W5(0x60, R5(Z_NT_DIRTY) | R5(Z_COL_DIRTY));
            W5(0xA2, R5(Z_SY)); W5(0xA4, R5(Z_CAMX)); W5(0xA5, R5(Z_NTSEL) & 3);
            W5(0x9C, R5(Z_LINE)); W5(0x9A, R5(Z_MODE));
            if (R5(Z_MODE) == 5) W5(0xA4, R5(0x78));
            memcpy(Q5.oam, Q5.ram + 0x200, 256);
            if (R5(Z_NT2_DIRTY)) { W5(Z_NT2_DIRTY, 0); flush_list(0x50, 1); }
            if (R5(Z_NT_DIRTY)) { W5(Z_NT_DIRTY, 0); flush_list(0, 1); }
            if (R5(Z_COL_DIRTY)) { W5(Z_COL_DIRTY, 0); flush_list(0, 32); }
            if (R5(Z_PAL_DIRTY) && !R5(0x60)) {
                W5(Z_PAL_DIRTY, 0);
                for (int i = 0; i < 32; ++i) Q5.pal[i] = R5(PAL + i);
                for (int i = 0; i < 16; i += 4) Q5.pal[i] = Q5.pal[i + 16];   /* $3F10/14/18/1C land last */
            }
            for (int i = 0; i < 6; ++i)
                if (Q5.bank[i] != R5(Z_BANK0 + i)) { Q5.bank[i] = R5(Z_BANK0 + i); Q5.dirty_chr = 1; }
        }
        if (R5(0x9A) == 4) { Q5.sx = R5(0x78); Q5.sy = 0; }
        else { Q5.sx = R5(0xA4); Q5.sy = R5(0xA2); }
        Q5.mask = R5(Z_MASK);
        Q5.ctrl = (uint8_t)(R5(0xA5) | R5(Z_CTRL));
        Q5.irq_on = R5(Z_IRQ) != 0; Q5.mode = R5(0x9A); Q5.line = R5(0x9C);
        Q5.spl_x = R5(0x7A); Q5.vaddr_hi = R5(0x7B);
    }
    W5(Z_FRAME, R5(Z_FRAME) + 1);
    W5(0x90, 0xFF);
    if (R5(0x9A) == 4) return;
    for (;;) {                                           /* F:FF68 from C147: the queue to the driver */
        uint8_t x = R5(0xDB), id = R5(0xDC + x);
        if (id == 0x88) break;
        W5(0xDC + x, 0x88);
        W5(0xDB, (x + 1) & 7);
        if (Q5.nsnd < sizeof Q5.snd) Q5.snd[Q5.nsnd++] = id;
    }
}

/* ---- the picture for MM6 --------------------------------------------------------------------- */
/* MM5's IRQ split as MM6 shows it: mode 5 (handler F:C213, the ending's desert scene) points the PPU
 * at $7A:$7B with scroll 0 after MM5's IRQ line, mode 2 (F:C1A9, Dark Man 4's, kept through the
 * reveal and the Wily map after it) at $2300: the next line shows that nametable row (fine Y 0). */
static Mm6x4ExtSplit s_split[1];                         /* derived from Q5 on each call (no state) */
static const Mm6x4ExtSplit *want_split(int *n)
{
    *n = 0;
    if (Q5.phase != M5_RUN || !Q5.irq_on || (Q5.mode != 5 && Q5.mode != 2) || Q5.line >= 0xEF || !Q5.mask) return NULL;
    /* the $2006 address: mode 5 $7A:$7B (F:C213), mode 2 $2300 (F:C1A9: a stage's bottom rows, x 0) */
    unsigned v = Q5.mode == 2 ? 0x2300 : (unsigned)Q5.spl_x << 8 | Q5.vaddr_hi;
    s_split[0].line = (uint8_t)(Q5.line + 1);
    s_split[0].nt = (uint8_t)((v >> 10) & 3);
    /* fine Y from bits 12-14: $2300 / $22xx carry the $2000 bit there (fine Y 2), as the PPU's v */
    s_split[0].y = (uint8_t)(((v >> 5) & 0x1F) * 8 + ((v >> 12) & 7));
    s_split[0].x = (uint8_t)((v & 0x1F) * 8);
    *n = 1;
    return s_split;
}
static const Mm6x4ExtSplit *ext_split(int *n)
{
    static Mm6x4ExtSplit armed[1];                       /* rebuilt from Q5 on each call (no state) */
    *n = Q5.phase == M5_RUN && Q5.narm == 1 ? 1 : 0;
    if (!*n) return NULL;
    armed[0].line = Q5.arm[0]; armed[0].nt = Q5.arm[1]; armed[0].y = Q5.arm[2]; armed[0].x = Q5.arm[3];
    return armed;
}
static void upload_chr(void)
{
    for (unsigned a = 0; a < 0x2000; ++a) {
        unsigned bank = a < 0x1000 ? (Q5.bank[a >> 11] & 0xFE) + ((a >> 10) & 1) : Q5.bank[2 + ((a - 0x1000) >> 10)];
        cyc_mod_chr_poke((uint16_t)a, chr_rom(bank, a));
    }
}
static void frame_end(void)
{
    if (Q5.phase != M5_RUN || cyc_mod_isolated()) return;
    int n;
    const Mm6x4ExtSplit *sp = want_split(&n);
    Q5.narm = (uint8_t)n;
    if (n) { memcpy(Q5.arm, &sp[0], 4); W(M_F4, 1); W(0x0677, MM6_IRQ_A_ROW24); W(0x0672, (uint8_t)(sp[0].line - 1)); }
    else W(M_F4, 0);
    if (Q5.dirty_nt) cyc_mod_ciram_upload(0, Q5.ciram, sizeof Q5.ciram);
    if (Q5.dirty_chr) {
        upload_chr();
    }
    Q5.dirty_nt = Q5.dirty_chr = 0;
}

static void present(void)
{
    for (int i = 0; i < 256; ++i) W(0x0200 + i, Q5.oam[i]);
    for (int i = 0; i < 32; ++i) W(0x0360 + i, Q5.pal[i]);
    W(0x46, 1);
    W(0x48, 0);
    W(M_F7, Q5.sx); W(M_F9, Q5.sy); W(M_SX, 0); W(M_SY, 0); W(M_F4, 0);
    W(M_F8, Q5.ctrl & 1);
    W(M_FA, (Q5.ctrl >> 1) & 1);
    W(M_FC, (Q5.ctrl & 0xFC) | 0x80);
    W(M_FB, Q5.mir ? 1 : 0);
    W(M_FD, Q5.mask);
    Q5.frames++;
}

static void flush_sounds(void)
{
    if (R(0xDC) != 0xFF) return;                         /* MM6's own request goes first */
    for (int i = 0; i < Q5.nsnd; ++i) mm6_music_mm5_scene(Q5.snd[i]);
    Q5.nsnd = 0;
}

/* ---- bank $17 helpers ---------------------------------------------------------------------- */
static void map_setup(uint8_t y)                         /* L968A: map CHR, palettes, pseudo-stage $10 */
{
    W5(Z_BANK0, b17(A_MAP_CHR + y)); W5(Z_BANK0 + 1, b17(A_MAP_CHR + 1 + y));
    W5(0xEC, 8);
    for (int x = 0; x < 16; ++x, ++y) {
        uint8_t c = b17(A_MAP_CHR + 2 + y);
        W5(PAL_T + x, c); W5(PAL + x, c);
        c = b17(A_MAP_SPAL + x);
        W5(0x630 + x, c); W5(0x610 + x, c);
    }
    W5(Z_STAGE2, 0x11); W5(Z_STAGE, 0x10);
}
static void spal01(void)                                 /* L96BB */
{
    for (int y = 7; y >= 0; --y) { uint8_t c = b17(A_SPAL01 + y); W5(0x610 + y, c); W5(0x630 + y, c); }
}
static void oam_copy(uint8_t y, uint8_t n)               /* L96CA */
{
    W5(0x00, n);
    for (uint8_t x = 0; x != n; ++x, ++y) W5(0x200 + x, b17(A_MAP_OAM + y));
}
static unsigned leg(uint8_t i) { return (unsigned)b17(A_LEG_LO + i) | (unsigned)b17(A_LEG_HI + i) << 8; }
static void legs(uint8_t mask, uint8_t y)                /* L97A3: the legs already travelled */
{
    W5(0x10, mask); W5(0x11, y);
    for (;;) {
        unsigned p = leg(R5(0x11));
        W5(0x02, p & 0xFF); W5(0x03, p >> 8);
        W5(0x04, b17(p));
        uint8_t c = R5(0x10) & 1;
        W5(0x10, R5(0x10) >> 1);
        if (!c) break;
        W5(Z_STAGE, R5(Z_STAGE) + 1); W5(0x6C, R5(0x6C) + 1);
        uint8_t x = R5(Z_OAMC);
        for (unsigned k = 1; R5(0x04); ++k, ++x) { W5(0x200 + x, b17(p + k)); W5(0x04, R5(0x04) - 1); }
        W5(Z_OAMC, x);
        W5(0x11, R5(0x11) + 1);
        if (!R5(0x11)) return;
    }
    for (int i = 0x1F; i >= 0; --i) { uint8_t c = b17(A_PATH_PAL + i); W5(PAL + i, c); W5(PAL_T + i, c); }
    W5(Z_PAL_DIRTY, 0xFF);
}
static void marker_set(void)                             /* L9601 */
{
    unsigned y = (unsigned)R5(0x6C) * 2;
    W5(0x08, b17(A_MARK + y)); W5(0x09, b17(A_MARK + 1 + y));
    W5(Z_TICK, 0);
}
static void marker_frame(void)                           /* L961A's body before its frame_wait */
{
    uint8_t y = R5(0x09);
    uint8_t a = (R5(Z_TICK) >> 2) & 0x0F;
    if (a >= b17(A_MARK_N + y)) { a = 0; W5(Z_TICK, 0); }
    uint8_t x = b17(A_MARK_F + (uint8_t)(a + R5(0x09)));
    W5(0x0B, b17(A_MARK_C + x));
    uint8_t o = R5(0x08);
    do {
        W5(0x201 + o, b17(A_MARK_T + x)); W5(0x202 + o, b17(A_MARK_A + x));
        o = (uint8_t)(o + 4); x = (uint8_t)(x + 2);
        W5(0x0B, R5(0x0B) - 1);
    } while (!(R5(0x0B) & 0x80));
    W5(Z_TICK, R5(Z_TICK) + 1);
}
/* L9614: n frames of the blinking marker */
#define MARK_WAIT(n) do { W5(0x0C, (n)); do { marker_frame(); M5_YIELD(); W5(0x0C, R5(0x0C) - 1); } while (R5(0x0C)); } while (0)
/* L9754: n frames of entities with their animation and the draw order held */
#define TEXT_WAIT(n) do { W5(0x0A, (n)); do { W5(Z_TICK, 0); W5(E_TIMER + 2, 0); M5_RENDER(); W5(0x0A, R5(0x0A) - 1); } while (R5(0x0A)); } while (0)
/* L95B6 / L95BD: a frame of the saucer (entities, the hum every 16 frames) */
static void saucer_frame(int reset)
{
    if (reset) { W5(Z_TICK, 0); W5(E_TIMER + 2, 0); }
    m5_render(4, 0);
}
static void hum(void) { W5(0x48, R5(0x48) + 1); if (!(R5(0x48) & 0x0F)) m5_snd(0x19); }
#define SAUCER(reset) do { saucer_frame(reset); M5_YIELD(); hum(); } while (0)
#define SAUCER_WAIT(n) do { W5(0x0F, (n)); do { SAUCER(1); W5(0x0F, R5(0x0F) - 1); } while (R5(0x0F)); } while (0)
static void follow(void)                                 /* L959D: the saucer's dome and Wily follow slot 3 */
{
    W5(E_X + 1, R5(E_X + 3)); W5(E_X + 2, R5(E_X + 3));
    W5(E_Y + 2, R5(E_Y + 3) + 4);
    W5(E_Y + 1, R5(E_Y + 2) + 0x10);
}
static void pal_sub(void)                                /* L95D8's body: palette = target - $0E */
{
    for (int y = 0x1F; y >= 0; --y) {
        int v = (int)R5(PAL_T + y) - R5(0x0E);
        W5(PAL + y, v < 0 ? 0x0F : v);
    }
    W5(Z_PAL_DIRTY, 0xFF);
}
/* L96DB's text pointer and the write-buffer cursor */
static unsigned text_ptr(void) { return (((unsigned)R5(0x08) | (unsigned)R5(0x09) << 8) + Q5.l[5]) & 0xFFFF; }   /* ($08),Y; Y = l[5] */
static void text_next(void) { if (!++Q5.l[5]) W5(0x11, R5(0x11) + 1); }   /* L9769 (INC $11 on a wrap: as MM5) */

/* debug / QA: MM6_SCENE5_DEBUG=1 traces the script's checkpoints */
#define MARK(s) do { if (dbg()) fprintf(stderr, "[scene5] %s at frame %u\n", (s), Q5.frames); } while (0)

/* scene script: 1 Dark Man map (arg = next Dark Man stage), 2 reveal then the Wily map, 3 Wily map
 * (arg = next Wily stage). */
static void script(void)
{
    switch (Q5.pc) {
    case 0:
        if (Q5.scene == MM6_SCENE5_REVEAL) goto reveal;
        if (Q5.scene == MM6_SCENE5_WILY_MAP) goto wily_map;
        /* ---- L9272: the Dark Man map ---- */
        MARK("dark man map");
        M5_FADE_OUT();
        m5_oam_clear(0); m5_scroll_reset(); vars_clear();
        M5_YIELD();
        m5_render_off();
        map_setup(0);
        W5(0x10, 0); W5(Z_SCREEN, 1);
        M5_DRAW_SCREEN();
        m5_render_on();
        M5_YIELD();
        m5_snd_param(0x0F);
        M5_FADE_IN();
        goto storm;
    wily_map:
        /* ---- L92CD: the Wily map ---- */
        MARK("wily map");
        M5_FADE_OUT();
        m5_oam_clear(0); m5_scroll_reset(); vars_clear();
        M5_YIELD();
        m5_render_off();
        map_setup(0x12);
        W5(0x10, 0); W5(Z_SCREEN, 0);
        M5_DRAW_SCREEN();
        oam_copy(0x20, 0x18);
        m5_render_on();
        M5_YIELD();
        M5_FADE_IN();
    wily_rest:
        /* L92FD (also the reveal's way in) */
        m5_snd_param(0x10);
    storm:
        /* L965D: two 256-frame holds, then 8 lightning flashes */
        M5_WAIT(0); M5_WAIT(0);
        W5(0x02, 2);
        m5_snd(0x17);
        for (W5(0x03, 8); R5(0x03); W5(0x03, R5(0x03) - 1)) {
            W5(0x610, R5(0x610) ^ 0x3F);
            W5(Z_PAL_DIRTY, 0xFF);
            M5_WAIT(8);
        }
        MARK("path");
        if (Q5.scene == MM6_SCENE5_DARK_MAP) {
            W5(Z_STAGE, 8); W5(0x6C, 8);
            W5(Z_OAMC, 0x20);
            oam_copy(0, 0x20);
            legs(R5(0x6F) & 0x0F, 0);
        } else {
            W5(Z_STAGE, 0x0C); W5(0x6C, 0x0C);
            W5(Z_OAMC, 0x38);
            oam_copy(0x20, 0x38);
            legs((R5(0x6F) >> 4) & 0x0F, 4);
        }
        marker_set();
        MARK_WAIT(0x3C);
        /* L97EA: the next leg, a dot (4 sprite bytes) at a time with the route sound */
        {
            unsigned p = leg(R5(0x11));
            W5(0x02, p & 0xFF); W5(0x03, p >> 8);
            W5(0x04, b17(p));
        }
        if (R5(0x04)) {
            Q5.l[0] = R5(Z_OAMC); Q5.l[1] = 1;           /* X, Y */
            for (;;) {
                W5(0x05, 4);
                m5_snd(0x18);
                for (;;) {
                    W5(0x200 + Q5.l[0], b17(((unsigned)R5(0x02) | (unsigned)R5(0x03) << 8) + Q5.l[1]));
                    Q5.l[1]++; Q5.l[0]++;
                    W5(0x04, R5(0x04) - 1);
                    if (!R5(0x04)) goto leg_done;
                    W5(0x05, R5(0x05) - 1);
                    if (!R5(0x05)) break;
                }
                MARK_WAIT(4);
            }
        }
    leg_done:
        MARK("leg drawn");
        MARK_WAIT(0xB4);
        /* the stage init after the map (17:L8887 and the fortress stages' own): its palette fade-out of
         * the map; the crossover's stage load follows from black */
        M5_FADE_OUT();
        Q5.fin = 1;
        return;
    reveal:
        /* ---- L9331: Wily's reveal ---- */
        MARK("reveal");
        spal01();
        W5(Z_PAL_DIRTY, 0xFF);
        W5(E_Y, 0xB4); W5(E_X, 0x38);
        m5_entity_clear();
        M5_RENDER();
        W5(0x5F2, 0); W5(0x2D, 0); W5(0x2E, 0); W5(0x2F, 0);
        W5(Z_SKIPMASK, 0x0F);
        M5_FADE_OUT();
        m5_mirror(1);
        W5(Z_SCREEN, 6); W5(0x10, 0x28);
        M5_DRAW_LIVE();
        W5(Z_NTSEL, 2);
        W5(Z_BANK0, 0xC2); W5(Z_BANK0 + 1, 0xC0);         /* (MM5's immediates at 17:$9367 / $936B) */
        W5(0x601, 0x20);
        spal01();
        W5(Z_PAL_DIRTY, 0xFF);
        for (Q5.l[4] = 0; Q5.l[4] < 3; ++Q5.l[4]) {
            /* L96DB: message l[4], a character every 8 frames */
            W5(0x780, 0x28); W5(0x0C, 0x28); W5(0x781, 0xE4); W5(0x0D, 0xE4);
            W5(0x08, b17(A_TEXT_LO + Q5.l[4])); W5(0x09, b17(A_TEXT_HI + Q5.l[4])); Q5.l[5] = 0;
            for (;;) {
                uint8_t ch = b17(text_ptr());
                if (ch == 0xFF) break;
                if (ch == 0xFE) {                        /* L973B: two rows down */
                    text_next();
                    unsigned a = ((unsigned)R5(0x0C) << 8 | R5(0x0D)) + 0x40;
                    W5(0x0D, a & 0xFF); W5(0x781, a & 0xFF);
                    W5(0x0C, a >> 8); W5(0x780, a >> 8);
                    continue;
                }
                if (ch == 0) {                           /* L9732: a space, no wait */
                    W5(0x782, 0);
                    text_next();
                } else {
                    uint8_t x = 0;
                    W5(0x783, ch);
                    text_next();
                    if (b17(text_ptr()) == 0xDE) { W5(0x784, 0xDE); text_next(); x = 1; }
                    W5(0x782, x);
                    W5(0x784 + x, 0xFF);
                    W5(Z_NT_DIRTY, 0xFF);
                    TEXT_WAIT(8);
                }
                W5(0x781, (uint8_t)(R5(0x781) + R5(0x782) + 1));   /* L9725: SEC / ADC $0782 */
            }
            if (Q5.l[4] == 0) {
                /* L9389: the saucer's two halves (slots 2, 1) appear, gliding left */
                for (int y = 2; y; --y) {
                    m5_spawn_at(0, y, b17(A_SAUCER_SUB + y));
                    W5(E_FLAGS + y, 0);
                    W5(E_TYPE + y, 0x6D);
                    W5(E_X + y, 0xC0);
                    W5(E_Y + y, b17(A_SAUCER_Y + y));
                    W5(E_XV_S + y, 0x80); W5(E_XV + y, 0);
                    W5(E_YV_S + y, 0x50); W5(E_YV + y, 0);
                }
            }
            TEXT_WAIT(0x3C);
            /* L976F: the box cleared, two rows a frame */
            for (int y = 0x5B; y >= 0; --y) W5(0x780 + y, b17(A_BOX_CLEAR + y));
            W5(Z_NT_DIRTY, 0xFF);
            M5_YIELD();
            W5(0x780, 0x29); W5(0x781, 0xA4); W5(0x79E, 0x29); W5(0x79F, 0xE4); W5(0x7BC, 0x2A); W5(0x7BD, 0x24);
            W5(Z_NT_DIRTY, 0xFE);
            M5_YIELD();
        }
        W5(0x601, 0x0F);
        W5(Z_PAL_DIRTY, 0xFF);
        M5_YIELD();
        map_setup(0x12);
        W5(0xEC, 0);
        spal01();
        W5(0x10, 0x20); W5(Z_SCREEN, 0);
        M5_DRAW_LIVE();
        MARK("saucer");
        do {                                             /* L9400: the saucer glides in */
            m5_move_up(1);
            m5_move_left(1);
            W5(E_Y + 2, R5(E_Y + 1) - 0x10);
            W5(E_X + 2, R5(E_X + 1));
            SAUCER(1);
        } while (R5(E_X + 2) != 0x80);
        W5(E_Y + 1, 0x68); W5(E_Y + 2, 0x58);
        m5_spawn_at(1, 3, 0x5D);                         /* Wily (slot 3) */
        W5(E_TYPE + 3, 0x6D);
        W5(E_Y + 3, 0); W5(E_YV_S + 3, 0); W5(E_YV_S + 1, 0); W5(E_YV_S + 2, 0);
        W5(E_YV + 3, 3); W5(E_YV + 1, 3); W5(E_YV + 2, 3);
        do {                                             /* L9452: he drops into his seat */
            m5_move_down(3);
            if (R5(E_Y + 3) > 0x54) W5(E_Y + 3, 0x54);
            SAUCER(1);
        } while (R5(E_Y + 3) != 0x54);
        SAUCER_WAIT(0x3C);
        do {                                             /* L9470: and all of it flies off the top */
            for (int x = 3; x; --x) m5_move_up(x);
            SAUCER(1);
        } while (!R5(E_YS + 1));
        SAUCER_WAIT(0x78);
        W5(0x0E, 0x10); W5(0x0D, 0x10);                  /* L95D8: fade out */
        for (W5(0x0C, 4); R5(0x0C); W5(0x0C, R5(0x0C) - 1)) {
            pal_sub();
            W5(0x18, 0xFF);
            SAUCER_WAIT(4);
            W5(0x0E, R5(0x0E) + R5(0x0D));
        }
        W5(E_Y + 1, 0xF8); W5(E_Y + 2, 0xE8); W5(E_Y + 3, 0xE4);
        W5(E_YS + 1, 0); W5(E_YS + 2, 0); W5(E_YS + 3, 0);
        W5(E_TYPE, 0);                                   /* Mega Man leaves */
        W5(0x0E, 0x30); W5(0x0D, 0xF0);                  /* and fade in */
        for (W5(0x0C, 4); R5(0x0C); W5(0x0C, R5(0x0C) - 1)) {
            pal_sub();
            W5(0x18, 0xFF);
            SAUCER_WAIT(4);
            W5(0x0E, R5(0x0E) + R5(0x0D));
        }
        do {                                             /* L94B6: the saucer rises from below */
            for (int x = 3; x; --x) m5_move_up(x);
            SAUCER(1);
        } while (R5(E_Y + 3) != 0x63);
        SAUCER_WAIT(0x78);
        W5(E_YV + 3, 1);
        do { m5_move_up(3); SAUCER(1); } while (R5(E_Y + 3) != 0x53);   /* L94D2: Wily stands up */
        for (W5(0x0F, 0xB4); R5(0x0F); W5(0x0F, R5(0x0F) - 1)) SAUCER(0);   /* L94E5 */
        W5(E_PHASE + 1, 0);
        do { m5_move_down(3); SAUCER(1); } while (R5(E_Y + 3) != 0x63);   /* L94F1: and sits down */
        W5(E_T1 + 1, 0); W5(E_T2 + 1, 0);
        MARK("flight");
        for (;;) {                                       /* L9508: the flight over the castle */
            if (!R5(E_T1 + 3)) {
                uint8_t y = R5(E_T2 + 3), a = b17(A_SAUCER_PATH + y);
                if (!a) break;
                W5(E_T1 + 3, b17(A_SAUCER_PATH + 2 + y));
                W5(E_PHASE + 3, b17(A_SAUCER_PATH + 3 + y));
                m5_set_dir(3, b17(A_SAUCER_PATH + 1 + y), a);
                W5(E_T2 + 3, R5(E_T2 + 3) + 4);
                if (R5(E_T2 + 3) == 0x34) {              /* the halves close: one sprite from here */
                    W5(E_TYPE + 1, 0); W5(E_TYPE + 2, 0);
                    m5_set_sub(3, 0x60);
                    W5(E_Y + 3, R5(E_Y + 3) + 0x0C);
                }
            }
            m5_move_dir_x(3);
            m5_move_dir_y(3);
            follow();
            W5(E_T1 + 3, R5(E_T1 + 3) - 1);
            if (R5(Z_NTSEL) | R5(Z_SY)) {                /* the castle scrolls into view */
                W5(Z_SY, R5(Z_SY) + 2);
                if (R5(Z_SY) == 0xF0) { W5(Z_NTSEL, 0); W5(Z_SY, 0); }
            }
            W5(Z_TICK, 0); W5(E_TIMER + 1, 0); W5(E_TIMER + 2, 0); W5(E_TIMER + 3, 0);
            SAUCER(1);
        }
        /* L958A: into the Wily map (L92FD) */
        map_setup(0x12);
        W5(Z_PAL_DIRTY, 0xFF);
        oam_copy(0x20, 0x18);
        Q5.scene = MM6_SCENE5_WILY_MAP;
        goto wily_rest;
    }
}
/* the scripts' resume points are build-specific: a savestate records which build it came from */
enum { SCRIPT_YIELDS = __COUNTER__ };
#define SCRIPT_FINGERPRINT ((uint32_t)SCRIPT_YIELDS << 16 ^ m5_ending_yields() << 8 ^ (uint32_t)sizeof(M5) ^ 0x5C500000u)

/* ---- the host: MM6's castle-map screen -------------------------------------------------------- */
static void ram_init(void)
{
    memset(Q5.ram, 0, sizeof Q5.ram);
    for (int i = 0; i < 8; ++i) W5(0xDC + i, 0x88);
    W5(Z_CTRL, 0x88); W5(Z_MASK, 0x18);   /* $FF: F:FE9C (boot: $88, 8x8 sprites at $1000) */
    W5(Z_IRQ, 1); W5(Z_LINE, 0x88); W5(0xA1, 0x40);
    W5(Z_PRG8, 0x17); W5(Z_PRGA, 0x10);
    /* the sprite banks R3-R5 ($ED-$EF) as MM5's stage select (17:L89FC, set $8B74 + $26) leaves them:
     * the maps (L968A) set only R0-R2, their markers use these */
    for (int i = 3; i < 6; ++i) W5(Z_BANK0 + i, b17(A_SEL_SET + 0x26 + (unsigned)i));
    for (int i = 0; i < 32; ++i) { W5(PAL + i, 0x0F); W5(PAL_T + i, 0x0F); }
    memset(Q5.ram + 0x200, 0xF8, 256);
    for (int x = 0; x < 0x18; ++x) W5(E_SPAWN + x, 0xFF);
    W5(0x780, 0xFF);
    memset(Q5.pal, 0x0F, sizeof Q5.pal);
    memset(Q5.oam, 0xF8, sizeof Q5.oam);
    Q5.mask = 0x18; Q5.ctrl = 0x88; Q5.mir = 1; W5(Z_MIRROR, 1);
    Q5.dirty_nt = Q5.dirty_chr = 1;
}
/* MM5's machine as Dark Man 4 leaves it for L9331 (MM5 recomp, the stage cleared: player state $14
 * walk to x $38, then $10): Mega Man (type 1) standing (anim 1, facing right), the stage's own
 * banks $26 = $0B / $27 = 8 (L9331 draws Dark Man 4's screen 6: the text room), its palette
 * (0B:$A988 BG, F:$D4B2 / $D4BA sprites) and sprite banks. */
static void reveal_init(void)
{
    W5(Z_STAGE, 0x0B); W5(Z_STAGE2, 0x08); W5(0x6C, 0x0B); W5(0x6F, 0x0F);
    W5(E_TYPE, 1); W5(E_X, 0x38); W5(E_Y, 0xB4); W5(E_FLAGS, 0xA0); m5_set_sub(0, 1); W5(E_TIMER, 1);
    W5(Z_TICK, 102);                                     /* (anim timer and draw order as measured at L9331's entry) */
    W5(0x2D, 0x80); W5(0xB0, 0x9C);                      /* his meter on, full: L9331's first frame still draws it */
    W5(E_SPAWN, 0xFF);
    /* Dark Man 4's banks: its stage header 0B:$A980 (R0, R1); the buster's sprite bank 01:$85F1[$50 = 0]
     * (F:D404); R2, R4 claimed by the entity renderer each frame, R5 = R4 + 1 */
    W5(Z_BANK0, m5_b(0x0B, 0xA980)); W5(Z_BANK0 + 1, m5_b(0x0B, 0xA981)); W5(Z_BANK0 + 2, 0);
    W5(Z_BANK0 + 3, m5_b(0x01, 0x85F1)); W5(Z_BANK0 + 4, 0xFF); W5(Z_BANK0 + 5, 0);
    /* its IRQ split (mode 2 at line $BF: nametable $2000's rows 24-29 below) and the screen the stage
     * left in $2000 (screen 0, camera $F9 = 0; vertical mirroring $2C = 0): L9331 changes neither, so
     * that strip stays under the text (in the text's CHR) and under the Wily map */
    W5(Z_MODE, 2); W5(Z_LINE, 0xBF);
    m5_mirror(0);
    W5(Z_SCREEN, 0); W5(0x10, 0);
    m5_draw_screen();
    for (int i = 0; i < 16; ++i) { uint8_t c = m5_b(0x0B, 0xA988 + i); W5(PAL + i, c); W5(PAL_T + i, c); }
    for (int i = 0; i < 8; ++i) {
        uint8_t c = bf(F_PAL_SPR01 + i); W5(0x610 + i, c); W5(0x630 + i, c);
        c = bf(F_PAL_SPR23 + i); W5(0x618 + i, c); W5(0x638 + i, c);
    }
    W5(Z_PAL_DIRTY, 0xFF);
    W5(Z_BOSS, 1);
}

int mm6_scene5_begin(int scene, int arg)
{
    if (!s_on || !mm6_crossover_mm5() || scene < MM6_SCENE5_DARK_MAP || scene > MM6_SCENE5_ENDING) return 0;
    if ((scene == MM6_SCENE5_DARK_MAP || scene == MM6_SCENE5_WILY_MAP) && (arg < 0 || arg > 3)) return 0;
    memset(&Q5, 0, sizeof Q5);
    Q5.phase = M5_PENDING;
    Q5.scene = (uint8_t)scene;
    Q5.arg = (uint8_t)arg;
    if (dbg()) fprintf(stderr, "[scene5] scene %d (%02X) pending\n", scene, arg);
    return 1;
}

int mm6_scene5_on_map(void)
{
    if (Q5.phase != M5_PENDING || cyc_mod_isolated() || !mm6_crossover_mm5()) return 0;
    uint8_t sc = Q5.scene, arg = Q5.arg;
    memset(&Q5, 0, sizeof Q5);
    Q5.scene = sc; Q5.arg = arg;
    for (unsigned i = 0; i < 9; ++i) Q5.saved[i] = R(k_saved[i]);
    ram_init();
    /* MM5's castle progress $6F for the leg about to be walked */
    if (sc == MM6_SCENE5_DARK_MAP) W5(0x6F, (1u << arg) - 1);
    else if (sc == MM6_SCENE5_WILY_MAP) W5(0x6F, 0x0F | ((1u << arg) - 1) << 4);
    else W5(0x6F, sc == MM6_SCENE5_REVEAL ? 0x0F : 0xFF);
    if (sc == MM6_SCENE5_REVEAL) reveal_init();
    Q5.phase = M5_RUN;
    W(M_FD, 0);
    cyc_mod_io_write(0x2001, 0);
    W(0xDC, 0x1A);                                       /* MM6: its silent track */
    if (sc == MM6_SCENE5_ENDING) m5_ending_start();
    if (dbg()) fprintf(stderr, "[scene5] scene %d starts\n", sc);
    CycModRegs r;
    cyc_mod_regs(&r);
    uint8_t s = (uint8_t)(r.s - 2);                      /* push $BB4E: "return" to BB4F */
    W(0x0100 + (uint8_t)(s + 1), 0x4E);
    W(0x0100 + (uint8_t)(s + 2), 0xBB);
    r.s = s;
    cyc_mod_set_regs(&r);
    return 1;
}

static void end_scene(void)
{
    for (unsigned i = 0; i < 9; ++i) W(k_saved[i], Q5.saved[i]);
    for (int i = 0; i < 256; ++i) W(0x0200 + i, 0xF8);
    W(M_FD, 0);
    W(0x48, 0x50);                                       /* the NMI turns rendering off */
    mm6_music_mm5_scene(0xF0);                           /* the next screen starts its own music */
    if (dbg()) fprintf(stderr, "[scene5] scene %d done after %u frames\n", Q5.scene, Q5.frames);
}

int mm6_scene5_on_wait(void)
{
    if (Q5.phase != M5_RUN || cyc_mod_isolated()) return 0;
    CycModRegs r;
    cyc_mod_regs(&r);
    uint16_t lo = (uint16_t)(0x0100 + (uint8_t)(r.s + 1)), hi = (uint16_t)(0x0100 + (uint8_t)(r.s + 2));
    if ((R(lo) | R(hi) << 8) != 0xBB53) return 0;
    flush_sounds();
    if (Q5.fin) {
        end_scene();
        Q5.phase = Q5.scene == MM6_SCENE5_ENDING ? M5_SELECT : M5_OFF;
        W(lo, 0x9D); W(hi, 0xBB);                        /* after the wait: BB9E RTS */
    } else {
        Q5.pad = R(0x42);
        m5_idle();                                       /* the idle thread first (F:DB46: thread slot 0) */
        if (Q5.scene == MM6_SCENE5_ENDING) m5_ending_step(); else script();
        m5_nmi();
        present();
        flush_sounds();
        W(lo, 0x4E); W(hi, 0xBB);                        /* after the wait: BB4F again */
        cyc_mod_io_write(0x2001, Q5.mask);
    }
    r.a = 1;
    cyc_mod_set_regs(&r);
    return 1;
}

/* 3E:CDC0 after the ending: MM6's stage select (CD41) on the MM5 page */
int mm6_scene5_on_select(void)
{
    if (Q5.phase != M5_SELECT || cyc_mod_isolated()) return 0;
    memset(&Q5, 0, sizeof Q5);
    W(0x51, 0);
    mm6_select_show_game(5);
    mm6_save_write();
    CycModRegs r;
    cyc_mod_regs(&r);
    uint8_t s = (uint8_t)(r.s - 2);                      /* push $CD40: the RTS goes to CD41 */
    W(0x0100 + (uint8_t)(s + 1), 0x40);
    W(0x0100 + (uint8_t)(s + 2), 0xCD);
    r.s = s;
    cyc_mod_set_regs(&r);
    if (dbg()) fprintf(stderr, "[scene5] back to the stage select\n");
    return 1;
}

int mm6_scene5_active(void) { return Q5.phase == M5_RUN; }
/* mm6_skip.c: A held 3 s during the ending; now = 1 ends it as its last screen's exit does */
int mm6_scene5_skip_ending(int now)
{
    if (Q5.phase != M5_RUN || Q5.scene != MM6_SCENE5_ENDING || Q5.fin) return 0;
    if (now) Q5.fin = 1;
    return 1;
}
int mm6_scene5_wanted(void) { return s_on; }

/* ---- the select page's centre cell (MM5 17:L80E1 / L8AF1) ----------------------------------------
 * MM5's stage select (pseudo-stage $10 / $0F, screen 2; CHR and palette 17:L89FC y = $26; sprites
 * 17:L8A29 y = $10) has Mega Man's face in its centre cell: BG tiles at rows 12-15 / columns 14-17 and
 * sprites 8-15 ($0220-$023F). With the 8 Robot Masters beaten L8AF1 flashes the backdrop 16 times
 * (xor $3F, 2 frames each: $0610, which lands on $3F00), then writes Dark Man's face: the nametable
 * patch $8E8F (4 x 4 tiles and two attribute bytes) and 8 sprites $8EB1 over sprites 8-15. On MM6's
 * select page both pictures (MM5's select CHR and colours) are drawn into the centre cell's 16 BG
 * tiles (the tile numbers MM6's own centre picture uses), each 16x16 block in the page palette that
 * draws it best, as mm6_scene4.c does for MM4. Pictures: 0 Mega Man, 1 Dark Man. */
#define PIC_BACK 0xFF                                    /* MM5 colour 0: the backdrop */
static int s_pic_ok;                                     /* computed once from the ROM (no state) */
static uint8_t s_pic[2][32][32];                         /* NES colour per pixel, or PIC_BACK */
static void pic_tile(int k, const uint8_t *chr, unsigned tile_addr, int px0, int py0, uint8_t attr, const uint8_t *pal4, int sprite)
{
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) {
            int tx = (sprite && (attr & 0x40)) ? 7 - x : x, ty = (sprite && (attr & 0x80)) ? 7 - y : y;
            const uint8_t *t = chr + tile_addr;
            int c = (t[ty] >> (7 - tx) & 1) | (t[8 + ty] >> (7 - tx) & 1) << 1;
            int py = py0 + y, px = px0 + x;
            if (py < 0 || py >= 32 || px < 0 || px >= 32) continue;
            if (c) s_pic[k][py][px] = pal4[c];
            else if (!sprite) s_pic[k][py][px] = PIC_BACK;
        }
}
static void build_pics(void)
{
    if (s_pic_ok || !mm6_crossover_mm5()) return;
    M5 *keep = malloc(sizeof Q5);                        /* the screen decoder writes Q5: borrow it */
    if (!keep) return;
    memcpy(keep, &Q5, sizeof Q5);
    memset(&Q5, 0, sizeof Q5);
    ram_init();
    /* 17:L80E1: $26 = $10, $27 = $0F, screen 2 into $2000 (rendering off) */
    W5(Z_STAGE, 0x10); W5(Z_STAGE2, 0x0F); W5(0x10, 0); W5(Z_SCREEN, 2);
    m5_draw_screen();
    uint8_t nt[0x400], ram[0x800];
    memcpy(nt, Q5.ciram, sizeof nt);
    memcpy(ram, Q5.ram, sizeof ram);
    memcpy(&Q5, keep, sizeof Q5);
    free(keep);
    static uint8_t chr[0x2000];
    uint8_t banks[6], pal[32];
    for (int i = 0; i < 6; ++i) banks[i] = b17(A_SEL_SET + 0x26 + i);
    for (int i = 0; i < 32; ++i) pal[i] = b17(A_SEL_SET + 6 + 0x26 + i);
    for (unsigned a = 0; a < 0x2000; ++a) {
        unsigned bank = a < 0x1000 ? (banks[a >> 11] & 0xFE) + ((a >> 10) & 1) : banks[2 + ((a - 0x1000) >> 10)];
        chr[a] = chr_rom(bank, a);
    }
    (void)ram;
    /* the open face: patch records [hi, lo, n-1, bytes...] at $8E8F (4 tile rows, 2 attribute bytes) */
    uint8_t fnt[0x400];
    memcpy(fnt, nt, sizeof fnt);
    for (unsigned p = A_CENTRE_NT; b17(p) != 0xFF && p < A_CENTRE_NT + 64;) {
        unsigned a = (unsigned)b17(p) << 8 | b17(p + 1), n = b17(p + 2) + 1u;
        for (unsigned i = 0; i < n; ++i) if (a + i >= 0x2000 && a + i < 0x2400) fnt[a + i - 0x2000] = b17(p + 3 + i);
        p += 3 + n;
    }
    for (int k = 0; k < 2; ++k) {
        const uint8_t *m = k ? fnt : nt;
        for (int row = 0; row < 4; ++row)
            for (int col = 0; col < 4; ++col) {
                int r = 12 + row, cc = 14 + col;
                uint8_t v = m[r * 32 + cc], at = m[0x3C0 + (r / 4) * 8 + cc / 4];
                int sel = (at >> (((r % 4) / 2) * 4 + ((cc % 4) / 2) * 2)) & 3;
                uint8_t p4[4] = {0, pal[sel * 4 + 1], pal[sel * 4 + 2], pal[sel * 4 + 3]};
                pic_tile(k, chr, (unsigned)v * 16, col * 8, row * 8, 0, p4, 0);   /* PPUCTRL $88: BG at $0000 */
            }
        /* sprites 8-15: MM5's own ($8C96 + $10 + $20) closed, Dark Man's ($8EB1) open; cell origin x $70, y $60 */
        for (int sp = 7; sp >= 0; --sp) {
            unsigned o = k ? A_CENTRE_OAM + 4u * sp : A_SEL_OAM + 0x10 + 0x20 + 4u * sp;
            uint8_t y0 = b17(o), tile = b17(o + 1), a = b17(o + 2), x0 = b17(o + 3);
            if (y0 >= 0xEF) continue;
            uint8_t p4[4] = {0, pal[16 + (a & 3) * 4 + 1], pal[16 + (a & 3) * 4 + 2], pal[16 + (a & 3) * 4 + 3]};
            pic_tile(k, chr, 0x1000 + (unsigned)tile * 16, x0 - 0x70, y0 + 1 - 0x60, a, p4, 1);
        }
    }
    s_pic_ok = 1;
}
static int rgb_dist(uint8_t a, uint8_t b)               /* NES colours, rough luma/chroma distance */
{
    static const uint32_t k[64] = {
        0x626262, 0x002E98, 0x0C11C2, 0x3B00C2, 0x650098, 0x7D004E, 0x7D0000, 0x651900,
        0x3B3600, 0x0C4F00, 0x005B00, 0x005900, 0x00494E, 0x000000, 0x000000, 0x000000,
        0xABABAB, 0x0064F4, 0x3539FF, 0x7621FF, 0xAE0AF4, 0xC80F86, 0xC82100, 0xAE4800,
        0x766E00, 0x359100, 0x00A200, 0x009F1E, 0x008791, 0x000000, 0x000000, 0x000000,
        0xFFFFFF, 0x4AB5FF, 0x858CFF, 0xC872FF, 0xFF58FF, 0xFF5BD6, 0xFF7262, 0xFF9A1E,
        0xC8C000, 0x85E300, 0x4AF423, 0x1FF173, 0x1ED9E5, 0x4E4E4E, 0x000000, 0x000000,
        0xFFFFFF, 0xB6E1FF, 0xCED1FF, 0xE9C3FF, 0xFFB7FF, 0xFFB9F0, 0xFFC3B6, 0xFFD39A,
        0xE9E381, 0xCEEF7C, 0xB6F68E, 0xA4F5B8, 0xA3EBEF, 0xB8B8B8, 0x000000, 0x000000};
    uint32_t p = k[a & 63], q = k[b & 63];
    int dr = (int)(p >> 16) - (int)(q >> 16), dg = (int)(p >> 8 & 255) - (int)(q >> 8 & 255), db = (int)(p & 255) - (int)(q & 255);
    return 3 * dr * dr + 4 * dg * dg + 2 * db * db;
}
static int pic_draw(int k)
{
    build_pics();
    if (!s_pic_ok) return 0;
    size_t len;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x400) return 0;
    uint8_t pal[32];
    for (int i = 0; i < 32; ++i) pal[i] = R(0x360 + i);
    uint8_t ids[4][4], tiles[16][16], blockpal[4];
    if (!mm6_select_centre_ids(ids)) return 0;           /* [C1] no tile shared with the empty cells */
    memset(tiles, 0, sizeof tiles);
    for (int q = 0; q < 4; ++q) {
        long best = -1; int bp = 0;
        for (int p = 0; p < 4; ++p) {
            long e = 0;
            for (int y = (q / 2) * 16; y < (q / 2) * 16 + 16; ++y)
                for (int x = (q % 2) * 16; x < (q % 2) * 16 + 16; ++x) {
                    if (s_pic[k][y][x] == PIC_BACK) continue;
                    int m = -1;
                    for (int c = 1; c < 4; ++c) { int d = rgb_dist(s_pic[k][y][x], pal[p * 4 + c]); if (m < 0 || d < m) m = d; }
                    e += m;
                }
            if (best < 0 || e < best) { best = e; bp = p; }
        }
        blockpal[q] = (uint8_t)bp;
        for (int y = (q / 2) * 16; y < (q / 2) * 16 + 16; ++y)
            for (int x = (q % 2) * 16; x < (q % 2) * 16 + 16; ++x) {
                if (s_pic[k][y][x] == PIC_BACK) continue;
                int m = -1, v = 1;
                for (int c = 1; c < 4; ++c) { int d = rgb_dist(s_pic[k][y][x], pal[bp * 4 + c]); if (m < 0 || d < m) { m = d; v = c; } }
                uint8_t *t = tiles[(y / 8) * 4 + x / 8];
                if (v & 1) t[y & 7] |= (uint8_t)(0x80 >> (x & 7));
                if (v & 2) t[8 + (y & 7)] |= (uint8_t)(0x80 >> (x & 7));
            }
    }
    unsigned bg = (R(0xFC) & 0x10) ? 0x1000 : 0;          /* MM6's BG pattern table */
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            for (int b = 0; b < 16; ++b) cyc_mod_chr_poke((uint16_t)(bg + ids[r][c] * 16 + b), tiles[r * 4 + c][b]);
    for (int q = 0; q < 4; ++q) {                        /* attribute: rows 12-15, cols 14-17 */
        int row = 12 + (q / 2) * 2, col = 14 + (q % 2) * 2;
        size_t at = 0x3C0 + (size_t)(row / 4) * 8 + (size_t)(col / 4);
        int shift = ((row % 4) / 2) * 4 + ((col % 4) / 2) * 2;
        uint8_t v = (uint8_t)((ci[at] & ~(3 << shift)) | (blockpal[q] << shift));
        cyc_mod_ciram_upload(at, &v, 1);
    }
    if (dbg()) fprintf(stderr, "[scene5] centre %s: tiles %02X.. pal %d%d%d%d\n", k ? "dark man" : "mega man", ids[0][0], blockpal[0], blockpal[1], blockpal[2], blockpal[3]);
    return 1;
}
/* state -1 (another page): MM6's own centre tiles back (MM6's select art, PRG bank $11 at $22000 as
 * mm6_select.c reads it), as mm6_scene4.c's centre_restore */
static void centre_restore(void)
{
    static uint8_t mm6[0x1000];                          /* ROM cache (no state) */
    static int have = -1;
    if (have < 0) {
        size_t size = cyc_mod_copy_cart_payload(NULL, 0);
        uint8_t *img = size >= 0x22000 + 0x1000 ? malloc(size) : NULL;
        have = img && cyc_mod_copy_cart_payload(img, size) == size;
        if (have) memcpy(mm6, img + 0x22000, sizeof mm6);
        free(img);
    }
    size_t len;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!have || !ci || len < 0x400 || (R(0xFC) & 0x10)) return;
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) {
            unsigned id = ci[(12 + r) * 32 + 14 + c];
            for (int b = 0; b < 16; ++b) cyc_mod_chr_poke((uint16_t)(id * 16 + b), mm6[id * 16 + b]);
        }
}
int mm6_scene5_centre_draw(int state)
{
    if (state == -1) { if (s_on) centre_restore(); return 0; }
    if (state < 0 || state > 2 || !s_on || !mm6_crossover_mm5()) return 0;
    return pic_draw(state == 0 || (state == 1 && !(mm6_wily5_flags() & 0x40)) ? 0 : 1);   /* [S5] 0x40: the flash seen */
}
/* each select frame on the MM5 page: MM6's own centre sprites (its Mega Man face: tiles 0-6 inside
 * the centre cell) hidden; the cell shows MM5's picture */
void mm6_scene5_centre_sprites(void)
{
    if (!s_on || !s_pic_ok) return;
    for (int i = 0; i < 64; ++i) {
        uint16_t o = (uint16_t)(0x200 + i * 4);
        uint8_t y = R(o), t = R(o + 1), x = R(o + 3);
        if (t <= 6 && y >= 0x5F && y < 0x80 && x >= 0x70 && x < 0x90) W(o, 0xF8);
    }
}
/* L8AF1: t = 0: Mega Man's face; t = 0..31: the backdrop flashes (xor $3F every 2 frames, 16 times:
 * MM6's palette entries 0 and $10, as MM5's $0610 lands on $3F00); t = 32: Dark Man's face (MM5
 * writes the patch right after the last flash's wait; its sprites show the frame after). Pure
 * function of t (t is the flow's state). */
int mm6_scene5_flash_frame(int t)
{
    if (!s_on || !mm6_crossover_mm5() || t < 0) return 0;
    static const uint8_t backdrop = 0x0F;                /* MM6's select backdrop (constant: palette set $25) */
    if (t == 0) pic_draw(0);
    if (t < 32) {
        uint8_t c = (t >> 1) & 1 ? backdrop : (uint8_t)(backdrop ^ 0x3F);
        W(0x0360, c); W(0x0370, c);
        W(0x46, R(0x46) + 1);
        return 1;
    }
    W(0x0360, backdrop); W(0x0370, backdrop);
    W(0x46, R(0x46) + 1);
    pic_draw(1);
    return 0;
}

/* QA: MM6_SCENE5=dmap:N | reveal | wmap:N | ending plays that scene MM6_SCENE5_AT frames (default
 * 2400) into the run, from a crossover stage ($F0 = 4: MM6's castle-map screen, then the stage again
 * / the select). dmap:N = the Dark Man map before Dark Man N+1; wmap:N before Wily N+1. Called every
 * frame_end. */
void mm6_scene5_frame(uint32_t frame)
{
    frame_end();
    static int done;
    const char *e = getenv("MM6_SCENE5");
    if (done || !e || !*e || !s_on || cyc_mod_isolated() || Q5.phase != M5_OFF) return;
    const char *at = getenv("MM6_SCENE5_AT");
    if (frame < (uint32_t)(at ? atoi(at) : 2400) || mm6_crossover_current() < 0 || R(0xF0) != 0) return;
    int sc = 0, arg = 0;
    if (!strncmp(e, "dmap:", 5)) { sc = MM6_SCENE5_DARK_MAP; arg = atoi(e + 5) & 3; }
    else if (!strcmp(e, "reveal")) sc = MM6_SCENE5_REVEAL;
    else if (!strncmp(e, "wmap:", 5)) { sc = MM6_SCENE5_WILY_MAP; arg = atoi(e + 5) & 3; }
    else if (!strcmp(e, "ending")) sc = MM6_SCENE5_ENDING;
    done = 1;
    if (sc && mm6_scene5_begin(sc, arg)) { W(0xF0, 4); fprintf(stderr, "[scene5] QA: scene %s at frame %u\n", e, frame); }
}

/* ---- savestate --------------------------------------------------------------------------------- */
static int ss_get(uint8_t *out, int cap)
{
    uint32_t fp = SCRIPT_FINGERPRINT;
    if (cap < (int)(sizeof Q5 + 4)) return -1;
    memcpy(out, &fp, 4);
    memcpy(out + 4, &Q5, sizeof Q5);
    return (int)(sizeof Q5 + 4);
}
static int ss_valid(const uint8_t *in, int len)
{
    uint32_t fp = SCRIPT_FINGERPRINT;
    if (!len) return 1;
    return in && len == (int)(sizeof Q5 + 4) && !memcmp(in, &fp, 4) && in[4 + offsetof(M5, phase)] <= M5_SELECT;
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&Q5, in + 4, sizeof Q5); else memset(&Q5, 0, sizeof Q5);
    Q5.dirty_nt = Q5.dirty_chr = 1;                      /* CIRAM / CHR RAM are restored with the machine */
    return 1;
}

void mm6_scene5_enable(int on)
{
    s_on = on != 0 && !(getenv("MM6_SCENE5_OFF") && *getenv("MM6_SCENE5_OFF"));   /* QA: regressions without it */
    mm6x4_layer_ext4(s_on ? ext_split : NULL);
    if (!s_on) memset(&Q5, 0, sizeof Q5);
}
NES_MOD_CONSTRUCTOR(register_mm6_scene5)
{
    nes_mod_register_savestate_hook("mm6.scene5", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.scene5", ss_valid);
}
