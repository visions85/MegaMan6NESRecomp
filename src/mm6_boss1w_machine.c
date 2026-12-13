/* [B1c] Mega Man 1's Wily Machine (Wily 4 = crossover 66, MM1 stage 9, boss room screen $23 = MM6 page 15):
 * the assembly, phase 1 (mode 9), the phase change, phase 2 (mode $0A) with its orbiting pair, the defeat and
 * Wily's begging, handed to S1's flow (mm6_wily1_boss_down -> castle cleared -> C1's ending).
 * MM1_WILY_BOSSES.md 3.3-3.5, MM1_WILY_STAGES.md 2.4 / 5.5 / 5.6; MM1 code (mm1-plasticsmoke): machine_intro
 * F:$F105, machine_phase1_handler $EC7C, machine_drive $ECB8, machine_phase_transition $F28E,
 * machine_phase2_handler $ED45, boss_defeated $CA2D -> machine_defeated, 05:$BDEB orbiter $48, 05:$BE26 Wily $4A.
 * Every table is read from the player's MM1 PRG at run time (b1w_rd / en1_rd); none is copied here.
 *
 * Objects (all MM6 objects of S1's pseudo kind $89):
 *   - the controller = MM1 slot 1 (Wily in the machine, anim $7E, 20x20; phase 2 the cockpit $85, 16x16): the
 *     placed $89, moved to slot 8 (MM6's bar). phase = P_* state, timer = step counter, aux = MM1 $44.
 *   - parts (phase PART | role): role 0 = slot $10 (tread $74, the lead: its x drives the scroll), 1 = $11
 *     (tread $75; hidden in phase 1; the pod $83 in phase 2), 2-5 = $12-$15 ($80 $81 $82 $7F from $F282 /
 *     $F286 / $F28A). Contact 4 ($FEBB[mode]), shots pass (MM1 flags $02). Moved by the controller (RAM).
 *   - shots (phase K_PROJ | MM1 flags, aux = anim, mm6_boss1_kit.h k_proj): phase-1 shell (record $10, anim $86,
 *     gravity, x speed (|dx| - 8) * 256 / 51), phase-2 carrier (record $11: invisible, aimed at 2.00) and its
 *     orbiter ($48: the carrier + Fire Storm's ring 05:$A4FA / $A502 / $A50A, one step per 4 ticks; hp = the
 *     carrier's slot), the phase change's debris ($84, rows $F391), Wily fleeing ($4A).
 * BG: MM1 draws the machine into the room's nametable (12 strings 05:$8EA1, the damaged one 7:$F348) and
 *   scrolls the whole BG by $AC - x($10) (MM1 has no split). Here the room as MM6 shows it is copied into the
 *   split layer's canvas (mm6_boss2w.c b2w_canvas_*, CIRAM $400) with the strings drawn over it, shifted by the
 *   scroll's coarse part (the room is black over a uniform floor), and the layer covers the screen with the
 *   fine part as its x (mm6_layer4.c). BG CHR: 3:$B800 -> $1900 (56 chunks), 2:$BB00 -> $1200 (16), one a
 *   frame (b1w_chr_upload). BG rows 1-2: black, the four flash rows ($F262, one every 32 frames), the phase
 *   change patch ($F398), the defeat's black (b1w_bg_row).
 * Fight rules: b1w_hits (rows F:$FDEE + 9 / $0A * 8, iframes 9, the themed rows B1W_WM1_1 / _2, the palette
 *   flash). Phase 1 killed: 32 frames held, the death burst (MM6's boss rings at Wily, as the crossover's
 *   MM1 Robot Masters; MM1: orbs $5F, 12 ticks held), the bar refills (56 frames, world held), 7 damage
 *   strings + debris (one a frame, objects move), palette patch, cockpit at x + 4, y - 16, pod at x + $20,
 *   y $73, $44 = $80. Phase 2 killed: 32 held, the burst, the 12-way ring from slot $10 (MM6 rings there),
 *   parts hidden, BG black but entries 5 / 9 ($00), 128 frames held, Wily ($4A) drops from the pod and kneels
 *   (anim frame $10) and begs; MM1's tally (music $00, 1540 frames) is dropped as on every MM1 stage, but its
 *   length is kept: the stage clears so the ending starts 1941 frames after the killing hit, as MM1's.
 * State: object fields; en_stage_ram() bytes 0-7 in the boss room (R_*). No C statics but frame-local caches. */
#include "mm6_boss1_kit.h"
#include "mm6_boss1w.h"
#include "mm6_boss2w.h"
#include "mm6_enemies1x.h"
#include "mm6_crossover1.h"
#include "mm6_wily1.h"
#include "mm6_layer4.h"
#include "cyc_mod.h"
#include "cyc_core.h"
#include "cyc_ring.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

enum { R_CHR = 0, R_STR = 1, R_DMG = 2, R_PAL = 3, R_SEQ = 4, R_SCROLL = 5, R_ON = 6, R_LAYER = 7 };
enum { PAL_STAGE = 0, PAL_BLACK, PAL_F0, PAL_F1, PAL_F2, PAL_F3, PAL_PATCH, PAL_DEAD };
enum { P_WAIT = 1, P_CHR, P_STR, P_TREAD, P_FLASH, P_FILL, P_FIGHT1, P_HOLD1, P_REFILL, P_BREAK, P_FIGHT2,
       P_HOLD2, P_DARK, P_BEG, P_DONE };
#define PART 0x40
#define TYPE MM6_EN1X_MACHINE
#define MODE1 9
#define MODE2 0x0A
#define ENTRY_WAIT 184       /* MM1: the room entered (seq 1) to the first CHR chunk: palette_timer $48 + seq 2's $70 */
#define BEG_TOTAL 1941       /* MM1: the killing hit to the ending's first frame */
#define WILY_CLEAR_HOLD (32 + 0xFF)   /* mm6_wily1.c: boss_down to the clear */
#define CLEAR_TO_ENDING 25   /* measured here: S1's clear to C1's first ending frame (fade, load) */
static const uint8_t k_part_anim_id[2] = {0x74, 0x75};

static uint8_t *sr(void) { return en_stage_ram(); }
static int trace2(void) { const char *e = getenv("MM6_WM1_TRACE"); return e && *e == '1'; }   /* QA: every frame */
static int base_x(const Obj *o) { return (px(o->x) & ~0xFF); }
static int is_mine(int s) { return en_slot_kind(s) == TYPE && R(O_BANK + s) == 0x39; }   /* (O_TYPE holds MM6's id) */
static int ctrl_state(void) { return is_mine(8) && !(R(O_PHASE + 8) & (K_PROJ | PART)) ? R(O_PHASE + 8) : 0; }
static int frozen(void)                                /* the world held: boss_defeated's 32, the fill, the dark */
{
    int p = ctrl_state();
    return ((p == P_HOLD1 || p == P_HOLD2) && R(O_TIMER + 8) <= 32) || p == P_REFILL || p == P_DARK;
}
void b1w_orbs_at(Obj *o, int x, int y, int tick);    /* mm6_boss1w_refight.c: boss_defeated's orbs (tick -1: the ring) */
int b1w_orb_run(Obj *o);
static int part_slot(int role)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (is_mine(s) && R(O_PHASE + s) == (PART | role)) return s;
    return -1;
}
static int lead_x(void) { int s = part_slot(0); return s < 0 ? 0xAC : R(O_X + s); }

/* ---- parts ---------------------------------------------------------------------------------- */
static int part_anim(int role, int phase2)
{
    if (role < 2) return role == 1 && phase2 ? 0x83 : k_part_anim_id[role];
    return b1w_rd(7, 0xF282u + (unsigned)(role - 2));
}
static int spawn_part(const Obj *o, int role, int x, int y)
{
    int s = en_spawn(o->stage, TYPE, base_x(o) + x, y, 0);
    if (s < 0) { if (b1w_tracing()) fprintf(stderr, "[b1w-machine] part %d: no slot\n", role); return -1; }
    W(O_PHASE + s, PART | role); W(O_TIMER + s, 0); W(O_AUX + s, 0); W(O_HP + s, 0);
    en_set_speed(s, 0, 0);
    if (b1w_tracing()) fprintf(stderr, "[b1w-machine] part %d in slot %d at %d,%d\n", role, s, base_x(o) + x, y);
    return s;
}
static void part(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    int role = o->phase & 7;
    if (!is_mine(8) || ctrl_state() == 0) { o->fate = 2; return; }
    int a = part_anim(role, ctrl_state() >= P_FIGHT2);
    if (k_y(o) == 0xF8) { o->hidden = 1; o->cls = 0; return; }
    o->hidden = 0;
    o->hitbox = (uint8_t)en_hitbox(2 * k_hw(a), 2 * k_hh(a));
    o->cls = (uint8_t)(0xD0 | (b1w_contact(MODE1) & 0x0F));
    en_anim_hold(o, a, o->timer >> 4);
    if (!frozen()) o->timer = k_anim_step(o->timer, a);
}

/* ---- shots ----------------------------------------------------------------------------------- */
static int spawn_rec(const Obj *o, int rec)           /* spawn_boss_projectile_at: from slot 1 by its facing */
{
    int dy = (int8_t)k_rec(rec, 5), dx = k_rec(rec, 6);
    int x = px(o->x) + (o->right ? dx : -dx), y = (k_y(o) + dy) & 0xFF;
    int s = en_spawn(o->stage, TYPE, x, y, o->right);
    if (s < 0) return -1;
    int yv = (int16_t)(k_rec(rec, 3) | k_rec(rec, 4) << 8);
    k_write(s, k_rec(rec, 1), k_rec(rec, 0) == 0xFF ? 0x49 : k_rec(rec, 0), k_rec(rec, 2), o->right, 0, -yv);
    return s;
}
static void orbiter(Obj *o)                           /* 05:$BDEB */
{
    int c = o->hp;
    if (c < FIRST_SLOT || c > LAST_SLOT || !is_mine(c) || R(O_AUX + c) != 0x49) { o->fate = 2; return; }   /* (MM1 keeps reading the slot) */
    int cx = R(O_XPAGE + c) << 8 | R(O_X + c), cy = R(O_Y + c);
    int ctl = (R(O_VXSUB + o->slot) - 1) & 0xFF;      /* anim_ctrl, kept in the x speed's sub byte (no own speed) */
    W(O_VXSUB + o->slot, ctl);
    o->vx = ctl;
    int i = (ctl >> 2) & 7;
    int ny = (cy + b1w_rd(5, 0xA4FAu + (unsigned)i)) & 0xFF;
    int nx = cx + b1w_rd(5, 0xA502u + (unsigned)i) + 256 * (int8_t)b1w_rd(5, 0xA50Au + (unsigned)i);
    o->x = (int32_t)nx << 8; o->y = (int32_t)ny << 8;
    o->cls = (uint8_t)(0xD0 | (b1w_contact(MODE2) & 0x0F));
    o->hitbox = (uint8_t)en_hitbox(12, 12);
    en_anim(o, 0x48, o->timer++, 1);
}
static void wily(Obj *o)                              /* 05:$BE26 fleeing Wily (anim by type $4A) */
{
    unsigned dir = 0x8770u + 2u * 0x4Au, lp = en1_rd(6, dir) | (unsigned)en1_rd(6, dir + 1) << 8;
    int h = en1_rd(6, lp), rate = h & 0x0F, last = h & 0xF0;
    o->cls = 0;
    if (!(o->timer & 0xF0)) {                         /* falling until he lands: kneel */
        o->timer = 0;
        int r = en1_motion(o, EN1_F_TILE | EN1_F_GRAVITY, 9, 9);
        if (r & EN1_GONE) o->fate = 0;
        if (r & EN1_LANDED) o->timer = 0x10;
    } else {
        int fr = o->timer;
        if ((fr & 0x0F) < rate) fr++;
        else fr = (fr & 0xF0) >= last ? (fr & 0xF0) : (fr & 0xF0) + 0x10;   /* (holds the last state) */
        o->timer = fr;
    }
    en_anim_hold(o, 0x4A, o->timer >> 4);
}
static void shot(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    if (!is_mine(8)) { o->fate = 2; return; }
    if (frozen()) return;
    if (o->aux == 0x4A) { wily(o); return; }
    if (o->aux == 0x48) { orbiter(o); return; }
    if (!k_proj(o, NULL)) return;
    if (o->aux == 0x49) { o->hidden = 1; o->cls = 0; }   /* the carrier (flags $20) */
}

/* ---- the controller --------------------------------------------------------------------------- */
static void drive(Obj *o)                             /* machine_drive */
{
    uint8_t *m = sr();
    int seq = m[R_SEQ] == 6 ? 6 : 5;
    int32_t v = (int32_t)(b1w_rd(7, 0xED38u + (unsigned)seq) << 16 | b1w_rd(7, 0xED36u + (unsigned)seq) << 8 | b1w_rd(7, 0xED34u + (unsigned)seq));
    if (v & 0x800000) v -= 0x1000000;
    o->x += v;
    for (int role = 0; role < 6; ++role) {
        int s = part_slot(role);
        if (s < 0) continue;
        int32_t x = (int32_t)(R(O_XPAGE + s) << 16 | R(O_X + s) << 8 | R(O_XSUB + s)) + v;
        W(O_XPAGE + s, x >> 16); W(O_X + s, x >> 8); W(O_XSUB + s, x);
        int y = b1w_rd(7, 0xED3Fu + (unsigned)role);
        if (role == 1 && o->phase >= P_FIGHT2) y = 0x73;   /* machine_phase2_handler: the pod */
        W(O_Y + s, y);
    }
    int lx = lead_x();
    if (seq == 5 && lx < 0x6C) m[R_SEQ] = 6;
    else if (seq == 6 && lx >= 0xEC) m[R_SEQ] = 5;
    m[R_SCROLL] = (uint8_t)(0xAC - lx);
}
static void phase1_attack(Obj *o)                     /* machine_phase1_handler */
{
    int adx = k_face(o), t = adx >= 8 ? adx - 8 : 0;
    o->aux = (o->aux - 1) & 0xFF;
    if (o->aux) return;
    o->aux = 0x20;
    int s = spawn_rec(o, 0x10);
    if (s < 0) return;
    int yv = (int16_t)(k_rec(0x10, 3) | k_rec(0x10, 4) << 8);
    en_set_speed(s, k_div16(t, 0, 0x33), -yv);            /* x speed = (|dx| - 8) * 256 / 51 */
}
static void phase2_attack(Obj *o)                     /* machine_phase2_handler */
{
    o->aux = (o->aux - 1) & 0xFF;
    if (o->aux) return;
    o->aux = 0x7E;
    k_face(o);
    int s = spawn_rec(o, 0x11);
    if (s < 0) return;
    int vx, vy, right;
    b1w_aim(R(O_XPAGE + s) << 8 | R(O_X + s), R(O_Y + s), 0x200, &vx, &vy, &right);
    W(O_FLAGS + s, (R(O_FLAGS + s) & ~0x40) | (right ? 0x40 : 0));
    en_set_speed(s, vx, vy);
    int c = en_spawn(o->stage, TYPE, R(O_XPAGE + s) << 8 | R(O_X + s), R(O_Y + s), right);
    if (c < 0) return;
    k_write(c, 0x02, 0x48, 0, right, 0, 0);
    W(O_HP + c, s);
}
static void draw_body(Obj *o, int a)
{
    o->hidden = 0;
    o->hitbox = (uint8_t)en_hitbox(2 * k_hw(a), 2 * k_hh(a));
    o->cls = (uint8_t)(0x10 | (b1w_contact(MODE1) & 0x0F));
    en_anim_hold(o, a, o->timer >> 4);
    o->timer = k_anim_step(o->timer, a);
}
static int treads_move(void)                           /* the treads' x += speed; 1 = the lead one reached $AB */
{
    int done = 0;
    for (int i = 0; i < 2; ++i) {
        int s = part_slot(i);
        if (s < 0) continue;
        int32_t x = (int32_t)(R(O_XPAGE + s) << 16 | R(O_X + s) << 8 | R(O_XSUB + s)) + (R(O_VX + s) << 8 | R(O_VXSUB + s));
        W(O_XPAGE + s, x >> 16); W(O_X + s, x >> 8); W(O_XSUB + s, x);
        if (i == 0 && R(O_X + s) >= 0xAB) done = 1;
    }
    return done;
}
static void controller(Obj *o)
{
    uint8_t *m = sr();
    if (o->slot != 8) { b1w_to_slot8(o->slot); return; }
    if (b1w_moved_now(o)) { o->hidden = 1; o->cls = 0; return; }
    if (o->phase != P_FIGHT1 && o->phase != P_FIGHT2) W(O_INBOX + o->slot, 0);   /* (b1w_hits reads it) */
    if (!o->phase) { o->phase = P_WAIT; o->timer = 0; memset(m, 0, 8); o->hidden = 1; }
    if (trace2()) fprintf(stderr, "[b1w-machine] %u ph %d t %d x %d y %d hp %d aux %02X seq %d scroll %02X chr %d str %d dmg %d pal %d\n", (unsigned)cyc_ring_frame,
                          o->phase, o->timer, px(o->x), k_y(o), o->hp, o->aux & 0xFF, m[R_SEQ], m[R_SCROLL], m[R_CHR], m[R_STR], m[R_DMG], m[R_PAL]);
    if (o->phase >= P_CHR) {
        b2w_layer(o->stage, 0, m[R_SCROLL] & 7);
        m[R_LAYER] = 1;
    }
    switch (o->phase) {
    case P_WAIT:                                      /* the room entered; MM1's seq_step 2 wait */
        o->hidden = 1; o->cls = 0;
        if (!b1w_room_locked(o) || !en_player_placed()) { o->timer = 0; return; }
        if (o->timer == 0) b1w_boss_music();
        if (++o->timer < ENTRY_WAIT) return;
        o->phase = P_CHR; o->timer = 0; m[R_ON] = 1; m[R_SCROLL] = 0;
        return;
    case P_CHR:                                       /* 56 + 16 chunks, one a frame */
        b1w_lock_input(1); o->hidden = 1; o->cls = 0;
        if (++m[R_CHR] >= 72) { o->phase = P_STR; m[R_PAL] = PAL_BLACK; }
        return;
    case P_STR:                                       /* 12 strings, one a frame */
        b1w_lock_input(1); o->hidden = 1; o->cls = 0;
        if (++m[R_STR] >= 12) {
            o->phase = P_TREAD;
            for (int i = 0; i < 2; ++i) {
                int s = spawn_part(o, i, 8, b1w_rd(7, 0xF260u + (unsigned)i));
                int yv, xv;
                en1_row_raw(0x94, &yv, &xv);
                if (s >= 0) { en_set_speed(s, xv, -yv); W(O_FLAGS + s, R(O_FLAGS + s) | 0x40); }
            }
            treads_move();                            /* (MM1 moves them once in their spawn frame) */
        }
        return;
    case P_TREAD: {                                   /* the treads drive in to x $AB+ */
        b1w_lock_input(1); o->hidden = 1; o->cls = 0;
        if (!treads_move()) return;
        for (int i = 0; i < 2; ++i) { int s = part_slot(i); if (s >= 0) { W(O_X + s, 0xAC); en_set_speed(s, 0, 0); } }
        for (int i = 0; i < 4; ++i) spawn_part(o, 2 + i, b1w_rd(7, 0xF286u + (unsigned)i), b1w_rd(7, 0xF28Au + (unsigned)i));
        o->phase = P_FLASH; o->aux = 0x7F; o->timer = 0;
    }   /* [B1c] MM1's flash starts in the pin frame: fall through */
    /* fall through */
    case P_FLASH:                                     /* 128 frames: a flash row every 32; Wily at $60 */
        b1w_lock_input(1);
        if (!(o->aux & 0x1F)) m[R_PAL] = (uint8_t)(PAL_F0 + (3 - (o->aux >> 5)));   /* (aux = MM1's seq_frames) */
        if (o->aux == 0x60) { o->x = base_x(o) << 8 | 0x8400; o->y = 0x87 << 8; o->right = 0; o->timer = 0; o->hp = -1; m[R_ON] = 2; }
        if (m[R_ON] == 2) draw_body(o, 0x7E); else { o->hidden = 1; o->cls = 0; }
        if (o->aux-- == 0) {
            int s = part_slot(1);
            if (s >= 0) W(O_Y + s, 0xF8);
            o->phase = P_FILL; o->timer = 0;
            b1w_start_bar(o);
        }
        return;
    case P_FILL:
        b1w_lock_input(1);
        draw_body(o, 0x7E);
        if (b1w_fill_bar(o)) { o->phase = P_FIGHT1; o->aux = 0x3F; m[R_SEQ] = 5; }
        return;
    case P_FIGHT1:
    case P_FIGHT2: {
        int ph2 = o->phase == P_FIGHT2, r = b1w_hits(o, ph2 ? MODE2 : MODE1, ph2 ? B1W_WM1_2 : B1W_WM1_1);
        {   /* QA: MM6_WM1_KILL=N kills each phase after N fight frames (stage RAM byte 8: the kit's, unused here) */
            static int kill = -1;
            if (kill < 0) { const char *e = getenv("MM6_WM1_KILL"); kill = e ? atoi(e) : 0; }
            if (kill > 0 && r != B1W_KILLED && ++m[8] >= kill) { m[8] = 0; o->hp = -1; r = B1W_KILLED; fprintf(stderr, "[b1w-machine] QA kill\n"); }
        }
        drive(o);
        if (ph2) phase2_attack(o); else phase1_attack(o);
        draw_body(o, ph2 ? 0x85 : 0x7E);
        if (r == B1W_KILLED) {
            o->phase = ph2 ? P_HOLD2 : P_HOLD1; o->timer = 0; o->cls = 0;
            fprintf(stderr, "[b1w-machine] phase %d beaten\n", ph2 + 1);
        }
        return;
    }
    case P_HOLD1:                                     /* 32 held, the burst, MM1's 12 orb ticks held */
    case P_HOLD2:
        b1w_lock_input(1); o->cls = 0; o->hidden = 0;
        en_anim_hold(o, o->phase == P_HOLD2 ? 0x85 : 0x7E, 0);          /* (MM1 holds the pose) */
        ++o->timer;
        if (o->timer > 32) b1w_orbs_at(o, px(o->x), k_y(o), o->timer - 33);   /* spawn_death_orbs: ticks 0-11 */
        if (o->timer < 32 + 12) return;
        if (o->phase == P_HOLD1) { o->phase = P_REFILL; o->timer = 0; o->hp = -1; return; }
        /* machine_defeated: the ring from slot $10, slots 1 / $10 / $12-$15 hidden, BG black */
        { int s = part_slot(0); if (s >= 0) b1w_orbs_at(o, R(O_XPAGE + s) << 8 | R(O_X + s), R(O_Y + s), -1); }
        for (int role = 0; role < 6; ++role) { int s = part_slot(role); if (s >= 0 && role != 1) W(O_Y + s, 0xF8); }
        m[R_PAL] = PAL_DEAD; o->hidden = 1; o->phase = P_DARK; o->timer = 0;
        W(0x0642, 0);
        return;
    case P_REFILL:                                    /* boss_hp_fill (world held) */
        b1w_lock_input(1);
        draw_body(o, 0x7E); o->cls = 0;
        if (b1w_fill_bar(o)) { o->phase = P_BREAK; o->timer = 0; }
        return;
    case P_BREAK: {                                   /* 7 damage strings + debris, objects move */
        b1w_lock_input(1);
        draw_body(o, 0x7E); o->cls = 0;
        int step = 7 - m[R_DMG];                         /* MM1's $59: 7 .. 1 */
        int s = en_spawn(o->stage, TYPE, px(o->x) + b1w_rd(7, 0xF383u + (unsigned)step), (k_y(o) - b1w_rd(7, 0xF38Au + (unsigned)step)) & 0xFF, 0);
        if (s >= 0) {
            int yv, xv;
            en1_row_raw(b1w_rd(7, 0xF391u + (unsigned)step), &yv, &xv);
            k_write(s, 0x50 & 0x1F, 0x84, 0, 1, xv, -yv);
        }
        if (++m[R_DMG] < 7) return;
        m[R_PAL] = PAL_PATCH;
        o->x += 4 << 8; o->y -= 0x10 << 8; o->timer = 0;
        int p = part_slot(1);
        if (p >= 0) { int32_t x = o->x + (0x1C << 8); W(O_XPAGE + p, x >> 16); W(O_X + p, x >> 8); W(O_XSUB + p, x); W(O_Y + p, 0x73); W(O_TIMER + p, 0); }
        o->aux = 0x80; o->phase = P_FIGHT2;
        return;
    }
    case P_DARK:                                      /* 128 held, then Wily drops from the pod */
        b1w_lock_input(1); o->hidden = 1; o->cls = 0;
        if (++o->timer < 128) return;
        {
            int p = part_slot(1), x = p >= 0 ? (R(O_XPAGE + p) << 8 | R(O_X + p)) : px(o->x), y = p >= 0 ? R(O_Y + p) : 0x73;
            if (p >= 0) { W(O_TYPE + p, 0); W(O_INDEX + p, 0xFF); W(O_HP + p, 0xFF); }
            int s = en_spawn(o->stage, TYPE, x, y, 0);
            if (s >= 0) { k_write(s, 0x11, 0x4A, 0, 0, 0, -0x200); }
        }
        o->phase = P_BEG; o->timer = 0; o->aux = 0;
        return;
    case P_BEG:                                       /* Wily begs; MM1's tally length, then the clear */
        b1w_lock_input(1); o->hidden = 1; o->cls = 0;
        {   /* (a 16-bit count: aux high, timer low; Obj fields are bytes) */
            int n = ((o->aux & 0xFF) << 8 | (o->timer & 0xFF)) + 1;
            o->aux = n >> 8; o->timer = n & 0xFF;
            if (n == 201) mm6_music_mm1_scene(0x00);       /* MM1: the tally's jingle $00 as he kneels */
            if (n == BEG_TOTAL - 32 - 12 - 128 - 1 - CLEAR_TO_ENDING - WILY_CLEAR_HOLD) { mm6_wily1_boss_down(o->stage); o->phase = P_DONE; }
        }
        return;
    default:
        b1w_lock_input(1); o->hidden = 1; o->cls = 0;
        return;
    }
}
static void ai(Obj *o)
{
    if (b1w_orb_run(o)) return;
    if (o->phase & K_PROJ) shot(o);
    else if (o->phase & PART) part(o);
    else controller(o);
}

/* ---- BG: palettes, CHR, the picture (frame end) ------------------------------------------------- */
static void palettes(int k)
{
    uint8_t *m = sr();
    uint8_t r1[3], r2[3];
    switch (m[R_PAL]) {
    case PAL_STAGE: return;
    case PAL_BLACK: memset(r1, 0x0F, 3); memset(r2, 0x0F, 3); break;
    case PAL_DEAD: memset(r1, 0x0F, 3); memset(r2, 0x0F, 3); r1[0] = 0x00; r2[0] = 0x00; break;
    case PAL_PATCH:
        for (int i = 0; i < 3; ++i) { r1[i] = b1w_rd(7, 0xF398u + (unsigned)i); r2[i] = b1w_rd(7, 0xF262u + 5u + (unsigned)i); }   /* (row 2: the last flash row's) */
        break;
    default: {                                        /* $F262 + seq_frames / 4 ($60 $40 $20 $00 -> $18 $10 $08 $00) */
        unsigned base = 0xF262u + (unsigned)(3 - (m[R_PAL] - PAL_F0)) * 8u;
        for (int i = 0; i < 3; ++i) { r1[i] = b1w_rd(7, base + 1u + (unsigned)i); r2[i] = b1w_rd(7, base + 5u + (unsigned)i); }
    }
    }
    b1w_bg_row(k, 1, r1); b1w_bg_row(k, 2, r2);
}
static void put_strings(unsigned bank, unsigned addr, int n, int sh)
{
    for (int i = 0; i < n; ++i) {
        unsigned len = b1w_rd(bank, addr), a = b1w_rd(bank, addr + 1) << 8 | b1w_rd(bank, addr + 2);
        for (unsigned j = 0; j < len; ++j) {
            unsigned t = (a + j) & 0x3FF;
            if (t < 0x3C0) b2w_canvas_put((int)(t & 31) - sh, (int)(t >> 5), b1w_rd(bank, addr + 3 + j));
        }
        addr += len + 3;
    }
}
void b1w_machine_frame(int k)
{
    uint8_t *m = sr();
    if (k != MM6X_WILY1_FIRST + 3 || !m[R_ON]) return;
    int ctl = ctrl_state();
    if (!ctl) return;
    b1w_chr_upload(3, 0xB8, 0x19, 56, m[R_CHR]);
    b1w_chr_upload(2, 0xBB, 0x12, 16, m[R_CHR] - 56);
    palettes(k);
    if (m[R_LAYER]) {
        size_t len = 0;
        const uint8_t *ci = cyc_ppu_ciram(&len);
        if (ci && len >= 0x800) {
            int s = (int8_t)m[R_SCROLL], sh = s >> 3;
            size_t nt = (size_t)(R(0xFA) & 1) * 0x400u;
            for (int r = 0; r < 30; ++r)
                for (int c = 0; c < 32; ++c) b2w_canvas_put(c, r, ci[nt + (size_t)(r * 32 + ((c + sh) & 31))]);
            for (int i = 0; i < 64; ++i) {
                uint8_t v = ci[nt + 0x3C0 + (size_t)i];
                for (int q = 0; q < 4; ++q) {
                    int r16 = (i / 8) * 2 + (q >> 1), c16 = ((i % 8) * 2 + (q & 1) - (sh >> 1)) & 15;
                    if (r16 < 15) b2w_canvas_pal(c16, r16, v >> (2 * q) & 3);
                }
            }
            put_strings(5, 0x8EA1u, m[R_STR] > 12 ? 12 : m[R_STR], sh);
            put_strings(7, 0xF348u, m[R_DMG] > 7 ? 7 : m[R_DMG], sh);
            b2w_canvas_upload(0);
        }
        m[R_LAYER] = 0;
    }
    mm6x4_layer_frame(k);
}

int b1w_machine_anims(int type, uint8_t *ids, int cap)
{
    static const uint8_t k_ids[] = {0x74, 0x75, 0x7F, 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x5F};
    if (type != TYPE) return 0;
    int n = 0;
    for (unsigned i = 0; i < sizeof k_ids && n < cap; ++i) ids[n++] = k_ids[i];
    return n;
}
AiFn b1w_machine_ai(uint8_t type)
{
    return type == TYPE && mm6x_is_wily1(mm6_crossover_current()) ? ai : NULL;
}
