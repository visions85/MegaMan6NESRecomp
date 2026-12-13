/* [S1] Mega Man 1's Wily castle in the crossover: the flow around Wily 1-4 (crossover 63-66, mm6_wily1.c).
 *
 * The MM1 select page's centre cell opens when the six MM1 Robot Masters are beaten: Dr. Wily's intro and the
 * saucer (C1's mm6_scene1.c, optional) before Wily 1, then the stages chain directly as in MM1 (no map, no
 * weapon get), weapon energy carried over, HP full at each stage; after Wily 4 the ending (C1) and the MM1
 * select page with the centre marked cleared. Continue / the centre resume the Wily stage reached (save v14).
 *
 * QA: MM6_WILY1_CLEAR=N clears the stage N frames after it starts; MM6_WILY1_PAGE=P[@F][,P[@F]...] reloads
 * at page P at frame F (default 2); MM6_WILY1_TRACE=1 logs the flow. */
#ifndef MM6_WILY1_H
#define MM6_WILY1_H
#include <stdint.h>

uint8_t mm6_wily1_progress(void);          /* save byte: bits 0-1 the stage reached (Wily 1-4), bit 7 cleared */
void mm6_wily1_set_progress(uint8_t p);
int mm6_wily1_unlocked(void);              /* the six MM1 Robot Masters beaten (and the stages converted) */
int mm6_wily1_cleared(void);
int mm6_wily1_entry_stage(void);           /* the Wily stage the centre enters (63-66) */
int mm6_wily1_cell_stage(int cell);        /* MM1 page cell -> stage: -2 not ours, -1 closed */
uint8_t mm6_wily1_enter(int k);            /* the select chose stage k: the value for $51 */
void mm6_wily1_leave(void);                /* EXIT STAGE: nothing pending */
void mm6_wily1_boss_down(int k);           /* the stage's boss is beaten: clear after MM1's hold */
void mm6_wily1_warp(int k, int page);      /* Wily 4's warp item: beam out, reload at `page` (no life lost) */
/* dispatched from mm6_exit.c's hooks (no hooks of its own): 3E:CD84 the result, 3E:CDC3 a stage loads */
int mm6_wily1_result(void);
void mm6_wily1_stage_begin(void);
void mm6_wily1_frame(uint32_t frame);
void mm6_wily1_enable(int on);
void mm6_wily1_register(void);
#endif
