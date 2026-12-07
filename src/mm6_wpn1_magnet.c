/* MM1's Magnet Beam (weapon 49, MM1 id 7; MM1_WEAPONS.md 3.7: fire_magnet_beam
 * 05:$A893, magnet_flight 05:$A620, platform_ride_check 05:$9634). Obtained
 * from the item in Elec Man's stage (mm6_weapons_mm1_magnet_pickup).
 * - New B press with fewer than 5 beams out and 2 units left: cost 2, a new
 *   segment (lifetime $9C = 156 frames, counted once it is finished).
 * - While B stays held it grows: length + 1 a frame up to $41; its centre (the
 *   "tip") is Mega Man's x +- (2 x length + 16, + 8 when that is a multiple of
 *   8) at his y, facing his way. A solid tile at the tip, or B let go,
 *   finishes it; it then stays where it is.
 * - It is a platform: MM1 lands Mega Man on it within 2 x (length & $7C) + 16
 *   of the centre, on its y. Here: one or two one-way MM6 platform objects
 *   (wpn_plat_*, enemy slots) whose top is the beam's y, with the MM6 hitboxes
 *   nearest that half width (one object up to 60 px, two beyond).
 * - Drawn as MM1 does it, 16 x 8 pieces (two $E8 tiles) every 16 px across
 *   the span (centre +- 2 x (length & $7C)); MM1 drew one piece a frame
 *   (flicker); here all of them while the sprite budget lasts, else a
 *   rotating subset. It never hits anything.
 * State: the beam is a hidden shot (kind 0): Shot.phase = length, timer =
 * lifetime, aux = 1 while growing; its platform objects keep the shot's slot
 * in $060D and their part in $0624. W_TIMER = frame count (drawing). */
#include "mm6_weapons_ai.h"
#include <stdlib.h>

#define K 49
#define MAX_BEAMS 5
enum { O_TYPE = 0x03A0, O_FLAGS = 0x03B7, O_SPRBANK = 0x0458, O_XPAGE = 0x046F, O_X = 0x0486, O_YPAGE = 0x04B4,
       O_Y = 0x04CB, O_HITBOX = 0x059A, O_PHASE = 0x060D, O_TIMER = 0x0624, S_KIND = 0x05B2 };

static int is_beam(int s)
{
    return s >= 1 && s <= 7 && R(O_TYPE + s) == 0x81 && R(O_SPRBANK + s) == 0xE4 && R(S_KIND + s - 1) - 1 == k_wpn[K - 1].kind;
}

static int fire(int k)
{
    W(W_TIMER, R(W_TIMER) + 1);
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 1 || !wpn_can_shoot() || wpn_count(k, 0) >= MAX_BEAMS) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x, y, right, 0, wpn_hitbox(16, 8), 1, 7);
    if (s < 0) return 0;
    W(O_PHASE + s, 0); W(O_TIMER + s, 0x9C); W(0x03E6 + s - 1, 1);   /* length 0, lifetime, growing */
    wpn_use(k, 2);
    return 1;
}

/* the MM6 hitbox whose half width is nearest w (flattest on a tie) */
static int hitbox_w(int w)
{
    int best = 0x25, bd = 1 << 30;
    for (int i = 1; i < 0x69; ++i) {
        if (i == 0x19 || i == 0x4D || !wpn_hb_w(i)) continue;
        int d = abs(wpn_hb_w(i) - w) * 64 + wpn_hb_h(i);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
static int part_of(int beam, int part)
{
    for (int n = 0;; ++n) {
        int p = wpn_plat_find(K, n);
        if (p < 0) return -1;
        if (R(O_PHASE + p) == beam && R(O_TIMER + p) == part) return p;
    }
}
/* the beam's platform objects: top = its y, centred on its tip */
static void platforms(const Shot *o)
{
    int len = o->phase, hw = 2 * (len & 0x7C) + 8, n = hw > 60 ? 2 : 1, half = hw / n;
    int id = hitbox_w(half), h = wpn_hb_h(id), cx = wpx(o->x), y = wpx(o->y) + h;
    for (int part = 0; part < 2; ++part) {
        int p = part_of(o->slot, part);
        if (part >= n) { if (p >= 0) wpn_plat_kill(p); continue; }
        if (p < 0) {
            p = wpn_plat_spawn(K, cx, y, o->right);
            if (p < 0) return;
            W(O_PHASE + p, o->slot); W(O_TIMER + p, part);
            wpn_plat_frame(p, K, 0, 0);
        }
        int x = cx + (n == 1 ? 0 : part ? half : -half);
        W(O_XPAGE + p, x >> 8); W(O_X + p, x); W(O_YPAGE + p, y < 0 ? 0xFF : y >> 8); W(O_Y + p, y);
        W(O_HITBOX + p, id);
    }
}

static void shot(Shot *o)
{
    o->hidden = 1; o->nohit = 1; o->shot = 0; o->anim = 0;
    if (o->aux) {                                                  /* growing */
        if (wpn_sel_k() == K && (wpn_buttons_held() & 0x40)) {
            int len = o->phase, off = 2 * len + 16, px, py;
            if (len != 0x41) o->phase = len + 1;
            if (!(off & 7)) off += 8;
            wpn_player_pos(&px, &py);
            o->right = wpn_player_right();
            int x = px + (o->right ? off : -off);
            o->x = (int32_t)x << 8; o->y = (int32_t)py << 8;
            if (wpn_solid(x, py)) o->aux = 0;                      /* segment_edge_tile */
        } else o->aux = 0;
    } else if (--o->timer <= 0) {
        o->fate = 2;
        for (int part = 0; part < 2; ++part) { int p = part_of(o->slot, part); if (p >= 0) wpn_plat_kill(p); }
        return;
    }
    platforms(o);
}

static void platform(int s)
{
    if (!is_beam(R(O_PHASE + s))) { wpn_plat_kill(s); return; }
    wpn_plat_solid(s, 1);
    W(O_FLAGS + s, R(O_FLAGS + s) | 1);                           /* drawn by draw() */
}

static void draw(void)
{
    int total = 0;
    for (int s = 1; s <= 7; ++s) if (is_beam(s)) total += (R(O_PHASE + s) & 0x7C) / 4 + 1;
    if (!total) return;
    int m = (total + 19) / 20, f = R(W_TIMER), j0 = 0;             /* about 20 pieces (40 sprites) a frame */
    for (int s = 1; s <= 7; ++s) {
        if (!is_beam(s)) continue;
        int span = 2 * (R(O_PHASE + s) & 0x7C), x = R(O_XPAGE + s) << 8 | R(O_X + s), y = R(O_Y + s);
        for (int j = 0; j <= span / 8; ++j, ++j0)
            if ((j0 + f) % m == 0) wpn_draw_frame(K, 0, 0, x - span + 16 * j, y, 0);
    }
}

static const WpnDef k_def = {fire, shot, 0, platform, draw};
const WpnDef *mm6_wpn1_magnet(void) { return &k_def; }
