/* Mega Man 2's Wily 3 Big Fish ($71, 0E big_fish_ai_main): it waits hidden in its pit (y $E0);
 * once the player is within 56 px it waits big_fish_timer_table[rng % 3] frames (0E:$BC2D:
 * $1F / $2E / $7D; the player leaving resets it), jumps up at 2 px/f to y $80, then falls
 * with gravity back into the pit. Only Quick Boomerang and Crash Bomber hurt it (MM2's tables);
 * the buster and every other weapon do nothing (MM2 rules). 10 contact damage. */
#include "mm6_boss2w.h"
#include "mm6_weapons.h"
#include <stdlib.h>

enum { FISH = 0x71 };
enum { F_WAIT, F_COUNT, F_JUMP };
static void ai_fish(Obj *o)
{
    int x, y; en_player_pos(&x, &y);
    int d = abs(x - px(o->x));
    o->right = x > px(o->x);
    if (o->phase == F_WAIT) {
        o->hidden = 1; o->cls = 0; o->hp = 0;
        if (d < 0x38) { o->timer = b2w_rd(14, 0xBC2Du + (unsigned)(b2w_rng() % 3)); o->phase = F_COUNT; }
        W(O_INBOX + o->slot, 0);
        return;
    }
    if (o->phase == F_COUNT) {
        o->hidden = 1; o->cls = 0;
        W(O_INBOX + o->slot, 0);
        if (d >= 0x38) { o->phase = F_WAIT; return; }
        if (--o->timer > 0) return;
        o->vy = -0x200; o->phase = F_JUMP; o->aux = 0;
    }
    o->hidden = 0;
    o->cls = (uint8_t)(0x10 | 10);
    if (o->aux) en_gravity(o);                                /* gravity from the top of the jump */
    else if (px(o->y) < 0x80) { o->vy = 1; o->aux = 1; }
    en_move_free(o);
    if (o->vy > 0 && px(o->y) >= 0xE0) { o->y = 0xE0 << 8; o->vy = 0; o->phase = F_WAIT; o->hidden = 1; o->cls = 0; return; }
    en_loop_all(o);
    uint8_t v = R(O_INBOX + o->slot);
    if (v && v != 0x20 && v != 0x30 && v != 0x40 && !((v >> 4) == 0xE && mm6_weapons_mm2_damage(FISH, -1, v) > 0))
        W(O_INBOX + o->slot, 0);                              /* not an MM2 weapon that hurts it */
    en_take_hits(o);
}
AiFn b2w_fish_ai(uint8_t type) { return type == FISH ? ai_fish : NULL; }
