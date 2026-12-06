/* Mega Man 2 Robot Master fights in the converted MM2 stages.
 *
 * MM6 runs the fight from the boss room's scroll config ($0A, 3F:F946):
 * music, walk-in, intro object $93 in slot 8 (drop, pose, HP fill), then
 * it waits for slot 8 to empty and does the victory, the defeat record
 * (3F:F4E7), the teleport and the weapon-get screen (3F:F6FB). See
 * tools/crossover/bosses/MM6_BOSS_NOTES.md. An MM2 stage plays in MM6's
 * stage 0 slot, whose defeat bit is Blizzard Man's: these hooks keep MM2
 * defeats in their own mask instead (MM3 stages 8-15: bits 8-15, MM4 stages
 * 16-23: bits 16-23, MM5 stages 24-31: bits 24-31) and show the boss's weapon
 * on the weapon-get screen. */
#include "mm6_bosses.h"
#include "mm6_crossover.h"
#include "mm6_weapons.h"
#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <string.h>

/* bit k: crossover boss k (MM2 heat..crash 0-7, MM3 needle..shadow 8-15,
 * MM4 bright toad drill pharaoh ring dust dive skull 16-23, MM5 gravity wave
 * stone gyro star charge napalm crystal 24-31) */
static uint32_t s_beaten;

/* The weapon boss k gives (mm6_weapons.c numbering), 0 = none yet.
 * MM2/MM3: weapon k + 1 (1-16; 17-19 Rush, 20-22 MM2 Items).
 * MM4 (k 16-23): weapon 23 + (k - 16) (Wire and Balloon come with the Dive
 * and Pharaoh stages, mm6_weapons.c owned_by). MM5 (k 24-31): weapon
 * 33 + (k - 24); Star gives Super Arrow (41) (Beat, 42: the letter plates). */
static int boss_weapon(int k)
{
    if (k >= 0 && k < 16) return k + 1;
    if (k >= 16 && k < 24) return MM6_WEAPONS_MM4_FIRST + (k - 16);
    if (k >= 24 && k < 32) return MM6_WEAPONS_MM5_FIRST + (k - 24);   /* MM5: weapons 33-40 */
    return 0;
}

static int mm2_stage(void) { return cyc_mod_peek(0x51) == 0 ? mm6_crossover_current() : -1; }
static uint16_t caller(const CycModRegs *r)   /* return address of the JSR that entered the hook */
{
    uint16_t lo = cyc_mod_peek((uint16_t)(0x100 + (uint8_t)(r->s + 1))), hi = cyc_mod_peek((uint16_t)(0x100 + (uint8_t)(r->s + 2)));
    return (uint16_t)((lo | hi << 8) + 1);
}

/* 3F:F4E7, after the boss: record the defeat ($0692 bit for stage slot 0). */
static int on_record(uint16_t addr)
{
    (void)addr;
    int k = mm2_stage();
    if (k < 0) return 0;
    s_beaten |= 1u << k;
    if (boss_weapon(k)) mm6_weapons_grant(boss_weapon(k));
    if (k == 8) mm6_weapons_grant(18);          /* MM3: Needle Man also gives Rush Jet */
    if (k == 15) mm6_weapons_grant(19);         /* Shadow Man gives Rush Marine */
    if (k == 28) mm6_weapons_grant(41);         /* MM5: Star Man also gives Super Arrow */
    cyc_mod_poke(0x06A5, 0);
    return 1;                                   /* RTS */
}
/* 3F:F523 (boss room, JSR at F94D) / 3F:F52F (stage load, JSR at CDFA), Y = stage:
 * C = 1 when that boss is beaten. Other callers (stage select) keep stock. */
static int on_beaten(uint16_t addr)
{
    int k = mm2_stage();
    CycModRegs r; cyc_mod_regs(&r);
    uint16_t from = caller(&r);
    if (k < 0 || r.y != 0 || !((addr == 0xF523 && from == 0xF950) || (addr == 0xF52F && from == 0xCDFD))) return 0;
    r.p = (uint8_t)((r.p & ~1u) | (s_beaten >> k & 1u));
    cyc_mod_set_regs(&r);
    return 1;
}
/* 3F:F6FB `JSR CB28 / $4A`: the weapon-get screen. For a crossover boss k it
 * shows weapon k + 1 (mm6_weapons.c); without the weapons it is skipped. */
static int on_weapon_get(uint16_t addr)
{
    (void)addr;
    int k = mm2_stage();
    if (k < 0) return 0;
    int w = boss_weapon(k);
    if (!w || !mm6_weapons_name(w)) return 1;                    /* no weapon (ROM missing, or MM4 for now) */
    mm6_weapons_get(w);
    return 0;
}

/* 3F:F9C6 (from F9A2, after the victory jingle): walks the player to x $80;
 * F9A5 then waits for Y >= $B4 (immediate at F9B1), MM6's boss floor. MM2 rooms have steps and
 * other floor heights, so the player teleports out where he stands (the $B4
 * is overridden to 0 in mm6_crossover.c). */
static int on_victory_walk(uint16_t addr)
{
    (void)addr;
    return mm2_stage() >= 0;
}

uint32_t mm6_bosses_beaten(void) { return s_beaten; }
void mm6_bosses_set_beaten(uint32_t mask) { s_beaten = mask; }

/* Savestate: the mask, 4 bytes (older states: 1 to 3). */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < 4) return -1;
    for (int i = 0; i < 4; ++i) out[i] = (uint8_t)(s_beaten >> (8 * i));
    return 4;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && len >= 1 && len <= 4); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    s_beaten = 0;
    for (int i = 0; i < len; ++i) s_beaten |= (uint32_t)in[i] << (8 * i);
    return 1;
}

void mm6_bosses_enable(int on)
{
    s_beaten = 0;
    nes_mod_set_function_hook_enabled("mm6.boss.record", on);
    nes_mod_set_function_hook_enabled("mm6.boss.beaten", on);
    nes_mod_set_function_hook_enabled("mm6.boss.beaten2", on);
    nes_mod_set_function_hook_enabled("mm6.boss.weapon-get", on);
    nes_mod_set_function_hook_enabled("mm6.boss.victory-walk", on);
}
void mm6_bosses_register(void)
{
    nes_mod_register_function_entry_plugin("mm6.boss.record", 0xF4E7, on_record);
    nes_mod_register_function_entry_plugin("mm6.boss.beaten", 0xF523, on_beaten);
    nes_mod_register_function_entry_plugin("mm6.boss.beaten2", 0xF52F, on_beaten);
    nes_mod_register_function_entry_plugin("mm6.boss.weapon-get", 0xF6FB, on_weapon_get);
    nes_mod_register_function_entry_plugin("mm6.boss.victory-walk", 0xF9C6, on_victory_walk);
    nes_mod_register_savestate_hook("mm6.bosses", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.bosses", ss_valid);
}
