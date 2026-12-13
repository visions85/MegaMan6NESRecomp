/* Mega Man 2's Wily Castle in the crossover: the flow between its stages (mm6_wily2.c).
 *
 * Wily 1-6 are crossover stages 38-43 (mm6_crossover.h), played in MM6's stage 0 slot like
 * every crossover stage ($51 = 0). This module adds what the castle needs around them:
 *   - the MM2 select page's centre cell opens once all 8 MM2 Robot Masters are beaten
 *     (mm6_select.c asks mm6_wily2_unlocked / mm6_wily2_entry_stage / mm6_wily2_enter);
 *   - MM6's castle-map screen (3B:BA9D, far call $48) runs before every Wily stage, with
 *     mm6_wily2_map_pending() saying which one (C draws MM2's map there);
 *   - a Wily stage clear chains to the map and the next Wily stage (no weapon get, password
 *     or select), weapon energy carried over (mm6_weapons.c asks mm6_wily2_keep_ammo);
 *   - Wily 5's teleporter hub and its 8 Robot Master refights (mm6_bosses.c asks
 *     mm6_wily2_refight), entered, won and left as MM2's: teleports land without READY, the
 *     arena skips MM6's boss-room door, dark room and victory, the win drops the large
 *     health and the $7D return capsule takes Mega Man back to his capsule;
 *   - the progress byte of save version 9 (mm6_save.c).
 * State: the savestate record "mm6.wily2" (no NES RAM claimed). */
#ifndef MM6_WILY2_H
#define MM6_WILY2_H
#include <stdint.h>

void mm6_wily2_register(void);
void mm6_wily2_enable(int on);
/* once per frame (from mm6_crossover_frame): the hub's capsules */
void mm6_wily2_frame(void);

/* While MM6's castle-map screen runs before a Wily stage: that stage's MM2 number 8-13
 * (8 = Wily 1: play the castle intro first), else -1. */
int mm6_wily2_map_pending(void);

/* All 8 MM2 Robot Masters beaten (and the Wily stages converted): the centre cell is open. */
int mm6_wily2_unlocked(void);
/* The castle has been cleared (Wily 6's stage clear). */
int mm6_wily2_cleared(void);
/* The crossover stage the centre cell enters: the Wily stage reached, or Wily 1. */
int mm6_wily2_entry_stage(void);
/* The centre cell was chosen and crossover stage k (a Wily stage) is chosen: returns the
 * value for $51 that makes the select run MM6's Wily castle map (3F:F193 -> F6CF). */
uint8_t mm6_wily2_enter(int k);

/* The Robot Master (crossover stage 0-7) being refought in Wily 5's arena (page
 * MM6X_WILY5_ARENA = MM2 screen $19, every refight's), else -1: no beaten bit, no weapon get,
 * the win returns to the hub. */
int mm6_wily2_refight(void);
/* While a refight arena is loaded: the Robot Master whose boss fights there (the enemy module
 * runs that stage's kinds, mm6_enemies.c stage_now), and its boss page (its room's sprite CHR
 * and palettes); else -1. */
int mm6_wily2_guest(void);
int mm6_wily2_guest_page(void);
/* Bubble Man's refight: MM2 gives the player water physics (boss_id 3) in the arena's air:
 * 1 when stage k's world x is that water now (mm6_crossover_mm2_tile) */
int mm6_wily2_water(int k, int x);
/* The stage about to load is a chained Wily stage: weapon energy is kept (3B:BA3F). */
int mm6_wily2_keep_ammo(void);
/* Wily 5's capsules done (bit i: Robot Master i). */
uint8_t mm6_wily2_hub_done(void);
void mm6_wily2_set_hub(uint8_t mask);         /* save version 10 (mm6_save.c) */
/* EXIT STAGE (mm6_exit.c): the stage is left for the select; no chain, map or refight pending. */
void mm6_wily2_leave(void);
/* Wily 5's Wily Machine (MM2 boss_id 12): pseudo type $80 | boss_id as the other fortress bosses
 * (mm6_boss2w.h), placed by mm6_enemies.c's Wily build on the Machine room's page (MM6 page 2 =
 * MM2 screen $29); kind and AI in mm6_boss2w_machine.c [M]. Its death sets $F0 = 1 (MM2:
 * no teleport out, Mega Man falls into Wily 6): mm6_wily2.c's CD84 hook chains to Wily 6. */
#define MM6_WILY2_MACHINE 0x8C
int mm6_wily2_inject(int k, uint8_t *page, uint8_t *x, uint8_t *y, uint8_t *type);

/* Save byte (version 9): bits 0-2 the Wily stage reached (0-5), bit 7 the castle cleared. */
uint8_t mm6_wily2_progress(void);
void mm6_wily2_set_progress(uint8_t b);
#endif
