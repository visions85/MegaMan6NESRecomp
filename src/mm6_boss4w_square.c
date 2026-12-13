/* [K4a] Mega Man 4's Cossack 2 boss, type $95 "Square Machine" [?] (MM4 stage $09 screen $10), on the MM4
 * fortress-boss base (mm6_boss4w.h). Research: tools/crossover/mm4/MM4_ENDGAME_BOSSES.md 2.2; MM4
 * disassembly bank3D.asm $BA91-$BD99.
 *
 * The room is three bands of BG blocks over a 512 px strip (MM4 screens $10 + $11): the top (lines 0-63)
 * and bottom (144-191) bands at strip offset o, the middle band (64-143) at -o; from line 192 the static
 * floor. Here: the split layer (mm6_layer4.h, 3 mod-written splits) shows the layer nametable as a ring
 * canvas (b2w_canvas_*): each band's tile rows hold the 33 strip columns its own window shows (ring column =
 * strip column & 31, so a band's x scroll is its offset & 255).
 * Collision: MM4's 8 invisible solid $99 boxes are the layer's probe rule (a probe inside a box that is in
 * the room is solid, the rest of lines 0-191 is air); the push-out / pin (L_BC41) moves the player as MM4
 * does, with its contact-damage quirk (only the four small blocks hurt: $8413[$96]). The two $96 lifts are
 * MM6 platforms (class 5) moved by the middle band and their own 0.5 px/f see-saw.
 * The core (slot 8) is hidden and inert except in its 255-frame window at offset 256 (laps 0), when it is
 * drawn, shootable, flashes the backdrop and fires aimed $97 shots at 0 / 90 / 180.
 *
 * RAM (MM4 -> MM6): core phase = state, timer = entity_tick (intro) / window count (ent_var5), aux = ent_dir
 * (bits 0-1) | page bit ($6A) << 4, vx = $69 << 8 | ent_x_sub, vy = ent_var6 << 8 | ent_hp (laps / speed
 * class); en_stage_ram() bytes 0-14 = the room's BG rows 1-3 and SP2 / SP3 colours (saved at the fight's
 * start for the hit whiteout), byte 15 = 1 once saved, | 2 while whited out. Lifts: phase = ent_dir, timer = ent_hp (96-frame
 * reverse count), aux = 1 once set up, hp = part index (8 / 9). Tables are read from the MM4 ROM (A_*). */
#include "mm6_boss4w.h"
#include "mm6_layer4.h"
#include "mm6_boss2w.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

enum { T_CORE = 0x95, T_LIFT = 0x96, T_SHOT = 0x97, T_SOLID = 0x99 };
enum { A_SPDS = 0xBD49, A_SPD = 0xBD4C, A_CLASS = 0xBD4F, A_DIR = 0xBD57, A_LDIR = 0xBD59, A_HOME = 0xBD5B };
enum { S_INIT, S_WAIT, S_REDRAW, S_BAR, S_SCROLL, S_WINDOW };
enum { R_SHOT = 0x40, R_PIN = 0x50 };
enum { PARTS = 10 };
/* the parts' y and MM4 shapes (spawn list idx 50..41 = slots $0D-$16: the room's placement) */
static const uint8_t k_py[PARTS] = {167, 159, 159, 23, 39, 39, 103, 103, 128, 80};
static const uint8_t k_shape[PARTS] = {0x2A, 0x15, 0x15, 0x2A, 0x16, 0x16, 0x29, 0x29, 0x00, 0x00};

static uint8_t rd(unsigned a) { return b4w_rd(0x3D, a); }
static uint8_t f9f4(int s) { return b4w_rd(0x3F, 0xF9F4u + (unsigned)(s & 0x7F)); }
static uint8_t f9b4(int s) { return b4w_rd(0x3F, 0xF9B4u + (unsigned)(s & 0x7F)); }
static int core_slot(void)
{
    for (int i = FIRST_SLOT; i <= LAST_SLOT; ++i)
        if (R(O_TYPE + i) && en_slot_kind(i) == T_CORE && R(O_PHASE + i) < R_SHOT) return i;
    return -1;
}
/* strip offset o (0-511) and the parts' screen x (-1: not in the room) from the core's RAM */
static int offset_of(int c) { return ((R(O_AUX + c) >> 4) & 1) << 8 | R(O_VX + c); }
static int part_x(int c, int i, int *scr)
{
    int h = rd(A_HOME + (unsigned)i), p = R(O_VX + c), ang = (R(O_AUX + c) >> 4) & 1, x, s;
    if (i < 6) { x = h - p; s = 0x11 - ang - (x < 0); }
    else { x = h + p; s = 0x11 + ang + (x > 255); }
    if (!(s & 1)) s = 0x10;
    if (scr) *scr = s & 0xFF;
    return s == 0x10 ? (x & 0xFF) : -1;
}

/* ---- collision: the probe rule (MM4's $99 boxes) ------------------------------------------------ */
static int probe(int x, int y)
{
    if (y >= 192 || y < 0) return y;
    int c = core_slot();
    if (c < 0 || R(O_PHASE + c) < S_BAR || (x >> 8) != R(O_XPAGE + c)) return y;
    int sx = x & 0xFF;
    for (int i = 0; i < 8; ++i) {
        int px_ = part_x(c, i, NULL);
        if (px_ < 0) continue;
        /* (MM4 pushes the player out to F9F4 + 1 from the part's centre: the box is kept 11 px inside that,
         * so MM6's wall probes never find him inside it: MM6 kills a player stuck in a wall) */
        int hw = f9f4(k_shape[i]) - 10, hh = f9b4(k_shape[i]) - 12;   /* (and 12 px inside it vertically) */
        /* a box the player is inside (pinned: MM4 lets him stay in it) is air for every probe, the push
         * moves him; MM6 would kill a player it finds inside a wall */
        int qx, qy; en_player_pos(&qx, &qy);
        if ((qx >> 8) == (x >> 8) && abs((qx & 0xFF) - px_) < hw + 10 && abs(qy - k_py[i]) < hh + 12) continue;
        if (sx >= px_ - hw && sx < px_ + hw && y >= k_py[i] - hh && y < k_py[i] + hh) return 200;   /* the floor row: solid */
    }
    return -1;
}

/* ---- the picture: the ring canvas and the splits ----------------------------------------------- */
static void draw_band(int k, int off, int r0, int r1)
{
    int c0 = (off & 511) >> 3;
    for (int j = 0; j <= 32; ++j) {
        int v = (c0 + j) & 63, scr = v < 32 ? 0x10 : 0x11, x16 = (v & 31) >> 1;
        for (int r = r0; r < r1; ++r) {
            uint8_t t[4], pal = 0;
            if (en4_metatile(k, scr, x16, r >> 1, t, &pal) < 0) memset(t, 0, sizeof t);
            b2w_canvas_put(v & 31, r, t[(r & 1) * 2 + (v & 1)]);
            if (!(r & 1) && !(v & 1) && (j < 32 || (c0 & 1))) b2w_canvas_pal((v & 31) >> 1, r >> 1, pal);
        }
    }
}
static void ask_layer(int k, int c)
{
    int o = offset_of(c);
    b2w_canvas_clear(0);
    draw_band(k, o, 0, 8);
    draw_band(k, -o, 8, 18);
    draw_band(k, o, 18, 24);
    b2w_canvas_upload(0);
    Mm6x4Layer l;
    memset(&l, 0, sizeof l);
    l.top = 1; l.y = 0; l.screen = -1; l.topx = 1; l.top_x = (uint8_t)o;
    l.nsplit = 3;
    l.split[0].line = 64; l.split[0].layer = 1; l.split[0].y = 64; l.split[0].x = (uint8_t)(-o);
    l.split[1].line = 144; l.split[1].layer = 1; l.split[1].y = 144; l.split[1].x = (uint8_t)o;
    l.split[2].line = 192; l.split[2].layer = 0; l.split[2].y = 192; l.split[2].cam = 1;
    mm6x4_layer(k, &l);
    mm6x4_layer_probe(k, probe);
}

/* ---- palettes: the window's backdrop, the hit whiteout -------------------------------------------- */
static void save_colours(void)
{
    uint8_t *m = en_stage_ram();
    if (m[15]) return;
    for (int r = 0; r < 3; ++r) for (int i = 0; i < 3; ++i) m[3 * r + i] = R(0x0365 + 4 * r + i) & 0x3F;
    for (int r = 0; r < 2; ++r) for (int i = 0; i < 3; ++i) m[9 + 3 * r + i] = R(0x0379 + 4 * r + i);
    m[15] = 1;
}
static void colours(int k, int white)                 /* only at the whiteout's edges: the room's own palette */
{                                                         /* animation (mm6_crossover4.c) runs otherwise */
    uint8_t *m = en_stage_ram(), c[9];
    if (!m[15] || ((m[15] & 2) != 0) == (white != 0)) return;
    m[15] = (uint8_t)(white ? 3 : 1);
    for (int i = 0; i < 9; ++i) c[i] = white ? 0x20 : m[i];
    b4w_bg_rows(k, c);
    b4w_spr_rows(m + 9, white);
}
static void backdrop(uint8_t c) { if (R(0x0360) != c) { W(0x0360, c); W(0x46, 1); } }

/* ---- the push-out (L_BC41), with the carry it leaves (MM4's next ADC reads it) ------------------- */
static int push(Obj *o, int c)
{
    int carry = 1, pxl, py;
    en_player_pos(&pxl, &py);
    int pscr = (pxl >> 8) == (px(o->x) >> 8) ? 0x10 : 0x0F, ppx = pxl & 0xFF;
    for (int i = PARTS - 1; i >= 0; --i) {
        int scr, x = part_x(c, i, &scr);
        if (x < 0) {                                      /* (its x on the other screen: same arithmetic) */
            int h = rd(A_HOME + (unsigned)i), p = R(O_VX + c);
            x = (i < 6 ? h - p : h + p) & 0xFF;
        }
        int sh = k_shape[i] & 0x7F, t0 = f9b4(sh);
        int d = (py & 0xFF) - k_py[i];
        if (d < 0) d = -d;
        if (d >= t0) { carry = 1; continue; }
        int neg = 0, lo = ppx - x, c1 = lo >= 0, hi;
        lo &= 0xFF;
        hi = pscr - scr - !c1;
        carry = hi >= 0;
        hi &= 0xFF;
        if (!carry) {
            neg = 1;
            int nlo = (lo ^ 0xFF) + 1, c3 = nlo > 0xFF;
            lo = nlo & 0xFF;
            int nhi = (hi ^ 0xFF) + c3;
            carry = nhi > 0xFF; hi = nhi & 0xFF;
        }
        if (hi) continue;
        int a = f9f4(sh) + 1 - lo;
        carry = a >= 0;
        if (!carry) continue;
        carry = a >= 8;
        if (a >= 8) a = 8;
        if (neg) { int n = (a ^ 0xFF) + 1 + carry; carry = n > 0xFF; a = n & 0xFF; }
        if (!a) continue;
        int nx = ppx >= 0xF0 ? 0xF0 : ppx < 0x10 ? 0x10 : ppx, pinned = 0;
        int s = nx + a; nx = s & 0xFF;
        if (nx >= 0xF1) { nx = 0xF0; pinned = 1; carry = 1; }
        else if (nx < 0x10) { nx = 0x10; pinned = 1; carry = 0; }
        else carry = 1;
        W(O_X, (uint8_t)nx); ppx = nx;
        if (pinned) {
            int dmg = (i == 1 || i == 2 || i == 4 || i == 5) ? b4w_contact(T_LIFT) : 0;   /* the slot-index quirk */
            if (dmg) {
                int s2 = en_spawn(o->stage, T_CORE, (px(o->x) & ~0xFF) + nx, py, 0);
                if (s2 >= 0) { W(O_PHASE + s2, R_PIN); W(O_HP + s2, (uint8_t)dmg); }
            }
        }
    }
    return carry;
}

/* ---- the core -------------------------------------------------------------------------------------- */
static int laps(const Obj *o) { return o->vy & 0xFF; }
static void set_laps(Obj *o, int v) { o->vy = (o->vy & 0xFF00) | (v & 0xFF); }
static int var6(const Obj *o) { return (o->vy >> 8) & 0xFF; }
static void set_var6(Obj *o, int v) { o->vy = (o->vy & 0xFF) | (v & 0xFF) << 8; }
static void pick_class(Obj *o, int carry)                 /* L_BB94: LDA $E4 / ADC $E6 / STA $E6 */
{
    uint8_t r = (uint8_t)(en_rng4(0) + en_rng4(2) + carry);
    W(EN_RNG4_E6, r);
    set_laps(o, rd(A_CLASS + (unsigned)(r & 7)));
}
static void speed(const Obj *o, int *v)
{
    int l = laps(o);
    *v = rd(A_SPD + (unsigned)l) << 8 | rd(A_SPDS + (unsigned)l);
}
static void scroll(Obj *o, int c)                         /* $BB08 */
{
    int v; speed(o, &v);
    int pos = o->vx & 0xFFFF, page = (o->aux >> 4) & 1;
    int p24 = page << 16 | pos;
    p24 += (o->aux & 1) ? v : -v;
    page = (p24 >> 16) & 1;
    o->vx = p24 & 0xFFFF;
    W(O_VX + c, (uint8_t)(o->vx >> 8)); W(O_VXSUB + c, (uint8_t)o->vx);
    o->aux = (uint8_t)((o->aux & 0x0F) | page << 4);
    W(O_AUX + c, o->aux);
    int carry = push(o, c);
    if (o->vx) return;
    if (page) {                                           /* offset 256 */
        if (laps(o)) return;
        o->phase = S_WINDOW; o->timer = 0xFF;             /* ent_var5 */
        backdrop(0x30);
        if (b4w_tracing()) fprintf(stderr, "[square] frame %u window\n", (unsigned)cyc_ring_frame);
        return;
    }
    int l = laps(o) - 1;                                  /* offset 0: one lap done */
    set_laps(o, l);
    if (l < 0) {
        uint8_t r = (uint8_t)(en_rng4(2) + en_rng4(1) + carry);   /* LDA $E6 / ADC $E5 / STA $E4 */
        W(EN_RNG4_E4, r);
        o->aux = (uint8_t)((o->aux & 0xF0) | rd(A_DIR + (unsigned)(r & 1)));
        W(O_AUX + c, o->aux);
        pick_class(o, (en_rng4(2) + en_rng4(1) + carry) > 0xFF);
    }
    if (b4w_tracing()) fprintf(stderr, "[square] frame %u at 0: laps %d dir %d\n", (unsigned)cyc_ring_frame, laps(o), o->aux & 3);
}
static void place_lifts(const Obj *o);
static void shot(Obj *o)                                  /* $BBDE: type $97 sub $91 at the core, 2.00 aimed */
{
    int s = en_spawn(o->stage, T_CORE, px(o->x), px(o->y), 0);
    if (s < 0) return;
    W(O_PHASE + s, R_SHOT); W(O_TIMER + s, 0);
    int vx, vy;
    b4w_aim(px(o->x), px(o->y), 0x200, &vx, &vy);
    en_set_speed(s, vx, vy);
}
static void window(Obj *o)                                /* $BBB3 */
{
    if (o->timer < 0xFC) backdrop(0x0F);
    if (o->timer < 5) backdrop(0x30);
    if (!var6(o)) { set_var6(o, 0x5A); shot(o); }
    set_var6(o, var6(o) - 1);
    if (--o->timer) return;
    W(0x0640, 0);                                         /* stun 0 (palette_cycle: the colours back) */
    o->aux ^= 0x03;
    o->phase = S_SCROLL;
    backdrop(0x0F);
    set_var6(o, 0);
}
static void child(Obj *o)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (o->phase == R_PIN) {                              /* one frame of MM4's contact damage at the pin */
        if (o->timer++) { o->fate = 2; return; }
        o->hidden = 1; o->cls = (uint8_t)(0x10 | (o->hp & 15)); o->hitbox = (uint8_t)en_hitbox(8, 8);
        return;
    }
    if (v && b4w_shot_dmg(T_SHOT, v, -1) > 0) { o->fate = 5; return; }   /* (only what MM4 lets hurt it) */
    o->cls = (uint8_t)(0xD0 | (b4w_contact(T_SHOT) & 15)); o->hitbox = (uint8_t)en_hitbox(8, 8);
    o->x += o->vx; o->y += o->vy;
    if (o->y < 0 || o->y >= 0xF0 << 8 || (px(o->x) >> 8) != R(0x57)) { o->fate = 2; return; }
    en_anim(o, 0x91, o->timer++, 1);
}
static void core(Obj *o)
{
    if (o->phase == 0xFF || b4w_dying_phase(o)) { if (b4w_dying(o)) return; }
    o->right = 0;
    if (o->phase < S_SCROLL) o->timer = (o->timer + 1) & 0xFF;   /* entity_tick (the window counts in timer) */
    int x, y; en_player_pos(&x, &y);
    o->hidden = 1; o->cls = 0;
    switch (o->phase) {
    case S_INIT:
        o->phase = S_WAIT; o->vx = 0; o->vy = 0; o->aux = 0;
        /* fall through */
    case S_WAIT: {                                        /* player_death_freeze, once he stands in the room */
        int cont = R(O_CONT_HI) << 8 | R(O_CONT_LO), ready = R(O_TYPE) == 0x03 && cont >= 0x8DE2 && cont <= 0x8E0A;
        if (ready || !en_player_placed() || (x >> 8) != (px(o->x) >> 8) || R(0x94) == 7) return;
        o->slot = b4w_to_slot8(o->slot);
        b4w_lock_input(1);
        b4w_boss_music(o->stage);
        o->phase = S_REDRAW; o->timer = 0xFF;
        if (b4w_tracing()) fprintf(stderr, "[square] frame %u freeze (boss music)\n", (unsigned)cyc_ring_frame);
        return;
    }
    case S_REDRAW:                                        /* MM4 redraws screen $11 (18 frames) */
        b4w_lock_input(1);
        if (o->timer < 18) return;
        o->phase = S_BAR; o->timer = 0;
        o->aux = 0x01;                                    /* dir right, page 0, offset 0 */
        b4w_start_bar(o);
        {   /* QA: MM6_SQ_SEED = MM4's $E4-$E7 at the end of the frame before its setup (cf. MM6_B4W_SEED) */
            const char *e = getenv("MM6_SQ_SEED");
            static const uint16_t k_rng[4] = {EN_RNG4_E4, EN_RNG4_E5, EN_RNG4_E6, EN_RNG4_E7};
            if (e && strlen(e) == 8)
                for (int i = 0; i < 4; ++i) { char h[3] = {e[2 * i], e[2 * i + 1], 0}; W(k_rng[i], (uint8_t)strtoul(h, NULL, 16)); }
        }
        pick_class(o, 1);
        if (b4w_tracing()) fprintf(stderr, "[square] frame %u setup: bar, laps %d\n", (unsigned)cyc_ring_frame, laps(o));
        ask_layer(o->stage, o->slot);
        return;
    case S_BAR:                                           /* $BADE */
        b4w_lock_input(1);
        ask_layer(o->stage, o->slot);
        if (!b4w_fill_bar(o, o->timer)) return;
        b4w_lock_input(0);
        save_colours();
        o->phase = S_SCROLL;
        if (b4w_tracing()) fprintf(stderr, "[square] frame %u fight\n", (unsigned)cyc_ring_frame);
        /* fall through: $BB08 this frame */
    default: {
        int hit = b4w_hits(o, T_CORE, B4W_SQUARE, o->phase == S_WINDOW);
        if (hit == B4W_KILLED) {
            colours(o->stage, 0);
            backdrop(0x0F);
            b4w_boss_death(o);
            return;
        }
        if (o->phase == S_SCROLL) scroll(o, o->slot);
        else if (o->phase == S_WINDOW) window(o);
        if (o->phase == S_WINDOW) {                       /* drawn, shootable, contact */
            o->hidden = 0;
            o->cls = (uint8_t)(0x10 | (b4w_contact(T_CORE) & 15));
            o->hitbox = (uint8_t)en_hitbox(16, 16);
            en_anim(o, 0x90, o->timer, 1);
        }
        colours(o->stage, b4w_flash_white());
        ask_layer(o->stage, o->slot);
        place_lifts(o);
        if (b4w_tracing())
            fprintf(stderr, "[square] f%u st=%d o=%03X sub=%02X dir=%d laps=%d v5=%02X v6=%02X bar=%02X rng=%02X%02X%02X%02X\n", (unsigned)cyc_ring_frame,
                    o->phase, offset_of(o->slot), o->vx & 0xFF, o->aux & 3, laps(o), o->timer, var6(o), o->hp + 1,
                    en_rng4(0), en_rng4(1), en_rng4(2), en_rng4(3));
        break;
    }
    }
}
static void lift(Obj *o)                                  /* $BD65: 0.5 px/f, reverses every 96 frames */
{
    if (b4w_dying(o)) return;
    W(O_INBOX + o->slot, 0);
    int c = core_slot();
    if (!o->aux) {
        o->aux = 1;
        o->hp = (int8_t)((px(o->x) & 0xFF) == rd(A_HOME + 8u) ? 8 : 9);
        o->phase = rd(A_LDIR + (unsigned)(o->hp - 8));
        o->timer = 0x60;
    }
    o->y += (o->phase & 4) ? 0x80 : -0x80;
    if (!--o->timer) { o->timer = 0x60; o->phase ^= 0x0C; }
    /* shown from the fight on while in the room (the framework uploads a shown object's tiles); the core
     * places it again after this ran, with this frame's offset */
    int x = c >= 0 ? part_x(c, o->hp, NULL) : -1;
    if (x >= 0 && x < 4) x = -1;
    o->hidden = !(c >= 0 && R(O_PHASE + c) >= S_SCROLL && R(O_PHASE + c) < R_SHOT && x >= 0);
    o->cls = o->hidden ? 0 : 0x50;
    o->hitbox = (uint8_t)en_hitbox(16, 16);
    en_anim(o, 0x8F, 0, 0);
}
static void solid(Obj *o)                                 /* $99: RTS (collision: the probe rule) */
{
    if (b4w_dying(o)) return;
    W(O_INBOX + o->slot, 0);
    o->hidden = 1; o->cls = 0;
}
/* the core (slot 8, after the parts in MM6's descending loop) places the lifts as L_BC41 does: x by the
 * middle band, shown and solid (flags $91) from the fight on while in the room */
static void place_lifts(const Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        if (!R(O_TYPE + s) || en_slot_kind(s) != T_LIFT || !R(O_AUX + s)) continue;
        int x = part_x(o->slot, (int8_t)R(O_HP + s), NULL);
        if (x >= 0 && x < 4) x = -1;                      /* (MM6 deletes an object left of x 4: hidden there) */
        int on = o->phase >= S_SCROLL && x >= 0;
        W(O_XPAGE + s, (uint8_t)(px(o->x) >> 8)); W(O_X + s, (uint8_t)(x >= 0 ? x : 0x80));
        W(O_FLAGS + s, on ? (R(O_FLAGS + s) & ~1) : (R(O_FLAGS + s) | 1));
        W(O_CLASS + s, on ? 0x50 : 0);
    }
}
static void ai(Obj *o)
{
    if (o->phase == 0xFF && b4w_dying(o)) return;
    if (o->phase >= R_SHOT && o->phase < B4W_PH_DEATH) { child(o); return; }
    core(o);
}

AiFn b4w_square_ai(uint8_t type)
{
    return type == T_CORE ? ai : type == T_LIFT ? lift : type == T_SOLID ? solid : NULL;
}
void b4w_square_frame(int k) { (void)k; }
/* the extra MM4 anim of the core's kind: the $97 shot (sub $91) */
int b4w_square_anims(int type, uint8_t *types, uint8_t *subs, int cap)
{
    if (type != T_CORE || cap < 1) return 0;
    types[0] = T_SHOT; subs[0] = 0x91;
    return 1;
}
