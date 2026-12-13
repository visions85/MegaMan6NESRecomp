/* [H3] Mega Man 3's Wily 4 (crossover stage MM6X_WILY3_FIRST + 3): the teleporter hub and its eight
 * Robot Master refights, and the Break Man stage's entry from the select (mm6_wily3h.c).
 * MM3_ENDGAME_BOSSES.md 5.4, MM3_ENDGAME_STAGES.md 2.6 / 6.5; the pattern is mm6_wily2.c's Wily 5 hub.
 * Called from mm6_wily3.c (register, enable, its hooks and frame); state: savestate record
 * "mm6.wily3h"; the refight mask ($6E) is mm6_wily3.c's (save byte 28, mm6_wily3_refights). */
#ifndef MM6_WILY3H_H
#define MM6_WILY3H_H
#include <stdint.h>

void mm6_wily3h_register(void);
void mm6_wily3h_enable(int on);
void mm6_wily3h_frame(void);
/* 3E:CD84 (mm6_wily3.c's hook, first): 1 = a Wily 4 teleport was handled (MM6 reloads the stage) */
int mm6_wily3h_result(void);
/* 3E:CE58 for Wily 4: from_select = entered from the stage select (its refight mask is kept) */
void mm6_wily3h_new_stage(int k, int from_select);
/* 3E:CE29 */
void mm6_wily3h_loaded(void);
/* EXIT STAGE: nothing pending (the mask is kept) */
void mm6_wily3h_leave(void);

/* While a refight arena fights: the Robot Master's crossover stage (8-15) whose kinds, boss room
 * CHR and palettes the enemy module uses (mm6_enemies.c stage_now / page_now), and its boss page;
 * its terrain is the arena's (mm6_crossover_mm2_tile); else -1. */
int mm6_wily3h_guest(void);
int mm6_wily3h_guest_page(void);
#endif
