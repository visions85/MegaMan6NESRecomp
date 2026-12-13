/* MM3's Magnet Missile (main_magnet_missile $87DD bank $1C, init_weapon;
 * MM3_WEAPONS.md). A new B press fires; at most 2 out, 2 units per shot.
 * Spawned at x +$0F / -$10, Mega Man's y; flies 4.00 straight (kind 0, anim
 * $97, 16x8). Every frame after its move it scans the enemy slots $15..8 for
 * a live hittable object with |dx| < 8 px; on the first match it turns (once):
 * y speed = 4.00, up when missile y >= enemy y, else down. Vertically it
 * gains 00.20 per frame up to 06.00 (anim $9A up / $9B down, 16x16). No
 * terrain collision. A shot's sprite kind is fixed at spawn, so the turn
 * respawns it as kind 1 (up) / 2 (down) in place. Every hit deletes it (MM3
 * has no piercing): the damage nibble is lowered to 1 near a target that
 * nibble 2 would pierce (MM6 hp 0). */
#include "mm6_weapons_ai.h"
#include "mm6_proto.h"

enum { O_TYPE = 0x03A0, O_XPAGE = 0x046F, O_X = 0x0486, O_Y = 0x04CB, O_HP = 0x03E5, O_CLASS = 0x0583,
       O_HITBOX = 0x059A, O_PHASE = 0x060D };
enum { DMG = 2, SKIP = 0x40 };

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1) >= 2) return 0;
    int x, y, face = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x + (face ? 15 : -16), y, face, 0xE0 | DMG, wpn_hitbox(16, 8), 1, 7);
    if (s < 0) return 0;
    wpn_set_speed(s, face ? 0x400 : -0x400, 0);
    wpn_use(k, 2);
    return 1;
}

/* an object MM6's shot test could hit (not intangible classes 5/7/D) */
static int target(int t)
{
    int c = R(O_CLASS + t);
    return R(O_TYPE + t) && c && (c >> 4) != 5 && (c >> 4) != 7 && (c >> 4) != 0xD && R(O_HITBOX + t) < 0x69;
}
/* MM6's 8FDF lets a shot pierce when nibble > hp + 1: use 1 near such a target */
static uint8_t no_pierce(const Shot *o)
{
    int bx = wpx(o->x), by = wpx(o->y) & 0xFF;
    int bw = mm6_controls_prg(0x3F, 0xF7DC + o->hitbox), bh = mm6_controls_prg(0x3F, 0xF845 + o->hitbox);
    for (int t = 8; t <= 0x15; ++t) {
        if (!target(t) || ((R(O_HP + t) + 1) & 0xFF) >= DMG) continue;
        int h = R(O_HITBOX + t), tx = R(O_XPAGE + t) << 8 | R(O_X + t), ty = R(O_Y + t);
        int w = mm6_controls_prg(0x3F, 0xF7DC + h) + bw + 2, v = mm6_controls_prg(0x3F, 0xF845 + h) + bh + 2;
        if (bx - tx < w && tx - bx < w && by - ty < v && ty - by < v) return 0xE1;
    }
    return 0xE0 | DMG;
}

static void shot(Shot *o)
{
    o->anim = 0;
    if (o->phase & SKIP) { o->phase &= ~SKIP; o->shot = no_pierce(o); return; }   /* respawned later this frame */
    if (o->kind == 0) {                                        /* horizontal */
        o->x += o->vx;
        int mx = wpx(o->x), my = wpx(o->y) & 0xFF;
        for (int t = 0x15; t >= (wpn_foe() ? 0 : 8); --t) {   /* [B1b] a foe's turns on Mega Man ("slot 0") */
            if (wpn_foe() ? t != 0 || !wpn_hittable(0) : !target(t)) continue;
            int dx = mx - (R(O_XPAGE + t) << 8 | R(O_X + t));
            if (dx <= -8 || dx >= 8) continue;
            int up = my >= R(O_Y + t), sp = o->vx < 0 ? -o->vx : o->vx;
            int s = wpn_spawn(o->k, up ? 1 : 2, mx, my, o->right, 0xE0 | DMG, wpn_hitbox(16, 16), 1, 7);
            if (s < 0) break;                                  /* no slot: keep flying, try again */
            wpn_set_speed(s, 0, up ? -sp : sp);
            W(O_PHASE + s, s < o->slot ? SKIP : 0);            /* the loop ($17 down) reaches it this frame */
            o->fate = 2;
            return;
        }
    } else {                                                   /* vertical: +00.20 up to 06.00 */
        int sp = o->vy < 0 ? -o->vy : o->vy;
        if ((sp >> 8) != 6) sp += 0x20;
        o->vy = o->kind == 1 ? -sp : sp;
        o->y += o->vy;
    }
    o->shot = no_pierce(o);
}
static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn3_magnet(void) { return &k_def; }
