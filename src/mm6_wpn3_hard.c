/* MM3's Hard Knuckle (init_hard_knuckle $D24D, main_hard_knuckle $8947 bank
 * $1C, player state $0B; MM3_WEAPONS.md). A new B press fires one fist (MM3
 * slot 1 only) for 2 units, spawned at x +$0F / -$10, Mega Man's y.
 * - Mega Man is held for 16 frames (MM3 state $0B: no gravity, no movement,
 *   he hangs in mid-air). Every frame, before MM6's physics, his position
 *   and facing are put back and his x ($EB/$ED) and y speeds zeroed (from
 *   fire() and the fist's AI; the fist counts the frames, or fire() once it
 *   is gone). His y speed comes back on the last frame, so a jump goes on as
 *   in MM3. The pose is MM6's own shooting pose (16 frames, like MM3's punch
 *   pose, whose frames are MM3 player sprites).
 * - Fist: launch anim $AC ($AE from a ladder) for 8 frames (MM3 waits for the
 *   anim tick, which init starts at 1, to wrap at 9), the opening $71 for 12
 *   frames (MM3 switches at its frame 4, 3 frames each), then the flying fist
 *   $AF: x speed 0 + 00.20 per frame up to 03.00, y wobble -1/+1 on
 *   alternate frames, and while Up / Down is held it moves 00.80 that way.
 *   No terrain collision; MM6 deletes it off screen.
 * - Shot byte $E2 (MM3 enemies take MM3's Hard table; MM6/MM2 enemies 2,
 *   which never pierces a 1-hp target, as MM3 never pierces).
 * State: Shot.phase (0 launch, 1 opening, 2 flying), Shot.timer (frames in
 * the phase), Shot.vx (fly speed). W_TIMER = hold frames left, W_MISC = the
 * held player (x page, x, y, y sub, y speed $05B1/$05C8, checksum), W_CHARGE =
 * facing. */
#include "mm6_weapons_ai.h"
#include "mm6_proto.h"

enum { LAUNCH = 0, OPEN = 1, FLY = 2 };
enum { K_LAUNCH = 0, K_LADDER = 1, K_OPEN = 2, K_FIST = 3 };
enum { P_FLAGS = 0x03B7, P_XPAGE = 0x046F, P_X = 0x0486, P_Y = 0x04CB, P_YSUB = 0x04E2,
       P_VYSUB = 0x05B1, P_VY = 0x05C8 };  /* slot 0 keeps its y speed (+ = down) in $05B1/$05C8 */
static const uint16_t k_held[6] = {P_XPAGE, P_X, P_Y, P_YSUB, P_VYSUB, P_VY};
#define S_KIND 0x05B2                 /* framework: per-slot sprite kind + 1 at $05B1 + slot (mm6_weapons.c) */

/* a shot's sprite kind from the next frame on (the framework fixes it at spawn) */
static void set_kind(Shot *o, int kind)
{
    W(S_KIND + o->slot - 1, k_wpn[o->k - 1].kind + kind + 1);
    o->kind = kind;
    o->anim = -1; o->loop = 0;                    /* this frame keeps the old frameset */
}

/* put Mega Man back where he was fired from (before MM6's physics, which run
 * after both hooks): position, no speed; the y speed comes back at the end */
static int check(void)
{
    int c = 0x5A ^ R(W_CHARGE);
    for (int i = 0; i < 6; ++i) c = (c * 3 + R(W_MISC + i)) & 0xFF;
    return c;
}
static void hold(int tick)
{
    int n = R(W_TIMER);
    if (!n || wpn_foe()) return;                  /* [B1b] a foe's fist never holds Mega Man */
    /* W_TIMER is shared with the other weapons: only a hold this file set up
     * (16 frames at most, checksum), on a live, unhurt player near where it
     * started (MM6's knockback takes over, as MM3's damage state does) */
    int dx = R(P_X) - R(W_MISC + 1), dy = R(P_Y) - R(W_MISC + 2);
    if (n > 16 || R(W_MISC + 6) != check() || R(P_XPAGE) != R(W_MISC) || dx < -16 || dx > 16 || dy < -16 || dy > 16 ||
        !R(0x03A0) || R(0x03E5) == 0 || (R(0x03E5) & 0x80) || mm6_controls_hurt()) { W(W_TIMER, 0); return; }
    for (int i = 0; i < 4; ++i) W(k_held[i], R(W_MISC + i));
    W(P_FLAGS, (R(P_FLAGS) & ~0x40) | (R(W_CHARGE) & 0x40));
    W(0xEB, 0); W(0xED, 0);                       /* x speed: 8B0F sets it, then calls 856A, then moves */
    if (tick && n == 1) { W(P_VYSUB, R(W_MISC + 4)); W(P_VY, R(W_MISC + 5)); }
    else { W(P_VYSUB, 0); W(P_VY, 0); }
    if (tick) W(W_TIMER, n - 1);
}

static int fire(int k)
{
    hold(wpn_count(k, -1) == 0);                 /* the fist ticks it while it lives */
    if (!(wpn_buttons_new() & 0x40)) return 0;
    if (wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1) > 0) return 0;
    int x, y, face = wpn_player_right();
    wpn_player_pos(&x, &y);
    int ladder = !wpn_foe() && R(0x94) == 3;      /* [B1b] */
    int s = wpn_spawn(k, ladder ? K_LADDER : K_LAUNCH, x + (face ? 15 : -16), y, face, 0xE2, wpn_hitbox(8, 8), 1, 7);
    if (s < 0) return 0;
    wpn_use(k, 2);
    for (int i = 0; i < 6; ++i) W(W_MISC + i, R(k_held[i]));
    W(W_CHARGE, R(P_FLAGS) & 0x40);
    W(W_MISC + 6, check());
    W(W_TIMER, 16);
    hold(0);
    return 1;
}

static void shot(Shot *o)
{
    hold(1);
    switch (o->phase) {
    case LAUNCH:
        o->anim = 0;
        if (++o->timer >= 8) { o->phase = OPEN; o->timer = 0; set_kind(o, K_OPEN); }
        return;
    case OPEN:
        o->anim = o->timer / 3;
        if (++o->timer >= 12) {
            o->phase = FLY; o->timer = 0; o->vx = 0;
            set_kind(o, K_FIST);
            o->hitbox = wpn_hitbox(16, 16);
            break;                                /* MM3 moves in the frame it switches */
        }
        return;
    default:
        o->anim = 0;
        break;
    }
    if (o->vx < 0x300) o->vx += 0x20;
    o->x += o->right ? o->vx : -o->vx;
    o->y += (o->timer++ & 1) ? 0x100 : -0x100;    /* MM3's frame-parity wobble */
    int pad = wpn_buttons_held();
    if (pad & 0x08) o->y -= 0x80;
    else if (pad & 0x04) o->y += 0x80;
    if (o->y < 0 || o->y >= (240 << 8)) o->fate = 2;
}

static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn3_hard(void) { return &k_def; }
