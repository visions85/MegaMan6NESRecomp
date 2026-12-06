/* Mega Man 2's, 3's and 4's weapons on more pages of MM6's weapon menu (mm6_weapons.c). */
#ifndef MM6_WEAPONS_H
#define MM6_WEAPONS_H
#include <stdint.h>
int mm6_weapons_build(uint8_t *img, const uint8_t *mm2_prg, const uint8_t *mm3_rom);
int mm6_weapons_aliases(void);
void mm6_weapons_enable(int on);
void mm6_weapons_register(void);
int mm6_weapons_selected(void);               /* weapon 1-42 selected (1-8 MM2, 9-19 MM3, 20-22 MM2 items, 23-32 MM4, 33-42 MM5), else 0 */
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
/* ---- MM5 (weapons 33-42, mm6_wpn5_<name>.c) ----
 * The weapon MM5 boss j (0-7, MM5 stage order: gravity wave stone gyro star
 * charge napalm crystal) gives: 33 + j (33 Gravity Hold, 34 Water Wave, 35
 * Power Stone, 36 Gyro Attack, 37 Star Crash, 38 Charge Kick, 39 Napalm Bomb,
 * 40 Crystal Eye); 41 Super Arrow (with Star Man), 42 Beat (MM5's). */
#define MM6_WEAPONS_MM5_FIRST 33
/* selected MM5 weapon as MM5's weapon id ($32: 1 Water, 2 Gyro, 3 Crystal,
 * 4 Napalm, 5 Super Arrow, 6 Stone, 7 Gravity, 8 Charge, 9 Star, $C Beat),
 * -1 = none (an MM6/MM2/MM3/MM4 weapon or the buster) */
int mm6_weapons_mm5_index(void);
/* MM5 table value (bank w $A800 + type; Beat: bank $0C) of the selected MM5
 * weapon's shot byte ($E0 | n) against MM5 object type mm5_type (bosses
 * included); -1 = not an MM5 weapon shot. RAW value, as MM5's 1C:809D reads it:
 * damage = value & $7F; bit 7: Water Wave / Star Crash = the target is deleted
 * (a projectile); Charge Kick: bit 7 clear = its contact cannot hurt Mega Man
 * during the kick. 0 = deflect (tink) unless the weapon never deflects
 * (Gravity Hold, Charge Kick: no effect; Water Wave: consumed). Hits by
 * Gravity Hold (screen-wide), Charge Kick (contact) and Beat come from the
 * framework with inbox $E1-$EF like any shot, so callers need not care. */
int mm6_weapons_mm5_damage(int mm5_type, uint8_t shot);
/* Gravity Hold killed this MM5 enemy (slot): the enemy code should let it fall
 * upward off screen (MM5 types $C6-$C8, 1D:B119) instead of its normal death;
 * 1 = yes. Valid in the frame of the hit. */
int mm6_weapons_mm5_gravity_kill(int slot);
/* MM5 Beat letter plate j (0-7 = M E G A M A N V, MM5 item sub $79 + j)
 * picked up: remembered (savestate); Beat (weapon 42) is granted once all
 * eight are (j < 0 only re-checks). has_letter: plate j already picked up. */
void mm6_weapons_mm5_letter(int j);
int mm6_weapons_mm5_has_letter(int j);
/* all eight as a mask (bit j = plate j), for mm6_save.c */
int mm6_weapons_mm5_letters(void);
void mm6_weapons_mm5_set_letters(int mask);
/* host controls (mm6_host.c): L/R cycling and the X buster button.
 * busy: switching is not allowed now (Time Stopper, an MM2 item out, Rain
 * Flush running, Gravity Hold's flash, Charge Kick mid-kick).
 * cycle: the next owned $0699 value after `value` in menu order (MM6 cells
 * 0-9, then the crossover pages in the Select order), step +1 / -1, wrapping;
 * MM5 weapons (which all use $0699 = $3E) are named $A0 + j for weapon 33 + j.
 * leave: a crossover weapon is being switched away from (Rush / balloons /
 * Super Arrows removed). equip: select crossover value (as cycle returns it). */
int mm6_weapons_busy(void);
int mm6_weapons_cycle(int value, int step);
void mm6_weapons_leave(void);
int mm6_weapons_equip(int value, int fresh);
/* tanks (mm6_tanks.c): the menu page shown (0 = MM6's), and one refill unit for
 * every owned crossover weapon (and MM6's own while a crossover page shows,
 * whose $0689-$0691 then hold that page); dry = only test; 1 = something to fill */
int mm6_weapons_page(void);
int mm6_weapons_refill_all(int dry);
#endif
