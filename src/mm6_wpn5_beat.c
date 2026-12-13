/* MM5's Beat (weapon 42; mm5_weapons.json id $C, fire 1B:$94D0, AI 1D:$B6C8).
 * MM5 gives it for the eight letter plates (here too: mm6_weapons_mm5_letter,
 * the plates placed by mm6_enemies.c). A B press with Beat not out and energy left
 * calls him (sub $9B) from the top of the screen above Mega Man, flying down
 * at 02.80; with Beat out, B fires MM5's buster pellet (sub $18, x +16 /
 * -15, 04.33 px per frame, at most 3, shot byte $E1: MM5 objects take MM5's
 * buster table as 1, others 1), as MM5's handler jumps to the buster.
 * - Beat (sub $9C) parks at Mega Man's back (x -16 / +16, y -24), flying
 *   there at 2.50 px per frame in 16 directions (F:$F470 row $40) while more
 *   than 4 px away.
 * - Parked, every 10 frames he picks the target with the smallest of |dx|,
 *   |dy| (slots $15..8, hittable) and homes on it at 2.50; touching it is a
 *   hit (shot byte $E2: MM5 objects take bank $0C's Beat table, others 2),
 *   costs 2 units, and he goes back. A target that goes ends the homing.
 * - Empty: he flies away up and to the side (01.C6 / 01.C6) and goes.
 * - He goes when another weapon is selected. Beat is never hit-tested by
 *   MM6 (he is his own hit test).
 * State: Shot.phase (ARRIVE, PARK, HOME, LEAVE), Shot.aux = target slot,
 * Shot.timer = frames to the next target search. */
#include "mm6_weapons_ai.h"
#include <stdlib.h>

#define K 42
enum { ARRIVE = 0, PARK = 1, HOME = 2, LEAVE = 3 };
enum { K_ARRIVE = 0, K_BEAT = 1, K_PELLET = 2 };
static const int k_row40[5] = {0, 244, 452, 591, 640};       /* 0, 0.953, 1.766, 2.309, 2.500 */

static int beat_slot(void)
{
    int s = wpn_find(K, K_BEAT, -1);
    return s >= 0 ? s : wpn_find(K, K_ARRIVE, -1);
}

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || !wpn_can_shoot()) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    if (beat_slot() < 0 && wpn_energy(k) >= 0) {
        int s = wpn_spawn(k, K_ARRIVE, x, 8, right, 0xE2, wpn_hitbox(16, 16), 1, 1);
        if (s >= 0) { wpn_set_speed(s, 0, 0x280); SOUND(0x23); return 0; }
    }
    if (wpn_count(k, K_PELLET) >= 3) return 0;               /* MM5's buster */
    int s = wpn_spawn(k, K_PELLET, x + (right ? 16 : -15), y - 1, right, 0xE1, wpn_hitbox(8, 8), 1, 3);
    if (s < 0) return 0;
    wpn_set_speed(s, right ? 0x433 : -0x433, 0);
    return 1;
}

static void toward(Shot *o, int tx, int ty)
{
    wpn5_vel16(wpn5_aim16(tx - wpx(o->x), ty - wpx(o->y)), k_row40, &o->vx, &o->vy);
}

static void shot(Shot *o)
{
    if (o->kind == K_PELLET) { o->x += o->vx; o->anim = 0; return; }
    o->nohit = 1;
    if (wpn_sel_k() != K) { o->fate = 2; return; }
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int hx = x + (right ? -16 : 16), hy = y - 24 < 0 ? 0 : y - 24;
    if (o->phase != LEAVE && wpn_energy(K) < 0) {
        o->phase = LEAVE;
        o->vx = wpx(o->x) - wpn_cam_x() < 0x80 ? -0x1C6 : 0x1C6; o->vy = -0x1C6;
    }
    switch (o->phase) {
    case ARRIVE:
        o->vx = 0; o->vy = 0x280;
        if (wpx(o->y) + 2 >= hy) { o->phase = PARK; wpn_set_kind(o, K_BEAT); }
        break;
    case PARK: {
        int dx = hx - wpx(o->x), dy = hy - wpx(o->y);
        if (abs(dx) >= 4 || abs(dy) >= 4) { toward(o, hx, hy); o->timer = 10; break; }
        o->x = (int32_t)hx << 8; o->y = (int32_t)hy << 8; o->vx = o->vy = 0; o->right = right;
        if (--o->timer > 0) break;
        o->timer = 10;
        int best = 0x100, bt = -1;
        for (int t = 0x15; t >= (wpn_foe() ? 0 : 8); --t) {     /* 1D:$B783 ([B1b] a foe's: Mega Man, "slot 0") */
            if (!wpn_hittable(t)) continue;
            int ex = R(0x046F + t) << 8 | R(0x0486 + t);
            if (!wpn_on_screen_x(ex, 0)) continue;
            int ax = abs(ex - wpx(o->x)), ay = abs(R(0x04CB + t) - wpx(o->y)), m = ax < ay ? ax : ay;
            if (m < best) { best = m; bt = t; }
        }
        if (bt >= 0) { o->phase = HOME; o->aux = bt; o->timer = R(0x03A0 + bt); }   /* timer = its type */
        break;
    }
    case HOME: {
        int t = o->aux;
        if (!wpn_hittable(t) || R(0x03A0 + t) != o->timer) { o->phase = PARK; o->timer = 10; break; }
        toward(o, R(0x046F + t) << 8 | R(0x0486 + t), R(0x04CB + t));
        o->right = o->vx > 0;
        if (wpn_target(o, t) == t) {
            wpn_hit(t, 0xE2);
            wpn_use(K, 2);
            o->phase = PARK; o->timer = 10;
        }
        break;
    }
    default:
        if (!wpn_on_screen_x(wpx(o->x), 16) || wpx(o->y) < -16) { o->fate = 2; return; }
        break;
    }
    o->x += o->vx; o->y += o->vy;
    o->loop = 1;
}

static const WpnDef k_def = {fire, shot, 0, 0, 0, 0};
const WpnDef *mm6_wpn5_beat(void) { return &k_def; }
