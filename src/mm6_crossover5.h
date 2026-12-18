/* Mega Man 5 stages for the crossover (mm6_crossover5.c): the MM5 ROM, its
 * stage layout as MM6 pages / scroll objects, and the per-frame terrain-level
 * runtime (room BG CHR from CHR-ROM, palette records, palette and CHR
 * animation, checkpoints, foreground cells). Private to mm6_crossover.c.
 * MM5 runs MM4's engine and stage format at other addresses, so the layout
 * uses mm6_crossover4.h's page / scroll object types. */
#ifndef MM6_CROSSOVER5_H
#define MM6_CROSSOVER5_H
#include <stdint.h>
#include "mm6_crossover4.h"

#define MM5_PRG_SIZE 0x40000u
#define MM5_CHR_SIZE 0x40000u

const M4Layout *mm6x5_layout(int s);       /* after mm6x5_build, or NULL */
int mm6x5_build(void);                     /* analyse all 16 stages ([S5] 8-15 the castle); 0 when no MM5 ROM */
const uint8_t *mm6_crossover_mm5(void);    /* 256 KB PRG then 256 KB CHR-ROM, or NULL */
/* Metatile of MM6 page `page` cell (x16, y16) of MM5 stage s: BG tiles (TL TR
 * BL BR), palette; returns the MM5 collision nibble (attr >> 4), -1 outside. */
int mm6x5_cell(int s, int page, int x16, int y16, uint8_t tiles[4], uint8_t *pal);
/* [S5] the same by MM5 screen (any screen of the stage, converted or not), and the bank its blocks,
 * metatiles, tiles and attributes come from (F:$D4C2[s]; Wily 3's arenas F:$D793[screen]); -1 none */
int mm6x5_screen_cell(int s, int screen, int x16, int y16, uint8_t tiles[4], uint8_t *pal);
int mm6x5_block_bank(int s, int screen);
/* BG CHR (256 tiles: R0 then R1 of the stage start) and its 16 BG colours. */
const uint8_t *mm6x5_chr(int s);
const uint8_t *mm6x5_palette(int s);
/* MM5 boss doors: the top Y of MM6's 4 door cells in column 15 (the cell above
 * MM5's 3 shutter cells), and the first row of MM5's shutter cells. */
int mm6x5_door_top(int s);
int mm6x5_door_row(int s);
/* MM6 teleport-in first floor test Y (3F:E092) for a restart page of stage s (MM5 stage 0-15). */
uint8_t mm6x5_beam_y(int s, int page, int (*solid_top)(int s, int page, int x16, int y16));

void mm6x5_frame(int k);                   /* per frame while crossover stage k (24-31, [S5] 68-75) is chosen */
void mm6x5_sprites(void);                  /* the object pass ended (mm6_crossover4.c on_split): foreground cells */
void mm6x5_register(void);
void mm6x5_bg_row(int k, int row, const uint8_t c[3]);
int mm6x5_bg_chr(int k, int r0, int r1, int chr_prog);   /* [W5b] boss code's BG CHR banks / CHR-anim program (< 0 keep) */
int mm6x5_bg_anim(int k, int row, int prog);            /* [W5b] a BG palette-animation program on a row (0 = off) */   /* an AI's BG palette row, colours 1-3 (k 24-31, 68-75); c NULL = the room's own back */
#endif
