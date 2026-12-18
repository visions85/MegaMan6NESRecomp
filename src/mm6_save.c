/* Progress saves (replace MM6's passwords, which are gone; mm6_save.h).
 *
 * MM6's whole password is 5 bytes of RAM: $0692-$0695 (Robot Masters beaten,
 * Beat parts, the Energy Balancer: the bits 3F:F3CC decodes) and $0696 (the
 * password variant). A save holds those, the E-tank count $06A1 (which a
 * password cannot keep) and the crossover bosses beaten (mm6_bosses.c, which
 * also gives the MM2 weapons): MM2 bits 0-7, MM3 bits 8-15, MM4 bits 16-23,
 * MM5 bits 24-31, MM1 bits 32-37, the MM5 Beat letter plates picked up and
 * MM1's Magnet Beam (mm6_weapons.c).
 *
 *   3F:F2B4  the password screen (after a boss, after a game over): write the save
 *   3E:CEB3  the title menu, every frame: NEW GAME, or CONTINUE over NEW GAME when a save exists; OPTIONS last
 *   3E:CEB9  the title menu's input, every frame: its cursor, and the OPTIONS screen (mm6_options.c)
 *   3F:F2C2  password entry (the title's CONTINUE): load the save instead; never the stock entry
 *   3F:F473  the password's dots (after a boss, after a game over): none, and the grid drawn over
 *   3E:CD24  new game set-up (after the title): GAME START clears the MM2 progress
 *   3E:CD41  first stage select after a load: the E-tanks back ($CD3A cleared them)
 *
 * File: "MM6X", 1 version byte, the 13 bytes (5 password, E-tanks, the 32-bit
 * beaten mask low byte first, the MM5 letters, W-tanks, M-tanks), a checksum byte.
 * Written atomically. Tanks of each kind load clamped to 4.
 * Version 7 then adds the placed tanks collected (mm6_tanks.c): a count byte
 * and that many 16-bit keys, low byte first, before the checksum.
 * Version 8 inserts the MM1 byte after the M-tanks (file byte 18, before the
 * count): bits 0-5 MM1 bosses 32-37 beaten, bit 7 the Magnet Beam picked up.
 * Version 9 inserts the Wily byte after it (file byte 19, mm6_wily2.c): bits 0-2 the MM2 Wily
 * stage reached (0-5), bit 7 the castle cleared.
 * Version 10 adds two bytes after it (file bytes 20-21): the Wily 5 capsules done (mm6_wily2.c's hub
 * mask) and the MM6 fortress stage reached ($51 8-15 or 0, mm6_exit.c), kept for EXIT STAGE.
 * Version 11 adds four bytes after them (file bytes 22-25): MM6 Wily 3's capsules done as left by EXIT STAGE
 * ($0348-$034B, mm6_exit.c).
 * [S3] Version 12 adds three bytes after them (file bytes 26-28, mm6_wily3.c): MM3's endgame bosses beaten
 * (bits 0-3 the Doc stages 44-47, bit 4 Break Man 48: mm6_bosses.c bits 44-48), MM3's Wily stage reached
 * (bits 0-2, 0-5) with bit 7 the castle cleared, Wily 4's refights done.
 * [S4] Version 13 adds three bytes after them (file bytes 29-31, mm6_wily4.c): MM4's castle stages cleared
 * (its $AA: Cossack 1-4 bits 0-3, Wily 1-4 bits 4-7), the castle flags (bits 0-2 the stage reached 0-7,
 * bit 6 the centre's reveal seen, bit 7 the castle cleared), MM4 Wily 3's refights done.
 * [S1] Version 14 adds one byte after them (file byte 32, mm6_wily1.c): MM1's Wily stage reached (bits 0-1,
 * Wily 1-4) with bit 7 the castle cleared.
 * [HUB] Version 15 adds seven bytes after it (file bytes 33-39, mm6_hub.c): the rematch room's won capsules
 * (46 bits, low byte first) and its flags (bit 0 cleared).
 * [S5] Version 16 adds three bytes after them (file bytes 40-42, mm6_wily5.c): MM5's castle stages cleared (its
 * $6F: Dark Man 1-4 bits 0-3, Wily 1-4 bits 4-7), the castle flags (bits 0-2 the stage reached 0-7, bit 6 the
 * centre flash seen, bit 7 the castle cleared) and Wily 3's refights won (its $6B; kept through game over).
 * Save slots: three files, slot 1 the base name (the single save from before slots), slots 2 and 3 with
 * "-2" / "-3" before ".progress". The title's CONTINUE (shown when any slot holds a save) and NEW GAME open
 * mm6_options.c's slot screen: each slot's bosses beaten (of 46) or EMPTY; CONTINUE starts on the newest
 * save and skips empty slots, NEW GAME on the first empty slot and asks before overwriting a used one.
 * Headless runs (QA routes) skip the screen and use slot MM6_SLOT (default 1); MM6_SLOT_SCREEN=1 shows it.
 * Older files still load: version 1 (one mask byte: MM2 bosses only),
 * version 2 (two mask bytes: MM2 + MM3), version 3 (three: + MM4) and
 * version 4 (four, no letters), version 5 (no W / M tanks), version 6 (no collected tanks),
 * version 7 (no MM1 byte), version 8 (no Wily byte), version 9 (no hub / fortress bytes), version 10 (no capsules),
 * version 11 (no MM3 endgame bytes), version 12 (no MM4 endgame bytes), version 13 (no MM1 Wily byte), version 14 (no rematch room bytes), version 15 (no MM5 endgame bytes). */
#include "mm6_wily5.h"   /* [S5] */
#include "mm6_hub.h"   /* [HUB] */
#include "mm6_save.h"
#include "mm6_options.h"
#include "mm6_bosses.h"
#include "mm6_weapons.h"
#include "mm6_tanks.h"
#include "mm6_wily2.h"
#include "mm6_wily3.h"
#include "mm6_wily4.h"
#include "mm6_wily1.h"
#include "mm6_crossover.h"
#include "mm6_exit.h"
#include "cyc_core.h"
#include "cyc_mod.h"
#include "cyc_ring.h"   /* cyc_ring_frame */
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include "recomp_persistence/atomic_file.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#define save_mkdir(p) _mkdir(p)
#else
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#define save_mkdir(p) mkdir((p), 0755)
#endif

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))

enum { SAVE_BYTES = 38, FILE_MAX = 4 + 1 + SAVE_BYTES + 1 + 2 * MM6_TANKS_GOT_MAX + 1, VERSION = 16 };
/* the collected-tank count's file byte (versions 7-16) */
static int got_at(int v) { return v > 15 ? 43 : v > 14 ? 40 : v > 13 ? 33 : v > 12 ? 32 : v > 11 ? 29 : v > 10 ? 26 : v > 9 ? 22 : v > 8 ? 20 : v > 7 ? 19 : 18; }
/* file size of version v (1-11): the mask has v bytes (1-4), version 5 adds the letters, 6 the W / M tanks,
 * 7 the collected tanks (got = their count), 8 the MM1 byte, 9 the Wily byte, 10 the hub and fortress bytes,
 * 11 MM6 Wily 3's capsules (4 bytes), 12-14 the MM3 / MM4 / MM1 endgames, 15 the rematch room (7 bytes), 16 [S5] MM5's endgame (3) */
static size_t file_bytes(int v, int got)
{
    return (size_t)(4 + 1 + 6 + (v > 15 ? 32 : v > 14 ? 29 : v > 13 ? 22 : v > 12 ? 21 : v > 11 ? 18 : v > 10 ? 15 : v > 9 ? 11 : v > 8 ? 9 : v > 7 ? 8 : v > 5 ? 7 : v > 4 ? 5 : v) + (v > 6 ? 1 + 2 * got : 0) + 1);
}
static char s_path[1024];
static int s_explicit, s_on;
static int s_slot = 1;   /* the save slot in play (1-3): chosen on the title's slot screen */
static uint8_t s_pending, s_etanks, s_wtanks, s_mtanks;   /* a save was loaded: tanks wait for CD41 */

int mm6_save_set_path(const char *path)
{
    if (!path || !path[0] || strlen(path) >= sizeof s_path) return 0;
    snprintf(s_path, sizeof s_path, "%s", path);
    s_explicit = 1;
    return 1;
}
/* <executable dir>/saves/mega-man-nes-remix.progress, as the runner's
 * cartridge saves (cyc_save.inc). Headless runs only use --progress-file. */
static const char *base_path(void)
{
    if (s_explicit) return s_path;
    if (cyc_mod_headless()) return NULL;
    if (s_path[0]) return s_path;
    char dir[900] = ".";
#ifdef _WIN32
    DWORD n = GetModuleFileNameA(NULL, dir, sizeof dir);
    if (n == 0 || n >= sizeof dir) strcpy(dir, ".");
#else
    const char *image = getenv("APPIMAGE");
    if (image && image[0] == '/' && strlen(image) < sizeof dir) snprintf(dir, sizeof dir, "%s", image);
    else {
        ssize_t n = readlink("/proc/self/exe", dir, sizeof dir - 1);
        if (n > 0) dir[n] = 0; else strcpy(dir, ".");
    }
#endif
    char *cut = strrchr(dir, '/'), *bcut = strrchr(dir, '\\');
    if (bcut > cut) cut = bcut;
    if (cut) *cut = 0;
    char saves[960];
    snprintf(saves, sizeof saves, "%s/saves", dir);
    save_mkdir(saves);
    snprintf(s_path, sizeof s_path, "%s/mega-man-nes-remix.progress", saves);
    char old[1000];   /* the file's name before the rename: adopt it once */
    snprintf(old, sizeof old, "%s/mega-man-6-crossover.progress", saves);
    FILE *f = fopen(s_path, "rb");
    if (f) fclose(f); else rename(old, s_path);
    return s_path;
}
/* Slot n's file: slot 1 is the base path (the one save before slots), slot 2 / 3 add "-2" / "-3"
 * before ".progress" (or at the end of a --progress-file name without it). */
static const char *slot_path(int n)
{
    static char out[1100];
    const char *p = base_path();
    if (!p || n <= 1) return p;
    size_t len = strlen(p);
    const char *ext = ".progress";
    if (len > strlen(ext) && !strcmp(p + len - strlen(ext), ext))
        snprintf(out, sizeof out, "%.*s-%d%s", (int)(len - strlen(ext)), p, n, ext);
    else snprintf(out, sizeof out, "%s-%d", p, n);
    return out;
}
static const char *path(void) { return slot_path(s_slot); }
static uint8_t sum(const uint8_t *b, int n)
{
    uint8_t s = 0x5A;
    for (int i = 0; i < n; ++i) s = (uint8_t)((s << 1 | s >> 7) + b[i]);
    return s;
}
/* the save's SAVE_BYTES bytes into out (older versions: the missing ones 0); its collected tanks into got (if not NULL, MM6_TANKS_GOT_MAX keys), count in *ngot */
static int read_slot(int slot, uint8_t out[SAVE_BYTES], uint16_t *got, int *ngot)
{
    const char *p = slot_path(slot);
    if (!p) return 0;
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    uint8_t b[FILE_MAX + 1];
    size_t n = fread(b, 1, sizeof b, f);
    fclose(f);
    if (n < 5 || memcmp(b, "MM6X", 4) || b[4] < 1 || b[4] > VERSION) return 0;
    int count = 0, at = got_at(b[4]);
    if (b[4] > 6) {
        if (n <= (size_t)at || b[at] > MM6_TANKS_GOT_MAX) return 0;
        count = b[at];
    }
    size_t want = file_bytes(b[4], count);
    if (n != want || b[want - 1] != sum(b, (int)want - 1)) return 0;
    memset(out, 0, SAVE_BYTES);
    memcpy(out, b + 5, (b[4] > 6 ? (size_t)at : want - 1) - 5);
    if (got) for (int i = 0; i < count; ++i) got[i] = (uint16_t)(b[at + 1 + 2 * i] | b[at + 2 + 2 * i] << 8);
    if (ngot) *ngot = count;
    return 1;
}
static int read_save(uint8_t out[SAVE_BYTES], uint16_t *got, int *ngot) { return read_slot(s_slot, out, got, ngot); }
static int have_save(void)
{
    uint8_t b[SAVE_BYTES];
    for (int n = 1; n <= MM6_SAVE_SLOTS; ++n) if (read_slot(n, b, NULL, NULL)) return 1;
    return 0;
}
/* the slot screen's line for slot n: "EMPTY", or the Robot Masters beaten of the 46 (MM6's 8 from the
 * password bytes as 3F:F4E7 reads them, MM1-MM5's 38 from the crossover mask) */
static int slot_line(int n, char *out, size_t cap)
{
    uint8_t b[SAVE_BYTES];
    if (!read_slot(n, b, NULL, NULL)) { snprintf(out, cap, "EMPTY"); return 0; }
    static const uint8_t x[8] = {0, 1, 3, 2, 1, 0, 3, 2}, bit[8] = {1, 1, 1, 1, 2, 2, 2, 2};
    int count = 0;
    for (int i = 0; i < 8; ++i) count += (b[x[i]] & bit[i]) != 0;
    const uint64_t mask = (uint64_t)b[6] | (uint64_t)b[7] << 8 | (uint64_t)b[8] << 16 | (uint64_t)b[9] << 24 | (uint64_t)(b[13] & 0x3F) << 32;
    for (int i = 0; i < 38; ++i) count += (int)(mask >> i & 1);
    snprintf(out, cap, "%d/46 BOSSES", count);
    return 1;
}
#ifdef _WIN32
#define slot_mtime(p) 0
#else
static long slot_mtime(const char *p) { struct stat st; return p && !stat(p, &st) ? (long)st.st_mtime : 0; }
#endif
static void write_save(void)
{
    const char *p = path();
    if (!p) return;
    uint8_t b[FILE_MAX];
    uint16_t got[MM6_TANKS_GOT_MAX];
    int count = mm6_tanks_collected(got, MM6_TANKS_GOT_MAX);
    size_t len = file_bytes(VERSION, count);
    memcpy(b, "MM6X", 4);
    b[4] = VERSION;
    for (int i = 0; i < 5; ++i) b[5 + i] = R(0x0692 + i);
    b[10] = R(0x06A1);
    const uint64_t beaten = mm6_bosses_beaten();
    for (int i = 0; i < 4; ++i) b[11 + i] = (uint8_t)(beaten >> (8 * i));
    b[15] = (uint8_t)mm6_weapons_mm5_letters();
    b[16] = (uint8_t)mm6_tanks_w();
    b[17] = (uint8_t)mm6_tanks_m();
    b[18] = (uint8_t)((beaten >> 32 & 0x3F) | (mm6_weapons_mm1_magnet() ? 0x80 : 0));
    b[19] = mm6_wily2_progress();
    b[20] = mm6_wily2_hub_done();
    b[21] = mm6_exit_fortress();
    mm6_exit_caps(b + 22);
    b[26] = (uint8_t)(beaten >> MM6X_DOC3_FIRST & 0x1F);                    /* [S3] Docs, Break Man */
    b[27] = mm6_wily3_progress();
    b[28] = mm6_wily3_refights();
    b[29] = mm6_wily4_beaten(); b[30] = mm6_wily4_flags(); b[31] = mm6_wily4_refights();   /* [S4] */
    b[32] = mm6_wily1_progress();                                           /* [S1] */
    mm6_hub_save(b + 33);                                                   /* [HUB] version 15: won mask, flags */
    b[40] = mm6_wily5_beaten(); b[41] = mm6_wily5_flags(); b[42] = mm6_wily5_refights();   /* [S5] version 16 */
    const int at = got_at(VERSION);
    b[at] = (uint8_t)count;
    for (int i = 0; i < count; ++i) { b[at + 1 + 2 * i] = (uint8_t)got[i]; b[at + 2 + 2 * i] = (uint8_t)(got[i] >> 8); }
    b[len - 1] = sum(b, (int)len - 1);
    if (!recomp_atomic_file_store(p, b, len)) fprintf(stderr, "[save] cannot write %s\n", p);
}

/* Write the save now (mm6_wily2.c: a Wily stage reached), when saves are on. */
void mm6_save_write(void) { if (s_on) write_save(); }

/* ---- hooks ---------------------------------------------------------------- */
static int on_password_shown(uint16_t addr) { (void)addr; write_save(); return 0; }

/* The title menu has no passwords. Without a save it reads NEW GAME over OPTIONS; with one, CONTINUE
 * (the cursor's start) over NEW GAME over OPTIONS. MM6's lines are P R E S S _ S T A R T (cursor
 * $05B1 = 0: a new game) and P A S S _ W O R D ($05B1 = 1: 3F:F2C2, which on_password_entry turns
 * into loading the save). The title has its own small letter set (A $04, C $05, D $06, E $07, M $08,
 * O $09, P $0A, R $0B, S $0C, T $0D, W $0E) without N, I, U, G: those are drawn (in the same 7x7
 * colour-2 style) into BG tiles the title screen does not show.
 * A third row goes two rows under PASS WORD (nametable row 25, blank; (C)CAPCOM 1993 is on row 27).
 * The rows are this file's, not MM6's (whose cursor only toggles between two): the hook at 3E:CEB9
 * (after the frame's input, before the loop tests it) reads the newly pressed buttons $42, moves the
 * cursor ($04CD: Y $AB + 16 per row), and on START / A either sets $05B1 for the row and lets MM6 go
 * on, or (OPTIONS) clears them and opens mm6_options.c's screen, which then gets every press. */
static const uint8_t k_glyph[4][8] = {
    {0x63, 0x73, 0x7B, 0x6F, 0x67, 0x63, 0x63, 0x00},   /* N */
    {0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00},   /* I */
    {0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x3E, 0x00},   /* U */
    {0x3F, 0x60, 0x60, 0x67, 0x63, 0x63, 0x3F, 0x00},   /* G */
};
enum { ROW_TOP = 0xAB, ROW_STEP = 0x10, SFX_CURSOR = 0x32,
       PAD_A = 0x80, PAD_START = 0x10, PAD_UP = 0x08, PAD_DOWN = 0x04 };
static int s_menu = -1;   /* this title's menu: -1 not drawn yet, 0 NEW GAME + OPTIONS, 1 CONTINUE + NEW GAME + OPTIONS */
static int s_row;         /* the cursor's row, 0 at the top */
static uint8_t s_slot_continue;   /* the slot screen was opened by CONTINUE (1) or NEW GAME (0) */

static int on_title(uint16_t addr)
{
    (void)addr;
    static const uint8_t start[11] = {0x0A, 0x0B, 0x07, 0x0C, 0x0C, 0x00, 0x0C, 0x0D, 0x04, 0x0B, 0x0D};   /* PRESS START */
    static const uint8_t pass[9] = {0x0A, 0x04, 0x0C, 0x0C, 0x00, 0x0E, 0x09, 0x0B, 0x06};               /* PASS WORD */
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x400) return 0;
    size_t at1 = 0, at2 = 0;
    for (size_t i = 0; i + sizeof start <= 0x3C0 && !at1; ++i) if (!memcmp(ci + i, start, sizeof start)) at1 = i;
    for (size_t i = 0; i + sizeof pass <= 0x3C0 && !at2; ++i) if (!memcmp(ci + i, pass, sizeof pass)) at2 = i;
    if (!at1 || !at2) return 0;                            /* the title was just drawn: write the menu */
    const int save = have_save();
    uint8_t used[256] = {0}, tile[4];
    for (size_t i = 0; i < 0x3C0; ++i)
        if ((i < at1 || i >= at1 + sizeof start) && (i < at2 || i >= at2 + sizeof pass)) used[ci[i]] = 1;
    for (int t = 0x61; t <= 0x7C; ++t) used[t] = 1;        /* mm6_title.c's NES REMIX strip */
    int n = 0;
    for (int t = 0xFF; t > 0x10 && n < 4; --t) if (!used[t]) tile[n++] = (uint8_t)t;
    if (n < 4) { fprintf(stderr, "[save] title: no free tiles for the menu\n"); return 0; }
    for (int g = 0; g < 4; ++g)
        for (int y = 0; y < 8; ++y) {
            cyc_mod_chr_poke((uint16_t)(tile[g] * 16 + y), 0);              /* colour 2: plane 1 only */
            cyc_mod_chr_poke((uint16_t)(tile[g] * 16 + 8 + y), k_glyph[g][y]);
        }
    const uint8_t N = tile[0], I = tile[1], U = tile[2], G = tile[3];
    const uint8_t cont[11] = {0x05, 0x09, N, 0x0D, I, N, U, 0x07, 0, 0, 0};              /* CONTINUE */
    const uint8_t newg[11] = {N, 0x07, 0x0E, 0x00, G, 0x04, 0x08, 0x07, 0, 0, 0};       /* NEW GAME */
    const uint8_t opts[9] = {0x09, 0x0A, 0x0D, I, 0x09, N, 0x0C, 0, 0};                 /* OPTIONS */
    cyc_mod_ciram_upload(at1, save ? cont : newg, sizeof start);
    cyc_mod_ciram_upload(at2, save ? newg : opts, sizeof pass);
    if (save) {                                            /* the third row, two under PASS WORD */
        size_t row3 = at2 + 64;
        int blank = row3 + sizeof opts <= 0x3C0;
        for (size_t c = 0; blank && c < sizeof opts; ++c) blank = ci[row3 + c] == 0;
        if (blank) {
            cyc_mod_ciram_upload(row3, opts, sizeof opts);
            /* its attribute quadrants (shared with the Earth's palette there) take the row above's palette */
            const int r2 = (int)(at2 / 32), r3 = r2 + 2;
            for (int c = (int)(at2 % 32); c < (int)(at2 % 32) + (int)sizeof opts && c < 32; c += 2) {
                size_t src = 0x3C0 + (size_t)(r2 / 4) * 8 + (size_t)c / 4, dst = 0x3C0 + (size_t)(r3 / 4) * 8 + (size_t)c / 4;
                int ss = ((r2 % 4) / 2) * 4 + ((c % 4) / 2) * 2, ds = ((r3 % 4) / 2) * 4 + ((c % 4) / 2) * 2;
                uint8_t a = (uint8_t)((ci[dst] & ~(3 << ds)) | ((ci[src] >> ss & 3) << ds));
                cyc_mod_ciram_upload(dst, &a, 1);
            }
        }
        else fprintf(stderr, "[save] title: no room under the menu for OPTIONS\n");
    }
    s_menu = save;
    s_row = 0;
    W(0x05B1, save);                                       /* the top row: CONTINUE ($05B1 1) or NEW GAME (0) */
    W(0x04CD, ROW_TOP);
    return 0;
}
/* 3E:CEB9, every title frame after the input is read: the menu's own cursor, and the OPTIONS screen */
static int on_title_input(uint16_t addr)
{
    (void)addr;
    if (s_menu < 0) return 0;
    uint8_t pressed = R(0x0042);
    if (mm6_options_open()) {
        W(0x0042, 0);
        mm6_options_title_frame(pressed);
        if (!mm6_options_open()) W(0x04CD, ROW_TOP + ROW_STEP * s_row);   /* back on the title */
        const int picked = mm6_options_slot_taken();
        if (picked) {                                      /* the slot screen chose: MM6 starts the game */
            s_slot = picked;
            W(0x05B1, s_slot_continue);                    /* CONTINUE: the password entry (3F:F2C2) */
            W(0x0042, PAD_START);
        }
        return 0;
    }
    const int rows = s_menu ? 3 : 2, options = rows - 1;
    if (pressed & (PAD_START | PAD_A)) {
        W(0x00DC, 0x33);
        if (s_row == options) {
            W(0x0042, 0);
            mm6_options_show();
            return 0;
        }
        s_slot_continue = s_menu && s_row == 0;
        if (!base_path() || (cyc_mod_headless() && !getenv("MM6_SLOT_SCREEN"))) {
            /* no save file, or a headless run (QA routes): no slot screen; slot MM6_SLOT (default 1) */
            const char *e = getenv("MM6_SLOT");
            s_slot = e && atoi(e) >= 1 && atoi(e) <= MM6_SAVE_SLOTS ? atoi(e) : 1;
            W(0x05B1, s_slot_continue);
            return 0;                                      /* MM6 starts it */
        }
        char lines[MM6_SAVE_SLOTS][24];
        unsigned used = 0;
        long newest = -1;
        int start = 0;
        for (int n = 1; n <= MM6_SAVE_SLOTS; ++n) {
            if (slot_line(n, lines[n - 1], sizeof lines[0])) {
                used |= 1u << (n - 1);
                long t = slot_mtime(slot_path(n));
                if (s_slot_continue && t > newest) { newest = t; start = n; }   /* CONTINUE: the latest save */
            } else if (!s_slot_continue && !start) start = n;                   /* NEW GAME: the first empty one */
        }
        const char *texts[MM6_SAVE_SLOTS] = {lines[0], lines[1], lines[2]};
        W(0x0042, 0);
        mm6_options_show_slots(s_slot_continue, texts, used, start ? start : 1);
        return 0;
    }
    if (pressed & (PAD_UP | PAD_DOWN)) {
        s_row = (s_row + (pressed & PAD_UP ? rows - 1 : 1)) % rows;
        W(0x00DC, SFX_CURSOR);
        W(0x0042, pressed & (uint8_t)~(PAD_UP | PAD_DOWN));
    }
    W(0x04CD, ROW_TOP + ROW_STEP * s_row);
    return 0;
}
static int on_password_entry(uint16_t addr)
{
    (void)addr;
    uint8_t b[SAVE_BYTES];
    uint16_t got[MM6_TANKS_GOT_MAX];
    int count = 0;
    s_menu = -1;
    if (!read_save(b, got, &count)) return 1;                              /* no passwords: a new game (CD24) */
    mm6_tanks_set_collected(got, count);                                   /* GAME START's CD24 leaves them */
    for (int i = 0; i < 5; ++i) W(0x0692 + i, b[i]);
    s_etanks = b[5] > 4 ? 4 : b[5];
    s_wtanks = b[11] > 4 ? 4 : b[11];
    s_mtanks = b[12] > 4 ? 4 : b[12];
    mm6_bosses_set_beaten((uint64_t)b[6] | (uint64_t)b[7] << 8 | (uint64_t)b[8] << 16 | (uint64_t)b[9] << 24 |
                          (uint64_t)(b[13] & 0x3F) << 32 | (uint64_t)(b[21] & 0x1F) << MM6X_DOC3_FIRST);   /* [S3] version 12 */
    mm6_weapons_mm5_set_letters(b[10]);
    mm6_weapons_mm1_set_magnet(b[13] >> 7);
    mm6_wily2_set_progress(b[14]);                                         /* version 9; older: 0 */
    mm6_wily2_set_hub(b[15]);                                              /* version 10; older: 0 */
    mm6_exit_set_fortress(b[16]);
    mm6_exit_set_caps(b + 17);                                             /* version 11; older: 0 */
    mm6_wily3_set_progress(b[22]); mm6_wily3_set_refights(b[23]);         /* [S3] version 12; older: 0 */
    mm6_wily4_set(b[24], b[25], b[26]);                                     /* [S4] version 13; older: 0 */
    mm6_wily1_set_progress(b[27]);                                         /* [S1] version 14; older: 0 */
    mm6_hub_load(b + 28);                                                  /* [HUB] version 15; older: 0 */
    mm6_wily5_set_progress(b[35], b[36], b[37]);                           /* [S5] version 16; older: 0 */
    s_pending = 1;
    return 1;                                                              /* RTS: start from the save */
}
/* The screen after a boss or a game over keeps its menu (read SAVE / RETRY STAGE), but shows no password:
 * the dots are never placed (3F:F473 returns at once) and the grid with its 1-6 / A-F labels and the END
 * box are covered with the circuit-board background. That background is made of 4x4-tile blocks laid on
 * a 4-tile grid; every block the grid or END box touches is replaced by a block the screen still shows
 * elsewhere: the one whose tiles agree with the block's own visible part, or else (wholly covered) one
 * from a position with the same row / column parity. Nametable layout: grid rows 3-18 columns 4-19,
 * END box rows 9-13 columns 23-29 (E N D at row 11 columns 25-27), menu box rows 21-27. */
enum { PW_GRID_R0 = 3, PW_GRID_R1 = 18, PW_GRID_C0 = 4, PW_GRID_C1 = 19,
       PW_END_R0 = 9, PW_END_R1 = 13, PW_END_C0 = 23, PW_END_C1 = 29, PW_MENU_R0 = 21, PW_MENU_R1 = 27 };
static int pw_hidden(int r, int c)
{
    return (r >= PW_GRID_R0 && r <= PW_GRID_R1 && c >= PW_GRID_C0 && c <= PW_GRID_C1) ||
           (r >= PW_END_R0 && r <= PW_END_R1 && c >= PW_END_C0 && c <= PW_END_C1);
}
static int pw_box(int r, int c) { return pw_hidden(r, c) || (r >= PW_MENU_R0 && r <= PW_MENU_R1 && c >= 5); }
/* The menu's lines read SAVE (MM6's STAGE SELECT: the save is written on this screen, then the stage
 * select) and RETRY STAGE (MM6's CONTINUE: the stage again). MM6 queues both lines as records of its
 * PPU upload buffer ($0780: length, address hi, lo, tiles; $47 = bytes used), which the NMI sends at
 * 3E:C6D7; hook mm6.save.menu-text rewrites those two records there, so the new lines are the first
 * drawn. Only while this screen opens (3F:F473 arms it for PW_LABEL_FRAMES). Menu font: A = $0B ...
 * Z = $24 (E N D = $0F $18 $0E), blank $00. */
enum { PW_LABEL_FRAMES = 120, PPU_BUF = 0x0780, PPU_BUF_END = 0x0800 };
static uint8_t s_pw_armed;   /* lines still to rewrite: 1 STAGE SELECT, 2 CONTINUE */
static uint32_t s_pw_frame;
static int pw_text(uint8_t *t, const char *text, int width)
{
    for (int j = 0; j < width; ++j) t[j] = j < (int)strlen(text) && text[j] != ' ' ? (uint8_t)(0x0B + (text[j] - 'A')) : 0x00;
    return width;
}
static int pw_is(const uint8_t *b, int n, const char *text)
{
    if (n != (int)strlen(text)) return 0;
    for (int i = 0; i < n; ++i) if (b[i] != (text[i] == ' ' ? 0x00 : 0x0B + (text[i] - 'A'))) return 0;
    return 1;
}
static int on_menu_text(uint16_t addr)
{
    (void)addr;
    if (!s_pw_armed) return 0;
    if (cyc_ring_frame - s_pw_frame > PW_LABEL_FRAMES) { s_pw_armed = 0; return 0; }
    const int used = R(0x47);
    if (!used || used > PPU_BUF_END - PPU_BUF) return 0;
    uint8_t in[128], out[160];
    for (int i = 0; i < used; ++i) in[i] = R(PPU_BUF + i);
    int o = 0, hit = 0;
    for (int x = 0; x < used;) {
        const int n = in[x] & 0x7F;
        if (!n || x + 3 + n > used) return 0;                       /* not a buffer this hook knows */
        out[o] = in[x]; out[o + 1] = in[x + 1]; out[o + 2] = in[x + 2];
        if (!(in[x] & 0x80) && pw_is(in + x + 3, n, "STAGE SELECT")) { o += 3 + pw_text(out + o + 3, "SAVE", n); hit |= 1; }
        else if (!(in[x] & 0x80) && pw_is(in + x + 3, n, "CONTINUE")) {
            out[o] = 11; o += 3 + pw_text(out + o + 3, "RETRY STAGE", 11); hit |= 2;
        } else { memcpy(out + o + 3, in + x + 3, (size_t)n); o += 3 + n; }
        x += 3 + n;
    }
    if (!hit || o > PPU_BUF_END - PPU_BUF) return 0;
    for (int i = 0; i < o; ++i) cyc_mod_poke((uint16_t)(PPU_BUF + i), out[i]);
    cyc_mod_poke(0x47, (uint8_t)o);
    s_pw_armed &= (uint8_t)~hit;
    return 0;
}
static int on_password_grid(uint16_t addr)
{
    (void)addr;
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    s_pw_armed = 3; s_pw_frame = cyc_ring_frame;
    static const uint8_t end[3] = {0x0F, 0x18, 0x0E};
    if (!ci || len < 0x400 || memcmp(ci + 11 * 32 + 25, end, 3)) return 1;     /* not the expected screen: no dots only */
    uint8_t nt[30][32];
    memcpy(nt, ci, sizeof nt);
    /* the library: blocks clear of every box (rows 0-27, so all 16 tiles exist) */
    uint8_t lib[64][16], par[64];
    int nlib = 0;
    for (int br = 0; br < 7; ++br)
        for (int bc = 0; bc < 8; ++bc) {
            int clear = 1;
            for (int i = 0; i < 16 && clear; ++i) clear = !pw_box(br * 4 + i / 4, bc * 4 + i % 4);
            if (!clear) continue;
            for (int i = 0; i < 16; ++i) lib[nlib][i] = nt[br * 4 + i / 4][bc * 4 + i % 4];
            par[nlib++] = (uint8_t)((br & 1) << 1 | (bc & 1));
        }
    if (!nlib) return 1;
    for (int br = 0; br < 5; ++br)
        for (int bc = 0; bc < 8; ++bc) {
            int touched = 0, seen = 0;
            for (int i = 0; i < 16; ++i) {
                const int r = br * 4 + i / 4, c = bc * 4 + i % 4;
                touched |= pw_hidden(r, c);
                seen |= !pw_box(r, c);
            }
            if (!touched) continue;
            int pick = -1;
            for (int k = 0; k < nlib && pick < 0; ++k) {
                if (seen) {
                    int ok = 1;
                    for (int i = 0; i < 16 && ok; ++i) {
                        const int r = br * 4 + i / 4, c = bc * 4 + i % 4;
                        if (!pw_box(r, c)) ok = nt[r][c] == lib[k][i];
                    }
                    if (ok) pick = k;
                } else if (par[k] == ((br & 1) << 1 | (bc & 1))) pick = k;
            }
            if (pick < 0) for (int k = 0; k < nlib && pick < 0; ++k) if (par[k] == ((br & 1) << 1 | (bc & 1))) pick = k;
            if (pick < 0) pick = 0;
            for (int i = 0; i < 16; ++i) {
                const int r = br * 4 + i / 4, c = bc * 4 + i % 4;
                if (pw_box(r, c) && !pw_hidden(r, c)) continue;     /* the menu box stays */
                cyc_mod_ciram_upload((size_t)r * 32 + c, &lib[pick][i], 1);
            }
        }
    return 1;                                                      /* RTS: no password dots */
}
static int on_new_game(uint16_t addr)
{
    (void)addr;
    s_menu = -1;
    if (!s_pending) {
        mm6_bosses_set_beaten(0); mm6_weapons_mm5_set_letters(0); mm6_weapons_mm1_set_magnet(0);
        mm6_tanks_set_counts(0, 0); mm6_tanks_set_collected(NULL, 0); mm6_wily2_set_progress(0);
        mm6_wily2_set_hub(0); mm6_exit_set_fortress(0);
        mm6_wily3_set_progress(0); mm6_wily3_set_refights(0);               /* [S3] */
        mm6_wily4_set(0, 0, 0);                                             /* [S4] */
        mm6_wily1_set_progress(0);                                          /* [S1] */
        { static const uint8_t none[7]; mm6_hub_load(none); }               /* [HUB] */
        mm6_wily5_set_progress(0, 0, 0);                                    /* [S5] */
    }
    return 0;
}
static int on_select(uint16_t addr)
{
    (void)addr;
    if (s_pending) { W(0x06A1, s_etanks); mm6_tanks_set_counts(s_wtanks, s_mtanks); s_pending = 0; }
    return 0;
}

/* ---- savestate: the pending tanks (2 bytes in older states: no W / M) ---------- */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < 6) return -1;
    out[0] = s_pending; out[1] = s_etanks; out[2] = s_wtanks; out[3] = s_mtanks;
    out[4] = (uint8_t)s_slot; out[5] = s_slot_continue;
    return 6;
}
static int ss_valid(const uint8_t *in, int len)
{
    return !len || (in && (len == 2 || len == 4 || (len == 6 && in[4] >= 1 && in[4] <= MM6_SAVE_SLOTS && in[5] <= 1)) && in[0] <= 1);
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    s_pending = len ? in[0] : 0; s_etanks = len ? in[1] : 0;
    s_wtanks = len >= 4 ? in[2] : 0; s_mtanks = len >= 4 ? in[3] : 0;
    s_slot = len == 6 ? in[4] : 1; s_slot_continue = len == 6 ? in[5] : 0;
    return 1;
}

static const char *const k_hooks[] = {"mm6.save.password-shown", "mm6.save.title", "mm6.save.title-input", "mm6.save.password-entry",
                                      "mm6.save.password-grid", "mm6.save.new-game", "mm6.save.select",
                                      "mm6.save.menu-text"};
void mm6_save_enable(int on)
{
    s_on = on;
    s_pending = 0;
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i) nes_mod_set_function_hook_enabled(k_hooks[i], on);
}
void mm6_save_register(void)
{
    nes_mod_register_function_entry_plugin("mm6.save.password-shown", 0xF2B4, on_password_shown);
    nes_mod_register_function_entry_plugin("mm6.save.title", 0xCEB3, on_title);
    nes_mod_register_function_entry_plugin("mm6.save.title-input", 0xCEB9, on_title_input);
    nes_mod_register_function_entry_plugin("mm6.save.password-entry", 0xF2C2, on_password_entry);
    nes_mod_register_function_entry_plugin("mm6.save.password-grid", 0xF473, on_password_grid);
    nes_mod_register_function_entry_plugin("mm6.save.new-game", 0xCD24, on_new_game);
    nes_mod_register_function_entry_plugin("mm6.save.select", 0xCD41, on_select);
    nes_mod_register_function_entry_plugin("mm6.save.menu-text", 0xC6D7, on_menu_text);
    nes_mod_register_savestate_hook("mm6.save", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.save", ss_valid);
}
