/* Mega Man 2's, 3's, 4's, 5's and 1's weapons on more pages of MM6's weapon menu (mm6_weapons.c). */
#ifndef MM6_WEAPONS_H
#define MM6_WEAPONS_H
#include <stdint.h>
int mm6_weapons_build(uint8_t *img, const uint8_t *mm2_prg, const uint8_t *mm3_rom);
int mm6_weapons_aliases(void);
void mm6_weapons_enable(int on);
void mm6_weapons_register(void);
int mm6_weapons_selected(void);               /* weapon 1-49 selected (1-8 MM2, 9-19 MM3, 20-22 MM2 items, 23-32 MM4, 33-42 MM5, 43-49 MM1), else 0 */
int mm6_weapons_freezes(int slot);            /* Time Stopper / Flash Stopper / Ice Slasher: object in that slot is stopped */
void mm6_weapons_grant(int k);                /* weapon k: full energy (owned) */
const char *mm6_weapons_name(int k);          /* menu name of weapon k (1-49), NULL without its ROM */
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
/* ---- MM1 (weapons 43-49, mm6_wpn1_<name>.c, menu page 7) ----
 * 43 Rolling Cutter (Cut Man, k 32), 44 Super Arm (Guts, 37), 45 Ice Slasher
 * (Ice, 33), 46 Hyper Bomb (Bomb, 34), 47 Fire Storm (Fire, 35), 48 Thunder
 * Beam (Elec, 36), 49 Magnet Beam (a pickup in Elec Man's stage). They share
 * MM5's $0699 value and live energy byte (s5_cur 11-17). */
#define MM6_WEAPONS_MM1_FIRST 43
/* the Magnet Beam picked up (savestate, save file), for mm6_save.c */
int mm6_weapons_mm1_magnet(void);
void mm6_weapons_mm1_set_magnet(int on);
/* MM1 item $42 touched (the Magnet Beam pickup object, mm6_enemies.c): owned
 * from now on and its energy full (MM1: $5D |= $80, $71 = 28) */
void mm6_weapons_mm1_magnet_pickup(void);
/* selected MM1 weapon as MM1's weapon id $5F (1 Cutter, 2 Ice, 3 Bomb, 4 Fire,
 * 5 Thunder, 6 Super Arm, 7 Magnet), -1 = none: the column of an MM1 boss's
 * dmg1[] row (P C I B F E G M) */
int mm6_weapons_mm1_index(void);
/* MM1 table damage (fixed F:$FC51 + $3B * id + ai_type) of the selected MM1
 * weapon's shot byte ($E0 | n) against MM1 enemy ai_type $00-$3A; -1 = not an
 * MM1 weapon shot. MM1 rules (MM1_WEAPONS.md 1.3): hp -= value, 0 = no effect
 * (no clank); the Ice Slasher's table is all 0 (it freezes: the weapon does
 * that itself through mm6_weapons_mm1_freeze), the Magnet Beam never hits. */
int mm6_weapons_mm1_damage(int mm1_type, uint8_t shot);
/* the raw MM1 table: id 0 buster ... 6 Super Arm (as above), -1 = no ROM / out of range */
int mm6_weapons_mm1_tbl(int id, int mm1_type);
/* MM1 Ice Slasher freeze (05:$A2B1, ent_timer = $FF): the object in enemy slot
 * 8-$15 is stopped (no AI, as Time Stopper: mm6_weapons_freezes) for `frames`
 * frames, as long as the slot keeps the same object type. frozen: frames left
 * (0 = not frozen), e.g. for Fire Man's flame pillars, which turn solid. */
void mm6_weapons_mm1_freeze(int slot, int frames);
int mm6_weapons_mm1_frozen(int slot);
/* host controls (mm6_host.c): L/R cycling and the X buster button.
 * busy: switching is not allowed now (Time Stopper, an MM2 item out, Rain
 * Flush running, Gravity Hold's flash, Charge Kick mid-kick).
 * cycle: the next owned $0699 value after `value` in menu order (MM6 cells
 * 0-9, then the crossover pages in the Select order), step +1 / -1, wrapping;
 * MM5 / MM1 weapons (which all use $0699 = $3E) are named $A0 + j for weapon 33 + j
 * (value_k: the weapon of such a value or a $0699 value > 9, else 0).
 * leave: a crossover weapon is being switched away from (Rush / balloons /
 * Super Arrows removed). equip: select crossover value (as cycle returns it). */
int mm6_weapons_is_rush(int slot);           /* slot 8-$15 holds MM3's Rush (Coil / Jet / Marine) */
int mm6_weapons_busy(void);
int mm6_weapons_cycle(int value, int step);
void mm6_weapons_leave(void);
int mm6_weapons_equip(int value, int fresh);
int mm6_weapons_value_k(int value);
/* tanks (mm6_tanks.c): the menu page shown (0 = MM6's), and one refill unit for
 * every owned crossover weapon (and MM6's own while a crossover page shows,
 * whose $0689-$0691 then hold that page); dry = only test; 1 = something to fill */
int mm6_weapons_page(void);
int mm6_weapons_refill_all(int dry);
void mm6_weapons_energies(uint8_t *out, int n);        /* weapons 1-n: energy, $80 not owned (mm6_exit.c) */
void mm6_weapons_set_energies(const uint8_t *in, int n); /* back on the weapons owned now */
/* ---- [B1b] a hostile owner: weapons fired by an enemy (the Copy Robot, mm6_boss1w_copy.c) ----
 * A foe shot is an ordinary weapon shot (slots 1-7, the weapon's own fire() / shot() / draw(), its art) run
 * in a "foe call": wpn_player_pos / _right are the owner's slot, wpn_buttons_* the owner's pad, the
 * weapon-wide RAM (W_TIMER .. W_MISC) a private copy, wpn_count / wpn_find see only the foe's shots,
 * wpn_use spends nothing, wpn_can_shoot is 1, wpn_set_frozen does nothing, and the only target is Mega
 * Man ("slot 0": wpn_target / wpn_target_box / wpn_hittable / wpn_hit). A foe shot never hits enemies;
 * its shot byte touching Mega Man (or a wpn_hit on 0) hurts him through the owner's proxy: an enemy slot
 * the framework puts on him with contact-only class $D0 | dmg for MM6's own contact check (the owner's
 * AI clears the proxy's class when its O_TIMER, 2 at each hurt, runs out). The player's shots and weapon state are untouched.
 * set: owner slot (0 = none: every foe shot is removed), proxy slot, contact damage.
 * can: weapon k has a C weapon (fire + shot) that can run as a foe.
 * fire: one call of weapon k's fire() as the foe with that pad ($40 B, $08 U, $04 D, $02 L, $01 R): 1 = a new foe shot or
 * it fired (sound $23 played unless the weapon is silent). Call it every frame the foe holds the weapon.
 * shots: the foe's live shots of weapon k (-1 any). A foe shot also goes when the player selects another
 * weapon (the art at $71-$7F is the selected weapon's). */
void mm6_weapons_foe_set(int owner, int proxy, int dmg);
int mm6_weapons_foe_can(int k);
int mm6_weapons_foe_fire(int k, int pad_new, int pad_held);
int mm6_weapons_foe_shots(int k);
int mm6_weapons_foe_energy(int k);             /* weapon k's energy (-1 empty); k 0 = MM6's own ($0699; buster: Mega Man's hp) */
#endif
