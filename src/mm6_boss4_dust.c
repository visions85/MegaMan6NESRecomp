/* Mega Man 4's Dust Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm4/MM4_BOSSES.md section 5). Body: MM4 type $79, one kind
 * holding every anim of the fight by MM4 sub-type ($12 idle, $13 fire,
 * $14 hop, $15 vacuum start, $1C vacuum, $17 crusher shot, $18-$1B shards,
 * $49 the intro pose). Reference: mm6_boss4_toad.c.
 *
 * bank38 $AD28-$AEC5 (bank38.asm:1124-1318):
 * - Start ($AD28): action index 3 -> sub $13 (FIRE).
 * - IDLE (sub $12, $AD2C): 30 frames, then L_B71E: face the player and pick
 *   $AE42[random 0-7 + 8 * class] (class 2 if |dx| >= 128, 1 if >= 64);
 *   the PC by sub & 3: 0 HOP, 1/2 VACUUM, 3 FIRE.
 * - FIRE (sub $13, 29 phases of 3 frames, $AD4D): at phase $18 a type $7A
 *   crusher shot (offset $48/$49: x -+8, y -12; 4.00 px/f in the facing,
 *   split timer = |dx| / 4) and the phase skips ahead; phase $1C -> IDLE.
 * - HOP (sub $14, 5 phases of 5, $AD92): phase 1 faces the player, y -= 8,
 *   yvel 7.BD up, phase 2 held in the air: gravity probe v$0C (y +12 / -16,
 *   x -11/0/11; a hit either way ends the flight) and wall probe h$14
 *   (x +-12, y -11/0/11) at xvel $01.99 ($01.80 once a vacuum has ended);
 *   phase 3 plays out, phase 4 -> IDLE.
 * - VACUUM (sub $15 then $1C, $ADD6): shape $A3 (shots deflect: class 6);
 *   after phase 0 (17 frames), 240 frames of sub $1C: faces the player and
 *   drags him 1.00 px/f toward Dust with wall checks (entity_collide_as_player);
 *   while the player state is >= 4 (MM6: knocked back) there is no pull, and
 *   the vacuum ends at once once 16 of its frames have passed. End ($AE1F):
 *   xvel $01.80, shape $E3, IDLE.
 * - $7A crusher shot ($AE62, shape $80: contact 4, shots pass through, MM6
 *   class $D): 4.00 px/f, never flipped; when its timer runs out it bursts into
 *   four $7B shards ($AEB0 subs / $AEB4 dirs) at its position.
 * - $7B shard ($AEB8, shape $8F: contact 4): 2.D4 px/f on both axes along its
 *   diagonal, no terrain.
 * Contact damage 8 (body), shape $E3 [18, 36] -> MM6 box 20x48.
 *
 * RAM: body (slot 8): phase = state | VACUUMED ($40: the hop speed is 1.80),
 * timer = MM4 ent_hp / var5 (idle, vacuum), aux = frames into the current
 * anim (MM4 phase = aux / (ticks + 1)), vx / vy = the hop speeds.
 * Children (other slots) are spawned with their role in hp (the framework's
 * first frame clears phase / timer for every object of the boss kind):
 * $80 | split timer = crusher shot, $C0 | i = shard i; from then on
 * phase = C_SHOT (| 1 = moving right) or C_SHARD | i.
 * Tables ($AE42, $AEB0) are read from the MM4 PRG (en_mm4()). */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

enum { S_INIT, S_IDLE, S_FIRE, S_HOP, S_VAC, S_PULL };
enum { VACUUMED = 0x40, C_SHOT = 0x80, C_SHARD = 0x90 };
enum { A_IDLE = 0x12, A_FIRE = 0x13, A_HOP = 0x14, A_VAC = 0x15, A_PULL = 0x1C, A_SHOT = 0x17 };
#define BANK38(a) (0x38u * 0x2000u + ((unsigned)(a) - 0xA000u))   /* bank $38 runs at $A000 */

static int tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int dist(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)) & 0xFF; }   /* entity_x_dist_px */
static void set_state(Obj *o, int st) { o->phase = (o->phase & VACUUMED) | st; o->aux = 0; }

/* ---- children --------------------------------------------------------------- */
static int gone(const Obj *o)
{
    int sx = px(o->x) - CAM_X, y = px(o->y);
    return R(O_BANK + 8) != 0x39 || sx < 0 || sx > 255 || y < 0 || y >= 240;   /* boss over / off screen */
}

static void burst(Obj *o)                               /* $AE73: four shards, index 3 down to 0 */
{
    for (int i = 3; i >= 0; --i) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), 0);
        if (s < 0) break;
        W(O_HP + s, 0xC0 | i);
    }
}

static void child(Obj *o)
{
    const uint8_t *m = en_mm4();
    if (!o->phase) {                                    /* first frame: the role from hp */
        int r = o->hp & 0xFF;
        if ((r & 0xC0) == 0x80) { o->phase = C_SHOT | (o->right ? 1 : 0); o->timer = r & 0x3F; }
        else if ((r & 0xC0) == 0xC0) o->phase = C_SHARD | (r & 3);
        else { o->fate = 2; return; }
        o->hp = 1;
    }
    if (!m || gone(o)) { o->fate = 2; return; }
    W(O_INBOX + o->slot, 0);                            /* shape bit6 clear, damage 0: shots pass */
    o->right = 0;                                       /* the hflip bit is cleared every frame */
    o->cls = 0xD4;                                      /* contact 4 */
    if ((o->phase & 0xF0) == C_SHOT) {
        o->hitbox = (uint8_t)en_hitbox(16, 16);         /* contact box [16, 20] */
        o->timer = (o->timer - 1) & 0xFF;
        if (!o->timer) { burst(o); o->fate = 2; return; }
        o->x += (o->phase & 1) ? 0x400 : -0x400;
        en_anim(o, A_SHOT, o->aux, 1);
        o->aux = (o->aux + 1) & 0xFF;
        return;
    }
    int i = o->phase & 3, dir = m[BANK38(0xAEB4) + i];  /* dir bits: 1 right, 2 left, 4 down, 8 up */
    o->hitbox = (uint8_t)en_hitbox(6, 6);               /* contact box [11, 15] */
    o->x += (dir & 1) ? 0x2D4 : -0x2D4;
    o->y += (dir & 4) ? 0x2D4 : -0x2D4;
    en_anim(o, m[BANK38(0xAEB0) + i], o->aux, 1);
    o->aux = (o->aux + 1) & 0xFF;
}

/* ---- Dust Man --------------------------------------------------------------- */
static void act(Obj *o, int idx)                        /* $AD34: sub $AE42[idx], PC by sub & 3 */
{
    const uint8_t *m = en_mm4();
    int sub = m ? m[BANK38(0xAE42) + idx] : A_FIRE;
    static const uint8_t k_state[4] = {S_HOP, S_VAC, S_VAC, S_FIRE};
    set_state(o, k_state[sub & 3]);
}

static void idle(Obj *o) { set_state(o, S_IDLE); o->timer = 30; }   /* L_AE2E */

static void pick(Obj *o)                                /* L_B71E */
{
    en_face_player(o);
    int r = (en_rng4(3) + en_rng4(0) + en_rng4(1)) & 7;   /* ($E7 + $E4 + $E5) & 7 */
    int d = dist(o), cls = d >= 0x80 ? 2 : d >= 0x40 ? 1 : 0;
    act(o, r + 8 * cls);
}

static void fire(Obj *o)                                /* $AD5B: the crusher shot */
{
    int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 8 : -8), px(o->y) - 12, o->right);
    if (s < 0) return;
    W(O_HP + s, 0x80 | (dist(o) >> 2));
}

static void body(Obj *o)
{
    static const int8_t k_feet[3] = {-11, 0, 11}, k_rows[3] = {-11, 0, 11};
    if (en_boss_hits(o) == 2) return;
    o->cls = 0x18;                                      /* shape $E3: contact 8, shootable */
    int st = o->phase & 7, t = o->aux, d, p;
    switch (st) {
    case S_INIT:                                        /* $AD28: action 3 (fire) */
        o->vx = o->vy = 0; o->timer = 0;
        o->phase = 0;
        en_face_player(o);
        act(o, 3);
        en_anim(o, A_FIRE, 0, 0);
        o->aux = 1;
        return;
    case S_IDLE:                                        /* $AD2C */
        en_anim(o, A_IDLE, t, 1);
        o->aux = (t + 1) % (en_anim_len(o, A_IDLE) > 0 ? en_anim_len(o, A_IDLE) : 1);
        if (--o->timer <= 0) pick(o);
        return;
    case S_FIRE:                                        /* $AD4D */
        d = tick(o, A_FIRE); p = t / d;
        if (p == 0x1C) { idle(o); en_anim(o, A_IDLE, 0, 1); o->aux = 1; return; }
        if (p == 0x18) { fire(o); t += d; }             /* INC ent_anim_phase */
        en_anim(o, A_FIRE, t, 0);
        o->aux = t + 1;
        return;
    case S_HOP:                                         /* $AD92 */
        d = tick(o, A_HOP); p = t / d;
        if (p == 4) { idle(o); en_anim(o, A_IDLE, 0, 1); o->aux = 1; return; }
        if (p == 1) {                                   /* lift-off */
            en_face_player(o);
            o->y -= 8 << 8;
            o->vy = -0x7BD;                             /* 7.BD up */
            en_anim_hold(o, A_HOP, 2);
            o->aux = 2 * d;
            return;
        }
        if (p == 2) {                                   /* airborne, anim held */
            en_anim_hold(o, A_HOP, 2);
            o->aux = 2 * d;
            if (en_fall4(o, 12, -16, k_feet, 3)) { o->aux = 3 * d; return; }   /* landed (or a ceiling) */
            int sp = (o->phase & VACUUMED) ? 0x180 : 0x199;
            o->vx = o->right ? sp : -sp;
            en_walk4(o, 12, k_rows, 3);
            return;
        }
        en_anim(o, A_HOP, t, 0);
        o->aux = t + 1;
        return;
    case S_VAC:                                         /* $ADD6, sub $15 */
        o->cls = 0x68;                                  /* shape $A3: contact 8, shots deflect */
        d = tick(o, A_VAC);
        if (t / d == 0) { en_anim(o, A_VAC, t, 0); o->aux = t + 1; return; }
        set_state(o, S_PULL);
        o->timer = 240;
        en_anim(o, A_PULL, 0, 1);
        o->aux = 1;
        return;
    default: {                                          /* S_PULL, sub $1C ($ADF1) */
        o->cls = 0x68;
        en_face_player(o);
        int end = 0;
        o->timer = (o->timer - 1) & 0xFF;
        if (!o->timer) end = 1;
        else if (R(0x95)) end = o->timer < 0xE0;        /* player state >= 4 (hurt): no pull */
        else en_push_player(o->stage, o->right ? -0x100 : 0x100);   /* toward Dust, 1.00 px/f */
        if (end) {                                      /* $AE1F */
            o->phase |= VACUUMED;
            o->cls = 0x18;
            idle(o);
            en_anim(o, A_IDLE, 0, 1);
            o->aux = 1;
            return;
        }
        en_anim(o, A_PULL, t, 1);
        o->aux = (t + 1) % (en_anim_len(o, A_PULL) > 0 ? en_anim_len(o, A_PULL) : 1);
        return;
    }
    }
}

static void ai(Obj *o) { if (o->slot == 8) body(o); else child(o); }

AiFn mm6_boss4_dust(uint8_t mm4)
{
    return mm4 == 0x79 ? ai : NULL;
}
