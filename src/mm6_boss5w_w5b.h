/* [W5b] Mega Man 5's Wily Press (Wily 3 = crossover 74) and Wily Machine 5 -> Wily Capsule -> the final scene
 * (Wily 4 = crossover 75) on D5a's castle base (mm6_boss5w.h). Shared between the W5b files only:
 *   mm6_boss5w_press.c   the Wily Press ($A0, its underside $A1, the slam $6D, the death $AC / $AD / $30 / $2F)
 *   mm6_boss5w_wm5.c     Wily Machine 5 ($A5 / $B2 / $A6-$A8, the death $A9), the capsule ($AA / $AB / $47, the
 *                        death $C0) and the registration hooks (en5x_w5b_kind / _types, b5w_w5b_ai / _frame)
 *   mm6_boss5w_scene.c   the final scene after the capsule (MM5 player states $1C-$23, Wily $BA, Dr. Light's
 *                        cage $B9, the collapse $C1 / $2F, screen $0B) -> C5's ending via mm6_wily5_boss_down
 * Research: tools/crossover/mm5/MM5_ENDGAME_BOSSES.md 3.5-3.7 and the HANDOFF section "Done (2026-12-17, W5b)". */
#ifndef MM6_BOSS5W_W5B_H
#define MM6_BOSS5W_W5B_H
#include "mm6_boss5w.h"
#include "mm6_enemies5x.h"
#include <stdint.h>

#define W5B_W3 (MM6X_WILY5X_FIRST + 2)          /* 74: Wily 3, MM5 stage $0E */
#define W5B_W4 (MM6X_WILY5X_FIRST + 3)          /* 75: Wily 4, MM5 stage $0F */

/* an anim (type whose anim bank holds it, sub, id) list into the registration's extra[] */
int w5b_put_anims(const uint8_t (*a)[3], int n, En5xAnim *extra, int cap);
/* MM6's teleport out on slot 0 (as mm6_boss4w_wm4.c / mm6_boss5w.c) */
void w5b_beam_out(void);
int mm6x5_bg_set(int k, const uint8_t c[16], int r1);   /* mm6_crossover5.c (as mm6_train5.c declares it) */
int w5b_tracing(void);                          /* MM6_B5W_TRACE=1 or MM6_ENEMY_TRACE=1 */
void w5b_boom(Obj *o);                          /* the $2F explosion (role in the high nibble, low 0) and its pieces */

/* mm6_boss5w_press.c */
int w5b_press_kind(int k, int type, En5xAnim *extra, int cap);
AiFn w5b_press_ai(uint8_t type);
void w5b_press_frame(int k);

/* mm6_boss5w_scene.c */
int w5b_scene_kind(int k, int type, En5xAnim *extra, int cap);
int w5b_scene_types(int k, En5xType *out, int cap);
AiFn w5b_scene_ai(uint8_t type);
void w5b_scene_frame(int k);
void w5b_scene_begin(int k, int wily_slot);     /* the capsule's death $C0 (0A:$A1F8) hands over */
int w5b_scene_running(void);                    /* 1 from the capsule's death on (stage RAM) */
int w5b_scene_role(Obj *o);                     /* an $A5-kind object of the scene: run it, 1 */
#endif
