/* Mega Man 2 enemies: Quick Man's and Flash Man's stages (force beams, Changkey, blackout, Shotman, Crash Bomber wall).
 * Framework and helpers: mm6_enemies_ai.h. */
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include <stdlib.h>
#include "cyc_render.h"
#include "cyc_core.h"

/* MM2 PRG offsets (no header) of the tables these kinds read at runtime */
#define LASER_COUNT  0x39CDE    /* laser_beam_blade_count_table, by screen - 3 */
#define LASER_SRC    0x39CEE    /* laser_beam_blade_src_table */
#define LASER_FLAGS  0x39CFE    /* laser_beam_blade_flags ($40 = moving right) */
#define LASER_Y      0x39D32    /* laser_beam_blade_y_table */
#define LASER_RANGE  0x39D66    /* laser_beam_blade_range (stop x) */
#define LASER_TIMER  0x39D9A    /* laser_beam_blade_timer_table (start delay) */
#define CHANGKEY_TIMER 0x3A556  /* changkey_timer_table */
#define BLACKOUT_PAL 0x3A5D6    /* blackout_palette_data, 7 rows of 12 */

#define RNG R(0xDF)

static int player_dead(void) { return (int8_t)R(O_HP + 0) < 0; }
static void kill_player(void) { if (!player_dead()) W(O_HP + 0, 0x80); }   /* MM6 runs its death */

/* Hidden gimmicks that act on the whole room: keep them inside the camera so
 * MM6's off-screen test does not delete them before they finish. */
static void keep_on_camera(Obj *o)
{
    int cx = CAM_X, x = px(o->x);
    if (x < cx + 8) x = cx + 8;
    if (x > cx + 248) x = cx + 248;
    o->x = (int32_t)x << 8;
    o->hidden = 1; o->cls = 0;
}

/* ---- Quick Man: force beams --------------------------------------------- */
/* MM2's laser_seg_ai, as a function of time: a beam's head starts at x 4
 * (right) / 252 (left) after `delay` frames and moves 4.25 px/f, writing one
 * BG tile per step ($74 even column, $76 odd) on the top 8 px of its 16-px
 * row, and stops at its target. Behind the head (on its start side) the beam
 * kills the player when |dy| < 16. Moves made by frame t (spawner's first
 * frame t = 0; the head's delay counter hits 0 on frame delay-1): */
static int beam_moves(int t, int delay) { int n = t - delay + 2; return n < 0 ? 0 : n; }

/* head x after n moves, clamped to the target; also the last x a tile was drawn at */
static void beam_state(int right, int target, int n, int *head, int *last)
{
    int step = n * 0x440 >> 8, prev = (n - 1) * 0x440 >> 8;
    if (right) {
        *head = 4 + step; if (*head > target) *head = target;
        *last = 4 + prev; if (*last > target - 1) *last = target - 1;
        if (*last > 255) *last = 255;
    } else {
        *head = 252 - step; if (*head < target) *head = target;
        *last = 252 - prev; if (*last < target) *last = target;
        if (*last < 0) *last = 0;
    }
}

/* CIRAM offset of the nametable PPU address `logical` shows (MM6 switches
 * between vertical and horizontal mirroring): find a byte where the two
 * physical tables differ and see which one the mirrored read returns.
 * -1 = they are identical (write both). */
static int ciram_table(uint16_t logical)
{
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800) return -1;
    for (int i = 0; i < 0x3C0; ++i)
        if (ci[i] != ci[0x400 + i]) return cyc_render_nametable((uint16_t)(logical + i)) == ci[i] ? 0 : 0x400;
    return -1;
}

/* $14: one per beam screen; owns every beam of its screen (bars + kill check)
 * and spawns a $15 head sprite for each while it moves. timer = frames since
 * spawn (saturates). */
static void ai_beam_spawner(Obj *o)
{
    const uint8_t *m = en_mm2();
    o->hidden = 1; o->cls = 0;
    int page = px(o->x) >> 8, idx = page - 3;
    if (!m || idx < 0 || idx > 15 || !m[LASER_COUNT + idx]) { o->fate = 2; return; }
    int t = o->timer, first = m[LASER_SRC + idx], count = m[LASER_COUNT + idx];
    int pxp, pyp; en_player_pos(&pxp, &pyp);
    int same_page = (pxp >> 8) == page;
    /* not mid-transition: in a vertical one the camera x stays put while the
     * player already belongs to the next page, whose rows are being drawn */
    int settled = CAM_X == page * 256 && same_page;
    int nt = settled ? ciram_table((uint16_t)(0x2000 | (page & 1) << 10)) : 0;
    for (int i = first; i < first + count && i < 52; ++i) {
        int right = (m[LASER_FLAGS + i] & 0x40) != 0, y = m[LASER_Y + i];
        int target = m[LASER_RANGE + i], delay = m[LASER_TIMER + i];
        int n = beam_moves(t, delay);
        if (!n) continue;
        if (n == 1) {                                         /* head appears */
            int j = en_spawn(o->stage, 0x15, page * 256 + (right ? 4 : 252), y, right);
            if (j >= 0) { en_set_speed(j, right ? 0x440 : -0x440, 0); W(O_AUX + j, target); }
        }
        int head, last; beam_state(right, target, n, &head, &last);
        /* the bar: columns from the start edge to the last tile drawn */
        int c0 = right ? 0 : last >> 3, c1 = right ? last >> 3 : 31;
        uint8_t row[32];
        for (int c = c0; c <= c1; ++c) row[c] = (c & 1) ? 0x76 : 0x74;
        size_t off = (size_t)(((y & 0xF0) >> 3) * 32 + c0), cnt = (size_t)(c1 - c0 + 1);
        if (settled && nt != 0x400) cyc_mod_ciram_upload(off, row + c0, cnt);
        if (settled && nt != 0) cyc_mod_ciram_upload(0x400 + off, row + c0, cnt);
        /* kill check (MM2 compares pixel bytes only; single-screen rooms) */
        if (same_page && !R(0xA2) && abs(y - pyp) < 16) {
            int x = pxp & 255;
            if (right ? x <= head : x > head) kill_player();
        }
    }
    if (t < 250) o->timer = t + 1;
}

/* $15: the visible head while a beam extends; vanishes at its target (aux). */
static void ai_beam_head(Obj *o)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    en_hold(o, 0);
    en_move_free(o);
    int x = px(o->x) & 255;                                   /* edges: MM6's off-screen test */
    if (o->right ? x >= o->aux : x < o->aux) o->fate = 2;
}

/* ---- Quick Man: darkness ------------------------------------------------ */
static void palette_row(int row)
{
    const uint8_t *m = en_mm2();
    if (!m) return;
    for (int i = 0; i < 12; ++i) W(0x0360 + i, m[BLACKOUT_PAL + row * 12 + i]);
    W(0x46, 1);
}
/* 4 steps 8 frames apart (first one at once); step k shows row(k); then delete */
static void fade(Obj *o, int r0, int dir)
{
    keep_on_camera(o);
    if (o->timer) { o->timer--; return; }
    palette_row(r0 + dir * o->aux);
    if (++o->aux >= 4) { o->fate = 2; return; }
    o->timer = 7;
}
/* $25 Blackout trigger: waits while a Changkey Maker or a fire fade is alive
 * (MM2 does not wait for $28; here it would flash the lit palette mid-fade) */
static void ai_blackout_trigger(Obj *o)
{
    keep_on_camera(o);
    if (R(0x0361) == 0x0F && o->aux == 0) { o->fate = 2; return; }
    if (en_count(o->stage, 0x23) || en_count(o->stage, 0x26) || en_count(o->stage, 0x28)) { o->timer = 7; return; }
    fade(o, 0, 1);
}
static void ai_light_restore(Obj *o) { fade(o, 3, 1); }      /* $26: black -> fire glow */
static void ai_blackout_end(Obj *o) { fade(o, 3, -1); }      /* $27: black -> lit */
/* $28: fire glow -> black. MM6 removes a Changkey Maker a few px before the
 * next one (16 px into the next screen) appears, where MM2 keeps it until the
 * camera leaves its screen: if a Maker shows up meanwhile, keep the glow. */
static void ai_blackout_restore(Obj *o)
{
    if (en_count(o->stage, 0x23)) { keep_on_camera(o); palette_row(6); o->fate = 2; return; }
    fade(o, 6, -1);
}

/* $23 Changkey Maker: idles (ids 0-1) for S frames, then throws (ids 2-5);
 * at the first frame of id 4 it lobs a fireball that lands near the player.
 * aux = animation counter in frames. */
static void ai_changkey_maker(Obj *o)
{
    int gone = en_take_hits(o) == 2;
    if (!gone && en_offscreen(o)) { o->fate = 2; gone = 1; }
    if (gone) {                                               /* the last one: room goes dark again */
        if (en_count(o->stage, 0x23) == 1) en_spawn(o->stage, 0x28, px(o->x), px(o->y), 0);
        return;
    }
    int d = k_mm2_frame[o->kd->frame].dur; if (d < 1) d = 1;
    if (o->phase == 0) {
        o->phase = 1; o->timer = 110;
        /* the only one: light the room (not when it still glows, see $28) */
        if (en_count(o->stage, 0x23) == 1 && R(0x0361) != 0x36) en_spawn(o->stage, 0x26, px(o->x), px(o->y), 0);
    }
    if (o->timer) {
        o->timer--;
        if (++o->aux >= 2 * d && o->aux < 3 * d) o->aux = 0; /* idle: ids 0-1 (a throw in progress finishes) */
        if (o->aux >= 6 * d) o->aux = 0;
    } else {
        if (++o->aux >= 6 * d) o->aux = 0;
        if (o->aux == 4 * d) {
            en_face_player(o);
            int x, y; en_player_pos(&x, &y);
            int r = RNG & 31, v = (abs(x - px(o->x)) - r) & 0xFF;
            int j = en_spawn(o->stage, 0x24, px(o->x), px(o->y), o->right);
            if (j >= 0) en_set_speed(j, (o->right ? 1 : -1) * v * 8, -0x400);
            const uint8_t *m = en_mm2();
            o->timer = (m ? m[CHANGKEY_TIMER + (RNG & 3)] : 31) - 1;
        }
    }
    en_hold(o, o->aux / d);
}

/* $24 Changkey / $4D Shotman shell: ballistic, gravity, through terrain, not shootable */
static void ai_lob(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    en_move_free(o);
    en_gravity(o);
    en_loop_all(o);
}

/* ---- Flash Man: Shotman ------------------------------------------------- */
/* $4B/$4C: 6 flat fast lobs one per 32 frames (barrel low, id 0), raise the
 * barrel (ids 1-5), 6 high slow lobs, lower it (ids 6-10), repeat.
 * phase = barrel high, aux = shots, vx = animation counter (frames). */
static void shotman_fire(Obj *o, int high)
{
    int x = px(o->x), y = px(o->y), dir = o->right ? 1 : -1;
    int v = high ? (((RNG & 0x23) + 0x18) << 8) / 0x30 : (((RNG & 0x1F) + 0x60) << 8) / 0x18;
    int j = en_spawn(o->stage, 0x4D, x + dir * (high ? 12 : 8), y - (high ? 12 : 0), o->right);
    if (j >= 0) en_set_speed(j, dir * v, high ? -0x4E6 : -0x2D4);
}
static void ai_shotman(Obj *o)
{
    o->right = o->kd->type == 0x4C;
    if (en_take_hits(o) == 2) return;
    int d = k_mm2_frame[o->kd->frame].dur; if (d < 1) d = 1;
    int a = o->vx, id = a / d;
    if (o->phase == 0) {
        if (id != 0) { if (++a >= 11 * d) a = 0; }
        else {
            a = 0;
            if (o->timer) o->timer--;
            else {
                shotman_fire(o, 0);
                if (++o->aux >= 6) o->phase = 1;
                else o->timer = 0x1F - 1;
            }
        }
    } else {
        if (id != 5) ++a;
        else {
            a = 5 * d;
            if (o->timer) o->timer--;
            else {
                shotman_fire(o, 1);
                if (--o->aux <= 0) { o->aux = 0; o->phase = 0; a++; }
                else o->timer = 0x1F - 1;
            }
        }
    }
    o->vx = a; o->vy = 0;
    en_hold(o, a / d);
}

/* $57 / $2D Crash Bomber walls (MM2 flags $92: solid_tile_entity, weapon
 * collidable; only Crash Bomber hurts them, one bomb on Normal). The solid part
 * is terrain: $57's 16x32 cell ((x & $F0), (y & $E0)) and $2D's 16x64 band
 * (y & $C0) are switch cells (mm6_crossover.c) that a Crash Bomber explosion
 * breaks (mm6_crossover_crash_blast from mm6_wpn_crash.c). This object only
 * draws MM2's 16x32 sprite and, once its cells are open, dies like MM2's
 * (explosion, item drop); a wall already broken never reappears (MM2 keeps its
 * hp in ent_child_hp until the stage is entered again; MM6's $0340 bits too).
 * Class 0: no contact, shots pass. phase 1 = seen standing. */
static void ai_crash_wall(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    o->cls = 0; o->hitbox = 0x02;                              /* 8x16 half-size = 16x32 */
    o->vx = o->vy = 0;
    int tall = o->kd->type == 0x2D, top = px(o->y) & (tall ? 0xC0 : 0xE0);
    if (!mm6_crossover_crash_wall_closed(o->stage, px(o->x), top, top + (tall ? 64 : 32))) {
        o->fate = o->phase ? 1 : 2;
        return;
    }
    o->phase = 1;
    en_hold(o, 0);
}

AiFn mm6_ai_quick(uint8_t mm2)
{
    switch (mm2) {
    case 0x14: return ai_beam_spawner;
    case 0x15: return ai_beam_head;
    case 0x23: return ai_changkey_maker;
    case 0x24: return ai_lob;
    case 0x25: return ai_blackout_trigger;
    case 0x26: return ai_light_restore;
    case 0x27: return ai_blackout_end;
    case 0x28: return ai_blackout_restore;
    case 0x4B: case 0x4C: return ai_shotman;
    case 0x4D: return ai_lob;
    case 0x57: case 0x2D: return ai_crash_wall;
    default: return NULL;
    }
}
