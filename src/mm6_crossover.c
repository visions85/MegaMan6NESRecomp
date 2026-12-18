/* MM2 x MM6 crossover: forces a 5 MB MMC3 cartridge (engine PRG expansion,
 * cyc_mod_expand_prg) and places Mega Man 2's PRG in the appended banks.
 * The appended contents are a pure function of the MM2 ROM the player
 * supplies (or 0xFF filler), so save states and netplay stay reproducible:
 * the engine's PRG hash covers the whole expanded image. No ROM bytes are
 * shipped with this mod. */
#include "mm6_set1.h"   /* [H1] */
#include "mm6_crossover.h"
#include "mm6_scene3.h"
#include "mm6_scene4.h"
#include "mm6_scene5.h"   /* [C5] */
#include "mm6_scene1.h"
void mm6_boss2w_frame(int k);           /* [B] mm6_boss2w.c (its header pulls in the enemy data) */
void mm6_boss3w_frame(int k);
void mm6_boss4w_frame(int k);   /* [K4a] */
void mm6_boss5w_frame(int k);   /* [D5a] mm6_boss5w.c: MM5 castle bosses */
void mm6_boss1w_frame(int k);   /* [B1a] mm6_boss1w.c: MM1 castle bosses */
void b3w_holo_register(void);          /* [W3a] mm6_boss3w_holograph.c */           /* [W3a] mm6_boss3w.c */
void mm6_boss3d_frame(int k);           /* [D3] mm6_boss3d.c: Doc Robots */
void mm6_boss3d_register(void);
void mm6_boss3d_enable(int on);
void b4w_bar_register(void);           /* [W4b] mm6_boss4w_capsule.c: MM4 Wily Machine 4 / Capsule boss bar row */
void b2w_alien_register(void);          /* [A] mm6_boss2w_alien.c: the Alien's stars (sprite pass hook) */
void b2w_dragon_register(void);         /* [B2] mm6_boss2w_dragon.c: the breath pool (state record, sprite pass hook) */
void b2w_lock_register(void);           /* [M] mm6_boss2w.c: the fortress bosses' input lock (savestate) */
#include "mm6_layer4.h"
#include "mm6_crossover4.h"
#include "mm6_crossover5.h"
#include "mm6_crossover1.h"
#include "mm6_save.h"
#include "mm6_options.h"
#include "mm6_tanks.h"
#include "mm6_water.h"
#include "mm6_music.h"
#include "mm6_intro.h"
#include "mm6_enemies.h"
#include "mm6_bosses.h"
#include "mm6_weapons.h"
#include "mm6_scene2.h"
#include "mm6_exit.h"
#include "mm6_wily2.h"
#include "mm6_wily3h.h"
#include "mm6_wily4h.h"
#include "mm6_wily3.h"
#include "mm6_wily4.h"
#include "mm6_wily1.h"
#include "mm6_wily5.h"   /* [S5] */
#include "mm6_hub.h"   /* [HUB] */
#include "mm6_wily5h.h"   /* [H5] */
#include "cyc_mod.h"
#include "cyc_core.h"
#include "mod_savestate.h"
#include "mod_function_hooks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MM2_PRG_SIZE 0x40000u
#define MM2_PRG_FNV  0xd2973a69u   /* FNV-1a of Mega Man 2 (USA) PRG */
#define MM3_PRG_SIZE 0x40000u
#define MM3_CHR_SIZE 0x20000u
#define MM3_PRG_FNV  0xc9d94592u   /* Mega Man 3 (USA) PRG */
#define MM3_CHR_FNV  0x2d6ea466u   /* and CHR */

static uint8_t *s_mm2;            /* 256 KB PRG, or NULL */
static uint8_t *s_mm3;            /* 256 KB PRG + 128 KB CHR, or NULL */
static int s_expanded;
static int s_stage = -1;          /* --mm2-stage: crossover stage in MM6's stage 0 slot */
static int s_installed = -1;
static int s_current = -1;        /* crossover stage in MM6's stage 0 slot now, -1 = stock Blizzard Man */
static uint8_t s_ready[MM6X_STAGES]; /* stage converted and installed */
static char s_report[8192];
/* Switchable cells of all stages (built at install; the state is MM6's $0340). */
typedef struct { uint8_t page, x16, y16, id, group, alt_type; } SwCell;
#define MAX_SW 400
#define SW_CRASH 0x10                 /* groups $10 + i: MM2 Crash Bomber wall i (placement order) */
static SwCell s_sw[MM6X_STAGES][MAX_SW];
static int s_nsw[MM6X_STAGES];
static uint8_t s_tsa_copy[MM6X_STAGES][0x2000];   /* each stage's TSA bank as installed (for redraws) */

/* Crossover stages: 0-7 Mega Man 2, 8-15 Mega Man 3, 16-23 Mega Man 4, 24-31 Mega Man 5,
 * 32-37 Mega Man 1 (in each game's stage order), 38-43 Mega Man 2's Wily 1-6. */
static const char *const k_names[MM6X_STAGES] = {"heat","air","wood","bubble","quick","flash","metal","crash",
                                                 "needle","magnet","gemini","hard","top","snake","spark","shadow",
                                                 "bright","toad","drill","pharaoh","ring","dust","dive","skull",
                                                 "gravity","wave","stone","gyro","star","charge","napalm","crystal",
                                                 "cut","ice","bomb","fire","elec","guts",
                                                 "wily1","wily2","wily3","wily4","wily5","wily6",
                                                 "docneedle","docgemini","docspark","docshadow","break3",
                                                 "wily3-1","wily3-2","wily3-3","wily3-4","wily3-5","wily3-6",
                                                 "cossack1","cossack2","cossack3","cossack4","wily4-1","wily4-2","wily4-3","wily4-4",   /* [S4] */
                                                 "wily1-1","wily1-2","wily1-3","wily1-4",   /* [S1] MM1's Wily 1-4 */
                                                 "hub",   /* [HUB] the boss rematch room */
                                                 "darkman1","darkman2","darkman3","darkman4","wily5-1","wily5-2","wily5-3","wily5-4"};   /* [S5] MM5's castle */
/* the ROM stage k is converted from */
static int have_game(int k)
{
    switch (mm6x_game_of(k)) {
    case 2: return s_mm2 != NULL;
    case 3: return s_mm3 != NULL;
    case 4: return mm6_crossover_has_mm4();
    case 5: return mm6_crossover_has_mm5();
    case 6: return mm6_hub_pages() > 0;                   /* [HUB] built from MM6's own data */
    default: return mm6_crossover_has_mm1();
    }
}
/* Stages whose object list, scroll configs and BG CHR are read through the windows
 * (set_list_window): all but MM2's Robot Masters (MM2 Wily included); and those with
 * their own copy of the scroll config pointers and tail (MM4, MM5, MM1, MM2 Wily). */
static int windowed(int k) { return k >= 8; }
static int mm23(int k) { return mm6x_game_of(k) == 2 || mm6x_game_of(k) == 3; }
static int own_cfg(int k) { return k >= 16; }

static uint32_t fnv(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}

int mm6_crossover_set_mm2_rom(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t head[16];
    uint8_t *prg = malloc(MM2_PRG_SIZE);
    int ok = prg && fread(head, 1, 16, f) == 16 && !memcmp(head, "NES\x1a", 4) &&
             head[4] == 16 && !(head[6] & 4) && fread(prg, 1, MM2_PRG_SIZE, f) == MM2_PRG_SIZE &&
             fnv(prg, MM2_PRG_SIZE) == MM2_PRG_FNV;
    fclose(f);
    if (!ok) { free(prg); fprintf(stderr, "[crossover] %s is not Mega Man 2 (USA)\n", path); return 0; }
    free(s_mm2); s_mm2 = prg;
    return 1;
}

int mm6_crossover_has_mm2(void) { return s_mm2 != NULL; }
const uint8_t *mm6_crossover_mm2(void) { return s_mm2; }

int mm6_crossover_set_mm3_rom(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t head[16];
    uint8_t *rom = malloc(MM3_PRG_SIZE + MM3_CHR_SIZE);
    int ok = rom && fread(head, 1, 16, f) == 16 && !memcmp(head, "NES\x1a", 4) && head[4] == 16 && head[5] == 16 &&
             !(head[6] & 4) && fread(rom, 1, MM3_PRG_SIZE + MM3_CHR_SIZE, f) == MM3_PRG_SIZE + MM3_CHR_SIZE &&
             fnv(rom, MM3_PRG_SIZE) == MM3_PRG_FNV && fnv(rom + MM3_PRG_SIZE, MM3_CHR_SIZE) == MM3_CHR_FNV;
    fclose(f);
    if (!ok) { free(rom); fprintf(stderr, "[crossover] %s is not Mega Man 3 (USA)\n", path); return 0; }
    free(s_mm3); s_mm3 = rom;
    return 1;
}
int mm6_crossover_has_mm3(void) { return s_mm3 != NULL; }
const uint8_t *mm6_crossover_mm3(void) { return s_mm3; }

static unsigned s_ckpt_frame, s_ckpt_page = 0x100;
static char s_dump[512];
int mm6_crossover_set_dump(const char *path) { snprintf(s_dump, sizeof s_dump, "%s", path); return path[0] != 0; }
int mm6_crossover_set_checkpoint(const char *value)
{
    unsigned frame, page; int n = 0;
    if (sscanf(value, "%u:%u%n", &frame, &page, &n) != 2 || value[n] || page > 31) return 0;
    s_ckpt_frame = frame; s_ckpt_page = page;
    return 1;
}
/* QA: set MM6's checkpoint page ($0684; restart at 3E:CE04 reloads the stage
 * from it) so the next respawn starts on any converted page. */
static void mm4_beam(int k);
int en5_flipped(void);
static int s_pages[MM6X_STAGES];
void mm6_crossover_frame(uint32_t frame)
{
    /* QA: MM6_POS_LOG=1 prints the player each frame on a crossover stage (frame, x page:x,
     * y page:y, hp, $94 pose, MM5 gravity flip, the stage's page count) for building routes */
    static int pos_log = -1;
    if (pos_log < 0) { const char *e = getenv("MM6_POS_LOG"); pos_log = e && *e == '1'; }
    if (pos_log && s_current >= 0)
        fprintf(stderr, "[pos] %u %02X:%02X %02X:%02X hp %02X pose %02X flip %d pages %d\n", frame, cyc_mod_peek(0x046F),
                cyc_mod_peek(0x0486), cyc_mod_peek(0x04B4), cyc_mod_peek(0x04CB), cyc_mod_peek(0x03E5),
                cyc_mod_peek(0x94), en5_flipped(), s_pages[s_current]);
    switch (s_current < 0 ? 0 : mm6x_game_of(s_current)) {
    case 1:
        mm6x1_frame(s_current); mm4_beam(s_current);
        if (mm6x_is_wily1(s_current)) mm6_boss1w_frame(s_current);      /* [B1a] MM1 castle bosses (flash, BG art, lock) */
        break;
    case 5:
        if (mm6x_is_mm5x(s_current)) mm6_boss5w_frame(s_current);       /* [D5a] MM5 castle bosses (lock, layers, palettes) */
        mm6x5_frame(s_current); mm4_beam(s_current); break;
    case 4:
        if (mm6x_is_mm4x(s_current)) mm6_boss4w_frame(s_current);       /* [K4a] MM4 endgame bosses (lock, layers, palettes) */
        mm6x4_frame(s_current); mm4_beam(s_current); break;
    case 3:
        mm4_beam(s_current);
        if (mm6x_is_mm3x(s_current)) mm6_boss3w_frame(s_current);       /* [W3a] MM3 endgame bosses (RNG, lock, BG art) */
        if (mm6x_is_doc3(s_current)) mm6_boss3d_frame(s_current);        /* [D3] Doc Robots (exits, stars, wind) */
        if (mm6x_is_wily3(s_current)) mm6x4_layer_frame(s_current);      /* [W3a] the split layer the castle bosses ask for */
        break;
    case 2:
        if (mm6x_is_wily2(s_current)) {
            mm4_beam(s_current);                        /* Wily: restarts on other pages */
            mm6_boss2w_frame(s_current);                /* [B] fortress bosses' BG art */
            mm6x4_layer_frame(s_current);               /* [B] the split layer they ask for */
        }
        break;
    }
    mm6_wily2_frame();                                  /* Wily 5's capsules */
    mm6_wily3_frame();                                  /* [S3] MM3 endgame: checkpoints, clears */
    mm6_wily4_frame();                                  /* [S4] MM4 endgame: clears, QA */
    mm6_wily1_frame(frame);                             /* [S1] MM1 endgame: clears, warps, QA */
    mm6_wily5_frame();                                  /* [S5] MM5 endgame: clears, W3's first pad, QA */
    mm6_hub_frame();                                    /* [HUB] the rematch room's capsules */
    mm6_scene3_frame(frame);                            /* [C3] MM3 scenes' uploads, QA */
    mm6_scene4_frame(frame);                            /* [C4] MM4 scenes' uploads, QA */
    mm6_scene5_frame(frame);                            /* [C5] MM5 scenes' uploads, QA */
    mm6_scene1_frame(frame);                            /* [C1] MM1 scenes' uploads, QA */
    if (s_ckpt_page <= 31 && frame == s_ckpt_frame && s_current >= 0 && (int)s_ckpt_page >= s_pages[s_current]) {
        /* past the stage's last page: MM6 would beam him into nothing and hang on READY */
        fprintf(stderr, "--mm2-checkpoint: page %u is past this stage's last page %d; ignored\n",
                s_ckpt_page, s_pages[s_current] - 1);
        s_ckpt_page = 32;
    }
    if (s_ckpt_page <= 31 && frame == s_ckpt_frame) {
        cyc_mod_poke(0x0684, (uint8_t)s_ckpt_page);
        cyc_mod_poke(0x0685, 0);
        cyc_mod_poke(0x0686, 0);
        cyc_mod_poke(0x00A9, 9);         /* lives */
    }
}

int mm6_crossover_set_stage(const char *name)
{
    for (int i = 0; i < MM6X_STAGES; ++i) if (!strcmp(name, k_names[i])) { s_stage = i; return 1; }
    return 0;
}

/* ---- MM2 ROM access (16 KB banks; $0F fixed at $C000) ------------------- */
static const uint8_t *mm2_at(unsigned bank, unsigned addr)
{
    return s_mm2 + bank * 0x4000u + (addr - (bank == 0x0F ? 0xC000u : 0x8000u));
}

/* ---- MM6 physical PRG addressing: 8 KB banks, window base $8000/$A000 --- */
static uint8_t *mm6_at(uint8_t *prg, unsigned bank8, unsigned addr)
{
    return prg + bank8 * 0x2000u + (addr & 0x1FFFu);
}

/* MM2 collision class (quadrant bits 7-6) -> MM6 TSA collision nibble,
 * via MM2's stage_collision_table (bank0F:1916, DATA_REFERENCE section 6).
 * MM6 types (LSM constants/tsa.asm): 0 air, 1 wall, 3 ladder top, 4 ladder,
 * 5 ice, 8 water, F spikes.
 * Conveyors: MM6's tile reader (3E:DAEA) remaps each type through the row
 * $DAFF[stage] of 3E:DB0F; row 2 turns 9 into $17 and D into $19, whose
 * landing handlers (38:8A50 / 8A5D) add -0.5 / +0.5 px/f to the player's x
 * movement ($069A/$069B), are solid from every side and stand like a wall.
 * Metal Man's stage selects row 2 and MM2's 1.00 px/f (slot bytes below);
 * its belts are T_CONV_L / T_CONV_R. */
enum { T_AIR = 0, T_WALL = 1, T_LTOP = 3, T_LADDER = 4, T_ICE = 5, T_WATER = 8, T_CONV_L = 9, T_CONV_R = 13, T_SPIKE = 15 };
#define METAL 6                       /* crossover stage with conveyors */
/* by MM2's full stage number (current_stage: 8-13 = Wily 1-6, whose rows differ from the
 * Robot Master stage sharing their data bank) */
static const uint8_t k_class23[14][2] = {
    {T_LADDER, T_SPIKE}, {T_LADDER, T_SPIKE}, {T_LADDER, T_AIR}, {T_WATER, T_SPIKE},
    {T_AIR, T_SPIKE}, {T_LADDER, T_ICE}, {T_WALL, T_WALL}, {T_LADDER, T_SPIKE},
    {T_LADDER, T_AIR}, {T_LADDER, T_SPIKE}, {T_WATER, T_SPIKE}, {T_LADDER, T_SPIKE},
    {T_AIR, T_AIR}, {T_AIR, T_AIR},
};

typedef struct { int first, last; uint8_t exit; } Room;   /* exit: $20 right, $40 down, $80 up, 0 boss */

/* MM2 crossover stage k (0-7, or Wily 38-43): its data bank (MM2 stage & 7) and the MM2 screen
 * of MM6 page 0. A Robot Master stage starts at room 0 / screen 0; a Wily stage where MM2
 * starts it, at checkpoint slot 3 (game_init_checkpoint; checkpoint_respawn): room
 * chk_cur_screen[3] ($BB30 + 3), screen chk_screen[3] ($BB06 + 3). MM6 page = MM2 screen - first. */
static unsigned mm2_bank(int k) { return (unsigned)mm6x_mm2_stage(k) & 7u; }
static int mm2_screen(int k, int page) { return mm6x_mm2_screen(s_mm2, k, page); }   /* [H] Wily 5's extra pages */
static int mm2_rooms(int k, Room *rooms, int cap)
{
    const uint8_t *flags = mm2_at(mm2_bank(k), 0xB400);
    int screen = 0, n = 0, r0 = mm6x_is_wily2(k) ? mm2_at(mm2_bank(k), 0xBB30)[3] : 0;
    for (int r = r0; r < 44 && n < cap; ++r) {
        uint8_t f = flags[r];
        rooms[n].first = screen; rooms[n].last = screen + (f & 0x1F); rooms[n].exit = f & 0xE0;
        screen = rooms[n].last + 1;
        if (!rooms[n++].exit) {
            /* [H] Wily 5: its hub, then the Wily Machine pages (mm6x_mm2_screen), one locked room each */
            for (; k == MM6X_WILY5 && screen < MM6X_WILY5_PAGES && n < cap; ++screen, ++n) {
                rooms[n].first = rooms[n].last = screen; rooms[n].exit = 0;
            }
            return screen <= 32 ? n : 0;
        }
    }
    return 0;
}

/* MM2 metatile class (quadrant bits 7-6) of world cell (page, x16, y16). */
static int mm2_cell_class(int k, int page, int x16, int y16)
{
    unsigned b = mm2_bank(k);
    uint8_t mt = mm2_at(b, 0x8500 + (unsigned)mm2_screen(k, page) * 0x40)[(x16 >> 1) * 8 + (y16 >> 1)];
    uint8_t q = mm2_at(b, 0x8000 + mt * 4)[(x16 & 1) * 2 + (y16 & 1)];   /* TL, BL, TR, BR */
    return q >> 6;
}
/* Air Man's clouds (mod feature; MM2 draws the player in front of them): the
 * player's sprites go behind the BG where they overlap a cloud cell, so the
 * clouds' opaque pixels cover him (and Rush, MM3's Coil / Jet / Marine) and the sky (colour 0) does not. A cloud
 * cell is a quadrant of collision class 0 whose tile group is one of the
 * stage's cloud groups (bank 1: $01 fill, $25-$27 / $2D-$2F / $35-$36 edges).
 * A sprite that also overlaps a non-air cell (a ladder, a platform) stays in
 * front. Called when the object pass ends (mm6_crossover4.c on_split). */
static int air_cloud_at(int k, int pages, int wx, int wy)   /* 1 cloud, 0 air, -1 not air */
{
    if (wx < 0 || wy < 0 || wy >= 240 || (wx >> 8) >= pages) return 0;
    int page = wx >> 8, x16 = (wx & 255) >> 4, y16 = wy >> 4;
    unsigned b = mm2_bank(k);
    uint8_t mt = mm2_at(b, 0x8500 + (unsigned)mm2_screen(k, page) * 0x40)[(x16 >> 1) * 8 + (y16 >> 1)];
    uint8_t q = mm2_at(b, 0x8000 + mt * 4)[(x16 & 1) * 2 + (y16 & 1)];
    if (q >> 6) return -1;
    switch (q & 0x3F) {
    case 0x01: case 0x25: case 0x26: case 0x27: case 0x2D: case 0x2E: case 0x2F: case 0x35: case 0x36: return 1;
    default: return 0;
    }
}
void mm6x2_air_sprites(void)
{
    int k = s_current;
    if (!s_mm2 || mm6x_mm2_stage(k) != 1 || cyc_mod_isolated() || cyc_mod_peek(0x51) != 0) return;
    int pages = s_pages[k];
    int cam = cyc_mod_peek(0x57) << 8 | cyc_mod_peek(0x56);
    /* boxes (screen x, y: left, right, top, bottom) of the sprites to hide: the player's, Rush's */
    int box[1 + 14][4], nb = 0;
    if (cyc_mod_peek(0x03A0)) {
        int cx = (cyc_mod_peek(0x046F) << 8 | cyc_mod_peek(0x0486)) - cam, cy = cyc_mod_peek(0x04CB);
        box[nb][0] = cx - 16; box[nb][1] = cx + 16; box[nb][2] = cy - 20; box[nb][3] = cy + 20; ++nb;
    }
    for (int s = 8; s <= 0x15; ++s)
        if (cyc_mod_peek(0x03A0 + s) && mm6_weapons_is_rush(s)) {
            int rx = (cyc_mod_peek(0x046F + s) << 8 | cyc_mod_peek(0x0486 + s)) - cam, ry = cyc_mod_peek(0x04CB + s);
            box[nb][0] = rx - 20; box[nb][1] = rx + 20; box[nb][2] = ry - 24; box[nb][3] = ry + 16; ++nb;
        }
    if (!nb) return;
    for (int i = cyc_mod_peek(0x06F1) & 0xFC; i < 256; i += 4) {
        int y = cyc_mod_peek(0x0200 + i) + 1, x = cyc_mod_peek(0x0203 + i), in = 0;
        if (y >= 240) continue;
        for (int b = 0; b < nb && !in; ++b)
            in = x + 4 >= box[b][0] && x + 4 <= box[b][1] && y + 4 >= box[b][2] && y + 4 <= box[b][3];
        if (!in) continue;
        int cloud = 0, solid = 0;
        for (int dy = 0; dy <= 7; dy += 7)
            for (int dx = 0; dx <= 7; dx += 7) {
                int c = air_cloud_at(k, pages, cam + x + dx, y + dy);
                if (c > 0) cloud = 1; else if (c < 0) solid = 1;
            }
        if (cloud && !solid) cyc_mod_poke(0x0202 + i, (uint8_t)(cyc_mod_peek(0x0202 + i) | 0x20));
    }
}

/* 16x16 collision of MM2 world cell (page, x16, y16); -1 outside the page. */
static int mm2_cell_type(int k, int page, int x16, int y16)
{
    if (x16 < 0 || x16 > 15 || y16 < 0 || y16 > 15) return -1;
    unsigned cls = (unsigned)mm2_cell_class(k, page, x16, y16);
    return cls < 2 ? (int)cls : k_class23[mm6x_mm2_stage(k)][cls - 2];
}

/* ---- MM3 stage data (one 8 KB bank per stage at $A000; DATA_REFERENCE 5) --
 * Functions below take the crossover stage k (8-15 Robot Masters, 44-54 the endgame: mm6x_mm3_stage).
 * [S3] The per-stage tables ($AA00 layouts, $AA40 rooms, $AA60 room pointers, $AA80 CHR, $AA82 room data,
 * checkpoints, spawns) are in bank = MM3 stage; the geometry ($AF00 grids, $B700 metatiles, $BB00 tile
 * planes, $BF00 collision) in ensure_stage_bank_table[stage] (fixed $C8B9: Wily 3 / Wily 5 -> bank $0D;
 * MM3_ENDGAME_STAGES.md 0). Break Man is Hard Man's bank from room 13 (screen 24, wily_gate_init 18:2402):
 * MM6 page p = MM3 screen p + mm3_scr0(k). */
static const uint8_t *mm3_at(unsigned bank8, unsigned addr) { return s_mm3 + bank8 * 0x2000u + (addr & 0x1FFFu); }
static unsigned mm3_tb(int k) { return (unsigned)mm6x_mm3_stage(k); }
static unsigned mm3_gb(int k) { return s_mm3[0x3C8B9u + mm3_tb(k)]; }      /* ensure_stage_bank_table */
static int mm3_r0(int k) { return mm6x_is_break3(k) ? 13 : 0; }          /* first room */
static int mm3_scr0(int k)
{
    int scr = 0;
    for (int r = 0; r < mm3_r0(k); ++r) scr += (mm3_at(mm3_tb(k), 0xAA40)[r] & 0x1F) + 1;
    return scr;
}
/* MM3 collision ($BF00 upper nibble) -> MM6: air, solid, ladder, damage (spikes), ladder top,
 * spikes, behind-BG (air), breakable (solid until the Gemini blocks exist), water. */
static const uint8_t k_mm3_type[16] = {T_AIR, T_WALL, T_LADDER, T_SPIKE, T_LTOP, T_SPIKE, T_AIR, T_WALL, T_WATER,
                                       T_WALL, T_WALL, T_WALL, T_WALL, T_WALL, T_WALL, T_WALL};
/* Room config $AA40: bits 7-6 how the room is entered (up / down), bit 5
 * horizontal scrolling, bits 4-0 screens - 1; screens run in room order. A
 * room's exit is how the next room is entered (MM2's room flag encoding). */
/* [S3] Fortress configs end in $FF (the Doc stages at the first $00 after the boss room); only the
 * Robot Master stages have rooms after the boss room to trim (a real one-screen vertical room is the
 * boss room of Wily 1 / 5, Wily 4's rooms, Break Man's arena). Break Man: room 13 alone. */
static int mm3_rooms(int k, Room *rooms, int cap)
{
    const uint8_t *cfg = mm3_at(mm3_tb(k), 0xAA40);
    int screen = 0, n = 0, r0 = mm3_r0(k), one = mm6x_is_break3(k);
    for (int r = r0; r < 32 && n < cap; ++r) {
        if ((r > r0 && !cfg[r]) || cfg[r] == 0xFF) break;
        rooms[n].first = screen; rooms[n].last = screen + (cfg[r] & 0x1F);
        screen = rooms[n].last + 1;
        uint8_t next = r + 1 < 32 && !one ? cfg[r + 1] : 0;
        rooms[n++].exit = !next || next == 0xFF ? 0 : (next & 0xC0) ? (next & 0xC0) : 0x20;
        if (one) break;
    }
    /* Rooms after the boss room are not on the way (Hard Man's has an
     * unreachable screen above it): the stage ends with two rooms entered
     * from the left (corridor, boss room). */
    if (k >= 8 && k < 16) while (n > 3 && (cfg[n - 1] & 0xC0)) --n;
    if (n) rooms[n - 1].exit = 0;
    return n && rooms[n - 1].last < 32 ? n : 0;
}
int mm6x_mm3_rooms_for(int k, int *first, int *last, int cap)   /* [S3] mm6_wily3.c / QA: MM6 pages of each room */
{
    Room r[48];
    int n = s_mm3 && mm6x_mm3_stage(k) >= 0 ? mm3_rooms(k, r, 48) : 0;
    for (int i = 0; i < n && i < cap; ++i) { first[i] = r[i].first; last[i] = r[i].last; }
    return n;
}
static int mm3_sub(int k, int page, int x16, int y16)
{
    unsigned g = mm3_gb(k);
    uint8_t layout = mm3_at(mm3_tb(k), 0xAA00)[page + mm3_scr0(k)];
    uint8_t mt = mm3_at(g, 0xAF00u + layout * 64u)[(y16 >> 1) * 8 + (x16 >> 1)];
    return mm3_at(g, 0xB700u + mt * 4u)[(y16 & 1) * 2 + (x16 & 1)];
}
static int mm3_nib(int k, int page, int x16, int y16) { return mm3_at(mm3_gb(k), 0xBF00)[mm3_sub(k, page, x16, y16)] >> 4; }
static int mm3_cell_type(int k, int page, int x16, int y16)
{
    if (x16 < 0 || x16 > 15 || y16 < 0 || y16 > 15) return -1;
    return k_mm3_type[mm3_nib(k, page, x16, y16)];
}
/* [S3] the MM3 room (index into $AA40 / $AA60) of MM6 page `page` of crossover stage k, -1 if none */
int mm6x_mm3_room_of(int k, int page)
{
    if (!s_mm3 || mm6x_mm3_stage(k) < 0 || page < 0) return -1;
    const uint8_t *cfg = mm3_at(mm3_tb(k), 0xAA40);
    int scr = page + mm3_scr0(k), at = 0;
    for (int r = 0; r < 32 && cfg[r] != 0xFF; ++r) {
        at += (cfg[r] & 0x1F) + 1;
        if (scr < at) return r;
    }
    return -1;
}
/* [S3] the BG palette (16 colours) of MM6 page `page`: the room's ($AA82 + 20 * its data index); Break Man's
 * arena wily_gate_init's ($9E2A of bank $18) */
const uint8_t *mm6x_mm3_bg_palette(int k, int page)
{
    if (mm6x_is_break3(k) && s_mm3) return s_mm3 + 0x18u * 0x2000u + (0x9E2Au - 0x8000u);
    int r = mm6x_mm3_room_of(k, page);
    if (r < 0) r = 0;
    const uint8_t *b = mm3_at(mm3_tb(k), 0xA000);
    return b + 0x0A82 + 20u * b[0x0A60 + 2 * r + 1];
}
/* ---- MM4 stage data (mm6_crossover4.c: pages, metatiles) ------------------
 * collision nibble -> MM6: air, solid, ladder, spikes, ladder top, boss shutter
 * (air: MM6's door), water, stage 2's hidden blocks (air until a $5B
 * switch: switch cells), Toad's currents $80/$A0 (air), breakable (Dust: switch cells, solid),
 * $B0 wind (air), $C0 Toad's downdraft (air) / Pharaoh's quicksand (MM6 has no
 * sinking floor: solid). */
static const uint8_t k_mm4_type[16] = {T_AIR, T_WALL, T_LADDER, T_SPIKE, T_LTOP, T_AIR, T_WATER, T_AIR,
                                       T_AIR, T_WALL, T_AIR, T_AIR, T_WALL, T_WALL, T_WALL, T_WALL};
static int mm4_cell_type(int s, int page, int x16, int y16)
{
    int nib = mm6x4_cell(s, page, x16, y16, NULL, NULL);
    if (nib < 0) return -1;
    if (s == 8 && (nib == 0x0B || nib == 0x0C)) return nib == 0x0B ? T_WALL : T_AIR;   /* [H4] Cossack 1: MM4's solid bit 4 ($10):
                                                       * the snow mounds ($B0) are solid, the deep snow ($C0) is not (he stands in it) */
    return nib == 0x0C && s == 1 ? T_AIR : k_mm4_type[nib];
}
/* ---- MM5 stage data (mm6_crossover5.c) ------------------------------------
 * collision nibble (lsmmega constants/tsa.asm) -> MM6: air, solid, ladder,
 * special (3: a few solid-looking cells by Stone's / Gyro's warps; solid),
 * ladder top, glide right (belt right, MM6's 0.5 px/f), foreground (air; the
 * player is drawn behind it: mm6x5_sprites), glide left, water, unused (solid),
 * spikes. Star Man's stage (s 4) is all water (MM5 1B:$96E5: the player's
 * gravity runs 1 frame in 3 in art bank 4): its air is MM6 water. */
static const uint8_t k_mm5_type[16] = {T_AIR, T_WALL, T_LADDER, T_WALL, T_LTOP, T_CONV_R, T_AIR, T_CONV_L, T_WATER,
                                       T_WALL, T_WALL, T_WALL, T_WALL, T_WALL, T_WALL, T_SPIKE};
static int mm5_cell_type(int s, int page, int x16, int y16)
{
    int nib = mm6x5_cell(s, page, x16, y16, NULL, NULL);
    if (nib < 0) return -1;
    if (s == 0x0D && nib == 8 && y16 < 14 && mm6x5_cell(s, page, x16, y16 + 1, NULL, NULL) == 4) return T_AIR;   /* [G2] Wily 2: water over a ladder top is air (MM6 gets off a ladder only into air; screen 12) */
    return s == 4 && (nib == 0 || nib == 6) ? T_WATER : k_mm5_type[nib];
}
/* ---- MM1 stage data (mm6_crossover1.c) --------------------------------------
 * engine class (after the stage remap, fixed $CD46) -> MM6: air, solid, ladder,
 * spikes, solid (snow tops), Ice Man's class 5 (passable), Fire's class 6 (no
 * handler: air). Ice: in Ice Man's stage the class-4 snow tops are MM1's
 * slippery floor (speed falls 4/256 px/f after release), so they are MM6's ice.
 * Override records: solid and
 * Guts blocks are walls (a ladder cell stays a ladder: Elec's boss room floor
 * closes over the ladder MM1 climbs in by), appearing-block slots, door
 * triggers and doors are air (switch cells below). */
static const uint8_t k_mm1_type[7] = {T_AIR, T_WALL, T_LADDER, T_SPIKE, T_WALL, T_AIR, T_AIR};
static int mm1_cell_type(int s, int page, int x16, int y16)
{
    int cls = mm6x1_cell(s, page, x16, y16, NULL, NULL);
    if (cls < 0) return -1;
    int t = cls < 7 ? k_mm1_type[cls] : T_WALL;
    if (s == 1 && cls == 4) t = T_ICE;   /* Ice Man: MM1's class-4 snow tops are the slippery floor */
    int ov = mm6x1_override(s, page, x16, y16, NULL);
    if ((ov == 1 || ov == 2) && t != T_LADDER) t = T_WALL;
    return t;
}
/* Crossover stage k's collision (raw, before the ladder fixes). */
static int cell_type(int k, int page, int x16, int y16)
{
    switch (mm6x_game_of(k)) {
    case 6: { uint8_t t[4], p, a[4]; int ty; mm6_hub_cell(page, x16, y16, t, &p, &ty, a); return ty; }   /* [HUB] */
    case 2: return mm2_cell_type(k, page, x16, y16);
    case 3: return mm3_cell_type(k, page, x16, y16);
    case 4: return mm4_cell_type(mm6x_mm4_stage(k), page, x16, y16);   /* [S4] 0-15 */
    case 5: return mm5_cell_type(mm6x_mm5_stage(k), page, x16, y16);   /* [S5] 0-15 */
    default: return mm1_cell_type(mm6x_mm1_stage(k), page, x16, y16);   /* [S1] 0-9 */
    }
}

#define MAX_ENTRIES 128               /* MM6 keeps one "collected" bit per index in $0650-$065F */
static int s_pages[MM6X_STAGES];
static int8_t s_corr[MM6X_STAGES];    /* [HUB] the page before the boss room (door B's corridor), -1 none */

/* MM2 collision at world pixel (x, y) of stage k, for the MM2 enemy AIs:
 * 0 air, 1 solid, 4 ladder, 5 ice, 8 water, 15 spikes. */
static int sw_find(int k, int page, int x16, int y16)
{
    for (int i = 0; i < s_nsw[k]; ++i)
        if (s_sw[k][i].page == page && s_sw[k][i].x16 == x16 && s_sw[k][i].y16 == y16) return i;
    return -1;
}
/* MM6's bit order (3E:DB94 / 3E:DAC2, mask table 3E:DFB1 = 01 02 .. 80): bit (id & 7) */
static int sw_on(uint8_t id) { return (cyc_mod_peek((uint16_t)(0x0340 + (id >> 3))) >> (id & 7)) & 1; }
int mm6_crossover_mm2_tile(int stage, int x, int y)
{
    if (stage >= 0 && stage == mm6_wily2_guest()) stage = MM6X_WILY5;   /* [H2] the refight arena's boss: its terrain */
    else if (stage >= 0 && stage == mm6_wily3h_guest()) stage = MM6X_WILY3_FIRST + 3;   /* [H3] MM3 Wily 4's arenas */
    else if (stage >= 0 && stage == mm6_wily4h_guest()) stage = MM6X_WILY4_FIRST + 2;   /* [H4] MM4 Wily 3's arenas */
    if (stage < 0 || stage >= MM6X_STAGES || !have_game(stage) || x < 0 || y < 0 || y >= 240 || (x >> 8) >= s_pages[stage]) return 0;
    if (s_nsw[stage]) {
        int i = sw_find(stage, x >> 8, (x & 255) >> 4, y >> 4);
        if (i >= 0 && sw_on(s_sw[stage][i].id)) return s_sw[stage][i].alt_type;
        if (i >= 0 && s_sw[stage][i].group >= SW_CRASH) return T_WALL;   /* a standing Crash Bomber wall */
    }
    int t = cell_type(stage, x >> 8, (x & 255) >> 4, y >> 4);
    if (t == T_AIR && mm6_wily2_water(stage, x)) t = T_WATER;            /* [H2] Bubble Man's refight */
    return t < 0 ? 0 : t;
}

/* ---- switchable cells at run time ---------------------------------------- */
int mm6_crossover_switch_at(int k, int x, int y, int group)
{
    if (k < 0 || k >= MM6X_STAGES || !s_nsw[k] || x < 0 || y < 0 || y >= 240) return -1;
    int i = sw_find(k, x >> 8, (x & 255) >> 4, y >> 4);
    return i >= 0 && (!group || s_sw[k][i].group == group) && !sw_on(s_sw[k][i].id) ? i : -1;
}
/* [E3] The cell of the group at world px (x, y), switched or not, or -1;
 * *on = its state (1 = switched) */
int mm6_crossover_cell_at(int k, int x, int y, int group, int *on)
{
    if (k < 0 || k >= MM6X_STAGES || !s_nsw[k] || x < 0 || y < 0 || y >= 240) return -1;
    int i = sw_find(k, x >> 8, (x & 255) >> 4, y >> 4);
    if (i < 0 || (group && s_sw[k][i].group != group)) return -1;
    if (on) *on = sw_on(s_sw[k][i].id);
    return i;
}
/* Set the cell's $0340 bit (as MM6's 3E:DB9x) and blank it in whichever
 * nametable shows it now (MM6 redraws it from the alternate entries later). */
void mm6_crossover_switch(int k, int i)
{
    if (k < 0 || k >= MM6X_STAGES || i < 0 || i >= s_nsw[k] || cyc_mod_isolated()) return;
    const SwCell *c = &s_sw[k][i];
    uint16_t a = (uint16_t)(0x0340 + (c->id >> 3));
    cyc_mod_poke(a, (uint8_t)(cyc_mod_peek(a) | 1 << (c->id & 7)));
    /* the cell's tiles in the TSA bank (alias, mapped while the stage runs) */
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800) return;
    uint8_t tl[4], alt[4];                    /* drawn and alternate tiles: TL, TR, BL, BR */
    for (int t = 0; t < 4; ++t) { tl[t] = s_tsa_copy[k][0x100 * t + c->id]; alt[t] = s_tsa_copy[k][0x1B00 + 0x100 * t + c->id]; }
    if (!memcmp(tl, alt, 4)) return;          /* same picture (Crash Bomber walls: the sprite was the wall) */
    for (int j = 0; j < s_nsw[k]; ++j) {      /* every cell with this id (MM4 cells share ids) */
        const SwCell *d = &s_sw[k][j];
        if (d->id != c->id || (j != i && mm23(k))) continue;   /* MM2 / MM3: one cell per id */
        size_t off = (size_t)(d->y16 * 2) * 32 + (size_t)d->x16 * 2;
        int dp = d->page - cyc_mod_peek(0x57);      /* [E3] Ring: ids shared across pages, */
        if (c->group == 5 && (dp < 0 || dp > 1)) continue;   /* only the cell's page's nametable */
        for (size_t nt = 0; nt < 0x800; nt += 0x400)
            if (c->group != 5 || nt == (size_t)((cyc_mod_peek(0xFA) + dp) & 1) * 0x400u)
            if (ci[nt + off] == tl[0] && ci[nt + off + 1] == tl[1] && ci[nt + off + 32] == tl[2] && ci[nt + off + 33] == tl[3]) {
                cyc_mod_ciram_upload(nt + off, alt, 2);
                cyc_mod_ciram_upload(nt + off + 32, alt + 2, 2);
            }
    }
}
/* [E3] The inverse (Ring's bridges, MM4 clears the $0680 bit): clear the cell's $0340
 * bit and draw its picture back where the nametable showing the cell's page (the
 * camera page $57 in nametable $FA & 1, the next page in the other, as en_put_cell)
 * shows the alternate (blank); every cell sharing the id. */
void mm6_crossover_unswitch(int k, int i)
{
    if (k < 0 || k >= MM6X_STAGES || i < 0 || i >= s_nsw[k] || cyc_mod_isolated()) return;
    const SwCell *c = &s_sw[k][i];
    uint16_t a = (uint16_t)(0x0340 + (c->id >> 3));
    if (!(cyc_mod_peek(a) >> (c->id & 7) & 1)) return;
    cyc_mod_poke(a, (uint8_t)(cyc_mod_peek(a) & ~(1 << (c->id & 7))));
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800) return;
    uint8_t tl[4], alt[4];
    for (int t = 0; t < 4; ++t) { tl[t] = s_tsa_copy[k][0x100 * t + c->id]; alt[t] = s_tsa_copy[k][0x1B00 + 0x100 * t + c->id]; }
    if (!memcmp(tl, alt, 4)) return;
    for (int j = 0; j < s_nsw[k]; ++j) {
        const SwCell *d = &s_sw[k][j];
        if (d->id != c->id || (j != i && mm23(k))) continue;
        int dp = d->page - cyc_mod_peek(0x57);
        if (dp < 0 || dp > 1) continue;
        size_t nt = (size_t)((cyc_mod_peek(0xFA) + dp) & 1) * 0x400u, off = (size_t)(d->y16 * 2) * 32 + (size_t)d->x16 * 2;
        if (ci[nt + off] == alt[0] && ci[nt + off + 1] == alt[1] && ci[nt + off + 32] == alt[2] && ci[nt + off + 33] == alt[3]) {
            cyc_mod_ciram_upload(nt + off, tl, 2);
            cyc_mod_ciram_upload(nt + off + 32, tl + 2, 2);
        }
    }
}
/* Crash Bomber walls of the current stage (MM2 $57 / $2D, solid_tile_entity):
 * a standing wall's cells are solid terrain (switch group SW_CRASH + i) */
int mm6_crossover_crash_blast(int x0, int y0, int x1, int y1)
{
    int k = mm6_crossover_current(), n = 0;
    for (int i = 0; k >= 0 && k < MM6X_STAGES && i < s_nsw[k]; ++i) {
        const SwCell *c = &s_sw[k][i];
        int cx = c->page * 256 + c->x16 * 16, cy = c->y16 * 16;
        if (c->group < SW_CRASH || sw_on(c->id) || x1 <= cx || x0 >= cx + 16 || y1 <= cy || y0 >= cy + 16) continue;
        mm6_crossover_switch_group(k, c->group);
        ++n;
    }
    return n;
}
int mm6_crossover_crash_wall_closed(int k, int x, int y0, int y1)
{
    for (int i = 0; k >= 0 && k < MM6X_STAGES && i < s_nsw[k]; ++i) {
        const SwCell *c = &s_sw[k][i];
        if (c->group >= SW_CRASH && c->page == (x >> 8) && c->x16 == ((x & 255) >> 4) &&
            c->y16 * 16 >= y0 && c->y16 * 16 < y1 && !sw_on(c->id)) return 1;
    }
    return 0;
}
int mm6x_group_on(int k, int group)
{
    for (int i = 0; k >= 0 && k < MM6X_STAGES && i < s_nsw[k]; ++i)
        if (s_sw[k][i].group == group && sw_on(s_sw[k][i].id)) return 1;
    return 0;
}
void mm6_crossover_unswitch_group(int k, int group)
{
    for (int i = 0; k >= 0 && k < MM6X_STAGES && i < s_nsw[k]; ++i)
        if (s_sw[k][i].group == group && sw_on(s_sw[k][i].id)) mm6_crossover_unswitch(k, i);
}
void mm6_crossover_switch_group(int k, int group)
{
    for (int i = 0; k >= 0 && k < MM6X_STAGES && i < s_nsw[k]; ++i)
        if (s_sw[k][i].group == group && !sw_on(s_sw[k][i].id)) mm6_crossover_switch(k, i);
}

/* A scroll config: flags (1 may scroll right, 2 left), door, exits (MM6 kind;
 * dest = explicit page byte or 0xFF). */
typedef struct { uint8_t flags, door, n, kind[6], dest[6]; } Cfg;
typedef struct {
    uint8_t tsa[0x900];               /* 4 quadrant pages, attribute page, 4 pages of 32x32 */
    uint8_t map[0x800];               /* 8 rows x 256 columns of 32x32 ids */
    uint8_t chr[0x1000];              /* 256 BG tiles */
    uint8_t palette[16];
    uint8_t list[4 * MAX_ENTRIES + 5]; /* MM6 object list: scroll objects, enemies, items */
    int list_len, objects, entries, pages, n16, n32;
    uint8_t cfg_at[64];               /* list position of scroll object i */
    /* door: 0 none, 1 door A / 2 door B (MM6's door frame routines 39:8480 /
     * 39:848E, 3E:D441), 3 boss room (stock config $0A: 3F:F946 runs the fight) */
    Cfg cfg[64];
    uint8_t door_closed[5], door_open[5];   /* 16x16 entries for the door table ($9B00..) */
    uint8_t obj_cfg[64];
    int door_top;                     /* Y of the boss doors' top cell */
    /* switchable cells (MM6's $0340 bit per 16x16 id: set = drawn and collided from
     * the alternate entries at $9B00-$9F00 + id of the TSA bank) */
    uint8_t alt[5][256], is_sw[256];
    int nsw, sw_low;                  /* switch ids are allocated down from $FE to sw_low */
} Stage;


/* MM3 cells that change at run time: 1 = Proto Man's wall / floor (all at once when
 * he leaves; MM3 proto_man_wall_override + bank09 metatile clears: 32x32 blocks by
 * screen layout index), 2 = a Gemini breakable block (collision $70, one at a time). */
static int mm3_switch_kind(int k, int page, int x16, int y16)
{
    int s = k >= 8 && k < 16 ? k - 8 : -1;                  /* [S3] the per-stage tables: Robot Master stages only */
    static const struct { uint8_t stage, page, n, blk[8]; } k_proto[3] = {
        {1, 5, 2, {0x31, 0x39}}, {3, 19, 8, {0x23, 0x24, 0x2B, 0x2C, 0x33, 0x34, 0x3B, 0x3C}}, {7, 5, 1, {0x31}}};
    for (int i = 0; i < 3; ++i)
        if (k_proto[i].stage == s && k_proto[i].page == page)
            for (int b = 0; b < k_proto[i].n; ++b)
                if ((k_proto[i].blk[b] & 7) == x16 / 2 && (k_proto[i].blk[b] >> 3) == y16 / 2) return 1;
    /* Big Snakey's head (group 3): cleared block by block when it dies */
    static const uint8_t k_snakey[8] = {0x05, 0x06, 0x07, 0x0D, 0x0E, 0x0F, 0x17, 0x1F};
    if (s == 5 && (page == 5 || page == 0x0E))
        for (int b = 0; b < 8; ++b)
            if ((k_snakey[b] & 7) == x16 / 2 && (k_snakey[b] >> 3) == y16 / 2) return 3;
    int gem = s == 2 || mm6x_mm3_stage(k) == 9;              /* [S3] Doc Gemini's blocks too (COL:393) */
    if (gem && x16 >= 0 && x16 < 16 && y16 >= 0 && y16 < 16 && mm3_nib(k, page, x16, y16) == 7) return 2;
    return 0;
}

/* MM2 Crash Bomber walls (Flash Man's stage): $57 is solid on the 16x32 cell
 * ((x & $F0), (y & $E0)), $2D on the 16x64 band (y & $C0) (MM2
 * entity_init_timer_short: x / y masks in its init velocity). The band's
 * non-solid cells become switch group SW_CRASH + i (i = the wall's index). */
static int mm2_switch_kind(int stage, int page, int x16, int y16)
{
    uint8_t sc, x, y, t;
    for (int i = 0, w = 0; mm6_enemies_placement(stage, i, &sc, &x, &y, &t); ++i) {
        if (t != 0x57 && t != 0x2D) continue;
        int top = y & (t == 0x2D ? 0xC0 : 0xE0), h = t == 0x2D ? 64 : 32;
        if (sc == page && (x >> 4) == x16 && y16 * 16 >= top && y16 * 16 < top + h &&
            mm2_cell_type(stage, page, x16, y16) == T_AIR) return SW_CRASH + w;
        ++w;
    }
    return 0;
}

/* MM4 cells that change at run time: 2 = Dust Man's breakable blocks ($90),
 * 4 = stage 2's hidden blocks ($70: air until the player touches a $5B on the
 * screen, MM4 $0670 / fixed $D60E, then solid, drawn in palette 1; MM4 calls
 * them water but nothing reads them as water). MM4 switches per screen; one
 * group here (per-screen groups need more 32x32 blocks than MM6's 256), so
 * the first switch shows them all (mm6x4_drill_blocks). */
static int mm4_metatile_id(int s, int page, int x16, int y16);
static int mm4_switch_kind(int s, int page, int x16, int y16)
{
    int nib = mm6x4_cell(s, page, x16, y16, NULL, NULL);
    if (s == 14) return nib == 0 && mm6_wily4h_bridge_cell(page, x16, y16) ? 6 : 0;   /* [H4] Wily 3's bridge (solid at mask $FF) */
    if (s == 5 && nib == 9) return 2;
    if (s == 2 && nib == 7) return 4;
    if (s == 4 && nib == 1) {                       /* [E3] Ring's bridge metatiles: group 5 */
        int mt = mm4_metatile_id(s, page, x16, y16);
        if (mt == 0x09 || mt == 0x8C) return 5;
    }
    return 0;
}
/* [E3] MM4 metatile id of an MM6 page's cell (bank stage | $20 at $A000: $B500 the
 * screen's layout, $A900 its 32x32 blocks, $A500 the block's 4 metatiles), -1 outside */
static int mm4_metatile_id(int s, int page, int x16, int y16)
{
    const M4Layout *L = mm6x4_layout(s);
    const uint8_t *p = mm6_crossover_mm4();
    if (!L || !p || page < 0 || page >= L->pages || x16 < 0 || x16 > 15 || y16 < 0 || y16 > 14) return -1;
    const uint8_t *b = p + (unsigned)(s | 0x20) * 0x2000u;
    uint8_t lay = b[0x1500u + (unsigned)(uint8_t)L->screen[page]];
    uint8_t blk = b[0x0900u + lay * 64u + (unsigned)(y16 >> 1) * 8u + (unsigned)(x16 >> 1)];
    return b[0x0500u + blk * 4u + (unsigned)(y16 & 1) * 2u + (unsigned)(x16 & 1)];
}
/* [E3] Ring's bridge cells: one id per cell needs more 32x32 blocks than MM6's 256.
 * Ids are shared by slot instead: on each page, the 32x32 blocks holding bridge cells
 * are told apart by their contents (which quadrants are bridge cells, and the other
 * quadrants' tiles / palette / collision); the j-th block of a kind on a page gets slot
 * (kind, j, quadrant), so blocks of the same kind on different pages stay one 32x32
 * block. All bridge cells of a page have their own ids; cells of different pages may
 * share one (MM4 shares its $0680 bits by (row, column) between screens too). */
static int ring_slot(int page, int x16, int y16)
{
    static int16_t slot[M4_MAX_PAGES][8][8][4];
    static int built;
    if (!built) {
        static uint64_t sig[256][4];
        int nsig = 0;
        built = 1;
        memset(slot, 0xFF, sizeof slot);
        const M4Layout *L = mm6x4_layout(4);
        for (int pg = 0; L && pg < L->pages && pg < M4_MAX_PAGES; ++pg) {
            uint8_t seen[256] = {0};
            for (int by = 0; by < 8; ++by)
                for (int bx = 0; bx < 8; ++bx) {
                    uint64_t q[4];
                    int any = 0;
                    for (int i = 0; i < 4; ++i) {
                        int x = bx * 2 + (i & 1), y = by * 2 + (i >> 1);
                        uint8_t t[4] = {0}, pal = 0;
                        int nib = mm6x4_cell(4, pg, x, y, t, &pal);
                        int br = y < 15 && mm4_switch_kind(4, pg, x, y) == 5;
                        any |= br;
                        q[i] = (uint64_t)br << 63 | (uint64_t)(nib & 0xFF) << 40 | (uint64_t)pal << 32 |
                               (uint64_t)t[0] | (uint64_t)t[1] << 8 | (uint64_t)t[2] << 16 | (uint64_t)t[3] << 24;
                    }
                    if (!any) continue;
                    int k = 0;
                    while (k < nsig && memcmp(sig[k], q, sizeof q)) ++k;
                    if (k == nsig) { if (nsig == 256) continue; memcpy(sig[nsig++], q, sizeof q); }
                    int j = seen[k]++;
                    for (int i = 0; i < 4; ++i) slot[pg][by][bx][i] = (int16_t)(k * 64 + (j & 15) * 4 + i);
                }
        }
    }
    if (page < 0 || page >= M4_MAX_PAGES || x16 < 0 || x16 > 15 || y16 < 0 || y16 > 15) return -1;
    return slot[page][y16 >> 1][x16 >> 1][(y16 & 1) * 2 + (x16 & 1)];
}
/* MM4 boss doors: the shutter cells (collision $50) in column 15; top Y, or -1. */
static int mm4_door_top(int s, int page)
{
    for (int y = 0; y < 15; ++y) if (mm6x4_cell(s, page, 15, y, NULL, NULL) == 5) return y * 16;
    return -1;
}

/* MM3 boss doors: 4 solid cells in column 15 of the page before the corridor,
 * with the passage (air) left of them. Top Y, or -1. */
static int mm3_door_top(int k, int page)
{
    #define OPEN3(t) ((t) == T_AIR || (mm6x_is_mm3x(k) && (t) == T_WATER))   /* [S3] Doc Gemini's door A is under water */
    for (int y = 1; y + 3 < 15; ++y) {
        int ok = 1;
        for (int i = 0; i < 4 && ok; ++i)
            ok = mm3_cell_type(k, page, 15, y + i) == T_WALL && OPEN3(mm3_cell_type(k, page, 14, y + i));
        if (ok && !OPEN3(mm3_cell_type(k, page, 14, y + 4))) return y * 16;
    }
    for (int y = 2; mm6x_is_mm3x(k) && y + 2 < 15; ++y) {   /* [S3] Doc Shadow's door A: 3 cells (MM6's 4 from the one above) */
        int ok = 1;
        for (int i = 0; i < 3 && ok; ++i)
            ok = mm3_cell_type(k, page, 15, y + i) == T_WALL && mm3_cell_type(k, page, 14, y + i) == T_AIR;
        if (ok && mm3_cell_type(k, page, 14, y + 3) != T_AIR && mm3_cell_type(k, page, 15, y - 1) == T_WALL) return (y - 1) * 16;
    }
    #undef OPEN3
    return -1;
}

/* MM6's teleport beam at the start x ($80) does not test the floor until
 * Y >= 3F:E092 (stock $70, feet $7B); then it lands on the first solid feet
 * cell and 3E:DB6D snaps it to the nearer cell edge, so a first test 8+ px
 * into a floor puts the player inside it. MM3's beam (player_reappear) first
 * tests at feet $84 ($4B for Shadow Man) and lands on the top of the first
 * solid or ladder-top cell (nibble bit 0 or 4) under either of its probes
 * (x-7, x+7) at or below that. Returns the Y that puts MM6's first test in
 * the cell above that floor (its steps are at most 8 px), so MM6 lands there
 * too; $70 if there is no such floor. */
static uint8_t mm3_beam_start_y(int k, int page)
{
    int feet = k == 15 ? 0x4B : 0x84;
    for (int y16 = feet >> 4; y16 < 15; ++y16)
        for (int x16 = 7; x16 <= 8; ++x16) {
            int nib = mm3_nib(k, page, x16, y16);
            if ((nib & 1) || nib == 4) { int y = y16 * 16 - 0x0B - 15; return (uint8_t)(y < 0x20 ? 0x20 : y); }
        }
    return 0x70;
}

/* MM2: the same for a floor (an odd MM6 type: solid, ladder top, ice, belt)
 * under x16 7 / 8 that starts at Y $60-$7F, where MM6's first test (feet $7B)
 * would already be 8+ px in it (Bubble Man's waterfall ledge at $70: the
 * player ended up inside the ledge and died). Otherwise MM6's stock value. */
static uint8_t mm2_beam_start_y(int k, int page, uint8_t stock)
{
    for (int y16 = 6; y16 <= 7; ++y16)
        for (int x16 = 7; x16 <= 8; ++x16) {
            int t = cell_type(k, page, x16, y16);
            if (t > 0 && (t & 1)) { int y = y16 * 16 - 0x0B - 15; return (uint8_t)(y < stock ? y : stock); }
        }
    return stock;
}

/* MM4: a floor the teleport beam lands on (solid, ladder top, spikes) */
static int mm4_floor(int s, int page, int x16, int y16)
{
    int t = mm4_cell_type(s, page, x16, y16);
    return t > 0 && (t & 1);
}
static int mm5_floor(int s, int page, int x16, int y16)
{
    int t = mm5_cell_type(s, page, x16, y16);
    return t > 0 && (t & 1);
}
static int mm1_floor(int s, int page, int x16, int y16)
{
    int t = mm1_cell_type(s, page, x16, y16);
    return t > 0 && (t & 1);
}
/* MM1 cells that change at run time (mm6_crossover1.c, hooks for the gimmick
 * step): 6 = an appearing-block slot (override type 0: air, alternate = the same
 * picture, solid), 7 = a Guts block (override type 2: solid, alternate = blank air) */
static int mm1_switch_kind(int s, int page, int x16, int y16)
{
    int rec = -1, ov = mm6x1_override(s, page, x16, y16, &rec);
    if (ov == 1 && mm6x1_refight_record(s, rec)) return SW_MM1_GONE;   /* [S1] Wily 2 / 4 refight rooms */
    return ov == 0 ? 6 : ov == 2 && mm1_cell_type(s, page, x16, y16) == T_WALL ? 7 : 0;
}
/* Elec Man's boss-room floor (MM1 override record 18, solid type 1, over the ladder the player climbs in
 * by): its ladder cells are group SW_ELEC_FLOOR, a ladder until mm6_crossover1.c closes the
 * floor, then (alternate, the same picture) a wall, as MM1's record 18 is solid in the fight */
static int mm1_elec_floor(int s, int page, int x16, int y16, int type)
{
    int rec = -1;
    return s == 4 && (type == T_LADDER || type == T_LTOP) && mm6x1_override(s, page, x16, y16, &rec) == 1 && rec == 18;
}
static int fail(int stage, int why)
{
    if (getenv("MM6X_DEBUG")) fprintf(stderr, "[crossover] %s: conversion check %d failed\n", k_names[stage], why);
    return 0;
}
static int convert_stage(int stage, Stage *out)
{
    Room rooms[48];
    const int game = mm6x_game_of(stage);
    const int lay = game == 4 || game == 5 || game == 1;   /* MM4 / MM5 / MM1: pages and scroll objects from a layout */
    const int mm1 = game == 1, s1 = mm6x_mm1_stage(stage);   /* [S1] MM1 stage 0-9 */
    const int mm5 = game == 5, s5 = mm6x_mm5_stage(stage);   /* [S5] MM5 stage 0-15 */
    const int mm4 = game == 4, s4 = mm6x_mm4_stage(stage);   /* [S4] castle: MM4 stage 8-15 */
    const int mm3 = game == 3, s3 = stage;              /* (MM3 helpers take the crossover stage) */
    const int mm3x = mm6x_is_mm3x(stage);               /* [S3] MM3 endgame: Docs keep MM6's boss doors */
    const int wily = mm6x_is_wily2(stage) || mm6x_is_wily3(stage) || mm6x_is_break3(stage);   /* fortress / Break Man: no doors */
    const M4Layout *L4 = mm4 ? mm6x4_layout(s4) : mm5 ? mm6x5_layout(s5) : mm1 ? mm6x1_layout(s1) : NULL;
    int nrooms = lay ? 0 : mm3 ? mm3_rooms(s3, rooms, 48) : mm2_rooms(stage, rooms, 48);
    if (lay ? !L4 : !nrooms) return fail(stage, 1);
    memset(out, 0, sizeof *out);
    out->pages = lay ? L4->pages : rooms[nrooms - 1].last + 1;
    s_pages[stage] = out->pages;

    if (mm1) {
        /* BG CHR: MM1's stage CHR list (CHR-RAM; the BG half never changes in a stage) */
        memcpy(out->chr, mm6x1_chr(s1), 0x1000);
        memcpy(out->palette, mm6x1_palette(s1), 16);
    } else if (mm5) {
        /* BG CHR: MM5's start R0 / R1 (CHR-ROM; other rooms' CHR: mm6_crossover5.c) */
        memcpy(out->chr, mm6x5_chr(s5), 0x1000);
        memcpy(out->palette, mm6x5_palette(s5), 16);
    } else if (mm4) {
        /* BG CHR: MM4's start visual set (CHR-RAM; other rooms' CHR: mm6_crossover4.c) */
        memcpy(out->chr, mm6x4_chr(s4), 0x1000);
        memcpy(out->palette, mm6x4_palette(s4), 16);
    } else if (mm3) {
        /* BG CHR: 2 KB CHR-ROM banks $AA80 / $AA81 (R0 / R1, 1 KB units). Palette:
         * the first room's 16 bytes ($AA82 + 20 * data index of room 0). */
        const uint8_t *chr = s_mm3 + MM3_PRG_SIZE;
        unsigned c0 = mm3_at(mm3_tb(s3), 0xAA80)[0], c1 = mm3_at(mm3_tb(s3), 0xAA81)[0];
        if (mm6x_is_break3(s3)) { c0 = 0x50; c1 = 0x52; }  /* [S3] wily_gate_init (18:2402): CHR $50 / $52 */
        memcpy(out->chr, chr + (c0 & 0xFE) * 0x400u, 0x800);
        memcpy(out->chr + 0x800, chr + (c1 & 0xFE) * 0x400u, 0x800);
        memcpy(out->palette, mm6x_mm3_bg_palette(s3, 0), 16);
    } else {
    /* CHR: MM2's stage upload list ($BC00; Wily stages $BD00, chr_upload_init) fills CHR-RAM
     * from $0000; BG is $1000-$1FFF. */
    uint8_t chr_ram[0x2000] = {0};
    const uint8_t *list = mm2_at(mm2_bank(stage), wily ? 0xBD00 : 0xBC00);
    unsigned dest = 0;
    for (unsigned i = 0; i < list[0]; ++i) {
        unsigned page = list[1 + i * 3], count = list[2 + i * 3], bank = list[3 + i * 3];
        for (unsigned b = 0; b < count * 0x100u && dest < sizeof chr_ram; ++b)
            chr_ram[dest++] = mm2_at(bank, (page << 8) + b)[0];
    }
    memcpy(out->chr, chr_ram + 0x1000, 0x1000);
    memcpy(out->palette, mm2_at(mm2_bank(stage), wily ? 0xBF02 : 0xBE02), 16);   /* palette block: Wily $BF00 */
    }

    /* MM3's shutters are solid background; MM6's door opens when the player
     * reaches x >= $F0, so the door cells (column 15 of door A's page and of
     * the corridor) become passable. */
    const int nodoor4 = (mm4 || mm1 || mm5) && L4->door_page < 0;   /* [S4] MM4 Wily 3 / 4: no boss door pair, no MM6 doors; [S1] MM1 Wily 1-3; [S5] MM5 DM4 / W3 */
    int door_page = lay ? (nodoor4 ? 0 : L4->door_page) : rooms[nrooms > 2 ? nrooms - 3 : 0].last, door_row = -1, door_rows = 4;
    if (mm3 && nrooms >= 3) { int t = mm3_door_top(s3, door_page); door_row = t < 0 ? -1 : t / 16; }
    /* [S3] MM3's other shutters (the first Doc Robot's room, the fortress boss rooms): solid
     * background too, without MM6 doors there: column 15 of the page before each horizontal
     * room change becomes passable (bit p of shut: page p; rows from mm3_door_top) */
    uint64_t shut = 0; int8_t shut_row[64];
    for (int r = 0; mm3x && r + 1 < nrooms; ++r) {
        int p = rooms[r].last, t = rooms[r].exit == 0x20 && p < 64 ? mm3_door_top(s3, p) : -1;
        if (t >= 0) { shut |= 1ull << p; shut_row[p] = (int8_t)(t / 16); }
    }
    if (mm5 && !nodoor4) { door_row = mm6x5_door_row(s5); door_rows = 3; }   /* MM5's shutters: 3 solid cells ([S5] none on DM4 / W3) */
    if (mm1) door_row = mm6x1_door_row(s1);             /* MM1's door: 4 cells (an override trigger over air) */

    int blank = -1;                                     /* an all-zero BG tile */
    for (int t = 0; t < 256 && blank < 0; ++t) {
        int z = 1;
        for (int i = 0; i < 16; ++i) z &= out->chr[t * 16 + i] == 0;
        if (z) blank = t;
    }
    out->sw_low = 0xFF;
    /* Metatiles. MM6 16x16 = (tile per quadrant, palette | collision << 4);
     * MM6 32x32 = four 16x16 ids, TL TR BL BR. Ids are allocated on demand. */
    uint64_t keys16[256]; uint32_t keys32[256];
    for (int page = 0; page < out->pages; ++page)
        for (int col = 0; col < 8; ++col)
            for (int row = 0; row < 8; ++row) {
                uint8_t id16[4];
                for (int q = 0; q < 4; ++q) {                   /* MM6 order: TL, TR, BL, BR */
                    int qx = q & 1, qy = q >> 1;
                    int x16 = col * 2 + qx, y16 = row * 2 + qy;
                    uint8_t tiles[4], pal;                      /* TL, TR, BL, BR */
                    if (mm1) {
                        mm6x1_cell(s1, page, x16, y16, tiles, &pal);
                    } else if (mm5) {
                        mm6x5_cell(s5, page, x16, y16, tiles, &pal);
                    } else if (mm4) {
                        mm6x4_cell(s4, page, x16, y16, tiles, &pal);
                    } else if (mm3) {
                        int sub = mm3_sub(s3, page, x16, y16);
                        for (int t = 0; t < 4; ++t) tiles[t] = mm3_at(mm3_gb(s3), 0xBB00u + 0x100u * (unsigned)t)[sub];
                        pal = mm3_at(mm3_gb(s3), 0xBF00)[sub] & 3;
                    } else {
                        unsigned b2 = mm2_bank(stage);
                        uint8_t mt = mm2_at(b2, 0x8500 + (unsigned)mm2_screen(stage, page) * 0x40)[col * 8 + row];
                        const uint8_t *quads = mm2_at(b2, 0x8000 + mt * 4);   /* TL, BL, TR, BR */
                        uint8_t attr = mm2_at(b2, 0x8400)[mt];
                        uint8_t group = quads[qx * 2 + qy] & 0x3F;
                        pal = (attr >> (qx * 2 + qy * 4)) & 3;
                        tiles[0] = (uint8_t)(group * 4 + 0); tiles[1] = (uint8_t)(group * 4 + 2);
                        tiles[2] = (uint8_t)(group * 4 + 1); tiles[3] = (uint8_t)(group * 4 + 3);
                    }
                    int type = cell_type(stage, page, x16, y16);
                    /* [D3] Doc stages: every shutter stays solid, a switch cell (SW_SHUT3, mm6_boss3d_door.c opens it) */
                    int shut3 = mm6x_is_doc3(stage) && x16 == 15 && page < 64 && (shut >> page & 1) && y16 >= shut_row[page] && y16 < shut_row[page] + 4;
                    if (door_row >= 0 && x16 == 15 && (page == door_page || (page == door_page + 1 && !mm1)) &&
                        y16 >= door_row && y16 < door_row + door_rows && !mm6x_is_doc3(stage)) type = T_AIR;
                    if (x16 == 15 && page < 64 && (shut >> page & 1) && y16 >= shut_row[page] && y16 < shut_row[page] + 4 && !shut3) type = T_AIR;
                    /* MM2: the topmost cell of a ladder is the standable top, unless
                     * the ladder runs off the top of the page into the next room.
                     * (MM3 marks its ladder tops itself.) */
                    if ((game == 2 || mm1) && type == T_LADDER && y16 > 0 && cell_type(stage, page, x16, y16 - 1) != T_LADDER)
                        type = T_LTOP;
                    /* MM6 ladders always end one cell above the floor (every stock
                     * stage: ladder, air, floor); MM2's sit flush on it, which
                     * embeds the player in the floor at the bottom. Make that
                     * last cell air, keeping its graphic. */
                    if ((type == T_LADDER || type == T_LTOP) && y16 < 15) {
                        int below = cell_type(stage, page, x16, y16 + 1);
                        if (below != T_LADDER && below != T_LTOP && below != T_AIR) type = T_AIR;
                    }
                    /* Metal Man's belts (MM2 types 5 / 6: classes 2 / 3 push right / left, 1.00 px/f;
                     * bank0E player_handle_conveyor). The boss room's belt reverses during the
                     * fight: mm6_boss_metal.c drives it, so it stays plain floor here. */
                    if (stage == METAL && type == T_WALL && page != out->pages - 1) {
                        int c = mm2_cell_class(stage, page, x16, y16);
                        if (c >= 2) type = c == 2 ? T_CONV_R : T_CONV_L;
                    }
                    int sk = shut3 ? SW_SHUT3 : mm1 && mm1_elec_floor(s1, page, x16, y16, type) ? SW_ELEC_FLOOR : mm1 ? mm1_switch_kind(s1, page, x16, y16) : mm5 ? (s5 == 12 && mm6x5_cell(s5, page, x16, y16, NULL, NULL) == 3 ? 2 : s5 == 11 ? mm6x5_switch_kind(s5, page, x16, y16) /* [D5b] */ : 0) : mm4 ? mm4_switch_kind(s4, page, x16, y16) : mm3 ? mm3_switch_kind(s3, page, x16, y16) : mm2_switch_kind(stage, page, x16, y16);   /* [W5a] MM5 Wily 1's bricks (nibble 3): group 2 */
                    if (sk && blank >= 0 && out->nsw < MAX_SW) {
                        /* its own id, from the top: alternate = blank and air (a Crash Bomber
                         * wall: drawn solid, alternate = the same picture with its own type;
                         * an MM4 hidden block: air, alternate = the same picture in palette 1, solid) */
                        int id = out->sw_low - 1, crash = sk >= SW_CRASH, flood = (mm4 && sk >= 4 && sk < 8 && sk != 5) || (mm1 && sk == 6);   /* [E3] 5: Ring's bridges */
                        int lad = (mm1 && sk == SW_ELEC_FLOOR) || sk == SW_SHUT3;   /* a ladder, alternate the same picture solid; [D3] a shutter: same picture */
                        int gone = mm1 && sk == SW_MM1_GONE;   /* [S1] solid, alternate the same picture air */
                        /* MM4: cells with the same picture share an id (one $0340 bit) within a
                         * group (stage 2's hidden blocks switch per group anyway) and, for Dust's
                         * breakable blocks, within a 32 px band of a page (a shot breaks the band:
                         * one id per cell needs more ids and 32x32 blocks than MM6 has) */
                        int shared = -1;
                        uint8_t attr = (uint8_t)(pal | (flood ? T_AIR : sk == 2 || crash ? T_WALL : type) << 4);
                        const int share = mm4 || (mm3x && sk == 2) || sk == SW_SHUT3;   /* [G2] MM5 Wily 1's bricks: one id per 16x16 cell, as MM5 (Wily 1 then uses all 256 32x32 blocks); [D3] shutters: one id per picture (only one is open at a time); [S3] Doc Gemini's many blocks: as MM4's (a 32 px band of a page) */
                        for (int i = 0; share && i < out->nsw && shared < 0; ++i) {
                            const SwCell *o = &s_sw[stage][i];
                            if (o->group != sk || (sk == 2 && (o->page != page || o->y16 >> 1 != y16 >> 1)) || out->tsa[0x400 + o->id] != attr) continue;
                            if (sk == 5 && ring_slot(o->page, o->x16, o->y16) != ring_slot(page, x16, y16)) continue;   /* [E3] Ring */
                            if (out->tsa[o->id] == tiles[0] && out->tsa[0x100 + o->id] == tiles[1] &&
                                out->tsa[0x200 + o->id] == tiles[2] && out->tsa[0x300 + o->id] == tiles[3]) shared = o->id;
                        }
                        if (shared >= 0) {
                            SwCell *c = &s_sw[stage][out->nsw++];
                            c->page = (uint8_t)page; c->x16 = (uint8_t)x16; c->y16 = (uint8_t)y16; c->id = (uint8_t)shared; c->group = (uint8_t)sk;
                            c->alt_type = flood ? T_WALL : T_AIR;
                            id16[q] = (uint8_t)shared;
                            continue;
                        }
                        if (id <= out->n16 || id < 0x28) return fail(stage, 9);
                        out->sw_low = id;
                        for (int t = 0; t < 4; ++t) { out->tsa[0x100 * t + id] = tiles[t]; out->alt[t][id] = crash || flood || lad || gone ? tiles[t] : (uint8_t)blank; }
                        out->tsa[0x400 + id] = (uint8_t)(pal | (flood ? T_AIR : sk == 2 || crash ? T_WALL : type) << 4);
                        uint8_t alt_type = crash ? (uint8_t)type : flood || (lad && sk != SW_SHUT3) ? T_WALL : T_AIR;
                        out->alt[4][id] = (uint8_t)((flood && !mm1 ? 1 : pal) | alt_type << 4);   /* MM1's appearing blocks are sprites: same picture */
                        out->is_sw[id] = 1;
                        SwCell *c = &s_sw[stage][out->nsw++];
                        c->page = (uint8_t)page; c->x16 = (uint8_t)x16; c->y16 = (uint8_t)y16; c->id = (uint8_t)id; c->group = (uint8_t)sk;
                        c->alt_type = alt_type;
                        id16[q] = (uint8_t)id;
                        continue;
                    }
                    uint64_t key = tiles[0] | (uint64_t)tiles[1] << 8 | (uint64_t)tiles[2] << 16 | (uint64_t)tiles[3] << 24 |
                                   (uint64_t)pal << 32 | (uint64_t)type << 40;
                    int id = 0;
                    while (id < out->n16 && keys16[id] != key) ++id;
                    if (id == out->n16) {
                        if (out->n16 + 1 >= out->sw_low) return fail(stage, 2);
                        keys16[out->n16++] = key;
                        for (int t = 0; t < 4; ++t) out->tsa[0x100 * t + id] = tiles[t];
                        out->tsa[0x400 + id] = (uint8_t)(pal | type << 4);
                    }
                    id16[q] = (uint8_t)id;
                }
                uint32_t key = id16[0] | id16[1] << 8 | id16[2] << 16 | (uint32_t)id16[3] << 24;
                int id = 0;
                while (id < out->n32 && keys32[id] != key) ++id;
                if (id == out->n32) {
                    if (out->n32 == 256) return fail(stage, 3);
                    keys32[out->n32++] = key;
                    memcpy(out->tsa + 0x500 + id * 4, id16, 4);
                }
                out->map[row * 0x100 + page * 8 + col] = (uint8_t)id;
            }

    /* Rooms -> MM6 scroll objects (object $80, Y = scroll config; 39:824D).
     * Config flags: 1 may scroll right, 2 may scroll left, 0 locked.
     * Exit kinds: 1 fall to next page, 2 ladder up to next, 5 right edge;
     * back kinds: 4 up to previous page, 3 down to previous page. */
    /* Every MM2 Robot Master stage ends: room with boss door A at its right edge,
     * a one-page corridor ending in door B, the one-page boss room. */
    if (!lay && !wily && (nrooms < 3 || rooms[nrooms - 1].first != rooms[nrooms - 1].last || rooms[nrooms - 2].first != rooms[nrooms - 2].last ||
        rooms[nrooms - 2].exit != 0x20 || rooms[nrooms - 3].exit != 0x20)) return fail(stage, 4);
    uint8_t pg[64], xs[64];
    if (lay) {                                           /* mm6_crossover4.c / 5.c built the objects */
        if (L4->nobj > 64) return fail(stage, 5);
        for (int i = 0; i < L4->nobj; ++i) {
            const M4Obj *o = &L4->obj[i];
            Cfg *c = &out->cfg[i];
            pg[i] = o->page; xs[i] = o->x;
            c->flags = o->flags; c->door = o->door == 3 && (mm6x_is_mm4x(stage) || mm6x_is_wily1(stage) || mm6x_is_mm5x(stage)) ? 0 : o->door; c->n = o->n;   /* [S4] castle: no MM6 boss room */
            memcpy(c->kind, o->kind, 6); memcpy(c->dest, o->dest, 6);
        }
        out->objects = L4->nobj;
    }
    for (int r = 0; r < nrooms; ++r) {
        uint8_t exit = rooms[r].exit == 0x40 ? 1 : rooms[r].exit == 0x80 ? 2 : rooms[r].exit == 0x20 ? 5 : 0;
        uint8_t prev = r ? rooms[r - 1].exit : 0;
        uint8_t back = prev == 0x40 ? 4 : prev == 0x80 ? 3 : 0;
        uint8_t door = wily || mm6x_is_doc3(stage) ? 0 : r == nrooms - 3 ? 1 : r == nrooms - 2 ? 2 : r == nrooms - 1 ? 3 : 0;   /* [D3] Doc: MM3's shutters (mm6_boss3d_door.c), no MM6 boss room */
        if (door) exit = 0;                                  /* the door scrolls to the next page */
        if (out->objects + 2 > 64) return fail(stage, 5);
        /* entries: the exit, then the way back */
        #define CFG(fl, ex, bk, dr) do { Cfg *c_ = &out->cfg[out->objects++]; c_->flags = (fl); c_->door = (dr); \
            if (ex) { c_->kind[c_->n] = (ex); c_->dest[c_->n++] = 0xFF; } if (bk) { c_->kind[c_->n] = (bk); c_->dest[c_->n++] = 0xFF; } } while (0)
        if (rooms[r].first == rooms[r].last) {
            pg[out->objects] = (uint8_t)rooms[r].first; xs[out->objects] = 0x80;
            CFG(0, exit, back, door);
        } else {
            pg[out->objects] = (uint8_t)rooms[r].first; xs[out->objects] = 0x40;
            CFG(1, 0, back, 0);
            pg[out->objects] = (uint8_t)rooms[r].last; xs[out->objects] = 0xC0;
            CFG(2, exit, 0, door);
        }
        #undef CFG
    }
    s_corr[stage] = -1;                                  /* [HUB] the boss corridor: door B's room */
    for (int i = 0; i < out->objects; ++i) if (out->cfg[i].door == 2) s_corr[stage] = (int8_t)pg[i];
    /* Door graphics: closed = MM2's shutter cell (door A page, column 15, its
     * second cell), open = a blank cell (an all-zero BG tile). */
    {
        int page = door_page, top = mm1 ? mm6x1_door_top(s1) : mm5 ? mm6x5_door_top(s5) : mm4 ? mm4_door_top(s4, page) : mm3 ? mm3_door_top(s3, page) : mm6_enemies_door_top(stage);
        if (top < 0 && mm3x && wily) top = 0x60;         /* [S3] fortress / Break Man: no MM6 doors drawn */
        if (nodoor4) top = 0x60;                         /* [S4] (no door objects: nothing draws one) */
        if (top < 0 && getenv("MM6X_DEBUG")) fprintf(stderr, "[crossover] %s: no door on page %d\n", k_names[stage], page);
        if (top < 0) return fail(stage, 6);
        out->door_top = top;
        uint8_t id32 = out->map[((top + 16) >> 5) * 0x100 + page * 8 + 7];
        uint8_t id16 = out->tsa[0x500 + id32 * 4 + (((top + 16) >> 4) & 1) * 2 + 1];
        for (int i = 0; i < 5; ++i) out->door_closed[i] = out->tsa[0x100 * i + id16];
        if (blank < 0) return fail(stage, 7);
        for (int i = 0; i < 4; ++i) out->door_open[i] = (uint8_t)blank;
        out->door_open[4] = 0;
    }
    /* Merge with the enemies and items, sorted by (page, x) as MM6's spawner
     * expects; scroll objects first on a tie. */
    uint8_t ep[MAX_ENTRIES], ex[MAX_ENTRIES], ey[MAX_ENTRIES], et[MAX_ENTRIES];
    int ne = mm6_enemies_entries(stage, ep, ex, ey, et, MAX_ENTRIES);
    uint8_t mp[MAX_ENTRIES], mx[MAX_ENTRIES], my[MAX_ENTRIES], mt[MAX_ENTRIES];
    int n = 0, a = 0, b = 0;
    while (a < out->objects || b < ne) {
        if (n == MAX_ENTRIES) return fail(stage, 8);
        int take_scroll = b == ne || (a < out->objects && (pg[a] < ep[b] || (pg[a] == ep[b] && xs[a] <= ex[b])));
        if (take_scroll) { mp[n] = pg[a]; mx[n] = xs[a]; my[n] = 0; mt[n] = 0x80; out->cfg_at[a++] = (uint8_t)n; }
        else { mp[n] = ep[b]; mx[n] = ex[b]; my[n] = ey[b]; mt[n] = et[b]; mm6_tanks_list(stage, n, mm6_enemies_entry_tank(b)); ++b; }
        ++n;
    }
    out->entries = n;
    uint8_t *l = out->list;
    *l++ = 0xFF; memcpy(l, mp, n); l += n;
    *l++ = 0xFF; memcpy(l, mx, n); l += n;
    *l++ = 0xFF; memcpy(l, my, n); l += n;    /* scroll objects: config ids, filled at install */
    *l++ = 0xFF; memcpy(l, mt, n); l += n;
    *l++ = 0xFF;
    out->list_len = (int)(l - out->list);
    return 1;
}

/* [HUB] The rematch room (mm6_hub.c): its cells as they are, the capsules' glass as switch cells (one id
 * each, alternate = the dark glass, the same type); scroll objects per floor (left page x $40 flags 1,
 * back kind 3 above the ground floor; right page x $C0 flags 2, exit kind 2 below the top); no enemies. */
static int convert_hub(int stage, Stage *out)
{
    const int pages = mm6_hub_pages();
    if (pages <= 0) return fail(stage, 1);
    memset(out, 0, sizeof *out);
    out->pages = pages;
    s_pages[stage] = pages;
    s_corr[stage] = -1;
    memcpy(out->chr, mm6_hub_chr(), 0x1000);
    memcpy(out->palette, mm6_hub_palette(), 16);
    out->sw_low = 0xFF;
    s_nsw[stage] = 0;
    uint64_t keys16[256]; uint32_t keys32[256];
    for (int page = 0; page < pages; ++page)
        for (int col = 0; col < 8; ++col)
            for (int row = 0; row < 8; ++row) {
                uint8_t id16[4];
                for (int q = 0; q < 4; ++q) {
                    int x16 = col * 2 + (q & 1), y16 = row * 2 + (q >> 1), type;
                    uint8_t tiles[4], pal, alt[4];
                    int sw = mm6_hub_cell(page, x16, y16, tiles, &pal, &type, alt);
                    if (sw) {
                        int id = out->sw_low - 1;
                        if (id <= out->n16 || id < 0x28 || out->nsw >= MAX_SW) return fail(stage, 9);
                        out->sw_low = id;
                        for (int t = 0; t < 4; ++t) { out->tsa[0x100 * t + id] = tiles[t]; out->alt[t][id] = alt[t]; }
                        out->tsa[0x400 + id] = (uint8_t)(pal | type << 4);
                        out->alt[4][id] = (uint8_t)(pal | type << 4);
                        out->is_sw[id] = 1;
                        SwCell *c = &s_sw[stage][out->nsw++];
                        c->page = (uint8_t)page; c->x16 = (uint8_t)x16; c->y16 = (uint8_t)y16; c->id = (uint8_t)id; c->group = 1;
                        c->alt_type = (uint8_t)type;
                        id16[q] = (uint8_t)id;
                        continue;
                    }
                    uint64_t key = tiles[0] | (uint64_t)tiles[1] << 8 | (uint64_t)tiles[2] << 16 | (uint64_t)tiles[3] << 24 |
                                   (uint64_t)pal << 32 | (uint64_t)type << 40;
                    int id = 0;
                    while (id < out->n16 && keys16[id] != key) ++id;
                    if (id == out->n16) {
                        if (out->n16 + 1 >= out->sw_low) return fail(stage, 2);
                        keys16[out->n16++] = key;
                        for (int t = 0; t < 4; ++t) out->tsa[0x100 * t + id] = tiles[t];
                        out->tsa[0x400 + id] = (uint8_t)(pal | type << 4);
                    }
                    id16[q] = (uint8_t)id;
                }
                uint32_t key = id16[0] | id16[1] << 8 | id16[2] << 16 | (uint32_t)id16[3] << 24;
                int id = 0;
                while (id < out->n32 && keys32[id] != key) ++id;
                if (id == out->n32) {
                    if (out->n32 == 256) return fail(stage, 3);
                    keys32[out->n32++] = key;
                    memcpy(out->tsa + 0x500 + id * 4, id16, 4);
                }
                out->map[row * 0x100 + page * 8 + col] = (uint8_t)id;
            }
    /* scroll objects */
    uint8_t pg[64], xs[64];
    for (int f = 0; f * 2 < pages; ++f) {
        Cfg *c = &out->cfg[out->objects];
        pg[out->objects] = (uint8_t)(2 * f); xs[out->objects++] = 0x40;
        c->flags = 1;
        if (f > 0) { c->kind[c->n] = 3; c->dest[c->n++] = 0xFF; }
        c = &out->cfg[out->objects];
        pg[out->objects] = (uint8_t)(2 * f + 1); xs[out->objects++] = 0xC0;
        c->flags = 2;
        if (2 * f + 2 < pages) { c->kind[c->n] = 2; c->dest[c->n++] = 0xFF; }
    }
    /* no doors: nothing draws one (as MM4's castle) */
    out->door_top = 0x60;
    int blank = -1;
    for (int t = 0; t < 256 && blank < 0; ++t) {
        int z = 1;
        for (int i = 0; i < 16; ++i) z &= out->chr[t * 16 + i] == 0;
        if (z) blank = t;
    }
    if (blank < 0) return fail(stage, 7);
    for (int i = 0; i < 4; ++i) { out->door_closed[i] = (uint8_t)blank; out->door_open[i] = (uint8_t)blank; }
    /* the list: scroll objects only */
    int n = out->objects;
    for (int i = 0; i < n; ++i) out->cfg_at[i] = (uint8_t)i;
    out->entries = n;
    uint8_t *l = out->list;
    *l++ = 0xFF; memcpy(l, pg, (size_t)n); l += n;
    *l++ = 0xFF; memcpy(l, xs, (size_t)n); l += n;
    *l++ = 0xFF; memset(l, 0, (size_t)n); l += n;
    *l++ = 0xFF; memset(l, 0x80, (size_t)n); l += n;
    *l++ = 0xFF;
    out->list_len = (int)(l - out->list);
    return 1;
}
/* [HUB] the boss corridor of crossover stage k (its Robot Master's room is the next page) */
int mm6_crossover_boss_corridor(int k)
{
    if (!mm6_crossover_stage_ready(k)) return 0;
    return s_corr[k] >= 0 ? s_corr[k] : s_pages[k] >= 2 ? s_pages[k] - 2 : 0;
}
/* [HUB] the $0340 id of stage k's switch cell (page, x16, y16), or -1 */
int mm6_crossover_switch_id(int k, int page, int x16, int y16)
{
    if (k < 0 || k >= MM6X_STAGES || !s_nsw[k]) return -1;
    int i = sw_find(k, page, x16, y16);
    return i < 0 ? -1 : s_sw[k][i].id;
}

/* A stock scroll config with no init/frame callback and no CHR/palette/dest
 * changes, with these flags and exactly these exit kinds; -1 if none. Only
 * configs below `end` (MM4: below the $39 tail, which MM4 stages replace). */
static int stock_config(const uint8_t *prg, const Cfg *g, unsigned end)
{
    for (int e = 0; e < g->n; ++e) if (g->dest[e] != 0xFF) return -1;
    const uint8_t flags = g->flags;
    for (int id = 0; id < 128; ++id) {
        unsigned ptr = mm6_at((uint8_t *)prg, 0x39, 0x82EB)[id] | mm6_at((uint8_t *)prg, 0x39, 0x836B)[id] << 8;
        if (ptr < 0x8000 || ptr >= end) continue;
        const uint8_t *c = mm6_at((uint8_t *)prg, 0x39, ptr);
        if (c[0] != flags || c[1] || c[2]) continue;
        uint8_t kinds[4]; int nk = 0, ok = 1, i = 3;
        while (c[i] && c[i] < 0x80 && nk < 4) {
            if (c[i + 1] || c[i + 2] || (c[i + 3] & 0x80)) { ok = 0; break; }
            kinds[nk++] = c[i]; i += 3;
        }
        if (!ok || c[i]) continue;
        int have = 0;
        for (int e = 0; e < g->n; ++e)
            for (int k = 0; k < nk; ++k) if (kinds[k] == g->kind[e]) { ++have; break; }
        if (nk == g->n && have == g->n) return id;
    }
    return -1;
}

/* Where each crossover stage lives. Every stock location used below was
 * checked free or unused in the stock ROM (MM6 engine reference). */
static unsigned tsa_bank(int k) { return mm6x_is_hub(k) ? MM6X_HUB_TSA : mm6x_is_mm3x(k) ? MM6X_MM3X_TSA + 2u * (unsigned)(k - MM6X_MM3X_FIRST) :
                                         mm6x_is_wily2(k) ? MM6X_WILY2_TSA + 2u * (unsigned)(k - MM6X_WILY2_FIRST) :
                                         k < 8 ? 96u + 2u * (unsigned)k : k < 16 ? MM6X_MM3_TSA_FIRST + 2u * (unsigned)(k - 8) :
                                         mm6x_is_mm4x(k) ? MM6X_MM4X_TSA + 2u * (unsigned)(k - MM6X_MM4X_FIRST) :   /* [S4] */
                                         mm6x_is_wily1(k) ? MM6X_WILY1_TSA + 2u * (unsigned)(k - MM6X_WILY1_FIRST) :   /* [S1] */
                                         mm6x_is_mm5x(k) ? MM6X_MM5X_TSA + 2u * (unsigned)(k - MM6X_MM5X_FIRST) :   /* [S5] */
                                         k < 24 ? MM6X_MM4_TSA_FIRST + 2u * (unsigned)(k - 16) : k < 32 ? MM6X_MM5_TSA_FIRST + 2u * (unsigned)(k - 24) :
                                         MM6X_MM1_TSA_FIRST + 2u * (unsigned)(k - 32); }
/* MM4, MM5, MM1 and MM2 Wily stage j share $B0+2j / $B1+2j: the chosen set's (tsa_game) */
static uint8_t tsa_alias(int k) { return (uint8_t)(!mm6x_alias_set(k) ? (k < 8 ? 0x40u + 2u * (unsigned)k : 0x80u + 2u * (unsigned)(k - 8)) :
                                                   0xB0u + 2u * (unsigned)mm6x_set_index(k)); }
/* MM6's CHR set loader takes a 7-bit 4 KB page (stock banks only), so an MM3
 * stage's set names page CHR_PAGE (MM2 Heat Man's BG CHR, unused while an
 * MM3 stage is chosen) and that page reads the MM3 tiles through a redirect. */
#define CHR_PAGE 0x16u
static const uint8_t k_free_cfg[] = {19, 42, 44, 82, 99, 101, 106};
#define SLOT_BYTES 40
static uint32_t s_slot_off[SLOT_BYTES];
static uint8_t s_slot_stock[SLOT_BYTES], s_slot_val[MM6X_STAGES][SLOT_BYTES];
static int mm4_floor(int s, int page, int x16, int y16);
static int mm1_floor(int s, int page, int x16, int y16);
/* MM3-MM5 / MM1: the teleport's floor test Y follows the page the player is on, since
 * checkpoints land on floors at other heights than the start. The page is the player's x page,
 * not the restart page $0684: on a stage reload MM6 may set $0684 to another page (a respawn on
 * a boss page: the door page before it) while the player still beams in on his. A wrong page's
 * test Y let the beam pass a higher floor's top (Spark Man's pillar at x $80) and left him
 * inside the block, where MM6's crush check (38:8836) killed him. */
static void mm4_beam(int k)
{
    int page = cyc_mod_peek(0x046F);
    if (page >= s_pages[k] || s_slot_val[k][33] == 0) return;
    uint8_t y = mm6x_is_wily2(k) ? mm2_beam_start_y(k, page, s_slot_stock[33]) : mm6x_is_mm3x(k) ? mm3_beam_start_y(k, page) :
                mm6x_is_mm4x(k) ? mm6x4_beam_y(mm6x_mm4_stage(k), page, mm4_floor) :   /* [S4] */
                mm6x_mm5_stage(k) >= 0 ? mm6x5_beam_y(mm6x_mm5_stage(k), page, mm5_floor) :   /* [S5] MM5, castle too */
                k >= 32 ? mm6x1_beam_y(mm6x_mm1_stage(k), page, mm1_floor) :
                k >= 16 ? mm6x4_beam_y(mm6x_mm4_stage(k), page, mm4_floor) : mm3_beam_start_y(k, page);   /* [S4] castle: s 8-15 */
    { int hy = mm6_wily5h_beam_y(k); if (hy >= 0) y = (uint8_t)hy; }   /* [H5] a pad's landing (MM5 Wily 3, its refights) */
    if (y == s_slot_val[k][33]) return;
    s_slot_val[k][33] = y;
    cyc_mod_remove_prg_read_override(s_slot_off[33]);
    cyc_mod_set_prg_read_override(s_slot_off[33], s_slot_stock[33], y);
}
/* After the boss door MM6 walks the player right (3F:FA2E, no jumping) until x >= $40 and
 * only then starts the intro. A converted boss room whose floor steps up before $40 (Pharaoh
 * Man's: a block at x $40) stops him short and the boss never comes: when he walks in at floor
 * level (the floor under column 1 right below the door's 4 cells from door_top; a higher door
 * drops him over such steps, as Quick Man's), stop the walk at the first wall in the two rows
 * above that floor, his right edge 8 px before it. */
static uint8_t boss_walk_x(int k, int door_top, uint8_t stock)
{
    int page = s_pages[k] - 1, f = (door_top + 0x40) / 16;
    if (door_top < 0 || f < 2 || f > 14 || cell_type(k, page, 1, f) != T_WALL || cell_type(k, page, 1, f - 1) == T_WALL)
        return stock;
    for (int c = 1; c * 16 - 8 < stock; ++c)
        if (cell_type(k, page, c, f - 1) == T_WALL || cell_type(k, page, c, f - 2) == T_WALL)
            return (uint8_t)(c * 16 - 9);
    return stock;
}
static int s_mm4_cfg;             /* the MM4 config redirects are set */
/* $B0-$BF: the TSA/map of MM4 (set 4), MM5 (5), MM1 (1) or MM2 Wily (6) stages j, by the
 * stage chosen (mm6_crossover.h). Host policy like the read overrides: set
 * again whenever a stage is chosen (savestate loads too). */
static int s_tsa_game;
static int tsa_game_aliases(int game)
{
    if (game == s_tsa_game) return 1;
    int ok = 1;
    for (int j = 0; j < mm6x_set_count(game) && ok; ++j) {
        int k = mm6x_set_first(game) + j;
        if (s_ready[k]) ok = cyc_mod_set_prg_alias(tsa_alias(k), tsa_bank(k)) && cyc_mod_set_prg_alias((uint8_t)(tsa_alias(k) + 1), tsa_bank(k) + 1);
    }
    if (ok) s_tsa_game = game;
    return ok;
}
/* MM3 object lists: bank $3A has no room for 8 more, so each sits in an
 * appended bank and the chosen one is read through a window in $3A's free
 * tail (cyc_mod_set_prg_read_redirect). */
static uint32_t s_window, s_list_src[MM6X_STAGES], s_list_len[MM6X_STAGES];
/* MM4 stages (many configs with explicit pages): while one is chosen, bank
 * $39's config pointer tables ($82EB lo / $836B hi, 128 ids) and its free tail
 * ($9FA0-$9FFF) read that stage's own copies, kept in its 1 KB of
 * MM6X_MM4_LISTS after its object list. */
#define M4_BLOCK(k) (mm6x_is_hub(k) ? MM6X_HUB_LISTS * 0x2000u : mm6x_is_mm3x(k) ? MM6X_MM3X_LISTS * 0x2000u + 0x400u * (unsigned)((k) - MM6X_MM3X_FIRST) : \
                     mm6x_is_wily2(k) ? MM6X_WILY2_LISTS * 0x2000u + 0x400u * (unsigned)((k) - MM6X_WILY2_FIRST) : \
                     mm6x_is_mm4x(k) ? MM6X_MM4X_LISTS * 0x2000u + 0x400u * (unsigned)((k) - MM6X_MM4X_FIRST) : \
                     mm6x_is_wily1(k) ? MM6X_WILY1_LISTS * 0x2000u + 0x400u * (unsigned)((k) - MM6X_WILY1_FIRST) : \
                     mm6x_is_mm5x(k) ? MM6X_MM5X_LISTS * 0x2000u + 0x400u * (unsigned)((k) - MM6X_MM5X_FIRST) : \
                     (k) < 24 ? MM6X_MM4_LISTS * 0x2000u + 0x400u * (unsigned)((k) - 16) : \
                     (k) < 32 ? MM6X_MM5_LISTS * 0x2000u + 0x400u * (unsigned)((k) - 24) : MM6X_MM1_LISTS * 0x2000u + 0x400u * (unsigned)((k) - 32))
#define M4_PTRS 0x210u
#define M4_TAIL 0x310u
#define CFG_PTRS (0x39u * 0x2000u + 0x02EBu)
#define CFG_TAIL (0x39u * 0x2000u + 0x1FA0u)

static void set_list_window(int k)
{
    int alt = windowed(k) && have_game(k), mm4 = own_cfg(k) && alt;
    if (s_window) cyc_mod_set_prg_read_redirect(s_window, alt ? s_list_len[k] : 0, alt ? s_list_src[k] : 0);
    cyc_mod_set_prg_read_redirect(CHR_PAGE * 0x1000u, alt ? 0x1000u : 0,
                                  !alt ? 0 : mm6x_is_hub(k) ? MM6X_HUB_CHR * 0x2000u   /* [HUB] */
                                                 : mm6x_is_mm3x(k) ? MM6X_MM3X_CHR * 0x2000u + 0x1000u * (unsigned)(k - MM6X_MM3X_FIRST)
                                                 : mm6x_is_wily2(k) ? MM6X_WILY2_CHR * 0x2000u + 0x1000u * (unsigned)(k - MM6X_WILY2_FIRST)
                                                 : mm6x_is_mm4x(k) ? MM6X_MM4X_CHR * 0x2000u + 0x1000u * (unsigned)(k - MM6X_MM4X_FIRST)   /* [S4] */
                                                 : mm6x_is_wily1(k) ? MM6X_WILY1_CHR * 0x2000u + 0x1000u * (unsigned)(k - MM6X_WILY1_FIRST)   /* [S1] */
                                                 : mm6x_is_mm5x(k) ? MM6X_MM5X_CHR * 0x2000u + 0x1000u * (unsigned)(k - MM6X_MM5X_FIRST)   /* [S5] */
                                                 : k >= 32 ? MM6X_MM1_STCHR_FIRST * 0x2000u + 0x1000u * (unsigned)(k - 32)
                                                 : k >= 24 ? MM6X_MM5_STCHR_FIRST * 0x2000u + 0x1000u * (unsigned)(k - 24)
                                                 : mm4 ? MM6X_MM4_CHR_FIRST * 0x2000u + 0x1000u * (unsigned)(k - 16)
                                                 : MM6X_MM3_CHR_FIRST * 0x2000u + 0x1000u * (unsigned)(k - 8));
    if (s_mm4_cfg || mm4) {
        cyc_mod_set_prg_read_redirect(CFG_PTRS, mm4 ? 0x100u : 0, mm4 ? M4_BLOCK(k) + M4_PTRS : 0);
        cyc_mod_set_prg_read_redirect(CFG_TAIL, mm4 ? 0x60u : 0, mm4 ? M4_BLOCK(k) + M4_TAIL : 0);
        s_mm4_cfg = mm4;
    }
}

/* Point MM6's stage 0 slot at crossover stage k (0-37), or back at Blizzard
 * Man (-1). Read overrides are host policy, not machine state: the choice
 * itself is saved with the mod's savestate data and re-applied on load. */
int mm6_crossover_choose(int k)
{
    if (k >= MM6X_STAGES || (k >= 0 && (s_installed < 0 || !s_ready[k]))) return 0;
    for (int i = 0; i < SLOT_BYTES && s_installed >= 0; ++i) {
        cyc_mod_remove_prg_read_override(s_slot_off[i]);
        if (k >= 0 && !cyc_mod_set_prg_read_override(s_slot_off[i], s_slot_stock[i], s_slot_val[k][i])) {
            for (int j = 0; j <= i; ++j) cyc_mod_remove_prg_read_override(s_slot_off[j]);
            set_list_window(-1); mm6_intro_choose(-1);
            s_current = -1; return 0;
        }
    }
    if (mm6x_alias_set(k) && !tsa_game_aliases(mm6x_alias_set(k))) fprintf(stderr, "[crossover] stage TSA aliases refused\n");
    set_list_window(k); mm6_intro_choose(k);
    mm6_enemies_choose(k);                              /* [F] $C0-$CF: MM4's or MM5's enemy banks */
    s_current = k < 0 ? -1 : k;
    return 1;
}
int mm6_crossover_current(void) { return s_current; }
int mm6_crossover_left_column(void)
{
    static int clip = -1;   /* QA: MM6_LEFT_CLIP=1 keeps MM6's clipping (regressions against the old look) */
    if (clip < 0) clip = getenv("MM6_LEFT_CLIP") && *getenv("MM6_LEFT_CLIP") == '1';
    int g = !clip && s_current >= 0 && cyc_mod_peek(0x51) == 0 ? mm6x_game_of(s_current) : 0;
    return g == 1 || g == 2;
}
/* [H2] the physical 8 KB bank of stage k's TSA ($6E: metatiles and flags; its map is the next) */
int mm6_crossover_tsa_bank(int k) { return k >= 0 && k < MM6X_STAGES ? (int)tsa_bank(k) : -1; }
/* [H2] Wily 5's refight arena: the boss bytes of the stage slot (the type made after the intro,
 * its colours, the intro's drop probes: slot bytes 16-18 and 20-23) as Robot Master g's;
 * g < 0: the current stage's again */
void mm6_crossover_guest_boss(int g)
{
    static const uint8_t idx[] = {16, 17, 18, 20, 21, 22, 23};
    int k = g >= 0 && g < MM6X_STAGES && s_ready[g] ? g : s_current;
    if (s_installed < 0 || k < 0) return;
    for (unsigned i = 0; i < sizeof idx; ++i) {
        cyc_mod_remove_prg_read_override(s_slot_off[idx[i]]);
        cyc_mod_set_prg_read_override(s_slot_off[idx[i]], s_slot_stock[idx[i]], s_slot_val[k][idx[i]]);
    }
}
int mm6_crossover_pages(int k) { return k >= 0 && k < MM6X_STAGES && mm6_crossover_stage_ready(k) ? s_pages[k] : 0; }
const uint8_t *mm6_crossover_mm2_prg(void) { return s_mm2; }
int mm6_crossover_mm2_current(void) { return s_current < 8 ? s_current : -1; }
int mm6_crossover_installed(void) { return s_installed >= 0; }
int mm6_crossover_stage_ready(int k) { return s_installed >= 0 && k >= 0 && k < MM6X_STAGES && s_ready[k]; }
int mm6_crossover_qa_stage(void) { return mm6_crossover_stage_ready(s_stage) ? s_stage : -1; }

/* The bytes of scroll config g: [flags][frame routine hi, lo: none or a door]
 * then [kind, CHR set 0, palette 0, (page | $80)] per exit, then 0. */
static unsigned cfg_write(uint8_t *c, const Cfg *g)
{
    unsigned at = 0;
    c[at++] = g->flags;
    c[at++] = g->door == 1 || g->door == 2 ? 0x84 : 0; c[at++] = g->door == 1 ? 0x80 : g->door == 2 ? 0x8E : 0;
    for (int e = 0; e < g->n; ++e) {
        c[at++] = g->kind[e]; c[at++] = 0; c[at++] = 0;
        if (g->dest[e] != 0xFF) c[at++] = (uint8_t)(g->dest[e] | 0x80);
    }
    c[at++] = 0;
    return at;
}
static int cfg_stock_id(const uint8_t *img, const Cfg *g, unsigned end)
{
    return g->door == 3 ? 0x0A                                  /* 3F:F943: init 3F:F946, the boss room */
         : g->door == 1 && !g->flags && !g->n ? 0x1A            /* 39:853D: locked + door A */
         : g->door == 2 && !g->flags && !g->n ? 0x0B            /* 39:848A: locked + door B */
         : g->door ? -1 : stock_config(img, g, end);
}
/* MM4 stage k's configs: stock ones where they match, else written into the
 * stage's own copy of the $39 tail under ids its list does not use (the free
 * ones first), with the stage's copy of the pointer tables (set_list_window). */
static int mm4_configs(uint8_t *img, int k, Stage *g)
{
    uint8_t *blk = img + M4_BLOCK(k), *ptr = blk + M4_PTRS, *tail = blk + M4_TAIL;
    memcpy(ptr, img + CFG_PTRS, 0x100);
    memset(tail, 0xFF, 0x60);
    int id_of[64]; uint8_t used[128] = {0};
    for (int i = 0; i < g->objects; ++i) { id_of[i] = cfg_stock_id(img, &g->cfg[i], 0x9FA0); if (id_of[i] >= 0) used[id_of[i]] = 1; }
    Cfg written[64]; int wid[64], nw = 0, cand = 0; unsigned at = 0;
    for (int i = 0; i < g->objects; ++i) {
        for (int w = 0; w < nw && id_of[i] < 0; ++w) if (!memcmp(&written[w], &g->cfg[i], sizeof(Cfg))) id_of[i] = wid[w];
        if (id_of[i] < 0) {
            uint8_t c[48];
            unsigned len = cfg_write(c, &g->cfg[i]);
            int id = -1;
            while (id < 0 && cand < (int)sizeof k_free_cfg + 127) {
                int t = cand < (int)sizeof k_free_cfg ? k_free_cfg[cand] : 127 - (cand - (int)sizeof k_free_cfg);
                ++cand;
                if (t > 0 && !used[t]) id = t;
            }
            if (id < 0 || at + len > 0x60) return 0;
            used[id] = 1;
            memcpy(tail + at, c, len);
            ptr[id] = (uint8_t)(0x9FA0 + at); ptr[0x80 + id] = (uint8_t)((0x9FA0 + at) >> 8);
            at += len;
            written[nw] = g->cfg[i]; wid[nw++] = id; id_of[i] = id;
        }
        g->list[3 + 2 * g->entries + g->cfg_at[i]] = (uint8_t)id_of[i];
    }
    return 1 + (int)at;
}

/* Converts every stage of the supplied games into the cartridge: TSA/map in
 * appended banks behind aliases, BG CHR, palettes, object lists and scroll
 * configs. Choosing a stage then substitutes MM6's stage 0 slot. Returns 0
 * (nothing applied) when no stage converts. */
static int install_all(void)
{
    static Stage st[MM6X_STAGES];
    char line[128]; s_report[0] = 0;
    size_t size = cyc_mod_copy_cart_payload(NULL, 0);
    uint8_t *img = malloc(size);
    if (!img || cyc_mod_copy_cart_payload(img, size) != size) { free(img); return 0; }
    /* MM2 enemies first: their type ids and sprite banks go into the image and
     * their list entries into each stage's object list. */
    int enemies = 0, weapons = 0;
    if (s_mm2 || s_mm3 || mm6_crossover_has_mm4() || mm6_crossover_has_mm5() || mm6_crossover_has_mm1()) {   /* MM4 / MM5: mm6_enemies.c reads mm6_crossover_mm4() / _mm5() */
        enemies = mm6_enemies_build(img, s_mm2, s_mm3);
        if (!enemies) fprintf(stderr, "[enemies] not installed\n");
    }
    if (s_mm2 || s_mm3 || mm6_crossover_has_mm4() || mm6_crossover_has_mm5() || mm6_crossover_has_mm1()) {   /* (mm6_weapons reads the MM4 / MM5 PRG itself) */
        weapons = mm6_weapons_build(img, s_mm2, s_mm3);
        if (!weapons) fprintf(stderr, "[weapons] not installed\n");
    }
    int any = 0;
    if (mm6_crossover_has_mm4() && !mm6x4_build()) fprintf(stderr, "[crossover] MM4 stages not analysed\n");
    if (mm6_crossover_has_mm5() && !mm6x5_build()) fprintf(stderr, "[crossover] MM5 stages not analysed\n");
    if (mm6_crossover_has_mm1() && !mm6x1_build()) fprintf(stderr, "[crossover] MM1 stages not analysed\n");
    if (!mm6_hub_build(img, size)) fprintf(stderr, "[crossover] rematch room not built\n");   /* [HUB] */
    for (int k = 0; k < MM6X_STAGES; ++k) {
        s_ready[k] = have_game(k) && (mm6x_is_hub(k) ? convert_hub(k, &st[k]) : convert_stage(k, &st[k]));
        if (have_game(k) && !s_ready[k]) {
            snprintf(line, sizeof line, "\n  %-6s does not fit MM6's format", k_names[k]);
            strncat(s_report, line, sizeof s_report - strlen(s_report) - 1);
        }
        any |= s_ready[k];
    }
    if (!any) { free(img); return 0; }

    unsigned tail = 0x9FA0, next_free = 0, list_addr = 0x95E0, list_at[MM6X_STAGES] = {0};
    Cfg written[sizeof k_free_cfg]; int written_id[sizeof k_free_cfg];
    for (int k = 0; k < MM6X_STAGES; ++k) {
        if (!s_ready[k]) continue;
        Stage *g = &st[k];
        const int j = k & 7;
        memcpy(img + tsa_bank(k) * 0x2000u, g->tsa, sizeof g->tsa);
        /* Door table read by 3E:D92E at $9B00-$9F00 + entry of the TSA bank ($6E):
         * entries $20-$23 door A open, $24-$27 door B open, $FF closed shutter. */
        for (int i = 0; i < 5; ++i) {
            uint8_t *row = img + tsa_bank(k) * 0x2000u + 0x1B00u + 0x100u * (unsigned)i;
            for (int e = 0x20; e < 0x28; ++e) row[e] = g->door_open[i];
            row[0xFF] = g->door_closed[i];
            for (int e = 0; e < 0xFF; ++e) if (g->is_sw[e]) row[e] = g->alt[i][e];
        }
        s_nsw[k] = g->nsw;
        memcpy(s_tsa_copy[k], img + tsa_bank(k) * 0x2000u, 0x2000);
        memcpy(img + (tsa_bank(k) + 1) * 0x2000u, g->map, sizeof g->map);
        /* BG CHR. MM2: stock banks $0B-$0E (no CHR set references them). MM3:
         * appended banks, read through page CHR_PAGE. CHR set $E0+k (37:8000,
         * free all-zero entries): 256 tiles to PPU $0000 from 4 KB page byte & $7F. */
        unsigned half = (unsigned)j & 1;
        uint8_t chr_byte;
        if (mm6x_is_hub(k)) {                           /* [HUB] the rematch room: 4 KB in MM6X_HUB_CHR, read through CHR_PAGE */
            memcpy(img + MM6X_HUB_CHR * 0x2000u, g->chr, 0x1000);
            chr_byte = (uint8_t)CHR_PAGE;
        } else if (mm6x_is_mm3x(k)) {                   /* [S3] MM3 endgame stage: 4 KB in MM6X_MM3X_CHR, read through CHR_PAGE */
            unsigned w = (unsigned)(k - MM6X_MM3X_FIRST);
            memcpy(img + (MM6X_MM3X_CHR + w / 2) * 0x2000u + (w & 1) * 0x1000u, g->chr, 0x1000);
            chr_byte = (uint8_t)CHR_PAGE;
        } else if (mm6x_is_mm4x(k)) {                   /* [S4] MM4 castle stage: 4 KB in MM6X_MM4X_CHR, read through CHR_PAGE */
            unsigned w = (unsigned)(k - MM6X_MM4X_FIRST);
            memcpy(img + (MM6X_MM4X_CHR + w / 2) * 0x2000u + (w & 1) * 0x1000u, g->chr, 0x1000);
            chr_byte = (uint8_t)CHR_PAGE;
        } else if (mm6x_is_wily2(k)) {                  /* MM2 Wily w: 4 KB in MM6X_WILY2_CHR, read through CHR_PAGE */
            unsigned w = (unsigned)(k - MM6X_WILY2_FIRST);
            memcpy(img + (MM6X_WILY2_CHR + w / 2) * 0x2000u + (w & 1) * 0x1000u, g->chr, 0x1000);
            chr_byte = (uint8_t)CHR_PAGE;
        } else if (mm6x_is_wily1(k)) {                  /* [S1] MM1 Wily w: 4 KB in MM6X_WILY1_CHR, read through CHR_PAGE */
            unsigned w = (unsigned)(k - MM6X_WILY1_FIRST);
            memcpy(img + (MM6X_WILY1_CHR + w / 2) * 0x2000u + (w & 1) * 0x1000u, g->chr, 0x1000);
            chr_byte = (uint8_t)CHR_PAGE;
        } else if (mm6x_is_mm5x(k)) {                   /* [S5] MM5 castle stage: 4 KB in MM6X_MM5X_CHR, read through CHR_PAGE */
            unsigned w = (unsigned)(k - MM6X_MM5X_FIRST);
            memcpy(img + (MM6X_MM5X_CHR + w / 2) * 0x2000u + (w & 1) * 0x1000u, g->chr, 0x1000);
            chr_byte = (uint8_t)CHR_PAGE;
        } else if (k >= 32) {                           /* MM1 (step 2): stage k - 32's 4 KB */
            memcpy(img + (MM6X_MM1_STCHR_FIRST + (unsigned)(k - 32) / 2) * 0x2000u + ((unsigned)(k - 32) & 1) * 0x1000u, g->chr, 0x1000);
            chr_byte = (uint8_t)CHR_PAGE;
        } else if (k < 8) {
            unsigned chr_bank = 0x0B + (unsigned)j / 2;
            memcpy(img + chr_bank * 0x2000u + half * 0x1000u, g->chr, 0x1000);
            chr_byte = (uint8_t)(chr_bank << 1 | half);
        } else if (k >= 24) {
            memcpy(img + (MM6X_MM5_STCHR_FIRST + (unsigned)j / 2) * 0x2000u + half * 0x1000u, g->chr, 0x1000);
            chr_byte = (uint8_t)CHR_PAGE;
        } else if (k >= 16) {
            memcpy(img + (MM6X_MM4_CHR_FIRST + (unsigned)j / 2) * 0x2000u + half * 0x1000u, g->chr, 0x1000);
            chr_byte = (uint8_t)CHR_PAGE;
        } else {
            memcpy(img + (MM6X_MM3_CHR_FIRST + (unsigned)j / 2) * 0x2000u + half * 0x1000u, g->chr, 0x1000);
            chr_byte = (uint8_t)CHR_PAGE;
        }
        /* (sets $FC-$FF are not free: MM5, MM1 and MM2 Wily stage j share MM4 stage j's $F0 + j, the same bytes) */
        uint8_t *set = mm6_at(img, 0x37, 0x8000 + (k < 24 ? 0xE0u + (unsigned)k : 0xF0u + (unsigned)mm6x_set_index(k)) * 4);
        set[0] = 0; set[1] = 0; set[2] = 0; set[3] = chr_byte;
        /* Palette in bank $37's free space at $8400 + 32k: [start 0][16 colors, last | $80]
         * (stock $8400-$91FF is unreferenced fill: palettes start at $9200). */
        uint8_t *pal = mm6_at(img, 0x37, 0x8400 + 32u * (unsigned)k);
        pal[0] = 0;
        for (int i = 0; i < 16; ++i) pal[1 + i] = (uint8_t)(g->palette[i] & 0x3F) | (i == 15 ? 0x80 : 0);
        {                                               /* mm6_enemies.c k_mm2_boss (MM1: 32-37, MM1 order) */
            /* Boss sprite palettes 2-3 as a palette set (3E:C9EF): start $19, $40 = put
             * colour 0 ($0F) first, $80 = last. */
            const uint8_t *bp = mm6_enemies_boss_palette(k);
            uint8_t *bset = pal + 17;
            bset[0] = 0x19; bset[1] = bp[0]; bset[2] = bp[1]; bset[3] = bp[2];
            bset[4] = (uint8_t)(0x40 | bp[3]); bset[5] = bp[4]; bset[6] = (uint8_t)(0x80 | bp[5]);
        }

        /* Scroll configs: a stock one when it matches, else one written into
         * bank $39's free tail ($9FA0-$9FFF) under an unreferenced id, shared
         * by every stage that needs the same (flags, exit, back). */
        int m4cfg = own_cfg(k) ? mm4_configs(img, k, g) : 0;
        if (own_cfg(k) && !m4cfg) { s_ready[k] = 0; snprintf(line, sizeof line, "\n  %-6s out of scroll config space", k_names[k]); strncat(s_report, line, sizeof s_report - strlen(s_report) - 1); continue; }
        for (int i = 0; i < g->objects && !own_cfg(k); ++i) {
            int id = cfg_stock_id(img, &g->cfg[i], 0x9FF0);
            for (unsigned w = 0; w < next_free && id < 0; ++w)
                if (!memcmp(&written[w], &g->cfg[i], sizeof(Cfg))) id = written_id[w];
            if (id < 0) {
                uint8_t c[48];
                unsigned at = cfg_write(c, &g->cfg[i]);
                if (next_free == sizeof k_free_cfg || tail + at > 0xA000) { free(img); snprintf(s_report, sizeof s_report, "out of scroll config space"); return 0; }
                memcpy(mm6_at(img, 0x39, tail), c, at);
                id = k_free_cfg[next_free];
                written[next_free] = g->cfg[i]; written_id[next_free++] = id;
                mm6_at(img, 0x39, 0x82EB)[id] = (uint8_t)tail; mm6_at(img, 0x39, 0x836B)[id] = (uint8_t)(tail >> 8);
                tail += at;
            }
            g->list[3 + 2 * g->entries + g->cfg_at[i]] = (uint8_t)id;
        }
        /* Object list: MM2 into bank $3A's free tail ($95E0-$9FFF); MM3 into an
         * appended bank, 1 KB per stage, read through the window (below). */
        if (!windowed(k)) {
            if (list_addr + (unsigned)g->list_len > 0xA000) { free(img); snprintf(s_report, sizeof s_report, "out of object list space"); return 0; }
            memcpy(mm6_at(img, 0x3A, list_addr), g->list, (size_t)g->list_len);
            list_at[k] = list_addr; list_addr += (unsigned)g->list_len;
        } else {
            s_list_src[k] = own_cfg(k) ? M4_BLOCK(k) : MM6X_MM3_LISTS * 0x2000u + 0x400u * (unsigned)j;
            if (own_cfg(k) && (unsigned)g->list_len > M4_PTRS) { s_ready[k] = 0; continue; }
            s_list_len[k] = (uint32_t)g->list_len;
            memcpy(img + s_list_src[k], g->list, (size_t)g->list_len);
        }
        snprintf(line, sizeof line, "\n  %-7s %2d pages, %3d 16x16, %3d 32x32, %2d scroll objects, %2d enemies/items", k_names[k], g->pages, g->n16, g->n32, g->objects, g->entries - g->objects);
        if (own_cfg(k)) { strncat(s_report, line, sizeof s_report - strlen(s_report) - 1); snprintf(line, sizeof line, ", configs %d/96 bytes", m4cfg - 1); }
        strncat(s_report, line, sizeof s_report - strlen(s_report) - 1);
    }
    /* The MM3 list window: after the MM2 lists, room for the longest list. */
    s_window = 0;
    for (int k = 8; k < MM6X_STAGES; ++k) {
        if (!s_ready[k]) continue;
        if (list_addr + s_list_len[k] > 0xA000) { free(img); snprintf(s_report, sizeof s_report, "out of object list window space"); return 0; }
        list_at[k] = list_addr;
        s_window = 0x3Au * 0x2000u + (list_addr & 0x1FFFu);
    }

    /* MM6's stage 0 slot (Blizzard Man) stays stock in the image. Choosing a
     * crossover stage substitutes these bytes through qualified PRG read
     * overrides (mm6_crossover_choose): stage tables 3E:DF21.. (loader 3E:DBD7),
     * palette id $15's pointer, stage 0's object list (3A:80BF..). */
    static const struct { uint8_t bank; uint16_t addr; } at[SLOT_BYTES] = {
        {0x3E, 0xDF21}, {0x3E, 0xDF31}, {0x3E, 0xDF41}, {0x3E, 0xDF51}, {0x3E, 0xDF61}, {0x3E, 0xDF71},
        {0x3E, 0xDF81}, {0x37, 0x9015}, {0x37, 0x9115}, {0x3A, 0x80BF}, {0x3A, 0x80CF}, {0x3A, 0x80DF},
        {0x3C, 0x8606}, {0x3C, 0x860E},                  /* boss intro text pointer (mm6_intro.c) */
        {0x3E, 0xD456}, {0x3E, 0xD488},                  /* door cells: opening / closing start Y (3E:D441) */
        {0x31, 0x9D43},                                  /* boss type made after the intro (31:98AA) */
        {0x37, 0x9064}, {0x37, 0x9164},                  /* palette set $64: the intro boss's colours */
        {0x3F, 0xF9B1},                                  /* victory: wait for player Y >= $B4 (MM6's floor) */
        {0x31, 0x9BAA}, {0x31, 0x9BAB}, {0x31, 0x9BAC}, {0x31, 0x9BAD},   /* intro drop: down probes (31:9BA2+8) */
        {0x3F, 0xF700},                                  /* weapon get: $0699 = F700[$51] (a stand-in, mm6_weapons.c) */
        {0x3D, 0xA944}, {0x3D, 0xA945}, {0x3D, 0xA946}, {0x3D, 0xA947},   /* weapon get: text list $60's 8 letters */
        {0x3D, 0xA948}, {0x3D, 0xA949}, {0x3D, 0xA94A}, {0x3D, 0xA94B},
        {0x3F, 0xE092},                                  /* teleport beam at x $80: first floor test at Y >= this */
        {0x3E, 0xDAFF},                                  /* tile type remap row of stage 0 (conveyors: 2) */
        {0x38, 0x8A51}, {0x38, 0x8A5E}, {0x38, 0x8A63},   /* conveyor push: left $FF.80 / right $00.80 */
        {0x3F, 0xFA3A},                                  /* boss room: auto-walk in until player x >= this ($40) */
        {0x3E, 0xDCBB}};                                 /* stage reload: closed door A redrawn from this Y (3E:DCBA, $EF set) */
    for (int i = 0; i < SLOT_BYTES; ++i) {
        s_slot_off[i] = (uint32_t)at[i].bank * 0x2000u + (at[i].addr & 0x1FFFu);
        s_slot_stock[i] = img[s_slot_off[i]];
    }
    /* Boss intro: MM2 boss sprite banks and text blocks (stock text when they do not fit). */
    uint16_t text_ptr[MM6X_STAGES] = {0};
    int intro = s_mm2 || s_mm3 || mm6_crossover_has_mm4() || mm6_crossover_has_mm5() || mm6_crossover_has_mm1() ? mm6_intro_build(img, s_mm2, s_mm3, mm6_crossover_mm4(), text_ptr) : 0;
    for (int k = 0; k < MM6X_STAGES; ++k) {
        if (!s_ready[k]) continue;
        unsigned pal_addr = 0x8400 + 32u * (unsigned)k;
        const uint8_t *stock = s_slot_stock;
        uint8_t *v = s_slot_val[k];
        memcpy(v, stock, SLOT_BYTES);                   /* MM3: MM6's boss room, intro and weapon get for now */
        if (!mm6x_is_wily2(k) && !mm6x_is_wily3(k) && !mm6x_is_break3(k) && !mm6x_is_mm4x(k) && !mm6x_is_wily1(k) && !mm6x_is_hub(k) && !mm6x_is_mm5x(k)) v[38] = boss_walk_x(k, st[k].door_top, stock[38]);   /* [S4] */   /* Wily: no boss room walk-in yet */
        if (v[38] != stock[38] && getenv("MM6X_LAYOUT")) fprintf(stderr, "[crossover] %s: boss walk-in stops at x $%02X\n", k_names[k], v[38]);
        if (k == METAL) { v[34] = 2; v[35] = 0x00; v[36] = 0x00; v[37] = 0x01; }   /* belts: -1.00 / +1.00 px/f */
        v[0] = (uint8_t)(tsa_alias(k) + 1); v[1] = 0x00; v[2] = 0xA0;   /* map bank -> $A000, map base */
        v[3] = tsa_alias(k); v[4] = 0x80; v[5] = 0x85;                  /* TSA bank -> $8000, 16x16 / 32x32 pages */
        v[6] = (uint8_t)(k < 24 ? 0xE0 + k : 0xF0 + mm6x_set_index(k));   /* stage CHR set */
        v[7] = (uint8_t)pal_addr; v[8] = (uint8_t)(pal_addr >> 8);
        v[9] = (uint8_t)list_at[k]; v[10] = (uint8_t)(list_at[k] >> 8); v[11] = (uint8_t)st[k].entries;
        v[14] = (uint8_t)(st[k].door_top + 0x30); v[15] = v[39] = (uint8_t)st[k].door_top;
        /* weapon get: MM6's buster stand-in, then weapon k + 1 (mm6_weapons.c) with its name
         * in the weapon-get font (A = $0B, '.' = $25, space 0) */
        uint8_t name[8] = {0};
        const char *wn = mm6x_is_wily2(k) || mm6x_is_mm3x(k) || mm6x_is_mm4x(k) || mm6x_is_wily1(k) || mm6x_is_mm5x(k) ? NULL : mm6_weapons_name(mm6_bosses_weapon(k));   /* [S4] */   /* MM4: weapons 23-30, MM5: 33-40 */
        for (int c = 0; c < 8 && wn && wn[c]; ++c)
            name[c] = wn[c] >= 'A' && wn[c] <= 'Z' ? (uint8_t)(0x0B + wn[c] - 'A') : wn[c] == '.' ? 0x25 : 0;
        v[24] = 0x00; memcpy(v + 25, name, 8);
        if (mm6x_is_hub(k)) {                           /* [HUB] the rematch room: no boss, intro or weapon get */
            v[33] = MM6_HUB_BEAM_Y;                         /* the beam lands on the corridor (row 8) */
            v[19] = 0x00;
            continue;
        }
        if (mm6x_is_wily2(k)) {                         /* MM2 Wily: no boss fight, intro or weapon get yet (stock slot) */
            v[33] = mm2_beam_start_y(k, 0, stock[33]);   /* restart pages: mm4_beam() */
            v[19] = 0x00;                               /* [B] fortress boss: teleport out where he stands */
            continue;
        }
        if (mm6x_is_mm4x(k)) {                          /* [S4] MM4 endgame: no MM6 boss room, intro or weapon get; */
            v[33] = mm6x4_beam_y(mm6x_mm4_stage(k), 0, mm4_floor);   /* the bosses are list objects (mm6_boss4x_stub.c) */
            v[19] = 0x00;                                   /* teleport out where he stands */
            continue;
        }
        if (mm6x_is_mm5x(k)) {                          /* [S5] MM5 Dark Man 1-4, Wily 1-4: no MM6 boss room, intro or weapon get */
            v[33] = mm6x5_beam_y(mm6x_mm5_stage(k), 0, mm5_floor);   /* (the bosses: the D5 / W5 steps) */
            v[19] = 0x00;                                   /* teleport out where he stands */
            continue;
        }
        if (mm6x_is_wily1(k)) {                         /* [S1] MM1 Wily 1-4: no MM6 boss room, intro or weapon get; */
            v[33] = mm6x1_beam_y(mm6x_mm1_stage(k), 0, mm1_floor);   /* the bosses are list objects (mm6_boss1x_stub.c) */
            v[19] = 0x00;                                   /* teleport out where he stands */
            continue;
        }
        if (mm6x_is_mm3x(k)) {                          /* [S3] MM3 endgame: MM6's boss room only for the Doc stages */
            v[33] = mm3_beam_start_y(k, 0);                 /* restart pages: mm4_beam() */
            v[19] = 0x00;                                   /* teleport out where he stands: no MM6 boss room on any */
            continue;                                       /* [D3] (the Doc stages: both Doc Robots are list objects, */
        }                                                   /* mm6_boss3d.c; no boss intro screen, as MM3) */
        if (k >= 32) {                                  /* MM1: MM1's intro (mm6_intro.c); the boss slot holds */
            v[33] = mm6x1_beam_y(mm6x_mm1_stage(k), 0, mm1_floor);   /* restart pages: mm4_beam() */
            if (intro && text_ptr[k]) { v[12] = (uint8_t)text_ptr[k]; v[13] = (uint8_t)(text_ptr[k] >> 8); }   /* mm6_intro.c */
            int boss1 = mm6_enemies_boss_slot_type(k), hx1, hy1;   /* the MM1 boss kind even before its AI */
            if (boss1 < 0) continue;                        /* (no AI: the body goes at once, the room stays empty) */
            mm6_enemies_boss_probe(k, &hx1, &hy1);
            v[16] = (uint8_t)boss1; v[17] = (uint8_t)(pal_addr + 17); v[18] = (uint8_t)((pal_addr + 17) >> 8);
            v[19] = 0x00;                                   /* teleport out where he stands */
            v[20] = (uint8_t)-hx1; v[21] = (uint8_t)(hy1 - 1); v[22] = (uint8_t)hx1; v[23] = (uint8_t)(hy1 - 1);
            continue;
        }
        if (k >= 24) {                                  /* MM5: MM6's boss room and intro (weapons 33-40: mm6_bosses.c) */
            v[33] = mm6x5_beam_y(mm6x_mm5_stage(k), 0, mm5_floor);   /* restart pages: mm4_beam() */
            v[34] = 2;                                      /* tile remap row 2: belts $7 / $5 at MM6's 0.5 px/f */
            if (intro && text_ptr[k]) { v[12] = (uint8_t)text_ptr[k]; v[13] = (uint8_t)(text_ptr[k] >> 8); }   /* mm6_intro.c */
            int boss5 = mm6_enemies_boss_type(k), hx5, hy5;   /* [F] MM5 Robot Master (mm6_boss5_*.c), as MM4 */
            if (boss5 < 0) continue;                        /* no AI yet: MM6's stock boss */
            mm6_enemies_boss_probe(k, &hx5, &hy5);
            v[16] = (uint8_t)boss5; v[17] = (uint8_t)(pal_addr + 17); v[18] = (uint8_t)((pal_addr + 17) >> 8);
            v[19] = 0x00;                                   /* teleport out where he stands */
            v[20] = (uint8_t)-hx5; v[21] = (uint8_t)(hy5 - 1); v[22] = (uint8_t)hx5; v[23] = (uint8_t)(hy5 - 1);
            continue;
        }
        if (k >= 16) {                                  /* MM4: MM6's boss room, intro and weapon get for now */
            v[33] = mm6x4_beam_y(k - 16, 0, mm4_floor);   /* restart pages: mm4_beam() */
            if (intro && text_ptr[k]) { v[12] = (uint8_t)text_ptr[k]; v[13] = (uint8_t)(text_ptr[k] >> 8); }   /* mm6_intro.c */
            int boss4 = mm6_enemies_boss_type(k), hx4, hy4;   /* MM4 Robot Master (mm6_boss4_*.c), as MM3 */
            if (boss4 < 0) continue;                        /* no AI yet: MM6's stock boss */
            mm6_enemies_boss_probe(k, &hx4, &hy4);
            v[16] = (uint8_t)boss4; v[17] = (uint8_t)(pal_addr + 17); v[18] = (uint8_t)((pal_addr + 17) >> 8);
            v[19] = 0x00;                                   /* teleport out where he stands */
            v[20] = (uint8_t)-hx4; v[21] = (uint8_t)(hy4 - 1); v[22] = (uint8_t)hx4; v[23] = (uint8_t)(hy4 - 1);
            continue;
        }
        if (k >= 8) {
            v[33] = mm3_beam_start_y(k, 0);   /* restart pages: mm4_beam() */
            if (intro && text_ptr[k]) { v[12] = (uint8_t)text_ptr[k]; v[13] = (uint8_t)(text_ptr[k] >> 8); }
            int boss = mm6_enemies_boss_type(k), hx, hy;
            if (boss < 0) continue;                         /* no AI yet: MM6's stock boss */
            mm6_enemies_boss_probe(k, &hx, &hy);
            v[16] = (uint8_t)boss; v[17] = (uint8_t)(pal_addr + 17); v[18] = (uint8_t)((pal_addr + 17) >> 8);
            v[19] = 0x00;                                   /* teleport out where he stands */
            v[20] = (uint8_t)-hx; v[21] = (uint8_t)(hy - 1); v[22] = (uint8_t)hx; v[23] = (uint8_t)(hy - 1);
            continue;
        }
        v[33] = mm2_beam_start_y(k, 0, stock[33]);    /* Bubble Man: a floor at Y $70 */
        int j = k, boss = mm6_enemies_boss_type(j);
        int hx = s_mm2[0x2C13E + j], hy = s_mm2[0x2C146 + j];  /* bank0B $813E/$8146 in the headerless PRG */
        if (intro && text_ptr[j]) { v[12] = (uint8_t)text_ptr[j]; v[13] = (uint8_t)(text_ptr[j] >> 8); }
        if (boss >= 0) { v[16] = (uint8_t)boss; v[17] = (uint8_t)(pal_addr + 17); v[18] = (uint8_t)((pal_addr + 17) >> 8); }
        v[19] = 0x00;                                   /* MM2 floors differ: no wait (walk skipped in mm6_bosses.c) */
        /* the intro lands at floor - (dy+1); MM2 stands the boss at floor - half_y
         * (boss_entrance_probe_x/y, bank0B $813E/$8146) */
        v[20] = (uint8_t)-hx; v[21] = (uint8_t)(hy - 1); v[22] = (uint8_t)hx; v[23] = (uint8_t)(hy - 1);
    }

    int ok = cyc_mod_apply_cart_data_payload(img, size);
    for (int k = 0; k < MM6X_STAGES && ok; ++k)        /* MM2 / MM3 Robot Masters: fixed aliases */
        if (s_ready[k] && !mm6x_alias_set(k))
            ok = cyc_mod_set_prg_alias(tsa_alias(k), tsa_bank(k)) && cyc_mod_set_prg_alias((uint8_t)(tsa_alias(k) + 1), tsa_bank(k) + 1);
    s_tsa_game = 0;
    if (ok) ok = tsa_game_aliases(mm6_crossover_has_mm4() ? 4 : mm6_crossover_has_mm5() ? 5 : 1);
    if (ok && intro && !mm6_intro_aliases()) fprintf(stderr, "[intro] bank aliases refused\n");
    if (ok && enemies && !mm6_enemies_aliases()) fprintf(stderr, "[enemies] bank aliases refused\n");
    if (ok && weapons && !mm6_weapons_aliases()) fprintf(stderr, "[weapons] bank aliases refused\n");
    free(img);
    snprintf(line, sizeof line, "\n  scroll configs: %u new, bank $39 tail %u/96 bytes; lists %u bytes%s",
             next_free, tail - 0x9FA0, list_addr - 0x95E0, ok ? "" : " (engine refused the patch)");
    strncat(s_report, line, sizeof s_report - strlen(s_report) - 1);
    return ok;
}

void mm6_shadow_stars_register(void);   /* mm6_enemies3_shadow.c: Hologran's star sprites */
void mm6_shadow_stars_enable(int on);
void mm6_title_register(void);         /* mm6_title.c: the NES REMIX title logo */
void mm6_title_enable(int on);
static void enable_modules(void)
{
    int mm2 = s_installed >= 0 && s_mm2 != NULL;
    mm6_intro_enable(s_installed >= 0 && (s_mm2 != NULL || s_mm3 != NULL || mm6_crossover_has_mm4() || mm6_crossover_has_mm5() || mm6_crossover_has_mm1()));
    mm6_enemies_enable(s_installed >= 0 && (s_mm2 != NULL || s_mm3 != NULL || mm6_crossover_has_mm4() || mm6_crossover_has_mm5() || mm6_crossover_has_mm1()));
    mm6_shadow_stars_enable(s_installed >= 0 && s_mm3 != NULL);
    mm6_bosses_enable(s_installed >= 0 && (s_mm2 != NULL || s_mm3 != NULL || mm6_crossover_has_mm4() || mm6_crossover_has_mm5() || mm6_crossover_has_mm1()));
    mm6_weapons_enable(s_installed >= 0 && (s_mm2 != NULL || s_mm3 != NULL || mm6_crossover_has_mm4() || mm6_crossover_has_mm5() || mm6_crossover_has_mm1()));
    mm6_save_enable(s_installed >= 0);
    mm6_title_enable(s_installed >= 0);
    mm6_scene3_enable(s_installed >= 0 && s_mm3 != NULL);   /* [C3] before scene2: shared hooks */
    mm6_scene4_enable(s_installed >= 0 && mm6_crossover_has_mm4());   /* [C4] before scene2: shared hooks */
    mm6_scene5_enable(s_installed >= 0 && mm6_crossover_has_mm5());   /* [C5] before scene2: shared hooks */
    mm6_scene1_enable(s_installed >= 0 && mm6_crossover_has_mm1());   /* [C1] before scene2: shared hooks */
    mm6_wily1_enable(s_installed >= 0 && mm6_crossover_has_mm1());   /* [S1] MM1's endgame flow */
    mm6_wily5_enable(s_installed >= 0 && mm6_crossover_has_mm5());   /* [S5] MM5's endgame flow */
    mm6_scene2_enable(mm2);
    mm6_wily2_enable(mm2);
    mm6_wily3_enable(s_installed >= 0 && s_mm3 != NULL);   /* [S3] MM3's endgame flow */
    mm6_wily4_enable(s_installed >= 0 && mm6_crossover_has_mm4());   /* [S4] MM4's endgame flow */
    mm6_hub_enable(s_installed >= 0 && mm6_crossover_stage_ready(MM6X_HUB));   /* [HUB] */
    mm6_boss3d_enable(s_installed >= 0 && s_mm3 != NULL);  /* [D3] Doc Robots' hooks */
    mm6_tanks_enable(s_installed >= 0);
    mm6_water_enable(s_installed >= 0);
    mm6_exit_enable(s_installed >= 0);
    mm6_music_enable(mm2, s_installed >= 0 && s_mm3 != NULL);
}

void mm6_crossover_power(void)
{
    if (s_expanded || cyc_mod_prg_size() != cyc_mod_prg_base_size()) {
        s_expanded = 1;
        if (s_installed >= 0) mm6_crossover_choose(mm6_crossover_qa_stage());   /* power cycle: back to the start choice */
        enable_modules();
        return;
    }
    if (s_stage >= 0 && !have_game(s_stage)) fprintf(stderr, "[crossover] --mm2-stage %s needs that game's ROM\n", k_names[s_stage]);
    if (cyc_mod_prg_base_size() != MM6X_STOCK_BANKS * 0x2000u) return;
    size_t len = (size_t)(MM6X_TOTAL_BANKS - MM6X_STOCK_BANKS) * 0x2000u;
    uint8_t *add = malloc(len);
    if (!add) return;
    memset(add, 0xff, len);
    if (s_mm2) memcpy(add + (MM6X_MM2_FIRST - MM6X_STOCK_BANKS) * 0x2000u, s_mm2, MM2_PRG_SIZE);
    if (s_mm3) memcpy(add + (MM6X_MM3_FIRST - MM6X_STOCK_BANKS) * 0x2000u, s_mm3, MM3_PRG_SIZE + MM3_CHR_SIZE);
    if (mm6_crossover_has_mm4()) memcpy(add + (MM6X_MM4_FIRST - MM6X_STOCK_BANKS) * 0x2000u, mm6_crossover_mm4(), MM6X_MM4_BANKS * 0x2000u);
    if (mm6_crossover_has_mm5()) memcpy(add + (MM6X_MM5_FIRST - MM6X_STOCK_BANKS) * 0x2000u, mm6_crossover_mm5(), MM5_PRG_SIZE + MM5_CHR_SIZE);
    if (mm6_crossover_has_mm1()) memcpy(add + (MM6X_MM1_FIRST - MM6X_STOCK_BANKS) * 0x2000u, mm6_crossover_mm1(), MM1_PRG_SIZE);
    s_expanded = cyc_mod_expand_prg(add, len);
    free(add);
    if (s_expanded)
        fprintf(stderr, "[crossover] cartridge PRG %zu KB -> %zu KB%s%s%s%s%s\n", cyc_mod_prg_base_size() / 1024,
                cyc_mod_prg_size() / 1024, s_mm2 ? " (Mega Man 2 data in banks 64-95)" : "", s_mm3 ? " (Mega Man 3 in banks 160-207)" : "",
                mm6_crossover_has_mm4() ? " (Mega Man 4 in banks 262-325)" : "", mm6_crossover_has_mm5() ? " (Mega Man 5 in banks 381-444)" : "",
                mm6_crossover_has_mm1() ? " (Mega Man 1 in banks 500-515)" : "");
    else { fprintf(stderr, "[crossover] PRG expansion refused by the engine\n"); return; }
    if ((s_mm2 || s_mm3 || mm6_crossover_has_mm4() || mm6_crossover_has_mm5() || mm6_crossover_has_mm1()) && s_installed < 0) {
        s_installed = install_all() ? 1 : -2;
        fprintf(stderr, "[crossover] stages converted:%s\n", s_report);
        if (s_installed >= 0 && s_stage >= 0 && mm6_crossover_choose(mm6_crossover_qa_stage()))
            fprintf(stderr, "[crossover] %s Man stage -> MM6 stage slot 0 (Blizzard Man)\n", k_names[s_stage]);
        if (s_installed >= 0 && s_dump[0]) {          /* QA: the patched PRG, for offline checks */
            size_t n = cyc_mod_copy_cart_payload(NULL, 0); uint8_t *b = malloc(n); FILE *f = fopen(s_dump, "wb");
            if (b && f && cyc_mod_copy_cart_payload(b, n) == n) fwrite(b, 1, cyc_mod_prg_size(), f);
            if (f) fclose(f);
            free(b);
        }
        if (s_installed < 0) fprintf(stderr, "[crossover] NOT installed\n");
        enable_modules();
    }
}

int mm6_crossover_json(char *out, size_t cap)
{
    return snprintf(out, cap, "\"prg_base\":%zu,\"prg_total\":%zu,\"banks\":%zu,\"mm2\":%s,\"mm3\":%s,\"mm4\":%s,\"mm5\":%s,\"mm1\":%s,\"stage\":\"%s\"",
                    cyc_mod_prg_base_size(), cyc_mod_prg_size(), cyc_mod_prg_size() / 0x2000u,
                    s_mm2 ? "true" : "false", s_mm3 ? "true" : "false", mm6_crossover_has_mm4() ? "true" : "false",
                    mm6_crossover_has_mm5() ? "true" : "false", mm6_crossover_has_mm1() ? "true" : "false", s_current >= 0 ? k_names[s_current] : "");
}

/* Savestate: which MM2 stage MM6's stage 0 slot reads (one byte, 0xFF = stock). */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < 1) return -1;
    out[0] = s_current < 0 ? 0xFF : (uint8_t)s_current;
    return 1;
}
static int ss_valid(const uint8_t *in, int len)
{
    if (!len) return 1;
    return in && len == 1 && (in[0] == 0xFF || mm6_crossover_stage_ready(in[0]));
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    return mm6_crossover_choose(!len || in[0] == 0xFF ? -1 : in[0]);
}
/* 3F:E0A2, the teleport beam's floor test ($11 bit 0: floor under the feet). MM6's beam falls
 * until it finds a floor; a Wily page with no floor under x $80 (Wily 6's shaft) would let it
 * fall forever. MM2's beam stops at its checkpoint's landing Y (chk_boss_entry_y, $BB00 + slot 3)
 * and the player falls from there, so from that Y on, with no floor left below the feet, the
 * test reports one. */
static int on_beam_floor(uint16_t addr)
{
    (void)addr;
    int k = s_current;
    if (cyc_mod_isolated() || k < 0 || !mm6x_is_wily2(k) || cyc_mod_peek(0x51) != 0 || cyc_mod_peek(0x04B4) != 0) return 0;
    int page = cyc_mod_peek(0x046F), x = cyc_mod_peek(0x0486), y = cyc_mod_peek(0x04CB);
    if (page >= s_pages[k] || y < mm2_at(mm2_bank(k), 0xBB00)[3]) return 0;
    for (int y16 = (y + 0x0B) >> 4; y16 < 15; ++y16)
        for (int x16 = (x - 7) >> 4; x16 <= (x + 7) >> 4; ++x16) {
            int t = cell_type(k, page, x16, y16);
            if (t > 0 && (t & 1)) return 0;                  /* a floor below: MM6's own landing */
        }
    cyc_mod_poke(0x11, (uint8_t)(cyc_mod_peek(0x11) | 1));
    return 0;
}

void mm6_crossover_register(void)
{
    nes_mod_register_savestate_hook("mm6.crossover", ss_get, ss_set);
    if (!nes_mod_register_function_entry_plugin("mm6.crossover.beam-floor", 0xE0A2, on_beam_floor) ||
        !nes_mod_set_function_hook_enabled("mm6.crossover.beam-floor", 1))
        fprintf(stderr, "[crossover] hook mm6.crossover.beam-floor not registered\n");
    mm6_intro_register();
    mm6_enemies_register();
    mm6_shadow_stars_register();
    mm6_bosses_register();
    mm6_weapons_register();
    mm6_save_register();
    mm6_options_register();
    mm6_title_register();
    mm6_wily2_register();
    mm6_wily3_register();                               /* [S3] */
    mm6_wily4_register();                               /* [S4] */
    mm6_wily1_register();                               /* [S1] */
    mm6_wily5_register();                               /* [S5] */
    mm6_hub_register();                                 /* [HUB] */
    mm6_boss3d_register();                              /* [D3] */
    b4w_bar_register();                                 /* [W4b] */
    b2w_alien_register();                               /* [A] */
    b2w_dragon_register();                              /* [B2] */
    b3w_holo_register();                                /* [W3a] Holograph's shots (mm6_boss3w_holograph.c) */
    b2w_lock_register();                                /* [M] */
    mm6_tanks_register();
    mm6_water_register();
    mm6_exit_register();
    mm6_music_register();
    mm6x4_register();
    mm6x5_register();
    mm6x1_register();
    mm6_set1_register();                                /* [H1] */
    nes_mod_register_savestate_validator("mm6.crossover", ss_valid);
}
