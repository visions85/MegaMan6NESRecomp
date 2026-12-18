/* MM3's endgame cutscenes in MM6's castle-map screen (mm6_scene3.h): the Gamma cutscene and the
 * Wily map (MM3 bank $0B), and the host for the ending (mm6_ending3.c). Research:
 * tools/crossover/mm3/MM3_ENDGAME_STAGES.md section 5 (and section 0's label corrections); design
 * tools/crossover/mm3/WILY3_DESIGN.md "Cutscenes". The pattern is MM2's (mm6_scene2.c).
 *
 * How it runs. The castle flow (mm6_wily3.c) calls mm6_scene3_begin(scene, arg) and sets
 * $F0 = 4, so MM6 runs CDBD (its castle-map screen, 3B:BA9D). mm6_scene2.c's hook at 3B:BB4C asks
 * mm6_scene3_on_map() first: the screen is taken over (MM6's bytes saved, "return" pushed to
 * BB4E so MM6 continues at BB4F: LDA #$F0 / JSR C5F6). Its hook at 3E:C5F6 (from BB51) asks
 * mm6_scene3_on_wait(): one MM3 frame runs per MM6 frame wait (the return address is put back to
 * BB4E), and when the scene ends the return becomes BB9D, so MM6 RTSes out of the map routine and
 * CD49 loads the stage the castle flow chose ($51). After the ending, mm6_ending2.c's hook at
 * 3E:CDC0 asks mm6_scene3_on_select(): MM6's stage select (CD41) on the MM3 page.
 *
 * The MM3 side is a model of MM3's machine (mm6_scene3_int.h): MM3's own code transcribed into C
 * against a copy of MM3's RAM, its routines (bank $1A/$1B/$19/$14/$15 sprite animation and OAM,
 * fades, metatile fill, bank $0E text streamer, sound queue) and an NMI model. Every asset is
 * read from the MM3 ROM at run time; the addresses below are MM3 labels (bank $0B unless named).
 *
 * MM3's IRQ effects. MM3 shows its text window (game mode $11) with a mid-frame CHR swap: below
 * scanline $5E the BG uses CHR $66 / $72 (irq_chr_swap_only). MM6 has 8 KB of CHR RAM, so the
 * picture is built as one BG pattern table: the tiles the text rows show from $66 / $72 are put
 * into tile numbers the upper part does not use, and the text rows of the nametable MM6 shows
 * use those numbers (MM3's own nametable is kept in M.ciram; only the copy in MM6's CIRAM is
 * renumbered). Same pixels, no split.
 *
 * Sound: MM3's sound queue ($DC-$E3) goes to the mod's MM3 driver (mm6_music_mm3_scene). MM6 is
 * asked for its silent track $1A when a scene starts. */
#include "mm6_scene3.h"
#include "mm6_scene3_int.h"
#include "mm6_crossover.h"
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

M3 M;
static int s_on;
static int dbg(void) { static int d = -1; if (d < 0) { const char *e = getenv("MM6_SCENE3_DEBUG"); d = e && *e ? atoi(e) > 1 ? 2 : 1 : 0; } return d; }

/* ---- MM3 labels ---------------------------------------------------------------------------- */
enum {                                  /* bank $0B (bank0B_cutscenes.asm) */
    A_P1_PAL      = 0x8655,             /* cutscene_phase1_palette_table, 32 */
    A_P2_PAL      = 0x8675,             /* cutscene_phase2_palette_table, 32 */
    A_WM_PAL      = 0x8695,             /* wily_map_palette_table, 32 */
    A_P1_CHR      = 0x86B5,             /* cutscene_phase1_chr_bank_table, 6 */
    A_P2_CHR      = 0x86BB,             /* cutscene_phase2_chr_bank_table, 6 */
    A_WM_CHR      = 0x86C1,             /* wily_map_chr_bank_table, 6 */
    A_P1_CYCLE    = 0x86C7,             /* cutscene_phase1_palette_cycle_table, 6 x 3 */
    A_P2_FLASH    = 0x86D9,             /* cutscene_phase2_flash_palette_table, 2 x 3 */
    A_TWINKLE     = 0x86DF,             /* cutscene_star_twinkle_color_table, 4 */
    A_P1_ANIM     = 0x86E3,             /* cutscene_phase1_entity_anim_table, 2 */
    A_P1_X        = 0x86E5,             /* cutscene_phase1_entity_x_table, 2 */
    A_P1_Y        = 0x86E7,             /* cutscene_phase1_entity_y_table, 2 */
    A_P1_DECO     = 0x86E9,             /* cutscene_phase1_deco_oam_table, 8 */
    A_WM_SCENERY  = 0x86F1,             /* wily_map_scenery_oam_table, 40 */
    A_WM_MPOS     = 0x8719,             /* wily_map_marker_pos_table, 20 */
    A_SINE_SUB    = 0x872D,             /* cutscene_sinusoidal_accel_sub_table, 4 */
    A_SINE_WHOLE  = 0x8731,             /* cutscene_sinusoidal_accel_whole_table, 4 */
    A_STARS       = 0x8735,             /* cutscene_star_field_y / tile / attr / x tables (interleaved) */
    A_WM_BLINK    = 0x875E,             /* wily_map_marker_oam_off_table, 4 */
    A_WM_DOFF     = 0x8762,             /* wily_map_marker_data_off_table, 6 */
    A_WM_COUNT    = 0x8768,             /* wily_map_marker_count_table, 6 */
    A_WM_RBASE    = 0x876E,             /* wily_map_reveal_oam_base_table, 6 */
    A_WM_SPR      = 0x8774,             /* wily_map_marker_sprite_data / _tiles / _attrs / _xpos */
};
enum {                                  /* bank $0E (bank0E_cutscene_text.asm) */
    A_ROW_LO_A = 0xA09D, A_ROW_LO_B = 0xA09E, A_ROW_HI_A = 0xA0A1, A_ROW_HI_B = 0xA0A2,
    A_STR_LO = 0xA0A5, A_STR_HI = 0xA0B3,
};
enum { A_STAGE_BANK = 0xC8B9 };         /* bank $1E: ensure_stage_bank_table */

/* MM6 RAM driven while a scene runs (restored at the end), as mm6_scene2.c */
enum { M_FB = 0xFB, M_FC = 0xFC, M_FA = 0xFA, M_F7 = 0xF7, M_F9 = 0xF9, M_F8 = 0xF8, M_F4 = 0xF4, M_FD = 0xFD,
       M_SY = 0x069C, M_SX = 0x069D };
static const uint16_t k_saved[9] = {M_FB, M_FC, M_FA, M_F7, M_F9, M_F8, M_F4, M_SY, M_SX};

/* ---- ROM access ----------------------------------------------------------------------------- */
const uint8_t *m3_prg(unsigned bank8, unsigned addr)
{
    const uint8_t *p = mm6_crossover_mm3();
    return p ? p + (bank8 & 0x1F) * 0x2000u + (addr & 0x1FFFu) : NULL;
}
uint8_t m3_b(unsigned bank8, unsigned addr) { return m3_prg(bank8, addr)[0]; }
static const uint8_t *chr1k(unsigned n) { return mm6_crossover_mm3() + 0x40000u + (n & 0x7F) * 0x400u; }
static uint8_t b0B(unsigned a) { return m3_b(0x0B, a); }

/* ---- MM3's routines on the RAM model ------------------------------------------------------- */
void m3_snd(uint8_t id)                                  /* submit_sound_ID */
{
    uint8_t x = R3(0xDA);
    if (R3(0xDC + x) != 0x88) return;
    W3(0xDC + x, id);
    W3(0xDA, (x + 1) & 7);
}
void m3_snd_d9(uint8_t id) { W3(0xD9, id); m3_snd(id); }

void m3_prepare_oam(void)                                /* prepare_oam_buffer */
{
    unsigned x;
    if (R3(0x30) == 0x07) x = 0x6C;
    else {
        x = R3(0x97);
        if (x == 4) W3(0x200, 0xF8);
        if (!R3(0x50) && R3(0x72)) x = 0x30;
    }
    do { W3(0x200 + x, 0xF8); x = (x + 4) & 0xFF; } while (x);
    /* $71 / $72 overlays and game mode 2 sprites: never set in these scenes (clear_entity_table) */
}

void m3_clear_entities(void)                             /* clear_entity_table */
{
    for (int x = 0x1F; x > 0; --x) { W3(0x300 + x, 0); W3(0x4C0 + x, 0xFF); }
    W3(0x71, 0); W3(0x72, 0);
}

void m3_reset_anim(int x, uint8_t a)                     /* reset_sprite_anim */
{
    W3(0x5C0 + x, a);
    W3(0x5A0 + x, 0);
    W3(0x5E0 + x, R3(0x5E0 + x) & 0x80);
}

void m3_apply_y_speed(int x)                             /* apply_y_speed: velocity, then gravity */
{
    unsigned c;
    if (R3(0x460 + x) & 0x80) {                          /* apply_y_velocity_fall */
        c = (unsigned)R3(0x3A0 + x) - R3(0x440 + x);
        W3(0x3A0 + x, c);
        unsigned y = (unsigned)R3(0x3C0 + x) - R3(0x460 + x) - ((c >> 8) & 1);
        W3(0x3C0 + x, y);
        if ((y & 0xFF) >= 0xF0) { W3(0x3C0 + x, (y & 0xFF) + 0x10); W3(0x3E0 + x, R3(0x3E0 + x) + 1); }
    } else {                                             /* apply_y_velocity_rise */
        c = (unsigned)R3(0x3A0 + x) - R3(0x440 + x);
        W3(0x3A0 + x, c);
        unsigned y = (unsigned)R3(0x3C0 + x) - R3(0x460 + x) - ((c >> 8) & 1);
        W3(0x3C0 + x, y);
        if (y & 0x100) { W3(0x3C0 + x, (y & 0xFF) - 0x10); W3(0x3E0 + x, R3(0x3E0 + x) - 1); }
    }
    if (x == 0 && R3(0xB9)) {                            /* apply_gravity: the player's float timer */
        W3(0xB9, R3(0xB9) - 1);
        if (R3(0xB9)) return;
    }
    c = (unsigned)R3(0x440 + x) - R3(0x99);
    W3(0x440 + x, c);
    uint8_t v = (uint8_t)(R3(0x460 + x) - ((c >> 8) & 1));
    W3(0x460 + x, v);
    if (!(v & 0x80) || v >= 0xF9 || R3(0x5C0 + x) == 0x13) return;
    W3(0x460 + x, 0xF9); W3(0x440 + x, 0);
}

/* write_entity_oam: sprite definition `def` of the animation bank `bank` at ($12, $13) */
static void write_oam(int x, unsigned bank, uint8_t def, uint8_t flip, uint8_t fo)
{
    unsigned dp = (unsigned)m3_b(bank, 0x8100 + def) | (unsigned)m3_b(bank, 0x8200 + def) << 8;
    uint8_t n = m3_b(bank, dp);
    unsigned ob = 0x19;
    if (n & 0x80) { n &= 0x7F; ob = 0x14; }
    W3(0xF5, ob);
    int cnt = n;
    unsigned idx = (uint8_t)(m3_b(bank, dp + 1) + fo);
    uint8_t pri = R3(0x580 + x) & 0x20;
    unsigned op = ((unsigned)m3_b(ob, 0xBE00 + idx) | (unsigned)m3_b(ob, 0xBF00 + idx) << 8) - 2;
    unsigned o = R3(0x97);
    if (!o) return;
    unsigned y = 1;
    for (;;) {
        uint8_t clip = 0xF0;
        if (R3(0x22) == 0x08 && (R3(0xF9) == 0x15 || R3(0xF9) == 0x1A)) clip = 0xB0;
        ++y;
        W3(0x201 + o, m3_b(bank, dp + y));
        uint8_t dy = m3_b(ob, op + y);
        unsigned s = (unsigned)R3(0x12) + dy;
        W3(0x200 + o, s);
        int hide = (dy & 0x80) ? !(s & 0x100) : (s & 0x100) != 0;
        if (!hide && (s & 0xFF) >= clip) hide = 1;
        ++y;
        if (!hide) {
            W3(0x202 + o, (m3_b(bank, dp + y) ^ flip) | pri);
            uint8_t dx = m3_b(ob, op + y);
            unsigned t = (unsigned)R3(0x13) + dx;
            W3(0x203 + o, t);
            hide = (dx & 0x80) ? !(t & 0x100) : (t & 0x100) != 0;
        }
        if (hide) W3(0x200 + o, 0xF8);
        else {
            o = (o + 4) & 0xFF;
            W3(0x97, o);
            if (!o) return;
        }
        if (--cnt < 0) return;
    }
}

static void entity_display(int x)                        /* process_entity_display + setup_sprite_render */
{
    uint8_t fl = R3(0x580 + x);
    if (fl & 0x10) {                                     /* world coordinates */
        unsigned s = (unsigned)R3(0x360 + x) - R3(0xFC);
        W3(0x13, s);
        unsigned hi = (unsigned)R3(0x380 + x) - R3(0xF9) - ((s >> 8) & 1);
        int vis = 0;
        if (hi & 0xFF) {
            if (!(fl & 0x08)) goto deactivate;
            uint8_t a = (uint8_t)s;
            if (!(hi & 0x100)) {} else a = (uint8_t)(-a);    /* |screen x| (carry clear = negative) */
            if (a >= 0x48) goto deactivate;
        } else if (R3(0x3E0 + x) == 0) vis = 1;
        else if (x == 0 || (R3(0x3E0 + x) & 0x80)) vis = 0;
        else goto deactivate;
        if (!vis) {                                      /* sprite_deactivate_offscreen: animate, no draw */
            W3(0x580 + x, R3(0x580 + x) & 0x7F);
            goto render;
        }
    } else W3(0x13, R3(0x360 + x));
    W3(0x12, R3(0x3C0 + x));
    W3(0x580 + x, R3(0x580 + x) | 0x80);
    if (R3(0x580 + x) & 0x04) return;
render: {
        uint8_t flip = R3(0x580 + x) & 0x40, fo = flip ? 1 : 0;
        unsigned bank;
        if (x >= 0x10 && R3(0x5A)) bank = 0x15;
        else bank = (R3(0x5C0 + x) & 0x80) ? 0x1B : 0x1A;
        W3(0xF4, bank);
        uint8_t id = R3(0x5C0 + x);
        if (!id) return;
        id &= 0x7F;
        unsigned seq = (unsigned)m3_b(bank, 0x8000 + id) | (unsigned)m3_b(bank, 0x8080 + id) << 8;
        if (!R3(0x58)) {                                 /* the animation tick */
            uint8_t t = R3(0x5E0 + x) & 0x7F;
            W3(0x5E0 + x, R3(0x5E0 + x) + 1);
            if (t == m3_b(bank, seq + 1)) {
                W3(0x5E0 + x, R3(0x5E0 + x) & 0x80);
                uint8_t st = R3(0x5A0 + x) & 0x7F;
                W3(0x5A0 + x, R3(0x5A0 + x) + 1);
                if (st == m3_b(bank, seq)) W3(0x5A0 + x, 0);
            }
        }
        if (!(R3(0x580 + x) & 0x80)) return;
        if ((R3(0x5E0 + x) & 0x80) && (R3(0x92) & 0x04)) return;
        if (x >= 0x10 && (R3(0x4E0 + x) & 0xE0)) {
            int expl = (R3(0x300 + x) & 0x40) != 0;
            if (!expl || !(R3(0x4F) & 3)) W3(0x4E0 + x, R3(0x4E0 + x) - 0x20);
            if (!expl) return;
            if (R3(0x4E0 + x) & 0x20) { write_oam(x, bank, 0xAF, flip, fo); return; }
        }
        uint8_t def = m3_b(bank, seq + 2 + (R3(0x5A0 + x) & 0x7F));
        if (!def) { W3(0x300 + x, 0); W3(0x4C0 + x, 0xFF); return; }
        write_oam(x, bank, def, flip, fo);
        return;
    }
deactivate:
    W3(0x300 + x, 0); W3(0x4C0 + x, 0xFF);
}

void m3_update_sprites(void)                             /* update_entity_sprites ($B1-$B3 bars: off here) */
{
    W3(0x95, R3(0x95) + 1);
    W3(0x4F, R3(0x4F) + 1);
    if (!(R3(0x95) & 1)) {
        for (int x = 0; x < 0x20; ++x) if (R3(0x300 + x) & 0x80) entity_display(x);
    } else {
        for (int x = 0x1F; x >= 0; --x) if (R3(0x300 + x) & 0x80) entity_display(x);
    }
}

/* ---- metatile fill (fixed bank: metatile_screen_ptr_by_id, fill_nametable_progressive) ------ */
static unsigned geo_bank(void)                           /* ensure_stage_bank */
{
    if (R3(0xF5) != 0x13) W3(0xF5, m3_b(0x1E, A_STAGE_BANK + R3(0x22)));
    return R3(0xF5);
}
void m3_metatile_ptr(uint8_t id)
{
    unsigned a = 0xAF00 + (unsigned)id * 64;
    W3(0x20, a); W3(0x21, a >> 8);
}
void m3_metatile_to_chr(void)                        /* metatile_to_chr_tiles ($06C0 4x4, $10 attr) */
{
    static const uint8_t off[4] = {0x00, 0x02, 0x08, 0x0A};
    unsigned g = geo_bank();
    unsigned lay = (unsigned)R3(0x20) | (unsigned)R3(0x21) << 8;
    unsigned mt = 0xB700 + (unsigned)m3_b(g, lay + R3(0x28)) * 4;
    uint8_t attr = 0;
    for (int q = 3; q >= 0; --q) {
        uint8_t sub = m3_b(g, mt + (unsigned)q);
        W3(0x6C0 + off[q], m3_b(g, 0xBB00 + sub));
        W3(0x6C1 + off[q], m3_b(g, 0xBC00 + sub));
        W3(0x6C4 + off[q], m3_b(g, 0xBD00 + sub));
        W3(0x6C5 + off[q], m3_b(g, 0xBE00 + sub));
        /* breakable_block_override: Gemini stages only */
        attr = (uint8_t)(attr | (m3_b(g, 0xBF00 + sub) & 3));
        if (q) attr = (uint8_t)(attr << 2);
    }
    W3(0x10, attr);
}
void m3_fill_nt(void)                                    /* fill_nametable_progressive */
{
    if (R3(0x70) == 0x40) {                              /* write_attribute_table */
        W3(0x70, 0);
        W3(0x780, 0x23 | R3(0x10)); W3(0x781, 0xC0); W3(0x782, 0x3F);
        for (int y = 0x3F; y >= 0; --y) W3(0x783 + y, R3(0x640 + y));
        W3(0x7C3, 0xFF); W3(0x19, 0xFF);
        return;
    }
    uint8_t c = R3(0x70);
    W3(0x28, c);
    unsigned hi = 0x02, lo = (unsigned)(c & 7) * 4, r = c & 0xF8;
    for (int i = 0; i < 4; ++i) { r <<= 1; hi = (hi << 1) | ((r >> 8) & 1); r &= 0xFF; }
    lo |= r;
    W3(0x781, lo);
    W3(0x794, lo + 0x20); W3(0x7A7, lo + 0x40); W3(0x7BA, lo + 0x60);
    uint8_t h = (uint8_t)(hi | R3(0x10));
    W3(0x780, h); W3(0x793, h); W3(0x7A6, h); W3(0x7B9, h);
    W3(0x782, 0x0F); W3(0x795, 0x0F); W3(0x7A8, 0x0F); W3(0x7BB, 0x0F);
    do {
        m3_metatile_to_chr();
        unsigned y = m3_b(0x1F, 0xF030 + (R3(0x28) & 3)), x = 0;
        do {
            do { W3(0x780 + y, R3(0x6C0 + x)); ++y; ++x; } while (x & 3);
            y += 0x0F;
            W3(0x640 + R3(0x28), R3(0x10));
        } while (y < 0x4C);
        W3(0x70, R3(0x70) + 1);
        W3(0x28, R3(0x28) + 1);
    } while (R3(0x28) & 3);
    W3(0x7CC, 0xFF);
    if (R3(0x28) >= 0x39) W3(0x7A6, 0xFF);
    W3(0x19, 0xFF);
}

/* ---- text streamer (bank $0E $A000-$A09C) ------------------------------------------------- */
static void text_resume(void)
{
    uint8_t y = R3(0xB8);
    if (y == 0xFF) return;
    unsigned p = (unsigned)R3(0xB6) | (unsigned)R3(0xB7) << 8;
    uint8_t a = m3_b(0x0E, p + y);
    if (a == 0xFF) { W3(0xB8, 0xFF); return; }
    if (a == 0xFE) {
        ++y; W3(0x780, m3_b(0x0E, p + y));
        ++y; W3(0x781, m3_b(0x0E, p + y));
        ++y;
    }
    W3(0x783, m3_b(0x0E, p + y));
    W3(0xB8, y + 1);
    W3(0x782, 0); W3(0x784, 0xFF); W3(0x19, 0xFF);
}
void m3_text_start(uint8_t x)
{
    W3(0xB6, m3_b(0x0E, A_STR_LO + x)); W3(0xB7, m3_b(0x0E, A_STR_HI + x));
    unsigned p = (unsigned)R3(0xB6) | (unsigned)R3(0xB7) << 8;
    W3(0xB8, 0);
    W3(0x780, m3_b(0x0E, p)); W3(0x781, m3_b(0x0E, p + 1));
    W3(0xB8, 2);
    text_resume();
}
void m3_text_tick(void) { W3(0x781, R3(0x781) + 1); text_resume(); }
void m3_text_clear_pair(int x)
{
    W3(0x780, m3_b(0x0E, A_ROW_HI_A + x)); W3(0x7A3, m3_b(0x0E, A_ROW_HI_B + x));
    W3(0x781, m3_b(0x0E, A_ROW_LO_A + x)); W3(0x7A4, m3_b(0x0E, A_ROW_LO_B + x));
    W3(0x782, 0x1F); W3(0x7A5, 0x1F);
    for (int y = 0x1F; y >= 0; --y) { W3(0x783 + y, 0); W3(0x7A6 + y, 0); }
    W3(0x7C6, 0xFF); W3(0x19, 0xFF);
}

void m3_fade_step(void)                                  /* fade_start: $0620 -> $0600 less $0F */
{
    for (int y = 0x1F; y >= 0; --y) W3(0x600 + y, R3(0x620 + y));
    for (int y = 0x1F; y >= 0; --y) {
        uint8_t v = (uint8_t)(R3(0x600 + y) - R3(0x0F));
        W3(0x600 + y, (v & 0x80) ? 0x0F : v);
    }
    W3(0x18, 0xFF);
}

void m3_fill_nametable(uint8_t hi, uint8_t tile, uint8_t attr)   /* fill_nametable (rendering off) */
{
    unsigned base = (hi & 0x0C) << 8;
    for (unsigned i = 0; i < 0x3C0; ++i) {
        unsigned a = 0x2000 + base + i, n = (a >> 10) & 3;
        unsigned page = M.mir ? n >> 1 : n & 1;
        M.ciram[page * 0x400 + (a & 0x3FF)] = tile;
    }
    for (unsigned i = 0x3C0; i < 0x400; ++i) {
        unsigned a = 0x2000 + base + i, n = (a >> 10) & 3;
        unsigned page = M.mir ? n >> 1 : n & 1;
        M.ciram[page * 0x400 + (a & 0x3FF)] = attr;
    }
    M.dirty_nt = 1;
}

/* ---- MM3's NMI (nmi.asm) on the model -------------------------------------------------------- */
static void ppu_write(unsigned a, uint8_t v)
{
    a &= 0x3FFF;
    if (a >= 0x3F00) { M.pal[a & 0x1F] = v; if (!(a & 3)) M.pal[(a & 0x1F) ^ 0x10] = v; return; }
    if (a < 0x2000) return;
    unsigned n = (a >> 10) & 3, page = M.mir ? n >> 1 : n & 1;
    M.ciram[page * 0x400 + (a & 0x3FF)] = v;
    M.dirty_nt = 1;
}
static void drain(unsigned x, unsigned inc)              /* drain_ppu_buffer(_continue) */
{
    while (x < 0x80 && !(R3(0x780 + x) & 0x80)) {
        unsigned a = (unsigned)R3(0x780 + x) << 8 | R3(0x781 + x);
        int y = R3(0x782 + x);
        for (;;) {
            ppu_write(a, R3(0x783 + x)); a += inc;
            ++x;
            if (--y < 0) break;
        }
        x += 3;
    }
}
static void m3_nmi(void)
{
    if (!(R3(0xEE) | R3(0x9A))) {
        W3(0x79, R3(0xFC)); W3(0x7A, R3(0xFD)); W3(0x78, R3(0xF8));
        if (!R3(0x50)) W3(0x7B, R3(0x5E));
        memcpy(M.oam, M.ram + 0x200, 256);
        if (R3(0x19)) { W3(0x19, 0); drain(0, 1); }
        if (R3(0x1A)) { W3(0x1A, 0); drain(0, 32); }
        if (R3(0x18)) {
            W3(0x18, 0);
            for (int i = 0; i < 32; ++i) { M.pal[i] = R3(0x600 + i); if (!(i & 3)) M.pal[i ^ 0x10] = R3(0x600 + i); }
            /* sequential writes: $3F10 / $14 / $18 / $1C (written last) mirror $3F00 / 04 / 08 / 0C */
        }
    }
    if (R3(0x78) == 0x02) { M.sx = R3(0x5F); M.sy = 0; }
    else { M.sx = R3(0x79); M.sy = R3(0xFA); }
    M.mask = R3(0xFE);
    M.ctrl = (uint8_t)(R3(0xFF) | (R3(0x7A) & 3));
    if (R3(0x1B)) {                                      /* select_CHR_banks */
        W3(0x1B, 0);
        for (int i = 0; i < 6; ++i) if (M.chr[i] != R3(0xE8 + i)) { M.chr[i] = R3(0xE8 + i); M.dirty_chr = 1; }
    }
    uint8_t mode = R3(0x78), on = R3(0x9B) != 0, line = R3(0x7B);
    if (M.sx1 != R3(0x69) || M.sx2 != R3(0x6A) || M.snt2 != R3(0x6B)) {
        M.sx1 = R3(0x69); M.sx2 = R3(0x6A);                /* the IRQ handlers' x / nametable */
        if (M.snt2 != R3(0x6B)) M.dirty_nt = 1;
        M.snt2 = R3(0x6B);
    }
    if (R3(0x50) && line >= R3(0x51)) mode = 1;
    if (mode != M.mode || on != M.irq_on || line != M.line) {
        M.mode = mode; M.irq_on = on; M.line = line;
        M.dirty_nt = M.dirty_chr = 1;                    /* the split picture changes */
    }
    W3(0x92, R3(0x92) + 1);
    W3(0x90, 0xFF);
    for (int x = 0; x < 16; x += 4)                      /* the sound driver's envelope timers */
        if (R3(0x80 + x) == 1 && (W3(0x81 + x, R3(0x81 + x) - 1), R3(0x81 + x) == 0)) W3(0x80 + x, 4);
    /* play_sounds: the queue goes to the mod's MM3 driver */
    for (;;) {
        uint8_t x = R3(0xDB), id = R3(0xDC + x);
        if (id == 0x88) break;
        W3(0xDC + x, 0x88);
        W3(0xDB, (x + 1) & 7);
        if (M.nsnd < sizeof M.snd) M.snd[M.nsnd++] = id;
    }
}

/* ---- the picture for MM6 ------------------------------------------------------------------ */
/* MM3's IRQ splits as MM6 shows them. Mode $11 (irq_chr_swap_only): BG CHR $66 / $72 below line
 * $5E, no scroll change. Mode $0F (irq_chr_split_first, results scroller): x = $69 from the line
 * after the IRQ, then 48 lines later mode $10's handler. Mode $10 (irq_chr_split_swap, also the
 * wipe): x = $6A, nametable $6B, BG CHR $66 / $72. The scroll splits go through mm6_layer4's
 * outside-owner chain (mm6x4_layer_ext); the CHR swaps are one composite pattern table (font tiles
 * the rows below the swap show are put into tile numbers the rows above do not use, and those rows
 * of MM6's nametables are renumbered). The lines: MM3's IRQ comes at the end of line $5E - 1 (the
 * counter reloads on the pre-render line), its writes land in hblank, the next line shows them. */
enum { SPLIT_D1 = 1, SPLIT_D2 = 48 + 1, FONT_D = 0 };
static Mm6x4ExtSplit s_split[2];                         /* derived from M on each call (no state) */
static int split_count(void)
{
    if (!M.irq_on || M.line >= 0xE0) return 0;
    if (M.mode == 0x0F) return 2;
    if (M.mode == 0x10) return 1;
    return 0;
}
static const Mm6x4ExtSplit *want_splits(int *n)
{
    *n = M.phase == M3_RUN ? split_count() : 0;
    if (!*n) return NULL;
    uint8_t nt = M.ctrl & 3, l = (uint8_t)(M.line + SPLIT_D1);
    int i = 0;
    if (M.mode == 0x0F) {
        s_split[i].line = l; s_split[i].nt = nt; s_split[i].y = l; s_split[i].x = M.sx1; ++i;
        l = (uint8_t)(l + SPLIT_D2 - SPLIT_D1);
    }
    s_split[i].line = l; s_split[i].nt = (uint8_t)((nt & 2) | (M.snt2 & 1)); s_split[i].y = l; s_split[i].x = M.sx2;
    return s_split;
}
/* mm6_layer4's callback, during the frame on screen: the lines and handlers frame_end armed for it
 * (as MM3's NMI chose them), x and nametable as MM3's handlers read them, live: MM3's frame logic runs
 * before its IRQs (measured: the results scroller's $69 band is pixel-identical that way only) */
static const Mm6x4ExtSplit *ext_splits(int *n)
{
    static Mm6x4ExtSplit armed[2];                       /* rebuilt from M on each call (no state) */
    *n = M.phase == M3_RUN ? M.narm : 0;
    if (*n > 2) *n = 0;
    for (int i = 0; i < *n; ++i) {
        armed[i].line = M.arm[i][0]; armed[i].y = M.arm[i][2];
        if (M.arm[i][3] == 1) { armed[i].nt = M.arm[i][1]; armed[i].x = R3(0x69); }
        else { armed[i].nt = (uint8_t)((M.arm[i][1] & 2) | (R3(0x6B) & 1)); armed[i].x = R3(0x6A); }
    }
    return *n ? armed : NULL;
}
static int font_line(void)                               /* first screen line shown with BG CHR $66 / $72, or 0 */
{
    if (!M.irq_on || M.line >= 0xEF) return 0;
    if (M.mode == 0x11) return M.line;
    int n;
    const Mm6x4ExtSplit *sp = want_splits(&n);
    return sp ? sp[n - 1].line + FONT_D : 0;
}
static uint8_t s_chr[0x2000];                            /* scratch, rebuilt from M each time */
static uint8_t s_nt[0x800];

/* the BG pattern table and nametables MM6 shows: MM3's CHR banks, and from font_line() on the font
 * banks' tiles in free tile numbers (a row the line cuts gets tiles of both: main CHR above it) */
static void build_picture(void)
{
    static const uint8_t base[6] = {0, 8, 16, 20, 24, 28};   /* MMC3 mode 0: 2K, 2K, 1K x 4 (in 256 B) */
    for (int i = 0; i < 6; ++i) {
        unsigned n = i < 2 ? 2 : 1, b = i < 2 ? (M.chr[i] & 0xFE) : M.chr[i];
        for (unsigned k = 0; k < n; ++k) memcpy(s_chr + (base[i] + 4 * k) * 0x100, chr1k(b + k), 0x400);
    }
    memcpy(s_nt, M.ciram, sizeof s_nt);
    int line = font_line();
    if (!line || line >= 240 || (M.ctrl & 0x10)) return;   /* (BG at $0000 in every MM3 scene) */
    int row = line / 8, cut = line & 7, full = cut ? row + 1 : row;
    uint8_t font[0x1000];                                /* BG $66 / $72 */
    memcpy(font, chr1k(0x66), 0x400); memcpy(font + 0x400, chr1k(0x67), 0x400);
    memcpy(font + 0x800, chr1k(0x72), 0x400); memcpy(font + 0xC00, chr1k(0x73), 0x400);
    uint8_t used[256] = {0}, want[256] = {0}, mix[256] = {0}, taken[256] = {0};
    int map[256], mmap[256];
    for (int p = 0; p < 2; ++p)
        for (int r = 0; r < 30; ++r)
            for (int c = 0; c < 32; ++c) {
                uint8_t t = s_nt[p * 0x400 + r * 32 + c];
                if (r < row) used[t] = 1; else if (r < full) mix[t] = 1; else want[t] = 1;
            }
    uint8_t tile[16];
    for (int t = 0; t < 256; ++t) {
        map[t] = mmap[t] = -1;
        if (want[t] && (!used[t] || !memcmp(s_chr + t * 16, font + t * 16, 16))) { map[t] = t; taken[t] = 1; }
    }
    int s = 0, miss = 0;
    for (int t = 0; t < 256; ++t) {
        if (!want[t] || map[t] >= 0) continue;
        while (s < 256 && (used[s] || taken[s])) ++s;
        if (s >= 256) { map[t] = t; ++miss; continue; }   /* (main CHR's tile shown) */
        map[t] = s; taken[s] = 1;
    }
    for (int t = 0; t < 256; ++t) if (want[t] && (map[t] != t || !used[t])) memcpy(s_chr + map[t] * 16, font + t * 16, 16);
    for (int t = 0; t < 256; ++t) {                      /* the cut row: main CHR lines above, font below */
        if (!mix[t]) continue;
        for (int b = 0; b < 2; ++b)
            for (int y = 0; y < 8; ++y) tile[b * 8 + y] = (y < cut ? s_chr : font)[t * 16 + b * 8 + y];
        if (!memcmp(tile, s_chr + t * 16, 16)) { mmap[t] = t; taken[t] = 1; continue; }
        while (s < 256 && (used[s] || taken[s])) ++s;
        if (s >= 256) { mmap[t] = t; ++miss; continue; }
        mmap[t] = s; taken[s] = 1;
        memcpy(s_chr + s * 16, tile, 16);
    }
    for (int p = 0; p < 2; ++p)
        for (int r = row; r < 30; ++r)
            for (int c = 0; c < 32; ++c) { uint8_t *q = &s_nt[p * 0x400 + r * 32 + c]; *q = (uint8_t)(r < full ? mmap[*q] : map[*q]); }
    if (miss && dbg()) fprintf(stderr, "[scene3] font rows: %d tiles without a free number\n", miss);
}

/* frame_end (before MM6's NMI): nametables and CHR RAM, as MM3's vblank writes would land */
static void frame_end(void)
{
    if (M.phase != M3_RUN || cyc_mod_isolated()) return;
    int n;
    const Mm6x4ExtSplit *sp = want_splits(&n);
    M.narm = (uint8_t)n;
    for (int i = 0; i < n; ++i) {                        /* line, main nametable, y, handler: 1 $69, 2 $6A / $6B */
        M.arm[i][0] = sp[i].line; M.arm[i][1] = M.ctrl & 3; M.arm[i][2] = sp[i].y;
        M.arm[i][3] = (uint8_t)(M.mode == 0x0F && i == 0 ? 1 : 2);
    }
    if (n) { W(M_F4, 1); W(0x0677, MM6_IRQ_A_ROW24); W(0x0672, (uint8_t)(sp[0].line - 1)); }
    else W(M_F4, 0);
    if (!(M.dirty_nt | M.dirty_chr)) return;
    int chr = M.dirty_chr;
    build_picture();
    if (dbg() > 1) fprintf(stderr, "[scene3] frame_end mode %02X irq %d line %d font %d ctrl %02X n %d\n", M.mode, M.irq_on, M.line, font_line(), M.ctrl, n);
    if (M.dirty_nt || font_line()) cyc_mod_ciram_upload(0, s_nt, sizeof s_nt);
    if (chr || font_line()) for (unsigned a = 0; a < 0x2000; ++a) cyc_mod_chr_poke((uint16_t)a, s_chr[a]);
    M.dirty_nt = M.dirty_chr = 0;
}

static void present(void)
{
    for (int i = 0; i < 256; ++i) W(0x0200 + i, M.oam[i]);
    for (int i = 0; i < 32; ++i) W(0x0360 + i, M.pal[i]);
    W(0x46, 1);
    W(0x48, 0);
    W(M_F7, M.sx); W(M_F9, M.sy); W(M_SX, 0); W(M_SY, 0); W(M_F4, 0);
    W(M_F8, M.ctrl & 1);
    W(M_FA, (M.ctrl >> 1) & 1);
    W(M_FC, (M.ctrl & 0xFC) | 0x80);
    W(M_FB, M.mir ? 1 : 0);
    W(M_FD, M.mask);
    M.frames++;
}

static void flush_sounds(void)
{
    if (R(0xDC) != 0xFF) return;                         /* MM6's own request goes first */
    for (int i = 0; i < M.nsnd; ++i) mm6_music_mm3_scene(M.snd[i]);
    M.nsnd = 0;
}

/* ---- the Wily map (wily_map_init 0B:605) ------------------------------------------------- */
static void wm_frame_blink(void)                         /* wily_map_frame before its process_frame */
{
    W3(0x97, 0xC8);
    uint8_t y = R3(0x75);
    if (y < 4) W3(0x202 + b0B(A_WM_BLINK + y), ((R3(0x95) >> 3) & 1) + 2);
}
static void wm_draw_markers(void)
{
    W3(0x10, 0x40);
    W3(0x500, 0);
    for (;;) {
        uint8_t y = R3(0x500);
        if (y == R3(0x75)) return;
        unsigned x = b0B(A_WM_DOFF + y);
        int n = b0B(A_WM_COUNT + y);
        unsigned o = R3(0x10);
        do {
            W3(0x200 + o, b0B(A_WM_SPR + x)); W3(0x201 + o, b0B(A_WM_SPR + 1 + x));
            W3(0x202 + o, b0B(A_WM_SPR + 2 + x)); W3(0x203 + o, b0B(A_WM_SPR + 3 + x));
            x += 4; o = (o + 4) & 0xFF;
            W3(0x10, o);
        } while (--n >= 0);
        W3(0x500, y + 1);
    }
}

/* scene script: scene 1 = Gamma cutscene then the map, scene 2 = the map (M.arg in $75) */
static void script(void)
{
    switch (M.pc) {
    case 0:
        if (M.scene == MM6_SCENE3_MAP) goto wily_map;
        /* ---- cutscene_phase1_init ---- */
        W3(0xEE, 0);
        M3_FADE_OUT();
        W3(0x97, 4); m3_prepare_oam(); m3_clear_entities();
        M3_YIELD();
        m3_snd_d9(0xF0);
        W3(0xB1, 0); W3(0xB2, 0); W3(0xB3, 0); W3(0x70, 0); W3(0xFD, 0); W3(0xFC, 0); W3(0xB8, 0);
        W3(0x22, 0x16);
        m3_metatile_ptr(2);
        do { W3(0x10, 0); m3_fill_nt(); M3_YIELD(); } while (R3(0x70));
        for (int y = 0x1F; y >= 0; --y) W3(0x620 + y, b0B(A_P1_PAL + y));
        for (int y = 5; y >= 0; --y) W3(0xE8 + y, b0B(A_P1_CHR + y));
        W3(0x1B, 0xFF);
        for (int y = 1; y >= 0; --y) {
            W3(0x300 + y, 0x80); W3(0x580 + y, 0x90);
            W3(0x5C0 + y, b0B(A_P1_ANIM + y)); W3(0x360 + y, b0B(A_P1_X + y)); W3(0x3C0 + y, b0B(A_P1_Y + y));
            W3(0x380 + y, 0); W3(0x5E0 + y, 0); W3(0x5A0 + y, 0); W3(0x3E0 + y, 0);
            W3(0x500, 0); W3(0x520, 0); W3(0x540, 0); W3(0x560, 0);
            W3(0x440 + y, 0xC0); W3(0x460 + y, 0xFF);
        }
        for (int y = 7; y >= 0; --y) W3(0x200 + y, b0B(A_P1_DECO + y));
        W3(0xF8, 0x11); W3(0x5E, 0xC0);
        M3_YIELD();
        M3_FADE_IN();
        W3(0x500, 0x08); W3(0x104, 0); W3(0x95, 0); W3(0xF9, 0);
        for (;;) {                                       /* phase1_main_loop */
            if (R3(0x5C0) == 0x04) {                     /* megaman_walk_left */
                unsigned s = (unsigned)R3(0x340) - 0x80;
                W3(0x340, s);
                uint8_t x = (uint8_t)(R3(0x360) - 1 - ((s >> 8) & 1));
                W3(0x360, x);
                if (x < 0x98) m3_reset_anim(0, 0x01);
            } else if (R3(0x5C0) != 0x01) {
                m3_apply_y_speed(0);
                if (R3(0x3C0) > 0xA4) {
                    W3(0x3C0, 0xA4);
                    if (R3(0x5A0) != 0x04) goto p1_pal;
                    m3_reset_anim(0, 0x04);
                }
                W3(0x5E0, 0);
            }
        p1_pal:
            if (!R3(0xB8)) W3(0x5E1, 0);
            if (!(R3(0x95) & 3)) {
                unsigned y = R3(0x104) * 3u;
                for (int x = 5; x < 8; ++x, ++y) W3(0x600 + x, b0B(A_P1_CYCLE + y));
                W3(0x18, 8);
                W3(0x104, R3(0x104) + 1);
                if (R3(0x104) == 6) W3(0x104, 0);
            }
            W3(0x97, 0x08);
            M3_FRAME();
            if (R3(0x5C0) != 0x01) continue;
            if (!R3(0x520)) {
                if (R3(0x95) & 3) continue;
                W3(0xF5, 0x0E);
                if (!R3(0xB8)) { m3_text_start(R3(0x500)); continue; }
                m3_text_tick();
                if (R3(0xB8) != 0xFF) continue;
                W3(0x500, R3(0x500) + 1);
                W3(0xB8, 0);
                W3(0x520, 0xB5);
            }
            W3(0x520, R3(0x520) - 1);                    /* inter_string_delay */
            if (R3(0x520)) continue;
            if (R3(0x500) == 0x0A) break;
            W3(0xF5, 0x0E);
            W3(0xEE, 0);
            M3_TEXT_CLEAR();
            M3_YIELD();
        }
        /* ---- cutscene_phase2_init ---- */
        W3(0xEE, 0);
        M3_FADE_OUT();
        W3(0x97, 4); m3_prepare_oam(); m3_clear_entities();
        M3_YIELD();
        W3(0x70, 0); W3(0xF8, 0);
        W3(0xF5, 0x13);
        m3_metatile_ptr(8);
        do { W3(0x10, 0); m3_fill_nt(); M3_YIELD(); } while (R3(0x70));
        for (int y = 0x1F; y >= 0; --y) W3(0x620 + y, b0B(A_P2_PAL + y));
        for (int y = 5; y >= 0; --y) W3(0xE8 + y, b0B(A_P2_CHR + y));
        W3(0x1B, 0xFF);
        W3(0x300, 0x80); W3(0x580, 0x90); W3(0x5C0, 0x5F); W3(0x360, 0x80); W3(0x3C0, 0xE8);
        W3(0x380, 0); W3(0x5E0, 0); W3(0x5A0, 0); W3(0x3E0, 0); W3(0x104, 0); W3(0x520, 0); W3(0x400, 0);
        W3(0x500, 0x10); W3(0x420, 0x04);
        M3_YIELD();
        M3_FADE_IN();
        while (!R3(0x3E0)) {                             /* phase2_main_loop */
            /* move_entity_upward */
            {
                unsigned y = (unsigned)R3(0x3C0) - 1;
                W3(0x3C0, y);
                W3(0x3E0, R3(0x3E0) - ((y >> 8) & 1));
                if (R3(0x3C0) < 0x60) {
                    unsigned s = (unsigned)R3(0x340) + R3(0x400);
                    W3(0x340, s);
                    W3(0x360, R3(0x360) + R3(0x420) + ((s >> 8) & 1));
                    uint8_t i = R3(0x520) & 3;
                    s = (unsigned)R3(0x400) + b0B(A_SINE_SUB + i);
                    W3(0x400, s);
                    W3(0x420, R3(0x420) + b0B(A_SINE_WHOLE + i) + ((s >> 8) & 1));
                    W3(0x500, R3(0x500) - 1);
                    if (!R3(0x500)) { W3(0x520, R3(0x520) + 1); W3(0x500, 0x10); }
                }
            }
            if (!(R3(0x95) & 0x0F)) {
                unsigned y = R3(0x104) * 3u;
                for (int x = 5; x < 8; ++x, ++y) W3(0x600 + x, b0B(A_P2_FLASH + y));
                W3(0x104, R3(0x104) ^ 1);
            }
            if (!(R3(0x95) & 0x07)) {
                uint8_t a = R3(0x105);
                W3(0x105, a + 1);
                W3(0x60D, b0B(A_TWINKLE + (a & 3)));
            }
            if (!(R3(0x95) & 0x0F)) m3_snd(0x28);
            W3(0x18, R3(0x18) + 1);
            W3(0x97, 4);
            M3_FRAME();
        }
        /* ---- cutscene_phase3_init ---- */
        W3(0xEE, 0);
        M3_FADE_OUT();
        W3(0x3E0, 0); W3(0x380, 0); W3(0x520, 0); W3(0x540, 0); W3(0x560, 0); W3(0x440, 0); W3(0x460, 0);
        W3(0x400, 0); W3(0x420, 4); W3(0x500, 0x10); W3(0x3C0, 0xE8); W3(0x360, 0x80); W3(0x300, 0x80);
        W3(0x580, 0x98);
        for (int y = 0x0F; y >= 0; --y) { W3(0x620 + y, 0x0F); W3(0x610 + y, R3(0x630 + y)); }
        W3(0x18, 0xFF);
        while (!R3(0x380)) {                             /* phase3_main_loop */
            if (!(R3(0x300) & 0x0F)) {
                if (R3(0x3C0) != 0x60) { W3(0x3C0, R3(0x3C0) - 1); goto p3_sine; }
                if (R3(0x5C0) <= 0x5E) goto p3_timer;    /* check_spawn_proto_man: anim already set */
                m3_reset_anim(0, 0x5D);
                W3(0x301, R3(0x300)); W3(0x581, R3(0x580)); W3(0x381, R3(0x380)); W3(0x3E1, R3(0x3E0));
                W3(0x361, R3(0x360)); W3(0x3C1, R3(0x3C0));
                m3_reset_anim(1, 0x5C);
                W3(0x501, 0x5C); W3(0x521, 0xB4);
            p3_timer:
                if (R3(0x501) >= 0x21 || R3(0x501) >= 0x11) {
                    if (R3(0x501) < 0x21) W3(0x3C1, R3(0x3C1) - 1);
                    W3(0x95, 0);
                    W3(0x501, R3(0x501) - 1);
                    goto p3_stars;
                }
                if (R3(0x521)) {
                    W3(0x521, R3(0x521) - 1);
                    if (R3(0x521) == 0x78) m3_reset_anim(0, 0x5E);
                    goto p3_stars;
                }
                W3(0x95, 0);
                W3(0x3C1, R3(0x3C1) + 1);
                W3(0x501, R3(0x501) - 1);
                if (R3(0x501)) goto p3_stars;
                W3(0x301, 0);
                m3_reset_anim(0, 0x5F);
                W3(0x300, R3(0x300) + 1);
                W3(0x521, 0xF0); W3(0x500, 0x10); W3(0x400, 0); W3(0x520, 0); W3(0x420, 4);
                goto p3_stars;
            }
            /* flight_accelerate_upward */
            if (R3(0x521)) {
                W3(0x521, R3(0x521) - 1);
                unsigned s = (unsigned)R3(0x440) + 0x10;
                W3(0x440, s);
                W3(0x460, R3(0x460) + ((s >> 8) & 1));
                if (R3(0x460) == 4) W3(0x440, 0);
                goto p3_stars;
            }
            if (R3(0x520) == 1) {
                unsigned s = (unsigned)R3(0x360) - 4;
                W3(0x360, s);
                W3(0x380, R3(0x380) - ((s >> 8) & 1));
                goto p3_stars;
            }
        p3_sine: {                                       /* apply_sinusoidal_xvel */
                unsigned s = (unsigned)R3(0x340) + R3(0x400);
                W3(0x340, s);
                W3(0x360, R3(0x360) + R3(0x420) + ((s >> 8) & 1));
                uint8_t i = R3(0x520) & 3;
                s = (unsigned)R3(0x400) + b0B(A_SINE_SUB + i);
                W3(0x400, s);
                W3(0x420, R3(0x420) + b0B(A_SINE_WHOLE + i) + ((s >> 8) & 1));
                W3(0x500, R3(0x500) - 1);
                if (!R3(0x500)) { W3(0x520, R3(0x520) + 1); W3(0x500, 0x10); }
            }
        p3_stars: {                                      /* star_field_update */
                W3(0x540, R3(0x540) + R3(0x460));
                unsigned x = 0;
                for (; x < 0x28; x += 4) {
                    W3(0x200 + x, b0B(A_STARS + x)); W3(0x201 + x, b0B(A_STARS + 1 + x));
                    W3(0x202 + x, b0B(A_STARS + 2 + x)); W3(0x203 + x, b0B(A_STARS + 3 + x) + R3(0x540));
                }
                if (R3(0x95) & 1) x = 4;
                W3(0x97, x);
                if (!(R3(0x560) & 0x0F)) m3_snd(0x28);
            }
            M3_FRAME();
            W3(0x560, R3(0x560) + 1);
        }
        W3(0x75, 0);
        /* falls into wily_map_init */
    wily_map:
        W3(0xEE, 0);
        M3_FADE_OUT();
        m3_snd_d9(0x36);
        W3(0x97, 4); m3_prepare_oam(); m3_clear_entities();
        M3_YIELD();
        W3(0x22, 0x16); W3(0x70, 0); W3(0xF5, 0x0E);
        m3_metatile_ptr(0);
        do { W3(0x10, 0); m3_fill_nt(); M3_YIELD(); } while (R3(0x70));
        for (int y = 0x1F; y >= 0; --y) W3(0x620 + y, b0B(A_WM_PAL + y));
        for (int y = 5; y >= 0; --y) W3(0xE8 + y, b0B(A_WM_CHR + y));
        W3(0x1B, 0xFF);
        for (int y = 0x27; y >= 0; --y) W3(0x200 + y, b0B(A_WM_SCENERY + y));
        m3_clear_entities();
        M3_YIELD();
        M3_FADE_IN();
        for (int y = 0x13; y >= 0; --y) W3(0x228 + y, b0B(A_WM_MPOS + y));
        W3(0x300, 0x80); W3(0x580, 0x80);
        W3(0x5E0, 0); W3(0x5A0, 0); W3(0x380, 0); W3(0x3E0, 0);
        W3(0x360, 0x60); W3(0x3C0, 0x24); W3(0x5C0, 0x7B);
        W3(0x95, 0); W3(0x10, 0x20);
        do {                                             /* doc_palette_flash_loop: 48 frames */
            if (!(R3(0x95) & 7)) { W3(0x610, R3(0x10)); W3(0x18, R3(0x18) + 1); W3(0x10, R3(0x10) ^ 0x2F); }
            M3_YIELD();
            W3(0x95, R3(0x95) + 1);
        } while (R3(0x95) < 0x30);
        wm_draw_markers();
        W3(0xEE, 0);
        for (M.l[0] = 0x3C; M.l[0]; --M.l[0]) { wm_frame_blink(); M3_FRAME(); }
        /* wm_reveal_marker */
        M.l[1] = R3(0x500);
        M.l[2] = b0B(A_WM_DOFF + M.l[1]);
        W3(0x0F, b0B(A_WM_COUNT + M.l[1]));
        M.l[3] = b0B(A_WM_RBASE + M.l[1]);
        do {
            W3(0x240 + M.l[3], b0B(A_WM_SPR + M.l[2])); W3(0x241 + M.l[3], b0B(A_WM_SPR + 1 + M.l[2]));
            W3(0x242 + M.l[3], b0B(A_WM_SPR + 2 + M.l[2])); W3(0x243 + M.l[3], b0B(A_WM_SPR + 3 + M.l[2]));
            M.l[2] = (uint8_t)(M.l[2] + 4); M.l[3] = (uint8_t)(M.l[3] + 4);
            W3(0x10, M.l[3]);
            m3_snd(0x1C);
            for (M.l[4] = 4; M.l[4]; --M.l[4]) { wm_frame_blink(); M3_FRAME(); }
            W3(0x0F, R3(0x0F) - 1);
        } while (!(R3(0x0F) & 0x80));
        if (R3(0x75) == 5) {
            W3(0x301, 0x80); W3(0x581, 0x80);
            W3(0x381, 0); W3(0x3E1, 0); W3(0x5E1, 0); W3(0x5A1, 0);
            W3(0x5C1, 0x7B); W3(0x361, 0x60); W3(0x3C1, 0x4C);
        }
        for (M.l[0] = 0x3C; M.l[0]; --M.l[0]) { wm_frame_blink(); M3_FRAME(); }
        /* stage_id = $0C + $75 -> stage_init: its fade_palette_out of the map (sprites still up),
         * then prepare_oam_buffer: the crossover's stage load follows from black */
        W3(0xEE, 0);
        M3_FADE_OUT();
        W3(0x97, 4); m3_prepare_oam();
        M3_YIELD();
        M.fin = 1;
        return;
    }
}
/* the scripts' resume points are build-specific: a savestate records which build it came from */
enum { SCRIPT_YIELDS = __COUNTER__ };
#define SCRIPT_FINGERPRINT ((uint32_t)SCRIPT_YIELDS << 16 ^ m3_ending_yields() << 8 ^ (uint32_t)sizeof(M3) ^ 0x5C300000u)

/* ---- the host: MM6's castle-map screen --------------------------------------------------- */
static void ram_init(void)
{
    memset(M.ram, 0, sizeof M.ram);
    for (int i = 0; i < 8; ++i) W3(0xDC + i, 0x88);
    W3(0xFF, 0x88); W3(0xFE, 0x18); W3(0x9B, 1); W3(0x99, 0x55); W3(0x5E, 0xE8);
    for (int i = 0; i < 32; ++i) { W3(0x600 + i, 0x0F); W3(0x620 + i, 0x0F); }
    memset(M.ram + 0x200, 0xF8, 256);
    memset(M.ram + 0x4C0, 0xFF, 32);
    W3(0x780, 0xFF);
    memset(M.pal, 0x0F, sizeof M.pal);
    memset(M.oam, 0xF8, sizeof M.oam);
    M.mask = 0x18; M.ctrl = 0x88; M.mir = 1;
    M.dirty_nt = M.dirty_chr = 1;
}

int mm6_scene3_begin(int scene, int arg)
{
    if (!s_on || !mm6_crossover_mm3() || scene < MM6_SCENE3_GAMMA || scene > MM6_SCENE3_ENDING) return 0;
    if (scene == MM6_SCENE3_MAP && (arg < 0 || arg > 5)) return 0;
    memset(&M, 0, sizeof M);
    M.phase = M3_PENDING;
    M.scene = (uint8_t)scene;
    M.arg = (uint8_t)arg;
    if (dbg()) fprintf(stderr, "[scene3] scene %d (%d) pending\n", scene, arg);
    return 1;
}

int mm6_scene3_on_map(void)
{
    if (M.phase != M3_PENDING || cyc_mod_isolated() || !mm6_crossover_mm3()) return 0;
    uint8_t sc = M.scene, arg = M.arg;
    memset(&M, 0, sizeof M);
    M.scene = sc; M.arg = arg;
    for (unsigned i = 0; i < 9; ++i) M.saved[i] = R(k_saved[i]);
    ram_init();
    W3(0x75, sc == MM6_SCENE3_MAP ? arg : 0);
    M.phase = M3_RUN;
    W(M_FD, 0);
    cyc_mod_io_write(0x2001, 0);
    W(0xDC, 0x1A);                                       /* MM6: its silent track */
    if (sc == MM6_SCENE3_ENDING) m3_ending_start();
    if (dbg()) fprintf(stderr, "[scene3] scene %d starts\n", sc);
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
    for (unsigned i = 0; i < 9; ++i) W(k_saved[i], M.saved[i]);
    for (int i = 0; i < 256; ++i) W(0x0200 + i, 0xF8);
    W(M_FD, 0);
    W(0x48, 0x50);                                       /* the NMI turns rendering off */
    mm6_music_mm3_scene(0xF0);                           /* MM3's next screen starts its own music */
    if (dbg()) fprintf(stderr, "[scene3] scene %d done after %u frames\n", M.scene, M.frames);
}

int mm6_scene3_on_wait(void)
{
    if (M.phase != M3_RUN || cyc_mod_isolated()) return 0;
    CycModRegs r;
    cyc_mod_regs(&r);
    uint16_t lo = (uint16_t)(0x0100 + (uint8_t)(r.s + 1)), hi = (uint16_t)(0x0100 + (uint8_t)(r.s + 2));
    if ((R(lo) | R(hi) << 8) != 0xBB53) return 0;
    flush_sounds();
    if (M.fin) {
        end_scene();
        M.phase = M.scene == MM6_SCENE3_ENDING ? M3_SELECT : M3_OFF;
        W(lo, 0x9D); W(hi, 0xBB);                        /* after the wait: BB9E RTS */
    } else {
        if (M.scene == MM6_SCENE3_ENDING) m3_ending_step(); else script();
        m3_nmi();
        present();
        flush_sounds();
        W(lo, 0x4E); W(hi, 0xBB);                        /* after the wait: BB4F again */
        cyc_mod_io_write(0x2001, M.mask);
    }
    r.a = 1;
    cyc_mod_set_regs(&r);
    return 1;
}

/* 3E:CDC0 after the ending: MM6's stage select (CD41) on the MM3 page */
int mm6_scene3_on_select(void)
{
    if (M.phase != M3_SELECT || cyc_mod_isolated()) return 0;
    memset(&M, 0, sizeof M);
    W(0x51, 0);
    mm6_select_show_game(3);
    mm6_save_write();
    CycModRegs r;
    cyc_mod_regs(&r);
    uint8_t s = (uint8_t)(r.s - 2);                      /* push $CD40: the RTS goes to CD41 */
    W(0x0100 + (uint8_t)(s + 1), 0x40);
    W(0x0100 + (uint8_t)(s + 2), 0xCD);
    r.s = s;
    cyc_mod_set_regs(&r);
    if (dbg()) fprintf(stderr, "[scene3] back to the stage select\n");
    return 1;
}

int mm6_scene3_active(void) { return M.phase == M3_RUN; }
/* mm6_skip.c: A held 3 s during the ending; now = 1 ends it as its last screen does */
int mm6_scene3_skip_ending(int now)
{
    if (M.phase != M3_RUN || M.scene != MM6_SCENE3_ENDING || M.fin) return 0;
    if (now) M.fin = 1;
    return 1;
}
int mm6_scene3_wanted(void) { return s_on; }

/* QA: MM6_SCENE3=map:N | gamma | ending plays that scene MM6_SCENE3_AT frames (default 2400: a route into the stage) into
 * the run, from a crossover stage ($F0 = 4: MM6's castle-map screen, then the stage again / the
 * select). Called every frame_end from mm6_crossover_frame. */
void mm6_scene3_frame(uint32_t frame)
{
    frame_end();
    static int done;
    const char *e = getenv("MM6_SCENE3");
    if (done || !e || !*e || !s_on || cyc_mod_isolated() || M.phase != M3_OFF) return;
    const char *at = getenv("MM6_SCENE3_AT");
    if (frame < (uint32_t)(at ? atoi(at) : 2400) || mm6_crossover_current() < 0 || R(0xF0) != 0) return;
    int sc = 0, arg = 0;
    if (!strncmp(e, "map:", 4)) { sc = MM6_SCENE3_MAP; arg = atoi(e + 4); }
    else if (!strcmp(e, "gamma")) sc = MM6_SCENE3_GAMMA;
    else if (!strcmp(e, "ending")) sc = MM6_SCENE3_ENDING;
    done = 1;
    if (sc && mm6_scene3_begin(sc, arg)) { W(0xF0, 4); fprintf(stderr, "[scene3] QA: scene %s at frame %u\n", e, frame); }
}

/* ---- savestate ------------------------------------------------------------------------------ */
static int ss_get(uint8_t *out, int cap)
{
    uint32_t fp = SCRIPT_FINGERPRINT;
    if (cap < (int)(sizeof M + 4)) return -1;
    memcpy(out, &fp, 4);
    memcpy(out + 4, &M, sizeof M);
    return (int)(sizeof M + 4);
}
static int ss_valid(const uint8_t *in, int len)
{
    uint32_t fp = SCRIPT_FINGERPRINT;
    if (!len) return 1;
    return in && len == (int)(sizeof M + 4) && !memcmp(in, &fp, 4) && in[4 + offsetof(M3, phase)] <= M3_SELECT;
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&M, in + 4, sizeof M); else memset(&M, 0, sizeof M);
    M.dirty_nt = M.dirty_chr = 1;                        /* CIRAM / CHR RAM are restored with the machine */
    return 1;
}

void mm6_scene3_enable(int on)
{
    s_on = on != 0 && !(getenv("MM6_SCENE3_OFF") && *getenv("MM6_SCENE3_OFF"));   /* QA: regressions without it */
    mm6x4_layer_ext(s_on ? ext_splits : NULL);
    if (!s_on) memset(&M, 0, sizeof M);
}
NES_MOD_CONSTRUCTOR(register_mm6_scene3)
{
    nes_mod_register_savestate_hook("mm6.scene3", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.scene3", ss_valid);
}
