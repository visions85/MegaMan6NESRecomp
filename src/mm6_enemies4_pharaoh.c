/* MM4 enemies of Pharaoh Man's stage (mm6_enemies_ai.h; owners of shared types:
 * tools/crossover/enemies/MM6_OBJECT_NOTES.md). This file owns $10 (also Drill,
 * Dust) and $8E (also Drill, Skull), and Pharaoh's own $12, $15, $33, $9A.
 * Children are spawned as the parent's type and told apart by phase ($80+).
 * Reference: Met ($50) in mm6_enemies4_drill.c.
 *
 * pharaoh_quicksand (fixed L_F1C4): MM4's $C0 cells are not solid; a player whose
 * falling foot probe meets one "lands" (can walk and jump) but sinks (yvel FF.DE,
 * 0.13 px/f) and walks 0.50 px/f slower, drawn behind the BG. The stage step made
 * the cells solid (MM6 wall, type 1) for everything else (enemies, items); for the
 * player three hooks in MM6's player physics (bank $38, 86CE) make them quicksand:
 * - 38:887E (mm6.mm4.quicksand-land), the landing dispatcher (A = the tile type the
 *   probe at $4D/$4F, $4E met): a wall that is MM4 $C0 does not snap him to its top;
 *   falling (EE >= 0): once a frame he is grounded ($AD), sinks 0.13 px/f (the
 *   frame's move undone after the first frame in the sand; the 1 px 38:87FE adds to
 *   grounded players taken back) and his walk is slowed by 0.50 px/f; rising: no
 *   ceiling. His sprites below the sand line go behind the BG by MM4's split
 *   line $B8 (mm6_crossover4.c on_split), per sprite as MM4.
 * - 38:8A96 (mm6.mm4.quicksand-wall), the side probes: such a cell is air.
 * - 38:8E62 (mm6.mm4.quicksand-crush): the death MM6's crush check (38:8805, the
 *   point 4-5 px above his y inside a solid cell) jumps to is skipped when that point
 *   is quicksand (MM4 has no crush there; he dies by sinking below the screen).
 * Stage RAM: 2 = $F3 of the last sink frame, 3 = 1 once a sink frame happened. */
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mod_function_hooks.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#define PHARAOH_STAGE 19

/* ---- shared helpers ------------------------------------------------------ */
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int anim_tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static void behind_bg(const Obj *o) { W(O_FLAGS + o->slot, R(O_FLAGS + o->slot) | 0x20); }
/* a simple frame-counter RNG bit, mixed with the slot and the player's x */

int mm6_weapons_mm4_damage(int mm4_type, uint8_t shot);
/* en_take_hits for a child spawned as its parent's kind: MM4 damage of `type`,
 * buster damage `buster` per power unit (3A:8097, no invulnerability) */
static int hits_as(Obj *o, int type, int buster)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return 0;
    if ((R(O_CLASS + o->slot) >> 4) == 6) return 0;
    int w = v >> 4, dmg = w == 1 ? buster * (v & 0x0F) : (v & 0x0F), d4;
    if (v == 0x14) dmg = 2 * (buster ? buster : 1);
    else if (w == 0xE && (d4 = mm6_weapons_mm4_damage(type, v)) >= 0) dmg = d4 >= 0x80 ? 0 : d4;
    if (!dmg || (w == 1 && !buster)) return 0;
    o->flash = 1; SOUND(0x35);
    o->hp -= dmg;
    if (o->hp <= 0) { o->hp = 0; o->fate = 1; return 2; }
    return 1;
}
/* entity_distance_calc (fixed $F71E): the 16-way direction to the player (0 up,
 * 4 right, 8 down, 12 left) from the 8-bit distances (major/4, major/2 vs minor) */
static int dist16(const Obj *o)
{
    static const uint8_t k_oct[32] = {4, 5, 6, 4, 8, 7, 6, 4, 12, 11, 10, 4, 8, 9, 10, 4,
                                      4, 3, 2, 4, 0, 1, 2, 4, 12, 13, 14, 4, 0, 15, 14, 4};
    int x, y, f = 0; en_player_pos(&x, &y);
    int dy = y - px(o->y), dx = x - px(o->x);
    if (dy < 0) { dy = -dy; f |= 4; }
    if (dx < 0) { dx = -dx; f |= 2; }
    if (dx > 255) dx = 255;
    if (dy > 255) dy = 255;
    int maj = dx, mn = dy;
    if (dx < dy) { maj = dy; mn = dx; f |= 1; }
    int sub = (maj >> 2) >= mn ? 0 : ((maj >> 2) << 1) >= mn ? 1 : 2;
    return k_oct[f * 4 + sub];
}
/* entity_track_player ($F7A6): the angle turns one step toward dist16 */
static int track16(const Obj *o, int angle)
{
    int v = ((angle + 8) - dist16(o)) & 15;
    return v == 8 ? angle : v > 8 ? (angle - 1) & 15 : (angle + 1) & 15;
}
/* $F796: the direction byte of an angle (1 right, 2 left, 4 down, 8 up) */
static const uint8_t k_dir16[16] = {8, 9, 9, 9, 1, 5, 5, 5, 4, 6, 6, 6, 2, 10, 10, 10};
/* speeds from a direction byte and magnitudes (entity_facing_dispatch / vert_dispatch_raw) */
static void dir_speed(Obj *o, int dir, int mx, int my)
{
    o->vx = dir & 1 ? mx : dir & 2 ? -mx : 0;
    o->vy = dir & 4 ? my : dir & 8 ? -my : 0;
    if (dir & 3) o->right = dir & 1;
}
/* the player's box against ours (entity_same_screen: |dx| < cx, |dy| < cy) */
static int touches(const Obj *o, int cx, int cy)
{
    int x, y; en_player_pos(&x, &y);
    return abs(x - px(o->x)) < cx && abs(y - px(o->y)) < cy;
}

/* ---- $10 walker -> homing flier (3A:$9000) ---------------------------------
 * WALK (sub $01): raw 1.00 px/f in the spawn facing for 24/48/64 frames ($90A2),
 * no gravity. CHASE: launches a rising part $11 (sub $04, (0, -16), 2 px/f up,
 * hp 1, contact 4), then every 8th frame turns one 1/16 step toward the player
 * (the angle starts up) with the speeds $90AA-$90E9; sub $02 heading up, else $03.
 * Shape $C0: contact 4, shootable, hp 2. */
enum { HZ_INIT, HZ_WALK, HZ_CHASE, HZ_RISER = 0x80 };
static const uint16_t k_home_x[16] = {0x000, 0x080, 0x0B5, 0x0DC, 0x100, 0x0DC, 0x0B5, 0x080,
                                      0x000, 0x080, 0x0B5, 0x0DC, 0x100, 0x0C0, 0x0B5, 0x080};
static const uint16_t k_home_y[16] = {0x133, 0x108, 0x0DA, 0x099, 0x000, 0x066, 0x091, 0x0B0,
                                      0x0CC, 0x0B0, 0x091, 0x066, 0x000, 0x099, 0x0DA, 0x108};
static void homer_aim(Obj *o)
{
    o->aux = track16(o, o->aux);
    dir_speed(o, k_dir16[o->aux], k_home_x[o->aux], k_home_y[o->aux]);
}
static void homer(Obj *o)
{
    o->cls = 0x10 | 4;
    if (o->phase == HZ_RISER) {
        if (!o->aux) { o->aux = 1; o->hp = 1; }
        o->hitbox = (uint8_t)en_hitbox(10, 10);           /* shape $CF */
        en_anim(o, 0x04, o->timer++ & 0xFF, 1);
        o->y -= 0x200;
        en_take_hits(o);
        return;
    }
    switch (o->phase) {
    case HZ_INIT:
        en_face_player(o);                                /* entity_set_facing at spawn */
        o->phase = HZ_WALK; o->timer = 0;
        /* fall through */
    case HZ_WALK: {
        static const uint8_t k_walk[8] = {24, 48, 64, 48, 24, 48, 64, 24};
        if (!o->timer) o->timer = k_walk[en_rng4_mix(0, 2, 0) & 7];   /* $E4 = $E4 + $E6 */
        en_anim(o, 0x01, R(0xF3), 1);
        o->x += o->right ? 0x100 : -0x100;
        if (--o->timer) break;
        o->phase = HZ_CHASE; o->aux = 0;
        homer_aim(o);
        int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) - 16, o->right);
        if (s >= 0) W(O_PHASE + s, HZ_RISER);
        break;
    }
    case HZ_CHASE:
        en_move_free(o);
        o->timer = (o->timer + 1) & 0xFF;
        if (!(o->timer & 7)) homer_aim(o);
        en_anim(o, o->vy < 0 ? 0x02 : 0x03, R(0xF3), 1);
        break;
    }
    en_take_hits(o);
}

/* ---- $8E ceiling bat (3B:$AFEC) ---------------------------------------------
 * HIDE (sub $69, shape $80: contact 3, shots bounce) 60 or 180 frames; EMERGE (sub
 * $6A, shootable) 12 frames; FLY (sub $6B): every 121 frames aims at the player
 * (dist16, $B0B1/$B0B5: 0.5 px/f in all), raw; touching the player -> RETREAT: up
 * 2 px/f until probe v$3A (y-12) meets the ceiling, then BURROW (sub $6C) 12 frames
 * -> HIDE. hp 2. */
enum { BAT_HIDE, BAT_EMERGE, BAT_FLY, BAT_RETREAT, BAT_BURROW };
static void bat(Obj *o)
{
    static const uint8_t k_sp[16] = {0x00, 0x40, 0x5A, 0x6E, 0x80, 0x6E, 0x5A, 0x40, 0x00, 0x40, 0x5A, 0x6E, 0x80, 0x6E, 0x5A, 0x40};
    o->cls = 0x10 | 3;
    switch (o->phase) {
    case BAT_HIDE:
        o->cls = 0x60 | 3;
        en_anim_hold(o, 0x69, 0);
        if (!o->timer) { o->timer = (uint8_t)(en_rng4(2) - en_rng4(1)) & 1 ? 180 : 60; break; }   /* ($E6 - $E5) & 1 */
        if (--o->timer) break;
        o->phase = BAT_EMERGE; o->aux = 0; o->cls = 0x10 | 3;
        break;
    case BAT_EMERGE:
        en_anim(o, 0x6A, o->aux, 0);
        if (++o->aux >= 2 * anim_tick(o, 0x6A)) { o->phase = BAT_FLY; o->timer = 0; o->aux = 0; }
        break;
    case BAT_FLY:
        en_anim(o, 0x6B, o->aux++ & 0xFF, 1);
        if (!o->timer) {
            int d = dist16(o);
            dir_speed(o, k_dir16[d], k_sp[d], k_sp[(d + 4) & 15]);
            o->timer = 0x79;
        }
        o->timer--;
        en_move_free(o);
        if (touches(o, 16, 20)) { o->phase = BAT_RETREAT; o->vy = -0x200; }
        break;
    case BAT_RETREAT:                                     /* entity_move_up, probe $3A */
        en_anim(o, 0x6B, o->aux++ & 0xFF, 1);
        o->y -= 0x200;
        if (en_solid(en_tile_here(o, 0, -12))) {
            int top = px(o->y) - 12;
            o->y = (int32_t)(((top & ~15) + 16) + 12) << 8;
            o->phase = BAT_BURROW; o->aux = 0; o->vx = o->vy = 0;
        }
        break;
    case BAT_BURROW:
        en_anim(o, 0x6C, o->aux, 0);
        if (++o->aux >= 2 * anim_tick(o, 0x6C)) { o->phase = BAT_HIDE; o->timer = 0; o->cls = 0x60 | 3; }
        break;
    }
    en_take_hits(o);
}

/* ---- $12 sand block (3A:$90ED) -----------------------------------------------
 * A solid platform (class 5), no damage, cannot be hurt. IDLE (sub $05, 4 x 31
 * frames): at frame 93 of each loop two sand jets $39 (sub $18, contact 1, 2 px/f,
 * from (-16, +2) left and (+16, +2) right). Stood on -> PRESS 14 frames: 6 px down
 * (sub $08), 7 px up (sub $06; at the turn a puff, $80 sub $07, at (0, +16)). RELEASE: falls (probe v$13: y+20, x -11/0/11); on the ground slides right
 * 0.797 px/f (h$14: x+12, rows -11/0/11) carrying the rider; a wall -> debris (sub
 * $62, 15 frames). */
enum { SB_IDLE, SB_PRESS, SB_SLIDE, SB_DEBRIS, SB_JET = 0x80, SB_PUFF };
static void sand_block(Obj *o)
{
    static const int8_t k_x3[3] = {-11, 0, 11};
    if (o->phase == SB_JET) {
        o->cls = 0xD0 | 1; o->hitbox = (uint8_t)en_hitbox(10, 10);
        en_anim_hold(o, 0x18, 0);
        en_move_free(o);
        W(O_INBOX + o->slot, 0);
        return;
    }
    if (o->phase == SB_PUFF) {                            /* harmless, then gone */
        o->cls = 0; W(O_INBOX + o->slot, 0);
        en_anim(o, 0x07, o->timer, 0);
        if (++o->timer >= en_anim_len(o, 0x07)) o->fate = 2;
        return;
    }
    int x, y; en_player_pos(&x, &y);
    int rider = R(O_INBOX + o->slot) == 0x20 && y < px(o->y);
    W(O_INBOX + o->slot, 0);
    int32_t x0 = o->x, y0 = o->y;
    o->cls = 0x50; o->hitbox = (uint8_t)en_hitbox(24, 22);
    switch (o->phase) {
    case SB_IDLE:
        en_anim(o, 0x05, o->aux, 1);
        if (o->aux == 3 * anim_tick(o, 0x05)) {
            for (int i = 0; i < 2; ++i) {
                int s = en_spawn(o->stage, o->kd->type, px(o->x) + (i ? 16 : -16), px(o->y) + 2, i);
                if (s < 0) break;
                W(O_PHASE + s, SB_JET); en_set_speed(s, i ? 0x200 : -0x200, 0);
            }
        }
        if (++o->aux >= en_anim_len(o, 0x05)) o->aux = 0;
        if (rider) { o->phase = SB_PRESS; o->timer = 14; }
        break;
    case SB_PRESS:
        if (--o->timer <= 0) { o->phase = SB_SLIDE; o->vx = 0xCC; o->vy = 0x100; en_anim_hold(o, 0x06, 0); break; }
        if (o->timer == 8 && en_anim_frames(o, 0x07)) {   /* L_9138: the puff */
            int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) + 16, 0);
            if (s >= 0) W(O_PHASE + s, SB_PUFF);
        }
        if (o->timer < 8) { o->y -= 0x100; en_anim_hold(o, 0x06, 0); }
        else { o->y += 0x100; en_anim_hold(o, 0x08, 0); }
        break;
    case SB_SLIDE: {
        static const int8_t k_rows[3] = {-11, 0, 11};
        en_anim_hold(o, 0x06, 0);
        if (!en_fall4(o, 20, 4, k_x3, 3)) break;
        o->vx = 0xCC;
        if (en_walk4(o, 12, k_rows, 3)) { o->phase = SB_DEBRIS; o->timer = 0; }
        break;
    }
    case SB_DEBRIS:
        o->cls = 0;
        en_anim(o, 0x62, o->timer, 0);
        if (++o->timer >= 5 * anim_tick(o, 0x62)) o->fate = 2;
        return;
    }
    if (rider && (o->x != x0 || o->y != y0)) {            /* carry him (as MM6's jet platform) */
        int32_t nx = en_get_x(0) + (o->x - x0), ny = en_get_y(0) + (o->y - y0);
        W(O_XPAGE, (uint8_t)(nx >> 16)); W(O_X, (uint8_t)(nx >> 8)); W(O_XSUB, (uint8_t)nx);
        W(O_YPAGE, (uint8_t)(ny >> 16)); W(O_Y, (uint8_t)(ny >> 8)); W(O_YSUB, (uint8_t)ny);
    }
}

/* ---- $15 sand creature spawner (3A:$93AF) and $14 (3A:$942B) ----------------
 * The spawner is invisible: a creature at once, then each time its 16-bit timer
 * ($022C) falls below $0100 (301 frames). Creature (behind the BG, hp 4, contact 4):
 * RISE from y $D8 at 1 px/f (shape $95: shots bounce); above y $B0 -> DRIFT toward
 * the player at 1 or 2 px/f for 120/80/48/80 frames (shape $D5, shootable; probe
 * h$14, sub $14) -> SINK at 1 px/f (shape $95), gone below y $D0. Rising and sinking
 * it throws up three sand splashes ($80 sub $48, L_949B: one every 9 frames, at y
 * $C0 - 4 / $14 / 8, x -6 / 0 / +6). aux = 1 | splashes left << 1 | interval << 3. */
enum { SC_WAIT, SC_RISE = 0x80, SC_DRIFT, SC_SINK, SC_SPLASH };
static void sc_emit(Obj *o)
{
    static const uint8_t k_h[3] = {0x04, 0x14, 0x08};
    static const int8_t k_dx[3] = {-6, 0, 6};
    int left = o->aux >> 1 & 3, iv = o->aux >> 3;
    if (!left) return;
    if (iv) { o->aux = (o->aux & 7) | (iv - 1) << 3; return; }
    --left;
    o->aux = 1 | left << 1 | 8 << 3;
    if (!en_anim_frames(o, 0x48)) return;
    int s = en_spawn(o->stage, o->kd->type, px(o->x) + k_dx[left], 0xC0 - k_h[left], 0);
    if (s >= 0) W(O_PHASE + s, SC_SPLASH);
}
static void sand_creature(Obj *o)
{
    static const int8_t k_rows[3] = {-11, 0, 11};
    if (o->phase == SC_WAIT) {                            /* the spawner: timer lo, aux hi */
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        if (o->aux) {
            int t = (o->aux << 8 | o->timer) - 1;
            o->timer = t & 0xFF; o->aux = t >> 8;
            if (o->aux) return;
        }
        int s = en_spawn(o->stage, o->kd->type, px(o->x), 0xD8, 0);
        if (s >= 0) { W(O_PHASE + s, SC_RISE); en_set_speed(s, (en_rng4_mix(3, 0, -1) & 1) ? 0x200 : 0x100, -0x100);   /* ($E7 + $E4) & 1 */ }
        o->aux = 0x02; o->timer = 0x2C;
        return;
    }
    if (o->phase == SC_SPLASH) {                          /* $80 sub $48: harmless, then gone */
        o->cls = 0; W(O_INBOX + o->slot, 0);
        en_anim(o, 0x48, o->timer, 0);
        if (++o->timer >= en_anim_len(o, 0x48)) o->fate = 2;
        return;
    }
    behind_bg(o);
    if (!o->aux) { o->aux = 1 | 3 << 1; o->hp = 4; }
    o->hitbox = (uint8_t)en_hitbox(20, 36);
    en_anim(o, o->phase == SC_DRIFT && en_anim_frames(o, 0x14) ? 0x14 : 0x15, R(0xF3), 1);
    switch (o->phase) {
    case SC_RISE:
        o->cls = 0x60 | 4;
        sc_emit(o);
        o->y -= 0x100;
        if (px(o->y) >= 0xB0) break;
        o->phase = SC_DRIFT;
        en_face_player(o);
        {
            static const uint8_t k_t[4] = {120, 80, 48, 80};
            o->timer = k_t[en_rng4_mix(2, 0, -1) & 3];        /* ($E6 + $E4) & 3 */
        }
        o->vx = o->right ? abs(o->vx) : -abs(o->vx);
        /* fall through */
    case SC_DRIFT:
        o->cls = 0x10 | 4;
        if (en_walk4(o, 12, k_rows, 3) || --o->timer <= 0) { o->phase = SC_SINK; o->cls = 0x60 | 4; o->aux = 1 | 3 << 1; }
        break;
    case SC_SINK:
        o->cls = 0x60 | 4;
        sc_emit(o);
        o->y += 0x100;
        if (px(o->y) >= 0xD0) { o->fate = 2; W(O_INBOX + o->slot, 0); return; }
        break;
    }
    hits_as(o, 0x14, 1);
}

/* ---- $33 bomber (3A:$9CA2) --------------------------------------------------
 * Faces the player; 2.50 px/f left or 4.00 px/f right; U-turns within 16 px of the
 * screen edges, twice at most. After 40 frames, runs of 1-3 bombs ($9D5B), one at
 * once then one every 14 (left) / 8 (right) frames, 60 frames between runs. Bomb $34
 * (sub $57, contact 2, shots pass) from y+12 falls 2 px/f through everything.
 * hp 1, contact 4. Bomb counter / u-turns in aux, drop interval in vy. */
enum { BM_INIT, BM_FLY, BM_BOMB = 0x80 };
static void bomber(Obj *o)
{
    if (o->phase == BM_BOMB) {
        o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(10, 10);
        en_anim_hold(o, 0x57, 0);
        o->y += 0x200;
        W(O_INBOX + o->slot, 0);
        return;
    }
    o->cls = 0x10 | 4;
    en_anim(o, 0x56, R(0xF3), 1);
    if (o->phase == BM_INIT) { en_face_player(o); o->timer = 40; o->aux = 0; o->vy = 0; o->phase = BM_FLY; }
    o->x += o->right ? 0x400 : -0x280;
    int sx = (px(o->x) - CAM_X) & 0xFF, turns = o->aux & 3;
    if (((!o->right && sx < 0x10) || (o->right && sx >= 0xF0)) && turns < 2) {
        o->aux = (o->aux & ~3) | (turns + 1);
        o->right = !o->right;
    }
    int drop = 0;
    if (o->timer) {
        if (!--o->timer) {
            static const uint8_t k_run[8] = {1, 2, 1, 3, 1, 2, 3, 1};
            o->aux = (o->aux & 3) | k_run[en_rng4_mix(2, 1, 2) & 7] << 2;   /* $E6 = $E6 + $E5 */
            drop = 1;
        }
    } else if (!--o->vy) drop = 1;
    if (drop) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) + 12, o->right);
        if (s >= 0) W(O_PHASE + s, BM_BOMB);
        o->vy = o->right ? 8 : 14;
        int left = (o->aux >> 2) - 1;
        o->aux = (o->aux & 3) | left << 2;
        if (left <= 0) o->timer = 60;
    }
    en_take_hits(o);
}

/* ---- $9A buried gun (3B:$B198) ------------------------------------------------
 * Dormant (inert: not drawn, no contact) until the player is within 128 px; opens
 * (anim $98, 39 phases x 3 frames, shape $D5: contact 6, shootable, hp 6), from
 * phase 6 faces him; phase $15: one heavy shot $9B (sub $99, contact 2, shots
 * pass) from (-+4, -8), x/y by dist16 >> 1 ($B27D-$B29C; y only toward his
 * vertical side); phase $1F holds 64 frames; phase $26 closes: dormant, 30 frames
 * of rest. Anim time in timer, pause in aux. */
enum { GUN_DORMANT, GUN_OPEN, GUN_ATTACK, GUN_SHOT = 0x80 };
static void gun(Obj *o)
{
    if (o->phase == GUN_SHOT) {
        o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(12, 12);
        en_anim(o, 0x99, R(0xF3), 1);
        en_move_free(o);
        W(O_INBOX + o->slot, 0);
        return;
    }
    const int d = 3;
    if (o->phase == GUN_DORMANT) {
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        if (o->timer) { o->timer--; return; }
        if (dx_player(o) >= 0x80) return;
        o->phase = GUN_OPEN; o->timer = 0; o->aux = 0;
    }
    o->cls = 0x10 | 6; o->hitbox = (uint8_t)en_hitbox(20, 36);
    if (o->phase == GUN_ATTACK) en_face_player(o);
    int t = o->timer;
    en_anim(o, 0x98, t, 0);
    if (o->phase == GUN_OPEN) {
        if (t / d >= 6) o->phase = GUN_ATTACK;
        o->timer++;
        en_take_hits(o);
        return;
    }
    if (o->aux) {                                         /* the phase $1F pause */
        if (--o->aux) { en_take_hits(o); return; }
        o->timer = 0x20 * d;
        en_take_hits(o);
        return;
    }
    if (t % d == 0) {
        int ph = t / d;
        if (ph == 0x15) {
            static const uint16_t k_vx[8] = {0x16A, 0x16A, 0x16A, 0x1D9, 0x200, 0x1D9, 0x16A, 0x16A};
            static const uint16_t k_vy[8] = {0x16A, 0x16A, 0x16A, 0x0C3, 0x000, 0x0C3, 0x16A, 0x16A};
            int dd = dist16(o), c = dd >> 1, v = k_dir16[dd] & 0x0C;
            int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 4 : -4), px(o->y) - 8, o->right);
            if (s >= 0) {
                W(O_PHASE + s, GUN_SHOT);
                en_set_speed(s, o->right ? k_vx[c] : -k_vx[c], v & 4 ? k_vy[c] : v & 8 ? -k_vy[c] : 0);
            }
        } else if (ph == 0x1F) { o->aux = 64; en_take_hits(o); return; }
        else if (ph == 0x26) { o->phase = GUN_DORMANT; o->timer = 30; o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0); return; }
    }
    o->timer++;
    en_take_hits(o);
}

/* ---- quicksand: MM6 player-physics hooks (see the top) --------------------------- */
#define QS_SINK 0x22                                      /* FF.DE: 0.13 px/f down */
/* the probe's x: $4D is its low byte; $4F (its page) is reused by the tile lookup, so take the page from the
   player's x (probes are within a few px of it) */
static int qs_probe_x(void)
{
    int x, y; en_player_pos(&x, &y);
    int p = (x & ~0xFF) | R(0x4D);
    if (p - x > 0x80) p -= 0x100; else if (x - p > 0x80) p += 0x100;
    return p;
}
static int qs_here(void)
{
    if (cyc_mod_isolated() || R(0x8F) != 0 || R(0x51) != 0 || mm6_crossover_current() != PHARAOH_STAGE) return 0;
    return en4_coll(PHARAOH_STAGE, qs_probe_x(), R(0x4E)) == 0xC;
}
/* 38:887E, A = the tile type */
static int on_land(uint16_t addr)
{
    (void)addr;
    CycModRegs r; cyc_mod_regs(&r);
    if (r.a != 1 || !qs_here()) return 0;
    if ((int8_t)R(0xEE) < 0) return 1;                    /* rising: no ceiling */
    uint8_t *ram = en_stage_ram(), f = R(0xF3);
    if ((ram[3] && ram[2] == f) || R(0xAD)) return 1;     /* sunk this frame already, or on firm ground */
    int sinking = ram[3] && ram[2] == (uint8_t)(f - 1);
    int32_t y = en_get_y(0);
    if (sinking) y -= (int16_t)(R(0xEE) << 8 | R(0xEC));  /* undo the frame's fall */
    y += QS_SINK - 0x100;                                 /* 38:87FE adds 1 px to grounded players */
    W(O_YPAGE, (uint8_t)(y >> 16)); W(O_Y, (uint8_t)(y >> 8)); W(O_YSUB, (uint8_t)y);
    int dx = (int16_t)(R(0xED) << 8 | R(0xEB));            /* the frame's x move: walk 0.50 slower */
    if (dx) {
        int32_t x = en_get_x(0) + (dx > 0 ? -0x80 : 0x80);
        W(O_XPAGE, (uint8_t)(x >> 16)); W(O_X, (uint8_t)(x >> 8)); W(O_XSUB, (uint8_t)x);
    }
    W(0x05B1, 0); W(0x05C8, 0);                           /* y speed 0 (as 38:8A72) */
    W(0xAD, R(0xAD) + 1);                                 /* grounded */
    ram[2] = f; ram[3] = 1;
    return 1;
}
/* 38:8A96, A = the tile type of a side probe */
static int on_wall(uint16_t addr)
{
    (void)addr;
    CycModRegs r; cyc_mod_regs(&r);
    if (r.a != 1 || !qs_here()) return 0;
    W(0x11, 0);                                           /* the caller tests $11 bit 0 */
    return 1;
}
/* 38:8E62 reached from the crush check: $11 = the solid type at (x, y - 4 / 5) */
static int on_crush(uint16_t addr)
{
    (void)addr;
    if (!(R(0x11) & 1) || (R(0x03E5) & 0x80) || !qs_here()) return 0;
    int x, y; en_player_pos(&x, &y);
    int py = R(0x4E), pxl = qs_probe_x();
    if (pxl != x || py < y - 6 || py > y - 3) return 0;
    return 1;                                             /* RTS: back to 38:82D5 */
}
__attribute__((constructor)) static void quicksand_register(void)
{
    static const struct { const char *id; uint16_t addr; NESModFunctionEntryCallback cb; } k_hooks[] = {
        {"mm6.mm4.quicksand-land", 0x887E, on_land},
        {"mm6.mm4.quicksand-wall", 0x8A96, on_wall},
        {"mm6.mm4.quicksand-crush", 0x8E62, on_crush},
    };
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i)
        if (!nes_mod_register_function_entry_plugin(k_hooks[i].id, k_hooks[i].addr, k_hooks[i].cb) ||
            !nes_mod_set_function_hook_enabled(k_hooks[i].id, 1))
            fprintf(stderr, "[pharaoh] hook %s not registered\n", k_hooks[i].id);
}

AiFn mm6_ai4_pharaoh(uint8_t mm4)
{
    switch (mm4) {
    case 0x10: return homer;
    case 0x12: return sand_block;
    case 0x15: return sand_creature;
    case 0x33: return bomber;
    case 0x8E: return bat;
    case 0x9A: return gun;
    default: return NULL;
    }
}
void mm6_tick4_pharaoh(void) {}
