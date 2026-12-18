/* [D5a] Enemy data of Mega Man 5's endgame stages (crossover 68-75: Dark Man 1-4, Wily 1-4), built at install
 * from the player's MM5 ROM (mm6_enemies5x.c), the MM5 sibling of S4's mm6_enemies4x.c, read by mm6_enemies.c
 * through its KIND / FRAME / SPR / ANIM / TILE accessors and stage_def / obj_of / room_def / stage_kind
 * (absolute indices above every other set; sprites from 0x18000, Mm2Frame.spr is 32-bit).
 *
 * OWNER: D5a. W5a, W5b, D5b and H5 register their types through the per-worker hooks below (define them in your
 * own file; nothing in this file or mm6_enemies5x.c needs editing for that). Ordinary castle enemies have no
 * kind until E5 adds them (the castle stages then only hold what the workers register, plus the items).
 *
 * What a kind is (as the MM5 Robot Master stages): one MM5 type placed on the stage's spawn list (stage bank
 * $AA00 screen / $AA80 x / $AB00 y / $AB80 code; type 1B:$9AD2[code]) or an extra type a worker asks for,
 * with every anim the AI shows decoded from the MM5 ROM as the fixed bank draws it: anim bank B = F:$E33B[type]
 * (B at $8000, B+1 at $A000), descriptor ($8600/$8700)[sub] = [last phase | bit 7 alt records, ticks - 1,
 * record ids...]; record ($8000/$8200, alt $8100/$8300)[id] = [1 KB CHR bank, count - 1, position set,
 * (tile, attr)...]; positions ($8400/$8500)[set] = [dy, dx]...; tile = CHR-ROM 0x40000 + bank * $400 +
 * (tile & $3F) * 16 (slot 1 = the weapon page 01:$85F1[0]; R5 = the record's bank + 1). Anim id in the kind =
 * the sub-type (en_anim(o, sub, ...)), unless the registration renames it.
 * Numbers per kind from the spawn code: hp 1B:$9C82, shape 1B:$9B62 (hitbox from F:$F0F1 / $F0B1), flags
 * $9A42; contact 1C:$85C3 + type, buster bank 0 $A800 + type. Rooms: one per converted MM5 section (sprite tile
 * ids $A0-$FF, > 96 in a room: shared and re-uploaded when drawn, as MM4/MM5's).
 *
 * A kind's AI: mm6_enemies.c ai5_for(type) (MM5 lookups by type; the castle bosses through mm6_boss5w()).
 * Children spawn as their parent's type (en_spawn(o->stage, o->kd->type, ...)) and are told apart by phase,
 * as the MM5 Robot Master files do, so their anims belong to the parent's kind (register them as extras). */
#ifndef MM6_ENEMIES5X_H
#define MM6_ENEMIES5X_H
#include "mm6_enemies_data.h"

#define MM6_EN5X_KBASE 0x0800u
#define MM6_EN5X_FBASE 0x8000u
#define MM6_EN5X_SBASE 0x18000u
#define MM6_EN5X_ABASE 0x8000u
#define MM6_EN5X_TBASE 0xC000u

/* ---- registration (one function per worker, weak in mm6_enemies5x.c; define yours in your own file) ----
 * en5x_<w>_kind(k, type, extra, cap): called for every type on castle stage k's spawn list and for every
 *   type en5x_<w>_types lists. Return -1 = not yours; else the number of extra anims written to extra[]
 *   (0..cap): the anims the AI shows besides the spawn code's sub-type (the body's, its children's, the
 *   effects' it spawns as its own type). The first worker to return >= 0 owns the type on that stage.
 * en5x_<w>_types(k, out, cap): extra kinds for stage k that are NOT on the spawn list (spawned by an AI with
 *   en_spawn): MM5 type and the MM5 screen whose room must hold its tiles; returns the count. A type listed
 *   again (or also placed) adds that screen's room: its tiles are loaded in every room listed. */
typedef struct { uint8_t type, sub, id; } En5xAnim;    /* type: whose anim bank ($E33B[type]) holds it; id: the kind's anim id (usually sub) */
typedef struct { uint8_t type, screen; } En5xType;
int en5x_d5a_kind(int k, int type, En5xAnim *extra, int cap);   /* [D5a] Dark Man 1 / 2 (+ the intro shell $B3 on 68-70) */
int en5x_d5b_kind(int k, int type, En5xAnim *extra, int cap);   /* [D5b] Dark Man 3 / 4, the Proto Man scene */
int en5x_w5a_kind(int k, int type, En5xAnim *extra, int cap);   /* [W5a] Big Pets, Circring Q9, W1 / W2 set pieces */
int en5x_w5b_kind(int k, int type, En5xAnim *extra, int cap);   /* [W5b] Wily Press, Wily Machine 5, the capsule */
int en5x_h5_kind(int k, int type, En5xAnim *extra, int cap);    /* [H5] Wily 3's pads / shells / return pad, DM1 / DM3 set pieces */
int en5x_e5_kind(int k, int type, En5xAnim *extra, int cap);    /* [E5] (later) the castles' ordinary enemies */
int en5x_d5a_types(int k, En5xType *out, int cap);
int en5x_d5b_types(int k, En5xType *out, int cap);
int en5x_w5a_types(int k, En5xType *out, int cap);
int en5x_w5b_types(int k, En5xType *out, int cap);
int en5x_h5_types(int k, En5xType *out, int cap);

/* ---- built data (mm6_enemies.c) ---- */
int mm6_en5x_build(const uint8_t *mm5);          /* PRG + CHR, no header (mm6_crossover_mm5()); returns the stages built */
int mm6_en5x_ready(int k);
const Mm2Stage *mm6_en5x_stage(int k);
const Mm2Obj *mm6_en5x_obj(int k, unsigned i);
const Mm2Room *mm6_en5x_room(int k, unsigned r);
unsigned mm6_en5x_stage_kind(int k, unsigned i);
/* the MM5 spawn code of object i (1B:$9AD2.. index: workers read their parameters by it), -1 none */
int mm6_en5x_code(int k, unsigned i);
/* the spawn code of the first placement of `type` on stage k (-1 none): e.g. the intro shell's $6C / $6A / $6B */
int mm6_en5x_code_of(int k, int type);
/* NULL / 0 when i is not one of ours */
const Mm2Kind *mm6_en5x_kind(unsigned i);
const Mm2Frame *mm6_en5x_frame(unsigned i);
const Mm2Spr *mm6_en5x_spr(unsigned i);
uint32_t mm6_en5x_spr_off(unsigned i);           /* the sprite's tile: offset in mm6_crossover_mm5() (CHR-ROM part) */
const Mm2Anim *mm6_en5x_anim(unsigned i);
const Mm2Tile *mm6_en5x_tile(unsigned i);
#endif
