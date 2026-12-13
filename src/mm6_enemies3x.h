/* [S3] Enemy data of Mega Man 3's endgame stages (crossover 44-54), built at install from the
 * player's MM3 ROM (mm6_enemies3x.c), read by mm6_enemies.c through its KIND / FRAME / SPR /
 * ANIM / TILE accessors and stage_def / obj_of / room_def / stage_kind (absolute indices: the
 * bases below are above the generated tables and MM2's Wily kinds, mm6_boss2w.c). */
#ifndef MM6_ENEMIES3X_H
#define MM6_ENEMIES3X_H
#include "mm6_enemies_data.h"

#define MM6_EN3X_KBASE 0x0400u
#define MM6_EN3X_FBASE 0x4000u
#define MM6_EN3X_SBASE 0xC800u
#define MM6_EN3X_ABASE 0x4000u
#define MM6_EN3X_TBASE 0x8000u
/* Break Man: MM3 makes him by code (wily_gate_init 18:2402, routine $53); this pseudo type places him */
#define MM6_EN3X_BREAK 0xD3
/* [W3a] Wily 1's appearing blocks (bank09 stage_clear_spawner zone 4, 09:449): MM3 spawns them by code on
 * screen $0D; this pseudo type places their spawner there (mm6_boss3w_kamegoro.c), the blocks are its kind */
#define MM6_EN3X_BLOCKS 0xD4

int mm6_en3x_build(const uint8_t *mm3);     /* PRG + CHR, no header; returns the stages built */
int mm6_en3x_ready(int k);
int mm6_en3x_stage_boss(int k);              /* a Doc stage's last-room Doc Robot type, else -1 */
const Mm2Stage *mm6_en3x_stage(int k);
const Mm2Obj *mm6_en3x_obj(int k, unsigned i);
const Mm2Room *mm6_en3x_room(int k, unsigned r);
unsigned mm6_en3x_stage_kind(int k, unsigned i);
/* NULL when i is not one of ours */
const Mm2Kind *mm6_en3x_kind(unsigned i);
const Mm2Frame *mm6_en3x_frame(unsigned i);
const Mm2Spr *mm6_en3x_spr(unsigned i);
uint32_t mm6_en3x_spr_off(unsigned i);       /* [W3b] the sprite's tile: offset in the MM3 ROM (PRG + CHR) */
const Mm2Anim *mm6_en3x_anim(unsigned i);
const Mm2Tile *mm6_en3x_tile(unsigned i);
#endif
