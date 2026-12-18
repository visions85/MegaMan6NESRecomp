/* MM2's ending (MM2 bank $0D, ending_scene_init 0D:5122 onward), re-implemented in C and shown
 * inside MM6's castle-map screen like worker C's scenes (mm6_scene2.c). Design:
 * tools/crossover/mm2/WILY_DESIGN.md "Cutscenes"; MM2 research: MM2_WILY.md section 5.7.
 *
 * Flow. Wily 6's stage clear (mm6_wily2.c, hook at 3E:CD84) calls mm6_ending2_begin(): the castle
 * is marked cleared and saved, and $F0 = 4 makes MM6 run CDBD (JSR F6CF: far call $48 = 3B:BA9D,
 * its Wily castle map). At 3B:BB4C mm6_scene2.c's hook asks mm6_ending2_on_map() first: the ending
 * takes the screen over exactly as C's scenes do (rendering off, assets written, "return" to BB4F)
 * and mm6_ending2_on_wait() runs one MM2 frame per MM6 frame wait (3E:C5F6 called from BB51). When
 * the player presses START on the last screen the map routine returns (BB9E RTS), and the hook
 * "mm6.ending2.select" at 3E:CDC0 (JMP CD49, after CDBD's JSR F6CF) sends MM6 to CD41, its stage
 * select, instead of loading a stage: $51 = 0, the MM2 page shown. MM2 itself cold-boots here.
 *
 * What MM2 does, frame by frame (labels are MM2 bank $0D unless named):
 *   ending_scene_init: CHR group 4; current_stage = 5 so metatile_column_render_loop draws the
 *     layouts at bank $05 $8EC0 (NT $2400, shown first) and $8F00 (NT $2000, the last season);
 *     palette black, music stop, 187 frames (ending_wait_loop);
 *   music $13, sprite palettes 0-2 brighten every 63 frames, 4 steps (ending_scene_fade_loop);
 *   six timed scenes (ending_scene_timer_lo/hi, +1 frame each): a 63-frame cross-fade between the
 *     previous and the new sky / ground colours (ending_set_sky_palette / _ground_palette), Mega
 *     Man walking (bank $09 sprite blocks, ending_draw_sprites $860C) under falling leaves / snow
 *     / petals (ending_sprite_*_table), scene 5 switches to NT $2000 with the helmet-off frame;
 *   rendering off: NT $2000 / $2400 from load_stage_nametable (bank $0B $AE00, then rows of
 *     nametable_fill_table: the star field's band), CHR groups 0 and 5, NT $2000 cleared, palette
 *     stage_palette_data, music $0D; "STAFF" typed (ending_health_tile_data), then 8 x 329 frames
 *     of robot master number / name and designer typed one letter per 4 frames (ending_column_tick
 *     $8603, bank $09 tables), music $14 in the last one; the star field is render_parallax_layers;
 *   the staff roll: scroll_y climbs 0.47 px a frame (ending_scroll_step $8609), each row is cleared
 *     as it wraps and credits_text rows are written at their trigger heights, 60 sections, until
 *     the scroll is back at 0 (ending_final_walk_loop); then ending_wait_for_start.
 * MM2's NMI work (OAM, palette, the one-row column buffer col_update_*, scroll) is done here once
 * per frame into MM6's buffers (OAM $0200, palette $0360, VRAM queue $0780); whole screens are
 * written straight into CIRAM / CHR RAM while rendering is off. Every asset is read from the MM2 ROM at run time; the
 * table addresses below are those labels in the user's ROM (MM2 USA, as the rest of the mod).
 *
 * State: the savestate record "mm6.ending2" (no NES RAM claimed). The stack edits are machine
 * state, the nametables and CHR are PPU state, so a savestate taken mid-ending resumes it. */
#include "mm6_ending2.h"
#include "mm6_scene3.h"
#include "mm6_scene4.h"
#include "mm6_scene5.h"   /* [C5] */
#include "mm6_scene1.h"
#include "mm6_crossover.h"
#include "mm6_music.h"
#include "mm6_save.h"
#include "mm6_select.h"
#include "cyc_core.h"
#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_runtime.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))

/* ---- MM2 labels ---------------------------------------------------------------------- */
enum {                          /* bank $0D (bank0D_menus.asm) */
    A_STAGE_PAL  = 0x8499,      /* stage_palette_data (load_scroll_palette X = $1F: the first 32) */
    A_NT_FILL    = 0x863F,      /* nametable_fill_table, 32 */
    A_PAR_COUNT  = 0x83A3,      /* sprite_count_table, 3 */
    A_PAR_VSUB   = 0x83A6,      /* sprite_xvel_sub_table, 3 */
    A_PAR_VEL    = 0x83A9,      /* sprite_xvel_table, 3 */
    A_PAR_YX     = 0x8729,      /* parallax_sprite_y_table / _x_table (+1), 2 bytes a sprite */
    A_TARGET_PAL = 0xAEF9,      /* password_target_palette, 64 (palette_inc_range's targets) */
    A_GROUND     = 0xBA33,      /* ending_palette_per_scene, 12 a scene */
    A_SKY        = 0xBA6F,      /* ending_sky_color_table, 2 a scene */
    A_TIMER_LO   = 0xBA7B,      /* ending_scene_timer_lo, 6 */
    A_TIMER_HI   = 0xBA81,      /* ending_scene_timer_hi, 6 */
    A_FALL_Y     = 0xBA87,      /* ending_sprite_y_table, 22 */
    A_FALL_X     = 0xBA9D,      /* ending_sprite_x_table, 22 */
    A_FALL_TILE  = 0xBAB3,      /* ending_sprite_tile_table, 4 a scene */
    A_FALL_FADE  = 0xBAC3,      /* ending_sprite_fade_table, 4 a scene */
    A_FALL_VSUB  = 0xBAD3,      /* ending_walk_vel_sub, 4 */
    A_FALL_VEL   = 0xBAD7,      /* ending_walk_vel_whole, 4 */
    A_STAFF      = 0xBADB,      /* ending_health_tile_data, 5 ("STAFF") */
};
enum {                          /* bank $09 (bank09_cutscenes.asm) */
    A_BLOCK_LO   = 0x8700,      /* ending_sprite_block_lo, 8 */
    A_BLOCK_HI   = 0x8708,      /* ending_sprite_block_hi, 8 */
    A_SEC_BASE   = 0x8AC8,      /* ending_col_index_base, 16 */
    A_SEC_LEN    = 0x8AD8,      /* ending_section_len, 16 */
    A_SEC_TILES  = 0x8AE8,      /* ending_col_tiles */
    A_TRIGGER    = 0x8BE0,      /* ending_scroll_triggers */
    A_ROW_LO     = 0x8C1D,      /* ending_ppu_addr_lo */
    A_ROW_COUNT  = 0x8C59,      /* ending_col_count */
    A_CREDITS    = 0x8C95,      /* credits_text (ending_init_data_ptr) */
};
enum { A_CHR_LOAD = 0xC644 };   /* 0F: chr_ram_bank_load */
enum { A_LAYOUT1 = 0x8EC0, A_LAYOUT2 = 0x8F00, A_METATILES = 0x8000, A_META_ATTR = 0x8400 };   /* bank $05 */
enum { A_STAR_NT = 0xAE00 };    /* bank $0B: load_stage_nametable's ppu_fill_from_ptr, 4 pages */

/* MM6 RAM the scene drives (all restored at the end), as in mm6_scene2.c */
enum { M_FB = 0xFB, M_FC = 0xFC, M_FA = 0xFA, M_F7 = 0xF7, M_F9 = 0xF9, M_F8 = 0xF8, M_F4 = 0xF4, M_FD = 0xFD,
       M_SY = 0x069C, M_SX = 0x069D };
static const uint16_t k_saved[] = {M_FB, M_FC, M_FA, M_F7, M_F9, M_F8, M_F4, M_SY, M_SX};
#define NSAVED (sizeof k_saved / sizeof k_saved[0])

/* Frames MM2 spends with NMI and rendering off between the seasons and the staff screen
 * (load_stage_nametable + two CHR groups + the NT clear), measured on MM2's own code. */
#define BLACK_FRAMES 9

enum { P_OFF, P_PENDING, P_WAIT, P_FADE, P_SCENE_NEXT, P_SCENE, P_BLACK, P_STAFF_INIT, P_STAFF, P_STAFF_CLEAR,
       P_WALK_INIT, P_WALK, P_NEXTCOL1, P_NEXTCOL2, P_ROLL, P_START, P_END, P_EXIT, P_SELECT };

/* scene state (savestate record "mm6.ending2") */
typedef struct {
    uint8_t phase, fc, nt, sy, sy_sub, rendering;
    uint8_t anim_id, anim_frame, boss_anim, type, fall_y, fall_sub;   /* ent_anim_id $06A0, ent_anim_frame $0680 .. */
    uint8_t gc, plo, phi;                                              /* general_counter, general_ptr_lo / hi */
    uint8_t col_hi, col_lo, col_n, col[32];                            /* col_update_addr_hi / lo, count, tiles */
    uint8_t px[3], psub[3];                                            /* ent_x_px / ent_x_sub + 1..3 */
    uint8_t black, nsnd, snd[6];
    uint16_t credit;                                                   /* $DE/$DF */
    uint8_t saved[NSAVED];
    uint32_t frames;
    uint8_t pal[32];
    uint8_t oam[256];
} Scene;
static Scene S;
static int s_on;

static const uint8_t *mm2(unsigned bank, unsigned addr)
{
    const uint8_t *p = mm6_crossover_mm2();
    return p ? p + bank * 0x4000u + (addr - (bank == 0x0F ? 0xC000u : 0x8000u)) : NULL;
}
static uint8_t d(unsigned addr) { return mm2(0x0D, addr)[0]; }
static uint8_t b9(unsigned addr) { return mm2(0x09, addr)[0]; }

static void sound(uint8_t id) { if (S.nsnd < sizeof S.snd) S.snd[S.nsnd++] = id; }
static void flush_sounds(void)
{
    if (R(0xDC) != 0xFF) return;                                     /* MM6's own request goes first */
    for (int i = 0; i < S.nsnd; ++i) mm6_music_mm2(S.snd[i]);
    S.nsnd = 0;
}

/* ---- PPU side ---------------------------------------------------------------------------- */
/* MM2 runs the ending with vertical mirroring: NT $2000 = CIRAM $000, $2400 = CIRAM $400. */
static void nt_write(uint16_t addr, const uint8_t *v, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) cyc_mod_ciram_upload((size_t)((addr + i) & 0x7FF), v + i, 1);
}

/* chr_ram_bank_load (0F:C644): the group tables through the routine's own operands, as mm6_scene2.c */
static int chr_group(unsigned group)
{
    const uint8_t *code = mm2(0x0F, A_CHR_LOAD);
    if (!code || code[3] != 0xBD || code[8] != 0xBD || code[0x19] != 0xBD || code[0x1E] != 0xBD || code[0x23] != 0xBD) return 0;
    unsigned t_count = (unsigned)(code[5] << 8 | code[4]), t_start = (unsigned)(code[10] << 8 | code[9]);
    unsigned t_page = (unsigned)(code[0x1B] << 8 | code[0x1A]), t_pages = (unsigned)(code[0x20] << 8 | code[0x1F]);
    unsigned t_bank = (unsigned)(code[0x25] << 8 | code[0x24]);
    unsigned n = mm2(0x0F, t_count + group)[0], e = mm2(0x0F, t_start + group)[0], at = 0;
    for (unsigned k = 0; k < n; ++k, ++e) {
        unsigned bank = mm2(0x0F, t_bank + e)[0], page = mm2(0x0F, t_page + e)[0], pages = mm2(0x0F, t_pages + e)[0];
        if (bank > 0x0E) return 0;
        const uint8_t *src = mm2(bank, page << 8);
        for (unsigned i = 0; i < pages * 256u && at < 0x2000; ++i) cyc_mod_chr_poke((uint16_t)at++, src[i]);
    }
    return 1;
}

/* metatile_column_render_loop with current_stage = 5: one 64-byte layout, column-major 32x32
 * metatiles (bank $05 $8000 + m * 4: four 16x16 ids TL BL TR BR, a 16x16 id t being the tiles
 * 4t 4t+1 / 4t+2 4t+3 column by column; attribute $8400 + m). Bit 6 of the layout address picks
 * NT $2400; the last row's metatiles write only their top two tile rows (column_data_copy). */
static void render_layout(unsigned layout)
{
    static const uint8_t quad[4][2] = {{0, 0}, {2, 0}, {0, 2}, {2, 2}};   /* metatile_offset_table */
    for (unsigned i = 0; i < 64; ++i) {
        uint8_t m = mm2(0x05, layout + i)[0];
        uint16_t nt = (uint16_t)(((layout + i) & 0x40) ? 0x2400 : 0x2000);
        unsigned c = i >> 3, r = i & 7;
        uint8_t attr = mm2(0x05, A_META_ATTR + m)[0];
        nt_write((uint16_t)(nt + 0x3C0 + r * 8 + c), &attr, 1);
        uint8_t blk[4][4];
        const uint8_t *q = mm2(0x05, A_METATILES + m * 4u);
        for (int k = 0; k < 4; ++k) {
            uint8_t t = (uint8_t)(q[k] << 2);
            blk[quad[k][0]][quad[k][1]] = t;
            blk[quad[k][0] + 1][quad[k][1]] = (uint8_t)(t + 1);
            blk[quad[k][0]][quad[k][1] + 1] = (uint8_t)(t + 2);
            blk[quad[k][0] + 1][quad[k][1] + 1] = (uint8_t)(t + 3);
        }
        int rows = r == 7 ? 2 : 4;
        for (int y = 0; y < rows; ++y) nt_write((uint16_t)(nt + r * 0x80 + c * 4 + y * 0x20), blk[y], 4);
    }
}

/* ---- MM2's helpers --------------------------------------------------------------------- */
static void clear_oam(void) { memset(S.oam, 0xF8, sizeof S.oam); }

static void palette_inc_range(uint8_t x, uint8_t y, uint8_t stop)      /* palette_inc_range */
{
    do {
        uint8_t t = d(A_TARGET_PAL + y);
        if (S.pal[x & 0x1F] == 0x0F) S.pal[x & 0x1F] = t & 0x0F;
        else {
            uint8_t v = (uint8_t)(S.pal[x & 0x1F] + 0x10);
            if (v <= t) S.pal[x & 0x1F] = v;
        }
        --y; --x;
    } while (x != stop);
}

/* ending_draw_sprites ($860C): sprite block y copied to OAM from 0; returns the OAM end */
static uint8_t draw_block(uint8_t y)
{
    const uint8_t *blk = mm2(0x09, (unsigned)(b9(A_BLOCK_HI + y) << 8 | b9(A_BLOCK_LO + y)));
    uint8_t x = 0;
    for (int n = blk[0], i = 0; n > 0; --n)
        for (int k = 0; k < 4; ++k) S.oam[x++] = blk[1 + i++];
    return x;
}

static void ending_sky_palette(void)                                 /* ending_set_sky_palette */
{
    int x = S.anim_id + ((S.phi & 1) ? 0 : 1);
    S.pal[0x12] = S.pal[0x1A] = d(A_SKY + 2u * (unsigned)x);
    S.pal[0x13] = S.pal[0x1B] = d(A_SKY + 2u * (unsigned)x + 1);
}
static void ending_ground_palette(void)                              /* ending_set_ground_palette */
{
    int x = S.anim_id;
    if (!x) return;
    if (S.phi & 1) --x;
    for (int i = 0; i < 12; ++i) S.pal[i] = d(A_GROUND + 12u * (unsigned)x + (unsigned)i);
}

static void scene_sprites(void)                                      /* ending_scene_sprite_render */
{
    clear_oam();
    if (S.anim_id == 5) {                                            /* the helmet-off scene */
        uint8_t y = 4, c = 0x30;
        if (!(S.phi & 1)) { y = 5; c = 0x0F; }
        S.pal[0x11] = c;
        S.pal[0x19] = c & 0x0F;
        draw_block(y);
        return;
    }
    if (++S.anim_frame == 0x10) {
        S.anim_frame = 0;
        if (++S.type == 4) S.type = 0;
    }
    if (S.anim_id >= 4) { draw_block((S.phi & 1) ? S.type : 4); return; }
    uint8_t o = draw_block(S.type);                                  /* ending_player_render */
    unsigned s = (unsigned)S.fall_sub + d(A_FALL_VSUB + S.anim_id);
    S.fall_sub = (uint8_t)s;
    S.fall_y = (uint8_t)(S.fall_y + d(A_FALL_VEL + S.anim_id) + (s >> 8));
    if ((S.fc & 7) == 0 && ++S.boss_anim == 4) S.boss_anim = 0;
    uint8_t tile = d(A_FALL_TILE + S.anim_id * 4u + S.boss_anim);
    if (S.phi && S.anim_id) tile = d(A_FALL_FADE + (S.anim_id - 1u) * 4u + (S.phi >> 4));
    for (int x = 0x15; x >= 0; --x) {                                /* ending_scene_oam_loop */
        S.oam[o++] = (uint8_t)(d(A_FALL_Y + (unsigned)x) + S.fall_y);
        S.oam[o++] = tile;
        S.oam[o++] = 0x03;
        S.oam[o++] = d(A_FALL_X + (unsigned)x);
    }
}

static void parallax(void)                                           /* render_parallax_layers */
{
    uint8_t y = 0x50, x = 0, tile = 0x30;                            /* ent_flags = 0: no flash */
    for (int layer = 2; layer >= 0; --layer) {
        int n = d(A_PAR_COUNT + (unsigned)layer);
        unsigned s = (unsigned)S.psub[layer] + d(A_PAR_VSUB + (unsigned)layer);
        S.psub[layer] = (uint8_t)s;
        S.px[layer] = (uint8_t)(S.px[layer] + d(A_PAR_VEL + (unsigned)layer) + (s >> 8));
        for (; n > 0; --n) {                                         /* write_sprite_to_oam */
            S.oam[y++] = d(A_PAR_YX + x);
            S.oam[y++] = tile;
            S.oam[y++] = 0;
            S.oam[y++] = (uint8_t)(d(A_PAR_YX + x + 1u) + S.px[layer]);
            x = (uint8_t)(x + 2);
        }
        ++tile;
    }
}

static void fill_row(uint8_t tile)                                   /* ppu_fill_column_with_tile */
{
    S.col_n = 0x20;
    memset(S.col, tile, sizeof S.col);
}

static void column_tick(void)                                        /* ending_column_tick ($8603) */
{
    if (S.fc & 3) return;
    uint8_t x = S.anim_id;
    if (S.anim_frame == b9(A_SEC_LEN + x)) {
        if (S.anim_id & 1) return;
        S.anim_id++;
        S.anim_frame = 0;
        S.col_hi = 0x25; S.col_lo = 0xCC;
        return;
    }
    S.col[0] = b9(A_SEC_TILES + (uint8_t)(S.anim_frame + b9(A_SEC_BASE + x)));
    S.col_n++;
    S.col_lo++;
    S.anim_frame++;
}

static void row_addr(uint8_t y)                                      /* ending_calc_nt_addr */
{
    S.col_hi = (uint8_t)(0x20 | y >> 6);
    S.col_lo = (uint8_t)(y << 2);
}
static void scroll_step(void)                                        /* ending_scroll_step ($8609) */
{
    unsigned s = (unsigned)S.sy_sub + 0x78;
    S.sy_sub = (uint8_t)s;
    uint8_t y = (uint8_t)(S.sy + (s >> 8));
    if (y >= 0xF0) y = 0;
    S.sy = y;
    if ((y & 7) == 0) { row_addr(y); S.col_n = 0x20; memset(S.col, 0, sizeof S.col); return; }
    uint8_t x = S.anim_id;
    if (y != b9(A_TRIGGER + x)) return;
    row_addr(y & 0xF8);
    S.col_lo = b9(A_ROW_LO + x);
    S.col_n = b9(A_ROW_COUNT + x);
    for (int i = 0; i < S.col_n && i < 32; ++i) S.col[i] = b9((unsigned)(S.credit + i));
    S.credit = (uint16_t)(S.credit + S.col_n);
    S.anim_id++;
}

/* wait_for_vblank_0D: MM2's NMI work for the next frame, into MM6's buffers */
static void present(void)
{
    for (int i = 0; i < 256; ++i) W(0x0200 + i, S.oam[i]);
    for (int i = 0; i < 32; ++i) W(0x0360 + i, S.pal[i]);
    W(0x48, 0);
    if (S.col_n) {
        /* ppu_scroll_column_update (+1 increment) through MM6's NMI VRAM queue ($0780, length $47,
         * 3E:C6D7), so the row lands in vblank as MM2's does. With that queue the NMI skips its
         * palette upload ($46), so the palette goes into the queue too. */
        unsigned n = S.col_n > 32 ? 32 : S.col_n, q = 0;
        W(0x0780 + q++, n); W(0x0780 + q++, S.col_hi); W(0x0780 + q++, S.col_lo);
        for (unsigned i = 0; i < n; ++i) W(0x0780 + q++, S.col[i]);
        W(0x0780 + q++, 32); W(0x0780 + q++, 0x3F); W(0x0780 + q++, 0x00);
        for (unsigned i = 0; i < 32; ++i) W(0x0780 + q++, S.pal[i]);
        W(0x47, q);
        W(0x46, 0);
        S.col_n = 0;
    } else W(0x46, 1);
    W(M_F7, 0); W(M_SX, 0); W(M_SY, 0); W(M_F4, 0); W(M_FA, 0);
    W(M_F9, S.sy);
    W(M_F8, S.nt & 1);                                               /* PPUCTRL bit 0: NT $2400 */
    W(M_FC, 0x90);                                                   /* MM2's ppuctrl: BG $1000, sprites $0000, NMI */
    W(M_FB, 0);                                                      /* vertical mirroring (MMC1 control $0E) */
    W(M_FD, S.rendering ? 0x1E : 0);
    S.fc++;
    S.frames++;
}

/* rendering off, as disable_nmi_and_rendering leaves it: no NMI, no frame counter */
static void blank(void)
{
    for (int i = 0; i < 256; ++i) W(0x0200 + i, 0xF8);
    W(M_FD, 0);
    S.frames++;
}

/* The staff screen's setup, all while MM2 has rendering off (ending_scene_next, anim_id 6) */
static int staff_screen(void)
{
    cyc_mod_io_write(0x2001, 0);
    if (!chr_group(0)) return 0;                                     /* load_stage_nametable */
    nt_write(0x2000, mm2(0x0B, A_STAR_NT), 0x400);
    uint8_t row[32];
    for (int r = 0; r < 32; ++r) {
        memset(row, d(A_NT_FILL + 0x1Fu - (unsigned)r), sizeof row);
        nt_write((uint16_t)(0x2400 + r * 32), row, sizeof row);
    }
    if (!chr_group(5)) return 0;
    memset(row, 0, sizeof row);
    for (int r = 0; r < 32; ++r) nt_write((uint16_t)(0x2000 + r * 32), row, sizeof row);
    for (int i = 0; i < 32; ++i) S.pal[i] = d(A_STAGE_PAL + (unsigned)i);   /* load_scroll_palette X = $1F */
    S.nt++;
    clear_oam();
    S.pal[0x13] = 0x30;
    sound(0x0D);
    S.rendering = 1;
    memset(S.px, 0, sizeof S.px); memset(S.psub, 0, sizeof S.psub);   /* clear_parallax_positions */
    S.col_hi = 0x25; S.col_lo = 0xAC;
    S.gc = 0xA2; S.plo = 0; S.anim_id = 0;
    return 1;
}

/* ---- the scene: one call = MM2's work up to its next wait_for_vblank_0D ------------- */
static void step(void)
{
    for (;;) switch (S.phase) {
    case P_WAIT:                                                     /* ending_wait_loop */
        present();
        if (--S.gc == 0) { sound(0x13); S.gc = 4; S.plo = 0x3F; S.phase = P_FADE; }
        return;
    case P_FADE:                                                     /* ending_scene_fade_loop */
        if (--S.plo == 0) {
            S.plo = 0x3F;
            palette_inc_range(0x1B, 0x3B, 0x0F);
            if (--S.gc == 0) { S.phase = P_SCENE_NEXT; continue; }
        }
        scene_sprites();
        present();
        return;
    case P_SCENE_NEXT:                                               /* ending_scene_next */
        S.gc = d(A_TIMER_LO + S.anim_id);
        S.plo = d(A_TIMER_HI + S.anim_id);
        S.phi = 0x3F;
        S.phase = P_SCENE;
        continue;
    case P_SCENE: {                                                  /* ending_scene_timer */
        if (S.phi) S.phi--;
        if (S.anim_id == 5) S.nt = S.phi & 1;
        else { ending_sky_palette(); ending_ground_palette(); }
        if (S.anim_id == 0 && (S.fc & 7) == 0) palette_inc_range(0x1F, 0x3F, 0xFF);
        scene_sprites();
        present();
        unsigned t = (unsigned)(S.plo << 8 | S.gc);
        if (t) { --t; S.gc = (uint8_t)t; S.plo = (uint8_t)(t >> 8); return; }
        S.gc = 0xFF; S.plo = 0xFF;
        if (++S.anim_id != 6) { S.phase = P_SCENE_NEXT; return; }
        S.rendering = 0;                                             /* disable_nmi_and_rendering */
        S.black = BLACK_FRAMES;
        S.phase = P_BLACK;
        return;
    }
    case P_BLACK:
        if (S.black) { S.black--; blank(); return; }
        if (!staff_screen()) { S.phase = P_END; continue; }
        S.phase = P_STAFF;
        continue;
    case P_STAFF:                                                    /* ending_health_bar_loop: "STAFF" */
        if ((S.gc & 3) == 0 && S.plo != 5) {
            S.col[0] = d(A_STAFF + S.plo);
            S.col_n++;
            S.plo++;
            S.col_lo++;
        }
        parallax();
        present();
        if (--S.gc == 0) { S.col_lo = 0xA0; fill_row(0x20); S.phase = P_STAFF_CLEAR; }
        return;
    case P_STAFF_CLEAR:                                              /* ppu_fill_column_with_tile's wait */
        present();
        S.phase = P_WALK_INIT;
        return;
    case P_WALK_INIT:                                                /* ending_walk_main_init */
        S.gc = 0x49; S.plo = 0x01;
        S.anim_frame = 0;
        S.col_hi = 0x25; S.col_lo = 0x83;
        S.phase = P_WALK;
        continue;
    case P_WALK: {                                                   /* ending_walk_frame_loop */
        column_tick();
        parallax();
        present();
        unsigned t = (unsigned)(S.plo << 8 | S.gc) - 1;
        S.gc = (uint8_t)t; S.plo = (uint8_t)(t >> 8);
        if (S.plo) return;
        if (S.gc == 0) { S.col_hi = 0x25; S.col_lo = 0x80; fill_row(0x20); S.phase = P_NEXTCOL1; return; }
        if (S.gc == 0xD0 && S.anim_id >= 0x0E) sound(0x14);
        return;
    }
    case P_NEXTCOL1:                                                 /* ending_walk_next_column */
        present();
        S.col_hi = 0x25; S.col_lo = 0xC0; fill_row(0x20);
        S.phase = P_NEXTCOL2;
        return;
    case P_NEXTCOL2:
        present();
        if (++S.anim_id != 0x10) { S.phase = P_WALK_INIT; return; }
        S.pal[2] = S.pal[3] = 0x0F;
        S.anim_id = 0;
        S.nt = 0;
        S.credit = A_CREDITS;                                        /* ending_init_walk ($8606) */
        S.phase = P_ROLL;
        return;
    case P_ROLL:                                                     /* ending_final_walk_loop */
        scroll_step();
        parallax();
        present();
        if (S.anim_id == 0x3C && S.sy == 0) {
            S.phase = P_START;
            if (getenv("MM6_SCENE2_DEBUG")) fprintf(stderr, "[ending2] waiting for START after %u frames\n", S.frames);
        }
        return;
    case P_START:                                                    /* ending_wait_for_start */
        parallax();
        present();
        if (R(0x42) & 0x10) S.phase = P_END;                         /* MM6's new presses: START */
        return;
    default:
        return;
    }
}

/* ending_scene_init up to its first wait */
static int build_screen(void)
{
    W(M_FD, 0);
    cyc_mod_io_write(0x2001, 0);
    if (!chr_group(4)) return 0;
    render_layout(A_LAYOUT1);                                        /* NT $2400 */
    render_layout(A_LAYOUT2);                                        /* NT $2000 */
    S.nt = 1;                                                        /* reset_scroll_state, inc nametable_select */
    S.anim_id = S.anim_frame = S.boss_anim = S.type = S.fall_y = 0;
    memset(S.pal, 0x0F, sizeof S.pal);
    sound(0xFF);
    clear_oam();
    S.rendering = 1;
    S.gc = 0xBB;
    S.phase = P_WAIT;
    const char *fc = getenv("MM6_ENDING2_FC");                      /* QA: MM2's frame_counter here (any value in */
    if (fc && *fc) S.fc = (uint8_t)strtoul(fc, NULL, 16);           /* play), to compare frame by frame with MM2 */
    return 1;
}

static void end_scene(void)
{
    for (unsigned i = 0; i < NSAVED; ++i) W(k_saved[i], S.saved[i]);
    for (int i = 0; i < 256; ++i) W(0x0200 + i, 0xF8);
    W(M_FD, 0);
    W(0x48, 0x50);                                                   /* the NMI turns rendering off */
    sound(0xFF);                                                     /* MM2 cold-boots here: its music stops */
    if (getenv("MM6_SCENE2_DEBUG")) fprintf(stderr, "[ending2] done after %u frames\n", S.frames);
    S.phase = P_EXIT;
}

/* ---- the host: MM6's castle-map screen (hooks in mm6_scene2.c) -------------------------- */
int mm6_ending2_begin(void)
{
    if (!s_on || !mm6_crossover_has_mm2() || !mm6_crossover_mm2()) return 0;
    memset(&S, 0, sizeof S);
    S.phase = P_PENDING;
    mm6_save_write();                                                /* the castle cleared flag (save v9) */
    return 1;
}

/* 3B:BB4C (JSR CA89): start the ending instead of MM6's map */
int mm6_ending2_on_map(void)
{
    if (S.phase != P_PENDING || cyc_mod_isolated()) return 0;
    for (unsigned i = 0; i < NSAVED; ++i) S.saved[i] = R(k_saved[i]);
    if (!build_screen()) { memset(&S, 0, sizeof S); return 0; }
    W(0xDC, 0x1A);                                                   /* MM6: its silent track */
    if (getenv("MM6_SCENE2_DEBUG")) fprintf(stderr, "[ending2] starts\n");
    CycModRegs r;
    cyc_mod_regs(&r);
    uint8_t s = (uint8_t)(r.s - 2);                                  /* push $BB4E: "return" to BB4F */
    W(0x0100 + (uint8_t)(s + 1), 0x4E);
    W(0x0100 + (uint8_t)(s + 2), 0xBB);
    r.s = s;
    cyc_mod_set_regs(&r);
    return 1;
}

/* 3E:C5F6 called from BB51 while the ending runs: 1 = handled */
int mm6_ending2_on_wait(void)
{
    if (S.phase <= P_PENDING || S.phase >= P_SELECT || cyc_mod_isolated()) return 0;
    CycModRegs r;
    cyc_mod_regs(&r);
    uint16_t lo = (uint16_t)(0x0100 + (uint8_t)(r.s + 1)), hi = (uint16_t)(0x0100 + (uint8_t)(r.s + 2));
    if ((R(lo) | R(hi) << 8) != 0xBB53) return 0;
    flush_sounds();
    if (S.phase == P_END) end_scene();                               /* after the last frame was shown */
    else step();
    flush_sounds();
    if (S.phase == P_EXIT) {
        W(lo, 0x9D); W(hi, 0xBB);                                    /* after the wait: BB9E RTS */
        S.phase = P_SELECT;
    } else {
        W(lo, 0x4E); W(hi, 0xBB);                                    /* after the wait: BB4F again */
        if (S.rendering) cyc_mod_io_write(0x2001, 0x1E);
    }
    r.a = 1;
    cyc_mod_set_regs(&r);
    return 1;
}

/* 3E:CDC0 (JMP CD49 after CDBD's castle map): after the ending, MM6's stage select (CD41) */
static int on_select(uint16_t addr)
{
    (void)addr;
    if (mm6_scene3_on_select()) return 1;                            /* after MM3's ending (mm6_scene3.c) */
    if (mm6_scene4_on_select()) return 1;                            /* [C4] after MM4's ending (mm6_scene4.c) */
    if (mm6_scene5_on_select()) return 1;                            /* [C5] after MM5's ending (mm6_scene5.c) */
    if (mm6_scene1_on_select()) return 1;                            /* [C1] after MM1's ending (mm6_scene1.c) */
    if (S.phase != P_SELECT || cyc_mod_isolated()) return 0;
    memset(&S, 0, sizeof S);
    W(0x51, 0);                                                      /* stage 0's slot: no fortress path at F0F2 */
    mm6_select_show_mm2();
    mm6_save_write();
    CycModRegs r;
    cyc_mod_regs(&r);
    uint8_t s = (uint8_t)(r.s - 2);                                  /* push $CD40: the RTS goes to CD41 */
    W(0x0100 + (uint8_t)(s + 1), 0x40);
    W(0x0100 + (uint8_t)(s + 2), 0xCD);
    r.s = s;
    cyc_mod_set_regs(&r);
    if (getenv("MM6_SCENE2_DEBUG")) fprintf(stderr, "[ending2] back to the stage select\n");
    return 1;
}

int mm6_ending2_active(void) { return S.phase > P_PENDING; }
/* mm6_skip.c: A held 3 s during the ending; now = 1 ends it as START on its last screen does
 * (P_END: the next frame wait restores MM6 and goes on to the stage select) */
int mm6_ending2_skip(int now)
{
    if (S.phase <= P_PENDING || S.phase >= P_END) return 0;
    if (now) S.phase = P_END;
    return 1;
}

/* ---- savestate ---------------------------------------------------------------------- */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S) return -1;
    memcpy(out, &S, sizeof S);
    return (int)sizeof S;
}
static int ss_valid(const uint8_t *in, int len)
{
    if (!len) return 1;
    return in && len == (int)sizeof S && in[0] <= P_SELECT;
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&S, in, sizeof S); else memset(&S, 0, sizeof S);
    return 1;
}

void mm6_ending2_enable(int on)
{
    s_on = on != 0;
    memset(&S, 0, sizeof S);
    nes_mod_set_function_hook_enabled("mm6.ending2.select", s_on);
}
NES_MOD_CONSTRUCTOR(register_mm6_ending2)
{
    nes_mod_register_function_entry_plugin("mm6.ending2.select", 0xCDC0, on_select);
    nes_mod_register_savestate_hook("mm6.ending2", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.ending2", ss_valid);
    nes_mod_set_function_hook_enabled("mm6.ending2.select", 0);
}
