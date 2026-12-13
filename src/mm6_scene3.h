/* MM3's endgame cutscenes (Wily map, Gamma cutscene, ending) in MM6's castle-map screen
 * (mm6_scene3.c, mm6_ending3.c). Assets are read from the MM3 ROM at run time. */
#ifndef MM6_SCENE3_H
#define MM6_SCENE3_H
#include <stdint.h>

#define MM6_SCENE3_GAMMA   1   /* Gamma cutscene (MM3 5.4); as in MM3 it runs on into the Wily map for
                                  Wily 1 (index 0) in the same screen: no separate MAP call after it */
#define MM6_SCENE3_MAP     2   /* Wily map; arg = Wily index 0-5 about to be played */
#define MM6_SCENE3_ENDING  3   /* MM3 ending, then the crossover's stage select (MM3 page): the scene
                                  sets $51 = 0, shows the MM3 page and writes the save itself */

/* Called by the castle flow (mm6_wily3.c). Returns 1 if the scene will play in the castle-map
 * screen MM6 runs next ($F0 = 4 path, as mm6_ending2_begin), 0 if unavailable (no MM3 ROM).
 * After GAMMA / MAP, MM6 leaves the castle map to CD49: the stage in $51 loads (the caller sets
 * $51 to the Wily stage first). After ENDING, MM6's 3E:CDC0 goes to the stage select instead.
 * QA: MM6_SCENE3=map:N | gamma | ending (MM6_SCENE3_AT=frame, default 2400) plays one from a
 * crossover stage (routes x-scene3-*). MM6_SCENE3_DEBUG=1 traces. */
int mm6_scene3_begin(int scene, int arg);

void mm6_scene3_enable(int on);   /* from the crossover install, with MM3 present */
int mm6_scene3_active(void);      /* an MM3 scene is on screen */
/* mm6_scene2.c's hooks ask these first: 3B:BB4C (1 = took the screen over) and
 * 3E:C5F6 from BB51 (1 = a scene frame ran). */
int mm6_scene3_on_map(void);
int mm6_scene3_on_wait(void);
int mm6_scene3_on_select(void);   /* mm6_ending2.c's 3E:CDC0 hook asks first: 1 = to the MM3 select page */
int mm6_scene3_wanted(void);      /* enabled (mm6_scene2.c keeps the shared hooks on for it) */
void mm6_scene3_frame(uint32_t frame);   /* frame_end (mm6_crossover_frame): uploads, QA trigger */
#endif
