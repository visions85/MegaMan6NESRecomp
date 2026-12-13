/* [D3] Doc Robots of MM3's bank $04: Doc Flash ($A0), Doc Wood ($A1), Doc Crash ($A2), Doc Metal
 * ($A3) and their projectiles ($A4-$A9). Written from MM3's code (bank04_doc_robot_a.asm), state
 * by state; see mm6_boss3d.h for the RAM. MM2's files (mm6_boss_flash.c etc.) are not reused:
 * their state machines differ (MM3_ENDGAME_BOSSES.md 2.9); the time stop parks the player as
 * mm6_boss_flash.c does (d3_freeze). MM3 y speeds are + = up: negated here. */
#include "mm6_boss3d.h"
#include <stdlib.h>

#define NES_B 0x40                                   /* MM6 new presses ($42): B */
enum { ST = 0x0F, RIGHTF = 0x40 };                   /* body: phase low nibble = MM3 state; child: $40 = moving right */
static int st_of(const Obj *o) { return o->phase & ST; }
static void set_st(Obj *o, int s) { o->phase = 0x40 | (s & ST); }
static uint8_t *sr(void) { return d3_sr(); }
/* MM3 "LDA $E4+a / ADC $E4+b (carry c) / STA $E4+st" */
static uint8_t rng(int a, int b, int st, int c)
{
    static const uint16_t k[4] = {EN_RNG4_E4, EN_RNG4_E5, EN_RNG4_E6, EN_RNG4_E7};
    uint8_t v = (uint8_t)(R(k[a]) + R(k[b]) + c);
    if (st >= 0) W(k[st], v);
    return v;
}
static int x_off23(int face) { return (int8_t)b3w_rd(4, 0xA13Au + (face & D3_FACE_R)); }   /* doc_flash_projectile_x_offset_table */
static int new_b(void) { return (R(0x42) & NES_B) != 0; }
static int child_anim_t(void) { return R(0xF3); }

/* ---- Doc Flash ($A0) -------------------------------------------------------------------------- */
/* the player's box (MM6 half 8 x 12) against MM3's range for a hitbox shape at (x, y) */
static int touches(int x, int y, unsigned shape)
{
    int px_, py_; en_player_pos(&px_, &py_);
    if (R(0xA2)) return 0;                           /* blinking: MM6 would not hurt him */
    return abs(px_ - x) < b3w_rd(0, 0xFC23u + shape) + 8 && abs(py_ - y) < b3w_rd(0, 0xFC03u + shape) + 12;
}
static int freeze_touched(const Obj *o)
{
    if (touches(px(o->x), px(o->y), 0x0A)) return 1;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == (D3_CHILD | R_FLASH_SHOT) &&
            touches(px(en_get_x(s)), px(en_get_y(s)), 0x0B)) return 1;
    return 0;
}
void d3_flash(Obj *o, int touched)
{
    (void)touched;
    uint8_t *m = sr();
    int st = st_of(o);
    if (d3_frozen() && freeze_touched(o)) d3_freeze(0);   /* a hit ends the time stop (MM3 state $06) */
    if (st == 0) { st = 1; set_st(o, 1); o->timer = 0x60; m[D3_SR_V1] = 8; }
    if (!(st & 2)) {                                  /* walk */
        int landed = b3w_gravity_move(o, 0x1E) == 1;
        int wall = d3_move_facing(o, 1);
        if (!landed) return;
        o->timer = (o->timer - 1) & 0xFF;
        if (!o->timer) { d3_anim(0x06); set_st(o, 2); return; }
        if (wall) { d3_anim(0x03); o->vy = -0x49E; d3_face_player(o); return; }
        if (m[D3_SR_AID] != 0x05) d3_anim(0x05);
        return;
    }
    if (m[D3_SR_AID] == 0x06) {                       /* time stop: the pose loops once */
        if (!d3_anim_looped()) return;
        if ((int8_t)R(O_HP) > 0) d3_freeze(1);        /* flash_copy_explosion_oam: stars, player state $07 */
        d3_anim(0x02);
        d3_face_player(o); d3_hflip(o);
        return;
    }
    if (--m[D3_SR_V1]) return;
    m[D3_SR_V1] = 8;
    int s = d3_child(o, R_FLASH_SHOT, px(o->x) + x_off23(d3_face()), px(o->y));
    if (s >= 0) { en_set_speed(s, d3_face() & D3_FACE_R ? 0x800 : -0x800, 0); W(O_TIMER + s, 0); }
    o->timer = (o->timer + 1) & 0xFF;
    if (o->timer < 6) return;
    d3_anim(0x05); o->timer = 0x60; set_st(o, 1);
    d3_freeze(0);                                     /* player state 0 */
}
static void flash_shot(Obj *o)                        /* $A4 */
{
    d3_box(o, 0x8B, 0xA4);
    if (!o->timer) {
        o->timer = 1;
        int px_, py_; en_player_pos(&px_, &py_);
        if (d3_xdist(o, NULL) >= 0x18) {
            uint8_t r = rng(0, 1, 0, 1);              /* (carry set by the cmp #$18) */
            int8_t dy = (int8_t)b3w_rd(4, 0xA1A4u + (r & 0x0F));
            d3_homing(o, 0x800, px_, (px(o->y) + dy) & 0xFF);
        }
    }
    o->x += o->vx; o->y += o->vy;
    en_anim(o, 0x58, child_anim_t(), 1);
}

/* ---- Doc Wood ($A1) --------------------------------------------------------------------------- */
static void wood_shield(Obj *o)
{
    int s = d3_child(o, R_WOOD_SHIELD, px(o->x), px(o->y));
    if (s >= 0) { en_set_speed(s, d3_face() & D3_FACE_R ? 0x400 : -0x400, 0); W(O_TIMER + s, 0); }
}
void d3_wood(Obj *o, int touched)
{
    (void)touched;
    uint8_t *m = sr();
    switch (st_of(o)) {
    case 0:
        o->vy = -0x49E; set_st(o, 1); o->timer = 0x12; m[D3_SR_V3] = 0x60;
        wood_shield(o);
        return;
    case 1:
        o->timer = (o->timer - 1) & 0xFF;
        if (!o->timer) {
            o->timer = 0x12;
            int s = d3_child(o, R_WOOD_UP, px(o->x), px(o->y));
            (void)s;
            if (++m[D3_SR_V1] >= 4) { m[D3_SR_V1] = 0x2E; set_st(o, 2); }
        }
        d3_anim_force();
        return;
    case 2:
        if (--m[D3_SR_V1]) { d3_anim_force(); return; }
        for (int j = 0; j < 4; ++j) {
            int s = d3_child(o, R_WOOD_FALL, (px(o->x) & ~0xFF) + b3w_rd(4, 0xA449u + (unsigned)j), 0x20);
            if (s >= 0) { en_set_speed(s, 0x162, 0x162); W(O_TIMER + s, 0); W(O_AUX + s, 0); }
        }
        set_st(o, 3); m[D3_SR_V2] = 0x24;
        return;
    case 3:
        d3_anim_force();
        if (--m[D3_SR_V2]) return;
        m[D3_SR_V2] = 0x0F; set_st(o, 4);
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)     /* the shield (spawn_id $80): routine $3C, hitbox $8D */
            if (R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == (D3_CHILD | R_WOOD_SHIELD)) { W(O_TIMER + s, 1); break; }
        return;
    case 4:
        if (m[D3_SR_V2]) { m[D3_SR_V2]--; return; }
        d3_move_facing(o, 1);
        if (b3w_gravity_move(o, 0x1E) == 1) { o->vy = -0x49E; set_st(o, 5); d3_anim(0x1D); return; }
        if (m[D3_SR_AID] == 0x1D && d3_anim_looped()) d3_anim(0x03);
        return;
    case 5:
        if (m[D3_SR_AST] == 1) { m[D3_SR_AST] = 1; m[D3_SR_ATK] = 0; }
        if (--m[D3_SR_V3]) return;
        set_st(o, 1); m[D3_SR_V3] = 0x60;
        d3_face_player(o); d3_hflip(o);
        wood_shield(o);
        return;
    }
}
static void wood_child(Obj *o, int role)
{
    if (role == R_WOOD_SHIELD) {                      /* $A9 (rts) at Wood; released: $3C at 4.00 */
        if (!o->timer) { d3_box(o, 0xAD, 0xA9); }
        else { d3_box(o, 0x8D, 0x3C); o->x += o->vx; }
        en_anim(o, 0x1B, child_anim_t(), 1);
        return;
    }
    if (role == R_WOOD_UP) {                          /* $A5: up 4.00, gone above y 4; anim held */
        d3_box(o, 0x8B, 0xA5);
        o->y -= 0x400;
        if (px(o->y) < 4) { o->fate = 2; return; }
        en_anim_hold(o, 0x12, 0);
        return;
    }
    /* $A6 falling leaf: 1.38 px/f down and sideways, turning every 15 frames (starts left) */
    d3_box(o, 0x8B, 0xA6);
    if (!o->aux) { o->aux = 1; o->timer = 0x0F; o->phase &= ~RIGHTF; }
    o->x += (o->phase & RIGHTF) ? o->vx : -o->vx;
    o->y += o->vy;
    if (!--o->timer) { o->phase ^= RIGHTF; o->timer = 0x0F; }
    en_anim(o, 0x12, child_anim_t(), 1);
}

/* ---- Doc Crash ($A2) -------------------------------------------------------------------------- */
static void crash_jump(Obj *o, int carry)            /* crash_set_random_jump_vel */
{
    unsigned i = rng(0, 1, 1, carry) & 3u;
    o->vy = -0x788;
    o->vx = b3w_rd(4, 0xA5BDu + i) << 8 | b3w_rd(4, 0xA5B9u + i);   /* doc_crash_jump_x_velocity(_sub)_table */
}
static void crash_face_sprite(Obj *o)                 /* face the player with the sprite only */
{
    int f = d3_face();
    d3_face_player(o);
    if (d3_face() != f) o->right ^= 1;
    d3_set_face(f);
}
void d3_crash(Obj *o, int touched)
{
    (void)touched;
    uint8_t *m = sr();
    int st = st_of(o);
    if (st == 0) { o->vy = 0x55; st = 1; set_st(o, 1); d3_anim(0x05); m[D3_SR_V1] = 0x96; }
    if (!(st & 2)) {                                  /* walk between x $34 and $CC */
        int right = d3_face() & D3_FACE_R;
        b3w_move_x(o, right, o->vx, right ? 0x20 : 0x21);
        int x = px(o->x) & 0xFF;
        if (right ? x >= 0xCC : x < 0x34) d3_set_face(d3_face() ^ 3);
        int carry = b3w_gravity_move(o, 0x1E) == 1;
        if (!o->timer) {
            if (new_b()) { set_st(o, 2); crash_jump(o, carry); o->timer = 1; }
        } else if (!--m[D3_SR_V1]) { set_st(o, 2); crash_jump(o, carry); m[D3_SR_V1] = 0x96; }
        else if (new_b()) { set_st(o, 2); crash_jump(o, carry); }
        return;
    }
    int right = d3_face() & D3_FACE_R;                /* airborne */
    b3w_move_x(o, right, o->vx, right ? 0x20 : 0x21);
    crash_face_sprite(o);
    if (b3w_gravity_move(o, 0x1E) == 1) {
        set_st(o, 1); o->vy = 0x55; o->vx = 0x14C; m[D3_SR_V2] = 0; d3_anim(0x05);
        return;
    }
    if (m[D3_SR_AID] == 0x04) return;
    if (o->vy <= 0) { d3_anim(0x03); return; }        /* rising (MM3 yvel >= 0) */
    m[D3_SR_V2] = (uint8_t)d3_face();                 /* the apex: throw */
    d3_anim(0x04);
    crash_face_sprite(o);
    if (!d3_children(o, R_CRASH_BOMB)) {
        int s = d3_child(o, R_CRASH_BOMB, px(o->x) + x_off23(d3_face()), px(o->y));
        if (s >= 0) { W(O_TIMER + s, 0); W(O_AUX + s, (uint8_t)d3_face()); }
    }
    d3_set_face(m[D3_SR_V2]);
}
static void crash_bomb(Obj *o)                        /* $A7 */
{
    d3_box(o, 0x80, 0xA7);
    if (!(o->phase & 0x30)) {                         /* init: homing from x shifted -+24 by facing */
        int face = o->aux;
        o->timer = 0x1E; o->aux = 0;
        Obj c = *o;
        c.x += (int8_t)b3w_rd(4, 0xA6E3u + (face & D3_FACE_R)) * 256;   /* doc_crash_bomb_x_offset_table */
        int px_, py_; en_player_pos(&px_, &py_);
        d3_homing(&c, 0x400, px_, py_);
        o->vx = c.vx; o->vy = c.vy;
        o->phase |= 0x10;
    }
    if (!(o->phase & 0x20)) {                         /* flight */
        int hit = b3w_move_y(o, o->vy > 0, abs(o->vy), o->vy > 0 ? 0x12 : 0x13);
        if (!hit) {
            int right = o->vx > 0;
            hit = b3w_move_x(o, right, abs(o->vx), right ? 0x1E : 0x1F);
            o->right = !right;                        /* (MM3 clears hflip moving right) */
        }
        if (hit) { o->phase |= 0x20; o->aux = 0; en_anim(o, 0x0C, 0, 0); return; }
        en_anim(o, 0x0B, child_anim_t(), 1);
        return;
    }
    o->aux = (o->aux + 1) & 0xFF;                     /* blast: $0C once, then $0D, 30 frames in all */
    int l = en_anim_len(o, 0x0C);
    if (o->aux < l) en_anim(o, 0x0C, o->aux, 0);
    else en_anim(o, 0x0D, o->aux - l, 1);
    if (!--o->timer) o->fate = 2;                     /* (MM3: anim $59, routine $48) */
}

/* ---- Doc Metal ($A3) -------------------------------------------------------------------------- */
static void metal_jump_set(Obj *o, int carry)        /* metal_set_random_jump_vel */
{
    unsigned i = rng(0, 1, 1, carry) & 3u;                       /* tables at 04:$A83E */
    o->vy = -(b3w_rd(4, 0xA842u + i) << 8 | b3w_rd(4, 0xA83Eu + i));
    sr()[D3_SR_V1] = sr()[D3_SR_V2] = b3w_rd(4, 0xA846u + i);
}
static void metal_blade(Obj *o)
{
    int s = d3_child(o, R_METAL_BLADE, px(o->x) + x_off23(d3_face()), px(o->y));
    if (s >= 0) W(O_TIMER + s, 0);
}
void d3_metal(Obj *o, int touched)
{
    (void)touched;
    uint8_t *m = sr();
    int st = st_of(o);
    if (st == 0) { o->timer = 0xB4; m[D3_SR_V3] = 7; metal_jump_set(o, d3_entry_carry(o)); st = 1; set_st(o, 1); }
    if (st == 2) {                                    /* straight up; a blade + 7-frame hover while falling */
        if (m[D3_SR_AID] == 0x04 && --m[D3_SR_V3]) return;
        if (b3w_gravity_move(o, 0x1E) == 1) { metal_jump_set(o, 1); d3_anim(0x1D); set_st(o, 1); return; }
        d3_anim(0x03);
        if (o->vy <= 0) return;                       /* rising */
        if (--m[D3_SR_V1]) return;
        m[D3_SR_V1] = m[D3_SR_V2];
        metal_blade(o);
        d3_anim(0x04); m[D3_SR_V3] = 7;
        return;
    }
    if (st == 3) {                                    /* the leap over the player, no wall check */
        if (d3_anim_looped()) d3_anim(0x03);
        d3_move_facing(o, 0);
        if (b3w_gravity_move(o, 0x1E) == 1) {
            o->vy = -0x82A; d3_anim(0x1D);
            o->right = !(d3_face() & D3_FACE_R);
            d3_set_face(d3_face() ^ 3);
            set_st(o, 1);
            metal_jump_set(o, 1); m[D3_SR_V3] = 7;
            return;
        }
        if (o->vy <= 0 || !m[D3_SR_V2]) return;       /* falling, not thrown yet: one blade at the player */
        int f = d3_face();
        o->right = !(f & D3_FACE_R);
        d3_face_player(o);
        metal_blade(o);
        d3_anim(0x04); m[D3_SR_V2] = 0;
        d3_set_face(f);
        return;
    }
    d3_anim_force();                                  /* state 1: stand */
    if (d3_xdist(o, NULL) < 0x28) { o->vy = -0x82A; set_st(o, 3); return; }
    o->timer = (o->timer - 1) & 0xFF;
    if (!o->timer) { o->timer = 0xB4; set_st(o, 2); return; }
    if (new_b()) set_st(o, 2);
}
static void metal_blade_ai(Obj *o)                    /* $A8: aimed once at 4.00 */
{
    d3_box(o, 0x80, 0xA8);
    if (!o->timer) { o->timer = 1; int px_, py_; en_player_pos(&px_, &py_); d3_homing(o, 0x400, px_, py_); }
    o->x += o->vx; o->y += o->vy;
    en_anim(o, 0x0E, child_anim_t(), 1);
}

void d3_child_a(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    int role = o->phase & 0x0F;
    switch (role) {
    case R_FLASH_SHOT: flash_shot(o); break;
    case R_WOOD_SHIELD: case R_WOOD_UP: case R_WOOD_FALL: wood_child(o, role); break;
    case R_CRASH_BOMB: crash_bomb(o); break;
    case R_METAL_BLADE: metal_blade_ai(o); break;
    default: o->fate = 2; break;
    }
}
