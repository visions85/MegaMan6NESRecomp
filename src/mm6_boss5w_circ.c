/* [W5a] Mega Man 5's Wily 2 boss, Circring Q9 [?] (MM5 stage $0D screen $18 = crossover 73 page 24), on the
 * MM5 castle base (mm6_boss5w.h). Research: tools/crossover/mm5/MM5_ENDGAME_BOSSES.md 3.2; MM5 bank $02
 * $A291-$A5A3 (type $7C core: eye, figure-8, dive, children), 1D:$BB3B (armour $B1), 1D:$B472 (shot $7F).
 * Tables read from the ROM: the fade 02:$A5A4, the lap's directions 02:$A5B8, the dive's turns 02:$A5E8 /
 * pauses 02:$A5EC, the bomb's distance steps 02:$A5F0 / speeds $A5F5 / $A5FA, the eye's waits 02:$A5FF, the
 * dive's eye phase 02:$A603; fixed bank: directions $ED4B, speeds $F49E / $F4EE (F470), 16-way aim $ED2B.
 *
 * MM5 (and here, state by state; frames measured in the MM5 recomp: freeze 2679, setup 2696, fight 2816):
 *   WAIT    $A291: 1C:$84A6 (player free) -> state $19, music $0A; redraw of screen $19 ($1E / $23): 17 frames.
 *   FADE    $A2A8: 1C:$84D5 (mode 5: the picture above line 192 at x $78 / y $FA, the floor below unscrolled;
 *           the CHR anim off), R0 = $EA (mm6x5_bg_chr), level $30, $FA = $40 -> $A2C6: 1C:$8420 fade (4 steps
 *           every 4th frame) and the fill (112 f) with table $A5A4.
 *   SETUP   the fill's last frame: lifts $7D (x $34 dir $0A, x $C4 dir $09; y $BC, 0.66 / 0.66), armour $B1 at
 *           y $3C / $74 (offsets -28 / +28), core (128, 88), eye wait $A5FF[$E4 & 3], index $3F, step 2,
 *           bomb 60, the direction of index $3F (-> $2F) at speed set 8 (F470) and the loop's first move (the
 *           same frame: $A358 -> $A368).
 *   LOOP    $A33E: a pause ($04C8) first if set; every 4th frame the index + 1 (& $3F), direction $A5B8[i < $20
 *           ? i : i - $10], speed set 8 (2.00 px/f); move (EA65 / EA86); every 60 f a bomb; at index $3F with
 *           the step count 2: the dive.
 *   DIVE    $A3D0: xvel 1.33, yvel 0.D9, toward the player + down, legs of 66 f with 66 f first (pause), the eye
 *           phase $A603[phase] held at $10 (open); each leg: dir ^= $0C ^ $A5E8[leg], pause $A5EC[leg], a shot
 *           $7F after the odd legs; after leg 0 -> $A307 (snap to (128, 88), a new eye wait, the loop again).
 *   eye     $A421 every frame: phase >= $13 -> closed (shape $A9); phase 0 -> held, closed, wait - 1 (at 0:
 *           wait = $A5FF[($E5 = $E4 + $E5 + C) & 3], phase 1, open $F3).
 *   picture $A458: $FA = $98 - y, $78 = $80 - x.
 * Children (spawned as the core's kind, told apart by phase):
 *   armour  $B1 (1D:$BB3B): x = core x, y = core y + offset; shape $EA (row 0: every shot deflects), contact 5.
 *           The core places them after its own move (MM5 runs them after the core; MM6 runs slots high to low).
 *   lift    $7D ($A539): waits for a rider (fixed EF87, y - 1), then 130 f on its diagonal carrying the rider
 *           (the x push only while |dx| < 18), dir ^= $0F, 130 f back, y = $BC, waits; one-way platform.
 *   bomb    $7E ($A469): y = core y - $44, yvel 3.7A up, E968 gravity ($A1 = $40, down to -7.00) + x at the
 *           speed for |dx| ($A5F0 steps) toward the player; no terrain; contact 5.
 *   shot    $7F ($A4B9): y = core y + $14, aimed (fixed ECC2, 16 ways) at speed set $28; deleted off screen.
 * Death: MM5's $AD (mm6_boss5w_ad.c).
 *
 * RAM (no C statics): the core (slot 8 from the freeze): phase = state, timer = MM5 $0468 (the redraw count,
 * then the step count), aux = the eye anim (phase << 3 | tick), vx / vy = MM5 xvel / yvel (8.8, unsigned),
 * hp = the bar. en_stage_ram() on stage 73 while the boss room lives: SR_* below (MM5 $0480 / $0498 / $04C8 /
 * $04B0 / $04E0 / $0420 and the intro count). A child: phase = its role (+ state bits), timer / aux / vx / vy
 * as noted at each. */
#include "mm6_boss5w_w5a.h"
#include "mm6_layer4.h"
#include "mm6_crossover5.h"
#include "mm6_enemies5_shots.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TRACE(...) do { if (w5a_tracing() || b5w_tracing()) fprintf(stderr, __VA_ARGS__); } while (0)

enum { T_CORE = 0x7C, T_LIFT = 0x7D, T_BOMB = 0x7E, T_SHOT = 0x7F, T_ARMOUR = 0xB1, BODY_SCREEN = 0x19, B02 = 0x02 };
enum { S_WAIT, S_REDRAW, S_FADE, S_LOOP, S_DIVE };
enum { R_ARMOUR = 0x80, R_LIFT = 0x84, R_LIFT_GO = 0x85, R_BOMB = 0x88, R_SHOT = 0x8C };
enum { SUB_EYE = 0xBA, SUB_BOMB = 0xBB, SUB_SHOT = 0xBC, SUB_LIFT = 0xBD, SUB_ARMOUR = 0x62 };
enum { SH_CLOSED = 0xA9, SH_OPEN = 0xF3 };
enum { A_FADE = 0xA5A4, A_LAP = 0xA5B8, A_TURN = 0xA5E8, A_PAUSE = 0xA5EC, A_DIST = 0xA5F0, A_BXLO = 0xA5F5,
       A_BXHI = 0xA5FA, A_WAIT = 0xA5FF, A_DIVEPH = 0xA603 };
enum { SR_INDEX, SR_BOMB, SR_PAUSE, SR_LEG, SR_EYEWAIT, SR_DIR, SR_COUNT };   /* en_stage_ram() bytes 0-6 (k 73) */
enum { D_R = 1, D_L = 2, D_DOWN = 4, D_UP = 8 };

static uint8_t rd(unsigned a) { return b5w_rd(B02, a); }
static uint8_t fx(unsigned a) { return b5w_rd(0x1F, a); }
static uint8_t *sr(void) { return en_stage_ram(); }
static int page_x(const Obj *o) { return px(o->x) & ~0xFF; }
static uint8_t hb(int shape) { int w, h; b5w_shape_box(shape, &w, &h); return (uint8_t)en_hitbox(w, h); }

/* ---- the fixed bank's movers (8.8 speeds, MM5 dir bits) ---- */
static void f470(int id, int set, int *dir, int *vx, int *vy)    /* F470 */
{
    unsigned i = ((unsigned)id & 7u) | (unsigned)set;
    *dir = fx(0xED4Bu + ((unsigned)id & 0xFFu));
    *vx = fx(0xF4EEu + i) << 8 | fx(0xF49Eu + i);
    *vy = fx(0xF4EEu + (i ^ 4u)) << 8 | fx(0xF49Eu + (i ^ 4u));
}
static void move(Obj *o, int dir, int vx, int vy)                 /* EA65 + EA86 */
{
    if (dir & D_R) o->x += vx; else if (dir & D_L) o->x -= vx;
    if (dir & D_DOWN) o->y += vy; else if (dir & D_UP) o->y -= vy;
}
static int face(const Obj *o)                                    /* EC16: 1 right, 2 left (equal: left) */
{
    int x, y; en_player_pos(&x, &y); (void)y;
    return px(o->x) - x >= 0 ? D_L : D_R;
}
static int adx(const Obj *o)                                     /* EC94: |dx| (low byte) */
{
    int x, y; en_player_pos(&x, &y); (void)y;
    int d = x - px(o->x);
    return (d < 0 ? -d : d) & 0xFF;
}
static int aim16(const Obj *o)                                   /* ECC2 */
{
    int x, y; en_player_pos(&x, &y);
    int dy = y - px(o->y), dx = x - px(o->x), i = 0;
    if (dy < 0) { dy = -dy; i = 4; }
    if (dx < 0) { dx = -dx; i += 2; }
    dy &= 0xFF; dx &= 0xFF;
    int major = dx, minor = dy;
    if (dx < dy) { major = dy; minor = dx; ++i; }
    int st = 0, a = major >> 2;
    if (a < minor) { ++st; a <<= 1; if (a < minor) ++st; }
    return fx(0xED2Bu + (unsigned)(i * 4 + st));
}

/* ---- the picture (mode 5) ---- */
static void ask_layer(const Obj *o)
{
    int lx = px(o->x) & 0xFF, ly = px(o->y);
    Mm6x4Layer l;
    memset(&l, 0, sizeof l);
    l.top = 1; l.y = (uint8_t)(0x98 - ly); l.screen = BODY_SCREEN; l.topx = 1; l.top_x = (uint8_t)(0x80 - lx);
    l.nsplit = 1;
    l.split[0] = (Mm6x4Split){.line = 0xC0, .layer = 0, .y = 0xC0, .cam = 1};
    mm6x4_layer(o->stage, &l);
}
static void colours(const Obj *o, int level, int white) { w5a_fade(o->stage, B02, A_FADE, level, white); }

/* ---- the eye: sub $BA, 23 phases (aux = phase << 3 | tick) ---- */
static int eye_ph(const Obj *o) { return (o->aux >> 3) & 0x1F; }
static void eye_set(Obj *o, int ph, int tick) { o->aux = (ph & 0x1F) << 3 | (tick & 7); }
static void eye_step(Obj *o)
{
    int ph = eye_ph(o), t = (o->aux & 7) + 1;
    if (t >= w5a_anim_d(o, SUB_EYE)) { t = 0; if (++ph > w5a_anim_last(o, SUB_EYE)) ph = 0; }
    eye_set(o, ph, t);
}
static int eye(Obj *o, int shape)                                /* $A421: returns the shape */
{
    int ph = eye_ph(o);
    if (ph >= 0x13) return SH_CLOSED;
    if (ph) return shape;
    eye_set(o, 0, 0);
    if (--sr()[SR_EYEWAIT]) return SH_CLOSED;
    sr()[SR_EYEWAIT] = rd(A_WAIT + (en_rng4_mix(0, 1, 1) & 3u));
    eye_set(o, 1, 0);
    return SH_OPEN;
}

/* ---- children ---- */
/* fixed $DFC3 for a part (the framework's culling skips this kind): another x screen than the camera's, below
 * the screen, or more than 128 px above it */
static int gone(const Obj *o) { int y = px(o->y); return (px(o->x) >> 8) != (CAM_X >> 8) || y >= 0xF0 || y < -0x80; }
static int child(Obj *o, int role, int x, int y)
{
    int s = en_spawn(o->stage, T_CORE, x, y, 0);
    if (s < 0) return s;
    W(O_PHASE + s, role); W(O_TIMER + s, 0); W(O_AUX + s, 0); W(O_VX + s, 0); W(O_VXSUB + s, 0); W(O_VY + s, 0); W(O_VYSUB + s, 0);
    W(O_YPAGE + s, (uint8_t)(y >> 8)); W(O_Y + s, (uint8_t)y); W(O_YSUB + s, 0);   /* (y < 0: the bomb above the top) */
    return s;
}
static void setv(int s, int vx, int vy)
{
    W(O_VX + s, (uint8_t)(vx >> 8)); W(O_VXSUB + s, (uint8_t)vx);
    W(O_VY + s, (uint8_t)(vy >> 8)); W(O_VYSUB + s, (uint8_t)vy);
}
static void setup_children(Obj *o)
{
    int pg = page_x(o);
    for (int i = 0; i < 2; ++i) {                                 /* $A4E4: lifts */
        int s = child(o, R_LIFT, pg + (i ? 0xC4 : 0x34), 0xBC);
        if (s < 0) continue;
        W(O_AUX + s, i ? (D_UP | D_R) : (D_UP | D_L));
        setv(s, 0x66, 0x66);
    }
    for (int i = 0; i < 2; ++i) {                                 /* $A515: armour */
        int s = child(o, R_ARMOUR, px(o->x), i ? 0x74 : 0x3C);
        if (s >= 0) W(O_AUX + s, i ? 0x1C : 0xE4);
    }
}
static void place_armour(const Obj *o)                           /* 1D:$BB3B, after the core's move */
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        if (!R(O_TYPE + s) || s == o->slot || en_slot_kind(s) != T_CORE || R(O_PHASE + s) != R_ARMOUR) continue;
        int32_t y = o->y + (int32_t)((int8_t)R(O_AUX + s)) * 256;
        W(O_XPAGE + s, (uint8_t)(o->x >> 16)); W(O_X + s, (uint8_t)(o->x >> 8)); W(O_XSUB + s, (uint8_t)o->x);
        W(O_YPAGE + s, (uint8_t)(y >> 16)); W(O_Y + s, (uint8_t)(y >> 8)); W(O_YSUB + s, (uint8_t)y);
    }
}
static void bomb_spawn(Obj *o)                                   /* $A469 */
{
    int y = px(o->y) - 0x44, above = y < 0;
    if (above) y += 16;                                           /* (SBC with no 240-px screen fix: y $FF-ish on screen -1 */
    int s = child(o, R_BOMB, px(o->x), y);                        /*  = 16 px lower than it looks, hidden while there) */
    if (s < 0) return;
    Obj b = {.slot = s, .x = (int32_t)px(o->x) << 8};
    int d = adx(&b), i = 4;
    while (i > 0 && d < rd(A_DIST + (unsigned)i)) --i;
    W(O_AUX + s, face(&b) | (above ? 0x10 : 0));
    setv(s, rd(A_BXHI + (unsigned)i) << 8 | rd(A_BXLO + (unsigned)i), 0x037A);
}
static void shot_spawn(Obj *o)                                   /* $A4B9 */
{
    int s = child(o, R_SHOT, px(o->x), px(o->y) + 0x14);
    if (s < 0) return;
    Obj b = {.slot = s, .x = (int32_t)px(o->x) << 8, .y = (int32_t)(px(o->y) + 0x14) << 8};
    int dir, vx, vy;
    f470(aim16(&b), 0x28, &dir, &vx, &vy);
    W(O_AUX + s, dir);
    setv(s, vx, vy);
}
static void armour(Obj *o)
{
    o->hitbox = hb(0xEA);
    o->cls = (uint8_t)(0x60 | (b5w_contact(T_ARMOUR) & 15));
    W(O_INBOX + o->slot, 0);
    o->hidden = 0;
    en_anim(o, SUB_ARMOUR, (int)(o->timer++ & 0x7FFF), 1);
}
static void lift(Obj *o)                                         /* $A539 / $A553: aux = dir, timer = $0468 */
{
    int32_t x0 = o->x, y0 = o->y;
    int on = en_rider(o);
    o->cls = CLS_ONEWAY; o->hitbox = hb(0x22); o->hidden = 0;
    W(O_INBOX + o->slot, 0);
    if (o->phase == R_LIFT) {
        if (!on) goto draw;
        o->phase = R_LIFT_GO; o->timer = 0x82;
    }
    {
        int push = on && adx(o) < 0x12;
        move(o, o->aux, o->vx, o->vy);
        if (on) en_carry(o, 1, push ? x0 : o->x, y0);
        if (!--o->timer) {
            o->timer = 0x82;
            o->aux ^= 0x0F;
            if (o->aux & D_UP) { o->y = (int32_t)0xBC << 8; o->phase = R_LIFT; }
        }
    }
draw:
    en_anim(o, SUB_LIFT, 0, 1);
}
static void bomb(Obj *o)                                         /* $A533: E968 + EA65; aux = dir (| $10: spawned on screen -1), vy = MM5 yvel */
{
    for (int n = o->timer ? 1 : 2; n > 0; --n) {                  /* (MM5 runs it the frame it is spawned) */
        o->y -= o->vy;                                            /* (yvel > 0: up) */
        o->vy -= 0x40;                                            /* $A1 */
        if (o->vy < -0x700) o->vy = -0x700;
        if (o->aux & D_R) o->x += o->vx; else o->x -= o->vx;
    }
    if (gone(o)) { o->fate = 2; return; }
    if (o->y < 0) o->aux &= ~0x10;                                /* (now really above: the plain rule) */
    o->hidden = o->y < 0 || (o->aux & 0x10);                      /* (MM5 draws screen 0 only) */
    o->cls = o->hidden ? 0 : (uint8_t)(0x10 | (b5w_contact(T_BOMB) & 15)); o->hitbox = hb(0x80);
    int hp = 1;
    if (hits5(o, T_BOMB, &hp) == 3) { o->fate = 2; return; }      /* Water Wave / Star Crash */
    en_anim(o, SUB_BOMB, (int)(o->timer++ & 0x7FFF), 1);
}
static void shot(Obj *o)                                         /* 1D:$B472 */
{
    move(o, o->aux, o->vx, o->vy);
    if (!o->timer) move(o, o->aux, o->vx, o->vy);                 /* (MM5 runs it the frame it is spawned) */
    if (gone(o) || o->y < 0) { o->fate = 2; return; }          /* ($0390 != 0) */
    o->cls = (uint8_t)(0x10 | (b5w_contact(T_SHOT) & 15)); o->hitbox = hb(0x85); o->hidden = 0;
    int hp = 1;
    if (hits5(o, T_SHOT, &hp) == 3) { o->fate = 2; return; }
    en_anim(o, SUB_SHOT, (int)(o->timer++ & 0x7FFF), 1);
}

/* ---- the core ---- */
static void loop_dir(Obj *o)                                     /* $A358 */
{
    int i = sr()[SR_INDEX];
    if (i >= 0x20) i -= 0x10;
    int dir;
    f470(rd(A_LAP + (unsigned)i), 8, &dir, &o->vx, &o->vy);
    sr()[SR_DIR] = (uint8_t)dir;
}
static void start_loop(Obj *o)                                   /* $A307 */
{
    o->x = (int32_t)(page_x(o) + 0x80) << 8 | (o->x & 0xFF);
    o->y = (int32_t)0x58 << 8 | (o->y & 0xFF);
    sr()[SR_EYEWAIT] = rd(A_WAIT + (en_rng4(0) & 3u));
    o->phase = S_LOOP; o->timer = 2;
    sr()[SR_BOMB] = 0x3C; sr()[SR_INDEX] = 0x3F;
    loop_dir(o);
}
static int run_loop(Obj *o, int shape)                           /* $A33E (from $A368 when `fresh`) */
{
    uint8_t *m = sr();
    if (m[SR_PAUSE]) { --m[SR_PAUSE]; return eye(o, shape); }
    if (!o->timer) {
        o->timer = 4;
        m[SR_INDEX] = (uint8_t)((m[SR_INDEX] + 1) & 0x3F);
        loop_dir(o);
    }
    return -1;
}
static int loop_move(Obj *o, int shape)                          /* $A368 */
{
    uint8_t *m = sr();
    o->timer = (o->timer - 1) & 0xFF;
    move(o, m[SR_DIR], o->vx, o->vy);
    if (!--m[SR_BOMB]) { m[SR_BOMB] = 0x3C; bomb_spawn(o); }
    if (m[SR_INDEX] != 0x3F || o->timer != 2) return eye(o, shape);
    o->phase = S_DIVE;                                            /* $A38C */
    o->vx = 0x133; o->vy = 0xD9;
    m[SR_DIR] = (uint8_t)(face(o) | D_DOWN);
    m[SR_BOMB] = 0x42; m[SR_PAUSE] = 0x42; m[SR_LEG] = 3;
    eye_set(o, rd(A_DIVEPH + (unsigned)eye_ph(o)), o->aux & 7);
    TRACE("[circ] frame %u dive\n", (unsigned)cyc_ring_frame);
    return -2;
}
static int run_dive(Obj *o)                                      /* $A3D0 */
{
    uint8_t *m = sr();
    int shape = SH_OPEN;
    if (eye_ph(o) == 0x10) eye_set(o, 0x10, 0);
    if (m[SR_PAUSE]) { --m[SR_PAUSE]; return eye(o, shape); }
    move(o, m[SR_DIR], o->vx, o->vy);
    if (--m[SR_BOMB]) return eye(o, shape);
    m[SR_BOMB] = 0x42;
    int leg = (int8_t)m[SR_LEG];
    m[SR_DIR] ^= (uint8_t)(0x0C ^ rd(A_TURN + (unsigned)leg));
    m[SR_PAUSE] = rd(A_PAUSE + (unsigned)leg);
    if (leg & 1) shot_spawn(o);
    m[SR_LEG] = (uint8_t)(leg - 1);
    if (leg - 1 >= 0) return eye(o, shape);
    o->phase = S_LOOP | 0x40;                                     /* PC $A307 next frame */
    --m[SR_PAUSE];
    return eye(o, shape);
}
static void core(Obj *o)
{
    int d = w5a_ad_run(o);
    if (d) { if (d == 1) ask_layer(o); return; }
    if (b5w_moved_now(o)) return;
    o->right = 0; o->flash = 0;
    uint8_t *m = sr();
    int shape = (int)(o->cls >> 4) == 1 ? SH_OPEN : SH_CLOSED;   /* (last frame's: MM5 $0408 persists) */
    switch (o->phase) {
    case S_WAIT:
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        if (!w5a_freeze_ready(o)) return;
        o->slot = b5w_to_slot8(o->slot);
        b5w_lock_input(1);
        b5w_boss_music(o->stage);
        o->phase = S_REDRAW; o->timer = 0;
        memset(m, 0, SR_COUNT + 1);
        TRACE("[circ] frame %u freeze\n", (unsigned)cyc_ring_frame);
        return;
    case S_REDRAW:                                                /* the redraw of screen $19: 17 frames */
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        b5w_lock_input(1);
        if (++o->timer < 17) return;
        o->phase = S_FADE; m[SR_COUNT] = 0;
        TRACE("[circ] frame %u setup (mode 5, R0 $EA)\n", (unsigned)cyc_ring_frame);
        /* fall through */
    case S_FADE: {
        b5w_lock_input(1);
        W(O_INBOX + o->slot, 0); o->cls = 0;
        int c = m[SR_COUNT];
        mm6x5_bg_chr(o->stage, 0xEA, -1, c == 0 ? 0 : -1);
        if (c <= 12) {
            o->hidden = 1;
            if (!(c & 3)) colours(o, 0x30 - 4 * c, 0);
            if (c == 12) b5w_start_bar(o);
        }
        if (c < 255) m[SR_COUNT] = (uint8_t)(c + 1);
        if (c >= 12 && b5w_fill_bar(o, c)) {
            b5w_lock_input(0);
            setup_children(o);
            start_loop(o);
            TRACE("[circ] frame %u fight\n", (unsigned)cyc_ring_frame);
            shape = loop_move(o, SH_CLOSED);
            break;
        }
        o->hidden = c < 12;
        eye_set(o, 0, 0);
        en_anim_hold(o, SUB_EYE, 0);
        o->hitbox = hb(SH_CLOSED);
        ask_layer(o);
        place_armour(o);
        return;
    }
    case S_LOOP: {
        int r = run_loop(o, shape);
        if (r == -1) { r = loop_move(o, shape); if (r == -2) r = run_dive(o); }
        shape = r;
        break;
    }
    case S_LOOP | 0x40:                                           /* $A307 */
        start_loop(o);                                            /* (then $A368 at once: no pause check) */
        shape = loop_move(o, shape);
        break;
    case S_DIVE: shape = run_dive(o); break;
    default: break;
    }
    o->hitbox = hb(shape);
    int hit = b5w_hits(o, T_CORE, B5W_CIRCRING, shape == SH_OPEN);
    if (hit != B5W_KILLED && w5a_qa_kill()) hit = B5W_KILLED;
    if (hit == B5W_KILLED) { w5a_ad_start(o); ask_layer(o); return; }
    o->flash = 0;
    int contact = b5w_contact(T_CORE) & 15;
    o->cls = (uint8_t)((shape == SH_OPEN ? 0x10 : 0x60) | contact);
    o->hidden = 0;
    en_anim_hold(o, SUB_EYE, eye_ph(o));
    eye_step(o);
    colours(o, 0, b5w_flash_white());
    mm6x5_bg_chr(o->stage, 0xEA, -1, -1);
    ask_layer(o);
    place_armour(o);
    if (w5a_tracing())
        fprintf(stderr, "[circ] f%u st=%d x=%d y=%d i=%02X t=%d bomb=%d pause=%d leg=%d eye=%d/%d dir=%X hp=%d\n",
                (unsigned)cyc_ring_frame, o->phase, px(o->x) & 0xFF, px(o->y), m[SR_INDEX], o->timer, m[SR_BOMB],
                m[SR_PAUSE], (int8_t)m[SR_LEG], eye_ph(o), m[SR_EYEWAIT], m[SR_DIR], o->hp + 1);
    if (w5a_tracing())
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
            if (R(O_TYPE + s) && en_slot_kind(s) == T_CORE && (R(O_PHASE + s) == R_BOMB || R(O_PHASE + s) == R_SHOT))
                fprintf(stderr, "[circ] f%u %s x=%d y=%d\n", (unsigned)cyc_ring_frame, R(O_PHASE + s) == R_BOMB ? "bomb" : "shot",
                        R(O_X + s), R(O_YPAGE + s) ? -1 : R(O_Y + s));
}
static void ai(Obj *o)
{
    if (w5a_ad_child(o)) return;
    switch (o->phase) {
    case R_ARMOUR: armour(o); return;
    case R_LIFT: case R_LIFT_GO: lift(o); return;
    case R_BOMB: bomb(o); return;
    case R_SHOT: shot(o); return;
    default: core(o); return;
    }
}
AiFn w5a_circ_ai(uint8_t type) { return type == T_CORE ? ai : NULL; }
