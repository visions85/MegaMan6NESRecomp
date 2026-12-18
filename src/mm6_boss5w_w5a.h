/* [W5a] Mega Man 5's Wily 1 / Wily 2 (crossover 72 / 73): Big Pets, Circring Q9, their shared death $AD,
 * Wily 1's descending ceiling and breakable bricks, Wily 2's wheel mines. Private to the W5a files:
 *   mm6_boss5w_ad.c     the death $AD (0A:$A053): blackout, explosions, backdrop strobe, then the base's victory
 *   mm6_boss5w_pets.c   Big Pets ($4F + $7A blocks, $71 box, $7B robots)
 *   mm6_boss5w_circ.c   Circring Q9 ($7C + $B1 armour, $7D lifts, $7E bombs, $7F shots)
 *   mm6_set5w.c         the kinds (en5x_w5a_kind / _types), the AI lookup (b5w_w5a_ai), the frame
 *                       (b5w_w5a_frame), Wily 1's ceiling ($0F) and bricks, Wily 2's mines ($9E / $9F)
 * Research: tools/crossover/mm5/MM5_ENDGAME_BOSSES.md 3.1-3.3, MM5_ENDGAME_STAGES.md 2.5 / 2.6.
 *
 * Phase values (Obj.phase) in these files: a boss's own states < $80; children (spawned as the boss's kind)
 * $80-$BF; the death $AD on the boss $C0-$C2; $D0+ belong to the base (mm6_boss5w.h). */
#ifndef MM6_BOSS5W_W5A_H
#define MM6_BOSS5W_W5A_H
#include "mm6_boss5w.h"

#define W5A_W1 (MM6X_WILY5X_FIRST)          /* crossover 72 = MM5 stage $0C */
#define W5A_W2 (MM6X_WILY5X_FIRST + 1)      /* crossover 73 = MM5 stage $0D */

int w5a_tracing(void);                      /* MM6_W5A_TRACE=1 */
int w5a_qa_kill(void);                      /* QA: MM6_W5A_KILL=F: the boss dies at frame F (a kill, as a hit's) */

/* ---- the death $AD (mm6_boss5w_ad.c) ----
 * w5a_ad_start(o): on the kill frame (o = the boss in slot 8): 1C:$84BF (music stop, every other enemy slot
 *   removed), the CHR-anim off, BG rows 1-3 black, the bar emptied, a $30 spawner child at the boss (5 type
 *   $2F explosions sub $42, one every 16 frames, MM5 sound $2C), then 128 frames of backdrop strobe (0A:$A2B1,
 *   every 8 frames), 128 frames, then (player standing) the base's victory tail (b5w_victory: pose, teleport,
 *   mm6_wily5_boss_down).
 * w5a_ad_run(o): call first in the boss AI: 0 = not dying; 1 = dying, the split layer still wanted (MM5 keeps
 *   its IRQ mode through the death); 2 = dying, past the layer (the teleport).
 * w5a_ad_child(o): 1 when o is the spawner / an explosion (phase W5A_R_SPAWN / W5A_R_EXPL): it ran. */
enum { W5A_R_SPAWN = 0xBE, W5A_R_EXPL = 0xBF };
enum { W5A_AD_STROBE = 0xC0, W5A_AD_WAIT = 0xC1, W5A_AD_STAND = 0xC2 };
void w5a_ad_start(Obj *o);
int w5a_ad_run(Obj *o);
int w5a_ad_child(Obj *o);
/* the backdrop colour (BG colour 0) through the stage's palette record (mm6x5_bg_set) */
void w5a_backdrop(int k, uint8_t c);
/* 1C:$8420's palette step from a 20-byte fade table at bank:table (BG 1-3 then SP2 / SP3); white: the hit whiteout */
void w5a_fade(int k, unsigned bank, unsigned table, int level, int white);
/* 1C:$84A6's freeze test: the player free (not beaming in), standing, in the boss's page with the camera on it */
int w5a_freeze_ready(const Obj *o);
/* MM5's anim engine for a part drawn by its sub-type: aux-packed (sub flag, phase, tick) helpers */
int w5a_anim_d(const Obj *o, int sub);      /* frames per phase */
int w5a_anim_last(const Obj *o, int sub);   /* the last phase */

/* ---- the bosses ---- */
AiFn w5a_pets_ai(uint8_t type);             /* $4F head (+ children), $7A blocks, $71 box (k 72) */
AiFn w5a_circ_ai(uint8_t type);             /* $7C core (+ armour, lifts, bombs, shots as children) (k 73) */
AiFn w5a_set_ai(uint8_t type);              /* $0F ceiling (k 72), $9E mines (k 73) */
void w5a_set_frame(int k);
#endif
