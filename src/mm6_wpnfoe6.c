/* [B1b] MM6's own weapons as a foe's shots (see mm6_wpnfoe6.h): C ports of MM6's shot AIs (bank $38) run as children
 * of the foe's kind. Every table is read from the MM6 ROM at run time (mm6_controls_prg); the numbers below that are
 * not tables are the AIs' immediates.
 *   role (phase $C8 + r)  MM6 type / AI                 the copy's version
 *   0 Yamato Spear        $81 9AC1 (mover 9AF7)          x 9B19 (6 px), y = the owner's + 9B13, drift 9B15 / 9B17
 *                                                        (MM6 alternates by energy parity: here by spears out)
 *   1 Wind Storm          $82 9B22                       x 9B7A (3 px), gravity $40 + terrain probes 9B7D (EC06),
 *                                                        gone at a wall
 *   2 Blizzard Attack     $83 9B8D -> 4 x $8E 9C07       pieces at 9BE9 / 9BF1, 10 frames still, then speed table 8
 *                                                        in direction 9BF9
 *   3 Flame Blast         $84 9C28 (ground 9C90)         x 8C3D, 2 frames level, then gravity $40; on a wall / floor
 *                                                        (D9CD probes 0,0 / 0,8) the pillar (anim $6B / $68, hitbox
 *                                                        $4A / $49, snapped DB4F / DB6D) for 30 frames
 *   4 Plant Barrier       $85 9D08 -> 4 x $8D 9D58       pairs $1D-$20 (E943) around the OWNER, direction 9D4E, speed
 *                                                        table 8 and the owner's move each frame, +1 every 2 frames
 *   5 Knight Crusher      $86 9DB1                       direction E1CD, table 8 for 20 frames, then turns toward
 *                                                        the OWNER every 2nd frame (ECFC) and is caught there (F712)
 *   6 Silver Tomahawk     $87 9E26                       x 8C3D, y speed 2.00 - 0.25 a frame (EEC9 table 2)
 *   7 Beat                $0D 9EB8                       from the screen's corner, hovers by the OWNER (F050), every
 *                                                        32 frames homes on Mega Man (ECFE / table $0A); after a hit
 *                                                        it flies away (MM6: energy spent)
 * Shots of the 8C43 weapons are placed on their first frame from the owner (offset pair 4, flip from its facing, sound
 * $23), as MM6's shot AIs do from Mega Man. Art: the type's header (anim, hitbox) and sprite bank (3A:85C9), the
 * frameset written as 3F:E522 does (Obj.fs = -1: the framework leaves it); MM6 animates it. Contact: class $D | dmg
 * (MM6's player check, enemy slots); when it hurts Mega Man (inbox $30, 38:8F72) the shot goes as MM6's would on a
 * target (8FDF class 1: dmg <= hp + 1), the barrier all at once (38:9034), Beat flies off. Gone off screen as E485
 * (not the barrier: hidden; not Beat), or when the player selects another weapon (MM6's menu clears slots 1-7).
 * Limits as 38:8582 / 857A / 85D9 / 85AE: 3 shots (Yamato, Wind, Flame), 2 (Knight, Tomahawk), Blizzard / Plant only
 * with none out, one Beat.
 * Per-child RAM: phase = $C8 + role, timer = frames run (first frame 0), hp = the owner's slot, aux = direction /
 * Flame's state, vx / vy = speeds (Plant: the owner's last x / y, Beat: vx = mode). The framework's first-frame init
 * is skipped (O_CONT_LO = 3 at the spawn, as init_obj leaves it), so class / hitbox / hp stay as written here. */
#include "mm6_wpnfoe6.h"
#include "mm6_weapons.h"

unsigned mm6_controls_prg(unsigned bank, unsigned address);   /* mm6_proto.h */
int wpn_solid(int x, int y);                                  /* mm6_weapons_ai.h */

enum { R_YAMATO, R_WIND, R_BLIZ, R_FLAME, R_PLANT, R_KNIGHT, R_TOMA, R_BEAT };
static const uint8_t k_type[8] = {0x81, 0x82, 0x8E, 0x84, 0x8D, 0x86, 0x87, 0x0D};   /* MM6 object types */
static const uint8_t k_wpn[8] = {1, 2, 3, 4, 5, 6, 7, 9};                            /* $0699 of each role */

static unsigned rom(unsigned bank, unsigned a) { return mm6_controls_prg(bank, a); }
static int s8(unsigned v) { return (int8_t)(uint8_t)v; }
static unsigned entry(int r) { return rom(0x3A, 0x82C9u + k_type[r]) | rom(0x3A, 0x83C9u + k_type[r]) << 8; }
static unsigned hdr(int r, int i) { return rom(0x38, entry(r) - 6u + (unsigned)i); }   /* EBD1: 0 anim, 3 hitbox */
static unsigned sbank(int r) { return rom(0x3A, 0x85C9u + (k_type[r] >> 4)); }

/* 3F:E522: anim id of the sprite bank on slot s (only when it changes) */
static void show_anim(Obj *o, unsigned bank, unsigned anim)
{
    int s = o->slot;
    unsigned p = rom(bank, 0x8600u + anim) | rom(bank, 0x8700u + anim) << 8;
    o->fs = -1;
    if (R(O_SPRBANK + s) == bank && R(O_ANIM_LO + s) == (p & 0xFF) && R(O_ANIM_HI + s) == p >> 8) return;
    W(O_SPRBANK + s, bank); W(O_ANIM_PAIR + s, 0xFE); W(O_ANIM_LO + s, p); W(O_ANIM_HI + s, p >> 8);
    W(O_ANIM_LEN + s, rom(p < 0xA000u ? bank : bank + 1, p) & 0x7F); W(O_ANIM_TIMER + s, 1);
}

static void mv(Obj *o, int dx, int dy) { o->x += dx; o->y += dy; }           /* E4D3: 8.8 signed */
static int16_t w16(unsigned hi, unsigned lo) { return (int16_t)((hi & 0xFF) << 8 | (lo & 0xFF)); }
/* E60E: speed table t in 16-direction d; returns the x px byte (ED) */
static int tbl_move(Obj *o, unsigned t, int d)
{
    unsigned b = rom(0x3F, 0xE646u + t) | rom(0x3F, 0xE655u + t) << 8, i = (unsigned)d & 15;
    unsigned ee = rom(0x3F, b + i), ed = rom(0x3F, b + i + 4), ec = rom(0x3F, b + i + 0x14), eb = rom(0x3F, b + i + 0x18);
    mv(o, w16(ed, eb), w16(ee, ec));
    return s8(ed);
}
/* ECA4: gravity g into vy (sub | 1 first, px capped at 7) */
static void gravity(Obj *o)
{
    int sub = ((o->vy & 0xFF) | 1) + 0x40, p = (uint8_t)(o->vy >> 8) + (sub >> 8);
    p &= 0xFF;
    if (p < 0x80 && p >= 8) p = 7;
    o->vy = w16((unsigned)p, (unsigned)sub);
}
static int offscr(const Obj *o)                                               /* E485 */
{
    int y = px(o->y), sx = px(o->x) - CAM_X;
    return y < 0 || y >= 0xF8 || sx < 4 || sx > 255;
}
/* D9CD: solid at the object + (dx, dy) (y clamped as D9CD); *lx / *ly = the probe point ($4D / $4E) */
static int probe(const Obj *o, int dx, int dy, int *lx, int *ly)
{
    int x = px(o->x) + dx, y = px(o->y) + dy;
    if (y < 0) y = 0; else if (y >= 0xF0) y = 0xE8;
    *lx = x; *ly = y;
    return wpn_solid(x, y);
}
static int snap(int v) { v &= 15; return v < 8 ? -(v + 1) : 16 - v; }        /* DB7C */
/* EC11 with the probe list at 38:pl: the move, then the side probes (wall: pushed out, 1 returned), the floor /
 * ceiling probes (pushed out, y speed stopped) */
static int move_probed(Obj *o, unsigned pl, int dx, int dy)
{
    int lx, ly, hit;
    mv(o, dx, dy);
    unsigned k = dx < 0 ? 4 : 0;
    hit = probe(o, s8(rom(0x38, pl + k)), s8(rom(0x38, pl + k + 1)), &lx, &ly);
    hit |= probe(o, s8(rom(0x38, pl + k + 2)), s8(rom(0x38, pl + k + 3)), &lx, &ly);
    if (hit) mv(o, snap(lx) * 256, 0);
    k = dy < 0 ? 12 : 8;
    int v = probe(o, s8(rom(0x38, pl + k)), s8(rom(0x38, pl + k + 1)), &lx, &ly);
    v |= probe(o, s8(rom(0x38, pl + k + 2)), s8(rom(0x38, pl + k + 3)), &lx, &ly);
    if (v) { mv(o, 0, snap(ly) * 256); o->vy = o->vy < 0 ? (o->vy & 0xFF) : 0; }
    return hit;
}
/* F8BD: the 16-direction from the object to (tx, ty) (x with its page, y one byte) */
static int dir_to(const Obj *o, int tx, int ty)
{
    int x = px(o->x), y = px(o->y) & 0xFF, n = 0, a, b;
    ty &= 0xFF;
    if (ty >= y) a = ty - y; else { a = y - ty; n = 4; }
    int dx = tx - x;
    b = dx >= 0 ? dx & 0xFF : (-dx) & 0xFF;
    if (dx < 0) n += 2;
    if (b < a) { int t = a; a = b; b = t; n++; }
    int f = 0, q = b >> 2;
    if (q < a) { f++; if ((q << 1) < a) f++; }
    return (int)rom(0x3F, 0xF923u + (unsigned)(n * 4 + f));
}
static void turn_to(Obj *o, int d)                                            /* ED01 */
{
    int k = (d - o->aux) & 15;
    if (k) o->aux += k < 8 ? 1 : -1;
    o->aux &= 15;
}
/* F726: the hitboxes h1 at (x1, y1) and h2 at (x2, y2) overlap */
static int overlap(int x1, int y1, int h1, int x2, int y2, int h2)
{
    int w = (int)((rom(0x3F, 0xF7DCu + (unsigned)h1) + rom(0x3F, 0xF7DCu + (unsigned)h2)) & 0xFF);
    int h = (int)((rom(0x3F, 0xF845u + (unsigned)h1) + rom(0x3F, 0xF845u + (unsigned)h2)) & 0xFF);
    int dx = x1 - x2, dy = y1 - y2;
    return (dx < 0 ? -dx : dx) <= w && (dy < 0 ? -dy : dy) < h;
}

/* ---- owner / children --------------------------------------------------------------------- */
static int is_child(int s, uint8_t type) { return R(O_TYPE + s) && en_slot_kind(s) == type && R(O_INDEX + s) == 0xFF && (R(O_PHASE + s) & 0xF8) == MM6_WPNFOE6_PH; }
static int owner_ok(const Obj *o)
{
    int w = o->hp & 0xFF;
    return w >= FIRST_SLOT && w <= LAST_SLOT && w != o->slot && R(O_TYPE + w) && en_slot_kind(w) == o->kd->type && !is_child(w, o->kd->type);
}
static int own_x(int w) { return R(O_XPAGE + w) << 8 | R(O_X + w); }
static int own_y(int w) { return R(O_Y + w); }
static int own_dir(int w) { return R(O_FLAGS + w) & 0x40 ? 1 : 2; }          /* MM6's $03CE: 1 right, 2 left */
/* the owner's live MM6-weapon children: all but Beat (n), Beat (*beat), role r (*nr) */
static int count(const Obj *ow, int r, int *beat, int *nr)
{
    int n = 0;
    *beat = *nr = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        if (!is_child(s, ow->kd->type) || R(O_HP + s) != ow->slot) continue;
        int cr = R(O_PHASE + s) & 7;
        if (cr == R_BEAT) ++*beat; else n++;
        if (cr == r) ++*nr;
    }
    return n;
}
static int spawn(Obj *ow, int r, int x, int y, int right, int dir, int dmg)
{
    int s = en_spawn(ow->stage, ow->kd->type, x, y, right);
    if (s < 0) return -1;
    W(O_PHASE + s, MM6_WPNFOE6_PH + r); W(O_TIMER + s, 0); W(O_AUX + s, dir); W(O_HP + s, ow->slot);
    W(O_CLASS + s, 0xD0 | (dmg & 0x0F)); W(O_HITBOX + s, hdr(r, 3)); W(O_INBOX + s, 0);
    W(O_CONT_LO + s, 3);                                                     /* initialised (no framework init) */
    en_set_speed(s, 0, 0);
    Obj c = {0};
    c.slot = s;
    show_anim(&c, sbank(r), hdr(r, 0));
    return s;
}

int mm6_wpnfoe6_fire(Obj *owner, int v, int dmg)
{
    static const int8_t k_role[10] = {-1, R_YAMATO, R_WIND, R_BLIZ, R_FLAME, R_PLANT, R_KNIGHT, R_TOMA, -1, R_BEAT};
    if (v < 1 || v > 9 || k_role[v] < 0) return 0;
    int r = k_role[v], beat, nr, n = count(owner, r, &beat, &nr);
    int ox = px(owner->x), oy = px(owner->y) & 0xFF;
    switch (v) {
    case 1: case 2: case 4: if (n >= 3) return 0; break;                     /* 38:8582: slots 3..1 */
    case 6: case 7: if (n >= 2) return 0; break;                             /* 857E / 857A: slots 2..1 */
    case 3: case 5: if (n || beat) return 0; break;                          /* 85D9: slots 1-4 empty */
    case 9: if (beat) return 0; break;                                       /* 85AE: slot 4 */
    }
    if (r == R_BLIZ) {                                                        /* 9B8D */
        SOUND(0x23);
        int got = 0;
        for (int i = 0; i < 4; ++i) {
            unsigned k = (owner->right ? 0u : 4u) + (unsigned)i;
            int s = spawn(owner, r, ox + s8(rom(0x38, 0x9BE9u + k)), oy + s8(rom(0x38, 0x9BF1u + k)), owner->right,
                          (int)rom(0x38, 0x9BF9u + k), dmg);
            got += s >= 0;
        }
        return got > 0;
    }
    if (r == R_PLANT) {                                                       /* 9D08 */
        int got = 0;
        for (int i = 0; i < 4; ++i) {
            unsigned p = 2u * (0x1Du + (unsigned)i);                          /* E8FD pair $1D + i */
            int s = spawn(owner, r, ox + s8(rom(0x3F, 0xE943u + p)), oy + s8(rom(0x3F, 0xE944u + p)), 0,
                          (int)rom(0x38, 0x9D4Eu + (unsigned)i), dmg);
            if (s >= 0) { en_set_speed(s, 0, (oy << 8) | (ox & 0xFF)); got++; }
        }
        return got > 0;
    }
    if (r == R_BEAT) SOUND(0x2E);
    return spawn(owner, r, ox, oy, owner->right, 0, dmg) >= 0;              /* placed on its first frame */
}

/* the 8C43 shots' first frame: from the owner (offset pair 4, x speed 8C3D), sound $23 */
static void place(Obj *o, int w)
{
    int d = own_dir(w), dx = s8(rom(0x3F, 0xE943u + 8)), dy = s8(rom(0x3F, 0xE944u + 8));
    o->x = (int32_t)(d == 1 ? own_x(w) - dx : own_x(w) + dx) << 8 | (o->x & 0xFF);
    o->y = (int32_t)(own_y(w) + dy) << 8 | (o->y & 0xFF);
    o->right = d == 1;
    o->vx = s8(rom(0x38, 0x8C3Du + (unsigned)d)) * 256;
    o->vy = 0;
    SOUND(0x23);
}
/* the barrier: every piece of this owner's goes (38:9034) */
static void barrier_gone(Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && is_child(s, o->kd->type) && (R(O_PHASE + s) & 7) == R_PLANT && R(O_HP + s) == (o->hp & 0xFF)) {
            W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF);
        }
    o->fate = 2;
}

void mm6_wpnfoe6_shot(Obj *o)
{
    int r = o->phase & 7, s = o->slot, w = o->hp & 0xFF, first = o->timer == 0;
    uint8_t in = R(O_INBOX + s);
    W(O_INBOX + s, 0);
    if (!owner_ok(o) || mm6_weapons_selected() || R(0x0699) != k_wpn[r]) { o->fate = 2; return; }
    if (in == 0x30 && r != R_BEAT) {                                           /* hurt Mega Man: 8FDF's class-1 rule */
        if (r == R_PLANT) { barrier_gone(o); return; }
        int dmg = o->cls & 0x0F, hp = (int8_t)R(O_HP) + dmg;
        if (hp + 1 >= dmg) { o->fate = 2; return; }
    }
    unsigned anim = hdr(r, 0);
    int t = o->timer, die = 1;
    o->hidden = 0;
    switch (r) {
    case R_YAMATO:                                                            /* 9AC1 / 9AF7 */
        if (first) {
            place(o, w);
            int par = 0;                                                      /* (MM6: energy & 1; here every other
                                                                                 spear the owner has out) */
            for (int q = FIRST_SLOT; q <= LAST_SLOT; ++q)
                if (q != s && is_child(q, o->kd->type) && (R(O_PHASE + q) & 7) == R_YAMATO && R(O_HP + q) == w) par ^= 1;
            o->y = (int32_t)(own_y(w) + s8(rom(0x38, 0x9B13u + (unsigned)par))) * 256 | (o->y & 0xFF);   /* (the owner's y) */
            o->vy = w16(rom(0x38, 0x9B15u + (unsigned)par), rom(0x38, 0x9B17u + (unsigned)par));
            o->vx = s8(rom(0x38, 0x9B19u + (((unsigned)(o->vx >> 8) + 4u) & 0xFF) / 4u)) * 256;
        }
        mv(o, o->vx, o->vy);
        break;
    case R_WIND:                                                              /* 9B22 */
        if (first) { place(o, w); o->vx = s8(rom(0x38, 0x9B7Au + (unsigned)own_dir(w))) * 256; }
        gravity(o);
        if (move_probed(o, 0x9B7D, o->vx, o->vy)) { o->fate = 2; return; }
        break;
    case R_BLIZ:                                                              /* 9C07 */
        if (t >= 10) tbl_move(o, 8, o->aux);
        break;
    case R_FLAME: {                                                           /* 9C28 */
        int lx, ly;
        if (o->aux == 1) {                                                    /* the pillar (9CE8) */
            anim = o->hitbox == 0x4A ? 0x6B : 0x68;
            if (t >= 30) { o->fate = 2; return; }
            o->y += s8(R(0x067A)) * 256;
            break;
        }
        if (first) {
            place(o, w);
            if (probe(o, 0, 0, &lx, &ly)) o->x = (int32_t)own_x(w) << 8 | (o->x & 0xFF);
        }
        if (t >= 2) gravity(o); else o->vy = 0;
        mv(o, o->vx, o->vy);
        if (((px(o->x) - R(0x56)) & 0xFF) >= 8) {                           /* 9C90 */
            int wall = probe(o, 0, 0, &lx, &ly), floor = !wall && probe(o, 0, 8, &lx, &ly);
            if (wall || floor) {
                o->hitbox = wall ? 0x4A : 0x49;
                anim = wall ? 0x6B : 0x68;
                if (wall) mv(o, snap(lx) * 256, 0); else mv(o, 0, snap(ly) * 256);
                o->aux = 1; o->timer = 0;                                     /* 30 frames from this one */
                o->y += s8(R(0x067A)) * 256;
            }
        }
        break;
    }
    case R_PLANT: {                                                           /* 9D58 */
        die = 0;
        tbl_move(o, 8, o->aux);
        int ox = own_x(w) & 0xFF, oy = own_y(w);
        mv(o, s8((unsigned)(ox - (o->vy & 0xFF))) * 256, s8((unsigned)(oy - ((o->vy >> 8) & 0xFF))) * 256);
        o->vy = (oy << 8) | ox;
        o->right = 0;
        if (first) W(O_FLAGS + s, R(O_FLAGS + s) & ~1);              /* E522 */
        if (t & 1) { o->aux = (o->aux + 1) & 15; W(O_FLAGS + s, R(O_FLAGS + s) & ~1); if (offscr(o)) W(O_FLAGS + s, R(O_FLAGS + s) | 1); }
        o->hidden = R(O_FLAGS + s) & 1;
        break;
    }
    case R_KNIGHT: {                                                          /* 9DB1 */
        if (first) { place(o, w); o->aux = (int)rom(0x3F, 0xE1CDu + (unsigned)own_dir(w)); }
        if (t >= 20) {
            int turn = t == 20 || !(R(0xF3) & 1);
            if (!turn && overlap(px(o->x), px(o->y), o->hitbox, own_x(w), own_y(w), R(O_HITBOX + w))) { o->fate = 2; return; }
            if (turn) turn_to(o, dir_to(o, own_x(w), own_y(w)));
        }
        tbl_move(o, 8, o->aux);
        break;
    }
    case R_TOMA:                                                              /* 9E26: EEC9 table 2 */
        if (first) { place(o, w); o->vy = 0x200; }
        o->vy -= w16(rom(0x3F, 0xEF02u + 2), rom(0x3F, 0xEEF8u + 2));
        mv(o, o->vx, o->vy);
        break;
    case R_BEAT: {                                                            /* 9EB8 */
        die = 0;
        o->hidden = R(O_FLAGS + s) & 1;
        if (first) {
            o->x = (int32_t)CAM_X << 8; o->y = (int32_t)(s8(R(0x59)) * 256 + R(0x58)) * 256;
            o->aux = 6; o->vx = 0;
        }
        int mode = o->vx >> 8;
        if (mode == 2 || in == 0x30) {                                        /* 9FB8: flies off */
            o->vx = 2 << 8;
            tbl_move(o, 0x0A, o->aux);
            die = 1;
            break;
        }
        if (mode == 1 && (int8_t)R(O_HP) < 0) mode = 0;
        if (!first && !(R(0xF3) & 0x1F) && R(O_TYPE) && (int8_t)R(O_HP) >= 0) mode = 1;   /* 9F71: Mega Man */
        int ed;
        if (mode == 1) {                                                      /* 9F52 */
            if (!(R(0xF3) & 1)) turn_to(o, dir_to(o, R(O_XPAGE) << 8 | R(O_X), R(O_Y)));
        } else {                                                              /* 9ED4: by the owner */
            o->right = own_dir(w) == 1; o->hidden = 0;
            int ty = (own_y(w) + 0xE8) & 0xFF;
            if (ty >= 0xF0 || ty < 8) ty = 8;
            int ox = own_x(w), sx = (ox - R(0xF7)) & 0xFF, d = own_dir(w), tx = ox;
            if (sx < 0xE8 && sx >= 0x19) tx = ox + w16(rom(0x3F, 0xF053u + (unsigned)d), rom(0x3F, 0xF050u + (unsigned)d));
            turn_to(o, dir_to(o, tx, ty));
            if (((tx - px(o->x) + 3) & 0xFF) < 7 && ((ty - px(o->y) + 3) & 0xFF) < 6) { o->vx = 0; break; }
        }
        ed = tbl_move(o, 0x0A, o->aux);                                       /* 9F8A */
        o->right = ed >= 0;
        o->hidden = ((px(o->x) - CAM_X) >> 8) != 0;
        o->vx = mode << 8;
        break;
    }
    }
    show_anim(o, sbank(r), anim);
    if (die && offscr(o)) { o->fate = 2; return; }
    o->timer = o->timer < 255 ? o->timer + 1 : 254;                         /* (never 0 again; parity kept) */
}
