/* [S4] Mega Man 4's endgame: the flow around its stages (see mm6_wily4.h).
 *
 * MM6's main loop (3E:CD41-CDC0, tools/crossover/FORTRESS_FLOW.md section 1; mm6_wily3.c has the same
 * hooks for MM3's castle): CD41 select -> CD49 JSR CE58 (new stage: checkpoint cleared, weapons refilled
 * at 3B:BA3F) -> CD4C load -> play until $F0 != 0 -> CD84: 1 clear, 2 death, 3 game over, >= 4 CDBD
 * JSR F6CF (MM6's castle-map screen, where mm6_scene4.c plays MM4's scenes) then CD49.
 *   - CD84 ("mm6.wily4.result"): a castle stage clear ($F0 = 1) sets its $AA bit and chains to the next
 *     stage through its scene (MM4 order: Cossack map, the saucer after Cossack 4, the Wily map);
 *     Wily 4's clear marks the castle cleared and plays the ending (mm6_ending4.c returns to the MM4
 *     page). A scene is asked of mm6_scene4_begin (C4); when it is not there, the next stage is loaded
 *     at once (MM6's death exit $F0 = 2 to CD4C, no life lost) with the energy refilled here.
 *   - CE58 ("mm6.wily4.new-stage"): $51 back to 0 after the castle map; the stage reached is saved.
 *     Every castle entry goes through CE58 / BA3F: HP and weapons full (MM4's rule, no energy kept).
 *   - CE29 ("mm6.wily4.loaded"): play starts (QA timing, the stand-in boss clear).
 *   - Checkpoints: MM4's (mm6_crossover4.c: one per stage, Wily 3's at the hub, none in Wily 4).
 *   - Deaths: MM6 reloads the stage at $0684. Game over: CONTINUE restarts the stage reached.
 * QA (mm6_wily4.h): MM6_WILY4_CLEAR, MM6_WILY4_PAGE, MM6_WILY4_TRACE. */
#include "mm6_wily4.h"
#include "mm6_crossover.h"
#include "mm6_bosses.h"
#include "mm6_save.h"
#include "mm6_weapons.h"
#include "mm6_scene4.h"
#include "mm6_wily4h.h"
#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W_(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define C1 MM6X_COSSACK4_FIRST
#define C4 (MM6X_COSSACK4_FIRST + 3)
#define W1 MM6X_WILY4_FIRST
#define W4 (MM6X_WILY4_FIRST + 3)
#define MAP_51 0x0C            /* $51 for MM6's castle-map screen (F6CF ORs 8; CE58 clears it) */
#define F_REVEAL 0x40
#define F_CLEAR 0x80

/* C4's scenes (mm6_scene4.c); weak so the flow runs without them */
int mm6_scene4_begin(int scene, int arg) __attribute__((weak));
int mm6_scene4_reveal_frame(int t) __attribute__((weak));

static struct {
    uint8_t version;
    uint8_t beaten;       /* castle stages cleared: bit i = stage C1 + i (MM4's $AA) */
    uint8_t flags;        /* bits 0-2 the stage reached (0-7), F_REVEAL, F_CLEAR */
    uint8_t refights;     /* Wily 3's refights done (MM4's $AC) */
    uint8_t map;          /* the select chose the castle: the next CE58 is a castle entry */
    uint8_t live;         /* a castle stage is loaded and playing */
    uint8_t down;         /* frames since the stand-in boss died (0 none) */
    uint8_t jumped;       /* QA MM6_WILY4_PAGE: this entry jumped */
    uint16_t frames;      /* frames played since the stage started at CE58 (QA timers: deaths do not reset it) */
    uint16_t reveal_t;    /* the reveal's frame (select page) */
} S;
#define SS_VERSION 1
static int s_on;
static int cur(void) { return mm6_crossover_current(); }
static int trace(void) { static int t = -1; if (t < 0) t = getenv("MM6_WILY4_TRACE") != NULL; return t; }

/* ---- queries ----------------------------------------------------------------- */
uint8_t mm6_wily4_beaten(void) { return S.beaten; }
uint8_t mm6_wily4_flags(void) { return S.flags; }
uint8_t mm6_wily4_refights(void) { return S.refights; }
void mm6_wily4_set(uint8_t beaten, uint8_t flags, uint8_t refights) { S.beaten = beaten; S.flags = flags; S.refights = refights; }
void mm6_wily4_set_refights(uint8_t m) { S.refights = m; }
int mm6_wily4_cleared(void) { return (S.flags & F_CLEAR) != 0; }
void mm6_wily4_leave(void) { mm6_wily4h_leave(); S.map = 0; S.live = 0; S.down = 0; S.frames = 0; }

static uint64_t beaten_rm(void)
{
    uint64_t b = mm6_bosses_beaten();
    const char *qa = getenv("MM6_WPN_BEATEN");          /* QA: the weapons' "beaten" mask opens the centre too */
    if (qa) b |= (uint64_t)strtoull(qa, NULL, 16);
    return b;
}
int mm6_wily4_unlocked(void)
{
    const uint64_t rm = 0xFFull << 16;
    return s_on && (beaten_rm() & rm) == rm && mm6_crossover_stage_ready(C1);
}
int mm6_wily4_entry_stage(void)
{
    int w = mm6_wily4_cleared() ? 0 : S.flags & 7;
    while (w > 0 && !mm6_crossover_stage_ready(C1 + w)) --w;
    return C1 + w;
}
int mm6_wily4_cell_stage(int cell)
{
    if (cell != 4) return -2;
    return mm6_wily4_unlocked() ? mm6_wily4_entry_stage() : -1;
}
/* the scene for entering stage k from the select (the map before it) */
static int map_scene(int k, int *arg)
{
    if (mm6x_is_cossack4(k)) { *arg = (k - C1) | (k == C1 && !S.beaten && !mm6_wily4_cleared() ? MM6_SCENE4_FIRST : 0); return MM6_SCENE4_COSSACK_MAP; }
    *arg = k - W1;
    return MM6_SCENE4_WILY_MAP;
}
uint8_t mm6_wily4_enter(int k)
{
    S.map = 1;
    int arg = 0, sc = map_scene(k, &arg);
    if (mm6x_is_mm4x(k) && mm6_scene4_begin) mm6_scene4_begin(sc, arg);
    if (trace()) fprintf(stderr, "[wily4] enter stage %d (scene %d arg %02X)\n", k, sc, arg);
    return MAP_51;
}
int mm6_wily4_reveal_step(void)
{
    if (!mm6_wily4_unlocked() || (S.flags & F_REVEAL)) return 0;
    if (mm6_scene4_reveal_frame && mm6_scene4_reveal_frame(S.reveal_t)) { if (S.reveal_t < 0xFFFF) S.reveal_t++; return 1; }
    S.flags |= F_REVEAL; S.reveal_t = 0;
    mm6_save_write();
    if (trace()) fprintf(stderr, "[wily4] reveal seen\n");
    return 0;
}
void mm6_wily4_boss_down(int k)
{
    if (s_on && k == cur() && mm6x_is_mm4x(k) && !S.down) { S.down = 1; fprintf(stderr, "[wily4] stage %d: boss down\n", k); }
}

/* ---- hooks --------------------------------------------------------------------- */
/* MM4's refill (fixed L_C846 on a stage entry) when a stage loads without CE58 / BA3F */
static void refill(void)
{
    for (int i = 0; i < 64 && mm6_weapons_refill_all(1); ++i) mm6_weapons_refill_all(0);
}
/* Load crossover stage k next without the select: through MM6's castle-map screen when a scene plays
 * there (CE58 then refills), else at once (MM6's death exit: CD4C reloads at page $0684, no life lost). */
static void next_stage(int k, int scene, int arg)
{
    mm6_crossover_choose(k);
    if (scene && mm6_scene4_begin && mm6_scene4_begin(scene, arg)) {
        S.map = 1;
        W_(0x51, MAP_51);
        W_(0xF0, 4);
        return;
    }
    W_(0x0684, 0); W_(0x0685, 0); W_(0x0686, 0);
    S.flags = (uint8_t)((S.flags & ~7) | (k - C1));
    S.jumped = 0; S.frames = 0;
    refill();
    mm6_save_write();
    W_(0xF0, 2);
}
/* 3E:CD84 LDA $F0, after the play loop (the screen is black). */
static int on_result(uint16_t addr)
{
    (void)addr;
    int k = cur(), f = R(0xF0);
    if (!s_on || k < 0 || R(0x51) != 0 || !mm6x_is_mm4x(k)) return 0;
    if (mm6_wily4h_result()) { S.live = 0; return 0; }   /* [H4] a Wily 3 pad's warp: reloaded there */
    S.live = 0; S.down = 0;
    if (f != 1) return 0;
    S.beaten |= (uint8_t)(1u << (k - C1));
    if (k == W4) {                                       /* the castle is cleared: the ending */
        S.flags = (uint8_t)((S.flags & ~7) | F_CLEAR);
        mm6_save_write();
        fprintf(stderr, "[wily4] castle cleared\n");
        if (mm6_scene4_begin && mm6_scene4_begin(MM6_SCENE4_ENDING, 0)) { W_(0x51, MAP_51); W_(0xF0, 4); }
        return 0;                                        /* without it: MM6's stage clear, the select */
    }
    if (!mm6_crossover_stage_ready(k + 1)) return 0;
    if (k == C4) {
        fprintf(stderr, "[wily4] Cossack 4 clear -> saucer -> Wily 1\n");
        next_stage(W1, MM6_SCENE4_SAUCER, 0);
        return 0;
    }
    int nk = k + 1, arg = mm6x_is_cossack4(nk) ? nk - C1 : nk - W1;
    fprintf(stderr, "[wily4] %s %d clear -> map -> stage %d\n", mm6x_is_cossack4(k) ? "Cossack" : "Wily",
            mm6x_is_cossack4(k) ? k - C1 + 1 : k - W1 + 1, nk);
    next_stage(nk, mm6x_is_cossack4(nk) ? MM6_SCENE4_COSSACK_MAP : MM6_SCENE4_WILY_MAP, arg);
    return 0;
}

/* 3E:CE58 (from CD49): a new stage starts (checkpoint cleared, weapons refilled at 3B:BA3F). */
static int on_new_stage(uint16_t addr)
{
    (void)addr;
    int k = cur();
    int was_map = S.map;
    S.map = 0;
    if (!s_on || k < 0 || !mm6x_is_mm4x(k)) return 0;
    mm6_wily4h_new_stage(k);                             /* [H4] */
    if (R(0x51) & 0x08) W_(0x51, 0);                     /* after the castle map: stage 0's slot */
    S.flags = (uint8_t)((S.flags & ~7) | (k - C1));
    S.jumped = 0; S.frames = 0;                          /* (the QA timer runs from here, deaths included) */
    mm6_save_write();                                    /* the stage reached */
    if (trace()) fprintf(stderr, "[wily4] new stage %d (map %d) beaten %02X flags %02X\n", k, was_map, S.beaten, S.flags);
    return 0;
}

/* 3E:CE29, the stage is loaded. */
static int on_loaded(uint16_t addr)
{
    (void)addr;
    if (!s_on) return 0;
    S.live = cur() >= 0 && mm6x_is_mm4x(cur());
    S.down = 0;
    mm6_wily4h_loaded();                                 /* [H4] */
    if (trace()) fprintf(stderr, "[wily4] loaded stage %d ($51 %02X live %d)\n", cur(), R(0x51), S.live);
    return 0;
}

void mm6_wily4_frame(void)
{
    if (!s_on || cyc_mod_isolated()) return;
    mm6_wily4h_frame();                                  /* [H4] Wily 3's pads, hub and refights */
    int k = cur();
    if (k < 0 || !mm6x_is_mm4x(k) || R(0x51) != 0 || !S.live) return;
    if (R(0xF0) != 0) { S.live = 0; return; }
    if (S.frames < 0xFFFF) S.frames++;
    static int clear_at = -1, njump = -1, jpage[64], jat[64];
    if (clear_at < 0) { const char *e = getenv("MM6_WILY4_CLEAR"); clear_at = e ? atoi(e) : 0; }
    if (njump < 0) {                                     /* QA: MM6_WILY4_PAGE=P[@F][,P[@F]...] */
        const char *e = getenv("MM6_WILY4_PAGE");
        njump = 0;
        while (e && *e && njump < 64) {
            char *end;
            jpage[njump] = (int)strtol(e, &end, 10); jat[njump] = 2;
            if (*end == '@') jat[njump] = (int)strtol(end + 1, &end, 10);
            ++njump;
            e = *end == ',' ? end + 1 : "";
        }
    }
    if (S.jumped < njump && S.frames == jat[S.jumped]) {   /* the next QA jump: reload at that page (no life lost) */
        int p = jpage[S.jumped++];
        S.live = 0;
        W_(0x0684, p); W_(0x0685, 0); W_(0x0686, 0);
        W_(0xF0, 2);
        fprintf(stderr, "[wily4] QA: stage %d reloads at page %d\n", k, p);
        return;
    }
    if (S.down && ++S.down > 90) { W_(0xF0, 1); S.live = 0; fprintf(stderr, "[wily4] stage %d clear (stand-in boss)\n", k); return; }
    if (clear_at > 0 && S.frames == clear_at) {
        W_(0xF0, 1); S.live = 0;
        fprintf(stderr, "[wily4] QA: stage %d clear forced\n", k);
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

static const char *const k_hooks[] = {"mm6.wily4.result", "mm6.wily4.new-stage", "mm6.wily4.loaded"};
void mm6_wily4_enable(int on)
{
    s_on = on;
    memset(&S, 0, sizeof S);
    mm6_wily4h_enable(on);                               /* [H4] */
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i) nes_mod_set_function_hook_enabled(k_hooks[i], on);
}
void mm6_wily4_register(void)
{
    nes_mod_register_function_entry_plugin("mm6.wily4.result", 0xCD84, on_result);
    nes_mod_register_function_entry_plugin("mm6.wily4.new-stage", 0xCE58, on_new_stage);
    nes_mod_register_function_entry_plugin("mm6.wily4.loaded", 0xCE29, on_loaded);
    nes_mod_register_savestate_hook("mm6.wily4", ss_get, ss_set);
    mm6_wily4h_register();                               /* [H4] */
    nes_mod_register_savestate_validator("mm6.wily4", ss_valid);
}
