/* [H1] Mega Man 1's castle set pieces (mm6_set1.c): Wily 3's wall breaker ($2F) and teleport-room
 * service ($30), Wily 1's Foot Holder pair (the $3B of mm6_boss1x_stub.c). */
#ifndef MM6_SET1_H
#define MM6_SET1_H
#include "mm6_enemies_ai.h"
void mm6_set1_breaker(Obj *o);          /* $2F on a Wily stage (mm6_gimmick1.c ai_lift_on) */
void mm6_set1_service(Obj *o);          /* $30 on a Wily stage (mm6_gimmick1.c ai_lift_off) */
/* Wily 1's $3B on its first tick (mm6_boss1x_stub.c): the two Foot Holders */
void mm6_set1_foot_pair(Obj *o);
/* [H1] MM1 zone_priority_override: Wily 2's pits / Fire Man's pool sprites behind the BG (end of the object pass) */
void mm6_set1_sprites(void);
/* [H1] MM1 pickup $45 (pickup_full_refill $C8B0): every owned weapon to full, sound $1A (HP: the caller) */
void mm6_set1_full_refill(void);
void mm6_set1_register(void);           /* savestate record "mm6.set1" (mm6_crossover.c) */
#endif
