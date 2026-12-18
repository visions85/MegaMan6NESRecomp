/* MM5 enemies of Wave Man's stage (crossover stage 25; mm6_enemies_ai.h, MM5 section;
 * owners of shared types: tools/crossover/enemies/MM6_OBJECT_NOTES.md section 11).
 * Numbers: tools/crossover/mm5/MM5_ENEMIES_0-3.md, checked against the MM5 code (addresses
 * below).
 *
 * Types written here: $27 water spout, $0E bubble platform spawner + its $0D platforms, $1F
 * buoy, $35 jet-ski flyer + its $37 shot, $3D surface crawler (also Gyro), $5F hopper, $64
 * shot-reactive turret + its $65 / $9B shots (also Gyro), $44 mid-boss Octoper OA (BG body
 * on the split layer). The $23 arms are mm6_enemies5_gravity.c's.
 * [J] $05 pipe entrance and $42 jet-ski start: the objects here, the player states they start
 * (MM5 $0B, $0D, 4, $0E) in mm6_jetski5.c.
 *
 * RAM: phase = state (bit 7: a child; W_INIT = the first frame done), timer = frames in
 * the state, aux = a per-type counter / child slot. */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include "mm6_crossover5.h"
#include "mm6_crossover.h"   /* [E5] mm6x_mm5_stage */
#include "mm6_layer4.h"
#include "cyc_core.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* [J] mm6_jetski5.c: the player-state set pieces ($05 pipe, $42 jet ski) */
int mm6_ski5_vscreen(int page);
int mm6_ski5_begin(void);
void mm6_ski5_board(int x, int y);
int mm6_ski5_pipe(int x, int y);
void mm6_ski5_tick(void);

/* ---- shared helpers ------------------------------------------------------ */
static int pl_x(void) { int x, y; en_player_pos(&x, &y); return x; }
static int pl_y(void) { int x, y; en_player_pos(&x, &y); return y; }
static int dx_player(const Obj *o) { return abs(pl_x() - px(o->x)); }
static int dy_player(const Obj *o) { return abs(pl_y() - px(o->y)); }
static int anim_tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
/* MM5 contact box |dx| < cx, |dy| < cy (fixed $F0F1 / $F0B1) as an MM6 box around the
 * player's 8 x 12 half size: for objects that only touch (shots pass through them) */
static int hb_contact(int cx, int cy)
{
    int w = 2 * (cx - 8), h = 2 * (cy - 12);
    return en_hitbox(w < 4 ? 4 : w, h < 4 ? 4 : h);
}
static int g5_code(const Obj *o)
{
    const M4Layout *L = mm6x5_layout(mm6x_mm5_stage(o->stage));   /* [E5] castle stages too */
    const uint8_t *m = en_mm5();
    int x = px(o->x), y = px(o->y), page = x >> 8;
    if (!L || !m || page < 0 || page >= L->pages || L->screen[page] < 0) return -1;
    int vs = mm6_ski5_vscreen(page);                     /* [J] the jet-ski rooms' virtual screens */
    if (vs < 0) vs = (uint8_t)L->screen[page];
    const uint8_t *b = m + (unsigned)(mm6x_mm5_stage(o->stage)) * 0x2000u, *t = m + 0x1Bu * 0x2000u;   /* [E5] castle stages too */
    for (int i = 0; i < 128 && b[0x0A00 + i] != 0xFF; ++i) {
        int c = b[0x0B80 + i];
        if (b[0x0A00 + i] == vs && b[0x0A80 + i] == (x & 255) && b[0x0B00 + i] == y && c < 0xC0 &&
            t[0x1AD2 + c] == o->kd->type)
            return c;
    }
    return -1;
}
static int g5_flags(int code) { return code < 0 || !en_mm5() ? 0 : en_mm5()[0x1Bu * 0x2000u + 0x1A42u + (unsigned)code]; }
static int g5_screen(const Obj *o)
{
    const M4Layout *L = mm6x5_layout(mm6x_mm5_stage(o->stage));   /* [E5] castle stages too */
    int page = px(o->x) >> 8;
    if (!L || page < 0 || page >= L->pages) return -1;
    int vs = mm6_ski5_vscreen(page);
    return vs >= 0 ? vs : (uint8_t)L->screen[page];
}
/* MM5 fixed ECC2: the 16-way angle to the player (0 up, 4 right, 8 down, 12 left) */
static int angle16(const Obj *o)
{
    int dy = pl_y() - px(o->y), dx = pl_x() - px(o->x), y = 0;
    int a = abs(dy) & 0xFF, b = abs(dx) & 0xFF;
    if (dy < 0) y = 4;
    if (dx < 0) y += 2;
    if (b < a) { int t = a; a = b; b = t; ++y; }
    int f = 0;
    if ((b >> 2) < a) { f = 1; if ((b >> 1) < a) f = 2; }
    const uint8_t *m = en_mm5();                         /* fixed $ED2B */
    return m ? m[0x1Fu * 0x2000u + 0x0D2Bu + (unsigned)(y * 4 + f)] & 15 : 0;
}
/* MM5 fixed F470: velocity of speed row `row` at angle a (tables $F49E / $F4EE, dir $ED4B) */
static void f470(int slot, int a, int row)
{
    if (!en_mm5()) return;
    const uint8_t *f = en_mm5() + 0x1Fu * 0x2000u - 0xE000u;
    int i = (a & 7) | row, dir = f[0xED4B + (a & 15)];
    int mx = f[0xF4EE + i] << 8 | f[0xF49E + i], my = f[0xF4EE + (i ^ 4)] << 8 | f[0xF49E + (i ^ 4)];
    en_set_speed(slot, dir & 1 ? mx : dir & 2 ? -mx : 0, dir & 4 ? my : dir & 8 ? -my : 0);
}
static int solid5(const Obj *o, int dx, int dy)
{
    int c = en4_coll(o->stage, px(o->x) + dx, px(o->y) + dy);
    return c > 0 && (c & 1);
}
/* a raw-flying child of MM5 type t: contact c, not shootable (shape $87), anim id looping;
 * class and Water Wave / Star Crash by t's tables (wiped5 / class5) */
static void raw_shot(Obj *o, int t, int id, int c)
{
    if (wiped5(o, t)) { o->fate = 2; return; }
    class5(o, t, c);
    o->hitbox = (uint8_t)en_hitbox(10, 8);                /* shape $87 */
    en_anim(o, id, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);
}
enum { W_INIT = 0x40 };

/* ---- $27 water spout (1D:AB3F) ------------------------------------------------
 * HIDDEN (anim $59 held at phase 0, no contact): a cooldown (60 after a spout) runs down,
 * then it waits for |dx| < 32 and |dy| < 24. EMERGE (anim $59, 3-frame phases): at each
 * phase's var3 2: y -= 8 8 0 0, shape $9B $9C $9C $9C; phase 3 -> SPOUT (anim $95) 7 times
 * round (its phase 3's var3 2 counts) -> RETRACT (anim $91, 5-frame phases): shape $A0, y -4
 * at once; at each phase's var3 4: y -= 7 1 0 0 0 -28, shape $A3 $A3 $A3 0 0 0; phase 5 ->
 * HIDDEN. Contact 4 by shape; never shootable (shots pass through). timer = frames in the
 * state; aux = SPOUT loops left / HIDDEN cooldown. */
enum { SP_HIDDEN = 0, SP_EMERGE, SP_SPOUT, SP_RETRACT };
static void spout_shape(Obj *o, int sh)
{
    switch (sh) {
    case 0x9B: o->cls = 0xD0 | 4; o->hitbox = (uint8_t)hb_contact(10, 18); break;
    case 0x9C: o->cls = 0xD0 | 4; o->hitbox = (uint8_t)hb_contact(10, 24); break;
    case 0xA0: o->cls = 0xD0 | 4; o->hitbox = (uint8_t)hb_contact(11, 20); break;
    case 0xA3: o->cls = 0xD0 | 4; o->hitbox = (uint8_t)hb_contact(11, 14); break;
    default: o->cls = 0; break;
    }
}
static void spout(Obj *o)
{
    static const uint8_t k_up[4] = {8, 8, 0, 0}, k_sh1[4] = {0x9B, 0x9C, 0x9C, 0x9C};
    static const int8_t k_up2[6] = {7, 1, 0, 0, 0, -28};
    static const uint8_t k_sh2[6] = {0xA3, 0xA3, 0xA3, 0, 0, 0};
    W(O_INBOX + o->slot, 0);
    if (!(o->phase & W_INIT)) { o->phase = W_INIT | SP_HIDDEN; o->timer = 0; o->aux = 0; o->vx = 0; }
    int sh = (o->vx >> 8) & 0xFF;
    int t = o->timer;
    switch (o->phase & 3) {
    case SP_HIDDEN:
        sh = 0;
        en_anim_hold(o, 0x59, 0);
        if (o->aux) { --o->aux; break; }
        if (dx_player(o) < 0x20 && dy_player(o) < 0x18) { o->phase = W_INIT | SP_EMERGE; o->timer = 0; }
        break;
    case SP_EMERGE: {
        int d = anim_tick(o, 0x59);
        en_anim(o, 0x59, t, 0);
        if (t % d == 2 && t / d < 4) {
            int p = t / d;
            o->y -= k_up[p] << 8; sh = k_sh1[p];
            if (p == 3) { o->phase = W_INIT | SP_SPOUT; o->timer = 0; o->aux = 7; break; }
        }
        o->timer = t + 1;
        break;
    }
    case SP_SPOUT: {
        int d = anim_tick(o, 0x95);
        en_anim(o, 0x95, t, 1);
        o->timer = t + 1;
        if (t % (4 * d) == 3 * d + 1 && --o->aux <= 0) {   /* phase 3 at var3 2 (var3 1 on the first frame) */
            o->phase = W_INIT | SP_RETRACT; o->timer = 0;
            o->y -= 4 << 8; sh = 0xA0;
        }
        break;
    }
    case SP_RETRACT: {
        int d = anim_tick(o, 0x91);
        en_anim(o, 0x91, t, 0);
        o->timer = t + 1;
        if (t % d == d - 1 && t / d < 6) {
            int p = t / d;
            o->y -= k_up2[p] * 256; sh = k_sh2[p];
            if (p == 5) { o->phase = W_INIT | SP_HIDDEN; o->timer = 0; o->aux = 60; }
        }
        break;
    }
    }
    spout_shape(o, sh);
    o->vx = sh << 8;                                       /* the shape is kept in vx */
}

/* ---- $0E bubble platform spawner (05:A2EA) and the $0D platforms (05:A216 / A284) ------
 * The spawner (invisible) starts at index $A371[screen] (screen 8: 0, 9 / 10: 2); the first
 * platform after 80 frames, then one every 81: at its own y, x $E8 $B8 $88 $58 $28 by index,
 * kind B A B B A. Kind A (sub $63, shape 0): grows (anim $63, 13-frame phases; already at
 * phase 4 off screen 8); at phase 4: anim $64, y -20, a one-way platform rising 0.5 px/f;
 * probe $18 (y-8, x +-7) solid -> pops (anim $84); while the player stands on it (|dx| < 16,
 * 16 <= his height above < 20) anim $5C and he rides it. Kind B (sub $65, shape 5): anim
 * $65 one phase, then anim $66, y -4, rising 1.00 px/f; probe $14 (y-4) solid -> pops (anim
 * $5D); stood on (|dx| < 12, 8 <= height < 16): pops 30 frames later.
 * spawner: phase W_INIT, timer = countdown, aux = index. platform: phase role | $10 rising,
 * timer = clock / pop countdown, aux = $80 once stood on. */
enum { BP_SPAWNER = 0, BP_A = 0x81, BP_B = 0x82, BP_POPA = 0x83, BP_POPB = 0x84, BP_RISE = 0x10 };
/* en_stage_ram(): WV_RIDE the slot + 1 of the rising bubble the player last stood on; WV_LPH / WV_LAUX
 * that bubble's phase and aux when an up scroll started on it (for its stand-in) */
enum { WV_RIDE = 8, WV_LPH = 9, WV_LAUX = 10 };
static void bubble_pop(Obj *o)
{
    int id = o->phase == BP_POPA ? 0x84 : 0x5D;
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (o->timer >= anim_tick(o, id)) { o->fate = 2; return; }   /* phase 1's frame id 0 despawns */
    en_anim_hold(o, id, 0);
    ++o->timer;
}
static void bubble(Obj *o)
{
    int role = o->phase & ~BP_RISE, b = role == BP_B;
    if (role == BP_POPA || role == BP_POPB) { bubble_pop(o); return; }
    int x, y; en_player_pos(&x, &y);
    int32_t x0 = o->x, y0 = o->y;
    int on = en_rider(o);
    W(O_INBOX + o->slot, 0);
    if (!(o->phase & BP_RISE)) {                           /* growing */
        o->cls = 0;
        int id = b ? 0x65 : 0x63, d = anim_tick(o, id), p = (o->timer / d) + (o->aux & 0x7F);
        en_anim_hold(o, id, p);
        ++o->timer;
        if (b ? p >= 1 : p >= 4) {
            o->phase |= BP_RISE; o->timer = 0; o->aux = 0;
            o->y -= (b ? 4 : 20) << 8;
            o->vy = b ? -0x100 : -0x80;
        }
        return;
    }
    o->cls = CLS_ONEWAY;
    o->hitbox = (uint8_t)(b ? en_hitbox(8, 8) : en_hitbox(16, 16));
    o->y += o->vy;
    if (b ? solid5(o, 0, -4) : (solid5(o, -7, -8) || solid5(o, 7, -8))) {
        o->phase = b ? BP_POPB : BP_POPA; o->timer = 0; o->cls = 0;
        en_carry(o, on, x0, y0);
        return;
    }
    en_carry(o, on, x0, y0);
    int h = px(o->y) - 1 - y, stood = abs(x - px(o->x)) < (b ? 12 : 16) && h >= (b ? 8 : 16) && h < (b ? 16 : 20);
    if (b) {
        en_anim(o, 0x66, o->timer, 1);
        if (o->aux) { if (--o->aux == 0x80) { o->phase = BP_POPB; o->timer = 0; o->cls = 0; return; } }
        else if (stood || on) o->aux = 0x80 | 30;
        if (stood || on) en_stage_ram()[WV_RIDE] = (uint8_t)(o->slot + 1);
        o->timer = (o->timer + 1) & 0xFF;
    } else {
        if (stood || on) { en_anim_hold(o, 0x5C, 0); en_stage_ram()[WV_RIDE] = (uint8_t)(o->slot + 1); }
        else en_anim(o, 0x64, o->timer, 1);
        o->timer = (o->timer + 1) & 0xFF;
    }
    if (px(o->y) < 8) { o->phase = b ? BP_POPB : BP_POPA; o->timer = 0; o->cls = 0; }
}
static void bubbles(Obj *o)
{
    static const uint8_t k_x[5] = {0xE8, 0xB8, 0x88, 0x58, 0x28}, k_b[5] = {1, 0, 1, 1, 0};
    if (o->phase & 0x80) { bubble(o); return; }
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (!(o->phase & W_INIT)) {
        int sc = g5_screen(o);
        o->phase = W_INIT; o->timer = 80; o->aux = sc == 8 ? 0 : 2;
    }
    if (--o->timer > 0) return;
    o->timer = 81;
    int i = o->aux % 5, x = (px(o->x) & ~255) + k_x[i];
    o->aux = (i + 1) % 5;
    int s = en_spawn(o->stage, o->kd->type, x, px(o->y), 0);
    if (s < 0) return;
    W(O_PHASE + s, k_b[i] ? BP_B : BP_A);
    if (!k_b[i] && g5_screen(o) != 8) W(O_AUX + s, 4);    /* kind A starts grown off screen 8 */
}

/* MM5's ride up (fixed $CD57): with the player above y 8 on a platform ($37 set) the screen
 * scrolls up, and the scroll keeps the ridden platform and moves it along ($CE97 skips the
 * object clear, $CEE0 -> $D04F). MM6 scrolls up only on a ladder and its transition deletes every
 * object: mm6_jetski5.c's up-scroll hooks ask mm6_wave_bubble_ridden() (the bubble's slot, or -1)
 * and after the scroll mm6_wave_bubble_lift() puts a rising kind-A bubble under him at the
 * ridden one's x (the stand-in for MM5's carried platform). */
int mm6_wave_bubble_ridden(void)
{
    uint8_t *r = en_stage_ram();
    int s = r[WV_RIDE] - 1;
    if (s < FIRST_SLOT || s > LAST_SLOT || !R(O_TYPE + s)) return -1;
    int ph = R(O_PHASE + s), b = ph == (BP_B | BP_RISE);
    if ((ph != (BP_A | BP_RISE) && !b) || R(O_YPAGE + s) || R(O_YPAGE)) return -1;
    int h = R(O_Y + s) - R(O_Y), dx = abs(((int)R(O_XPAGE + s) << 8 | R(O_X + s)) - pl_x());
    if (b ? dx >= 12 || h < 6 || h >= 18 : dx >= 16 || h < 14 || h >= 22) return -1;
    r[WV_LPH] = (uint8_t)ph; r[WV_LAUX] = R(O_AUX + s);
    return s;
}
int mm6_wave_bubble_lift(int x, int y)      /* x world px, y his screen y after the scroll */
{
    uint8_t *r = en_stage_ram();
    int b = r[WV_LPH] == (BP_B | BP_RISE), dy = b ? 13 : 19;   /* where he stood on it */
    if (y + dy >= 0xF0) y = 0xEF - dy;
    int s = en_spawn(25, 0x0E, x, y + dy, 0);
    if (s < 0) return -1;
    W(O_PHASE + s, b ? BP_B | BP_RISE : BP_A | BP_RISE); W(O_TIMER + s, 0); W(O_AUX + s, b ? r[WV_LAUX] : 0);
    W(O_VY + s, 0xFF); W(O_VYSUB + s, b ? 0x00 : 0x80);    /* rising 1.00 / 0.50 px/f */
    en_stage_ram()[WV_RIDE] = (uint8_t)(s + 1);
    return s;
}

/* ---- $1F buoy (1C:90FA = RTS) -------------------------------------------------
 * No AI: anim $35 loops on the water; hp 3, contact 4, shootable. */
static void buoy(Obj *o)
{
    en_anim(o, 0x35, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_take_hits(o);
}

/* ---- $35 jet-ski flyer (1C:9D59) and its $37 shot (1C:8DE2) -----------------------
 * Code $17: faces left, flies right 1.00 px/f (in MM5 the 3 px/f autoscroll makes it come
 * at the player). Code $28: faces right, starts at the camera's left edge, flies right
 * 4.00 px/f and every 60 frames fires a $37 (anim $5B) at (+16, +4), 8 px/f right, contact
 * 2, not shootable (tables 0: shots pass; Water Wave / Star Crash $80 delete it). Anim $50; hp 2, contact 4. No terrain. timer = fire countdown. */
enum { FL_FLY = 0, FL_SHOT = 0x85 };
static void flyer(Obj *o)
{
    if (o->phase == FL_SHOT) { raw_shot(o, 0x37, 0x5B, 2); return; }
    if (!(o->phase & W_INIT)) {
        int c = g5_code(o), fast = c == 0x28;
        o->phase = W_INIT | (fast ? 1 : 0); o->timer = 60;
        o->right = fast;
        o->vx = fast ? 0x400 : 0x100; o->vy = 0;
        if (fast) o->x = (int32_t)(CAM_X + 8) << 8;      /* x = camera ($F9:$FC), kept on our screen */
    }
    en_anim(o, 0x50, R(0xF3), 1);
    en_move_free(o);
    if ((o->phase & 1) && --o->timer <= 0) {
        o->timer = 60;
        int s = en_spawn(o->stage, o->kd->type, px(o->x) + 16, px(o->y) + 4, 1);
        if (s >= 0) { en_set_speed(s, 0x800, 0); W(O_PHASE + s, FL_SHOT); }
    }
    en_take_hits(o);
}

/* ---- $3D surface crawler (1D:A1E6) ---------------------------------------------------
 * Crawls round block edges at 0.5 px/f, pressing on its surface at 1.5 px/f. dir: bit0
 * right / bit1 left (start: hflip ? right : left), bit2 down / bit3 up (start: down).
 * FLOOR (A20F): move down 1.5 (probe 7: y+6, x +-5): contact -> move along x 0.5 (probe $0E:
 * x+-6, y +-5), a wall -> vertical dir flipped, WALL state; no floor (an edge): y += 2,
 * horizontal dir reversed, WALL. WALL (A228): move x 1.5 toward the wall: a wall -> move
 * along y 0.5 by dir (probe 7 / 8), blocked -> horizontal dir reversed and FLOOR / CEILING
 * by the vertical dir; no wall (its end) -> vertical dir flipped, x += 2 in the horizontal
 * dir, FLOOR / CEILING. CEILING (A266): move up 1.5 (probe 8: y-6): contact -> along x, a
 * wall -> vertical flipped, WALL; none -> horizontal reversed, WALL, y -= 2. Its hflip never
 * changes. hp 1, contact 6; the buster tinks (only Charge Kick / Beat hurt it).
 * phase = W_INIT | state; aux = dir. */
enum { CR_FLOOR = 0, CR_WALL, CR_CEIL };
static int cr_v(Obj *o, int dir, int v)                    /* E747 / E780: 1 = blocked */
{
    int dn = (dir & 4) != 0;
    o->y += dn ? v : -v;
    int e = dn ? 6 : -6;
    if (solid5(o, -5, e) || solid5(o, 5, e)) {
        int y = px(o->y) + e;
        o->y = (int32_t)(dn ? (y & ~15) - 1 - e : (y | 15) + 1 - e) << 8;
        return 1;
    }
    return 0;
}
static int cr_h(Obj *o, int dir, int v)                    /* EA3F: 1 = blocked */
{
    int r = (dir & 1) != 0;
    o->x += r ? v : -v;
    int e = r ? 6 : -6;
    if (solid5(o, e, -5) || solid5(o, e, 5)) {
        int x = px(o->x) + e;
        o->x = (int32_t)(r ? (x & ~15) - 1 - e : (x | 15) + 1 - e) << 8;
        return 1;
    }
    return 0;
}
static void crawler(Obj *o)
{
    if (!(o->phase & W_INIT)) {
        int c = g5_code(o);
        o->right = (g5_flags(c) & 0x20) != 0;
        o->aux = (o->right ? 1 : 2) | 4;
        if (c >= 0 && en_mm5()[0x1Bu * 0x2000u + 0x1BF2u + (unsigned)c] == 0x05) o->aux |= 0x10;   /* [E5] spawn sub $05 (Wily 1's codes $3C-$3E / $7F) */
        o->phase = W_INIT | CR_FLOOR;
        /* [E5] the spawn's xvel (1B:$9D12[code] -> $9DAA / $9DA2): along the edge at xvel, pressing at xvel + 1.00
         * (1D:$A1E6 copies xvel to yvel, then INC $03F0 / $03C0 around the probes); codes with index 0 crawl at 1.00 */
        unsigned vi = c >= 0 ? en_mm5()[0x1Bu * 0x2000u + 0x1D12u + (unsigned)c] & 7 : 5;
        o->vx = en_mm5()[0x1Bu * 0x2000u + 0x1DAAu + vi] << 8 | en_mm5()[0x1Bu * 0x2000u + 0x1DA2u + vi];
    }
    int dir = o->aux, st = o->phase & 3, v = o->vx, fast = o->vx + 0x100;   /* [E5] was 0.50 / 1.50 for every code */
    en_anim(o, dir & 0x10 ? 0x05 : 0x06, R(0xF3), 1);   /* [E5] the spawn's sub (1B:$9BF2[code]) */
    if (st == CR_FLOOR || st == CR_CEIL) {
        int hit = cr_v(o, st == CR_FLOOR ? 4 : 8, fast);
        if (hit) {
            if (cr_h(o, dir, v)) { dir ^= 0x0C; st = CR_WALL; }
        } else {
            o->y += (st == CR_FLOOR ? 2 : -2) << 8;
            dir ^= 3; st = CR_WALL;
        }
    } else {
        if (cr_h(o, dir, fast)) {
            if (cr_v(o, dir, v)) { dir ^= 3; st = dir & 8 ? CR_CEIL : CR_FLOOR; }
        } else {
            dir ^= 0x0C;
            o->x += (dir & 1 ? 2 : -2) << 8;
            st = dir & 8 ? CR_CEIL : CR_FLOOR;
        }
    }
    o->aux = dir; o->phase = W_INIT | st;
    en_take_hits(o);
}

/* ---- $5F hopper (1D:A68C) -------------------------------------------------------------
 * xvel 0.707 the way it faced at spawn, never re-aimed; jumps at once (yvel 5.656 up).
 * Airborne: anim held, gravity + floor (probe $17: y+8, x -7 / +7), raw x. Landed: anim
 * phase 1 runs; phase 2's step (var3 4) -> jumps again. Anim $93; hp 1, contact 4. */
static void hopper(Obj *o)
{
    static const int8_t k_xs[2] = {-7, 7};
    if (!(o->phase & W_INIT)) {
        o->phase = W_INIT; o->timer = 0; o->aux = 0;
        en_face_player(o);
        o->vx = o->right ? 0xB5 : -0xB5; o->vy = -0x5A8;
    }
    if (o->phase & 1) {                                    /* landed */
        int d = anim_tick(o, 0x93), t = o->timer++;
        en_anim_hold(o, 0x93, 1 + t / d);
        if (t == 2 * d - 1) { o->phase = W_INIT; o->vy = -0x5A8; o->aux = 2; }
    } else {
        en_anim_hold(o, 0x93, o->aux);
        if (en_fall4(o, 8, -8, k_xs, 2) == 1) { o->phase = W_INIT | 1; o->timer = 0; }
        else o->x += o->vx;
    }
    en_take_hits(o);
}

/* ---- $64 shot-reactive turret (1D:AC0F) and its $65 / $9B shots -------------------------
 * Faces the player every frame. IDLE (anim $96): a player shot inside its enlarged box
 * (shape $E6: |dx| < 72 - 5, |dy| < 28 - 10) -> REACT (anim $97, 6 phases): at phase 0's
 * last frame it fires $65 (anim $9E, hp 1, contact 2, shootable) at (-+12, -2), 4 px/f; at
 * phase 5's last frame back to IDLE. A counter runs to 120 (not on a firing frame): then,
 * if its last $65 is gone, a $9B (anim $9F, contact 2, not shootable: tables 0, shots pass;
 * Water Wave / Star Crash $80 delete it) at (-+12, +8), 2 px/f.
 * hp 2, contact 2. phase = W_INIT | 1 reacting; timer = react clock; aux = counter;
 * vx low byte = the last $65's slot. */
enum { TR_SHOT1 = 0x86, TR_SHOT2 = 0x87 };
static int shot_near(const Obj *o, int w, int h)
{
    for (int s = 1; s <= 7; ++s) {
        if (!R(O_TYPE + s) || !R(O_CLASS + s)) continue;
        if (abs(px(en_get_x(s)) - px(o->x)) < w && abs(px(en_get_y(s)) - px(o->y)) < h) return 1;
    }
    return 0;
}
static void react_shot1(Obj *o)
{
    o->cls = 0x10 | 2;
    o->hitbox = (uint8_t)en_hitbox(10, 8);                /* shape $C7 */
    if (!(o->phase & 0x40)) { o->phase |= 0x40; o->hp = 1; }
    if (hits_self(o, 0x65)) return;                       /* $65's own tables ($64's differ) */
    en_anim(o, 0x9E, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);
}
static void reactor(Obj *o)
{
    if (o->phase == TR_SHOT2) { raw_shot(o, 0x9B, 0x9F, 2); return; }
    if ((o->phase & ~0x40) == TR_SHOT1) { react_shot1(o); return; }
    if (!(o->phase & W_INIT)) { o->phase = W_INIT; o->timer = 0; o->aux = 0; o->vx = 0; }
    en_face_player(o);
    int fired = 0;
    if (!(o->phase & 1) && shot_near(o, 72 - 5, 28 - 10)) { o->phase = W_INIT | 1; o->timer = 0; }
    if (o->phase & 1) {
        int d = anim_tick(o, 0x97), t = o->timer++;
        en_anim(o, 0x97, t, 0);
        if (t == d - 1) {
            int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 12 : -12), px(o->y) - 2, o->right);
            if (s >= 0) { en_set_speed(s, o->right ? 0x400 : -0x400, 0); W(O_PHASE + s, TR_SHOT1); o->vx = s; }
            fired = 1;
        }
        if (t == 6 * d - 1) { o->phase = W_INIT; o->timer = 0; }
    } else en_anim(o, 0x96, R(0xF3), 1);
    if (!fired && ++o->aux >= 120) {
        o->aux = 0;
        int p = o->vx & 0xFF;
        if (!(p >= FIRST_SLOT && p <= LAST_SLOT && R(O_TYPE + p) == R(O_TYPE + o->slot) && (R(O_PHASE + p) & ~0x40) == TR_SHOT1)) {
            int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 12 : -12), px(o->y) + 8, o->right);
            if (s >= 0) { en_set_speed(s, o->right ? 0x200 : -0x200, 0); W(O_PHASE + s, TR_SHOT2); }
        }
    }
    en_take_hits(o);
}

/* ---- $44 mid-boss Octoper OA (03:A4CF) ---------------------------------------------------
 * MM5: the body is BG. Its picture is MM5 screen 68 (layout $10) drawn into nametable 2 by
 * the screen job ($1E = $80, $23 = $44), shown above IRQ line $8F (handler 5) with the scroll
 * x = $C0 - x, y = $A0 - y; below it the room's own rows from 144 at x 0. BG CHR R0 / R1 =
 * $7C / $7E during the fight (restored to $84 / $7A by the death transform $AE). BG rows 0-2
 * fade in from 03:$A64A (4 steps of 8 frames, colours - $30 .. 0).
 * Moves raw: xvel 0.25 px/f, yvel 1.00 px/f, starting left | up; every 80 frames: a shot
 * (only while y < $59) and the vertical dir flipped; every 320 frames: a shot and the
 * horizontal dir flipped. The shot: type $4E (anim $B5 of bank $12), at (x - $38, y + $28),
 * aimed (F470 row $28), contact 3. Its weak spot: player shots are tested at (x - 32, y - 8)
 * with shape 0 (buster box 11 x 10); hp 20, only the buster hurts (1). The body touches with
 * shape $A7 (48 x 76), contact 4. Death -> transform $AE (BG rows 0-2 black, the split and
 * CHR back), here MM6's big explosion.
 * Here: the split layer (mm6_layer4.h) with screen 68; the weak spot is a child (class 1,
 * it holds the hp); BG CHR is poked into CHR-RAM ($7C / $7E from the MM5 CHR-ROM) and put
 * back when it dies or is gone (tick). The palette fade and the shot need what this file
 * cannot do (see oct_pal / OC_SHOT).
 * body: phase = W_INIT | state; timer = vertical counter (80); aux = fade step / horizontal
 * counter low; vx / vy = speeds; hp = horizontal counter high. eye: phase OC_EYE. */
enum { OC_FADE = 0, OC_MOVE, OC_DEAD, OC_EYE = 0x88, OC_SHOT = 0x89 };
/* en_stage_ram(): WV_CHR 1 while the Octoper's CHR is in; WV_R0 / WV_R1 the room's BG banks it replaced;
 * WV_POST 1 after its death while the camera is still on its page WV_PAGE (BG rows 0-2 black, as $AE),
 * 2 for up to WV_WAIT frames after it left that page (until the next room's colours come) */
enum { WV_CHR = 0, WV_SLOT = 1, WV_TYPE = 2, WV_R0 = 3, WV_R1 = 4, WV_POST = 5, WV_PAGE = 6, WV_WAIT = 7 };   /* 8-10: WV_RIDE.. */
#define OCT_SCREEN 68
/* the MM5 palette rows 0-2 of the fight (03:$A64A) minus a fade step; the framework owns MM5
 * BG colours ($0360 is checked against its own record every frame), so this goes through
 * mm6x5_bg_row when the framework provides it (weak: absent = the stage's colours stay) */
void mm6x5_bg_row(int k, int row, const uint8_t c[3]) __attribute__((weak));
static void oct_pal(const Obj *o, int minus)
{
    if (!mm6x5_bg_row || !en_mm5()) return;
    const uint8_t *p = en_mm5() + 0x03u * 0x2000u + 0x064Au;
    for (int r = 0; r < 3; ++r) {
        uint8_t c[3];
        for (int i = 0; i < 3; ++i) { int v = p[4 * r + 1 + i] - minus; c[i] = (uint8_t)(v < 0 ? 0x0F : v); }
        mm6x5_bg_row(o->stage, r, c);
    }
}
/* the BG bank pair (even 1 KB banks) CHR-RAM holds now, into r[WV_R0] / r[WV_R1]; $84 / $7A ($AE) when none matches */
static void oct_save_chr(uint8_t *r)
{
    const uint8_t *m = en_mm5();
    size_t len = 0;
    const uint8_t *ram = cyc_chr_ram(&len);
    r[WV_R0] = 0x84; r[WV_R1] = 0x7A;
    if (!m || !ram || len < 0x1000) return;
    for (int reg = 0; reg < 2; ++reg)
        for (int b = 0; b < 0x100; b += 2)
            if (!memcmp(ram + reg * 0x800, m + 0x40000u + (unsigned)b * 0x400u, 0x800)) { r[WV_R0 + reg] = (uint8_t)b; break; }
}
static void oct_black(int k)
{
    static const uint8_t blk[3] = {0x0F, 0x0F, 0x0F};
    if (!mm6x5_bg_row) return;
    for (int row = 0; row < 3; ++row) mm6x5_bg_row(k, row, blk);
}
static void oct_chr(int r0, int r1);
/* MM5 sets $55 for the fight (A4DE): its room change check (fixed $CB5F) is off until the death,
 * so the player stays on the screen; MM6 changes rooms from screen x 242 on: hold him at 232 */
static void oct_hold_player(void)
{
    int lim = CAM_X + 232;
    if (px(en_get_x(0)) <= lim) return;
    W(O_XPAGE + 0, (uint8_t)(lim >> 8)); W(O_X + 0, (uint8_t)lim);
}
/* $AE (and the Octoper gone any other way): the room's R0 / R1 back, BG rows 0-2 black until the room is left */
static void oct_end(uint8_t *r, int k)
{
    r[WV_CHR] = 0;
    oct_chr(r[WV_R0], r[WV_R1]);
    oct_black(k);
    r[WV_POST] = 1; r[WV_PAGE] = (uint8_t)(CAM_X >> 8);
}
static void oct_chr(int r0, int r1)
{
    const uint8_t *m = en_mm5();
    size_t len = 0;
    const uint8_t *ram = cyc_chr_ram(&len);
    if (!m || !ram || len < 0x1000) return;
    for (int reg = 0; reg < 2; ++reg) {
        const uint8_t *src = m + 0x40000u + (unsigned)((reg ? r1 : r0) & 0xFE) * 0x400u;
        for (int i = 0; i < 0x800; ++i)
            if (ram[reg * 0x800 + i] != src[i]) cyc_mod_chr_poke((uint16_t)(reg * 0x800 + i), src[i]);
    }
}
static void oct_layer(const Obj *o)
{
    int sx = (0xC0 - px(o->x)) & 0xFF, sy = (0xA0 - (px(o->y) & 0xFF)) & 0xFF;
    int y3 = (sy + 16) % 240;          /* rows above the octopus (96) are empty: lines 0-15 need no x */
    Mm6x4Layer l = {.top = 1, .y = (uint8_t)(sy % 240), .screen = OCT_SCREEN, .nsplit = 2,
                    .split = {{.line = 16, .layer = 1, .y = (uint8_t)y3, .x = (uint8_t)sx},
                              {.line = 144, .layer = 0, .y = 144, .cam = 1}}};
    mm6x4_layer(o->stage, &l);
}
static void oct_eye(Obj *o)
{
    int p = o->aux;
    o->hidden = 1;
    o->cls = 0x10;                                         /* shootable, no contact of its own */
    o->hitbox = (uint8_t)en_hitbox(22, 20);                /* shape 0 against the buster: 11 x 10 */
    if (p < FIRST_SLOT || p > LAST_SLOT || R(O_TYPE + p) != R(O_TYPE + o->slot) || (R(O_PHASE + p) & 3) != OC_MOVE) {
        o->fate = 2; return;
    }
    if (en_take_hits(o) == 2) {                            /* $809D: hp out -> the body's transform */
        o->fate = 2;
        W(O_PHASE + p, W_INIT | OC_DEAD);
    }
}
static void oct_shot(Obj *o)
{
    o->cls = 0xD0 | 3;
    o->hitbox = (uint8_t)en_hitbox(10, 8);
    W(O_INBOX + o->slot, 0);
    en_anim(o, 0xB5, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);
    if (px(o->y) < 0 || px(o->y) >= 0xF0) o->fate = 2;  /* 1D:B472: off the screen vertically */
}
static void oct_fire(const Obj *o)
{
    /* A60E: only while y < $59; needs the shot's anim ($B5 of bank $12), not in this kind */
    if (px(o->y) >= 0x59 || !en_anim_frames(o, 0xB5)) return;
    int s = en_spawn(o->stage, o->kd->type, px(o->x) - 0x38, px(o->y) + 0x28, 0);
    if (s < 0) return;
    W(O_PHASE + s, OC_SHOT);
    Obj t = *o; t.x = (int32_t)(px(o->x) - 0x38) << 8; t.y = (int32_t)(px(o->y) + 0x28) << 8;
    f470(s, angle16(&t), 0x28);
}
static void octoper(Obj *o)
{
    if (o->phase == OC_EYE) { oct_eye(o); return; }
    if (o->phase == OC_SHOT) { oct_shot(o); return; }
    uint8_t *r = en_stage_ram();
    W(O_INBOX + o->slot, 0);
    if (!(o->phase & W_INIT)) { o->phase = W_INIT | OC_FADE; o->timer = 0; o->aux = 0; o->hp = 0; }
    o->cls = 0xD0 | 4;                                     /* shape $A7: contact, the body is never hit */
    o->hitbox = (uint8_t)hb_contact(48, 76);
    en_anim(o, 0x62, R(0xF3), 1);
    int st = o->phase & 3;
    if (st == OC_DEAD) {
        oct_end(r, o->stage);
        o->fate = 3;
        return;
    }
    if (!r[WV_CHR]) oct_save_chr(r);
    oct_hold_player();
    r[WV_CHR] = 1; r[WV_POST] = 0; r[WV_SLOT] = (uint8_t)o->slot; r[WV_TYPE] = R(O_TYPE + o->slot);
    oct_chr(0x7C, 0x7E);
    oct_layer(o);
    if (st == OC_FADE) {                                   /* A51F: 4 steps of 8 frames, -$30 .. 0 */
        if (o->timer) { --o->timer; return; }
        oct_pal(o, 0x30 - 0x10 * o->aux);
        o->timer = 8 - 1;
        if (++o->aux < 4) return;
        o->phase = W_INIT | OC_MOVE;                       /* A550 */
        o->vx = -0x40; o->vy = -0x100;                     /* dir $0A: left | up */
        o->timer = 80; o->aux = 0x40; o->hp = 1;           /* 320 = $0140 */
        int s = en_spawn(o->stage, o->kd->type, px(o->x) - 32, px(o->y) - 8, 0);
        if (s >= 0) { W(O_PHASE + s, OC_EYE); W(O_AUX + s, o->slot); }
        return;
    }
    /* MOVE (A582) */
    en_move_free(o);
    if (--o->timer <= 0) { oct_fire(o); o->timer = 80; o->vy = -o->vy; }
    int c = (o->hp << 8 | o->aux) - 1;
    if (c <= 0) { oct_fire(o); c = 0x140; o->vx = -o->vx; }
    o->aux = c & 0xFF; o->hp = c >> 8;
    /* the weak spot follows (x - 32, y - 8); a lost one comes back */
    int found = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT && !found; ++s)
        if (R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == OC_EYE && R(O_AUX + s) == o->slot) {
            int x = px(o->x) - 32, y = px(o->y) - 8;
            W(O_XPAGE + s, x >> 8); W(O_X + s, x); W(O_Y + s, y);
            found = 1;
        }
    (void)found;
}

/* ---- [J] $05 pipe entrance (0A:A69F) and $42 jet-ski start (05:A4AC) -------------------
 * Both are set pieces of the player (mm6_jetski5.c). $05: invisible; when the player (in state 0)
 * touches it (MM5 contact box 16 x 20) he goes into the pipe at its position; deleted. $42: the
 * docked ski (anim $10, facing right); its first frame with the player in state 0 starts the
 * auto-walk ($0D) and from then on it waits for his touch (16 x 20), puts him on itself and is
 * deleted. Phase SK_LEFT ($8A): the ski he leaves on screen 64 (MM5 type $1E sub $10, 1C:8A63 = RTS:
 * no AI, anim $10 rocking until it scrolls away). */
enum { SK_WAIT = W_INIT, SK_ARMED = W_INIT | 1, SK_LEFT = 0x8A };
static int touching(const Obj *o) { return dx_player(o) < 16 && dy_player(o) < 20; }
static void pipe_entrance(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    o->cls = 0; o->hidden = 1;
    if (touching(o) && mm6_ski5_pipe(px(o->x), px(o->y))) o->fate = 2;
}
static void jetski(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    o->cls = 0; o->right = 1;
    en_anim(o, 0x10, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    if (o->phase == SK_LEFT) return;
    if (o->phase != SK_ARMED) { o->phase = SK_WAIT; if (mm6_ski5_begin()) o->phase = SK_ARMED; return; }
    if (touching(o)) { mm6_ski5_board(px(o->x), px(o->y)); o->fate = 2; }
}

AiFn mm6_ai5_wave(uint8_t mm5)
{
    switch (mm5) {
    case 0x05: return pipe_entrance;
    case 0x42: return jetski;
    case 0x0E: return bubbles;
    case 0x1F: return buoy;
    case 0x27: return spout;
    case 0x35: return flyer;
    case 0x3D: return crawler;
    case 0x44: return octoper;
    case 0x5F: return hopper;
    case 0x64: return reactor;
    default: return NULL;
    }
}

/* once per frame while the stage is in play (stage-wide state: en_stage_ram() bytes 0-14):
 * - the Octoper gone (died, scrolled away, the player died): the room's BG CHR back (MM6's
 *   restart does not reload CHR-RAM that holds no stage bank), BG rows 0-2 black as its $AE;
 * - they stay black while the camera is on its page (the next room's own colours come with the
 *   room change: MM6's restart record of that page, the jet-ski rooms' palette programs). */
void mm6_tick5_wave(void)
{
    mm6_ski5_tick();                                       /* [J] pipe ride, jet ski */
    uint8_t *r = en_stage_ram();
    int black = R(0x0361) == 0x0F && R(0x0365) == 0x0F && R(0x0369) == 0x0F;
    if (r[WV_POST] == 1) {
        if (R(0x51) || (CAM_X >> 8) != r[WV_PAGE]) { r[WV_POST] = 2; r[WV_WAIT] = 60; }
        else if (!black) oct_black(24 + 1);
    }
    if (r[WV_POST] == 2) {
        /* the room left: the next room's palette programs (the jet-ski rooms') bring its colours
         * in (a full reload now would also restart row 3's water animation: a grey flash); if
         * none does within a second, the room's own colours back through the framework */
        if (!black) r[WV_POST] = 0;
        else if (!--r[WV_WAIT]) { r[WV_POST] = 0; if (mm6x5_bg_row) mm6x5_bg_row(24 + 1, 0, NULL); }
    }
    if (!r[WV_CHR]) return;
    int s = r[WV_SLOT];
    if (s >= FIRST_SLOT && s <= LAST_SLOT && R(O_TYPE + s) == r[WV_TYPE] &&
        (R(O_PHASE + s) == (W_INIT | OC_MOVE) || R(O_PHASE + s) == (W_INIT | OC_FADE))) return;
    oct_end(r, 24 + 1);
}
