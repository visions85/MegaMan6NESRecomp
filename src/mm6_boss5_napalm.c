/* Mega Man 5's Napalm Man in MM6 (crossover stage 30; see mm6_enemies_ai.h, MM5 section,
 * and tools/crossover/mm5/MM5_BOSSES.md section 6). Body: MM5 type $89, one kind holding
 * every anim of the fight by MM5 sub-type ($32 stand, $33 jump, $34 missile volley, $35
 * bomb throw, $39 missile, $36 bomb, $42 explosion / puff, $3A the intro pose MM6's intro
 * object shows). The reference is mm6_boss5_charge.c.
 *
 * 08:$A000-$A1CD and 1C:$9066 (read from the ROM; MM5 anim phase = t / d, tick = t % d):
 * - CHOOSE ($A000): |dx| < $50 -> BOMBS (sub $35), else MISSILES (sub $34, 3 volleys);
 *   both run on in the same frame.
 * - MISSILES ($A02D): faces the player every frame. At tick 2 of phase 5 a missile (type
 *   $8A, shape $A3, sub $39, offset $46 / $47 = x -8 / +8, y -8, Napalm's direction,
 *   3.00 px/f); at tick 2 of phase $0B one volley less; after the third, sub $32 and 10
 *   frames, then the JUMP with 8592 Y2 (yvel $04.E6, xvel (|dx| / 2) / 39).
 * - BOMBS ($A0E0): faces the player. At tick 8 of phase 0 two bombs (type $8B, shape $85,
 *   sub $36): offset $49 / $4B (x 0, y -16) aimed with 8550 Y0 at |dx| from the bomb, and
 *   $48 / $4A (x +16 / -16, y -16) at |dx| - 32 (when |dx| >= 32). At tick 8 of phase 2:
 *   sub $32, then WAIT until no bomb is left; face the player, the JUMP with 8592 Y0
 *   (yvel $05.AB, xvel |dx| / 45).
 * - JUMP ($A0AC, sub $33): phase 0 (crouch) runs; phase 1 held in the air: gravity, probe
 *   $1C (y +-16), x in the facing direction, probe $1E (x +-12). Landing: phase 2, at its
 *   tick 8 -> CHOOSE.
 * - Missile ($8A, 08:$A18D): raw x moves; touching the player (its box: |dx| < 11,
 *   |dy| < 14) it becomes an explosion $8C (shape $80: contact 5, box 16 x 16).
 * - Bomb ($8B, 08:$A1AA): gravity, probe $13 (y +-4), wall probe $1A (x +-4); landing or
 *   touching the player (|dx| < 12, |dy| < 16): explosion $BC (shape $8B: contact 4, box
 *   24 x 24).
 * - Explosion (1C:$9066): anim $42 (5 phases of 3 frames, then deleted), harmful for its
 *   life; 9 puffs (type $01 sub $42, harmless) at offsets $10-$18: 1 at once, then 2
 *   every 2 frames. MM5's sound $2B is not played (MM6 ids only).
 * - Missiles, bombs and explosions: not shootable, tables 0: shots pass; Water Wave and Star
 *   Crash ($80 in the missile's and bomb's tables) delete those two (wiped5 / class5).
 * - Body: shape $CB (contact 5, shootable, hitbox 24 x 24) throughout.
 *
 * RAM. Body (slot 8): phase = state, timer = anim t, aux = sub index (bits 0-1) | volleys
 * (bits 2-3) | the 10-frame wait (bits 4-7). Children (any other slot): phase = $80 | role,
 * timer = frames, aux = puffs spawned (explosions). */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include "mm6_weapons.h"
#include <stddef.h>
#include <stdlib.h>

enum { BODY = 8 };
enum { N_CHOOSE, N_MISSILES, N_BOMBS, N_WAIT, N_JUMP };
enum { MISSILE = 0x80, BOMB = 0x81, EXPL_M = 0x82, EXPL_B = 0x83, PUFF = 0x84 };
#define A_STAND 0x32
#define A_JUMP 0x33
#define A_VOLLEY 0x34
#define A_THROW 0x35
#define A_BOMB 0x36
#define A_MISSILE 0x39
#define A_EXPL 0x42
#define EXPL_LEN 15                                      /* 5 phases of 3 frames, then "end" */
#define CONTACT 5
#define FIX(a) (0x1Fu * 0x2000u + ((unsigned)(a) - 0xE000u))   /* MM5 fixed bank 1F in en_mm5() */
#define B1C(a) (0x1Cu * 0x2000u + ((unsigned)(a) - 0x8000u))
static const uint8_t k_sub[4] = {A_STAND, A_JUMP, A_VOLLEY, A_THROW};
static const int8_t k_zero[1] = {0};

static int tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int dx_of(int x) { int px_, py; en_player_pos(&px_, &py); return abs(px_ - x) & 0xFF; }   /* EC94 */
static int count(int role)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != BODY && R(O_TYPE + s) && R(O_TYPE + s) == R(O_TYPE + BODY) && R(O_PHASE + s) == role) ++n;
    return n;
}
/* EAF5's offset table (index i): x += $EB62[i], y += $EBBC[i] */
static int spawn_at(const Obj *o, int role, int i, int right)
{
    const uint8_t *m5 = en_mm5();
    int dx = m5 ? (int8_t)m5[FIX(0xEB62) + (unsigned)i] : 0, dy = m5 ? (int8_t)m5[FIX(0xEBBC) + (unsigned)i] : 0;
    int s = en_spawn(o->stage, o->kd->type, px(o->x) + dx, px(o->y) + dy, right);
    if (s >= 0) W(O_PHASE + s, role);
    return s;
}
/* EF87 with the object's shape box (W, H: MM5's $F0F1 / $F0B1) */
static int touches(const Obj *o, int w, int h)
{
    int x, y; en_player_pos(&x, &y);
    return abs(x - px(o->x)) < w && abs(y - px(o->y)) < h;
}
static int off_screen(const Obj *o)
{
    int sx = px(o->x) - (CAM_X & ~0xFF), y = px(o->y);
    return sx < 0 || sx > 255 || y < 0 || y > 239;
}

/* ---- children ------------------------------------------------------------------ */
static void explode(Obj *o, int role)
{
    o->phase = role; o->timer = 0; o->aux = 0; o->vx = o->vy = 0;
}
static void explosion(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    if (o->phase == EXPL_M) { class5(o, 0x8C, 5); o->hitbox = (uint8_t)en_hitbox(16, 16); }   /* $8C shape $80 */
    else { class5(o, 0xBC, 4); o->hitbox = (uint8_t)en_hitbox(24, 24); }                  /* $BC shape $8B */
    int t = o->timer;
    if (o->aux < 9 && !(t & 1)) {                         /* 9066: 1, then 2 every 2 frames */
        for (int n = t ? 2 : 1; n > 0 && o->aux < 9; --n, ++o->aux) {
            int s = spawn_at(o, PUFF, 0x10 + o->aux, o->right);
            (void)s;
        }
    }
    en_anim(o, A_EXPL, t, 0);
    if (++o->timer >= EXPL_LEN) o->fate = 2;
}
static void puff(Obj *o)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    en_anim(o, A_EXPL, o->timer, 0);
    if (++o->timer >= EXPL_LEN) o->fate = 2;
}
static void missile(Obj *o)                               /* 08:$A18D */
{
    if (wiped5(o, 0x8A)) { o->fate = 2; return; }
    class5(o, 0x8A, CONTACT);                             /* shape $A3: contact 5, not shootable */
    o->hitbox = (uint8_t)en_hitbox(6, 4);
    if (!o->vx) o->vx = o->right ? 0x300 : -0x300;
    o->vy = 0;
    en_move_free(o);
    if (off_screen(o)) { o->fate = 2; return; }
    if (touches(o, 11, 14)) { explode(o, EXPL_M); explosion(o); return; }
    en_anim(o, A_MISSILE, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
}
static void bomb(Obj *o)                                  /* 08:$A1AA */
{
    if (wiped5(o, 0x8B)) { o->fate = 2; return; }
    class5(o, 0x8B, CONTACT);                             /* shape $85: contact 5, not shootable */
    o->hitbox = (uint8_t)en_hitbox(8, 8);
    int landed = en_fall4(o, 4, -4, k_zero, 1) == 1;
    if (!landed) {
        en_walk4(o, 4, k_zero, 1);
        if (o->vx) o->right = o->vx > 0;
    }
    if (landed || touches(o, 12, 16)) { explode(o, EXPL_B); explosion(o); return; }
    if (px(o->y) > 239) { o->fate = 2; return; }
    int len = en_anim_len(o, A_BOMB);
    en_anim(o, A_BOMB, o->timer, 1);
    o->timer = len > 0 ? (o->timer + 1) % len : 0;
}

/* ---- the body --------------------------------------------------------------------- */
static void set_sub(Obj *o, int i) { o->aux = (o->aux & ~3) | i; o->timer = 0; }
/* 1C:8592: yvel table Y, xvel = (A << 8) / divisor (F22D), in the facing direction */
static void jump8592(Obj *o, int y, int a)
{
    static const int k_vy[4] = {0x5AB, 0x77B, 0x4E6, 0x712}, k_div[4] = {45, 59, 39, 56};
    o->vy = -k_vy[y];
    int v = (a << 8) / k_div[y];
    o->vx = o->right ? v : -v;
}
/* 1C:8550 Y0 for a bomb in slot s: yvel $05.AB, xvel by the |dx| class */
static void throw8550(int s, int right, int dx)
{
    const uint8_t *m5 = en_mm5();
    int i = dx >= 0x80 ? 0 : dx >= 0x50 ? 1 : dx >= 0x20 ? 2 : 3;
    int v = m5 ? m5[B1C(0x858A) + (unsigned)i] << 8 | m5[B1C(0x8582) + (unsigned)i] : 0x100;
    en_set_speed(s, right ? v : -v, -0x5AB);
}
static void throw_bombs(Obj *o)                           /* $A105 */
{
    int base = o->right ? 0x48 : 0x4A;
    for (int e = 1; e >= 0; --e) {
        int s = spawn_at(o, BOMB, base + e, o->right);
        if (s < 0) return;
        int dx = dx_of(px(en_get_x(s)));
        if (dx >= 0x20 && !e) dx -= 0x20;
        throw8550(s, o->right, dx);
    }
}

static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    o->cls = 0x10 | CONTACT;                              /* shape $CB */
    o->hitbox = (uint8_t)en_hitbox(24, 24);
    int again;
    do {
        again = 0;
        int sub = k_sub[o->aux & 3], d = tick(o, sub), ph = o->timer / d, tk = o->timer % d;
        switch (o->phase) {
        case N_CHOOSE:                                    /* $A000 */
            if (dx_of(px(o->x)) < 0x50) { set_sub(o, 3); o->phase = N_BOMBS; }
            else { set_sub(o, 2); o->aux = (o->aux & 3) | 3 << 2; o->phase = N_MISSILES; }
            again = 1;
            break;
        case N_MISSILES: {                                /* $A02D */
            en_face_player(o);
            int wait = o->aux >> 4, vol = (o->aux >> 2) & 3;
            if (wait) {
                if (--wait) { o->aux = (o->aux & 0x0F) | wait << 4; break; }
                o->aux &= 0x0F;
                jump8592(o, 2, dx_of(px(o->x)) >> 1);
                set_sub(o, 1); o->phase = N_JUMP;         /* $A0AC: phase 0 returns */
                break;
            }
            if (tk != 2) break;
            if (ph == 5) {                                /* the missile */
                int s = spawn_at(o, MISSILE, 0x46 + o->right, o->right);
                if (s >= 0) en_set_speed(s, o->right ? 0x300 : -0x300, 0);
            } else if (ph == 0x0B) {
                vol = (vol - 1) & 3;
                o->aux = (o->aux & ~0x0C) | vol << 2;
                if (!vol) { o->aux = (o->aux & 0x0F) | 10 << 4; set_sub(o, 0); }
            }
            break;
        }
        case N_BOMBS:                                     /* $A0E0 */
            en_face_player(o);
            if (tk != 8) break;
            if (ph == 0) throw_bombs(o);
            else if (ph == 2) { set_sub(o, 0); o->phase = N_WAIT; }
            break;
        case N_WAIT:                                      /* $A152 */
            if (count(BOMB)) break;
            en_face_player(o);
            set_sub(o, 1);
            jump8592(o, 0, dx_of(px(o->x)));
            o->phase = N_JUMP;
            break;
        case N_JUMP:                                      /* $A0AC */
            if (ph == 0) break;
            if (ph != 2) {
                o->timer = d;                             /* phase 1 held */
                if (en_fall4(o, 16, -16, k_zero, 1) != 1) {
                    if (o->vx) o->right = o->vx > 0;      /* EA3F: the facing follows the direction */
                    en_walk4(o, 12, k_zero, 1);
                    break;
                }
                o->vx = 0; o->timer = 2 * d; tk = 0;
            }
            if (tk == 8) { o->phase = N_CHOOSE; }
            break;
        default:
            o->phase = N_CHOOSE;
        }
    } while (again);
    int sub = k_sub[o->aux & 3], len = en_anim_len(o, sub);
    en_anim(o, sub, o->timer, 1);
    o->timer = len > 0 ? (o->timer + 1) % len : 0;
}

static void ai(Obj *o)
{
    if (o->slot == BODY) { body(o); return; }
    if (R(O_TYPE + BODY) != R(O_TYPE + o->slot) && o->phase != PUFF) { o->fate = 2; return; }
    switch (o->phase) {
    case MISSILE: missile(o); break;
    case BOMB: bomb(o); break;
    case EXPL_M: case EXPL_B: explosion(o); break;
    case PUFF: puff(o); break;
    default: o->fate = 2;
    }
}

AiFn mm6_boss5_napalm(uint8_t mm5)
{
    return mm5 == 0x89 ? ai : NULL;
}
