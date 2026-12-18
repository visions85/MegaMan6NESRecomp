/* [G1] MM5 player poses in scenes: see mm6_pose5.h. Drawing as MM5's F:E08F (mm6_scene5.c draw() is the
 * transcription this follows; the player's anim bank is $12 / $13 as mm6_jetski5.c reads it).
 *
 * Tiles: a frame record names its CHR-ROM 1 KB bank (record byte 0, MM5's E165 puts it in sprite slot $EC) and
 * tile numbers 0-63 in it. MM6's player body tiles $20-$43 (36 tiles, sprite table $1000) hold them while a pose
 * shows: slot i holds (bank, tile) map[i]. A frame first reuses the slots that already hold its tiles, then takes
 * slots no sprite of the OAM on screen uses (the PPU's OAM, cyc_ppu_oam(): MM6's $0200 buffer is partly rewritten
 * before 3F:E1E1), so a picture never shows a tile that changed under it. When the pose ends MM6's own
 * tiles come back from the form gfxset (3F:96C7 / 37:8000 descriptors, as 3E:C95C), the same way: slots on screen
 * wait a frame; MM6's sprite stays hidden until all are back (one frame without a player sprite at the end). */
#include "mm6_pose5.h"
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mm6_proto.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include "cyc_core.h"
#include <stdio.h>
#include <stdlib.h>
#include "cyc_ring.h"
#include <string.h>

#define TILE0 0x20
#define NSLOT 36

typedef struct {
    uint8_t ver, anim, phase, timer;
    uint8_t behind, stage, on, pad;
    uint64_t dirty;                 /* slots holding MM5 tiles (MM6's not given back yet) */
    uint16_t map[NSLOT];            /* (bank << 6 | tile) + 1, 0 = MM6's own */
} Pose;
static Pose s;

static const uint8_t *m5(void) { return en_mm5(); }
static uint8_t ab(unsigned addr)                         /* anim bank $12 ($8000-$9FFF) / $13 ($A000-$BFFF) */
{
    return m5()[(addr < 0xA000 ? 0x12u : 0x13u) * 0x2000u + (addr & 0x1FFFu)];
}

void mm6_pose5_set(int anim)
{
    anim &= 0xFF;
    s.ver = 1;
    if (!anim) { s.anim = 0; s.on = 0; return; }
    s.anim = (uint8_t)anim; s.phase = 0; s.timer = 0; s.on = 1;
    s.stage = (uint8_t)mm6_crossover_current();
}
void mm6_pose5_show(int anim) { if ((anim & 0xFF) != s.anim || !s.on) mm6_pose5_set(anim); }
int mm6_pose5_anim(void) { return s.on ? s.anim : 0; }
int mm6_pose5_phase(void) { return s.phase & 0x7F; }
int mm6_pose5_timer(void) { return s.timer; }
void mm6_pose5_behind(int on) { s.behind = on ? 1 : 0; }

/* tiles of the OAM on screen (the PPU's OAM: what the last DMA gave it) */
static uint64_t on_screen(void)
{
    const uint8_t *oam = cyc_ppu_oam();
    uint64_t m = 0;
    if (!oam) return ~0ull;
    for (int i = 0; i < 64; ++i) {
        int t = oam[4 * i + 1] - TILE0;
        if (oam[4 * i] < 0xEF && t >= 0 && t < NSLOT) m |= 1ull << t;
    }
    return m;
}
static int trace(void) { static int t = -1; if (t < 0) t = getenv("MM6_POSE5_TRACE") != NULL; return t; }   /* QA */
static void put_mm5(int slot, unsigned key)              /* key = bank << 6 | tile */
{
    if (trace()) fprintf(stderr, "[pose5] frame %u slot %d <- bank %u tile %u\n", (unsigned)cyc_ring_frame, slot, key >> 6, key & 63u);
    const uint8_t *src = m5() + 0x40000u + (key >> 6) * 0x400u + (key & 63u) * 16u;
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    uint16_t at = (uint16_t)(0x1000 + (TILE0 + slot) * 16);
    if (!chr || len < 0x2000 || memcmp(chr + at, src, 16))
        for (int b = 0; b < 16; ++b) cyc_mod_chr_poke((uint16_t)(at + b), src[b]);
    s.map[slot] = (uint16_t)(key + 1);
    s.dirty |= 1ull << slot;
}
static uint8_t prg6(unsigned bank, unsigned addr) { return (uint8_t)mm6_controls_prg(bank, addr); }
static void give_back(uint64_t busy)                     /* MM6's tiles into the free dirty slots */
{
    uint64_t want = s.dirty & ~busy;
    if (!want) return;
    unsigned form = R(0x9B);
    if (form > 2) form = 0;
    unsigned d = 0x8000 + 4 * prg6(0x38, 0x96C7 + form);
    unsigned count = prg6(0x37, d) * 16u, dest = prg6(0x37, d + 1) * 16u, low = prg6(0x37, d + 2), flags = prg6(0x37, d + 3);
    dest |= (flags & 128) << 5;
    unsigned src = (low | ((flags & 1) << 8)) * 16, bank = (flags & 126) >> 1;
    for (unsigned i = 0; i < count; ++i) {
        unsigned a = dest + i;
        if (a < 0x1000 + 16u * TILE0 || a >= 0x1000 + 16u * (TILE0 + NSLOT)) continue;
        int sl = (int)((a - 0x1000) / 16u) - TILE0;
        if (!(want >> sl & 1)) continue;
        unsigned at = src + i;
        cyc_mod_chr_poke((uint16_t)a, prg6(bank + (at >> 13), 0x8000 + (at & 8191)));
    }
    for (int sl = 0; sl < NSLOT; ++sl) if (want >> sl & 1) s.map[sl] = 0;
    s.dirty &= ~want;
}

/* the frame record of the current phase (advancing the timer as E08F does); 0 = nothing to draw */
static unsigned frame_rec(void)
{
    unsigned d = ab(0x8600u + s.anim) | ab(0x8700u + s.anim) << 8;
    if (d < 0x8000 || d >= 0xC000) return 0;
    uint8_t h = ab(d), last = h & 0x7F;
    uint8_t t = s.timer++;
    if (t == ab(d + 1)) {
        s.timer = 0;
        uint8_t ph = s.phase & 0x7F;
        s.phase++;
        if (ph == last) s.phase = 0;
    }
    uint8_t id = ab(d + 2 + (s.phase & 0x7Fu));
    if (!id) return 0;
    unsigned lo = h & 0x80 ? 0x8100 : 0x8000;
    unsigned rec = ab(lo + id) | ab(lo + 0x200 + id) << 8;
    return rec >= 0x8000 && rec < 0xC000 ? rec : 0;
}

static void draw(unsigned rec, uint64_t busy)
{
    unsigned bank = ab(rec);
    int n = ab(rec + 1) + 1, pos = ab(rec + 2);
    unsigned pp = ab(0x8400u + (unsigned)pos) | ab(0x8500u + (unsigned)pos) << 8;
    int right = (R(O_FLAGS) & 0x40) != 0;
    int sx = (R(O_XPAGE) << 8 | R(O_X)) - (R(0x57) << 8 | R(0xF7)), sy = R(O_Y) - R(0xF9);
    if (R(O_YPAGE) || sx < 0 || sx > 255) return;
    /* the slots of this frame's tiles */
    int slot_of[64];
    uint64_t used = 0;
    for (int i = 0; i < n && i < 64; ++i) {
        unsigned key = (bank & 0xFFu) << 6 | (ab(rec + 3 + 2 * (unsigned)i) & 63u);
        int sl = -1;
        for (int j = 0; j < NSLOT; ++j) if (s.map[j] == key + 1) { sl = j; break; }
        if (sl < 0)
            for (int j = 0; j < NSLOT; ++j)
                if (!(busy >> j & 1) && !(used >> j & 1) && !(s.map[j] && (s.map[j] - 1) == key)) {
                    int taken = 0;                              /* a slot this frame already gave another tile */
                    for (int k = 0; k < i; ++k) if (slot_of[k] == j) { taken = 1; break; }
                    if (!taken) { sl = j; put_mm5(j, key); break; }
                }
        slot_of[i] = sl;
        if (sl >= 0) used |= 1ull << sl;
    }
    for (int i = 0; i < n && i < 64; ++i) {
        if (slot_of[i] < 0) continue;
        int at = ab(rec + 4 + 2 * (unsigned)i);
        int dy = (int8_t)ab(pp + 2 * (unsigned)i), dx = (int8_t)ab(pp + 2 * (unsigned)i + 1);
        int x = right ? sx - 8 - dx : sx + dx, y = sy + dy;
        if (x < 0 || x > 255 || y < 0 || y >= 240) continue;
        int o = R(0x8C);
        if (o >= 0xFC) return;
        W(0x0200 + o, y); W(0x0201 + o, TILE0 + slot_of[i]);
        W(0x0202 + o, (at & 0xE3) ^ (right ? 0x40 : 0) ^ (s.behind ? 0x20 : 0)); W(0x0203 + o, x);
        W(0x8C, o + 4);
    }
}

/* 3F:E1E1: the object sprite pass starts ($8C = the OAM index after the HUD) */
static int on_draw(uint16_t a)
{
    (void)a;
    if (cyc_mod_isolated() || !m5()) return 0;
    if (s.on && (!R(O_TYPE) || mm6_crossover_current() != s.stage)) s.on = 0, s.anim = 0;
    if (!s.on && !s.dirty) return 0;
    uint64_t busy = on_screen();
    if (trace()) fprintf(stderr, "[pose5] frame %u anim $%02X phase %d busy %09llx dirty %09llx 8C %02X\n", (unsigned)cyc_ring_frame,
                         s.anim, s.phase, (unsigned long long)busy, (unsigned long long)s.dirty, R(0x8C));
    if (!s.on) {                                    /* ending: MM6's tiles back, its sprite hidden till all are */
        give_back(busy);
        if (s.dirty) W(O_FLAGS, R(O_FLAGS) | 1);
        return 0;
    }
    if (R(O_FLAGS) & 1) { frame_rec(); return 0; }   /* MM6's blink: not drawn this frame */
    W(O_FLAGS, R(O_FLAGS) | 1);                     /* MM6's own sprite hidden (its update clears the bit) */
    unsigned rec = frame_rec();
    if (rec) draw(rec, busy);
    return 0;
}

static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof s) return -1;
    s.ver = 1;
    memcpy(out, &s, sizeof s);
    return (int)sizeof s;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof s && in[0] == 1); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&s, in, sizeof s); else memset(&s, 0, sizeof s);
    return 1;
}

__attribute__((constructor)) static void pose5_register(void)
{
    if (!nes_mod_register_function_entry_plugin("mm6.pose5.draw", 0xE1E1, on_draw) ||
        !nes_mod_set_function_hook_enabled("mm6.pose5.draw", 1))
        fprintf(stderr, "[pose5] hook mm6.pose5.draw not registered\n");
    nes_mod_register_savestate_hook("mm6.pose5", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.pose5", ss_valid);
}
