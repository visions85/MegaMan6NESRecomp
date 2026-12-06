/* MM4's Flash Stopper (weapon 23; mm4_weapons.json "Flash Stopper", fire
 * handler 3C, timer $013C/$013D). A B press with 4 units left stops time for
 * 300 frames (cost 4, MM4 sound $17 = MM6 $58):
 * - The backdrop flashes for the first 18 frames: white ($30) on frames with
 *   bit 1 set, the stage colour otherwise (MM6's $0360, upload flag $46).
 * - Objects in slots 8-$15 stop (W_FROZEN = 2, mm6_weapons.c): MM4 objects
 *   that MM4's freeze table (bank $2C $B700) marks (of the bosses only Pharaoh
 *   Man), and other games' objects except a Robot Master. Hits still land.
 * - During the stop B fires MM4's buster pellet (weapon 0's type $18, up to
 *   3, 04.33 px per frame, damage from MM4's buster table on MM4 enemies, 1
 *   elsewhere).
 * The stop is a hidden controller shot (phase CTRL) at the screen centre:
 * timer + aux = frames elapsed, W_MISC = the backdrop colour. It ends at 300
 * frames, when another weapon is selected, or with the object (death, scene;
 * mm6_weapons.c clears W_FROZEN 2 without it). */
#include "mm6_weapons_ai.h"

enum { PELLET = 0, CTRL = 1 };            /* Shot.phase */
#define STOP_FRAMES 300
#define FLASH_FRAMES 18
#define BACKDROP 0x0360

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || !wpn_can_shoot()) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    if (wpn_find(k, 0, CTRL) >= 0) {                          /* the buster while time is stopped */
        int s = wpn_spawn(k, 0, x + (right ? 16 : -15), y - 1, right, 0xE1, 0x14, 1, 3);
        if (s < 0) return 0;
        wpn_set_speed(s, right ? 0x433 : -0x433, 0);
        SOUND(0x23);
        return 1;
    }
    if (!wpn4_can_pay(k, 4)) return 0;
    int s = wpn_spawn(k, 0, wpn_cam_x() + 0x80, 0x80, right, 0, wpn_hitbox(8, 8), 4, 7);
    if (s < 0) return 0;
    W(0x060D + s, CTRL);
    W(W_MISC, R(BACKDROP));
    wpn_use(k, 4);
    wpn_set_frozen(2);
    SOUND(0x58);
    return 1;
}

static void backdrop(int c) { W(BACKDROP, c); W(0x46, 1); }

static void shot(Shot *o)
{
    if (o->phase != CTRL) { o->x += o->vx; o->anim = 0; return; }
    o->shot = 0; o->nohit = 1; o->hidden = 1;
    int e = (o->aux & 1) << 8 | o->timer;
    if (wpn_sel_k() != 23 || e >= STOP_FRAMES) {
        if (e < FLASH_FRAMES) backdrop(R(W_MISC));
        wpn_set_frozen(0);
        o->fate = 2;
        return;
    }
    if (e < FLASH_FRAMES) backdrop(e & 2 ? 0x30 : R(W_MISC));
    else if (e == FLASH_FRAMES) backdrop(R(W_MISC));
    wpn_set_frozen(2);
    o->x = (int32_t)(wpn_cam_x() + 0x80) << 8; o->y = 0x80 << 8;
    ++e;
    o->timer = e & 0xFF; o->aux = e >> 8;
}

static const WpnDef k_def = {fire, shot, 1, 0, 0};
const WpnDef *mm6_wpn4_flash(void) { return &k_def; }
