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
 *      (shape $86: shots bounce off it).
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
    o->cls = 0x60 | 3;                    /* shape $86: contact 3, shots bounce off */
    o->hitbox = (uint8_t)en_hitbox(10, 8);
    en_anim(o, A_SHOT, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);
    W(O_INBOX + o->slot, 0);
}
static void hat_frag(Obj *o)
{
    static const int8_t k_x0[1] = {0}, k_row[1] = {0};
    o->cls = 0x10 | 3;                    /* shape $C6: contact 3, shootable */
    o->hitbox = (uint8_t)en_hitbox(12, 10);
    if (en_take_hits(o)) return;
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

AiFn mm6_ai5_stone(uint8_t mm5)
{
    switch (mm5) {
    case 0x50: return hard_hat;
    default: return NULL;
    }
}

/* once per frame while the stage is in play (stage-wide state: en_stage_ram() bytes 0-14) */
void mm6_tick5_stone(void)
{
}
