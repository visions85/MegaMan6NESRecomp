/* Title screen logo: MEGA MAN "VI" becomes MEGA MAN "NES REMIX".
 *
 * Hook (shared with mm6.save.title, both observe only):
 *   3E:CEB3  the title menu, every frame
 *
 * When the title's nametable shows the stock VI (rows 12-17, columns 13-19, tiles $61-$7F) and the
 * VI's tiles are still loaded in CHR RAM, the VI is cleared and the NES REMIX strip
 * (src/mm6_title_logo.h, from tools/crossover/title/gen_title_logo.py) is drawn into the same tile
 * numbers, on the two rows under MEGA MAN, in the VI's palette (BG palette 2). Once replaced the
 * VI pattern is gone, so later frames do nothing until the title is drawn again. The four letter tiles
 * the NEW GAME / CONTINUE menu borrows (mm6_save.c picks the highest tiles the nametable does not show)
 * are never among $61-$7C: the strip uses those itself.
 *
 * Boot screens (mm6_title_frame, every frame end): START or A skips the copyright screen and the
 * CAPCOM logo. Both run on MM6's main thread (thread 0: status $21, wait counter $25, saved S $29),
 * parked by the frame wait 3E:C5F6 / one-frame yield 3E:C62B, which push A, X, Y over the JSR's
 * return address. While the thread waits ($21 = 1) that return address tells where it is:
 *   $CCE0  copyright wait (3E:CCDE, 120 frames); next comes JSR $D04E (logo), then JSR $F2AA (title)
 *   $D074 / $D088 / $D09A  the logo's waits (3E:D04E)
 * A press there makes the thread resume next frame ($25 = 1) at $D09D, the logo's own tail (fade out,
 * $03A0 = 0, RTS); from the copyright screen a second return address ($CCE3) is slipped under it so that
 * RTS goes on to the title, as if the logo had played. Nothing is kept between frames. Headless runs
 * (QA routes, which press START during the boot screens) skip nothing unless MM6_BOOT_SKIP=1.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cyc_mod.h"
#include "cyc_core.h"
#include "mod_function_hooks.h"
#include "mm6_title_logo.h"

#define VI_ROW 12
#define VI_COL 13
static const uint8_t k_vi[6][7] = {
    {0x61, 0x62, 0x62, 0x62, 0x62, 0x62, 0x63},
    {0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A},
    {0x6B, 0x6C, 0x6D, 0x6E, 0x6F, 0x70, 0x00},
    {0x00, 0x71, 0x72, 0x73, 0x74, 0x70, 0x00},
    {0x00, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A},
    {0x00, 0x7B, 0x7C, 0x7D, 0x7E, 0x7C, 0x7F},
};
/* CHR of tile $62 (the VI's top edge) as the title loads it */
static const uint8_t k_vi_62[16] = {0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF,
                                    0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00};

static int on_title(uint16_t addr)
{
    (void)addr;
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x400) return 0;
    for (int r = 0; r < 6; ++r)
        if (memcmp(ci + (VI_ROW + r) * 32 + VI_COL, k_vi[r], 7)) return 0;
    size_t chr_len = 0;
    const uint8_t *chr = cyc_chr_ram(&chr_len);                    /* CHR still the title's (not mid-load) */
    if (!chr || chr_len < 0x1000 || memcmp(chr + 0x62 * 16, k_vi_62, 16)) return 0;

    for (int t = 0; t < MM6_LOGO_TILES; ++t)
        for (int i = 0; i < 16; ++i)
            cyc_mod_chr_poke((uint16_t)((MM6_LOGO_FIRST_TILE + t) * 16 + i), k_logo_chr[t][i]);
    static const uint8_t blank[7] = {0};
    for (int r = 0; r < 6; ++r) cyc_mod_ciram_upload((size_t)(VI_ROW + r) * 32 + VI_COL, blank, 7);
    for (int r = 0; r < 2; ++r)
        cyc_mod_ciram_upload((size_t)(MM6_LOGO_ROW + r) * 32 + MM6_LOGO_COL, k_logo_nt[r], MM6_LOGO_COLS);
    /* palette 2 for the strip: attribute row 3 (tile rows 12-15), top quadrants of columns 8-11 and 20-23
     * (12-19 are already palette 2; the bottom quadrants of 20-23 hold the moon, palette 0) */
    const size_t attr = 0x3C0 + 3 * 8;
    const uint8_t a2 = (uint8_t)((ci[attr + 2] & 0xF0) | 0x0A), a5 = (uint8_t)((ci[attr + 5] & 0xF0) | 0x0A);
    cyc_mod_ciram_upload(attr + 2, &a2, 1);
    cyc_mod_ciram_upload(attr + 5, &a5, 1);
    return 0;
}

static int s_on;
void mm6_title_frame(void)
{
    if (!s_on || cyc_mod_peek(0x0021) != 1 || !(cyc_mod_peek(0x0042) & 0x90)) return;   /* START or A */
    const uint16_t sp = (uint16_t)(0x0100 | cyc_mod_peek(0x0029));
    const uint16_t ret = (uint16_t)(cyc_mod_peek((uint16_t)(0x0100 | ((sp + 4) & 0xFF))) |
                                    cyc_mod_peek((uint16_t)(0x0100 | ((sp + 5) & 0xFF))) << 8);
    const uint16_t tail = 0xD09D - 1;                                  /* RTS lands on the logo's fade out */
    if (ret == 0xCCE0) {                                               /* copyright: Y X A ret -> Y X A tail CCE3 */
        const uint8_t s0 = (uint8_t)(sp - 0x100), s1 = (uint8_t)(s0 - 2);
        for (int i = 1; i <= 3; ++i) cyc_mod_poke((uint16_t)(0x0100 | (uint8_t)(s1 + i)), cyc_mod_peek((uint16_t)(0x0100 | (uint8_t)(s0 + i))));
        cyc_mod_poke((uint16_t)(0x0100 | (uint8_t)(s1 + 4)), (uint8_t)tail);
        cyc_mod_poke((uint16_t)(0x0100 | (uint8_t)(s1 + 5)), (uint8_t)(tail >> 8));
        cyc_mod_poke((uint16_t)(0x0100 | (uint8_t)(s1 + 6)), 0xE3);   /* after JSR $D04E: JSR $F2AA (title) */
        cyc_mod_poke((uint16_t)(0x0100 | (uint8_t)(s1 + 7)), 0xCC);
        cyc_mod_poke(0x0029, s1);
    } else if (ret == 0xD074 || ret == 0xD088 || ret == 0xD09A) {     /* CAPCOM logo */
        cyc_mod_poke((uint16_t)(0x0100 | ((sp + 4) & 0xFF)), (uint8_t)tail);
        cyc_mod_poke((uint16_t)(0x0100 | ((sp + 5) & 0xFF)), (uint8_t)(tail >> 8));
    } else return;
    cyc_mod_poke(0x0025, 1);                                           /* wake next frame */
    cyc_mod_poke(0x0042, 0);                                           /* the press is used up */
}

static const char *const k_hooks[] = {"mm6.title.logo"};
void mm6_skip_enable(int on);   /* mm6_skip.c: hold A to skip an ending */
void mm6_title_enable(int on)
{
    mm6_skip_enable(on);
    s_on = on && (!cyc_mod_headless() || getenv("MM6_BOOT_SKIP"));
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i) nes_mod_set_function_hook_enabled(k_hooks[i], on);
}
void mm6_title_register(void)
{
    if (!nes_mod_register_function_entry_plugin("mm6.title.logo", 0xCEB3, on_title))
        fprintf(stderr, "[title] hook mm6.title.logo not registered\n");
}
