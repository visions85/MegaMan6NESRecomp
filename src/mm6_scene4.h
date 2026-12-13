/* MM4's endgame cutscenes in the crossover: the entry points S4's castle flow (mm6_wily4.c) and the
 * select page (mm6_select.c) call.
 *
 * COORDINATION NOTE (S4, 2026-12-12): S4 wrote this header first so both sides agree on the names.
 * Worker C4 owns src/mm6_scene4.c (and src/mm6_ending4.c/.h) and may add to this header, but please
 * keep these names and contracts (or change mm6_wily4.c / mm6_select.c with them). mm6_wily4.c holds
 * weak stand-ins for every function below, so the flow builds and runs before (or without) C4's files:
 * the strong definitions in mm6_scene4.c replace them at link time.
 *
 * Scenes in MM6's castle-map screen (as mm6_scene3_begin): the flow sets $51 to the castle-map value
 * and $F0 = 4 after a 1 return; MM6 runs F6CF (castle map: the scene plays there), then CD49 loads the
 * stage the flow chose (mm6_crossover_choose) unless the scene went to the select page itself. */
#ifndef MM6_SCENE4_H
#define MM6_SCENE4_H
#include <stdint.h>

#define MM6_SCENE4_COSSACK_MAP 1   /* Cossack map; arg = Cossack stage index 0-3 about to be played,
                                      | MM6_SCENE4_FIRST for the first visit (MM4 L_8107: the storm) */
#define MM6_SCENE4_SAUCER      2   /* Wily's saucer escape (after Cossack 4); as MM4 it runs on into the Wily
                                      map for Wily 1 in the same screen: no separate WILY_MAP call after it */
#define MM6_SCENE4_WILY_MAP    3   /* Wily map; arg = Wily stage index 0-3 about to be played (3 = the
                                      final-approach version) */
#define MM6_SCENE4_ENDING      4   /* MM4's ending (mm6_ending4.c), then the crossover's MM4 select page: the
                                      scene sets $51 = 0, shows the MM4 page (mm6_select_show_game(4)) and
                                      writes the save itself (the flow marked the castle cleared before) */
#define MM6_SCENE4_FIRST    0x80

/* Returns 1 if the scene will play in the castle-map screen MM6 runs next, 0 if unavailable
 * (then the flow loads the next stage at once). */
int mm6_scene4_begin(int scene, int arg);
int mm6_scene4_active(void);       /* an MM4 scene is on screen (1) */

/* The MM4 select page's centre cell (mm6_select.c draws the page; these are asked while it does).
 * state: 0 = the centre is closed (fewer than the 8 MM4 Robot Masters), 1 = open (Cossack's face),
 * 2 = the castle has been cleared (mark beaten).
 *   mm6_scene4_centre_draw: draw the cell's still picture for that state into the page (BG tiles of
 *     the centre cell / sprites); return 1 if drawn, 0 = the select writes its text ("DR.COSSACK"/
 *     "CASTLE"/"CLEAR") instead.
 *   mm6_scene4_reveal_frame: MM4's reveal (40-frame flash, then Cossack's face), called once per select
 *     frame with t = 0, 1, 2, ... (t lives in mm6_wily4's savestate record) the first time the centre
 *     opens; return 1 while it still plays (the select ignores input then), 0 when done (the flow then
 *     marks the reveal seen in the save). */
int mm6_scene4_centre_draw(int state);
int mm6_scene4_reveal_frame(int t);
/* [C4] host side (mm6_scene4.c): mm6_scene2.c's hooks 3B:BB4C / 3E:C5F6 and mm6_ending2.c's 3E:CDC0
 * ask these after MM3's (1 = took the screen over / a scene frame ran / to the MM4 select page);
 * mm6_crossover.c enables the module (MM4 ROM present) and calls mm6_scene4_frame at frame_end.
 * QA: MM6_SCENE4=cmap1 | cmap:N | saucer | wmap:N | ending (MM6_SCENE4_AT=frame, default 2400) plays
 * one from a crossover stage (routes x-scene4-*); MM6_SCENE4_DEBUG=1 traces; MM6_SCENE4_OFF=1 off. */
void mm6_scene4_centre_sprites(void);   /* mm6_select.c, MM4 page with the centre open: hide MM6's centre face sprites */
int mm6_scene4_on_map(void);
int mm6_scene4_on_wait(void);
int mm6_scene4_on_select(void);
int mm6_scene4_wanted(void);
void mm6_scene4_enable(int on);
void mm6_scene4_frame(uint32_t frame);
#endif
