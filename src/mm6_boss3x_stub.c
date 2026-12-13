/* [S3] Stand-ins for Mega Man 3's endgame bosses that have no AI yet (crossover 44-54).
 *
 * Without an AI mm6_enemies.c leaves a kind out of the lists. These types are placed so the stages
 * can be played start to boss room: the object shows its first anim in place, takes hits (MM3 hp,
 * class shootable + contact damage) and explodes. When the stage's boss (not a part, not the first
 * Doc Robot) dies, mm6_wily3_boss_down() clears the stage (mm6_wily3.c). A real AI file for any of
 * these types goes before this lookup in mm6_enemies.c ai3_for and replaces the stand-in.
 *   ($68-$6F Doc Robots: [D3] mm6_boss3d.c)
 *   $5E      Kamegoro Maker (Wily 1)        $5F  its current spawner
 *   $81      Yellow Devil MK-II (Wily 2)    $33  Holograph (Wily 3)
 *   $82/$83  Wily Machine 3 (Wily 5)        $84-$89 its parts
 *   $79-$80  Gamma (Wily 6, $7A the body)   MM6_EN3X_BREAK  Break Man */
#include "mm6_enemies_ai.h"
#include "mm6_enemies3x.h"
#include "mm6_crossover.h"
#include "mm6_wily3.h"

static int stage_boss(int t) { return t == 0x5E || t == 0x81 || t == 0x33 || t == 0x82 || t == 0x7A || t == MM6_EN3X_BREAK; }

static void stub(Obj *o)
{
    const Mm2Anim *a = o->kd->nanims ? mm6_en3x_anim(o->kd->anim) : NULL;
    if (a) en_anim(o, a->id, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    if (en_take_hits(o) == 2 && mm6x_is_mm3x(o->stage) && (stage_boss(o->kd->type) || o->kd->type == mm6_en3x_stage_boss(o->stage)))
        mm6_wily3_boss_down(o->stage);       /* (the first Doc Robot of a Doc stage does not end it) */
}

AiFn mm6_boss3x_stub(uint8_t t)
{
    return t == 0x5E || t == 0x5F || t == 0x33 || (t >= 0x79 && t <= 0x89) || t == MM6_EN3X_BREAK ? stub : NULL;
}
