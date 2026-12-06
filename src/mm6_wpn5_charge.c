/* MM5's Charge Kick (weapon 38; mm5_weapons.json id 8; the slide 1B:$80F0).
 * No shot: with Charge Kick selected and energy left, each of MM6's slides
 * (player state $94 = 3) is a kick (cost 1 when it starts, sound): Mega Man
 * shows MM5's kick pose (sub $B0, 3 frames of 3, Mega Man's own tiles; one
 * tile set per frame, drawn over MM6's hidden Mega Man) and every target he
 * touches during it takes one hit (shot byte $E2: MM5 objects take MM5's
 * Charge table, others 2). MM6's slide keeps its own length and speed (MM5:
 * 26 frames at 02.80). B does nothing (MM5's handler is an RTS).
 * Known difference: MM5 also makes an MM5 enemy with table bit 7 clear
 * harmless to touch during the kick; here contact damage stays MM6's.
 * State: W_TIMER = 0 not sliding, 1 kicking, 2 sliding without a kick;
 * W_CHARGE = kick frames; W_MISC/+1 = targets hit. */
#include "mm6_weapons_ai.h"

#define K 38
#define DY 1                                      /* MM5's kick frames sit 1 px higher than MM6's feet */

static int fire(int k) { (void)k; return 0; }

static int kicking(void) { return wpn_sel_k() == K && R(W_TIMER) == 1 && R(0x94) == 3; }

static void draw(void)
{
    int slide = R(0x94) == 3 && R(0x03A0) && !(R(0x03B7) & 2);
    if (!slide) { W(W_TIMER, 0); return; }
    if (!R(W_TIMER)) {
        if (wpn_energy(K) >= 0) {
            wpn_use(K, 1);
            W(W_TIMER, 1); W(W_CHARGE, 0);
            wpn_mask_clear(W_MISC);
            SOUND(0x23);
        } else W(W_TIMER, 2);
    }
    if (R(W_TIMER) != 1) return;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    Shot o = {0};
    o.x = (int32_t)x << 8; o.y = (int32_t)y << 8; o.hitbox = wpn_hitbox(24, 16);
    wpn_hit_once(&o, 0xE2, W_MISC);
    int n = R(W_CHARGE);
    W(W_CHARGE, n + 1);
    W(0x03B7, R(0x03B7) | 1);                     /* MM6's Mega Man hidden this frame (38:8E95 clears it) */
    wpn_draw_frame(K, 0, (n / 3) % 3, x, y + DY, right);
}

static int tileset(void) { return kicking() ? (R(W_CHARGE) / 3) % 3 : 0; }

static void shot(Shot *o) { o->fate = 2; }
static const WpnDef k_def = {fire, shot, 1, 0, draw, tileset};
const WpnDef *mm6_wpn5_charge(void) { return &k_def; }
