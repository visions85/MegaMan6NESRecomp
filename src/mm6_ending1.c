/* MM1's ending (bank 6 ending_main $AB00, stage $0B) in MM6's castle-map screen; started with
 * mm6_scene1_begin(MM6_SCENE1_ENDING, 0) (mm6_scene1.h), hosted by mm6_scene1.c. C1 owns this file.
 * Research: tools/crossover/mm1/MM1_WILY_STAGES.md 5.7.
 *
 * MM1 runs its ending as a stage: after Wily's tally (tally_exit, current_stage 9 -> $0B) bank 5's
 * stage_common_chr loads stage $0B (bank 5's second-stage data: CHR list $8D20, palette $8CD0, aux
 * table $8E9F, screens $14-$1E, start screen 7:$C2EB[$0B], room 05:$93A0[$0B], music 05:$9394[$0B]),
 * draws the start screens with rendering off and jumps to bank 6. ending_main then runs its frames
 * through run_frame_for_bank6 (bank 5's move_left $9E6D and camera_update $988F: the player walks
 * left, the camera follows and scroll_draw_left queues the incoming 32x32 blocks) and
 * render_frame_for_bank6 (render_entities, next_frame_input, the $BD / $BE time units). All of that is
 * transcribed here against the MM1 machine model of mm6_scene1_int.h; text, cast list, closing card,
 * palettes, metatiles and CHR are read from the MM1 ROM at run time (addresses below, bank 6 unless
 * named).
 *
 * As in MM1 after Wily's tally: no HUD ($BB = $FF: the tally exit's second DEC), $BF = 0, checkpoint
 * 0. The leftover RAM MM1 does not clear (the clouds' and the player's x subpixels, the override search
 * start $8E) starts at 0. */
#include "mm6_scene1.h"
#include "mm6_scene1_int.h"
#include <stdlib.h>
#include <string.h>

enum {
    A_TEXT     = 0xAEBB,        /* epilogue text and staff lines: length, PPU address, characters */
    A_CAST     = 0xAE4B,        /* cast list: trigger (screen | x), palette rows / spawn codes */
    A_FADE     = 0xAB8D,        /* text colour ramp, 4 */
    A_CARD     = 0xB0AB,        /* closing card: two blocks (length, PPU address, characters) */
};
enum {                          /* bank 5 (stage $0B data) and the fixed bank */
    B5_CHR = 0x8D20, B5_PAL = 0x8CD0, B5_AUX = 0x8E9F, B5_ROOMDESC = 0x8C71, B5_SCREENMAP = 0x8C00,
    B5_GRID = 0x8C30, B5_METATILE = 0x8000, B5_ATTR = 0x8300, B5_ROOM = 0x93A0, B5_REC = 0x93C3,
    B5_MUSIC = 0x9394,
    F_START_SCREEN = 0xC2EB, F_LAND_Y = 0xC51A, F_CHR_STREAM = 0xC6B0, F_PROBE_Y = 0xCB96,
    F_CLASS = 0xCD46, F_HALFW_ANIM = 0xFAB5, F_HALFW_AI = 0xFB38,
};
#define STAGE 0x0B
static uint8_t s5(unsigned a) { return m1_b(5, a); }   /* stage $0B's data bank (stage_bank_switch: $0B - 6) */
static uint8_t f7(unsigned a) { return m1_b(7, a); }
static uint8_t b6(unsigned a) { return m1_b(6, a); }

/* ---- bank 5 / fixed-bank stage routines -------------------------------------------------------- */
static uint8_t override_search(unsigned y)               /* CD8A: Y = start; record $0721+Y */
{
    if (R1(Z_DEMO)) return 0;
    for (;;) {
        y &= 0xFF;
        if (R1(0x721 + y)) {
            uint8_t scr = R1(0x722 + y);
            if (scr > R1(Z_T0C)) return 0;
            if (scr == R1(Z_T0C)) {
                uint8_t x = R1(Z_T0D), yy = R1(Z_T0E), x2 = R1(0x725 + y), y2 = R1(0x726 + y);
                if (R1(0x723 + y) <= x && (!x2 || x < x2) && R1(0x724 + y) <= yy && (!y2 || yy < y2)) {
                    if (!R1(0x2F)) return R1(0x721 + y) | 0x80;
                    return R1(0x721 + y) == 4 ? 0 : 1;
                }
            }
        }
        y += 6;
        if (!(y & 0xFF)) return 0;
    }
}
static uint8_t sample_tile(void)                         /* CCB7: screen $0C, x $0D, y $0E -> class */
{
    uint8_t c = override_search(R1(0x8E));
    if (c) return c;
    if (R1(Z_T0E) >= 0xF0) {
        uint8_t ey = R1(E_Y + R1(0x2F));
        if (ey >= 0xF1 || ey < 0x80) W1(Z_T0E, 0);
    }
    unsigned g = (s5(B5_SCREENMAP + R1(Z_T0C)) << 1) & 0xFF;
    unsigned grid = s5(B5_GRID + g) | s5(B5_GRID + g + 1) << 8;
    unsigned i = ((R1(Z_T0D) >> 2) & 0x38) | ((R1(Z_T0E) >> 5) & 7);
    unsigned id = m1_b(5, grid + i), q = B5_METATILE + id * 4;
    if (R1(Z_T0E) & 0x10) ++q;
    if (R1(Z_T0D) & 0x10) q += 2;
    uint8_t cls = f7(F_CLASS + ((STAGE * 4 + (s5(q) >> 6)) & 0xFF));
    if (cls == 2 && !R1(0x2F)) W1(0x2E, R1(Z_T0D) & 0xF0);
    return cls;
}
static uint8_t probe_tile_vertical(void)                 /* CB6F for the player: 1 = blocked */
{
    W1(Z_T0C, R1(Z_GEN_HI)); W1(Z_T0D, R1(Z_GEN));
    for (int x = 2; x >= 0; --x) { W1(Z_T0E, R1(Z_T03) + f7(F_PROBE_Y + x)); W1(0x2A + x, sample_tile()); }
    W1(E_FLAGS, R1(E_FLAGS) & 0xDF);                     /* probe_result_vertical D790 */
    for (int x = 2; x >= 0; --x) {
        uint8_t a = R1(0x2A + x);
        if (a & 0x80) {
            a &= 0x7F;
            if (a == 3) { W1(0x26, 2); return 1; }
            if (a == 4) continue;
            return 1;
        }
        if (a == 1 || a == 4 || a == 3) return 1;        /* spikes (3): MM1 dies; never on this ground */
        if (a == 2) W1(0x30, R1(0x30) | (x == 2 ? 2 : x == 1 ? 4 : 8));
        else if (a == 5) W1(0x94, a);
    }
    return 0;
}
static void move_left(void)                              /* $9E6D for slot $2F = 0 */
{
    int x = R1(0x2F);
    unsigned s = (unsigned)R1(E_XSUB + x) - R1(E_XVSUB + x);
    W1(0x21, s);
    unsigned b = s >> 8 & 1;
    unsigned p = (unsigned)R1(E_X + x) - R1(E_XV + x) - b;
    b = p >> 8 & 1;
    uint8_t yy = (uint8_t)p, a = (uint8_t)(R1(E_XS + x) - b);
    uint8_t lim = R1(0x27), r = (uint8_t)(a - lim);
    int clamp = (r & 0x80) || (a < lim) || (a == lim && yy < 0x10);
    if (clamp) { a = lim; yy = 0x10; W1(0x26, 4); }
    W1(0x20, a); W1(0x22, yy);
    uint8_t an = R1(E_ANIM + x), hw;                      /* wall_probe_left */
    if (an == 0xFF) { hw = f7(F_HALFW_AI + R1(E_AI + x)); if (!hw) hw = f7(F_HALFW_ANIM + R1(E_AI + x)); }
    else hw = f7(F_HALFW_ANIM + an);
    W1(0x10, hw);
    unsigned g = (unsigned)R1(0x22) - hw;
    W1(Z_GEN, g); W1(Z_GEN_HI, R1(0x20) - (g >> 8 & 1));
    W1(Z_T03, R1(E_Y + x));
    if (!probe_tile_vertical()) return;
    unsigned e = (R1(Z_GEN) & 0xF0) + (uint8_t)(hw + 0x10);
    W1(0x22, e); W1(0x20, R1(Z_GEN_HI) + (e >> 8));
}
/* redraw_metatile CDE8: the 32x32 block at jump_ptr (screen $05, x bits 7-5, y/8 bits 4-0) into the
 * strip buffer at cursor $0D */
static void redraw_metatile(void)
{
    W1(Z_NTBUF, R1(Z_NTBUF) + 1);
    unsigned x = R1(Z_T0D);
    uint8_t j = R1(Z_JP), jh = R1(Z_JP_HI);
    uint8_t nth = (jh & 1) ? 0x24 : 0x20, ath = (jh & 1) ? 0x27 : 0x23;   /* nametable_addr_from_column */
    unsigned off = ((unsigned)(j & 0x1F) << 5) | ((j & 0xE0) >> 3);
    W1(NTBUF + 1 + x, off); W1(NTBUF + x, nth | (off >> 8));
    x += 2;
    uint8_t t0c = R1(Z_T0C), t0d = R1(Z_T0D), t0e = R1(Z_T0E);
    W1(Z_T0C, jh); W1(Z_T0D, j & 0xE0); W1(Z_T0E, (j & 0x1F) << 3);
    uint8_t cls = override_search(0);
    W1(Z_T0C, t0c); W1(Z_T0D, t0d); W1(Z_T0E, t0e);
    uint8_t id;
    if (cls == 0x84) id = 0;                             /* a door record: never in stage $0B */
    else {
        unsigned g = (s5(B5_SCREENMAP + jh) << 1) & 0xFF;
        unsigned grid = s5(B5_GRID + g) | s5(B5_GRID + g + 1) << 8;
        id = m1_b(5, grid + (j >> 2));
    }
    unsigned q = B5_METATILE + id * 4u;                  /* expand_metatiles CED7 */
    for (int row = 0; row < 2; ++row) {
        for (int col = 0; col < 2; ++col) {
            uint8_t t = (uint8_t)(s5(q++) << 2);
            W1(NTBUF + x, t); W1(NTBUF + 1 + x, t + 1); W1(NTBUF + 4 + x, t + 2); W1(NTBUF + 5 + x, t + 3);
            x += 2;
        }
        x += 4;
    }
    W1(Z_T0E, 0); W1(Z_T0F, 0);
    W1(NTBUF + 1 + x, 0xC0 | ((j << 1) & 0x38) | (j >> 5));   /* attribute_addr_from_x CF06 */
    W1(NTBUF + x, ath);
    x += 2;
    W1(NTBUF + x, s5(B5_ATTR + id));
    ++x;
    W1(Z_T0D, x);
}
static void sdraw_left_loop(void)                       /* $9FB2: temp_0C steps leftward from jump_ptr */
{
    do {
        uint8_t jh = R1(Z_JP_HI);
        if ((jh & 0x80) || jh < R1(0x27)) return;
        uint8_t j = R1(Z_JP);
        if (!(j & 3) && !((j & 0x10) && R1(0xBF))) redraw_metatile();
        if (!R1(Z_JP)) W1(Z_JP_HI, R1(Z_JP_HI) - 1);
        W1(Z_JP, R1(Z_JP) - 1);
        W1(Z_T0C, R1(Z_T0C) - 1);
    } while (R1(Z_T0C));
}
static void draw_full_screen(uint8_t screen)             /* $A0D8 with NMI off: the buffer flushed by hand */
{
    W1(Z_JP_HI, screen); W1(Z_JP, 0xFF); W1(0x2F, 0);
    do {
        W1(Z_T0D, 0); W1(Z_NTBUF, 0); W1(Z_T0C, 8);
        sdraw_left_loop();
        m1_flush_nt();
    } while (R1(Z_JP) != 0xFF);
}
static void camera_update(void)                          /* $988F */
{
    unsigned c = (unsigned)R1(0x22) - 0x80;
    W1(Z_CAMX, c);
    uint8_t a = (uint8_t)(R1(0x20) - (c >> 8 & 1)), lim = R1(0x27);
    int left = (((uint8_t)(a - lim)) & 0x80) || a < lim;
    if (left) { W1(Z_CAMS, lim); W1(Z_CAMX, 0); }
    else {
        W1(Z_CAMS, a);
        if (a == R1(0x28)) W1(Z_CAMX, 0);
        else {
            unsigned d = (unsigned)R1(E_X) - R1(0x22);
            W1(Z_T0C, d);
            uint8_t hi = (uint8_t)(R1(E_XS) - R1(0x20) - (d >> 8 & 1));
            if (!(hi & 0x80)) {
                if (R1(Z_T0C)) {                         /* scroll_draw_left $9F9E */
                    W1(0x8D, 1); W1(Z_NTBUF, 0); W1(Z_T0D, 0);
                    W1(Z_JP_HI, R1(E_XS) - 1); W1(Z_JP, R1(E_X));
                    sdraw_left_loop();
                }
            }
            /* moving right (scroll_draw_right): the ending only walks left */
        }
    }
    int x = R1(0x2F);                                    /* position_writeback $98D8 */
    W1(E_XS + x, R1(0x20)); W1(E_X + x, R1(0x22)); W1(E_XSUB + x, R1(0x21));
}
static void chr_stream_tile(void)                        /* C666 */
{
    if (!R1(0x92)) { W1(0x93, R1(Z_GEN_HI)); W1(0x92, 0x10); }
    W1(0x92, R1(0x92) - 1);
    unsigned x = R1(0x93);
    W1(VRAMBUF, f7(F_CHR_STREAM + x));
    uint8_t ref = f7(F_CHR_STREAM + 1 + x);
    unsigned lo = (R1(0x92) << 4) & 0xFF, src = (0x80u | (ref & 0xFC) >> 2) << 8 | lo;
    W1(VRAMBUF + 1, lo);
    for (int y = 0; y < 16; ++y) W1(0x382 + y, m1_b(ref & 3, src + y));
    W1(Z_VRAMN, 0x10);
}
static void queue_bg_palette(void)                       /* C73F */
{
    W1(Z_PQ1, 0xD0); W1(Z_PQ2, 0xD0); W1(Z_PQ1 + 1, 0x03); W1(Z_PQ2 + 1, 0x03);
    W1(Z_PDEST, 0x10); W1(Z_PTIMER, 1);
}
static void emit_hud(unsigned *y, uint8_t tile)          /* emit_hud_sprite D41A */
{
    W1(OAM + 7 + *y, R1(Z_T0C)); W1(OAM + 5 + *y, tile); W1(OAM + 6 + *y, R1(0x12)); W1(OAM + 4 + *y, R1(Z_T0E));
    if (*y == 0xF8) return;
    *y += 4;
    if (R1(Z_T0E) != 0xF8) W1(Z_T0E, R1(Z_T0E) - 8);
}
static void draw_hud(void)                               /* D36E: $BB bit 7 = none, else the score */
{
    unsigned y = R1(Z_T0D);
    if (R1(0xBB) & 0x80) { W1(Z_T0D, y); return; }
    W1(Z_T0C, 0x68); W1(0x12, 1);
    for (int x = 6; x >= 0; --x) { W1(Z_T0E, 0x10); emit_hud(&y, R1(0x72 + x) | 0xF0); W1(Z_T0C, R1(Z_T0C) + 8); }
    W1(Z_T0D, y);                                        /* $BB nonzero (menus): score only */
}
static void render_entities(void)                        /* D131 */
{
    W1(Z_T0D, 0);
    m1_hide_sprites(0, 0x40);
    if (R1(Z_FRAME) & 1) {
        draw_hud();
        for (int s = 0; s < R1(0x54); ++s) if (!m1_draw_entity(s)) return;
    } else {
        for (int s = R1(0x54) - 1; s >= 0; --s) if (!m1_draw_entity(s)) return;
        draw_hud();
    }
}
static void init_entity_slot(int x, uint8_t a)           /* F6A1 (init_entity_slot) */
{
    int y = R1(0x2F);
    W1(E_AI + x, a); W1(E_ANIM + x, 0xFF);
    W1(E_Y + x, R1(E_Y + y)); W1(E_X + x, R1(E_X + y)); W1(E_XS + x, R1(E_XS + y));
    W1(E_FLAGS + x, (R1(E_FLAGS + y) & 0x40) | 0x02);
    W1(E_HP + x, 0x14); W1(E_FRAME + x, 0); W1(E_CTRL + x, 0); W1(E_TIMER + x, 0);
    if (x >= 0x10) W1(0x580 + x, 0);
}
static void ending_queue_line(void)                      /* ending_queue_line: from Y = l[0] */
{
    unsigned p = R1(0x5A) | R1(0x5B) << 8, y = Q1.l[0];
    uint8_t n = m1_b(6, p + y);
    W1(Z_VRAMN, n);
    W1(Z_T0C, n + 2);
    for (unsigned x = 0;; ++x) {
        if (++y == 0x100) { y = 0; W1(0x5B, R1(0x5B) + 1); p += 0x100; }
        if (x == R1(Z_T0C)) break;
        W1(VRAMBUF + x, m1_b(6, p + y));
    }
    W1(0x59, y);
}
static void after_frame(void)                            /* next_frame_input's pad read (no demo) */
{
    W1(Z_PAD_PREV, R1(Z_PAD));
    W1(Z_PAD, (Q1.pad & 0x10) ? 0x08 : 0);               /* MM6 START ($10) -> MM1 START ($08) */
    W1(Z_PRESS, (R1(Z_PAD) ^ R1(Z_PAD_PREV)) & R1(Z_PAD));
}
static void unit_tick(void)                              /* render_frame_for_bank6's $BD / $BE; Q1.c = its carry */
{
    W1(0xBD, R1(0xBD) + 1);
    Q1.c = 0;
    if (R1(0xBD) == 0x3E) { W1(0xBE, R1(0xBE) + 1); W1(0xBD, 0); Q1.c = 1; }
}
#define RENDER_FRAME() do { render_entities(); M1_YIELD(); after_frame(); unit_tick(); } while (0)
#define RUN_FRAME() do { move_left(); camera_update(); render_entities(); M1_YIELD(); after_frame(); unit_tick(); } while (0)

/* ---- the stage load (stage_common_chr $906A .. respawn, ending_enter), rendering off ------------ */
void m1_ending_start(void)
{
    W1(Z_STAGE, STAGE); W1(Z_BANK, 5);
    W1(0xBB, 0xFF); W1(0xBF, 0); W1(0x55, 0); W1(Z_DEMO, 0); W1(0xAB, 0);
    W1(Z_CTRL, 0x10); W1(Z_MASK, 0x06);
    unsigned n = s5(B5_CHR), a = 0;                      /* load_stage_chr C75B (Wily list) */
    for (unsigned r = 0; r < n; ++r) {
        uint8_t ref = s5(B5_CHR + 1 + 2 * r), pages = s5(B5_CHR + 2 + 2 * r);
        unsigned src = (0x80u | (ref & 0xFC) >> 2) << 8;
        for (unsigned i = 0; i < pages * 256u; ++i) m1_ppu_write(a++, m1_b(ref & 3, src + i));
    }
    for (unsigned i = 0; i < 32; ++i) m1_ppu_write(0x3F00 + i, s5(B5_PAL + i));   /* load_stage_palette_aux C483 */
    for (unsigned i = 0; i < 0x30; ++i) W1(PALSH + i, s5(B5_PAL + i));
    {
        unsigned cnt = s5(B5_AUX + 1), y = (cnt * 6 + 1) & 0xFF;
        for (; y; --y) W1(0x71F + y, s5(B5_AUX + y));
    }
    unsigned x = STAGE;                                  /* respawn_checkpoint $9081 (checkpoint 0) */
    W1(0x27, f7(F_START_SCREEN + x));
    W1(Z_CAMS, R1(0x27) + 1);
    draw_full_screen(R1(0x27) + 1);
    W1(E_XS, R1(0x27));
    draw_full_screen(R1(0x27));
    W1(0x8B, s5(B5_REC + x)); W1(0x8C, R1(0x8B) + 1);
    W1(0x29, s5(B5_ROOM + x));
    W1(0x28, (s5(B5_ROOMDESC + R1(0x29)) & 0x1F) + R1(0x27));
    W1(Z_CAMS, R1(E_XS));
    W1(Z_CAMX, 0); W1(0x5F, 0); W1(Z_SEQSTEP, 0); W1(0x8F, 0); W1(0x98, 0); W1(0x99, 0); W1(0x6C1, 0);
    for (int i = 0x0F; i >= 0; --i) W1(0x7B + i, 0);
    m1_hide_sprites(0, 0x40);
    W1(0x54, 0x20);
    for (int i = 0x1F; i >= 0; --i) W1(0x601 + i, 0xF8);  /* room_reset $A105 (also $0620: MM1's loop) */
    for (int i = 0x0F; i >= 0; --i) W1(0x7B + i, 0xFF);
    m1_snd(s5(B5_MUSIC + x));
    W1(E_X, 0x80); W1(0x22, 0x80); W1(E_Y, 0x04);
    W1(Z_CTRL, R1(Z_CTRL) | 0x80);
    const char *e = getenv("MM6_SCENE1_XSUB");           /* QA: MM1's leftover x subpixels of slots 0-4 */
    if (e && *e) {
        char *end = (char *)e;
        for (int i = 0; i < 5 && *end; ++i) { W1(E_XSUB + i, (uint8_t)strtol(end, &end, 16)); if (*end == ',') ++end; }
    }
    Q1.pc = 0;
}

/* ---- ending_main ($AB00) ----------------------------------------------------------------------- */
void m1_ending_step(void)
{
    switch (Q1.pc) {
    case 0:
        W1(E_Y, 0xF8); W1(E_TIMER, 0); W1(0xBD, 0); W1(0xBE, 0); W1(0x8B, 0); W1(0x27, 0x14); W1(0x28, 0x1E);
        {
            uint8_t a = 0x30;
            W1(Z_T0C, 0x30);
            for (int x = 4; x; --x) {                    /* four clouds, anim $8B */
                init_entity_slot(x, a);
                W1(E_ANIM + x, 0x8B); W1(E_FLAGS + x, 0); W1(E_Y + x, 0x77);
                W1(E_X + x, R1(Z_T0C));
                a = (uint8_t)(R1(Z_T0C) + 0x40);         /* init_entity_slot returns with CLC */
                W1(Z_T0C, a);
            }
        }
        do RENDER_FRAME(); while (R1(0xBE) != 1);
        W1(Z_SEQF, 3);
        W1(0xBE, 0); W1(0x59, 0); W1(0x5A, A_TEXT & 0xFF); W1(0x5B, A_TEXT >> 8);
        do {                                             /* ending_text_page */
            {
                unsigned y = R1(0x59), p = R1(0x5A) | R1(0x5B) << 8;
                W1(0x5C, m1_b(6, p + y));
                if (++y == 0x100) { y = 0; W1(0x5B, R1(0x5B) + 1); }
                Q1.l[0] = (uint8_t)y;
            }
            do {
                ending_queue_line();
                RENDER_FRAME();
                Q1.l[0] = R1(0x59);
                W1(0x5C, R1(0x5C) - 1);
            } while (R1(0x5C));
            W1(0x5C, 2);
            for (;;) {                                   /* fade in, one step every 8 frames */
                if (!(R1(Z_FRAME) & 7)) {
                    W1(PALSH + 1, b6(A_FADE + R1(0x5C)));
                    queue_bg_palette();
                    W1(0x5C, R1(0x5C) - 1);
                    if (R1(0x5C) & 0x80) break;
                }
                RENDER_FRAME();
            }
            do RENDER_FRAME(); while (R1(0xBE) != 8);
            W1(0xBE, 0); W1(0xBD, 0); W1(0x5C, 0);
            for (;;) {                                   /* fade out */
                if (!(R1(Z_FRAME) & 7)) {
                    W1(0x5C, R1(0x5C) + 1);
                    W1(PALSH + 1, b6(A_FADE + R1(0x5C)));
                    queue_bg_palette();
                    if (R1(0x5C) == 3) break;
                }
                RENDER_FRAME();
            }
            W1(0x5C, 5); W1(VRAMBUF, 0x22); W1(VRAMBUF + 1, 0x42);
            do {                                         /* wipe 5 rows with tile $04 */
                W1(Z_VRAMN, 0x1C);
                for (int x = 0x1C; x; --x) W1(0x381 + x, 0x04);
                RENDER_FRAME();
                {
                    unsigned v = R1(VRAMBUF + 1) + 0x40;
                    W1(VRAMBUF + 1, v); W1(VRAMBUF, R1(VRAMBUF) + (v >> 8));
                }
                W1(0x5C, R1(0x5C) - 1);
            } while (R1(0x5C));
            W1(Z_SEQF, R1(Z_SEQF) - 1);
        } while (R1(Z_SEQF));
        /* ending_walk_home */
        Q1.l[1] = R1(0x59);
        W1(E_Y, 0x04);
        W1(E_ANIM, 0x14); W1(E_FLAGS, 0x41);             /* teleport_descent C4E0 */
        W1(0x59, f7(F_LAND_Y + STAGE + R1(0xAB)));
        do {
            W1(E_FRAME, 0);
            W1(E_Y, R1(E_Y) + 0x10);
            render_entities();
            M1_YIELD();
            after_frame();
        } while (R1(E_Y) != R1(0x59));
        W1(E_YV, 0);
        W1(0x59, Q1.l[1]);
        W1(0xBF, R1(0xBF) + 1);
        do RENDER_FRAME(); while (R1(E_FRAME));
        W1(E_FLAGS, 0); W1(E_ANIM, 0x06);
        W1(PALSH + 1, 0x21);
        queue_bg_palette();
        W1(Z_SEQF, 0xFE);
        for (;;) {                                       /* ending_walk_loop */
            {
                unsigned c = Q1.c;
                for (int x = 4; x; --x) {                /* the clouds drift right (ADC without CLC) */
                    unsigned s = R1(E_XSUB + x) + 0xB0 + c;
                    W1(E_XSUB + x, s);
                    unsigned p = R1(E_X + x) + (s >> 8);
                    W1(E_X + x, p);
                    c = p >> 8;
                }
            }
            if (R1(0x605) != 0xF8)
                for (int x = 5; x < 8; ++x) {            /* ending_rank_drift */
                    if (R1(E_Y + x) == 0xF8) continue;
                    unsigned s = (R1(E_X + x) << 8 | R1(E_XSUB + x)) - 0xB0;
                    W1(E_XSUB + x, s); W1(E_X + x, s >> 8);
                    unsigned y = (R1(E_Y + x) << 8 | R1(E_YSUB + x)) + 0x0E;
                    W1(E_YSUB + x, y); W1(E_Y + x, y >> 8);
                    if (R1(E_Y + x) >= 0x58) W1(E_Y + x, 0xF8);
                }
            {                                            /* ending_cast_check */
                unsigned x = R1(0x8B);
                uint8_t e = b6(A_CAST + x), th = (e & 0x0F) | 0x10, tl = e & 0xF0;
                unsigned d = (unsigned)R1(Z_CAMX) - tl;
                unsigned s = (unsigned)R1(Z_CAMS) - th - (d >> 8 & 1);
                if ((s >> 8 & 1) || (!(s & 0xFF) && !(d & 0xFF))) {
                    uint8_t v = b6(A_CAST + ++x);
                    if (v < 0xFC) {                      /* a palette row into the shadow */
                        uint8_t cnt = v, y = b6(A_CAST + ++x);
                        ++x;
                        do { W1(PALSH + y, b6(A_CAST + x)); ++x; ++y; } while (--cnt);
                        W1(0x3E0, b6(A_CAST + x)); ++x;
                        W1(0x8B, x);
                        queue_bg_palette();
                        W1(Z_PDEST, 0x20);
                    } else {                             /* ending_cast_spawn */
                        W1(0x8B, ++x);
                        if (v == 0xFE || v == 0xFD) {
                            int sl = v == 0xFE ? 0x10 : 0x11;
                            W1(E_ANIM + sl, v == 0xFE ? 0x8F : 0x90);
                            W1(E_X + sl, R1(Z_CAMX)); W1(E_Y + sl, 0x64); W1(E_FLAGS + sl, 0x40);
                            W1(E_FRAME + sl, 0); W1(E_CTRL + sl, 0); W1(E_TIMER + sl, 0);
                        } else if (v == 0xFF) {
                            uint8_t y = 0x8C;
                            W1(Z_T0C, 0x10);
                            for (int s2 = 5; s2 < 8; ++s2, ++y) {
                                W1(E_ANIM + s2, y); W1(E_X + s2, 0x80); W1(E_Y + s2, R1(Z_T0C));
                                W1(Z_T0C, R1(Z_T0C) + 0x10);
                                W1(E_FLAGS + s2, 0); W1(E_YSUB + s2, 0); W1(E_XSUB + s2, 0);
                            }
                        } else { W1(0x93, 0x0E); W1(0xC0, 3); }
                    }
                }
            }
            if (R1(0xC0)) {                              /* ending_chr_stream: one tile set per pass */
                W1(Z_GEN_HI, R1(0x93));
                chr_stream_tile();
                if (!R1(0x92)) { W1(0x93, R1(0x93) + 2); W1(0xC0, R1(0xC0) - 1); }
            }
            W1(0x2F, 0); W1(E_XV, 0); W1(E_XVSUB, 0xB0);  /* ending_walk_step */
            RUN_FRAME();
            if (!R1(Z_CAMX)) {
                Q1.c = 1;                                /* CMP #$14 / CMP: equal or above */
                if (R1(Z_CAMS) == 0x14) break;
                continue;
            }
            Q1.c = R1(Z_CAMX) >= R1(Z_SEQF);
            if (R1(Z_CAMX) == R1(Z_SEQF)) {             /* ending_text_marker */
                W1(Z_SEQF, R1(Z_SEQF) - 2);
                if (R1(Z_CAMX) == 0xFC) W1(Z_SEQF, 0xFE);
                unsigned y = R1(0x59), p = R1(0x5A) | R1(0x5B) << 8;
                if (m1_b(6, p + y) == 0xFF) {
                    if (++y == 0x100) { y = 0; W1(0x5B, R1(0x5B) + 1); }
                    W1(0x59, y);
                } else { Q1.l[0] = (uint8_t)y; ending_queue_line(); }
                Q1.c = 1;
            }
        }
        W1(E_ANIM, 0x91); W1(E_YV, 0x04); W1(E_YVSUB, 0xDF); W1(E_FRAME, 0);   /* ending_final_leap */
        for (;;) {
            {
                unsigned y = (R1(E_Y) << 8 | R1(E_YSUB)) - (R1(E_YV) << 8 | R1(E_YVSUB));
                W1(E_YSUB, y); W1(E_Y, y >> 8);
                unsigned v = (R1(E_YV) << 8 | R1(E_YVSUB)) - 0x40;
                W1(E_YVSUB, v); W1(E_YV, v >> 8);
            }
            if (R1(E_YV) & 0x80) break;
            RENDER_FRAME();
        }
        W1(0x6B1, R1(0x6B1) + 1);                        /* ending_closing_card */
        W1(0x59, 2);
        Q1.l[2] = 0;                                     /* X */
        do {
            W1(0x5B, b6(A_CARD + Q1.l[2]));
            W1(VRAMBUF, b6(A_CARD + Q1.l[2] + 1));
            W1(VRAMBUF + 1, b6(A_CARD + Q1.l[2] + 2));
            Q1.l[2] += 3;
            do {
                W1(0x382, b6(A_CARD + Q1.l[2]));
                W1(Z_VRAMN, R1(Z_VRAMN) + 1);
                Q1.l[2]++;
                W1(0x5A, Q1.l[2]);
                do RENDER_FRAME(); while (R1(Z_FRAME) & 7);
                W1(VRAMBUF + 1, R1(VRAMBUF + 1) + 1);
                Q1.l[2] = R1(0x5A);
                W1(0x5B, R1(0x5B) - 1);
            } while (R1(0x5B));
            W1(0x59, R1(0x59) - 1);
        } while (R1(0x59));
        do RENDER_FRAME(); while (!(R1(Z_PAD) & 0x08));  /* wait for START */
        W1(0xBF, 0); W1(0xBB, 1);
        Q1.fin = 1;                                      /* tally_exit_to_stage_select */
        return;
    default:
        return;
    }
}
