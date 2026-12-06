/* MM4 enemies of Skull Man's stage (mm6_enemies_ai.h; owners of shared types:
 * tools/crossover/enemies/MM6_OBJECT_NOTES.md). Numbers: MM4_ENEMIES_4-7.md and
 * bank3B.asm (addresses below).
 *
 * Types here: $3E ball dispenser (+ $3F accelerating ball), $62 dodging
 * thrower (+ $63 lobbed shot), $69 shielded about-face turret (+ $6A lobbed
 * shot), $9C hopping biter, $BD wave flyer generator (+ $BE flyer). $48 and
 * $8E are their owners'; $42 / $C1 are not enemies here.
 *
 * MM4 anims are run as MM4 runs them (the AI reads and holds the anim phase
 * and its sub-frame var3): aux low nibble = anim phase, timer = var3; a frame
 * of the anim lasts (ticks + 1) frames = en_anim_len / en_anim_frames.
 * Children are spawned as the parent's type and marked phase | $80. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

int mm6_weapons_mm4_damage(int mm4_type, uint8_t shot);   /* mm6_weapons.c (weak stub in mm6_enemies.c) */

enum { INIT = 0x40, CHILD = 0x80 };

/* ---- shared helpers ------------------------------------------------------ */
static int solid4(const Obj *o, int dx, int dy) { int c = en4_coll(o->stage, px(o->x) + dx, px(o->y) + dy); return c > 0 && (c & 1); }
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int dy_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(y - px(o->y)); }
static int ad(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int ph(const Obj *o) { return o->aux & 15; }
static void set_sub(Obj *o) { o->aux &= 0xF0; o->timer = 0; }   /* entity_set_subtype: phase 0, var3 0 */
/* the anim engine after the AI: var3 counts to (ticks + 1), then the phase steps
 * (looping); hold = the AI zeroed var3 this frame */
static void anim_step(Obj *o, int id, int hold)
{
    int n = en_anim_frames(o, id);
    if (n && !hold && ++o->timer >= ad(o, id)) {
        o->timer = 0;
        o->aux = (o->aux & 0xF0) | ((ph(o) + 1) % n);
    }
    if (hold) o->timer = 0;
    en_anim_hold(o, id, ph(o));
}
/* entity_move_down / _up: sp px (8.8), then the probe row; solid snaps. 1 = hit */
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
/* entity_move_right / _left: sp toward the facing, wall column at +-hx; solid snaps */
static int hmove4(Obj *o, int sp, int hx, const int8_t *ys, int n)
{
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
/* entity_player_collide ($F0F8): gravity move (MM4 $40); 1 = landed */
static int fall4(Obj *o, int foot, int head, const int8_t *xs, int n)
{
    o->y += o->vy;
    int down = o->vy > 0, off = down ? foot : head, y = px(o->y) + off;
    for (int i = 0; i < n; ++i)
        if (solid4(o, xs[i], off)) {
            o->y = (int32_t)(down ? (y & ~15) - foot : (y & ~15) + 16 - head) << 8;
            o->vy = 0x100;
            return down;
        }
    o->vy += 0x40;
    if (o->vy > 0x700) o->vy = 0x700;
    return 0;
}
/* a child's own weapon damage (its MM4 type and buster value; the kind's hp is the parent's) */
static int hits4(Obj *o, int type, int buster)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (!v || v == 0x20 || v == 0x30 || v == 0x40 || (R(O_CLASS + o->slot) >> 4) == 6) return 0;
    int w = v >> 4, dmg = w == 1 ? buster * (v & 0x0F) : (v & 0x0F), d4;
    if (v == 0x14) dmg = 2 * (buster ? buster : 1);
    else if (w == 0xE && (d4 = mm6_weapons_mm4_damage(type, v)) >= 0) dmg = d4 >= 0x80 ? 0 : d4;
    if (!dmg || (w == 1 && !buster)) return 0;
    o->flash = 1; SOUND(0x35);
    o->hp -= dmg;
    if (o->hp <= 0) { o->hp = 0; o->fate = 1; return 2; }
    return 1;
}
static int count_children(const Obj *o)
{
    int n = 0, t = R(O_TYPE + o->slot);
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) n += R(O_TYPE + s) == t && (R(O_PHASE + s) & CHILD);
    return n;
}
/* spawn a child of our type at our position + (dx, dy); its speeds and role */
static int child(Obj *o, int dx, int dy, int right, int vx, int vy, int role)
{
    int s = en_spawn(o->stage, o->kd->type, px(o->x) + dx, px(o->y) + dy, right);
    if (s < 0) return -1;
    en_set_speed(s, vx, vy);
    W(O_PHASE + s, CHILD | role); W(O_TIMER + s, 0); W(O_AUX + s, 0);
    return s;
}
/* a player shot (slots 1-7) overlapping our weapon range (weapon_fire_check $FA34) */
static int shot_near(const Obj *o, int rx, int ry)
{
    for (int s = 1; s <= 7; ++s) {
        if (!R(O_TYPE + s) || !R(O_CLASS + s)) continue;
        if (abs(px(en_get_x(s)) - px(o->x)) < rx && abs(px(en_get_y(s)) - px(o->y)) < ry) return s;
    }
    return 0;
}
/* the placement's spawn flags (bank $38 $817F[code]) from MM4's spawn list
 * (stage bank $27: $B100 screen, $B180 x, $B200 y, $B280 code); bit $40 =
 * hflip (faces right). -1 if not found. Skull's MM6 pages are its screens. */
static int spawn_flags(const Obj *o)
{
    const uint8_t *rom = en_mm4();
    if (!rom) return -1;
    const uint8_t *b = rom + 0x27 * 0x2000, *t = rom + 0x38 * 0x2000;
    int x = px(o->x), y = px(o->y), best = -1, bd = 25;
    for (int i = 0; i < 128 && b[0x1100 + i] != 0xFF; ++i) {
        int code = b[0x1280 + i];
        if (b[0x1100 + i] != (x >> 8) || t[0x020F + code] != o->kd->type) continue;
        int d = abs(b[0x1180 + i] - (x & 0xFF)) + abs(b[0x1200 + i] - y);
        if (d < bd) { bd = d; best = t[0x017F + code]; }
    }
    return best;
}

/* ---- $3E ball dispenser (3B:$A0DC) ---------------------------------------
 * Shut (anim $64 held at phase 0) while a delay counts; when it expires the
 * next one comes from $A185 at random, and if the player is within 32 px
 * vertically and fewer than 3 balls are out it opens (phase 1); at phase 2
 * var3 3 it releases a $3F (sub $65) at offset $29/$2A (-+16, -20), dir up and
 * toward its facing at 1.6A px/f per axis; the anim then wraps shut. The facing
 * is the placement's (flags $D0 / $90). Shape $CD: hp 4, contact 6.
 * Fields: aux = anim phase, timer = var3, vx = delay.
 *
 * $3F ball (3B:$A18D): vertical move (probe $16: y+6, x+-7 / $17: y-6); a
 * floor or ceiling -> sub $66 (flash), vertical reversed; else horizontal move
 * (probe $20: x+-8, y+-5), a wall flips it. Either speeds both axes up by
 * 0.66 sub (0.4 px/f) while under 5 px/f. $66 -> $65 after its first phase.
 * Shape $CE: contact 1, hp 1. phase = CHILD | dir bits (1 right, 2 left,
 * 4 down, 8 up); aux bit 4 = sub $66; vx = speed (8.8, both axes). */
static void ball(Obj *o)
{
    static const int8_t k_xs[2] = {-7, 7}, k_ys[2] = {-5, 5};
    int dir = o->phase & 15;
    if (!(o->aux & 0x20)) { o->aux = 0x20; o->hp = 1; o->vx = 0x16A; }
    o->cls = 0x10 | 1;
    o->hitbox = (uint8_t)en_hitbox(12, 12);
    if ((o->aux & 0x10) && ph(o)) { o->aux &= ~0x10; set_sub(o); }
    int sp = o->vx, bounce = 0;
    o->right = dir & 1;
    if (vmove4(o, sp, (dir & 4) != 0, 6, -6, k_xs, 2)) {
        o->aux |= 0x10; set_sub(o);
        dir ^= 0x0C;
        bounce = 1;
    } else if (hmove4(o, sp, 8, k_ys, 2)) {
        dir ^= 3;
        bounce = 1;
    }
    if (bounce && (sp >> 8) < 5) o->vx = sp + 0x66;
    o->phase = CHILD | dir;
    o->right = dir & 1;
    anim_step(o, o->aux & 0x10 ? 0x66 : 0x65, 0);
    hits4(o, 0x3F, 1);
}
static void dispenser(Obj *o)
{
    static const uint8_t k_delay[8] = {0x5A, 0x3C, 0x28, 0x78, 0x5A, 0x28, 0x3C, 0x3C};
    if (o->phase & CHILD) { ball(o); return; }
    if (!(o->phase & INIT)) {
        int f = spawn_flags(o);
        if (f >= 0) o->right = (f & 0x40) != 0;
        o->phase = INIT; o->aux = 0; o->timer = 0; o->vx = 0;
    }
    o->cls = 0x10 | 6;
    o->hitbox = (uint8_t)en_hitbox(28, 28);
    int hold = 0;
    if (ph(o) == 0) {
        hold = 1;
        if (o->vx && --o->vx) goto done;
        o->vx = k_delay[en_rng4_mix(0, 2, 2) & 7];            /* L_A0F0: $E6 = $E4 + $E6 */
        if (dy_player(o) >= 32 || count_children(o) >= 3) goto done;
        o->aux = (o->aux & 0xF0) | 1;                     /* open up (this frame's var3 runs) */
        hold = 0;
    } else if (ph(o) == 2 && o->timer == 3) {
        int r = o->right;
        child(o, r ? 16 : -16, -20, r, r ? 0x16A : -0x16A, -0x16A, 8 | (r ? 1 : 2));
    }
done:
    anim_step(o, 0x64, hold);
    en_take_hits(o);
}

/* ---- $62 dodging thrower (3B:$AACC) --------------------------------------
 * Enemy hp pinned at 3 every frame; faces the player every frame.
 * WATCH (sub $94): a player shot overlapping it (weapon_fire_check) -> DUCK.
 *   Else at phase 0 the fire delay holds the anim (64 frames); at its end the
 *   anim runs; at phase 4 var3 3 it throws a $63, at phase 8 var3 3 the cycle
 *   resets with a new 64-frame delay.
 * DUCK (sub $95): shape $8D (contact, not shootable) while it collapses; at
 *   phase 2 shape 0 (no contact) for 64 frames (anim held), then it rebuilds;
 *   at phase 11: shape $CD and WATCH (sub $94).
 * $63 (3B:$ABCF): offset $3D/$3E (-+20, -8) by facing; speed by the player's
 *   range ($ABB6: >= 80 / 56 / 32 / 16 px), up and forward, MM4 gravity, no
 *   terrain. Shape $8F: contact 2, shots pass. Anim $96.
 * Fields: phase = INIT | 1 duck; aux = anim phase, timer = var3, vx = fire
 * delay, vy = duck hold. */
static void lob(Obj *o, int id)
{
    o->cls = 0xD0 | 2;
    o->hitbox = (uint8_t)en_hitbox(10, 10);
    o->x += o->vx; o->y += o->vy;
    o->vy += 0x40;
    if (o->vy > 0x700) o->vy = 0x700;
    en_anim(o, id, o->aux, 1);
    o->aux = (o->aux + 1) & 0xFF;
}
static void thrower(Obj *o)
{
    static const uint8_t k_thr[5] = {0x00, 0x10, 0x20, 0x38, 0x50};
    static const uint16_t k_vx[5] = {0x000, 0x130, 0x200, 0x264, 0x2D0}, k_vy[5] = {0x200, 0x2D4, 0x2D4, 0x374, 0x3DE};
    if (o->phase & CHILD) { lob(o, 0x96); return; }
    if (!(o->phase & INIT)) { o->phase = INIT; o->aux = 0; o->timer = 0; o->vx = o->vy = 0; }
    int hold = 0;
    uint8_t in = R(O_INBOX + o->slot);                    /* a shot touching it (before en_take_hits takes it) */
    int touched = in && in != 0x20 && in != 0x30 && in != 0x40;
    if (en_take_hits(o) == 2) return;                     /* only a hit of 3+ at once */
    o->hp = 3;                                            /* pinned: it rebuilds */
    if (!(o->phase & 1)) {
        o->cls = 0x10 | 4;                                /* shape $CD */
        o->hitbox = (uint8_t)en_hitbox(28, 28);
        en_face_player(o);
        if (touched || shot_near(o, 18, 18)) {
            o->phase = INIT | 1; set_sub(o);
            anim_step(o, 0x95, 0);
            return;
        }
        if (ph(o) == 0) {
            if (!o->vx) o->vx = 64;                       /* L_AB1B */
            else if (--o->vx) hold = 1;
            else o->aux = (o->aux & 0xF0) | 1;            /* start the throw */
        } else if (o->timer == 3) {
            if (ph(o) == 4) {
                int d = dx_player(o), c = 4;
                while (c && d < k_thr[c]) --c;
                int r = o->right;
                child(o, r ? 20 : -20, -8, r, r ? k_vx[c] : -k_vx[c], -k_vy[c], 0);
            } else if (ph(o) == 8) {
                o->aux &= 0xF0; o->timer = 0; o->vx = 64;
            }
        }
        anim_step(o, 0x94, hold);
        return;
    }
    /* DUCK ($AB70) */
    if (o->vy) {
        if (--o->vy) { hold = 1; goto duck_done; }
        o->aux = (o->aux & 0xF0) | ((ph(o) + 1) & 15);
    }
    o->cls = 0x60 | 4;                                    /* shape $8D: contact, shots bounce */
    if (ph(o) == 2) {
        o->cls = 0;                                       /* shape 0: untouchable */
        o->vy = 64;
        hold = 1;
    } else if (ph(o) == 11) {
        o->cls = 0x10 | 4;
        o->phase = INIT; set_sub(o);
        anim_step(o, 0x94, 0);
        return;
    }
duck_done:
    if (hold && ph(o) == 2) o->cls = 0;
    anim_step(o, 0x95, hold);
}

/* ---- $69 shielded about-face turret (3B:$AC95) ---------------------------
 * The type-$48 shield (L_A436): a shot from the side it faces hurts it, one
 * from behind bounces. GUARD (sub $72): a 64-frame delay; then, the player
 * behind it -> TURN (sub $73; the sprite is never flipped). TURN: at var3 5
 * of phase 8 it lobs a $6A backward (offset $44 / $45: -+12, -16; speed by
 * range: >= 64 px 2.00 / 5.A9 up, >= 48 2.00 / 2.00, else 1.00 / 2.00), at
 * phase 9 -> GUARD with the delay. Facing from the placement (flags $D0 / $90).
 * Shape $D0: hp 3, contact 6. $6A: shape $8F, contact 2, anim $18, gravity.
 * Fields: phase = INIT | 1 turning; aux = anim phase, timer = var3, vx = delay. */
static void turret(Obj *o)
{
    static const uint16_t k_vx[3] = {0x200, 0x200, 0x100}, k_vy[3] = {0x5A9, 0x200, 0x200};
    if (o->phase & CHILD) { lob(o, 0x18); return; }
    if (!(o->phase & INIT)) {
        int f = spawn_flags(o);
        if (f >= 0) o->right = (f & 0x40) != 0;
        o->phase = INIT; o->aux = 0; o->timer = 0; o->vx = 0;
    }
    /* L_A436: vulnerable to shots on its facing side, shielded behind (MM6 has
     * one class per object: shielded while a shot is on the back side) */
    int back = 0;
    for (int s = 1; s <= 7; ++s) {
        if (!R(O_TYPE + s) || !R(O_CLASS + s)) continue;
        int sx = px(en_get_x(s)) - px(o->x);
        if (abs(px(en_get_y(s)) - px(o->y)) < 32 && abs(sx) < 64 && (o->right ? sx < 0 : sx > 0)) back = 1;
    }
    o->cls = (back ? 0x60 : 0x10) | 6;
    o->hitbox = (uint8_t)en_hitbox(36, 28);
    if (!(o->phase & 1)) {
        if (!o->vx || !--o->vx) {
            int x, y; en_player_pos(&x, &y);
            if (o->right ? x < px(o->x) : x > px(o->x)) { o->phase = INIT | 1; set_sub(o); anim_step(o, 0x73, 0); goto hits; }
        }
        anim_step(o, 0x72, 0);
        goto hits;
    }
    if (o->timer == 5) {
        if (ph(o) == 8) {
            int d = dx_player(o), c = d >= 64 ? 0 : d >= 48 ? 1 : 2, r = !o->right;
            child(o, r ? 12 : -12, -16, r, r ? k_vx[c] : -k_vx[c], -k_vy[c], 0);
        } else if (ph(o) == 9) {
            o->vx = 64; o->phase = INIT; set_sub(o);
            anim_step(o, 0x72, 0);
            goto hits;
        }
    }
    anim_step(o, 0x73, 0);
hits:
    en_take_hits(o);
}

/* ---- $9C hopping biter (3B:$B2A3) ----------------------------------------
 * SLEEP (sub $63, inert: not drawn, no contact) until the player is within
 * 64 px. STALK: ent_hp (0 from the spawn) -> falls (probe $06: y+8, x -11/0/11;
 * $07: y-8; gravity $40); landing -> sub $61 (held), 20 frames, then faces the
 * player -> HOP. HOP (sub $61, 8 phases x5): shape by phase ($B376: $C0, $F9
 * at phases 4-5); at var3 4 of odd phases it steps 4 px forward; no floor
 * ahead (probe $18: y+8, x+-15) or a wall (probe base $B36E by phase:
 * x+-12 / 16 / 20, y+-7) turns it. Shape $C0: hp 2, contact 4.
 * Fields: phase = INIT | state; aux = anim phase, timer = var3, vx = delay,
 * vy = fall speed. */
enum { B_SLEEP, B_STALK, B_HOP };
static void biter(Obj *o)
{
    static const int8_t k_feet[3] = {-11, 0, 11};
    static const uint8_t k_wall[8] = {12, 12, 16, 16, 20, 20, 16, 16}, k_wide[8] = {0, 0, 0, 0, 1, 1, 0, 0};
    if (!(o->phase & INIT)) { o->phase = INIT | B_SLEEP; o->aux = 0; o->timer = 0; o->vx = o->vy = 0; }
    int st = o->phase & 3;
    if (st == B_SLEEP) {
        o->hidden = 1; o->cls = 0;
        en_anim_hold(o, 0x63, 0);
        if (dx_player(o) >= 64) return;
        o->vy = 0;
        o->phase = INIT | B_STALK;
        return;
    }
    o->cls = 0x10 | 4;
    o->hitbox = (uint8_t)(k_wide[ph(o) & 7] && st == B_HOP ? en_hitbox(24, 20) : en_hitbox(20, 20));
    if (st == B_STALK) {
        int sub61 = (o->aux & 0x10) != 0;
        if (o->vx) {
            if (!--o->vx) { en_face_player(o); o->phase = INIT | B_HOP; }
            anim_step(o, 0x61, 1);
        } else if (fall4(o, 8, -8, k_feet, 3)) {
            o->aux = 0x10; o->timer = 0; o->vx = 20;      /* sub $61: biting */
            anim_step(o, 0x61, 0);
        } else anim_step(o, sub61 ? 0x61 : 0x63, 0);
        en_take_hits(o);
        return;
    }
    /* HOP ($B2F7) */
    if (o->timer == 4 && (ph(o) & 1)) {
        o->x += o->right ? 0x400 : -0x400;
        if (!solid4(o, o->right ? 15 : -15, 8)) o->right = !o->right;
        else {
            int w = o->right ? k_wall[ph(o) & 7] : -k_wall[ph(o) & 7];
            if (solid4(o, w, -7) || solid4(o, w, 7)) o->right = !o->right;
        }
    }
    anim_step(o, 0x61, 0);
    en_take_hits(o);
}

/* ---- $BD wave flyer generator (3B:$B8C4) ----------------------------------
 * Invisible. A 16-bit countdown from 0 (so the first flyer comes at once),
 * reloaded with 556: spawns a $BE at x = camera + 248 at the player's y,
 * flying up-left at 0.80 px/f per axis, legs of 30 frames.
 * $BE (3B:$B94E): flies raw; every 30 frames the vertical part cycles
 * $B973 (up, down, down, up). Shape $D1: hp 1, contact 4. Anim $1C.
 * Fields: generator vx = countdown. Flyer phase = CHILD | wave step,
 * timer = leg, aux = anim clock. */
static void flyer(Obj *o)
{
    static const uint8_t k_up[4] = {1, 0, 0, 1};
    if (!(o->aux & 0x80)) { o->aux = 0x80; o->hp = 1; if (!o->timer) o->timer = 30; }
    o->cls = 0x10 | 4;
    o->hitbox = (uint8_t)en_hitbox(20, 28);
    o->right = o->vx > 0;
    o->x += o->vx; o->y += o->vy;
    if (!--o->timer) {
        int k = ((o->phase & 3) + 1) & 3;
        o->phase = CHILD | k;
        o->vy = k_up[k] ? -0x80 : 0x80;
        o->timer = 30;
    }
    en_anim(o, 0x1C, o->aux & 0x7F, 1);
    o->aux = 0x80 | (((o->aux & 0x7F) + 1) % 104);   /* 8 frames x 13 */
    hits4(o, 0xBE, 1);
}
static void generator(Obj *o)
{
    if (o->phase & CHILD) { flyer(o); return; }
    if (!(o->phase & INIT)) { o->phase = INIT; o->vx = 0; }
    o->hidden = 1; o->cls = 0;
    if (--o->vx >= 0) return;
    o->vx = 0x22C;
    int x, y; en_player_pos(&x, &y);
    int s = en_spawn(o->stage, o->kd->type, CAM_X + 248, y, 0);
    if (s < 0) return;
    en_set_speed(s, -0x80, -0x80);
    W(O_PHASE + s, CHILD); W(O_TIMER + s, 30); W(O_AUX + s, 0);
}

AiFn mm6_ai4_skull(uint8_t mm4)
{
    switch (mm4) {
    case 0x3E: return dispenser;
    case 0x62: return thrower;
    case 0x69: return turret;
    case 0x9C: return biter;
    case 0xBD: return generator;
    default: return NULL;
    }
}
void mm6_tick4_skull(void) {}
