/* MM5's ending: bank $0E at $A000 (player state $23 -> 17:L8000 -> $F6 = $0E, JMP $A000), transcribed
 * against the Q5 model of MM5's machine (mm6_scene5_int.h). Four parts: the desert (Mega Man's
 * friends and Wily's castle on its mesa, the saucer lifting off: two screens, MM5's IRQ mode 5 split
 * at line $7F), the cast roll over the starfield (the eight Robot Masters beamed in, posed and named
 * with their designers, then the staff pages), the staff crawl, and "PRESENTED BY CAPCOM" with the
 * small Mega Man walking in. MM5's last screen loops forever (A14C); here START (MM6's new presses,
 * $42) on it, or 600 frames into it, fades out as MM5's screens do and sets Q5.fin.
 *
 * Every byte of graphics, text, palettes and tables is read from the MM5 ROM at run time: the script's
 * tables in bank $0E ($A4DA-$A750), the cast's poses and palettes in bank $17 ($8C42 / $8C4A / $8DB3 /
 * $8DBB / $8DC3, the stage-select intro's), the names and staff text in bank $0F ($8000 / $8028), the
 * screens from pseudo-stage $10 / $0F, the CHR banks and entity animations. The script is a
 * protothread on Q5.pc2 (M5_YIELD2 = MM5's frame_wait); MM5's idle thread (palette animation: the
 * starfield's $05F1 = $96) runs after it in each frame. All state is MM5 RAM (Q5.ram), Q5.l2 or
 * Q5.end_t: nothing here is a C static. */
#include "mm6_ending5.h"
#include "mm6_scene5_int.h"
#include <string.h>

static uint8_t b0e(unsigned a) { return m5_b(0x0E, a); }     /* the ending's bank at $A000 */
static uint8_t b17(unsigned a) { return m5_b(0x17, a); }     /* bank $17 at $8000 ($F5 = $17) */
static uint8_t b0f(unsigned a) { return m5_b(0x0F, a); }     /* the text bank, mapped at $8000 for it */

enum {
    T_SET = 0xA4DA,                     /* A486: R0, R1, 32 colours (y 0 desert, $22 stars) */
    T_SP_TYPE = 0xA51E, T_SP_SUB = 0xA525, T_SP_X = 0xA52C, T_SP_Y = 0xA533,   /* A4A3 */
    T_DIR = 0xA53A, T_DIR_N = 0xA552,   /* A432: the saucer's directions and their frames */
    T_CAST_PAL = 0xA50E,                /* A36B: sprite palettes back after a Robot Master */
    T_TITLE = 0xA56A, T_CAPTION = 0xA573, T_STARS = 0xA57C, T_STARS2 = 0xA5C0,
    T_NAME_CLEAR = 0xA604, T_STAFF_CLEAR = 0xA646,
    T_CRAWL_ROW = 0xA6AB, T_CRAWL_PAL = 0xA6C4, T_CRAWL_BLANK = 0xA6D4, T_CRAWL_HI = 0xA6F8, T_CRAWL_LO = 0xA718,
    T_EAT_X = 0xA738, T_EAT_ADDR = 0xA73E, T_EAT_TILE = 0xA744,
    C_POSE = 0x8DB3, C_HOLD = 0x8DBB, C_FLICKER = 0x8DC3, C_SPR01 = 0x8C42, C_SPR23 = 0x8C4A,
    X_TEXT_LO = 0x8000, X_TEXT_HI = 0x8028,
};
#define END_HOLD 600                                     /* crossover: frames of the last screen before returning */

static void set_pal(uint8_t y)                           /* A486 */
{
    W5(Z_BANK0, b0e(T_SET + y)); W5(Z_BANK0 + 1, b0e(T_SET + 1 + y));
    for (int x = 0; x < 32; ++x) W5(PAL_T + x, b0e(T_SET + 2 + y + x));
}
static void spawn(int x, int y)                          /* A4A3, one slot */
{
    W5(E_TYPE + x, b0e(T_SP_TYPE + y));
    m5_set_sub(x, b0e(T_SP_SUB + y));
    W5(E_X + x, b0e(T_SP_X + y)); W5(E_Y + x, b0e(T_SP_Y + y));
    W5(E_FLAGS + x, 0); W5(E_YS + x, 0); W5(E_XS + x, 0); W5(E_STUN + x, 0);
    W5(E_T1 + x, 0); W5(E_T2 + x, 0); W5(E_V5 + x, 0); W5(E_V6 + x, 0);
}
static void stars(void)                                  /* A3A6: the starfield drifts left */
{
    for (unsigned x = 0; x != 0x44; x += 4) {
        W5(0x203 + x, R5(0x203 + x) - 1);
        if (x < 0x20) W5(0x203 + x, R5(0x203 + x) - 1);
    }
}
static void oam_from(unsigned src)                       /* OAM 0-$43 from a table */
{
    for (int y = 0x43; y >= 0; --y) W5(0x200 + y, b0e(src + (unsigned)y));
}
static void buf_from(unsigned src, int last)             /* the write buffer from a table */
{
    for (int y = last; y >= 0; --y) W5(0x780 + y, b0e(src + (unsigned)y));
}
static unsigned text(uint8_t i) { return (unsigned)b0f(X_TEXT_LO + i) | (unsigned)b0f(X_TEXT_HI + i) << 8; }

/* A3BB / A3BD: frames of stars and entities (F36F: OAM from $44); A3CA: the same with slot 0's
 * animation held; A47C: frames of entities alone (F363) */
#define STAR_FRAME() do { stars(); m5_render(0x44, 0x44); M5_YIELD2(); } while (0)
#define STAR_WAIT(n) do { W5(0x0F, (n)); do STAR_FRAME(); while (W5(0x0F, R5(0x0F) - 1), R5(0x0F)); } while (0)
#define HOLD_WAIT(n) do { W5(0x0F, (n)); do { W5(E_TIMER, 0); STAR_FRAME(); } while (W5(0x0F, R5(0x0F) - 1), R5(0x0F)); } while (0)
/* A254: a name / staff page typed, a character every 5 frames (local l2[0] = the text index Y) */
#define TYPE_TEXT(i) do {                                                             \
        W5(0x08, text(i) & 0xFF); W5(0x09, text(i) >> 8);                             \
        for (Q5.l2[0] = 0;;) {                                                        \
            unsigned p_ = (unsigned)R5(0x08) | (unsigned)R5(0x09) << 8;               \
            W5(0x780, b0f(p_ + Q5.l2[0])); W5(0x781, b0f(p_ + Q5.l2[0] + 1u));        \
            Q5.l2[0] = (uint8_t)(Q5.l2[0] + 2); W5(0x782, 0);                         \
            for (;;) {                                                                \
                p_ = (unsigned)R5(0x08) | (unsigned)R5(0x09) << 8;                    \
                W5(0x783, b0f(p_ + Q5.l2[0])); Q5.l2[0]++;                            \
                W5(0x784, 0xFF); W5(Z_NT_DIRTY, 0xFF);                                \
                W5(0x0A, Q5.l2[0]);                                                   \
                HOLD_WAIT(5);                                                         \
                W5(0x781, R5(0x781) + 1);                                             \
                Q5.l2[0] = R5(0x0A);                                                  \
                p_ = (unsigned)R5(0x08) | (unsigned)R5(0x09) << 8;                    \
                uint8_t c_ = b0f(p_ + Q5.l2[0]);                                      \
                if (c_ == 0 || c_ == 0xFF) break;                                     \
            }                                                                         \
            if (b0f(((unsigned)R5(0x08) | (unsigned)R5(0x09) << 8) + Q5.l2[0]) == 0xFF) break; \
            Q5.l2[0]++;                                                               \
        }                                                                             \
    } while (0)

void m5_ending_start(void)
{
    /* MM5 enters from Wily 4's last room: its meters are not part of the ending here ($2D-$2F off);
     * the sprite bank $ED is the buster's (01:$85F1[$50 = 0]), as F:D404 sets it */
    W5(0x2D, 0); W5(0x2E, 0); W5(0x2F, 0);
    W5(0xED, m5_b(0x01, 0x85F1));
    /* what the stage leaves that A000 keeps (measured in the MM5 recomp at A432's first frame): the
     * entity tick $9D (its low bits pace the pan and the sprite order) and slot 0's y sub-pixel (the
     * player's, the saucer's start) */
    W5(Z_TICK, 207); W5(E_YSUB, 0x80);
    W5(Z_PRG8, 0x17); W5(Z_PRGA, 0x0E);
    Q5.pc2 = 0;
    Q5.end_t = 0;
}

static void ending(void)
{
    switch (Q5.pc2) {
    case 0:
        /* ---- A000: the desert ---- */
        m5_snd_param(0xF0);
        M5_FADE_OUT2();
        m5_oam_clear(0); m5_scroll_reset(); m5_entity_clear();
        M5_YIELD2();
        m5_render_off();
        W5(Z_STAGE, 0x10); W5(Z_STAGE2, 0x10);
        W5(Z_SCREEN, 2); W5(Z_CAMS, 0); W5(0x10, 0);
        M5_DRAW_SCREEN2();
        W5(Z_SCREEN, 3); W5(0x10, 8);
        M5_DRAW_SCREEN2();
        set_pal(0);
        for (int x = 4, y = 4; x >= 0; --x, --y) spawn(x, y);   /* A49F */
        m5_render_on();
        M5_YIELD2();
        M5_FADE_IN2();
        W5(0x78, 0); W5(0x79, 0); W5(0x7A, 0x22); W5(0x7B, 0);
        W5(Z_LINE, 0x7F); W5(Z_MODE, 5);
        W5(Z_NTSEL, 2); W5(Z_SY, 0xEF);
        for (;;) {                                       /* A432: the saucer lifts off, the view pans up */
            if (!R5(E_T1)) {
                uint8_t y = R5(E_T2);
                W5(E_T2, y + 1);
                W5(E_T1, b0e(T_DIR_N + y));
                m5_set_dir(0, b0e(T_DIR + y), 0x38);
            }
            m5_move_dir_x(0);
            m5_move_dir_y(0);
            if (R5(E_YS)) break;
            W5(E_T1, R5(E_T1) - 1);
            if (R5(Z_SY) != 0xA0 && !(R5(Z_TICK) & 3)) {
                W5(Z_SY, R5(Z_SY) - 1);
                if (!(R5(Z_SY) & 3)) m5_snd(0x2B);
            }
            M5_RENDER2();
        }
        do {                                             /* A3DC: slot 1 sinks out of the picture */
            unsigned s = (unsigned)R5(E_YSUB + 1) + 0x40;
            W5(E_YSUB + 1, s);
            W5(E_Y + 1, R5(E_Y + 1) + (s >> 8));
            if (R5(E_Y + 1) == 0xF0) W5(E_TYPE + 1, 0);
            M5_RENDER2();
        } while (R5(E_TYPE + 1));
        for (W5(0x0F, 0x3C); R5(0x0F); W5(0x0F, R5(0x0F) - 1)) M5_RENDER2();   /* A47C */
        W5(Z_TICK, 0); W5(0x10, 0);                      /* A3FF: a slow fade, a step every 16 frames */
        do {
            if (!(R5(Z_TICK) & 0x0F)) {
                for (int y = 0x1F; y >= 0; --y) {
                    int v = (int)R5(PAL_T + y) - R5(0x10);
                    W5(PAL + y, v < 0 ? 0x0F : v);
                }
                W5(Z_PAL_DIRTY, 0xFF);
                W5(0x10, R5(0x10) + 0x10);
            }
            W5(Z_TICK, R5(Z_TICK) + 1);
            M5_YIELD2();
        } while (R5(0x10) != 0x50);
        M5_WAIT2(0x78);
        /* ---- A077: the starfield and the cast ---- */
        m5_oam_clear(0); m5_scroll_reset(); m5_entity_clear();
        M5_YIELD2();
        m5_render_off();
        W5(Z_STAGE, 0x10); W5(Z_STAGE2, 0x0F);
        W5(Z_SCREEN, 5); W5(Z_CAMS, 0); W5(0x10, 0);
        m5_draw_screen();                                /* DAFC: its lost frames, fitted to the MM5 recomp (one more than the maps') */
        for (Q5.l2[11] = (uint8_t)(m5_draw_lag() + 1); Q5.l2[11]; --Q5.l2[11]) M5_YIELD2();
        buf_from(T_TITLE, 8);
        W5(Z_NT_DIRTY, 0); m5_flush(0);                  /* C298 with rendering off */
        oam_from(T_STARS);
        W5(0xED, 0x49);                                  /* (bank $0E's immediate at $A0B5: the star tiles) */
        set_pal(0x22);
        m5_render_on();
        M5_YIELD2();
        m5_snd_param(0x0C);
        M5_FADE_IN2();
        W5(0x5F1, 0x96); W5(0x5F9, 0); W5(0x5F5, 0);
        STAR_WAIT(0xB4);
        buf_from(T_CAPTION, 8);
        W5(Z_NT_DIRTY, 0xFF);
        for (W5(0x6C, 0); R5(0x6C) != 8; W5(0x6C, R5(0x6C) + 1)) {   /* A2A3: the eight Robot Masters */
            spawn(0, 5);                                 /* the beam */
            do STAR_FRAME(); while (R5(E_PHASE) != 6);
            W5(Z_TICK, 0);
            m5_set_sub(0, b17(C_POSE + R5(0x6C)));
            for (int y = 2; y >= 0; --y) { W5(0x611 + y, 0x36); W5(0x615 + y, 0x36); W5(0x619 + y, 0x36); W5(0x61D + y, 0x36); }
            W5(Z_PAL_DIRTY, 0xFF);
            for (;;) {                                   /* A2D5: the silhouette flickers */
                W5(E_TIMER, 0);
                STAR_FRAME();
                uint8_t y = (R5(Z_TICK) >> 1) & 7;
                W5(E_FLAGS, (R5(E_FLAGS) & 0xFB) | b17(C_FLICKER + y));
                if (y == 7) break;
            }
            for (unsigned x = 0, y = (unsigned)R5(0x6C) * 8; x < 8; ++x, ++y) {
                W5(0x610 + x, b17(C_SPR01 + x));
                W5(0x618 + x, b17(C_SPR23 + y)); W5(0x638 + x, b17(C_SPR23 + y));
            }
            W5(Z_PAL_DIRTY, 0xFF);
            do STAR_FRAME(); while (R5(E_PHASE) != b17(C_HOLD + R5(0x6C)));
            if (R5(E_SUB) == 0x20) {                     /* Charge Man: his smoke puff first */
                m5_spawn_at(0, 1, 0x21);
                W5(E_TYPE + 1, 0x6D); W5(E_Y + 1, 0x48);
                do { W5(E_TIMER, 0); STAR_FRAME(); } while (R5(E_TYPE + 1));
            }
            HOLD_WAIT(0x3C);
            TYPE_TEXT(R5(0x6C));
            HOLD_WAIT(0xB4);
            buf_from(T_NAME_CLEAR, 0x41);
            W5(Z_NT_DIRTY, 0xFF);
            W5(E_TYPE, 0);
            STAR_FRAME();
            for (int y = 0x0F; y >= 0; --y) W5(0x610 + y, b0e(T_CAST_PAL + (unsigned)y));
            W5(Z_PAL_DIRTY, 0xFF);
        }
        for (; R5(0x6C) != 0x10; W5(0x6C, R5(0x6C) + 1)) {   /* A383: the staff pages */
            TYPE_TEXT(R5(0x6C));
            HOLD_WAIT(0xB4);
            buf_from(T_STAFF_CLEAR, 0x64);
            W5(Z_NT_DIRTY, 0xFF);
            STAR_FRAME();
        }
        /* ---- A0F1: the crawl ---- */
        M5_FADE_OUT2();
        m5_oam_clear(0);
        M5_YIELD2();
        m5_render_off();
        m5_fill_nt(0x20, 0, 0); m5_fill_nt(0x28, 0, 0);
        oam_from(T_STARS2);
        W5(0x25, 0); W5(0x5F1, 0);
        for (int y = 0x0F; y >= 0; --y) W5(PAL_T + y, b0e(T_CRAWL_PAL + (unsigned)y));
        m5_render_on();
        M5_YIELD2();
        M5_FADE_IN2();
        for (;;) {                                       /* A1AA */
            if (!(R5(Z_TICK) & 1)) {
                W5(Z_SY, R5(Z_SY) + 1);
                if (R5(Z_SY) == 0xF0) { W5(Z_SY, 0); W5(Z_NTSEL, R5(Z_NTSEL) ^ 2); }
                if (!(R5(Z_SY) & 7)) {
                    buf_from(T_CRAWL_BLANK, 0x23);
                    W5(0x03, R5(Z_SY) >> 3);
                    if (R5(0x03) == b0e(T_CRAWL_ROW + R5(0x25))) {   /* a line of the crawl ($F5 = $0F) */
                        unsigned p = text(R5(0x6C));
                        uint8_t x = b0f(p);
                        W5(0x02, b0f(p + 1));
                        for (unsigned y = 2;; ++y, ++x) {
                            uint8_t c = b0f(p + y);
                            if (c != 0x20) W5(0x783 + x, c);
                            W5(0x02, R5(0x02) - 1);
                            if (R5(0x02) & 0x80) break;
                        }
                        W5(0x25, R5(0x25) + 1); W5(0x6C, R5(0x6C) + 1);
                    }
                    W5(0x780, b0e(T_CRAWL_HI + R5(0x03))); W5(0x781, b0e(T_CRAWL_LO + R5(0x03)));
                    if (!R5(Z_NTSEL)) W5(0x780, R5(0x780) ^ 8);
                    W5(Z_NT_DIRTY, 0xFF);
                }
            }
            STAR_FRAME();
            if (R5(0x25) == 0x18 && !R5(Z_NTSEL) && R5(Z_SY) == 0xD0) break;
        }
        /* ---- A138: PRESENTED BY CAPCOM; the small Mega Man walks in ---- */
        spawn(0, 6);
        W5(E_XV_S, 0); W5(E_XV, 1);
        W5(0x780, 0x29); W5(0x781, 0x40); W5(0x782, 0); W5(0x783, 0); W5(0x784, 0xFF);
        for (W5(0x08, 5);;) {                            /* A152: the letters he passes are swapped */
            W5(E_FLAGS, R5(E_FLAGS) & 0xDF);
            m5_move_left(0);
            {
                uint8_t y = R5(0x08);
                if (!(y & 0x80) && b0e(T_EAT_X + y) == R5(E_X)) {
                    W5(0x781, b0e(T_EAT_ADDR + y)); W5(0x783, b0e(T_EAT_TILE + y));
                    W5(Z_NT_DIRTY, R5(Z_NT_DIRTY) + 1);
                    W5(0x08, y - 1);
                }
            }
            STAR_FRAME();
            if (R5(E_X) == 0x58) break;
        }
        m5_set_sub(0, 0x9C);
        W5(E_FLAGS, R5(E_FLAGS) | 0x20);
        for (Q5.end_t = 0;; ) {                          /* A14C: MM5 stays here; the crossover returns */
            STAR_FRAME();
            if (Q5.end_t < 0xFFFF) Q5.end_t++;
            if ((Q5.pad & 0x10) || Q5.end_t >= END_HOLD) break;
        }
        M5_FADE_OUT2();
        Q5.fin = 1;
        return;
    }
}
enum { ENDING_YIELDS = __COUNTER__ };
unsigned m5_ending_yields(void) { return ENDING_YIELDS; }
void m5_ending_step(void) { if (!Q5.fin) ending(); }
