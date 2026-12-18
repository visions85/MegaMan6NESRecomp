/* MM2 x MM6 crossover: cartridge expansion and the Mega Man 2 data source. */
#ifndef MM6_CROSSOVER_H
#define MM6_CROSSOVER_H
#include <stddef.h>
#include <stdint.h>

/* The expanded cartridge: MM6's 512 KB stock PRG plus 4.5 MB appended = 5 MB
 * (640 8 KB banks). Physical bank layout of the appended region: */
#define MM6X_STOCK_BANKS 64u
#define MM6X_TOTAL_BANKS 744u   /* [S4] was 640: banks 640-676 the MM4 castle (below), 677-679 free; [S1] 680-698 the MM1 castle, 699 free;
                                   [HUB] 700-703 the boss rematch room; [S5] 704-740 the MM5 castle, 741-743 free */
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
 *   532+2j), 544-555 intro (boss j: pair 544+2j), 556/557 weapons.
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
/* Mega Man 2's Wily Castle (crossover stages 38-43 = Wily 1-6 = MM2 stages $08-$0D; their
 * data shares MM2 bank (stage & 7) with Heat..Flash and is read from the MM2 PRG at 64-95):
 *   558-569 stage TSA/map (Wily w: TSA 558+2w, map 559+2w), 570-581 enemy sprite banks (pair
 *   570+2w), 582-584 stage BG CHR (4 KB each), 585 lists (1 KB per stage, as MM4's: object
 *   list, scroll config pointers + configs); 586-639 free.
 * Aliases: none of their own. The Wily stages are a fourth set of the game-switched ranges
 * ($B0+2w TSA/map, $C0+2w enemies; no intro yet), re-pointed by mm6_crossover_choose. */
#define MM6X_WILY2_FIRST 38    /* crossover stage of Wily 1 */
#define MM6X_WILY2_STAGES 6
#define MM6X_WILY2_TSA   558u
#define MM6X_WILY2_ENEMIES 570u
#define MM6X_WILY2_CHR   582u
#define MM6X_WILY2_LISTS 585u
/* [S3] Mega Man 3's endgame (crossover stages 44-54; tools/crossover/mm3/WILY3_DESIGN.md): 44-47 Doc Needle /
 * Gemini / Spark / Shadow (MM3 stages $08-$0B), 48 Break Man (MM3 stage $03, Hard Man's bank, from room 13 =
 * screen 24 only), 49-54 Wily 1-6 (MM3 stages $0C-$11; Wily 3 / 5 read their tables from their own bank and
 * their geometry from bank $0D). Read from the MM3 PRG at 160-191 like the Robot Master stages:
 *   586-607 stage TSA/map (stage k: TSA 586+2(k-44), map +1), 608-629 enemy sprite banks (pair 608+2(k-44)),
 *   630-631 lists (1 KB per stage, as MM4's), 632-637 stage BG CHR (4 KB each); 638-639 free.
 * Aliases: two game-switched sets ($B0+2j TSA/map, $C0+2j enemies): set 7 = the Docs and Break Man (j 0-4),
 * set 8 = Wily 1-6 (j 0-5). */
#define MM6X_DOC3_FIRST  44
#define MM6X_DOC3_STAGES 4
#define MM6X_BREAK3      48
#define MM6X_WILY3_FIRST 49
#define MM6X_WILY3_STAGES 6
#define MM6X_MM3X_FIRST  44    /* first MM3 endgame stage */
#define MM6X_MM3X_STAGES 11
#define MM6X_MM3X_TSA    586u
#define MM6X_MM3X_ENEMIES 608u
#define MM6X_MM3X_LISTS  630u
#define MM6X_MM3X_CHR    632u
/* [S4] Mega Man 4's endgame (crossover stages 55-62; tools/crossover/mm4/WILY4_DESIGN.md): 55-58 Cossack 1-4
 * (MM4 stages $08-$0B, banks $28-$2B), 59-62 Wily 1-4 ($0C-$0F, banks $2C-$2F), read from the MM4 PRG at
 * 262-325 like the Robot Master stages (mm6_crossover4.c: MM4 stage s = mm6x_mm4_stage(k), 0-15):
 *   640-655 stage TSA/map (stage k: TSA 640+2(k-55), map +1), 656-671 enemy sprite banks (pair 656+2(k-55)),
 *   672 lists (1 KB per stage, as MM4's), 673-676 stage BG CHR at the start (4 KB each).
 * Aliases: game-switched set 9 ($B0+2j TSA/map, $C0+2j enemies, j 0-7). */
#define MM6X_MM4X_FIRST  55
#define MM6X_COSSACK4_FIRST 55
#define MM6X_WILY4_FIRST 59
#define MM6X_MM4X_STAGES 8
#define MM6X_MM4X_TSA    640u
#define MM6X_MM4X_ENEMIES 656u
#define MM6X_MM4X_LISTS  672u
#define MM6X_MM4X_CHR    673u
/* [S1] Mega Man 1's Wily Castle (crossover stages 63-66 = Wily 1-4 = MM1 stages 6-9; tools/crossover/mm1/
 * WILY1_DESIGN.md): MM1 stage s >= 6 keeps its data in the second-stage slots of MM1 bank s - 6 (rooms from
 * 05:$93A0[s], screens from 7:$C2EB[s]; mm6_crossover1.c), read from the MM1 PRG at 500-515:
 *   680-687 stage TSA/map (stage k: TSA 680+2(k-63), map +1), 688-695 enemy sprite banks (pair 688+2(k-63)),
 *   696 lists (1 KB per stage, as MM4's), 697-698 stage BG CHR (4 KB each); 699 free.
 * Aliases: game-switched set 10 ($B0+2j TSA/map, $C0+2j enemies, j 0-3). */
#define MM6X_WILY1_FIRST 63
#define MM6X_WILY1_STAGES 4
#define MM6X_WILY1_TSA   680u
#define MM6X_WILY1_ENEMIES 688u
#define MM6X_WILY1_LISTS 696u
#define MM6X_WILY1_CHR   697u
/* [HUB] The boss rematch room (mm6_hub.c): a tower of one-page floors built from MM6's own Wily 3 art, with a
 * teleporter capsule per Robot Master of all six games. TSA / map, scroll configs + object list, BG CHR. */
#define MM6X_HUB         67
#define MM6X_HUB_TSA     700u
#define MM6X_HUB_LISTS   702u
#define MM6X_HUB_CHR     703u
/* [S5] Mega Man 5's endgame (crossover stages 68-75; tools/crossover/mm5/WILY5_DESIGN.md): 68-71 Dark Man 1-4 (MM5
 * stages $08-$0B), 72-75 Wily 1-4 ($0C-$0F), read from the MM5 PRG / CHR-ROM at 381-444 like the Robot Master stages
 * (mm6_crossover5.c, indexed by the MM5 stage s = mm6x_mm5_stage(k), 0-15). Each stage reads its rooms, layouts and
 * spawns from its own bank and its blocks / metatiles / tiles from bank F:$D4C2[s] (DM4: 8, W4: $0E; W3's arena
 * screens 8-15: banks 0-7 by F:$D793[screen]):
 *   704-719 stage TSA/map (stage k: TSA 704+2(k-68), map +1), 720 lists (1 KB per stage, as MM4's),
 *   721-724 stage BG CHR at the start (4 KB each), 725-740 reserved: enemy sprite banks (pair 725+2(k-68)).
 * Aliases: game-switched set 12 ($B0+2j TSA/map, $C0+2j enemies, j 0-7). The rematch room keeps k 67. */
#define MM6X_MM5X_FIRST  68
#define MM6X_DARK5_FIRST 68
#define MM6X_WILY5X_FIRST 72   /* (MM6X_WILY5 is MM2's Wily 5) */
#define MM6X_MM5X_STAGES 8
#define MM6X_MM5X_TSA    704u
#define MM6X_MM5X_LISTS  720u
#define MM6X_MM5X_CHR    721u
#define MM6X_MM5X_ENEMIES 725u
#define MM6X_STAGES      76    /* crossover stages: 0-7 MM2, 8-15 MM3, 16-23 MM4, 24-31 MM5, 32-37 MM1, 38-43 MM2 Wily 1-6,
                                  44-54 MM3 Doc 1-4, Break Man, Wily 1-6, 55-62 MM4 Cossack 1-4, Wily 1-4, 63-66 MM1 Wily 1-4,
                                  67 the boss rematch room, [S5] 68-75 MM5 Dark Man 1-4, Wily 1-4 */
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
/* Crossover stage k is one of MM2's Wily Castle stages (38-43). */
static inline int mm6x_is_wily2(int k) { return k >= MM6X_WILY2_FIRST && k < MM6X_WILY2_FIRST + MM6X_WILY2_STAGES; }
/* [S3] MM3's endgame stages: Doc Robot stages (44-47), Break Man (48), Wily 1-6 (49-54), any of them */
static inline int mm6x_is_doc3(int k) { return k >= MM6X_DOC3_FIRST && k < MM6X_DOC3_FIRST + MM6X_DOC3_STAGES; }
static inline int mm6x_is_break3(int k) { return k == MM6X_BREAK3; }
static inline int mm6x_is_wily3(int k) { return k >= MM6X_WILY3_FIRST && k < MM6X_WILY3_FIRST + MM6X_WILY3_STAGES; }
static inline int mm6x_is_mm3x(int k) { return k >= MM6X_MM3X_FIRST && k < MM6X_MM3X_FIRST + MM6X_MM3X_STAGES; }
/* MM3's own stage number (its stage_id) of crossover stage k: 0-7 the Robot Masters, 8-11 the Docs, 3 Break Man
 * (Hard Man's bank), 12-17 Wily 1-6; -1 for the other games. The stage's table bank is this number. */
static inline int mm6x_mm3_stage(int k)
{
    return k >= 8 && k < 16 ? k - 8 : mm6x_is_doc3(k) ? 8 + k - MM6X_DOC3_FIRST : mm6x_is_break3(k) ? 3 :
           mm6x_is_wily3(k) ? 12 + k - MM6X_WILY3_FIRST : -1;
}
/* the Robot Master stage a Doc stage copies (Needle 8, Gemini 10, Spark 14, Shadow 15), else k */
static inline int mm6x_doc3_rm(int k) { static const int8_t rm[4] = {8, 10, 14, 15}; return mm6x_is_doc3(k) ? rm[k - MM6X_DOC3_FIRST] : k; }
/* Source game g (1 MM1, 2-5 MM2-MM5) of crossover stage k (the Wily stages are MM2's / MM3's). */
/* [S4] MM4's endgame: Cossack 1-4 (55-58), Wily 1-4 (59-62), any of them; MM4's own stage number (its stage_id,
 * the table bank is stage | $20) of crossover stage k: 0-7 the Robot Masters (16-23), 8-15 the castle; else -1 */
static inline int mm6x_is_cossack4(int k) { return k >= MM6X_COSSACK4_FIRST && k < MM6X_COSSACK4_FIRST + 4; }
static inline int mm6x_is_wily4(int k) { return k >= MM6X_WILY4_FIRST && k < MM6X_WILY4_FIRST + 4; }
static inline int mm6x_is_mm4x(int k) { return k >= MM6X_MM4X_FIRST && k < MM6X_MM4X_FIRST + MM6X_MM4X_STAGES; }
static inline int mm6x_mm4_stage(int k) { return k >= 16 && k < 24 ? k - 16 : mm6x_is_mm4x(k) ? 8 + k - MM6X_MM4X_FIRST : -1; }
/* [S1] MM1's Wily 1-4 (63-66); any MM1 stage (Robot Masters 32-37 or the castle); MM1's own stage number
 * (current_stage $31) of crossover stage k: 0-5 the Robot Masters, 6-9 Wily 1-4; else -1. Index the MM1
 * converter's per-stage arrays (mm6_crossover1.c, NST1 10) by this, never by k - 32. */
static inline int mm6x_is_wily1(int k) { return k >= MM6X_WILY1_FIRST && k < MM6X_WILY1_FIRST + MM6X_WILY1_STAGES; }
static inline int mm6x_is_mm1(int k) { return (k >= 32 && k < 38) || mm6x_is_wily1(k); }
static inline int mm6x_mm1_stage(int k) { return k >= 32 && k < 38 ? k - 32 : mm6x_is_wily1(k) ? 6 + k - MM6X_WILY1_FIRST : -1; }
static inline int mm6x_mm1_k(int s) { return s >= 0 && s < 6 ? 32 + s : s >= 6 && s < 10 ? MM6X_WILY1_FIRST + s - 6 : -1; }
/* [S5] MM5's endgame: Dark Man 1-4 (68-71), Wily 1-4 (72-75), any of them; MM5's own stage number ($26, its stage
 * bank) of crossover stage k: 0-7 the Robot Masters (24-31), 8-15 the castle; else -1. Index the MM5 converter's
 * per-stage arrays (mm6_crossover5.c, 16 stages) by this, never by k - 24. */
static inline int mm6x_is_dark5(int k) { return k >= MM6X_DARK5_FIRST && k < MM6X_DARK5_FIRST + 4; }
static inline int mm6x_is_wily5(int k) { return k >= MM6X_WILY5X_FIRST && k < MM6X_WILY5X_FIRST + 4; }
static inline int mm6x_is_mm5x(int k) { return k >= MM6X_MM5X_FIRST && k < MM6X_MM5X_FIRST + MM6X_MM5X_STAGES; }
static inline int mm6x_mm5_stage(int k) { return k >= 24 && k < 32 ? k - 24 : mm6x_is_mm5x(k) ? 8 + k - MM6X_MM5X_FIRST : -1; }
/* [HUB] the rematch room is "game 6": it is built from MM6's own data */
static inline int mm6x_is_hub(int k) { return k == MM6X_HUB; }
static inline int mm6x_game_of(int k) { return mm6x_is_hub(k) ? 6 : mm6x_is_wily2(k) ? 2 : mm6x_is_mm3x(k) ? 3 : mm6x_is_mm4x(k) ? 4 : mm6x_is_mm5x(k) ? 5 : mm6x_is_mm1(k) ? 1 : k >= 32 ? 1 : 2 + k / 8; }
/* k is a stage of game g */
static inline int mm6x_is_game(int k, int g) { return k >= 0 && k < MM6X_STAGES && mm6x_game_of(k) == g; }
/* MM2's own stage number (its current_stage) of crossover stage k: 0-7 the Robot Masters,
 * 8-13 Wily 1-6; -1 for the other games. MM2's stage data bank is this & 7. */
static inline int mm6x_mm2_stage(int k) { return k >= 0 && k < 8 ? k : mm6x_is_wily2(k) ? k - MM6X_WILY2_FIRST + 8 : -1; }
/* [H] Wily 5 (MM2 stage $0C, MM2_WILY.md 2.5): MM6 page 0 is its hub (screen chk_screen[3],
 * room $12); pages 1-3 are the Wily Machine screens MM2 reaches by teleport only: page 1 the
 * gate room (chk_screen[4] = $28, overlay room $14: wily_gate_mark_beaten 0E:680), pages 2-3
 * screens $29 / $2A (overlay room $15: wily_gate_enter_final 0E:742; the fight is on $29, $2A
 * is the nametable beside it). Each page is its own locked room. [H2] Page 4 is the refight
 * arena every capsule teleports to: screen chk_screen[3] + 1 = $19, room $13
 * (wily_gate_enter_boss 0E:607 increments screen and room from the hub's). */
#define MM6X_WILY5 (MM6X_WILY2_FIRST + 4)
#define MM6X_WILY5_PAGES 5
#define MM6X_WILY5_ARENA 4
/* MM2 screen of MM6 page `page` of MM2 crossover stage k; mm2 = the MM2 PRG (256 KB) */
static inline int mm6x_mm2_screen(const uint8_t *mm2, int k, int page)
{
    if (!mm6x_is_wily2(k)) return page;
    const uint8_t *chk = mm2 + (unsigned)(mm6x_mm2_stage(k) & 7) * 0x4000u + (0xBB06u - 0x8000u);   /* chk_screen */
    if (k == MM6X_WILY5 && page == MM6X_WILY5_ARENA) return chk[3] + 1;
    return k == MM6X_WILY5 && page >= 1 ? chk[4] + page - 1 : chk[3] + page;
}
/* MM2 room (overlay record index, $B42C) of an extra Wily 5 page (1-4), else -1 */
static inline int mm6x_wily5_room(int k, int page)
{
    return k != MM6X_WILY5 || page < 1 || page > MM6X_WILY5_ARENA ? -1 : page == MM6X_WILY5_ARENA ? 0x13 : page == 1 ? 0x14 : 0x15;
}
/* A game's Robot Master stages first .. first + count - 1. */
static inline int mm6x_game_first(int g) { return g == 1 ? 32 : 8 * (g - 2); }
static inline int mm6x_game_count(int g) { return g == 1 ? MM6X_MM1_STAGES : 8; }
/* The game-switched alias ranges ($B0-$BF stage TSA/map, $C0-$CF enemies, $D0-$DF intro):
 * set of stage k (1 MM1, 4 MM4, 5 MM5, 6 MM2 Wily; 0 = stages with fixed aliases), the set's
 * stages first .. first + count - 1, and k's index in its set (the pair $B0 + 2 * index ...). */
#define MM6X_SET_WILY2 6
#define MM6X_SET_DOC3 7      /* [S3] Doc Robot stages and Break Man (44-48) */
#define MM6X_SET_WILY3 8     /* [S3] MM3 Wily 1-6 (49-54) */
#define MM6X_SET_MM4X 9      /* [S4] MM4 Cossack 1-4, Wily 1-4 (55-62) */
#define MM6X_SET_WILY1 10    /* [S1] MM1 Wily 1-4 (63-66) */
#define MM6X_SET_HUB 11      /* [HUB] the rematch room (67) */
#define MM6X_SET_MM5X 12     /* [S5] MM5 Dark Man 1-4, Wily 1-4 (68-75) */
static inline int mm6x_alias_set(int k)
{
    return mm6x_is_wily2(k) ? MM6X_SET_WILY2 : mm6x_is_wily3(k) ? MM6X_SET_WILY3 : mm6x_is_mm3x(k) ? MM6X_SET_DOC3 :
           mm6x_is_mm4x(k) ? MM6X_SET_MM4X : mm6x_is_wily1(k) ? MM6X_SET_WILY1 : mm6x_is_hub(k) ? MM6X_SET_HUB : mm6x_is_mm5x(k) ? MM6X_SET_MM5X : k >= 32 && k < 38 ? 1 : k >= 16 && k < 32 ? 2 + k / 8 : 0;
}
static inline int mm6x_set_first(int set)
{
    return set == MM6X_SET_WILY2 ? MM6X_WILY2_FIRST : set == MM6X_SET_DOC3 ? MM6X_DOC3_FIRST : set == MM6X_SET_WILY3 ? MM6X_WILY3_FIRST :
           set == MM6X_SET_MM4X ? MM6X_MM4X_FIRST : set == MM6X_SET_WILY1 ? MM6X_WILY1_FIRST : set == MM6X_SET_HUB ? MM6X_HUB :
           set == MM6X_SET_MM5X ? MM6X_MM5X_FIRST : mm6x_game_first(set);
}
static inline int mm6x_set_count(int set)
{
    return set == MM6X_SET_WILY2 ? MM6X_WILY2_STAGES : set == MM6X_SET_DOC3 ? MM6X_DOC3_STAGES + 1 : set == MM6X_SET_WILY3 ? MM6X_WILY3_STAGES :
           set == MM6X_SET_MM4X ? MM6X_MM4X_STAGES : set == MM6X_SET_WILY1 ? MM6X_WILY1_STAGES : set == MM6X_SET_HUB ? 1 :
           set == MM6X_SET_MM5X ? MM6X_MM5X_STAGES : mm6x_game_count(set);
}
static inline int mm6x_set_index(int k) { return k - mm6x_set_first(mm6x_alias_set(k)); }
int mm6_crossover_set_mm5_rom(const char *path);
int mm6_crossover_has_mm5(void);

/* --mm2-rom FILE: validated Mega Man 2 (USA). Returns 0 when it is not. */
int mm6_crossover_set_mm2_rom(const char *path);
/* Called from power-on: expands once per cartridge load. */
void mm6_crossover_power(void);
int mm6_crossover_has_mm2(void);
const uint8_t *mm6_crossover_mm2(void);   /* 256 KB MM2 PRG, or NULL */
/* --mm3-rom FILE: validated Mega Man 3 (USA) (PRG + CHR). */
int mm6_crossover_set_mm3_rom(const char *path);
int mm6_crossover_has_mm3(void);
const uint8_t *mm6_crossover_mm3(void);   /* 256 KB PRG then 128 KB CHR, or NULL */
/* [S3] MM3 endgame helpers (mm6_crossover.c; also valid for the Robot Master stages 8-15): the MM3 room
 * ($AA40 index) of MM6 page `page` of stage k (-1 none); that page's 16 BG colours; the MM6 pages of each
 * room (first[i]..last[i], returns the count, as converted) */
int mm6x_mm3_room_of(int k, int page);
const uint8_t *mm6x_mm3_bg_palette(int k, int page);
int mm6x_mm3_rooms_for(int k, int *first, int *last, int cap);
/* --mm4-rom FILE (and --mm-rom-dir): Mega Man 4 (USA) Rev 1 or Rev 0 (mm6_crossover4.c). */
int mm6_crossover_set_mm4_rom(const char *path);
int mm6_crossover_has_mm4(void);
const uint8_t *mm6_crossover_mm4(void);   /* 512 KB PRG, or NULL */
/* --mm1-rom FILE (and --mm-rom-dir): Mega Man (USA) (mm6_crossover1.c). */
int mm6_crossover_set_mm1_rom(const char *path);
int mm6_crossover_has_mm1(void);
const uint8_t *mm6_crossover_mm1(void);   /* 128 KB PRG, or NULL */
/* --mm2-stage NAME (heat|air|wood|... cut|ice|... wily1..wily6): converted crossover stage in MM6's stage 0 slot. */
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
 * k - 32, 38-43 MM2 Wily 1-6) or stock Blizzard Man (-1). The select page calls this. */
int mm6_crossover_choose(int k);
int mm6_crossover_current(void);
/* 1 while MM6's stage slot holds an MM1 or MM2 crossover stage: those games show the left 8 px, MM3-MM6 clip them */
int mm6_crossover_left_column(void);
void mm6x2_air_sprites(void);   /* the object pass ended: the player behind Air Man's clouds */
int mm6_crossover_tsa_bank(int k);       /* [H2] physical TSA bank of stage k (the map is the next) */
void mm6_crossover_guest_boss(int g);   /* [H2] the stage slot's boss bytes as stage g's (-1: the current's) */
/* MM6 pages of crossover stage k (0 when not converted); the MM2 PRG (256 KB) or NULL. */
int mm6_crossover_pages(int k);
const uint8_t *mm6_crossover_mm2_prg(void);
/* The current stage when it is an MM2 Robot Master one (0-7), else -1: for the MM2 modules
 * (Robot Master weapons and bosses; the Wily stages are not included). */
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
int mm6_crossover_boss_corridor(int k);   /* [HUB] the page before stage k's boss room */
int mm6_crossover_switch_id(int k, int page, int x16, int y16);   /* [HUB] a switch cell's $0340 id, or -1 */
void mm6_crossover_switch(int k, int cell);
void mm6_crossover_switch_group(int k, int group);
/* [E3] The inverse of mm6_crossover_switch (MM4 Ring Man's bridges, group 5: cells
 * $09 / $8C, ids shared by (picture, x16, y16) across pages): clear the cell's $0340
 * bit (solid and drawn again) and redraw it where its page is in a nametable now. */
void mm6_crossover_unswitch(int k, int cell);
void mm6_crossover_unswitch_group(int k, int group);
/* MM1 Elec Man's boss-room floor cells: a ladder, switched = solid (mm6_crossover1.c) */
#define SW_ELEC_FLOOR 8
/* [D3] MM3 shutters of the Doc stages (column 15 of the page before a room change): solid, switched =
 * air with the same picture (mm6_boss3d_door.c draws MM3's animation) */
#define SW_SHUT3 9
/* [S1] MM1 Wily 2 / Wily 4 refight rooms: the room's solid override record (W2: the floor over the way on, W4:
 * the left wall), switched = air with the same picture once the refight is won (MM1 F:$C14E[mode] -> type 0;
 * mm6x1_refight_won in mm6_crossover1.c) */
#define SW_MM1_GONE 11
/* [D5b] MM5 Dark Man 4's room (stage $0B screen 3): the ledge cells of 1B:$8F7F (switched = air; mm6_set5_crusher.c) */
#define SW_DM4_LEDGE 12
int mm6x5_switch_kind(int s, int page, int x16, int y16);   /* [D5b] MM5 switch cells (0 none) */
/* [E3] The cell of the group (0 = any) at world px (x, y) of stage k, switched or
 * not, or -1; *on (may be NULL) = 1 while it is switched. */
int mm6_crossover_cell_at(int k, int x, int y, int group, int *on);
/* MM2 Crash Bomber walls ($57 16x32, $2D 16x64; Flash Man's stage): their
 * cells are solid terrain until broken. crash_blast: break every standing wall
 * with a cell overlapping the world box [x0,x1) x [y0,y1) of the current
 * stage (any explosive weapon: Crash Bomber, Hyper Bomb, Drill Bomb, Dive
 * Missile, Napalm Bomb; user's choice 2026-12-15), returns how many cells
 * were hit. crash_wall_closed: 1 while a standing wall cell of stage k lies in
 * column x between y0 and y1 (the wall sprite's AI). */
int mm6_crossover_crash_blast(int x0, int y0, int x1, int y1);
int mm6_crossover_crash_wall_closed(int k, int x, int y0, int y1);
void mm6_crossover_register(void);
/* JSON fields (no braces) for the TCP command. */
int mm6_crossover_json(char *out, size_t cap);
#endif
