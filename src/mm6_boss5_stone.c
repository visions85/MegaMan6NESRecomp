/* Mega Man 5's Stone Man in MM6 (crossover stage 26; see mm6_enemies_ai.h, MM5 section,
 * and tools/crossover/mm5/MM5_BOSSES.md section 2). Body: MM5 type $69, one kind holding
 * every anim of the fight by MM5 sub-type ($08 stand, $09 wind-up, $0A raised throw, $0C
 * jump, $0E crumble, $0F reassemble, $11 power stone, $10 the intro pose). The reference
 * is mm6_boss5_charge.c.
 *
 * 06:A000 (MM5's code; aux = frames since the sub-type was set = MM5's anim phase / tick):
 * - IDLE (sub $08, PC A000): face the player; t ($0468, here timer) frames of wait (only
 *   after the stones: 60), then $E4 = $E7 + $E6 + $9D (frame counter; stored) and dx:
 *   dx >= $71: $E4 & 3 == 0 -> LOW jump, else STONES; dx $50-$70: $E4 & 1 == 0 -> low,
 *   else $E6 & 1 == 0 -> stones, else HIGH; dx < $50: $E4 & 7 < 4 -> high, else low.
 * - JUMP (1C:8592; sub $0C held at phase 0): low yvel $05.AB, xvel (dx / 2) / 45; high
 *   $07.7B, dx / 59. E7B7 probe $19 (foot +20 / head -20, x -11 0 11), EA3F probe $1E
 *   (x +-12): a wall turns him round. Low landing: phase 1 for 4 frames -> idle. High
 *   landing: CRUMBLE (sub $0E, shape 0: no contact, shots pass; screen shake $FA = tick &
 *   2 = MM6's $069C y-scroll add, as mm6_boss3_hard.c); at phase $0A sub $0F; at its phase
 *   4 tick 2 shape $C9 and idle.
 * - STONES: sub $09, shape $89 (not shootable) for 30 frames; sub $0A, y - 8, shape $99,
 *   faces the player; tick 5: two stones (x -24 / +24, y + 4; direction 0 / 8); tick 10:
 *   y + 8, t = 60, shape $C9 -> a high jump.
 * - Power stone (06:A192): shape by phase $87 $86 $85 $81 $81 (it grows, anim $11 at 2
 *   frames a phase); from phase 5 (held) it moves 4.00 px/f (F470 speed set $10) in the
 *   16-direction t, t + 1 every v6 frames (v6 from 3, + 1 every 8 steps): a widening
 *   clockwise spiral. Contact 4, not shootable: tables 0, shots pass; Water Wave / Star
 *   Crash ($80) delete it (wiped5 / class5); no terrain, deleted off screen.
 * RAM: body timer = t, aux = anim frames, vx = jump xvel magnitude; stone timer = t (bits
 * 0-3) | v6 << 4, aux = v5 (anim frames before it moves); its hp is class5's. */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include "mm6_weapons.h"
#include <stddef.h>
#include <stdlib.h>

enum { S_IDLE, S_LOW, S_HIGH, S_LAND, S_CRUMBLE, S_REASM, S_WIND, S_THROW };
enum { STONE = 0x81, STONE_MOVE = 0x82 };
#define CONTACT 6
#define SHAKE_Y 0x069C

static const int8_t k_xs[3] = {-11, 0, 11};
static const int8_t k_row[1] = {0};

static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); int d = abs(x - px(o->x)); return d > 255 ? 255 : d; }

/* F470: 16-direction d (0 up, 4 right, 8 down, 12 left), speed set $10, from MM5's fixed bank */
static void dir_speed(int d, int *vx, int *vy)
{
    const uint8_t *m5 = en_mm5();
    *vx = *vy = 0;
    if (!m5) return;
    const uint8_t *f = m5 + 0x1Fu * 0x2000u;
    int dir = f[0xED4B - 0xE000 + d], i = (d & 7) | 0x10;
    int mx = f[0xF4EE - 0xE000 + i] << 8 | f[0xF49E - 0xE000 + i];
    int my = f[0xF4EE - 0xE000 + (i ^ 4)] << 8 | f[0xF49E - 0xE000 + (i ^ 4)];
    if (dir & 1) *vx = mx; else if (dir & 2) *vx = -mx;
    if (dir & 4) *vy = my; else if (dir & 8) *vy = -my;
}

static int off_screen(const Obj *o)
{
    int sx = px(o->x) - CAM_X, y = px(o->y);
    return sx < -16 || sx > 271 || y < -16 || y >= 0xF8;
}

static void stone(Obj *o)
{
    static const uint8_t k_shape[6] = {7, 6, 5, 1, 1, 1};   /* 06:$A1F2 low bits ($87 $86 $85 $81) */
    static const uint8_t k_box[8][2] = {{16, 16}, {12, 12}, {0, 0}, {0, 0}, {0, 0}, {8, 8}, {6, 6}, {4, 4}};
    if (wiped5(o, 0x6A) || off_screen(o)) { o->fate = 2; return; }
    int d = en_anim_len(o, 0x11), n = en_anim_frames(o, 0x11);
    d = n ? d / n : 2;
    if (o->phase == STONE) {
        int ph = o->aux / d;
        if (ph < 5) {
            int s = k_shape[ph];
            class5(o, 0x6A, 4);
            o->hitbox = (uint8_t)en_hitbox(k_box[s][0], k_box[s][1]);
            en_anim_hold(o, 0x11, ph);
            o->aux++;
            return;
        }
        o->phase = STONE_MOVE; o->aux = 0; o->timer = (o->timer & 15) | 3 << 4;   /* v5 0, v6 3 */
    }
    class5(o, 0x6A, 4);
    o->hitbox = (uint8_t)en_hitbox(12, 12);
    en_anim_hold(o, 0x11, 5);
    int vx, vy;
    dir_speed(o->timer & 15, &vx, &vy);
    o->vx = vx; o->vy = vy;
    en_move_free(o);                                      /* 84FC: raw x / y by dir */
    int v6 = o->timer >> 4;
    if (++o->aux == v6) {                                 /* v6 caps at 15: off screen long before */
        int t = (o->timer + 1) & 15;
        o->aux = 0;
        if (!(t & 7) && v6 < 15) ++v6;
        o->timer = t | v6 << 4;
    }
}

/* ---- the body ----------------------------------------------------------------- */
static void set(Obj *o, int ph) { o->phase = ph; o->aux = 0; }
static void start_jump(Obj *o, int high)
{
    int dx = dx_player(o);
    int dist = high ? dx : dx >> 1, div = high ? 59 : 45;
    o->vy = high ? -0x77B : -0x5AB;
    o->vx = (dist << 8) / div;                            /* F22D: dist / divisor, 8.8 */
    set(o, high ? S_HIGH : S_LOW);
}
static void idle(Obj *o) { set(o, S_IDLE); }

static void body(Obj *o)
{
    if (!o->cls) W(O_INBOX + o->slot, 0);                 /* shape 0: shots pass */
    if (en_boss_hits(o) == 2) { W(SHAKE_Y, 0); return; }
    o->cls = 0x10 | CONTACT;                              /* shape $C9: contact 6, shootable */
    o->hitbox = (uint8_t)en_hitbox(24, 32);
    switch (o->phase) {
    case S_IDLE: {                                        /* 06:A000 */
        en_face_player(o);
        en_anim_hold(o, 0x08, 0);
        o->vx = o->vy = 0;
        if (o->timer && --o->timer) break;
        uint8_t e4 = (uint8_t)(en_rng4(3) + en_rng4(2) + R(0xF3));
        W(EN_RNG4_E4, e4);
        int dx = dx_player(o), act;                       /* 0 low, 1 high, 2 stones */
        if (dx >= 0x71) act = (e4 & 3) ? 2 : 0;
        else if (dx >= 0x50) act = !(e4 & 1) ? 0 : !(en_rng4(2) & 1) ? 2 : 1;
        else act = (e4 & 7) < 4 ? 1 : 0;
        if (act == 2) {                                       /* sub $09, 30 frames, shape $89 */
            set(o, S_WIND); o->timer = 30;
            goto wind;
        }
        start_jump(o, act);
        goto jump;
    }
    case S_LOW: case S_HIGH:
    jump: {
        en_anim_hold(o, 0x0C, 0);
        int r = en_fall4(o, 20, -20, k_xs, 3);            /* E7B7 probe $19 / $1A */
        if (r == 1) {
            o->vy = 0;
            if (o->phase == S_LOW) { set(o, S_LAND); en_anim_hold(o, 0x0C, 1); }
            else { set(o, S_CRUMBLE); en_anim(o, 0x0E, 0, 0); o->cls = 0; W(SHAKE_Y, 0); }
            break;
        }
        int m = o->vx;
        o->vx = o->right ? m : -m;
        if (en_walk4(o, 12, k_row, 1)) o->right = !o->right;   /* EA3F probe $1E, EC4A */
        o->vx = m;
        break;
    }
    case S_LAND:                                          /* A0AF: phase 1 until tick 4 */
        en_anim_hold(o, 0x0C, 1);
        if (++o->aux >= 4) { idle(o); en_anim_hold(o, 0x08, 0); }
        break;
    case S_CRUMBLE: {                                     /* A0D0: shape 0, shake */
        int n = en_anim_frames(o, 0x0E), d = n ? en_anim_len(o, 0x0E) / n : 5;
        o->cls = 0;
        o->aux++;
        W(SHAKE_Y, (o->aux % d) & 2);
        en_anim(o, 0x0E, o->aux, 0);
        if (o->aux / d == 0x0A) { W(SHAKE_Y, 0); set(o, S_REASM); en_anim(o, 0x0F, 0, 0); }
        break;
    }
    case S_REASM: {                                       /* A0ED: phase 4 tick 2 -> idle */
        int n = en_anim_frames(o, 0x0F), d = n ? en_anim_len(o, 0x0F) / n : 3;
        o->cls = 0;
        o->aux++;
        en_anim(o, 0x0F, o->aux, 0);
        if (o->aux == 4 * d + 2) {
            o->cls = 0x10 | CONTACT;
            idle(o); en_anim_hold(o, 0x08, 0);
        }
        break;
    }
    case S_WIND:
    wind:                                                 /* A110 */
        o->cls = 0x60 | CONTACT;                          /* shape $89: shots bounce */
        en_anim(o, 0x09, o->aux++, 1);
        if (--o->timer > 0) break;
        set(o, S_THROW);
        o->y -= 8 << 8;
        en_face_player(o);
        /* fall through */
    case S_THROW: {                                       /* A132, sub $0A, shape $99 */
        int t = o->aux++;
        o->cls = 0x60 | CONTACT;
        o->hitbox = (uint8_t)en_hitbox(24, 48);
        en_face_player(o);
        en_anim_hold(o, 0x0A, 0);
        if (t == 5) {
            for (int i = 1; i >= 0; --i) {               /* $0E = 1, 0: offsets $39 / $38 */
                int s = en_spawn(o->stage, o->kd->type, px(o->x) + (i ? 24 : -24), px(o->y) + 4, o->right);
                if (s < 0) break;
                W(O_PHASE + s, STONE); W(O_TIMER + s, i * 8);
            }
        }
        if (t == 10) {
            o->y += 8 << 8;
            o->timer = 60;
            o->cls = 0x10 | CONTACT;
            o->hitbox = (uint8_t)en_hitbox(24, 32);
            en_face_player(o);
            o->phase = S_HIGH + 0x10;                     /* PC A05E: the high jump next frame */
        }
        break;
    }
    case S_HIGH + 0x10:
        en_anim_hold(o, 0x0A, 0);
        start_jump(o, 1);
        goto jump;
    default:
        idle(o);
    }
}

static void ai(Obj *o)
{
    if (o->slot == 8) { body(o); return; }
    switch (o->phase) {
    case STONE: case STONE_MOVE: stone(o); break;
    default: o->fate = 2;
    }
}

AiFn mm6_boss5_stone(uint8_t mm5)
{
    return mm5 == 0x69 ? ai : NULL;
}
