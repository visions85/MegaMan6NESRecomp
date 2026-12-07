/* Mega Man 1 enemies of Bomb Man's stage (crossover stage 34, MM1 stage 2): AIs by MM1
 * type, and the stage tick. Framework and conventions: mm6_enemies_ai.h (MM1 section);
 * template: the Met in mm6_enemies1_guts.c; shared types (Kamadoma, Gabyoall, Screw
 * Bomber, Killer Bomb, Mambu, the Blasters, Suzy, bullets): mm6_enemies1_common.c.
 *
 * Bomb-only: $0D Bombombomb (+ its $26 fragments), $12 Sniper Joe, $23 Blaster (the
 * shared turret routine). */
#include "mm6_enemies_ai.h"
#include "mm6_music.h"

/* MM1 engine pieces of mm6_enemies1_common.c */
int en1x_contact(const Obj *o);
int en1x_draw(Obj *o, int af);
int en1x_face(Obj *o);
int en1x_burst(const Obj *o, int x, int y, int af);

/* $0D Bombombomb (ai_splitter 05:$AFB5). A shell (ctrl = timer != 0: invisible, no
 * contact, a floater) counts down; at 0, while another Bombombomb is in the air it waits
 * on, else it leaps: flags $13 (visible, contact, gravity, tiles), yvel 8.F1. Past the
 * apex (yvel_px negative) it bursts: an explosion $1B (it hurts; en1x_burst) and four $26
 * fragments (rows $48 $48 $44 $44 after zero_velocity, flags $B043: right / left), then
 * the shell parks at y $D8 for $BB frames. Never shootable. phase 1 = in the air. */
static void ai_bombombomb(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    int fl;
    if (o->timer) {
        o->timer = (o->timer - 1) & 0xFF;
        if (!o->timer) {
            int busy = 0;                                       /* find_entity_by_type: a visible sibling */
            for (int s = FIRST_SLOT; s <= LAST_SLOT && !busy; ++s)
                busy = s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == 1;
            if (busy) o->timer = 1;
            else { o->phase = 1; o->vy = -0x8F1; }
        }
        fl = o->phase ? EN1_F_GRAVITY | EN1_F_TILE : 0;
        en1_motion(o, fl, 0, 0);
    } else {
        en1_motion(o, EN1_F_GRAVITY | EN1_F_TILE, 0, 0);
        if (!o->fate && o->vy > 0) {                           /* past the apex */
            en1x_burst(o, px(o->x), px(o->y), 1);
            for (int i = 3; i >= 0; --i) {
                unsigned b = en1_rd(5, 0xB043u + (unsigned)(i & 1));
                int s = en_spawn(o->stage, 0x26, px(o->x), px(o->y), (b & 0x40) != 0);
                if (s < 0) continue;
                int yv, xv;
                en1_row_raw((i & 0x0E) * 2 + 0x44, &yv, &xv);
                en_set_speed(s, xv, -yv);
            }
            o->timer = 0xBB;
            o->phase = 0;
            o->y = (int32_t)0xD8 << 8;
        }
    }
    if (o->fate) return;
    o->hidden = !o->phase;
    o->cls = o->phase ? (uint8_t)(0xD0 | en1x_contact(o)) : 0;
    en_hold(o, 0);
}

/* $26 Bombombomb fragment (ai_falling_breaker 05:$B876): falls (gravity, tiles); landing
 * or a wall turns it into the explosion $1B with flags $02 (it hurts), sound $12. */
static void ai_fragment(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    int r = en1_motion(o, EN1_F_GRAVITY | EN1_F_TILE, 0, 0);
    if (o->fate) return;
    if (r & (EN1_WALL | EN1_LANDED)) {
        mm6_music_mm1_sfx(0x12);
        en1x_burst(o, px(o->x), px(o->y), 1);
        o->fate = 2;
        return;
    }
    o->phase = en1x_draw(o, o->phase);
}

/* $12 Sniper Joe (ai_hop_shooter 05:$B054). Poses by anim slot (phase = MM1 anim_frame):
 * $30 the shield (shots clank, a clank resets ctrl $20), $10 / $20 standing, 0 in the
 * air. Every frame on the ground lunge_check faces the player and, when that is to the
 * right, leaps at him: slot 0, yvel 5.85, xvel = (|dx| + $38) / 42. Pose $10 is left to
 * the anim (it steps to $20 by itself, ctrl untouched); in $20 at ctrl $10 a $1A shot
 * (row $24, sound $15). ctrl 0 or a landing: a new pose $B0DA / ctrl $B0DD by rng mod 6:
 * odd the shield, 0 / 4 pose $10, 2 a hop of 4.CC. Gravity + tiles (flags $17). */
static void joe_lunge(Obj *o, int *af)
{
    int t = (en1x_face(o) + 0x38) & 0xFF;
    if (o->right) {
        *af = 0;
        o->vy = -0x585;
        o->vx = (t << 8) / 0x2A;
    }
    en_take_hits(o);
    if (!o->fate) en1_motion(o, EN1_F_GRAVITY | EN1_F_TILE, 0, 0);
}
static void ai_sniper_joe(Obj *o)
{
    int af = o->phase, band = af & 0xF0;
    o->cls = (uint8_t)(0x10 | en1x_contact(o));
    if (band == 0x30) {
        en_shield(o);
        if (en1_clank(o)) o->timer = 0x20;                    /* deflect_clank */
        joe_lunge(o, &af);
        if (o->fate) return;
        goto clock;
    }
    if (band == 0) {                                          /* airborne */
        en_take_hits(o);
        if (o->fate) return;
        int r = en1_motion(o, EN1_F_GRAVITY | EN1_F_TILE, 0, 0);
        if (o->fate) return;
        if (!(r & EN1_LANDED)) goto hold;
        o->vx = 0;
        goto new_hop;
    }
    joe_lunge(o, &af);
    if (o->fate) return;
    if (band != 0x20) goto done;
    if (o->timer == 0x10) {
        mm6_music_mm1_sfx(0x15);
        int s = en_spawn(o->stage, 0x1A, px(o->x), px(o->y), o->right);
        if (s >= 0) {
            int yv, xv;
            en1_row_raw(0x24, &yv, &xv);
            en_set_speed(s, xv, -yv);
        }
    }
clock:
    o->timer = (o->timer - 1) & 0xFF;
    if (o->timer) goto hold;
new_hop: {
        int r = en1_random(6), y = 0;
        if (!(r & 1)) {
            y = 1;
            if (r & 2) { y = 2; o->vy = -0x4CC; }
        }
        af = en1_rd(5, 0xB0DAu + (unsigned)y);
        o->timer = en1_rd(5, 0xB0DDu + (unsigned)y);
    }
hold:
    af &= 0xF0;
done:
    o->phase = en1x_draw(o, af);
}

AiFn mm6_ai1_bomb(uint8_t mm1)
{
    switch (mm1) {
    case 0x0D: return ai_bombombomb;
    case 0x12: return ai_sniper_joe;
    case 0x26: return ai_fragment;
    case 0x23: return mm6_ai1_common(0x17);                   /* the shared turret, ctrl $26 at spawn */
    default: return NULL;
    }
}

void mm6_tick1_bomb(void) {}
