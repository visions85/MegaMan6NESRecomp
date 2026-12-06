/* Mega Man 4's Dive Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm4/MM4_BOSSES.md section 6). Body: MM4 type $7C, one kind
 * holding every anim of the fight by MM4 sub-type ($24 idle, $1D throw,
 * $1E crouch, $26 dash, $28 recover, $1F-$23 the missile's poses, $4A the
 * intro pose). Reference: mm6_boss4_toad.c.
 *
 * bank38 $AEC6-$B044 (bank38.asm:1319-1500):
 * - Start ($AEC6): a LUNGE.
 * - IDLE (sub $24, $AEC9): 30 frames, then face the player and choose:
 *   throw streak (var6) 3 -> LUNGE; else lunge streak (ent_angle) 3 or
 *   |dx| >= 80 -> THROW unless 2 missiles (type $7D) are out (-> LUNGE);
 *   else LUNGE. THROW: var6 += 1, ent_angle = 0; LUNGE: ent_angle += 1,
 *   var6 = 0 (ent_angle is not capped: past 3 it only resets on a throw).
 * - THROW (sub $1D, 5 phases of 11, $AF29): phase 2 releases one missile
 *   (offset $2D/$2E: x -+16, y +4) and skips ahead; phase 4 -> sub $24,
 *   30 frames, shape $E4, IDLE (var5 = 1: always a single throw).
 * - LUNGE (shape $C2: contact 8, shootable, box [24, 20] -> MM6 32x16):
 *   sub $1E crouch (7 phases of 5); at phase 6 x += -8/+8 ($AFFC) and DASH
 *   (sub $26) at xvel 4.00 for ((|dx| + 16) & $FF) / 4 frames (DEC first, so
 *   0 = 256), wall probe h$0C (x +-16, y 0); the timer or a wall -> sub $28
 *   (recover); its phase 1 -> sub $24, 30 frames, shape $E4, face, IDLE.
 * - $7D missile ($AFFE; shape $CE: contact 4, shootable, hp 1): heading
 *   (ent_angle, 16 directions) = 4 right / 12 left; for 255 frames, every 5
 *   frames: entity_track_player turns it one step toward the player, pose
 *   $B035[angle], speed set 0 (2.00 px/f, $FD45/$FD5D, dir $F796); then it
 *   flies straight. No terrain; gone off the screen.
 * Damage: body contact 8, shape $E4 [18, 28] -> MM6 box 20x32.
 *
 * RAM: body (slot 8): phase = state, timer = MM4 ent_hp / var5 (idle, dash),
 * aux = frames into the current anim (MM4 phase = aux / (ticks + 1)),
 * vy = the streaks (high byte var6 = throws, low byte ent_angle = lunges; the
 * body has no vertical motion). Missiles (other slots) are spawned with hp
 * $80 (the framework's first frame clears phase / timer for every object of
 * the boss kind); then phase = M_MISSILE, timer = the homing frames left
 * (var1), aux = angle | re-aim delay << 4, vx / vy = the speed, hp = 1.
 * Tables ($B035, $F776, $F796, $FD45/$FD5D) are read from the MM4 PRG. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

int mm6_weapons_mm4_damage(int mm4_type, uint8_t shot);

enum { S_INIT, S_IDLE, S_THROW, S_CROUCH, S_DASH, S_RECOVER };
enum { M_SPAWN = 0x80, M_MISSILE = 0x80 };
enum { A_THROW = 0x1D, A_CROUCH = 0x1E, A_IDLE = 0x24, A_DASH = 0x26, A_RECOVER = 0x28 };
enum { T_MISSILE = 0x7D };
#define BANK38(a) (0x38u * 0x2000u + ((unsigned)(a) - 0xA000u))   /* bank $38 runs at $A000 */
#define FIXED(a) (0x7C000u + ((unsigned)(a) - 0xC000u))

static int tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int dist(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)) & 0xFF; }   /* entity_x_dist_px */

/* ---- $7D missile ------------------------------------------------------------- */
/* entity_distance_calc ($F6FD): the 16-direction index from the missile to the player */
static int dir_to_player(const Obj *o, const uint8_t *m)
{
    int x, y;
    en_player_pos(&x, &y);
    int dy = (y & 0xFF) - (px(o->y) & 0xFF), dx = x - px(o->x), f = 0;
    if (dy < 0) { dy = -dy; f = 4; }
    if (dx < 0) { dx = -dx; f += 2; }
    dy &= 0xFF; dx &= 0xFF;
    int major = dx, minor = dy;
    if (dx < dy) { major = dy; minor = dx; f += 1; }
    int sub = 0, a = major >> 2;
    if (a < minor) { sub = 1; a <<= 1; if ((a & 0xFF) < minor) sub = 2; }
    return m[FIXED(0xF776) + f * 4 + sub];
}

static void missile_hits(Obj *o)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return;
    int w = v >> 4, dmg = w == 1 ? (v & 0x0F) : (v & 0x0F), d4;   /* MM4 buster damage 1 per power unit */
    if (v == 0x14) dmg = 2;
    else if (w == 0xE && (d4 = mm6_weapons_mm4_damage(T_MISSILE, v)) >= 0) {
        if (d4 >= 0x80) { o->fate = 5; return; }        /* Skull Barrier: destroyed */
        dmg = d4;
    }
    if (dmg <= 0) { SOUND(0x27); return; }              /* 0 in its row: the shot deflects */
    o->flash = 1; SOUND(0x35);
    o->hp -= dmg;
    if (o->hp <= 0) { o->hp = 0; o->fate = 5; }        /* MM4: the generic explosion */
}

static void missile(Obj *o)
{
    const uint8_t *m = en_mm4();
    if (o->phase != M_MISSILE) {                        /* first frame: hp = $80 */
        if ((o->hp & 0xFF) != M_SPAWN) { o->fate = 2; return; }
        o->phase = M_MISSILE;
        o->hp = 1;
        o->timer = 255;                                 /* var1: homing frames */
        o->aux = o->right ? 4 : 12;                     /* ent_dir * 4 | 4; ent_hp 0: aim now */
        o->vx = o->vy = 0;
    }
    if (!m || R(O_BANK + 8) != 0x39) { o->fate = 2; return; }   /* boss over */
    o->cls = 0x14;                                      /* shape $CE: contact 4, shootable */
    o->hitbox = (uint8_t)en_hitbox(8, 8);               /* contact box [12, 16] */
    missile_hits(o);
    if (o->fate) return;
    int angle = o->aux & 15, wait = o->aux >> 4;
    if (o->timer) {
        o->timer--;
        if (!wait) {
            int tgt = dir_to_player(o, m), v = ((angle + 8 - tgt) & 15) - 8;   /* entity_track_player */
            if (v > 0) angle = (angle - 1) & 15;
            else if (v < 0) angle = (angle + 1) & 15;
            int dir = m[FIXED(0xF796) + angle], i = angle & 7;   /* entity_set_dir_velocity, set 0 */
            int sx = m[FIXED(0xFD45) + i] | m[FIXED(0xFD5D) + i] << 8;
            int sy = m[FIXED(0xFD45) + (i ^ 4)] | m[FIXED(0xFD5D) + (i ^ 4)] << 8;
            o->vx = (dir & 1) ? sx : (dir & 2) ? -sx : 0;
            o->vy = (dir & 4) ? sy : (dir & 8) ? -sy : 0;
            wait = 5;
        }
        wait--;
    }
    o->aux = angle | wait << 4;
    if (o->vx) o->right = o->vx > 0;                    /* entity_facing_dispatch's hflip */
    o->x += o->vx; o->y += o->vy;
    int sx = px(o->x) - CAM_X, y = px(o->y);
    if (y < 0 || y >= 240 || sx < 0 || sx > 255) { o->fate = 2; return; }
    en_anim_hold(o, m[BANK38(0xB035) + angle], 0);
}

static int missiles(const Obj *o)                       /* L_ABEC: type $7D out */
{
    int n = 0, type = R(O_TYPE + o->slot);
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == type && R(O_BANK + s) == 0x39 &&
            (R(O_PHASE + s) == M_MISSILE || (R(O_PHASE + s) == 0 && R(O_HP + s) == M_SPAWN)))
            ++n;
    return n;
}

/* ---- Dive Man --------------------------------------------------------------- */
static void set_state(Obj *o, int st) { o->phase = st; o->aux = 0; }

static void lunge(Obj *o)                               /* L_AF0C */
{
    int throws = (o->vy >> 8) & 0xFF, lunges = o->vy & 0xFF;
    lunges = (lunges + 1) & 0xFF; throws = 0;
    o->vy = throws << 8 | lunges;
    set_state(o, S_CROUCH);
}

static void choose(Obj *o)                              /* $AEC9 after the delay */
{
    int throws = (o->vy >> 8) & 0xFF, lunges = o->vy & 0xFF;
    en_face_player(o);
    if (throws == 3) { lunge(o); return; }
    if (lunges != 3 && dist(o) < 0x50) { lunge(o); return; }
    if (missiles(o) >= 2) { lunge(o); return; }         /* L_AEE7 */
    throws++; lunges = 0;
    o->vy = throws << 8 | lunges;
    set_state(o, S_THROW);
}

static void to_idle(Obj *o)                             /* sub $24, 30 frames, L_AFBF */
{
    set_state(o, S_IDLE);
    o->timer = 30;
    en_face_player(o);
}

static void body(Obj *o)
{
    static const int8_t k_rows[1] = {0};
    if (en_boss_hits(o) == 2) return;
    int st = o->phase & 7, t = o->aux, d, p;
    o->cls = 0x18;                                      /* shape $E4 / $C2: contact 8, shootable */
    o->hitbox = (uint8_t)(st >= S_CROUCH ? en_hitbox(32, 16) : en_hitbox(20, 32));
    switch (st) {
    case S_INIT:                                        /* $AEC6: JMP L_AF0C */
        o->vx = 0; o->vy = 0; o->timer = 0;
        en_face_player(o);
        lunge(o);
        o->hitbox = (uint8_t)en_hitbox(32, 16);
        en_anim(o, A_CROUCH, 0, 0);
        o->aux = 1;
        return;
    case S_IDLE:
        en_anim(o, A_IDLE, t, 1);
        o->aux = (t + 1) % (en_anim_len(o, A_IDLE) > 0 ? en_anim_len(o, A_IDLE) : 1);
        if (--o->timer <= 0) choose(o);
        return;
    case S_THROW:                                       /* $AF29 */
        d = tick(o, A_THROW); p = t / d;
        if (p == 4) { to_idle(o); en_anim(o, A_IDLE, 0, 1); o->aux = 1; return; }
        if (p == 2) {                                   /* $AF59 */
            t += d;
            int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 16 : -16), px(o->y) + 4, o->right);
            if (s >= 0) W(O_HP + s, M_SPAWN);
        }
        en_anim(o, A_THROW, t, 0);
        o->aux = t + 1;
        return;
    case S_CROUCH:                                      /* $AFD4 */
        d = tick(o, A_CROUCH); p = t / d;
        if (p == 6) {
            o->x += o->right ? 8 << 8 : -(8 << 8);      /* $AFFC */
            set_state(o, S_DASH);
            o->timer = ((dist(o) + 16) & 0xFF) >> 2;    /* var5 */
            en_anim(o, A_DASH, 0, 1);
            o->aux = 1;
            return;
        }
        en_anim(o, A_CROUCH, t, 0);
        o->aux = t + 1;
        return;
    case S_DASH:                                        /* $AF94 */
        o->timer = (o->timer - 1) & 0xFF;
        o->vx = o->right ? 0x400 : -0x400;
        if (!o->timer || en_walk4(o, 16, k_rows, 1)) {
            o->vx = 0;
            set_state(o, S_RECOVER);
            en_anim(o, A_RECOVER, 0, 0);
            o->aux = 1;
            return;
        }
        o->vx = 0;
        en_anim(o, A_DASH, t, 1);
        o->aux = (t + 1) % (en_anim_len(o, A_DASH) > 0 ? en_anim_len(o, A_DASH) : 1);
        return;
    default:                                            /* S_RECOVER, sub $28 */
        d = tick(o, A_RECOVER);
        if (t / d == 0) { en_anim(o, A_RECOVER, t, 0); o->aux = t + 1; return; }
        to_idle(o);
        o->hitbox = (uint8_t)en_hitbox(20, 32);
        en_anim(o, A_IDLE, 0, 1);
        o->aux = 1;
        return;
    }
}

static void ai(Obj *o) { if (o->slot == 8) body(o); else missile(o); }

AiFn mm6_boss4_dive(uint8_t mm4)
{
    return mm4 == 0x7C ? ai : NULL;
}
