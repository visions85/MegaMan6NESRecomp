/* MM4 enemies of Dive Man's stage (mm6_enemies_ai.h; owners of shared types:
 * tools/crossover/enemies/MM6_OBJECT_NOTES.md). Numbers: MM4_ENEMIES_4-7.md and
 * the disassembly (bank3B.asm / bank3D.asm, addresses below).
 *
 * Types here: $5F ceiling smasher, $65 leaping fish (+ $66 bubbles, $51 spread),
 * $91 water skimmer, $B6 floating proximity bomb, $CF layer rider, $6B / $6C
 * water-layer drivers, $52 the drifting mid-boss (+ $53 homing shot, $54 rain
 * columns). Shared types placed here are written by their owners ($42 Eddie,
 * $B7 ring; $46 drill; $70 toad); $01 / $80 are the framework's placers.
 *
 * Terrain: MM4's own collision (en4_coll: bit 0 of the nibble = solid for
 * every probe, $6 = water), MM4's probes (vNN / hNN of fixed $D69E / $D808).
 *
 * The water line (MM4 $013E water_line_y). On screens 14-16 and 18-20 MM4's
 * $6B / $6C redraw screen $1E (sky) into nametable $2800 and scroll the top
 * of the screen by its y under an IRQ split at line $78 (game mode 5): y
 * drifts 0.5 px/f (0 -> $EF.80 .. $A8, wrapping at 240 as every MM4 entity y,
 * reversing every 144 frames), so the top shows 240 - y rows of the sky and
 * then the stage from its row 0, pushed down by 240 - y px (17..72): the
 * surface moves, the stage below line 120 stays. The line follows the surface
 * (17..88) and every collision probe above it reads as air (fixed L_D61A).
 * Here the same picture comes from MM6's own split (mm6_layer4.h: the sky in
 * the free nametable, MM6's NMI y = the layer y, IRQ handler $15 at line 121
 * back to the stage's row 15) and the same rule from its terrain probe
 * (dive_probe): player, shots and MM6 objects. The drivers keep the layer and
 * the line in en_stage_ram() (bytes DV_*); the enemies clamp to the line while
 * the layer is on (DIVE_LAYER_MOVES), else to the water that is drawn (the
 * top of the water column above them, as MM4's line is on every other Dive
 * screen: the surface where the player last splashed). */
#include "mm6_enemies_ai.h"
#include "mm6_layer4.h"
#include "mm6_crossover4.h"
#include <stddef.h>
#include <stdlib.h>

#define DIVE_STAGE 22
#define DIVE_LAYER_MOVES 1

/* stage RAM (16 bytes, zero on entry) */
enum { DV_ON, DV_Y, DV_YSUB, DV_UP, DV_TIMER, DV_LINE, DV_SLOT };

/* ---- shared helpers ------------------------------------------------------ */
static int coll4(const Obj *o, int dx, int dy) { int c = en4_coll(o->stage, px(o->x) + dx, px(o->y) + dy); return c < 0 ? 0 : c; }
static int solid4(const Obj *o, int dx, int dy) { return coll4(o, dx, dy) & 1; }
static void player(int *x, int *y) { en_player_pos(x, y); }
static int dx_player(const Obj *o) { int x, y; player(&x, &y); return abs(x - px(o->x)); }
static int dy_player(const Obj *o) { int x, y; player(&x, &y); return abs(y - px(o->y)); }
/* MM4 anims: (ticks + 1) frames per phase */
static int ad(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int has_anim(const Obj *o, int id) { return en_anim_frames(o, id) > 0; }
static void face_player(Obj *o) { en_face_player(o); }
/* entity_distance_calc ($F6FD): 16-way heading from the object to the player
 * (0 up, 4 right, 8 down, 12 left), MM4's 3 sectors per octant */
static int angle16(const Obj *o)
{
    static const uint8_t k[32] = {4, 5, 6, 4, 8, 7, 6, 4, 12, 11, 10, 4, 8, 9, 10, 4,
                                  4, 3, 2, 4, 0, 1, 2, 4, 12, 13, 14, 4, 0, 15, 14, 4};
    int x, y; player(&x, &y);
    int ddy = y - px(o->y), ddx = x - px(o->x), f = 0;
    if (ddy < 0) { ddy = -ddy; f |= 4; }
    if (ddx < 0) { ddx = -ddx; f |= 2; }
    ddx &= 0xFF; ddy &= 0xFF;
    int maj = ddx, mn = ddy;
    if (ddx < ddy) { maj = ddy; mn = ddx; f |= 1; }
    int sub = (maj >> 2) >= mn ? 0 : (maj >> 1) >= mn ? 1 : 2;
    return k[f * 4 + sub];
}
/* $F796: the direction bits of a heading (1 right, 2 left, 4 down, 8 up) */
static const uint8_t k_dir16[16] = {8, 9, 9, 9, 1, 5, 5, 5, 4, 6, 6, 6, 2, 10, 10, 10};
/* MM4's 8.8 speed and direction bits -> our speeds */
static void set_dir_speed(Obj *o, int dir, int sx, int sy)
{
    o->vx = dir & 1 ? sx : dir & 2 ? -sx : 0;
    o->vy = dir & 4 ? sy : dir & 8 ? -sy : 0;
    if (dir & 3) o->right = (dir & 1) != 0;
}
/* entity_player_collide ($F0F8, the gravity move; MM4 gravity in $99): y by vy,
 * then the probe row (falling: y + foot; rising: y + head); contact snaps to the
 * tile edge and sets vy = +1.00 (entity_stop_y). 1 floor, 2 ceiling, 0 air.
 * *res = the probed collision ($10): a solid one, else the middle point's. */
static int fall4(Obj *o, int foot, int head, const int8_t *xs, int n, int grav, int *res)
{
    o->y += o->vy;
    int down = o->vy > 0, off = down ? foot : head, y = px(o->y) + off;
    if (res) *res = coll4(o, xs[n / 2], off);
    for (int i = 0; i < n; ++i) {
        int c = coll4(o, xs[i], off);
        if (!(c & 1)) continue;
        if (res) *res = c;
        o->y = (int32_t)(down ? (y & ~15) - foot : (y & ~15) + 16 - head) << 8;
        o->vy = 0x100;
        return down ? 1 : 2;
    }
    o->vy += grav;
    if (o->vy > 0x700) o->vy = 0x700;
    return 0;
}
/* entity_move_down / _up through entity_vert_dispatch: sp px (8.8) down or up,
 * then the probe row; solid snaps to the tile edge. 1 = hit */
static int vmove4(Obj *o, int sp, int down, int foot, int head, const int8_t *xs, int n)
{
    o->y += down ? sp : -sp;
    int off = down ? foot : head, y = px(o->y) + off;
    for (int i = 0; i < n; ++i)
        if (solid4(o, xs[i], off)) {
            o->y = (int32_t)(down ? (y & ~15) - foot : (y & ~15) + 16 - head) << 8;
            return 1;
        }
    return 0;
}
/* entity_horiz_dispatch ($F3ED): x by sp toward the facing, wall column at +-hx */
static int hmove4(Obj *o, int sp, int hx, const int8_t *ys, int n)
{
    if (!sp) return 0;
    o->x += o->right ? sp : -sp;
    int e = o->right ? hx : -hx;
    for (int i = 0; i < n; ++i)
        if (solid4(o, e, ys[i])) {
            int x = px(o->x) + e;
            o->x = (int32_t)(o->right ? (x & ~15) - 1 - hx : (x | 15) + 1 + hx) << 8;
            return 1;
        }
    return 0;
}
static int count_role(const Obj *o, int role)
{
    int n = 0, t = R(O_TYPE + o->slot);
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) n += R(O_TYPE + s) == t && (R(O_PHASE + s) & 0xF0) == role;
    return n;
}
/* the water line an enemy clamps to (see the top comment) */
static int water_line(const Obj *o)
{
    const uint8_t *r = en_stage_ram();
    if (DIVE_LAYER_MOVES && r[DV_ON]) return r[DV_LINE];
    int x = px(o->x), y = px(o->y), i;
    if (y < 0 || y >= 240) return 0;
    for (i = 0; i <= 48 && en4_coll(o->stage, x, y) != 6; i += 16) y += 16;   /* above it: the water below */
    if (i > 48) return 0;
    y &= ~15;
    while (y >= 16 && en4_coll(o->stage, x, y - 16) == 6) y -= 16;
    return y;
}

/* ---- $5F ceiling smasher (3B:$A952) --------------------------------------
 * Remembers its spawn y; the player within 64 px -> drops at 2.00 px/f
 * (entity_vert_dispatch probe $1F: y+10 x+-7 / $20 up: y-18); the floor ->
 * rises at 1.00 px/f back to that y, clamps and waits again. Shape $C0, every
 * weapon 0: shots bounce. Anim $84 runs throughout. phase 0 wait, 1 drop, 2 rise;
 * aux = rest y, timer = anim clock. */
static void smasher(Obj *o)
{
    static const int8_t k_xs[2] = {-7, 7};
    if (!(o->phase & 0x40)) { o->aux = px(o->y) & 0xFF; o->phase = 0x40; }
    o->cls = 0x60 | 4;                                    /* shape $C0, damage 0 everywhere: tink */
    o->hitbox = (uint8_t)en_hitbox(20, 20);
    en_anim(o, 0x84, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    int st = o->phase & 3;
    if (st == 0) {
        if (dx_player(o) >= 64) goto done;
        o->phase = 0x40 | 1;
        st = 1;
    }
    if (vmove4(o, st == 1 ? 0x200 : 0x100, st == 1, 10, -18, k_xs, 2)) { o->phase = 0x40 | 2; goto done; }
    if (st == 2 && px(o->y) <= o->aux) { o->y = (int32_t)o->aux << 8; o->phase = 0x40; }
done:
    en_take_hits(o);
}

/* ---- $65 leaping fish (3B:$A729) ----------------------------------------
 * IDLE  sub $7C held at phase 0 (shape $A0: shots bounce), faces the player;
 *       within 64 px: shape $D1 (shootable), the anim runs; at phase 3 it lifts
 *       8 px and leaps (L_A8B5: yvel 2.58 up, x 0 or 0.80 ($A8E9, 1 in 4)).
 * LEAP  sub $7D ($A762): the spread delay (12 frames after a wake, 32 after a
 *       later leap) fires the 3-way $51 (L_A5FE) unless 6 are out; L_A870
 *       moves it with gravity $15 (probe $26: y+16 x -9/0/9) and pins it to the
 *       water line; rising: forward (probe $2E: x+-10, y -15/0/15); falling on
 *       solid -> SPLASH (x 0, sub $9F), else CRUISE (12).
 * SPLASH ($A7E5): falls (probe $0E) holding phase 3; landed -> CRUISE.
 * CRUISE ($A805): sub $9F -> settle: after its phase 3, shape $A0 for 64
 *       frames, then IDLE. Else drifts with gravity $15 / forward; away from
 *       the surface the delay counts and a coin flip each 32 frames leaps;
 *       landing ducks 8 px (sub $9F).
 * Bubbles $66 (L_A8F1) every 120 / 40 frames: 1 px/f up until out of water.
 * Fields: phase = state | 4 surface | 8 bubble parity | $10 sideways |
 * form << 5; timer = delay (hp) / settle; aux = anim clock; vx = bubble timer. */
enum { F_IDLE, F_LEAP, F_SPLASH, F_CRUISE };
enum { F_SURF = 4, F_PAR = 8, F_SIDE = 0x10 };
enum { FORM_IDLE, FORM_SWIM, FORM_DIVE };
enum { R_BUBBLE = 0x80, R_SPREAD = 0x90 };
static const uint8_t k_fish_sub[3] = {0x7C, 0x7D, 0x9F};
#define FISH_STATE(o) ((o)->phase & 3)
#define FISH_FORM(o) (((o)->phase >> 5) & 3)
static void fish_set(Obj *o, int state, int form) { o->phase = (o->phase & 0x1C) | state | form << 5; }
static void fish_bubbles(Obj *o)
{
    int t = o->vx & 0xFF;
    if (t) { o->vx = t - 1; return; }
    o->vx = (o->phase & F_PAR) ? 40 : 120;
    o->phase ^= F_PAR;
    int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 8 : -8), px(o->y) - 6, 0);
    if (s >= 0) W(O_PHASE + s, R_BUBBLE);
}
static void fish_spread(Obj *o)
{
    /* L_A5FE: shots index 2 (down), 1 (up), 0 (straight), offset $39 / $3A */
    static const int16_t k_v[3] = {0x180, 0x10F, 0x10F}, k_vy[3] = {0, -0x10F, 0x10F};
    if (!has_anim(o, 0x18) || count_role(o, R_SPREAD) >= 6) return;    /* see the report: no $18 frames here */
    for (int i = 2; i >= 0; --i) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 8 : -8), px(o->y), o->right);
        if (s < 0) break;
        en_set_speed(s, o->right ? k_v[i] : -k_v[i], k_vy[i]);
        W(O_PHASE + s, R_SPREAD);
    }
}
static void fish_leap(Obj *o)                             /* L_A8B5 */
{
    o->vy = -0x295;
    uint8_t r = (uint8_t)(en_rng4(3) - en_rng4(1));      /* $E5 = $E7 - $E5 (carry set) */
    W(EN_RNG4_E5, r);
    o->phase = (o->phase & ~F_SIDE) | ((r & 3) == 1 ? F_SIDE : 0);
    fish_set(o, F_LEAP, FORM_SWIM);
    face_player(o);
    o->aux = 0;
}
/* L_A870: the gravity move under water ($99 = $15), pinned to the water line;
 * out of the water (or at the line) the surface flag is set and a rising fish
 * is stopped (FF.00). 1 / 2 = floor / ceiling. */
static int fish_water(Obj *o, int foot, int head, const int8_t *xs, int n, int *res)
{
    int c = fall4(o, foot, head, xs, n, 0x15, res), line = water_line(o);
    if (line >= px(o->y) || *res != 6) {
        if (line >= px(o->y)) o->y = (int32_t)line << 8;
        o->phase |= F_SURF;
        if (o->vy <= 0) o->vy = 0x100;
    }
    return c;
}
static void fish_child(Obj *o)
{
    static const int8_t k_x0[1] = {0};
    if ((o->phase & 0xF0) == R_SPREAD) {                  /* $51 (3B:$A6CD): straight on its vector */
        o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(10, 10);
        en_anim(o, 0x18, o->timer, 1);
        o->timer = (o->timer + 1) & 0xFF;
        en_move_free(o);
        W(O_INBOX + o->slot, 0);
        return;
    }
    /* $66 bubble (3B:$A93F): rises 1 px/f (entity_move_up, probe $24: y-1); gone out of water */
    o->cls = 0; o->hitbox = (uint8_t)en_hitbox(8, 8);
    en_anim(o, 0x7E, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    o->right = 0;
    o->y -= 0x100;
    if (coll4(o, k_x0[0], -1) != 6 || px(o->y) < 0) o->fate = 2;
    W(O_INBOX + o->slot, 0);
}
static void fish(Obj *o)
{
    static const int8_t k_x26[3] = {-9, 0, 9}, k_y2e[3] = {-15, 0, 15}, k_x0e[2] = {-7, 7};
    if (o->phase & 0x80) { fish_child(o); return; }
    int st = FISH_STATE(o), form = FISH_FORM(o), id = k_fish_sub[form], d = ad(o, id), ph = o->aux / d, res = 0;
    int hold = 0, shootable = 1;
    switch (st) {
    case F_IDLE:                                          /* $A729 */
        fish_bubbles(o);
        if (ph == 0) {
            hold = 1; o->aux = 0; shootable = 0;
            face_player(o);
            if (dx_player(o) < 64) { o->aux = d; shootable = 1; }
        } else if (ph == 3) {
            o->y -= 8 << 8; o->timer = 12;
            fish_leap(o);
        }
        break;
    case F_LEAP:                                          /* $A762 */
        fish_bubbles(o);
        if (o->timer && !--o->timer) fish_spread(o);
        fish_water(o, 16, -16, k_x26, 3, &res);
        if (o->vy <= 0) { hmove4(o, (o->phase & F_SIDE) ? 0xCC : 0, 10, k_y2e, 3); break; }
        if (res & 1) { o->phase &= ~F_SIDE; fish_set(o, F_SPLASH, FORM_DIVE); o->aux = 0; o->timer = 0; }
        else { fish_set(o, F_CRUISE, form); o->aux = 0; o->timer = 12; }
        break;
    case F_SPLASH:                                        /* $A7E5 */
        fish_bubbles(o);
        if (ph >= 3) { o->aux = 3 * d; hold = 1; }
        if (!fish_water(o, 8, -8, k_x0e, 2, &res)) break;
        fish_set(o, F_CRUISE, form);
        st = F_CRUISE;
        /* fall through: $A805 runs at once */
    case F_CRUISE:                                        /* $A805 */
        fish_bubbles(o);
        if (FISH_FORM(o) == FORM_DIVE) {
            ph = o->aux / d;
            if (o->timer) {                               /* L_A83B: settle */
                hold = 1; shootable = 0; o->aux = ph * d;
                if (!--o->timer) { o->phase &= ~F_SURF; fish_set(o, F_IDLE, FORM_IDLE); o->aux = 0; }
            } else if (ph >= 3) { o->timer = 64; shootable = 0; hold = 1; o->aux = 3 * d; }
            break;
        }
        hold = 1; o->aux = ph * d;
        if (!(o->phase & F_SURF) && !--o->timer) {        /* L_A8A5 */
            o->timer = 32;
            if (en_rng4_mix(2, 3, 3) & 1) break;          /* $E7 = $E6 + $E7 */
            fish_leap(o);
            break;
        }
        if (fish_water(o, 16, -16, k_x26, 3, &res)) { o->y += 8 << 8; fish_set(o, F_CRUISE, FORM_DIVE); o->aux = 0; o->timer = 0; hold = 0; break; }
        hmove4(o, (o->phase & F_SIDE) ? 0xCC : 0, 10, k_y2e, 3);
        break;
    }
    form = FISH_FORM(o); id = k_fish_sub[form];
    en_anim(o, id, o->aux, 1);
    if (!hold) o->aux = (o->aux + 1) & 0xFF;
    if (shootable) { o->cls = 0x10 | 3; o->hitbox = (uint8_t)en_hitbox(20, 28); }   /* shape $D1 */
    else { o->cls = 0x60 | 3; o->hitbox = (uint8_t)en_hitbox(20, 14); }          /* shape $A0 */
    en_take_hits(o);
}

/* ---- $91 water skimmer (3B:$B0D9) -----------------------------------------
 * FLY  1.00 px/f along its facing (spawn speed), facing the player every
 *      frame (the routine tests slot 0's var6, never set), for 48 frames.
 * SKIM faces the player; heading h = entity_distance_calc: the vertical bits of
 *      $F796[h] with its own horizontal, velocity class h & 7 (L_B152, $B170
 *      forms / $B178.. speeds); 48 frames; never above 8 px below the water
 *      line; then level flight (class 4: 1.00 px/f). Shape $E0, hp 2.
 * The forms $64 / $65 / $66 by velocity class ($B170).
 * phase = state | dir << 4; timer = counter; aux = anim clock. */
static void skimmer_class(Obj *o, int cls, int dir)
{
    static const uint8_t k_xs[8] = {0xB5, 0xB5, 0xB5, 0xEC, 0x00, 0xEC, 0xB5, 0xB5}, k_xp[8] = {0, 0, 0, 0, 1, 0, 0, 0};
    static const uint8_t k_ys[8] = {0xB5, 0xB5, 0xB5, 0x61, 0x00, 0x61, 0xB5, 0xB5};
    set_dir_speed(o, dir, k_xp[cls] << 8 | k_xs[cls], k_ys[cls]);
}
static void skimmer(Obj *o)
{
    o->cls = 0x10 | 6;
    o->hitbox = (uint8_t)en_hitbox(20, 14);
    o->aux = (o->aux + 1) & 0xFF;
    int dir = o->phase >> 4;
    if (!(o->phase & 3)) { face_player(o); o->phase = 1; o->timer = 0; }
    if ((o->phase & 3) == 1) {                            /* $B0D9 */
        o->x += o->right ? 0x100 : -0x100;
        face_player(o);
        if (++o->timer == 48) {
            face_player(o);
            int h = angle16(o);
            dir = (k_dir16[h] & 0x0C) | (o->right ? 1 : 2);
            o->phase = 2 | dir << 4;
            o->timer = 48;
            skimmer_class(o, h & 7, dir);
        }
    } else {                                              /* $B121 */
        int line = water_line(o) + 8;
        if (line >= px(o->y)) o->y = (int32_t)line << 8;
        en_move_free(o);
        if (o->timer && !--o->timer) {
            dir &= 3;
            o->phase = 2 | dir << 4;
            skimmer_class(o, 4, dir);
        }
    }
    /* the form of its velocity class ($B170: $64 steep, $65 shallow, $66 level / flying) */
    int form = (o->phase & 3) != 2 || !o->vy ? 0x66 : abs(o->vy) == 0x61 ? 0x65 : 0x64;
    en_anim(o, has_anim(o, form) ? form : 0x66, o->aux, 1);
    en_take_hits(o);
}

/* ---- $B6 floating proximity bomb (3B:$B6E5) --------------------------------
 * Bobs at 0.25 px/f (64-frame legs, 30-frame pauses). While the player is
 * within 64 px on both axes an arm timer of 64 runs; at 0 a coin flip lights
 * the fuse (sub $A8, 64 frames), else it re-arms (|dy| >= 64 re-arms too).
 * Then it becomes MM4's $83 multi-explosion (3A:$9F85: contact 2, shape $94,
 * nine blasts at the $9FDF offsets, two every 2 frames): here children that
 * burst at once (fate 5). Shape $C0, every weapon 0: shots bounce.
 * phase = state | 4 up; timer = leg / fuse; aux = pause / blast stage;
 * vx = arm timer. */
enum { B_INIT, B_FLOAT, B_FUSE, B_BLAST, B_UP = 4, R_BLAST = 0x80 };
static void bomb(Obj *o)
{
    static const int8_t k_bx[9] = {0, 12, -12, -16, 16, -12, 12, 0, 0}, k_by[9] = {0, -12, 12, 0, 0, -12, 12, -16, 16};
    if (o->phase & 0x80) { o->cls = 0; o->hidden = 1; o->fate = 5; W(O_INBOX + o->slot, 0); return; }
    int st = o->phase & 3;
    o->cls = 0x60 | 6; o->hitbox = (uint8_t)en_hitbox(20, 20);
    if (st == B_INIT) { o->phase = B_FLOAT | B_UP; o->timer = 64; o->aux = 0; o->vx = 0; st = B_FLOAT; }
    if (st == B_FLOAT) {
        en_anim_hold(o, 0xA7, 0);
        int arm = o->vx & 0xFF;
        if (dy_player(o) >= 64) arm = 64;
        else if (dx_player(o) < 64) {
            if (!arm) arm = 64;
            else if (!--arm) {
                if (!(en_rng4_mix(1, 2, -1) & 1)) {       /* ($E5 + $E6) & 1 */ o->phase = B_FUSE; o->timer = 64; o->aux = 0; goto out; }
                arm = 64;
            }
        }
        o->vx = arm;
        if (o->aux) {
            if (--o->aux) goto out;
            o->timer = 64; o->phase ^= B_UP;
        }
        o->y += (o->phase & B_UP) ? -0x40 : 0x40;
        if (!--o->timer) o->aux = 30;
    } else if (st == B_FUSE) {
        en_anim(o, 0xA8, o->aux, 1);
        o->aux = (o->aux + 1) & 0xFF;
        if (!--o->timer) { o->phase = B_BLAST; o->aux = 0; o->timer = 0; }
    } else {                                              /* $83 */
        o->hidden = 1;
        o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(36, 36);
        if (o->timer && --o->timer) { W(O_INBOX + o->slot, 0); return; }
        for (int i = 0, n = o->aux ? 2 : 1; i < n && o->aux < 9; ++i, ++o->aux) {   /* the first wave has one */
            int s = en_spawn(o->stage, o->kd->type, px(o->x) + k_bx[o->aux], px(o->y) + k_by[o->aux], 0);
            if (s >= 0) W(O_PHASE + s, R_BLAST);
        }
        o->timer = 2;
        if (o->aux >= 9) o->fate = 2;
        W(O_INBOX + o->slot, 0);
        return;
    }
out:
    en_take_hits(o);
}

/* ---- $CF layer rider (3D:$AFA6): y = water line + 8 every frame, x its own;
 * invisible, contact 28 (MM6's nibble caps it at 15), shape $93 (36 x 52), shots
 * pass. With the static water it sits on the drawn spike mine (line 16). */
static void rider(Obj *o)
{
    o->hidden = 1;
    o->cls = 0xD0 | 15;
    o->hitbox = (uint8_t)en_hitbox(36, 52);
    int line = DIVE_LAYER_MOVES && en_stage_ram()[DV_ON] ? en_stage_ram()[DV_LINE] : 16;
    o->y = (int32_t)(line + 8) << 8;
    W(O_INBOX + o->slot, 0);
}

/* ---- $6B / $6C water-layer drivers (3D:$AF2B) ------------------------------
 * Invisible. Set up (mode 5, split $78): dir up, 144 frames, 0.5 px/f. Each
 * frame the layer y moves 0.5 px (entity_vert_dispatch_raw: fixed $F269 /
 * $F289, the pixel wrapping at 240 as every MM4 entity y) and reverses every
 * 144 frames; water_line_y = (y ? -(y + 16) : 0) + 16 in 8-bit arithmetic
 * (carry kept, as $AF87). It shadows the player's x (never culled). The layer
 * lives in stage RAM (a fresh driver starts it at y 0, as MM4's spawn y; one
 * driver moves it, DV_SLOT). MM4 waits for its redraw of screen $1E before
 * the split starts; the nametable upload here is immediate. */
static void driver(Obj *o)
{
    uint8_t *r = en_stage_ram();
    int x, y; player(&x, &y);
    o->hidden = 1; o->cls = 0;
    o->x = (int32_t)x << 8; o->y = 120 << 8;
    W(O_INBOX + o->slot, 0);
    if (!(o->phase & 1)) {
        o->phase = 1;
        r[DV_ON] = 1; r[DV_Y] = 0; r[DV_YSUB] = 0; r[DV_UP] = 1; r[DV_TIMER] = 0x90; r[DV_SLOT] = (uint8_t)(o->slot + 1);
    } else if (r[DV_SLOT] != o->slot + 1 || !r[DV_ON]) {
        return;                                           /* another driver moves the layer */
    } else {
        int sub = r[DV_YSUB], py = r[DV_Y];
        if (r[DV_UP]) {                                   /* $F289: SBC; underflow -> -$10 */
            sub -= 0x80; if (sub < 0) { sub += 0x100; --py; }
            if (py < 0) py = (py + 0x100 - 0x10) & 0xFF;
        } else {                                          /* $F269: ADC; >= $F0 -> +$10 */
            sub += 0x80; if (sub > 0xFF) { sub -= 0x100; ++py; }
            if (py >= 0xF0) py = (py + 0x10) & 0xFF;
        }
        r[DV_Y] = (uint8_t)py; r[DV_YSUB] = (uint8_t)sub;
        if (!--r[DV_TIMER]) { r[DV_UP] ^= 1; r[DV_TIMER] = 0x90; }
    }
    unsigned a = r[DV_Y], c = 0;
    if (a) {
        a += 0x10; c = a > 0xFF; a &= 0xFF;               /* CLC; ADC #$10 */
        a ^= 0xFF; a += 1 + c; c = a > 0xFF; a &= 0xFF;   /* EOR #$FF; ADC #$01 */
    }
    r[DV_LINE] = (uint8_t)(a + 0x10);                     /* CLC; ADC #$10 */
    (void)c;
    /* the picture: the sky (screen $1E) above, MM6's y scroll = the layer y (0: none),
     * from line 122 the stage's own rows at the camera x (a mod-written split, MM4's $78
     * split); the NMI runs the sound driver */
    Mm6x4Layer l = {.top = r[DV_Y] != 0, .y = r[DV_Y], .screen = 0x1E,
                    .nsplit = 1, .split = {{.line = 122, .layer = 0, .y = 122, .cam = 1}}};
    mm6x4_layer(o->stage, &l);
}
/* L_D61A (game mode 5): a probe above the line finds nothing */
static int dive_probe(int x, int y)
{
    (void)x;
    const uint8_t *r = en_stage_ram();
    return r[DV_ON] && y < r[DV_LINE] ? -1 : y;
}

/* ---- $52 drifting mid-boss (3D:$AAAF) ------------------------------------
 * INTRO sub $5B held: falls with gravity (raw) to y $6F, then 3 frames of
 *       phase steps -> FIGHT: sub $80, BG palettes 2-3 = $ACFD (the arena's
 *       background parts appear), 0.125 px/f up, reversing every 128 frames;
 *       attack cooldown 60.
 * FIGHT each attack: 1 in 4 (LFSR & 3 == 0) the big attack unless the last
 *       was one; a streak of 5 shots forces it. Shot: type $53 at offset $3B
 *       (-40, +24), 4 px/f left, steering every 5 frames toward the player over
 *       the leftward headings (9-15) at 4 px/f ($FD17 speed set 8); cooldown 60.
 *       Big: type $54 at offset $3C (+8, -32) rising 4 px/f; off the top it
 *       becomes four columns at x $14 / $3C / $64 / $8C, inert 10 frames, then
 *       falling 1 px/f; cooldown 255. During that cooldown it does not drift
 *       while the player is on the left half.
 * The body is BG (MM4 screen 7 / $11, shown in BG palettes 2-3 from the fight on)
 * moved by MM4's game mode 2 split (line y - $2D); here the room's screen on the
 * split layer (whale_layer, mm6_layer4.h), so it drifts as MM4's (0.125 px/f, 16 px
 * either way) with its $80 parts. Collision stays the stage's, as MM4's.
 * Death (transform $90): BG palettes 2-3 flooded with colour 0, its shots and
 * the arena's invisible block ($01) and parts removed; MM6's big explosion.
 * hp 14, contact 6, shape $D8 (100 x 68). The arena parts ($80 subs $7F / $81 /
 * $83) are the framework's placers: shown once the fight starts (en4_placers_on).
 * The muzzle ($80 sub $82 on the big attack) is not drawn.
 * phase = state | 4 down | 8 big | streak << 4; timer = drift timer;
 * aux = cooldown; vx = anim clock (low byte). */
enum { W_INTRO, W_FIGHT, W_DOWN = 4, W_BIG = 8, R_SHOT = 0x80, R_RISER = 0x90, R_COLUMN = 0xA0 };
static const uint8_t k_whale_pal[8] = {0x11, 0x20, 0x22, 0x0F, 0x11, 0x16, 0x22, 0x0F};
/* MM4 writes BG palettes 2-3. mm6_crossover4.c owns $0360-$036F, so the rows go
 * through mm6x4_bg_row (it records them as the stage's colours). */
#define WHALE_PALETTE 1
void mm6x4_bg_row(int k, int row, const uint8_t c[3]);
static void whale_pal(const uint8_t *p)
{
    if (!WHALE_PALETTE) { (void)p; return; }
    for (int r = 0; r < 2; ++r)
        if (R(0x0369 + 4 * r) != p[4 * r + 1] || R(0x036A + 4 * r) != p[4 * r + 2] || R(0x036B + 4 * r) != p[4 * r + 3])
            mm6x4_bg_row(DIVE_STAGE, 2 + r, p + 4 * r + 1);
}
static void whale_child(Obj *o)
{
    int role = o->phase & 0xF0;
    W(O_INBOX + o->slot, 0);
    if (role == R_SHOT) {                                 /* $53 (3D:$AC29) */
        static const uint8_t k_lo[8] = {0x00, 0x87, 0xD4, 0xB2, 0x00, 0xB2, 0xD4, 0x87}, k_hi[8] = {0, 1, 2, 3, 4, 3, 2, 1};
        static const uint8_t k_pose[7] = {0x8C, 0x8C, 0x8A, 0x8A, 0x8A, 0x8B, 0x8B};   /* $AD05, headings 9-15 */
        o->cls = 0xD0 | 4; o->hitbox = (uint8_t)en_hitbox(20, 20);
        if (!o->timer) {
            int a = angle16(o);
            if (a >= 9 && a != o->aux) o->aux += a < o->aux ? -1 : 1;
            int h = o->aux & 15, i = h & 7, j = i ^ 4;
            set_dir_speed(o, k_dir16[h], k_hi[i] << 8 | k_lo[i], k_hi[j] << 8 | k_lo[j]);
            o->timer = 5;
        }
        int pose = o->aux >= 9 ? k_pose[o->aux - 9] : 0x8A;
        en_anim(o, has_anim(o, pose) ? pose : 0x8A, R(0xF3), 1);
        en_move_free(o);
        --o->timer;
        return;
    }
    if (role == R_RISER) {                                /* $54 (3D:$AC6A) rising */
        o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(12, 12);
        en_anim(o, 0x8D, R(0xF3), 1);
        o->y -= 0x400;
        if (px(o->y) >= 0) return;
        int base = px(o->x) & ~255;
        o->y = 0; o->x = (int32_t)(base + 0x14) << 8;
        o->phase = R_COLUMN; o->timer = 10;
        for (int i = 1; i <= 3; ++i) {
            int s = en_spawn(o->stage, o->kd->type, base + 0x14 + 40 * i, 0, 0);
            if (s < 0) break;
            W(O_PHASE + s, R_COLUMN); W(O_TIMER + s, 10);
        }
    }
    /* $ACE7: inert while arming, then falls 1 px/f (raw) */
    o->hitbox = (uint8_t)en_hitbox(12, 12);
    if (o->timer) { --o->timer; o->hidden = 1; o->cls = 0; if (o->timer) return; }
    o->cls = 0xD0 | 2;
    en_anim(o, 0x8E, R(0xF3), 1);
    o->y += 0x100;
}
static void whale_die(Obj *o)
{
    uint8_t c[8];
    for (int i = 0; i < 8; ++i) c[i] = R(0x0360);
    whale_pal(c);
    int t = R(O_TYPE + o->slot);
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        if (s == o->slot) continue;
        int mine = R(O_TYPE + s) == t;
        /* the $01 placer and the $80 parts (MM4's arena wipe $90 clears every slot) */
        int block = abs(px(en_get_x(s)) - px(o->x)) < 24 && abs(px(en_get_y(s)) - px(o->y)) < 24;
        if (mine || block) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); }
    }
    o->fate = 3;
}
/* MM4 slots $14-$16 (the $80 parts, subs $7F / $81 / $83) take the boss's y */
static void whale_parts(const Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        int a = R(O_AUX + s);
        if (s == o->slot || R(O_TYPE + s) == R(O_TYPE + o->slot) || (a != 0x7F && a != 0x81 && a != 0x83)) continue;
        if (abs(px(en_get_x(s)) - px(o->x)) > 128) continue;
        W(O_Y + s, px(o->y)); W(O_YSUB + s, 0);
    }
}
/* MM4 game mode 2: from the split (line S = y - $2D) v = $2100 (row 8 + 2, x 0), from
 * line $A0 the stage again ($2280 = row 20 + 2, the applied scroll). Here two mod-written
 * splits (mm6_layer4.h) on the room's own MM4 screen in the layer: from line S + 1 the
 * layer at px 66 (x 0), from line 162 the stage at px 162 (camera x), MM4's mapping. */
static void whale_layer(const Obj *o)
{
    const M4Layout *L = mm6x4_layout(DIVE_STAGE - 16);
    int page = px(o->x) >> 8, s1 = px(o->y) - 0x2D + 1, y1 = 66;
    if (!L || page < 0 || page >= L->pages || L->screen[page] < 0 || s1 < -60 || s1 > 160) return;
    if (s1 < 3) { y1 += 3 - s1; s1 = 3; }               /* the layer's rows above line 3 are not shown */
    Mm6x4Layer l = {.top = 0, .y = 0, .screen = L->screen[page], .nsplit = 2,
                    .split = {{.line = (uint8_t)s1, .layer = 1, .y = (uint8_t)y1, .x = 0},
                              {.line = 162, .layer = 0, .y = 162, .cam = 1}}};
    mm6x4_layer(o->stage, &l);
}
static void whale(Obj *o)
{
    if (o->phase & 0x80) { whale_child(o); return; }
    o->cls = 0x10 | 6;
    o->hitbox = (uint8_t)en_hitbox(100, 68);
    int st = o->phase & 3, t = o->vx & 0xFF;
    if (st == W_INTRO) {
        if (!o->vy && !o->timer) o->vy = 0x100;            /* spawned with yvel FF.00 */
        en_anim_hold(o, 0x5B, o->timer < 3 ? o->timer : 3);
        if (px(o->y) < 0x6F) {
            o->y += o->vy; o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
            if (px(o->y) >= 0x6F) { o->y = 0x6F << 8; ++o->timer; }
        } else ++o->timer;
        if (o->timer >= 3) {
            o->phase = W_FIGHT; o->timer = 0x80; o->aux = 0x3C; o->vy = 0; t = 0;
            en4_placers_on(o->stage);                     /* $AAD7: wakes its parts (slots $14-$16) */
        }
    } else {
        whale_pal(k_whale_pal);
        en_anim(o, 0x80, t, 1);
        t = (t + 1) & 0xFF;
        int x, y; player(&x, &y);
        /* $AB28: drift 0.125 px/f (not during a big attack's cooldown while the player is on
         * the left half), the parts ride along, the split follows (y - $2D) */
        if (!(o->phase & W_BIG) || (x & 0xFF) >= 0x80) o->y += o->phase & W_DOWN ? 0x20 : -0x20;
        whale_parts(o);
        whale_layer(o);
        if (!--o->timer) { o->timer = 0x80; o->phase ^= W_DOWN; }
        if (o->aux) --o->aux;
        else {                                            /* L_AB73 */
            int streak = o->phase >> 4, big = 0;
            if (o->phase & W_BIG) streak = 0;             /* L_AB93: after a big attack, shots again */
            else if (!(en_rng4_mix(0, 1, 1) & 3) || ++streak == 5) big = 1;   /* $E5 = $E4 + $E5 */
            if (big) {
                int s = en_spawn(o->stage, o->kd->type, px(o->x) + 8, px(o->y) - 32, 0);
                o->phase = (o->phase & 7) | (streak & 7) << 4;
                if (s >= 0) {
                    W(O_PHASE + s, R_RISER);
                    o->phase = (o->phase & 7) | W_BIG; o->aux = 0xFF;
                }
            } else {
                int s = en_spawn(o->stage, o->kd->type, px(o->x) - 40, px(o->y) + 24, 0);
                o->phase = (o->phase & 7) | (streak & 7) << 4;
                if (s >= 0) {
                    en_set_speed(s, -0x400, 0);
                    W(O_PHASE + s, R_SHOT); W(O_TIMER + s, 4); W(O_AUX + s, 0x0C);
                    o->aux = 0x3C;
                }
            }
        }
    }
    o->vx = t;
    if (en_take_hits(o) == 2) whale_die(o);
}

AiFn mm6_ai4_dive(uint8_t mm4)
{
    switch (mm4) {
    case 0x52: return whale;
    case 0x5F: return smasher;
    case 0x65: return fish;
    case 0x6B: case 0x6C: return driver;
    case 0x91: return skimmer;
    case 0xB6: return bomb;
    case 0xCF: return rider;
    default: return NULL;
    }
}
void mm6_tick4_dive(void)
{
    int page = R(0x57);                                   /* MM4 screens 14-20 = MM6 pages 14-20 here */
    if (page < 14 || page > 20 || page == 17) en_stage_ram()[DV_ON] = 0;   /* MM4 resets $013E on section loads */
    mm6x4_layer_probe(DIVE_STAGE, dive_probe);
}
