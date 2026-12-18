/* [D5b] Dark Man 4's stage (crossover 71, MM5 stage $0B): the crusher (type $49, 1D:$B876) and the boss room's
 * ledge records (1B:$8F7F). See mm6_boss5w_d5b.h. */
#include "mm6_boss5w_d5b.h"
#include "mm6_crossover5.h"
#include "mm6_wily5.h"
#include "mm6_layer4.h"
#include "mm6_music.h"
#include "cyc_ring.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* ================= the ledge (1B:$8F7F: 10 records of 6 bytes [?, PPU hi, PPU lo, metatile, y, x]) =========
 * State $13's 1B:$8919 writes record i's metatile at the cell (x, y) of the boss room (screen 3) and F:$D474
 * writes all ten again when the stage loads with $69 = 4. In MM6 the ten cells are switch cells of group
 * SW_DM4_LEDGE (mm6_crossover.c, built from the same records): switched = air, then the MM5 picture is drawn
 * over the blank: the records' metatiles are $65 (rows 9 / 11) and $82 (row 10), which is what the cell at
 * x16 5 of the same row of screen 3 holds (checked against the ROM 2026-12-17), so that cell's picture is used. */
enum { LEDGE_N = 10, S_DM4 = 11, SCR_ROOM = 3 };
static unsigned rec(int i, int b) { return 0x8F7Fu + 6u * (unsigned)i + (unsigned)b; }
static uint8_t rom1b(unsigned a)
{
    const uint8_t *m = mm6_crossover_mm5();
    return m ? m[0x1Bu * 0x2000u + (a & 0x1FFFu)] : 0;
}
int mm6x5_switch_kind(int s, int page, int x16, int y16)
{
    const M4Layout *L = mm6x5_layout(s);
    if (s != S_DM4 || !L || page < 0 || page >= L->pages || L->screen[page] != SCR_ROOM) return 0;
    for (int i = 0; i < LEDGE_N; ++i)
        if (rom1b(rec(i, 5)) >> 4 == x16 && rom1b(rec(i, 4)) >> 4 == y16) return SW_DM4_LEDGE;
    return 0;
}
static void ledge_cell(int i)
{
    int page = mm6_wily5_page_of(K_DM4, SCR_ROOM);
    if (page < 0) return;
    int x = page * 256 + rom1b(rec(i, 5)), y = rom1b(rec(i, 4));
    int c = mm6_crossover_switch_at(K_DM4, x, y, SW_DM4_LEDGE);
    if (c >= 0) mm6_crossover_switch(K_DM4, c);
    /* the picture: the row's cell at x16 5 (the same metatile as the record's in every record row) */
    uint8_t t[4], pal = 0;
    if (mm6x5_screen_cell(S_DM4, SCR_ROOM, 5, y >> 4, t, &pal) < 0) return;
    en_put_cell(x & ~15, y & ~15, t, pal & 3);
}
void d5b_dm4_ledge(int i)                                          /* i < 0: all ten (F:$D474) */
{
    if (i >= 0) { if (i < LEDGE_N) ledge_cell(i); return; }
    for (int j = LEDGE_N - 1; j >= 0; --j) ledge_cell(j);
}


/* ================= the crusher ($49, 1D:$B876) =================
 * MM5: the stage opens on screen 0 with its own vertical scroll (IRQ mode 2, $9B = $BF: lines 0-191 the world
 * scrolled by ($FB, $FA), from line 192 a fixed floor band = screen 4's rows 24-29 = screen 0's layout). Only
 * MM5's buster (1D:$AF66, 1D:$B0E1[$0B] != 0, $FA & $0F = 0, screen x in [$18, $F4)) breaks the yellow pillar
 * cells (collision $30): 1D:$B039 finds record j (3 bytes at 1D:$B9BE + 3 j = [y & $F0 | screen, x, target]),
 * sets bit j of $05DC-$05DF (F:$F2B2[j & 7]), writes metatile 1D:$BA1B[j]; sound $2B, an explosion. The $49:
 *   $B876 bits cleared; $B8BB (LB96E): while bit idx ($0468) is set, idx + 1 and the target = record idx's byte
 *     ($F0 part -> $0480 = the target $FA, $0F part -> $0498 = the target $FB; a target equal to $FA now is
 *     skipped). A new target: sub $04B0 = $40, yvel $0040, 45 frames of shake ($FC = t & 2; LB96E goes on),
 *     then each frame sub -= yvel lo, $FA -= yvel hi (borrow: - $10 more and $FB + 1: the world moves down),
 *     yvel + $A1 ($40, cap 7.00, F:$E9E1); at ($FB, $FA) past the target: exactly the target, back to $B8BB;
 *     after record $1C ($0468 = $1D): $B943 hands the stage over to screen 2 (room 2: its right exit leads to
 *     screen 3, Dark Man 4's room).
 *   The scroll s = 240 $FB - $FA (0..480): screen line Y < 192 shows world y Y - s (screen 0 = 0..239, screen 1
 *     = -240..-1, screen 2 = -480..-241). A world solid reaching the player crushes him (MM5 state 7).
 * MM6: the player stays on page 0 (screen 0, MM6 y = MM5 $0378); the layer (mm6_layer4) shows screen n0 (the one
 * at line 0) under the top's y and screen n0 - 1 from a split, and the stage's page 0 from line 192 (its rows
 * 24-29 = the floor band); the probe rule maps every terrain probe above line 192 to (page of screen n, local
 * y), broken cells air; the cell override draws them as 1D:$BA1B[j]. The crush: MM6's death when the world point
 * (x, y - 5) of the player is solid (as mm6_set5w.c's ceiling). The hand-off: mm6_wily5_warp to the page of
 * screen 2 (a teleport reload: MM6 cannot swap a page in under the player), then the stage's checkpoint is the
 * start again ($0684 = 0: MM5 restarts this stage at screen 0, the crusher).
 * [G1] The 45-frame shake's 2-px jolt ($FC = t & 2: the world band's x, not the floor band's) and the broken
 * pillar's explosion ($01 sub $42: MM6's small one, a C_FX child) are drawn.
 * State: en_stage_ram() (k 71) 0-3 = $05DC-$05DF, 4 = $FA, 5 = $FB, 6 = sub ($04B0), 7 = flags (1 active, 2
 * handed over); the $49 object: phase = step, aux = idx ($0468), vx = target ($0498 << 8 | $0480), vy = yvel
 * (8.8), timer = shake ($04C8).
 * QA: MM6_DM4_CRUSHER=done hands over at once (straight to screen 2); =all breaks every record at the start
 * (MM5's whole descent in one go, as with $05DC-$05DF poked) and turns the crush off (flag $80). */
enum { M_FA = 4, M_FB = 5, M_SUB = 6, M_FL = 7, FL_ON = 1, FL_WARP = 2, NREC = 0x1D };
enum { M_RAN = 12 };                                               /* [G1] 1: the $49 ran this frame (cleared at its end) */
enum { C_INIT = 0, C_WAIT, C_MOVE, C_HAND, C_DONE, C_FX = 0x80 };   /* [G1] C_FX: a pillar's explosion */
static uint8_t rom1d(unsigned a)
{
    const uint8_t *m = mm6_crossover_mm5();
    return m ? m[0x1Du * 0x2000u + (a & 0x1FFFu)] : 0;
}
static uint8_t fix(unsigned a)
{
    const uint8_t *m = mm6_crossover_mm5();
    return m ? m[0x3C000u + (a - 0xC000u)] : 0;
}
static unsigned rkey(int j) { return rom1d(0xB9BEu + 3u * (unsigned)j); }
static unsigned rx(int j) { return rom1d(0xB9BFu + 3u * (unsigned)j); }
static unsigned rtarget(int j) { return rom1d(0xB9C0u + 3u * (unsigned)j); }
static int broken(const uint8_t *m, int j) { return j >= 0 && j < 32 && (m[j >> 3] & fix(0xF2B2u + (unsigned)(j & 7))) != 0; }
static int active(void) { return mm6_crossover_current() == K_DM4 && (en_stage_ram()[M_FL] & FL_ON); }
static int scroll(const uint8_t *m) { return 240 * m[M_FB] - m[M_FA]; }
static int rec_at(int screen, int x16, int y16)                    /* the record of a cell, -1 none */
{
    for (int j = 0; j < NREC; ++j)
        if ((int)(rkey(j) & 0x0F) == screen && (int)(rkey(j) >> 4) == y16 && (int)(rx(j) >> 4) == x16) return j;
    return -1;
}
/* screen line y (< 192) -> world screen n (0-2) and its local y */
static int world(const uint8_t *m, int y, int *local)
{
    int yw = y - scroll(m), n = yw >= 0 ? 0 : (-yw + 239) / 240;
    *local = yw + 240 * n;
    return n;
}
static int probe(int x, int y)                                     /* mm6x4_layer_probe rule */
{
    if (!active() || y >= 192) return y;
    const uint8_t *m = en_stage_ram();
    int local, n = world(m, y, &local);
    int j = rec_at(n, (x & 255) >> 4, local >> 4);
    if (j >= 0 && broken(m, j)) return -1;
    int page = mm6_wily5_page_of(K_DM4, n), dp = page - (x >> 8);
    if (page < 0 || dp < 0) return y;
    return local | dp << 8;
}
static int cell(int screen, int x16, int y16, int mt)              /* mm6x4_layer_cells rule */
{
    if (mm6_crossover_current() != K_DM4) return mt;
    int j = rec_at(screen, x16, y16);
    return j >= 0 && broken(en_stage_ram(), j) ? rom1d(0xBA1Bu + (unsigned)j) : mt;
}
static int ver(void)
{
    const uint8_t *m = en_stage_ram();
    return mm6_crossover_current() == K_DM4 ? (int)(m[0] | m[1] << 8 | m[2] << 16 | (m[3] & 0x7F) << 24) : 0;
}
void d5b_crusher_register(void)
{
    mm6x4_layer_probe(K_DM4, probe);
    mm6x4_layer_cells(K_DM4, cell, ver);
}
static void picture(const uint8_t *m, int jolt)                    /* [G1] jolt: MM5's $FC (the shake's x) */
{
    int s = scroll(m), n0 = (s + 239) / 240, l0 = 240 * n0 - s, w = 240 - l0;
    Mm6x4Layer l;
    memset(&l, 0, sizeof l);
    l.top = 1; l.y = (uint8_t)l0; l.screen = (int16_t)n0;
    int k = 0;
    if (n0 >= 1) {
        l.head = (uint8_t)(n0 - 1); l.head_rows = (uint8_t)(l0 / 8);
        if (w < 190) { int line = w < 3 ? 3 : w; l.split[k++] = (Mm6x4Split){(uint8_t)line, 1, (uint8_t)(line - w), !jolt, (uint8_t)jolt}; }
    }
    l.split[k++] = (Mm6x4Split){192, 0, 192, 1, 0};                 /* (the floor band: its own x, no jolt) */
    if (jolt) { l.topx = 1; l.top_x = (uint8_t)jolt; }
    l.nsplit = (uint8_t)k;
    mm6x4_layer(K_DM4, &l);
}
static void advance(Obj *o, uint8_t *m)                            /* LB96E */
{
    while (o->aux < 32 && broken(m, o->aux)) {
        int j = o->aux++;
        unsigned t = rtarget(j);
        if ((t & 0xF0) == m[M_FA]) continue;
        o->vx = (int)((t & 0x0F) << 8 | (t & 0xF0));
    }
}
static void shots(Obj *o, uint8_t *m)                     /* 1D:$AF66 -> $B039 */
{
    if (m[M_FA] & 0x0F) return;
    for (int sl = 1; sl <= 3; ++sl) {
        uint8_t t = R(O_TYPE + sl);
        if (t < 0x09 || t > 0x0F) continue;
        int x = R(O_X + sl), y = R(O_Y + sl);
        if (R(O_XPAGE + sl) != R(0x57) || x - R(0x56) < 0x18 || x - R(0x56) >= 0xF4 || y >= 192) continue;
        int local, n = world(m, y, &local);
        int j = rec_at(n, x >> 4, local >> 4);
        if (j < 0 || broken(m, j)) continue;
        m[j >> 3] |= fix(0xF2B2u + (unsigned)(j & 7));
        W(O_TYPE + sl, 0); W(O_INDEX + sl, 0xFF);
        mm6_music_mm5_sfx(0x2B);
        /* [G1] MM5's explosion ($01 sub $42) at the shot: MM6's small one (a $49 child, fate 5) */
        int e = en_spawn(o->stage, o->kd->type, R(0x57) * 256 + x, y, 0);
        if (e >= 0) { W(O_PHASE + e, C_FX); en_set_speed(e, 0, 0); en_run_now(e); }
        D5B_TR("[crusher] frame %u record %d broken (screen %d, %d,%d)\n", (unsigned)cyc_ring_frame, j, n, x >> 4, local >> 4);
    }
}
static void crush(uint8_t *m)
{
    if ((m[M_FL] & 0x80) || R(0x95) || (int8_t)R(O_HP) <= 0 || R(O_TYPE) != 0x04 || !scroll(m)) return;
    int x, y; en_player_pos(&x, &y);
    int r = probe(x, (y & 0xFF) - 5);
    if (r < 0 || ((y & 0xFF) - 5) >= 192) return;
    if (en_solid(en_tile(K_DM4, ((x >> 8) + (r >> 8)) * 256 + (x & 255), r & 255))) {
        D5B_TR("[crusher] frame %u crushed (s %d)\n", (unsigned)cyc_ring_frame, scroll(m));
        W(O_HP, 0x80);
    }
}
void d5b_crusher(Obj *o)
{
    o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
    if (o->phase == C_FX) { o->hidden = 0; o->fate = 5; return; } /* [G1] */
    if (o->stage != K_DM4) return;
    int jolt = 0;
    en_stage_ram()[M_RAN] = 1;
    d5b_crusher_register();                                        /* (function pointers: configuration, not state) */
    uint8_t *m = en_stage_ram();
    if (o->phase != C_INIT && (m[M_FL] & FL_ON)) crush(m);         /* (the last frame's world: MM5's state 7 comes a frame after) */
    switch (o->phase) {
    case C_INIT: {                                                 /* $B876 */
        m[0] = m[1] = m[2] = m[3] = 0; m[M_FA] = m[M_FB] = m[M_SUB] = 0; m[M_FL] = FL_ON;
        o->aux = 0; o->vx = 0; o->vy = 0; o->timer = 0;
        o->phase = C_WAIT;
        const char *e = getenv("MM6_DM4_CRUSHER");
        if (e && !strcmp(e, "done")) { o->phase = C_HAND; break; }
        if (e && !strcmp(e, "all")) { for (int j = 0; j < NREC; ++j) m[j >> 3] |= fix(0xF2B2u + (unsigned)(j & 7)); m[M_FL] |= 0x80; }
        break;
    }
    case C_WAIT: {                                                 /* $B8BB */
        int old = o->vx & 0xFF;
        advance(o, m);
        shots(o, m);                                               /* (after: MM5's $49 in slot 8 runs before the shot) */
        if ((o->vx & 0xFF) == old) break;                          /* no new target */
        m[M_SUB] = 0x40; o->vy = 0x40; o->timer = 0x2D; o->phase = C_MOVE;
        D5B_TR("[crusher] frame %u target FA $%02X FB %d (idx %d)\n", (unsigned)cyc_ring_frame, o->vx & 0xFF, o->vx >> 8, o->aux);
    }   /* fall through: $B8E4 */
    case C_MOVE: {
        if (o->phase == C_MOVE && o->timer) { jolt = o->timer & 2; --o->timer; advance(o, m); shots(o, m); break; }   /* [G1] $B8E4: $FC = t & 2 */
        shots(o, m);
        int sub = m[M_SUB] - (o->vy & 0xFF), bor = sub < 0;
        m[M_SUB] = (uint8_t)sub;
        int fa = m[M_FA] - (o->vy >> 8) - bor;
        if (fa < 0) { fa -= 0x10; m[M_FB]++; }
        m[M_FA] = (uint8_t)fa;
        o->vy += 0x40; if (o->vy >= 0x700) o->vy = 0x700;          /* F:$E9E1 ($A1 = $40) */
        int tfa = o->vx & 0xFF, tfb = o->vx >> 8;
        if (m[M_FB] < tfb || (m[M_FB] == tfb && tfa < m[M_FA])) break;
        m[M_FA] = (uint8_t)tfa; m[M_FB] = (uint8_t)tfb;
        o->phase = o->aux == NREC ? C_HAND : C_WAIT;
        D5B_TR("[crusher] frame %u arrived: s %d\n", (unsigned)cyc_ring_frame, scroll(m));
        break;
    }
    case C_HAND: {                                                 /* $B943 */
        int p = mm6_wily5_page_of(K_DM4, 2);
        if (p < 0) break;
        m[M_FL] = FL_WARP;
        o->phase = C_DONE;
        D5B_TR("[crusher] frame %u hand-off: screen 2 (page %d)\n", (unsigned)cyc_ring_frame, p);
        mm6_wily5_warp(K_DM4, p);
        return;
    }
    default: return;
    }
    if (m[M_FL] & FL_ON) picture(m, jolt);
}
void d5b_crusher_frame(int k)
{
    d5b_crusher_register();
    uint8_t *m = en_stage_ram();
    /* [G1] MM5 never stops its objects for the READY; MM6 does (no object loop while the player teleports in):
     * a $49 that did not run this frame runs here */
    if (!m[M_RAN])
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
            if (R(O_TYPE + s) && en_slot_kind(s) == 0x49 && R(O_PHASE + s) <= C_HAND) { en_run_now(s); break; }
    m[M_RAN] = 0;
    if ((m[M_FL] & FL_WARP) && en_player_placed() && R(O_XPAGE) >= mm6_wily5_page_of(k, 2) && R(O_TYPE) == 0x04) {
        W(0x0684, 0); W(0x0685, 0); W(0x0686, 0);                  /* a death restarts at the crusher (MM5) */
        m[M_FL] = 0;
    }
}
