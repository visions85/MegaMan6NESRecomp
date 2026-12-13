/* Paged stage select: one page per game, Mega Man 1 to 6, each a 3x3 grid of
 * that game's bosses. Portraits are read from the player's own ROMs and fitted
 * to MM6's select screen (3 free BG palettes, 1 free sprite palette, the
 * sprite-per-line limit). MM6 and (with the crossover) MM1-MM5 are playable. */
#ifndef MM6_SELECT_H
#define MM6_SELECT_H

/* --mm1-rom/--mm3-rom/... FILE: `game` 1-5, or 0 = identify by checksum.
 * Returns the game number (1-5) or 0 when the file is not a supported ROM. */
int mm6_select_add_rom(const char *path, int game);
/* --mm-rom-dir DIR: every supported ROM in DIR (MM2 also feeds the crossover). */
int mm6_select_add_dir(const char *dir);
void mm6_select_power(void);
void mm6_select_register(void);
/* The next stage select opens on the MM2 page (after MM2's ending, mm6_ending2.c). */
void mm6_select_show_mm2(void);
/* The next stage select opens on game g's page (1-5, 6 = MM6; mm6_exit.c). */
void mm6_select_show_game(int g);
/* JSON fields (no braces) for the TCP command. */
int mm6_select_json(char *out, unsigned long cap);
#endif
