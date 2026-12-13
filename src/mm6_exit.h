/* EXIT STAGE: a pause-menu entry that leaves the stage for the stage select (mm6_exit.c). */
#ifndef MM6_EXIT_H
#define MM6_EXIT_H
#include <stdint.h>

void mm6_exit_register(void);
void mm6_exit_enable(int on);

/* mm6_tanks.c's tank-row hooks call these first.
 * 38:9521 (a press in the tank row): 1 = handled, the tank code does nothing more. */
int mm6_exit_menu_press(void);
/* 38:9512 (the tank row's wait loop, every frame): 1 = handled, *ret is the hook's return value. */
int mm6_exit_menu_wait(int *ret);

/* mm6_select.c, 3F:F18A on MM6's page: A = $08 (the centre: Mr. X Fortress 1) becomes the MM6
 * fortress stage reached ($51 8-15) when one was left by EXIT STAGE or saved. */
int mm6_exit_fortress_choice(int a);

/* Save byte (version 10): the MM6 fortress stage reached, $51 8-15, or 0. */
uint8_t mm6_exit_fortress(void);
void mm6_exit_set_fortress(uint8_t b);   /* also forgets the capsules */
/* Save bytes (version 11): MM6 Wily 3's capsules done as left ($0348-$034B), put back on its next load. */
void mm6_exit_caps(uint8_t out[4]);
void mm6_exit_set_caps(const uint8_t in[4]);
#endif
