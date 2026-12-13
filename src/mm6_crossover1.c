/* Mega Man 1 stages in the crossover (crossover stages 32-37 = MM1 stage
 * 0-5: cut ice bomb fire elec guts).
 *
 * MM1's stage format is MM2's at other addresses (tools/crossover/mm1/
 * MM1_ENEMIES_0-2.md section 2), converted through the MM4 / MM5 layout path
 * (mm6_crossover4.h's M4Layout) like mm6_crossover5.c:
 * - The ROM: --mm1-rom FILE / --mm-rom-dir, Mega Man (USA): 128 KB PRG (UNROM,
 *   CHR-RAM). It goes into the cartridge at banks 500-515 (mm6_crossover.c).
 * - The layout (mm6x1_build): rooms stage $8C71 (low 5 bits extra screens,
 *   $20 / $40 / $80 = the next room is entered right / down / up, 0 = the boss
 *   room). Screens are consecutive, so MM6 page = MM1 screen (at most 24). A
 *   multi-screen room scrolls horizontally; every room is a scroll lock. A
 *   vertical entry may be undone (MM1 05:$938B), a right one may not. Boss
 *   door 1 is at the right edge of screen 05:$9F02[stage] (the room before it is
 *   door A's), door 2 at screen 05:$9EF7[stage] ($FF: Bomb and Elec reach the
 *   boss room through vertical rooms instead of a corridor door).
 * - Metatiles: 32x32 blocks $8000 (quads TL BL TR BR, bits 7-6 class, bits 5-0
 *   the 2x2 tile group), attributes $8300, screen -> grid $8C00 -> pointer
 *   $8C30 (64 bytes column-major); classes remapped per stage by fixed $CD46.
 * - Collision override records (stage $8E00, mm6x1_override): solid blocks,
 *   Guts blocks (Super Arm; switch cells in mm6_crossover.c), appearing-block
 *   slots (switch cells), the boss door triggers.
 * - BG CHR: the stage's CHR list $8D00 (PPU $1000-$1FFF; nothing streams into
 *   the BG later). BG palette $8CA0, the boss palette 05:$9F0D after door 1;
 *   Fire Man's lava cycle (type $32, fixed $F3BD) on BG row 3; sprite rows 2-3
 *   colours 1-3 per room from the room's column record ($8D40 -> $8D80 + 5),
 *   in MM1's order (MM1 sprite tiles use colour 3 for the outline, so its
 *   palettes are right for MM1 sprites unchanged).
 * - Checkpoints: fixed $C2D4 / $C2E0 (screen reached), $C2EB + 12 (cp + 1) +
 *   stage (restart screen), landing Y fixed $C51A + 12 cp + stage (MM1's beam
 *   ends there and he falls: MM6's teleport stops at the first floor or ladder
 *   top below it, mm6x1_beam_y; where MM1's x +- 7 floor probe lands him on a
 *   floor that ends left of x $80, the teleport starts at x $7F: beam_column).
 * Runtime state is in RAM or in the "mm6.crossover1" savestate record.
 *
 * [S1] Wily 1-4 (MM1 stages 6-9, crossover 63-66; MM1_WILY_STAGES.md 1.1): the per-stage arrays are indexed
 * by MM1's stage number s 0-9 (mm6x_mm1_stage(k)), never k - 32. A Wily stage reads the second-stage slots
 * of bank s - 6 (BK(s)): rooms from 05:$93A0[s], screens from fixed $C2EB[s] (s_sc0: MM6 page = MM1 screen -
 * s_sc0[s]; override records, checkpoints, spawn screens and column records convert the same way),
 * palette $8CD0, CHR list $8D20, override records $8EA0 / $8EA1; no boss palette swap. W1-W3 have no boss
 * doors (the boss room is entered by a plain scroll, MM6 door 3 = 0: the boss is a list object); W4 has
 * door 2 only (screen $22: MM6 door B). Wily 4's refight arenas $1C-$20 are joined by warps (type $43):
 * those rooms get no exit objects (mm6_boss1x_stub.c's warp reloads at the next page).
 *
 * Gimmick terrain (mm6_gimmick1.c runs the objects): switch group 6 = MM1
 * appearing-block slots (override type 0; air, alternate = the same picture,
 * solid: Ice / Elec's generator $10 switches them on with mm6_crossover_switch
 * and off with mm6_crossover_unswitch), group 7 = Guts blocks (override type 2;
 * solid, alternate = blank air: a Super Arm lift switches the block's 4 cells,
 * guts_paint draws MM1's open-record metatile there). Fire's flame-pillar
 * records 0-14 stay empty (mm6x1_override): a frozen pillar is a platform
 * object. Guts Man's lifts ($2C) are class-5 objects over the pits. */
#include "mm6_crossover.h"
#include "mm6_crossover1.h"
#include "cyc_mod.h"
#include "cyc_core.h"
#include "mod_savestate.h"
#include "mm6_music.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MM1_PRG_FNV 0xa4e4dc08u   /* FNV-1a of Mega Man (USA) PRG */
#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define NST 10                            /* [S1] MM1 stages 0-5 (Robot Masters), 6-9 (Wily 1-4) */

static uint8_t *s_mm1;

static uint32_t fnv(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}
int mm6_crossover_set_mm1_rom(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t head[16];
    uint8_t *rom = malloc(MM1_PRG_SIZE);
    int ok = rom && fread(head, 1, 16, f) == 16 && !memcmp(head, "NES\x1a", 4) && head[4] == 8 && head[5] == 0 &&
             !(head[6] & 4) && fread(rom, 1, MM1_PRG_SIZE, f) == MM1_PRG_SIZE && fnv(rom, MM1_PRG_SIZE) == MM1_PRG_FNV;
    fclose(f);
    if (!ok) { free(rom); fprintf(stderr, "[crossover] %s is not Mega Man (USA)\n", path); return 0; }
    free(s_mm1); s_mm1 = rom;
    return 1;
}
int mm6_crossover_has_mm1(void) { return s_mm1 != NULL; }
const uint8_t *mm6_crossover_mm1(void) { return s_mm1; }

/* MM1 PRG: 16 KB bank b at $8000, fixed bank 7 at $C000. */
static uint8_t m1(unsigned b, unsigned a) { return a >= 0xC000 ? s_mm1[7u * 0x4000u + (a & 0x3FFFu)] : s_mm1[b * 0x4000u + (a & 0x3FFFu)]; }
static uint8_t fixed(unsigned a) { return s_mm1[7u * 0x4000u + (a & 0x3FFFu)]; }
/* [S1] the data bank of MM1 stage s, and its stage-slot addresses (RM / Wily) */
static unsigned BK(int s) { return (unsigned)(s >= 6 ? s - 6 : s); }
static unsigned OVN(int s) { return s >= 6 ? 0x8EA0u : 0x8E00u; }   /* override count; records from +1 */

/* ---- stage analysis ------------------------------------------------------ */
#define NROOMS 24
typedef struct {
    int nrooms, nscreens, a, boss, door1, door2;   /* [S1] first / last / door1 / door2: MM6 pages (screen - sc0) */
    int r0, sc0;                                   /* [S1] first room index, first screen (0 on RM stages) */
    uint8_t desc[NROOMS], first[NROOMS], last[NROOMS];
} Rooms;
static int dir_of(uint8_t d) { return (d & 0x20) ? 'R' : (d & 0x40) ? 'D' : (d & 0x80) ? 'U' : 0; }

static M4Layout s_lay[NST];
static int s_sc0[NST];                    /* [S1] MM1 screen of MM6 page 0 (Wily: fixed $C2EB[s]) */
static uint8_t s_have[NST];
static Rooms s_rooms[NST];
static uint8_t s_chr[NST][0x1000];
static uint8_t s_pal[NST][16], s_boss_pal[NST][16];
static int8_t s_door_row[NST];
static int s_door_wide[NST];              /* door 1 is 2 cells wide (x 224-255) */
static int s_blank[NST];                  /* an all-zero BG tile */
static int8_t s_ov[NST][M4_MAX_PAGES][16][16];   /* override type per cell (-1 none) */
static uint8_t s_ov_rec[NST][M4_MAX_PAGES][16][16];

const M4Layout *mm6x1_layout(int s) { return s >= 0 && s < NST && s_have[s] ? &s_lay[s] : NULL; }
const uint8_t *mm6x1_chr(int s) { return s_chr[s]; }
const uint8_t *mm6x1_palette(int s) { return s_pal[s]; }
int mm6x1_door_row(int s) { return s >= 0 && s < NST && s_have[s] ? s_door_row[s] : -1; }
int mm6x1_door_top(int s) { return s >= 0 && s < NST && s_have[s] && s_door_row[s] >= 0 ? s_door_row[s] * 16 : -1; }

int mm6x1_override_record(int s, int i, uint8_t out[6])
{
    if (!s_mm1 || s < 0 || s >= NST || i < 0 || i >= m1(BK(s), OVN(s))) return 0;
    for (int k = 0; k < 6; ++k) out[k] = m1(BK(s), OVN(s) + 1u + 6u * (unsigned)i + (unsigned)k);
    return out[1] != 0xFF;
}
int mm6x1_override(int s, int page, int x16, int y16, int *rec)
{
    if (s < 0 || s >= NST || !s_have[s] || page < 0 || page >= s_lay[s].pages || x16 < 0 || x16 > 15 || y16 < 0 || y16 > 15) return -1;
    if (rec) *rec = s_ov_rec[s][page][y16][x16];
    return s_ov[s][page][y16][x16];
}

/* one 16x16 quarter (x16 / y16 & 1) of 32x32 metatile mt: tiles TL TR BL BR, palette, MM1 class */
static int mt_cell(int s, uint8_t mt, int x16, int y16, uint8_t tiles[4], uint8_t *pal)
{
    int qx = x16 & 1, qy = y16 & 1;
    uint8_t q = m1(BK(s), 0x8000u + mt * 4u + (unsigned)(qx * 2 + qy));      /* TL, BL, TR, BR */
    if (tiles) {
        unsigned g = (q & 0x3Fu) * 4u;
        tiles[0] = (uint8_t)g; tiles[1] = (uint8_t)(g + 2); tiles[2] = (uint8_t)(g + 1); tiles[3] = (uint8_t)(g + 3);
    }
    if (pal) *pal = (uint8_t)((m1(BK(s), 0x8300u + mt) >> (qx * 2 + qy * 4)) & 3);
    return fixed(0xCD46u + 4u * (unsigned)s + (q >> 6));
}
static int raw_cell(int s, int screen, int x16, int y16, uint8_t tiles[4], uint8_t *pal)
{
    unsigned grid = m1(BK(s), 0x8C00u + (unsigned)screen);
    unsigned ptr = m1(BK(s), 0x8C30u + 2u * grid) | (unsigned)m1(BK(s), 0x8C31u + 2u * grid) << 8;
    return mt_cell(s, m1(BK(s), ptr + (unsigned)(x16 >> 1) * 8u + (unsigned)(y16 >> 1)), x16, y16, tiles, pal);
}
/* The picture of an opened cell (a lifted Guts block): MM1's guts_block_pickup
 * (F:$F78F) redraws the block's 32x32 metatile through redraw_metatile, which
 * for an open record (class $84) draws the stage's door metatile, F:$CE31 on
 * screen F:$CE49, else F:$CE3D (metatile 1 on stages 0-5: four quarters of
 * tiles 4-7 in colour 3, the attribute of $8300 + id) - the sky in Cut Man's
 * stage, not the backdrop. Returns 1 and the cell's tiles / palette. */
int mm6x1_open_cell(int s, int page, int x16, int y16, uint8_t tiles[4], uint8_t *pal)
{
    if (s < 0 || s >= NST || !s_have[s] || page < 0 || page >= s_lay[s].pages) return 0;
    uint8_t mt = (uint8_t)s_lay[s].screen[page] == fixed(0xCE49u + (unsigned)s) ? fixed(0xCE31u + (unsigned)s) : fixed(0xCE3Du + (unsigned)s);
    mt_cell(s, mt, x16, y16, tiles, pal);
    return 1;
}
int mm6x1_cell(int s, int page, int x16, int y16, uint8_t tiles[4], uint8_t *pal)
{
    if (s < 0 || s >= NST || !s_have[s] || page < 0 || page >= s_lay[s].pages || x16 < 0 || x16 > 15 || y16 < 0 || y16 > 15) return -1;
    /* door 1's left column: MM6's door is the one cell of column 15, so the
     * other half of MM1's 2-cell shutter shows the open doorway (blank) */
    if (s_door_wide[s] && page == s_lay[s].door_page && x16 == 14 && y16 >= s_door_row[s] && y16 < s_door_row[s] + 4) {
        if (tiles) memset(tiles, s_blank[s], 4);
        if (pal) *pal = 0;
        return 0;
    }
    return raw_cell(s, (uint8_t)s_lay[s].screen[page], x16, y16, tiles, pal);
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

/* [S1] MM1 spawn record i of stage s (06:$A452[s] list, 4 bytes: screen, x, y, type; ended by a screen
 * >= $80 / $FF); 0 past the end */
int mm6x1_spawn_record(int s, int i, uint8_t out[4])
{
    if (!s_mm1 || s < 0 || s >= NST || i < 0 || i >= 255) return 0;
    unsigned p = (unsigned)m1(6, 0xA452u + 2u * (unsigned)s) | (unsigned)m1(6, 0xA453u + 2u * (unsigned)s) << 8;
    for (int k = 0; k < 4; ++k) out[k] = m1(6, p + 4u * (unsigned)i + (unsigned)k);
    return out[0] < 0x80;
}
/* [S1] Wily 4: a room left by a warp (MM1_WILY_STAGES.md 2.4: the hub's $43 at screen $1C, the four refight
 * arenas $1D-$20 whose $3B refight drops a $43 when won): its last screen holds a $43 or $3B record */
static int warp_room(int s, int screen)
{
    uint8_t r[4];
    if (s != 9) return 0;
    for (int i = 0; mm6x1_spawn_record(s, i, r); ++i)
        if (r[0] == screen && (r[3] == 0x43 || r[3] == 0x3B)) return 1;
    return 0;
}
static int build_stage(int s)
{
    Rooms *S = &s_rooms[s];
    memset(S, 0, sizeof *S);
    const int wily = s >= 6;
    S->r0 = wily ? m1(5, 0x93A0u + (unsigned)s) : 0;
    S->sc0 = wily ? fixed(0xC2EBu + (unsigned)s) : 0;
    int screen = S->sc0;
    for (int r = 0; r < NROOMS; ++r) {
        uint8_t d = m1(BK(s), 0x8C71u + (unsigned)(S->r0 + r));
        S->desc[r] = d; S->first[r] = (uint8_t)(screen - S->sc0); S->last[r] = (uint8_t)(screen - S->sc0 + (d & 0x1F));
        screen += (d & 0x1F) + 1;
        S->nrooms = r + 1;
        if (!(d & 0xE0)) break;
    }
    S->boss = S->nrooms - 1;
    S->nscreens = screen - S->sc0;
    if ((S->desc[S->boss] & 0xE0) || S->nscreens > M4_MAX_PAGES || S->boss < 2) return 0;
    /* boss doors (MM1 screens -> pages; $FF none: Wily 1-3 have none, Wily 4 door 2 only) */
    S->door1 = m1(5, 0x9F02u + (unsigned)s); S->door2 = m1(5, 0x9EF7u + (unsigned)s);
    if (S->door1 != 0xFF) S->door1 -= S->sc0;
    if (S->door2 != 0xFF) S->door2 -= S->sc0;
    S->a = -1;
    for (int r = 0; r < S->boss && S->door1 != 0xFF; ++r) if (S->last[r] == S->door1) S->a = r;
    if (!wily && (S->a < 0 || S->a + 1 >= S->boss)) return 0;
    if (S->door2 != 0xFF && ((S->a >= 0 && S->a + 2 != S->boss) || S->last[S->boss - 1] != S->door2)) return 0;
    s_sc0[s] = S->sc0;

    M4Layout *L = &s_lay[s];
    memset(L, 0, sizeof *L);
    memset(L->page_of, -1, sizeof L->page_of);
    for (int r = 0; r < S->nrooms; ++r)
        for (int pg = S->first[r]; pg <= S->last[r]; ++pg) {
            int sc = pg + S->sc0;
            L->screen[L->pages] = (int8_t)sc; L->section[L->pages] = (int8_t)r;
            if (sc < (int)sizeof L->page_of) L->page_of[sc] = (int8_t)L->pages;
            L->pages++;
        }
    L->door_page = S->door1 != 0xFF ? S->door1 : S->door2 != 0xFF ? S->door2 : -1;   /* [S1] Wily 4: door B's page */
    /* scroll objects: one per single-screen room; the first (x $40, may scroll
     * right) and last (x $C0, may scroll left) page of a horizontal one */
    int obj_first[NROOMS], obj_last[NROOMS];
    for (int r = 0; r < S->nrooms; ++r) {
        int f = S->first[r], l = S->last[r];
        for (int p = f; p <= l; ++p) {
            if (p != f && p != l) continue;
            if (L->nobj + 1 > M4_MAX_OBJS) return 0;
            M4Obj *ob = &L->obj[L->nobj];
            ob->page = (uint8_t)p; ob->x = f == l ? 0x80 : p == f ? 0x40 : 0xC0;
            ob->flags = f == l ? 0 : p == f ? 1 : 2;
            ob->door = r == S->boss ? 3 : (r == S->a && p == l) ? 1 : (S->door2 != 0xFF && r == S->boss - 1 && p == l) ? (S->a >= 0 ? 2 : 1) : 0;   /* [S1] Wily 4's lone door: MM6 door A */
            if (p == f) obj_first[r] = L->nobj;
            if (p == l) obj_last[r] = L->nobj;
            ++L->nobj;
        }
    }
    /* moves to the next room (its entry direction) and back (vertical only);
     * door A and door B scroll by themselves; [S1] a warp room's way on is its warp */
    for (int r = 0; r < S->boss; ++r) {
        int d = dir_of(S->desc[r]);
        if (!d || r == S->a || (S->door2 != 0xFF && r + 1 == S->boss) || warp_room(s, S->last[r] + S->sc0)) continue;
        exit_to(&L->obj[obj_last[r]], d, S->last[r], S->first[r + 1]);
        if (d != 'R' && r + 1 != S->boss)
            exit_to(&L->obj[obj_first[r + 1]], d == 'U' ? 'D' : 'U', S->first[r + 1], S->last[r]);
    }
    /* checkpoints: reached at screen >= fixed $C2D4 / $C2E0, restart $C2EB + 12 (cp + 1) (screens -> pages) */
    for (int cp = 0; cp < 2; ++cp) {
        int trig = fixed((cp ? 0xC2E0u : 0xC2D4u) + (unsigned)s) - S->sc0, start = fixed(0xC2EBu + 12u * (unsigned)(cp + 1) + (unsigned)s) - S->sc0;
        L->cp_trigger[cp] = trig >= 0 && trig < L->pages ? trig : -1;
        L->cp_start[cp] = start > 0 && start < L->pages ? start : -1;
    }
    /* BG CHR: the stage's CHR list from PPU $0000 (count, then [packed ref: page
     * bits 7-2 at $8000 + $100 page, bank bits 1-0; pages]); BG = $1000-$1FFF; [S1] Wily: list $8D20 */
    uint8_t chr[0x2000];
    memset(chr, 0, sizeof chr);
    unsigned list = wily ? 0x8D20u : 0x8D00u;
    unsigned dest = 0, n = m1(BK(s), list);
    for (unsigned i = 0; i < n && i < 15; ++i) {
        uint8_t ref = m1(BK(s), list + 1u + 2u * i), pages = m1(BK(s), list + 2u + 2u * i);
        for (unsigned b = 0; b < pages * 0x100u && dest < sizeof chr; ++b) chr[dest++] = m1(ref & 3u, 0x8000u + (ref >> 2) * 0x100u + b);
    }
    memcpy(s_chr[s], chr + 0x1000, 0x1000);
    s_blank[s] = 0;
    for (int t = 0; t < 256; ++t) {
        int z = 1;
        for (int i = 0; i < 16 && z; ++i) z = s_chr[s][t * 16 + i] == 0;
        if (z) { s_blank[s] = t; break; }
    }
    for (int i = 0; i < 16; ++i) {
        s_pal[s][i] = m1(BK(s), (wily ? 0x8CD0u : 0x8CA0u) + (unsigned)i) & 0x3F;
        s_boss_pal[s][i] = wily ? s_pal[s][i] : m1(5, 0x9F0Du + 16u * (unsigned)s + (unsigned)i) & 0x3F;   /* [S1] Wily: no swap */
    }
    /* override records -> cells (MM1 screens -> pages) */
    memset(s_ov[s], -1, sizeof s_ov[s]);
    memset(s_ov_rec[s], 0, sizeof s_ov_rec[s]);
    s_door_row[s] = -1; s_door_wide[s] = 0;
    int from_above = dir_of(S->desc[S->boss - 1]) == 'D';
    int door_pg = L->door_page;
    uint8_t o[6];
    for (int i = 0; mm6x1_override_record(s, i, o); ++i) {
        int x2 = o[4] ? o[4] : 256, y2 = o[5] ? o[5] : 256, sc = o[1] - S->sc0;
        if (sc < 0 || sc >= L->pages || o[2] >= x2 || o[3] >= y2) continue;   /* empty: a flame pillar's slot */
        if (o[0] == 3 && sc == door_pg && y2 - o[3] == 64) { s_door_row[s] = (int8_t)(o[3] >> 4); s_door_wide[s] = o[2] <= 224; }
        /* the shutter behind a boss door (MM6's door closes itself) */
        if (o[0] == 1 && o[2] == 0 && x2 == 16 && sc > 0 && ((S->door1 != 0xFF && sc - 1 == S->door1) || (S->door2 != 0xFF && sc - 1 == S->door2))) continue;
        for (int y = o[3] >> 4; y < (y2 + 15) >> 4 && y < 16; ++y)
            for (int x = o[2] >> 4; x < (x2 + 15) >> 4 && x < 16; ++x) {
                /* a boss room entered from above: its ceiling over the drop-in stays open */
                if (o[0] == 1 && sc == S->first[S->boss] && from_above && y < 3) continue;
                if (s_ov[s][sc][y][x] >= 0) continue;                       /* the first record wins (MM1's search order) */
                s_ov[s][sc][y][x] = (int8_t)o[0]; s_ov_rec[s][sc][y][x] = (uint8_t)i;
            }
    }
    if (door_pg >= 0 && (s_door_row[s] < 1 || s_door_row[s] > 10)) return 0;
    if (door_pg < 0) s_door_row[s] = -1;
    return 1;
}

int mm6x1_build(void)
{
    if (!s_mm1) return 0;
    int any = 0;
    for (int s = 0; s < NST; ++s) {
        s_have[s] = (uint8_t)build_stage(s);
        if (!s_have[s]) fprintf(stderr, "[crossover] MM1 stage %d: layout does not fit MM6\n", s);
        if (s_have[s] && getenv("MM6X_LAYOUT")) {           /* QA: the page / object plan */
            const M4Layout *L = &s_lay[s];
            fprintf(stderr, "[crossover] MM1 stage %d: %d pages, door page %d (row %d), checkpoints %d->%d %d->%d\n  pages:", s,
                    L->pages, L->door_page, s_door_row[s], L->cp_trigger[0], L->cp_start[0], L->cp_trigger[1], L->cp_start[1]);
            for (int p = 0; p < L->pages; ++p) fprintf(stderr, " %d:s%d/%d", p, (uint8_t)L->screen[p], L->section[p]);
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

/* MM1's player teleports down to fixed $C51A[stage + checkpoint] (his centre;
 * feet = +12) through everything, then falls (a ladder top stops him, 5:$9BC4).
 * MM6's first floor test is at Y >= 3F:E092 (feet + $0B): start it in the cell
 * above the first floor or ladder top at or below MM1's landing (a restart
 * page; Bomb Man's checkpoint 2 lands on a ladder top under the pipes); on other
 * pages (QA jumps) the first one at or below Y $70, as MM5's. Columns x16_lo-hi. */
static int ladder_top(int s, int page, int x16, int y16)
{
    return mm6x1_cell(s, page, x16, y16, NULL, NULL) == 2 && mm6x1_cell(s, page, x16, y16 - 1, NULL, NULL) != 2;
}
static int beam_row(int s, int page, int lo, int hi, int (*solid_top)(int s, int page, int x16, int y16))
{
    const M4Layout *L = &s_lay[s];
    int from = 0x70 >> 4;
    int cp = page == 0 ? 0 : page == L->cp_start[1] ? 2 : page == L->cp_start[0] ? 1 : -1;
    if (cp >= 0) from = (fixed(0xC51Au + 12u * (unsigned)cp + (unsigned)s) + 12) >> 4;
    for (int pass = 0; pass < 2; ++pass, from = 1)
        for (int y16 = from < 1 ? 1 : from; y16 < 15; ++y16)
            for (int x16 = lo; x16 <= hi; ++x16)
                if ((solid_top(s, page, x16, y16) && !solid_top(s, page, x16, y16 - 1)) || ladder_top(s, page, x16, y16))
                    return y16;
    return -1;
}
uint8_t mm6x1_beam_y(int s, int page, int (*solid_top)(int s, int page, int x16, int y16))
{
    if (s < 0 || s >= NST || !s_have[s]) return 0x70;
    int y16 = beam_row(s, page, 7, 8, solid_top), y = y16 * 16 - 0x0B - 15;
    return y16 < 0 ? 0x70 : (uint8_t)(y < 0x20 ? 0x20 : y);
}
/* MM1's floor at a cell (solid classes 1 / 4, or an override record 1 / 2 that is not a ladder) */
static int floor_cell(int s, int page, int x16, int y16)
{
    int c = mm6x1_cell(s, page, x16, y16, NULL, NULL), ov = mm6x1_override(s, page, x16, y16, NULL);
    return c == 1 || c == 4 || ((ov == 1 || ov == 2) && c != 2);
}
/* MM1's player lands on a floor under x - 7 or x + 7 (fixed $CC2D's pair), MM6's
 * teleport tests the cell under x only: where MM1's landing floor ends just left
 * of x $80 (Guts Man's checkpoint-10 pillar, x 96-127; Cut Man's checkpoint 1)
 * the beam would fall through the pit forever. Start that teleport at x $7F, on
 * the floor MM1 lands on. */
static void beam_column(int s, int page)
{
    if (R(0x03A0) != 0x03 || R(0x0486) != 0x80 || R(0x046F) != page || R(0x04B4)) return;
    if (beam_row(s, page, 7, 8, floor_cell) != beam_row(s, page, 8, 8, floor_cell)) W(0x0486, 0x7F);
}

/* ---- runtime ------------------------------------------------------------- */
#define NBLK 18                           /* appearing-block records (Ice 0-17, Elec 0-7) */
typedef struct {
    uint8_t stage, valid, room, boss_pal, tick, cycle;
    uint8_t pal[16], spr[6];
    /* v2 (gimmicks): appearing-block record lives (frames left, 0 = off); Ice's
     * class-5 zone: inside last frame, the player's position / y speed then */
    uint8_t blk[NBLK], zone, zx[3], zy[2], zvy[2];
    /* v3 (Elec Man's room, elec_room): frames since the room was entered (0 = not in it, 255 =
     * the walk-in is long over), the player's y / y sub as left last frame (the walk-in climb) */
    uint8_t walk, wy, wysub;
} Rt;
#define RT_V1 28                          /* length of the v1 record (stage .. spr) */
#define RT_V2 ((int)offsetof(Rt, walk))   /* length of the v2 record (.. zvy) */
_Static_assert(offsetof(Rt, blk) == RT_V1, "Rt v1 prefix");
static Rt s_rt;

/* ---- gimmicks (mm6_gimmick1.c runs the objects) ----------------------------
 * Switch cells of an override record: group 6 = appearing-block slot (switched =
 * solid, same picture), group 7 = Guts block (switched = blank air). */
static int rec_cells(int s, int rec, int group, void (*fn)(int k, int cell))
{
    uint8_t o[6];
    int k = mm6x_mm1_k(s), n = 0;
    if (!mm6x1_override_record(s, rec, o)) return 0;
    int x2 = o[4] ? o[4] : 256, y2 = o[5] ? o[5] : 256, pg = o[1] - s_sc0[s];   /* [S1] screen -> page */
    for (int y = o[3] >> 4; y < (y2 + 15) >> 4 && y < 15; ++y)
        for (int x = o[2] >> 4; x < (x2 + 15) >> 4 && x < 16; ++x) {
            int r = -1;
            if (mm6x1_override(s, pg, x, y, &r) < 0 || r != rec) continue;
            int on = 0, c = mm6_crossover_cell_at(k, pg * 256 + x * 16, y * 16, group, &on);
            if (c < 0) continue;
            ++n;
            if (fn) fn(k, c);
        }
    return n;
}
/* QA: MM6X1_TRACE=1 prints the gimmick switches (read once; config, not play state) */
static int trace_on(void)
{
    static int t = -1;
    if (t < 0) t = getenv("MM6X1_TRACE") != NULL;
    return t;
}
static int cur_stage(void)
{
    int s = mm6x_mm1_stage(mm6_crossover_current());   /* [S1] 0-9 */
    return s >= 0 && s < NST && s_have[s] ? s : -1;
}
/* MM1's override_record_update for an appearing block (05:$B3F9 sets the record
 * type 1, 05:$B4C2 clears it after $70 frames): its cells turn solid for `life`
 * frames; *x / *y = MM1's returned position (x1 | 8, y1 | $0B), world px. */
int mm6x1_block_on(int rec, int life, int *x, int *y)
{
    int s = cur_stage();
    uint8_t o[6];
    if (s < 0 || rec < 0 || rec >= NBLK || !mm6x1_override_record(s, rec, o)) return 0;
    int n = rec_cells(s, rec, 6, mm6_crossover_switch);
    if (trace_on()) fprintf(stderr, "[mm1g] block %d on: %d cells, page %d x %d y %d, life %d\n", rec, n, o[1], o[2], o[3], life);
    s_rt.blk[rec] = (uint8_t)(life < 1 ? 1 : life > 255 ? 255 : life);
    if (x) *x = (o[1] - s_sc0[s]) * 256 + (o[2] | 8);
    if (y) *y = o[3] | 0x0B;
    return 1;
}
static void blocks_off(int s)
{
    for (int i = 0; i < NBLK; ++i) { rec_cells(s, i, 6, mm6_crossover_unswitch); s_rt.blk[i] = 0; }
}
/* Ice Man's sea (class 5 cells, screens 4-7 and the bottom of 10-11): while the
 * player's body is in one MM1's probes set $94 (fixed $D790), and bank 5's
 * player_ice_check then skips his whole update every 4th frame (frame_counter
 * & 3 == 0: no walk, no gravity, input held), so he moves at 3/4 speed; the
 * first frame in it plays $2B (05:$9365). Measured in MM1: walking 1.375 px/f
 * outside, the same steps with every 4th frame still inside. Here: on those
 * frames his position and y speed go back to the previous frame's. */
static int sea_at(int s, int x, int y)
{
    return y >= 0 && y < 240 && mm6x1_cell(s, x >> 8, (x & 255) >> 4, y >> 4, NULL, NULL) == 5;
}
static void ice_zone(int s, int page)
{
    (void)page;
    int x = R(0x046F) << 8 | R(0x0486), y = R(0x04CB);
    int in = R(0x03A0) && !R(0x04B4) && !(R(0x03E5) & 0x80) && (sea_at(s, x, y) || sea_at(s, x, y + 8));
    if (!in) { s_rt.zone = 0; return; }
    if (s_rt.zone && !(R(0xF3) & 3)) {
        W(0x046F, s_rt.zx[0]); W(0x0486, s_rt.zx[1]); W(0x049D, s_rt.zx[2]);
        W(0x04CB, s_rt.zy[0]); W(0x04E2, s_rt.zy[1]); W(0x05F6, s_rt.zvy[0]); W(0x05DF, s_rt.zvy[1]);
        return;
    }
    if (!s_rt.zone) mm6_music_mm1_sfx(0x2B);
    s_rt.zone = 1;
    s_rt.zx[0] = R(0x046F); s_rt.zx[1] = R(0x0486); s_rt.zx[2] = R(0x049D);
    s_rt.zy[0] = R(0x04CB); s_rt.zy[1] = R(0x04E2); s_rt.zvy[0] = R(0x05F6); s_rt.zvy[1] = R(0x05DF);
}
/* Guts blocks (override type 2) for the Super Arm / Thunder Beam (mm6_weapons). */
int mm6x1_guts_block_at(int x, int y)
{
    int s = cur_stage(), r = -1, on = 1;
    if (s < 0 || x < 0 || y < 0 || y >= 240) return -1;
    if (mm6x1_override(s, x >> 8, (x & 255) >> 4, y >> 4, &r) != 2) return -1;
    if (mm6_crossover_cell_at(mm6x_mm1_k(s), x, y, 7, &on) < 0 || on) return -1;
    return r;
}
int mm6x1_guts_block_box(int rec, int box[4])
{
    int s = cur_stage();
    uint8_t o[6];
    if (s < 0 || !mm6x1_override_record(s, rec, o) || o[0] != 2) return 0;
    int pg = o[1] - s_sc0[s];
    box[0] = pg * 256 + o[2]; box[1] = o[3];
    box[2] = pg * 256 + (o[4] ? o[4] : 256); box[3] = o[5] ? o[5] : 256;
    return 1;
}
int mm6x1_guts_block_lift(int rec)
{
    int s = cur_stage(), box[4];
    if (s < 0 || !mm6x1_guts_block_box(rec, box) || mm6x1_guts_block_at(box[0], box[1]) != rec) return 0;
    return rec_cells(s, rec, 7, mm6_crossover_switch) > 0;
}

/* A lifted Guts block's cells: mm6_crossover's alternate for switch group 7 is the
 * blank tile (the backdrop: black in Cut Man's stage), MM1 draws the open-record
 * metatile (mm6x1_open_cell: the sky). Each frame, where the nametable showing
 * the camera page or the next one has the blank alternate in an opened cell,
 * draw MM1's tiles and attribute quarter instead (MM6 redraws a column with the
 * alternate when it scrolls back in; this catches it the same frame). */
static void guts_paint(int s)
{
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800) return;
    int k = mm6x_mm1_k(s), cam = R(0x57), n = m1(BK(s), OVN(s));
    uint8_t blank = s_blank[s];
    for (int rec = 0; rec < n; ++rec) {
        uint8_t o[6];
        if (!mm6x1_override_record(s, rec, o) || o[0] != 2) continue;
        int pg = o[1] - s_sc0[s], dp = pg - cam;
        if (dp < 0 || dp > 1) continue;
        size_t nt = (size_t)((R(0xFA) + dp) & 1) * 0x400u;
        int x2 = o[4] ? o[4] : 256, y2 = o[5] ? o[5] : 256;
        for (int y = o[3] >> 4; y < (y2 + 15) >> 4 && y < 15; ++y)
            for (int x = o[2] >> 4; x < (x2 + 15) >> 4 && x < 16; ++x) {
                int r = -1, on = 0;
                if (mm6x1_override(s, pg, x, y, &r) != 2 || r != rec) continue;
                if (mm6_crossover_cell_at(k, pg * 256 + x * 16, y * 16, 7, &on) < 0 || !on) continue;
                size_t off = nt + (size_t)(y * 2) * 32 + (size_t)x * 2;
                if (ci[off] != blank || ci[off + 1] != blank || ci[off + 32] != blank || ci[off + 33] != blank) continue;
                uint8_t t[4], pal = 0;
                if (!mm6x1_open_cell(s, pg, x, y, t, &pal)) continue;
                cyc_mod_ciram_upload(off, t, 2);
                cyc_mod_ciram_upload(off + 32, t + 2, 2);
                size_t ao = nt + 0x3C0u + (size_t)(y >> 1) * 8u + (size_t)(x >> 1);
                int sh = ((y & 1) * 2 + (x & 1)) * 2;
                uint8_t a = (uint8_t)((ci[ao] & ~(3 << sh)) | (pal & 3) << sh);
                if (a != ci[ao]) cyc_mod_ciram_upload(ao, &a, 1);
            }
    }
}

/* [S1] Wily 2 / Wily 4 refight rooms (MM1_WILY_STAGES.md 2.2 / 2.4): the solid records of a screen with a $3B
 * refight trigger (W2 the floor records 0 / 1, W4 the left walls 3-6) are switch group SW_MM1_GONE; a won
 * refight frees them (MM1's boss_defeated F:$C14E[mode] -> record type 0) */
int mm6x1_refight_record(int s, int rec)
{
    uint8_t o[6], r[4];
    if ((s != 7 && s != 9) || !mm6x1_override_record(s, rec, o) || o[0] != 1) return 0;
    for (int i = 0; mm6x1_spawn_record(s, i, r); ++i) if (r[0] == o[1] && r[3] == 0x3B) return 1;
    return 0;
}
int mm6x1_refight_won(int page)
{
    int s = cur_stage(), n = 0;
    uint8_t o[6];
    if (s < 0) return 0;
    for (int rec = 0; mm6x1_override_record(s, rec, o); ++rec)
        if (o[1] - s_sc0[s] == page && mm6x1_refight_record(s, rec)) n += rec_cells(s, rec, SW_MM1_GONE, mm6_crossover_switch);
    if (trace_on()) fprintf(stderr, "[mm1g] refight won on page %d: %d cells freed\n", page, n);
    return n;
}
int mm6x1_screen0(int s) { return s >= 0 && s < NST && s_have[s] ? s_sc0[s] : 0; }
int mm6x1_boss_page(int s) { return s >= 0 && s < NST && s_have[s] ? s_rooms[s].first[s_rooms[s].boss] : -1; }

/* ---- Elec Man's room: the walk-in and the floor over the ladder ---------------
 * MM1 (05:$97xx scroll_right, the boss room entry): palette_timer $48 = 72 frames, then
 * seq_step 2 counts seq_frames $70 = 112 frames down and boss_door_open_3 (F:$D02B, door set
 * 3) closes the floor: sound $24, then one entry of the stage's door list every 6 frames
 * (stage $8F80 + F:$D087[4]: a count, then per entry a packed position (bits 7-5 the 32-px
 * column, bits 4-0 the 8-px row) and a strip (stage $8F40 + 4 x id: four 16x16 groups TL BL
 * TR BR, group g = tiles 4g..4g+3; attribute byte $8F70 + id)); the boss drops in after it.
 * Until the fight starts MM1 runs the walk-in with demo_input Up (05:$9380[4] = $10) and
 * demo_flag set, which turns every override record off (F:$CD8A), so the player climbs
 * through the floor's record 18 at 0.C0 px/f and gets off on top ((y & $F0) - $0C, bank 5
 * ladder_climb). Measured in MM1 (recomp, climbing in from screen 22): the player stands on
 * the floor ~55 frames after the entry, the floor closes 184-208 frames after it.
 * Here: walk = frames since the room was entered (the camera settled on the boss page);
 * MM6 holds the player still for its boss intro from that moment, so while he is held on
 * the ladder below the floor this moves him up as MM1's walk-in does; the door entries are
 * drawn from walk 184 on (and kept drawn: MM6 redraws the room from the stage data). The
 * floor's ladder cells are switch group SW_ELEC_FLOOR (mm6_crossover.c): a ladder for the
 * climb-in, switched to solid once the last entry is drawn (MM1's record 18 is solid in the
 * fight), back to a ladder whenever the player is off the boss page (a restart climbs in
 * again). MM1 freezes the world while the floor closes and drops the boss in after it:
 * mm6_enemies.c holds MM6's boss intro object until mm6x1_elec_floor_closed(). */
#define ELEC 4
enum { WALK_DOOR = 0x48 + 0x70, DOOR_STEP = 6, CLIMB = 0xC0, NES_DOWN = 0x04 };
static int boss_page(int s) { return s_rooms[s].first[s_rooms[s].boss]; }
static void door3_entry(int s, int i, int page)
{
    unsigned at = 0x8F80u + fixed(0xD087u + (unsigned)s) + 1u + 2u * (unsigned)i;
    int pos = m1(BK(s), at), id = m1(BK(s), at + 1u), attr = m1(BK(s), 0x8F70u + (unsigned)id);
    int dp = page - R(0x57);
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800 || dp < 0 || dp > 1) return;
    size_t nt = (size_t)((R(0xFA) + dp) & 1) * 0x400u;
    for (int q = 0; q < 4; ++q) {                              /* TL BL TR BR */
        int qx = q >> 1, qy = q & 1, g = m1(BK(s), 0x8F40u + 4u * (unsigned)id + (unsigned)q) * 4;
        uint8_t t[4] = {(uint8_t)g, (uint8_t)(g + 2), (uint8_t)(g + 1), (uint8_t)(g + 3)};
        int x = (pos >> 5) * 32 + qx * 16, y = (pos & 0x1F) * 8 + qy * 16;
        if (y >= 240) continue;
        size_t off = nt + (size_t)(y >> 3) * 32u + (size_t)(x >> 3);
        if (ci[off] != t[0] || ci[off + 1] != t[1] || ci[off + 32] != t[2] || ci[off + 33] != t[3]) {
            cyc_mod_ciram_upload(off, t, 2);
            cyc_mod_ciram_upload(off + 32, t + 2, 2);
        }
        size_t ao = nt + 0x3C0u + (size_t)(y >> 5) * 8u + (size_t)(x >> 5);
        int sh = ((y & 16) ? 4 : 0) | ((x & 16) ? 2 : 0);
        uint8_t a = (uint8_t)((ci[ao] & ~(3 << sh)) | ((attr >> (qx * 2 + qy * 4)) & 3) << sh);
        if (a != ci[ao]) cyc_mod_ciram_upload(ao, &a, 1);
    }
}
/* the topmost ladder cell of the player's column at or above y (MM1's terrain), in px */
static int climb_top(int s, int page, int x, int y)
{
    int r = y >> 4;
    if (mm6x1_cell(s, page, x >> 4, r, NULL, NULL) != 2) return -1;
    while (r > 0 && mm6x1_cell(s, page, x >> 4, r - 1, NULL, NULL) == 2) --r;
    return r * 16;
}
static void elec_room(int s, int page)
{
    int bp = boss_page(s);
    if (page != bp || R(0x046F) != bp || R(0xF9) != 0 || R(0x03A0) != 0x04) {
        if (page != bp) { s_rt.walk = 0; mm6_crossover_unswitch_group(mm6x_mm1_k(s), SW_ELEC_FLOOR); }
        return;
    }
    if (s_rt.walk < 255) ++s_rt.walk;
    int w = s_rt.walk, y = R(0x04CB), ysub = R(0x04E2);
    /* the walk-in climb: only while MM6 holds him (his y as left last frame) on the ladder */
    if (w < 255 && w > 1 && R(0x94) == 4 && y == s_rt.wy && ysub == s_rt.wysub) {
        int top = climb_top(s, page, R(0x0486), y), v = (y << 8 | ysub) - CLIMB;
        if (top >= 0) {
            if (((v >> 8) - 4) < top) { v = ((((v >> 8) & 0xF0) - 0x0C) << 8); W(0x94, 0); W(0xAD, 1); }
            W(0x04CB, v >> 8); W(0x04E2, v & 0xFF);
        }
    }
    s_rt.wy = (uint8_t)R(0x04CB); s_rt.wysub = (uint8_t)R(0x04E2);
    if (w < WALK_DOOR) return;
    if (w == WALK_DOOR) mm6_music_mm1_sfx(0x24);
    int n = m1(BK(s), 0x8F80u + fixed(0xD087u + (unsigned)s));
    for (int i = 0; i < n && WALK_DOOR + DOOR_STEP * i <= w; ++i) door3_entry(s, i, page);
    /* closed: a player still on the ladder under it (none in play: MM6 holds him on the floor
     * through the intro) is put on top before the cells turn solid, never inside them */
    if (w < WALK_DOOR + DOOR_STEP * (n - 1)) return;
    y = R(0x04CB);
    int top = climb_top(s, page, R(0x0486), y + 0x0C);
    if (top >= 0 && R(0x94) == 4 && y > top - 0x0C) {
        W(0x04CB, top - 0x0C); W(0x04E2, 0); W(0x94, 0); W(0xAD, 1);
        s_rt.wy = (uint8_t)(top - 0x0C); s_rt.wysub = 0;
    }
    mm6_crossover_switch_group(mm6x_mm1_k(s), SW_ELEC_FLOOR);
}
/* 1 once Elec Man's floor is closed (the boss may drop in), 0 before; -1 not in his room */
int mm6x1_elec_floor_closed(void)
{
    int s = cur_stage();
    if (s != ELEC || R(0x57) != boss_page(s)) return -1;
    return s_rt.walk >= WALK_DOOR + DOOR_STEP * (m1(ELEC, 0x8F80u + fixed(0xD087u + ELEC)) - 1);
}

static void put_bg(int i, uint8_t c) { s_rt.pal[i] = c & 0x3F; W(0x0360 + i, c & 0x3F); }
/* [B1a] a castle boss's BG colour (mm6_boss1w.c b1w_bg_row / the hit flash), kept as the stage's own */
void mm6x1_bg_color(int i, uint8_t c) { if (i >= 0 && i < 16) { put_bg(i, c); W(0x46, 1); } }
static int pal_shown(void)
{
    for (int i = 0; i < 16; ++i) if ((R(0x0360 + i) & 0x3F) != s_rt.pal[i]) return 0;
    return 1;
}
/* sprite rows 2-3 colours 1-3: the room's column record (stage $8D40[screen] ->
 * $8D80 + offset: 5 CHR page refs, then 6 colours) */
static void room_sprites(int s, int screen)
{
    unsigned off = m1(BK(s), 0x8D40u + (unsigned)screen);
    for (int i = 0; i < 6; ++i) s_rt.spr[i] = m1(BK(s), 0x8D80u + off + 5u + (unsigned)i) & 0x3F;
    if (R(0x0642)) return;                      /* not over a boss's colours */
    for (int i = 0; i < 3; ++i) { W(0x0379 + i, s_rt.spr[i]); W(0x037D + i, s_rt.spr[3 + i]); }
}

void mm6x1_frame(int k)
{
    int s = mm6x_mm1_stage(k);                  /* [S1] 0-9 */
    if (s < 0 || s >= NST || !s_have[s] || cyc_mod_isolated() || R(0x51) != 0) return;
    /* in play: a scroll object, or the player (MM6 types 3 / 4); not on the weapon-get screen */
    if ((R(0x03A0 + 0x16) != 0x80 && R(0x03A0) != 0x03 && R(0x03A0) != 0x04) || R(0x0698)) { s_rt.valid = 0; return; }
    const M4Layout *L = &s_lay[s];
    int page = R(0x57);
    if (page >= L->pages) return;
    beam_column(s, page);
    int room = L->section[page], screen = (uint8_t)L->screen[page];
    int boss = s < 6 && page > s_rooms[s].door1;   /* past door 1: the boss BG palette (MM1 05:$9F0D); [S1] none on Wily */
    if (!s_rt.valid || s_rt.stage != s || !pal_shown()) {
        /* a palette reload in play (the weapon menu) keeps the gimmicks; a (re)start clears them */
        Rt keep = s_rt;
        int restart = !s_rt.valid || s_rt.stage != s;
        if (restart) blocks_off(s), keep = s_rt;
        memset(&s_rt, 0, sizeof s_rt);
        memcpy(s_rt.blk, keep.blk, sizeof s_rt.blk);
        if (!restart) { s_rt.walk = keep.walk; s_rt.wy = keep.wy; s_rt.wysub = keep.wysub; }
        s_rt.stage = (uint8_t)s; s_rt.valid = 1; s_rt.room = (uint8_t)room; s_rt.boss_pal = (uint8_t)boss; s_rt.cycle = 2;
        for (int i = 0; i < 16; ++i) put_bg(i, boss ? s_boss_pal[s][i] : s_pal[s][i]);
        room_sprites(s, screen);
        W(0x46, 1);
    }
    if (room != s_rt.room) {
        room_sprites(s, screen); s_rt.room = (uint8_t)room;
        if (s == 1 || s == 4) blocks_off(s);    /* room_reset 5:$A105: Ice / Elec records back to type 0 */
    }
    /* appearing blocks: a record turns passable again when its life ends */
    for (int i = 0; i < NBLK; ++i)
        if (s_rt.blk[i] && !--s_rt.blk[i]) {
            rec_cells(s, i, 6, mm6_crossover_unswitch);
            if (trace_on()) fprintf(stderr, "[mm1g] block %d off\n", i);
        }
    if (s == 1) ice_zone(s, page);
    if (s == 3 || s == 6) mm6x1_pillars_frozen();   /* [S1] Wily 1's flame columns too */
    if (s == ELEC) elec_room(s, page);
    if (trace_on() && !(R(0xF3) & 15))
        fprintf(stderr, "[mm1g] page %d player %d,%d\n", page, R(0x046F) << 8 | R(0x0486), R(0x04CB));
    guts_paint(s);
    if (boss && !s_rt.boss_pal) {
        for (int i = 0; i < 16; ++i) put_bg(i, s_boss_pal[s][i]);
        s_rt.boss_pal = 1;
        W(0x46, 1);
    }
    /* Fire Man's lava (palette cycler $32, fixed $F3BD, alive while the camera is
     * before screen $0F): every 8 frames BG row 3 colours 1-3 from $F3F2 + 2..0 */
    if (s == 3 && screen < 0x0F && !(++s_rt.tick & 7)) {
        s_rt.cycle = s_rt.cycle ? (uint8_t)(s_rt.cycle - 1) : 2;
        for (int i = 0; i < 3; ++i) put_bg(13 + i, fixed(0xF3F2u + s_rt.cycle + (unsigned)i));
        W(0x46, 1);
    }
    /* the backdrop: MM6 uploads sprite colour 0 ($0370) after the BG's */
    if (R(0x0370) != s_rt.pal[0]) { W(0x0370, s_rt.pal[0]); W(0x46, 1); }
    /* checkpoints: MM6 restarts at $0684 (0 = the stage start) */
    for (int cp = 0; cp < 2; ++cp)
        if (L->cp_trigger[cp] >= 0 && L->cp_start[cp] >= 0 && page == L->cp_trigger[cp]) {
            int now = R(0x0684) == L->cp_start[1] && L->cp_start[1] > 0 ? 2 : R(0x0684) == L->cp_start[0] && L->cp_start[0] > 0 ? 1 : 0;
            if (now < cp + 1) { W(0x0684, L->cp_start[cp]); W(0x0685, 0); W(0x0686, 0); }
        }
    /* Elec Man: MM6 makes the page before the boss room ($0684 = boss page - 1) the restart, but
     * that is the open ladder shaft, where the teleport beam falls forever; MM1 restarts at
     * checkpoint 2 (a floor) */
    if (s == ELEC && L->cp_start[1] > 0 && R(0x0684) == boss_page(s) - 1) { W(0x0684, L->cp_start[1]); W(0x0685, 0); W(0x0686, 0); }
}

/* ---- savestate ------------------------------------------------------------ */
/* v1 = the first RT_V1 bytes (step B), v2 = the whole Rt (gimmick state zero in v1) */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof s_rt) return -1;
    memcpy(out, &s_rt, sizeof s_rt);
    return (int)sizeof s_rt;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && (len == (int)sizeof s_rt || len == RT_V1 || len == RT_V2)); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    memset(&s_rt, 0, sizeof s_rt);
    if (len) memcpy(&s_rt, in, (size_t)len);
    return 1;
}
void mm6x1_register(void)
{
    nes_mod_register_savestate_hook("mm6.crossover1", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.crossover1", ss_valid);
}
