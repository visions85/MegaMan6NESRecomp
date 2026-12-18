/* Mega Man 4 stages in the crossover (crossover stages 16-23 = MM4 stage
 * 0-7: bright toad drill pharaoh ring dust dive skull; [S4] 55-62 = MM4 stage 8-15, the
 * endgame: Cossack 1-4, Wily 1-4; internal stage s = mm6x_mm4_stage(k), 0-15).
 * [S4] Endgame rules (tools/crossover/mm4/MM4_ENDGAME_STAGES.md 6.2): a $00 section ends MM4's
 * walk; the sections after it get screens only from a warp (its section byte, or its destination
 * screen at the running total: Cossack 4's detour = screens $15-$16, Wily 3's shaft at 6) or by
 * following such a section. Wily 3's hub, arenas and Wily Machine room are reached by teleporter
 * pads, not by the walk: a hand-written page plan (build_stage: approach 0-5, shaft 6-8, hub 9,
 * arenas $0A / $0D / $0E-$0F, machine room $0B last; no scroll links from the hub on). Stages
 * without a boss door pair (Wily 3, Wily 4's lone $30 capsule room) get no MM6 doors
 * (door_page -1); the boss section goes last. Castle BG CHR variants are on the heap.
 *
 * - The ROM: --mm4-rom FILE / --mm-rom-dir, Mega Man 4 (USA) Rev 1 or Rev 0
 *   (the PRG checksum skips the 3 bytes that differ: bank $2C $B74A and
 *   $FFF0-$FFF1). MM4 has CHR-RAM; its 512 KB PRG is all there is.
 * - The layout (mm6x4_build): MM4 sections ($B530) and warps ($B540) become
 *   MM6 pages and scroll objects. Every MM4 section is a scroll lock; a
 *   horizontal section is one MM6 room, a vertical one is one room per screen.
 *   The boss door section, corridor and boss room go last (MM6's boss room is
 *   the last page); transitions to a page that is not the adjacent one use
 *   the scroll config's explicit page byte (39:82AD, bit 7). Stages longer
 *   than MM6's 32 pages drop dead-end side sections (Pharaoh's Balloon room).
 * - BG CHR: MM4 uploads a visual set (bank $28) at the start and a CHR stream
 *   (bank $29) on every section entry; each section's BG CHR is the state
 *   after the sections on its way from the start. The start CHR goes into the
 *   cartridge (mm6_crossover.c); the others are written into CHR-RAM here
 *   when the room changes (only when CHR-RAM holds one of the stage's own
 *   variants, so menus and loads are left alone).
 * - Palettes: MM4's section palette sets ($B550 / $B590), spawn-list palette
 *   commands (codes >= $C0) and the BG palette animation engine (bank $20
 *   $B800), run here on MM6's BG palette ($0360-$036F).
 * - Checkpoints: MM4's two per stage ($C88B / $C8A7) set MM6's restart page
 *   $0684 when the player reaches the trigger page.
 * - Gimmicks: Dust Man's breakable blocks (switch group 2, broken by a player
 *   shot) and stage 2's hidden blocks (collision $70, switch group 4: solid
 *   once the player touches a $5B switch, mm6x4_drill_blocks, with MM4's
 *   tile art program $8E).
 * - MM4's sprite split line (Toad's rain, Pharaoh's quicksand): on_split.
 * Runtime state is in RAM or in the "mm6.crossover4" savestate record. */
#include "mm6_crossover.h"
#include "mm6_crossover4.h"
#include "mm6_crossover5.h"
#include "mm6_layer4.h"
#include "mm6_set4.h"
#include "mm6_set1.h"   /* [H1] */
#include "mm6_wily4h.h"
#include "cyc_mod.h"
#include "cyc_core.h"
#include "mod_savestate.h"
#include "mod_function_hooks.h"
#include "mm6_wily5h.h"   /* [H5] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MM4_PRG_SIZE 0x80000u
#define MM4_PRG_FNV  0x24d4cd24u   /* FNV-1a of the PRG with bytes 0x5974A, 0x7FFF0, 0x7FFF1 zeroed */
#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))

static uint8_t *s_mm4;

static uint32_t fnv_masked(const uint8_t *p)
{
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < MM4_PRG_SIZE; ++i) {
        uint8_t b = (i == 0x5974Au || i == 0x7FFF0u || i == 0x7FFF1u) ? 0 : p[i];
        h = (h ^ b) * 16777619u;
    }
    return h;
}
int mm6_crossover_set_mm4_rom(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t head[16];
    uint8_t *prg = malloc(MM4_PRG_SIZE);
    int ok = prg && fread(head, 1, 16, f) == 16 && !memcmp(head, "NES\x1a", 4) && head[4] == 32 && head[5] == 0 &&
             !(head[6] & 4) && fread(prg, 1, MM4_PRG_SIZE, f) == MM4_PRG_SIZE && fnv_masked(prg) == MM4_PRG_FNV;
    fclose(f);
    if (!ok) { free(prg); fprintf(stderr, "[crossover] %s is not Mega Man 4 (USA)\n", path); return 0; }
    free(s_mm4); s_mm4 = prg;
    return 1;
}
int mm6_crossover_has_mm4(void) { return s_mm4 != NULL; }
const uint8_t *mm6_crossover_mm4(void) { return s_mm4; }

/* MM4 PRG: 8 KB bank b, CPU address a in that bank's window. */
static const uint8_t *m4(unsigned b, unsigned a) { return s_mm4 + b * 0x2000u + (a & 0x1FFFu); }
#define SB(s) (0x20u | (unsigned)(s))            /* stage bank, at $A000 */
/* fixed bank $3F at $E000, $3E at $C000 */
static uint8_t fixed(unsigned a) { return s_mm4[(a >= 0xE000 ? 0x3Fu : 0x3Eu) * 0x2000u + (a & 0x1FFFu)]; }

/* ---- stage analysis ------------------------------------------------------ */
typedef struct {
    uint8_t desc[16], first[16], reach[16], parent[16], keep[16];
    int nwarp;
    struct { uint8_t screen, flags, sect, dest; } warp[16];
    uint8_t sect_of[64];
} Sections;

static int nscreens(uint8_t d) { return d ? (d & 0x0F) + 1 : 0; }
static int dir_in(uint8_t d) { return (d & 0xE0) == 0x20 ? 'R' : (d & 0x80) ? 'U' : (d & 0x40) ? 'D' : 0; }

/* A screen with one block everywhere and no solid cell (Toad's section 4,
 * layouts 24-25: nothing leads there but the section order) */
static int empty_screen(int s, int sc)
{
    const uint8_t *lay = m4(SB(s), 0xA900u + *m4(SB(s), 0xB500 + (unsigned)sc) * 64u);
    for (int i = 0; i < 64; ++i) {
        if (lay[i] != lay[0]) return 0;
        for (int q = 0; q < 4; ++q) if (*m4(SB(s), 0xA400u + *m4(SB(s), 0xA500u + lay[i] * 4u + (unsigned)q)) >> 4) return 0;
    }
    return 1;
}
static int empty_section(int s, const Sections *S, int c)
{
    for (int k = 0; k < nscreens(S->desc[c]); ++k) if (!empty_screen(s, S->first[c] + k)) return 0;
    return 1;
}

#define W3_STAGE 14                     /* [S4] MM4 Wily 3 */
static void sections(int s, Sections *S)
{
    memset(S, 0, sizeof *S);
    memset(S->sect_of, 0xFF, sizeof S->sect_of);
    for (int i = 0; i < 16; ++i) {
        const uint8_t *w = m4(SB(s), 0xB540 + 4 * i);
        if (w[0] >= 0x80) break;
        S->warp[S->nwarp].screen = w[0]; S->warp[S->nwarp].flags = w[1];
        S->warp[S->nwarp].sect = w[2]; S->warp[S->nwarp].dest = w[3]; ++S->nwarp;
    }
    int screen = 0;
    if (s < 8) {                                    /* the Robot Master stages: running total (as before) */
        for (int i = 0; i < 16; ++i) {
            S->desc[i] = *m4(SB(s), 0xB530 + i);
            S->first[i] = (uint8_t)screen;
            int n = nscreens(S->desc[i]);
            for (int k = 0; k < n && screen + k < 64; ++k) S->sect_of[screen + k] = (uint8_t)i;
            screen += n;
            if (screen > 64) break;
        }
    } else {                                        /* [S4] the endgame: $00 ends the walk (see the top) */
        int walk = 1, prev = 0;
        for (int i = 0; i < 16; ++i) {
            uint8_t d = *m4(SB(s), 0xB530 + i);
            int f = -1;
            if (!d) { walk = 0; prev = 0; continue; }
            if (walk) f = screen;
            for (int w = 0; !walk && f < 0 && w < S->nwarp; ++w) if (S->warp[w].sect == i) f = S->warp[w].dest;
            if (!walk && f < 0 && prev) f = screen;
            for (int w = 0; !walk && f < 0 && w < S->nwarp; ++w) if (S->warp[w].dest == screen) f = screen;
            if (s == W3_STAGE && i == 15) f = 0x0E;    /* the third arena (MM4 3C:$8B8D by pad: screen $0E) */
            if (f < 0 || f + nscreens(d) > 64) { prev = 0; continue; }
            S->desc[i] = d; S->first[i] = (uint8_t)f;
            for (int k = 0; k < nscreens(d); ++k) S->sect_of[f + k] = (uint8_t)i;
            screen = f + nscreens(d); prev = 1;
        }
    }
    /* reachable sections from 0 (next section by its entry bits, warps) */
    memset(S->parent, 0xFF, sizeof S->parent);
    uint8_t q[16]; int qh = 0, qt = 0;
    S->reach[0] = 1; q[qt++] = 0;
    while (qh < qt) {
        int c = q[qh++];
        int last = S->first[c] + nscreens(S->desc[c]) - 1;
        int nx[17], nn = 0;
        if (c + 1 < 16 && dir_in(S->desc[c + 1]) && !(S->desc[c] & 0x10 && !(S->desc[c + 1] & 0x10) && 0)) nx[nn++] = c + 1;
        for (int w = 0; w < S->nwarp; ++w)
            if (S->warp[w].screen >= S->first[c] && S->warp[w].screen <= last && S->warp[w].sect < 16)
                nx[nn++] = s >= 8 && S->warp[w].dest < 64 && S->sect_of[S->warp[w].dest] < 16 ? S->sect_of[S->warp[w].dest] : S->warp[w].sect;   /* [S4] */
        for (int i = 0; i < nn; ++i)
            if (!S->reach[nx[i]] && S->desc[nx[i]] && !empty_section(s, S, nx[i])) { S->reach[nx[i]] = 1; S->parent[nx[i]] = (uint8_t)c; q[qt++] = (uint8_t)nx[i]; }
    }
    if (s == W3_STAGE) {                            /* [S4] Wily 3's plan: the pads' places (3C:$8B8D) */
        static const int8_t k_w3_parent[16] = {-1, 0, 1, 2, 3, 4, -2, 5, 7, 8, 9, 9, -2, 9, -2, 9};
        for (int i = 0; i < 16; ++i) {
            S->reach[i] = k_w3_parent[i] != -2 && S->desc[i];
            S->parent[i] = k_w3_parent[i] < 0 ? 0xFF : (uint8_t)k_w3_parent[i];
        }
    }
    for (int i = 0; i < 16; ++i) S->keep[i] = S->reach[i];
}

/* exits from section c (by MM4 screen): next section, warps */
static int sect_last(const Sections *S, int c) { return S->first[c] + nscreens(S->desc[c]) - 1; }

/* A section with no way out except back (and no boss door): a side room. */
static int dead_end(const Sections *S, int c)
{
    if (S->desc[c] & 0x10) return 0;
    if (c + 1 < 16 && S->desc[c + 1] && dir_in(S->desc[c + 1]) && S->keep[c + 1]) return 0;
    for (int w = 0; w < S->nwarp; ++w)
        if (S->warp[w].screen >= S->first[c] && S->warp[w].screen <= sect_last(S, c) && S->warp[w].sect != S->parent[c]) return 0;
    return 1;
}

#define NS4 16                          /* [S4] MM4 stages 0-15 (8-15: the endgame) */
#define MAXVAR 16
static M4Layout s_lay[NS4];
static uint8_t s_have[NS4];
static uint8_t (*s_chr[NS4])[0x1000];  /* BG CHR variants: [0] the start ([S4] heap, MAXVAR each) */
static int s_nvar[NS4], s_lo[NS4], s_hi[NS4];   /* variant count, differing tile range [lo, hi) */
static int8_t s_var_of_sect[NS4][16];
static uint8_t s_pal0[NS4][16];

const M4Layout *mm6x4_layout(int s) { return s >= 0 && s < NS4 && s_have[s] ? &s_lay[s] : NULL; }
const uint8_t *mm6x4_chr(int s) { return s_chr[s][0]; }
const uint8_t *mm6x4_palette(int s) { return s_pal0[s]; }

int mm6x4_cell(int s, int page, int x16, int y16, uint8_t tiles[4], uint8_t *pal)
{
    if (s < 0 || s >= NS4 || page < 0 || page >= s_lay[s].pages || x16 < 0 || x16 > 15 || y16 < 0 || y16 > 15) return -1;
    unsigned screen = (unsigned)s_lay[s].screen[page];
    uint8_t layout = *m4(SB(s), 0xB500 + screen);
    uint8_t blk = *m4(SB(s), 0xA900u + layout * 64u + (unsigned)(y16 >> 1) * 8u + (unsigned)(x16 >> 1));
    uint8_t mt = *m4(SB(s), 0xA500u + blk * 4u + (unsigned)(y16 & 1) * 2u + (unsigned)(x16 & 1));
    if (tiles) for (int t = 0; t < 4; ++t) tiles[t] = *m4(SB(s), 0xA000u + 0x100u * (unsigned)t + mt);
    uint8_t attr = *m4(SB(s), 0xA400u + mt);
    if (pal) *pal = attr & 3;
    return attr >> 4;
}

/* CHR-RAM uploads: visual set (bank $28, [bank, pages, src page, PPU page],
 * optional 8 palette bytes first) and stream (bank $29, the count in tiles). */
/* [S4] offs (optional): the PRG offset each 16-byte tile of the 8 KB came from (0 = none);
 * pal (optional): the 8 sprite colours of the record's header, when it has one */
static void upload_x(uint8_t *chr, uint32_t *offs, uint8_t *pal, unsigned table_bank, unsigned lo, unsigned hi, unsigned id, int tiles)
{
    unsigned p = *m4(table_bank, lo + id) | *m4(table_bank, hi + id) << 8;
    if (p < 0xA000) return;
    uint32_t at = table_bank * 0x2000u + (p & 0x1FFFu);
    if (!(s_mm4[at] & 0x80)) { if (pal) memcpy(pal, s_mm4 + at, 8); at += 8; } else at += 1;
    for (int r = 0; r < 16 && at + 4 <= MM4_PRG_SIZE && s_mm4[at] < 0x80; ++r, at += 4) {
        unsigned bank = s_mm4[at], count = s_mm4[at + 1], src = s_mm4[at + 2], ppu = s_mm4[at + 3];
        uint32_t from = bank * 0x2000u + src * 0x100u - 0x8000u, len = count * (tiles ? 16u : 256u);
        if (src < 0x80 || from + len > MM4_PRG_SIZE || ppu * 0x100u + len > 0x2000u) continue;
        if (chr) memcpy(chr + ppu * 0x100u, s_mm4 + from, len);
        if (offs) for (uint32_t t = 0; t < len / 16u; ++t) offs[ppu * 16u + t] = from + 16u * t;
    }
}
static void upload(uint8_t *chr, unsigned table_bank, unsigned lo, unsigned hi, unsigned id, int tiles)
{
    upload_x(chr, NULL, NULL, table_bank, lo, hi, id, tiles);
}
static void section_chr(int s, const Sections *S, int c, uint8_t out[0x1000])
{
    uint8_t chr[0x2000] = {0};
    upload(chr, 0x28, 0xB800, 0xB870, (unsigned)s, 0);
    int chain[16], n = 0;
    for (int x = c; x != 0 && x != 0xFF && n < 16; x = S->parent[x]) chain[n++] = x;
    while (n--) upload(chr, 0x29, 0xB800, 0xB860, *m4(SB(s), 0xB560 + chain[n]), 1);
    memcpy(out, chr, 0x1000);
}

static void add_exit(M4Obj *o, int kind, int dest)
{
    for (int i = 0; i < o->n; ++i) if (o->kind[i] == kind) return;
    if (o->n < 6) { o->kind[o->n] = (uint8_t)kind; o->dest[o->n++] = (uint8_t)(dest < 0 ? 0xFF : dest); }
}
/* MM6 kind (+ page byte) for a move from page ps to pt; dir 'R', 'U', 'D'. */
static void exit_to(M4Obj *o, int dir, int ps, int pt)
{
    if (dir == 'R') { add_exit(o, 5, pt == ps + 1 ? -1 : pt - 1); return; }
    int fwd = dir == 'D' ? 1 : 2, back = dir == 'D' ? 3 : 4;
    if (pt == ps + 1) add_exit(o, fwd, -1);
    else if (pt == ps - 1) add_exit(o, back, -1);
    else if (pt > 0) add_exit(o, fwd, pt - 1);
    else add_exit(o, back, pt + 1);
}

/* [S4] the sprite half too, with each tile's PRG offset and the sprite colours (palettes 2-3) a
 * section shows (for mm6_enemies4x.c) */
static void section_chr_x(int s, const Sections *S, int c, uint8_t *out8k, uint32_t offs[512], uint8_t pal[8])
{
    uint8_t chr[0x2000] = {0};
    if (offs) memset(offs, 0, 512 * sizeof *offs);
    upload_x(chr, offs, pal, 0x28, 0xB800, 0xB870, (unsigned)s, 0);
    int chain[16], n = 0;
    for (int x = c; x != 0 && x != 0xFF && n < 16; x = S->parent[x]) chain[n++] = x;
    while (n--) upload_x(chr, offs, pal, 0x29, 0xB800, 0xB860, *m4(SB(s), 0xB560 + chain[n]), 1);
    if (out8k) memcpy(out8k, chr, 0x2000);
}
int mm6x4_sections(int s, uint8_t first[16], uint8_t count[16])
{
    if (!s_mm4 || s < 0 || s >= NS4) return 0;
    Sections S; sections(s, &S);
    for (int i = 0; i < 16; ++i) { first[i] = S.first[i]; count[i] = S.keep[i] ? (uint8_t)nscreens(S.desc[i]) : 0; }
    return 1;
}
int mm6x4_sprite_chr(int s, int sect, uint32_t offs[256], uint8_t pal[8])
{
    if (!s_mm4 || s < 0 || s >= NS4 || sect < 0 || sect > 15) return 0;
    Sections S; sections(s, &S);
    uint32_t all[512];
    memset(pal, 0x0F, 8);
    section_chr_x(s, &S, sect, NULL, all, pal);
    memcpy(offs, all + 256, 256 * sizeof *offs);   /* MM4's sprites: PPU $1000 */
    return 1;
}

static int build_stage(int s)
{
    Sections S; sections(s, &S);
    M4Layout *L = &s_lay[s];
    memset(L, 0, sizeof *L);
    memset(L->page_of, -1, sizeof L->page_of);
    /* the boss door sections: corridor D1, boss room D2; A = the section before D1 */
    int d1 = -1, boss = -1;
    for (int i = 0; i + 1 < 16; ++i) if (S.reach[i] && (S.desc[i] & 0x10) && (S.desc[i + 1] & 0x10)) { d1 = i; break; }
    if (s >= 8 && d1 < 0) {                         /* [S4] no door pair: the lone boss section last, no doors */
        for (int i = 0; i < 16; ++i) if (S.reach[i] && (S.desc[i] & 0x10)) boss = i;
        if (s == W3_STAGE) boss = 11;               /* Wily 3: the Wily Machine room ($0B) */
        if (boss < 0) return 0;
    } else if (d1 < 1 || !S.reach[d1 - 1] || !S.reach[d1 + 1]) return 0;
    int a = boss >= 0 ? -1 : d1 - 1;
    #define LAST(i) ((i) == a || (i) == d1 || (boss < 0 && (i) == d1 + 1) || (i) == boss)
    /* MM6 has 32 pages: drop side rooms that lead nowhere */
    int total = 0;
    for (int i = 0; i < 16; ++i) if (S.keep[i]) total += nscreens(S.desc[i]);
    for (int i = 15; i >= 0 && total > M4_MAX_PAGES; --i)
        if (S.keep[i] && !LAST(i) && i != 0 && dead_end(&S, i)) {
            S.keep[i] = 0; total -= nscreens(S.desc[i]); L->dropped += nscreens(S.desc[i]);
        }
    if (total > M4_MAX_PAGES) return 0;
    int order[16], no = 0;
    for (int i = 0; i < 16; ++i) if (S.keep[i] && !LAST(i)) order[no++] = i;
    if (boss >= 0) order[no++] = boss;
    else { order[no++] = a; order[no++] = d1; order[no++] = d1 + 1; }
    #undef LAST
    for (int o = 0; o < no; ++o)
        for (int k = 0; k < nscreens(S.desc[order[o]]); ++k) {
            int sc = S.first[order[o]] + k;
            L->screen[L->pages] = (int8_t)sc; L->section[L->pages] = (int8_t)order[o];
            L->page_of[sc] = (int8_t)L->pages++;
        }
    L->door_page = a < 0 ? -1 : L->page_of[sect_last(&S, a)];
    /* scroll objects: one per page of a vertical section / single screen; first
     * (x $40, may scroll right) and last (x $C0, may scroll left) of a horizontal one */
    int obj_first[64], obj_last[64];
    for (int o = 0; o < no; ++o) {
        int c = order[o], f = S.first[c], l = sect_last(&S, c);
        int horiz = (S.desc[c] & 0x20) && l > f;
        for (int sc = f; sc <= l; ++sc) {
            if (L->nobj + 2 > M4_MAX_OBJS) return 0;
            int p = L->page_of[sc];
            if (horiz && sc != f && sc != l) { obj_first[sc] = obj_last[sc] = -1; continue; }
            M4Obj *ob = &L->obj[L->nobj];
            ob->page = (uint8_t)p; ob->x = !horiz ? 0x80 : sc == f ? 0x40 : 0xC0;
            ob->flags = !horiz ? 0 : sc == f ? 1 : 2;
            ob->door = boss >= 0 ? 0 : c == d1 ? 2 : c == d1 + 1 ? 3 : (c == a && sc == l) ? 1 : 0;
            obj_first[sc] = obj_last[sc] = L->nobj++;
        }
    }
    /* moves: inside a vertical section; to the next section (its entry bits);
     * back to the previous one (vertical); warps */
    for (int o = 0; o < no; ++o) {
        int c = order[o], f = S.first[c], l = sect_last(&S, c), d = dir_in(S.desc[c]);
        if (!(S.desc[c] & 0x20) || l == f)
            for (int sc = f; sc < l && (d == 'U' || d == 'D'); ++sc) {
                exit_to(&L->obj[obj_last[sc]], d, L->page_of[sc], L->page_of[sc + 1]);
                exit_to(&L->obj[obj_first[sc + 1]], d == 'U' ? 'D' : 'U', L->page_of[sc + 1], L->page_of[sc]);
            }
        if (c + 1 < 16 && S.keep[c + 1] && dir_in(S.desc[c + 1]) && c != a && c != d1 && (boss >= 0 || c != d1 + 1) && c != boss &&
            !(s == W3_STAGE && c >= 9)) {           /* [S4] Wily 3: pads from the hub on */
            int nd = dir_in(S.desc[c + 1]), nf = S.first[c + 1];
            if (obj_last[l] >= 0) exit_to(&L->obj[obj_last[l]], nd, L->page_of[l], L->page_of[nf]);
            if (nd != 'R' && obj_first[nf] >= 0) exit_to(&L->obj[obj_first[nf]], nd == 'U' ? 'D' : 'U', L->page_of[nf], L->page_of[l]);
        }
    }
    for (int w = 0; w < S.nwarp; ++w) {
        int sc = S.warp[w].screen, dst = S.warp[w].dest;
        if (sc >= 64 || dst >= 64 || L->page_of[sc] < 0 || L->page_of[dst] < 0) continue;
        int dir = (S.warp[w].flags & 0x80) ? 'U' : (S.warp[w].flags & 0x40) ? 'D' : 'R';
        int oi = obj_first[sc] >= 0 ? obj_first[sc] : -1;
        int c = S.sect_of[sc];
        if (c < 16 && sc == sect_last(&S, c) && obj_last[sc] >= 0) oi = obj_last[sc];
        if (oi < 0) { fprintf(stderr, "[crossover] MM4 stage %d: warp at screen %d inside a room\n", s, sc); continue; }
        exit_to(&L->obj[oi], dir, L->page_of[sc], L->page_of[dst]);
    }
    /* checkpoints: fixed $C88B[stage*2 + cp] trigger screen, $C8A7 + stage*8 + cp*4 restart */
    for (int cp = 0; cp < 2; ++cp) {
        int trig = fixed(0xC88B + (unsigned)s * 2 + (unsigned)cp), start = fixed(0xC8A7 + (unsigned)s * 8 + (unsigned)(cp + 1) * 4);
        L->cp_trigger[cp] = trig < 64 ? L->page_of[trig] : -1;
        L->cp_start[cp] = start < 64 ? L->page_of[start] : -1;
    }
    /* BG CHR per section (variants), the start palette */
    s_nvar[s] = 1;
    memset(s_var_of_sect[s], 0, sizeof s_var_of_sect[s]);
    if (!s_chr[s] && !(s_chr[s] = malloc(MAXVAR * sizeof *s_chr[s]))) return 0;
    section_chr(s, &S, 0, s_chr[s][0]);
    for (int c = 1; c < 16; ++c) {
        if (!S.keep[c]) continue;
        uint8_t tmp[0x1000];
        section_chr(s, &S, c, tmp);
        int v = 0;
        while (v < s_nvar[s] && memcmp(s_chr[s][v], tmp, 0x1000)) ++v;
        if (v == s_nvar[s]) { if (v == (s < 8 ? 8 : MAXVAR)) return 0; memcpy(s_chr[s][s_nvar[s]++], tmp, 0x1000); }
        s_var_of_sect[s][c] = (int8_t)v;
    }
    s_lo[s] = 256; s_hi[s] = 0;
    for (int v = 1; v < s_nvar[s]; ++v)
        for (int t = 0; t < 256; ++t)
            if (memcmp(s_chr[s][v] + 16 * t, s_chr[s][0] + 16 * t, 16)) { if (t < s_lo[s]) s_lo[s] = t; if (t + 1 > s_hi[s]) s_hi[s] = t + 1; }
    memcpy(s_pal0[s], m4(SB(s), 0xB590), 16);
    return 1;
}

int mm6x4_build(void)
{
    if (!s_mm4) return 0;
    int any = 0;
    for (int s = 0; s < NS4; ++s) {
        s_have[s] = (uint8_t)build_stage(s);
        if (!s_have[s]) fprintf(stderr, "[crossover] MM4 stage %d: layout does not fit MM6\n", s);
        if (s_have[s] && getenv("MM6X_LAYOUT")) {           /* QA: the page / object plan */
            const M4Layout *L = &s_lay[s];
            fprintf(stderr, "[crossover] MM4 stage %d: %d pages, door page %d, checkpoints %d->%d %d->%d, dropped %d\n  pages:", s,
                    L->pages, L->door_page, L->cp_trigger[0], L->cp_start[0], L->cp_trigger[1], L->cp_start[1], L->dropped);
            for (int p = 0; p < L->pages; ++p) fprintf(stderr, " %d:s%d/%d", p, L->screen[p], L->section[p]);
            for (int i = 0; i < L->nobj; ++i) {
                const M4Obj *o = &L->obj[i];
                fprintf(stderr, "\n  obj p%d x%02X fl%d door%d:", o->page, o->x, o->flags, o->door);
                for (int e = 0; e < o->n; ++e) fprintf(stderr, " k%d->%d", o->kind[e], o->dest[e] == 0xFF ? -1 : o->dest[e]);
            }
            fprintf(stderr, "\n");
        }
        any |= s_have[s];
    }
    return any;
}

/* MM4's beam lands on the first floor at or below feet $4C under x $80; MM6's
 * first floor test is at Y >= 3F:E092 (feet + $0B), so start it in the cell
 * above that floor (per restart page: mm6_crossover.c follows $0684). */
uint8_t mm6x4_beam_y(int s, int page, int (*solid_top)(int s, int page, int x16, int y16))
{
    /* MM6 tests for a floor only once the beam is at or below this Y: the
     * first floor under x16 7-8 from MM4's feet test ($4C) down, per page
     * (the stage start or a checkpoint's restart page). */
    for (int y16 = 0x4C >> 4; y16 < 15; ++y16)
        for (int x16 = 7; x16 <= 8; ++x16)
            if (solid_top(s, page, x16, y16) && !solid_top(s, page, x16, y16 - 1)) {   /* a top surface (Dust: the ceiling reaches row 4) */
                int y = y16 * 16 - 0x0B - 15;
                return (uint8_t)(y < 0x20 ? 0x20 : y);
            }
    return 0x70;
}

/* ---- runtime ------------------------------------------------------------- */
typedef struct {
    uint8_t stage, sect, prog[4], delay[4], frame[4];
    uint8_t cam_lo, cam_hi, pal[16], valid;
} Rt;
static Rt s_rt;

static int page_now(int s) { int p = R(0x57); return p < s_lay[s].pages ? p : -1; }

static void put_palette(const uint8_t *pal16)
{
    for (int i = 0; i < 16; ++i) { W(0x0360 + i, pal16[i] & 0x3F); s_rt.pal[i] = pal16[i] & 0x3F; }
    W(0x46, 1);
}
static void put_row(int row, const uint8_t *c3, int with0, uint8_t c0)
{
    if (with0) { W(0x0360, c0); s_rt.pal[0] = c0; }
    for (int i = 0; i < 3; ++i) { W(0x0360 + row * 4 + 1 + i, c3[i]); s_rt.pal[row * 4 + 1 + i] = c3[i]; }
    W(0x46, 1);
}
/* E1 (enemy AIs): Bright's lights-out and Escaroo's BG palette rows.
 * mm6x4_bg_dim: the stage tick asks, every frame, for the BG palette shown minus
 * `amount` (MM4 L_E429: below $00 -> $0F); mm6x4_frame applies it after its own
 * palette work and its "fresh" check accepts the dimmed palette. Transient: no
 * savestate (the tick re-asks every frame from en_stage_ram). */
static uint8_t s_dim_req, s_dim_last;
static uint8_t dim_col(uint8_t c, int a) { int v = (c & 0x3F) - a; return v < 0 ? 0x0F : (uint8_t)v; }
void mm6x4_bg_dim(int k, int amount) { (void)k; s_dim_req = (uint8_t)amount; }
void mm6x4_bg_row(int k, int row, const uint8_t c[3])
{
    if (s_rt.valid && s_rt.stage == mm6x_mm4_stage(k) && row >= 0 && row < 4) put_row(row, c, 0, 0);
}
/* [W4b] the Wily Capsule's scenes (mm6_boss4w_capsule.c): the backdrop ($0610 flash / siren), the whole BG
 * palette (the final scene's fade, MM4 $35:$B924 - level) and a palette program on a row (MM4 pal_anim_prog) */
void mm6x4_bg_col0(int k, uint8_t c)
{
    if (s_rt.valid && s_rt.stage == mm6x_mm4_stage(k) && (s_rt.pal[0] != (c & 0x3F) || (R(0x0360) & 0x3F) != (c & 0x3F))) { W(0x0360, c & 0x3F); s_rt.pal[0] = c & 0x3F; W(0x46, 1); }
}
void mm6x4_bg_palette(int k, const uint8_t pal16[16])
{
    if (s_rt.valid && s_rt.stage == mm6x_mm4_stage(k)) put_palette(pal16);
}
void mm6x4_bg_prog(int k, int row, uint8_t prog)
{
    if (s_rt.valid && s_rt.stage == mm6x_mm4_stage(k) && row >= 0 && row < 4) { s_rt.prog[row] = prog; s_rt.frame[row] = 0; s_rt.delay[row] = 0; }
}
static int pal_shown(void)                /* $0360 = ours, possibly dimmed by $10-$40 */
{
    for (int a = 0; a <= 0x40; a += 0x10) {
        int ok = 1;
        for (int i = 0; i < 16 && ok; ++i)
            if ((R(0x0360 + i) & 0x3F) != (a ? dim_col(s_rt.pal[i], a) : s_rt.pal[i])) ok = 0;
        if (ok) return 1;
    }
    return 0;
}
static void apply_dim(void)
{
    int a = s_dim_req, ch = 0;
    s_dim_req = 0;
    if (!a && !s_dim_last) return;
    s_dim_last = (uint8_t)a;
    for (int i = 0; i < 16; ++i) {
        uint8_t c = a ? dim_col(s_rt.pal[i], a) : s_rt.pal[i];
        if ((R(0x0360 + i) & 0x3F) != c) { W(0x0360 + i, c); ch = 1; }
    }
    if (ch) W(0x46, 1);
}
/* MM4 L_CEE1: a nonzero palette set loads its 16 colours and seeds the 4 programs
 * (one equal to the running program is not restarted) */
static void palette_set(int s, int set)
{
    if (!set) return;
    put_palette(m4(SB(s), 0xB590u + 20u * (unsigned)set));
    for (int r = 0; r < 4; ++r) {
        uint8_t p = *m4(SB(s), 0xB5A0u + 20u * (unsigned)set + (unsigned)r);
        if (p == s_rt.prog[r]) continue;
        s_rt.prog[r] = p; s_rt.frame[r] = 0; s_rt.delay[r] = 0;
    }
}
/* bank $20 $B800: one step of row r's program */
static void pal_anim(int r)
{
    unsigned p = s_rt.prog[r] & 0x7F;
    unsigned at = *m4(0x20, 0xBD2C + p) | *m4(0x20, 0xBD6C + p) << 8;
    if (at < 0xA000) { s_rt.prog[r] = 0; return; }
    const uint8_t *d = m4(0x20, at);
    uint8_t a = s_rt.delay[r]++;
    if (a != d[1]) return;
    s_rt.delay[r] = 0;
    a = s_rt.frame[r]++;
    if (a == d[0]) s_rt.frame[r] = 0;
    uint8_t id = d[2 + s_rt.frame[r]];
    if (!id) { s_rt.prog[r] = 0; return; }
    unsigned rec = 0xB8C7u + 3u * id;
    for (int i = 0; i < 3; ++i) {
        uint8_t c = *m4(0x20, rec + (unsigned)i);
        if (c & 0x80) { W(0x0360, c & 0x3F); s_rt.pal[0] = c & 0x3F; break; }
        if (c < 0x40) { W(0x0360 + r * 4 + 1 + i, c); s_rt.pal[r * 4 + 1 + i] = c; }
    }
    if ((s_rt.prog[r] & 0xFF) == 0x87 && !R(0x0642))  /* BG row 2 also to sprite palette 2 (L_B8BA: 4 bytes); not over a boss's */
        for (int i = 0; i < 4; ++i) W(0x0378 + i, R(0x0368 + i));
    W(0x46, 1);
}
/* bank $38 L_8080, codes >= $C0: row = $84ED[i]; value $851D[i]: bit 7 = run that
 * program on the row, else the row's colours from $854D + 4 * value */
static void command(int s, uint8_t code)
{
    (void)s;
    unsigned i = code & 0x3F;
    uint8_t row = *m4(0x38, 0x84ED + i) & 3, v = *m4(0x38, 0x851D + i);
    if (v & 0x80) {
        if (v == s_rt.prog[row]) return;
        s_rt.prog[row] = v; s_rt.frame[row] = 0; s_rt.delay[row] = 0;
        return;
    }
    s_rt.prog[row] = 0;
    put_row(row, m4(0x38, 0x854Eu + 4u * v), row == 0, *m4(0x38, 0x854Du + 4u * v));
}
/* spawn-list commands whose (screen, x) entered the camera window [cam, cam + 255] */
static void commands(int s, int cam_old, int cam_new)
{
    for (int i = 0; i < 128; ++i) {
        uint8_t sc = *m4(SB(s), 0xB100 + i);
        if (sc == 0xFF) break;
        uint8_t code = *m4(SB(s), 0xB280 + i);
        if (code < 0xC0 || sc >= 64 || s_lay[s].page_of[sc] < 0) continue;
        int pos = sc * 256 + *m4(SB(s), 0xB180 + i);
        int in_new = pos >= cam_new && pos <= cam_new + 255, in_old = cam_old >= 0 && pos >= cam_old && pos <= cam_old + 255;
        if (in_new && !in_old) command(s, code);
    }
}

/* Stage 2's hidden blocks (type $5B, bank $3D $AD0C; MM4_ENEMIES_0-3.md $5B): the
 * player touching a $5B sets $0670[screen] = $70, so the screen's collision-$70
 * cells read solid (fixed $D60E; air before), starts pal-anim program $8E (the
 * blocks' colours fading in) on row 2, and once it ends draws them in palette 1.
 * Here the cells are switch group 4 (mm6_crossover.c: air, then solid in palette
 * 1); MM4 switches per screen, one group here, so the first switch shows them all.
 * Called by the $5B's AI (mm6_enemies4_drill.c). */
void mm6x4_drill_blocks(int k)
{
    int s = mm6x_mm4_stage(k);
    if (s != 2 || !s_have[s] || mm6x_group_on(k, 4)) return;   /* already shown (MM6's $0340 bits) */
    mm6_crossover_switch_group(k, 4);
    if (s_rt.valid && s_rt.stage == s) { s_rt.prog[2] = 0x8E; s_rt.frame[2] = 0; s_rt.delay[2] = 0; }
}
/* Dust Man's breakable blocks: a player shot (slots 1-3, types $09-$0F) breaks the cell it touches */
static void dust_blocks(int k)
{
    for (int sl = 1; sl <= 3; ++sl) {
        uint8_t t = R(0x03A0 + sl);
        if (t < 0x09 || t > 0x0F) continue;
        int x = R(0x046F + sl) << 8 | R(0x0486 + sl), y = mm6x4_layer_y(k, x, R(0x04CB + sl));   /* [D] the press's shift */
        int c = y < 0 ? -1 : mm6_crossover_switch_at(k, x, y, 2);
        if (c < 0) continue;
        mm6_crossover_switch(k, c);
        W(0x03A0 + sl, 0); W(0x03FC + sl, 0xFF);
    }
}

/* BG CHR: when CHR-RAM holds one of this stage's variants (over the tiles that
 * differ) and it is not the room's, write the room's */
static void room_chr(int s, int sect)
{
    if (s_nvar[s] < 2 || sect < 0 || sect > 15) return;
    size_t len = 0;
    const uint8_t *ram = cyc_chr_ram(&len);
    if (!ram || len < 0x1000) return;
    int want = s_var_of_sect[s][sect], lo = s_lo[s] * 16, hi = s_hi[s] * 16, have = -1;
    for (int v = 0; v < s_nvar[s] && have < 0; ++v)
        if (!memcmp(ram + lo, s_chr[s][v] + lo, (size_t)(hi - lo))) have = v;
    if (have < 0 || have == want) return;
    for (int i = lo; i < hi; ++i)
        if (ram[i] != s_chr[s][want][i]) cyc_mod_chr_poke((uint16_t)i, s_chr[s][want][i]);
}

void mm6x4_frame(int k)
{
    int s = mm6x_mm4_stage(k);            /* [S4] 0-15 */
    mm6x4_layer_frame(k);                 /* the split layer an AI asked for (mm6_layer4.c) */
    if (s < 0 || s >= NS4 || !s_have[s] || cyc_mod_isolated() || R(0x51) != 0) return;
    /* in play: a scroll object, or the player (MM6 types 3 / 4); not from the boss's
     * weapon-get screen on (mm6_weapons.c W_GET $0698, cleared at the next stage entry) */
    if ((R(0x03A0 + 0x16) != 0x80 && R(0x03A0) != 0x03 && R(0x03A0) != 0x04) || R(0x0698)) { s_rt.valid = 0; return; }
    int page = page_now(s);
    if (page < 0) return;
    const M4Layout *L = &s_lay[s];
    int sect = L->section[page];
    /* (re)start: MM6 loaded the stage palette over ours */
    int fresh = !s_rt.valid || s_rt.stage != s;
    if (!fresh && !pal_shown()) fresh = 1;
    if (fresh) {
        memset(&s_rt, 0, sizeof s_rt);
        s_rt.stage = (uint8_t)s; s_rt.valid = 1; s_rt.sect = 0xFF;
        /* the checkpoint's palette set (fixed $C8A7 + 4 cp + 3), else set 0; then the
         * sets of the sections entered from there up to this page (L_CEE1), so a
         * restart past a section change shows that section's colours */
        int set = 0, from = 0;
        int w3 = s == 14 ? mm6_wily4h_section(page) : -1;   /* [H4] Wily 3 from the hub on: MM4's section (3C:$8BA3) */
        if (w3 >= 0 && mm6_wily4h_warped() && *m4(SB(s), 0xB550 + (unsigned)w3)) { set = *m4(SB(s), 0xB550 + (unsigned)w3); from = page; }
        else for (int cp = 1; cp >= 0; --cp)
            if (L->cp_start[cp] >= 0 && R(0x0684) == L->cp_start[cp] && page == L->cp_start[cp]) {
                set = fixed(0xC8A7 + (unsigned)s * 8 + (unsigned)(cp + 1) * 4 + 3); from = page; break;
            }
        for (int p = from + 1; p <= page; ++p) {
            int ps = *m4(SB(s), 0xB550 + (unsigned)(s == 14 && mm6_wily4h_section(p) >= 0 ? mm6_wily4h_section(p) : L->section[p]));   /* [H4] */
            if (L->section[p] != L->section[p - 1] && ps) set = ps;
        }
        put_palette(m4(SB(s), 0xB590u + 20u * (unsigned)set));
        for (int r = 0; r < 4; ++r) s_rt.prog[r] = *m4(SB(s), 0xB5A0u + 20u * (unsigned)set + (unsigned)r);
        s_rt.sect = (uint8_t)sect;
        int cam = L->screen[page] * 256 + R(0x56);
        s_rt.cam_lo = (uint8_t)cam; s_rt.cam_hi = (uint8_t)(cam >> 8);
        commands(s, -1, cam);
    }
    if (sect != s_rt.sect) {
        int ps = s == 14 && mm6_wily4h_section(page) >= 0 ? mm6_wily4h_section(page) : sect;   /* [H4] Wily 3: MM4's section */
        palette_set(s, *m4(SB(s), 0xB550 + (unsigned)ps)); s_rt.sect = (uint8_t)sect;
    }
    int cam = L->screen[page] * 256 + R(0x56), old = s_rt.cam_lo | s_rt.cam_hi << 8;
    if (cam != old) { commands(s, old, cam); s_rt.cam_lo = (uint8_t)cam; s_rt.cam_hi = (uint8_t)(cam >> 8); }
    for (int r = 3; r >= 0; --r) if (s_rt.prog[r] & 0x80) pal_anim(r);
    apply_dim();
    room_chr(s, sect);
    /* checkpoints: MM6 restarts at $0684 (0 = the stage start) */
    for (int cp = 0; cp < 2; ++cp)
        if (L->cp_trigger[cp] >= 0 && L->cp_start[cp] >= 0 && page == L->cp_trigger[cp]) {
            int now = R(0x0684) == L->cp_start[1] && L->cp_start[1] > 0 ? 2 : R(0x0684) == L->cp_start[0] && L->cp_start[0] > 0 ? 1 : 0;
            if (now < cp + 1) { W(0x0684, L->cp_start[cp]); W(0x0685, 0); W(0x0686, 0); }
        }
    if (s == 5) dust_blocks(k);
}

/* ---- MM4's weather_split_y ($EF; fixed L_DE0C): an entity sprite whose OAM y
 * is greater than the line gets the behind-BG bit. Toad (stage 1): line 1 in
 * the rain sections ($CFA1: 1, 2, 3, 7, 8); Pharaoh (3): $B8 ($C87B) on screens
 * below $0C outside section 3 (the quicksand; MM4 clears it there, L_CF6x).
 * Here: over the sprites of MM6's object pass (from the index the pass started
 * at, after the HUD: mm6_weapons.c keeps it in $06F1), when the pass ends
 * (3F:E27A, or E283 when OAM is full). Every other stage: no line. */
static int split_y(void)
{
    if (!s_rt.valid || mm6x_mm4_stage(mm6_crossover_current()) != s_rt.stage) return 0;
    int s = s_rt.stage, page = page_now(s);
    if (page < 0) return 0;
    int sect = s_lay[s].section[page];
    if (s == 1) return sect == 1 || sect == 2 || sect == 3 || sect == 7 || sect == 8;
    if (s == 3) return s_lay[s].screen[page] < 0x0C && sect != 3 ? 0xB8 : 0;
    return 0;
}
static int on_split(uint16_t addr)
{
    (void)addr;
    if (cyc_mod_isolated() || R(0x51) != 0) return 0;
    if (mm6x_is_mm4x(mm6_crossover_current())) { mm6_set4_sprites(addr); return 0; }   /* [H4] the castle: mm6_set4.c */
    if (mm6x_is_mm1(mm6_crossover_current())) { mm6_set1_sprites(); return 0; }   /* [H1] MM1 zone_priority_override (mm6_set1.c) */
    if (mm6x_game_of(mm6_crossover_current()) == 5) mm6_wily5h_sprites();   /* [H5] Wily 3's pads, the refights' return orb */
    if (mm6x_is_mm5x(mm6_crossover_current())) { mm6x5_sprites(); return 0; }   /* [S5] MM5's castle: foreground cells */
    if (mm6_crossover_current() >= 32) return 0;                       /* MM1: no sprite split / foreground cells (step 7 may add one) */
    if (mm6_crossover_current() >= 24) { mm6x5_sprites(); return 0; }   /* MM5's foreground cells (mm6_crossover5.c) */
    if (mm6x_mm2_stage(mm6_crossover_current()) == 1) { mm6x2_air_sprites(); return 0; }   /* Air Man's clouds (mm6_crossover.c) */
    int y = split_y();
    if (!y) return 0;
    for (int i = R(0x06F1) & 0xFC; i < 256; i += 4)
        if (R(0x0200 + i) > y) W(0x0202 + i, R(0x0202 + i) | 0x20);
    return 0;
}

/* ---- savestate ------------------------------------------------------------ */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof s_rt) return -1;
    memcpy(out, &s_rt, sizeof s_rt);
    return (int)sizeof s_rt;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof s_rt); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&s_rt, in, sizeof s_rt); else memset(&s_rt, 0, sizeof s_rt);
    return 1;
}
void mm6x4_register(void)
{
    nes_mod_register_savestate_hook("mm6.crossover4", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.crossover4", ss_valid);
    static const struct { const char *id; uint16_t addr; } k_split[] = {{"mm6.x4.split", 0xE27A}, {"mm6.x4.split-full", 0xE283}};
    for (unsigned i = 0; i < 2; ++i)
        if (!nes_mod_register_function_entry_plugin(k_split[i].id, k_split[i].addr, on_split) ||
            !nes_mod_set_function_hook_enabled(k_split[i].id, 1))
            fprintf(stderr, "[crossover4] hook %s not registered\n", k_split[i].id);
    mm6x4_layer_register();
}
