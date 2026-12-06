/* MM2's Leaf Shield (fire_weapon_leaf $DAE6, leaf_shield_orbit_ai $DE74,
 * leaf_shield_launch_ai $DEED; MM2_WEAPONS.md).
 * - New B press, no shield out, energy >= 3 (MM2 units; deploying is free):
 *   4 leaves (leaf n in slot n+1, MM2's slots 2-5) spread from Mega Man at
 *   (+-r, +-r), r = 0,2..12 (Shot.timer), even leaves left, 0-1 above; they
 *   cannot hit. At r = 12 leaves 1-3 vanish and leaf 0 is the shield (phase 1):
 *   it sits on Mega Man, ring anims 1-4 (4 frames each), 32x32 hit box.
 * - Held: any d-pad direction held throws it (energy -3): left/right at 4 px/f
 *   (right wins if both), else up / down at 4 px/f (up wins); phase 2 flies
 *   straight through walls until MM6 deletes it off screen.
 * - No pose, no sound (MM2's orbit sound $31 has no MM6 equivalent). */
#include "mm6_weapons_ai.h"

enum { FORMING, HELD, THROWN };

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 2 || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int x, y;
    wpn_player_pos(&x, &y);
    for (int s = 4; s >= 1; --s) wpn_spawn(k, 0, x, y, 0, 0, wpn_hitbox(8, 8), s, s);  /* leaf s-1 in slot s */
    return 0;                                    /* MM2: no shooting pose, no sound */
}

static void shot(Shot *s)
{
    int px, py;
    wpn_player_pos(&px, &py);
    if (s->phase == FORMING) {
        int r = s->timer;
        s->x = (int32_t)(px + ((s->slot - 1) & 1 ? r : -r)) << 8;
        s->y = (int32_t)(py + ((s->slot - 1) & 2 ? r : -r)) << 8;
        s->anim = 0; s->shot = 0; s->nohit = 1;
        if (r < 12) { s->timer = r + 2; return; }
        if (s->slot != 1) { s->fate = 2; return; }
        s->phase = HELD; s->timer = 0;
        s->shot = 0xE3; s->hitbox = wpn_hitbox(32, 32);
        s->anim = 1;
        return;
    }
    s->anim = 1 + (s->timer >> 2 & 3);
    s->timer = (s->timer + 1) & 0xFF;
    if (s->phase == THROWN) {
        s->x += s->vx; s->y += s->vy;
        return;
    }
    /* held: on Mega Man; MM6 9AF7/E485 would delete it at screen x < 4 or y off the screen */
    s->x = (int32_t)px << 8; s->y = (int32_t)py << 8;
    int sx = px - (R(0x57) << 8 | R(0x56));
    s->nohit = sx < 4 || sx > 255 || py < 0 || py >= 0xF8;
    int pad = wpn_buttons_held();
    if (!(pad & 0x0F)) return;
    if (pad & 0x03) { s->right = (pad & 0x01) != 0; s->vx = s->right ? 0x400 : -0x400; s->vy = 0; }
    else { s->vx = 0; s->vy = pad & 0x08 ? -0x400 : 0x400; }
    wpn_use(s->k, 3);
    s->phase = THROWN;
}

static const WpnDef k_def = {fire, shot, 1};
const WpnDef *mm6_wpn_wood(void) { return &k_def; }
