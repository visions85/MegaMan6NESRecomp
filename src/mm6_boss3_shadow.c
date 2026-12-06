/* Mega Man 3's Shadow Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm3/MM3_BOSSES.md). Body and projectiles: MM3 type $4E.
 *
 * MM3 (bank06 main_shadow_man, routine $C3): jumps toward the player (x drift
 * 0.5 px/f, a random height of 4 per landing); on the third landing that
 * landing's pick decides: slide along the floor at 4 px/f (contact 6, low
 * hitbox, dust left behind) until a wall or 8 frames past the player, or throw
 * two Shadow Blades (one up-forward, one straight) that hover above his head
 * for 24 frames first. The pick also gives the first jump after the attack.
 *
 * RAM: body phase bits 0-3 = MM3 state, bit 4 = var2 (1 = slide);
 * timer = MM3 timer (landings / throw delay / post-pass); aux = var1 (landing
 * pause, blades thrown + anim ticks, passed the player). vy is kept between
 * states (MM3 keeps yvel). Children (any slot but 8): role in HP at spawn
 * (0/1 blade, 2 dust), because the framework's first-frame init of the boss
 * kind clears phase / speeds / timer / aux; phase bit 7 once set up. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

enum { TYPE = 0x4E, BODY_SLOT = 8, SLIDE_NEXT = 0x10, CHILD = 0x80, DUST = 2 };
enum { S_INIT, S_JUMP, S_DECIDE, S_THROW, S_SLIDE };
enum { A_STAND = 0x3D, A_SLIDE = 0x3E, A_JUMP = 0x40, A_THROW = 0x41, A_BLADE_IN = 0x42, A_BLADE = 0x43, A_DUST = 0x5A };

static const int k_jump_vy[4] = {0x49E, 0x688, 0x800, 0x688};
static const uint8_t k_jump_slide[4] = {0, 1, 0, 1};

static int solid(const Obj *o, int x, int y)
{
    if (y < 0) y = 0;
    if (y > 0xEF) y = 0xEF;
    return en_solid(en_tile(o->stage, x, y));
}
/* MM3 move_vertical_gravity with probes $22 / $23: floor y+16, ceiling y-26,
 * x -15 / 0 / +15. 1 = landed */
static int move_gravity(Obj *o)
{
    o->y += o->vy;
    int x = px(o->x), y = px(o->y);
    if (o->vy > 0 && (solid(o, x - 15, y + 16) || solid(o, x, y + 16) || solid(o, x + 15, y + 16))) {
        o->y = (int32_t)(((y + 16) & ~15) - 16) << 8;
        o->vy = 0x55;
        return 1;
    }
    if (o->vy < 0 && (solid(o, x - 15, y - 26) || solid(o, x, y - 26) || solid(o, x + 15, y - 26))) {
        o->y = (int32_t)((((y - 26) & ~15) + 16) + 26) << 8;
        o->vy = 0x55;
        return 0;
    }
    en_gravity3(o);
    return 0;
}
/* MM3 move_left/right_collide with $24/$25: x +-16, points y-24 then +24, +24.
 * MM3's check_tile_collision steps one 16 px tile row per point at most (it
 * tests bit 4 of y), so the 48 px span reads the rows of y-24, y-24 and y-8:
 * the floor never counts as a wall. 1 = wall (x snapped to it). */
static int move_x(Obj *o, int speed)
{
    o->x += o->right ? speed : -speed;
    int ex = px(o->x) + (o->right ? 16 : -16), y = px(o->y) - 24;
    if (y < 0) y = 0;
    int row = y >> 4, hit = 0;
    for (int i = 0; i < 3 && !hit; ++i) {
        if (i) { int ny = y + 24; if ((ny ^ y) & 0x10) ++row; y = ny; }
        hit = solid(o, ex, row * 16 + 8);
    }
    if (hit) {
        if (o->right) o->x -= (int32_t)(ex & 15) << 8;
        else o->x += (int32_t)(16 - (ex & 15)) << 8;
    }
    return hit;
}
static int rnd(const Obj *o)
{
    int x, y;
    en_player_pos(&x, &y);
    int r = R(0xDF) + R(0xF3) + x + (x >> 2) + px(o->x) + o->timer;   /* $DF: MM6's random byte, read only */
    return r ^ (r >> 3);
}
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }

/* ---- children ------------------------------------------------------------ */
static void child(Obj *o)
{
    if (R(O_BANK + BODY_SLOT) != 0x39 || R(O_TYPE + BODY_SLOT) != R(O_TYPE + o->slot)) { o->fate = 2; return; }   /* boss dead: MM3 clears the slots */
    W(O_INBOX + o->slot, 0);
    if (!(o->phase & CHILD)) { o->phase = CHILD | (o->hp & 0x0F); o->aux = 0; }
    int role = o->phase & 0x0F, t = o->aux;
    if (role == DUST) {                                  /* anim $5A in place, no contact */
        o->cls = 0;
        if (t >= en_anim_len(o, A_DUST)) { o->fate = 2; return; }
        en_anim(o, A_DUST, t, 0);
        o->aux = t + 1;
        return;
    }
    /* $C6 Shadow Blade: anim $42 above his head until its state 6, then $43, y + 14, flies */
    o->cls = 0xD0 | 4; o->hitbox = (uint8_t)en_hitbox(14, 14);
    int n = en_anim_frames(o, A_BLADE_IN), len = en_anim_len(o, A_BLADE_IN);
    int start = n > 0 ? len / n * 6 : 24;
    if (t < start) { en_anim(o, A_BLADE_IN, t, 0); o->aux = t + 1; return; }
    if (t == start) o->y += 14 << 8;
    o->aux = t < 0x7F ? t + 1 : start + 1;
    en_anim(o, A_BLADE, t - start, 1);
    o->x += o->right ? (role ? 0x480 : 0x32E) : -(role ? 0x480 : 0x32E);
    o->y += role ? 0 : -0x32E;
    int sx = px(o->x) - CAM_X, y = px(o->y);
    if (sx < 0 || sx > 255 || y < 0 || y > 0xEF) o->fate = 2;
}

/* ---- body ------------------------------------------------------------------ */
static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    int st = o->phase & 0x0F, slide = (o->phase & SLIDE_NEXT) != 0;
    o->cls = 0x10 | (st == S_SLIDE ? 6 : 4);
    switch (st) {
    case S_INIT:                                         /* after every attack */
        o->timer = 0; o->aux = 0;
        st = S_JUMP;
        break;
    case S_JUMP:
        if (o->aux) {                                    /* landing pause: anim $40 state 1 */
            en_anim_hold(o, A_JUMP, 1);
            --o->aux;
            break;
        }
        move_x(o, 0x80);
        if (!move_gravity(o)) { en_anim_hold(o, A_JUMP, 0); break; }
        en_anim_hold(o, A_JUMP, 0);
        o->aux = 4;
        {
            int i = rnd(o) & 3;
            o->vy = -k_jump_vy[i];
            slide = k_jump_slide[i];
        }
        en_face_player(o);
        if (++o->timer >= 3) st = S_DECIDE;
        break;
    case S_DECIDE:
        if (!slide) {
            st = S_THROW; o->aux = 0;
            en_anim_hold(o, A_THROW, 0);
            break;
        }
        st = S_SLIDE; o->timer = 8; o->aux = 0;
        en_face_player(o);
        o->hitbox = (uint8_t)en_hitbox(24, 16);
        o->cls = 0x10 | 6;
        if (en_anim_frames(o, A_DUST) > 0) {
            int s = en_spawn(o->stage, TYPE, px(o->x), px(o->y), o->right);
            if (s >= 0) W(O_HP + s, DUST);
        }
        en_anim_hold(o, A_SLIDE, 0);
        break;
    case S_THROW:
        if (o->aux == 0) {                               /* face the player, two blades at y-24 */
            en_face_player(o);
            for (int i = 0; i < 2; ++i) {
                int s = en_spawn(o->stage, TYPE, px(o->x), px(o->y) - 24, o->right);
                if (s < 0) break;
                W(O_HP + s, i);
            }
            o->timer = 20; o->aux = 1;
            en_anim_hold(o, A_THROW, 0);
        } else if (o->aux == 1) {                        /* pose held 20 frames */
            en_anim_hold(o, A_THROW, 0);
            if (--o->timer <= 0) { o->aux = 2; en_anim_hold(o, A_THROW, 1); }
        } else {                                         /* states 1, 3, 5 for 8 frames each */
            int t = o->aux - 2;
            if (t >= 24) { st = S_INIT; en_anim_hold(o, A_THROW, 6); break; }
            en_anim_hold(o, A_THROW, 1 + 2 * (t / 8));
            ++o->aux;
        }
        break;
    case S_SLIDE: {
        int stop = 0;
        if (o->aux && --o->timer <= 0) stop = 1;
        else if (move_x(o, 0x400)) stop = 1;
        else if (!o->aux && dx_player(o) < 8) o->aux = 1;
        en_anim_hold(o, A_SLIDE, 0);
        if (stop) {
            st = S_INIT;
            o->hitbox = (uint8_t)en_hitbox(o->kd->hit_w, o->kd->hit_h);
            o->cls = 0x10 | 4;
            en_face_player(o);
            en_anim_hold(o, A_STAND, 0);
        }
        break;
    }
    }
    o->phase = st | (slide ? SLIDE_NEXT : 0);
}

static void ai(Obj *o)
{
    if (o->slot != BODY_SLOT) child(o);
    else body(o);
}

AiFn mm6_boss3_shadow(uint8_t mm3)
{
    return mm3 == TYPE ? ai : NULL;
}
