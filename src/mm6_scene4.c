/* MM4's endgame cutscenes in the crossover (mm6_scene4.h): the select page's centre reveal, the
 * Cossack castle map (first visit with the storm, return), Wily's saucer escape and the Wily castle
 * map (MM4 bank $39), and the host for the ending (mm6_ending4.c, bank $1B). C4 owns this file.
 * Research: tools/crossover/mm4/MM4_ENDGAME_STAGES.md section 5 (and section 0's label fixes);
 * design tools/crossover/mm4/WILY4_DESIGN.md "Cutscenes". The pattern is MM3's (mm6_scene3.c).
 *
 * How it runs. The castle flow (mm6_wily4.c) calls mm6_scene4_begin(scene, arg) and sets $F0 = 4,
 * so MM6 runs CDBD (its castle-map screen, 3B:BA9D). mm6_scene2.c's hook at 3B:BB4C asks
 * mm6_scene4_on_map(): the screen is taken over (MM6's bytes saved, "return" pushed to BB4E so MM6
 * continues at BB4F: LDA #$F0 / JSR C5F6). Its hook at 3E:C5F6 (from BB51) asks
 * mm6_scene4_on_wait(): one MM4 frame runs per MM6 frame wait (the return address is put back to
 * BB4E), and when the scene ends the return becomes BB9D, so MM6 RTSes out of the map routine and
 * CD49 loads the stage the castle flow chose ($51). After the ending, mm6_ending2.c's hook at
 * 3E:CDC0 asks mm6_scene4_on_select(): MM6's stage select (CD41) on the MM4 page. No new hooks.
 *
 * The MM4 side is a model of MM4's machine (mm6_scene4_int.h): MM4's code transcribed into C
 * against a copy of MM4's RAM; its routines and NMI as C functions. Every asset (CHR from the
 * visual sets, nametables from pseudo-stage $12's metatiles, palettes, sprite lists, path dots,
 * entity animations, music) is read from the MM4 ROM at run time; the addresses below are MM4's
 * (bank $39 unless named). MM4 has CHR RAM: the visual-set loader (DA05) writes the model's own
 * 8 KB, which goes to MM6's CHR RAM whole.
 *
 * Sound: MM4's queue ($DC-$E3) goes to the mod's MM4 driver (mm6_music_mm4_scene). MM6 is asked
 * for its silent track $1A when a scene starts. */
#include "mm6_scene4.h"
#include "mm6_scene1.h"
#include "mm6_scene4_int.h"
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

M4 Q4;
static int s_on;
static int dbg(void) { static int d = -1; if (d < 0) { const char *e = getenv("MM6_SCENE4_DEBUG"); d = e && *e ? atoi(e) > 1 ? 2 : 1 : 0; } return d; }

/* ---- MM4 labels (bank $39 unless named) ------------------------------------------------------ */
enum {
    A_STORM_PAL   = 0x87EE,             /* storm palettes: 4 x 4 dark, +$10 lit (BG 0-1, BG 2-3, spr 0-1, spr 2-3) */
    A_CMAP_PAL    = 0x87CE,             /* Cossack map palette, 32 */
    A_PATH_PAL    = 0x87AE,             /* Cossack path palette, 32 */
    A_WMAP_PAL    = 0x880E,             /* Wily map palette, 32 */
    A_WPATH_PAL   = 0x882E,             /* Wily path palette, 32 */
    A_FLASH       = 0x889F,             /* flash colors, 2 (sprite palette 0 colour 0 = the backdrop) */
    A_FACE_OAM    = 0x88D7,             /* centre face sprites: OAM $0220 <- $88D8.., $20 bytes */
    A_FACE_NT     = 0x887D,             /* centre-cell nametable patch (write-buffer records, $FF end) */
    A_APPROACH    = 0x88F7,             /* Cossack approach sprites: OAM $0200 <- $88F8.., $A0 / $30 bytes */
    A_DOORS       = 0x8997,             /* castle-door sprites: OAM $0230 <- $8998.., $20 */
    A_SKULL       = 0x89DF,             /* skull-castle sprites: OAM $0228 <- $89E0.., $2C final / $1C */
    A_DOT_LO      = 0x8B53,             /* path dot-list pointers by node */
    A_DOT_HI      = 0x8B5B,
    A_MARK        = 0x86FC,             /* marker records (OAM offset, count, frame-0 / frame-1 run index) */
    A_MARK_TILE   = 0x871C,             /* marker tile runs */
    A_SAUCER_PAL  = 0x9391,             /* saucer scene palette, 32 */
    A_STARS       = 0x965E,             /* saucer star sprites, $14 */
    A_SEL_PAL     = 0x872E,             /* menu screen palettes, 32 per screen (select = screen 2) */
    A_MENU_STAGE  = 0x884E,             /* menu screen -> pseudo-stage / visual set */
};
enum { A_VIS_LO = 0xB800, A_VIS_HI = 0xB870 };   /* bank $28: visual-set pointers */
enum { A_ANIM_BANK = 0xDFFA };                    /* fixed banks: anim bank by entity type ($DFFA-$DFFF in $3E, then $3F) */

/* MM6 RAM driven while a scene runs (restored at the end), as mm6_scene2.c / mm6_scene3.c */
enum { M_FB = 0xFB, M_FC = 0xFC, M_FA = 0xFA, M_F7 = 0xF7, M_F9 = 0xF9, M_F8 = 0xF8, M_F4 = 0xF4, M_FD = 0xFD,
       M_SY = 0x069C, M_SX = 0x069D };
static const uint16_t k_saved[9] = {M_FB, M_FC, M_FA, M_F7, M_F9, M_F8, M_F4, M_SY, M_SX};

/* ---- ROM access ------------------------------------------------------------------------------ */
const uint8_t *m4_prg(unsigned bank8, unsigned addr)
{
    const uint8_t *p = mm6_crossover_mm4();
    return p ? p + (bank8 & 0x3F) * 0x2000u + (addr & 0x1FFFu) : NULL;
}
uint8_t m4_b(unsigned bank8, unsigned addr) { return m4_prg(bank8, addr)[0]; }
static uint8_t b39(unsigned a) { return m4_b(0x39, a); }
/* a 16 KB window as MM4 maps it for data: $8000 = bank - 1, $A000 = bank (entity anims, DC67) */
static uint8_t b16(unsigned bankA, unsigned a) { return m4_b(a < 0xA000 ? bankA - 1 : bankA, a); }

/* ---- MM4's routines on the RAM model --------------------------------------------------------- */
void m4_snd(uint8_t id)                                  /* queue_sound F6BE */
{
    uint8_t x = R4(0xDA);
    if (R4(0xDC + x) != 0x88) return;
    W4(0xDC + x, id);
    W4(0xDA, (x + 1) & 7);
}
void m4_snd_param(uint8_t id) { W4(0xD9, id); m4_snd(id); }

void m4_oam_clear(void)                                  /* C421 */
{
    unsigned x = R4(Z_OAMC);
    if (x == 4) W4(0x200, 0xF8);
    do { W4(0x200 + x, 0xF8); x = (x + 4) & 0xFF; } while (x);
}
void m4_entity_clear_all(void)                           /* C438 */
{
    for (int x = 0x17; x > 0; --x) { W4(E_TYPE + x, 0); W4(E_PC_HI + x, 0); W4(E_STUN + x, 0); W4(E_EHP + x, 0); W4(E_SPAWN + x, 0xFF); }
}
void m4_deactivate(int y)                                /* FCCF */
{
    W4(E_PC_HI + y, 0); W4(E_TYPE + y, 0); W4(E_STUN + y, 0); W4(E_EHP + y, 0); W4(E_SPAWN + y, 0xFF);
}
void m4_set_sub(int x, uint8_t a) { W4(E_SUB + x, a); W4(E_PHASE + x, 0); W4(E_V3 + x, 0); }
void m4_init_pos(int x, int y, uint8_t a)                /* F452 */
{
    W4(E_X + y, R4(E_X + x)); W4(E_XS + y, R4(E_XS + x)); W4(E_Y + y, R4(E_Y + x)); W4(E_YS + y, R4(E_YS + x));
    W4(E_FLAGS + y, (R4(E_FLAGS + x) & 0x40) | 0x90);
    W4(E_HP + y, 0); W4(E_V5 + y, 0); W4(E_V6 + y, 0); W4(E_ANG + y, 0); W4(E_V1 + y, 0); W4(E_V2 + y, 0);
    W4(0x4F8 + y, 0); W4(0x510 + y, 0);
    m4_set_sub(y, a);
}
void m4_disable_rendering(void) { W4(Z_QUICK, R4(Z_QUICK) + 1); W4(Z_MASK, 0); Q4.mask = 0; }
void m4_enable_rendering(void) { W4(Z_QUICK, R4(Z_QUICK) - 1); W4(Z_MASK, 0x18); Q4.mask = 0x18; }

void m4_fade_step(void)                                  /* C462 */
{
    for (int y = 0x1F; y >= 0; --y) W4(PAL + y, R4(PAL_T + y));
    uint8_t skip = R4(0x64);
    for (int y = 0x1F; y >= 0; --y) {
        if ((y & 3) == 3) {
            int c = skip & 1; skip >>= 1;
            if (c) { y -= 3; continue; }
        }
        int v = (int)R4(PAL + y) - R4(0x0F);
        W4(PAL + y, v < 0 ? 0x0F : v);
    }
    W4(Z_PAL_DIRTY, 0xFF);
}

/* the PPU as MM4's code writes it with rendering off (or from its NMI) */
void m4_ppu_write(unsigned a, uint8_t v)
{
    a &= 0x3FFF;
    if (a >= 0x3F00) { Q4.pal[a & 0x1F] = v; if (!(a & 3)) Q4.pal[(a & 0x1F) ^ 0x10] = v; return; }
    if (a < 0x2000) { if (Q4.chr[a] != v) { Q4.chr[a] = v; Q4.dirty_chr = 1; } return; }
    unsigned n = (a >> 10) & 3, page = Q4.mir ? n >> 1 : n & 1;
    Q4.ciram[page * 0x400 + (a & 0x3FF)] = v;
    Q4.dirty_nt = 1;
}
void m4_fill_nt(uint8_t hi, uint8_t tile, uint8_t attr)  /* C3D5 for a nametable */
{
    unsigned a = (unsigned)hi << 8;
    for (unsigned i = 0; i < 0x3C0; ++i) m4_ppu_write(a + i, tile);
    for (unsigned i = 0x3C0; i < 0x400; ++i) m4_ppu_write(a + i, attr);
}

/* stage_init_visuals copies whole pages of CHR with rendering off at 14 cycles a byte (DA6F); MM4's
 * frame_wait then waits for the NMI after the copy, so the copy costs MM4 frames: the NMIs that fall
 * in it. The copy starts about LAG_PHASE cycles into the frame (the NMI and sound driver before it);
 * the value fits the part-to-part offsets against the MM4 recomp (credits 3, recap 3, staff 1). */
enum { LAG_PHASE = 16000, FRAME_CYC = 29781 };
unsigned m4_visual_lag(uint8_t x)
{
    unsigned p = (unsigned)m4_b(0x28, 0xB800 + x) | (unsigned)m4_b(0x28, 0xB870 + x) << 8, y = 0, cyc = LAG_PHASE;
    while (y < 8 && !(m4_b(0x28, p + y++) & 0x80)) {}
    for (; !(m4_b(0x28, p + y) & 0x80); y += 4) {
        unsigned n = m4_b(0x28, p + y + 1);
        cyc += (n ? n : 256) * (256u * 14 + 15) + 80;
    }
    return cyc / FRAME_CYC;
}

void m4_visuals(uint8_t x)                               /* stage_init_visuals DA05 */
{
    unsigned p = (unsigned)m4_b(0x28, A_VIS_LO + x) | (unsigned)m4_b(0x28, A_VIS_HI + x) << 8, y = 0;
    for (;;) {
        uint8_t v = m4_b(0x28, p + y);
        if (v & 0x80) { ++y; break; }
        W4(0x618 + y, v); W4(0x638 + y, v);
        if (++y == 8) { W4(Z_PAL_DIRTY, 0xFF); break; }
    }
    for (;;) {
        uint8_t bank = m4_b(0x28, p + y);
        if (bank & 0x80) break;
        unsigned pages = m4_b(0x28, p + y + 1), src = (unsigned)m4_b(0x28, p + y + 2) << 8;
        unsigned dst = (unsigned)m4_b(0x28, p + y + 3) << 8;
        if (!pages) pages = 256;
        for (unsigned i = 0; i < pages * 256u; ++i) {
            unsigned a = (src + i) & 0xFFFF;
            m4_ppu_write(dst + i, m4_b(bank + ((a - 0x8000) >> 13), a));
        }
        y += 4;
    }
}

/* metatiles of pseudo-stage R4(Z_STAGE) (bank stage | $20 at $A000; CFB1, D17F, D2CE) */
static unsigned layout_ptr(uint8_t screen)               /* D2CE */
{
    unsigned bank = R4(Z_STAGE) | 0x20;
    return 0xA900 + (unsigned)m4_b(bank, 0xB500 + screen) * 64;
}
static void decode_metatiles(unsigned lay)               /* D17F */
{
    static const uint8_t off[4] = {0x00, 0x02, 0x08, 0x0A};
    unsigned bank = R4(Z_STAGE) | 0x20;
    unsigned grp = 0xA500 + (unsigned)m4_b(bank, lay + R4(Z_ATTR_I)) * 4;
    uint8_t attr = 0;
    for (int q = 3; q >= 0; --q) {
        uint8_t id = m4_b(bank, grp + (unsigned)q);
        unsigned x = off[q];
        W4(0x6C0 + x, m4_b(bank, 0xA000 + id)); W4(0x6C1 + x, m4_b(bank, 0xA100 + id));
        W4(0x6C4 + x, m4_b(bank, 0xA200 + id)); W4(0x6C5 + x, m4_b(bank, 0xA300 + id));
        attr = (uint8_t)(attr | (m4_b(bank, 0xA400 + id) & 3));
        /* D1C5 / D24B: stage $02 / $04 / game mode 4 only */
        if (q) attr = (uint8_t)(attr << 2);
    }
    W4(0x10, attr);
}
unsigned m4_layout_ptr(uint8_t screen) { return layout_ptr(screen); }   /* for mm6_ending4.c */
void m4_decode_metatiles(unsigned lay) { decode_metatiles(lay); }
void m4_nt_column(void)                                  /* nametable_write_setup CFB1 */
{
    static const uint8_t clr[2] = {0xCC, 0x33}, keep[2] = {0x33, 0xCC};
    unsigned lay = layout_ptr(R4(Z_SCREEN));
    W4(0x780, 0x20); W4(0x781, R4(Z_COL));
    W4(Z_ATTR_I, R4(Z_COL) >> 2);
    W4(0x782, 0x1D);
    unsigned t3 = 0, t4 = 0, t5 = R4(Z_COL) & 3;
    do {
        decode_metatiles(lay);
        W4(0x783 + t3, R4(0x6C0 + t5)); W4(0x784 + t3, R4(0x6C4 + t5));
        if (R4(Z_ATTR_I) < 0x38) {
            W4(0x785 + t3, R4(0x6C8 + t5)); W4(0x786 + t3, R4(0x6CC + t5));
            t3 += 4;
        }
        if (t5 & 1) {
            unsigned y = t5 >> 1, x = R4(Z_ATTR_I);
            uint8_t a = (uint8_t)((R4(0x640 + x) & clr[y]) | (R4(0x10) & keep[y]));
            W4(0x640 + x, a);
            W4(0x7A4 + t4, a); W4(0x7A1 + t4, 0x23); W4(0x7A2 + t4, 0xC0 | x); W4(0x7A3 + t4, 0);
            t4 += 4;
        }
        W4(Z_ATTR_I, R4(Z_ATTR_I) + 8);
    } while (R4(Z_ATTR_I) < 0x40);
    W4(0x780 + 0x21 + t4, 0xFF);
    W4(Z_COL_DIRTY, 0xFF);
}

void m4_menu_reset(void)                                 /* 39:L_85AD */
{
    static const uint16_t z[] = {0x24, Z_CAMS, Z_CAMX, Z_CAMH, Z_SY, 0xFB, E_X, E_XS, E_Y, E_YS, 0x25, 0x27, 0x28,
                                 Z_MODE, 0xEF, 0x3E, 0x3F, 0xAD, 0x120, 0x121, 0x122, 0x123, 0x32, 0x33, 0x35, 0x36,
                                 0x3C, 0x13C, 0x13D, 0x13A, 0x1C, 0x135, 0x6F0, 0x6F1, 0x6F2, 0x6F3, 0x130, 0x131, 0x132};
    for (unsigned i = 0; i < sizeof z / sizeof z[0]; ++i) W4(z[i], 0);
    for (int y = 0x3F; y >= 0; --y) W4(0x680 + y, 0);
    W4(Z_LINE, 0x88);
}

/* ---- entities: anim descriptor and sprite renderer (fixed bank DB3A-DE43) -------------------- */
static void sprites(int x, unsigned bank, uint8_t id, uint8_t raw, uint8_t flip, uint8_t fo)   /* DD6E */
{
    unsigned sp, pos;
    if (raw & 0x80) sp = (unsigned)b16(bank, 0xB900 + id) | (unsigned)b16(bank, 0xBB00 + id) << 8;
    else sp = (unsigned)b16(bank, 0xB800 + id) | (unsigned)b16(bank, 0xBA00 + id) << 8;
    unsigned y = 0;
    uint8_t clip = 0, type = R4(E_TYPE + x);
    if (type == 0x0B) clip = R4(E_HP + x);
    int cnt = b16(bank, sp + y);
    ++y;
    unsigned pi = (uint8_t)(b16(bank, sp + y) + fo);
    uint8_t pri = R4(E_FLAGS + x) & 0x20;
    pos = (((unsigned)b16(bank, 0xBC00 + pi) | (unsigned)b16(bank, 0xBD00 + pi) << 8) - 2) & 0xFFFF;
    unsigned o = R4(Z_OAMC);
    if (!o) return;
    for (;;) {
        ++y;
        W4(0x201 + o, b16(bank, sp + y));
        uint8_t dy = b16(bank, pos + y);
        unsigned s = (unsigned)R4(0x12) + dy;
        W4(0x200 + o, s);
        int hide = 0;
        if (clip) {
            if (s & 0x100) hide = dy < 0xC0;
            else hide = (s & 0xFF) >= 0xF8 || (s & 0xFF) >= clip;
        } else hide = (dy & 0x80) ? !(s & 0x100) : (s & 0x100) != 0;
        if (!hide && type == 0x88 && (uint8_t)(R4(0x38F) + 3) >= R4(0x200 + o)) hide = 1;
        ++y;
        if (!hide) {
            uint8_t p = pri;
            if (R4(0xEF) && R4(0xEF) < R4(0x200 + o)) p = 0x20;
            W4(0x202 + o, (b16(bank, sp + y) ^ flip) | p);
            uint8_t dx = b16(bank, pos + y);
            unsigned t = (unsigned)R4(0x13) + dx;
            W4(0x203 + o, t);
            hide = (dx & 0x80) ? !(t & 0x100) : (t & 0x100) != 0;
            if (!hide) {
                o = (o + 4) & 0xFF;
                W4(Z_OAMC, o);
                if (!o) return;
                if (--cnt < 0) return;
                continue;
            }
        }
        W4(0x200 + o, 0xF8);
        if (--cnt < 0) return;
    }
}
static void entity_anim(int x)                           /* DC67 .. DD30 */
{
    uint8_t type = R4(E_TYPE + x);
    unsigned ta = A_ANIM_BANK + type, bank = m4_b(ta < 0xE000 ? 0x3E : 0x3F, ta);
    uint8_t flip = R4(E_FLAGS + x) & 0x40, fo = flip ? 1 : 0;
    uint8_t sub = R4(E_SUB + x);
    if (!sub) return;
    unsigned d = (unsigned)b16(bank, 0xBE00 + sub) | (unsigned)b16(bank, 0xBF00 + sub) << 8;
    uint8_t raw = b16(bank, d), nfr = raw & 0x7F;
    if (!R4(0x6B)) {                                     /* refill_freeze */
        if (R4(E_STUN + x)) {
            W4(E_STUN + x, R4(E_STUN + x) - 1);
            if (!(R4(E_STUN + x) & 0x7F)) W4(E_STUN + x, 0);
        }
        if (!(R4(E_STUN + x) & 0x80)) {
            uint8_t t = R4(E_V3 + x) & 0x7F;
            W4(E_V3 + x, R4(E_V3 + x) + 1);
            if (t == b16(bank, d + 1)) {
                W4(E_V3 + x, R4(E_V3 + x) & 0x80);
                uint8_t ph = R4(E_PHASE + x) & 0x7F;
                W4(E_PHASE + x, R4(E_PHASE + x) + 1);
                if (ph == nfr) W4(E_PHASE + x, 0);
            }
        }
    }
    if (!(R4(E_FLAGS + x) & 0x80)) return;
    /* the boss slot's damage flash ($0146 / $0132) and the stun flicker: never set in these scenes */
    if (R4(E_STUN + x) && !(R4(E_STUN + x) & 0x80) && ((R4(E_STUN + x) >> 1) & 1)) return;
    uint8_t id = b16(bank, d + 2 + (R4(E_PHASE + x) & 0x7F));
    if (!id) { W4(E_PC_HI + x, 0); W4(E_TYPE + x, 0); W4(E_SPAWN + x, 0xFF); return; }
    W4(0x10, flip); W4(0x11, fo);
    sprites(x, bank, id, raw, flip, fo);
}
static void entity_one(int x)                            /* DB72 */
{
    uint8_t fl = R4(E_FLAGS + x);
    if (fl & 0x10) {
        unsigned s = (unsigned)R4(E_X + x) - R4(Z_CAMX);
        W4(0x13, s);
        uint8_t d = (uint8_t)s;
        unsigned hi = (unsigned)R4(E_XS + x) - R4(Z_CAMS) - ((s >> 8) & 1);
        int carry = !(hi & 0x100);
        if (hi & 0xFF) {
            if (!(fl & 0x08)) goto deactivate;
            if (!carry) d = (uint8_t)(-d);
            uint8_t t = R4(E_TYPE + x);
            if (t >= 0x20 && t < 0x24) {
                uint8_t sd = (uint8_t)hi;
                if (sd & 0x80) sd = (uint8_t)(-sd);
                if (sd < 2 || R4(E_DIR + x)) goto offscreen;
                goto deactivate;
            }
            if (d >= 0x30) goto deactivate;
            goto offscreen;
        }
        if (R4(E_YS + x)) {
            if (x == 0) goto offscreen;                  /* (the player's fall-off death: not in scenes) */
            if (R4(E_YS + x) & 0x80) goto offscreen;
            goto deactivate;
        }
    } else W4(0x13, R4(E_X + x));
    W4(0x12, R4(E_Y + x));
    W4(E_FLAGS + x, R4(E_FLAGS + x) | 0x80);
    if (R4(E_FLAGS + x) & 0x04) return;
    entity_anim(x);
    return;
offscreen:
    W4(E_FLAGS + x, R4(E_FLAGS + x) & 0x7F);
    entity_anim(x);
    return;
deactivate: {
        uint8_t sub = R4(E_SUB + x), t = R4(E_TYPE + x);
        if (sub == 0x55 || sub == 0x71 || t == 0x26 || t == 0x96 || t == 0x99 || t == 0xBB || t == 0xBC || t == 0x4D) goto offscreen;
        W4(E_PC_HI + x, 0); W4(E_TYPE + x, 0); W4(E_STUN + x, 0); W4(E_EHP + x, 0); W4(E_SPAWN + x, 0xFF);
    }
}
void m4_entity_tick(void)                                /* DB3A ($013A shake and $0130-$0132 bars: off) */
{
    W4(Z_TICK, R4(Z_TICK) + 1);
    if (!(R4(Z_TICK) & 1)) {
        for (int x = 0; x < 0x18; ++x) { W4(Z_SLOT, x); if (R4(E_TYPE + x)) entity_one(x); }
    } else {
        for (int x = 0x17; x >= 0; --x) { W4(Z_SLOT, x); if (R4(E_TYPE + x)) entity_one(x); }
    }
}

/* ---- MM4's NMI (fixed C000) on the model ------------------------------------------------------ */
static void flush(unsigned x, unsigned inc)              /* C334 */
{
    while (x < 0x80 && !(R4(0x780 + x) & 0x80)) {
        unsigned a = (unsigned)R4(0x780 + x) << 8 | R4(0x781 + x);
        int y = R4(0x782 + x);
        do { m4_ppu_write(a, R4(0x783 + x)); a += inc; ++x; } while (--y >= 0);
        x += 3;
    }
}
static void m4_nmi(void)
{
    if (!R4(Z_QUICK)) {
        if (!R4(Z_SKIP)) {
            W4(0x65, R4(Z_SY)); W4(0x66, R4(Z_CAMX)); W4(0x67, R4(Z_CAMH));
            W4(0x5C, R4(Z_LINE)); W4(0x5D, R4(Z_MODE));
            uint8_t m = R4(Z_MODE);
            if (m == 3 || m == 6 || m == 7 || m >= 9) { W4(0x66, R4(0x69)); W4(0x67, R4(0x6A)); }
            memcpy(Q4.oam, Q4.ram + 0x200, 256);
            if (R4(Z_NT_DIRTY)) { W4(Z_NT_DIRTY, 0); flush(0, 1); }
            if (R4(Z_COL_DIRTY)) { W4(Z_COL_DIRTY, 0); flush(0, 32); }
            if (R4(Z_PAL_DIRTY)) {
                W4(Z_PAL_DIRTY, 0);
                for (int i = 0; i < 32; ++i) Q4.pal[i] = R4(PAL + i);
                for (int i = 0; i < 16; i += 4) Q4.pal[i] = Q4.pal[i + 16];   /* $3F10/14/18/1C land last */
            }
        }
        Q4.sx = R4(0x66); Q4.sy = R4(0x65);
        Q4.mask = R4(Z_MASK);
        Q4.ctrl = (uint8_t)((R4(0x67) & 3) | R4(Z_CTRL));
    } else W4(0x5C, R4(Z_LINE)), W4(0x5D, 0);
    uint8_t on = R4(Z_IRQ_EN) != 0, mode = R4(0x5D), line = R4(0x5C);
    if (on != Q4.irq_on || mode != Q4.mode || line != Q4.line) { Q4.irq_on = on; Q4.mode = mode; Q4.line = line; }
    W4(Z_FRAME, R4(Z_FRAME) + 1);
    W4(0x90, 0xFF);
    /* the scheduler trampoline's bank work: the sound queue goes to the mod's MM4 driver */
    for (;;) {
        uint8_t x = R4(0xDB), id = R4(0xDC + x);
        if (id == 0x88) break;
        W4(0xDC + x, 0x88);
        W4(0xDB, (x + 1) & 7);
        if (Q4.nsnd < sizeof Q4.snd) Q4.snd[Q4.nsnd++] = id;
    }
}

/* ---- the picture for MM6 --------------------------------------------------------------------- */
/* MM4's IRQ split as MM6 shows it: the ending's credits flight (game mode $0A, handler C2FE) sets
 * scroll X 0 on nametable 0 from the line after MM4's IRQ (rows continue). Modes 0 (off) elsewhere. */
static Mm6x4ExtSplit s_split[1];                         /* derived from Q4 on each call (no state) */
static const Mm6x4ExtSplit *want_split(int *n)
{
    *n = 0;
    if (Q4.phase != M4_RUN || !Q4.irq_on || Q4.mode != 0x0A || Q4.line >= 0xEF) return NULL;
    /* $2005 / $2000 writes mid-frame reach only the horizontal scroll (the PPU copies just the X bits
     * at the next line): the rows go on from where they were, X = 0 and the horizontal nametable 0 */
    unsigned line = (uint8_t)(Q4.line + 1), y = Q4.sy + line, nty = (Q4.ctrl >> 1) & 1;
    if (y >= 240) { y -= 240; nty ^= 1; }
    s_split[0].line = (uint8_t)line; s_split[0].nt = (uint8_t)(nty << 1); s_split[0].y = (uint8_t)y; s_split[0].x = 0;
    *n = 1;
    return s_split;
}
static const Mm6x4ExtSplit *ext_split(int *n)
{
    static Mm6x4ExtSplit armed[1];                       /* rebuilt from Q4 on each call (no state) */
    *n = Q4.phase == M4_RUN && Q4.narm == 1 ? 1 : 0;
    if (!*n) return NULL;
    armed[0].line = Q4.arm[0]; armed[0].nt = Q4.arm[1]; armed[0].y = Q4.arm[2]; armed[0].x = Q4.arm[3];
    return armed;
}
static void frame_end(void)
{
    if (Q4.phase != M4_RUN || cyc_mod_isolated()) return;
    int n;
    const Mm6x4ExtSplit *sp = want_split(&n);
    Q4.narm = (uint8_t)n;
    if (n) { memcpy(Q4.arm, &sp[0], 4); W(M_F4, 1); W(0x0677, MM6_IRQ_A_ROW24); W(0x0672, (uint8_t)(sp[0].line - 1)); }
    else W(M_F4, 0);
    if (Q4.dirty_nt) cyc_mod_ciram_upload(0, Q4.ciram, sizeof Q4.ciram);
    if (Q4.dirty_chr) for (unsigned a = 0; a < 0x2000; ++a) cyc_mod_chr_poke((uint16_t)a, Q4.chr[a]);
    Q4.dirty_nt = Q4.dirty_chr = 0;
}

static void present(void)
{
    for (int i = 0; i < 256; ++i) W(0x0200 + i, Q4.oam[i]);
    for (int i = 0; i < 32; ++i) W(0x0360 + i, Q4.pal[i]);
    W(0x46, 1);
    W(0x48, 0);
    W(M_F7, Q4.sx); W(M_F9, Q4.sy); W(M_SX, 0); W(M_SY, 0); W(M_F4, 0);
    W(M_F8, Q4.ctrl & 1);
    W(M_FA, (Q4.ctrl >> 1) & 1);
    W(M_FC, (Q4.ctrl & 0xFC) | 0x80);
    W(M_FB, Q4.mir ? 1 : 0);
    W(M_FD, Q4.mask);
    Q4.frames++;
}

static void flush_sounds(void)
{
    if (R(0xDC) != 0xFF) return;                         /* MM6's own request goes first */
    for (int i = 0; i < Q4.nsnd; ++i) mm6_music_mm4_scene(Q4.snd[i]);
    Q4.nsnd = 0;
}

/* ---- the maps (39: L_8107 / L_833C / L_83E8) ------------------------------------------------- */
static void map_copy_oam(unsigned src, unsigned dst, unsigned n)   /* LDY #n / LDA src,Y / STA dst-1,Y / DEY / BNE */
{
    for (unsigned y = n; y; --y) W4(dst - 1 + y, b39(src + y));
}
static unsigned dot_list(uint8_t node) { return (unsigned)b39(A_DOT_LO + node) | (unsigned)b39(A_DOT_HI + node) << 8; }
static void path_draw(uint8_t node)                      /* L_8627: the legs already walked */
{
    W4(0x02, node);
    for (;;) {
        uint8_t c = R4(0x03) & 1;
        W4(0x03, R4(0x03) >> 1);
        if (!c) return;
        unsigned p = dot_list(R4(0x02)), y = 0, x = R4(Z_OAMC);
        for (;;) {
            uint8_t v = b39(p + y);
            if (!v) break;
            W4(0x200 + x, v); ++y;
            W4(0x201 + x, b39(p + y)); ++y;
            W4(0x202 + x, b39(p + y)); ++y;
            W4(0x203 + x, b39(p + y)); ++y;
            if (b39(p + y) == 0x01) ++y;
            x = (x + 4) & 0xFF;
            if (!x) break;
        }
        W4(Z_OAMC, x);
        W4(0x02, R4(0x02) + 1);
        if (!R4(0x02)) return;
    }
}
static void marker_frame(void)                           /* L_86B7's body before its frame_wait */
{
    W4(0x00, (R4(Z_TICK) >> 3) & 1);
    unsigned y = 0;
    uint8_t a = R4(Z_AA);
    for (;;) { uint8_t c = a & 1; a >>= 1; if (!c) break; if (++y == 7) break; }
    y *= 4;
    unsigned x = b39(A_MARK + y);
    W4(0x01, b39(A_MARK + 1 + y));
    unsigned t = b39(A_MARK + 2 + y + R4(0x00));
    do {
        W4(0x201 + x, b39(A_MARK_TILE + t));
        x = (x + 4) & 0xFF; ++t;
        W4(0x01, R4(0x01) - 1);
    } while (!(R4(0x01) & 0x80));
}
/* L_86B7: X frames of the blinking marker */
#define MARK_WAIT(n) do { W4(0x10, (n)); do { marker_frame(); M4_YIELD(); W4(Z_TICK, R4(Z_TICK) + 1); W4(0x10, R4(0x10) - 1); } while (R4(0x10)); } while (0)
static void blink_frame(void)                            /* L_821A's body */
{
    W4(0x610, b39(A_FLASH + (R4(Z_TICK) & 1)));
    W4(Z_PAL_DIRTY, 0xFF);
}
static void storm_frame(void)                            /* L_814D's body */
{
    unsigned y = 0;
    uint8_t a = R4(Z_TICK) & 0x1F;
    if (a < 3) { if (!a) m4_snd(0x1C); y = 0x10; }
    for (unsigned x = 0; x < 4; ++x, ++y) {
        W4(PAL + x, b39(A_STORM_PAL + y)); W4(PAL + 4 + x, b39(A_STORM_PAL + y));
        W4(PAL + 8 + x, b39(A_STORM_PAL + 4 + y)); W4(PAL + 12 + x, b39(A_STORM_PAL + 4 + y));
        W4(PAL + 16 + x, b39(A_STORM_PAL + 8 + y)); W4(PAL + 20 + x, b39(A_STORM_PAL + 8 + y));
        W4(PAL + 24 + x, b39(A_STORM_PAL + 12 + y)); W4(PAL + 28 + x, b39(A_STORM_PAL + 12 + y));
    }
    W4(Z_PAL_DIRTY, 0xFF);
}
static void parallax(void)                               /* L_9254 */
{
    uint8_t d = (uint8_t)(R4(0x48) << 1 | R4(0x47) >> 7);
    for (int y = 0x14; y >= 0; y -= 4) W4(0x203 + y, R4(0x203 + y) - d);
}

/* debug / QA: MM6_SCENE4_DUMP=1 traces the script's checkpoints */
#define MARK(s) do { if (dbg()) fprintf(stderr, "[scene4] %s at frame %u\n", (s), Q4.frames); } while (0)

/* scene script: 1 Cossack map (arg & 3 = next Cossack stage, FIRST = storm), 2 saucer then the Wily
 * map, 3 Wily map (arg = next Wily stage). The leg drawer's list cursor lives in l[0..2]. */
static void script(void)
{
    switch (Q4.pc) {
    case 0:
        if (Q4.scene == MM6_SCENE4_SAUCER) goto saucer;
        if (Q4.scene == MM6_SCENE4_WILY_MAP) goto wily_map;
        if (!(Q4.arg & MM6_SCENE4_FIRST)) goto cossack_return;
        /* ---- L_8107: first entry, the storm ---- */
        MARK("cossack map (storm)");
        M4_FADE_OUT();
        W4(Z_OAMC, 4); m4_oam_clear();
        M4_YIELD();
        M4_VISUALS(0x3E);
        W4(Z_STAGE, 0x12); W4(Z_SCREEN, 0); W4(Z_COL, 0);
        do { m4_nt_column(); M4_YIELD(); W4(Z_COL, (R4(Z_COL) + 1) & 0x1F); } while (R4(Z_COL));
        map_copy_oam(A_APPROACH, 0x200, 0xA0);
        W4(Z_TICK, 0);
        m4_snd_param(0xF0);
        do { storm_frame(); M4_YIELD(); W4(Z_TICK, R4(Z_TICK) + 1); } while (R4(Z_TICK) != 0x60);
        for (int y = 0x1F; y >= 0; --y) W4(PAL_T + y, b39(A_CMAP_PAL + y));
        for (unsigned y = 0x30; y; y = (y + 4) & 0xFF) W4(0x200 + y, 0xF8);
        M4_FADE_IN();
        m4_snd_param(0x3C);
        M4_WAIT(0); M4_WAIT(0);
        W4(Z_TICK, 6);
        do { blink_frame(); M4_WAIT(10); W4(Z_TICK, R4(Z_TICK) - 1); } while (R4(Z_TICK));
        for (int y = 0x0F; y >= 0; --y) {
            uint8_t v = b39(A_PATH_PAL + y);
            W4(PAL + y, v); W4(PAL_T + y, v);
            if (y < 8) { W4(PAL + 0x10 + y, v); W4(PAL_T + 0x10 + y, v); }
        }
        W4(Z_PAL_DIRTY, 0xFF);
        goto cossack_path;
    cossack_return:
        /* ---- L_833C: the return after Cossack 1-3 ---- */
        MARK("cossack map (return)");
        M4_FADE_OUT();
        W4(Z_OAMC, 4); m4_oam_clear(); m4_entity_clear_all(); m4_menu_reset();
        M4_YIELD();
        M4_VISUALS(0x3E);
        W4(Z_STAGE, 0x12); W4(Z_SCREEN, 0); W4(Z_COL, 0);
        do { m4_nt_column(); M4_YIELD(); W4(Z_COL, (R4(Z_COL) + 1) & 0x1F); } while (R4(Z_COL));
        map_copy_oam(A_APPROACH, 0x200, 0x30);
        for (int y = 0x1F; y >= 0; --y) W4(PAL_T + y, b39(A_CMAP_PAL + y));
        m4_snd_param(0x3C);
        M4_YIELD();
        M4_FADE_IN();
        M4_WAIT(0); M4_WAIT(0);
        W4(Z_TICK, 6);
        do { blink_frame(); M4_WAIT(10); W4(Z_TICK, R4(Z_TICK) - 1); } while (R4(Z_TICK));
        for (int y = 0x1F; y >= 0; --y) { uint8_t v = b39(A_PATH_PAL + y); W4(PAL + y, v); W4(PAL_T + y, v); }
        W4(Z_PAL_DIRTY, 0xFF);
    cossack_path:
        map_copy_oam(A_DOORS, 0x230, 0x20);
        W4(Z_OAMC, 0x50);
        W4(0x03, R4(Z_AA) & 0x0F);
        path_draw(0);
        MARK("path");
        MARK_WAIT(0xB4);
        goto next_leg;
    wily_map:
        /* ---- L_83E8 ---- */
        MARK("wily map");
        M4_FADE_OUT();
        W4(Z_OAMC, 4); m4_oam_clear(); m4_entity_clear_all(); m4_menu_reset();
        M4_YIELD();
        M4_VISUALS(0x3F);
        W4(Z_STAGE, 0x12); W4(Z_SCREEN, 2); W4(Z_COL, 0);
        do { m4_nt_column(); M4_YIELD(); W4(Z_COL, (R4(Z_COL) + 1) & 0x1F); } while (R4(Z_COL));
        for (int y = 0x1F; y >= 0; --y) W4(PAL_T + y, b39(A_WMAP_PAL + y));
        m4_snd_param(0x3B);
        M4_YIELD();
        M4_FADE_IN();
        /* "LDA #$00 / JSR frame_wait_x": X is what palette_fade_in left there, $F0 (its step
         * delta), so the first hold is 240 frames; the second starts from X = 0: 256 */
        M4_WAIT(0xF0); M4_WAIT(0);
        W4(Z_TICK, 6);
        do { blink_frame(); M4_WAIT(10); W4(Z_TICK, R4(Z_TICK) - 1); } while (R4(Z_TICK));
        for (int y = 0x1F; y >= 0; --y) { uint8_t v = b39(A_WPATH_PAL + y); W4(PAL + y, v); W4(PAL_T + y, v); }
        W4(Z_PAL_DIRTY, 0xFF);
        map_copy_oam(A_SKULL, 0x228, R4(Z_AA) == 0x7F ? 0x2C : 0x1C);
        W4(Z_OAMC, 0x54);
        W4(0x03, R4(Z_AA) >> 4);
        path_draw(4);
        MARK("path");
        MARK_WAIT(0xB4);
    next_leg:
        /* stage_id = node + 8; L_866B: the next leg dot by dot, then a wait */
        W4(Z_STAGE, R4(0x02) + 8);
        Q4.l[2] = R4(0x02);
        W4(0x02, b39(A_DOT_LO + Q4.l[2])); W4(0x03, b39(A_DOT_HI + Q4.l[2]));
        Q4.l[0] = 0;
        for (;;) {
            {
                unsigned p = (unsigned)R4(0x02) | (unsigned)R4(0x03) << 8, y = Q4.l[0], x = R4(Z_OAMC);
                uint8_t v = b39(p + y);
                if (!v) break;
                W4(0x200 + x, v); ++y;
                W4(0x201 + x, b39(p + y)); ++y;
                W4(0x202 + x, b39(p + y)); ++y;
                W4(0x203 + x, b39(p + y)); ++y;
                Q4.l[1] = b39(p + y) == 0x01;
                if (Q4.l[1]) ++y;
                Q4.l[0] = (uint8_t)y;
            }
            if (!Q4.l[1]) { m4_snd(0x1D); MARK_WAIT(4); }
            W4(Z_OAMC, R4(Z_OAMC) + 4);
            if (!R4(Z_OAMC)) break;
        }
        MARK("leg drawn");
        MARK_WAIT(Q4.scene == MM6_SCENE4_COSSACK_MAP && (Q4.arg & MM6_SCENE4_FIRST) ? 0xF0 : 0xB4);
        /* the stage init (GL: L_C541): its palette_fade_out of the map (sprites still up), then
         * oam_clear and a frame: the crossover's stage load follows from black */
        M4_FADE_OUT();
        W4(Z_OAMC, 4); m4_oam_clear();
        M4_YIELD();
        Q4.fin = 1;
        return;
    saucer:
        /* ---- L_90C7: Wily escapes in his saucer ---- */
        MARK("saucer");
        /* entity_tick ($95) is not reset here: MM4 enters with whatever the Cossack 4 stage left, and
         * its parity decides on which frames the saucer rises. Odd, as in the reference run (MM4
         * recomp: Cossack 4 ended by the stage-end handler); the real game's parity varies. */
        W4(Z_TICK, 1);
        M4_FADE_OUT();
        W4(Z_OAMC, 4); m4_oam_clear(); m4_entity_clear_all(); m4_menu_reset();
        M4_YIELD();
        M4_VISUALS(0x40);
        W4(Z_COL, 0); W4(Z_SCREEN, 1); W4(Z_STAGE, 0x12);
        do { m4_nt_column(); M4_YIELD(); W4(Z_COL, (R4(Z_COL) + 1) & 0x1F); } while (R4(Z_COL));
        for (int y = 0x1F; y >= 0; --y) W4(PAL_T + y, b39(A_SAUCER_PAL + y));
        m4_set_sub(0, 0x8A);
        W4(E_FLAGS, 0x80); W4(E_TYPE, 1); W4(E_X, 0x80); W4(E_Y, 0xF0);
        for (int y = 0x13; y >= 0; --y) W4(0x200 + y, b39(A_STARS + y));
        Q4.mir = 1; Q4.dirty_nt = 1;
        M4_YIELD();
        m4_snd_param(0xF0);
        M4_FADE_IN();
        W4(0x45, 0); W4(0x46, 0); W4(0x47, 0); W4(0x48, 0); W4(0x49, 0);
        do {                                             /* L_914E: the saucer rises in */
            if (R4(Z_TICK) & 1) {
                W4(E_Y, R4(E_Y) - 1);
                if (!(R4(E_Y) & 7)) m4_snd(0x40);
            }
            W4(Z_OAMC, 0x14);
            M4_ETICK();
        } while (R4(E_Y) != 0x80);
        MARK("ride");
        do {                                             /* L_9171: the ride accelerates */
            if (R4(0x48) != 4) {
                W4(0x46, R4(0x46) + 1);
                unsigned s = (unsigned)R4(0x47) + R4(0x46);
                W4(0x47, s); W4(0x48, R4(0x48) + (s >> 8));
            }
            {
                unsigned s = (unsigned)R4(0x49) + R4(0x47);
                W4(0x49, s);
                W4(Z_CAMX, R4(Z_CAMX) + R4(0x48) + (s >> 8));
            }
            parallax();
            if (!(R4(Z_TICK) & 0x0F)) m4_snd(0x40);
            W4(Z_OAMC, 0x14);
            M4_ETICK();
            W4(0x45, R4(0x45) - 1);
        } while (R4(0x45));
        for (;;) {                                       /* L_91AC: and slows to a stop */
            {
                int s = (int)R4(0x47) - R4(0x46);
                W4(0x47, s);
                int h = (int)R4(0x48) - (s < 0);
                W4(0x48, h);
                if (h < 0) break;
            }
            W4(0x46, R4(0x46) - 1);
            {
                unsigned s = (unsigned)R4(0x49) + R4(0x47);
                W4(0x49, s);
                W4(Z_CAMX, R4(Z_CAMX) + R4(0x48) + (s >> 8));
            }
            parallax();
            if (!(R4(Z_TICK) & 0x0F)) m4_snd(0x40);
            W4(Z_OAMC, 0x14);
            M4_ETICK();
        }
        MARK("wily");
        m4_set_sub(0, 0x8C);                             /* L_91E2: Wily rises out of the dome */
        m4_init_pos(0, 1, 0x8B);
        W4(E_FLAGS + 1, 0x80); W4(E_TYPE + 1, 1);
        do {
            W4(E_Y + 1, R4(E_Y + 1) - 1);
            W4(Z_OAMC, 0x14);
            M4_ETICK();
            W4(Z_TICK, 0);
        } while (R4(E_Y + 1) != 0x50);
        for (Q4.l[3] = 0xB4; Q4.l[3]; --Q4.l[3]) { W4(Z_OAMC, 0x1C); M4_ETICK(); }   /* L_9272 */
        do {
            W4(E_Y + 1, R4(E_Y + 1) + 1);
            W4(Z_OAMC, 0x14);
            M4_ETICK();
            W4(Z_TICK, 0);
        } while (R4(E_Y + 1) != 0x80);
        m4_deactivate(1);
        m4_set_sub(0, 0x8A);
        for (Q4.l[3] = 0x3C; Q4.l[3]; --Q4.l[3]) { W4(Z_OAMC, 0x1C); M4_ETICK(); }
        m4_set_sub(0, 0x89);
        MARK("leave");
        do { W4(Z_OAMC, 0x14); M4_ETICK(); } while (R4(E_TYPE));
        W4(Z_SKIP, 0);
        Q4.scene = MM6_SCENE4_WILY_MAP;                  /* JMP L_83E8 */
        goto wily_map;
    }
}
/* the scripts' resume points are build-specific: a savestate records which build it came from */
enum { SCRIPT_YIELDS = __COUNTER__ };
#define SCRIPT_FINGERPRINT ((uint32_t)SCRIPT_YIELDS << 16 ^ m4_ending_yields() << 8 ^ (uint32_t)sizeof(M4) ^ 0x5C400000u)

/* ---- the host: MM6's castle-map screen -------------------------------------------------------- */
static void ram_init(void)
{
    memset(Q4.ram, 0, sizeof Q4.ram);
    for (int i = 0; i < 8; ++i) W4(0xDC + i, 0x88);
    W4(Z_CTRL, 0x88); W4(Z_MASK, 0x18); W4(Z_IRQ_EN, 1); W4(Z_LINE, 0x88); W4(0x99, 0x40); W4(Z_A9, 0xFF);
    for (int i = 0; i < 32; ++i) { W4(PAL + i, 0x0F); W4(PAL_T + i, 0x0F); }
    memset(Q4.ram + 0x200, 0xF8, 256);
    for (int x = 0; x < 0x18; ++x) W4(E_SPAWN + x, 0xFF);
    W4(0x780, 0xFF);
    memset(Q4.pal, 0x0F, sizeof Q4.pal);
    memset(Q4.oam, 0xF8, sizeof Q4.oam);
    Q4.mask = 0x18; Q4.ctrl = 0x88; Q4.mir = 1;
    Q4.dirty_nt = Q4.dirty_chr = 1;
}

int mm6_scene4_begin(int scene, int arg)
{
    if (!s_on || !mm6_crossover_mm4() || scene < MM6_SCENE4_COSSACK_MAP || scene > MM6_SCENE4_ENDING) return 0;
    if (scene == MM6_SCENE4_COSSACK_MAP && (arg & 0x7F) > 3) return 0;
    if (scene == MM6_SCENE4_WILY_MAP && (arg < 0 || arg > 3)) return 0;
    memset(&Q4, 0, sizeof Q4);
    Q4.phase = M4_PENDING;
    Q4.scene = (uint8_t)scene;
    Q4.arg = (uint8_t)arg;
    if (dbg()) fprintf(stderr, "[scene4] scene %d (%02X) pending\n", scene, arg);
    return 1;
}

int mm6_scene4_on_map(void)
{
    if (Q4.phase != M4_PENDING || cyc_mod_isolated() || !mm6_crossover_mm4()) return 0;
    uint8_t sc = Q4.scene, arg = Q4.arg;
    memset(&Q4, 0, sizeof Q4);
    Q4.scene = sc; Q4.arg = arg;
    for (unsigned i = 0; i < 9; ++i) Q4.saved[i] = R(k_saved[i]);
    ram_init();
    /* MM4's fortress_progress for the leg about to be walked */
    if (sc == MM6_SCENE4_COSSACK_MAP) W4(Z_AA, (1u << (arg & 3)) - 1);
    else if (sc == MM6_SCENE4_WILY_MAP) W4(Z_AA, 0x0F | ((1u << (arg & 3)) - 1) << 4);
    else W4(Z_AA, sc == MM6_SCENE4_SAUCER ? 0x0F : 0xFF);
    Q4.phase = M4_RUN;
    W(M_FD, 0);
    cyc_mod_io_write(0x2001, 0);
    W(0xDC, 0x1A);                                       /* MM6: its silent track */
    if (sc == MM6_SCENE4_ENDING) m4_ending_start();
    if (dbg()) fprintf(stderr, "[scene4] scene %d starts\n", sc);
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
    for (unsigned i = 0; i < 9; ++i) W(k_saved[i], Q4.saved[i]);
    for (int i = 0; i < 256; ++i) W(0x0200 + i, 0xF8);
    W(M_FD, 0);
    W(0x48, 0x50);                                       /* the NMI turns rendering off */
    mm6_music_mm4_scene(0xF0);                           /* the next screen starts its own music */
    if (dbg()) fprintf(stderr, "[scene4] scene %d done after %u frames\n", Q4.scene, Q4.frames);
}

int mm6_scene4_on_wait(void)
{
    if (Q4.phase != M4_RUN || cyc_mod_isolated()) return 0;
    CycModRegs r;
    cyc_mod_regs(&r);
    uint16_t lo = (uint16_t)(0x0100 + (uint8_t)(r.s + 1)), hi = (uint16_t)(0x0100 + (uint8_t)(r.s + 2));
    if ((R(lo) | R(hi) << 8) != 0xBB53) return 0;
    flush_sounds();
    if (Q4.fin) {
        end_scene();
        Q4.phase = Q4.scene == MM6_SCENE4_ENDING ? M4_SELECT : M4_OFF;
        W(lo, 0x9D); W(hi, 0xBB);                        /* after the wait: BB9E RTS */
    } else {
        Q4.pad = R(0x42);
        if (Q4.scene == MM6_SCENE4_ENDING) m4_ending_step(); else script();
        m4_nmi();
        present();
        flush_sounds();
        W(lo, 0x4E); W(hi, 0xBB);                        /* after the wait: BB4F again */
        cyc_mod_io_write(0x2001, Q4.mask);
    }
    r.a = 1;
    cyc_mod_set_regs(&r);
    return 1;
}

/* 3E:CDC0 after the ending: MM6's stage select (CD41) on the MM4 page */
int mm6_scene4_on_select(void)
{
    if (Q4.phase != M4_SELECT || cyc_mod_isolated()) return 0;
    memset(&Q4, 0, sizeof Q4);
    W(0x51, 0);
    mm6_select_show_game(4);
    mm6_save_write();
    CycModRegs r;
    cyc_mod_regs(&r);
    uint8_t s = (uint8_t)(r.s - 2);                      /* push $CD40: the RTS goes to CD41 */
    W(0x0100 + (uint8_t)(s + 1), 0x40);
    W(0x0100 + (uint8_t)(s + 2), 0xCD);
    r.s = s;
    cyc_mod_set_regs(&r);
    if (dbg()) fprintf(stderr, "[scene4] back to the stage select\n");
    return 1;
}

int mm6_scene4_active(void) { return Q4.phase == M4_RUN; }
/* mm6_skip.c: A held 3 s during the ending; now = 1 ends it as its finale's exit does */
int mm6_scene4_skip_ending(int now)
{
    if (Q4.phase != M4_RUN || Q4.scene != MM6_SCENE4_ENDING || Q4.fin) return 0;
    if (now) Q4.fin = 1;
    return 1;
}
int mm6_scene4_wanted(void) { return s_on; }

/* ---- the select page's centre cell (MM4 L_82FF) ------------------------------------------------
 * MM4's stage select (39:L_8495, screen 2: pseudo-stage $884E[2], 32 columns streamed, palette
 * $872E + 64) has the "Dr." emblem in its centre cell. With the 8 Robot Masters beaten it flashes the
 * backdrop for 40 frames (sprite palette 0 colour 0 <- $889F[(t >> 2) & 1]: $3F10 is uploaded after
 * $3F00, so it is the backdrop; the emblem's colour-0 pixels flash with it), then shows Cossack's
 * face: the nametable patch $887D (4 x 4 BG tiles, BG palette 1) and 8 sprites from $88D7 (sprite
 * palette 1). On MM6's select page both pictures (MM4's select CHR from its visual set, MM4's
 * colours) are drawn into the centre cell: its 16 BG tiles take the tile numbers MM6's own centre
 * picture uses there; MM4's colour-0 pixels stay colour 0 (MM6's backdrop is black, $0F, as MM4's);
 * each 16x16 block takes the page palette (0-3) that draws the rest best, the nearest colour of it
 * (the page's palettes are fitted to its 8 Robot Masters). Pictures: 0 the emblem, 1 the face. */
#define PIC_BACK 0xFF                                    /* MM4 colour 0: the backdrop */
static int s_pic_ok;                                     /* computed once from the ROM (no state) */
static uint8_t s_pic[2][32][32];                         /* NES colour per pixel, or PIC_BACK */
static void build_pics(void)
{
    if (s_pic_ok || !mm6_crossover_mm4()) return;
    static uint8_t chr[0x2000], nt[0x400];
    uint8_t keep[0x2000], ram[0x800], ci[0x800];         /* the loader writes Q4: borrow it */
    memcpy(keep, Q4.chr, sizeof keep); memcpy(ci, Q4.ciram, sizeof ci); memcpy(ram, Q4.ram, sizeof ram);
    uint8_t mir = Q4.mir, dn = Q4.dirty_nt, dc = Q4.dirty_chr;
    uint8_t stage = b39(A_MENU_STAGE + 2);
    m4_visuals(stage);                                   /* L_8495: the stage-select art */
    m4_menu_reset();
    for (int x = 0; x < 0x40; ++x) W4(0x640 + x, 0);
    W4(Z_STAGE, stage); W4(Z_SCREEN, 0);
    for (int c = 0; c < 32; ++c) { W4(Z_COL, c); m4_nt_column(); flush(0, 32); }   /* L_84C6, one per frame */
    memcpy(chr, Q4.chr, sizeof chr);
    for (int a = 0; a < 0x400; ++a) nt[a] = Q4.ciram[a];
    memcpy(Q4.chr, keep, sizeof keep); memcpy(Q4.ciram, ci, sizeof ci); memcpy(Q4.ram, ram, sizeof ram);
    Q4.mir = mir; Q4.dirty_nt = dn; Q4.dirty_chr = dc;
    uint8_t pal[32];
    for (int i = 0; i < 32; ++i) pal[i] = b39(A_SEL_PAL + 2 * 32 + i);
    /* the face: the patch, records [hi, lo, n-1, bytes...] at $887D (the 4 tile rows and the attribute) */
    uint8_t fnt[0x400];
    memcpy(fnt, nt, sizeof fnt);
    unsigned p = A_FACE_NT;
    while (b39(p) != 0xFF && p < A_FACE_NT + 64) {
        unsigned a = (unsigned)b39(p) << 8 | b39(p + 1), n = b39(p + 2) + 1u;
        for (unsigned i = 0; i < n; ++i) if (a + i >= 0x2000 && a + i < 0x2400) fnt[a + i - 0x2000] = b39(p + 3 + i);
        p += 3 + n;
    }
    for (int k = 0; k < 2; ++k) {
        const uint8_t *m = k ? fnt : nt;
        for (int row = 0; row < 4; ++row)
            for (int col = 0; col < 4; ++col) {
                int r = 12 + row, cc = 14 + col;
                uint8_t v = m[r * 32 + cc], at = m[0x3C0 + (r / 4) * 8 + cc / 4];
                int sel = (at >> (((r % 4) / 2) * 4 + ((cc % 4) / 2) * 2)) & 3;
                const uint8_t *t = chr + v * 16;             /* PPUCTRL $88: BG at $0000 */
                for (int y = 0; y < 8; ++y)
                    for (int x = 0; x < 8; ++x) {
                        int c = (t[y] >> (7 - x) & 1) | (t[8 + y] >> (7 - x) & 1) << 1;
                        s_pic[k][row * 8 + y][col * 8 + x] = c ? pal[sel * 4 + c] : PIC_BACK;
                    }
            }
    }
    for (int sp = 0; sp < 8; ++sp) {                     /* the face sprites, cell origin (x $70, y $60) */
        uint8_t y0 = b39(A_FACE_OAM + 1 + 4 * sp), tile = b39(A_FACE_OAM + 2 + 4 * sp);
        uint8_t a = b39(A_FACE_OAM + 3 + 4 * sp), x0 = b39(A_FACE_OAM + 4 + 4 * sp);
        const uint8_t *t = chr + 0x1000 + tile * 16;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                int tx = (a & 0x40) ? 7 - x : x, ty = (a & 0x80) ? 7 - y : y;
                int c = (t[ty] >> (7 - tx) & 1) | (t[8 + ty] >> (7 - tx) & 1) << 1;
                int py = y0 + 1 + y - 0x60, px = x0 + x - 0x70;
                if (c && py >= 0 && py < 32 && px >= 0 && px < 32) s_pic[1][py][px] = pal[16 + (a & 3) * 4 + c];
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
    if (!mm6_select_centre_ids(ids)) return 0;   /* [C1] no tile shared with the empty cells */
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
    if (dbg()) fprintf(stderr, "[scene4] centre %s: tiles %02X.. pal %d%d%d%d\n", k ? "face" : "emblem", ids[0][0], blockpal[0], blockpal[1], blockpal[2], blockpal[3]);
    return 1;
}
/* state 0 closed (the emblem), 1 open, 2 cleared (Cossack's face: MM4 has no later picture). While
 * the reveal has not played (t < 44), the open centre still shows the emblem. */
/* state -1 (another page): MM6's own centre tiles back (MM6's select art, gfx set $8A in PRG bank $11
 * at $22000 as mm6_select.c reads it; the picture's tiles are CHR RAM tiles MM6 uploaded there). */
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
int mm6_scene4_centre_draw(int state)
{
    if (state == -1) { if (s_on) centre_restore(); return 0; }
    if (state < 0 || state > 2 || !s_on || !mm6_crossover_mm4()) return 0;
    return pic_draw(state == 0 ? 0 : 1);
}
/* Called by mm6_select.c each select frame (3F:F13A) on the MM4 page: MM6's own centre sprites (its
 * Mega Man face: tiles 0-6 inside the centre cell) are hidden; the cell shows MM4's picture. */
void mm6_scene4_centre_sprites(void)
{
    if (!s_on || !s_pic_ok) return;
    for (int i = 0; i < 64; ++i) {
        uint16_t o = (uint16_t)(0x200 + i * 4);
        uint8_t y = R(o), t = R(o + 1), x = R(o + 3);
        if (t <= 6 && y >= 0x5F && y < 0x80 && x >= 0x70 && x < 0x90) W(o, 0xF8);
    }
}
/* t = 0: the emblem (S4's page draw put the face); t = 0..39: the backdrop flash (MM6's palette
 * entries 0 and $10, as MM4's $3F10 write lands on $3F00; the emblem's colour 0 flashes with it);
 * t = 40: the backdrop back to MM6's; t = 44: the face (MM4: 4 frames after the last flash, measured).
 * Pure function of t (t is S4's state). */
int mm6_scene4_reveal_frame(int t)
{
    if (!s_on || !mm6_crossover_mm4() || t < 0) return 0;
    static const uint8_t backdrop = 0x0F;                /* MM6's select backdrop (constant: palette set $25) */
    if (t == 0) pic_draw(0);
    if (t < 40) {
        uint8_t c = b39(A_FLASH + ((t >> 2) & 1));
        W(0x0360, c); W(0x0370, c);
        W(0x46, R(0x46) + 1);
        return 1;
    }
    if (t == 40) {
        W(0x0360, backdrop); W(0x0370, backdrop);
        W(0x46, R(0x46) + 1);
    }
    if (t < 44) return 1;
    pic_draw(1);
    return 0;
}

/* QA: MM6_SCENE4=cmap:N | cmap1 | saucer | wmap:N | ending plays that scene MM6_SCENE4_AT frames
 * (default 2400) into the run, from a crossover stage ($F0 = 4: MM6's castle-map screen, then the
 * stage again / the select). cmap1 = the first visit (storm) before Cossack 1; cmap:N = the return
 * before Cossack N+1 (N 1-3); wmap:N before Wily N+1 (3 = final approach). Called every frame_end. */
void mm6_scene4_frame(uint32_t frame)
{
    frame_end();
    static int done;
    const char *e = getenv("MM6_SCENE4");
    if (done || !e || !*e || !s_on || cyc_mod_isolated() || Q4.phase != M4_OFF) return;
    const char *at = getenv("MM6_SCENE4_AT");
    if (frame < (uint32_t)(at ? atoi(at) : 2400) || mm6_crossover_current() < 0 || R(0xF0) != 0) return;
    int sc = 0, arg = 0;
    if (!strcmp(e, "cmap1")) { sc = MM6_SCENE4_COSSACK_MAP; arg = MM6_SCENE4_FIRST; }
    else if (!strncmp(e, "cmap:", 5)) { sc = MM6_SCENE4_COSSACK_MAP; arg = atoi(e + 5) & 3; }
    else if (!strcmp(e, "saucer")) sc = MM6_SCENE4_SAUCER;
    else if (!strncmp(e, "wmap:", 5)) { sc = MM6_SCENE4_WILY_MAP; arg = atoi(e + 5) & 3; }
    else if (!strcmp(e, "ending")) sc = MM6_SCENE4_ENDING;
    done = 1;
    if (sc && mm6_scene4_begin(sc, arg)) { W(0xF0, 4); fprintf(stderr, "[scene4] QA: scene %s at frame %u\n", e, frame); }
}

/* ---- savestate --------------------------------------------------------------------------------- */
static int ss_get(uint8_t *out, int cap)
{
    uint32_t fp = SCRIPT_FINGERPRINT;
    if (cap < (int)(sizeof Q4 + 4)) return -1;
    memcpy(out, &fp, 4);
    memcpy(out + 4, &Q4, sizeof Q4);
    return (int)(sizeof Q4 + 4);
}
static int ss_valid(const uint8_t *in, int len)
{
    uint32_t fp = SCRIPT_FINGERPRINT;
    if (!len) return 1;
    return in && len == (int)(sizeof Q4 + 4) && !memcmp(in, &fp, 4) && in[4 + offsetof(M4, phase)] <= M4_SELECT;
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&Q4, in + 4, sizeof Q4); else memset(&Q4, 0, sizeof Q4);
    Q4.dirty_nt = Q4.dirty_chr = 1;                      /* CIRAM / CHR RAM are restored with the machine */
    return 1;
}

static const Mm6x4ExtSplit *ext_split(int *n);
void mm6_scene4_enable(int on)
{
    s_on = on != 0 && !(getenv("MM6_SCENE4_OFF") && *getenv("MM6_SCENE4_OFF"));   /* QA: regressions without it */
    mm6x4_layer_ext3(s_on ? ext_split : NULL);
    if (!s_on) memset(&Q4, 0, sizeof Q4);
}
NES_MOD_CONSTRUCTOR(register_mm6_scene4)
{
    nes_mod_register_savestate_hook("mm6.scene4", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.scene4", ss_valid);
}
