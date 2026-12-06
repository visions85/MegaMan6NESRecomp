/* Mega Man 2's Heat Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/bosses/MM2_BOSSES.md). Body: kind $80; fireball: $90.
 *
 * MM2: he stands and lobs three fireballs that become fire pillars where they
 * land; a damaging hit makes him flinch, turn into a shielded flame, wait
 * 31/62/93 frames and dash at the player (just past where he stood), then
 * reform. Only the hit starts the dash. */
#include "mm6_enemies_ai.h"
#include <stdlib.h>

enum { BODY = 0x80, FIRE = 0x90 };
enum { STAND = 0, FLINCH = 1, FLAME = 2, WINDUP = 3, REFORM = 4, RECOVER = 5 };
#define CONTACT 8

static int dist_to_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }

/* bank0B $8194: three gravity shots aimed to land 32 px beyond, on, and 32 px short of the player */
static void throw_fire(Obj *o)
{
    static const int vy[3] = {0x736, 0x5A8, 0x376}, div[3] = {58, 46, 28};
    int d = dist_to_player(o);
    int aim[3] = {(d + 32) & 0xFF, d & 0xFF, 0};
    aim[2] = aim[0] >= 64 ? aim[0] - 64 : 0;
    for (int i = 0; i < 3; ++i) {
        int s = en_spawn(o->stage, FIRE, px(o->x), px(o->y), o->right);
        if (s < 0) break;
        int vx = (aim[i] << 8) / div[i];
        en_set_speed(s, o->right ? vx : -vx, -vy[i]);
    }
}

static void ai_heat(Obj *o)
{
    int hit = en_boss_hits(o);
    if (hit == 2) return;
    int c = o->aux++;
    switch (o->phase) {
    case STAND:                                               /* sprite $51: 0-3, 7 f each */
        if (en_count(o->stage, FIRE)) { o->aux = 0; c = 0; }  /* held on anim 0 while fire is out */
        if (c == 14) { en_face_player(o); throw_fire(o); }
        en_hold(o, BOSS_HEAT_51 + (c / 7) % 4);
        if (hit) { o->phase = FLINCH; o->aux = 0; }
        break;
    case FLINCH:                                              /* $53 anim 0, 19 f, no damage */
        en_hold(o, BOSS_HEAT_53);
        if (c >= 18) {
            o->right = px(o->x) % 256 < 0x80;                 /* faces the middle of the room */
            o->cls = 0x60 | CONTACT;                          /* flame: every shot bounces off */
            static const int wait[3] = {31, 62, 93};
            o->timer = wait[R(0xDF) % 3];
            o->phase = FLAME; o->aux = 0;
        }
        break;
    case FLAME:                                               /* $52 anims 0-1, 3 f each */
        en_hold(o, BOSS_HEAT_52 + (c / 3) % 2);
        if (--o->timer <= 0) {
            en_face_player(o);
            o->hitbox = (uint8_t)en_hitbox(48, 16);
            o->timer = dist_to_player(o) / 4 + 10;
            o->phase = WINDUP; o->aux = 0;
        }
        break;
    case WINDUP:                                              /* anims 3,4,5 then 6-8 looping, 4 px/f */
        if (c < 9) en_hold(o, BOSS_HEAT_52 + 3 + c / 3);
        else {
            en_hold(o, BOSS_HEAT_52 + 6 + ((c - 9) / 3) % 3);
            o->x += o->right ? 0x400 : -0x400;
            int room = px(o->x) & ~0xFF, x = px(o->x) - room;   /* MM2 clamps x to 8..248 */
            if (x < 8) o->x = (room + 8) << 8;
            if (x > 248) o->x = (room + 248) << 8;
        }
        if (--o->timer <= 0) { o->hitbox = (uint8_t)en_hitbox(24, 24); o->phase = REFORM; o->aux = 0; }
        break;
    case REFORM:                                              /* anims $0A-$0C */
        en_hold(o, BOSS_HEAT_52 + 0x0A + c / 3);
        if (c >= 8) { o->cls = 0x10 | CONTACT; en_face_player(o); o->phase = RECOVER; o->aux = 0; }
        break;
    case RECOVER:                                             /* $50 anims 0-3, 3 f each; can be hit */
        en_hold(o, BOSS_HEAT_50 + c / 3);
        if (hit) { o->phase = FLINCH; o->aux = 0; }
        else if (c >= 11) { o->phase = STAND; o->aux = 0; }
        break;
    }
}

/* $58 fireball: arcs with gravity; on the floor it becomes a column of five
 * flames (the four others rise 0.25/0.5/0.75/1 px/f for 31 frames, sink back
 * for 31) that then vanish; a wall ends it. Shots pass through. */
static void ai_fire(Obj *o)
{
    o->cls = 0xD4;
    en_loop_all(o);
    switch (o->phase) {
    case 0: {                                                 /* thrown */
        o->vy += 0x41;
        o->x += o->vx; o->y += o->vy;
        int x = px(o->x), y = px(o->y);
        if (en_solid(en_tile(o->stage, x + (o->vx < 0 ? -3 : 3), y))) { o->fate = 2; return; }
        if (o->vy > 0 && en_solid(en_tile(o->stage, x, y + 4))) {
            o->y = (((y + 4) & ~15) - 4) << 8;
            static const int rise[4] = {0x41, 0x82, 0xC4, 0x106};
            for (int i = 0; i < 4; ++i) {
                int s = en_spawn(o->stage, FIRE, x, px(o->y), o->right);
                if (s < 0) break;
                en_set_speed(s, 0, -rise[i]);
                W(O_PHASE + s, 1); W(O_TIMER + s, 31);
            }
            o->vx = o->vy = 0; o->phase = 1; o->timer = 31;
        }
        break;
    }
    case 1:                                                   /* rise */
        o->y += o->vy;
        if (--o->timer <= 0) { o->vy = -o->vy; o->timer = 31; o->phase = 2; }
        break;
    case 2:                                                   /* sink, then gone */
        o->y += o->vy;
        if (--o->timer <= 0) o->fate = 2;
        break;
    }
}

AiFn mm6_boss_heat(uint8_t kind)
{
    switch (kind) {
    case BODY: return ai_heat;
    case FIRE: return ai_fire;
    default: return NULL;
    }
}
