/* Mega Man 2 Robot Master fights in the converted MM2 stages (mm6_bosses.c). */
#ifndef MM6_BOSSES_H
#define MM6_BOSSES_H
/* bit k set: crossover boss k beaten (24 bits): MM2 0-7 (heat air wood bubble
 * quick flash metal crash), MM3 8-15 (needle .. shadow), MM4 16-23 (bright
 * toad drill pharaoh ring dust dive skull) */
int mm6_bosses_beaten(void);
void mm6_bosses_set_beaten(int mask);   /* a loaded save (mm6_save.c) */
void mm6_bosses_register(void);
void mm6_bosses_enable(int on);
#endif
