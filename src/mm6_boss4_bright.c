/* Mega Man 4's Bright Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm4/MM4_BOSSES.md section 0). Body: MM4 type $8B, one kind
 * holding every anim of the fight by MM4 sub-type ($34 idle, $35 leap, $37
 * stomp, $38 fire, $08 the spread shot, $44 the intro pose).
 *
 * bank38 $B53C-$B71D:
 * - INIT: the first action is $B6C8[0] = $35, a leap (set this frame, run
 *   from the next).
 * - IDLE (sub $34): ent_hp 30 -> 0; then face the player; if its OWN hp is
 *   16, 8 or 4 and that tier is not var1 yet -> STOMP; else the shared
 *   range randomizer L_B71E: ($E7+$E4+$E5)&7 + 8 * class (|dx| <64 / <128 /
 *   >=128) into $B6C8 ($35 leap, $38 volley). The action starts next frame.
 * - LEAP (sub $35): yvel 6.EE up, xvel = |dx| / 55 (div16) in its facing;
 *   each frame the gravity move (probe $13: floor y+20 at x -11/0/11;
 *   rising: $14, y+4 at x 0), then the wall probe $34 (x+12, y -20/-4/12/20):
 *   a wall while rising zeroes yvel. Landed -> IDLE (timer 30).
 * - VOLLEY (sub $38): pattern p = random 0-7 ($E6 += $E7), shots left = 3;
 *   faces the player every frame. At anim phase 1 a spread shot ($8C) at
 *   offset $50/$51 (x -/+16, y +8), velocity class $B6E4[p*4+i]; at phase 3
 *   one shot less: none left -> IDLE, else 20 frames in sub $34 (ent_angle)
 *   and sub $38 again. var6 = 3 is decremented before the test, so a volley
 *   is 3 shots (the 4th pattern entry is never used).
 * - STOMP (sub $37, 13 phases of 6 frames): at phase 8 quake_stun = $FF and
 *   18 frames of backdrop strobe ($0610 white while (var2 >> 1) & 1); at
 *   phase $0C -> IDLE.
 * - $8C spread shot (bank38 $B718): flies straight, no terrain, no gravity;
 *   class 0 = 3.EB x + 0.C7 up, 1 = 4.00 x, 2 = 3.EB x + 0.C7 down. Shape
 *   $8F: contact 4, not shootable; weapons do 0 (shots pass through) except
 *   Skull Barrier ($FF: destroyed).
 *
 * Flash Stopper's freeze (MM4 quake_stun, bank3C L_80DA): the player's whole
 * state machine is skipped for 255 frames; being hurt (bank3A L_81CC) or
 * dying clears it. Done as mm6_boss_flash.c's Time Stopper: the player's
 * continuation is swapped for MM6's idle loop 39:8003, and since MM6 checks
 * the player's collisions in his own (frozen) code, the overlap with the
 * body or a shot is tested here and he is let go for a frame to be hurt.
 * The freeze lives in a helper object (the body's type, phase STOP, | 1 once
 * it froze him; slot != 8): vx/vy = his saved continuation, timer = the frames left, aux = the
 * hurt check (0 frozen, hp + 1 = let go to be hit).
 *
 * Children: the role is left in O_HP by the body (init_obj clears a boss-kind
 * object's phase / timer / aux / speeds on its first frame but keeps its hp)
 * and moved to the phase then: SHOT | velocity class, STOP.
 *
 * Body RAM: phase = state | SETUP (the action's set-up ran) | tier << 4
 * (var1: 1 = 16, 2 = 8, 3 = 4); timer = ent_hp (idle) / ent_angle (volley
 * delay) / var2 (stomp flash); aux = frames since the anim started; volley:
 * vx = pattern cursor, vy = shots left; stomp: vx = the saved backdrop. */
#include "mm6_enemies_ai.h"
#include "mm6_weapons.h"
#include <stddef.h>
#include <stdlib.h>

enum { TYPE = 0x8B, SHOT_TYPE = 0x8C };
enum { B_INIT, B_IDLE, B_LEAP, B_VOLLEY, B_STOMP, STATE = 7, SETUP = 0x08, TIER = 0x30 };
enum { SHOT = 0x80, SHOT_GO = 0x10, STOP = 0x40 };     /* children (slot != 8): phase */
#define A_IDLE 0x34
#define A_LEAP 0x35
#define A_STOMP 0x37
#define A_FIRE 0x38
#define A_SHOT 0x08
#define CONTACT 8
#define SHOT_CONTACT 4
#define IDLE_BANK 0x39                                 /* MM6's idle loop 39:8003 */
#define IDLE_HI 0x80
#define IDLE_LO 0x03
/* the backdrop: MM6 uploads the sprite palette buffer after the BG one, and
 * $3F10 mirrors $3F00, so sprite colour 0 ($0370) is the shared backdrop MM4's
 * $0610 is; the BG buffer $0360 is mm6_crossover4.c's (a change there reloads
 * the stage palette) */
#define BACKDROP 0x0370

static int tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int dist_px(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)) & 0xFF; }
static void set_state(Obj *o, int st) { o->phase = (o->phase & TIER) | st; o->aux = 0; }
static int body_alive(const Obj *o)
{
    return R(O_TYPE + 8) == R(O_TYPE + o->slot) && R(O_BANK + 8) == 0x39 && !(R(O_HP + 8) & 0x80);
}

/* ---- the freeze (quake_stun) -------------------------------------------- */
static int player_frozen(void)
{
    return R(O_BANK + 0) == IDLE_BANK && R(O_CONT_HI + 0) == IDLE_HI && R(O_CONT_LO + 0) == IDLE_LO;
}
static void freeze_player(Obj *h)
{
    if (player_frozen() || (int8_t)R(O_HP + 0) <= 0) return;
    h->vx = (int16_t)(R(O_CONT_HI + 0) << 8 | R(O_CONT_LO + 0));
    h->vy = (int16_t)(R(O_BANK + 0) << 8);
    W(O_BANK + 0, IDLE_BANK); W(O_CONT_HI + 0, IDLE_HI); W(O_CONT_LO + 0, IDLE_LO);
}
static void release_player(Obj *h)
{
    if (player_frozen() && (h->vx || h->vy)) {
        W(O_BANK + 0, (uint8_t)(h->vy >> 8)); W(O_CONT_HI + 0, (uint8_t)(h->vx >> 8)); W(O_CONT_LO + 0, (uint8_t)h->vx);
    }
    h->vx = h->vy = 0;
}
/* MM4's contact test (|dx| < W, |dy| < H of the attacker's contact box) against
 * the body ([18, 36]) and the spread shots ([11, 15]); MM6 would not hurt him
 * while he blinks ($A2) */
static int touches_player(void)
{
    int x, y; en_player_pos(&x, &y);
    if (R(0xA2)) return 0;
    for (int s = 8; s <= LAST_SLOT; ++s) {
        if (R(O_TYPE + s) != R(O_TYPE + 8)) continue;
        int w, h;
        if (s == 8) { if (!(R(O_CLASS + 8) & 0x0F)) continue; w = 18; h = 36; }
        else if (R(O_PHASE + s) & SHOT) { w = 11; h = 15; }
        else continue;
        if (abs(x - px(en_get_x(s))) < w && abs(y - px(en_get_y(s))) < h) return 1;
    }
    return 0;
}
static void stopper(Obj *h)
{
    h->cls = 0; h->hidden = 1;
    W(O_INBOX + h->slot, 0);
    if (!body_alive(h) || (int8_t)R(O_HP + 0) <= 0) { release_player(h); h->fate = 2; return; }
    if (h->phase == STOP) { h->phase = STOP | 1; h->aux = 0; h->timer = 0xFF; freeze_player(h); }   /* first frame */
    if (h->aux) {                                       /* let go last frame to be hit */
        int hurt = (int8_t)R(O_HP + 0) < h->aux - 1;
        h->aux = 0;
        if (hurt) { h->vx = h->vy = 0; h->fate = 2; return; }     /* hurt: quake_stun cleared */
        freeze_player(h);
    }
    if (!h->timer) { release_player(h); h->fate = 2; return; }
    --h->timer;
    /* MM4 counts the hurt invincibility ($3C, bank3C L_80CF) before the quake_stun
     * test, so it runs out during the freeze; MM6's ($A2) counts in his frozen code */
    if (player_frozen() && R(0xA2)) W(0xA2, R(0xA2) - 1);
    if (player_frozen() && touches_player()) { h->aux = R(O_HP + 0) + 1; release_player(h); }
}
/* quake_stun = $FF: a new helper, or the running one's 255 frames again */
static void quake(const Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != 8 && R(O_TYPE + s) == R(O_TYPE + 8) && (R(O_PHASE + s) & 0xC0) == STOP) { W(O_TIMER + s, 0xFF); return; }
    int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) & 0xFF, 0);
    if (s < 0) return;
    W(O_HP + s, STOP);
}

/* ---- $8C spread shot ------------------------------------------------------ */
static void shot(Obj *o)
{
    static const int16_t k_vx[3] = {0x3EB, 0x400, 0x3EB}, k_vy[3] = {-0xC7, 0, 0xC7};
    if (!body_alive(o)) { o->fate = 2; return; }
    if (!(o->phase & SHOT_GO)) {                        /* first frame: the class's velocity */
        int c = o->phase & 3;
        o->phase |= SHOT_GO;
        o->vx = o->right ? k_vx[c] : -k_vx[c];
        o->vy = k_vy[c];
        o->aux = 0;
    }
    /* shape $8F: weapons do 0 (shots pass through), Skull Barrier $FF destroys it
     * (mm6_wpn4_skull.c deletes class-$D boss shots) */
    W(O_INBOX + o->slot, 0);
    o->cls = (uint8_t)(0xD0 | SHOT_CONTACT);
    o->hitbox = (uint8_t)en_hitbox(6, 6);
    o->hp = 1;
    en_anim(o, A_SHOT, o->aux, 1);
    o->aux = (o->aux + 1) & 0xFF;
    en_move_free(o);
    if (px(o->y) < -16 || px(o->y) > 0xF8) o->fate = 2;
}

/* ---- body ------------------------------------------------------------------ */
static void settle(Obj *o) { o->timer = 30; o->vx = o->vy = 0; set_state(o, B_IDLE); }   /* L_B625 */

/* L_B724: ($E7+$E4+$E5)&7 + 8 * range class; MM4's LFSR becomes the frame counter
 * mixed with the player's x and our hp */
static int pick(const Obj *o)
{
    static const uint8_t k_act[24] = {0x35, 0x38, 0x35, 0x38, 0x35, 0x38, 0x35, 0x35,
                                      0x35, 0x38, 0x35, 0x38, 0x38, 0x35, 0x38, 0x35,
                                      0x38, 0x35, 0x38, 0x35, 0x38, 0x35, 0x38, 0x38};
    int r = (en_rng4(3) + en_rng4(0) + en_rng4(1)) & 7, d = dist_px(o);   /* L_B724 */
    int c = d >= 0x80 ? 2 : d >= 0x40 ? 1 : 0;
    return k_act[c * 8 + r];
}
static void start(Obj *o, int sub) { set_state(o, sub == A_LEAP ? B_LEAP : B_VOLLEY); }

static void fire(Obj *o)
{
    static const uint8_t k_pat[32] = {0, 1, 2, 0, 0, 2, 1, 0, 1, 0, 2, 0, 1, 2, 0, 0,
                                      0, 1, 2, 0, 2, 0, 1, 0, 2, 1, 0, 0, 1, 2, 0, 0};
    int c = k_pat[o->vx & 31] & 3;
    o->vx++;
    if (c > 2) c = 1;
    int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 16 : -16), (px(o->y) + 8) & 0xFF, o->right);
    if (s >= 0) W(O_HP + s, SHOT | c);                  /* the role (see ai) */
}

static void body(Obj *o)
{
    static const int8_t k_feet[3] = {-11, 0, 11}, k_head[1] = {0}, k_rows[4] = {-20, -4, 12, 20};
    if (en_boss_hits(o) == 2) {
        if ((o->phase & STATE) == B_STOMP && o->timer) { W(BACKDROP, o->vx); W(0x46, 1); }
        return;
    }
    o->cls = (uint8_t)(0x10 | CONTACT);                 /* shape $E3 throughout */
    switch (o->phase & STATE) {
    case B_INIT:                                        /* $B53C: action 0 = $35 leap */
        o->phase = 0; o->timer = 0; o->vx = o->vy = 0;
        start(o, A_LEAP);
        en_anim(o, A_LEAP, 0, 1);
        o->aux = 1;
        break;
    case B_IDLE: {                                      /* $B541 */
        en_anim(o, A_IDLE, o->aux, 1);
        o->aux = (o->aux + 1) & 0xFF;
        if (--o->timer > 0) break;
        o->timer = 0;
        en_face_player(o);
        int hp = o->hp + 1, tier = hp == 16 ? 1 : hp == 8 ? 2 : hp == 4 ? 3 : 0;
        if (tier && tier != (o->phase & TIER) >> 4) {   /* rage stomp, once per tier */
            o->phase = (o->phase & ~TIER) | tier << 4;
            set_state(o, B_STOMP);
            o->timer = 0;
            break;
        }
        start(o, pick(o));
        break;
    }
    case B_LEAP: {                                      /* $B58E set-up, $B5BE air */
        if (!(o->phase & SETUP)) {
            o->phase |= SETUP;
            o->vy = -0x6EE;
            o->vx = dist_px(o) * 256 / 55;              /* div16: lands on the player */
            if (!o->right) o->vx = -o->vx;
        }
        en_anim(o, A_LEAP, o->aux, 1);
        o->aux = (o->aux + 1) & 0xFF;
        int r = o->vy < 0 ? en_fall4(o, 20, 4, k_head, 1) : en_fall4(o, 20, 4, k_feet, 3);
        if (r == 1) { settle(o); break; }
        if (en_walk4(o, 12, k_rows, 4) && o->vy <= 0) o->vy = 0;   /* a wall while rising: drop */
        break;
    }
    case B_VOLLEY: {                                    /* $B5DA set-up, $B5F6 */
        if (!(o->phase & SETUP)) {
            o->phase |= SETUP;
            o->vx = (en_rng4_mix(2, 3, 2) & 7) * 4;           /* ($E6 += $E7) & 7, x4 */
            o->vy = 3;
            o->timer = 0;
        }
        en_face_player(o);
        if (o->timer) {                                 /* ent_angle: 20 frames in sub $34 */
            en_anim(o, A_IDLE, o->aux, 1);
            o->aux = (o->aux + 1) & 0xFF;
            if (--o->timer) break;
            o->aux = 0;                                 /* sub $38 again */
        }
        int d = tick(o, A_FIRE), ph = o->aux / d;
        if (ph == 1) { fire(o); o->aux = 2 * d; }       /* INC ent_anim_phase */
        else if (ph >= 3) {
            if (--o->vy <= 0) { settle(o); en_anim(o, A_IDLE, 0, 1); o->aux = 1; break; }
            o->timer = 20; o->aux = 0;
            en_anim(o, A_IDLE, 0, 1); o->aux = 1;
            break;
        }
        en_anim(o, A_FIRE, o->aux, 0);
        o->aux++;
        break;
    }
    case B_STOMP: {                                     /* $B690, sub $37 */
        int d = tick(o, A_STOMP), ph = o->aux / d;
        if (ph >= 12) { settle(o); en_anim(o, A_IDLE, 0, 1); o->aux = 1; break; }
        if (ph == 8 && !o->timer) {                     /* the stomp: quake_stun $FF, 18-frame flash */
            o->timer = 18;
            o->vx = R(BACKDROP);
            quake(o);
        }
        if (o->timer) {                                 /* white while (var2 >> 1) & 1 */
            int v = o->timer--;
            W(BACKDROP, (v & 2) ? 0x30 : o->vx);
            W(0x46, 1);
        }
        en_anim(o, A_STOMP, o->aux, 0);
        o->aux++;
        break;
    }
    }
}

static void ai(Obj *o)
{
    if (o->slot == 8) { body(o); return; }
    if (!o->phase) { o->phase = o->hp & 0xFF; o->hp = 1; }     /* first frame: the role the body left in hp */
    if ((o->phase & 0xC0) == STOP) stopper(o);
    else shot(o);
}

AiFn mm6_boss4_bright(uint8_t mm4)
{
    return mm4 == TYPE ? ai : NULL;
}
