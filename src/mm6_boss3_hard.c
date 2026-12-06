/* Mega Man 3's Hard Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm3/MM3_BOSSES.md). Body and projectiles: MM3 type $4A.
 *
 * MM3 (bank07, routine $D0): faces the player through anim $2C (12 states)
 * and fires a Hard Knuckle at its states 5 and 8; at state 11 he jumps (8.68
 * up, x speed from the distance: farther = faster), first crouching 30
 * frames. In the air, once |dx| < 8 he stops, plays anim $30 to its state 3
 * and drops at 5 px/f (SFX $30 every frame of the drop: MM6's Wily Machine 6
 * stomp $60 here). Landing (either way) stuns the player (MM3 state $0F) for
 * the 60-frame shake (hitbox $CA), then a 4.9E hop (hitbox $D0) releases him;
 * 16 frames of crouch, then again. Hard Knuckle ($D1): aimed at 3.4C px/f; 12 frames after
 * passing within 12 px of the player (x) it stops, turns (anim $2E) and is
 * aimed at him once more. Contact 3, cannot be shot.
 *
 * The shake: MM3 moves scroll_y by 2 every other frame; MM6's NMI adds
 * $069C to its y scroll (3F:C049), and its stage setup clears it (3E:03B4).
 *
 * The stun: no input reaches the player (stun_input); MM6 still moves him
 * (gravity, a slide or knockback runs out), as MM3's player_stunned keeps his
 * gravity.
 *
 * RAM: phase = state | DIVE (the drop started) | STUN (player stunned); timer = MM3's var1 (crouch) /
 * var3 (shake) / var2 (cooldown); aux = frames since the anim started; vx =
 * jump x speed (magnitude).
 * The fist: phase FIST | TURN | NEAR | DONE, timer its 12-frame delay. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

enum { TYPE = 0x4A };
enum { INIT = 0, THROW = 1, JUMP = 2, SHAKE = 3, COOL = 4, STATE = 7, DIVE = 0x10, STUN = 0x20 };
enum { FIST = 0x80, TURN = 0x01, NEAR = 0x10, DONE = 0x20 };
#define CONTACT 6

#define SHAKE_Y 0x069C
static void shake(int on) { W(SHAKE_Y, on ? 2 : 0); }

static int solid_at(const Obj *o, int dx, int dy) { return en_solid(en_tile_here(o, dx, dy)); }
static int floor_at(const Obj *o, int y) { return solid_at(o, -16, y) || solid_at(o, 0, y) || solid_at(o, 16, y); }
/* MM3 move_vertical_gravity, floor probe $26 (y+20, x -16/0/+16), ceiling $27 (y-20) */
static int move_y_gravity(Obj *o)
{
    o->y += o->vy;
    int y = px(o->y);
    if (o->vy > 0 && floor_at(o, 20)) {
        o->y = (int32_t)(((y + 20) & ~15) - 20) << 8;
        o->vy = 0x55;
        return 1;
    }
    if (o->vy < 0 && floor_at(o, -20)) {
        o->y = (int32_t)((((y - 20) & ~15) + 16) + 20) << 8;
        o->vy = 0x55;
        return 0;
    }
    o->vy += 0x55; if (o->vy > 0x700) o->vy = 0x700;
    return 0;
}
/* move_down_collide at a fixed speed, probe $26 */
static int move_down(Obj *o, int speed)
{
    o->y += speed;
    int y = px(o->y);
    if (!floor_at(o, 20)) return 0;
    o->y = (int32_t)(((y + 20) & ~15) - 20) << 8;
    return 1;
}
/* move_right/left_collide, wall probes $22/$23 (x +-20, y -20/0/+20) */
static void move_x_walls(Obj *o, int speed)
{
    if (!speed) return;
    o->x += o->right ? speed : -speed;
    int e = o->right ? 20 : -20;
    if (solid_at(o, e, -20) || solid_at(o, e, 0) || solid_at(o, e, 20)) {
        int edge = px(o->x) + e;
        o->x = (int32_t)(o->right ? (edge & ~15) - 20 : (edge & ~15) + 16 + 20) << 8;
    }
}
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static void set_state(Obj *o, int st) { o->phase = (o->phase & ~STATE) | st; }

/* hard_man_set_jump_xvel: distance brackets 121,106,91,76,61,46,31 */
static int jump_speed(const Obj *o)
{
    static const uint8_t k_d[7] = {0x79, 0x6A, 0x5B, 0x4C, 0x3D, 0x2E, 0x1F};
    static const int16_t k_v[7] = {0x380, 0x300, 0x280, 0x200, 0x180, 0x100, 0x080};
    int d = dx_player(o) & 0xFF, i = 6;
    while (i > 0 && d >= k_d[i]) --i;
    return k_v[i];
}

/* ---- the stun (MM3 player state $0F) --------------------------------------
 * No input reaches the player this frame. MM6's object loop runs slot 0 (the
 * player) last, so clearing the pads here hides them from his code: held
 * $40/$41 and new $42/$43, and what 3F:E41C derived from them before the loop
 * (direction $99, jump press $9A); a charge ($9E) is dropped (no charged shot
 * on the "release"). release = the first free frame: buttons still held from
 * the stun are not new presses. */
static int player_alive(void) { return R(O_TYPE) && R(O_HP) && !(R(O_HP) & 0x80); }
static void stun_input(int release)
{
    W(0x42, 0); W(0x43, 0); W(0x9A, 0);
    if (release) return;
    W(0x40, 0); W(0x41, 0); W(0x99, 0); W(0x9E, 0);
}
static void stun_start(Obj *o)
{
    o->phase &= ~STUN;
    if (player_alive()) o->phase |= STUN;
}
static void stun_hold(const Obj *o)
{
    if ((o->phase & STUN) && player_alive()) stun_input(0);
}
static void stun_end(Obj *o)
{
    if (o->phase & STUN) stun_input(1);
    o->phase &= ~STUN;
}

/* ---- $D1 Hard Knuckle ----------------------------------------------------- */
static void home(Obj *o, int speed)
{
    int x, y; en_player_pos(&x, &y);
    int dx = (x & 0xFF) - (px(o->x) & 0xFF), dy = (y & 0xFF) - (px(o->y) & 0xFF);
    int ax = abs(dx), ay = abs(dy), vx, vy;
    if (ay >= ax) { vy = speed; vx = ay ? speed * ax / ay : 0; }
    else { vx = speed; vy = speed * ay / ax; }
    o->vx = dx >= 0 ? vx : -vx;
    o->vy = dy >= 0 ? vy : -vy;
    o->right = dx >= 0;
}
static void fist(Obj *o)
{
    if (!(o->phase & FIST)) { o->phase = FIST; o->timer = 12; o->aux = 0; home(o, 0x34C); }
    o->cls = 0xD0 | 3;
    o->hitbox = (uint8_t)en_hitbox(8, 8);
    o->hp = 0;
    W(O_INBOX + o->slot, 0);
    if (R(O_TYPE + 8) != R(O_TYPE + o->slot) || R(O_BANK + 8) != 0x39) { o->fate = 2; return; }   /* boss dead */
    if (o->phase & TURN) {                                    /* anim $2E once, then aimed again */
        en_anim(o, 0x2E, o->aux++, 0);
        if (o->aux >= en_anim_len(o, 0x2E)) { o->phase &= ~TURN; o->aux = 0; home(o, 0x34C); }
        return;
    }
    en_anim(o, 0x2D, o->aux, 1);
    o->aux = (o->aux + 1) & 0xFF;
    o->x += o->vx; o->y += o->vy;
    int y = px(o->y), sx = px(o->x) - CAM_X;
    if (y < 0 || y >= 0xF8) { o->fate = 2; return; }
    if (sx < 4 || sx > 255) { o->fate = 2; return; }
    if (!(o->phase & NEAR)) { if (dx_player(o) < 12) o->phase |= NEAR; }
    else if (!(o->phase & DONE) && --o->timer <= 0) { o->timer = 12; o->phase |= DONE | TURN; o->aux = 0; }
}

/* ---- body ---------------------------------------------------------------- */
static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) { shake(0); stun_end(o); return; }
    int big = 1;                                              /* hitbox $D0, else $CA */
    switch (o->phase & STATE) {
    case INIT:
        o->phase = THROW; o->aux = 0; o->timer = 0; o->vx = 0;
        /* fall through */
    case THROW: {
        en_face_player(o);
        int t = o->aux++, d = en_anim_len(o, 0x2C) / 12;      /* 9 frames per state */
        if (t == 5 * d || t == 8 * d) {
            int dx = o->right ? 4 : -4;
            en_spawn(o->stage, TYPE, px(o->x) + dx, px(o->y) + 6, o->right);
        }
        if (t >= 11 * d) {
            o->vx = jump_speed(o);
            o->vy = -0x868;
            o->timer = 30; o->aux = 0;
            set_state(o, JUMP);
            en_anim_hold(o, 0x2F, 1);
        } else en_anim(o, 0x2C, t, 0);
        break;
    }
    case JUMP:
        if (o->timer) { --o->timer; en_anim_hold(o, 0x2F, 1); break; }   /* crouch */
        if (o->phase & DIVE) {
            int t = o->aux, d = en_anim_len(o, 0x30) / 10;
            if (t < 3 * d) { o->aux++; en_anim(o, 0x30, t, 0); break; }    /* stops in the air */
            en_anim_hold(o, 0x30, 3);
            SOUND(0x60);                                      /* MM3 SFX $30 each frame of the drop */
            if (!move_down(o, 0x500)) break;
        } else {
            move_x_walls(o, o->vx);
            if (!move_y_gravity(o)) {
                en_anim_hold(o, 0x2F, 0);
                if (dx_player(o) < 8) { o->phase |= DIVE; o->aux = 0; o->vy = 0x500; en_anim_hold(o, 0x30, 0); }
                break;
            }
        }
        o->phase &= ~DIVE;                                    /* landed: stun, shake */
        set_state(o, SHAKE);
        o->timer = 61; o->aux = 0; o->vy = 0x55;
        en_anim_hold(o, 0x30, 4);
        stun_start(o);
        break;
    case SHAKE:
        if (o->timer && --o->timer) {
            big = 0;
            en_anim_hold(o, 0x30, 4);
            o->vy = -0x49E;
            stun_hold(o);
            shake(o->timer & 1);
            break;
        }
        shake(0);
        if (move_y_gravity(o)) {                              /* hop done: released */
            stun_end(o);
            set_state(o, COOL);
            o->timer = 16;
            en_anim_hold(o, 0x2F, 1);
            break;
        }
        stun_hold(o);
        en_anim(o, 0x30, 5 * (en_anim_len(o, 0x30) / 10) + o->aux++, 0);
        break;
    case COOL:
        en_anim_hold(o, 0x2F, 1);
        if (--o->timer <= 0) { o->timer = 0; o->aux = 1; set_state(o, THROW); en_anim(o, 0x2C, 0, 0); }
        break;
    }
    o->cls = 0x10 | CONTACT;
    o->hitbox = (uint8_t)(big ? en_hitbox(40, 40) : en_hitbox(32, 32));
}

static void ai(Obj *o)
{
    if (o->slot != 8 || (o->phase & FIST)) fist(o);
    else body(o);
}

AiFn mm6_boss3_hard(uint8_t mm3)
{
    return mm3 == TYPE ? ai : NULL;
}
