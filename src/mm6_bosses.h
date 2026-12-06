/* Mega Man 2 Robot Master fights in the converted MM2 stages (mm6_bosses.c). */
#ifndef MM6_BOSSES_H
#define MM6_BOSSES_H
#include <stdint.h>
/* bit k set: crossover boss k beaten (32 bits): MM2 0-7 (heat air wood bubble
 * quick flash metal crash), MM3 8-15 (needle .. shadow), MM4 16-23 (bright
 * toad drill pharaoh ring dust dive skull), MM5 24-31 (gravity wave stone
 * gyro star charge napalm crystal) */
uint32_t mm6_bosses_beaten(void);
void mm6_bosses_set_beaten(uint32_t mask);   /* a loaded save (mm6_save.c) */
void mm6_bosses_register(void);
void mm6_bosses_enable(int on);
#endif
