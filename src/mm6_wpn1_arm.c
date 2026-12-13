/* MM1's Super Arm (weapon 44, MM1 id 6; MM1_WEAPONS.md 3.6: fire_super_arm
 * 05:$A827, guts_flight 05:$A5C1, shotcoll_guts 05:$A318, guts_block_detect
 * F:$F6FD, guts_block_pickup F:$F78F).
 * - Guts blocks are MM1's override records of type 2 (Cut and Guts Man's
 *   stages), here the crossover's switch group 7 cells (mm6_crossover.c /
 *   mm6_crossover1.c): wpn1_guts_block finds one, wpn1_guts_take removes it.
 * - With nothing out, the block in front (probe x +8 facing right / -9 left,
 *   at Mega Man's y) blinks (its sprite over it every other 4 frames, record
 *   x +16, y +15). B with energy left lifts it: its cells become air and it
 *   is held 26 px above Mega Man (no cost, no sound, no pose; MM1's carrying
 *   pose has no MM6 counterpart).
 * - B again with 2 units left throws it: x +16, y -16, 3.A0 forward and 3.00
 *   up, gravity 00.40 (cost 2, the shooting pose, no sound as in MM1). A wall ahead, the floor
 *   under it while falling, or an enemy it hits (one hit, shot byte $E3: MM1
 *   enemies take MM1's Super Arm table, others 3) shatter it into MM1's 4
 *   quarters (F:$F826-$F835): from the block's quadrants, 4.00 / 3.00 forward,
 *   the upper ones 2.00 up; they pierce and pass walls (each hits an enemy
 *   once, shot byte $E2), lost off the screen.
 * - Sprites: the Cut stage's block page (kinds 0, 1: Mega Man's palette 1),
 *   Guts Man's stage the boulder page with the room's palette 3 (kinds 2, 3);
 *   tileset(): the block and the quarters never show together.
 * Elsewhere (no Guts blocks) the weapon does nothing. State: Shot.phase (held /
 * thrown / quarter); W_TIMER = frame count (the blink), W_MISC 0-1 = the
 * quarters' hit mask, W_MISC 6 = frames since the weapon was equipped, up to
 * $FF: the marker waits out the L/R name label (mm6_wname.c lends tiles
 * $71-$78 for 60 frames + 2) so it never shows the label's letters. */
#include "mm6_weapons_ai.h"
#include "mm6_crossover.h"
#include "mm6_crossover1.h"

#define K 44
#define MASK W_MISC
#define SINCE (W_MISC + 6)
enum { LABEL_FRAMES = 64 };
enum { HELD, THROWN, QUARTER };

/* ---- Guts blocks (shared with the Thunder Beam) ---------------------------- */
static int mm1_stage(void)
{
    int k = mm6_crossover_current();
    return mm6x_is_mm1(k) && R(0x51) == 0 ? k : -1;   /* [S1] Wily 1 / 3 / 4 have Guts blocks too */
}
int wpn1_guts_stage(void) { return mm6_crossover_current() == 37 && R(0x51) == 0; }
/* the cells are CS's (mm6_crossover1.c: override type 2, switch group 7) */
int wpn1_guts_block(int x, int y, int *bx, int *by)
{
    int box[4], rec = mm1_stage() < 0 ? -1 : mm6x1_guts_block_at(x, y);
    if (rec < 0 || !mm6x1_guts_block_box(rec, box)) return 0;
    *bx = box[0]; *by = box[1];
    return 1;
}
void wpn1_guts_take(int bx, int by)
{
    int rec = mm1_stage() < 0 ? -1 : mm6x1_guts_block_at(bx, by);
    if (rec >= 0) mm6x1_guts_block_lift(rec);
}
/* MM1 fixed-bank byte (bank 7, $C000-$FFFF) */
static int fixed1(unsigned a)
{
    const uint8_t *p = mm6_crossover_mm1();
    return p ? p[7u * 0x4000u + (a & 0x3FFFu)] : 0;
}
/* place_block_quarter: offsets F:$F826 x / $F82A y, speeds $F82E x / $F832 y (px/f, + = up),
 * read from the MM1 PRG */
int wpn1_quarters(int k, int kind, int bx, int by, int right, uint8_t shot)
{
    int n = 0;
    for (unsigned i = 0; i < 4; ++i) {
        int dx = fixed1(0xF826u + i), dy = fixed1(0xF82Au + i), vx = fixed1(0xF82Eu + i), vy = fixed1(0xF832u + i);
        int s = wpn_spawn(k, kind, bx + dx, by + dy, right, shot, wpn_hitbox(16, 16), 1, 7);
        if (s < 0) break;
        wpn_set_speed(s, (right ? vx : -vx) << 8, -vy << 8);
        W(0x060D + s, QUARTER);
        ++n;
    }
    return n;
}

/* ---- the weapon ------------------------------------------------------------ */
static int block_kind(void) { return wpn1_guts_stage() ? 2 : 0; }
static int quarter_kind(void) { return wpn1_guts_stage() ? 3 : 1; }
/* guts_block_detect: the block in front of Mega Man (MM1's probe x +8 / -9). MM6's body
 * stops 11-12 px from a wall (against Elec Man's room blocks, ending at x 95: x 107), where
 * MM1's narrower one stands with the probe inside the block: also probe at MM6's contact
 * (x +-12), so the block he stands against is found as in MM1. */
static int in_front(int *bx, int *by)
{
    int x, y, r = wpn_player_right();
    wpn_player_pos(&x, &y);
    return wpn1_guts_block(x + (r ? 8 : -9), y, bx, by) || wpn1_guts_block(x + (r ? 12 : -12), y, bx, by);
}

static int fire(int k)
{
    W(W_TIMER, R(W_TIMER) + 1);
    if (R(SINCE) != 0xFF) W(SINCE, R(SINCE) + 1);
    if (!(wpn_buttons_new() & 0x40) || !wpn_can_shoot()) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int held = wpn_find(k, -1, HELD);
    if (held >= 0) {                                               /* superarm_throw */
        if (wpn_energy(k) < 1) return 0;
        wpn_kill(held);
        int s = wpn_spawn(k, block_kind(), x + (right ? 16 : -16), y - 16, right, 0xE3, wpn_hitbox(32, 32), 1, 7);
        if (s < 0) return 0;
        wpn_set_speed(s, right ? 0x3A0 : -0x3A0, -0x300);
        W(0x060D + s, THROWN);
        wpn_use(k, 2);
        return 1;
    }
    int bx, by;
    if (wpn_count(k, -1) || wpn_energy(k) < 0 || !in_front(&bx, &by)) return 0;
    wpn1_guts_take(bx, by);                                        /* lift: no cost */
    int s = wpn_spawn(k, block_kind(), x, y - 26, right, 0, wpn_hitbox(32, 32), 1, 7);
    if (s >= 0) W(0x060D + s, HELD);
    return 0;
}

static void shatter(Shot *o)
{
    wpn_mask_clear(MASK);
    wpn1_quarters(o->k, quarter_kind(), wpx(o->x) - 16, wpx(o->y) - 16, o->right, 0xE2);
    o->fate = 2;
}

static void shot(Shot *o)
{
    o->anim = 0; o->nohit = 1;
    if (o->phase == HELD) {                                       /* guts_flight: 26 px above him */
        int px, py;
        wpn_player_pos(&px, &py);
        o->x = (int32_t)px << 8; o->y = (int32_t)(py - 26) << 8; o->shot = 0;
        o->right = wpn_player_right();
        return;
    }
    if (o->phase == QUARTER) {
        o->x += o->vx; o->y += o->vy;
        if (wpn1_off(o)) { o->fate = 2; return; }
        wpn_hit_once(o, 0xE2, MASK);
        return;
    }
    o->vy += 0x40;                                                 /* thrown */
    if (o->vy > 0xC00) o->vy = 0xC00;
    o->x += o->vx; o->y += o->vy;
    int x = wpx(o->x), y = wpx(o->y);
    if (wpn1_off(o)) { o->fate = 2; return; }
    if (wpn_solid(x + (o->right ? 16 : -16), y) || (o->vy > 0 && wpn_solid(x, y + 16))) { shatter(o); return; }
    int t = wpn_target(o, 0x15);
    if (t >= 0) { wpn_hit(t, 0xE3); shatter(o); }
}

static void draw(void)
{
    int bx, by;
    if (wpn_count(K, -1) || (R(W_TIMER) & 4) || R(SINCE) < LABEL_FRAMES || !in_front(&bx, &by)) return;
    wpn_draw_frame(K, block_kind(), 0, bx + 16, by + 15, 0);       /* the blinking marker */
}

static int tileset(void)
{
    if (!wpn1_guts_stage()) return 0;
    int s = wpn_find(K, 3, -1);
    return s >= 0 ? 2 : 1;
}

static const WpnDef k_def = {fire, shot, 1, 0, draw, tileset};
const WpnDef *mm6_wpn1_arm(void) { return &k_def; }
