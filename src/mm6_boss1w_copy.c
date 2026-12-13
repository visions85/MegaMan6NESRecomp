/* [B1b] Mega Man 1's Copy Robot (Wily 2, MM1 stage 7, boss mode 7, screen 41): MM1_WILY_BOSSES.md 2.2.
 * MM1 code (mm1-plasticsmoke): copy_handler 7:$EA79 / states 7:$EC3B (fixed_game_modes.asm), Elec Man's guard walk
 * it falls into (boss_set_anim_fresh 7:$E434 code), boss_halt_fire / boss_fire_pose / boss_pattern_step /
 * boss_leap_common / boss_air_counter, copy_weapon_ready / copy_fire_mimic (table 7:$EC2B), copy_robot_intro 7:$EF57
 * (fixed_entity_util.asm) with bg_palette_cycle 7:$F3BD (colours 7:$F3F2), boss_rm_spawn (anim 7:$ED91[7], x $ED9A[7],
 * y $EDA3[7]). Every table is read from the player's MM1 ROM at run time (b1w_rd / en1_rd).
 *
 * The copy is Elec Man's engine (mm6_boss1_elec.c, the helpers of mm6_boss1_shots.h) with the player's MM1 anims
 * (0 stand, 6 walk at 1.60 (2.00 on the first frame), 9 jump, 1 / $6E stand-shoot, $6F jump-shoot, $12 flinch):
 *   5 walk to 7:$E550[$43 & 3] (176 128 48 128): within 3 px -> 6; a wall or the player's new B -> 9
 *   6 ready? halt + stand pose -> 7 : -> 8          7 fire: success $3F = 8, failure 0 -> 8
 *   8 cooldown: $3F = 0 -> next position, 5         9 leap 4.00 up, x 1.E0 toward the player (rng & 3 = 0: away)
 *   10 landed -> 5, the player's new B -> 11        11 ready? fire pose (jump-shoot, halt on landing) -> 12 : -> 13
 *   12 fire as 7 (halt pose on landing)             13 landed: halt pose, $3F countdown -> 5
 *   hit (iframes >= $1F of 63): boss_anim_hop $12 (turn away, hop 1.40 up at 1.20, seq 5).
 * The mimic (the user's decision, MM1_WILY_BOSSES.md 2.2.7 item 3: it copies EVERY weapon): MM1's gate stays
 * (copy_weapon_ready: Cutter / Bomb one at a time; copy_fire_mimic: the player's energy for the selected weapon,
 * never spent; for the buster his hp). What it fires, by the player's selection (HANDOFF "Done (B1b)" lists all):
 *   - the buster (MM6's $0699 = 0): MM1's buster mimic, record $0D (anim $1A) at x 4.00;
 *   - a crossover weapon with a C port: that weapon itself, run with the copy as its hostile owner
 *     (mm6_weapons_foe_fire: its own fire() / shot() / art, aimed from the copy, hurting Mega Man by the copy's
 *     proxy object with MM1's in-fight contact 4); MM1's own six go this way too (their crossover ports);
 *   - Time Stopper / Flash Stopper: Mega Man frozen for 64 frames (input locked);
 *   - Top Spin / Charge Kick: the copy dashes at Mega Man (3.00 for its cooldown of 20 frames);
 *   - Centaur Flash (MM6's own): the screen flash, and a hit on Mega Man (4);
 *   - no sensible copy (Super Arm, Magnet Beam, Rush, items, Wire, Balloon, Super Arrow, MM6's other own weapons):
 *     never ready, as MM1's Super Arm (walk and jump only).
 *
 * Objects (kind $87; S1's placed boss object is the copy):
 *   - the copy: hidden until boss_rm_spawn in the intro; slot 8 from the room lock (the bar). phase = B1 layout
 *     (mm6_boss1_shots.h: seq 1 = the intro, 5-13 the fight), timer = frames of the anim, vx / vy as Elec Man's.
 *   - children (O_INDEX $FF): phase $80 | flags = the buster pellet (b1_proj); $C1 silhouette (anim $79),
 *     $C2 riser (anim $77), $C3 the proxy (hidden; contact-only class $D4 for 2 frames when a foe shot touches Mega
 *     Man: mm6_weapons.c foe_hurt, or the Centaur copy).
 * State: en_stage_ram() bytes 0-11 (the intro step, its counter, MM1's $3F, the freeze, child slots, the palette
 * counter; 11 = the QA trace's last weapon); the weapon framework's record "mm6.wpnfoe". */
#include "mm6_boss1_shots.h"
#include "mm6_boss1w.h"
#include "mm6_enemies1x.h"
#include "mm6_weapons.h"
#include "mm6_wpnfoe6.h"
#include "mm6_wpnfoe1.h"
#include "cyc_ring.h"
#include <stdio.h>

enum { COPY = MM6_EN1X_COPY, MODE = 7, NES_B = 0x40 };
enum { A_STAND = 0x00, A_SHOOT = 0x01, A_WALK = 0x06, A_JUMP = 0x09, A_FLINCH = 0x12, A_BUSTER = 0x1A, A_FIRE = 0x49,
       A_SHOOT2 = 0x6E, A_JSHOOT2 = 0x6F, A_RISER = 0x77, A_SIL = 0x79 };
static const uint8_t k_anims[8] = {A_STAND, A_WALK, A_JUMP, A_SHOOT, A_SHOOT2, A_JSHOOT2, A_FLINCH, A_FIRE};
enum { PH_SIL = 0xC1, PH_RISE = 0xC2, PH_PROXY = 0xC3 };
enum { R_STEP = 0, R_CNT = 1, R_3F = 3, R_FREEZE = 4, R_PROXY = 5, R_PAL = 6, R_SIL = 7, R_RISE = 9 };   /* 7-8, 9-10 */
enum { I_ENTER, I_WALK, I_HOLD1, I_DESC, I_HOLD2, I_PAL1, I_PAL2, I_FILL, I_RISE, I_HOLD3 };
enum { SEQ_INTRO = 1 };
enum { M_NONE, M_BUSTER, M_GEN, M_FREEZE, M_DASH, M_FLASH, M_MM6, M_MM1 };

#define TRACE(...) do { if (b1w_tracing() || en_trace()) fprintf(stderr, __VA_ARGS__); } while (0)
static uint8_t *sr(void) { return en_stage_ram(); }
static int room_x0(const Obj *o) { int p = b1w_boss_page(o->stage); return p < 0 ? 0 : p << 8; }
static int new_b(void) { return (R(0x42) & NES_B) != 0; }
static int child_ok(int s, int ph) { return s >= FIRST_SLOT && s <= LAST_SLOT && R(O_TYPE + s) && en_slot_kind(s) == COPY && R(O_PHASE + s) == ph; }

/* ---- the mimic ------------------------------------------------------------------- */
static int weapon(int *kp)
{
    int k = mm6_weapons_selected();
    *kp = k;
    if (!k) { int v = R(0x0699); return v == 0 ? M_BUSTER : v == 8 ? M_FLASH : v <= 9 ? M_MM6 : M_NONE; }
    switch (k) {
    case 6: case 23: return M_FREEZE;                             /* Time Stopper, Flash Stopper */
    case 13: case 38: return M_DASH;                              /* Top Spin, Charge Kick */
    case 17: case 18: case 19: case 20: case 21: case 22:         /* Rush, MM2 items */
    case 31: case 32: case 44: case 49:                           /* Wire, Balloon, Super Arm (no blocks here), Magnet Beam */
        return M_NONE;
    case 43: case 45: case 46: case 47: case 48:                  /* MM1's own: its mimics (mm6_wpnfoe1.c) */
        return M_MM1;
    }
    return mm6_weapons_foe_can(k) ? M_GEN : M_NONE;
}
static int mm1_single(int k) { return k == 43 || k == 46; }      /* MM1 weapons 1 / 3 (Cutter, Bomb) */
/* copy_weapon_ready: 1 = carry set */
static int ready(void)
{
    int k, m = weapon(&k);
    if (m == M_NONE) return 0;
    return !mm1_single(k) || !mm6_wpnfoe1_live(k == 43 ? 1 : 3);
}
static int dir_pad(const Obj *o) { return b1_player_x() >= b1_px(o->x) ? 0x01 : 0x02; }
static void sync_ram(const Obj *o)                                /* the copy's place / facing for the weapon code */
{
    int s = o->slot, x = px(o->x);
    W(O_XPAGE + s, x >> 8); W(O_X + s, x); W(O_Y + s, px(o->y));
    W(O_FLAGS + s, (R(O_FLAGS + s) & ~0x40) | (o->right ? 0x40 : 0));
}
static void proxy_hit(void)                                       /* the Centaur copy: Mega Man touched once */
{
    int s = sr()[R_PROXY];
    if (!child_ok(s, PH_PROXY)) return;
    W(O_XPAGE + s, R(O_XPAGE)); W(O_X + s, R(O_X)); W(O_YPAGE + s, R(O_YPAGE)); W(O_Y + s, R(O_Y));
    W(O_CLASS + s, 0xD0 | (b1w_contact(MODE) & 0x0F)); W(O_HITBOX + s, 0x05); W(O_TIMER + s, 2);
}
/* copy_fire_mimic: 1 = fired (carry clear) */
static int mimic(Obj *o, B1 *b, int *cool)
{
    int k, m = weapon(&k);
    if (m == M_NONE || mm6_weapons_foe_energy(k) < 0) return 0;  /* player_hp,X = 0: can't */
    switch (m) {
    case M_BUSTER: {
        int s = b1_spawn(o, 0x0D, px(o->x), px(o->y) & 0xFF, o->right);
        if (s < 0) return 0;
        W(O_VX + s, 0x04); W(O_VXSUB + s, 0x00);
        return 1;
    }
    case M_GEN:
        sync_ram(o);
        return mm6_weapons_foe_fire(k, NES_B, NES_B | dir_pad(o)) != 0;
    case M_FREEZE:
        sr()[R_FREEZE] = 64;
        return 1;
    case M_DASH:
        b1_face(o); b->dir = o->right; b->spd = 0x300; *cool = 20;
        return 1;
    case M_MM6:                                                   /* MM6's own weapons: mm6_wpnfoe6.c */
        return mm6_wpnfoe6_fire(o, R(0x0699), b1w_contact(MODE));
    case M_MM1:                                                   /* MM1's $5F: 43 Cutter 1, 45-48 Ice..Thunder 2-5 */
        return mm6_wpnfoe1_fire(o, k == 43 ? 1 : k - 43);
    case M_FLASH:
        b1w_flash_start(); proxy_hit();
        return 1;
    }
    return 0;
}

/* ---- the fight (MM1 states 5-13) ---------------------------------------------------- */
static void stand_pose(Obj *o, B1 *b)                            /* copy_stand_pose */
{
    int k; weapon(&k);
    b->anim = mm1_single(k) ? A_SHOOT2 : A_SHOOT; b->ctl = 0;
    (void)o;
}
static void halt_pose(Obj *o, B1 *b) { b->spd = 0; stand_pose(o, b); }   /* copy_halt_pose */
/* boss_fire_pose (A = $0441): anim $49 + anim_ctrl $1F, seq + 1, walk tick: the landed flag */
static int fire_pose(Obj *o, B1 *b)
{
    o->timer = 0; b->anim = A_FIRE; b->ctl = 1;
    b->seq++;
    return b1_walk_tick(o, b) & EN1_LANDED;
}
/* copy_fire: the mimic, $3F = 8 (0 on failure), seq + 1, walk tick: the landed flag */
static int copy_fire(Obj *o, B1 *b)
{
    int cool = 8;
    int ok = mimic(o, b, &cool);
    if (b1w_tracing()) { int k, m = weapon(&k); fprintf(stderr, "[copy] frame %u fire: weapon %d ($0699 %d) mimic %d -> %s\n", (unsigned)cyc_ring_frame, k, R(0x0699), m, ok ? "fired" : "failed"); }
    b->seq++;
    sr()[R_3F] = ok ? (uint8_t)cool : 0;
    return b1_walk_tick(o, b) & EN1_LANDED;
}
static void fight(Obj *o, B1 *b, int it)                          /* it = $56 before this frame's hit test */
{
    if (it >= 0x1F) {                                             /* copy_hit_react ($06A1 never set here) */
        if (b->anim != A_FLINCH) {                                /* boss_anim_hop $12 */
            b->anim = A_FLINCH;
            b1_update_facing(o, b);                               /* boss_turn_hop */
            b->dir = !b->dir;
            o->vy = -0x140; b->spd = 0x120;
            o->timer = 0; b->ctl = 0;
            b->seq = 5;
        }
        b1_walk_tick(o, b);
        return;
    }
    switch (b->seq) {
    case 5: {                                                     /* copy_walk: boss_set_anim_fresh 6 */
        if (b->anim != A_WALK) { b->anim = A_WALK; o->timer = 0; b->ctl = 0; b->spd = 0x200; }
        int target = en1_rd(7, 0xE550u + (unsigned)b->pat);
        if (b1_face_x(o, b1_px(o->x), target) < 3) b->seq++;
        b1_face_x(o, b1_px(o->x), target);                       /* boss_update_facing (toward the position) */
        b->dir = o->right;
        if ((b1_walk(o, b) & EN1_WALL) || new_b()) b->seq = 9;
        b->spd = 0x160;                                           /* x speed 1.60 */
        break;
    }
    case 6:                                                       /* copy_stop_shoot */
        if (!ready()) { b->seq = 8; break; }
        b->spd = 0;                                               /* boss_halt_fire */
        fire_pose(o, b);
        stand_pose(o, b);
        break;
    case 7:
        copy_fire(o, b);
        break;
    case 8:                                                       /* copy_cooldown */
        b1_walk_tick(o, b);
        if (sr()[R_3F]) { sr()[R_3F]--; break; }
        b->pat = (b->pat + 1) & 3;                                /* boss_pattern_step */
        b->seq = 5;
        break;
    case 9:                                                       /* copy_jump: boss_leap_common anim 9 */
        b->anim = A_JUMP; o->timer = 0; b->ctl = 0;
        o->vy = -0x400; b->spd = 0x1E0;
        b1_update_facing(o, b);
        b1w_qa_rng();                                             /* (QA: MM6_B1W_RNG_AT) */
        if (!(en1_rng() & 3)) b->dir = !b->dir;
        b->seq++;
        break;
    case 10:                                                      /* boss_air_counter */
        if (b1_walk_tick(o, b) & EN1_LANDED) { b->seq = 5; break; }
        if (new_b()) b->seq++;
        break;
    case 11: {                                                    /* copy_air_shot */
        if (!ready()) { b->seq = 13; break; }
        if (fire_pose(o, b)) { halt_pose(o, b); break; }
        int k; weapon(&k);
        b->anim = mm1_single(k) ? A_JSHOOT2 : A_JUMP; b->ctl = 0;
        break;
    }
    case 12:                                                      /* copy_air_fire */
        if (copy_fire(o, b)) halt_pose(o, b);
        break;
    case 13:                                                      /* copy_air_land */
        if (!(b1_walk_tick(o, b) & EN1_LANDED)) break;
        halt_pose(o, b);
        if (sr()[R_3F] && --sr()[R_3F]) break;
        b->seq = 5;
        break;
    default:
        b->seq = 5;
        break;
    }
}

/* ---- children ------------------------------------------------------------------------ */
static int spawn_child(Obj *o, int ph, int x, int y, int anim)
{
    int s = en_spawn(o->stage, COPY, x, y, 0);
    if (s < 0) return -1;
    W(O_PHASE + s, ph); W(O_TIMER + s, 0); W(O_AUX + s, anim); W(O_CLASS + s, 0);
    en_set_speed(s, 0, 0);
    return s;
}
static void proxy_keep(Obj *o)                                    /* the proxy exists, the framework knows it */
{
    uint8_t *m = sr();
    if (!child_ok(m[R_PROXY], PH_PROXY)) {
        int s = spawn_child(o, PH_PROXY, px(o->x), px(o->y) & 0xFF, 0);
        m[R_PROXY] = (uint8_t)(s < 0 ? 0 : s);
        if (s >= 0) W(O_FLAGS + s, R(O_FLAGS + s) | 1);
    }
    mm6_weapons_foe_set(o->slot, m[R_PROXY], b1w_contact(MODE));
}
static void pellet_react(Obj *o, int reason) { (void)reason; o->fate = 2; }   /* (record $0D: gone at any reason) */
static void child(Obj *o)
{
    if (b1w_dying(o)) return;
    if (mm6_wpnfoe1_shot(o)) return;                              /* MM1's mimics */
    if ((o->phase & 0xF8) == MM6_WPNFOE6_PH) {                    /* MM6's own weapons' shots */
        if (b1w_death_running(o->stage)) { o->fate = 2; return; }
        mm6_wpnfoe6_shot(o);
        return;
    }
    W(O_INBOX + o->slot, 0);
    if (o->phase == PH_PROXY) {
        o->hidden = 1;
        if (o->timer == 2) TRACE("[copy] frame %u proxy armed at %d,%d (Mega Man iframes $%02X)\n", (unsigned)cyc_ring_frame, px(o->x), px(o->y), R(0xA2));
        if (o->timer > 0) { if (--o->timer == 0) o->cls = 0; }
        else o->cls = 0;
        if (o->cls) o->hitbox = 0x05;
        return;
    }
    if (o->phase == PH_SIL || o->phase == PH_RISE) {
        o->cls = 0; o->hidden = 0;
        en_anim(o, o->aux, o->timer, 1);
        if (o->timer < 255) o->timer++;
        return;
    }
    if ((o->phase & 0xC0) == P1_MARK) {                           /* the buster pellet */
        if (b1_proj(o, pellet_react)) { if (o->cls) o->cls = (uint8_t)(0xD0 | (b1w_contact(MODE) & 0x0F)); }
        return;
    }
    o->fate = 2;
}

/* ---- the intro (copy_robot_intro, blocking in MM1: the player frozen throughout) ------------------ */
static int cnt(void) { return sr()[R_CNT] | sr()[R_CNT + 1] << 8; }
static void set_cnt(int n) { sr()[R_CNT] = (uint8_t)n; sr()[R_CNT + 1] = (uint8_t)(n >> 8); }
static int tick(void) { int n = cnt(); if (n > 0) set_cnt(--n); return n <= 0; }
static void pal_cycle(Obj *o)                                     /* bg_palette_cycle: every 8 frames BG row 3 */
{
    if (R(0xF3) & 7) return;
    uint8_t *m = sr();
    int c = m[R_PAL] - 1;
    if (c < 0 || c >= 3) c = 2;
    m[R_PAL] = (uint8_t)c;
    unsigned y = (unsigned)c + 5u;                                /* (not stage 3: rows 5-7) */
    uint8_t col[3] = {b1w_rd(7, 0xF3F2u + y), b1w_rd(7, 0xF3F3u + y), b1w_rd(7, 0xF3F4u + y)};
    b1w_bg_row(o->stage, 3, col);
}
static void move_pair(int base, int dy)
{
    for (int i = 0; i < 2; ++i) { int s = sr()[base + i]; if (child_ok(s, PH_SIL)) W(O_Y + s, R(O_Y + s) + dy); }
}
static void kill_pair(int base, int ph)
{
    for (int i = 0; i < 2; ++i) { int s = sr()[base + i]; if (child_ok(s, ph)) b1_kill(s); sr()[base + i] = 0; }
}
static void spawn_pair(Obj *o, int base, int ph, int y, int anim)
{
    for (int i = 0; i < 2; ++i) {
        int s = spawn_child(o, ph, room_x0(o) + b1w_rd(7, 0xEF82u + (unsigned)i), y, anim);
        sr()[base + i] = (uint8_t)(s < 0 ? 0 : s);
    }
}
static int sil_y(void) { int s = sr()[R_SIL]; return child_ok(s, PH_SIL) ? R(O_Y + s) : -1; }
/* 1 = the fight starts next frame (seq 5 set) */
static int intro(Obj *o, B1 *b)
{
    uint8_t *m = sr();
    o->cls = 0;
    switch (m[R_STEP]) {
    case I_ENTER:
        o->hidden = 1;
        if (!b1w_room_locked(o)) return 0;
        o->slot = b1w_to_slot8(o->slot);
        b1w_boss_music();
        b1w_lock_input(1);
        o->hp = -1; W(O_HP + 8, 0xFF);
        m[R_STEP] = I_WALK;
        TRACE("[copy] frame %u room locked: intro\n", (unsigned)cyc_ring_frame);
        return 0;
    case I_WALK: {                                                /* copy_walk_player: x + 1 to $50, facing right */
        o->hidden = 1;
        b1w_lock_input(1);
        W(O_FLAGS, R(O_FLAGS) | 0x40);
        int x = R(O_XPAGE) << 8 | R(O_X), sx = x - room_x0(o);
        if (sx < 0x50) { ++x; W(O_XPAGE, x >> 8); W(O_X, x); ++sx; }
        if (sx >= 0x50) { m[R_STEP] = I_HOLD1; set_cnt(0x80); }
        return 0;
    }
    case I_HOLD1:
        o->hidden = 1; b1w_lock_input(1);
        if (!tick()) return 0;
        spawn_pair(o, R_SIL, PH_SIL, 8, A_SIL);
        m[R_STEP] = I_DESC;
        return 0;
    case I_DESC:
        o->hidden = 1; b1w_lock_input(1);
        move_pair(R_SIL, 1);
        if (sil_y() >= 0 && sil_y() != 0x98) return 0;
        m[R_STEP] = I_HOLD2; set_cnt(0x30);
        return 0;
    case I_HOLD2:
        o->hidden = 1; b1w_lock_input(1);
        if (!tick()) return 0;
        spawn_pair(o, R_RISE, PH_RISE, 0xB0, A_RISER);
        m[R_PAL] = 0;
        m[R_STEP] = I_PAL1; set_cnt(0x80);
        return 0;
    case I_PAL1:
        o->hidden = 1; b1w_lock_input(1);
        pal_cycle(o);
        if (!tick()) return 0;
        /* boss_rm_spawn: anim 7:$ED91[7], x $ED9A[7], y $EDA3[7], flags $17 */
        {   /* (MM1 keeps slot 1's leftover subpixels; QA: MM6_COPY_SUB=xxyy gives them for a comparison) */
            const char *e = getenv("MM6_COPY_SUB");
            unsigned sub = e ? (unsigned)strtoul(e, NULL, 16) : 0;
            o->x = (int32_t)(room_x0(o) + b1w_rd(7, 0xED9Au + MODE)) << 8 | (sub >> 8 & 0xFF);
            o->y = (int32_t)b1w_rd(7, 0xEDA3u + MODE) << 8 | (sub & 0xFF);
        }
        o->vy = 0; o->timer = 0; o->aux = 0; o->right = 0;
        b->anim = b1w_rd(7, 0xED91u + MODE); b->ctl = 0; b->dir = 0; b->pat = 0; b->spd = 0;
        o->hidden = 0;
        m[R_3F] = 0x5E;                                           /* (boss_rm_spawn: $3F = $5E, the intro timer; the
                                                                     * first not-ready cooldown runs it out) */
        m[R_STEP] = I_PAL2; set_cnt(0x80);
        TRACE("[copy] frame %u boss_rm_spawn\n", (unsigned)cyc_ring_frame);
        return 0;
    case I_PAL2:
        b1w_lock_input(1);
        pal_cycle(o);
        if (!tick()) return 0;
        kill_pair(R_RISE, PH_RISE);
        b1w_start_bar(o);
        m[R_STEP] = I_FILL;
        return 0;
    case I_FILL:
        b1w_lock_input(1);
        if (!b1w_fill_bar(o)) return 0;
        m[R_STEP] = I_RISE;
        return 0;
    case I_RISE:
        b1w_lock_input(1);
        move_pair(R_SIL, -1);
        if (sil_y() >= 0 && sil_y() != 0x08) return 0;
        kill_pair(R_SIL, PH_SIL);
        m[R_STEP] = I_HOLD3; set_cnt(0x10);
        for (unsigned i = 0; i < 3; ++i) W(0x037D + i, b1w_rd(7, 0xF069u + i));   /* copy_palette_loop: SP3 colours 1-3 */
        W(0x46, 1);
        return 0;
    case I_HOLD3:
        if (!tick()) { b1w_lock_input(1); return 0; }
        b1w_lock_input(0);
        b->seq = 5; m[R_FREEZE] = 0;
        TRACE("[copy] frame %u fight\n", (unsigned)cyc_ring_frame);
        return 1;
    }
    return 0;
}

/* ---- the copy ------------------------------------------------------------------------------- */
static void body(Obj *o)
{
    if (b1w_dying(o)) return;
    if (b1w_moved_now(o)) return;
    B1 b;
    b1_load(o, &b, k_anims);
    uint8_t *m = sr();
    if (!b.seq) {                                                 /* first tick: the intro waits for the room */
        b.seq = SEQ_INTRO; b.anim = A_STAND; b.ctl = 0; b.dir = 0; b.pat = 0; b.spd = 0;
        o->timer = 0; o->aux = 0; o->vy = 0;
        for (int i = 0; i < 12; ++i) m[i] = 0;
    }
    if (b.seq == SEQ_INTRO) {
        W(O_INBOX + o->slot, 0);
        intro(o, &b);                                             /* (seq 5 from the next frame, as MM1's RTS) */
        if (!o->hidden) b1_show(o, &b);
        o->cls = 0;
        b1_save(o, &b, k_anims, (int)sizeof k_anims);
        return;
    }
    proxy_keep(o);
    int it0 = R(0x0640);                                          /* (MM1 tests hits after the AI: a hit reacts next frame) */
    int h = b1w_hits(o, MODE, B1W_COPY);
    if (h == B1W_KILLED) {
        mm6_weapons_foe_set(0, 0, 0);
        int p = m[R_PROXY];
        if (child_ok(p, PH_PROXY)) b1_kill(p);
        m[R_PROXY] = 0; m[R_FREEZE] = 0;
        b1w_boss_death(o, 0);
        TRACE("[copy] frame %u beaten\n", (unsigned)cyc_ring_frame);
        return;
    }
    if (m[R_FREEZE]) { m[R_FREEZE]--; b1w_lock_input(1); }        /* the Time Stopper copy */
    int seq0 = b.seq;
    fight(o, &b, it0);
    int k, wm = weapon(&k);
    if (b1w_tracing() && m[11] != (uint8_t)(k ? k : 0x80 | R(0x0699))) {
        m[11] = (uint8_t)(k ? k : 0x80 | R(0x0699));
        fprintf(stderr, "[copy] frame %u selected: weapon %d ($0699 %d) mimic %d\n", (unsigned)cyc_ring_frame, k, R(0x0699), wm);
    }
    if (wm == M_GEN && !(seq0 == 7 || seq0 == 12)) {              /* the weapon's own per-frame logic, B not pressed */
        sync_ram(o);
        mm6_weapons_foe_fire(k, 0, dir_pad(o));
    }
    o->cls = (uint8_t)(0x10 | (b1w_contact(MODE) & 0x0F));
    o->hidden = 0;
    if (getenv("MM6_COPY_LOG"))                                   /* QA: MM1's $3E $0481 $0601 $0401 $43 $3F $0480 $0600 $56 */
        fprintf(stderr, "[copylog] %u %02X %02X %02X %02X %02X %02X %02X %02X %02X\n", (unsigned)cyc_ring_frame, b.seq,
                b1_px(o->x), px(o->y) & 0xFF, b.anim, b.pat | (b.dir ? 0x40 : 0), m[R_3F], b1_player_x(), b1_player_y(), R(0x0640));
    b1_show(o, &b);
    b1_save(o, &b, k_anims, (int)sizeof k_anims);
    mm6_wpnfoe1_frame(o);                                         /* MM1 runs the mimics after the copy */
}

static void ai(Obj *o)
{
    if (o->slot != 8 && R(O_INDEX + o->slot) == 0xFF) { child(o); return; }
    body(o);
}
AiFn b1w_copy_ai(uint8_t type) { return type == COPY ? ai : NULL; }
int b1w_copy_anims(int type, uint8_t *ids, int cap)
{
    static const uint8_t k_more[] = {A_WALK, A_JUMP, A_SHOOT, A_SHOOT2, A_JSHOOT2, A_FLINCH, A_BUSTER, A_SIL, A_RISER};
    if (type != COPY) return 0;
    int n = 0;
    for (unsigned i = 0; i < sizeof k_more && n < cap; ++i) ids[n++] = k_more[i];
    n += mm6_wpnfoe1_anims(ids + n, cap - n);
    return n;
}
