/* Mega Man 3's Gemini Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm3/MM3_BOSSES.md). Body and projectiles: MM3 type $49.
 *
 * MM3 bank07 main_gemini_man ($D6), gemini_man_clone_main ($D7), the pellet
 * (bank1C $40 linear mover) and the Gemini Laser (bank05 tornado_diag_main $B9):
 * - The original (slot 8) jumps (y $09.3D) across the room at x speed $03.2D
 *   and spawns the clone at its own place; the clone waits (anim $33 frozen at
 *   state 1) until the original's x < $30, then does the same.
 * - Dual (state 0/1): a jump lands -> anim $33 plays out, then anim $35, turn,
 *   x = $28; run (walls $00/$01) to x $D8 -> turn, state 0 = jump again. A B
 *   press while running: face the player, anim $34, a pellet (4 px/f, x +-13)
 *   at its state 1, then face right and run on. While one twin shoots, the
 *   other one in the air hangs (anim frozen, no move).
 * - Shared hp: the twin that is hit copies its hp to the other (which also
 *   ends the other's invulnerability); below 15 the twin that was hit
 *   vanishes and the other goes solo (timer $80) at its next landing / the
 *   right edge.
 * - Solo (state 2): x speed $01.4C; on the floor, when the timer ($B4 or $FF,
 *   50/50) runs out and no laser is out: face the player, anim $34, three laser
 *   segments at its state 1; runs, turning at walls; a B press: jump $05.AB.
 * - Laser segment i (0-2): 180-frame timer, starts 2i frames late, x aligned
 *   to 4; 3 px/f horizontally (walls $1E/$1F) until a wall: turn and go up;
 *   then 3/3 diagonally, bouncing off walls and floor/ceiling ($12/$13); at
 *   timer 0 no more collision and it flies off.
 *
 * Here slot 8 is always the original / the survivor: if the original is the
 * twin that vanishes, slot 8 takes over the clone's place and state and the
 * clone's slot is freed (the framework's boss death and bar use slot 8).
 * The clone has its own invulnerability timer (stage ram [1], swapped into
 * $0640 around its en_boss_hits).
 *
 * RAM: twins: phase = MM3 state (bits 0-1) | anim (bits 2-3: $33 / $34 / $35)
 * | T_INIT, clone | T_CLONE; timer = ent_timer; aux = anim state << 4 | tick;
 * vx = MM3 x speed (magnitude); vy = our y speed. Stage ram [0] = clone slot
 * (0 = none), [1] its hit timer. Children (any slot but 8; role passed in hp
 * at the spawn, since the first frame clears phase): pellet G_PELLET; laser
 * G_LASER + i (timer = its MM3 timer, aux = vertical direction 0 / 4 down /
 * 8 up as MM3's facing bits). */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

enum { BODY = 0x49 };
enum { T_INIT = 0x40, T_CLONE = 0xA0, G_PELLET = 0x80, G_LASER = 0x90 };
enum { A_JUMP, A_SHOOT, A_RUN };
enum { R_CLONE = 0, R_CLONE_HIT = 1 };
#define NES_B 0x40                                       /* MM6 new presses ($42): B */
static const uint8_t k_anim_id[3] = {0x33, 0x34, 0x35};

/* ---- MM3 movement --------------------------------------------------------- */
typedef struct { int8_t y, n, x[3]; } Probe;             /* check_tile_horiz config */
static const Probe P00 = {12, 3, {-7, 0, 7}};
static const Probe P01 = {-12, 2, {-7, 7}};
static const Probe P12 = {4, 2, {-3, 3}};
static const Probe P13 = {-4, 2, {-3, 3}};
typedef struct { int8_t x, n, y[3]; } Wall;              /* check_tile_collision config */
static const Wall V00 = {8, 3, {-11, 0, 11}};
static const Wall V1E = {4, 2, {-3, 3}};

static int solid_px(const Obj *o, int x, int y)
{
    if (y < 0 || y >= 0xF0) return 0;                    /* MM3: off the screen = nothing */
    return en_solid(en_tile(o->stage, x, y));
}
static int probe_hit(const Obj *o, const Probe *p)
{
    for (int i = 0; i < p->n; ++i)
        if (solid_px(o, px(o->x) + p->x[i], px(o->y) + p->y)) return 1;
    return 0;
}
static void snap_floor(Obj *o, const Probe *p) { o->y = (int32_t)(((px(o->y) + p->y) & ~15) - p->y) << 8; }
static void snap_ceil(Obj *o, const Probe *p) { o->y = (int32_t)(((px(o->y) + p->y) & ~15) + 16 - p->y) << 8; }
/* move_vertical_gravity: 1 = landed (rest speed FF.AB) */
static int grav3(Obj *o, const Probe *dn, const Probe *up)
{
    int rising = o->vy <= 0;
    o->y += o->vy;
    en_gravity3(o);
    const Probe *p = rising ? up : dn;
    if (!probe_hit(o, p)) return 0;
    if (rising) snap_ceil(o, p); else snap_floor(o, p);
    o->vy = 0x55;
    return !rising;
}
/* move_right/left_collide in the facing direction at speed sp: 1 = wall (snapped) */
static int move_x(Obj *o, int sp, const Wall *w)
{
    o->x += o->right ? sp : -sp;
    int x = px(o->x), e = o->right ? x + w->x : x - w->x;
    for (int i = 0; i < w->n; ++i)
        if (solid_px(o, e, px(o->y) + w->y[i])) {
            int32_t sub = o->x & 0xFF;
            o->x = ((int32_t)(o->right ? (e & ~15) - w->x : (e & ~15) + 16 + w->x) << 8) | sub;
            return 1;
        }
    return 0;
}
/* move_down/up_collide by sp px: 1 = floor / ceiling (snapped) */
static int move_y(Obj *o, int sp, const Probe *p, int down)
{
    o->y += down ? sp : -sp;
    if (!probe_hit(o, p)) return 0;
    if (down) snap_floor(o, p); else snap_ceil(o, p);
    return 1;
}

static int off_screen(const Obj *o)
{
    int sx = px(o->x) - CAM_X, y = px(o->y);
    return sx < 0 || sx > 255 || y < 0 || y >= 0xF0;
}
static int boss_gone(void) { return R(O_BANK + 8) != 0x39; }   /* slot 8 handed to MM6's death */
static int rnd_bit(const Obj *o)                         /* MM3: LFSR ($E6 + $E7) & 1 */
{
    int x, y; en_player_pos(&x, &y);
    return ((R(0xF3) >> 1) ^ x ^ (x >> 3) ^ o->slot) & 1;
}

/* ---- twin animation: MM3 anim state / tick ---------------------------------- */
static int anim_of(const Obj *o) { return (o->phase >> 2) & 3; }
static int a_state(const Obj *o) { return o->aux >> 4; }
static int a_tick(const Obj *o) { return o->aux & 15; }
static void anim_set(Obj *o, int a) { o->phase = (o->phase & ~0x0C) | (a << 2); o->aux = 0; }
static void anim_freeze(Obj *o) { o->aux &= 0xF0; }    /* ent_anim_frame = 0 */
static void anim_tick(Obj *o)
{
    int id = k_anim_id[anim_of(o) % 3], n = en_anim_frames(o, id);
    if (n <= 0) return;
    int d = en_anim_len(o, id) / n, st = a_state(o), t = a_tick(o);
    if (t >= d - 1) { t = 0; if (++st >= n) st = 0; } else t++;
    o->aux = st << 4 | t;
    en_anim_hold(o, id, st);
}

/* ---- children ------------------------------------------------------------- */
static void pellet(Obj *o)
{
    o->cls = 0xD0 | 3; o->hitbox = (uint8_t)en_hitbox(8, 8);
    W(O_INBOX + o->slot, 0);
    o->x += o->right ? 0x400 : -0x400;
    if (off_screen(o)) { o->fate = 2; return; }
    en_anim(o, 0x50, o->timer++ & 0x7F, 1);
}

static void laser(Obj *o)
{
    static const uint8_t k_thr[3] = {0xB4, 0xB2, 0xB0};
    o->cls = 0xD0 | 6; o->hitbox = (uint8_t)en_hitbox(8, 8);
    W(O_INBOX + o->slot, 0);
    int i = (o->phase - G_LASER) % 3, id = o->aux == 4 ? 0x4B : o->aux == 8 ? 0x4C : 0x4A;
    en_anim(o, id, 0, 1);
    if (o->timer) {
        o->timer--;
        if (o->timer >= k_thr[i]) return;              /* segment i starts 2i frames late */
    }
    int coll = o->timer != 0, moved_v = 1;
    if (coll) {
        if (move_x(o, 0x300, &V1E)) {                   /* wall: turn; no vertical move: up */
            o->right = !o->right;
            if (!o->aux) o->aux = 8;
            moved_v = 0;
        }
    } else o->x += o->right ? 0x300 : -0x300;
    if (moved_v && o->aux) {
        int down = o->aux == 4;
        id = down ? 0x4B : 0x4C;
        if (coll) { if (move_y(o, 0x300, down ? &P12 : &P13, down)) o->aux ^= 0x0C; }
        else o->y += down ? 0x300 : -0x300;
    }
    if (!coll && off_screen(o)) { o->fate = 2; return; }
    en_anim(o, id, 0, 1);
}

static int lasers_out(int stage)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != 8 && R(O_TYPE + s) == R(O_TYPE + 8) && R(O_BANK + s) == 0x39 &&
            (R(O_PHASE + s) & 0xF0) == G_LASER) return 1;
    (void)stage;
    return 0;
}

static void spawn_pellet(Obj *o)
{
    int s = en_spawn(o->stage, BODY, px(o->x) + (o->right ? 13 : -13), px(o->y), o->right);
    if (s >= 0) W(O_HP + s, G_PELLET);
}
static void spawn_lasers(Obj *o)
{
    if (lasers_out(o->stage)) return;
    for (int i = 0; i < 3; ++i) {
        int s = en_spawn(o->stage, BODY, (px(o->x) + (o->right ? 13 : -13)) & ~3, px(o->y), o->right);
        if (s < 0) return;
        W(O_HP + s, G_LASER + i);
    }
}

/* ---- the twins ------------------------------------------------------------ */
static int partner_of(const Obj *o)
{
    if (o->slot != 8) return 8;
    int c = en_stage_ram()[R_CLONE];
    return c >= FIRST_SLOT && c <= LAST_SLOT && R(O_TYPE + c) == R(O_TYPE + 8) &&
           (R(O_PHASE + c) & T_CLONE) == T_CLONE ? c : -1;
}

static void set_random_timer(Obj *o) { o->timer = rnd_bit(o) ? 0xFF : 0xB4; }
static void set_solo_speed(Obj *o)
{
    o->vx = 0x14C;
    o->phase = (o->phase & ~3) | 2;
    en_face_player(o);
    set_random_timer(o);
}

/* slot 8 takes the clone's place and state (the original vanished) */
static void adopt_clone(Obj *o, int c)
{
    o->x = en_get_x(c); o->y = en_get_y(c);
    o->vx = (int16_t)(R(O_VX + c) << 8 | R(O_VXSUB + c));
    o->vy = (int16_t)(R(O_VY + c) << 8 | R(O_VYSUB + c));
    o->phase = (R(O_PHASE + c) & 0x0F) | T_INIT;
    o->aux = R(O_AUX + c);
    o->right = (R(O_FLAGS + c) & 0x40) != 0;
    o->flash = 0;
    W(O_TYPE + c, 0); W(O_INDEX + c, 0xFF); W(O_HP + c, 0xFF);
}

/* the weapon check of a twin (MM3: bank1C $8003 on itself while the partner
 * lives); 2 = died, 1 = this twin vanished / was replaced, 0 = go on */
static int twin_hits(Obj *o)
{
    uint8_t *ram = en_stage_ram();
    int clone = o->slot != 8, r;
    if (clone) {
        uint8_t t8 = R(0x0640);
        W(0x0640, ram[R_CLONE_HIT]);
        r = en_boss_hits(o);
        ram[R_CLONE_HIT] = R(0x0640);
        W(0x0640, t8);
    } else r = en_boss_hits(o);
    if (r == 2) {
        if (clone) { o->fate = 2; o->hp = 0; W(O_HP + 8, 0); }   /* cannot happen: split at MM3 hp 15 */
        return 2;
    }
    int p = partner_of(o);
    if (r != 1 || p < 0 || (o->timer & 0x80)) return 0;
    W(O_HP + p, o->hp);                                  /* hp & $1F to the partner: its hits count again */
    if (clone) W(0x0640, 0); else ram[R_CLONE_HIT] = 0;
    if (o->hp >= 14) return 0;                           /* MM3: hp < 15 (O_HP is MM3 hp - 1) */
    if (clone) {                                         /* the clone vanishes; slot 8 goes solo */
        o->fate = 2;
        ram[R_CLONE] = 0;
        W(O_TIMER + 8, 0x80);
        return 1;
    }
    adopt_clone(o, p);
    ram[R_CLONE] = 0;
    o->timer = 0x80;
    W(0x0640, 0);
    return 1;
}

static void run_move(Obj *o)                             /* gemini_man_run_move */
{
    move_x(o, o->vx, &V00);
    if (px(o->x) - CAM_X <= 0xD8) return;
    o->x = (int32_t)(CAM_X + 0xD8) << 8 | (o->x & 0xFF);
    if (o->timer & 0x80) { set_solo_speed(o); return; }
    o->phase &= ~3;                                      /* state 0: jump again */
    o->right = !o->right;
    anim_set(o, A_JUMP);
}

static void run_check_shoot(Obj *o)
{
    if (R(0x42) & NES_B) { en_face_player(o); anim_set(o, A_SHOOT); return; }
    run_move(o);
}

static void dual(Obj *o)
{
    int a = anim_of(o);
    if (a == A_RUN) { run_check_shoot(o); return; }
    if (a == A_SHOOT) {
        if (a_tick(o) == 0 && a_state(o) == 1) { spawn_pellet(o); return; }
        if (a_tick(o) == 4 && a_state(o) == 2) { o->right = 1; anim_set(o, A_RUN); }
        return;
    }
    int p = partner_of(o);
    if (!(o->timer & 0x80) && p >= 0 && ((R(O_PHASE + p) >> 2) & 3) == A_SHOOT) { anim_freeze(o); return; }
    if (!grav3(o, &P00, &P01)) { anim_freeze(o); move_x(o, o->vx, &V00); return; }
    if (a_state(o) == 0 || a_tick(o) != 4) return;       /* landing: $33 plays out */
    anim_set(o, A_RUN);
    o->right = !o->right;
    o->x = (int32_t)(CAM_X + 0x28) << 8 | (o->x & 0xFF);
    if (o->timer & 0x80) { set_solo_speed(o); return; }
    run_check_shoot(o);
}

static void solo(Obj *o)
{
    if (!grav3(o, &P00, &P01)) { anim_freeze(o); move_x(o, o->vx, &V00); return; }
    int a = anim_of(o);
    if (a == A_SHOOT) {
        if (a_tick(o) == 0 && a_state(o) == 1) { spawn_lasers(o); return; }
        if (a_tick(o) == 4 && a_state(o) == 2) { en_face_player(o); set_random_timer(o); anim_set(o, A_RUN); }
        return;
    }
    if (o->timer) o->timer--;
    else if (!lasers_out(o->stage)) { en_face_player(o); anim_set(o, A_SHOOT); return; }
    if (anim_of(o) != A_RUN) {
        if (a_state(o) == 0 || a_tick(o) != 4) return;
        anim_set(o, A_RUN);
    }
    if (move_x(o, o->vx, &V00)) o->right = !o->right;
    if (R(0x42) & NES_B) { o->vy = -0x5AB; anim_set(o, A_JUMP); }
}

static void twin(Obj *o)
{
    uint8_t *ram = en_stage_ram();
    int clone = o->slot != 8;
    o->hitbox = (uint8_t)en_hitbox(32, 32);
    o->cls = 0x16;
    if (clone && (o->phase & 3) == 0 && !o->timer) {     /* clone_main: waits for the original */
        o->cls = 0xD6;                                   /* $8A, not checked yet: shots pass */
        W(O_INBOX + o->slot, 0);
        if (ram[R_CLONE_HIT]) ram[R_CLONE_HIT]--;
        if (R(O_X + 8) >= 0x30 || R(O_TYPE + 8) != R(O_TYPE + o->slot)) { anim_freeze(o); anim_tick(o); return; }
        o->vx = 0x32D;
        o->timer = 3;
    }
    if ((o->phase & 3) == 0) {                           /* state 0: jump */
        o->vy = -0x93D;
        o->phase |= 1;
        anim_set(o, A_JUMP);
        if (!o->timer) {                                 /* the original: spawn the clone */
            int s = en_spawn(o->stage, BODY, px(o->x), px(o->y), o->right);
            if (s >= 0) {
                W(O_HP + s, T_CLONE | T_INIT);
                ram[R_CLONE] = (uint8_t)s; ram[R_CLONE_HIT] = 0;
            }
            o->timer = 1;
        }
    }
    int r = twin_hits(o);
    if (r == 2 || o->fate) return;
    if (r == 1) { anim_tick(o); return; }
    if ((o->phase & 3) == 2) solo(o); else dual(o);
    anim_tick(o);
}

static void ai(Obj *o)
{
    if (o->slot == 8) {
        if (!(o->phase & T_INIT)) {                      /* MM3's morph: x speed $03.2D, anim $33 */
            o->phase = T_INIT; o->timer = 0; o->vx = 0x32D; o->vy = 0x55; o->aux = 0;
            en_stage_ram()[R_CLONE] = 0;
        }
        twin(o);
        return;
    }
    if (!(o->phase & 0x80)) {                            /* first frame: the role from hp */
        o->phase = R(O_HP + o->slot); o->timer = 0; o->aux = 0;
        if ((o->phase & T_CLONE) == T_CLONE) {
            o->phase = T_CLONE | T_INIT;                 /* state 0, anim $33 at state 1 */
            o->aux = 1 << 4;
            o->hp = (int8_t)R(O_HP + 8);
            o->vx = 0; o->vy = 0x55;
        } else if ((o->phase & 0xF0) == G_LASER) o->timer = 0xB4;
    }
    if (boss_gone()) { o->fate = 2; return; }
    if ((o->phase & T_CLONE) == T_CLONE) twin(o);
    else if (o->phase == G_PELLET) pellet(o);
    else if ((o->phase & 0xF0) == G_LASER) laser(o);
    else o->fate = 2;
}

AiFn mm6_boss3_gemini(uint8_t mm3)
{
    return mm3 == BODY ? ai : NULL;
}
