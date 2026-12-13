/* [H3] Mega Man 3's Wily 4 hub and refights, and Break Man's entry (see mm6_wily3h.h).
 *
 * Wily 4 (MM3 stage $0F, MM3_ENDGAME_BOSSES.md 5.4, MM3_ENDGAME_STAGES.md 2.6) is converted whole
 * (mm6_crossover.c): MM6 page p = MM3 screen p, 26 pages. MM3 moves between them by teleporter only:
 *   - pods ($8A, routine $EB, anim $67): the stage list's ($AB00.. of bank $0F) on screens 6 / 7 / 9
 *     (warp_dest = list index - $0F: 0, 1 rejected, 2) and the hub's eight on screen 8
 *     (wily4_teleporter_spawn, bank $09 $8500 x / $8508 y, subtype $12 + i: warp_dest 3 + i), each
 *     standing while bit i of the refight mask ($6E: mm6_wily3_refights, save byte 28) is clear;
 *   - touching one (teleporter_collision 12:1842: check_player_collision with hitbox $0B's ranges,
 *     fixed $FB3B / $FB5B, and |dx| < 2) warps (player_warp_init, fixed $DDAA): screen / x / y from
 *     warp_screen_table $DE5E / $DE72 / $DE86 by warp_dest; dest 0 (screen 7) clears the mask, dest
 *     2 (screen $FF) is the stage clear, 3-10 the arenas (screens $0A-$18, Needle .. Shadow),
 *     $0C-$13 back to the hub at that Robot Master's pod. Here: MM6's teleport out in place (as
 *     mm6_wily2.c's beam_out: its rise cut, $F0 = 1), then CD84 (mm6_wily3h_result) reloads Wily 4
 *     at that page without a life lost ($F0 = 2) and the beam lands him there without READY (MM3's
 *     teleport in after the warp's fade); his HP is kept; dest 2 is left to mm6_wily3.c (the clear);
 *   - an arena's Robot Master is his own (mm6_boss3_*.c) as a guest, as mm6_wily2.c's Wily 5 arena:
 *     the enemy module runs his stage's kinds with its boss room's sprite CHR and colours (stage_now,
 *     page_now), their terrain is the arena's (mm6_crossover_mm2_tile: the Needle arena's floor at
 *     y 208, Hard's ceiling to y 31 are Wily 4's rooms), the stage slot's boss bytes are his
 *     (mm6_crossover_guest_boss); once Mega Man has landed MM6's intro object $93 is made (3F:FA70,
 *     in an isolated call), at his list x (Wily 4's list index $DE9A[dest]), with MM3's music $0C
 *     (init_boss_wait); MM3's 28-frame window is his AI's own (as in his stage);
 *   - the win (boss_death_wily4_handler, bank $1C $8360): no victory or weapon; music off, the large
 *     health (MM6's item $39) at the boss, the mask bit set, and the return pod (spawn_weapon_orb,
 *     fixed $E11A: slot $0E anim $67 at the arrival x / y & $F0, sprite bank $EC = $0C) where he came
 *     in; touching it warps him back to the hub;
 *   - the hub's exit to screen 9 (update_camera ~$E28F: blocked while an enemy slot is active, the
 *     pods) opens once all eight are beaten: until then he stops at x $E8 on the hub page;
 *   - a death in an arena restarts in the hub (checkpoint screen 8, $0684), the mask kept; entering
 *     Wily 4 from the stage select (EXIT STAGE, a saved game) keeps the mask through the dest-0 pod.
 * Pods are drawn as sprites (3F:E1E1, the sprite pass: anim $67's two frames, 9 frames each, tiles
 * read from MM3's CHR into sprite tiles $FE / $FF).
 * Break Man: MM3's wily_gate_entry loads his arena from the select with no scene: the centre cell
 * stores $51 = 0 (mm6_wily3_enter) and MM6's boss intro screen (3C:80C5, far call $03 from 3F:F1A8)
 * is skipped for him (hook "mm6.wily3h.boss-show"). His fight: mm6_enemies3_magnet.c ($53 variant).
 * QA: MM6_WILY3_REFIGHT_HP=n sets each refight boss's hp to n when it appears (a route can win
 * with a few shots); MM6_WILY3_TRACE=1 traces. */
#include "mm6_wily3h.h"
#include "mm6_wily3.h"
#include "mm6_crossover.h"
#include "mm6_enemies.h"
#include "mm6_music.h"
#include "mm6_set3.h"
#include "cyc_mod.h"
#include "cyc_core.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W_(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define WILY4 (MM6X_WILY3_FIRST + 3)
#define HUB 8
#define NONE 0xFF
#define POD_TILE0 0xFE       /* anim $67 state 0's tile ($BD: page $EC = $0C) */
#define POD_TILE1 0xFF       /* state 1's ($6F: page 1) */
#define POD_TICKS 9          /* anim $67: 2 states, 9 frames each */
#define FIX(a) (0x3C000u + ((unsigned)(a) - 0xC000u))
enum { AR_NONE, AR_PLACE, AR_FIGHT, AR_WON, AR_LEAVE };

static struct {
    uint8_t version;
    uint8_t dest;          /* warp_dest of the teleport running (NONE) */
    uint8_t rm;            /* the arena's Robot Master 0-7 (NONE) */
    uint8_t arena;         /* AR_* */
    uint8_t page;          /* the page a warp reloads (NONE: a normal load) */
    uint8_t land, lx, ly;  /* this reload lands him at (lx, ly + 9) without READY */
    uint8_t hp;            /* bit 7: HP to set after the reload */
    uint8_t beam;          /* a teleport out runs */
    uint8_t sel;           /* Wily 4 was entered from the select: dest 0 keeps the mask */
    uint8_t intro, body;   /* the arena's intro object made; its boss has been out */
    uint8_t bpage, bx, by; /* the boss's last place */
    uint8_t live;          /* Wily 4 loaded and playing */
    uint16_t tick;         /* pod anim counter */
} S;
#define SS_VERSION 1
static int s_on;
static int cur(void) { return mm6_crossover_current(); }
static const uint8_t *m3(void) { return mm6_crossover_mm3(); }
static int trace(void) { static int t = -1; if (t < 0) t = getenv("MM6_WILY3_TRACE") != NULL; return t; }

/* ---- MM3 tables (read from the ROM) --------------------------------------------- */
static int warp_screen(int d) { return m3()[FIX(0xDE5E) + (unsigned)d]; }
static int warp_x(int d) { return m3()[FIX(0xDE72) + (unsigned)d]; }
static int warp_y(int d) { return m3()[FIX(0xDE86) + (unsigned)d]; }
static int warp_list(int d) { return m3()[FIX(0xDE9A) + (unsigned)d]; }   /* the arena RM's list index ($9E/$9F) */
static int hub_x(int i) { return m3()[0x09u * 0x2000u + 0x0500u + (unsigned)i]; }   /* bank $09 $8500 */
static int hub_y(int i) { return m3()[0x09u * 0x2000u + 0x0508u + (unsigned)i]; }   /* $8508 */
static int list_at(int field, int i) { return m3()[0x0Fu * 0x2000u + (unsigned)field + (unsigned)i]; }   /* bank $0F $AB00.. */
static int arena_of(int d) { return d >= 3 && d <= 10; }

/* ---- the pods on page `page` -------------------------------------------------------- */
typedef struct { int x, y, dest; } Pod;
static int pods(int page, Pod *out)
{
    int n = 0;
    if (page == HUB) {
        uint8_t done = mm6_wily3_refights();
        for (int i = 0; i < 8; ++i)
            if (!(done >> i & 1)) { out[n].x = hub_x(i); out[n].y = hub_y(i); out[n].dest = 3 + i; ++n; }
        return n;
    }
    for (int i = 0; i < 256 && n < 8; ++i) {                          /* the stage list's pods */
        int scr = list_at(0x0B00, i);
        if (scr == 0xFF) break;
        if (scr != page || list_at(0x0E00, i) != 0x8A) continue;
        out[n].x = list_at(0x0C00, i); out[n].y = list_at(0x0D00, i); out[n].dest = i - 0x0F; ++n;
    }
    return n;
}

/* ---- queries ------------------------------------------------------------------------ */
static int arena_live(void) { return s_on && cur() == WILY4 && S.rm < 8 && R(0x51) == 0 && (S.arena == AR_PLACE || S.arena == AR_FIGHT || S.arena == AR_WON); }
int mm6_wily3h_guest(void) { return arena_live() ? 8 + S.rm : -1; }
int mm6_wily3h_guest_page(void) { int g = mm6_wily3h_guest(); return g < 0 ? -1 : mm6_crossover_pages(g) - 1; }
void mm6_wily3h_leave(void) { uint8_t sel = S.sel; memset(&S, 0, sizeof S); S.dest = S.rm = S.page = NONE; S.sel = sel; }

/* the standing y (MM6: floor top - 12) on the first floor at or below MM3 y `y` under x of page `page` */
static int floor_below(int page, int x, int y)
{
    int wx = page * 256 + x;
    for (y = y < 0x10 ? 0x10 : y; y < 0xF0; y += 16) {
        int t = mm6_crossover_mm2_tile(WILY4, wx, y);
        if (t == 1 || t == 5) return (y & ~15) - 12;
    }
    return 0xB4;
}
/* Wily 4's page `page` shown and in play, nothing pending */
static int page_live(int page)
{
    if (!s_on || !S.live || cur() != WILY4 || R(0x51) != 0 || R(0xF0) != 0 || R(0xFB) == 0 || S.beam) return 0;
    return R(0x046F) == page && R(0x57) == page && R(0x56) == 0;
}
/* the player in play, standing on this page (his code in bank $38) */
static int player_free(void)
{
    int hp = R(0x03E5);
    return R(0x03A0) == 0x04 && R(0x0441) == 0x38 && R(0x04B4) == 0 && hp && !(hp & 0x80);
}
/* teleporter_collision: check_player_collision (hitbox $0B: fixed $FB5B widths / $FB3B heights) and
 * |dx| < 2. MM3's standing y is the floor top - 20, MM6's - 12. */
static int pod_touch(int px, int py)
{
    int x = R(0x0486), y = R(0x04CB) - 8, dx = abs(x - px), dy = abs(y - py);
    return dx < 2 && dx < m3()[FIX(0xFB5B) + 0x0B] && dy < m3()[FIX(0xFB3B) + 0x0B];
}

/* ---- teleports ------------------------------------------------------------------------ */
/* MM6's teleport out where he stands (38:923A; mm6_wily2.c's beam_out), then CD84 */
static void beam_out(int dest)
{
    S.dest = (uint8_t)dest; S.beam = 1;
    S.hp = (uint8_t)(0x80 | R(0x03E5));
    W_(0x060D, 0); W_(0x0624, 0);
    W_(0x05DF, 0); W_(0x05F6, 0); W_(0x05B1, 0); W_(0x05C8, 0);
    W_(0x0413, 0x92); W_(0x042A, 0x3A);
    if (trace()) fprintf(stderr, "[wily3h] pod touched at %02X:%02X,%02X: warp_dest %d\n", R(0x046F), R(0x0486), R(0x04CB), dest);
}
static void reload_at(int page)
{
    mm6_crossover_choose(WILY4);
    W_(0x0684, page); W_(0x0685, 0); W_(0x0686, 0);
    W_(0xF0, 2);
}
int mm6_wily3h_result(void)
{
    if (!s_on || cur() != WILY4 || R(0x51) != 0) return 0;
    int f = R(0xF0), d = S.dest;
    S.live = 0; S.beam = 0; S.dest = NONE; S.page = NONE; S.land = 0;
    if (f != 1 || d == NONE) {                                       /* a death, game over: the arena is over */
        S.arena = AR_NONE; S.rm = NONE; S.hp = 0;
        return 0;
    }
    if (d == 2 || warp_screen(d) >= 0x80) {                          /* the final pod: the clear (mm6_wily3.c) */
        S.arena = AR_NONE; S.rm = NONE; S.hp = 0;
        if (trace()) fprintf(stderr, "[wily3h] final pod: Wily 4 clear\n");
        return 0;
    }
    int page = warp_screen(d), x = warp_x(d), y = warp_y(d);
    if (page >= mm6_crossover_pages(WILY4)) return 0;
    if (d == 0 && !S.sel) mm6_wily3_set_refights(0);                 /* player_warp_init: dest 0 clears $6E */
    S.rm = arena_of(d) ? (uint8_t)(d - 3) : NONE;
    S.arena = arena_of(d) ? AR_PLACE : AR_NONE;
    S.intro = 0; S.body = 0;
    S.land = 1; S.lx = (uint8_t)x; S.ly = (uint8_t)(floor_below(page, x, y) - 9);
    S.page = (uint8_t)page;
    reload_at(page);
    if (trace()) fprintf(stderr, "[wily3h] warp_dest %d: page %d at %02X (mask %02X)\n", d, page, x, mm6_wily3_refights());
    return 1;
}
void mm6_wily3h_new_stage(int k, int from_select)
{
    if (!s_on || k != WILY4) return;
    mm6_wily3h_leave();
    S.sel = (uint8_t)(from_select != 0);
}
void mm6_wily3h_loaded(void)
{
    if (!s_on) return;
    S.live = cur() == WILY4;
    S.beam = 0; S.tick = 0;
    if (!S.live) { S.arena = AR_NONE; S.rm = NONE; S.page = NONE; S.land = 0; S.hp = 0; return; }
    if (S.hp & 0x80) W_(0x03E5, S.hp & 0x7F);
    S.hp = 0;
    if (S.page == NONE) { S.arena = AR_NONE; S.rm = NONE; S.land = 0; }   /* a death's restart */
    else W_(0x0684, S.page >= HUB ? HUB : 0);                         /* a death after a warp: MM3's checkpoint */
    if (trace()) fprintf(stderr, "[wily3h] loaded page %d arena %d rm %d mask %02X\n", S.page == NONE ? -1 : S.page, S.arena, S.rm == NONE ? -1 : S.rm, mm6_wily3_refights());
    S.page = NONE;
}

/* ---- the arena ------------------------------------------------------------------------- */
static uint8_t s_ram[0x800];
static void ram_take(void) { for (int i = 0; i < 0x800; ++i) s_ram[i] = cyc_mod_peek((uint16_t)i); }
static void ram_put(void) { for (int i = 0; i < 0x800; ++i) if (cyc_mod_peek((uint16_t)i) != s_ram[i]) cyc_mod_poke((uint16_t)i, s_ram[i]); }

/* MM6's intro object $93 in slot 8 (3F:FA70 LDX #$08 / LDY #$93, the boss room sequence's), made
 * in an isolated call, its RAM kept; then its pose and colours as its own start does (mm6_wily2.c) */
static void make_intro(void)
{
    CycModRegs r;
    cyc_mod_regs(&r);
    S.intro = 1;
    for (int i = 0; i < 0x20; ++i) W_(0x0380 + i, R(0x0360 + i));     /* what the intro restores */
    mm6_music_mm3(0x0C);                                                /* init_boss_wait */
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
    if (!ok) fprintf(stderr, "[wily3h] the arena's intro object failed\n");
    else if (trace()) fprintf(stderr, "[wily3h] refight %d: intro\n", S.rm);
}
/* MM6's large life item $39 (MM3's large health, anim $F9 routine $64) where the boss was, made as
 * MM6's spawner makes an item (3A:81F0: AI entry 3A:82C9 / 83C9 / 84C9 + type, sprite bank 85C9) */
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
    S.arena = AR_WON;
    mm6_wily3_set_refights((uint8_t)(mm6_wily3_refights() | 1u << S.rm));   /* spawn_weapon_orb: $6E |= bit */
    mm6_music_mm3(0xF0);                                                     /* silence until the pod */
    drop_health();
    fprintf(stderr, "[wily3h] refight %d won: mask %02X\n", S.rm, mm6_wily3_refights());
}
/* MM6's intro object flashes the backdrop white with sound $61 while the boss drops (31:98CF / 98D7);
 * MM3's intro does neither: read as $0F / $FF while an arena's intro runs (host policy) */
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
/* the stage slot's boss bytes as the guest's while an arena is live (host policy) */
static int s_guest = -1;
static void body_type(void)
{
    int g = mm6_wily3h_guest();
    if (g == s_guest) return;
    if (g < 0 && cur() != WILY4) { s_guest = g; return; }               /* (another stage: its choice set them) */
    mm6_crossover_guest_boss(g);
    s_guest = g;
}
static void arena_frame(void)
{
    int page = R(0x57), d = S.rm + 3;
    if (page != warp_screen(d) || R(0xF0) != 0) return;
    if (S.arena == AR_PLACE && player_free() && !(R(0x03B7) & 1) && !S.land) {
        S.arena = AR_FIGHT;
        make_intro();
    }
    if (S.arena == AR_FIGHT) {
        int t8 = R(0x03A8);
        int lx = list_at(0x0C00, warp_list(d));
        if (t8 == 0x93) W_(0x0486 + 8, lx);                              /* he drops at his list x */
        if (t8 && t8 != 0x93) {
            if (!S.body) {
                const char *e = getenv("MM6_WILY3_REFIGHT_HP");
                if (e) W_(0x03E5 + 8, atoi(e));
                if (trace()) fprintf(stderr, "[wily3h] refight %d: fight\n", S.rm);
            }
            S.body = 1; S.bpage = R(0x046F + 8); S.bx = R(0x0486 + 8); S.by = R(0x04CB + 8);
        } else if (!t8 && S.body) won();
        return;
    }
    if (S.arena == AR_WON && page_live(page) && player_free() && pod_touch(warp_x(d), warp_y(d) & 0xF0)) {
        S.arena = AR_LEAVE;
        beam_out(d + 9);                                                 /* the return pod: dest $0C-$13 */
    }
}

/* ---- sprites (3F:E1E1, the sprite pass; $8C = the OAM index) ------------------------------- */
static void oam(int x, int y, int tile, int attr)
{
    int i = R(0x8C);
    if (i >= 0xFC || x < 0 || x > 0xFF || y < 0 || y >= 0xEF) return;
    W_(0x0200 + i, y); W_(0x0201 + i, tile); W_(0x0202 + i, attr); W_(0x0203 + i, x);
    W_(0x8C, i + 4);
}
/* anim $67 (bank $1A): [states - 1][ticks - 1][defs]; def $8100 / $8200: [count][layout][tile, attr];
 * offsets (bank $19 $BE00 / $BF00): [dy, dx] */
static int pod_frame(int st, int *dx, int *dy, int *tile, int *attr)
{
    const uint8_t *m = m3();
    #define AT(b, a) m[(unsigned)(b) * 0x2000u + ((unsigned)(a) & 0x1FFFu)]
    unsigned p = AT(0x1A, 0x8067) | AT(0x1A, 0x80E7) << 8;
    if (p < 0x8000 || p >= 0xA000 || (unsigned)st > AT(0x1A, p)) return 0;
    unsigned def = AT(0x1A, p + 2 + (unsigned)st);
    unsigned dp = AT(0x1A, 0x8100 + def) | AT(0x1A, 0x8200 + def) << 8;
    if (!def || dp < 0x8000 || dp >= 0xA000) return 0;
    unsigned c = AT(0x1A, dp), ob = c & 0x80 ? 0x14u : 0x19u, lay = AT(0x1A, dp + 1);
    unsigned op = AT(ob, 0xBE00 + lay) | AT(ob, 0xBF00 + lay) << 8;
    *tile = AT(0x1A, dp + 2); *attr = AT(0x1A, dp + 3) & 0xC3;
    *dy = (int8_t)AT(ob, op); *dx = (int8_t)AT(ob, op + 1);
    #undef AT
    return 1;
}
/* the two tiles into sprite tiles $FE / $FF (MM3 CHR page by tile >> 6: 0, 1, $EC = $0C) */
static void pod_tiles(void)
{
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    for (int st = 0; st < 2; ++st) {
        int dx, dy, t, a;
        if (!pod_frame(st, &dx, &dy, &t, &a)) continue;
        unsigned page = (unsigned)(t >> 6 == 0 ? 0 : t >> 6 == 1 ? 1 : 0x0C);
        const uint8_t *src = m3() + 0x40000u + page * 0x400u + (unsigned)(t & 0x3F) * 16u;
        int id = st ? POD_TILE1 : POD_TILE0;
        if (chr && len >= 0x2000 && !memcmp(chr + 0x1000 + id * 16, src, 16)) continue;
        for (int i = 0; i < 16; ++i) cyc_mod_chr_poke((uint16_t)(0x1000 + id * 16 + i), src[i]);
    }
}
static void draw_pod(int x, int y)
{
    int st = (S.tick / POD_TICKS) & 1, dx, dy, t, a;
    if (pod_frame(st, &dx, &dy, &t, &a)) oam(x + dx, y + dy, st ? POD_TILE1 : POD_TILE0, a);
}
static int on_sprites(uint16_t addr)
{
    (void)addr;
    if (!s_on || cyc_mod_isolated() || cur() != WILY4 || !S.live || R(0x51) != 0 || R(0xF0) != 0) return 0;
    int page = R(0x57);
    if (R(0x56) != 0 || R(0x046F) != page) return 0;
    if (S.rm < 8 && S.arena == AR_WON && page == warp_screen(S.rm + 3)) { draw_pod(warp_x(S.rm + 3), warp_y(S.rm + 3) & 0xF0); return 0; }
    if (S.arena != AR_NONE) return 0;
    Pod p[8];
    int n = pods(page, p);
    for (int i = 0; i < n; ++i) draw_pod(p[i].x, p[i].y);
    return 0;
}

/* ---- Break Man: no boss intro screen (MM3's wily_gate_entry loads his arena at once) ------------- */
static int on_boss_show(uint16_t addr)
{
    (void)addr;
    return s_on && !cyc_mod_isolated() && cur() == MM6X_BREAK3 && R(0x51) == 0;   /* RTS */
}

void mm6_wily3h_frame(void)
{
    if (!s_on || cyc_mod_isolated()) return;
    mm6_set3_frame();                                                   /* Wily 3's conveyor strips */
    body_type();
    /* Break Man's arena: wily_gate_init puts Mega Man at x $30 (MM6's load: $80), READY kept */
    if (cur() == MM6X_BREAK3 && R(0x51) == 0 && R(0xF0) == 0 && R(0x03A0) == 0x03 && R(0x0486) != 0x30) { W_(0x0486, 0x30); W_(0x9F, 0x30); }
    intro_quiet(arena_live() && (S.arena == AR_PLACE || S.arena == AR_FIGHT));
    if (cur() != WILY4 || !S.live || R(0x51) != 0) return;
    if (R(0xF0) != 0) return;
    S.tick++;
    /* MM3's teleport: the beam in place, then the warp's fade; MM6's rise (2 px a frame to y < 8,
     * then $F0 = 1) ends at once */
    if (S.beam && R(0x03A0) == 0x04 && (R(0x0624) & 0x80) && R(0x04CB) >= 8 && R(0x04CB) < 0xF0) W_(0x04CB, 4);
    /* the warp's landing: READY cut to its last frame, the beam moved down to 9 px above his place */
    if (S.land && R(0x03A0) == 0x03) {
        unsigned c = (unsigned)R(0x0413) << 8 | R(0x042A);
        if (R(0x0486) != S.lx) { W_(0x0486, S.lx); W_(0x9F, S.lx); }
        if (c == 0x8DFD && R(0x05B1) > 1) W_(0x05B1, 1);
        else if (c != 0x8DFD && c != 0x8DE2 && R(0x04CB) <= 0x30 && R(0x04CB) < S.ly) { W_(0x04CB, S.ly); S.land = 0; }
    }
    if (S.beam) return;
    if (S.rm < 8 && S.arena != AR_NONE) { arena_frame(); if (S.arena == AR_WON) pod_tiles(); return; }
    int page = R(0x046F);
    /* the hub's way out to screen 9 is shut while a pod stands */
    if (page == HUB && R(0x57) == HUB && mm6_wily3_refights() != 0xFF && R(0x0486) > 0xE8) W_(0x0486, 0xE8);
    Pod p[8];
    int n = pods(R(0x57), p);
    if (!n) return;
    pod_tiles();
    if (!page_live(page) || !player_free()) return;
    for (int i = 0; i < n; ++i) {
        if (p[i].dest == 1 || !pod_touch(p[i].x, p[i].y)) continue;    /* dest 1: teleporter_collision rejects it */
        if (arena_of(p[i].dest) && !mm6_crossover_stage_ready(8 + p[i].dest - 3)) continue;
        W_(0x0486, p[i].x);                                            /* snapped to the pod */
        beam_out(p[i].dest);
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
    mm6_wily3h_leave();
    if (len) memcpy(&S, in, sizeof S);
    s_guest = -2; intro_quiet(0);                                       /* host policy: set again next frame */
    return 1;
}
static const char *const k_hooks[] = {"mm6.wily3h.sprites", "mm6.wily3h.boss-show"};
void mm6_wily3h_enable(int on)
{
    s_on = on;
    mm6_set3_enable(on);
    intro_quiet(0);
    if (s_guest != -1) { mm6_crossover_guest_boss(-1); s_guest = -1; }
    mm6_wily3h_leave(); S.sel = 0;
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i) nes_mod_set_function_hook_enabled(k_hooks[i], on);
}
void mm6_wily3h_register(void)
{
    nes_mod_register_function_entry_plugin("mm6.wily3h.sprites", 0xE1E1, on_sprites);
    nes_mod_register_function_entry_plugin("mm6.wily3h.boss-show", 0x80C5, on_boss_show);
    nes_mod_register_savestate_hook("mm6.wily3h", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.wily3h", ss_valid);
}
