/* MM1's Thunder Beam (weapon 48, MM1 id 5; MM1_WEAPONS.md 3.5:
 * fire_thunder_beam 05:$A7FA, thunder_flight 05:$A512, shotcoll_thunder
 * 05:$A2DA).
 * - New B press, no beam out, energy left: cost 1. Seven pieces (records
 *   6-$C) fill MM6's 7 shot slots: five forward pieces (anims $62-$66, kinds
 *   0-4) at (dx, dy) (16, -4) (20, 8) (24, -4) (32, -20) (40, -20) moving 1.50
 *   forward, and two vertical beams (anims $6A up / $6B down, kinds 8 / 9) at
 *   (16, -16) / (16, +16) moving 6.00 up / down.
 * - A forward piece jumps each time its 5-frame anim (2 frames a frame)
 *   wraps: by MM1's trail tables (05:$A5A9 dx, $A5B1 dy, $A5B9 next anim:
 *   $62 -> $67 (+28, -4), $63 -> $68 (+32, -24), $64 -> $69 (+32, 0), $65 ->
 *   $63 (+28, +28), $66 -> $64 (+24, +16), $67 -> $65 (+28, -12), $68 -> $66
 *   (+28, -4), $69 -> $67 (+28, -4)); the start frames $40 $30 $20 $10 $01
 *   stagger the jumps (Shot.timer = MM1's anim frame byte).
 * - All pierce and pass walls; one hit per enemy per beam (MM1: per overlap),
 *   shot byte $E2 (MM1 enemies: MM1's Thunder table, others 2); lost off the
 *   screen.
 * - A piece over a Guts block (thunder_block_scan) breaks it (guts_block_pickup):
 *   the beam ends and the block flies apart as Super Arm's 4 quarters (kinds
 *   10 / 11, tile sets 1 / 2), which keep hitting with the Thunder table.
 * Not done: MM1's scatter_pickups_alt on the block-type enemies (anims
 * $3F-$47, AI $11 / $1C), which belongs to those enemies' code. W_MISC 0-1:
 * the beam's hit mask, 2-3 the quarters'. */
#include "mm6_weapons_ai.h"

#define K 48
#define MASK W_MISC
#define QMASK (W_MISC + 2)
enum { QUARTER_KIND = 10 };

static const int8_t k_trail_dx[8] = {28, 32, 32, 28, 24, 28, 28, 28};
static const int8_t k_trail_dy[8] = {-4, -24, 0, 28, 16, -12, -4, -4};
static const uint8_t k_trail_next[8] = {5, 6, 7, 1, 2, 3, 4, 5};   /* $67 $68 $69 $63 $64 $65 $66 $67 */

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 0 || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    static const struct { uint8_t kind, frame; int8_t dx, dy; int16_t vx, vy; } rec[7] = {
        {0, 0x40, 16, -4, 0x150, 0}, {1, 0x30, 20, 8, 0x150, 0}, {2, 0x20, 24, -4, 0x150, 0}, {3, 0x10, 32, -20, 0x150, 0},
        {4, 0x01, 40, -20, 0x150, 0}, {8, 0, 16, -16, 0, -0x600}, {9, 0, 16, 16, 0, 0x600}};
    int x, y, right = wpn_player_right(), n = 0;
    wpn_player_pos(&x, &y);
    wpn_mask_clear(MASK);
    for (int i = 0; i < 7; ++i) {
        int s = wpn_spawn(k, rec[i].kind, x + (right ? rec[i].dx : -rec[i].dx), y + rec[i].dy, right, 0xE2,
                          wpn_hitbox(rec[i].kind >= 8 ? 16 : 8, rec[i].kind >= 8 ? 32 : 16), 1, 7);
        if (s < 0) break;
        wpn_set_speed(s, right ? rec[i].vx : -rec[i].vx, rec[i].vy);
        W(0x0624 + s, rec[i].frame);
        ++n;
    }
    if (!n) return 0;
    wpn_use(k, 1);
    return 1;
}

/* thunder_block_scan: the piece is over a Guts block: it breaks, the beam ends */
static int block_break(Shot *o)
{
    int bx, by;
    if (!wpn1_guts_block(wpx(o->x), wpx(o->y), &bx, &by)) return 0;
    for (int s = 1; s <= 7; ++s) {                                 /* the other pieces go */
        int ki = R(0x05B2 + s - 1) - 1 - k_wpn[K - 1].kind;
        if (s != o->slot && R(0x03A0 + s) == 0x81 && R(0x0458 + s) == 0xE4 && ki >= 0 && ki < QUARTER_KIND) wpn_kill(s);
    }
    wpn1_guts_take(bx, by);
    wpn_mask_clear(QMASK);
    wpn1_quarters(K, QUARTER_KIND + wpn1_guts_stage(), bx, by, o->right, 0xE2);
    SOUND(0x36);
    o->fate = 2;
    return 1;
}

static void shot(Shot *o)
{
    o->nohit = 1;
    if (o->kind >= QUARTER_KIND) {                                 /* a block quarter */
        o->anim = 0;
        o->x += o->vx; o->y += o->vy;
        if (wpn1_off(o)) { o->fate = 2; return; }
        wpn_hit_once(o, 0xE2, QMASK);
        return;
    }
    if (o->kind < 8) {
        o->anim = 0;
        if (o->timer == 0) {                                       /* thunder_grow_trail */
            int i = o->kind;
            o->x += (int32_t)(o->right ? k_trail_dx[i] : -k_trail_dx[i]) << 8;
            o->y += (int32_t)k_trail_dy[i] << 8;
            o->kind = k_trail_next[i];
        }
        int t = o->timer, tick = (t & 0x0F) + 1, fr = t >> 4;     /* the anim clock: 5 frames of 2 */
        if (tick > 1) { tick = 0; if (++fr > 4) fr = 0; }
        o->timer = fr << 4 | tick;
    } else o->loop = 1;
    o->x += o->vx; o->y += o->vy;
    if (wpn1_off(o)) { o->fate = 2; return; }
    if (!wpn_foe() && block_break(o)) return;                      /* [B1b] a foe's beam breaks no block */
    wpn_hit_once(o, 0xE2, MASK);
}

static int tileset(void)
{
    return wpn_find(K, QUARTER_KIND, -1) >= 0 ? 1 : wpn_find(K, QUARTER_KIND + 1, -1) >= 0 ? 2 : 0;
}

static const WpnDef k_def = {fire, shot, 0, 0, 0, tileset};
const WpnDef *mm6_wpn1_thunder(void) { return &k_def; }
