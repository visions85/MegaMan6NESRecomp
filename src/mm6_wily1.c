/* [S1] Mega Man 1's Wily castle: the flow around Wily 1-4 (crossover 63-66, see mm6_wily1.h;
 * tools/crossover/mm1/MM1_WILY_STAGES.md section 1.2 / 4, WILY1_DESIGN.md).
 *
 * MM6's main loop (3E:CD41-CDC0, tools/crossover/FORTRESS_FLOW.md section 1). No hooks of its own: mm6_exit.c's
 * CD84 / CDC3 hooks (on whenever the crossover is installed) call mm6_wily1_result / mm6_wily1_stage_begin.
 *   - The select (mm6_select.c, MM1 page centre) enters the stage reached; Wily 1 from its start first plays
 *     Dr. Wily's intro and the saucer (C1's mm6_scene1_begin, optional: $51 = $0C, the castle-map screen, then
 *     CE58 and the load; CDC3 puts $51 back to 0, stage 0's slot).
 *   - CD84 ($F0): 1 = the stage's boss is beaten. Wily 1-3: the next stage loads at once (MM1 has no select,
 *     map or weapon get between Wily stages: MM6's death exit $F0 = 2 to CD4C, no life lost), so weapon energy
 *     carries over as MM1's; HP is full again at the load (MM6's player set-up). Wily 4: the castle is
 *     cleared (save), then MM1's ending (C1's mm6_scene1_begin(ENDING), which returns to the MM1 page itself)
 *     or, without it, the MM1 select page at once. 2 = a death: MM6 reloads at $0684 (MM1's checkpoints,
 *     mm6_crossover1.c); in Wily 4's refight chain the restart is the first refight room (MM1 4.1).
 *   - CDC3 (every stage load): the Wily stage reached is kept (save v14 byte 32), QA timers start.
 *   - The boss stand-ins (mm6_boss1x_stub.c) call mm6_wily1_boss_down: the stage clears after MM1's hold
 *     (boss_defeated's 32 frames + wily1_boss_defeated's $FF; the tally is dropped as on the Robot Master
 *     stages). Wily 4's warp item calls mm6_wily1_warp: a reload at the next arena's page.
 * State: savestate record "mm6.wily1" (no NES RAM claimed). */
#include "mm6_wily1.h"
#include "mm6_crossover.h"
#include "mm6_crossover1.h"
#include "mm6_bosses.h"
#include "mm6_save.h"
#include "mm6_select.h"
#include "mm6_scene1.h"
#include "cyc_mod.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W_(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define W1 MM6X_WILY1_FIRST
#define W4 (MM6X_WILY1_FIRST + 3)
#define MAP_51 0x0C            /* $51 for MM6's castle-map screen (where C1's scenes play) */
#define F_CLEAR 0x80
#define HOLD (32 + 0xFF)       /* MM1: boss_defeated's hold, then wily1_boss_defeated's $FF frames */

/* C1's scenes (mm6_scene1.c): weak, the flow runs without them */
int mm6_scene1_begin(int scene, int arg) __attribute__((weak));

static struct {
    uint8_t version;
    uint8_t prog;         /* bits 0-1 the stage reached (0-3), F_CLEAR */
    uint8_t map;          /* the select chose Wily 1 with its intro: the next load puts $51 back */
    uint8_t live;         /* a Wily stage is loaded and playing */
    uint8_t warp;         /* the $F0 = 2 now is Wily 4's warp (or a QA jump): not a death */
    uint8_t jumped;       /* QA MM6_WILY1_PAGE: jumps done this entry */
    uint16_t down;        /* frames since the stage's boss was beaten (0 none) */
    uint16_t frames;      /* frames played since the stage started (QA timers; deaths do not reset it) */
    uint8_t stage;        /* the stage of `frames` (a new stage restarts it) */
} S;
#define SS_VERSION 1
static int s_on;
static int cur(void) { return mm6_crossover_current(); }
static int trace(void) { static int t = -1; if (t < 0) t = getenv("MM6_WILY1_TRACE") != NULL; return t; }

/* ---- queries ----------------------------------------------------------------- */
uint8_t mm6_wily1_progress(void) { return S.prog; }
void mm6_wily1_set_progress(uint8_t p) { S.prog = (uint8_t)(p & (F_CLEAR | 3)); }
int mm6_wily1_cleared(void) { return (S.prog & F_CLEAR) != 0; }
void mm6_wily1_leave(void) { S.map = 0; S.live = 0; S.down = 0; S.warp = 0; S.frames = 0; S.stage = 0; }

static uint64_t beaten_rm(void)
{
    uint64_t b = mm6_bosses_beaten();
    const char *qa = getenv("MM6_WPN_BEATEN");          /* QA: the weapons' "beaten" mask opens the centre too */
    if (qa) b |= (uint64_t)strtoull(qa, NULL, 16);
    return b;
}
int mm6_wily1_unlocked(void)
{
    const uint64_t rm = 0x3Full << 32;                  /* the six MM1 Robot Masters (32-37) */
    return s_on && (beaten_rm() & rm) == rm && mm6_crossover_stage_ready(W1);
}
int mm6_wily1_entry_stage(void)
{
    int w = S.prog & 3;                                 /* (0 after the clear: Wily 1 again) */
    while (w > 0 && !mm6_crossover_stage_ready(W1 + w)) --w;
    return W1 + w;
}
int mm6_wily1_cell_stage(int cell)
{
    if (cell != 4) return -2;
    return mm6_wily1_unlocked() ? mm6_wily1_entry_stage() : -1;
}
static void reached(int k)
{
    S.prog = (uint8_t)((S.prog & F_CLEAR) | (k - W1));
    mm6_save_write();
}
uint8_t mm6_wily1_enter(int k)
{
    S.live = 0; S.down = 0; S.warp = 0; S.jumped = 0;
    if (k == W1 && R(0x0684) == 0 && mm6_scene1_begin && mm6_scene1_begin(MM6_SCENE1_INTRO, 0)) {
        S.map = 1;                                       /* the intro + saucer in the castle-map screen, then CE58 */
        if (trace()) fprintf(stderr, "[wily1] enter Wily 1: intro and saucer\n");
        return MAP_51;
    }
    if (trace()) fprintf(stderr, "[wily1] enter stage %d\n", k);
    return 0;
}
void mm6_wily1_boss_down(int k)
{
    if (s_on && k == cur() && mm6x_is_wily1(k) && !S.down) { S.down = 1; fprintf(stderr, "[wily1] stage %d: boss down\n", k); }
}
void mm6_wily1_warp(int k, int page)
{
    if (!s_on || k != cur() || !mm6x_is_wily1(k) || !S.live) return;
    S.live = 0; S.warp = 1;
    W_(0x0684, page); W_(0x0685, 0); W_(0x0686, 0);
    W_(0xF0, 2);
    if (trace()) fprintf(stderr, "[wily1] stage %d: warp to page %d\n", k, page);
}

/* ---- hooks (from mm6_exit.c) ---------------------------------------------------- */
static void go(uint16_t addr)                           /* the hook's RTS goes to addr (as mm6_exit.c) */
{
    CycModRegs r;
    cyc_mod_regs(&r);
    uint8_t s = (uint8_t)(r.s - 2);
    W_(0x0100 + (uint8_t)(s + 1), (uint8_t)(addr - 1));
    W_(0x0100 + (uint8_t)(s + 2), (uint8_t)((addr - 1) >> 8));
    r.s = s;
    cyc_mod_set_regs(&r);
}
/* the MM6 page of MM1 screen `screen` on stage s (-1 none) */
static int page_of(int s, int screen)
{
    const M4Layout *L = mm6x1_layout(s);
    if (!L) return -1;
    for (int p = 0; p < L->pages; ++p) if ((uint8_t)L->screen[p] == screen) return p;
    return -1;
}
/* 3E:CD84 LDA $F0, after the play loop (the screen is black): 1 = RTS taken (to CD41) */
int mm6_wily1_result(void)
{
    int k = cur(), f = R(0xF0);
    if (!s_on || k < 0 || R(0x51) != 0 || !mm6x_is_wily1(k)) return 0;
    S.live = 0;
    int down = S.down != 0;
    S.down = 0;
    if (S.warp) { S.warp = 0; return 0; }                /* Wily 4's warp / a QA jump: reloaded at $0684 */
    if (f == 2 && k == W4) {                             /* MM1 4.1: a death in the refight chain restarts at $1D */
        int first = page_of(9, 0x1D), last = page_of(9, 0x20), p = R(0x0684);
        if (first >= 0 && p > first && p <= last) { W_(0x0684, first); if (trace()) fprintf(stderr, "[wily1] Wily 4: back to the first refight\n"); }
    }
    if (f != 1) return 0;
    (void)down;
    if (k < W4 && mm6_crossover_stage_ready(k + 1)) {   /* the next Wily stage at once (no life lost) */
        mm6_crossover_choose(k + 1);
        W_(0x0684, 0); W_(0x0685, 0); W_(0x0686, 0);
        reached(k + 1);
        S.frames = 0; S.jumped = 0;
        W_(0xF0, 2);
        fprintf(stderr, "[wily1] Wily %d clear -> Wily %d\n", k - W1 + 1, k - W1 + 2);
        return 0;
    }
    S.prog = F_CLEAR;                                    /* the castle is cleared: from Wily 1 next time */
    mm6_save_write();
    fprintf(stderr, "[wily1] castle cleared\n");
    mm6_select_show_game(1);
    if (mm6_scene1_begin && mm6_scene1_begin(MM6_SCENE1_ENDING, 0)) { W_(0x51, MAP_51); W_(0xF0, 4); return 0; }
    W_(0xF0, 0); W_(0x48, 0x50);                         /* without the ending: the MM1 select page (CA3D's faded-out level) */
    go(0xCD41);
    return 1;
}
/* 3E:CDC3, a stage loads (a new stage after CE58, a death, a chained stage) */
void mm6_wily1_stage_begin(void)
{
    int k = cur();
    if (!s_on) return;
    if (S.map && R(0x51) == MAP_51) W_(0x51, 0);         /* after the intro: stage 0's slot */
    S.map = 0;
    if (k < 0 || !mm6x_is_wily1(k) || R(0x51) != 0) { S.live = 0; return; }
    if (S.stage != k) { S.stage = (uint8_t)k; S.frames = 0; S.jumped = 0; }
    if ((S.prog & 3) != k - W1) reached(k);              /* (the cleared mark stays: the centre shows it) */
    S.live = 1; S.down = 0;
    if (trace()) fprintf(stderr, "[wily1] stage %d loads at page %d (progress %02X)\n", k, R(0x0684), S.prog);
}

void mm6_wily1_frame(uint32_t frame)
{
    (void)frame;
    if (!s_on || cyc_mod_isolated()) return;
    int k = cur();
    if (k < 0 || !mm6x_is_wily1(k) || R(0x51) != 0 || !S.live) return;
    if (R(0xF0) != 0) return;                            /* (a load still in progress, or the play loop ending) */
    if (S.frames < 0xFFFF) S.frames++;
    if (trace() && !(S.frames % 500)) fprintf(stderr, "[wily1] stage %d frame %u\n", k, S.frames);
    static int clear_at = -1, njump = -1, jpage[64], jat[64];
    if (clear_at < 0) { const char *e = getenv("MM6_WILY1_CLEAR"); clear_at = e ? atoi(e) : 0; }
    if (njump < 0) {                                     /* QA: MM6_WILY1_PAGE=P[@F][,P[@F]...] */
        const char *e = getenv("MM6_WILY1_PAGE");
        njump = 0;
        while (e && *e && njump < 64) {
            char *end;
            jpage[njump] = (int)strtol(e, &end, 10); jat[njump] = 2;
            if (*end == '@') jat[njump] = (int)strtol(end + 1, &end, 10);
            ++njump;
            e = *end == ',' ? end + 1 : "";
        }
    }
    if (S.jumped < njump && S.frames == jat[S.jumped]) {
        int p = jpage[S.jumped++];
        S.live = 0; S.warp = 1;
        W_(0x0684, p); W_(0x0685, 0); W_(0x0686, 0);
        W_(0xF0, 2);
        fprintf(stderr, "[wily1] QA: stage %d reloads at page %d\n", k, p);
        return;
    }
    if (S.down && ++S.down > HOLD) { W_(0xF0, 1); S.live = 0; fprintf(stderr, "[wily1] stage %d clear\n", k); return; }
    if (clear_at > 0 && S.frames == clear_at) {
        W_(0xF0, 1); S.live = 0;
        fprintf(stderr, "[wily1] QA: stage %d clear forced\n", k);
    }
}

/* ---- savestate ----------------------------------------------------------------- */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S) return -1;
    S.version = SS_VERSION;
    memcpy(out, &S, sizeof S);
    return (int)sizeof S;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof S && in[0] == SS_VERSION); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    memset(&S, 0, sizeof S);
    if (len) memcpy(&S, in, sizeof S);
    return 1;
}

void mm6_wily1_enable(int on)
{
    s_on = on;
    uint8_t prog = S.prog;
    memset(&S, 0, sizeof S);
    S.prog = prog;                                       /* (the save's, loaded at the title) */
}
void mm6_wily1_register(void)
{
    nes_mod_register_savestate_hook("mm6.wily1", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.wily1", ss_valid);
}
