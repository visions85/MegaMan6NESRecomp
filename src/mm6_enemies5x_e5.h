/* [E5] MM5 castle-only ordinary enemies (mm6_enemies5x_e5ai.c), registered by mm6_enemies5x_e5.c. */
#ifndef MM6_ENEMIES5X_E5_H
#define MM6_ENEMIES5X_E5_H
#include "mm6_enemies5x.h"
#include "mm6_enemies_ai.h"

/* the anims of a castle-only type (as en5x_e5_kind), -1 = not one */
int e5_castle_kind(int k, int type, En5xAnim *x, int cap);
/* its AI by MM5 type (mm6_boss5w's per-worker lookup), NULL = not one */
AiFn b5w_e5_ai(uint8_t type);
#endif
