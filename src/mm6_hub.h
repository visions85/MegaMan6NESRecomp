/* [HUB] The boss rematch room (mm6_hub.c): crossover stage MM6X_HUB, reached from the 7th select page. */
#ifndef MM6_HUB_H
#define MM6_HUB_H
#include <stdint.h>
#include <stddef.h>

#define MM6_HUB_RMS 46          /* Robot Masters: 0-37 crossover stages k, 38-45 MM6's stages $51 0-7 */
#define MM6_HUB_SLOTS 47        /* their capsules and the exit */
#define MM6_HUB_FLOORS 4        /* each two pages wide: floor f = pages 2f, 2f + 1 */
#define MM6_HUB_PAGE 7          /* its stage select page */
#define MM6_HUB_BEAM_Y 102      /* slot byte 33: the beam's first floor test (the corridor, row 8) */

/* ---- the stage, built at install from MM6's own data (mm6_crossover.c converts it) ---- */
int mm6_hub_build(const uint8_t *img, size_t size);   /* the cart image (stock banks); 0 = failed */
int mm6_hub_pages(void);
/* cell (x16, y16) of page `page`: tiles TL TR BL BR, palette, MM6 type (0 air, 1 solid, 3 ladder top,
 * 4 ladder); returns 1 for a capsule's glass (a switch cell: alt = its dark tiles, the same type) */
int mm6_hub_cell(int page, int x16, int y16, uint8_t tiles[4], uint8_t *pal, int *type, uint8_t alt[4]);
const uint8_t *mm6_hub_chr(void);
const uint8_t *mm6_hub_palette(void);

/* ---- play ---- */
int mm6_hub_unlocked(void);     /* every Robot Master with a stage beaten, or QA MM6_HUB_OPEN=1 */
int mm6_hub_cleared(void);      /* the room has been cleared (at least once) */
int mm6_hub_won_count(void);
int mm6_hub_rematch(void);      /* a rematch is being played (its boss counts as unbeaten) */
void mm6_hub_enter(void);       /* the select chose the room */
void mm6_hub_leave(void);       /* EXIT STAGE: no rematch pending */
int mm6_hub_take_left(void);    /* EXIT STAGE left the room or a rematch (once): the select shows its page */
/* 3E:CD84 (from mm6_exit.c): 0 = not ours, 1 = handled ($F0 set), 2 = the exit: back to the select */
int mm6_hub_result(void);
void mm6_hub_stage_begin(void); /* 3E:CDC3 (from mm6_exit.c) */
/* save bytes: won mask (46 bits, 6 bytes low first) + flags (bit 0: cleared) */
void mm6_hub_save(uint8_t out[7]);
void mm6_hub_load(const uint8_t in[7]);
void mm6_hub_frame(void);
void mm6_hub_enable(int on);
void mm6_hub_register(void);
#endif
