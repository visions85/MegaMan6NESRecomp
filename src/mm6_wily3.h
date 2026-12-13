/* [S3] Mega Man 3's endgame in the crossover: the flow around its stages (mm6_wily3.c).
 *
 * Stages 44-47 Doc Robot (Needle, Gemini, Spark, Shadow), 48 Break Man, 49-54 Wily 1-6
 * (mm6_crossover.h), played in MM6's stage 0 slot like every crossover stage ($51 = 0):
 *   - the MM3 select page's tiers (mm6_select.c asks mm6_wily3_tier / _cell_stage): the 8 Robot
 *     Masters, then the 4 Doc stages in the corners (all 8 MM3 Robot Masters beaten), then Break Man
 *     in the centre cell (the 4 Docs beaten), then the castle there (Break Man beaten);
 *   - Break Man's win refills every weapon and goes on to the Gamma cutscene and Wily 1; a Wily
 *     stage clear chains to the Wily map (C3's mm6_scene3.c, in MM6's castle-map screen) and the
 *     next Wily stage, weapon energy carried over (HP refilled; mm6_weapons.c asks
 *     mm6_wily3_keep_ammo); Wily 6's clear plays the ending and returns to the MM3 page;
 *   - the castle entered from the select or by CONTINUE refills the weapons (MM3's rules);
 *   - save version 12 (mm6_save.c): Docs and Break Man beaten (mm6_bosses.c bits 44-48), the castle
 *     cleared, the Wily stage reached, Wily 4's refights done.
 * State: the savestate record "mm6.wily3" (no NES RAM claimed). */
#ifndef MM6_WILY3_H
#define MM6_WILY3_H
#include <stdint.h>

void mm6_wily3_register(void);
void mm6_wily3_enable(int on);
void mm6_wily3_frame(void);                    /* once per frame (mm6_crossover_frame) */

/* MM3 select page tier: 0 Robot Masters, 1 Doc stages, 2 Break Man, 3 the castle (Break Man beaten) */
int mm6_wily3_tier(void);
/* the crossover stage of cell 0-8 on the MM3 page at the current tier, -2 = keep the Robot Master's */
int mm6_wily3_cell_stage(int cell);
int mm6_wily3_cleared(void);                   /* Wily 6 cleared */
/* The centre cell was chosen at tier 2 / 3: crossover stage k is chosen (mm6_wily3_entry_stage);
 * returns the value for $51 (the castle-map path, 3F:F193 -> F6CF, instead of the boss intro). */
int mm6_wily3_entry_stage(void);
uint8_t mm6_wily3_enter(int k);
/* The stage about to load is a chained Wily stage: weapon energy is kept (3B:BA3F). */
int mm6_wily3_keep_ammo(void);
/* EXIT STAGE (mm6_exit.c): nothing pending (progress and refights kept). */
void mm6_wily3_leave(void);
/* A stand-in boss (mm6_boss3x_stub.c) of stage k was destroyed: the stage clear follows. */
void mm6_wily3_boss_down(int k);

/* save version 12 (mm6_save.c): bits 0-2 the Wily stage reached (0-5), bit 7 the castle cleared;
 * Wily 4's refight mask */
uint8_t mm6_wily3_progress(void);
void mm6_wily3_set_progress(uint8_t b);
uint8_t mm6_wily3_refights(void);
void mm6_wily3_set_refights(uint8_t m);
#endif
