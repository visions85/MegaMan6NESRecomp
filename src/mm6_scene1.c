/* MM1's Wily Castle cutscenes in the crossover (mm6_scene1.h): the Wily box in the MM1 select page's
 * centre cell, the Dr. Wily intro and the saucer pick-up before Wily 1 (MM1 bank 6: select_start_pressed
 * with current_stage 6, wily_map_scene), and the host for the ending (mm6_ending1.c, bank 6 ending_main).
 * C1 owns this file. Research: tools/crossover/mm1/MM1_WILY_STAGES.md section 5; design WILY1_DESIGN.md
 * "Cutscenes". The pattern is MM4's (mm6_scene4.c, C4).
 *
 * How it runs. The castle flow (mm6_wily1.c) calls mm6_scene1_begin(scene, arg) and sets $F0 = 4, so
 * MM6 runs CDBD (its castle-map screen, 3B:BA9D). mm6_scene2.c's hook at 3B:BB4C asks
 * mm6_scene1_on_map(): the screen is taken over (MM6's bytes saved, "return" pushed to BB4E so MM6
 * continues at BB4F: LDA #$F0 / JSR C5F6). Its hook at 3E:C5F6 (from BB51) asks mm6_scene1_on_wait():
 * one MM1 frame runs per MM6 frame wait (the return address is put back to BB4E), and when the scene
 * ends the return becomes BB9D, so MM6 RTSes out of the map routine and CD49 loads the stage the castle
 * flow chose ($51). After the ending, mm6_ending2.c's hook at 3E:CDC0 asks mm6_scene1_on_select():
 * MM6's stage select (CD41) on the MM1 page. No new hooks.
 *
 * The MM1 side is a model of MM1's machine (mm6_scene1_int.h): MM1's code transcribed into C against a
 * copy of MM1's RAM; its routines and NMI as C functions. Every asset (CHR from the common CHR list and
 * the saucer stream, palettes, sprite frames, letter rows, the select's Wily box, music) is read from the
 * MM1 ROM at run time; the addresses below are MM1's (bank 6 unless named, fixed bank 7 at $C000).
 * MM1 has CHR RAM: the model's own 8 KB goes to MM6's CHR RAM whole.
 *
 * The intro starts as MM1's does when START is pressed on the Wily box: the select screen drawn
 * (stage_select_main: both nametables cleared, the band attributes, the palette), the common CHR
 * (load_common_chr) over the title's (the boot path), frame_counter from MM6's (MM1's counts from the
 * select's last cursor move; it picks the name-spell length, 41-56 frames).
 *
 * Sound: MM1's queue ($0580, drained last-first by its NMI) goes to the mod's MM1 driver
 * (mm6_music_mm1_scene). MM6 is asked for its silent track $1A when a scene starts. */
#include "mm6_scene1.h"
#include "mm6_scene1_int.h"
#include "mm6_crossover.h"
#include "mm6_music.h"
#include "mm6_select.h"
#include "mm6_save.h"
#include "mm6_scene2.h"
#include "mm6_scene3.h"
#include "mm6_scene4.h"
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

M1 Q1;
static int s_on;
static int dbg(void) { static int d = -1; if (d < 0) { const char *e = getenv("MM6_SCENE1_DEBUG"); d = e && *e ? atoi(e) : 0; } return d; }

/* ---- MM1 labels (bank 6 unless named) ---------------------------------------------------------- */
enum {
    A_SEL_PAL     = 0xBDAB,             /* select palette, 32 (stage_select_main) */
    A_SEL_PAL_ALT = 0xBDDB,             /* its BG half when Guts Man's weapon bit is set, 16 */
    A_FLASH_Q1    = 0xBDCB,             /* intro palette flash queues (select_start_pressed) */
    A_FLASH_Q2    = 0xBE0B,
    A_MAP_PAL     = 0xBDEB,             /* the saucer scene's palette (wily_map_scene) */
    A_BOX_FRAME   = 0xBE1B,             /* box tile patterns: frame / Wily face / boss face, 36 each */
    A_BOX_WILY    = 0xBE3F,
    A_BOX_ADDR    = 0xBE87,             /* box PPU addresses (word per box) */
    A_BOX_ATTR    = 0xBE95,             /* box attribute bases */
    A_DROP        = 0xBEE6,             /* drop-in: y velocity px/sub, x step px/sub (4 per stage) */
    A_DROP_POS    = 0xBECB,             /* drop-in: y, x, flags (4 per stage) */
    A_DROP_ANIM   = 0xBF02,             /* drop-in frame, per stage */
    A_LAND_ANIM   = 0xBF09,             /* landing frame */
    A_TILE_BASE   = 0xBF10,             /* per-stage tile base (draw_sprite_record) */
    A_PAL_OVR     = 0xBF17,             /* per-stage palette for palette-2 sprites */
    A_POSE        = 0xBF1E,             /* pose program pointers */
    A_ROWS        = 0xBF5B,             /* letter-row list pointers */
    A_FRAMES      = 0x8000,             /* frame-record pointers */
    A_ANIM_DIR    = 0x8186,             /* anim directory ($8286 for ids >= $80) */
    A_LAYOUT      = 0x82AA,             /* layout pointers */
    A_POS_Y       = 0x833A, A_POS_X = 0x843A, A_POS_XF = 0x853A,
    A_TYPE_DIR    = 0x8770,             /* anim $FF: frame lists by AI type */
    A_TYPE_REC1   = 0x8650, A_TYPE_REC2 = 0x8750,
    A_COMMON_BANK = 0xD81E,             /* fixed: common CHR (bank, pages) pairs, sources */
    A_COMMON_SRC  = 0xD832,
    A_SHAKE_X     = 0xD583, A_SHAKE_Y = 0xD588,   /* fixed: NMI shake offsets */
};

/* MM6 RAM driven while a scene runs (restored at the end), as mm6_scene4.c */
enum { M_FB = 0xFB, M_FC = 0xFC, M_FA = 0xFA, M_F7 = 0xF7, M_F9 = 0xF9, M_F8 = 0xF8, M_F4 = 0xF4, M_FD = 0xFD,
       M_SY = 0x069C, M_SX = 0x069D };
static const uint16_t k_saved[9] = {M_FB, M_FC, M_FA, M_F7, M_F9, M_F8, M_F4, M_SY, M_SX};

/* ---- ROM access ------------------------------------------------------------------------------ */
uint8_t m1_b(unsigned bank, unsigned a)
{
    const uint8_t *p = mm6_crossover_mm1();
    if (!p) return 0;
    return a >= 0xC000 ? p[7u * 0x4000u + (a & 0x3FFFu)] : p[(bank & 7u) * 0x4000u + (a & 0x3FFFu)];
}
static uint8_t b6(unsigned a) { return m1_b(6, a); }
/* a CPU read as MM1's code does it: RAM, or the PRG bank mapped now (current_bank) */
static uint8_t rd(unsigned a) { a &= 0xFFFF; return a < 0x2000 ? R1(a) : a >= 0x8000 ? m1_b(R1(Z_BANK), a) : 0; }

/* ---- the PPU as MM1's code writes it --------------------------------------------------------- */
static unsigned s_chr_lo = 0x2000, s_chr_hi;              /* dirty CHR range (frame_end); not state */
void m1_ppu_write(unsigned a, uint8_t v)
{
    a &= 0x3FFF;
    if (a >= 0x3F00) { Q1.pal[a & 0x1F] = v; if (!(a & 3)) Q1.pal[(a & 0x1F) ^ 0x10] = v; return; }
    if (a < 0x2000) {
        if (Q1.chr[a] != v) { Q1.chr[a] = v; Q1.dirty_chr = 1; if (a < s_chr_lo) s_chr_lo = a; if (a >= s_chr_hi) s_chr_hi = a + 1; }
        return;
    }
    Q1.ciram[((a >> 10) & 1) * 0x400 + (a & 0x3FF)] = v;  /* vertical mirroring */
    Q1.dirty_nt = 1;
}
uint8_t m1_ppu_read(unsigned a)
{
    a &= 0x3FFF;
    if (a >= 0x3F00) return Q1.pal[a & 0x1F];
    if (a < 0x2000) return Q1.chr[a];
    return Q1.ciram[((a >> 10) & 1) * 0x400 + (a & 0x3FF)];
}

/* ---- MM1's routines on the RAM model --------------------------------------------------------- */
void m1_snd(uint8_t id)                                  /* queue_sound C477 */
{
    uint8_t n = R1(Z_SNDN);
    if (n == 0x10) return;
    W1(SNDQ + n, id);
    W1(Z_SNDN, n + 1);
}
void m1_hide_sprites(unsigned y, unsigned n)             /* hide_sprites D478: n sprites from OAM offset y */
{
    do { W1(OAM + (y & 0xFF), 0xF8); y += 4; } while (--n & 0xFF);
}
static void write_palette_block(uint8_t packed)          /* D647, source (pal_src_ptr) */
{
    unsigned n = packed & 0xF0, base = 0x3F00 + ((packed << 1) & 0x10);
    unsigned src = R1(Z_PSRC) | R1(Z_PSRC + 1) << 8;
    for (unsigned y = 0; y < n; ++y) m1_ppu_write(base + y, rd(src + y));
    W1(Z_PDEST, 0);
}
static void palette_tick(void)                           /* D60A (NMI) */
{
    uint8_t t = R1(Z_PTIMER);
    if (!(t & 7)) {
        uint16_t q = (t & 8) ? Z_PQ1 : Z_PQ2;
        W1(Z_PSRC, R1(q)); W1(Z_PSRC + 1, R1(q + 1));
        uint8_t d = R1(Z_PDEST);
        write_palette_block(d);
        W1(Z_PDEST, d);
    }
    W1(Z_PTIMER, R1(Z_PTIMER) - 1);
    if (R1(Z_PTIMER)) return;
    W1(Z_PSRC, R1(Z_PQ2)); W1(Z_PSRC + 1, R1(Z_PQ2 + 1));
    write_palette_block(R1(Z_PDEST));
    uint8_t s = R1(Z_SEQSTEP);
    if (s && s < 5) W1(Z_SEQSTEP, s + 1);
}
static void attribute_rmw(unsigned y)                    /* D766: record at $0312+Y */
{
    unsigned a = R1(0x312 + y) << 8 | R1(0x313 + y);
    m1_ppu_write(a, (uint8_t)((m1_ppu_read(a) & R1(0x314 + y)) | R1(0x315 + y)));
}
static void process_nt_buffer(void)                      /* D673 (NMI) */
{
    uint8_t mode = R1(Z_NTBUF);
    if (!mode) return;
    if (!(mode & 0xC0)) {                                /* metatile strips, 21 bytes each */
        unsigned off = 0;
        for (;;) {
            unsigned data = 0x302 + off, y = 0;
            uint8_t mask = 3;
            if ((((R1(0x301 + off) & 0x80) | R1(0x300 + off)) & 0x83) == 0x83) mask = 1;
            for (;;) {
                unsigned a = R1(0x300 + off) << 8 | R1(0x301 + off);
                do { m1_ppu_write(a, R1(data + y)); a += 32; ++y; } while (y & mask);
                if (mask != 3) y += 2;
                if (!(y & 0x0F)) break;
                W1(0x301 + off, R1(0x301 + off) + 1);
            }
            m1_ppu_write(R1(0x312 + off) << 8 | R1(0x313 + off), R1(0x314 + off));
            W1(Z_NTBUF, R1(Z_NTBUF) - 1);
            if (!R1(Z_NTBUF)) break;
            off += 0x15;
        }
        return;
    }
    if (mode == 0x40) {                                  /* one full metatile column (unused by the scenes) */
        unsigned x = 0, row = 0;
        do {
            unsigned a = R1(0x300) << 8 | R1(0x301);
            do { m1_ppu_write(a++, R1(0x302 + x)); ++x; } while (x & 7);
            W1(0x301, R1(0x301) + 0x20);
            W1(0x315, R1(0x315 + row));
            attribute_rmw(0);
            ++row;
            W1(0x313, R1(0x313) + 1);
        } while (x != 0x10);
        W1(Z_NTBUF, 0);
        return;
    }
    for (unsigned n = mode & 0x0F, y = 0; n; --n, y += 4) attribute_rmw(y);
    W1(Z_NTBUF, 0);
}
static void flush_vram(void)                             /* D5AB (NMI): linear mode */
{
    uint8_t n = R1(Z_VRAMN);
    if (n == 0xFF) { W1(Z_VRAMN, 0); return; }           /* column mode: not used by the scenes */
    unsigned a = R1(VRAMBUF) << 8 | R1(VRAMBUF + 1), x = 0;
    do { m1_ppu_write(a++, R1(VRAMBUF + 2 + x)); ++x; } while (--n);
    W1(Z_VRAMN, 0);
}
void m1_nmi(void)                                        /* D4A8, the full path */
{
    memcpy(Q1.oam, Q1.ram + OAM, 256);
    process_nt_buffer();
    if (R1(Z_PTIMER)) palette_tick();
    if (R1(Z_VRAMN)) flush_vram();
    uint8_t cs = R1(Z_CAMS), cx = R1(Z_CAMX);
    if (R1(Z_SOVR_ON)) { cs = R1(Z_SOVR_P); cx = R1(Z_SOVR_X); }
    uint8_t ctrl = (uint8_t)((R1(Z_CTRL) & 0xFC) | (cs & 1));
    unsigned x = 4;
    if (R1(Z_SHAKE)) {
        uint8_t t = R1(Z_SHAKE);
        W1(Z_SHAKE, t - 1);
        if (t & 1) x = (t >> 1) & 3;
        if (R1(E_ANIM) != 0x09 && R1(E_ANIM) != 0x6F) W1(E_FLAGS, (R1(E_FLAGS) & 0xF0) | 0x02);
    }
    Q1.sx = (uint8_t)(cx + m1_b(7, A_SHAKE_X + x));
    Q1.sy = (uint8_t)(R1(Z_CAMY) + m1_b(7, A_SHAKE_Y + x));
    W1(Z_MASK, R1(Z_MASK) | 0x1E);
    Q1.mask = R1(Z_MASK);
    W1(Z_CTRL, ctrl | 0x80);
    Q1.ctrl = R1(Z_CTRL);
    W1(Z_VBL, 1);
    W1(Z_FRAME, R1(Z_FRAME) + 1);
    /* nmi_sound_queue: drained last-first; $33-$FC dropped */
    for (uint8_t n = R1(Z_SNDN); n; n = R1(Z_SNDN)) {
        uint8_t id = R1(SNDQ + n - 1);
        if ((id >= 0xFD || id < 0x33) && Q1.nsnd < sizeof Q1.snd) Q1.snd[Q1.nsnd++] = id;
        W1(Z_SNDN, n - 1);
    }
    W1(Z_RNG, (uint8_t)(((R1(Z_T0D) ^ R1(Z_RNG)) + R1(Z_FRAME)) >> 1));
}

/* ---- the sprite renderers -------------------------------------------------------------------- */
static void advance_anim(int x, unsigned list)          /* advance_anim_counters D2F8 */
{
    uint8_t rate = b6(list) & 0x0F, last = b6(list) & 0xF0, f = R1(E_FRAME + x);
    if ((f & 0x0F) < rate) { W1(E_FRAME + x, f + 1); return; }
    W1(E_FRAME + x, (f & 0xF0) >= last ? 0 : (f & 0xF0) + 0x10);
}
static uint8_t zone_priority(int x)                      /* zone_priority_override D328 */
{
    uint8_t st = R1(Z_STAGE), sc = R1(E_XS + x), y = R1(E_Y + x);
    if (st == 3) return sc >= 8 && sc < 0x0A && y < 0x69 && y >= 0x4C ? 0x20 : 0;
    if (st == 7) return (sc == 0x1B || sc == 0x1C || sc == 0x1F || sc == 0x20) && y >= 0xB9 ? 0x20 : 0;
    return 0;
}
/* draw_entity D16E: slot x into OAM from cursor $0D (sprite 1 on: $0204+); 0 = OAM full (render_abort) */
static int draw_entity(int x)
{
    uint8_t y10 = R1(E_Y + x);
    if (y10 == 0xF8) return 1;
    unsigned rec;
    if (R1(E_ANIM + x) != 0xFF) {
        unsigned id2 = ((R1(E_CTRL + x) >> 4) + R1(E_ANIM + x)) & 0xFF;
        id2 <<= 1;
        unsigned dir = A_ANIM_DIR + (id2 & 0x100) + (id2 & 0xFF);
        unsigned list = b6(dir) | b6(dir + 1) << 8;
        unsigned y = (R1(E_FRAME + x) >> 4) + 1;
        uint8_t frame;
        int flash = 0;
        if (x == 1 && R1(Z_BIFR)) {
            uint8_t t = R1(Z_BIFR);
            W1(Z_BIFR, t - 1);
            if (t & 2) { frame = R1(Z_STAGE) == 5 ? 0x75 : 0x1A; flash = 1; }
        }
        if (!flash) frame = b6(list + y);
        if (!R1(E_TIMER + x)) {
            uint8_t c = R1(E_CTRL + x);
            if (c) {
                if ((c & 0x0F) == 1) W1(E_CTRL + x, 0);
                else { W1(E_CTRL + x, c - 1); if (c - 1 == 0) W1(E_CTRL + x, 0); }
            }
            advance_anim(x, list);
        }
        unsigned p = A_FRAMES + (unsigned)frame * 2;
        rec = b6(p) | b6(p + 1) << 8;
    } else {                                             /* draw_typed_path */
        if (R1(E_FLAGS + x) & 0x20) return 1;
        unsigned t2 = (R1(E_AI + x) << 1) & 0xFF;
        unsigned list = b6(A_TYPE_DIR + t2) | b6(A_TYPE_DIR + t2 + 1) << 8;
        uint8_t frame = b6(list + (R1(E_FRAME + x) >> 4) + 1);
        if (!R1(E_TIMER + x)) advance_anim(x, list);
        unsigned f2 = ((unsigned)frame << 1) & 0xFF;
        unsigned tab = (frame & 0x80) ? A_TYPE_REC2 : A_TYPE_REC1;
        rec = b6(tab + f2) | b6(tab + f2 + 1) << 8;
    }
    /* emit_sprites */
    unsigned n = b6(rec), lay = (b6(rec + 1) << 1) & 0xFF, ri = 2, pi = 0;
    unsigned pos = b6(A_LAYOUT + lay) | b6(A_LAYOUT + lay + 1) << 8;
    uint8_t x0f = (uint8_t)(R1(E_X + x) - R1(Z_CAMX)), flip = R1(E_FLAGS + x) & 0x40, pri = zone_priority(x);
    W1(0x13, pri);
    unsigned o = R1(Z_T0D);
    if (x == 0 && (R1(0x55) & 2)) { W1(Z_T0D, o); return 1; }
    do {
        W1(OAM + 5 + o, b6(rec + ri));
        W1(OAM + 6 + o, (b6(rec + ri + 1) ^ flip) | pri);
        ri += 2;
        unsigned code = b6(pos + pi);
        uint8_t off = b6(A_POS_Y + code);
        unsigned sum = (unsigned)off + y10;
        int ok = (off & 0x80) ? sum > 0xFF : sum <= 0xFF;
        if (ok) {
            W1(OAM + 4 + o, sum & 0xFF);
            uint8_t xo = flip ? b6(A_POS_XF + code) : b6(A_POS_X + code);
            sum = (unsigned)xo + x0f;
            ok = (xo & 0x80) ? sum > 0xFF : sum <= 0xFF;
            if (ok) {
                W1(OAM + 7 + o, sum & 0xFF);
                o += 4;
                if (o == 0xFC) { W1(Z_T0D, o); return 0; }
            }
        }
        if (!ok) W1(OAM + 4 + o, 0xF8);
        ++pi;
    } while (--n & 0xFF);
    W1(Z_T0D, o);
    return 1;
}
int m1_draw_entity(int slot) { return draw_entity(slot); }
void m1_flush_nt(void) { process_nt_buffer(); }

/* draw_sprite_record (bank 6 B776): frame $0D at y $0E, x $0F, flags $10 into OAM from offset *o */
static void draw_sprite_record(unsigned *o)
{
    unsigned p = A_FRAMES + (unsigned)R1(Z_T0D) * 2;
    unsigned rec = b6(p) | b6(p + 1) << 8;
    W1(0x12, 0);
    W1(0x11, b6(rec));
    unsigned lay = (b6(rec + 1) << 1) & 0xFF, pos = b6(A_LAYOUT + lay) | b6(A_LAYOUT + lay + 1) << 8;
    uint8_t st = R1(Z_STAGE), fl = R1(0x10);
    unsigned ri = 2;
    for (;;) {
        unsigned x = *o;
        W1(OAM + 5 + x, b6(rec + ri) + b6(A_TILE_BASE + st));
        uint8_t a = (fl & 0x40) ^ b6(rec + ri + 1);
        ri += 2;
        if ((a & 3) == 2) a = (a & 0xFC) | b6(A_PAL_OVR + st);
        W1(OAM + 6 + x, a);
        unsigned code = b6(pos + R1(0x12));
        W1(OAM + 4 + x, R1(Z_T0E) + b6(A_POS_Y + code));
        W1(OAM + 7 + x, (fl ? b6(A_POS_XF + code) : b6(A_POS_X + code)) + R1(Z_T0F));
        *o = x + 4;
        if (*o == 0xFC) return;
        W1(0x11, R1(0x11) - 1);
        if (!R1(0x11)) return;
        W1(0x12, R1(0x12) + 1);
    }
}
static void draw_boss_slot(void)                         /* B75D with Y = 0 */
{
    W1(Z_T0D, R1(E_ANIM)); W1(Z_T0E, R1(E_Y)); W1(Z_T0F, R1(E_X)); W1(0x10, R1(E_FLAGS));
    m1_hide_sprites(0, 0x40);
    unsigned o = 0;
    draw_sprite_record(&o);
}
static void boss_intro_motion(void)                     /* B73D: x step, then the drop (gravity 0.20) */
{
    unsigned s = R1(E_XSUB) + R1(0x4A1);
    W1(E_XSUB, s); W1(E_X, R1(E_X) + R1(0x481) + (s >> 8));
    unsigned ys = (R1(E_Y) << 8 | R1(E_YSUB)) - (R1(E_YV) << 8 | R1(E_YVSUB));
    W1(E_YSUB, ys); W1(E_Y, ys >> 8);
    unsigned v = (R1(E_YV) << 8 | R1(E_YVSUB)) - 0x20;
    W1(E_YVSUB, v); W1(E_YV, v >> 8);
    draw_boss_slot();
}
static void mini_render(void)                            /* B8A3: slots 0-2 through draw_entity */
{
    m1_hide_sprites(0, 0x40);
    W1(Z_T0D, 0);
    for (int s = 0; s < 3; ++s) if (!draw_entity(s)) break;
}
static void saucer_move_pair(uint8_t xlo, uint8_t xhi, uint8_t ylo, uint8_t yhi)   /* B8ED */
{
    unsigned s = R1(E_XSUB) + xlo;
    W1(E_XSUB, s); W1(0x4A1, s);
    unsigned x = R1(E_X) + xhi + (s >> 8);
    W1(E_X, x); W1(0x481, x);
    s = R1(E_YSUB) + ylo;
    W1(E_YSUB, s); W1(0x621, s);
    unsigned y = R1(E_Y) + yhi + (s >> 8);
    W1(E_Y, y);
    W1(0x601, (y & 0xFF) + 0x10);
    mini_render();
}
static void saucer_cull(int right)                       /* the cull loops of saucer_move_cull_right / _left */
{
    for (int x = 0x6C; x >= 0; x -= 4) {
        uint8_t px = R1(OAM + 7 + x);
        if (right ? px >= 0xC8 : px < 0x38) W1(OAM + 4 + x, 0xF8);
    }
}
static void name_letter_sprite(unsigned x, unsigned y)  /* B856: y letters from $0C+y, right to left */
{
    do {
        W1(OAM + 4 + x, R1(E_Y));
        W1(OAM + 7 + x, R1(E_X));
        W1(E_X, R1(E_X) - 8);
        W1(OAM + 5 + x, R1(0x0C + y));
        W1(OAM + 6 + x, 1);
        x += 4;
    } while (--y);
    Q1.l[1] = (uint8_t)x;                                /* X on return */
}
static void name_letter_row(unsigned y) { W1(E_X, 0x98); name_letter_sprite(0x50, y); }   /* B850 */
static void wily_map_chr_step(void)                      /* B87E */
{
    if (R1(0x59) == 0x30) return;
    unsigned s = R1(0x5A) + 0x10;
    W1(0x5A, s); W1(Z_T06, s);
    unsigned h = R1(0x5B) + (s >> 8);
    W1(0x5B, h); W1(Z_T07, h);
    s = R1(0x381) + 0x10;
    W1(0x381, s);
    W1(VRAMBUF, R1(VRAMBUF) + (s >> 8));
    unsigned src = R1(Z_T06) | R1(Z_T07) << 8;           /* vram_copy_16_from_bank C400, bank 2 */
    for (int i = 0; i < 16; ++i) W1(0x382 + i, m1_b(2, src + i));
    W1(Z_VRAMN, 0x10);
    W1(0x59, R1(0x59) + 1);
}

/* ---- the select screen as MM1 leaves it for the intro ---------------------------------------- */
static void load_chr_list(unsigned bank, unsigned list)  /* load_stage_chr C75B (rendering off) */
{
    unsigned n = m1_b(bank, list), a = 0;
    for (unsigned r = 0; r < n; ++r) {
        uint8_t ref = m1_b(bank, list + 1 + 2 * r), pages = m1_b(bank, list + 2 + 2 * r);
        unsigned src = 0x8000 | (unsigned)(ref & 0xFC) << 6;
        for (unsigned i = 0; i < pages * 256u; ++i) m1_ppu_write(a++, m1_b(ref & 3, src + i));
    }
}
static void select_screen(void)
{
    W1(Z_BANK, 6);
    load_chr_list(4, 0x8D20);                            /* title_return: stage $0A's CHR (the boot path) */
    for (unsigned c = 0, a = 0; c < 10; ++c) {           /* load_common_chr D846 */
        unsigned bank = m1_b(7, A_COMMON_BANK + 2 * c), pages = m1_b(7, A_COMMON_BANK + 1 + 2 * c);
        unsigned src = m1_b(7, A_COMMON_SRC + 2 * c) | m1_b(7, A_COMMON_SRC + 1 + 2 * c) << 8;
        for (unsigned i = 0; i < pages * 256u; ++i) m1_ppu_write(a++, m1_b(bank, src + i));
    }
    for (unsigned nt = 0; nt < 2; ++nt)                  /* stage_select_main: both nametables */
        for (unsigned i = 0; i < 0x400; ++i) m1_ppu_write(0x2000 + nt * 0x400 + i, i < 0x3C0 ? 0x20 : 0x00);
    static const uint8_t band[3] = {0x50, 0x55, 0x05};   /* $27D0: the intro band's attributes */
    for (unsigned i = 0; i < 24; ++i) m1_ppu_write(0x27D0 + i, band[i / 8]);
    /* the Wily box on NT 0 (box 6: frame / face pattern, attribute pair, centre attribute) */
    unsigned a = b6(A_BOX_ADDR + 12) | b6(A_BOX_ADDR + 13) << 8;
    for (unsigned r = 0; r < 6; ++r)
        for (unsigned c = 0; c < 6; ++c) m1_ppu_write(a + r * 32 + c, b6(A_BOX_WILY + r * 6 + c));
    unsigned at = 0x2300 + (uint8_t)(b6(A_BOX_ATTR + 6) + 8);
    m1_ppu_write(at, 0x88); m1_ppu_write(at + 1, 0x22);
    m1_ppu_write(0x23CC, 0xCC); m1_ppu_write(0x23CD, 0x33);
    W1(Z_PSRC, A_SEL_PAL & 0xFF); W1(Z_PSRC + 1, A_SEL_PAL >> 8);
    write_palette_block(0x20);
    W1(Z_PSRC, A_SEL_PAL_ALT & 0xFF); W1(Z_PSRC + 1, A_SEL_PAL_ALT >> 8);   /* weapons_owned & 8 */
    write_palette_block(0x10);
    m1_hide_sprites(0, 0x40);
}

/* ---- the scripts ------------------------------------------------------------------------------ */
enum { SC_INTRO_DONE = 0x80 };
static void script(void)
{
    switch (Q1.pc) {
    case 0:
        if (Q1.scene == MM6_SCENE1_SAUCER) goto saucer;
        /* select_start_pressed (B634) with current_stage 6 */
        m1_snd(0x1C);
        m1_snd(0x02);
        W1(Z_CAMS, R1(Z_CAMS) + 1);
        W1(Z_SEQF, 0);
        W1(Z_PTIMER, 0x48);
        W1(Z_PQ1, A_FLASH_Q1 & 0xFF); W1(Z_PQ1 + 1, A_FLASH_Q1 >> 8);
        W1(Z_PQ2, A_FLASH_Q2 & 0xFF); W1(Z_PQ2 + 1, A_FLASH_Q2 >> 8);
        W1(Z_PDEST, 0x10);
        {
            unsigned st = R1(Z_STAGE), x = st * 4;
            W1(E_YV, b6(A_DROP + x)); W1(E_YVSUB, b6(A_DROP + 1 + x));
            W1(0x481, b6(A_DROP + 2 + x)); W1(0x4A1, b6(A_DROP + 3 + x));
            W1(E_Y, b6(A_DROP_POS + x)); W1(E_YSUB, 0);
            W1(E_X, b6(A_DROP_POS + 1 + x)); W1(E_XSUB, 0);
            W1(E_FLAGS, b6(A_DROP_POS + 2 + x));
            W1(E_ANIM, b6(A_DROP_ANIM + st));
        }
        do {                                             /* boss_intro_loop: 64 frames (not Guts Man) */
            boss_intro_motion();
            M1_YIELD();
            W1(Z_SEQF, R1(Z_SEQF) + 1);
        } while (R1(Z_SEQF) != 0x40);
        W1(Z_SEQF, 3);
        W1(E_ANIM, b6(A_LAND_ANIM + R1(Z_STAGE)));
        W1(E_FLAGS, 0x40);
        do {                                             /* boss_landing_loop */
            draw_boss_slot();
            M1_YIELD();
            W1(Z_SEQF, R1(Z_SEQF) - 1);
        } while (R1(Z_SEQF));
        W1(VRAMBUF, 0x07); W1(0x5B, 0xB9); W1(0x381, 0xF0); W1(0x5A, 0xF0);   /* the saucer CHR stream */
        W1(0x59, 0); W1(E_FRAME, 0); W1(E_CTRL, 0);
        W1(Z_SEQF, 0x78);
        do {                                             /* boss_pose_program: 120 frames */
            {
                unsigned p = b6(A_POSE + R1(Z_STAGE) * 2) | b6(A_POSE + 1 + R1(Z_STAGE) * 2) << 8;
                unsigned y = (R1(E_CTRL) << 1) & 0xFF;
                uint8_t a = b6(p + y);
                if (a == 0xFF) { y = 0; W1(E_CTRL, 0); a = b6(p); }
                W1(E_ANIM, a);
                W1(E_FRAME, R1(E_FRAME) + 1);
                if (R1(E_FRAME) == b6(p + y + 1)) { W1(E_FRAME, 0); W1(E_CTRL, R1(E_CTRL) + 1); }
                draw_boss_slot();
                if (R1(Z_STAGE) == 6) wily_map_chr_step();
            }
            M1_YIELD();
            W1(Z_SEQF, R1(Z_SEQF) - 1);
        } while (R1(Z_SEQF));
        W1(0x312, 0x25); W1(0x313, 0x90); W1(0x314, 0x00);
        Q1.l[2] = R1(Z_STAGE); Q1.l[3] = 7;              /* letter_fade_rows (B814), A / X */
        for (Q1.l[4] = 0; Q1.l[4] < 2; ++Q1.l[4]) {
            if (Q1.l[4]) { W1(0x313, 0xD0); Q1.l[2] = 9; Q1.l[3] = 0x0C; }
            W1(E_FLAGS, Q1.l[2]); W1(E_FRAME, Q1.l[3]);
            Q1.l[5] = 0;                                 /* Y */
            for (;;) {
                W1(E_FRAME, R1(E_FRAME) - 1);
                if (R1(E_FRAME) & 0x80) break;
                W1(Z_SEQF, 5);
                {
                    unsigned p = b6(A_ROWS + R1(E_FLAGS) * 2) | b6(A_ROWS + 1 + R1(E_FLAGS) * 2) << 8;
                    W1(0x315, b6(p + Q1.l[5]));
                }
                W1(Z_NTBUF, 0x81);
                W1(0x313, R1(0x313) + 1);
                Q1.l[5]++;
                do { M1_YIELD(); W1(Z_SEQF, R1(Z_SEQF) - 1); } while (R1(Z_SEQF));
            }
        }
        W1(E_X, 0xB0); W1(E_Y, 0x80);
        W1(Z_T0D, 0xF0); W1(Z_T0E, 0xF0); W1(Z_T0F, 0xF0);
        name_letter_sprite(0x44, 3);
        /* LDA frame_counter / AND #$0F / ADC #$28: the carry is name_letter_sprite's SEC / SBC #$08 (x >= 8) */
        W1(Z_SEQF, (R1(Z_FRAME) & 0x0F) + 0x28 + 1);
        W1(E_FRAME, 0xFF);
        do {                                             /* name_spell_loop */
            {
                W1(E_FRAME, R1(E_FRAME) + 1);
                uint8_t a = R1(E_FRAME);
                if (a == 5) a = 0xFB;
                else if (a == 6) { W1(E_FRAME, 0); a = 0; }
                W1(Z_T0D, a + 0xF5);
                name_letter_row(2);
                W1(OAM + 4 + Q1.l[1], 0xF8);
                if (!(R1(Z_FRAME) & 3)) m1_snd(0x21);
            }
            M1_YIELD();
            W1(Z_SEQF, R1(Z_SEQF) - 1);
        } while (R1(Z_SEQF));
        if (R1(Z_STAGE) == 6) {
            W1(E_FRAME, 0x0F); W1(Z_T0E, 0xF0); W1(Z_T0D, 0xF2);
            name_letter_row(3);
        } else if (R1(E_FRAME) == 5) { W1(Z_T0D, 0xF1); name_letter_row(3); }
        {                                                /* clear_points_calc */
            uint8_t c = (uint8_t)((R1(E_FRAME) + 5) << 1);
            W1(Z_CLEARPTS, (uint8_t)(c * 5));
        }
        for (Q1.l[0] = 0x48; Q1.l[0]; --Q1.l[0]) M1_YIELD();   /* select_hold_loop */
    saucer:
        Q1.arg |= SC_INTRO_DONE;
        /* wily_map_scene (B8A9) */
        for (int x = 0x1F; x >= 0; --x) W1(E_Y + x, 0xF8);
        W1(Z_PQ1, A_MAP_PAL & 0xFF); W1(Z_PQ2, A_MAP_PAL & 0xFF);
        W1(Z_PQ1 + 1, A_MAP_PAL >> 8); W1(Z_PQ2 + 1, A_MAP_PAL >> 8);
        W1(Z_PDEST, 0x20);
        W1(Z_PTIMER, 1);
        W1(0x402, 0x73); W1(0x482, 0x60); W1(0x602, 0x74);
        W1(0x422, 0); W1(0x442, 0); W1(0x642, 0); W1(0x6A2, 0);
        for (W1(Z_SEQF, 0x60); R1(Z_SEQF); W1(Z_SEQF, R1(Z_SEQF) - 1)) { mini_render(); M1_YIELD(); }
        W1(0x442, 0); W1(E_FRAME, 0); W1(0x441, 0); W1(E_CTRL, 0); W1(0x641, 0); W1(E_TIMER, 0);
        W1(0x6A1, 0); W1(0x6A2, 0); W1(E_FLAGS, 0); W1(E_XSUB, 0); W1(E_YSUB, 0);
        W1(0x402, 0x71); W1(E_X, 0xE4); W1(E_Y, 0x48); W1(E_ANIM, 0x74); W1(0x401, 0x75);
        m1_snd(0x11);
        do {                                             /* saucer_leftward: x += 1.60 */
            saucer_move_pair(0x60, 0x01, 0, 0); saucer_cull(1); M1_YIELD();
        } while (R1(E_X) < 0x5F || R1(E_X) >= 0x61);
        do {                                             /* saucer_downward: y += 0.80 */
            saucer_move_pair(0, 0, 0x80, 0); saucer_cull(1); M1_YIELD();
        } while (R1(E_Y) < 0x6C);
        W1(0x441, 0); W1(0x401, 0x76); W1(0x422, 0x40);
        do {                                             /* saucer_rise */
            {
                unsigned y = (R1(E_Y) << 8 | R1(E_YSUB)) - 0x80;
                W1(E_YSUB, y); W1(E_Y, y >> 8);
            }
            mini_render(); M1_YIELD();
        } while (R1(E_Y) >= 0x50);
        for (W1(Z_SEQF, 0x40); R1(Z_SEQF); W1(Z_SEQF, R1(Z_SEQF) - 1)) {   /* saucer_hover */
            if (!(R1(Z_SEQF) & 7)) W1(0x602, R1(0x602) + ((R1(Z_SEQF) & 8) ? 0x02 : 0xFC));
            mini_render(); M1_YIELD();
        }
        W1(0x602, 0x70); W1(0x402, 0x72);
        for (W1(Z_SEQF, 0x20); R1(Z_SEQF); W1(Z_SEQF, R1(Z_SEQF) - 1)) { mini_render(); M1_YIELD(); }
        do {                                             /* saucer_descend */
            {
                unsigned y = (R1(E_Y) << 8 | R1(E_YSUB)) + 0x80;
                W1(E_YSUB, y); W1(E_Y, y >> 8);
            }
            mini_render(); M1_YIELD();
        } while (R1(E_Y) < 0x6C);
        W1(0x602, 0xF8); W1(0x401, 0x75);
        do {                                             /* saucer_exit_up: y -= 0.80 */
            saucer_move_pair(0, 0, 0x80, 0xFF); saucer_cull(1); M1_YIELD();
        } while (R1(E_Y) >= 0x48);
        do {                                             /* saucer_exit_right: x += 1.60 */
            saucer_move_pair(0x60, 0x01, 0, 0); saucer_cull(0); M1_YIELD();
        } while (R1(E_X) < 0x1B || R1(E_X) >= 0x1D);
        /* select_exit (B7EA) */
        m1_snd(0xFE); m1_snd(0xFF);
        M1_YIELD();
        Q1.dark = 1;                                     /* the next picture: MM1's screen is off */
        M1_YIELD();
        Q1.fin = 1;                                      /* screen off: MM1 goes on to load the stage */
        return;
    default:
        return;
    }
}
/* the scripts' resume points are build-specific: a savestate records which build it came from */
enum { SCRIPT_YIELDS = __COUNTER__ };
#define SCRIPT_FINGERPRINT ((uint32_t)SCRIPT_YIELDS << 16 ^ (uint32_t)sizeof(M1) ^ 0x5C100000u)

/* ---- the picture for MM6 --------------------------------------------------------------------- */
static void frame_end(void)
{
    if (Q1.phase != M1_RUN || cyc_mod_isolated()) return;
    if (Q1.dirty_nt) cyc_mod_ciram_upload(0, Q1.ciram, sizeof Q1.ciram);
    if (Q1.dirty_chr) {
        unsigned lo = s_chr_lo, hi = s_chr_hi;
        if (lo >= hi) { lo = 0; hi = 0x2000; }           /* after a savestate load: all */
        for (unsigned a = lo; a < hi; ++a) cyc_mod_chr_poke((uint16_t)a, Q1.chr[a]);
    }
    Q1.dirty_nt = Q1.dirty_chr = 0;
    s_chr_lo = 0x2000; s_chr_hi = 0;
}
static void present(void)
{
    for (int i = 0; i < 256; ++i) W(0x0200 + i, Q1.oam[i]);
    for (int i = 0; i < 32; ++i) W(0x0360 + i, Q1.pal[i]);
    W(0x46, 1);
    W(0x48, 0);
    W(M_F7, Q1.sx); W(M_F9, Q1.sy); W(M_SX, 0); W(M_SY, 0); W(M_F4, 0);
    W(M_F8, Q1.ctrl & 1);
    W(M_FA, (Q1.ctrl >> 1) & 1);
    W(M_FC, (Q1.ctrl & 0xFC) | 0x80);
    W(M_FB, 0);                                          /* MM1: vertical mirroring */
    W(M_FD, Q1.mask);
    Q1.frames++;
}
static void flush_sounds(void)
{
    if (R(0xDC) != 0xFF) return;                         /* MM6's own request goes first */
    for (int i = 0; i < Q1.nsnd; ++i) mm6_music_mm1_scene(Q1.snd[i]);
    Q1.nsnd = 0;
}

/* ---- the host: MM6's castle-map screen -------------------------------------------------------- */
static void ram_init(void)
{
    memset(Q1.ram, 0, sizeof Q1.ram);
    memset(Q1.ram + OAM, 0xF8, 256);
    W1(Z_CTRL, 0x90); W1(Z_MASK, 0x1E);
    memset(Q1.pal, 0x0F, sizeof Q1.pal);
    memset(Q1.oam, 0xF8, sizeof Q1.oam);
    Q1.mask = 0x1E; Q1.ctrl = 0x90;
    Q1.dirty_nt = Q1.dirty_chr = 1;
    s_chr_lo = 0; s_chr_hi = 0x2000;
}

int mm6_scene1_begin(int scene, int arg)
{
    if (!s_on || !mm6_crossover_mm1() || scene < MM6_SCENE1_INTRO || scene > MM6_SCENE1_ENDING) return 0;
    memset(&Q1, 0, sizeof Q1);
    Q1.phase = M1_PENDING;
    Q1.scene = (uint8_t)scene;
    Q1.arg = (uint8_t)arg;
    if (dbg()) fprintf(stderr, "[scene1] scene %d (%02X) pending\n", scene, arg);
    return 1;
}

int mm6_scene1_on_map(void)
{
    if (Q1.phase != M1_PENDING || cyc_mod_isolated() || !mm6_crossover_mm1()) return 0;
    uint8_t sc = Q1.scene, arg = Q1.arg;
    memset(&Q1, 0, sizeof Q1);
    Q1.scene = sc; Q1.arg = arg;
    for (unsigned i = 0; i < 9; ++i) Q1.saved[i] = R(k_saved[i]);
    ram_init();
    Q1.phase = M1_RUN;
    if (sc == MM6_SCENE1_ENDING) m1_ending_start();
    else {
        select_screen();
        W1(Z_STAGE, 6);
        W1(Z_BANK, 6);
        W1(0x5D, 0x7E);                                  /* weapons_owned: the six */
        const char *fc = getenv("MM6_SCENE1_FC");        /* QA: MM1's frame_counter at START */
        W1(Z_FRAME, fc && *fc ? (uint8_t)strtol(fc, NULL, 0) : R(0x92));
        if (sc == MM6_SCENE1_SAUCER) {                   /* the intro's end state, not shown */
            Q1.scene = MM6_SCENE1_INTRO;
            for (int i = 0; i < 2000 && !(Q1.arg & SC_INTRO_DONE); ++i) { script(); if (!(Q1.arg & SC_INTRO_DONE)) m1_nmi(); }
            Q1.nsnd = 0;
            m1_snd(0x02);                                /* the intro's music */
            Q1.scene = MM6_SCENE1_SAUCER;
        }
    }
    W(M_FD, 0);
    cyc_mod_io_write(0x2001, 0);
    W(0xDC, 0x1A);                                       /* MM6: its silent track */
    if (dbg()) fprintf(stderr, "[scene1] scene %d starts\n", sc);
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
    for (unsigned i = 0; i < 9; ++i) W(k_saved[i], Q1.saved[i]);
    for (int i = 0; i < 256; ++i) W(0x0200 + i, 0xF8);
    W(M_FD, 0);
    W(0x48, 0x50);                                       /* the NMI turns rendering off */
    mm6_music_mm1_scene(0xFF);                           /* the next screen starts its own music */
    if (dbg()) fprintf(stderr, "[scene1] scene %d done after %u frames\n", Q1.scene, Q1.frames);
}

int mm6_scene1_on_wait(void)
{
    if (Q1.phase != M1_RUN || cyc_mod_isolated()) return 0;
    CycModRegs r;
    cyc_mod_regs(&r);
    uint16_t lo = (uint16_t)(0x0100 + (uint8_t)(r.s + 1)), hi = (uint16_t)(0x0100 + (uint8_t)(r.s + 2));
    if ((R(lo) | R(hi) << 8) != 0xBB53) return 0;
    flush_sounds();
    if (!Q1.fin) {
        Q1.pad = R(0x42);
        if (Q1.scene == MM6_SCENE1_ENDING) m1_ending_step(); else script();
    }
    if (Q1.fin) {                                        /* MM1 turns the screen off here: so does MM6's next NMI */
        end_scene();
        cyc_mod_io_write(0x2001, 0);
        Q1.phase = Q1.scene == MM6_SCENE1_ENDING ? M1_SELECT : M1_OFF;
        W(lo, 0x9D); W(hi, 0xBB);                        /* after the wait: BB9E RTS */
    } else {
        m1_nmi();
        present();
        flush_sounds();
        W(lo, 0x4E); W(hi, 0xBB);                        /* after the wait: BB4F again */
        cyc_mod_io_write(0x2001, Q1.mask);
        if (dbg() > 1) fprintf(stderr, "[scene1] frame %u pc %u\n", Q1.frames, Q1.pc);
    }
    r.a = 1;
    cyc_mod_set_regs(&r);
    return 1;
}

/* 3E:CDC0 after the ending: MM6's stage select (CD41) on the MM1 page */
int mm6_scene1_on_select(void)
{
    if (Q1.phase != M1_SELECT || cyc_mod_isolated()) return 0;
    memset(&Q1, 0, sizeof Q1);
    W(0x51, 0);
    mm6_select_show_game(1);
    mm6_save_write();
    CycModRegs r;
    cyc_mod_regs(&r);
    uint8_t s = (uint8_t)(r.s - 2);                      /* push $CD40: the RTS goes to CD41 */
    W(0x0100 + (uint8_t)(s + 1), 0x40);
    W(0x0100 + (uint8_t)(s + 2), 0xCD);
    r.s = s;
    cyc_mod_set_regs(&r);
    if (dbg()) fprintf(stderr, "[scene1] back to the stage select\n");
    return 1;
}

int mm6_scene1_active(void) { return Q1.phase == M1_RUN; }
/* mm6_skip.c: A held 3 s during the ending; now = 1 ends it as START on its last screen does */
int mm6_scene1_skip_ending(int now)
{
    if (Q1.phase != M1_RUN || Q1.scene != MM6_SCENE1_ENDING || Q1.fin) return 0;
    if (now) Q1.fin = 1;
    return 1;
}
int mm6_scene1_wanted(void) { return s_on; }

/* ---- the select page's centre cell -------------------------------------------------------------
 * MM1's stage select (stage_select_main) draws, once the six weapon bits are set, a seventh box in
 * its centre: box 6 at $BE87[6], the frame-and-face pattern $BE3F (6 x 6 tiles: the frame around
 * Wily's face, BG tiles $30-$3F), the attribute pair $88 / $22 at $23xx ($BE95[6] + 8) and $CC / $33
 * at $23CC, palette $BDAB with its BG half $BDDB (Guts Man's bit), CHR the common set. Before the six
 * the centre is empty and MM1 has no picture for a cleared castle. On MM6's select page the 4 x 4
 * face tiles (inside the frame; MM6 draws its own cell frame) go into the centre cell: its 16 BG
 * tiles take the tile numbers MM6's own centre picture uses there; each 16x16 block takes the page
 * palette (0-3) that draws it best, the nearest colour of it (as C4's MM4 centre, mm6_scene4.c). */
static int s_pic_ok;                                     /* computed once from the ROM (no state) */
static uint8_t s_pic[32][32];                            /* NES colour per pixel */
static void build_pic(void)
{
    if (s_pic_ok || !mm6_crossover_mm1()) return;
    static M1 save;                                      /* the builder writes Q1: borrow it */
    memcpy(&save, &Q1, sizeof save);
    unsigned lo = s_chr_lo, hi = s_chr_hi;
    select_screen();
    unsigned a = b6(A_BOX_ADDR + 12) | b6(A_BOX_ADDR + 13) << 8;
    for (int row = 0; row < 4; ++row)
        for (int col = 0; col < 4; ++col) {
            unsigned t = a + (row + 1) * 32 + col + 1, r = ((t - 0x2000) >> 5) & 31, c = t & 31;
            uint8_t v = m1_ppu_read(t), at = m1_ppu_read(0x23C0 + (r / 4) * 8 + c / 4);
            int sel = (at >> (((r % 4) / 2) * 4 + ((c % 4) / 2) * 2)) & 3;
            const uint8_t *tile = Q1.chr + 0x1000 + v * 16;   /* PPUCTRL $10: BG at $1000 */
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 8; ++x) {
                    int ci = (tile[y] >> (7 - x) & 1) | (tile[8 + y] >> (7 - x) & 1) << 1;
                    s_pic[row * 8 + y][col * 8 + x] = Q1.pal[ci ? sel * 4 + ci : 0] & 0x3F;
                }
        }
    memcpy(&Q1, &save, sizeof Q1);
    s_chr_lo = lo; s_chr_hi = hi;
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
/* The centre cell's 16 BG tile ids for a picture (shared with mm6_scene4.c). MM6's centre art uses ids
 * $4C + $10 * row + col except two blanks: row 3, cols 1-2 are tile $00, the blank every empty cell and
 * the frame's insides use. A picture drawn into those would show in every empty cell, so an id used
 * anywhere else on the screen (or twice in the centre) becomes its art-block id ($4C + $10r + c, MM6's own
 * tile there, unused on the screen) in the nametable. mm6_select.c puts MM6's centre ids back from its
 * saved nametable on the other pages; centre_restore() puts back MM6's CHR of whatever ids are shown. */
int mm6_select_centre_ids(uint8_t ids[4][4])
{
    size_t len;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x400) return 0;
    uint16_t used[256] = {0};
    for (int i = 0; i < 0x3C0; ++i) used[ci[i]]++;
    uint8_t base = ci[12 * 32 + 14];
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) {
            uint8_t id = ci[(12 + r) * 32 + 14 + c], nat = (uint8_t)(base + r * 16 + c);
            if (used[id] > 1 && id != nat && !used[nat]) {
                cyc_mod_ciram_upload((size_t)((12 + r) * 32 + 14 + c), &nat, 1);
                id = nat;
            }
            ids[r][c] = id;
        }
    return 1;
}
static int pic_draw(void)
{
    build_pic();
    if (!s_pic_ok) return 0;
    size_t len;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x400) return 0;
    uint8_t pal[32];
    for (int i = 0; i < 32; ++i) pal[i] = R(0x360 + i);
    uint8_t ids[4][4], tiles[16][16], blockpal[4];
    if (!mm6_select_centre_ids(ids)) return 0;
    memset(tiles, 0, sizeof tiles);
    for (int q = 0; q < 4; ++q) {
        long best = -1; int bp = 0;
        for (int p = 0; p < 4; ++p) {                    /* colour 0 is the page backdrop: all 4 colours */
            long e = 0;
            for (int y = (q / 2) * 16; y < (q / 2) * 16 + 16; ++y)
                for (int x = (q % 2) * 16; x < (q % 2) * 16 + 16; ++x) {
                    int m = -1;
                    for (int c = 0; c < 4; ++c) { int d = rgb_dist(s_pic[y][x], pal[c ? p * 4 + c : 0]); if (m < 0 || d < m) m = d; }
                    e += m;
                }
            if (best < 0 || e < best) { best = e; bp = p; }
        }
        blockpal[q] = (uint8_t)bp;
        for (int y = (q / 2) * 16; y < (q / 2) * 16 + 16; ++y)
            for (int x = (q % 2) * 16; x < (q % 2) * 16 + 16; ++x) {
                int m = -1, v = 0;
                for (int c = 0; c < 4; ++c) { int d = rgb_dist(s_pic[y][x], pal[c ? bp * 4 + c : 0]); if (m < 0 || d < m) { m = d; v = c; } }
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
    if (dbg()) fprintf(stderr, "[scene1] centre: Wily box face, tiles %02X.. pal %d%d%d%d\n", ids[0][0], blockpal[0], blockpal[1], blockpal[2], blockpal[3]);
    return 1;
}
/* MM6's own centre tiles back (another page): MM6's select art, gfx set $8A in PRG bank $11 at $22000,
 * as mm6_scene4.c's centre_restore */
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
/* state 0 closed: MM1 shows nothing there (0: the select's own centre); 1 open and 2 cleared: the
 * Wily box's face (MM1 has no picture for a cleared castle); -1: MM6's centre tiles back. */
int mm6_scene1_centre_draw(int state)
{
    if (state == -1) { if (s_on) centre_restore(); return 0; }
    if (state < 1 || state > 2 || !s_on || !mm6_crossover_mm1()) return 0;
    return pic_draw();
}
/* each select frame on the MM1 page with the centre open: MM6's own centre sprites (its Mega Man
 * face: tiles 0-6 inside the centre cell) hidden; the cell shows MM1's picture. */
void mm6_scene1_centre_sprites(void)
{
    if (!s_on || !s_pic_ok) return;
    for (int i = 0; i < 64; ++i) {
        uint16_t o = (uint16_t)(0x200 + i * 4);
        uint8_t y = R(o), t = R(o + 1), x = R(o + 3);
        if (t <= 6 && y >= 0x5F && y < 0x80 && x >= 0x70 && x < 0x90) W(o, 0xF8);
    }
}

/* QA: MM6_SCENE1=intro | saucer | ending plays that scene MM6_SCENE1_AT frames (default 2400) into the
 * run, from a crossover stage ($F0 = 4: MM6's castle-map screen, then the stage again / the select).
 * Called every frame_end. */
void mm6_scene1_frame(uint32_t frame)
{
    frame_end();
    static int done;
    const char *e = getenv("MM6_SCENE1");
    if (done || !e || !*e || !s_on || cyc_mod_isolated() || Q1.phase != M1_OFF) return;
    const char *at = getenv("MM6_SCENE1_AT");
    if (frame < (uint32_t)(at ? atoi(at) : 2400) || mm6_crossover_current() < 0 || R(0xF0) != 0) return;
    int sc = !strcmp(e, "intro") ? MM6_SCENE1_INTRO : !strcmp(e, "saucer") ? MM6_SCENE1_SAUCER :
             !strcmp(e, "ending") ? MM6_SCENE1_ENDING : 0;
    done = 1;
    if (sc && mm6_scene1_begin(sc, 0)) { W(0xF0, 4); fprintf(stderr, "[scene1] QA: scene %s at frame %u\n", e, frame); }
}

/* ---- savestate --------------------------------------------------------------------------------- */
static int ss_get(uint8_t *out, int cap)
{
    uint32_t fp = SCRIPT_FINGERPRINT;
    if (cap < (int)(sizeof Q1 + 4)) return -1;
    memcpy(out, &fp, 4);
    memcpy(out + 4, &Q1, sizeof Q1);
    return (int)(sizeof Q1 + 4);
}
static int ss_valid(const uint8_t *in, int len)
{
    uint32_t fp = SCRIPT_FINGERPRINT;
    if (!len) return 1;
    return in && len == (int)(sizeof Q1 + 4) && !memcmp(in, &fp, 4) && in[4 + offsetof(M1, phase)] <= M1_SELECT;
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&Q1, in + 4, sizeof Q1); else memset(&Q1, 0, sizeof Q1);
    Q1.dirty_nt = Q1.dirty_chr = 1;                      /* CIRAM / CHR RAM are restored with the machine */
    s_chr_lo = 0; s_chr_hi = 0x2000;
    return 1;
}

/* 3F:E41C from MM6's stage loop (return 3E:CD58): $F3 of the last stage frame. Not saved: only the
 * picture's left column depends on it, for at most the 2 frames after a load. */
static uint8_t s_stage_frame, s_stage_seen;
static int on_stage_frame(uint16_t addr)
{
    (void)addr;
    if (cyc_mod_isolated()) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    if (R(0x0101 + r.s) == 0x58 && R(0x0102 + r.s) == 0xCD) { s_stage_frame = R(0xF3); s_stage_seen = 1; }
    return 0;
}

/* 3E:C081, in MM6's NMI just after its PPUMASK store ($FD & $F9: the left 8 px clipped). While an MM1 /
 * MM2 / MM3 / MM4 scene runs (MM2's ending too), PPUMASK = $FD, the scene's own mask (present() wrote it), so it holds from line 0
 * (from the frame wait it would land ~5 lines into the picture). The last intro frame: MM1 turns the
 * screen off before the picture (select_exit), so 0. In an MM1 or MM2 crossover stage, the left
 * column shown too (mm6_crossover_left_column: those games never clipped it). Nothing otherwise. */
static int on_nmi_mask(uint16_t addr)
{
    (void)addr;
    if (cyc_mod_isolated()) return 0;
    if (Q1.phase == M1_RUN) cyc_mod_io_write(0x2001, Q1.dark ? 0 : R(M_FD));
    else if (mm6_scene2_active()) cyc_mod_io_write(0x2001, R(M_FD));   /* MM2 (scenes, ending), MM3, MM4 */
    else if ((R(M_FD) & 0x18) && s_stage_seen && (uint8_t)(R(0xF3) - s_stage_frame) <= 2 && mm6_crossover_left_column())
        cyc_mod_io_write(0x2001, R(M_FD) | 0x06);   /* the stage loop ran this frame or just before */
    return 0;
}

void mm6_scene1_enable(int on)
{
    s_on = on != 0 && !(getenv("MM6_SCENE1_OFF") && *getenv("MM6_SCENE1_OFF"));   /* QA: regressions without it */
    if (!s_on) memset(&Q1, 0, sizeof Q1);
}
void mm6_scene1_register(void)
{
    static int done;
    if (done) return;
    done = 1;
    nes_mod_register_function_entry_plugin("mm6.scene1.mask", 0xC081, on_nmi_mask);
    nes_mod_set_function_hook_enabled("mm6.scene1.mask", 1);   /* a no-op unless a crossover scene runs */
    nes_mod_register_function_entry_plugin("mm6.left.stage-frame", 0xE41C, on_stage_frame);
    nes_mod_set_function_hook_enabled("mm6.left.stage-frame", 1);
    nes_mod_register_savestate_hook("mm6.scene1", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.scene1", ss_valid);
}
NES_MOD_CONSTRUCTOR(register_mm6_scene1) { mm6_scene1_register(); }
