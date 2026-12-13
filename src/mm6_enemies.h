/* Mega Man 2 enemies and platforms in the converted MM2 stages (mm6_crossover.c).
 * Each MM2 enemy kind of a stage gets one of MM6's unused object type ids,
 * patched to MM6's idle coroutine (39:8000); a hook on the object dispatch
 * (3F:E482) runs the kind's AI in C with all state in MM6's object RAM, and
 * MM6's own sprite, collision, damage-to-player, death and item-drop code
 * does the rest. See tools/crossover/enemies/MM6_OBJECT_NOTES.md. */
#ifndef MM6_ENEMIES_H
#define MM6_ENEMIES_H
#include <stdint.h>

/* Object list entries for MM2 stage `stage` (page = MM2 screen, x, y, MM6
 * type: a C-driven enemy type or a stock MM6 item), sorted by (page, x).
 * Returns the count, at most cap. */
int mm6_enemies_entries(int stage, uint8_t *page, uint8_t *x, uint8_t *y, uint8_t *type, int cap);
/* tank kind (mm6_tanks.c) of entry i of the last mm6_enemies_entries call */
int mm6_enemies_entry_tank(int i);
/* At install, with the whole cartridge image: patch the enemy type ids and
 * build one sprite bank pair per stage in the appended banks. 0 = failed. */
int mm6_enemies_build(uint8_t *img, const uint8_t *mm2_prg, const uint8_t *mm3_rom);
int mm6_enemies_aliases(void);
void mm6_enemies_register(void);
void mm6_enemies_enable(int on);
/* Top Y of the stage's MM2 boss shutters ($60 in Heat Man's stage, else $40). */
int mm6_enemies_door_top(int stage);
/* MM6 type id of the stage's Robot Master (for 31:9D43), -1 when it has no AI;
 * its sprite palettes 2-3 (6 colours, palette 2 then 3, without colour 0). */
int mm6_enemies_boss_type(int stage);
void mm6_enemies_boss_intro(void);   /* [H2] slot 8's intro: its boss's sprite bank and CHR now */
/* MM6 type the boss slot holds for 31:9D43 even before the boss has an AI (MM1 stages:
 * the room then stays empty), else as mm6_enemies_boss_type. */
int mm6_enemies_boss_slot_type(int stage);
const uint8_t *mm6_enemies_boss_palette(int stage);
void mm6_enemies_boss_probe(int stage, int *x, int *y);    /* MM3 boss: floor probe of its drop */
/* MM2 type of the C-driven MM2 enemy in object slot `slot` (not the stage's
 * Robot Master), -1 otherwise. */
int mm6_enemies_mm2_type(int slot);
int mm6_enemies_mm2_kind_type(int slot);   /* [A] fortress boss kinds too (mm6_boss2w.c b2w_slot_boss) */
int mm6_enemies_mm3_kind_type(int slot);   /* [D3] MM3 type of the slot's kind (children, bosses too), -1 = none */
int mm6_enemies_mm3_type(int slot);   /* MM3 global enemy id in that slot, -1 = none (bosses excluded) */
int mm6_enemies_mm4_type(int slot);   /* MM4 type of the listed MM4 enemy in that slot, -1 = none (bosses, children excluded) */
int mm6_enemies_mm5_type(int slot);   /* MM5 type of the listed MM5 enemy in that slot, -1 = none */
int mm6_enemies_mm1_type(int slot);   /* MM1 type of the listed MM1 enemy in that slot, -1 = none (boss excluded) */
void mm6_enemies_choose(int k);       /* [F] stage entry: switch the shared $C0-$CF enemy aliases to MM4 / MM5 */
/* Placement i of crossover stage `stage` (the game's own list, every type):
 * screen, x, y, MM2/MM3 type; 0 past the end. */
int mm6_enemies_placement(int stage, int i, uint8_t *screen, uint8_t *x, uint8_t *y, uint8_t *type);
#endif
