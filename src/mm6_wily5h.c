/* [H5] Mega Man 5's Wily 3 pads, hub and refights (see mm6_wily5h.h).
 *
 * Wily 3 (MM5 stage $0E) is converted by S5 (mm6_crossover5.c build_w3): pages 0-2 = screens 0-2, then one
 * locked page per pad destination drawn from Wily 3's own blocks (the hub, screen 3; the Wily Press room,
 * screen 4). MM5 (MM5_ENDGAME_STAGES.md 2.7, every table read from the ROM at run time):
 *   - pads, type $AF (03:$A41D): positions 03:$A47B, 4 bytes [screen, x, y, -] per pad (count: the
 *     `LDY #` at 03:$A456); touched (player state 0, F:$EF87 with the pad's shape: |dx| < F:$F0F1[s],
 *     |dy| < F:$F0B1[s], s = spawn code 1B:$9B62 & $3F) the player is snapped to (x, y | 4), the pad index
 *     goes to $6A and player state $15 (1B:$89F3) beams him out; state $16 drops him at 1B:$8FBB[pad]:
 *     [screen, room, x, landing y]. Pad 0 (screen 2) -> the hub; pads 1-8 -> the arenas, screens 8-15
 *     (blocks of the Robot Master's bank F:$D793[screen] = his MM5 stage 0-7); the last pad (the hub's
 *     ($80, $30)) -> the Wily Press room (screen 4);
 *   - the hub load (bank $0B $8000): for every set bit i of $6B the pad's capsule is closed (the nametable
 *     packets of template 0B:$80AB, PPU addresses / attribute bits from 0B:$80CD + 3 * ($15 - 3i)) and the
 *     pad is not spawned; at $6B = $FF the exit capsule is drawn (0B:$80E5 packets; its 8 block overrides
 *     0B:$812C make row 1 of the capsule solid, [G2] mm6_wily5h_probe) and the exit pad spawns;
 *   - a refight's death ($B4, 0A:$A129, stage $0E) turns into the return orb (type $B0 sub $74, 03:$A4A3)
 *     where the boss was: it falls (y velocity $FF.00, gravity), and once landed a player in state < 3
 *     touching it (shape 0) sets $6B |= F:$F2B2[screen & 7] and goes to player state $17 (1B:$8A5E): HP +1
 *     every 4th frame with sfx $26, at most 10 ($0468 = $0A), then the beam up (sfx $35) and the hub at
 *     1B:$8FE3 / $8FE4[(screen & 7) * 2] (the pad he took, now closed);
 *   - a death in an arena or the Press room restarts at the hub (checkpoint 2); the mask survives deaths
 *     (here also game over and EXIT STAGE: the crossover's save rule).
 * Here:
 *   - pads and the orb are drawn by this file at the end of MM6's object pass (OAM, the anims decoded from
 *     MM5's anim banks: $AF sub $6A = one light 28 px above the pad; $B0 sub $74 = the 16x16 orb), their
 *     tiles copied from MM5's CHR-ROM into sprite tiles $FD-$FF; the castle spawner gives $AF / $B0 no kind
 *     (they are not registered with mm6_enemies5x), so nothing else draws them;
 *   - a touched pad: MM6's teleport out in place (38:923A, as mm6_wily4h.c / mm6_hub.c), then CD84
 *     (mm6_wily5h_result) reloads: a Wily 3 page (hub, Press room) with $F0 = 2 at the page, or an arena:
 *     the Robot Master's crossover stage 24 + F:$D793[screen] at its boss room (boss corridor + 1, as the
 *     rematch room loads it: CE58's clears, no refill), where MM6's boss room (3F:F946) runs his intro and
 *     his own AI (mm6_boss5_*.c, unchanged); mm6_bosses.c answers "not beaten" (F523) while a refight runs.
 *     He lands at the destination's x / y without READY, HP kept (MM5 keeps it);
 *   - the boss's slot 8 empties (MM6's death rings already out): the boss room's coroutine (slot $16, F95A)
 *     is removed (no victory jingle, defeat record or weapon), the orb appears where he was;
 *   - the orb touched: the mask bit (saved), the refill (input locked), then the teleport out and the hub;
 *   - the hub's closed pads and the exit capsule: the bank $0B packets written into CIRAM while the hub
 *     page is shown (as mm6_wily4h.c's alcove);
 *   - the exit pad -> the Press room page with the landing (20, B4); W5b's Wily Press owns the room (it starts
 *     when the page is live); a death there restarts at the hub (mm6_wily5.c).
 * QA: MM6_WILY5_REFIGHT_HP=n sets each refight boss's hp when it appears; MM6_WILY5H_TRACE=1;
 * MM6_WILY5H_PADS=i[,j...]: once he is free on a page with pad i, he is put on it (pads in order, MM5's
 * numbering 0-9); MM6_WILY5H_ORB=1: once the orb has landed he is put on it; MM6_WILY5H_MASK=hex sets the
 * refight mask at the first Wily 3 load. */
#include "mm6_wily5h.h"
#include "mm6_wily5.h"
#include "mm6_crossover.h"
#include "mm6_crossover5.h"
#include "mm6_boss2w.h"
#include "mm6_music.h"
#include "mm6_save.h"
#include "cyc_mod.h"
#include "cyc_core.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W_(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define W3 (MM6X_WILY5X_FIRST + 2)
#define S5 0x0E                 /* MM5 stage of Wily 3 */
#define NONE 0xFF
#define MAXPAD 12
#define TILE0 0xFD              /* sprite tiles for the pads' lights / the orb (MM5 CHR copied in) */
enum { ST_NONE, ST_FIGHT, ST_ORB, ST_FILL, ST_BEAM };

static struct {
    uint8_t version;
    uint8_t beam;            /* a teleport out runs (to tpage / the arena) */
    uint8_t tpad;            /* the pad it came from (MM5 index), NONE: the orb */
    uint8_t rm;              /* the refight's Robot Master 0-7 (stage 24 + rm), NONE */
    uint8_t screen;          /* its arena's MM5 screen (8-15) */
    uint8_t st;              /* ST_* (arena) */
    uint8_t land, lx, ly;    /* the reload lands him at (lx, ly + 9) without READY (1; 2 = the beam falls from ly; 3 = x only, READY kept) */
    uint8_t hp;              /* bit 7: HP to set once he is in play after the reload */
    uint8_t body;            /* the boss has been in slot 8 */
    uint8_t bpage, bx, by;   /* the boss's last place */
    uint8_t opage, ox, oy, olanded;
    uint16_t ovy;            /* orb y velocity (8.8, + = down) */
    uint8_t oysub;
    uint8_t fill;            /* refill units left (MM5 $0468) */
    uint8_t ftick;
    uint16_t tick;           /* anim counter */
    uint8_t pal1[3];         /* Wily 3's sprite row 1 (the orb's colours, MM5 palette 1) */
    uint8_t qa;              /* MM6_WILY5H_PADS: pads taken */
    uint8_t live;            /* a page of ours loaded and playing */
} S;
#define SS_VERSION 1
static int s_on;
static int cur(void) { return mm6_crossover_current(); }
static int trace(void) { static int t = -1; if (t < 0) t = getenv("MM6_WILY5H_TRACE") != NULL; return t; }
#define TR(...) do { if (trace()) { fprintf(stderr, "[wily5h] "); fprintf(stderr, __VA_ARGS__); } } while (0)

/* ---- MM5 data ---------------------------------------------------------------------------------- */
static int m5(unsigned bank, unsigned a)
{
    const uint8_t *m = mm6_crossover_mm5();
    if (!m) return 0;
    if (a >= 0xC000) bank = a >= 0xE000 ? 0x1F : 0x1E;
    return m[bank * 0x2000u + (a & 0x1FFFu)];
}
static int fx(unsigned a) { return m5(0, a); }
static int npads(void) { int n = (m5(0x03, 0xA456) >> 2) + 1; return n > MAXPAD ? MAXPAD : n; }   /* LDY #$24 */
static int pad_scr(int i) { return m5(0x03, 0xA47B + 4u * (unsigned)i); }
static int pad_x(int i) { return m5(0x03, 0xA47C + 4u * (unsigned)i); }
static int pad_y(int i) { return m5(0x03, 0xA47D + 4u * (unsigned)i); }
static int dst(int i, int f) { return m5(0x1B, 0x8FBB + 4u * (unsigned)i + (unsigned)f); }   /* screen, room, x, y */
static int bit_of(int screen) { return fx(0xF2B2u + (unsigned)(screen & 7)); }
static int arena_rm(int screen) { return screen >= 8 && screen < 16 ? fx(0xD793u + (unsigned)screen) : -1; }
static int hub_screen(void) { return dst(0, 0); }
static uint8_t mask(void) { return mm6_wily5_refights(); }
/* the spawn list entry of pad i on stage $0E (bank $0E: $AA00 screen / $AA80 x / $AB00 y / $AB80 code) */
static int pad_code(int i)
{
    for (unsigned e = 0; e < 128; ++e) {
        int sc = m5(S5, 0xAA00 + e);
        if (sc == 0xFF) break;
        if (sc == pad_scr(i) && m5(S5, 0xAA80 + e) == pad_x(i) && m5(S5, 0xAB00 + e) == pad_y(i)) return m5(S5, 0xAB80 + e);
    }
    return -1;
}
/* pad i stands now (MM5's hub load: won pads not spawned; the exit only at $FF) */
static int pad_open(int i)
{
    int ds = dst(i, 0);
    if (pad_scr(i) != hub_screen()) return 1;
    if (arena_rm(ds) >= 0) return !(mask() & bit_of(ds));
    return mask() == 0xFF;
}

/* ---- MM5 anims (fixed $E33B[type] anim bank; MM5_ENEMIES_0-3.md "Anim bank") ----------------- */
typedef struct { int dy, dx, tile, attr, chr; } Spr5;
static int anim5(int type, int sub, int phase, int flags, Spr5 *out, int cap, int *nph, int *dur)
{
    unsigned ab = (unsigned)fx(0xE33Bu + (unsigned)type);
    #define RD(a) m5((a) >= 0xA000 ? ab + 1u : ab, (a))
    unsigned p = (unsigned)(RD(0x8600u + (unsigned)sub) | RD(0x8700u + (unsigned)sub) << 8);
    if (p < 0x8000 || p >= 0xC000) return 0;
    unsigned b0 = (unsigned)RD(p), alt = b0 & 0x80;
    *nph = (int)(b0 & 0x7F) + 1; *dur = RD(p + 1) + 1;
    unsigned fid = (unsigned)RD(p + 2 + (unsigned)(phase % *nph));
    if (!fid) return 0;
    unsigned q = (unsigned)(RD((alt ? 0x8100u : 0x8000u) + fid) | RD((alt ? 0x8300u : 0x8200u) + fid) << 8);
    int chr = RD(q), cnt = RD(q + 1) + 1, ps = RD(q + 2);
    unsigned pp = (unsigned)(RD(0x8400u + (unsigned)ps) | RD(0x8500u + (unsigned)ps) << 8);
    int n = 0;
    for (int i = 0; i < cnt && n < cap; ++i, ++n) {
        int dy = (int8_t)RD(pp + 2u * (unsigned)i), dx = (int8_t)RD(pp + 2u * (unsigned)i + 1);
        int a = RD(q + 4 + 2u * (unsigned)i);
        if (flags & 0x20) { dx = -8 - dx; a ^= 0x40; }
        out[n].dy = dy; out[n].dx = dx; out[n].tile = RD(q + 3 + 2u * (unsigned)i); out[n].attr = a & 0xE3; out[n].chr = chr;
    }
    #undef RD
    return n;
}
static int oam_uses(int id)                      /* [G2] a sprite below $8C (MM6's pass) shows tile id */
{
    for (int i = 0; i < R(0x8C) && i < 0x100; i += 4) if (R(0x0201 + i) == id && R(0x0200 + i) < 0xEF) return 1;
    return 0;
}
/* MM5 CHR tile -> one of our sprite tiles (TILE0..$FF), copied when it differs; -1 when all are taken */
static int s_map_n, s_map[3];
static int spr_tile(int chr, int tile)
{
    int key = chr << 8 | tile;
    for (int i = 0; i < s_map_n; ++i) if (s_map[i] == key) return TILE0 + i;
    /* [G2] an id MM6's pass already put in OAM this frame is not taken (MM6's own tile there: Star Man's arena,
     * stage 28, has its water bubble at $FF while the orb is out); runs over the pads, the orb and the 8 refights
     * found no other user of $FD-$FF on k 74 or stages 24-31 */
    while (s_map_n < 3 && oam_uses(TILE0 + s_map_n)) s_map[s_map_n++] = -1;
    if (s_map_n >= 3) return -1;
    const uint8_t *m = mm6_crossover_mm5();
    size_t len = 0;
    const uint8_t *ram = cyc_chr_ram(&len);
    int id = TILE0 + s_map_n;
    s_map[s_map_n++] = key;
    if (!m) return -1;
    const uint8_t *src = m + 0x40000u + (unsigned)chr * 0x400u + (unsigned)(tile & 0x3F) * 16u;
    if (ram && len >= 0x2000 && !memcmp(ram + 0x1000 + id * 16, src, 16)) return id;
    for (int i = 0; i < 16; ++i) cyc_mod_chr_poke((uint16_t)(0x1000 + id * 16 + i), src[i]);
    return id;
}
static void oam(int x, int y, int tile, int attr)
{
    int i = R(0x8C);
    if (i >= 0xFC || i < 4 || x < 0 || x > 0xFF || y < 0 || y >= 0xEF) return;
    W_(0x0200 + i, y); W_(0x0201 + i, tile); W_(0x0202 + i, attr); W_(0x0203 + i, x);
    W_(0x8C, i + 4);
}
static void draw5(int type, int sub, int flags, int wx, int y)
{
    Spr5 s[8];
    int nph = 1, dur = 1, n = anim5(type, sub, 0, flags, s, 8, &nph, &dur);
    if (!n) return;
    n = anim5(type, sub, (S.tick / dur) % nph, flags, s, 8, &nph, &dur);
    int cam = R(0x57) << 8 | R(0x56);
    for (int i = 0; i < n; ++i) {
        int t = spr_tile(s[i].chr, s[i].tile);
        if (t >= 0) oam(wx - cam + s[i].dx, y + s[i].dy, t, s[i].attr);
    }
}

/* ---- player ------------------------------------------------------------------------------------ */
static int player_free(void)
{
    int hp = R(0x03E5);
    return R(0x03A0) == 0x04 && R(0x0441) == 0x38 && R(0x04B4) == 0 && hp && !(hp & 0x80);
}
static int touch(int wx, int y, int shape)        /* F:$EF87 */
{
    int dx = abs((R(0x046F) << 8 | R(0x0486)) - wx), dy = abs(R(0x04CB) - y);
    return dx < fx(0xF0F1u + (unsigned)(shape & 0x3F)) && dy < fx(0xF0B1u + (unsigned)(shape & 0x3F));
}
static void beam_out(void)                        /* MM6's teleport out where he stands (38:923A) */
{
    S.beam = 1;
    S.hp = (uint8_t)(0x80 | R(0x03E5));
    W_(0x060D, 0); W_(0x0624, 0);
    W_(0x05DF, 0); W_(0x05F6, 0); W_(0x05B1, 0); W_(0x05C8, 0);
    W_(0x0413, 0x92); W_(0x042A, 0x3A);
}
/* CE58's clears for a stage loaded by $F0 = 2 (as mm6_hub.c) */
static void new_stage_clears(void)
{
    W_(0x0642, 0); W_(0xEF, 0); W_(0x06A0, 0); W_(0x069E, 0);
    W_(0x0684, 0); W_(0x0685, 0); W_(0x0686, 0);
    for (int i = 0x0650; i < 0x0670; ++i) W_(i, 0);
    for (int i = 0x0340; i < 0x0360; ++i) W_(i, 0);
}

/* ---- queries ----------------------------------------------------------------------------------- */
int mm6_wily5h_refight(void)
{
    return s_on && S.rm < 8 && cur() == 24 + S.rm && R(0x51) == 0 ? 24 + S.rm : -1;
}
int mm6_wily5h_beam_y(int k)
{
    if (!s_on || !S.land || R(0x51) != 0 || k != cur() || (k != W3 && !(S.rm < 8 && k == 24 + S.rm))) return -1;
    int floor = (S.ly + 9 + 12) & ~15;                           /* the landing's floor row top (stand y = floor - 12) */
    int y = floor - 0x0B - 15;                                   /* as mm6x5_beam_y */
    return y < 0x20 ? 0x20 : y;
}
static void reset(void) { memset(&S, 0, sizeof S); S.rm = NONE; S.tpad = NONE; }
void mm6_wily5h_leave(void) { uint8_t q = S.qa; reset(); S.qa = q; }

/* ---- CD84 -------------------------------------------------------------------------------------- */
static void to_w3(int page, int x, int y, int clears)
{
    if (clears) new_stage_clears();
    mm6_crossover_choose(W3);
    W_(0x51, 0);
    W_(0x0684, page); W_(0x0685, 0); W_(0x0686, 0);
    S.land = 1; S.lx = (uint8_t)x; S.ly = (uint8_t)(y - 9);
    W_(0xF0, 2);
}
int mm6_wily5h_result(void)
{
    if (!s_on || cyc_mod_isolated() || R(0x51) != 0) return 0;
    int k = cur(), f = R(0xF0), beam = S.beam;
    S.beam = 0; S.live = 0;
    if (S.rm < 8 && k == 24 + S.rm) {                               /* the arena */
        int sc = S.screen, hub = mm6_wily5_hub_page();
        S.rm = NONE; S.st = ST_NONE;
        if (f == 1) {                                               /* the orb's beam: the hub at the pad he took */
            to_w3(hub, m5(0x1B, 0x8FE3u + 2u * (unsigned)(sc & 7)), m5(0x1B, 0x8FE4u + 2u * (unsigned)(sc & 7)), 1);
            TR("refight screen %X: back to the hub (page %d), mask %02X\n", sc, hub, mask());
            return 1;
        }
        S.hp = 0; S.land = 0;
        if (f == 2) {                                               /* a death: the hub (MM5's checkpoint 2) */
            new_stage_clears();
            mm6_crossover_choose(W3);
            W_(0x0684, hub);
            TR("refight screen %X lost: the hub\n", sc);
            return 1;
        }
        mm6_crossover_choose(W3);                                   /* a game over: CONTINUE restarts Wily 3 */
        TR("refight screen %X: game over\n", sc);
        return 1;
    }
    if (k != W3 || f != 1 || !beam || S.tpad == NONE) return 0;
    int i = S.tpad, ds = dst(i, 0), rm = arena_rm(ds);
    S.tpad = NONE;
    if (rm >= 0 && mm6_crossover_stage_ready(24 + rm)) {            /* a refight */
        new_stage_clears();
        mm6_crossover_choose(24 + rm);
        W_(0x51, 0);
        W_(0x0684, mm6_crossover_boss_corridor(24 + rm) + 1);
        for (int c = 0; c < 3; ++c) S.pal1[c] = R(0x0375 + c);     /* Wily 3's sprite row 1 (the orb) */
        S.rm = (uint8_t)rm; S.screen = (uint8_t)ds; S.st = ST_FIGHT; S.body = 0;
        S.land = 1; S.lx = (uint8_t)dst(i, 2); S.ly = (uint8_t)(dst(i, 3) - 9);
        W_(0xF0, 2);
        TR("pad %d: refight, stage %d page %d\n", i, 24 + rm, R(0x0684));
        return 1;
    }
    int page = mm6_wily5_page_of(W3, ds);
    if (page < 0) return 0;
    to_w3(page, dst(i, 2), dst(i, 3), 0);
    TR("pad %d: page %d (screen %d) at %02X,%02X\n", i, page, ds, dst(i, 2), dst(i, 3));
    return 1;
}
void mm6_wily5h_stage_begin(void)
{
    if (!s_on || cyc_mod_isolated()) return;
    int k = cur();
    S.live = R(0x51) == 0 && (k == W3 || (S.rm < 8 && k == 24 + S.rm));
    S.beam = 0; S.tick = 0; s_map_n = 0;
    if (!S.live) { S.land = 0; S.hp = 0; if (k != W3) { S.rm = NONE; S.st = ST_NONE; } return; }
    static int qa_mask = 0;                                      /* QA: MM6_WILY5H_MASK=hex, once */
    if (!qa_mask && k == W3) { const char *e = getenv("MM6_WILY5H_MASK"); qa_mask = 1; if (e && *e) mm6_wily5_set_refights((uint8_t)strtoul(e, NULL, 16)); }
    /* a restart in the Press room (the exit pad set $0684 to it): MM6's beam comes down at x $80, over the
     * spikes; it comes down at the exit pad's landing x instead (1B:$8FBB[9]: x $20), READY kept */
    int press = mm6_wily5_page_of(W3, dst(9, 0));
    if (k == W3 && !S.land && press >= 0 && R(0x0684) == press) { S.land = 3; S.lx = (uint8_t)dst(9, 2); S.ly = (uint8_t)(dst(9, 3) - 9); }
    TR("stage %d loads at page %d (rm %d, mask %02X)\n", k, R(0x0684), S.rm == NONE ? -1 : S.rm, mask());
}

/* ---- the hub's packets (bank $0B $8000) -------------------------------------------------------- */
static void put_packets(const uint8_t *p, int len, int page)
{
    int dp = page - R(0x57);
    if (dp < 0 || dp > 1) return;
    size_t clen = 0;
    const uint8_t *ci = cyc_ppu_ciram(&clen);
    if (!ci || clen < 0x800) return;
    size_t nt = (size_t)((R(0xFA) + dp) & 1) * 0x400u;
    for (int i = 0; i + 3 <= len;) {
        int hi = p[i];
        if (hi < 0x20 || hi >= 0x30) break;
        unsigned a = ((unsigned)hi << 8 | p[i + 1]) & 0x3FF, n = (unsigned)p[i + 2] + 1;
        for (unsigned j = 0; j < n && i + 3 + (int)j < len; ++j)
            if (a + j < 0x400 && ci[nt + a + j] != p[i + 3 + j]) cyc_mod_ciram_upload(nt + a + j, &p[i + 3 + j], 1);
        i += 3 + (int)n;
    }
}
static void hub_draw(int page)
{
    uint8_t b[0x60];
    int tl = m5(0x0B, 0x8011) + 1, y0 = m5(0x0B, 0x8009);        /* 0B:$8010 LDY #$21; 0B:$8008 LDA #$15 */
    if (tl > (int)sizeof b) return;
    for (int bit = 0; bit < 8; ++bit) {
        if (!(mask() >> bit & 1)) continue;
        int y = y0 - 3 * bit;
        if (y < 0) break;
        for (int i = 0; i < tl; ++i) b[i] = (uint8_t)m5(0x0B, 0x80AB + (unsigned)i);
        int hi = m5(0x0B, 0x80CD + (unsigned)y), lo = m5(0x0B, 0x80CE + (unsigned)y);
        for (int r = 0; r < 4; ++r) { b[7 * r] = (uint8_t)hi; b[7 * r + 1] = (uint8_t)(lo + 0x20 * r); }
        b[0x1D] |= (uint8_t)m5(0x0B, 0x80CF + (unsigned)y);
        put_packets(b, tl, page);
    }
    if (mask() == 0xFF) {
        int n = 0;
        while (n < (int)sizeof b && m5(0x0B, 0x80E5 + (unsigned)n) != 0xFF) { b[n] = (uint8_t)m5(0x0B, 0x80E5 + (unsigned)n); ++n; }
        put_packets(b, n, page);
    }
}

/* [G2] 3E:DA11 (mm6_layer4.c on_probe, MM6's terrain probe; $4D / $4F = x, $4E = y): the open exit's collision. At
 * $6B = $FF the hub load (0B:$808F) copies 0B:$812C into MM5's override list $06BF ($43 = 0B:$8090's count): records
 * [screen, 32x32 block (row * 8 + column), 16x16 cell (y bit 4 * 2 + x bit 4), metatile]; MM5's probe (F:$C74E)
 * takes such a cell's collision from $B100[metatile] of stage $0E's tile bank (F:$D793: screens 0-7). Of the
 * capsule's column only its top row turns solid (1); the two below it turn foreground ($6: passable, as the stage
 * had them air) and the floor row stays solid; so the solid ones are answered here (solid: $11 >= 1, $13 = 0). */
int mm6_wily5h_probe(void)
{
    if (!s_on || cyc_mod_isolated() || R(0x51) != 0 || cur() != W3 || mask() != 0xFF) return 0;
    int x = R(0x4F) << 8 | R(0x4D), y = R(0x4E);
    if (y >= 0xF0) return 0;
    int blk = (y >> 5) * 8 + ((x & 255) >> 5), cell = ((y >> 4) & 1) * 2 + ((x >> 4) & 1);
    int n = m5(0x0B, 0x8090) / 4;                                   /* 0B:$808F LDY #$20: 8 records after the $FF */
    for (int i = 0; i < n; ++i) {
        unsigned r = 0x812Du + 4u * (unsigned)i;
        if (m5(0x0B, r + 1) != blk || m5(0x0B, r + 2) != cell || mm6_wily5_page_of(W3, m5(0x0B, r)) != x >> 8) continue;
        if ((m5(0x0E, 0xB100u + (unsigned)m5(0x0B, r + 3)) >> 4) != 1) return 0;
        if (R(0x11) < 1) W_(0x11, 1);
        W_(0x13, 0);
        return 1;
    }
    return 0;
}

/* ---- the arena --------------------------------------------------------------------------------- */
static int floor_at(int k, int wx, int y) { int t = mm6_crossover_mm2_tile(k, wx, y); return t == 1 || t == 5; }
static void orb_frame(int k)
{
    int wx = S.opage << 8 | S.ox;
    if (!S.olanded) {
        /* [G2] MM5's fall (03:$A4A3 -> F:$E7B7 with probe record $23): move by yvel first (F:$E979, the death set
         * it to $FF.00 by F:$EA1E: 1 px down), then gravity (F:$E9B7: - $A1 = $40, capped at $F9.00 = 7 px down),
         * then the probe at (x, y + $C838[$C807[$23]], 8): solid -> up by the probe's (y & 15) (F:$EEF7) */
        int dy = (int8_t)fx(0xC838u + (unsigned)fx(0xC807u + 0x23u));
        int v = S.ovy;
        int y = (S.oy << 8 | S.oysub) + v;
        int ny = y >> 8;
        v += 0x40; if (v > 0x700) v = 0x700;
        S.ovy = (uint16_t)v;
        if (ny + dy >= 0xF0 || floor_at(k, wx, ny + dy)) {
            if (ny + dy < 0xF0) ny = ((ny + dy) & ~15) - dy;
            S.oy = (uint8_t)ny; S.oysub = 0; S.olanded = 1;
            TR("orb landed at %02X:%02X,%02X\n", S.opage, S.ox, S.oy);
        } else { S.oy = (uint8_t)ny; S.oysub = (uint8_t)y; }
    }
    static int auto_orb = -1;
    if (auto_orb < 0) { const char *e = getenv("MM6_WILY5H_ORB"); auto_orb = e && *e == '1'; }
    if (!S.olanded || !player_free()) return;
    if (auto_orb && !touch(wx, S.oy, 0)) { W_(0x046F, S.opage); W_(0x0486, S.ox); }
    if (!touch(wx, S.oy, 0)) return;
    mm6_wily5_set_refights((uint8_t)(mask() | bit_of(S.screen)));   /* $6B |= $F2B2[screen & 7] */
    mm6_save_write();
    S.st = ST_FILL; S.fill = 10; S.ftick = 0;                      /* (03:$A4C4: $0468 = $0A) */
    fprintf(stderr, "[wily5h] refight screen %X won: mask %02X\n", S.screen, mask());
}
static void arena_frame(int k)
{
    if (S.st == ST_FIGHT) {
        int t8 = R(0x03A8);
        if (t8 && t8 != 0x93) {
            if (!S.body) {
                const char *e = getenv("MM6_WILY5_REFIGHT_HP");
                if (e) W_(0x03E5 + 8, atoi(e));
                TR("refight %d: fight (slot 8 type %02X, slot $16 type %02X)\n", S.rm, t8, R(0x03B6));
            }
            S.body = 1; S.bpage = R(0x046F + 8); S.bx = R(0x0486 + 8); S.by = R(0x04CB + 8);
        } else if (!t8 && S.body) {                              /* 0A:$A129 on stage $0E: the orb */
            TR("refight %d: boss down, coroutine slot $16 type %02X removed\n", S.rm, R(0x03B6));
            W_(0x03A0 + 0x16, 0);
            S.st = ST_ORB; S.opage = S.bpage; S.ox = S.bx; S.oy = S.by; S.oysub = R(0x04E2 + 8); S.ovy = 0x100; S.olanded = 0;   /* [G2] the sub y kept, as MM5 (F:$F2C4 leaves $0360) */
            for (int c = 0; c < 3; ++c) W_(0x0375 + c, S.pal1[c]);
        }
    }
    if (S.st == ST_ORB) orb_frame(k);
    if (S.st == ST_FILL) {                                       /* player state $17 (1B:$8A5E) */
        b2w_lock_input(1);
        if (R(0x03E5) >= 0x1B || !S.fill) {
            b2w_lock_input(0);
            mm6_music_mm5_sfx(0x35);
            S.st = ST_BEAM; S.tpad = NONE;
            beam_out();
            return;
        }
        if (!(S.ftick++ & 3)) { mm6_music_mm5_sfx(0x26); W_(0x03E5, R(0x03E5) + 1); S.fill--; }
    }
}

/* ---- frame ------------------------------------------------------------------------------------- */
static int qa_pad(void)
{
    static int n = -1, list[16];
    if (n < 0) {
        const char *e = getenv("MM6_WILY5H_PADS");
        n = 0;
        while (e && *e && n < 16) { char *end; list[n++] = (int)strtol(e, &end, 10); e = *end == ',' ? end + 1 : ""; }
    }
    return S.qa < n ? list[S.qa] : -1;
}
void mm6_wily5h_frame(void)
{
    if (!s_on || cyc_mod_isolated() || R(0x51) != 0 || !S.live) return;
    int k = cur();
    if (k != W3 && !(S.rm < 8 && k == 24 + S.rm)) return;
    if (R(0xF0) != 0) return;
    S.tick++;
    if ((S.hp & 0x80) && R(0x03A0) == 0x04) { W_(0x03E5, S.hp & 0x7F); S.hp = 0; }
    /* MM6's rise after the teleport out (2 px a frame to y < 8, then $F0 = 1) ends at once */
    if (S.beam && R(0x03A0) == 0x04 && (R(0x0624) & 0x80) && R(0x04CB) >= 8 && R(0x04CB) < 0xF0) W_(0x04CB, 4);
    /* the landing: READY cut to its last frame, the beam moved down to 9 px above his place */
    if (S.land == 1 && R(0x03A0) == 0x03) {
        unsigned c = (unsigned)R(0x0413) << 8 | R(0x042A);
        if (S.hp & 0x80) W_(0x03E5, S.hp & 0x7F);
        if (R(0x0486) != S.lx) { W_(0x0486, S.lx); W_(0x9F, S.lx); }
        if (c == 0x8DFD && R(0x05B1) > 1) W_(0x05B1, 1);
        else if (c != 0x8DFD && c != 0x8DE2 && R(0x04CB) <= 0x30 && R(0x04CB) < S.ly) { W_(0x04CB, S.ly); S.land = 2; }
    }
    if (S.land == 3 && R(0x03A0) == 0x03 && R(0x0486) != S.lx) { W_(0x0486, S.lx); W_(0x9F, S.lx); }   /* with READY */
    if ((S.land == 2 && R(0x03A0) != 0x03) || (S.land == 3 && R(0x03A0) == 0x04)) S.land = 0;           /* landed: the beam's floor test is the page's again */
    if (S.beam) return;
    if (k != W3) { arena_frame(k); return; }
    int page = R(0x57), hub = mm6_wily5_hub_page();
    if (page == hub) hub_draw(page);
    if (S.land || !player_free() || R(0x56) != 0) return;
    int want = qa_pad();
    for (int i = 0; i < npads(); ++i) {
        if (mm6_wily5_page_of(W3, pad_scr(i)) != R(0x046F) || !pad_open(i)) continue;
        int wx = R(0x046F) << 8 | pad_x(i);
        if (want == i) { W_(0x0486, pad_x(i)); W_(0x04CB, pad_y(i) | 4); }
        int code = pad_code(i);
        if (!touch(wx, pad_y(i), code >= 0 ? m5(0x1B, 0x9B62u + (unsigned)code) : 6)) continue;
        if (want == i) S.qa++;
        W_(0x0486, pad_x(i)); W_(0x04CB, pad_y(i) | 4);            /* snapped to the pad (03:$A43C) */
        S.tpad = (uint8_t)i;
        mm6_music_mm5_sfx(0xF1);                                   /* [G2] 03:$A450: MM5's driver: stop all */
        beam_out();
        TR("pad %d touched at %02X:%02X,%02X -> screen %d\n", i, R(0x046F), R(0x0486), R(0x04CB), dst(i, 0));
        return;
    }
}

/* ---- the object pass ended (3F:E27A): pads' lights, the orb ------------------------------------- */
void mm6_wily5h_sprites(void)
{
    s_map_n = 0;                                                 /* (tile ids picked afresh each frame) */
    /* [G2] MM5's beams are silent but for its own requests ($F1 at a pad, 03:$A450; $35 after the refill,
     * 1B:$8A95): MM6's teleport-out sound ($DC = $3A, 3E:DFC1, queued in this pass) is dropped */
    if (s_on && S.beam && R(0xDC) == 0x3A) W_(0xDC, 0xFF);
    if (!s_on || cyc_mod_isolated() || R(0x51) != 0 || !S.live || R(0xF0) != 0) return;
    int k = cur();
    if (S.rm < 8 && k == 24 + S.rm) {
        if (S.st == ST_ORB || S.st == ST_FILL) draw5(0xB0, 0x74, 0, S.opage << 8 | S.ox, S.oy);
        return;
    }
    if (k != W3 || S.beam) return;
    for (int i = 0; i < npads(); ++i) {
        int pg = mm6_wily5_page_of(W3, pad_scr(i));
        if (pg < 0 || (pg != R(0x57) && pg != R(0x57) + 1) || !pad_open(i)) continue;
        int code = pad_code(i);
        draw5(0xAF, code >= 0 ? m5(0x1B, 0x9BF2u + (unsigned)code) : 0x6A, code >= 0 ? m5(0x1B, 0x9A42u + (unsigned)code) : 0, pg << 8 | pad_x(i), pad_y(i));
    }
}

/* ---- savestate --------------------------------------------------------------------------------- */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S) return -1;
    S.version = SS_VERSION;
    memcpy(out, &S, sizeof S);
    return (int)sizeof S;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof S && in[0] == SS_VERSION); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    reset();
    if (len) memcpy(&S, in, sizeof S);
    s_map_n = 0;
    return 1;
}
void mm6_wily5h_enable(int on) { s_on = on; reset(); s_map_n = 0; }
void mm6_wily5h_register(void)
{
    reset();
    nes_mod_register_savestate_hook("mm6.wily5h", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.wily5h", ss_valid);
}
