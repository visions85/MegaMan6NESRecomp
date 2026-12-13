/* Progress saves (replaces MM6's passwords; mm6_save.h).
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
 *   3E:CEB3  the title menu, every frame: PASS WORD reads CONTINUE when a save exists
 *   3F:F2C2  password entry (title's second choice): load the save instead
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
 * Older files still load: version 1 (one mask byte: MM2 bosses only),
 * version 2 (two mask bytes: MM2 + MM3), version 3 (three: + MM4) and
 * version 4 (four, no letters), version 5 (no W / M tanks), version 6 (no collected tanks),
 * version 7 (no MM1 byte), version 8 (no Wily byte), version 9 (no hub / fortress bytes), version 10 (no capsules),
 * version 11 (no MM3 endgame bytes), version 12 (no MM4 endgame bytes), version 13 (no MM1 Wily byte). */
#include "mm6_save.h"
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

enum { SAVE_BYTES = 28, FILE_MAX = 4 + 1 + SAVE_BYTES + 1 + 2 * MM6_TANKS_GOT_MAX + 1, VERSION = 14 };
/* the collected-tank count's file byte (versions 7-14) */
static int got_at(int v) { return v > 13 ? 33 : v > 12 ? 32 : v > 11 ? 29 : v > 10 ? 26 : v > 9 ? 22 : v > 8 ? 20 : v > 7 ? 19 : 18; }
/* file size of version v (1-11): the mask has v bytes (1-4), version 5 adds the letters, 6 the W / M tanks,
 * 7 the collected tanks (got = their count), 8 the MM1 byte, 9 the Wily byte, 10 the hub and fortress bytes,
 * 11 MM6 Wily 3's capsules (4 bytes) */
static size_t file_bytes(int v, int got)
{
    return (size_t)(4 + 1 + 6 + (v > 13 ? 22 : v > 12 ? 21 : v > 11 ? 18 : v > 10 ? 15 : v > 9 ? 11 : v > 8 ? 9 : v > 7 ? 8 : v > 5 ? 7 : v > 4 ? 5 : v) + (v > 6 ? 1 + 2 * got : 0) + 1);
}
static char s_path[1024];
static int s_explicit, s_on;
static uint8_t s_pending, s_etanks, s_wtanks, s_mtanks;   /* a save was loaded: tanks wait for CD41 */

int mm6_save_set_path(const char *path)
{
    if (!path || !path[0] || strlen(path) >= sizeof s_path) return 0;
    snprintf(s_path, sizeof s_path, "%s", path);
    s_explicit = 1;
    return 1;
}
/* <executable dir>/saves/mega-man-6-crossover.progress, as the runner's
 * cartridge saves (cyc_save.inc). Headless runs only use --progress-file. */
static const char *path(void)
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
    snprintf(s_path, sizeof s_path, "%s/mega-man-6-crossover.progress", saves);
    return s_path;
}
static uint8_t sum(const uint8_t *b, int n)
{
    uint8_t s = 0x5A;
    for (int i = 0; i < n; ++i) s = (uint8_t)((s << 1 | s >> 7) + b[i]);
    return s;
}
/* the save's SAVE_BYTES bytes into out (older versions: the missing ones 0); its collected tanks into got (if not NULL, MM6_TANKS_GOT_MAX keys), count in *ngot */
static int read_save(uint8_t out[SAVE_BYTES], uint16_t *got, int *ngot)
{
    const char *p = path();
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
static int have_save(void) { uint8_t b[SAVE_BYTES]; return read_save(b, NULL, NULL); }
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

/* The title's second line P A S S _ W O R D becomes CONTINUE. The title has
 * its own small letter set (A $04, C $05, D $06, E $07, M $08, O $09, P $0A,
 * R $0B, S $0C, T $0D, W $0E) without N, I, U: those are drawn (in the same
 * 7x7 colour-2 style) into three BG tiles the title screen does not show. */
static const uint8_t k_glyph[3][8] = {
    {0x63, 0x73, 0x7B, 0x6F, 0x67, 0x63, 0x63, 0x00},   /* N */
    {0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00},   /* I */
    {0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x3E, 0x00},   /* U */
};
static int on_title(uint16_t addr)
{
    (void)addr;
    static const uint8_t pass[6] = {0x0A, 0x04, 0x0C, 0x0C, 0x00, 0x0E};   /* P A S S _ W */
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x400) return 0;
    size_t at = 0;
    for (size_t i = 0; i + 9 <= 0x3C0 && !at; ++i) if (!memcmp(ci + i, pass, sizeof pass)) at = i;
    if (!at || !have_save()) return 0;
    uint8_t used[256] = {0}, free_tile[3];
    for (size_t i = 0; i < 0x3C0; ++i) used[ci[i]] = 1;
    int n = 0;
    for (int tile = 0xFF; tile > 0x10 && n < 3; --tile) if (!used[tile]) free_tile[n++] = (uint8_t)tile;
    if (n < 3) return 0;
    for (int g = 0; g < 3; ++g)
        for (int y = 0; y < 8; ++y) {
            cyc_mod_chr_poke((uint16_t)(free_tile[g] * 16 + y), 0);              /* colour 2: plane 1 only */
            cyc_mod_chr_poke((uint16_t)(free_tile[g] * 16 + 8 + y), k_glyph[g][y]);
        }
    const uint8_t N = free_tile[0], I = free_tile[1], U = free_tile[2];
    const uint8_t text[9] = {0x05, 0x09, N, 0x0D, I, N, U, 0x07, 0x00};      /* C O N T I N U E _ */
    cyc_mod_ciram_upload(at, text, sizeof text);
    return 0;
}
static int on_password_entry(uint16_t addr)
{
    (void)addr;
    uint8_t b[SAVE_BYTES];
    uint16_t got[MM6_TANKS_GOT_MAX];
    int count = 0;
    if (!read_save(b, got, &count)) return 0;                              /* stock password entry */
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
    s_pending = 1;
    return 1;                                                              /* RTS: start from the save */
}
static int on_new_game(uint16_t addr)
{
    (void)addr;
    if (!s_pending) {
        mm6_bosses_set_beaten(0); mm6_weapons_mm5_set_letters(0); mm6_weapons_mm1_set_magnet(0);
        mm6_tanks_set_counts(0, 0); mm6_tanks_set_collected(NULL, 0); mm6_wily2_set_progress(0);
        mm6_wily2_set_hub(0); mm6_exit_set_fortress(0);
        mm6_wily3_set_progress(0); mm6_wily3_set_refights(0);               /* [S3] */
        mm6_wily4_set(0, 0, 0);                                             /* [S4] */
        mm6_wily1_set_progress(0);                                          /* [S1] */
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
    if (cap < 4) return -1;
    out[0] = s_pending; out[1] = s_etanks; out[2] = s_wtanks; out[3] = s_mtanks;
    return 4;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && (len == 2 || len == 4) && in[0] <= 1); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    s_pending = len ? in[0] : 0; s_etanks = len ? in[1] : 0;
    s_wtanks = len == 4 ? in[2] : 0; s_mtanks = len == 4 ? in[3] : 0;
    return 1;
}

static const char *const k_hooks[] = {"mm6.save.password-shown", "mm6.save.title", "mm6.save.password-entry",
                                      "mm6.save.new-game", "mm6.save.select"};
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
    nes_mod_register_function_entry_plugin("mm6.save.password-entry", 0xF2C2, on_password_entry);
    nes_mod_register_function_entry_plugin("mm6.save.new-game", 0xCD24, on_new_game);
    nes_mod_register_function_entry_plugin("mm6.save.select", 0xCD41, on_select);
    nes_mod_register_savestate_hook("mm6.save", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.save", ss_valid);
}
