/* MM5's shot rules (1C:809D / 1C:80B5) for an MM5 object whose MM5 type t is not its kind's
 * (a child spawned as its parent's kind, a boss projectile), shared by the MM5 AI files
 * (mm6_enemies5_*.c, mm6_boss5_*.c). For kinds en_take_hits applies them itself
 * (tools/crossover/enemies/MM6_OBJECT_NOTES.md section 11). The entries are read from MM5's
 * tables at run time (mm6_weapons_mm5_damage: bank w $A800 + t; the buster's: bank 0).
 *
 * wash5(t): Water Wave (MM5 weapon 1) or Star Crash (9) is selected and t's entry has bit 7.
 * wiped5(o, t): last frame's hit (the inbox, cleared) was such a shot: 1C:80BF deletes the
 *   object outright, before its shield / stun / hp checks and at any hp; the AI returns with
 *   fate 2 (no explosion, no drop).
 * class5(o, t, contact): the class of a state whose shape has bit 6 clear (not shootable):
 *   wash5 -> class 1 so the shot reaches it (MM6's wpn_hit writes no inbox for the shield
 *   classes; hp 0, so MM6's 9067 lets the wave go on, as MM5's does); else the selected
 *   weapon's entry e (MM5 weapons; MM6's and other games' weapons: the buster's) & $7F = 0 ->
 *   the shot passes (class $D), nonzero -> it tinks (class 6). contact 0 (shape 0): class 0.
 *   Uses o->hp: such a state keeps none of its own state in hp.
 * A shootable state (shape bit 6 set) takes class 1 | contact and its AI's hit code, which
 *   checks wash5 before anything else. */
#ifndef MM6_ENEMIES5_SHOTS_H
#define MM6_ENEMIES5_SHOTS_H
#include "mm6_enemies_ai.h"
#include "mm6_weapons.h"

static inline int wash5(int t)
{
    int id = mm6_weapons_mm5_index();
    if (id != 1 && id != 9) return 0;
    int d = mm6_weapons_mm5_damage(t, 0xE2);
    return d >= 0 && (d & 0x80);
}
static inline int wiped5(Obj *o, int t)
{
    uint8_t in = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    return (in >> 4) == 0xE && wash5(t);
}
static inline void class5(Obj *o, int t, int contact)
{
    if (!contact) { o->cls = 0; return; }
    if (wash5(t)) { o->cls = (uint8_t)(0x10 | contact); o->hp = 0; return; }
    const uint8_t *m = en_mm5();
    int e = mm6_weapons_mm5_index() >= 0 ? mm6_weapons_mm5_damage(t, 0xE2) : m ? m[0x800 + t] : 1;
    o->cls = (uint8_t)(((e & 0x7F) ? 0x60 : 0xD0) | contact);
}
#endif
