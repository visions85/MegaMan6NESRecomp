/* Mega Man 2's, 3's and 4's weapons on more pages of MM6's weapon menu (mm6_weapons.c). */
#ifndef MM6_WEAPONS_H
#define MM6_WEAPONS_H
#include <stdint.h>
int mm6_weapons_build(uint8_t *img, const uint8_t *mm2_prg, const uint8_t *mm3_rom);
int mm6_weapons_aliases(void);
void mm6_weapons_enable(int on);
void mm6_weapons_register(void);
int mm6_weapons_selected(void);               /* weapon 1-32 selected (1-8 MM2, 9-19 MM3, 20-22 MM2 items, 23-32 MM4), else 0 */
int mm6_weapons_freezes(int slot);            /* Time Stopper: object in that slot is stopped */
void mm6_weapons_grant(int k);                /* weapon k: full energy (owned) */
const char *mm6_weapons_name(int k);          /* menu name of weapon k (1-19), NULL without its ROM */
void mm6_weapons_get(int k);                  /* MM6's weapon-get screen will show weapon k */
/* MM2 damage (difficult) of the selected MM2 weapon's shot byte against an MM2
 * enemy type (boss < 0) or MM2 boss id 0-13; -1 = not an MM2 weapon shot */
int mm6_weapons_mm2_damage(int mm2_type, int boss, uint8_t shot);
/* MM3 table damage of the selected MM3 weapon's shot byte against an MM3 enemy
 * (global id); 0 tink, $58 Spark freeze, -1 = not an MM3 weapon shot */
int mm6_weapons_mm3_damage(int mm3_type, uint8_t shot);
/* selected MM3 weapon as an index into an MM3 boss's damage row (P GE NE HA MA
 * TO SN SP SH; Rush = 0, the buster), -1 = none */
int mm6_weapons_mm3_index(void);
/* MM4 table damage (bank $20 | id, $B700 + type) of the selected MM4 weapon's
 * shot byte ($E0 | n) against MM4 entity type mm4_type (bosses included);
 * -1 = not an MM4 weapon shot. Flash Stopper's shots are buster pellets: the
 * buster table. A full Pharaoh Shot (nibble 3) is x 3. Skull Barrier values
 * >= $80 mean "the enemy is deleted" (projectiles), as MM4. Rain Flush hits
 * come from the framework (inbox $E2, once per rain) and use this too. */
int mm6_weapons_mm4_damage(int mm4_type, uint8_t shot);
/* selected MM4 weapon as MM4's weapon id (4 Rain, 5 Wire, 6 Balloon, 7 Dive,
 * 8 Ring, 9 Drill, A Dust, B Pharaoh, C Flash, D Skull), -1 = none */
int mm6_weapons_mm4_index(void);
/* MM4 Skull Barrier (weapon 30): 1 when it is out and its 44 x 44 box overlaps
 * the box centred on world (x, y) with half sizes hw, hh; brk = 1 also removes it */
int mm6_weapons_barrier_touches(int x, int y, int hw, int hh, int brk);
/* MM4 Rain Flush's drops shown for `frames` frames (Toad Man's rain; MM4 $013A),
 * whatever weapon is selected (mm6_wpn4_rain.c) */
void mm6_wpn4_rain_show(int frames);
/* the weapon MM4 boss j (0-7, MM4 stage order) gives: 23 + j */
#define MM6_WEAPONS_MM4_FIRST 23
#endif
