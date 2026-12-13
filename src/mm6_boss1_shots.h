/* Mega Man 1 Robot Masters (mm6_boss1_fire.c / _elec.c / _guts.c): MM1's boss helpers and its
 * simple-entity pass for the projectiles, shared by those files (static functions only).
 * Conventions: mm6_enemies_ai.h (MM1 section); MM1 code: tools/crossover/mm1/MM1_BOSSES.md and
 * the mm1-plasticsmoke disassembly (fixed bank 7:EDC2-EF36, bank 5 entity_pass 05:$98EA).
 * Every MM1 table is read from the MM1 PRG at run time (en1_rd); none is copied here.
 *
 * Body RAM (slot 8; MM1 slot 1):
 *   phase = seq_step $3E (bits 0-4, 0 = not started) | B1_CTL (the anim was set with anim_ctrl $1F)
 *           | B1_DIR ($43 bit 6: the direction boss_walk moves him; Obj.right is $0421 bit 6, the
 *           sprite facing, which boss_face_player sets on its own)
 *   timer = frames since the anim ($0401) was set (MM1 advances its anim once a frame in the draw)
 *   aux   = $44 (Fire: stance timer; Elec / Guts: projectiles out)
 *   vx    = bits 0-9 x speed $04C1/$04E1 (8.8 magnitude), 10-12 the anim (index in the boss's anim
 *           list), 13-14 Elec Man's position index ($43 bits 0-3)
 *   vy    = y speed (MM6 sign: MM1 yvel negated)
 * Projectile RAM (any other slot of the boss's kind):
 *   phase = $80 | MM1 flags bits 0-4 (bit 0 tile collision, bit 1 contact, bit 3 one-shot anim,
 *           bit 4 gravity); Obj.right = flags bit 6. $C0 = a helper object of the file's own.
 *   aux = MM1 anim id; timer = MM1 anim_frame (hi nibble state, lo nibble tick); vx = x speed
 *   (magnitude, along the facing); vy = y speed. */
#ifndef MM6_BOSS1_SHOTS_H
#define MM6_BOSS1_SHOTS_H
#include "mm6_enemies_ai.h"
#include "mm6_music.h"
#include <stdlib.h>

#define B1_CTL 0x20
#define B1_DIR 0x40
#define P1_MARK 0x80
#define P1_HELPER 0xC0
enum { F1_TILE = 0x01, F1_CONTACT = 0x02, F1_ONESHOT = 0x08, F1_GRAVITY = 0x10 };
enum { R1_DONE = 0, R1_OFFSCREEN = 1, R1_WALL = 3, R1_VERT = 4 };   /* entity_reaction reasons ($53) */

typedef struct { int seq, ctl, dir, spd, anim, pat; } B1;

static inline int b1_find_anim(const uint8_t *anims, int n, int a)
{
    for (int i = 0; i < n; ++i) if (anims[i] == a) return i;
    return 0;
}
static inline void b1_load(const Obj *o, B1 *b, const uint8_t *anims)
{
    b->seq = o->phase & 0x1F; b->ctl = (o->phase & B1_CTL) != 0; b->dir = (o->phase & B1_DIR) != 0;
    b->spd = o->vx & 0x3FF; b->anim = anims[(o->vx >> 10) & 7]; b->pat = (o->vx >> 13) & 3;
}
static inline void b1_save(Obj *o, const B1 *b, const uint8_t *anims, int n)
{
    o->phase = (b->seq & 0x1F) | (b->ctl ? B1_CTL : 0) | (b->dir ? B1_DIR : 0);
    o->vx = (b->spd & 0x3FF) | b1_find_anim(anims, n, b->anim) << 10 | (b->pat & 3) << 13;
}

/* MM1 x pixels are the low byte of the world x (the boss room is one screen) */
static inline int b1_px(int32_t x) { return px(x) & 0xFF; }
static inline int b1_player_x(void) { int x, y; en_player_pos(&x, &y); return x & 0xFF; }
static inline int b1_player_y(void) { int x, y; en_player_pos(&x, &y); return y & 0xFF; }
/* boss_face_player 7:EDD5 (the x pixels only): faces from x toward tx, returns |tx - x| */
static inline int b1_face_x(Obj *o, int x, int tx)
{
    int d = (tx - x) & 0xFF;
    if (tx >= x) { o->right = 1; return d; }
    o->right = 0;
    return (-(tx - x)) & 0xFF;
}
static inline int b1_face(Obj *o) { return b1_face_x(o, b1_px(o->x), b1_player_x()); }
/* boss_update_facing 7:EDC2: face the player, $43 bit 6 = the facing */
static inline void b1_update_facing(Obj *o, B1 *b) { b1_face(o); b->dir = o->right; }

/* MM1 per-anim half-sizes (7:FAB5 / 7:FB83: the probes and the touch box) */
static inline int b1_hw(int anim) { return en1_rd(7, 0xFAB5u + (unsigned)anim); }
static inline int b1_hh(int anim) { return en1_rd(7, 0xFB83u + (unsigned)anim); }

/* boss_walk_no_face 7:EDFB: x by the speed along $43, then vertical_collision with gravity
 * (the boss's flags $17); EN1_WALL ($2A) / EN1_LANDED ($2B: landed or the ceiling) */
static inline int b1_walk(Obj *o, B1 *b)
{
    int keep_right = o->right, keep_vx = o->vx;
    int32_t keep_y = o->y;
    o->right = b->dir; o->vx = b->spd;
    int r = en1_motion(o, EN1_F_TILE | EN1_F_GRAVITY, b1_hw(b->anim), b1_hh(b->anim));
    if (r & EN1_GONE) { o->fate = 0; o->y = keep_y; r = (r & ~EN1_GONE) | EN1_LANDED; }   /* never despawn the boss */
    o->right = keep_right; o->vx = keep_vx;
    return r;
}
/* boss_walk_tick 7:EDF8: face the player, then walk */
static inline int b1_walk_tick(Obj *o, B1 *b) { b1_face(o); return b1_walk(o, b); }

/* the anim $0401: fresh = $0441 cleared (here the frame count); ctl: 1 = anim_ctrl $0641 = $1F
 * (the next anim id is drawn for 15 frames, its low nibble counting down), 0 = $0641 cleared,
 * B1_KEEP = $0641 untouched (still running: the frame count goes on, so it ends as in MM1) */
#define B1_KEEP (-1)
static inline int b1_ctl_on(const Obj *o, const B1 *b) { return b->ctl && o->timer < 15; }
static inline void b1_anim(Obj *o, B1 *b, int a, int fresh, int ctl)
{
    if (ctl == B1_KEEP) {
        if (b1_ctl_on(o, b)) { b->anim = a; return; }
        ctl = 0;
    }
    if (fresh || a != b->anim) o->timer = 0;
    b->anim = a; b->ctl = ctl;
}
/* the draw (7:D16E): anim + the anim_ctrl variant; hitbox by the anim; the frame count goes on */
static inline void b1_show(Obj *o, const B1 *b)
{
    int a = b->anim + (b1_ctl_on(o, b) ? 1 : 0);
    en_anim(o, a, o->timer, 1);
    o->hitbox = (uint8_t)en_hitbox(2 * b1_hw(b->anim), 2 * b1_hh(b->anim));
    if (o->timer < 255) o->timer++;
}

/* ---- projectiles ---------------------------------------------------------------- */
static inline int b1_is_boss_kind(int s) { return R(O_TYPE + s) && R(O_TYPE + s) == R(O_TYPE + 8); }
static inline int b1_body_alive(void)
{
    return R(O_TYPE + 8) && R(O_BANK + 8) == 0x39 && !(R(O_PHASE + 8) & P1_MARK) && R(O_HP + 8) != 0xFF;
}
static inline int b1_is_proj(int s) { return s != 8 && b1_is_boss_kind(s) && (R(O_PHASE + s) & 0xC0) == P1_MARK; }
/* find_entity_by_anim 7:C586 (from slot `from`, ascending): a live projectile with anim a */
static inline int b1_find(int a, int from)
{
    for (int s = from < FIRST_SLOT ? FIRST_SLOT : from; s <= LAST_SLOT; ++s)
        if (b1_is_proj(s) && R(O_AUX + s) == a) return s;
    return -1;
}
static inline void b1_kill(int s) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF); }
/* the body's $44 (DEC $44 from a projectile's reaction) */
static inline void b1_dec44(void) { if (b1_body_alive()) W(O_AUX + 8, R(O_AUX + 8) - 1); }

/* entity_xspeed_by_anim 7:C53D: bank 6 $8644 (7 anims) -> row $864A -> packed $863A (hi sub, lo px) */
static inline int b1_xspeed(int anim)
{
    int row = 0;
    for (int i = 6; i >= 0; --i) if (en1_rd(6, 0x8644u + (unsigned)i) == anim) { row = en1_rd(6, 0x864Au + (unsigned)i); break; }
    int v = en1_rd(6, 0x863Au + (unsigned)row);
    return (v & 0x0F) << 8 | (v & 0xF0);
}
static inline void b1_pwrite(int s, int flags, int anim, int frame, int right, int vx, int vy)
{
    W(O_PHASE + s, P1_MARK | (flags & 0x1F)); W(O_AUX + s, anim); W(O_TIMER + s, frame);
    W(O_FLAGS + s, (R(O_FLAGS + s) & ~0x40) | (right ? 0x40 : 0));
    en_set_speed(s, vx, vy);
    W(O_XSUB + s, 0); W(O_YSUB + s, 0);
}
/* spawn_boss_projectile_at 7:EE27: record rec (7:EE98, 7 bytes: anim, flags, frame, yvel sub/px,
 * dy, dx) into slot s at x / y (the boss's position, or what the caller put in its place),
 * facing `right` ($0421 bit 6); the x speed by the anim */
static inline void b1_pinit(int s, int rec, int x, int y, int right)
{
    unsigned a = 0xEE98u + 7u * (unsigned)rec;
    int anim = en1_rd(7, a), flags = en1_rd(7, a + 1), frame = en1_rd(7, a + 2);
    int yv = (int16_t)(en1_rd(7, a + 3) | en1_rd(7, a + 4) << 8);
    int dy = (int8_t)en1_rd(7, a + 5), dx = (int8_t)en1_rd(7, a + 6);
    int nx = right ? x + dx : x - dx;
    W(O_XPAGE + s, nx >> 8); W(O_X + s, nx); W(O_YPAGE + s, 0); W(O_Y + s, (y + dy) & 0xFF);
    b1_pwrite(s, flags, anim, frame, right, b1_xspeed(anim), -yv);
}
/* spawn_boss_projectile 7:EE17: a free slot (find_free_slot from $10), -1 = none (carry set) */
static inline int b1_spawn(const Obj *o, int rec, int x, int y, int right)
{
    int s = en_spawn(o->stage, o->kd->type, x, y, right);
    if (s >= 0) b1_pinit(s, rec, x, y, right);
    return s;
}

/* one frame of a projectile: MM1's simple-entity pass (05:$98EA) then the draw's anim step
 * (7:D2F8). react(o, reason) is the anim's reaction (05:$99BB); it may change the anim (aux),
 * speeds and flags, or delete the object (fate 2). Returns 0 when deleted. */
typedef void (*B1React)(Obj *o, int reason);
static inline void b1_proj_draw(Obj *o)
{
    int anim = o->aux, fr = o->timer;
    en_anim_hold(o, anim, fr >> 4);
    unsigned dir = 0x8186u + 2u * (unsigned)anim;
    unsigned ptr = en1_rd(6, dir) | (unsigned)en1_rd(6, dir + 1) << 8;
    int hdr = en1_rd(6, ptr), rate = hdr & 0x0F, last = hdr & 0xF0;
    if ((fr & 0x0F) < rate) fr++;
    else fr = (fr & 0xF0) >= last ? 0 : (fr & 0xF0) + 0x10;
    o->timer = fr;
}
static inline int b1_proj(Obj *o, B1React react)
{
    W(O_INBOX + o->slot, 0);
    if (!b1_body_alive()) { o->fate = 2; return 0; }
    int flags = o->phase & 0x1F, reason = -1;
    if ((flags & F1_ONESHOT) && o->timer == 0) reason = R1_DONE;
    else {
        int hw = b1_hw(o->aux), hh = b1_hh(o->aux), wall = 0;
        /* move_right / move_left: the wall probe with flags bit 0 */
        int32_t nx = o->right ? o->x + o->vx : o->x - o->vx;
        if (flags & F1_TILE) {
            int y = px(o->y), e = o->right ? px(nx) + hw : px(nx) - hw;
            if (en1_class(o->stage, e, y) == 1) {
                int ex = o->right ? (e & ~15) - hw : (e & ~15) + 16 + hw;
                nx = (int32_t)ex << 8 | (nx & 0xFF);
                wall = 1;
            }
        }
        o->x = nx;
        int sx = px(o->x) - CAM_X;
        if (sx < 0 || sx > 255) reason = R1_OFFSCREEN;
        else if (wall) reason = R1_WALL;
        else {
            /* floaters step y only; the others vertical_collision (tile probes with bit 0, gravity
             * with bit 4); landing, a ceiling or the screen edge = reason 4 */
            int vx = o->vx, f1 = (flags & F1_TILE ? EN1_F_TILE : 0) | (flags & F1_GRAVITY ? EN1_F_GRAVITY : 0);
            int32_t y0 = o->y;
            o->vx = 0;
            int r = en1_motion(o, f1, hw, hh);
            o->vx = vx;
            if (r & EN1_GONE) { o->fate = 0; o->y = y0 + o->vy; reason = R1_VERT; }
            else if (r & EN1_LANDED) reason = R1_VERT;
        }
    }
    if (reason >= 0) react(o, reason);
    if (o->fate) return 0;
    flags = o->phase & 0x1F;
    o->cls = (flags & F1_CONTACT) ? (uint8_t)(0xD0 | en1_rd(7, 0xFEBBu + (unsigned)(o->kd->type - 0x80))   /* [B1c] $FEBB[game_mode] (refights) */) : 0;
    o->hitbox = (uint8_t)en_hitbox(2 * b1_hw(o->aux), 2 * b1_hh(o->aux));
    o->hp = 0;
    b1_proj_draw(o);
    return 1;
}
#endif
