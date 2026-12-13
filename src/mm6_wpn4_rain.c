/* MM4's Rain Flush (weapon 24; mm4_weapons.json "Rain Flush", special AI
 * 3A:8BA3, rain drawer 3E:DF5F). A B press with 4 units left and no rain
 * going (MM4: $013A = 0) throws the capsule (cost 4), 16 px above Mega Man:
 * - RISE: sub $36 rises 2 px per frame through its anim; at anim 5 it bursts:
 * - BURST: sub $37 rises 8 px per frame until it leaves the top of the screen,
 * - WAIT: 11 frames,
 * - RAIN: 60 frames ($013A). 30 drop sprites (tile $99 of the Rain page,
 *   WPN4_RAIN_TILE; palette 0) are drawn at MM4's position table (3E:DFBE, read
 *   from the player's ROM: y, x pairs) moved by d = 4 per frame: (y + d,
 *   x - d), 8-bit wrap (they fall down-left). Every object with a nonzero Rain
 *   value (MM4 table; other games' objects: any hittable one) takes one hit
 *   (shot byte $E2) and stays stunned until the rain ends (mm6_weapons.c,
 *   W4_RAIN_HIT); the capsule itself never hits.
 * The menu stays closed while the capsule or the rain is out (MM4: pause is
 * blocked while $013A runs). State: Shot.phase, Shot.timer, Shot.aux (anim
 * id in RISE).
 * Toad Man's rain (mm6_boss4_toad.c; MM4 sets $013A = 120 when his summon
 * ends): mm6_wpn4_rain_show(frames) draws the same drops for that long
 * (W4_RAIN_SHOW counts down in the sprite pass), whatever weapon is selected:
 * the drop's CHR is copied to sprite tile SHOW_TILE (blank in his room) while
 * they fall, and blanked again after. */
#include "mm6_weapons_ai.h"

enum { RISE = 0, BURST = 1, WAIT = 2, RAIN = 3 };
enum { K_CAPSULE = 0, K_BURST = 1 };
#define RAIN_FRAMES 60
#define RAIN_TABLE 0x7DFBEu                  /* 3E:DFBE, headerless PRG offset: 30 (y, x) pairs */
#define DROPS 30
/* MM4's rain sound $18 (3E:DF5F queues it when $013A, decremented, is a multiple of
 * 8: 8 times for Rain Flush, 15 for Toad Man) is a 1-frame full-volume noise burst
 * (noise period 11, instrument attack/release instant, gate 1 frame). MM6 has no such
 * effect; its closest (both drivers' envelopes simulated frame by frame, MM6_OBJECT_NOTES.md section 9) is
 * $53 (a 1-frame full noise click, then 4 frames of quieter noise at period 9). */
#define RAIN_SOUND 0x53

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || !wpn4_can_pay(k, 4) || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    if (y < 24) return 0;
    int s = wpn_spawn(k, K_CAPSULE, x, y - 16, right, 0, wpn_hitbox(16, 16), 1, 7);
    if (s < 0) return 0;
    wpn_use(k, 4);
    return 1;
}

int mm6_wpn4_rain_left(void)
{
    int s = wpn_find(24, -1, RAIN);
    return s < 0 ? 0 : R(0x0624 + s);
}

static void shot(Shot *o)
{
    o->shot = 0; o->nohit = 1;
    switch (o->phase) {
    case RISE:
        o->anim = o->aux;
        if (++o->timer >= wpn_dur(o->k, K_CAPSULE, o->aux)) { o->timer = 0; ++o->aux; }
        if (o->aux >= 5) { o->phase = BURST; o->timer = 0; o->aux = 0; wpn_set_kind(o, K_BURST); o->loop = 1; break; }
        o->y -= 2 << 8;
        break;
    case BURST:
        o->loop = 1;
        if (wpx(o->y) < 16) { o->phase = WAIT; o->timer = 11; o->hidden = 1; o->y = 0x10 << 8; break; }
        o->y -= 8 << 8;
        break;
    case WAIT:
        o->hidden = 1;
        if (--o->timer <= 0) {
            o->phase = RAIN; o->timer = RAIN_FRAMES;
            if (wpn_foe()) wpn_hit(0, 0xE2);              /* [B1b] a foe's rain: one hit on Mega Man (none on enemies) */
            else wpn_mask_clear(W4_RAIN_HIT);
        }
        break;
    default:
        o->hidden = 1;
        --o->timer;
        if (o->timer >= 0 && !(o->timer & 7)) SOUND(RAIN_SOUND);   /* 3E:DF5F: every 8th frame of $013A */
        if (o->timer <= 0) o->fate = 2;
        break;
    }
    if (o->phase >= WAIT) o->x = (int32_t)(wpn_cam_x() + 0x80) << 8;   /* kept on screen */
}

/* the drops (3E:DF5F), from MM6's sprite pass */
static void draw(void)
{
    int left = mm6_wpn4_rain_left();
    const uint8_t *rom = wpn4_rom();
    if (!left || !rom) return;
    int d = 4 * (RAIN_FRAMES - left + 1);
    for (int i = 0; i < DROPS; ++i) {
        int y = (rom[RAIN_TABLE + 2u * (unsigned)i] + d) & 0xFF, x = (rom[RAIN_TABLE + 2u * (unsigned)i + 1u] - d) & 0xFF;
        if (y < 0xEF && !wpn_oam(x, y, WPN4_RAIN_TILE, 0)) break;
    }
}

/* Toad Man's rain (see the top) */
#define SHOW_TILE 0xFE
void mm6_wpn4_rain_show(int frames)
{
    if (!wpn4_rom()) return;
    W(W4_RAIN_SHOW, frames < 0 ? 0 : frames > 255 ? 255 : frames);
}
void mm6_wpn4_rain_show_draw(void)
{
    int n = R(W4_RAIN_SHOW);
    const uint8_t *rom = wpn4_rom();
    if (!n || !rom) return;
    W(W4_RAIN_SHOW, --n);
    if (!(n & 7) && !mm6_wpn4_rain_left()) SOUND(RAIN_SOUND);   /* (one $013A in MM4: the player's rain sounds already) */
    wpn_tile_copy(24, WPN4_RAIN_TILE, SHOW_TILE, n > 0);
    if (!n || mm6_wpn4_rain_left()) return;                   /* the player's own rain is drawn already */
    int d = -4 * n;
    for (int i = 0; i < DROPS; ++i) {
        int y = (rom[RAIN_TABLE + 2u * (unsigned)i] + d) & 0xFF, x = (rom[RAIN_TABLE + 2u * (unsigned)i + 1u] - d) & 0xFF;
        if (y < 0xEF && !wpn_oam(x, y, SHOW_TILE, 0)) break;
    }
}

static const WpnDef k_def = {fire, shot, 0, 0, draw};
const WpnDef *mm6_wpn4_rain(void) { return &k_def; }
