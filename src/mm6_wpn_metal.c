/* MM2's Metal Blade (fire_weapon_metal $DB9F; MM2_WEAPONS.md). New B press,
 * at most 3 out, 1 unit per 4 shots. Thrown from Mega Man's centre in one of
 * 8 directions from the d-pad (4.00 px/f straight, 2.D4 per axis diagonal);
 * flies through walls until it leaves the screen. Spinning 16x16 blade. */
#include "mm6_weapons_ai.h"

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, 0) >= 3) return 0;
    int pad = wpn_buttons_held(), up = (pad & 0x08) != 0, down = (pad & 0x04) != 0;
    int left = (pad & 0x02) != 0, right = (pad & 0x01) != 0;
    int face = right ? 1 : left ? 0 : wpn_player_right();
    int vx, vy;
    if ((up && down) || (left && right)) return 0;                 /* MM2's table: no shot speed */
    if (up || down) {
        int diag = left || right;
        vx = diag ? 0x2D4 : 0;
        vy = (diag ? 0x2D4 : 0x400) * (up ? -1 : 1);
    } else { vx = 0x400; vy = 0; }
    int x, y;
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x, y, face, 0xE2, wpn_hitbox(16, 16), 1, 3);
    if (s < 0) return 0;
    wpn_set_speed(s, face ? vx : -vx, vy);
    wpn_use_every(k, 4);
    return 1;
}

static void shot(Shot *s)
{
    s->x += s->vx; s->y += s->vy;
    s->loop = 1;
}

static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn_metal(void) { return &k_def; }
