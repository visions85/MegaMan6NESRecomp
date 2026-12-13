/* Mega Man 4 stages for the crossover (mm6_crossover4.c): the MM4 ROM, its
 * stage layout as MM6 pages / scroll objects, and the per-frame terrain-level
 * runtime (room BG CHR, palettes, palette animation, checkpoints, gimmicks).
 * Private to mm6_crossover.c. */
#ifndef MM6_CROSSOVER4_H
#define MM6_CROSSOVER4_H
#include <stdint.h>

#define M4_MAX_PAGES 32
#define M4_MAX_OBJS 64
/* One MM6 scroll object: (page, x), scroll flags (1 right, 2 left), door (1 A,
 * 2 B, 3 boss room) and exits (MM6 kinds 1 fall, 2 climb, 3 fall back, 4 climb
 * back, 5 right edge) with an explicit page byte (dest, 0xFF = none). */
typedef struct {
    uint8_t page, x, flags, door, n;
    uint8_t kind[6], dest[6];
} M4Obj;
typedef struct {
    int pages;                         /* MM6 pages used */
    int8_t screen[M4_MAX_PAGES];       /* MM4 screen shown on each MM6 page */
    int8_t page_of[64];                /* MM6 page of each MM4 screen, -1 = not converted */
    int8_t section[M4_MAX_PAGES];      /* MM4 section of each page */
    int nobj;
    M4Obj obj[M4_MAX_OBJS];
    int door_page;                     /* page before the corridor (door A in its column 15); [S4] -1: no MM6 doors */
    int cp_trigger[2], cp_start[2];    /* checkpoint pages, -1 none */
    int dropped;                       /* MM4 screens left out (the 32-page limit) */
} M4Layout;

const M4Layout *mm6x4_layout(int s);       /* after mm6x4_build, or NULL */
int mm6x4_build(void);                     /* analyse all 8 stages; 0 when no MM4 ROM */
/* Metatile of MM6 page `page` cell (x16, y16) of MM4 stage s: BG tiles (TL TR
 * BL BR), palette; returns the MM4 collision nibble (attr >> 4), -1 outside. */
int mm6x4_cell(int s, int page, int x16, int y16, uint8_t tiles[4], uint8_t *pal);
/* BG CHR (256 tiles) the stage starts with, and its 16 BG colours (set 0). */
const uint8_t *mm6x4_chr(int s);
const uint8_t *mm6x4_palette(int s);
/* MM6 teleport-in first floor test Y (3F:E092) for a restart page of stage s. */
uint8_t mm6x4_beam_y(int s, int page, int (*solid_top)(int s, int page, int x16, int y16));

void mm6x4_frame(int k);                   /* per frame while crossover stage k (16-23, [S4] 55-62) is chosen */
/* [S4] MM4 stage s's sections as converted (first MM4 screen, screens; 0 = not converted), and the
 * sprite half of a section's CHR as MM4 loads it: the PRG offset of each sprite tile (PPU $1000 +
 * 16 t; 0 = none) and the 8 sprite colours (palettes 2-3, colour 0 first) it brings. 0 = no ROM. */
int mm6x4_sections(int s, uint8_t first[16], uint8_t count[16]);
int mm6x4_sprite_chr(int s, int sect, uint32_t offs[256], uint8_t pal[8]);
/* stage 2's $5B touched: its hidden blocks (switch group 4) appear (the $5B AI calls it) */
void mm6x4_drill_blocks(int k);
/* mm6_crossover.c: 1 when a switch cell of the group is switched (MM6's $0340 bit) */
int mm6x_group_on(int k, int group);
void mm6x4_register(void);
#endif
