/* MM2 x MM6 crossover: cartridge expansion and the Mega Man 2 data source. */
#ifndef MM6_CROSSOVER_H
#define MM6_CROSSOVER_H
#include <stddef.h>
#include <stdint.h>

/* The expanded cartridge: MM6's 512 KB stock PRG plus 4.5 MB appended = 5 MB
 * (640 8 KB banks). Physical bank layout of the appended region: */
#define MM6X_STOCK_BANKS 64u
#define MM6X_TOTAL_BANKS 640u
#define MM6X_MM2_FIRST   64u   /* MM2 (USA) PRG, 32 banks: MM2 16 KB bank n = 64+2n, 65+2n */
#define MM6X_MM2_BANKS   32u
#define MM6X_MM3_FIRST   160u  /* MM3 (USA) PRG (32 banks) then CHR-ROM (16 banks): 160-207 */
#define MM6X_MM3_TSA_FIRST 208u /* MM3 stage j: TSA 208+2j, map 209+2j */
#define MM6X_MM3_CHR_FIRST 224u /* MM3 stage BG CHR, 4 KB per stage: 224-227 */
#define MM6X_MM3_LISTS   228u  /* MM3 object lists, 1 KB per stage */
/* Mega Man 4 (USA, Rev 1 or Rev 0; CHR-RAM, PRG only). Aliases: $B0-$BF
 * stage TSA/map (stage j: $B0+2j TSA, $B1+2j map); $78-$7B music (worker P,
 * mm6_music.c: MM4 PRG bank n = physical MM6X_MM4_FIRST + n); reserved for
 * later steps: $C0-$CF enemies, $D0-$DF intro. */
#define MM6X_MM4_FIRST   262u  /* MM4 PRG, 64 banks: MM4 8 KB bank n = 262+n (262-325) */
#define MM6X_MM4_BANKS   64u
#define MM6X_MM4_TSA_FIRST 326u /* MM4 stage j: TSA 326+2j, map 327+2j (326-341) */
#define MM6X_MM4_CHR_FIRST 342u /* MM4 stage j BG CHR at the start, 4 KB each: 342-345 (other rooms: mm6_crossover4.c) */
#define MM6X_MM4_CHR_BANKS 4u
#define MM6X_MM4_LISTS   346u  /* MM4 per stage 1 KB: object list, scroll config pointers + configs */
#define MM6X_MM4_ENEMIES 347u  /* reserved: MM4 enemies, 16 banks (347-362) */
#define MM6X_MM4_INTRO   363u  /* MM4 boss intro (mm6_intro.c): boss j bank pair 363+2j/364+2j, aliases $D0+2j/$D1+2j */
#define MM6X_WEAPONS4    379u  /* MM4 weapons (mm6_weapons.c): sprite bank pair 379/380, aliases $E0/$E1 */
/* Mega Man 5 (USA; PRG + CHR-ROM, mm6_crossover5.c), worker S's side:
 *   381-412 MM5 PRG (32 banks), 413-444 MM5 CHR-ROM (32 x 8 KB = 1 KB bank b
 *   at physical 413 + b / 8), 445-460 stage TSA/map (stage j: TSA 445+2j,
 *   map 446+2j), 461-464 stage BG CHR at the start (4 KB each), 465 lists (1 KB
 *   per stage: object list, scroll config pointers + configs, as MM4's),
 *   466-481 reserved: MM5 enemies, 482-497 reserved: MM5 intro; 498/499 weapons.
 * Aliases: the stage TSA/map aliases $B0-$BF are MM4's or MM5's by the stage
 * chosen: mm6_crossover_choose(k) points all 16 at MM4 stage j's banks for k
 * 16-23 and at MM5 stage j's for k 24-31 ($B0+2j TSA, $B1+2j map), only when
 * the game changes; savestates re-choose (mm6.crossover record) and so remap.
 * The later MM5 enemy / intro steps can do the same with $C0-$CF / $D0-$DF
 * (MM4's enemies / intro) from their own stage-entry code. */
#define MM6X_MM5_CHR_FIRST 413u
#define MM6X_MM5_TSA_FIRST 445u
#define MM6X_MM5_STCHR_FIRST 461u
#define MM6X_MM5_LISTS   465u
#define MM6X_MM5_ENEMIES 466u  /* reserved, 16 banks */
#define MM6X_MM5_INTRO   482u  /* reserved, 16 banks */
#define MM6X_WEAPONS5    498u  /* MM5 weapons (mm6_weapons.c): sprite bank pair 498/499, aliases $E2/$E3 */
/* Mega Man 1 (USA; UNROM, CHR-RAM, PRG only; MM1_FRAMEWORK.md section 2; the
 * PRG, stage TSA/map, BG CHR and lists are written, the rest is reserved):
 *   500-515 MM1 PRG (MM1 16 KB bank n = 500+2n, 501+2n), 516-527 stage TSA/map
 *   (stage j: TSA 516+2j, map 517+2j), 528-530 stage BG CHR at the start (4 KB
 *   each), 531 lists (1 KB per stage, as MM4's), 532-543 enemies (stage j: pair
 *   532+2j), 544-555 intro (boss j: pair 544+2j), 556/557 weapons; 558-639 free.
 * Aliases: MM1 stage j joins the three game-switched ranges ($B0+2j TSA/map,
 * $C0+2j enemies, $D0+2j intro, j = 0-5); fixed $E4/$E5 weapons, $E6/$E7 music. */
#define MM6X_MM1_FIRST   500u
#define MM6X_MM1_BANKS   16u
#define MM6X_MM1_TSA_FIRST 516u
#define MM6X_MM1_STCHR_FIRST 528u
#define MM6X_MM1_LISTS   531u
#define MM6X_MM1_ENEMIES 532u
#define MM6X_MM1_INTRO   544u
#define MM6X_WEAPONS1    556u  /* MM1 weapons: sprite bank pair 556/557, aliases $E4/$E5 */
#define MM6X_MM1_STAGES  6     /* crossover stages 32-37: cut ice bomb fire elec guts */
#define MM6X_STAGES      38    /* crossover stages: 0-7 MM2, 8-15 MM3, 16-23 MM4, 24-31 MM5, 32-37 MM1 */
/* Mega Man 5 (USA) (worker P's side of the MM5 API, agreed with worker S):
 * - PRG: MM5 8 KB bank n = physical MM6X_MM5_FIRST + n (381-412);
 * - aliases $7C ($18 code), $7D ($19 data), $7E ($1A extra): MM5's sound
 *   driver (mm6_music.c), set once at enable like the MM2-MM4 drivers' ($7F free);
 * - stages 24-31 = MM5 stage k - 24 (gravity wave stone gyro star charge
 *   napalm crystal), chosen with mm6_crossover_choose(k), ready when
 *   mm6_crossover_stage_ready(k); boss k beaten = mm6_bosses bit k;
 * - mm6_select.c: --mm-rom-dir calls mm6_crossover_set_mm5_rom for an MM5 (USA) file. */
#ifndef MM6X_MM5_FIRST
#define MM6X_MM5_FIRST   381u
#endif
/* Source game g (1 MM1, 2-5 MM2-MM5) of crossover stage k, and its stages
 * first .. first + count - 1 (the game-switched alias ranges loop over these). */
static inline int mm6x_game_of(int k) { return k >= 32 ? 1 : 2 + k / 8; }
static inline int mm6x_game_first(int g) { return g == 1 ? 32 : 8 * (g - 2); }
static inline int mm6x_game_count(int g) { return g == 1 ? MM6X_MM1_STAGES : 8; }
int mm6_crossover_set_mm5_rom(const char *path);
int mm6_crossover_has_mm5(void);

/* --mm2-rom FILE: validated Mega Man 2 (USA). Returns 0 when it is not. */
int mm6_crossover_set_mm2_rom(const char *path);
/* Called from power-on: expands once per cartridge load. */
void mm6_crossover_power(void);
int mm6_crossover_has_mm2(void);
/* --mm3-rom FILE: validated Mega Man 3 (USA) (PRG + CHR). */
int mm6_crossover_set_mm3_rom(const char *path);
int mm6_crossover_has_mm3(void);
const uint8_t *mm6_crossover_mm3(void);   /* 256 KB PRG then 128 KB CHR, or NULL */
/* --mm4-rom FILE (and --mm-rom-dir): Mega Man 4 (USA) Rev 1 or Rev 0 (mm6_crossover4.c). */
int mm6_crossover_set_mm4_rom(const char *path);
int mm6_crossover_has_mm4(void);
const uint8_t *mm6_crossover_mm4(void);   /* 512 KB PRG, or NULL */
/* --mm1-rom FILE (and --mm-rom-dir): Mega Man (USA) (mm6_crossover1.c). */
int mm6_crossover_set_mm1_rom(const char *path);
int mm6_crossover_has_mm1(void);
const uint8_t *mm6_crossover_mm1(void);   /* 128 KB PRG, or NULL */
/* --mm2-stage NAME (heat|air|wood|... cut|ice|...): converted crossover stage in MM6's stage 0 slot. */
int mm6_crossover_set_stage(const char *name);
/* QA: --mm2-checkpoint FRAME:PAGE, respawn page after the next death. */
int mm6_crossover_set_checkpoint(const char *value);
void mm6_crossover_frame(uint32_t frame);
/* QA: --mm2-dump FILE writes the patched PRG (local checks only: it holds ROM data). */
int mm6_crossover_set_dump(const char *path);
/* MM6's stage 0 slot reads crossover stage k (0-7 MM2 heat..crash, 8-15 MM3
 * needle..shadow, 16-23 MM4 bright toad drill pharaoh ring dust dive skull =
 * MM4 stage k - 16, 24-31 MM5 gravity wave stone gyro star charge napalm
 * crystal = MM5 stage k - 24, 32-37 MM1 cut ice bomb fire elec guts = MM1 stage
 * k - 32) or stock Blizzard Man (-1). The select page calls this. */
int mm6_crossover_choose(int k);
int mm6_crossover_current(void);
/* The current stage when it is an MM2 one (0-7), else -1: for the MM2 modules. */
int mm6_crossover_mm2_current(void);
int mm6_crossover_installed(void);
int mm6_crossover_stage_ready(int k);
/* --mm2-stage (QA), or -1: the stage Blizzard Man's cell starts on. */
int mm6_crossover_qa_stage(void);
/* Collision at world pixel (x, y) of crossover stage k (0 air, 1 solid, 3 ladder
 * top (MM3), 4 ladder, 5 ice, 8 water, 15 spikes / damage), for the enemy AIs. */
int mm6_crossover_mm2_tile(int stage, int x, int y);
/* Cells that change at run time (MM3: Proto Man's walls = group 1, Gemini's
 * breakable blocks = group 2). switch_at: the unswitched cell at world px
 * (x, y) of stage k in that group (0 = any), or -1; switch: make it air and
 * blank (MM6's $0340 bit: kept until the stage is entered again). */
int mm6_crossover_switch_at(int k, int x, int y, int group);
void mm6_crossover_switch(int k, int cell);
void mm6_crossover_switch_group(int k, int group);
/* [E3] The inverse of mm6_crossover_switch (MM4 Ring Man's bridges, group 5: cells
 * $09 / $8C, ids shared by (picture, x16, y16) across pages): clear the cell's $0340
 * bit (solid and drawn again) and redraw it where its page is in a nametable now. */
void mm6_crossover_unswitch(int k, int cell);
void mm6_crossover_unswitch_group(int k, int group);
/* MM1 Elec Man's boss-room floor cells: a ladder, switched = solid (mm6_crossover1.c) */
#define SW_ELEC_FLOOR 8
/* [E3] The cell of the group (0 = any) at world px (x, y) of stage k, switched or
 * not, or -1; *on (may be NULL) = 1 while it is switched. */
int mm6_crossover_cell_at(int k, int x, int y, int group, int *on);
/* MM2 Crash Bomber walls ($57 16x32, $2D 16x64; Flash Man's stage): their
 * cells are solid terrain until broken. crash_blast: break every standing wall
 * with a cell overlapping the world box [x0,x1) x [y0,y1) of the current
 * stage (a Crash Bomber explosion; mm6_wpn_crash.c), returns how many cells
 * were hit. crash_wall_closed: 1 while a standing wall cell of stage k lies in
 * column x between y0 and y1 (the wall sprite's AI). */
int mm6_crossover_crash_blast(int x0, int y0, int x1, int y1);
int mm6_crossover_crash_wall_closed(int k, int x, int y0, int y1);
void mm6_crossover_register(void);
/* JSON fields (no braces) for the TCP command. */
int mm6_crossover_json(char *out, size_t cap);
#endif
