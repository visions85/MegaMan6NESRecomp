/* [S1] Enemy data of Mega Man 1's Wily stages (crossover 63-66: Wily 1-4 = MM1 stages 6-9), built at install
 * from the player's MM1 PRG (mm6_enemies1x.c), read by mm6_enemies.c through its KIND / FRAME / SPR / ANIM /
 * TILE accessors and stage_def / obj_of / room_def / stage_kind (absolute indices above MM4's endgame,
 * mm6_enemies4x.h). */
#ifndef MM6_ENEMIES1X_H
#define MM6_ENEMIES1X_H
#include "mm6_enemies_data.h"

#define MM6_EN1X_KBASE 0x0700u
#define MM6_EN1X_FBASE 0x7000u
#define MM6_EN1X_SBASE 0x14000u
#define MM6_EN1X_ABASE 0x7000u
#define MM6_EN1X_TBASE 0xB000u

/* Pseudo types of the Wily bosses (MM1 boss mode $80 + mode; the Robot Masters are $80-$85): placed in the boss
 * room by mm6_enemies1x.c (the list has no record for them), AI from mm6_boss1x_stub.c until a boss file answers */
#define MM6_EN1X_DEVIL 0x86      /* Yellow Devil (W1) */
#define MM6_EN1X_COPY 0x87       /* Copy Robot (W2) */
#define MM6_EN1X_CWU 0x88        /* CWU-01P (W3) */
#define MM6_EN1X_MACHINE 0x89    /* Wily Machine 1 (W4; phase 2 is mode $0A in the same kind) */

/* The generated MM1 Robot Master stage kinds: a refight boss ($80 + mode on Wily 2 / 4) reuses its Robot Master's
 * kind (frames, anims, numbers); tiles from the Robot Master stage's rooms (id -> PRG offset) */
typedef struct {
    const Mm2Kind *kind; unsigned nkinds;
    const Mm2Frame *frame; const Mm2Spr *spr; const Mm2Anim *anim;
    const Mm2Stage *stage; const Mm2Room *room; const Mm2Tile *tile;   /* k_mm2_stage[32 + mode] ... */
} Mm6En1xStatic;

int mm6_en1x_build(const uint8_t *mm1_prg, const Mm6En1xStatic *st);   /* returns the stages built */
int mm6_en1x_ready(int k);
const Mm2Stage *mm6_en1x_stage(int k);
const Mm2Obj *mm6_en1x_obj(int k, unsigned i);
const Mm2Room *mm6_en1x_room(int k, unsigned r);
unsigned mm6_en1x_stage_kind(int k, unsigned i);
/* NULL / 0 when i is not one of ours */
const Mm2Kind *mm6_en1x_kind(unsigned i);
const Mm2Frame *mm6_en1x_frame(unsigned i);
const Mm2Spr *mm6_en1x_spr(unsigned i);
uint32_t mm6_en1x_spr_off(unsigned i);       /* the sprite's tile: MM1 PRG offset, bit 31 drawn with palette 0 / 1 */
const Mm2Anim *mm6_en1x_anim(unsigned i);
const Mm2Tile *mm6_en1x_tile(unsigned i);
/* the refight mode of a Wily 2 / Wily 4 screen (MM1 05:$BDCA, W2: $1C Cut 0, else Elec 4), -1 none */
int mm6_en1x_refight_mode(int s, int screen);

/* Boss workers (weak hook, none in mm6_boss1x_stub.c): extra MM1 anim ids (anim-id path, bank 6 $8186) a Wily
 * boss / set-piece type shows besides its default; returns the count. */
int mm6_boss1x_anims(int type, uint8_t *ids, int cap);
#endif
