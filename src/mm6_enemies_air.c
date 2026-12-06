/* Mega Man 2 enemies: Air Man's stage, plus the Pipi family (Air and Wood) and Scworm (Air, Quick, Flash).
 * Framework and helpers: mm6_enemies_ai.h. */
#include "mm6_enemies_ai.h"
#include <stdlib.h>

#define AIR_STAGE 1

/* MM2 draws every enemy sprite behind the BG in Air Man's stage (clouds hide them). */
static void air_prio(const Obj *o)
{
    if (o->stage == AIR_STAGE) W(O_FLAGS + o->slot, R(O_FLAGS + o->slot) | 0x20);
}
static void kill_slot(int s) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF); }
static int player_right(void) { return (R(O_FLAGS) & 0x40) != 0; }

/* Move the player (slot 0) by an 8.8 delta. */
static void move_player(int dx, int dy)
{
    int32_t x = en_get_x(0) + dx, y = en_get_y(0) + dy;
    W(O_XPAGE, (uint8_t)(x >> 16)); W(O_X, (uint8_t)(x >> 8)); W(O_XSUB, (uint8_t)x);
    W(O_YPAGE, (uint8_t)(y >> 16)); W(O_Y, (uint8_t)(y >> 8)); W(O_YSUB, (uint8_t)y);
}

/* MM2 calc_entity_velocity: `sp` on the major axis, the minor one scaled; faces the player. */
static void aim(Obj *o, int sp)
{
    int x, y; en_player_pos(&x, &y);
    int dx = x - px(o->x), dy = y - px(o->y), ax = abs(dx), ay = abs(dy);
    int vx = ax >= ay ? sp : (ay ? sp * ax / ay : 0), vy = ay > ax ? sp : (ax ? sp * ay / ax : 0);
    o->vx = dx < 0 ? -vx : vx; o->vy = dy < 0 ? -vy : vy;
    o->right = dx > 0;
}

/* Is the player touching the box (|dx| < rx, |dy| < ry, MM2 contact ranges)? */
static int touches_player(const Obj *o, int rx, int ry)
{
    int x, y; en_player_pos(&x, &y);
    return abs(x - px(o->x)) < rx && abs(y - px(o->y)) < ry;
}

/* ---- $36 Matasaburo ------------------------------------------------------ */
/* Static, always faces left; pushes the player left 0.637 px/f while he is anywhere to its left. */
static void ai_matasaburo(Obj *o)
{
    air_prio(o);
    o->right = 0;
    en_loop_all(o);                                           /* $29, then $2A/$2B: 68-frame loop */
    if (en_take_hits(o) == 2) return;
    int x, y; en_player_pos(&x, &y);
    if (x >= px(o->x)) return;
    int nx = px(en_get_x(0) - 0xA3);
    if (nx - CAM_X < 12) return;                              /* the screen's left edge */
    for (int dy = -8; dy <= 8; dy += 8)
        if (en_solid(en_tile(o->stage, nx - 8, y + dy))) return;
    move_player(-0xA3, 0);
}

/* ---- Pipi family --------------------------------------------------------- */
/* $37 spawner: follows the player; every 187 frames a Pipi from the screen edge he faces,
 * if no Pipi and fewer than 2 Copipi are alive. One spawner at a time (aux = initialised).
 * A live despawner ($39) removes it. */
static void ai_pipi_spawner(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    if (en_count(o->stage, 0x39)) { o->fate = 2; return; }
    if (!o->aux) {
        uint8_t me = R(O_TYPE + o->slot);
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
            if (s != o->slot && R(O_TYPE + s) == me && R(O_AUX + s)) { o->fate = 2; return; }
        o->aux = 1;
    }
    int x, y; en_player_pos(&x, &y);                          /* kept on the camera (the player can be */
    if (x < CAM_X + 8) x = CAM_X + 8;                         /* off it while he teleports in) */
    if (x > CAM_X + 248) x = CAM_X + 248;
    o->x = (int32_t)x << 8;
    if (o->timer == 0) {
        o->timer = 187;
        if (!en_count(o->stage, 0x38) && en_count(o->stage, 0x3C) < 2) {
            int r = !player_right();                          /* comes toward the player's face */
            int j = en_spawn(o->stage, 0x38, CAM_X + (r ? 8 : 248), px(o->y), r);
            if (j >= 0) en_set_speed(j, r ? 0x20C : -0x20C, 0);
        }
    }
    o->timer--;
}

/* $39 despawner: removes every Pipi spawner, then itself. It is often placed at x 0 of a
 * page and so removed as offscreen right after its first frame: it finds the spawners' type
 * id by creating one (and deleting it again) and removes those slots at once; spawners also
 * remove themselves while one is alive (when no slot was free). */
static void ai_pipi_despawner(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    int j = en_spawn(o->stage, 0x37, px(o->x), px(o->y), 0);
    if (j >= 0) {
        uint8_t t = R(O_TYPE + j);
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) if (R(O_TYPE + s) == t) kill_slot(s);
    }
    if (o->phase++) o->fate = 2;
}

/* $38 Pipi: flies straight at 2.047 px/f carrying its egg; drops it when the player is
 * within 48 px horizontally. aux = egg slot, vy = egg's type id (the Pipi never moves in y),
 * timer = anim counter, phase 0 carrying / 1 released. */
static void ai_pipi(Obj *o)
{
    air_prio(o);
    if (o->phase == 0 && !o->vy) {                            /* first frame: the egg */
        int j = en_spawn(o->stage, 0x3A, px(o->x), px(o->y) + 16, 0);
        if (j < 0) { o->fate = 2; return; }
        o->aux = j; o->vy = R(O_TYPE + j);
    }
    int egg = o->phase == 0 && R(O_TYPE + o->aux) == o->vy && R(O_PHASE + o->aux) == 0 ? o->aux : -1;
    if (en_take_hits(o) == 2) { if (egg >= 0) kill_slot(egg); return; }
    o->x += o->vx;
    o->timer++;
    if (o->phase == 0) {
        en_cycle(o, 0, 1, o->timer);
        int x, y; en_player_pos(&x, &y);
        if (egg >= 0 && abs(x - px(o->x)) < 0x30) {
            W(O_PHASE + egg, 1); en_set_speed(egg, 0, -0x100);
            o->phase = 1; o->timer = 0;
        }
    } else en_hold(o, o->timer < 5 ? 2 : 3);
    if (o->timer > 200) o->timer = 200;
    if (egg >= 0) {
        if (en_offscreen(o)) { kill_slot(egg); return; }
        int32_t ex = o->x, ey = o->y + (16 << 8);
        W(O_XPAGE + egg, (uint8_t)(ex >> 16)); W(O_X + egg, (uint8_t)(ex >> 8)); W(O_XSUB + egg, (uint8_t)ex);
        W(O_Y + egg, (uint8_t)(ey >> 8)); W(O_YSUB + egg, (uint8_t)ey);
    }
}

/* $3A egg: held by its Pipi (phase 0), then falls (phase 1) and hatches on terrain or on
 * touching the player into two shell halves and up to 8 Copipi. */
static void ai_pipi_egg(Obj *o)
{
    air_prio(o);
    en_hold(o, 0);
    if (o->phase == 0) { o->cls = 0; return; }
    o->cls = 0xA0;                                            /* shootable, harmless to touch */
    if (en_take_hits(o) == 2) return;
    int hatch = touches_player(o, 14, 16);
    int ty = px(o->y) + (o->vy >= 0 ? 7 : -7);
    if (en_solid(en_tile(o->stage, px(o->x) - 7, ty)) || en_solid(en_tile(o->stage, px(o->x) + 7, ty))) hatch = 1;
    if (!hatch) { en_gravity(o); en_move_free(o); return; }
    int x = px(o->x), y = px(o->y);
    for (int r = 0; r < 2; ++r) {
        int j = en_spawn(o->stage, 0x3B, x, y, r);
        if (j >= 0) en_set_speed(j, r ? 0x100 : -0x100, -0x400);
    }
    /* Copipi 7..0: facing right, x speed, y speed (+ = down), burst frames */
    static const int16_t k[8][4] = {
        {1, 0x16A, 0x16A, 11}, {1, 0x1F0, -0x07B, 33}, {1, 0x1A8, -0x11E, 28}, {1, 0x16A, -0x16A, 11},
        {1, 0x07B, -0x1F0, 33}, {0, 0, -0x200, 16}, {0, 0x09E, -0x1E6, 25}, {0, 0x1E6, -0x09E, 25}};
    for (int i = 7; i >= 0; --i) {
        int j = en_spawn(o->stage, 0x3C, x, y, k[i][0]);
        if (j < 0) break;
        en_set_speed(j, k[i][0] ? k[i][1] : -k[i][1], k[i][2]);
        W(O_TIMER + j, k[i][3]);
    }
    o->fate = 2;
}

/* $3B shell half: ballistic, through terrain, no collision. */
static void ai_egg_shell(Obj *o)
{
    air_prio(o);
    o->cls = 0;
    en_hold(o, 0);
    en_gravity(o);
    en_move_free(o);
}

/* $3C Copipi: bursts out for its timer, then aims once at the player (1.277 px/f) and flies on. */
static void ai_copipi(Obj *o)
{
    air_prio(o);
    en_loop_all(o);
    if (en_take_hits(o) == 2) return;
    if (o->phase == 0) {
        if (o->timer) o->timer--;
        else { aim(o, 0x147); o->phase = 1; }
    }
    en_move_free(o);
}

/* ---- Kaminari Goro ------------------------------------------------------- */
/* $3E cloud: a platform (half-width 16 + the player's 8, top 8 px above its centre) that
 * moves round a 16-step circle, 42 frames per step, carrying the player.
 * phase 0 = first frame (spawns the rider), aux = step, timer = frames left in the step. */
static void ai_kaminari_cloud(Obj *o)
{
    static const int8_t dir[16][2] = {                         /* x, y (+ = down) in units of the table */
        {-4, 0}, {-3, 1}, {-2, 2}, {-1, 3}, {0, 4}, {1, 3}, {2, 2}, {3, 1},
        {4, 0}, {3, -1}, {2, -2}, {1, -3}, {0, -4}, {-1, -3}, {-2, -2}, {-3, -1}};
    static const int16_t mag[5] = {0, 0x32, 0x5C, 0x79, 0x8B};
    air_prio(o);
    o->cls = 0x50; o->hitbox = 0x1B;                          /* solid, 16x8 half-size */
    en_loop_all(o);
    if (o->phase == 0) {
        int j = en_spawn(o->stage, 0x3D, px(o->x), px(o->y) - 20, 0);
        if (j >= 0) { W(O_AUX + j, o->slot); en_set_speed(j, 0, R(O_TYPE + o->slot)); }
        o->phase = 1; o->timer = 0; o->aux = 0;
    }
    if (o->timer == 0) {
        int s = o->aux & 15, dx = dir[s][0], dy = dir[s][1];
        o->vx = dx < 0 ? -mag[-dx] : mag[dx];
        o->vy = dy < 0 ? -mag[-dy] : mag[dy];
        o->aux = (s + 1) & 15; o->timer = 42;
    }
    o->timer--;
    en_move_free(o);
    /* carry the player when he stands on it (inbox from the previous frame) */
    uint8_t in = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    int x, y; en_player_pos(&x, &y);
    if (in == 0x20 && y < px(o->y) - 8) move_player(o->vx, o->vy);
}

/* $3D rider: sits 20 px above its cloud (aux = cloud slot, vy = cloud's type id), faces
 * the player, throws a bolt every 157 frames (timer counts up; phase = throw-pose frames). */
static void ai_kaminari_goro(Obj *o)
{
    air_prio(o);
    int c = o->aux;
    if (c < FIRST_SLOT || c > LAST_SLOT || !o->vy || R(O_TYPE + c) != o->vy) { o->fate = 2; return; }
    if (en_take_hits(o) == 2) return;
    o->x = en_get_x(c); o->y = en_get_y(c) - (20 << 8);
    en_face_player(o);
    if (++o->timer >= 157) {
        int j = en_spawn(o->stage, 0x3F, px(o->x), px(o->y), o->right);
        if (j >= 0) en_set_speed(j, o->right ? 0x140 : -0x140, -0x400);
        o->timer = 0; o->phase = 18;
    }
    if (o->phase) { o->phase--; en_hold(o, 3); }
    else en_cycle(o, 0, 1, o->timer);
}

/* $3F bolt: ballistic arc through terrain; hurts, not shootable (shots pass). */
static void ai_kaminari_bolt(Obj *o)
{
    air_prio(o);
    o->cls = (uint8_t)(0xD0 | (o->cls & 0x0F));
    W(O_INBOX + o->slot, 0);
    en_hold(o, 0);
    en_gravity(o);
    en_move_free(o);
}

/* ---- Goblin / Air Tikki -------------------------------------------------- */
/* The head is BG map (already solid). $40 fades in BG palette 2, $41 palette 3, when the
 * player comes within 96 px; then puts out horns every 329 frames and Petit Goblins every
 * 64 frames while he is within 40 px. Immune: shots are absorbed.
 * phase 0 hidden, 1-4 fade steps, 5 active; timer = frame counter; aux = side toggle;
 * vy = horn countdown (the goblin never moves). */
static const uint8_t k_goblin_fade[4][3] = {{0x21, 0x21, 0x21}, {0x31, 0x35, 0x21}, {0x30, 0x25, 0x10}, {0x30, 0x15, 0x0F}};
static void goblin_palette(int pal, int step)
{
    for (int i = 0; i < 3; ++i) W(0x0360 + pal * 4 + 1 + i, k_goblin_fade[step][i]);
    W(0x46, 1);
}
static void goblin(Obj *o, int pal)
{
    air_prio(o);
    W(O_INBOX + o->slot, 0);
    en_face_player(o);
    int x, y; en_player_pos(&x, &y);
    int dx = abs(x - px(o->x));
    o->timer = (o->timer + 1) & 0xFF;
    if (o->phase == 0) {
        o->hidden = 1; o->cls = 0;
        if (R(0x0360 + pal * 4 + 2) == 0x15) o->phase = 5;
        else if (dx < 0x60) { o->phase = 1; o->timer = 0; }
        else return;
    }
    o->cls = 0xA0;
    en_cycle(o, 0, 1, o->timer);
    if (o->phase < 5) {
        if ((o->timer & 3) == 0) { goblin_palette(pal, o->phase - 1); o->phase++; }
        if (o->phase < 5) return;
        o->vy = 0;
    }
    if (dx < 0x28 && (o->timer & 0x3F) == 0 && en_count(o->stage, 0x45) < 3) {
        int r = !(o->aux & 1);
        int j = en_spawn(o->stage, 0x45, px(o->x) + (r ? 29 : -29), px(o->y) + 3, r);
        if (j >= 0) { en_set_speed(j, r ? 0x6C : -0x6C, 0); W(O_TIMER + j, 0x3F); }
        o->aux++;
    }
    if (o->vy <= 0) {
        for (int r = 0; r < 2; ++r) {
            int j = en_spawn(o->stage, 0x44, px(o->x) + (r ? 29 : -29), px(o->y) - 37, r);
            if (j >= 0) { en_set_speed(j, 0, -0x20); W(O_TIMER + j, 0x78); }
        }
        o->vy = 0x148;
    }
    o->vy--;
}
static void ai_goblin_a(Obj *o) { goblin(o, 2); }
static void ai_goblin_b(Obj *o) { goblin(o, 3); }

/* $42/$43: one shot, hides goblin palette 2 / 3 again so the next goblin can fade in. */
static void ai_goblin_cleanup_a(Obj *o) { goblin_palette(2, 0); o->hidden = 1; o->cls = 0; o->fate = 2; }
static void ai_goblin_cleanup_b(Obj *o) { goblin_palette(3, 0); o->hidden = 1; o->cls = 0; o->fate = 2; }

/* $44 horn: rises 0.125 px/f for 120 frames, holds 62, drops 1.25 px/f for 11, goes.
 * Hurts; deflects every shot. */
static void ai_goblin_horn(Obj *o)
{
    air_prio(o);
    o->cls = (uint8_t)(0x60 | (o->cls & 0x0F));
    W(O_INBOX + o->slot, 0);
    en_hold(o, 0);
    if (o->timer == 0) {
        if (o->phase == 0) { o->phase = 1; o->vy = 0; o->timer = 0x3E; }
        else if (o->phase == 1) { o->phase = 2; o->vy = 0x140; o->timer = 0x0B; }
        else { o->fate = 2; return; }
    }
    o->timer--;
    en_move_free(o);
}

/* $45 Petit Goblin: drifts out 63 frames, shoots up 3.2 px/f for 26, then homes like Telly
 * (0.258 px/f, re-aim every 16 frames). */
static void ai_petit_goblin(Obj *o)
{
    air_prio(o);
    en_loop_all(o);
    if (en_take_hits(o) == 2) return;
    switch (o->phase) {
    case 0:
        if (o->timer == 0) { o->phase = 1; o->vx = 0; o->vy = -0x333; o->timer = 0x1A; break; }
        o->timer--; en_move_free(o);
        break;
    case 1:
        if (o->timer == 0) { o->phase = 2; o->vx = o->vy = 0; break; }
        o->timer--; en_move_free(o);
        break;
    default:
        if (o->timer == 0) { aim(o, 0x42); o->timer = 0x10; }
        o->timer--; en_move_free(o);
        break;
    }
}

/* ---- Scworm -------------------------------------------------------------- */
/* $50 nest: every 32 frames, if fewer than 3 worms and the player is within 72 px, faces
 * him and launches a worm from its mouth. */
static void ai_scworm_nest(Obj *o)
{
    air_prio(o);
    en_hold(o, 0);
    if (en_take_hits(o) == 2) return;
    if (o->timer == 0) {
        o->timer = 0x20;
        int x, y; en_player_pos(&x, &y);
        if (en_count(o->stage, 0x51) < 3 && abs(x - px(o->x)) < 0x48) {
            en_face_player(o);
            int j = en_spawn(o->stage, 0x51, px(o->x), px(o->y) - 12, o->right);
            if (j >= 0) W(O_TIMER + j, 0x1F);
        }
    }
    o->timer--;
}

/* $51 worm: emerges 31 frames, jumps at the player (lands 0-31 px short), wriggles 93
 * frames, vanishes. phase 0 emerge, 1 air, 2 ground, 3 vanish; aux = anim counter. */
static void ai_scworm(Obj *o)
{
    air_prio(o);
    if (en_take_hits(o) == 2) return;
    o->aux = (o->aux + 1) & 0xFF;
    switch (o->phase) {
    case 0:
        if (o->aux < 18) en_cycle(o, 0, 5, o->aux);
        else en_cycle(o, 6, 9, o->aux);
        if (o->timer) { o->timer--; break; }
        {
            int x, y; en_player_pos(&x, &y);
            en_face_player(o);
            int d = abs(x - px(o->x)) - (R(0xDF) & 31);
            if (d < 0) d = 0;
            o->vx = (o->right ? 1 : -1) * d * 8;
            o->vy = -0x400;
            o->phase = 1;
        }
        break;
    case 1:
        en_cycle(o, 6, 9, o->aux);
        en_gravity(o);
        if (o->vy <= 0) en_move_free(o);
        else if (en_move_terrain(o, 6, 8)) { o->vx = 0; o->phase = 2; o->timer = 0x5D; }
        break;
    case 2:
        en_cycle(o, 6, 9, o->aux);
        if (o->timer) { o->timer--; break; }
        o->phase = 3; o->aux = 0;
        /* fall through */
    default:
        en_cycle(o, 10, 14, o->aux);
        if (o->aux >= 15) o->fate = 2;
        break;
    }
}

AiFn mm6_ai_air(uint8_t mm2)
{
    switch (mm2) {
    case 0x36: return ai_matasaburo;
    case 0x37: return ai_pipi_spawner;
    case 0x38: return ai_pipi;
    case 0x39: return ai_pipi_despawner;
    case 0x3A: return ai_pipi_egg;
    case 0x3B: return ai_egg_shell;
    case 0x3C: return ai_copipi;
    case 0x3D: return ai_kaminari_goro;
    case 0x3E: return ai_kaminari_cloud;
    case 0x3F: return ai_kaminari_bolt;
    case 0x40: return ai_goblin_a;
    case 0x41: return ai_goblin_b;
    case 0x42: return ai_goblin_cleanup_a;
    case 0x43: return ai_goblin_cleanup_b;
    case 0x44: return ai_goblin_horn;
    case 0x45: return ai_petit_goblin;
    case 0x50: return ai_scworm_nest;
    case 0x51: return ai_scworm;
    default: return NULL;
    }
}
