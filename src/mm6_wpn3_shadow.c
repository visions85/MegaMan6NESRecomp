/* MM3's Shadow Blade (init_shadow_blade $D2D3, main_shadow_blade $8A98 bank
 * $1C; MM3_WEAPONS.md). A new B press throws it when none is out; 1 unit per
 * 2 throws. It spawns at Mega Man's x, y exactly. Direction = the pad's Up /
 * Left / Right held at the throw (no Down; nothing held = facing), 04.00 on
 * each moving axis (diagonals 4/4). 20 frames out, then both axes reverse
 * for 20 frames back, then it is deleted. No terrain collision. Anim $9E
 * (16x16, 2 frames looped). Every hit deletes it (MM3 has no piercing): the
 * nibble is lowered to 1 near a target that nibble 2 would pierce.
 * Shot.phase = direction bits (1 right, 2 left, 4 down, 8 up) | $10 coming
 * back; Shot.timer = MM3's timer. MM6's shooting pose is used for MM3's
 * throwing pose. */
#include "mm6_weapons_ai.h"
#include "mm6_proto.h"

enum { O_TYPE = 0x03A0, O_XPAGE = 0x046F, O_X = 0x0486, O_Y = 0x04CB, O_HP = 0x03E5, O_CLASS = 0x0583,
       O_HITBOX = 0x059A, O_PHASE = 0x060D, O_TIMER = 0x0624 };
enum { DMG = 2, RIGHT = 1, LEFT = 2, DOWN = 4, UP = 8, BACK = 0x10 };

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1) > 0) return 0;
    int x, y, face = wpn_player_right();
    wpn_player_pos(&x, &y);
    int pad = wpn_buttons_held(), dir = (pad & 0x08 ? UP : 0) | (pad & 0x02 ? LEFT : 0) | (pad & 0x01 ? RIGHT : 0);
    if (!dir) dir = face ? RIGHT : LEFT;
    int s = wpn_spawn(k, 0, x, y, face, 0xE0 | DMG, wpn_hitbox(16, 16), 1, 7);
    if (s < 0) return 0;
    wpn_set_speed(s, 0x400, 0x400);
    W(O_PHASE + s, dir);
    W(O_TIMER + s, 0x14);
    wpn_use_every(k, 2);
    return 1;
}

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
    int dir = o->phase & 0x0F;
    o->loop = 1;
    if (dir & RIGHT) o->x += o->vx; else if (dir & LEFT) o->x -= o->vx;
    if (dir & DOWN) o->y += o->vy; else if (dir & UP) o->y -= o->vy;
    if (--o->timer <= 0) {
        if (o->phase & BACK) { o->fate = 2; return; }
        o->timer = 0x14;
        if (dir & (UP | DOWN)) dir ^= UP | DOWN;
        if (dir & (LEFT | RIGHT)) dir ^= LEFT | RIGHT;
        o->phase = BACK | dir;
    }
    o->shot = no_pierce(o);
}
static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn3_shadow(void) { return &k_def; }
