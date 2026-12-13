/* MM3's ending (bank $0C $8000, bank0C_ending.asm; research MM3_ENDGAME_STAGES.md section 5.9),
 * transcribed onto mm6_scene3.c's model of MM3 (mm6_scene3_int.h) and played in MM6's castle-map
 * screen: the EPILOGUE card, the cliff dialogue (bank $0E strings $0B-$0D), the robot number list
 * (bank $0D sections and portraits), Mega Man's pose and the wipe, the credits fly-by, the staff
 * roll call (bank $01 portrait palettes, bank $0E strings 0-7). Where MM3 then jumps to its password
 * handler (bank $0F, the final screen and back to the title) the crossover goes back to its stage
 * select on the MM3 page (mm6_scene3_on_select), as mm6_ending2 does for MM2.
 * Every asset is read from the MM3 ROM at run time; the addresses are MM3 labels (bank $0C unless
 * named). */
#include "mm6_ending3.h"
#include "mm6_scene3_int.h"

enum {
    E_CHR_CLIFF   = 0x8626,     /* ending_scene_chr_bank_table, 6 */
    E_CHR_RESULTS = 0x862C,     /* results_screen_chr_bank_table, 6 */
    E_CHR_STAFF   = 0x8632,     /* password_screen_chr_bank_table, 6 */
    E_CHR_FINAL   = 0x8638,     /* continue_screen_chr_bank_table, 6 */
    E_PAL_CLIFF   = 0x863E,     /* ending_scene_palette_table, 32 */
    E_PAL_RESULTS = 0x865E,     /* results_screen_palette_table, 16 */
    E_PAL_STAFF   = 0x866E,     /* password_screen_palette_table, 16 */
    E_PAL_FINAL   = 0x867E,     /* final_dimmed_palette_table, 32 */
    E_DECO        = 0x869E,     /* ending_scene_deco_oam_table, 8 */
    E_FLY_ANIM    = 0x86A6,     /* credits_flyby_anim_id_table, 2 */
    E_FLY_Y       = 0x86A8,     /* credits_flyby_y_pos_table, 2 */
    E_FLY_X       = 0x86AA,     /* credits_flyby_x_pos_table, 2 */
    E_FLY_OSC     = 0x86AC,     /* credits_flyby_y_oscillation_table, 4 */
    E_FLY_PAL     = 0x86B0,     /* credits_flyby_palette_table, 8 */
    E_RC_ANIM     = 0x86B8,     /* weapon_showcase_portrait_anim_id_table, 8 */
    E_RC_PARAM    = 0x86C0,     /* weapon_showcase_portrait_param_table, 8 */
    E_RC_STATE    = 0x86C8,     /* weapon_showcase_target_anim_state_table, 8 */
    E_ENT_ANIM    = 0x86D0,     /* ending_scene_entity_anim_table, 2 */
    E_ENT_X       = 0x86D2,     /* ending_scene_entity_x_table, 2 */
    E_ENT_Y       = 0x86D4,     /* ending_scene_entity_y_table, 2 */
    E_CYCLE       = 0x86D6,     /* ending_palette_cycle_and_ppu_write_data, 6 x 3 */
    E_BUF_LO      = 0x8903,     /* ppu_write_source_pointer_lo_table, 21 */
    E_BUF_HI      = 0x8918,     /* ppu_write_source_pointer_hi_table, 21 */
};
enum { D_PORTRAIT_LO = 0xA04D, D_PORTRAIT_HI = 0xA056, D_PORTRAIT_PAL = 0xA360 };   /* bank $0D */
enum { B1_CHR_LO = 0xA200, B1_CHR_HI = 0xA201, B1_PAL = 0xA030 };                  /* bank $01 */

static uint8_t b0C(unsigned a) { return m3_b(0x0C, a); }

/* load_ppu_write_buffer: buffer x (data in bank $0C below $A000, else the $A000 bank $F5) */
void m3_load_ppu_buffer(uint8_t x)
{
    unsigned p = (unsigned)b0C(E_BUF_LO + x) | (unsigned)b0C(E_BUF_HI + x) << 8;
    unsigned bank = p < 0xA000 ? 0x0C : R3(0xF5);
    unsigned y = 0;
    for (;;) {
        uint8_t a = (uint8_t)(m3_b(bank, p + y) | R3(0x10));
        W3(0x780 + y, a);
        if (a & 0x80) break;
        ++y; W3(0x780 + y, m3_b(bank, p + y));
        ++y; uint8_t n = m3_b(bank, p + y); W3(0x780 + y, n);
        ++y;
        for (int c = n; c >= 0; --c, ++y) W3(0x780 + y, m3_b(bank, p + y));
    }
    W3(0x19, R3(0x780 + y));
}

/* queue_metatile_update (fixed $EEAB): metatile $28 of screen Y into the PPU queue */
static void queue_metatile(uint8_t page)
{
    uint8_t c = R3(0x28);
    W3(0x781, (c & 7) << 2);
    unsigned hi = 0x02, r = c & 0xF8;
    for (int i = 0; i < 4; ++i) { r <<= 1; hi = (hi << 1) | ((r >> 8) & 1); r &= 0xFF; }
    uint8_t lo = (uint8_t)(r | R3(0x781));
    W3(0x781, lo); W3(0x788, lo + 0x20); W3(0x78F, lo + 0x40); W3(0x796, lo + 0x60);
    W3(0x79D, c | 0xC0);
    uint8_t h = (uint8_t)(hi | R3(0x10));
    W3(0x780, h); W3(0x787, h); W3(0x78E, h); W3(0x795, h);
    W3(0x79C, h | 0x03);
    W3(0x782, 3); W3(0x789, 3); W3(0x790, 3); W3(0x797, 3);
    W3(0x79E, 0);
    /* proto_man_flag ($68) is 0 here: the normal lookup */
    m3_metatile_ptr(page);
    m3_metatile_to_chr();
    for (int x = 3; x >= 0; --x) {
        W3(0x783 + x, R3(0x6C0 + x)); W3(0x78A + x, R3(0x6C4 + x));
        W3(0x791 + x, R3(0x6C8 + x)); W3(0x798 + x, R3(0x6CC + x));
    }
    W3(0x79F, R3(0x10));
    W3(0x7A0, 0xFF);
    if ((R3(0x28) & 0x3F) >= 0x38) for (int x = 4; x >= 0; --x) W3(0x78E + x, R3(0x79C + x));
    W3(0x19, 0xFF);
}

static void scroll_column_update(void)
{
    uint8_t o = R3(0x28);
    uint8_t s = (uint8_t)(((o >> 3) & 7) | ((o << 3) & 0x38));
    W3(0x28, s);
    if (s < 0x10) {
        W3(0x10, ((R3(0x29) ^ 1) << 2) & 4);
        queue_metatile(R3(0x29));
    }
    W3(0x28, o - 1);
    if (R3(0x28) & 0x80) { W3(0x28, 0x3F); W3(0x29, R3(0x29) + 1); }
}

static void portrait_draw(void)                          /* bank $0D ending_portrait_draw */
{
    uint8_t i = R3(0x540);
    unsigned p = (unsigned)m3_b(0x0D, D_PORTRAIT_LO + i) | (unsigned)m3_b(0x0D, D_PORTRAIT_HI + i) << 8;
    unsigned y = 0;
    for (;;) {
        uint8_t a = m3_b(0x0D, p + y);
        if (a == 0xFF) break;
        W3(0x200 + y, a); W3(0x201 + y, m3_b(0x0D, p + y + 1));
        W3(0x202 + y, m3_b(0x0D, p + y + 2)); W3(0x203 + y, m3_b(0x0D, p + y + 3));
        y = (y + 4) & 0xFF;
        if (!y) break;
    }
    W3(0x97, y); W3(0x560, y);
    for (int x = 0; x < 8; ++x) W3(0x618 + x, m3_b(0x0D, D_PORTRAIT_PAL + i * 8u + x));
    W3(0x18, 8);
    W3(0x540, i + 1);
}

static void set_room_chr_and_palette(uint8_t a)          /* bank $01 $A000 */
{
    W3(0xEC, m3_b(0x01, B1_CHR_LO + a * 2u));
    W3(0xED, m3_b(0x01, B1_CHR_HI + a * 2u));
    unsigned p = B1_PAL + ((a * 8u) & 0x1FF);
    for (int x = 0; x < 8; ++x) { uint8_t v = m3_b(0x01, p + x); W3(0x618 + x, v); W3(0x638 + x, v); }
    W3(0x18, 0xFF);
}

void m3_ending_start(void) { M.pc = 0; }

#define WAITN(n) for (M.l[0] = (n); M.l[0]; --M.l[0]) M3_YIELD()
#define FILL_LOOP(flags) do { W3(0x10, flags); m3_fill_nt(); M3_YIELD(); } while (R3(0x70))
#define FRAME_FULL() do { W3(0x97, 4); M3_FRAME(); } while (0)

void m3_ending_step(void)
{
    switch (M.pc) {
    case 0:
        W3(0xEE, 0);
        /* (MM3 first holds the last fight's picture 180 frames: the crossover's stage exit did) */
        M3_FADE_OUT();
        W3(0x97, 4); m3_prepare_oam(); m3_clear_entities();
        M3_YIELD();
        m3_snd_d9(0xF0);
        W3(0xB1, 0); W3(0xB2, 0); W3(0xB3, 0); W3(0x70, 0); W3(0xFD, 0); W3(0xFC, 0); W3(0xF8, 0);
        m3_fill_nametable(0x20, 0, 0);
        for (int y = 0x1F; y >= 0; --y) W3(0x620 + y, b0C(E_PAL_CLIFF + y));
        for (int y = 5; y >= 0; --y) W3(0xE8 + y, b0C(E_CHR_CLIFF + y));
        W3(0xE8, 0x66);
        W3(0x1B, 0xFF);
        M3_YIELD();
        W3(0xF5, 0x0D);
        W3(0x10, 0);
        m3_load_ppu_buffer(0x12);                        /* EPILOGUE */
        M3_YIELD();
        M3_FADE_IN();
        WAITN(0xF0);
        M3_FADE_OUT();
        W3(0x22, 0x16);
        m3_metatile_ptr(2);
        FILL_LOOP(0);
        W3(0xE8, 0x78); W3(0x1B, 0xFF);
        /* ---- the cliff scene ---- */
        for (int y = 1; y >= 0; --y) {
            W3(0x300 + y, 0x80); W3(0x580 + y, 0x90);
            W3(0x5C0 + y, b0C(E_ENT_ANIM + y)); W3(0x360 + y, b0C(E_ENT_X + y)); W3(0x3C0 + y, b0C(E_ENT_Y + y));
            W3(0x380 + y, 0); W3(0x5E0 + y, 0); W3(0x5A0 + y, 0); W3(0x3E0 + y, 0); W3(0x440 + y, 0); W3(0x460 + y, 0);
        }
        for (int y = 7; y >= 0; --y) W3(0x200 + y, b0C(E_DECO + y));
        W3(0xF8, 0x11); W3(0x5E, 0xC0);
        M3_YIELD();
        M3_FADE_IN();
        W3(0x104, 0); W3(0x520, 0); W3(0xB8, 0); W3(0x500, 0x0B);
        for (;;) {
            if (R3(0x360) == 0xD0) {
                if (R3(0x5C0) != 0x13) { m3_reset_anim(0, 0x13); W3(0x5A0, R3(0x5A0) + 1); }
                if (!R3(0x5A0)) {
                    W3(0x5E0, 0);
                    unsigned s = (unsigned)R3(0x3A0) - R3(0x440);
                    W3(0x3A0, s);
                    unsigned y = (unsigned)R3(0x3C0) - R3(0x460) - ((s >> 8) & 1);
                    W3(0x3C0, y);
                    if (y & 0x100) break;                /* past the top: the robot list */
                    s = (unsigned)R3(0x440) + 0x3F + 1;  /* (carry set by the subtraction) */
                    W3(0x440, s);
                    W3(0x460, R3(0x460) + ((s >> 8) & 1));
                }
            } else if (R3(0x520)) {                      /* inter_string_delay */
                W3(0x5E1, 0);
                W3(0x520, R3(0x520) - 1);
                if (!R3(0x520)) {
                    W3(0xB8, 0); W3(0xEE, 0);
                    W3(0xF5, 0x0E);
                    /* text_clear_rows (its two yields), then this frame's update */
                    m3_text_clear_pair(0); M3_YIELD(); m3_text_clear_pair(2); M3_YIELD();
                }
            } else if (R3(0x500) == 0x0E) {              /* walk_right_phase */
                W3(0x360, R3(0x360) + 1);
                if (R3(0x5C0) != 0x04) { m3_reset_anim(0, 0x04); W3(0x580, R3(0x580) | 0x40); }
            } else {
                W3(0xF5, 0x0E);
                if (!(R3(0x95) & 3)) {
                    if (!R3(0xB8)) {
                        if (R3(0x500) == 0x0C) m3_snd_d9(0x12);
                        m3_text_start(R3(0x500));
                    } else {
                        m3_text_tick();
                        if (R3(0xB8) == 0xFF) { W3(0x500, R3(0x500) + 1); W3(0x520, 0xB4); }
                    }
                }
            }
            if (!(R3(0x95) & 3)) {                       /* ending_scene_frame_update */
                unsigned y = R3(0x104) * 3u;
                for (int x = 5; x < 8; ++x, ++y) W3(0x600 + x, b0C(E_CYCLE + y));
                W3(0x18, 8);
                W3(0x104, R3(0x104) + 1);
                if (R3(0x104) == 6) W3(0x104, 0);
            }
            W3(0x97, 0x08);
            M3_FRAME();
        }
        /* ---- results_screen_init: the robot number list ---- */
        W3(0xEE, 0);
        M3_FADE_OUT();
        W3(0x97, 4); m3_prepare_oam(); m3_clear_entities();
        M3_YIELD();
        M.mir = 0; M.dirty_nt = 1;
        for (int y = 0x0F; y >= 0; --y) W3(0x620 + y, b0C(E_PAL_RESULTS + y));
        W3(0x630, 0x22);
        W3(0x22, 0x14);
        m3_metatile_ptr(0);
        FILL_LOOP(4);
        m3_metatile_ptr(1);
        FILL_LOOP(0);
        for (int y = 5; y >= 0; --y) W3(0xE8 + y, b0C(E_CHR_RESULTS + y));
        W3(0x1B, 0xFF);
        W3(0x3C0, 0x34); W3(0x360, 0xF8); W3(0x580, 0x80);
        m3_reset_anim(0, 0x04);
        W3(0xFD, 5); W3(0x29, 1); W3(0x6B, 1); W3(0x28, 0x1F);
        W3(0xF5, 0x0D);
        W3(0x10, 4);
        m3_load_ppu_buffer(0x00); M3_YIELD();
        m3_load_ppu_buffer(0x01); M3_YIELD();
        m3_load_ppu_buffer(0x10); M3_YIELD();
        m3_load_ppu_buffer(0x11); M3_YIELD();
        m3_load_ppu_buffer(0x06);
        W3(0xF8, 0x0F); W3(0x5E, 0x40);
        W3(0x69, 0); W3(0x6A, 0); W3(0x500, 0); W3(0x520, 0); W3(0x540, 0); W3(0x560, 0);
        M3_YIELD();
        M3_FADE_IN();
        for (;;) {
            if (R3(0x360) != 0x80) {
                if (!(R3(0x95) & 1)) W3(0x360, R3(0x360) - 1);
            } else {
                if (!(R3(0xFC) | R3(0xFD))) break;
                W3(0x69, R3(0x69) - 1);
                if (!(R3(0x95) & 1)) {
                    unsigned s = (unsigned)R3(0xFC) - 1;
                    W3(0xFC, s);
                    W3(0xFD, R3(0xFD) - ((s >> 8) & 1));
                    if ((s & 3) == 3) scroll_column_update();
                }
                if (R3(0x500)) W3(0x500, R3(0x500) - 1);
                else {
                    unsigned s = (unsigned)R3(0x6A) - 4;
                    W3(0x6A, s);
                    W3(0x6B, (R3(0x6B) - ((s >> 8) & 1)) & 1);
                    if (R3(0x6B)) {
                        if (!R3(0x6A)) {                 /* the next section */
                            W3(0x500, 0xA1);
                            W3(0xF5, 0x0D);
                            portrait_draw();
                            W3(0x520, 0);
                            W3(0x10, 4);
                            m3_load_ppu_buffer(R3(0x540) + 6);
                            W3(0x500, R3(0x500) - 1);
                        } else if (!R3(0x19) && R3(0x520) != 4) {
                            uint8_t c = R3(0x520);
                            W3(0x520, c + 1);
                            W3(0x10, 4);
                            m3_load_ppu_buffer(c + 2);
                        }
                    }
                }
            }
            if (!R3(0x500)) { W3(0x97, 4); W3(0x560, 4); }
            else W3(0x97, R3(0x560));
            M3_FRAME();
        }
        m3_reset_anim(0, 0x64);
        do { W3(0x97, R3(0x560)); M3_FRAME(); } while (!R3(0x5A0));
        W3(0x5E0, 0);
        WAITN(0x78);
        W3(0xF8, 0x10); W3(0x5E, 0x88);
        for (;;) {                                       /* screen_wipe_loop */
            W3(0x5E, R3(0x5E) + 1);
            if (R3(0x5E) == 0xE8) break;
            FRAME_FULL();
            W3(0x5E0, 0);
        }
        /* ---- credits_nametable_setup ---- */
        M.mir = 1; M.dirty_nt = 1;
        W3(0xEE, 0); W3(0xF8, 0);
        m3_metatile_ptr(6);
        FILL_LOOP(8);
        W3(0xFD, 2); W3(0xFA, 0xEF);
        for (;;) {
            W3(0x3C0, R3(0x3C0) + 1);
            W3(0xFA, R3(0xFA) - 1);
            if (R3(0xFA) == 0x70) break;
            W3(0x5E0, 0);
            FRAME_FULL();
        }
        W3(0x5C0, 0x65); W3(0x5E0, 0); W3(0x5A0, 0);
        for (int y = 1; y >= 0; --y) {
            W3(0x301 + y, 0x80); W3(0x581 + y, 0x80); W3(0x5C1 + y, b0C(E_FLY_ANIM + y));
            W3(0x5E1 + y, 0); W3(0x5A1 + y, 0); W3(0x3E1 + y, 0); W3(0x381 + y, 0); W3(0x501 + y, 0); W3(0x521 + y, 0);
            W3(0x3C1 + y, b0C(E_FLY_Y + y)); W3(0x361 + y, b0C(E_FLY_X + y));
        }
        W3(0x522, 8);
        for (int y = 7; y >= 0; --y) { W3(0x618 + y, b0C(E_FLY_PAL + y)); W3(0x638 + y, b0C(E_FLY_PAL + y)); }
        W3(0x18, 0xFF);
        for (;;) {                                       /* flyby_animation_loop */
            if (!(R3(0x95) & 1)) {
                W3(0x362, R3(0x362) - 1);
                if (R3(0x362) == 0xB8) break;
                if (b0C(E_FLY_OSC + (R3(0x502) & 3))) W3(0x3C2, R3(0x3C2) + 1);
                else W3(0x3C2, R3(0x3C2) - 1);
                W3(0x522, R3(0x522) - 1);
                if (!R3(0x522)) { W3(0x522, 8); W3(0x502, R3(0x502) + 1); }
            }
            FRAME_FULL();
        }
        WAITN(0xF0);
        /* ---- continue_screen_init: the staff roll call ---- */
        W3(0xEE, 0);
        M3_FADE_OUT();
        W3(0x97, 4); m3_prepare_oam(); m3_clear_entities();
        M3_YIELD();
        M.mir = 0; M.dirty_nt = 1;
        W3(0x300, 0);
        m3_snd_d9(0x0F);
        W3(0xF5, 0x13); W3(0x22, 0x13);
        m3_metatile_ptr(3);
        W3(0x70, 0);
        FILL_LOOP(0);
        m3_fill_nametable(0x24, 0x24, 0);
        M3_YIELD();
        for (int y = 5; y >= 0; --y) W3(0xE8 + y, b0C(E_CHR_STAFF + y));
        W3(0x1B, 0xFF);
        for (int y = 0x0F; y >= 0; --y) W3(0x620 + y, b0C(E_PAL_STAFF + y));
        W3(0x630, 0x0F);
        W3(0xFC, 0); W3(0xFD, 0); W3(0xFA, 0); W3(0x10, 0);
        m3_load_ppu_buffer(0x13);                        /* STAFF */
        M3_YIELD();
        M3_FADE_IN();
        WAITN(0xB4);
        W3(0x500, 0);
        W3(0x310, 0x80); W3(0x590, 0x80); W3(0x5A, 0x80); W3(0x3D0, 0x70); W3(0x370, 0x58);
        do {                                             /* weapon_showcase_loop */
            W3(0x10, 0); W3(0x310, 0);
            m3_load_ppu_buffer(0x14);
            M3_YIELD();
            W3(0xF5, 0x01);
            W3(0x5D0, b0C(E_RC_ANIM + R3(0x500)));
            W3(0x5F0, 0); W3(0x5B0, 0);
            set_room_chr_and_palette(b0C(E_RC_PARAM + R3(0x500)));
            W3(0x1B, 0xFF);
            W3(0x310, 0x80);
            do FRAME_FULL(); while (b0C(E_RC_STATE + R3(0x500)) != R3(0x5B0));
            W3(0xEE, 0);
            W3(0xF5, 0x0E);
            m3_text_start(R3(0x500));
            M3_YIELD();
            for (;;) {
                m3_text_tick();
                if (R3(0xB8) == 0xFF) break;
                WAITN(4);
            }
            WAITN(0xB4);
            W3(0x500, R3(0x500) + 1);
        } while (R3(0x500) != 8);
        /* final_transition_init (then MM3's password handler: the crossover's select instead) */
        for (int y = 0x1F; y >= 0; --y) W3(0x600 + y, b0C(E_PAL_FINAL + y));
        W3(0x18, 0xFF);
        for (int y = 5; y >= 0; --y) W3(0xE8 + y, b0C(E_CHR_FINAL + y));
        W3(0x1B, 0xFF);
        W3(0x97, 4); m3_prepare_oam();
        W3(0xB8, 0);
        M3_YIELD();
        M3_FADE_OUT();
        M.fin = 1;
        return;
    }
}

unsigned m3_ending_yields(void) { return __COUNTER__; }   /* savestate fingerprint (mm6_scene3.c) */
