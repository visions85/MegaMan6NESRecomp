/* MM2's Bubble Lead (fire_weapon_bubble $DB0A, bubble_lead_ai $DF6F;
 * MM2_WEAPONS.md). New B press, at most 2 out (MM2 slots 3,2 -> 2,1),
 * 1 unit per 2 shots. Spawned 16 px ahead at x 1.00, 2.00 up with gravity
 * (MM2's $00.41, $00.1F with Mega Man under water); each frame, before
 * moving, MM2's check_horiz/vert_tile_collision with 7 px probes (snap out of
 * walls / floors): phase 0 airborne -> on a floor (or ceiling) hit phase 1,
 * no gravity, rolling at 2.00 pressed down at 0.40; phase 1: wall ahead ->
 * gone, no floor -> phase 2 dropping straight down at 2.00; phase 2: floor ->
 * rolling again. 16x16, 3 frames x 6. */
#include "mm6_weapons_ai.h"
#include "mm6_crossover.h"

enum { AIR, ROLL, DROP };

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, 0) >= 2) return 0;
    int x, y, face = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x + (face ? 16 : -16), y, face, 0xE2, wpn_hitbox(16, 16), 1, 2);
    if (s < 0) return 0;
    wpn_set_speed(s, face ? 0x100 : -0x100, -0x200);
    wpn_use_every(k, 2);
    return 1;
}

static int gravity(void)
{
    int stage = mm6_crossover_current(), x, y;      /* an MM2 stage (Wily 3's water too) */
    if (stage < 0 || !mm6x_is_game(stage, 2) || R(0x51) != 0) return 0x41;
    wpn_player_pos(&x, &y);
    return mm6_crossover_mm2_tile(stage, x, y) == 8 ? 0x1F : 0x41;
}

/* check_horiz_tile_collision + check_vert_tile_collision (probes 7): 1 = wall ahead, 2 = floor/ceiling */
static int terrain(Shot *s)
{
    int hit = 0, x = wpx(s->x), y = wpx(s->y);
    int hx = s->right ? x + 8 : x - 8;
    if (wpn_solid(hx, y)) {
        hit |= 1;
        x += s->right ? -(hx & 15) : 16 - (hx & 15);
        s->x = (int32_t)x << 8 | (s->x & 0xFF);
    }
    int down = s->vy > 0, vy = down ? y + 7 : y - 7;
    if (wpn_solid(x + 7, vy) || wpn_solid(x - 7, vy)) {
        hit |= 2;
        y += down ? -(vy & 15) : 16 - (vy & 15);
        s->y = (int32_t)y << 8;
        if (s->phase == AIR) s->vy = 0x40;        /* gravity flag: y_vel FF.C0 */
    }
    return hit;
}

static void roll(Shot *s) { s->vx = s->right ? 0x200 : -0x200; s->vy = 0x40; }

static void shot(Shot *s)
{
    int hit = terrain(s);
    if (s->phase == AIR) {
        if (hit & 2) { s->phase = ROLL; roll(s); }
    } else if (s->phase == ROLL) {
        if (hit & 1) { s->fate = 2; return; }
        if (!(hit & 2)) { s->vx = 0; s->vy = 0x200; s->phase = DROP; }
    } else if (hit & 2) { s->phase = ROLL; roll(s); }
    s->y += s->vy;
    if (s->phase == AIR) s->vy += gravity();
    s->x += s->vx;
    s->loop = 1;
}

static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn_bubble(void) { return &k_def; }
