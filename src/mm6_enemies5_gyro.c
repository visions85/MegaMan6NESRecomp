/* MM5 enemies of Gyro Man's stage (crossover stage 27; mm6_enemies_ai.h, MM5 section;
 * owners of shared types: tools/crossover/enemies/MM6_OBJECT_NOTES.md section 11).
 * Numbers: tools/crossover/mm5/MM5_ENEMIES_0-3.md (addresses below). Shared types this
 * file owns: $54 (also Star), $5D (also Charge). The stage's other shared types live in
 * their owners' files ($20 / $66 gravity, $3D / $64 wave, $2B / $2E / $68 stone). */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include "mm6_layer4.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

/* ---- shared helpers ------------------------------------------------------ */
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int anim_tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static uint8_t fx5(unsigned a) { const uint8_t *p = en_mm5(); return p ? p[(a < 0xE000 ? 0x1Eu : 0x1Fu) * 0x2000u + (a & 0x1FFFu)] : 0; }
/* fixed ECC2: the 16-direction angle to the player (0 up, 4 right, 8 down, 12 left; table $ED2B) */
static int angle5(const Obj *o, int dy0)
{
    int x, y; en_player_pos(&x, &y);
    int dy = y - (px(o->y) + dy0), dx = x - px(o->x), f = 0;
    if (dy < 0) { dy = -dy; f |= 4; }
    if (dx < 0) { dx = -dx; f |= 2; }
    dx &= 0xFF; dy &= 0xFF;
    int maj = dx, mn = dy;
    if (dx < dy) { maj = dy; mn = dx; f |= 1; }
    int q = maj >> 2, sub = 0;
    if (q < mn) { sub = 1; if ((q << 1) < mn) sub = 2; }
    return fx5(0xED2B + f * 4 + sub);
}
/* fixed F470: speeds from angle a and speed row (dir $ED4B: bit0 right, 1 left, 2 down, 3 up) */
static void f470(int *vx, int *vy, int a, int row)
{
    int d = fx5(0xED4B + (a & 15)), i = (a & 7) | row, j = i ^ 4;
    int mx = fx5(0xF4EE + i) << 8 | fx5(0xF49E + i), my = fx5(0xF4EE + j) << 8 | fx5(0xF49E + j);
    *vx = d & 1 ? mx : d & 2 ? -mx : 0;
    *vy = d & 4 ? my : d & 8 ? -my : 0;
}
static int spawn_child(Obj *o, int role, int x, int y, int right)
{
    int s = en_spawn(o->stage, o->kd->type, x, y, right);
    if (s >= 0) W(O_PHASE + s, role);
    return s;
}
static int count_role(const Obj *o, int role)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == role) ++n;
    return n;
}
static const int8_t k_x7[2] = {-7, 7}, k_y7[2] = {-7, 7};

/* ---- $12 diving flier (1C:$901B) ------------------------------------------------
 * FLY (sub $2F): raw horizontal at its spawn speed (index 2: 1.20 px/f), toward the player
 * as it spawned; the 16-way angle to the player 7 or 9 (just below, diagonally) -> STOP
 * (sub $30, 3 phases of 10 frames); var3 == 8 of phase 2 -> DROP: shape $CC (26 x 28),
 * yvel 1.00 down, then raw fall with gravity $40 (no terrain) until off the screen.
 * hp 1, contact 4. phase: 0 init, 1 fly, 2 stop, 3 drop; timer = frames. */
static void diver(Obj *o)
{
    if (en_take_hits(o)) return;
    switch (o->phase) {
    case 0:
        en_face_player(o);
        o->vx = o->right ? 0x133 : -0x133;
        o->phase = 1; o->timer = 0;
        /* fall through */
    case 1: {
        en_anim(o, 0x2F, o->timer++, 1);
        en_move_free(o);
        int a = angle5(o, 0);
        if (a == 7 || a == 9) { o->phase = 2; o->timer = 0; o->vx = 0; }
        break;
    }
    case 2: {
        int d = anim_tick(o, 0x30), t = o->timer++;
        en_anim_hold(o, 0x30, t / d);
        if (t == 2 * d + 8) { o->phase = 3; o->vy = 0x100; o->hitbox = (uint8_t)en_hitbox(26, 28); }
        break;
    }
    case 3:
        en_anim_hold(o, 0x30, 2);
        o->hitbox = (uint8_t)en_hitbox(26, 28);
        en_move_free(o);
        o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        break;
    default: o->fate = 2;
    }
}

/* ---- $54 patrol shooter (1D:$A31F) + $55 its bullet --------------------------------
 * Raw horizontal patrol at 0.50 px/f (toward the player at spawn), reversing when timer 1
 * runs out (first 32, then 64 frames); never mirrored. Timer 2 (first 45, then 150): two
 * $55 (sub $78, contact 3, not shootable: tables 0, shots pass, but Power Stone tinks and Water
 * Wave / Star Crash delete it) from y-4 at the angles a+1 and a-1 (a = ECC2 to
 * the player), F470 row $08 (2.00 px/f). hp 1, contact 4.
 * phase: 0 init, 1 patrol, $80 bullet; timer = timer 1; aux = timer 2; vx sign = way. */
static void patrol(Obj *o)
{
    if (o->phase == 0x80) {
        if (wiped5(o, 0x55)) { o->fate = 2; return; }
        class5(o, 0x55, 3);
        o->hitbox = (uint8_t)en_hitbox(10, 8);
        en_anim(o, 0x78, 0, 1);
        en_move_free(o);
        return;
    }
    if (en_take_hits(o)) return;
    o->right = 0;
    if (o->phase == 0) {
        int x, y; en_player_pos(&x, &y);
        o->vx = x > px(o->x) ? 0x80 : -0x80;
        o->phase = 1; o->timer = 32; o->aux = 45;
    }
    en_anim(o, 0x77, R(0xF3), 1);
    en_move_free(o);
    if (--o->timer <= 0) { o->timer = 64; o->vx = -o->vx; }
    if (--o->aux <= 0) {
        o->aux = 150;
        int a = angle5(o, -4);
        for (int k = -1; k <= 1; k += 2) {
            int s = spawn_child(o, 0x80, px(o->x), px(o->y) - 4, 0);
            if (s < 0) break;
            int vx, vy; f470(&vx, &vy, (a + k) & 15, 0x08);
            en_set_speed(s, vx, vy);
        }
    }
}

/* ---- $5D walker dispenser (1D:$A579) + $52 its walkers -----------------------------
 * Faces the player; a cooldown ($0468) counts down; on frames with the frame counter & 7
 * == 0 and fewer than 3 walkers: sub $87 (10 frames); at var3 == 4 a walker ($52: hp 1,
 * contact 3, sub $88, at (-12 / +12, +8) by facing, 1.00 px/f its way, yvel 0.25 down),
 * cooldown 50; at var3 == 8 back to sub $AE. hp 6, contact 7. MM5 takes weapon hits only
 * on a box at y-12 (shape $CD, 20 x 20; its body $97 tinks): here the whole body is
 * shootable (one MM6 hitbox per object).
 * Walker (1D:$A64A): falls (probe $17: y+8, x+-7) without x motion until it first lands,
 * then walks (probe $1C: x+-8, y-7 / y+7) at 1.00; a wall: jumps (yvel 5.48 up, $057A); a
 * landing against a wall turns it round.
 * phase: 0 idle, 1 spawning, $80 walker (bit 0: landed once, bit 1: jumped);
 * timer = cooldown / anim frames. */
enum { DS_IDLE, DS_SPAWN, DS_WALK = 0x80 };
static void walker52(Obj *o)
{
    o->cls = 0x10 | 3;
    o->hitbox = (uint8_t)en_hitbox(12, 18);
    if (o->timer == 0 && !(o->phase & 4)) { o->hp = 1; o->phase |= 4; }
    if (hits_self(o, 0x52)) return;                       /* $52's own tables, not the dispenser's */
    en_anim(o, 0x88, o->aux++, 1);
    o->aux &= 0xFF;
    int v = o->vx, landed;
    if (!(o->phase & 1)) {
        o->vx = 0;
        landed = en_fall4(o, 8, -8, k_x7, 2);
        o->vx = v;
        if (landed == 1) o->phase |= 1;
        return;
    }
    landed = en_fall4(o, 8, -8, k_x7, 2);
    o->vx = v;
    int wall = en_walk4(o, 8, k_y7, 2);
    o->vx = v;
    if (landed == 1) {
        if (wall && (o->phase & 2)) { o->vx = -v; o->right = o->vx > 0; o->phase &= ~2; }
        else if (wall) { o->vy = -0x57A; o->phase |= 2; }
        else o->phase &= ~2;
    }
}
static void dispenser(Obj *o)
{
    if (o->phase & 0x80) { walker52(o); return; }
    if (en_take_hits(o)) return;
    en_face_player(o);
    if (o->phase == DS_IDLE) {
        en_anim(o, 0xAE, R(0xF3), 1);
        if (o->timer) { --o->timer; return; }
        if (!(R(0xF3) & 7) && count_role(o, DS_WALK) + count_role(o, DS_WALK | 1) + count_role(o, DS_WALK | 3) +
                                  count_role(o, DS_WALK | 4) + count_role(o, DS_WALK | 5) + count_role(o, DS_WALK | 7) < 3) {
            o->phase = DS_SPAWN; o->aux = 0;
        }
        return;
    }
    int t = o->aux++;
    en_anim_hold(o, 0x87, 0);
    if (t == 4) {
        int s = spawn_child(o, DS_WALK, px(o->x) + (o->right ? 12 : -12), px(o->y) + 8, o->right);
        if (s >= 0) en_set_speed(s, o->right ? 0x100 : -0x100, 0x40);
        o->timer = 50;
    }
    if (t >= 8) { o->phase = DS_IDLE; o->aux = 0; }
}

/* ---- Lifts: stage RAM (en_stage_ram) ------------------------------------------- */
enum { LA_Y, LA_SUB, LB_STATE, LB_PAGE, LB_WAIT };
#define LB_SCREEN 19                        /* lift B's MM5 screen = MM6 page (Gyro's pages are its screens) */
#define LIFT_A_SCREEN 0x1C                  /* the shaft screen lift A draws (MM5 $23 = $1C) */

/* ---- $0A lift A, the shaft (0A:$A408; split band) ------------------------------------
 * Invisible, on screen 1 (a one-screen room). The player's x >= $80 -> the shaft screen
 * $1C is drawn (here: the layer) and the BG above line 192 scrolls down while the floor
 * strip below stays (MM5's IRQ at $BF): yvel += $10/256 per frame up to 4.00, held 104
 * frames, -= $10/256 down to 1.00, then 1.00 until the scroll is back at 0; the object is
 * gone. Scroll Y ($FA) -= yvel each frame, wrapping at 240. While it runs MM5 locks the
 * room's right exit ($55): here the player's x is held below $E8. Not done: MM5's ten
 * parallax sprites (tile $A8 of CHR bank $28 at x 4 / $F4, at twice the speed), the
 * sounds $31 / $32.
 * phase: 0 wait, 1 accel, 2 hold, 3 decel, 4 settle; vy = speed (8.8); timer = hold. */
static void lift_a_picture(const Obj *o, int Y)
{
    Mm6x4Layer l = {.top = 1, .y = (uint8_t)Y, .screen = LIFT_A_SCREEN};
    int w = 240 - Y, n = 0;
    if (w < 190) {
        if (w < 3) l.split[n++] = (Mm6x4Split){.line = 3, .layer = 1, .y = (uint8_t)(3 - w), .cam = 1};
        else l.split[n++] = (Mm6x4Split){.line = (uint8_t)w, .layer = 1, .y = 0, .cam = 1};
    }
    l.split[n++] = (Mm6x4Split){.line = 192, .layer = 0, .y = 192, .cam = 1};
    l.nsplit = (uint8_t)n;
    mm6x4_layer(o->stage, &l);
}
static void lift_a(Obj *o)
{
    uint8_t *r = en_stage_ram();
    o->cls = 0; o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    int x, y; en_player_pos(&x, &y);
    int page = px(o->x) & ~255;
    if (o->phase == 5) return;                            /* done: the stage picture again */
    if (o->phase == 0) {
        r[LA_Y] = r[LA_SUB] = 0;
        if (x - page < 0x80) return;
        o->phase = 1; o->vy = 0; o->timer = 104;
    }
    switch (o->phase) {
    case 1:
        o->vy += 0x10;
        if (o->vy >= 0x400) { o->vy = 0x400; o->phase = 2; }
        break;
    case 2:
        if (--o->timer <= 0) o->phase = 3;
        break;
    case 3:
        o->vy -= 0x10;
        if (o->vy < 0x100) { o->vy = 0x100; o->phase = 4; }
        break;
    }
    /* $FA -= yvel, wrapping mod 240 */
    int v = (r[LA_Y] << 8 | r[LA_SUB]) - o->vy;
    if (v < 0) v += 240 << 8;
    if (o->phase == 4 && (r[LA_Y] << 8 | r[LA_SUB]) - o->vy < 0) v = 0;
    r[LA_Y] = (uint8_t)(v >> 8); r[LA_SUB] = (uint8_t)v;
    if (x - page > 0xE8) {                                /* MM5 $55: no right exit while it runs */
        W(O_X, 0xE8); W(O_XSUB, 0);
    }
    if (o->phase == 4 && v == 0) { o->phase = 5; return; }
    lift_a_picture(o, r[LA_Y]);
}

/* ---- $0B lift B, the elevator (05:$A0E3) -----------------------------------------
 * MM5: on screen 19 the player within 16 px of its x -> a solid platform at y $C8 (shape
 * 3: 240 px wide) under the lift strip that stays at the bottom of the screen, and the BG
 * scrolls down 0.5 px/f through screens $14, $15 (the spiked platforms come down at the
 * player) to $1D (= screen 21 with the lift), where the room becomes screen 21's.
 * MM6 has no continuous vertical scroll, so here the lift moves instead of the BG: a
 * class-5 platform 254 px wide (hitbox $19) rising 0.5 px/f carries the player
 * (en_rider / en_carry) through pages 19 and 20 (their real terrain: spikes kill, the
 * platforms block); its strip (screen 19's rows 192-239) is drawn as a band of the layer
 * at its height (splits), and on page 19 the screen's own strip below it is covered by the
 * empty shaft (screen $1C's rows). When the player reaches the top MM6's own climb exit
 * scrolls to the next page (he is put in the climbing state for it: MM6 3E:D5CD, y < 11
 * and state 4); the lift continues from the bottom of the new page; on page 21 it stops
 * at MM5's final place (y $C8, the strip at rows 192-239) and stays as a platform.
 * Stage RAM: LB_STATE 0 idle / 1 riding / 2 done, LB_PAGE the page the ride is on,
 * LB_WAIT frames until the lift is put back after a page change.
 * phase: 0 init (from the list), 1 wait, 2 rise, 3 done. */
static void lift_b_picture(const Obj *o, int L, int own_strip)
{
    Mm6x4Layer l = {.screen = LB_SCREEN, .head_rows = 24, .head = LIFT_A_SCREEN};
    int n = 0;
    if (L > 238) return;
    if (L < 3) { l.top = 1; l.y = (uint8_t)(192 - L); }
    else l.split[n++] = (Mm6x4Split){.line = (uint8_t)L, .layer = 1, .y = 192, .cam = 1};
    int b = L + 48;
    if (b <= 238) {
        if (!own_strip || b >= 190) {
            if (own_strip && b >= 192) l.split[n++] = (Mm6x4Split){.line = (uint8_t)b, .layer = 1, .y = (uint8_t)(b - 192), .cam = 1};
            else l.split[n++] = (Mm6x4Split){.line = (uint8_t)b, .layer = 0, .y = (uint8_t)b, .cam = 1};
        } else {
            l.split[n++] = (Mm6x4Split){.line = (uint8_t)b, .layer = 0, .y = (uint8_t)b, .cam = 1};
            l.split[n++] = (Mm6x4Split){.line = 192, .layer = 1, .y = 0, .cam = 1};
        }
    }
    if (!n && !l.top) return;
    l.nsplit = (uint8_t)n;
    mm6x4_layer(o->stage, &l);
}
static void lift_b(Obj *o)
{
    uint8_t *r = en_stage_ram();
    int on = en_rider(o);
    W(O_INBOX + o->slot, 0);
    o->hidden = 1;
    int page = px(o->x) >> 8;
    if (o->phase == 0) {                                  /* the list's lift on screen 19: a new ride */
        r[LB_STATE] = 0;
        o->phase = 1;
    }
    if (o->phase == 1) {
        o->cls = 0;
        int x, y; en_player_pos(&x, &y);
        if (dx_player(o) < 16 && y >= 176 && y < 186) {   /* on the floor (MM5: the overlap test) */
            o->phase = 2;
            o->y = 200 << 8;
            r[LB_STATE] = 1; r[LB_PAGE] = (uint8_t)page;
        }
        return;
    }
    int32_t x0 = o->x, y0 = o->y;
    o->cls = 0x50;
    o->hitbox = 0x19;                                     /* 254 x 16 */
    if (o->phase == 2 && page == LB_SCREEN + 2 && o->y <= 200 << 8) o->phase = 3;
    if (o->phase == 2) {
        o->y -= 0x80;
        en_carry(o, on, x0, y0);
        int x, y; en_player_pos(&x, &y);
        if (on && y < 11 && R(0x94) != 4) {
            W(0x94, 4);                                   /* MM6's climb exit to the page above */
            if (page == LB_SCREEN + 1 && (x & 255) > 40) W(O_X, 40);   /* see lift_b_tick: page 21 */
            r[LB_WAIT] = 0;
        }
    }
    int L = px(o->y) - 8;                                /* the strip's top = the platform's */
    lift_b_picture(o, L, page == LB_SCREEN);
}

/* lift B across page changes (from the tick): when the ride's page is left upward, the
 * player is put on the lift at the bottom of the new page (page 21: the lift's final
 * place, where it stays); a lift is spawned there whenever none is alive */
static void lift_b_tick(int stage)
{
    uint8_t *r = en_stage_ram();
    if (r[LB_STATE] == 0) return;
    int x, y; en_player_pos(&x, &y);
    int page = x >> 8;
    if (page != r[LB_PAGE]) {
        if (page != r[LB_PAGE] + 1 || page > LB_SCREEN + 2) { r[LB_STATE] = 0; return; }   /* fell back, died, ... */
        r[LB_PAGE] = (uint8_t)page;
        r[LB_WAIT] = 1;
        if (page == LB_SCREEN + 2) {
            /* MM6's exit puts him 30 px higher than the 240 px a page is (y 221, not 251):
             * the 48 px MM5 has between the gap of screen 20's top platforms (x 112-143) and
             * screen 21's stack coming down (x 48-239) are gone, so he is put where MM5's
             * ride ends: on the lift at y $C8, left of the stack (lift_b moved him to x 40
             * as it started MM6's exit: arriving inside the stack would crush him) */
            r[LB_STATE] = 2;
            int s = en_spawn(stage, 0x0B, page * 256 + 128, 200, 0);
            if (s >= 0) W(O_PHASE + s, 3);
            W(O_Y, 180); W(O_YSUB, 0);
            return;
        }
        int s = en_spawn(stage, 0x0B, page * 256 + 128, y + PLAYER_FEET + 8, 0);   /* right under his feet */
        if (s >= 0) W(O_PHASE + s, 2);
        return;
    }
    if (r[LB_WAIT] && ++r[LB_WAIT] >= 4) {                /* the climb exit leaves him climbing on air: */
        r[LB_WAIT] = 0;                                   /* MM6 drops him (state 7) as it would itself */
        if (R(0x94) == 4) W(0x94, 0);
    }
    if (page == LB_SCREEN || en_count(stage, 0x0B)) return;
    int s = en_spawn(stage, 0x0B, page * 256 + 128, 200, 0);
    if (s >= 0) W(O_PHASE + s, r[LB_STATE] == 2 ? 3 : 2);
}

/* ---- lookup and tick --------------------------------------------------------- */
AiFn mm6_ai5_gyro(uint8_t mm5)
{
    switch (mm5) {
    case 0x0A: return lift_a;
    case 0x0B: return lift_b;
    case 0x12: return diver;
    case 0x54: return patrol;
    case 0x5D: return dispenser;
    default: return NULL;
    }
}

/* once per frame while the stage is in play (stage-wide state: en_stage_ram() bytes 0-14) */
void mm6_tick5_gyro(void)
{
    lift_b_tick(27);
}
