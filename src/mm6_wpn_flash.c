/* MM2's Time Stopper (fire_weapon_time_stopper $DC31, time_stopper_ai $E158;
 * MM2_WEAPONS.md). A new B press with none active starts it: a sparkle
 * object (MM2 type $37, no hits) sits at the screen centre while every
 * object in slots 8-$15 is stopped (wpn_set_frozen; Flash Man's body is
 * exempt). 1 unit per 15 frames until the bar is empty; it cannot be
 * cancelled. Robot Masters (MM2 boss_spawn_check, bank0B): Flash Man's HP is
 * held full; Quick Man loses 1 HP every 30 frames (counter starts at 1, not
 * doubled on Normal) and when that empties him the stop ends and he dies.
 * Bosses of other games whose weakness-chart MM2 pick is Time Stopper
 * (mm6_weak.c: Top, Pharaoh, Charge) drain the same way, 1 HP per 60 frames.
 * Object state: phase 0 new / 1 running, timer = the 15-frame drain
 * counter (MM2's x_vel_sub), aux = the boss counter (boss_spawn_timer). */
#include "mm6_weapons_ai.h"
#include "mm6_crossover.h"
#include "mm6_enemies.h"
#include "mm6_weak.h"

enum { B_TYPE = 0x03A0, B_HP = 0x03E5, B_INBOX = 0x056C, HIT_TIMER = 0x0640 };

static int fire(int k)
{
    int n = wpn_count(k, -1);
    if (!n && wpn_frozen()) wpn_set_frozen(0);               /* the object was lost (death, scene) */
    if (!(wpn_buttons_new() & 0x40) || n || wpn_energy(k) < 0 || !wpn_can_shoot()) return 0;
    int cx = R(0x57) << 8 | R(0x56);
    if (wpn_spawn(k, 0, cx + 0x80, 0x80, wpn_player_right(), 0, wpn_hitbox(8, 8), 1, 3) < 0) return 0;
    wpn_set_frozen(1);
    return 1;
}

/* slot 8 is this MM2 stage's Robot Master body (its AI has started) */
static int boss_is(int stage)
{
    return R(0x51) == 0 && mm6_crossover_mm2_current() == stage && mm6_enemies_boss_type(stage) >= 0 &&
           R(B_TYPE + 8) == mm6_enemies_boss_type(stage);
}

/* the slot (8-$15) of this crossover stage's Robot Master body, else -1 */
static int boss_slot(int stage)
{
    int t = R(0x51) == 0 ? mm6_enemies_boss_type(stage) : -1;
    if (t < 0) return -1;
    for (int i = 8; i <= 0x15; ++i) if (R(B_TYPE + i) == t) return i;
    return -1;
}

static void stop(Shot *s)
{
    wpn_set_frozen(0);
    s->fate = 2;
}

static void shot(Shot *s)
{
    s->shot = 0; s->nohit = 1; s->loop = 1;
    if (!s->phase) { s->phase = 1; s->timer = 0x0F; s->aux = 1; }
    if (--s->timer <= 0) {
        s->timer = 0x0F;
        wpn_use(s->k, 1);
        if (wpn_energy(s->k) < 0) { stop(s); return; }
    }
    wpn_set_frozen(1);
    int cx = R(0x57) << 8 | R(0x56);
    s->x = (int32_t)(cx + 0x80) << 8; s->y = 0x80 << 8;
    if (boss_is(5)) W(B_HP + 8, 0x1B);                        /* Flash Man: HP forced full */
    else {                                                    /* Quick Man: -1 per 30 frames; chart picks per 60 */
        int st = mm6_crossover_current(), n = mm6_weak_time_drain(st), b = n ? (st == 4 ? (boss_is(4) ? 8 : -1) : boss_slot(st)) : -1;
        if (b >= 0 && ++s->aux >= n) {
            s->aux = 0;
            int hp = (int8_t)R(B_HP + b) - 1;
            if (hp >= 0) W(B_HP + b, hp);
            else {                                            /* MM2: HP 0 ends the stop; he dies */
                W(B_HP + b, 0); W(HIT_TIMER, 0); W(B_INBOX + b, 0x11);   /* a buster hit at 0 HP on his next frame */
                stop(s);
            }
        }
    }
}

static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn_flash(void) { return &k_def; }
