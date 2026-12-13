/* [S4] Enemy data of Mega Man 4's endgame stages (crossover 55-62: Cossack 1-4, Wily 1-4), built at
 * install from the player's MM4 ROM (mm6_enemies4x.c), read by mm6_enemies.c through its KIND / FRAME /
 * SPR / ANIM / TILE accessors and stage_def / obj_of / room_def / stage_kind (absolute indices: the
 * bases below are above the generated tables, MM2's Wily kinds (mm6_boss2w.c) and MM3's endgame
 * (mm6_enemies3x.h); sprites from 0x10000, Mm2Frame.spr is 32-bit). */
#ifndef MM6_ENEMIES4X_H
#define MM6_ENEMIES4X_H
#include "mm6_enemies_data.h"

#define MM6_EN4X_KBASE 0x0600u
#define MM6_EN4X_FBASE 0x6000u
#define MM6_EN4X_SBASE 0x10000u
#define MM6_EN4X_ABASE 0x6000u
#define MM6_EN4X_TBASE 0xA000u

/* The generated MM4 Robot Master stage kinds (a castle type that is placed there too reuses that kind's
 * frames, anims and numbers: its AI is the existing one) */
typedef struct {
    const Mm2Kind *kind; unsigned nkinds;
    const Mm2Frame *frame; const Mm2Spr *spr; const Mm2Anim *anim;
    const uint32_t *spr_off; unsigned spr0;        /* k_mm4_spr_off[sp - spr0]: the tile's MM4 PRG offset */
} Mm6En4xStatic;

int mm6_en4x_build(const uint8_t *mm4_prg, const Mm6En4xStatic *st);   /* returns the stages built */
int mm6_en4x_ready(int k);
const Mm2Stage *mm6_en4x_stage(int k);
const Mm2Obj *mm6_en4x_obj(int k, unsigned i);
const Mm2Room *mm6_en4x_room(int k, unsigned r);
unsigned mm6_en4x_stage_kind(int k, unsigned i);
/* the MM4 spawn code of object i (bank $38 $817F.. index: boss workers read their parameters by it) */
int mm6_en4x_code(int k, unsigned i);
/* NULL / 0 when i is not one of ours */
const Mm2Kind *mm6_en4x_kind(unsigned i);
const Mm2Frame *mm6_en4x_frame(unsigned i);
const Mm2Spr *mm6_en4x_spr(unsigned i);
uint32_t mm6_en4x_spr_off(unsigned i);       /* the sprite's tile: offset in the MM4 PRG */
const Mm2Anim *mm6_en4x_anim(unsigned i);
const Mm2Tile *mm6_en4x_tile(unsigned i);

/* Boss / set-piece workers (weak hook, mm6_boss4x_stub.c has none): the extra MM4 anims a castle type shows
 * besides its spawn anim, as (MM4 type whose anim bank $DFFA[type] holds it, sub) pairs; returns the count. */
int mm6_boss4x_anims(int type, uint8_t *types, uint8_t *subs, int cap);
#endif
