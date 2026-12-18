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

/* [A] MM2's Wily Castle bosses (boss_id 8-13: Mecha Dragon, Picopico-kun, Guts-Dozer, Boobeam
 * Trap, Wily Machine 2, Alien), the same idea: the MM2 column is the original (MM2's own tables,
 * read at run time, keep their damage: mm6_boss2w.c b2w_hits / b2w_part_themed), the other five
 * are themed on what the boss is and on that original. `dmg` is the chart's themed damage to the
 * boss bar; mm6_boss2w.c keeps it above the buster and below the boss's best MM2 entry. */
static const Weak k_fort[6] = {
    {{45,  1, 13, 24, 34, 0x7}, 3},   /* Mecha Dragon  Ice *Atomic Top Rain Water Blizzard (fire breather) */
    {{46,  1, 12, 25, 35, 0xA}, 0},   /* Picopico-kun  Bomb *Atomic/Bubble Hard Drill Stone Knight (blocks: hits, b2w_part_themed) */
    {{46,  1, 10, 25, 39, 0x5}, 4},   /* Guts-Dozer    Bomb *Atomic Magnet Drill Napalm Yamato (tank) */
    {{46,  8, 14, 25, 39, 0xA}, 0},   /* Boobeam Trap  Bomb *Crash Snake Drill Napalm Knight (turrets in a wall: hits) */
    {{48,  1, 15, 26, 39, 0x8}, 4},   /* Wily Machine  Thunder *Atomic Spark Pharaoh Napalm Flame (machine) */
    {{45,  4, 11, 24, 40, 0x7}, 1},   /* Alien         Ice *Bubble Gemini Rain Crystal Blizzard (hologram) */
};
int mm6_weak_fortress_pick(int boss_id, int g)
{
    return boss_id >= 8 && boss_id <= 13 && g >= 1 && g <= 6 ? k_fort[boss_id - 8].pick[g - 1] : 0;
}
int mm6_weak_fortress_dmg(int boss_id) { return boss_id >= 8 && boss_id <= 13 ? k_fort[boss_id - 8].dmg : 0; }
int mm6_weak_fortress_hit(int boss_id, uint8_t v)
{
    if (boss_id < 8 || boss_id > 13) return 0;
    const Weak *b = &k_fort[boss_id - 8];
    int w = v >> 4;
    if (w == 0xE) {
        int k = mm6_weapons_selected(), g = game_of(k);
        /* Boobeam Trap: every explosive weapon (user, 2026-12-15): MM4's Dive Missile (29) as
         * well as the chart's Drill Bomb; Hyper Bomb, Crash Bomber, Napalm Bomb are its picks */
        if (boss_id == 11 && k == 29) return 1;
        return g && g != 2 && b->pick[g - 1] == k;
    }
    return w >= 5 && w <= 0xC && b->pick[5] == w;
}

/* [W3a] Mega Man 3's endgame bosses (mm6_boss3w.h B3W_*: 0-7 the Doc Robots by MM3 type - $68, rows for
 * D3 to fill; 8-13 the castle), the same idea as MM2's castle: the MM3 column is the original (MM3's
 * bank $0A rows, read at run time, keep their damage: mm6_boss3w.c b3w_shot_dmg), the other five are
 * themed picks (MM3_ENDGAME_BOSSES.md 6.1, pending the user's approval); `dmg` is kept above the
 * routine's buster entry and below its best MM3 entry. Kamegoro's picks act on the turtles (hp 3:
 * one hit), as Picopico-kun's on its robots. */
static const Weak k_mm3x[14] = {
    /* [D3] Doc Robots (by MM3 type - $68): the mimicked MM2 Robot Master's row, MM3 column = the Doc's best
     * MM3 weapon (MM3's rows, kept), MM2 column = that master's own MM2 weakness; no Time / Flash Stopper
     * (Doc Quick: Crash Bomber and Dive Missile instead) */
    [0]  = {{43,  7,  9, 25, 35, 0x5}, 3},   /* Doc Flash   Cutter Metal *Needle/Gemini Drill Stone Yamato */
    [1]  = {{48,  7, 15, 27, 36, 0xB}, 3},   /* Doc Bubble  Thunder Metal *Spark/Shadow Ring Gyro Tomahawk */
    [2]  = {{45,  8, 11, 29, 33, 0xC}, 3},   /* Doc Quick   Ice Crash *Gemini/Snake Dive Gravity Centaur */
    [3]  = {{47,  1,  9, 26, 39, 0x8}, 3},   /* Doc Wood    Fire Atomic *Needle/Snake Pharaoh Napalm Flame */
    [4]  = {{43,  2, 12, 24, 36, 0x6}, 4},   /* Doc Crash   Cutter Air *Hard Rain Gyro Wind */
    [5]  = {{44,  3, 10, 30, 37, 0x9}, 3},   /* Doc Air     Arm Leaf *Magnet/Spark Skull Star Plant */
    [6]  = {{43,  7, 10, 28, 33, 0xA}, 3},   /* Doc Metal   Cutter Metal *Magnet/Hard Dust Gravity Knight */
    [7]  = {{45,  4, 13, 24, 34, 0x7}, 4},   /* Doc Heat    Ice Bubble *Top Rain Water Blizzard */
    [8]  = {{48,  8, 12, 25, 35, 0xA}, 3},   /* Kamegoro Maker   Thunder Crash *Hard/Top/Snake Drill Stone Knight (turtles in water) */
    [9]  = {{48,  8, 12, 28, 35, 0xA}, 3},   /* Yellow Devil MK-II Thunder Crash *Hard Dust Stone Knight (blocks) */
    [10] = {{48,  5, 13, 29, 40, 0xC}, 4},   /* Holograph        Thunder Quick *Top/Snake Dive Crystal Centaur (copies) */
    [11] = {{48,  1, 12, 26, 39, 0x8}, 4},   /* Wily Machine 3   Thunder Atomic *Hard Pharaoh Napalm Flame */
    [12] = {{44,  8, 12, 25, 35, 0xA}, 2},   /* Gamma phase 1    Arm Crash *Hard Drill Stone Knight */
    [13] = {{43,  3, 13, 30, 37, 0x9}, 1},   /* Gamma phase 2    Cutter Leaf *Top/Snake Skull Star Plant (contact; Charge Kick cannot reach the head) */
};
int mm6_weak_mm3x_pick(int boss, int g)
{
    return boss >= 0 && boss < 14 && g >= 1 && g <= 6 ? k_mm3x[boss].pick[g - 1] : 0;
}
int mm6_weak_mm3x_dmg(int boss) { return boss >= 0 && boss < 14 ? k_mm3x[boss].dmg : 0; }
int mm6_weak_mm3x_hit(int boss, uint8_t v)
{
    if (boss < 0 || boss >= 14) return 0;
    const Weak *b = &k_mm3x[boss];
    int w = v >> 4;
    if (w == 0xE) {
        int k = mm6_weapons_selected(), g = game_of(k);
        return g && g != 3 && b->pick[g - 1] == k;
    }
    return w >= 5 && w <= 0xC && b->pick[5] == w;
}

/* [K4a] Mega Man 4's endgame bosses (mm6_boss4w.h B4W_*: 0 Mothraya, 1 Square Machine, 2 Cockroach Twin,
 * 3 Cossack Catcher, 4 Metall Daddy, 5 Tako Trash, 6 / 7 Wily Machine 4 phase 1 / 2, 8 Wily Capsule), the
 * same idea as MM3's castle: the MM4 column is the first bold (best) MM4 weapon; every MM4 weapon keeps
 * MM4's own damage (bank ($20|w) $B700 rows, read at run time: mm6_boss4w.c b4w_shot_dmg). The other five
 * are themed picks (MM4_ENDGAME_BOSSES.md 6.1, approved by the user 2026-12-12); `dmg` is kept above the
 * target's buster entry and below its best MM4 entry (b4w_shot_dmg). Each boss worker checks its row
 * reaches the weak point in the room and reports a swap. */
static const Weak k_mm4x[9] = {
    [0] = {{48, 7, 16, 27, 36, 0xB}, 3},   /* Mothraya         Thunder Metal Shadow *Ring Gyro Tomahawk */
    [1] = {{46, 8, 12, 28, 35, 0xA}, 3},   /* Square Machine   Bomb Crash Hard *Dust Stone Knight */
    [2] = {{48, 7, 14, 27, 40, 0xB}, 2},   /* Cockroach Twin   Thunder Metal Snake *Ring/Drill Crystal Tomahawk */
    [3] = {{48, 7, 10, 28, 35, 0xA}, 2},   /* Cossack Catcher  Thunder Metal Magnet *Dust Stone Knight */
    [4] = {{46, 8, 12, 27, 35, 0x5}, 2},   /* Metall Daddy     Bomb Crash Hard *Ring/Dust Stone Yamato */
    [5] = {{48, 7, 15, 27, 36, 0xB}, 3},   /* Tako Trash       Thunder Metal Spark *Ring Gyro Tomahawk */
    [6] = {{48, 5, 16, 27, 36, 0xB}, 2},   /* Wily Machine 4-1 Thunder Quick Shadow *Ring Gyro Tomahawk */
    [7] = {{46, 8, 10, 25, 35, 0xA}, 3},   /* Wily Machine 4-2 Bomb Crash Magnet *Drill Stone Knight */
    [8] = {{48, 1, 11, 26, 40, 0xC}, 1},   /* Wily Capsule     Thunder Atomic Gemini *Pharaoh Crystal Centaur */
};
int mm6_weak_mm4x_pick(int boss, int g)
{
    return boss >= 0 && boss < 9 && g >= 1 && g <= 6 ? k_mm4x[boss].pick[g - 1] : 0;
}
int mm6_weak_mm4x_dmg(int boss) { return boss >= 0 && boss < 9 ? k_mm4x[boss].dmg : 0; }
int mm6_weak_mm4x_hit(int boss, uint8_t v)
{
    if (boss < 0 || boss >= 9) return 0;
    const Weak *b = &k_mm4x[boss];
    int w = v >> 4;
    if (w == 0xE) {
        int k = mm6_weapons_selected(), g = game_of(k);
        return g && g != 4 && b->pick[g - 1] == k;
    }
    return w >= 5 && w <= 0xC && b->pick[5] == w;
}

/* [B1a] Mega Man 1's Wily castle bosses (mm6_boss1w.h B1W_*: 0 Yellow Devil, 1 Copy Robot, 2 CWU-01P's
 * bubbles, 3 / 4 Wily Machine 1 phase 1 / 2), the same idea as MM4's castle: the MM1 column is the first bold
 * (best) MM1 weapon (0 = none: phase 2's row is flat); every MM1 weapon keeps MM1's own damage (F:$FDEE +
 * mode * 8 rows, CWU's bubbles the type-$3A enemy rows, read at run time: mm6_boss1w.c b1w_shot_dmg /
 * b1w_enemy_dmg). The other five are themed picks (MM1_WILY_BOSSES.md 6.1, approved by the user 2026-12-12,
 * with 2 for the Wily Machine phase-2 picks); `dmg` is kept above the target's buster entry and below its best
 * MM1 entry (phase 2: the user's exception, 2). Each boss worker checks its row reaches the weak point. */
static const Weak k_mm1x[5] = {
    [0] = {{48, 8, 12, 28, 35, 0xA}, 3},   /* Yellow Devil    *Thunder Crash Hard Dust Stone Knight (blocks; eye) */
    [1] = {{46, 5, 14, 29, 40, 0xC}, 2},   /* Copy Robot      *Bomb/Fire/Thunder Quick Snake Dive Crystal Centaur */
    [2] = {{44, 7,  9, 27, 36, 0x5}, 10},  /* CWU-01P bubble  *Arm Metal Needle Ring Gyro Yamato (sharp things) */
    [3] = {{47, 1, 15, 26, 35, 0x8}, 3},   /* Wily Machine 1-1 *Fire Atomic Spark Pharaoh Stone Flame */
    [4] = {{ 0, 7, 10, 29, 36, 0xA}, 2},   /* Wily Machine 1-2 (flat) Metal Magnet Dive Gyro Knight */
};
int mm6_weak_mm1x_pick(int boss, int g)
{
    return boss >= 0 && boss < 5 && g >= 1 && g <= 6 ? k_mm1x[boss].pick[g - 1] : 0;
}
int mm6_weak_mm1x_dmg(int boss) { return boss >= 0 && boss < 5 ? k_mm1x[boss].dmg : 0; }
int mm6_weak_mm1x_hit(int boss, uint8_t v)
{
    if (boss < 0 || boss >= 5) return 0;
    const Weak *b = &k_mm1x[boss];
    int w = v >> 4;
    if (w == 0xE) {
        int k = mm6_weapons_selected(), g = game_of(k);
        return g && g != 1 && b->pick[g - 1] == k;
    }
    return w >= 5 && w <= 0xC && b->pick[5] == w;
}

/* [D5a] Mega Man 5's endgame bosses (mm6_boss5w.h B5W_*: 0-3 Dark Man 1-4, 4 Big Pets, 5 Circring Q9, 6 Wily
 * Press, 7 Wily Machine 5, 8 Wily Capsule), the same idea as MM4's castle: the MM5 column is the first bold
 * (best) MM5 weapon (Beat 42 / Super Arrow 41 are MM5 weapons too); every MM5 weapon keeps MM5's own damage
 * (bank w $A800 rows, Beat bank $0C, read at run time: mm6_boss5w.c b5w_shot_dmg). The other five are themed
 * picks (MM5_ENDGAME_BOSSES.md 6.1, approved by the user 2026-12-17); `dmg` is kept above the target's buster
 * entry and below its best MM5 entry (the capsule: no room, so it equals the best, 2). Each boss worker checks
 * its row reaches the weak point in the room and reports a swap. */
static const Weak k_mm5x[9] = {
    [0] = {{45, 4, 11, 24, 34, 0x7}, 2},   /* Dark Man 1     Ice Bubble Gemini Rain *Water/Beat Blizzard */
    [1] = {{47, 7, 10, 29, 42, 0xB}, 2},   /* Dark Man 2     Fire Metal Magnet Dive *Beat Tomahawk ([final] Fire Storm for Hyper Bomb: its fuse rarely met him, the user asked for a reliable pick) */
    [2] = {{43, 2, 16, 27, 42, 0x6}, 2},   /* Dark Man 3     Cutter Air Shadow Ring *Beat Wind */
    [3] = {{46, 8, 12, 28, 42, 0xA}, 2},   /* Dark Man 4     Bomb Crash Hard Dust *Beat Knight */
    [4] = {{48, 7, 11, 26, 40, 0xC}, 3},   /* Big Pets       Thunder Metal Gemini Pharaoh *Crystal Centaur */
    [5] = {{43, 2, 10, 27, 36, 0xB}, 3},   /* Circring Q9    Cutter Air Magnet Ring *Gyro Tomahawk */
    [6] = {{48, 7, 10, 26, 37, 0xB}, 3},   /* Wily Press     Thunder Metal Magnet Pharaoh *Star Tomahawk ([G3] Magnet for Hard Knuckle: the fist never reached the head) */
    [7] = {{43, 7,  9, 29, 41, 0x5}, 3},   /* Wily Machine 5 Cutter Metal Needle Dive *Arrow Yamato */
    [8] = {{48, 7, 10, 29, 42, 0xC}, 2},   /* Wily Capsule   Thunder Metal Magnet Dive *Beat Centaur */
};
int mm6_weak_mm5x_pick(int boss, int g)
{
    return boss >= 0 && boss < 9 && g >= 1 && g <= 6 ? k_mm5x[boss].pick[g - 1] : 0;
}
int mm6_weak_mm5x_dmg(int boss) { return boss >= 0 && boss < 9 ? k_mm5x[boss].dmg : 0; }
int mm6_weak_mm5x_hit(int boss, uint8_t v)
{
    if (boss < 0 || boss >= 9) return 0;
    const Weak *b = &k_mm5x[boss];
    int w = v >> 4;
    if (w == 0xE) {
        int k = mm6_weapons_selected(), g = game_of(k);
        return g && g != 5 && b->pick[g - 1] == k;
    }
    return w >= 5 && w <= 0xC && b->pick[5] == w;
}
