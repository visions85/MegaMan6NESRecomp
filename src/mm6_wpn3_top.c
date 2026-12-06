/* MM3's Top Spin (init_top_spin $D29F, check_weapon_hit_top_spin_contact
 * bank $1C, player_top_spin $D991; MM3_WEAPONS.md). No shot objects: it all
 * runs in fire(), which the framework calls every frame while it is selected.
 * - A new B press while airborne (MM6 player state $94 = 7), with energy and
 *   not already spinning, starts the spin. No cost to start; MM6 sound $23.
 * - Spinning: every frame, Mega Man's MM6 hitbox against each object in
 *   slots 8-$15 (MM6 box test, as its contact damage). Skipped: intangible /
 *   item classes, and the ones that would bounce a shot (classes 2/6/8, a
 *   class-3 shield facing him): MM3's "always tinks" bit, where nothing
 *   happens; also hp $7F+ and objects that left the spin's inbox byte unread
 *   (bullets: MM3 lets the spin pass through them). On contact: energy -= the target's Mega Buster table value (MM3
 *   enemies; 1 otherwise), charged on every contact frame; the target's inbox
 *   $056C gets $E0|2 (MM3 enemies and bosses: MM3's Top table, by the
 *   framework; MM6 / MM2 enemies: 2), except on the frame after it was hit
 *   (MM3's one-frame hit ack; bosses keep their own); and the 8-frame recoil
 *   starts (again): Mega Man moves backward at 01.30 px/f, wall-checked, his
 *   d-pad ignored, while MM6's airborne code keeps the vertical motion.
 * - A hit that kills: MM3 kills before the enemy's contact check, so he is
 *   not hurt by it. MM6 checks contact after the player code (38:8E95: $A2
 *   dec, then 8EB9), before the enemy reads its inbox: $A2 (invincibility)
 *   = 2 for that one check when it was 0.
 * - The spin ends when the recoil runs out (MM3: state 0, then airborne with
 *   anim $07), on landing or any other player state, when hurt, or when
 *   fire() was not called on the previous frame (menu, scenes).
 * - Look: MM3's 24 spin tiles don't fit $71-$7F, so it uses MM6's own jump
 *   frame, mirrored every 3 frames (MM3's anim $A3: 4 frames of 3), which
 *   reads as a spin. His real facing is kept in W_TIMER and put back at the
 *   end; left / right held while spinning (not in the recoil) turns it.
 * RAM: W_MISC [0] spinning, [1] recoil timer, [2] last $F3 (frame counter),
 * [3] spin frame counter, [4-6] recoil x (page, px, sub); W_CHARGE = slot hit
 * last frame | $80; W_TIMER = real facing ($40 = right). */
#include "mm6_weapons_ai.h"
#include "mm6_proto.h"

enum { O_TYPE = 0x03A0, O_FLAGS = 0x03B7, O_XPAGE = 0x046F, O_X = 0x0486, O_XSUB = 0x049D, O_Y = 0x04CB,
       O_HP = 0x03E5, O_INBOX = 0x056C, O_CLASS = 0x0583, O_HITBOX = 0x059A };
enum { M_ON = W_MISC, M_RECOIL = W_MISC + 1, M_FRAME = W_MISC + 2, M_CNT = W_MISC + 3, M_XP = W_MISC + 4,
       M_X = W_MISC + 5, M_XS = W_MISC + 6 };
enum { TOP_DMG = 2, RECOIL = 8, RECOIL_SPEED = 0x130 };

static int hb_w(int h) { return mm6_controls_prg(0x3F, 0xF7DC + h); }
static int hb_h(int h) { return mm6_controls_prg(0x3F, 0xF845 + h); }

static void stop(void)
{
    if (R(M_ON)) W(O_FLAGS, (R(O_FLAGS) & ~0x40) | (R(W_TIMER) & 0x40));
    W(M_ON, 0); W(M_RECOIL, 0); W(W_CHARGE, 0);
}

static void store_x(void) { W(M_XP, R(O_XPAGE)); W(M_X, R(O_X)); W(M_XS, R(O_XSUB)); }

/* contact with the objects in slots 8-$15; returns 1 if any */
static int contact(int k)
{
    int px, py, ph = R(O_HITBOX);
    wpn_player_pos(&px, &py);
    if (ph >= 0x69) return 0;
    int last = R(W_CHARGE), ack = 0, hit = 0;
    for (int t = 8; t <= 0x15; ++t) {
        int cb = R(O_CLASS + t), c = cb >> 4, h = R(O_HITBOX + t);
        /* not touched, as MM3's unhittable objects: hp $7F+ (indestructible, deleted), and anything
         * still holding the spin's byte from an earlier frame (it never reads its inbox: bullets) */
        if (!R(O_TYPE + t) || !cb || h >= 0x69 || R(O_HP + t) >= 0x7F || R(O_INBOX + t) == (0xE0 | TOP_DMG)) continue;
        if (c == 2 || c == 5 || c == 6 || c == 7 || c == 8 || c == 0xA || c == 0xD) continue;   /* tink / intangible */
        int tx = R(O_XPAGE + t) << 8 | R(O_X + t), dx = tx - px, dy = R(O_Y + t) - py;
        int w = hb_w(ph) + hb_w(h), v = hb_h(ph) + hb_h(h);
        if (dx > w || -dx > w || dy > v || -dy > v) continue;
        if (c == 3 && ((R(O_FLAGS + t) & 0x40) != 0) == (px > tx)) continue;   /* shield toward him: tink */
        int m = mm6_enemies_mm3_type(t), cost = m >= 0 ? wpn3_damage(17, m) : 1;
        if (cost > 0) wpn_use(k, cost);
        hit = 1;
        if (last == (t | 0x80)) continue;                       /* MM3's hit ack: no damage this frame */
        if (!R(O_INBOX + t)) {
            W(O_INBOX + t, 0xE0 | TOP_DMG);
            /* MM3 kills it before its contact check: no hurt from it this frame */
            int hp = R(O_HP + t), dmg = m >= 0 ? wpn3_damage(k, m) : TOP_DMG;
            if (dmg > 0 && (m >= 0 ? dmg >= hp : dmg > hp) && !R(0xA2)) W(0xA2, 2);   /* 8E95: dec, then the check */
        }
        if (!ack) ack = t | 0x80;
    }
    W(W_CHARGE, ack);
    return hit;
}

static void recoil(void)
{
    int right = (R(W_TIMER) & 0x40) != 0;
    int32_t x = (int32_t)(R(M_XP) << 16 | R(M_X) << 8 | R(M_XS));
    int32_t nx = x + (right ? -RECOIL_SPEED : RECOIL_SPEED);
    int py = R(O_Y), ex = (int)(nx >> 8) + (right ? -8 : 8);
    if (wpn_solid(ex, py - 6) || wpn_solid(ex, py + 6)) nx = x;  /* wall: stay */
    W(O_XPAGE, nx >> 16); W(O_X, nx >> 8); W(O_XSUB, nx);
    W(M_XP, nx >> 16); W(M_X, nx >> 8); W(M_XS, nx);
    W(M_RECOIL, R(M_RECOIL) - 1);
}

static int fire(int k)
{
    int f = R(0xF3), gap = (f - R(M_FRAME)) & 0xFF;
    W(M_FRAME, f);
    int air = R(0x94) == 7 && !mm6_controls_hurt();
    if (R(M_ON) && (!air || gap > 2)) stop();
    if (!R(M_ON)) {
        if (!air || !(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0) return 0;
        W(M_ON, 1); W(M_RECOIL, 0); W(M_CNT, 0); W(W_CHARGE, 0);
        W(W_TIMER, R(O_FLAGS) & 0x40);
        SOUND(0x23);
    }
    int pad = wpn_buttons_held();
    if (!R(M_RECOIL) && (pad & 0x03)) W(W_TIMER, pad & 0x01 ? 0x40 : 0);
    if (contact(k)) { if (!R(M_RECOIL)) store_x(); W(M_RECOIL, RECOIL); }
    if (R(M_RECOIL)) { recoil(); if (!R(M_RECOIL)) { stop(); return 0; } }
    int n = R(M_CNT);
    W(M_CNT, n + 1 >= 12 ? 0 : n + 1);
    W(O_FLAGS, (R(O_FLAGS) & ~0x40) | ((R(W_TIMER) ^ (n / 3 & 1 ? 0x40 : 0)) & 0x40));
    return 0;
}

static const WpnDef k_def = {fire, NULL, 1};
const WpnDef *mm6_wpn3_top(void) { return &k_def; }
