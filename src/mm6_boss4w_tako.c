/* [W4a] Mega Man 4's Tako Trash (Wily 2 = crossover 60, MM4 stage $0D, room = screen $15) on the MM4
 * fortress base (mm6_boss4w.h). Research: tools/crossover/mm4/MM4_ENDGAME_BOSSES.md 3.2; code bank $35
 * $A487-$A70E (tables read from the player's ROM at run time).
 *
 * The machine is the room's own background (screen $15), shown by a 3-step palette fade; the only sprite
 * of the boss is the core ($AB, a 1-sprite part at (172,78)). MM4, and here:
 *   WAIT    the room is entered and the player stands (player_death_freeze) -> input lock, boss music;
 *           the fade counter (ent_hp) starts the same frame.
 *   FADE    every 8th count BG palettes 1-3 = the rows $A6EB / $A6F7 / $A703 at 4 * step (3 steps), then:
 *           ent_hp = $50, entity_tick = 0, the bar on (empty), the core shown and hittable ($90), the two
 *           circuit platforms ($AF) shown and solid ($91).
 *   BAR     +1 every 8th tick to 28, then the player is let go and the attack count runs the same frame.
 *   ATTACK  every 80 f (a free slot): $E6 = $E4 + $E6 (carry 0), bit 0: 0 = the ram shot $AE (sub $9D) at
 *           ($94,$6C), 2.00 px/f left; 1 = the bomb $AD (sub $9C) at ($AC,$24), yvel 4.00 up, gravity,
 *           x speed |dx| / T (div16, 8.8; T = 58, or 40 while the player's y < $68), always to the left;
 *           probe $11 (its centre) on a solid tile -> the multi-explosion $3B sub $62 (no contact).
 * Circuit platforms $AF ($A5C0, from their spawn, invisible and intangible until the fade ends):
 *   every other entity_tick: down to the set's waypoint ($A70F y / $A717 x; set 4 when x >= $40), path 1
 *   ($A71F dy,dx pairs) to the next, up to the next, path 2 ($A759) back, again; the rider is carried.
 *   entity_tick is the stage's (en_stage_ram byte TK_TICK, +1 at each frame end, b4w_tako_frame; the
 *   core sets it to 0 at the fade's end as MM4 does).
 * Boxes $AC (two, sub 0: no sprite): the machine's touch (contact 8; MM6 hitbox by each one's MM4 shape);
 *   every weapon deflects except Drill Bomb (2), which destroys the box (MM4's quirk, kept).
 * Hits: the core is the boss slot (MM4 row $AB, 48-frame window), the BG whiteout of stage $0D (fixed
 * $DD5E[$0D] = 0: BG 1-3 and sprite palettes 2-3 white on the window's bit-1 frames). Death: MM4's $29
 * (b4w_boss_death: BG 1-3 black = the machine erased, every other object removed).
 *
 * RAM: core (slot 8 from the freeze): phase = state, timer = ent_hp, aux = (unused: the tick is the
 * stage's), vx = the fade cursor (0, 4, 8, 12), hp = the bar. Children of the $AB kind: phase R_BOMB /
 * R_RAM / R_BOOM (+ INIT), aux = anim clock, vx / vy = speeds. Platforms: phase = state | P_INIT,
 * timer = the waypoint cursor (ent_hp), aux = the path cursor (var5). en_stage_ram() on Wily 2:
 * byte 12 = entity_tick, 13 = the platforms are awake (bytes 12-13 only, while the room is live). */
#include "mm6_boss4w.h"
#include "mm6_boss2w.h"
#include "mm6_enemies4x.h"
#include "cyc_mod.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { CORE = 0xAB, BOX = 0xAC, BOMB = 0xAD, RAM = 0xAE, LIFT = 0xAF, BOOM = 0x3B, MM4_STAGE = 0x0D, ROOM_SCREEN = 0x15, B35 = 0x35 };
enum { S_WAIT, S_FADE, S_BAR, S_ATTACK };
enum { R_BOMB = 0x80, R_RAM = 0xA0, R_BOOM = 0xC0, R_MASK = 0xE0, C_INIT = 0x01 };
enum { P_DOWN, P_PATH1, P_UP, P_PATH2, P_MASK = 0x03, P_INIT = 0x80 };
enum { TK_TICK = 12, TK_AWAKE = 13 };
enum { A_CORE = 0x9B, A_BOMB = 0x9C, A_RAM = 0x9D, A_BOOM = 0x62, A_LIFT = 0x9A };

static uint8_t rd(unsigned a) { return b4w_rd(B35, a); }
static int tracing(void) { const char *e = getenv("MM6_W4A_TRACE"); return e && *e == '1'; }
static int loc_x(const Obj *o) { return px(o->x) & 0xFF; }
static int page_of(const Obj *o) { return px(o->x) >> 8; }
static uint8_t tick(void) { return en_stage_ram()[TK_TICK]; }
static uint8_t hb4(int shape)
{
    int w = b4w_rd(0x3F, 0xF9F4u + (unsigned)(shape & 0x3F)), h = b4w_rd(0x3F, 0xF9B4u + (unsigned)(shape & 0x3F));
    int hw = 2 * (w - 8), hh = 2 * (h - 12);
    return (uint8_t)en_hitbox(hw < 8 ? 8 : hw, hh < 8 ? 8 : hh);
}
static int player_grounded(void)                                 /* (as mm6_boss4w.c: no y / x motion, state <= 2) */
{
    return R(O_TYPE) && !(R(O_HP) & 0x80) && !R(0x05C8) && !R(0x05B1) && R(0x94) <= 2 && !R(0x95) && R(O_BANK) == 0x38;   /* (0x95: hurt knockback; bank $38: his own code, not the beam-in) */
}

/* ---- palettes ---- */
static void room_sprite_pal(int k, int white)
{
    const Mm2Stage *g = mm6_en4x_ready(k) ? mm6_en4x_stage(k) : NULL;
    for (unsigned r = 0; g && r < g->nrooms; ++r) {
        const Mm2Room *rm = mm6_en4x_room(k, r);
        if (rm->first > ROOM_SCREEN || rm->last < ROOM_SCREEN) continue;
        int ch = 0;
        for (int p = 0; p < 2; ++p)
            for (int i = 0; i < 3; ++i) {
                uint8_t c = white ? 0x20 : rm->pal[p][i];
                if (R(0x0379 + p * 4 + i) != c) { W(0x0379 + p * 4 + i, c); ch = 1; }
            }
        if (ch) W(0x46, 1);
        return;
    }
}
static void palettes(const Obj *o, int cursor)
{
    if (!cursor) return;                                            /* (the room's own until the first step) */
    uint8_t c9[9];
    static const uint16_t k_rows[3] = {0xA6EB, 0xA6F7, 0xA703};
    for (int r = 0; r < 3; ++r) for (int i = 0; i < 3; ++i) c9[3 * r + i] = rd(k_rows[r] + (unsigned)(cursor - 4 + 1 + i)) & 0x3F;
    int white = o->phase >= S_BAR && b4w_flash_white();
    if (white) memset(c9, 0x20, sizeof c9);
    b4w_bg_rows(o->stage, c9);
    if (o->phase >= S_BAR) room_sprite_pal(o->stage, white);
}

/* ---- children ---- */
static void child(Obj *o)
{
    int role = o->phase & R_MASK;
    W(O_INBOX + o->slot, 0);
    if (role == R_BOOM) {                                           /* $3B: no contact */
        o->cls = 0;
        int len = en_anim_len(o, A_BOOM);
        if (!len || o->aux >= len) { o->fate = 2; return; }
        en_anim(o, A_BOOM, o->aux++, 0);
        return;
    }
    if (role == R_RAM) {                                            /* $AE: 2.00 px/f left, no terrain */
        o->hitbox = hb4(0x1A); o->cls = (uint8_t)(0xD0 | b4w_contact(RAM));
        o->x -= 0x200;
        en_anim(o, A_RAM, o->aux++, 1);
        if (loc_x(o) < 4 || px(o->x) < page_of(o) * 256) o->fate = 2;
        return;
    }
    /* $AD bomb: entity_player_collide probe $11 (its centre), then move left */
    o->hitbox = hb4(0x0D); o->cls = (uint8_t)(0xD0 | b4w_contact(BOMB));
    static const int8_t k_x0[1] = {0};
    if (en_fall4(o, 0, 0, k_x0, 1) == 1) {
        if (tracing()) fprintf(stderr, "[w4a] %u tako bomb bursts at %d,%d\n", (unsigned)cyc_ring_frame, loc_x(o), px(o->y));
        o->phase = R_BOOM; o->aux = 0; o->vx = o->vy = 0;
        en_anim(o, A_BOOM, o->aux++, 0);
        o->cls = 0;
        return;
    }
    o->x -= o->vx;
    en_anim(o, A_BOMB, o->aux++, 1);
    if (loc_x(o) < 4) o->fate = 2;
}
static void attack(Obj *o)
{
    int coin = en_rng4_mix(0, 2, 2) & 1;                            /* $E6 = $E4 + $E6 (carry 0: find_free_slot_y found one) */
    if (tracing()) fprintf(stderr, "[w4a] %u tako %s\n", (unsigned)cyc_ring_frame, coin ? "bomb" : "ram");
    int base = page_of(o) * 256;
    if (!coin) {
        int s = en_spawn(o->stage, CORE, base + 0x94, 0x6C, 0);
        if (s < 0) return;
        W(O_PHASE + s, R_RAM);
        return;
    }
    int x, y; en_player_pos(&x, &y);
    int s = en_spawn(o->stage, CORE, base + 0xAC, 0x24, 0);
    if (s < 0) return;
    int d = abs(x - px(o->x)) & 0xFF, t = (y & 0xFF) < 0x68 ? 0x28 : 0x3A;
    int q = (d << 8) / t;                                           /* div16: |dx| / T as 8.8 */
    W(O_PHASE + s, R_BOMB);
    en_set_speed(s, q, -0x400);                                     /* yvel 4.00 up */
}

/* ---- the core ---- */
static void trace(const Obj *o)
{
    if (!tracing()) return;
    int x, y; en_player_pos(&x, &y);
    if (getenv("MM6_W4A_PL")) fprintf(stderr, "[w4a-pl] 94=%02X 5C8=%02X 5B1=%02X 5F6=%02X 5DF=%02X A2=%02X cont=%02X:%02X%02X\n", R(0x94), R(0x5C8), R(0x5B1), R(0x5F6), R(0x5DF), R(0xA2), R(O_BANK), R(O_CONT_HI), R(O_CONT_LO));
    fprintf(stderr, "[w4a] %u tako st%d hp%02X tick%02X fade%d bar%d p%d,%d E4 %02X%02X%02X%02X\n", (unsigned)cyc_ring_frame,
            o->phase, o->timer, tick(), (int)o->vx, o->hp, x & 0xFF, y, en_rng4(0), en_rng4(1), en_rng4(2), en_rng4(3));
}
static void core(Obj *o)
{
    uint8_t *m = en_stage_ram();
    o->hitbox = hb4(0);
    if (o->phase == S_WAIT) {
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        m[TK_AWAKE] = 0;
        trace(o);
        if (!b2w_locked(page_of(o)) || !player_grounded()) return;
        int s0 = o->slot;
        o->slot = b4w_to_slot8(s0);
        b4w_lock_input(1);
        b4w_boss_music(o->stage);
        o->phase = S_FADE; o->timer = 0; o->vx = 0;
        o->aux = (tick() - 1) & 0xFF;                               /* the fade count = ticks since, + 1 (whatever runs it this frame) */
    }
    if (o->phase == S_FADE) {                                       /* $A487 */
        b4w_lock_input(1);
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        int t = (tick() - o->aux) & 0xFF;
        if (t != o->timer && !((o->timer = t) & 7)) {
            o->vx += 4;
            if (o->vx >= 12) {
                o->timer = 0x50; m[TK_TICK] = 0;
                b4w_start_bar(o);
                o->phase = S_BAR;
                m[TK_AWAKE] = 1;
            }
        }
        palettes(o, (int)o->vx);
        trace(o);
        if (o->phase == S_FADE) return;
        return;                                                     /* (shown from the next frame) */
    }
    if (o->phase == S_BAR) {
        b4w_lock_input(1);
        if (b4w_fill_bar(o, tick())) { b4w_lock_input(0); o->phase = S_ATTACK; }
    }
    if (o->phase == S_ATTACK) {
        if (!--o->timer) { o->timer = 0x50; attack(o); }
    }
    palettes(o, (int)o->vx);
    o->hidden = 0;
    o->cls = (uint8_t)(0x10 | b4w_contact(CORE));
    en_anim(o, A_CORE, 0, 1);
    if (b4w_hits(o, CORE, B4W_TAKO, 1) == B4W_KILLED) {
        if (tracing()) fprintf(stderr, "[w4a] %u Tako Trash killed\n", (unsigned)cyc_ring_frame);
        m[TK_AWAKE] = 0;
        b4w_boss_death(o);
        return;
    }
    trace(o);
}

/* ---- boxes, platforms ---- */
static void box(Obj *o)
{
    if (!(o->phase & C_INIT)) { o->phase |= C_INIT; o->hp = 0; }     /* MM4 hp 0: one damaging hit removes it */
    int code = mm6_en4x_code(o->stage, R(O_INDEX + o->slot));
    o->hitbox = hb4(code >= 0 ? b4w_rd(0x38, 0x829Fu + (unsigned)code) : 0x2D);
    o->hidden = 1;
    o->cls = (uint8_t)(0x10 | b4w_contact(BOX));
    if (b4w_part_hits(o, BOX, -1, 1) == B4W_KILLED) o->fate = 5;   /* Drill Bomb: the generic explosion */
}
static int at_wp(const Obj *o, int i)
{
    return (px(o->y) & 0xFF) == rd(0xA70Fu + (unsigned)i) && loc_x(o) == rd(0xA717u + (unsigned)i);
}
static void lift(Obj *o)
{
    int32_t x0 = o->x, y0 = o->y;
    int awake = en_stage_ram()[TK_AWAKE] != 0;
    int on = awake && en_rider(o);
    W(O_INBOX + o->slot, 0);
    if (!(o->phase & P_INIT)) { o->phase = P_INIT | P_DOWN; o->timer = 0; o->aux = 0; }
    int st = o->phase & P_MASK, even = !(tick() & 1);
    if (st == P_DOWN) {                                             /* $A5C0 */
        if (loc_x(o) >= 0x40) o->timer = 4;
        if (even) {
            o->y += 0x100;
            if (at_wp(o, o->timer)) { ++o->timer; o->phase = P_INIT | P_PATH1; o->aux = 0; }
        }
    } else if (st == P_PATH1 || st == P_PATH2) {                    /* $A5FB / $A67B */
        if (even) {
            unsigned t = st == P_PATH1 ? 0xA71F : 0xA759, i = (unsigned)o->aux;
            o->aux = (o->aux + 2) & 0xFF;
            o->y += (int32_t)(int8_t)rd(t + i) << 8;
            o->x += (int32_t)(int8_t)rd(t + i + 1) << 8;
            if (loc_x(o) == rd(0xA717u + (unsigned)o->timer) && (px(o->y) & 0xFF) == rd(0xA70Fu + (unsigned)o->timer)) {
                if (st == P_PATH1) { ++o->timer; o->phase = P_INIT | P_UP; }
                else { o->timer &= 0xFC; o->phase = P_INIT | P_DOWN; }
                o->aux = 0;
            }
        }
    } else if (even) {                                              /* $A64C */
        o->y -= 0x100;
        if (at_wp(o, o->timer)) { ++o->timer; o->phase = P_INIT | P_PATH2; o->aux = 0; }
    }
    o->hitbox = hb4(0x2B);
    if (!awake) { o->hidden = 1; o->cls = 0; return; }
    o->hidden = 0; o->cls = 0x50;
    en_anim(o, A_LIFT, R(0xF3), 1);
    en_carry(o, on, x0, y0);
}

static void ai(Obj *o)
{
    if (b4w_dying(o)) return;
    int t = o->kd->type;
    if (t == BOX) { box(o); return; }
    if (t == LIFT) { lift(o); return; }
    if (o->slot == 8 || R(O_INDEX + o->slot) != 0xFF) { core(o); return; }
    child(o);
}
AiFn b4w_tako_ai(uint8_t type) { return type == CORE || type == BOX || type == LIFT ? ai : NULL; }
void b4w_tako_frame(int k)
{
    if (!mm6x_is_wily4(k)) return;
    uint8_t *m = en_stage_ram();
    m[TK_TICK] = (uint8_t)(m[TK_TICK] + 1);                         /* MM4's entity_tick (after the objects) */
}
int b4w_tako_anims(int type, uint8_t *types, uint8_t *subs, int cap)
{
    static const uint8_t k[][2] = {{BOMB, A_BOMB}, {RAM, A_RAM}, {BOOM, A_BOOM}};
    if (type != CORE || cap < 3) return 0;
    for (int i = 0; i < 3; ++i) { types[i] = k[i][0]; subs[i] = k[i][1]; }
    return 3;
}
