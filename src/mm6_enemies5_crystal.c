/* MM5 enemies of Crystal Man's stage (crossover stage 31; mm6_enemies_ai.h, MM5 section;
 * owners of shared types: tools/crossover/enemies/MM6_OBJECT_NOTES.md section 11).
 * Numbers: tools/crossover/mm5/MM5_ENEMIES_4-7.md. No AI yet: a type returns NULL
 * and is not spawned (MM6_MM5_IDLE=1 shows it standing). */
#include "mm6_enemies_ai.h"
#include <stddef.h>

AiFn mm6_ai5_crystal(uint8_t mm5)
{
    (void)mm5;
    return NULL;
}

/* once per frame while the stage is in play (stage-wide state: en_stage_ram() bytes 0-14) */
void mm6_tick5_crystal(void)
{
}
