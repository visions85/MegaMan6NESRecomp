/* [B1a] Mega Man 1's CWU-01P (Wily 3, MM1 stage 8, boss mode 8, screen $2F): MM1_WILY_BOSSES.md 2.3.
 * MM1 code (mm1-plasticsmoke; its "machine" labels are CWU's): cwu_handler 7:$EC4F (the invisible controller),
 * machine_attack_ai 7:$F3FC (the bubble, type $3A), machine_spawn_flames 7:$F4A6 (a bubble), machine_damage_phase
 * 7:$F4D8 (a bubble killed), machine_intro 7:$F105 (mode 8: only the bar). Tables read from the ROM: the bubble
 * rows 7:$F4F5 / $F4FC / $F503 [kills] (across / up / down), spawn points 7:$F50A / $F50D, colours 7:$F50F.
 *
 * Objects (S1's boss object $88 is the controller; the bubble is MM1 type $3A, its own kind, a child of $88 in
 * mm6_enemies1x.c's table; the bubble's shot is MM1's type-0 simple entity with anim $7C, here a child of $88):
 *   - controller ($88, placed): hidden, no contact. Waits for the camera on the boss room, then slot 8 (the bar),
 *     MM1's boss music $0B and the fill (the player frozen). phase = MM1 seq_step (5 countdown, 6 a bubble out,
 *     7 after a kill), timer = $44 then $3F (MM1 reuses $44 as the countdown, then the kill count), aux = kills.
 *     o->hp = MM1 boss hp - 1 (28 full); each kill -4 (7 bubbles); MM1 hp 0 -> stage_clear_tally at once (no orbs).
 *   - bubble ($3A, spawned): phase bit 0 = MM1's $0580 once-per-overlap guard; timer = anim_ctrl (the shot
 *     schedule, $DE); aux = anim_frame (frames 0-3, held at 3); vx / vy as MM1's xvel (magnitude along the facing)
 *     and -yvel; hp 20 (MM1's spawn default), MM1's type-$3A enemy rows (b1w_part_hits; themed picks: chart's 10).
 *   - shot ($88, spawned, phase SHOT): anim $7C, aimed at 2.00 (aim_velocity_at_player), straight, gone off screen.
 * Contact: 4 for the bubble and the shot (F:$FEBB[8]). No stage RAM used. */
#include "mm6_boss1w.h"
#include "mm6_enemies1x.h"
#include "cyc_ring.h"
#include <stdio.h>

enum { CWU = MM6_EN1X_CWU, BUBBLE = 0x3A, MODE = 8, A_SHOT = 0x7C };
enum { ST_WAIT = 0, ST_BAR = 1, ST_COUNT = 5, ST_LIVE = 6, ST_KILLED = 7 };
enum { SHOT = 0x40 };                                             /* a child $88 that is the bubble's shot */

static uint8_t rd7(unsigned a) { return b1w_rd(7, a); }
static int room_x0(const Obj *o) { int p = b1w_boss_page(o->stage); return p < 0 ? 0 : p << 8; }
static int ctl_slot(void)                                         /* the controller in slot 8, or -1 */
{
    return R(O_TYPE + 8) && en_slot_kind(8) == CWU && R(O_INDEX + 8) != 0xFF ? 8 : -1;
}

/* ---- the bubble ---- */
/* load_velocity_row: MM1's row into the bubble (vx magnitude, vy = -yvel) */
static void row(Obj *o, int r) { en1_row(o, r); }
static int kills(void) { int c = ctl_slot(); return c < 0 ? 0 : R(O_AUX + c); }
static void turn(Obj *o, int right)                               /* machine_turn_a / _b: flags $46 / $06, across row */
{
    o->right = right;
    row(o, rd7(0xF4F5u + (unsigned)kills()));
}
static void go_down(Obj *o) { row(o, rd7(0xF503u + (unsigned)kills())); }   /* machine_go_left: the down row */
static int spawn_bubble(const Obj *c)                             /* machine_spawn_flames: 1 = spawned */
{
    b1w_qa_rng();
    int r = en1_random(3);
    int x = rd7(0xF50Au + (unsigned)r), y = rd7(0xF50Du + (unsigned)r);
    int s = en_spawn(c->stage, BUBBLE, room_x0(c) + x, y, 0);
    if (s < 0) return 0;
    W(O_PHASE + s, 0); W(O_AUX + s, 0); W(O_TIMER + s, 0xDE); W(O_HP + s, 20);
    W(O_XSUB + s, 0); W(O_YSUB + s, 0);
    /* the first move by the roll (flags $06 = facing left first) */
    Obj b = {0};
    b.slot = s; b.stage = c->stage; b.right = 0;
    int yv, xv;
    if (r == 0) { en1_row_raw(rd7(0xF503u + (unsigned)R(O_AUX + c->slot)), &yv, &xv); b.right = 0; }
    else { en1_row_raw(rd7(0xF4F5u + (unsigned)R(O_AUX + c->slot)), &yv, &xv); b.right = r == 1; }
    W(O_FLAGS + s, (R(O_FLAGS + s) & ~0x40) | (b.right ? 0x40 : 0));
    en_set_speed(s, xv, -yv);
    if (en_trace() || b1w_tracing()) fprintf(stderr, "[cwu] frame %u bubble at %d,%d (roll %d) slot %d\n", (unsigned)cyc_ring_frame, x, y, r, s);
    en_run_now(s);                                                /* (MM1's entity pass runs it this frame) */
    return 1;
}
/* MM1 anim of an anim-$FF entity (06:$8770[type]: header = last state << 4 | rate) */
static int anim_hdr(int type)
{
    unsigned p = b1w_rd(6, 0x8770u + 2u * (unsigned)type) | (unsigned)b1w_rd(6, 0x8771u + 2u * (unsigned)type) << 8;
    return b1w_rd(6, p);
}
static int anim_step(int fr, int type)
{
    int h = anim_hdr(type), rate = h & 0x0F, last = h & 0xF0;
    if ((fr & 0x0F) < rate) return fr + 1;
    return (fr & 0xF0) >= last ? 0 : (fr & 0xF0) + 0x10;
}
static void fire(Obj *o)                                          /* the type-0 shot, anim $7C, aimed 2.00 */
{
    int x = px(o->x), y = px(o->y) & 0xFF;
    int vx, vy, right;
    b1w_aim(x, y, 0x200, &vx, &vy, &right);
    o->right = right;                                             /* (player_dx_and_face; flags put back after) */
    int s = en_spawn(o->stage, CWU, x, y, right);
    if (s < 0) return;
    W(O_PHASE + s, SHOT); W(O_TIMER + s, 0); W(O_AUX + s, 0);
    en_set_speed(s, right ? vx : -vx, vy);
}
static void killed(Obj *o)                                        /* machine_damage_phase */
{
    int c = ctl_slot();
    if (c >= 0) {
        int k = R(O_AUX + c) + 1;
        W(O_AUX + c, k);
        W(O_PHASE + c, R(O_PHASE + c) + 1);
        W(O_TIMER + c, 0x7F);                                     /* ($7E; +1: slot 8 runs after the bubble this frame) */
        W(O_HP + c, (uint8_t)(R(O_HP + c) - 4));
        uint8_t col = rd7(0xF50Fu + (unsigned)k) & 0x3F;          /* $03EA = sprite row 2 colour 2 */
        W(0x037A, col); W(0x46, 1);
        if (en_trace() || b1w_tracing()) fprintf(stderr, "[cwu] frame %u bubble %d down, bar %d\n", (unsigned)cyc_ring_frame, k, (int8_t)R(O_HP + c));
    }
    o->fate = 5;                                                  /* (MM1: the generic explosion, type $1B) */
}
static void bubble(Obj *o)
{
    if (b1w_dying(o)) return;
    /* anim clamp at frame 3 */
    if ((o->aux & 0xF0) == 0x30) o->aux = 0x30;
    /* the shot schedule (ent_timer, the freeze, is never set in the fight) */
    int keep = o->right;
    if (--o->timer < 0) o->timer = 0xFF;
    if (o->timer < 0x60 && !(o->timer & 0x1F)) {
        fire(o);
        o->right = keep;
        if (!o->timer) o->timer = 0xDE;
    }
    /* motion_tick: the damage step, then the move */
    uint8_t g = o->phase & 1;
    int r = b1w_part_hits(o, BUBBLE, B1W_CWU, &g);
    o->phase = (o->phase & ~1) | g;
    if (r == B1W_KILLED) { killed(o); return; }
    int mv = en1_motion(o, 0, 30, 30);
    if (mv & EN1_GONE) { o->fate = 0; }                           /* (never off the room's edges: MM1's turns first) */
    /* the turns (clockwise round x $30-$D0, y $40-$A0) */
    int yv = -o->vy, ypx = (yv >> 8) & 0xFF, x = px(o->x) & 0xFF, y = px(o->y) & 0xFF;
    if (ypx) {
        if (!(ypx & 0x80)) { if (y < 0x40) turn(o, 1); }         /* moving up: at the top, right */
        else if (y >= 0xA0) turn(o, 0);                          /* moving down: at the bottom, left */
    } else if (!o->right) {
        if (x < 0x30) row(o, rd7(0xF4FCu + (unsigned)kills())); /* moving left: up */
    } else if (x >= 0xD0) go_down(o);                             /* moving right: down */
    o->cls = (uint8_t)(0x10 | (b1w_contact(MODE) & 0x0F));
    o->hitbox = (uint8_t)en_hitbox(60, 60);
    o->hidden = 0;
    en_hold(o, o->aux >> 4);
    if (b1w_tracing()) fprintf(stderr, "[cwu-b] %u %02X %02X %02X %02X\n", (unsigned)cyc_ring_frame, px(o->x) & 0xFF, px(o->y) & 0xFF, o->aux & 0xFF, o->timer & 0xFF);
    o->aux = anim_step(o->aux, BUBBLE);
}

/* ---- the shot ---- */
static void shot(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    if (b1w_dying(o)) return;
    o->x += o->right ? o->vx : -o->vx;                            /* (MM1 simple entity: xvel along the facing) */
    o->y += o->vy;
    int sx = px(o->x) - CAM_X, y = px(o->y);
    if (sx < 0 || sx > 255 || y < 0 || y >= 0xF0) { o->fate = 2; return; }
    o->cls = (uint8_t)(0xD0 | (b1w_contact(MODE) & 0x0F));
    o->hitbox = (uint8_t)en_hitbox(6, 8);
    o->hidden = 0;
    en_anim_hold(o, A_SHOT, o->aux >> 4);
    o->aux = (o->aux + 1) & 0xFF;                                 /* (a one-frame anim) */
}

/* ---- the controller ---- */
static void controller(Obj *o)
{
    if (b1w_dying(o)) return;
    if (b1w_moved_now(o)) return;
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    switch (o->phase) {
    case ST_WAIT:
        if (!b1w_room_locked(o)) return;
        o->slot = b1w_to_slot8(o->slot);
        b1w_boss_music();
        b1w_start_bar(o);
        b1w_lock_input(1);
        o->phase = ST_BAR; o->timer = 0; o->aux = 0;
        if (en_trace() || b1w_tracing()) fprintf(stderr, "[cwu] room locked: bar\n");
        return;
    case ST_BAR:                                                  /* machine_fight_start: boss_hp_fill */
        b1w_lock_input(1);
        if (!b1w_fill_bar(o)) return;
        o->timer = 0x3F; o->phase = ST_COUNT;
        b1w_lock_input(0);
        return;
    case ST_COUNT:                                                /* cwu_handler seq 5 */
        if (--o->timer > 0) return;
        o->timer = 0; o->phase = ST_LIVE; o->aux = 0;
        spawn_bubble(o);                                          /* (MM1 ignores a missing slot here) */
        return;
    case ST_LIVE:
        return;
    case ST_KILLED:
        if (o->timer == 0x7F) { o->timer = 0x7E; return; }         /* (the kill frame: MM1's handler ran before it) */
        if (o->hp < 0) {                                          /* MM1 hp 0: stage_clear_tally */
            b1w_boss_death(o, B1W_DF_NOORBS);
            return;
        }
        o->timer = (o->timer - 1) & 0xFF;
        if (o->timer) return;
        if (spawn_bubble(o)) o->phase = ST_LIVE;
        return;
    default:
        return;
    }
}

static void ai(Obj *o)
{
    if (o->kd->type == BUBBLE) { bubble(o); return; }
    if (R(O_INDEX + o->slot) == 0xFF && o->slot != 8) {           /* a child of $88 */
        if (b1w_dying(o)) return;
        if ((o->phase & 0xF0) == SHOT) { shot(o); return; }
        o->fate = 2; return;
    }
    controller(o);
}
AiFn b1w_cwu_ai(uint8_t type)
{
    if (type != CWU && type != BUBBLE) return NULL;
    return ai;
}
int b1w_cwu_anims(int type, uint8_t *ids, int cap) { (void)type; (void)ids; (void)cap; return 0; }   /* ($7C is the kind's first) */
