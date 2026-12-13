/* [B1b] Mega Man 1's Copy Robot's own weapon mimics (see mm6_wpnfoe1.h). MM1 code (mm1-plasticsmoke):
 * copy_fire_mimic + its table 7:$EC2B (fixed_game_modes.asm), spawn_entity_of_type 7:$F663, find_free_slot 7:$C576,
 * find_entity_by_type 7:$F516, load_velocity_row 7:$F533 (rows 7:$F54C), spawn_boss_projectile 7:$EE17, the bank-5
 * entity pass 05:$98EA: ai_mimic_cutter 05:$BC01, ai_motion_only, ai_mimic_bomb 05:$BCA5 (ring_burst_12way with
 * spread_shot_spawn 7:$F86C, tables 7:$F88A-$F8BA), ai_brief_flash (type $28), ai_mimic_shield 05:$BCC8 (orbit
 * tables 05:$A4FA / $A502 / $A50A), motion_tick 05:$BE49, the beam pieces' react_pickup 05:$99C8 (as Elec Man's,
 * mm6_boss1_elec.c), player_contact_service 05:$A18B (contact in a fight: F:$FEBB[7]). Every table is read from
 * the player's MM1 ROM at run time (en1_rd / b1w_rd).
 *
 * Objects: children of the Copy Robot's kind (spawned as its type, O_INDEX $FF), told apart by phase:
 *   phase $D0 | kind (1 cutter $33, 2 Ice $34, 3 bomb $35, 4 Fire shot $36, 5 Fire shield $37, 6 bomb ring $28),
 *   | $08 once mm6_wpnfoe1_frame has run it. For these (MM1 anim $FF entities): timer = anim_ctrl $0640, aux =
 *   anim_frame $0440 (hi nibble state, lo tick: the draw shows the state, then MM1's renderer step by the type's
 *   header 06:$8770[type]), vx = xvel (magnitude along the facing), vy = -yvel, right = flags bit 6; hp: the
 *   cutter's frames of homing (MM1's shared ramps $48/$49 = 2.88 + 0.08 n and the throw kick $A8/$A9 = 2.80 -
 *   0.20 n, floor 0, both derived from it: no player RAM), the bomb's own $49 (the bounce counter, set to 3 on its
 *   first frame: the kind's init sets hp). Hit boxes / probes by type (F:$FB38 / $FC06); contact F:$FEBB[7] (4)
 *   where MM1's flags have bit 1 (not the bomb). A slot keeps its subpixels when a mimic leaves it, and a new one
 *   in a free slot takes them (MM1 copies only the pixels). The Thunder Beam pieces: phase $A0 | $10 once framed |
 *   the record's flags (b1_proj's bits), mm6_boss1_shots.h's projectile layout run through b1_proj (aux = anim,
 *   timer = anim_frame).
 * Order: MM1 runs the copy's handler, then the entity pass (slots up from $10, a new mimic the same frame). The
 *   copy calls mm6_wpnfoe1_frame at the end of its body for that pass; a mimic's own turn in MM6's loop then only
 *   keeps it (see mm6_wpnfoe1.h). */
#include "mm6_wpnfoe1.h"
#include "mm6_boss1_shots.h"
#include "mm6_boss1w.h"
#include "mm6_enemies1x.h"
#include "cyc_ring.h"

/* phase tags: $D1-$D6 = PH | FRAMED? | kind, the beam pieces $A0-$BF = BPH | BFRAMED? | the record's flags (b1_proj's
 * bits, read from the record once at the spawn); FRAMED = run by mm6_wpnfoe1_frame. (Not the copy's $80-$9F pellet,
 * $C1-$C3 / $C8-$CF, nor the death's $E1-$E3 / orb $FF.) */
enum { COPY = MM6_EN1X_COPY, MODE = 7, PH = 0xD0, FRAMED = 0x08, KMASK = 0x07, BPH = 0xA0, BFRAMED = 0x10, BFLAGS = 0x0F };
enum { K_CUTTER = 1, K_ICE, K_BOMB, K_FIRE, K_SHIELD, K_RING, K_BEAM };
enum { T_CUTTER = 0x33, T_ICE = 0x34, T_BOMB = 0x35, T_FIRE = 0x36, T_SHIELD = 0x37, T_RING = 0x28 };
enum { A_ORB = 0x5F };                                            /* the ring's frames (see draw) */

static int type_of(int k)
{
    switch (k) {
    case K_CUTTER: return T_CUTTER;
    case K_ICE: return T_ICE;
    case K_BOMB: return T_BOMB;
    case K_FIRE: return T_FIRE;
    case K_SHIELD: return T_SHIELD;
    case K_RING: return T_RING;
    }
    return 0;
}
static int mine(int s) { return s != 8 && R(O_TYPE + s) && R(O_INDEX + s) == 0xFF && en_slot_kind(s) == COPY; }

/* ---- MM1 helpers ---------------------------------------------------------------- */
static int boss_x(void) { return R(O_XPAGE + 8) << 8 | R(O_X + 8); }   /* $0461:$0481 */
static int boss_y(void) { return R(O_Y + 8); }                          /* $0601 */
static int hw_of(int t) { return en1_rd(7, 0xFB38u + (unsigned)t); }
static int hh_of(int t) { return en1_rd(7, 0xFC06u + (unsigned)t); }
static void row_into(int s, int row)                             /* load_velocity_row into slot s */
{
    int yv, xv;
    en1_row_raw(row, &yv, &xv);
    en_set_speed(s, xv, -yv);
}
/* en_spawn keeping the slot's old subpixels: MM1's init_entity_slot / spread_shot_spawn copy only the pixels, the
 * new entity keeps what the slot's last one left (MM1 slots up from $10 = MM6 slots down from $15, as en_spawn) */
static int spawn_keep(int stage, int x, int y, int right)
{
    int f = -1;
    for (int s = LAST_SLOT; s >= FIRST_SLOT && f < 0; --s) if (!R(O_TYPE + s)) f = s;
    int xs = f < 0 ? 0 : R(O_XSUB + f), ys = f < 0 ? 0 : R(O_YSUB + f);
    int s = en_spawn(stage, (uint8_t)COPY, x, y, right);
    if (s >= 0 && s == f) { W(O_XSUB + s, xs); W(O_YSUB + s, ys); }
    return s;
}
/* spawn_entity_of_type from $2F = 1 (the copy): its place and facing, flags facing | $02, hp 20, counters 0 */
static int spawn_typed(const Obj *c, int k)
{
    int s = spawn_keep(c->stage, px(c->x), px(c->y) & 0xFF, c->right);
    if (s < 0) return -1;
    W(O_PHASE + s, PH | k); W(O_TIMER + s, 0); W(O_AUX + s, 0); W(O_HP + s, 0); W(O_CLASS + s, 0);
    return s;
}
/* motion_tick (05:$BE49) after the damage step (the mimics are never shootable): x by xvel along the facing,
 * off the camera's screen = gone; then the vertical step (floater: y only, the screen edge = gone; walker:
 * vertical_collision); EN1_* bits; fate 2 when gone */
static int motion(Obj *o, int flags, int t)
{
    int32_t y0 = o->y, vy0 = o->vy;
    int r = en1_motion(o, flags, hw_of(t), hh_of(t));
    int sx = px(o->x) - CAM_X;
    if (sx < 0 || sx > 255) { o->y = y0; o->vy = vy0; o->fate = 2; return r | EN1_GONE; }   /* (before the y step) */
    return r;
}
/* fraction_divide 7:F94C (the divisor's low byte reads $4F, zero: dhi << 8; 0 gives $FFFF) */
static unsigned frac(int a, int dhi)
{
    uint32_t chain = (uint32_t)(a & 0xFF) << 16;
    unsigned d = (unsigned)(dhi & 0xFF) << 8;
    for (int i = 0; i < 16; ++i) {
        chain <<= 1;
        unsigned top = chain >> 16;
        if (top >= d) chain = (uint32_t)(top - d) << 16 | (chain & 0xFFFF) | 1;
    }
    return chain & 0xFFFF;
}
/* proportional_velocity 7:F8C6: adx = temp_02, *dy = temp_03 with the carry; out x speed, MM1 yvel; *dy after */
static void aim(int adx, int *dy, int carry, int speed, int *xv, int *yv)
{
    int t3 = *dy & 0xFF;
    if (!carry) t3 ^= 0xFF;
    unsigned x, y;
    if (adx < t3) { y = (unsigned)speed & 0xFFFF; x = frac(adx, (int)(frac(t3, speed >> 8) >> 8)); }
    else { x = (unsigned)speed & 0xFFFF; y = frac(t3, (int)(frac(adx, speed >> 8) >> 8)); }
    if (!carry) y = (0x10000u - y) & 0xFFFF;
    *xv = (int)x; *yv = (int16_t)y; *dy = t3;
}
/* MM1's renderer step of an anim-$FF entity (06:$8770[type]: header = last state << 4 | rate) */
static int anim_step(int fr, int t)
{
    unsigned p = en1_rd(6, 0x8770u + 2u * (unsigned)t) | (unsigned)en1_rd(6, 0x8771u + 2u * (unsigned)t) << 8;
    int h = en1_rd(6, p), rate = h & 0x0F, last = h & 0xF0;
    if ((fr & 0x0F) < rate) return fr + 1;
    return (fr & 0xF0) >= last ? 0 : (fr & 0xF0) + 0x10;
}
/* The draw: the type's frame (anim id = the type in the copy's kind, MM1's type-path list); the ring ($28) shows
 * the death orb's anim $5F, whose first four frames are type $28's four (the same records); nothing when the
 * kind has no such anim */
static void draw(Obj *o, int t)
{
    int id = t == T_RING ? A_ORB : t, st = (o->aux & 0xFF) >> 4;
    if (en_anim_frames(o, id) > st) { o->hidden = 0; en_anim_hold(o, id, st); }
    else o->hidden = 1;
    o->aux = anim_step(o->aux & 0xFF, t);
}
static void contact(Obj *o, int t, int on)
{
    o->cls = on ? (uint8_t)(0xD0 | (b1w_contact(MODE) & 0x0F)) : 0;
    o->hitbox = (uint8_t)en_hitbox(2 * hw_of(t), 2 * hh_of(t));
}

/* ---- the typed mimics ------------------------------------------------------------ */
/* ai_mimic_cutter: rises for $2A frames (yvel - 0.1A), then homes on the copy's place */
static void cutter(Obj *o)
{
    if (o->timer < 0x2A) {
        o->timer++;
        o->vy += 0x1A;
        motion(o, 0, T_CUTTER);
        return;
    }
    if (o->timer == 0x2A) { o->timer = 0x2B; o->hp = 0; }          /* the turn: $48 = $A8 = 2.80 */
    int n = o->hp & 0xFF;
    int speed = 0x288 + 8 * n;                                    /* $48 + 0.08 */
    /* player_dx_and_face with the copy's place in the player's: face the copy, |dx| */
    int cx = px(o->x), bx = boss_x();
    o->right = bx >= cx;
    int adx = (o->right ? bx - cx : cx - bx) & 0xFF;
    int cy = px(o->y) & 0xFF, by = boss_y();
    int dy = (cy - by) & 0xFF, xv, yv;
    aim(adx, &dy, cy >= by, speed, &xv, &yv);
    if (n < 255) o->hp = n + 1;
    if (dy < 0x0C && adx < 0x0C) { o->fate = 2; return; }        /* caught */
    int kick = 0x280 - 0x20 * n;                                  /* $A8 before this frame's decay */
    if (kick > 0) yv -= kick - 0x20;
    o->vx = xv; o->vy = -(int16_t)yv;
    motion(o, 0, T_CUTTER);
}
/* ring_burst_12way: twelve type-$28 shots (the first in the bomb's own slot), spread_shot_spawn's rows */
static void ring_one(int s, int dir, int x, int y, int framed)
{
    int xv = en1_rd(7, 0xF896u + (unsigned)dir) << 8 | en1_rd(7, 0xF88Au + (unsigned)dir);
    int yv = (int16_t)(en1_rd(7, 0xF8AEu + (unsigned)dir) << 8 | en1_rd(7, 0xF8A2u + (unsigned)dir));
    int fl = en1_rd(7, 0xF8BAu + (unsigned)dir);
    W(O_XPAGE + s, x >> 8); W(O_X + s, x); W(O_Y + s, y);
    W(O_FLAGS + s, (R(O_FLAGS + s) & ~0x40) | (fl & 0x40));
    W(O_PHASE + s, PH | framed | K_RING); W(O_TIMER + s, 0); W(O_AUX + s, 0x10); W(O_HP + s, 0);
    en_set_speed(s, xv, -yv);
}
static void burst(Obj *o)
{
    int x = px(o->x), y = px(o->y) & 0xFF;
    int dir = 0x0B;
    /* the bomb itself (its subpixels kept): flags, speeds, frame $10, counters 0 */
    int xv = en1_rd(7, 0xF896u + (unsigned)dir) << 8 | en1_rd(7, 0xF88Au + (unsigned)dir);
    int yv = (int16_t)(en1_rd(7, 0xF8AEu + (unsigned)dir) << 8 | en1_rd(7, 0xF8A2u + (unsigned)dir));
    o->right = (en1_rd(7, 0xF8BAu + (unsigned)dir) & 0x40) != 0;
    o->vx = xv; o->vy = -yv; o->aux = 0x10; o->timer = 0; o->hp = 0;
    o->phase = (o->phase & FRAMED) | PH | K_RING;
    for (dir = 0x0A; dir >= 0; --dir) {
        int s = spawn_keep(o->stage, x, y, 0);
        if (s < 0) break;
        ring_one(s, dir, x, y, o->phase & FRAMED);
    }
    mm6_music_mm1_sfx(0x12);
}
/* ai_mimic_bomb: the fuse (anim_ctrl $90), then the ring; bounces: yvel = $49.$49 ($49 - 1 after), xvel / 2 */
static void bomb(Obj *o)
{
    if (o->timer == 0x90) o->hp = 3;                              /* $49 = 3 (its first frame: the kind's init sets hp) */
    o->timer = (o->timer - 1) & 0xFF;
    if (!o->timer) { burst(o); return; }
    int r = motion(o, EN1_F_TILE | EN1_F_GRAVITY, T_BOMB);
    if (o->fate || !(r & EN1_LANDED)) return;
    int a = o->hp & 0xFF;
    if (a) o->hp = a - 1;
    o->vy = -(a << 8 | a);
    o->vx = (o->vx & 0xFFFF) >> 1;
}
/* ai_brief_flash: 14 frames */
static void ring(Obj *o)
{
    o->timer = (o->timer + 1) & 0xFF;
    if (o->timer == 0x0E) { o->fate = 2; return; }
    motion(o, 0, T_RING);
}
/* ai_mimic_shield: anim_ctrl counts down to the end; the place = the copy's + 05:$A4FA / $A502 / $A50A[ctrl & 7] */
static void shield(Obj *o)
{
    o->timer = (o->timer - 1) & 0xFF;
    if (!o->timer) { o->fate = 2; return; }
    unsigned i = (unsigned)o->timer & 7;
    int y = (boss_y() + en1_rd(5, 0xA4FAu + i)) & 0xFF;
    int x = (boss_x() + (en1_rd(5, 0xA502u + i) | en1_rd(5, 0xA50Au + i) << 8)) & 0xFFFF;
    o->x = (int32_t)x << 8 | (o->x & 0xFF);
    o->y = (int32_t)y << 8 | (o->y & 0xFF);
}

/* ---- the Thunder Beam pieces (react_pickup 05:$99C8 for anims $4C-$53, else react_default: gone) ---- */
enum { A_BEAM0 = 0x4C };
static void beam_react(Obj *o, int reason)
{
    int row = o->aux - A_BEAM0;
    if (row < 0 || row >= 8) { o->fate = 2; return; }
    if (reason == R1_DONE) {
        int sx = px(o->x) - CAM_X, sub = o->x & 0xFF, step = en1_rd(5, 0x9AF4u + (unsigned)row);
        if (o->right) { sub += 0x50; sx += step + (sub >> 8); sub &= 0xFF; }
        else sx -= step;
        if (sx >= 0 && sx <= 255) {
            o->x = (int32_t)(CAM_X + sx) << 8 | sub;
            o->y += (int32_t)(int8_t)en1_rd(5, 0x9AFCu + (unsigned)row) << 8;
            o->aux = en1_rd(5, 0x9B04u + (unsigned)row);
            return;
        }
    }
    b1_dec44();                                                   /* pickup_vanish_counter */
    o->fate = 2;
}
static void beam(Obj *o)
{
    int keep = o->phase;
    o->phase = P1_MARK | (keep & BFLAGS);                         /* (b1_proj's layout for the call) */
    int live = b1_proj(o, beam_react);
    o->phase = keep;
    if (live) o->hidden = en_anim_frames(o, o->aux) ? 0 : 1;
}

/* ---- the interface -------------------------------------------------------------- */
/* the slot mm6_wpnfoe1_frame is running now (call-scoped, -1 otherwise: no state across frames) */
static int s_frame_slot = -1;
static int tag_kind(int ph)
{
    if ((ph & 0xE0) == BPH) return K_BEAM;               /* (BPH | BFRAMED | flags) */
    return (ph & 0xF0) == PH && (ph & KMASK) >= K_CUTTER && (ph & KMASK) <= K_RING ? ph & KMASK : 0;
}
static int tag_framed(int ph) { return tag_kind(ph) == K_BEAM ? BFRAMED : FRAMED; }
static int has_art(const Obj *o, int k)
{
    if (k == K_BEAM) return en_anim_frames(o, o->aux & 0xFF) > 0;
    int t = type_of(k), id = t == T_RING ? A_ORB : t;
    return en_anim_frames(o, id) > ((o->aux & 0xFF) >> 4);
}
int mm6_wpnfoe1_shot(Obj *o)
{
    int k = tag_kind(o->phase);
    if (!k) return 0;
    W(O_INBOX + o->slot, 0);
    if (o->slot == s_frame_slot) o->phase |= tag_framed(o->phase);   /* MM1's entity pass, after the copy */
    else if (o->phase & tag_framed(o->phase)) { o->hidden = !has_art(o, k); return 1; }   /* (its turn: mm6_wpnfoe1_frame runs it) */
    /* else: the copy does not call mm6_wpnfoe1_frame: run here (before the copy's move) */
    if (k == K_BEAM) {
        beam(o);
        if (o->fate) { W(O_XSUB + o->slot, (uint8_t)o->x); W(O_YSUB + o->slot, (uint8_t)o->y); }
        return 1;
    }
    switch (k) {
    case K_CUTTER: cutter(o); break;
    case K_ICE: case K_FIRE: motion(o, 0, type_of(k)); break;    /* ai_motion_only */
    case K_BOMB: bomb(o); break;
    case K_SHIELD: shield(o); break;
    case K_RING: ring(o); break;
    }
    if (o->fate) {                                                /* (MM1 hides it: the slot keeps its subpixels) */
        W(O_XSUB + o->slot, (uint8_t)o->x); W(O_YSUB + o->slot, (uint8_t)o->y);
        return 1;
    }
    k = o->phase & KMASK;                                         /* (the bomb may be a ring shot now) */
    int t = type_of(k);
    contact(o, t, k != K_BOMB);
    draw(o, t);
    return 1;
}

/* MM1's entity pass for the mimics, after the copy's handler: the copy's place as it ends this frame, then each
 * mimic in MM1's slot order (MM1 slots up from $10 = MM6 slots down from $15; one spawned on the way into a
 * later slot runs this frame too, as in MM1) */
void mm6_wpnfoe1_frame(Obj *owner)
{
    if (!owner || owner->slot != 8) return;
    W(O_XPAGE + 8, (uint8_t)(owner->x >> 16)); W(O_X + 8, (uint8_t)(owner->x >> 8)); W(O_XSUB + 8, (uint8_t)owner->x);
    W(O_Y + 8, (uint8_t)(owner->y >> 8)); W(O_YSUB + 8, (uint8_t)owner->y);
    for (int s = LAST_SLOT; s > 8; --s) {
        if (!tag_kind(R(O_PHASE + s)) || !mine(s)) continue;
        s_frame_slot = s;
        en_run_now(s);
        s_frame_slot = -1;
    }
}

int mm6_wpnfoe1_live(int w)
{
    int k = w == 1 ? K_CUTTER : w == 3 ? K_BOMB : 0;
    if (!k) return 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (mine(s) && (R(O_PHASE + s) & ~FRAMED) == (PH | k)) return 1;
    return 0;
}

/* copy_fire_mimic for MM1 weapon w: 1 = fired (carry clear) */
static int beam_fire(Obj *o)                                      /* thunder_beam_shots */
{
    int x = px(o->x), y = px(o->y) & 0xFF;
    for (int rec = 7; rec < 0x10; ++rec) {
        if (rec == 0x0C) rec = 0x0E;                              /* (game_mode 7: + records $0E-$0F at speed 0) */
        int s = b1_spawn(o, rec, x, y, o->right);
        if (s < 0) return 0;
        int v = rec < 0x0C ? 0x150 : 0;
        W(O_VX + s, v >> 8); W(O_VXSUB + s, v);
        W(O_PHASE + s, BPH | (en1_rd(7, 0xEE99u + 7u * (unsigned)rec) & BFLAGS));
        if (rec < 0x0C) o->aux = (o->aux + 1) & 0xFF;             /* INC $44 */
    }
    return 1;
}
int mm6_wpnfoe1_fire(Obj *o, int w)
{
    int s;
    switch (w) {
    case 1:                                                       /* Rolling Cutter: $33, row $78 */
        if ((s = spawn_typed(o, K_CUTTER)) < 0) return 0;
        row_into(s, 0x78);
        return 1;
    case 2:                                                       /* Ice Slasher: $34, row $24 */
        if ((s = spawn_typed(o, K_ICE)) < 0) return 0;
        row_into(s, 0x24);
        return 1;
    case 3:                                                       /* Hyper Bomb: $35, $49 = 3, flags | $11, $90, row $7C */
        if ((s = spawn_typed(o, K_BOMB)) < 0) return 0;
        W(O_TIMER + s, 0x90);
        row_into(s, 0x7C);
        return 1;
    case 4:                                                       /* Fire Storm: $36 row $24, $37 anim_ctrl $20 row $08 */
        if ((s = spawn_typed(o, K_FIRE)) < 0) return 0;
        row_into(s, 0x24);
        if ((s = spawn_typed(o, K_SHIELD)) < 0) return 0;
        W(O_TIMER + s, 0x20);
        row_into(s, 0x08);
        return 1;
    case 5:
        return beam_fire(o);
    }
    return 0;
}

/* the anim-id-path anims the beam pieces show (records 7-$0B: $4C-$50, the zigzag's $51-$53 by 05:$9B04, records
 * $0E-$0F: $77 / $78), read from the ROM; for the copy's b1w_copy_anims */
static int add_id(uint8_t *ids, int n, int cap, int a)
{
    for (int i = 0; i < n; ++i) if (ids[i] == a) return n;
    if (n < cap) ids[n++] = (uint8_t)a;
    return n;
}
int mm6_wpnfoe1_anims(uint8_t *ids, int cap)
{
    int n = 0;
    for (int rec = 7; rec < 0x10; ++rec) {
        if (rec == 0x0C) rec = 0x0E;
        n = add_id(ids, n, cap, en1_rd(7, 0xEE98u + 7u * (unsigned)rec));
    }
    for (int i = 0; i < n; ++i)                                   /* (the zigzag's next anims, until closed) */
        if (ids[i] >= A_BEAM0 && ids[i] < A_BEAM0 + 8) n = add_id(ids, n, cap, en1_rd(5, 0x9B04u + (unsigned)(ids[i] - A_BEAM0)));
    return n;
}
