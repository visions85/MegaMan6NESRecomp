/* MM5 enemies of Stone Man's stage (crossover stage 26; mm6_enemies_ai.h, MM5 section;
 * owners of shared types: tools/crossover/enemies/MM6_OBJECT_NOTES.md section 11).
 * Numbers: tools/crossover/mm5/MM5_ENEMIES_0-3.md (addresses below).
 *
 * $50, MM5's hard hat (the Met of the stage), is the reference for the MM5 AI files:
 * phases in RAM, MM5 anims by MM5 anim id (sub-type), MM5's anim "step moment" (var3
 * reaching the anim's ticks) as a frame count, children ($51 spread shot, $C4 fragment)
 * spawned as the parent's type and told apart by their phase, MM5 speeds converted to
 * ours (+ = right / down), MM5's probes through en_fall4 / en_walk4, MM5's RNG through
 * en_rng4 (MM5 runs MM4's LFSR). */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include <stddef.h>
#include <stdlib.h>

/* ---- shared helpers ------------------------------------------------------ */
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int dy_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(y - px(o->y)); }
/* an MM5 anim phase lasts (ticks + 1) frames: d = en_anim_len / en_anim_frames */
static int anim_tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
/* a weapon hit in the inbox (not the player standing on it: $20-$40) */
static int shot_in(const Obj *o) { uint8_t v = R(O_INBOX + o->slot); return v && v != 0x20 && v != 0x30 && v != 0x40; }

/* ---- $50 hard hat (1D:$A0B8) ----------------------------------------------
 * HIDE (sub $72 held at phase 0, shape $81: contact 4, NOT shootable: shots
 *      bounce): faces the player every frame; a cooldown (var $0468, 0 at spawn,
 *      60 after a cycle) counts down; |dx| < 80 and |dy| < 20 with no cooldown ->
 *      OPEN: phase 1, y 3 px up, shape $C1 (shootable).
 * OPEN (1D:$A0FB, sub $72 phases 1-8, 5 frames each): a player shot touching it
 *      bursts it (it tests the overlap itself before the damage engine: the shot is
 *      used up, it explodes without a drop roll, sound $2B, and 3 fragments $C4
 *      fly out). The last frame of phase 3 fires 3 shots $51 (sub $85, 1.598 px/f
 *      at the angles up-ahead / ahead / down-ahead: F470 row $18); the last frame
 *      of phase 8 closes it: y 3 px down, shape $81, cooldown 60, HIDE.
 * Shot $51 (1C:8CBC: raw straight flight, no terrain): contact 3, not shootable
 *      (shape $86): its tables are 0 (shots pass) but Power Stone's 1 (tink) and Water
 *      Wave / Star Crash's $80, which delete it (wiped5 / class5).
 * Fragment $C4 (1D:$A1A4, sub $73 looping; hp 1, contact 3, shootable): 240 frames
 *      of life, then it explodes; falls with gravity (probe $13: y+4) and on each
 *      landing bounces: r = ($E6 += $E7) & 1, xvel 0.344 / 0.281 px/f (dir 2 left,
 *      1 right, 0 none), yvel 2.83 / 3.47 up; walls (probe $1A/$1B: x+-4) turn it.
 * RAM: phase = state (children: | $80), timer = frames in the state (cooldown in
 * HIDE), aux = fragment life / 2 (MM5 counts 240 in a byte; ours 120 x 2 frames). */
enum { HH_HIDE, HH_OPEN, HH_SHOT = 0x80, HH_FRAG = 0x81 };
#define A_HAT 0x72
#define A_FRAG 0x73
#define A_SHOT 0x85
#define SPEED_DIAG 0x121                  /* F470 row $18 (1.598 px/f): 1.129 on each axis at 45 degrees */
#define SPEED_STRAIGHT 0x199

static void hat_shot(Obj *o)
{
    if (wiped5(o, 0x51)) { o->fate = 2; return; }
    class5(o, 0x51, 3);                   /* shape $86: contact 3, not shootable */
    o->hitbox = (uint8_t)en_hitbox(10, 8);
    en_anim(o, A_SHOT, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);
}
static void hat_frag(Obj *o)
{
    static const int8_t k_x0[1] = {0}, k_row[1] = {0};
    o->cls = 0x10 | 3;                    /* shape $C6: contact 3, shootable */
    o->hitbox = (uint8_t)en_hitbox(12, 10);
    if (hits_self(o, 0xC4)) return;                    /* $C4's own tables, not the hard hat's */
    en_anim(o, A_FRAG, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    if (o->timer & 1 && --o->aux <= 0) { o->fate = 5; SOUND(0x35); return; }   /* life out: A54D */
    int landed = en_fall4(o, 4, -4, k_x0, 1);         /* E7B7, probe $13 / $14 */
    if (landed == 1) {
        int r = en_rng4_mix(2, 3, 2) & 1;              /* $E6 += $E7 (carry 0) */
        o->vy = r ? -0x378 : -0x2D4;                   /* $A1E2/$A1E0: 2.83 / 3.47 up */
        int sp = r ? 0x48 : 0x58;                      /* $A1E4: 0.281 / 0.344 */
        o->vx = o->vx < 0 ? -sp : o->vx > 0 ? sp : (o->right ? sp : -sp);
        if (!(o->phase & 0x40)) o->vx = 0;             /* the fragment with dir 0 */
    } else if (o->vx && en_walk4(o, 4, k_row, 1)) {   /* EA3F probe $1A / $1B: a wall turns it round */
        o->vx = -o->vx; o->right = o->vx > 0;
    }
}
static void hat_burst(Obj *o)
{
    /* 1D:$A103: 3 fragments at its position, dir 2 (left), 1 (right), 0 (none); yvel FF.C0 */
    for (int d = 0; d < 3; ++d) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), d == 1);
        if (s < 0) break;
        en_set_speed(s, d == 0 ? -1 : d == 1 ? 1 : 0, 0x40);
        W(O_PHASE + s, d < 2 ? HH_FRAG | 0x40 : HH_FRAG);    /* $40: moves sideways */
        W(O_AUX + s, 120);
        W(O_HP + s, 1);                   /* $C4: hp 1 */
    }
    o->fate = 5;                          /* A54D: type $01 sub $42 (no drop), sound $2B */
    SOUND(0x35);
}
static void hat_fire(Obj *o)
{
    /* 1D:$A16D: angles 2, 4, 6 facing right (10, 12, 14 facing left) */
    static const int16_t k_vx[3] = {SPEED_DIAG, SPEED_STRAIGHT, SPEED_DIAG}, k_vy[3] = {-SPEED_DIAG, 0, SPEED_DIAG};
    for (int i = 0; i < 3; ++i) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), o->right);
        if (s < 0) break;
        en_set_speed(s, o->right ? k_vx[i] : -k_vx[i], k_vy[i]);
        W(O_PHASE + s, HH_SHOT);
    }
}
static void hard_hat(Obj *o)
{
    if (o->phase == HH_SHOT) { hat_shot(o); return; }
    if ((o->phase & ~0x40) == HH_FRAG) { hat_frag(o); return; }
    int d = anim_tick(o, A_HAT);
    switch (o->phase) {
    case HH_HIDE:
        o->cls = 0x60 | 4;                /* shape $81: contact 4, shots bounce */
        en_face_player(o);
        en_anim_hold(o, A_HAT, 0);
        W(O_INBOX + o->slot, 0);
        if (o->timer) { --o->timer; break; }
        if (dx_player(o) < 80 && dy_player(o) < 20) {
            o->phase = HH_OPEN; o->timer = 0;
            o->y -= 3 << 8;
            en_anim_hold(o, A_HAT, 1);
        }
        break;
    case HH_OPEN: {
        o->cls = 0x10 | 4;                /* shape $C1: contact 4, shootable */
        en_face_player(o);
        if (shot_in(o)) { W(O_INBOX + o->slot, 0); hat_burst(o); return; }
        W(O_INBOX + o->slot, 0);
        int t = o->timer++;               /* phase 1 starts at t = 0 */
        en_anim_hold(o, A_HAT, 1 + t / d);
        if (t == 3 * d - 1) hat_fire(o);  /* the last frame of phase 3 */
        if (t == 8 * d - 1) {             /* the last frame of phase 8: close */
            o->y += 3 << 8;
            o->phase = HH_HIDE; o->timer = 60;
            en_anim_hold(o, A_HAT, 0);
        }
        break;
    }
    default:
        o->fate = 2;
    }
}

/* ---- MM5 engine helpers (fixed bank, read from the MM5 PRG) ------------------ */
#include "mm6_crossover5.h"
#include "mm6_crossover.h"   /* [E5] mm6x_mm5_stage */
static uint8_t fx5(unsigned a) { const uint8_t *p = en_mm5(); return p ? p[(a < 0xE000 ? 0x1Eu : 0x1Fu) * 0x2000u + (a & 0x1FFFu)] : 0; }
static uint8_t bank5(unsigned b, unsigned a) { const uint8_t *p = en_mm5(); return p ? p[b * 0x2000u + (a & 0x1FFFu)] : 0; }
/* MM5's solid rule: the collision nibble's bit 0 (1 wall, 5 / 7 conveyors, F spikes) */
static int solid5(const Obj *o, int dx, int dy) { int c = en4_coll(o->stage, px(o->x) + dx, px(o->y) + dy); return c >= 0 && (c & 1); }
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
static int touching(const Obj *o, int hx, int hy) { return dx_player(o) < hx && dy_player(o) < hy; }
static int spawn_child(Obj *o, int role, int x, int y, int right)
{
    int s = en_spawn(o->stage, o->kd->type, x, y, right);
    if (s >= 0) W(O_PHASE + s, role);
    return s;
}
/* a straight raw flier (1C:8CBC / 8DE2) of MM5 type t: contact c, not shootable (shape $87):
 * class and Water Wave / Star Crash by t's tables (wiped5 / class5) */
static void raw_shot(Obj *o, int t, int anim, int c, int w, int h)
{
    if (wiped5(o, t)) { o->fate = 2; return; }
    class5(o, t, c);
    o->hitbox = (uint8_t)en_hitbox(w, h);
    en_anim(o, anim, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);
}
static const int8_t k_x0[1] = {0}, k_y0[1] = {0}, k_x7[2] = {-7, 7}, k_x5[2] = {-5, 5}, k_y3[2] = {-3, 3},
                    k_y5[2] = {-5, 5}, k_y7[2] = {-7, 7}, k_y11[3] = {-11, 0, 11};

/* ---- $17 ledge-careful walker (1C:$8F5D) -------------------------------------
 * WALK: yvel 1.004 down every frame (no acceleration), probe $0B (y+4, x-7 / x+7); the
 * leading foot's cell solid -> 2.00 px/f by facing (probe $0C: x+-8, y-3 / y+3); no floor
 * ahead or a wall -> WAIT 30 frames, turn round. Anim $2E loops all the time.
 * phase: 0 init, 1 walk, 2 wait; timer = wait; aux = anim clock. */
static void walker17(Obj *o)
{
    if (en_take_hits(o)) return;
    en_anim(o, 0x2E, o->aux, 1);
    o->aux = (o->aux + 1) & 0xFF;
    if (o->phase == 0) { en_face_player(o); o->phase = 1; }
    o->vy = 0x101;
    o->vx = 0;
    en_fall4(o, 4, -4, k_x7, 2);
    if (o->phase == 2) {
        if (++o->timer >= 30) { o->right = !o->right; o->phase = 1; }
        return;
    }
    if (solid5(o, o->right ? 7 : -7, 4)) {
        o->vx = o->right ? 0x200 : -0x200;
        if (!en_walk4(o, 8, k_y3, 2)) return;
    }
    o->vx = 0; o->phase = 2; o->timer = 0;
}

/* ---- $22 Eddie (1D:$ACC2) ------------------------------------------------------
 * WALK (sub $07): gravity + floor (probe $21: y+12, x+-7), on the floor 1.00 px/f toward
 * the player as he spawned (probe $28: x+-8, y-11/0/+11), walls turn him; |dx| < 32 ->
 * OPEN (sub $08, 6 phases of 10 frames; events on var3 == 8): phase 3 throws the item
 * ($57: sub $ADC4[rand & 7], yvel 4.00 up, 1.00 px/f his way, y-12); phase 5 -> sub $07
 * held 80 frames -> sub $09; its phase 2 -> LEAVE: accelerates up by $40 / frame (cap 7)
 * and is gone off the top. Not shootable, no contact. Stage RAM byte 0 = MM5 $5D (an item
 * was given: no more Eddie until the stage is entered again).
 * The item ($57) flies with gravity (probe $23 = y+8, x+-7) and its walk (1.00, walls stop
 * it); landed (or touched by the player) it becomes MM6's own item (E-tank $1D, health $39,
 * weapon $4A, 1-UP $37), which MM6 collects. */
enum { ED_WALK = 1, ED_OPEN, ED_WAIT, ED_FLY, ED_LEAVE, ED_ITEM = 0x80 };
static void become_mm6_item(Obj *o, int t)
{
    size_t n = 0;
    uint8_t *prg = cyc_mod_prg_data_rw(&n);
    if (!prg || n < 0x7E000) { o->fate = 2; return; }
    int s = o->slot;
    W(O_TYPE + s, t);
    W(O_CONT_LO + s, prg[0x742C9 + t]); W(O_CONT_HI + s, prg[0x743C9 + t]);
    W(O_BANK + s, prg[0x744C9 + t]); W(O_SPRBANK + s, prg[0x745C9 + (t >> 4)]);
    W(O_INDEX + s, 0xFF); W(O_INBOX + s, 0);
    o->cls = 0; o->hitbox = 0; o->phase = o->timer = o->aux = 0; o->vx = o->vy = 0;
    o->hidden = 1; o->right = 0; o->fs = -1; o->hp = 0;
}
static void eddie_item(Obj *o)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    int sub = o->aux;
    en_anim(o, sub, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    int landed = en_fall4(o, 8, -8, k_x7, 2);
    if (en_walk4(o, 8, k_y7, 2)) o->vx = 0;
    if (landed == 1 || touching(o, 16, 20)) {
        int t = sub == 0x72 ? 0x1D : sub == 0x74 ? 0x39 : sub == 0x76 ? 0x4A : 0x37;
        en_stage_ram()[0] = 1;
        become_mm6_item(o, t);
    }
}
static void eddie(Obj *o)
{
    if (o->phase == ED_ITEM) { eddie_item(o); return; }
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    int d = anim_tick(o, 0x08);
    switch (o->phase) {
    case 0:
        if (en_stage_ram()[0]) { o->fate = 2; return; }
        en_face_player(o);
        o->vx = o->right ? 0x100 : -0x100;
        o->phase = ED_WALK; o->timer = 0;
        /* fall through */
    case ED_WALK:
        en_anim(o, 0x07, o->timer++, 1);
        if (en_fall4(o, 12, -12, k_x7, 2) == 1 && en_walk4(o, 8, k_y11, 3)) {
            o->vx = -o->vx; o->right = o->vx > 0;
        }
        if (dx_player(o) < 32) { o->phase = ED_OPEN; o->timer = 0; }
        break;
    case ED_OPEN: {
        int t = o->timer++;
        en_anim_hold(o, 0x08, t / d);
        if (t == 3 * d + 8) {                                /* 1D:AD2C: the item */
            int r = en_rng4_mix(1, 3, 3) & 7;               /* $E7 = $E5 + $E7 */
            int s = spawn_child(o, ED_ITEM, px(o->x), px(o->y) - 12, o->right);
            if (s >= 0) { en_set_speed(s, o->right ? 0x100 : -0x100, -0x400); W(O_AUX + s, bank5(0x1D, 0xADC4 + (unsigned)r)); }   /* 1D:$ADC4: the item */
        }
        if (t == 5 * d + 8) { o->phase = ED_WAIT; o->timer = 0; }
        break;
    }
    case ED_WAIT:
        en_anim_hold(o, 0x07, 0);
        if (++o->timer >= 80) { o->phase = ED_FLY; o->timer = 0; }
        break;
    case ED_FLY: {
        int t = o->timer++, d9 = anim_tick(o, 0x09);
        en_anim(o, 0x09, t, 1);
        if (t == 2 * d9) { o->phase = ED_LEAVE; o->vy = 0; o->vx = 0; }
        break;
    }
    case ED_LEAVE:
        en_anim(o, 0x09, o->timer++, 1);
        o->vy -= 0x40; if (o->vy < -0x700) o->vy = -0x700;
        o->vx = 0;
        en_move_free(o);
        if (px(o->y) < 4) o->fate = 2;
        break;
    default: o->fate = 2;
    }
}

/* ---- $2B cannon with rear armour (1C:$9950) + $2C its shot -------------------
 * Never turns (it faces the player at spawn). IDLE: sub $56 held on phase 0, 120 frames;
 * FIRE: phases 1-6 (10 frames each, events on var3 == 8): phase 3 fires $2C (sub $57,
 * contact 4, not shootable: shots pass, Water Wave / Star Crash delete it; 2.00 px/f) from
 * (+-12, +4); phase 6 -> IDLE. Armour (1C:99CB): a player shot from behind tinks. Here:
 * while the player is behind it, every shot bounces (class 6; MM5 tests the shot's own
 * position, nearly always the player's side).
 * phase: 0 init, 1 idle, 2 fire, $80 shot; timer = frames. */
enum { CN_IDLE = 1, CN_FIRE, CN_SHOT = 0x80 };
static void cannon(Obj *o)
{
    if (o->phase == CN_SHOT) { raw_shot(o, 0x2C, 0x57, 4, 10, 8); return; }
    if (o->phase == 0) { en_face_player(o); o->phase = CN_IDLE; o->timer = 0; }
    int x, y; en_player_pos(&x, &y);
    int behind = o->right ? x < px(o->x) : x > px(o->x);
    o->cls = (behind ? 0x60 : 0x10) | 5;
    if (en_take_hits(o)) return;
    int d = anim_tick(o, 0x56);
    if (o->phase == CN_IDLE) {
        en_anim_hold(o, 0x56, 0);
        if (++o->timer >= 120) { o->phase = CN_FIRE; o->timer = d; }
        return;
    }
    int t = o->timer++;
    en_anim_hold(o, 0x56, t / d);
    if (t == 3 * d + 8) {
        int s = spawn_child(o, CN_SHOT, px(o->x) + (o->right ? 12 : -12), px(o->y) + 4, o->right);
        if (s >= 0) en_set_speed(s, o->right ? 0x200 : -0x200, 0);
    }
    if (t == 6 * d + 8) { o->phase = CN_IDLE; o->timer = 0; }
}

/* ---- $2E drop lift (1C:$9649) ------------------------------------------------
 * One-way platform. The spawn code (c = code & 7, read from MM5's list at its screen / x
 * / y) picks the path: angle c * 2 at F470 row $08 (2.00 px/f), travel $96D4[c & 1] (64 /
 * 56 frames). WAIT until the player stands on it; MOVE (raw, the rider carried); then 30
 * frames still; FALL: raw y + gravity $40, no terrain, until off the screen.
 * phase: 0 init, 1 wait, 2 move, 3 pause, 4 fall; timer = frames; aux = c. */
static int lift_code(const Obj *o)
{
    const M4Layout *L = mm6x5_layout(mm6x_mm5_stage(o->stage));   /* [E5] castle stages too */
    int page = px(o->x) >> 8, x = px(o->x) & 255, y = px(o->y), sb = mm6x_mm5_stage(o->stage), best = -1, bd = 1 << 20;   /* [E5] castle stages too */
    if (!L || page >= L->pages) return 2;
    int scr = L->screen[page];
    for (int i = 0; i < 128; ++i) {
        int s = bank5(sb, 0xAA00 + i);
        if (s == 0xFF) break;
        if (s != scr || bank5(sb, 0xAA80 + i) != x) continue;
        int dd = abs(bank5(sb, 0xAB00 + i) - y);
        if (dd < bd) { bd = dd; best = bank5(sb, 0xAB80 + i); }
    }
    return best < 0 ? 2 : best & 7;
}
static void drop_lift(Obj *o)
{
    int32_t x0 = o->x, y0 = o->y;
    int on = en_rider(o);
    en_oneway(o);
    o->hitbox = (uint8_t)en_hitbox(32, 16);
    en_anim(o, 0x52, o->timer, 1);
    switch (o->phase) {
    case 0:
        o->aux = lift_code(o);
        o->phase = 1; o->timer = 0; o->vx = o->vy = 0;
        o->right = 0;
        return;
    case 1:
        ++o->timer;
        if (on) {
            f470(&o->vx, &o->vy, o->aux * 2, 0x08);
            o->phase = 2;
            o->timer = bank5(0x1C, 0x96D4 + (o->aux & 1));
        }
        return;
    case 2:
        en_move_free(o);
        if (--o->timer <= 0) { o->phase = 3; o->timer = 30; o->vx = o->vy = 0; }
        break;
    case 3:
        if (--o->timer <= 0) { o->phase = 4; o->vy = 0x100; }
        break;
    case 4:
        en_move_free(o);
        o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        break;
    }
    en_carry(o, on, x0, y0);
}

/* ---- $53 dormant rock (1D:$A2B9) -----------------------------------------------
 * IDLE (sub $74): |dx| < 80 and |dy| < 16 -> WAKE (sub $75, 5-frame phases): end of
 * phase 0 -> y + 4; end of phase 2 -> sub $76, faces the player once -> WALK: gravity +
 * floor (probe $13), on the floor 2.00 px/f (probe $1A: x+-4), never mirrored, walls turn
 * it. hp 1, contact 3, shootable all along.
 * phase: 0 idle, 1 wake, 2 walk; timer = frames; vx sign = direction. */
static void rock53(Obj *o)
{
    if (en_take_hits(o)) return;
    o->right = 0;
    switch (o->phase) {
    case 0:
        en_anim(o, 0x74, o->timer++, 1);
        if (dx_player(o) < 80 && dy_player(o) < 16) { o->phase = 1; o->timer = 0; }
        break;
    case 1: {
        int d = anim_tick(o, 0x75), t = o->timer++;
        en_anim_hold(o, 0x75, t / d);
        if (t == d - 1) o->y += 4 << 8;
        if (t == 3 * d - 1) {
            int x, y; en_player_pos(&x, &y);
            o->vx = x > px(o->x) ? 0x200 : -0x200;
            o->phase = 2; o->timer = 0;
        }
        break;
    }
    case 2: {
        en_anim(o, 0x76, o->timer++, 1);
        int v = o->vx;
        if (en_fall4(o, 4, -4, k_x0, 1) == 1) {
            o->vx = v;
            if (en_walk4(o, 4, k_y0, 1)) v = -v;
        }
        o->vx = v;
        break;
    }
    }
}

/* ---- $56 ceiling pod (1D:$A37A) + $55 its shot ---------------------------------
 * DORMANT: sub $79 held on phase 0, contact 4, not shootable (tables 1: shots tink); $0468 counts to 120 ->
 * the anim runs (4-frame phases); last frame of phase 5 -> sub $7A, shootable, HOMING
 * (aims at once). HOMING: the player touching it -> RISE 1 px/f up for 60 frames; else
 * every 32nd frame re-aims (ECC2 -> F470 row $38, 0.5 px/f), raw move; a countdown
 * from 120 fires $55 (sub $7B, contact 3, not shootable: tables 0, shots pass, but Power
 * Stone tinks and Water Wave / Star Crash delete it) from y+8, aimed, 2.00 px/f.
 * phase: 0 dormant, 1 waking, 2 homing, 3 rise, $80 shot; timer = $0468 (count up, then
 * the shot countdown); aux = re-aim counter (rise: frames left). */
enum { PD_DORM, PD_WAKE, PD_HOME, PD_RISE, PD_SHOT = 0x80 };
static void pod_aim(Obj *o) { f470(&o->vx, &o->vy, angle5(o, 0), 0x38); }
static void pod(Obj *o)
{
    if (o->phase == PD_SHOT) { raw_shot(o, 0x55, 0x7B, 3, 10, 8); return; }
    o->right = 0;
    switch (o->phase) {
    case PD_DORM:
        class5(o, 0x56, 4);               /* shape bit 6 clear, tables nonzero: shots tink */
        W(O_INBOX + o->slot, 0);
        en_anim_hold(o, 0x79, 0);
        if (++o->timer >= 120) { o->phase = PD_WAKE; o->aux = 0; }
        break;
    case PD_WAKE: {
        class5(o, 0x56, 4);               /* shape bit 6 clear, tables nonzero: shots tink */
        W(O_INBOX + o->slot, 0);
        int d = anim_tick(o, 0x79), t = ++o->aux;
        en_anim_hold(o, 0x79, t / d);
        if (t == 6 * d - 1) { o->phase = PD_HOME; o->aux = 0; pod_aim(o); }
        break;
    }
    case PD_HOME:
    case PD_RISE:
        o->cls = 0x10 | 4;
        if (en_take_hits(o)) return;
        en_anim(o, 0x7A, R(0xF3), 1);
        if (o->phase == PD_RISE) {
            o->y -= 0x100;
            if (--o->aux <= 0) { o->phase = PD_HOME; o->aux = 0; }
            break;
        }
        if (touching(o, 14, 18)) { o->phase = PD_RISE; o->aux = 60; break; }
        if (!(++o->aux & 31)) pod_aim(o);
        en_move_free(o);
        if (--o->timer <= 0) {
            o->timer = 120;
            int s = spawn_child(o, PD_SHOT, px(o->x), px(o->y) + 8, 0);
            if (s >= 0) { int vx, vy; f470(&vx, &vy, angle5(o, 8), 0x08); en_set_speed(s, vx, vy); }
        }
        break;
    default: o->fate = 2;
    }
}

/* ---- $63 ceiling dropper (1D:$A90A) + $8C its blast ----------------------------
 * HANG (sub $1D) until |dx| < 48 -> sub $1E, FALL: gravity + floor (probe $17: y+8,
 * x+-7); landed: sub $1F, faces the player, RUN: on the floor 2.00 px/f (probe $1C: x+-8,
 * y-7 / y+7); a wall -> it becomes the blast $8C: contact 5 (shape $8B, 20 x 24) for its
 * 18-frame explosion, 9 puffs every 2 frames at the offsets $10-$18 (MM6's small
 * explosion here: the $42 blast anim of bank $12 clashes with $63's own $42).
 * phase: 0 init, 1 hang, 2 fall, 3 run, 4 blast, $80 puff. */
enum { DR_HANG = 1, DR_FALL, DR_RUN, DR_BLAST, DR_PUFF = 0x80 };
static void dropper(Obj *o)
{
    if (o->phase == DR_PUFF) { o->cls = 0; o->fate = 5; return; }
    if (o->phase == DR_BLAST) {
        o->cls = 0xD0 | 5;
        o->hitbox = (uint8_t)en_hitbox(40, 48);
        o->hidden = 1;
        W(O_INBOX + o->slot, 0);
        static const int8_t k_off[9][2] = {{0, 0}, {12, -12}, {-12, 12}, {-16, 0}, {16, 0}, {-12, -12}, {12, 12}, {0, -16}, {0, 16}};
        int t = o->timer++;
        if (!(t & 1) && t / 2 < 9) spawn_child(o, DR_PUFF, px(o->x) + k_off[t / 2][0], px(o->y) + k_off[t / 2][1], 0);
        if (t >= 18) o->fate = 2;
        return;
    }
    if (en_take_hits(o)) return;
    switch (o->phase) {
    case 0: o->phase = DR_HANG; /* fall through */
    case DR_HANG:
        en_anim(o, 0x1D, 0, 1);
        if (dx_player(o) < 48) { o->phase = DR_FALL; o->vy = 0x100; }
        break;
    case DR_FALL:
        en_anim(o, 0x1E, 0, 1);
        if (en_fall4(o, 8, -8, k_x7, 2) == 1) { en_face_player(o); o->phase = DR_RUN; o->timer = 0; }
        break;
    case DR_RUN:
        en_anim(o, 0x1F, o->timer++, 1);
        o->vx = 0;
        if (en_fall4(o, 8, -8, k_x7, 2) == 1) {
            o->vx = o->right ? 0x200 : -0x200;
            if (en_walk4(o, 8, k_y7, 2)) { o->phase = DR_BLAST; o->timer = 0; o->vx = 0; }
        }
        break;
    }
}

/* ---- $68 slow homing flier (1D:$AB25) --------------------------------------------
 * Every 16 frames (the first included) aims at the player (ECC2 -> F470 row $38, 0.5
 * px/f); raw move; anim $92. timer = $0468. */
static void flier68(Obj *o)
{
    if (en_take_hits(o)) return;
    o->right = 0;
    en_anim(o, 0x92, o->timer, 1);
    if (!(o->timer & 15)) f470(&o->vx, &o->vy, angle5(o, 0), 0x38);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);
}

/* ---- $BD rock thrower (1C:$9DDB) + $BE its rock + $5E the shatter --------------
 * IDLE: sub $90 held on phase 0, faces the player; its last rock gone -> THROW (phases
 * 1-5 of 10 frames, events on var3 == 8): phase 2 throws $BE (sub $91, hp 2, contact
 * 6, shootable) from y-24: yvel 5.67 up, xvel by |dx| (1C:854D: >= 128 3.31, >= 80 2.21,
 * >= 32 1.32, else 0.71); phase 5 -> IDLE. The rock: gravity + floor (probe $07: y+6,
 * x+-5), walls (probe $0E: x+-6) -> it shatters ($5E sub $92: contact 5, not shootable,
 * until its anim ends).
 * phase: 0 idle, 1 throw, $80 rock (first frame), $81 rock, $82 shatter; aux = rock slot + 1. */
enum { RT_IDLE, RT_THROW, RT_ROCK0 = 0x80, RT_ROCK, RT_SHATTER };
static void thrower(Obj *o)
{
    if (o->phase == RT_ROCK0) { o->hp = 2; o->phase = RT_ROCK; o->timer = 0; }
    if (o->phase == RT_ROCK) {
        o->cls = 0x10 | 6;
        o->hitbox = (uint8_t)en_hitbox(18, 16);
        if (hits_self(o, 0xBE)) return;   /* $BE's own tables, not the thrower's */
        en_anim(o, 0x91, 0, 1);
        int v = o->vx;
        int l = en_fall4(o, 6, -6, k_x5, 2);
        o->vx = v;
        if (l == 1 || en_walk4(o, 6, k_y5, 2)) { o->phase = RT_SHATTER; o->timer = 0; o->vx = o->vy = 0; }
        return;
    }
    if (o->phase == RT_SHATTER) {
        o->cls = 0xD0 | 5;
        W(O_INBOX + o->slot, 0);
        en_anim(o, 0x92, o->timer, 0);
        if (++o->timer >= en_anim_len(o, 0x92)) o->fate = 2;
        return;
    }
    if (en_take_hits(o)) return;
    en_face_player(o);
    int d = anim_tick(o, 0x90);
    if (o->phase == RT_IDLE) {
        en_anim_hold(o, 0x90, 0);
        int s = o->aux - 1;
        if (s < FIRST_SLOT || R(O_TYPE + s) != R(O_TYPE + o->slot) || (R(O_PHASE + s) & 0xFE) != RT_ROCK0) {
            o->aux = 0; o->phase = RT_THROW; o->timer = d;
        }
        return;
    }
    int t = o->timer++;
    en_anim_hold(o, 0x90, t / d);
    if (t == 2 * d + 8) {
        int s = spawn_child(o, RT_ROCK0, px(o->x), px(o->y) - 24, o->right);
        if (s >= 0) {
            int dx = dx_player(o), v = dx >= 128 ? 0x350 : dx >= 80 ? 0x235 : dx >= 32 ? 0x153 : 0xB5;
            en_set_speed(s, o->right ? v : -v, -0x5AB);
            o->aux = s + 1;
        }
    }
    if (t == 5 * d + 8) { o->phase = RT_IDLE; o->timer = 0; }
}

AiFn mm6_ai5_stone(uint8_t mm5)
{
    switch (mm5) {
    case 0x17: return walker17;
    case 0x22: return eddie;
    case 0x2B: return cannon;
    case 0x2E: return drop_lift;
    case 0x50: return hard_hat;
    case 0x53: return rock53;
    case 0x56: return pod;
    case 0x63: return dropper;
    case 0x68: return flier68;
    case 0xBD: return thrower;
    default: return NULL;
    }
}

/* once per frame while the stage is in play (stage-wide state: en_stage_ram() bytes 0-14;
 * byte 0 = MM5 $5D, Eddie's item given) */
void mm6_tick5_stone(void)
{
}
