/* Mega Man 4's Toad Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm4/MM4_BOSSES.md). Body: MM4 type $8D, one kind holding
 * every anim of the fight by MM4 sub-type ($41 stand, $42 leap, $43 summon,
 * $6E rain pose, $45 the intro pose MM6's intro object shows).
 *
 * This is the reference for the MM4 boss files. The fight flow:
 * - Start: MM6's boss room runs the intro (the drop with MM4's floor probe,
 *   anim $45 held at its state 5, the bar fill); then the body's AI runs in
 *   slot 8 from phase 0 (MM4's "morph": the type's initial PC), hp = the bar.
 * - Hits: en_boss_hits() every frame (MM4's buster damage, the MM4 weapons'
 *   row k_mm2_boss[stage].dmg4, the MM6 weakness, 48 frames of invincibility,
 *   fate 4 at hp 0: MM6's death rings, victory and teleport; the weapon get
 *   shows boss_weapon(k) of mm6_bosses.c).
 * - Children (here only the rain's damage tick) are spawned as the body's
 *   type: the body is always slot 8; the framework clears a boss-kind
 *   child's phase / timer / aux / speeds on its first frame, so the role is
 *   written to O_HP + slot and moved into the phase on the child's first frame.
 *
 * bank38 $B747-$B82D:
 * - STAND (sub $41): a 64-frame timer (ent_hp, reloaded only when it is 0, so
 *   a leap does not reset it); faces the player every frame. A new B press by
 *   the player -> LEAP; the timer out -> SUMMON.
 * - LEAP (sub $42): yvel 6.00 up, xvel = |dx| / 48 toward the player; anim
 *   phase 0 on the ground, phase 1 held in the air (gravity probe $0A: y+16,
 *   rising $0B: y-8, x -11/0/11; wall probe $32: x+12, y -15/0/15; a wall
 *   while rising stops the rise), landed -> phases 2..3, then STAND.
 * - SUMMON (sub $43, 9 phases): a player shot touching him before phase 8
 *   cancels it (STAND); at phase 8 -> RAIN.
 * - RAIN (sub $6E): 128 frames, counting the frame the summon reaches phase
 *   8 (var5 = 128 and the first clock step happen in it); on its 9th frame
 *   the player takes Toad's contact damage (8) unless he is invincible. MM4
 *   also runs the Rain Flush screen effect ($013A = 120): the drops are drawn
 *   by mm6_wpn4_rain.c (mm6_wpn4_rain_show). */
#include "mm6_enemies_ai.h"
#include "mm6_weapons.h"
#include <stddef.h>
#include <stdlib.h>

#define NES_B 0x40                        /* MM6 new presses ($42): B */
enum { T_INIT, T_STAND, T_LEAP, T_SUMMON, T_RAIN };
enum { DROP = 0x80 };                     /* child: the rain's damage tick */
#define A_STAND 0x41
#define A_LEAP 0x42
#define A_SUMMON 0x43
#define A_RAIN 0x6E

static int tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }

/* The damage tick: an invisible object on the player for 2 frames with
 * Toad's contact damage; MM6's own collision hurts him (or not, while he
 * blinks). Shots pass through it (class $D). */
static void drop(Obj *o)
{
    int x, y;
    en_player_pos(&x, &y);
    o->x = (int32_t)x << 8; o->y = (int32_t)y << 8;
    o->cls = (uint8_t)(0xD0 | (o->kd->contact > 15 ? 15 : o->kd->contact));
    o->hitbox = (uint8_t)en_hitbox(8, 8);
    o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    if (++o->timer > 2) o->fate = 2;
}

static void stand(Obj *o) { o->phase = T_STAND; o->aux = 0; }

static void body(Obj *o)
{
    static const int8_t k_feet[3] = {-11, 0, 11}, k_rows[3] = {-15, 0, 15};
    uint8_t in = R(O_INBOX + o->slot);                    /* a shot touching him (before en_boss_hits takes it) */
    int shot = in && in != 0x20 && in != 0x30 && in != 0x40;
    if (en_boss_hits(o) == 2) return;
    o->cls = (uint8_t)(0x10 | 8);                         /* shape $E3 throughout: contact 8, shootable */
    switch (o->phase) {
    case T_INIT:                                          /* morph: sub $41, ent_hp 0 */
        o->timer = 0; o->vx = o->vy = 0;
        stand(o);
        /* fall through */
    case T_STAND: {                                       /* $B747 */
        if (!o->timer) o->timer = 64;
        en_face_player(o);
        en_anim(o, A_STAND, o->aux, 1);
        o->aux = (o->aux + 1) & 0xFF;
        if (--o->timer == 0) { o->phase = T_SUMMON; o->aux = 0; break; }
        if (!(R(0x42) & NES_B)) break;
        int x, y;
        en_player_pos(&x, &y);
        int dist = abs(x - px(o->x)) & 0xFF;              /* entity_x_dist_px: the low byte */
        o->vy = -0x600;                                   /* 6.00 up */
        o->vx = dist * 256 / 48;                          /* div16: lands on the player */
        if (!o->right) o->vx = -o->vx;
        o->phase = T_LEAP; o->aux = 0;
        break;
    }
    case T_LEAP: {                                        /* $B7A7 */
        int d = tick(o, A_LEAP), t = o->aux;
        if (t < d) { o->aux++; en_anim(o, A_LEAP, t, 0); break; }        /* phase 0: crouch */
        if (t == d) {                                     /* phase 1: in the air, anim held */
            en_anim_hold(o, A_LEAP, 1);
            if (en_fall4(o, 16, -8, k_feet, 3) == 1)   /* rising: probe $0B = y-8 */ { o->aux = 2 * d; o->vx = 0; break; }
            if (en_walk4(o, 12, k_rows, 3) && o->vy <= 0) o->vy = 0;     /* a wall while rising: drop */
            break;
        }
        if (t >= 3 * d) { stand(o); en_anim(o, A_STAND, 0, 1); break; } /* phase 3: settle */
        en_anim(o, A_LEAP, t, 0);
        o->aux++;
        break;
    }
    case T_SUMMON: {                                      /* $B7DA */
        int t = o->aux;
        en_anim(o, A_SUMMON, t, 0);
        if (t < 8 * tick(o, A_SUMMON)) {
            if (shot) { stand(o); break; }                /* weapon_fire_check: shot down mid-pose */
            o->aux++;
            break;
        }
        o->phase = T_RAIN; o->aux = 0; o->timer = 128;    /* $B7ED, then $B804 in the same frame */
        mm6_wpn4_rain_show(120);                          /* $013A = 120: the drops */
    }
        /* fall through */
    case T_RAIN:                                          /* $B804: var5 = 128 */
        en_anim(o, A_RAIN, o->aux, 1);
        o->aux = (o->aux + 1) & 0xFF;
        if (o->timer == 0x78) {                           /* the damage tick */
            int x, y;
            en_player_pos(&x, &y);
            int s = en_spawn(o->stage, o->kd->type, x, y, 0);
            if (s >= 0) W(O_HP + s, DROP);                /* its role: hp survives the first frame */
        }
        if (--o->timer <= 0) stand(o);
        break;
    }
}

static void ai(Obj *o)
{
    if (o->slot == 8) { body(o); return; }
    if (!o->phase && (o->hp & 0xFF) == DROP) o->phase = DROP;   /* first frame: the role from O_HP */
    if (o->phase == DROP) drop(o); else o->fate = 2;
}

AiFn mm6_boss4_toad(uint8_t mm4)
{
    return mm4 == 0x8D ? ai : NULL;
}
