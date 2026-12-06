/* MM5's Star Crash (weapon 37; mm5_weapons.json id 9, fire 1B:$93E7, AI
 * 1D:$B60E). A B press with none out raises the shield around Mega Man
 * (sub $B3 forming, then sub $AB from anim phase 2), pinned to him.
 * - B again (once formed) launches it forward at 03.00 px per frame (cost 2,
 *   1D:$B64F); then it flies straight and hits through MM6's shot test
 *   (consumed by what it hits).
 * - While held it is its own hit test (48 x 48 box): an MM5 enemy projectile
 *   (Star table bit 7) is deleted and the shield goes, costing 3 more units;
 *   anything else it touches takes a hit (shot byte $E2: MM5 objects take
 *   MM5's Star table, others 2) and the shield goes.
 * - It goes when another weapon is selected.
 * State: Shot.phase (FORM, HELD, THROWN), Shot.timer = age. */
#include "mm6_weapons_ai.h"

#define K 37
enum { FORM = 0, HELD = 1, THROWN = 2 };
enum { K_FORM = 0, K_STAR = 1 };

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || !wpn_can_shoot()) return 0;
    int s = wpn_find(k, -1, -1);
    if (s >= 0) {                                              /* launch */
        if (R(0x060D + s) != HELD || wpn_energy(k) < 0) return 0;
        int right = wpn_player_right();
        W(0x060D + s, THROWN);
        W(0x03B7 + s, (R(0x03B7 + s) & ~0x40) | (right ? 0x40 : 0));
        wpn_set_speed(s, right ? 0x300 : -0x300, 0);
        wpn_use(k, 2);
        SOUND(0x23);
        return 0;
    }
    if (wpn_energy(k) < 0) return 0;
    int x, y;
    wpn_player_pos(&x, &y);
    if (wpn_spawn(k, K_FORM, x, y, wpn_player_right(), 0xE2, wpn_hitbox(48, 48), 1, 1) < 0) return 0;
    SOUND(0x23);
    return 0;
}

static void shot(Shot *o)
{
    if (o->phase == THROWN) {
        o->x += o->vx;
        o->loop = 1;
        o->hitbox = wpn_hitbox(32, 32);
        return;
    }
    if (wpn_sel_k() != K) { o->fate = 2; return; }
    int x, y;
    wpn_player_pos(&x, &y);
    o->x = (int32_t)x << 8; o->y = (int32_t)y << 8;
    if (o->timer < 255) ++o->timer;
    if (o->phase == FORM && o->timer >= 6) { o->phase = HELD; wpn_set_kind(o, K_STAR); }
    if (o->phase == FORM) o->anim = o->timer / 3 < 2 ? o->timer / 3 : 2;
    else o->loop = 1;
    o->nohit = 1;
    int t = wpn_target(o, 0x15);
    if (t < 0) return;
    int m = mm6_enemies_mm5_type(t);
    if (m >= 0 && (wpn5_tbl(9, m) & 0x80)) wpn_use(K, 3);    /* an enemy projectile absorbed */
    wpn_hit(t, 0xE2);
    o->fate = 2;
}

static const WpnDef k_def = {fire, shot, 1, 0, 0, 0};
const WpnDef *mm6_wpn5_star(void) { return &k_def; }
