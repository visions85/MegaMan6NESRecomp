/* MM4's ending: bank $1B entry 2 ($8003, mm4/src/bank1B.asm), transcribed against the Q4 model of
 * MM4's machine (mm6_scene4_int.h). Five parts: the launch from the castle, the credits flight
 * (teletype credits over a scrolling sky with MM4's IRQ split at line $60), the sunrise, the boss
 * recap (eight screens, name plates teletyped), the staff crawl and the "PRESENTED BY" finale with
 * fireworks. MM4's finale loops forever; here START (MM6's new presses, $42) from the finale's start
 * or 600 frames after the fireworks start fades out like MM4's other exits and sets Q4.fin.
 *
 * Every byte of graphics, text, palettes and tables is read from the MM4 ROM at run time (bank $1B
 * at $8000 for the script's data, bank $20 at $A000 for the palette-anim engine, bank $29 / the
 * named banks for the recap screens). The script is a protothread on Q4.pc2 (M4_YIELD2 = MM4's
 * frame_wait); MM4's background task (L_C4D9: the bank $20 $B800 palette-anim engine) runs after
 * it in each frame, as MM4's scheduler runs task 0 then task 1. All state is MM4 RAM (Q4.ram) or
 * Q4.l2 / Q4.fw_t: nothing here is a C static. */
#include "mm6_ending4.h"
#include "mm6_scene4_int.h"
#include <string.h>

static uint8_t b1b(unsigned a) { return m4_b(0x1B, a); }   /* the ending's own bank at $8000 */
static uint8_t b20(unsigned a) { return m4_b(0x20, a); }   /* palette-anim engine at $A000 */

enum {
    PA_PROG = 0x6F0, PA_FRAME = 0x6F4, PA_DELAY = 0x6F8, /* pal_anim slots (constants.inc) */
    FADE_STATE = 0x135, GRAVITY = 0x99, OAM_BUF = 0x200,
    T_SKY_SCR = 0x8975, T_SKY_LEFT = 0x8989, T_SKY_PAL = 0x899D,     /* L_86DB tables */
    T_SUN_PAL = 0x8A8D, T_SUN_SPR = 0x8AAD, T_SWAY = 0x8AB5,
    T_CLOUD_Y = 0x8AB9, T_CLOUD_XS = 0x8ABA, T_CLOUD_ARG = 0x8ABD, T_CLOUD_HP = 0x8ABE,
    T_BOX = 0x8AC1, T_TT_ADDR = 0x8AEC, T_TT_SCRIPT = 0x8AEE,
    T_PALSETS = 0x8875, T_STAFF_OAM = 0x8BFB, T_BLANK_ROW = 0x8C27,
    T_RECAP_ROW = 0x8C4B, T_RECAP_PAL = 0x8C53, T_RECAP_SCR = 0x8C93,
    T_PLATE_SWAP = 0x8DE1, T_CAPTION1 = 0x8E14, T_CAPTION2 = 0x8E1D, T_PLATE_LO = 0x8E26, T_PLATE_HI = 0x8E2E,
    T_STAFF_FIRST = 0x955D, T_STAFF_LO = 0x9513, T_STAFF_HI = 0x9538,
    T_FW_XVS = 0x865F, T_FW_XV = 0x8665, T_FW_ARG = 0x866B, T_FW_BURST = 0x8671,
};
#define FW_HOLD 600                                      /* crossover: frames of fireworks before returning */

/* ---- fixed-bank physics (fixed_entity_physics.asm) ------------------------------------------- */
static void move_right(int x)                            /* entity_move_right_collide F22D */
{
    unsigned s = (unsigned)R4(E_XSUB + x) + R4(E_XV_S + x);
    W4(E_XSUB + x, s);
    unsigned p = (unsigned)R4(E_X + x) + R4(E_XV + x) + (s >> 8);
    W4(E_X + x, p);
    if (p >> 8) W4(E_XS + x, R4(E_XS + x) + 1);
}
static void move_left(int x)                             /* entity_move_left_collide F24B */
{
    int s = (int)R4(E_XSUB + x) - R4(E_XV_S + x);
    W4(E_XSUB + x, s);
    int p = (int)R4(E_X + x) - R4(E_XV + x) - (s < 0);
    W4(E_X + x, p);
    if (p < 0) W4(E_XS + x, R4(E_XS + x) - 1);
}
static void process_y_vel(int x)                         /* entity_process_y_vel F2A7 */
{
    int s = (int)R4(E_YSUB + x) - R4(E_YV_S + x);
    W4(E_YSUB + x, s);
    int p = (int)R4(E_Y + x) - R4(E_YV + x) - (s < 0);
    W4(E_Y + x, p);
    if (R4(E_YV + x) & 0x80) {                           /* F2B8: falling, wrap at $F0 */
        if ((uint8_t)p >= 0xF0) { W4(E_Y + x, (uint8_t)p + 0x10); W4(E_YS + x, R4(E_YS + x) + 1); }
    } else if (p < 0) {                                  /* F2D8: rising, borrow */
        W4(E_Y + x, (uint8_t)p - 0x10); W4(E_YS + x, R4(E_YS + x) - 1);
    }
    /* F2F6 gravity (the water timer $43 is for slot 0 only and 0 here) */
    if (R4(0x43) && x == 0) { W4(0x43, R4(0x43) - 1); if (R4(0x43)) return; }
    int vs = (int)R4(E_YV_S + x) - R4(GRAVITY);
    W4(E_YV_S + x, vs);
    uint8_t v = (uint8_t)(R4(E_YV + x) - (vs < 0));
    W4(E_YV + x, v);
    if ((v & 0x80) && v < 0xF9) { W4(E_YV + x, 0xF9); W4(E_YV_S + x, 0); }
}
static void stop_y(int x) { W4(E_YV_S + x, 0); W4(E_YV + x, 0xFF); }   /* entity_stop_y F324 */

/* ---- MM4's background task: the palette-anim engine (bank $20 L_B800) ------------------------ */
static void pal_prog(int x, uint8_t y)                   /* L_B829 */
{
    unsigned d = (unsigned)b20(0xBD2C + y) | (unsigned)b20(0xBD6C + y) << 8;
    W4(0x62, d); W4(0x63, d >> 8);
    uint8_t a = R4(PA_DELAY + x);
    W4(PA_DELAY + x, a + 1);
    if (a != b20(d + 1)) return;
    W4(PA_DELAY + x, 0);
    a = R4(PA_FRAME + x);
    W4(PA_FRAME + x, a + 1);
    if (a == b20(d)) W4(PA_FRAME + x, 0);
    uint8_t id = b20(d + (uint8_t)(R4(PA_FRAME + x) + 2));
    if (!id) { W4(PA_PROG + R4(0x60), 0); return; }
    unsigned rec = 0xB8C7 + id * 3u;                     /* frame record: 3 colours */
    W4(0x62, rec); W4(0x63, rec >> 8);
    unsigned row = (unsigned)R4(0x60) * 4;
    for (unsigned i = 0; i < 3; ++i) {
        uint8_t c = b20(rec + i);
        if (c & 0x80) { W4(0x610, c & 0x3F); W4(0x630, c & 0x3F); break; }   /* L_B8A5: backdrop */
        if (c < 0x40) { W4(0x601 + row + i, c); W4(0x621 + row + i, c); }
    }
    W4(0x61, R4(0x61) + 1);
    if (R4(PA_PROG + R4(0x60)) == 0x87)                   /* program $87 mirrors BG rows 2-3 to sprites */
        for (int i = 3; i >= 0; --i) { W4(0x618 + i, R4(0x608 + i)); W4(0x638 + i, R4(0x608 + i)); }
}
static void pal_anim(void)                               /* L_B800 (from L_C4D9, every frame) */
{
    if (R4(FADE_STATE)) return;
    W4(0x61, R4(Z_PAL_DIRTY) & 1);
    W4(Z_PAL_DIRTY, 0);
    for (W4(0x60, 3); !(R4(0x60) & 0x80); W4(0x60, R4(0x60) - 1)) {
        uint8_t p = R4(PA_PROG + R4(0x60));
        if (p & 0x80) pal_prog(R4(0x60), p & 0x7F);
    }
    W4(Z_PAL_DIRTY, R4(0x61));
}

/* ---- fixed-bank nametable streamers ----------------------------------------------------------- */
static void scroll_column_update(void)                   /* L_E35C: progressive redraw, $1B cursor */
{
    if (R4(Z_NT_DIRTY) | R4(Z_COL_DIRTY)) return;
    W4(0x10, 0x04);
    if (!(R4(0x2B) & 0xC0)) W4(0x10, 0x08);
    W4(0x10, R4(0x10) | 0x20);
    if (!R4(0x1B)) return;
    if (R4(0x1B) == 0x40) {                              /* L_E333: attribute flush */
        W4(0x1B, 0);
        W4(0x780, R4(0x10) | 0x03); W4(0x781, 0xC0); W4(0x782, 0x3F);
        for (int y = 0x3F; y >= 0; --y) { W4(0x783 + y, R4(0x680 + y)); W4(0x680 + y, 0); }
        W4(0x7C3, 0xFF); W4(Z_NT_DIRTY, 0xFF);
        return;
    }
    W4(0x1B, R4(0x1B) & 0x7F);
    unsigned lay = m4_layout_ptr(R4(0x1C));
    uint8_t c = R4(0x1B);
    W4(Z_ATTR_I, c);
    uint8_t hi = 0x02, a = c & 0xF8;
    for (int i = 0; i < 4; ++i) { hi = (uint8_t)(hi << 1 | a >> 7); a = (uint8_t)(a << 1); }
    uint8_t lo = (uint8_t)(a | (c & 7) << 2);
    W4(0x781, lo); W4(0x794, lo + 0x20); W4(0x7A7, lo + 0x40); W4(0x7BA, lo + 0x60);
    hi |= R4(0x10);
    W4(0x780, hi); W4(0x793, hi); W4(0x7A6, hi); W4(0x7B9, hi);
    W4(0x782, 0x0F); W4(0x795, 0x0F); W4(0x7A8, 0x0F); W4(0x7BB, 0x0F);
    do {                                                 /* L_E3DE: 4 cells */
        m4_decode_metatiles(lay);                        /* (D17F leaves the cell's attribute in $10) */
        unsigned y = m4_b(0x3F, 0xE425 + (R4(Z_ATTR_I) & 3)), x = 0;   /* $E425: buffer offset by cell */
        do {
            do { W4(0x780 + y, R4(0x6C0 + x)); ++y; ++x; } while (x & 3);
            y += 0x0F;
            W4(0x680 + R4(Z_ATTR_I), R4(0x10));
        } while (y < 0x4C);
        W4(0x1B, R4(0x1B) + 1);
        W4(Z_ATTR_I, R4(Z_ATTR_I) + 1);
    } while (R4(Z_ATTR_I) & 3);
    W4(0x7CC, 0xFF);
    if (R4(Z_ATTR_I) >= 0x39) W4(0x7A6, 0xFF);
    W4(Z_NT_DIRTY, 0xFF);
}
static void nametable_column_write(uint8_t y)            /* E286 (entry with Y = nametable offset) */
{
    W4(0x10, y);
    uint8_t c = R4(Z_ATTR_I), hi = 0x02, a = c & 0xF8;
    for (int i = 0; i < 4; ++i) { hi = (uint8_t)(hi << 1 | a >> 7); a = (uint8_t)(a << 1); }
    uint8_t lo = (uint8_t)(a | (c & 7) << 2);
    W4(0x781, lo); W4(0x788, lo + 0x20); W4(0x78F, lo + 0x40); W4(0x796, lo + 0x60);
    W4(0x79D, c | 0xC0);
    hi |= R4(0x10);
    W4(0x780, hi); W4(0x787, hi); W4(0x78E, hi); W4(0x795, hi);
    W4(0x79C, hi | 0x03);
    W4(0x782, 3); W4(0x789, 3); W4(0x790, 3); W4(0x797, 3);
    W4(0x79E, 0);
    m4_decode_metatiles(m4_layout_ptr(R4(0x1C)));        /* L_D2CE (Y = $1C), L_D17F */
    for (int x = 3; x >= 0; --x) {
        W4(0x783 + x, R4(0x6C0 + x)); W4(0x78A + x, R4(0x6C4 + x));
        W4(0x791 + x, R4(0x6C8 + x)); W4(0x798 + x, R4(0x6CC + x));
    }
    W4(0x79F, R4(0x10));
    W4(0x7A0, 0xFF);
    if ((R4(Z_ATTR_I) & 0x3F) >= 0x38)                   /* bottom block row: rows 2-3 -> the attribute */
        for (int x = 4; x >= 0; --x) W4(0x78E + x, R4(0x79C + x));
    W4(Z_NT_DIRTY, 0xFF);
}
static void stage_load_screen(uint8_t a)                 /* DA8B (bank $29 at $A000) */
{
    W4(0x50, a);
    unsigned p = (unsigned)m4_b(0x29, 0xB800 + a) | (unsigned)m4_b(0x29, 0xB860 + a) << 8;
    W4(0x52, p); W4(0x53, p >> 8);
    W4(0x51, 0); W4(0x55, 0);
    for (unsigned y = 0;;) {
        W4(0x51, R4(0x51) + 1);
        uint8_t v = m4_b(0x29, p + y);
        if (v & 0x80) return;
        W4(0x618 + y, v); W4(0x638 + y, v);
        if (++y == 8) { W4(Z_PAL_DIRTY, 0xFF); return; }
    }
}
static void scroll_update(void)                          /* scroll_update_wrap FD05 -> DABB */
{
    if (R4(Z_NT_DIRTY) | R4(Z_COL_DIRTY)) return;
    if (!R4(0x55)) {
        unsigned p = (unsigned)R4(0x52) | (unsigned)R4(0x53) << 8, y = R4(0x51);
        uint8_t bank = m4_b(0x29, p + y);
        if (bank & 0x80) return;
        W4(0x54, bank);
        W4(0x55, m4_b(0x29, p + y + 1));
        W4(0x56, 0); W4(0x58, 0);
        W4(0x57, m4_b(0x29, p + y + 2));
        W4(0x59, m4_b(0x29, p + y + 3));
        W4(0x51, y + 4);
    }
    W4(0x780, R4(0x59)); W4(0x781, R4(0x58));
    unsigned src = (unsigned)R4(0x56) | (unsigned)R4(0x57) << 8, bank = R4(0x54), y = 0;
    for (;;) {                                           /* L_DB03: 16 bytes per unit, up to 3 */
        do { unsigned a = (src + y) & 0xFFFF; W4(0x783 + y, m4_b(bank + ((a - 0x8000) >> 13), a)); ++y; } while (y & 0x0F);
        W4(0x55, R4(0x55) - 1);
        if (!R4(0x55) || y == 0x30) break;
    }
    W4(0x783 + y, 0xFF);
    src += y;
    W4(0x56, src); W4(0x57, src >> 8);
    unsigned dst = ((unsigned)R4(0x58) | (unsigned)R4(0x59) << 8) + y;
    W4(0x58, dst); W4(0x59, dst >> 8);
    W4(0x782, y - 1);
    W4(Z_NT_DIRTY, y - 1);
}

/* ---- bank $1B subroutines --------------------------------------------------------------------- */
static void copy_strip(unsigned src, int n)              /* LDY #n-1 / LDA src,Y / STA $0780,Y / DEY / BPL / STY nt dirty */
{
    for (int y = n - 1; y >= 0; --y) W4(0x780 + y, b1b(src + y));
    W4(Z_NT_DIRTY, 0xFF);
}
static void sprite_drift(void)                           /* L_86B8: the staff scene's two-speed OAM drift */
{
    for (int y = 8; y >= 0; y -= 4) W4(0x203 + y, R4(0x203 + y) + 3);
    for (int y = 0x1C; y >= 0; y -= 4) W4(0x20F + y, R4(0x20F + y) + 2);
}
static void sky_palette(void)                            /* L_86DB */
{
    uint8_t y = R4(0x55);
    if (y == 0x14 || R4(Z_SCREEN) != b1b(T_SKY_LEFT + y) || b1b(T_SKY_SCR + y) != R4(0x69)) return;
    W4(0x55, y + 1);
    unsigned o = y * 12u, x = 0;
    for (; x < 4; ++x, ++o) { W4(PAL + x, b1b(T_SKY_PAL + o)); W4(PAL_T + x, b1b(T_SKY_PAL + o)); }
    for (; x < 12; ++x, ++o) { W4(0x604 + x, b1b(T_SKY_PAL + o)); W4(0x624 + x, b1b(T_SKY_PAL + o)); }
    W4(Z_PAL_DIRTY, 0xFF);
}
static void caption_box(void) { copy_strip(T_BOX, 0x2B); }   /* L_8727 */
static void teletype(void)                               /* L_871F */
{
    if (R4(0x54)) {
        W4(0x54, R4(0x54) - 1);
        if (!R4(0x54)) caption_box();
        return;
    }
    unsigned p = (unsigned)R4(0x52) | (unsigned)R4(0x53) << 8, y = 0;
    uint8_t c = b1b(p);
    if (c == 0xFF) return;
    if (c != 0x7F && (c & 0x80)) {                       /* pause n frames, then a new cursor */
        W4(0x54, c); W4(0x50, b1b(p + 1)); W4(0x51, b1b(p + 2));
        p += 3; W4(0x52, p); W4(0x53, p >> 8);
        return;
    }
    if (c == 0x7F) {                                     /* L_875F: new cursor, then print */
        W4(0x50, b1b(p + 1)); W4(0x51, b1b(p + 2));
        p += 3; W4(0x52, p); W4(0x53, p >> 8);
    }
    W4(0x780, R4(0x50)); W4(0x781, R4(0x51)); W4(0x782, y);   /* L_8778 */
    W4(0x783, b1b(p + y));
    W4(0x784, 0xFF); W4(Z_NT_DIRTY, 0xFF);
    W4(0x51, R4(0x51) + 1);
    p += 1; W4(0x52, p); W4(0x53, p >> 8);
}
static void clouds(void)                                 /* L_87A1 */
{
    for (int x = 0; x < 4; x += 2) {
        if (!R4(E_HP + x)) {
            move_right(x);
            if (!R4(E_XS + x)) continue;
            W4(E_HP + x, 0x8D);
        }
        W4(E_HP + x, R4(E_HP + x) - 1);
        if (!R4(E_HP + x)) { W4(E_X + x, 0); W4(E_XS + x, 0); }
    }
}
static uint8_t sway(void) { return b1b(T_SWAY + ((R4(Z_TICK) >> 4) & 3)); }
static void sway_x(void) { W4(0x332, R4(0x332) + sway()); }   /* L_87C9 */
static void sway_y(void) { W4(0x37A, R4(0x37A) + sway()); }   /* L_87DD */
static void credits_columns(void)                        /* L_882C */
{
    if ((R4(0x69) & 3) != 3) return;
    uint8_t n = R4(Z_COL);
    W4(Z_ATTR_I, (uint8_t)((n & 7) << 3 | n >> 3));
    if (R4(Z_ATTR_I) < 0x18) nametable_column_write(R4(0x1C) & 1 ? 4 : 0);
    W4(Z_COL, (R4(Z_COL) - 1) & 0x3F);
    if (R4(Z_COL) == 0x3F) W4(0x1C, R4(0x1C) - 1);
}
static void palette_set(uint8_t y)                       /* L_8866 */
{
    for (unsigned x = 0; x < 0x20; ++x) W4(PAL_T + x, b1b(T_PALSETS + y + x));
}
static void camera_reset(void)                           /* L_87FB's tail */
{
    W4(Z_CAMS, 0); W4(Z_CAMX, 0); W4(Z_CAMH, 0); W4(Z_SY, 0); W4(0x130, 0); W4(0x131, 0); W4(0x132, 0);
}
static int finale_exit(void) { return (Q4.pad & 0x10) || Q4.fw_t >= FW_HOLD; }

/* the CHR copy's lost frames: m4_visual_lag (mm6_scene4.c) */
#define visual_lag m4_visual_lag

/* ---- the script ------------------------------------------------------------------------------- */
/* L_87F7 / L_87FB: visual set x, then 32 columns one per frame (nametable_write_setup), camera reset */
#define DRAW_SCENE(x) do {                                                           \
        m4_disable_rendering(); m4_visuals(x);                                        \
        for (Q4.l2[1] = (uint8_t)visual_lag(x); Q4.l2[1]; --Q4.l2[1]) M4_YIELD2();    \
        m4_enable_rendering();                                                        \
        W4(Z_COL, 0);                                                                 \
        do { m4_nt_column(); M4_YIELD2(); W4(Z_COL, (R4(Z_COL) + 1) & 0x1F); } while (R4(Z_COL)); \
        camera_reset();                                                               \
    } while (0)
#define ETF() do { W4(Z_OAMC, 4); M4_ETICK2(); } while (0)   /* entity_tick_frame FCE3 */
#define OAMC_TICK() do { W4(Z_OAMC, 0x2C); M4_ETICK2(); } while (0)   /* LDA #$2C / STA oam_cursor / JSR FCE7 */
#define TPTR() ((unsigned)R4(0x02) | (unsigned)R4(0x03) << 8)
#define SPTR() ((unsigned)R4(0x10) | (unsigned)R4(0x11) << 8)

static void ending(void)
{
    switch (Q4.pc2) {
    case 0:
        /* $8003: the launch */
        M4_FADE_OUT2();
        W4(Z_OAMC, 4); m4_oam_clear(); m4_entity_clear_all();
        M4_YIELD2();
        W4(Z_SCREEN, 0);
        W4(Z_STAGE, 0x14); DRAW_SCENE(0x4B);             /* L_87F7 */
        palette_set(0x00);
        m4_set_sub(1, 0x12);
        W4(0x301, 0x60); W4(0x529, 0x90); W4(0x349, 0); W4(0x391, 0); W4(0x379, 0x6F); W4(0x331, 0xC8);
        ETF();
        W4(Z_SKIP, 0); W4(Z_TICK, 0);
        M4_FADE_IN2();
        do { ETF(); W4(0x571, 0); } while (R4(Z_TICK) != 0xB4);   /* L_8050 */
        m4_init_pos(1, 2, 0x27);                         /* L_8061 */
        W4(0x302, 0x60); W4(0x37A, 0x60);
        W4(Z_TICK, 0);
        for (;;) {                                       /* L_8076: rise to $20 */
            if (!(R4(Z_TICK) & 3)) { sway_x(); W4(0x37A, R4(0x37A) - 1); if (R4(0x37A) == 0x20) break; }
            ETF();
        }
        for (;;) {                                       /* L_808F: drift left to $88 */
            if (!(R4(Z_TICK) & 3)) { sway_y(); W4(0x332, R4(0x332) - 1); if (R4(0x332) == 0x88) break; }
            ETF();
        }
        for (;;) {                                       /* L_80A8: float off the top */
            if (!(R4(Z_TICK) & 3)) { sway_x(); W4(0x37A, R4(0x37A) - 1); if (R4(0x37A) == 0xF8) break; }
            ETF();
        }
        m4_set_sub(1, 0x13);                             /* L_80C1 */
        W4(Z_TICK, 0);
        do { ETF(); if (!(R4(Z_TICK) & 0x1F)) m4_snd(0x28); } while (R4(Z_TICK));
        m4_init_pos(1, 0, 0x28);
        W4(E_Y, 0x60); W4(E_TYPE, 0x60);
        for (;;) {                                       /* L_80EF: launch, 2 px per frame */
            W4(E_Y, R4(E_Y) - 2);
            if (R4(E_Y) == 0xF8) break;
            ETF();
        }
        m4_set_sub(1, 0x14);                             /* L_8102 */
        do ETF(); while (R4(E_PHASE + 1) != 0x3B);
        m4_snd(0x37);
        m4_set_sub(1, 0x15);
        W4(Z_TICK, 0);
        do ETF(); while (R4(Z_TICK));
        W4(Z_SKIP, 0);
        M4_FADE_OUT2();

        /* the credits flight */
        W4(Z_OAMC, 4); m4_oam_clear(); m4_entity_clear_all();
        M4_YIELD2();
        W4(Z_SCREEN, 0x0C);
        W4(Z_STAGE, 0x14); DRAW_SCENE(0x4C);
        palette_set(0x20);
        m4_set_sub(1, 0x25);
        W4(0x301, 0x60); W4(0x529, 0x90); W4(0x349, 0); W4(0x391, 0); W4(0x379, 0); W4(0x331, 0x80);
        stop_y(1);
        for (int y = 0; y < 4; y += 2) {                 /* L_8172: two clouds, slots 0 and 2 */
            m4_init_pos(1, y, b1b(T_CLOUD_ARG + y));
            W4(E_FLAGS + y, 0x98);
            W4(E_HP + y, b1b(T_CLOUD_HP + y));
            W4(E_TYPE + y, 0x60);
            W4(E_Y + y, b1b(T_CLOUD_Y + y));
            W4(E_XS + y, b1b(T_CLOUD_XS + y));
            W4(E_X + y, 0); W4(E_XV_S + y, 0); W4(E_XV + y, 8);
        }
        W4(0x1C, 0x0B); W4(0x1B, 0x80); W4(0x2B, 0x80);
        Q4.mir = 0;                                      /* MMC3_MIRRORING = 0: vertical */
        do { scroll_column_update(); M4_YIELD2(); } while (R4(0x1B));   /* L_81B8 */
        W4(0x69, 0); W4(0x6A, 0);
        W4(0x1C, 0x0B); W4(Z_COL, 0x1F);
        m4_snd_param(0x0B);
        M4_FADE_IN2();
        for (;;) {                                       /* L_81D8: descend, clamp at $54 */
            W4(0x571, 0);
            process_y_vel(1);
            if (R4(0x379) > 0x54) { W4(0x379, 0x54); break; }
            ETF();
        }
        do ETF(); while (R4(E_PHASE + 1) != 4);          /* L_81F4 */
        m4_set_sub(1, 0x23);
        W4(Z_LINE, 0x60); W4(Z_MODE, 0x0A);
        W4(Z_SCREEN, 0x0B);
        W4(0x50, b1b(T_TT_ADDR)); W4(0x51, b1b(T_TT_ADDR + 1));
        W4(0x52, T_TT_SCRIPT & 0xFF); W4(0x53, T_TT_SCRIPT >> 8);
        W4(0x54, 0); W4(0x55, 0);
        while (R4(0x69) | R4(Z_SCREEN)) {                /* L_8229: the credits loop */
            if (!(R4(0x469) & 1)) {
                int borrow = R4(0x69) == 0;
                W4(0x69, R4(0x69) - 1);
                W4(0x6A, (R4(0x6A) - borrow) & 1);
                if (borrow) W4(Z_SCREEN, R4(Z_SCREEN) - 1);
                credits_columns();
                sky_palette();
            } else teletype();
            clouds();
            W4(Z_TICK, 0xFF);
            ETF();
            W4(0x469, R4(0x469) + 1);
        }

        /* sunrise */
        W4(Z_TICK, 0);
        do ETF(); while (R4(Z_TICK) != 0x3C);            /* L_826B */
        caption_box();
        for (int y = 7; y >= 0; --y) { W4(0x618 + y, b1b(T_SUN_SPR + y)); W4(0x638 + y, b1b(T_SUN_SPR + y)); }
        W4(Z_PAL_DIRTY, 0xFF);
        m4_init_pos(1, 0, 0x21);
        W4(E_TYPE, 0x60); W4(E_X, 0); W4(E_Y, 0xD7);
        do { W4(E_X, R4(E_X) + 1); ETF(); } while (R4(E_X) != 0x54);   /* L_829F */
        m4_set_sub(0, 0x22);
        W4(Z_TICK, 0);
        do ETF(); while (R4(Z_TICK) != 0x3C);            /* L_82B7 */
        m4_set_sub(1, 0x24);
        W4(0x3D9, 0); W4(0x3F1, 5);
        do {                                             /* L_82D1: the arc down to $7C */
            process_y_vel(1);
            if (R4(0x379) > 0x7C) W4(0x379, 0x7C);
            ETF();
        } while (R4(0x379) != 0x7C);
        for (int y = 0x1F; y >= 0; --y) { W4(PAL + y, b1b(T_SUN_PAL + y)); W4(PAL_T + y, b1b(T_SUN_PAL + y)); }
        W4(Z_PAL_DIRTY, 0xFF);
        W4(Z_SKIP, 0);
        m4_snd_param(0xF6);
        M4_WAIT2(0);
        M4_FADE_OUT2();
        W4(Z_MODE, 0);
        M4_YIELD2();
        W4(Z_OAMC, 4); m4_oam_clear(); m4_entity_clear_all();
        M4_YIELD2();

        /* the boss recap */
        W4(Z_STAGE, 0x10);
        W4(Z_SCREEN, 2);
        DRAW_SCENE(0x10);                                /* L_87FB with X = $10 */
        palette_set(0x40);
        W4(E_TYPE, 0x81);
        m4_set_sub(0, 0x44);
        W4(E_FLAGS, 0x90);
        W4(Z_STAGE, 0); W4(E_XS, 0); W4(E_YS, 0); W4(E_Y, 0x74); W4(E_X, 0x50);
        copy_strip(T_CAPTION1, 9);
        M4_FADE_IN2();
        m4_snd_param(0x13);
        for (int x = 1, y = 0x92; x < 4; ++x, ++y) { W4(PA_PROG + x, y); W4(PA_FRAME + x, 0); W4(PA_DELAY + x, 0); }
        M4_WAIT2(0x96);
        copy_strip(T_CAPTION2, 9);
        M4_YIELD2();
        for (;;) {                                       /* L_8394: the recap loop */
            W4(Z_SKIP, R4(Z_SKIP) + 1);
            stage_load_screen(b1b(T_RECAP_SCR + R4(Z_STAGE)));
            W4(Z_PAL_DIRTY, 0);
            W4(Z_SKIP, R4(Z_SKIP) - 1);
            W4(Z_TICK, 0x78);
            do { scroll_update(); M4_YIELD2(); W4(Z_TICK, R4(Z_TICK) - 1); } while (R4(Z_TICK));   /* L_83A8 */
            W4(E_FLAGS, R4(E_FLAGS) & 0xFB);
            ETF();
            W4(Z_SKIP, 0);
            W4(0x0F, 0x30);
            for (;;) {                                   /* L_83C5: fade the figure's colours in */
                for (unsigned x = 0, y = R4(Z_STAGE) * 8u; x < 8; ++x, ++y) {
                    int a = (int)b1b(T_RECAP_ROW + x) - R4(0x0F);
                    W4(0x610 + x, a < 0 ? 0x0F : a); W4(0x630 + x, a < 0 ? 0x0F : a);
                    a = (int)b1b(T_RECAP_PAL + y) - R4(0x0F);
                    W4(0x618 + x, a < 0 ? 0x0F : a); W4(0x638 + x, a < 0 ? 0x0F : a);
                }
                W4(Z_PAL_DIRTY, 0xFF);
                M4_WAIT2(0x0A);
                if (R4(0x0F) < 0x10) { W4(0x0F, R4(0x0F) - 0x10); break; }
                W4(0x0F, R4(0x0F) - 0x10);
            }
            do ETF(); while (R4(E_PHASE) != 5);          /* L_8405 */
            W4(Z_SKIP, 0);
            /* L_8678: the name plate, one character per frame */
            W4(0x02, b1b(T_PLATE_LO + R4(Z_STAGE))); W4(0x03, b1b(T_PLATE_HI + R4(Z_STAGE)));
            Q4.l2[0] = 0;                                /* Y */
            while (!(b1b(TPTR() + Q4.l2[0]) & 0x80)) {
                W4(0x780, b1b(TPTR() + Q4.l2[0])); Q4.l2[0]++;
                W4(0x781, b1b(TPTR() + Q4.l2[0])); W4(0x782, 0); Q4.l2[0]++;
                W4(0x04, b1b(TPTR() + Q4.l2[0])); Q4.l2[0]++;
                do {                                     /* L_869E */
                    W4(0x783, b1b(TPTR() + Q4.l2[0]));
                    W4(0x784, 0xFF); W4(Z_NT_DIRTY, 0xFF);
                    M4_YIELD2();
                    Q4.l2[0]++;
                    W4(0x781, R4(0x781) + 1);
                    W4(0x04, R4(0x04) - 1);
                } while (!(R4(0x04) & 0x80));
            }
            M4_WAIT2(0xF0);
            W4(Z_STAGE, R4(Z_STAGE) + 1);
            if (R4(Z_STAGE) == 8) break;
            copy_strip(T_PLATE_SWAP, 0x33);
            W4(0x0F, 0x10);
            do {                                         /* L_8434: fade the figure out */
                for (int y = 0x0F; y >= 0; --y) { int a = (int)R4(0x630 + y) - R4(0x0F); W4(0x610 + y, a < 0 ? 0x0F : a); }
                W4(Z_PAL_DIRTY, 0xFF);
                M4_WAIT2(0x0A);
                W4(0x0F, R4(0x0F) + 0x10);
            } while (R4(0x0F) != 0x50);
            for (int y = 2; y >= 0; --y) W4(PA_PROG + 1 + y, R4(PA_PROG + 1 + y) + 3);
            W4(E_FLAGS, R4(E_FLAGS) | 0x04);
            W4(E_SUB, R4(E_SUB) + 1);
            W4(E_PHASE, 0); W4(E_V3, 0);
            ETF();
            W4(Z_SKIP, 0);
        }

        /* L_8483: the staff crawl */
        W4(Z_SKIP, 0);
        W4(PA_PROG + 1, 0); W4(PA_PROG + 2, 0); W4(PA_PROG + 3, 0);
        M4_FADE_OUT2();
        W4(Z_OAMC, 4); m4_oam_clear(); m4_entity_clear_all();
        W4(Z_SCREEN, 0x0D);
        W4(Z_STAGE, 0x14); DRAW_SCENE(0x4D);
        palette_set(0x60);
        for (int y = 0x2B; y >= 0; --y) W4(OAM_BUF + y, b1b(T_STAFF_OAM + y));
        M4_YIELD2();
        M4_FADE_IN2();
        W4(0x10, T_STAFF_FIRST & 0xFF); W4(0x11, T_STAFF_FIRST >> 8);
        W4(0x12, 1); W4(0x13, 0);
        W4(Z_TICK, 0);
        for (;;) {                                       /* L_84D0 */
            if (!(R4(Z_TICK) & 1)) {
                if (R4(0x12) == 0x24 && R4(Z_SY) == 0x90) { m4_snd_param(0xF6); break; }
                W4(Z_SY, R4(Z_SY) + 1);
                if (R4(Z_SY) == 0xF0) W4(Z_SY, 0);
                if (!(R4(Z_SY) & 7)) {                   /* a new tile row */
                    W4(0x13, R4(0x13) + 1);
                    if (R4(0x13) == 0x1E) W4(0x13, 0);
                    for (int x = 0x23; x >= 0; --x) W4(0x780 + x, b1b(T_BLANK_ROW + x));
                    if (R4(0x13) == b1b(SPTR())) {       /* this line starts here: copy its text */
                        unsigned x = b1b(SPTR() + 1), y = 2;
                        for (uint8_t c; !((c = b1b(SPTR() + y)) & 0x80); ++x, y = (y + 1) & 0xFF) W4(0x783 + x, c);
                        uint8_t i = R4(0x12);
                        W4(0x10, b1b(T_STAFF_LO + i)); W4(0x11, b1b(T_STAFF_HI + i));
                        W4(0x12, i + 1);
                    }
                    unsigned row = (unsigned)R4(0x13) << 5;   /* L_853C */
                    W4(0x00, row); W4(0x01, row >> 8);
                    W4(0x781, R4(0x781) | (uint8_t)row);
                    W4(0x780, 0x20 | (row >> 8));
                    W4(Z_NT_DIRTY, 0xFF);
                }
            }
            sprite_drift();                              /* L_856B */
            M4_YIELD2();
            W4(Z_TICK, R4(Z_TICK) + 1);
        }

        /* L_8576: the finale */
        m4_set_sub(0, 0x5A);
        W4(E_FLAGS, 0x90); W4(E_TYPE, 0x80); W4(E_XS, 0); W4(E_YS, 0); W4(E_X, 0xFC); W4(E_Y, 0x88);
        while (R4(E_X) != 0xB0) {                        /* L_8599: walk in */
            W4(E_X, R4(E_X) - 1);
            sprite_drift();
            OAMC_TICK();
            if (Q4.pad & 0x10) goto out;
        }
        W4(E_V5, 6);                                     /* L_85B0 */
        W4(E_HP, 1);
        Q4.fw_t = 1;
        for (;;) {
            if (R4(E_V5)) {                              /* L_85BA */
                W4(E_HP, R4(E_HP) - 1);
                if (!R4(E_HP)) { W4(E_HP, 0x28); m4_set_sub(0, 0x59); }
                if (R4(E_SUB) == 0x59 && R4(E_PHASE) == 4) {   /* L_85CB: fire one */
                    W4(E_PHASE, R4(E_PHASE) + 1);
                    uint8_t y = R4(E_V5);
                    m4_init_pos(0, y, b1b(T_FW_ARG + y));
                    W4(E_YV_S + y, 0xE5); W4(E_YV + y, 0x04);
                    W4(E_XV_S + y, b1b(T_FW_XVS + y)); W4(E_XV + y, b1b(T_FW_XV + y));
                    W4(E_HP + y, b1b(T_FW_BURST + y));
                    W4(E_TYPE + y, 0x60);
                    W4(E_V5, y - 1);
                    if (!R4(E_V5)) m4_snd_param(0xF0);
                }
            }
            {                                            /* L_8612: the newest firework */
                int x = R4(E_V5) + 1;
                process_y_vel(x);
                if ((R4(E_YV + x) & 0x80) && R4(E_Y + x) > 0x70) {
                    W4(E_Y + x, 0x70); W4(E_X + x, R4(E_HP + x));
                    m4_snd(0x23);
                } else move_left(x);
            }
            if (R4(E_SUB) == 0x59 && R4(E_PHASE) == 7) m4_set_sub(0, 0x58);   /* L_8639 */
            sprite_drift();                              /* L_864E */
            OAMC_TICK();
            if (Q4.fw_t < 0xFFFF) Q4.fw_t++;
            if (finale_exit()) break;
        }
    out:
        /* crossover: return like MM4's other exits */
        W4(Z_SKIP, 0);
        M4_FADE_OUT2();
        Q4.fin = 1;
        Q4.pc2 = 0xFFFF;
        return;
    default:
        return;
    }
}
enum { ENDING_YIELDS = __COUNTER__ };

void m4_ending_start(void)
{
    Q4.pc2 = 0;
    memset(Q4.l2, 0, sizeof Q4.l2);
    Q4.fw_t = 0;
}
unsigned m4_ending_yields(void) { return ENDING_YIELDS; }
void m4_ending_step(void)
{
    if (Q4.fin) return;
    ending();
    if (!Q4.fin) pal_anim();                             /* L_C4D9: task 1 after task 0 */
}
