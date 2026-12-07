/* Mega Man 1 enemies of Cut Man's stage (crossover stage 32, MM1 stage 0): AIs by MM1
 * type, and the stage tick. Framework and conventions: mm6_enemies_ai.h (MM1 section);
 * template: the Met in mm6_enemies1_guts.c; shared types (Bunby Heli, Kamadoma, Suzy,
 * Screw Bombers, Big Eye, Mambu, the Blasters, bullets): mm6_enemies1_common.c.
 *
 * Cut-only: $1C Super Cutter launcher (+ its $11 Super Cutter) and $22 Blaster (the
 * shared turret routine). */
#include "mm6_enemies_ai.h"

/* MM1 engine pieces of mm6_enemies1_common.c */
int en1x_contact(const Obj *o);
int en1x_draw(Obj *o, int af);
int en1x_face(Obj *o);

/* $1C Super Cutter launcher (ai_range_shooter 05:$B6CF): invisible (flags $20). With its
 * cooldown (anim_ctrl = timer) at 0 it faces the player; within $50 px (|dx|) it throws a
 * $11 Super Cutter (flags | $14: gravity, shootable) with velocity row $70 and xvel =
 * |dx| / 51 (divide_16), then waits $20 frames. */
static void ai_cutter_launcher(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (!o->timer) {
        int dx = en1x_face(o);
        if (dx >= 0x50) return;
        int s = en_spawn(o->stage, 0x11, px(o->x), px(o->y), o->right);
        if (s >= 0) {
            int yv, xv;
            en1_row_raw(0x70, &yv, &xv);
            en_set_speed(s, (dx << 8) / 0x33, -yv);
        }
        o->timer = 0x20;
    }
    o->timer = (o->timer - 1) & 0xFF;
}

/* $11 Super Cutter (ai_motion_only 05:$B6C3 with the launcher's flags $16 | facing):
 * a gravity arc without tile collision, shootable (MM1 damage), contact 4. phase = MM1
 * anim_frame. */
static void ai_super_cutter(Obj *o)
{
    o->cls = (uint8_t)(0x10 | en1x_contact(o));
    en_take_hits(o);
    if (o->fate) return;
    en1_motion(o, EN1_F_GRAVITY, 0, 0);
    if (o->fate) return;
    o->phase = en1x_draw(o, o->phase);
}

AiFn mm6_ai1_cut(uint8_t mm1)
{
    switch (mm1) {
    case 0x11: return ai_super_cutter;
    case 0x1C: return ai_cutter_launcher;
    case 0x22: return mm6_ai1_common(0x0B);                   /* the shared turret, ctrl $26 at spawn */
    default: return NULL;
    }
}

void mm6_tick1_cut(void) {}
