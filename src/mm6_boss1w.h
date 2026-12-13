/* [B1a] Mega Man 1's Wily castle bosses in MM6 (Wily 1-4 = crossover 63-66): the shared base (mm6_boss1w.c),
 * sibling of mm6_boss4w.c / mm6_boss3w.c. API PUBLISHED FIRST (2026-12-13) by B1a for B1b (Copy Robot), B1c
 * (Wily Machine 1, refights, set pieces) and H1: read this before relying on it. Need something else? Add a
 * small, clearly marked function in your own file (or ask B1a via the lead); do not change the meaning of what
 * is here.
 *
 * Research: tools/crossover/mm1/MM1_WILY_BOSSES.md (1.2 what follows each boss, 1.4 hit rules, 1.5 windows,
 * 5.1 the base, 6 / 6.1 damage rows and themed picks). MM1 code: mm1-plasticsmoke (fixed_camera_scroll.asm
 * boss_defeated $CA2D, fixed_sequences.asm spawn_death_orbs $C32A, fixed_entity_util.asm boss_hp_fill_tick
 * $F39B, fixed_weapons.asm hit_flash_palette).
 *
 * Hooking a boss in: write a lookup `AiFn b1w_<name>_ai(uint8_t type)` in your own file, declare it at the end
 * of this header (one line, your tag) and add it to mm6_boss1w() in mm6_boss1w.c (one line). mm6_boss1w() is
 * asked by mm6_enemies.c ai1_for before S1's stand-ins (mm6_boss1x_stub.c). Frame-end work: add a line to
 * mm6_boss1w_frame() (called once a frame on 63-66 from mm6_crossover.c, after the objects ran).
 * Kinds: S1's pseudo types (mm6_enemies1x.h: $86 Yellow Devil, $87 Copy Robot, $88 CWU-01P, $89 Wily Machine),
 * one object placed in the boss room; children are spawned as the same type (en_spawn) and told apart by
 * their own fields. Extra MM1 anims a kind shows: the hook mm6_boss1x_anims (mm6_enemies1x.h) is defined in
 * mm6_boss1w.c and asks the base (the death orbs $5F for every boss kind) and each boss file: add one line there
 * calling your `int b1w_<name>_anims(int type, uint8_t *ids, int cap)` (return 0 for other types). Children
 * with phase $FF and O_INDEX $FF are the base's death orbs (b1w_dying runs them): do not use phase $FF.
 *
 * All state lives in NES RAM / object RAM (no C statics; savestates, rewind, netplay):
 *   - the boss's own Obj fields and its children's;
 *   - en_stage_ram() (16 bytes per stage, savestated) on 63-66: bytes 0-11 belong to the stage's boss file
 *     while its room is live (say which in your file); 12-13 are this base's (hit-flash timer, death clock);
 *     14-15 the MM1 framework's (EN1_RAM_DROP / EN1_RAM_RNG). Set pieces / castle enemies (B1c) use object
 *     fields only, or bytes 0-11 outside a boss room (say which).
 *   - the death (b1w_boss_death) keeps its state in the boss object: phase = B1W_PH_DEATH + step, timer, aux.
 *     Boss AIs never use phase values >= $E0 for the object passed to b1w_boss_death.
 *
 * MM1 rules (MM1_WILY_BOSSES.md 1.4 / 1.5):
 *   - damage: b1w_row(mode, w) = F:$FDEE + mode * 8 + w, read from the player's MM1 ROM at run time
 *     (w = MM1 weapon id $5F: 0 P, 1 Cutter, 2 Ice, 3 Bomb, 4 Fire, 5 Thunder, 6 Super Arm, 7 Magnet).
 *     b1w_shot_dmg maps an MM6 inbox byte to MM1 damage: buster = MM1's buster entry x shot power (full charge
 *     3 units), MM1 weapons their entry (zeros kept: still a hit), the chart's themed picks (mm6_weak.c
 *     k_mm1x, clamped above the buster entry and below the best MM1 entry, as b3w / b4w; the Wily Machine
 *     phase-2 row is the user's exception: 2), every other weapon the buster entry (Time Stopper / Plant
 *     Barrier / Centaur Flash 0 unless a pick).
 *   - "0 damage still counts as a hit": iframes start, MM1 sound $1B, the shot is used up (no deflect).
 *   - iframes: F:$C994[mode] (b1w_iframes), counted in MM6's $0640 as MM6's bosses (MM1's $56 is set on the
 *     hit and decremented by the renderer the same frame: N - 1 frames ignored after the hit frame).
 *     b1w_pin_window(n) holds it (the Yellow Devil pins it until the eye closes: one hit per opening).
 *   - no hit spark on Wily 1 / Wily 4 (the Devil and the Machine flash the BG palette instead:
 *     b1w_flash_start, MM1 hit_flash_palette, palette_timer 8); elsewhere the boss blinks (o->flash).
 *   - contact: 4 for every piece, shot and part in a fight (F:$FEBB[mode], b1w_contact).
 *   - Ice Slasher's freeze never applies in these fights (MM1 only freezes with seq_step 0): the base's hit
 *     functions never call it; a child AI that also takes hits through en_take_hits must not either.
 *   - the bar: the boss (or its invisible controller) in slot 8 (b1w_to_slot8); O_HP of slot 8 is MM6's bar
 *     while $0642 != 0; o->hp = MM1 hp - 1 (28 = full = $1B; death when it would go below 0).
 *     MM1's fill (boss_hp_fill_tick): +1 on even frames, sound $18 every 8th frame: 56 frames.
 *
 * Music: MM1 boss music $0B (b1w_boss_music: MM1 queues it when the boss room is entered, before the
 * intro). The death: sounds $FF (stop) and $12 (MM1_WILY_BOSSES.md 1.2). */
#ifndef MM6_BOSS1W_H
#define MM6_BOSS1W_H
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include <stdint.h>

/* ---- lookups (mm6_enemies.c ai1_for, mm6_crossover.c frame end) ---- */
AiFn mm6_boss1w(uint8_t type);                 /* any MM1 castle boss AI written on this base, or NULL */
void mm6_boss1w_frame(int k);                  /* once a frame on an MM1 Wily stage (63-66), frame end */
int b1w_anims(int type, uint8_t *ids, int cap);   /* the base's extra anims for a boss kind (orbs $5F) */

/* ---- MM1 data ---- */
uint8_t b1w_rd(unsigned bank, unsigned addr);  /* MM1 PRG: 16 KB bank 0-6 at $8000, >= $C000 the fixed bank 7 */
int b1w_mode(int k);                           /* the boss mode of Wily stage k: 6 Devil, 7 Copy, 8 CWU, 9 Machine; -1 */
int b1w_row(int mode, int w);                  /* F:$FDEE + mode * 8 + w (MM1 boss damage) */
int b1w_iframes(int mode);                     /* F:$C994[mode] */
int b1w_contact(int mode);                     /* F:$FEBB[mode] (4 for every Wily mode) */

/* ---- themed rows (mm6_weak.c k_mm1x, WEAKNESS_CHART.md "MM1 Wily Castle") ---- */
enum { B1W_DEVIL = 0, B1W_COPY = 1, B1W_CWU = 2, B1W_WM1_1 = 3, B1W_WM1_2 = 4, B1W_BOSSES = 5, B1W_NOTHEMED = -1 };
int b1w_themed(int tb, uint8_t v);             /* the chart's themed damage of inbox byte v on boss tb, -1 none */

/* ---- hits ---- */
enum { B1W_NONE = 0, B1W_HURT = 1, B1W_KILLED = 2, B1W_ZERO = 3 };   /* ZERO: a hit for 0 (still a hit in MM1) */
/* MM1 damage of inbox byte v on boss mode `mode` (themed boss tb or -1): >= 0 damage, -1 = not a hit (empty /
 * shield bytes) */
int b1w_shot_dmg(int mode, uint8_t v, int tb);
/* MM1 enemy-table damage (F:(05:$BF44)[w] + mm1_type, mm6_weapons_mm1_tbl) of v on an MM1 enemy type (CWU's
 * bubble $3A), with the same themed rule (tb) clamped between that type's buster entry and its best MM1 entry;
 * -1 = not a hit */
int b1w_enemy_dmg(int mm1_type, uint8_t v, int tb);
/* The boss check (F:$C8B2 boss arm): reads and clears o's inbox. Ignored while the window runs ($0640 != 0;
 * counted down here once a frame: call it every frame). A hit: sound $1B, window = iframes - 1, o->hp -= dmg
 * (dmg may be 0: B1W_ZERO), KILLED when it goes below 0 (o->hp = -1). Wily 1 / 4 (mode 6, 9, $0A): no blink;
 * the boss file calls b1w_flash_start on the frame MM1's handler sees the new $56 (the Devil: the frame after the
 * hit; the Machine: when $56 has come down to 4); elsewhere o->flash blinks while the window runs. No fate is set: call
 * b1w_boss_death (or your own handler) on KILLED. */
int b1w_hits(Obj *o, int mode, int tb);
int b1w_window_left(void);                     /* frames of the window left (0 = hittable) */
void b1w_pin_window(int n);                    /* $0640 = n (the Devil: 4 every frame until its eye closes; 0 opens) */
/* A part that MM1 hurts through its enemy tables (05:$BEC2 apply_weapon_damage, CWU's bubbles): reads and
 * clears the inbox; *guard is MM1's $0580 once-per-overlap byte (keep it in the part's own field): a shot
 * damages once per continuous overlap. o->hp -= dmg (o->flash on a hit, sound $1B); KILLED at <= 0 (o->hp = 0) */
int b1w_part_hits(Obj *o, int mm1_type, int tb, uint8_t *guard);

/* ---- the fight ---- */
/* Move the object in slot s to slot 8: its new slot. MM6's loop runs slots high to low, so the moved AI runs
 * AGAIN in slot 8 the same frame: return right after the move and start the AI with
 * "if (b1w_moved_now(o)) return;" so it runs exactly once a frame (HANDOFF K4a / W4a). */
int b1w_to_slot8(int s);
int b1w_moved_now(const Obj *o);               /* 1 = o is in slot 8 and was moved there this frame */
void b1w_start_bar(Obj *o);                    /* $0642 on, o->hp = -1 (empty bar), window 0 */
int b1w_fill_bar(Obj *o);                      /* MM1 boss_hp_fill by MM1's frame parity: 1 the frame AFTER the bar reaches $1B (MM1 returns then) */
void b1w_lock_input(int on);                   /* MM1's intro / death freeze of the player (b2w_lock_input) */
void b1w_boss_music(void);                     /* MM1 track $0B */
/* the camera is locked on the boss room (page = the MM6 page of the room: mm6x1_boss_page) */
int b1w_room_locked(const Obj *o);
int b1w_boss_page(int k);                      /* MM6 page of Wily stage k's boss room, -1 */

/* ---- palettes (MM6 $0360-$036F BG, $0370-$037F sprites; MM1 rows as MM6 rows) ---- */
/* MM1 hit_flash_palette: palette_timer 8, the frames MM1 shows its $03F0 queue (the BG all $0F / as MM1)
 * then the stage's own; runs from mm6_boss1w_frame (en_stage_ram byte 12) */
void b1w_flash_start(void);
int b1w_flash_on(void);                        /* 1 while the flash picture is shown */
/* BG row r (0-3) colours 1-3 set to c[3] as the stage's colours (they survive mm6_crossover1.c's palette
 * upkeep); call every frame you want them (cheap when unchanged) */
void b1w_bg_row(int k, int row, const uint8_t c[3]);   /* (ignored while the flash runs: it puts the stage's
                                                           palette back at its end, then mm6_boss1w_frame calls the
                                                           boss's frame hook, which should ask for its rows again) */

/* ---- BG pictures (the Yellow Devil's body, the Wily Machine) ---- */
/* MM1's chr_upload (7:$F0BE): `chunks` chunks of 32 bytes from MM1 bank `bank` page `src_page` ($B0 = $B000)
 * to MM1 CHR page `dst_page` ($18 = PPU $1800: MM1's BG $1000-$1FFF is MM6's $0000-$0FFF), the first `done`
 * chunks only (MM1 sends one a frame); call every frame from the frame hook (CHR-RAM may be reloaded) */
void b1w_chr_upload(unsigned bank, unsigned src_page, unsigned dst_page, int chunks, int done);
/* 16x16 BG cell (4 tiles TL TR BL BR) at an MM1 nametable address ($2000-$27BF, MM1 NT 1 = $2400) into the
 * nametable MM6 shows now; t = NULL blanks it (tile 0). Call from the frame hook (MM6 rewrites NTs itself). */
void b1w_nt_cell(unsigned mm1_addr, const uint8_t t[4]);
void b1w_nt_tile(unsigned mm1_addr, uint8_t tile);

/* ---- MM1's boss death (boss_defeated F:$CA2D) ----
 * Call b1w_boss_death(o, flags) on the kill frame (o = the boss / controller, any slot; it stays hidden as the
 * clock) and start each of the kind's AIs with "if (b1w_dying(o)) return;" (children: it returns 1 while the
 * 32-frame hold freezes them and takes their contact away after it; they may keep moving then, as MM1's
 * entity pass does). Steps: hold 32 frames (the world frozen, the player locked), then the death orbs (anim
 * $5F, MM1's 12 ticks: 3 orbs, then the 12-way ring), sounds $FF + $12, then (B1W_DF_PALETTE: Wily 1's BG row 1
 * colours from F:$CB00, which hides the Devil) 255 frames, then the stage clears (mm6_wily1_boss_down timed so
 * the clear lands on MM1's frame; the tally is dropped as on the Robot Master stages). The player stays locked
 * until the stage ends. B1W_DF_NOORBS: no hold and no orbs (CWU-01P: MM1 goes to the tally at once).
 * Wily Machine phase changes / the ending are B1c's own (do not use this for them unless it fits). */
enum { B1W_PH_DEATH = 0xE0 };
enum { B1W_DF_PALETTE = 1, B1W_DF_NOORBS = 2 };
enum { B1W_D_HOLD = 1, B1W_D_ORBS = 2, B1W_D_WAIT = 3 };
void b1w_boss_death(Obj *o, int flags);
int b1w_dying(Obj *o);                         /* 1 = the death runs (o is the clock, an orb, or a frozen child) */
int b1w_dying_phase(const Obj *o);             /* 0 alive, else B1W_D_* */
int b1w_death_running(int k);                  /* B1W_D_* while a death runs on stage k, else 0 */

/* ---- MM1 movement / aim helpers ---- */
/* aim_velocity_at_player + proportional_velocity (7:$F8C6, bit for bit as mm6_boss1_kit.h k_aim) from
 * (ex, ey) world px at `speed` (8.8) on the major axis: *vx magnitude toward the player (*right = 1 if the
 * player is right of / at ex), *vy MM6-signed (+ = down) */
void b1w_aim(int ex, int ey, int speed, int *vx, int *vy, int *right);

/* ---- QA: MM6_B1W_TRACE=1 prints the base's events (hits, bar, death) ---- */
int b1w_tracing(void);
/* QA: MM6_B1W_RNG_AT=frame:hex[,frame:hex...] (frames = the run's frame numbers, as the traces print them):
 * a boss file calls b1w_qa_rng() right before an MM1 roll; on a listed frame MM1's rng is set to hex first
 * (give MM1's $46 as the MM1 frame log shows it on the frame before the roll) */
void b1w_qa_rng(void);
/* QA: MM6_B1W_RNG=hex sets MM1's rng (en_stage_ram EN1_RAM_RNG) on the bar-full frame (b1w_fill_bar), to
 * compare a fight with an MM1 recomp frame log: give MM1's rng byte at the end of the frame BEFORE the
 * compared frame (HANDOFF K4a) */

/* ---- B1a's bosses ---- */
AiFn b1w_devil_ai(uint8_t type);               /* [B1a] $86 Yellow Devil (eye, pieces, columns, shot as $86) */
void b1w_devil_frame(int k);
int b1w_devil_anims(int type, uint8_t *ids, int cap);
AiFn b1w_cwu_ai(uint8_t type);                 /* [B1a] $88 CWU-01P (controller, bubbles, shots as $88) */
int b1w_cwu_anims(int type, uint8_t *ids, int cap);
/* ---- other workers: add your lookups below (one line each, your tag) ---- */
AiFn b1w_refight_ai(uint8_t type);             /* [B1c] mm6_boss1w_refight.c: $80-$85 refights, $3B trigger, $43 warp */
void b1w_refight_frame(int k);
AiFn b1w_machine_ai(uint8_t type);             /* [B1c] mm6_boss1w_machine.c: $89 Wily Machine 1 (parts, shots, Wily) */
void b1w_machine_frame(int k);
int b1w_machine_anims(int type, uint8_t *ids, int cap);
AiFn b1w_copy_ai(uint8_t type);                /* [B1b] mm6_boss1w_copy.c: $87 Copy Robot (body, pellet, intro, proxy) */
int b1w_copy_anims(int type, uint8_t *ids, int cap);
#endif
