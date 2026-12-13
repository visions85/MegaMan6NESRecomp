/* Mega Man 1 Robot Masters Cut / Ice / Bomb Man (mm6_boss1_cut.c / _ice.c / _bomb.c): MM1's
 * boss helpers, anim engine and simple-entity pass for their projectiles (static functions
 * only, one copy per file). Conventions: mm6_enemies_ai.h (MM1 section); MM1 code:
 * tools/crossover/mm1/MM1_BOSSES.md and the mm1-plasticsmoke disassembly (fixed bank
 * 7:EDC2-EF36, 7:F8C6, 7:C5A0-C5D5, bank 5 05:$98EA-$9BC4, the draw 7:D16E / D2F8).
 * Every MM1 table is read from the MM1 PRG at run time (en1_rd); none is copied here.
 *
 * Body (slot 8; MM1 slot 1):
 *   phase = seq_step $3E (bits 0-4; 0 = the first frame after MM6's intro) | K_DIR ($43 bit 6:
 *           the direction boss_walk moves him; Obj.right is his sprite facing $0421 bit 6,
 *           which boss_face_player sets on its own) | K_NOGRAV (flags bit 4 clear: Ice Man)
 *   timer = anim_frame $0441 (hi nibble the anim state, lo nibble its tick), exactly as MM1's
 *   aux   = anim_ctrl $0641 (hi nibble: the variant added to the anim id; lo: frames left)
 *   vx    = x speed $04C1/$04E1 (8.8 magnitude), vy = y speed (MM1 yvel negated)
 *   en_stage_ram() bytes 8-11 (K_ANIM, K_44, K_3F, K_43): the anim id $0401 and the boss
 *   globals $44 / $3F / $43 bits 0-3 (MM1 zero page; set on the body's first frame).
 * Projectiles (every other slot of the boss's kind, MM1 slots $10+):
 *   phase = $80 | MM1 flags bits 0-4 (bit 0 tile collision, bit 1 contact, bit 3 one-shot anim,
 *   bit 4 gravity); Obj.right = flags bit 6; aux = the MM1 anim id; timer = its anim_frame;
 *   vx = x speed (magnitude along the facing), vy = y speed; hp = free for the file (Cut: the
 *   returning cutter's speed steps). */
#ifndef MM6_BOSS1_KIT_H
#define MM6_BOSS1_KIT_H
#include "mm6_enemies_ai.h"
#include "mm6_music.h"
#include "mm6_crossover.h"   /* [B1c] mm6x_mm1_stage */
#include <stdint.h>

#define K_DIR 0x40
#define K_NOGRAV 0x20
#define K_PROJ 0x80
enum { K_ANIM = 8, K_44 = 9, K_3F = 10, K_43 = 11 };   /* [B1c] were 10-13: 12-13 are mm6_boss1w.c's on the Wily stages (refights) */
enum { KF_TILE = 0x01, KF_CONTACT = 0x02, KF_ONESHOT = 0x08, KF_GRAVITY = 0x10 };
enum { KR_DONE = 0, KR_OFFSCREEN = 1, KR_WALL = 3, KR_VERT = 4 };   /* entity_reaction reasons ($53) */

static inline uint8_t *k_ram(void) { return en_stage_ram(); }
static inline int k_seq(const Obj *o) { return o->phase & 0x1F; }
static inline void k_set_seq(Obj *o, int s) { o->phase = (o->phase & ~0x1F) | (s & 0x1F); }
static inline int k_dir(const Obj *o) { return (o->phase & K_DIR) != 0; }
static inline void k_set_dir(Obj *o, int r) { o->phase = r ? o->phase | K_DIR : o->phase & ~K_DIR; }
static inline int k_anim(void) { return k_ram()[K_ANIM]; }
/* a new anim id $0401 (the caller clears $0441 / $0641 where MM1 does) */
static inline void k_set_anim(int a) { k_ram()[K_ANIM] = (uint8_t)a; }

/* MM1 per-anim half-sizes (7:FAB5 / 7:FB83: the tile probes and the touch box) */
static inline int k_hw(int anim) { return en1_rd(7, 0xFAB5u + (unsigned)anim); }
static inline int k_hh(int anim) { return en1_rd(7, 0xFB83u + (unsigned)anim); }
/* projectile record rec, byte i (7:EE98, 7 bytes: anim, flags, frame, yvel sub, yvel px, dy, dx) */
static inline int k_rec(int rec, int i) { return en1_rd(7, 0xEE98u + 7u * (unsigned)rec + (unsigned)i); }
/* a 16-bit table entry stored px, sub (Ice Man's) or sub, px */
static inline int k_pxsub(unsigned addr) { return en1_rd(7, addr) << 8 | en1_rd(7, addr + 1); }

/* MM1 x / y pixels are the low bytes of the world position (the boss room is one screen) */
static inline int k_x(const Obj *o) { return px(o->x) & 0xFF; }
static inline int k_y(const Obj *o) { return px(o->y) & 0xFF; }
static inline int k_player_x(void) { int x, y; en_player_pos(&x, &y); return x & 0xFF; }
static inline int k_player_y(void) { int x, y; en_player_pos(&x, &y); return y & 0xFF; }
/* MM1's "player anim $09" (in the air): MM6 player state $94 = 7 */
static inline int k_player_air(void) { return R(0x94) == 7; }
/* $0601 == ent_y_px: the boss level with the player */
static inline int k_level(const Obj *o) { return k_y(o) == k_player_y(); }

/* boss_face_player 7:EDD5 from x toward tx (x pixels only): sets the sprite facing, |dx| */
static inline int k_face_x(Obj *o, int tx)
{
    int x = k_x(o);
    if (tx >= x) { o->right = 1; return tx - x; }
    o->right = 0;
    return x - tx;
}
static inline int k_face(Obj *o) { return k_face_x(o, k_player_x()); }
/* boss_update_facing 7:EDC2: $43 bit 6 = the facing toward tx */
static inline void k_update_facing_x(Obj *o, int tx) { k_face_x(o, tx); k_set_dir(o, o->right); }
static inline void k_update_facing(Obj *o) { k_update_facing_x(o, k_player_x()); }

/* random_mod 7:C5A0 / rng_seed */
static inline int k_random(int n) { return en1_random(n); }
/* divide_16 7:C5AC: (hi:lo) / d, the 16-bit quotient (restoring division, 8-bit remainder) */
static inline int k_div16(int hi, int lo, int d)
{
    unsigned n = (unsigned)(hi & 0xFF) << 8 | (unsigned)(lo & 0xFF), r = 0;
    for (int i = 0; i < 16; ++i) {
        unsigned c = (n >> 15) & 1;
        n = (n << 1) & 0xFFFF;
        r = ((r << 1) | c) & 0xFF;
        if (r >= (unsigned)d) { r -= (unsigned)d; n |= 1; }
    }
    return (int)n;
}
/* fraction_divide 7:F94C + divide_24_16 7:C5D5: (a << 16) / divisor, 16-bit quotient. MM1 stores
 * the divisor's low byte to $11 but subtracts $4F, which nothing writes (zero after power-on):
 * the divisor is (dhi << 8) | $4F, so here dhi << 8. A zero divisor gives $FFFF as MM1's does. */
#define K_4F 0
static inline unsigned k_frac(int a, int dhi)
{
    uint32_t chain = (uint32_t)(a & 0xFF) << 16;
    unsigned d = (unsigned)(dhi & 0xFF) << 8 | K_4F;
    for (int i = 0; i < 16; ++i) {
        chain <<= 1;
        unsigned top = chain >> 16;
        if (top >= d) chain = (uint32_t)(top - d) << 16 | (chain & 0xFFFF) | 1;
    }
    return chain & 0xFFFF;
}
/* proportional_velocity 7:F8C6: adx = |dx| (temp_02), *dy = temp_03 with carry (set: the
 * target is above, temp_03 the positive difference; clear: temp_03 is one's-complemented, as
 * MM1 does, and the y speed negated). speed 8.8. Out: x speed (magnitude), MM1 yvel (+ = up);
 * *dy becomes MM1's temp_03 after the call. */
static inline void k_aim(int adx, int *dy, int carry, int speed, int *xv, int *yv)
{
    int t3 = *dy & 0xFF;
    if (!carry) t3 ^= 0xFF;
    unsigned x, y;
    if (adx < t3) { y = (unsigned)speed & 0xFFFF; x = k_frac(adx, (int)(k_frac(t3, speed >> 8) >> 8)); }
    else { x = (unsigned)speed & 0xFFFF; y = k_frac(t3, (int)(k_frac(adx, speed >> 8) >> 8)); }
    if (!carry) y = (0x10000u - y) & 0xFFFF;
    *xv = (int)x; *yv = (int16_t)y; *dy = t3;
}

/* boss_walk_no_face 7:EDFB: x by the speed along $43, position_writeback, vertical_collision
 * (the boss's flags $17: tile probes, gravity unless K_NOGRAV) with its anim's half-size.
 * EN1_WALL = $2A (the wall probe), EN1_LANDED = $2B (landed or the ceiling). */
static inline int k_walk(Obj *o)
{
    int keep = o->right;
    int32_t y0 = o->y;
    o->right = k_dir(o);
    int a = k_anim(), r = en1_motion(o, EN1_F_TILE | (o->phase & K_NOGRAV ? 0 : EN1_F_GRAVITY), k_hw(a), k_hh(a));
    if (r & EN1_GONE) { o->fate = 0; o->y = y0; r = (r & ~EN1_GONE) | EN1_LANDED; }   /* never despawn the boss */
    o->right = keep;
    return r;
}
/* boss_walk_tick 7:EDF8: face the player, then walk */
static inline int k_walk_tick(Obj *o) { k_face(o); return k_walk(o); }

/* the draw 7:D16E + advance_anim_counters 7:D2F8: anim_ctrl's variant, then its countdown,
 * then the state / tick step (each state lasts rate + 1 frames; wraps after the last) */
static inline int k_anim_hdr(int id)
{
    unsigned dir = 0x8186u + 2u * (unsigned)id;
    unsigned p = en1_rd(6, dir) | (unsigned)en1_rd(6, dir + 1) << 8;
    return en1_rd(6, p);
}
static inline int k_anim_step(int fr, int id)
{
    int h = k_anim_hdr(id), rate = h & 0x0F, last = h & 0xF0;
    if ((fr & 0x0F) < rate) return fr + 1;
    return (fr & 0xF0) >= last ? 0 : (fr & 0xF0) + 0x10;
}
static inline void k_body_draw(Obj *o)
{
    int a = k_anim(), id = a + (o->aux >> 4);
    en_anim_hold(o, id, o->timer >> 4);
    o->hitbox = (uint8_t)en_hitbox(2 * k_hw(a), 2 * k_hh(a));
    if (o->aux) o->aux = (o->aux & 0x0F) == 1 ? 0 : (o->aux - 1) & 0xFF;
    o->timer = k_anim_step(o->timer, id);
}

/* ---- projectiles ---------------------------------------------------------------- */
static inline int k_body_alive(void)
{
    return R(O_TYPE + 8) && R(O_BANK + 8) == 0x39 && !(R(O_PHASE + 8) & K_PROJ) && R(O_HP + 8) != 0xFF;
}
static inline int k_is_proj(int s, int type)
{
    return s != 8 && R(O_TYPE + s) == type && R(O_BANK + s) == 0x39 && (R(O_PHASE + s) & K_PROJ);
}
/* find_entity_by_anim 7:C586: a live projectile of the boss's kind with anim a, or -1 */
static inline int k_find(const Obj *o, int a)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (k_is_proj(s, R(O_TYPE + o->slot)) && R(O_AUX + s) == a) return s;
    return -1;
}
static inline void k_kill(int s) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF); }
static inline void k_write(int s, int flags, int anim, int frame, int right, int vx, int vy)
{
    W(O_PHASE + s, K_PROJ | (flags & 0x1F)); W(O_AUX + s, anim); W(O_TIMER + s, frame); W(O_HP + s, 0);
    W(O_FLAGS + s, (R(O_FLAGS + s) & ~0x40) | (right ? 0x40 : 0));
    en_set_speed(s, vx, vy);
}
/* entity_xspeed_by_anim 7:C53D: bank 6 $8644 (7 anims) -> row $864A -> packed $863A (hi sub, lo px) */
static inline int k_xspeed(int anim)
{
    int row = 0;
    for (int i = 6; i >= 0; --i) if (en1_rd(6, 0x8644u + (unsigned)i) == anim) { row = en1_rd(6, 0x864Au + (unsigned)i); break; }
    int v = en1_rd(6, 0x863Au + (unsigned)row);
    return (v & 0x0F) << 8 | (v & 0xF0);
}
/* spawn_boss_projectile 7:EE17: record rec at the boss's position + (+-dx, dy) by his sprite
 * facing ($0421 bit 6); a free slot or -1 (MM1: carry set) */
static inline int k_spawn(const Obj *o, int rec)
{
    int dy = (int8_t)k_rec(rec, 5), dx = k_rec(rec, 6);
    int x = px(o->x) + (o->right ? dx : -dx), y = (k_y(o) + dy) & 0xFF;
    int s = en_spawn(o->stage, o->kd->type, x, y, o->right);
    if (s < 0) return -1;
    int yv = (int16_t)(k_rec(rec, 3) | k_rec(rec, 4) << 8), a = k_rec(rec, 0);
    k_write(s, k_rec(rec, 1), a, k_rec(rec, 2), o->right, k_xspeed(a), -yv);
    return s;
}
/* the boss hit spark (7:C8B2 boss_apply_hit): anim $19 at the boss, raised by $C989[stage],
 * velocity row 8 then yvel sub $08, flags $08 (one-shot, facing left), anim_frame 1 */
static inline void k_spark(const Obj *o)
{
    int st = mm6x_mm1_stage(o->stage);                 /* [B1c] by current_stage (refights: 7 / 9) */
    if (st == 6 || st == 9) return;                    /* [B1c] MM1: no spark on Wily 1 / Wily 4 */
    int y = (k_y(o) - en1_rd(7, 0xC989u + (unsigned)st)) & 0xFF;
    int s = en_spawn(o->stage, o->kd->type, px(o->x), y, 0);
    if (s < 0) return;
    int yv, xv;
    en1_row_raw(8, &yv, &xv);
    yv = (yv & ~0xFF) | 0x08;
    k_write(s, 0x08, 0x19, 1, 0, xv, -yv);
}
/* en_boss_hits + MM1's spark on every hit (a 0-damage hit too: the iframes start) */
static inline int k_hits(Obj *o)
{
    uint8_t t0 = R(0x0640);
    int r = en_boss_hits(o);
    if (r == 2) return 2;
    if (!t0 && R(0x0640)) k_spark(o);
    return r;
}

/* one frame of a projectile: MM1's simple-entity pass (05:$98EA: the one-shot end, the move by
 * the facing with the wall probe, the screen check, the vertical step) then the draw's anim
 * step. react(o, reason) is the anim's reaction (05:$99BB): it may change the anim / flags /
 * speeds or delete the object (fate 2); NULL = the default one (despawn). 0 when deleted. */
typedef void (*KReact)(Obj *o, int reason);
static inline int k_proj(Obj *o, KReact react)
{
    W(O_INBOX + o->slot, 0);
    if (!k_body_alive()) { o->fate = 2; return 0; }
    int flags = o->phase & 0x1F, reason = -1;
    if ((flags & KF_ONESHOT) && o->timer == 0) reason = KR_DONE;
    else {
        int hw = k_hw(o->aux), hh = k_hh(o->aux), wall = 0;
        /* move_right / move_left; with flags bit 0 the wall probe (probe_tile_vertical: rows
         * y - hh and y + hh - 1, class 1), pushed out to the tile edge */
        int32_t nx = o->right ? o->x + o->vx : o->x - o->vx;
        if (flags & KF_TILE) {
            int y = px(o->y), e = o->right ? px(nx) + hw : px(nx) - hw;
            if (en1_class(o->stage, e, y - hh) == 1 || en1_class(o->stage, e, y + hh - 1) == 1) {
                int ex = o->right ? (e & ~15) - hw : (e & ~15) + 16 + hw;
                nx = (int32_t)ex << 8 | (nx & 0xFF);
                wall = 1;
            }
        }
        o->x = nx;
        int sx = px(o->x) - CAM_X;
        if (sx < 0 || sx > 255) reason = KR_OFFSCREEN;
        else if (wall) reason = KR_WALL;
        else {
            /* floaters: step_y_velocity only; the others vertical_collision (probes with bit 0,
             * gravity with bit 4); a landing, a ceiling or the screen edge = reason 4 */
            int vx = o->vx, f = (flags & KF_TILE ? EN1_F_TILE : 0) | (flags & KF_GRAVITY ? EN1_F_GRAVITY : 0);
            o->vx = 0;
            int r = en1_motion(o, f, hw, hh);
            o->vx = vx;
            if (r & EN1_GONE) { o->fate = 0; reason = KR_VERT; }
            else if (r & EN1_LANDED) reason = KR_VERT;
        }
    }
    if (reason >= 0) {
        if (react) react(o, reason);
        else o->fate = 2;                                  /* react_default: despawn */
    }
    if (o->fate) return 0;
    flags = o->phase & 0x1F;
    o->cls = (flags & KF_CONTACT) ? (uint8_t)(0xD0 | (en1_rd(7, 0xFEBBu + (unsigned)(o->kd->type - 0x80)) & 0x0F)) : 0;
    o->hitbox = (uint8_t)en_hitbox(2 * k_hw(o->aux), 2 * k_hh(o->aux));
    en_anim_hold(o, o->aux, o->timer >> 4);
    o->timer = k_anim_step(o->timer, o->aux);
    return 1;
}
#endif
