/* [W5a] Wily 1 / Wily 2 of Mega Man 5 (crossover 72 / 73): the registration with D5a's castle framework
 * (en5x_w5a_kind, mm6_enemies5x.h; b5w_w5a_ai / b5w_w5a_frame, mm6_boss5w.h) and the stage set pieces.
 * See mm6_boss5w_w5a.h for the file map. */
#include "mm6_boss5w_w5a.h"
#include "mm6_enemies5x.h"
#include "mm6_layer4.h"
#include "mm6_crossover.h"
#include "mm6_music.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <string.h>

static int add(En5xAnim *e, int n, int cap, int type, int sub)
{
    if (n < cap) { e[n].type = (uint8_t)type; e[n].sub = (uint8_t)sub; e[n].id = (uint8_t)sub; ++n; }
    return n;
}
/* the anims each kind shows (MM5 subs; anim banks by the type that owns them, fixed $E33B) */
int en5x_w5a_kind(int k, int type, En5xAnim *extra, int cap)
{
    int n = 0;
    if (k == W5A_W1) {
        switch (type) {
        case 0x4F:                                                /* head: eye opening / closing, robots, $AD's explosions */
            n = add(extra, n, cap, 0x4F, 0xC2); n = add(extra, n, cap, 0x4F, 0xC3);
            n = add(extra, n, cap, 0x7B, 0xBE); n = add(extra, n, cap, 0x2F, 0x42);
            return n;
        case 0x7A: return 0;                                      /* blocks: BG art */
        case 0x71: return b5w_code_sub(mm6_en5x_code_of(k, 0x71)) == 0xBF ? 0 : add(extra, n, cap, 0x71, 0xBF);
        case 0x0F: return add(extra, n, cap, 0x01, 0x42);         /* the ceiling (no sprite); a brick's explosion */
        default: return -1;
        }
    }
    if (k == W5A_W2) {
        switch (type) {
        case 0x7C:                                                /* core: eye, lifts, bombs, shots, armour, $AD's explosions */
            if (b5w_code_sub(mm6_en5x_code_of(k, 0x7C)) != 0xBA) n = add(extra, n, cap, 0x7C, 0xBA);
            n = add(extra, n, cap, 0x7D, 0xBD); n = add(extra, n, cap, 0x7E, 0xBB);
            n = add(extra, n, cap, 0x7F, 0xBC); n = add(extra, n, cap, 0xB1, 0x62);
            n = add(extra, n, cap, 0x2F, 0x42);
            return n;
        default: return -1;
        }
    }
    return -1;
}
AiFn b5w_w5a_ai(uint8_t type)
{
    AiFn f = w5a_pets_ai(type);
    if (!f) f = w5a_circ_ai(type);
    if (!f) f = w5a_set_ai(type);
    return f;
}
void b5w_w5a_frame(int k) { w5a_set_frame(k); }

/* ---- Wily 1's descending ceiling: type $0F (05:$A37C), MM5_ENDGAME_STAGES.md 2.5 ----
 * MM5: redraw screen $1C into the other nametable ($1E / $23; 17 frames here, as the bosses'), then every frame
 * x = camera + $80 (it never leaves); a pause ($0480) first if set; the first time: IRQ mode 1 at line $CF
 * ($78 / $79 = $2340: the floor's row 26 from line 208), $46 + 1 (the probes' shift), t = $30, up at 1.00;
 * each frame the virtual y ($0498) moves 1 px (EA86: 240-px screen, 0 <-> $EF), t - 1 -> 0: t = $30, dir ^= $0C,
 * turned up -> pause 30; $FA = that y ($FD = 2; 0 -> $FD = 0). So lines 0-207 show the stage pushed down by
 * s = 240 - y (0..48 px, 126-frame cycle: 48 down, 48 up, 30 still) with screen $1C's bottom rows above it,
 * and from line 208 the floor, unshifted.
 * Collision (F:$C705, stage $0C): a probe at y < $D0 looks up the stage at (y + $FA) mod 240 = y - s (above
 * the shifted stage: its bottom rows, solid); from $D0 on the floor (C7AA: raw; the player's floor too, as
 * measured in the MM5 recomp: he walks the room at y 196 throughout). A player inside the shifted stage dies
 * (MM5 state 7; measured at 18:104 the frame s reaches 48): here MM6's death as the Dust press's
 * (mm6_enemies4_dust.c), with MM5's head-probe x offsets at y - 5 ([G2]: see ceil_crush).
 * Stage RAM (k 72, zero on entry; Big Pets uses none): CE_* below. The object's own fields: phase 1 = set up. */
enum { CE_ON, CE_V, CE_T, CE_DIR, CE_PAUSE, CE_SLOT, CE_DRAW };
#define W1_CEIL_FIRST 17                                  /* room 10: MM5 screens $11-$15 = MM6 pages 17-21 */
#define W1_CEIL_LAST 21
static int ceil_shift(void)
{
    const uint8_t *r = en_stage_ram();
    return r[CE_ON] && r[CE_V] ? 240 - r[CE_V] : 0;
}
static void ceiling(Obj *o)
{
    uint8_t *r = en_stage_ram();
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (o->stage != W5A_W1) return;
    o->x = (int32_t)(CAM_X + 0x80) << 8; o->y = 0xD8 << 8;
    if (!o->phase) {                                          /* $A37C: the redraw of screen $1C */
        o->phase = 1; o->timer = 0;
        memset(r, 0, CE_DRAW + 1);
        r[CE_SLOT] = (uint8_t)(o->slot + 1);
    }
    if (r[CE_SLOT] != o->slot + 1) return;
    if (r[CE_DRAW] < 17) { ++r[CE_DRAW]; goto layer; }
    if (r[CE_PAUSE]) { --r[CE_PAUSE]; goto layer; }
    if (!r[CE_ON]) {                                          /* $A3AA */
        r[CE_ON] = 1; r[CE_T] = 0x30; r[CE_DIR] = 8;
        if (w5a_tracing()) fprintf(stderr, "[w1] frame %u ceiling on\n", (unsigned)cyc_ring_frame);
    }
    {
        int v = r[CE_V];                                      /* EA86 on $0498 */
        if (r[CE_DIR] & 8) { v -= 1; if (v < 0) v = 0xEF; }
        else { v += 1; if (v >= 0xF0) v = 0; }
        r[CE_V] = (uint8_t)v;
    }
    if (!--r[CE_T]) {
        r[CE_T] = 0x30;
        r[CE_DIR] ^= 0x0C;
        if (r[CE_DIR] & 8) r[CE_PAUSE] = 0x1E;
    }
layer:;
    Mm6x4Layer l;
    memset(&l, 0, sizeof l);
    l.top = r[CE_ON] && r[CE_V]; l.y = r[CE_ON] ? r[CE_V] : 0; l.screen = 0x1C;
    l.nsplit = 1;
    l.split[0] = (Mm6x4Split){.line = 0xD0, .layer = 0, .y = 0xD0, .cam = 1};
    mm6x4_layer(o->stage, &l);
}
static int ceil_probe(int x, int y)                       /* F:$C705 (one rule for stage 72: the ceiling) */
{
    (void)x;
    int s = ceil_shift();
    if (!s || y >= 0xD0) return y;
    y -= s;
    return y < 0 ? y + 240 : y;
}
/* [G2] The crush test. MM5 has no crush routine of its own: its probes (F:$C4A1 / $C6DB) look the player up in
 * the shifted stage, the head probe's snap (F:$EEDD) pushes him down, and once his y passes the screen's bottom
 * ($0390 != 0) the off-screen test (F:$DFC3 -> $E01F) kills him as a pit ($0468 = $2C, sound $1D). Here MM6's
 * physics stay, so the result is modelled: MM5's head probe points (1F:$C807[1] -> the $C837 record: a count,
 * the y offset, then x offsets accumulated; x - 7 and x + 7) at y - 5 (the frame MM5's push-out completes,
 * measured: s = 48 exactly). Measured in the MM5 recomp (player standing at y $C4, ceiling cycle as here):
 * crushed at 18:18 and 18:104 (both at s = 48), not at 18:26, 17:131, 17:107, 17:105; this rule gives the same
 * six answers (the old single centre probe missed 18:18). */
static void ceil_crush(void)
{
    if (!ceil_shift() || !mm6x4_layer_shown() || R(0x95) || (int8_t)R(O_HP + 0) < 0 || R(O_TYPE + 0) != 0x04) return;
    int x, y; en_player_pos(&x, &y);
    unsigned rec = b5w_rd(0x1F, 0xC807u + 1u);                /* the head probe's record */
    int n = b5w_rd(0x1F, 0xC837u + rec) + 1, dx = 0;
    if (n > 4) n = 4;
    for (int i = 0; i < n; ++i) {
        dx += (int8_t)b5w_rd(0x1F, 0xC839u + rec + (unsigned)i);
        int py = y - 5;
        if (en_solid(en_tile(W5A_W1, x + dx, ceil_probe(x + dx, py)))) {
            if (w5a_tracing()) fprintf(stderr, "[w1] frame %u crushed at %d:%d (s %d, probe x%+d)\n", (unsigned)cyc_ring_frame, x >> 8, x & 255, ceil_shift(), dx);
            W(O_HP + 0, 0x80);                                /* MM6 runs its death */
            return;
        }
    }
}
/* Wily 1's bricks (stage $0C nibble 3; converted as switch group 2, mm6_crossover.c [W5a]): MM5's buster
 * (1D:$AF66 -> F:$C4A1 attr $30 -> sound $2B, an explosion $01 sub $42 at the cell, 1D:$B020 metatile -> 0).
 * Here a player shot (slots 1-3, MM6 types $09-$0F) on a brick cell switches that one 16x16 cell (its own $0340 id,
 * [G2]: MM5's $0680 bit per cell, F:$D8A2 / $D8C7) and is used up. */
static void bricks(int k)
{
    for (int sl = 1; sl <= 3; ++sl) {
        uint8_t t = R(O_TYPE + sl);
        if (t < 0x09 || t > 0x0F) continue;
        int x = R(O_XPAGE + sl) << 8 | R(O_X + sl), y = mm6x4_layer_y(k, x, R(O_Y + sl));
        int c = y < 0 ? -1 : mm6_crossover_switch_at(k, x, y, 2);
        if (c < 0) continue;
        mm6_crossover_switch(k, c);
        W(O_TYPE + sl, 0); W(O_INDEX + sl, 0xFF);
        mm6_music_mm5_sfx(0x2B);
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)        /* the explosion: the ceiling's kind */
            if (R(O_TYPE + s) && en_slot_kind(s) == 0x0F && R(O_PHASE + s) == 1) {
                int e = en_spawn(k, 0x0F, (x & ~15) + 8, (y & ~15) + 8, 0);
                if (e >= 0) { W(O_PHASE + e, W5A_R_EXPL); W(O_TIMER + e, 0); }
                break;
            }
        if (w5a_tracing()) fprintf(stderr, "[w1] frame %u brick %d:%d,%d broken\n", (unsigned)cyc_ring_frame, x >> 8, x & 255, y);
    }
}
static void ceil_ai(Obj *o)
{
    if (w5a_ad_child(o)) return;                              /* a brick's explosion */
    ceiling(o);
}

AiFn w5a_set_ai(uint8_t type) { return type == 0x0F ? ceil_ai : NULL; }
void w5a_set_frame(int k)
{
    if (k != W5A_W1) return;
    int page = R(0x57);
    if (page < W1_CEIL_FIRST || page > W1_CEIL_LAST) en_stage_ram()[CE_ON] = 0;   /* (another room: MM5's loader) */
    mm6x4_layer_probe(W5A_W1, ceil_probe);
    ceil_crush();
    bricks(k);
}
