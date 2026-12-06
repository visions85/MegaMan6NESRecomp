/* MM4 enemies of Bright Man's stage (mm6_enemies_ai.h; owners of shared types:
 * tools/crossover/enemies/MM6_OBJECT_NOTES.md: $A7 is also Dust's).
 * Numbers: tools/crossover/mm4/MM4_ENEMIES_0-3.md and the MM4 disassembly
 * (bank3A / 3B / 3D, cited per type). Reference: Met ($50) in mm6_enemies4_drill.c.
 *
 * Conventions here:
 * - MM4 anims are stepped as MM4's engine does (fixed $DCB7): an anim phase lasts
 *   d frames (the kind's frame duration); the behaviour sees var3 = 0..d-1, and a
 *   behaviour that writes var3 = 0 every frame holds the phase.
 * - phase 0 = the object's first frame (list-spawned objects start with phase 0):
 *   it sets MM4's hp (kd->hp), then the type's own states follow. Children are
 *   spawned as the parent's type with phase >= $80 (their role).
 * - MM4 y speeds are + = up; ours (Obj.vy) + = down.
 * - Bright's lights-out ($1C's death -> $4C, the bulb $38 of $37's death -> $C8)
 *   runs in mm6_tick4_bright from en_stage_ram(); the BG palette itself is
 *   mm6_crossover4.c's, which this file asks for the fade through
 *   mm6x4_bg_dim(), applied after its own palette work. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define BRIGHT_STAGE 16

/* mm6_crossover4.c: show the stage's BG palette (its own, pal-anims included) with
 * every colour minus `amount` (below $00 -> $0F, MM4 L_E429), 0 = as is. Called every
 * frame by the tick while in the stage (not in mm6_crossover4.h: declared here). */
void mm6x4_bg_dim(int k, int amount);

/* ---- shared helpers ------------------------------------------------------ */
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int player_is_right(const Obj *o) { int x, y; en_player_pos(&x, &y); return x > px(o->x); }
/* MM4's engine anim step (fixed $DCB7): var3 0..d-1, then the next phase (n phases) */
static void anim_step(int *ph, int *v3, int n, int d)
{
    if (++*v3 >= d) { *v3 = 0; if (++*ph >= n) *ph = 0; }
}
/* entity_horiz_dispatch with a speed magnitude and the facing (MM4's dir) */
static int walk_dir(Obj *o, int mag, int hx, const int8_t *ys, int n)
{
    o->vx = o->right ? mag : -mag;
    int w = en_walk4(o, hx, ys, n);
    o->vx = mag;
    return w;
}
/* A child of the object's own type; -1 when no slot is free */
static int child(const Obj *o, int role, int x, int y, int right, int vx, int vy)
{
    int s = en_spawn(o->stage, o->kd->type, x, y, right);
    if (s < 0) return -1;
    W(O_PHASE + s, role);
    en_set_speed(s, vx, vy);
    return s;
}
static void move_player_by(int stage, int32_t dx, int32_t dy)
{
    if (dx) en_push_player(stage, dx);
    if (dy) {
        int32_t y = en_get_y(0) + dy;
        W(O_YPAGE, (uint8_t)(y >> 16)); W(O_Y, (uint8_t)(y >> 8)); W(O_YSUB, (uint8_t)y);
    }
}
/* MM4's rider code (entity_check_ladder at y - 19 / - 20): a player standing on the
 * platform (MM6 inbox $20 from his last pass, his centre above ours) moves with it */
static int rider(const Obj *o, int32_t y0)
{
    int x, y; en_player_pos(&x, &y); (void)x;
    return R(O_INBOX + o->slot) == 0x20 && y < px(y0);
}
static void carry(Obj *o, int on, int32_t x0, int32_t y0)
{
    W(O_INBOX + o->slot, 0);
    if (on) move_player_by(o->stage, o->x - x0, o->y - y0);
}

/* ---- the lights (stage RAM) ----------------------------------------------
 * MM4: fade_state $0135 (1 fading out, $40 dark, $80 fading in), fade_delay $0136,
 * fade_amount $0137 (L_E429 / L_E469); the dark timer $0143 (bank3C:13-35, 600 frames).
 * Ours: [0] state, [1] amount, [2] delay, [3..4] dark timer, [5] the amount shown. */
enum { L_STATE, L_AMOUNT, L_DELAY, L_TLO, L_THI, L_SHOWN };
static void lights_out(void)              /* type $4C (3D:AA86) */
{
    uint8_t *m = en_stage_ram();
    if (m[L_STATE] & 0x7F) return;
    m[L_DELAY] = 0; m[L_AMOUNT] = 0x10; m[L_STATE] = 1;
    m[L_TLO] = 0x58; m[L_THI] = 0x02;     /* $0258 = 600 frames */
}
static void lights_on(void)               /* the bulb's last blast (3A:9F6B) */
{
    uint8_t *m = en_stage_ram();
    if (!m[L_STATE] || (m[L_STATE] & 0x80)) return;
    m[L_DELAY] = 0; m[L_AMOUNT] = 0x30; m[L_STATE] = 0x80;
}
void mm6_tick4_bright(void)
{
    uint8_t *m = en_stage_ram();
    if (R(O_TYPE + 0) == 0x03) memset(m, 0, 6);        /* (re)start: MM4 restarts with the lights on */
    if (m[L_STATE] == 0x40) {                           /* bank3C: the dark lasts 600 frames */
        int t = (m[L_TLO] | m[L_THI] << 8) - 1;
        m[L_TLO] = (uint8_t)t; m[L_THI] = (uint8_t)(t >> 8);
        if (!t) { m[L_DELAY] = 0; m[L_AMOUNT] = 0x30; m[L_STATE] = 0x80; }
    }
    if (m[L_STATE] & 0x80) {                            /* L_E469: fade in, $10 less every 5 frames */
        if (!m[L_DELAY]) {
            m[L_SHOWN] = m[L_AMOUNT]; m[L_DELAY] = 5;
            if (m[L_AMOUNT] < 0x10) m[L_STATE] = 0;
            m[L_AMOUNT] = (uint8_t)(m[L_AMOUNT] - 0x10);
        }
        --m[L_DELAY];
    } else if (m[L_STATE] && !(m[L_STATE] & 0x40)) {    /* L_E429: fade out, $10 more every 5 frames */
        if (!m[L_DELAY]) {
            m[L_SHOWN] = m[L_AMOUNT]; m[L_DELAY] = 5;
            m[L_AMOUNT] = (uint8_t)(m[L_AMOUNT] + 0x10);
            if (m[L_AMOUNT] == 0x50) m[L_STATE] = 0x40;
        }
        --m[L_DELAY];
    }
    mm6x4_bg_dim(BRIGHT_STAGE, m[L_SHOWN]);
}

/* ---- child roles shared by the types ------------------------------------- */
enum { FX = 0x80, BULB, EGG_NEW, EGG, HATCH, SPIT, SHOT_A8, BOMB_A9 };
/* MM4's explosion / debris sub $62 (ids 78-7C, then 0 = gone), or the bulb's blast
 * (aux = sub $4A): harmless */
static void fx(Obj *o)
{
    o->cls = 0; o->vx = o->vy = 0;
    W(O_INBOX + o->slot, 0);
    int id = o->aux == 0x4A && en_anim_frames(o, 0x4A) ? 0x4A : 0x62;
    int len = en_anim_len(o, id);
    en_anim(o, id, o->timer, 0);
    if (++o->timer >= len || !len) o->fate = 2;
}
static void become_fx(Obj *o) { o->fate = 0; o->phase = FX; o->timer = 0; o->aux = 0; o->cls = 0; o->hp = 0; o->flash = 0; fx(o); }

/* ---- $16 hopping platform (3A:$94E6) -------------------------------------
 * Solid (flags $D2, class 5, 36x16), not killable. SLEEP until stood on: then
 * moving right, phase timer 20, a random pattern (hops 3,2,2,2,3,2,3,3).
 * ACTIVE: the timer out -> next hop phase 0-5 (y +0,+3,0,0,-8,+8; next timer
 * 20,6,6,6,until landing,6); phase 4 launches (x 1.50 or 1.A1, y 4.00 or
 * 4.E5 up); phase 5 with no hops left reloads them and turns round. Gravity
 * with the phase's probe (v08 v06 v08 v0A v0A v06); in the air (or landing in
 * phase 4, which also ends the phase) the move h10 h0E h10 h12 h12 h0E; a wall
 * stops it, turns it and rolls a new pattern. Carries the rider. The anim is
 * held: hop phase n shows phase n of sub $63.
 * RAM: phase 0 first frame / 1 sleep / 2 active, aux = hop phase, timer = phase
 * timer, hp = pattern | hops left << 4, vx = x speed magnitude. */
static void hopper(Obj *o)
{
    static const int8_t k_xs[3] = {-11, 0, 11};
    static const int8_t k_foot[6] = {12, 8, 12, 16, 16, 8};
    static const int8_t k_rows[6][3] = {{-7, 0, 11}, {-7, 7, 7}, {-7, 0, 11}, {-7, 0, 15}, {-7, 0, 15}, {-7, 7, 7}};
    static const int8_t k_dy[6] = {0, 3, 0, 0, -8, 8};
    static const uint8_t k_dur[6] = {20, 6, 6, 6, 0, 6}, k_hops[8] = {3, 2, 2, 2, 3, 2, 3, 3};
    o->cls = 0x50; o->hitbox = (uint8_t)en_hitbox(36, 16);
    int32_t x0 = o->x, y0 = o->y;
    int on = rider(o, y0);
    if (o->phase == 0) { o->phase = 1; o->aux = 0; o->timer = 0; o->hp = 0; o->vx = 0; }
    int ph = o->aux % 6, pat = o->hp & 7, hops = o->hp >> 4 & 7;
    if (o->phase == 1) {
        if (on) {                                         /* wake: right, 20 frames, a pattern */
            o->phase = 2; o->right = 1; o->timer = 20; o->vx = 0;
            pat = en_rng4_mix(2, 0, 0) & 7; hops = k_hops[pat];   /* L_95C0: $E4 = $E6 + $E4 */
        }
    } else {
        if (o->timer && --o->timer == 0) {
            ph = (ph + 1) % 6;
            o->y += k_dy[ph] * 256;
            o->timer = k_dur[ph];
            if (ph == 4) {                                /* L_95D5: launch */
                int big = pat == 0 || pat == 4 || pat == 6 || pat == 7;
                o->vx = big ? 0x150 : 0x1A1;
                o->vy = -(big ? 0x400 : 0x4E5);
                hops = (hops - 1) & 7;
            } else if (ph == 5 && !hops) { hops = k_hops[pat]; o->right ^= 1; }
        }
        int land = en_fall4(o, k_foot[ph], -8, k_xs, 3);
        if (land && ph == 4) { o->timer = 1; o->vx = 0; }
        if ((!land || ph == 4) && walk_dir(o, o->vx, 12, k_rows[ph], 3)) {
            o->vx = 0; o->right ^= 1;
            pat = en_rng4_mix(2, 0, 0) & 7; hops = k_hops[pat];
        }
    }
    o->aux = ph; o->hp = pat | hops << 4;
    en_anim_hold(o, 0x63, ph);
    carry(o, on, x0, y0);
}

/* ---- $2F drop-away / $C9 swinging platform (3D:$A90D / $A980) -------------
 * Solid (flags $92, class 5, 36x20), not killable, never mirrored. WAIT until
 * the player touches it (MM4: his centre in the 24 x 20 box at y-1; here also
 * standing on it). Then x 1.4C px/f to the right with y following the 72 steps
 * of the arc $AA1F. $2F: x stops after step $47, then it falls (FF.00, gravity
 * $40) off the screen. $C9: at either end of the arc it turns (dir ^ 3) and
 * pauses 10 frames, and retraces the arc, forever. Carries the rider.
 * RAM: phase 0 wait / 1 ride, timer = arc cursor, aux = end pause, hp = anim. */
static const int8_t k_arc[72] = {
    6, 5, 4, 4, 2, 2, 3, 2, 1, 2, 1, 1, 1, 2, 0, 1, 2, 0, 1, 1, 0, 1, 0, 1,
    1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, -1, 0, 0, -1,
    0, -1, -1, 0, -1, -1, 0, -1, -1, -1, -1, -2, -1, -1, -1, -2, -2, -1, -4, -2, -2, -6, -5, -6};
/* MM4's rider test for these two (fixed $F95D, shape 2): the player's centre within
 * 24 px in x and 20 px in y of ours one pixel up. It also catches him from below or
 * the side, and MM4 then puts him on top (y - $14): swing_carry does the same, at
 * MM6's standing height (21 px above our origin). */
static int swing_box(const Obj *o, int32_t y0)
{
    int x, y; en_player_pos(&x, &y);
    return abs(x - px(o->x)) < 24 && abs(y - (px(y0) - 1)) < 20;
}
static void swing_carry(Obj *o, int on, int32_t x0)
{
    W(O_INBOX + o->slot, 0);
    if (on) move_player_by(o->stage, o->x - x0, (int32_t)(px(o->y) - 21 - px(en_get_y(0))) * 256);
}
static void swinger(Obj *o)
{
    int once = o->kd->type == 0x2F;
    o->cls = 0x50; o->hitbox = (uint8_t)en_hitbox(36, 20);
    o->right = 0;
    en_anim(o, once ? 0x2E : 0xAC, o->hp & 0xFF, 1);
    o->hp = (o->hp + 1) & 0x7F;
    int32_t x0 = o->x, y0 = o->y;
    int on = rider(o, y0) || swing_box(o, y0);
    if (o->phase == 0) {
        if (!on) { carry(o, 0, x0, y0); return; }
        o->phase = 1; o->aux = 0x40;                      /* dir right (bit 6) */
        o->vx = 0x14C; o->vy = 0x100;
    }
    if (once) {
        if (o->timer != 0x48) {
            o->x += o->vx;
            int c = o->timer++;
            o->y += k_arc[c] * 256;
            if (c == 0x47) o->vx = 0;
        } else {                                          /* entity_process_y_vel: free fall */
            o->y += o->vy;
            o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        }
        swing_carry(o, on, x0);
        return;
    }
    if (o->aux & 0x3F) { --o->aux; carry(o, 0, x0, y0); return; }   /* the end pause: no rider code */
    int out = (o->aux & 0x40) != 0, c = o->timer, turn;
    o->x += out ? 0x14C : -0x14C;
    if (out) { o->y += k_arc[c] * 256; o->timer = c + 1; turn = c == 0x47; }
    else { o->y -= k_arc[c] * 256; o->timer = c - 1; turn = c == 0; }
    if (turn) { o->timer = c; o->aux = (uint8_t)((o->aux ^ 0x40) & 0x40) | 10; }
    swing_carry(o, on, x0);
}

/* ---- $37 curling walker (3A:$9E3F); its death ($C8) frees the bulb $38 -----
 * Walks at 1.00 (h14: x+-12, y -11/0/11) over gravity (v08: y+12); every 64
 * walking frames it faces the player again. Off a ledge it curls (sub $2C,
 * phase 1, x speed 0) and drops; landed it waits for phase 3 (phase 2 is set),
 * then uncurls and walks on. A wall: hop (sub $2C, 4.25 up); a wall while
 * falling in the hop turns it and stops x. In sub $2C the even phases skip the
 * behaviour (the anim runs). Killed: debris (sub $62) and the bulb $38 (6.00 up,
 * gravity, no terrain) which, at its apex, makes three blasts 10 frames apart
 * ((0,0), (-8,+8), (+16,+16)) and then lights the room again.
 * RAM: phase $40 | the 64-frame counter, aux = anim phase | sub $2C (4) | reacting
 * (8), timer = var3, vx = speed magnitude. */
static void bulb(Obj *o)
{
    static const int8_t k_bx[3] = {0, -8, 16}, k_by[3] = {0, 8, 16};
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (!o->aux && !o->timer) {                           /* rising (entity_process_y_vel) */
        en_anim(o, 0x49, R(0xF3), 1);
        o->y += o->vy;
        o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        if (o->vy <= 0) return;
    } else if (--o->timer > 0) { o->hidden = 1; return; }
    o->hidden = 1;                                        /* inert: the next blast */
    int c = child(o, FX, px(o->x) + k_bx[o->aux % 3], px(o->y) + k_by[o->aux % 3], 0, 0, 0);
    if (c >= 0) W(O_AUX + c, 0x4A);                       /* 3A:9F38: the blast, type $80 sub $4A */
    o->timer = 10;
    if (++o->aux >= 3) { o->fate = 2; lights_on(); }
}
static void walker(Obj *o)
{
    static const int8_t k_xs[3] = {-11, 0, 11}, k_rows[3] = {-11, 0, 11};
    if (o->phase == 0) {
        o->phase = 0x40; o->hp = o->kd->hp; o->aux = 0; o->timer = 0; o->vx = 0x100;
        en_face_player(o);
    }
    o->cls = 0x10 | 4;                                    /* shape $D1 */
    int ph = o->aux & 3, curl = (o->aux & 4) != 0, react = (o->aux & 8) != 0, v3 = o->timer, hold = 0;
    if (!curl || (ph & 1)) {
        int land = en_fall4(o, 12, -8, k_xs, 3);          /* L_9E9A, probe v08 */
        if (!land) {
            hold = 1;
            if (!react) { o->vx = 0; react = 1; curl = 1; ph = 1; v3 = 0; }
        } else if (react) {
            if (ph == 3) { react = 0; curl = 0; ph = 0; v3 = 0; o->vx = 0x100; }
            else if (ph < 2) ph = 2;
        }
        if (walk_dir(o, o->vx, 12, k_rows, 3)) {
            if (!react) { curl = 1; ph = 0; v3 = 0; o->vy = -0x425; react = 1; }
            else if (o->vy > 0) { o->right ^= 1; o->vx = 0; }
        } else if (!react) {
            int c = ((o->phase & 0x3F) + 1) & 0x3F;
            o->phase = 0x40 | c;
            if (!c) en_face_player(o);
        }
    }
    en_anim_hold(o, curl ? 0x2C : 0x2B, ph);
    if (hold) v3 = 0; else anim_step(&ph, &v3, 4, 9);
    o->aux = ph | (curl ? 4 : 0) | (react ? 8 : 0); o->timer = v3;
    if (en_take_hits(o) == 2) {                           /* $C8: debris + the bulb */
        child(o, BULB, px(o->x), px(o->y), 0, 0, -0x600);
        become_fx(o);
    }
}

/* ---- $1C egg-dropping flier (3A:$992B); its death ($4C) turns the lights out
 * FLY (sub $4C, 12 x 3 f): 1.33 px/f the way it was spawned facing (the sprite is
 * never mirrored); each time the anim passes phase 0 it counts a loop; at 2
 * loops DROP (sub $4D, 4 x 3 f): hovers, phase 1 lays the egg $1D (y-16, 4.00
 * up with gravity, no terrain, hp 2, contact 4), phase 3 var3 2 -> FLY again
 * (loops 0). The puff (type $80 sub $4E) at phase 9 is not drawn (its anim is
 * not in the kind). Egg: at least 32 frames, then every 8th frame a coin flip
 * cracks it into five hatchlings $1E (contact 2, shots pass): right 1.50,
 * down-right 1.06/1.06, down 1.50, down-left, left.
 * RAM: phase 1 fly / 2 drop, aux = loops | dir right (bit 7), timer = anim t. */
static void egg(Obj *o)
{
    static const int16_t k_hx[5] = {-0x180, -0x10F, 0, 0x10F, 0x180}, k_hy[5] = {0, 0x10F, 0x180, 0x10F, 0};
    if (o->phase == EGG_NEW) { o->phase = EGG; o->hp = 2; o->timer = 0; o->aux = 32; }
    o->cls = 0x10 | 4; o->hitbox = (uint8_t)en_hitbox(12, 12);
    en_anim(o, 0x4F, R(0xF3), 1);
    o->y += o->vy;                                        /* entity_process_y_vel */
    o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
    if (en_take_hits(o) == 2) return;
    if (o->aux && --o->aux) return;
    o->timer = (o->timer + 1) & 0xFF;
    if (o->timer & 7 || en_rng4_mix(1, 2, 2) & 1) return;   /* $E6 = $E5 + $E6 */
    for (int i = 4; i >= 0; --i)
        child(o, HATCH, px(o->x), px(o->y), k_hx[i] > 0, k_hx[i], k_hy[i]);
    o->fate = 2;
}
static void hatchling(Obj *o)
{
    o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(10, 10);   /* shape $8F: shots pass */
    en_anim(o, 0x50, R(0xF3), 1);
    en_move_free(o);
    W(O_INBOX + o->slot, 0);
}
static void flier(Obj *o)
{
    if (o->phase == 0) {
        o->phase = 1; o->hp = o->kd->hp; o->timer = 0;
        o->aux = player_is_right(o) ? 0x80 : 0;           /* entity_set_facing at spawn */
    }
    o->cls = 0x10 | 6;                                    /* shape $C0 */
    o->right = 0;
    int t = o->timer, loops = o->aux & 0x7F, dir = o->aux & 0x80;
    if (o->phase == 1) {
        int ph = t / 3 % 12, v3 = t % 3;
        if (!ph && !v3) ++loops;
        if (loops >= 2) { o->phase = 2; t = 0; }
        else o->x += dir ? 0x133 : -0x133;
        en_anim(o, 0x4C, t, 1);
    } else {
        int ph = t / 3 % 4, v3 = t % 3;
        if (ph == 3 && v3 == 2) { o->phase = 1; loops = 0; t = 0; en_anim(o, 0x4C, 0, 1); }
        else {
            if (ph == 1 && !v3) child(o, EGG_NEW, px(o->x), px(o->y) - 16, 0, 0, -0x400);
            en_anim(o, 0x4D, t, 1);
        }
    }
    o->timer = (t + 1) & 0xFF; o->aux = (loops & 0x7F) | dir;
    if (en_take_hits(o) == 2) { lights_out(); become_fx(o); }   /* $4C */
}

/* ---- $4E totem with four mouths (3B:$A46D) --------------------------------
 * WATCH (anim held): faces the player; right under it (|dx| < 4) -> LEAP (5.A9
 * up, gravity, probe v1C y+36 / v1D y+9; landed -> WATCH, 64 frames). The
 * timer (20 the first time, then 64) out -> 1 in 4 stays (64 frames), else
 * OPEN: sub $79 runs (7 f per phase) to phase 5, then sub $7A (33 f per phase)
 * at a random phase 0-7 = the mouth; its var3 16 spits $4F (2.00 px/f, contact
 * 2, shots pass) from that mouth, var3 32 back to WATCH (sub $79 phase 0).
 * RAM: phase 1 watch / 2 open / 3 leap, aux = anim phase | sub $7A (8),
 * timer = decision timer, vx = var3. */
static void spit(Obj *o)
{
    o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(10, 10);
    en_anim(o, 0x7B, R(0xF3), 1);
    o->x += o->vx;
    W(O_INBOX + o->slot, 0);
}
static void totem(Obj *o)
{
    static const int8_t k_feet[2] = {-7, 7};
    static const int8_t k_my[8] = {-8, 8, -24, 8, 24, 8, -8, -8};   /* $A54D: mouth of each phase */
    if (o->phase == 0) { o->phase = 1; o->hp = o->kd->hp; o->timer = 20; o->aux = 0; o->vx = 0; }
    o->cls = 0x10 | 6;                                    /* shape $D7 */
    int ph = o->aux & 7, sub7a = (o->aux & 8) != 0, v3 = o->vx & 0xFF, hold = 0;
    switch (o->phase) {
    case 1:                                               /* $A477 */
        hold = 1;
        en_face_player(o);
        if (dx_player(o) < 4) { o->vy = -0x5A9; o->phase = 3; break; }
        if (--o->timer > 0) break;
        if (!(en_rng4_mix(1, 3, 3) & 3)) { o->timer = 64; break; }   /* $E7 = $E5 + $E7 */
        ++ph; o->phase = 2;
        break;
    case 2:                                               /* $A4BD */
        if (!sub7a) {
            if (ph == 5) { sub7a = 1; v3 = 0; ph = en_rng4_mix(2, 0, 0) & 7; }   /* $E4 = $E6 + $E4 */
        } else if (v3 == 16) {
            int s = child(o, SPIT, px(o->x) + (o->right ? 4 : -4), px(o->y) + k_my[ph], o->right, o->right ? 0x200 : -0x200, 0);
            (void)s;
            o->timer = 64;
        } else if (v3 == 32) { o->phase = 1; sub7a = 0; ph = 0; v3 = 0; }
        break;
    case 3:                                               /* $A534 */
        hold = 1;
        if (en_fall4(o, 36, 9, k_feet, 2)) { o->phase = 1; o->timer = 64; }
        break;
    }
    en_anim_hold(o, sub7a ? 0x7A : 0x79, ph);
    if (hold) v3 = 0; else anim_step(&ph, &v3, sub7a ? 8 : 6, sub7a ? 33 : 7);
    o->aux = ph | (sub7a ? 8 : 0); o->vx = v3;
    en_take_hits(o);
}

/* ---- $3D dormant ceiling popper (3B:$A030) --------------------------------
 * DORMANT (sub $09, shape $9C: contact 4, shots bounce): the player within 80 px,
 * or a shot touching it from above (MM4 deletes that shot), -> POP: sub $0A, hp 2,
 * shape $C0 (shootable), y + 8 (the puff $80 sub $62 is not drawn: not in the
 * kind). POPPED: gravity (v0E y+8 / v0F y-8, x +-7), the anim held in the air;
 * landed it plays; at phase 8 -> WALK (sub $0B): 20 frames still, then faces the
 * player once; gravity (v06 / v07) and on the ground 1.00 px/f (h1C x+-12, y +-7),
 * turning at walls.
 * RAM: phase 1 dormant / 2 popped / 3 walk, aux = anim phase or the walk delay,
 * timer = var3 / anim t. */
static int shot_above(const Obj *o)
{
    uint8_t v = R(O_INBOX + o->slot);
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return 0;
    for (int s = 1; s <= 7; ++s) {
        if (!R(O_TYPE + s)) continue;
        int sx = px(en_get_x(s)), sy = px(en_get_y(s));
        if (abs(sx - px(o->x)) < 16 && sy < px(o->y) && px(o->y) - sy < 24) return 1;
    }
    return 0;
}
static void popper(Obj *o)
{
    static const int8_t k_x7[2] = {-7, 7}, k_x11[3] = {-11, 0, 11}, k_rows[2] = {-7, 7};
    if (o->phase == 0) { o->phase = 1; o->timer = 0; o->aux = 0; }
    switch (o->phase) {
    case 1:
        o->cls = 0x60 | 4;
        en_anim(o, 0x09, o->timer, 1);
        o->timer = (o->timer + 1) & 0xFF;
        if (dx_player(o) < 80 || shot_above(o)) {
            o->phase = 2; o->hp = 2; o->y += 8 << 8; o->vy = 0x100; o->aux = 0; o->timer = 0;
            o->cls = 0x10 | 4; o->hitbox = (uint8_t)en_hitbox(20, 20);
        }
        W(O_INBOX + o->slot, 0);
        return;
    case 2: {
        int ph = o->aux, v3 = o->timer;
        if (!en_fall4(o, 8, -8, k_x7, 2)) v3 = 0;
        else if (ph == 8) { o->phase = 3; o->aux = 20; o->timer = 0; o->vy = 0; en_anim_hold(o, 0x0B, 0); break; }
        else anim_step(&ph, &v3, 9, 5);
        en_anim_hold(o, 0x0A, ph);
        o->aux = ph; o->timer = v3;
        break;
    }
    case 3:
        en_anim(o, 0x0B, o->timer, 1);
        o->timer = (o->timer + 1) & 0xFF;
        if (o->aux) { if (!--o->aux) en_face_player(o); break; }
        if (en_fall4(o, 8, -8, k_x11, 3) && walk_dir(o, 0x100, 12, k_rows, 2)) o->right ^= 1;
        break;
    }
    o->cls = 0x10 | 4; o->hitbox = (uint8_t)en_hitbox(20, 20);
    en_take_hits(o);
}

/* ---- $A7 two-attack gunner (3B:$B430; also Dust's) --------------------------
 * CHOOSE (sub $60): after the rest (60 frames) and at anim phase 0 var3 0: attack
 * B if A ran twice in a row, A if B ran twice, else a coin flip.
 * A (sub $61, x3): faces the player; phase 3 -> phase 4 and lobs a bomb $A9
 * ((+8,-28) facing left / (-8,-28) right, 4.00 up with gravity, x = |dx| / 40
 * (|dx| < 96) or / 50, no terrain); phase 5 -> sub $60, 32 frames, then sub $61
 * again (the anim not reset). B (sub $62, x2): faces the player; phase 9 ->
 * phase 10 and fires $A8 ((-8,+28) / (+8,+28), 4.00 px/f); phase 15 -> again.
 * Then REST. Children: contact 2, shots pass.
 * RAM: phase = state (1 choose, 2 A, 3 B) | sub (0/1/2 << 2) | repeats << 4,
 * timer = delay, aux = anim phase | var3 << 4, vx = A streak, vy = B streak. */
static void a7_child(Obj *o)
{
    o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(10, 10);
    W(O_INBOX + o->slot, 0);
    if (o->phase == SHOT_A8) { en_anim_hold(o, 0x08, 0); o->x += o->vx; return; }
    en_anim_hold(o, 0x63, 0);
    o->y += o->vy;                                        /* entity_process_y_vel */
    o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
    o->x += o->vx;
}
static void gunner(Obj *o)
{
    static const uint8_t k_sub[3] = {0x60, 0x61, 0x62}, k_n[3] = {2, 6, 16}, k_d[3] = {9, 9, 5};
    if (o->phase == 0) { o->phase = 1; o->hp = o->kd->hp; o->timer = 0; o->aux = 0; o->vx = o->vy = 0; en_face_player(o); }
    o->cls = 0x10 | 6;                                    /* shape $EE */
    int st = o->phase & 3, sub = o->phase >> 2 & 3, rep = o->phase >> 4 & 3;
    int ph = o->aux & 15, v3 = o->aux >> 4, sa = o->vx & 0xFF, sb = o->vy & 0xFF, rest = 0;
    switch (st) {
    case 1:                                               /* $B434 */
        if (o->timer && --o->timer) break;
        if (ph || v3) break;
        {
            int b = sa == 2 ? 1 : sb == 2 ? 0 : en_rng4_mix(2, 3, -1) & 1;   /* ($E6 + $E7) & 1 */
            st = b ? 3 : 2; rep = b ? 2 : 3; sub = b ? 2 : 1;
        }
        break;
    case 2:                                               /* $B475: lob */
        en_face_player(o);
        if (o->timer) { if (--o->timer) break; sub = 1; }
        if (ph == 3) {
            ph = 4;
            int dx = dx_player(o) & 0xFF, t = dx < 0x60 ? 40 : 50;
            int v = (dx << 8) / t;
            child(o, BOMB_A9, px(o->x) + (o->right ? -8 : 8), px(o->y) - 28, o->right, o->right ? v : -v, -0x400);
        } else if (ph == 5) {
            sub = 0; ph = 0; v3 = 0;
            if (--rep) o->timer = 32;
            else { sb = 0; ++sa; rest = 1; }
        }
        break;
    case 3:                                               /* $B50A: shoot */
        en_face_player(o);
        if (ph == 9) {
            ph = 10;
            child(o, SHOT_A8, px(o->x) + (o->right ? 8 : -8), px(o->y) + 28, o->right, o->right ? 0x400 : -0x400, 0);
        } else if (ph == 15) {
            if (--rep) { ph = 0; v3 = 0; }
            else { sa = 0; ++sb; rest = 1; }
        }
        break;
    }
    if (rest) { st = 1; o->timer = 60; sub = 0; ph = 0; v3 = 0; }  /* L_B531 */
    if (en_anim_frames(o, k_sub[sub])) en_anim_hold(o, k_sub[sub], ph);
    else en_anim_hold(o, 0x60, ph & 1);                   /* a kind without the attack anims */
    anim_step(&ph, &v3, k_n[sub], k_d[sub]);
    o->phase = st | sub << 2 | (rep & 3) << 4;
    o->aux = ph | v3 << 4; o->vx = sa; o->vy = sb;
    en_take_hits(o);
}

/* ---- $60 decoration (3A:$8823: anim only, no contact) --------------------- */
static void deco(Obj *o)
{
    o->cls = 0;
    en_anim(o, 0x26, R(0xF3), 1);
    W(O_INBOX + o->slot, 0);
}

/* ---- dispatch ------------------------------------------------------------ */
static void child_ai(Obj *o)
{
    switch (o->phase) {
    case FX: fx(o); break;
    case BULB: bulb(o); break;
    case EGG_NEW: case EGG: egg(o); break;
    case HATCH: hatchling(o); break;
    case SPIT: spit(o); break;
    case SHOT_A8: case BOMB_A9: a7_child(o); break;
    default: o->fate = 2; break;
    }
}
static void ai_16(Obj *o) { hopper(o); }
static void ai_1c(Obj *o) { if (o->phase >= 0x80) child_ai(o); else flier(o); }
static void ai_2f(Obj *o) { swinger(o); }
static void ai_37(Obj *o) { if (o->phase >= 0x80) child_ai(o); else walker(o); }
static void ai_3d(Obj *o) { popper(o); }
static void ai_4e(Obj *o) { if (o->phase >= 0x80) child_ai(o); else totem(o); }
static void ai_60(Obj *o) { deco(o); }
static void ai_a7(Obj *o) { if (o->phase >= 0x80) child_ai(o); else gunner(o); }

AiFn mm6_ai4_bright(uint8_t mm4)
{
    switch (mm4) {
    case 0x16: return ai_16;
    case 0x1C: return ai_1c;
    case 0x2F: case 0xC9: return ai_2f;
    case 0x37: return ai_37;
    case 0x3D: return ai_3d;
    case 0x4E: return ai_4e;
    case 0x60: return ai_60;
    case 0xA7: return ai_a7;
    default: return NULL;
    }
}
