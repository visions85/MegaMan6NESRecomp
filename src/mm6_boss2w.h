/* Mega Man 2's Wily Castle fortress bosses in MM6 (worker B): Mecha Dragon (Wily 1),
 * Picopico-kun (Wily 2), Guts-Dozer (Wily 3), and Wily 3's Big Fish. See
 * tools/crossover/mm2/MM2_WILY.md sections 2.1-2.3, 3.0-3.3 and 6.
 *
 * Kinds. MM2's Wily-only types ($63-$71) are not in the generated data: mm6_boss2w_build makes
 * them at install from the player's MM2 PRG (sprite defs bank $0F $F980/$FA80 for enemy types,
 * $F900/$FA00 for the boss slot's sprites; frames bank $0A $8100/$8300 resp. $8000/$8200;
 * offsets $8400/$8500), appended after the generated kinds (mm6_enemies.c reads them through
 * its KIND / FRAME / SPR accessors). Boss bodies are pseudo types $88 Dragon (boss sprite $70),
 * $89 Picopico controller ($50), $8A Guts-Dozer head ($71).
 *
 * Fight. The boss object takes slot 8 (MM6's bar draws slot 8's hp when $0642 != 0) and fills
 * the bar as MM2 (+1 every 4 frames, MM2 sound $28). Damage: MM2's fortress tables for the
 * boss (bank $0B, by boss_id 8-10, read at run time through mm6_weapons_mm2_damage) and its
 * buster entry; other games' weapons do the buster's damage (MM2 rules). On death MM2's
 * death effect runs, then the boss leaves slot 8 and the scroll object runs MM6's boss-room
 * ending from 3F:F95A (wait for slot 8 empty, victory jingle $13 = MM2 $15, teleport out,
 * $F0 = 1). No beaten bit, no weapon (mm6_bosses.c answers for the Wily stages). */
#ifndef MM6_BOSS2W_H
#define MM6_BOSS2W_H
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mm6_layer4.h"
#include "cyc_core.h"

/* mm6_enemies.c */
int mm6_boss2w_build(const uint8_t *mm2_prg, unsigned nkind, unsigned nframe, unsigned nspr);
unsigned mm6_boss2w_nkinds(void);
const Mm2Kind *mm6_boss2w_kind(unsigned i);
const Mm2Frame *mm6_boss2w_frm(unsigned i);
const Mm2Spr *mm6_boss2w_spr(unsigned i);
/* the extra kinds of Wily stage k (crossover 38-43) and its injected boss controller (page, x, y,
 * type; 0 = none) */
void mm6_boss2w_kinds_of(int k, uint8_t set[256]);
int mm6_boss2w_inject(int k, uint8_t *page, uint8_t *x, uint8_t *y, uint8_t *type);
/* a placement's x on Wily stage k: the Dragon room controller (MM2 x $FF) is placed at x $80 so MM6
 * spawns it with the room's blocks on a restart in the room too (it waits for the locked camera) */
void mm6_boss2w_place(int k, uint8_t type, uint8_t *x);
AiFn mm6_boss2w(uint8_t type);
/* mm6_crossover.c: once per frame on a Wily stage (frame_end, before mm6x4_layer_frame) */
void mm6_boss2w_frame(int k);

/* ---- shared by the boss files ---- */
enum { B2W_DRAGON = 0x88, B2W_PICO = 0x89, B2W_GUTS = 0x8A };
uint8_t b2w_rd(unsigned bank, unsigned addr);         /* MM2 PRG byte (bank $0F fixed at $C000) */
int b2w_cam_x(void);                                  /* camera x in world px */
int b2w_locked(int page);                             /* camera at page, x 0 */
int b2w_to_slot8(int s);                              /* move the object in slot s to slot 8: its new slot */
void b2w_start_bar(Obj *o);                           /* $0642 on, hp 0 */
int b2w_fill_bar(Obj *o);                             /* +1 every 4 frames; 1 when full */
/* [M] MM2's input lock while the boss appears / the bar fills: call b2w_lock_input(1) every
 * frame of it (it ends by itself the frame after the last call, or at once with 0). Mega Man
 * is parked once he stands (pad masked until then) and resumes where he was. */
void b2w_lock_input(int on);
void b2w_lock_register(void);                         /* mm6_crossover.c: its savestate record */
int b2w_hits(Obj *o, int boss_id);                    /* 0 none, 1 hurt, 2 killed (o->hp < 0) */
void b2w_land_teleport(void);                         /* MM6's teleport out also off the terrain */
void b2w_end_fight(Obj *o);                           /* hand over to MM6's ending; deletes o */
void b2w_aim(int fx, int fy, int tx, int ty, int speed, int *vx, int *vy);   /* speed in 1/256 px */
int b2w_rng(void);
int b2w_player_y_now(void);                           /* [B2] his y after this frame's move (MM2 order) */
void b2w_dragon_register(void);                       /* [B2] mm6_crossover.c: the breath pool (state record, sprite-pass hook) */
/* BG art: a 64x60 tile canvas = CIRAM $400 rows 0-29 then CIRAM $000 rows 0-29 (the split
 * layer's nametable on top), shown with layer y = Y: screen line l shows canvas row (Y + l) / 8.
 * b2w_canvas_* edit the wanted picture (en_stage_ram is not big enough: a C buffer, rebuilt
 * from the ROM by the owner each frame, so it is not state); b2w_canvas_upload writes the bytes
 * that differ. */
void b2w_canvas_clear(uint8_t tile);
void b2w_canvas_put(int col, int row, uint8_t tile);
void b2w_canvas_pal(int col16, int row16, int pal);   /* palette of a 16x16 cell */
void b2w_canvas_upload(int both);
void b2w_layer(int k, int y, int x);                  /* ask for the layer: top part y / x scroll */

void b2w_dragon_frame(int k);
void b2w_guts_frame(int k);
AiFn b2w_dragon_ai(uint8_t type);
AiFn b2w_pico_ai(uint8_t type);
AiFn b2w_guts_ai(uint8_t type);
void b2w_guts_met(Obj *o);                            /* mm6_enemies_metal.c: $34 on Wily 3 */
AiFn b2w_fish_ai(uint8_t type);
/* [A] Boobeam Trap (Wily 4, boss_id 11), Alien (Wily 6, boss_id 13) and its reveal, Wily 6's
 * drippers: mm6_boss2w_boobeam.c, mm6_boss2w_alien.c, mm6_enemies2w_drip.c */
enum { B2W_BOOBEAM = 0x8B, B2W_ALIEN = 0x8D,
       B2W_A_APPEAR = 0x8E, B2W_A_FORM = 0x8F, B2W_A_WILY = 0x91, B2W_A_MACHINE = 0x92,   /* boss sprites $75 $76 $78 $79 */
       B2W_A_JUMP = 0x93, B2W_A_BEG = 0x95, B2W_A_BEAM = 0x96, B2W_A_LENS = 0x97 };       /* $7A $7B, presets $0F $11 */
/* [A] the weakness chart's themed picks (mm6_weak.c): boss bar damage / MM2 enemy damage of a
 * part ($6A / $6D), -1 when the hit is not a themed pick */
int b2w_themed(int boss_id, uint8_t v);
int b2w_part_themed(uint8_t type, uint8_t v);
int b2w_slot_boss(int t);                      /* the fortress boss of slot t's object, -1 none */
AiFn b2w_boobeam_ai(uint8_t type);
AiFn b2w_alien_ai(uint8_t type);
AiFn b2w_drip_ai(uint8_t type);
void b2w_alien_frame(int k);
void b2w_alien_register(void);                        /* mm6_crossover.c: its sprite-pass hook */
/* [M] Wily Machine 2 (Wily 5, boss_id 12) and its death scene: mm6_boss2w_machine.c. The boss is
 * MM6_WILY2_MACHINE ($8C, mm6_wily2.h, MM2 boss sprite $72); its hidden body box, and the form 2
 * ($73) / escape ($74) sprites, are pseudo types $B0-$B2 (free of the Robot Masters' $80-$AD) */
enum { B2W_MACHINE = 0x8C, B2W_M_BODY = 0xB0, B2W_M_FORM2 = 0xB1, B2W_M_SAUCER = 0xB2 };
AiFn b2w_machine_ai(uint8_t type);
void b2w_machine_frame(int k);
void b2w_machine_register(void);                       /* [M2] its death scene's explosions (state record, sprite-pass hook) */
void b2w_guts_deck(Obj *o);                           /* Wily 3's $63 */
void b2w_guts_front(Obj *o);                          /* Wily 3's $67 */
#endif
