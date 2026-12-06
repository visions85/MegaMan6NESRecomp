/* Mega Man 3's Magnet Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm3/MM3_BOSSES.md). Body and projectiles: MM3 type $48.
 *
 * MM3 bank06 main_magnet_man ($C1) and magnet_missile_ai ($C4):
 *   0 hops: three landings (each sets the next hop from the bounce table and
 *     pauses 4 frames); the hops move in var3's direction (no wall check) with
 *     gravity probe $22/$23; after the third landing y speed $09.3C;
 *   1 50/50: missiles (2) or pull (4: 240 frames, anim $1E, faces the player);
 *   2 rise (probe $23 falling, $24 rising) until the probe meets the ceiling,
 *     then hover with anim $21: every 6 frames, at anim state 1, face the player
 *     and fire a Magnet Missile (x +-20); after 3: anim $20, 30-frame hang;
 *   3 hang, then fall 6.80 px/f (probe $1E) to the floor: anim $1F, var3 ^= 1;
 *   4 pull: drags the player 1 px/f toward him (MM3's conveyor push $36-$38)
 *     until |dx| < 24 or the 240 frames end; shots are reflected (hitbox $AA).
 * Missile: 4 px/f in its facing; |dx player| < 6: anim $51, falls 4 px/f
 * (probe $12) to the floor, impact anim $59, gone.
 *
 * RAM: body phase = MM3 state | B_INIT, timer = ent_timer, aux = anim tick,
 * vx = MM3 x speed (magnitude), vy = our y speed; stage ram [8..12] = var1,
 * var2, var3, anim id, anim state ([0..4] belong to the stage tick).
 * Missiles (any slot but 8): phase M_FLY / M_DIVE / M_HIT (passed in hp at the
 * spawn), aux = frames into its anim; speeds are constants (4 px/f). */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

enum { BODY = 0x48 };
enum { B_INIT = 0x40, M_FLY = 0x80, M_DIVE, M_HIT };
enum { R_VAR1 = 8, R_VAR2, R_VAR3, R_ANIM, R_ASTATE };

/* ---- MM3 movement --------------------------------------------------------- */
typedef struct { int8_t y, n, x[3]; } Probe;           /* check_tile_horiz config: y offset, x offsets */
static const Probe P1E = {16, 3, {-15, 0, 15}};        /* $1E / $22 */
static const Probe P23 = {-26, 3, {-15, 0, 15}};
static const Probe P24 = {20, 3, {-15, 0, 15}};
static const Probe P12 = {4, 2, {-3, 3}};

static int probe_hit(const Obj *o, const Probe *p)
{
    int y = px(o->y) + p->y;
    if (y < 0 || y >= 0xF0) return 0;                   /* MM3: off the screen = nothing */
    for (int i = 0; i < p->n; ++i)
        if (en_solid(en_tile(o->stage, px(o->x) + p->x[i], y))) return 1;
    return 0;
}
static void snap_floor(Obj *o, const Probe *p) { o->y = (int32_t)(((px(o->y) + p->y) & ~15) - p->y) << 8; }
static void snap_ceil(Obj *o, const Probe *p) { o->y = (int32_t)(((px(o->y) + p->y) & ~15) + 16 - p->y) << 8; }
/* move_vertical_gravity with probe dn falling / up rising (MM3 yvel >= 0 = rising):
 * 1 = landed (snapped, rest speed), 2 = hit while rising (snapped, rest speed) */
static int grav3(Obj *o, const Probe *dn, const Probe *up)
{
    int rising = o->vy <= 0;
    o->y += o->vy;
    en_gravity3(o);
    const Probe *p = rising ? up : dn;
    if (!probe_hit(o, p)) return 0;
    if (rising) snap_ceil(o, p); else snap_floor(o, p);
    o->vy = 0x55;                                       /* reset_gravity: FF.AB */
    return rising ? 2 : 1;
}
/* move_down_collide: y += vy (+ = down), floor probe; 1 = landed */
static int move_down(Obj *o, const Probe *p)
{
    o->y += o->vy;
    if (!probe_hit(o, p)) return 0;
    snap_floor(o, p);
    return 1;
}

/* ---- MM3 animation (state / tick as process_sprites keeps them) ------------ */
static void anim_set(Obj *o, int id)                    /* reset_sprite_anim */
{
    uint8_t *ram = en_stage_ram();
    ram[R_ANIM] = (uint8_t)id; ram[R_ASTATE] = 0; o->aux = 0;
}
static void anim_tick(Obj *o)                           /* the renderer's tick, then draw */
{
    uint8_t *ram = en_stage_ram();
    int id = ram[R_ANIM], n = en_anim_frames(o, id);
    if (n <= 0) return;
    int d = en_anim_len(o, id) / n;
    if (o->aux >= d - 1) { o->aux = 0; if (++ram[R_ASTATE] >= n) ram[R_ASTATE] = 0; }
    else o->aux++;
    en_anim_hold(o, id, ram[R_ASTATE]);
}

static int player_dx(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }

/* MM3's player push ($36-$38): the player moves dx unless a wall is there */
static void push_player(int stage, int dx)
{
    if (R(O_TYPE) == 0) return;
    int x, y; en_player_pos(&x, &y);
    int nx = px(en_get_x(0) + dx), e = nx + (dx > 0 ? 8 : -8);
    if (nx - CAM_X < 12 || nx - CAM_X > 244) return;
    for (int dy = -8; dy <= 8; dy += 8)
        if (en_solid(en_tile(stage, e, y + dy))) return;
    int32_t v = en_get_x(0) + dx;
    W(O_XPAGE, (uint8_t)(v >> 16)); W(O_X, (uint8_t)(v >> 8)); W(O_XSUB, (uint8_t)v);
}

/* ---- Magnet Missile ($C4) ------------------------------------------------- */
static void missile(Obj *o)
{
    int sx = px(o->x) - CAM_X;
    if (R(O_BANK + 8) != 0x39 || sx < 0 || sx > 255) { o->fate = 2; return; }   /* boss gone / off screen */
    o->cls = 0xD0 | 3; o->hitbox = (uint8_t)en_hitbox(14, 14);
    W(O_INBOX + o->slot, 0);
    if (o->phase == M_HIT) {                            /* impact $59, then gone */
        o->cls = 0;
        if (!en_anim_frames(o, 0x59) || o->aux >= en_anim_len(o, 0x59)) { o->fate = 2; return; }
        en_anim(o, 0x59, o->aux++, 0);
        return;
    }
    if (o->phase == M_FLY) {
        o->x += o->right ? 0x400 : -0x400;
        if (player_dx(o) < 6) { o->phase = M_DIVE; o->aux = 0; }
    }
    if (o->phase == M_DIVE) {
        o->vy = 0x400;
        if (move_down(o, &P12)) { o->phase = M_HIT; o->aux = 0; en_anim(o, 0x59, o->aux++, 0); return; }
        en_anim(o, 0x51, o->aux++ & 0x7F, 1);
        return;
    }
    en_anim(o, 0x4D, o->aux++ & 0x7F, 1);
}

static void spawn_missile(Obj *o)
{
    int s = en_spawn(o->stage, BODY, px(o->x) + (o->right ? 20 : -20), px(o->y), o->right);
    if (s < 0) return;
    W(O_HP + s, M_FLY);                                 /* the role: init_obj clears phase for this kind */
}

/* ---- Magnet Man ------------------------------------------------------------ */
static const uint16_t k_hop_vy[3] = {0x49E, 0x688, 0x688};
static const uint16_t k_hop_vx[3] = {0x1B3, 0x200, 0x200};

static void st_hops(Obj *o, uint8_t *ram)
{
    if (ram[R_VAR1]) { ram[R_VAR1]--; return; }         /* landing pause */
    o->right = ram[R_VAR3] & 1;
    o->x += o->right ? o->vx : -o->vx;                  /* move_sprite_left/right: no walls */
    if (grav3(o, &P1E, &P23) != 1) { anim_set(o, 0x20); return; }
    int i = o->timer < 3 ? o->timer : 2;
    o->vy = -k_hop_vy[i]; o->vx = k_hop_vx[i];
    anim_set(o, 0x1F);
    ram[R_VAR1] = 4;
    if (++o->timer < 3) return;
    o->phase = B_INIT | 1; o->timer = 0;
    o->vy = -0x93C;                                     /* high jump */
}

static void st_choose(Obj *o, uint8_t *ram)
{
    int x, y; en_player_pos(&x, &y);
    /* MM3: LFSR ($E4 + $E5) & 1; here the frame counter mixed with the player's x */
    if (((R(0xF3) >> 2) ^ x ^ (x >> 4)) & 1) {
        o->phase = B_INIT | 4;
        ram[R_VAR2] = 240;
        anim_set(o, 0x1E);
        en_face_player(o);
    } else o->phase = B_INIT | 2;
}

static void st_missiles(Obj *o, uint8_t *ram)
{
    if (ram[R_ANIM] != 0x21) {                          /* rising */
        anim_set(o, 0x20);
        if (grav3(o, &P23, &P24)) {                     /* the probe met a solid tile */
            anim_set(o, 0x21);
            ram[R_VAR1] = 0;
            o->timer = 6;
        }
        return;
    }
    en_face_player(o);
    if (--o->timer > 0) return;
    o->timer = 6;
    if (ram[R_ASTATE] != 1) return;
    spawn_missile(o);
    if (++ram[R_VAR1] < 3) return;
    o->phase = B_INIT | 3; o->timer = 0;
    ram[R_VAR2] = 30;
    anim_set(o, 0x20);
    o->vy = 0x680;                                      /* fall 6.80 */
}

static void st_fall(Obj *o, uint8_t *ram)
{
    if (!o->timer) {
        if (--ram[R_VAR2]) return;
        o->timer = 1;
    }
    o->vy = o->vy < 0 ? -o->vy : o->vy;                 /* move_down_collide uses the speed as + = down */
    if (!move_down(o, &P1E)) return;
    anim_set(o, 0x1F);
    o->vy = 0x55;
    ram[R_VAR3] ^= 1;
    o->phase = B_INIT | 0; o->timer = 0;
}

static void st_pull(Obj *o, uint8_t *ram)
{
    int end = player_dx(o) < 24;
    if (!end) {
        push_player(o->stage, o->right ? -0x100 : 0x100);   /* toward him */
        if (ram[R_ASTATE] == 4 && o->aux) ram[R_ASTATE] = 5;
        if (ram[R_ASTATE] == 6 && o->aux) ram[R_ASTATE] = 5;
        end = --ram[R_VAR2] == 0;
    }
    if (end) {
        o->phase = B_INIT | 3;
        o->timer = 0xCA;
        o->cls = 0x16;
        return;
    }
    o->cls = 0x66;                                      /* $AA: contact, shots reflect */
}

static void body(Obj *o)
{
    uint8_t *ram = en_stage_ram();
    if (!(o->phase & B_INIT)) {                         /* MM3's morph: anim $1F, x speed 0 */
        o->phase = B_INIT; o->timer = 0; o->vx = 0; o->vy = 0x55;
        ram[R_VAR1] = ram[R_VAR2] = ram[R_VAR3] = 0;
        anim_set(o, 0x1F);
        o->cls = 0x16;
    }
    o->hitbox = (uint8_t)en_hitbox(32, 32);
    if (en_boss_hits(o) == 2) return;
    if ((o->phase & 7) != 4) o->cls = 0x16;             /* $CA: contact 6, shootable */
    switch (o->phase & 7) {
    case 0: st_hops(o, ram); break;
    case 1: st_choose(o, ram); break;
    case 2: st_missiles(o, ram); break;
    case 3: st_fall(o, ram); break;
    default: st_pull(o, ram); break;
    }
    anim_tick(o);
}

/* slot 8 is the body; the framework's first frame clears phase / speeds of
 * every object of the boss kind but keeps hp, so a child's role comes in hp */
static void ai(Obj *o)
{
    if (o->slot == 8) { body(o); return; }
    if (!(o->phase & 0x80)) { o->phase = R(O_HP + o->slot); o->aux = 0; }
    if (o->phase < M_FLY || o->phase > M_HIT) { o->fate = 2; return; }
    missile(o);
}

AiFn mm6_boss3_magnet(uint8_t mm3)
{
    return mm3 == BODY ? ai : NULL;
}
