/* MM5 enemies of Napalm Man's stage (crossover stage 30; mm6_enemies_ai.h, MM5 section;
 * owners of shared types: tools/crossover/enemies/MM6_OBJECT_NOTES.md section 11).
 * Numbers: tools/crossover/mm5/MM5_ENEMIES_4-7.md, read again from the MM5 code (addresses below).
 * Shared types placed here belong to other files: $20 (gravity), $22 $53 $56 (stone), $24 $5A (star),
 * $33 $59 (charge). This file owns $16 hopper, $1B pop-up gunner (+ $1C shot), $21 gunship (+ $55
 * shot) and $40, the BG-layer drill (+ its solid $01 part and the $2F multi-explosion).
 *
 * Conventions (as the hard hat, mm6_enemies5_stone.c): MM5's anim "tick" ($0570) is the frame inside
 * the anim phase, phase i of an anim with d frames per phase runs t = i*d .. i*d + d - 1 (t = frames
 * since the anim was set, the AI sees t = 0 on the frame it sets it). Shapes ($0408) are turned into
 * MM6 class / hitbox from MM5's own range tables (fixed $F0F1 / $F0B1: hitbox = 2 x the buster range,
 * the research convention); shape bit 6 clear = class 6 (shots bounce). Probes: MM5's configs (fixed
 * $C807 / $C8E2, [n-1][fixed offset][first][deltas]) decoded by hand into en_fall4 / en_walk4 rows.
 * Children are spawned as the parent's type, phase = role | $80 (| $40 once initialised), aux = the
 * parent's slot. */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include "mm6_layer4.h"
#include <stddef.h>
#include <stdlib.h>

/* ---- shared helpers ------------------------------------------------------ */
static int m5(int bank, int a) { const uint8_t *p = en_mm5(); return p ? p[bank * 0x2000 + (a & 0x1FFF)] : 0; }
static int s8(int v) { return v > 127 ? v - 256 : v; }
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int dy_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(y - px(o->y)); }
static int tick_of(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
/* MM5 shape -> MM6 class (bit 7 contact, bit 6 shootable) and hitbox (2 x the buster range) */
static void shape(Obj *o, int sh, int contact)
{
    int i = sh & 0x3F;
    o->cls = (uint8_t)(((sh & 0x40) ? 0x10 : 0x60) | ((sh & 0x80) ? contact : 0));
    if (!(sh & 0xC0)) o->cls = 0;
    o->hitbox = (uint8_t)en_hitbox(2 * (m5(0x1F, 0xF0F1 + i) - 5), 2 * (m5(0x1F, 0xF0B1 + i) - 10));
}
/* fixed $EF87: the player inside the shape's contact range */
static int touching(const Obj *o, int sh)
{
    int i = sh & 0x3F;
    return dx_player(o) < m5(0x1F, 0xF0F1 + i) && dy_player(o) < m5(0x1F, 0xF0B1 + i);
}
/* fixed $ECC2: 16-way angle to the player (0 up, 4 right, 8 down, 12 left) */
static int angle16(const Obj *o)
{
    int x, y; en_player_pos(&x, &y);
    int dy = y - px(o->y), dx = x - px(o->x), q = 0;
    if (dy < 0) { dy = -dy; q = 4; }
    dy &= 0xFF;
    if (dx < 0) { dx = -dx; q += 2; }
    dx &= 0xFF;
    int mx = dx, mn = dy;
    if (dx < dy) { mx = dy; mn = dx; q++; }
    int f = 0;
    if ((mx >> 2) < mn) { f = 1; if (((mx >> 2) << 1) < mn) f = 2; }
    return m5(0x1F, 0xED2B + q * 4 + f);
}
/* fixed $F470: speeds from angle a and speed row (x / y magnitude, dir $ED4B[a]: bit0 right, bit1
 * left, bit2 down, bit3 up); returns the dir */
static int speed_of(int a, int row, int *sx, int *sy)
{
    int i = (a & 7) | row;
    *sx = m5(0x1F, 0xF4EE + i) << 8 | m5(0x1F, 0xF49E + i);
    *sy = m5(0x1F, 0xF4EE + (i ^ 4)) << 8 | m5(0x1F, 0xF49E + (i ^ 4));
    return m5(0x1F, 0xED4B + (a & 15));
}
static void vel_dir(Obj *o, int dir, int sx, int sy)
{
    o->vx = (dir & 1) ? sx : (dir & 2) ? -sx : 0;
    o->vy = (dir & 4) ? sy : (dir & 8) ? -sy : 0;
}
/* fixed $EB62 / $EBBC: spawn offset i */
static int off_x(int i) { return s8(m5(0x1F, 0xEB62 + i)); }
static int off_y(int i) { return s8(m5(0x1F, 0xEBBC + i)); }
static int spawn_child(Obj *o, int role, int x, int y, int right)
{
    int s = en_spawn(o->stage, o->kd->type, x, y, right);
    if (s >= 0) { W(O_PHASE + s, role); W(O_AUX + s, o->slot); W(O_TIMER + s, 0); }
    return s;
}
/* a live child of this object in role `role` (MM5: "the slot I stored still holds my shot type") */
static int child_alive(const Obj *o, int role)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && (R(O_PHASE + s) & 0xBF) == role
            && R(O_AUX + s) == o->slot) return 1;
    return 0;
}
static int first(Obj *o) { if (o->phase & 0x40) return 0; o->phase |= 0x40; return 1; }
static void turn(Obj *o) { o->right = !o->right; o->vx = -o->vx; }

/* ---- $16 hopper (1C:$96D6) ------------------------------------------------
 * REST (sub $49, shape $CB): faces the player every frame; a rest counter (var1, 0 at spawn, 90
 *      after a rest) counts down; then it jumps when the player presses B or is within 90 x 50.
 * JUMP (1C:$974E): yvel 4.00 up, sub $37, shape $F1, the touch / wall flags cleared.
 * AIR (1C:$96FC): touching the player (EF87) sets the touch flag; E7B7 probe $1E (y +- 12 at
 *      x -15 / 0 / 15); in the air EA3F probe $24 (x +- 16, rows -11 / 0 / 11) at 2.00 px/f, a wall
 *      turns it and sets the wall flag. Landed: sub $38 (4 x 7 frames), shape $CB; on its phase 3:
 *      wall flag or no touch -> JUMP again, else REST with the counter at 90 (sub $49).
 * RAM: phase = state | $10 landed anim | $20 touched | $08 wall; timer = anim t; aux = rest counter. */
enum { HP_REST = 1, HP_AIR = 2, HP_LAND = 0x10, HP_TOUCH = 0x20, HP_WALL = 0x08 };
static void hop_jump(Obj *o)
{
    o->vy = -0x400;
    o->phase = HP_AIR; o->timer = 0;
    o->vx = o->right ? 0x200 : -0x200;
}
static void hopper(Obj *o)
{
    static const int8_t k_xs[3] = {-15, 0, 15}, k_ys[3] = {-11, 0, 11};
    if (!o->phase) { o->phase = HP_REST; o->aux = 0; o->timer = 0; }
    if ((o->phase & 7) == HP_REST) {
        shape(o, 0xCB, 6);
        if (en_take_hits(o) == 2) return;
        en_face_player(o);
        en_anim(o, 0x49, o->timer, 1);
        o->timer = (o->timer + 1) & 0xFF;
        if (o->aux) { --o->aux; return; }
        if (!(R(0x42) & 0x40) && (dx_player(o) >= 0x5A || dy_player(o) >= 0x32)) return;
        hop_jump(o);
    }
    shape(o, (o->phase & HP_LAND) ? 0xCB : 0xF1, 6);
    if (en_take_hits(o) == 2) return;
    if (touching(o, (o->phase & HP_LAND) ? 0xCB : 0xF1)) o->phase |= HP_TOUCH;
    if (en_fall4(o, 12, -12, k_xs, 3) != 1) {
        if (!(o->phase & HP_LAND)) en_anim(o, 0x37, o->timer, 1);
        else en_anim(o, 0x38, o->timer, 0);
        o->timer = (o->timer + 1) & 0xFF;
        o->vx = o->right ? 0x200 : -0x200;
        if (en_walk4(o, 16, k_ys, 3)) { o->phase |= HP_WALL; turn(o); }
        return;
    }
    if (!(o->phase & HP_LAND)) { o->phase |= HP_LAND; o->timer = 0; shape(o, 0xCB, 6); }
    int d = tick_of(o, 0x38), t = o->timer;
    en_anim(o, 0x38, t, 0);
    o->timer = (o->timer + 1) & 0xFF;
    if (t / d != 3) return;
    if ((o->phase & HP_WALL) || !(o->phase & HP_TOUCH)) { hop_jump(o); return; }
    o->phase = HP_REST; o->aux = 90; o->timer = 0;
    en_anim(o, 0x49, 0, 1);
}

/* ---- $1B pop-up gunner (1C:$8B61) + $1C shot (1C:$8CBC) ------------------
 * HIDE (sub $43 held, shape $93: not shootable): a cooldown (var0, 60 after a cycle) counts down;
 *      |dx| < $50 and |dy| < $20 -> RISE, shape $D3.
 * RISE (sub $43 running, 3 x 9): the last frame of phases 0 / 1: shape + 1, y - 4; of phase 2: sub
 *      $45 and CHECK.
 * CHECK (1C:$8BB7): would facing the player change its dir? Yes: TURN (sub $44, shape $94, y + 4);
 *      the last frame of $44's phase 1 turns it, of phase 3 CHECK again. No: sub $45 (shape $D5,
 *      y - 4 when coming back from $44), held at phase 0 while its last shot ($1C) is alive, then
 *      FIRE: the last frame of each $45 phase (6 x 5): y += 0 4 -8 0 8 4, shape D5 D4 D8 D8 D4 93; at
 *      phase 3 a shot $1C (shape $C1, hp 1, sub $46, 2.00 px/f, at offset 2 / 3: x -+12, y + 8);
 *      after phase 5: sub $43, HIDE, cooldown 60.
 * RAM: phase = state; timer = anim t; aux = the cooldown. */
enum { GU_HIDE = 1, GU_RISE, GU_TURN, GU_WAIT, GU_FIRE, GU_SHOT = 0x80 };
static void gun_shot(Obj *o)
{
    if (first(o)) o->hp = 1;
    shape(o, 0xC1, 4);
    if (hits_self(o, 0x1C) >= 2) return;                 /* $1C's own tables, not the gunner's */
    en_anim(o, 0x46, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    o->vy = 0;
    en_move_free(o);
}
static void gun_check(Obj *o, int from_turn)
{
    Obj p = *o;
    en_face_player(&p);
    if (p.right != o->right) {
        o->phase = GU_TURN; o->timer = 0;
        o->y += 4 << 8;
        shape(o, 0x94, 4);
        en_anim_hold(o, 0x44, 0);
        return;
    }
    if (from_turn) { o->y -= 4 << 8; }
    o->phase = GU_WAIT; o->timer = 0;
    shape(o, 0xD5, 4);
}
static void gunner(Obj *o)
{
    static const int8_t k_dy[6] = {0, 4, -8, 0, 8, 4};
    static const uint8_t k_sh[6] = {0xD5, 0xD4, 0xD8, 0xD8, 0xD4, 0x93};
    if ((o->phase & 0xBF) == GU_SHOT) { gun_shot(o); return; }
    if (!o->phase) { o->phase = GU_HIDE; o->aux = 0; o->timer = 0; shape(o, 0x93, 4); en_face_player(o); }
    /* the shape set last stays (MM5 keeps $0408): only the hitbox / class are refreshed on changes */
    if (en_take_hits(o) == 2) return;
    switch (o->phase) {
    case GU_HIDE:
        en_anim_hold(o, 0x43, 0);
        if (o->aux && --o->aux) return;
        if (dx_player(o) >= 0x50 || dy_player(o) >= 0x20) return;
        o->phase = GU_RISE; o->timer = 0;
        shape(o, 0xD3, 4);
        /* fall through */
    case GU_RISE: {
        int t = o->timer, d = tick_of(o, 0x43);
        en_anim_hold(o, 0x43, t / d);
        if (t % d == d - 1) {
            if (t / d != 2) { shape(o, 0xD3 + t / d + 1, 4); o->y -= 4 << 8; }
            else { gun_check(o, 0); en_anim_hold(o, o->phase == GU_TURN ? 0x44 : 0x45, 0); return; }
        }
        o->timer++;
        return;
    }
    case GU_TURN: {
        int t = o->timer, d = tick_of(o, 0x44);
        en_anim_hold(o, 0x44, t / d);
        if (t % d == d - 1) {
            if (t / d == 1) o->right = !o->right;
            if (t / d == 3) { gun_check(o, 1); en_anim_hold(o, o->phase == GU_TURN ? 0x44 : 0x45, 0); return; }
        }
        o->timer = (o->timer + 1) & 0xFF;
        return;
    }
    case GU_WAIT:
        en_anim_hold(o, 0x45, 0);
        if (child_alive(o, GU_SHOT)) return;
        o->phase = GU_FIRE; o->timer = 0;
        /* fall through */
    case GU_FIRE: {
        int t = o->timer, d = tick_of(o, 0x45), p = t / d;
        if (p > 5) p = 5;
        en_anim_hold(o, 0x45, p);
        if (t % d == d - 1) {
            o->y += k_dy[p] * 256;
            shape(o, k_sh[p], 4);
            if (p == 5) {
                o->phase = GU_HIDE; o->aux = 60; o->timer = 0;
                en_anim_hold(o, 0x43, 0);
                return;
            }
            if (p == 3) {
                int i = o->right ? 3 : 2;
                int s = spawn_child(o, GU_SHOT, px(o->x) + off_x(i), px(o->y) + off_y(i), o->right);
                if (s >= 0) en_set_speed(s, o->right ? 0x200 : -0x200, 0);
            }
        }
        o->timer = (o->timer + 1) & 0xFF;
        return;
    }
    default:
        o->fate = 2;
    }
}

/* ---- $21 gunship (1C:$933E) + $55 shot (1C:$8CBC) --------------------------
 * WAIT: 60 frames. Then (1C:$9348) speeds toward the player: angle (ECC2), F470 row $18 (1.60
 *      px/f), APPROACH with var0 = 40.
 * APPROACH (1C:$9360): raw move by the speeds; after a shot 8 frames of cooldown; then every 8th
 *      frame (var4) it aims: octant = angle / 2, facing $ED4B[angle], pose $9447[octant] ($3C / $3D /
 *      $3E). If its last shot is gone it fires a $55 (shape $86, sub pose + 3, speeds $945F-$9477,
 *      dir $9457, offset $944F, all by octant; not shootable: Water Wave / Star Crash delete it,
 *      Power Stone tinks, the rest pass), else var0 counts down -> CLIMB.
 * CLIMB (1C:$93F5): 2.40 px/f ($02.66) toward y $40, aiming every 8th frame; within 8 px of it ->
 *      a new approach.
 * RAM: phase = state | octant << 2; timer = var4; aux = var5 (WAIT) / var0. The cooldown is "my
 * shot is younger than 8 frames" (MM5 fires only when the last shot is gone, so they coincide
 * unless the shot is destroyed within 8 frames). */
enum { GS_WAIT, GS_APPROACH, GS_CLIMB, GS_SHOT = 0x80 };
static void gs_shot(Obj *o)
{
    first(o);
    if (wiped5(o, 0x55)) { o->fate = 2; return; }
    shape(o, 0x86, 3);
    class5(o, 0x55, o->cls & 0x0F);                       /* tables 0: shots pass (Power Stone tinks) */
    /* sub = pose + 3: $40 level, $3F diagonal, $41 straight down (the octant tables) */
    en_anim(o, !o->vy ? 0x40 : !o->vx ? 0x41 : 0x3F, 0, 1);
    o->timer = o->timer < 255 ? o->timer + 1 : 255;
    en_move_free(o);
}
static int gs_cooldown(const Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && (R(O_PHASE + s) & 0xBF) == GS_SHOT
            && R(O_AUX + s) == o->slot && R(O_TIMER + s) < 8) return 1;
    return 0;
}
static void gs_aim(Obj *o)
{
    int c = o->timer;
    o->timer = (o->timer + 1) & 0xFF;
    if (c & 7) return;
    int a = angle16(o);
    o->phase = (o->phase & 3) | (a >> 1) << 2;
    int dir = m5(0x1F, 0xED4B + a);
    if (dir & 1) o->right = 1; else if (dir & 2) o->right = 0;
}
static void gs_approach(Obj *o)
{
    int sx, sy, dir = speed_of(angle16(o), 0x18, &sx, &sy);
    vel_dir(o, dir, sx, sy);
    o->phase = (o->phase & ~3) | GS_APPROACH;
    o->aux = 40;
}
static void gunship(Obj *o)
{
    if ((o->phase & 0xBF) == GS_SHOT) { gs_shot(o); return; }
    shape(o, 0xD7, 4);
    if (en_take_hits(o) == 2) return;
    int oct = (o->phase >> 2) & 7;
    en_anim(o, m5(0x1C, 0x9447 + oct), R(0xF3), 1);      /* pose $3C / $3D / $3E, 2 x 3 frames */
    switch (o->phase & 3) {
    case GS_WAIT:
        if (!o->aux) en_face_player(o);
        o->vx = o->vy = 0;
        if (++o->aux != 60) return;
        gs_approach(o);
        /* fall through */
    case GS_APPROACH: {
        en_move_free(o);
        if (gs_cooldown(o)) return;
        gs_aim(o);
        oct = (o->phase >> 2) & 7;
        int s = -1;
        if (!child_alive(o, GS_SHOT)) {
            int i = m5(0x1C, 0x944F + oct), dir = m5(0x1C, 0x9457 + oct);
            int sx = m5(0x1C, 0x9467 + oct) << 8 | m5(0x1C, 0x945F + oct);
            int sy = m5(0x1C, 0x9477 + oct) << 8 | m5(0x1C, 0x946F + oct);
            s = spawn_child(o, GS_SHOT, px(o->x) + off_x(i), px(o->y) + off_y(i), (dir & 1) != 0);
            if (s >= 0) {
                Obj t = {0}; vel_dir(&t, dir, sx, sy);
                en_set_speed(s, t.vx, t.vy);
                o->timer = 0;
            }
        }
        if (s >= 0) return;
        if (--o->aux > 0) return;
        o->phase = (o->phase & ~3) | GS_CLIMB;
        o->vx = 0;
        o->vy = px(o->y) >= 0x40 ? -0x266 : 0x266;
        /* fall through */
    }
    case GS_CLIMB:
        gs_aim(o);
        o->vx = 0;
        en_move_free(o);
        if (abs(px(o->y) - 0x40) < 8) gs_approach(o);
        return;
    default:
        o->fate = 2;
    }
}

/* ---- $40 the BG-layer drill (0A:$A4E4) -------------------------------------
 * MM5: IRQ mode 3 (irq.asm _irq_rolling_drill): from line $90 the BG's x scroll is $78 for 46
 *      lines, then the camera's again. $78 = $E4 - (x - camera x), so the floor strip of the screen
 *      (its drill picture at x $E4) slides with the object. It moves left 1.00 px/f, its x kept on
 *      the camera's screen (wraps), sub $83 drawn as sprites; a type $01 part (sub $62, shape $59,
 *      solid, wide) sits at x + 16. Shape $A8 (contact 28, not shootable) but it tests the shots
 *      itself (EFF8) and takes MM5's damage (hp 3). Death (transform $01): BG row 3 ($0F x 4) black,
 *      a $2F multi-explosion at x + 16, the part not solid; 120 frames; then once the player's
 *      screen x < $C0: row 3 fades in from 0F 24 14 03 minus $30 / $20 / $10 / 0 (every 4 frames),
 *      hp 3, sub $83, alive again at the screen's right edge (x = camera + $E4).
 * Here: the band is a mod-written split of the stage's nametable (mm6_layer4.h): MM6's horizontal
 *      rooms hold the visible 256 px in one nametable, so x = ($E4 - screen x) & $FF shows the same
 *      strip (the columns past the right edge wrap to the window's left: MM5 shows the next screen's
 *      there). The part is a class-5 object (solid box 24 x 48: MM5's contact range minus the
 *      player's half size). Deleted when the camera leaves pages 6-8 (room 3).
 * RAM: phase = state; aux = var0 (120); timer = the fade level; vy = the band x while dead.
 * $2F: 10 explosions (itself + 9 at offsets $10-$18: one, then two every 2 frames), anim $42. */
enum { DR_ON = 1, DR_DEAD, DR_FADE, DR_PART = 0x80, DR_MULTI, DR_EXPL };
#define DR_X 0xE4
static void dr_band(Obj *o, int bx)
{
    Mm6x4Layer l = {0};
    l.screen = -1;
    l.nsplit = 2;
    l.split[0] = (Mm6x4Split){.line = 0x91, .layer = 0, .y = 0x91, .cam = 0, .x = (uint8_t)bx};
    l.split[1] = (Mm6x4Split){.line = 0x91 + 47, .layer = 0, .y = 0x91 + 47, .cam = 1};
    mm6x4_layer(o->stage, &l);
}
/* BG row 3 colours 1-3 (0A:$A574 black, $A672 row 3 minus the fade level, read from the ROM). The framework
 * owns MM5 BG colours ($0360 is checked against its own record every frame and reloaded when it
 * differs), so this goes through mm6x5_bg_row (the same weak call as Wave's mid-boss): until the
 * framework provides it, the row keeps the stage's colours (the drill's BG picture stays visible
 * while it is dead). Called every frame while dead / fading, the level's colours. */
void mm6x5_bg_row(int k, int row, const uint8_t c[3]) __attribute__((weak));
static void dr_row3(const Obj *o, int level)
{
    const uint8_t *m = en_mm5();
    if (!mm6x5_bg_row || !m) return;
    const uint8_t *row = m + 0x0Au * 0x2000u + 0x0672u + 1u;           /* 0A:$A673: colours 1-3 */
    uint8_t c[3];
    for (int i = 0; i < 3; ++i) { int v = level < 0 ? -1 : (row[i] & 0x3F) - level; c[i] = (uint8_t)(v < 0 ? 0x0F : v); }
    mm6x5_bg_row(o->stage, 3, c);
}
static void dr_part(Obj *o)
{
    first(o);
    int p = o->aux;
    W(O_INBOX + o->slot, 0);
    if (R(O_TYPE + p) != R(O_TYPE + o->slot) || (R(O_PHASE + p) & 0x80)) { o->fate = 2; return; }
    o->x = en_get_x(p) + (16 << 8);
    o->y = en_get_y(p);
    if (R(O_PHASE + p) == DR_ON) {                        /* the drill's anim nonzero: solid, shown */
        o->cls = 0x50;
        o->hitbox = (uint8_t)en_hitbox(24, 48);
        en_anim(o, 0x62, 0, 1);
    } else { o->cls = 0; o->hidden = 1; }
}
static void dr_expl(Obj *o)
{
    if (first(o)) o->hp = 0;
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    int len = en_anim_len(o, 0x42), n = en_anim_frames(o, 0x42);
    if (n > 1) len -= len / n;                            /* the last frame is MM5's id 0: gone */
    en_anim(o, 0x42, o->timer, 0);
    if (++o->timer >= len) { o->fate = 2; return; }
    if ((o->phase & 0xBF) != DR_MULTI) return;
    /* 1C:$9066: one explosion at once, then two every 2 frames, 9 in all (offsets $10-$18) */
    int c = o->hp;                                        /* spawned so far (the multi is not shootable) */
    if (c >= 9 || (o->timer != 1 && (o->timer - 1) % 2)) return;
    for (int k = o->timer == 1 ? 1 : 2; k > 0 && c < 9; --k, ++c) {
        int s = spawn_child(o, DR_EXPL, px(o->x) + off_x(0x10 + c), px(o->y) + off_y(0x10 + c), 0);
        (void)s;
    }
    o->hp = c;
}
static void drill(Obj *o)
{
    switch (o->phase & 0xBF) {
    case DR_PART: dr_part(o); return;
    case DR_MULTI: case DR_EXPL: dr_expl(o); return;
    default: break;
    }
    int cam = CAM_X;
    if ((cam >> 8) < 6 || (cam >> 8) > 8) { o->fate = 2; return; }
    if (!o->phase) {
        o->phase = DR_ON; o->right = 0;
        spawn_child(o, DR_PART, px(o->x) + 16, px(o->y), 0);
    }
    if (o->phase == DR_ON) {
        o->cls = 0x10 | 28;                               /* EFF8 + 809D: the shots hit it; contact 28 */
        o->hitbox = (uint8_t)en_hitbox(14, 44);
        o->x -= 0x100;                                    /* E90C: 1.00 px/f left */
        int rel = px(o->x) - cam;
        if (rel < 0) o->x += 256 << 8; else if (rel >= 256) o->x -= 256 << 8;
        rel = px(o->x) - cam;
        dr_band(o, DR_X - rel);
        en_anim(o, 0x83, R(0xF3), 1);
        int r = en_take_hits(o);
        if (r != 2) return;
        if (o->phase == EN5_FALL_UP) return;
        /* death transform $01, 0A:$A562 */
        o->fate = 0; o->hp = 3;
        o->phase = DR_DEAD; o->aux = 120; o->timer = 0x30; o->vy = (DR_X - rel) & 0xFF;
        dr_row3(o, -1);
        spawn_child(o, DR_MULTI, px(o->x) + 16, px(o->y), 0);
        SOUND(0x35);
    }
    o->cls = 0; o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    o->x = (int32_t)(cam + DR_X) << 8;                    /* A63C: at the screen's right edge */
    if (o->phase == DR_DEAD) {
        dr_band(o, o->vy);
        dr_row3(o, -1);
        if (o->aux && --o->aux) return;
        int x, y; en_player_pos(&x, &y);
        if (x - cam >= 0xC0) return;
        o->phase = DR_FADE;
    }
    dr_band(o, 0);                                        /* $78 = 0 */
    if (R(0xF3) & 3) { dr_row3(o, o->timer); return; }
    dr_row3(o, o->timer);
    if (o->timer >= 0x10) { o->timer -= 0x10; return; }
    o->phase = DR_ON; o->hp = 3; o->hidden = 0;           /* alive again (sub $83, shape $A8) */
}

AiFn mm6_ai5_napalm(uint8_t mm5)
{
    switch (mm5) {
    case 0x16: return hopper;
    case 0x1B: return gunner;
    case 0x21: return gunship;
    case 0x40: return drill;
    default: return NULL;
    }
}

/* once per frame while the stage is in play (stage-wide state: en_stage_ram() bytes 0-14) */
void mm6_tick5_napalm(void)
{
}
