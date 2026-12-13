/* MM6 boss intro ("boss show", 3C:80C5) with a Mega Man 2 or 3 boss.
 *
 * MM6 draws the intro boss as object slot 0 from sprite bank `$0458` (an even
 * 8 KB bank mapped at $8000 with the next at $A000 while drawing). Each MM2
 * boss gets its own 16 KB bank pair in the appended banks, laid out in MM6's
 * animation format with framesets at the ids the ROM uses for stage 0
 * (F1FC[0] silhouette, F204[0] pose), so those shared tables stay stock.
 * Two hooks do what data cannot: at 3C:8147 select the bank and upload the
 * boss tiles (gfxsets can only read stock banks), at 3C:8185 set the colors.
 * The text block is data in bank $3D's free space; its pointer (3C:8606/860E)
 * is part of the per-choice read overrides in mm6_crossover.c.
 * MM3 bosses (crossover 8-15) get their own bank pairs too (their tiles come
 * from MM3's CHR-ROM). $3D has no room for 8 more text blocks, so each MM3
 * block sits at the end of its boss's bank pair and is read through a window
 * over the first MM2 block (cyc_mod_set_prg_read_redirect, set per choice).
 * MM4 bosses (crossover 16-23) work like MM3's: bank pairs 363-378 (aliases
 * $D0-$DF), tiles from MM4's PRG (CHR-RAM game: the intro's visual sets $18-$1F
 * upload the same PRG data as the boss room), text through the same window.
 * The pose is MM4's stage-select intro (sub $44+stage, phases 0-5, held on 5).
 * MM5 bosses (crossover 24-31): bank pairs 482-497 (MM6X_MM5_INTRO), sharing
 * the aliases $D0-$DF with MM4's: mm6_intro_choose points them at the chosen
 * game's pairs when the game changes (stage choice, savestate load). Tiles from
 * MM5's CHR-ROM (each boss's own 2 KB pair, by file offset), text through the
 * same window. The pose is MM5's stage-select one (sub $8DB3[stage], phases
 * 0..$8DBB[stage], held on the last; MM5_INTRO.md).
 * MM1 bosses (crossover 32-37, game index 4): bank pairs 544-555 (MM6X_MM1_INTRO),
 * sharing $D0-$DB with MM4's / MM5's (alias_game). Tiles from MM1's PRG (CHR-RAM game: the
 * boss room's sprite pages, by file offset), text through the same window. MM1 has no
 * intro screen: the pose is the fight-start one-shot anim ($ED91[stage], held on
 * pose_hold_anim_state; MM1_INTRO.md), the colours the boss room's 4 sprite palettes. */
#include "mm6_intro.h"
#include "mm6_intro_data.h"
#include "mm6_crossover.h"
#include "mm6_crossover5.h"
#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include <stdio.h>
#include <string.h>
/* MM2-MM5's 32 bosses (crossover stages 0-31) and MM1's 6 (32-37); the MM2 Wily stages
 * (38-43) have no intro */
#define INTRO_STAGES MM6X_WILY2_FIRST
#define GAMES 5                        /* index 0-3 MM2-MM5, 4 MM1 */
/* the bosses of game index g: first .. first + count - 1 */
static unsigned first_of(int g) { return (unsigned)mm6x_game_first(g == 4 ? 1 : g + 2); }
static unsigned count_of(int g) { return (unsigned)mm6x_game_count(g == 4 ? 1 : g + 2); }

/* ---- the text: edit freely ------------------------------------------------
 * MM2 has no official height/weight/ability stats; these are written for
 * this mod in MM6's style. Heat Man's energy follows his official profile
 * (Atomic Fire runs on compressed nuclear energy). Limits: numbers 0-999,
 * energy 13 characters, location 20, subtitle 19, name 12.
 * Characters: A-Z 0-9 space . - */
typedef struct { uint16_t height, weight, attack, defence, mobile; const char *energy, *location, *subtitle, *name; } IntroText;
static const IntroText k_text[INTRO_STAGES] = {
    {136, 110, 92, 75, 40, "ATOMIC ENERGY", "SCORCHING FURNACE", "MASTER OF HEAT", "HEATMAN"},
    {172, 220, 80, 90, 55, "WIND ENERGY", "CLOUD FORTRESS", "LORD OF THE TORNADO", "AIRMAN"},
    {186, 260, 70, 120, 30, "SUNLIGHT", "DEEP FOREST", "GUARDIAN OF NATURE", "WOODMAN"},
    {155, 120, 60, 50, 95, "HYDROPOWER", "SUNKEN WATERWAY", "MASTER OF BUBBLES", "BUBBLEMAN"},
    {160, 98, 85, 45, 150, "GASOLINE", "LASER TUNNELS", "LORD OF SPEED", "QUICKMAN"},
    {158, 125, 50, 60, 70, "LIGHT ENERGY", "CRYSTAL GALLERY", "MASTER OF TIME", "FLASHMAN"},
    {150, 105, 90, 55, 110, "ELECTRICITY", "CONVEYOR FACTORY", "MASTER OF BLADES", "METALMAN"},
    {165, 150, 99, 80, 65, "GUNPOWDER", "HIGHRISE PIPEWORKS", "MASTER OF BOMBS", "CRASHMAN"},
    /* MM3 (no official stats either) */
    {162, 140, 88, 70, 60, "ELECTRICITY", "NEEDLE CLIFFS", "MASTER OF SPIKES", "NEEDLEMAN"},
    {170, 130, 65, 75, 80, "MAGNETISM", "MAGNETIC TOWERS", "LORD OF MAGNETISM", "MAGNETMAN"},
    {175, 118, 80, 50, 90, "LIGHT ENERGY", "CRYSTAL CAVERN", "THE MIRROR TWINS", "GEMINIMAN"},
    {205, 420, 95, 130, 25, "HYDRAULICS", "IRON QUARRY", "THE IRON FIST", "HARDMAN"},
    {168, 110, 60, 55, 140, "KINETIC", "SPINNING GARDEN", "MASTER OF SPIN", "TOPMAN"},
    {160, 100, 70, 50, 85, "BIO ENERGY", "SERPENT JUNGLE", "LORD OF SERPENTS", "SNAKEMAN"},
    {185, 160, 90, 65, 70, "ELECTRICITY", "POWER PLANT", "LORD OF LIGHTNING", "SPARKMAN"},
    {150, 95, 85, 60, 160, "UNKNOWN", "NINJA HIDEOUT", "MASTER OF SHADOWS", "SHADOWMAN"},
    /* MM4 (no official stats either) */
    {165, 120, 70, 60, 85, "LIGHT ENERGY", "LIGHTHOUSE TOWER", "LORD OF LIGHT", "BRIGHTMAN"},
    {145, 135, 55, 70, 60, "RAIN WATER", "STORMY RESERVOIR", "MASTER OF RAIN", "TOADMAN"},
    {170, 210, 90, 95, 75, "GUNPOWDER", "DEEP MINESHAFT", "MASTER OF DRILLS", "DRILLMAN"},
    {162, 115, 85, 60, 120, "SOLAR ENERGY", "DESERT PYRAMID", "LORD OF THE SANDS", "PHARAOHMAN"},
    {168, 105, 80, 55, 130, "KINETIC", "SPACE SATELLITE", "MASTER OF RINGS", "RINGMAN"},
    {182, 240, 75, 100, 50, "SCRAP POWER", "JUNK YARD", "LORD OF RUBBISH", "DUSTMAN"},
    {178, 290, 85, 110, 70, "HYDROPOWER", "SUNKEN BATTLESHIP", "MASTER OF THE DEEP", "DIVEMAN"},
    {160, 110, 95, 120, 65, "DARK ENERGY", "BONE FORTRESS", "SHIELD OF SKULLS", "SKULLMAN"},
    /* MM5 (no official stats either) */
    {170, 150, 75, 70, 65, "GRAVITON", "GRAVITY LAB", "LORD OF GRAVITY", "GRAVITYMAN"},
    {164, 175, 70, 80, 60, "HYDROPOWER", "WATER PURIFIER", "MASTER OF WAVES", "WAVEMAN"},
    {198, 380, 85, 125, 30, "GEOTHERMAL", "STONE CASTLE", "THE LIVING BOULDER", "STONEMAN"},
    {172, 115, 65, 55, 135, "WIND ENERGY", "SKY TOWERS", "LORD OF THE SKIES", "GYROMAN"},
    {160, 105, 70, 90, 95, "STAR ENERGY", "SPACE STATION", "THE STAR SHIELD", "STARMAN"},
    {188, 330, 90, 95, 120, "COAL", "MOUNTAIN RAILWAY", "THE IRON HORSE", "CHARGEMAN"},
    {174, 230, 99, 85, 55, "GUNPOWDER", "JUNGLE ARSENAL", "MASTER OF ARMS", "NAPALMMAN"},
    {168, 140, 80, 65, 70, "CRYSTAL POWER", "CRYSTAL MINES", "SEER OF CRYSTALS", "CRYSTALMAN"},
    /* MM1 (no official stats either; DLN-003 to DLN-008, built for industrial work) */
    {155, 105, 85, 50, 90, "ELECTRICITY", "LOGGING FOREST", "MASTER OF BLADES", "CUTMAN"},
    {140, 95, 70, 65, 80, "ELECTRICITY", "FROZEN POLAR BASE", "LORD OF THE ICE", "ICEMAN"},
    {160, 130, 99, 60, 75, "GUNPOWDER", "BLASTING SITE", "MASTER OF BOMBS", "BOMBMAN"},
    {170, 140, 95, 70, 60, "COMBUSTION", "WASTE INCINERATOR", "LORD OF FLAMES", "FIREMAN"},
    {165, 110, 90, 55, 130, "ELECTRICITY", "POWER STATION", "LORD OF LIGHTNING", "ELECMAN"},
    {195, 380, 90, 130, 30, "HYDRAULICS", "CONSTRUCTION SITE", "THE IRON GIANT", "GUTSMAN"}};

/* physical: MM2 boss k 112+2k, 113+2k (96-111 are stage TSA/map); MM3 boss j 246+2j, 247+2j;
 * MM4 boss j 363+2j, 364+2j (MM6X_MM4_INTRO); MM5 boss j 482+2j, 483+2j (MM6X_MM5_INTRO).
 * MM1 boss j 544+2j, 545+2j (MM6X_MM1_INTRO).
 * MM4, MM5 and MM1 boss j share the aliases $D0+2j/$D1+2j (s_alias_game). */
#define GAME(k) ((k) < 8 ? 0 : (k) < 16 ? 1 : (k) < 24 ? 2 : (k) < 32 ? 3 : 4)
#define BANK_FIRST(k) ((k) < 8 ? 112u + 2u * (unsigned)(k) : (k) < 16 ? 246u + 2u * (unsigned)((k) - 8) \
                       : (k) < 24 ? MM6X_MM4_INTRO + 2u * (unsigned)((k) - 16) : (k) < 32 ? MM6X_MM5_INTRO + 2u * (unsigned)((k) - 24) \
                       : MM6X_MM1_INTRO + 2u * (unsigned)((k) - 32))
#define BANK_ALIAS(k) ((k) < 8 ? 0x50u + 2u * (unsigned)(k) : (k) < 16 ? 0xA0u + 2u * (unsigned)((k) - 8) \
                                : 0xD0u + 2u * (unsigned)((k) - first_of(GAME(k))))
#define TEXT3_AT     0xBF80u           /* an MM3/MM4 block in its own bank pair (CPU $8000-$BFFF view) */
#define TEXT_WINDOW  0xBB2Du           /* the MM3/MM4 block is read here (bank $3D, over the first MM2 block) */
#define TEXT_LEN     0x80u
#define TILE0 0xA0                     /* sprite tiles $A0-$FF, where MM6 loads its intro boss */
#define MAX_TILES 96

static const uint8_t *s_src[GAMES];    /* MM2 PRG / MM3 PRG+CHR / MM4 PRG / MM5 PRG+CHR / MM1 PRG, owned by the crossover */
static const uint32_t k_src_size[GAMES] = {0x40000u, 0x60000u, 0x80000u, 0x80000u, 0x20000u};
static uint32_t s_tiles[INTRO_STAGES][MAX_TILES];/* offsets into s_src of each boss's tiles, in tile-id order */
static int s_ntiles[INTRO_STAGES];
static int s_built[GAMES];             /* per game */
static int s_window;                   /* the MM3 text window is redirected */
static int s_alias_game;               /* game (2 MM4, 3 MM5, 4 MM1) whose pairs $D0-$DF point at; 0 none.
                                        * Host policy like the stage TSA aliases: re-chosen with the stage. */

static uint8_t font(char c)
{
    if (c >= 'A' && c <= 'Z') return (uint8_t)(0x0B + c - 'A');
    if (c >= '0' && c <= '9') return (uint8_t)(0x01 + c - '0');
    return c == '.' ? 0x25 : c == '-' ? 0x26 : 0x00;
}
/* one line: `pad` leading spaces, the text, the end byte */
static int put_line(uint8_t *out, int width, int centre, const char *s)
{
    int len = (int)strlen(s), n = 0;
    if (len > width) len = width;
    int pad = centre ? (width - len) / 2 : 0;
    for (int i = 0; i < pad; ++i) out[n++] = 0x00;
    for (int i = 0; i < len; ++i) out[n++] = font(s[i]);
    out[n++] = 0xFF;
    return n;
}
static int text_block(const IntroText *t, uint8_t *out)
{
    char num[8]; int n = 0;
    const uint16_t v[5] = {t->height, t->weight, t->attack, t->defence, t->mobile};
    for (int i = 0; i < 5; ++i) { snprintf(num, sizeof num, "%3u", v[i] % 1000u); n += put_line(out + n, 3, 0, num); }
    n += put_line(out + n, 13, 0, t->energy);
    n += put_line(out + n, 20, 1, t->location);
    n += put_line(out + n, 19, 1, t->subtitle);
    n += put_line(out + n, 12, 1, t->name);
    return n;
}

static uint8_t *bank_at(uint8_t *img, unsigned k, unsigned addr) { return img + BANK_FIRST(k) * 0x2000u + (addr - 0x8000u); }

/* One boss-show bank pair (16 KB, CPU $8000-$BFFF while drawing). */
static int build_bank(uint8_t *img, unsigned k, uint8_t silhouette_id, uint8_t pose_id)
{
    const Mm6IntroBoss *b = &k_intro_bosses[k];
    memset(bank_at(img, k, 0x8000), 0, 0x4000);
    unsigned at = 0x8800;
    #define PUT(v) (*bank_at(img, k, at++) = (uint8_t)(v))
    s_ntiles[k] = 0;
    for (unsigned f = 0; f < b->frames; ++f) {
        const Mm6IntroFrame *fr = &k_intro_frames[b->frame + f];
        if (!fr->sprites || fr->sprites > 64) return 0;
        /* coord list f: [dy, dx] per sprite (origin X $80, Y $78, as MM2's intro) */
        *bank_at(img, k, 0x8400 + f) = (uint8_t)at; *bank_at(img, k, 0x8500 + f) = (uint8_t)(at >> 8);
        for (unsigned i = 0; i < fr->sprites; ++i) { PUT(k_intro_sprites[fr->sprite + i].y); PUT(k_intro_sprites[fr->sprite + i].x); }
        /* sprite f: [count-1][coord id] then [tile, attr] per sprite */
        *bank_at(img, k, 0x8000 + f) = (uint8_t)at; *bank_at(img, k, 0x8200 + f) = (uint8_t)(at >> 8);
        PUT(fr->sprites - 1); PUT(f);
        for (unsigned i = 0; i < fr->sprites; ++i) {
            const Mm6IntroSprite *s = &k_intro_sprites[fr->sprite + i];
            uint32_t off = s->tile - 16u; int t = 0;
            while (t < s_ntiles[k] && s_tiles[k][t] != off) ++t;
            if (t == s_ntiles[k]) { if (t == MAX_TILES || off + 16 > k_src_size[GAME(k)]) return 0; s_tiles[k][s_ntiles[k]++] = off; }
            PUT(TILE0 + t); PUT(s->flags);
        }
    }
    /* framesets: [2*frames][sprite id, duration]... ; looping, so the held
     * last frame is repeated to outlast the intro (~300 frames). */
    unsigned fs = at;
    *bank_at(img, k, 0x8600 + silhouette_id) = (uint8_t)fs; *bank_at(img, k, 0x8700 + silhouette_id) = (uint8_t)(fs >> 8);
    PUT(2); PUT(0); PUT(255);                      /* silhouette: the first standing frame */
    fs = at;
    *bank_at(img, k, 0x8600 + pose_id) = (uint8_t)fs; *bank_at(img, k, 0x8700 + pose_id) = (uint8_t)(fs >> 8);
    unsigned n = b->frames + 1;
    PUT(2 * n);
    for (unsigned f = 0; f < b->frames; ++f) {
        unsigned d = k_intro_frames[b->frame + f].duration;
        if (f == 0) d = 20;                        /* MM2 waits here for its drop-in */
        PUT(f); PUT(d > 255 ? 255 : d);
    }
    PUT(b->frames - 1); PUT(255);
    #undef PUT
    return at <= (k < 8 ? 0xC000u : TEXT3_AT);
}

int mm6_intro_build(uint8_t *img, const uint8_t *mm2_prg, const uint8_t *mm3_rom, const uint8_t *mm4_prg,
                    uint16_t text_ptr[MM6X_STAGES])
{
    s_src[0] = mm2_prg; s_src[1] = mm3_rom; s_src[2] = mm4_prg; s_src[3] = mm6_crossover_mm5();
    s_src[4] = mm6_crossover_mm1();                     /* MM1 PRG (k_intro_bosses 32-37), or NULL */
    memset(s_built, 0, sizeof s_built); s_alias_game = 0;
    uint8_t silhouette = img[0x3F * 0x2000u + 0x11FC], pose = img[0x3F * 0x2000u + 0x1204];   /* F1FC[0], F204[0] */
    for (unsigned k = 0; k < INTRO_STAGES; ++k)
        if (s_src[GAME(k)] && !build_bank(img, k, silhouette, pose)) { fprintf(stderr, "[intro] %s does not fit\n", k_intro_bosses[k].name); s_src[GAME(k)] = NULL; }
    uint8_t block[INTRO_STAGES][128]; int len[INTRO_STAGES];
    for (int k = 0; k < INTRO_STAGES; ++k) len[k] = text_block(&k_text[k], block[k]);
    /* MM2: text blocks in bank $3D's free space (mapped at $A000 during the intro).
     * Two free runs (467 and 178 bytes): smallest blocks first into the first run. */
    if (s_src[0]) {
        static const struct { uint16_t from, to; } k_free[2] = {{0xBB2D, 0xBD00}, {0xBF4E, 0xC000}};
        int order[8];
        for (int k = 0; k < 8; ++k) order[k] = k;
        for (int i = 1; i < 8; ++i) for (int j = i; j > 0 && len[order[j]] < len[order[j - 1]]; --j) { int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t; }
        unsigned region = 0, at = k_free[0].from;
        for (int i = 0; i < 8; ++i) {
            int k = order[i];
            if (at + (unsigned)len[k] > k_free[region].to) { if (++region == 2) break; at = k_free[region].from; }
            if (at + (unsigned)len[k] > k_free[region].to) { region = 2; break; }
            memcpy(img + 0x3D * 0x2000u + (at - 0xA000u), block[k], (size_t)len[k]);
            text_ptr[k] = (uint16_t)at; at += (unsigned)len[k];
        }
        if (region == 2) fprintf(stderr, "[intro] text does not fit bank $3D's free space; shorten k_text\n");
        else s_built[0] = 1;
    }
    /* MM3, MM4, MM5 (MM1): each block at the end of its own bank pair, read through the window */
    for (int g = 1; g < GAMES; ++g) {
        if (!s_src[g]) continue;
        int fits = 1;
        for (unsigned k = first_of(g); k < first_of(g) + count_of(g); ++k)
            if (len[k] > (int)TEXT_LEN) { fprintf(stderr, "[intro] %s text too long\n", k_intro_bosses[k].name); fits = 0; }
        if (!fits) continue;
        for (unsigned k = first_of(g); k < first_of(g) + count_of(g); ++k) {
            memcpy(bank_at(img, k, TEXT3_AT), block[k], (size_t)len[k]);
            text_ptr[k] = TEXT_WINDOW;
        }
        s_built[g] = 1;
    }
    return s_built[0] || s_built[1] || s_built[2] || s_built[3] || s_built[4];
}

static int set_pair(unsigned k)
{
    return cyc_mod_set_prg_alias((uint8_t)BANK_ALIAS(k), BANK_FIRST(k)) &&
           cyc_mod_set_prg_alias((uint8_t)(BANK_ALIAS(k) + 1), BANK_FIRST(k) + 1);
}
/* $D0-$DF: MM4's (game 2), MM5's (game 3) or MM1's (game 4) bank pairs, only when that changes. */
static int alias_game(int g)
{
    if (g == s_alias_game || !s_built[g]) return 1;
    int ok = 1;
    for (unsigned k = first_of(g); k < first_of(g) + count_of(g) && ok; ++k) ok = set_pair(k);
    if (ok) s_alias_game = g;
    return ok;
}

int mm6_intro_aliases(void)
{
    int ok = s_built[0] || s_built[1] || s_built[2] || s_built[3] || s_built[4];
    for (unsigned k = 0; k < 16 && ok; ++k)
        if (s_built[GAME(k)]) ok = set_pair(k);
    s_alias_game = 0;
    if (ok) ok = alias_game(s_built[2] ? 2 : s_built[3] ? 3 : 4);
    return ok;
}

static int boss(void)
{
    int k = cyc_mod_peek(0x51) == 0 ? mm6x_doc3_rm(mm6_crossover_current()) : -1;   /* [S3] a Doc stage: its Robot Master's intro */
    return k >= 0 && k < INTRO_STAGES && s_built[GAME(k)] ? k : -1;
}

/* Per stage choice: the MM3-MM5 boss's text block through the window, or none;
 * an MM4 or MM5 boss also gets its game's sprite bank aliases. */
void mm6_intro_choose(int k)
{
    k = mm6x_doc3_rm(k);                              /* [S3] a Doc stage shows its Robot Master's intro */
    int on = k >= 8 && k < INTRO_STAGES && s_built[GAME(k)];
    if (on && k >= 16 && !alias_game(GAME(k))) fprintf(stderr, "[intro] bank aliases refused\n");
    if (!on && !s_window) return;
    s_window = on && cyc_mod_set_prg_read_redirect(0x3D * 0x2000u + (TEXT_WINDOW - 0xA000u), on ? TEXT_LEN : 0,
                                                    on ? BANK_FIRST(k) * 0x2000u + (TEXT3_AT - 0x8000u) : 0);
}

/* 3C:8147: slot 0's sprite bank was just set ($0458 = $24); the silhouette comes next. */
static int on_sprite(uint16_t addr)
{
    (void)addr;
    int k = boss();
    if (k < 0) return 0;
    cyc_mod_poke(0x0458, (uint8_t)BANK_ALIAS(k));
    for (int t = 0; t < s_ntiles[k]; ++t)
        for (int i = 0; i < 16; ++i) cyc_mod_chr_poke((uint16_t)(0x1000 + (TILE0 + t) * 16 + i), s_src[GAME(k)][s_tiles[k][t] + (uint32_t)i]);
    return 0;
}
/* 3C:8185: the boss palette set was loaded, the screen is dark; the fade-in follows. */
static int on_palette(uint16_t addr)
{
    (void)addr;
    int k = boss();
    if (k < 0) return 0;
    for (int p = 0; p < 4; ++p)
        for (int i = 1; i < 4; ++i) cyc_mod_poke((uint16_t)(0x370 + p * 4 + i), k_intro_bosses[k].pal[p][i]);
    cyc_mod_poke(0x46, 1);
    return 0;
}

void mm6_intro_enable(int on)
{
    on = on && (s_built[0] || s_built[1] || s_built[2] || s_built[3] || s_built[4]);
    nes_mod_set_function_hook_enabled("mm6.intro.sprite", on);
    nes_mod_set_function_hook_enabled("mm6.intro.palette", on);
}
void mm6_intro_register(void)
{
    nes_mod_register_function_entry_plugin("mm6.intro.sprite", 0x8147, on_sprite);
    nes_mod_register_function_entry_plugin("mm6.intro.palette", 0x8185, on_palette);
}
