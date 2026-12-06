/* Mega Man 2's Flash Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/bosses/MM2_BOSSES.md). Body: kind $85; buster shot: $A4.
 *
 * MM2 (bank0B $8964-$8B1F): he walks at 1.02 px/f without turning; a wall
 * (the room's 16-px ice steps) or a damaging hit makes him jump towards the
 * player. Every 187 walking frames he poses (28 f) and casts Time Stopper:
 * the backdrop flashes white, a sparkle overlay appears and Mega Man is
 * frozen while Flash fires six shots with a random vertical spread; the
 * freeze ends after the sixth shot (78 frames) or when Mega Man is hurt.
 *
 * The freeze: MM6's object loop resumes every object at its continuation
 * ($0441 bank, $0413/$042A address). The player's is swapped for 39:8003 (the
 * idle loop: JSR E468 / JMP 8000), so his whole state machine - input,
 * movement, gravity, shooting, animation - stands still while his shots and
 * every enemy keep running. It is restored at the end unless something else
 * changed it in the meantime (hurt / death = MM2's early release). The saved
 * continuation lives in the body's speed bytes (he does not move then). The
 * overlay is a second object of the body kind (slot != 8). */
#include "mm6_enemies_ai.h"
#include <stdlib.h>

enum { BODY = 0x85, SHOT = 0xA4 };
enum { INIT = 0, WALK = 2, POSE = 3, STOPPER = 4, JUMP = 5 };   /* = MM2's boss_phase */
#define CONTACT 4
#define IDLE_BANK 0x39
#define IDLE_HI 0x80
#define IDLE_LO 0x03

/* MM2 bank0F divide_16bit $C874, bug included (see mm6_boss_metal.c) */
static unsigned mm2_div16(unsigned b, unsigned a, unsigned d)
{
    unsigned t10 = 0, t11 = 0;
    if (!(a | b | d)) return 0;
    for (int i = 0; i < 16; ++i) {
        unsigned c = t10 >> 7; t10 = (t10 << 1) & 0xFF;
        unsigned c2 = a >> 7; a = ((a << 1) | c) & 0xFF;
        unsigned c3 = b >> 7; b = ((b << 1) | c2) & 0xFF;
        t11 = ((t11 << 1) | c3) & 0xFF;
        int lo = (int)b - (int)(d & 0xFF), borrow = lo < 0;
        int hi = (int)t11 - (int)(d >> 8) - borrow;
        if (hi >= 0) { t11 = (unsigned)hi; t10 |= 1; }
    }
    return a << 8 | t10;
}

/* ---- Time Stopper ------------------------------------------------------- */
static int player_frozen(void)
{
    return R(O_BANK + 0) == IDLE_BANK && R(O_CONT_HI + 0) == IDLE_HI && R(O_CONT_LO + 0) == IDLE_LO;
}
static void freeze_player(Obj *o)
{
    if (player_frozen() || (int8_t)R(O_HP + 0) <= 0) return;
    o->vx = (int16_t)(R(O_CONT_HI + 0) << 8 | R(O_CONT_LO + 0));
    o->vy = (int16_t)(R(O_BANK + 0) << 8);
    W(O_BANK + 0, IDLE_BANK); W(O_CONT_HI + 0, IDLE_HI); W(O_CONT_LO + 0, IDLE_LO);
}
static void release_player(Obj *o)
{
    if (player_frozen() && (o->vx || o->vy)) {
        W(O_BANK + 0, (uint8_t)(o->vy >> 8)); W(O_CONT_HI + 0, (uint8_t)(o->vx >> 8)); W(O_CONT_LO + 0, (uint8_t)o->vx);
    }
    o->vx = o->vy = 0;
}

/* phase 4 shot: from (x +- 8, y), 8.00 px/f in his facing; aimed at a virtual
 * point 96 px ahead and r - 40 px below him, r = rng mod 80 */
static void fire(Obj *o)
{
    int r = R(0xDF) % 0x50, dy = abs(r - 0x28);
    int x = px(o->x) + (o->right ? 8 : -8), y = px(o->y);
    int s = en_spawn(o->stage, SHOT, x, y, o->right);
    if (s < 0) return;
    int vy = (int)mm2_div16((unsigned)dy, 0, mm2_div16(0x60, 0, 0x800));
    en_set_speed(s, o->right ? 0x800 : -0x800, r >= 0x28 ? vy : -vy);
}

/* flashman_hitbox_params $8AF2: physics, then the wall probe (x +- 8 at y on
 * the moving side) and the floor; 1 = wall */
static int move(Obj *o, int *landed)
{
    int wall = 0;
    int32_t x0 = o->x;
    o->x += o->vx;
    int sx = px(o->x) & 0xFF;                                 /* on-screen x 8..248 */
    if (sx < 8 || sx > 248) o->x = x0;
    if (o->vx && en_solid(en_tile(o->stage, px(o->x) + (o->vx > 0 ? 8 : -8), px(o->y)))) { o->x = x0; wall = 1; }
    int vx = o->vx; o->vx = 0;
    int l = en_move_terrain(o, 8, 12);
    o->vx = vx;
    o->vy += 0x41;
    if (l) o->vy = 0x40;                                      /* MM2: y_vel $FF.C0 on the floor */
    if (landed) *landed = l;
    return wall;
}

/* MM6 checks the player's collisions in the player's own code, which is
 * frozen: test his box (half 8 x 12) against the body and the shots here, and
 * let him run on an overlap so MM6 hurts him. timer: 0 frozen / not yet,
 * hp + 1 = let go to be hit, $FF = hurt: the freeze is over (MM2's
 * player_damage_knockback ends it); not hurt after all = frozen again. His
 * invincibility timer $A2 counts in his own code, so it pauses as in MM2. */
static int touches_player(const Obj *o)
{
    int x, y; en_player_pos(&x, &y);
    if (R(0xA2)) return 0;                                    /* invincible (blinking): MM6 would not hurt him */
    if (abs(x - px(o->x)) < 8 + 12 && abs(y - px(o->y)) < 12 + 12) return 1;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        if (s == o->slot || !R(O_TYPE + s) || R(O_CLASS + s) != (0xD0 | 2)) continue;
        int sx = px(en_get_x(s)), sy = px(en_get_y(s));
        if (abs(x - sx) < 8 + 4 && abs(y - sy) < 12 + 4) return 1;
    }
    return 0;
}
static void hold_player(Obj *o)
{
    if (o->timer == 0xFF) return;
    if (o->timer) {
        int hurt = (int8_t)R(O_HP + 0) < o->timer - 1 || (int8_t)R(O_HP + 0) <= 0;
        o->timer = hurt ? 0xFF : 0;
        if (hurt) return;
        freeze_player(o);
    }
    if (player_frozen() && touches_player(o)) { o->timer = R(O_HP + 0) + 1; release_player(o); }
}

static void ai_overlay(Obj *o)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (R(O_TYPE + 8) != R(O_TYPE + o->slot) || R(O_PHASE + 8) != STOPPER) { o->fate = 2; return; }
    en_hold(o, BOSS_FLASH_5F + (o->aux / 7) % 9);             /* 9 anims x 7 f */
    o->aux = (o->aux + 1) % 63;
}

static void ai_flash(Obj *o)
{
    if (o->slot != 8) { ai_overlay(o); return; }
    int hit = en_boss_hits(o);
    if (hit == 2) { release_player(o); return; }
    int c = o->aux;
    if (o->phase == INIT) { o->phase = WALK; o->timer = 0; o->aux = c = 0; o->right = 0; o->vx = o->vy = 0; }
    o->cls = 0x10 | CONTACT;
    switch (o->phase) {
    case WALK: {                                              /* $8964, sprite $5C anims 0/1, 9 f each */
        o->vx = o->right ? 0x106 : -0x106;
        if (++o->timer >= 0xBB) {
            o->phase = POSE; o->aux = 0; o->vx = 0;
            move(o, NULL);
            en_hold(o, BOSS_FLASH_5A + 3);
            break;
        }
        int wall = hit ? 1 : move(o, NULL);                   /* a damaging hit: no movement, jump */
        if (wall) { o->phase = JUMP; o->aux = 0; en_hold(o, BOSS_FLASH_5D); break; }
        en_hold(o, BOSS_FLASH_5C + (c / 9) % 2);
        o->aux = (c + 1) % 18;
        break;
    }
    case JUMP: {                                              /* $8AAD, sprite $5D */
        if (c == 0) { en_face_player(o); o->vy = -0x400; o->aux = 1; }
        o->vx = o->right ? 0x80 : -0x80;
        int landed = 0;
        if (!hit) move(o, &landed);
        en_hold(o, BOSS_FLASH_5D);
        if (hit || landed) { o->phase = WALK; o->aux = 0; }   /* $8AD0: back to walking (in mid-air after a hit) */
        break;
    }
    case POSE:                                                /* $89B6, sprite $5A anims 3-6, 7 f each */
        o->vx = 0;
        if (!hit) move(o, NULL);
        en_hold(o, BOSS_FLASH_5A + 3 + c / 7);
        if (++o->aux >= 28) {                                 /* anim 7: Time Stopper */
            o->phase = STOPPER; o->aux = 0; o->timer = 0;
            o->vx = o->vy = 0;
            freeze_player(o);
            W(0x0360, 0x20); W(0x46, 1);                      /* backdrop white for one frame */
            int s = en_spawn(o->stage, BODY, (px(o->x) & ~0xFF) + 0x80, 0x80, 0);
            if (s >= 0) W(O_PHASE + s, 0);
            en_hold(o, BOSS_FLASH_5B);
        }
        break;
    case STOPPER:                                             /* $8A0C, sprite $5B */
        if (c == 0) { W(0x0360, 0x0F); W(0x46, 1); }
        if (c < 17) { hold_player(o); en_hold(o, BOSS_FLASH_5B); }   /* anim 0 plays 17 frames */
        else if (c < 78) {                                    /* anim 1 held: face, shoot */
            hold_player(o);
            en_face_player(o);
            en_hold(o, BOSS_FLASH_5B + 1);
            if (c >= 47 && (c - 47) % 6 == 0) fire(o);        /* 31 f, then every 6: six shots */
        } else {                                              /* anim 2: Mega Man moves again */
            release_player(o);
            o->phase = WALK; o->timer = 0; o->aux = 0;
            en_face_player(o);
            en_hold(o, BOSS_FLASH_5C);
            break;
        }
        o->aux = c + 1;
        break;
    }
}

/* $35 shot: straight line, 2 damage, shots pass through it */
static void ai_shot(Obj *o)
{
    o->cls = 0xD0 | 2;
    en_loop_all(o);
    en_move_free(o);
}

AiFn mm6_boss_flash(uint8_t kind)
{
    switch (kind) {
    case BODY: return ai_flash;
    case SHOT: return ai_shot;
    default: return NULL;
    }
}
