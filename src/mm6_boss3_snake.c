/* Mega Man 3's Snake Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm3/MM3_BOSSES.md). Body and projectiles: MM3 type $4C.
 *
 * bank07 snake_man_state_dispatch ($D4):
 * - phase 0 (ground): MM3 gravity with floor probe $00 (y+12, x -7/0/+7). Off a
 *   ledge: anim $23 state 1, straight down. Landed in anim $23: state 2, an
 *   optional 26-frame pause (after a firing jump), then walk (anim $25) at
 *   $01.4C with wall probes $00/$01 (x+-8, y -11/0/+11). A wall -> small jump;
 *   passing waypoint x 128, 40, 128, 216 -> next waypoint, turn round on every
 *   even index, and a small jump if a Search Snake lives, else 50/50 small or
 *   high jump.
 * - phase 1 (air): small jump $05.A8 (anim $23, moves forward), high jump
 *   $08.00 (anim $24, straight up). Falling in the high jump: a Search Snake
 *   when the 20-frame cooldown is 0 (anim state 2, sprite faces the player).
 *   Landing: 26-frame pause if it was the high jump.
 * Search Snake (bank05 $A87D, routine $BA): MM3 gravity (probe $12) from $03.44
 * up; on landing it faces the player and crawls at 2 px/f along floors and up
 * and down walls (move_*_collide with probes $12/$13/$1E/$1F); hitting a
 * ceiling while climbing destroys it (anim $59). Contact 4, any hit kills it. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

/* body phase */
#define S_AIR      0x01
#define S_ANIM     0x06            /* >> 1: 0 $22, 1 $23, 2 $24, 3 $25 */
#define S_ASTATE   0x18            /* >> 3: MM3 anim state */
#define S_WP       0x60            /* >> 5: waypoint index (MM3 timer) */
/* snake phase */
#define N_INIT     0x80
#define N_CRAWL    0x01
#define N_UP       0x02
#define N_ANIM     0x0C            /* >> 2: 0 $52, 1 $53, 2 $54 */
#define N_DYING    0x10
#define N_DIRR     0x20            /* MM3 ent_facing right (the sprite flip is Obj.right) */

static const uint8_t k_body_anim[4] = {0x22, 0x23, 0x24, 0x25};
static const uint8_t k_snake_anim[3] = {0x52, 0x53, 0x54};

static int solid_at(const Obj *o, int dx, int dy) { return en_solid(en_tile_here(o, dx, dy)); }
static int dur(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static void set_px_x(Obj *o, int x) { o->x = (int32_t)x << 8 | (o->x & 0xFF); }
static void set_px_y(Obj *o, int y) { o->y = (int32_t)y << 8 | (o->y & 0xFF); }

/* MM3 move_right/left_collide: x by dx (1/256 px); probe column at +-hx, rows ys.
 * On a wall the probe is snapped to the wall (right: its first pixel, left: past it). 1 = wall */
static int move_x_collide(Obj *o, int dx, int hx, const int8_t *ys, int n)
{
    o->x += dx;
    int edge = px(o->x) + (dx > 0 ? hx : -hx);
    for (int i = 0; i < n; ++i)
        if (en_solid(en_tile(o->stage, edge, px(o->y) + ys[i]))) {
            set_px_x(o, dx > 0 ? px(o->x) - (edge & 15) : px(o->x) + 16 - (edge & 15));
            return 1;
        }
    return 0;
}
/* MM3 move_down/up_collide: y by dy; probe row at +-hy, columns -w/+w (and 0 when w3). 1 = hit */
static int move_y_collide(Obj *o, int dy, int hy, int w, int w3)
{
    o->y += dy;
    int edge = px(o->y) + (dy > 0 ? hy : -hy);
    int hit = solid_at(o, -w, edge - px(o->y)) || solid_at(o, w, edge - px(o->y)) || (w3 && solid_at(o, 0, edge - px(o->y)));
    if (hit) set_px_y(o, dy > 0 ? px(o->y) - (edge & 15) : px(o->y) + 16 - (edge & 15));
    return hit;
}
/* MM3 move_vertical_gravity (our vy + = down): move, then gravity; on a floor snap and rest
 * at FF.AB (+0x55), on a ceiling snap and rest. 1 = landed */
static int move_gravity(Obj *o, int hy, int w, int w3)
{
    int dy = o->vy;
    o->vy += 0x55; if (o->vy > 0x700) o->vy = 0x700;
    if (move_y_collide(o, dy, hy, w, w3)) { o->vy = 0x55; return dy > 0; }
    return 0;
}
static int body_alive(const Obj *o) { return R(O_TYPE + 8) == R(O_TYPE + o->slot) && R(O_BANK + 8) == 0x39; }
static int player_right_of(const Obj *o) { int x, y; en_player_pos(&x, &y); return x > px(o->x); }

/* ---- Search Snake ---------------------------------------------------------- */
static int snake_x(Obj *o)                            /* move_right/left_collide at 2 px/f, probes $1E/$1F */
{
    static const int8_t ys[2] = {-3, 3};
    int r = (o->phase & N_DIRR) != 0;
    o->right = r;                                     /* move_*_collide set the sprite flip */
    return move_x_collide(o, r ? 0x200 : -0x200, 4, ys, 2);
}
static void snake(Obj *o)
{
    if (!body_alive(o)) { o->fate = 2; return; }
    if (!(o->phase & N_INIT)) {                       /* spawned by the body: falls from $03.44 up */
        o->phase = N_INIT | (o->right ? N_DIRR : 0);
        o->vy = -0x344; o->vx = 0; o->timer = 0; o->hp = 1;
    }
    o->cls = 0x10 | 4; o->hitbox = (uint8_t)en_hitbox(8, 8);
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (v && v != 0x20 && v != 0x30 && v != 0x40 && (R(O_CLASS + o->slot) >> 4) == 1) {
        SOUND(0x35); o->fate = 5; return;             /* hp not set by MM3's spawn: any hit kills */
    }
    if (o->phase & N_DYING) {                         /* routine 0, anim $59 to its end */
        int len = en_anim_len(o, 0x59);
        if (o->timer >= len) { o->fate = 2; return; }
        en_anim(o, 0x59, o->timer++, 0);
        return;
    }
    if (!(o->phase & N_CRAWL)) {
        if (!move_gravity(o, 4, 3, 0)) goto show;
        o->vy = 0;
        int r = player_right_of(o);
        o->phase = (o->phase & ~(N_DIRR | N_UP)) | N_CRAWL | (r ? N_DIRR : 0);
    }
    {
        int up = (o->phase & N_UP) != 0, anim;
        int hit = up ? move_y_collide(o, -0x200, 4, 3, 0) : move_y_collide(o, 0x200, 4, 3, 0);
        anim = up ? 2 : 1;
        if (hit) {
            if (up) {                                 /* ceiling while climbing: destroyed */
                if (en_anim_frames(o, 0x59) <= 0) { o->fate = 2; return; }
                o->phase |= N_DYING; o->timer = 0;
                en_anim(o, 0x59, o->timer++, 0);
                return;
            }
            anim = 0;                                 /* floor: crawl forward */
            if (snake_x(o)) o->phase ^= N_UP;
        } else {
            /* no floor / wall end: try the wall behind (going down) or ahead (going up) */
            uint8_t keep = o->phase;
            if (!up) o->phase ^= N_DIRR;
            int wall = snake_x(o);
            o->phase = keep;
            if (!wall) o->phase ^= N_UP;
        }
        o->phase = (o->phase & ~N_ANIM) | anim << 2;
    }
show:
    {
        int id = k_snake_anim[(o->phase & N_ANIM) >> 2], len = en_anim_len(o, id);
        en_anim(o, id, o->timer, 1);
        o->timer = len > 0 ? (o->timer + 1) % len : 0;
    }
    int sx = px(o->x) - CAM_X, y = px(o->y);
    if (sx < 0 || sx > 255 || y < 0 || y >= 0xF8) o->fate = 2;
}

/* ---- Snake Man -------------------------------------------------------------- */
static int snakes_alive(const Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && !(R(O_PHASE + s) & N_DYING)) return 1;
    return 0;
}
static int anim_code(const Obj *o) { return (o->phase & S_ANIM) >> 1; }
static int astate(const Obj *o) { return (o->phase & S_ASTATE) >> 3; }
static void set_anim(Obj *o, int code, int state)
{
    o->phase = (o->phase & ~(S_ANIM | S_ASTATE)) | code << 1 | state << 3;
    o->timer = 0;
}
static void set_astate(Obj *o, int state) { o->phase = (o->phase & ~S_ASTATE) | state << 3; }
static int walk_x(Obj *o)                             /* move_horizontal_facing, probes $00/$01 */
{
    static const int8_t ys[3] = {-11, 0, 11};
    o->right = o->vx > 0;
    return move_x_collide(o, o->vx, 8, ys, 3);
}
static void start_jump(Obj *o, int high)
{
    set_anim(o, high ? 2 : 1, 0);
    o->vy = high ? -0x800 : -0x5A8;
    o->phase |= S_AIR;
}
static void spawn_snake(Obj *o)
{
    int r = player_right_of(o);
    o->right = r;                                     /* face_player_preserve_facing: sprite only */
    o->aux = 20;
    en_spawn(o->stage, o->kd->type, px(o->x) + (r ? 30 : -30), px(o->y) - 4, r);
}

static void ground(Obj *o)
{
    static const uint8_t k_wp[4] = {0x80, 0x28, 0x80, 0xD8};
    if (!move_gravity(o, 12, 7, 1)) { set_anim(o, 1, 1); return; }   /* off a ledge: fall pose */
    if (anim_code(o) == 1) {
        if (astate(o) == 1) { set_astate(o, 2); o->timer = 0; return; }
        if (o->aux) { --o->aux; o->timer = 0; return; }          /* pause after a firing jump */
        if (o->timer != 4) return;
    }
    if (anim_code(o) != 3) set_anim(o, 3, 0);
    if (walk_x(o)) { start_jump(o, 0); return; }
    int wp = (o->phase & S_WP) >> 5, mx = px(o->x) & 0xFF;
    if (o->vx < 0 ? k_wp[wp] < mx : k_wp[wp] >= mx) return;
    wp = (wp + 1) & 3;
    o->phase = (o->phase & ~S_WP) | wp << 5;
    if (!(wp & 1)) { o->vx = -o->vx; o->right = !o->right; }      /* flip_direction */
    int high = snakes_alive(o) ? 0 : ((R(0xF3) + R(0x0486) + o->slot) & 1);
    start_jump(o, high);
}

static void air(Obj *o)
{
    if (move_gravity(o, 12, 7, 1)) {
        o->aux = anim_code(o) == 2 ? 26 : 0;          /* var2 pause / var1 cleared */
        o->phase &= ~S_AIR;
        set_anim(o, 1, 2);
        return;
    }
    if (anim_code(o) != 2) walk_x(o);
    if (o->vy <= 0) { o->timer = 0; return; }        /* still rising: hold the pose */
    if (anim_code(o) != 2) { set_anim(o, 1, 1); return; }
    if (!o->aux) { set_astate(o, 2); o->timer = 0; spawn_snake(o); return; }
    --o->aux;
    if (astate(o) != 2) { o->timer = 0; return; }
    if (o->timer == 8) { set_astate(o, 1); o->timer = 0; }
}

static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    o->cls = 0x10 | 6;
    if (!o->vx) {                                     /* first frame (morph): $01.4C toward the player */
        o->vx = o->right ? 0x14C : -0x14C;
        o->phase = 0; o->timer = 0; o->aux = 0; o->vy = 0x55;
    }
    if (o->phase & S_AIR) air(o); else ground(o);
    /* MM3's sprite anim step after the AI: tick, next state at the state's duration */
    int id = k_body_anim[anim_code(o)], n = en_anim_frames(o, id), st = astate(o);
    if (n <= 0) return;
    if (st >= n) st = n - 1;
    en_anim_hold(o, id, st);
    if (++o->timer >= dur(o, id)) { o->timer = 0; set_astate(o, (st + 1) % n); }
}

static void ai(Obj *o) { if (o->slot == 8) body(o); else snake(o); }

AiFn mm6_boss3_snake(uint8_t mm3)
{
    return mm3 == 0x4C ? ai : NULL;
}
