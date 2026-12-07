/* Robot Master weakness chart: every Robot Master is weak to one weapon of each
 * Mega Man game, MM1-MM6 (the MM1 picks become live with MM1's weapons 43-48,
 * which are numbered but not ownable yet). The pick from the boss's own game is its original weakness and keeps its
 * original damage (that game's tables, mm6_enemies.c / MM6's 31:9A45); the other
 * picks are themed on that original (fire bosses take water / ice, wind bosses heavy
 * or plant shields, ...) and do `dmg`: clearly more than the buster, less than the
 * original. Other weapons from another game do the buster's damage.
 *
 * Special picks: Time Stopper (no shots) drains a themed boss 1 HP per 60 frames
 * while it runs (Quick Man, its original, 1 per 30: mm6_wpn_flash.c); Flash Stopper
 * freezes a themed boss and its pellets do `dmg` (mm6_weapons.c). MM6's own bosses
 * read the damage of any crossover weapon (id E) from their table: the entry is
 * $E0 | damage, set from the selected weapon (mm6_weapons.c boss_tables). */
#include "mm6_weak.h"
#include "mm6_weapons.h"

typedef struct { uint8_t pick[6], dmg; } Weak;

/* MM1: 43 Cutter 44 Arm 45 Ice 46 Bomb 47 Fire 48 Thunder. MM2: 1 Atomic 2 Air 3 Leaf
 * 4 Bubble 5 Quick 6 Time 7 Metal 8 Crash. MM3: 9 Needle 10 Magnet 11 Gemini 12 Hard
 * 13 Top 14 Snake 15 Spark 16 Shadow. MM4: 23 Flash 24 Rain 25 Drill 26 Pharaoh
 * 27 Ring 28 Dust 29 Dive 30 Skull. MM5: 33 Gravity 34 Water 35 Stone 36 Gyro 37 Star
 * 38 Charge 39 Napalm 40 Crystal. MM6 (weapon id): 5 Yamato 6 Wind 7 Blizzard 8 Flame
 * 9 Plant A Knight B Tomahawk C Centaur. '*' = the original weakness.
 * Rows: crossover bosses 0-31 (MM2-MM5), 32-37 MM1 (Cut Ice Bomb Fire Elec Guts),
 * then MM6's own (MM6_WEAK_MM6 + MM6 boss index). */
static const Weak k_weak[MM6_WEAK_BOSSES] = {
    {{45,  4, 13, 24, 34, 0x7}, 4},   /* Heat     Ice *Bubble Top Rain Water Blizzard */
    {{44,  3, 14, 30, 37, 0x9}, 4},   /* Air      Arm *Leaf Snake Skull Star Plant */
    {{47,  1, 16, 26, 39, 0x8}, 4},   /* Wood     Fire *Atomic Shadow Pharaoh Napalm Flame */
    {{48,  7,  9, 27, 36, 0xB}, 3},   /* Bubble   Thunder *Metal Needle Ring Gyro Tomahawk */
    {{45,  6, 15, 23, 33, 0xC}, 4},   /* Quick    Ice *Time Spark Flash Gravity Centaur */
    {{43,  7, 12, 25, 35, 0x5}, 3},   /* Flash    Cutter *Metal Hard Drill Stone Yamato */
    {{43,  7, 10, 28, 33, 0xA}, 4},   /* Metal    Cutter *Metal Magnet Dust Gravity Knight */
    {{43,  2, 13, 24, 36, 0x6}, 4},   /* Crash    Cutter *Air Top Rain Gyro Wind */
    {{48,  1, 11, 26, 40, 0xC}, 4},   /* Needle   Thunder Atomic *Gemini Pharaoh Crystal Centaur */
    {{48,  7, 15, 27, 38, 0xB}, 4},   /* Magnet   Thunder Metal *Spark Ring Charge Tomahawk */
    {{46,  3, 14, 29, 38, 0x9}, 4},   /* Gemini   Bomb Leaf *Snake Dive Charge Plant */
    {{46,  1, 10, 25, 33, 0xA}, 3},   /* Hard     Bomb Atomic *Magnet Drill Gravity Knight */
    {{44,  6, 12, 29, 35, 0x5}, 4},   /* Top      Arm Time *Hard Dive Stone Yamato */
    {{45,  5,  9, 25, 40, 0x7}, 3},   /* Snake    Ice Quick *Needle Drill Crystal Blizzard */
    {{43,  4, 16, 24, 34, 0x8}, 3},   /* Spark    Cutter Bubble *Shadow Rain Water Flame */
    {{46,  2, 13, 27, 36, 0x6}, 4},   /* Shadow   Bomb Air *Top Ring Gyro Wind */
    {{45,  4,  9, 24, 34, 0x6}, 3},   /* Bright   Ice Bubble Needle *Rain Water Wind */
    {{46,  8,  9, 25, 39, 0x7}, 3},   /* Toad     Bomb Crash Needle *Drill Napalm Blizzard */
    {{46,  8, 10, 29, 35, 0x5}, 2},   /* Drill    Bomb Crash Magnet *Dive Stone Yamato */
    {{45,  6, 15, 23, 34, 0x7}, 2},   /* Pharaoh  Ice Time Spark *Flash Water Blizzard */
    {{47,  1, 11, 26, 39, 0x8}, 2},   /* Ring     Fire Atomic Gemini *Pharaoh Napalm Flame */
    {{43,  5, 16, 27, 36, 0xB}, 3},   /* Dust     Cutter Quick Shadow *Ring Gyro Tomahawk */
    {{48,  3, 10, 30, 37, 0x9}, 3},   /* Dive     Thunder Leaf Magnet *Skull Star Plant */
    {{44,  8, 12, 28, 35, 0xA}, 3},   /* Skull    Arm Crash Hard *Dust Stone Knight */
    {{48,  3, 10, 30, 37, 0x9}, 3},   /* Gravity  Thunder Leaf Magnet Skull *Star Plant */
    {{48,  7, 15, 30, 38, 0xA}, 3},   /* Wave     Thunder Metal Spark Skull *Charge Knight */
    {{46,  8, 12, 25, 39, 0x8}, 3},   /* Stone    Bomb Crash Hard Drill *Napalm Flame */
    {{44,  2, 10, 29, 33, 0x6}, 3},   /* Gyro     Arm Air Magnet Dive *Gravity Wind */
    {{45,  4, 13, 24, 34, 0x7}, 3},   /* Star     Ice Bubble Top Rain *Water Blizzard */
    {{44,  6, 12, 28, 35, 0xA}, 3},   /* Charge   Arm Time Hard Dust *Stone Knight */
    {{48,  4, 11, 23, 40, 0xC}, 2},   /* Napalm   Thunder Bubble Gemini Flash *Crystal Centaur */
    {{43,  5, 16, 27, 36, 0xB}, 3},   /* Crystal  Cutter Quick Shadow Ring *Gyro Tomahawk */
    {{44,  8, 12, 28, 35, 0xA}, 4},   /* Cut      *Arm Crash Hard Dust Stone Knight */
    {{48,  1, 15, 26, 39, 0x8}, 4},   /* Ice      *Thunder Atomic Spark Pharaoh Napalm Flame */
    {{47,  1, 15, 26, 39, 0x8}, 3},   /* Bomb     *Fire Atomic Spark Pharaoh Napalm Flame */
    {{45,  4, 13, 24, 34, 0x7}, 3},   /* Fire     *Ice Bubble Top Rain Water Blizzard */
    {{43,  7, 16, 27, 36, 0xB}, 4},   /* Elec     *Cutter Metal Shadow Ring Gyro Tomahawk */
    {{46,  8, 10, 25, 39, 0x5}, 4},   /* Guts     *Bomb Crash Magnet Drill Napalm Yamato */
    {{47,  1, 15, 26, 39, 0x8}, 3},   /* Blizzard Fire Atomic Spark Pharaoh Napalm *Flame */
    {{44,  3, 11, 26, 40, 0xC}, 3},   /* Wind     Arm Leaf Gemini Pharaoh Crystal *Centaur */
    {{47,  1, 16, 26, 38, 0x7}, 3},   /* Plant    Fire Atomic Shadow Pharaoh Charge *Blizzard */
    {{45,  2, 13, 24, 34, 0x6}, 3},   /* Flame    Ice Air Top Rain Water *Wind */
    {{43,  7, 16, 27, 40, 0xB}, 3},   /* Yamato   Cutter Metal Shadow Ring Crystal *Tomahawk */
    {{47,  3, 14, 30, 37, 0x9}, 3},   /* Tomahawk Fire Leaf Snake Skull Star *Plant */
    {{48,  5,  9, 25, 33, 0x5}, 3},   /* Knight   Thunder Quick Needle Drill Gravity *Yamato */
    {{44,  8, 12, 28, 35, 0xA}, 3},   /* Centaur  Arm Crash Hard Dust Stone *Knight */
};

/* the game (1-5) of crossover weapon k (Rush, items, Wire, Balloon, Arrow, Beat, Magnet Beam: 0) */
static int game_of(int k)
{
    return k >= 1 && k <= 8 ? 2 : k >= 9 && k <= 16 ? 3 : k >= 23 && k <= 30 ? 4 : k >= 33 && k <= 40 ? 5 :
           k >= 43 && k <= 48 ? 1 : 0;
}
static int own_game(int boss) { return boss < 32 ? 2 + boss / 8 : boss < MM6_WEAK_MM6 ? 1 : 6; }

int mm6_weak_pick(int boss, int g)
{
    return boss >= 0 && boss < MM6_WEAK_BOSSES && g >= 1 && g <= 6 ? k_weak[boss].pick[g - 1] : 0;
}

int mm6_weak_hit(int stage, uint8_t v)
{
    if (stage < 0 || stage >= MM6_WEAK_MM6) return -1;
    const Weak *b = &k_weak[stage];
    int w = v >> 4, own = own_game(stage);
    if (w == 0xE) {
        int k = mm6_weapons_selected(), g = game_of(k);
        return g && g != own && b->pick[g - 1] == k ? b->dmg : -1;
    }
    return w >= 5 && w <= 0xC && b->pick[5] == w ? b->dmg : -1;
}

uint8_t mm6_weak_mm6_entry(int row, int k)
{
    if (row < 0 || row > 7) return 0xE1;
    const Weak *b = &k_weak[MM6_WEAK_MM6 + row];
    int g = game_of(k);
    return (uint8_t)(0xE0 | (g && b->pick[g - 1] == k ? b->dmg : 1));
}

int mm6_weak_time_drain(int stage)
{
    if (stage < 0 || stage >= MM6_WEAK_MM6 || k_weak[stage].pick[1] != 6) return 0;
    return own_game(stage) == 2 ? 30 : 60;
}

int mm6_weak_flash_freezes(int stage)
{
    return stage >= 0 && stage < MM6_WEAK_MM6 && own_game(stage) != 4 && k_weak[stage].pick[3] == 23;
}
