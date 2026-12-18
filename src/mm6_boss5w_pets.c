/* [W5a] Mega Man 5's Wily 1 boss, Big Pets [?] (MM5 stage $0C screen $1B = crossover 72 page 27), on the MM5
 * castle base (mm6_boss5w.h). Research: tools/crossover/mm5/MM5_ENDGAME_BOSSES.md 3.1; MM5 bank $02 $A000-$A28E
 * (types $4F head, $7A blocks, $7B mini robots; $71 = the RTS stub 1C:$8A63). Tables read from the ROM:
 * the fade 02:$A26F, the robots' x 02:$A283, the eye's shootable bits 02:$A28B.
 *
 * MM5 (and here, state by state):
 *   WAIT    $A000: 1C:$84A6 freeze once the player is free (state 0: here standing in the room, the camera on
 *           its page) -> state $19 (input locked), music $0A; the deferred redraw of screen $1D ($1E/$23).
 *   REDRAW  the redraw takes 17 frames (measured in the MM5 recomp: freeze 2969, setup 2986).
 *   SETUP   $A017: $9D = $78 = $79 = 0, mode 7 ($99 = 7, line $9B = $80), $FD = 2 (the picture: NT $2800 =
 *           screen $1D, here the split layer nametable), R1 = $E8 (BG tiles $80-$FF: mm6x5_bg_chr), level $30.
 *   FADE    1C:$8420 every 4th frame ($9D & 3 = 0, $9D = 0 at the setup frame): BG 1-3 and SP2/SP3 = $A26F -
 *           level (< 0 -> $0F), level - $10; the 4th step (level 0) borrows: the parts appear (flags bit 2
 *           cleared on slots 8-$17), and the fill starts that frame.
 *   FILL    1C:$8477: hp 0, +1 every 4th frame to 28 (112 frames), then the player is free; t = 210, the eye's
 *           anim held at phase 2.
 *   FIGHT   $A067 every frame: t - 1 (at 0: t = 210 and 1 or 2 robots: ($E4 + $E7 + C) & 3 = 0 -> one); the
 *           eye: sub $C2 (opening, held at phase 2 = open) unless both bands ($78 / $79) are 0 or $FF (then $C3,
 *           closing, held at 2 = closed); shape bit 6 = $A28B[(sub $C3 ? 3 : 0) + phase] (open only).
 * The head runs in slot 8 (MM5: slot 8 too, before the blocks in 9 / 10): it reads the bands the blocks wrote
 * the frame before (kept in its vx), as MM5's head does. MM5's IRQ mode 7 (IRQs at lines $80 / $A0) shows
 * the picture at x 0, from line 129 at x = $78 (the upper block's band), from line 161 at x = $79 (the lower
 * one, floor included): the layer's top part + two mod-written splits here. Checked against the MM5 recomp:
 * the lower block's band, frame by frame from the hit (166 frames), is the same.
 * Blocks ($7A, $A116; only while the meter is on, player state < 8 and not Gravity Hold selected): a player shot
 * on the block (fixed $EFF8, box $21) -> left at 4.00 to x $20 (46 f), 30 f stop (1-px jitter its first 10),
 * right at 2.00 to $D8 (92 f), a 6-f jitter, idle. Every active frame: band = $D8 - x, contact damage 5 with
 * box $32 (a rider is carried by the block's move: $A1F6). Here each block is an invisible MM6 platform
 * (class 5, box $21) with a child (W5A_R_HIT) that takes the shots (class 1 idle, $D while moving: MM5's moving
 * block lets shots through) and deals the contact damage (box $32, 4 px shorter so a rider is not hurt).
 * Robots ($7B, $A214): rise at 2.00 until they leave the top (y < 0), then from y 0 at the picked x zig-zag
 * down-left at 1.6A / 1.6A, the horizontal direction flipping every 22 frames; hp 1, contact 2.
 * $71: a static box between eye and blocks, contact 5, every shot deflects (row 0, shootable): class 6.
 * Death: MM5's $AD (mm6_boss5w_ad.c).
 *
 * RAM (no C statics): the head (slot 8 from the freeze): phase = state, timer = the redraw count, then t;
 * aux = the eye anim (bit 7: sub $C3, bits 4-6 phase, bits 0-3 tick); vx = the bands of the previous frame
 * ($78 | $79 << 8); vy = the intro count (the fade / fill: MM5's $9D from the setup); hp = the bar.
 * A block: phase = its state, timer = t, aux = its hit child's slot + 1. The hit child: phase W5A_R_HIT
 * (placed by its block). A robot: phase W5A_R_ROBOT (| 1 once zig-zagging, | 4 moving right), timer = the 22-frame count,
 * aux = the target x, vy = the anim clock. */
#include "mm6_boss5w_w5a.h"
#include "mm6_layer4.h"
#include "mm6_crossover5.h"
#include "mm6_enemies5_shots.h"
#include "mm6_enemies5x.h"
#include "mm6_weapons.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TRACE(...) do { if (w5a_tracing() || b5w_tracing()) fprintf(stderr, __VA_ARGS__); } while (0)

enum { T_HEAD = 0x4F, T_BLOCK = 0x7A, T_BOX = 0x71, T_ROBOT = 0x7B, BODY_SCREEN = 0x1D, B02 = 0x02 };
enum { S_WAIT, S_REDRAW, S_FADE, S_FIGHT };
enum { W5A_R_HIT = 0x80, W5A_R_ROBOT = 0x82 };             /* children ($82 | 1: zig-zag) */
enum { B_IDLE, B_LEFT, B_STOP, B_RIGHT, B_JIT };
enum { SUB_OPEN = 0xC2, SUB_CLOSE = 0xC3, SUB_ROBOT = 0xBE, SUB_BOX = 0xBF };
enum { A_FADE = 0xA26F, A_ROBX = 0xA283, A_SHOOT = 0xA28B };


static uint8_t rd(unsigned a) { return b5w_rd(B02, a); }
static int page_x(const Obj *o) { return px(o->x) & ~0xFF; }
static int loc_x(const Obj *o) { return px(o->x) & 0xFF; }
static uint8_t hb(int shape) { int w, h; b5w_shape_box(shape, &w, &h); return (uint8_t)en_hitbox(w, h); }

static int head_slot(void)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (R(O_TYPE + s) && en_slot_kind(s) == T_HEAD && R(O_PHASE + s) < 0x80) return s;
    return -1;
}
static int fighting(void) { int h = head_slot(); return h >= 0 && R(O_PHASE + h) == S_FIGHT; }
static int shown(void)                                           /* parts visible from the fill on (the fade's borrow) */
{
    int h = head_slot();
    if (h < 0) return 0;
    int p = R(O_PHASE + h), c = R(O_VYSUB + h) | R(O_VY + h) << 8;
    return p == S_FIGHT || (p == S_FADE && c > 12);
}
/* a block's band ($D8 - x): the block at y $90 -> $78, else $79 */
static int bands_now(void)
{
    int b78 = 0, b79 = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        if (!R(O_TYPE + s) || en_slot_kind(s) != T_BLOCK) continue;
        int v = (0xD8 - R(O_X + s)) & 0xFF;
        if (R(O_Y + s) == 0x90) b78 = v; else b79 = v;
    }
    return b78 | b79 << 8;
}

/* ---- the picture: screen $1D in the layer nametable, mode 7's two bands ---- */
static void ask_layer(const Obj *o, int bands)
{
    Mm6x4Layer l;
    memset(&l, 0, sizeof l);
    l.top = 1; l.y = 0; l.screen = BODY_SCREEN; l.topx = 1; l.top_x = 0;
    l.nsplit = 2;
    l.split[0] = (Mm6x4Split){.line = 0x81, .layer = 1, .y = 0x81, .cam = 0, .x = (uint8_t)bands};
    l.split[1] = (Mm6x4Split){.line = 0xA1, .layer = 1, .y = 0xA1, .cam = 0, .x = (uint8_t)(bands >> 8)};
    mm6x4_layer(o->stage, &l);
}
/* 1C:$8420's colours: $A26F (20 bytes: BG 1-3, SP2, SP3, each c0-c3) - level; white = fixed $E208 ($30) */
static void colours(const Obj *o, int level, int white) { w5a_fade(o->stage, B02, A_FADE, level, white); }

/* ---- the eye's anim (MM5's engine: the AI sets sub / holds the tick, then the engine steps) ---- */
static int eye_sub(const Obj *o) { return (o->aux & 0x80) ? SUB_CLOSE : SUB_OPEN; }
static int eye_phase(const Obj *o) { return (o->aux >> 4) & 7; }
static void eye_set(Obj *o, int sub, int phase, int tick) { o->aux = (sub == SUB_CLOSE ? 0x80 : 0) | (phase & 7) << 4 | (tick & 15); }
static void eye_step(Obj *o)
{
    int sub = eye_sub(o), ph = eye_phase(o), t = (o->aux & 15) + 1;
    if (t >= w5a_anim_d(o, sub)) { t = 0; if (++ph > w5a_anim_last(o, sub)) ph = 0; }
    eye_set(o, sub, ph, t);
}

/* ---- robots ---- */
static void spawn_robots(Obj *o)
{
    int n = en_rng4_mix(0, 3, -1) & 3 ? 1 : 0;                    /* $A071: LDA $E4 / ADC $E7 (carry 0) */
    int prev = n;                                                 /* ($12 = the count's value at first) */
    for (int i = n; i >= 0; --i) {
        unsigned j = en_rng4_mix(0, 1, 0) & 7u;                   /* $A0A2: $E4 = $E4 + $E5 */
        int x = rd(A_ROBX + j);
        if (x == prev) x = rd(A_ROBX + ((j + 1) & 7u));
        prev = x;
        int s = en_spawn(o->stage, T_HEAD, page_x(o) + 0xD8, 0x34, 0);
        if (s < 0) break;
        W(O_PHASE + s, W5A_R_ROBOT); W(O_TIMER + s, 0); W(O_AUX + s, (uint8_t)x);
        W(O_VY + s, 0); W(O_VYSUB + s, 0); W(O_HP + s, 1);
        TRACE("[pets] frame %u robot to x %d\n", (unsigned)cyc_ring_frame, x);
    }
}
static void robot(Obj *o)
{
    if (!(o->phase & 1)) {                                        /* E94A: y - 2.00 */
        o->y -= 0x200;
        if (o->y < 0) {                                           /* left the top: $A21C */
            o->y = 0; o->x = (int32_t)(page_x(o) + o->aux) << 8;
            o->phase = W5A_R_ROBOT | 1; o->timer = 0x16;          /* dir 6: down-left */
        }
    }
    if (o->phase & 1) {                                           /* $A24E: x / y by 1.6A, x flips every 22 */
        o->x += (o->phase & 4) ? 0x16A : -0x16A;
        o->y += 0x16A;
        if (!--o->timer) { o->timer = 0x16; o->phase ^= 4; }
        if (px(o->y) >= 0xF0) { o->fate = 2; return; }
    }
    o->right = 0;                                                 /* (MM5 restores the flags: it never turns) */
    o->cls = (uint8_t)(0x10 | (b5w_contact(T_ROBOT) & 15)); o->hitbox = hb(0xC0);
    int hp = o->hp, r = hits5(o, T_ROBOT, &hp);
    o->hp = hp;
    if (r == 3) { o->fate = 2; return; }
    if (r == 2) { o->fate = 1; return; }
    o->hidden = 0;
    en_anim(o, SUB_ROBOT, o->vy & 0x7FFF, 1);
    o->vy = (o->vy + 1) & 0x7FFF;
}

/* ---- the head ---- */
static void head(Obj *o)
{
    int d = w5a_ad_run(o);
    if (d) { if (d == 1) ask_layer(o, o->vx); return; }
    if (b5w_moved_now(o)) return;
    o->right = 0; o->flash = 0;
    o->hitbox = hb(0x89);
    switch (o->phase) {
    case S_WAIT: {
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        if (!w5a_freeze_ready(o)) return;
        o->slot = b5w_to_slot8(o->slot);
        b5w_lock_input(1);
        b5w_boss_music(o->stage);
        o->phase = S_REDRAW; o->timer = 0; o->vx = 0; o->vy = 0;
        TRACE("[pets] frame %u freeze\n", (unsigned)cyc_ring_frame);
        return;
    }
    case S_REDRAW:                                                /* the redraw of screen $1D: 17 frames */
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        b5w_lock_input(1);
        if (++o->timer < 17) return;
        o->phase = S_FADE; o->vy = 0;                             /* $A017: $9D = 0 */
        TRACE("[pets] frame %u setup (mode 7, R1 $E8)\n", (unsigned)cyc_ring_frame);
        /* fall through: $A040 this same frame */
    case S_FADE: {                                                /* 1C:$8420 / $8477 */
        b5w_lock_input(1);
        W(O_INBOX + o->slot, 0); o->cls = 0;
        int c = o->vy;
        mm6x5_bg_chr(o->stage, -1, 0xE8, -1);
        ask_layer(o, 0);
        if (c <= 12) {
            o->hidden = 1;
            if (!(c & 3)) colours(o, 0x30 - 4 * c, 0);
            if (c == 12) b5w_start_bar(o);
        }
        if (c >= 12 && b5w_fill_bar(o, c)) {
            b5w_lock_input(0);
            o->phase = S_FIGHT; o->timer = 210;
            eye_set(o, eye_sub(o), 2, 0);
            TRACE("[pets] frame %u fight\n", (unsigned)cyc_ring_frame);
        }
        o->hidden = c < 12;
        if (c >= 12) en_anim_hold(o, eye_sub(o), eye_phase(o));
        o->vy = c + 1;
        return;
    }
    default: break;
    }
    /* S_FIGHT: $A067 */
    if (!o->timer) { o->timer = 210; spawn_robots(o); }
    o->timer = (o->timer - 1) & 0xFF;
    int b78 = o->vx & 0xFF, b79 = (o->vx >> 8) & 0xFF;            /* the bands MM5's head sees (last frame's) */
    int want = ((b78 == 0 || b78 == 0xFF) && (b79 == 0 || b79 == 0xFF)) ? SUB_CLOSE : SUB_OPEN;
    if (want != eye_sub(o)) eye_set(o, want, 0, 0);
    if (eye_phase(o) == 2) eye_set(o, want, 2, 0);
    int shootable = rd(A_SHOOT + (unsigned)((eye_sub(o) == SUB_CLOSE ? 3 : 0) + eye_phase(o))) & 0x40;
    int hit = b5w_hits(o, T_HEAD, B5W_BIGPETS, shootable != 0);
    o->flash = 0;                                                 /* (no blink: the BG whiteout, fixed $E208) */
    if (hit != B5W_KILLED && w5a_qa_kill()) hit = B5W_KILLED;   /* QA: MM6_W5A_KILL=frame */
    if (hit == B5W_KILLED) { w5a_ad_start(o); ask_layer(o, o->vx); return; }
    int contact = b5w_contact(T_HEAD) & 15;
    o->cls = (uint8_t)((shootable ? 0x10 : 0x60) | contact);
    o->hidden = 0;
    en_anim_hold(o, eye_sub(o), eye_phase(o));
    eye_step(o);
    int now = bands_now();
    o->vx = now;
    colours(o, 0, b5w_flash_white());
    mm6x5_bg_chr(o->stage, -1, 0xE8, -1);
    ask_layer(o, now);
    if (w5a_tracing())
        fprintf(stderr, "[pets] f%u t=%d sub=%02X ph=%d bands=%02X/%02X hp=%d rng=%02X%02X%02X%02X\n", (unsigned)cyc_ring_frame,
                o->timer, eye_sub(o), eye_phase(o), now & 0xFF, now >> 8, o->hp + 1, en_rng4(0), en_rng4(1), en_rng4(2), en_rng4(3));
}

/* ---- the blocks ---- */
static int hit_slot(const Obj *o)
{
    int s = o->aux - 1;
    if (s >= FIRST_SLOT && s <= LAST_SLOT && R(O_TYPE + s) && en_slot_kind(s) == T_HEAD && R(O_PHASE + s) == W5A_R_HIT) return s;
    return -1;
}
static void block(Obj *o)
{
    int hs = hit_slot(o);
    if (hs < 0) {                                                 /* its hit child */
        hs = en_spawn(o->stage, T_HEAD, px(o->x), px(o->y), 0);
        if (hs >= 0) { W(O_PHASE + hs, W5A_R_HIT); W(O_CLASS + hs, 0); }
        o->aux = hs >= 0 ? hs + 1 : 0;
    }
    int32_t x0 = o->x, y0 = o->y;
    int rider = en_rider(o);
    W(O_INBOX + o->slot, 0);
    o->hidden = 1;
    o->hitbox = hb(0x21);
    int on = shown();
    o->cls = on ? 0x50 : 0;
    int active = fighting();                                      /* (the meter on, the player free) */
    uint8_t v = hs >= 0 ? R(O_INBOX + hs) : 0;
    if (hs >= 0) W(O_INBOX + hs, 0);
    int idle_ret = 0;
    if (!active) idle_ret = 1;
    else switch (o->phase) {
    case B_IDLE:
        if (mm6_weapons_mm5_index() == 7) { idle_ret = 1; break; }   /* Gravity Hold selected: $A120 */
        if (!v || v == 0x20 || v == 0x30 || v == 0x40) break;
        TRACE("[pets] frame %u block y %d hit ($%02X)\n", (unsigned)cyc_ring_frame, px(o->y) & 0xFF, v);
        o->phase = B_LEFT;
        /* fall through: $A14C this frame */
    case B_LEFT:
        o->x -= 0x400;
        if (loc_x(o) != 0x20) break;
        o->phase = B_STOP; o->timer = 0x1E;
        /* fall through: $A165 */
    case B_STOP:
        if (o->timer >= 0x14) o->x = (int32_t)(page_x(o) + ((loc_x(o) & 0xF0) | (o->timer & 1))) << 8;
        if (--o->timer) break;
        o->phase = B_RIGHT;
        /* fall through: $A193 */
    case B_RIGHT:
        o->x += 0x200;
        if (loc_x(o) != 0xD8) break;
        o->phase = B_JIT; o->timer = 6;
        /* fall through: $A1AC */
    case B_JIT:
        --o->timer;
        o->x = (int32_t)(page_x(o) + ((loc_x(o) & 0xF8) | (o->timer & 1))) << 8;
        if (!o->timer) o->phase = B_IDLE;
        break;
    }
    en_carry(o, rider && o->x != x0, x0, y0);                     /* $A1F6: the conveyor push */
    if (hs >= 0) {                                                /* the hit child: shots (idle) and the contact ($A1CE) */
        int32_t cx = o->x;
        W(O_XPAGE + hs, (uint8_t)(cx >> 16)); W(O_X + hs, (uint8_t)(cx >> 8)); W(O_XSUB + hs, (uint8_t)cx);
        /* [G2] the box's top 4 px lower (bottom kept): MM5 never hurts a rider (|dy| = 28 there, the box's
         * threshold); MM6's nearest hitbox hurt the player on the frame he landed on a moving block */
        int32_t cy = o->y + 0x200;
        W(O_YPAGE + hs, (uint8_t)(cy >> 16)); W(O_Y + hs, (uint8_t)(cy >> 8));
        int w, h; b5w_shape_box(0x32, &w, &h);
        W(O_HITBOX + hs, (uint8_t)en_hitbox(w, h - 8));
        int contact = b5w_contact(T_BLOCK) & 15;
        W(O_CLASS + hs, idle_ret ? 0 : (uint8_t)((o->phase == B_IDLE ? 0x10 : 0xD0) | contact));
    }
}
static void hit_child(Obj *o)                                     /* placed and classed by its block */
{
    o->hidden = 1;
    int alive = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (R(O_TYPE + s) && en_slot_kind(s) == T_BLOCK && R(O_AUX + s) == o->slot + 1) alive = 1;
    if (!alive) o->fate = 2;
}
static void box(Obj *o)                                          /* $71: RTS; MM5's collision does the rest */
{
    W(O_INBOX + o->slot, 0);
    int on = shown();
    o->hidden = !on;
    o->cls = on ? (uint8_t)(0x60 | (b5w_contact(T_BOX) & 15)) : 0;
    o->hitbox = hb(0xE1);
    if (on) en_anim(o, SUB_BOX, (int)(cyc_ring_frame & 0x7FFF), 1);
}
static void ai(Obj *o)
{
    if (w5a_ad_child(o)) return;
    if (o->phase == W5A_R_HIT) { hit_child(o); return; }
    if ((o->phase & ~5) == W5A_R_ROBOT) { robot(o); return; }
    head(o);
}
AiFn w5a_pets_ai(uint8_t type)
{
    return type == T_HEAD ? ai : type == T_BLOCK ? block : type == T_BOX ? box : NULL;
}
