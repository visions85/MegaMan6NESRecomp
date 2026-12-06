/* MM3's Gemini Laser (init_gemini_laser $D212, main_gemini_laser $8888 bank
 * $1C; MM3_WEAPONS.md). A new B press fires when no laser is out; 2 units.
 * Three segments (8x8) spawn at x +$0F / -$10 rounded down to 4, Mega Man's
 * y, all with the 180-frame timer; segment i starts moving when the timer
 * drops below $B4 / $B2 / $B0 (0, 2, 4 frames late). While the timer runs:
 * - horizontal move at 04.00 with wall probes (x +-4, y -3 / +3); a wall
 *   snaps it back, sets both speeds to 03.00, reverses x and (first time)
 *   adds the up direction, with no vertical move that frame;
 * - else the vertical move with floor/ceiling probes (y +-4, x -3 / +3),
 *   which snap it back and reverse y.
 * When the timer is 0 it flies on with no terrain collision until it leaves.
 * Anims: $9F horizontal (kind 0), $A0 diagonal down (1), $A1 up (2). A
 * shot's kind is fixed at spawn, so a change of vertical direction respawns
 * the segment in place.
 * A hit deletes all three (MM3): MM6 deletes the segment that hit; the
 * others see their sibling's slot gone while they are well on screen (a
 * sibling that left the screen is just forgotten) and delete themselves.
 * Segment slots in W_MISC+0..2, W_MISC+3 = 1 once one hit; per segment phase = direction bits (1 right,
 * 2 left, 4 down, 8 up) | index << 4 | $40 skip this frame (respawned in a
 * lower slot, which MM6's object loop ($17 down to 0) reaches later); timer = MM3's timer. */
#include "mm6_weapons_ai.h"
#include "mm6_proto.h"

enum { O_TYPE = 0x03A0, O_XPAGE = 0x046F, O_X = 0x0486, O_Y = 0x04CB, O_HP = 0x03E5, O_CLASS = 0x0583,
       O_HITBOX = 0x059A, O_PHASE = 0x060D, O_TIMER = 0x0624 };
enum { DMG = 2, SKIP = 0x40, RIGHT = 1, LEFT = 2, DOWN = 4, UP = 8 };
#define CAM_X ((int)R(0x57) << 8 | R(0x56))

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1) > 0) return 0;
    int x, y, face = wpn_player_right(), s[3];
    wpn_player_pos(&x, &y);
    x = (x + (face ? 15 : -16)) & ~3;
    for (int i = 0; i < 3; ++i) {
        s[i] = wpn_spawn(k, 0, x, y, face, 0xE0 | DMG, wpn_hitbox(8, 8), 1, 7);
        if (s[i] < 0) {                                        /* not 3 free slots: take them back */
            for (int j = 0; j < i; ++j) { W(O_TYPE + s[j], 0); W(0x03FC + s[j], 0xFF); }
            return 0;
        }
        wpn_set_speed(s[i], 0x400, 0);
        W(O_PHASE + s[i], (face ? RIGHT : LEFT) | i << 4);
        W(O_TIMER + s[i], 0xB4);
        W(W_MISC + i, s[i]);
    }
    W(W_MISC + 3, 0);
    wpn_use(k, 2);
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

/* a sibling's slot was emptied by MM6 (hit or off screen) */
static int sibling_gone(int me)
{
    int gone = 0;
    for (int j = 0; j < 3; ++j) {
        int s = R(W_MISC + j);
        if (j == me || !s) continue;
        int dup = 0;
        for (int i = 0; i < 3; ++i) if (i != j && R(W_MISC + i) == s) dup = 1;
        if (R(O_TYPE + s) && R(O_CLASS + s) && !dup) continue;
        /* gone, deflected (MM6 owns it: shot byte cleared) or its slot reused */
        if (R(O_TYPE + s) && !R(O_CLASS + s) && !dup) { W(W_MISC + j, 0); continue; }   /* tink: not a hit */
        W(W_MISC + j, 0);
        gone = 1;
    }
    return gone;
}

static int probe(int x, int y, int dx0, int dy0, int dx1, int dy1)
{
    return wpn_solid(x + dx0, y + dy0) || wpn_solid(x + dx1, y + dy1);
}

static void shot(Shot *o)
{
    int me = o->phase >> 4 & 3, dir = o->phase & 0x0F;
    o->anim = 0;
    if (R(W_MISC + me) != o->slot) W(W_MISC + me, o->slot);
    if (sibling_gone(me)) {
        int sx = wpx(o->x) - CAM_X, sy = wpx(o->y) & 0xFF;
        if (sx >= 24 && sx < 232 && sy >= 24 && sy < 216) W(W_MISC + 3, 1);      /* it hit something */
    }
    if (R(W_MISC + 3)) { W(W_MISC + me, 0); o->fate = 2; return; }
    if (o->phase & SKIP) { o->phase &= ~SKIP; o->shot = no_pierce(o); return; }
    if (o->timer) {
        --o->timer;
        if (o->timer >= 0xB4 - 2 * me) { o->shot = no_pierce(o); return; }   /* waiting: not out yet */
    }
    int t = o->timer, sp_x = o->vx, sp_y = o->vy;
    int x = wpx(o->x), y = wpx(o->y);
    int newdir = dir;
    /* horizontal */
    if (dir & RIGHT) o->x += sp_x; else o->x -= sp_x;
    o->right = (dir & RIGHT) != 0;
    x = wpx(o->x);
    if (t && probe(x, y, (dir & RIGHT) ? 4 : -4, -3, (dir & RIGHT) ? 4 : -4, 3)) {
        int p = x + ((dir & RIGHT) ? 4 : -4);
        if (dir & RIGHT) o->x = (int32_t)(x - (p & 15)) << 8;
        else o->x = (int32_t)(x + 16 - (p & 15)) << 8;
        o->vx = o->vy = 0x300;
        newdir ^= RIGHT | LEFT;
        if (!(newdir & (UP | DOWN))) newdir |= UP;
    } else if (dir & (UP | DOWN)) {
        if (dir & DOWN) o->y += sp_y; else o->y -= sp_y;
        y = wpx(o->y);
        if (t && probe(x, y, -3, (dir & DOWN) ? 4 : -4, 3, (dir & DOWN) ? 4 : -4)) {
            int p = (y + ((dir & DOWN) ? 4 : -4)) & 0xFF;
            if (dir & DOWN) o->y -= (int32_t)(p & 15) << 8;
            else o->y += (int32_t)(16 - (p & 15)) << 8;
            o->y &= ~0xFF;
            newdir ^= UP | DOWN;
        }
    }
    o->phase = (o->phase & 0x30) | newdir;
    int kind = newdir & DOWN ? 1 : newdir & UP ? 2 : 0;
    if (kind != o->kind) {                                     /* new sprite: respawn in place */
        int s = wpn_spawn(o->k, kind, wpx(o->x), wpx(o->y), (newdir & RIGHT) != 0, 0xE0 | DMG, o->hitbox, 1, 7);
        if (s >= 0) {
            wpn_set_speed(s, o->vx, o->vy);
            W(O_PHASE + s, o->phase | (s < o->slot ? SKIP : 0));
            W(O_TIMER + s, o->timer);
            W(W_MISC + me, s);
            o->fate = 2;
            return;
        }
    }
    o->shot = no_pierce(o);
}
static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn3_gemini(void) { return &k_def; }
