/* A second BG layer for MM4's IRQ-split set pieces, on MM6's own split
 * machinery (mm6_layer4.h; notes: tools/crossover/enemies/MM6_OBJECT_NOTES.md
 * section 10).
 *
 * MM6's split RAM (3E:C04C NMI, 3E:C14C IRQ):
 *   $F4    IRQ on (NMI: STA $E000,Y with Y = $F4); also read by the terrain
 *          probe (3E:DA11): in stage slot 0 (the crossover's) it applies
 *          Blizzard Man's offset $067B to probes at y $38-$BF and reports air
 *          at $38-$3F + $067B. Our hook skips that while a layer is shown.
 *   $0672  first IRQ line (latch); the NMI runs the sound driver only when
 *          $F4 = 0 or $0672 >= $70 (else the first handler does).
 *   $0677  first handler index (copied to $0676; +1 per IRQ).
 *   $069C  added to the NMI's y scroll ($F9).
 *   $F8    ORed into the NMI's PPUCTRL: 2 selects nametable $2800 (the layer)
 *          while the stage is in $2000 ($FA bit 0 = 0). Read elsewhere only by
 *          the pause screen (38:927F, saved and restored) and rush adaptor
 *          IRQs (not used in the crossover).
 * The request is applied at frame_end (before the NMI) and the probe hook
 * clears $F4 again during the frame, so every NMI (a lag frame's too) sees
 * the split and no probe sees Blizzard's offset. */
#include "mm6_layer4.h"
#include "mm6_crossover.h"
#include "mm6_crossover5.h"   /* [F5] mm6_crossover_mm5 */
#include "mm6_set5.h"   /* [H5] */
#include "mm6_wily5h.h"   /* [G2] */
#include "cyc_mod.h"
#include "cyc_core.h"
#include "cyc_ring.h"   /* trace only: the frame number */
#include "mod_savestate.h"
#include "mod_function_hooks.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))

typedef struct {
    uint8_t asked, ask_k;            /* a request this frame (stage k) */
    uint8_t top, y, irq, line, snd;  /* the request */
    int16_t screen;
    uint8_t shown, k;                /* applied at the last frame_end */
    uint8_t s_top, s_y, s_irq, s_line, s_snd;   /* what we wrote */
} Layer;
static Layer S;
static Mm6x4LayerProbe s_probe[32];   /* [F5] crossover stages 16-31 (MM4 and MM5); [S4] 16-23: MM4's endgame 55-62; [S5] 24-31: MM5's 68-75 */
/* [S4] index of k in s_probe and screen_nt's stage number: 0-15 = k 16-31, 16-23 = the MM4 endgame (MM4 stage s - 8),
 * [S5] 24-31 = the MM5 endgame (MM5 stage s - 16) */
static int pix(int k) { return k >= 16 && k <= 31 ? k - 16 : mm6x_is_mm4x(k) ? 16 + k - MM6X_MM4X_FIRST : mm6x_is_mm5x(k) ? 24 + k - MM6X_MM5X_FIRST : -1; }
/* [R] the optional fields (own savestate record "mm6.layer4r"): request, then
 * what frame_end applied (the IRQ hook reads the applied ones) */
typedef struct { int8_t row; uint8_t irq2, next; uint8_t s_irq2; uint8_t head_rows, head, miss; } LayerR;
static LayerR S2;
/* [S] mod-written splits (own savestate record "mm6.layer4s"): the request, what frame_end
 * applied, and the IRQ in flight (set by the dispatch hook, used by the hook in handler $03) */
typedef struct { uint8_t n; Mm6x4Split sp[MM6X4_SPLITS]; uint8_t s_n; Mm6x4Split s_sp[MM6X4_SPLITS]; uint8_t cur, cur_on; } LayerS;
static LayerS S3;
/* [T] the top part's x (own savestate record "mm6.layer4t"): the request, and the $069D offset
 * frame_end wrote (s_on: written) */
typedef struct { uint8_t on, x; uint8_t s_on, s_off, s_x; } LayerT;
static LayerT S4;

void mm6x4_layer(int k, const Mm6x4Layer *l)
{
    if (((k < 16 || k > 31) && !mm6x_is_mm4x(k) && !mm6x_is_mm5x(k) && !mm6x_is_wily2(k) && !mm6x_is_wily3(k) && !mm6x_is_doc3(k) && !mm6x_is_wily1(k)) || !l || cyc_mod_isolated()) return;   /* [B1c] MM1 Wily 4's machine */   /* [H3] Docs: the Giant Met */   /* [F5] 24-31: MM5; [B] MM2 Wily (screen -1); [W3b] MM3 Wily */
    S.asked = 1; S.ask_k = (uint8_t)k;
    S.top = l->top ? 1 : 0; S.y = l->y; S.irq = l->irq; S.line = l->line; S.snd = l->snd ? 1 : 0; S.screen = l->screen;
    S2.row = l->row; S2.irq2 = l->irq2; S2.next = l->next; S2.head_rows = l->head_rows; S2.head = l->head;
    S4.on = l->topx ? 1 : 0; S4.x = l->top_x;   /* [T] */
    /* [S] */
    S3.n = 0;
    if (l->nsplit && l->nsplit <= MM6X4_SPLITS) {
        int ok = 1;
        for (int i = 0; i < l->nsplit; ++i) {
            const Mm6x4Split *p = &l->split[i];
            if (p->line < 3 || p->line > 238 || p->y > 239 || (i && p->line < l->split[i - 1].line + 2)) ok = 0;
        }
        if (ok) { S3.n = l->nsplit; memcpy(S3.sp, l->split, sizeof S3.sp); S.snd = 0; S.irq = MM6_IRQ_A_ROW24; S.line = (uint8_t)(l->split[0].line - 1); }
        else {
            if (getenv("MM6_LAYER_TRACE")) fprintf(stderr, "[layer4] bad splits n %d: %d/%d %d/%d\n", l->nsplit, l->split[0].line, l->split[0].y, l->split[1].line, l->split[1].y);
            S.asked = 0; return;
        }
    }
}
void mm6x4_layer_probe(int k, Mm6x4LayerProbe fn) { if (pix(k) >= 0) s_probe[pix(k)] = fn; }
static Mm6x4LayerCell s_cell[32];   /* [D5b] */
static Mm6x4LayerVer s_ver[32];     /* [D5b] */
void mm6x4_layer_cells(int k, Mm6x4LayerCell cell, Mm6x4LayerVer ver) { if (pix(k) >= 0) { s_cell[pix(k)] = cell; s_ver[pix(k)] = ver; } }   /* [D5b] */
int mm6x4_layer_shown(void) { return S.shown; }
/* [D] */
int mm6x4_layer_y(int k, int x, int y)
{
    if (!S.shown || S.k != k || pix(k) < 0 || !s_probe[pix(k)]) return y;
    return s_probe[pix(k)](x, y);
}

/* MM4 screen `screen` of stage s (bank $20 | s at $A000: $B500 layout, $A900
 * 32x32 blocks, $A500 metatiles, $A000-$A3FF tiles, $A400 palette) as a
 * nametable (960 tiles + 64 attribute bytes); [R] tile row r at nametable row
 * r + row (uncovered rows: metatile 0; a quadrant takes its upper row's palette), its
 * rows 0..head_rows-1 from screen head */
static int screen_nt(int s, int screen, int row, int head_rows, int head, uint8_t nt[0x400])
{
    /* [F5] s 8-15 = MM5 stage s - 8 (bank s - 8 at $A000: $A900 layout, $B600 blocks, $B200
     * metatiles, $AD00-$B0FF tiles, $B100 palette; screens 0-95) */
    int mm5 = (s >= 8 && s < 16) || (s >= 24 && s < 32);   /* [S4] s 16-23: MM4 stage s - 8 (the endgame); [S5] 24-31: MM5 stage s - 16 */
    const uint8_t *p = mm5 ? mm6_crossover_mm5() : mm6_crossover_mm4();
    int last = mm5 ? 95 : 63, s5 = s >= 24 ? s - 16 : s - 8;
    if (!p || s < 0 || s > 31 || screen < 0 || screen > last || head < 0 || head > last) return 0;
    const uint8_t *b = p + (mm5 ? (unsigned)s5 : (unsigned)(0x20 | (s >= 16 ? s - 8 : s))) * 0x2000u;
    /* [S5] MM5: the layout from the stage bank, the rest from its block bank (F:$D4C2; W3's arenas F:$D793) */
    const uint8_t *tb = mm5 && mm6x5_block_bank(s5, screen) >= 0 ? p + (unsigned)mm6x5_block_bank(s5, screen) * 0x2000u : b;
    const uint8_t *hb = mm5 && mm6x5_block_bank(s5, head) >= 0 ? p + (unsigned)mm6x5_block_bank(s5, head) * 0x2000u : b;
    const unsigned o_lay = mm5 ? 0x0900u : 0x1500u, o_blk = mm5 ? 0x1600u : 0x0900u,
                   o_mt = mm5 ? 0x1200u : 0x0500u, o_tile = mm5 ? 0x0D00u : 0u, o_pal = mm5 ? 0x1100u : 0x0400u;
    memset(nt, 0, 0x400);
    for (int r = 0; r < 30; ++r) {
        int sr = r - row, empty = sr < 0 || sr >= 30;
        unsigned scr = (unsigned)(sr < head_rows ? head : screen);
        for (int x16 = 0; x16 < 16; ++x16) {
            int y16 = sr >> 1;
            uint8_t mt = 0;
            if (!empty) {
                const uint8_t *q = sr < head_rows ? hb : tb;
                uint8_t blk = q[o_blk + b[o_lay + scr] * 64u + (unsigned)(y16 >> 1) * 8u + (unsigned)(x16 >> 1)];
                mt = q[o_mt + blk * 4u + (unsigned)(y16 & 1) * 2u + (unsigned)(x16 & 1)];
                if (s_cell[s]) mt = (uint8_t)s_cell[s]((int)scr, x16, y16, mt);   /* [D5b] */
            }
            const uint8_t *q = !empty && sr < head_rows ? hb : tb;
            int ty = empty ? 0 : (sr & 1);
            for (int t = 0; t < 2; ++t) nt[r * 32 + x16 * 2 + t] = q[o_tile + 0x100u * (unsigned)(ty * 2 + t) + mt];
            if (r & 1) continue;                          /* the quadrant's upper row decides */
            int sh = ((r & 2) ? 4 : 0) | ((x16 & 1) ? 2 : 0);
            nt[0x3C0 + (r >> 2) * 8 + (x16 >> 1)] |= (uint8_t)((q[o_pal + mt] & 3) << sh);
        }
    }
    return 1;
}
/* the layer nametable (CIRAM $400) holds the screen: upload what differs */
static void draw(int s, int screen, int row, int head_rows, int head)
{
    static uint8_t img[0x400];
    static int img_s = -1, img_screen = -1, img_row = 0, img_hr = 0, img_head = 0, img_ver = 0;
    if (screen < 0) return;
    int ver = s >= 0 && s < 32 && s_ver[s] ? s_ver[s]() : 0;   /* [D5b] */
    if (img_s != s || img_screen != screen || img_row != row || img_hr != head_rows || img_head != head || img_ver != ver) {
        if (!screen_nt(s, screen, row, head_rows, head, img)) return;
        img_s = s; img_screen = screen; img_row = row; img_hr = head_rows; img_head = head; img_ver = ver;
    }
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800) return;
    for (int i = 0; i < 0x400;) {
        if (ci[0x400 + i] == img[i]) { ++i; continue; }
        int j = i;
        while (j < 0x400 && ci[0x400 + j] != img[j]) ++j;
        cyc_mod_ciram_upload(0x400u + (size_t)i, img + i, (size_t)(j - i));
        i = j;
    }
}

/* MM6_LAYER_TRACE: the lines of the picture just drawn around the request's splits (v at dot 1 of
 * the line: coarse x is two tiles on) */
static void trace_lines(void)
{
    const CycLine *ln = cyc_frame_lines();
    if (!ln) return;
    int at[MM6X4_SPLITS + 1], n = 0;
    if (S3.n) for (int i = 0; i < S3.n; ++i) at[n++] = S3.sp[i].line;
    else at[n++] = S.line + 1;
    static unsigned long long frames;   /* trace only */
    fprintf(stderr, "[layer4] f%llu F7=%02X", ++frames, R(0xF7));
    for (int i = 0; i < n; ++i)
        for (int l = at[i] - 2; l <= at[i] + 1; ++l) {
            if (l < 0 || l > 239) continue;
            unsigned v = ln[l].v;
            fprintf(stderr, " %d:nt%u y%u x%u", l, (v >> 10) & 3, ((v >> 5) & 31) * 8 + (v >> 12 & 7),
                    ((((v & 31) - 2) & 31) * 8 + ln[l].fine_x) & 255);
        }
    fprintf(stderr, "\n");
}

/* MM6_LAYER_TRACE: did the picture just drawn show the splits frame_end applied before it? (S3
 * chains: each split's line shows its nametable / row / fixed x; MM6 chains: the rows break at the
 * first IRQ; [T] the top part's x). "MISS" lines; MM6_LAYER_TRACE=2 adds the frame's 240 lines. */
static void check_lines(void)
{
    const CycLine *ln = cyc_frame_lines();
    if (!ln || !S.shown) return;
    int bad = -1;
    if (S4.s_on) {
        int end = S3.s_n ? S3.s_sp[0].line : S.s_line + 1;
        for (int l = 0; l < end && l < 240 && bad < 0; l += 7)
            if ((((((ln[l].v & 31) - 2) & 31) * 8 + ln[l].fine_x) & 255) != S4.s_x) bad = 9;   /* 9: the top part */
    }
    if (S3.s_n) {
        for (int i = 0; i < S3.s_n && bad < 0; ++i) {
            const Mm6x4Split *p = &S3.s_sp[i];
            unsigned v = ln[p->line].v, nt = ((v >> 10) & 3) ^ ((v & 31) < 2), y = ((v >> 5) & 31) * 8 + (v >> 12 & 7);
            unsigned x = ((((v & 31) - 2) & 31) * 8 + ln[p->line].fine_x) & 255;
            if (nt != (p->layer ? 2u : 0u) || y != p->y || (!p->cam && x != p->x)) bad = i;
        }
    } else if (S.s_line >= 1 && S.s_line + 2 < 240) {
        unsigned a = ln[S.s_line - 1].v, b = ln[S.s_line + 2].v;
        unsigned ya = ((a >> 5) & 31) * 8 + (a >> 12 & 7), yb = ((b >> 5) & 31) * 8 + (b >> 12 & 7);
        if (((a >> 10) & 3) == ((b >> 10) & 3) && yb == ya + 3) bad = 0;
    }
    if (bad >= 0) {
        fprintf(stderr, "[layer4] MISS frame %u split %d F4=%02X 0672=%02X 0677=%02X 0676=%02X\n", (unsigned)cyc_ring_frame, bad, R(0xF4), R(0x0672), R(0x0677), R(0x0676));
        if (getenv("MM6_LAYER_TRACE")[0] == '2')
            for (int l = 0; l < 240; ++l) {
                unsigned v = ln[l].v;
                fprintf(stderr, "[layer4]   %d:nt%u y%u x%u\n", l, ((v >> 10) & 3) ^ ((v & 31) < 2), ((v >> 5) & 31) * 8 + (v >> 12 & 7),
                        ((((v & 31) - 2) & 31) * 8 + ln[l].fine_x) & 255);
            }
    }
}
/* [T] the top part's x: MM6's NMI scrolls by $F7 + $069D (MM6 itself leaves $069D at 0) */
static void top_x(int on)
{
    if (on) {
        S4.s_off = (uint8_t)(S4.x - R(0xF7)); S4.s_on = 1; S4.s_x = S4.x;
        W(0x069D, S4.s_off);
    } else if (S4.s_on) {
        if (R(0x069D) == S4.s_off) W(0x069D, 0);
        S4.s_on = 0;
    }
}
static void release(void)
{
    top_x(0);
    if (!S.shown) return;
    if (R(0xF8) == 2 && S.s_top) W(0xF8, 0);
    if (R(0x069C) == S.s_y) W(0x069C, 0);
    if (R(0x0677) == S.s_irq) { W(0xF4, 0); W(0x0677, 0); W(0x0672, 0); }
    S.shown = 0;
    S3.s_n = 0; S3.cur_on = 0;
}
/* frame_end: the request goes to MM6's split RAM for the coming NMI */
void mm6x4_layer_frame(int k)
{
    if (cyc_mod_isolated()) return;
    if (getenv("MM6_LAYER_TRACE")) check_lines();
    /* [R] frame_end comes every video frame: in a lag frame (MM6's logic still running, its
     * NMI takes the short path) nobody has asked yet, so the last request is kept once */
    int asked = S.asked ? S.ask_k == k : S.shown && S.k == k && !S2.miss;
    S2.miss = S.asked ? 0 : 1;
    int ok = asked && !(getenv("MM6_LAYER_OFF") && *getenv("MM6_LAYER_OFF")) && mm6_crossover_current() == k && R(0x51) == 0 && !(R(0xFA) & 1) && R(0xF9) == 0;
    if (!ok && getenv("MM6_LAYER_TRACE")) fprintf(stderr, "[layer4] off: ring %u asked %d k %d cur %d 51=%02X FA=%02X F9=%02X\n", (unsigned)cyc_ring_frame, asked, k, mm6_crossover_current(), R(0x51), R(0xFA), R(0xF9));
    S.asked = 0;
    if (!ok) { release(); return; }
    draw(mm6x_is_mm4x(k) || mm6x_is_mm5x(k) ? pix(k) : k - 16, S.screen, S2.row, S2.head_rows, S2.head);   /* [S4] */
    W(0xF8, S.top ? 2 : 0);
    W(0x069C, S.y);
    W(0x0677, S.irq);
    W(0x0672, S.line);
    top_x(S4.on);
    S3.s_n = S3.n; memcpy(S3.s_sp, S3.sp, sizeof S3.sp); S3.cur_on = 0;   /* [S] */
    if (!S3.n && S2.next && S.irq == MM6_IRQ_B_ROW7) W(0x0673, S2.next);    /* [R] */
    if (!S3.n && S2.next && S.irq == MM6_IRQ_A_ROW7) W(0x0674, S2.next);
    S2.s_irq2 = S3.n ? 0 : S2.irq2;
    if (getenv("MM6_LAYER_TRACE")) trace_lines();
    W(0xF4, 1);
    S.shown = 1; S.k = (uint8_t)k;
    S.s_top = S.top; S.s_y = S.y; S.s_irq = S.irq; S.s_line = S.line; S.s_snd = S.snd;
}

/* 3E:DA11 (LDA $F4 in the terrain probe; $4D/$4F = x, $4E = y): our split is
 * not Blizzard Man's, then the owner's rule. Handled = the probe returns here
 * with nothing found (as MM6's own RTS at 3E:DA32). */
static const Mm6x4ExtSplit *ext_splits(int *n);   /* [H3] below */
static int on_probe(uint16_t addr)
{
    (void)addr;
    if (mm6_set5_probe()) return 1;   /* [H5] Dark Man 3's snake blocks: solid cells */
    if (mm6_wily5h_probe()) return 1;   /* [G2] Wily 3's open exit capsule: solid cells */
    int en;
    if (!S.shown && R(0xF4) && ext_splits(&en)) { W(0xF4, 0); return 0; }   /* [H3] an outside owner's splits in play */
    if (!S.shown || mm6_crossover_current() != S.k || cyc_mod_isolated()) return 0;
    if (R(0xF4)) W(0xF4, 0);
    Mm6x4LayerProbe fn = pix(S.k) >= 0 ? s_probe[pix(S.k)] : NULL;   /* [B] (Wily: none) */
    if (!fn) return 0;
    int y = R(0x4E), r = fn(R(0x4F) << 8 | R(0x4D), y);
    if (r < 0) return 1;
    if (r >= 256) { W(0x4F, (uint8_t)(R(0x4F) + (r >> 8))); r &= 255; }   /* [D5b] another page */
    if (r != y) W(0x4E, r);
    return 0;
}
/* 3E:C0A9 (the NMI's sound decision, after it armed the IRQ): the chain runs
 * the sound driver, so the NMI does not (first line read as < $70; the latch
 * is already written, and frame_end writes $0672 again).
 * [S] A mod-written chain's handlers never run it, so the NMI does, and the
 * NMI lets the IRQ in while it does (CLI: the I flag the NMI entry set is
 * cleared; RTI restores the program's). Without that the NMI's tail (the
 * sound driver, then the RNG) holds every IRQ until RTI: a frame whose NMI
 * also uploads a column, or whose driver starts a sound effect, ran past the
 * first split's line, the first IRQ came that much late and the whole chain
 * with it (the top part went on down the screen). MM6 avoids it its own way
 * (a first IRQ above line $70 runs the driver in the chain), which a chain of
 * handler $03 cannot. Safe: handler $03 and the hooks below touch the PPU and
 * the MMC3 IRQ registers only, never the bank registers or the driver's RAM. */
/* [C3] the outside owner's splits (mm6x4_layer_ext): in effect while no layer is shown */
static Mm6x4ExtSplits s_ext, s_ext2, s_ext3, s_ext4;   /* [H3] a second owner (mm6_set3.c), asked when the first has none; [C4] a third (mm6_scene4.c); [C5] a fourth (mm6_scene5.c) */
void mm6x4_layer_ext(Mm6x4ExtSplits fn) { s_ext = fn; }
void mm6x4_layer_ext2(Mm6x4ExtSplits fn) { s_ext2 = fn; }
void mm6x4_layer_ext3(Mm6x4ExtSplits fn) { s_ext3 = fn; }
void mm6x4_layer_ext4(Mm6x4ExtSplits fn) { s_ext4 = fn; }   /* [C5] */
static const Mm6x4ExtSplit *ext_splits(int *n)
{
    *n = 0;
    if (S.shown || cyc_mod_isolated()) return NULL;
    const Mm6x4ExtSplit *sp = s_ext ? s_ext(n) : NULL;
    if ((!sp || *n <= 0) && s_ext2) sp = s_ext2(n);
    if ((!sp || *n <= 0) && s_ext3) sp = s_ext3(n);   /* [C4] */
    if ((!sp || *n <= 0) && s_ext4) sp = s_ext4(n);   /* [C5] */
    if (!sp || *n <= 0 || *n > MM6X4_EXT_SPLITS) { *n = 0; return NULL; }
    return sp;
}
static int on_sound(uint16_t addr)
{
    (void)addr;
    int en;
    if (ext_splits(&en) && R(0x0677) == MM6_IRQ_A_ROW24 && R(0xF4)) {   /* [C3] as [S] below */
        if (R(0x0672) < 0x70) W(0x0672, 0x70);
        CycModRegs r;
        cyc_mod_regs(&r);
        r.p &= (uint8_t)~0x04;
        cyc_mod_set_regs(&r);
        return 0;
    }
    if (!S.shown || mm6_crossover_current() != S.k || R(0x0677) != S.s_irq || !R(0xF4) || cyc_mod_isolated()) return 0;
    if (S.s_snd) W(0x0672, 0);
    /* [R] snd = 0 with a first line < $70: no handler runs it, so the NMI does (line read as $70) */
    else if (R(0x0672) < 0x70) W(0x0672, 0x70);
    if (S3.s_n) {
        CycModRegs r;
        cyc_mod_regs(&r);
        r.p &= (uint8_t)~0x04;
        cyc_mod_set_regs(&r);
    }
    return 0;
}
/* [R] 3E:C104 (the IRQ's handler dispatch, LDA $0676): the second IRQ of a
 * chain runs irq2 instead of irq + 1 */
static int on_irq(uint16_t addr)
{
    (void)addr;
    int en;
    const Mm6x4ExtSplit *ex = ext_splits(&en);
    if (ex && R(0x0677) == MM6_IRQ_A_ROW24) {           /* [C3] as [S] below */
        int i = R(0x0676) - MM6_IRQ_A_ROW24;
        if (i >= 0 && i < en) {
            if (i + 1 < en) cyc_mod_io_write(0xC000, (uint8_t)(ex[i + 1].line - ex[i].line - 1));
            S3.cur = (uint8_t)i; S3.cur_on = 1;
            W(0x0676, MM6_IRQ_A_ROW24);
        }
        return 0;
    }
    /* [S] split i of a mod-written chain ($0677 = $03, $0676 = $03 + i): the next split's latch now
     * (before this line's counter clock reloads it), then handler $03 (its delay puts the hook's
     * writes in the coming hblank) */
    if (S.shown && S3.s_n && R(0x0677) == MM6_IRQ_A_ROW24 && mm6_crossover_current() == S.k && !cyc_mod_isolated()) {
        int i = R(0x0676) - MM6_IRQ_A_ROW24;
        if (i >= 0 && i < S3.s_n) {
            if (i + 1 < S3.s_n) cyc_mod_io_write(0xC000, (uint8_t)(S3.s_sp[i + 1].line - S3.s_sp[i].line - 1));
            S3.cur = (uint8_t)i; S3.cur_on = 1;
            W(0x0676, MM6_IRQ_A_ROW24);
        }
        return 0;
    }
    if (S.shown && S2.s_irq2 && R(0x0676) == (uint8_t)(S.s_irq + 1) && R(0x0677) == S.s_irq &&
        mm6_crossover_current() == S.k && !cyc_mod_isolated()) W(0x0676, S2.s_irq2);
    return 0;
}

/* [S] 3E:C1EF (handler $03 after its $2006 writes, LDA $F7): split S3.cur of a mod-written chain.
 * v = the split's nametable / row / x through $2006 (nametable), $2005 (y: fine and coarse y),
 * $2005 (x: fine x), $2006 (coarse y low, coarse x: t -> v), the standard mid-frame sequence; it
 * lands after dot 257 and before the next line's tile fetches (dot 321), so the next line shows it
 * whole. The last split disables the IRQ ($E000) as $03 would. Handled: return to the IRQ's exit
 * with $0676 = $03 + i (its INC makes the next index). */
static int on_v(uint16_t addr)
{
    (void)addr;
    if (!S3.cur_on) return 0;
    S3.cur_on = 0;
    int en;
    const Mm6x4ExtSplit *ex = ext_splits(&en);
    if (ex) {                                           /* [C3] an outside owner's split */
        if (S3.cur >= en) return 0;
        const Mm6x4ExtSplit *q = &ex[S3.cur];
        cyc_mod_io_write(0x2006, (uint8_t)((q->nt & 3) << 2));
        cyc_mod_io_write(0x2005, q->y);
        cyc_mod_io_write(0x2005, q->x);
        cyc_mod_io_write(0x2006, (uint8_t)(((q->y & 0x38) << 2) | (q->x >> 3)));
        if (S3.cur + 1 >= en) cyc_mod_io_write(0xE000, 0);
        W(0x0676, MM6_IRQ_A_ROW24 + S3.cur);
        return 1;
    }
    if (!S.shown || !S3.s_n || S3.cur >= S3.s_n || mm6_crossover_current() != S.k || cyc_mod_isolated()) return 0;
    const Mm6x4Split *p = &S3.s_sp[S3.cur];
    /* the camera's x as the NMI applied it ($06A7 = $F7 + $069D; [T] less our top-x offset) */
    uint8_t x = p->cam ? (uint8_t)(R(0x06A7) - (S4.s_on ? S4.s_off : 0)) : p->x, y = p->y;
    cyc_mod_io_write(0x2006, p->layer ? 0x08 : 0x00);
    cyc_mod_io_write(0x2005, y);
    cyc_mod_io_write(0x2005, x);
    cyc_mod_io_write(0x2006, (uint8_t)(((y & 0x38) << 2) | (x >> 3)));
    if (S3.cur + 1 >= S3.s_n) cyc_mod_io_write(0xE000, 0);
    W(0x0676, MM6_IRQ_A_ROW24 + S3.cur);
    return 1;
}

/* ---- savestate ------------------------------------------------------------ */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S) return -1;
    memcpy(out, &S, sizeof S);
    return (int)sizeof S;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof S); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&S, in, sizeof S); else memset(&S, 0, sizeof S);
    return 1;
}
/* [R] */
static int ss2_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S2) return -1;
    memcpy(out, &S2, sizeof S2);
    return (int)sizeof S2;
}
static int ss2_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof S2); }
static int ss2_set(const uint8_t *in, int len)
{
    if (!ss2_valid(in, len)) return 0;
    if (len) memcpy(&S2, in, sizeof S2); else memset(&S2, 0, sizeof S2);
    return 1;
}
/* [S] */
static int ss3_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S3) return -1;
    memcpy(out, &S3, sizeof S3);
    return (int)sizeof S3;
}
static int ss3_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof S3); }
static int ss3_set(const uint8_t *in, int len)
{
    if (!ss3_valid(in, len)) return 0;
    if (len) memcpy(&S3, in, sizeof S3); else memset(&S3, 0, sizeof S3);
    return 1;
}
/* [T] */
static int ss4_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S4) return -1;
    memcpy(out, &S4, sizeof S4);
    return (int)sizeof S4;
}
static int ss4_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof S4); }
static int ss4_set(const uint8_t *in, int len)
{
    if (!ss4_valid(in, len)) return 0;
    if (len) memcpy(&S4, in, sizeof S4); else memset(&S4, 0, sizeof S4);
    return 1;
}
void mm6x4_layer_register(void)
{
    nes_mod_register_savestate_hook("mm6.layer4", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.layer4", ss_valid);
    nes_mod_register_savestate_hook("mm6.layer4r", ss2_get, ss2_set);
    nes_mod_register_savestate_validator("mm6.layer4r", ss2_valid);
    nes_mod_register_savestate_hook("mm6.layer4s", ss3_get, ss3_set);
    nes_mod_register_savestate_validator("mm6.layer4s", ss3_valid);
    nes_mod_register_savestate_hook("mm6.layer4t", ss4_get, ss4_set);
    nes_mod_register_savestate_validator("mm6.layer4t", ss4_valid);
    static const struct { const char *id; uint16_t addr; NESModFunctionEntryCallback fn; } k_hooks[] = {
        {"mm6.x4.layer-probe", 0xDA11, on_probe}, {"mm6.x4.layer-sound", 0xC0A9, on_sound},
        {"mm6.x4.layer-irq", 0xC104, on_irq}, {"mm6.x4.layer-v", 0xC1EF, on_v}};
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i)
        if (!nes_mod_register_function_entry_plugin(k_hooks[i].id, k_hooks[i].addr, k_hooks[i].fn) ||
            !nes_mod_set_function_hook_enabled(k_hooks[i].id, 1))
            fprintf(stderr, "[layer4] hook %s not registered\n", k_hooks[i].id);
}
