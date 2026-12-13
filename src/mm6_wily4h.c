/* [H4] Mega Man 4's Wily 3 pads, hub and refights (see mm6_wily4h.h).
 *
 * Wily 3 (MM4 stage $0E) is converted with S4's hand-written page plan (mm6_crossover4.c): pages 0-5
 * screens 0-5, 6-7 the shaft (screens 6-7), 8 screen 8, 9 the hub, 10 / 11 / 12-13 the arenas
 * (screens $0A / $0D / $0E-$0F), 14 the Wily Machine room ($0B). MM4 moves between them by pad only
 * (MM4_ENDGAME_STAGES.md 2.6, all tables read from the ROM):
 *   - pads (type $B3 sub $73, 35:$A797): the list's (screen 5) and the hub's eight at 35:$A7E7 (Y, X
 *     pairs; pad 8 = the exit at ($80, $44), standing once the mask is $FF). A grounded player
 *     (MM4 player state 0; MM6 $94 <= 2) within the pad's shape $1C (|dx| < $F9F4[$1C], |dy| <
 *     $F9B4[$1C]) is snapped to it and warps (player state $0F, 3C: L_8A70): destination by MM4
 *     section from 3C:$8B8D (screen) / $8BA3 (section) / $8BB9 / $8BC7 (x, y); section 9 with pad 8
 *     uses entry 11 (the machine room); screen $0A remaps to entry $0E + pad (the pad's arena: $0A,
 *     $0D or $0E); arriving at the hub puts him at the pad he left (3C:$8BD5 / $8BDD by pad).
 *     Here (as mm6_wily3h.c): MM6's teleport out in place, then CD84 (mm6_wily4h_result) reloads
 *     Wily 3 at the page (MM6's death exit $F0 = 2, no life lost), HP kept, and he lands there
 *     without READY;
 *   - an arena's Robot Master is pad -> boss 35:$A8D4, played by his own AI (mm6_boss4_*.c) as a
 *     guest: the enemy module runs his stage's kinds with its boss room's sprite CHR and colours
 *     (MM4 swaps in the same bank-$29 entry, $E67A[pad], on the arena screen), his terrain is the
 *     arena's; MM6's intro object $93 drops him at the $B8 shell's x ($D8) once Mega Man has landed,
 *     MM4's boss music $11 from the landing (MM4 queues it as he lands);
 *   - the win (type $77, 35:$AFD4, fortress branch): no victory or weapon; the large health (MM6's
 *     item $39 for MM4's $C6 sub $1A) where he died, the mask bit (MM4: $AC |= $FCBF[pad]), and the
 *     return pad at ($20, $B4); it warps back to the hub at the pad he took (now gone);
 *   - all eight (mask $FF): the hub draws the exit alcove (3C:$8BE5 nametable packets), the four
 *     bridge cells (fixed $D696) are solid (switch group 6, mm6_wily4h_bridge_cell) and the exit
 *     pad stands; it leads to the machine room (W4b's Wily Machine 4);
 *   - MM4 draws the player behind the BG inside the pad alcoves (3C: L_8B38, 11 points $8C28 /
 *     $8C33 / $8C3E, the 11th only with the mask $FF): his sprites' priority bit, at the end of the
 *     object pass (mm6_wily4h_sprites);
 *   - a death restarts at the hub (MM4's checkpoint 1, screen 9); the mask is kept (MM4 too: only
 *     a game over or the stage clear clears $AC; here the clear does, the game over does not).
 * The pads' lights (sub $73: one sprite 34 px above the pad, tile $7D pal 1 / $6F pal 2, 9 frames
 * each) are drawn here at the end of the object pass, tiles copied from the MM4 PRG into sprite
 * tiles $FE / $FF. The list's $B3 / $B8 objects are deleted by their AI (mm6_wily4h_ai).
 * QA: MM6_WILY4_REFIGHT_HP=n sets each refight boss's hp when it appears; MM6_WILY4_TRACE=1. */
#include "mm6_wily4h.h"
#include "mm6_set4.h"
#include "mm6_wily4.h"
#include "mm6_crossover.h"
#include "mm6_crossover4.h"
#include "mm6_enemies.h"
#include "mm6_enemies_ai.h"
#include "mm6_music.h"
#include "cyc_mod.h"
#include "cyc_core.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#undef R
#undef W
#define R(a) cyc_mod_peek((uint16_t)(a))
#define W_(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define W3 (MM6X_WILY4_FIRST + 2)
#define S4 14                /* MM4 stage $0E */
#define HUB 9                /* MM4 screen of the hub */
#define NONE 0xFF
#define LIGHT0 0xFE          /* sprite tiles the pad lights use (MM4 tiles $7D / $6F) */
#define LIGHT1 0xFF
enum { AR_NONE, AR_PLACE, AR_FIGHT, AR_WON, AR_LEAVE };

static struct {
    uint8_t version;
    uint8_t tpage, tx, ty, tsect, trm;   /* the warp running: destination page, x, y, MM4 section, arena boss */
    uint8_t pad;           /* MM4's $AB: the hub pad taken (0-7, 8 the exit) */
    uint8_t rm;            /* the arena's Robot Master 0-7 (NONE) */
    uint8_t arena;         /* AR_* */
    uint8_t apage, asect;  /* the arena's page and MM4 section */
    uint8_t page;          /* the page a warp reloads (NONE: a normal load) */
    uint8_t land, lx, ly;  /* this reload lands him at (lx, ly + 9) without READY */
    uint8_t hp;            /* bit 7: HP to set after the reload */
    uint8_t beam;          /* a teleport out runs */
    uint8_t intro, body;   /* the arena's intro object made; its boss has been out */
    uint8_t bpage, bx, by; /* the boss's last place */
    uint8_t live;          /* Wily 3 loaded and playing */
    uint16_t tick;         /* light anim counter */
    uint8_t warped;        /* this load came by a pad (its palette: the section's set, as L_CEE1) */
    uint8_t wait;          /* AR_WON: frames until the return pad takes him (MM4: $77 the frame after
                            * the kill, $B3 the next, transit the next) */
} S;
#define SS_VERSION 2
static int s_on;
static int cur(void) { return mm6_crossover_current(); }
static int trace(void) { static int t = -1; if (t < 0) t = getenv("MM6_WILY4_TRACE") != NULL; return t; }
static unsigned long s_fno;   /* trace only: frames seen (not game state) */

/* ---- MM4 tables ------------------------------------------------------------------ */
static int at(unsigned bank, unsigned a)
{
    const uint8_t *m = mm6_crossover_mm4();
    return m ? m[bank * 0x2000u + (a & 0x1FFFu)] : 0;
}
static int fixed(unsigned a) { return at(a >= 0xE000 ? 0x3Fu : 0x3Eu, a); }
static const M4Layout *lay(void) { return mm6x4_layout(S4); }
static int screen_of(int page) { const M4Layout *L = lay(); return L && page >= 0 && page < L->pages ? L->screen[page] : -1; }
static int page_of(int screen) { const M4Layout *L = lay(); return L && screen >= 0 && screen < 64 ? L->page_of[screen] : -1; }
static int section_of(int page) { const M4Layout *L = lay(); return L && page >= 0 && page < L->pages ? L->section[page] : -1; }
static int pad_x(int i) { return at(0x35, 0xA7E8u + 2u * (unsigned)i); }
static int pad_y(int i) { return at(0x35, 0xA7E7u + 2u * (unsigned)i); }
static int pad_boss(int i) { return at(0x35, 0xA8D4u + (unsigned)i); }
static int arena_screen(int sc) { return sc == 0x0A || sc == 0x0D || sc == 0x0E; }
static uint8_t mask(void) { return mm6_wily4_refights(); }

/* ---- pads on a page ----------------------------------------------------------------- */
typedef struct { int x, y, ab; } Pad;     /* ab: hub pad index, -1 another pad */
#define RET_X 0x20                        /* type $77's return pad (35:$AFD4 immediates) */
#define RET_Y 0xB4
static int pads(int page, Pad *out)
{
    int n = 0, sc = screen_of(page);
    if (sc < 0) return 0;
    if (sc == HUB) {
        for (int i = 0; i < 8; ++i)
            if (!(mask() >> i & 1)) { out[n].x = pad_x(i); out[n].y = pad_y(i); out[n].ab = i; ++n; }
        if (mask() == 0xFF) { out[n].x = pad_x(8); out[n].y = pad_y(8); out[n].ab = 8; ++n; }
        return n;
    }
    if (arena_screen(sc)) {
        if (S.arena == AR_WON && page == S.apage && !S.wait) { out[0].x = RET_X; out[0].y = RET_Y; out[0].ab = -1; return 1; }
        return 0;
    }
    for (unsigned i = 0; i < 128 && n < 4; ++i) {          /* the list's pads (bank $2E: $B100 screen ..) */
        int s = at(0x2E, 0xB100 + i);
        if (s == 0xFF) break;
        int code = at(0x2E, 0xB280 + i);
        if (s != sc || code >= 0xC0 || at(0x38, 0x820F + (unsigned)code) != 0xB3) continue;
        out[n].x = at(0x2E, 0xB180 + i); out[n].y = at(0x2E, 0xB200 + i); out[n].ab = -1; ++n;
    }
    return n;
}
/* 3C: L_8A70's destination from MM4 section `sect` with pad index ab */
static int target(int sect, int ab, int *page, int *x, int *y, int *nsect, int *boss)
{
    unsigned e = (unsigned)sect;
    if (sect == HUB && ab == 8) e = 11;
    *x = at(0x3C, 0x8BB9 + e); *y = at(0x3C, 0x8BC7 + e);
    int scr = at(0x3C, 0x8B8D + e);
    if (scr == 0x0A) { e = (unsigned)ab + 0x0E; scr = at(0x3C, 0x8B8D + e); }
    *nsect = at(0x3C, 0x8BA3 + e);
    *boss = arena_screen(scr) && ab >= 0 && ab < 8 ? pad_boss(ab) : NONE;
    if (scr == HUB && ab >= 0 && ab < 8) { *x = at(0x3C, 0x8BD5u + (unsigned)ab); *y = at(0x3C, 0x8BDDu + (unsigned)ab); }   /* L_8AF7 */
    *page = page_of(scr);
    return *page >= 0;
}

/* ---- queries ------------------------------------------------------------------------ */
static int arena_live(void)
{
    return s_on && cur() == W3 && S.rm < 8 && R(0x51) == 0 && (S.arena == AR_FIGHT || S.arena == AR_WON);
}
int mm6_wily4h_guest(void) { return arena_live() && mm6_crossover_stage_ready(16 + S.rm) ? 16 + S.rm : -1; }
int mm6_wily4h_guest_page(void) { int g = mm6_wily4h_guest(); return g < 0 ? -1 : mm6_crossover_pages(g) - 1; }
void mm6_wily4h_leave(void) { memset(&S, 0, sizeof S); S.rm = S.page = S.tpage = S.pad = NONE; }

/* MM4's section of a page from the hub on (3C:$8B8D / $8BA3: the warp destinations), -1 otherwise */
int mm6_wily4h_section(int page)
{
    int sc = screen_of(page);
    if (sc < HUB) return -1;
    for (unsigned e = 0; e < 22; ++e) if (at(0x3C, 0x8B8D + e) == sc) return at(0x3C, 0x8BA3 + e);
    return -1;
}
int mm6_wily4h_warped(void) { return s_on && S.warped && cur() == W3; }

int mm6_wily4h_bridge_cell(int page, int x16, int y16)
{
    if (screen_of(page) != HUB) return 0;
    for (unsigned i = 0; i < 4; ++i) {
        int pos = fixed(0xD696 + 2 * i), sub = fixed(0xD697 + 2 * i);
        if (x16 == (pos & 7) * 2 + (sub & 1) && y16 == (pos >> 3) * 2 + (sub >> 1 & 1)) return 1;
    }
    return 0;
}

/* the standing y (floor top - 12, MM4's as MM6's) on the first floor at or below y under x of page */
static int floor_below(int page, int x, int y)
{
    int wx = page * 256 + x;
    for (y = y < 0x10 ? 0x10 : y; y < 0xF0; y += 16) {
        int t = mm6_crossover_mm2_tile(W3, wx, y + 12);
        if (t == 1 || t == 5) return ((y + 12) & ~15) - 12;
    }
    return 0xB4;
}
static int page_live(int page)
{
    if (!s_on || !S.live || cur() != W3 || R(0x51) != 0 || R(0xF0) != 0 || R(0xFB) == 0 || S.beam) return 0;
    return R(0x046F) == page && R(0x57) == page && R(0x56) == 0;
}
static int player_free(void)
{
    int hp = R(0x03E5);
    return R(0x03A0) == 0x04 && R(0x0441) == 0x38 && R(0x04B4) == 0 && hp && !(hp & 0x80);
}
static int grounded(void) { return R(0x94) <= 2 && R(0x05C8) == 0 && R(0x05B1) == 0; }
/* entity_same_screen with the pad's shape ($74's shape $1C: fixed $F9F4 / $F9B4) */
static int pad_touch(int px, int py)
{
    int sh = at(0x38, 0x829F + 0x74) & 0x3F;
    int dx = abs(R(0x0486) - px), dy = abs(R(0x04CB) - py);
    return dx < fixed(0xF9F4u + (unsigned)sh) && dy < fixed(0xF9B4u + (unsigned)sh);
}

/* ---- teleports ------------------------------------------------------------------------ */
static void beam_out(int page, int x, int y, int sect, int boss)
{
    S.tpage = (uint8_t)page; S.tx = (uint8_t)x; S.ty = (uint8_t)y; S.tsect = (uint8_t)sect; S.trm = (uint8_t)boss;
    S.beam = 1;
    S.hp = (uint8_t)(0x80 | R(0x03E5));
    W_(0x060D, 0); W_(0x0624, 0);
    W_(0x05DF, 0); W_(0x05F6, 0); W_(0x05B1, 0); W_(0x05C8, 0);
    W_(0x0413, 0x92); W_(0x042A, 0x3A);                               /* MM6's teleport out (38:923A) */
    if (trace()) fprintf(stderr, "[wily4h %lu] ", s_fno), fprintf(stderr, "pad at %02X:%02X,%02X: page %d (%02X,%02X) sect %d boss %d\n",
                         R(0x046F), R(0x0486), R(0x04CB), page, x, y, sect, boss == NONE ? -1 : boss);
}
int mm6_wily4h_result(void)
{
    if (!s_on || cur() != W3 || R(0x51) != 0) return 0;
    int f = R(0xF0), page = S.tpage;
    S.live = 0; S.beam = 0; S.tpage = NONE; S.page = NONE; S.land = 0;
    if (f != 1 || page == NONE) {                                    /* a death, game over, the clear */
        S.arena = AR_NONE; S.rm = NONE; S.hp = 0;
        if (f == 1) { mm6_wily4_set_refights(0); if (trace()) fprintf(stderr, "[wily4h %lu] ", s_fno), fprintf(stderr, "Wily 3 clear: mask cleared\n"); }   /* GL: L_C846 */
        return 0;
    }
    S.rm = S.trm < 8 ? S.trm : NONE;
    S.arena = S.trm < 8 ? AR_PLACE : AR_NONE;
    S.apage = (uint8_t)page; S.asect = S.tsect;
    S.intro = 0; S.body = 0;
    S.land = 1; S.lx = S.tx; S.ly = (uint8_t)(floor_below(page, S.tx, S.ty) - 9);
    S.page = (uint8_t)page; S.warped = 1;
    mm6_crossover_choose(W3);
    W_(0x0684, page); W_(0x0685, 0); W_(0x0686, 0);
    W_(0xF0, 2);
    if (trace()) fprintf(stderr, "[wily4h %lu] ", s_fno), fprintf(stderr, "warp: page %d at %02X (mask %02X)\n", page, S.tx, mask());
    return 1;
}
void mm6_wily4h_new_stage(int k)
{
    if (!s_on || k != W3) return;
    mm6_wily4h_leave();
}
void mm6_wily4h_loaded(void)
{
    if (!s_on) return;
    S.live = cur() == W3;
    S.beam = 0; S.tick = 0;
    if (!S.live) { S.arena = AR_NONE; S.rm = NONE; S.page = NONE; S.land = 0; S.hp = 0; return; }
    if (S.hp & 0x80) W_(0x03E5, S.hp & 0x7F);
    S.hp = 0;
    if (S.page == NONE) { S.arena = AR_NONE; S.rm = NONE; S.land = 0; S.warped = 0; }   /* a death's restart */
    else W_(0x0684, S.page >= page_of(HUB) ? page_of(HUB) : 0);       /* a death after a warp: MM4's checkpoint */
    if (trace()) fprintf(stderr, "[wily4h %lu] ", s_fno), fprintf(stderr, "loaded page %d arena %d rm %d mask %02X\n", S.page == NONE ? -1 : S.page, S.arena, S.rm == NONE ? -1 : S.rm, mask());
    S.page = NONE;
}

/* ---- the arena ------------------------------------------------------------------------- */
static uint8_t s_ram[0x800];
static void ram_take(void) { for (int i = 0; i < 0x800; ++i) s_ram[i] = cyc_mod_peek((uint16_t)i); }
static void ram_put(void) { for (int i = 0; i < 0x800; ++i) if (cyc_mod_peek((uint16_t)i) != s_ram[i]) cyc_mod_poke((uint16_t)i, s_ram[i]); }
static int s_guest = -1;
static void body_type(void)
{
    int g = mm6_wily4h_guest();
    if (g == s_guest) return;
    if (g < 0 && cur() != W3) { s_guest = g; return; }
    mm6_crossover_guest_boss(g);
    /* the $C0-$CF enemy bank aliases: the Robot Master's set (MM4) in his arena, the castle's after
     * (MM6X_SET_MM4X and the MM4 stages share them; MM2 / MM3 guests have fixed aliases) */
    mm6_enemies_choose(g >= 0 ? g : W3);
    s_guest = g;
}
/* MM6's intro object $93 in slot 8 (3F:FA70), made in an isolated call (as mm6_wily3h.c) */
static void make_intro(void)
{
    CycModRegs r;
    cyc_mod_regs(&r);
    S.intro = 1;
    for (int i = 0; i < 0x20; ++i) W_(0x0380 + i, R(0x0360 + i));
    int ok = cyc_mod_isolate_begin();
    if (ok) {
        ok = cyc_mod_call(0xFA70, &r);
        if (ok) ram_take();
        cyc_mod_isolate_end();
    }
    if (ok) { ram_put(); mm6_enemies_boss_intro(); }
    if (ok && (ok = cyc_mod_isolate_begin())) {
        CycModRegs q = r;
        q.x = 8; q.y = cyc_mod_peek((uint16_t)(0xF1FC + R(0x063D)));
        ok = cyc_mod_call(0xE522, &q);
        q = r; q.a = cyc_mod_peek((uint16_t)(0xF214 + R(0x063D)));
        ok = ok && cyc_mod_call(0xC9EF, &q);
        if (ok) ram_take();
        cyc_mod_isolate_end();
        if (ok) ram_put();
    }
    if (!ok) fprintf(stderr, "[wily4h %lu] ", s_fno), fprintf(stderr, "the arena's intro object failed\n");
    else if (trace()) fprintf(stderr, "[wily4h %lu] ", s_fno), fprintf(stderr, "refight %d: intro\n", S.rm);
}
/* MM6's large life item $39 where the boss was (as mm6_wily3h.c) */
static void drop_health(void)
{
    size_t n = 0;
    const uint8_t *img = cyc_mod_prg_data_rw(&n);
    const unsigned t = 0x39;
    if (!img || n < 0x74600u) return;
    int s = -1;
    for (int i = 0x15; i >= 1 && s < 0; --i) if (!R(0x03A0 + i)) s = i;
    if (s < 0) return;
    W_(0x03A0 + s, t);
    W_(0x042A + s, img[0x742C9 + t]); W_(0x0413 + s, img[0x743C9 + t]); W_(0x0441 + s, img[0x744C9 + t]);
    W_(0x0458 + s, img[0x745C9 + (t >> 4)]);
    W_(0x03B7 + s, 1); W_(0x03FC + s, 0xFF); W_(0x03E5 + s, 0xFF);
    static const uint16_t clr[] = {0x05DF, 0x05F6, 0x060D, 0x0624, 0x0583, 0x056C, 0x04B4, 0x05B1, 0x05C8, 0x049D, 0x04E2};
    for (unsigned c = 0; c < sizeof clr / sizeof clr[0]; ++c) W_(clr[c] + s, 0);
    W_(0x046F + s, S.bpage); W_(0x0486 + s, S.bx); W_(0x04CB + s, S.by);
}
static void won(void)
{
    S.arena = AR_WON; S.wait = 2;
    if (S.pad < 8) mm6_wily4_set_refights((uint8_t)(mask() | 1u << S.pad));   /* $AC |= $FCBF[$AB] */
    drop_health();
    fprintf(stderr, "[wily4h %lu] ", s_fno), fprintf(stderr, "refight %d (pad %d) won: mask %02X\n", S.rm, S.pad, mask());
}
/* MM6's intro object flashes the backdrop white with sound $61 while the boss drops (31:98CF /
 * 98D7); MM4's shell does neither (host policy, as mm6_wily3h.c) */
static int s_quiet;
static void intro_quiet(int on)
{
    static const uint32_t off[2] = {0x31u * 0x2000u + 0x18D1u, 0x31u * 0x2000u + 0x18D8u};
    static const uint8_t stock[2] = {0x30, 0x61}, quiet[2] = {0x0F, 0xFF};
    if (on == s_quiet) return;
    for (int i = 0; i < 2; ++i) {
        cyc_mod_remove_prg_read_override(off[i]);
        if (on) cyc_mod_set_prg_read_override(off[i], stock[i], quiet[i]);
    }
    s_quiet = on;
}
/* the $B8 shell's x on the arena's screen (the list) */
static int shell_x(int sc)
{
    for (unsigned i = 0; i < 128; ++i) {
        int s = at(0x2E, 0xB100 + i);
        if (s == 0xFF) break;
        int code = at(0x2E, 0xB280 + i);
        if (s == sc && code < 0xC0 && at(0x38, 0x820F + (unsigned)code) == 0xB8) return at(0x2E, 0xB180 + i);
    }
    return 0xD8;
}
static void arena_frame(int page)
{
    if (page != S.apage || R(0xF0) != 0) return;
    if (S.arena == AR_PLACE && player_free() && grounded() && !S.land) {
        S.arena = AR_FIGHT;
        body_type();
        make_intro();
    }
    if (S.arena == AR_FIGHT) {
        int t8 = R(0x03A8);
        if (t8 == 0x93) W_(0x0486 + 8, shell_x(screen_of(page)));
        if (t8 && t8 != 0x93) {
            if (!S.body) {
                const char *e = getenv("MM6_WILY4_REFIGHT_HP");
                if (e) W_(0x03E5 + 8, atoi(e));
                if (trace()) fprintf(stderr, "[wily4h %lu] ", s_fno), fprintf(stderr, "refight %d: fight\n", S.rm);
            }
            S.body = 1; S.bpage = R(0x046F + 8); S.bx = R(0x0486 + 8); S.by = R(0x04CB + 8);
        } else if (!t8 && S.body) won();
    }
}

/* ---- the hub's exit: alcove and bridge ------------------------------------------------------ */
static void hub_exit(int page)
{
    if (!mm6x_group_on(W3, 6)) mm6_crossover_switch_group(W3, 6);
    int dp = page - R(0x57);
    if (dp < 0 || dp > 1) return;
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800) return;
    size_t nt = (size_t)((R(0xFA) + dp) & 1) * 0x400u;
    for (unsigned p = 0x8BE5; p < 0x8BE5 + 0x43;) {               /* 3C:$8BE5: [hi, lo, n - 1, n bytes] .. $FF */
        int hi = at(0x3C, p);
        if (hi >= 0x80 || hi < 0x20) break;
        unsigned a = ((unsigned)hi << 8 | (unsigned)at(0x3C, p + 1)) & 0x3FF, n = (unsigned)at(0x3C, p + 2) + 1;
        for (unsigned i = 0; i < n; ++i) {
            uint8_t v = (uint8_t)at(0x3C, p + 3 + i);
            if (a + i < 0x400 && ci[nt + a + i] != v) cyc_mod_ciram_upload(nt + a + i, &v, 1);
        }
        p += 3 + n;
    }
}

/* ---- the lights and the behind-BG zones (the object pass ended, 3F:E27A) ------------------- */
static void oam(int x, int y, int tile, int attr)
{
    int i = R(0x8C);
    if (i >= 0xFC || i < 4 || x < 0 || x > 0xFF || y < 0 || y >= 0xEF) return;
    W_(0x0200 + i, y); W_(0x0201 + i, tile); W_(0x0202 + i, attr); W_(0x0203 + i, x);
    W_(0x8C, i + 4);
}
/* $B3 sub $73's two records (MM4 renderer: anim bank $DFFA[$B3], descriptor $BE00 / $BF00, alt
 * records $B900 / $BB00, positions $BC00 / $BD00) */
static int light(int st, int *dx, int *dy, int *tile, int *attr)
{
    unsigned bank = (unsigned)fixed(0xDFFA + 0xB3);
    #define RD(a) at((a) >= 0xA000 ? bank : bank - 1u, (a))
    unsigned p = RD(0xBE00 + 0x73) | RD(0xBF00 + 0x73) << 8;
    if (p < 0x8000 || p >= 0xC000) return 0;
    unsigned b0 = RD(p), alt = b0 & 0x80;
    if ((unsigned)st > (b0 & 0x7F)) return 0;
    unsigned fid = RD(p + 2 + (unsigned)st);
    if (!fid) return 0;
    unsigned q = RD((alt ? 0xB900u : 0xB800u) + fid) | RD((alt ? 0xBB00u : 0xBA00u) + fid) << 8;
    unsigned pos = RD(q + 1), pp = RD(0xBC00u + pos) | RD(0xBD00u + pos) << 8;
    *tile = (int)RD(q + 2); *attr = (int)(RD(q + 3) & 0xC3);
    *dy = (int8_t)RD(pp); *dx = (int8_t)RD(pp + 1);
    #undef RD
    return 1;
}
static void light_tiles(void)
{
    uint32_t offs[256];
    uint8_t pal[8];
    int sect = section_of(R(0x57));
    if (sect < 0 || !mm6x4_sprite_chr(S4, sect, offs, pal)) return;
    const uint8_t *m = mm6_crossover_mm4();
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    for (int st = 0; st < 2; ++st) {
        int dx, dy, t, a;
        if (!light(st, &dx, &dy, &t, &a) || !offs[t]) continue;
        int id = st ? LIGHT1 : LIGHT0;
        if (chr && len >= 0x2000 && !memcmp(chr + 0x1000 + id * 16, m + offs[t], 16)) continue;
        for (int i = 0; i < 16; ++i) cyc_mod_chr_poke((uint16_t)(0x1000 + id * 16 + i), m[offs[t] + (unsigned)i]);
    }
}
void mm6_wily4h_sprites(void)
{
    if (!s_on || cyc_mod_isolated() || cur() != W3 || !S.live || R(0x51) != 0 || R(0xF0) != 0) return;
    int page = R(0x57);
    if (R(0x56) != 0) return;
    int first = R(0x06F1) & 0xFC, sc = screen_of(page);
    /* L_8B38: behind the BG near a zone point */
    int behind = 0;
    if (R(0x046F) == page && R(0x03A0)) {
        for (unsigned i = 0; i < 11 && !behind; ++i) {
            if (i == 10 && mask() != 0xFF) break;
            if (at(0x3C, 0x8C28 + i) != sc) continue;
            behind = abs(R(0x0486) - at(0x3C, 0x8C33 + i)) < 0x18 && abs(R(0x04CB) - at(0x3C, 0x8C3E + i)) < 0x10;
        }
    }
    if (behind) {
        int cx = R(0x0486), cy = R(0x04CB);
        for (int i = first; i < R(0x8C) && i < 256; i += 4) {
            int y = R(0x0200 + i) + 1, x = R(0x0203 + i);
            if (x + 4 >= cx - 16 && x + 4 <= cx + 16 && y + 4 >= cy - 24 && y + 4 <= cy + 20) W_(0x0202 + i, R(0x0202 + i) | 0x20);
        }
    }
    if (S.beam) return;
    Pad p[10];
    int n = pads(page, p), st = (S.tick / 9) & 1, dx, dy, t, a;
    if (!n || !light(st, &dx, &dy, &t, &a)) return;
    for (int i = 0; i < n; ++i) oam(p[i].x + dx, p[i].y + dy, st ? LIGHT1 : LIGHT0, a);
}

/* ---- the list's $B3 / $B8 objects: drawn / run here instead ------------------------------ */
static void list_obj(Obj *o) { o->fate = 2; }
AiFn mm6_wily4h_ai(uint8_t t);
AiFn mm6_wily4h_ai(uint8_t t) { return t == 0xB3 || t == 0xB8 ? list_obj : NULL; }

void mm6_wily4h_frame(void)
{
    if (!s_on || cyc_mod_isolated()) return;
    ++s_fno;
    mm6_set4_frame();
    body_type();
    intro_quiet(arena_live() && S.arena == AR_FIGHT && !S.body);
    if (cur() != W3 || !S.live || R(0x51) != 0 || R(0xF0) != 0) return;
    S.tick++;
    /* MM6's rise after the teleport out (2 px a frame to y < 8, then $F0 = 1) ends at once */
    if (S.beam && R(0x03A0) == 0x04 && (R(0x0624) & 0x80) && R(0x04CB) >= 8 && R(0x04CB) < 0xF0) W_(0x04CB, 4);
    /* the warp's landing: READY cut to its last frame, the beam moved down to 9 px above his place */
    if (S.land && R(0x03A0) == 0x03) {
        unsigned c = (unsigned)R(0x0413) << 8 | R(0x042A);
        if (R(0x0486) != S.lx) { W_(0x0486, S.lx); W_(0x9F, S.lx); }
        if (c == 0x8DFD && R(0x05B1) > 1) W_(0x05B1, 1);
        else if (c != 0x8DFD && c != 0x8DE2 && R(0x04CB) <= 0x30 && R(0x04CB) < S.ly) {
            W_(0x04CB, S.ly); S.land = 0;
            if (S.arena == AR_PLACE) mm6_music_mm4_scene(0x11);         /* MM4: the boss music as he lands */
        }
    }
    if (S.beam) return;
    int page = R(0x57);
    light_tiles();
    if (screen_of(page) == HUB && mask() == 0xFF) hub_exit(page);
    if (S.arena == AR_WON && S.wait) S.wait--;
    if (S.rm < 8 && S.arena != AR_NONE) arena_frame(page);
    if (!page_live(R(0x046F)) || !player_free() || !grounded() || S.land) return;
    Pad p[10];
    int n = pads(page, p);
    for (int i = 0; i < n; ++i) {
        if (!pad_touch(p[i].x, p[i].y)) continue;
        int sect = p[i].ab < 0 && S.arena == AR_WON && page == S.apage ? S.asect : section_of(page);
        int ab = p[i].ab >= 0 ? p[i].ab : S.pad == NONE ? 0 : S.pad;
        int tp, tx, ty, ns, boss;
        if (!target(sect, ab, &tp, &tx, &ty, &ns, &boss)) continue;
        if (boss != NONE && !mm6_crossover_stage_ready(16 + boss)) continue;
        if (p[i].ab >= 0) S.pad = (uint8_t)p[i].ab;
        if (S.arena == AR_WON) S.arena = AR_LEAVE;
        W_(0x0486, p[i].x); W_(0x04CB, p[i].y);                          /* snapped to the pad */
        beam_out(tp, tx, ty, ns, boss);
        return;
    }
}

/* ---- savestate ------------------------------------------------------------------------------ */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S) return -1;
    S.version = SS_VERSION;
    memcpy(out, &S, sizeof S);
    return (int)sizeof S;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof S && in[0] == SS_VERSION); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    mm6_wily4h_leave();
    if (len) memcpy(&S, in, sizeof S);
    s_guest = -2; intro_quiet(0);
    return 1;
}
void mm6_wily4h_enable(int on)
{
    s_on = on;
    intro_quiet(0);
    if (s_guest != -1) { mm6_crossover_guest_boss(-1); s_guest = -1; }
    mm6_wily4h_leave();
}
void mm6_wily4h_register(void)
{
    nes_mod_register_savestate_hook("mm6.wily4h", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.wily4h", ss_valid);
    mm6_set4_register();
}
