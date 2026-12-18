/* W-tanks and M-tanks beside MM6's E-tanks ($06A1).
 *
 * W-tank: refills the equipped weapon (MM6's or a crossover one; the buster
 * has nothing to refill). M-tank: refills life and every owned weapon. Up to
 * 9 each; kept in the progress save (mm6_save.c) like the E-tanks.
 *
 * Objects. A W / M tank is MM6's E-tank object (type $1D): its AI, physics,
 * blink-out and "collected for good" bit are MM6's. It is a W-tank when it was
 * dropped ($03FC negative: the enemy drop 30:8208 never makes an E-tank
 * itself, so any dropped $1D is ours) or when its stage-list index is marked
 * in s_list (placed W / M spots, MM5's M-tank $73) or in k_m_mm6 / k_w_mm6 (MM6 stages:
 * stage $51, list index). Pickup 3B:93D7 (X = slot):
 * $06A1 is pre-decremented so MM6's INC leaves it as it was, and our count
 * goes up instead.
 *
 * Looks. The tank is the game's own E-tank with the interior plate (8x8 at
 * 4,4) filled with colour 2 and a black (colour 1) letter: one 8x8 overlay
 * sprite in front of MM6's own E-tank sprite, at the start of the sprite pass
 * (3F:E1E1). The overlay tile is $9E, the E-tank's blink frame: while a W / M
 * tank is out every tank's animation is held in step ($0510 / $0555), so in
 * the letter frame no tank shows $9E and it can hold the plate; the frame end
 * (mm6_tanks_frame, after the picture, before the next OAM DMA) puts the
 * plate or the body art (read from the ROM's gfxset $01) in it. Menu icons:
 * the menu's E-tank icon (BG $4E $4F / $5E $5F) with the same plate, in BG
 * tiles $A4-$AB (free in the menu); black there is colour 0.
 *
 * Menu (tank row, 38:94FC): Left / Right at 38:9521 cycle the shown tank
 * E -> W -> M (it is the equipped tank for the Use-tank button); A on W / M
 * starts a refill driven from the wait loop 38:9512 (input muted, +1 every 4
 * frames, sound $31, then Down to the forms row as MM6's E-tank does). The W
 * target is the cursor's last weapon cell ($06A2 / $06A3).
 *
 * Use-tank button (mm6_host.c, CYC_GAME_Z, offline): the equipped tank, with
 * the game frozen as by a capsule: the object loop 3F:E41C is skipped (when
 * called from the stage loop 3E:CD56) and the bar ticks +1 every 4 frames.
 *
 * State: counts, equipped tank and the running refill are C state with a
 * savestate record ("mm6.tanks"); the stage-list marks are built at install. */
#include "mm6_tanks.h"
#include "mm6_coop.h"
#include "mm6_crossover.h"
#include "mm6_exit.h"
#include "mm6_proto.h"
#include "mm6_weapons.h"
#include "cyc_core.h"
#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
enum { O_TYPE = 0x03A0, O_FLAGS = 0x03B7, O_LIST = 0x03FC, O_X = 0x0486, O_YPAGE = 0x04B4, O_Y = 0x04CB,
       O_PAIR = 0x0510, O_TIMER = 0x0555 };
enum { ETANK = 0x1D, PLATE = 0x9E, ICON_W = 0xA4, HP = 0x03E5, FULL = 0x1B };
enum { K_E, K_W, K_M };
#define LIST_BASE 0                          /* $03FC = the list index (3A:81DE) */
#define LIST_MAX 132

static int s_on;
static uint8_t s_w, s_m, s_equip;
typedef struct { uint8_t active, kind, menu, seat, target, clock; } Refill;
static Refill s_r;
static uint8_t s_list[MM6X_STAGES][LIST_MAX];

static const uint8_t k_glyph[2][8] = {
    {0xC3, 0xC3, 0xC3, 0xDB, 0xDB, 0xFF, 0xE7, 0xC3},   /* W */
    {0xC3, 0xE7, 0xFF, 0xDB, 0xDB, 0xC3, 0xC3, 0xC3},   /* M */
};

int mm6_tanks_w(void) { return s_w; }
int mm6_tanks_m(void) { return s_m; }
void mm6_tanks_set_counts(int w, int m) { s_w = (uint8_t)(w > 9 ? 9 : w); s_m = (uint8_t)(m > 9 ? 9 : m); }
int mm6_tanks_busy(void) { return s_on && s_r.active; }

/* ---- placed tanks ------------------------------------------------------------ */
/* W-tank spots: (crossover stage, index of the source object in its stage list) */
static const uint8_t k_w_spot[][2] = {
    {4, 24},     /* MM2 Quick Man, screen 6: the 1-up beside the E-tank */
    {10, 47},    /* MM3 Gemini Man, screen 24: a large weapon capsule */
    {18, 18},    /* MM4 Drill Man, screen 6: a 1-up */
    {27, 12},    /* MM5 Gyro Man, screen 5: a large weapon capsule */
};
/* M-tanks: six in the game, each off the main path or behind a utility item.
 * MM5 Crystal Man's own $73 (screen 18) is one; MM5 Stone Man's (screen 16)
 * is on a screen the conversion drops. The others replace placed E-tanks:
 * crossover ones here (stage, source index), MM6's own in k_m_mm6. */
static const uint8_t k_m_spot[][2] = {
    {5, 25},     /* MM2 Flash Man, screen 16 (200,56): the closed upper corridor, Item-1/2/3 */
    {8, 26},     /* MM3 Needle Man, screen 13 (208,40): a high ledge on a pillar, Rush Coil / Jet */
    {19, 24},    /* MM4 Pharaoh Man, screen 17 (216,88): a ledge over the shaft, Rush Coil / Balloon / Wire */
};
/* MM6 stages: (stage $51, index in its object list 3A:80BF) */
static const uint8_t k_m_mm6[][2] = {
    {6, 31},     /* Knight Man, page 16 (208,23): a ledge high on a tower over spikes, Jet Mega Man */
    {1, 37},     /* Wind Man, page 10 (47,39): the high girder, Jet Mega Man */
};
/* MM6's one placed W-tank, as k_m_mm6 */
static const uint8_t k_w_mm6[][2] = {
    {3, 50},     /* Flame Man, page 18 (234,151): the step past the burning oil pit */
};
int mm6_tanks_placed(int stage, int index, uint8_t type, uint8_t sub)
{
    if (mm6x_mm5_stage(stage) >= 0 && type == 0xB6 && sub == 0x73) return K_M;   /* MM5's M-tank ([S5] the castle's too) */
    for (unsigned i = 0; i < sizeof k_w_spot / sizeof k_w_spot[0]; ++i)
        if (k_w_spot[i][0] == stage && k_w_spot[i][1] == index) return K_W;
    for (unsigned i = 0; i < sizeof k_m_spot / sizeof k_m_spot[0]; ++i)
        if (k_m_spot[i][0] == stage && k_m_spot[i][1] == index) return K_M;
    return K_E;
}
/* Placed tanks (E, W and M) are collected once per game, not once per visit:
 * s_got holds a key per collected one, saved in the progress file and in
 * savestates. Key: an MM6 stage's 0x8000 | $51 << 8 | list index, a crossover
 * stage's stage << 8 | list index. Dropped tanks ($03FC bit 7) are not kept. */
static uint16_t s_got[MM6_TANKS_GOT_MAX];
static uint8_t s_ngot;
void mm6_tanks_list(int stage, int n, int kind)
{
    if (stage >= 0 && stage < MM6X_STAGES && n >= 0 && n < LIST_MAX) s_list[stage][n] = (uint8_t)kind;
}
/* -1 not a tank, else K_E / K_W / K_M */
static int kind_of(int s)
{
    if (R(O_TYPE + s) != ETANK) return -1;
    int i = R(O_LIST + s);
    if (i & 0x80) return K_W;                                       /* dropped */
    int st = mm6_crossover_current();
    if (st < 0 || R(0x51)) {                                        /* an MM6 stage */
        for (unsigned k = 0; k < sizeof k_m_mm6 / sizeof k_m_mm6[0]; ++k)
            if (k_m_mm6[k][0] == R(0x51) && k_m_mm6[k][1] == i) return K_M;
        for (unsigned k = 0; k < sizeof k_w_mm6 / sizeof k_w_mm6[0]; ++k)
            if (k_w_mm6[k][0] == R(0x51) && k_w_mm6[k][1] == i) return K_W;
        return K_E;
    }
    if (st >= MM6X_STAGES) return K_E;
    i -= LIST_BASE;
    return i >= 0 && i < LIST_MAX ? s_list[st][i] : K_E;
}
/* -1 dropped / not a tank, else the once-per-game key */
static int key_of(int s)
{
    if (R(O_TYPE + s) != ETANK) return -1;
    int i = R(O_LIST + s), st = mm6_crossover_current();
    if (i & 0x80) return -1;
    if (st < 0 || R(0x51)) return 0x8000 | (R(0x51) & 0x7F) << 8 | i;
    return st < MM6X_STAGES ? st << 8 | i : -1;
}
static int got(int key) { for (int i = 0; i < s_ngot; ++i) if (s_got[i] == key) return 1; return 0; }
/* a tank collected earlier in this game: gone before MM6 draws it (3F:E1E1) */
static void remove_collected(void)
{
    if (!s_ngot) return;
    for (int s = 8; s <= 0x15; ++s) {
        int key = key_of(s);
        if (key >= 0 && got(key)) { W(O_TYPE + s, 0); W(O_LIST + s, 0xFF); }
    }
}
int mm6_tanks_collected(uint16_t *out, int cap)
{
    int n = s_ngot < cap ? s_ngot : cap;
    if (out) memcpy(out, s_got, (size_t)n * sizeof *out);
    return n;
}
void mm6_tanks_set_collected(const uint16_t *keys, int n)
{
    s_ngot = 0;
    for (int i = 0; keys && i < n && s_ngot < MM6_TANKS_GOT_MAX; ++i) s_got[s_ngot++] = keys[i];
}
static int alive(int kind)
{
    for (int s = 8; s <= 0x15; ++s) if (kind_of(s) == kind && !(R(O_FLAGS + s) & 2)) return s;
    return -1;
}

/* ---- refill ------------------------------------------------------------------ */
static int unit_of(int v) { if (v == 0x80) return -1; int n = (v + 1) & 0xFF; return n >= 0x1C ? -1 : n; }
static int rd(int seat, int a) { return mm6_coop_read(seat, a); }
static void wr(int seat, int a, int v) { mm6_coop_write(seat, a, v); }
static int menu_ok(void) { return s_on && !mm6_coop_ready(); }
static uint8_t *count_of(int kind) { return kind == K_W ? &s_w : &s_m; }
static int count(int seat, int kind) { return kind == K_E ? rd(seat, 0x06A1) : *count_of(kind); }

/* one unit for kind; target = $0699 value (play) or menu cell (menu); 1 = something filled */
static int step(int kind, int seat, int target, int dry)
{
    int any = 0;
    if (kind != K_W && rd(seat, HP) < FULL) { any = 1; if (!dry) wr(seat, HP, rd(seat, HP) + 1); }
    if (kind == K_W && target) {
        int n = unit_of(rd(seat, 0x0688 + target));
        if (n >= 0) { any = 1; if (!dry) wr(seat, 0x0688 + target, n); }
    }
    if (kind == K_M) {
        if (!mm6_weapons_page())
            for (int i = 1; i <= 9; ++i) {
                int n = unit_of(rd(seat, 0x0688 + i));
                if (n >= 0) { any = 1; if (!dry) wr(seat, 0x0688 + i, n); }
            }
        any |= mm6_weapons_refill_all(dry);
    }
    return any;
}
static void start(int kind, int seat, int menu, int target)
{
    if (kind == K_E) wr(seat, 0x06A1, rd(seat, 0x06A1) - 1);
    else --*count_of(kind);
    s_r.active = 1; s_r.kind = (uint8_t)kind; s_r.menu = (uint8_t)menu; s_r.seat = (uint8_t)seat;
    s_r.target = (uint8_t)target; s_r.clock = 0;
}
/* one frame of a running refill: 1 = still running */
static int tick(void (*shown)(void))
{
    if (s_r.clock) { --s_r.clock; return 1; }
    if (!step(s_r.kind, s_r.seat, s_r.target, 0)) { s_r.active = 0; return 0; }
    W(0xDC, 0x31);
    if (shown) shown();
    s_r.clock = 3;                                                  /* 4 frames a unit (C5F6 A = 4) */
    return 1;
}

/* ---- menu ---------------------------------------------------------------------- */
static void put(int at, const uint8_t *t, int n) { cyc_mod_ciram_upload((size_t)at, t, (size_t)n); }
static void bar_at(int at, int e)                                   /* 38:9A2A */
{
    uint8_t bar[7]; int n = 0;
    if (e < 0x80) {
        for (int q = 0; q < e >> 2 && n < 6; ++q) bar[n++] = 0x0F;
        bar[n++] = (uint8_t)(0x0C + (e & 3));
    }
    while (n < 7) bar[n++] = 0x0B;
    put(at, bar, 7);
}
static void menu_bars(void)
{
    if (s_r.kind != K_W) bar_at(6 * 32 + 21, R(HP));
    for (int i = 1; i <= 9; ++i) {
        if (s_r.kind == K_W && i != s_r.target) continue;
        int e = R(0x0688 + i);
        if (e == 0x80) continue;
        bar_at((11 + 2 * (i % 5)) * 32 + (i / 5 ? 21 : 7), e);
    }
}
static void draw_box(void)
{
    uint8_t top[2] = {0x4E, 0x4F}, bot[2] = {0x5E, 0x5F};
    if (s_equip) {
        uint8_t t = (uint8_t)(ICON_W + 4 * (s_equip - 1));
        top[0] = t; top[1] = (uint8_t)(t + 1); bot[0] = (uint8_t)(t + 2); bot[1] = (uint8_t)(t + 3);
    }
    put(0x304, top, 2); put(0x324, bot, 2);
    uint8_t digit = (uint8_t)(count(0, s_equip) + 1);
    put(0x328, &digit, 1);
}
/* the menu's E-tank icon (BG $4E $4F / $5E $5F) with the W / M plate -> BG $A4-$AB */
static void build_icons(void)
{
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    if (!chr || len < 0x1000) return;
    static const uint8_t src[4] = {0x4E, 0x4F, 0x5E, 0x5F};
    uint8_t px[16][16];
    for (int q = 0; q < 4; ++q)
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                const uint8_t *t = chr + src[q] * 16;
                px[(q >> 1) * 8 + y][(q & 1) * 8 + x] = (uint8_t)((t[y] >> (7 - x) & 1) | (t[8 + y] >> (7 - x) & 1) << 1);
            }
    for (int k = 0; k < 2; ++k) {
        uint8_t p[16][16];
        memcpy(p, px, sizeof p);
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) p[4 + y][4 + x] = (k_glyph[k][y] >> (7 - x) & 1) ? 0 : 2;   /* black = BG colour 0 */
        for (int q = 0; q < 4; ++q)
            for (int y = 0; y < 8; ++y) {
                uint8_t lo = 0, hi = 0;
                for (int x = 0; x < 8; ++x) {
                    int v = p[(q >> 1) * 8 + y][(q & 1) * 8 + x];
                    lo |= (uint8_t)((v & 1) << (7 - x)); hi |= (uint8_t)((v >> 1 & 1) << (7 - x));
                }
                uint16_t a = (uint16_t)((ICON_W + 4 * k + q) * 16 + y);
                cyc_mod_chr_poke(a, lo); cyc_mod_chr_poke((uint16_t)(a + 8), hi);
            }
    }
}
static int on_menu_open(uint16_t addr)
{
    (void)addr;
    if (!menu_ok() || cyc_mod_isolated()) return 0;
    static int qa_done;
    const char *qa = getenv("MM6_TANKS");                          /* QA: "W,M" counts at the first menu */
    if (qa && !qa_done) { int w = 0, m = 0; sscanf(qa, "%d,%d", &w, &m); mm6_tanks_set_counts(w, m); qa_done = 1; }
    build_icons();
    if (s_equip) draw_box();
    return 0;
}
/* 38:9521: a press in the tank row (A not taken here falls to MM6's E-tank) */
static int on_menu_press(uint16_t addr)
{
    (void)addr;
    if (!menu_ok() || cyc_mod_isolated()) return 0;
    int b = R(0x42);
    if (s_r.active) { W(0x42, 0); return 0; }
    if (mm6_exit_menu_press()) return 0;                            /* Down: EXIT STAGE (mm6_exit.c) */
    if (b & 3) {                                                    /* bit 0 Right, bit 1 Left */
        s_equip = (uint8_t)((s_equip + (b & 1 ? 1 : 2)) % 3);
        draw_box();
        W(0xDC, 0x32); W(0x42, 0);
        return 0;
    }
    if (!(b & 0x80) || s_equip == K_E) return 0;
    int pos = R(0x06A2) * 5 + R(0x06A3);
    if (pos > 9) pos = 0;
    W(0x42, 0);
    if (!count(0, s_equip) || !step(s_equip, 0, pos, 1)) { W(0xDC, 0x38); return 0; }
    start(s_equip, 0, 1, pos);
    draw_box();
    return 0;
}
/* 38:9512: the tank row's wait loop, every frame */
static int on_menu_wait(uint16_t addr)
{
    (void)addr;
    int ret;
    if (s_on && !s_r.active && mm6_exit_menu_wait(&ret)) return ret;   /* EXIT STAGE selected (mm6_exit.c) */
    if (!s_on || !s_r.active || !s_r.menu || cyc_mod_isolated()) return 0;
    W(0x42, 0);
    if (!tick(menu_bars)) W(0x42, 0x04);                             /* done: Down -> forms ($32), as 956F */
    return 0;
}

/* ---- play: the Use-tank button and the freeze ----------------------------------- */
void mm6_tanks_button(int seat)
{
    if (!s_on || s_r.active) return;
    int kind = s_equip, target = kind == K_W ? rd(seat, 0x0699) : 0;
    if (target > 0xFF - 0x88) target = 0;
    if (!count(seat, kind) || !step(kind, seat, target, 1)) { W(0xDC, 0x38); return; }
    start(kind, seat, 0, target);
}
/* 3F:E41C from the stage loop (JSR at 3E:CD56): handled (no object runs) while a refill runs */
static int on_freeze(uint16_t addr)
{
    (void)addr;
    if (!s_on || !s_r.active || s_r.menu || cyc_mod_isolated()) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    if (R(0x0101 + r.s) != 0x58 || R(0x0102 + r.s) != 0xCD) return 0;
    return tick(NULL);
}

/* ---- sprites ---------------------------------------------------------------------- */
static void oam(int x, int y, int tile, int attr)
{
    int i = R(0x8C);
    if (i >= 0xFC) return;
    W(0x0200 + i, y); W(0x0201 + i, tile); W(0x0202 + i, attr); W(0x0203 + i, x);
    W(0x8C, i + 4);
}
/* 3F:E1E1, before MM6 draws the objects (and advances their animation) */
static int on_sprites(uint16_t addr)
{
    (void)addr;
    if (!s_on || cyc_mod_isolated()) return 0;
    remove_collected();
    if (alive(K_W) < 0 && alive(K_M) < 0) return 0;
    int pair = (R(0xF3) >> 3 & 1) * 2;
    for (int s = 8; s <= 0x15; ++s) {
        int k = kind_of(s), f = R(O_FLAGS + s);
        if (k < 0 || (f & 2)) continue;
        W(O_PAIR + s, pair); W(O_TIMER + s, 2);                     /* E221 counts it to 1: no advance */
        if (k == K_E || pair || (f & 1) || R(O_YPAGE + s)) continue;
        int x = (R(O_X + s) - R(0xF7)) & 0xFF, y = (R(O_Y + s) - R(0xF9)) & 0xFF;   /* as E257 / E2A9 */
        if (x < 4 || y < 4 || y - 4 >= 0xEF) continue;
        oam(x - 4, y - 4, PLATE, 0);
    }
    return 0;
}
/* the plate of kind (1 W, 2 M) as a sprite tile: colour 1 letter on colour 2 */
static void plate(int kind, uint8_t t[16])
{
    for (int y = 0; y < 8; ++y) { t[y] = k_glyph[kind - 1][y]; t[8 + y] = (uint8_t)~k_glyph[kind - 1][y]; }
}
/* tile $9E as the stage's gfxset $01 (C95C descriptor at 37:8004) loads it */
static int body(uint8_t t[16])
{
    unsigned d = 0x8000 + 4 * 1;
    unsigned cnt = mm6_controls_prg(0x37, d) * 16, dest = mm6_controls_prg(0x37, d + 1) * 16;
    unsigned low = mm6_controls_prg(0x37, d + 2), flags = mm6_controls_prg(0x37, d + 3);
    dest |= (flags & 128) << 5;
    unsigned at = 0x1000 + PLATE * 16;
    if (at < dest || at + 16 > dest + cnt) return 0;
    size_t src = (size_t)((flags & 126) >> 1) * 8192 + (low | ((flags & 1) << 8)) * 16 + (at - dest);
    for (int i = 0; i < 16; ++i) t[i] = (uint8_t)mm6_controls_prg((unsigned)(src / 8192), 0x8000 + (unsigned)((src + i) % 8192));
    return 1;
}
void mm6_tanks_frame(void)
{
    if (!s_on || cyc_mod_isolated()) return;
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    if (!chr || len < 0x2000) return;
    const uint8_t *cur = chr + 0x1000 + PLATE * 16;
    int s = alive(K_W), kind = K_W;
    if (s < 0) { s = alive(K_M); kind = K_M; }
    uint8_t want[16], pw[16], pm[16];
    plate(K_W, pw); plate(K_M, pm);
    if (s >= 0 && R(O_PAIR + s) == 0) plate(kind, want);
    else if (s >= 0 || !memcmp(cur, pw, 16) || !memcmp(cur, pm, 16)) { if (!body(want)) return; }
    else return;
    if (!memcmp(cur, want, 16)) return;
    for (int i = 0; i < 16; ++i) cyc_mod_chr_poke((uint16_t)(0x1000 + PLATE * 16 + i), want[i]);
}

/* ---- pickups and drops -------------------------------------------------------------- */
/* 3B:93D7 (LDA $06A1 / CMP #9 / BEQ / INC): X = the tank's slot */
static int on_pickup(uint16_t addr)
{
    (void)addr;
    if (!s_on || cyc_mod_isolated()) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    int k = kind_of(r.x), key = key_of(r.x);
    if (key >= 0 && !got(key) && s_ngot < MM6_TANKS_GOT_MAX) s_got[s_ngot++] = (uint16_t)key;
    if (k != K_W && k != K_M) return 0;
    W(0x06A1, R(0x06A1) - 1);                                       /* MM6's INC puts it back (never 10 here) */
    uint8_t *c = count_of(k);
    if (*c < 9) ++*c;
    return 0;
}
/* 30:8208 (JSR CB28 $41, Y = the item type an enemy drops): a W-tank three
 * times rarer than a 1-up. 30:81F0 drops an item when RNG $DF <= $1F (1 in 8
 * kills) and 8201 picks it by weight (30:8214): the 1-up ($37) is 16/256 of
 * drops, 1 in 128 kills. The W-tank replaces 1 in 45 of the other drops:
 * 15/16 x 1/45 = 1/48 of drops, 1 in 384 kills; the 1-up rate is unchanged.
 * The roll reads $E1:$E2, the LFSR bytes (3E:C88D, $DF-$E2) the item choice
 * doesn't compare. Never while an M-tank is out (one plate tile). */
#define ONE_UP 0x37
static int on_drop(uint16_t addr)
{
    (void)addr;
    if (!s_on || cyc_mod_isolated() || alive(K_M) >= 0) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    if (r.y == ONE_UP || ((unsigned)R(0xE1) << 8 | R(0xE2)) % 45) return 0;
    r.y = ETANK;
    cyc_mod_set_regs(&r);
    return 0;
}

/* ---- savestate ------------------------------------------------------------------------ */
/* 11 bytes, or (newer) + the collected count and 2 bytes per key */
#define SS_LEN 11
static int ss_get(uint8_t *out, int cap)
{
    if (cap < SS_LEN + 1 + 2 * s_ngot) return -1;
    out[11] = s_ngot;
    for (int i = 0; i < s_ngot; ++i) { out[12 + 2 * i] = (uint8_t)s_got[i]; out[13 + 2 * i] = (uint8_t)(s_got[i] >> 8); }
    out[0] = 'T'; out[1] = 1; out[2] = s_w; out[3] = s_m; out[4] = s_equip;
    out[5] = s_r.active; out[6] = s_r.kind; out[7] = s_r.menu; out[8] = s_r.seat; out[9] = s_r.target; out[10] = s_r.clock;
    return SS_LEN + 1 + 2 * s_ngot;
}
static int ss_valid(const uint8_t *in, int len)
{
    return !len || (in && (len == SS_LEN || (len > SS_LEN && in[11] <= MM6_TANKS_GOT_MAX && len == SS_LEN + 1 + 2 * in[11])) && in[0] == 'T' && in[1] == 1 && in[2] <= 9 && in[3] <= 9 && in[4] <= 2 &&
                    in[5] <= 1 && in[6] <= 2 && in[7] <= 1 && in[8] <= 1 && in[10] <= 3);
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    memset(&s_r, 0, sizeof s_r); s_w = s_m = s_equip = 0; s_ngot = 0;
    if (!len) return 1;
    if (len > SS_LEN) { s_ngot = in[11]; for (int i = 0; i < s_ngot; ++i) s_got[i] = (uint16_t)(in[12 + 2 * i] | in[13 + 2 * i] << 8); }
    s_w = in[2]; s_m = in[3]; s_equip = in[4];
    s_r.active = in[5]; s_r.kind = in[6]; s_r.menu = in[7]; s_r.seat = in[8]; s_r.target = in[9]; s_r.clock = in[10];
    return 1;
}

static const char *const k_hooks[] = {"mm6.tank.menu-open", "mm6.tank.menu-press", "mm6.tank.menu-wait", "mm6.tank.freeze",
                                      "mm6.tank.sprites", "mm6.tank.pickup", "mm6.tank.drop"};
void mm6_tanks_enable(int on)
{
    s_on = on != 0;
    s_w = s_m = s_equip = 0; s_ngot = 0;
    memset(&s_r, 0, sizeof s_r);
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i) nes_mod_set_function_hook_enabled(k_hooks[i], s_on);
}
void mm6_tanks_register(void)
{
    nes_mod_register_function_entry_plugin("mm6.tank.menu-open", 0x9366, on_menu_open);
    nes_mod_register_function_entry_plugin("mm6.tank.menu-press", 0x9521, on_menu_press);
    nes_mod_register_function_entry_plugin("mm6.tank.menu-wait", 0x9512, on_menu_wait);
    nes_mod_register_function_entry_plugin("mm6.tank.freeze", 0xE41C, on_freeze);
    nes_mod_register_function_entry_plugin("mm6.tank.sprites", 0xE1E1, on_sprites);
    nes_mod_register_function_entry_plugin("mm6.tank.pickup", 0x93D7, on_pickup);
    nes_mod_register_function_entry_plugin("mm6.tank.drop", 0x8208, on_drop);
    nes_mod_register_savestate_hook("mm6.tanks", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.tanks", ss_valid);
}
