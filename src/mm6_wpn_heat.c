/* MM2's Atomic Fire (fire_weapon_atomic $DA9F, atomic_fire_ai $DD34;
 * MM2_WEAPONS.md). A new B press starts a charge (MM2's invisible charge
 * entity in slot 2: here W_CHARGE = CHARGING plus the counter W_COUNTER =
 * MM2's weapon_counter_2, which the menu clears). While charging the counter
 * counts up to $FF and Mega Man's outline/dark colours flash every 4 frames
 * with the level colours; when the level just reached costs more than the
 * energy left the charge is lost. Releasing B fires level 1 (< $7D frames,
 * cost 1, 8x8), 2 (< $BB, cost 6, 16x16) or 3 (cost 10, 24x24) from Mega
 * Man's position at 4 px/f, through walls; at most 2 shots (MM2 slots 4,3:
 * here 1,2; none free = nothing fired or paid). The level is the shot byte's
 * nibble (mm6_weapons_mm2_damage). Differences: no charge sounds ($35-$37 are
 * other sounds in MM6), firing plays $23 (MM2 $38). */
#include "mm6_weapons_ai.h"

#define CHARGING 0xA1                 /* W_CHARGE while the charge "entity" lives */

static const uint8_t k_cost[4] = {7, 1, 6, 10};          /* atomic_fire_cost_tbl $DE44 */
/* atomic_fire_palette_lo/hi_tbl $DE39/$DE3A by level (0 = normal) */
static const uint8_t k_flash[4][2] = {{0x0F, 0x15}, {0x31, 0x15}, {0x35, 0x2C}, {0x30, 0x30}};
static const int k_size[4] = {0, 8, 16, 24};

static int charging(void) { return R(W_CHARGE) == CHARGING && R(W_COUNTER) != 0; }
static int level_of(int c) { return c < 0x7D ? 1 : c < 0xBB ? 2 : 3; }
static void colours(int lvl)            /* palette_sprite+1 / +3 = Mega Man's $0371 / $0373 */
{
    if (wpn_foe()) return;                                    /* [B1b] a foe's charge leaves his colours alone */
    uint8_t o = lvl ? k_flash[lvl][0] : k_wpn[0].pal[0], d = lvl ? k_flash[lvl][1] : k_wpn[0].pal[2];
    if (R(0x0371) == o && R(0x0373) == d) return;
    W(0x0371, o); W(0x0373, d); W(0x46, 1);
}
static void stop(void) { W(W_CHARGE, 0); W(W_COUNTER, 0); colours(0); }

static int fire(int k)
{
    int b = wpn_buttons_held() & 0x40;
    if (!charging()) {
        if (R(W_CHARGE) == CHARGING) stop();                 /* the menu cleared the counter */
        if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0) return 0;
        W(W_CHARGE, CHARGING); W(W_TIMER, 0);                 /* the charge entity is spawned */
    }
    /* the charge entity's AI */
    int c = R(W_COUNTER);
    if (c < 0xFF) W(W_COUNTER, ++c);
    int lvl = level_of(c);
    int t = R(W_TIMER);
    W(W_TIMER, t + 1);
    colours(t & 4 ? lvl : 0);
    if (k_cost[lvl] > wpn_energy(k) + 1) { stop(); return 0; }   /* cannot pay: the charge is lost */
    if (b) return 0;
    if (!wpn_can_shoot()) return 0;                          /* MM6: keep it until he can shoot */
    stop();
    if (wpn_count(k, 0) >= 2) return 0;
    int x, y, face = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x, y, face, (uint8_t)(0xE0 | lvl), wpn_hitbox(k_size[lvl], k_size[lvl]), 1, 2);
    if (s < 0) return 0;
    wpn_set_speed(s, face ? 0x400 : -0x400, 0);
    wpn_use(k, k_cost[lvl]);
    return 1;
}

/* level 1-3 = anims 1-2 / 4-5 / 7-8 (MM2 resets 3/6/9 to the first before it shows) */
static void shot(Shot *s)
{
    int lvl = s->shot & 0x0F, base = lvl >= 3 ? 7 : lvl == 2 ? 4 : 1;
    if (++s->timer >= wpn_dur(s->k, 0, base + s->aux)) { s->timer = 0; s->aux ^= 1; }
    s->anim = base + s->aux;
    s->x += s->vx;
}

static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn_heat(void) { return &k_def; }
