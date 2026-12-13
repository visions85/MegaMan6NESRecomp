/* [S1] Stand-ins for Mega Man 1's Wily-stage objects that have no AI yet (crossover 63-66).
 *
 * Without an AI mm6_enemies.c leaves a kind out of the lists. These are placed so the stages can be played start
 * to boss room; the phase-2 workers (WILY1_DESIGN.md: B1a / B1b / B1c) replace them: a real AI file's lookup goes
 * before this one in mm6_enemies.c ai1_for (its lookup returns the AI for the type, so this one is not asked).
 * Kinds: mm6_enemies1x.c (MM1 hp / hitbox / contact / damage rows; mm6_boss1x_anims adds a boss's anims).
 *   Bosses, by MM1 boss mode (pseudo type $80 + mode, one object in the boss room: mm6_enemies1x.h):
 *     $86 Yellow Devil (W1), $87 Copy Robot (W2), $88 CWU-01P (W3), $89 Wily Machine 1 (W4, phase 2 = mode $0A).
 *     A stand-in shows its first anim in place, takes hits (MM1's damage rows) and, beaten, clears the stage
 *     (mm6_wily1_boss_down: after MM1's hold).
 *   $3B (B5: 6708, MM1_WILY_STAGES.md 2.1 / 2.2 / 2.4), on its first tick: Wily 1, the two Foot Holders ($13,
 *     itself and a second at x $4C); Wily 2 / Wily 4, the refight of the screen's mode (W2 $1C Cut, $20 Elec,
 *     at x $40 facing right; W4 05:$BDCA: $1D Bomb, $1E Fire, $1F Ice, $20 Guts): its Robot Master kind ($80 +
 *     mode, the generated one) as a stand-in (mm6_boss1x_refight: first anim, MM1 hits). Won: the room's solid
 *     record opens (mm6x1_refight_won, MM1 $C14E[mode] -> type 0) and on Wily 4 a warp item $43 falls at
 *     (x 8, y $B0). Then the $3B stays (hidden) so the room does not start the refight again.
 *   $43 warp item: falls to the floor; touched, Mega Man warps to the next page (mm6_wily1_warp: a reload there).
 *   $45 Yashichi: touched, HP and every weapon full and gone (MM1 pickup_full_refill; [H1] mm6_set1.c).
 * State: the objects' RAM only (Obj fields). */
#include "mm6_enemies_ai.h"
#include "mm6_enemies1x.h"
#include "mm6_crossover.h"
#include "mm6_crossover1.h"
#include "mm6_wily1.h"
#include "mm6_set1.h"
#include "cyc_mod.h"
#include <stdio.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define HP 0x03E5               /* MM6's player HP (mm6_tanks.c) */
#define HP_FULL 0x1B

static int wily_boss(int t) { return t >= MM6_EN1X_DEVIL && t <= MM6_EN1X_MACHINE; }
static int touched(const Obj *o, int rx, int ry)
{
    int x, y;
    en_player_pos(&x, &y);
    int dx = x - px(o->x), dy = y - px(o->y);
    return dx > -rx && dx < rx && dy > -ry && dy < ry;
}
static void show(Obj *o)
{
    if (o->kd->nanims) en_anim(o, mm6_en1x_anim(o->kd->anim) ? mm6_en1x_anim(o->kd->anim)->id : o->kd->type, o->timer, 1);
    else en_hold(o, 0);
    o->timer = (o->timer + 1) & 0xFF;
}
static void boss(Obj *o)
{
    show(o);
    if (en_take_hits(o) == 2 && wily_boss(o->kd->type)) mm6_wily1_boss_down(o->stage);
}

/* the refight Robot Master (a generated kind: its anims are in k_mm2_anim, not ours) */
static void refight_rm(Obj *o)
{
    static const uint8_t k_stand[6] = {0x1B, 0x1F, 0x1D, 0x21, 0x23, 0x25};   /* each Robot Master's first own anim id */
    int id = o->kd->type >= 0x80 && o->kd->type < 0x86 ? k_stand[o->kd->type - 0x80] : -1;
    if (id >= 0 && en_anim_frames(o, id) > 0) en_anim(o, id, o->timer++, 1);
    else en_hold(o, 0);
    if (en_take_hits(o) != 2) return;
    int page = px(o->x) >> 8;
    mm6x1_refight_won(page);
    if (mm6x_mm1_stage(o->stage) == 9) en_spawn(o->stage, 0x43, page * 256 + 8, 0x40, 1);   /* falls to y $B0 (warp) */
    if (en_trace()) fprintf(stderr, "[boss1x] refight $%02X won on page %d\n", o->kd->type, page);
}
static void trigger(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (o->phase) return;                                           /* done: stays so the room does not restart it */
    o->phase = 1;
    int s = mm6x_mm1_stage(o->stage), x = px(o->x), page = x >> 8;
    if (s == 6) { mm6_set1_foot_pair(o); return; }                  /* [H1] Wily 1: the Foot Holder pair */
    const M4Layout *L = mm6x1_layout(s);
    int m = L && page < L->pages ? mm6_en1x_refight_mode(s, (uint8_t)L->screen[page]) : -1;
    if (m < 0) return;
    int k = en_spawn(o->stage, (uint8_t)(0x80 + m), page * 256 + (s == 7 ? 0x40 : 0xC0), 0xB3, s == 7);
    if (en_trace()) fprintf(stderr, "[boss1x] refight mode %d on page %d (slot %d)\n", m, page, k);
}
static void warp(Obj *o)
{
    show(o);
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (o->y < (0xB0 << 8)) o->y += 0x200;                          /* falls to MM1's floor line */
    if (!touched(o, 12, 16)) return;
    int page = (px(o->x) >> 8) + 1;
    o->fate = 2;
    mm6_wily1_warp(o->stage, page);
}
static void yashichi(Obj *o)
{
    show(o);
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (!touched(o, 12, 16)) return;
    W(HP, HP_FULL);
    mm6_set1_full_refill();                                         /* [H1] MM1 $C8B0: every weapon too, sound $1A */
    o->fate = 2;
}

AiFn mm6_boss1x_stub(uint8_t t)
{
    return wily_boss(t) ? boss : t == 0x3B ? trigger : t == 0x43 ? warp : t == 0x45 ? yashichi : NULL;
}
/* asked first by ai1_for: the Robot Master kinds on the Wily stages are refights (their real AIs would end the stage) */
AiFn b1w_refight_ai(uint8_t type);              /* [B1c] mm6_boss1w_refight.c: the real refights */
AiFn mm6_boss1x_refight(uint8_t t)
{
    AiFn f = b1w_refight_ai(t);                     /* [B1c] */
    if (f && t >= 0x80 && t < 0x86) return f;
    return t >= 0x80 && t < 0x86 && mm6x_is_wily1(mm6_crossover_current()) ? refight_rm : NULL;
}
