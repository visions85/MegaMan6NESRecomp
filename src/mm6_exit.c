/* EXIT STAGE: leave the stage from the pause menu, back to the stage select (mm6_exit.h).
 *
 * Menu (MM6's inventory, bank $38). The bottom row has three boxes: the E-tank row (38:94FC,
 * cursor section $06A4 = 2), an empty middle box (MM6 draws only the Energy Balancer there,
 * list $46 at 38:92E5, cols 15-16 rows 24-25) and the lives. The entry is drawn in the middle
 * box in MM6's menu font: "EXIT" / "STAGE" at cols 12-16 of rows 24-25, the way a weapon cell
 * puts its name over its bar; the balancer moves to cols 18-19. It is reached by Down from the
 * tank row (MM6's Down there wraps to the forms row: now that happens from EXIT STAGE), Up goes
 * back to the tank row. Selected, its text takes palette 2 (attribute bytes $3F3 / $3F4), the
 * selected weapon name's yellow; the tank icon's attribute ($3F1) goes back to its unselected
 * value. MM6 has no confirm step in its menu (A acts at once), so A asks first: the text
 * becomes "EXIT?" / "PUSH A"; A again leaves, B or a direction cancels.
 * While it is selected MM6 sits in the tank row's wait loop (38:950F-9514) with the presses
 * taken away at 38:9512; Up / Down are handed back to MM6 there ($10: a press the row ignores,
 * which redraws the tank's highlight at 9509; $04: MM6's own Down to the forms row).
 *
 * Leaving. The confirm jumps to 38:958A, MM6's own menu close (sound $33, fade out, the stage
 * redrawn). At 38:960E (JSR CA89, the fade-in) the fade-in is skipped (the screen stays black)
 * and $F0 = 2 ends the play loop after the frame (3E:CD63); at 3E:CD84 (the result dispatch)
 * MM6 goes to CD41, the stage select (return address $CD40 pushed, as mm6_ending2.c does at
 * CDC0): no death, no lives lost, no password / continue screen, no weapon get, no beaten bit.
 * The select opens on the stage's game page (Wily stages and refights: MM2).
 *
 * Progress. MM2's Wily castle (mm6_wily2.c) keeps the Wily stage reached in save v9 and the hub's
 * capsules (save v10); the centre cell enters that stage again (Wily 5 with all eight capsules
 * done: its gate room). MM6's fortresses: MM6 keeps the fortress stage only in $51 (3F:F0F2 skips
 * the select into the castle map while $51 & 8); here the fortress stage reached ($51 8-15, taken
 * at every stage load 3E:CDC3) is kept (savestate, save v10) and $51 = 0 on leaving, so the select
 * shows; MM6's centre cell (A = $08 at 3F:F18A) then enters that stage through its castle map.
 * Wily 3's refight capsule room keeps the capsules done in MM6's map-change bitmap ($0348-$034B, set by
 * 39:8F42 after a refight win; CE58 clears $0340-$035F on every new stage): they are kept (save v11) and
 * put back when Wily 3 loads again; MM6's ending and a new game forget them.
 * Weapon energy of a castle / fortress stage left this way is kept as it was and put back when the
 * same stage loads again from the select (weapons owned since then keep their energy).
 *
 * State: savestate record "mm6.exit" (no NES RAM claimed). */
#include "mm6_exit.h"
#include "mm6_coop.h"
#include "mm6_crossover.h"
#include "mm6_save.h"
#include "mm6_select.h"
#include "mm6_weapons.h"
#include "mm6_wily2.h"
#include "mm6_wily3.h"
#include "mm6_wily4.h"
#include "mm6_wily1.h"
#include "mm6_wily5.h"   /* [S5] */
#include "mm6_hub.h"   /* [HUB] */
#include "mm6_wily5h.h"   /* [H5] */
#include "cyc_core.h"
#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))

#define ROW_A 24
#define ROW_B 25
#define COL 12
#define WIDTH 6
#define BAL_FROM 15          /* MM6's balancer icon (list $46): cols 15-16 */
#define BAL_TO 18
#define AT_TANK 0x3F1        /* attribute byte of the E-tank icon (rows 24-27, cols 4-7) */
#define AT_A 0x3F3           /* cols 12-15: bits 0-3 (rows 24-25) */
#define AT_B 0x3F4           /* cols 16-19: bits 0-1 (rows 24-25, cols 16-17) */
#define PAL_SEL 2            /* the selected weapon's palette (yellow name) */
#define QMARK 0xAC           /* BG tile for '?' (free in the menu, after mm6_tanks.c's $A4-$AB) */
#define WPN_N 49
#define WILY5 MM6X_WILY5
#define NO_STAGE 0xFF        /* stage codes: crossover k (0-43) or 0x80 | MM6 $51 */
#define CAPS_STAGE 0x0E      /* MM6's Wily 3 ($51): the refight capsule room (page 8) */
#define CAPS_AT 0x0348       /* its capsules' bits in MM6's map-change bitmap $0340-$035F */
#define CAPS_N 4
#define CAPS_OPEN 0x034C     /* $FF: the exit (MM6 sets it when $0348-$034B are all $FF, 39:8F74) */

static struct {
    uint8_t version;
    uint8_t sel;             /* 0 not selected, 1 selected, 2 confirm asked */
    uint8_t skip;            /* the next 9521 press is our own Down to the forms row */
    uint8_t leaving;         /* 1 confirmed (closing), 2 closed ($F0 set), until CD84 */
    uint8_t pending;         /* menu opened: C5F6 calls until the entry is drawn */
    uint8_t tank_attr, attr_a, attr_b;   /* unselected attribute bytes, taken at the open */
    uint8_t fort;            /* MM6 fortress stage reached ($51 8-15), 0 none */
    uint8_t stage;           /* the stage being left */
    uint8_t snap;            /* stage code of the energy snapshot, NO_STAGE none */
    uint8_t mm6[9];          /* $0689-$0691 */
    uint8_t xw[WPN_N];       /* crossover weapons 1-49 */
    uint8_t caps[CAPS_N];    /* MM6 Wily 3's capsule-room bits ($0348-$034B) as left, put back once on entry */
} M;
#define SS_VERSION 2
#define SS_V1_SIZE (sizeof M - CAPS_N)

static int s_on;

static int ok(void) { return s_on && !mm6_coop_ready() && !cyc_mod_isolated(); }

/* ---- drawing -------------------------------------------------------------------- */
static uint8_t glyph(char c)          /* MM6's menu font (as mm6_weapons.c): digits 1.., letters $20.. */
{
    if (c >= 'A' && c <= 'Z') return (uint8_t)(0x20 + c - 'A');
    if (c >= '0' && c <= '9') return (uint8_t)(1 + c - '0');
    return c == '?' ? QMARK : 0;
}
static void text(int row, const char *s)
{
    uint8_t t[WIDTH] = {0};
    for (int i = 0; i < WIDTH && s[i]; ++i) t[i] = glyph(s[i]);
    cyc_mod_ciram_upload((size_t)(row * 32 + COL), t, WIDTH);
}
static void attrs(int on)
{
    uint8_t a = M.attr_a, b = M.attr_b;
    if (on) { a = (uint8_t)((a & 0xF0) | PAL_SEL | PAL_SEL << 2); b = (uint8_t)((b & 0xFC) | PAL_SEL); }
    cyc_mod_ciram_upload(AT_A, &a, 1);
    cyc_mod_ciram_upload(AT_B, &b, 1);
}
static void draw(void)
{
    text(ROW_A, M.sel == 2 ? "EXIT?" : "EXIT");
    text(ROW_B, M.sel == 2 ? "PUSH A" : "STAGE");
    attrs(M.sel != 0);
}
/* '?' in the font's style (colour 1, rows 1-6), into BG tile QMARK */
static void make_qmark(void)
{
    static const uint8_t q[8] = {0x00, 0x3C, 0x66, 0x0C, 0x18, 0x00, 0x18, 0x00};
    for (int y = 0; y < 8; ++y) {
        cyc_mod_chr_poke((uint16_t)(QMARK * 16 + y), q[y]);
        cyc_mod_chr_poke((uint16_t)(QMARK * 16 + 8 + y), 0);
    }
}
/* the balancer icon (if MM6 drew it) to cols 18-19, out of the text's way, in its own palette
 * (that of cols 14-15, $3F3 bits 2-3; cols 18-19 are $3F4 bits 2-3) */
static void move_balancer(const uint8_t *ci)
{
    int moved = 0;
    for (int r = ROW_A; r <= ROW_B; ++r) {
        uint8_t t[2] = {ci[r * 32 + BAL_FROM], ci[r * 32 + BAL_FROM + 1]}, z[2] = {0, 0};
        if (!t[0] && !t[1]) continue;
        cyc_mod_ciram_upload((size_t)(r * 32 + BAL_TO), t, 2);
        cyc_mod_ciram_upload((size_t)(r * 32 + BAL_FROM), z, 2);
        moved = 1;
    }
    if (moved) M.attr_b = (uint8_t)((M.attr_b & ~0x0C) | (M.attr_a & 0x0C));
}

/* ---- menu hooks --------------------------------------------------------------------- */
/* 38:9363 (JSR CA89): the menu is built, still black, part of it (the balancer, list $46) still
 * in MM6's VRAM queue; the fade-in follows, then the section's code (38:9366) */
static int on_menu_open(uint16_t addr)
{
    (void)addr;
    if (!ok()) return 0;
    M.sel = 0; M.skip = 0; M.leaving = 0;
    M.pending = 2;
    return 0;
}
/* 3E:C5F6 (wait A frames): CA89's second step starts. The first step's 4 frames at fade level $50
 * (black) flushed the queue, and the screen is still black ($48 = $40): the entry goes in now. */
static int on_wait(uint16_t addr)
{
    (void)addr;
    if (!M.pending || !ok() || --M.pending) return 0;
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x400) return 0;
    M.tank_attr = ci[AT_TANK]; M.attr_a = ci[AT_A]; M.attr_b = ci[AT_B];
    move_balancer(ci);
    make_qmark();
    draw();
    return 0;
}
/* 38:9521, a press in the tank row ($2C has unhighlighted the tank) */
int mm6_exit_menu_press(void)
{
    if (!ok() || M.leaving) return 0;
    if (M.skip) { M.skip = 0; return 0; }
    if (M.sel || !(R(0x42) & 0x04)) return 0;
    M.sel = 1;
    draw();
    W(0xDC, 0x32);                                                  /* MM6's cursor sound (956F) */
    W(0x42, 0);                                                     /* MM6: back to 9509, the wait loop */
    return 1;
}
/* continue at addr (a return address addr - 1 pushed; the hook then returns 1 = RTS) */
static void go(uint16_t addr)
{
    CycModRegs r;
    cyc_mod_regs(&r);
    uint8_t s = (uint8_t)(r.s - 2);
    W(0x0100 + (uint8_t)(s + 1), (uint8_t)(addr - 1));
    W(0x0100 + (uint8_t)(s + 2), (uint8_t)((addr - 1) >> 8));
    r.s = s;
    cyc_mod_set_regs(&r);
}
/* 38:9512, each frame of the tank row's wait loop (after the frame wait, before LDA $42) */
int mm6_exit_menu_wait(int *ret)
{
    *ret = 0;
    if (!ok() || !M.sel || M.leaving) return 0;
    uint8_t keep = M.tank_attr;
    cyc_mod_ciram_upload(AT_TANK, &keep, 1);                        /* 9509's $2B highlighted the tank */
    int b = R(0x42);
    W(0x42, 0);
    if (!b) return 1;
    if (M.sel == 2) {
        if (b & 0x80) {                                             /* confirmed: MM6's menu close */
            M.leaving = 1;
            go(0x958A);
            *ret = 1;
            fprintf(stderr, "[exit] EXIT STAGE\n");
            return 1;
        }
        if (b & 0xCF) { M.sel = 1; draw(); W(0xDC, 0x32); }        /* B or a direction: cancel */
        return 1;
    }
    if (b & 0x80) { M.sel = 2; draw(); W(0xDC, 0x32); return 1; }
    if (b & 0x08) {                                                 /* Up: the tank row */
        M.sel = 0; draw(); W(0xDC, 0x32);
        W(0x42, 0x10);                                              /* ignored by the row: 9509 redraws its highlight */
        return 1;
    }
    if (b & 0x04) {                                                 /* Down: MM6's Down to the forms row */
        M.sel = 0; draw();
        M.skip = 1;
        W(0x42, 0x04);
        return 1;
    }
    return 1;
}

/* ---- leaving -------------------------------------------------------------------------- */
static int code_now(void)
{
    int k = mm6_crossover_current();
    if (k >= 0 && R(0x51) == 0) return mm6_wily2_refight() >= 0 ? WILY5 : mm6_wily5h_refight() >= 0 ? MM6X_WILY5X_FIRST + 2 : k;   /* a refight: Wily 5; [H5] MM5's: Wily 3 */
    return 0x80 | (R(0x51) & 0x0F);
}
/* a stage whose progress is kept (MM2 Wily stage, MM6 fortress): energy snapshot */
static int kept(int code) { return code & 0x80 ? (code & 8) != 0 : mm6x_is_wily2(code) || mm6x_is_wily3(code) || mm6x_is_wily1(code) || mm6x_is_mm5x(code); }   /* [S3] MM3 Wily too; [S1] MM1's (energy carries over there); [S5] MM5's castle (as MM5) */

/* 38:960E (JSR CA89, the menu close's fade-in) */
static int on_fade_in(uint16_t addr)
{
    (void)addr;
    if (!s_on || cyc_mod_isolated() || M.leaving != 1) return 0;
    M.leaving = 2;
    M.stage = (uint8_t)code_now();
    mm6_wily2_leave();                                              /* no chain, refight or map pending */
    mm6_wily3_leave();                                              /* [S3] */
    mm6_wily4_leave();                                              /* [S4] (MM4's castle: energy refilled on entry, not kept) */
    mm6_wily1_leave();                                              /* [S1] */
    mm6_wily5_leave();                                              /* [S5] (castle progress and W3's refights stay) */
    mm6_hub_leave();                                                /* [HUB] (the select shows the room's page) */
    W(0xF0, 2);                                                     /* the play loop ends after this frame */
    go(0x9611);                                                     /* skip the fade-in: stays black */
    return 1;
}
/* 3E:CD84 (LDA $F0 after the play loop, the screen faded out) */
static int on_result(uint16_t addr)
{
    (void)addr;
    if (!s_on || cyc_mod_isolated()) return 0;
    if (M.leaving != 2) {
        int hub = mm6_hub_result();                                 /* [HUB] the rematch room's teleports */
        if (hub == 2) {                                             /* its exit: back to the select, the room's page */
            W(0x51, 0);
            mm6_select_show_game(mm6_hub_take_left() ? MM6_HUB_PAGE : 6);
            W(0xF0, 0);
            W(0x48, 0x50);
            go(0xCD41);
            return 1;
        }
        if (hub) return 0;                                          /* a stage loads ($F0 = 2) */
        if (mm6_wily5_result()) return 1;                           /* [S5] MM5's castle flow (no hooks of its own) */
        return mm6_wily1_result();                                  /* [S1] MM1's castle flow (no hooks of its own) */
    }
    M.leaving = 0; M.sel = 0;
    int code = M.stage;
    if (kept(code)) {
        M.snap = (uint8_t)code;
        for (int i = 0; i < 9; ++i) M.mm6[i] = R(0x0689 + i);
        mm6_weapons_energies(M.xw, WPN_N);
    }
    if (code & 0x80) {
        if (code & 8) {                                             /* else $51 stays (MM6 stage) */
            M.fort = (uint8_t)(code & 0x0F); W(0x51, 0);
            for (int i = 0; i < CAPS_N; ++i) M.caps[i] = M.fort == CAPS_STAGE ? R(CAPS_AT + i) : 0;
        }
        mm6_select_show_game(6);
    } else {
        W(0x51, 0);
        mm6_select_show_game(mm6x_game_of(code));
    }
    if (mm6_hub_take_left()) mm6_select_show_game(MM6_HUB_PAGE);   /* [HUB] left the room or a rematch */
    W(0xF0, 0);
    W(0x48, 0x50);                                                  /* CA3D's faded-out level */
    mm6_save_write();
    if (code & 0x80) fprintf(stderr, "[exit] left MM6 stage $%02X -> stage select\n", code & 0x0F);
    else fprintf(stderr, "[exit] left crossover stage %d -> stage select\n", code);
    go(0xCD41);                                                     /* MM6's stage select */
    return 1;
}
/* Wily 3 loads (3E:CDC3, after CE58 cleared $0340-$035F on a new stage): the capsules done when it was
 * left by EXIT STAGE (or saved) go back, once, with the exit as MM6 opens it after the 8th (39:8F74);
 * later loads (a death: CD4C keeps them; a game over: CD49 clears them, as MM6 does) keep MM6's own. */
static void restore_caps(void)
{
    int any = 0, all = 1;
    for (int i = 0; i < CAPS_N; ++i) { any |= M.caps[i]; all &= M.caps[i] == 0xFF; }
    if (!any) return;
    for (int i = 0; i < CAPS_N; ++i) W(CAPS_AT + i, R(CAPS_AT + i) | M.caps[i]);
    if (all) W(CAPS_OPEN, 0xFF);
    fprintf(stderr, "[exit] MM6 Wily 3: capsules %02X %02X %02X %02X put back\n", M.caps[0], M.caps[1], M.caps[2], M.caps[3]);
    memset(M.caps, 0, sizeof M.caps);
}
/* 3E:CDC3, a stage loads ($51; after CE58 on a new stage) */
static int on_stage_begin(uint16_t addr)
{
    (void)addr;
    if (!s_on || cyc_mod_isolated()) return 0;
    mm6_wily1_stage_begin();                                        /* [S1] first: puts $51 back after MM1's intro */
    mm6_wily5_stage_begin();                                        /* [S5] puts $51 back after C5's scene */
    mm6_hub_stage_begin();                                          /* [HUB] the dark capsules */
    if (R(0x51) & 8) M.fort = R(0x51);
    if (R(0x51) == CAPS_STAGE) restore_caps();
    int code = code_now();
    /* Wily 5 from its start with all eight capsules done (entered again after EXIT STAGE, or from
     * the save): its hub has nothing left, the restart is the gate room (as after the 8th win) */
    if (code == WILY5 && R(0x0684) == 0 && mm6_wily2_hub_done() == 0xFF && mm6_wily2_refight() < 0) W(0x0684, 1);
    if (M.snap == NO_STAGE || code != M.snap) return 0;
    for (int i = 0; i < 9; ++i)
        if (M.mm6[i] != 0x80 && R(0x0689 + i) != 0x80) W(0x0689 + i, M.mm6[i]);
    mm6_weapons_set_energies(M.xw, WPN_N);
    M.snap = NO_STAGE;
    fprintf(stderr, "[exit] %s %d entered again: energy as left\n", code & 0x80 ? "MM6 stage" : "crossover stage", code & 0x7F);
    return 0;
}

/* 3E:D1F3 (LDA #$3B / JSR CB91 / JMP 3B:876E): MM6's ending, entered from Wily's last scene
 * (39:918E) and running to its JMP RESET (3B:8B60). The game is beaten: the fortress stage
 * reached is forgotten (and saved), so CONTINUE afterwards starts the fortresses at Mr. X 1. */
static int on_ending(uint16_t addr)
{
    (void)addr;
    if (!s_on || cyc_mod_isolated()) return 0;
    fprintf(stderr, "[exit] MM6 ending ($51 $%02X): fortress progress cleared\n", R(0x51));
    M.fort = 0;
    memset(M.caps, 0, sizeof M.caps);
    if (M.snap & 0x80) M.snap = NO_STAGE;
    mm6_save_write();
    return 0;
}
int mm6_exit_fortress_choice(int a)
{
    return s_on && a == 8 && M.fort >= 8 && M.fort <= 15 ? M.fort : a;
}
uint8_t mm6_exit_fortress(void) { return M.fort; }
void mm6_exit_set_fortress(uint8_t b)
{
    M.fort = b >= 8 && b <= 15 ? b : 0;
    M.snap = NO_STAGE;
    memset(M.caps, 0, sizeof M.caps);
}
void mm6_exit_caps(uint8_t out[4]) { memcpy(out, M.caps, CAPS_N); }
void mm6_exit_set_caps(const uint8_t in[4]) { memcpy(M.caps, in, CAPS_N); }

/* ---- savestate ----------------------------------------------------------------------- */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof M) return -1;
    M.version = SS_VERSION;
    memcpy(out, &M, sizeof M);
    return (int)sizeof M;
}
static int ss_valid(const uint8_t *in, int len)
{
    if (!len) return 1;
    return in && ((len == (int)sizeof M && in[0] == SS_VERSION) || (len == (int)SS_V1_SIZE && in[0] == 1)) && in[1] <= 2 && in[2] <= 1 && in[3] <= 2 && in[4] <= 2;
}
static void reset(void) { memset(&M, 0, sizeof M); M.snap = NO_STAGE; M.stage = NO_STAGE; }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    reset();
    if (len) memcpy(&M, in, (size_t)len);                          /* version 1: no capsules */
    M.version = SS_VERSION;
    return 1;
}

static const char *const k_hooks[] = {"mm6.exit.menu-open", "mm6.exit.fade-wait", "mm6.exit.fade-in", "mm6.exit.result", "mm6.exit.stage-begin",
                                      "mm6.exit.ending"};
void mm6_exit_enable(int on)
{
    s_on = on != 0;
    reset();
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i) nes_mod_set_function_hook_enabled(k_hooks[i], s_on);
}
void mm6_exit_register(void)
{
    reset();
    nes_mod_register_function_entry_plugin("mm6.exit.menu-open", 0x9363, on_menu_open);
    nes_mod_register_function_entry_plugin("mm6.exit.fade-wait", 0xC5F6, on_wait);
    nes_mod_register_function_entry_plugin("mm6.exit.fade-in", 0x960E, on_fade_in);
    nes_mod_register_function_entry_plugin("mm6.exit.result", 0xCD84, on_result);
    nes_mod_register_function_entry_plugin("mm6.exit.stage-begin", 0xCDC3, on_stage_begin);
    nes_mod_register_function_entry_plugin("mm6.exit.ending", 0xD1F3, on_ending);
    nes_mod_register_savestate_hook("mm6.exit", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.exit", ss_valid);
}
