/* [G1] MM5 player poses in scenes (mm6_pose5.c).
 *
 * A scene that wants one of MM5's own player animations (the Proto Man scene's $0D / $11 / $1F, the final scene's
 * surprised $C4, the jump 7 ...) calls mm6_pose5_set(anim): from the next sprite pass on (3F:E1E1) MM6's player
 * sprite is hidden and MM5's player anim `anim` is drawn at the player's position and facing (MM6 slot 0's
 * x / y / O_FLAGS $40), its frames read from the player's MM5 ROM at run time (anim bank $12/$13: descriptors
 * $8600/$8700 + anim, frame records $8000-$8300, position lists $8400/$8500; tiles from the record's CHR-ROM 1 KB
 * bank, copied into MM6's body tiles $20-$43 while a pose shows and given back from the form gfxset afterwards).
 * The frames advance as MM5's draw (F:E08F) does: a timer counts up to the descriptor's duration byte, then
 * the phase steps and wraps after the last frame. MM6's blink (O_FLAGS bit 0 already set) skips the frame.
 *
 * mm6_pose5_set(anim)   start anim (phase 0, timer 0: MM5's EA98 / EAE9), also when it is already shown;
 *                       0 = off: MM6's own frames from the next sprite pass.
 * mm6_pose5_show(anim)  the same, but nothing happens if anim is already shown (MM5's "cmp $0558 / beq" guard).
 * mm6_pose5_anim()      the anim shown, 0 = none.
 * mm6_pose5_phase()     MM5's $0540: the frame index (0 = first).
 * mm6_pose5_timer()     MM5's $0570: frames into the current frame.
 * mm6_pose5_behind(on)  draw behind the BG (MM5's flag $10 / OAM $20).
 *
 * The pose ends by itself when the crossover stage changes or slot 0 is empty. State: savestate record
 * "mm6.pose5" (no C statics hold play state). */
#ifndef MM6_POSE5_H
#define MM6_POSE5_H

void mm6_pose5_set(int anim);
void mm6_pose5_show(int anim);
int mm6_pose5_anim(void);
int mm6_pose5_phase(void);
int mm6_pose5_timer(void);
void mm6_pose5_behind(int on);

#endif
