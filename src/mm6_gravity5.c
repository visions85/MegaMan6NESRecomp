/* Mega Man 5's reversed gravity for the PLAYER (MM5 $AF; Gravity Man's stage zones $06-$08 and
 * Gravity Man himself set it through en5_set_flipped). MM5 (fixed E7B7 -> E872): gravity pulls him
 * toward the ceiling, he lands and walks on it, jumps "down", is drawn upside down; when flipped the
 * camera moves up a screen whenever he passes y $08 (1E:CD33), and he dies by leaving the top of the
 * screen (1F:E003).
 *
 * MM6's player mover (bank $38, 86D5..887D: gravity, the move E4D1, then probes through 3E:D9CD with
 * the offsets $00 / $01 and the landing / side handlers 887E / 8A96) is kept; with the flag set it
 * runs mirrored about the player's origin (the virtual frame "down" = real up):
 * - 38:8734 / 8737 (mm6.grav5.move / move-end): the y move ($EC/$EE) is negated around the JSR E4D1
 *   (gravity and the jump speed stay as MM6 computes them, in the virtual frame);
 * - 3E:D9CD (mm6.grav5.probe): a probe called from that mover (return address in 38:8737-887D) gets
 *   its y offset negated (foot +12 -> -12, head -9 -> +9, the crush point); the snaps (DB6D: to the
 *   nearest tile edge) are symmetric already;
 * - 38:87FE (mm6.grav5.ground): the 1 px a grounded player is pushed into his floor goes up instead;
 * - ladders (MM5 1B:$8340 climbs them flipped, its table $8EF7 swapping the exits): in the mirrored
 *   frame the ladder top is under the virtual feet, so the grab 38:8839 (mm6.grav5.ladder) sees Up /
 *   Down swapped in $40 until 8846 / 887D (ladder-in / ladder-no), and its ladder-top step (y + 8)
 *   becomes y - 8 at 886C (ladder-y); in the climb loop the two probes (38:8377 / 838E) are mirrored by
 *   mm6.grav5.probe, and the "feet in the top cell's lower half" test at 83A7 (ltop) sees a y whose
 *   bit gives the mirrored answer, put back at 83B1 / 83B4 (ltop-off / ltop-pose). The climb's own
 *   move (83D9, Up = -1.30) is not negated: swapped input and negated move cancel, so Up climbs
 *   toward the ceiling, as in MM5;
 * - 38:8EF7 (mm6.grav5.pit): above the screen (y page $FF) = MM6's pit death (y set to $F0);
 * - 3E:D5CD / D60E (mm6.grav5.up-left / up-right) and D5D3 / D614 (…-end): MM6 scrolls up only while
 *   climbing ($94 == 4); flipped, y < $0B scrolls up too ($94 reads 4 for that test only);
 * - 3F:E263 / E266 (mm6.grav5.draw / draw-end): the player (slot 0) is drawn with O_FLAGS bit 7,
 *   which MM6's sprite builder draws vertically mirrored about his origin (E391: y = -8 - dy).
 * Not mirrored: standing on solid objects (class 5, 38:8EB9 pushes him on top) and Rush, as in MM5
 * (its platform push, fixed $ED8F, and Rush never read $AF; Gravity's stage has no platforms); the
 * down transition rule (MM6 still scrolls down at y >= $E3). All of it is idle while the flag is clear. */
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mod_function_hooks.h"
#include <stdio.h>
#include <stdlib.h>

static int on(void) { return !cyc_mod_isolated() && en5_flipped(); }

/* transient within one routine call (never across a frame): the original $94 + 1 */
static uint8_t s_fake94;
static void unfake(void)
{
    if (s_fake94) { W(0x94, s_fake94 - 1); s_fake94 = 0; }
}
/* transient within one routine call: $40 with Up / Down swapped (the original + 1), and the
 * player's y faked for the ladder-top test (the original + 1) */
static uint16_t s_pad40, s_y83;
static void unswap(void)
{
    if (s_pad40) { W(0x40, (uint8_t)(s_pad40 - 1)); s_pad40 = 0; }
}

static void negate_ey(void)
{
    int v = (int16_t)(R(0xEE) << 8 | R(0xEC));
    v = -v;
    W(0xEC, v); W(0xEE, v >> 8);
}
/* QA: MM6_GRAV5_QA=1 keeps the flag set on Gravity Man's stage once the player is placed */
static int qa(void) { static int v = -1; if (v < 0) { const char *e = getenv("MM6_GRAV5_QA"); v = e && *e == '1'; } return v; }
static int on_move(uint16_t a)
{
    (void)a;
    unfake();
    if (qa() && mm6_crossover_current() == 24 && en_player_placed() && !en5_flipped()) en5_set_flipped(1);
    if (on()) negate_ey();
    return 0;
}
static int on_move_end(uint16_t a) { (void)a; if (on()) negate_ey(); return 0; }

static int on_probe(uint16_t a)
{
    (void)a;
    if (!on()) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    unsigned ret = (unsigned)(R(0x0100 + ((r.s + 1) & 0xFF)) | R(0x0100 + ((r.s + 2) & 0xFF)) << 8) + 1;
    if (!((ret >= 0x8737 && ret <= 0x887D) || ret == 0x837A || ret == 0x8391) ||   /* the mover; the climb loop */
        cyc_mod_prg_offset(0x8737) != 0x38u * 0x2000u + 0x0737u) return 0;
    W(0x01, -(int8_t)R(0x01));
    return 0;
}
static int on_ground(uint16_t a)
{
    (void)a;
    if (on() && R(0xAD)) W(0x04CB, R(0x04CB) - 2);       /* then INC: net 1 px up, into the ceiling */
    return 0;
}
static int on_ladder(uint16_t a)
{
    (void)a;
    unswap();
    if (!on()) return 0;
    uint8_t p = R(0x40);
    s_pad40 = (uint16_t)(p + 1);
    W(0x40, (uint8_t)((p & ~0x0C) | (p & 0x04) << 1 | (p & 0x08) >> 1));
    return 0;
}
static int on_ladder_done(uint16_t a) { (void)a; unswap(); return 0; }
static int on_ladder_y(uint16_t a)
{
    (void)a;
    unswap();
    if (on() && R(0x11) == 3) W(0x04CB, (uint8_t)(R(0x04CB) - 16));   /* MM6 added 8: down 8 -> up 8 */
    return 0;
}
static int on_ltop(uint16_t a)
{
    (void)a;
    if (!on()) return 0;
    /* flipped feet at y - 13; the virtual lower half of the top cell = real offsets 1-8 */
    uint8_t y = R(0x04CB);
    int want = (((y - 14) & 8) == 0) ? 8 : 0;
    if (((y + 13) & 8) != want) { s_y83 = (uint16_t)(y + 1); W(0x04CB, (uint8_t)(y + 8)); }
    return 0;
}
static int on_ltop_done(uint16_t a)
{
    (void)a;
    if (s_y83) { W(0x04CB, (uint8_t)(s_y83 - 1)); s_y83 = 0; }
    return 0;
}
static int on_pit(uint16_t a)
{
    (void)a;
    if (on() && R(0x04B4) == 0xFF) { W(0x04B4, 0); W(0x04CB, 0xF0); }
    return 0;
}
static int on_up(uint16_t a)
{
    (void)a;
    unfake();
    if (on() && R(0x94) != 4 && R(0x04B4) == 0 && R(0x04CB) < 0x0B) { s_fake94 = (uint8_t)(R(0x94) + 1); W(0x94, 4); }
    return 0;
}
static int on_up_end(uint16_t a) { (void)a; unfake(); return 0; }

static int on_draw(uint16_t a)
{
    (void)a;
    if (cyc_mod_isolated() || mm6_crossover_current() < 24 || mm6_crossover_current() >= 32) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    if (r.x == 0 && en5_flipped()) W(O_FLAGS, R(O_FLAGS) | 0x80);
    return 0;
}
static int on_draw_end(uint16_t a)
{
    (void)a;
    if (cyc_mod_isolated() || mm6_crossover_current() < 24 || mm6_crossover_current() >= 32) return 0;
    if (R(0x07D9 + R(0x06)) == 0) W(O_FLAGS, R(O_FLAGS) & 0x7F);
    return 0;
}

__attribute__((constructor)) static void grav5_register(void)
{
    static const struct { const char *id; uint16_t addr; NESModFunctionEntryCallback cb; } k[] = {
        {"mm6.grav5.move", 0x8734, on_move},       {"mm6.grav5.move-end", 0x8737, on_move_end},
        {"mm6.grav5.probe", 0xD9CD, on_probe},     {"mm6.grav5.ground", 0x87FE, on_ground},
        {"mm6.grav5.ladder", 0x8839, on_ladder},   {"mm6.grav5.pit", 0x8EF7, on_pit},
        {"mm6.grav5.ladder-in", 0x8846, on_ladder_done}, {"mm6.grav5.ladder-no", 0x887D, on_ladder_done},
        {"mm6.grav5.ladder-y", 0x886C, on_ladder_y},
        {"mm6.grav5.ltop", 0x83A7, on_ltop},       {"mm6.grav5.ltop-off", 0x83B1, on_ltop_done},
        {"mm6.grav5.ltop-pose", 0x83B4, on_ltop_done},
        {"mm6.grav5.up-left", 0xD5CD, on_up},      {"mm6.grav5.up-left-end", 0xD5D3, on_up_end},
        {"mm6.grav5.up-right", 0xD60E, on_up},     {"mm6.grav5.up-right-end", 0xD614, on_up_end},
        {"mm6.grav5.draw", 0xE263, on_draw},       {"mm6.grav5.draw-end", 0xE266, on_draw_end},
    };
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; ++i)
        if (!nes_mod_register_function_entry_plugin(k[i].id, k[i].addr, k[i].cb) ||
            !nes_mod_set_function_hook_enabled(k[i].id, 1))
            fprintf(stderr, "[gravity5] hook %s not registered\n", k[i].id);
}
