/* W-tanks and M-tanks beside MM6's E-tanks (mm6_tanks.c). */
#ifndef MM6_TANKS_H
#define MM6_TANKS_H
#include <stdint.h>
void mm6_tanks_register(void);
void mm6_tanks_enable(int on);
/* counts (0-9) for mm6_save.c */
int mm6_tanks_w(void);
int mm6_tanks_m(void);
void mm6_tanks_set_counts(int w, int m);
/* placed tanks (E, W, M) collected in this game: keys for mm6_save.c */
#define MM6_TANKS_GOT_MAX 128
int mm6_tanks_collected(uint16_t *out, int cap);
void mm6_tanks_set_collected(const uint16_t *keys, int n);
/* host: the Use-tank button (CYC_GAME_Z) for seat, called from the 924D dispatch */
void mm6_tanks_button(int seat);
int mm6_tanks_busy(void);                     /* an in-play refill freezes the game */
/* host frame end: the W / M plate tile */
void mm6_tanks_frame(void);
/* crossover list builder: placed tank kind (0 none / E, 1 W, 2 M) of a source object,
 * and the final MM6 list index n of stage `stage` that got it */
int mm6_tanks_placed(int stage, int index, uint8_t type, uint8_t sub);
void mm6_tanks_list(int stage, int n, int kind);
#endif
