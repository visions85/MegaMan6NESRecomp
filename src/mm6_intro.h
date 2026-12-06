/* MM6 boss intro for the Mega Man 2, 3, 4 and 5 bosses (crossover stages in MM6's
 * stage 0 slot): the boss's own intro animation, colors and a text block in
 * MM6's format. See tools/crossover/portraits/MM6_INTRO_NOTES.md. */
#ifndef MM6_INTRO_H
#define MM6_INTRO_H
#include <stdint.h>

/* Called from the crossover install with the whole cartridge image (stock +
 * appended banks), the validated MM2 PRG, MM3 PRG+CHR and MM4 PRG (any may be
 * NULL; kept alive by the caller); MM5's PRG+CHR comes from mm6_crossover_mm5().
 * Writes a boss-show sprite bank pair per boss into the appended region, the MM2
 * text blocks into bank $3D's free space and the MM3-MM5 ones into their bank pairs; text_ptr[k] receives the CPU address the
 * intro reads boss k's block at ($A000-$BFFF window), 0 when there is none.
 * Returns 0 when neither game's intro could be built. */
int mm6_intro_build(uint8_t *img, const uint8_t *mm2_prg, const uint8_t *mm3_rom, const uint8_t *mm4_prg,
                    uint16_t text_ptr[32]);
/* On every stage choice (crossover stage k, -1 = stock): an MM3-MM5 boss's text
 * is read through a window in bank $3D; MM4 and MM5 share the sprite bank
 * aliases $D0-$DF, re-pointed here when the game changes. */
void mm6_intro_choose(int k);
/* After the image is applied: point the sprite bank aliases at the banks. */
int mm6_intro_aliases(void);
void mm6_intro_register(void);
void mm6_intro_enable(int on);
#endif
