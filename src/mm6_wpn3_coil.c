/* MM3's Rush (init_rush $D1A6, item_drop $86A4 / item_wait $871E bank $1C,
 * Rush handlers via $CCEF; MM3_WEAPONS.md "Rush") and Rush Coil. This file
 * holds the Rush object shared by Coil (k 17), Jet (18, mm6_wpn3_jet.c) and
 * Marine (19, mm6_wpn3_marine.c).
 *
 * Rush is a platform object of the weapon framework (mm6_weapons_ai.h): an
 * MM6 solid platform (class 5) in an enemy slot 8-$15, which MM6's player
 * collision (3F:ECC9 -> 38:8F96) tests, stopping Mega Man on it and leaving
 * $20 in its inbox $056C. Its AI (rush_platform) runs every frame in the
 * object loop, before Mega Man's turn. Opening the menu deletes him at once
 * (MM3: Start removes Rush); a weapon change can only happen there. State in
 * the slot: phase $060D, timer $0624, aux $03CE (Coil: bounced; Jet / Marine:
 * ridden), $03E5 = k, y speed $05DF/$05F6 (+ = down). W_MISC+0 is the
 * 30-frame drain counter, +1..+3 the Coil bounce; W_PLAT+0 = 1 while Mega Man
 * stands on Rush this frame (fire() reads it), W_PLAT+1 = Marine's ridden
 * tiles are loaded (mm6_wpn3_marine.c).
 *
 * Heights: the object sits DY = 1 px above MM3's Rush y and his sprites are
 * drawn 1 px lower (gen_weapon_data.py), so MM6's rest height on hitbox $4A
 * (12 + 4 - 1 = 15 above the object) is MM3's 14 above Rush; the floor probe
 * is MM3's y+12 = object y+13.
 *
 * - Summon (new B press, energy > 0, no Rush out): free, no pose, no sound.
 *   Rush appears at the top of the screen, x = Mega Man + $17 / - $18,
 *   falling at 0.33 px/f with MM3 gravity $55 (no clamp) and no collision
 *   until 16 px above Mega Man's y, then with the floor probe (y+12, x-7/0/+7).
 *   The fall uses MM6's teleport beam (frameset $66 of Mega Man's bank $20),
 *   the landing MM6's beam-in frames (frameset 5, 8 frames, for MM3's
 *   "wait for beam frame 4").
 * - Landed: a wall at x+-7 (or, for Marine, no water) beams him out;
 *   otherwise he waits 255 frames (blinking for the last $87) and beams out
 *   (beam frames, then rising with gravity until off the top).
 * - Solid only from above for a falling Mega Man (MM3's flag bit 0):
 *   wpn_plat_solid. Box half-size 12 x 4 (hitbox $4A): with Mega Man's 8 x 12
 *   that is MM3's width $14.
 * - Riding Jet / Marine: MM3 walks at 01.30 (MM6 01.4C) and jumps at 04.E5
 *   (MM6 05.34); fire() (38:856A, called by the move 38:86CE after the walk
 *   speed $ED/$EB and a new jump's $05C8/$05B1 are set, before gravity)
 *   changes MM6's values to MM3's: walk 01.30, jump FB.1C (MM6's jump-cut
 *   marker is the sub's $0C bits, so $1C, not $1B).
 * - B while Rush is out (or riding): MM6's own buster pellet (type 9, as
 *   38:8C9D does: x +-17, y -1, 4 px/f, class $11), at most 3 in slots 1-3;
 *   with pose and sound $23. Rush never hurts and cannot be hit.
 * - Coil: landing on him (handler $CE61) gives Mega Man y speed 06.EE up
 *   (MM6 $05C8/$05B1 = $F9.12) with MM3's force_full_jump (fire() keeps
 *   MM6's jump cut out by holding the speed's low nibble, see below), costs
 *   3 units, Rush shows his sprung frame, stops being solid and beams out
 *   after 60 frames: one bounce per summon. */
#include "mm6_weapons_ai.h"
#include "mm6_crossover.h"
#include "mm6_proto.h"
#include "mm6_world.h"
#include <stdlib.h>

enum {
    O_TYPE = 0x03A0, O_FLAGS = 0x03B7, O_DIR = 0x03CE, O_HP = 0x03E5, O_INDEX = 0x03FC, O_CONT_HI = 0x0413,
    O_CONT_LO = 0x042A, O_BANK = 0x0441, O_SPRBANK = 0x0458, O_XPAGE = 0x046F, O_X = 0x0486, O_XSUB = 0x049D,
    O_YPAGE = 0x04B4, O_Y = 0x04CB, O_YSUB = 0x04E2, O_ANIM_LEN = 0x04F9, O_ANIM_PAIR = 0x0510, O_ANIM_HI = 0x0527,
    O_ANIM_LO = 0x053E, O_ANIM_TIMER = 0x0555, O_INBOX = 0x056C, O_CLASS = 0x0583, O_HITBOX = 0x059A,
    O_VXSUB = 0x05B1, O_VX = 0x05C8, O_VYSUB = 0x05DF, O_VY = 0x05F6, O_PHASE = 0x060D, O_TIMER = 0x0624,
};
/* the player's y speed is $05C8 (px) / $05B1 (sub), + = down (38:86D5) */
#define P_VY 0x05C8
#define P_VYSUB 0x05B1
#define FOOT 13                            /* floor probe: MM3's y+12, the object is 1 px higher */
#define MM6_BANK 0x20                      /* Mega Man's sprite bank: beam framesets */
#define FS_BEAM 0x66
#define FS_BEAM_IN 0x05
enum { DROP, FALL, LAND, WAIT, RIDE, OUT, RISE };
#define DRAIN (W_MISC + 0)
#define BOOST_LO (W_MISC + 1)
#define BOOST_HI (W_MISC + 2)
#define BOOST_ON (W_MISC + 3)
#define ON_RUSH (W_PLAT + 0)

void mm6_rush_jet_ride(int s, int on);
void mm6_rush_marine_ride(int s, int on);
int mm6_rush_marine_mounted(void);

/* ---- helpers shared with jet / marine ------------------------------------ */
int mm6_rush_tile(int x, int y)                            /* 0 air, 1 solid, 8 water, ... */
{
    int stage = mm6_crossover_current();
    if (stage >= 0 && R(0x51) == 0) return mm6_crossover_mm2_tile(stage, x, y);
    Mm6WorldTile t;
    if (y < 0 || y > 255 || !mm6_world_tile(x, y, &t)) return 0;
    return t.flags >> 4;
}
int mm6_rush_x(int s) { return R(O_XPAGE + s) << 8 | R(O_X + s); }
int32_t mm6_rush_y(int s) { return (int32_t)(int8_t)R(O_YPAGE + s) * 65536 + (R(O_Y + s) << 8 | R(O_YSUB + s)); }
void mm6_rush_set_x(int s, int x) { W(O_XPAGE + s, x >> 8); W(O_X + s, x); }
void mm6_rush_set_y(int s, int32_t y) { W(O_YPAGE + s, (uint8_t)(y >> 16)); W(O_Y + s, (uint8_t)(y >> 8)); W(O_YSUB + s, (uint8_t)y); }
int32_t mm6_rush_player_y(void) { return (int32_t)(int8_t)R(0x04B4) * 65536 + (R(0x04CB) << 8 | R(0x04E2)); }
void mm6_rush_set_player_y(int32_t y) { W(0x04B4, (uint8_t)(y >> 16)); W(0x04CB, (uint8_t)(y >> 8)); W(0x04E2, (uint8_t)y); }
/* floor under Rush's probe (MM3: y+12 at x-7, x, x+7) */
int mm6_rush_floor(int x, int y)
{
    return wpn_solid(x - 7, y + FOOT) || wpn_solid(x, y + FOOT) || wpn_solid(x + 7, y + FOOT);
}
/* object y standing on the floor found by the probe at y */
int mm6_rush_land_y(int y) { return ((y + FOOT) & ~15) - FOOT; }
/* drain 1 unit every 30 calls (MM3 weapon_framerate $1E); 1 = empty now */
int mm6_rush_drain(int k)
{
    int c = R(DRAIN) + 1;
    if (c >= 30) { c = 0; wpn_use(k, 1); }
    W(DRAIN, c);
    return wpn_energy(k) <= 0;
}

static void set_fs(int s, unsigned sprbank, unsigned phys, int fs)
{
    unsigned lo = mm6_controls_prg(phys, 0x8600 + fs), hi = mm6_controls_prg(phys, 0x8700 + fs), p = lo | hi << 8;
    if (R(O_SPRBANK + s) == sprbank && R(O_ANIM_LO + s) == lo && R(O_ANIM_HI + s) == hi) return;
    W(O_SPRBANK + s, sprbank); W(O_ANIM_PAIR + s, 0xFE); W(O_ANIM_LO + s, lo); W(O_ANIM_HI + s, hi);
    W(O_ANIM_LEN + s, mm6_controls_prg(p < 0xA000 ? phys : phys + 1, p) & 0x7F); W(O_ANIM_TIMER + s, 1);
}
/* Rush's own frame (MM3 anim of his kind, index anim) */
void mm6_rush_frame(int s, int k, int anim) { wpn_plat_frame(s, k, 0, anim); }

static int find_rush(void)
{
    for (int k = 17; k <= 19; ++k) { int s = wpn_plat_find(k, 0); if (s >= 0) return s; }
    return -1;
}
static void kill(int s) { wpn_plat_kill(s); }
static void beam_out(int s)
{
    W(O_PHASE + s, OUT); W(O_TIMER + s, 8); W(O_CLASS + s, 0);
    W(O_VY + s, 0); W(O_VYSUB + s, 0);
    set_fs(s, MM6_BANK, MM6_BANK, FS_BEAM_IN);
}
void mm6_rush_beam_out(int s) { beam_out(s); }

/* ---- summon / buster ------------------------------------------------------ */
static int summon(int k)
{
    int x, y, face = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_plat_spawn(k, x + (face ? 0x17 : -0x18), 0, face);
    if (s < 0) return 0;
    W(O_VYSUB + s, 0x55); W(O_VY + s, 0);                       /* MM3 FF.AB (+ = up) */
    W(O_PHASE + s, DROP);
    set_fs(s, MM6_BANK, MM6_BANK, FS_BEAM);
    W(DRAIN, 0); W(BOOST_ON, 0); W(ON_RUSH, 0);
    return 1;
}
/* MM6's buster pellet, set up as its init 38:8C9D + 8C43 would, entering its
 * move loop 38:8CA3 (moves by $05C8, hit test 8FDF, deleted off screen) */
static int buster(void)
{
    int s = -1;
    for (int t = 3; t >= 1; --t) if (!R(O_TYPE + t)) { s = t; break; }     /* 3F:E510 */
    if (s < 0) return 0;
    int x, y, face = wpn_player_right();
    wpn_player_pos(&x, &y);
    static const uint16_t clr[] = {O_VYSUB, O_VY, O_PHASE, O_TIMER, O_INBOX, O_XSUB, O_YSUB, O_YPAGE};
    for (unsigned i = 0; i < sizeof clr / sizeof clr[0]; ++i) W(clr[i] + s, 0);
    W(O_TYPE + s, 0x09); W(O_BANK + s, 0x38); W(O_CONT_LO + s, 0xA3); W(O_CONT_HI + s, 0x8C);
    W(O_INDEX + s, 0xFF); W(O_HP + s, 1); W(O_CLASS + s, 0x11); W(O_HITBOX + s, 0x14);
    W(O_FLAGS + s, R(O_FLAGS) & 0xDE); W(O_DIR + s, face ? 1 : 2);
    W(O_VX + s, face ? 4 : 0xFC); W(O_VXSUB + s, R(0x40));
    W(O_XPAGE + s, (x + (face ? 17 : -17)) >> 8); W(O_X + s, x + (face ? 17 : -17)); W(O_Y + s, y - 1);
    W(O_ANIM_LO + s, 0); W(O_ANIM_HI + s, 0);
    set_fs(s, MM6_BANK, MM6_BANK, 0x10);
    return 1;
}
/* MM3's walk and jump while riding (see the top) */
static void ride_speeds(int k)
{
    if (!(k == 18 ? R(ON_RUSH) && wpn_plat_find(18, 0) >= 0 : k == 19 && mm6_rush_marine_mounted())) return;
    if (R(0xED) == 0x01 && R(0xEB) == 0x4C) W(0xEB, 0x30);       /* 01.4C -> 01.30 */
    else if (R(0xED) == 0xFE && R(0xEB) == 0xB4) W(0xEB, 0xD0);  /* -01.4C -> -01.30 */
    if ((R(P_VY) == 0xFA || R(P_VY) == 0xFB) && R(P_VYSUB) == 0xCC) { W(P_VY, 0xFB); W(P_VYSUB, 0x1C); }
}
/* fire() of all three Rush weapons */
int mm6_rush_fire(int k)
{
    ride_speeds(k);
    /* Coil bounce: MM6 rewrites the sub speed ($CC at 38:80EA) and cuts a jump
     * whose sub has bits $0C set when A is up; MM3 forces the full jump. The
     * expected speed is kept here (fire runs at 38:86D2, before gravity). */
    if (R(BOOST_ON)) {
        int v = (int16_t)(R(BOOST_LO) | R(BOOST_HI) << 8);
        if (v >= 0 || R(P_VY) != (uint8_t)(v >> 8)) W(BOOST_ON, 0);
        else { W(P_VYSUB, v); v += 0x40; W(BOOST_LO, v); W(BOOST_HI, v >> 8); }
    }
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) <= 0 || !wpn_can_shoot()) return 0;
    if (find_rush() < 0) { summon(k); return 0; }                 /* no pose, no sound */
    return buster();
}

/* ---- the object (platform(), every frame) ---------------------------------- */
static void blink(int s, int t) { W(O_FLAGS + s, (R(O_FLAGS + s) & ~1) | (t < 0x88 && (t & 4) ? 1 : 0)); }
static void coil_wait(int s, int on)
{
    if (on && !R(O_DIR + s)) {                                  /* handler $CE61 */
        W(P_VY, 0xF9); W(P_VYSUB, 0x12);                        /* 06.EE up */
        W(BOOST_LO, 0x12); W(BOOST_HI, 0xF9); W(BOOST_ON, 1);
        W(O_DIR + s, 1); W(O_TIMER + s, 60);
        wpn_use(17, 3);
    }
    mm6_rush_frame(s, 17, R(O_DIR + s) ? 1 : 0);
}
static void update(int s)
{
    int k = R(O_HP + s);
    W(ON_RUSH, 0);
    if (k < 17 || k > 19 || R(0x0699) != 0x27 + k) { kill(s); return; }
    int x = mm6_rush_x(s), cam = R(0x57) << 8 | R(0x56);
    if (x - cam < 4 || x - cam > 255) { kill(s); return; }      /* as 3F:E485 */
    int32_t y = mm6_rush_y(s);
    int vy = (int16_t)(R(O_VYSUB + s) | R(O_VY + s) << 8);
    int px, py;
    wpn_player_pos(&px, &py);
    py = (int)(mm6_rush_player_y() >> 8);
    int in = R(O_INBOX + s);
    W(O_INBOX + s, 0);
    int on = in == 0x20 && py < (int)(y >> 8);
    int my = (int)(y >> 8) + 1;                                 /* MM3's y of Rush */
    int phase = R(O_PHASE + s), t = R(O_TIMER + s);
    switch (phase) {
    case DROP:                                                  /* state 0: no collision */
        y += vy; vy += 0x55;
        if (my + 16 < py) break;
        phase = FALL;
        /* fall through: MM3 runs state 1 in the same frame */
    case FALL:
        y += vy; vy += 0x55;
        if (mm6_rush_floor(x, (int)(y >> 8))) {
            y = (int32_t)mm6_rush_land_y((int)(y >> 8)) << 8;
            vy = 0x55;
            phase = LAND; t = 8;
            set_fs(s, MM6_BANK, MM6_BANK, FS_BEAM_IN);
        }
        break;
    case LAND:
        if (--t > 0) break;
        {
            int face = (R(O_FLAGS + s) & 0x40) != 0, yy = (int)(y >> 8) + 1;
            if (wpn_solid(x + (face ? 7 : -7), yy) || (k == 19 && mm6_rush_tile(x, yy) != 8)) {
                W(O_VY + s, 0); W(O_VYSUB + s, 0); mm6_rush_set_y(s, y);
                beam_out(s);
                return;
            }
        }
        phase = WAIT; t = 0;
        mm6_rush_frame(s, k, 0);
        break;
    case WAIT:
        if (k == 17) coil_wait(s, on);
        else if (on) { phase = RIDE; W(O_DIR + s, k == 18); W(DRAIN, 0); }   /* Marine: 0 = mount next */
        else mm6_rush_frame(s, k, 0);
        if (phase == WAIT) {
            t = R(O_TIMER + s);                                 /* coil_wait may have set it */
            t = (t - 1) & 0xFF;
            if (!t) { mm6_rush_set_y(s, y); beam_out(s); return; }
            blink(s, t);
        }
        break;
    case OUT:
        W(O_FLAGS + s, R(O_FLAGS + s) & ~1);
        if (--t > 0) break;
        phase = RISE; vy = 0;
        set_fs(s, MM6_BANK, MM6_BANK, FS_BEAM);
        break;
    case RISE:                                                  /* accelerating up */
        vy -= 0x55; y += vy;
        if (y < 0) { kill(s); return; }
        break;
    }
    mm6_rush_set_y(s, y);
    W(O_VYSUB + s, vy); W(O_VY + s, vy >> 8);
    W(O_PHASE + s, phase); W(O_TIMER + s, t);
    if (phase == RIDE) {
        W(O_FLAGS + s, R(O_FLAGS + s) & ~1);
        W(ON_RUSH, on);
        if (k == 18) mm6_rush_jet_ride(s, on); else mm6_rush_marine_ride(s, on);
        if (R(O_TYPE + s) != 0x81) { W(ON_RUSH, 0); return; }
    }
    /* one-way platform: solid for a Mega Man above him and not rising */
    wpn_plat_solid(s, (phase == WAIT && !(k == 17 && R(O_DIR + s))) || phase == RIDE);
}
/* platform() of all three Rush weapons */
void mm6_rush_platform(int s) { update(s); }
static int fire(int k) { return mm6_rush_fire(k); }
static void shot(Shot *o) { o->fate = 2; }
static const WpnDef k_def = {fire, shot, 0, mm6_rush_platform};
const WpnDef *mm6_wpn3_coil(void) { return &k_def; }
