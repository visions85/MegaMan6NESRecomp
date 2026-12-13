/* [W3a] Mega Man 3's fortress bosses in MM6: the shared base (mm6_boss3w.c), sibling of
 * mm6_boss2w.c (MM2's castle). API PUBLISHED FIRST (2026-12-12) for W3b (Wily Machine 3 / Gamma)
 * and D3 (Doc Robots): read this before relying on it; ask W3a (via the lead) for changes.
 *
 * Research: tools/crossover/mm3/MM3_ENDGAME_BOSSES.md (section 1.4 hit rules, 1.5 death, 6 damage
 * rows, 6.1 themed picks, 7 porting notes).
 *
 * What the base gives (all state in NES RAM / object RAM / savestate records, never C statics):
 *   - b3w_rd: the player's MM3 ROM (8 KB banks; >= $C000 = the fixed banks $1E/$1F).
 *   - b3w_row / b3w_hits: MM3's check_weapon_hit (bank $1C $8102) with the damage rows of bank $0A
 *     read at run time by ROUTINE (not global id): buster x shot power (a full charge 3x), MM3
 *     weapons their own table (0 = tink, Spark's $58 = freeze: no damage, B3W_FREEZE returned),
 *     the weakness chart's themed picks (mm6_weak.c "MM3 endgame" rows, b3w_themed), other games'
 *     weapons the buster entry (Time Stopper / Plant Barrier / Centaur Flash 0 unless a pick).
 *     Window rule (b3w_window): none on Wily 1-3 / 5 / 6 (every hit counts, Top Spin every
 *     overlapping frame), 28 frames ($0640, blink) on the Docs and the Wily 4 refights.
 *   - Boss slot 8 + bar: b3w_to_slot8 / b3w_start_bar / b3w_fill_bar (MM3's player_boss_wait:
 *     +1 every 4th frame, to 28 = O_HP $1B). The bar is O_HP of slot 8 while $0642 != 0 (MM6's
 *     bar), hp = MM3 hp - 1 (death when it goes negative = MM3's hp 0).
 *   - Input lock while the bar fills: b3w_lock_input (MM2's b2w_lock_input: MM3's player state $09).
 *   - The end of a castle boss: b3w_end_fight (MM6's death rings at the boss, then MM6's boss-room
 *     ending 3F:F95A: wait for slot 8 empty, victory jingle $13 = MM3 $38, teleport out, $F0 = 1;
 *     mm6_wily3.c then chains to the Wily map and the next stage). Never call
 *     mm6_wily3_boss_down for a boss that uses this (that is the stand-in's 90-frame shortcut).
 *     [W3a] Wily 1-3 now end with b3w_boss_death (MM3's pieces and victory wait, below); this one
 *     stays for bosses that keep MM6's ending.
 *   - MM3's RNG: the 32-bit LFSR $E4-$E7 (fixed shift_register_tick, same as MM4's), kept in MM6
 *     RAM EN_RNG4_E4.._E7 and stepped ONCE A FRAME BY THIS BASE on every MM3 endgame stage
 *     (crossover 44-54; mm6_boss3w_frame). Do not step it again elsewhere. b3w_rng(i) = $E4 + i,
 *     b3w_rng_mix(a, b, st) = MM3's "LDA $E4+a / ADC $E4+b [/ STA $E4+st]" (carry clear);
 *     b3w_rng_adc(a, b, st, carry) the same with the carry MM3 has at that ADC (work it out from
 *     the code before it: a CMP that matched leaves 1, calc_homing_velocity its last quotient bit).
 *   - BG art: reuse mm6_boss2w.h's canvas / layer helpers (b2w_canvas_*, b2w_layer, b2w_cam_x,
 *     b2w_locked, b2w_aim) and en_put_cell (mm6_enemies_ai.h) for single 16x16 cells.
 *   - Stage RAM (en_stage_ram, 16 bytes per stage, savestated): on Wily 1 and Wily 2 bytes 0-7 are
 *     W3a's bosses' (Kamegoro, Yellow Devil); bytes 8-10 b3w_spawned's, 12-14 the death's (every
 *     boss that uses b3w_boss_death). Elsewhere: unused here.
 *   - QA: MM6_B3W_TRACE=1 prints MM3-shaped entity lines and a frame-end line; MM6_B3W_SEED=8 hex
 *     digits sets $E4-$E7 on the bar-full frame (MM6_B3W_SPAWNER: Wily 1's current spawner);
 *     tools/crossover/mm3/m3cmp.py compares that with an MM3 recomp --frame-log.
 *
 * Kinds: the endgame bosses are the generated MM3 kinds of mm6_enemies3x.c (by MM3 global id, anims
 * by MM3 id via mm6_enemies3x_types.h). AIs are looked up by mm6_boss3w(type) before the S3 stand-in
 * (mm6_enemies.c ai3_for); a family file adds its own lookup to mm6_boss3w() (one line). */
#ifndef MM6_BOSS3W_H
#define MM6_BOSS3W_H
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include <stdint.h>

/* ---- lookups (mm6_enemies.c ai3_for, mm6_crossover.c frame end) ---- */
AiFn mm6_boss3w(uint8_t type);                 /* any MM3 endgame boss AI written on this base, or NULL */
/* mm6_enemies3x.c: the MM3 anim ids the kind of type shows (the generated mm6_enemies3x_types.h
 * does not describe the fortress bosses), *bank15 = 1 when they are MM3's boss_active anims (bank
 * $15: every enemy slot while a bank-$12 boss fight runs), else bank $1A / $1B. 0 = not listed. */
int mm6_boss3w_anims(int type, uint8_t *ids, int cap, int *bank15);
void mm6_boss3w_frame(int k);                  /* once a frame on an MM3 endgame stage (44-54), frame end */
/* [D3] the MM3 routine the boss object in slot runs now (-1 = not one of the base's bosses): the
 * weapons' bounce test (mm6_weapons.c mm2_deflect) reads MM3's damage row by it instead of the
 * kind's spawn routine (a Doc's is the intro $61: every MM3 weapon bounced off the first Doc).
 * W3a: add the castle bosses here if their live routine differs from their spawn routine. */
int mm6_boss3w_routine(int slot);
/* [W3a] mm6_wpn3_spark.c: 1 = the object in slot is an endgame child MM3's Spark table freezes ($58:
 * Kamegoro's turtles, routine $F1) */
int mm6_boss3w_spark_freezes(int slot);

/* ---- MM3 data ---- */
uint8_t b3w_rd(unsigned bank, unsigned addr);  /* MM3 PRG, 8 KB bank (bank ignored for >= $C000) */
/* bank $0A damage tables by routine: table 0 contact $A000, 1 buster $A100, 2 Needle, 3 Magnet,
 * 4 Gemini, 5 Hard, 6 Top, 7 Snake, 8 Spark, 9 Shadow */
enum { B3W_T_CONTACT, B3W_T_BUSTER, B3W_T_NEEDLE, B3W_T_MAGNET, B3W_T_GEMINI, B3W_T_HARD, B3W_T_TOP,
       B3W_T_SNAKE, B3W_T_SPARK, B3W_T_SHADOW };
int b3w_row(int table, int routine);

/* ---- hits ---- */
enum { B3W_NONE = 0, B3W_HURT = 1, B3W_KILLED = 2, B3W_TINK = 3, B3W_FREEZE = 4 };
/* themed-pick bosses (mm6_weak.c "MM3 endgame"): 0-7 the Doc Robots by MM3 type - $68 (Flash,
 * Bubble, Quick, Wood, Crash, Air, Metal, Heat; rows filled by D3), then the castle */
enum { B3W_DOC0 = 0, B3W_KAMEGORO = 8, B3W_DEVIL = 9, B3W_HOLOGRAPH = 10, B3W_WM3 = 11, B3W_GAMMA1 = 12,
       B3W_GAMMA2 = 13, B3W_BOSSES = 14, B3W_NOTHEMED = -1 };
/* the damage the inbox byte v does to MM3 routine r (themed boss tb or -1): >= 0 damage
 * (0 = tink), B3W_FREEZE_DMG for Spark's freeze, -1 = not a hit (empty, shield bounce byte) */
#define B3W_FREEZE_DMG 0x58
int b3w_shot_dmg(int routine, uint8_t v, int tb);
/* the window after a boss hit on stage k: 0 (Wily 1-3, 5, 6) or 28 (Docs, Wily 4 refights) */
int b3w_window(int k);
/* check_weapon_hit for a boss in slot o->slot: reads and clears its inbox; window as b3w_window
 * (counted in $0640 like MM6's bosses, blink while it runs). o->hp -= dmg; killed when it goes
 * negative (o->hp = -1). No fate is set: the caller decides (b3w_end_fight, or its own death).
 * Writes the bar (O_HP of slot 8) only through o->hp when o is in slot 8. Sound: MM6 $35 hurt,
 * $27 tink. */
int b3w_hits(Obj *o, int routine, int tb);
/* the same for a non-boss part (MM3: hp |= $20, a one-frame blink; no window) */
int b3w_part_hits(Obj *o, int routine, int tb);
/* the chart's themed damage of v on boss tb (MM3's own weapons are not picks: -1) */
int b3w_themed(int tb, uint8_t v);

/* ---- the fight ---- */
int b3w_to_slot8(int s);                       /* = b2w_to_slot8 */
void b3w_start_bar(Obj *o);                    /* $0642 on, hp -1 (empty bar) */
int b3w_fill_bar(Obj *o);                      /* MM3: +1 every 4th frame ($F3 & 3), 1 when full ($1B) */
void b3w_lock_input(int on);                   /* = b2w_lock_input (MM3 player state $09) */
/* generic death (MM3 $82B8: every other enemy slot is taken over, here emptied) + MM6's boss-room ending */
void b3w_end_fight(Obj *o);
/* [W3a] MM3's own boss death for the castle bosses (W3b: use this too; see mm6_boss3w.c for the
 * details): call b3w_boss_death(o, anim) on the kill frame instead of b3w_end_fight (anim = MM3's
 * piece anim: $5B if the boss sets boss_active, $7A if not; list it in k_anims), and start each of
 * the kind's AIs with "if (b3w_dying(o)) return;". The pieces (13 of MM3's 16, same velocities,
 * same exits), MM3's victory wait (music $38 the frame after the last piece, 254 frames) and the
 * teleport replace MM6's rings / 240 + 240 frames. State in en_stage_ram() bytes 12-14. */
void b3w_boss_death(Obj *o, int anim);
/* [W3a] a child's first frame as MM3's slot order has it (see mm6_boss3w.c): call b3w_spawned(parent,
 * slot) after en_spawn, and "if (b3w_new_child(o)) return;" first in the child's AI. en_stage_ram()
 * bytes 8-10. */
void b3w_spawned(const Obj *parent, int s);
int b3w_new_child(Obj *o);
int b3w_dying(Obj *o);

/* ---- MM3 entity movement (fixed movement.asm / collision.asm, probe configs from the ROM) ----
 * Speeds are 8.8 magnitudes (MM3 xvel / yvel); vertical speed o->vy is MM6's sign (+ = down,
 * = -MM3 yvel). Solid = MM3 collision bit 4 (walls, hazards). */
int b3w_probe_wall(const Obj *o, int cfg, int *probe_x, int *probe_y);   /* check_tile_collision cfg: 1 solid */
int b3w_probe_floor(const Obj *o, int cfg, int *probe_x, int *probe_y);  /* check_tile_horiz cfg: 1 solid */
int b3w_move_x(Obj *o, int right, int speed, int cfg);   /* move_right/left_collide (sets o->right): 1 hit + snapped */
int b3w_move_y(Obj *o, int down, int speed, int cfg);    /* move_down/up_collide: 1 hit + snapped */
int b3w_gravity_move(Obj *o, int cfg);                   /* move_vertical_gravity: 1 landed, 2 ceiling, 0 air */
void b3w_apply_y_speed(Obj *o);                          /* apply_y_speed (no terrain) */

/* ---- MM3 anims (the kind's decoded MM3 sequences: one duration per sequence) ----
 * c = frames since MM3's reset_sprite_anim (0 on the frame of the reset, before MM3's draw pass).
 * b3w_anim_state: ent_anim_state as the AI sees it; b3w_anim_show: shows the frame MM3 draws this
 * frame; 0 = that frame is def 0 (MM3 removes the object: the caller sets fate 2). */
int b3w_anim_frames(const Obj *o, int id);
int b3w_anim_dur(const Obj *o, int id);
int b3w_anim_state(const Obj *o, int id, int c);
int b3w_anim_show(Obj *o, int id, int c);
int b3w_hitbox(int shape);                     /* MM6 hitbox of MM3 shape (low 5 bits of the hitbox byte) */
/* MM3 spawn data of a global type (bank $00): routine $A100, hp $A400, x speed $A600 / $A700 by $A500 */
int b3w_type_speed(int type);

/* MM3 calc_homing_velocity bit for bit: speed (8.8) on the major axis, MM3's two divisions for the
 * other; from (ex, ey) world px to the player. MM6-signed vx / vy; returns MM3's facing bits
 * (1 R / 2 L | 4 down / 8 up) | $10 if MM3 returns with the carry set (the last quotient bit). */
int b3w_homing(int ex, int ey, int speed, int *vx, int *vy);

/* ---- QA: MM6_B3W_TRACE=1 prints one MM3-shaped line per object (b3w_trace, after its AI) and a
 * "[b3w] --" line at each frame end (bar as MM3's boss_hp_display, RNG, player), for comparing
 * with an MM3 frame log (tools/crossover/mm3/m3cmp.py) ---- */
int b3w_tracing(void);
int b3w_kamegoro_rt(int slot);                  /* (trace: MM3 routine of a slot's object, -1 none) */
int b3w_devil_rt(int slot);
int b3w_holograph_rt(int slot);
void b3w_holo_register(void);                  /* (mm6_crossover.c: Holograph's MM3-slot pool, state record) */
void b3w_kamegoro_qa_sync(void);               /* (QA: MM6_B3W_SPAWNER, with MM6_B3W_SEED) */
void b3w_trace(const Obj *o, int rt, int st, int an, int as, int t, int v1, int v2, int v3, int hb, int fc);

/* ---- MM3 RNG ---- */
uint8_t b3w_rng(int i);
uint8_t b3w_rng_mix(int a, int b, int st);
uint8_t b3w_rng_adc(int a, int b, int st, int carry);

/* ---- W3a's bosses (mm6_boss3w_kamegoro.c, _devil.c, _holograph.c) ---- */
void b3w_blocks_frame(void);                   /* (frame end on Wily 1: their spawner's tick) */
AiFn b3w_blocks_ai(uint8_t type);              /* [W3a] Wily 1 screen $0D: the appearing blocks' spawner + blocks */
AiFn b3w_kamegoro_ai(uint8_t type);            /* $5E Maker (+ turtles / bombs spawned as $5E), $5F currents */
AiFn b3w_devil_ai(uint8_t type);               /* $81 Yellow Devil MK-II (+ pieces spawned as $81) */
AiFn b3w_holograph_ai(uint8_t type);           /* $33 Holograph Mega Man (+ copies / shots as $33) */
void b3w_devil_frame(int k);                   /* Wily 2: the BG body kept drawn */
/* ---- [W3b] Wily Machine 3 (Wily 5) and Gamma (Wily 6), with the in-stage scenes after them ---- */
AiFn b3w_machine_ai(uint8_t type);             /* $82 controller (+ children as $82), $83 target, $84-$89 parts */
void b3w_machine_frame(int k);                 /* Wily 5: the 512-px body canvas (CIRAM $400) */
AiFn b3w_gamma_ai(uint8_t type);               /* $7A Gamma (+ children as $7A), $79 $7B-$80 parts / boxes */
int b3w_machine_rt(int slot);                 /* [W3b] live MM3 routine of a hit box, -1 none */
int b3w_gamma_rt(int slot);
void b3w_gamma_frame(int k);                   /* Wily 6: Gamma's BG CHR, the phase-2 canvas */
#endif
