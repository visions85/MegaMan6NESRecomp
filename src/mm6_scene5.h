/* MM5's endgame cutscenes in the crossover (mm6_scene5.c, mm6_ending5.c; worker C5 owns these files).
 * Design: tools/crossover/mm5/WILY5_DESIGN.md "Cutscenes"; research MM5_ENDGAME_STAGES.md section 5.
 *
 * Scenes in MM6's castle-map screen (as mm6_scene4_begin): the castle flow (S5's mm6_wily5.c) calls
 * mm6_scene5_begin(scene, arg) and, on a 1 return, sets MM6 $F0 = 4 (and $51 to the stage MM6's CD49
 * loads after the scene, as for MM4's castle). MM6 runs F6CF (castle map: the scene plays there),
 * then CD49 loads the stage the flow chose, unless the scene went to the select page itself (ending).
 * A 0 return means the scene is unavailable (no MM5 ROM, module off): the flow loads the stage at once. */
#ifndef MM6_SCENE5_H
#define MM6_SCENE5_H
#include <stdint.h>

#include "mm6_wily5.h"   /* [S5] the scene ids MM6_SCENE5_DARK_MAP 1 / REVEAL 2 / WILY_MAP 3 / ENDING 4 */
/* DARK_MAP (MM5 17:L9272), arg = the Dark Man stage about to be played (0-3; MM5's $6F low nibble =
 *   (1 << arg) - 1). Every visit, as MM5: two 256-frame holds and the lightning, then the path.
 * REVEAL (17:L9331: three typed messages, the saucer, the castle scroll): as MM5 it runs on into the
 *   Wily map before Wily 1 in the same screen (no separate WILY_MAP call after it).
 * WILY_MAP (17:L92CD), arg = the Wily stage about to be played (0-3; $6F = $0F | ((1 << arg) - 1) << 4).
 * ENDING (bank $0E $A000, mm6_ending5.c), then the crossover's MM5 select page: the scene sets $51 = 0,
 *   shows the MM5 page (mm6_select_show_game(5)) and writes the save. A held 3 s skips it (mm6_skip.c,
 *   mm6_scene5_skip_ending); START on its last screen, or 600 frames there, ends it. */

int mm6_scene5_begin(int scene, int arg);
int mm6_scene5_active(void);       /* an MM5 scene is on screen (1) */
int mm6_scene5_skip_ending(int now);   /* mm6_skip.c: the ending plays (1); now = 1 ends it */

/* The MM5 select page's centre cell (MM6's select draws the page; these are asked while it does).
 * state: 0 = closed (fewer than the 8 MM5 Robot Masters): MM5's own centre, Mega Man's face;
 * 1 = open (Dark Man's face, MM5 17:$8E8F / $8EB1; Mega Man's until S5's flash is seen, flag 0x40 of
 * mm6_wily5_flags, as MM5 shows it before L8AF1); 2 = the castle cleared (Dark Man's face too:
 * MM5 has no later picture); -1 = another page is drawn (MM6's own centre tiles back).
 *   mm6_scene5_centre_draw: draws the picture into the page's centre cell (BG tiles; MM6's centre
 *     tile ids, each 16x16 block fitted to one of the page's BG palettes); 1 drawn, 0 not (then the
 *     select writes its text instead).
 *   mm6_scene5_flash_frame: MM5's centre flash (17:L8AF1: 16 backdrop flashes, xor $3F, 2 frames
 *     each), then Dark Man's face. Call once per select frame with t = 0, 1, 2, ... (t lives in the
 *     flow's savestate record) the first time the centre opens: 1 while it plays (ignore input), 0 when
 *     done (the flow then marks the reveal seen in its save). A pure function of t.
 *   mm6_scene5_centre_sprites: each select frame on the MM5 page (after MM6's sprites are injected):
 *     hides MM6's own centre face sprites, as mm6_scene4_centre_sprites. */
int mm6_scene5_centre_draw(int state);
int mm6_scene5_flash_frame(int t);
void mm6_scene5_centre_sprites(void);

/* [C5] host side: mm6_scene2.c's hooks 3B:BB4C / 3E:C5F6 and mm6_ending2.c's 3E:CDC0 ask these after
 * the other games' (1 = took the screen over / a scene frame ran / to the MM5 select page);
 * mm6_crossover.c enables the module (MM5 ROM present) and calls mm6_scene5_frame at frame_end.
 * QA: MM6_SCENE5=dmap:N | reveal | wmap:N | ending (MM6_SCENE5_AT=frame, default 2400) plays one from
 * a crossover stage (routes x-scene5-*); MM6_SCENE5_DEBUG=1 traces; MM6_SCENE5_OFF=1 turns it off. */
int mm6_scene5_on_map(void);
int mm6_scene5_on_wait(void);
int mm6_scene5_on_select(void);
int mm6_scene5_wanted(void);
void mm6_scene5_enable(int on);
void mm6_scene5_frame(uint32_t frame);
#endif
