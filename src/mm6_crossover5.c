/* Mega Man 5 stages in the crossover (crossover stages 24-31 = MM5 stage
 * 0-7: gravity wave stone gyro star charge napalm crystal; [S5] 68-75 = MM5
 * stages $08-$0F: Dark Man 1-4, Wily 1-4; s = mm6x_mm5_stage(k) everywhere).
 *
 * MM5 runs MM4's engine and stage format at other addresses
 * (tools/crossover/mm5/MM5_ENEMIES_0-3.md 1.13), so this is
 * mm6_crossover4.c with MM5's tables. The differences:
 * - The ROM: --mm5-rom FILE / --mm-rom-dir, Mega Man 5 (USA): 256 KB PRG +
 *   256 KB CHR-ROM (MMC3). Both go into the cartridge (mm6_crossover.c).
 * - The layout (mm6x5_build): rooms $A950 (+ $A968: bit 7 boss shutter room,
 *   bit 6 may go back left, bits 0-5 palette record), warps $A9E0 ([screen,
 *   $80 up / $40 down, dest screen, dest room]). The rooms end at the boss room
 *   (the second of two $A968 bit 7 rooms); a $00 room has no screens (Stone
 *   separates its warp-connected parts with them). Every room is a scroll lock,
 *   as MM4's sections. MM6 has 32 pages: dead-end side rooms go first (Stone's
 *   two item rooms), then repeated screens of long horizontal rooms (Wave's
 *   jet-ski runs: 22 and 27 screens of one layout).
 * - BG CHR: CHR-ROM, MMC3 R0 ($0000) / R1 ($0800), 2 KB each: the stage start
 *   ($A980/$A981), room palette records (R1), list commands (pairs 1B:$9E56),
 *   checkpoint records and the CHR animation engine (fixed $DB97; Gravity's
 *   main-loop R0 cycle, fixed $DEF9). The start goes into the cartridge
 *   (mm6_crossover.c); the rest is written into CHR-RAM here, only while
 *   CHR-RAM holds banks of the stage's own (menus and loads are left alone).
 * - Palettes: the room palette records (bank 0 $8000 via fixed $F32D: BG set
 *   $A988 + 20 n with its 4 pal-anim programs, sprite rows 2-3 colours 1-3),
 *   list commands (codes >= $C0, 1B:$9916), the pal-anim engine (fixed $DBD1),
 *   Wave's and Napalm's room hooks (fixed $D07F). BG on MM6's $0360-$036F,
 *   sprite rows 2-3 on $0379-$037F.
 * - Checkpoints: bank $17 $9169 + 6 s: 2 x [screen, room, restart record]
 *   (record bank $0B $8194/$81A8: EA, EB, -, CHR-anim program, 16 colours, 4
 *   pal-anim programs). MM6's restart page $0684 is set on the trigger page.
 * - Collision nibbles (mm6_crossover.c k_mm5_type): conveyors $5 / $7 (0.5
 *   px/f, MM6's own belt speed), foreground $6 (air; mm6x5_sprites puts the
 *   player's sprites behind the BG while he overlaps one, as MM5's 1B:$9795),
 *   water $8; Star Man's whole stage is water (MM5 runs the player's gravity 1
 *   frame in 3 there, 1B:$96E5).
 * - [S5] The castle (tools/crossover/mm5/MM5_ENDGAME_STAGES.md section 1, 6.2):
 *   rooms, layouts, spawns and the start CHR / palette come from the stage's
 *   own bank, its blocks / metatiles / tiles / attributes from bank F:$D4C2[s]
 *   (DM4 reads bank 8, W4 bank $0E), and Wily 3's screens 8-15 (the refight
 *   arenas) from bank F:$D793[screen] (0-7: each Robot Master's own boss room;
 *   fixed $D758 / $D17D test stage $0E). Room walk: Wily 1's junk rooms after
 *   its boss pair are dropped (the walk ends at the pair); Dark Man 4 has a lone
 *   boss room (room 3, no corridor, no MM6 doors); rooms right after the boss
 *   room up to a $00 descriptor are appended as pages of their own (Wily 4's
 *   room 6, the cage and the collapse, reached by player state $1C in MM5,
 *   1B:$8B64). Wily 3 has no boss pair: its pages are room 0 (screens 0-2,
 *   walked) and every teleporter pad destination of 1B:$8FBB ([screen, room,
 *   x, y] per pad drawn from Wily 3's own bank: the hub, the Wily Press), one
 *   locked page each, in screen order; nothing scrolls between them
 *   (mm6_wily5.c's pad stand-in and the H5 step move the player). The eight
 *   arenas (screens 8-15) are not converted: they are the Robot Master stages'
 *   boss rooms (H5: play them as guests, as mm6_wily4h.c does for MM4).
 * Runtime state is in RAM or in the "mm6.crossover5" savestate record. */
#include "mm6_crossover.h"
#include "mm6_crossover5.h"
#include "mm6_layer4.h"   /* [F5] */
#include "cyc_mod.h"
#include "cyc_core.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MM5_PRG_FNV 0x7e182e60u   /* FNV-1a of Mega Man 5 (USA) PRG */
#define MM5_CHR_FNV 0x8aa1e134u   /* and CHR-ROM */
#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))

static uint8_t *s_mm5;

static uint32_t fnv(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}
int mm6_crossover_set_mm5_rom(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t head[16];
    uint8_t *rom = malloc(MM5_PRG_SIZE + MM5_CHR_SIZE);
    int ok = rom && fread(head, 1, 16, f) == 16 && !memcmp(head, "NES\x1a", 4) && head[4] == 16 && head[5] == 32 &&
             !(head[6] & 4) && fread(rom, 1, MM5_PRG_SIZE + MM5_CHR_SIZE, f) == MM5_PRG_SIZE + MM5_CHR_SIZE &&
             fnv(rom, MM5_PRG_SIZE) == MM5_PRG_FNV && fnv(rom + MM5_PRG_SIZE, MM5_CHR_SIZE) == MM5_CHR_FNV;
    fclose(f);
    if (!ok) { free(rom); fprintf(stderr, "[crossover] %s is not Mega Man 5 (USA)\n", path); return 0; }
    free(s_mm5); s_mm5 = rom;
    return 1;
}
int mm6_crossover_has_mm5(void) { return s_mm5 != NULL; }
const uint8_t *mm6_crossover_mm5(void) { return s_mm5; }

/* MM5 PRG: 8 KB bank b, CPU address a in that bank's window; the stage bank
 * is the stage id at $A000; fixed banks $1E ($C000) / $1F ($E000). */
static const uint8_t *m5(unsigned b, unsigned a) { return s_mm5 + b * 0x2000u + (a & 0x1FFFu); }
#define SB(s) ((unsigned)(s))
static uint8_t fixed(unsigned a) { return s_mm5[(a >= 0xE000 ? 0x1Fu : 0x1Eu) * 0x2000u + (a & 0x1FFFu)]; }
/* [S5] the bank of a screen's blocks, metatiles, tiles and attributes ($27): F:$D4C2[stage]; Wily 3
 * ($0E, fixed $D758) per screen from F:$D793[screen] (its arenas 8-15: the Robot Master banks) */
#define W3_STAGE 0x0E
static unsigned TB(int s, unsigned screen)
{
    return s == W3_STAGE && screen < 16 ? fixed(0xD793u + screen) : fixed(0xD4C2u + (unsigned)s);
}
static const uint8_t *chr1k(unsigned bank) { return s_mm5 + MM5_PRG_SIZE + (bank & 0xFFu) * 0x400u; }

/* ---- stage analysis ------------------------------------------------------ */
#define NROOMS 24
#define NSCR 96
typedef struct {
    uint8_t desc[NROOMS], parm[NROOMS], first[NROOMS], reach[NROOMS], parent[NROOMS], keep[NROOMS];
    int nrooms, d1;                     /* rooms 0..nrooms-1 (corridor d1, boss room d1+1) */
    int boss;                           /* [S5] the boss room (d1 + 1; Dark Man 4: its lone boss room, d1 = -1) */
    int after;                          /* [S5] rooms boss+1 .. nrooms-1 come after the boss room (Wily 4's room 6) */
    int nwarp;
    struct { uint8_t screen, dir, dest, room; } warp[16];
    uint8_t room_of[NSCR];
} Rooms;

static int nscreens(uint8_t d) { return d ? (d & 0x1F) + 1 : 0; }
static int dir_in(uint8_t d) { return (d & 0xE0) == 0x20 ? 'R' : (d & 0x80) ? 'U' : (d & 0x40) ? 'D' : 0; }
static int room_last(const Rooms *S, int c) { return S->first[c] + nscreens(S->desc[c]) - 1; }

static int rooms(int s, Rooms *S)
{
    memset(S, 0, sizeof *S);
    memset(S->room_of, 0xFF, sizeof S->room_of);
    S->d1 = -1;
    for (int r = 1; r < NROOMS && S->d1 < 0; ++r)
        if ((*m5(SB(s), 0xA968u + (unsigned)r) & 0x80) && (*m5(SB(s), 0xA967u + (unsigned)r) & 0x80) && *m5(SB(s), 0xA950u + (unsigned)r)) S->d1 = r - 1;
    if (S->d1 >= 1) S->boss = S->d1 + 1;
    else if (s >= 8) {                                    /* [S5] Dark Man 4: a lone boss room, no corridor */
        S->d1 = -1;
        for (int r = 1; r < NROOMS && !S->boss; ++r)
            if ((*m5(SB(s), 0xA968u + (unsigned)r) & 0x80) && *m5(SB(s), 0xA950u + (unsigned)r)) S->boss = r;
        if (!S->boss) return 0;
    } else return 0;
    S->nrooms = S->boss + 1;
    while (s >= 8 && S->nrooms < NROOMS && *m5(SB(s), 0xA950u + (unsigned)S->nrooms)) ++S->nrooms, ++S->after;   /* [S5] */
    int screen = 0;
    for (int i = 0; i < S->nrooms; ++i) {
        S->desc[i] = *m5(SB(s), 0xA950u + (unsigned)i);
        S->parm[i] = *m5(SB(s), 0xA968u + (unsigned)i);
        S->first[i] = (uint8_t)screen;
        int n = nscreens(S->desc[i]);
        if (screen + n > NSCR) return 0;
        for (int k = 0; k < n; ++k) S->room_of[screen + k] = (uint8_t)i;
        screen += n;
    }
    for (int i = 0; i < 16; ++i) {
        const uint8_t *w = m5(SB(s), 0xA9E0u + 4u * (unsigned)i);
        if (w[0] >= 0x80) break;
        S->warp[S->nwarp].screen = w[0]; S->warp[S->nwarp].dir = w[1];
        S->warp[S->nwarp].dest = w[2]; S->warp[S->nwarp].room = w[3]; ++S->nwarp;
    }
    /* reachable rooms from 0 (the next room by its entry bits, warps) */
    memset(S->parent, 0xFF, sizeof S->parent);
    uint8_t q[NROOMS]; int qh = 0, qt = 0;
    S->reach[0] = 1; q[qt++] = 0;
    while (qh < qt) {
        int c = q[qh++], last = room_last(S, c);
        int nx[NROOMS + 16], nn = 0;
        if (c + 1 < S->nrooms && dir_in(S->desc[c + 1]) && S->desc[c]) nx[nn++] = c + 1;
        for (int w = 0; w < S->nwarp; ++w)
            if (S->warp[w].screen >= S->first[c] && S->warp[w].screen <= last && S->warp[w].room < S->nrooms) nx[nn++] = S->warp[w].room;
        for (int i = 0; i < nn; ++i)
            if (!S->reach[nx[i]] && S->desc[nx[i]]) { S->reach[nx[i]] = 1; S->parent[nx[i]] = (uint8_t)c; q[qt++] = (uint8_t)nx[i]; }
    }
    for (int i = 0; i < S->nrooms; ++i) S->keep[i] = S->reach[i] || (i > S->boss && S->desc[i]);   /* [S5] (after the boss: kept) */
    return 1;
}

/* A room with no way out except back (and no boss door): a side room. */
static int dead_end(const Rooms *S, int c)
{
    if (c >= S->d1) return 0;
    if (c + 1 < S->nrooms && S->desc[c + 1] && dir_in(S->desc[c + 1]) && S->keep[c + 1]) return 0;
    for (int w = 0; w < S->nwarp; ++w)
        if (S->warp[w].screen >= S->first[c] && S->warp[w].screen <= room_last(S, c) && S->warp[w].room != S->parent[c]) return 0;
    return 1;
}

#define NST5 16                         /* [S5] MM5 stages 0-15 (the Robot Masters, then the castle) */
static M4Layout s_lay[NST5];
static uint8_t s_have[NST5];
static int8_t s_page_of[NST5][NSCR];    /* MM6 page of each MM5 screen, -1 = not converted */
static uint8_t s_chr0[NST5][0x1000];    /* the start BG CHR (R0, R1) */
static uint8_t s_pal0[NST5][16];
static uint8_t s_cand[NST5][2][16], s_ncand[NST5][2];   /* R0 / R1 banks the stage shows (CHR-RAM "ours" test) */
static int8_t s_door_row[NST5];

const M4Layout *mm6x5_layout(int s) { return s >= 0 && s < NST5 && s_have[s] ? &s_lay[s] : NULL; }
const uint8_t *mm6x5_chr(int s) { return s_chr0[s]; }
const uint8_t *mm6x5_palette(int s) { return s_pal0[s]; }
int mm6x5_door_row(int s) { return s >= 0 && s < NST5 ? s_door_row[s] : -1; }
int mm6x5_door_top(int s) { return s >= 0 && s < NST5 && s_door_row[s] > 0 ? (s_door_row[s] - 1) * 16 : -1; }
int mm6x5_block_bank(int s, int screen) { return s_mm5 && s >= 0 && s < NST5 && screen >= 0 && screen < NSCR ? (int)TB(s, (unsigned)screen) : -1; }

/* [S5] MM5 screen `screen` of stage s, cell (x16, y16): layout from the stage bank, the rest from TB */
int mm6x5_screen_cell(int s, int screen, int x16, int y16, uint8_t tiles[4], uint8_t *pal)
{
    if (!s_mm5 || s < 0 || s >= NST5 || screen < 0 || screen >= NSCR || x16 < 0 || x16 > 15 || y16 < 0 || y16 > 15) return -1;
    unsigned tb = TB(s, (unsigned)screen);
    uint8_t layout = *m5(SB(s), 0xA900u + (unsigned)screen);
    uint8_t blk = *m5(tb, 0xB600u + layout * 64u + (unsigned)(y16 >> 1) * 8u + (unsigned)(x16 >> 1));
    uint8_t mt = *m5(tb, 0xB200u + blk * 4u + (unsigned)(y16 & 1) * 2u + (unsigned)(x16 & 1));
    if (tiles) for (int t = 0; t < 4; ++t) tiles[t] = *m5(tb, 0xAD00u + 0x100u * (unsigned)t + mt);
    uint8_t attr = *m5(tb, 0xB100u + mt);
    if (pal) *pal = attr & 3;
    return attr >> 4;
}
int mm6x5_cell(int s, int page, int x16, int y16, uint8_t tiles[4], uint8_t *pal)
{
    if (s < 0 || s >= NST5 || page < 0 || page >= s_lay[s].pages) return -1;
    return mm6x5_screen_cell(s, (uint8_t)s_lay[s].screen[page], x16, y16, tiles, pal);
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

static void cand(int s, int reg, unsigned bank)
{
    bank &= 0xFE;
    for (int i = 0; i < s_ncand[s][reg]; ++i) if (s_cand[s][reg][i] == bank) return;
    if (s_ncand[s][reg] < 16) s_cand[s][reg][s_ncand[s][reg]++] = (uint8_t)bank;
}
static void cand_prog(int s, unsigned p)          /* a CHR-anim program's banks */
{
    unsigned y = fixed(0xDDB3u + (p & 0x7F)), last = fixed(0xDDBBu + y), reg = fixed(0xDDBDu + y);
    for (unsigned i = 0; i <= last && i < 16 && reg < 2; ++i) cand(s, (int)reg, fixed(0xDDBEu + y + i));
}
static const uint8_t *cp_record(unsigned rec)      /* bank $0B $8194/$81A8 */
{
    unsigned p = *m5(0x0B, 0x8194u + rec) | *m5(0x0B, 0x81A8u + rec) << 8;
    return p >= 0x8000 && p < 0xA000 ? m5(0x0B, p) : NULL;
}


/* [S5] Wily 3: room 0 walked, then one locked page per teleporter pad destination (1B:$8FBB, 4 bytes per
 * pad: screen, room, x, landing y) drawn from Wily 3's own blocks (the hub, the Wily Press), in screen order.
 * The arenas (the destinations drawn from a Robot Master's bank, F:$D793) are not converted: they are the
 * Robot Master stages' own boss rooms (as MM4's Wily 3 refights, mm6_wily4h.c, play in the Robot Master
 * stage as a guest), and eight more banks' metatiles do not fit one MM6 TSA (256 16x16). */
static int build_w3(int s, const Rooms *S, M4Layout *L)
{
    int sc[NSCR], room[NSCR], n = 0;
    for (int k = 0; k < nscreens(S->desc[0]); ++k) { sc[n] = S->first[0] + k; room[n++] = 0; }
    int walked = n;
    for (unsigned i = 0; i < 64; ++i) {
        const uint8_t *d = m5(0x1B, 0x8FBBu + 4u * i);
        if (d[1] >= S->nrooms || !S->desc[d[1]] || d[0] >= 16) break;   /* (the table after it: 1B:$8FE3) */
        if (TB(s, d[0]) != TB(s, 0)) continue;           /* an arena */
        int dup = 0;
        for (int j = 0; j < n; ++j) dup |= sc[j] == d[0];
        if (dup || n >= M4_MAX_PAGES) continue;
        int at = n++;
        while (at > walked && sc[at - 1] > d[0]) { sc[at] = sc[at - 1]; room[at] = room[at - 1]; --at; }
        sc[at] = d[0]; room[at] = d[1];
    }
    for (int p = 0; p < n; ++p) {
        L->screen[p] = (int8_t)sc[p]; L->section[p] = (int8_t)room[p];
        s_page_of[s][sc[p]] = (int8_t)p;
        if (sc[p] < 64) L->page_of[sc[p]] = (int8_t)p;
    }
    L->pages = n;
    L->door_page = -1;
    for (int p = 0; p < n; ++p) {
        if (L->nobj >= M4_MAX_OBJS) return 0;
        int horiz = p < walked && walked > 1, first = p == 0, last = p == walked - 1;
        if (horiz && !first && !last) continue;
        M4Obj *o = &L->obj[L->nobj++];
        o->page = (uint8_t)p; o->x = !horiz ? 0x80 : first ? 0x40 : 0xC0;
        o->flags = !horiz ? 0 : first ? 1 : 2;
    }
    return 1;
}

static int build_stage(int s)
{
    Rooms S;
    if (!rooms(s, &S)) return 0;
    M4Layout *L = &s_lay[s];
    memset(L, 0, sizeof *L);
    memset(L->page_of, -1, sizeof L->page_of);
    memset(s_page_of[s], -1, sizeof s_page_of[s]);
    const int d1 = S.d1, a = d1 >= 0 ? d1 - 1 : -1, boss = S.boss;   /* [S5] DM4: no corridor (d1, a = -1) */
    const int8_t *page_of = s_page_of[s];
    if (s == W3_STAGE) { if (!build_w3(s, &S, L)) return 0; goto tables; }
    if ((d1 >= 0 && (a < 0 || !S.reach[a] || !S.reach[d1])) || !S.reach[boss]) return 0;
    /* the screens of each room (long rooms lose repeated screens below) */
    uint8_t scr[NROOMS][32]; int ns[NROOMS], total = 0;
    for (int i = 0; i < S.nrooms; ++i) {
        ns[i] = 0;
        for (int k = 0; k < nscreens(S.desc[i]) && k < 32; ++k) scr[i][ns[i]++] = (uint8_t)(S.first[i] + k);
        if (S.keep[i]) total += ns[i];
    }
    for (int i = S.nrooms - 1; i >= 0 && total > M4_MAX_PAGES; --i)
        if (S.keep[i] && i != a && i != d1 && i < boss && i != 0 && dead_end(&S, i)) {
            S.keep[i] = 0; total -= ns[i]; L->dropped += ns[i];
        }
    /* a screen with the layout of the one before it, inside a horizontal room
     * (not its first or last screen), from the room with the most of them */
    while (total > M4_MAX_PAGES) {
        int best = -1, bn = 0;
        for (int i = 0; i < S.nrooms; ++i) {
            if (!S.keep[i] || !(S.desc[i] & 0x20) || (d1 >= 0 && i >= d1) || i >= boss) continue;
            int n = 0;
            for (int k = 1; k + 1 < ns[i]; ++k) n += *m5(SB(s), 0xA900u + scr[i][k]) == *m5(SB(s), 0xA900u + scr[i][k - 1]);
            if (n > bn) { bn = n; best = i; }
        }
        if (best < 0) return 0;
        int k = ns[best] - 2;
        while (*m5(SB(s), 0xA900u + scr[best][k]) != *m5(SB(s), 0xA900u + scr[best][k - 1])) --k;
        memmove(&scr[best][k], &scr[best][k + 1], (size_t)(ns[best] - k - 1));
        --ns[best]; --total; ++L->dropped;
    }
    int order[NROOMS], no = 0;
    for (int i = 0; i < boss; ++i) if (S.keep[i] && ns[i] && i != a && i != d1) order[no++] = i;
    if (a >= 0) { order[no++] = a; order[no++] = d1; }
    order[no++] = boss;
    for (int i = boss + 1; i < S.nrooms; ++i) if (S.keep[i] && ns[i]) order[no++] = i;   /* [S5] after the boss room */
    for (int o = 0; o < no; ++o)
        for (int k = 0; k < ns[order[o]]; ++k) {
            int sc = scr[order[o]][k];
            L->screen[L->pages] = (int8_t)sc; L->section[L->pages] = (int8_t)order[o];
            s_page_of[s][sc] = (int8_t)L->pages;
            if (sc < 64) L->page_of[sc] = (int8_t)L->pages;
            ++L->pages;
        }
    L->door_page = a >= 0 ? page_of[room_last(&S, a)] : -1;   /* [S5] DM4: no MM6 doors */
    if (a >= 0 && L->door_page < 0) return 0;
    /* scroll objects: one per page of a vertical room / single screen; first
     * (x $40, may scroll right) and last (x $C0, may scroll left) of a horizontal one */
    int obj_first[NSCR], obj_last[NSCR];
    for (int i = 0; i < NSCR; ++i) obj_first[i] = obj_last[i] = -1;
    for (int o = 0; o < no; ++o) {
        int c = order[o], n = ns[c];
        int horiz = (S.desc[c] & 0x20) && n > 1;
        for (int k = 0; k < n; ++k) {
            int sc = scr[c][k];
            if (L->nobj + 2 > M4_MAX_OBJS) return 0;
            if (horiz && k != 0 && k != n - 1) continue;
            M4Obj *ob = &L->obj[L->nobj];
            ob->page = (uint8_t)page_of[sc]; ob->x = !horiz ? 0x80 : k == 0 ? 0x40 : 0xC0;
            ob->flags = !horiz ? 0 : k == 0 ? 1 : 2;
            ob->door = d1 < 0 ? 0 : c == d1 ? 2 : c == boss ? 3 : (c == a && k == n - 1) ? 1 : 0;
            obj_first[sc] = obj_last[sc] = L->nobj++;
        }
    }
    /* moves: inside a vertical room; to the next room (its entry bits); back to
     * the previous one (vertical); warps */
    for (int o = 0; o < no; ++o) {
        int c = order[o], n = ns[c], d = dir_in(S.desc[c]);
        int l = scr[c][n - 1];
        if (!(S.desc[c] & 0x20) || n == 1)
            for (int k = 0; k + 1 < n && (d == 'U' || d == 'D'); ++k) {
                int sc = scr[c][k], sn = scr[c][k + 1];
                exit_to(&L->obj[obj_last[sc]], d, page_of[sc], page_of[sn]);
                exit_to(&L->obj[obj_first[sn]], d == 'U' ? 'D' : 'U', page_of[sn], page_of[sc]);
            }
        int door_pair = d1 >= 0 && (c == a || c == d1);   /* the MM6 doors scroll these */
        if (c + 1 < S.nrooms && S.keep[c + 1] && ns[c + 1] && dir_in(S.desc[c + 1]) && !door_pair && c < boss) {
            int nd = dir_in(S.desc[c + 1]), nf = scr[c + 1][0];
            if (obj_last[l] >= 0) exit_to(&L->obj[obj_last[l]], nd, page_of[l], page_of[nf]);
            if (nd != 'R' && obj_first[nf] >= 0) exit_to(&L->obj[obj_first[nf]], nd == 'U' ? 'D' : 'U', page_of[nf], page_of[l]);
        }
    }
    for (int w = 0; w < S.nwarp; ++w) {
        int sc = S.warp[w].screen, dst = S.warp[w].dest;
        if (sc >= NSCR || dst >= NSCR || page_of[sc] < 0 || page_of[dst] < 0) continue;
        int dir = (S.warp[w].dir & 0x80) ? 'U' : (S.warp[w].dir & 0x40) ? 'D' : 'R';
        int oi = obj_last[sc] >= 0 ? obj_last[sc] : obj_first[sc];
        if (oi < 0) { fprintf(stderr, "[crossover] MM5 stage %d: warp at screen %d inside a room\n", s, sc); continue; }
        exit_to(&L->obj[oi], dir, page_of[sc], page_of[dst]);
    }
    /* [J] Wave's jet-ski rooms 8 / 10: their inner pages all show one screen of their layout ($0F)
     * that has no objects (room 8's last, room 10's first); mm6_jetski5.c makes the rooms as long as
     * MM5's by wrapping the camera over them and spawns the inner screens' objects itself */
    if (s == 1)
        for (int room = 8; room <= 10; room += 2) {
            int fp = -1, lp = -1;
            for (int p = 0; p < L->pages; ++p) if (L->section[p] == room) { if (fp < 0) fp = p; lp = p; }
            if (fp < 0 || lp - fp < 4) continue;
            int keep = (uint8_t)L->screen[room == 8 ? lp : fp];
            for (int p = fp + 1; p < lp; ++p) {
                int sc = (uint8_t)L->screen[p];
                s_page_of[s][sc] = -1;
                if (sc < 64) L->page_of[sc] = -1;
                L->screen[p] = (int8_t)keep;
            }
        }
tables:
    /* checkpoints: bank $17 $9169 + 6 s + 3 cp = [screen, room, record] */
    for (int cp = 0; cp < 2; ++cp) {
        int sc = *m5(0x17, 0x9169u + 6u * (unsigned)s + 3u * (unsigned)cp);
        L->cp_trigger[cp] = L->cp_start[cp] = sc < NSCR ? page_of[sc] : -1;
    }
    /* boss doors: the open record's PPU address (fixed $D231 + 8 s) is the
     * shutter's bottom cell (column 30 = x16 15); MM5's shutters are 3 cells */
    unsigned ppu = (unsigned)fixed(0xD231u + 8u * (unsigned)s) << 8 | fixed(0xD232u + 8u * (unsigned)s);
    int bottom = (int)((ppu & 0x3FFu) >> 6);
    s_door_row[s] = (int8_t)(L->door_page >= 0 && bottom >= 3 && bottom < 15 ? bottom - 2 : -1);
    /* the start BG CHR and palette */
    unsigned r0 = *m5(SB(s), 0xA980), r1 = *m5(SB(s), 0xA981);
    memcpy(s_chr0[s], chr1k(r0 & 0xFE), 0x800);
    memcpy(s_chr0[s] + 0x800, chr1k(r1 & 0xFE), 0x800);
    memcpy(s_pal0[s], m5(SB(s), 0xA988), 16);
    /* the banks the stage can show in R0 / R1 */
    s_ncand[s][0] = s_ncand[s][1] = 0;
    cand(s, 0, r0); cand(s, 1, r1);
    for (int i = 0; i < S.nrooms; ++i) {
        unsigned n = S.parm[i] & 0x3F;
        if (n && *m5(0x00, 0x809Eu + 8u * (n - 1) + 4)) cand(s, 1, *m5(0x00, 0x809Eu + 8u * (n - 1) + 4));
    }
    for (int i = 0; i < 128; ++i) {
        if (*m5(SB(s), 0xAA00u + (unsigned)i) == 0xFF) break;
        uint8_t code = *m5(SB(s), 0xAB80u + (unsigned)i);
        if (code < 0xC0) continue;
        unsigned y = code & 0x3F, x = *m5(0x1B, 0x9DB2u + y);
        if (x & 0x80) { cand_prog(s, x); continue; }
        if (x < 0x10) {
            uint8_t v = *m5(0x1B, 0x9DE2u + y);
            if (v & 0x80) continue;
            x = *m5(0x1B, 0x9E12u + 4u * v);
            if (!x || (x & 0x80)) continue;
        }
        cand(s, 0, *m5(0x1B, 0x9E56u + x)); cand(s, 1, *m5(0x1B, 0x9E57u + x));
    }
    for (int cp = 0; cp < 2; ++cp) {
        const uint8_t *rec = cp_record(*m5(0x17, 0x916Bu + 6u * (unsigned)s + 3u * (unsigned)cp));
        if (!rec) continue;
        cand(s, 0, rec[0]); cand(s, 1, rec[1]);
        if (rec[3] & 0x80) cand_prog(s, rec[3]);
    }
    if (s == 0) for (unsigned i = 0; i < 4; ++i) cand(s, 0, fixed(0xDF4Fu + i));   /* Gravity's R0 cycle */
    return 1;
}

int mm6x5_build(void)
{
    if (!s_mm5) return 0;
    int any = 0;
    for (int s = 0; s < NST5; ++s) {
        s_have[s] = (uint8_t)build_stage(s);
        if (!s_have[s]) fprintf(stderr, "[crossover] MM5 stage %d: layout does not fit MM6\n", s);
        if (s_have[s] && getenv("MM6X_LAYOUT")) {           /* QA: the page / object plan */
            const M4Layout *L = &s_lay[s];
            fprintf(stderr, "[crossover] MM5 stage %d: %d pages, door page %d (row %d), checkpoints %d %d, dropped %d\n  pages:", s,
                    L->pages, L->door_page, s_door_row[s], L->cp_start[0], L->cp_start[1], L->dropped);
            for (int p = 0; p < L->pages; ++p) fprintf(stderr, " %d:s%d/%d", p, (uint8_t)L->screen[p], L->section[p]);
            for (int i = 0; i < L->nobj; ++i) {
                const M4Obj *o = &L->obj[i];
                fprintf(stderr, "\n  obj p%d x%02X fl%d door%d:", o->page, o->x, o->flags, o->door);
                for (int e = 0; e < o->n; ++e) fprintf(stderr, " k%d->%d", o->kind[e], o->dest[e] == 0xFF ? -1 : o->dest[e]);
            }
            fprintf(stderr, "\n  R0:");
            for (int i = 0; i < s_ncand[s][0]; ++i) fprintf(stderr, " %02X", s_cand[s][0][i]);
            fprintf(stderr, " R1:");
            for (int i = 0; i < s_ncand[s][1]; ++i) fprintf(stderr, " %02X", s_cand[s][1][i]);
            fprintf(stderr, "\n");
        }
        any |= s_have[s];
    }
    return any;
}

/* MM5's beam (fixed $DE3A, 1B:$8539) lands on the first floor at or below y
 * $70 under x $80; MM6's first floor test is at Y >= 3F:E092 (feet + $0B), so
 * start it in the cell above that floor. */
uint8_t mm6x5_beam_y(int s, int page, int (*solid_top)(int s, int page, int x16, int y16))
{
    for (int y16 = 0x70 >> 4; y16 < 15; ++y16)
        for (int x16 = 7; x16 <= 8; ++x16)
            if (solid_top(s, page, x16, y16) && !solid_top(s, page, x16, y16 - 1)) {
                int y = y16 * 16 - 0x0B - 15;
                return (uint8_t)(y < 0x20 ? 0x20 : y);
            }
    for (int y16 = 1; y16 < 15; ++y16)                    /* none below $70: the first one from the top */
        for (int x16 = 7; x16 <= 8; ++x16)
            if (solid_top(s, page, x16, y16) && !solid_top(s, page, x16, y16 - 1)) {
                int y = y16 * 16 - 0x0B - 15;
                return (uint8_t)(y < 0x20 ? 0x20 : y);
            }
    return 0x70;
}

/* ---- runtime ------------------------------------------------------------- */
typedef struct {
    uint8_t stage, room, valid, r0, r1;
    uint8_t prog[4], phase[4], tick[4];        /* pal-anim slots ($05F0 / $05F4 / $05F8) */
    uint8_t chr_prog, chr_phase, chr_tick;     /* CHR-anim ($05D0 / $05D1 / $05D2) */
    uint8_t cam_lo, cam_hi, pal[16], spr[6];   /* BG colours, sprite rows 2-3 colours 1-3 */
    uint8_t behind;                            /* the player overlaps a foreground cell */
} Rt;
static Rt s_rt;

static int page_now(int s) { int p = R(0x57); return p < s_lay[s].pages ? p : -1; }

static void put_bg(int i, uint8_t c) { s_rt.pal[i] = c & 0x3F; W(0x0360 + i, c & 0x3F); }
/* An enemy AI's BG palette row (Wave's Octoper, Napalm's drill): colours 1-3 of row `row`, kept in
 * our record (so the per-frame check keeps them), and that row's palette animation stopped (MM5
 * stops it too while it writes the row). c = NULL puts the room's own colours (and animation) back;
 * a new room or a restart does too. */
void mm6x5_bg_row(int k, int row, const uint8_t c[3])
{
    if (!s_rt.valid || s_rt.stage != mm6x_mm5_stage(k)) return;
    if (!c) { s_rt.valid = 0; return; }                   /* NULL: the room's own colours back next frame */
    if (row < 0 || row > 3) return;
    s_rt.prog[row] = 0;
    for (int i = 0; i < 3; ++i) put_bg(row * 4 + 1 + i, c[i]);
    W(0x46, 1);
}
/* [D] The 16 BG colours and (r1 >= 0) the BG CHR bank R1 as MM5 code writes them ($0620, $EB:
 * Charge's drop into the train, 1B:$8606), kept in our record from then on. 1 = applied. */
int mm6x5_bg_set(int k, const uint8_t c[16], int r1)
{
    if (!s_rt.valid || s_rt.stage != mm6x_mm5_stage(k)) return 0;
    for (int i = 0; i < 16; ++i) put_bg(i, c[i]);
    if (r1 >= 0) s_rt.r1 = (uint8_t)r1;
    W(0x46, 1);
    return 1;
}
/* [W5b] BG CHR banks set by boss code (MM5 writes $EA / $EB and the CHR-anim program $05D0 itself: Wily
 * Machine 5 04:$A021 / $A025 / $A029, the capsule 04:$A32A / $A32E; W5a's Big Pets / Circring Q9 likewise):
 * r0 / r1 < 0 keep the bank, chr_prog < 0 keeps the program (0 = off). The banks become candidates of the
 * stage (put_chr's "CHR-RAM holds ours" test), kept in our record from then on. 1 = applied. */
int mm6x5_bg_chr(int k, int r0, int r1, int chr_prog)
{
    int s = mm6x_mm5_stage(k);
    if (!s_rt.valid || s < 0 || s_rt.stage != s) return 0;
    if (r0 >= 0) { cand(s, 0, (unsigned)r0); s_rt.r0 = (uint8_t)r0; }
    if (r1 >= 0) { cand(s, 1, (unsigned)r1); s_rt.r1 = (uint8_t)r1; }
    if (chr_prog >= 0) {
        if (chr_prog & 0x80) cand_prog(s, (unsigned)chr_prog);
        s_rt.chr_prog = (uint8_t)chr_prog; s_rt.chr_phase = s_rt.chr_tick = 0;
    }
    return 1;
}
/* [W5b] a BG palette-animation program on row `row` (MM5 $05F0 + row: the final scene's $9A on row 3, 1B:$8BE8) */
int mm6x5_bg_anim(int k, int row, int prog)
{
    if (!s_rt.valid || s_rt.stage != mm6x_mm5_stage(k) || row < 0 || row > 3) return 0;
    s_rt.prog[row] = (uint8_t)prog; s_rt.phase[row] = s_rt.tick[row] = 0;
    return 1;
}
static void put_spr(void)
{
    if (R(0x0642)) return;                      /* not over a boss's colours */
    for (int i = 0; i < 3; ++i) { W(0x0379 + i, s_rt.spr[i]); W(0x037D + i, s_rt.spr[3 + i]); }
}
/* bank 0 $8000 (via fixed $F32D): room palette record, then fixed $D07F */
static void room_hook(int s, int room)
{
    unsigned n = *m5(SB(s), 0xA968u + (unsigned)room) & 0x3F;
    if (n) {
        const uint8_t *rec = m5(0x00, 0x809Eu + 8u * (n - 1));
        if (rec[4]) s_rt.r1 = rec[4];
        for (int i = 0; i < 3; ++i) { s_rt.spr[i] = rec[1 + i] & 0x3F; s_rt.spr[3 + i] = rec[5 + i] & 0x3F; }
        put_spr();
        if (rec[0] & 0x80) {
            unsigned set = rec[0] & 0x0F;
            for (int i = 0; i < 16; ++i) put_bg(i, *m5(SB(s), 0xA988u + 20u * set + (unsigned)i));
            for (int r = 0; r < 4; ++r) { s_rt.prog[r] = *m5(SB(s), 0xA998u + 20u * set + (unsigned)r); s_rt.phase[r] = s_rt.tick[r] = 0; }
        }
    }
    if (s == 1 && (room == 9 || room == 10)) {          /* Wave's jet-ski rooms */
        for (int r = 2, p = room == 9 ? 0x8C : 0x8F; r >= 0; --r, --p) { s_rt.prog[r] = (uint8_t)p; s_rt.phase[r] = s_rt.tick[r] = 0; }
    }
    if (s == 6 && room == 4) for (int i = 12; i < 16; ++i) put_bg(i, 0x0F);   /* Napalm: row 3 dark */
    W(0x46, 1);
}
/* 1B:$9916: a list command (code >= $C0) */
static void command(uint8_t code)
{
    unsigned y = code & 0x3F, x = *m5(0x1B, 0x9DB2u + y);
    if (x & 0x80) { s_rt.chr_prog = (uint8_t)x; s_rt.chr_phase = s_rt.chr_tick = 0; return; }
    if (x >= 0x10) { s_rt.r0 = *m5(0x1B, 0x9E56u + x); s_rt.r1 = *m5(0x1B, 0x9E57u + x); s_rt.chr_prog = 0; return; }
    uint8_t a = *m5(0x1B, 0x9DE2u + y);
    if (a & 0x80) { if (x < 4) { s_rt.prog[x] = a; s_rt.phase[x] = s_rt.tick[x] = 0; } return; }
    const uint8_t *rec = m5(0x1B, 0x9E12u + 4u * a);
    for (int i = 0; i < 3; ++i) put_bg((int)(x + 1 + (unsigned)i) & 15, rec[1 + i]);
    s_rt.prog[(x >> 2) & 3] = 0;
    uint8_t e = rec[0];
    if (e & 0x80) put_bg(0, e & 0x3F);
    else if (e) { s_rt.r0 = *m5(0x1B, 0x9E56u + e); s_rt.r1 = *m5(0x1B, 0x9E57u + e); s_rt.chr_prog = 0; }
    W(0x46, 1);
}
/* list commands on screen sc whose x is in [x0, x1] */
static void commands_on(int s, int sc, int x0, int x1)
{
    for (int i = 0; i < 128; ++i) {
        uint8_t esc = *m5(SB(s), 0xAA00u + (unsigned)i);
        if (esc == 0xFF) break;
        uint8_t code = *m5(SB(s), 0xAB80u + (unsigned)i), ex = *m5(SB(s), 0xAA80u + (unsigned)i);
        if (code >= 0xC0 && esc == sc && ex >= x0 && ex <= x1) command(code);
    }
}
/* fixed $DBD1: one step of pal-anim slot r */
static void pal_anim(int r)
{
    unsigned y = fixed(0xDD01u + (s_rt.prog[r] & 0x7F));
    uint8_t t = s_rt.tick[r]++;
    if (t != fixed(0xDD22u + y)) return;
    s_rt.tick[r] = 0;
    uint8_t p = s_rt.phase[r]++;
    if (p == fixed(0xDD21u + y)) s_rt.phase[r] = 0;
    uint8_t id = fixed(0xDD23u + y + s_rt.phase[r]);
    if (!id) { s_rt.prog[r] = 0; return; }
    for (int i = 0; i < 3; ++i) put_bg(r * 4 + 1 + i, fixed(0xDC26u + 3u * id + (unsigned)i));
    W(0x46, 1);
}
/* fixed $DB97: the CHR-anim program */
static void chr_anim(void)
{
    unsigned y = fixed(0xDDB3u + (s_rt.chr_prog & 0x7F));
    uint8_t t = s_rt.chr_tick++;
    if (t != fixed(0xDDBCu + y)) return;
    s_rt.chr_tick = 0;
    uint8_t p = s_rt.chr_phase++;
    if (p == fixed(0xDDBBu + y)) s_rt.chr_phase = 0;
    unsigned reg = fixed(0xDDBDu + y);
    uint8_t bank = fixed(0xDDBEu + y + s_rt.chr_phase);
    if (reg == 0) s_rt.r0 = bank; else if (reg == 1) s_rt.r1 = bank;
}
/* BG CHR into CHR-RAM: only while it holds banks of this stage (R0 and R1 halves) */
static int holds(int s, const uint8_t *ram, int reg)
{
    for (int i = 0; i < s_ncand[s][reg]; ++i)
        if (!memcmp(ram + reg * 0x800, chr1k(s_cand[s][reg][i]), 0x800)) return 1;
    return 0;
}
static void put_chr(int s)
{
    size_t len = 0;
    const uint8_t *ram = cyc_chr_ram(&len);
    if (!ram || len < 0x1000 || !holds(s, ram, 0) || !holds(s, ram, 1)) return;
    for (int reg = 0; reg < 2; ++reg) {
        const uint8_t *want = chr1k((reg ? s_rt.r1 : s_rt.r0) & 0xFE);
        for (int i = 0; i < 0x800; ++i)
            if (ram[reg * 0x800 + i] != want[i]) cyc_mod_chr_poke((uint16_t)(reg * 0x800 + i), want[i]);
    }
}
static int pal_shown(void)
{
    for (int i = 0; i < 16; ++i) if ((R(0x0360 + i) & 0x3F) != s_rt.pal[i]) return 0;
    return 1;
}

static int room_key(int s, int page) { return s_lay[s].section[page]; }
void mm6x5_frame(int k)
{
    int s = mm6x_mm5_stage(k);            /* [S5] 0-15 */
    mm6x4_layer_frame(k);                 /* [F5] the split layer an MM5 AI asked for (mm6_layer4.c) */
    if (s < 0 || s >= NST5 || !s_have[s] || cyc_mod_isolated() || R(0x51) != 0) return;
    /* in play: a scroll object, or the player (MM6 types 3 / 4); not on the weapon-get screen */
    if ((R(0x03A0 + 0x16) != 0x80 && R(0x03A0) != 0x03 && R(0x03A0) != 0x04) || R(0x0698)) { s_rt.valid = 0; return; }
    int page = page_now(s);
    if (page < 0) return;
    const M4Layout *L = &s_lay[s];
    int room = room_key(s, page);
    int cam = (uint8_t)L->screen[page] * 256 + R(0x56);
    /* (re)start: MM6 loaded the stage palette over ours */
    if (!s_rt.valid || s_rt.stage != s || !pal_shown()) {
        memset(&s_rt, 0, sizeof s_rt);
        s_rt.stage = (uint8_t)s; s_rt.valid = 1;
        /* the checkpoint's restart record, else the stage start; then the rooms
         * and list commands from there up to this page, as on the way */
        int from = 0;
        const uint8_t *rec = NULL;
        for (int cp = 1; cp >= 0 && !rec; --cp)
            if (L->cp_start[cp] > 0 && R(0x0684) == L->cp_start[cp] && page >= L->cp_start[cp]) {
                rec = cp_record(*m5(0x17, 0x916Bu + 6u * (unsigned)s + 3u * (unsigned)cp));
                if (rec) from = L->cp_start[cp];
            }
        if (rec) {
            s_rt.r0 = rec[0]; s_rt.r1 = rec[1]; s_rt.chr_prog = rec[3];
            for (int i = 0; i < 16; ++i) s_rt.pal[i] = rec[4 + i] & 0x3F;
            for (int r = 0; r < 4; ++r) s_rt.prog[r] = rec[20 + r];
        } else {
            s_rt.r0 = *m5(SB(s), 0xA980); s_rt.r1 = *m5(SB(s), 0xA981);
            for (int i = 0; i < 16; ++i) s_rt.pal[i] = *m5(SB(s), 0xA988u + (unsigned)i) & 0x3F;
            for (int r = 0; r < 4; ++r) s_rt.prog[r] = *m5(SB(s), 0xA998u + (unsigned)r);
        }
        for (int i = 0; i < 16; ++i) W(0x0360 + i, s_rt.pal[i]);
        /* sprite rows 2-3: fixed $D4B2 until a record sets them */
        for (int i = 0; i < 3; ++i) { s_rt.spr[i] = fixed(0xD4B2u + 9u + (unsigned)i) & 0x3F; s_rt.spr[3 + i] = fixed(0xD4B2u + 13u + (unsigned)i) & 0x3F; }
        room_hook(s, room_key(s, from));
        for (int p = from; p <= page; ++p) {
            if (p > from && room_key(s, p) != room_key(s, p - 1)) room_hook(s, room_key(s, p));
            if (p < page) commands_on(s, (uint8_t)L->screen[p], 0, 255);
        }
        commands_on(s, (uint8_t)L->screen[page], 0, R(0x56) + 255 > 255 ? 255 : R(0x56) + 255);
        s_rt.room = (uint8_t)room;
        s_rt.cam_lo = (uint8_t)cam; s_rt.cam_hi = (uint8_t)(cam >> 8);
        W(0x46, 1);
    }
    if (room != s_rt.room) { room_hook(s, room); s_rt.room = (uint8_t)room; }
    /* list commands: the right edge of the camera window passed them (forward) */
    int old = s_rt.cam_lo | s_rt.cam_hi << 8;
    if (cam != old) {
        int e0 = old + 255, e1 = cam + 255;
        if (e1 - e0 > 256) {
            commands_on(s, cam >> 8, 0, (cam & 255) + 255 > 255 ? 255 : (cam & 255) + 255);   /* a jump (warp, room change) */
            if ((cam & 255) && (cam >> 8) + 1 < NSCR && s_page_of[s][(cam >> 8) + 1] >= 0) commands_on(s, (cam >> 8) + 1, 0, cam & 255);
        } else if (e1 > e0) {
            int sc0 = e0 >> 8, sc1 = e1 >> 8;
            for (int sc = sc0; sc <= sc1; ++sc) {
                int lo = sc == sc0 ? (e0 & 255) + 1 : 0, hi = sc == sc1 ? (e1 & 255) : 255;
                if (lo <= hi && sc < NSCR && s_page_of[s][sc] >= 0) commands_on(s, sc, lo, hi);
            }
        }
        s_rt.cam_lo = (uint8_t)cam; s_rt.cam_hi = (uint8_t)(cam >> 8);
    }
    for (int r = 3; r >= 0; --r) if (s_rt.prog[r] & 0x80) pal_anim(r);
    if (s_rt.chr_prog & 0x80) chr_anim();
    if (s == 0) {                                         /* Gravity: fixed $DEF9 */
        int y = fixed(0xDF53u + (unsigned)room) ? (R(0x56) >> 1) & 3 : (R(0xF3) >> 3) & 3;
        s_rt.r0 = fixed(0xDF4Fu + (unsigned)y);
    }
    put_chr(s);
    /* the backdrop: MM6 uploads sprite colour 0 ($0370 -> $3F10, the mirror of
     * $3F00) after the BG's, so it follows BG colour 0 (MM5: $0610 = $0620) */
    if (R(0x0370) != s_rt.pal[0]) { W(0x0370, s_rt.pal[0]); W(0x46, 1); }
    /* checkpoints: MM6 restarts at $0684 (0 = the stage start) */
    for (int cp = 0; cp < 2; ++cp)
        if (L->cp_start[cp] > 0 && page == L->cp_start[cp]) {
            int now = R(0x0684) == L->cp_start[1] && L->cp_start[1] > 0 ? 2 : R(0x0684) == L->cp_start[0] ? 1 : 0;
            if (now < cp + 1) { W(0x0684, L->cp_start[cp]); W(0x0685, 0); W(0x0686, 0); }
        }
    /* foreground cells (collision $6) under the player's box (MM5 probes $18 / $19) */
    int px = R(0x046F) << 8 | R(0x0486), py = R(0x04CB), fg = 0;
    if (R(0x03A0) && px >> 8 < L->pages)
        for (int dy = -12; dy <= 12 && !fg; dy += 12)
            for (int dx = -6; dx <= 6 && !fg; dx += 12) {
                int x = px + dx, y = py + dy;
                if (x >= 0 && y >= 0 && y < 240) fg = mm6x5_cell(s, x >> 8, (x & 255) >> 4, y >> 4, NULL, NULL) == 6;
            }
    s_rt.behind = (uint8_t)fg;
}

/* The object pass ended (3F:E27A / E283, from mm6_crossover4.c's hook): while
 * the player overlaps a foreground cell, his sprites (those around his
 * position, from the pass's first index $06F1) go behind the BG. */
void mm6x5_sprites(void)
{
    int k = mm6_crossover_current();
    if (mm6x_mm5_stage(k) < 0 || !s_rt.valid || !s_rt.behind || s_rt.stage != mm6x_mm5_stage(k) || cyc_mod_isolated() || R(0x51) != 0) return;
    int cx = (R(0x046F) << 8 | R(0x0486)) - (R(0x57) << 8 | R(0x56)), cy = R(0x04CB);
    for (int i = R(0x06F1) & 0xFC; i < 256; i += 4) {
        int y = R(0x0200 + i) + 1, x = R(0x0203 + i);
        if (y >= 240) continue;
        if (x + 4 >= cx - 16 && x + 4 <= cx + 16 && y + 4 >= cy - 20 && y + 4 <= cy + 20) W(0x0202 + i, R(0x0202 + i) | 0x20);
    }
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
void mm6x5_register(void)
{
    nes_mod_register_savestate_hook("mm6.crossover5", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.crossover5", ss_valid);
}
