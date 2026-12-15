/* MM3 enemies of Hard Man's stage (mm6_enemies_ai.h).
 *
 * Owner of: Pickelman Bull $12, Returning Monking $1D, Have Su Bee $1F (with
 * its beehive and bees), Wanaan $21. Numbers are from bank1C_1D_entity_ai.asm
 * (main_<name>); MM3 y_vel + = up is converted to ours (+ = down). */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

/* ---- shared helpers ------------------------------------------------------ */
static int solid_at(const Obj *o, int dx, int dy) { return en_solid(en_tile_here(o, dx, dy)); }
/* MM3 move_*_collide: x by vx; a wall at x +- hx (rows ys) stops it. 1 = wall hit */
static int move_x_walls(Obj *o, int hx, const int8_t *ys, int n)
{
    if (!o->vx) return 0;
    int32_t ox = o->x;
    o->x += o->vx;
    int edge = o->vx > 0 ? hx : -hx;
    for (int i = 0; i < n; ++i)
        if (solid_at(o, edge, ys[i])) { o->x = ox; return 1; }
    return 0;
}
/* MM3 move_vertical_gravity (our + = down): y by vy, floor probe at +foot,
 * ceiling at head (x -w, 0, +w); snaps and rests (FF.AB = +0x55) on contact,
 * else entity gravity. 1 = landed, 2 = ceiling. */
static int move_y_gravity(Obj *o, int foot, int head, int w)
{
    o->y += o->vy;
    int y = px(o->y);
    if (o->vy > 0 && (solid_at(o, -w, foot) || solid_at(o, 0, foot) || solid_at(o, w, foot))) {
        o->y = (int32_t)(((y + foot) & ~15) - foot) << 8;
        o->vy = 0x55;
        return 1;
    }
    if (o->vy < 0 && (solid_at(o, -w, head) || solid_at(o, 0, head) || solid_at(o, w, head))) {
        o->y = (int32_t)((((y + head) & ~15) + 16) - head) << 8;
        o->vy = 0x55;
        return 2;
    }
    o->vy += 0x55; if (o->vy > 0x700) o->vy = 0x700;
    return 0;
}
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int player_right(const Obj *o) { int x, y; en_player_pos(&x, &y); return x > px(o->x); }
static void no_hits(Obj *o) { W(O_INBOX + o->slot, 0); }   /* deflecting / intangible phase */
/* MM6 writes the inbox from the class the object had last frame (even class 6
 * when a shot starts inside it): take hits only if it was shootable then */
static int was_shootable(const Obj *o) { return (o->cls >> 4) == 1; }
static void hits_if(Obj *o, int vul) { if (vul) en_take_hits(o); else no_hits(o); }
static int rnd(const Obj *o) { return R(0xF3) + o->slot + (int)(o->x >> 8); }

/* ---- $12 Pickelman Bull -------------------------------------------------- */
/* Drives at 01.00 for 16/32/48/16 frames, glued to the floor (move_down_collide
 * 4 px/f, probe +28), turning at walls (+-12) and ledges; then stops 30 frames
 * jiggling x +1/-1 every 3 frames. The body ($AC) bounces shots; only the
 * rider (hitbox $C3 at y-23) can be hurt. MM6 has one hitbox per object, so
 * each frame the class is 1 (shootable) only while a player shot is level
 * with the rider, else 6. Its hflip follows each drive step (MM3 move_right_collide /
 * move_left_collide set / clear it); a ledge turn or a stop keeps the last one.
 * phase: 1 drive / 2 stop, bit 0x10 = moving right; timer = drive count,
 * aux = stop timer. */
enum { PB_DRIVE = 1, PB_STOP = 2, PB_RIGHT = 0x10 };
static int pb_drive_count(const Obj *o) { static const uint8_t k[4] = {16, 32, 48, 16}; return k[rnd(o) & 3]; }
static int pb_rider_shot(const Obj *o)
{
    int rx = px(o->x), ry = px(o->y) - 23;
    for (int s = 1; s <= 7; ++s) {
        if (!R(O_TYPE + s) || !R(O_CLASS + s)) continue;
        int sx = px(en_get_x(s)), sy = px(en_get_y(s));
        if (abs(sy - ry) < 12 && abs(sx - rx) < 48) return 1;
    }
    return 0;
}
static void pickelman_bull(Obj *o)
{
    if (!(o->phase & 3)) {
        o->phase = PB_DRIVE | (player_right(o) ? PB_RIGHT : 0);
        o->timer = pb_drive_count(o); o->aux = 30;
    }
    int vul = was_shootable(o);
    o->hitbox = (uint8_t)en_hitbox(30, 66);               /* body + the rider above it */
    o->cls = (pb_rider_shot(o) ? 0x10 : 0x60) | o->kd->contact;
    en_anim(o, 0x31, R(0xF3), 1);
    int right = (o->phase & PB_RIGHT) != 0;
    if ((o->phase & 3) == PB_STOP) {
        if (--o->aux <= 0) {
            o->aux = 30; o->timer = pb_drive_count(o);
            o->phase = PB_DRIVE | (o->phase & PB_RIGHT);
        } else {
            int k = 29 - o->aux;
            if (k % 3 == 0) o->x += ((k / 3) & 1) ? -0x100 : 0x100;
        }
    } else if (--o->timer <= 0) {
        o->phase = PB_STOP | (o->phase & PB_RIGHT);
    } else {
        /* move_down_collide (probe +28, x -11/0/11), then the floor ahead */
        o->y += 0x400;
        int y = px(o->y);
        int l = solid_at(o, -11, 28), c = solid_at(o, 0, 28), r = solid_at(o, 11, 28);
        if (l || c || r) o->y = (int32_t)(((y + 28) & ~15) - 28) << 8;
        int turn = !(right ? r : l);
        if (!turn) {
            static const int8_t k_wall[5] = {-27, -11, 0, 16, 27};
            o->vx = right ? 0x100 : -0x100;
            o->right = right;
            turn = move_x_walls(o, 12, k_wall, 5);
            o->vx = 0;
        }
        if (turn) o->phase ^= PB_RIGHT;
    }
    hits_if(o, vul);
}

/* ---- $1D Returning Monking ----------------------------------------------- */
/* Stands 30 frames, jumps (09.3C up) to the ceiling and hangs (anim $44) until
 * |dx| < 40, drops, then hops toward the player (06.BB, x 01.B3, walls +-20).
 * Once, when its hp is exactly 4, it jumps back to the ceiling, hangs 90
 * frames and drops again. Terrain: floor +16, ceiling -24 (probes $15/$16).
 * MM3 sets the hflip only at spawn (face_player later turns its movement,
 * not its sprite). phase: state | 0x10 moving right | 0x20 dropped (var1) |
 * 0x40 retreated (var2); aux = current anim id; timer = waits. */
enum { MK_INIT, MK_JUMP, MK_GROUND, MK_RETREAT, MK_RIGHT = 0x10, MK_ATK = 0x20, MK_RET = 0x40 };
static int mk_move_y(Obj *o) { return move_y_gravity(o, 16, -24, 7); }
static void monking(Obj *o)
{
    int st = o->phase & 0x0F, fl = o->phase & 0xF0;
    if (st == MK_INIT) {
        st = MK_JUMP; o->vy = -0x93C; o->timer = 30; o->aux = 0x43;
        en_face_player(o);
        fl = o->right ? MK_RIGHT : 0;
    }
    switch (st) {
    case MK_JUMP:
        if (o->timer) { --o->timer; break; }
        if (o->aux != 0x44 && !(fl & MK_ATK)) {
            o->aux = 0x45;
            if (mk_move_y(o)) o->aux = 0x44;
            break;
        }
        if (o->aux != 0x45) {
            if (dx_player(o) >= 40) break;
            o->aux = 0x45; fl |= MK_ATK;
        }
        if (mk_move_y(o) != 1) break;
        o->aux = 0x43; st = MK_GROUND;
        /* fall through */
    case MK_GROUND: {
        if (!(fl & MK_RET) && o->hp == 4) {
            st = MK_RETREAT; o->vy = -0x93C; fl |= MK_RET;
            break;
        }
        static const int8_t k_wall[3] = {-11, 0, 11};
        o->vx = (fl & MK_RIGHT) ? 0x1B3 : -0x1B3;
        move_x_walls(o, 20, k_wall, 3);
        o->vx = 0;
        if (o->aux == 0x43) { o->aux = 0x46; break; }
        if (mk_move_y(o) == 1) {
            o->vy = -0x6BB; o->aux = 0x43;
            fl = (fl & ~MK_RIGHT) | (player_right(o) ? MK_RIGHT : 0);
        }
        break;
    }
    case MK_RETREAT:
        if (o->aux != 0x44) {
            o->aux = 0x45;
            if (!mk_move_y(o)) break;
            o->aux = 0x44; o->timer = 90;
        }
        if (--o->timer <= 0) { st = MK_GROUND; o->vy = 0x55; o->aux = 0x45; }
        break;
    }
    o->phase = st | fl;
    o->cls = 0x10 | o->kd->contact;
    if (o->aux == 0x43) en_anim_hold(o, 0x43, st == MK_JUMP ? (R(0xF3) / 5) & 1 : 1);
    else en_anim(o, o->aux, R(0xF3), 1);
    en_take_hits(o);
}

/* ---- $1F Have Su Bee ----------------------------------------------------- */
/* Invisible until |dx| < 40; then appears 80 px further in its facing, turns
 * to the player and flies at 4.00 until 80 px past him; hovers 48 frames
 * (00.80 up for 30 frames if moving right, else down; then reversed), facing
 * him; drops a beehive (anim $3A) and flies on at 4.00. The hive falls at
 * 04.50 and bursts on the floor into 5 bees (chibee set 2: 16 directions,
 * ~1.2 px/f, turning one step toward the player every 8 frames). phase: state
 * | 0x10 moving right (MM3 ent_facing; Obj.right is the sprite flip). */
enum { SB_INIT, SB_WAIT, SB_FLY, SB_HOVER, SB_AWAY, SB_RIGHT = 0x10, SB_HIVE = 0x80, SB_BEE, SB_BOOM };
static int bee_dir(const Obj *o)
{
    /* calc_direction_to_player: 16 directions, 0 = up, clockwise */
    static const uint8_t k_dir[8][3] = {{4, 5, 6}, {8, 7, 6}, {12, 11, 10}, {8, 9, 10},
                                        {4, 3, 2}, {0, 1, 2}, {12, 13, 14}, {0, 15, 14}};
    int x, y;
    en_player_pos(&x, &y);
    int dy = y - px(o->y), dx = x - px(o->x), q = 0;
    if (dy < 0) { dy = -dy; q = 4; }
    if (dx < 0) { dx = -dx; q += 2; }
    int big = dx, small = dy;
    if (dx < dy) { big = dy; small = dx; ++q; }
    int sub = (big >> 2) >= small ? 0 : ((big >> 2) << 1) >= small ? 1 : 2;
    return k_dir[q][sub];
}
static void su_bee_bee(Obj *o)
{
    static const int16_t k_vy[16] = {-0x133, -0x11B, -0xD9, -0x75, 0, 0x75, 0xD9, 0x11B,
                                     0x133, 0x11B, 0xD9, 0x75, 0, -0x75, -0xD9, -0x11B};
    o->cls = 0x10 | 3; o->hitbox = (uint8_t)en_hitbox(22, 20);
    if (!o->timer) {
        /* track_direction_to_player: one step toward the target */
        int d = o->aux & 15, t = bee_dir(o);
        int diff = (((d + 8) & 15) - t) & 15;
        diff -= 8;
        if (diff > 0) d = (d - 1) & 15; else if (diff < 0) d = (d + 1) & 15;
        o->aux = d;
        o->vy = k_vy[d]; o->vx = k_vy[(d + 4) & 15];    /* x table = y table rotated */
        o->right = d >= 2 && d <= 7;
        o->timer = 8;
    }
    --o->timer;
    en_move_free(o);
    en_anim(o, 0x41, R(0xF3), 1);
    en_take_hits(o);
}
static void su_bee_hive(Obj *o)
{
    if (o->phase == SB_BOOM) {
        o->cls = 0; no_hits(o);
        int t = o->timer++;
        en_anim(o, 0x71, t, 0);
        if (t >= en_anim_len(o, 0x71)) o->fate = 2;
        return;
    }
    o->cls = 0x60 | 2; o->hitbox = (uint8_t)en_hitbox(38, 20);   /* $CF, buster damage 0 */
    en_anim_hold(o, 0x35, 0);
    no_hits(o);
    o->y += 0x450;
    int y = px(o->y);
    if (!(solid_at(o, -7, 8) || solid_at(o, 7, 8))) return;
    o->y = (int32_t)(((y + 8) & ~15) - 8) << 8;
    static const int8_t k_off[5][2] = {{-24, -24}, {-24, 24}, {1, 1}, {24, -24}, {24, 24}};
    for (int i = 0; i < 5; ++i) {
        int s = en_spawn(o->stage, 0x1F, px(o->x) + k_off[i][0], px(o->y) + k_off[i][1], 0);
        if (s < 0) break;
        en_set_speed(s, 0, 0x133);                        /* first 8 frames: down at 01.33 */
        W(O_PHASE + s, SB_BEE); W(O_AUX + s, o->right ? 1 : 2); W(O_TIMER + s, 8); W(O_HP + s, 1);
    }
    o->phase = SB_BOOM; o->timer = 0; o->cls = 0;
    en_anim(o, 0x71, 0, 0);
}
static void have_su_bee(Obj *o)
{
    if (o->phase == SB_BEE) { su_bee_bee(o); return; }
    if (o->phase >= SB_HIVE) { su_bee_hive(o); return; }
    int st = o->phase & 0x0F, dir = (o->phase & SB_RIGHT) != 0, vul = was_shootable(o) && st != SB_INIT && st != SB_WAIT;
    o->cls = 0x10 | o->kd->contact;
    switch (st) {
    case SB_INIT:
        dir = player_right(o); st = SB_WAIT;
        /* fall through */
    case SB_WAIT:
        o->hidden = 1; o->cls = 0;
        if (dx_player(o) >= 40) break;
        o->x += dir ? 80 << 8 : -(80 << 8);
        dir = player_right(o);
        o->timer = 30; o->aux = 48; o->hidden = 0; o->cls = 0x10 | o->kd->contact;
        st = SB_FLY;
        break;
    case SB_FLY:
    case SB_AWAY:
        o->right = dir;
        o->x += dir ? 0x400 : -0x400;
        if (st == SB_FLY && dx_player(o) >= 80) { st = SB_HOVER; o->right = !dir; }
        break;
    case SB_HOVER:
        if (--o->aux <= 0) {
            dir = !dir; st = SB_AWAY;
            int s = en_spawn(o->stage, 0x1F, px(o->x), px(o->y) + 24, dir);
            if (s >= 0) { W(O_PHASE + s, SB_HIVE); W(O_HP + s, 1); }
            break;
        }
        o->y += dir ? -0x80 : 0x80;
        if (--o->timer <= 0) { o->timer = 60; dir = !dir; }
        break;
    }
    o->phase = st | (dir ? SB_RIGHT : 0);
    en_anim(o, st == SB_AWAY ? 0x3A : 0x3F, R(0xF3), 1);
    hits_if(o, vul);
}

/* ---- $21 Wanaan ---------------------------------------------------------- */
/* Behind the BG and invisible; when the player is within 24 px on both axes,
 * after 33 frames it appears (hitbox $A3: shots bounce, never hurt), rises
 * 3 px/f for 6 frames (jaws open), snaps shut and sinks 2 px/f for 16 frames,
 * then goes back to its start, invisible. The start y is kept in vx. */
enum { WN_WAIT, WN_DELAY, WN_RISE, WN_SINK };
static void wanaan(Obj *o)
{
    W(O_FLAGS + o->slot, R(O_FLAGS + o->slot) | 0x20);   /* behind the BG (flags $B4) */
    o->right = 0;
    no_hits(o);
    int x, y;
    en_player_pos(&x, &y);
    switch (o->phase) {
    case WN_WAIT:
        if (abs(y - px(o->y)) < 24 && abs(x - px(o->x)) < 24) {
            o->phase = WN_DELAY; o->timer = 33; o->aux = 6; o->vx = px(o->y);
        }
        break;
    case WN_DELAY:
        if (--o->timer > 0) break;
        o->phase = WN_RISE;
        /* fall through */
    case WN_RISE:
        o->y -= 3 << 8;
        if (--o->aux <= 0) { o->phase = WN_SINK; o->aux = 16; }
        break;
    case WN_SINK:
        o->y += 2 << 8;
        if (--o->aux <= 0) { o->phase = WN_WAIT; o->y = (int32_t)o->vx << 8; o->vx = 0; }
        break;
    }
    int out = o->phase == WN_RISE || o->phase == WN_SINK;
    o->hidden = !out;
    o->cls = out ? 0x60 | o->kd->contact : 0;
    en_anim_hold(o, 0x42, o->phase == WN_SINK ? 1 : 0);
}

AiFn mm6_ai3_hard(uint8_t mm3)
{
    switch (mm3) {
    case 0x12: return pickelman_bull;
    case 0x1D: return monking;
    case 0x1F: return have_su_bee;
    case 0x21: return wanaan;
    default: return NULL;
    }
}
void mm6_tick3_hard(void) {}
