/* Mega Man 2's Air Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/bosses/MM2_BOSSES.md). Body: kind $81; tornado: $94.
 *
 * MM2 (bank0B $82E3): he never turns toward the player. Three times: a volley
 * of 6 tornadoes from one of 5 patterns (rng mod 5) that fly out and freeze,
 * a wait of 66-74 frames, then he blows: a wind that grows by 1/16 px/f per
 * frame up to 4 px/f pushes the player and carries the tornadoes away in his
 * facing. When no tornado is left, the next volley. After the third: two hops
 * across the room (4.90 up / 1.22 forward, then 7.46 / 1.60), then he turns
 * round. */
#include "mm6_enemies_ai.h"

enum { BODY = 0x81, TORNADO = 0x94 };
enum { INIT = 0, VOLLEY = 1, WAIT = 2, BLOW = 3, JUMP = 4 };
#define BODY_SLOT 8

/* bank0B tables, PRG offsets (file offset - 16) */
enum { T_COUNT = 0x2C37E, T_YSUB = 0x2C383, T_Y = 0x2C3A1, T_XSUB = 0x2C3BF, T_X = 0x2C3DD, T_DELAY = 0x2C3FB };

static int room_x(const Obj *o) { return px(o->x) & 0xFF; }

/* MM6's intro leaves him a few px above the floor: stand on it as MM2's entrance does (half height 16) */
static void snap_floor(Obj *o)
{
    for (int d = 0; d < 32; ++d) {
        int foot = px(o->y) + 16 + d;
        if (en_solid(en_tile(o->stage, px(o->x), foot))) { o->y = (int32_t)((foot & ~15) - 16) << 8; return; }
    }
}

/* Push the player (slot 0) by dx (8.8) unless MM6 knocks him back; walls stop him (MM2
 * player_handle_conveyor: the wind adds to his own speed, tile collision still applies). */
static void wind_push(const Obj *o, int dx)
{
    if (R(0x95)) return;                                      /* hurt knockback (MM2 state 2) */
    int x, y; en_player_pos(&x, &y);
    int dir = dx > 0 ? 1 : -1;
    for (int step = dx; step * dir > 0; step -= dir * 0x100) {   /* as far as the wall lets him */
        int32_t nx = en_get_x(0) + step;
        int edge = px(nx) + 8 * dir, blocked = 0;
        for (int dy = -8; dy <= 8; dy += 8) blocked |= en_solid(en_tile(o->stage, edge, y + dy));
        if (blocked) continue;
        W(O_XPAGE, (uint8_t)(nx >> 16)); W(O_X, (uint8_t)(nx >> 8)); W(O_XSUB, (uint8_t)nx);
        return;
    }
}

/* airman_phase2_ai / airman_spawn_tornado_loop: pattern p, 6 tornadoes at his centre */
static void volley(Obj *o)
{
    const uint8_t *m = en_mm2();
    int p = R(0xDF) % 5;
    o->aux = m[T_COUNT + p];
    for (int k = 0; k < 6; ++k) {
        int i = p * 6 + k;
        int s = en_spawn(o->stage, TORNADO, px(o->x), px(o->y), o->right);
        if (s < 0) break;
        int vy = (int8_t)m[T_Y + i] * 256 + m[T_YSUB + i];    /* + = up */
        int vx = m[T_X + i] * 256 + m[T_XSUB + i];
        en_set_speed(s, o->right ? vx : -vx, -vy);
        W(O_TIMER + s, m[T_DELAY + i]);
    }
}

static void ai_air(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    switch (o->phase) {
    case INIT:                                                /* MM2 starts at x 200 facing left */
        o->right = room_x(o) < 0x80;
        o->timer = 0; o->vx = o->vy = 0;
        snap_floor(o);
        o->phase = VOLLEY;
        /* fall through */
    case VOLLEY:                                              /* one frame: wind off, volley or jump */
        o->vx = 0;
        en_hold(o, BOSS_AIR_67);
        if (o->timer == 3) {
            o->timer = 0;
            o->vy = 0x100;                                    /* y_vel $FF: lands on the first frame */
            o->phase = JUMP;
            en_hold(o, BOSS_AIR_68);
            break;
        }
        volley(o);
        o->timer++;
        o->phase = WAIT;
        break;
    case WAIT:                                                /* anim 0 while they fly out and stop */
        en_hold(o, BOSS_AIR_67);
        if (--o->aux <= 0) { o->aux = 0; o->phase = BLOW; }
        break;
    case BLOW: {                                              /* anims 1,2 (4 f each) while any is alive */
        if (!en_count(o->stage, TORNADO)) { o->phase = VOLLEY; o->vx = 0; o->aux = 0; break; }
        int c = o->aux < 255 ? o->aux++ : o->aux;
        en_hold(o, BOSS_AIR_67 + (c < 4 ? 0 : 1 + ((c - 4) / 4) % 2));
        o->vx += 0x10;                                        /* wind speed, read by the tornadoes */
        if (o->vx >= 0x400) o->vx = 0x400;
        wind_push(o, o->right ? o->vx : -o->vx);
        break;
    }
    case JUMP: {                                              /* sprite $68 */
        en_hold(o, BOSS_AIR_68);
        int32_t ox = o->x;
        int v = o->vx;
        o->vx = o->right ? v : -v;
        int landed = en_move_terrain(o, 11, 16);
        o->vx = v;
        int room = px(ox) & ~0xFF, x = px(o->x) - room;       /* MM2 clamps x to 8..248 */
        if (x < 8) o->x = (int32_t)(room + 8) << 8;
        if (x > 248) o->x = (int32_t)(room + 248) << 8;
        if (!landed) { o->vy += 0x41; break; }
        static const int hop_vy[3] = {0x4E6, 0x776, 0}, hop_vx[3] = {0x139, 0x19A, 0};
        o->vy = -hop_vy[o->timer]; o->vx = hop_vx[o->timer];
        if (++o->timer == 3) {
            o->vx = o->vy = 0;
            o->right = !o->right;
            o->timer = 0;
            o->phase = VOLLEY;
            en_hold(o, BOSS_AIR_67);
        }
        break;
    }
    }
}

/* $5D tornado (bank0E $B74B): flies for 'delay' frames then stops; while Air Man blows
 * it takes his wind speed in its facing. Shots bounce off; leaves at screen x < 8 / >= 248. */
static void ai_tornado(Obj *o)
{
    o->cls = 0x64;
    en_loop_all(o);
    if (R(O_TYPE + BODY_SLOT) == 0 || R(O_BANK + BODY_SLOT) != 0x39) { o->fate = 2; return; }   /* Air Man died */
    if (o->timer && --o->timer == 0) o->vx = o->vy = 0;
    if (R(O_PHASE + BODY_SLOT) == BLOW) {
        int w = R(O_VX + BODY_SLOT) << 8 | R(O_VXSUB + BODY_SLOT);
        o->vx = o->right ? w : -w;
    }
    en_move_free(o);
    int x = room_x(o), y = px(o->y);
    if (x < 8 || x >= 248 || y >= 240) o->fate = 2;
}

AiFn mm6_boss_air(uint8_t kind)
{
    switch (kind) {
    case BODY: return ai_air;
    case TORNADO: return ai_tornado;
    default: return NULL;
    }
}
