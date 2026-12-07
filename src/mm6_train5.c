/* Mega Man 5, Charge Man's stage: the drop into the train (MM5 object $04 on screens 10 and 25,
 * player states 9 and 10). The trigger object is in mm6_enemies5_charge.c; this is the player's
 * part, run from mm6_tick5_charge once per frame (the object loop's start, before the player).
 *
 * MM5: the trigger ($04, 0A:$A676) puts the player at its x / y, behind the BG ($0528 bit 4), in
 * state 9 (1B:$85D4): anim 7, the raw y move with gravity (fixed E968: $40 per frame, cap 7, no
 * terrain) until y > $E0; then y = $E8, state 10 and the blocking fade out (fixed $C3F1: the 32
 * colours minus $10, $20, $30, $40, 4 frames each; only the NMI runs). y >= $E8 is then the down
 * transition (fixed CD5B -> CE7C: $FA += 4 per frame, 60 frames) into the train interior. State 10
 * (1B:$8606): the 16 BG colours from bank 1B $8EFB, BG CHR R1 ($EB) = $F0, y 0, x $30, behind-BG
 * off, the blocking fade in (fixed $C3EB: minus $30, $20, $10, $00, 4 frames each), state 0 (the
 * fall speed is kept; anim 7 stays until then). No sound is played.
 *
 * MM6:
 * - Fall: the player's mover (38:86CE, which every player state calls for its gravity, move and
 *   terrain probes; hook mm6.train5.move) is skipped and he is moved here; the inputs are cleared.
 * - The fades are MM6's own NMI fade (it uploads the 32 colours minus $48, 3E:C69E: MM5's
 *   formula), with the game frozen as MM5's are: the object loop 3F:E41C is skipped when called
 *   from the stage loop (3E:CD56; mm6_tanks.c's technique, hook mm6.train5.freeze; this file links
 *   after mm6_enemies.c, so it runs after mm6.enemy.frame, which still calls this tick). Frozen:
 *   every object incl. the player, their anim timers (hook mm6.train5.anim: raised by one before
 *   3F:E221's decrement), the Charge tick counter, the train parallax bands (asked again with
 *   their values, no advance).
 * - The transition is MM6's (its scroll object scrolls down at y >= $E3: page, scroll lock,
 *   objects, checkpoint stay MM6's): the player is held at y $E2 during the fade out, then put at
 *   $E8 for one unfrozen frame; MM6's scroll loop (3E:D7AF, the downward one: 120 steps of 2 px)
 *   runs 60 steps of 4 px, MM5's speed (hook mm6.train5.vscroll, at its STA $6D: A doubled, X
 *   halved).
 * - The palette and R1 go into the stage's palette record (mm6x5_bg_set in mm6_crossover5.c).
 *   From MM5 screen 26 on (rooms 6-8: no room record sets the BG; checkpoint 2's record is this
 *   palette) it is kept there, so a rebuild of the record (a restart from checkpoint 1, MM6
 *   reloading its palette) cannot bring back room 5's row 2.
 * - Pose: MM5's anim 7 (player anim bank $12, record bank: CHR-ROM 1 KB bank 1, chars 47-63)
 *   drawn at 3F:E1E1 (hook mm6.train5.draw) in MM6's tiles $20-$30 (Mega Man's body tiles, as
 *   mm6_jetski5.c does; MM6's own sprite hidden), behind the BG until the fade in; the tiles go
 *   back to his form gfxset two frames after the drop.
 * - A death during the fall (the only part MM5 runs unfrozen) ends the drop, colours back (the
 *   drop's palette when the scroll already went down).
 *
 * State: en_stage_ram() bytes 5-11 (savestates; cleared while the player is not placed). */
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mm6_crossover5.h"
#include "mm6_proto.h"
#include "mod_function_hooks.h"
#include "cyc_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHARGE 29
enum { TR_PHASE = 5, TR_TIMER, TR_VY, TR_VYS, TR_YS, TR_TILES, TR_FACE, TR_PAGE };   /* 5-12 */
enum { TR_OFF, TR_FALL, TR_FADEOUT, TR_SCROLL, TR_FADEIN };
#define TILE0 0x20                  /* MM6 sprite tile of MM5 char CHR0 */
#define CHR0 47
#define NCHR 17
#define POSE 7                      /* MM5 player anim (sub) 7 */

int mm6x5_bg_set(int k, const uint8_t c[16], int r1);     /* mm6_crossover5.c */
void mm6_charge5_parallax_hold(void);                       /* mm6_enemies5_charge.c */
void mm6_charge5_parallax_off(void);

static int here(void) { return !cyc_mod_isolated() && mm6_crossover_current() == CHARGE && en_mm5(); }
static int phase(void) { return here() ? en_stage_ram()[TR_PHASE] : TR_OFF; }
static int frozen_phase(int p) { return p == TR_FADEOUT || p == TR_FADEIN; }
int mm6_train5_frozen(void) { return frozen_phase(phase()); }
static int trace(void) { static int v = -1; if (v < 0) { const char *e = getenv("MM6_TRAIN5_TRACE"); v = e && *e == '1'; } return v; }
static const uint8_t *drop_pal(void) { return en_mm5() + 0x1Bu * 0x2000u + 0x0EFBu; }   /* 1B:$8EFB */

/* ---- the freeze (3F:E41C from the stage loop, return address 3E:CD58) ------------- */
static int on_freeze(uint16_t a)
{
    (void)a;
    if (!frozen_phase(phase())) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    return R(0x0101 + ((r.s) & 0xFF)) == 0x58 && R(0x0102 + ((r.s) & 0xFF)) == 0xCD;
}
/* 3F:E221 DEC $0555,x (an object's anim timer, in the draw pass that still runs): raised by one
 * first while frozen, so the timer keeps its value (only for the objects the pass reaches) */
static int on_anim(uint16_t a)
{
    (void)a;
    if (!frozen_phase(phase())) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    W(O_ANIM_TIMER + r.x, R(O_ANIM_TIMER + r.x) + 1);
    return 0;
}

/* the trigger touched the player (0A:$A676): he goes to (x, y), world px; vy = his fall speed now */
void mm6_train5_start(int x, int y)
{
    uint8_t *r = en_stage_ram();
    if (r[TR_PHASE] != TR_OFF) return;
    int vy = (int16_t)(R(0x05C8) << 8 | R(0x05B1));      /* MM6's y speed, + = down */
    if (vy < -0x700) vy = -0x700;
    r[TR_PHASE] = TR_FALL; r[TR_TIMER] = 0; r[TR_YS] = 0;
    r[TR_VY] = (uint8_t)(vy >> 8); r[TR_VYS] = (uint8_t)vy;
    r[TR_FACE] = (R(O_FLAGS) >> 6) & 1;
    r[TR_PAGE] = R(0x57);
    W(O_XPAGE, x >> 8); W(O_X, x); W(O_XSUB, 0);
    W(O_YPAGE, 0); W(O_Y, y); W(O_YSUB, 0);
}

static void hold_input(void)
{
    W(0x40, 0); W(0x42, 0);                               /* player 1: held, new */
}
static void put_y(int y) { W(O_YPAGE, 0); W(O_Y, y); W(O_YSUB, 0); }

/* from MM5 screen 26 on, the BG is the drop's palette (see above) */
static void keep_palette(void)
{
    const M4Layout *L = mm6x5_layout(5);
    int p = R(0x57);
    if (!L || p >= L->pages || (uint8_t)L->screen[p] < 26) return;
    const uint8_t *c = drop_pal();
    for (int i = 0; i < 16; ++i)
        if ((R(0x0360 + i) & 0x3F) != (c[i] & 0x3F)) { if (trace()) fprintf(stderr, "[train5] keep %d\n", i); mm6x5_bg_set(CHARGE, c, 0xF0); return; }
}

void mm6_train5_tick(void)
{
    uint8_t *r = en_stage_ram();
    if (!en_mm5()) return;
    if (!en_player_placed()) { r[TR_PHASE] = TR_OFF; return; }
    if (r[TR_PHASE] == TR_OFF) { keep_palette(); return; }
    if (R(O_HP) & 0x80) {                                 /* killed (a shot during the fall): MM6's death */
        if (R(0x57) != r[TR_PAGE]) mm6x5_bg_set(CHARGE, drop_pal(), 0xF0);   /* already below */
        r[TR_PHASE] = TR_OFF;
        W(0x48, 0); W(0x46, 1); W(O_FLAGS, R(O_FLAGS) & ~0x20);
        return;
    }
    hold_input();
    int t = r[TR_TIMER];
    if (trace())
        fprintf(stderr, "[train5] ph %d t %d x %02X:%02X y %02X:%02X cam %02X:%02X 48=%02X\n", r[TR_PHASE], t,
                R(O_XPAGE), R(O_X), R(O_YPAGE), R(O_Y), R(0x57), R(0x56), R(0x48));
    switch (r[TR_PHASE]) {
    case TR_FALL: {                                       /* 1B:$85D4 */
        int vy = (int16_t)(r[TR_VY] << 8 | r[TR_VYS]);
        int y = (R(O_Y) << 8 | r[TR_YS]) + vy;
        vy += 0x40; if (vy > 0x700) vy = 0x700;           /* E9B7 */
        r[TR_VY] = (uint8_t)(vy >> 8); r[TR_VYS] = (uint8_t)vy;
        if (y < 0) y = 0;
        if (y >> 8 > 0xE0) { put_y(0xE2); r[TR_PHASE] = TR_FADEOUT; r[TR_TIMER] = 0; break; }
        put_y(y >> 8); r[TR_YS] = (uint8_t)y;
        break;
    }
    case TR_FADEOUT:                                      /* fixed $C3F1, the game frozen */
        mm6_charge5_parallax_hold();
        W(0x48, 0x10 * (t / 4 + 1)); W(0x46, 1);
        if (++t < 16) { r[TR_TIMER] = (uint8_t)t; put_y(0xE2); break; }
        put_y(0xE8);                                      /* MM6's scroll down (y >= $E3) next frame */
        r[TR_PHASE] = TR_SCROLL; r[TR_TIMER] = 0;
        break;
    case TR_SCROLL:                                       /* MM6's scroll ran (its loop blocks the frames) */
        W(0x48, 0x40); W(0x46, 1);
        if (R(O_YPAGE) || R(O_Y) >= 0xE3) break;          /* not yet (or no room below: he stays) */
        mm6_charge5_parallax_off();                       /* the scroll removed every object */
        r[TR_PHASE] = TR_FADEIN; r[TR_TIMER] = t = 0;
        /* fall through: 1B:$8606 */
    case TR_FADEIN:                                       /* fixed $C3EB, the game frozen */
        mm6x5_bg_set(CHARGE, drop_pal(), 0xF0);           /* $EB = $F0 */
        W(O_XPAGE, R(0x57)); W(O_X, 0x30); W(O_XSUB, 0);
        put_y(0);
        if (t < 16) { W(0x48, 0x30 - 0x10 * (t / 4)); W(0x46, 1); r[TR_TIMER] = (uint8_t)(t + 1); break; }
        W(0x48, 0); W(0x46, 1);                           /* state 0, the fall speed kept */
        W(0x05C8, r[TR_VY]); W(0x05B1, r[TR_VYS]);
        if (R(0xA2) <= 2) W(0xA2, 0);
        r[TR_PHASE] = TR_OFF;
        break;
    }
    /* no damage from the fade out on (the one unfrozen frame that starts MM6's scroll): $A2 =
     * MM6's mercy frames (38:8F72), 2 = decremented to 1 before the touch check, no blink */
    if (r[TR_PHASE] >= TR_FADEOUT && R(0xA2) < 2) W(0xA2, 2);
}

/* ---- the mover (38:86CE) and MM6's vertical scroll speed --------------------------- */
static int on_move(uint16_t a) { (void)a; return phase() != TR_OFF; }
/* 3E:D7C8 (in D7AF, the downward room change): STA $6D (A = 2 px per step) with X = $78 steps: 4 px, $3C steps */
static int on_vscroll(uint16_t a)
{
    if (phase() != TR_SCROLL) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    if (r.x != 0x78 || r.a != 0x02) return 0;
    if (trace()) fprintf(stderr, "[train5] vscroll %04X\n", a);
    r.a = (uint8_t)(r.a << 1); r.x = 0x3C;
    cyc_mod_set_regs(&r);
    return 0;
}

/* ---- the pose ----------------------------------------------------------------------- */
static uint8_t rb5(unsigned bank, unsigned addr) { return en_mm5()[bank * 0x2000u + (addr & 0x1FFFu)]; }
static uint8_t ab(unsigned addr) { return rb5(addr < 0xA000 ? 0x12 : 0x13, addr); }
static uint8_t prg6(unsigned bank, unsigned addr) { return (uint8_t)mm6_controls_prg(bank, addr); }
/* anim 7's one frame: record (bank $12 $8000 / $8200 + id, the id from descriptor $8600 / $8700) */
static unsigned pose_record(void)
{
    unsigned d = ab(0x8600u + POSE) | ab(0x8700u + POSE) << 8;
    if (d < 0x8000 || d >= 0xC000) return 0;
    uint8_t h = ab(d), fid = ab(d + 2);
    unsigned lo = h & 0x80 ? 0x8100 : 0x8000, rec = ab(lo + fid) | ab(lo + 0x200 + fid) << 8;
    return fid && rec >= 0x8000 && rec < 0xC000 ? rec : 0;
}
static void tiles_in(unsigned rec)
{
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    const uint8_t *rom = en_mm5() + 0x40000u + (unsigned)ab(rec) * 0x400u;   /* the record's 1 KB bank */
    for (int i = 0; i < NCHR; ++i) {
        const uint8_t *src = rom + (unsigned)(CHR0 + i) * 16u;
        uint16_t at = (uint16_t)(0x1000 + (TILE0 + i) * 16);
        if (!chr || len < 0x2000 || memcmp(chr + at, src, 16))
            for (int b = 0; b < 16; ++b) cyc_mod_chr_poke((uint16_t)(at + b), src[b]);
    }
}
/* $20-$30 back to Mega Man's form gfxset (3F:96C7 table, 37:8000 descriptors, as 3E:C95C) */
static void tiles_back(void)
{
    unsigned form = R(0x9B);
    if (form > 2) form = 0;
    unsigned d = 0x8000 + 4 * prg6(0x38, 0x96C7 + form);
    unsigned count = prg6(0x37, d) * 16u, dest = prg6(0x37, d + 1) * 16u, low = prg6(0x37, d + 2), flags = prg6(0x37, d + 3);
    dest |= (flags & 128) << 5;
    unsigned src = (low | ((flags & 1) << 8)) * 16, bank = (flags & 126) >> 1;
    for (unsigned i = 0; i < count; ++i) {
        unsigned a = dest + i;
        if (a < 0x1000 + 16u * TILE0 || a >= 0x1000 + 16u * (TILE0 + NCHR)) continue;
        unsigned at = src + i;
        cyc_mod_chr_poke((uint16_t)a, prg6(bank + (at >> 13), 0x8000 + (at & 8191)));
    }
}
static void draw_pose(unsigned rec, int behind, int right)
{
    int n = ab(rec + 1) + 1, pos = ab(rec + 2);
    unsigned pp = ab(0x8400u + (unsigned)pos) | ab(0x8500u + (unsigned)pos) << 8;
    int sx = (R(O_XPAGE) << 8 | R(O_X)) - (R(0x57) << 8 | R(0xF7)), sy = R(O_Y) - R(0xF9);
    if (R(O_YPAGE) || sx < 0 || sx > 255) return;
    for (int i = 0; i < n; ++i) {
        int c = ab(rec + 3 + 2 * (unsigned)i) & 0x3F, at = ab(rec + 4 + 2 * (unsigned)i);
        int dy = (int8_t)ab(pp + 2 * (unsigned)i), dx = (int8_t)ab(pp + 2 * (unsigned)i + 1);
        if (c < CHR0 || c >= CHR0 + NCHR) continue;
        int x = right ? sx - 8 - dx : sx + dx, y = sy + dy;   /* facing right: MM5 mirrors (-8 - x) */
        if (x < 0 || x > 255 || y < 0 || y >= 240) continue;
        int o = R(0x8C);
        if (o >= 0xFC) return;
        W(0x0200 + o, y); W(0x0201 + o, TILE0 + c - CHR0);
        W(0x0202 + o, ((at & 0xE3) ^ (right ? 0x40 : 0)) | (behind ? 0x20 : 0)); W(0x0203 + o, x);
        W(0x8C, o + 4);
    }
}
static int on_draw(uint16_t a)
{
    (void)a;
    if (!here()) return 0;
    uint8_t *r = en_stage_ram();
    int p = r[TR_PHASE];
    if (p == TR_OFF) {
        if (r[TR_TILES] && !--r[TR_TILES]) tiles_back();  /* the last pose sprites have left the screen */
        return 0;
    }
    unsigned rec = pose_record();
    if (!rec || !R(O_TYPE)) return 0;
    tiles_in(rec);
    r[TR_TILES] = 2;
    W(O_FLAGS, R(O_FLAGS) | 1);                           /* MM6's own sprite hidden (his update clears it) */
    draw_pose(rec, p != TR_FADEIN, r[TR_FACE]);
    return 0;
}

__attribute__((constructor)) static void train5_register(void)
{
    static const struct { const char *id; uint16_t addr; NESModFunctionEntryCallback cb; } k[] = {
        {"mm6.train5.move", 0x86CE, on_move},          {"mm6.train5.draw", 0xE1E1, on_draw},
        {"mm6.train5.vscroll", 0xD7C8, on_vscroll},
        {"mm6.train5.freeze", 0xE41C, on_freeze},       /* after mm6.enemy.frame (link order) */
        {"mm6.train5.anim", 0xE221, on_anim},
    };
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; ++i)
        if (!nes_mod_register_function_entry_plugin(k[i].id, k[i].addr, k[i].cb) ||
            !nes_mod_set_function_hook_enabled(k[i].id, 1))
            fprintf(stderr, "[train5] hook %s not registered\n", k[i].id);
}
