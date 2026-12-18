/* Endings: hold A for 3 seconds to skip.
 *
 * While an ending plays (MM1-MM4's crossover endings, MM5's once it exists, MM6's own), holding A
 * (player 1 or 2, MM6's held buttons $40/$41 bit 7) fills a ring around an A-button icon drawn in the
 * bottom-right corner; after HOLD frames the ending ends the way its own last screen does:
 *   MM1 / MM3 / MM4  the scene host's fin flag: the next frame wait closes the scene, then the stage
 *                    select opens on that game's page (as after START on the last screen)
 *   MM2              mm6_ending2.c's P_END: same
 *   MM5              mm6_scene5_skip_ending (weak: provided by the MM5 ending when it exists)
 *   MM6              the stock ending runs on MM6's main thread (thread 0) from 3E:D1F3 to its
 *                    JMP RESET at 3B:8B60. Thread 0 is parked in the frame wait 3E:C5F6 / C62B with
 *                    Y X A pushed over the JSR's return address (saved S in $29, as mm6_title.c's boot
 *                    skip uses); the skip points that return address at 3B:8B5F (RTS lands on the JMP
 *                    RESET), sets the thread's saved $8000 bank ($34) to $3B and wakes it next frame.
 * A hold only counts if it starts during the ending (A still held from the fight does nothing until
 * released). Releasing A drains the ring quickly instead of emptying it at once.
 *
 * The icon is presentation only: mm6_view.c's compositor calls mm6_skip_draw on top of whatever it
 * presents. Hooks: mm6.skip.ending 3E:D1F3 (shared with mm6.exit.ending; both observe) and
 * mm6.skip.reset 3F:FF70 (RESET: MM6's ending is over). Savestate record mm6.skip.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_runtime.h"
#include "mod_savestate.h"

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))

enum { HOLD = 180, DRAIN = 6 };

int mm6_scene1_skip_ending(int now);       /* mm6_scene1.c: MM1's ending */
int mm6_ending2_skip(int now);             /* mm6_ending2.c: MM2's ending */
int mm6_scene3_skip_ending(int now);       /* mm6_scene3.c: MM3's ending */
int mm6_scene4_skip_ending(int now);       /* mm6_scene4.c: MM4's ending */
int mm6_scene5_skip_ending(int now) __attribute__((weak));   /* MM5's ending, when it exists */
void mm6_view_overlay(int on);             /* mm6_view.c: keep the compositor on for the icon */

typedef struct {
    char magic[4];
    uint8_t mm6_ending;     /* MM6's stock ending runs (3E:D1F3 seen, no RESET since) */
    uint8_t armed;          /* A was up at some point during this ending */
    uint16_t hold;          /* frames of A held, 0..HOLD */
} Skip;
static Skip S;
static int s_on, s_visible;

static int mm6_skippable(int now)
{
    if (!S.mm6_ending) return 0;
    if (!now) return 1;
    if (R(0x21) != 1 || R(0x34) != 0x3B) return 0;                 /* thread 0 parked in the ending (bank 3B) */
    const uint8_t sp = R(0x29);
    W(0x0100 | (uint8_t)(sp + 4), 0x5F);                            /* return to 3B:8B5F: RTS -> 8B60 JMP RESET */
    W(0x0100 | (uint8_t)(sp + 5), 0x8B);
    W(0x34, 0x3B);                                                  /* thread 0's $8000 bank */
    W(0x25, 1);                                                     /* wake next frame */
    S.mm6_ending = 0;
    return 1;
}

static int skippable(int now)
{
    if (mm6_scene1_skip_ending(now)) return 1;
    if (mm6_ending2_skip(now)) return 1;
    if (mm6_scene3_skip_ending(now)) return 1;
    if (mm6_scene4_skip_ending(now)) return 1;
    if (mm6_scene5_skip_ending && mm6_scene5_skip_ending(now)) return 1;
    return mm6_skippable(now);
}

static void set_visible(int v)
{
    if (v == s_visible) return;
    s_visible = v;
    mm6_view_overlay(v);
}

void mm6_skip_frame(void)
{
    if (!s_on || cyc_mod_isolated() || !skippable(0)) {
        S.armed = 0; S.hold = 0;
        set_visible(0);
        return;
    }
    const int a = ((R(0x40) | R(0x41)) & 0x80) != 0;
    if (!a) {
        S.armed = 1;
        S.hold = S.hold > DRAIN ? (uint16_t)(S.hold - DRAIN) : 0;
    } else if (S.armed && (S.hold < HOLD ? ++S.hold : S.hold) >= HOLD && skippable(1)) {
        if (getenv("MM6_SKIP_DEBUG")) fprintf(stderr, "[skip] ending skipped\n");   /* else: again next frame */
        S.armed = 0; S.hold = 0;
    }
    set_visible(S.hold > 0);
}

/* ---- the icon ---------------------------------------------------------------------------------- */
int mm6_skip_visible(void) { return s_visible && S.hold > 0; }

static void px(uint32_t *out, int width, int x, int y, uint32_t c)
{
    if (x >= 0 && x < width && y >= 0 && y < 240) out[y * width + x] = c;
}

/* 3x5 letters for "SKIP" and the A glyph (5x7) */
static const uint8_t k_font[4][5] = {
    {7, 4, 7, 1, 7},                         /* S */
    {5, 5, 6, 5, 5},                         /* K */
    {7, 2, 2, 2, 7},                         /* I */
    {6, 5, 6, 4, 4},                         /* P */
};
static const uint8_t k_a[7] = {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11};

void mm6_skip_draw(uint32_t *out, int width, int height, int origin)
{
    if (!mm6_skip_visible() || height != 240) return;
    const uint32_t black = 0xFF000000u, white = 0xFFFCFCFCu, grey = 0xFF606060u, red = 0xFFD82800u,
                   dark = 0xFF881400u, fill = 0xFFFCE0A8u;
    const int cx = origin + 236, cy = 212, ro = 11, ri = 8;   /* ring: radius 8..11 around the button */
    const float done = (float)S.hold / HOLD;
    for (int y = -ro - 1; y <= ro + 1; ++y)
        for (int x = -ro - 1; x <= ro + 1; ++x) {
            const int d2 = x * x + y * y;
            if (d2 > (ro + 1) * (ro + 1) - ro) continue;
            uint32_t c = black;                                       /* 1 px outline */
            if (d2 <= ro * ro - ro / 2 && d2 >= (ri - 1) * (ri - 1)) {
                /* angle clockwise from 12 o'clock, 0..1 */
                float a = 0.0f;
                {
                    /* atan2 without libm: octant-wise approximation is enough for a ring this small */
                    float fx = (float)x + 0.5f, fy = (float)y + 0.5f, ax = fx < 0 ? -fx : fx, ay = fy < 0 ? -fy : fy;
                    float t = ax > ay ? ay / ax : ax / ay;
                    float r = t * (0.7853982f + 0.273f * (1.0f - t));   /* atan(t), t in 0..1 */
                    if (ay > ax) r = 1.5707963f - r;                    /* angle from the +x axis, 0..pi/2 */
                    /* clockwise from up: up = -y */
                    if (fx >= 0 && fy < 0) a = 1.5707963f - r;          /* top right */
                    else if (fx >= 0) a = 1.5707963f + r;               /* bottom right */
                    else if (fy >= 0) a = 4.712389f - r;                /* bottom left */
                    else a = 4.712389f + r;                             /* top left */
                    a /= 6.2831853f;
                }
                c = a < done ? fill : grey;
            } else if (d2 < (ri - 1) * (ri - 1)) {
                c = d2 >= (ri - 2) * (ri - 2) ? dark : red;            /* the button */
            }
            px(out, width, cx + x, cy + y, c);
        }
    for (int r = 0; r < 7; ++r)                                         /* A */
        for (int b = 0; b < 5; ++b)
            if (k_a[r] >> (4 - b) & 1) px(out, width, cx - 2 + b, cy - 3 + r, white);
    const int tx = cx - ro - 18, ty = cy - 2;                           /* SKIP, shadowed */
    for (int l = 0; l < 4; ++l)
        for (int r = 0; r < 5; ++r)
            for (int b = 0; b < 3; ++b)
                if (k_font[l][r] >> (2 - b) & 1) {
                    px(out, width, tx + l * 4 + b + 1, ty + r + 1, black);
                    px(out, width, tx + l * 4 + b, ty + r, white);
                }
}

/* ---- hooks ------------------------------------------------------------------------------------- */
static int on_ending(uint16_t addr)
{
    (void)addr;
    if (!cyc_mod_isolated()) { S.mm6_ending = 1; S.armed = 0; S.hold = 0; }
    if (getenv("MM6_SKIP_DEBUG")) fprintf(stderr, "[skip] MM6 ending starts\n");
    return 0;
}
static int on_reset(uint16_t addr)
{
    (void)addr;
    S.mm6_ending = 0;
    return 0;
}

static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S) return -1;
    memcpy(S.magic, "M6K1", 4);
    memcpy(out, &S, sizeof S);
    return (int)sizeof S;
}
static int ss_valid(const uint8_t *in, int len)
{
    if (!len) return 1;
    if (!in || len != (int)sizeof S) return 0;
    Skip n;
    memcpy(&n, in, sizeof n);
    return !memcmp(n.magic, "M6K1", 4) && n.mm6_ending <= 1 && n.armed <= 1 && n.hold <= HOLD;
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&S, in, sizeof S); else memset(&S, 0, sizeof S);
    return 1;
}

static const char *const k_hooks[] = {"mm6.skip.ending", "mm6.skip.reset"};
void mm6_skip_enable(int on)
{
    s_on = on != 0;
    memset(&S, 0, sizeof S);
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i) nes_mod_set_function_hook_enabled(k_hooks[i], s_on);
    set_visible(0);
}
NES_MOD_CONSTRUCTOR(register_mm6_skip)
{
    nes_mod_register_function_entry_plugin("mm6.skip.ending", 0xD1F3, on_ending);
    nes_mod_register_function_entry_plugin("mm6.skip.reset", 0xFF70, on_reset);
    nes_mod_register_savestate_hook("mm6.skip", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.skip", ss_valid);
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i) nes_mod_set_function_hook_enabled(k_hooks[i], 0);
}
