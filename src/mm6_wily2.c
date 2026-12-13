/* Mega Man 2's Wily Castle: the flow between its stages (see mm6_wily2.h).
 *
 * MM6's main loop (3E:CD41-CDC0, tools/crossover/FORTRESS_FLOW.md section 1):
 *   CD41 stage select (3F:F05E) -> CD49 JSR CE58 (new stage: clear the checkpoint, far call
 *   $47 = 3B:BA3F weapon refill) -> CD4C load stage $51 -> play until $F0 != 0 -> CD84:
 *   $F0 = 3 game over (password + continue menu: CONTINUE -> CD49, STAGE SELECT -> CD41),
 *   1 stage clear (weapon get, password, menu), 2 death (CD4C, checkpoint kept),
 *   >= 4: CDBD JSR F6CF (the Wily castle map, far call $48 = 3B:BA9D) then CD49.
 * The Wily stages keep $51 = 0 (stage 0's slot holds the crossover stage). This module:
 *   - select (mm6_select.c, 3F:F18A): the MM2 centre cell stores $51 = $0C + n instead of 0,
 *     so 3F:F193 jumps to F6CF and MM6's Wily castle map runs instead of the boss intro
 *     (3F:F1A8); the map ORs $51 with 8 (3B:BB74) and draws the path to $51 & 7;
 *   - CD84 (hook "mm6.wily2.result"): a Wily stage clear ($F0 = 1) chooses the next Wily
 *     stage, sets $51 for the map and $F0 = 4, so MM6 runs the map and CD49; Wily 6's clear
 *     marks the castle cleared and leaves the stock path (password, menu);
 *   - CE58 (hook "mm6.wily2.new-stage"): $51 back to 0 before the load, the map is over; a
 *     stage entered from the select or by CONTINUE refills the weapons (MM2's rule: Wily 1
 *     and continues) and clears Wily 5's capsules, a chained one keeps the energy;
 *   - CE29 (hook "mm6.wily2.loaded", after the load 3E:DBD7 set HP $1B): Mega Man's HP kept
 *     through Wily 5's teleports, and a teleport's landing (no READY, below).
 * Wily 5 (MM2_WILY.md section 2.5) is MM2's teleporter room (screen $18, MM6 page 0) plus
 * the Wily Machine screens $28-$2A (pages 1-3) and the refight arena $19 (page 4; mm6x_mm2_screen; MM2 reaches them by teleport
 * only, each page is a locked room). Capsule i (MM2's wily_gate_y_table 0E:8268 /
 * wily_gate_x_table 0E:8270, read from the ROM) stands while bit i of the done mask is clear
 * (wily_spawn_gate_entities 0E:369: a spent capsule is not spawned at all, the BG pedestal
 * stays); it is drawn as MM2's type $7C (one sprite from its sprite def, bank $0F $F980/$FA80,
 * frames bank $0A; the tile from MM2's Wily CHR list $BD00 into sprite tile CAPS_TILE), its
 * colour 3 blinking $25 / $0F every 8 frames as wily_gate_indicator_ai (0E:7425) does to
 * sprite palette 2. Touching a capsule beams Mega Man out (MM6's teleport out 38:923A, as
 * MM2's wily_teleport_sequence: in place, the hub held MM2's wait_screen_fade), then reloads
 * Wily 5 at page 4, MM2's shared refight arena (screen $19, room $13: wily_gate_enter_boss
 * 0E:607 increments the hub's screen and room), as --mm2-checkpoint does ($0684, then $F0 = 2,
 * a reload without losing a life; no fade in). Contact is MM2's check_player_collision (0F:E55A) with the gate types'
 * ranges, read from the ROM (entity_ai_behavior_tbl 0F:D981, contact_damage_range_x/y_tbl
 * 0F:D4E4 / D584). Every teleport lands as MM2's teleport_in (reset_player_state): MM6's
 * READY object (slot 0 type 3, 3B:8DE2) is cut to the beam (its $34-frame wait ends at once,
 * no READY text) and he lands at the place MM2 puts him: (20, floor) in an arena
 * (wily_gate_enter_boss 0E:607), the won capsule in the hub, (28, floor) in the Machine room.
 * The arena is fought as MM2's: its BG colours 9-11 are set_palette_colors' (palette_color_data
 * 0E:849A, X = 5, or 2 for Bubble Man); Robot Master i is its guest (mm6_wily2_guest: the
 * enemy module runs stage i's kinds with its boss room's sprite CHR, their terrain queries read
 * the arena, and the stage slot's boss bytes are stage i's: mm6_crossover_guest_boss). Once he
 * has landed, the intro object $93 is made (3F:FA70, hook "mm6.wily2.actor" on the player's
 * turn) with MM2's music $0B; it drops at boss_default_x_px (0B:A4BD) at about MM2's speed,
 * poses, and the bar fills (3F:EF29, hook "mm6.wily2.bar-fill", delayed to MM2's timing);
 * MM6's walk-in, dark room and fade back (3F:FA03 / FA5F / 3E:DE7A, hooks "walkin", "intro",
 * "fade-back") do nothing there, and the intro object's white flash and sound $61
 * (31:98CF / 98D7) are read as $0F / $FF. Bubble Man's refight is under water as MM2's
 * player_ground_collision (0E:1501, boss_id 3): the arena's air metatiles read as water.
 * When the boss's slot 8 empties, MM2's process_sound_and_bosses (0F:C5A9) win runs
 * instead of MM6's victory: the music stops ($FF), the large health drops at the boss's place
 * (MM6's large life item $39 on MM2's timer: $FA frames after landing, no blink), and the $7D return capsule's light blinks above
 * the place he landed; touching it beams him out and the stage clear comes back here (CD84):
 * bit i set and the hub reloaded with him in capsule i (HP kept); after the 8th win the gate
 * room (page 1, screen $28: wily_gate_mark_beaten 0E:680) instead, with the $7E gate at
 * (80,3B). Touching the gate beams out and reloads page 2 (screen $29) with Mega Man at
 * (28,B4) and MM2's boss music $0B
 * (wily_gate_enter_final 0E:742); a death there restarts in the gate room ($0684 = 1, MM2's
 * checkpoint slot 4 = screen $28). A death in an arena respawns in the hub (MM2: checkpoint
 * slot 3), a game over restarts Wily 5 with all 8 capsules (continue). The Wily Machine is
 * placed on page 2 (mm6_wily2_inject; MM2 boss_id 12 at boss_default_x/y_px 0B:A4BD / A4CB)
 * as type MM6_WILY2_MACHINE; its kind and AI: mm6_boss2w_machine.c [M].
 * Its death ends Wily 5 by setting $F0 = 1 (no teleport out: MM2 drops Mega Man into Wily 6),
 * which this module's CD84 hook chains to the castle map and Wily 6.
 */
#include "mm6_wily2.h"
#include "mm6_crossover.h"
#include "mm6_bosses.h"
#include "mm6_save.h"
#include "mm6_ending2.h"
#include "mm6_music.h"
#include "mm6_enemies.h"
#include "mm6_world.h"
#include "mm6_proto.h"
#include "cyc_mod.h"
#include "cyc_core.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W_(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))

#define WILY1   MM6X_WILY2_FIRST
#define WILY5   (MM6X_WILY2_FIRST + 4)
#define WILY6   (MM6X_WILY2_FIRST + 5)
#define NO_REFIGHT 0xFF
enum { RF_NONE, RF_START, RF_ARENA, RF_GATE };   /* refight state: capsule touched (beam out, then the arena),
                                                    in the arena, the gate touched (beam out, then the Machine room) */
#define PAGE_GATE 1          /* Wily 5's gate room (MM2 screen $28) */
#define PAGE_MACHINE 2       /* the Wily Machine's room ($29) */
#define PAGE_ARENA MM6X_WILY5_ARENA   /* the refight arena (screen $19), every capsule's */
#define CAPS_TILE 0xFF       /* sprite tile for MM2's capsule light (the room's enemy page: no enemies there) */

/* Machine-side state (savestate record "mm6.wily2"). */
static struct {
    uint8_t version;
    uint8_t progress;     /* bits 0-2 Wily stage reached (0-5), bit 7 castle cleared */
    uint8_t map;          /* 8-13 while the castle map before that MM2 stage runs, else 0 */
    uint8_t chain;        /* the next CE58 is a chained Wily stage (keep the weapons) */
    uint8_t keep;         /* CE58 .. CE29: this load keeps the weapons */
    uint8_t refight;      /* Robot Master 0-7 of the refight, NO_REFIGHT */
    uint8_t rstate;       /* RF_* */
    uint8_t hub;          /* Wily 5 capsules done */
    uint8_t hp;           /* bit 7: HP to set after the hub reload (bits 0-6) */
    uint8_t live;         /* a Wily stage or refight arena is loaded (CE29) and playing */
    uint16_t frames;      /* frames played since that load (QA: MM6_WILY2_CLEAR) */
    uint8_t machine;      /* the Machine room is loaded: 1 place him, 2 MM2's music $0B to play */
    uint8_t back;         /* bit 7: the next Wily 5 load returns from refight (bits 0-2): place him there */
    uint8_t arena;        /* AR_*: MM2's refight arena (wily_gate_enter_boss .. wily_gate_mark_beaten) */
    uint8_t land;         /* 1: this reload lands him at (lx, ly + 9) without READY (MM2's reset_player_state) */
    uint8_t lx, ly;       /* there (ly: where MM2's capsule stands, 9 above his standing y) */
    uint8_t bpage, bx, by;   /* the refight boss's last place: MM2's large health drops there */
    uint8_t beam;         /* a Wily 5 teleport out runs: 1, 2 = then MM2's wait_screen_fade (BEAM_HOLD) */
    uint8_t held;         /* that wait has run */
    uint8_t pose;         /* arena intro: frames the boss has posed before the bar fills */
    uint8_t islot, ifall, iy, iwait;   /* the large health: slot ($FF none), falling, last y, still frames */
    uint8_t body;         /* the arena's boss body has been out (its slot 8 emptied: the win) */
    uint8_t intro;        /* the arena's intro object has been made */
    uint8_t bt;           /* the return capsule's beam (to the hub) runs */
} S;
#define SS_VERSION 5
#define RET_POSE 4           /* frames of the return beam's first pose (MM6: 8, 3F:E030) */
enum { AR_NONE, AR_PLACE, AR_FIGHT, AR_WON, AR_LEAVE };   /* arena: landing (the boss room sequence held),
                     the intro and fight, won (the $7D return capsule stands), its teleport out */
#define SCROLL 0x16          /* MM6's scroll object slot: it runs the boss room sequence (3F:F946) */

static int s_on;

static int cur(void) { return mm6_crossover_current(); }
static const uint8_t *gate_x(void);
static const uint8_t *gate_y(void);
static void intro_quiet(int on);
static void body_type(int on);
static void water_tiles(int on);
static void arena_timing(void);
static void ram_take(void);
static void ram_put(void);
static void won(void);

/* ---- queries ----------------------------------------------------------------- */
int mm6_wily2_map_pending(void) { return s_on && S.map >= 8 && S.map <= 13 ? S.map : -1; }
int mm6_wily2_cleared(void) { return (S.progress & 0x80) != 0; }
uint8_t mm6_wily2_progress(void) { return S.progress; }
void mm6_wily2_set_progress(uint8_t b) { S.progress = (uint8_t)((b & 0x80) | ((b & 7) < MM6X_WILY2_STAGES ? b & 7 : 0)); }
uint8_t mm6_wily2_hub_done(void) { return S.hub; }
void mm6_wily2_set_hub(uint8_t mask) { S.hub = mask; }
/* EXIT STAGE (mm6_exit.c) leaves the stage for the select: nothing pending (progress and hub kept) */
void mm6_wily2_leave(void)
{
    S.map = 0; S.chain = 0; S.keep = 0; S.refight = NO_REFIGHT; S.rstate = RF_NONE;
    S.hp = 0; S.live = 0; S.frames = 0; S.machine = 0; S.back = 0; S.arena = AR_NONE; S.land = 0;
    S.beam = 0; S.held = 0; S.pose = 0; S.islot = 0xFF; S.body = 0; S.intro = 0; S.bt = 0;
}
int mm6_wily2_keep_ammo(void) { return s_on && S.keep; }
int mm6_wily2_refight(void)
{
    return s_on && S.rstate == RF_ARENA && S.refight < 8 && cur() == WILY5 ? S.refight : -1;
}

int mm6_wily2_unlocked(void)
{
    if (!s_on || !mm6_crossover_stage_ready(WILY1)) return 0;
    uint64_t beaten = mm6_bosses_beaten();
    const char *qa = getenv("MM6_WPN_BEATEN");          /* QA: the weapons' "beaten" mask opens it too */
    if (qa) beaten |= (uint64_t)strtoull(qa, NULL, 16);
    return (beaten & 0xFF) == 0xFF;
}
int mm6_wily2_entry_stage(void)
{
    int w = mm6_wily2_cleared() ? 0 : S.progress & 7;
    while (w > 0 && !mm6_crossover_stage_ready(WILY1 + w)) --w;
    return WILY1 + w;
}
/* $51 for MM6's Wily castle map: $0C (Wily, fortress) + the marker of Wily n (MM6 has 4) */
static uint8_t map_51(int k) { int w = k - WILY1; return (uint8_t)(0x0C + (w < 3 ? w : 3)); }
uint8_t mm6_wily2_enter(int k)
{
    S.map = (uint8_t)mm6x_mm2_stage(k);
    S.chain = 0; S.keep = 0; S.refight = NO_REFIGHT; S.rstate = RF_NONE; S.hp = 0;
    return map_51(k);
}

/* ---- hooks --------------------------------------------------------------------- */
/* Reload crossover stage k at page `page` without a life lost: MM6's death exit ($F0 = 2,
 * 3E:CDB6 -> CD4C) restarts at the checkpoint page $0684. */
static void reload_at(int k, int page)
{
    mm6_crossover_choose(k);
    W_(0x0684, page); W_(0x0685, 0); W_(0x0686, 0);
    W_(0xF0, 2);
}

/* 3E:CD84 LDA $F0, after the play loop (the screen is black). */
static int on_result(uint16_t addr)
{
    (void)addr;
    int k = cur(), f = R(0xF0);
    if (!s_on || k < 0 || R(0x51) != 0) return 0;
    if (S.rstate == RF_START && k == WILY5 && S.refight < 8) {      /* capsule touched: to the arena */
        if (mm6_crossover_stage_ready(S.refight) && mm6_crossover_pages(WILY5) > PAGE_ARENA) {
            reload_at(WILY5, PAGE_ARENA);                            /* wily_gate_enter_boss: screen $19 */
            S.rstate = RF_ARENA;
            fprintf(stderr, "[wily2] refight %d: the arena, stage %d page %d\n", S.refight, WILY5, PAGE_ARENA);
            return 0;
        }
        S.rstate = RF_NONE; S.refight = NO_REFIGHT;
        W_(0xF0, 2);                                                 /* cannot: back into the hub */
        return 0;
    }
    if (S.rstate == RF_GATE && k == WILY5) {                         /* the gate: to the Wily Machine */
        S.rstate = RF_NONE;
        reload_at(WILY5, PAGE_MACHINE);
        fprintf(stderr, "[wily2] Wily Machine room: stage %d page %d\n", WILY5, PAGE_MACHINE);
        return 0;
    }
    if (S.rstate == RF_ARENA && S.refight < 8 && k == WILY5) {
        if (f == 1) {                                                /* the $7D return capsule: wily_gate_mark_beaten */
            S.hub |= (uint8_t)(1u << S.refight);                     /* (S.hp: his HP when he touched it) */
            S.back = (uint8_t)(0x80 | S.refight);
            fprintf(stderr, "[wily2] refight %d won: hub %02X\n", S.refight, S.hub);
        } else S.hp = 0;                                             /* a death: the hub with full HP */
        S.rstate = RF_NONE; S.refight = NO_REFIGHT; S.arena = AR_NONE;
        if (f == 1 || f == 2) reload_at(WILY5, S.hub == 0xFF ? PAGE_GATE : 0);   /* win or death: the hub (all 8: the gate room) */
        else mm6_crossover_choose(WILY5);                            /* game over: CONTINUE restarts Wily 5 */
        return 0;
    }
    if (!mm6x_is_wily2(k) || f != 1) return 0;
    if (k == WILY6) {                                                /* the castle is cleared */
        S.progress = 0x80;
        fprintf(stderr, "[wily2] castle cleared\n");
        if (mm6_ending2_begin()) {                                   /* MM2's ending in the castle-map screen */
            W_(0x51, map_51(k));                                     /* (mm6_ending2.c), then the stage select */
            W_(0xF0, 4);
        }
        return 0;                                                    /* without it: stock password, menu */
    }
    if (!mm6_crossover_stage_ready(k + 1)) return 0;
    mm6_crossover_choose(k + 1);
    S.map = (uint8_t)mm6x_mm2_stage(k + 1);
    S.chain = 1;
    W_(0x51, map_51(k + 1));
    W_(0xF0, 4);                                                     /* CDBD: the castle map, then CD49 */
    fprintf(stderr, "[wily2] Wily %d clear -> map -> Wily %d\n", k - WILY1 + 1, k - WILY1 + 2);
    return 0;
}

/* 3E:CE58 (from CD49): a new stage starts (checkpoint cleared, weapons refilled at 3B:BA3F). */
static int on_new_stage(uint16_t addr)
{
    (void)addr;
    int k = cur(), from_select = S.map != 0;                       /* the select (or QA) set the map */
    S.map = 0;
    if (!s_on || k < 0 || !mm6x_is_wily2(k)) { S.chain = 0; S.keep = 0; return 0; }
    if (R(0x51) & 0x08) W_(0x51, 0);                                 /* after the castle map: stage 0's slot */
    S.keep = S.chain;
    /* the capsules start over on CONTINUE (MM2) and on any other Wily stage; Wily 5 entered
     * from the select (left by EXIT STAGE, mm6_exit.c, or loaded from the save) keeps them */
    if (k != WILY5 || (!S.chain && !from_select)) S.hub = 0;
    const char *qa = getenv("MM6_WILY2_HUB");                        /* QA: these capsules done already */
    if (qa && k == WILY5) S.hub = (uint8_t)strtoul(qa, NULL, 16);
    S.chain = 0;
    S.refight = NO_REFIGHT; S.rstate = RF_NONE; S.machine = 0; S.back = 0;
    S.progress = (uint8_t)((S.progress & 0x80) | (k - WILY1));
    mm6_save_write();                                                /* the Wily stage reached */
    if (getenv("MM6_WILY2_TRACE")) fprintf(stderr, "[wily2] new stage %d keep %d progress %02X\n", k, S.keep, S.progress);
    return 0;
}

/* The standing Y of MM6's player on the floor under x of page `page` of stage k (the lowest
 * floor: scanned up from the bottom row), or -1 */
static int floor_y(int k, int page, int x)
{
    int wx = page * 256 + x, y = 0xEF;
    #define SOLID(t) ((t) == 1 || (t) == 5)
    while (y >= 0x20 && !SOLID(mm6_crossover_mm2_tile(k, wx, y))) y -= 16;
    if (y < 0x20) return -1;
    while (y >= 0x20 && SOLID(mm6_crossover_mm2_tile(k, wx, y))) y -= 16;
    #undef SOLID
    return ((y >> 4) + 1) * 16 - 0x0C;                               /* floor top - $0C (Wood Man's room: $B4) */
}
static void land_at(int x, int ly) { S.land = 1; S.lx = (uint8_t)x; S.ly = (uint8_t)ly; W_(0x0486, x); W_(0x9F, x); }

/* 3E:CE29, the stage is loaded (3E:DBD7 set HP $1B; 3E:CE1A put him at x $80). MM2's teleports
 * (capsule -> arena, return capsule -> hub, gate -> Machine room) keep his HP and put him straight
 * where MM2 does, landing in place without READY; a death's restart has READY and full HP. */
static int on_loaded(uint16_t addr)
{
    (void)addr;
    if (!s_on) return 0;
    S.keep = 0;
    S.live = cur() >= 0 && (mm6x_is_wily2(cur()) || mm6_wily2_refight() >= 0);
    S.frames = 0;
    S.land = 0; S.arena = AR_NONE; S.machine = 0;
    S.beam = 0; S.held = 0; S.pose = 0; S.islot = 0xFF; S.body = 0; S.intro = 0; S.bt = 0;
    int refight = mm6_wily2_refight();
    if ((S.hp & 0x80) && (cur() == WILY5 || refight >= 0)) W_(0x03E5, S.hp & 0x7F);
    S.hp = 0;
    if (cur() == WILY5 && R(0x0684) == PAGE_MACHINE) {
        W_(0x0684, PAGE_GATE);                                      /* a death restarts in the gate room */
        S.machine = 1;                                              /* MM2's boss music $0B once he is in */
        int fy = floor_y(WILY5, PAGE_MACHINE, 0x28);                /* wily_gate_enter_final: (28,B4) */
        land_at(0x28, (fy < 0 ? 0xB4 : fy) - 9);
    } else if (cur() == WILY5 && (S.back & 0x80) && gate_x()) {
        land_at(gate_x()[S.back & 7], gate_y()[S.back & 7]);        /* wily_gate_mark_beaten: the capsule, y + 7 */
    } else if (refight >= 0) {
        /* wily_gate_enter_boss: (20,B4) of the arena, music $0B, boss_wily_entrance (the boss room
         * sequence waits until he has landed, on_actor) */
        int fy = floor_y(WILY5, PAGE_ARENA, 0x20);
        land_at(0x20, (fy < 0 ? 0xB4 : fy) - 9);
        S.arena = AR_PLACE;
    }
    S.back = 0;
    if (getenv("MM6_WILY2_TRACE")) fprintf(stderr, "[wily2] loaded stage %d page %d land %d at %02X,%02X arena %d\n", cur(), R(0x57), S.land, S.lx, S.ly, S.arena);
    return 0;
}

/* ---- Wily 5's hub ---------------------------------------------------------------- */
static const uint8_t *gate_y(void) { const uint8_t *m = mm6_crossover_mm2_prg(); return m ? m + 0x0E * 0x4000 + (0x8268 - 0x8000) : NULL; }   /* wily_gate_y_table 0E:8268 */
static const uint8_t *gate_x(void) { const uint8_t *m = mm6_crossover_mm2_prg(); return m ? m + 0x0E * 0x4000 + (0x8270 - 0x8000) : NULL; }   /* wily_gate_x_table 0E:8270 */
#define GATE_X 0x80          /* wily_spawn_gate_entities: the $7E gate in slot $0E at (80,3B) */
#define GATE_Y 0x3B

/* Wily 5 in play on its page `page` (camera locked there), no refight or teleport pending */
static int hub_live(int page)
{
    /* $FB: 1 once the stage is up (3E:DC60), 0 in the pause menu (38:9293) */
    /* S.live: the stage was loaded (CE29) and is playing (not the title or the select before it) */
    if (!s_on || !S.live || cur() != WILY5 || S.rstate != RF_NONE || R(0x51) != 0 || R(0xF0) != 0 || R(0xFB) == 0) return 0;
    return R(0x046F) == page && R(0x57) == page && R(0x56) == 0;
}
/* The capsules (bit i clear: capsule i stands) or the gate (all 8 done) shown on this page */
static int shown(int *gate) { *gate = S.hub == 0xFF; return hub_live(*gate ? PAGE_GATE : 0); }
/* the refight arena of Robot Master S.refight is loaded and playing */
/* the arena's boss entrance runs (from the arena's first frame, as MM2's boss_wily_entrance) */
#define INTRO_ON (S.arena == AR_PLACE || S.arena == AR_FIGHT)
static int arena_now(void) { return mm6_wily2_refight() >= 0 && R(0x51) == 0 && R(0x57) == PAGE_ARENA; }
/* The arena's boss is Robot Master S.refight's own (its kinds, AI, CHR and weakness: the enemy
 * module runs stage S.refight while the arena is loaded, mm6_enemies.c stage_now; its terrain
 * queries read the arena, mm6_crossover_mm2_tile); its sprite CHR and palettes are its boss
 * room's (MM2: wily_gate_overlay_tbl, that room's overlay) */
int mm6_wily2_guest(void) { return mm6_wily2_refight(); }
int mm6_wily2_guest_page(void) { int g = mm6_wily2_refight(); return g < 0 ? -1 : mm6_crossover_pages(g) - 1; }
/* MM2's player_ground_collision (0E:1501): with boss_phase set and boss_id 3 the player has the
 * water parameters, whatever the tiles: Bubble Man's refight is under water (the arena's air) */
int mm6_wily2_water(int k, int x)
{
    return S.refight == 3 && mm6_wily2_refight() == 3 && (k == WILY5 || k == 3) && (x >> 8) == PAGE_ARENA &&
           (S.arena == AR_PLACE || S.arena == AR_FIGHT);
}
/* the refight is won and the $7D return capsule stands (in play) */
static int ret_shown(void) { return arena_now() && S.arena == AR_WON && R(0xF0) == 0 && R(0xFB) != 0; }

/* MM2's contact test for the capsules $7C-$7E (check_player_collision 0F:E55A): |dx| < range x
 * and |dy| < range y of their hitbox (entity_ai_behavior_tbl 0F:D981[type], then
 * contact_damage_range_x_tbl 0F:D4E4 / contact_damage_range_y_tbl 0F:D584: 2 and $18). MM2's
 * and MM6's player Y stand the same distance above a capsule (9). */
static int caps_touch(int type, int cx, int cy, int x, int y)
{
    const uint8_t *m = mm6_crossover_mm2_prg();
    if (!m) return 0;
    const uint8_t *f = m + 0x3C000u - 0xC000u;
    unsigned h = f[0xD981u + (unsigned)type];
    if (h >= 0x60) return 0;
    return abs(x - cx) < f[0xD4E4u + h] && abs(y - cy) < f[0xD584u + h];
}

/* MM2's type $7C (= $7D = $7E) sprite: its first frame's first sprite (sprite def bank $0F
 * $F980/$FA80 + type: [last anim, ticks, frame per anim]; frame bank $0A $8100/$8300: [count,
 * offset id, (tile, attr)..]; offsets $8400/$8500: [.., .., (y, x)..]) */
static int caps_sprite(int *dx, int *dy, uint8_t *tile, uint8_t *attr)
{
    const int type = 0x7C;   /* $7C-$7E share it */
    const uint8_t *m = mm6_crossover_mm2_prg();
    if (!m) return 0;
    #define RD(bank, a) ((a) >= 0xC000 ? m[0x3C000u + ((a) - 0xC000u)] : m[(bank) * 0x4000u + ((a) - 0x8000u)])
    unsigned p = RD(15, 0xF980u + type) | RD(15, 0xFA80u + type) << 8;
    if (p < 0xC000) return 0;
    unsigned f = RD(15, p + 2);
    if (!f) return 0;
    unsigned q = RD(10, 0x8100u + f) | RD(10, 0x8300u + f) << 8;
    if (q < 0x8000 || q >= 0xC000 || !RD(10, q)) return 0;
    unsigned oid = RD(10, q + 1), op = RD(10, 0x8400u + oid) | RD(10, 0x8500u + oid) << 8;
    if (op < 0x8000 || op >= 0xC000) return 0;
    *tile = RD(10, q + 2); *attr = (uint8_t)(RD(10, q + 3) & 0xC3);
    *dy = (int8_t)RD(10, op + 2); *dx = (int8_t)RD(10, op + 3);
    #undef RD
    return 1;
}
/* MM2 sprite tile t as Wily 5 loads it (chr_upload_list_wily $BD00 of bank 4: [count, (page,
 * pages, bank)..] from CHR $0000) */
static int caps_tile(uint8_t t, uint8_t out[16])
{
    const uint8_t *m = mm6_crossover_mm2_prg();
    if (!m) return 0;
    const uint8_t *list = m + (unsigned)(mm6x_mm2_stage(WILY5) & 7) * 0x4000u + (0xBD00u - 0x8000u);
    unsigned dest = 0, at = (unsigned)t * 16u;
    for (unsigned i = 0; i < list[0]; ++i) {
        unsigned page = list[1 + i * 3], n = list[2 + i * 3] * 0x100u, bank = list[3 + i * 3];
        if (at >= dest && at + 16 <= dest + n) {
            if (page < 0x80 || bank > 0x0E) return 0;
            memcpy(out, m + bank * 0x4000u + (page << 8) - 0x8000u + (at - dest), 16);
            return 1;
        }
        dest += n;
    }
    return 0;
}

/* 3F:E1E1, MM6's sprite pass starts ($8C = the OAM index): the standing capsules' lights */
static void oam(int x, int y, int tile, int attr)
{
    int i = R(0x8C);
    if (i >= 0xFC || x < 0 || x > 0xFF || y < 0 || y >= 0xEF) return;
    W_(0x0200 + i, y); W_(0x0201 + i, tile); W_(0x0202 + i, attr); W_(0x0203 + i, x);
    W_(0x8C, i + 4);
}
static int on_sprites(uint16_t addr)
{
    (void)addr;
    int gate, dx, dy; uint8_t tile, attr;
    if (cyc_mod_isolated() || !caps_sprite(&dx, &dy, &tile, &attr)) return 0;
    if (ret_shown()) { oam(S.lx + dx, S.ly + dy, CAPS_TILE, attr); return 0; }   /* the $7D return capsule */
    if (!shown(&gate)) return 0;
    const uint8_t *gx = gate_x(), *gy = gate_y();
    for (int i = 0; i < 8; ++i) {
        if (!gate && (S.hub >> i & 1)) continue;
        int x = gate ? GATE_X : gx[i], y = gate ? GATE_Y : gy[i];
        oam(x + dx, y + dy, CAPS_TILE, attr);
        if (gate) break;
    }
    return 0;
}

/* The capsule lights: tile and blink (sprite palette 2 colour 3, $037B in MM6's palette buffer) */
static void caps_light(void)
{
    int dx, dy; uint8_t tile, attr, want[16];
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    if (!caps_sprite(&dx, &dy, &tile, &attr)) return;
    if (chr && len >= 0x2000 && caps_tile(tile, want) && memcmp(chr + 0x1000 + CAPS_TILE * 16, want, 16))
        for (int i = 0; i < 16; ++i) cyc_mod_chr_poke((uint16_t)(0x1000 + CAPS_TILE * 16 + i), want[i]);
    uint8_t c = (R(0xF3) & 8) ? 0x25 : 0x0F;                        /* wily_gate_indicator_ai */
    uint16_t pa = (uint16_t)(0x0370 + 4 * (attr & 3) + 3);
    if (R(pa) != c) { W_(pa, c); W_(0x46, 1); }
}

/* Beam Mega Man out where he is, as MM2's wily_teleport_sequence (0E:644): MM6's teleport out
 * (38:923A, past 38:9208's wait for a floor, as mm6_boss2w.c's b2w_land_teleport: it rises
 * with sound $3A, then $F0 = 1); CD84 then loads where S.rstate says */
static void beam_out(int hold)
{
    S.beam = (uint8_t)(hold ? 2 : 1); S.held = 0;
    W_(0x060D, 0); W_(0x0624, 0);                                    /* no rise until 3E:DFD6 sets it */
    W_(0x05DF, 0); W_(0x05F6, 0); W_(0x05B1, 0); W_(0x05C8, 0);     /* slot 0's speeds */
    W_(0x0413, 0x92); W_(0x042A, 0x3A);                              /* slot 0's continuation (bank $38) */
}

void mm6_wily2_frame(void)
{
    if (!s_on || cyc_mod_isolated()) return;
    intro_quiet(arena_now() && INTRO_ON);
    body_type(mm6_wily2_refight() >= 0);
    water_tiles(arena_now() && mm6_wily2_water(WILY5, PAGE_ARENA * 256));
    /* MM2's teleport out (wily_teleport_sequence) is the beam's few frames in place; MM6's
     * (3E:DFB9) then rises at 2 px a frame until y < 8, then sets $F0 = 1: the rise ends at once */
    if (S.beam && R(0xF0) == 0 && R(0x03A0) == 0x04 && (R(0x0624) & 0x80) && R(0x04CB) >= 8 && R(0x04CB) < 0xF0) {
        W_(0x04CB, 4);
    }
    if (arena_now() && R(0xF0) == 0) arena_timing();
    /* QA: MM6_WILY2_CLEAR=N forces the stage clear ($F0 = 1, as the boss's teleport-out sets it)
     * N frames after each Wily stage is loaded (Wily 5: in the Machine room); in a refight arena
     * it removes the boss instead (the win: large health and the return capsule) */
    static int clear_at = -1;
    if (clear_at < 0) { const char *e = getenv("MM6_WILY2_CLEAR"); clear_at = e ? atoi(e) : 0; }
    if (S.live && R(0xF0) == 0 && R(0x51) == 0) {
        if (S.frames < 0xFFFF) S.frames++;
        if (clear_at > 0 && S.frames >= clear_at && arena_now()) {
            if (S.arena == AR_FIGHT && R(0x03A8) != 0 && R(0x03A8) != 0x93) {   /* not during the intro */
                W_(0x03A8, 0); W_(0x03FC + 8, 0xFF);
                fprintf(stderr, "[wily2] QA: refight boss removed\n");
            }
        } else if (clear_at > 0 && S.frames == clear_at && (cur() != WILY5 || R(0x046F) == PAGE_MACHINE)) {
            W_(0xF0, 1); S.live = 0;
            fprintf(stderr, "[wily2] QA: stage clear forced\n");
        }
    }
    if (R(0xF0) != 0) S.live = 0;
    /* MM2's teleports put him straight where he goes (reset_player_state: the landing in place,
     * no READY). MM6's restart shows READY (3B:8DE2: $34 frames on $05B1) and then beams him down
     * from y $10 (3F:E037): the wait is cut to its last frame and the beam, once it starts, is
     * moved down to 9 px above his standing place (it lands there at once); x held there */
    if (S.land && R(0xF0) == 0 && R(0x03A0) == 0x03) {
        unsigned c = (unsigned)R(0x0413) << 8 | R(0x042A);
        if (R(0x0486) != S.lx) { W_(0x0486, S.lx); W_(0x9F, S.lx); }
        if (c == 0x8DFD && R(0x05B1) > 1) W_(0x05B1, 1);
        else if (c != 0x8DFD && c != 0x8DE2 && R(0x04CB) <= 0x30 && R(0x04CB) < S.ly) { W_(0x04CB, S.ly); S.land = 0; }
    }
    if (S.machine == 1 && cur() == WILY5 && R(0xF0) == 0 && R(0x03A0) == 0x04 && R(0x0441) == 0x38) {
        S.machine = 0;
        mm6_music_mm2(0x0B);                                         /* wily_gate_enter_final */
    }
    if (arena_now() && R(0xF0) == 0) {
        /* landed and drawn (the landing's last frame hides him, 3F:E0D1; his own code shows him again;
         * the intro's frame loop then draws him as he stands) */
        if (S.arena == AR_PLACE && R(0x03A0) == 0x04 && R(0x0441) == 0x38 && !(R(0x03B7) & 1)) {
            S.arena = AR_FIGHT;                                      /* the intro may start */
            if (getenv("MM6_WILY2_TRACE")) fprintf(stderr, "[wily2] arena: landed\n");
        }
        int t8 = R(0x03A8);
        if (S.arena == AR_FIGHT && t8 && t8 != 0x93) { S.bpage = R(0x046F + 8); S.bx = R(0x0486 + 8); S.by = R(0x04CB + 8); }
        if (ret_shown()) {
            caps_light();
            int hp = R(0x03E5);
            if (R(0x04B4) == 0 && hp && !(hp & 0x80) && R(0x0441) == 0x38 && R(0x03A0) == 0x04 &&
                caps_touch(0x7D, S.lx, S.ly, R(0x0486), R(0x04CB))) {
                S.arena = AR_LEAVE;
                S.hp = (uint8_t)(0x80 | hp);
                beam_out((S.hub | 1 << S.refight) == 0xFF);              /* the 8th: wait_screen_fade first */
                if ((S.hub | 1 << S.refight) != 0xFF) S.bt = 1;          /* its pose shortened (on_beam_pose) */                                          /* then CD84 loads the hub */
                fprintf(stderr, "[wily2] return capsule touched at %02X,%02X\n", R(0x0486), R(0x04CB));
            }
        }
        return;
    }
    int gate;
    if (!shown(&gate)) return;
    caps_light();
    const uint8_t *gx = gate_x(), *gy = gate_y();
    int hp = R(0x03E5);
    /* touches only in play: his code in bank $38 (READY and the beam-in run in $3B) */
    if (!gx || R(0x04B4) != 0 || hp == 0 || (hp & 0x80) || R(0x0441) != 0x38) return;
    int x = R(0x0486), y = R(0x04CB);
    if (gate) {                                                      /* the Wily Machine gate $7E */
        if (caps_touch(0x7E, GATE_X, GATE_Y, x, y)) {
            S.rstate = RF_GATE;
            S.hp = (uint8_t)(0x80 | hp);                             /* kept into the Machine room */
            beam_out(0);                                             /* wily_gate_enter_final: no wait */
            fprintf(stderr, "[wily2] Wily Machine gate touched at %02X,%02X\n", x, y);
        }
        return;
    }
    for (int i = 0; i < 8; ++i) {
        if (S.hub >> i & 1) continue;
        if (!caps_touch(0x7C, gx[i], gy[i], x, y) || !mm6_crossover_stage_ready(i)) continue;
        S.refight = (uint8_t)i; S.rstate = RF_START;
        S.hp = (uint8_t)(0x80 | hp);                                 /* MM2 keeps his HP into the arena */
        beam_out(1);                                                 /* then CD84 loads the arena */
        fprintf(stderr, "[wily2] capsule %d touched at %02X,%02X\n", i, x, y);
        return;
    }
}

/* ---- the refight arena: MM2's boss_wily_entrance and the win --------------------------- */
#define BEAM_HOLD 0x24       /* frames the screen stays after the beam (MM2's wait_screen_fade, less our load) */
#define POSE_FRAMES 0x51     /* frames the boss poses before the bar fills (MM2: from the arena 96 frames, less ours) */
#define FALL_STEP 12         /* px a frame of the boss's drop (MM2: ~14 frames from the arena's first) */
static void arena_timing(void)
{
    const uint8_t *m = mm6_crossover_mm2_prg();
    /* the arena is no boss page of MM6's: the intro object $93 is made as the arena shows (as
     * 3F:FA70, run in an isolated call and the RAM it leaves kept), MM2's boss_wily_entrance
     * starting with the teleport in, with music $0B */
    if (INTRO_ON && !S.intro) {
        CycModRegs r;
        cyc_mod_regs(&r);
        S.intro = 1;
        for (int i = 0; i < 0x20; ++i) W_(0x0380 + i, R(0x0360 + i));     /* what the intro restores */
        mm6_music_mm2(0x0B);
        int ok = cyc_mod_isolate_begin();
        if (ok) {
            ok = cyc_mod_call(0xFA70, &r);
            if (ok) ram_take();
            cyc_mod_isolate_end();
        }
        if (ok) { ram_put(); mm6_enemies_boss_intro(); }          /* its boss's sprite bank and CHR */
        /* drawn while it waits: its pose (31:98BA: 3F:E522 X = 8, Y = F1FC[$063D], which shows
         * the object) and its colours (31:98C4: 3E:C9EF A = F214[$063D]), as its own start does */
        if (ok && (ok = cyc_mod_isolate_begin())) {
            CycModRegs q = r;
            q.x = 8; q.y = cyc_mod_peek((uint16_t)(0xF1FC + R(0x063D)));
            ok = cyc_mod_call(0xE522, &q);
            q = r; q.a = cyc_mod_peek((uint16_t)(0xF214 + R(0x063D)));
            ok = ok && cyc_mod_call(0xC9EF, &q);
            if (ok) ram_take();
            cyc_mod_isolate_end();
            if (ok) ram_put();
        }
        if (!ok) fprintf(stderr, "[wily2] the arena's intro object failed\n");
    }
    /* set_palette_colors (wily_door_transition): BG colours 9-11 from palette_color_data
     * (0E:849A), X = 5, or 2 for Bubble Man (the blue water room) */
    if (m) {
        const uint8_t *pc = m + 0x0E * 0x4000 + (0x849A - 0x8000) + (S.refight == 3 ? 0 : 3);
        int ch = 0;
        for (int i = 0; i < 3; ++i) if (R(0x0369 + i) != pc[i]) { W_(0x0369 + i, pc[i]); ch = 1; }
        if (ch) W_(0x46, (uint8_t)(R(0x46) + 1));
    }
    /* the boss drops at its boss_init x (boss_default_x_px 0B:A4BD [boss_id]), not MM6's $C0 */
    if (m && INTRO_ON && R(0x03A8) == 0x93 && !S.pose) W_(0x0486 + 8, m[0x0B * 0x4000 + (0xA4BD - 0x8000) + S.refight]);
    /* the boss's slot 8 emptied (its death rings, 31:9A24 -> E456): MM2's refight win */
    if (S.arena == AR_FIGHT) {
        int t8 = R(0x03A8);
        if (t8 && t8 != 0x93) S.body = 1;
        else if (!t8 && S.body) won();
    }
    /* the intro object (slot 8 type $93) drops the boss as Mega Man beams in (it waits, on_actor):
     * at MM2's speed down to his standing place (its own floor check, 31:98F3, lands him at once
     * when it runs, under water too) */
    if (INTRO_ON && R(0x03A8) == 0x93 && !S.pose && R(0x04B4 + 8) == 0) {
        /* his standing place: the floor (the pedestal's, $15 below Mega Man's standing y) less his
         * half height (MM2 boss_entrance_probe_y, bank 0B $8146 [boss_id], as the intro's probes) */
        int y = R(0x04CB + 8), lim = S.ly + 0x15 - (m ? m[0x0B * 0x4000 + (0x8146 - 0x8000) + S.refight] : 0x10);
        if (y < lim) {
            W_(0x04CB + 8, (uint8_t)(y + FALL_STEP < lim ? y + FALL_STEP : lim));
            if (y + FALL_STEP >= lim && getenv("MM6_WILY2_TRACE")) fprintf(stderr, "[wily2] arena: the boss stands\n");
        }
    }
    /* MM2's large health (pickup_check_state 0E:BCB7): falls, then lies $FA frames and goes (no
     * blink). MM6's item ($03FC < 0: 3B:92A9) counts $05B1 from $F0, then blinks $1E frames: held at
     * $FA / 1 while it falls, so it goes $FA frames after landing */
    if (S.islot < 0x18) {
        int s = S.islot;
        if (R(0x03A0 + s) != 0x39) {
            if (getenv("MM6_WILY2_TRACE")) fprintf(stderr, "[wily2] large health gone\n");
            S.islot = 0xFF; return;
        }
        if (S.ifall) {
            W_(0x05B1 + s, 0xFA); W_(0x05C8 + s, 1);
            uint8_t y = R(0x04CB + s);
            if (y != S.iy) { S.iy = y; S.iwait = 0; }
            else if (++S.iwait >= 6) {                            /* still 6 frames: it landed 6 frames ago */
                S.ifall = 0;
                W_(0x05B1 + s, 0xFA - 6);
                if (getenv("MM6_WILY2_TRACE")) fprintf(stderr, "[wily2] large health landed\n");
            }
        }
    }
}

/* go on at addr: a return address addr - 1 pushed (the hook then returns 1 = RTS) */
static void go(uint16_t addr)
{
    CycModRegs r;
    cyc_mod_regs(&r);
    uint8_t sp = (uint8_t)(r.s - 2);
    W_(0x0100 + (uint8_t)(sp + 1), (uint8_t)(addr - 1));
    W_(0x0100 + (uint8_t)(sp + 2), (uint8_t)((addr - 1) >> 8));
    r.s = sp;
    cyc_mod_set_regs(&r);
}

/* MM2's large health $76 (fortress_enemy_no_boss 0B:A06B, stage $0C): dropped where the boss was,
 * falling. Here MM6's large life item $39 (+10 HP, as MM2's health_refill_large), made in a free
 * slot as MM6's spawner (3A:81F0) makes an item: AI entry 3A:82C9 / 83C9 / 84C9 + type, sprite
 * bank 3A:85C9 + type / 16 (read from the ROM). */
static void drop_health(void)
{
    size_t n = 0;
    const uint8_t *img = cyc_mod_prg_data_rw(&n);
    const unsigned t = 0x39;
    if (!img || n < 0x74600u) return;
    int s = -1;
    for (int i = 0x15; i >= 1 && s < 0; --i) if (!R(0x03A0 + i)) s = i;   /* (the death rings took 16, 3F:ED3E) */
    if (s < 0) return;
    W_(0x03A0 + s, t);
    W_(0x042A + s, img[0x742C9 + t]); W_(0x0413 + s, img[0x743C9 + t]); W_(0x0441 + s, img[0x744C9 + t]);
    W_(0x0458 + s, img[0x745C9 + (t >> 4)]);
    W_(0x03B7 + s, 1); W_(0x03FC + s, 0xFF); W_(0x03E5 + s, 0xFF);
    static const uint16_t clr[] = {0x05DF, 0x05F6, 0x060D, 0x0624, 0x0583, 0x056C, 0x04B4, 0x05B1, 0x05C8, 0x049D, 0x04E2};
    for (unsigned c = 0; c < sizeof clr / sizeof clr[0]; ++c) W_(clr[c] + s, 0);
    W_(0x046F + s, S.bpage); W_(0x0486 + s, S.bx); W_(0x04CB + s, S.by);
    S.islot = (uint8_t)s; S.ifall = 1; S.iy = S.by; S.iwait = 0;
}

/* The boss is gone (MM2: process_sound_and_bosses 0F:C5A9 with boss_mode_flag != $FF): the
 * music stops, the large health drops, the $7D return capsule stands where he came in
 * ((20,AB) in MM2's arena, where he stood); no victory, no teleport: he walks into it. */
static void won(void)
{
    S.arena = AR_WON;
    mm6_music_mm2(0xFF);                                             /* fortress_enemy_no_boss: $FF */
    drop_health();
    fprintf(stderr, "[wily2] refight %d: boss beaten, return capsule at %02X,%02X\n", S.refight, S.lx, S.ly);
}

/* MM6's intro object (31:98CA) flashes the backdrop white ($0370 = $30) with sound $61 every 16
 * frames while the boss drops; MM2's entrance does neither: in the arena the two operands read
 * $0F and $FF (no sound) instead. Read overrides are host policy: set while the arena fights. */
static int s_quiet;
static void intro_quiet(int on)
{
    static const uint32_t off[2] = {0x31u * 0x2000u + 0x18D1u, 0x31u * 0x2000u + 0x18D8u};
    static const uint8_t stock[2] = {0x30, 0x61}, quiet[2] = {0x0F, 0xFF};
    if (on == s_quiet) return;
    for (int i = 0; i < 2; ++i) {
        cyc_mod_remove_prg_read_override(off[i]);
        if (on) cyc_mod_set_prg_read_override(off[i], stock[i], quiet[i]);
    }
    s_quiet = on;
}

/* The intro object's boss bytes of the stage slot (31:9D43 the type made at its end, palette set
 * $64, the drop probes: mm6_crossover_guest_boss) as Robot Master S.refight's while the arena
 * is loaded. Host policy (read overrides). */
static int s_guest = -1;
static void body_type(int on)
{
    int g = on ? S.refight : -1;
    if (g == s_guest) return;
    mm6_crossover_guest_boss(g);
    s_guest = g;
}

/* Bubble Man's refight is under water (mm6_wily2_water): MM6's player physics read the water
 * from the metatile flags (art bank $6E, page DF61[$51] + 4, the type in bits 4-7, as 3E:D284):
 * the arena's air metatiles read as water (8) while it lasts. */
#define WATER_MAX 16
static uint32_t s_water_off[WATER_MAX];
static int s_nwater;
static void water_tiles(int on)
{
    if (!on) {
        for (int i = 0; i < s_nwater; ++i) cyc_mod_remove_prg_read_override(s_water_off[i]);
        s_nwater = 0;
        return;
    }
    if (s_nwater) return;
    /* 3E:D284 as mm6_world.c, on the physical banks behind the stage's aliases $6E / $6F */
    int art = mm6_crossover_tsa_bank(WILY5);
    if (art < 0 || R(0x51) != 0) return;
    unsigned tiles = mm6_controls_prg(0x3E, 0xDF61u), base = R(0x52) | R(0x53) << 8;
    for (int y = 8; y < 0xE0; y += 16)
        for (int x = PAGE_ARENA * 256 + 8; x < PAGE_ARENA * 256 + 256; x += 16) {
            unsigned block = mm6_controls_prg((unsigned)art + 1, base + ((unsigned)(y >> 5) << 8) + (unsigned)(x >> 5));
            unsigned meta = mm6_controls_prg((unsigned)art, ((unsigned)R(0x67) << 8) + (R(0x66) & 252u) + block * 4 + (((x >> 4) & 1) | ((y >> 3) & 2)));
            uint32_t off = (uint32_t)art * 8192u + (((tiles + 4u) * 256u + meta) & 8191u);
            uint8_t flags = (uint8_t)mm6_controls_prg((unsigned)art, (tiles + 4u) * 256u + meta);
            int dup = 0;
            for (int i = 0; i < s_nwater; ++i) dup |= s_water_off[i] == off;
            if ((flags >> 4) != 0 || dup || s_nwater == WATER_MAX) continue;
            if (cyc_mod_set_prg_read_override(off, flags, (uint8_t)((flags & 0x0F) | 0x80))) s_water_off[s_nwater++] = off;
        }
    if (getenv("MM6_WILY2_TRACE")) fprintf(stderr, "[wily2] water: %d metatiles (bank %02X)\n", s_nwater, art);
}

/* 3F:E482, X = $8F = the object about to resume. MM6's scroll object runs the boss room sequence
 * (3F:F946: walk-in, intro, wait for the boss, victory, teleport): it waits while he lands, and
 * after the boss it is held (the win is MM2's, won()). */
static int on_actor(uint16_t addr)
{
    (void)addr;
    if (!s_on || cyc_mod_isolated() || !arena_now()) return 0;
    /* the intro object (made with the arena, arena_timing) runs its own frame loop, which would
     * stop every other object: it waits while Mega Man beams in (its drop is arena_timing's) */
    if (R(0x8F) == 8 && R(0x03A8) == 0x93 && S.arena == AR_PLACE) return 1;
    if (R(0x8F) != SCROLL || R(0x03A0 + SCROLL) != 0x80) return 0;
    unsigned c = (unsigned)R(0x0413 + SCROLL) << 8 | R(0x042A + SCROLL);
    if (S.arena == AR_FIGHT && c == 0xF95F && R(0x03A8) == 0) won();  /* F95C: waits while slot 8 is there */
    return S.arena != AR_FIGHT;
}
/* 3F:FA03, the boss room's door sound and walk-in (until x >= $40): MM2 has neither */
static int on_walkin(uint16_t addr)
{
    (void)addr;
    return arena_now() && INTRO_ON;                                  /* RTS */
}
/* 3F:FA5F, before the intro object $93: MM6 darkens the room (3E:DE59: the palette kept at
 * $0380 for the intro to restore, then two steps down), the boss music and 60 frames' wait. MM2 starts the boss's entrance at once with music $0B (wily_gate_enter_boss). */
static int on_intro(uint16_t addr)
{
    (void)addr;
    if (!arena_now() || !INTRO_ON) return 0;
    for (int i = 0; i < 0x20; ++i) W_(0x0380 + i, R(0x0360 + i));     /* 3E:DEA3's copy, which the intro restores */
    mm6_music_mm2(0x0B);
    go(0xFA70);                                                      /* LDX #$08 / LDY #$93: the intro object */
    return 1;
}

/* 3E:DE7A, the intro's fade back from the darkened room (4 steps of 8 frames): the arena was not
 * darkened (on_intro), so nothing to do */
static int on_fade_back(uint16_t addr)
{
    (void)addr;
    return arena_now() && INTRO_ON;                                  /* RTS */
}

/* 3E:CA3D, MM6's stage-exit fade (CD6B, after $F0 != 0): $48 up by $10 every 4 frames to $50,
 * then rendering off. After a beam-out the screen holds nothing but the HUD bars; a Wily stage
 * cleared with Mega Man still standing there (the Wily Machine's death: MM2 drops him into the next
 * stage, no teleport) goes black at once as MM2's (2 frames after boss_phase $FF) instead of fading
 * the bars for 16 frames. Wily 6's clear (the ending) keeps MM6's path. */
static int on_exit_fade(uint16_t addr)
{
    (void)addr;
    const int k = cur();
    if (!s_on || R(0xF0) != 1) return 0;
    if (S.beam) {                                                    /* Wily 5's teleports: no fade */
        if (S.beam == 2 && !S.held) {                                /* wait_screen_fade: the screen stays */
            S.held = 1;
            CycModRegs r;
            cyc_mod_regs(&r); r.a = BEAM_HOLD; cyc_mod_set_regs(&r);
            go(0xCA3D); go(0xC5F6);                                  /* 3E:C5F6 waits A frames, then here */
            return 1;
        }
    } else {
        if (k < WILY1 || k >= WILY6) return 0;
        const uint8_t y = R(0x04CB);
        if (R(0x03A0) != 4 || y < 0x10 || y >= 0xF0) return 0;      /* beamed out: MM6's fade */
    }
    if (R(0x48) < 0x50) W_(0x48, 0x50);                              /* as the loop leaves it */
    W_(0xFD, 0);
    cyc_mod_io_write(0x2001, 0);                                     /* 3E:CA50-CA54 */
    if (getenv("MM6_WILY2_TRACE")) fprintf(stderr, S.beam ? "[wily2] teleport: black at once\n" : "[wily2] Wily %d cleared in place: black at once\n", k - WILY1 + 1);
    return 1;                                                        /* RTS */
}

/* 3E:CA89, the fade in after a load (CD4F: $48 from $50 down by $10 every 4 frames). MM2's
 * teleports show the next screen at once: a landing reload starts unfaded. */
static int on_fade_in(uint16_t addr)
{
    (void)addr;
    if (!s_on || !S.land) return 0;
    W_(0xFD, 0x1E); W_(0x48, 0); W_(0x46, (uint8_t)(R(0x46) + 1));   /* as CA8A-CAA0 ends */
    return 1;                                                        /* RTS */
}

/* 3F:EF29, the boss bar fills (4 frames a unit). MM2's boss poses after its drop (~82 frames)
 * before the bar fills: here the intro's sprites run POSE_FRAMES frames first (3F:E005, one
 * frame with the sprite pass; X kept), then the fill. */
static int on_bar_fill(uint16_t addr)
{
    (void)addr;
    if (!arena_now() || !INTRO_ON || R(0x03A8) != 0x93 || S.pose >= POSE_FRAMES) return 0;
    if (!S.pose && getenv("MM6_WILY2_TRACE")) fprintf(stderr, "[wily2] arena: the boss landed\n");
    if (S.pose == POSE_FRAMES - 1 && getenv("MM6_WILY2_TRACE")) fprintf(stderr, "[wily2] arena: the bar fills\n");
    S.pose++;
    go(0xEF29); go(0xE005);
    return 1;
}

/* 3E:DC74, the stage load's nametable rows (3E:DC66 after its CHR uploads: 30 rows of metatiles
 * decoded, each written by 3E:C7DE with rendering off, ~7 frames of CPU). MM2's return to the hub
 * (wily_gate_mark_beaten 0E:680) draws nothing: its hub is the screen beside the arena. On the
 * return to the hub the rows run in an isolated call whose PPU flushes (C7DE, hook
 * "mm6.wily2.flush") are written into a copy of CIRAM; then that CIRAM and the RAM the rows
 * changed are put in place at once, and PPUCTRL as C7DE leaves it ($FC): the same machine
 * state, without the frames. Scratch buffers only (nothing kept between frames). */
static uint8_t s_ci[0x800];
static int s_capture;
static void ci_put(unsigned addr, uint8_t v)
{
    if ((addr & 0x3FFF) >= 0x2000 && (addr & 0x3FFF) < 0x3F00) s_ci[addr & 0x7FF] = v;   /* vertical mirroring */
}
/* 3E:C7DE as it writes the PPU: $60 = $68 a row ($07B0: 32 tiles at $5D:$5C & $E0, +1; $0300 + ($6A
 * & $F8): 8 attributes at $5F:$5E & $F8), else a column (+32: $1E - $6C tiles from $07B0 + ($5B & 3)
 * at $5D:$5C, then 8 - $6C / 4 attributes $0300 + $6A, +8, at $5F:$5E, $5E += 8 each) */
static int on_flush(uint16_t addr)
{
    (void)addr;
    if (!s_capture || !cyc_mod_isolated()) return 0;
    uint8_t f = R(0x60);
    if (!f) return 1;
    W_(0x60, 0);
    if (f == 0x68) {
        unsigned a = (unsigned)R(0x5D) << 8 | (R(0x5C) & 0xE0);
        for (int i = 0; i < 32; ++i) ci_put(a + (unsigned)i, R(0x07B0 + i));
        unsigned b = (unsigned)R(0x5F) << 8 | (R(0x5E) & 0xF8), x = R(0x6A) & 0xF8;
        for (int i = 0; i < 8; ++i) ci_put(b + (unsigned)i, R(0x0300 + ((x + (unsigned)i) & 0xFF)));
        return 1;
    }
    unsigned a = (unsigned)R(0x5D) << 8 | R(0x5C), x = R(0x5B) & 3;
    for (int n = 0x1E - R(0x6C); n > 0; --n, a += 32, ++x) ci_put(a, R(0x07B0 + x));
    uint8_t d = (uint8_t)(R(0x6C) >> 2);
    W_(0x1D, d);
    unsigned ax = R(0x6A);
    for (int n = 8 - d; n > 0; --n) {
        ci_put((unsigned)R(0x5F) << 8 | R(0x5E), R(0x0300 + (ax & 0xFF)));
        ax += 8; W_(0x5E, (uint8_t)(R(0x5E) + 8));
    }
    return 1;
}
/* RAM 0-$7FF of a finished isolated call, poked into the machine where it differs */
static uint8_t s_ram[0x800];
static void ram_take(void) { for (int i = 0; i < 0x800; ++i) s_ram[i] = cyc_mod_peek((uint16_t)i); }
static void ram_put(void)
{
    for (int i = 0; i < 0x800; ++i)
        if (cyc_mod_peek((uint16_t)i) != s_ram[i]) cyc_mod_poke((uint16_t)i, s_ram[i]);
}
static int fast_load(void) { return s_on && !cyc_mod_isolated() && (S.back & 0x80) && cur() == WILY5 && R(0x0684) == 0; }   /* to the hub */

/* 3F:E024, the teleport out's first pose (3E:DFC3: E012 shows him, E522 X = 0 Y = 6, then 8
 * frames, 3F:E030). The return to the hub is MM2's beam then at once the hub (wily_gate_mark_beaten
 * 0E:680 draws nothing): MM6's load takes 3 frames more, so this pose lasts RET_POSE frames */
static int on_beam_pose(uint16_t addr)
{
    (void)addr;
    if (!s_on || cyc_mod_isolated() || !S.bt || R(0x8F) != 0) return 0;
    CycModRegs r, q;
    cyc_mod_regs(&r);
    int ok = cyc_mod_isolate_begin();
    if (ok) {
        q = r;
        ok = cyc_mod_call(0xE012, &q);
        q = r; q.x = 0; q.y = 6;
        ok = ok && cyc_mod_call(0xE522, &q);
        if (ok) ram_take();
        cyc_mod_isolate_end();
    }
    if (!ok) return 0;
    ram_put();
    r.x = RET_POSE;
    cyc_mod_set_regs(&r);
    go(0xE030);                                                      /* LDX #$08's loop, X frames */
    return 1;
}

/* a CPU read of ROM as mapped now (in an isolated scope: as it maps there), with the PRG read
 * redirects (the crossover's CHR page, mm6_crossover.c) applied; byte overrides are not */
static int prg_read(uint16_t addr, uint8_t *v)
{
    size_t off = cyc_mod_prg_offset(addr);
    if (off == SIZE_MAX) return 0;
    for (unsigned i = 0; cyc_mod_prg_redirects && i < cyc_mod_prg_redirect_count(); ++i) {
        const CycModPrgRedirect *d = &cyc_mod_prg_redirects[i];
        if (d->len && off >= d->offset && off < (size_t)d->offset + d->len) { off = d->src + (off - d->offset); break; }
    }
    *v = (uint8_t)mm6_controls_prg((unsigned)(off / 8192u), (unsigned)(off % 8192u));   /* the cart as loaded */
    return 1;
}

/* 3E:CAA4 with rendering off ($FD = 0) and no upload pending ($84 = 0): a CHR packet A copied to
 * CHR RAM by the CPU (3E:C95C's descriptor, its PRG bank by 3E:CB91, $87 x 16 bytes), ~1-2 frames
 * each. On the return to the hub (as on_rows) the bytes are read in an isolated call and written
 * at once, with the RAM the routine leaves and its last PPUCTRL ($FC) and MMC3 select ($4C). */
static int on_chr(uint16_t addr)
{
    (void)addr;
    if (!fast_load() || R(0xFD) != 0 || R(0x84) != 0) return 0;
    static uint8_t buf[0x2000];
    CycModRegs orig, r;
    cyc_mod_regs(&orig);
    unsigned dest = 0, count = 0;
    if (!cyc_mod_isolate_begin()) return 0;
    r = orig;
    int ok = cyc_mod_call(0xC95C, &r);
    if (ok) {
        count = (R(0x87) ? R(0x87) : 256u) * 16u;
        dest = (unsigned)R(0x86) << 8 | R(0x85);
        unsigned src = (unsigned)R(0x84) << 8 | R(0x83);
        uint8_t r7 = R(0x4B);                                        /* CB91 maps $8000 only: $A000 stays */
        r = orig; r.y = R(0x8A);
        ok = dest + count <= 0x2000 && cyc_mod_call(0xCBC0, &r);     /* $8000 = Y (and $A000 = Y + 1) */
        r = orig; r.a = r7;
        ok = ok && cyc_mod_call(0xCBDA, &r);                         /* $A000 back as it was */
        for (unsigned i = 0; ok && i < count; ++i) ok = prg_read((uint16_t)(src + i), &buf[i]);
    }
    cyc_mod_isolate_end();
    if (!ok || !cyc_mod_isolate_begin()) return 0;
    r = orig;
    ok = cyc_mod_call(0xCAA4, &r);
    if (ok) ram_take();
    cyc_mod_isolate_end();
    if (!ok) return 0;
    for (unsigned i = 0; i < count; ++i) cyc_mod_chr_poke((uint16_t)(dest + i), buf[i]);
    ram_put();
    cyc_mod_io_write(0x2000, R(0xFC));                               /* CAA4's last PPUCTRL */
    cyc_mod_io_write(0x8000, R(0x4C));                               /* 3E:CBE9's last bank select */
    orig.a = r.a; orig.x = r.x; orig.y = r.y; orig.p = r.p;
    cyc_mod_set_regs(&orig);
    if (getenv("MM6_WILY2_TRACE")) fprintf(stderr, "[wily2] CHR packet at once: %u bytes at $%04X\n", count, dest);
    return 1;
}

static int on_rows(uint16_t addr)
{
    (void)addr;
    if (!fast_load() || R(0x57) != 0) return 0;
    size_t n = 0;
    const uint8_t *c = cyc_ppu_ciram(&n);
    if (!c || n < sizeof s_ci) return 0;
    memcpy(s_ci, c, sizeof s_ci);
    CycModRegs orig, r;
    cyc_mod_regs(&orig);
    if (!cyc_mod_isolate_begin()) return 0;
    cyc_mod_allow_isolated_hooks(true);
    s_capture = 1;
    r = orig;
    int ok = cyc_mod_call(0xDC74, &r);
    s_capture = 0;
    if (ok) ram_take();
    cyc_mod_allow_isolated_hooks(false);
    cyc_mod_isolate_end();
    if (!ok && getenv("MM6_WILY2_TRACE")) fprintf(stderr, "[wily2] hub rows: the isolated call failed\n");
    if (!ok) return 0;
    c = cyc_ppu_ciram(&n);
    for (size_t i = 0; i < sizeof s_ci; ++i)
        if (c[i] != s_ci[i]) cyc_mod_ciram_upload(i, s_ci + i, 1);
    ram_put();
    cyc_mod_io_write(0x2000, R(0xFC));                               /* 3E:C7DE's last PPUCTRL ($FC) */
    orig.a = r.a; orig.x = r.x; orig.y = r.y; orig.p = r.p;
    cyc_mod_set_regs(&orig);
    if (getenv("MM6_WILY2_TRACE")) fprintf(stderr, "[wily2] hub rows drawn at once\n");
    return 1;                                                        /* RTS: DC66's own (3E:DCB9) */
}

/* Wily 5's Wily Machine (MM2 boss_id 12): placed on the Machine room's page at MM2's
 * boss_default_x_px / boss_default_y_px (0B:A4BD / 0B:A4CB, index 12) */
int mm6_wily2_inject(int k, uint8_t *page, uint8_t *x, uint8_t *y, uint8_t *type)
{
    const uint8_t *m = mm6_crossover_mm2_prg();
    if (k != WILY5 || !m) return 0;
    *page = PAGE_MACHINE; *type = MM6_WILY2_MACHINE;
    *x = m[0x0B * 0x4000u + (0xA4BDu - 0x8000u) + 12];
    *y = m[0x0B * 0x4000u + (0xA4CBu - 0x8000u) + 12];
    return 1;
}

/* ---- savestate ----------------------------------------------------------------- */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S) return -1;
    S.version = SS_VERSION;
    memcpy(out, &S, sizeof S);
    return (int)sizeof S;
}
static int ss_valid(const uint8_t *in, int len)
{
    if (!len) return 1;
    return in && len == (int)sizeof S && in[0] == SS_VERSION;
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    memset(&S, 0, sizeof S);
    S.refight = NO_REFIGHT;
    if (len) memcpy(&S, in, sizeof S);
    intro_quiet(0); water_tiles(0); s_guest = -1;                     /* host policy: set again next frame */
    return 1;
}

static const char *const k_hooks[] = {"mm6.wily2.result", "mm6.wily2.new-stage", "mm6.wily2.loaded", "mm6.wily2.sprites",
                                      "mm6.wily2.actor", "mm6.wily2.walkin", "mm6.wily2.intro", "mm6.wily2.fade-back", "mm6.wily2.exit-fade", "mm6.wily2.fade-in", "mm6.wily2.bar-fill",
                                      "mm6.wily2.rows", "mm6.wily2.flush", "mm6.wily2.chr",
                                      "mm6.wily2.beam-pose"};
void mm6_wily2_enable(int on)
{
    s_on = on;
    intro_quiet(0); body_type(0); water_tiles(0);
    memset(&S, 0, sizeof S);
    S.refight = NO_REFIGHT;
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i) nes_mod_set_function_hook_enabled(k_hooks[i], on);
}
void mm6_wily2_register(void)
{
    nes_mod_register_function_entry_plugin("mm6.wily2.result", 0xCD84, on_result);
    nes_mod_register_function_entry_plugin("mm6.wily2.new-stage", 0xCE58, on_new_stage);
    nes_mod_register_function_entry_plugin("mm6.wily2.loaded", 0xCE29, on_loaded);
    nes_mod_register_function_entry_plugin("mm6.wily2.rows", 0xDC74, on_rows);
    nes_mod_register_function_entry_plugin("mm6.wily2.flush", 0xC7DE, on_flush);
    nes_mod_register_function_entry_plugin("mm6.wily2.chr", 0xCAA4, on_chr);
    nes_mod_register_function_entry_plugin("mm6.wily2.beam-pose", 0xE024, on_beam_pose);
    nes_mod_register_function_entry_plugin("mm6.wily2.sprites", 0xE1E1, on_sprites);
    nes_mod_register_function_entry_plugin("mm6.wily2.actor", 0xE482, on_actor);
    nes_mod_register_function_entry_plugin("mm6.wily2.walkin", 0xFA03, on_walkin);
    nes_mod_register_function_entry_plugin("mm6.wily2.intro", 0xFA5F, on_intro);
    nes_mod_register_function_entry_plugin("mm6.wily2.fade-back", 0xDE7A, on_fade_back);
    nes_mod_register_function_entry_plugin("mm6.wily2.exit-fade", 0xCA3D, on_exit_fade);
    nes_mod_register_function_entry_plugin("mm6.wily2.fade-in", 0xCA89, on_fade_in);
    nes_mod_register_function_entry_plugin("mm6.wily2.bar-fill", 0xEF29, on_bar_fill);
    nes_mod_register_savestate_hook("mm6.wily2", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.wily2", ss_valid);
}
