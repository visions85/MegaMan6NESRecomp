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
#include <stdio.h>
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
/* hits5(o, t, &hp): en_take_hits for an MM5 object whose MM5 type t is not its kind's (a
 *   child spawned as its parent's kind; 1C:809D with t's own tables, never the parent's
 *   row): hp in *hp (the object's own or its parent's); 0 none, 1 hurt, 2 killed, 3 deleted
 *   outright (1C:80B5: Water Wave / Star Crash with bit 7 in t's table, before the shield and
 *   stun checks, at any hp). The buster: t's bank 0 $A800 entry nonzero = 1, a full charge 3.
 * hits_self(o, t): hits5 on the object's own hp (o->hp: the AI sets the child's MM5 hp when
 *   it starts): 3 -> fate 2, 2 -> fate 1 (MM6 explosion + drop) or Gravity Hold's fall up, as
 *   en_take_hits. */
static inline int hits5_(Obj *o, int type, int *hp);
static inline int hits5(Obj *o, int type, int *hp)
{
    uint8_t v = R(O_INBOX + o->slot);
    int before = *hp, r = hits5_(o, type, hp);
    if (v && v != 0x20 && v != 0x30 && v != 0x40 && en_trace())   /* MM6_ENEMY_TRACE: each weapon hit */
        fprintf(stderr, "[enemies] hit5 %s ($%02X) as $%02X shot $%02X hp %d -> %d%s\n", o->kd->name, o->kd->type, type, v,
                before, *hp, r == 3 ? " deleted" : r == 2 ? " killed" : r ? "" : " no effect");
    return r;
}
static inline int hits5_(Obj *o, int type, int *hp)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return 0;
    if ((v >> 4) == 0xE && wash5(type)) return 3;
    if ((R(O_CLASS + o->slot) >> 4) == 6 || R(O_CLASS + o->slot) == CLS_DEFLECT) return 0;
    if (R(O_FLAGS + o->slot) & EN5_STUN) return 0;
    const uint8_t *m = en_mm5();
    int w = v >> 4, dmg = w == 1 ? ((v & 0x0F) >= 3 ? 3 : 1) : (v & 0x0F), d5;
    if (v == 0x14) dmg = 2;
    else if (w == 0xE && (d5 = mm6_weapons_mm5_damage(type, v)) >= 0) dmg = d5 & 0x7F;
    if (w == 1 && m && !m[0x800 + type]) dmg = 0;          /* bank 0 $A800: buster table */
    if (!dmg) return 0;
    o->flash = 1; SOUND(0x35);
    W(O_FLAGS + o->slot, R(O_FLAGS + o->slot) | EN5_STUN);
    *hp -= dmg;
    if (*hp <= 0) { *hp = 0; return 2; }
    return 1;
}
static inline int hits_self(Obj *o, int type)
{
    int r = hits5(o, type, &o->hp);
    if (r == 3) o->fate = 2;
    if (r == 2) {
        if (o->slot != 8 && mm6_weapons_mm5_gravity_kill(o->slot)) { o->phase = EN5_FALL_UP; o->timer = 0; o->vx = o->vy = 0; o->cls = 0; }
        else o->fate = 1;
    }
    return r;
}
#endif
