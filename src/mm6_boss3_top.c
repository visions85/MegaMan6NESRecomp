/* Mega Man 3's Top Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm3/MM3_BOSSES.md). Body and projectiles: MM3 type $4B.
 *
 * bank06 main_top_man ($C2) and top_spin_projectile_ai ($C5):
 * - state 1: anim $49 (throw); at anim state 2 three tops appear above his head
 *   (static), at state 3 tick 8 they are released, at state 5 tick 1 -> anim $44.
 * - state 2: stands `timer` frames (60 the first time, 120 later), then spins in
 *   place (anim $47, then $48 at its state 2; hitbox $AA = shots bounce) for as
 *   many frames again.
 * - state 3: dashes at 4 px/f (no terrain) until x >= $D0 (right) or x < $30
 *   (left), turns round (facing and direction), anim $49, back to state 1.
 * Tops: 4/4 px/f forward and up for 8/16/24 frames, hover 50/42/30 frames, then
 * one homing aim at $05.33 and a straight flight; contact 4, not shootable. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

enum { T_INIT, T_THROW, T_STAND, T_DASH };
#define T_STATE   0x0F
#define T_LATER   0x10            /* stand / spin 120 frames (after the first round) */
#define T_DIRR    0x20            /* MM3 var3: dashing right */
#define T_SPIN    0x40            /* spin anim running ($47 while T_TOPS, else $48) */
#define T_TOPS    0x80            /* MM3 var2: tops thrown this round */

/* top (any slot but the body's): phase */
enum { TOP_HELD = 0x80, TOP_LAUNCH, TOP_HOVER, TOP_AIM, TOP_FLY };

static int dur(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int body_alive(const Obj *o)
{
    return R(O_TYPE + 8) == R(O_TYPE + o->slot) && R(O_BANK + 8) == 0x39;
}
static int off_room(const Obj *o)
{
    int sx = px(o->x) - CAM_X, y = px(o->y);
    return sx < 0 || sx > 255 || y < 0 || y >= 0xF8;
}

static void top(Obj *o)
{
    static const uint8_t k_launch[3] = {0x08, 0x10, 0x18}, k_hover[3] = {0x32, 0x2A, 0x1E};
    W(O_INBOX + o->slot, 0);
    if (!body_alive(o)) { o->fate = 2; return; }
    if (!(o->phase & 0x80)) {                         /* first frame: index from hp (set by the body) */
        int i = o->hp > 2 ? 2 : o->hp < 0 ? 0 : o->hp;
        o->timer = k_launch[i]; o->aux = k_hover[i]; o->hp = 0;
        o->vx = o->vy = 0; o->phase = TOP_HELD;
    }
    o->cls = 0xD0 | 4; o->hitbox = (uint8_t)en_hitbox(8, 8);
    switch (o->phase) {
    case TOP_LAUNCH:
        o->x += o->right ? 0x400 : -0x400; o->y -= 0x400;
        if (--o->timer <= 0) { o->timer = 0; o->phase = TOP_HOVER; }
        break;
    case TOP_HOVER:
        if (--o->aux <= 0) o->phase = TOP_AIM;
        break;
    case TOP_AIM: {                                   /* calc_homing_velocity, speed $05.33 */
        int x, y;
        en_player_pos(&x, &y);
        int dx = x - px(o->x), dy = y - px(o->y), ax = abs(dx), ay = abs(dy), s = 0x533, vx, vy;
        if (ay >= ax) { vy = s; vx = ay ? s * ax / ay : 0; }
        else { vx = s; vy = s * ay / ax; }
        o->vx = dx >= 0 ? vx : -vx; o->vy = dy >= 0 ? vy : -vy;
        o->phase = TOP_FLY;
    }   /* fall through */
    case TOP_FLY:
        en_move_free(o);
        break;
    }
    en_anim(o, 0x46, R(0xF3), 1);
    if (off_room(o)) o->fate = 2;
}

static void throw_tops(Obj *o)
{
    for (int i = 0; i < 3; ++i) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) - 14, o->right);
        if (s < 0) break;
        W(O_HP + s, i);
    }
}
static void release_tops(Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == TOP_HELD)
            W(O_PHASE + s, TOP_LAUNCH);
}

static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    int st = o->phase & T_STATE, n = o->phase & T_LATER ? 120 : 60;
    switch (st) {
    case T_INIT:                                      /* morph left anim $49 at its start */
        o->timer = 60; o->aux = 0; o->vx = o->vy = 0;
        o->phase = T_THROW;
        break;
    case T_THROW: {
        o->cls = 0x10 | 6;
        int d = dur(o, 0x49), as = o->aux / d, af = o->aux % d;
        if (as == 2 && !(o->phase & T_TOPS)) { throw_tops(o); o->phase |= T_TOPS; }
        if (as == 3 && (af & 8)) release_tops(o);
        if (as == 5 && af > 0) { o->phase = (o->phase & ~T_STATE) | T_STAND; o->aux = 0; o->timer = n; }
        break;
    }
    case T_STAND:
        if (!(o->phase & T_SPIN)) {
            if (o->phase & T_TOPS) {
                if (--o->timer > 0) break;
                o->phase |= T_SPIN; o->aux = 0; o->cls = 0x60 | 6;   /* anim $47, hitbox $AA */
                o->timer = n;
            }
        } else if ((o->phase & T_TOPS) && o->aux / dur(o, 0x47) == 2) {
            o->phase &= ~T_TOPS; o->aux = 0;                         /* anim $48 */
        }
        if (--o->timer <= 0) { o->phase = (o->phase & ~T_STATE) | T_DASH | T_LATER; o->timer = 120; }
        break;
    case T_DASH: {
        int r = (o->phase & T_DIRR) != 0;
        o->x += r ? 0x400 : -0x400;
        int mx = px(o->x) & 0xFF;
        if (r ? mx >= 0xD0 : mx < 0x30) {
            o->phase ^= T_DIRR; o->right = !o->right;
            o->phase = (o->phase & ~(T_STATE | T_SPIN | T_TOPS)) | T_THROW;
            o->aux = 0;
        }
        break;
    }
    }
    /* the anim this state shows, at aux ticks since it started */
    st = o->phase & T_STATE;
    int id = st == T_STAND || st == T_DASH ? (o->phase & T_SPIN ? (o->phase & T_TOPS ? 0x47 : 0x48) : 0x44) : 0x49;
    int len = en_anim_len(o, id);
    en_anim(o, id, o->aux, 1);
    o->aux = len > 0 ? (o->aux + 1) % len : 0;
}

static void ai(Obj *o) { if (o->slot == 8) body(o); else top(o); }

AiFn mm6_boss3_top(uint8_t mm3)
{
    return mm3 == 0x4B ? ai : NULL;
}
