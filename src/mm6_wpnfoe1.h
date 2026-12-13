/* [B1b] Mega Man 1's Copy Robot's own weapon mimics (MM1 copy_fire_mimic 7:$EC2B table): Rolling Cutter type $33,
 * Ice Slasher $34, Hyper Bomb $35 (+ its 12-way ring of type $28), Fire Storm $36 + shield $37, Thunder Beam boss
 * records 7-$0B + $0E-$0F, as children of the Copy Robot's kind (mm6_boss1w_copy.c), so the copy's MM1 weapons are
 * MM1's exactly. MM1 tables are read from the MM1 PRG at run time.
 * fire: copy_fire_mimic for MM1 weapon w (1-5, $5F) from the copy `owner`; 1 = fired (carry clear), 0 = failed.
 * live: copy_weapon_ready's search: 1 = a mimic of weapon w (1 Cutter $33, 3 Bomb $35) is out.
 * shot: one frame of a child; 1 = it is one of this file's (handled), 0 = not ours.
 * frame: MM1's entity pass for the mimics; the copy calls it once a frame at the very end of its body (after its
 *   move, its fire and b1_save; `owner` = the copy in slot 8). MM1 runs its boss handler first, then the entity
 *   pass: the cutter homes on, and the Fire shield orbits, the copy's place of THIS frame, and the copy's next
 *   "one Cutter / Bomb at a time" check sees the entity pass's result. Once a mimic has been run by frame, its own
 *   turn (shot) only keeps it; until the copy calls frame, shot runs them in their own turn (before the copy moves:
 *   the copy's place one frame old, a new mimic's first move a frame late).
 * Art: the typed mimics draw MM1's type-path frames as anim id = the type ($33-$37) in the copy's kind, the ring
 *   shots ($28) the death orb's anim $5F (the same frames), the beam pieces anims $4C-$53 / $77 / $78; a mimic
 *   whose anim the kind lacks is hidden (it still hurts). mm6_wpnfoe1_anims lists the anim-id-path ids the copy's
 *   kind needs (for b1w_copy_anims); the type-path lists $33-$37 must be decoded into the kind by
 *   mm6_enemies1x.c (06:$8770[type], as it does for the Wily Machine's $48 / $4A). */
#ifndef MM6_WPNFOE1_H
#define MM6_WPNFOE1_H
#include "mm6_enemies_ai.h"
int mm6_wpnfoe1_fire(Obj *owner, int w);
int mm6_wpnfoe1_live(int w);
int mm6_wpnfoe1_shot(Obj *o);
void mm6_wpnfoe1_frame(Obj *owner);
int mm6_wpnfoe1_anims(uint8_t *ids, int cap);
#endif
