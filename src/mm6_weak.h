/* Robot Master weakness chart: every boss (crossover 0-37: 0-31 MM2-MM5, 32-37 MM1;
 * MM6's own 38-45) is weak
 * to one weapon of each Mega Man game (mm6_weak.c). */
#ifndef MM6_WEAK_H
#define MM6_WEAK_H
#include <stdint.h>

enum { MM6_WEAK_BOSSES = 46, MM6_WEAK_MM6 = 38 };   /* MM6's bosses: 38 + MM6 boss index ($063D) */

/* the boss's pick for game g (1-6): MM1-MM5 the mm6_weapons.c weapon number (MM1 43-48
 * Cutter Arm Ice Bomb Fire Thunder: not ownable yet), MM6 the MM6 weapon id 5-C */
int mm6_weak_pick(int boss, int g);
/* themed damage of a hit (inbox byte v) on crossover boss `stage` (0-37) when the hit
 * is that boss's pick from another game, else -1 (the boss's own game: its tables) */
int mm6_weak_hit(int stage, uint8_t v);
/* MM6's boss table entry for id E (31:9A45 + 16 * row + $E) with weapon k selected */
uint8_t mm6_weak_mm6_entry(int row, int k);
/* Time Stopper on crossover boss `stage`: frames per HP drained, 0 = none */
int mm6_weak_time_drain(int stage);
/* Flash Stopper freezes crossover boss `stage` (its MM4 pick, outside MM4) */
int mm6_weak_flash_freezes(int stage);

#endif
