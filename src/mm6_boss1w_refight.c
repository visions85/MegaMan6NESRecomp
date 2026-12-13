/* [B1c] Mega Man 1's Robot Master refights in the Wily castle (crossover 64 = Wily 2, 66 = Wily 4) and Wily 4's
 * warp items. MM1_WILY_BOSSES.md 3.1 / 3.2, MM1_WILY_STAGES.md 2.2 / 2.4; MM1 code (mm1-plasticsmoke):
 * 05:$BD98 ai_teleporter_trigger, F:$DB8C boss_fight_controller (boss_rm_spawn, boss_rematch_check, phases
 * 3 / 4), F:$F39B boss_hp_fill_tick, F:$CA2D boss_defeated (rematch path), 05:$942F warp_teleport_out and
 * scroll_right's $B0 arrival. Every number is read from the player's MM1 PRG at run time.
 *
 *   $3B trigger (list record at ($80,$80) on W2 $1C / $20, W4 $1D-$20): on its first tick the refight starts:
 *     game_mode = W2 $1C Cut (0), else Elec (4); W4 05:$BDCA[screen] (Bomb 2, Fire 3, Ice 1, Guts 5); the
 *     player's input is held (MM1 demo_flag, walk-in input none) until the fight. Wily 1's $3B is the Foot
 *     Holder pair (as S1's stand-in: itself + a second at x $4C).
 *   The Robot Master (his generated kind $80 + mode, copied by S1 into the Wily stage) is made the next frame
 *     (MM1 seq_step 2 -> boss_rm_spawn): anim $ED91[mode], x $ED9A[mode] (W2: x $40, facing right), y
 *     $EDA3[mode], anim_frame 1, $3F = $5E, mode 0 queues sound $26. He goes to slot 8 (MM6's bar).
 *     Seq 3: the intro anim plays once (mode 2: Bomb Man's toss, record $0C with y speed 3.30 up, at
 *     anim_frame $3C); from $3F < $3A the bar fills (+1 on even frames, sound $18 every 8: b1w_fill_bar);
 *     $3F counts down; the anim wrapping to 0 -> seq 4, anim - 1 (idle). Seq 4: fill, $3F to 0 -> the fight
 *     from the next frame: his own AI (mm6_boss1_<stage>.c, phase 0 = MM1's first seq_step 5 frame) with the
 *     Robot Master's rows (mm6_enemies.c en_boss_hits maps a refight body to his stage), iframes, spark
 *     (none on Wily 4: MM1 F:$C8B2), contact $FEBB[mode]. MM1's boss check runs from seq 5 only.
 *     Music: the trigger queues none; the stage theme plays on (MM1).
 *   Won (boss_defeated, mode != stage): 32 frames held (the world frozen, the player too), then the death
 *     burst (MM1: orbs $5F; here MM6's boss rings, as the crossover's MM1 Robot Master stages) and MM1's 12
 *     orb ticks held, then the room's record opens (S1's mm6x1_refight_won = $C14E[mode] -> type 0: W2's
 *     floor gap, invisible as MM1's) and on Wily 4 the warp item $43 at (x 8, y $B0) (slot $1F, falls).
 *     No weapon, no stage end; the +10000 points have no MM6 counterpart (dropped as every MM1 score).
 *   $43 warp (the item, and the hub's invisible teleporter at $1C (216,48)): touched, MM6's teleport out (MM1:
 *     the beam-up anim $14 until it wraps), then S1's reload at the next page (MM1: scroll_right into the next
 *     screen); he appears at (x $10, y $B4) standing, facing right, with no READY (scroll_right's $B0 path).
 * State: en_stage_ram() bytes 0-7 (refight rooms / hub are not boss rooms: B1a's base leaves 0-11 to us there;
 *   the Robot Master AIs use 10-13 as on their own stages), object fields. No C statics. */
#include "mm6_set1.h"
#include "mm6_boss1_kit.h"
#include "mm6_boss1w.h"
#include "mm6_enemies1x.h"
#include "mm6_crossover1.h"
#include "mm6_wily1.h"
#include "cyc_mod.h"
#include "cyc_ring.h"
#include <stdio.h>

enum { R_ST = 0, R_3F = 1, R_MODE = 2, R_T0 = 3, R_TICK = 4, R_WARP = 5, R_WPAGE = 6, R_CNT = 7 };
enum { ST_NONE = 0, ST_START, ST_INTRO, ST_WAIT, ST_FIGHT, ST_HOLD, ST_ORBS, ST_WON };
enum { WARP_NONE = 0, WARP_OUT, WARP_LAND };
/* MM1 (recomp, Wily 4 $1D -> $1E): the item taken on frame T, the player gone at T+12 (beam anim), scroll_right,
 * shown at $1E's x $10 at T+138, the next trigger at T+150 */
#define WARP_APPEAR 137
#define FC R(0xF3)                                   /* MM6's frame counter */
#define FN ((unsigned)cyc_ring_frame)                /* QA traces: the host frame */
static uint8_t *sr(void) { return en_stage_ram(); }
static int stage1(const Obj *o) { return mm6x_mm1_stage(o->stage); }

typedef AiFn (*Lookup)(uint8_t);
static AiFn rm_ai(int mode)
{
    static const Lookup k[6] = {mm6_boss1_cut, mm6_boss1_ice, mm6_boss1_bomb, mm6_boss1_fire, mm6_boss1_elec, mm6_boss1_guts};
    return mode >= 0 && mode < 6 ? k[mode]((uint8_t)(0x80 + mode)) : NULL;
}
static int touched(const Obj *o, int rx, int ry)
{
    int x, y;
    en_player_pos(&x, &y);
    int dx = x - px(o->x), dy = y - px(o->y);
    return dx > -rx && dx < rx && dy > -ry && dy < ry;
}

/* ---- the Robot Master ---------------------------------------------------------------------- */
static void spawn_frame(Obj *o)                      /* boss_rm_spawn (MM1 seq 2 -> 3) */
{
    uint8_t *s = sr(), *r = k_ram();
    int m = s[R_MODE];
    r[K_44] = 0; r[K_43] = 0;
    k_set_anim(en1_rd(7, 0xED91u + (unsigned)m));
    o->timer = 1; o->aux = 0; o->vx = 0; o->vy = 0;
    s[R_3F] = 0x5E; s[R_ST] = ST_INTRO;
    if (m == 0) mm6_music_mm1_sfx(0x26);
    b1w_start_bar(o);
    if (b1w_tracing()) fprintf(stderr, "[b1w-refight] mode %d: Robot Master at %d,%d\n", m, px(o->x), px(o->y));
}
static void intro_step(Obj *o)                       /* boss_fight_controller phases 3 / 4 */
{
    uint8_t *s = sr(), *r = k_ram();
    if (s[R_ST] == ST_INTRO) {
        if (s[R_MODE] == 2 && o->timer == 0x3C) {        /* Bomb Man's toss */
            int b = k_spawn(o, 0x0C);
            if (b >= 0) { en_set_speed(b, R(O_VX + b) << 8 | R(O_VXSUB + b), -0x0330); r[K_44]++; }
        }
        if (s[R_3F] < 0x3A) b1w_fill_bar(o);
        s[R_3F]--;
        if (o->timer == 0) { s[R_ST] = ST_WAIT; k_set_anim(k_anim() - 1); }
    } else {
        b1w_fill_bar(o);
        if (--s[R_3F] == 0) s[R_ST] = ST_FIGHT;
    }
}
/* boss_defeated's death orbs (anim $5F, added to the refight kinds by mm6_enemies1x.c): children of the boss's
 * kind with phase $FF, O_INDEX $FF; 3 orbs on ticks 4 / 8 (7:$C30D / $C310 / $C313), the 12-way ring on the
 * last tick (7:$F88A-$F8BA), sound $12 (as mm6_boss1w.c's b1w_boss_death, which ends in a stage clear) */
enum { PH_ORB = 0xFF, A_ORB = 0x5F };
static void orb_spawn(Obj *o, int x, int y, int vx, int vy, int right)
{
    int k = en_spawn(o->stage, o->kd->type, x, y, right);
    if (k < 0) return;
    W(O_PHASE + k, PH_ORB); W(O_TIMER + k, 0x10); W(O_AUX + k, 0); W(O_INDEX + k, 0xFF);
    en_set_speed(k, right ? vx : -vx, vy);
}
/* (also the Wily Machine's: mm6_boss1w_machine.c) tick 0-11 at (x, y) world px; tick -1: the ring alone, no sound */
void b1w_orbs_at(Obj *o, int x, int y, int tick)
{
    int left = 12 - tick;
    if (tick >= 0 && left > 0 && !(left & 3)) {
        unsigned y4 = (unsigned)(left >> 2);
        int xl = (x & 0xFF) + en1_rd(7, 0xC30Du + y4);
        int scr = (x >> 8) + en1_rd(7, 0xC310u + y4) + (xl >> 8);
        int oy = ((y & 0xFF) + en1_rd(7, 0xC313u + y4)) & 0xFF, yv, xv;
        en1_row_raw(8, &yv, &xv);
        orb_spawn(o, (scr & 0xFF) << 8 | (xl & 0xFF), oy, xv, -yv, 0);
    }
    if (tick == 11 || tick < 0) {
        for (int i = 0x0B; i >= 0; --i) {
            int xv = en1_rd(7, 0xF896u + (unsigned)i) << 8 | en1_rd(7, 0xF88Au + (unsigned)i);
            int yv = (int16_t)(en1_rd(7, 0xF8AEu + (unsigned)i) << 8 | en1_rd(7, 0xF8A2u + (unsigned)i));
            orb_spawn(o, x, y & 0xFF, xv, -yv, (en1_rd(7, 0xF8BAu + (unsigned)i) & 0x40) != 0);
        }
        if (tick == 11) mm6_music_mm1_sfx(0x12);
    }
}
static void orbs_tick(Obj *o, int tick) { b1w_orbs_at(o, px(o->x), px(o->y), tick); }
int b1w_orb_run(Obj *o)                              /* 1: o is a death orb (run) */
{
    if (o->phase != PH_ORB || R(O_INDEX + o->slot) != 0xFF) return 0;
    o->cls = 0; W(O_INBOX + o->slot, 0);
    o->x += o->vx; o->y += o->vy;
    int sx = px(o->x) - CAM_X, y = px(o->y);
    if (sx < 0 || sx > 255 || y < 4 || y >= 0xE8) o->fate = 2;
    else {
        en_anim_hold(o, A_ORB, o->timer >> 4);
        o->timer = k_anim_step(o->timer, A_ORB);
    }
    return 1;
}
static void won(Obj *o);
static void body(Obj *o)
{
    uint8_t *s = sr();
    W(O_INBOX + o->slot, 0);
    if (s[R_ST] == ST_START) {                        /* (the trigger's frame: MM1 spawns the next) */
        if (FC == s[R_T0]) { o->hidden = 1; o->cls = 0; return; }
        spawn_frame(o);
    } else if (s[R_ST] == ST_INTRO || s[R_ST] == ST_WAIT) intro_step(o);
    else if (s[R_ST] == ST_HOLD) {                    /* boss_defeated's 32-frame hold: his pose held */
        o->cls = 0;
        en_anim_hold(o, k_anim() + (o->aux >> 4), o->timer >> 4);
        if (++s[R_CNT] >= 32) { s[R_ST] = ST_ORBS; s[R_CNT] = 0; }
        return;
    } else if (s[R_ST] == ST_ORBS) {                  /* spawn_death_orbs: 12 ticks; then the rest of boss_defeated */
        o->cls = 0; o->hidden = 1;
        if (s[R_CNT] == 11) won(o);                   /* (first: the ring takes every free slot; MM1's item has slot $1F) */
        orbs_tick(o, s[R_CNT]);
        if (++s[R_CNT] >= 12) { s[R_ST] = ST_WON; o->fate = 2; }
        return;
    }
    o->hidden = 0;
    o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
    k_body_draw(o);
}
static void refight_rm(Obj *o)
{
    uint8_t *s = sr();
    int m = o->kd->type - 0x80;
    if (b1w_orb_run(o)) return;
    if (o->phase & K_PROJ) {                          /* his shots: frozen while the hold runs */
        if (s[R_ST] == ST_HOLD || s[R_ST] == ST_START) { W(O_INBOX + o->slot, 0); return; }
        AiFn f = rm_ai(m);
        if (f) f(o);
        return;
    }
    if (o->slot != 8) {                               /* to slot 8 (MM6's bar); runs again there now */
        if (s[R_ST] == ST_NONE) { s[R_ST] = ST_START; s[R_MODE] = (uint8_t)m; s[R_T0] = FC; }
        b1w_to_slot8(o->slot);
        return;
    }
    if (s[R_ST] < ST_FIGHT || s[R_ST] == ST_HOLD || s[R_ST] == ST_ORBS) {
        if (s[R_TICK] == FC && s[R_ST] != ST_START) return;   /* once a frame */
        s[R_TICK] = FC;
        b1w_lock_input(1);                           /* MM1: demo input during the intro, frozen in the hold */
        body(o);
        return;
    }
    if (s[R_ST] != ST_FIGHT) { o->hidden = 1; o->cls = 0; return; }
    AiFn f = rm_ai(m);
    if (!f) return;
    uint8_t keep44 = k_ram()[K_44];
    int first = o->phase == 0;
    f(o);
    if (first && m == 2) k_ram()[K_44] = keep44;      /* (MM1 keeps the toss's $44: the bomb may still fly) */
    if (o->fate == 4) {                               /* killed: boss_defeated */
        o->fate = 0; o->hp = -1;
        s[R_ST] = ST_HOLD; s[R_CNT] = 0; s[R_TICK] = FC;
        o->cls = 0;
        fprintf(stderr, "[b1w-refight] %u mode %d beaten\n", FN, m);
    }
}

/* ---- the trigger ------------------------------------------------------------------------------ */
static void won(Obj *o)                              /* the rest of boss_defeated (after the orb ticks) */
{
    int page = px(o->x) >> 8;
    mm6x1_refight_won(page);
    W(0x0642, 0);                                     /* (the bar goes with its slot) */
    if (stage1(o) == 9) en_spawn(o->stage, 0x43, page * 256 + 8, 0xB0, 1);
    fprintf(stderr, "[b1w-refight] %u page %d: record open%s\n", FN, page, stage1(o) == 9 ? ", warp item" : "");
}
static void trigger(Obj *o)
{
    uint8_t *s = sr();
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (o->phase == 1) {                              /* the fight's clock after the body is gone */
        if (s[R_ST] == ST_HOLD) b1w_lock_input(1);
        if (s[R_ST] == ST_ORBS) b1w_lock_input(1);
        if (s[R_ST] == ST_WON) o->phase = 2;
        return;
    }
    if (o->phase) return;                             /* done: stays so the room does not restart it */
    if (!en_player_placed() || s[R_WARP] == WARP_LAND) return;
    int st = stage1(o), x = px(o->x), page = x >> 8;
    if (st == 6) {                                    /* Wily 1: the Foot Holder pair */
        o->phase = 2;
        mm6_set1_foot_pair(o);                        /* [H1] MM1's facings / row $CC (mm6_set1.c) */
        return;
    }
    const M4Layout *L = mm6x1_layout(st);
    int m = L && page < L->pages ? mm6_en1x_refight_mode(st, (uint8_t)L->screen[page]) : -1;
    if (m < 0) { o->phase = 2; return; }
    o->phase = 1;
    int bx = st == 7 ? 0x40 : en1_rd(7, 0xED9Au + (unsigned)m), by = en1_rd(7, 0xEDA3u + (unsigned)m);
    s[R_ST] = ST_NONE; s[R_CNT] = 0;
    int k = en_spawn(o->stage, (uint8_t)(0x80 + m), page * 256 + bx, by, st == 7);
    if (k >= 0) { s[R_ST] = ST_START; s[R_MODE] = (uint8_t)m; s[R_T0] = FC; }
    b1w_lock_input(1);
    if (b1w_tracing() || en_trace()) fprintf(stderr, "[b1w-refight] %u trigger: mode %d on page %d (slot %d)\n", FN, m, page, k);
}

/* ---- warps ---------------------------------------------------------------------------------------- */
static void warp(Obj *o)
{
    uint8_t *s = sr();
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (o->kd->nanims && mm6_en1x_anim(o->kd->anim)) en_anim(o, mm6_en1x_anim(o->kd->anim)->id, o->timer, 1);
    else en_hold(o, 0);
    o->timer = (o->timer + 1) & 0xFF;
    if (o->y < (0xB0 << 8)) o->y += 0x200;          /* (the item: velocity row 8 then the floor line) */
    if (s[R_WARP] != WARP_NONE) return;
    if (!touched(o, 9, 16) || R(0xF0) != 0) return;   /* (MM1: taken at x $10, not $11) */
    o->fate = 2;
    s[R_WARP] = WARP_OUT; s[R_WPAGE] = (uint8_t)((px(o->x) >> 8) + 1); s[R_CNT] = 0;
    W(0x060D, 0); W(0x0624, 0); W(0x05DF, 0); W(0x05F6, 0); W(0x05B1, 0); W(0x05C8, 0);
    b1w_lock_input(0);                                /* (the orbs' lock may still park him: ended first) */
    W(0x0441, 0x38); W(0x0413, 0x92); W(0x042A, 0x3A);   /* MM6's teleport out (38:923A) */
    if (b1w_tracing()) fprintf(stderr, "[b1w-refight] %u warp to page %d\n", FN, s[R_WPAGE]);
}

/* mm6_boss1w_frame (frame end, Wily stages): the warp's beam-up and landing */
void b1w_refight_frame(int k)
{
    uint8_t *s = sr();
    if (!mm6x_is_wily1(k) || R(0x51) != 0) return;
    if (s[R_WARP] != WARP_NONE && s[R_CNT] < 0xFF) s[R_CNT]++;   /* frames since the item was taken */
    if (s[R_WARP] == WARP_OUT) {
        /* MM6's rise (2 px a frame to y < 8, then $F0 = 1, a stage clear): MM1 goes on after the beam anim, so
         * the rise ends at once (as mm6_wily4h.c) and the clear becomes S1's reload at the next arena */
        if (R(0xF0) == 1) { s[R_WARP] = WARP_LAND; mm6_wily1_warp(k, s[R_WPAGE]); return; }
        if (R(0x03A0) == 0x04 && (R(0x0624) & 0x80) && R(0x04CB) >= 8 && R(0x04CB) < 0xF0) W(0x04CB, 4);
        return;
    }
    if (s[R_WARP] == WARP_LAND && R(0xF0) == 2 && R(0x0684) != s[R_WPAGE]) {
        W(0x0684, s[R_WPAGE]); W(0x0685, 0); W(0x0686, 0);  /* (mm6x1_frame's checkpoint pass puts back this arena's page) */
    }
    if (s[R_WARP] == WARP_LAND && R(0xF0) == 0 && R(0x03A0) == 0x03) {
        /* scroll_right's $B0 arrival: x $10, y $B4, standing, facing right, no READY (H4's landing cut) */
        unsigned c = (unsigned)R(0x0413) << 8 | R(0x042A);
        if (R(0x0486) != 0x10) { W(0x0486, 0x10); W(0x9F, 0x10); }
        if (c == 0x8DFD) W(0x05B1, s[R_CNT] < WARP_APPEAR ? 2 : 1);   /* MM1: he shows WARP_APPEAR frames after */
        else if (c != 0x8DFD && c != 0x8DE2 && R(0x04CB) < 0xB4 - 9) W(0x04CB, 0xB4 - 9);
        else if (c != 0x8DFD && c != 0x8DE2) { s[R_WARP] = WARP_NONE; if (b1w_tracing()) fprintf(stderr, "[b1w-refight] %u landed\n", FN); }
    }
}

AiFn b1w_refight_ai(uint8_t type)
{
    if (!mm6x_is_wily1(mm6_crossover_current())) return NULL;
    if (type >= 0x80 && type < 0x86) return refight_rm;
    return type == 0x3B ? trigger : type == 0x43 ? warp : NULL;
}
