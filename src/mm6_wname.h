/* The weapon's name above Mega Man after an L/R switch (mm6_wname.c). */
#ifndef MM6_WNAME_H
#define MM6_WNAME_H
void mm6_wname_enable(int on);          /* with --weapon-cycle */
void mm6_wname_show(const char *name);  /* up to 8 of A-Z 0-9 . and space; NULL hides */
void mm6_wname_hide(void);
#endif
