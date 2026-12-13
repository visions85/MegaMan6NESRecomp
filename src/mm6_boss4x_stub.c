/* [S4] Stand-ins for Mega Man 4's endgame objects that have no AI yet (crossover 55-62).
 *
 * Without an AI mm6_enemies.c leaves a kind out of the lists. These types are placed so the stages can
 * be played start to boss room. The phase-2 workers replace them: a real AI file goes before this
 * lookup in mm6_enemies.c ai4_for (its lookup returns the AI for the type, so this one is not asked).
 * Kinds: mm6_enemies4x.c (the spawn anim, MM4 hp / hitbox / contact / buster; mm6_boss4x_anims adds
 * anims). Bosses and parts (MM4 type ids, MM4_ENDGAME_BOSSES.md):
 *   $87 Mothraya (C1) + $88 / $89        $95 Square Machine (C2) + $96 / $99
 *   $9E / $A2 Cockroach Twin (C3)        $92 Cossack Catcher (C4) + $93
 *   $A6 Metall Daddy (W1) + $67          $AB Tako Trash (W2) + $AC / $AF
 *   $BC / $C0 Wily Machine 4 (W3) + $BB  $C4 Wily Capsule (W4)
 * a boss: its spawn anim in place, takes hits (MM4 hp, class shootable + contact) and explodes; when the
 * stage's boss (the first type of each pair above) dies, mm6_wily4_boss_down() clears the stage
 * (mm6_wily4.c, after 90 frames).
 * Set pieces (H4 / the boss workers): $B3 teleporter pad, $B8 refight intro shell (hidden), $C3 beam
 * sequencer (hidden), $45 collapsing floor (a solid platform here), $28 Drill-Bomb block: drawn (or hidden), inert
 * ([E4] mm6_enemies4x_ai.c now answers $28 first: solid, breaks to Drill Bomb).
 * Castle-only enemies ($13 $43 $5D $78 $B5 $B9 $C7 $CA $CE): a generic stand-in (spawn anim in place, shootable,
 * contact damage) until an AI file's lookup answers first: [E4] mm6_enemies4x_ai.c has all but $5D (H4's mm6_set4.c). */
#include "mm6_enemies_ai.h"
#include "mm6_enemies4x.h"
#include "mm6_crossover.h"
#include "mm6_wily4.h"

static int stage_boss(int t) { return t == 0x87 || t == 0x95 || t == 0x9E || t == 0xA2 || t == 0x92 || t == 0xA6 || t == 0xAB || t == 0xBC || t == 0xC4; }
static int boss_part(int t)
{
    return stage_boss(t) || t == 0x88 || t == 0x89 || t == 0x96 || t == 0x99 || t == 0x93 || t == 0x67 || t == 0xAC || t == 0xAF ||
           t == 0xBB || t == 0xC0;
}
static int set_piece(int t) { return t == 0xB3 || t == 0xB8 || t == 0xC3 || t == 0x45 || t == 0x28; }
static int castle_enemy(int t)
{
    return t == 0x13 || t == 0x43 || t == 0x5D || t == 0x78 || t == 0xB5 || t == 0xB9 || t == 0xC7 || t == 0xCA || t == 0xCE;
}

static void show(Obj *o)
{
    const Mm2Anim *a = o->kd->nanims ? mm6_en4x_anim(o->kd->anim) : NULL;
    if (a) en_anim(o, a->id, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
}
static void stub(Obj *o)
{
    show(o);
    if (en_take_hits(o) == 2 && mm6x_is_mm4x(o->stage) && stage_boss(o->kd->type)) mm6_wily4_boss_down(o->stage);
}
static void inert(Obj *o)
{
    if (o->kd->type == 0xB8 || o->kd->type == 0xC3) o->hidden = 1;
    else show(o);
    o->cls = o->kd->type == 0x45 ? 0x50 : 0;   /* C3's collapsing floors: MM4 flags $92, solid (they do not collapse yet) */
}

AiFn mm6_boss4x_stub(uint8_t t)
{
    return boss_part(t) || castle_enemy(t) ? stub : set_piece(t) ? inert : NULL;
}

/* [W4b] The one strong mm6_boss4x_anims (mm6_enemies4x.h): each boss file that lists extra MM4 anims for
 * a placed castle type defines its own weak-declared lister below and adds one line here (your tag). */
int b4w_wm4_anims(int type, uint8_t *types, uint8_t *subs, int cap) __attribute__((weak));      /* [W4b] Wily Machine 4 */
int b4w_capsule_anims(int type, uint8_t *types, uint8_t *subs, int cap) __attribute__((weak));  /* [W4b] Wily Capsule */
int b4w_metall_anims(int type, uint8_t *types, uint8_t *subs, int cap) __attribute__((weak));   /* [W4a] Metall Daddy */
int b4w_tako_anims(int type, uint8_t *types, uint8_t *subs, int cap) __attribute__((weak));     /* [W4a] Tako Trash */
int b4w_roach_anims(int type, uint8_t *types, uint8_t *subs, int cap) __attribute__((weak));     /* [K4b] Cockroach Twin */
int b4w_catcher_anims(int type, uint8_t *types, uint8_t *subs, int cap) __attribute__((weak));   /* [K4b] Cossack Catcher + scene */
int b4w_k4a_anims(int type, uint8_t *types, uint8_t *subs, int cap) __attribute__((weak));       /* [K4a] Mothraya, Square Machine */
int b4w_h4_anims(int type, uint8_t *types, uint8_t *subs, int cap) __attribute__((weak));        /* [H4] Wily 1's beams (mm6_set4.c) */
int b4w_e4_anims(int type, uint8_t *types, uint8_t *subs, int cap) __attribute__((weak));        /* [E4] castle enemies (mm6_enemies4x_ai.c) */
int mm6_boss4x_anims(int type, uint8_t *types, uint8_t *subs, int cap)
{
    int n = 0;
    if (b4w_wm4_anims) n += b4w_wm4_anims(type, types + n, subs + n, cap - n);           /* [W4b] */
    if (b4w_capsule_anims) n += b4w_capsule_anims(type, types + n, subs + n, cap - n);   /* [W4b] */
    if (b4w_metall_anims) n += b4w_metall_anims(type, types + n, subs + n, cap - n);     /* [W4a] */
    if (b4w_tako_anims) n += b4w_tako_anims(type, types + n, subs + n, cap - n);         /* [W4a] */
    if (b4w_roach_anims) n += b4w_roach_anims(type, types + n, subs + n, cap - n);       /* [K4b] */
    if (b4w_catcher_anims) n += b4w_catcher_anims(type, types + n, subs + n, cap - n);   /* [K4b] */
    if (b4w_k4a_anims) n += b4w_k4a_anims(type, types + n, subs + n, cap - n);           /* [K4a] */
    if (b4w_h4_anims) n += b4w_h4_anims(type, types + n, subs + n, cap - n);             /* [H4] */
    if (b4w_e4_anims) n += b4w_e4_anims(type, types + n, subs + n, cap - n);             /* [E4] */
    return n;
}
