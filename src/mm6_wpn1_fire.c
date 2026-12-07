/* MM1's Fire Storm (weapon 47, MM1 id 4; MM1_WEAPONS.md 3.4: fire_fire_storm
 * 05:$A7CD, fire_storm_flight 05:$A4C7, shotcoll_fire 05:$A2D4).
 * - New B press, the wave not out (MM1's slot 5), energy left: cost 1. The
 *   wave (record 0, anim $60): x +16, Mega Man's y, 4.00 forward; lost off the
 *   screen. The shield (record 1, anim $61) orbits Mega Man for 32 frames: one
 *   of 8 offsets a frame (05:$A4FA y / $A502 x, radius 20), then goes; MM6's
 *   menu stays shut while either is out.
 * - Both pierce and pass walls: each hits an enemy once (shot byte $E2: MM1
 *   enemies take MM1's Fire table, others 2). Hit boxes 16 x 16.
 * State: the shield's Shot.timer = $61; W_MISC 0-1 / 2-3 the wave's / shield's
 * hit masks. */
#include "mm6_weapons_ai.h"

#define WAVE_MASK W_MISC
#define SHIELD_MASK (W_MISC + 2)

static const int8_t k_oy[8] = {20, 14, 0, -14, -20, -14, 0, 14};
static const int8_t k_ox[8] = {0, -14, -20, -14, 0, 14, 20, 14};

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, 0)) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x + (right ? 16 : -16), y, right, 0xE2, wpn_hitbox(16, 16), 1, 7);
    if (s < 0) return 0;
    wpn_set_speed(s, right ? 0x400 : -0x400, 0);
    wpn_mask_clear(WAVE_MASK);
    int old = wpn_find(k, 1, -1);
    if (old >= 0) wpn_kill(old);
    if (wpn_spawn(k, 1, x, y - 20, right, 0xE2, wpn_hitbox(16, 16), 1, 7) >= 0) wpn_mask_clear(SHIELD_MASK);
    wpn_use(k, 1);
    return 1;
}

static void shot(Shot *o)
{
    o->loop = 1; o->nohit = 1;
    if (o->kind == 0) {
        o->x += o->vx;
        if (wpn1_off(o)) { o->fate = 2; return; }
        wpn_hit_once(o, 0xE2, WAVE_MASK);
        return;
    }
    if (++o->timer >= 0x20) { o->fate = 2; return; }
    int px, py, i = o->timer & 7;
    wpn_player_pos(&px, &py);
    o->x = (int32_t)(px + k_ox[i]) << 8; o->y = (int32_t)(py + k_oy[i]) << 8;
    if (!wpn1_off(o)) wpn_hit_once(o, 0xE2, SHIELD_MASK);
}

static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn1_fire(void) { return &k_def; }
