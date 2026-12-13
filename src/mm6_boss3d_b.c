/* [D3] Doc Robots of MM3's bank $05: Doc Bubble ($B0), Doc Heat ($B1), Doc Quick ($B2), Doc Air
 * ($B3) and their projectiles ($B4-$B7, $41). Written from MM3's code (bank05_doc_robot_b.asm),
 * state by state; tables are read from the ROM at run time. MM2's files are not reused: Air's
 * tornado data is MM2's, but the volley timing, jumps, x snap and wind differ, and Heat / Bubble
 * differ in thresholds, timings and the water skip (MM3_ENDGAME_BOSSES.md 2.9). Air's wind is
 * MM3's prelude push ($36-$38: d3 stage RAM, applied by mm6_boss3d_frame). */
#include "mm6_boss3d.h"
#include <stdlib.h>

enum { ST = 0x0F, RIGHTF = 0x40, FLAG1 = 0x10, FLAG2 = 0x20 };
static int st_of(const Obj *o) { return o->phase & ST; }
static void set_st(Obj *o, int s) { o->phase = 0x40 | (s & ST); }
static uint8_t *sr(void) { return d3_sr(); }
static uint8_t rng(int a, int b, int st, int c)
{
    static const uint16_t k[4] = {EN_RNG4_E4, EN_RNG4_E5, EN_RNG4_E6, EN_RNG4_E7};
    uint8_t v = (uint8_t)(R(k[a]) + R(k[b]) + c);
    if (st >= 0) W(k[st], v);
    return v;
}
static int child_anim_t(void) { return R(0xF3); }
static int rd5(unsigned a) { return b3w_rd(5, a); }
static int16_t vel(unsigned hi_tab, unsigned lo_tab, unsigned i) { return (int16_t)(rd5(hi_tab + i) << 8 | rd5(lo_tab + i)); }

/* ---- Doc Heat ($B1) --------------------------------------------------------------------------- */
/* hitbox kept in V3 (0 = $CA) */
static void heat_spread(Obj *o)                       /* heat_spawn_spread_shot */
{
    uint8_t base = (uint8_t)(d3_xdist(o, NULL) + 0x40);
    for (int j = 2; j >= 0; --j) {
        int d = base - 0x20;
        if (d < 0) d = 0;
        base = (uint8_t)d;
        int s = d3_child(o, R_HEAT_FIRE, px(o->x), px(o->y));
        if (s < 0) break;
        unsigned div = (unsigned)rd5(0xA1B1u + (unsigned)j);          /* doc_heat_projectile_xspeed_div_table */
        int vx = d3_div16(base, 0, (uint16_t)(div << 8));
        int vy = rd5(0xA1AEu + (unsigned)j) << 8 | rd5(0xA1ABu + (unsigned)j);   /* yvel / yvel_sub tables */
        en_set_speed(s, vx, -vy);
        W(O_PHASE + s, D3_CHILD | R_HEAT_FIRE | ((d3_face() & D3_FACE_R) ? RIGHTF : 0));
        W(O_AUX + s, 0);
    }
}
static int heat_fire_left(const Obj *o) { return d3_children(o, R_HEAT_FIRE); }
void d3_heat(Obj *o, int touched)
{
    uint8_t *m = sr();
    int rt = 0xB1;
    if (st_of(o) == 0) {
        d3_face_player(o); d3_hflip(o);
        if (touched && o->hp >= 0) {                  /* any weapon contact: charge */
            set_st(o, 1);
            d3_anim(0x07); m[D3_SR_V3] = 0xAA;
            uint8_t r = rng(1, 0, 0, 0), rem;
            d3_div8(r, 3, &rem);
            o->timer = rd5(0xA1A6u + rem);
        } else if (m[D3_SR_AID] == 0x02) {
            if (!m[D3_SR_ATK]) {
                if (m[D3_SR_AST] == 1) heat_spread(o);
                if (m[D3_SR_AST] == 3) d3_anim(0x01);
            }
        } else {
            m[D3_SR_ATK] = 0;
            if (!heat_fire_left(o)) d3_anim(0x02);
        }
    } else {
        int go = 1;
        if (o->timer) {
            o->timer = (o->timer - 1) & 0xFF;
            if (o->timer) go = 0;
            else { m[D3_SR_V3] = 0x80; d3_anim(0x08); m[D3_SR_V2] = 1; }
        }
        if (go) {
            int move = m[D3_SR_AID] == 0x09;
            if (!move && m[D3_SR_ATK] == 6 && m[D3_SR_AST] == m[D3_SR_V2]) {
                d3_anim(m[D3_SR_V2] ? 0x09 : 0x01);
                if (!m[D3_SR_V2]) { set_st(o, 0); m[D3_SR_V3] = 0; }
                else { int x, y; en_player_pos(&x, &y); m[D3_SR_V1] = (uint8_t)x; d3_face_player(o); move = 1; }
            }
            if (move) {
                int left = d3_face() & D3_FACE_L, arrived;
                d3_move_facing(o, 0);
                arrived = left ? (px(o->x) & 0xFF) < m[D3_SR_V1] : (px(o->x) & 0xFF) >= m[D3_SR_V1];
                if (arrived) { d3_anim(0x08); m[D3_SR_AST]++; m[D3_SR_V2] = 0; }
            }
        }
    }
    d3_box(o, m[D3_SR_V3] ? m[D3_SR_V3] : 0xCA, rt);
}
static void heat_fire(Obj *o)                         /* $B4: arcs, burns 64 frames on the floor */
{
    if (o->phase & FLAG2) { o->fate = 2; return; }               /* (no move: its sub-pixels as MM3 left them) */
    d3_box(o, 0x80, 0xB4);
    int right = (o->phase & RIGHTF) != 0;
    if (o->phase & FLAG1) {                           /* on the floor: anim $0A runs to its def 0 */
        b3w_gravity_move(o, 0x12);
        o->aux = (o->aux + 1) & 0xFF;
        int d = en_anim_len(o, 0x0A) / en_anim_frames(o, 0x0A);
        if (o->aux >= (en_anim_frames(o, 0x0A) - 1) * d - 1) {   /* MM3's renderer removes it when def 0 comes up, after */
            o->phase |= FLAG2; o->hidden = 1; o->cls = 0;         /* Heat's scan of that frame: gone from the next */
            return;
        }
        en_anim(o, 0x0A, o->aux, 0);
        return;
    }
    int sx = o->vx < 0 ? -o->vx : o->vx;
    if (b3w_gravity_move(o, 0x12) == 1) { o->phase |= FLAG1; o->aux = 1;   /* (MM3's renderer ticks the reset anim this frame) */ o->vx = sx; en_anim(o, 0x0A, 0, 0); return; }
    if (b3w_move_x(o, right, sx, right ? 0x1E : 0x1F)) { o->fate = 2; return; }
    en_anim_hold(o, 0x0A, 0);
}

/* ---- Doc Bubble ($B0) ------------------------------------------------------------------------- */
static void bubble_spawn(Obj *o, int ph)
{
    int x = px(o->x), face = d3_face();
    if (ph) x += face & D3_FACE_L ? -26 : 26;
    int s = d3_child(o, ph ? R_BUBBLE_PELLET : R_BUBBLE_LEAD, x, px(o->y));
    if (s < 0) return;
    int sp = vel(0xA352u, 0xA350u, (unsigned)ph);     /* doc_bubble_phase_xvel(_sub)_table */
    int vy = vel(0xA34Eu, 0xA34Cu, (unsigned)ph);
    en_set_speed(s, face & D3_FACE_R ? sp : -sp, -vy);
    W(O_PHASE + s, R(O_PHASE + s) | ((face & D3_FACE_R) ? RIGHTF : 0));
}
static void bubble_attack(Obj *o, int ph)             /* bubble_face_and_attack */
{
    uint8_t *m = sr();
    d3_face_player(o); d3_hflip(o);
    if (!m[D3_SR_AST]) m[D3_SR_ATK] = 0;
    if (m[D3_SR_V1]) { m[D3_SR_V1]--; return; }
    if (m[D3_SR_V2]) {
        if (--m[D3_SR_V2]) {
            m[D3_SR_V1] = (uint8_t)rd5(0xA354u + (unsigned)ph);       /* inter-bubble delay */
            m[D3_SR_ATK] = 0; m[D3_SR_AST] = 1;
            bubble_spawn(o, ph);
            return;
        }
        if (ph) return;
        set_st(o, 1);                                 /* jump: aim at (player x, $50) at $01.60 */
        int x, y; en_player_pos(&x, &y);
        Obj c = *o;
        d3_homing(&c, 0x160, x, 0x50);
        o->vx = abs(c.vx); o->vy = abs(c.vy);
        m[D3_SR_V3] = (uint8_t)d3_face();
        d3_anim(0x1C);
        return;
    }
    if (d3_ydist(o, NULL) >= rd5(0xA35Au + (unsigned)ph)) return;    /* distance threshold */
    if (ph) { m[D3_SR_V2] = 5; return; }
    uint8_t rem;
    d3_div8(rng(2, 3, 2, 0), 3, &rem);
    m[D3_SR_V2] = (uint8_t)(rem + 2);
}
void d3_bubble(Obj *o, int touched)
{
    (void)touched;
    uint8_t *m = sr();
    if (st_of(o) == 0) {
        if (m[D3_SR_AID] != 0x01) {
            if (m[D3_SR_AST] != 2) return;
            d3_anim(0x01);
        }
        bubble_attack(o, 0);
        return;
    }
    bubble_attack(o, 1);
    if (!(m[D3_SR_V3] & 0xF0)) {
        if ((px(o->y) & 0xFF) >= 0x50) {              /* rise and drift (facing kept) */
            b3w_move_y(o, 0, o->vy, 0x1F);
            int r = o->right;
            if (m[D3_SR_V3] & 1) b3w_move_x(o, 1, o->vx, 0x20); else b3w_move_x(o, 0, o->vx, 0x21);
            o->right = r;
            return;
        }
        o->vy = 0x100; m[D3_SR_V3] |= 0x10;
    }
    if (!b3w_move_y(o, 1, o->vy, 0x1E)) return;       /* sink at 1.00 */
    set_st(o, 0); m[D3_SR_V2] = 0; m[D3_SR_V3] = 0;
    d3_anim((m[D3_SR_AST] & 1) + 1);
    m[D3_SR_AST]++;
    o->vy = 0x55;
}
static void bubble_lead(Obj *o)                       /* $B5: moves on every other frame, bounces */
{
    d3_box(o, 0x80, 0xB5);
    en_anim(o, 0x11, child_anim_t(), 1);
    if (R(0xF3) & 1) return;
    if (b3w_gravity_move(o, 0x08) == 1) o->vy = -0x5A8;
    int right = (o->phase & RIGHTF) != 0, sx = abs(o->vx);
    if (b3w_move_x(o, right, sx, right ? 0x08 : 0x09)) o->fate = 2;
}
static void bubble_pellet(Obj *o)                     /* $41: straight at 4.00 */
{
    d3_box(o, 0x80, 0x41);
    o->x += o->vx;
    en_anim(o, 0x58, child_anim_t(), 1);
}

/* ---- Doc Quick ($B2) -------------------------------------------------------------------------- */
static void quick_booms(Obj *o)
{
    int x, y; en_player_pos(&x, &y);
    for (int j = 2; j >= 0; --j) {
        int s = d3_child(o, R_QUICK_BOOM, px(o->x), px(o->y));
        if (s < 0) break;
        Obj c = *o;
        d3_homing(&c, 0x400, x, (y + (int8_t)rd5(0xA50Bu + (unsigned)j)) & 0xFF);
        en_set_speed(s, c.vx, c.vy);
        W(O_AUX + s, 0x25); W(O_TIMER + s, 0);
    }
}
static void quick_drift(Obj *o) { d3_move_facing(o, 1); }
void d3_quick(Obj *o, int touched)
{
    (void)touched;
    uint8_t *m = sr();
    int st = st_of(o);
    if (st == 0) {
        int y = rng(0, 1, 2, d3_entry_carry(o)) & 3;   /* (carry: process_sprites' cpy) */
        o->timer = rd5(0xA503u + (unsigned)y);        /* jumps */
        m[D3_SR_V2] = (uint8_t)rd5(0xA507u + (unsigned)y);   /* the jump that throws */
        set_st(o, 1); st = 1;
    }
    if (st == 1) {
        int prev_down = o->vy > 0;
        if (b3w_gravity_move(o, 0x1E) == 1) {
            d3_face_player(o); d3_hflip(o);
            o->timer = (o->timer - 1) & 0xFF;
            if (!(o->timer & 0x80)) {                 /* jump again */
                int r = rng(0, 2, 3, 0) & 3;
                o->vy = -vel(0xA4FBu, 0xA4F7u, (unsigned)r);
                unsigned div = (unsigned)rd5(0xA4FFu + (unsigned)r);
                int d = d3_xdist(o, NULL), off = (int8_t)rd5(0xA4F3u + (unsigned)r), D = d;
                if (off >= 0) { if (d + off <= 0xFF) D = d + off; }
                else if (d + (off & 0xFF) > 0xFF) D = d + off;
                o->vx = d3_div16((uint8_t)D, 0, (uint16_t)(div << 8));
                return;
            }
            set_st(o, 2);                             /* run 60 frames at 2.00 */
            o->vx = 0x200; m[D3_SR_V1] = 0x3C;
            d3_anim(0x01); m[D3_SR_AST]++;
            return;
        }
        if (o->timer == m[D3_SR_V2] && !prev_down && o->vy > 0) quick_booms(o);
        quick_drift(o);
        return;
    }
    if (!m[D3_SR_V1]) { d3_face_player(o); d3_hflip(o); set_st(o, 0); d3_anim(0x03); return; }
    m[D3_SR_V1]--;
    if (m[D3_SR_AID] == 0x05) { quick_drift(o); return; }
    if (m[D3_SR_AST] || m[D3_SR_ATK] < 3) return;
    d3_anim(0x05);
    quick_drift(o);
}
static void quick_boom(Obj *o)                        /* $B6: flies 37, stops 31, re-aims at 4.00 */
{
    d3_box(o, 0x80, 0xB6);
    en_anim(o, 0x0F, child_anim_t(), 1);
    if (o->timer) {
        o->timer--;
        if (o->timer) return;
        int x, y; en_player_pos(&x, &y);
        d3_homing(o, 0x400, x, y);
        return;
    }
    if (o->aux) { if (!--o->aux) { o->timer = 0x1F; return; } }
    int above = px(o->y) < 0;                         /* (ent_flags bit 7 clear: the renderer saw it above) */
    o->y += o->vy;
    if (above) { o->fate = 2; return; }               /* despawned after the y move, before the x move */
    o->x += o->vx;
}

/* ---- Doc Air ($B3) ---------------------------------------------------------------------------- */
static void air_volley(Obj *o, int carry)
{
    uint8_t *m = sr(), rem;
    d3_div8(rng(0, 2, 0, carry), 5, &rem);
    unsigned base = 6u * rem;
    m[D3_SR_V2] = 0x96;
    m[D3_SR_AST]++;
    for (int j = 5; j >= 0; --j, ++base) {
        int s = d3_child(o, R_AIR_TORNADO, px(o->x), px(o->y));
        if (s < 0) break;
        int16_t vy = vel(0xA71Eu, 0xA700u, base);     /* doc_air_tornado_yvel / _yvel_sub */
        int16_t vx = vel(0xA75Au, 0xA73Cu, base);     /* _xvel / _xvel_sub */
        en_set_speed(s, vx, -vy);
        W(O_AUX + s, (uint8_t)rd5(0xA6FBu + rem));    /* the pattern's hold */
        W(O_TIMER + s, (uint8_t)rd5(0xA778u + base)); /* rise frames */
        W(O_PHASE + s, R(O_PHASE + s) | ((d3_face() & D3_FACE_R) ? RIGHTF : 0));
    }
}
void d3_air(Obj *o, int touched)
{
    (void)touched;
    uint8_t *m = sr();
    if (st_of(o) == 0) {
        int carry = d3_entry_carry(o);                /* (anim idle: the carry Air was entered with) */
        if (m[D3_SR_AST]) {
            if (m[D3_SR_ATK] < 8) return;
            m[D3_SR_AST] = 0; carry = 1;              /* (cmp #$08) */
        }
        m[D3_SR_ATK] = 0;
        if (m[D3_SR_V2]) {
            if (--m[D3_SR_V2] == 0x1E) m[D3_SR_WIND] = 0;
            return;
        }
        if (!m[D3_SR_V1]) m[D3_SR_V1] = 3;
        else if (!--m[D3_SR_V1]) { d3_anim(0x03); set_st(o, 1); return; }
        air_volley(o, carry);
        return;
    }
    if (b3w_gravity_move(o, 0x1E) != 1) { o->x += (d3_face() & D3_FACE_L) ? -o->vx : o->vx; return; }
    if (m[D3_SR_V1] == 2) {                           /* landed: turn round, snap to $C8 / $38 */
        set_st(o, 0); m[D3_SR_V1] = 0;
        o->right ^= 1;
        d3_set_face(d3_face() ^ 3);
        o->x = ((int32_t)((px(o->x) & ~0xFF) + ((d3_face() & D3_FACE_L) ? 0xC8 : 0x38)) << 8) | (o->x & 0xFF);   /* (sub kept) */
        d3_anim(0x01); m[D3_SR_AST]++;
        return;
    }
    unsigned i = m[D3_SR_V1];
    o->vy = -vel(0xA6F5u, 0xA6F3u, i);                /* doc_air_jump_yvel / _sub */
    o->vx = vel(0xA6F9u, 0xA6F7u, i);
    m[D3_SR_V1]++;
}
static void air_tornado(Obj *o)                       /* $B7: rise, hold, push */
{
    uint8_t *m = sr();
    d3_box(o, 0xA0, 0xB7);
    en_anim(o, 0x10, child_anim_t(), 1);
    int right = (o->phase & RIGHTF) != 0;
    if (o->timer) {
        o->timer--; o->aux = (o->aux - 1) & 0xFF;
        o->y += o->vy;
        o->x += right ? o->vx : -o->vx;
        return;
    }
    if (o->aux) {
        if (--o->aux) return;
        o->vx = 0;
    }
    o->vx += 0x10;
    if (o->vx >= 0x400) o->vx = 0x400;
    m[D3_SR_WIND] = right ? D3_FACE_R : D3_FACE_L;
    m[D3_SR_WSPD] = (uint8_t)(o->vx >> 4);
    o->x += right ? o->vx : -o->vx;
}

void d3_child_b(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    switch (o->phase & 0x0F) {
    case R_HEAT_FIRE: heat_fire(o); break;
    case R_BUBBLE_LEAD: bubble_lead(o); break;
    case R_BUBBLE_PELLET: bubble_pellet(o); break;
    case R_QUICK_BOOM: quick_boom(o); break;
    case R_AIR_TORNADO: air_tornado(o); break;
    default: o->fate = 2; break;
    }
}
