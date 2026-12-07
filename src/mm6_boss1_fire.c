/* Mega Man 1's Fire Man in MM6 (crossover stage 35, MM1 stage 3; body = pseudo type $83,
 * k_mm2_boss[35]). Conventions: mm6_enemies_ai.h (MM1 section); the MM1 helpers, RAM layout and
 * projectile pass: mm6_boss1_shots.h. MM1 code: 7:E2E4 (handler), states 7:E41C
 * (tools/crossover/mm1/MM1_BOSSES.md "Fire Man").
 *
 * Every frame (7:E2E4): a fresh hit (iframes == $10: 14 frames after it) forces seq_step 7.
 * Then each wave $37 (slot order) within 8 px of the player's x leaves the ground flame there
 * (record 4, at the wave's x, boss y + 4, facing the player from the wave): a new one when no
 * flame $38 is out, else the flame is moved and restarted; one per frame. Then the state:
 * - 5 pace: face the player; |dx| >= 97 walk toward him, < 95 face away and walk away, 95-96 ->
 *   7. The walk is anim $34 (set fresh with x speed 1.20); a wall: face the player -> 6.
 * - 6: |dx| >= 97 -> 5 (facing the player); else walk on in the same direction; a wall: face
 *   the player -> 5.
 * - 7: anim $35 (fresh), then as 9.
 * - 9 / 11 / 13 / 15: face the player, a wave (record 1; none free: again next frame), $44 = 63,
 *   the flame out goes; -> next.
 * - 8 / 10 / 12 / 14: while $44 >= 48 just count; then out of the 95-96 band -> 5; $44 -= 1,
 *   at 0 -> next.
 * - 16: face the player, $44 -= 1 (at 0: anim $33); out of the band or any button held -> 5.
 * Wave (record 1): anim $36 at 0.125 px/f, one-shot; at its end (or off screen) reaction $36
 * makes it anim $37 at 5.0625 px/f, sound $2D; anim $37 / $38 off screen or at their end go.
 * Flame (record 4): anim $38 (12 states x 11 frames), still, then gone. Contact: body 4, the
 * others 7:FEBB[3] = 4; nothing of his can be shot but the body. */
#include "mm6_boss1_shots.h"

static const uint8_t k_anims[] = {0x21, 0x33, 0x34, 0x35};
#define NANIMS ((int)sizeof k_anims)
enum { A_IDLE = 0x21, A_STAND = 0x33, A_WALK = 0x34, A_FIRE = 0x35, A_WAVE = 0x36, A_FAST = 0x37, A_FLAME = 0x38 };
enum { REC_WAVE = 1, REC_FLAME = 4 };
#define BAND_LO 0x5F
#define BAND_HI 0x61

static int body_y(void) { return R(O_Y + 8); }

/* ---- projectiles: reactions (05:$99BB) ----------------------------------------- */
static void react(Obj *o, int reason)
{
    if (o->aux == A_WAVE) {                                   /* react_hyper_bomb: the wave speeds up */
        o->aux = A_FAST;
        o->phase &= ~F1_ONESHOT;
        o->vx = b1_xspeed(A_FAST);
        mm6_music_mm1_sfx(0x2D);
        return;
    }
    (void)reason;
    o->fate = 2;                                              /* react_default: gone */
}

/* ---- the body -------------------------------------------------------------------- */
/* the waves passing the player (7:E2E4's loop) */
static void flames(Obj *o)
{
    int px0 = b1_player_x();
    for (int s = b1_find(A_FAST, FIRST_SLOT); s >= 0; s = b1_find(A_FAST, s + 1)) {
        int wx = R(O_X + s);
        Obj tmp = *o;
        if (b1_face_x(&tmp, wx, px0) >= 8) continue;
        int f = b1_find(A_FLAME, FIRST_SLOT), x = (R(O_XPAGE + 8) << 8) | wx;
        if (f < 0) b1_spawn(o, REC_FLAME, x, body_y(), tmp.right);
        else b1_pinit(f, REC_FLAME, x, body_y(), tmp.right);
        return;
    }
}

static void walk(Obj *o, B1 *b, int toward)                  /* 5: the pace step */
{
    (void)toward;
    if (b->anim != A_WALK) { b1_anim(o, b, A_WALK, 1, 0); b->spd = 0x120; }
    if (b1_walk(o, b) & EN1_WALL) { b1_update_facing(o, b); b->seq++; }
}

static void spawn_wave(Obj *o, B1 *b)                        /* 9 / 11 / 13 / 15 (and 7) */
{
    b1_face(o);
    if (b1_spawn(o, REC_WAVE, px(o->x), body_y(), o->right) < 0) return;
    o->aux = 0x3F;
    int f = b1_find(A_FLAME, FIRST_SLOT);
    if (f >= 0) b1_kill(f);
    b->seq++;
}

static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    B1 b;
    b1_load(o, &b, k_anims);
    if (!b.seq) { b.seq = 5; b.anim = A_IDLE; b.ctl = 0; b.dir = o->right; o->timer = 0; o->aux = 0; o->vy = 0; }
    if (R(0x0640) == 0x10) b.seq = 7;                         /* boss_iframes == $10 */
    flames(o);
    int d;
    switch (b.seq) {
    case 5:                                                   /* fireman_pace */
        d = b1_face(o);
        if (d < BAND_HI) {
            if (d >= BAND_LO) { b.seq = 7; break; }
            o->right = !o->right;                             /* close: face away */
        }
        b.dir = o->right;
        walk(o, &b, 1);
        break;
    case 6: {                                                 /* fireman_walk_far */
        int keep = o->right;
        d = b1_face(o);
        if (d >= BAND_HI) { b.seq--; break; }
        o->right = keep;
        if (b1_walk(o, &b) & EN1_WALL) { b1_update_facing(o, &b); b.seq--; }
        break;
    }
    case 7:                                                   /* fireman_summon */
        b1_anim(o, &b, A_FIRE, 1, 0);
        spawn_wave(o, &b);
        break;
    case 9: case 11: case 13: case 15:                        /* fireman_spawn_pet */
        spawn_wave(o, &b);
        break;
    case 8: case 10: case 12: case 14:                        /* fireman_hold_stance */
        if (o->aux < 0x30) {
            d = b1_face(o);
            if (d >= BAND_HI || d < BAND_LO) { b.seq = 5; break; }
        }
        o->aux = (o->aux - 1) & 0xFF;
        if (!o->aux) b.seq++;
        break;
    case 16:                                                  /* fireman_attack_pose */
        d = b1_face(o);
        o->aux = (o->aux - 1) & 0xFF;
        if (!o->aux) b1_anim(o, &b, A_STAND, 0, B1_KEEP);
        if (d >= BAND_HI || d < BAND_LO || R(0x40)) b.seq = 5;
        break;
    default:
        b.seq = 5;
        break;
    }
    o->cls = (uint8_t)(0x10 | (o->kd->contact > 15 ? 15 : o->kd->contact));
    b1_show(o, &b);
    b1_save(o, &b, k_anims, NANIMS);
}

static void ai(Obj *o)
{
    if (o->slot == 8 && !(o->phase & P1_MARK)) body(o);
    else b1_proj(o, react);
}

AiFn mm6_boss1_fire(uint8_t type)
{
    return type == 0x83 ? ai : NULL;
}
