/* MM3's Rush Marine (handler $CFE0, player state $08 player_rush_marine
 * $D858; MM3_WEAPONS.md). Summoned and beamed in like Rush Coil
 * (mm6_wpn3_coil.c: the Rush object and fire()); he lands on the floor and
 * beams out again unless his tile is water.
 *
 * Mounting (Mega Man lands on him): MM3 puts Mega Man at Rush's x, y and
 * replaces him by the combined Mega Man + Rush sprite (CHR bank 5, anims $DA
 * mount until its frame 3, then $DB on land / $DC in water). Here Mega Man
 * takes MM3 Rush's x, y too and is hidden (the sprite draw hook sets his
 * hide bit, mm6_rush_draw); the Rush object (phase RIDE) draws the combined
 * frames, 15 px below Mega Man's origin with frames drawn 15 px up
 * (gen_weapon_data.py), and is his support in water. The combined frames use
 * 36 tiles: they are loaded over Mega Man's own body tiles WPN_RIDE_FIRST..
 * (sprite tiles $10-$33, which only his hidden poses use) while he rides, and
 * MM6's gfxset 0 (stage start: tiles $00-$7F from PRG bank 0) is copied back
 * when he no longer rides (W_PLAT+1 = loaded).
 *
 * Mounted (MM3 state $08): 1 unit per 30 frames all the time (empty = Rush
 * vanishes, Mega Man dismounts). Water = the tile at Mega Man's centre
 * (MM3's check_tile_horiz 6 = (0, 0)):
 * - water: no gravity (the Rush object is a solid support right under him);
 *   Up / Down 1.5 px/f with terrain collision; Up stops at the surface (when
 *   his centre leaves the water his y snaps down to the next 16 px boundary);
 *   A jumps (MM3's 04.E5, fire() in mm6_wpn3_coil.c) only when the tile above
 *   his head (-12, x +-7) is not water, else the press is dropped.
 * - land: MM6's own gravity, ground and walk; A = jump. The support is off.
 * - L/R: MM3 walks at 01.30 (fire()). B: the buster pellet (MM3 keeps the
 *   ridden frame while shooting: so do we, Mega Man is hidden).
 * - Hurt: the combined sprite blinks with MM6's invincibility blink (MM3 has
 *   its own damage frame $B1, not loaded). Dismount only by empty energy,
 *   the menu or death. */
#include "mm6_weapons_ai.h"
#include "mm6_proto.h"

int mm6_rush_fire(int k);
int mm6_rush_x(int s);
int32_t mm6_rush_y(int s);
void mm6_rush_set_x(int s, int x);
void mm6_rush_set_y(int s, int32_t y);
int32_t mm6_rush_player_y(void);
void mm6_rush_set_player_y(int32_t y);
int mm6_rush_drain(int k);
int mm6_rush_tile(int x, int y);

#define O_TYPE 0x03A0
#define O_FLAGS 0x03B7
#define O_PHASE 0x060D
#define O_TIMER 0x0624
#define REST 15                                      /* Mega Man's y above the object (MM6's rest on hitbox $4A) */
#define RIDE_PHASE 4                                 /* mm6_wpn3_coil.c's RIDE */
#define TILES_ON (W_PLAT + 1)
#define MOUNT_FRAMES 27                              /* $DA until its frame 3 (9 frames each) */
enum { K_RUSH, K_MOUNT, K_LAND, K_WATER };           /* Marine's sprite kinds: $D9 $DA $DB $DC */

static int mounted_slot(void)
{
    int s = wpn_plat_find(19, 0);
    return s >= 0 && R(O_PHASE + s) == RIDE_PHASE && R(0x0699) == 0x27 + 19 ? s : -1;
}
int mm6_rush_marine_mounted(void) { return mounted_slot() >= 0; }

/* ---- the ridden tiles over Mega Man's body tiles ------------------------------ */
static const uint8_t *s_mm3;                         /* the MM3 ROM, from the weapon build */
void mm6_rush_marine_rom(const uint8_t *mm3) { s_mm3 = mm3; }
static void tiles(int on)
{
    if (on && s_mm3) {
        for (int t = 0; t < WPN_RIDE_TILES; ++t)
            for (int b = 0; b < 16; ++b)
                cyc_mod_chr_poke((uint16_t)(0x1000 + 16 * (WPN_RIDE_FIRST + t) + b), s_mm3[k_wpn_ride_tile[t] + b]);
        W(TILES_ON, 1);
    } else if (!on && R(TILES_ON)) {                 /* gfxset 0: 128 tiles, PRG bank 0 $8000 -> $1000 */
        for (int t = WPN_RIDE_FIRST; t < WPN_RIDE_FIRST + WPN_RIDE_TILES; ++t)
            for (int b = 0; b < 16; ++b)
                cyc_mod_chr_poke((uint16_t)(0x1000 + 16 * t + b), (uint8_t)mm6_controls_prg(0, 0x8000 + 16 * t + b));
        W(TILES_ON, 0);
    }
}
/* 3F:E1DD / E1E1 (the stage loop calls E1E1 directly), before MM6 draws the objects */
void mm6_rush_draw(void)
{
    int s = mounted_slot();
    tiles(s >= 0);
    if (s < 0) return;
    W(O_FLAGS, R(O_FLAGS) | 1);                      /* Mega Man hidden (38:8E95 clears it next frame) */
    int blink = R(0xA2) >> 1 & 1;                    /* his invincibility blink, as 38:8E95 */
    W(O_FLAGS + s, (R(O_FLAGS + s) & ~1) | blink);
}

/* ---- riding ----------------------------------------------------------------- */
static int water_at(int x, int y) { return mm6_rush_tile(x, y) == 8; }
static void dismount(int s) { wpn_plat_kill(s); W(W_PLAT + 0, 0); }

void mm6_rush_marine_ride(int s, int on)
{
    if (R(O_TYPE) != 0x04 || mm6_rush_drain(19)) { dismount(s); return; }
    int px, py;
    wpn_player_pos(&px, &py);
    int32_t pl = mm6_rush_player_y();
    if (!R(0x03CE + s)) {                            /* just mounted: Mega Man takes MM3 Rush's x, y */
        W(0x03CE + s, 1);
        pl = mm6_rush_y(s) + 0x100;
        mm6_rush_set_player_y(pl);
        W(0x0486, mm6_rush_x(s)); W(0x046F, mm6_rush_x(s) >> 8);
        W(0x05C8, 0); W(0x05B1, 0);
        W(O_TIMER + s, 0);
        px = mm6_rush_x(s); py = (int)(pl >> 8) & 0xFF;
    }
    py = (int)(pl >> 8);
    mm6_rush_set_x(s, px);
    W(O_FLAGS + s, (R(O_FLAGS + s) & ~0x40) | (wpn_player_right() ? 0x40 : 0));
    int water = water_at(px, py), support = 0;
    if (water) {
        int held = wpn_buttons_held();
        int32_t ny = pl;
        if (held & 0x08) {                           /* up, stopping at the surface */
            ny -= 0x180;
            int y = (int)(ny >> 8);
            if (wpn_solid(px - 7, y - 12) || wpn_solid(px + 7, y - 12)) ny = pl;
            else if (!water_at(px, y)) ny = (int32_t)((y & 0xF0) + 0x10) << 8;
        } else if (held & 0x04) {                    /* down onto the floor */
            ny += 0x180;
            int y = (int)(ny >> 8);
            if (wpn_solid(px - 7, y + 12) || wpn_solid(px + 7, y + 12)) ny = pl;
        }
        if ((wpn_buttons_new() & 0x80) && (water_at(px - 7, py - 12) || water_at(px + 7, py - 12))) {
            W(0x9A, 0); W(0x42, R(0x42) & 0x7F);     /* still under water: no jump */
        }
        if (ny != pl) { mm6_rush_set_player_y(ny); pl = ny; }
        support = R(0x05C8) < 0x80;                  /* not while jumping out */
        if (support && R(0x05C8)) { W(0x05C8, 0); W(0x05B1, 0); }   /* no gravity in water */
    }
    mm6_rush_set_y(s, pl + (REST << 8));
    wpn_plat_solid(s, support);
    /* the combined sprite: $DA while mounting, then $DB land / $DC water */
    int t = R(O_TIMER + s);
    if (t < MOUNT_FRAMES) { W(O_TIMER + s, t + 1); wpn_plat_frame(s, 19, K_MOUNT, t / 9); }
    else wpn_plat_frame(s, 19, water ? K_WATER : K_LAND, -1);
}

static int fire(int k) { return mm6_rush_fire(k); }
static void shot(Shot *o) { o->fate = 2; }
void mm6_rush_platform(int s);
static const WpnDef k_def = {fire, shot, 0, mm6_rush_platform};
const WpnDef *mm6_wpn3_marine(void) { return &k_def; }
