/* [H1] Mega Man 1's castle set pieces (MM1_WILY_STAGES.md 2.3; MM1 bank 5 $BA6E / $BAD0).
 *
 * Wily 3 (MM1 stage 8, crossover MM6X_WILY1_FIRST + 2), the 19-screen room $1C-$2E:
 *
 * $2F wall breaker (05:$BA6E; spawn record 1D:($80,$80), MM6 page 5). Its clock is MM1's anim_ctrl
 * (Obj.timer, 0 at spawn: 06:$A40C[$2F] = 0). Each tick while the clock is below $20:
 *   - clock 0: MM1 sound $30 (the drill);
 *   - one attribute byte $AA (palette 2 in all four quarters) into the nametable at
 *     ($23 | (clock & $F0) >> 2):(clock odd ? $D8 : $E0) + (clock & $0F) / 2, i.e. attribute rows 3-4
 *     (the corridor band, y $60-$9F), one 32-px column every 2 frames, nametable 0 (the even MM1
 *     screen) for clocks 0-$0F, nametable 1 (the odd one) for $10-$1F: the green band turns blue from
 *     the left of the two screens on show (MM1: $1C / $1D) to the right;
 *   - the clock steps; at $0A: four splashes (MM1 type $00 slots with anim $7B, flags $40, x speed $10
 *     px/f, no gravity, no contact) from one screen left of the breaker at x $88 / $90 / $98 / $A0, y $68
 *     / $78 / $88 / $98 (it moves itself 8 / $10 between them): they run right with the repaint and
 *     go when they leave the camera's 256 px;
 *   - from $10 on: the push (below).
 * At clock $20 it only pushes, for good (MM1 never culls it: its AI does not call motion_tick); the
 * room change into the CWU-01P room (screen $2F) ends it.
 * The push: every tick it sets MM1's platform carry ($9C/$9D = $0180, $9E = $C0: right), which the
 * player's next horizontal move adds to his own (B5: player_hspeed platform_carry): walking right
 * 1.375 + 1.5 = 2.875 px/f, standing 1.5, walking left 1.375 - 1.5 = 0.125 px/f to the right (he
 * cannot go back), in the air too. Here: MM6's own move, then 1.5 px/f right with MM6's wall test
 * (en_push_player), from the tick after the one that set it (MM1's carry is read by the next
 * frame's player update).
 * Repaint: MM1 has two nametables side by side (its byte for a column off the screen lands there and
 * is seen later); MM6 scrolls one nametable whose columns wrap and are drawn as they come in. So each
 * frame the bytes written so far are put where their page's column is on show (MM1 cannot scroll
 * back over them: the push is faster than the walk).
 * State: Obj.phase (0 new, 1 breaking / pushing, PH_BOT a splash), Obj.timer = the clock,
 * Obj.aux = the camera page of the first tick | AUX_ARMED (pushed this tick: the next tick moves him).
 * The breaker is invisible and kept on the camera's screen so MM6's MM1 cull (x screen != camera)
 * never removes it.
 *
 * $30 teleport-room service (05:$BAD0; spawn 2E:($80,$80), page 22): BG colours 5-7 from 05:$BAF6
 * and gone; on a checkpoint return (MM1 checkpoint != 0; here MM6's restart page $0684 != 0) it
 * becomes a $2F at clock $20 instead (DEC type), so the push goes on at once after a death past
 * screen $2F. */
#include "mm6_set1.h"
#include "mm6_crossover.h"
#include "mm6_crossover1.h"
#include "mm6_music.h"
#include "mm6_weapons.h"
#include "cyc_mod.h"
#include "cyc_core.h"
#include "mod_savestate.h"
#include <string.h>
#include <stdio.h>
#include <stddef.h>

void mm6x1_bg_color(int i, uint8_t c);  /* mm6_crossover1.c: a BG colour kept as the stage's */

enum { PH_NEW = 0, PH_ON = 1, PH_BOT = 0x40 };
enum { AUX_ARMED = 0x80, AUX_PAGE = 0x3F };
#define PUSH 0x180                       /* MM1 $9D:$9C */

static const uint8_t *m1(void) { return mm6_crossover_mm1(); }
static uint8_t rd(unsigned b, unsigned a)
{
    const uint8_t *p = m1();
    return !p ? 0 : a >= 0xC000 ? p[7u * 0x4000u + (a & 0x3FFFu)] : p[b * 0x4000u + (a & 0x3FFFu)];
}

/* the attribute bytes written for clocks 0 .. n-1, where their page's column is on show. MM6 scrolls one
 * nametable (CIRAM $FA & 1) with its columns wrapping: attribute column k holds page cam + 1's column k
 * once the camera's fine x has passed 32 k (it is drawn as it comes in), else page cam's. */
static void repaint(int base, int n)
{
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800) return;
    int cam = R(0x57), fx = R(0x56);
    int even = (base & 1) ? base + 1 : base, odd = (base & 1) ? base : base + 1;   /* MM1 nametables 0 / 1 */
    size_t nt = (size_t)(R(0xFA) & 1) * 0x400u;
    static const uint8_t aa = 0xAA;
    for (int i = 0; i < n && i < 0x20; ++i) {
        int page = (i & 0x10) ? odd : even, k = (i & 0x0F) >> 1;
        if (page != (32 * k < fx ? cam + 1 : cam)) continue;
        size_t off = nt + 0x3C0u + (size_t)((i & 1) ? 3 * 8 : 4 * 8) + (size_t)k;
        if (ci[off] != aa) cyc_mod_ciram_upload(off, &aa, 1);
    }
}

static void splash(Obj *o)
{
    o->cls = 0; o->hidden = 0;
    W(O_INBOX + o->slot, 0);
    if (!o->timer) { o->timer = 1; o->hidden = 1; return; }   /* MM1 draws it from the next frame */
    o->x += 0x1000;                     /* $10 px/f right (MM1 move_right, no wall probe) */
    en_anim(o, 0x7B, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    if (px(o->x) - CAM_X > 255) o->fate = 2;   /* MM1: left the camera's screen (reason 1) */
}

static void bots(Obj *o)
{
    int page = (px(o->x) >> 8) - 1, x = 0x88, y = 0x68;
    for (int i = 0; i < 4; ++i, x += 8, y += 0x10) {
        int k = en_spawn(o->stage, o->kd->type, page * 256 + x, y, 1);
        if (k < 0) break;
        W(O_PHASE + k, PH_BOT); W(O_TIMER + k, 0);
        en_set_speed(k, 0, 0);
        if (en_trace()) fprintf(stderr, "[set1] splash %d slot %d at %d,%d\n", i, k, page * 256 + x, y);
    }
}

static int boss_room_reached(const Obj *o)
{
    int bp = mm6x1_boss_page(mm6x_mm1_stage(o->stage));
    return bp > 0 && R(0x57) >= bp;
}

/* MM6 clears every object when the scroll into the boss room starts, so the pusher's last frame (MM1: the
 * player left at $18.70 by the scroll, then one more +1.80 -> $19.F0) is played by mm6_set1_sprites from this
 * flag: set while a pusher pushes, used once in the boss room. Savestate record "mm6.set1" (versioned). */
enum { S_VERSION = 1 };
static struct { uint8_t version, pend; } S;

/* MM1 runs no entity AI while the player teleports in (READY, the beam, the landing): the clocks wait
 * for MM6's player in play (type 4); the push needs him in his own routine ($0441 bank $38, as
 * mm6_wily3h.c) on the screen's rows */
static int in_play(void) { return R(0x03A0) == 0x04 && R(0x51) == 0 && R(0xF0) == 0; }
static int movable(void) { return in_play() && R(0x0441) == 0x38 && R(0x04B4) == 0; }
static void keep(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    o->x = (int32_t)(CAM_X + 0x80) << 8;  /* stays on the camera's screen (MM1 never culls it) */
    o->y = 0x80 << 8;
}

/* the push and the keep-alive, every tick of a breaker; 0 = gone (the boss room) */
static int push_tick(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (boss_room_reached(o)) {          /* MM1: the room change into $2F clears it, after his first move there */
        if (!movable()) { keep(o); return 1; }
        if (o->aux & AUX_ARMED) en_push_player(o->stage, PUSH);
        o->fate = 2;
        if (en_trace()) fprintf(stderr, "[set1] breaker gone (boss room)\n");
        return 0;
    }
    if ((o->aux & AUX_ARMED) && movable()) { en_push_player(o->stage, PUSH); S.pend = 1; }
    o->aux &= ~AUX_ARMED;
    if (o->timer >= 0x10) o->aux |= AUX_ARMED;
    keep(o);
    return 1;
}

void mm6_set1_breaker(Obj *o)
{
    if (o->phase == PH_BOT) { splash(o); return; }
    if (!in_play()) {                   /* no clock; in the boss room it waits there to go */
        if (o->phase == PH_ON && boss_room_reached(o)) push_tick(o); else keep(o);
        return;
    }
    if (o->phase == PH_NEW) {
        o->phase = PH_ON;
        o->aux = R(0x57) & AUX_PAGE;
        if (o->timer == 0) mm6_music_mm1_sfx(0x30);
        if (en_trace()) fprintf(stderr, "[set1] breaker starts, clock %d, camera page %d\n", o->timer, R(0x57));
    }
    int shown = o->timer;                /* MM1's bytes reach the PPU in the NMI after the tick */
    if (o->timer < 0x20) {               /* one attribute byte, the clock steps */
        o->timer++;
        if (o->timer == 0x0A) bots(o);
    }
    if (push_tick(o)) repaint(o->aux & AUX_PAGE, shown);
}

enum { PH_SVC = 2 };
void mm6_set1_service(Obj *o)
{
    if (o->phase == PH_SVC) { push_tick(o); return; }   /* became a $2F at clock $20: pushes, no repaint */
    if (!in_play()) { keep(o); return; }
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    for (int i = 0; i < 3; ++i) mm6x1_bg_color(5 + i, rd(5, 0xBAF6u + (unsigned)i));
    /* MM1 stores the push ($9C-$9E), it does not add it: with the wall breaker from $1D still running (the
     * walk from screen $1C, the checkpoint already passed) a second pusher changes nothing, so this one goes */
    if (R(0x0684) && en_count(o->stage, 0x2F) == 0) {   /* checkpoint return: DEC type, clock $20 */
        o->phase = PH_SVC; o->timer = 0x20; o->aux = 0;
        if (en_trace()) fprintf(stderr, "[set1] service: checkpoint return, the push goes on\n");
        return;
    }
    o->fate = 2;
}

/* Wily 1's $3B (B5: 6708 trigger_barriers, MM1_WILY_STAGES.md 2.1; record 23:($E4,$AC), MM6 page 11) on its
 * first tick: it becomes a Foot Holder itself (type $13, flags $42: facing right, contact; velocity row $CC)
 * and spawns a second one (spawn_entity_of_type: the parent's x / y / screen, flags $02: facing left,
 * clock 0) whose x is then set to $4C, row $CC: (x, $AC) facing right and (page:$4C, $AC) facing left, both
 * with clock 0 (06:$A40C[$3B] = 0), so on their first tick both turn round and fire (ai_foot_holder). Here
 * the $3B stays (hidden, mm6_boss1x_stub.c) and both holders are new objects. */
void mm6_set1_foot_pair(Obj *o)
{
    int x = px(o->x), y = px(o->y), page = x >> 8;
    for (int i = 0; i < 2; ++i) {
        int k = en_spawn(o->stage, 0x13, i ? page * 256 + 0x4C : x, y, i == 0);
        if (k < 0) break;
        int yv, xv;
        en1_row_raw(0xCC, &yv, &xv);
        en_set_speed(k, xv, -yv);
        W(O_TIMER + k, 0);
        if (en_trace()) fprintf(stderr, "[set1] foot holder %d slot %d at %d,%d facing %s\n", i, k, i ? page * 256 + 0x4C : x, y, i ? "left" : "right");
    }
}

/* MM1 fixed_render zone_priority_override ($D328): every entity drawn while its own position is in a zone gets
 * attribute | $20 (behind the BG) on all its sprites. Stage 7 (Wily 2): screens $1B/$1C/$1F/$20, y >= $B9
 * (the pits); stage 3 (Fire Man): screens 8-9, y $4C-$68 (the pool). MM6 builds OAM per object without a
 * slot map, so each object-pass sprite ($06F1..) goes with the nearest drawn object (slot 0-$16, flags bit 0
 * clear) within 32 px; the sprite goes behind when that object is in a zone. Called at the end of the object
 * pass (mm6_crossover4.c on_split). */
static int in_zone(int st, int screen, int y)
{
    if (st == 7) return (screen == 0x1B || screen == 0x1C || screen == 0x1F || screen == 0x20) && y >= 0xB9;
    if (st == 3) return (screen == 8 || screen == 9) && y >= 0x4C && y <= 0x68;
    return 0;
}
static void arrival(int k)
{
    int bp = mm6x1_boss_page(8), held = R(0x03A0) == 0x04 && R(0x0441) == 0x39 && R(0x04B4) == 0;
    if (S.pend && R(0x03A0) != 0x04) S.pend = 0;        /* died / beamed in (a reload): no push carried */
    if (!S.pend || bp <= 0 || !(movable() || held)) return;
    if (R(0x57) < bp) {                                  /* in play before the room: still pushed? */
        /* (MM6 deletes the objects as the scroll starts, with the player still in play on the last screen) */
        if (!held && R(0x046F) + 1 < bp && !en_count(k, 0x2F) && !en_count(k, 0x30)) S.pend = 0;
        return;
    }
    /* MM6's scroll moves him one more frame after he is back in his routine: wait for its boss-intro hold
     * ($0441 = $39) or one more frame */
    if (!held && S.pend == 1) { S.pend = 2; return; }
    S.pend = 0;
    if (R(0x046F) != bp) return;
    W(O_XPAGE, (uint8_t)bp); W(O_X, 0x18); W(O_XSUB, 0x70);
    en_push_player(k, PUSH);
    if (en_trace()) fprintf(stderr, "[set1] boss room: pushed to MM1's x\n");
}
void mm6_set1_sprites(void)
{
    int k = mm6_crossover_current(), st = mm6x_mm1_stage(k);
    if (st == 8 && !cyc_mod_isolated()) arrival(k);
    if (st != 3 && st != 7) return;
    const M4Layout *L = mm6x1_layout(st);
    if (!L) return;
    int cam = R(0x57) << 8 | R(0x56), n = 0, zx[0x17], zy[0x17], zin[0x17], any = 0;
    for (int s = 0; s < 0x17; ++s) {
        if (!R(0x03A0 + s) || (R(0x03B7 + s) & 1)) continue;
        int page = R(0x046F + s), y = R(0x04CB + s), x = (page << 8 | R(0x0486 + s)) - cam;
        if (x < -32 || x > 287) continue;
        zx[n] = x; zy[n] = y;
        zin[n] = page < L->pages && in_zone(st, (uint8_t)L->screen[page], y);
        any |= zin[n++];
    }
    if (!any) return;
    for (int i = R(0x06F1) & 0xFC; i < 256; i += 4) {
        int sy = R(0x0200 + i) + 1 + 4, sx = R(0x0203 + i) + 4, best = -1, bd = 33 * 33;
        if (sy >= 240) continue;
        for (int j = 0; j < n; ++j) {
            int dx = sx - zx[j], dy = sy - zy[j], d = dx * dx + dy * dy;
            if (d < bd) { bd = d; best = j; }
        }
        if (best >= 0 && zin[best]) W(0x0202 + i, R(0x0202 + i) | 0x20);
    }
}

/* MM1 $C8B0 pickup_full_refill: HP and the 7 weapon energies to 28 at once, then sound $1A. Here every owned
 * weapon, MM6's own and the crossover's (MM6's M-tank refill, one unit per call, repeated until nothing is left to fill). */
void mm6_set1_full_refill(void)
{
    if (!mm6_weapons_page())                       /* MM6's own nine ($80 = not owned), as mm6_tanks.c's M-tank */
        for (int i = 1; i <= 9; ++i) if (R(0x0688 + i) != 0x80) W(0x0688 + i, 0x1B);
    for (int i = 0; i < 64 && mm6_weapons_refill_all(1); ++i) mm6_weapons_refill_all(0);
    mm6_music_mm1_sfx(0x1A);
}

static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S) return -1;
    S.version = S_VERSION;
    memcpy(out, &S, sizeof S);
    return (int)sizeof S;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof S && in[0] == S_VERSION); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    memset(&S, 0, sizeof S);
    if (len) memcpy(&S, in, sizeof S);
    return 1;
}
void mm6_set1_register(void)
{
    nes_mod_register_savestate_hook("mm6.set1", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.set1", ss_valid);
}
