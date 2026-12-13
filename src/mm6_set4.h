/* [H4] Mega Man 4's castle set pieces and castle-only enemies (mm6_set4.c): Cossack 1's snow line,
 * deep snow and snow mounds, Cossack 3's autoscroll, Wily 1's beam platforms ($C3), and the AIs of
 * the enemies only the castle places. */
#ifndef MM6_SET4_H
#define MM6_SET4_H
#include <stdint.h>
void mm6_set4_register(void);
void mm6_set4_frame(void);              /* once per frame (mm6_wily4h_frame) */
void mm6_set4_sprites(uint16_t addr);   /* the object pass ended (3F:E27A / E283, mm6_crossover4.c on_split) */
int mm6_set4_cam(void);                 /* 38:8C09 (MM6's camera follow, mm6_jetski5.c's hook): -1 not ours, else its return */
void mm6_set4_cam_end(void);            /* 38:8EF7 */
#endif
