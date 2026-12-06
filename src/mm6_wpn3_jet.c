/* MM3's Rush Jet (handler $CF66, reached through $CCEF; MM3_WEAPONS.md).
 * Summoned, beamed in and landed like Rush Coil (mm6_wpn3_coil.c, which has
 * the Rush object and fire()). Once Mega Man stands on him (phase RIDE, no
 * more timeout):
 * - while standing on him: 1 unit per 30 frames (empty: Rush vanishes, Mega
 *   Man falls); Up / Down move Mega Man 1.5 px/f with terrain collision (head
 *   probe above, Rush's underside below), y >= $0C; Rush stays under him
 *   (MM3: y + 14 = the object 15 px below, drawn 1 px lower). Left / right
 *   are MM6's own walk at MM3's 01.30, A MM6's jump at MM3's 04.E5 (fire()
 *   in mm6_wpn3_coil.c), B the buster pellet.
 * - always (routine $82 chaser): Rush follows Mega Man's x at min(|dx|, 3)
 *   px/f, stopped by walls (x+-8 at y-7 / y+7), and takes his facing. No
 *   forward flight of its own; after a jump he keeps hovering at his height.
 * - Anim $D7: 2 frames of 5. */
#include "mm6_weapons_ai.h"
#include <stdlib.h>

int mm6_rush_fire(int k);
int mm6_rush_x(int s);
int32_t mm6_rush_y(int s);
void mm6_rush_set_x(int s, int x);
void mm6_rush_set_y(int s, int32_t y);
int32_t mm6_rush_player_y(void);
void mm6_rush_set_player_y(int32_t y);
int mm6_rush_drain(int k);
void mm6_rush_frame(int s, int k, int anim);

#define O_TYPE 0x03A0
#define O_FLAGS 0x03B7
#define O_TIMER 0x0624
#define REST 15

/* Mega Man 1.5 px/f up or down; 0 = blocked */
static int climb(int x, int32_t *py, int dir)
{
    int32_t ny = *py + dir * 0x180;
    int y = (int)(ny >> 8);
    if (dir < 0) {
        if (wpn_solid(x - 7, y - 12) || wpn_solid(x + 7, y - 12)) return 0;   /* head */
        if (y < 0x0C) ny = 0x0C << 8;
    } else if (wpn_solid(x - 8, y + REST + 8) || wpn_solid(x + 8, y + REST + 8)) return 0;   /* Rush's underside */
    *py = ny;
    return 1;
}
void mm6_rush_jet_ride(int s, int on)
{
    int px, py;
    wpn_player_pos(&px, &py);
    if (on && mm6_rush_drain(18)) { W(O_TYPE + s, 0); W(0x03FC + s, 0xFF); W(0x0583 + s, 0); return; }
    /* chaser */
    int x = mm6_rush_x(s), dx = px - x, step = abs(dx) < 3 ? abs(dx) : 3, ry = (int)(mm6_rush_y(s) >> 8);
    if (step) {
        int nx = x + (dx > 0 ? step : -step), ex = nx + (dx > 0 ? 8 : -8);
        if (!wpn_solid(ex, ry - 7) && !wpn_solid(ex, ry + 7)) mm6_rush_set_x(s, nx);
    }
    W(O_FLAGS + s, (R(O_FLAGS + s) & ~0x40) | (wpn_player_right() ? 0x40 : 0));
    if (on) {
        int32_t y = mm6_rush_player_y();
        int held = wpn_buttons_held();
        if (held & 0x08) climb(px, &y, -1);
        else if (held & 0x04) climb(px, &y, 1);
        mm6_rush_set_player_y(y);
        mm6_rush_set_y(s, y + (REST << 8));
    }
    int t = (R(O_TIMER + s) + 1) % 10;
    W(O_TIMER + s, t);
    mm6_rush_frame(s, 18, t / 5);
}

static int fire(int k) { return mm6_rush_fire(k); }
static void shot(Shot *o) { o->fate = 2; }
void mm6_rush_platform(int s);
static const WpnDef k_def = {fire, shot, 0, mm6_rush_platform};
const WpnDef *mm6_wpn3_jet(void) { return &k_def; }
