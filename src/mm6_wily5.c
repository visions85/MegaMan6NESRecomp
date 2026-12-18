/* [S5] Mega Man 5's endgame: the flow around Dark Man 1-4 and Wily 1-4 (crossover 68-75, see mm6_wily5.h;
 * tools/crossover/mm5/MM5_ENDGAME_STAGES.md section 1.2 / 4, WILY5_DESIGN.md).
 *
 * MM6's main loop (3E:CD41-CDC0, tools/crossover/FORTRESS_FLOW.md section 1). No hooks of its own (as S1's
 * mm6_wily1.c): mm6_exit.c's CD84 / CDC3 hooks call mm6_wily5_result / mm6_wily5_stage_begin.
 *   - The select (mm6_select.c, MM5 page centre) enters the stage reached, through C5's map scene when there
 *     is one ($51 = $0C, MM6's castle-map screen; CD49 / CE58 then load the stage, CDC3 puts $51 back to 0).
 *   - CD84 ($F0): 1 = the stage's boss is beaten (the D5 / W5 bosses call mm6_wily5_boss_down; QA:
 *     MM6_WILY5_CLEAR): its bit in `beaten` (MM5's $6F), then the next stage through its scene (C5) or at
 *     once (MM6's death exit $F0 = 2 to CD4C, no life lost). Wily 4: the castle is cleared (save), then the
 *     ending (C5) or the MM5 select page at once. 2 = a death: MM6 reloads at $0684 (MM5's checkpoints,
 *     mm6_crossover5.c); on Wily 3 a death past the hub restarts at the hub (MM5 4.3: its checkpoint).
 *   - Energy, MM5's rule: HP full at every load (MM6's player set-up = F:$DE58); weapons carried over. The
 *     direct chain skips CE58 / 3B:BA3F (no refill); through a scene CE58 refills, so the energies taken at
 *     the clear are put back at the load (CDC3). From the select (a continue, the centre) CE58's refill
 *     stands, as MM5's CONTINUE refills (17:L865A).
 *   - Wily 3: every pad (03:$A47B), the hub, the refights and the exit pad to the Wily Press room are
 *     [H5]'s mm6_wily5h.c (dispatched from the result / load / frame / leave / enable below; w3_pad, S5's
 *     stand-in for pad 0, is no longer called).
 * State: savestate record "mm6.wily5" (no NES RAM claimed); beaten / flags / refights in save v16. */
#include "mm6_wily5.h"
#include "mm6_crossover.h"
#include "mm6_crossover5.h"
#include "mm6_bosses.h"
#include "mm6_save.h"
#include "mm6_select.h"
#include "mm6_weapons.h"
#include "mm6_wily5h.h"   /* [H5] */
#include "cyc_mod.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W_(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define D1 MM6X_DARK5_FIRST
#define D4 (MM6X_DARK5_FIRST + 3)
#define W1 MM6X_WILY5X_FIRST
#define W3 (MM6X_WILY5X_FIRST + 2)
#define W4 (MM6X_WILY5X_FIRST + 3)
#define MAP_51 0x0C            /* $51 for MM6's castle-map screen (where C5's scenes play) */
#define F_FLASH 0x40
#define F_CLEAR 0x80
#define XW 49                  /* crossover weapons 1-49 (mm6_weapons_energies) */

/* C5's scenes (mm6_scene5.c): weak, the flow runs without them */
int mm6_scene5_begin(int scene, int arg) __attribute__((weak));
int mm6_scene5_flash_frame(int t) __attribute__((weak));

static struct {
    uint8_t version;
    uint8_t beaten;       /* castle stages cleared: bit i = stage D1 + i (MM5's $6F, bit F:$F2B2[s & 7]) */
    uint8_t flags;        /* bits 0-2 the stage reached (0-7), F_FLASH, F_CLEAR */
    uint8_t refights;     /* Wily 3's refights won (MM5's $6B, bit F:$F2B2[screen & 7]): kept through game over */
    uint8_t map;          /* a scene in the castle-map screen: the next load puts $51 back */
    uint8_t live;         /* a castle stage is loaded and playing */
    uint8_t warp;         /* the $F0 = 2 now is a warp (pad, QA jump): not a death */
    uint8_t jumped;       /* QA MM6_WILY5_PAGE: jumps done this entry */
    uint8_t stage;        /* the stage of `frames` (a new stage restarts it) */
    uint8_t snap;         /* energies below taken at a clear: put back at the next load */
    uint16_t down;        /* frames left until the clear after the boss (0 none) */
    uint16_t frames;      /* frames played since the stage started (QA timers; deaths do not reset it) */
    uint16_t flash_t;     /* the centre flash's frame */
    uint8_t mm6[9], xw[XW];   /* the energies carried over a scene (MM6 weapons $0689-$0691, crossover 1-49) */
} S;
#define SS_VERSION 1
static int s_on;
static int cur(void) { return mm6_crossover_current(); }
static int trace(void) { static int t = -1; if (t < 0) t = getenv("MM6_WILY5_TRACE") != NULL; return t; }
static const uint8_t *m5(unsigned bank, unsigned addr)
{
    const uint8_t *p = mm6_crossover_mm5();
    return p ? p + bank * 0x2000u + (addr & 0x1FFFu) : NULL;
}

/* ---- queries ----------------------------------------------------------------- */
uint8_t mm6_wily5_beaten(void) { return S.beaten; }
uint8_t mm6_wily5_flags(void) { return S.flags; }
uint8_t mm6_wily5_refights(void) { return S.refights; }
void mm6_wily5_set_progress(uint8_t beaten, uint8_t flags, uint8_t refights)
{
    S.beaten = beaten; S.flags = (uint8_t)(flags & (F_CLEAR | F_FLASH | 7)); S.refights = refights;
}
void mm6_wily5_set_refights(uint8_t mask) { S.refights = mask; }
int mm6_wily5_cleared(void) { return (S.flags & F_CLEAR) != 0; }
int mm6_wily5_reached(void) { return S.flags & 7; }
void mm6_wily5_leave(void) { mm6_wily5h_leave(); /* [H5] */ S.map = 0; S.live = 0; S.down = 0; S.warp = 0; S.snap = 0; S.frames = 0; S.stage = 0; }

static uint64_t beaten_rm(void)
{
    uint64_t b = mm6_bosses_beaten();
    const char *qa = getenv("MM6_WPN_BEATEN");          /* QA: the weapons' "beaten" mask opens the centre too */
    if (qa) b |= (uint64_t)strtoull(qa, NULL, 16);
    return b;
}
int mm6_wily5_unlocked(void)
{
    const uint64_t rm = 0xFFull << 24;                  /* the eight MM5 Robot Masters (24-31) */
    return s_on && (beaten_rm() & rm) == rm && mm6_crossover_stage_ready(D1);
}
int mm6_wily5_entry_stage(void)
{
    int w = S.flags & 7;                                 /* (0 after the clear: Dark Man 1 again) */
    while (w > 0 && !mm6_crossover_stage_ready(D1 + w)) --w;
    return D1 + w;
}
int mm6_wily5_cell_stage(int cell)
{
    if (cell != 4) return -2;
    return mm6_wily5_unlocked() ? mm6_wily5_entry_stage() : -1;
}
int mm6_wily5_page_of(int k, int screen)
{
    const M4Layout *L = mm6x_is_game(k, 5) ? mm6x5_layout(mm6x_mm5_stage(k)) : NULL;
    if (!L || screen < 0) return -1;
    for (int p = 0; p < L->pages; ++p) if ((uint8_t)L->screen[p] == screen) return p;
    return -1;
}
/* the hub: pad 0's destination screen (1B:$8FBB: screen, room, x, landing y) */
int mm6_wily5_hub_page(void)
{
    const uint8_t *d = m5(0x1B, 0x8FBB);
    return d ? mm6_wily5_page_of(W3, d[0]) : -1;
}
static void reached(int k)
{
    S.flags = (uint8_t)((S.flags & (F_CLEAR | F_FLASH)) | (k - D1));
    mm6_save_write();
}
/* the scene before stage k (C5), and its arg */
static int scene_for(int k, int *arg)
{
    if (mm6x_is_dark5(k)) { *arg = k - D1; return MM6_SCENE5_DARK_MAP; }
    *arg = k - W1;
    return MM6_SCENE5_WILY_MAP;
}
uint8_t mm6_wily5_enter(int k)
{
    S.live = 0; S.down = 0; S.warp = 0; S.jumped = 0; S.snap = 0;
    int arg = 0, sc = k >= 0 ? scene_for(k, &arg) : 0;
    if (k >= 0 && mm6_scene5_begin && mm6_scene5_begin(sc, arg)) {
        S.map = 1;
        if (trace()) fprintf(stderr, "[wily5] enter stage %d: scene %d arg %d\n", k, sc, arg);
        return MAP_51;
    }
    if (trace()) fprintf(stderr, "[wily5] enter stage %d\n", k);
    return 0;
}
int mm6_wily5_flash_step(void)
{
    if (!mm6_wily5_unlocked() || (S.flags & F_FLASH)) return 0;
    if (mm6_scene5_flash_frame && mm6_scene5_flash_frame(S.flash_t)) { if (S.flash_t < 0xFFFF) S.flash_t++; return 1; }
    S.flags |= F_FLASH; S.flash_t = 0;                   /* (without C5: seen at once) */
    mm6_save_write();
    if (trace()) fprintf(stderr, "[wily5] centre flash seen\n");
    return 0;
}
void mm6_wily5_boss_down(int k, int hold)
{
    if (!s_on || k != cur() || !mm6x_is_mm5x(k) || S.down) return;
    S.down = (uint16_t)(hold < 1 ? 1 : hold > 0xFFFF ? 0xFFFF : hold);
    fprintf(stderr, "[wily5] stage %d: boss down\n", k);
}
void mm6_wily5_warp(int k, int page)
{
    if (!s_on || k != cur() || !mm6x_is_mm5x(k) || !S.live) return;
    S.live = 0; S.warp = 1;
    W_(0x0684, page); W_(0x0685, 0); W_(0x0686, 0);
    W_(0xF0, 2);
    if (trace()) fprintf(stderr, "[wily5] stage %d: warp to page %d\n", k, page);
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
/* Load stage k next: through C5's scene in the castle-map screen (CE58 then refills: the energies are put
 * back at the load), else at once (MM6's death exit: CD4C reloads at page $0684, no refill, no life lost) */
static void next_stage(int k, int scene, int arg)
{
    mm6_crossover_choose(k);
    W_(0x0684, 0); W_(0x0685, 0); W_(0x0686, 0);
    reached(k);
    S.frames = 0; S.jumped = 0; S.stage = (uint8_t)k;
    if (scene && mm6_scene5_begin && mm6_scene5_begin(scene, arg)) {
        for (int i = 0; i < 9; ++i) S.mm6[i] = R(0x0689 + i);
        mm6_weapons_energies(S.xw, XW);
        S.snap = 1; S.map = 1;
        W_(0x51, MAP_51);
        W_(0xF0, 4);
        return;
    }
    W_(0xF0, 2);
}
/* 3E:CD84 LDA $F0, after the play loop (the screen is black): 1 = RTS taken (to CD41) */
int mm6_wily5_result(void)
{
    if (s_on && mm6_wily5h_result()) { S.live = 0; S.down = 0; return 0; }   /* [H5] pads, refights: reloads */
    int k = cur(), f = R(0xF0);
    if (!s_on || k < 0 || R(0x51) != 0 || !mm6x_is_mm5x(k)) return 0;
    S.live = 0; S.down = 0;
    if (S.warp) { S.warp = 0; return 0; }                /* a pad / QA jump: reloaded at $0684 */
    if (f == 2 && k == W3) {                             /* MM5 4.3: past the hub, a death restarts at the hub */
        int hub = mm6_wily5_hub_page();
        if (hub >= 0 && R(0x0684) > hub) { W_(0x0684, hub); if (trace()) fprintf(stderr, "[wily5] Wily 3: back to the hub\n"); }
    }
    if (f != 1) return 0;
    S.beaten |= (uint8_t)(1u << (k - D1));
    int nk = k + 1;
    while (nk <= W4 && !mm6_crossover_stage_ready(nk)) ++nk;   /* (a stage that did not convert is skipped) */
    if (nk > W4) {                                       /* the castle is cleared: from Dark Man 1 next time */
        S.flags = (uint8_t)((S.flags & F_FLASH) | F_CLEAR);
        mm6_save_write();
        fprintf(stderr, "[wily5] castle cleared\n");
        mm6_select_show_game(5);
        if (mm6_scene5_begin && mm6_scene5_begin(MM6_SCENE5_ENDING, 0)) { W_(0x51, MAP_51); W_(0xF0, 4); return 0; }
        W_(0xF0, 0); W_(0x48, 0x50);                     /* without the ending: the MM5 select page (CA3D's faded-out level) */
        go(0xCD41);
        return 1;
    }
    int arg = 0, sc = k == D4 || (k < D4 && nk > D4) ? MM6_SCENE5_REVEAL : scene_for(nk, &arg);
    fprintf(stderr, "[wily5] stage %d clear -> %s -> stage %d\n", k, sc == MM6_SCENE5_REVEAL ? "Wily reveal" : sc == MM6_SCENE5_DARK_MAP ? "Dark Man map" : "Wily map", nk);
    next_stage(nk, sc, arg);
    return 0;
}
/* 3E:CDC3, a stage loads (a new stage after CE58, a death, a chained stage) */
void mm6_wily5_stage_begin(void)
{
    int k = cur();
    if (!s_on) return;
    if (S.map && R(0x51) == MAP_51) W_(0x51, 0);         /* after the scene: stage 0's slot */
    S.map = 0;
    mm6_wily5h_stage_begin();                            /* [H5] */
    if (k < 0 || !mm6x_is_mm5x(k) || R(0x51) != 0) { S.live = 0; return; }
    if (S.snap) {                                        /* MM5: weapons carried over the scene's CE58 refill */
        for (int i = 0; i < 9; ++i) if (S.mm6[i] != 0x80 && R(0x0689 + i) != 0x80) W_(0x0689 + i, S.mm6[i]);
        mm6_weapons_set_energies(S.xw, XW);
        S.snap = 0;
    }
    if (S.stage != k) { S.stage = (uint8_t)k; S.frames = 0; S.jumped = 0; }
    if ((S.flags & 7) != k - D1) reached(k);             /* (the cleared mark stays: the centre shows it) */
    S.live = 1; S.down = 0;
    if (trace()) fprintf(stderr, "[wily5] stage %d loads at page %d (beaten %02X flags %02X refights %02X)\n", k, R(0x0684), S.beaten, S.flags, S.refights);
}

/* Wily 3's first pad (03:$A47B pad 0: screen, x, y): touched, the player goes to the hub */
static void w3_pad(int k)
{
    const uint8_t *pad = m5(0x03, 0xA47B);
    if (!pad || k != W3) return;
    int page = mm6_wily5_page_of(k, pad[0]), hub = mm6_wily5_hub_page();
    if (page < 0 || hub < 0 || R(0x03A0) == 0) return;
    int px = R(0x046F) << 8 | R(0x0486), py = R(0x04CB), dx = px - (page << 8 | pad[1]), dy = py - pad[2];
    if (dx < -12 || dx > 12 || dy < -24 || dy > 8) return;
    fprintf(stderr, "[wily5] Wily 3: pad -> hub (page %d)\n", hub);
    mm6_wily5_warp(k, hub);
}

void mm6_wily5_frame(void)
{
    if (!s_on || cyc_mod_isolated()) return;
    mm6_wily5h_frame();                                  /* [H5] Wily 3's pads, hub, refights */
    int k = cur();
    if (k < 0 || !mm6x_is_mm5x(k) || R(0x51) != 0 || !S.live) return;
    if (R(0xF0) != 0) return;                            /* (a load still in progress, or the play loop ending) */
    if (S.frames < 0xFFFF) S.frames++;
    if (trace() && !(S.frames % 500)) fprintf(stderr, "[wily5] stage %d frame %u\n", k, S.frames);
    static int clear_at = -1, njump = -1, jpage[64], jat[64];
    if (clear_at < 0) { const char *e = getenv("MM6_WILY5_CLEAR"); clear_at = e ? atoi(e) : 0; }
    if (njump < 0) {                                     /* QA: MM6_WILY5_PAGE=P[@F][,P[@F]...] */
        const char *e = getenv("MM6_WILY5_PAGE");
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
        fprintf(stderr, "[wily5] QA: stage %d reloads at page %d\n", k, p);
        return;
    }
    if (S.down && !--S.down) { W_(0xF0, 1); S.live = 0; fprintf(stderr, "[wily5] stage %d clear\n", k); return; }
    if (clear_at > 0 && S.frames == clear_at) {
        W_(0xF0, 1); S.live = 0;
        fprintf(stderr, "[wily5] QA: stage %d clear forced\n", k);
        return;
    }
    (void)w3_pad;                                        /* [H5] the pads are mm6_wily5h.c's */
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

void mm6_wily5_enable(int on)
{
    s_on = on;
    mm6_wily5h_enable(on);                               /* [H5] */
    uint8_t beaten = S.beaten, flags = S.flags, refights = S.refights;
    memset(&S, 0, sizeof S);
    S.beaten = beaten; S.flags = flags; S.refights = refights;   /* (the save's, loaded at the title) */
}
void mm6_wily5_register(void)
{
    mm6_wily5h_register();                               /* [H5] */
    nes_mod_register_savestate_hook("mm6.wily5", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.wily5", ss_valid);
}
