/* MM2 Wily fortress bosses: the kinds built from the MM2 PRG, and what the boss files share
 * (mm6_boss2w.h). */
#include "mm6_boss2w.h"
#include "mm6_crossover.h"
#include "mm6_layer4.h"
#include "mm6_music.h"
#include "mm6_weapons.h"
#include "mm6_weak.h"
#include "mm6_enemies.h"
#include "cyc_core.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- kinds ---------------------------------------------------------------
 * type, sprite table (1: the enemy tables, 0: the boss slot's), its index, hit box (0 = MM2's
 * contact ranges: bank $0F $D4E4 / $D584 by $D981 + type, less the player's half size) */
typedef struct { uint8_t type, wpn, spr, hw, hh; const char *name; } Def;
static const Def k_defs[] = {
    {0x63, 1, 0x63, 32, 16, "Wily block"},  {0x64, 1, 0x64, 16, 16, "Dragon room controller"},
    {0x65, 1, 0x65, 0, 0, "Mecha Dragon body"}, {0x66, 1, 0x66, 0, 0, "Mecha Dragon tail"},
    {0x67, 1, 0x67, 16, 16, "Mecha Dragon part"}, {0x68, 1, 0x68, 0, 0, "Mecha Dragon breath"},
    {0x69, 1, 0x69, 32, 24, "Guts-Dozer turret"}, {0x6A, 1, 0x6A, 0, 0, "Picopico-kun"},
    {0x71, 1, 0x71, 24, 32, "Big Fish"},
    {B2W_DRAGON, 0, 0x70, 32, 48, "Mecha Dragon"}, {B2W_PICO, 0, 0x50, 16, 16, "Picopico-kun"},
    {B2W_GUTS, 0, 0x71, 32, 32, "Guts-Dozer"},
    /* [A] Wily 4 / Wily 6 (mm6_boss2w_boobeam.c, mm6_boss2w_alien.c, mm6_enemies2w_drip.c); the
     * Alien's other boss sprites and the weapon-slot presets of its scenes are kinds of their own
     * (pseudo types B2W_A_*, shown by mm6_boss2w_alien.c's form objects) */
    {0x6D, 1, 0x6D, 0, 0, "Boobeam turret"}, {0x6E, 1, 0x6E, 0, 0, "Boobeam shot"},
    {0x6F, 1, 0x6F, 0, 0, "Alien shot"}, {0x72, 1, 0x72, 0, 0, "Dripper"}, {0x73, 1, 0x73, 0, 0, "Dripper"},
    {0x74, 1, 0x74, 0, 0, "Drip"},
    {B2W_BOOBEAM, 1, 0x6D, 8, 8, "Boobeam Trap"}, {B2W_ALIEN, 0, 0x77, 24, 24, "Alien"},
    {B2W_A_APPEAR, 0, 0x75, 16, 16, "Alien (appearing)"}, {B2W_A_FORM, 0, 0x76, 16, 16, "Alien (forming)"},
    {B2W_A_WILY, 0, 0x78, 16, 16, "Wily (saucer)"}, {B2W_A_MACHINE, 0, 0x79, 16, 16, "Wily's projector"},
    {B2W_A_JUMP, 0, 0x7A, 16, 16, "Wily (jumping)"}, {B2W_A_BEG, 0, 0x7B, 16, 16, "Wily (begging)"},
    {B2W_A_BEAM, 0, 0x74, 16, 16, "Alien beam"}, {B2W_A_LENS, 0, 0x7C, 16, 16, "Hologram projector"},
    /* [M] Wily 5 (mm6_boss2w_machine.c): the boss hit box is MM2's boss range class 0 (14 x 24 less
     * the player's half size); the body box is MM2's $56 range ($13: 38 x 56) the same way */
    {0x6B, 1, 0x6B, 0, 0, "Wily Machine ball"}, {0x6C, 1, 0x6C, 0, 0, "Wily Machine debris"},
    {B2W_MACHINE, 0, 0x72, 16, 32, "Wily Machine 2"}, {B2W_M_FORM2, 0, 0x73, 16, 32, "Wily Machine 2 (form 2)"},
    {B2W_M_SAUCER, 0, 0x74, 32, 32, "Wily (escaping)"}, {B2W_M_BODY, 1, 0x6C, 64, 96, "Wily Machine body"},
};
#define NDEF (sizeof k_defs / sizeof k_defs[0])
enum { MAX_FRAMES = 160, MAX_SPR = 1536 };       /* [A] room for Wily 4 / 6 */
static Mm2Kind s_kind[NDEF];
static Mm2Frame s_frame[MAX_FRAMES];
static Mm2Spr s_spr[MAX_SPR];
static unsigned s_nkind, s_nframe, s_nspr, s_frame0, s_spr0;
static const uint8_t *s_mm2;
static const Mm2Kind k_none = {0};
static const Mm2Frame k_noframe = {0};
static const Mm2Spr k_nospr = {0};

uint8_t b2w_rd(unsigned bank, unsigned addr)
{
    if (!s_mm2) return 0;
    return addr >= 0xC000 ? s_mm2[0x3C000u + (addr - 0xC000u)] : s_mm2[(bank & 15u) * 0x4000u + ((addr - 0x8000u) & 0x3FFFu)];
}
static int boss_id_of(uint8_t type) { return type == B2W_DRAGON ? 8 : type == B2W_PICO ? 9 : type == B2W_GUTS ? 10 :
                                              type == B2W_BOOBEAM ? 11 : type == B2W_ALIEN ? 13 : type == B2W_MACHINE ? 12 : -1; }   /* [A] 11, 13 [M] 12 */

int mm6_boss2w_build(const uint8_t *mm2, unsigned nkind, unsigned nframe, unsigned nspr)
{
    (void)nkind;
    s_mm2 = mm2; s_nkind = s_nframe = s_nspr = 0; s_frame0 = nframe; s_spr0 = nspr;
    if (!mm2) return 0;
    for (unsigned d = 0; d < NDEF; ++d) {
        const Def *df = &k_defs[d];
        /* sprite def: [last anim id, ticks - 1, frame id per anim]; frame [count, offset id, (tile, attr)...] */
        unsigned p = b2w_rd(15, (df->wpn ? 0xF980u : 0xF900u) + df->spr) | b2w_rd(15, (df->wpn ? 0xFA80u : 0xFA00u) + df->spr) << 8;
        if (p < 0xC000) return 0;
        unsigned last = b2w_rd(15, p), dur = b2w_rd(15, p + 1) + 1u;
        if (s_nframe + last + 1 > MAX_FRAMES) return 0;
        Mm2Kind *kd = &s_kind[s_nkind++];
        memset(kd, 0, sizeof *kd);
        kd->type = df->type; kd->game = 2; kd->name = df->name;
        kd->frame = (uint16_t)(s_frame0 + s_nframe); kd->frames = (uint8_t)(last + 1);
        for (unsigned a = 0; a <= last; ++a) {
            Mm2Frame *fr = &s_frame[s_nframe++];
            unsigned f = b2w_rd(15, p + 2 + a);
            fr->spr = (uint16_t)(s_spr0 + s_nspr); fr->n = 0; fr->dur = (uint8_t)(dur > 255 ? 255 : dur);
            if (!f) continue;
            unsigned q = b2w_rd(10, (df->wpn ? 0x8100u : 0x8000u) + f) | b2w_rd(10, (df->wpn ? 0x8300u : 0x8200u) + f) << 8;
            unsigned n = b2w_rd(10, q), oid = b2w_rd(10, q + 1);
            unsigned op = b2w_rd(10, 0x8400u + oid) | b2w_rd(10, 0x8500u + oid) << 8;
            if (s_nspr + n > MAX_SPR) return 0;
            for (unsigned i = 0; i < n; ++i) {
                Mm2Spr *sp = &s_spr[s_nspr++];
                sp->chr = b2w_rd(10, q + 2 + 2 * i); sp->attr = (uint8_t)(b2w_rd(10, q + 3 + 2 * i) & 0xC3);
                sp->y = (int8_t)b2w_rd(10, op + 2 + 2 * i); sp->x = (int8_t)b2w_rd(10, op + 3 + 2 * i);
            }
            fr->n = (uint8_t)n;
        }
        int bid = boss_id_of(df->type);
        if (bid >= 0) {                                    /* bank $0B boss_contact_damage_table, weapon_base_damage_table */
            kd->contact = b2w_rd(11, 0xA9B2u + (unsigned)bid);
            kd->buster = b2w_rd(11, 0xA942u + (unsigned)bid);
        } else {                                           /* bank $0F contact_damage_to_player_tbl, weapon_dmg_buster_tbl */
            kd->contact = b2w_rd(15, 0xED5Cu + df->type);
            kd->buster = b2w_rd(15, 0xF998u + df->type);
        }
        if (df->hw) { kd->hit_w = df->hw; kd->hit_h = df->hh; }
        else {
            unsigned r = b2w_rd(15, 0xD981u + df->type), rx = b2w_rd(15, 0xD4E4u + r), ry = b2w_rd(15, 0xD584u + r);
            kd->hit_w = (uint8_t)(rx > 6 ? 2 * (rx - 6) : 8); kd->hit_h = (uint8_t)(ry > 8 ? 2 * (ry - 8) : 8);
        }
    }
    return 1;
}
unsigned mm6_boss2w_nkinds(void) { return s_nkind; }
const Mm2Kind *mm6_boss2w_kind(unsigned i) { return i < s_nkind ? &s_kind[i] : &k_none; }
const Mm2Frame *mm6_boss2w_frm(unsigned i) { return i >= s_frame0 && i - s_frame0 < s_nframe ? &s_frame[i - s_frame0] : &k_noframe; }
const Mm2Spr *mm6_boss2w_spr(unsigned i) { return i >= s_spr0 && i - s_spr0 < s_nspr ? &s_spr[i - s_spr0] : &k_nospr; }

/* Wily 1: the room's $64 / $63 are placed; Wily 2 / 3: a controller on the boss page */
void mm6_boss2w_kinds_of(int k, uint8_t set[256])
{
    static const uint8_t w1[] = {0x63, 0x64, B2W_DRAGON, 0x65, 0x66, 0x67, 0x68};
    static const uint8_t w2[] = {B2W_PICO, 0x6A};
    static const uint8_t w3[] = {B2W_GUTS, 0x63, 0x67, 0x69, 0x34, 0x35, 0x71};
    static const uint8_t w4[] = {B2W_BOOBEAM, 0x6D, 0x6E};   /* [A] */
    static const uint8_t w6[] = {0x72, 0x73, 0x74, B2W_ALIEN, 0x6F, B2W_A_APPEAR, B2W_A_FORM, B2W_A_WILY,
                                 B2W_A_MACHINE, B2W_A_JUMP, B2W_A_BEG, B2W_A_BEAM, B2W_A_LENS};
    static const uint8_t w5[] = {B2W_MACHINE, 0x6B, 0x6C, B2W_M_BODY, B2W_M_FORM2, B2W_M_SAUCER};   /* [M] */
    int w = k - MM6X_WILY2_FIRST;
    if (w == 4) for (unsigned i = 0; i < sizeof w5; ++i) set[w5[i]] = 1;
    const uint8_t *t = w == 0 ? w1 : w == 1 ? w2 : w == 2 ? w3 : w == 3 ? w4 : w == 5 ? w6 : NULL;
    unsigned n = w == 0 ? sizeof w1 : w == 1 ? sizeof w2 : w == 2 ? sizeof w3 : w == 3 ? sizeof w4 : w == 5 ? sizeof w6 : 0;
    for (unsigned i = 0; i < n; ++i) set[t[i]] = 1;
}
int mm6_boss2w_inject(int k, uint8_t *page, uint8_t *x, uint8_t *y, uint8_t *type)
{
    /* MM2 boss screen - first Wily screen: Wily 2 $27 - $16, Wily 3 $27 - $18 */
    int w = k - MM6X_WILY2_FIRST;
    if (w == 1) { *page = 0x11; *x = 0x80; *y = 0x80; *type = B2W_PICO; return 1; }
    if (w == 2) { *page = 0x0F; *x = 0x80; *y = 0x80; *type = B2W_GUTS; return 1; }
    /* [A] Wily 4 $26 - $16, Wily 6 $1F - $16: the boss slot at its boss_default_x_px / y_px (0B:$A4BD / $A4CB) */
    if (w == 3 || w == 5) {
        unsigned id = w == 3 ? 11u : 13u;
        *page = w == 3 ? 0x10 : 0x09; *x = b2w_rd(11, 0xA4BDu + id); *y = b2w_rd(11, 0xA4CBu + id);
        *type = w == 3 ? B2W_BOOBEAM : B2W_ALIEN;
        return 1;
    }
    return 0;
}
void mm6_boss2w_place(int k, uint8_t type, uint8_t *x)
{
    if (k == MM6X_WILY2_FIRST && type == 0x64) *x = 0x80;
}
AiFn mm6_boss2w(uint8_t type)
{
    AiFn f = b2w_dragon_ai(type);
    if (!f) f = b2w_pico_ai(type);
    if (!f) f = b2w_guts_ai(type);
    if (!f) f = b2w_fish_ai(type);
    if (!f) f = b2w_boobeam_ai(type);                     /* [A] */
    if (!f) f = b2w_alien_ai(type);
    if (!f) f = b2w_drip_ai(type);
    if (!f) f = b2w_machine_ai(type);                     /* [M] */
    return f;
}

/* ---- the fight ------------------------------------------------------------ */
int b2w_cam_x(void) { return R(0x57) << 8 | R(0x56); }
int b2w_locked(int page) { return R(0x57) == page && R(0x56) == 0; }
int b2w_rng(void) { return R(0xDF); }

int b2w_to_slot8(int s)
{
    if (s == 8 || s < FIRST_SLOT || s > LAST_SLOT) return s;
    for (uint16_t a = O_TYPE; a <= O_TIMER; a = (uint16_t)(a + 0x17)) {
        uint8_t t = R(a + 8); W(a + 8, R(a + s)); W(a + s, t);
    }
    return 8;
}
void b2w_start_bar(Obj *o) { W(0x0642, 1); o->hp = -1; }
int b2w_fill_bar(Obj *o)
{
    if (o->hp >= 0x1B) return 1;
    if (!(R(0xF3) & 3)) { ++o->hp; mm6_music_mm2(0x28); }
    return o->hp >= 0x1B;
}
/* [M] MM2's input lock while a fortress boss appears and its bar fills (see the header).
 * Parked = his coroutine on MM6's idle loop 39:8000 (JSR E468; JMP 8000: resumes at $8003), so
 * his own code neither reads the pad nor moves him; his own continuation is kept here and put
 * back after. Until he stands (his code waiting in its standing loop 38:8055: not walking, in
 * the air, or in the beam-in's landing pose 38:802D) the pad is masked instead: MM6's object
 * loop runs slot 0 last, so clearing the new presses ($42/$43), the loop's direction $99 and
 * jump press $9A here hides them from him;
 * of the held bytes only the d-pad is cleared, so held A/B never count as new presses when it
 * ends (clearing all of $40 is what made him hop). State: the savestate record mm6.boss2w.lock
 * (a C struct, recorded). It ends when the boss stops asking (b2w_lock_input(1) every frame),
 * and never outlives the player: his continuation changed by something else (death, a hit,
 * a restart, the teleport) drops it unrestored; his hp gone hands him back to his own code. */
static struct { uint8_t on, parked, ttl, bank, hi, lo, stage; } s_lock;
enum { LOCK_LEN = 7, LOCK_TTL = 2 };   /* (MM6 skips the object loop while he beams in: only a mask is dropped there) */
static int lock_alive(void) { int hp = R(O_HP); return R(O_TYPE) && hp && !(hp & 0x80); }
static int lock_still_parked(void) { return R(O_BANK) == 0x39 && R(O_CONT_HI) == 0x80 && R(O_CONT_LO) == 0x03; }
static void lock_end(int restore)
{
    if (restore && s_lock.parked && lock_still_parked()) {
        W(O_BANK, s_lock.bank); W(O_CONT_HI, s_lock.hi); W(O_CONT_LO, s_lock.lo);
        if (en_trace()) fprintf(stderr, "[boss2w] input lock off: resumes %02X:%02X%02X\n", s_lock.bank, s_lock.hi, s_lock.lo);
    } else if (en_trace()) fprintf(stderr, "[boss2w] input lock dropped (parked %d, restore %d, ttl %d, F3 %02X)\n", s_lock.parked, restore, s_lock.ttl, R(0xF3));
    memset(&s_lock, 0, sizeof s_lock);
}
void b2w_lock_input(int on)
{
    int k = mm6_crossover_current();
    if (s_lock.on && s_lock.stage != (uint8_t)k) memset(&s_lock, 0, sizeof s_lock);
    if (!on) { if (s_lock.on) lock_end(1); return; }
    if (!s_lock.on) { memset(&s_lock, 0, sizeof s_lock); s_lock.on = 1; s_lock.stage = (uint8_t)k; }
    s_lock.ttl = LOCK_TTL;
    if (s_lock.parked) {
        if (!lock_still_parked()) { lock_end(0); return; }
        W(O_FLAGS, R(O_FLAGS) & ~1);                          /* (parked in a blink frame: shown) */
        return;
    }
    if (!lock_alive()) return;
    if (R(O_BANK) == 0x38 && R(O_CONT_HI) == 0x80 && R(O_CONT_LO) == 0x55) {   /* his standing loop */
        s_lock.bank = R(O_BANK); s_lock.hi = R(O_CONT_HI); s_lock.lo = R(O_CONT_LO);
        W(O_BANK, 0x39); W(O_CONT_HI, 0x80); W(O_CONT_LO, 0x03);
        W(O_FLAGS, R(O_FLAGS) & ~1);
        s_lock.parked = 1;
        if (en_trace()) fprintf(stderr, "[boss2w] input lock: parked (was %02X:%02X%02X)\n", s_lock.bank, s_lock.hi, s_lock.lo);
        return;
    }
    W(0x40, R(0x40) & 0xF0); W(0x41, R(0x41) & 0xF0);         /* held d-pad off, A/B kept held */
    W(0x42, 0); W(0x43, 0); W(0x99, 0); W(0x9A, 0);
}
static void lock_frame(int k)                                 /* frame end, every Wily stage */
{
    if (!s_lock.on) return;
    if (s_lock.stage != (uint8_t)k || (s_lock.parked && !lock_still_parked())) lock_end(0);
    else if (s_lock.parked && !lock_alive()) lock_end(1);
    else if (!s_lock.ttl || !--s_lock.ttl) lock_end(1);
}
static int lock_ss_get(uint8_t *out, int cap)
{
    if (!s_lock.on) return 0;
    if (cap < LOCK_LEN) return -1;
    memcpy(out, &s_lock, LOCK_LEN);
    return LOCK_LEN;
}
static int lock_ss_valid(const uint8_t *in, int len) { return !len || (in && len == LOCK_LEN); }
static int lock_ss_set(const uint8_t *in, int len)
{
    if (!lock_ss_valid(in, len)) return 0;
    memset(&s_lock, 0, sizeof s_lock);
    if (len) memcpy(&s_lock, in, LOCK_LEN);
    return 1;
}
void b2w_lock_register(void)
{
    nes_mod_register_savestate_hook("mm6.boss2w.lock", lock_ss_get, lock_ss_set);
    nes_mod_register_savestate_validator("mm6.boss2w.lock", lock_ss_valid);
    b2w_machine_register();                                   /* [M2] */
}
/* [A] The weakness chart's Wily Castle rows (mm6_weak.c k_fort): a themed pick from MM1 / MM3-MM6
 * does the chart's damage, kept above the boss's buster entry and below its best MM2 entry
 * (bank $0B boss tables, the order of mm6_weapons.c k_boss_tbl: buster, Atomic (full), Air, Leaf,
 * Bubble, Quick, Crash, Metal; $FF = none). Not a pick: -1. Used by b2w_hits (every boss slot
 * that takes hits through it: Dragon, Guts-Dozer, Wily Machine 2) and by the Alien. */
static const uint16_t k_boss_col[8] = {0xA942, 0xA950, 0xA95E, 0xA96C, 0xA97A, 0xA988, 0xA996, 0xA9A4};
int b2w_themed(int boss_id, uint8_t v)
{
    if (boss_id < 8 || boss_id > 13 || !mm6_weak_fortress_hit(boss_id, v)) return -1;
    int bb = b2w_rd(11, k_boss_col[0] + (unsigned)boss_id), best = 0, d = mm6_weak_fortress_dmg(boss_id);
    if (bb == 0xFF) bb = 0;
    for (int j = 1; j < 8; ++j) {
        int e = b2w_rd(11, k_boss_col[j] + (unsigned)boss_id);
        if (e != 0xFF && e > best) best = e;
    }
    if (d >= best) d = best - 1;
    if (d <= bb) d = bb + 1;
    if (d > best) d = best;
    if (en_trace()) fprintf(stderr, "[boss2w] boss %d themed shot $%02X: %d (buster %d, best MM2 %d)\n", boss_id, v, d, bb, best);
    return d;
}
/* [A] the fortress boss (MM2 boss_id 8-13) whose hit box is the object in slot t, -1 none: for
 * weapons that treat bosses apart (MM1's Ice Slasher, mm6_wpn1_ice.c) */
int b2w_slot_boss(int t)
{
    if (!mm6x_is_wily2(mm6_crossover_current())) return -1;
    int ty = mm6_enemies_mm2_kind_type(t);
    if (ty == B2W_M_BODY || ty == B2W_M_FORM2) return 12;
    return ty < 0 ? -1 : boss_id_of((uint8_t)ty);
}
/* [A] the same for the parts that are the boss: Picopico-kun's robots ($6A, boss 9) and the
 * Boobeam turrets ($6D, boss 11), in MM2 enemy damage (mm6_enemies.c en_take_hits turns it into
 * hits: 20 hp, doubled on Normal): one hit more than the type's best MM2 weapon (bank $0F
 * enemy tables, same order), fewer than the buster; when there is no room between them, as
 * many as the best (Picopico: 1, as Atomic / Bubble, the buster 2). Not a pick: -1. */
static const uint16_t k_enemy_col[8] = {0xE998, 0xEA14, 0xEA8C, 0xEB04, 0xEB7C, 0xEBF4, 0xEC6C, 0xECE4};
static int mm2_hits(int d) { return d > 0 ? (20 + 2 * d - 1) / (2 * d) : 99; }
int b2w_part_themed(uint8_t type, uint8_t v)
{
    int boss = type == 0x6A ? 9 : type == 0x6D ? 11 : -1;
    if (boss < 0 || !mm6x_is_wily2(mm6_crossover_current()) || !mm6_weak_fortress_hit(boss, v)) return -1;
    int bb = b2w_rd(15, k_enemy_col[0] + type), best = 0;
    for (int j = 1; j < 8; ++j) { int e = b2w_rd(15, k_enemy_col[j] + type); if (e > best) best = e; }
    int t = mm2_hits(best) + 1;
    if (t >= mm2_hits(bb)) t = mm2_hits(best);
    int d = (20 + 2 * t - 1) / (2 * t);
    if (en_trace()) fprintf(stderr, "[boss2w] part $%02X themed shot $%02X: %d hits (buster %d, best MM2 %d)\n", type, v, t, mm2_hits(bb), mm2_hits(best));
    return d;
}
/* bank $0B weapon_boss_collision_check: the boss table entry of an MM2 weapon (difficult, as the
 * other MM2 bosses here), the buster entry per power unit (a full charge 3x as MM6), other
 * games' weapons the buster entry, Plant Barrier / Centaur Flash nothing; 18 frames of
 * invulnerability ($0640) */
int b2w_hits(Obj *o, int boss_id)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    uint8_t t = R(0x0640);
    if (t) { W(0x0640, t - 1); o->flash = (t & 2) != 0; return 0; }
    if (!v || v == 0x20 || v == 0x30 || v == 0x40 || (o->cls >> 4) == 6 || o->cls == CLS_DEFLECT) return 0;
    int w = v >> 4, bb = b2w_rd(11, 0xA942u + (unsigned)boss_id), dmg;
    if (v == 0x14) dmg = 2 * bb;
    else if (w == 1) dmg = bb * (v & 0x0F);
    else if (w == 0xE && (dmg = mm6_weapons_mm2_damage(-1, boss_id, v)) >= 0) {}
    else dmg = (w == 0x9 || w == 0xC) ? 0 : bb;
    { int td = b2w_themed(boss_id, v); if (td >= 0) dmg = td; }   /* [A] the weakness chart */
    if (en_trace()) fprintf(stderr, "[boss2w] boss %d shot $%02X dmg %d hp %d\n", boss_id, v, dmg, o->hp);
    if (!dmg) return 0;
    SOUND(0x35); W(0x0640, 18); W(0x063F, 2); o->flash = 1;
    o->hp -= dmg;
    if (o->hp < 0) { o->hp = -1; return 2; }
    return 1;
}
/* MM6's boss room ending (3F:F95A, the scroll object's coroutine): it waits for slot 8 to be
 * empty, waits, plays $13 (MM2's $15 here), teleports the player out and sets $F0 = 1 */
/* MM6's teleport out (38:9205) waits in a loop for terrain under his feet (3E:D9CD at +$0C), and
 * terrain only; it runs after 38:9145 removed every other object, so a player who stood on a
 * platform object (MM2's Dragon blocks, Guts-Dozer's deck) would fall for ever. MM2 teleports
 * him out where he stands. On terrain the loop leaves on its first frame; still in it at the end
 * of a frame (slot 0's continuation $9208, left by 3F:E468), he stops and goes on at 38:923A,
 * past the terrain snap, as the loop does when it finds a floor. */
void b2w_land_teleport(void)
{
    if (R(O_CONT_HI) != 0x92 || R(O_CONT_LO) != 0x08 || R(0xF0) != 0) return;
    W(O_VY, 0); W(O_VYSUB, 0);
    W(O_CONT_LO, 0x3A);
    if (en_trace()) fprintf(stderr, "[boss2w] teleport out off the terrain at y %d\n", R(O_Y));
}
void b2w_end_fight(Obj *o)
{
    W(O_CONT_HI + SCROLL_SLOT, 0xF9); W(O_CONT_LO + SCROLL_SLOT, 0x5A);
    W(0x0640, 0);
    o->fate = 2;
    if (en_trace()) fprintf(stderr, "[boss2w] fight over: MM6's ending from 3F:F95A\n");
}
/* MM2 calc_velocity_toward_player: speed along the line to the target */
void b2w_aim(int fx, int fy, int tx, int ty, int speed, int *vx, int *vy)
{
    int dx = tx - fx, dy = ty - fy;
    int ax = abs(dx), ay = abs(dy);
    int d = ax > ay ? ax + ay * 3 / 8 : ay + ax * 3 / 8;     /* |v| ~ max + 3/8 min */
    if (!d) { *vx = 0; *vy = 0; return; }
    *vx = dx * speed / d; *vy = dy * speed / d;
}
/* [B2] the player's y as MM2's enemies see it: MM2 moves the player before its boss and entity
 * AI (main_game_loop), MM6 after its objects. In the air MM6 moves him this frame by his y speed
 * ($05C8.$05B1, + = down) plus gravity $40 (checked on MM6's own jumps); standing (speed 0) he
 * keeps his y. Not foreseen: the jump's first frame and the landing. */
int b2w_player_y_now(void)
{
    int y = (int)R(O_Y) << 8 | R(O_YSUB), v = (int)(int8_t)R(0x05C8) << 8 | R(0x05B1);
    if (v) y += v + 0x40;
    return y >> 8;
}

/* ---- BG canvas ------------------------------------------------------------ */
static uint8_t s_cv[0x800];                 /* [0x000] CIRAM $400 picture, [0x400] CIRAM $000 */
void b2w_canvas_clear(uint8_t tile)
{
    for (int h = 0; h < 2; ++h) { memset(s_cv + h * 0x400, tile, 0x3C0); memset(s_cv + h * 0x400 + 0x3C0, 0, 0x40); }
}
void b2w_canvas_put(int col, int row, uint8_t tile)
{
    if (col < 0 || col > 31 || row < 0 || row > 59) return;
    s_cv[(row >= 30) * 0x400 + (row % 30) * 32 + col] = tile;
}
void b2w_canvas_pal(int c16, int r16, int pal)
{
    if (c16 < 0 || c16 > 15 || r16 < 0 || r16 > 29) return;
    int h = r16 >= 15, r = r16 - 15 * h;                 /* 15 cell rows per nametable */
    uint8_t *a = &s_cv[h * 0x400 + 0x3C0 + (r / 2) * 8 + c16 / 2];
    int sh = ((r & 1) * 2 + (c16 & 1)) * 2;
    *a = (uint8_t)((*a & ~(3 << sh)) | (pal & 3) << sh);
}
void b2w_canvas_upload(int both)
{
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800) return;
    for (int h = 0; h < 1 + !!both; ++h) {             /* (both: CIRAM $000 too, rows 30-59) */
        size_t dst = h ? 0x000 : 0x400;
        for (int r = 0; r < 32; ++r) {                     /* 30 rows + the attribute table */
            const uint8_t *want = s_cv + h * 0x400 + r * 32;
            if (memcmp(ci + dst + (size_t)r * 32, want, 32)) cyc_mod_ciram_upload(dst + (size_t)r * 32, want, 32);
        }
    }
}
void b2w_layer(int k, int y, int x)
{
    Mm6x4Layer l;
    memset(&l, 0, sizeof l);
    y = ((y % 480) + 480) % 480;
    if (y >= 240) y -= 240;                              /* (canvas rows 30-59 on top: not used) */
    l.top = 1; l.y = (uint8_t)y; l.screen = -1;
    l.topx = 1; l.top_x = (uint8_t)x;
    /* one split at line 238 showing what the picture shows there anyway (MM6 arms an IRQ) */
    int row = y + 238;
    l.nsplit = 1;
    l.split[0].line = 238; l.split[0].layer = row < 240; l.split[0].y = (uint8_t)(row % 240);
    l.split[0].cam = 0; l.split[0].x = (uint8_t)x;
    mm6x4_layer(k, &l);
}

void mm6_boss2w_frame(int k)
{
    if (cyc_mod_isolated()) return;
    lock_frame(k);                                            /* [M] */
    if (k >= MM6X_WILY2_FIRST && k <= MM6X_WILY2_FIRST + 2) b2w_land_teleport();
    if (k == MM6X_WILY2_FIRST) b2w_dragon_frame(k);
    else if (k == MM6X_WILY2_FIRST + 2) b2w_guts_frame(k);
    else if (k == MM6X_WILY2_FIRST + 5) b2w_alien_frame(k);   /* [A] */
    else if (k == MM6X_WILY2_FIRST + 4) b2w_machine_frame(k);   /* [M] */
}
