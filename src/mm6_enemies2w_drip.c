/* Mega Man 2's Wily 6 drippers $72 / $73 and their drips $74. MM2: tools/crossover/mm2/MM2_WILY.md
 * 2.6; 0E flash_hazard_ai (0E:7300), pickup_ai_check (0E:7336).
 *
 * A dripper (on the ceiling; 10 contact damage; weapons pass through it: flags $81, no weapon
 * bit) counts frames: below $3E its animation loops over anims 0-1; at $3E it lets the animation
 * run on (anims 2-7) and on the first frame of anim 5 drops a drip 4 px lower (y speed $FF.FF,
 * barely down) and counts again from 1. $72 and $73 behave the same (same AI, same sprite def).
 * The drip falls with MM2's gravity (flags $85) until the cell under it (y + 4, x +- 3) is solid,
 * then splashes (anims 1-2, 10 contact damage, flags kept) and is gone with its empty anim 3. MM2
 * plays sound flash_hazard_bank_table[ent_state] there, an opcode byte read as data whose id is
 * not a sound: no sound here. */
#include "mm6_boss2w.h"

enum { DRIP = 0x74 };

/* aux = anim id | frame count << 3 (MM2's ent_anim_id / ent_anim_frame) */
static void anim_step(Obj *o, int id, int last)
{
    int d = mm6_boss2w_frm(o->kd->frame + (unsigned)id)->dur, c = (o->aux >> 3) + 1;
    if (d < 1) d = 1;
    if (c >= d) { c = 0; if (++id > last) id = 0; }
    o->aux = id | c << 3;
}
static void ai_dripper(Obj *o)
{
    o->cls = (uint8_t)(0xD0 | (o->kd->contact & 0x0F));
    int id = o->aux & 7, tick = o->aux >> 3;
    if (o->phase == 0x3E) {
        if (id == 5 && tick == 0) {
            int s = en_spawn(o->stage, DRIP, px(o->x), px(o->y) + 4, o->right);
            if (s >= 0) en_set_speed(s, 0, 1);               /* MM2 y speed $FF.FF (+ = up) */
            o->phase = 1;
        }
    } else {
        ++o->phase;
        if (id == 2) id = 0;
    }
    o->aux = id | tick << 3;
    en_hold(o, id);
    anim_step(o, id, o->kd->frames - 1);
    W(O_INBOX + o->slot, 0);                                  /* not weapon-collidable */
}
static int solid_at(const Obj *o, int dx, int dy)
{
    return en_solid(en_tile(o->stage, px(o->x) + dx, px(o->y) + dy));
}
static void ai_drip(Obj *o)
{
    o->cls = (uint8_t)(0xD0 | (o->kd->contact & 0x0F));
    W(O_INBOX + o->slot, 0);
    int id = o->aux & 7;
    if (id == 0) {                                            /* falling: frame held */
        o->aux = 0;
        if (o->vy >= 0 && (solid_at(o, -3, 4) || solid_at(o, 3, 4))) {
            o->y = (int32_t)((((px(o->y) + 4) & ~15) - 5) << 8);   /* onto the cell's top */
            o->vy = 0;
            o->aux = 1;
            en_hold(o, 1);
            return;
        }
        en_gravity(o);
        en_move_free(o);
        en_hold(o, 0);
        return;
    }
    if (id >= o->kd->frames - 1) { o->fate = 2; return; }     /* the empty anim: gone */
    en_hold(o, id);
    anim_step(o, id, o->kd->frames - 1);
}

AiFn b2w_drip_ai(uint8_t type)
{
    switch (type) {
    case 0x72: case 0x73: return ai_dripper;
    case DRIP: return ai_drip;
    default: return NULL;
    }
}
