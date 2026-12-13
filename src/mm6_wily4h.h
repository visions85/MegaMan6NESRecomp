/* [H4] Mega Man 4's Wily 3 (crossover stage MM6X_WILY4_FIRST + 2): the screen-5 pad, the teleporter
 * hub and its eight Robot Master refights, the bridge and the exit pad to the Wily Machine room
 * (mm6_wily4h.c). MM4_ENDGAME_STAGES.md 2.6 / 6.5, MM4_ENDGAME_BOSSES.md (warp); the pattern is
 * H3's mm6_wily3h.c. Called from mm6_wily4.c (register, enable, its hooks and frame), from
 * mm6_crossover4.c's sprite-pass hook (mm6_wily4h_sprites) and the converter (mm6_wily4h_bridge_cell).
 * State: savestate record "mm6.wily4h"; the refight mask is mm6_wily4.c's (save byte 31, MM4's $AC:
 * bit i = hub pad i, as MM4 sets it). */
#ifndef MM6_WILY4H_H
#define MM6_WILY4H_H
#include <stdint.h>

void mm6_wily4h_register(void);
void mm6_wily4h_enable(int on);
void mm6_wily4h_frame(void);
/* 3E:CD84 (mm6_wily4.c's hook, first): 1 = a pad's teleport was handled (MM6 reloads the stage) */
int mm6_wily4h_result(void);
void mm6_wily4h_new_stage(int k);     /* 3E:CE58 */
void mm6_wily4h_loaded(void);         /* 3E:CE29 */
void mm6_wily4h_leave(void);          /* EXIT STAGE: nothing pending (the mask is kept) */
/* the object pass ended (3F:E27A, mm6_crossover4.c on_split): the pads' lights and MM4's
 * behind-BG zones (3C: L_8B38) */
void mm6_wily4h_sprites(void);
/* converter (mm6_crossover.c mm4_switch_kind): 1 = cell (x16, y16) of Wily 3's page `page` is one of
 * the hub's bridge cells (fixed $D696: solid once all eight refights are won) */
int mm6_wily4h_bridge_cell(int page, int x16, int y16);

/* While a refight arena fights: the Robot Master's crossover stage (16-23) whose kinds, boss room
 * CHR and sprite colours the enemy module uses (mm6_enemies.c stage_now / page_now), his boss page;
 * his terrain is the arena's (mm6_crossover_mm2_tile, en4_coll); else -1. */
int mm6_wily4h_guest(void);
int mm6_wily4h_section(int page);     /* MM4's section of a Wily 3 page from the hub on (palette sets), -1 */
int mm6_wily4h_warped(void);          /* the load came by a pad: the palette is the section's set */
int mm6_wily4h_guest_page(void);
#endif
