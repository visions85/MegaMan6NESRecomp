/* [B1b] MM6's own weapons fired by a foe (the Copy Robot, mm6_boss1w_copy.c): C versions of MM6's native shots
 * ($0699 1-7 and 9: Yamato Spear, Wind Storm, Blizzard Attack, Flame Blast, Plant Barrier, Knight Crusher, Silver
 * Tomahawk, Beat) that run as children of the foe's enemy kind in enemy slots 8-$15 (never in the player's shot
 * slots 1-7), aimed / faced from the foe, hurting Mega Man by MM6's own contact check (class $D0 | dmg), with MM6's
 * art (the selected weapon's tiles are loaded since the foe copies the player's selection).
 * fire: a new shot (or shot group) of MM6 weapon v (1-9) from foe object `owner` (its Obj: x, y, right, slot,
 *   stage, kd); dmg = the contact damage; 1 = fired, 0 = could not (no slot, weapon's own limit, v unknown).
 *   The children it spawns are of the owner's kind with O_PHASE in MM6_WPNFOE6_PH .. MM6_WPNFOE6_PH + 7.
 * shot: one frame of such a child (the owner's AI calls it for those phases; it deletes the child itself, fate 2, off
 *   screen, when the player selects another weapon, or when the owner's slot no longer holds the owner).
 * Child RAM (see mm6_wpnfoe6.c): phase $C8 + role (0 Yamato 1 Wind 2 Blizzard piece 3 Flame 4 Plant piece 5 Knight
 *   6 Tomahawk 7 Beat), hp = the owner's slot, cls = $D0 | dmg; the framework's first-frame init is skipped. */
#ifndef MM6_WPNFOE6_H
#define MM6_WPNFOE6_H
#include "mm6_enemies_ai.h"
#define MM6_WPNFOE6_PH 0xC8
int mm6_wpnfoe6_fire(Obj *owner, int v, int dmg);
void mm6_wpnfoe6_shot(Obj *o);
#endif
