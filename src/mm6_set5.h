/* [H5] Dark Man set pieces (mm6_set5.c) */
#ifndef MM6_SET5_H
#define MM6_SET5_H
/* 3E:DA11 (mm6.x4.layer-probe, first in mm6_layer4.c on_probe): the probe point ($4F:$4D, $4E) lies in a live
 * snake block of Dark Man 3: $11 = max($11, 1) (solid), $13 = 0; returns 1 (the probe returns there), else 0 */
int mm6_set5_probe(void);
#endif
