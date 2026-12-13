/* [K4a] Mega Man 4's fortress bosses in MM6 (Cossack 1-4, Wily 1-4 = crossover 55-62): the shared base
 * (mm6_boss4w.c), sibling of mm6_boss3w.c. API PUBLISHED FIRST (2026-12-12) for K4b (Cockroach Twin,
 * Cossack Catcher), W4a (Metall Daddy, Tako Trash), W4b (Wily Machine 4, Wily Capsule) and H4: read this
 * before relying on it. Need something else? Add a small, clearly marked function in your own file
 * (or ask K4a via the lead); do not change the meaning of what is here.
 *
 * Research: tools/crossover/mm4/MM4_ENDGAME_BOSSES.md (1.4 hit rules, 1.5 windows, 1.6 / 1.2 deaths,
 * 5.1 the base, 6 / 6.1 damage rows and themed picks).
 *
 * Hooking a boss in: write a lookup `AiFn b4w_<name>_ai(uint8_t mm4_type)` in your own file, declare it
 * at the end of this header (one line, your tag) and add it to mm6_boss4w() in mm6_boss4w.c (one line).
 * mm6_boss4w() is asked before S4's stand-in (mm6_enemies.c ai4_for). Frame-end work per stage: add a
 * line to mm6_boss4w_frame() the same way (called once a frame on 55-62, mm6_crossover.c).
 *
 * All state lives in NES RAM / object RAM (no C statics; savestates, rewind, netplay):
 *   - The boss's own Obj fields; the parts' fields (MM4 itself keeps bookkeeping in parts' spare fields).
 *   - en_stage_ram(): NOT used by this base (H4's set pieces may share the stages); boss files that use
 *     it must say which bytes and only while their room is live.
 *   - The death sequence (b4w_boss_death) keeps its state in the boss object's own fields: phase is set
 *     to B4W_PH_DEATH.. (so boss AIs never use phase values >= $E0), timer / aux count; vx / vy and x / y
 *     are left alone (the boss file may keep data there for its death frames).
 *
 * MM4 rules (MM4_ENDGAME_BOSSES.md 1.4):
 *   - damage: b4w_row(w, type) = bank ($20|w) $B700 + type, read from the player's MM4 ROM at run time
 *     (w: 0 buster, 1-3 Rush, 4 Rain, 5 Wire, 6 Balloon, 7 Dive, 8 Ring, 9 Drill, A Dust, B Pharaoh,
 *     C Flash (freeze flag), D Skull). b4w_shot_dmg maps an MM6 inbox byte to MM4's damage:
 *       buster x shot power (MM4 buster row per unit; full charge = 3 units), MM4 weapons their row
 *       (Pharaoh full charge x3, Flash Stopper's pellets = buster row), the chart's themed picks
 *       (mm6_weak.c k_mm4x, clamped above the buster entry and below the best MM4 entry, as b3w),
 *       every other weapon the buster entry (Plant Barrier / Centaur Flash / Time Stopper 0 unless a pick).
 *   - shape bit 6 (shootable): pass shootable = 0 and every damaging hit deflects (MM4: sound $2B, the
 *     shot bounces). Ring / Wire / Skull never bounce (they pass).
 *   - 48-frame window after a boss hit (MM4 stun $30): counted in MM6's $0640 like MM6's / the Robot
 *     Masters' bosses. b4w_window_left() = frames left (Ring Boomerang / Drill blast skip a stunned
 *     target: the base already ignores every hit while it runs, as MM4's boss slot does).
 *   - the bar: the boss runs in slot 8 (b4w_to_slot8), O_HP of slot 8 is MM6's bar while $0642 != 0;
 *     o->hp = MM4 hp - 1 (28 = full = $1B; death when it would go below 0). MM4's bar fill: +1 every
 *     8th frame (sound $29 = MM6 $31), 224 frames, then the player is released.
 *
 * Music: castle boss music (MM4 $11; $45 on Wily 4) = b4w_boss_music(stage); fanfare (MM4 $0C) on the
 * death. MM4's tracks via mm6_music (MM6 request $0C / $13 map to MM4 $11 / $0C on MM4 stages). */
#ifndef MM6_BOSS4W_H
#define MM6_BOSS4W_H
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include <stdint.h>

/* ---- lookups (mm6_enemies.c ai4_for, mm6_crossover.c frame end) ---- */
AiFn mm6_boss4w(uint8_t type);                 /* any MM4 endgame boss AI written on this base, or NULL */
void mm6_boss4w_frame(int k);                  /* once a frame on an MM4 endgame stage (55-62), frame end */

/* ---- MM4 data ---- */
/* MM4 PRG byte: 8 KB bank (as MM4 maps it at $8000/$A000), addr >= $C000 = the fixed banks $3E/$3F */
uint8_t b4w_rd(unsigned bank, unsigned addr);
int b4w_row(int w, int type);                  /* MM4 damage table w (0-$D) for MM4 type */
int b4w_contact(int type);                     /* bank $3A $8413 + type: MM4 contact damage */
int b4w_hp(int type);                          /* bank $38 $83BF + type: MM4 spawn hp */

/* ---- themed rows (mm6_weak.c k_mm4x, WEAKNESS_CHART.md "MM4 Endgame") ---- */
enum { B4W_MOTHRAYA = 0, B4W_SQUARE = 1, B4W_COCKROACH = 2, B4W_CATCHER = 3, B4W_METALL = 4, B4W_TAKO = 5,
       B4W_WM4_1 = 6, B4W_WM4_2 = 7, B4W_CAPSULE = 8, B4W_BOSSES = 9, B4W_NOTHEMED = -1 };
int b4w_themed(int tb, uint8_t v);             /* the chart's themed damage of inbox byte v on boss tb, -1 none */

/* ---- hits ---- */
enum { B4W_NONE = 0, B4W_HURT = 1, B4W_KILLED = 2, B4W_TINK = 3 };
/* MM4 damage of inbox byte v on MM4 type `type` (themed boss tb or -1): >= 0 damage (0 = tink),
 * -1 = not a hit (empty / shield bytes) */
int b4w_shot_dmg(int type, uint8_t v, int tb);
/* The boss slot's check (MM4 L_8097 / L_830F): reads and clears o's inbox. Ignored while the 48-frame
 * window runs (o->flash blinks as MM6's bosses). shootable = MM4 shape bit 6 (0: damaging hits deflect).
 * dmg > 0: sound, window 48, o->hp -= dmg; KILLED when it goes below 0 (o->hp = -1). No fate is set:
 * call b4w_boss_death (or your own handler) on KILLED. */
int b4w_hits(Obj *o, int type, int tb, int shootable);
/* A non-boss part (MM4: stun 8, no boss window): o->hp -= dmg, KILLED at <= 0 (o->hp = 0). */
int b4w_part_hits(Obj *o, int type, int tb, int shootable);
int b4w_window_left(void);                     /* frames of the 48-frame window left (0 = hittable) */
/* MM4's boss-hit flash in the BG-body rooms (L_DE72): 1 on the frames MM4 whitens BG palettes 1-3 and
 * sprite palettes 2-3 (the window's frames with bit 1 set) */
int b4w_flash_white(void);   /* MM4 whitens only where $DD5E[stage] = 0: stages $08 $09 $0C $0D $0E (scr $0B); call it only there */

/* ---- the fight ---- */
/* Move the object in slot s to slot 8: its new slot. MM6's loop runs slots high to low, so the moved AI
 * runs AGAIN in slot 8 this same frame: return right after the move and start the AI with
 * "if (b4w_moved_now(o)) return;" to run once a frame (or count that second run on purpose, as Mothraya /
 * Square Machine do: timer = $FF at the move, so the slot-8 run is MM4's tick 0 there). */
int b4w_to_slot8(int s);
int b4w_moved_now(const Obj *o);               /* 1 = o is in slot 8 and was moved there this frame */
void b4w_start_bar(Obj *o);                    /* $0642 on, o->hp = -1 (empty bar); MM4 $0132 = $8F */
/* MM4's fill (+1 when (t & 7) == 0, t = the boss's own frame count since the fill began, as MM4's
 * entity_tick): 1 when full (o->hp = $1B) */
int b4w_fill_bar(Obj *o, int t);
void b4w_lock_input(int on);                   /* MM4 player state 9 (player_death_freeze) while the bar fills */
void b4w_boss_music(int k);                    /* MM4 $11 (stage $0F: $45) */

/* ---- BG palettes (MM6 $0360-$036F through mm6_crossover4.c's stage colours) ----
 * b4w_bg_rows: rows 1-3 (9 colours: row 1 c1-c3, row 2, row 3) as the stage's colours (they survive
 * mm6_crossover4.c's palette check); call every frame you want them (cheap when unchanged).
 * b4w_bg_fade: MM4 L_E429-style "target - level" (below $00 -> $0F). */
void b4w_bg_rows(int k, const uint8_t c9[9]);
void b4w_bg_fade(const uint8_t target9[9], int level, uint8_t out9[9]);
/* sprite palettes 2-3 whiteout on the flash frames (saved in / restored from `save6`, 6 bytes the caller
 * keeps in RAM, e.g. a part's spare fields; pass NULL to skip the sprites) */
void b4w_spr_white(int on, uint8_t *save6);
/* sprite palettes 2-3 colours 1-3 set to c6 (SP2 c1-c3, SP3 c1-c3: e.g. the room's MM4 colours read from the
 * ROM), or all white when white != 0 (MM4 L_DE72); call every frame while the boss owns them */
void b4w_spr_rows(const uint8_t c6[6], int white);

/* ---- MM4's victory handler $29 (35:$A8EE: Mothraya, Square Machine, Metall Daddy, Tako Trash) ----
 * Call b4w_boss_death(o) on the kill frame (o = the boss, any slot; it stays as the controller, hidden)
 * and start each of the boss kind's AIs with "if (b4w_dying(o)) return;". It: blacks out BG palettes
 * 1-3 (hides a BG body), removes every other enemy slot, MM4's $3C/$62 explosion at the boss, strobes
 * the backdrop $0F/$20 every 4 frames for 144 frames, then (player standing) ends the splits, fanfare,
 * 255 frames of MM4's victory pose wait ($0148 = $FF), then MM6's teleport out ($F0 = 1: mm6_wily4.c
 * chains to the Cossack / Wily map). The input is locked from the kill on.
 * A boss file that shows a split layer keeps asking for it while b4w_dying_phase(o) is B4W_D_STROBE /
 * B4W_D_POSE (MM4 resets its split at the pose; with the body black the picture is the same) and stops
 * at B4W_D_OUT. b4w_dying() also runs the explosion object the death spawns (phase $FF, any slot). */
enum { B4W_PH_DEATH = 0xE0 };                  /* boss phase values >= $E0 belong to the death */
enum { B4W_D_STROBE = 1, B4W_D_POSE = 2, B4W_D_OUT = 3 };
void b4w_boss_death(Obj *o);
int b4w_dying(Obj *o);                         /* 1 = the death runs (this object is the controller or gone) */
int b4w_dying_phase(const Obj *o);             /* 0 alive, else B4W_D_* */
int b4w_death_running(int k);                  /* 1 while a $29 death runs on stage k (for parts) */

/* ---- MM4 movement / aim helpers ---- */
/* MM4 entity_aim_setup ($F8xx family): speed (8.8) toward the player from (ex, ey) world px; MM6-signed
 * vx / vy (y + = down). */
void b4w_aim(int ex, int ey, int speed, int *vx, int *vy);

/* ---- QA: MM6_B4W_TRACE=1 prints the base's events (hits, bar, death) ---- */
int b4w_tracing(void);
/* QA: MM6_B4W_SEED=8 hex digits sets MM4's $E4-$E7 (EN_RNG4_*) on the bar-full frame (b4w_fill_bar), to
 * compare a fight with an MM4 recomp frame log: give MM4's bytes at the end of the frame BEFORE its bar-full
 * frame (MM4 steps the LFSR in its background task after the objects ran; the framework before them) */

/* ---- K4a's bosses ---- */
AiFn b4w_mothraya_ai(uint8_t type);            /* [K4a] $87 Mothraya (+ $88 spike, $89 plate, children as $87) */
void b4w_mothraya_frame(int k);
AiFn b4w_square_ai(uint8_t type);              /* [K4a] $95 Square Machine (+ $96 lifts, $99 solids, shots as $95) */
void b4w_square_frame(int k);
/* ---- other workers: add your lookups below (one line each, your tag) ---- */
AiFn b4w_metall_ai(uint8_t type);              /* [W4a] $A6 Metall Daddy (+ $67 upper box; Mets, dust, quake as $A6) */
AiFn b4w_tako_ai(uint8_t type);                /* [W4a] $AB Tako Trash (+ $AC boxes, $AF platforms; shots as $AB) */
void b4w_tako_frame(int k);
AiFn b4w_roach_ai(uint8_t type);               /* [K4b] $9E/$A2 Cockroach Twin (+ shots / fireballs as $9E), $45 floors */
void b4w_roach_frame(int k);
AiFn b4w_catcher_ai(uint8_t type);             /* [K4b] $92 Cossack Catcher (+ $93 claw; shots, scene actors as $92) */
void b4w_catcher_frame(int k);
AiFn b4w_wm4_ai(uint8_t type);                 /* [W4b] $BC/$C0/$27 Wily Machine 4 (+ $BB base, $01 thrusters; shots, blasts as $BC) */
AiFn b4w_capsule_ai(uint8_t type);             /* [W4b] $C4 Wily Capsule + the final scene (shots, orbs, fireballs, beams as $C4) */
#endif
