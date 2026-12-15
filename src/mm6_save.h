/* Progress saves for the crossover (mm6_save.c): replaces MM6's passwords.
 * The password screen (shown after a boss or a game over) also writes the
 * save; the title's PASS WORD becomes CONTINUE when a save exists and loads
 * it. Without a save the stock password entry stays. */
#ifndef MM6_SAVE_H
#define MM6_SAVE_H
/* --progress-file FILE: where saves go (required for headless runs, which
 * otherwise never read or write one). Windowed default:
 * <executable dir>/saves/mega-man-nes-remix.progress */
int mm6_save_set_path(const char *path);
/* save slots: slot 1 is that file, slots 2 and 3 add "-2" / "-3" before ".progress" */
#define MM6_SAVE_SLOTS 3
void mm6_save_register(void);
void mm6_save_enable(int on);
/* write the save now (no-op when saves are off or have no path) */
void mm6_save_write(void);
#endif
