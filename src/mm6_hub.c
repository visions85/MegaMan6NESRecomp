/* [HUB] The boss rematch room (see mm6_hub.h).
 *
 * A tower of four floors, each two pages wide (floor f = MM6 pages 2f, 2f + 1), built at install from MM6's
 * own Wily 3 capsule hall art (TSA bank $2A: tile planes $9200 + plane * $100, flags $9600; BG CHR = the
 * 4 KB at PRG $33000). A floor is a corridor (rows 5-7, floor row 8) with seven cubicles above it (rows
 * 1-3, floor row 4) and seven below (rows 9-11, floor row 12); each cubicle holds one capsule and is
 * entered by its own ladder from the corridor, so no capsule is ever passed on the way to another. The
 * way up is a shaft at the right page's column 13 (global 29) into the next floor's left page column
 * 13 (its lower cubicle 3 is the shaft); scroll objects: left page x $40 flags 1 (+ kind 3, down to the
 * previous page), right page x $C0 flags 2 (+ kind 2, up to the next).
 *
 * The capsules carry no names: the slot -> Robot Master order is a fixed shuffle (k_order) with no two
 * neighbours of a row from the same game. Walking into a lit capsule (standing on its floor, |dx| <= 6)
 * beams Mega Man out (MM6's teleport, as mm6_wily3h.c); CD84 then loads the Robot Master's stage at
 * its boss corridor (crossover: mm6_crossover_boss_corridor; MM6's own: k_mm6_corr) with $F0 = 2 (no
 * life lost) after CE58's clears, weapons refilled. In the boss room MM6's beaten test (F523) answers
 * "not beaten" (mm6_bosses.c asks mm6_hub_rematch), so the fight runs; no weapon get follows. A win
 * sets the slot's bit, saves, refills and reloads the hall at the capsule's page with Mega Man beamed
 * onto the corridor under / over it; a death goes back there too, a game over continues in the hall.
 * A won capsule is dark: its four glass cells are switch cells (the converter's $0340 mechanism, set
 * at every hall load, 3E:CDC3), alternate tiles = the same glass with the light taken out. The exit
 * capsule (top floor, upper right) is dark until every available Robot Master is won; touching it
 * marks the room cleared, clears the won mask and returns to the select (page 7 shows CLEAR).
 * QA: MM6_HUB_OPEN=1 opens the room without the bosses beaten; MM6_HUB_TRACE=1 traces;
 * MM6_HUB_WON=<hex mask> sets the won mask at the first hall load; MM6_HUB_GO=<rm> (0-37 crossover k, 38-45
 * MM6 $51 + 38, 46 the exit) beams him into that capsule once he stands in the hall. */
#include "mm6_hub.h"
#include "mm6_crossover.h"
#include "mm6_bosses.h"
#include "mm6_weapons.h"
#include "mm6_save.h"
#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W_(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define NONE 0xFF
#define EXIT_SLOT (MM6_HUB_SLOTS - 1)
#define PAGES (2 * MM6_HUB_FLOORS)

/* ---- layout ------------------------------------------------------------------------------------ */
/* Wily 3 metatiles used */
enum {
    M_BLACK = 0x00, M_PIPE_L = 0x30, M_PIPE_R = 0x31, M_GIRDER = 0x2F,
    M_CAP_L = 0x18, M_CAP_R = 0x19, M_BASE_L = 0x1E, M_BASE_R = 0x1F,
    M_GLASS_TL = 0x40, M_GLASS_TR = 0x41, M_GLASS_BL = 0x42, M_GLASS_BR = 0x43,
    M_LTOP = 0x16, M_LADDER = 0x17, M_EDGE_L0 = 0x9B, M_EDGE_L1 = 0x93, M_EDGE_R0 = 0x9A, M_EDGE_R1 = 0x92
};
static const uint8_t k_ground[4] = {0x04, 0x05, 0x06, 0x07};      /* rows 13-15: (col & 1) + 2 (row & 1) */
/* a pillar between cubicles: the hall's edge column (by row & 1); an empty cubicle: the ground's pattern */
#define PILLAR(r) ((r) & 1 ? M_EDGE_L1 : M_EDGE_L0)
#define FILL(c, r) k_ground[((c) & 1) + 2 * ((r) & 1)]
static const uint8_t k_used[] = {M_BLACK, M_PIPE_L, M_PIPE_R, M_GIRDER, M_CAP_L, M_CAP_R, M_BASE_L, M_BASE_R,
                                 M_GLASS_TL, M_GLASS_TR, M_GLASS_BL, M_GLASS_BR, M_LTOP, M_LADDER,
                                 M_EDGE_L0, M_EDGE_L1, M_EDGE_R0, M_EDGE_R1, 0x04, 0x05, 0x06, 0x07};
enum { T_AIR = 0, T_WALL = 1, T_LTOP = 3, T_LADDER = 4 };

/* the 46 Robot Masters in slot order (0-37 crossover k, 38-45 MM6 $51 0-7): a fixed shuffle */
static const uint8_t k_order[MM6_HUB_RMS] = {29, 13, 24, 4, 26, 38, 17, 40, 14, 36, 0, 41, 19, 25, 16, 5, 30, 37, 8, 22, 32, 21, 35, 43,
                                             12, 3, 27, 9, 45, 6, 33, 42, 23, 1, 10, 20, 15, 31, 7, 18, 39, 2, 44, 34, 28, 11};
/* MM6's stages: the page before the boss room (MM6's own restart there, 3F:FA1C $0684 = $57 - 1) */
static const uint8_t k_mm6_corr[8] = {23, 20, 22, 22, 22, 22, 22, 22};

/* cubicles: floor f, level v (0 upper, 1 lower), j 0-6 (ladder column 4j + 1, capsule 4j + 2..3,
 * pillar 4j + 4, global columns of the floor) -> slot, or -1 empty, -2 the shaft */
static int8_t s_cub[MM6_HUB_FLOORS][2][7];
static struct { uint8_t f, v, j; } s_slot[MM6_HUB_SLOTS];
static int cub_kind(int f, int v, int j)
{
    if (v == 1 && j == 3 && f > 0) return -2;                      /* the shaft from the floor below */
    static const uint8_t empty[MM6_HUB_FLOORS][2] = {{0x01, 0x40}, {0x08, 0x00}, {0x00, 0x01}, {0x01, 0x40}};   /* bit j */
    return empty[f][v] >> j & 1 ? -1 : 0;
}
static void plan(void)
{
    int n = 0;
    for (int f = 0; f < MM6_HUB_FLOORS; ++f)
        for (int v = 1; v >= 0; --v)                               /* lower row first */
            for (int j = 0; j < 7; ++j) {
                int k = cub_kind(f, v, j);
                if (k == 0 && n < MM6_HUB_SLOTS) {
                    s_cub[f][v][j] = (int8_t)n;
                    s_slot[n].f = (uint8_t)f; s_slot[n].v = (uint8_t)v; s_slot[n].j = (uint8_t)j;
                    ++n;
                } else s_cub[f][v][j] = (int8_t)(k == 0 ? -1 : k);
            }
    /* the exit: the top floor's upper right cubicle (the last slot) */
    if (n == MM6_HUB_SLOTS && !(s_slot[EXIT_SLOT].f == MM6_HUB_FLOORS - 1 && s_slot[EXIT_SLOT].v == 0 && s_slot[EXIT_SLOT].j == 6))
        fprintf(stderr, "[hub] layout: exit not top right\n");
}

/* the metatile and type at global column c (0-31) and row r of floor f */
static int cell_at(int f, int c, int r, int *type, int *slot)
{
    *type = T_AIR; *slot = -1;
    if (c == 0) { *type = T_WALL; return r & 1 ? M_EDGE_L1 : M_EDGE_L0; }
    if (c == 31) { *type = T_WALL; return r & 1 ? M_EDGE_R1 : M_EDGE_R0; }
    const int up = f < MM6_HUB_FLOORS - 1, down = f > 0;
    if (c == 29 && up && r <= 7) { *type = r == 7 ? T_AIR : T_LADDER; return M_LADDER; }   /* the way up */
    if (r >= 13) {
        if (c == 13 && down) { *type = T_LADDER; return M_LADDER; }
        *type = T_WALL; return k_ground[(c & 1) + 2 * (r & 1)];
    }
    if (r == 0) { *type = T_WALL; return M_GIRDER; }
    if (r >= 5 && r <= 7) {                                         /* the corridor */
        if (c <= 28 && (c & 3) == 1 && s_cub[f][0][c / 4] >= 0) { *type = r == 7 ? T_AIR : T_LADDER; return M_LADDER; }
        return (c & 3) == 1 ? M_PIPE_L : (c & 3) == 2 ? M_PIPE_R : M_BLACK;
    }
    const int v = r >= 8, top = v ? 8 : 0;                          /* the cubicle row: rows top + 1..3, floor top + 4 */
    const int rr = r - top;                                          /* 0 (row 0 / 8): ceiling, 1-3, 4: floor */
    if (c >= 29) {                                                   /* right of the last cubicle */
        if (rr == 0 || rr == 4) { *type = T_WALL; return M_GIRDER; }
        *type = T_WALL; return FILL(c, r);
    }
    const int j = (c - 1) / 4, x = (c - 1) & 3, kind = s_cub[f][v][j];
    if (rr == 0) {                                                   /* row 8: the corridor's floor */
        if (x == 0 && (kind >= 0 || kind == -2)) { *type = T_LTOP; return M_LTOP; }
        *type = T_WALL; return M_GIRDER;
    }
    if (x == 3) { *type = T_WALL; return rr == 4 ? M_GIRDER : PILLAR(r); }
    if (kind == -2) {                                                /* the shaft from below */
        if (x == 0) { *type = T_LADDER; return M_LADDER; }
        *type = T_WALL; return rr == 4 ? M_GIRDER : FILL(c, r);
    }
    if (kind == -1) { *type = T_WALL; return rr == 4 ? M_GIRDER : FILL(c, r); }   /* an empty cubicle: solid */
    if (x == 0) {                                                    /* the cubicle's ladder column */
        if (v) { *type = rr == 4 ? T_WALL : rr == 3 ? T_AIR : T_LADDER; return rr == 4 ? M_GIRDER : M_LADDER; }
        if (rr == 4) { *type = T_LTOP; return M_LTOP; }
        return M_BLACK;
    }
    /* the capsule */
    *slot = kind;
    if (rr == 1) { *type = T_WALL; return x == 1 ? M_CAP_L : M_CAP_R; }
    if (rr == 4) { *type = T_WALL; return x == 1 ? M_BASE_L : M_BASE_R; }
    return rr == 2 ? (x == 1 ? M_GLASS_TL : M_GLASS_TR) : (x == 1 ? M_GLASS_BL : M_GLASS_BR);
}

/* ---- art ------------------------------------------------------------------------------------- */
#define TSA_AT (0x2Au * 0x2000u)
#define CHR_AT 0x33000u
static uint8_t s_chr[0x1000];
static uint8_t s_mt[256][5];          /* Wily 3 metatile: 4 tiles, flags */
static uint8_t s_dark[256];           /* glass tile -> its dark copy */
static int s_built;
static const uint8_t k_palette[16] = {0x0F, 0x00, 0x10, 0x30, 0x0F, 0x20, 0x28, 0x18, 0x0F, 0x0C, 0x1C, 0x15, 0x0F, 0x20, 0x27, 0x17};

int mm6_hub_build(const uint8_t *img, size_t size)
{
    s_built = 0;
    if (!img || size < CHR_AT + 0x1000u || size < TSA_AT + 0x2000u) return 0;
    plan();
    memcpy(s_chr, img + CHR_AT, sizeof s_chr);
    for (int m = 0; m < 256; ++m) {
        for (int p = 0; p < 4; ++p) s_mt[m][p] = img[TSA_AT + 0x1200u + 0x100u * (unsigned)p + (unsigned)m];
        s_mt[m][4] = img[TSA_AT + 0x1600u + (unsigned)m];
    }
    /* the tiles in use; the dark glass goes into free ones (colour 1, the light, -> 0; 2 -> 3) */
    uint8_t used[256] = {0};
    for (unsigned i = 0; i < sizeof k_used; ++i)
        for (int p = 0; p < 4; ++p) used[s_mt[k_used[i]][p]] = 1;
    memset(s_dark, 0, sizeof s_dark);
    int next = 255;
    for (int m = M_GLASS_TL; m <= M_GLASS_BR; ++m)
        for (int p = 0; p < 4; ++p) {
            uint8_t t = s_mt[m][p];
            if (s_dark[t]) continue;
            while (next > 0 && used[next]) --next;
            if (next <= 0) return 0;
            used[next] = 1;
            const uint8_t *src = s_chr + 16 * t;
            uint8_t *dst = s_chr + 16 * next;
            for (int y = 0; y < 8; ++y) {
                uint8_t lo = src[y], hi = src[8 + y];
                uint8_t c2 = (uint8_t)(~lo & hi), c3 = lo & hi;       /* pixels of colour 2 / 3 */
                dst[y] = (uint8_t)(c2 | c3); dst[8 + y] = (uint8_t)(c2 | c3);
            }
            s_dark[t] = (uint8_t)next--;
        }
    s_built = 1;
    return 1;
}
int mm6_hub_pages(void) { return s_built ? PAGES : 0; }
const uint8_t *mm6_hub_chr(void) { return s_chr; }
const uint8_t *mm6_hub_palette(void) { return k_palette; }
int mm6_hub_cell(int page, int x16, int y16, uint8_t tiles[4], uint8_t *pal, int *type, uint8_t alt[4])
{
    int slot, m = cell_at(page >> 1, (page & 1) * 16 + x16, y16, type, &slot);
    for (int p = 0; p < 4; ++p) tiles[p] = s_mt[m][p];
    *pal = s_mt[m][4] & 3;
    if (m < M_GLASS_TL || m > M_GLASS_BR) return 0;
    for (int p = 0; p < 4; ++p) alt[p] = s_dark[tiles[p]];
    return 1;
}

/* ---- state ------------------------------------------------------------------------------------- */
static struct {
    uint8_t version;
    uint8_t won[6];        /* slot bits */
    uint8_t flags;         /* bit 0: cleared */
    uint8_t rm;            /* the rematch running: k_order value (NONE) */
    uint8_t back;          /* its slot (the hall reloads there) */
    uint8_t slot;          /* a teleport out runs from this slot (NONE) */
    uint8_t land, lx, ly;  /* the reload lands him at (lx, ly) without READY */
    uint8_t live;          /* the hall loaded and playing */
    uint8_t left;          /* EXIT STAGE left the room or a rematch */
    uint8_t qa;            /* MM6_HUB_WON applied */
} S;
#define SS_VERSION 1
static int s_on;
static int trace(void) { static int t = -1; if (t < 0) t = getenv("MM6_HUB_TRACE") != NULL; return t; }
static int cur(void) { return mm6_crossover_current(); }
static int won(int s) { return S.won[s >> 3] >> (s & 7) & 1; }

/* MM6 boss n beaten: $0692 + F6AF[n] & F6B7[n] (3F:F4E7) */
static int mm6_beaten(int n)
{
    static const uint8_t x[8] = {0, 1, 3, 2, 1, 0, 3, 2}, bit[8] = {1, 1, 1, 1, 2, 2, 2, 2};
    return (R(0x0692 + x[n]) & bit[n]) != 0;
}
/* the Robot Master has a stage to fight in */
static int available(int rm) { return rm >= 38 || mm6_crossover_stage_ready(rm); }
static int all_won(void)
{
    for (int s = 0; s < MM6_HUB_RMS; ++s) if (available(k_order[s]) && !won(s)) return 0;
    return 1;
}
int mm6_hub_unlocked(void)
{
    static int open = -1;
    if (open < 0) { const char *e = getenv("MM6_HUB_OPEN"); open = e && *e == '1'; }
    if (!s_on || !s_built || !mm6_crossover_stage_ready(MM6X_HUB)) return 0;
    if (open) return 1;
    uint64_t b = mm6_bosses_beaten();
    for (int rm = 0; rm < MM6_HUB_RMS; ++rm) {
        if (!available(rm)) continue;
        if (rm < 38 ? !(b >> rm & 1) : !mm6_beaten(rm - 38)) return 0;
    }
    return 1;
}
int mm6_hub_cleared(void) { return S.flags & 1; }
int mm6_hub_won_count(void) { int n = 0; for (int s = 0; s < MM6_HUB_RMS; ++s) n += won(s); return n; }
static int rematch_stage(void)
{
    if (S.rm == NONE) return 0;
    return S.rm < 38 ? cur() == S.rm && R(0x51) == 0 : cur() < 0 && R(0x51) == S.rm - 38;
}
int mm6_hub_rematch(void) { return s_on && rematch_stage(); }
void mm6_hub_enter(void) { S.rm = NONE; S.slot = NONE; S.land = 0; S.live = 0; }
void mm6_hub_leave(void)
{
    if (cur() == MM6X_HUB || rematch_stage()) S.left = 1;
    S.rm = NONE; S.back = NONE; S.slot = NONE; S.land = 0; S.live = 0;
}
int mm6_hub_take_left(void) { int l = S.left; S.left = 0; return l; }
void mm6_hub_save(uint8_t out[7]) { memcpy(out, S.won, 6); out[6] = S.flags; }
void mm6_hub_load(const uint8_t in[7]) { memcpy(S.won, in, 6); S.won[5] &= 0x7F; S.flags = in[6] & 1; }

/* ---- geometry ------------------------------------------------------------------------------------- */
static int slot_page(int s) { return 2 * s_slot[s].f + ((4 * s_slot[s].j + 3) >> 4); }
static int slot_x(int s) { return ((4 * s_slot[s].j + 3) * 16) & 0xFF; }   /* the capsule's centre on its page */
static int slot_stand(int s) { return s_slot[s].v ? 12 * 16 - 12 : 4 * 16 - 12; }
static int dark(int s) { return s == EXIT_SLOT ? !all_won() : won(s) || !available(k_order[s]); }

/* ---- the hall's $0340 bits: a dark capsule's glass ------------------------------------------------- */
static void set_glass(void)
{
    for (int i = 0; i < 0x20; ++i) W_(0x0340 + i, 0);
    for (int s = 0; s < MM6_HUB_SLOTS; ++s) {
        if (!dark(s)) continue;
        int page = slot_page(s), x16 = (4 * s_slot[s].j + 2) & 15, y16 = s_slot[s].v ? 10 : 2;
        for (int q = 0; q < 4; ++q) {
            int id = mm6_crossover_switch_id(MM6X_HUB, page, x16 + (q & 1), y16 + (q >> 1));
            if (id >= 0) W_(0x0340 + (id >> 3), R(0x0340 + (id >> 3)) | 1 << (id & 7));
        }
    }
}

/* ---- loads ------------------------------------------------------------------------------------- */
/* CE58's clears (3E:CE58: a new stage), for a stage loaded by $F0 = 2 */
static void new_stage_clears(void)
{
    W_(0x0642, 0); W_(0xEF, 0); W_(0x06A0, 0); W_(0x069E, 0);
    W_(0x0684, 0); W_(0x0685, 0); W_(0x0686, 0);
    for (int i = 0x0650; i < 0x0670; ++i) W_(i, 0);
    for (int i = 0x0340; i < 0x0360; ++i) W_(i, 0);
}
static void refill(void)
{
    for (int i = 0; i < 64 && mm6_weapons_refill_all(1); ++i) mm6_weapons_refill_all(0);
    for (int i = 0; i < 9; ++i) if (R(0x0689 + i) & 0x80) W_(0x0689 + i, 0x9C);   /* MM6's own: owned -> full */
}
static void to_hall(int s)
{
    new_stage_clears();
    mm6_crossover_choose(MM6X_HUB);
    W_(0x51, 0);
    if (s >= 0 && s < MM6_HUB_SLOTS) {
        W_(0x0684, slot_page(s));
        S.land = 1; S.lx = (uint8_t)slot_x(s); S.ly = (uint8_t)(8 * 16 - 12 - 9);
    }
    S.rm = NONE; S.slot = NONE;
    W_(0xF0, 2);
}
int mm6_hub_result(void)
{
    if (!s_on || cyc_mod_isolated()) return 0;
    int f = R(0xF0);
    if (cur() == MM6X_HUB && R(0x51) == 0) {
        int s = S.slot;
        S.live = 0; S.slot = NONE;
        if (f != 1 || s == NONE) return 0;                          /* a game over in the hall: MM6's menu */
        if (s == EXIT_SLOT) {
            S.flags |= 1; memset(S.won, 0, sizeof S.won);
            S.left = 1;
            mm6_save_write();
            fprintf(stderr, "[hub] the rematch room is cleared\n");
            return 2;
        }
        int rm = k_order[s];
        new_stage_clears();
        if (rm < 38) { if (!mm6_crossover_choose(rm)) { to_hall(s); return 1; } W_(0x51, 0); W_(0x0684, mm6_crossover_boss_corridor(rm)); }
        else { mm6_crossover_choose(-1); W_(0x51, rm - 38); W_(0x0684, k_mm6_corr[rm - 38]); }
        refill();
        S.rm = (uint8_t)rm; S.back = (uint8_t)s; S.land = 0;
        W_(0xF0, 2);
        if (trace()) fprintf(stderr, "[hub] capsule %d: rematch %d at page %d\n", s, rm, R(0x0684));
        return 1;
    }
    if (!rematch_stage()) { S.rm = NONE; return 0; }
    int s = S.back;
    if (f == 1) {                                                    /* won */
        S.won[s >> 3] |= (uint8_t)(1u << (s & 7));
        refill();
        if (trace()) fprintf(stderr, "[hub] rematch %d won (%d/%d)\n", S.rm, mm6_hub_won_count(), MM6_HUB_RMS);
        to_hall(s);
        mm6_save_write();
        return 1;
    }
    if (f == 2) {                                                    /* a death: back to the hall */
        if (trace()) fprintf(stderr, "[hub] rematch %d lost\n", S.rm);
        to_hall(s);
        return 1;
    }
    /* a game over: MM6's menu; CONTINUE restarts the hall (CD49) */
    mm6_crossover_choose(MM6X_HUB);
    W_(0x51, 0);
    S.rm = NONE; S.slot = NONE; S.land = 0;
    return 0;
}
void mm6_hub_stage_begin(void)
{
    if (!s_on || cyc_mod_isolated()) return;
    if (cur() != MM6X_HUB || R(0x51) != 0) { S.live = 0; return; }
    if (!S.qa) {
        const char *e = getenv("MM6_HUB_WON");
        if (e && *e) { unsigned long long m = strtoull(e, NULL, 16); for (int i = 0; i < 6; ++i) S.won[i] = (uint8_t)(m >> (8 * i)); S.won[5] &= 0x7F; }
        S.qa = 1;
    }
    set_glass();
    S.live = 1; S.slot = NONE;
    if (trace()) fprintf(stderr, "[hub] hall loads at page %d (%d won)\n", R(0x0684), mm6_hub_won_count());
}

/* ---- play ------------------------------------------------------------------------------------- */
static int player_free(void)
{
    int hp = R(0x03E5);
    return R(0x03A0) == 0x04 && R(0x0441) == 0x38 && R(0x04B4) == 0 && hp && !(hp & 0x80);
}
/* MM6's teleport out where he stands (38:923A; mm6_wily3h.c's beam_out), then CD84 */
static void beam_out(int s)
{
    S.slot = (uint8_t)s;
    W_(0x060D, 0); W_(0x0624, 0);
    W_(0x05DF, 0); W_(0x05F6, 0); W_(0x05B1, 0); W_(0x05C8, 0);
    W_(0x0413, 0x92); W_(0x042A, 0x3A);
    if (trace()) fprintf(stderr, "[hub] capsule %d touched at %02X:%02X,%02X\n", s, R(0x046F), R(0x0486), R(0x04CB));
}
void mm6_hub_frame(void)
{
    if (!s_on || cyc_mod_isolated() || cur() != MM6X_HUB || R(0x51) != 0 || !S.live || R(0xF0) != 0) return;
    /* the teleport's rise ends at once */
    if (S.slot != NONE && R(0x03A0) == 0x04 && (R(0x0624) & 0x80) && R(0x04CB) >= 8 && R(0x04CB) < 0xF0) W_(0x04CB, 4);
    /* back from a rematch: READY cut, the beam moved to the capsule's x and down near the corridor */
    if (S.land && R(0x03A0) == 0x03) {
        unsigned c = (unsigned)R(0x0413) << 8 | R(0x042A);
        if (R(0x0486) != S.lx) { W_(0x0486, S.lx); W_(0x9F, S.lx); }
        if (c == 0x8DFD && R(0x05B1) > 1) W_(0x05B1, 1);
        else if (c != 0x8DFD && c != 0x8DE2 && R(0x04CB) <= 0x30 && R(0x04CB) < S.ly) { W_(0x04CB, S.ly); S.land = 0; }
    }
    if (S.slot != NONE || R(0xFB) == 0 || R(0x56) != 0 || !player_free()) return;
    static int go = -2;
    if (go == -2) { const char *e = getenv("MM6_HUB_GO"); go = e && *e ? atoi(e) : -1; }
    if (go >= 0 && go <= MM6_HUB_RMS) {                              /* QA: straight into one capsule */
        int s = go == MM6_HUB_RMS ? EXIT_SLOT : -1;
        for (int i = 0; i < MM6_HUB_RMS && s < 0; ++i) if (k_order[i] == go) s = i;
        go = -1;
        if (s >= 0 && !dark(s)) { beam_out(s); return; }
    }
    int page = R(0x046F), x = R(0x0486), y = R(0x04CB);
    for (int s = 0; s < MM6_HUB_SLOTS; ++s) {
        if (slot_page(s) != page || abs(x - slot_x(s)) > 6 || abs(y - slot_stand(s)) > 2 || dark(s)) continue;
        W_(0x0486, slot_x(s));                                       /* snapped to the capsule */
        beam_out(s);
        return;
    }
}

/* ---- no boss intro screen for the hall (3C:80C5, far call from 3F:F1A8) ----------------------------- */
static int on_boss_show(uint16_t addr)
{
    (void)addr;
    return s_on && !cyc_mod_isolated() && cur() == MM6X_HUB && R(0x51) == 0;   /* RTS */
}

/* ---- savestate ----------------------------------------------------------------------------------- */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S) return -1;
    S.version = SS_VERSION;
    memcpy(out, &S, sizeof S);
    return (int)sizeof S;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof S && in[0] == SS_VERSION); }
static void reset(void) { memset(&S, 0, sizeof S); S.rm = S.back = S.slot = NONE; }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    reset();
    if (len) memcpy(&S, in, sizeof S);
    return 1;
}
void mm6_hub_enable(int on)
{
    s_on = on;
    uint8_t keep[7]; mm6_hub_save(keep);
    reset();
    mm6_hub_load(keep);
    nes_mod_set_function_hook_enabled("mm6.hub.boss-show", on);
}
void mm6_hub_register(void)
{
    reset();
    nes_mod_register_function_entry_plugin("mm6.hub.boss-show", 0x80C5, on_boss_show);
    nes_mod_register_savestate_hook("mm6.hub", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.hub", ss_valid);
}
