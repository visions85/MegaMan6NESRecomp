/* [D3] MM3's shutters on the four Doc stages (crossover 44-47): the first Doc's room (entry and
 * exit), the second Doc's room and the corridor before it.
 *
 * MM3 (fixed camera_room_transition_right, bank $10): at a room change to the right the player
 * at x >= $E5 (the shutter is solid background: without a transition he stops at $E8) starts it,
 * unless the room is the first Doc's ($AA30 + 2) while its Doc lives (slot $1F) or the player
 * is in a victory state. Then, with the game frozen:
 *   - pre-scroll event (bank $10 $8000, Y = $AA31[screen - $AA30] for offsets 0-2, else
 *     $AA39[screen - $AA38]): 4 metatiles (2x2 tiles from the stage's $BB00-$BE00) written
 *     upward from the table's address at $80D3 + Y, one every 4 frames: the shutter opens
 *     (16 frames), sound $1D;
 *   - player x = $E4, the camera scrolls to the next screen;
 *   - post-scroll event (bank $10 $8003, Y = $AA30[offset] for offsets 0-4, else $AA38[...]):
 *     4 single tile columns ($BC00 / $BE00: the right half of the metatile) written downward
 *     from $82B0 + Y's address, one every 4 frames: the shutter behind closes (16 frames).
 * Measured in the MM3 recomp (Doc Gemini, screen 16 -> 17, entered with $F8 = 0): the player
 * reaches $E5 at frame T; the opening writes at T, T+4, T+8, T+12 with nothing else running;
 * the scroll runs T+16 .. T+79 (4 px per frame); the camera settles at T+79; the closing writes
 * at T+80 .. T+92 and the player moves again at T+97.
 *
 * Here: the shutter cells are solid switch cells (SW_SHUT3, mm6_crossover.c); at x >= $E5 the
 * game freezes (3F:E41C's object loop skipped, the draw pass's anim timers held at 3F:E221) for
 * MM3's opening, drawn from MM3's own tables (the player's ROM); then the cells turn to air and
 * the player is put at x $F0, where MM6's own room change scrolls (its speed: 128 frames, not
 * MM3's 64); once the camera has settled on the next page the game freezes again for MM3's
 * closing. The closed shutter behind stays drawn while that page is shown. Leaving the first
 * Doc's room waits for its Doc (en_stage_ram D3_SR_ST 0, no Doc object).
 *
 * State: the savestate record "mm6.boss3d.door" (no NES RAM is free on these stages: the Doc's
 * 16 stage bytes are all used). Trace: MM6_SHUT_TRACE=1. */
#include "mm6_boss3d.h"
#include "mm6_crossover.h"
#include "mm6_crossover4.h"
#include "mm6_enemies.h"
#include "cyc_core.h"
#include "cyc_mod.h"
#include "cyc_ring.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SH_IDLE, SH_OPEN, SH_SCROLL, SH_CLOSE };
enum { SH_VER = 1, NONE = 0xFF, SCROLL_MAX = 400 };
typedef struct { uint8_t ver, st, t, page, y, closed, closed_y; uint16_t wait; } Sh;
static Sh s_sh = {SH_VER, SH_IDLE, 0, NONE, 0, NONE, 0, 0};
static int s_on;   /* hooks enabled (not game state) */

static int trace(void) { static int t = -1; if (t < 0) { const char *e = getenv("MM6_SHUT_TRACE"); t = e && *e == '1'; } return t; }
static uint8_t b10(unsigned a) { return b3w_rd(0x10, a); }
static unsigned stage_of(int k) { return (unsigned)mm6x_mm3_stage(k); }
static uint8_t aa(int k, unsigned a) { return b3w_rd(stage_of(k), a); }

/* MM3's events for the room change from screen s to s + 1 (camera_room_transition_right), -1 none */
static int pre_event(int k, int s)
{
    int b = aa(k, 0xAA30), b2 = aa(k, 0xAA38);
    if (s < b) return -1;
    if (s - b < 3) return aa(k, 0xAA31u + (unsigned)(s - b));
    return s < b2 ? -1 : aa(k, 0xAA39u + (unsigned)(s - b2));
}
static int post_event(int k, int s)
{
    int b = aa(k, 0xAA30), b2 = aa(k, 0xAA38);
    if (s < b) return -1;
    if (s - b < 5) return aa(k, 0xAA30u + (unsigned)(s - b));
    return s <= b2 ? -1 : aa(k, 0xAA38u + (unsigned)(s - b2));
}

/* one step of an event drawn into the nametable showing `page` (pre: a 2x2 metatile; post: the
 * right half, one tile column); `check` only redraws what differs */
static void draw_step(int k, int page, int y, int step, int post)
{
    unsigned base = post ? 0x82B0u : 0x80D3u, mtab = post ? 0x82B2u : 0x80D5u;
    unsigned subt = post ? 0x8341u : 0x8164u, palt = post ? 0x8342u : 0x8165u;
    unsigned a0 = ((unsigned)b10(base + (unsigned)y) << 8 | b10(base + 1u + (unsigned)y)) & 0x3FFu;
    unsigned a = post ? a0 + 0x40u * (unsigned)step : a0 - 0x40u * (unsigned)step;
    int row = (int)(a >> 5) & 31, col = (int)(a & 31);
    unsigned gb = b3w_rd(0, 0xC8B9u + stage_of(k)), mt = b10(mtab + (unsigned)(y + step));
    int sub = b10(subt + (unsigned)y) ^ (step & 1 ? 2 : 0);
    int pal = b10(palt + (unsigned)(y + step)) >> (2 * (sub & 3)) & 3;
    int dp = page - R(0x57);
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800 || dp < 0 || dp > 1 || row > 28) return;
    size_t nt = (size_t)((R(0xFA) + dp) & 1) * 0x400u, off = nt + (size_t)row * 32u + (size_t)col;
    uint8_t t[4] = {b3w_rd(gb, 0xBB00u + mt), b3w_rd(gb, 0xBC00u + mt), b3w_rd(gb, 0xBD00u + mt), b3w_rd(gb, 0xBE00u + mt)};
    if (post) {
        if (ci[off] != t[1]) cyc_mod_ciram_upload(off, &t[1], 1);
        if (ci[off + 32] != t[3]) cyc_mod_ciram_upload(off + 32, &t[3], 1);
    } else if (col < 31) {
        if (ci[off] != t[0] || ci[off + 1] != t[1]) cyc_mod_ciram_upload(off, t, 2);
        if (ci[off + 32] != t[2] || ci[off + 33] != t[3]) cyc_mod_ciram_upload(off + 32, t + 2, 2);
    }
    size_t ao = nt + 0x3C0u + (size_t)(row >> 2) * 8u + (size_t)(col >> 2);
    int sh = ((row & 2) ? 4 : 0) | ((col & 2) ? 2 : 0);
    uint8_t v = (uint8_t)((ci[ao] & ~(3 << sh)) | pal << sh);
    if (v != ci[ao]) cyc_mod_ciram_upload(ao, &v, 1);
}

/* the shutter cells of page p (column 15), switched or not; returns how many */
static int cells(int k, int p, int *idx, int max)
{
    int n = 0;
    for (int y16 = 0; y16 < 15 && n < max; ++y16) {
        int i = mm6_crossover_cell_at(k, p * 256 + 0xF8, y16 * 16 + 8, SW_SHUT3, NULL);
        if (i >= 0) idx[n++] = i;
    }
    return n;
}
static int doc_busy(void)
{
    if (d3_sr()[D3_SR_ST]) return 1;
    for (int s = 8; s <= 0x15; ++s) {
        int t = mm6_enemies_mm3_kind_type(s);
        if (t >= 0x68 && t <= 0x6F && R(O_BANK + s) == 0x39) return 1;
    }
    return 0;
}
static int player_ok(void) { return R(O_TYPE) && (int8_t)R(O_HP) > 0; }

void mm6_boss3d_door_frame(int k)
{
    Sh *S = &s_sh;
    if (!mm6x_is_doc3(k)) { if (S->st != SH_IDLE || S->closed != NONE) { S->st = SH_IDLE; S->closed = NONE; } return; }
    int idx[8], n;
    switch (S->st) {
    case SH_IDLE: {
        int p = R(O_XPAGE);
        /* opened earlier (a restart before the shutter): solid again */
        if (mm6x_group_on(k, SW_SHUT3)) mm6_crossover_unswitch_group(k, SW_SHUT3);
        if (S->closed != NONE) {                          /* the shutter behind: kept drawn on its page */
            if (!player_ok() || R(0x57) != S->closed || p != S->closed) S->closed = NONE;
            else for (int i = 0; i < 4; ++i) draw_step(k, S->closed, S->closed_y, i, 1);
        }
        if (!player_ok() || R(O_X) < 0xE5 || R(0x57) != p || R(0xF9) != 0) break;
        int y = pre_event(k, p);
        if (y < 0 || !cells(k, p, idx, 8)) break;
        if (p == aa(k, 0xAA30) + 2 && doc_busy()) break;   /* the first Doc's room: not while its Doc is there */
        S->st = SH_OPEN; S->t = 0; S->page = (uint8_t)p; S->y = (uint8_t)y; S->closed = NONE;
        SOUND(0x30);                                       /* MM6's shutter sound (MM3 $1D) */
        draw_step(k, p, y, 0, 0);
        if (trace()) fprintf(stderr, "[shutter] %u page %d x %02X: opening (MM3 event %02X)\n", (unsigned)cyc_ring_frame, p, R(O_X), y);
        break;
    }
    case SH_OPEN:
        ++S->t;
        if (S->t < 16 && !(S->t & 3)) draw_step(k, S->page, S->y, S->t >> 2, 0);
        if (S->t == 15) {                                  /* open: air, and MM6's room change at x $F0 */
            n = cells(k, S->page, idx, 8);
            for (int i = 0; i < n; ++i) mm6_crossover_switch(k, idx[i]);
            W(O_X, 0xF0); W(O_XSUB, 0);
            S->st = SH_SCROLL; S->wait = 0;
            if (trace()) fprintf(stderr, "[shutter] %u page %d open, scrolling\n", (unsigned)cyc_ring_frame, S->page);
        }
        break;
    case SH_SCROLL: {
        int q = S->page + 1;
        if (++S->wait > SCROLL_MAX) { S->st = SH_IDLE; break; }
        if (R(0x57) != q || R(0xF9) != 0 || R(O_XPAGE) != q || R(O_TYPE + 0) == 0) break;
        int y = post_event(k, q);
        if (trace()) fprintf(stderr, "[shutter] %u page %d reached after %u frames: closing (MM3 event %02X)\n", (unsigned)cyc_ring_frame, q, S->wait, y);
        n = cells(k, S->page, idx, 8);
        for (int i = 0; i < n; ++i) mm6_crossover_unswitch(k, idx[i]);
        if (R(O_X) < 0x18) { W(O_X, 0x18); W(O_XSUB, 0); }   /* MM3's x after its scroll ($E4 + $34); MM6's leaves $12 */
        if (y < 0) { S->st = SH_IDLE; break; }
        S->st = SH_CLOSE; S->t = 0xFF; S->page = (uint8_t)q; S->y = (uint8_t)y;
        break;
    }
    case SH_CLOSE:
        ++S->t;
        if (S->t == 0) SOUND(0x30);
        if (S->t < 16 && !(S->t & 3)) draw_step(k, S->page, S->y, S->t >> 2, 1);
        if (S->t == 15) {
            S->st = SH_IDLE; S->closed = S->page; S->closed_y = S->y;
            if (trace()) fprintf(stderr, "[shutter] %u page %d closed\n", (unsigned)cyc_ring_frame, S->page);
        }
        break;
    }
}
int mm6_boss3d_door_busy(void) { return s_sh.st == SH_OPEN || s_sh.st == SH_CLOSE; }

/* 3F:E41C from the stage loop (return 3E:CD58): nothing runs while a shutter moves (MM3's door
 * routines yield frames from inside the room change) */
static int on_freeze(uint16_t addr)
{
    (void)addr;
    if (!s_on || cyc_mod_isolated() || !mm6_boss3d_door_busy() || !mm6x_is_doc3(mm6_crossover_current())) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    return R(0x0101 + (r.s & 0xFF)) == 0x58 && R(0x0102 + (r.s & 0xFF)) == 0xCD;
}
static int on_anim(uint16_t addr)                             /* 3F:E221 DEC $0555,x in the draw pass */
{
    (void)addr;
    if (!s_on || cyc_mod_isolated() || !mm6_boss3d_door_busy() || !mm6x_is_doc3(mm6_crossover_current())) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    W(O_ANIM_TIMER + r.x, R(O_ANIM_TIMER + r.x) + 1);
    return 0;
}
static int ss_get(uint8_t *out, int cap)
{
    if (s_sh.st == SH_IDLE && s_sh.closed == NONE) return 0;
    if (cap < (int)sizeof s_sh) return -1;
    memcpy(out, &s_sh, sizeof s_sh);
    return (int)sizeof s_sh;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof s_sh && in[0] == SH_VER); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&s_sh, in, sizeof s_sh);
    else { memset(&s_sh, 0, sizeof s_sh); s_sh.ver = SH_VER; s_sh.page = NONE; s_sh.closed = NONE; }
    return 1;
}
static const char *const k_hooks[] = {"mm6.boss3d.door-freeze", "mm6.boss3d.door-anim"};
void mm6_boss3d_door_enable(int on)
{
    s_on = on;
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i) nes_mod_set_function_hook_enabled(k_hooks[i], on);
}
void mm6_boss3d_door_register(void)
{
    nes_mod_register_savestate_hook("mm6.boss3d.door", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.boss3d.door", ss_valid);
    if (!nes_mod_register_function_entry_plugin(k_hooks[0], 0xE41C, on_freeze) ||
        !nes_mod_register_function_entry_plugin(k_hooks[1], 0xE221, on_anim))
        fprintf(stderr, "[boss3d] door hooks not registered\n");
}
