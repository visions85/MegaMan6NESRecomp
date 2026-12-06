/* Mega Man 3's Needle Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm3/MM3_BOSSES.md). Body and projectiles: MM3 type $47.
 *
 * MM3 (bank06 main_needle_man, routine $C0): waits 120 frames (or until the
 * player fires); then the throw jump (6.88 or 9.3C up, 50/50): falling, he
 * stops in the air for anim $28 and throws a needle at its states 1 and 3,
 * again every 16 frames of falling. Landing: 8-frame pause, then (setup_jump:
 * one of 8 x speeds and a next-action flag) either another throw jump or the
 * headbutt (anim $2A, hitbox $D2 and contact 6 at its state 2). After the
 * headbutt he hops at the player (6.88 up, the chosen x speed), pauses 8
 * frames and picks again. Needle ($AF): aimed once at 4.00 px/f, flies
 * straight, contact 3, cannot be shot.
 *
 * RAM: phase = state (low 3 bits) | THROWING (anim $28 running) | BUTT (the
 * next action is the headbutt); timer = MM3's timer / var2 countdown; aux =
 * frames since the current anim started; vx = hop x speed (magnitude). The
 * needle: phase NEEDLE, vx / vy its velocity, aux its anim counter. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

enum { TYPE = 0x47 };
enum { INIT = 0, WAIT = 1, THROW = 2, HOP = 3, HEADBUTT = 4, STATE = 7, THROWING = 0x10, BUTT = 0x20, NEEDLE = 0x80 };
#define CONTACT 4
#define CONTACT_BUTT 6

static int solid_at(const Obj *o, int dx, int dy) { return en_solid(en_tile_here(o, dx, dy)); }
/* MM3 move_vertical_gravity (our + = down), floor probe $1E (y+16, x -15/0/+15),
 * ceiling $1F (y-16): 1 = landed (snapped, vy reset) */
static int move_y_gravity(Obj *o)
{
    o->y += o->vy;
    int y = px(o->y);
    if (o->vy > 0 && (solid_at(o, -15, 16) || solid_at(o, 0, 16) || solid_at(o, 15, 16))) {
        o->y = (int32_t)(((y + 16) & ~15) - 16) << 8;
        o->vy = 0x55;
        return 1;
    }
    if (o->vy < 0 && (solid_at(o, -15, -16) || solid_at(o, 0, -16) || solid_at(o, 15, -16))) {
        o->y = (int32_t)((((y - 16) & ~15) + 16) + 16) << 8;
        o->vy = 0x55;
        return 0;
    }
    o->vy += 0x55; if (o->vy > 0x700) o->vy = 0x700;
    return 0;
}
/* move_right/left_collide with wall probes $20/$21 (x +-16, y -15/0/+15) */
static void move_x_walls(Obj *o, int speed)
{
    if (!speed) return;
    o->x += o->right ? speed : -speed;
    int e = o->right ? 16 : -16;
    if (solid_at(o, e, -15) || solid_at(o, e, 0) || solid_at(o, e, 15)) {
        int edge = px(o->x) + e;
        int x = o->right ? (edge & ~15) - 16 : (edge & ~15) + 16 + 16;
        o->x = (int32_t)x << 8;
    }
}
static int rnd(const Obj *o)
{
    int x, y; en_player_pos(&x, &y);
    return R(0xF3) + x + 3 * y + o->aux + px(o->x);
}
/* setup_throw: random throw-jump y speed (50/50) */
static void setup_throw(Obj *o) { o->vy = (rnd(o) >> 1) & 1 ? -0x93C : -0x688; }
/* setup_jump: hop y speed, one of 8 x speeds, next action (5 of 8: headbutt) */
static void setup_jump(Obj *o)
{
    static const int16_t k_vx[8] = {0x000, 0x180, 0x280, 0x000, 0x000, 0x180, 0x380, 0x280};
    static const uint8_t k_butt[8] = {1, 0, 1, 1, 0, 1, 0, 1};
    int i = (rnd(o) >> 2) & 7;
    o->vy = -0x688;
    o->vx = k_vx[i];
    o->phase = (o->phase & ~BUTT) | (k_butt[i] ? BUTT : 0);
}
static void set_state(Obj *o, int st) { o->phase = (o->phase & ~STATE) | st; }

/* the player fired (MM3: joy1 B press): a new shot in slots 1-7 */
static int player_fired(void)
{
    for (int s = 1; s <= 7; ++s) if (R(O_TYPE + s)) return 1;
    return 0;
}

static void spawn_needle(Obj *o, int far)
{
    int dx = far ? 21 : 2;
    en_spawn(o->stage, TYPE, px(o->x) + (o->right ? dx : -dx), px(o->y) + 7, o->right);
}

/* ---- $AF needle ---------------------------------------------------------- */
/* calc_homing_velocity: the larger axis gets the full speed, the other its share */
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
static int child_gone(const Obj *o)
{
    if (R(O_TYPE + 8) != R(O_TYPE + o->slot) || R(O_BANK + 8) != 0x39) return 1;   /* the boss is dead */
    int y = px(o->y), sx = px(o->x) - CAM_X;
    return y < 0 || y >= 0xF8 || sx < 4 || sx > 255;
}
static void needle(Obj *o)
{
    if (!(o->phase & NEEDLE)) { o->phase = NEEDLE; o->aux = 0; home(o, 0x400); }
    o->cls = 0xD0 | 3;
    o->hitbox = (uint8_t)en_hitbox(8, 8);
    o->hp = 0;
    W(O_INBOX + o->slot, 0);
    en_anim(o, 0x27, o->aux, 1);
    o->aux = (o->aux + 1) & 0xFF;
    o->x += o->vx; o->y += o->vy;
    if (child_gone(o)) o->fate = 2;
}

/* ---- body ---------------------------------------------------------------- */
static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    int butt = 0, c6 = 0;                                     /* hitbox $D2 / routine $C7 (contact 6) */
    switch (o->phase & STATE) {
    case INIT:
        o->timer = 120; o->aux = 0; o->vx = 0;
        o->phase = WAIT;
        setup_throw(o);
        /* fall through */
    case WAIT:
        en_face_player(o);
        en_anim_hold(o, 0x29, 0);
        if (--o->timer <= 0 || player_fired()) { o->timer = 0; set_state(o, THROW); }
        break;
    case THROW:
        if (!(o->phase & THROWING)) {
            if (move_y_gravity(o)) {                          /* landed: pause, then pick */
                en_anim_hold(o, 0x29, 2);
                o->timer = 8; o->aux = 0;
                set_state(o, HOP);
                en_face_player(o);
                setup_jump(o);
                break;
            }
            if (o->vy <= 0) { en_anim_hold(o, 0x29, 1); break; }   /* rising */
            if (o->timer) {                                   /* between pairs: $29 runs */
                --o->timer;
                en_anim(o, 0x29, o->aux++, 1);
                break;
            }
            o->phase |= THROWING; o->aux = 0;
        }
        en_face_player(o);                                    /* test_facing_change */
        {
            int t = o->aux++, d = en_anim_len(o, 0x28) / 4;   /* 5 frames per state */
            if (t == d) spawn_needle(o, 1);
            if (t >= 3 * d) {
                spawn_needle(o, 0);
                o->phase &= ~THROWING; o->aux = 0; o->timer = 16;
                en_anim(o, 0x29, 0, 1);
            } else en_anim(o, 0x28, t, 0);
        }
        break;
    case HOP:
        if (!o->timer) {                                      /* in the air */
            en_anim_hold(o, 0x29, 1);
            move_x_walls(o, o->vx);
            if (!move_y_gravity(o)) break;
            en_face_player(o);
            o->timer = 8;
        }
        en_anim_hold(o, 0x29, 2);
        if (--o->timer > 0) break;
        o->timer = 0; o->aux = 0;
        if (o->phase & BUTT) set_state(o, HEADBUTT);
        else { set_state(o, THROW); setup_throw(o); }
        break;
    case HEADBUTT: {
        int t = o->aux++, d = en_anim_len(o, 0x2A) / 5;       /* 9 frames per state */
        en_anim(o, 0x2A, t, 0);
        butt = t / d == 2; c6 = t / d >= 2;                   /* $C7 stays until the headbutt ends */
        if (t >= 4 * d + 8) {                                 /* state 4, anim_frame bit 3 */
            o->aux = 0; o->timer = 0; c6 = 0;
            set_state(o, HOP);
            setup_jump(o);
            en_anim_hold(o, 0x29, 0);
        }
        break;
    }
    }
    o->cls = 0x10 | (c6 ? CONTACT_BUTT : CONTACT);
    o->hitbox = (uint8_t)(butt ? en_hitbox(112, 32) : en_hitbox(32, 32));
}

static void ai(Obj *o)
{
    if (o->slot != 8 || (o->phase & NEEDLE)) needle(o);
    else body(o);
}

AiFn mm6_boss3_needle(uint8_t mm3)
{
    return mm3 == TYPE ? ai : NULL;
}
