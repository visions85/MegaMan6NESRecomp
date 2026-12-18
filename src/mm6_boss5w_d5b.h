/* [D5b] Dark Man 3 / Dark Man 4 (+ the fake Proto Man scene) and Dark Man 4's crusher on the MM5 castle base
 * (mm6_boss5w.h): what the three D5b files share. Owner: D5b. Nothing outside the D5b files includes this.
 *   mm6_boss5w_d5b.c     registration (kinds, AIs, frame) for crossover 70 / 71
 *   mm6_boss5w_dark3.c   Dark Man 3 (k 70)
 *   mm6_boss5w_dark4.c   the scene, Dark Man 4, the aftermath (k 71)
 *   mm6_set5_crusher.c   the crusher (type $49, k 71 screens 0-2)
 * MM5 addresses are cited where they are read; nothing of the ROM is kept in the source. */
#ifndef MM6_BOSS5W_D5B_H
#define MM6_BOSS5W_D5B_H
#include "mm6_boss5w.h"
#include "mm6_enemies5x.h"
#include <stdlib.h>

#define K_DM3 (MM6X_DARK5_FIRST + 2)
#define K_DM4 (MM6X_DARK5_FIRST + 3)

/* the kinds (mm6_enemies5x.h) */
int d5b_dm3_kind(int type, En5xAnim *x, int cap);
int d5b_dm4_kind(int type, En5xAnim *x, int cap);
/* the AIs */
void d5b_dm3_shell(Obj *o);              /* $B3 on k 70 */
void d5b_dm4_main(Obj *o);               /* $A2 on k 71: the scene, the retry shell, the boss, its children */
void d5b_crusher(Obj *o);                /* $49 on k 71 */
void d5b_crusher_frame(int k);
void d5b_crusher_register(void);
int d5b_tracing(void);                   /* MM6_B5W_TRACE=1 (the base's) */
#define D5B_TR(...) do { if (d5b_tracing()) fprintf(stderr, __VA_ARGS__); } while (0)

/* ---- MM5 fixed-bank helpers (as mm6_boss5w_dark.c) ---- */
static inline uint8_t d5b_fx(unsigned a) { return b5w_rd(0x1F, a); }
static inline int d5b_mag(int i) { return d5b_fx(0xF4EEu + (unsigned)i) << 8 | d5b_fx(0xF49Eu + (unsigned)i); }   /* F:$F49E / $F4EE */
/* F470: direction d (0-15) at speed set S ($08 = 2.0, $10 = 4.0 px/f): index (d & 7) | S, y from index ^ 4;
 * signs from F:$ED4B[d] (bit 0 +x, 1 -x, 2 +y, 3 -y) */
static inline void d5b_dir_speed(int d, int set, int *vx, int *vy)
{
    int b = d5b_fx(0xED4Bu + (unsigned)(d & 15));
    int mx = d5b_mag((d & 7) | set), my = d5b_mag(((d & 7) ^ 4) | set);
    *vx = b & 1 ? mx : b & 2 ? -mx : 0;
    *vy = b & 4 ? my : b & 8 ? -my : 0;
}
static inline int d5b_aim16(const Obj *o)                    /* F:$ECC2: the 16-way direction to the player */
{
    int x, y; en_player_pos(&x, &y);
    int Y = 0, dy = y - px(o->y), dx = x - px(o->x);
    int s0 = abs(dy), s1 = abs(dx);
    if (dy < 0) Y = 4;
    if (dx < 0) Y += 2;
    if (s1 < s0) { int t = s0; s0 = s1; s1 = t; ++Y; }
    int q = 0, a = s1 >> 2;
    if (a < s0) { q = 1; if ((a << 1) < s0) q = 2; }
    return d5b_fx(0xED2Bu + (unsigned)(Y * 4 + q)) & 15;
}
static inline int d5b_dx_abs(const Obj *o)                   /* F:$EC94: |player x - x| (low byte) */
{
    int x, y; en_player_pos(&x, &y);
    return abs(x - px(o->x)) & 0xFF;
}
static inline int d5b_player_right_of(const Obj *o) { int x, y; en_player_pos(&x, &y); return x >= px(o->x); }   /* EC16 */
/* F:$EF87: the player's centre inside o's contact box of MM5 shape `shape` (F:$F0F1 W / $F0B1 H) */
static inline int d5b_touches(const Obj *o, int shape)
{
    int x, y; en_player_pos(&x, &y);
    int w = d5b_fx(0xF0F1u + (unsigned)(shape & 0x3F)), h = d5b_fx(0xF0B1u + (unsigned)(shape & 0x3F));
    return abs(x - px(o->x)) < w && abs(y - px(o->y)) < h;
}
static inline void d5b_set_box(Obj *o, int shape) { int w, h; b5w_shape_box(shape, &w, &h); o->hitbox = (uint8_t)en_hitbox(w, h); }
/* EAF5's spawn offsets (F:$EB62 x / $EBBC y) */
static inline int d5b_off_x(int i) { return (int8_t)d5b_fx(0xEB62u + (unsigned)i); }
static inline int d5b_off_y(int i) { return (int8_t)d5b_fx(0xEBBCu + (unsigned)i); }
/* the frames per anim phase of the kind's anim id, its phase count */
static inline int d5b_dur(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static inline int d5b_count(const Obj *o, int role)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == role) ++n;
    return n;
}
static inline int d5b_offscreen(const Obj *o)
{
    int sx = px(o->x) - (R(0x57) << 8 | R(0x56)), y = px(o->y);
    return sx < 0 || sx > 255 || y < 0 || y > 239;                /* [G1] MM5's DFC3 (after the move): another x / y screen */
}
#endif
