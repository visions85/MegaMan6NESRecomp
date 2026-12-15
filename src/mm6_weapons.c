/* Mega Man 2's, 3's, 4's and 5's weapons in MM6: more pages of MM6's weapon menu.
 * Weapons 1-8 are MM2's, 9-19 MM3's (8 weapons + Rush Coil/Jet/Marine),
 * 20-22 MM2's items, 23-32 MM4's (8 weapons + Wire, Balloon), 33-42 MM5's
 * (8 weapons + Super Arrow, Beat), 43-49 MM1's (Cutter, Super Arm, Ice, Bomb,
 * Fire, Thunder, Magnet; menu page 7); see mm6_weapons_ai.h,
 * tools/crossover/mm3/MM3_WEAPONS.md, tools/crossover/mm4/MM4_WEAPONS.md,
 * tools/crossover/mm5/MM5_WEAPONS.md and tools/crossover/mm1/MM1_WEAPONS.md.
 *
 * MM5 and MM1 weapons (33-49, "shared") share ONE $0699 value ($3E) and one
 * live energy byte ($06C6, W5_LIVE): no free RAM is left at $0688 + v. Which
 * shared weapon it is (s5_cur 1-17) and the others' energies (s5_en) are
 * savestate-hooked C state; the live byte always holds the energy of weapon
 * 32 + s5_cur (sel5()).
 *
 * Notes: tools/crossover/weapons/MM6_WEAPON_NOTES.md (MM6 side, the plan in
 * section 10) and MM2_WEAPONS.md (MM2 side). The weapon files and their API:
 * mm6_weapons_ai.h.
 *
 * - Ownership: MM2 boss k beaten (mm6_bosses_beaten) = weapon k owned; its
 *   energy $06AF+k is refilled at every stage entry (hook 3B:BA3F), like
 *   MM6's own weapons.
 * - Menu: one strip of weapon columns (MM1 .. MM6, then Rush + items) that
 *   Left / Right scroll at the screen's edge (hook 38:9477); two columns show
 *   in MM6's layout, so the stock cursor, highlight and ownership skip work:
 *   $0688-$0691 hold the shown cells' energies (MM6's own kept in s_nat) and
 *   rows 9-19 are redrawn. Open (38:9366) shows the selected weapon's columns;
 *   close (38:958E) restores the bytes and keeps $0699 = 0 for a crossover pick
 *   so MM6 loads its normal palette and tiles; 38:95F8 then sets $0699.
 * - Firing: hook 38:856A (every frame); shots: hook 3F:E482 for slots 1-7;
 *   Mega Man's colours: hook 3E:C9EF (palette set $B0 = an MM2 weapon); shot
 *   tiles $71-$7F poked every stage frame (hook 3F:E41C) while selected;
 *   scenes that reload weapon gfx by $0699 (39:9AC4-9AE5) see $0699 = 0.
 * - Damage: shot byte $E0 | n; mm6_enemies.c asks mm6_weapons_mm2_damage for
 *   MM2 enemies and bosses; MM6 Robot Masters / fortress bosses take 1 (read
 *   overrides of their id-E table entries, installed with the crossover). */
#include "mm6_weapons.h"
#include "mm6_weak.h"
#include "mm6_weapons_ai.h"
#include "mm6_bosses.h"
#include "mm6_coop.h"
#include "mm6_crossover.h"
#include "mm6_crossover5.h"
#include "mm6_enemies.h"
#include "mm6_proto.h"
#include "mm6_world.h"
#include "mm6_wily2.h"
#include "mm6_wily3.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BANK_PHYS 144u
#define BANK_ALIAS 0x70u
#define BANK4_PHYS MM6X_WEAPONS4               /* MM4 kinds: second sprite bank pair */
#define BANK4_ALIAS 0xE0u
#define BANK5_PHYS MM6X_WEAPONS5               /* MM5 kinds: third sprite bank pair */
#define BANK5_ALIAS 0xE2u
#define BANK1_PHYS MM6X_WEAPONS1               /* MM1 kinds: fourth sprite bank pair */
#define BANK1_ALIAS 0xE4u
#define VAL5 0x3E                              /* $0699 of every MM5 weapon (energy $06C6 = W5_LIVE) */
#define EXPL_BANK 0x20                         /* MM6's sprite bank of type $17's small explosion */
#define EXPL_FS 9
#define CARRIER 0x81                  /* MM6's Yamato spear type: AI bank $38, mover 38:9AF7 */
#define PAL_SET 0xB0                  /* $AE while an MM2 weapon is selected */

enum {
    O_TYPE = 0x03A0, O_FLAGS = 0x03B7, O_DIR = 0x03CE, O_CONT_HI = 0x0413, O_CONT_LO = 0x042A, O_BANK = 0x0441,
    O_SPRBANK = 0x0458, O_XPAGE = 0x046F, O_X = 0x0486, O_XSUB = 0x049D, O_YPAGE = 0x04B4, O_Y = 0x04CB,
    O_YSUB = 0x04E2, O_ANIM_LEN = 0x04F9, O_ANIM_PAIR = 0x0510, O_ANIM_HI = 0x0527, O_ANIM_LO = 0x053E,
    O_ANIM_TIMER = 0x0555, O_INBOX = 0x056C, O_CLASS = 0x0583, O_HITBOX = 0x059A, O_VXSUB = 0x05B1,
    O_VX = 0x05C8, O_VYSUB = 0x05DF, O_VY = 0x05F6, O_PHASE = 0x060D, O_TIMER = 0x0624,
};
/* per shot slot 1-7 (index slot-1) */
#define W_GET 0x0698                  /* weapon-get screen running for MM2 weapon k (free in MM6) */
static void poke_tiles(int k);
static int mm1_busy(void);
static uint8_t s_page, s_saved[9], s_cols[14], s_ncols, s_view, s_swapped, s_pick, s_nat[10], s_oam_y[65];
/* speeds in free RAM; the kind (+1) and aux in MM6's slot fields $05B1 / $03E5,
 * which the carrier's mover 38:9AF7 and 8FDF never use for the shot itself
 * (S_KIND + slot - 1 = $05B1 + slot) */
enum { S_VXL = 0x06C8, S_VXH = 0x06CF, S_VYL = 0x06D6, S_VYH = 0x06DD, S_KIND = 0x05B2, S_AUX = 0x03E6 };
#define EXPL_MARK 0xFE                         /* S_AUX of a visual-only explosion (wpn_explosion_at) */

static int s_built, s_built4, s_built5, s_built1, s_on;
static const uint8_t *s_mm2, *s_mm3, *s_mm4, *s_mm5, *s_mm1;
/* MM5 + MM1 (savestate): the shared weapon whose energy is in W5_LIVE (1-17 =
 * weapon 32 + s5_cur, 0 none), the others' energies, Beat letter plates picked
 * up (bit j = letter j), $0699 kept while a scene reloads gfx (was RAM $06C6,
 * now W5_LIVE), and MM1's Magnet Beam picked up (s1_magnet) */
#define SHARED_N 17
static uint8_t s5_cur, s5_en[SHARED_N], s5_letters, s_stash, s1_magnet;
/* MM1 Ice Slasher (savestate): frames each enemy slot 8-$15 stays frozen, and
 * the object type it was frozen as (a new object in the slot is not frozen) */
#define FRZ_N 14
static uint8_t s1_frz[FRZ_N], s1_frz_type[FRZ_N];
/* [B1b] hostile owner (mm6_weapons.h "foe"; the Copy Robot, mm6_boss1w_copy.c). Savestate record
 * "mm6.wpnfoe": f_mask bit s = shot slot s (1-7) belongs to the foe; f_owner = its enemy slot (0 none);
 * f_proxy = the enemy slot MM6's contact check meets when a foe shot touches Mega Man; f_dmg its damage;
 * f_new / f_held = the foe's pad this frame (wpn_buttons_new / _held in a foe call); f_bank = the foe's
 * copy of the weapon-wide RAM $06F2-$06FF (W_TIMER .. W_MISC), swapped in for a foe call so the player's
 * own weapon state is never touched. s_foe (frame-local, 0 between calls) = a foe call runs now; s_foe_x
 * = the x of the foe shot being run (the knockback side). With f_mask = 0 nothing below changes. */
#define F_BANK 0x06F2
#define F_BANK_N 14
static uint8_t f_mask, f_owner, f_proxy, f_dmg, f_new, f_held, f_bank[F_BANK_N];
static int s_foe, s_foe_x;
/* menu: the crossover weapon chosen there (applied after the close; savestate). The menu's strip and
 * view: "the weapon menu" below. */
static uint8_t s_pending;
#define NPAGES 8                               /* (old savestates' page menu: pages 0-7) */
static const uint8_t *src_of(int k)
{
    int g = k_wpn[k - 1].game;
    if (g == 1) return s_built1 ? s_mm1 : NULL;   /* MM1 PRG (CHR-RAM game: tiles are PRG data) */
    return g == 5 ? (s_built5 ? s_mm5 : NULL) : g == 4 ? (s_built4 ? s_mm4 : NULL) : g == 3 ? s_mm3 : s_mm2;
}
/* framesets per sprite bank pair (0: $70/$71 MM2+MM3, 1: $E0/$E1 MM4, 2: $E2/$E3 MM5, 3: $E4/$E5 MM1) */
static uint16_t s_fs_ptr[4][256];
static uint8_t s_fs_len[4][256], s_fs_empty[4][256], s_fs_base[WPN_KINDS];
static uint8_t s_hbw[0x69], s_hbh[0x69];
static uint16_t s_expl_ptr;
static uint8_t s_expl_len, s_expl_frames;
static int bank_of(int ki) { return ki >= WPN_KINDS1_FIRST ? 3 : ki >= WPN_KINDS5_FIRST ? 2 : ki >= WPN_KINDS4_FIRST; }
static uint8_t alias_of(int ki) { static const uint8_t a[4] = {BANK_ALIAS, BANK4_ALIAS, BANK5_ALIAS, BANK1_ALIAS}; return a[bank_of(ki)]; }
/* $0699 value of weapon k and back (k 1-22: $27 + k; 23-32: $45 + k; 33-49: $3E, s5_cur) */
static int is_shared(int k) { return k >= MM6_WEAPONS_MM5_FIRST && k <= MM6_WEAPONS_MM5_FIRST + SHARED_N - 1 && k <= WPN_COUNT; }
static int is5(int k) { return k >= MM6_WEAPONS_MM5_FIRST && k < MM6_WEAPONS_MM1_FIRST; }   /* MM5's own (33-42) */
static int val_of(int k) { return k <= 22 ? 0x27 + k : is_shared(k) ? VAL5 : 0x45 + k; }
static int k_of(int v)
{
    if (v == VAL5) return s5_cur >= 1 && s5_cur <= SHARED_N ? 32 + s5_cur : 0;
    return v >= 0x28 && v <= 0x3D ? v - 0x27 : v >= 0x5C && v <= 0x45 + 32 ? v - 0x45 : 0;
}
static uint16_t ea(int k) { return (uint16_t)(0x0688 + val_of(k)); }   /* energy byte (MM5: the live one) */
/* energy of weapon k ($80 not owned); shared: the live byte for weapon 32 + s5_cur, else s5_en */
static uint8_t en_get(int k) { return is_shared(k) && s5_cur != k - 32 ? s5_en[k - 33] : R(ea(k)); }
static void en_set(int k, int v)
{
    if (is_shared(k) && s5_cur != k - 32) s5_en[k - 33] = (uint8_t)v;
    else W(ea(k), v);
}
/* shared (MM5 / MM1) weapon k becomes the one in the live byte */
static void sel5(int k)
{
    if (!is_shared(k) || s5_cur == k - 32) return;
    if (s5_cur >= 1 && s5_cur <= SHARED_N) s5_en[s5_cur - 1] = R(W5_LIVE);
    s5_cur = (uint8_t)(k - 32);
    W(W5_LIVE, s5_en[k - 33]);
}

static const WpnDef *def_of(int k)
{
    static const WpnDef *(*const f[WPN_COUNT])(void) = {mm6_wpn_heat, mm6_wpn_air, mm6_wpn_wood, mm6_wpn_bubble,
        mm6_wpn_quick, mm6_wpn_flash, mm6_wpn_metal, mm6_wpn_crash, mm6_wpn3_needle, mm6_wpn3_magnet, mm6_wpn3_gemini,
        mm6_wpn3_hard, mm6_wpn3_top, mm6_wpn3_snake, mm6_wpn3_spark, mm6_wpn3_shadow, mm6_wpn3_coil, mm6_wpn3_jet,
        mm6_wpn3_marine, mm6_wpn_item1, mm6_wpn_item2, mm6_wpn_item3, mm6_wpn4_flash, mm6_wpn4_rain, mm6_wpn4_drill,
        mm6_wpn4_pharaoh, mm6_wpn4_ring, mm6_wpn4_dust, mm6_wpn4_dive, mm6_wpn4_skull, mm6_wpn4_wire, mm6_wpn4_balloon,
        mm6_wpn5_gravity, mm6_wpn5_water, mm6_wpn5_stone, mm6_wpn5_gyro, mm6_wpn5_star, mm6_wpn5_charge,
        mm6_wpn5_napalm, mm6_wpn5_crystal, mm6_wpn5_arrow, mm6_wpn5_beat, mm6_wpn1_cutter, mm6_wpn1_arm, mm6_wpn1_ice,
        mm6_wpn1_bomb, mm6_wpn1_fire, mm6_wpn1_thunder, mm6_wpn1_magnet};
    return k >= 1 && k <= WPN_COUNT && src_of(k) ? f[k - 1]() : NULL;
}
/* crossover weapon selected: 1-49, else 0 */
static int sel(void) { return s_on ? k_of(R(0x0699)) : 0; }
static int s_tbl_k;
static void boss_tables(int on);
int mm6_weapons_selected(void) { return sel(); }
int wpn_sel_k(void) { return sel(); }
int wpn_cam_x(void) { return R(0x57) << 8 | R(0x56); }

/* ---- sprite bank (MM6 animation format, as mm6_enemies.c) ---------------- */
static unsigned s_bank_phys;
static uint8_t *bank_at(uint8_t *img, unsigned addr) { return img + s_bank_phys * 0x2000u + (addr - 0x8000u); }

int mm6_weapons_build(uint8_t *img, const uint8_t *mm2, const uint8_t *mm3)
{
    s_mm2 = mm2; s_mm3 = mm3; s_mm4 = mm6_crossover_mm4(); s_mm5 = mm6_crossover_mm5(); s_mm1 = mm6_crossover_mm1();
    s_built = s_built4 = s_built5 = s_built1 = 0;
    mm6_rush_marine_rom(mm3);
    if (!mm2 && !mm3 && !s_mm4 && !s_mm5 && !s_mm1) return 0;
    memcpy(s_hbw, img + 0x7F7DC, sizeof s_hbw); memcpy(s_hbh, img + 0x7F845, sizeof s_hbh);
    {   /* type $17's small explosion: frameset EXPL_FS of sprite bank $20 (as mm6_enemies.c) */
        const uint8_t *b = img + (unsigned)EXPL_BANK * 0x2000u;
        s_expl_ptr = (uint16_t)(b[0x0600 + EXPL_FS] | b[0x0700 + EXPL_FS] << 8);
        s_expl_len = s_expl_ptr >= 0x8000 && s_expl_ptr < 0xC000 ? b[s_expl_ptr - 0x8000] & 0x7F : 0;
        s_expl_frames = 0;
        for (unsigned i = 0; i + 1 < s_expl_len; i += 2) s_expl_frames = (uint8_t)(s_expl_frames + b[s_expl_ptr - 0x8000 + 2 + i]);
        if (s_expl_len != 10 || !s_expl_frames) { fprintf(stderr, "[weapons] MM6 explosion not found\n"); s_expl_len = 0; }
    }
    for (int bk = 0; bk < 4; ++bk) {
    if (bk == 3 ? !s_mm1 : bk == 2 ? !s_mm5 : bk ? !s_mm4 : !mm2 && !mm3) continue;
    s_bank_phys = bk == 3 ? BANK1_PHYS : bk == 2 ? BANK5_PHYS : bk ? BANK4_PHYS : BANK_PHYS;
    memset(bank_at(img, 0x8000), 0, 0x4000);
    unsigned at = 0x8800, sid = 0, fsid = 0;
    #define PUT(v) (*bank_at(img, at++) = (uint8_t)(v))
    static const unsigned k_first[4] = {0, WPN_KINDS4_FIRST, WPN_KINDS5_FIRST, WPN_KINDS1_FIRST},
                          k_end[4] = {WPN_KINDS4_FIRST, WPN_KINDS5_FIRST, WPN_KINDS1_FIRST, WPN_KINDS};
    for (unsigned k = k_first[bk]; k < k_end[bk]; ++k) {
        const WpnKind *kd = &k_wpn_kind[k];
        if (fsid + kd->frames + 1 > 256 || sid + kd->frames > 256) { fprintf(stderr, "[weapons] too many frames\n"); return 0; }
        s_fs_base[k] = (uint8_t)fsid;
        unsigned first_sid = sid;
        for (unsigned a = 0; a < kd->frames; ++a, ++sid) {
            const WpnFrame *fr = &k_wpn_frame[kd->frame + a];
            unsigned n = fr->n ? fr->n : 1;
            *bank_at(img, 0x8400 + sid) = (uint8_t)at; *bank_at(img, 0x8500 + sid) = (uint8_t)(at >> 8);
            for (unsigned s = 0; s < n; ++s) {
                if (fr->n) { PUT(k_wpn_spr[fr->spr + s].y); PUT(k_wpn_spr[fr->spr + s].x); }
                else { PUT(0); PUT(0); }
            }
            *bank_at(img, 0x8000 + sid) = (uint8_t)at; *bank_at(img, 0x8200 + sid) = (uint8_t)(at >> 8);
            PUT(n - 1); PUT(sid);
            for (unsigned s = 0; s < n; ++s) {
                if (fr->n) { PUT(k_wpn_spr[fr->spr + s].tile); PUT(k_wpn_spr[fr->spr + s].attr); }
                else { PUT(0x71); PUT(0); }
            }
            uint16_t fs = (uint16_t)at;
            s_fs_ptr[bk][fsid + a] = fs; s_fs_len[bk][fsid + a] = 2; s_fs_empty[bk][fsid + a] = !fr->n;
            *bank_at(img, 0x8600 + fsid + a) = (uint8_t)fs; *bank_at(img, 0x8700 + fsid + a) = (uint8_t)(fs >> 8);
            PUT(2); PUT(sid); PUT(255);
        }
        unsigned loop = fsid + kd->frames;
        uint16_t fs = (uint16_t)at;
        s_fs_ptr[bk][loop] = fs; s_fs_len[bk][loop] = (uint8_t)(2 * kd->frames); s_fs_empty[bk][loop] = 0;
        *bank_at(img, 0x8600 + loop) = (uint8_t)fs; *bank_at(img, 0x8700 + loop) = (uint8_t)(fs >> 8);
        PUT(2 * kd->frames);
        for (unsigned a = 0; a < kd->frames; ++a) { PUT(first_sid + a); PUT(k_wpn_frame[kd->frame + a].dur); }
        fsid = loop + 1;
        if (at > 0xBF00) { fprintf(stderr, "[weapons] sprite bank full\n"); return 0; }
    }
    #undef PUT
    if (bk == 1) s_built4 = 1;
    if (bk == 2) s_built5 = 1;
    if (bk == 3) s_built1 = 1;
    }
    s_built = 1;
    return 1;
}
int mm6_weapons_aliases(void)
{
    return s_built && cyc_mod_set_prg_alias((uint8_t)BANK_ALIAS, BANK_PHYS) &&
           cyc_mod_set_prg_alias((uint8_t)(BANK_ALIAS + 1), BANK_PHYS + 1) &&
           (!s_built4 || (cyc_mod_set_prg_alias((uint8_t)BANK4_ALIAS, BANK4_PHYS) &&
                          cyc_mod_set_prg_alias((uint8_t)(BANK4_ALIAS + 1), BANK4_PHYS + 1))) &&
           (!s_built5 || (cyc_mod_set_prg_alias((uint8_t)BANK5_ALIAS, BANK5_PHYS) &&
                          cyc_mod_set_prg_alias((uint8_t)(BANK5_ALIAS + 1), BANK5_PHYS + 1))) &&
           (!s_built1 || (cyc_mod_set_prg_alias((uint8_t)BANK1_ALIAS, BANK1_PHYS) &&
                          cyc_mod_set_prg_alias((uint8_t)(BANK1_ALIAS + 1), BANK1_PHYS + 1)));
}

/* ---- helpers for the weapon files --------------------------------------- */
static int kind_index(int k, int kind) { return k_wpn[k - 1].kind + kind; }
int wpn_frames(int k, int kind) { return k_wpn_kind[kind_index(k, kind)].frames; }
int wpn_dur(int k, int kind, int anim) { const WpnKind *kd = &k_wpn_kind[kind_index(k, kind)]; return k_wpn_frame[kd->frame + anim].dur; }

/* [B1b] in a foe call "the player" is the foe: its slot's position / facing, its pad */
void wpn_player_pos(int *x, int *y)
{
    int s = s_foe && f_owner ? f_owner : 0;
    *x = R(O_XPAGE + s) << 8 | R(O_X + s); *y = R(O_Y + s);
}
int wpn_player_right(void) { return (R(O_FLAGS + (s_foe && f_owner ? f_owner : 0)) & 0x40) != 0; }
int wpn_buttons_new(void) { return s_foe ? f_new : R(0x42); }
int wpn_buttons_held(void) { return s_foe ? f_held : R(0x40); }
int wpn_foe(void) { return s_foe; }
/* 38:8605: $96 = E12C[$9B*8 | $94] (the player's shooting frameset), negative = cannot shoot */
int wpn_can_shoot(void)
{
    if (s_foe) return 1;                                        /* [B1b] the foe's own AI decides */
    uint8_t v = (uint8_t)mm6_controls_prg(0x3F, 0xE12C + ((R(0x9B) << 3 | R(0x94)) & 0xFF));
    W(0x96, v);
    return v < 0x80;
}
int wpn_energy(int k) { uint8_t e = en_get(k); return e >= 0x80 ? -1 : e; }
void wpn_use(int k, int units)
{
    int e = wpn_energy(k);
    if (e < 0 || s_foe) return;                                 /* [B1b] the foe never spends the player's energy */
    e -= units;
    en_set(k, e < 0 ? 0xFF : e);   /* MM6: negative = empty (9E8E) */
}
int wpn_use_every(int k, int n)
{
    int c = R(W_COUNTER) + 1;
    if (c >= n) { W(W_COUNTER, 0); wpn_use(k, 1); return 1; }
    W(W_COUNTER, c);
    return 0;
}
int wpn_hitbox(int w, int h)
{
    int best = 0x05, bd = 1 << 30;
    for (int i = 0; i < 0x69; ++i) {
        if (i == 0x00 || i == 0x19 || i == 0x4D) continue;
        int d = (s_hbw[i] > w / 2 ? s_hbw[i] - w / 2 : w / 2 - s_hbw[i]) + (s_hbh[i] > h / 2 ? s_hbh[i] - h / 2 : h / 2 - s_hbh[i]);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
static int is_ours(int s)
{
    uint8_t b = R(O_SPRBANK + s);
    return R(O_TYPE + s) == CARRIER && (b == BANK_ALIAS || b == BANK4_ALIAS || b == BANK5_ALIAS || b == BANK1_ALIAS || b == EXPL_BANK) &&
           R(S_KIND + s - 1);
}
/* [B1b] a foe shot / a shot of the caller's side (the player's outside a foe call, the foe's in one) */
static int foe_slot(int s) { return s >= 1 && s <= 7 && (f_mask >> s & 1) && is_ours(s); }
static int mine(int s) { return is_ours(s) && foe_slot(s) == s_foe; }
int wpn_mine(int s) { return s >= 1 && s <= 7 && mine(s); }
static void foe_swap(void)
{
    for (int i = 0; i < F_BANK_N; ++i) { uint8_t t = R(F_BANK + i); W(F_BANK + i, f_bank[i]); f_bank[i] = t; }
}
static void foe_enter(void) { foe_swap(); s_foe = 1; }
static void foe_leave(void) { s_foe = 0; foe_swap(); }
static int shot_run(int s);
int wpn_count(int k, int kind)
{
    int n = 0;
    for (int s = 1; s <= 7; ++s) {
        if (!mine(s) || R(S_AUX + s - 1) == EXPL_MARK) continue;   /* wpn_explosion_at's are not shots */
        int ki = R(S_KIND + s - 1) - 1;
        n += kind < 0 ? ki >= k_wpn[k - 1].kind && ki < k_wpn[k - 1].kind + k_wpn[k - 1].nkinds : ki == kind_index(k, kind);
    }
    return n;
}
/* frameset fs (of kind ki's bank) on shot slot s */
static void set_frameset(int s, int ki, int fs)
{
    int b = bank_of(ki);
    uint16_t p = s_fs_ptr[b][fs];
    if (R(O_SPRBANK + s) == alias_of(ki) && R(O_ANIM_LO + s) == (uint8_t)p && R(O_ANIM_HI + s) == (uint8_t)(p >> 8)) return;
    W(O_SPRBANK + s, alias_of(ki));
    W(O_ANIM_PAIR + s, 0xFE); W(O_ANIM_LO + s, p); W(O_ANIM_HI + s, p >> 8);
    W(O_ANIM_LEN + s, s_fs_len[b][fs]); W(O_ANIM_TIMER + s, 1);
}
void wpn_set_speed(int s, int vx, int vy)
{
    if (s < 1 || s > 7) return;
    W(S_VXL + s - 1, vx); W(S_VXH + s - 1, vx >> 8); W(S_VYL + s - 1, vy); W(S_VYH + s - 1, vy >> 8);
}
/* a shot in a free slot last..first (MM6 takes the highest free one) as 3A:81F0 does */
int wpn_spawn(int k, int kind, int x, int y, int right, uint8_t shot, int hitbox, int first, int last)
{
    for (int s = last; s >= first && s >= 1; --s) {
        if (s > 7 || (R(O_TYPE + s) && (s_foe || !foe_slot(s)))) continue;   /* [B1b] the player's shot takes a foe shot's slot */
        int ki = kind_index(k, kind);
        W(O_TYPE + s, CARRIER); W(O_CONT_LO + s, 0xF7); W(O_CONT_HI + s, 0x9A); W(O_BANK + s, 0x38);
        W(O_SPRBANK + s, alias_of(ki)); W(O_FLAGS + s, right ? 0x40 : 0); W(0x03FC + s, 0xFF);
        static const uint16_t clr[] = {O_VXSUB, O_VX, O_VYSUB, O_VY, O_PHASE, O_TIMER, O_INBOX, O_XSUB, O_YSUB, O_YPAGE};
        for (unsigned i = 0; i < sizeof clr / sizeof clr[0]; ++i) W(clr[i] + s, 0);
        W(O_XPAGE + s, x >> 8); W(O_X + s, x); W(O_Y + s, y);
        W(O_CLASS + s, shot); W(O_HITBOX + s, hitbox); W(O_DIR + s, R(O_DIR));
        W(S_KIND + s - 1, ki + 1); W(S_AUX + s - 1, 0);
        wpn_set_speed(s, 0, 0);
        W(0x03E5 + s, 0);
        set_frameset(s, ki, s_fs_base[ki]);
        f_mask = (uint8_t)(s_foe ? f_mask | 1 << s : f_mask & ~(1 << s));   /* [B1b] whose shot */
        return s;
    }
    return -1;
}
int wpn_solid(int x, int y)
{
    int stage = mm6_crossover_current();
    if (stage >= 0 && R(0x51) == 0) {
        int t = mm6_crossover_mm2_tile(stage, x, y);
        return t == 1 || t == 5;
    }
    Mm6WorldTile t;
    if (y < 0 || y > 255 || !mm6_world_tile(x, y, &t)) return 0;
    int c = t.flags >> 4;
    return c == 1 || c == 5;
}
void wpn_set_frozen(int on) { if (s_foe) return; W(W_FROZEN, on ? (on == 2 ? 2 : 1) : 0); }
int wpn_frozen(void) { return R(W_FROZEN) != 0; }
/* MM2: Flash Man is immune to his own weapon (the only object not stopped).
 * MM3 Spark Shock: a shock of its second sprite kind ($9D) holds the slot
 * in its Shot.aux frozen (no AI, no hits) while it lives. */
static int is_plat(int s);
/* an object MM6's shots can hit (class not 0 / 5 / 7 / D), not a platform */
static int hittable(int t)
{
    int c = R(O_CLASS + t);
    return R(O_TYPE + t) && c && (c >> 4) != 5 && (c >> 4) != 7 && (c >> 4) != 0xD && R(O_HITBOX + t) < 0x69 && !is_plat(t);
}
/* MM4: Flash Stopper freezes what bank $2C marks (among MM4 bosses only Pharaoh
 * Man); other games' objects freeze unless they are a Robot Master (a crossover
 * stage's boss kind, or anything while MM6 shows a boss bar) other than one whose
 * weakness-chart MM4 pick is Flash Stopper (mm6_weak.c). An MM4 Robot
 * Master's kind (body and its shots, one kind) follows the body's entry (3A:8097
 * stun $82). MM4's self-pausing invisible spawners ($15, $40, $B4, $BD: entry 0,
 * they test the stop timer) have class 0 here, so they take the generic stop. */
static const uint8_t k_mm4_boss_body[8] = {0x8B, 0x8D, 0x7E, 0x84, 0x75, 0x79, 0x7C, 0x71};   /* stages 16-23 */
static int flash_freezable(int t)
{
    int m = mm6_enemies_mm4_type(t);
    if (m >= 0) return wpn4_tbl(0xC, m) > 0;
    int st = mm6_crossover_current();
    if (st >= 0 && R(0x51) == 0 && mm6_enemies_boss_type(st) >= 0 && R(O_TYPE + t) == mm6_enemies_boss_type(st))
        return st >= 16 && st < 24 ? wpn4_tbl(0xC, k_mm4_boss_body[st - 16]) > 0 : mm6_weak_flash_freezes(st);
    return !R(0x0642);
}
/* MM4 Rain Flush: hits each object once with a nonzero Rain value (inbox
 * $E2; the AI takes it this frame), then it stays stunned for the rest */
static int rain_freezes(int t)
{
    int bit = 1 << (t - 8), m = R(W4_RAIN_HIT) | R(W4_RAIN_HIT + 1) << 8;
    if (m & bit) return R(O_INBOX + t) == 0;               /* a pending hit is taken first */
    int m4 = mm6_enemies_mm4_type(t);
    if (!hittable(t) || (m4 >= 0 && wpn4_tbl(4, m4) <= 0)) return 0;
    m |= bit;
    W(W4_RAIN_HIT, m); W(W4_RAIN_HIT + 1, m >> 8);
    W(O_INBOX + t, 0xE2);
    return 0;
}
/* MM1 Ice Slasher: the per-object freeze (05:$A2B1: ent_timer = $FF, the
 * object's motion and AI skipped), counted down once a frame by on_frame */
static int frozen1(int slot)
{
    int i = slot - 8;
    if (!s1_frz[i]) return 0;
    if (R(O_TYPE + slot) != s1_frz_type[i]) { s1_frz[i] = 0; return 0; }
    return 1;
}
void mm6_weapons_mm1_freeze(int slot, int frames)
{
    if (!s_on || slot < 8 || slot > 0x15 || !R(O_TYPE + slot) || is_plat(slot)) return;
    s1_frz[slot - 8] = (uint8_t)(frames > 255 ? 255 : frames < 0 ? 0 : frames);
    s1_frz_type[slot - 8] = R(O_TYPE + slot);
}
int mm6_weapons_mm1_frozen(int slot) { return s_on && slot >= 8 && slot <= 0x15 && frozen1(slot) ? s1_frz[slot - 8] : 0; }
static void frz_tick(void)
{
    for (int i = 0; i < FRZ_N; ++i)
        if (s1_frz[i] && frozen1(8 + i)) --s1_frz[i];
}
int mm6_weapons_freezes(int slot)
{
    if (!s_on || slot < 8 || slot > 0x15) return 0;
    if (frozen1(slot)) return 1;
    if (s_mm3 && k_wpn[14].nkinds > 1)
        for (int s = 1; s <= 7; ++s)
            if (is_ours(s) && R(S_KIND + s - 1) - 1 == kind_index(15, 1) && R(S_AUX + s - 1) == slot) return 1;
    int f = R(W_FROZEN);
    if (f == 1) return !(slot == 8 && R(0x51) == 0 && mm6_crossover_mm2_current() == 5 && R(O_TYPE + 8) == mm6_enemies_boss_type(5));
    if (!s_built4 || R(W_GET) || !R(O_TYPE + slot) || is_plat(slot)) return 0;
    if (mm6_wpn4_rain_left() > 0 && rain_freezes(slot)) return 1;
    if (f == 2) return !R(O_INBOX + slot) && flash_freezable(slot);   /* hits still land (MM4: damage while frozen) */
    return 0;
}

/* ---- MM4 helpers ------------------------------------------------------------ */
/* [B1b] a foe call's only target is Mega Man, as "slot 0": wpn_target / wpn_target_box return 0 when the box
 * touches him (from >= 0), wpn_hittable(0) is 1, wpn_hit(0, ..) hurts him through the foe's proxy object */
static int foe_touch(int x, int y, int hw, int hh)
{
    if (R(O_TYPE) != 0x04 || y < 0 || y > 0xEF) return 0;
    int h = R(O_HITBOX) < 0x69 ? R(O_HITBOX) : 0x05;
    int dx = (R(O_XPAGE) << 8 | R(O_X)) - x, dy = R(O_Y) - y;
    return abs(dx) <= hw + s_hbw[h] && abs(dy) <= hh + s_hbh[h];
}
static void foe_hurt(void)
{
    int s = f_proxy;
    if (s < 8 || s > 0x15 || !R(O_TYPE + s)) return;
    int px = R(O_XPAGE) << 8 | R(O_X), x = px + (s_foe_x < px ? -3 : 3);   /* knocked away from the shot */
    W(O_XPAGE + s, x >> 8); W(O_X + s, x); W(O_YPAGE + s, R(O_YPAGE)); W(O_Y + s, R(O_Y));
    W(O_CLASS + s, 0xD0 | (f_dmg & 0x0F)); W(O_HITBOX + s, 0x05);
    W(O_TIMER + s, 2);                                          /* (the proxy keeps the class 2 of its frames) */
}
int wpn_target(const Shot *o, int from)
{
    int h0 = o->hitbox < 0x69 ? o->hitbox : 0x05, bw = s_hbw[h0], bh = s_hbh[h0], x = wpx(o->x), y = wpx(o->y);
    if (s_foe) return from >= 0 && foe_touch(x, y, bw, bh) ? 0 : -1;
    for (int t = from > 0x15 ? 0x15 : from; t >= 8; --t) {
        if (!hittable(t)) continue;
        int h = R(O_HITBOX + t), dx = (R(O_XPAGE + t) << 8 | R(O_X + t)) - x, dy = R(O_Y + t) - (y & 0xFF);
        if (abs(dx) <= bw + s_hbw[h] && abs(dy) <= bh + s_hbh[h]) return t;
    }
    return -1;
}
int wpn_hit(int t, uint8_t shot)
{
    if (s_foe) { if (t == 0 && shot) foe_hurt(); return t == 0 && shot; }
    int c = R(O_CLASS + t) >> 4;
    if (c == 2 || c == 3 || c == 6 || c == 8) { SOUND(0x27); return 0; }   /* shields: MM4's tink */
    W(O_INBOX + t, shot);
    return 1;
}
int wpn_find(int k, int kind, int phase)
{
    for (int s = 1; s <= 7; ++s) {
        if (!mine(s) || R(S_AUX + s - 1) == EXPL_MARK) continue;
        int ki = R(S_KIND + s - 1) - 1;
        if (ki < k_wpn[k - 1].kind || ki >= k_wpn[k - 1].kind + k_wpn[k - 1].nkinds) continue;
        if ((kind < 0 || ki == kind_index(k, kind)) && (phase < 0 || R(O_PHASE + s) == phase)) return s;
    }
    return -1;
}
void wpn_kill(int s)
{
    if (s < 1 || s > 7) return;
    W(O_TYPE + s, 0); W(0x03FC + s, 0xFF); W(S_KIND + s - 1, 0); W(S_AUX + s - 1, 0);
}
int wpn_hittable(int t) { if (s_foe) return t == 0 && R(O_TYPE) == 0x04; return t >= 8 && t <= 0x15 && hittable(t); }
int wpn_hb_w(int id) { return id >= 0 && id < 0x69 ? s_hbw[id] : 0; }
int wpn_hb_h(int id) { return id >= 0 && id < 0x69 ? s_hbh[id] : 0; }
int wpn_target_box(int x, int y, int hw, int hh, int from, int any)
{
    if (s_foe) return from >= 0 && foe_touch(x, y, hw, hh) ? 0 : -1;
    for (int t = from > 0x15 ? 0x15 : from; t >= 8; --t) {
        int c = R(O_CLASS + t) >> 4, h = R(O_HITBOX + t);
        if (any ? !R(O_TYPE + t) || !R(O_CLASS + t) || c == 5 || c == 7 || h >= 0x69 || is_plat(t) : !hittable(t)) continue;
        int dx = (R(O_XPAGE + t) << 8 | R(O_X + t)) - x, dy = R(O_Y + t) - (y & 0xFF);
        if (abs(dx) <= hw + s_hbw[h] && abs(dy) <= hh + s_hbh[h]) return t;
    }
    return -1;
}
/* MM4 Skull Barrier (weapon 30, mm6_wpn4_skull.c) */
#define BARRIER_K 30
#define BARRIER_HALF 22                                        /* its 44 x 44 box */
int mm6_weapons_barrier_touches(int x, int y, int hw, int hh, int brk)
{
    if (!s_on || !s_built4) return 0;
    int b = wpn_find(BARRIER_K, -1, -1);
    if (b < 0) return 0;
    int bx = R(O_XPAGE + b) << 8 | R(O_X + b), by = R(O_Y + b);
    if (abs(bx - x) > BARRIER_HALF + hw || abs(by - y) > BARRIER_HALF + hh) return 0;
    if (brk) wpn_kill(b);
    return 1;
}
/* MM4 (3A:810B): the barrier against a contact-only object (MM6 class $D, which
 * shots pass) of an MM4 Robot Master's kind: a type with Skull value >= $80
 * goes with the barrier, any other only breaks it. A boss's shots are one kind
 * here, so the stage's shot type stands for them all (Bright $8C, Drill's blast
 * $83, Pharaoh $85/$86, Ring $76, Dust $7A/$7B, Dive $7D, Skull $72: all $FF but
 * Drill's; Toad has none: his class-$D object is the rain's damage tick). */
static const uint8_t k_mm4_boss_shot[8] = {0x8C, 0x00, 0x83, 0x85, 0x76, 0x7A, 0x7D, 0x72};
int wpn4_barrier_boss_shot(const Shot *o, int *destroy)
{
    int st = mm6_crossover_current();
    if (s_foe || st < 16 || st > 23 || R(0x51) || !k_mm4_boss_shot[st - 16] || mm6_enemies_boss_type(st) < 0) return -1;
    int h0 = o->hitbox < 0x69 ? o->hitbox : 0x05, x = wpx(o->x), y = wpx(o->y);
    for (int t = 0x15; t >= 9; --t) {
        if (R(O_TYPE + t) != mm6_enemies_boss_type(st) || (R(O_CLASS + t) >> 4) != 0xD) continue;
        int h = R(O_HITBOX + t), dx = (R(O_XPAGE + t) << 8 | R(O_X + t)) - x, dy = R(O_Y + t) - (y & 0xFF);
        if (h >= 0x69 || abs(dx) > s_hbw[h0] + s_hbw[h] || abs(dy) > s_hbh[h0] + s_hbh[h]) continue;
        *destroy = wpn4_tbl(0xD, k_mm4_boss_shot[st - 16]) >= 0x80;
        return t;
    }
    return -1;
}
const uint8_t *wpn4_rom(void) { return s_built4 ? s_mm4 : NULL; }
int wpn_expl_frames(void) { return s_expl_frames ? s_expl_frames : 10; }
void wpn_explode(Shot *o)
{
    o->anim = -1; o->loop = 0;
    int s = o->slot;
    if (!s_expl_len || s < 1 || s > 7) { o->hidden = 1; return; }
    W(O_SPRBANK + s, EXPL_BANK); W(O_ANIM_PAIR + s, 0xFE); W(O_ANIM_LO + s, s_expl_ptr); W(O_ANIM_HI + s, s_expl_ptr >> 8);
    W(O_ANIM_LEN + s, s_expl_len); W(O_ANIM_TIMER + s, 1);
}
void wpn_explosion_at(int k, int x, int y)
{
    if (!s_expl_len || y < 0 || y > 0xEF) return;
    int s = wpn_spawn(k, 0, x, y, 0, 0, 0x05, 1, 7);
    if (s < 0) return;
    W(S_AUX + s - 1, EXPL_MARK); W(O_TIMER + s, 0);
    W(O_SPRBANK + s, EXPL_BANK); W(O_ANIM_PAIR + s, 0xFE); W(O_ANIM_LO + s, s_expl_ptr); W(O_ANIM_HI + s, s_expl_ptr >> 8);
    W(O_ANIM_LEN + s, s_expl_len); W(O_ANIM_TIMER + s, 1);
}
int wpn_oam(int x, int y, int tile, int attr)
{
    if (x < 0 || x > 255 || y < 0 || y >= 0xEF) return 1;           /* off screen: skipped */
    int i = R(0x8C);
    if (i >= 0xFC) return 0;                                        /* keep the last entry for MM6's overflow mark */
    W(0x0200 + i, y); W(0x0201 + i, tile); W(0x0202 + i, attr); W(0x0203 + i, x);
    W(0x8C, i + 4);
    return 1;
}
void wpn_set_kind(Shot *o, int kind)
{
    if (o->slot < 1 || o->slot > 7) return;
    W(S_KIND + o->slot - 1, k_wpn[o->k - 1].kind + kind + 1);
    o->kind = kind;
    o->anim = -1; o->loop = 0;
}
int wpn4_tbl(int id, int t)
{
    if (!s_mm4 || id < 0 || id > 0xD || t < 0 || t > 0xFF) return -1;
    return s_mm4[(unsigned)(0x20 | id) * 0x2000u + 0x1700u + (unsigned)t];
}
/* F's mm6_enemies.c defines the real one */
__attribute__((weak)) int mm6_enemies_mm4_type(int slot) { (void)slot; return -1; }

/* ---- platform objects (Rush, MM2 items) in enemy slots 8-$15 -------------- */
/* type $81 running MM6's timer coroutine 38:8D95 (DEC $05B1,x / delete at 0):
 * the hook below runs the weapon's platform() instead, so MM6's coroutine
 * only runs (and deletes the object at once) if the hooks are off */
#define PLAT_CONT_LO 0x95
#define PLAT_CONT_HI 0x8D
static int is_plat(int s)
{
    return s >= 8 && s <= 0x15 && R(O_TYPE + s) == CARRIER && R(O_BANK + s) == 0x38 && R(O_CONT_HI + s) == PLAT_CONT_HI &&
           R(O_CONT_LO + s) == PLAT_CONT_LO;
}
int wpn_plat_spawn(int k, int x, int y, int right)
{
    for (int s = 0x15; s >= 8; --s) {                           /* 3F:E59B order */
        if (R(O_TYPE + s)) continue;
        static const uint16_t clr[] = {O_DIR, O_VX, O_VYSUB, O_VY, O_PHASE, O_TIMER, O_INBOX, O_XSUB, O_YSUB, O_YPAGE,
                                       O_CLASS, O_ANIM_LO, O_ANIM_HI};
        for (unsigned i = 0; i < sizeof clr / sizeof clr[0]; ++i) W(clr[i] + s, 0);
        W(O_TYPE + s, CARRIER); W(O_BANK + s, 0x38); W(O_CONT_LO + s, PLAT_CONT_LO); W(O_CONT_HI + s, PLAT_CONT_HI);
        W(O_VXSUB + s, 1); W(0x03FC + s, 0xFF); W(0x03E5 + s, k); W(O_HITBOX + s, 0x4A);
        W(O_FLAGS + s, right ? 0x40 : 0);
        W(O_XPAGE + s, x >> 8); W(O_X + s, x); W(O_Y + s, y); W(O_YPAGE + s, y < 0 ? 0xFF : 0);
        return s;
    }
    return -1;
}
int wpn_plat_find(int k, int n)
{
    for (int s = 0x15; s >= 8; --s)
        if (is_plat(s) && R(0x03E5 + s) == k && !n--) return s;
    return -1;
}
int wpn_plat_count(int k) { int n = 0; while (wpn_plat_find(k, n) >= 0) ++n; return n; }
void wpn_plat_kill(int s) { W(O_TYPE + s, 0); W(0x03FC + s, 0xFF); W(O_CLASS + s, 0); }
void wpn_plat_frame(int s, int k, int kind, int anim)
{
    int ki = kind_index(k, kind), n = k_wpn_kind[ki].frames;
    int fs = s_fs_base[ki] + (anim < 0 ? n : anim < n ? anim : n - 1);
    set_frameset(s, ki, fs);
    W(O_FLAGS + s, (R(O_FLAGS + s) & ~1) | (s_fs_empty[bank_of(ki)][fs] ? 1 : 0));   /* MM2's blank frames */
}
void wpn_plat_solid(int s, int on)
{
    int h = R(O_HITBOX + s);
    int rest = 11 + (h < 0x69 ? s_hbh[h] : 4);                  /* 38:8F96: player half-height 12 + h - 1 */
    int feet = (int)(int8_t)R(O_YPAGE) * 256 + R(O_Y) + R(O_HITBOX);
    int top = (int)(int8_t)R(O_YPAGE + s) * 256 + R(O_Y + s);
    W(O_CLASS + s, on && feet - top <= -rest && R(0x05C8) < 0x80 ? 0x50 : 0);
}
/* Mega Man standing on platform s: his y = its top - rest (sub-pixel 0), the
 * height 38:8F96 puts him at (a relative carry would be undone by MM6's
 * gravity, which sinks him 0x40 sub-pixels a frame until the snap) */
void wpn_plat_carry(int s)
{
    int h = R(O_HITBOX + s);
    int rest = 11 + (h < 0x69 ? s_hbh[h] : 4);
    int y = (int)(int8_t)R(O_YPAGE + s) * 256 + R(O_Y + s) - rest - R(O_HITBOX);
    W(O_YPAGE, (uint8_t)(y >> 8)); W(O_Y, (uint8_t)y); W(0x04E2, 0);
}
/* Rush (MM3) and MM4's balloons: removed when the menu opens (MM4 clears slots 1-4) */
static int is_rush_plat(int s) { int k = R(0x03E5 + s); return is_plat(s) && ((k >= 17 && k <= 19) || k == 32 || k == 41); }
int mm6_weapons_is_rush(int s) { return is_plat(s) && R(0x03E5 + s) >= 17 && R(0x03E5 + s) <= 19; }   /* Coil / Jet / Marine */
static int item_out(void)
{
    for (int s = 8; s <= 0x15; ++s) if (is_plat(s) && R(0x03E5 + s) >= 20 && R(0x03E5 + s) <= 22) return 1;
    return 0;
}

/* ---- firing (38:856A) ----------------------------------------------------- */
/* 3F:E55D for the player: frameset y from slot 0's sprite bank */
static void player_frameset(int y)
{
    unsigned b = R(O_SPRBANK);
    unsigned lo = mm6_controls_prg(b, 0x8600 + y), hi = mm6_controls_prg(b, 0x8700 + y), p = lo | hi << 8;
    W(O_ANIM_LO, lo); W(O_ANIM_HI, hi);
    unsigned len = mm6_controls_prg(p < 0xA000 ? b : b + 1, p) & 0x7F;
    if (len < R(O_ANIM_LEN)) W(O_ANIM_TIMER, 1);
    W(O_ANIM_LEN, len);
}
static int on_fire(uint16_t addr)
{
    (void)addr;
    int k = sel();
    if (!k) {                                                   /* [B1b] MM6's own fire code sees no foe shot */
        for (int s = 1; s <= 7; ++s) if (foe_slot(s)) wpn_kill(s);
        return 0;
    }
    if (src_of(k) && R(0x07F8) == R(0x07F9)) poke_tiles(k);
    const WpnDef *d = def_of(k);
    int hid = 0;                                                /* [B1b] foe shots are hidden from the player's */
    for (int s = 1; s <= 7; ++s) if (foe_slot(s)) { hid |= 1 << s; W(O_TYPE + s, 0); }   /* fire(): his limits as before */
    int fired = d && d->fire && d->fire(k);
    for (int s = 1; s <= 7; ++s)                                /* a slot he took (or killed) stays his */
        if ((hid >> s & 1) && !R(O_TYPE + s) && R(S_KIND + s - 1) && (f_mask >> s & 1)) W(O_TYPE + s, CARRIER);
    if (fired) {                                                /* 38:8615 + E55D */
        wpn_can_shoot();
        W(0x97, 0x10); W(0x98, 0x18); W(0x9E, 0);
        if (R(0x96) < 0x80) player_frameset(R(0x96));
        if (!d->silent) SOUND(0x23);
    } else if (R(0x97)) {                                       /* 38:86B2: the pose ends */
        W(0x97, R(0x97) - 1);
        if (!R(0x97)) {
            player_frameset(mm6_controls_prg(0x3F, 0xE114 + ((R(0x9B) << 3 | R(0x94)) & 0xFF)));
            W(0x98, 0);
        }
    }
    return 1;                                                   /* RTS */
}

/* ---- shots (3F:E482, X = $8F) -------------------------------------------- */
/* MM2: a weapon that does 0 damage to an enemy bounces off it. MM6's 8FDF
 * would delete the shot (class-1 target that survives), so the first target
 * 8FDF would test is checked here: an MM2 enemy immune to the weapon gets
 * MM6's own deflect (38:90D6) instead, as with a buster shot on a shield.
 * Crash Bomber is left alone (MM2 attaches it; mm6_wpn_crash.c). */
int mm6_boss3w_routine(int slot);   /* [D3] mm6_boss3w.h */
int b3w_row(int table, int routine);
static int mm2_deflect(int s, int k, const Shot *o)
{
    if (!o->shot || o->nohit || k == 8 || k == 30 || mm6_crossover_current() < 0) return 0;   /* (MM4 Skull Barrier: deleted, not deflected) */
    if (k >= MM6_WEAPONS_MM1_FIRST) return 0;                  /* MM1: no generic deflect (0 = no effect, MM1_WEAPONS.md 1.3) */
    int bw = s_hbw[o->hitbox], bh = s_hbh[o->hitbox], x = wpx(o->x), y = wpx(o->y);
    for (int t = 0x15; t >= 8; --t) {
        int c = R(O_CLASS + t) >> 4;
        if (!R(O_TYPE + t) || c == 5 || c == 7 || c == 0xD || (!c && !R(O_CLASS + t))) continue;
        int h = R(O_HITBOX + t), dx = (R(O_XPAGE + t) << 8 | R(O_X + t)) - x, dy = R(O_Y + t) - (y & 0xFF);
        if (h >= 0x69 || abs(dx) > bw + s_hbw[h] || abs(dy) > bh + s_hbh[h]) continue;
        if (k >= 33) {                                          /* MM5: 0 in its table = tink (Water: consumed) */
            int m = mm6_enemies_mm5_type(t);
            if (k == 34 || m < 0 || (mm6_weapons_mm5_damage(m, o->shot) & 0x7F) != 0) return 0;
        } else if (k >= 23) {                                   /* MM4: 0 in its table = tink */
            int m = mm6_enemies_mm4_type(t);
            if (m < 0 || mm6_weapons_mm4_damage(m, o->shot) != 0) return 0;
        } else if (k <= 8) {
            int m = mm6_enemies_mm2_type(t);
            if (m < 0 || mm6_weapons_mm2_damage(m, -1, o->shot) != 0) return 0;   /* 8FDF hits it normally */
        } else {                                                /* MM3: 0 = tink; $58 (freeze) is Spark's */
            int rt = mm6_boss3w_routine(t);                     /* [D3] an MM3 endgame boss: its live routine */
            if (rt >= 0) { if (k > 16 || b3w_row(2 + k - 9, rt) != 0) return 0; }   /* (b3w tables 2-9: Needle-Shadow) */
            else {
                int m = mm6_enemies_mm3_type(t);
                if (m < 0 || wpn3_damage(k, m) != 0) return 0;
            }
        }
        int sp = abs(o->vx) >> 8;
        W(O_CLASS + s, 0); W(S_KIND + s - 1, 0);                /* MM6 owns it from now on */
        W(O_VX + s, sp < 2 ? 2 : sp); W(O_VXSUB + s, 0); W(O_VY + s, 0); W(O_VYSUB + s, 0xFC);
        uint8_t f = R(O_FLAGS + s) ^ 0x40;
        W(O_FLAGS + s, f); W(O_DIR + s, mm6_controls_prg(0x38, 0x9117 + (f >> 6 & 1)));
        SOUND(0x27);
        return 1;
    }
    return 0;
}
static int on_object(uint16_t addr)
{
    (void)addr;
    if (!s_on || cyc_mod_isolated()) return 0;
    int s = R(0x8F);
    /* E482 is JMP ($0008): the object loop's AI call (where $08/$09 = the slot's
     * continuation) and also 8FDF's hit-handler call with X = the shot. Only the
     * first runs the AI. */
    if (s >= 0 && s <= 0x17 && (R(0x08) != R(O_CONT_LO + s) || R(0x09) != R(O_CONT_HI + s))) return 0;
    if (is_plat(s)) {                                           /* Rush, MM2 items */
        int k = R(0x03E5 + s);
        const WpnDef *d = k >= 1 && k <= WPN_COUNT ? def_of(k) : NULL;
        if (d && d->platform) d->platform(s); else wpn_plat_kill(s);
        return 1;
    }
    if (s >= 8 && s <= 0x15) return mm6_weapons_freezes(s);    /* Time Stopper */
    if (s < 1 || s > 7 || !is_ours(s)) return 0;
    if (foe_slot(s)) {                                          /* [B1b] a foe shot: run in a foe call */
        foe_enter();
        int r = shot_run(s);
        foe_leave();
        return r;
    }
    return shot_run(s);
}
/* [B1b] after a foe shot's shot(): no MM6 hit test (it never hits enemies); a live shot byte touching Mega
 * Man hurts him (the foe's proxy, MM1's in-fight contact damage); off the screen it goes as 9AF7 / E485
 * would delete it (screen x < 4 or > 255, y off the screen) unless the shot asked for nohit */
static int foe_after(int s, const Shot *o)
{
    int x = wpx(o->x), y = wpx(o->y), h = o->hitbox < 0x69 ? o->hitbox : 0x05, sx = x - wpn_cam_x();
    s_foe_x = x;
    if (o->shot && !o->hidden && foe_touch(x, y, s_hbw[h], s_hbh[h])) foe_hurt();
    if (!o->nohit && (sx < 4 || sx > 255 || y < 0 || y >= 0xF8)) { W(O_TYPE + s, 0); W(0x03FC + s, 0xFF); W(S_KIND + s - 1, 0); W(S_AUX + s - 1, 0); }
    return 1;
}
static int shot_run(int s)
{
    int i = s - 1, ki = R(S_KIND + i) - 1, k = 0;
    for (int w = 1; w <= WPN_COUNT; ++w) if (k_wpn[w - 1].nkinds && ki >= k_wpn[w - 1].kind && ki < k_wpn[w - 1].kind + k_wpn[w - 1].nkinds) k = w;
    if (!R(O_CLASS + s) && R(O_VYSUB + s) == 0xFC && R(S_AUX + i) != EXPL_MARK) {   /* 8FDF deflected it (90D6 sets $05DF = $FC): MM6 moves it away */
        W(S_KIND + i, 0);
        return 0;
    }
    if (R(S_AUX + i) == EXPL_MARK) {                            /* wpn_explosion_at: shown, then gone */
        int t = R(O_TIMER + s) + 1;
        if (t >= s_expl_frames) { W(O_TYPE + s, 0); W(0x03FC + s, 0xFF); W(S_KIND + i, 0); W(S_AUX + i, 0); return 1; }
        W(O_TIMER + s, t);
        return 1;
    }
    const WpnDef *d = def_of(k);
    if (!k || !d || !d->shot || (s_foe && (!f_owner || sel() != k))) { W(O_TYPE + s, 0); W(0x03FC + s, 0xFF); return 1; }   /* [B1b] a foe shot goes with its owner / the player's choice */
    Shot o;
    memset(&o, 0, sizeof o);
    o.slot = s; o.k = k; o.kind = ki - k_wpn[k - 1].kind;
    o.x = (int32_t)(R(O_XPAGE + s) << 16 | R(O_X + s) << 8 | R(O_XSUB + s));
    o.y = (int32_t)((int8_t)R(O_YPAGE + s) * 65536 + (R(O_Y + s) << 8 | R(O_YSUB + s)));
    o.vx = (int16_t)(R(S_VXL + i) | R(S_VXH + i) << 8); o.vy = (int16_t)(R(S_VYL + i) | R(S_VYH + i) << 8);
    o.phase = R(O_PHASE + s); o.timer = R(O_TIMER + s); o.aux = R(S_AUX + i);
    o.right = (R(O_FLAGS + s) & 0x40) != 0;
    o.shot = R(O_CLASS + s); o.hitbox = R(O_HITBOX + s); o.anim = -1;
    int kind0 = o.kind;
    if (s_foe) s_foe_x = wpx(o.x);                              /* [B1b] */
    d->shot(&o);
    if (o.fate == 2) { W(O_TYPE + s, 0); W(0x03FC + s, 0xFF); W(S_KIND + i, 0); W(S_AUX + i, 0); return 1; }
    if (o.kind != kind0 && o.kind >= 0 && o.kind < k_wpn[k - 1].nkinds) {   /* shot() switched sprite kind */
        ki = k_wpn[k - 1].kind + o.kind;
        W(S_KIND + i, ki + 1);
        if (o.anim < 0 && !o.loop) o.anim = 0;
    }
    W(O_XPAGE + s, (uint8_t)(o.x >> 16)); W(O_X + s, (uint8_t)(o.x >> 8)); W(O_XSUB + s, (uint8_t)o.x);
    W(O_YPAGE + s, (uint8_t)(o.y >> 16)); W(O_Y + s, (uint8_t)(o.y >> 8)); W(O_YSUB + s, (uint8_t)o.y);
    W(O_VX + s, 0); W(O_VY + s, 0); W(O_VYSUB + s, 0);   /* 9AF7 moves by these ($05B1 + slot is S_KIND) */
    W(S_VXL + i, o.vx); W(S_VXH + i, o.vx >> 8); W(S_VYL + i, o.vy); W(S_VYH + i, o.vy >> 8);
    W(O_PHASE + s, o.phase); W(O_TIMER + s, o.timer); W(S_AUX + i, o.aux);
    W(O_CLASS + s, o.shot); W(O_HITBOX + s, o.hitbox);
    int fs = -1;
    if (o.loop) fs = s_fs_base[ki] + k_wpn_kind[ki].frames;
    else if (o.anim >= 0) fs = s_fs_base[ki] + (o.anim < k_wpn_kind[ki].frames ? o.anim : k_wpn_kind[ki].frames - 1);
    if (fs >= 0) set_frameset(s, ki, fs);
    int empty = fs >= 0 && s_fs_empty[bank_of(ki)][fs];
    W(O_FLAGS + s, (R(O_FLAGS + s) & 0x20) | (o.right ? 0x40 : 0) | (o.hidden || empty ? 1 : 0));
    if (s_foe) return foe_after(s, &o);                         /* [B1b] */
    if (mm2_deflect(s, k, &o)) return 0;
    return o.nohit;                                             /* 0: MM6's 9AF7 hit test and off-screen check */
}

/* ---- Mega Man's colours (3E:C9EF, A = palette set) ------------------------- */
static void apply_palette(int k)
{
    const uint8_t *p = k_wpn[k - 1].game == 5 && s_mm5 ? s_mm5 + k_wpn[k - 1].pal_off : k_wpn[k - 1].pal;   /* MM5: from its ROM */
    /* $0370 is uploaded to $3F10, the backdrop's mirror: keep the backdrop
     * (0F here flashed a sky stage black for a frame on every switch) */
    W(0x0370, R(0x0360)); W(0x0371, p[0]); W(0x0372, p[1]); W(0x0373, p[2]);
    W(0x46, 1);
}
/* Weapon-get screen, 3B:BDC3 (A = $F7 + $0699): the big Mega Man after the flash is BG
 * tiles in BG palette 1, which MM6's sets $F8-$FF fill with 0F, the weapon's light colour,
 * its dark one and a darker one (sets $B0-$B7 vs $F8-$FF: 20 24 -> 20 24 14, 37 26 -> 37 26 16;
 * Wind's 20 00 -> 20 10 00). The crossover runs the screen with $0699 = 0, whose set $F7
 * writes no BG colours (the body stayed black), so weapon W_GET's colours go there. */
static void apply_get_palette(int k)
{
    const uint8_t *p = k_wpn[k - 1].game == 5 && s_mm5 ? s_mm5 + k_wpn[k - 1].pal_off : k_wpn[k - 1].pal;
    uint8_t c1 = p[1] & 0x3F, c2 = p[2] & 0x3F, mid = c2, dark;
    if ((c2 & 0x0F) >= 0x0D) dark = 0x0F;                       /* (a black: keep it) */
    else if (c2 >= 0x10) dark = (uint8_t)(c2 - 0x10);
    else { mid = (uint8_t)(c2 + 0x10); dark = c2; }             /* as Wind's 20 00 -> 20 10 00 */
    W(0x0364, 0x0F); W(0x0365, c1); W(0x0366, mid); W(0x0367, dark);
    W(0x46, 1);
}
static int on_palette(uint16_t addr)
{
    (void)addr;
    CycModRegs r; cyc_mod_regs(&r);
    if (s_on && R(W_GET) >= 1 && R(W_GET) <= WPN_COUNT && r.a == 0xF7) { apply_get_palette(R(W_GET)); return 1; }
    int k = sel();
    if (!k && s_on) k = k_of(s_stash);
    if (s_on && R(W_GET) >= 1 && R(W_GET) <= WPN_COUNT && r.a == 0xAF) k = R(W_GET);   /* weapon get: $AF + $0699 (0) */
    else if (!k || r.a != PAL_SET) return 0;
    apply_palette(k);
    return 1;
}

/* the 16 bytes of a weapon tile as MM6 shows it: MM1's sprite tiles drawn with
 * palettes 0-1 (Mega Man's, MM6 order 0F 0F light dark) have their pixel values
 * 1/2/3 remapped to 2/3/1 (MM1 order 0F light dark 0F): low plane = high, high
 * plane = low ^ high (gen_weapon_data.py, WpnSet.raw) */
static void tile_bytes(int k, uint32_t off, int raw, uint8_t out[16])
{
    const uint8_t *src = src_of(k) + off;
    if (k_wpn[k - 1].game != 1 || raw) { memcpy(out, src, 16); return; }
    for (int r = 0; r < 8; ++r) { out[r] = src[8 + r]; out[8 + r] = (uint8_t)(src[r] ^ src[8 + r]); }
}
static void poke_tile(int k, uint32_t off, int raw, uint16_t addr)
{
    uint8_t t[16];
    tile_bytes(k, off, raw, t);
    for (int b = 0; b < 16; ++b) cyc_mod_chr_poke((uint16_t)(addr + b), t[b]);
}
void wpn_tile_copy(int k, int t, int dst, int on)
{
    if (k < 1 || k > WPN_COUNT || !src_of(k) || t < 0x71 || t - 0x71 >= k_wpn[k - 1].ntiles) return;
    if (on) { poke_tile(k, k_wpn[k - 1].tile[t - 0x71], k_wpn[k - 1].nsets && k_wpn_set[k_wpn[k - 1].set].raw, (uint16_t)(0x1000 + 16 * dst)); return; }
    for (int b = 0; b < 16; ++b) cyc_mod_chr_poke((uint16_t)(0x1000 + 16 * dst + b), 0);
}

/* ---- shot tiles $71-$7F (every stage frame, 3F:E41C) ---------------------- */
static void poke_tiles(int k)
{
    const WpnInfo *w = &k_wpn[k - 1];
    const WpnDef *d = def_of(k);
    if (w->nsets) {                                             /* MM5: the tile set the weapon shows now */
        int set = d && d->tileset ? d->tileset() : 0;
        if (set < 0 || set >= w->nsets) set = 0;
        const WpnSet *st = &k_wpn_set[w->set + set];
        for (int t = 0; t < st->n; ++t) poke_tile(k, k_wpn_tset[st->first + t], st->raw, (uint16_t)(0x1710 + 16 * t));
        return;
    }
    for (int t = 0; t < w->ntiles; ++t)
        for (int b = 0; b < 16; ++b) cyc_mod_chr_poke((uint16_t)(0x1710 + 16 * t + b), src_of(k)[w->tile[t] + b]);
}
void wpn_draw_frame(int k, int kind, int anim, int x, int y, int right)
{
    if (k < 1 || k > WPN_COUNT || !src_of(k) || kind < 0 || kind >= k_wpn[k - 1].nkinds) return;
    const WpnKind *kd = &k_wpn_kind[kind_index(k, kind)];
    if (anim < 0 || anim >= kd->frames) return;
    const WpnFrame *fr = &k_wpn_frame[kd->frame + anim];
    int sx = x - wpn_cam_x();
    for (int i = 0; i < fr->n; ++i) {
        const WpnSpr *sp = &k_wpn_spr[fr->spr + i];
        int dx = right ? -sp->x - 8 : sp->x;
        wpn_oam(sx + dx, y + sp->y, sp->tile, sp->attr ^ (right ? 0x40 : 0));
    }
}
static int on_frame(uint16_t addr)
{
    (void)addr;
    /* QA: MM6_WPN_EQUIP=k (1-49) keeps weapon k equipped while the player is in play (routes
     * cannot press L / R; owned weapons only: pair it with MM6_WPN_BEATEN) */
    const char *eq = s_on ? getenv("MM6_WPN_EQUIP") : NULL;
    if (eq) {
        int qk = atoi(eq);
        if (qk >= 1 && qk <= WPN_COUNT && sel() != qk && R(0x03A0) == 0x04 && en_get(qk) != 0x80)
            mm6_weapons_equip(is_shared(qk) ? 0xA0 + qk - 33 : val_of(qk), 1);   /* VIRT5 (below) */
    }
    if (s_on && getenv("MM6_WPN_FULL") && R(0x03A0) == 0x04)    /* QA: owned weapons kept full (routes that fire all fight) */
        for (int qk = 1; qk <= WPN_COUNT; ++qk) if (src_of(qk) && !is_shared(qk) && en_get(qk) != 0x80) en_set(qk, 0x1B);
    int k = sel();
    if (k && src_of(k) && R(0x07F8) == R(0x07F9)) poke_tiles(k);
    if (s_on && k != s_tbl_k) boss_tables(1);
    if (s_on) frz_tick();
    if (s_on && R(W_FROZEN) == 2 && !wpn_count(23, -1)) W(W_FROZEN, 0);   /* Flash Stopper lost (death, scene) */
    return 0;
}

/* ---- ownership (3B:BA3F, stage entry: MM6 refills its weapons) ------------- */
/* boss k-1 beaten gives weapon k (1-16); MM3: Rush Coil from the start, Rush
 * Jet with Needle Man (boss 8), Rush Marine with Shadow Man (boss 15); MM2
 * (boss_beaten_mask_hi $C281): Item-1 with Heat Man (0), Item-2 with Air Man
 * (1), Item-3 with Flash Man (5). MM4 boss j (16 + j) gives weapon 23 + j;
 * MM4's adaptor items lie in Dive Man's (Wire) and Pharaoh Man's (Balloon)
 * stages: here they come with those stages' bosses (22, 19). MM1 (43-49):
 * boss 32 + j gives {43, 45, 46, 47, 48, 44}[j] (mm6_bosses_weapon), the Magnet
 * Beam (49) is the pickup in Elec Man's stage (s1_magnet). */
static int owned_by(uint64_t beaten, int k)
{
    if (!src_of(k)) return 0;
    static const uint8_t k_mm1_boss[6] = {32, 37, 33, 34, 35, 36};   /* weapons 43-48: Cut Guts Ice Bomb Fire Elec */
    if (k == 49) return s1_magnet;
    if (k >= MM6_WEAPONS_MM1_FIRST) return beaten >> k_mm1_boss[k - MM6_WEAPONS_MM1_FIRST] & 1;
    if (k == 41) return beaten >> 28 & 1;                       /* MM5: Super Arrow with Star Man's weapon get */
    if (k == 42) return s5_letters == 0xFF;                      /* MM5 Beat: all eight letter plates (M E G A M A N V) */
    if (k >= 33) return beaten >> (24 + k - 33) & 1;
    if (k == 31) return beaten >> 22 & 1;
    if (k == 32) return beaten >> 19 & 1;
    if (k >= 23) return beaten >> (16 + k - 23) & 1;
    if (k <= 16) return beaten >> (k - 1) & 1;
    if (k >= 20) return beaten >> (k == 20 ? 0 : k == 21 ? 1 : 5) & 1;
    return k == 17 ? 1 : k == 18 ? beaten >> 8 & 1 : beaten >> 15 & 1;
}
static int on_stage_entry(uint16_t addr)
{
    (void)addr;
    if (!s_on) return 0;
    uint64_t beaten = mm6_bosses_beaten();
    const char *qa = getenv("MM6_WPN_BEATEN");                   /* QA: hex mask of bosses counted as beaten here */
    if (qa) beaten |= (uint64_t)strtoull(qa, NULL, 16);
    if ((qa = getenv("MM6_WPN_LETTERS")) != NULL) s5_letters |= (uint8_t)strtoul(qa, NULL, 16);   /* QA: Beat plates */
    if (getenv("MM6_WPN_MAGNET")) s1_magnet = 1;                 /* QA: MM1's Magnet Beam picked up */
    const int keep = mm6_wily2_keep_ammo() || mm6_wily3_keep_ammo();   /* MM2 / [S3] MM3 Wily chained: energy carried over */
    for (int k = 1; k <= WPN_COUNT && !keep; ++k) en_set(k, owned_by(beaten, k) ? 0x1B : 0x80);
    W(W_FROZEN, 0); s_stash = 0; W(W_GET, 0); W(W4_RAIN_HIT, 0); W(W4_RAIN_HIT + 1, 0); W(W4_RAIN_SHOW, 0);
    s_page = 0; s_pending = 0; s_ncols = 0; s_swapped = 0; s_pick = 0;
    memset(s1_frz, 0, sizeof s1_frz);
    f_mask = f_owner = f_proxy = f_new = f_held = 0; memset(f_bank, 0, sizeof f_bank);   /* [B1b] */
    return keep;                                                 /* keep: RTS, MM6's own refill skipped too */
}
const char *mm6_weapons_name(int k) { return k >= 1 && k <= WPN_COUNT && src_of(k) ? k_wpn[k - 1].name : NULL; }

/* ---- MM6's weapon-get screen (3B:BD1B) for an MM2 boss --------------------
 * mm6_crossover's stage overrides make F700[0] = 0 (the screen runs with the
 * buster as a stand-in until its demo) and put the MM2 name in text list $60.
 * $0698 (free) = k while it runs: its palette $AF+$0699 becomes the MM2
 * colours, and 3B:BE42 (after the grant and the gfx load) selects the MM2
 * weapon for the demo, which fires through the 856A hook. */
void mm6_weapons_get(int k) { if (s_on && k >= 1 && k <= WPN_COUNT) W(W_GET, k); }
static int on_get_demo(uint16_t addr)
{
    (void)addr;
    int k = R(W_GET);
    if (!s_on || k < 1 || k > WPN_COUNT || !src_of(k)) return 0;
    sel5(k);
    W(0x0699, val_of(k)); en_set(k, 0x1B);
    poke_tiles(k);
    return 0;
}

void mm6_weapons_grant(int k)
{
    if (s_on && k >= 1 && k <= WPN_COUNT && src_of(k)) en_set(k, 0x1B);
}

/* ---- the weapon menu: one strip of columns, scrolled left / right ---------- */
static const char *const k_page1_name[10] = {"M.BUSTER", "Y.SPEAR", "W.STORM", "B.ATTACK", "F.BLAST",
                                             "PLANT.B", "KNIGHT.C", "SILVER.T", "C.FLASH", "BEAT"};
static const uint8_t k_page1_icon[10][4] = {{0x70, 0x71, 0x72, 0x73}, {0x6E, 0x6F, 0x7E, 0x7F}, {0x6C, 0x6D, 0x7C, 0x7D},
    {0x48, 0x49, 0x58, 0x59}, {0x4C, 0x4D, 0x5C, 0x5D}, {0x68, 0x69, 0x78, 0x79}, {0x66, 0x67, 0x76, 0x77},
    {0x6A, 0x6B, 0x7A, 0x7B}, {0x4A, 0x4B, 0x5A, 0x5B}, {0x74, 0x75, 0xE6, 0xE7}};
/* BG tiles $B0-$D7 (4 per screen cell 0-9): never used by the menu screen ($80-$E5 are free; mm6_tanks.c
 * has $A4-$AB, mm6_exit.c $AC) */
#define ICON_TILE 0xB0

static uint8_t font(char c)
{
    if (c >= '0' && c <= '9') return (uint8_t)(1 + c - '0');
    if (c >= 'A' && c <= 'Z') return (uint8_t)(0x20 + c - 'A');
    return c == '.' ? 0x46 : 0;
}
/* sprite tiles of weapon k's icon frame -> 16x16 of BG tiles ICON_TILE + 4 * cell .. */
static void poke_icon(int k, int cell)
{
    const WpnInfo *w = &k_wpn[k - 1];
    uint8_t px[16][16];
    memset(px, 0, sizeof px);
    for (int i = 0; i < w->nicon; ++i) {
        const WpnIconSpr *sp = &k_wpn_icon[w->icon + i];
        for (int r = 0; r < 8; ++r)
            for (int c = 0; c < 8; ++c) {
                int sr = sp->attr & 0x80 ? 7 - r : r, sc = sp->attr & 0x40 ? 7 - c : c;
                const uint8_t *src = src_of(k);
                int v = (src[sp->off + sr] >> (7 - sc) & 1) | (src[sp->off + 8 + sr] >> (7 - sc) & 1) << 1;
                if (w->game == 1 && (sp->attr & 3) < 2 && v) v = v == 3 ? 1 : v + 1;   /* MM1 colour order (tile_bytes) */
                int y = sp->y + 8 + r, x = sp->x + 8 + c;
                if (v && x >= 0 && x < 16 && y >= 0 && y < 16) px[y][x] = (uint8_t)v;
            }
    }
    for (int q = 0; q < 4; ++q)
        for (int r = 0; r < 8; ++r) {
            uint8_t lo = 0, hi = 0;
            for (int c = 0; c < 8; ++c) {
                int v = px[(q >> 1) * 8 + r][(q & 1) * 8 + c];
                lo |= (uint8_t)((v & 1) << (7 - c)); hi |= (uint8_t)((v >> 1 & 1) << (7 - c));
            }
            uint16_t a = (uint16_t)((ICON_TILE + 4 * cell + q) * 16 + r);
            cyc_mod_chr_poke(a, lo); cyc_mod_chr_poke((uint16_t)(a + 8), hi);
        }
}
static void put(int row, int col, const uint8_t *t, int n) { cyc_mod_ciram_upload((size_t)(row * 32 + col), t, (size_t)n); }

/* The menu is one strip of 5-row columns, two of them on the screen (MM6's ten cells: column 0 = cells
 * 0-4, column 1 = cells 5-9). Strip order: MM1, MM2, MM3, MM4, MM5, MM6, then Rush + the items (Rush
 * Coil / Jet / Marine, MM4's Wire / Balloon | MM2's Items 1-3, MM5's Super Arrow and Beat). The MM1
 * column starts with MM6's buster (also kept in MM6's own column, which must stay native). Entries: 1-49 a
 * crossover weapon, NAT(n) MM6's own menu position n, 0 none. A column with nothing owned is left out
 * (MM6's two always stay). Left on the left column / Right on the right one scrolls one column
 * (38:9477, before MM6 toggles the column); at the strip's ends the press does nothing.
 * While the menu is open, $0688-$0691 hold the shown cells' energies (MM6's view: its cursor, skip of
 * $80 cells and highlight work unchanged); MM6's own ten are kept in s_nat while a cell shows another
 * entry (s_swapped), and put back at the close (38:958E), where the cell chosen (s_pick, taken at
 * 38:9477 on A / Start) is applied: a crossover weapon after the close (s_pending, 38:95F8), one of MM6's
 * by its own $0699. */
#define NAT(n) (100 + (n))
#define NCOLS 14
#define COL_MM6 10
static const uint8_t k_strip[NCOLS][5] = {
    {NAT(0), 43, 44, 45, 46}, {47, 48, 49, 0, 0},                           /* MM1 (the buster first, as in MM6's) */
    {1, 2, 3, 4, 5}, {6, 7, 8, 0, 0},                                       /* MM2 */
    {9, 10, 11, 12, 13}, {14, 15, 16, 0, 0},                                /* MM3 */
    {23, 24, 25, 26, 27}, {28, 29, 30, 0, 0},                               /* MM4 */
    {33, 34, 35, 36, 37}, {38, 39, 40, 0, 0},                               /* MM5 */
    {NAT(0), NAT(1), NAT(2), NAT(3), NAT(4)}, {NAT(5), NAT(6), NAT(7), NAT(8), NAT(9)},   /* MM6 */
    {17, 18, 19, 31, 32}, {20, 21, 22, 41, 42},                             /* Rush + items */
};
static const char *const k_col_name[NCOLS / 2] = {"MM1", "MM2", "MM3", "MM4", "MM5", "MM6", "RUSH"};
/* savestate: the strip (s_ncols = 0: menu shut), the left column shown, MM6's own energies, the pick */


static int ent_cross(int e) { return e >= 1 && e <= WPN_COUNT && src_of(e); }
static int cell_entry(int i)
{
    if (i < 0 || i > 9) return 0;
    if (!s_ncols) return NAT(i);
    int e = k_strip[s_cols[s_view + i / 5]][i % 5];
    return e >= NAT(0) || ent_cross(e) ? e : 0;
}
static int entry_cell(int e) { for (int i = 0; i < 10; ++i) if (cell_entry(i) == e) return i; return -1; }
/* entry e's energy while it is not shown ($80 = not owned) */
static int ent_energy(int e) { return e >= NAT(0) ? s_nat[e - NAT(0)] : ent_cross(e) ? en_get(e) : 0x80; }
/* strip column c has an owned entry (the energies stored: store_view) */
static int col_owned(int c)
{
    for (int r = 0; r < 5; ++r) {
        int e = k_strip[s_cols[c]][r];
        if (e == NAT(0) || (e >= NAT(0) ? s_nat[e - NAT(0)] != 0x80 : ent_cross(e) && en_get(e) != 0x80)) return 1;
    }
    return 0;
}
static int native_view(void) { return s_cols[s_view] == COL_MM6 && s_cols[s_view + 1] == COL_MM6 + 1; }

/* one menu cell: position i (column i/5, row i%5) */
static void draw_cell(int i)
{
    int c = i / 5, r = i % 5, row = 10 + 2 * r;
    int e = cell_entry(i), energy = R(0x0688 + i);
    int owned = e && energy != 0x80;
    uint8_t icon[4] = {0}, name[8] = {0}, bar[7] = {0};
    if (owned) {
        int n = e >= NAT(0) ? e - NAT(0) : -1;
        const char *nm = n >= 0 ? k_page1_name[n] : k_wpn[e - 1].name;
        if (n >= 0) memcpy(icon, k_page1_icon[n], 4);
        else for (int q = 0; q < 4; ++q) icon[q] = (uint8_t)(ICON_TILE + 4 * i + q);
        for (int q = 0; q < 8 && nm[q]; ++q) name[q] = font(nm[q]);
        int en = n == 0 ? 0x1B : energy, b = 0;          /* 38:9A2A */
        if (en < 0x80) {
            for (int q = 0; q < en >> 2; ++q) bar[b++] = 0x0F;
            bar[b++] = (uint8_t)(0x0C + (en & 3));
        }
        while (b < 7) bar[b++] = 0x0B;
    }
    int ic = c ? 18 : 4, tc = c ? 21 : 7;
    put(row, ic, icon, 2); put(row + 1, ic, icon + 2, 2);
    put(row, tc, name, 8); put(row + 1, tc, bar, 7);
}
/* row 9 (blank inside the weapon box): the game of each shown column, over the first column of a game
 * and over the left one; none while the strip is only MM6's own */
static void draw_labels(void)
{
    for (int c = 0; c < 2; ++c) {
        uint8_t t[8] = {0};
        int col = s_cols[s_view + c];
        const char *nm = s_ncols <= 2 || (c && col % 2) ? "" : col == NCOLS - 1 ? "ITEMS" : k_col_name[col / 2];
        for (int q = 0; q < 8 && nm[q]; ++q) t[q] = font(nm[q]);
        put(9, c ? 21 : 7, t, 8);
    }
}
/* MM6's BEAT letter plates (objects type $50 in slots 1-4, drawn over cell 9 while Beat is not owned)
 * are hidden while the cells are not MM6's own: $03B7 bit 0 (a redraw) and their OAM entries, drawn at
 * the open (tile $2D). s_oam_y[0] = the slots hidden here, s_oam_y[1 + i] = OAM entry i's y (0 = shown) */
static void plates(int show)
{
    for (int s = 1; s <= 4; ++s) {
        if (R(O_TYPE + s) != 0x50) continue;
        if (!show && !(R(O_FLAGS + s) & 1)) { W(O_FLAGS + s, R(O_FLAGS + s) | 1); s_oam_y[0] |= (uint8_t)(1 << s); }
        else if (show && (s_oam_y[0] >> s & 1)) { W(O_FLAGS + s, R(O_FLAGS + s) & ~1); s_oam_y[0] &= (uint8_t)~(1 << s); }
    }
    for (int i = 0; i < 64; ++i) {                              /* (drawn already: their OAM entries, tile $2D) */
        uint16_t a = (uint16_t)(0x0200 + 4 * i);
        if (!show && R(a + 1) == 0x2D && R(a) < 0xF0 && R(a + 3) >= 0x80 && !s_oam_y[1 + i]) { s_oam_y[1 + i] = R(a); W(a, 0xF8); }
        else if (show && s_oam_y[1 + i]) { W(a, s_oam_y[1 + i]); s_oam_y[1 + i] = 0; }
    }
}
/* the shown cells' energies back to their owners */
static void store_view(void)
{
    for (int i = 0; i < 10; ++i) {
        int e = cell_entry(i);
        if (e >= NAT(0)) s_nat[e - NAT(0)] = R(0x0688 + i);
        else if (e) en_set(e, R(0x0688 + i));
    }
}
static void set_view(int v)
{
    store_view();
    s_view = (uint8_t)v;
    for (int i = 0; i < 10; ++i) {
        int e = cell_entry(i), en = e ? ent_energy(e) : 0x80;
        W(0x0688 + i, en);
        if (e && e < NAT(0) && en != 0x80) poke_icon(e, i);
    }
    s_swapped = (uint8_t)!native_view();
    plates(!s_swapped);
    for (int i = 0; i < 10; ++i) draw_cell(i);
    draw_labels();
}
/* the strip of columns with something owned (MM6's live energies: the menu was just built) */
static void build_strip(void)
{
    s_ncols = 0;
    for (int c = 0; c < NCOLS; ++c) {
        int any = c == COL_MM6 || c == COL_MM6 + 1;
        for (int r = 0; r < 5 && !any; ++r) { int e = k_strip[c][r]; any = s_on && ent_cross(e) && en_get(e) != 0x80; }
        if (any) s_cols[s_ncols++] = (uint8_t)c;
    }
    for (int i = 0; i < 10; ++i) s_nat[i] = R(0x0688 + i);
    for (s_view = 0; !native_view(); ++s_view) {}
    s_swapped = 0; s_pick = 0;
    memset(s_oam_y, 0, sizeof s_oam_y);
}
/* old savestates (page menu): a page > 0 shown at the save (s_page, MM6's $0689-$0691 in s_saved; no
 * strip, so the move hook stays out); at the close the page's energies go back, MM6's own return and the
 * cell under the cursor is the pick */
static int legacy_k_at(int page, int i)
{
    int k = i < 1 || i > 9 ? 0 : page == 1 && i <= 8 ? i : page == 2 && i <= 8 ? 8 + i :
            page == 3 && i <= 3 ? 16 + i : page == 3 && i <= 5 ? 27 + i : page == 4 && i <= 3 ? 19 + i :
            page == 5 && i <= 8 ? 22 + i : page == 6 && i <= 8 ? 32 + i : page == 3 && (i == 6 || i == 7) ? 35 + i :
            page == 7 && i <= 7 ? 42 + i : 0;
    return k && src_of(k) ? k : 0;
}
static int legacy_flush(void)
{
    if (!s_page) return 0;
    int k = legacy_k_at(s_page, R(0x0699));
    for (int i = 1; i <= 9; ++i) { int q = legacy_k_at(s_page, i); if (q) en_set(q, R(0x0688 + i)); }
    for (int i = 0; i < 9; ++i) W(0x0689 + i, s_saved[i]);
    s_page = 0;
    build_strip();                                              /* (MM6's own in place: the close's restore) */
    return k ? k : -1;
}
static int menu_ok(void) { return s_on && !mm6_coop_ready(); }
static int on_menu_open(uint16_t addr)
{
    (void)addr;
    if (!menu_ok()) return 0;
    W(W_FROZEN, 0); W(W_COUNTER, 0);
    for (int s = 8; s <= 0x15; ++s) if (is_rush_plat(s)) wpn_plat_kill(s);   /* (924D removed him already) */
    s_page = 0;
    build_strip();
    int k = sel(), idx = -1;
    for (int c = 0; k && c < s_ncols && idx < 0; ++c)
        for (int r = 0; r < 5; ++r) if (k_strip[s_cols[c]][r] == k) idx = c;
    if (idx >= 0) {                                             /* a crossover weapon: its game's columns, cursor on it */
        int v = idx > 0 && s_cols[idx - 1] / 2 == s_cols[idx] / 2 ? idx - 1 : idx;
        if (v > s_ncols - 2) v = s_ncols - 2;
        set_view(v);
        int pos = entry_cell(k);
        W(0x06A4, 1); W(0x06A2, pos / 5); W(0x06A3, pos % 5); W(0x0699, pos);
    } else if (s_ncols > 2) draw_labels();
    return 0;
}
/* 3F:EAB3: MM6's tough enemies read damage from tables by weapon id
 * (EB42/EB52/EB62) where id E is 0 = immune. An MM2 shot is passed as the
 * buster (id 1), which those tables 1-2 treat as "damage = nibble" (table 0
 * stays immune to it, as to the buster). */
static int on_tough_hit(uint16_t addr)
{
    (void)addr;
    unsigned x = R(0x8F), v = R(0x056C + x);
    if (s_on && (v & 0xF0) == 0xE0) W(0x056C + x, 0x10 | (v & 0x0F));
    return 0;
}
/* 38:924D (Start -> pause menu): MM2 doesn't open the menu while a weapon
 * object is out (weapon_menu_wait_clear $C575): during Time Stopper, or with
 * an item platform out */
static int on_menu_block(uint16_t addr)
{
    (void)addr;
    if (!s_on) return 0;
    if (R(W_FROZEN) || item_out()) return 1;
    if (s_built4 && sel() == 24 && wpn_count(24, -1)) return 1;   /* MM4: no pause while Rain Flush runs */
    if (mm1_busy()) return 1;                                   /* MM1: no menu while a weapon shot is out ($60) */
    if (R(0x42) & 0x10)                                         /* MM3: Start removes Rush at once */
        for (int s = 8; s <= 0x15; ++s) if (is_rush_plat(s)) wpn_plat_kill(s);
    return 0;
}

/* MM1 (MM1_WEAPONS.md 1.2): the menu stays shut while the selected MM1 weapon
 * has a shot out ($60 != 0: a cutter, Fire Storm, a held Super Arm block, a
 * Magnet Beam...) */
static int mm1_busy(void)
{
    int k = sel();
    return s_built1 && k >= MM6_WEAPONS_MM1_FIRST && k <= 49 && wpn_count(k, -1) > 0;
}

/* ---- sprite draw (3F:E1DD, and E1E1 which the stage loop D1E4 calls directly):
 * Mega Man hidden while he rides Rush Marine (running twice is harmless) ---- */
static int on_draw(uint16_t addr)
{
    if (!s_on || cyc_mod_isolated()) return 0;
    mm6_rush_draw();
    W(W_OAM0, addr == 0xE1E1 ? R(0x8C) : 0);                    /* where the pass starts (mm6_crossover4.c's split) */
    if (addr == 0xE1E1) {                                       /* $8C = the OAM index here (E1DD clears it after its hook) */
        const WpnDef *d = def_of(sel());
        if (d && d->tileset && R(0x07F8) == R(0x07F9)) poke_tiles(sel());   /* MM5 tile sets: as the objects left them */
        if (d && d->draw) d->draw();
        if (d && d->draw && mm6_weapons_foe_shots(sel()) > 0) { foe_enter(); d->draw(); foe_leave(); }   /* [B1b] the foe's */
        mm6_wpn4_rain_show_draw();
    }
    return 0;
}
/* 38:9477, the weapon row after a new press (and after MM6 skips a $80 cell: then $42 has no Left /
 * Right bit). A / Start: the cell chosen. Left / Right at the screen's edge: the strip scrolls one
 * column and $06A2 is pre-toggled, so MM6's own toggle keeps the cursor in the same screen column and
 * re-runs its skip and highlight (38:9441). */
static int on_menu_move(uint16_t addr)
{
    (void)addr;
    if (!menu_ok() || !s_ncols) return 0;
    int b = R(0x42);
    if (b & 0x90) { s_pick = (uint8_t)cell_entry(R(0x0699)); return 0; }
    if (!(b & 3)) return 0;
    int col = R(0x06A2) & 1, dir = b & 1 ? 1 : -1, t = s_view + col + dir;
    store_view();
    while (t >= 0 && t < s_ncols && !col_owned(t)) t += dir;    /* (MM6's right column with nothing owned) */
    if (t < 0 || t >= s_ncols) { W(0x42, 0); return 0; }       /* the strip's end */
    if (t == s_view + (col ^ 1)) return 0;                     /* the other shown column: MM6's toggle */
    int v = dir > 0 ? t - 1 : t;
    if (v > s_ncols - 2) v = s_ncols - 2;
    if (v < 0) v = 0;
    set_view(v);
    W(0x06A2, (t - v) ^ 1);                                    /* MM6 toggles it to the target's screen column */
    return 0;
}
static int on_menu_close(uint16_t addr)
{
    (void)addr;
    if (!menu_ok()) return 0;
    W(W_COUNTER, 0);
    int lk = legacy_flush();
    if (!s_ncols) return 0;
    int pick = lk > 0 ? lk : lk < 0 ? 0 : s_pick;
    store_view();
    for (int i = 0; i < 10; ++i) W(0x0688 + i, s_nat[i]);   /* MM6's own back in place */
    plates(1);
    s_ncols = 0; s_swapped = 0; s_pick = 0;
    if (pick >= NAT(0)) W(0x0699, pick - NAT(0));               /* one of MM6's: its close loads it (95E2) */
    else if (pick) { s_pending = (uint8_t)pick; W(0x0699, 0); }
    return 0;
}
static int on_menu_closed(uint16_t addr)
{
    (void)addr;
    int k = s_pending;
    if (!s_on || !k) return 0;
    s_pending = 0;
    if (R(0x0699) != val_of(k)) for (int i = 0; i < 7; ++i) W(W_MISC + i, 0);
    W(W_TIMER, 0); W(W_CHARGE, 0);                             /* a weapon chosen: its scratch starts clean */
    sel5(k);
    W(0x0699, val_of(k)); W(0xAE, PAL_SET);
    apply_palette(k);
    poke_tiles(k);
    return 0;
}

/* ---- scenes (39:9AC4 reloads gfx by $0699; 9AE5 is its RTS) ---------------- */
static int on_scene(uint16_t addr)
{
    if (!s_on) return 0;
    if (addr == 0x9AC4) {
        if (sel()) { s_stash = (uint8_t)R(0x0699); W(0x0699, 0); }
    } else if (s_stash) {
        W(0x0699, s_stash); s_stash = 0;
    }
    return 0;
}

/* ---- damage ---------------------------------------------------------------- */
/* MM2 damage tables (headerless PRG offsets): enemies by MM2 type, bosses by boss id */
static const uint32_t k_enemy_tbl[9] = {0x3E998, 0x3EA14, 0x3EA8C, 0x3EB04, 0x3EB7C, 0x3EBF4, 0, 0x3ECE4, 0x3EC6C};
static const uint32_t k_boss_tbl[9] = {0x2E942, 0x2E950, 0x2E95E, 0x2E96C, 0x2E97A, 0x2E988, 0, 0x2E9A4, 0x2E996};
int mm6_weapons_mm2_damage(int mm2_type, int boss, uint8_t shot)
{
    int k = sel();
    if (!k || k > 8 || !s_mm2 || (shot >> 4) != 0xE) return -1;
    if (k == 6) return 0;                                       /* Time Stopper: no shots */
    if (boss >= 0) {
        if (boss > 13) return 0;
        if (k == 1) {                                          /* Atomic: full entry first (0 / $FF) */
            int full = s_mm2[k_boss_tbl[1] + boss];
            if (!full || full == 0xFF) return 0;
            int lvl = shot & 0x0F;
            return lvl >= 3 ? full : lvl == 2 ? 3 * s_mm2[k_boss_tbl[0] + boss] : s_mm2[k_boss_tbl[0] + boss];
        }
        int v = s_mm2[k_boss_tbl[k] + boss];
        return v == 0xFF ? 0 : v;
    }
    if (mm2_type < 0 || mm2_type > 0x77) return 0;
    if (k == 1) {
        int lvl = shot & 0x0F;
        return lvl >= 3 ? s_mm2[k_enemy_tbl[1] + mm2_type] : (lvl == 2 ? 3 : 1) * s_mm2[k_enemy_tbl[0] + mm2_type];
    }
    return s_mm2[k_enemy_tbl[k] + mm2_type];
}

/* MM3 damage tables (bank $0A, headerless PRG): $A100 buster, $A200 Needle,
 * $A300 Magnet, $A400 Gemini, $A500 Hard, $A600 Top, $A700 Snake, $A800 Spark,
 * $A900 Shadow, indexed by the enemy's routine (bank $00 $A100 + global id) */
int wpn3_damage(int k, int mm3_type)
{
    if (!s_mm3 || k < 9 || k > 19 || mm3_type < 0 || mm3_type > 0xFF) return -1;
    unsigned tbl = k <= 16 ? 0x14200u + 0x100u * (unsigned)(k - 9) : 0x14100u;
    return s_mm3[tbl + s_mm3[0x0100u + (unsigned)mm3_type]];
}
int mm6_weapons_mm3_damage(int mm3_type, uint8_t shot)
{
    int k = sel();
    if (k < 9 || k > 19 || (shot >> 4) != 0xE) return -1;
    return wpn3_damage(k, mm3_type);
}
/* MM3 bosses' damage row (P GE NE HA MA TO SN SP SH) index of the selected weapon */
int mm6_weapons_mm3_index(void)
{
    static const int8_t k_idx[11] = {2, 4, 1, 3, 5, 6, 7, 8, 0, 0, 0};
    int k = sel();
    return k >= 9 && k <= 19 ? k_idx[k - 9] : -1;
}

/* MM4 damage tables (bank $20 | weapon id, $B700 + entity type) */
static const uint8_t k_mm4_id[10] = {0xC, 0x4, 0x9, 0xB, 0x8, 0xA, 0x7, 0xD, 0x5, 0x6};   /* weapons 23-32 */
int mm6_weapons_mm4_index(void)
{
    int k = sel();
    return k >= 23 && k <= 32 ? k_mm4_id[k - 23] : -1;
}
int mm6_weapons_mm4_damage(int mm4_type, uint8_t shot)
{
    int id = mm6_weapons_mm4_index();
    if (id < 0 || (shot >> 4) != 0xE || !s_mm4) return -1;
    int v = wpn4_tbl(id == 0xC ? 0 : id, mm4_type);             /* Flash Stopper fires buster pellets */
    if (v < 0) return 0;
    if (id == 0xB && (shot & 0x0F) >= 3 && v < 0x80) v = 3 * v > 0x7F ? 0x7F : 3 * v;   /* full Pharaoh Shot */
    return v;
}

/* MM5 damage tables (bank w, $A800 + type; Beat: bank $0C), headerless PRG */
static const int8_t k_mm5_id[10] = {7, 1, 6, 2, 9, 8, 4, 3, 5, 0xC};   /* weapons 33-42 */
int mm6_weapons_mm5_index(void)
{
    int k = sel();
    return is5(k) ? k_mm5_id[k - 33] : -1;
}
int wpn5_tbl(int id, int t)
{
    if (!s_mm5 || id < 0 || id > 0xC || t < 0 || t > 0xFF) return -1;
    return s_mm5[(unsigned)id * 0x2000u + 0x0800u + (unsigned)t];
}
const uint8_t *wpn5_rom(void) { return s_built5 ? s_mm5 : NULL; }
int mm6_weapons_mm5_damage(int mm5_type, uint8_t shot)
{
    int id = mm6_weapons_mm5_index();
    if (id < 0 || (shot >> 4) != 0xE || !s_mm5) return -1;
    if (id == 0xC && (shot & 0x0F) == 1) {                     /* MM5's buster pellet (B while Beat is out; Beat hits $E2) */
        int v = wpn5_tbl(0, mm5_type);
        return v > 0 ? 1 : 0;
    }
    int v = wpn5_tbl(id, mm5_type);
    return v < 0 ? 0 : v;
}
int mm6_weapons_mm5_gravity_kill(int slot)
{
    return slot >= 8 && slot <= 0x15 && sel() == 33 && wpn_count(33, -1) > 0;
}
int mm6_weapons_mm1_magnet(void) { return s1_magnet; }
void mm6_weapons_mm1_set_magnet(int on) { s1_magnet = on ? 1 : 0; }
void mm6_weapons_mm1_magnet_pickup(void)
{
    int had = s1_magnet;
    s1_magnet = 1;
    if (s_on && (!had || en_get(49) == 0x80)) mm6_weapons_grant(49);   /* MM1 item $42: $71 = 28 */
}
/* MM1 damage tables (fixed bank F:$FC51 + $3B * id, 59 entries by ai_type $00-$3A;
 * pointers 05:$BF44): id 0 buster, 1 Cutter, 2 Ice, 3 Bomb, 4 Fire, 5 Thunder,
 * 6 Super Arm; the Magnet Beam (7) has none (it never collides) */
int mm6_weapons_mm1_tbl(int id, int mm1_type)
{
    if (!s_mm1 || id < 0 || id > 6 || mm1_type < 0 || mm1_type > 0x3A) return -1;
    return s_mm1[0x1C000u + 0x3C51u + 0x3Bu * (unsigned)id + (unsigned)mm1_type];
}
/* the selected MM1 weapon as MM1's weapon id $5F (1 C, 2 I, 3 B, 4 F, 5 E, 6 G, 7 M), -1 none */
int mm6_weapons_mm1_index(void)
{
    static const int8_t k_id[7] = {1, 6, 2, 3, 4, 5, 7};   /* weapons 43-49 */
    int k = sel();
    return k >= MM6_WEAPONS_MM1_FIRST && k <= 49 ? k_id[k - MM6_WEAPONS_MM1_FIRST] : -1;
}
int mm6_weapons_mm1_damage(int mm1_type, uint8_t shot)
{
    int id = mm6_weapons_mm1_index();
    if (id < 0 || (shot >> 4) != 0xE || !s_mm1) return -1;
    if (id == 7) return 0;
    int v = mm6_weapons_mm1_tbl(id, mm1_type);
    return v < 0 ? 0 : v;
}
int mm6_weapons_mm5_has_letter(int j) { return j >= 0 && j < 8 && (s5_letters >> j & 1); }
int mm6_weapons_mm5_letters(void) { return s5_letters; }
void mm6_weapons_mm5_set_letters(int mask) { s5_letters = (uint8_t)mask; }
void mm6_weapons_mm5_letter(int j)
{
    if (j >= 0 && j < 8) s5_letters |= (uint8_t)(1u << j);
    if (s_on && en_get(42) & 0x80 && owned_by(mm6_bosses_beaten(), 42)) mm6_weapons_grant(42);
}
/* F's mm6_enemies.c defines the real one: MM5 object type in that slot (bosses included), -1 = none */
__attribute__((weak)) int mm6_enemies_mm5_type(int slot) { (void)slot; return -1; }

/* ---- host controls (mm6_host.c): L/R cycling and the X buster button -------- */
/* MM5 / MM1 weapons share $0699 = $3E: cycle() names shared weapon 33 + j as
 * the virtual value $A0 + j (distinct per weapon, $A0-$B0), which equip() accepts */
#define VIRT5 0xA0
static int value_k(int v) { return v >= VIRT5 && v < VIRT5 + SHARED_N ? 33 + v - VIRT5 : k_of(v); }
int mm6_weapons_value_k(int v) { return v >= 0 && v <= 9 ? 0 : value_k(v); }
int mm6_weapons_busy(void)
{
    if (!s_on) return 0;
    if (R(W_FROZEN) || item_out()) return 1;
    if (s_built4 && sel() == 24 && wpn_count(24, -1)) return 1;
    if (s_built5 && sel() == 33 && wpn_count(33, -1)) return 1;  /* Gravity Hold's flash */
    if (s_built5 && sel() == 38 && R(W_TIMER)) return 1;         /* Charge Kick mid-kick */
    if (mm1_busy()) return 1;
    return 0;
}
int mm6_weapons_cycle(int value, int step)
{
    int list[80], n = 0;                                        /* the menu strip's order */
    for (int c = 0; c < NCOLS; ++c)
        for (int r = 0; r < 5 && n < 80; ++r) {
            int e = k_strip[c][r];
            if (e >= NAT(0)) { int i = e - NAT(0); if (i ? R(0x0688 + i) != 0x80 : !n) list[n++] = i; }   /* (the buster once: first) */
            else if (s_on && ent_cross(e) && en_get(e) != 0x80) list[n++] = is_shared(e) ? VIRT5 + e - 33 : val_of(e);
        }
    int cur = -1, want = value == VAL5 && s5_cur >= 1 && s5_cur <= SHARED_N ? VIRT5 + s5_cur - 1 : value;
    for (int i = 0; i < n; ++i) if (list[i] == want) cur = i;
    if (cur < 0) cur = 0;
    else if (n < 2) return value;
    int nx = ((cur + (step < 0 ? -1 : 1)) % n + n) % n;
    return list[nx];
}
void mm6_weapons_leave(void)
{
    if (!s_on) return;
    for (int s = 8; s <= 0x15; ++s) if (is_rush_plat(s)) wpn_plat_kill(s);
    W(W_TIMER, 0);                                               /* (Charge Kick's kick state) */
}
int mm6_weapons_equip(int value, int fresh)
{
    int k = value_k(value);
    if (!s_on || !k || !src_of(k)) return 0;
    if (fresh) { for (int i = 0; i < 7; ++i) W(W_MISC + i, 0); W(W_TIMER, 0); W(W_CHARGE, 0); }
    sel5(k);
    W(0x0699, val_of(k)); W(0xAE, PAL_SET);
    apply_palette(k);
    poke_tiles(k);
    return 1;
}

/* ---- tanks (mm6_tanks.c) ------------------------------------------------------ */
/* nonzero while the menu's cells show other than MM6's own ten (they are in s_nat then) */
int mm6_weapons_page(void) { return s_on && s_ncols ? s_swapped : 0; }
/* one capsule unit (MM6 3B:94F6: + 1, $FF empty -> 0, stop at $1B), -1 = not owned / full */
static int unit_of(int v) { if (v == 0x80) return -1; int n = (v + 1) & 0xFF; return n >= 0x1C ? -1 : n; }
/* mm6_exit.c: the energies of weapons 1-n ($80 not owned), and putting them back on weapons
 * owned now (a weapon not owned then keeps its energy) */
void mm6_weapons_energies(uint8_t *out, int n)
{
    for (int k = 1; k <= n; ++k) out[k - 1] = k <= WPN_COUNT && s_on && src_of(k) ? en_get(k) : 0x80;
}
void mm6_weapons_set_energies(const uint8_t *in, int n)
{
    for (int k = 1; k <= n && k <= WPN_COUNT; ++k)
        if (s_on && src_of(k) && in[k - 1] != 0x80 && en_get(k) != 0x80) en_set(k, in[k - 1]);
}
int mm6_weapons_refill_all(int dry)
{
    if (!s_on) return 0;
    int any = 0;
    for (int k = 1; k <= WPN_COUNT; ++k) {
        if (!src_of(k)) continue;
        int cell = s_ncols ? entry_cell(k) : -1;                 /* shown in the menu now: its cell */
        int n = unit_of(cell >= 0 ? R(0x0688 + cell) : en_get(k));
        if (n < 0) continue;
        any = 1;
        if (dry) continue;
        if (cell >= 0) W(0x0688 + cell, n); else en_set(k, n);
    }
    if (mm6_weapons_page())                                      /* MM6's own, kept while other cells show */
        for (int i = 1; i <= 9; ++i) {
            int cell = entry_cell(NAT(i)), n = unit_of(cell >= 0 ? R(0x0688 + cell) : s_nat[i]);
            if (n < 0) continue;
            any = 1;
            if (dry) continue;
            if (cell >= 0) W(0x0688 + cell, n); else s_nat[i] = (uint8_t)n;
        }
    return any;
}

/* ---- [B1b] the hostile owner (mm6_weapons.h) ---------------------------------- */
void mm6_weapons_foe_set(int owner, int proxy, int dmg)
{
    if (!owner) {
        for (int s = 1; s <= 7; ++s) if (foe_slot(s)) wpn_kill(s);
        f_mask = 0; f_new = f_held = 0; memset(f_bank, 0, sizeof f_bank);
    }
    f_owner = (uint8_t)(owner >= 8 && owner <= 0x15 ? owner : 0);
    f_proxy = (uint8_t)(proxy >= 8 && proxy <= 0x15 ? proxy : 0);
    f_dmg = (uint8_t)(dmg & 0x0F);
}
int mm6_weapons_foe_can(int k)
{
    const WpnDef *d = s_on ? def_of(k) : NULL;
    return d && d->fire && d->shot;
}
int mm6_weapons_foe_fire(int k, int pad_new, int pad_held)
{
    const WpnDef *d = s_on && f_owner && !s_foe ? def_of(k) : NULL;
    if (!d || !d->fire) return 0;
    f_new = (uint8_t)pad_new; f_held = (uint8_t)pad_held;
    s_foe_x = R(O_XPAGE + f_owner) << 8 | R(O_X + f_owner);
    int n0 = mm6_weapons_foe_shots(-1);
    foe_enter();
    int r = d->fire(k);
    foe_leave();
    if (r && !d->silent) SOUND(0x23);
    return r || mm6_weapons_foe_shots(-1) > n0;                 /* (shields etc. fire with no pose: 0) */
}
int mm6_weapons_foe_energy(int k)
{
    if (k >= 1 && k <= WPN_COUNT) return wpn_energy(k);
    if (k) return -1;
    int v = R(0x0699);                                          /* MM6's own: the buster gates on Mega Man's hp (MM1) */
    if (!v) return R(0x03E5) && !(R(0x03E5) & 0x80) ? R(0x03E5) : -1;
    uint8_t e = v <= 9 ? R(0x0688 + v) : 0xFF;
    return e >= 0x80 ? -1 : e;
}
int mm6_weapons_foe_shots(int k)
{
    int n = 0;
    for (int s = 1; s <= 7; ++s) {
        if (!foe_slot(s) || R(S_AUX + s - 1) == EXPL_MARK) continue;
        int ki = R(S_KIND + s - 1) - 1;
        n += k < 1 || k > WPN_COUNT || (ki >= k_wpn[k - 1].kind && ki < k_wpn[k - 1].kind + k_wpn[k - 1].nkinds);
    }
    return n;
}
#define FOE_SS_LEN (6 + F_BANK_N)
static int foe_ss_get(uint8_t *out, int cap)
{
    if (cap < FOE_SS_LEN) return -1;
    out[0] = f_mask; out[1] = f_owner; out[2] = f_proxy; out[3] = f_dmg; out[4] = f_new; out[5] = f_held;
    memcpy(out + 6, f_bank, F_BANK_N);
    return FOE_SS_LEN;
}
static int foe_ss_valid(const uint8_t *in, int len) { return !len || (in && len == FOE_SS_LEN && !(in[0] & 1)); }
static int foe_ss_set(const uint8_t *in, int len)
{
    if (!foe_ss_valid(in, len)) return 0;
    f_mask = f_owner = f_proxy = f_dmg = f_new = f_held = 0; memset(f_bank, 0, sizeof f_bank);
    if (!len) return 1;
    f_mask = in[0]; f_owner = in[1]; f_proxy = in[2]; f_dmg = in[3]; f_new = in[4]; f_held = in[5];
    memcpy(f_bank, in + 6, F_BANK_N);
    return 1;
}

/* ---- savestate: the menu state ------------------------------------------------ */
/* 11 bytes (older states), 24: + $0699 stash, s5_cur (1-10), s5_en[0..9], Beat
 * letters; or 32: + s5_en[10..16] (MM1 energies, bytes 24-30), s5_cur up to 17,
 * the Magnet Beam flag (31); or 60: + the Ice Slasher freezes of slots 8-$15
 * (frames 32-45, object types 46-59); or 88: + the scrolling menu (60 view, 61 swapped, 62 pick,
 * 63 columns in the strip (0 = menu shut), 64-73 MM6's own energies, 74-87 the strip). Older states load
 * with the MM1 energies at $80 and nothing frozen; one saved with a page > 0 of the old page menu shown
 * (byte 0) is put back to MM6's own cells at the next menu hook (legacy_flush). */
#define SS_LEN 88
#define SS_LEN60 60
static int ss_get(uint8_t *out, int cap)
{
    if (cap < SS_LEN) return -1;
    out[0] = s_page; out[1] = s_pending; memcpy(out + 2, s_saved, 9);
    out[11] = s_stash; out[12] = s5_cur; memcpy(out + 13, s5_en, 10); out[23] = s5_letters;
    memcpy(out + 24, s5_en + 10, SHARED_N - 10); out[31] = s1_magnet;
    memcpy(out + 32, s1_frz, FRZ_N); memcpy(out + 32 + FRZ_N, s1_frz_type, FRZ_N);
    out[60] = s_view; out[61] = s_swapped; out[62] = s_pick; out[63] = s_ncols;
    memcpy(out + 64, s_nat, 10); memcpy(out + 74, s_cols, NCOLS);
    return SS_LEN;
}
static int ss_valid(const uint8_t *in, int len)
{
    if (len == SS_LEN) {                                        /* the strip: known columns, the view inside it */
        if (in[63] > NCOLS || in[61] > 1 || (in[63] && in[60] + 1 >= in[63])) return 0;
        for (int i = 0; i < in[63]; ++i) if (in[74 + i] >= NCOLS) return 0;
    }
    return !len || (in && (len == 11 || (len == 24 && in[12] <= 10) || ((len == 32 || len == SS_LEN60 || len == SS_LEN) && in[12] <= SHARED_N && in[31] <= 1)) &&
                    in[0] < NPAGES && in[1] <= WPN_COUNT);
}
static void reset5(void)
{
    s5_cur = 0; memset(s5_en, 0x80, sizeof s5_en); s5_letters = 0; s_stash = 0; s1_magnet = 0;
    memset(s1_frz, 0, sizeof s1_frz); memset(s1_frz_type, 0, sizeof s1_frz_type);
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    reset5();
    s_ncols = s_view = s_swapped = s_pick = 0; memset(s_nat, 0, sizeof s_nat); memset(s_oam_y, 0, sizeof s_oam_y);
    if (!len) { s_page = s_pending = 0; memset(s_saved, 0, 9); return 1; }
    s_page = in[0]; s_pending = in[1]; memcpy(s_saved, in + 2, 9);
    if (len >= 24) { s_stash = in[11]; s5_cur = in[12]; memcpy(s5_en, in + 13, 10); s5_letters = in[23]; }
    if (len >= 32) { memcpy(s5_en + 10, in + 24, SHARED_N - 10); s1_magnet = in[31]; }
    if (len >= SS_LEN60) { memcpy(s1_frz, in + 32, FRZ_N); memcpy(s1_frz_type, in + 32 + FRZ_N, FRZ_N); }
    if (len == SS_LEN) {
        s_view = in[60]; s_swapped = in[61]; s_pick = in[62]; s_ncols = in[63];
        memcpy(s_nat, in + 64, 10); memcpy(s_cols, in + 74, NCOLS);
    }
    return 1;
}

/* ---- enable / register ----------------------------------------------------- */
static const char *const k_hooks[] = {"mm6.wpn.fire", "mm6.wpn.shot", "mm6.wpn.palette", "mm6.wpn.frame",
    "mm6.wpn.stage-entry", "mm6.wpn.menu-open", "mm6.wpn.menu-move", "mm6.wpn.menu-close", "mm6.wpn.menu-closed",
    "mm6.wpn.scene", "mm6.wpn.scene-end", "mm6.wpn.get-demo",
    "mm6.wpn.menu-block", "mm6.wpn.tough-hit", "mm6.wpn.draw", "mm6.wpn.sprites"};
/* MM6's own bosses read damage by weapon id from tables with no sane id-E
 * entry: Robot Masters 31:9A45 + 16 * boss ($FF = 15) and the fortress
 * bosses 3F:EFE0 + 8 * id (past the end). The entry replaces the hit's inbox
 * byte, whose low nibble is the damage (31:99F2): crossover weapons do 1, a
 * Robot Master's weakness-chart pick its themed damage (mm6_weak.c), set from
 * the selected weapon (s_tbl_k: the weapon the entries are set for). */
static int s_tbl_k = -1;
static void boss_tables(int on)
{
    int k = on ? sel() : -1;
    for (int i = 0; i < 16; ++i) {
        unsigned bank = i < 8 ? 0x31 : 0x3F, addr = i < 8 ? 0x9A45 + 16 * i + 0xE : 0xEFE0 + 0xE * 8 + (i - 8);
        uint32_t off = bank * 0x2000u + (addr & 0x1FFFu);
        cyc_mod_remove_prg_read_override(off);
        if (on) cyc_mod_set_prg_read_override(off, (uint8_t)mm6_controls_prg(bank, addr), i < 8 ? mm6_weak_mm6_entry(i, k) : 0xE1);
    }
    s_tbl_k = k;
}
void mm6_weapons_enable(int on)
{
    f_mask = f_owner = f_proxy = f_new = f_held = 0; memset(f_bank, 0, sizeof f_bank);   /* [B1b] */
    s_on = on && s_built;
    s_page = s_pending = 0; s_ncols = s_swapped = s_pick = 0;
    reset5();
    boss_tables(s_on);
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i) nes_mod_set_function_hook_enabled(k_hooks[i], s_on);
}
void mm6_weapons_register(void)
{
    nes_mod_register_function_entry_plugin("mm6.wpn.fire", 0x856A, on_fire);
    nes_mod_register_function_entry_plugin("mm6.wpn.shot", 0xE482, on_object);
    nes_mod_register_function_entry_plugin("mm6.wpn.palette", 0xC9EF, on_palette);
    nes_mod_register_function_entry_plugin("mm6.wpn.frame", 0xE41C, on_frame);
    nes_mod_register_function_entry_plugin("mm6.wpn.stage-entry", 0xBA3F, on_stage_entry);
    nes_mod_register_function_entry_plugin("mm6.wpn.menu-open", 0x9366, on_menu_open);
    nes_mod_register_function_entry_plugin("mm6.wpn.menu-move", 0x9477, on_menu_move);
    nes_mod_register_function_entry_plugin("mm6.wpn.menu-close", 0x958E, on_menu_close);
    nes_mod_register_function_entry_plugin("mm6.wpn.menu-closed", 0x95F8, on_menu_closed);
    nes_mod_register_function_entry_plugin("mm6.wpn.get-demo", 0xBE42, on_get_demo);
    nes_mod_register_function_entry_plugin("mm6.wpn.menu-block", 0x924D, on_menu_block);
    nes_mod_register_function_entry_plugin("mm6.wpn.tough-hit", 0xEAB3, on_tough_hit);
    nes_mod_register_function_entry_plugin("mm6.wpn.draw", 0xE1DD, on_draw);
    nes_mod_register_function_entry_plugin("mm6.wpn.sprites", 0xE1E1, on_draw);
    nes_mod_register_function_entry_plugin("mm6.wpn.scene", 0x9AC4, on_scene);
    nes_mod_register_function_entry_plugin("mm6.wpn.scene-end", 0x9AE5, on_scene);
    nes_mod_register_savestate_hook("mm6.weapons", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.weapons", ss_valid);
    nes_mod_register_savestate_hook("mm6.wpnfoe", foe_ss_get, foe_ss_set);   /* [B1b] */
    nes_mod_register_savestate_validator("mm6.wpnfoe", foe_ss_valid);
}
