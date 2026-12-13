/* [S3] Mega Man 3's endgame: the flow around its stages (see mm6_wily3.h).
 *
 * MM6's main loop (3E:CD41-CDC0, tools/crossover/FORTRESS_FLOW.md section 1; mm6_wily2.c has the
 * same hooks for MM2's castle): CD41 select -> CD49 JSR CE58 (new stage: checkpoint cleared, weapons
 * refilled at 3B:BA3F) -> CD4C load -> play until $F0 != 0 -> CD84: 1 clear, 2 death, 3 game over,
 * >= 4 CDBD JSR F6CF (MM6's castle-map screen, where mm6_scene3.c plays MM3's scenes) then CD49.
 *   - CD84 ("mm6.wily3.result"): Break Man's clear ($F0 = 1) marks him beaten (mm6_bosses.c bit 48)
 *     and chains to the Gamma cutscene and Wily 1 (entered as from the select: CE58 refills every
 *     weapon, MM3's Break Man rule); a Wily stage clear chains to the Wily map and the next Wily
 *     stage (chain: CE58 keeps the weapon energy, MM3's wily_stage_clear keeps it too, HP full);
 *     Wily 6's clear marks the castle cleared and plays the ending (mm6_scene3.c returns to the MM3
 *     page). A scene is asked of mm6_scene3_begin (C3); when it is not there, the next stage is
 *     loaded at once (MM6's death exit $F0 = 2 to CD4C, which keeps the energy; no life lost).
 *   - CE58 ("mm6.wily3.new-stage"): $51 back to 0 after the castle map; the Wily stage reached is
 *     saved; a chained stage keeps the energy.
 *   - CE29 ("mm6.wily3.loaded"): play starts (QA timing, the stand-in boss clear).
 *   - Checkpoints: MM3's ($AAF8 screen list of the table bank, MM3_ENDGAME_STAGES.md 1.1): once the
 *     player's page reaches one, MM6's restart page $0684 moves there (as mm6_crossover4.c does).
 *   - Deaths: MM6 reloads the stage at $0684 (Break Man: his one page, the fight starts over, MM3's
 *     death_handler rule). Game over: CONTINUE restarts the stage reached with full energy.
 * QA: MM6_WILY3_CLEAR=N forces the clear ($F0 = 1) N frames after a Break Man / Wily stage loads. */
#include "mm6_wily3.h"
#include "mm6_crossover.h"
#include "mm6_bosses.h"
#include "mm6_save.h"
#include "mm6_scene3.h"
#include "mm6_wily3h.h"
#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W_(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define BREAK MM6X_BREAK3
#define WILY1 MM6X_WILY3_FIRST
#define WILY6 (MM6X_WILY3_FIRST + 5)
#define MAP_51 0x0C            /* $51 for MM6's castle-map screen (F6CF ORs 8; CE58 clears it) */

/* C3's scenes (mm6_scene3.c); weak so the flow runs without them */
int mm6_scene3_begin(int scene, int arg) __attribute__((weak));

static struct {
    uint8_t version;
    uint8_t progress;     /* bits 0-2 Wily stage reached (0-5), bit 7 castle cleared */
    uint8_t refights;     /* Wily 4's refights done (bit i: Robot Master i) */
    uint8_t map;          /* the select chose the castle: the next CE58 is a castle entry */
    uint8_t chain;        /* the next CE58 is a chained Wily stage (keep the weapons) */
    uint8_t keep;         /* CE58 .. CE29: this load keeps the weapons */
    uint8_t live;         /* a Break Man / Wily stage is loaded and playing */
    uint8_t down;         /* frames since the stand-in boss died (0 none) */
    uint16_t frames;      /* frames played since that load (QA) */
} S;
#define SS_VERSION 1
static int s_on;
static int cur(void) { return mm6_crossover_current(); }
static int castle(int k) { return mm6x_is_wily3(k) || mm6x_is_break3(k); }

/* ---- queries ----------------------------------------------------------------- */
uint8_t mm6_wily3_progress(void) { return S.progress; }
void mm6_wily3_set_progress(uint8_t b) { S.progress = (uint8_t)((b & 0x80) | ((b & 7) < MM6X_WILY3_STAGES ? b & 7 : 0)); }
uint8_t mm6_wily3_refights(void) { return S.refights; }
void mm6_wily3_set_refights(uint8_t m) { S.refights = m; }
int mm6_wily3_cleared(void) { return (S.progress & 0x80) != 0; }
int mm6_wily3_keep_ammo(void) { return s_on && S.keep; }
void mm6_wily3_leave(void) { S.map = 0; S.chain = 0; S.keep = 0; S.live = 0; S.down = 0; S.frames = 0; mm6_wily3h_leave(); }

static uint64_t beaten(void)
{
    uint64_t b = mm6_bosses_beaten();
    const char *qa = getenv("MM6_WPN_BEATEN");          /* QA: the weapons' "beaten" mask opens tiers too */
    if (qa) b |= (uint64_t)strtoull(qa, NULL, 16);
    return b;
}
int mm6_wily3_tier(void)
{
    if (!s_on) return 0;
    uint64_t b = beaten();
    const uint64_t rm = 0xFFull << 8, docs = 0xFull << MM6X_DOC3_FIRST, brk = 1ull << BREAK;
    if ((b & rm) != rm || !mm6_crossover_stage_ready(MM6X_DOC3_FIRST)) return 0;
    if ((b & docs) != docs) return 1;
    if (!(b & brk) || !mm6_crossover_stage_ready(WILY1)) return mm6_crossover_stage_ready(BREAK) ? 2 : 1;
    return 3;
}
/* MM3's Doc tier corners (stage select $9CE1 + $09: TL Spark, TR Needle, BL Gemini, BR Shadow) */
int mm6_wily3_cell_stage(int cell)
{
    if (mm6_wily3_tier() < 1) return -2;
    switch (cell) {
    case 0: return MM6X_DOC3_FIRST + 2;
    case 2: return MM6X_DOC3_FIRST + 0;
    case 6: return MM6X_DOC3_FIRST + 1;
    case 8: return MM6X_DOC3_FIRST + 3;
    case 4: return mm6_wily3_tier() == 2 ? BREAK : mm6_wily3_tier() == 3 ? mm6_wily3_entry_stage() : -1;
    default: return -2;
    }
}
int mm6_wily3_entry_stage(void)
{
    if (mm6_wily3_tier() == 2) return BREAK;
    int w = mm6_wily3_cleared() ? 0 : S.progress & 7;
    while (w > 0 && !mm6_crossover_stage_ready(WILY1 + w)) --w;
    return WILY1 + w;
}
/* The centre cell: a Wily stage through the Wily map (mm6_scene3.c) when it can play; [H3] Break Man
 * loads at once as MM3's wily_gate_entry does ($51 = 0; mm6_wily3h.c skips MM6's boss intro screen) */
uint8_t mm6_wily3_enter(int k)
{
    S.map = 1; S.chain = 0; S.keep = 0;
    if (mm6x_is_break3(k)) return 0;
    if (mm6x_is_wily3(k) && mm6_scene3_begin) mm6_scene3_begin(MM6_SCENE3_MAP, k - WILY1);
    return MAP_51;
}
void mm6_wily3_boss_down(int k)
{
    if (s_on && k == cur() && mm6x_is_mm3x(k) && !S.down) { S.down = 1; fprintf(stderr, "[wily3] stage %d: boss down\n", k); }
}

/* ---- hooks --------------------------------------------------------------------- */
/* Load crossover stage k next without the select: through MM6's castle-map screen when a scene plays
 * there, else at once (MM6's death exit: CD4C reloads at page $0684, no life lost, energy kept). */
static void next_stage(int k, int scene, int arg, int chain)
{
    mm6_crossover_choose(k);
    S.chain = (uint8_t)chain;
    if (scene && mm6_scene3_begin && mm6_scene3_begin(scene, arg)) {
        W_(0x51, MAP_51);
        W_(0xF0, 4);
        return;
    }
    W_(0x0684, 0); W_(0x0685, 0); W_(0x0686, 0);
    S.progress = (uint8_t)((S.progress & 0x80) | (mm6x_is_wily3(k) ? k - WILY1 : 0));
    S.keep = 0; S.chain = 0;                             /* (no CE58: BA3F does not run, energy stays) */
    mm6_save_write();
    W_(0xF0, 2);
}
/* 3E:CD84 LDA $F0, after the play loop (the screen is black). */
static int on_result(uint16_t addr)
{
    (void)addr;
    if (mm6_wily3h_result()) return 0;                   /* [H3] a Wily 4 teleport: the stage reloads */
    int k = cur(), f = R(0xF0);
    if (s_on && k >= 0 && mm6x_is_doc3(k) && f == 1 && R(0x51) == 0) {   /* a Doc stage's second Doc Robot: beaten */
        mm6_bosses_set_beaten(mm6_bosses_beaten() | 1ull << k);
        S.live = 0; S.down = 0;
        fprintf(stderr, "[wily3] %s beaten\n", k == 44 ? "Doc Needle" : k == 45 ? "Doc Gemini" : k == 46 ? "Doc Spark" : "Doc Shadow");
        mm6_save_write();
        return 0;
    }
    if (!s_on || k < 0 || R(0x51) != 0 || !castle(k)) return 0;
    S.live = 0; S.down = 0;
    if (f != 1) return 0;
    if (k == BREAK) {                                    /* Break Man beaten: Gamma, then Wily 1 */
        mm6_bosses_set_beaten(mm6_bosses_beaten() | 1ull << BREAK);
        S.progress &= 0x80;
        fprintf(stderr, "[wily3] Break Man beaten -> Gamma -> Wily 1\n");
        if (mm6_crossover_stage_ready(WILY1)) next_stage(WILY1, MM6_SCENE3_GAMMA, 0, 0);
        return 0;
    }
    if (k == WILY6) {                                    /* the castle is cleared: the ending */
        S.progress = 0x80;
        mm6_save_write();
        fprintf(stderr, "[wily3] castle cleared\n");
        if (mm6_scene3_begin && mm6_scene3_begin(MM6_SCENE3_ENDING, 0)) { W_(0x51, MAP_51); W_(0xF0, 4); }
        return 0;                                        /* without it: stock password, menu */
    }
    if (!mm6_crossover_stage_ready(k + 1)) return 0;
    fprintf(stderr, "[wily3] Wily %d clear -> map -> Wily %d\n", k - WILY1 + 1, k - WILY1 + 2);
    next_stage(k + 1, MM6_SCENE3_MAP, k + 1 - WILY1, 1);
    return 0;
}

/* 3E:CE58 (from CD49): a new stage starts (checkpoint cleared, weapons refilled at 3B:BA3F). */
static int on_new_stage(uint16_t addr)
{
    (void)addr;
    int k = cur();
    mm6_wily3h_new_stage(k, S.map != 0 && !S.chain);    /* [H3] Wily 4 entered from the select keeps its refights */
    S.map = 0;
    if (!s_on || k < 0 || !castle(k)) { S.chain = 0; S.keep = 0; return 0; }
    if (R(0x51) & 0x08) W_(0x51, 0);                     /* after the castle map: stage 0's slot */
    S.keep = S.chain;
    S.chain = 0;
    if (mm6x_is_wily3(k)) {
        S.progress = (uint8_t)((S.progress & 0x80) | (k - WILY1));
        mm6_save_write();                                /* the Wily stage reached */
    }
    if (getenv("MM6_WILY3_TRACE")) fprintf(stderr, "[wily3] new stage %d keep %d progress %02X\n", k, S.keep, S.progress);
    return 0;
}

/* 3E:CE29, the stage is loaded. */
static int on_loaded(uint16_t addr)
{
    (void)addr;
    if (!s_on) return 0;
    S.keep = 0;
    S.live = cur() >= 0 && mm6x_is_mm3x(cur());
    S.frames = 0; S.down = 0;
    mm6_wily3h_loaded();                                 /* [H3] */
    return 0;
}

/* MM3's checkpoints of stage k: MM6 pages (ascending), count */
static int checkpoints(int k, int *pages, int cap)
{
    const uint8_t *m3 = mm6_crossover_mm3();
    int s = mm6x_mm3_stage(k), n = 0;
    if (!m3 || s < 0 || mm6x_is_break3(k)) return 0;
    int first[48], last[48], nr = mm6x_mm3_rooms_for(k, first, last, 48);
    if (nr <= 0) return 0;
    for (int i = 0; i < 8 && n < cap; ++i) {
        int scr = m3[(unsigned)s * 0x2000u + 0x0AF8u + (unsigned)i];
        if (!scr || scr == 0xFF || scr > last[nr - 1] || (n && scr <= pages[n - 1])) break;
        pages[n++] = scr;
    }
    return n;
}

void mm6_wily3_frame(void)
{
    if (!s_on || cyc_mod_isolated()) return;
    mm6_wily3h_frame();                                  /* [H3] Wily 4's hub and refights */
    int k = cur();
    if (k < 0 || !mm6x_is_mm3x(k) || R(0x51) != 0 || !S.live) return;
    if (R(0xF0) != 0) { S.live = 0; return; }
    if (S.frames < 0xFFFF) S.frames++;
    int cp[8], n = checkpoints(k, cp, 8), page = R(0x046F);
    for (int i = n - 1; i >= 0; --i)
        if (page >= cp[i]) { if (R(0x0684) < cp[i]) { W_(0x0684, cp[i]); W_(0x0685, 0); W_(0x0686, 0); } break; }
    static int clear_at = -1;
    if (clear_at < 0) { const char *e = getenv("MM6_WILY3_CLEAR"); clear_at = e ? atoi(e) : 0; }
    if (S.down && ++S.down > 90) { W_(0xF0, 1); S.live = 0; fprintf(stderr, "[wily3] stage %d clear (stand-in boss)\n", k); return; }
    if (clear_at > 0 && S.frames == clear_at) {
        W_(0xF0, 1); S.live = 0;
        fprintf(stderr, "[wily3] QA: stage clear forced\n");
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

static const char *const k_hooks[] = {"mm6.wily3.result", "mm6.wily3.new-stage", "mm6.wily3.loaded"};
void mm6_wily3_enable(int on)
{
    s_on = on;
    memset(&S, 0, sizeof S);
    mm6_wily3h_enable(on);                               /* [H3] */
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i) nes_mod_set_function_hook_enabled(k_hooks[i], on);
}
void mm6_wily3_register(void)
{
    nes_mod_register_function_entry_plugin("mm6.wily3.result", 0xCD84, on_result);
    nes_mod_register_function_entry_plugin("mm6.wily3.new-stage", 0xCE58, on_new_stage);
    nes_mod_register_function_entry_plugin("mm6.wily3.loaded", 0xCE29, on_loaded);
    nes_mod_register_savestate_hook("mm6.wily3", ss_get, ss_set);
    mm6_wily3h_register();                               /* [H3] */
    nes_mod_register_savestate_validator("mm6.wily3", ss_valid);
}
