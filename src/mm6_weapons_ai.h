/* Shared by the weapon files (mm6_wpn_<boss>.c for MM2, mm6_wpn3_<name>.c for
 * MM3, mm6_wpn4_<name>.c for MM4) and the framework (mm6_weapons.c). How it works:
 *
 * - Weapon k: MM2 1 Heat/Atomic Fire, 2 Air Shooter, 3 Leaf Shield, 4 Bubble
 *   Lead, 5 Quick Boomerang, 6 Time Stopper, 7 Metal Blade, 8 Crash Bomber;
 *   MM3 9 Needle Cannon, 10 Magnet Missile, 11 Gemini Laser, 12 Hard Knuckle,
 *   13 Top Spin, 14 Search Snake, 15 Spark Shock, 16 Shadow Blade, 17 Rush
 *   Coil, 18 Rush Jet, 19 Rush Marine; MM2 items 20 Item-1, 21 Item-2, 22
 *   Item-3; MM4 23 Flash Stopper, 24 Rain Flush, 25 Drill Bomb, 26 Pharaoh
 *   Shot, 27 Ring Boomerang, 28 Dust Crusher, 29 Dive Missile, 30 Skull
 *   Barrier, 31 Wire, 32 Balloon. It is selected with $0699 = $27 + k (k
 *   1-22) or $45 + k (k 23-32: $5C-$65) (MM6 uses 0-9 for its own); its
 *   energy is $0688 + $0699 = $06AF + k / $06CD + k (k 23-32: $06E4-$06ED)
 *   (0..$1B = 28 units, $80 not owned, negative = empty), so MM6's HUD bar,
 *   weapon capsules and refills work. Menu pages: MM6, MM2 (k 1-8), MM2
 *   items (Item-1, 2, 3 in cells 1-3), MM3 (k 9-16), MM4 (k 23-30), Rush and
 *   adaptors (k 17-19 in cells 1-3, Wire 31 and Balloon 32 in cells 4-5);
 *   Select flips through the pages with a weapon. Weapon files test the
 *   selection with mm6_weapons_selected() == k, never $0699 directly.
 * - MM4 weapons' graphics come from the player's MM4 PRG (CHR-RAM game),
 *   their damage on MM4 enemies and bosses from MM4's tables
 *   (mm6_weapons_mm4_damage, called by mm6_enemies.c); elsewhere the nibble.
 * - MM3 weapons' graphics come from the player's MM3 ROM (CHR), their damage
 *   on MM3 enemies and bosses from MM3's tables (mm6_weapons_mm3_damage); on
 *   MM6 and MM2 enemies the shot byte's nibble counts (MM2 bosses: buster).
 * - Firing: every frame MM6's player code calls 38:856A; with an MM2 weapon
 *   the framework calls the weapon's fire(k) instead. fire returns 1 when it
 *   fired: the framework then plays the shooting pose (MM6's 8615 + E55D)
 *   and sound $23 (or none when the weapon set WPN_SILENT). Returning 0 runs
 *   MM6's pose countdown (86B2). Check wpn_can_shoot() first (MM6's 8605:
 *   not while sliding, climbing up, hurt...).
 * - Shots live in player slots 1-7 as MM6 shot type $81 with our sprite bank;
 *   each frame the framework loads one into a Shot, calls the weapon's
 *   shot(), and stores it: position, anim, facing, shot byte ($0583), hitbox.
 *   Then MM6's own shot code 38:9AF7 runs (with zero speed): hit test against
 *   slots 8-$15 with all class rules (piercing: the shot dies unless its
 *   damage nibble kills; deflect: $0583 cleared, MM6 bounces it away and the
 *   framework stops running the AI) and deletion off screen. Shot.nohit = 1
 *   skips all of that for this frame (no hits, not deleted off screen): for
 *   things that only show (a charge sparkle) or must survive off screen.
 * - Shot byte: $E0 | damage. MM6 enemies and Robot Masters take the damage
 *   nibble (MM6 bosses: 1); MM2 enemies and MM2 bosses take MM2's own table
 *   damage for the selected weapon (k), as in MM2 (difficult values); the
 *   nibble only decides piercing. Weapons that change damage per shot (the
 *   Atomic Fire levels) put the level in the nibble (mm6_weapons.c,
 *   mm6_weapons_mm2_damage).
 * - All state in RAM (savestates): per shot Shot.phase/timer/aux, speeds; the
 *   framework stores the speeds in free RAM. Weapon-wide state: W_COUNTER
 *   (MM2's shot counter $AC, cleared when the menu closes), W_TIMER, W_CHARGE,
 *   W_MISC. Never keep state in C statics.
 * - Coordinates: world pixels (page * 256 + x) like the enemy AIs; Shot.x/y
 *   in 1/256 px; speeds + = right / down (MM2's y speeds are + = up).
 * - Sprites: Shot.kind = which of the weapon's MM2 sprite types (0 = first in
 *   k_wpn[k-1]), Shot.anim = MM2 anim id held, or Shot.loop = 1 to loop all
 *   anims with MM2's durations. Frames are MM2's (facing left; Shot.right
 *   mirrors). Tiles: MM6's weapon tiles $71-$7F get the weapon's MM2 tiles.
 * - Time Stopper: wpn_set_frozen(1) stops every object in slots 8-$15 (MM2:
 *   all enemies) except Flash Man's body until wpn_set_frozen(0); the menu
 *   opening clears it.
 * - Terrain: wpn_solid(x, y) (MM6 collision of the stage, MM2 stages included).
 * - MM5 weapons 33-42 (mm6_wpn5_<name>.c): 33 Gravity Hold, 34 Water Wave, 35
 *   Power Stone, 36 Gyro Attack, 37 Star Crash, 38 Charge Kick, 39 Napalm
 *   Bomb, 40 Crystal Eye, 41 Super Arrow, 42 Beat. All of them use $0699 = $3E;
 *   the live energy is W5_LIVE ($06C6) and the framework swaps the others in
 *   (wpn_energy / wpn_use work as usual). Graphics from the player's MM5 ROM
 *   (CHR-ROM tiles). Tile sets: a weapon with more than 15 tiles has several
 *   sets; WpnDef.tileset() says which one $71-$7F hold now (polled every frame,
 *   after the objects ran). Damage on MM5 objects from MM5's tables
 *   (mm6_weapons_mm5_damage, called by mm6_enemies.c); elsewhere the nibble.
 * - MM1 weapons 43-49 (mm6_wpn1_<name>.c): 43 Rolling Cutter, 44 Super Arm, 45
 *   Ice Slasher, 46 Hyper Bomb, 47 Fire Storm, 48 Thunder Beam, 49 Magnet Beam.
 *   They share MM5's $0699 value and live energy byte. Graphics from the
 *   player's MM1 PRG (CHR-RAM tiles, MM1's colour order remapped: WpnSet.raw);
 *   tile sets as MM5's. Damage on MM1 enemies and bosses from MM1's tables
 *   (mm6_weapons_mm1_damage / _index, called by mm6_enemies.c); elsewhere the
 *   nibble. MM1's piercing shots (Cutter, Ice, Fire Storm, Thunder, the
 *   Super Arm quarters) hit by themselves (Shot.nohit + wpn_hit_once). MM1
 *   y speeds are + = up: the files negate them.
 */
#ifndef MM6_WEAPONS_AI_H
#define MM6_WEAPONS_AI_H
#include "mm6_weapons_data.h"
#include "cyc_mod.h"
#include <stdint.h>

#ifndef R
#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define SOUND(id) W(0xDC, id)
#endif

/* weapon-wide RAM (free in MM6: $06AF-$06FF) */
enum {
    W_ENERGY = 0x06AF,        /* + k, k 1-22 ($06B0-$06C5); k 23-32: $06CD + k; k 33-42: W5_LIVE / C; the menu state is in the mod savestate */
    W5_LIVE = 0x06C6,         /* MM5: energy of the MM5 weapon in use ($0688 + $3E); the scene stash is C state now */
    W_FROZEN = 0x06C7,        /* objects 8-$15 stopped: 1 Time Stopper (MM2), 2 Flash Stopper (MM4) */
    /* $06C8-$06E3: per shot slot 1-7 (speeds); the sprite kind and aux are in
     * MM6's own slot fields $05B1 and $03E5 (unused by the carrier) */
    W4_ENERGY = 0x06CD,       /* + k, k 23-32 ($06E4-$06ED) */
    W4_RAIN_SHOW = 0x06EE,    /* frames of rain drops shown for Toad Man (mm6_wpn4_rain_show) */
    W4_RAIN_HIT = 0x06EF,     /* 2 bytes: Rain Flush hit slots 8-$15 (bit slot - 8) */
    W_OAM0 = 0x06F1,          /* OAM index MM6's sprite pass started this frame at (after the HUD) */
    W_TIMER = 0x06F2,         /* weapon use: free for the selected weapon */
    W_COUNTER = 0x06F3,       /* MM2's $AC: shot counter for fractional costs; menu close clears */
    W_CHARGE = 0x06F4,        /* weapon use: free for the selected weapon */
    W_PLAT = 0x06F5,          /* platform weapons (Rush, Items): 4 bytes, kept across a weapon change */
    W_MISC = 0x06F9,          /* weapon use: 7 bytes */
};

/* [B1b] a foe call runs now (mm6_weapons.h "foe": an enemy owns the weapon; its only target is Mega Man
 * as "slot 0"); wpn_mine(s): shot slot s is the caller's side's (the player's outside a foe call) */
int wpn_foe(void);
int wpn_mine(int s);
/* Platform objects (Rush, MM2 Items 1-3): a solid MM6 object (class 5) in an
 * enemy slot 8-$15, where MM6's player collision (38:8F96) finds it. Its AI
 * is the weapon's WpnDef.platform(slot), run every frame from the object loop
 * (hook 3F:E482) in the slot's turn, before Mega Man's own turn; MM6's own AI
 * for the slot never runs. The slot: type $81, $03E5 = k, phase $060D, timer
 * $0624, $03CE / $05DF / $05F6 free; inbox $056C = $20 when MM6 found Mega
 * Man touching it vertically in the last frame. The menu opening deletes
 * Rush's (MM3: Start removes Rush); MM2 items keep the menu closed. */
int wpn_plat_spawn(int k, int x, int y, int right);   /* slot ($15 down) or -1; class 0 */
int wpn_plat_find(int k, int n);              /* the n-th (0..) platform of weapon k, or -1 */
int wpn_plat_count(int k);
void wpn_plat_kill(int slot);
void wpn_plat_frame(int slot, int k, int kind, int anim);   /* anim < 0: loop all of the kind; sets the hide bit for a blank frame */
/* the object as a one-way platform: solid (class 5, hitbox) for a Mega Man
 * whose feet are at or above its top and who is not rising, else not solid */
void wpn_plat_solid(int slot, int on);
void wpn_plat_carry(int slot);                        /* Mega Man onto its top (he stands on it) */
typedef struct {
    int slot, k, kind;
    int32_t x, y;             /* world, 1/256 px */
    int vx, vy;               /* 1/256 px per frame, + = right / down */
    int phase, timer, aux;
    int right, hidden;
    int anim, loop;           /* MM2 anim id to hold (-1 keep), or loop all */
    /* kind: shot() may change it (another of the weapon's sprite kinds); the new
     * kind's frames show at once (anim 0 unless set) */
    uint8_t shot;             /* $0583: $E0 | damage; 0 = cannot hit */
    int hitbox;               /* MM6 hitbox id (wpn_hitbox) */
    int nohit;                /* this frame: no MM6 hit test / off-screen deletion */
    int fate;                 /* 0 live, 2 delete */
} Shot;
static inline int wpx(int32_t v) { return (int)(v >> 8); }

typedef struct {
    int (*fire)(int k);       /* every frame while selected; 1 = fired (pose + sound) */
    void (*shot)(Shot *s);    /* every frame per shot */
    int silent;               /* 1: no sound $23 when firing */
    void (*platform)(int slot);   /* every frame per platform object of this weapon (see above) */
    void (*draw)(void);       /* while selected, at MM6's sprite draw (3F:E1E1): extra sprites via wpn_oam */
    int (*tileset)(void);     /* MM5: tile set shown at $71-$7F now (NULL = set 0) */
} WpnDef;

/* player */
void wpn_player_pos(int *x, int *y);          /* world px */
int wpn_player_right(void);
int wpn_buttons_new(void);                    /* $42: $01 R $02 L $04 D $08 U $10 Start $20 Select $40 B $80 A */
int wpn_buttons_held(void);                   /* $40 */
int wpn_can_shoot(void);                      /* MM6 8605: 1 if the player's state allows a shot */
/* energy of the selected weapon: -1 empty, else 0..27 */
int wpn_energy(int k);
void wpn_use(int k, int units);               /* never below empty */
int wpn_use_every(int k, int n);              /* MM2 fractional cost: 1 unit every n calls; 1 if used */
/* shots */
int wpn_spawn(int k, int kind, int x, int y, int right, uint8_t shot, int hitbox, int first, int last); /* slot first..last (high first) or -1 */
int wpn_count(int k, int kind);               /* live shots of that kind (-1 = any) */
int wpn_hitbox(int w, int h);                 /* MM6 hitbox id nearest w x h px */
void wpn_set_speed(int slot, int vx, int vy); /* for a shot just spawned */
int wpn_solid(int x, int y);                  /* MM6 terrain at world px */
void wpn_set_frozen(int on);
int wpn_frozen(void);
int wpn_frames(int k, int kind);              /* number of MM2 anim ids of that sprite type */
int wpn_dur(int k, int kind, int anim);       /* MM2 duration of an anim id */
/* MM4 helpers (mm6_wpn4_*.c) */
int wpn_sel_k(void);                          /* weapon selected (1-32), 0 none */
int wpn_cam_x(void);                          /* world x of the screen's left edge */
/* targets: enemy slot (8-$15) whose MM6 hitbox overlaps the shot's, from slot
 * `from` down to 8 (-1 none); objects MM6 shots can hit (class not 0/5/7/D),
 * no platforms */
int wpn_target(const Shot *o, int from);
/* a hit on target t as MM6's 8FDF would write it ($056C = shot byte); shields
 * (class 2, 3, 6, 8) only tink (sound $27). 1 = damaged */
int wpn_hit(int t, uint8_t shot);
/* the shot shows MM6's small explosion (type $17's, sprite bank $20) from
 * now on; keep Shot.anim = -1 and loop = 0 after this; WPN_EXPL_FRAMES long */
void wpn_explode(Shot *o);
int wpn_expl_frames(void);
/* a visual-only MM6 explosion (no hits) in a free slot 1-7, run by the framework */
void wpn_explosion_at(int k, int x, int y);
/* one sprite at screen (x, y) in MM6's OAM buffer (from draw()): 0 = full */
int wpn_oam(int x, int y, int tile, int attr);
void wpn_set_kind(Shot *o, int kind);         /* sprite kind from the next frame on (frameset kept now) */
int wpn4_tbl(int id, int mm4_type);           /* MM4 table bank $20|id, $B700 + type; -1 no ROM */
const uint8_t *wpn4_rom(void);                /* the player's MM4 PRG (512 KB, no header), NULL without */
int wpn_find(int k, int kind, int phase);     /* slot 1-7 of weapon k's shot of that kind / phase ($060D) (-1 = any), else -1 */
void wpn_kill(int slot);                      /* delete a shot slot 1-7 */
int wpn_hittable(int t);                      /* enemy slot t is something shots can hit (see wpn_target) */
int mm6_wpn4_rain_left(void);                 /* mm6_wpn4_rain.c: frames of rain left, 0 none */
void mm6_wpn4_rain_show_draw(void);           /* mm6_wpn4_rain.c: Toad's drops, from the sprite pass */
/* copy sprite tile t of weapon k's set ($71-$7F) to sprite tile dst; on = 0 blanks dst */
void wpn_tile_copy(int k, int t, int dst, int on);
/* MM6 hitbox id's half width / height (3F:F7DC / F845), 0 out of range */
int wpn_hb_w(int id);
int wpn_hb_h(int id);
/* target overlapping the box centred on world (x, y) with half sizes hw, hh,
 * from slot `from` down to 8 (-1 none): any = 0 objects shots can hit (as
 * wpn_target), any = 1 also contact-only ones (class $D: e.g. MM1's immune
 * flame pillars, which the Ice Slasher freezes) */
int wpn_target_box(int x, int y, int hw, int hh, int from, int any);
/* MM1 helpers (mm6_wpn1_arm.c): the Guts block (MM1 override type 2, the
 * crossover's switch group 7) covering world px (x, y) of the MM1 stage being
 * played, still in place: 1 and its 32 x 32 box's top-left in *bx, *by; take:
 * remove it (its cells become air, MM6's $0340 bits: until the stage is
 * entered again); quarters: MM1's 4 block quarters (place_block_quarter) of
 * the block whose top-left is (bx, by), flying toward `right`, as kind `kind`
 * of weapon k with shot byte `shot`; returns how many were spawned */
int wpn1_guts_block(int x, int y, int *bx, int *by);
void wpn1_guts_take(int bx, int by);
int wpn1_quarters(int k, int kind, int bx, int by, int right, uint8_t shot);
int wpn1_guts_stage(void);                    /* 1 in Guts Man's stage (MM1 draws the blocks with palette 3 there) */
/* off the camera's screen (MM1's shots die there: reaction 1 / 4) */
static inline int wpn1_off(const Shot *o) { int x = wpx(o->x) - wpn_cam_x(), y = wpx(o->y); return x < 0 || x > 255 || y < 0 || y >= 0xF0; }
/* Skull Barrier vs an MM4 Robot Master's contact-only (class $D) object overlapping
 * the shot: its slot (-1 none); *destroy = 1 when MM4 deletes it with the barrier,
 * 0 when it only breaks the barrier */
int wpn4_barrier_boss_shot(const Shot *o, int *destroy);
/* MM4 shots that hit by themselves (Shot.nohit): every target overlapping the
 * shot gets one hit per shot / phase, remembered in the 2-byte mask at `mask`
 * (bit t - 8; clear it to allow new hits). Returns the targets hit now. */
static inline int wpn_hit_once(const Shot *o, uint8_t shot, uint16_t mask)
{
    int m = R(mask) | R(mask + 1) << 8, n = 0;
    for (int t = wpn_target(o, 0x15); t >= 0; t = wpn_target(o, t - 1)) {
        int b = t >= 8 ? t - 8 : 15;                  /* [B1b] t = 0: Mega Man in a foe call */
        if (m >> b & 1) continue;
        m |= 1 << b;
        n += wpn_hit(t, shot);
    }
    W(mask, m); W(mask + 1, m >> 8);
    return n;
}
static inline void wpn_mask_clear(uint16_t mask) { W(mask, 0); W(mask + 1, 0); }
/* MM4 weapons fire only when their whole cost is left */
static inline int wpn4_can_pay(int k, int cost) { return wpn_energy(k) >= cost; }
/* world x within the screen (+- margin) */
static inline int wpn_on_screen_x(int x, int margin) { int r = x - wpn_cam_x(); return r >= -margin && r < 256 + margin; }

/* MM5 helpers (mm6_wpn5_*.c) */
int wpn5_tbl(int id, int mm5_type);           /* MM5 table: bank id, $A800 + type (Beat: id $C); -1 no ROM */
const uint8_t *wpn5_rom(void);                /* the player's MM5 PRG + CHR (no header), NULL without */
/* one frame (anim) of weapon k's sprite kind as extra sprites at world (x, y), facing right or left (wpn_oam) */
void wpn_draw_frame(int k, int kind, int anim, int x, int y, int right);
/* mm6_enemies.c (worker F): MM5 object type in that slot, bosses included, -1 = none (weak stub in mm6_weapons.c) */
int mm6_enemies_mm5_type(int slot);
int mm6_weapons_mm5_damage(int mm5_type, uint8_t shot);
/* MM5's F:$F470: velocity for 16-direction angle a (0 up, clockwise, 22.5
 * degrees a step) with the magnitude table m[0..4] (1/256 px: sin 0..90
 * degrees); + = right / down */
static inline void wpn5_vel16(int a, const int m[5], int *vx, int *vy)
{
    a &= 15;
    int q = a & 3, s = a >> 2;              /* quadrant s: 0 up-right, 1 down-right, 2 down-left, 3 up-left */
    int x = m[q], y = m[4 - q];
    if (s == 0) { *vx = x; *vy = -y; } else if (s == 1) { *vx = y; *vy = x; }
    else if (s == 2) { *vx = -x; *vy = y; } else { *vx = -y; *vy = -x; }
}
/* MM5's F:$ED5B: the 16-direction angle from (0, 0) toward (dx, dy) (+ = right / down) */
static inline int wpn5_aim16(int dx, int dy)
{
    int best = 0; long bd = -(1L << 40);
    static const int m[5] = {0, 98, 181, 236, 256};
    for (int a = 0; a < 16; ++a) {
        int vx, vy;
        wpn5_vel16(a, m, &vx, &vy);
        long d = (long)vx * dx + (long)vy * dy;
        if (d > bd) { bd = d; best = a; }
    }
    return best;
}
/* per-weapon lookups (mm6_wpn_<boss>.c): NULL until implemented */
const WpnDef *mm6_wpn_heat(void);
const WpnDef *mm6_wpn_air(void);
const WpnDef *mm6_wpn_wood(void);
const WpnDef *mm6_wpn_bubble(void);
const WpnDef *mm6_wpn_quick(void);
const WpnDef *mm6_wpn_flash(void);
const WpnDef *mm6_wpn_metal(void);
const WpnDef *mm6_wpn_crash(void);
const WpnDef *mm6_wpn3_needle(void);
const WpnDef *mm6_wpn3_magnet(void);
const WpnDef *mm6_wpn3_gemini(void);
const WpnDef *mm6_wpn3_hard(void);
const WpnDef *mm6_wpn3_top(void);
const WpnDef *mm6_wpn3_snake(void);
const WpnDef *mm6_wpn3_spark(void);
const WpnDef *mm6_wpn3_shadow(void);
const WpnDef *mm6_wpn3_coil(void);
const WpnDef *mm6_wpn3_jet(void);
const WpnDef *mm6_wpn3_marine(void);
const WpnDef *mm6_wpn_item1(void);
const WpnDef *mm6_wpn_item2(void);
const WpnDef *mm6_wpn_item3(void);
const WpnDef *mm6_wpn4_flash(void);
const WpnDef *mm6_wpn4_rain(void);
const WpnDef *mm6_wpn4_drill(void);
const WpnDef *mm6_wpn4_pharaoh(void);
const WpnDef *mm6_wpn4_ring(void);
const WpnDef *mm6_wpn4_dust(void);
const WpnDef *mm6_wpn4_dive(void);
const WpnDef *mm6_wpn4_skull(void);
const WpnDef *mm6_wpn4_wire(void);
const WpnDef *mm6_wpn4_balloon(void);
const WpnDef *mm6_wpn5_gravity(void);
const WpnDef *mm6_wpn5_water(void);
const WpnDef *mm6_wpn5_stone(void);
const WpnDef *mm6_wpn5_gyro(void);
const WpnDef *mm6_wpn5_star(void);
const WpnDef *mm6_wpn5_charge(void);
const WpnDef *mm6_wpn5_napalm(void);
const WpnDef *mm6_wpn5_crystal(void);
const WpnDef *mm6_wpn5_arrow(void);
const WpnDef *mm6_wpn5_beat(void);
const WpnDef *mm6_wpn1_cutter(void);
const WpnDef *mm6_wpn1_arm(void);
const WpnDef *mm6_wpn1_ice(void);
const WpnDef *mm6_wpn1_bomb(void);
const WpnDef *mm6_wpn1_fire(void);
const WpnDef *mm6_wpn1_thunder(void);
const WpnDef *mm6_wpn1_magnet(void);
/* MM3: damage table value of weapon k (9-19; Rush = the buster's) against the
 * MM3 enemy of global id mm3_type (bank $0A by the enemy's routine): 0 = tink,
 * $58 = Spark Shock freeze; -1 when unknown. The enemy in a slot:
 * mm6_enemies_mm3_type(slot) (-1 = not an MM3 enemy; bosses excluded). */
int wpn3_damage(int k, int mm3_type);
void mm6_rush_draw(void);                     /* mm6_wpn3_marine.c, from the sprite draw (3F:E1DD) */
void mm6_rush_marine_rom(const uint8_t *mm3); /* the MM3 ROM for Marine's ridden tiles */
int mm6_enemies_mm3_type(int slot);
/* mm6_enemies.c (worker F): MM4 entity type in that slot, bosses included,
 * -1 = not an MM4 object (a weak -1 stub in mm6_weapons.c until it exists) */
int mm6_enemies_mm4_type(int slot);
#endif
