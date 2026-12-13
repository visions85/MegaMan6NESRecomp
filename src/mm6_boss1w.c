/* [B1a] Mega Man 1's Wily castle bosses: the shared base (see mm6_boss1w.h).
 *
 * MM1 references (mm1-plasticsmoke; MM1_WILY_BOSSES.md 1.2-1.6, 5.1, 6):
 *   - boss damage F:$FDEE + mode * 8 + w (fixed_weapons.asm shot_vs_enemy_collision $C8B2 boss arm): hp -= the
 *     entry, a 0 entry still a hit (iframes, sound $1B, the shot used up); iframes $56 = F:$C994[mode], taken
 *     down by the renderer when it draws slot 1 (the same frame as the hit: N - 1 frames ignored after it).
 *     Here $0640 holds MM1's $56 after the draw, decremented by b1w_hits at the top of each later frame.
 *   - enemy damage F:(05:$BF44)[w] + type (05:$BEC2 apply_weapon_damage), once per continuous overlap ($0580).
 *   - boss_hp_fill_tick 7:$F39B: +1 on even frames, sound $18 when frame & 7 == 0.
 *   - boss_defeated F:$CA2D: animate_wait_frames 32, spawn_death_orbs ($C32A: 12 ticks, an orb every 4th from
 *     the boss + $C30D / $C310 / $C313[tick / 4] at velocity row 8, then the 12-way ring $F88A-$F8BA through
 *     spread_shot_spawn into every free slot, sound $12), sounds $FF / $12; Wily 1: BG row 1 colours 1-3 from
 *     F:$CB00, then sequence_tick x $FF and stage_clear_tally.
 *   - hit_flash_palette (fixed_weapons.asm): BG palette queued with queue 1 = $03F0, palette_timer 8 (NMI
 *     palette_tick: queue 1 at timer 8, the stage's own when it runs out). */
#include "mm6_boss1w.h"
#include "mm6_boss2w.h"
#include "mm6_enemies1x.h"
#include "mm6_crossover1.h"
#include "mm6_weapons.h"
#include "mm6_weak.h"
#include "mm6_music.h"
#include "mm6_wily1.h"
#include "cyc_ring.h"
#include "cyc_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int b1w_tracing(void) { const char *e = getenv("MM6_B1W_TRACE"); return e && *e == '1'; }
#define TRACE(...) do { if (b1w_tracing() || en_trace()) fprintf(stderr, __VA_ARGS__); } while (0)
void b1w_qa_rng(void)
{
    const char *e = getenv("MM6_B1W_RNG_AT");
    while (e && *e) {
        char *q;
        unsigned long f = strtoul(e, &q, 10);
        if (*q != ':') return;
        unsigned long v = strtoul(q + 1, &q, 16);
        if (f == (unsigned long)cyc_ring_frame) { en_stage_ram()[EN1_RAM_RNG] = (uint8_t)v; return; }
        e = *q == ',' ? q + 1 : NULL;
    }
}
enum { RAM_FLASH = 12, RAM_CLOCK = 13 };

/* ---- MM1 data --------------------------------------------------------------- */
uint8_t b1w_rd(unsigned bank, unsigned addr) { return en1_rd(bank, addr); }
int b1w_mode(int k)
{
    int s = mm6x_is_wily1(k) ? mm6x_mm1_stage(k) : -1;
    return s >= 6 && s <= 9 ? s : -1;
}
int b1w_row(int mode, int w)
{
    if (mode < 0 || mode > 0x0A || w < 0 || w > 7) return 0;
    return b1w_rd(7, 0xFDEEu + 8u * (unsigned)mode + (unsigned)w);
}
int b1w_iframes(int mode) { return mode >= 0 && mode <= 0x0A ? b1w_rd(7, 0xC994u + (unsigned)mode) : 0; }
int b1w_contact(int mode) { return mode >= 0 && mode <= 0x0A ? b1w_rd(7, 0xFEBBu + (unsigned)mode) : 4; }

/* ---- hits --------------------------------------------------------------------- */
int b1w_themed(int tb, uint8_t v)
{
    if (tb < 0 || !mm6_weak_mm1x_hit(tb, v)) return -1;
    return mm6_weak_mm1x_dmg(tb);
}
/* the MM1 weapon id of v (0 buster ... 7 Magnet), -1 = not an MM1 weapon shot */
static int mm1_id(uint8_t v)
{
    int w = v >> 4;
    if (w == 1) return 0;
    if (w != 0xE) return -1;
    return mm6_weapons_mm1_index();
}
/* the shared rule of b1w_shot_dmg / b1w_enemy_dmg: row(w) = MM1's entry for weapon id w (0-7) */
static int shot_dmg(uint8_t v, int tb, int (*row)(int ctx, int w), int ctx, int phase2)
{
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return -1;
    int w = v >> 4, bb = row(ctx, 0);
    if (v == 0x14) return 2 * bb;                                 /* MM6's power punch */
    if (w == 1) return bb * ((v & 0x0F) >= 3 ? 3 : (v & 0x0F) ? (v & 0x0F) : 1);   /* buster x power (full 3) */
    int td = b1w_themed(tb, v);
    if (td >= 0) {                                                /* the chart's pick */
        if (phase2) return td;                                    /* (the user's exception: phase 2's 2) */
        int best = 0;
        for (int i = 1; i <= 7; ++i) { int e = row(ctx, i); if (e > best) best = e; }
        if (best > bb + 1 && td >= best) td = best - 1;
        if (td <= bb) td = bb + 1;
        if (best <= bb) td = bb;                                  /* (nothing above the buster: the buster's) */
        return td;
    }
    int id = mm1_id(v);
    if (id > 0) return id == 7 ? row(ctx, 7) : row(ctx, id);      /* MM1's own entry (zeros kept) */
    if (w == 0xE) return mm6_weapons_selected() == 6 ? 0 : bb;    /* Time Stopper: nothing; others: the buster */
    return (w == 0x9 || w == 0xC) ? 0 : bb;                       /* MM6: Plant Barrier / Centaur Flash 0 */
}
static int boss_row(int mode, int w) { return b1w_row(mode, w); }
static int enemy_row(int type, int w)
{
    if (w == 7) return 0;                                         /* (the Magnet Beam never hits an enemy) */
    int e = mm6_weapons_mm1_tbl(w, type);
    return e < 0 ? 0 : e;
}
int b1w_shot_dmg(int mode, uint8_t v, int tb) { return shot_dmg(v, tb, boss_row, mode, tb == B1W_WM1_2); }
int b1w_enemy_dmg(int mm1_type, uint8_t v, int tb) { return shot_dmg(v, tb, enemy_row, mm1_type, 0); }

static int shielded(const Obj *o) { return (o->cls >> 4) == 6 || o->cls == CLS_DEFLECT; }
int b1w_window_left(void) { return R(0x0640); }
void b1w_pin_window(int n) { W(0x0640, n < 0 ? 0 : n > 255 ? 255 : n); }
int b1w_hits(Obj *o, int mode, int tb)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    uint8_t t = R(0x0640);
    int palette = mode == 6 || mode == 9 || mode == 0x0A;
    if (v && t) TRACE("[b1w] frame %u shot $%02X in the window (%d left)\n", (unsigned)cyc_ring_frame, v, t);
    if (t) { W(0x0640, t - 1); o->flash = !palette && (t & 2) != 0; return B1W_NONE; }
    if (shielded(o)) return B1W_NONE;
    int d = b1w_shot_dmg(mode, v, tb);
    if (d < 0) return B1W_NONE;
    TRACE("[b1w] frame %u mode %d shot $%02X dmg %d hp %d\n", (unsigned)cyc_ring_frame, mode, v, d, o->hp);
    mm6_music_mm1_sfx(0x1B);
    int n = b1w_iframes(mode);
    W(0x0640, n > 0 ? n - 1 : 0); W(0x063F, 2);
    if (!palette) o->flash = 1;                                   /* (Wily 1 / 4: the boss file starts the flash when MM1 does) */
    o->hp -= d;
    if (o->hp < 0) { o->hp = -1; return B1W_KILLED; }
    return d ? B1W_HURT : B1W_ZERO;
}
int b1w_part_hits(Obj *o, int mm1_type, int tb, uint8_t *guard)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (!v) { if (guard) *guard = 0; return B1W_NONE; }
    if (shielded(o)) return B1W_NONE;
    int d = b1w_enemy_dmg(mm1_type, v, tb);
    if (d < 0) return B1W_NONE;
    if (guard) { if (*guard) return B1W_NONE; *guard = 1; }
    TRACE("[b1w] frame %u part $%02X shot $%02X dmg %d hp %d\n", (unsigned)cyc_ring_frame, mm1_type, v, d, o->hp);
    mm6_music_mm1_sfx(0x1B);
    if (!d) return B1W_ZERO;
    o->flash = 1;
    o->hp -= d;
    if (o->hp <= 0) { o->hp = 0; return B1W_KILLED; }
    return B1W_HURT;
}

/* ---- the fight ------------------------------------------------------------------ */
/* frame of the last move (only compared within that frame: not play state, nothing to save) */
static uint32_t s_moved_frame = 0xFFFFFFFFu;
int b1w_to_slot8(int s)
{
    int n = b2w_to_slot8(s);
    if (n != s) s_moved_frame = cyc_ring_frame;
    return n;
}
int b1w_moved_now(const Obj *o) { return o->slot == 8 && s_moved_frame == cyc_ring_frame; }
void b1w_start_bar(Obj *o) { W(0x0642, 1); W(0x0640, 0); o->hp = -1; }
int b1w_fill_bar(Obj *o)
{
    /* boss_hp_fill: the frame the bar is full still waits (next_frame_input), the check after it returns */
    if (o->hp >= 0x1B) {
        TRACE("[b1w] frame %u bar full\n", (unsigned)cyc_ring_frame);
        const char *e = getenv("MM6_B1W_RNG");
        if (e && *e) en_stage_ram()[EN1_RAM_RNG] = (uint8_t)strtoul(e, NULL, 16);
        return 1;
    }
    uint8_t f = R(0xF3);                                          /* (MM6's frame counter for MM1's parity) */
    if (!(f & 1)) {
        ++o->hp;
        if (!(f & 7)) mm6_music_mm1_sfx(0x18);
    }
    return 0;
}
void b1w_lock_input(int on) { b2w_lock_input(on); }
void b1w_boss_music(void) { mm6_music_mm1_scene(0x0B); }
int b1w_boss_page(int k) { int m = b1w_mode(k); return m < 0 ? -1 : mm6x1_boss_page(m); }
int b1w_room_locked(const Obj *o) { int p = b1w_boss_page(o->stage); return p >= 0 && b2w_locked(p); }

/* ---- palettes ---------------------------------------------------------------------- */
void mm6x1_bg_color(int i, uint8_t c);                            /* mm6_crossover1.c: a BG colour as the stage's */
void b1w_bg_row(int k, int row, const uint8_t c[3])
{
    (void)k;
    if (row < 0 || row > 3 || b1w_flash_on()) return;             /* (the flash owns the BG while it shows) */
    for (int i = 0; i < 3; ++i)
        if ((R(0x0360 + 4 * row + 1 + i) & 0x3F) != (c[i] & 0x3F)) mm6x1_bg_color(4 * row + 1 + i, c[i]);
}
/* MM1's palette block: the stage bank's $8CD0 (Wily), 48 bytes: $03D0 BG, $03E0 sprites, $03F0 the flash BG */
static uint8_t stage_pal(int k, int i) { int s = mm6x_mm1_stage(k); return b1w_rd((unsigned)(s - 6), 0x8CD0u + (unsigned)i) & 0x3F; }
void b1w_flash_start(void) { en_stage_ram()[RAM_FLASH] = 8; }
int b1w_flash_on(void) { return en_stage_ram()[RAM_FLASH] != 0; }
/* palette_timer 8: the hit frame's NMI writes queue 1 ($03F0), the 8th NMI the stage's own ($03D0): the flash
 * is in MM6's RAM on the hit frame and 6 more (MM6 uploads at the frame's NMI as MM1), the stage's on the 8th;
 * the boss files put their own rows back (b1w_bg_row every frame) */
static void flash_frame(int k)
{
    uint8_t *m = en_stage_ram();
    if (!m[RAM_FLASH]) return;
    int on = --m[RAM_FLASH] > 0;
    for (int i = 0; i < 16; ++i) {
        uint8_t c = stage_pal(k, on ? 0x20 + i : i);
        if ((R(0x0360 + i) & 0x3F) != c) mm6x1_bg_color(i, c);
    }
}

/* ---- BG pictures ------------------------------------------------------------------- */
void b1w_chr_upload(unsigned bank, unsigned src_page, unsigned dst_page, int chunks, int done)
{
    if (done > chunks) done = chunks;
    if (done <= 0 || cyc_mod_isolated()) return;
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    if (!chr || len < 0x2000 || dst_page < 0x10 || dst_page >= 0x20) return;
    unsigned dst = (dst_page - 0x10u) * 0x100u;                   /* MM1 BG $1000 = MM6 BG $0000 */
    for (unsigned i = 0; i < (unsigned)done * 32u && dst + i < 0x1000u; ++i) {
        uint8_t b = b1w_rd(bank, src_page * 0x100u + i);
        if (chr[dst + i] != b) cyc_mod_chr_poke((uint16_t)(dst + i), b);
    }
}
static size_t nt_off(unsigned mm1_addr)
{
    size_t nt = (size_t)(R(0xFA) & 1) * 0x400u;                   /* the nametable MM6 shows now */
    return nt + ((mm1_addr - 0x2000u) & 0x3FFu);
}
void b1w_nt_tile(unsigned mm1_addr, uint8_t tile)
{
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    size_t off = nt_off(mm1_addr);
    if (!ci || off >= len || cyc_mod_isolated()) return;
    if (ci[off] != tile) cyc_mod_ciram_upload(off, &tile, 1);
}
void b1w_nt_cell(unsigned mm1_addr, const uint8_t t[4])
{
    static const uint8_t z[4] = {0, 0, 0, 0};
    if (!t) t = z;
    b1w_nt_tile(mm1_addr, t[0]); b1w_nt_tile(mm1_addr + 1, t[1]);
    b1w_nt_tile(mm1_addr + 32, t[2]); b1w_nt_tile(mm1_addr + 33, t[3]);
}

/* ---- MM1's aim -------------------------------------------------------------------- */
static unsigned frac(int a, int dhi)                              /* fraction_divide + divide_24_16 (k_frac) */
{
    uint32_t chain = (uint32_t)(a & 0xFF) << 16;
    unsigned d = (unsigned)(dhi & 0xFF) << 8;
    for (int i = 0; i < 16; ++i) {
        chain <<= 1;
        unsigned top = chain >> 16;
        if (top >= d) chain = (uint32_t)(top - d) << 16 | (chain & 0xFFFF) | 1;
    }
    return chain & 0xFFFF;
}
void b1w_aim(int ex, int ey, int speed, int *vx, int *vy, int *right)
{
    int x, y; en_player_pos(&x, &y);
    /* player_dx_and_face: |dx| (x pixels, screen-relative as MM1), dy = player y - entity y with the carry */
    int dx = (x & 0xFF) - (ex & 0xFF);
    *right = dx >= 0;
    int adx = dx < 0 ? -dx : dx;
    int dyr = ((ey & 0xFF) - (y & 0xFF));                         /* MM1: entity y - player y, carry = above */
    int carry = dyr >= 0;                                         /* the player is above (or level) */
    int t3 = dyr & 0xFF;
    if (!carry) t3 ^= 0xFF;
    unsigned xs, ys;
    if (adx < t3) { ys = (unsigned)speed & 0xFFFF; xs = frac(adx, (int)(frac(t3, speed >> 8) >> 8)); }
    else { xs = (unsigned)speed & 0xFFFF; ys = frac(t3, (int)(frac(adx, speed >> 8) >> 8)); }
    *vx = (int)xs;
    *vy = carry ? -(int)ys : (int)ys;                             /* MM6 sign: + = down */
}

/* ---- the death (boss_defeated) -------------------------------------------------------
 * The boss object stays as the clock: phase B1W_PH_DEATH + step, timer = frames in the step, aux = flags.
 * Orbs: children of the boss's kind with phase $FF (aux = MM1 anim frame), MM1's simple entity motion. */
enum { PH_HOLD = B1W_PH_DEATH + B1W_D_HOLD, PH_ORBS = B1W_PH_DEATH + B1W_D_ORBS, PH_WAIT = B1W_PH_DEATH + B1W_D_WAIT,
       PH_ORB = 0xFF, A_ORB = 0x5F };
int b1w_anims(int type, uint8_t *ids, int cap)
{
    if ((type != MM6_EN1X_DEVIL && type != MM6_EN1X_COPY) || cap < 1) return 0;   /* (the bosses whose MM1 death has orbs) */
    ids[0] = A_ORB;
    return 1;
}
static void orb_spawn(Obj *o, int x, int y, int vx, int vy, int right, int once)
{
    int s = en_spawn(o->stage, o->kd->type, x, y, right);
    if (s < 0) return;
    W(O_PHASE + s, PH_ORB); W(O_TIMER + s, 0x10); W(O_AUX + s, once);   /* (once: MM1 flags $08, gone when the anim wraps) */
    en_set_speed(s, right ? vx : -vx, vy);
    en_run_now(s);                                                /* (MM1 draws it, moved, on its spawn frame) */
}
static void orbs_tick(Obj *o, int tick)                          /* spawn_death_orbs: seq_frames 12 .. 1 */
{
    int left = 12 - tick;                                         /* seq_frames before this tick */
    if (left > 0 && !(left & 3)) {
        unsigned y4 = (unsigned)(left >> 2);
        int xl = (px(o->x) & 0xFF) + b1w_rd(7, 0xC30Du + y4);
        int scr = (px(o->x) >> 8) + b1w_rd(7, 0xC310u + y4) + (xl >> 8);
        int x = (scr & 0xFF) << 8 | (xl & 0xFF);
        int y = ((px(o->y) & 0xFF) + b1w_rd(7, 0xC313u + y4)) & 0xFF;
        int yv, xv;
        en1_row_raw(8, &yv, &xv);
        orb_spawn(o, x, y, xv, -yv, 0, 1);                        /* (flags $08: facing left, one cycle) */
    }
    if (tick == 12) {                                             /* the fill pass: the 12-way ring, then sound $12 */
        for (int i = 0x0B; i >= 0; --i) {
            int xv = b1w_rd(7, 0xF896u + (unsigned)i) << 8 | b1w_rd(7, 0xF88Au + (unsigned)i);
            int yv = (int16_t)(b1w_rd(7, 0xF8AEu + (unsigned)i) << 8 | b1w_rd(7, 0xF8A2u + (unsigned)i));
            int fl = b1w_rd(7, 0xF8BAu + (unsigned)i);
            orb_spawn(o, px(o->x), px(o->y) & 0xFF, xv, -yv, (fl & 0x40) != 0, 0);
        }
        mm6_music_mm1_sfx(0x12);
    }
}
static int anim_step(int fr, int id)                              /* advance_anim_counters (mm6_boss1_kit.h) */
{
    unsigned dir = 0x8186u + 2u * (unsigned)id;
    unsigned p = b1w_rd(6, dir) | (unsigned)b1w_rd(6, dir + 1) << 8;
    int h = b1w_rd(6, p), rate = h & 0x0F, last = h & 0xF0;
    if ((fr & 0x0F) < rate) return fr + 1;
    return (fr & 0xF0) >= last ? 0 : (fr & 0xF0) + 0x10;
}
static void orb(Obj *o)
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    if (o->aux && !o->timer) { o->fate = 2; return; }             /* a one-cycle orb: its anim wrapped */
    if (b1w_death_running(o->stage) == B1W_D_HOLD) { en_anim_hold(o, A_ORB, o->timer >> 4); return; }
    o->x += o->vx; o->y += o->vy;
    int sx = px(o->x) - CAM_X, y = px(o->y);
    if (sx < 0 || sx > 255 || y < 4 || y >= 0xE8) { o->fate = 2; return; }
    en_anim_hold(o, A_ORB, o->timer >> 4);
    if (b1w_tracing()) fprintf(stderr, "[b1w-orb] %u %02X %02X\n", (unsigned)cyc_ring_frame, px(o->x) & 0xFF, px(o->y) & 0xFF);
    o->timer = anim_step(o->timer, A_ORB);                        /* (the ring's orbs loop) */
}
void b1w_boss_death(Obj *o, int flags)
{
    W(0x0640, 0);
    o->aux = flags; o->timer = 0;
    o->hp = -1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    W(O_HP + 8, 0xFF);                                            /* the bar: empty */
    en_stage_ram()[RAM_CLOCK] = 1;
    b1w_lock_input(1);
    if (flags & B1W_DF_NOORBS) {                                  /* CWU-01P: stage_clear_tally at once */
        o->phase = PH_WAIT; o->hidden = 1;
        W(0xF0, 1);
        TRACE("[b1w] frame %u boss down: stage clear\n", (unsigned)cyc_ring_frame);
        return;
    }
    o->phase = PH_HOLD;
    TRACE("[b1w] frame %u boss death: hold 32\n", (unsigned)cyc_ring_frame);
}
int b1w_dying_phase(const Obj *o) { return o->phase >= PH_HOLD && o->phase <= PH_WAIT && o->phase != PH_ORB ? o->phase - B1W_PH_DEATH : 0; }
int b1w_death_running(int k)
{
    if (!mm6x_is_wily1(k) || !en_stage_ram()[RAM_CLOCK]) return 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        uint8_t p = R(O_PHASE + s), t = R(O_TYPE + s);
        if (t && p >= PH_HOLD && p <= PH_WAIT && en_slot_kind(s) >= MM6_EN1X_DEVIL && en_slot_kind(s) <= MM6_EN1X_MACHINE)
            return p - B1W_PH_DEATH;
    }
    return 0;
}
int b1w_dying(Obj *o)
{
    if (o->phase == PH_ORB && R(O_INDEX + o->slot) == 0xFF) { orb(o); return 1; }
    int st = b1w_dying_phase(o);
    if (!st) {                                                    /* a child while the death runs */
        int d = b1w_death_running(o->stage);
        if (!d) return 0;
        W(O_INBOX + o->slot, 0); o->cls = 0;
        return d == B1W_D_HOLD;                                   /* (frozen for the hold, then they move on) */
    }
    W(O_INBOX + o->slot, 0); o->cls = 0;
    b1w_lock_input(1);
    int t = o->timer;
    switch (st) {
    case B1W_D_HOLD:                                              /* animate_wait_frames $20 */
        if (t + 1 < 32) break;
        o->phase = PH_ORBS; o->timer = 0; t = 0;                  /* (kill + 32: the first orb this frame, as MM1) */
        W(O_PHASE + o->slot, PH_ORBS);                            /* (the orb run now reads the death's state) */
        /* fall through */
    case B1W_D_ORBS:                                              /* spawn_death_orbs: 12 sequence ticks, the ring after */
        orbs_tick(o, t);
        if (t == 12) {                                            /* (kill + 44: MM1's trace) */
            mm6_music_mm1_sfx(0xFF); mm6_music_mm1_sfx(0x12);           /* (after the orbs; the boss stays drawn till now) */
            if (o->aux & B1W_DF_PALETTE) {                        /* wily1_boss_defeated: BG row 1 from F:$CB00 */
                uint8_t c[3] = {b1w_rd(7, 0xCB00), b1w_rd(7, 0xCB01), b1w_rd(7, 0xCB02)};
                b1w_bg_row(o->stage, 1, c);
            }
            o->phase = PH_WAIT; o->timer = 0; o->hidden = 1;
            mm6_wily1_boss_down(o->stage);                        /* (its 32 + 255 from here = MM1's tally frame) */
            TRACE("[b1w] frame %u orbs out, wait 255\n", (unsigned)cyc_ring_frame);
            return 1;
        }
        break;
    case B1W_D_WAIT:
        o->hidden = 1;
        if (o->aux & B1W_DF_PALETTE) {
            uint8_t c[3] = {b1w_rd(7, 0xCB00), b1w_rd(7, 0xCB01), b1w_rd(7, 0xCB02)};
            b1w_bg_row(o->stage, 1, c);
        }
        break;
    }
    if (o->timer < 0xFFFF) o->timer++;
    return 1;
}

/* ---- lookups, frame ----------------------------------------------------------------- */
AiFn mm6_boss1w(uint8_t type)
{
    AiFn f = b1w_devil_ai(type);                                  /* [B1a] Wily 1 */
    if (!f) f = b1w_cwu_ai(type);                                 /* [B1a] Wily 3 */
    if (!f) f = b1w_refight_ai(type);                             /* [B1c] W2 / W4 refights, warps */
    if (!f) f = b1w_copy_ai(type);                                /* [B1b] Wily 2 */
    if (!f) f = b1w_machine_ai(type);                             /* [B1c] Wily 4's machine */
    return f;
}
/* mm6_enemies1x.c's weak hook: every boss file's extra anims (add a line for yours) */
int mm6_boss1x_anims(int type, uint8_t *ids, int cap)
{
    int n = b1w_anims(type, ids, cap);
    n += b1w_devil_anims(type, ids + n, cap - n);                 /* [B1a] */
    n += b1w_cwu_anims(type, ids + n, cap - n);                   /* [B1a] */
    n += b1w_copy_anims(type, ids + n, cap - n);                  /* [B1b] */
    n += b1w_machine_anims(type, ids + n, cap - n);               /* [B1c] */
    return n;
}
void mm6_boss1w_frame(int k)
{
    if (cyc_mod_isolated() || !mm6x_is_wily1(k)) return;
    uint8_t *m = en_stage_ram();
    if (m[RAM_CLOCK] && !b1w_death_running(k)) m[RAM_CLOCK] = 0;
    mm6_boss2w_frame(k);                                          /* the input lock's frame end */
    flash_frame(k);
    if (b1w_mode(k) == 6) b1w_devil_frame(k);                     /* [B1a] */
    b1w_refight_frame(k);                                         /* [B1c] */
    if (b1w_mode(k) == 9) b1w_machine_frame(k);                   /* [B1c] */
}
