/* [H5] Mega Man 5's Wily 3 (crossover stage MM6X_WILY5X_FIRST + 2 = 74, MM5 stage $0E): the teleporter pads,
 * the hub, the eight Robot Master refights and the exit pad to the Wily Press room (mm6_wily5h.c).
 * MM5_ENDGAME_STAGES.md 2.7 / 6.5; the pattern is H4's mm6_wily4h.c, the arena flow the rematch room's
 * (mm6_hub.c): the arenas are not converted into Wily 3 (S5), so a refight loads the Robot Master's own stage
 * (24-31) at its boss room and comes back.
 * Called from mm6_wily5.c (register, enable, leave, the CD84 result, the CDC3 load, the frame), mm6_exit.c
 * (code_now: a refight counts as Wily 3 for EXIT STAGE's energy), mm6_bosses.c (F523: the refight boss is
 * fought though beaten) and mm6_crossover4.c's object-pass hook (mm6_wily5h_sprites).
 * State: savestate record "mm6.wily5h"; the refight mask is mm6_wily5.c's (save v16, MM5's $6B: bit
 * F:$F2B2[screen & 7] = arena screen 8 + i = hub pad 1 + i). */
#ifndef MM6_WILY5H_H
#define MM6_WILY5H_H
#include <stdint.h>

void mm6_wily5h_register(void);
void mm6_wily5h_enable(int on);
void mm6_wily5h_frame(void);
void mm6_wily5h_sprites(void);        /* 3F:E27A: the pads' lights, the return orb */
/* 3E:CD84 (first in mm6_wily5_result): 0 = not ours; 1 = handled (MM6 goes on with $F0: 2 reloads) */
int mm6_wily5h_result(void);
void mm6_wily5h_stage_begin(void);    /* 3E:CDC3 */
void mm6_wily5h_leave(void);          /* EXIT STAGE: nothing pending (the mask is kept) */
/* a refight runs: the Robot Master's stage (24-31) loaded for it, else -1 */
int mm6_wily5h_refight(void);
/* mm6_crossover.c mm4_beam: the teleport's first floor test Y while a pad's landing runs on stage k (the
 * floor under the landing point, which may be above the page's usual one), else -1 */
int mm6_wily5h_beam_y(int k);
/* [G2] 3E:DA11 (mm6_layer4.c on_probe): the open exit capsule's solid cells (MM5's 0B:$812C overrides); 1 = solid */
int mm6_wily5h_probe(void);
#endif
