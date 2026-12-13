/* Mega Man 1 stages for the crossover (mm6_crossover1.c): the MM1 ROM, its
 * stage layout as MM6 pages / scroll objects (mm6_crossover4.h's types), the
 * collision override records, and the per-frame terrain runtime (BG palette,
 * Fire Man's lava palette cycle, room sprite palettes, checkpoints). Private
 * to mm6_crossover.c, mm6_enemies.c and (later) the MM1 gimmick code. */
#ifndef MM6_CROSSOVER1_H
#define MM6_CROSSOVER1_H
#include <stdint.h>
#include "mm6_crossover4.h"

#define MM1_PRG_SIZE 0x20000u

const M4Layout *mm6x1_layout(int s);       /* MM1 stage s (0-9: [S1] 6-9 Wily 1-4), after mm6x1_build, or NULL */
int mm6x1_build(void);                     /* analyse all 10 stages; 0 when no MM1 ROM */
/* Metatile of MM6 page `page` cell (x16, y16) of MM1 stage s: BG tiles (TL TR
 * BL BR), palette; returns MM1's engine class after the stage remap (fixed
 * $CD46: 0 air, 1 solid, 2 ladder, 3 spikes, 4 solid (snow top), 5 Ice Man's
 * slippery area (passable), 6 Fire class (air)), -1 outside. */
int mm6x1_cell(int s, int page, int x16, int y16, uint8_t tiles[4], uint8_t *pal);
/* the picture of an opened cell (a lifted Guts block, MM1's open-record redraw) */
int mm6x1_open_cell(int s, int page, int x16, int y16, uint8_t tiles[4], uint8_t *pal);
/* The collision override record (stage $8E00) covering the cell, as the
 * converter uses it: its type (0 appearing-block slot, 1 solid, 2 Guts block,
 * 3 boss door trigger, 4 door), or -1 for none; *rec = the record index (may be
 * NULL). Records the converter leaves out (the shutters behind a boss door,
 * a boss room's ceiling over its drop-in) and Fire Man's flame pillar slots
 * (empty until frozen) are -1 here. */
int mm6x1_override(int s, int page, int x16, int y16, int *rec);
/* QA / step F: override record i of stage s (type, screen, x1, y1, x2, y2), 0 past the end. */
int mm6x1_override_record(int s, int i, uint8_t out[6]);
/* BG CHR (256 tiles of the stage's CHR list at PPU $1000) and its 16 BG colours. */
const uint8_t *mm6x1_chr(int s);
const uint8_t *mm6x1_palette(int s);
/* Boss door A: the first of its 4 rows (MM1: override type 3, y 96-160), and the
 * top Y of MM6's 4 door cells in column 15 of the door page; -1 when none. */
int mm6x1_door_row(int s);
int mm6x1_door_top(int s);
/* MM6 teleport-in first floor test Y (3F:E092) for a restart page of stage s. */
uint8_t mm6x1_beam_y(int s, int page, int (*solid_top)(int s, int page, int x16, int y16));

void mm6x1_frame(int k);                   /* per frame while crossover stage k (32-37, [S1] 63-66) is chosen */
/* Gimmicks of the current MM1 stage (mm6_gimmick1.c, mm6_weapons):
 * mm6x1_block_on: appearing-block override record `rec` turns solid for `life`
 * frames (MM1 override_record_update; its switch-group-6 cells), *x / *y = MM1's
 * block position (x1 | 8, y1 | $0B; world px); 0 if no such record. Records go
 * back to passable when their life ends and on a room change (5:$A105).
 * Guts blocks (override type 2, switch group 7, 32x32): _at = the record of a
 * standing block covering world px (x, y), else -1; _box = its world px box
 * x0 y0 x1 y1 (exclusive); _lift = remove it (cells blank and passable, MM1's
 * record type 4 + redraw; kept until the stage is entered again), 1 if done. */
int mm6x1_block_on(int rec, int life, int *x, int *y);
int mm6x1_guts_block_at(int x, int y);
int mm6x1_guts_block_box(int rec, int box[4]);
int mm6x1_guts_block_lift(int rec);
/* Fire's flame pillars ($0F, mm6_gimmick1.c) frozen by W's Ice Slasher: solid ground (run each frame) */
void mm6x1_pillars_frozen(void);
/* Elec Man's room: 1 once the floor over the ladder is closed (the boss drops in after it),
 * 0 before, -1 not in his room (mm6_enemies.c holds MM6's boss intro until then) */
int mm6x1_elec_floor_closed(void);
/* [S1] Wily 1-4 (MM1 stages 6-9): MM1 spawn record i of stage s (06:$A452: screen, x, y, type), 0 past the
 * end; the MM1 screen of MM6 page 0 (0 on the Robot Master stages); the boss room's page; a refight room's
 * solid record (switch group SW_MM1_GONE); a refight won on `page` of the current stage frees those cells. */
int mm6x1_spawn_record(int s, int i, uint8_t out[4]);
int mm6x1_screen0(int s);
int mm6x1_boss_page(int s);
int mm6x1_refight_record(int s, int rec);
int mm6x1_refight_won(int page);
void mm6x1_register(void);
#endif
