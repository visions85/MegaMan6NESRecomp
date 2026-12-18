/* [D5a] Mega Man 5's castle bosses in MM6 (Dark Man 1-4, Wily 1-4 = crossover 68-75): the shared base
 * (mm6_boss5w.c), the MM5 sibling of mm6_boss4w. API PUBLISHED FIRST (2026-12-17) for D5b (Dark Man 3 / 4 +
 * scene), W5a (Big Pets, Circring Q9), W5b (Wily Press, Wily Machine 5 -> capsule) and H5 (Wily 3 hub /
 * refights): read this before relying on it. Need something else? Add a small function in your own file, or a
 * small tagged one here (your tag), and report it; do not change the meaning of what is here.
 *
 * Research: tools/crossover/mm5/MM5_ENDGAME_BOSSES.md (1.2 deaths, 1.4 helpers, 1.5 hit rules, 1.6 windows,
 * 2.0 the shell, 5.1 the base, 6 / 6.1 rows and picks).
 *
 * KINDS: castle objects need a kind first: see mm6_enemies5x.h (D5a). Define en5x_<you>_kind (+ _types) in
 * your own file to get your types onto a stage with the anims you show.
 *
 * HOOKING A BOSS IN (no edit of this base needed): define in your own file
 *     AiFn b5w_<you>_ai(uint8_t mm5_type)   your AIs by MM5 type (NULL = not yours)
 *     void b5w_<you>_frame(int k)          optional: once a frame on castle stage k (68-75), frame end
 * (weak defaults in mm6_boss5w.c; mm6_enemies.c ai5_for asks mm6_boss5w() for every MM5 type, castle stages
 * included; an AI of a type shared with the Robot Master stages must check mm6x_is_mm5x(o->stage)).
 *
 * All state lives in NES RAM / object RAM (no C statics; savestates, rewind, netplay):
 *   - the boss's own Obj fields, the parts' fields (MM5 also keeps bookkeeping in parts);
 *   - en_stage_ram(): NOT used by this base; a boss file that uses it says which bytes, only while its room
 *     is live;
 *   - the intro shell and the generic death keep their state in the boss object's own fields (phase values
 *     >= B5W_PH_SHELL / B5W_PH_DEATH belong to the base: boss AIs never use phase >= $D0).
 *
 * MM5 RULES (MM5_ENDGAME_BOSSES.md 1.5 / 1.6):
 *   - damage: b5w_row(w, t) = bank w $A800 + t (w 0 buster, 1 Water, 2 Gyro, 3 Crystal, 4 Napalm, 5 Arrow,
 *     6 Stone, 7 Gravity, 8 Charge, 9 Star, A Rush Coil, B Rush Jet, C Beat = bank $0C), read from the ROM.
 *     b5w_shot_dmg maps an MM6 inbox byte to MM5's damage: the buster 1 (full charge 3) when its row entry is
 *     non-zero, else a tink; MM5 weapons their row & $7F (0 = tink; Gravity Hold / Charge Kick 0 = nothing);
 *     the chart's themed picks (mm6_weak.c k_mm5x, clamped above the buster entry and below the best MM5
 *     entry); other weapons the buster's 1 (Plant Barrier / Centaur Flash / Time Stopper 0 unless a pick).
 *   - shape bit 6 (shootable) clear: damaging hits deflect (b5w_hits shootable = 0).
 *   - 48-frame window after a boss hit (stun $30; MM6 $0640 like the Robot Masters' bosses): every hit in
 *     it uses up the shot and does nothing. MM5's full-charge pierce (target hp < 4) is not modelled: MM6's
 *     shot code decides whether a charged shot goes on.
 *   - the bar: the boss runs in slot 8 (b5w_to_slot8); O_HP of slot 8 is MM6's bar while $0642 != 0;
 *     o->hp = MM5 hp - 1 (28 = full = $1B; death when it would go below 0). MM5's fill: +1 every 4th frame
 *     (1C:$8477, sound $26 = MM6 $31), 112 frames, then the player is released.
 *   - Water Wave / Star Crash with bit 7 in a projectile's row delete it: mm6_enemies5_shots.h wiped5 / class5
 *     / hits5 (MM5 children spawned as their parent's kind).
 *
 * MUSIC: castle boss music (MM5 $0A; the capsule $16) = b5w_boss_music(k); victory $11 via MM6's fanfare. */
#ifndef MM6_BOSS5W_H
#define MM6_BOSS5W_H
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include <stdint.h>

/* ---- lookups (mm6_enemies.c ai5_for, mm6_crossover.c frame end) ---- */
AiFn mm6_boss5w(uint8_t type);                 /* any MM5 castle AI written on this base, or NULL */
void mm6_boss5w_frame(int k);                  /* once a frame on an MM5 castle stage (68-75), frame end */
/* per-worker hooks (weak in mm6_boss5w.c; define yours in your own file) */
AiFn b5w_d5a_ai(uint8_t type);   void b5w_d5a_frame(int k);   /* [D5a] Dark Man 1 / 2, the intro shell */
AiFn b5w_d5b_ai(uint8_t type);   void b5w_d5b_frame(int k);   /* [D5b] */
AiFn b5w_w5a_ai(uint8_t type);   void b5w_w5a_frame(int k);   /* [W5a] */
AiFn b5w_w5b_ai(uint8_t type);   void b5w_w5b_frame(int k);   /* [W5b] */
AiFn b5w_h5_ai(uint8_t type);    void b5w_h5_frame(int k);    /* [H5] */
AiFn b5w_e5_ai(uint8_t type);    void b5w_e5_frame(int k);    /* [E5] */

/* ---- MM5 data ---- */
/* MM5 PRG byte: 8 KB bank as MM5 maps it, addr >= $C000 = the fixed banks $1E/$1F */
uint8_t b5w_rd(unsigned bank, unsigned addr);
int b5w_row(int w, int type);                  /* MM5 damage table w (0-$C) for MM5 type (raw: bit 7 kept) */
int b5w_contact(int type);                     /* 1C:$85C3 + type */
/* spawn-code numbers (1B tables): type $9AD2, flags $9A42, shape $9B62, sub $9BF2, hp $9C82, velocity index
 * $9D12 -> xvel (8.8, 1B:$9DA2 lo / $9DAA hi); -1 for a bad code */
int b5w_code_type(int code);
int b5w_code_shape(int code);
int b5w_code_sub(int code);
int b5w_code_hp(int code);
int b5w_code_xvel(int code);
/* contact half sizes of an MM5 shape byte (low 6 bits = box; F:$F0F1 W / F:$F0B1 H), as MM6 hitbox sizes
 * (full width / height for en_hitbox) */
void b5w_shape_box(int shape, int *w, int *h);

/* ---- themed rows (mm6_weak.c k_mm5x, WEAKNESS_CHART.md "MM5 Endgame") ---- */
enum { B5W_DM1 = 0, B5W_DM2 = 1, B5W_DM3 = 2, B5W_DM4 = 3, B5W_BIGPETS = 4, B5W_CIRCRING = 5, B5W_PRESS = 6,
       B5W_WM5 = 7, B5W_CAPSULE = 8, B5W_BOSSES = 9, B5W_NOTHEMED = -1 };
int b5w_themed(int tb, uint8_t v);             /* the chart's themed damage of inbox byte v on boss tb, -1 none */

/* ---- hits ---- */
enum { B5W_NONE = 0, B5W_HURT = 1, B5W_KILLED = 2, B5W_TINK = 3 };
/* MM5 damage of inbox byte v on MM5 type `type` (themed boss tb or -1): >= 0 damage (0 = tink / nothing),
 * -1 = not a hit (empty / shield bytes) */
int b5w_shot_dmg(int type, uint8_t v, int tb);
/* The boss slot's check (MM5 1C:809D / 1C:818D): reads and clears o's inbox. Ignored while the 48-frame window
 * runs (o->flash blinks as MM6's bosses: MM5's hit-flash record). shootable = MM5 shape bit 6. dmg > 0: sound,
 * window 48, o->hp -= dmg; KILLED when it goes below 0 (o->hp = -1). No fate is set: call b5w_boss_death
 * (or your own handler) on KILLED. */
int b5w_hits(Obj *o, int type, int tb, int shootable);
/* A non-boss part with hp (MM5: stun 8, no boss window): o->hp -= dmg, KILLED at <= 0 (o->hp = 0) */
int b5w_part_hits(Obj *o, int type, int tb, int shootable);
int b5w_window_left(void);                     /* frames of the 48-frame window left (0 = hittable) */
/* MM5's BG-boss hit flash (fixed $E208: Big Pets, Circring Q9, Wily Press, WM5, capsule): 1 on the frames
 * MM5 whitens BG palettes 1-3 (alternate stun phases of the window) */
int b5w_flash_white(void);

/* ---- barrier pieces (Dark Man 2's $92, Dark Man 4's $99; user's rule 2026-12-17) ----
 * Only the buster (MM6's buster / Rush adaptors, MM3's Rush) bounces off them; every other weapon (MM5's and
 * every other game's) passes through. Call every frame for the piece: sets o->cls to contact damage
 * `contact` and a class that deflects (buster selected) or lets the shot pass (anything else). */
void b5w_barrier_class(Obj *o, int contact);
int b5w_buster_selected(void);                 /* 1 = the selected weapon fires the buster (MM6 P / adaptors, MM3 Rush) */

/* ---- the fight ---- */
/* Move the object in slot s to slot 8: its new slot (b4w_to_slot8). MM6's loop runs slots high to low, so the
 * moved AI runs AGAIN in slot 8 this frame: return right after the move and start the AI with
 * "if (b5w_moved_now(o)) return;" to run once a frame. */
int b5w_to_slot8(int s);
int b5w_moved_now(const Obj *o);
void b5w_start_bar(Obj *o);                    /* $0642 on, o->hp = -1 (empty bar) */
/* MM5's fill (1C:$8477: +1 when (t & 3) == 0, t = MM5's $9D frame counter or the fill's own count): 1 when
 * full (o->hp = $1B) */
int b5w_fill_bar(Obj *o, int t);
void b5w_lock_input(int on);                   /* MM5 player state $19 (frozen) while the boss appears / fills */
void b5w_boss_music(int k);                    /* MM5 $0A (k 75 with the capsule: call mm6_music_mm5_scene($16) yourself) */
int b5w_player_standing(void);                 /* the player stands on the floor (MM6 $94 != 7 airborne) */
int b5w_player_free(void);                     /* MM5 player state 0: placed, not READY / beaming in */

/* ---- the intro shell (type $B3, 0A:$A2B3) for Dark Man 1-3 (t = MM5 stage 8-10) ----
 * The $B3 placement at (216, 0) of the boss screen: drops with gravity (yvel -= $40, terminal $F9) to y 176
 * (0A:$A3B4[t]) showing the code's sub-type held at phase 0, freezes the player (state $19), boss music, the
 * bar from 0 (+1 every 4th frame, 112 f), then the morph: type 0A:$A3D8[t] (here the same object keeps its
 * kind: one kind holds every anim), sub 0A:$A3CC[t], shape 0A:$A3E4[t], hp 28, player released, and calls the body AI
 * from then on. Use: in your $B3 AI (by stage) call b5w_shell(o, body) every frame; it returns 1 while the
 * shell runs (return), 0 once the body runs (it has called body(o) already that frame). The morph leaves
 * o->phase = 0, o->timer = 0 and the body in slot 8; the body AI starts with "if (b5w_moved_now(o)) return;"
 * only if it wants one run a frame (the shell already guards its own moves). The spawn code's xvel (MM5
 * keeps it through the morph: Dark Man 1 walks at it) is in o->vx (sign: +), the morph's sub in
 * b5w_shell_sub(o->stage), its shape in b5w_shell_shape(o->stage). */
enum { B5W_PH_SHELL = 0xD0 };                  /* phase values $D0-$DF: the shell */
int b5w_shell(Obj *o, AiFn body);
int b5w_shell_sub(int k);                      /* 0A:$A3CC[t] (t = MM5 stage) */
int b5w_shell_shape(int k);                    /* 0A:$A3E4[t] */
int b5w_shell_type(int k);                     /* 0A:$A3D8[t]: the MM5 type the shell becomes */

/* ---- MM5's death $B4 (0A:$A129: the Dark Men; Robot Master style) -> mm6_wily5_boss_down ----
 * Call b5w_boss_death(o) on the kill frame (o = the boss in slot 8; it stays as the controller, hidden) and start
 * the boss kind's AI with "if (b5w_dying(o)) return;". It: music $F0 (stop), every other enemy slot removed
 * (1C:$84BF), MM5's pieces at the boss (13 of the 16: MM6's free slots; sound $1D), 255 frames, then (player standing)
 * the victory: MM5 player state $18 (fanfare, $11) then the stage clear through mm6_wily5_boss_down(k, hold)
 * (the castle chain: next stage / scene). The input is locked from the kill on.
 * Other deaths (W5a's $AD blackout, W5b's $A9 / $C0) are their owners'; they end with mm6_wily5_boss_down too. */
enum { B5W_PH_DEATH = 0xE0 };                  /* boss phase values >= $E0 belong to the death */
/* The death's pieces are drawn with MM5's type $03 sub $19 (anim bank $12): list {0x03, B5W_PIECE_ANIM,
 * B5W_PIECE_ANIM} among your kind's extra anims (en5x_<you>_kind); without it the death shows one MM6 explosion. */
enum { B5W_PIECE_ANIM = 0x19 };
void b5w_boss_death(Obj *o);
int b5w_dying(Obj *o);                         /* 1 = the death runs (this object is the controller or gone) */
int b5w_death_running(int k);                  /* 1 while a $B4 death runs on stage k (for parts: delete yourselves) */

/* ---- BG palettes / sprite rows (the same as the MM4 base; MM5 castle colours through mm6_crossover5.c) ---- */
void b5w_bg_rows(int k, const uint8_t c9[9]);  /* rows 1-3 colours 1-3 (stage colours that survive the palette check) */
void b5w_bg_fade(const uint8_t target9[9], int level, uint8_t out9[9]);   /* 1C:$8420 "target - level" (< 0 -> $0F) */
void b5w_spr_rows(const uint8_t c6[6], int white);

/* ---- MM5 movement / aim helpers ---- */
/* MM5's aim (fixed $F1xx, MM4's entity_aim_setup at MM5's address): speed (8.8) toward the player from (ex, ey)
 * world px; MM6-signed vx / vy (y + = down). Same arithmetic as b4w_aim. */
void b5w_aim(int ex, int ey, int speed, int *vx, int *vy);

/* ---- QA: MM6_B5W_TRACE=1 prints the base's events (shell, hits, bar, death) ---- */
int b5w_tracing(void);

/* ---- other workers: add small shared helpers below (one line each, your tag) ---- */
void b5w_victory(Obj *o);                      /* [W5a] another death's end (W5a's $AD): the $B4 tail from "player standing" on (b5w_dying runs it: fanfare, 255-frame pose, teleport, mm6_wily5_boss_down) */
#endif
