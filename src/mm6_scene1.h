/* MM1's Wily Castle cutscenes in the crossover: the entry points S1's castle flow (mm6_wily1.c) and the
 * select page (mm6_select.c) call.
 *
 * COORDINATION NOTE (S1, 2026-12-12): S1 wrote this header first so both sides agree on the names.
 * Worker C1 owns the .c side: src/mm6_scene1.c (the Wily box on the MM1 select page, the Dr. Wily intro,
 * the saucer pick-up) and src/mm6_ending1.c/.h (MM1's ending), and may add to this header, but please
 * keep these names and contracts (or change mm6_wily1.c / mm6_select.c with them). mm6_wily1.c and
 * mm6_select.c call every function below through weak declarations, so the flow builds and runs before
 * (or without) C1's files: the strong definitions in mm6_scene1.c replace them at link time.
 *
 * Scenes play in MM6's castle-map screen, as MM3's / MM4's (mm6_scene4.h): the flow sets $51 to the
 * castle-map value ($0C) and $F0 = 4 after a 1 return (or returns $0C to the select page's START path);
 * MM6 runs F6CF (the scene plays there through mm6_scene2.c's 3B:BB4C / 3E:C5F6 hooks, which C1 extends
 * with mm6_scene1_on_map / _on_wait as C4 did), then CD49 loads the stage the flow chose
 * (mm6_crossover_choose) unless the scene went to the select page itself (the ending). MM1 has no castle
 * map: the only scenes are the intro + saucer before Wily 1 and the ending after Wily 4. */
#ifndef MM6_SCENE1_H
#define MM6_SCENE1_H
#include <stdint.h>

#define MM6_SCENE1_INTRO  1   /* the Dr. Wily "boss intro" (406 f, MM1_WILY_STAGES.md 5.2) and, as in MM1, on
                                 into the saucer pick-up (680 f, 5.3) in the same screen: no separate SAUCER
                                 call after it; then Wily 1 loads (the stage the flow chose) */
#define MM6_SCENE1_SAUCER 2   /* the saucer pick-up alone (QA / a scene worker's own use) */
#define MM6_SCENE1_ENDING 3   /* MM1's ending (5.7: clouds, text pages, the walk home with cameos and credits,
                                 "PRESENTED BY", START), then the crossover's MM1 select page: the scene sets
                                 $51 = 0, shows the MM1 page (mm6_select_show_game(1)) and writes the save
                                 itself (the flow marked the castle cleared before) */

/* Returns 1 if the scene will play in the castle-map screen MM6 runs next, 0 if unavailable
 * (then the flow loads the next stage at once / returns to the select page). */
int mm6_scene1_begin(int scene, int arg);
int mm6_scene1_active(void);         /* an MM1 scene is on screen (1) */

/* The MM1 select page's centre cell (mm6_select.c draws the page and asks these while it does).
 * state: 0 = closed (fewer than the 6 MM1 Robot Masters beaten), 1 = open (MM1's Wily box),
 * 2 = the castle has been cleared (mark beaten).
 *   mm6_scene1_centre_draw: draw the cell's still picture for that state (MM1's Wily box: frame tiles
 *     6:$BE1B, Wily's face 6:$BE3F, attributes; BG tiles of the centre cell and/or sprites); return 1
 *     if drawn, 0 = the select writes its text ("DR.WILY" / "CLEAR") instead; state -1 = put MM6's
 *     centre tiles back (another page is shown).
 *   mm6_scene1_centre_sprites: called each select frame on the MM1 page with the centre open (hide
 *     MM6's centre face sprites, draw sprite parts of the box). */
int mm6_scene1_centre_draw(int state);
void mm6_scene1_centre_sprites(void);
int mm6_select_centre_ids(uint8_t ids[4][4]);   /* [C1] the centre cell's tile ids for a picture (no shared blanks) */

/* Host side (mm6_scene1.c): mm6_scene2.c's hooks 3B:BB4C / 3E:C5F6 and mm6_ending2.c's 3E:CDC0 ask these
 * after MM3's / MM4's (1 = took the screen over / a scene frame ran / to the MM1 select page);
 * mm6_crossover.c enables the module (MM1 ROM present) and calls mm6_scene1_frame at frame_end. */
int mm6_scene1_on_map(void);
int mm6_scene1_on_wait(void);
int mm6_scene1_on_select(void);
int mm6_scene1_wanted(void);
void mm6_scene1_enable(int on);
void mm6_scene1_frame(uint32_t frame);
void mm6_scene1_register(void);
#endif
