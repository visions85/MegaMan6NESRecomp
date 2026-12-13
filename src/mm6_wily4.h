/* [S4] Mega Man 4's endgame in the crossover: the flow around its stages (mm6_wily4.c).
 *
 * Stages 55-58 Cossack 1-4, 59-62 Wily 1-4 (mm6_crossover.h), played in MM6's stage 0 slot like every
 * crossover stage ($51 = 0):
 *   - the MM4 select page's centre cell (mm6_select.c asks mm6_wily4_unlocked / _cell_stage): open once
 *     the 8 MM4 Robot Masters are beaten; the first time it opens MM4's reveal plays there (C4's
 *     mm6_scene4_reveal_frame); choosing it enters the castle stage reached (Cossack 1 at first, again
 *     after the castle is cleared) through the Cossack / Wily map (mm6_scene4_begin);
 *   - a clear chains: Cossack 1-3 -> Cossack map -> the next; Cossack 4 -> the saucer scene (it runs on
 *     into the Wily map) -> Wily 1; Wily 1-3 -> Wily map -> the next; Wily 4 -> the castle cleared, the
 *     ending (mm6_ending4.c, back on the MM4 page with the centre marked beaten);
 *   - MM4's energy rule: HP and every owned weapon refilled at each stage entry and continue (3B:BA3F
 *     runs on every castle entry: no energy kept);
 *   - game over / CONTINUE / EXIT STAGE: the centre resumes the stage reached; the Wily 3 refight mask
 *     is kept (MM4 clears its $AC);
 *   - save version 13 (mm6_save.c): the castle stages cleared (MM4's $AA bits: Cossack 1-4 bits 0-3, Wily
 *     1-4 bits 4-7), the stage reached / reveal seen / castle cleared, the Wily 3 refight mask.
 * State: the savestate record "mm6.wily4" (no NES RAM claimed). QA: MM6_WILY4_CLEAR=N forces the clear
 * N frames after a castle stage starts (deaths do not reset the count); MM6_WILY4_PAGE=P[@F][,P[@F]...] reloads the castle stage at page P
 * at frame F (default 2) of that count, then at the next P at its F, ... (no life lost;
 * Wily 3's hub is page 9: the pads are H4's); MM6_WILY4_TRACE=1 traces. */
#ifndef MM6_WILY4_H
#define MM6_WILY4_H
#include <stdint.h>

void mm6_wily4_register(void);
void mm6_wily4_enable(int on);
void mm6_wily4_frame(void);                    /* once per frame (mm6_crossover_frame) */

int mm6_wily4_unlocked(void);                  /* the 8 MM4 Robot Masters beaten and Cossack 1 converted */
int mm6_wily4_cleared(void);                   /* Wily 4 cleared (the ending seen) */
/* the crossover stage of MM4 page cell 0-8: the centre's (the stage reached) when open, -1 closed;
 * -2 = keep the Robot Master's */
int mm6_wily4_cell_stage(int cell);
int mm6_wily4_entry_stage(void);
/* The centre was chosen and crossover stage k is chosen: returns the value for $51 (the castle-map
 * path, 3F:F193 -> F6CF, where the Cossack / Wily map scene plays). */
uint8_t mm6_wily4_enter(int k);
/* The select page asks every frame while the MM4 page shows: 1 = the reveal is playing (input ignored). */
int mm6_wily4_reveal_step(void);
/* EXIT STAGE (mm6_exit.c): nothing pending (progress and refights kept). */
void mm6_wily4_leave(void);
/* A stand-in boss (mm6_boss4x_stub.c) of stage k was destroyed: the stage clear follows (90 frames). */
void mm6_wily4_boss_down(int k);

/* save version 13 (mm6_save.c): stages cleared ($AA bits), flags (bits 0-2 stage reached 0-7, bit 6
 * reveal seen, bit 7 castle cleared), Wily 3's refight mask (MM4's $AC: bit i = hub pad i, 35:$A7E7 order; [H4] cleared by the Wily 3 clear, as MM4) */
uint8_t mm6_wily4_beaten(void);
uint8_t mm6_wily4_flags(void);
uint8_t mm6_wily4_refights(void);
void mm6_wily4_set(uint8_t beaten, uint8_t flags, uint8_t refights);
void mm6_wily4_set_refights(uint8_t m);       /* H4: a refight won */
#endif
