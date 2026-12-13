/* MM2's ending in MM6's castle-map screen, then back to the stage select (mm6_ending2.c). */
#ifndef MM6_ENDING2_H
#define MM6_ENDING2_H
void mm6_ending2_enable(int on);   /* from mm6_scene2_enable */
/* Wily 6 was cleared (mm6_wily2.c at 3E:CD84): 1 = the ending will play in the castle-map screen
 * MM6 runs next ($F0 = 4); 0 = not available (no MM2 ROM). */
int mm6_ending2_begin(void);
/* mm6_scene2.c's hooks ask these first: 3B:BB4C (1 = the ending took the screen over) and
 * 3E:C5F6 from BB51 (1 = an ending frame ran). */
int mm6_ending2_on_map(void);
int mm6_ending2_on_wait(void);
int mm6_ending2_active(void);      /* the ending is on screen */
#endif
