/* Mega Man 2's Wily 1 boss room: the $64 controller, the $63 blocks and the Mecha Dragon
 * (boss_id 8). MM2: tools/crossover/mm2/MM2_WILY.md 2.1 / 3.1; controller 0E:6848
 * (wily4_timer_check), block 0E boss_body_ai, dragon 0B dragon_ai (phases at 0B:2281).
 *
 * The room is MM6 page $12 (MM2 screen $2A). The controller spawns from the list (x $FF) when
 * the camera reaches the page, locks the camera, blacks the BG palette, makes the four placed
 * blocks and seven more (every $40 frames) drift left at 1 px/f (a rider moves with them, MM2's
 * matching conveyor), then four from wily4_timer_table / wily4_y_pos_table (0E:$B971 / $B976),
 * then stops every block and starts the boss music.
 *
 * The dragon is BG art in MM2 (bank 9 $B800 CHR into BG tiles $80-$FF; 15 nametable runs from
 * dragon_column_addr/length (0B:$8ED9 / $8EE8 / $8EF7, tile ids counting up from $80);
 * attributes dragon_attr_data 0B:$8F06; palette dragon_palette_data 0B:$8F7A), moved by MM2's
 * camera offset. Here the art is drawn 10 rows lower into the split layer's canvas
 * (mm6_boss2w.c) and the layer's scroll follows the boss: y = 80 - (y - $6B), x = $70 - x.
 * The boss slot (slot 8, kind $88: MM2's boss sprite $70) is the hit box; parts $65 / $66 are
 * 28-damage shields that move with it, $67 the rising appear effect, $68 the breath.
 * Timing checked frame by frame against MM2's own run (MM6_B2W_TRACE=1 prints the dragon and its
 * breaths): P1 113 frames, P2 16, P3 until the controller (lock + 609), the bar, then P5/P6 with
 * MM2's own aim (divide_16bit and its negation quirk). P5 breathes whenever the player's y is
 * within 4 px (his y after this frame's move: MM2 moves him first, b2w_player_y_now), as many
 * as MM2 has free slots (the breath pool below): at the left limit ($58) P5 and P6 alternate
 * every frame, so MM2 sends a stream of fire while the player stays in line, slowed by MM2's
 * own lag (below). No input lock while the bar fills (MM2 has none for the dragon). The bar
 * fills on MM6's frame counter as MM2's does on its own (+1 when it is a multiple of 4): MM2's
 * P4 lasts 109-112 of its frames by that phase (110-113 frames with its lag, in four runs of
 * MM2 entering the room 0-3 frames apart). */
#include "mm6_boss2w.h"
#include "mm6_music.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PAGE = 0x12, ART_ROW = 10 };
/* en_stage_ram() bytes (Wily 1) */
enum { SR_FIGHT, SR_BG, SR_MOVE, SR_FALL, SR_FALLRND, SR_CTRL_DONE, SR_APPEAR, SR_DX, SR_DY, SR_RAN };
enum { BLOCK = 0x63, CTRL = 0x64, PART_A = 0x65, PART_B = 0x66, APPEAR = 0x67, BREATH = 0x68 };
static uint8_t *sr(void) { return en_stage_ram(); }
static int s_ran;                      /* the dragon's AI ran this frame (not state: frame-local) */
static void pool_clear(void);
static void lag_end(void);

static int sx(const Obj *o) { return px(o->x) - b2w_cam_x(); }
static void put_sx(Obj *o, int x) { o->x = (int32_t)(b2w_cam_x() + x) << 8; }

/* ---- $64 controller ---- */
enum { C_WAIT, C_SPAWN7, C_SPAWN4, C_DONE };
static void spawn_block(const Obj *o, int y)
{
    int s = en_spawn(o->stage, BLOCK, b2w_cam_x() + 0xFF, y, 0);
    (void)s;
}
static void ai_ctrl(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    put_sx(o, 0xF0);                                          /* (its x is the spawn point: screen $FF) */
    if (o->phase == C_WAIT) {
        if (!b2w_locked(PAGE)) return;
        memset(sr(), 0, EN_STAGE_RAM);
        pool_clear();
        sr()[SR_FIGHT] = 1; sr()[SR_MOVE] = 1;
        for (int i = 0; i < 16; ++i) W(0x0360 + i, 0x0F);    /* black BG palette */
        W(0x46, 1);
        int s = en_spawn(o->stage, B2W_DRAGON, b2w_cam_x() + 0x70, 0x6B, 0);
        if (s >= 0 && b2w_to_slot8(s) == 8 && o->slot == 8) o->slot = s;   /* (we were in slot 8) */
        o->timer = 0x18; o->aux = 7; o->phase = C_SPAWN7;
        return;
    }
    if (sr()[SR_FIGHT] != 1) return;
    W(0x71, 0);                                               /* camera locked */
    if (o->phase == C_SPAWN7) {
        if (--o->timer > 0) return;
        o->timer = 0x40;
        spawn_block(o, 0x98);
        if (--o->aux == 0) o->phase = C_SPAWN4;
    } else if (o->phase == C_SPAWN4) {
        if (--o->timer > 0) return;
        int i = o->aux;
        uint8_t t = b2w_rd(14, 0xB971u + (unsigned)i);       /* wily4_timer_table */
        o->timer = t;
        if (t >= 0x80) {
            sr()[SR_MOVE] = 0; sr()[SR_CTRL_DONE] = 1;
            SOUND(0x0C);                                      /* boss music (MM2 $0B) */
            o->phase = C_DONE;
            return;
        }
        spawn_block(o, b2w_rd(14, 0xB976u + (unsigned)i));   /* wily4_y_pos_table */
        o->aux = i + 1;
    }
}

/* ---- $63 block (Wily 1): 32 px wide, top at y - 8 ---- */
enum { B_STILL, B_FALL };
static void ai_block(Obj *o)
{
    if (o->stage != MM6X_WILY2_FIRST) { b2w_guts_deck(o); return; }   /* Wily 3's deck */
    int32_t x0 = o->x, y0 = o->y;
    int ride = en_rider(o);
    en_hold(o, 0);
    if (o->phase == B_STILL) {
        if (sr()[SR_MOVE]) o->x -= 0x100;
        if (sr()[SR_FALL] && sx(o) < sr()[SR_FALL]) {         /* the dragon makes it fall */
            o->phase = B_FALL;
            o->vx = sr()[SR_FALLRND] ? (b2w_rng() & 3) << 8 : (sr()[SR_MOVE] ? -0x100 : 0);
            o->vy = 0;
        }
    } else {
        en_gravity(o);
        en_move_free(o);
    }
    o->hitbox = (uint8_t)en_hitbox(32, 16);
    en_oneway(o);
    en_carry(o, ride, x0, y0);
}

/* ---- the dragon (slot 8) ---- */
enum { P_DRAW = 0, P_APPEAR, P_BOB, P_FILL, P_ADVANCE, P_RETREAT, P_DEATH, P_OVER };
static void draw_canvas(void)
{
    b2w_canvas_clear(0xE5);                                   /* (a blank tile of bank 9's $B800 set) */
    unsigned tile = 0x80;
    for (unsigned i = 0; i < 15; ++i) {
        unsigned a = b2w_rd(11, 0x8ED9u + i) << 8 | b2w_rd(11, 0x8EE8u + i), n = b2w_rd(11, 0x8EF7u + i);
        int row = (int)((a - 0x2000u) / 32), col = (int)((a - 0x2000u) % 32);
        for (unsigned j = 0; j < n; ++j) b2w_canvas_put(col + (int)j, row + ART_ROW, (uint8_t)tile++);
    }
    for (unsigned i = 0; i < 16; ++i) {                       /* dragon_phase2_check: 4 bytes at $23D0 + 8 r (r 0-3) */
        uint8_t v = b2w_rd(11, 0x8F06u + i);
        int ar = 2 + (int)i / 4, ac = (int)i % 4;
        for (int q = 0; q < 4; ++q)
            b2w_canvas_pal(ac * 2 + (q & 1), ar * 2 + (q >> 1) + ART_ROW / 2, v >> (2 * q) & 3);
    }
}
static void upload_chr(void)
{
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    if (!chr || len < 0x1000) return;
    for (unsigned i = 0; i < 0x800; ++i) {
        uint8_t b = b2w_rd(9, 0xB800u + i);
        if (chr[0x800 + i] != b) cyc_mod_chr_poke((uint16_t)(0x800 + i), b);
    }
}
void b2w_dragon_frame(int k)
{
    lag_end();
    if (!s_ran) return;
    s_ran = 0;
    if (!sr()[SR_BG]) return;
    upload_chr();
    draw_canvas();
    b2w_canvas_upload(1);
    (void)k;
}
static void move(Obj *o)
{
    if (b2w_player_y_now() >= 0xB0) o->vy = 0;                                 /* the player falling: no y move */
    en_move_free(o);
}
/* MM2 y velocity + = up; here + = down */
static void bob(Obj *o)
{
    int y = px(o->y);
    if (!(o->aux & 1)) { if (y < 0x53) o->aux |= 1; else o->vy = -0x80; }
    if (o->aux & 1) { if (y >= 0x73) { o->aux &= ~1; o->vy = -0x80; } else o->vy = 0x80; }
}
/* bank0F divide_16bit, its bug included ([n:0] / d -> 8.8; the remainder's low byte is never
 * written back: stx $09 instead of $0B) */
static int div16(int n, int d)
{
    uint8_t a = 0, b = (uint8_t)n, t10 = 0, t11 = 0;
    if (!n && !d) return 0;
    for (int i = 0; i < 16; ++i) {
        int c = t10 >> 7; t10 = (uint8_t)(t10 << 1);
        int c2 = a >> 7; a = (uint8_t)(a << 1 | c);
        c = b >> 7; b = (uint8_t)(b << 1 | c2);
        t11 = (uint8_t)(t11 << 1 | c);
        int lo = b - (d & 0xFF), borrow = lo < 0;
        int hi = t11 - (d >> 8) - borrow;
        if (hi >= 0) { t11 = (uint8_t)hi; t10 |= 1; }
    }
    return a << 8 | t10;
}
/* calc_velocity_toward_player (0B:$A38C) on 8-bit screen coordinates: the longer axis gets
 * `speed`, the other speed * short / long through divide_16bit (ties: y); + = right / down.
 * Checked against MM2's own run (dragon P5/P6 and breath velocities). */
static void mm2_vel(int fx, int fy, int tx, int ty, int speed, int *vx, int *vy)
{
    int right = (tx & 0xFF) >= (fx & 0xFF), down = (ty & 0xFF) >= (fy & 0xFF);
    int ax = (right ? tx - fx : fx - tx) & 0xFF, ay = (down ? ty - fy : fy - ty) & 0xFF, h, v;
    if (ay < ax) { h = speed; v = div16(ay, div16(ax, speed)); }
    else { v = speed; h = div16(ax, div16(ay, speed)); }
    *vx = right ? h : -h;
    *vy = down ? v - 1 : -v;                    /* (its negation adds the carry: 1/256 px/f less downward) */
}
/* dragon_set_target_velocity: toward (tx, the player's y) at $00.C4; MM2 then forces the x
 * direction (dragon_saved_flags: P5 $C3 right, P6 $83 left) */
static void target(Obj *o, int tx, int right)
{
    int y = b2w_player_y_now(), vx, vy;
    mm2_vel(sx(o), px(o->y), tx, y, 0xC4, &vx, &vy);
    o->vx = right ? abs(vx) : -abs(vx); o->vy = vy;
}
/* P5/P6: y velocity reversed outside y $20-$A0 (MM2: down = negative) */
static void bounds(Obj *o)
{
    int y = px(o->y);
    if ((o->vy > 0 && y >= 0xA0) || (o->vy <= 0 && y < 0x20)) o->vy = -o->vy;
}
static int s_trace = -1;                /* MM6_B2W_TRACE=1: the dragon and its breaths each frame */
static int trace(void) { if (s_trace < 0) { const char *e = getenv("MM6_B2W_TRACE"); s_trace = e && *e == '1'; } return s_trace; }
/* ---- the breaths: a pool outside MM6's object slots ----------------------------------------
 * MM2 puts each breath ($68) in one of its 16 enemy slots (find_empty_entity_slot: the highest
 * free one), as many as are free: with the room's blocks, controller and parts that is 10 in
 * MM2's own run, where MM6's 14 slots (one the dragon's) leave 7. So the breaths live here (state
 * record mm6.boss2w.dragon), at most 16 less the room's other MM2 entities (the MM6 objects of
 * types $63-$67), moved as MM2's apply_entity_physics moves them (y first, then x by the facing;
 * gone at y >= $F0, x >= $F8 right / < 8 left; screen coordinates, the camera is locked) and drawn
 * at 3F:E27A (E283: the OAM full) after MM6's objects with MM2's sprite def (bank $0F $F980 / $FA80 + $68), frames and
 * offsets (bank $0A $8100 / $8300, $8400 / $8500, x flip $8600), animated only when drawn
 * (render_weapon_normal), slots ascending on even and descending on odd (emulated) MM2 frames.
 * Contact: MM2 tests the player against each breath before moving it (check_player_collision,
 * x 18 / y 16 by bank $0F $D981 + $68); one MM6 object of type $68 (the proxy, hidden, contact
 * only) is put each frame where the nearest breath was, and MM6's own contact test does the rest.
 *
 * MM2's lag. With the stream going MM2 overruns its frame (its frame counter, which only the
 * finished frame's NMI counts, stands still, the pad is not read and nothing moves for a frame).
 * Which logic frames overrun is modelled from its cycle counts (overran(), below); after each
 * one nothing runs for a frame (on_lag: MM6's object loop skipped). While the
 * stream builds that is one breath every 3 frames (P5 / P6 / stand), as in MM2. */
enum { NBR = 16, BR_VER = 4 };
enum { L_ON = 0x80, L_P5 = 1, L_FREE = 2, L_NEAR = 4, L_AFTER5 = 8, L_ANY = 0x10 };   /* Pool.lfl */
typedef struct {
    uint8_t ver, on, fc, lag, hit, hx, hy, bars;   /* fc: MM2's frame counter; bars: the HUD bars' OAM bytes, last even $F3 */
    uint8_t after, rsv[3];              /* after: the last frame was a lag frame */
    uint8_t lfl, lfc, alt;              /* the last logic frame (L_*), its fc; the music's coin */
    uint8_t fl[NBR];                    /* bit 7 live, bit 6 facing right */
    uint8_t aid[NBR], afr[NBR];         /* MM2 anim id / frame */
    uint16_t x[NBR], y[NBR];            /* screen 8.8 */
    int16_t vx[NBR], vy[NBR];           /* 1/256 px per frame, + = right / down */
} Pool;
static Pool s_br;
static void pool_clear(void) { memset(&s_br, 0, sizeof s_br); s_br.ver = BR_VER; }
static int pool_count(void) { int n = 0; for (int i = 0; i < NBR; ++i) n += s_br.fl[i] >> 7; return n; }
static int others(int stage)
{
    int n = 0;
    for (uint8_t t = BLOCK; t <= APPEAR; ++t) n += en_count(stage, t);
    return n;
}
/* dragon_fire_breath: $68 from (x, y + 16), at the player at $02.00 (spawn_entity_from_boss:
 * none when MM2's slots are full; the sound and the open mouth come first) */
static void breath(Obj *o)
{
    mm6_music_mm2(0x2C);
    o->timer = 26;                                            /* boss_anim_id 1: mouth open */
    int bx = sx(o), by = px(o->y) + 0x10, s = -1;
    for (int i = NBR - 1; i >= 0 && s < 0; --i) if (!(s_br.fl[i] & 0x80)) s = i;
    if (s < 0 || pool_count() + others(o->stage) >= NBR) return;
    int x, y; en_player_pos(&x, &y);
    int vx, vy;
    mm2_vel(bx, by, x - b2w_cam_x(), b2w_player_y_now(), 0x200, &vx, &vy);
    s_br.on = 1;
    s_br.fl[s] = (uint8_t)(0x80 | (vx > 0 ? 0x40 : 0));
    s_br.aid[s] = s_br.afr[s] = 0;
    s_br.x[s] = (uint16_t)((bx & 0xFF) << 8); s_br.y[s] = (uint16_t)((by & 0xFF) << 8);
    s_br.vx[s] = (int16_t)vx; s_br.vy[s] = (int16_t)vy;
    if (trace()) fprintf(stderr, "[dragon] breath %X at %02X,%02X v %d,%d (player y %02X, %02X before his move)\n", s, bx, by, vx, vy,
                         b2w_player_y_now() & 0xFF, y & 0xFF);
}
/* MM2's entity pass for the breaths (after the boss AI, slots ascending): contact, then move */
static void pool_move(void)
{
    int x, y; en_player_pos(&x, &y);
    int psx = (x - b2w_cam_x()) & 0xFF, best = -1, bd = 0;
    y = b2w_player_y_now();
    s_br.hit = 0;
    for (int i = 0; i < NBR; ++i) {
        if (!(s_br.fl[i] & 0x80)) continue;
        int ex = s_br.x[i] >> 8, ey = s_br.y[i] >> 8;
        int dx = abs(psx - ex), dy = abs((y & 0xFF) - ey), d = dx * 16 > dy * 18 ? dx * 16 : dy * 18;
        if (best < 0 || d < bd) { best = i; bd = d; s_br.hx = (uint8_t)ex; s_br.hy = (uint8_t)ey; }
        int32_t nx = s_br.x[i] + s_br.vx[i], ny = s_br.y[i] + s_br.vy[i];
        int gone = (ny >> 8) >= 0xF0 || ny < 0 || (s_br.vx[i] > 0 ? (nx >> 8) >= 0xF8 : (nx < 0 || (nx >> 8) < 8));
        if (gone) { s_br.fl[i] = 0; continue; }
        s_br.x[i] = (uint16_t)nx; s_br.y[i] = (uint16_t)ny;
    }
    s_br.hit = best >= 0;
    if (trace() && pool_count()) {
        fprintf(stderr, "[dragon] breaths");
        for (int i = 0; i < NBR; ++i) if (s_br.fl[i] & 0x80) fprintf(stderr, " %X:%02X.%02X,%02X.%02X", i, s_br.x[i] >> 8, s_br.x[i] & 0xFF, s_br.y[i] >> 8, s_br.y[i] & 0xFF);
        fprintf(stderr, "\n");
    }
}
/* MM2's lag at the stream. Its frame is 29781 cycles; the logic starts after the NMI (3.6k-6k
 * cycles, most of it the sound driver: the music's notes and the queued effects make it vary)
 * and in a P5 frame (dragon_check_fire_range, the breath, two divide_16bit for the P6 target)
 * takes 25.6k-28.4k, in a P6 frame 23.5k-24.4k (measured in its run, frames 5585-5860). So:
 * - a P5 frame with a breath out overruns, unless all MM2's slots are full (~2k less than with
 *   a free one) on the cheaper of its two fc phases (fc 0 mod 4: ~550 less; 2 mod 4 overruns 22
 *   of 23) and no breath is yet within 13 px of the player (~40 more per breath near him): 14
 *   of 28 such frames made it, the later ones of each stream overran;
 * - a P6 frame overruns only after a P5 frame that made it (the NMI then is the long one,
 *   5.8k-5.95k: it ends 29595-29933 against 29781; after a lag the NMI is short and it never
 *   does). Whether it does is the sound driver's (1.43k of the NMI is fixed, the rest is the
 *   driver's tick: 4.3k-4.65k there, by the music's notes): its run overran in 6 of 7 of these in
 *   the first stream and 1 of 8 in the second. Here every other one overruns.
 * MM2's own refill (the 11th breath) lands +195..+198 frames after the first breath in four runs
 * entering 0-3 frames apart, the 21st +312..+315, the 31st +431/432: this gives +194, +313, +431. */
static int breath_near(void)
{
    int x, y; en_player_pos(&x, &y);
    int psx = (x - b2w_cam_x()) & 0xFF;
    for (int i = 0; i < NBR; ++i) if ((s_br.fl[i] & 0x80) && abs((s_br.x[i] >> 8) - psx) < 0x0D) return 1;
    return 0;
}
static int overran(void)
{
    int f = s_br.lfl;
    if (!(f & L_ON) || !(f & L_ANY)) return 0;
    if (f & L_P5) return (f & L_FREE) || (s_br.lfc & 3) != 0 || (f & L_NEAR);
    if (!(f & L_AFTER5) || (f & L_FREE)) return 0;
    return s_br.alt ^= 1;                                     /* (the music: every other one) */
}
/* the proxy: MM6's contact test against the breath nearest the player (contact only, 6) */
static void ai_breath(Obj *o)
{
    if (sr()[SR_FIGHT] != 1) { o->fate = 2; return; }
    o->hidden = 1; o->vx = o->vy = 0;
    en_hold(o, 0);
    if (!s_br.hit || s_br.lag) { o->cls = 0; return; }
    o->cls = (uint8_t)(0xD0 | 6);
    o->x = (int32_t)(b2w_cam_x() + s_br.hx) << 8; o->y = (int32_t)s_br.hy << 8;
}
/* one breath's sprites at OAM offset `end` (dry: count only); 1 = drawn */
static int draw_one(int i, int *end, int limit, int dry, unsigned p)
{
    unsigned last = b2w_rd(15, p), dur = b2w_rd(15, p + 1), id = s_br.aid[i], now = id;
    if (!dry && !s_br.lag) {                                  /* render_weapon_normal (a lag frame draws nothing new) */
        if (++s_br.afr[i] > dur) { s_br.afr[i] = 0; if (++id > last) id = 0; }
        s_br.aid[i] = (uint8_t)id;
    }
    unsigned f = now <= last ? b2w_rd(15, p + 2 + now) : 0;
    if (!f) return 0;
    unsigned q = b2w_rd(10, 0x8100u + f) | b2w_rd(10, 0x8300u + f) << 8, n = b2w_rd(10, q), oid = b2w_rd(10, q + 1);
    unsigned op = b2w_rd(10, 0x8400u + oid) | b2w_rd(10, 0x8500u + oid) << 8;
    int flip = s_br.fl[i] & 0x40, bx = s_br.x[i] >> 8, by = s_br.y[i] >> 8;
    for (unsigned j = 0; j < n && *end < limit; ++j) {
        unsigned xo = b2w_rd(10, op + 3 + 2 * j);
        if (flip) xo = b2w_rd(10, 0x8600u + xo);               /* spr_flip_x_tbl */
        int sxp = bx + (int8_t)xo;
        if (sxp < 0 || sxp > 0xFF) continue;                  /* (MM2: off screen, the entry is reused) */
        if (!dry) {
            uint16_t a = (uint16_t)(0x0200 + *end);
            W(a, (uint8_t)(by + b2w_rd(10, op + 2 + 2 * j)));
            W(a + 1, b2w_rd(10, q + 2 + 2 * j));
            W(a + 2, (uint8_t)((b2w_rd(10, q + 3 + 2 * j) ^ flip) & 0xC3));
            W(a + 3, (uint8_t)sxp);
        }
        *end += 4;
    }
    return 1;
}
/* After MM6's objects (3F:E27A). MM2 draws on alternate frames the player, the boss sprite and
 * then the entities (most of the stream: 46 of its 64 sprites in its run), and on the others the
 * bars, the parts and blocks first and a few breaths. MM6's order alternates on $F3 the same way:
 * even $F3 is bars, player, boss sprite, ...: there the breaths take the room after the first 16
 * object sprites (MM6's later objects lose theirs, as MM2's parts and blocks do); odd $F3 (the
 * bars come after this hook) they get what is left less the bars' room. */
static int on_sprites(uint16_t addr)
{
    int full = addr == 0xE283;                                /* MM6's objects filled the OAM (E283 then INCs $8C) */
    if (cyc_mod_isolated() || R(0x51) != 0 || mm6_crossover_current() != MM6X_WILY2_FIRST) return 0;
    if (!s_br.on || sr()[SR_FIGHT] != 1 || !pool_count()) return 0;
    unsigned p = b2w_rd(15, 0xF980u + BREATH) | b2w_rd(15, 0xFA80u + BREATH) << 8;
    if (p < 0xC000) return 0;
    int n0 = full ? 256 : R(0x8C), hud = R(0x06F1) & 0xFC, odd = R(0xF3) & 1, end = n0, limit = 256;
    if (n0 & 3) return 0;
    if (!odd) {
        s_br.bars = (uint8_t)hud;                              /* (the bars' room, for odd frames) */
        int need = 0;
        for (int i = 0; i < NBR; ++i) if (s_br.fl[i] & 0x80) draw_one(i, &need, 1 << 20, 1, p);
        int keep = 256 - need;
        if (keep < hud + 0x40) keep = hud + 0x40;
        if (end > keep) end = keep;
    } else limit = 256 - s_br.bars;
    int start = end;
    for (int k = 0; k < NBR && end < limit; ++k) {
        int i = odd ? NBR - 1 - k : k;
        if (s_br.fl[i] & 0x80) draw_one(i, &end, limit, 0, p);
    }
    for (int i = end; i < n0; i += 4) W(0x0200 + i, 0xF0);   /* MM6's sprites the breaths displaced */
    if (end != start || end < n0) W(0x8C, (end >= 256 ? 1 : end) - full);   /* (1: full, as MM6's own full pass leaves it) */
    return 0;
}
static int br_ss_get(uint8_t *out, int cap)
{
    if (!s_br.on) return 0;
    if (cap < (int)sizeof s_br) return -1;
    memcpy(out, &s_br, sizeof s_br);
    return (int)sizeof s_br;
}
static int br_ss_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof s_br && in[0] == BR_VER); }
static int br_ss_set(const uint8_t *in, int len)
{
    if (!br_ss_valid(in, len)) return 0;
    pool_clear();
    if (len) memcpy(&s_br, in, sizeof s_br);
    return 1;
}
/* 3F:E41C from the stage loop (return 3E:CD58): MM2's lag frame. Decided before any object runs
 * (from the last logic frame, overran()); then the whole object loop is skipped, as MM2 runs
 * nothing that frame: the dragon, the breaths, the player (input, movement, his shots' hit checks),
 * his shots and the room's MM2 blocks all stand still, and MM6's draw pass shows them where they
 * were (anim timers held at E221, the breaths not animated). Not while the player is down. */
static int on_lag(uint16_t addr)
{
    (void)addr;
    if (cyc_mod_isolated() || mm6_crossover_current() != MM6X_WILY2_FIRST) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    if (R(0x0101 + (r.s & 0xFF)) != 0x58 || R(0x0102 + (r.s & 0xFF)) != 0xCD) return 0;
    s_br.after = s_br.lag; s_br.lag = 0;
    int hp = R(O_HP);
    if (s_br.after || sr()[SR_FIGHT] != 1 || R(0x51) != 0 || !R(O_TYPE) || !hp || (hp & 0x80) || !overran()) return 0;
    s_br.lag = 1;
    if (trace()) fprintf(stderr, "[dragon] lag (MM2 overran its fc %02X: %s, flags %02X) F3 %02X\n", s_br.lfc, s_br.lfl & L_P5 ? "P5" : "P6", s_br.lfl, R(0xF3));
    return 1;
}
static void lag_end(void)                                     /* frame end: a lag frame's presses are new again */
{
    if (s_br.lag && !cyc_mod_isolated()) { W(0x40, R(0x40) & ~R(0x42)); W(0x41, R(0x41) & ~R(0x43)); }
}
static int on_anim(uint16_t addr)                             /* 3F:E221 DEC $0555,x in the draw pass */
{
    (void)addr;
    if (!s_br.lag || cyc_mod_isolated() || mm6_crossover_current() != MM6X_WILY2_FIRST) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    W(O_ANIM_TIMER + r.x, R(O_ANIM_TIMER + r.x) + 1);
    return 0;
}
void b2w_dragon_register(void)
{
    pool_clear();
    nes_mod_register_savestate_hook("mm6.boss2w.dragon", br_ss_get, br_ss_set);
    nes_mod_register_savestate_validator("mm6.boss2w.dragon", br_ss_valid);
    if (!nes_mod_register_function_entry_plugin("mm6.boss2w.dragon", 0xE27A, on_sprites) ||
        !nes_mod_set_function_hook_enabled("mm6.boss2w.dragon", 1) ||
        !nes_mod_register_function_entry_plugin("mm6.boss2w.dragon-full", 0xE283, on_sprites) ||
        !nes_mod_set_function_hook_enabled("mm6.boss2w.dragon-full", 1))
        fprintf(stderr, "[boss2w] hook mm6.boss2w.dragon not registered\n");
    if (!nes_mod_register_function_entry_plugin("mm6.boss2w.dragon-lag", 0xE41C, on_lag) ||
        !nes_mod_set_function_hook_enabled("mm6.boss2w.dragon-lag", 1) ||
        !nes_mod_register_function_entry_plugin("mm6.boss2w.dragon-anim", 0xE221, on_anim) ||
        !nes_mod_set_function_hook_enabled("mm6.boss2w.dragon-anim", 1))
        fprintf(stderr, "[boss2w] hook mm6.boss2w.dragon-lag not registered\n");
}
static void ai_dragon(Obj *o)
{
    s_ran = 1;
    if (o->phase != P_ADVANCE && o->phase != P_RETREAT) s_br.lfl = 0;   /* (no lag outside the stream) */
    o->right = 0;
    if (o->phase == P_OVER) { o->hidden = 1; o->cls = 0; return; }
    switch (o->phase) {
    case P_DRAW:                                              /* MM2 P1: 64 + 15 + 4 + 30 frames */
        o->hidden = 1; o->cls = 0;
        sr()[SR_BG] = 1;
        if (++o->timer >= 113) { o->phase = P_APPEAR; o->timer = 0; }
        break;
    case P_APPEAR:                                            /* MM2 P2: $67 rises, then the dragon */
        o->hidden = 1; o->cls = 0;
        if (!o->timer) { o->timer = 1; en_spawn(o->stage, APPEAR, b2w_cam_x() + 0x30, 0xE0, 0); break; }
        if (!sr()[SR_APPEAR]) break;
        for (int i = 0; i < 16; ++i) W(0x0360 + i, b2w_rd(11, 0x8F7Au + (unsigned)i));   /* dragon_palette_data */
        W(0x46, 1);
        b2w_start_bar(o);
        o->phase = P_BOB; o->timer = 0; o->aux = 0;
        en_spawn(o->stage, PART_A, b2w_cam_x() + 0x40, 0x87, 0);
        en_spawn(o->stage, PART_B, b2w_cam_x() + 0x38, 0xBF, 0);
        mm6_music_mm2(0x2C);
        break;
    case P_BOB: case P_FILL:                                  /* MM2 P3 / P4 */
        if (o->phase == P_BOB && sr()[SR_CTRL_DONE]) o->phase = P_FILL;   /* (the controller's inc boss_phase) */
        o->hidden = 0;
        en_shield(o);
        sr()[SR_FALL] = o->phase == P_BOB ? 0x60 : 0x90; sr()[SR_FALLRND] = o->phase == P_BOB;
        bob(o);
        b2w_hits(o, 8);                                       /* (shielded: only the hit timer) */
        move(o);
        /* (MM2 has no input lock for the dragon's bar: the player keeps moving) */
        if (o->phase == P_FILL && b2w_fill_bar(o)) { o->phase = P_ADVANCE; o->aux = 0; s_br.fc = 0; s_br.lfl = 0; }   /* (MM2's fc is 0 mod 4 there) */
        break;
    case P_ADVANCE: case P_RETREAT: {                         /* MM2 P5 / P6 */
        o->hidden = 0;
        sr()[SR_FALL] = 0;
        o->cls = (uint8_t)(0x10 | 15);                        /* vulnerable; 28 contact (mm6.enemy.hurt) */
        int adv = o->phase == P_ADVANCE;
        if (!en_count(o->stage, BREATH)) en_spawn(o->stage, BREATH, b2w_cam_x() + sx(o), px(o->y), 0);   /* the contact proxy */
        int after5 = (s_br.lfl & L_P5) && !s_br.after;        /* (a P5 frame that did not overrun) */
        s_br.lfc = ++s_br.fc;
        s_br.lfl = (uint8_t)(L_ON | (adv ? L_P5 : 0) | (after5 ? L_AFTER5 : 0) | (pool_count() ? L_ANY : 0)
                             | (pool_count() + others(o->stage) < NBR ? L_FREE : 0) | (breath_near() ? L_NEAR : 0));
        if (!(o->aux & 2)) { target(o, adv ? 0xA0 : 0x58, adv); o->aux |= 2; }
        int y = b2w_player_y_now();                           /* (MM2 moved the player first) */
        if (adv) {
            int d = (y - px(o->y)) & 0xFF;
            if (d >= 0x80) d = 0x100 - d;
            if (d < 4) { breath(o); o->phase = P_RETREAT; o->aux = 0; }   /* dragon_check_fire_range */
            else if (sx(o) >= 0xA0) { o->phase = P_RETREAT; o->aux = 0; }
        } else if (sx(o) <= 0x58) { o->phase = P_ADVANCE; o->aux = 0; }
        bounds(o);
        int h = b2w_hits(o, 8);
        if (h == 2) { o->vx = o->vy = 0; o->phase = P_DEATH; o->timer = 0x0D; o->aux = 0; break; }
        move(o);
        pool_move();
        if (h == 1) { W(0x0360, 0x30); W(0x46, 1); }         /* MM2: the backdrop flashes white on the hit's frame */
        else if (R(0x0360) != 0x0F) { W(0x0360, 0x0F); W(0x46, 1); }
        break;
    }
    case P_DEATH:                                             /* dragon_phase7_ai: 13 fades, one per 16 frames */
        sr()[SR_FIGHT] = 2;
        o->cls = 0;
        if (o->timer <= 0) { W(0x0642, 0); b2w_end_fight(o); return; }   /* (the frame after the last fade) */
        o->flash = (R(0xF3) & 4) != 0;
        if (!(R(0xF3) & 0x0F)) {
            for (int i = 0; i < 16; ++i) { int v = R(0x0360 + i) - 0x10; W(0x0360 + i, v < 0 ? 0x0F : v); }
            for (int i = 8; i < 16; ++i) { int v = R(0x0370 + i) - 0x10; W(0x0370 + i, v < 0 ? 0x0F : v); }
            W(0x46, 1);
            --o->timer;
        }
        break;
    }
    /* the art follows the boss: canvas row ART_ROW at screen y 8 * row + (y - $6B) */
    int dx = sx(o) - 0x70, dy = px(o->y) - 0x6B;
    sr()[SR_DX] = (uint8_t)dx; sr()[SR_DY] = (uint8_t)dy;
    if (o->phase >= P_DRAW) b2w_layer(o->stage, 8 * ART_ROW - dy, -dx);
    /* boss sprite $70: anim 1 (mouth open) for 26 frames after a breath */
    if ((o->phase == P_ADVANCE || o->phase == P_RETREAT) && o->timer > 0) { --o->timer; en_hold(o, 1); } else en_hold(o, 0);
    if (trace()) fprintf(stderr, "[dragon] ph %d x %02X.%02X y %02X.%02X v %d,%d hp %d\n", o->phase, sx(o) & 0xFF, o->x & 0xFF,
                         px(o->y) & 0xFF, o->y & 0xFF, o->vx, o->vy, o->hp);
}

/* ---- parts ---- */
static int dragon_slot(void) { return 8; }
static void ai_part(Obj *o)
{
    if (sr()[SR_FIGHT] != 1) { o->fate = 2; return; }
    int d = dragon_slot();
    int bx = px(en_get_x(d)), by = px(en_get_y(d));
    int ox = o->kd->type == PART_A ? -0x30 : -0x38, oy = o->kd->type == PART_A ? 0x1C : 0x54;
    o->x = (int32_t)(bx + ox) << 8; o->y = (int32_t)(by + oy) << 8;
    o->right = 0;
    en_hold(o, 0);
    en_shield(o);
    en_take_hits(o);
}
/* $67 (dragon_part_ai, Wily 1): rises at 8 px/f from y $E0; at y $80 its animation runs once
 * (1, 2, 3, one frame each), then it is gone and the dragon's P2 goes on the next frame */
static void ai_appear(Obj *o)
{
    if (o->stage != MM6X_WILY2_FIRST) { b2w_guts_front(o); return; }   /* Wily 3's front box */
    o->cls = 0;
    if (px(o->y) > 0x80) o->y -= 0x800;
    if (px(o->y) > 0x80) { en_hold(o, 0); return; }
    if (++o->timer > 3) { sr()[SR_APPEAR] = 1; o->fate = 2; return; }
    en_hold(o, o->timer);
}
AiFn b2w_dragon_ai(uint8_t type)
{
    switch (type) {
    case CTRL: return ai_ctrl;
    case BLOCK: return ai_block;
    case B2W_DRAGON: return ai_dragon;
    case PART_A: case PART_B: return ai_part;
    case APPEAR: return ai_appear;
    case BREATH: return ai_breath;
    default: return NULL;
    }
}
