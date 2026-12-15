/* MM3 enemies of Magnet Man's stage (mm6_enemies_ai.h), and the types it owns
 * that other stages share: New Shotman ($02, Shadow), Peterchy ($36, Spark,
 * Shadow) and Proto Man ($3E, Hard, Shadow).
 *
 * MM3 numbers come from bank1C_1D_entity_ai.asm (speeds whole.sub, timers in
 * frames). MM3 hitbox bytes are mapped by hb3(): bit7 contact, bit6 shootable,
 * bit5 deflects, low 5 bits the shape (MM3's weapon range table, read from the
 * ROM). Children are spawned as their parent's type with phase >= $80. */
#include "mm6_enemies_ai.h"
#include "mm6_enemies3x.h"
#include "mm6_music.h"
#include "mm6_weapons.h"
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>

#define MAGNET_STAGE 9
#define MM3_FIX(a) (0x3C000u + ((unsigned)(a) - 0xC000u))   /* fixed bank $C000 -> en_mm3() offset */

/* ---- shared helpers ------------------------------------------------------ */
/* MM3 hitbox shape -> MM6 hitbox id (2 x MM3's weapon ranges $FC23 / $FC03) */
static uint8_t hb_shape(int shape)
{
    const uint8_t *r = en_mm3();
    int w = r ? r[MM3_FIX(0xFC23) + (shape & 0x1F)] : 8, h = r ? r[MM3_FIX(0xFC03) + (shape & 0x1F)] : 8;
    return (uint8_t)en_hitbox(2 * w, 2 * h);
}
/* MM3 hitbox byte -> class / hitbox; 1 = shots can hurt it (call en_take_hits) */
static int hb3(Obj *o, int b, int dmg)
{
    int c = b & 0x80, s = b & 0x40, d = b & 0x20;
    o->hitbox = hb_shape(b);
    if (d) o->cls = (uint8_t)(0x60 | (c ? dmg : 0));          /* every shot bounces */
    else if (s) o->cls = (uint8_t)(c ? 0x10 | dmg : 0xA0);    /* A: shootable, harmless */
    else o->cls = (uint8_t)(c ? 0xD0 | dmg : 0);              /* D: hurts, shots pass */
    return s && !d;
}
static int dir_of(const Obj *o) { return o->right ? 1 : -1; }
static int dist_x(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int player_below(const Obj *o) { int x, y; en_player_pos(&x, &y); return y >= px(o->y); }
static int solid_at(const Obj *o, int dx, int dy) { return en_solid(en_tile_here(o, dx, dy)); }

/* MM3 move_left/right_collide: speed in the facing direction, wall probe at
 * x +- wx and the y offsets ys[0..n-1]. 1 = hit a wall (x not moved). */
static int move_x3(Obj *o, int speed, int wx, const int8_t *ys, int n)
{
    int d = dir_of(o);
    int32_t ox = o->x;
    o->x += d * speed;
    for (int i = 0; i < n; ++i)
        if (solid_at(o, d * wx, ys[i])) { o->x = ox; return 1; }
    return 0;
}
/* MM3 move_vertical_gravity (our vy, + = down): floor probe at y + fy over
 * the x offsets xs, ceiling at y - fy; gravity after the move; landing or a
 * ceiling resets vy to MM3's rest speed (FF.AB = 0.33 down). 1 = landed. */
static int fall3(Obj *o, int fy, const int8_t *xs, int n)
{
    o->y += o->vy;
    int y = px(o->y);
    for (int i = 0; i < n; ++i) {
        if (o->vy >= 0 && solid_at(o, xs[i], fy)) {
            o->y = (int32_t)(((y + fy) & ~15) - fy) << 8;
            o->vy = 0x55;
            return 1;
        }
        if (o->vy < 0 && solid_at(o, xs[i], -fy)) {
            o->y = (int32_t)((((y - fy) & ~15) + 16) + fy) << 8;
            o->vy = 0x55;
            return 0;
        }
    }
    en_gravity3(o);
    return 0;
}
/* an explosion (MM3 anim $71, 18 frames) that harms nothing; the framework's small one (fate 5) if the
 * kind has no $71 here (counter in timer) */
static int boom(Obj *o)
{
    o->cls = 0; o->vx = o->vy = 0;
    if (!en_anim_frames(o, 0x71)) { o->fate = 5; return 1; }
    en_anim(o, 0x71, o->timer, 0);
    if (++o->timer >= en_anim_len(o, 0x71)) { o->fate = 2; return 1; }
    return 0;
}

static const int8_t k_y0[3] = {-11, 0, 11};       /* V00 */
static const int8_t k_x0[3] = {-7, 0, 7};         /* H00 */
static const int8_t k_x7[2] = {-7, 7};
static const int8_t k_x3[2] = {-3, 3};
static const int8_t k_y15[3] = {-15, 0, 15};

/* ---- $02 New Shotman ------------------------------------------------------ */
/* phase: bit0 initialised, bit1 lob pause (MM3 status bit1), bits 2-3 lobs,
 * bits 4-5 pairs fired; timer = pair timer (30 / 90); aux = lob cooldown
 * (30, or the 120-frame pause); vx = frames into the shown anim, vy = $5A shown. */
enum { SHOT_PAIR = 0x80, SHOT_LOB = 0x81, SHOT_BOOM = 0x82 };
static void shotman_child(Obj *o)
{
    if (o->phase == SHOT_BOOM) { boom(o); return; }
    hb3(o, 0x8B, 2);
    en_anim(o, 0x73, 0, 1);
    if (o->phase == SHOT_PAIR) { o->x += o->vx; return; }   /* routine $1B: straight, 01.80 */
    /* routine $0C: lobbed, gravity probe h$12 (4, [-3, 3]), walls cfg $1E/$1F (4, [-3, 3]) */
    int hit = fall3(o, 4, k_x3, 2);
    o->x += o->vx;
    if (solid_at(o, o->vx > 0 ? 4 : -4, -3) || solid_at(o, o->vx > 0 ? 4 : -4, 3)) hit = 1;
    if (hit) { o->phase = SHOT_BOOM; o->timer = 0; boom(o); }
}
static void new_shotman(Obj *o)
{
    if (o->phase >= 0x80) { shotman_child(o); return; }
    if (!(o->phase & 1)) { o->phase = 1; o->timer = 30; o->vx = 0; o->vy = 0; en_face_player(o); }
    if (hb3(o, 0xC2, o->kd->contact) && en_take_hits(o) == 2) return;
    int fired_lob = 0;
    if (!(o->phase & 2)) {
        if (dist_x(o) < 0x50) {
            if (o->aux == 0) {                                /* lob: anim $5A, face, shot, 30 */
                o->vy = 1; o->vx = 0;
                en_face_player(o);
                int x, y; en_player_pos(&x, &y);
                int d = dist_x(o), sp = d < 0x1F ? 0x80 : d < 0x2E ? 0x100 : d < 0x3D ? 0x180 : 0x200;
                int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) - 16, o->right);
                if (s >= 0) { W(O_PHASE + s, SHOT_LOB); en_set_speed(s, o->right ? sp : -sp, -0x400); }
                o->aux = 30;
                fired_lob = 1;
            } else if (--o->aux == 0) {
                int lobs = ((o->phase >> 2) & 3) + 1;
                o->phase = (o->phase & ~0x0C) | ((lobs & 3) << 2);
                if (lobs >= 2) { o->phase = (o->phase & ~0x0C) | 2; o->aux = 120; fired_lob = 1; }
            }
        }
    } else if (--o->aux == 0) o->phase &= ~2;               /* pause over: lobs again */
    if (!fired_lob) {
        if (--o->timer <= 0) {                                /* horizontal pair */
            for (int i = 0; i < 2; ++i) {
                int r = i ? !o->right : o->right;
                int s = en_spawn(o->stage, o->kd->type, px(o->x) + (r ? 15 : -15), px(o->y) - 4, r);
                if (s < 0) break;
                W(O_PHASE + s, SHOT_PAIR); en_set_speed(s, r ? 0x180 : -0x180, 0);
            }
            o->timer = 30;
            int pairs = ((o->phase >> 4) & 3) + 1;
            if (pairs >= 3) { pairs = 0; o->timer = 90; }
            o->phase = (o->phase & ~0x30) | (pairs << 4);
        }
        if (o->vy && o->vx >= en_anim_len(o, 0x5A)) { o->vy = 0; o->vx = 0; }
    }
    en_anim(o, o->vy ? 0x5A : 0x59, o->vx, 1);
    o->vx++;
    if (o->vx > 0x7000) o->vx = 0;
}

/* ---- $36 Peterchy ---------------------------------------------------------- */
/* phase 1: walking; 2: has come within 16 px (turns once 48 px away) */
static const int8_t k_y7[3] = {-7, 0, 7};
static void peterchy(Obj *o)
{
    if (!o->phase) { o->phase = 1; en_face_player(o); o->vy = 0x55; }
    if (hb3(o, 0xC2, o->kd->contact) && en_take_hits(o) == 2) return;
    fall3(o, 8, k_x7, 2);                                     /* h$08 */
    if (move_x3(o, 0x80, 12, k_y7, 3)) o->right = !o->right; /* V1A, 00.80 */
    if (o->phase == 1) { if (dist_x(o) < 0x10) o->phase = 2; }
    else if (dist_x(o) >= 0x30) { o->right = !o->right; o->phase = 1; }
    en_anim(o, 0x50, o->timer++ & 0xFF, 1);
}

/* ---- $3E Proto Man ---------------------------------------------------------- */
/* MM3 routine $52: whistle (180 frames, hidden), drop in beaming ($99) until
 * y $90, walk 1.00 between screen x $2A and $D6 (jumps 05.A8 at walls), within
 * 96 px a jumping attack firing every 7 frames on the way up; defeated (hp 0):
 * lands, beams out upward and opens his wall / floor.
 * The whistle (cutscene_init): MM3 music $11 through MM3's driver; once the
 * player stands on the ground (MM3 player state 0; MM6 $94 <= 2) he is stunned
 * (state $0F) until it ends; then the stage track (stage + 1) starts again.
 * timer: whistle / attack cooldown; aux: frames into the anim (during the
 * whistle: 1 = the player is stunned); vx: the anim shown (speed is constant).
 * [H3] Routine $53, Break Man (MM6_EN3X_BREAK, the Break Man stage, MM3_ENDGAME_BOSSES.md 3): the same
 * code with main_proto_man's variant tables (bank $1D $A176-$A17F, index 1): post-beam anim $8A, walk
 * $8C, the attack's falling jump $8F, shot anim $73; the ROM's `lda ent_timer,x / tya` (where tay was
 * meant) at the wall jump and the shot reads index 0, so those stay $52's $86 / $85. He is made when the
 * stage loads (wily_gate_init 18:2402): the whistle waits for the player to stand after READY and the
 * beam (cutscene_init skips while his anim is $13), then music $0C. Only the buster hurts him (row $53:
 * every special weapon tinks: shots bounce while one is selected). Defeated: he flies off, then Mega
 * Man beams out (player state $13, PW:307): MM6's teleport out (38:923A; in the air first its wait for
 * a floor, 38:9208), whose $F0 = 1 is the Break Man clear (mm6_wily3.c: all ammo, the Gamma cutscene). */
static int is_break(const Obj *o) { return o->kd->type == MM6_EN3X_BREAK; }
/* main_proto_man's variant tables [$52, $53] (and the two tya reads) */
static int pm_id(const Obj *o, int id)
{
    if (!is_break(o)) return id;
    switch (id) {
    case 0x88: return 0x8A;       /* beam done */
    case 0x83: return 0x8C;       /* walk */
    case 0x18: return 0x73;       /* shot */
    case 0x8F: return 0x8F;       /* the attack's falling jump (tay: $53's own) */
    default: return id;           /* $86 wall jump, $85 shoot (tya: index 0), $99 beam */
    }
}
/* MM3 player state $0F: no input reaches the player this frame. MM6's object
 * loop runs slot 0 (the player) last, so clearing the pads here hides them from
 * his code: held $40/$41 and new $42/$43, and what 3F:E41C derived from them
 * before the loop (direction $99, jump press $9A); a charge ($9E) is dropped
 * (no charged shot on the "release"). release = the first free frame: buttons
 * still held from the stun are not new presses. */
static void stun_input(int release)
{
    W(0x42, 0); W(0x43, 0); W(0x9A, 0);
    if (release) return;
    W(0x40, 0); W(0x41, 0); W(0x99, 0); W(0x9E, 0);
}
static int player_grounded(void)
{
    return R(O_TYPE) && !(R(O_HP) & 0x80) && R(0x94) <= 2;
}
/* [H3] READY is over: the player object is beaming in (type 3, past its READY routines 3F:8DFD / 8DE2) or in play */
static int player_ready_done(void)
{
    unsigned c = (unsigned)R(0x0413) << 8 | R(0x042A);
    return R(O_TYPE) == 0x04 || (R(O_TYPE) == 0x03 && c != 0x8DFD && c != 0x8DE2);
}
enum { PM_WHISTLE, PM_DROP, PM_WALK, PM_ATTACK, PM_DOWN, PM_BEAM, PM_RISE, PM_GONE, PM_SHOT = 0x80 };
static int pm_anim(Obj *o, int id)               /* switch anim (restart its counter) */
{
    id = pm_id(o, id);
    if ((o->phase & 0x80) == 0 && o->vx != id) { o->vx = id; o->aux = 0; }
    return id;
}
static void proto_shot(Obj *o)
{
    hb3(o, 0x8B, 2);
    en_anim(o, pm_id(o, 0x18), 0, 1);
    o->x += o->vx;                                            /* routine $1B, 4.00 */
}
static void proto_walk(Obj *o, int landed, int sx)
{
    int wall = move_x3(o, 0x100, 8, k_y0, 3);
    if (landed) {
        if (o->right ? sx >= 0xD6 : sx < 0x2A) o->right = !o->right;
        else if (wall) { pm_anim(o, 0x86); o->vy = -0x5A8; }
        else if (o->vx != 0x99) pm_anim(o, 0x83);
    }
    en_anim(o, o->vx, o->aux++, 1);
}
/* [H3] Break Man gone: Mega Man beams out (MM3 player state $13): MM6's teleport out on slot 0, as
 * mm6_wily2.c's beam_out (its rise ends with $F0 = 1); in the air its floor wait first */
static void break_beam_out(void)
{
    int air = R(0x05C8) != 0 || R(0x05B1) != 0 || R(0x94) > 2;
    W(0x060D, 0); W(0x0624, 0);
    W(0x05DF, 0); W(0x05F6, 0); W(0x05B1, 0); W(0x05C8, 0);
    W(O_CONT_HI, 0x92); W(O_CONT_LO, air ? 0x08 : 0x3A);
    if (en_trace()) fprintf(stderr, "[break3] Break Man gone: Mega Man beams out%s\n", air ? " (after landing)" : "");
}
/* [H3] Break Man: only the buster hurts (row $53); a special weapon's shot tinks */
static void break_guard(Obj *o)
{
    int k = mm6_weapons_selected();
    if (R(0x0699) != 0 || (k && k != 18 && k != 19)) en_shield(o);   /* (Rush Jet / Marine: the buster) */
    uint8_t v = R(O_INBOX + o->slot);
    if (v && (v >> 4) != 1 && v != 0x20 && v != 0x30 && v != 0x40) W(O_INBOX + o->slot, 0);
}
static void proto_man(Obj *o)
{
    if (o->phase == PM_SHOT) { proto_shot(o); return; }
    const int brk = is_break(o);
    int sx = px(o->x) & 0xFF;
    if (o->phase == PM_WHISTLE) {
        o->hidden = 1; o->cls = 0;
        /* cutscene_init: from the beam's start (MM3 runs it while the player state is non-zero); MM6
         * runs no objects (nor its frame count $F3) during the beam (after its first frame), so the
         * beam's 34 frames (in this arena, measured) count as whistled */
        if (brk && !o->timer && !player_ready_done()) { o->vy = 1; return; }
        if (!o->timer) {
            o->timer = 180;
            if (brk && o->vy == 1) o->timer = 180 - 34;
            if (brk) { o->x = (o->x & ~0xFFFF) | 0xC000; o->y = 0; }   /* wily_gate_init: x $C0, y 0 */
            mm6_music_mm3(0x11);                              /* cutscene_init: MUSIC_PROTO_WHISTLE */
        }
        if (!o->aux && player_grounded()) o->aux = 1;
        if (--o->timer > 0) { if (o->aux) stun_input(0); return; }
        if (o->aux) stun_input(1);
        mm6_music_mm3(brk ? 0x0C : (uint8_t)(1 + o->stage - 8));
        o->phase = PM_DROP; o->vy = 0x55; o->aux = 0;
    }
    if (o->phase >= PM_DOWN) {                                /* defeated */
        o->cls = 0;
        if (o->phase == PM_GONE) { o->hidden = 1; return; }
        if (o->phase == PM_DOWN) {
            if (!fall3(o, 12, k_x0, 3)) { en_anim(o, o->vx, o->aux++, 1); return; }
            o->phase = PM_BEAM; o->aux = 3; o->vy = 0;        /* $99 from its state 1 */
        }
        if (o->phase == PM_BEAM) {
            en_anim(o, 0x99, o->aux++, 1);
            if (o->aux < en_anim_len(o, 0x99)) return;
            o->phase = PM_RISE;
        }
        en_anim_hold(o, 0x99, 0);
        o->vy -= 0x55;                                        /* up, + 0.332 / f, cap 12 */
        if (o->vy <= -0xC00) o->vy = -0xC00;
        o->y += o->vy;
        if (px(o->y) < 8) {
            if (!brk) { en_open_proto_walls(o->stage); o->fate = 2; return; }
            o->phase = PM_GONE; o->hidden = 1;                /* (kept: no respawn from the list) */
            break_beam_out();
        }
        return;
    }
    o->hidden = 0;
    hb3(o, 0xC2, o->kd->contact);
    if (brk) break_guard(o);
    if (en_take_hits(o) == 2 || o->hp <= 0) {                 /* no normal death */
        o->fate = 0; o->hp = 0; o->flash = 1;
        o->phase = PM_DOWN; o->cls = 0;
        return;
    }
    int landed = 0;
    if (o->phase == PM_DROP && px(o->y) < 0x90) {             /* apply_y_speed: no terrain */
        o->y += o->vy; en_gravity3(o);
        en_anim(o, 0x99, o->aux++, 1);
        return;
    }
    if (o->phase == PM_DROP) {
        landed = fall3(o, 12, k_x0, 3);
        if (!landed) { proto_walk(o, 0, sx); return; }
        o->phase = PM_WALK;
    }
    if (o->vx == 0x99) {                                      /* beam lands: $88 at its state 4 */
        if (o->aux < 12) { proto_walk(o, fall3(o, 12, k_x0, 3), sx); return; }
        pm_anim(o, 0x88);
    }
    if (o->phase == PM_ATTACK) {
        if (o->timer) { --o->timer; en_anim(o, o->vx, o->aux++, 1); return; }
        move_x3(o, 0x100, 8, k_y0, 3);
        if (o->right ? sx >= 0xD6 : sx < 0x2A) o->right = !o->right;
        landed = fall3(o, 12, k_x0, 3);
        if (landed) {
            o->timer = 4;
            pm_anim(o, 0x83);
            o->vy = -0x5A8;
            if (dist_x(o) >= 0x60) { o->phase = PM_WALK; o->vy = 0x55; }
        } else if (o->vy <= 0) {                              /* rising: shoot every 7 frames */
            pm_anim(o, 0x85);
            if (o->aux == 7) {
                int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 13 : -13), px(o->y), o->right);
                if (s >= 0) { W(O_PHASE + s, PM_SHOT); en_set_speed(s, o->right ? 0x400 : -0x400, 0); }
                o->aux = 0;
            }
        } else pm_anim(o, brk ? 0x8F : 0x86);
        en_anim(o, o->vx, o->aux++, 1);
        return;
    }
    if (dist_x(o) < 0x60) { o->phase = PM_ATTACK; en_anim(o, o->vx, o->aux++, 1); return; }
    proto_walk(o, fall3(o, 12, k_x0, 3), sx);
}

/* ---- $0F Mag Fly --------------------------------------------------------- */
/* Flies 1.00 in its spawn facing. With the player below it and |dx| < 16 it
 * lifts him (MM3 player state 5): his rise speed grows 0.25 / f until he is 32
 * px above where he was caught; then he is carried sideways at 1.00 with the
 * fly (MM3 moves him only on the frames his y speed is 0). He drops off when
 * he is above it or |dx| >= 16. timer = the catch y, vy = his rise speed
 * (the fly itself never moves in y); stage ram [4] = slot + 1 being ridden. */
static void move_player_y(int dy)
{
    int x, y; en_player_pos(&x, &y);
    int ny = px(en_get_y(0) + dy);
    if (dy < 0 && (en_solid(en_tile(MAGNET_STAGE, x - 7, ny - 12)) || en_solid(en_tile(MAGNET_STAGE, x + 7, ny - 12)))) return;
    int32_t v = en_get_y(0) + dy;
    W(O_YPAGE, (uint8_t)(v >> 16)); W(O_Y, (uint8_t)(v >> 8)); W(O_YSUB, (uint8_t)v);
}
static void move_player_x(int stage, int dx)
{
    int x, y; en_player_pos(&x, &y);
    int nx = px(en_get_x(0) + dx), e = nx + (dx > 0 ? 8 : -8);
    if (nx - CAM_X < 12 || nx - CAM_X > 244) return;
    for (int dy = -8; dy <= 8; dy += 8)
        if (en_solid(en_tile(stage, e, y + dy))) return;
    int32_t v = en_get_x(0) + dx;
    W(O_XPAGE, (uint8_t)(v >> 16)); W(O_X, (uint8_t)(v >> 8)); W(O_XSUB, (uint8_t)v);
}
static void mag_fly(Obj *o)
{
    uint8_t *ram = en_stage_ram();
    if (!o->phase) { o->phase = 1; en_face_player(o); o->vy = 0; }
    int mine = ram[4] == o->slot + 1;
    if (hb3(o, 0xC4, o->kd->contact) && en_take_hits(o) == 2) { if (mine) ram[4] = 0; return; }
    en_anim(o, 0x62, o->aux++ & 0xFF, 1);
    int32_t x0 = o->x;
    o->x += o->right ? 0x100 : -0x100;
    if (en_offscreen(o) && mine) { ram[4] = 0; return; }
    int x, y; en_player_pos(&x, &y);
    int under = y >= px(o->y) && abs(x - px(o->x)) < 16;
    if (!under || R(O_TYPE) == 0 || R(O_HP) & 0x80) { if (mine) ram[4] = 0; return; }
    if (!mine) {
        if (ram[4]) return;                                   /* riding another fly */
        ram[4] = (uint8_t)(o->slot + 1);
        o->timer = y; o->vy = 0;
        move_player_y(-0x1000);                               /* off the floor: MM6 sees him airborne */
    }
    if (o->timer - y >= 0x20) {                               /* risen 32 px: carried */
        o->vy = 0;
        move_player_x(o->stage, (int)(o->x - x0));
    } else {
        o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        move_player_y(-o->vy);
    }
    W(O_VXSUB, 0); W(O_VX, 0);                                /* MM6's fall speed (slot 0 keeps it in $05B1/$05C8) */
}

/* ---- $16 / $3D Magnet Force, $25 / $31 magnets ----------------------------- */
/* Pulls the player 1.00 px / f toward the magnet while |dy| < 28 and |dx| <
 * 104 on the side it faces ($16: player to its left, pulled right; $3D the
 * mirror). Drawn: anim $36 (MM3 flags $90). Walls stop the pull. */
static void magnet_force(Obj *o)
{
    o->right = o->kd->type == 0x3D;
    o->cls = 0;
    en_anim(o, 0x36, o->timer++ & 0xFF, 1);
    int x, y; en_player_pos(&x, &y);
    if (abs(y - px(o->y)) >= 0x1C || abs(x - px(o->x)) >= 0x68) return;
    int left = x < px(o->x);
    if (o->right ? left : !left) return;
    move_player_x(o->stage, left ? 0x100 : -0x100);
}
static void wall_magnet(Obj *o)
{
    o->right = o->kd->type == 0x31;
    o->cls = 0;
    en_anim(o, 0x2D, o->timer++ & 0xFF, 1);
}

/* ---- $5C Giant Springer (and its small springer, MM3 $A0) ------------------ */
/* phase: bit0 initialised, bit1 bouncing; bits 4-5 the anim (0 $BB, 1 $BC,
 * 2 $C2); timer = walk frames; aux = bounce timer; vx = frames into the anim.
 * The small springer (phase SPR_KID): MM3 chibee set 0 (routine $75): speed
 * from MM3's 16-direction table, turns one step toward the player every 8
 * frames (aux = direction, timer = countdown), the first 8 frames up 2 px/f. */
enum { SPR_KID = 0x80 };
#define CHIBEE_TAB 0x39349u                                  /* bank $1C chibee tables (6 x 32 bytes) */
#define DIR_TAB MM3_FIX(0xF934)                              /* direction_to_player_table */
static int dir_to_player(const Obj *o)
{
    const uint8_t *r = en_mm3();
    int x, y; en_player_pos(&x, &y);
    int q = 0, dy = y - px(o->y), dx = x - px(o->x);
    if (dy < 0) { dy = -dy; q |= 4; }
    if (dx < 0) { dx = -dx; q |= 2; }
    dy &= 0xFF; dx &= 0xFF;
    int big = dx, small = dy;
    if (dx < dy) { big = dy; small = dx; q |= 1; }
    int sub = 0;
    if ((big >> 2) < small) { sub = 1; if ((big >> 1) < small) sub = 2; }
    return r ? r[DIR_TAB + q * 4 + sub] & 15 : 4;
}
static void small_springer(Obj *o)
{
    const uint8_t *r = en_mm3();
    if (hb3(o, 0xC0, 2) && en_take_hits(o) == 2) return;
    if (o->timer == 0 && r) {
        int t = dir_to_player(o), d = o->aux;
        int diff = ((d + 8 - t) & 15) - 8;
        if (diff > 0) d--; else if (diff < 0) d++;
        o->aux = d & 15;
        int i = o->aux;
        o->vy = (int16_t)(r[CHIBEE_TAB + 32 + i] << 8 | r[CHIBEE_TAB + i]);
        o->vx = (int16_t)(r[CHIBEE_TAB + 96 + i] << 8 | r[CHIBEE_TAB + 64 + i]);
        o->right = r[CHIBEE_TAB + 160 + i] == 0x40;
        o->timer = 8;
    }
    o->timer--;
    en_move_free(o);
    static const uint8_t k_anim[16] = {0xBD, 0xBD, 0xBE, 0xBE, 0xBF, 0xBF, 0xC0, 0xC0, 0xC1, 0xC1, 0xC0, 0xC0, 0xBF, 0xBF, 0xBE, 0xBE};
    en_anim_hold(o, k_anim[o->aux & 15], 0);
}
static void giant_springer(Obj *o)
{
    if (o->phase == SPR_KID) { small_springer(o); return; }
    static const uint8_t k_an[3] = {0xBB, 0xBC, 0xC2};
    if (!(o->phase & 1)) { o->phase = 1; en_face_player(o); o->vy = 0x55; o->vx = 0; o->timer = 0; }
    int b = (o->phase & 2) ? (player_below(o) ? 0xCA : 0xDB) : 0xCA;
    if (hb3(o, b, o->kd->contact) && en_take_hits(o) == 2) return;
    fall3(o, 16, k_y15, 3);                                   /* h$1E (16, [-15, 0, 15]) */
    int an = (o->phase >> 4) & 3;
    int go = 1;
    if (an == 1) {                                            /* $BC: launch a small springer */
        if (o->vx < en_anim_len(o, 0xBC)) go = 0;
        else {
            int kids = 0;
            for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
                kids += s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == SPR_KID;
            if (!kids) {
                o->phase &= ~0x30;                            /* $BB, frame counter kept */
                int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) - 23, 0);
                if (s >= 0) { W(O_PHASE + s, SPR_KID); W(O_TIMER + s, 8); W(O_HP + s, 1); en_set_speed(s, 0, -0x200); }
                o->timer = 0;
                go = 0;
            } else o->vx = 0;                                 /* $BC again */
        }
    }
    if (go && !(o->phase & 2)) {                              /* walk 00.80 */
        if (move_x3(o, 0x80, 16, k_y15, 3)) o->right = !o->right;
        if (dist_x(o) < 0x30) { o->aux = 60; o->phase = (o->phase & ~0x30) | 2 | 0x20; o->vx = 0; }
        else if (++o->timer == 30) { o->phase = (o->phase & ~0x30) | 0x10; o->vx = 0; }
        if (o->timer > 255) o->timer = 0;
    } else if (go) {                                          /* bounce 60 frames, then until 48 px away */
        if (o->aux) --o->aux;
        if (!o->aux && dist_x(o) >= 0x30) {
            o->phase = (o->phase & ~0x32); o->vx = 0; o->timer = 0;
            en_face_player(o);
        }
    }
    an = (o->phase >> 4) & 3;
    en_anim(o, k_an[an], o->vx, 1);
    if (++o->vx > 0x7000) o->vx = 0;
}

/* ---- $A2 Magnet appearing block -------------------------------------------- */
/* Solid box (16 x 16, no contact) for its 108 frames: anim $2C, then gone. */
static void magnet_block(Obj *o)
{
    o->cls = 0x50; o->hitbox = (uint8_t)en_hitbox(16, 16);
    W(O_INBOX + o->slot, 0);
    en_anim(o, 0x2C, o->timer, 0);
    if (++o->timer >= 108) o->fate = 2;
}

/* MM3 bank09 stage_clear_spawner ($8332): from the player's screen $0C on,
 * zone = first threshold above his 16-bit x; on a zone change a 60-frame
 * timer and the zone's first group; every 60 frames the next group of
 * blocks, looping. Tables read from the MM3 ROM (bank 9). Stage ram: [0]
 * zone + 1, [1] timer, [2] data index, [3] cycle. */
#define BLK_THR_LO 0x123E6u
#define BLK_THR_HI 0x123EAu
#define BLK_CYCLES 0x123EEu
#define BLK_START 0x123F3u
#define BLK_X 0x123F8u
#define BLK_SCR 0x12430u
#define BLK_Y 0x12468u
void mm6_tick3_magnet(void)
{
    uint8_t *ram = en_stage_ram();
    const uint8_t *r = en_mm3();
    if (!r) return;
    if (ram[4] && (R(O_TYPE + ram[4] - 1) == 0 || ram[4] - 1 < FIRST_SLOT)) ram[4] = 0;
    int x, y; en_player_pos(&x, &y);
    if (x >> 8 < 0x0C) { ram[0] = 0; ram[1] = 60; ram[2] = 0; ram[3] = 0; return; }
    int z = 0;
    while (z < 4 && x >= (r[BLK_THR_HI + z] << 8 | r[BLK_THR_LO + z])) ++z;
    if (z == 4) return;
    if (ram[0] != z + 1) { ram[0] = (uint8_t)(z + 1); ram[1] = 60; ram[3] = 0; ram[2] = r[BLK_START + z]; }
    if (ram[1] == 0) ram[1] = 60;                             /* respawned inside the area */
    if (--ram[1]) return;
    unsigned i = ram[2];
    int n = r[BLK_X + i] + 1;
    ++i;
    for (int k = 0; k < n; ++k, ++i)
        en_spawn(MAGNET_STAGE, 0xA2, r[BLK_SCR + i] << 8 | r[BLK_X + i], r[BLK_Y + i], 0);
    SOUND(0x3B);
    ram[2] = (uint8_t)i; ram[1] = 60;
    if (++ram[3] == r[BLK_CYCLES + z]) { ram[3] = 0; ram[2] = r[BLK_START + z]; }
}

AiFn mm6_ai3_magnet(uint8_t mm3)
{
    switch (mm3) {
    case 0x02: return new_shotman;
    case 0x0F: return mag_fly;
    case 0x16: case 0x3D: return magnet_force;
    case 0x25: case 0x31: return wall_magnet;
    case 0x36: return peterchy;
    case 0x3E: case MM6_EN3X_BREAK: return proto_man;   /* [H3] Break Man: the $53 variant */
    case 0x5C: return giant_springer;
    case 0xA2: return magnet_block;
    default: return NULL;
    }
}
