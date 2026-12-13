/* Wave Man's stage (crossover 25 = MM5 stage 1): the pipe ride and the jet-ski run, which change
 * the PLAYER's own state (MM5 player states $0B, $0D, 4 and $0E). The objects that start them are
 * mm6_enemies5_wave.c's ($05 pipe entrance, $42 jet-ski start); the stage tick calls
 * mm6_ski5_tick() every frame. Numbers from the MM5 code (bank $1B player states, fixed $C9DD).
 *
 * Pipe ($0B, 1B:862E): the $05 trigger puts the player at its position behind the BG and moves
 * him 4 px/f along MM5's waypoint table 1B:$8F0B ([screen, x, y, new dir or $FF = exit]; path 0
 * when he was put at y $90, else path $20), out with yvel 4 down. MM6's player routine is
 * skipped meanwhile (3F:E482 for slot 0: mm6.ski5.player); the screen changes are MM6's own
 * down transitions (the page's scroll object, y >= $E3), after which the walk goes on (a
 * waypoint passed on its axis is snapped to). Each turn plays MM5's pipe sound $1F on MM5's own
 * driver (mm6_music_mm5_sfx). The sprite is MM5's anim 7 (arms up), drawn behind the BG.
 *
 * Jet ski:
 * - WALK ($0D, 1B:8696): the $42 object's first frame (player in state 0): the player walks right
 *   at 1.297 (MM6's walk speed is the same), jumping 5.00 whenever he is on the ground at x >= $A0
 *   (input injected at 3F:E41C: Right, A), until he touches the ski (MM5 contact box 16 x 20).
 *   At the start (05:A4B0) MM5 queues $F1 (stop the sound effects: MM6's driver and MM5's get it)
 *   and equips the buster ($32 = 0; here the host's equip steps, force_buster), given back never.
 * - RIDE (sub $1D): at the ski's position he rides right at 1.297 without gravity until he
 *   reaches MM5 screen 14.
 * - SKI (state 4, 1B:83DF): gravity, A jumps 5.00 (MM6's own jump with the speed replaced,
 *   38:80EF mm6.ski5.jump), releasing A while rising zeroes the yvel, Right 1.297 / Left 1.0 (raw x moves, the
 *   pad's L/R/U/D are hidden from MM6), always facing right, the buster. In MM5 rooms 8 and 10
 *   (fixed $C9DD) the player also moves +3 px/f and the camera 3 px/f (38:8C09 mm6.ski5.cam: MM6's
 *   own scroll routine is run with a speed of 3 by giving its camera follow a fake player x for
 *   that call; 38:8EF7 mm6.ski5.cam-end puts the real x back), up to MM5's stops: screen $23 / $3F
 *   at fine x 0. The parallax: MM5's IRQ bands (line $41: x = $79, line $91: the camera's; the top
 *   at x = $78; $78 += 1, $79 += 2 per scrolled frame) through mm6_layer4 (topx / splits).
 * - The long rooms: MM6 has 32 pages, so room 8 (MM5 screens 14-35) has 7 pages and room 10
 *   (37-63) 6 (mm6x5_build): first and last screen, the inner pages all of layout $0F. When the
 *   camera reaches the third page from the end while virtual screens are left, everything (camera,
 *   player, objects) moves back one page and the wrap counter goes up: inner page p shows MM5
 *   screen first + (p - first page) + wraps. The objects of the inner screens are not in MM6's
 *   list (their pages show an empty screen of the same layout); they are spawned here from the MM5
 *   list as the virtual right edge (camera + 256) passes them.
 * - JUMP OFF ($0E, 1B:86E3): landing on screen $40 (64): auto-walk right; past x $4C on the ski he
 *   leaves it there (a $42 object in its "left" phase, MM5 type $1E sub $10) and jumps 5.00; at
 *   screen $41 control comes back.
 * - Sprite: MM5's player anims $1D (on the water, 16 x 6 frames) / $1E (in the air) / 7 (pipe) from
 *   the player's anim bank $12, tiles from the frame's CHR-ROM 1 KB bank (3 / 3 / 1), drawn at 3F:E1E1 (mm6.ski5.draw) in MM6's
 *   tiles $20-$43 (Mega Man's body tiles; the player's own sprite is hidden meanwhile and the tiles
 *   are given back from his form gfxset afterwards).
 * State: the savestate record "mm6.jetski5" (s); the fake x lives inside one routine call only. */
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mm6_crossover5.h"
#include "mm6_layer4.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include "mm6_proto.h"
#include "cyc_core.h"
#include "mm6_music.h"
#include "mm6_set4.h"
#include "mm6_weapons.h"
#include <stdio.h>
#include <string.h>

#define WAVE 25
#define TILE0 0x20                  /* MM6 sprite tile of MM5 chr 28 */
#define CHR0 28
#define NCHR 36
#define AUTO_SPEED 3

enum { M_OFF = 0, M_WALK, M_RIDE, M_SKI, M_OFFSKI, M_PIPE };

typedef struct {
    uint8_t mode, onski, anim, tiles;  /* tiles: 1 while $20-$43 hold the ski, n > 1 = frames to give them back */
    uint8_t run, wraps, b78, b79;      /* run: the MM5 room of the wrap pages (8 / 10), 0 = none */
    uint8_t pipe_i, pipe_dir, held, ski_y;
    uint16_t vedge;                    /* virtual right edge spawned up to (MM5 screen * 256 + x) */
    uint8_t ysub, lift;                /* ysub: $05B1 at this frame's tick (mm6.ski5.jump); lift: the ridden
                                          bubble's x while an up scroll it started runs (bubble_up) */
} Ski;
static Ski s;
static uint8_t s_fake, s_realx;        /* transient: inside one call of 38:8C09 */
static int s_p0 = -1;                  /* transient: OAM index before slot 0's sprites */
static uint8_t s_fake94;               /* transient: inside one up-scroll test (the original $94 + 1) */
int mm6_wave_bubble_ridden(void);
int mm6_wave_bubble_lift(int x, int y);

static const uint8_t *m5(void) { return en_mm5(); }
static uint8_t rb(unsigned bank, unsigned addr) { return m5()[bank * 0x2000u + (addr & 0x1FFFu)]; }
static int here(void)
{
    return !cyc_mod_isolated() && mm6_crossover_current() == WAVE && R(0x51) == 0 && m5() && mm6x5_layout(1);
}

/* ---- rooms, pages, virtual screens ----------------------------------------- */
typedef struct { int fp, lp, fs, ls; } Run;
static int room_first_screen(int room)
{
    int sc = 0;
    for (int r = 0; r < room; ++r) { uint8_t d = rb(1, 0xA950u + (unsigned)r); sc += d ? (d & 0x1F) + 1 : 0; }
    return sc;
}
static int run_info(int room, Run *r)
{
    const M4Layout *L = mm6x5_layout(1);
    if (!L || (room != 8 && room != 10)) return 0;
    r->fp = r->lp = -1;
    for (int p = 0; p < L->pages; ++p) if (L->section[p] == room) { if (r->fp < 0) r->fp = p; r->lp = p; }
    r->fs = room_first_screen(room);
    r->ls = room_first_screen(room + 1) - 1;
    return r->fp >= 0 && r->lp - r->fp >= 4 && r->ls - r->fs >= r->lp - r->fp;
}
static int section_of(int page)
{
    const M4Layout *L = mm6x5_layout(1);
    return L && page >= 0 && page < L->pages ? L->section[page] : -1;
}
/* MM5 screen of MM6 page p (the wraps of the current run counted) */
static int vscreen(int p)
{
    const M4Layout *L = mm6x5_layout(1);
    if (!L || p < 0 || p >= L->pages) return -1;
    Run r;
    if (s.run && L->section[p] == s.run && run_info(s.run, &r)) {
        if (p == r.fp) return r.fs;
        if (p == r.lp) return r.ls;
        return r.fs + (p - r.fp) + s.wraps;
    }
    return (uint8_t)L->screen[p];
}
int mm6_ski5_vscreen(int page)
{
    if (!here()) return -1;
    return vscreen(page);
}
int mm6_ski5_mode(void) { return here() ? s.mode : 0; }

static int pl_x(void) { return R(O_XPAGE) << 8 | R(O_X); }
static int grounded(void) { return R(0xAD) != 0; }

/* ---- tiles ---------------------------------------------------------------- */
static uint8_t prg6(unsigned bank, unsigned addr) { return (uint8_t)mm6_controls_prg(bank, addr); }
static void tiles_in(unsigned bank)                   /* the frame record's CHR-ROM 1 KB bank (ski 3, pipe 1) */
{
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    const uint8_t *rom = m5() + 0x40000u + (bank & 0xFFu) * 0x400u;
    for (int i = 0; i < NCHR; ++i) {
        const uint8_t *src = rom + (unsigned)(CHR0 + i) * 16u;
        uint16_t at = (uint16_t)(0x1000 + (TILE0 + i) * 16);
        if (!chr || len < 0x2000 || memcmp(chr + at, src, 16))
            for (int b = 0; b < 16; ++b) cyc_mod_chr_poke((uint16_t)(at + b), src[b]);
    }
    s.tiles = 1;
}
/* $20-$43 back to Mega Man's form gfxset (3F:96C7 table, 37:8000 descriptors, as 3E:C95C) */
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
static int overlay(void) { return s.mode == M_RIDE || s.mode == M_SKI || s.mode == M_PIPE || (s.mode == M_OFFSKI && s.onski); }

/* ---- MM5 player frames (anim bank $12: descriptors $8600/$8700, records $8000-$8300, positions $8400/$8500) */
static uint8_t ab(unsigned addr) { return rb(addr < 0xA000 ? 0x12 : 0x13, addr); }
static int frame_of(int sub, int t, unsigned *rec)
{
    unsigned d = ab(0x8600u + (unsigned)sub) | ab(0x8700u + (unsigned)sub) << 8;
    if (d < 0x8000 || d >= 0xC000) return 0;
    uint8_t h = ab(d);
    int last = h & 0x7F, dur = ab(d + 1) + 1;
    int st = (t / dur) % (last + 1);
    int fid = ab(d + 2 + (unsigned)st);
    if (!fid) return 0;
    unsigned lo = h & 0x80 ? 0x8100 : 0x8000;
    *rec = ab(lo + (unsigned)fid) | ab(lo + 0x200 + (unsigned)fid) << 8;
    return *rec >= 0x8000 && *rec < 0xC000;
}
/* right: MM5's flag $40 (facing right: x mirrored, -8 - x); behind: its flag $10 (behind the BG) */
static void draw_frame(int sub, int t, int right, int behind)
{
    unsigned r;
    if (!frame_of(sub, t, &r)) return;
    tiles_in(ab(r));
    int n = ab(r + 1) + 1, pos = ab(r + 2);
    unsigned pp = ab(0x8400u + (unsigned)pos) | ab(0x8500u + (unsigned)pos) << 8;
    int sx = pl_x() - (R(0x57) << 8 | R(0xF7)), sy = R(O_Y) - R(0xF9);
    if (R(O_YPAGE) || sx < 0 || sx > 255) return;
    for (int i = 0; i < n; ++i) {
        int c = ab(r + 3 + 2 * (unsigned)i), at = ab(r + 4 + 2 * (unsigned)i);
        int dy = (int8_t)ab(pp + 2 * (unsigned)i), dx = (int8_t)ab(pp + 2 * (unsigned)i + 1);
        c &= 0x3F;
        if (c < CHR0 || c >= CHR0 + NCHR) continue;
        int x = right ? sx - 8 - dx : sx + dx, y = sy + dy;
        if (x < 0 || x > 255 || y < 0 || y >= 240) continue;
        int o = R(0x8C);
        if (o >= 0xFC) return;
        W(0x0200 + o, y); W(0x0201 + o, TILE0 + c - CHR0); W(0x0202 + o, (at & 0xE3) ^ (right ? 0x40 : 0) ^ (behind ? 0x20 : 0)); W(0x0203 + o, x);
        W(0x8C, o + 4);
    }
}

/* ---- virtual spawning --------------------------------------------------------- */
static int v_of_real(const Run *r, int rx)
{
    int p = rx >> 8;
    if (p < r->fp || p > r->lp) return vscreen(p) * 256 + (rx & 255);
    return vscreen(p) * 256 + (rx & 255);
}
static int real_of_v(const Run *r, int vx)
{
    int vs = vx >> 8, p;
    if (vs == r->fs) p = r->fp;
    else if (vs == r->ls) p = r->lp;
    else p = r->fp + (vs - r->fs - s.wraps);
    if (p <= r->fp && vs != r->fs) return -1;
    if (p >= r->lp && vs != r->ls) return -1;
    return p * 256 + (vx & 255);
}
static void spawn_virtual(const Run *r, int from, int to)
{
    const uint8_t *b = m5() + 1u * 0x2000u, *t = m5() + 0x1Bu * 0x2000u;
    for (int i = 0; i < 128 && b[0x0A00 + i] != 0xFF; ++i) {
        int sc = b[0x0A00 + i], code = b[0x0B80 + i];
        if (code >= 0xC0 || sc <= r->fs || sc >= r->ls) continue;    /* first / last screens: MM6's own list */
        int vx = sc * 256 + b[0x0A80 + i];
        if (vx <= from || vx > to) continue;
        int rx = real_of_v(r, vx);
        if (rx < 0) continue;
        uint8_t type = t[0x1AD2 + code];
        int sl = en_spawn(WAVE, type, rx, b[0x0B00 + i], pl_x() > rx ? 0 : 1);
        if (sl >= 0 && type == 0xB6) W(O_AUX + sl, t[0x1BF2 + code]);   /* a Beat plate: its letter (placed_sub) */
    }
}
/* everything one page back: camera, player, objects (not the scroll object) */
static void wrap(void)
{
    W(0x57, R(0x57) - 1);
    for (int sl = 0; sl < SCROLL_SLOT; ++sl) if (R(O_TYPE + sl)) W(O_XPAGE + sl, R(O_XPAGE + sl) - 1);
    ++s.wraps;
}

/* ---- the camera hook (38:8C09 / 8EF7) ------------------------------------------- */
static int autoscroll_room(void)
{
    int sec = section_of(R(O_XPAGE));
    return s.mode == M_SKI && (sec == 8 || sec == 10);
}
static int scroll_speed(void)
{
    Run r;
    if (!s.run || !run_info(s.run, &r)) return AUTO_SPEED;
    int cam = CAM_X, stop = r.lp * 256;
    if (s.wraps < (r.ls - r.fs) - (r.lp - r.fp)) return AUTO_SPEED;
    return cam >= stop ? 0 : stop - cam < AUTO_SPEED ? stop - cam : AUTO_SPEED;
}
static int on_cam(uint16_t a)
{
    (void)a;
    s_fake = 0;
    { int r4 = mm6_set4_cam(); if (r4 >= 0) return r4; }   /* [H4] MM4 Cossack 3's autoscroll (mm6_set4.c) */
    if (!here() || !autoscroll_room()) return 0;
    int sp = scroll_speed();
    s_realx = R(O_X);
    if (!sp) { W(0x9F, s_realx); return 1; }
    uint8_t fx = (uint8_t)(R(0x56) + 0x81);
    W(O_X, fx); W(0x9F, fx - sp); s_fake = 1;
    if (s.run == section_of(R(0x57)) || s.run == section_of(R(0x57) + 1)) { s.b78 += 1; s.b79 += 2; }
    return 0;
}
static int on_cam_end(uint16_t a)
{
    (void)a;
    mm6_set4_cam_end();                                     /* [H4] */
    if (s_fake) { W(O_X, s_realx); W(0x9F, s_realx); s_fake = 0; }
    return 0;
}
/* ---- the bubble ride up (3E:D5CD / D60E, mm6.ski5.up-left / -right; D5D3 / D614 -end) ---------
 * MM5 scrolls up when the player is above y 8 on a platform (fixed $CD57), MM6 only while he climbs
 * ($94 == 4, y < $0B): standing on a rising bubble of either kind (mm6_enemies5_wave.c; MM5's $37) above
 * y 8, $94 reads 4 for that test only. MM6's scroll then deletes every object; the tick puts a bubble
 * of the same kind (a kind B keeps its pop countdown) back under him at the old one's x once it is
 * over (he is at the new page's bottom, y >= $C0). */
static void unfake94(void) { if (s_fake94) { W(0x94, s_fake94 - 1); s_fake94 = 0; } }
static int on_up(uint16_t a)
{
    (void)a;
    unfake94();
    if (!here() || s.mode != M_OFF || R(0x94) == 4 || R(O_YPAGE) || R(O_Y) >= 8) return 0;
    int sl = mm6_wave_bubble_ridden();
    if (sl < 0) return 0;
    s_fake94 = (uint8_t)(R(0x94) + 1); W(0x94, 4);
    s.lift = R(O_X + sl);
    return 0;
}
static int on_up_end(uint16_t a) { (void)a; unfake94(); return 0; }
static void bubble_up(void)
{
    if (R(0x58) || R(O_YPAGE) || R(O_Y) < 0xC0) return;    /* the scroll still runs */
    mm6_wave_bubble_lift(R(O_XPAGE) << 8 | s.lift, R(O_Y));
    s.lift = 0;
}

/* MM6's jump (38:80EF, $05C8:$05B1 = $FA.CC just set) -> MM5's 5.00; MM6's yvel fraction is always $xC,
 * so its re-entry at 80EA (fraction = $CC) is undone with the fraction of this frame's tick */
static int on_jump(uint16_t a)
{
    (void)a;
    if (!here() || (s.mode != M_SKI && s.mode != M_WALK && s.mode != M_OFFSKI)) return 0;
    if (R(0x05C8) == 0xFA && R(0x05B1) == 0xCC) { W(0x05C8, 0xFB); W(0x05B1, 0x00); }
    else if (R(0x05B1) == 0xCC) W(0x05B1, s.ysub);        /* its mid-air entry 38:80B4 -> 80EA: the fraction kept */
    return 0;
}
/* the object pass's call of slot 0 (3F:E482 from E450): skipped during the pipe ride */
static int on_player(uint16_t a)
{
    (void)a;
    if (!here() || s.mode != M_PIPE || R(0x8F) != 0) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    unsigned ret = (unsigned)(R(0x0100 + ((r.s + 1) & 0xFF)) | R(0x0100 + ((r.s + 2) & 0xFF)) << 8) + 1;
    return ret == 0xE453;
}
static int on_draw(uint16_t a)
{
    (void)a;
    if (!here()) return 0;
    if (s.tiles && !overlay()) {                            /* the last MM5 sprites have reached the screen: */
        if (s.tiles == 1) s.tiles = 3;                      /* $20-$43 back two frames later */
        if (--s.tiles == 1) { tiles_back(); s.tiles = 0; }
        return 0;
    }
    if (!overlay() || !R(O_TYPE)) return 0;
    int pipe = s.mode == M_PIPE;                            /* (MM6's player routine is skipped: no blink) */
    if (!pipe && (R(O_FLAGS) & 1)) return 0;                /* MM6's blink: not drawn this frame */
    W(O_FLAGS, R(O_FLAGS) | 1);                             /* MM6's own sprite hidden (its update clears it) */
    int air = s.mode == M_SKI || s.mode == M_OFFSKI ? !grounded() : 0;
    if (pipe) draw_frame(0x07, 0, R(O_FLAGS) & 0x40, 1);    /* 1B:862E: anim 7, behind the BG (0A:A693) */
    else draw_frame(air ? 0x1E : 0x1D, s.anim, 1, 0);
    return 0;
}
/* slot 0's sprites behind the BG during the pipe ride (3F:E263 / E266, X = slot) */
static int on_obj(uint16_t a)
{
    (void)a;
    s_p0 = -1;
    if (!here() || s.mode != M_PIPE) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    if (r.x == 0) s_p0 = R(0x8C);
    return 0;
}
static int on_obj_end(uint16_t a)
{
    (void)a;
    if (s_p0 < 0) return 0;
    for (int i = s_p0; i < R(0x8C); i += 4) W(0x0202 + i, R(0x0202 + i) | 0x20);
    s_p0 = -1;
    return 0;
}

/* ---- starts (from the objects) ------------------------------------------------------ */
/* MM5 05:A4C1: weapon $32 = 0 (the buster), slots 1-4 (its shots) deleted; nothing given back later.
 * Here the host's equip(0, cancel) (mm6_host.c) by its exported steps: the firing task and the
 * shots (slots 1-7) cancelled, $0699 = 0, the base graphics and palette back. */
static void force_buster(void)
{
    W(0xA5, 0xFF); W(0x9E, 0); W(0x22, 0);
    for (int sl = 1; sl <= 7; ++sl) W(O_TYPE + sl, 0);
    if (!R(0x0699)) return;
    if (R(0x0699) > 9) mm6_weapons_leave();
    W(0x0699, 0);
    W(0xAE, prg6(0x38, 0x96CA));
    mm6_controls_restore_graphics();
    mm6_controls_restore_palette();
}
int mm6_ski5_begin(void)                         /* $42's first frame: 1 = taken (player state 0) */
{
    if (!here() || s.mode != M_OFF) return 0;
    SOUND(0xF1);                                 /* A4B0: $F1 = stop the effects (MM6's on MM6's driver, */
    mm6_music_mm5_sfx(0xF1);                     /* MM5's on MM5's) */
    force_buster();
    s.mode = M_WALK; s.anim = 0;
    return 1;
}
void mm6_ski5_board(int x, int y)                /* the player touched the ski at (x, y) */
{
    if (!here() || s.mode != M_WALK) return;
    W(O_XPAGE, x >> 8); W(O_X, x); W(O_Y, y); W(O_YSUB, 0); W(0x05C8, 0); W(0x05B1, 0);
    s.mode = M_RIDE; s.ski_y = (uint8_t)y; s.anim = 0;
}
int mm6_ski5_pipe(int x, int y)                  /* the $05 trigger at (x, y): 1 = taken */
{
    if (!here() || s.mode != M_OFF) return 0;
    W(O_XPAGE, x >> 8); W(O_X, x); W(O_Y, y); W(O_XSUB, 0); W(O_YSUB, 0);
    /* MM6's camera follow is in the skipped player routine: when the trigger is touched with the
     * camera still a few px short of the entrance's page, finish it as its clamp (3E:DCFE) would.
     * Left at e.g. $F9, MM6's down transition draws the next page a page off the screen. */
    if (R(0x57) + 1 == (x >> 8) && R(0x56) >= 0xF0) { W(0x57, x >> 8); W(0x56, 0); W(0xF7, 0); }
    s.mode = M_PIPE; s.pipe_i = y == 0x90 ? 0 : 0x20; s.pipe_dir = 1;
    return 1;
}

static void reset(void)
{
    if (s.tiles) tiles_back();
    memset(&s, 0, sizeof s);
}

/* the pipe: 4 px/f by dir (1 right, 2 left, 4 down, 8 up) to the waypoint */
static void pipe(void)
{
    const M4Layout *L = mm6x5_layout(1);
    unsigned w = 0x8F0Bu + s.pipe_i;
    int sc = rb(0x1B, w), wx = rb(0x1B, w + 1), wy = rb(0x1B, w + 2), nd = rb(0x1B, w + 3);
    int page = R(O_XPAGE), x = R(O_X), y = R(O_Y);
    int on = L && page < L->pages && (uint8_t)L->screen[page] == sc;
    int d = s.pipe_dir;
    if (d & 3) {
        int nx = x + (d & 1 ? 4 : -4);
        if (on && y == wy && ((d & 1) ? x < wx && nx >= wx : x > wx && nx <= wx)) nx = wx;
        x = nx;
    } else {
        int ny = y + (d & 4 ? 4 : -4);
        if (on && x == wx && ((d & 4) ? y < wy && ny >= wy : y > wy && ny <= wy)) ny = wy;
        y = ny < 0 ? 0 : ny > 0xEF ? 0xEF : ny;
    }
    W(O_X, x); W(O_Y, y);
    if (!(on && x == wx && y == wy)) return;
    if (nd & 0x80) {                                     /* exit: in front again, state 0, yvel 4 down */
        s.mode = M_OFF;
        W(O_FLAGS, R(O_FLAGS) & ~1);                     /* MM6's sprite drawn again (on_draw hid it) */
        W(0x05C8, 4); W(0x05B1, 0); W(0x9F, x);
        return;
    }
    s.pipe_dir = (uint8_t)nd; s.pipe_i = (uint8_t)(s.pipe_i + 4);
    mm6_music_mm5_sfx(0x1F);                             /* 866E: the pipe sound on each turn */
}

void mm6_ski5_tick(void)
{
    if (!here()) return;
    if (!en_player_placed() || R(O_TYPE) == 0 || (R(O_HP) & 0x80)) { if (s.mode || s.tiles) reset(); return; }
    int ppage = R(O_XPAGE), sec = section_of(ppage);
    if (s.lift) bubble_up();
    if (s.mode == M_PIPE) { pipe(); return; }
    if (s.mode == M_OFF) { s.run = 0; s.wraps = 0; return; }
    ++s.anim;
    s.ysub = R(0x05B1);
    uint8_t held = R(0x40), pressed = R(0x42);
    if (s.mode == M_WALK || s.mode == M_RIDE || s.mode == M_OFFSKI) {
        /* auto-walk: Right; A when on the ground at x >= $A0 (walk, the jump-off), held while rising */
        uint8_t h = 0x01, p = 0;
        int jump = s.mode == M_WALK && grounded() && R(O_X) >= 0xA0;
        if (s.mode == M_OFFSKI && s.onski && vscreen(ppage) == 0x40 && R(O_X) > 0x4C && grounded()) {
            W(O_X, 0x4C);
            int sl = en_spawn(WAVE, 0x42, pl_x(), R(O_Y), 1);
            if (sl >= 0) W(O_PHASE + sl, 0x8A);           /* mm6_enemies5_wave.c: the left-behind ski ($1E) */
            s.onski = 0; jump = 1;
        }
        if (jump) { h |= 0x80; p |= 0x80; }
        if (s.mode != M_RIDE && (int8_t)R(0x05C8) < 0) h |= 0x80;
        W(0x40, (held & 0x10) | h); W(0x42, (pressed & 0x10) | p);
        if (s.mode == M_RIDE) {                           /* on the ski: no gravity */
            W(O_Y, s.ski_y); W(O_YSUB, 0); W(0x05C8, 0); W(0x05B1, 0);
            if (vscreen(ppage) >= 14) { s.mode = M_SKI; }
        }
        if (s.mode == M_OFFSKI && vscreen(ppage) >= 0x41) { s.mode = M_OFF; s.onski = 0; }
        W(O_FLAGS, R(O_FLAGS) | 0x40);
        return;
    }
    /* SKI (state 4) */
    s.held = held & 3;
    W(0x40, held & 0xF0); W(0x42, pressed & 0xF0);
    if (!(held & 0x80) && (int8_t)R(0x05C8) < 0) { W(0x05C8, 0); W(0x05B1, 0); }   /* 83DF: A released rising -> yvel 0 */
    W(O_FLAGS, R(O_FLAGS) | 0x40);                        /* always facing right */
    int auto_on = sec == 8 || sec == 10;
    if (auto_on && s.run != sec) {
        Run r;
        if (run_info(sec, &r)) { s.run = (uint8_t)sec; s.wraps = 0; s.b78 = s.b79 = 0; s.vedge = (uint16_t)(v_of_real(&r, CAM_X) + 256); }
    }
    /* x: +3 in rooms 8 / 10, Right 1.297 ($01.4C) / Left 1.0 */
    int v = auto_on ? 0x300 : 0;
    if (s.held & 2) v -= 0x100; else if (s.held & 1) v += 0x14C;
    int x = (pl_x() << 8 | R(O_XSUB)) + v;
    int minx = (CAM_X + 0x10) << 8, maxx = (CAM_X + 0xF2 + (auto_on ? scroll_speed() : 0)) << 8;
    if (v < 0x300 && x < minx) x = minx;                 /* MM5 1B:9859: screen x [$10, $F2] (the camera */
    if (auto_on && scroll_speed() && maxx > (((CAM_X >> 8) + 1) << 16 | 0xEF00))
        maxx = ((CAM_X >> 8) + 1) << 16 | 0xEF00;          /* MM6's room exit (x >= $F0) only once the camera stops */
    if (x > maxx) x = maxx;                              /* moves after this; MM6's $F4 clamp keeps the page) */
    W(O_XPAGE, x >> 16); W(O_X, x >> 8); W(O_XSUB, x);
    if (grounded() && vscreen(ppage) == 0x40) { s.mode = M_OFFSKI; s.onski = 1; return; }
    /* the long rooms: wraps and the objects of the virtual screens */
    Run r;
    if (s.run && run_info(s.run, &r)) {
        if (s.wraps < (r.ls - r.fs) - (r.lp - r.fp) && R(0x57) >= r.lp - 2 && R(0x57) < r.lp) wrap();
        int edge = v_of_real(&r, CAM_X) + 256;
        if (edge > s.vedge) { spawn_virtual(&r, s.vedge, edge); s.vedge = (uint16_t)edge; }
        if (s.run == sec || (s.run == section_of(R(0x57) + 1) && auto_on)) {
            /* MM5's bands: top x $78, from line $41 x $79, from line $91 the camera's */
            Mm6x4Layer l;
            memset(&l, 0, sizeof l);
            l.screen = -1; l.topx = 1; l.top_x = s.b78; l.nsplit = 2;
            l.split[0] = (Mm6x4Split){.line = 0x41, .layer = 0, .y = 0x41, .cam = 0, .x = s.b79};
            l.split[1] = (Mm6x4Split){.line = 0x91, .layer = 0, .y = 0x91, .cam = 1};
            mm6x4_layer(WAVE, &l);
        }
    }
    if (!auto_on && sec != 9 && sec != 11) { s.run = 0; }
}

/* ---- savestate ---------------------------------------------------------------------- */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof s) return -1;
    memcpy(out, &s, sizeof s);
    return (int)sizeof s;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof s); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&s, in, sizeof s); else memset(&s, 0, sizeof s);
    s_fake = 0; s_p0 = -1; s_fake94 = 0;
    return 1;
}

__attribute__((constructor)) static void ski5_register(void)
{
    static const struct { const char *id; uint16_t addr; NESModFunctionEntryCallback cb; } k[] = {
        {"mm6.ski5.cam", 0x8C09, on_cam},       {"mm6.ski5.cam-end", 0x8EF7, on_cam_end},
        {"mm6.ski5.jump", 0x80EF, on_jump},     {"mm6.ski5.player", 0xE482, on_player},
        {"mm6.ski5.draw", 0xE1E1, on_draw},     {"mm6.ski5.obj", 0xE263, on_obj},
        {"mm6.ski5.obj-end", 0xE266, on_obj_end},
        {"mm6.ski5.up-left", 0xD5CD, on_up},    {"mm6.ski5.up-left-end", 0xD5D3, on_up_end},
        {"mm6.ski5.up-right", 0xD60E, on_up},   {"mm6.ski5.up-right-end", 0xD614, on_up_end},
    };
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; ++i)
        if (!nes_mod_register_function_entry_plugin(k[i].id, k[i].addr, k[i].cb) ||
            !nes_mod_set_function_hook_enabled(k[i].id, 1))
            fprintf(stderr, "[jetski5] hook %s not registered\n", k[i].id);
    nes_mod_register_savestate_hook("mm6.jetski5", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.jetski5", ss_valid);
}
