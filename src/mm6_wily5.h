/* [S5] Mega Man 5's endgame in the crossover: the flow around Dark Man 1-4 and Wily 1-4 (crossover 68-75,
 * mm6_wily5.c; tools/crossover/mm5/WILY5_DESIGN.md, MM5_ENDGAME_STAGES.md section 4).
 *
 * The MM5 select page's centre cell opens when the eight MM5 Robot Masters are beaten (bits 24-31): the first
 * time it plays MM5's centre flash (C5), then the stages run in MM5's order DM1 -> DM2 -> DM3 -> DM4 -> W1 ->
 * W2 -> W3 -> W4 with MM5's scenes between them (C5: the Dark Man map before DM1-DM4, the Wily reveal after DM4,
 * the Wily map before W1-W4, the ending after W4); without a scene the next stage loads at once. After W4 the
 * MM5 select page with the centre marked cleared; choosing it again replays from DM1. Continue / the centre
 * resume the castle stage reached (save v16). Energy (MM5's rule): HP full at every stage start (F:$DE58),
 * weapon energy carried from stage to stage (MM5 refills it only on CONTINUE, 17:L865A; here MM6's CE58
 * refill after a game over does that; EXIT STAGE and the centre again give the energy as left, mm6_exit.c
 * kept(), as MM1-MM3's castles). Wily 3's refight mask (MM5's $6B) is kept through game over (the crossover's save
 * rule; MM5 clears it) and EXIT STAGE.
 *
 * Dispatch points for the later steps (all optional; weak, the flow runs without them):
 *   C5   int  mm6_scene5_begin(int scene, int arg)   a scene in MM6's castle-map screen ($51 = $0C), 1 = it plays;
 *                                                    scenes MM6_SCENE5_*, arg below; it returns through CE58
 *        int  mm6_scene5_flash_frame(int t)          the centre flash on the select page, frame t; 1 = still playing
 *        int  mm6_scene5_centre_draw(int state)      the centre picture (1 castle, 2 cleared, -1 off); 1 = drawn
 *   D5/W5 mm6_wily5_boss_down(k, hold)               the stage's boss is beaten: the clear after `hold` frames
 *   H5   mm6_wily5_warp(k, page)                     a pad: beam out, reload at `page` (no life lost)
 *        mm6_wily5_refights() / _set_refights()      Wily 3's won arenas (bit F:$F2B2[screen & 7]), saved
 *        mm6_wily5_hub_page() / _page_of(k, screen)  the hub's MM6 page; the page of an MM5 screen
 *   [H5] done in mm6_wily5h.c (Wily 3's pads, hub, refights, return orb; its own reload path, not mm6_wily5_warp).
 *        HAND-OFF TO THE PRESS (W5b): the exit pad (pad 9, open when all eight bits are set) reloads Wily 3 at
 *        mm6_wily5_page_of(74, 4) (MM5 1B:$8FBB[9] = screen 4) and lands the player at x $20, y $B4 without
 *        READY; from then on the page is W5b's (the Press starts as its own code says). The pad sets the restart
 *        page $0684 to that page, so a death there restarts in the Press room; mm6_wily5h_refight() is -1 there.
 *
 * QA: MM6_WILY5_CLEAR=N clears the stage N frames after it loads; MM6_WILY5_PAGE=P[@F][,P[@F]...] reloads at
 * page P at frame F (default 2); MM6_WILY5_TRACE=1 logs the flow. */
#ifndef MM6_WILY5_H
#define MM6_WILY5_H
#include <stdint.h>

enum {                                     /* C5's scenes (mm6_scene5_begin) */
    MM6_SCENE5_DARK_MAP = 1,               /* the Dark Man map, before Dark Man arg + 1 (arg 0-3) */
    MM6_SCENE5_REVEAL = 2,                 /* after Dark Man 4: Wily's reveal, then the Wily map before Wily 1 */
    MM6_SCENE5_WILY_MAP = 3,               /* the Wily map, before Wily arg + 1 (arg 0-3) */
    MM6_SCENE5_ENDING = 4                  /* after Wily 4: the ending (it returns to the MM5 select page) */
};

uint8_t mm6_wily5_beaten(void);            /* save: castle stages cleared, bit i = stage 68 + i (MM5's $6F) */
uint8_t mm6_wily5_flags(void);             /* save: bits 0-2 the stage reached (0-7), 0x40 flash seen, 0x80 cleared */
uint8_t mm6_wily5_refights(void);          /* save: Wily 3's refights won (MM5's $6B) */
void mm6_wily5_set_progress(uint8_t beaten, uint8_t flags, uint8_t refights);
void mm6_wily5_set_refights(uint8_t mask);
int mm6_wily5_unlocked(void);              /* the eight MM5 Robot Masters beaten (and Dark Man 1 converted) */
int mm6_wily5_cleared(void);
int mm6_wily5_reached(void);               /* the castle stage reached, 0-7 */
int mm6_wily5_entry_stage(void);           /* the castle stage the centre enters (68-75) */
int mm6_wily5_cell_stage(int cell);        /* MM5 page cell -> stage: -2 not ours, -1 closed */
uint8_t mm6_wily5_enter(int k);            /* the select chose stage k (-1: a QA stage, straight in): the value for $51 */
int mm6_wily5_flash_step(void);            /* the select page shows the centre: 1 while the flash plays (input off) */
void mm6_wily5_leave(void);                /* EXIT STAGE: nothing pending (progress and refights stay) */
void mm6_wily5_boss_down(int k, int hold); /* the stage's boss is beaten: clear `hold` frames later */
void mm6_wily5_warp(int k, int page);      /* beam out, reload at `page` (no life lost) */
int mm6_wily5_hub_page(void);              /* Wily 3's hub page (-1 none) */
int mm6_wily5_page_of(int k, int screen);  /* the MM6 page of MM5 screen `screen` of stage k (-1 none) */
/* dispatched from mm6_exit.c's hooks (no hooks of its own): 3E:CD84 the result (1 = RTS taken), 3E:CDC3 a load */
int mm6_wily5_result(void);
void mm6_wily5_stage_begin(void);
void mm6_wily5_frame(void);
void mm6_wily5_enable(int on);
void mm6_wily5_register(void);
#endif
