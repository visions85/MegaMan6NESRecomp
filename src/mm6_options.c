/* OPTIONS on the title screen: the launcher's gameplay settings, changed in the game.
 *
 * The title menu (mm6_save.c) has an OPTIONS row; choosing it draws this screen over the title while
 * MM6's title loop keeps running underneath. Every title frame the loop's newly pressed buttons ($42)
 * come here (mm6_save.c's hook at 3E:CEB9 hands them over and clears them, so the title acts on none
 * of them) and the attract-demo timer is held.
 *
 * Three pages; the top row names the page ("< GAMEPLAY >" / "< VIDEO >" / "< CONTROLS >"): Left/Right/A
 * on it, or SELECT anywhere, turns the page.
 *   GAMEPLAY: the gameplay mod features and their options, as the launcher's Mods page has them:
 *     Proto Man, co-op, L/R weapons, no flicker, slowdown reduction.
 *   VIDEO: the window's display settings, as the runtime menu's Graphics rows and the launcher's
 *     Display page have them (screen mode, window size, integer scale, filter, CRT shader, VSync),
 *     crop left 8 px (blacks the left column MM1/MM2 stages show; not with widescreen), then
 *     widescreen and its aspect (a mod feature, kept with the picture settings).
 *   CONTROLS: button config for player 1 or 2: A, B, SELECT, START and the five game buttons (weapon
 *     L/R, buster, slide, tank), each with its keyboard key and controller button; A on a row listens
 *     for the next key or button (cyc_mod_input_capture: the window binds it, swapping with the action
 *     that had it, and saves config.ini, as the launcher's Controls page does), DEFAULTS restores the
 *     player's bindings. Directions stay as set in the launcher (the left stick always steers too).
 *     Controller buttons are drawn as 16x16 sprites in an 8-bit style: a PlayStation pad's cross,
 *     circle, square and triangle in their colours, L1/R1/L2/R2/L3/R3, and the D-pad; any other pad
 *     gets A/B/X/Y in the usual colours and LB/RB/LT/RT. Glyph tiles live in the sprite table at
 *     $1C00-$1FFF and use all four sprite palettes ($0370-$037F); both are copied and put back.
 * A change is queued and applied at the frame's end (mm6_options_frame_end from the host's
 * frame_end). A mod row goes through cyc_mod_change_selection: the same commit the launcher and the
 * runtime menu make, so the choice is saved for the next run, and the plugins are activated again
 * (they take effect at once). Online that is refused and the header says so. A display row goes
 * through cyc_mod_video_set / _set_shader: the window applies it before its next present and saves
 * config.ini; online play allows it. The screen then reads every value back, since the mod runtime
 * may change related ones (co-op turns Proto Man on; it requires it). A headless run has no window:
 * its display rows read "--". The shader list is the bundled presets (CMakeLists.txt); a shader
 * chosen in the launcher from elsewhere reads CUSTOM until changed. Where the renderer cannot draw
 * shaders (not OpenGL) the choice is saved for the next launch and the header says so.
 *
 * Drawing: the title's BG pattern table ($0000-$0FFF), nametable 0 (CIRAM $000-$3FF) and the BG half
 * of MM6's palette buffer ($0360-$036F, uploaded when $46 is set) are copied on opening and put back
 * on leaving. In between, tile $00 is blank and $01.. hold the letters the screen uses: MM6's menu
 * font (PRG bank $11 $9000 + 16 * tile, one plane: '0'-'9' $01-$0A, 'A'-'Z' $20-$39) plus four drawn
 * here ('-', ':', '/', '>'), in colour 2. Each row sits on an even nametable row, so it has its own
 * attribute quadrant: palette 0 normal, 1 the cursor's row, 2 the page name, 3 a row that does not
 * apply (its feature is off or missing). The title's sprites (its cursor at $04CD, the (R)) are moved off
 * screen: the hook runs after 3F:E1DD has filled the OAM buffer $0200 for the next NMI's DMA.
 *
 * State: savestate record "mm6.options" (empty while closed; open: the cursor row and the copies). */
#include "mm6_options.h"
#include "mm6_net.h"
#include "mm6_proto.h"   /* mm6_controls_prg */
#include "cyc_core.h"
#include "cyc_input.h"
#include "cyc_mod.h"
#include "cyc_widescreen.h"
#include <stdbool.h>
#include "mod_runtime.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))

enum { PAD_A = 0x80, PAD_B = 0x40, PAD_SELECT = 0x20, PAD_START = 0x10, PAD_UP = 0x08, PAD_DOWN = 0x04, PAD_LEFT = 0x02,
       PAD_RIGHT = 0x01 };
enum { SFX_CURSOR = 0x32, SFX_OK = 0x33, CURSOR_Y = 0x04CD, PAL_BUF = 0x0360, PAL_DIRTY = 0x46 };
enum { CHR_BYTES = 0x1000, NT_BYTES = 0x400, PAL_BYTES = 16, HEAD_ROW = 2, FIRST_ROW = 4, LABEL_COL = 3,
       VALUE_COL = 19, MSG_FRAMES = 120 };

#define PROTO "mega-man-6-usa.character.protoman"
#define VIDEO_SHADER 100   /* Row.video: the shader row (the others are CYC_MOD_VIDEO_*) */
#define MOD (-1)           /* Row.video: a mod row */
#define CTRL_PLAYER 200    /* Row.video: CONTROLS rows (fallback = the cyc_mod_input action) */
#define CTRL_BUTTON 201
#define CTRL_RESET 202
#define IS_CTRL(r) ((r)->video >= CTRL_PLAYER)
enum { PAGE_GAMEPLAY, PAGE_VIDEO, PAGE_CONTROLS, PAGES };
#define COOP "mega-man-6-usa.coop"

#define MAX_CHOICES 8
typedef struct {
    int page;
    const char *label;
    int sub;                  /* indented under the row above it (its feature's option) */
    int video;                /* MOD, a CYC_MOD_VIDEO_* setting or VIDEO_SHADER */
    const char *pkg, *feat;   /* mod rows */
    const char *opt;          /* NULL: the feature itself, OFF / ON */
    int count, fallback;      /* choices; the manifest default's index */
    const char *value[MAX_CHOICES], *name[MAX_CHOICES];
} Row;
#define G PAGE_GAMEPLAY, 
#define V PAGE_VIDEO, 
#define C PAGE_CONTROLS, 
#define BUTTON(label, action) {C label, 0, CTRL_BUTTON, NULL, NULL, NULL, 0, action, {0}, {0}}

static const Row k_rows[] = {
    {G "PROTO MAN", 0, MOD, PROTO, "protoman", NULL, 2, 0, {"0", "1"}, {"OFF", "ON"}},
    {G "START AS", 1, MOD, PROTO, "protoman", "start", 2, 1, {"megaman", "protoman"}, {"MEGA MAN", "PROTO MAN"}},
    {G "PLAYS LIKE", 1, MOD, PROTO, "protoman", "mode", 2, 0, {"protoman", "megaman"}, {"PROTO MAN", "MEGA MAN"}},
    {G "CO-OP", 0, MOD, COOP, "coop", NULL, 2, 0, {"0", "1"}, {"OFF", "ON"}},
    {G "VIEW", 1, MOD, COOP, "coop", "coop-view", 4, 0, {"shared", "split", "p1", "p2"},
     {"SHARED", "SPLIT", "PLAYER 1", "PLAYER 2"}},
    {G "PLAYER 1", 1, MOD, COOP, "coop", "player-one", 2, 0, {"megaman", "protoman"}, {"MEGA MAN", "PROTO MAN"}},
    {G "ROOM EXITS", 1, MOD, COOP, "coop", "wait-for-both", 2, 0, {"either", "both"}, {"EITHER LEADS", "WAIT FOR 2"}},
    {G "L/R WEAPONS", 0, MOD, "mega-man-6-usa.enhancement.weapons", "weapons", NULL, 2, 0, {"0", "1"}, {"OFF", "ON"}},
    {G "NO FLICKER", 0, MOD, "mega-man-6-usa.enhancement.noflicker", "noflicker", NULL, 2, 0, {"0", "1"}, {"OFF", "ON"}},
    {G "LESS SLOWDOWN", 0, MOD, "mega-man-6-usa.enhancement.slowdown", "slowdown", NULL, 2, 0, {"0", "1"}, {"OFF", "ON"}},
    {V "SCREEN", 0, CYC_MOD_VIDEO_FULLSCREEN, NULL, NULL, NULL, 3, 0, {0}, {"WINDOW", "FULLSCREEN", "EXCLUSIVE"}},
    {V "WINDOW SIZE", 1, CYC_MOD_VIDEO_WINDOW_SCALE, NULL, NULL, NULL, 8, 2, {0},
     {"1X", "2X", "3X", "4X", "5X", "6X", "7X", "8X"}},
    {V "INTEGER SCALE", 0, CYC_MOD_VIDEO_INTEGER_SCALE, NULL, NULL, NULL, 2, 1, {0}, {"OFF", "ON"}},
    {V "FILTER", 0, CYC_MOD_VIDEO_FILTER, NULL, NULL, NULL, 3, 0, {0}, {"NEAREST", "SMOOTH", "SHARP"}},
    /* value = the bundled preset's file (assets/shaders/, CMakeLists.txt); index count = CUSTOM */
    {V "CRT SHADER", 0, VIDEO_SHADER, NULL, NULL, NULL, 6, 0,
     {"", "CRT_Classic.glsl", "CRT_Curved.glsl", "CRT_Consumer_TV.glsl", "CRT_PVM.glsl", "Scanlines.glsl", NULL},
     {"OFF", "CLASSIC", "CURVED", "CONSUMER TV", "PVM", "SCANLINES", "CUSTOM"}},
    {V "VSYNC", 0, CYC_MOD_VIDEO_VSYNC, NULL, NULL, NULL, 2, 1, {0}, {"OFF", "ON"}},
    {V "CROP LEFT 8 PX", 0, CYC_MOD_VIDEO_CROP_LEFT, NULL, NULL, NULL, 2, 0, {0}, {"OFF", "ON"}},
    {V "WIDESCREEN", 0, MOD, CYC_WIDESCREEN_PACKAGE, CYC_WIDESCREEN_FEATURE, NULL, 2, 1, {"0", "1"}, {"OFF", "ON"}},
    {V "ASPECT", 1, MOD, CYC_WIDESCREEN_PACKAGE, CYC_WIDESCREEN_FEATURE, "aspect", 4, 0, {"fit", "16-9", "21-9", "32-9"},
     {"FIT", "16:9", "21:9", "32:9"}},
    {C "PLAYER", 0, CTRL_PLAYER, NULL, NULL, NULL, 2, 0, {0}, {"1", "2"}},
    BUTTON("A", 0), BUTTON("B", 1), BUTTON("SELECT", 2), BUTTON("START", 3),
    BUTTON("PREV WEAPON", 8), BUTTON("NEXT WEAPON", 9), BUTTON("BUSTER", 10), BUTTON("SLIDE", 11), BUTTON("USE TANK", 12),
    {C "DEFAULTS", 0, CTRL_RESET, NULL, NULL, NULL, 0, 0, {0}, {0}},
};
#undef G
#undef V
#undef C
#undef BUTTON
#define OPTION_ROWS ((int)(sizeof k_rows / sizeof k_rows[0]))
#define SHADER_DIR "assets/shaders/"
#define MAX_PAGE_ROWS 16

static const char *const k_pages[PAGES] = {"< GAMEPLAY >", "< VIDEO >", "< CONTROLS >"};
enum { MSG_NONE, MSG_ONLINE, MSG_FAILED, MSG_NEXT_LAUNCH, MSG_PRESS, MSG_DEFAULTS };
static const char *const k_messages[] = {"", "NOT CHANGED ONLINE", "NOT CHANGED", "SHADER: NEXT LAUNCH",
                                         "PRESS A KEY OR BUTTON", "DEFAULTS SET"};
enum { KEY_COL = 15, PAD_COL = 24, CAPTURE_FRAMES = 600, GLYPH_ROWS = 12 };
enum { SPR_TILE = 0xC0, SPR_CHR = 0x1000 + SPR_TILE * 16, SPR_BYTES = 0x40 * 16, SPR_PAL = 0x0370 };

/* A page's rows, as the cursor counts them: 0 the page name, 1.. its options, then EXIT. */
static int s_page_row[PAGES][MAX_PAGE_ROWS];   /* index into k_rows */
static int s_page_count[PAGES];                /* options on the page */
static int page_rows(int page) { return s_page_count[page] + 2; }

typedef struct {
    uint8_t open, page, row, msg, msg_timer;
    int8_t pending_row, pending_value;   /* a change for frame_end: k_rows index (-1: none) */
    uint8_t player;                      /* CONTROLS: 0 player 1, 1 player 2 */
    uint16_t capture;                    /* CONTROLS: frames left listening for a binding (0: not) */
    uint8_t reread;                      /* CONTROLS: redraw in this many frames (a reset lands) */
    uint8_t chr[CHR_BYTES], nt[NT_BYTES], pal[PAL_BYTES];
    uint8_t spr_chr[SPR_BYTES], spr_pal[PAL_BYTES];
    /* the save slot screen (mm6_options_show_slots): row 1-3 the slots, 4 BACK */
    uint8_t slots;                       /* 1 while the screen is the slot screen, not OPTIONS */
    uint8_t slot_continue, slot_used;    /* opened by CONTINUE; bit n-1: slot n has a save */
    uint8_t confirm;                     /* NEW GAME on a used slot: A again overwrites it */
    uint8_t taken;                       /* the slot chosen, for mm6_options_slot_taken (0 none) */
    char slot_text[3][24];
} State;
typedef struct { uint8_t y, x, tile, pal; } Glyph;   /* a 16x16 glyph on screen (4 sprites) */
static Glyph s_glyph[GLYPH_ROWS];
static int s_glyphs, s_glyphs_stale = 1;
static State S = {.pending_row = -1};
static int s_value[OPTION_ROWS];   /* each row's value index, read back from the mod runtime */
static uint8_t s_tile[128];        /* character -> tile ($00 blank) */
static int s_poke;                 /* load_font writes the glyphs (not when a savestate brings them) */

/* ---- values -------------------------------------------------------------- */
static void index_pages(void)
{
    if (s_page_count[0] || s_page_count[1]) return;
    for (int i = 0; i < OPTION_ROWS; ++i) {
        int p = k_rows[i].page;
        if (s_page_count[p] < MAX_PAGE_ROWS) s_page_row[p][s_page_count[p]++] = i;
    }
}
/* the cursor's row on the page -> k_rows index; -1 the page name, OPTION_ROWS EXIT */
static int row_index(int page, int row)
{
    if (row == 0) return -1;
    return row <= s_page_count[page] ? s_page_row[page][row - 1] : OPTION_ROWS;
}
static int feature_on(const Row *r)
{
    if (IS_CTRL(r)) return cyc_mod_input_family() >= 0;
    if (r->video == VIDEO_SHADER) return 1;
    if (r->video != MOD) return cyc_mod_video_get(r->video) >= 0;
    return nes_mod_feature_selected(r->pkg, r->feat) != 0;
}
static int present(const Row *r)
{
    if (IS_CTRL(r)) return cyc_mod_input_family() >= 0;
    if (r->video == VIDEO_SHADER) { char path[8]; return cyc_mod_video_shader(path, sizeof path); }
    if (r->video != MOD) return cyc_mod_video_get(r->video) >= 0;
    return nes_mod_feature_present(r->pkg, r->feat) != 0;
}
static const char *base_name(const char *path)
{
    const char *a = strrchr(path, '/'), *b = strrchr(path, '\\');
    if (b > a) a = b;
    return a ? a + 1 : path;
}
static void read_values(void)
{
    for (int i = 0; i < OPTION_ROWS; ++i) {
        const Row *r = &k_rows[i];
        if (IS_CTRL(r)) { s_value[i] = r->video == CTRL_PLAYER ? S.player : 0; continue; }
        if (r->video == VIDEO_SHADER) {
            char path[512];
            s_value[i] = r->count;   /* CUSTOM */
            if (!cyc_mod_video_shader(path, sizeof path) || !path[0]) { s_value[i] = 0; continue; }
            for (int k = 1; k < r->count; ++k) if (!strcmp(base_name(path), r->value[k])) s_value[i] = k;
            continue;
        }
        if (r->video != MOD) {
            int v = cyc_mod_video_get(r->video);
            if (r->video == CYC_MOD_VIDEO_WINDOW_SCALE) v -= 1;   /* 1X is index 0 */
            s_value[i] = v >= 0 && v < r->count ? v : r->fallback;
            continue;
        }
        if (!r->opt) { s_value[i] = feature_on(r); continue; }
        char v[32];
        s_value[i] = r->fallback;
        if (nes_mod_option_value(r->pkg, r->feat, r->opt, v, sizeof v))
            for (int k = 0; k < r->count; ++k) if (!strcmp(v, r->value[k])) s_value[i] = k;
    }
}
/* a row the cursor can stop on: its feature is in the catalog and (an option) switched on;
 * the window size only while windowed */
static int row_live(int i)
{
    if (i < 0 || i >= OPTION_ROWS) return 1;
    const Row *r = &k_rows[i];
    if (r->video == CYC_MOD_VIDEO_WINDOW_SCALE) return present(r) && cyc_mod_video_get(CYC_MOD_VIDEO_FULLSCREEN) == 0;
    /* the crop acts on the native-width picture only (cyc_sdl.c crop_left) */
    if (r->video == CYC_MOD_VIDEO_CROP_LEFT)
        return present(r) && !nes_mod_feature_selected(CYC_WIDESCREEN_PACKAGE, CYC_WIDESCREEN_FEATURE);
    return present(r) && (!r->opt || feature_on(r));
}

/* ---- drawing ------------------------------------------------------------- */
#define EXTRA_CHARS "-:/><+\\[];',.=`?"
static const uint8_t k_extra[][8] = {
    {0x00, 0x00, 0x00, 0x7C, 0x7C, 0x00, 0x00, 0x00},   /* - */
    {0x00, 0x30, 0x30, 0x00, 0x30, 0x30, 0x00, 0x00},   /* : */
    {0x06, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x60, 0x00},   /* / */
    {0x40, 0x60, 0x70, 0x78, 0x70, 0x60, 0x40, 0x00},   /* > */
    {0x04, 0x0C, 0x1C, 0x3C, 0x1C, 0x0C, 0x04, 0x00},   /* < */
    {0x00, 0x18, 0x18, 0x7E, 0x7E, 0x18, 0x18, 0x00},   /* + */
    {0x60, 0x60, 0x30, 0x18, 0x0C, 0x06, 0x06, 0x00},   /* \ */
    {0x3C, 0x30, 0x30, 0x30, 0x30, 0x30, 0x3C, 0x00},   /* [ */
    {0x3C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x3C, 0x00},   /* ] */
    {0x00, 0x30, 0x30, 0x00, 0x30, 0x30, 0x60, 0x00},   /* ; */
    {0x18, 0x18, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00},   /* ' */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x30, 0x60},   /* , */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x30, 0x00},   /* . */
    {0x00, 0x00, 0x7C, 0x00, 0x7C, 0x00, 0x00, 0x00},   /* = */
    {0x30, 0x18, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00},   /* ` */
    {0x3C, 0x66, 0x06, 0x0C, 0x18, 0x00, 0x18, 0x00},   /* ? */
};
static int glyph(char c, uint8_t g[8])
{
    int t = c >= '0' && c <= '9' ? 1 + c - '0' : c >= 'A' && c <= 'Z' ? 0x20 + c - 'A' : -1;
    if (t >= 0) { for (int y = 0; y < 8; ++y) g[y] = (uint8_t)mm6_controls_prg(0x11, 0x9000u + 16u * (unsigned)t + (unsigned)y); return 1; }
    const char *extra = strchr(EXTRA_CHARS, c);
    if (!c || !extra) return 0;
    memcpy(g, k_extra[extra - EXTRA_CHARS], 8);
    return 1;
}
static void poke_tile(int t, const uint8_t g[8])
{
    for (int y = 0; y < 8; ++y) {
        cyc_mod_chr_poke((uint16_t)(t * 16 + y), 0);              /* colour 2: plane 1 only */
        cyc_mod_chr_poke((uint16_t)(t * 16 + 8 + y), g[y]);
    }
}
static void add_chars(const char *s, int *next)
{
    for (; *s; ++s) {
        unsigned char c = (unsigned char)*s;
        uint8_t g[8];
        if (c >= 128 || s_tile[c] || c == ' ' || !glyph((char)c, g)) continue;
        s_tile[c] = (uint8_t)(*next)++;
        if (s_poke) poke_tile(s_tile[c], g);
    }
}
static void load_font(int poke)
{
    static const uint8_t blank[8] = {0};
    int next = 1;
    s_poke = poke;
    memset(s_tile, 0, sizeof s_tile);
    if (poke) poke_tile(0, blank);
    add_chars(">EXIT", &next);
    for (unsigned m = 0; m < sizeof k_messages / sizeof k_messages[0]; ++m) add_chars(k_messages[m], &next);
    for (int p = 0; p < PAGES; ++p) add_chars(k_pages[p], &next);
    for (int i = 0; i < OPTION_ROWS; ++i) {
        add_chars(k_rows[i].label, &next);
        for (int k = 0; k <= k_rows[i].count && k < MAX_CHOICES; ++k)
            if (k_rows[i].name[k]) add_chars(k_rows[i].name[k], &next);
    }
    add_chars("--", &next);
    add_chars("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789" EXTRA_CHARS, &next);   /* key names */
}
static void put_text(uint8_t *nt, int row, int col, const char *s)
{
    for (; *s && col < 32; ++s, ++col) nt[row * 32 + col] = (unsigned char)*s < 128 ? s_tile[(unsigned char)*s] : 0;
}
static void set_palette_row(uint8_t *nt, int row, int pal)
{
    for (int col = 0; col < 32; col += 2) {
        uint8_t *a = &nt[0x3C0 + (row / 4) * 8 + col / 4];
        int shift = ((row % 4) / 2) * 4 + ((col % 4) / 2) * 2;
        *a = (uint8_t)((*a & ~(3 << shift)) | (pal << shift));
    }
}
/* ---- controller glyphs (CONTROLS page) ------------------------------------- *
 * A 16x16 picture: '.' clear, 'b' the button's body, 'r' its rim (and a pill's text), 's' the symbol.
 * Sprite palettes: 0 cross / X, 1 circle / B, 2 square / Y, 3 triangle / A; colour 1 body, 2 rim,
 * 3 the symbol. */
enum { SDLB_A, SDLB_B, SDLB_X, SDLB_Y, SDLB_BACK, SDLB_GUIDE, SDLB_START, SDLB_LSTICK, SDLB_RSTICK, SDLB_LSHOULDER,
       SDLB_RSHOULDER, SDLB_UP, SDLB_DOWN, SDLB_LEFT, SDLB_RIGHT, SDLB_MISC1, SDLB_PADDLE1, SDLB_PADDLE2,
       SDLB_PADDLE3, SDLB_PADDLE4, SDLB_TOUCHPAD };   /* SDL_GameControllerButton (SDL2's stable values) */
enum { SDLA_LX, SDLA_LY, SDLA_RX, SDLA_RY, SDLA_LT, SDLA_RT };   /* SDL_GameControllerAxis */
static const char *const k_round[16] = {   /* 14x14, a clear line above and below between rows */
    "................", "......rrrr......", "....rrbbbbrr....", "...rbbbbbbbbr...", "..rbbbbbbbbbbr..",
    "..rbbbbbbbbbbr..", ".rbbbbbbbbbbbbr.", ".rbbbbbbbbbbbbr.", ".rbbbbbbbbbbbbr.", ".rbbbbbbbbbbbbr.",
    "..rbbbbbbbbbbr..", "..rbbbbbbbbbbr..", "...rbbbbbbbbr...", "....rrbbbbrr....", "......rrrr......",
    "................",
};
static const char *const k_pill[16] = {
    "................", "................", "................", "..rrrrrrrrrrrr..", ".rbbbbbbbbbbbbr.",
    "rbbbbbbbbbbbbbbr", "rbbbbbbbbbbbbbbr", "rbbbbbbbbbbbbbbr", "rbbbbbbbbbbbbbbr", "rbbbbbbbbbbbbbbr",
    "rbbbbbbbbbbbbbbr", ".rbbbbbbbbbbbbr.", "..rrrrrrrrrrrr..", "................", "................",
    "................",
};
/* the PlayStation face symbols, drawn over k_round (rows 2-13) */
static const char *const k_face[4][12] = {
    {"................", "................", "....ss....ss....", "....sss..sss....", ".....ssssss.....", "......ssss......",
     "......ssss......", ".....ssssss.....", "....sss..sss....", "....ss....ss....", "................", "................"},
    {"................", "......ssss......", "....ssssssss....", "....ss....ss....", "...ss......ss...", "...ss......ss...",
     "...ss......ss...", "...ss......ss...", "....ss....ss....", "....ssssssss....", "......ssss......", "................"},
    {"................", "................", "....ssssssss....", "....ssssssss....", "....ss....ss....", "....ss....ss....",
     "....ss....ss....", "....ss....ss....", "....ssssssss....", "....ssssssss....", "................", "................"},
    {"................", ".......ss.......", "......ssss......", "......s..s......", ".....ss..ss.....", ".....s....s.....",
     "....ss....ss....", "....s......s....", "...ssssssssss...", "...ssssssssss...", "................", "................"},
};
/* 3x5 letters for pills and sticks */
static const char k_tiny_chars[] = "LRBT123";
static const char *const k_tiny[][5] = {
    {"x..", "x..", "x..", "x..", "xxx"}, {"xx.", "x.x", "xx.", "x.x", "x.x"}, {"xx.", "x.x", "xx.", "x.x", "xx."},
    {"xxx", ".x.", ".x.", ".x.", ".x."}, {".x.", "xx.", ".x.", ".x.", "xxx"}, {"xx.", "..x", ".x.", "x..", "xxx"},
    {"xx.", "..x", ".x.", "..x", "xx."},
};
enum { GLYPH_FACE, GLYPH_LETTER, GLYPH_PILL, GLYPH_STICK, GLYPH_DPAD };
typedef struct { int kind, arg, pal; const char *text; } GlyphSpec;

static void glyph_pixels(const GlyphSpec *g, uint8_t px[16][16])
{
    const char *const *base = g->kind == GLYPH_PILL ? k_pill : k_round;
    memset(px, 0, 256);
    if (g->kind == GLYPH_DPAD) {   /* the plus, its arm g->arg (0 up 1 down 2 left 3 right) lit */
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x) {
#define IN_PLUS(X, Y) (((X) >= 5 && (X) <= 10 && (Y) >= 0 && (Y) <= 15) || ((Y) >= 5 && (Y) <= 10 && (X) >= 0 && (X) <= 15))
                if (!IN_PLUS(x, y)) continue;
                int edge = !IN_PLUS(x - 1, y) || !IN_PLUS(x + 1, y) || !IN_PLUS(x, y - 1) || !IN_PLUS(x, y + 1);
                int lit = (g->arg == 0 && y >= 1 && y <= 4) || (g->arg == 1 && y >= 11 && y <= 14) ||
                          (g->arg == 2 && x >= 1 && x <= 4) || (g->arg == 3 && x >= 11 && x <= 14);
                px[y][x] = edge ? 2 : lit && x >= 6 && x <= 9 ? 3 : lit && y >= 6 && y <= 9 ? 3 : 1;
#undef IN_PLUS
            }
        return;
    }
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) px[y][x] = base[y][x] == 'b' ? 1 : base[y][x] == 'r' ? 2 : 0;
    if (g->kind == GLYPH_FACE)
        for (int y = 0; y < 12; ++y)
            for (int x = 0; x < 16; ++x) if (k_face[g->arg][y][x] == 's') px[y + 2][x] = 3;
    if (g->kind == GLYPH_LETTER) {   /* the menu font's letter, centred */
        uint8_t f[8];
        if (glyph(g->text[0], f))
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 8; ++x) if (f[y] & (0x80 >> x)) px[y + 4][x + 5] = 3;
    }
    if (g->kind == GLYPH_PILL || g->kind == GLYPH_STICK)   /* two 3x5 letters in the rim colour */
        for (int c = 0; c < 2 && g->text[c]; ++c) {
            const char *k = strchr(k_tiny_chars, g->text[c]);
            if (!k) continue;
            for (int y = 0; y < 5; ++y)
                for (int x = 0; x < 3; ++x)
                    if (k_tiny[k - k_tiny_chars][y][x] == 'x') px[y + (g->kind == GLYPH_PILL ? 5 : 6)][x + 4 + 5 * c] = 2;
        }
}
static void poke_glyph(int tile, const GlyphSpec *g)
{
    uint8_t px[16][16];
    glyph_pixels(g, px);
    for (int t = 0; t < 4; ++t) {   /* top left, top right, bottom left, bottom right */
        int ox = (t & 1) * 8, oy = (t >> 1) * 8;
        for (int y = 0; y < 8; ++y) {
            uint8_t lo = 0, hi = 0;
            for (int x = 0; x < 8; ++x) {
                lo |= (uint8_t)((px[oy + y][ox + x] & 1) << (7 - x));
                hi |= (uint8_t)((px[oy + y][ox + x] >> 1) << (7 - x));
            }
            cyc_mod_chr_poke((uint16_t)(0x1000 + (tile + t) * 16 + y), lo);
            cyc_mod_chr_poke((uint16_t)(0x1000 + (tile + t) * 16 + 8 + y), hi);
        }
    }
}
/* A controller binding as a glyph (1) or as text (0, in out). */
static int pad_glyph(int pad, int family, GlyphSpec *g, char *out, size_t cap)
{
    int ps = CYC_PAD_FAMILY_IS_PS(family);
    static const char *const k_letter[4] = {"A", "B", "X", "Y"};
    static const int k_letter_pal[4] = {3, 1, 0, 2};          /* green, red, blue, yellow */
    memset(g, 0, sizeof *g);
    out[0] = 0;
    if (!pad) { snprintf(out, cap, "--"); return 0; }
    if (CYC_PAD_IS_BUTTON(pad)) {
        int b = pad - 1;
        if (b <= SDLB_Y) {
            if (ps) *g = (GlyphSpec){GLYPH_FACE, b, b, NULL};   /* cross circle square triangle */
            else *g = (GlyphSpec){GLYPH_LETTER, 0, k_letter_pal[b], k_letter[b]};
            return 1;
        }
        if (b >= SDLB_UP && b <= SDLB_RIGHT) { *g = (GlyphSpec){GLYPH_DPAD, b - SDLB_UP, 0, NULL}; return 1; }
        if (b == SDLB_LSHOULDER || b == SDLB_RSHOULDER) {
            *g = (GlyphSpec){GLYPH_PILL, 0, 0, b == SDLB_LSHOULDER ? (ps ? "L1" : "LB") : (ps ? "R1" : "RB")};
            return 1;
        }
        if (b == SDLB_LSTICK || b == SDLB_RSTICK) { *g = (GlyphSpec){GLYPH_STICK, 0, 0, b == SDLB_LSTICK ? "L3" : "R3"}; return 1; }
        const char *name = b == SDLB_BACK ? (family == CYC_PAD_FAMILY_PS5 ? "CREATE" : family == CYC_PAD_FAMILY_PS4 ? "SHARE" : ps ? "SELECT" : "BACK")
                         : b == SDLB_START ? (ps && family != CYC_PAD_FAMILY_PS3 ? "OPTIONS" : "START")
                         : b == SDLB_GUIDE ? (ps ? "PS" : "GUIDE") : b == SDLB_TOUCHPAD ? "TOUCHPAD"
                         : b == SDLB_MISC1 ? (ps ? "MIC" : "SHARE") : b >= SDLB_PADDLE1 && b <= SDLB_PADDLE4 ? "PADDLE" : "?";
        snprintf(out, cap, "%s", name);
        if (b >= SDLB_PADDLE1 && b <= SDLB_PADDLE4) snprintf(out, cap, "PADDLE%d", b - SDLB_PADDLE1 + 1);
        return 0;
    }
    if (CYC_PAD_IS_AXIS(pad)) {
        int axis = (pad - 100) / 2, pos = (pad - 100) & 1;
        if (axis == SDLA_LT || axis == SDLA_RT) {
            *g = (GlyphSpec){GLYPH_PILL, 0, 0, axis == SDLA_LT ? (ps ? "L2" : "LT") : (ps ? "R2" : "RT")};
            return 1;
        }
        snprintf(out, cap, "%s %s", axis <= SDLA_LY ? "LS" : "RS",
                 axis == SDLA_LX || axis == SDLA_RX ? (pos ? "RIGHT" : "LEFT") : (pos ? "DOWN" : "UP"));
        return 0;
    }
    snprintf(out, cap, "COMBO");   /* several buttons held together: the launcher shows them */
    return 0;
}
/* A key's name in the screen's letters: upper case, LEFT/RIGHT/KEYPAD shortened, nine at most. */
static void key_text(int key, char *out, size_t cap)
{
    char name[64];
    if (!key || !cyc_mod_input_key_name(key, name, sizeof name) || !name[0] || !strcmp(name, "None")) {
        snprintf(out, cap, "--");
        return;
    }
    static const struct { const char *from, *to; } k_short[] = {
        {"Left ", "L"}, {"Right ", "R"}, {"Keypad ", "KP "}, {"Backspace", "BACKSPC"}, {"CapsLock", "CAPS"},
    };
    char buf[64] = "";
    const char *src = name;
    for (unsigned i = 0; i < sizeof k_short / sizeof k_short[0]; ++i) {
        size_t n = strlen(k_short[i].from);
        if (!strncmp(src, k_short[i].from, n)) { snprintf(buf, sizeof buf, "%s%s", k_short[i].to, src + n); src = buf; break; }
    }
    size_t n = 0;
    for (; *src && n + 1 < cap && n < 9; ++src, ++n) {
        char c = *src >= 'a' && *src <= 'z' ? (char)(*src - 32) : *src;
        uint8_t g[8];
        out[n] = c == ' ' || glyph(c, g) ? c : '?';
    }
    out[n] = 0;
}
static void set_sprite_palette(void)
{
    int ps = CYC_PAD_FAMILY_IS_PS(cyc_mod_input_family());
    /* body dark grey, rim light grey, symbol: PlayStation blue / red / pink / green,
     * other pads X blue / B red / Y yellow / A green */
    const uint8_t sym[4] = {0x21, 0x16, (uint8_t)(ps ? 0x24 : 0x28), 0x2A};
    for (int p = 0; p < 4; ++p) {
        const uint8_t c[4] = {0x0F, 0x2D, 0x3D, sym[p]};
        for (int k = 0; k < 4; ++k) if (R(SPR_PAL + 4 * p + k) != c[k]) { W(SPR_PAL + 4 * p + k, c[k]); W(PAL_DIRTY, 1); }
    }
}
/* the glyph sprites, after 3F:E1DD's OAM fill (which this screen hides) */
static void show_glyphs(void)
{
    for (int i = 0; i < s_glyphs; ++i) {
        const Glyph *g = &s_glyph[i];
        for (int t = 0; t < 4; ++t) {
            unsigned o = 0x0200 + 16u * (unsigned)i + 4u * (unsigned)t;
            W(o, g->y - 1 + (t >> 1) * 8);
            W(o + 1, g->tile + t);
            W(o + 2, g->pal);
            W(o + 3, g->x + (t & 1) * 8);
        }
    }
}

enum { SLOT_ROW0 = 7, SLOT_STEP = 4, SLOT_LABEL = 6, SLOT_TEXT = 15, SLOT_BACK = 4 };
static int slot_live(int row) { return row == SLOT_BACK || !S.slot_continue || (S.slot_used >> (row - 1) & 1); }
static void draw_slots(void)
{
    uint8_t nt[NT_BYTES] = {0};
    char head[32];
    if (S.confirm) snprintf(head, sizeof head, "OVERWRITE SLOT %d? PRESS A", S.row);
    else snprintf(head, sizeof head, "%s", S.slot_continue ? "CONTINUE" : "NEW GAME");
    put_text(nt, HEAD_ROW + 1, (32 - (int)strlen(head)) / 2, head);
    set_palette_row(nt, HEAD_ROW + 1, 2);
    for (int n = 1; n <= SLOT_BACK; ++n) {
        int row = SLOT_ROW0 + SLOT_STEP * (n - 1);
        if (n == SLOT_BACK) put_text(nt, row, SLOT_LABEL, "BACK");
        else {
            char label[8];
            snprintf(label, sizeof label, "SLOT %d", n);
            put_text(nt, row, SLOT_LABEL, label);
            put_text(nt, row, SLOT_TEXT, S.slot_text[n - 1]);
        }
        if (n == S.row) put_text(nt, row, SLOT_LABEL - 2, ">");
        set_palette_row(nt, row, n == S.row ? 1 : slot_live(n) ? 0 : 3);
    }
    cyc_mod_ciram_upload(0, nt, sizeof nt);
}
static void draw(void)
{
    if (S.slots) { draw_slots(); return; }
    uint8_t nt[NT_BYTES] = {0};
    const char *head = S.capture ? k_messages[MSG_PRESS] : S.msg_timer ? k_messages[S.msg] : k_pages[S.page];
    int family = cyc_mod_input_family();
    put_text(nt, HEAD_ROW, (32 - (int)strlen(head)) / 2, head);
    set_palette_row(nt, HEAD_ROW, S.row == 0 ? 1 : 2);
    s_glyphs = 0;
    s_glyphs_stale = 0;
    if (S.page == PAGE_CONTROLS) set_sprite_palette();
    for (int n = 1; n < page_rows(S.page); ++n) {
        int i = row_index(S.page, n), row = FIRST_ROW + 2 * (n - 1);
        if (i == OPTION_ROWS) put_text(nt, row, LABEL_COL, "EXIT");
        else if (k_rows[i].video == CTRL_BUTTON) {
            const Row *r = &k_rows[i];
            int key = 0, pad = 0;
            char text[24];
            GlyphSpec g;
            put_text(nt, row, LABEL_COL, r->label);
            if (!present(r)) { put_text(nt, row, KEY_COL, "--"); put_text(nt, row, PAD_COL, "--"); }
            else if (S.capture && n == S.row) { put_text(nt, row, KEY_COL, "?"); put_text(nt, row, PAD_COL, "?"); }
            else {
                cyc_mod_input_binding(S.player, r->fallback, &key, &pad);
                key_text(key, text, sizeof text);
                put_text(nt, row, KEY_COL, text);
                if (pad_glyph(pad, family, &g, text, sizeof text) && s_glyphs < GLYPH_ROWS) {
                    Glyph *o = &s_glyph[s_glyphs];
                    o->tile = (uint8_t)(SPR_TILE + 4 * s_glyphs);
                    o->x = PAD_COL * 8;
                    o->y = (uint8_t)(row * 8 - 4);
                    o->pal = (uint8_t)g.pal;
                    poke_glyph(o->tile, &g);
                    ++s_glyphs;
                } else put_text(nt, row, PAD_COL, text);
            }
        } else {
            const Row *r = &k_rows[i];
            put_text(nt, row, LABEL_COL + (r->sub ? 2 : 0), r->label);
            if (r->video != CTRL_RESET)
                put_text(nt, row, r->video == CTRL_PLAYER ? KEY_COL : VALUE_COL, present(r) ? r->name[s_value[i]] : "--");
        }
        if (n == S.row) put_text(nt, row, LABEL_COL - 2, ">");
        set_palette_row(nt, row, n == S.row ? 1 : row_live(i) ? 0 : 3);
    }
    cyc_mod_ciram_upload(0, nt, sizeof nt);
}
static void set_palette(void)
{
    static const uint8_t pal[PAL_BYTES] = {0x0F, 0x0F, 0x30, 0x0F,    /* rows */
                                           0x0F, 0x0F, 0x28, 0x0F,    /* the cursor's row */
                                           0x0F, 0x0F, 0x21, 0x0F,    /* header */
                                           0x0F, 0x0F, 0x00, 0x0F};   /* rows that do not apply */
    for (int i = 0; i < PAL_BYTES; ++i) W(PAL_BUF + i, pal[i]);
    W(PAL_DIRTY, 1);
}

/* ---- open / close -------------------------------------------------------- */
int mm6_options_open(void) { return S.open; }
static int copy_title(void)
{
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len), *ci;
    if (!chr || len < SPR_CHR + SPR_BYTES) { fprintf(stderr, "[options] no CHR RAM to draw in\n"); return 0; }
    memcpy(S.chr, chr, CHR_BYTES);
    memcpy(S.spr_chr, chr + SPR_CHR, SPR_BYTES);
    ci = cyc_ppu_ciram(&len);
    if (!ci || len < NT_BYTES) return 0;
    memcpy(S.nt, ci, NT_BYTES);
    for (int i = 0; i < PAL_BYTES; ++i) S.pal[i] = R(PAL_BUF + i);
    for (int i = 0; i < PAL_BYTES; ++i) S.spr_pal[i] = R(SPR_PAL + i);
    return 1;
}
void mm6_options_show(void)
{
    if (!copy_title()) return;
    index_pages();
    S.open = 1; S.slots = 0; S.page = PAGE_GAMEPLAY; S.row = 1; S.msg_timer = 0; S.pending_row = -1;
    S.capture = 0; S.reread = 0;
    read_values();
    load_font(1);
    set_palette();
    draw();
}
void mm6_options_show_slots(int from_continue, const char *const text[3], unsigned used, int row)
{
    if (!copy_title()) return;
    index_pages();
    S.open = 1; S.slots = 1; S.slot_continue = (uint8_t)(from_continue != 0); S.slot_used = (uint8_t)(used & 7);
    S.confirm = 0; S.taken = 0; S.row = (uint8_t)(row >= 1 && row <= 3 ? row : 1);
    S.msg_timer = 0; S.pending_row = -1; S.capture = 0; S.reread = 0;
    for (int i = 0; i < 3; ++i) snprintf(S.slot_text[i], sizeof S.slot_text[i], "%s", text[i] ? text[i] : "");
    if (!slot_live(S.row)) S.row = SLOT_BACK;
    load_font(1);
    set_palette();
    draw();
}
int mm6_options_slot_taken(void)
{
    int n = S.taken;
    S.taken = 0;
    return n;
}
static void close_screen(void)
{
    if (S.capture) cyc_mod_input_capture_cancel();
    S.capture = 0;
    for (int i = 0; i < CHR_BYTES; ++i) cyc_mod_chr_poke((uint16_t)i, S.chr[i]);
    for (int i = 0; i < SPR_BYTES; ++i) cyc_mod_chr_poke((uint16_t)(SPR_CHR + i), S.spr_chr[i]);
    cyc_mod_ciram_upload(0, S.nt, NT_BYTES);
    for (int i = 0; i < PAL_BYTES; ++i) W(PAL_BUF + i, S.pal[i]);
    for (int i = 0; i < PAL_BYTES; ++i) W(SPR_PAL + i, S.spr_pal[i]);
    s_glyphs = 0;
    W(PAL_DIRTY, 1);
    S.open = 0; S.slots = 0; S.confirm = 0; S.pending_row = -1;
}

/* ---- input --------------------------------------------------------------- */
static void move(int step)
{
    int row = S.row, rows = page_rows(S.page);
    for (int n = 0; n < rows; ++n) {
        row = (row + step + rows) % rows;
        if (row_live(row_index(S.page, row))) break;
    }
    S.row = (uint8_t)row;
}
static void turn_page(int step)
{
    S.page = (uint8_t)((S.page + step + PAGES) % PAGES);
    if (S.row) { S.row = 0; move(1); }   /* the page's first live option (the page name if none) */
}
/* the slot screen: Up/Down move (past CONTINUE's empty slots), A / START take a slot (NEW GAME on a used
 * one asks first: A again), BACK or B returns to the title */
static void slot_frame(uint8_t pressed)
{
    if (pressed & PAD_B || (pressed & (PAD_A | PAD_START) && S.row == SLOT_BACK)) {
        W(0x00DC, SFX_OK);
        close_screen();
        return;
    }
    if (pressed & (PAD_UP | PAD_DOWN)) {
        int row = S.row;
        for (int n = 0; n < SLOT_BACK; ++n) {
            row = (row - 1 + (pressed & PAD_UP ? SLOT_BACK - 1 : 1)) % SLOT_BACK + 1;
            if (slot_live(row)) break;
        }
        S.row = (uint8_t)row; S.confirm = 0;
        W(0x00DC, SFX_CURSOR);
        draw();
    } else if (pressed & (PAD_A | PAD_START)) {
        if (!S.slot_continue && (S.slot_used >> (S.row - 1) & 1) && !S.confirm) {
            S.confirm = 1;
            W(0x00DC, SFX_CURSOR);
            draw();
            return;
        }
        int n = S.row;
        W(0x00DC, SFX_OK);
        close_screen();
        S.taken = (uint8_t)n;
    }
}
void mm6_options_title_frame(uint8_t pressed)
{
    if (!S.open) return;
    W(0x05F6, 0x40); W(0x05DF, 6);              /* hold the attract demo (3E:CE87 counts these down) */
    W(CURSOR_Y, 0xF8);                          /* the title's cursor sprite off screen */
    for (int i = 0; i < 64; ++i) W(0x0200 + 4 * i, 0xF8);   /* and every sprite 3F:E1DD just drew (the (R)) */
    if (S.slots) { slot_frame(pressed); return; }
    int redraw = 0, i = row_index(S.page, S.row);
    if (S.msg_timer && !--S.msg_timer) redraw = 1;
    if (S.page == PAGE_CONTROLS) {
        if (s_glyphs_stale) redraw = 1;                          /* a savestate brought the screen */
        if (S.reread && !--S.reread) redraw = 1;                 /* a reset has landed */
        if (!S.capture && !(R(0xF3) & 63)) redraw = 1;           /* now and then: a pad plugged in or out */
        if (S.capture) {
            int got = cyc_mod_input_capture_poll();
            if (got != 0) {                                      /* bound, or cancelled: the input is up again */
                S.capture = 0;
                W(0x00DC, got > 0 ? SFX_OK : SFX_CURSOR);
                draw();
                show_glyphs();
                return;
            }
            if (S.capture > 1) --S.capture;
            if (S.capture == 1) cyc_mod_input_capture_cancel();   /* time is up: stop listening, wait for the window */
            pressed = 0;
        }
    }
    if (S.pending_row >= 0) pressed = 0;       /* a change is on its way: wait for it */
    if (pressed & (PAD_B | PAD_START) || (pressed & PAD_A && i == OPTION_ROWS)) {
        W(0x00DC, SFX_OK);
        close_screen();
        return;
    }
    if (pressed & PAD_SELECT || (i < 0 && pressed & (PAD_LEFT | PAD_RIGHT | PAD_A))) {
        turn_page(pressed & PAD_LEFT ? -1 : 1);
        S.msg_timer = 0;
        W(0x00DC, SFX_CURSOR);
        redraw = 1;
    } else if (pressed & (PAD_UP | PAD_DOWN)) { move(pressed & PAD_UP ? -1 : 1); W(0x00DC, SFX_CURSOR); redraw = 1; }
    else if (i >= 0 && i < OPTION_ROWS && IS_CTRL(&k_rows[i]) && row_live(i)) {
        const Row *r = &k_rows[i];
        if (r->video == CTRL_PLAYER && pressed & (PAD_LEFT | PAD_RIGHT | PAD_A)) {
            S.player ^= 1;
            read_values();
            W(0x00DC, SFX_CURSOR);
            redraw = 1;
        } else if (r->video == CTRL_BUTTON && pressed & PAD_A) {
            if (cyc_mod_input_capture(S.player, r->fallback)) S.capture = CAPTURE_FRAMES;
            else { S.msg = MSG_FAILED; S.msg_timer = MSG_FRAMES; }
            S.msg_timer = S.capture ? 0 : S.msg_timer;
            W(0x00DC, SFX_OK);
            redraw = 1;
        } else if (r->video == CTRL_RESET && pressed & PAD_A) {
            int ok = cyc_mod_input_reset(S.player);
            S.msg = ok ? MSG_DEFAULTS : MSG_FAILED; S.msg_timer = MSG_FRAMES;
            S.reread = 3;
            W(0x00DC, SFX_OK);
            redraw = 1;
        }
    }
    else if (pressed & (PAD_LEFT | PAD_RIGHT | PAD_A) && i >= 0 && i < OPTION_ROWS && row_live(i)) {
        const Row *r = &k_rows[i];
        int v = s_value[i] >= r->count ? 0 : s_value[i];   /* from CUSTOM: the first preset either way */
        if (s_value[i] < r->count) v = (v + (pressed & PAD_LEFT ? r->count - 1 : 1)) % r->count;
        S.pending_row = (int8_t)i;
        S.pending_value = (int8_t)v;
        W(0x00DC, SFX_CURSOR);
    }
    if (redraw) draw();
    if (S.page == PAGE_CONTROLS) show_glyphs();
}
static int apply_video(const Row *r, int v)
{
    if (r->video != VIDEO_SHADER)
        return cyc_mod_video_set(r->video, r->video == CYC_MOD_VIDEO_WINDOW_SCALE ? v + 1 : v) ? MSG_NONE : MSG_FAILED;
    char path[128];
    bool live = false;
    snprintf(path, sizeof path, "%s%s", r->value[v][0] ? SHADER_DIR : "", r->value[v]);
    if (!cyc_mod_video_set_shader(path, &live)) return MSG_FAILED;
    return live ? MSG_NONE : MSG_NEXT_LAUNCH;
}
void mm6_options_frame_end(void)
{
    if (!S.open || S.slots || S.pending_row < 0) return;
    const Row *r = &k_rows[S.pending_row];
    int msg = MSG_NONE;
    if (r->video != MOD) msg = apply_video(r, S.pending_value);
    else {
        char err[256];
        int locked = mm6_net_locked();
        if (locked || !cyc_mod_change_selection(r->pkg, r->feat, r->opt, r->value[S.pending_value], err, sizeof err)) {
            if (!locked) fprintf(stderr, "[options] %s: %s\n", r->label, err);
            msg = locked ? MSG_ONLINE : MSG_FAILED;
        }
    }
    if (msg != MSG_NONE) { S.msg = (uint8_t)msg; S.msg_timer = MSG_FRAMES; }
    S.pending_row = -1;
    read_values();
    if (!row_live(row_index(S.page, S.row))) move(-1);
    draw();
}

/* ---- savestate ----------------------------------------------------------- */
#define SS_BODY (CHR_BYTES + NT_BYTES + PAL_BYTES)
#define SS_V3 (4 + SS_BODY + SPR_BYTES + PAL_BYTES)
#define SS_SLOTS (4 + 3 * 24)   /* version 4 adds: slots, slot_continue, slot_used, confirm, the three texts */
#define SS_V4 (SS_V3 + SS_SLOTS)
static int ss_get(uint8_t *out, int cap)
{
    if (!S.open) return 0;
    if (cap < SS_V4) return -1;
    out[0] = 4; out[1] = S.row; out[2] = S.page; out[3] = S.player;
    memcpy(out + 4, S.chr, CHR_BYTES);
    memcpy(out + 4 + CHR_BYTES, S.nt, NT_BYTES);
    memcpy(out + 4 + CHR_BYTES + NT_BYTES, S.pal, PAL_BYTES);
    memcpy(out + 4 + SS_BODY, S.spr_chr, SPR_BYTES);
    memcpy(out + 4 + SS_BODY + SPR_BYTES, S.spr_pal, PAL_BYTES);
    uint8_t *o = out + SS_V3;
    o[0] = S.slots; o[1] = S.slot_continue; o[2] = S.slot_used; o[3] = S.confirm;
    memcpy(o + 4, S.slot_text, 3 * 24);
    return SS_V4;
}
/* version 1 (one page, row 0 the first option): 2 header bytes; version 2: row, page (no CONTROLS);
 * version 3: row, page, player, then the sprite table's glyph tiles and the sprite palette */
static int ss_header(const uint8_t *in, int len)
{
    if (!in) return 0;
    if (len == 2 + SS_BODY && in[0] == 1) return 2;
    if (len == 3 + SS_BODY && in[0] == 2 && in[2] < PAGE_CONTROLS) return 3;
    if (len == SS_V3 && in[0] == 3 && in[2] < PAGES && in[3] < 2) return 4;
    if (len == SS_V4 && in[0] == 4 && in[2] < PAGES && in[3] < 2 && in[SS_V3] <= 1 && in[SS_V3 + 1] <= 1 && in[SS_V3 + 3] <= 1) return 5;
    return 0;
}
static int ss_valid(const uint8_t *in, int len)
{
    index_pages();
    int h = len ? ss_header(in, len) : 0;
    if (!len) return 1;
    if (!h) return 0;
    if (h == 5 && in[SS_V3]) return in[1] >= 1 && in[1] <= SLOT_BACK;
    return h == 2 ? in[1] < OPTION_ROWS + 1 : in[1] < page_rows(in[2]);
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (S.capture) cyc_mod_input_capture_cancel();
    S.open = len ? 1 : 0; S.msg_timer = 0; S.pending_row = -1; S.capture = 0; S.reread = 0;
    s_glyphs = 0;
    s_glyphs_stale = 1;
    if (!len) return 1;
    int h = ss_header(in, len);
    S.page = h >= 3 ? in[2] : PAGE_GAMEPLAY;
    S.row = h >= 3 ? in[1] : 1;      /* a version-1 state reopens on the first option */
    S.player = h >= 4 ? in[3] : 0;
    S.slots = 0; S.confirm = 0; S.taken = 0;
    if (h == 5) {
        const uint8_t *o = in + SS_V3;
        S.slots = o[0]; S.slot_continue = o[1]; S.slot_used = o[2] & 7; S.confirm = o[3];
        memcpy(S.slot_text, o + 4, 3 * 24);
        for (int i = 0; i < 3; ++i) S.slot_text[i][23] = 0;
        h = 4;   /* the rest as version 3 */
    }
    memcpy(S.chr, in + h, CHR_BYTES);
    memcpy(S.nt, in + h + CHR_BYTES, NT_BYTES);
    memcpy(S.pal, in + h + CHR_BYTES + NT_BYTES, PAL_BYTES);
    if (h >= 4) {
        memcpy(S.spr_chr, in + h + SS_BODY, SPR_BYTES);
        memcpy(S.spr_pal, in + h + SS_BODY + SPR_BYTES, PAL_BYTES);
    } else {   /* older states never drew glyphs: the table and palette are the title's own */
        size_t clen = 0;
        const uint8_t *chr = cyc_chr_ram(&clen);
        if (chr && clen >= SPR_CHR + SPR_BYTES) memcpy(S.spr_chr, chr + SPR_CHR, SPR_BYTES);
        for (int i = 0; i < PAL_BYTES; ++i) S.spr_pal[i] = R(SPR_PAL + i);
    }
    read_values();
    load_font(0);     /* the state's CHR already holds the glyphs: only the table */
    return 1;
}
void mm6_options_register(void)
{
    nes_mod_register_savestate_hook("mm6.options", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.options", ss_valid);
}
