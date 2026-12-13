/* MM3's Spark Shock (init_weapon, main_spark_shock $8A79 bank $1C;
 * check_weapon_hit's $58 case and process_sprites' freeze loop; MM3_WEAPONS.md).
 * - New B press, at most 2 out (MM3's slots 1-2; a shock counts), 1 unit per
 *   shot. Spawned at x +$0F / -$10 and Mega Man's y, flies 4.00 straight;
 *   anim $9C (kind 0) loops.
 * - Each frame, after moving, the spark looks for the first target MM6's
 *   shot test would meet (slots $15..8, MM6 hitboxes). An MM3 enemy whose
 *   Spark table value is $58 is frozen: a shock (kind 1, anim $9D, 24x24)
 *   appears at the enemy's position with Shot.aux = its slot (the framework
 *   then skips the enemy's AI and hits), and the spark is deleted (it does
 *   not hit that frame). An enemy that is already frozen lets sparks pass
 *   through, as in MM3 (frozen enemies skip check_weapon_hit). Anything else
 *   is left to MM6's shot code: table damage on MM3 enemies (0 = tink),
 *   nibble 1 on MM6 / MM2 enemies.
 * - The shock cannot hit and counts 256 frames (MM3's ent_timer from 0),
 *   then is deleted and the enemy thaws; it also goes when the enemy's slot
 *   empties or changes type (Shot.phase = the enemy's MM6 type). */
#include "mm6_weapons_ai.h"
#include "mm6_proto.h"

int mm6_weapons_freezes(int slot);
int mm6_boss3w_spark_freezes(int slot);   /* [W3a] mm6_boss3w.h: endgame children ($58 by routine) */

enum { O_TYPE = 0x03A0, O_XPAGE = 0x046F, O_X = 0x0486, O_Y = 0x04CB, O_CLASS = 0x0583, O_HITBOX = 0x059A,
       O_PHASE = 0x060D, S_AUX = 0x03E6 };          /* S_AUX: Shot.aux, as mm6_weapons.c */
enum { SPARK_SHOT = 0xE1 };

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1) >= 2) return 0;
    int x, y, face = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x + (face ? 15 : -16), y, face, SPARK_SHOT, wpn_hitbox(8, 8), 1, 7);
    if (s < 0) return 0;
    wpn_set_speed(s, face ? 0x400 : -0x400, 0);
    wpn_use(k, 1);
    return 1;
}

static int hb_w(int h) { return mm6_controls_prg(0x3F, 0xF7DC + h); }
static int hb_h(int h) { return mm6_controls_prg(0x3F, 0xF845 + h); }

/* the first object in slots $15..8 that MM6's 8FDF would test against the spark, or -1 */
static int target(const Shot *o)
{
    int x = wpx(o->x), y = wpx(o->y) & 0xFF, bw = hb_w(o->hitbox), bh = hb_h(o->hitbox);
    if (wpn_foe()) return -1;                      /* [B1b] a foe's spark hurts by its shot byte, freezes nothing */
    for (int t = 0x15; t >= 8; --t) {
        int c = R(O_CLASS + t) >> 4, h = R(O_HITBOX + t);
        if (!R(O_TYPE + t) || c == 5 || c == 7 || c == 0xD || (!c && !R(O_CLASS + t)) || h >= 0x69) continue;
        int dx = (R(O_XPAGE + t) << 8 | R(O_X + t)) - x, dy = R(O_Y + t) - y;
        if (dx > bw + hb_w(h) || -dx > bw + hb_w(h) || dy > bh + hb_h(h) || -dy > bh + hb_h(h)) continue;
        return t;
    }
    return -1;
}

static void spark(Shot *o)
{
    o->x += o->vx;
    o->loop = 1;
    int t = target(o);
    if (t < 0) return;
    if (mm6_weapons_freezes(t)) { o->nohit = 1; return; }      /* frozen: no hits, the spark passes */
    int m = mm6_enemies_mm3_type(t);
    if ((m < 0 || wpn3_damage(o->k, m) != 0x58) && !mm6_boss3w_spark_freezes(t)) return;   /* MM6's 8FDF: damage or tink */
    o->nohit = 1;
    int ex = R(O_XPAGE + t) << 8 | R(O_X + t), s = wpn_spawn(o->k, 1, ex, R(O_Y + t), o->right, 0, wpn_hitbox(24, 24), 1, 7);
    if (s < 0) return;                                          /* no slot: fly on (cannot happen: 2 max) */
    W(S_AUX + s - 1, t);                                        /* Shot.aux: the frozen slot, from now on */
    W(O_PHASE + s, R(O_TYPE + t));
    o->fate = 2;
}

static void shock(Shot *o)
{
    o->shot = 0; o->nohit = 1; o->loop = 1;
    if (o->aux < 8 || o->aux > 0x15 || R(O_TYPE + o->aux) != (o->phase & 0xFF)) { o->fate = 2; return; }
    o->timer = (o->timer + 1) & 0xFF;
    if (!o->timer) o->fate = 2;                                 /* 256 frames */
}

static void shot(Shot *o)
{
    if (o->kind == 0) spark(o); else shock(o);
}

static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn3_spark(void) { return &k_def; }
