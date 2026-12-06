/* The weapon's name above Mega Man for a moment after an L/R switch (mm6_host.c).
 *
 * Text: MM6's own menu font, read from the cart at run time: PRG bank $11
 * $9000 + 16 * tile, tiles '0'-'9' $01-$0A, 'A'-'Z' $20-$39, '.' $46 (one
 * plane). Each glyph becomes sprite colour 2 (the weapon's light colour in
 * sprite palette 0) with a colour-1 shadow one pixel down-right.
 *
 * Tiles: lent into sprite tiles $71-$78, the equipped weapon's shot tiles (the
 * switch removed its shots). The name shows for NAME_FRAMES frames, or until
 * the player fires (B) or the stage stops drawing; then $71-$78 get their
 * owners back: Mega Man's form gfxset (3F:96C7 table) and the MM6 weapon's
 * own gfxset over it, as 3E:C95C loads them; a crossover weapon's tiles are
 * re-poked by mm6_weapons.c every frame (3F:E41C) anyway.
 *
 * Drawn at 3F:E1E1 (MM6's sprite draw, before its objects: the name wins the
 * sprite priority), re-poked every frame it shows. A frame's sprites reach
 * the screen up to two frames later (the buffer is DMA'd in a later NMI), so
 * the letters stay in $71-$78 for GAP frames after the last drawn frame
 * before the tiles go back or a new name's letters go in. State: the savestate
 * record "mm6.wname". */
#include "mm6_wname.h"
#include "mm6_proto.h"
#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_runtime.h"
#include "mod_savestate.h"
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define NAME_FRAMES 60
#define FIRST_TILE 0x71
#define MAX_CHARS 8
#define GAP 2

/* name: the letters in $71-$78; timer: frames left to draw it; hold: frames
 * left to keep its letters in $71-$78 undrawn (its last sprites are still on
 * their way, and mm6_weapons.c re-pokes a crossover weapon's tiles every
 * frame); next: a name waiting for hold to end */
typedef struct { char name[MAX_CHARS + 1], next[MAX_CHARS + 1]; uint8_t timer, hold; } Name;
static Name s;

static unsigned prg(unsigned bank, unsigned addr) { return mm6_controls_prg(bank, addr); }
static int font_tile(char c)
{
    if (c >= '0' && c <= '9') return 1 + c - '0';
    if (c >= 'A' && c <= 'Z') return 0x20 + c - 'A';
    return c == '.' ? 0x46 : -1;
}
static void put_glyph(int dst, int t)
{
    uint8_t g[8], lo[8], hi[8];
    for (int y = 0; y < 8; ++y) g[y] = (uint8_t)prg(0x11, 0x9000 + 16 * t + y);
    for (int y = 0; y < 8; ++y) {
        uint8_t shadow = (uint8_t)(y ? g[y - 1] >> 1 : 0);
        hi[y] = g[y];
        lo[y] = (uint8_t)(shadow & ~g[y]);
    }
    for (int y = 0; y < 8; ++y) {
        cyc_mod_chr_poke((uint16_t)(0x1000 + 16 * dst + y), lo[y]);
        cyc_mod_chr_poke((uint16_t)(0x1000 + 16 * dst + 8 + y), hi[y]);
    }
}
/* tile per character (0 = blank), the glyphs into $71.. */
static void poke_name(uint8_t tile[MAX_CHARS])
{
    char seen[MAX_CHARS];
    int n = 0;
    for (int i = 0; s.name[i]; ++i) {
        int t = font_tile(s.name[i]), j;
        if (t < 0) { tile[i] = 0; continue; }
        for (j = 0; j < n && seen[j] != s.name[i]; ++j) {}
        if (j == n) { seen[n] = s.name[i]; put_glyph(FIRST_TILE + n, t); ++n; }
        tile[i] = (uint8_t)(FIRST_TILE + j);
    }
}
/* $71-$78 back to Mega Man's form and the MM6 weapon (3E:C95C descriptors at 37:8000) */
static void copy_gfx(unsigned id)
{
    unsigned d = 0x8000 + 4 * id;
    unsigned count = prg(0x37, d) * 16, dest = prg(0x37, d + 1) * 16, low = prg(0x37, d + 2), flags = prg(0x37, d + 3);
    dest |= (flags & 128) << 5;
    unsigned src = (low | ((flags & 1) << 8)) * 16, bank = (flags & 126) >> 1;
    for (unsigned i = 0; i < count; ++i) {
        unsigned a = dest + i;
        if (a < 0x1000 + 16 * FIRST_TILE || a >= 0x1000 + 16 * (FIRST_TILE + MAX_CHARS)) continue;
        unsigned at = src + i;
        cyc_mod_chr_poke((uint16_t)a, (uint8_t)prg(bank + (at >> 13), 0x8000 + (at & 8191)));
    }
}
static void give_back(void)
{
    unsigned form = R(0x9B), weapon = R(0x0699);
    if (form > 2) form = 0;
    copy_gfx(prg(0x38, 0x96C7 + form));
    if (weapon >= 1 && weapon <= 9) copy_gfx(prg(0x3F, 0xF708 + weapon));
}
static void copy_name(char *dst, const char *src)
{
    memset(dst, 0, MAX_CHARS + 1);
    for (int i = 0; i < MAX_CHARS && src[i]; ++i) dst[i] = src[i] >= 'a' && src[i] <= 'z' ? (char)(src[i] - 32) : src[i];
}
static void stop(void) { if (s.timer) { s.timer = 0; s.hold = GAP; } s.next[0] = 0; }

void mm6_wname_show(const char *name)
{
    if (!name || !*name) { stop(); return; }
    if (s.timer || s.hold) { stop(); copy_name(s.next, name); return; }
    copy_name(s.name, name);
    s.timer = NAME_FRAMES;
}
void mm6_wname_hide(void) { stop(); }

static int on_draw(uint16_t addr)
{
    (void)addr;
    if (cyc_mod_isolated() || (!s.timer && !s.hold)) return 0;
    uint8_t tile[MAX_CHARS];
    if (s.hold) {
        poke_name(tile);
        if (--s.hold) return 0;
        if (!s.next[0]) { give_back(); return 0; }
        memcpy(s.name, s.next, sizeof s.name); s.next[0] = 0;
        s.timer = NAME_FRAMES;
    }
    poke_name(tile);
    if ((R(0x42) & 0x40) || !R(0x03A0) || !--s.timer) { s.timer = 0; s.hold = GAP; return 0; }   /* fired, gone, or done */
    int n = (int)strlen(s.name);
    int px = ((R(0x046F) << 8) | R(0x0486)) - ((R(0x57) << 8) | R(0x56)), py = R(0x04CB);
    int x = px - 4 * n, y = py - 30;
    if (x < 0) x = 0;
    if (x + 8 * n > 256) x = 256 - 8 * n;
    if (y < 8) y = py + 18;                                      /* no room above: below him */
    for (int i = 0; i < n; ++i) {
        if (!tile[i]) continue;
        int o = R(0x8C);
        if (o >= 0xFC) break;
        W(0x0200 + o, y); W(0x0201 + o, tile[i]); W(0x0202 + o, 0); W(0x0203 + o, x + 8 * i);
        W(0x8C, o + 4);
    }
    return 0;
}

static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof s) return -1;
    memcpy(out, &s, sizeof s);
    return sizeof s;
}
static int ss_valid(const uint8_t *in, int len)
{
    if (!len) return 1;
    if (!in || len != (int)sizeof s) return 0;
    Name t; memcpy(&t, in, sizeof t);
    return t.timer <= NAME_FRAMES && !t.name[MAX_CHARS] && !t.next[MAX_CHARS] && t.hold <= GAP;
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&s, in, sizeof s); else memset(&s, 0, sizeof s);
    return 1;
}
void mm6_wname_enable(int on)
{
    if (!on) memset(&s, 0, sizeof s);
    nes_mod_set_function_hook_enabled("mm6.wname.draw", on);
}
NES_MOD_CONSTRUCTOR(register_mm6_wname)
{
    nes_mod_register_function_entry_plugin("mm6.wname.draw", 0xE1E1, on_draw);
    nes_mod_register_savestate_hook("mm6.wname", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.wname", ss_valid);
    nes_mod_set_function_hook_enabled("mm6.wname.draw", 0);
}
