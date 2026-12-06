/* MM5's Super Arrow (weapon 41, owned with Star Man's weapon get;
 * mm5_weapons.json id 5, fire 1B:$933F, AI 1D:$B4E8). A B press with fewer
 * than 3 out (cost 2) puts an arrow (sub $20) at x +20 / -20, y -1:
 * - It hovers 30 frames, then speeds up by 00.33 px per frame to 04.00.
 * - At a wall it sticks for 120 frames, then goes (MM5: a harmless puff).
 * - It is a one-way platform (the framework's platform object, mm6_weapons_ai.h):
 *   Mega Man can ride it; it carries him along, and while ridden in flight
 *   it costs 1 unit every 5 frames (1D:$B583).
 * - The first target it touches takes a hit (shot byte $E2: MM5 objects take
 *   MM5's Super Arrow table, others 2) and the arrow is used up.
 * - It goes off screen, when another weapon is selected or when the menu
 *   opens. The frames are drawn 1 px higher (gen_weapon_data.py DY), hitbox $4A.
 * State: phase $060D (HOVER, FLY, STUCK), timer $0624, x speed $05DF/$05F6,
 * $03CE = ride cost counter. */
#include "mm6_weapons_ai.h"

enum { O_FLAGS = 0x03B7, O_AUX = 0x03CE, O_XPAGE = 0x046F, O_X = 0x0486, O_XSUB = 0x049D, O_Y = 0x04CB,
       O_INBOX = 0x056C, O_HITBOX = 0x059A, O_VXL = 0x05DF, O_VXH = 0x05F6, O_PHASE = 0x060D, O_TIMER = 0x0624 };
enum { HOVER = 0, FLY = 1, STUCK = 2 };
#define K 41
#define HITBOX 0x4A

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_plat_count(k) >= 3) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int ax = x + (right ? 20 : -20);
    if (wpn_solid(ax, y - 1)) ax = x;
    int s = wpn_plat_spawn(k, ax, y - 1, right);
    if (s < 0) return 0;
    W(O_PHASE + s, HOVER); W(O_TIMER + s, 30); W(O_VXL + s, 0); W(O_VXH + s, 0); W(O_AUX + s, 5);
    W(O_HITBOX + s, HITBOX);
    wpn_plat_frame(s, k, 0, -1);
    wpn_use(k, 2);
    return 1;
}

static void platform(int s)
{
    int32_t x = (int32_t)(R(O_XPAGE + s) << 16 | R(O_X + s) << 8 | R(O_XSUB + s));
    int y = R(O_Y + s), right = (R(O_FLAGS + s) & 0x40) != 0;
    if (wpn_sel_k() != K || !wpn_on_screen_x((int)(x >> 8), 16)) { wpn_plat_kill(s); return; }
    int px, py;
    wpn_player_pos(&px, &py);
    int on = R(O_INBOX + s) == 0x20 && py < y;               /* stood on it in the last frame */
    W(O_INBOX + s, 0);
    int ph = R(O_PHASE + s), t = R(O_TIMER + s);
    int vx = R(O_VXL + s) | R(O_VXH + s) << 8, dx = 0;
    if (ph == HOVER && !--t) ph = FLY;
    if (ph == FLY) {
        vx += 0x33; if (vx >= 0x400) vx = 0x400;
        int32_t nx = x + (right ? vx : -vx);
        int front = (int)(nx >> 8) + (right ? 12 : -12);
        if (wpn_solid(front, y)) { ph = STUCK; t = 120; }
        else { dx = (int)(nx >> 8) - (int)(x >> 8); x = nx; }
        if (on) {                                              /* ridden: 1 unit every 5 frames */
            int c = R(O_AUX + s) - 1;
            if (c <= 0) { c = 5; wpn_use(K, 1); }
            W(O_AUX + s, c);
        }
    } else if (ph == STUCK && !--t) { wpn_plat_kill(s); return; }
    W(O_PHASE + s, ph); W(O_TIMER + s, t); W(O_VXL + s, vx); W(O_VXH + s, vx >> 8);
    W(O_XPAGE + s, (uint8_t)(x >> 16)); W(O_X + s, (uint8_t)(x >> 8)); W(O_XSUB + s, (uint8_t)x);
    if (on && dx) {                                            /* carry Mega Man (walls stop him) */
        int nx = px + dx;
        if (!wpn_solid(nx + (dx > 0 ? 8 : -8), py)) { W(0x046F, nx >> 8); W(0x0486, nx); }
    }
    if (wpn_energy(K) < 0 && on) { wpn_plat_kill(s); return; }
    W(O_HITBOX + s, HITBOX);
    if (ph != STUCK) {                                         /* its own hit: the arrow is used up */
        Shot o = {0};
        o.x = x; o.y = (int32_t)y << 8; o.hitbox = wpn_hitbox(24, 8);
        int tg = wpn_target(&o, 0x15);
        if (tg >= 0 && tg != s) { wpn_hit(tg, 0xE2); wpn_plat_kill(s); return; }
    }
    wpn_plat_solid(s, 1);
    wpn_plat_frame(s, K, 0, -1);
}

static void shot(Shot *o) { o->fate = 2; }
static const WpnDef k_def = {fire, shot, 0, platform, 0, 0};
const WpnDef *mm6_wpn5_arrow(void) { return &k_def; }
