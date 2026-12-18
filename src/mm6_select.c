/* Paged stage select (Mega Man 1-6). See mm6_select.h and
 * tools/crossover/portraits/MM6_SELECT_NOTES.md for the MM6 side.
 *
 * Page 6 is MM6's own screen, untouched. Pages 1-5 replace the 8 portrait
 * cells, names, title and palettes. Each portrait is rebuilt from the
 * player's ROM (background tiles + that game's sprite overlay) as one 32x32
 * picture, then fitted to what MM6's select leaves free:
 *   - BG palette 0 is the frames (usable as is), BG palettes 1-3 are chosen
 *     per page; each 16x16 block takes the palette that draws it best;
 *   - details the block palette cannot draw become 8x8 sprites (sprite
 *     palettes 0-2 fixed, palette 3 chosen per page), within the 8 sprites
 *     per line limit (2 kept for the cursor, plus Mega Man's face);
 *   - anything left takes the nearest color.
 * The fit is a pure function of the ROMs, computed once at power-on. */
#include "mm6_exit.h"
#include "mm6_select.h"
#include "mm6_select_data.h"
#include "mm6_crossover.h"
#include "mm6_bosses.h"
#include "mm6_wily2.h"
#include "mm6_wily3.h"
#include "mm6_wily4.h"
#include "mm6_scene4.h"
#include "mm6_wily1.h"
#include "mm6_wily5.h"   /* [S5] */
#include "mm6_scene1.h"
#include "mm6_hub.h"   /* [HUB] */
#include "mm6_music.h"   /* [SEL] */
int mm6_scene4_centre_draw(int state) __attribute__((weak));   /* [S4] C4's (mm6_scene4.c), optional */
int mm6_scene5_centre_draw(int state) __attribute__((weak));   /* [S5] C5's (mm6_scene5.c), optional */
void mm6_scene4_centre_sprites(void) __attribute__((weak));    /* [C4] hides MM6's centre face sprites */
void mm6_scene5_centre_sprites(void) __attribute__((weak));    /* [C5] */
#include "cyc_core.h"
#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GAMES 5                 /* pages 1-5; page 6 is MM6 */
#define PAGE_MM6 6
#define PAGE_HUB MM6_HUB_PAGE   /* [HUB] the boss rematch room, once it is built */
static int pages_now(void) { return mm6_crossover_stage_ready(MM6X_HUB) ? PAGE_HUB : PAGE_MM6; }
/* the page after (step 1) or before (-1) `page`, in game order MM1-MM6, then the room's page (when built)
 * last, so it wraps back to MM1's */
static int page_step(int page, int step)
{
    static const uint8_t order[] = {1, 2, 3, 4, 5, PAGE_MM6, PAGE_HUB};
    const int n = pages_now() == PAGE_HUB ? 7 : 6;
    int at = 0;
    for (int i = 0; i < n; ++i) if (order[i] == page) at = i;
    return order[(at + step + n) % n];
}
/* The page the select first opens on (S.page 0 until then): MM1's when its stages are installed, else
 * MM6's; MM6's too with a QA stage (--mm2-stage ..), which is picked from MM6's page, and MM6_SELECT_PAGE=N. */
static int first_page(void)
{
    const char *qa = getenv("MM6_SELECT_PAGE");   /* QA: routes written for another opening page (regress scripts: 6) */
    if (qa && atoi(qa) >= 1 && atoi(qa) <= PAGE_HUB) return atoi(qa);
    return mm6_crossover_qa_stage() < 0 && mm6_crossover_stage_ready(32) ? 1 : PAGE_MM6;
}
#define BLACK 0x0F
#define MAX_SPRITES 46
#define SPRITE_TILE0 0xA0       /* free sprite tiles on the select screen ($A0-$CD overlays) */
#define ARROW_TILE 0xCE         /* page arrows: $CE left, $CF right */
#define CURSOR_PER_LINE 2
#define PAGE_MM2 2
/* 3F:F233 = $F22E + row 1 * 4 + col 1: the centre cell's stage ($FF: none; 3F:F17E). While the
 * MM2 page shows with the Wily Castle open it reads $00, so the press reaches 3F:F18A. */
#define CENTRE_OFF (0x3Fu * 0x2000u + (0xF233u & 0x1FFFu))

static const uint32_t k_rgb[64] = {
    0x626262, 0x002E98, 0x0C11C2, 0x3B00C2, 0x650098, 0x7D004E, 0x7D0000, 0x651900,
    0x3B3600, 0x0C4F00, 0x005B00, 0x005900, 0x00494E, 0x000000, 0x000000, 0x000000,
    0xABABAB, 0x0064F4, 0x3539FF, 0x7621FF, 0xAE0AF4, 0xC80F86, 0xC82100, 0xAE4800,
    0x766E00, 0x359100, 0x00A200, 0x009F1E, 0x008791, 0x000000, 0x000000, 0x000000,
    0xFFFFFF, 0x4AB5FF, 0x858CFF, 0xC872FF, 0xFF58FF, 0xFF5BD6, 0xFF7262, 0xFF9A1E,
    0xC8C000, 0x85E300, 0x4AF423, 0x1FF173, 0x1ED9E5, 0x4E4E4E, 0x000000, 0x000000,
    0xFFFFFF, 0xB6E1FF, 0xCED1FF, 0xE9C3FF, 0xFFB7FF, 0xFFB9F0, 0xFFC3B6, 0xFFD39A,
    0xE9E381, 0xCEEF7C, 0xB6F68E, 0xA4F5B8, 0xA3EBEF, 0xB8B8B8, 0x000000, 0x000000};
/* MM6 select palettes kept on every page (palette set $25). */
static const uint8_t k_bg0[3] = {0x20, 0x21, 0x11};
static const uint8_t k_spr_fixed[3][3] = {{0x0F, 0x2C, 0x1C}, {0x27, 0x37, 0x26}, {0x0F, 0x20, 0x37}};
/* Page cell -> crossover stage: MM2 (0-7: heat, air, wood, bubble, quick,
 * flash, metal, crash), MM3 (8-15: needle, magnet, gemini, hard, top, snake,
 * spark, shadow), MM4 (16-23: bright, toad, drill, pharaoh, ring, dust, dive,
 * skull; MM4's own grid, bank $39 $8870: Ring Dive Skull / Pharaoh - Bright /
 * Toad Drill Dust), MM5 (24-31: gravity, wave, stone, gyro, star, charge,
 * napalm, crystal; MM5's own grid, bank $17 $8DA4 cursor -> stage: Stone
 * Gravity Crystal / Charge - Napalm / Wave Star Gyro), MM1 (32-37: cut, ice,
 * bomb, fire, elec, guts; the portrait cells of mm1.json, 1 and 7 empty). */
static const int8_t k_mm1_stage[9] = {32, -1, 37, 36, -1, 33, 35, -1, 34};
static const int8_t k_mm2_stage[9] = {3, 1, 4, 0, -1, 2, 6, 5, 7};
static const int8_t k_mm3_stage[9] = {14, 13, 8, 11, -1, 12, 10, 9, 15};
static const int8_t k_mm4_stage[9] = {20, 22, 23, 19, -1, 16, 17, 18, 21};
static const int8_t k_mm5_stage[9] = {26, 24, 31, 29, -1, 30, 25, 28, 27};
static int cell_stage(int page, int cell)
{
    if (cell < 0 || cell > 8) return -1;
    int w3 = page == 3 ? mm6_wily3_cell_stage(cell) : -2;   /* [S3] MM3's Doc / Break Man / castle tiers */
    if (w3 != -2) return w3;
    int w4 = page == 4 ? mm6_wily4_cell_stage(cell) : -2;   /* [S4] MM4's centre: the castle */
    if (w4 != -2) return w4;
    int w1 = page == 1 ? mm6_wily1_cell_stage(cell) : -2;   /* [S1] MM1's centre: Dr. Wily's castle */
    if (w1 != -2) return w1;
    int w5 = page == 5 ? mm6_wily5_cell_stage(cell) : -2;   /* [S5] MM5's centre: Dark Man's / Wily's castle */
    if (w5 != -2) return w5;
    return page == 1 ? k_mm1_stage[cell] : page == 2 ? k_mm2_stage[cell] : page == 3 ? k_mm3_stage[cell] :
           page == 4 ? k_mm4_stage[cell] : page == 5 ? k_mm5_stage[cell] : -1;
}
/* MM6 portrait cells: BG tile id of the top-left tile (rows +$10). */
static const uint8_t k_cell_tile[9] = {0x80, 0x84, 0x88, 0x8C, 0, 0xC0, 0xC4, 0xC8, 0xCC};

typedef struct { uint8_t x, y, tile, pal, cell, pattern[16]; } Sprite;
typedef struct {
    int ok;
    uint8_t bg[3][3], s3[3];             /* BG palettes 1-3, sprite palette 3 (colors 1-3) */
    uint8_t present[9];
    uint8_t chr[9][16][16];              /* 16 BG tiles per cell, row-major */
    uint8_t block_pal[9][4];             /* 0-3 per 16x16 block */
    int sprites; Sprite sprite[MAX_SPRITES];
} Page;

static uint8_t *s_rom[GAMES + 1]; static size_t s_rom_size[GAMES + 1];
static Page s_fit[GAMES + 1];
static int s_fitted;
static uint8_t s_mm6_tiles[0x800];      /* MM6's portrait tiles $80-$FF (CHR $0800-$0FFF) */
static int s_have_mm6_tiles;

/* Machine-side state (savestate "mm6.select"). */
static struct {
    uint8_t magic[4], page, saved, pending;
    uint8_t nametable[0x400], palette[32], objects[8];   /* MM6's own page, as built natively */
} S;

/* ---- color fitting -------------------------------------------------------- */
static int s_dist[64][64];
static uint8_t norm(uint8_t c)
{
    c &= 0x3F;
    switch (c) { case 0x0D: case 0x0E: case 0x1D: case 0x1E: case 0x1F: case 0x2E: case 0x2F: case 0x3E: case 0x3F: return BLACK; }
    return c;
}
static void dist_init(void)
{
    for (int a = 0; a < 64; ++a)
        for (int b = 0; b < 64; ++b) {
            int r1 = k_rgb[a] >> 16, g1 = (k_rgb[a] >> 8) & 255, b1 = k_rgb[a] & 255;
            int r2 = k_rgb[b] >> 16, g2 = (k_rgb[b] >> 8) & 255, b2 = k_rgb[b] & 255;
            int rm = (r1 + r2) / 2;
            s_dist[a][b] = (((512 + rm) * (r1 - r2) * (r1 - r2)) >> 8) + 4 * (g1 - g2) * (g1 - g2) +
                           (((767 - rm) * (b1 - b2) * (b1 - b2)) >> 8);
        }
}
/* nearest of `n` colors: returns its index, error in *err */
static int nearest(uint8_t c, const uint8_t *pal, int n, int *err)
{
    int best = 0, e = s_dist[c][pal[0]];
    for (int i = 1; i < n; ++i) if (s_dist[c][pal[i]] < e) { e = s_dist[c][pal[i]]; best = i; }
    if (err) *err = e;
    return best;
}
static void bg_pal(const Page *p, int i, uint8_t out[4])
{
    out[0] = BLACK;
    memcpy(out + 1, i ? p->bg[i - 1] : k_bg0, 3);
}
static void spr_pal(const Page *p, int i, uint8_t out[3]) { memcpy(out, i < 3 ? k_spr_fixed[i] : p->s3, 3); }

typedef struct { uint16_t n; uint8_t color[64]; uint16_t count[64]; } Hist;
static long hist_err(const Hist *h, const uint8_t pal[4])
{
    long e = 0; int d;
    for (int i = 0; i < h->n; ++i) { nearest(h->color[i], pal, 4, &d); e += (long)h->count[i] * d; }
    return e;
}

static int tile_px(const uint8_t *rom, size_t size, uint32_t off, int r, int c)
{
    if (!off || off + 16 > size) return 0;
    return ((rom[off + r] >> (7 - c)) & 1) | (((rom[off + r + 8] >> (7 - c)) & 1) << 1);
}

/* One boss as a 32x32 picture of NES colors. */
static void compose(int game, const Mm6SelBoss *b, uint8_t img[32][32])
{
    const uint8_t *rom = s_rom[game]; size_t size = s_rom_size[game];
    uint8_t idx[32][32];
    for (int y = 0; y < 32; ++y)
        for (int x = 0; x < 32; ++x) {
            int v = tile_px(rom, size, b->tiles[(y / 8) * 4 + x / 8], y & 7, x & 7);
            idx[y][x] = (uint8_t)v;
            img[y][x] = v ? norm(b->pal[b->attr[(y / 16) * 2 + x / 16] & 3][v]) : BLACK;
        }
    for (int i = (int)b->sprites - 1; i >= 0; --i) {       /* lower index on top */
        const Mm6SelSprite *s = &k_sel_sprites[b->sprite + i];
        for (int r = 0; r < 8; ++r)
            for (int c = 0; c < 8; ++c) {
                int v = tile_px(rom, size, s->tile, s->flags & 2 ? 7 - r : r, s->flags & 1 ? 7 - c : c);
                int y = s->y + r, x = s->x + c;
                if (v && x >= 0 && x < 32 && y >= 0 && y < 32 && !((s->flags & 4) && idx[y][x]))
                    img[y][x] = norm(s->pal[v - 1]);
            }
    }
}

static const uint8_t *valid_colors(int *n)
{
    static uint8_t list[64]; static int count;
    if (!count) for (int c = 0; c < 64; ++c) if (norm((uint8_t)c) == c && c != BLACK) list[count++] = (uint8_t)c;
    *n = count;
    return list;
}

typedef struct { int cell, tx, ty, pal; long gain; } Choice;
static int choice_cmp(const void *a, const void *b)
{
    const Choice *x = a, *y = b;
    if (x->gain != y->gain) return x->gain > y->gain ? -1 : 1;
    int kx = x->cell * 16 + x->ty * 4 + x->tx, ky = y->cell * 16 + y->ty * 4 + y->tx;
    return kx - ky;
}

static long page_bg_err(Page *p, Hist (*h)[4])
{
    long total = 0;
    for (int c = 0; c < 9; ++c) if (p->present[c])
        for (int k = 0; k < 4; ++k) {
            long best = -1;
            for (int i = 0; i < 4; ++i) { uint8_t pal[4]; bg_pal(p, i, pal); long e = hist_err(&h[c][k], pal); if (best < 0 || e < best) best = e; }
            total += best;
        }
    return total;
}

/* gain of drawing tile (cell, tx, ty) with sprite palette `pal` over the BG fit */
static long sprite_gain(uint8_t img[9][32][32], uint8_t bg[9][32][32], int cell, int tx, int ty, const uint8_t pal[3])
{
    long g = 0;
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 8; ++c) {
            uint8_t a = img[cell][ty * 8 + r][tx * 8 + c], b = bg[cell][ty * 8 + r][tx * 8 + c];
            if (a == b) continue;
            int e1; nearest(a, pal, 3, &e1);
            if (e1 < s_dist[a][b]) g += s_dist[a][b] - e1;
        }
    return g;
}

static void fit_list(Page *p, int game, const Mm6SelBoss *list, int nlist);
static void fit_page(int game)
{
    memset(&s_fit[game], 0, sizeof s_fit[game]);
    if (!s_rom[game]) return;
    const Mm6SelGame *g = &k_sel_games[game - 1];
    fit_list(&s_fit[game], game, &k_sel_bosses[g->boss], g->bosses);
}
/* [S3] MM3's Doc Robot tier: the four corners show the Doc Robot face (stage select bank $18: BG CHR
 * R1 = $74 at the face tiles $C8-$FB, palette $9D36, attribute $55 = palette 1), read from the ROM */
static Page s_fit_doc;
static void fit_doc(void)
{
    memset(&s_fit_doc, 0, sizeof s_fit_doc);
    const uint8_t *r = s_rom[3];
    if (!r || s_rom_size[3] < 0x10 + 0x40000 + 0x20000) return;
    static Mm6SelBoss doc[4];
    static const uint8_t cells[4] = {0, 2, 6, 8};
    const uint8_t *pal = r + 0x10 + 0x18 * 0x2000 + (0x9D36 - 0x8000);
    for (int i = 0; i < 4; ++i) {
        memset(&doc[i], 0, sizeof doc[i]);
        doc[i].word = "DOC"; doc[i].cell = cells[i];
        for (int t = 0; t < 16; ++t)
            doc[i].tiles[t] = 0x10u + 0x40000u + 0x74u * 0x400u + (uint32_t)(0xC8 + (t / 4) * 16 + (t % 4) - 0x80) * 16u;
        for (int k = 0; k < 4; ++k) { doc[i].attr[k] = 1; for (int c = 0; c < 4; ++c) doc[i].pal[k][c] = pal[4 * k + c] & 0x3F; }
    }
    fit_list(&s_fit_doc, 3, doc, 4);
}
static void fit_list(Page *p, int game, const Mm6SelBoss *list, int nlist)
{
    static uint8_t img[9][32][32], bg[9][32][32];
    static Hist hist[9][4];
    uint8_t cand[64][3]; int ncand = 0;
    memset(hist, 0, sizeof hist);
    for (int i = 0; i < nlist; ++i) {
        const Mm6SelBoss *b = &list[i];
        int c = b->cell; p->present[c] = 1;
        compose(game, b, img[c]);
        for (int k = 0; k < 4; ++k) {
            Hist *h = &hist[c][k];
            for (int y = (k / 2) * 16; y < (k / 2) * 16 + 16; ++y)
                for (int x = (k % 2) * 16; x < (k % 2) * 16 + 16; ++x) {
                    int j = 0; while (j < h->n && h->color[j] != img[c][y][x]) ++j;
                    if (j == h->n) h->color[h->n++] = img[c][y][x];
                    h->count[j]++;
                }
            uint8_t t[3]; for (int j = 0; j < 3; ++j) t[j] = norm(b->pal[b->attr[k] & 3][j + 1]);
            int dup = 0; for (int j = 0; j < ncand && !dup; ++j) dup = !memcmp(cand[j], t, 3);
            if (!dup && ncand < 64) memcpy(cand[ncand++], t, 3);
        }
    }
    while (ncand < 3) memcpy(cand[ncand++], k_bg0, 3);
    /* BG palettes 1-3: best three of the game's own, then refine color by color. */
    long best = -1; uint8_t keep[3][3];
    for (int a = 0; a < ncand; ++a) for (int b = a + 1; b < ncand; ++b) for (int c = b + 1; c < ncand; ++c) {
        memcpy(p->bg[0], cand[a], 3); memcpy(p->bg[1], cand[b], 3); memcpy(p->bg[2], cand[c], 3);
        long e = page_bg_err(p, hist);
        if (best < 0 || e < best) { best = e; memcpy(keep, p->bg, sizeof keep); }
    }
    memcpy(p->bg, keep, sizeof keep);
    int ncol; const uint8_t *colors = valid_colors(&ncol);
    for (int pass = 0, improved = 1; pass < 3 && improved; ++pass) {
        improved = 0;
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) for (int k = 0; k < ncol; ++k) {
            uint8_t old = p->bg[i][j]; if (colors[k] == old) continue;
            p->bg[i][j] = colors[k];
            long e = page_bg_err(p, hist);
            if (e < best) { best = e; improved = 1; } else p->bg[i][j] = old;
        }
    }
    /* Block palettes and the BG picture. */
    for (int c = 0; c < 9; ++c) if (p->present[c]) {
        for (int k = 0; k < 4; ++k) {
            long be = -1;
            for (int i = 0; i < 4; ++i) { uint8_t pal[4]; bg_pal(p, i, pal); long e = hist_err(&hist[c][k], pal); if (be < 0 || e < be) { be = e; p->block_pal[c][k] = (uint8_t)i; } }
        }
        for (int y = 0; y < 32; ++y) for (int x = 0; x < 32; ++x) {
            uint8_t pal[4]; bg_pal(p, p->block_pal[c][(y / 16) * 2 + x / 16], pal);
            int v = nearest(img[c][y][x], pal, 4, NULL);
            bg[c][y][x] = pal[v];
            uint8_t *t = p->chr[c][(y / 8) * 4 + x / 8];
            if (v & 1) t[y & 7] |= (uint8_t)(0x80 >> (x & 7));
            if (v & 2) t[8 + (y & 7)] |= (uint8_t)(0x80 >> (x & 7));
        }
    }
    /* Sprite palette 3: the colors the overlay needs most. */
    p->s3[0] = p->s3[1] = p->s3[2] = 0x30;
    long cur = 0;
    #define OVERLAY_GAIN(total) do { total = 0; \
        for (int c = 0; c < 9; ++c) if (p->present[c]) for (int ty = 0; ty < 4; ++ty) for (int tx = 0; tx < 4; ++tx) { \
            long m = 0; for (int i = 0; i < 4; ++i) { uint8_t sp[3]; spr_pal(p, i, sp); long v = sprite_gain(img, bg, c, tx, ty, sp); if (v > m) m = v; } \
            total += m; } } while (0)
    OVERLAY_GAIN(cur);
    for (int pass = 0, improved = 1; pass < 3 && improved; ++pass) {
        improved = 0;
        for (int j = 0; j < 3; ++j) for (int k = 0; k < ncol; ++k) {
            uint8_t old = p->s3[j]; if (colors[k] == old) continue;
            p->s3[j] = colors[k];
            long t; OVERLAY_GAIN(t);
            if (t > cur) { cur = t; improved = 1; } else p->s3[j] = old;
        }
    }
    #undef OVERLAY_GAIN
    /* Overlay sprites by gain, within the per-line budget. */
    static Choice ch[9 * 16]; int nch = 0;
    for (int c = 0; c < 9; ++c) if (p->present[c]) for (int ty = 0; ty < 4; ++ty) for (int tx = 0; tx < 4; ++tx) {
        long m = 0; int mi = 0;
        for (int i = 0; i < 4; ++i) { uint8_t sp[3]; spr_pal(p, i, sp); long v = sprite_gain(img, bg, c, tx, ty, sp); if (v > m) { m = v; mi = i; } }
        if (m > 0) ch[nch++] = (Choice){c, tx, ty, mi, m};
    }
    qsort(ch, (size_t)nch, sizeof *ch, choice_cmp);
    uint8_t line[240] = {0};
    for (int y = 0; y < 32; ++y) line[96 + y] = k_sel_face_lines[y];
    for (int i = 0; i < nch && p->sprites < MAX_SPRITES; ++i) {
        int y0 = 32 + (ch[i].cell / 3) * 64 + ch[i].ty * 8, x0 = 32 + (ch[i].cell % 3) * 80 + ch[i].tx * 8, fits = 1;
        for (int y = y0; y < y0 + 8; ++y) if (line[y] + CURSOR_PER_LINE >= 8) fits = 0;
        if (!fits) continue;
        for (int y = y0; y < y0 + 8; ++y) line[y]++;
        Sprite *s = &p->sprite[p->sprites];
        memset(s, 0, sizeof *s);
        s->x = (uint8_t)x0; s->y = (uint8_t)y0; s->pal = (uint8_t)ch[i].pal; s->cell = (uint8_t)ch[i].cell; s->tile = (uint8_t)(SPRITE_TILE0 + p->sprites);
        uint8_t sp[3]; spr_pal(p, ch[i].pal, sp);
        for (int r = 0; r < 8; ++r) for (int c = 0; c < 8; ++c) {
            uint8_t a = img[ch[i].cell][ch[i].ty * 8 + r][ch[i].tx * 8 + c], b = bg[ch[i].cell][ch[i].ty * 8 + r][ch[i].tx * 8 + c];
            int e1, v = nearest(a, sp, 3, &e1) + 1;
            if (a == b || e1 >= s_dist[a][b]) continue;
            if (v & 1) s->pattern[r] |= (uint8_t)(0x80 >> c);
            if (v & 2) s->pattern[8 + r] |= (uint8_t)(0x80 >> c);
        }
        p->sprites++;
    }
    p->ok = 1;
}

/* ---- ROMs ------------------------------------------------------------------ */
static uint32_t fnv(const uint8_t *d, size_t n) { uint32_t h = 2166136261u; while (n--) h = (h ^ *d++) * 16777619u; return h; }

int mm6_select_add_rom(const char *path, int game)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = n > 0 && n <= 0x100000 ? malloc((size_t)n) : NULL;
    int ok = d && fread(d, 1, (size_t)n, f) == (size_t)n;
    fclose(f);
    int found = 0;
    if (ok) {
        uint32_t h = fnv(d, (size_t)n);
        for (int g = 1; g <= GAMES && !found; ++g)
            if (k_sel_games[g - 1].size == (uint32_t)n && k_sel_games[g - 1].fnv == h && (!game || game == g)) found = g;
    }
    if (!found) { free(d); if (game) fprintf(stderr, "[select] %s is not %s (USA)\n", path, game == 4 ? "Mega Man 4 Rev 1" : k_sel_games[game - 1].tag); return 0; }
    free(s_rom[found]); s_rom[found] = d; s_rom_size[found] = (size_t)n; s_fitted = 0;
    return found;
}

int mm6_select_add_dir(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d) return 0;
    struct dirent *e; int any = 0;
    while ((e = readdir(d))) {
        size_t len = strlen(e->d_name);
        if (len < 5 || strcmp(e->d_name + len - 4, ".nes")) continue;
        char path[4096]; snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        int g = mm6_select_add_rom(path, 0);
        if (g == 2 && !mm6_crossover_has_mm2()) mm6_crossover_set_mm2_rom(path);
        if (g == 3 && !mm6_crossover_has_mm3()) mm6_crossover_set_mm3_rom(path);
        if (g == 4 && !mm6_crossover_has_mm4()) mm6_crossover_set_mm4_rom(path);
        if (g == 5 && !mm6_crossover_has_mm5()) mm6_crossover_set_mm5_rom(path);
        if (g == 1 && !mm6_crossover_has_mm1()) mm6_crossover_set_mm1_rom(path);
        any |= g != 0;
    }
    closedir(d);
    return 1;
}

/* ---- drawing -------------------------------------------------------------- */
static uint8_t font(char c)
{
    if (c >= 'A' && c <= 'Z') return (uint8_t)(0x2B + c - 'A');
    if (c >= '0' && c <= '9') return (uint8_t)(0x20 + c - '0');
    return c == '.' ? 0x2A : 0x10;
}
static void nt_write(int row, int col, const uint8_t *bytes, int n) { cyc_mod_ciram_upload((size_t)(row * 32 + col), bytes, (size_t)n); }
static void nt_text(int row, int col0, int col1, int centre, const char *text)
{
    uint8_t line[32]; int n = col1 - col0 + 1, len = (int)strlen(text);
    for (int i = 0; i < n; ++i) line[i] = 0x10;
    int start = centre - len / 2 - col0;
    for (int i = 0; i < len; ++i) if (start + i >= 0 && start + i < n) line[start + i] = font(text[i]);
    nt_write(row, col0, line, n);
}
static void title(int page)
{
    if (page == PAGE_HUB) { nt_text(2, 8, 23, 16, "BOSS REMATCH"); return; }   /* [HUB] */
    char t[16]; snprintf(t, sizeof t, "MEGA MAN %d", page);
    nt_text(2, 8, 23, 16, t);
}
static void set_block_palette(int cell, int k, int pal)
{
    size_t len; const uint8_t *ci = cyc_ppu_ciram(&len);
    int row = 4 + (cell / 3) * 8 + (k / 2) * 2, col = 4 + (cell % 3) * 10 + (k % 2) * 2;
    size_t at = 0x3C0 + (size_t)(row / 4) * 8 + (size_t)(col / 4);
    int shift = ((row % 4) / 2) * 4 + ((col % 4) / 2) * 2;
    if (!ci || at >= len) return;
    uint8_t v = (uint8_t)((ci[at] & ~(3 << shift)) | (pal << shift));
    cyc_mod_ciram_upload(at, &v, 1);
}

static void palettes(const uint8_t *colors32)
{
    for (int i = 0; i < 32; ++i) cyc_mod_poke((uint16_t)(0x360 + i), colors32[i]);
    cyc_mod_poke(0x46, (uint8_t)(cyc_mod_peek(0x46) + 1));
}

/* A beaten boss's cell, as MM6 marks its own: black portrait, Mega Man's
 * small face (MM6's sprite tiles $98/$97, sprite palettes 0 and 2) centred. */
static int beaten(int page, int cell)
{
    return cell_stage(page, cell) >= 0 && mm6_crossover_stage_ready(cell_stage(page, cell)) && (mm6_bosses_beaten() >> cell_stage(page, cell) & 1);
}
static int shown(const Page *p, int page, int cell) { return p->ok && p->present[cell] && !beaten(page, cell); }

static void draw_page(int page)
{
    if (page == PAGE_MM6) {
        if (S.saved) {
            cyc_mod_ciram_upload(0, S.nametable, sizeof S.nametable);
            palettes(S.palette);
            for (int i = 0; i < 8; ++i) cyc_mod_poke((uint16_t)(0x3A0 + 0x0F + i), S.objects[i]);
        }
        if (s_have_mm6_tiles) for (int i = 0; i < 0x800; ++i) cyc_mod_chr_poke((uint16_t)(0x800 + i), s_mm6_tiles[i]);
        if (mm6_scene4_centre_draw) mm6_scene4_centre_draw(-1);   /* [C4] MM6's centre tiles back after the MM4 page */
        mm6_scene1_centre_draw(-1);                                /* [S1] (C1's) after the MM1 page */
        title(page);
        return;
    }
    const int doc = page == 3 && mm6_wily3_tier() >= 1 && s_fit_doc.ok;   /* [S3] MM3's Doc tier and after */
    static const Page k_none;                                            /* [HUB] the room's page: black cells */
    const Page *p = page == PAGE_HUB ? &k_none : doc ? &s_fit_doc : &s_fit[page];
    const Mm6SelGame *g = page == PAGE_HUB ? NULL : &k_sel_games[page - 1];
    for (int i = 0; i < 8; ++i) cyc_mod_poke((uint16_t)(0x3A0 + 0x0F + i), 0);   /* MM6's overlays off */
    uint8_t colors[32];
    for (int i = 0; i < 32; ++i) colors[i] = S.saved ? S.palette[i] : cyc_mod_peek((uint16_t)(0x360 + i));
    if (p->ok) {
        for (int i = 0; i < 3; ++i) memcpy(colors + 4 * (i + 1) + 1, p->bg[i], 3);
        memcpy(colors + 29, p->s3, 3);
    }
    palettes(colors);
    for (int cell = 0; cell < 9; ++cell) {
        if (cell == 4) {                     /* MM2's centre: Dr. Wily's castle once the 8 are beaten */
            if (page != 1 && page != 4) mm6_scene1_centre_draw(-1);   /* [S1] C1's MM1 box off (before C4's restore) */
            if (page != 5 && mm6_scene5_centre_draw) mm6_scene5_centre_draw(-1);   /* [S5] C5's picture off (C5 restores what it drew) */
            if (page != 4 && mm6_scene4_centre_draw) {   /* [C4] MM6's centre tiles and attributes back */
                mm6_scene4_centre_draw(-1);
                if (S.saved) cyc_mod_ciram_upload(0x3DB, S.nametable + 0x3DB, 2);
                if (S.saved) for (int r = 12; r < 16; ++r) nt_write(r, 14, S.nametable + r * 32 + 14, 4);   /* [C1] MM6's centre ids (a picture may have moved its blanks) */
            }
            int on = page == PAGE_MM2 && mm6_wily2_unlocked();
            int t3 = page == 3 ? mm6_wily3_tier() : 0;            /* [S3] MM3: Break Man, then the castle */
            if (on) {
                nt_text(17, 11, 20, 16, "DR.WILY");
                nt_text(18, 11, 20, 16, mm6_wily2_cleared() ? "CLEAR" : "CASTLE");
            } else if (t3 >= 2) {
                nt_text(17, 11, 20, 16, t3 == 2 ? "BREAK" : "DR.WILY");
                nt_text(18, 11, 20, 16, t3 == 2 ? "MAN" : mm6_wily3_cleared() ? "CLEAR" : "CASTLE");
            } else if (page == 1 && mm6_wily1_unlocked()) {          /* [S1] MM1: the Wily box (C1 may draw it) */
                if (!mm6_scene1_centre_draw(mm6_wily1_cleared() ? 2 : 1)) {
                    nt_text(17, 11, 20, 16, "DR.WILY");
                    nt_text(18, 11, 20, 16, mm6_wily1_cleared() ? "CLEAR" : "CASTLE");
                } else if (S.saved) {        /* C1's picture, no caption */
                    nt_write(17, 11, S.nametable + 17 * 32 + 11, 10);
                    nt_write(18, 11, S.nametable + 18 * 32 + 11, 10);
                }
            } else if (page == 4 && mm6_wily4_unlocked()) {          /* [S4] MM4: Cossack's citadel (C4 may draw it) */
                if (!(mm6_scene4_centre_draw && mm6_scene4_centre_draw(mm6_wily4_cleared() ? 2 : 1))) {
                    nt_text(17, 11, 20, 16, "DR.COSSACK");
                    nt_text(18, 11, 20, 16, mm6_wily4_cleared() ? "CLEAR" : "CASTLE");
                } else if (S.saved) {        /* [C4] MM4's picture, no caption (as MM4) */
                    nt_write(17, 11, S.nametable + 17 * 32 + 11, 10);
                    nt_write(18, 11, S.nametable + 18 * 32 + 11, 10);
                }
            } else if (page == 5 && mm6_wily5_unlocked()) {          /* [S5] MM5: the castle (C5 may draw it) */
                if (!(mm6_scene5_centre_draw && mm6_scene5_centre_draw(mm6_wily5_cleared() ? 2 : 1))) {
                    nt_text(17, 11, 20, 16, mm6_wily5_cleared() || mm6_wily5_reached() >= 4 ? "DR.WILY" : "DARK MAN");
                    nt_text(18, 11, 20, 16, mm6_wily5_cleared() ? "CLEAR" : "CASTLE");
                } else if (S.saved) {        /* C5's picture, no caption */
                    nt_write(17, 11, S.nametable + 17 * 32 + 11, 10);
                    nt_write(18, 11, S.nametable + 18 * 32 + 11, 10);
                }
            } else if (page == PAGE_HUB) {                           /* [HUB] the room: progress, or what opens it */
                char t[16];
                if (mm6_hub_unlocked()) snprintf(t, sizeof t, "%d OF %d", mm6_hub_won_count(), MM6_HUB_RMS);
                nt_text(17, 11, 20, 16, mm6_hub_unlocked() ? t : "BEAT ALL");
                nt_text(18, 11, 20, 16, !mm6_hub_unlocked() ? "BOSSES" : mm6_hub_cleared() ? "CLEAR" : "REMATCH");
            } else {
                if (page == 4 && mm6_scene4_centre_draw) mm6_scene4_centre_draw(0);   /* [C4] MM4's closed centre: its emblem */
                if (page == 5 && mm6_scene5_centre_draw) mm6_scene5_centre_draw(0);   /* [C5] MM5's closed centre: Mega Man's face */
                if (S.saved) {               /* MM6's own centre rows back */
                    nt_write(17, 11, S.nametable + 17 * 32 + 11, 10);
                    nt_write(18, 11, S.nametable + 18 * 32 + 11, 10);
                }
            }
            continue;
        }
        int row = 4 + (cell / 3) * 8, col = 4 + (cell % 3) * 10;
        for (int ty = 0; ty < 4; ++ty) {
            uint8_t ids[4];
            for (int tx = 0; tx < 4; ++tx) {
                uint8_t id = (uint8_t)(k_cell_tile[cell] + ty * 16 + tx);
                ids[tx] = shown(p, page, cell) ? id : 0x00;               /* $00 = solid black */
                if (shown(p, page, cell))
                    for (int b = 0; b < 16; ++b) cyc_mod_chr_poke((uint16_t)(id * 16 + b), p->chr[cell][ty * 4 + tx][b]);
            }
            nt_write(row + ty, col, ids, 4);
        }
        for (int k = 0; k < 4; ++k) set_block_palette(cell, k, shown(p, page, cell) ? p->block_pal[cell][k] : 0);
        const char *word = "";
        for (int i = 0; g && i < g->bosses; ++i) if (k_sel_bosses[g->boss + i].cell == cell) word = k_sel_bosses[g->boss + i].word;
        int name_row = 9 + (cell / 3) * 8, c0 = 1 + (cell % 3) * 10;
        int dname = doc && p->present[cell];                   /* [S3] "DOC" over the Robot Master's name */
        nt_text(name_row, c0, c0 + 9, c0 + 5, dname ? "DOC" : word);
        nt_text(name_row + 1, c0, c0 + 9, c0 + 6, dname ? word : word[0] ? "MAN" : "");
    }
    for (int i = 0; i < p->sprites; ++i)
        for (int b = 0; b < 16; ++b) cyc_mod_chr_poke((uint16_t)(0x1000 + p->sprite[i].tile * 16 + b), p->sprite[i].pattern[b]);
    title(page);
}

/* Our overlay sprites into OAM entries the game left empty this frame.
 * Beaten cells drop their overlays for the face (2 sprites on each of its 16
 * lines); the other overlays keep the fit's per-line budget around it. */
static int oam_put(int *next, int y, uint8_t tile, uint8_t attr, int x)
{
    while (*next < 64 && cyc_mod_peek((uint16_t)(0x200 + *next * 4)) < 0xEF) ++*next;
    if (*next == 64) return 0;
    uint16_t a = (uint16_t)(0x200 + *next * 4);
    cyc_mod_poke(a, (uint8_t)(y - 1));
    cyc_mod_poke((uint16_t)(a + 1), tile);
    cyc_mod_poke((uint16_t)(a + 2), attr);
    cyc_mod_poke((uint16_t)(a + 3), (uint8_t)x);
    ++*next;
    return 1;
}
/* Page arrows either side of the title (the pages wrap, so both always show): white with
 * a black shadow down-right, as the title letters (sprite palette 2, MM6's: 1 = $0F, 2 = $20),
 * nudging 1 px outward every 16 frames. */
static void arrow_tile(uint8_t tile, int left)
{
    static const uint8_t k_right[8] = {0x40, 0x60, 0x70, 0x78, 0x70, 0x60, 0x40, 0x00};   /* white, pointing right */
    uint8_t w[9] = {0};
    for (int r = 0; r < 8; ++r) {
        w[r] = k_right[r];
        if (left) { uint8_t m = 0; for (int b = 0; b < 8; ++b) if (k_right[r] >> b & 1) m |= (uint8_t)(0x80 >> b); w[r] = (uint8_t)(m >> 1); }
    }
    for (int r = 0; r < 8; ++r) {
        uint8_t shadow = (uint8_t)((r ? w[r - 1] >> 1 : 0) & ~w[r]);
        cyc_mod_chr_poke((uint16_t)(0x1000 + tile * 16 + r), shadow);
        cyc_mod_chr_poke((uint16_t)(0x1000 + tile * 16 + 8 + r), w[r]);
    }
}
static void inject_arrows(int *next)
{
    arrow_tile(ARROW_TILE, 1);
    arrow_tile(ARROW_TILE + 1, 0);
    int nudge = (cyc_mod_peek(0xF3) >> 4) & 1;   /* MM6's frame counter */
    oam_put(next, 16, ARROW_TILE, 0x02, 64 - nudge);
    oam_put(next, 16, ARROW_TILE + 1, 0x02, 184 + nudge);
}
static void inject_sprites(void)
{
    int next = 0;
    if (S.page) inject_arrows(&next);
    if (!S.page || S.page == PAGE_MM6 || S.page > GAMES || !s_fit[S.page].ok) return;
    const Page *p = S.page == 3 && mm6_wily3_tier() >= 1 && s_fit_doc.ok ? &s_fit_doc : &s_fit[S.page];   /* [S3] */
    uint8_t line[240] = {0};
    for (int y = 0; y < 32; ++y) line[96 + y] = k_sel_face_lines[y];
    for (int cell = 0; cell < 9; ++cell) {
        if (!beaten(S.page, cell)) continue;
        int y = 32 + (cell / 3) * 64 + 8, x = 32 + (cell % 3) * 80 + 8;
        if (!oam_put(&next, y, 0x98, 0x00, x) || !oam_put(&next, y, 0x98, 0x40, x + 8) ||
            !oam_put(&next, y + 8, 0x97, 0x02, x) || !oam_put(&next, y + 8, 0x97, 0x42, x + 8)) return;
        for (int i = 0; i < 16; ++i) line[y + i] += 2;
    }
    for (int i = 0; i < p->sprites; ++i) {
        const Sprite *s = &p->sprite[i];
        if (beaten(S.page, s->cell)) continue;
        int fits = 1;
        for (int y = s->y; y < s->y + 8; ++y) if (line[y] + CURSOR_PER_LINE >= 8) fits = 0;
        if (!fits) continue;
        for (int y = s->y; y < s->y + 8; ++y) line[y]++;
        if (!oam_put(&next, s->y, s->tile, s->pal, s->x)) return;
    }
}

static int playable(int page, int cell)
{
    if (page == PAGE_HUB) return cell == 4 && mm6_hub_unlocked();   /* [HUB] */
    if (cell == 4) return page == PAGE_MM6 || (page == PAGE_MM2 && mm6_wily2_unlocked()) || (page == 3 && mm6_wily3_tier() >= 2) ||
                          (page == 4 && mm6_wily4_unlocked()) || (page == 1 && mm6_wily1_unlocked()) || (page == 5 && mm6_wily5_unlocked());   /* [S4] [S1] [S5] */
    if (page == PAGE_MM6) return 1;
    return mm6_crossover_stage_ready(cell_stage(page, cell));
}

/* ---- hooks ---------------------------------------------------------------- */
/* 3F:F100: screen built, still black. MM6's own nametable and palette are
 * still in its VRAM queue here, so the page is drawn once the queue is out:
 * in the fade-in (3F:F103 JSR CA89) at its second step (on_fade_wait), or at
 * the latest on the first input frame. pending: 3 = at F100, 2 = CA89's first
 * step running, 1 = draw on the first input frame. */
static int on_ready(uint16_t addr)
{
    (void)addr;
    if (!S.page) S.page = (uint8_t)first_page();
    S.saved = 0; S.pending = 3;
    mm6_music_select_open(S.page);   /* [SEL] this page's game's select theme */
    return 0;
}
static void snapshot(void)
{
    size_t len; const uint8_t *ci = cyc_ppu_ciram(&len);
    if (ci && len >= 0x400) memcpy(S.nametable, ci, 0x400);
    for (int i = 0; i < 32; ++i) S.palette[i] = cyc_mod_peek((uint16_t)(0x360 + i));
    for (int i = 0; i < 8; ++i) S.objects[i] = cyc_mod_peek((uint16_t)(0x3A0 + 0x0F + i));
    S.saved = 1;
}
/* 3E:C5F6 (wait A frames). CA89's first step waits 4 frames at fade level $50
 * (black), which flushes MM6's queue (nametable, palette); its second step
 * starts with $48 = $40, still black: the page goes in here, so the fade-in
 * shows the right page from its first visible frame (no flash of MM6's page
 * when the select opens on another game's page). */
static void inject_sprites(void);
static int on_fade_wait(uint16_t addr)
{
    (void)addr;
    if (S.pending < 2 || cyc_mod_isolated()) return 0;
    if (!S.page) S.page = (uint8_t)first_page();
    if (--S.pending > 1) return 0;
    snapshot(); draw_page(S.page); S.pending = 0;
    inject_sprites();
    return 0;
}
/* 3F:F13A: once per frame, before the cursor reads $42 (new presses). */
static int on_input(uint16_t addr)
{
    (void)addr;
    if (!S.page) S.page = (uint8_t)first_page();   /* (a state saved before the select first opened) */
    if (S.pending) { snapshot(); draw_page(S.page); S.pending = 0; }
    uint8_t press = cyc_mod_peek(0x42), col = cyc_mod_peek(0x04), row = cyc_mod_peek(0x05);
    int step = (press & 0x20) || ((press & 0x01) && col == 2) ? 1 : (press & 0x02) && col == 0 ? -1 : 0;
    if (step) {
        int was = S.page;
        S.page = (uint8_t)page_step(S.page, step);   /* [HUB] a 7th page once the room is built */
        mm6_music_select_page(was, S.page);          /* [SEL] */
        draw_page(S.page);
    }
    if ((press & 0x90) && !step && !playable(S.page, row * 3 + col)) cyc_mod_poke(0x42, (uint8_t)(press & ~0x90));
    if (step) cyc_mod_poke(0x42, (uint8_t)(press & ~0x90));
    if (S.page == 4 && mm6_wily4_reveal_step()) cyc_mod_poke(0x42, 0);   /* [S4] MM4's reveal plays: input ignored */
    if (S.page == 5 && mm6_wily5_flash_step()) cyc_mod_poke(0x42, 0);    /* [S5] MM5's centre flash plays (C5): input ignored */
    if ((S.page == PAGE_MM2 && mm6_wily2_unlocked()) || (S.page == 3 && mm6_wily3_tier() >= 2) || (S.page == 4 && mm6_wily4_unlocked()) ||
        (S.page == 1 && mm6_wily1_unlocked()) || (S.page == 5 && mm6_wily5_unlocked()) || (S.page == PAGE_HUB && mm6_hub_unlocked()))   /* [S1] [S5] [HUB] */
        cyc_mod_set_prg_read_override(CENTRE_OFF, 0xFF, 0x00);
    else cyc_mod_remove_prg_read_override(CENTRE_OFF);
    inject_sprites();
    if (S.page == 4 && mm6_scene4_centre_sprites) mm6_scene4_centre_sprites();   /* [C4] */
    if (S.page == 5 && mm6_scene5_centre_sprites) mm6_scene5_centre_sprites();   /* [C5] MM5's centre picture */
    if (S.page == 1 && mm6_wily1_unlocked()) mm6_scene1_centre_sprites();         /* [S1] C1's */
    return 0;
}
/* 3F:F18A: STA $51 with A = MM6 stage. MM2 bosses play in stage 0's slot. */
static int on_choose(uint16_t addr)
{
    (void)addr;
    int cell = cyc_mod_peek(0x05) * 3 + cyc_mod_peek(0x04);
    cyc_mod_remove_prg_read_override(CENTRE_OFF);
    if (S.page == PAGE_MM2 && cell == 4 && mm6_wily2_unlocked()) {
        int k = mm6_wily2_entry_stage();     /* the Wily stage reached (save) or Wily 1 */
        if (mm6_crossover_choose(k)) {       /* $51 = Wily map value: 3F:F193 runs MM6's castle map */
            CycModRegs r; cyc_mod_regs(&r); r.a = mm6_wily2_enter(k); cyc_mod_set_regs(&r);
        }
        return 0;
    }
    if (S.page == 4 && cell == 4 && mm6_wily4_unlocked()) {        /* [S4] MM4's castle: the stage reached, via its map */
        int k = mm6_wily4_entry_stage();
        if (mm6_crossover_choose(k)) { CycModRegs r; cyc_mod_regs(&r); r.a = mm6_wily4_enter(k); cyc_mod_set_regs(&r); }
        return 0;
    }
    if (S.page == 1 && cell == 4 && mm6_wily1_unlocked()) {        /* [S1] MM1's castle: the stage reached (Wily 1: intro first) */
        int k = mm6_wily1_entry_stage();
        if (mm6_crossover_choose(k)) { CycModRegs r; cyc_mod_regs(&r); r.a = mm6_wily1_enter(k); cyc_mod_set_regs(&r); }
        return 0;
    }
    if (S.page == 5 && cell == 4 && mm6_wily5_unlocked()) {        /* [S5] MM5's castle: the stage reached (C5's map first) */
        int k = mm6_wily5_entry_stage();
        if (mm6_crossover_choose(k)) { CycModRegs r; cyc_mod_regs(&r); r.a = mm6_wily5_enter(k); cyc_mod_set_regs(&r); }
        return 0;
    }
    if (S.page == PAGE_HUB && cell == 4 && mm6_hub_unlocked()) {   /* [HUB] the rematch room: no intro screen */
        if (mm6_crossover_choose(MM6X_HUB)) { CycModRegs r; cyc_mod_regs(&r); r.a = 0; cyc_mod_set_regs(&r); mm6_hub_enter(); }
        return 0;
    }
    if (S.page == 3 && cell == 4 && mm6_wily3_tier() >= 2) {       /* [S3] Break Man / MM3's castle */
        int k = mm6_wily3_entry_stage();
        if (mm6_crossover_choose(k)) { CycModRegs r; cyc_mod_regs(&r); r.a = mm6_wily3_enter(k); cyc_mod_set_regs(&r); }
        return 0;
    }
    if (cell_stage(S.page, cell) >= 0 && mm6_crossover_choose(cell_stage(S.page, cell))) {
        CycModRegs r; cyc_mod_regs(&r); r.a = 0; cyc_mod_set_regs(&r);
    } else if (S.page == PAGE_MM6 && mm6_crossover_installed()) {
        CycModRegs r; cyc_mod_regs(&r);
        if (r.a == 8 && mm6_exit_fortress_choice(8) != 8) {          /* the MM6 fortress stage reached (mm6_exit.c) */
            r.a = (uint8_t)mm6_exit_fortress_choice(8); cyc_mod_set_regs(&r);
            mm6_crossover_choose(-1);
            return 0;
        }
        int qa = r.a == 0 ? mm6_crossover_qa_stage() : -1;
        if (mm6_crossover_choose(qa) && mm6x_is_wily2(qa)) { r.a = mm6_wily2_enter(qa); cyc_mod_set_regs(&r); }   /* castle map, no intro */
        else if (qa >= 0 && (mm6x_is_wily3(qa) || mm6x_is_break3(qa))) { r.a = mm6_wily3_enter(qa); cyc_mod_set_regs(&r); }   /* [S3] */
        else if (qa >= 0 && mm6x_is_mm4x(qa)) { r.a = mm6_wily4_enter(qa); cyc_mod_set_regs(&r); }   /* [S4] */
        else if (qa >= 0 && mm6x_is_wily1(qa)) { mm6_wily1_enter(-1); }   /* [S1] (no intro: straight in) */
        else if (qa >= 0 && mm6x_is_mm5x(qa)) { mm6_wily5_enter(-1); }   /* [S5] (no scene: straight in) */
    }
    return 0;
}

void mm6_select_show_mm2(void) { S.page = PAGE_MM2; }
void mm6_select_show_game(int g) { if (g >= 1 && g <= pages_now()) S.page = (uint8_t)g; }

void mm6_select_power(void)
{
    memset(&S, 0, sizeof S);   /* page 0: first_page() when the select opens */
    cyc_mod_remove_prg_read_override(CENTRE_OFF);
    if (!s_fitted) {
        dist_init();
        for (int g = 1; g <= GAMES; ++g) fit_page(g);
        fit_doc();                                                 /* [S3] */
        s_fitted = 1;
        char line[256] = ""; int n = 0;
        for (int g = 1; g <= GAMES; ++g)
            n += snprintf(line + n, sizeof line - (size_t)n, " MM%d:%s", g, s_fit[g].ok ? "ok" : "-");
        fprintf(stderr, "[select] portrait pages%s\n", line);
    }
    size_t size = cyc_mod_copy_cart_payload(NULL, 0);
    uint8_t *img = size >= 0x22000 + 0x1000 ? malloc(size) : NULL;
    s_have_mm6_tiles = img && cyc_mod_copy_cart_payload(img, size) == size;
    if (s_have_mm6_tiles) memcpy(s_mm6_tiles, img + 0x22000 + 0x800, 0x800);   /* gfxset $8A: bank $11 */
    free(img);
    /* Stock MM6 unless the player supplied another Mega Man ROM. */
    int on = 0;
    for (int g = 1; g <= GAMES; ++g) on |= s_rom[g] != NULL;
    nes_mod_set_function_hook_enabled("mm6.select.ready", on);
    nes_mod_set_function_hook_enabled("mm6.select.input", on);
    nes_mod_set_function_hook_enabled("mm6.select.choose", on);
    nes_mod_set_function_hook_enabled("mm6.select.fade-wait", on);
}

int mm6_select_json(char *out, unsigned long cap)
{
    int n = snprintf(out, cap, "\"page\":%d,\"pages\":[", S.page);
    for (int g = 1; g <= GAMES; ++g)
        n += snprintf(out + n, cap > (unsigned long)n ? cap - (unsigned long)n : 0, "%s{\"game\":%d,\"rom\":%s,\"sprites\":%d}",
                      g > 1 ? "," : "", g, s_fit[g].ok ? "true" : "false", s_fit[g].sprites);
    return n + snprintf(out + n, cap > (unsigned long)n ? cap - (unsigned long)n : 0, "]");
}

/* Savestate: the page and MM6's own screen as it was built. */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S) return -1;
    memcpy(S.magic, "M6SL", 4); memcpy(out, &S, sizeof S);
    return (int)sizeof S;
}
static int ss_valid(const uint8_t *in, int len)
{
    if (!len) return 1;
    return in && len == (int)sizeof S && !memcmp(in, "M6SL", 4) && in[4] <= PAGE_HUB && in[5] <= 1 && in[6] <= 3;
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&S, in, sizeof S); else memset(&S, 0, sizeof S);
    return 1;
}

void mm6_select_register(void)
{
    nes_mod_register_function_entry_plugin("mm6.select.ready", 0xF100, on_ready);
    nes_mod_register_function_entry_plugin("mm6.select.input", 0xF13A, on_input);
    nes_mod_register_function_entry_plugin("mm6.select.choose", 0xF18A, on_choose);
    nes_mod_register_function_entry_plugin("mm6.select.fade-wait", 0xC5F6, on_fade_wait);
    nes_mod_register_savestate_hook("mm6.select", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.select", ss_valid);
}
