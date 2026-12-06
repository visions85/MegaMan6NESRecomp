/* MM5's Water Wave (weapon 34; mm5_weapons.json id 1, fire 1B:$92AF, AI
 * 1D:$B481). A B press with no shot out, Mega Man on the ground and no wall
 * in front (cost 2) sends 3 waves (sub $B2) from x +16 / -15, y +8, x speed
 * 03.00, y speed 00.40 down; waves 2 and 3 wait 3 and 6 frames hidden.
 * - A wave falls with gravity and only moves forward while it stands on the
 *   floor (MM5: E7B7 then the wall move EA3F only on landing).
 * - Its anim (6 frames of 3: grows, then shrinks) moves it 4 px up per phase
 *   for phases 0-2 and down for 3-5, so its foot stays on the floor; the
 *   hitbox follows the height.
 * - At a wall it stops and goes at the next phase 5.
 * - Hits through MM6's shot test (shot byte $E2: MM5 objects take MM5's
 *   Water table, whose bit 7 deletes enemy projectiles; others 2); consumed
 *   by what it hits, never deflected.
 * State: Shot.aux = start delay, Shot.timer = anim age, Shot.phase bit 0 =
 * stopped at a wall, bit 1 = shown. */
#include "mm6_weapons_ai.h"

static const int8_t k_dy[6] = {-4, -4, -4, 4, 4, 4};

static int grounded(int x, int y) { return wpn_solid(x - 4, y + 13) || wpn_solid(x + 4, y + 13); }

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    if (!grounded(x, y) || wpn_solid(x + (right ? 16 : -16), y + 8)) return 0;
    int n = 0;
    for (int i = 0; i < 3; ++i) {
        int s = wpn_spawn(k, 0, x + (right ? 16 : -15), y + 8, right, 0xE2, wpn_hitbox(8, 8), 1, 3);
        if (s < 0) break;
        wpn_set_speed(s, right ? 0x300 : -0x300, 0x40);
        W(0x03E6 + s - 1, i * 3);                          /* S_AUX: start delay 0, 3, 6 */
        ++n;
    }
    if (!n) return 0;
    wpn_use(k, 2);
    return 1;
}

static void shot(Shot *o)
{
    if (o->aux) { --o->aux; o->hidden = 1; o->nohit = 1; o->anim = 0; return; }
    int ph = (o->timer / 3) % 6, h = ph <= 3 ? ph : 6 - ph;
    if (o->timer % 3 == 0) {                              /* a new phase */
        if (o->phase & 2) o->y += k_dy[(ph + 5) % 6] * 256;   /* the last phase's step (not before the first) */
        if ((o->phase & 1) && ph == 5) { o->fate = 2; return; }
    }
    o->timer = (o->timer + 1) % 18; o->phase |= 2;
    o->anim = ph;
    o->hitbox = wpn_hitbox(16, 8 + 8 * h);
    /* gravity and the floor under its foot (origin + 4 + 4 * height) */
    o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
    int x = wpx(o->x), foot = wpx(o->y) + 4 + 4 * h;
    int landed = 0;
    if (o->vy >= 0 && wpn_solid(x, foot + 1 + (o->vy >> 8))) {
        int g = foot + 1 + (o->vy >> 8);
        while (g > foot + 1 && wpn_solid(x, g - 1)) --g;   /* the floor's top */
        o->y += (g - 1 - foot) * 256; o->vy = 0; landed = 1;
    } else o->y += o->vy;
    if (landed && !(o->phase & 1)) {
        int ahead = x + (o->vx > 0 ? 8 : -8);
        if (wpn_solid(ahead, foot - 4)) o->phase |= 1;
        else o->x += o->vx;
    }
}

static const WpnDef k_def = {fire, shot, 0, 0, 0, 0};
const WpnDef *mm6_wpn5_water(void) { return &k_def; }
