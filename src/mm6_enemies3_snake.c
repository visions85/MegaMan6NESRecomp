/* MM3 enemies of Snake Man's stage (mm6_enemies_ai.h).
 *
 * $00 Dada, $01 Potton, $04 Bubukan, $05 Jamacy, $06 Bomb Flier, $0B cloud
 * platform, $60/$61 Petit Snakey, $66/$67 Big Snakey's invisible body blocks,
 * $70 its static sprite, $71 Big Snakey; plus the stage's BG palette flicker
 * and Big Snakey's animated BG body (snake_body, run by the stage tick).
 * Numbers from MM3 bank $1D (main_dada, main_potton, main_copipi, main_bubukan,
 * main_jamacy, main_bomb_flier, main_cloud_platform, main_petit_snakey,
 * main_big_snakey) and bank $09; MM3 y speeds (+ = up) are negated. */
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "cyc_core.h"
#include <stddef.h>
#include <stdlib.h>

/* ---- helpers ------------------------------------------------------------- */
static void move_player(int32_t dx, int32_t dy)
{
    int32_t x = en_get_x(0) + dx, y = en_get_y(0) + dy;
    W(O_XPAGE, (uint8_t)(x >> 16)); W(O_X, (uint8_t)(x >> 8)); W(O_XSUB, (uint8_t)x);
    W(O_YPAGE, (uint8_t)(y >> 16)); W(O_Y, (uint8_t)(y >> 8)); W(O_YSUB, (uint8_t)y);
}
/* move by vx only, MM3 move_*_collide (wall at +-hx); 1 = hit a wall */
static int move_x_walls(Obj *o, int hx, int hy)
{
    int vy = o->vy; int32_t x0 = o->x;
    o->vy = 0; en_move_terrain(o, hx, hy); o->vy = vy;
    return o->vx && o->x == x0;
}
/* MM3 move_vertical_gravity with a floor probe at +hy; 1 = on the floor */
static int fall(Obj *o, int hx, int hy)
{
    int vx = o->vx;
    en_gravity3(o);
    o->vx = 0; int landed = en_move_terrain(o, hx, hy); o->vx = vx;
    return landed;
}
static int weapon_in(int slot)
{
    uint8_t v = R(O_INBOX + slot);
    return v && v != 0x20 && v != 0x30 && v != 0x40;
}
/* MM3 calc_homing_velocity: speed on the major axis, proportional on the other */
static void homing(int sx, int sy, int speed, int *vx, int *vy)
{
    int x, y; en_player_pos(&x, &y);
    int dx = abs(x - sx), dy = abs(y - sy);
    int a = speed, b = 0;
    if (dy >= dx) { b = dy ? speed * dx / dy : 0; *vx = b; *vy = a; }
    else { b = speed * dy / dx; *vx = a; *vy = b; }
    if (x < sx) *vx = -*vx;
    if (y < sy) *vy = -*vy;
}
/* MM3 calc_direction_to_player: 0 = up, 4 = right, 8 = down, 12 = left */
static int dir16(const Obj *o)
{
    static const uint8_t k_dir[32] = {4, 5, 6, 4, 8, 7, 6, 4, 12, 11, 10, 4, 8, 9, 10, 4,
                                      4, 3, 2, 4, 0, 1, 2, 4, 12, 13, 14, 4, 0, 15, 14, 4};
    int x, y; en_player_pos(&x, &y);
    int q = 0, dy = y - px(o->y), dx = x - px(o->x);
    if (dy < 0) { dy = -dy; q |= 4; }
    if (dx < 0) { dx = -dx; q |= 2; }
    int big = dx, small = dy;
    if (dx < dy) { big = dy; small = dx; q |= 1; }
    int sub = (big >> 2) >= small ? 0 : (big >> 1) >= small ? 1 : 2;
    return k_dir[q * 4 + sub];
}
/* one-way platform (MM3 flags bit0: CLS_ONEWAY), 16x8 with its top 8 px above y; 1 = stood on */
static int oneway(Obj *o)
{
    o->hitbox = 0x1B;
    return en_oneway(o);
}

/* ---- $00 Dada ---------------------------------------------------------------
 * Walks 1.5 px/f its way (walls stop it, it never turns there) and bounces on every
 * landing: 3.27, 3.27, 7.91 px/f up; every third landing it turns to the player.
 * timer = bounce index, aux = landings until it turns. */
static void dada(Obj *o)
{
    if (o->phase == 0) { en_face_player(o); o->phase = 1; o->aux = 3; o->timer = 0; o->vy = 0x55; }
    static const int16_t k_bounce[3] = {0x344, 0x344, 0x7EA};
    o->vx = o->right ? 0x180 : -0x180;
    move_x_walls(o, 12, 11);
    if (fall(o, 11, 16)) {
        o->vy = -k_bounce[o->timer % 3];
        if (--o->aux <= 0) { en_face_player(o); o->aux = 3; }
        o->timer = (o->timer + 1) % 3;
    }
    en_anim(o, 0x21, R(0xF3), 1);
    en_take_hits(o);
}

/* ---- $01 Potton -------------------------------------------------------------
 * Flies 1 px/f, turning at walls; when the player is within 4 px horizontally it stops,
 * opens (anim $23) and at its 7th frame drops a Copipi, then flies on (anim $24).
 * phase 1 flying / 2 stopping / 3 dropped, aux = anim counter.
 * Copipi: phase POT_BOMB; falls with gravity and explodes on landing (1 hp). */
enum { POT_BOMB = 0x80 };
static void potton(Obj *o)
{
    if (o->phase == POT_BOMB) {
        if (!o->timer) { o->timer = 1; o->hp = 1; o->vy = 0x55; }
        o->cls = 0x10 | 4; o->hitbox = (uint8_t)en_hitbox(22, 20);
        en_anim(o, 0x25, o->aux++ & 0xFF, 1);
        if (en_take_hits(o) == 2) return;
        if (fall(o, 7, 8)) o->fate = 6;                   /* $71, routine $00, hitbox kept: no drop */
        return;
    }
    o->cls = 0x10 | 2;
    if (o->phase == 0) { en_face_player(o); o->phase = 1; o->aux = 0; }
    int x, y; en_player_pos(&x, &y);
    if (o->phase != 2) {
        o->vx = o->right ? 0x100 : -0x100;
        if (move_x_walls(o, 8, 7)) o->right = !o->right;
        en_anim(o, o->phase == 1 ? 0x22 : 0x24, o->aux++ & 0xFF, 1);
        if (o->phase == 1 && abs(x - px(o->x)) < 4) { o->phase = 2; o->aux = 0; }
    } else {
        en_anim(o, 0x23, o->aux, 0);
        if (++o->aux >= 18) {                             /* anim_state 6 */
            int j = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) + 17, o->right);
            if (j >= 0) W(O_PHASE + j, POT_BOMB);
            o->phase = 3; o->aux = 0;
        }
    }
    en_take_hits(o);
}

/* ---- $04 Bubukan ------------------------------------------------------------
 * Runs 2 px/f (turning at walls) behind its pole: shots bounce. Within 64 px of the
 * player it crouches (anim $6A), then vaults: 7.3 px/f up from 16 px higher, now
 * vulnerable, dropping its pole; on landing it faces the player, waits 16 frames and
 * runs on (no more vaults). phase BU_RUN / BU_CROUCH / BU_VAULT / BU_LANDED,
 * aux = anim counter, timer = wait after landing. Pole: phase BU_POLE (gravity arc). */
enum { BU_RUN = 1, BU_CROUCH, BU_VAULT, BU_LANDED, BU_POLE = 0x80 };
static void bubukan(Obj *o)
{
    if (o->phase == BU_POLE) {
        if (!o->timer) { o->timer = 1; o->hp = 1; o->vy = -0x344; }
        o->cls = 0x10 | 2; o->hitbox = (uint8_t)en_hitbox(10, 20);
        en_anim_hold(o, 0x6C, 0);
        en_gravity3(o); o->y += o->vy;                   /* apply_y_speed: no terrain */
        en_take_hits(o);
        return;
    }
    if (o->phase == 0) { en_face_player(o); o->phase = BU_RUN; o->aux = 0; o->vy = 0x55; }
    int x, y; en_player_pos(&x, &y);
    int landed = fall(o, 7, 16);
    o->vx = o->right ? 0x200 : -0x200;
    switch (o->phase) {
    case BU_RUN:
        if (move_x_walls(o, 8, 11)) o->right = !o->right;
        en_anim(o, 0x69, o->aux++ & 0xFF, 1);
        if (abs(x - px(o->x)) < 64) { o->phase = BU_CROUCH; o->aux = 0; }
        break;
    case BU_CROUCH:
        en_anim(o, 0x6A, o->aux, 0);
        if (++o->aux >= 18) {                             /* anim_state 2: vault */
            o->phase = BU_VAULT; o->aux = 0;
            o->y -= 16 << 8; o->vy = -0x74D;
            int j = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 32 : -32), px(o->y), o->right);
            if (j >= 0) W(O_PHASE + j, BU_POLE);
        }
        break;
    case BU_VAULT:
        if (move_x_walls(o, 8, 11)) o->right = !o->right;
        en_anim(o, 0x6B, o->aux++ & 0xFF, 1);
        if (landed && o->aux > 1) { o->phase = BU_LANDED; o->aux = 0; o->timer = 16; en_face_player(o); }
        break;
    default:                                              /* BU_LANDED */
        en_anim(o, 0x6D, o->aux++ & 0xFF, 1);
        if (o->timer) { o->timer--; break; }
        if (move_x_walls(o, 8, 11)) o->right = !o->right;
        break;
    }
    if (o->phase <= BU_CROUCH) { o->cls = 0x60 | 4; W(O_INBOX + o->slot, 0); }   /* pole in front: tink */
    else { o->cls = 0x10 | 4; en_take_hits(o); }
}

/* ---- $05 Jamacy -------------------------------------------------------------
 * Moves vertically at 0.75 px/f, first upward if the player was to its right at spawn;
 * reverses after 96 frames, then every 192 frames. aux = 1 moving up, timer = countdown. */
static void jamacy(Obj *o)
{
    if (o->phase == 0) {
        int x, y; en_player_pos(&x, &y);
        o->phase = 1; o->timer = 96; o->aux = x > px(o->x);
    }
    o->right = 0;
    o->y += o->aux ? -0xC0 : 0xC0;
    if (--o->timer <= 0) { o->aux = !o->aux; o->timer = 192; }
    en_anim(o, 0x4F, R(0xF3), 1);
    o->cls = 0x10 | 2;
    en_take_hits(o);
}

/* ---- $06 Bomb Flier ---------------------------------------------------------
 * Flies a wave (14 steps of 5 frames, x magnitude toward its facing, raw y); the first
 * weapon hit is absorbed: it then plays anim $48 (shots pass) and flies straight at
 * 2.5 px/f, shootable (3 hp). phase 1 wave / 2 hit / 3 straight; timer = step frames,
 * aux = step (phase 1) or anim counter. */
static void bomb_flier(Obj *o)
{
    static const uint8_t k_idx[14] = {9, 10, 11, 12, 13, 14, 15, 1, 2, 3, 4, 5, 6, 7};
    static const int16_t k_y[16] = {-0x133, -0x11B, -0xD9, -0x75, 0, 0x75, 0xD9, 0x11B,
                                    0x133, 0x11B, 0xD9, 0x75, 0, -0x75, -0xD9, -0x11B};
    static const int16_t k_x[16] = {0, 0x75, 0xD9, 0x11B, 0x133, 0x11B, 0xD9, 0x75,
                                    0, 0x75, 0xD9, 0x11B, 0x133, 0x11B, 0xD9, 0x75};
    if (o->phase == 0) { en_face_player(o); o->phase = 1; o->timer = 0; o->aux = 0; }
    if (o->phase == 1) {
        o->cls = 0x10 | 2;
        if (o->timer <= 0) {
            int i = k_idx[o->aux % 14];
            o->vy = k_y[i]; o->vx = k_x[i];
            o->aux = (o->aux + 1) % 14; o->timer = 5;
        }
        o->timer--;
        o->y += o->vy; o->x += o->right ? o->vx : -o->vx;
        en_anim(o, 0x47, R(0xF3), 1);
        if (weapon_in(o->slot)) { o->phase = 2; o->aux = 0; }   /* absorbed: the shot is gone */
        W(O_INBOX + o->slot, 0);
        return;
    }
    if (o->phase == 2) {
        o->cls = 0xD0 | 2; W(O_INBOX + o->slot, 0);
        en_anim(o, 0x48, o->aux, 0);
        if (++o->aux >= en_anim_len(o, 0x48)) { o->phase = 3; o->aux = 0; }
        return;
    }
    o->cls = 0x10 | 2;
    en_anim(o, 0x49, o->aux++ & 0xFF, 1);
    o->x += o->right ? 0x280 : -0x280;
    en_take_hits(o);
}

/* ---- $0B cloud platform -------------------------------------------------------
 * An invisible trigger at its placed position; when the player touches it (24 x 20 px)
 * a cloud rises from the bottom of the screen (y $E8) at 0.8 px/f, zig-zagging at
 * 0.5 px/f (16 frames left, then 14-frame legs R R L L ...), not sideways while it is
 * still inside solid ground. One-way platform carrying the player. 180 frames after it
 * started it spawns a copy at its start x ((x & $F0) | 8 of the trigger). Despawns at
 * the top. phase: bit0 active, bit1 still in the ground, bit2 moving right;
 * timer = leg frames, aux = leg index, vx = start x (world px), vy = frames to the copy. */
enum { CL_ON = 1, CL_GROUND = 2, CL_RIGHT = 4 };
static void cloud_start(Obj *o, int sx)
{
    o->phase = CL_ON | CL_GROUND; o->timer = 16; o->aux = 0; o->vx = sx; o->vy = 180;
}
static void cloud(Obj *o)
{
    if (!(o->phase & CL_ON)) {
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        int x, y; en_player_pos(&x, &y);
        if (abs(x - px(o->x)) >= 24 || abs(y - px(o->y)) >= 20) return;
        cloud_start(o, (px(o->x) & ~0xF) | 8);
        o->y = 0xE8 << 8; o->x &= ~0xFF;
        o->hidden = 0;
    }
    int32_t x0 = o->x, y0 = o->y;
    o->y -= 0xCC;
    int skip = 0;
    if (o->phase & CL_GROUND) {
        if (en_solid(en_tile_here(o, 0, 6))) skip = 1;
        else o->phase &= ~CL_GROUND;
    }
    if (!skip) {
        static const uint8_t k_right[4] = {0, 1, 1, 0};
        o->x += (o->phase & CL_RIGHT) ? 0x80 : -0x80;
        if (--o->timer <= 0) {
            o->aux = (o->aux + 1) & 3;
            o->phase = (o->phase & ~CL_RIGHT) | (k_right[o->aux] ? CL_RIGHT : 0);
            o->timer = 14;
        }
    }
    if (o->vy > 0 && --o->vy == 0) {
        int j = en_spawn(o->stage, o->kd->type, o->vx, 0xE8, 0);
        if (j >= 0) {
            W(O_PHASE + j, CL_ON | CL_GROUND); W(O_TIMER + j, 16); W(O_AUX + j, 0);
            en_set_speed(j, o->vx, 180);
        }
    }
    o->right = 0;
    en_anim(o, 0x70, R(0xF3), 1);
    if (oneway(o) && !o->hidden) move_player(o->x - x0, o->y - y0);
}

/* ---- $60 / $61 Petit Snakey --------------------------------------------------
 * Wall turret facing the player's side at spawn. When its idle timer (36, then 120)
 * runs out and the player is within the 7 directions (of 16) on its side, it opens
 * ($D2 / $D5) for 16 frames and fires one 3.4 px/f shot aimed at him.
 * timer = idle timer, aux = open timer, vy = idle anim counter. Shot: phase PS_SHOT
 * (spawned as $60: only that kind holds anim $73). */
enum { PS_SHOT = 0x80 };
static void petit_snakey(Obj *o)
{
    if (o->phase == PS_SHOT) {
        o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(10, 8); W(O_INBOX + o->slot, 0);
        en_anim_hold(o, 0x73, 0);
        en_move_free(o);
        return;
    }
    int b = o->kd->type == 0x61;
    int idle = b ? 0xD4 : 0xD1, fire = b ? 0xD5 : 0xD2;
    if (o->phase == 0) { en_face_player(o); o->phase = 1; o->timer = 36; o->aux = 0; o->vy = 0; }
    o->vx = 0;
    if (o->aux) {
        if (--o->aux == 0) o->vy = 0;
    } else if (o->timer) o->timer--;
    else {
        int d = dir16(o);
        if ((o->right ? d - 1 : d - 9) >= 0 && (o->right ? d - 1 : d - 9) < 7) {
            o->aux = 16;
            int sx = px(o->x) + (o->right ? 4 : -4), sy = px(o->y);
            int j = en_spawn(o->stage, 0x60, sx, sy, o->right);
            if (j >= 0) {
                int vx, vy; homing(sx, sy, 0x366, &vx, &vy);
                W(O_PHASE + j, PS_SHOT); en_set_speed(j, vx, vy);
            }
        }
        o->timer = 120;
    }
    if (o->aux) en_anim_hold(o, fire, 0);
    else en_anim(o, idle, o->vy++ & 0x7F, 1);
    if (o->vy >= en_anim_len(o, idle)) o->vy = 0;
    o->cls = 0x10 | 4;
    en_take_hits(o);
}

/* ---- $66 / $67 invisible solid blocks (Big Snakey's BG body and neck) -------- */
static void snake_block(Obj *o)
{
    o->hidden = 1; o->cls = 0x50; W(O_INBOX + o->slot, 0);
    o->hitbox = o->kd->type == 0x66 ? 0x66 : 0x52;       /* MM3 shapes $15 (7x16) / $14 (4x48) */
}
static void snake_piece(Obj *o)
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    en_anim(o, 0xB9, o->aux++ & 0xFF, 1);
}

/* ---- $71 Big Snakey ------------------------------------------------------------
 * The head of a BG-drawn snake (10 hp). Picks a burst of 3, 3, 4 or 2 shots, waits
 * 120 frames, then opens its mouth and fires 4 px/f aimed shots 18 frames apart.
 * Death: every enemy above y $80 is removed, and the 8 head metatiles of the screen
 * are cleared one per frame, each with an explosion (bank $09).
 * phase 0 pick / 1 firing / SN_DEAD; timer = wait, aux = shots left, vx = shot delay. */
enum { SN_DEAD = 2, SN_EXPLODE = 3, SN_SHOT = 0x80 };
static void big_snakey(Obj *o)
{
    if (o->phase == SN_SHOT) {
        o->cls = 0xD0 | 2; o->hitbox = (uint8_t)en_hitbox(22, 20); W(O_INBOX + o->slot, 0);
        en_anim(o, 0xBA, o->aux++ & 0xFF, 1);
        en_move_free(o);
        return;
    }
    if (o->phase == SN_EXPLODE) { o->fate = 5; return; }
    if (o->phase == SN_DEAD) {
        static const uint8_t k_blk[8] = {0x05, 0x06, 0x07, 0x0D, 0x0E, 0x0F, 0x17, 0x1F};
        static const uint8_t k_ex[8] = {0xB0, 0xD0, 0xF0, 0xB0, 0xD0, 0xF0, 0xF0, 0xF0};
        static const uint8_t k_ey[8] = {0x10, 0x10, 0x10, 0x30, 0x30, 0x30, 0x50, 0x70};
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        int i = o->aux, page = px(o->x) >> 8;
        if (i >= 8) { o->fate = 2; return; }
        /* clear the 32x32 block (as the Proto Man walls: needs these cells as a switch group) */
        for (int c = 0; c < 4; ++c) {
            int cx = page * 256 + (k_blk[i] & 7) * 32 + (c & 1) * 16, cy = (k_blk[i] >> 3) * 32 + (c >> 1) * 16;
            int cell = mm6_crossover_switch_at(o->stage, cx, cy, 3);
            if (cell >= 0) mm6_crossover_switch(o->stage, cell);
        }
        int j = en_spawn(o->stage, o->kd->type, page * 256 + k_ex[i], k_ey[i], 0);
        if (j >= 0) W(O_PHASE + j, SN_EXPLODE);
        o->aux = i + 1;
        return;
    }
    static const uint8_t k_burst[4] = {3, 3, 4, 2};
    int open = 0;
    if (o->phase == 0) {
        o->phase = 1; o->aux = k_burst[(R(0xF3) + o->slot) & 3]; o->timer = 120; o->vx = 0;
    } else if (o->timer) o->timer--;
    else {
        open = 1;
        if (o->vx) o->vx--;
        else {
            int vx, vy; homing(px(o->x), px(o->y), 0x400, &vx, &vy);
            int j = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), vx > 0);
            if (j >= 0) { W(O_PHASE + j, SN_SHOT); en_set_speed(j, vx, vy); }
            if (--o->aux <= 0) { open = 0; o->phase = 0; }
            else o->vx = 18;
        }
    }
    o->right = 0;
    en_anim_hold(o, 0xB8, open);
    o->cls = 0x10 | 8;
    if (en_take_hits(o) == 2) {
        o->fate = 0;
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
            if (s != o->slot && R(O_TYPE + s) && R(O_SPRBANK + s) == R(O_SPRBANK + o->slot) && R(O_Y + s) < 0x80) {
                W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF);
            }
        o->phase = SN_DEAD; o->aux = 0; o->hidden = 1; o->cls = 0; o->hp = 0;
        en_stage_ram()[4] = 1;                            /* MM3 $55 != 0: the body stops (mm6_tick3_snake) */
    }
}

AiFn mm6_ai3_snake(uint8_t mm3)
{
    switch (mm3) {
    case 0x00: return dada;
    case 0x01: return potton;
    case 0x04: return bubukan;
    case 0x05: return jamacy;
    case 0x06: return bomb_flier;
    case 0x0B: return cloud;
    case 0x60: case 0x61: return petit_snakey;
    case 0x66: case 0x67: return snake_block;
    case 0x70: return snake_piece;
    case 0x71: return big_snakey;
    default: return NULL;
    }
}

/* Big Snakey's BG body (bank $09 subsystem 4, $8084, named gemini_platform_update in
 * the disassembly): on screens 5 and $0E until the head dies, a frame counter ($56)
 * runs; at its frame 0 of every 8 the six nametable rows $21EC-$228C (8 tiles each)
 * get the cycle's ($57 & 3) metatiles: 4 columns x 3 rows of ids from its table
 * ($8105 + base[cycle] + 3 * column), 2x2 tiles from the stage bank's $BB00-$BE00;
 * at frame 1 the same rows go 8 tiles to the right and the cycle advances. With
 * them it sets the y of its 8 invisible solid blocks ($66, MM3 slots $1F down to
 * $18 = x 104, 120, ... 216) from the 4-byte row of $814D: frame 0 the left four,
 * frame 1 the right four (block k gets byte 3 - (k & 3)). Tables are read from the
 * MM3 ROM. The nametable written is whichever one shows the body now.
 * en_stage_ram: [2] frame counter, [3] cycle, [4] head dead. */
#define B9(a) (9u * 0x2000u + ((unsigned)(a) - 0x8000u))
#define SNAKE_BANK (5u * 0x2000u)                        /* stage bank, MM3 $A000 */
static int body_nt(const uint8_t *ci, const uint8_t *m, const uint8_t *idx)
{
    uint8_t ok[256] = {0};
    for (int i = 0; i < 48; ++i)
        for (int q = 0; q < 4; ++q) ok[m[SNAKE_BANK + 0x1B00u + 0x100u * (unsigned)q + idx[i]]] = 1;
    int mask = 0;
    for (int nt = 0; nt < 2; ++nt) {
        int good = 1;
        for (int r = 0; r < 6 && good; ++r)
            for (int c = 0; c < 16 && good; ++c) good = ok[ci[nt * 0x400 + (0x1EC & 0x3E0) + r * 32 + 12 + c]];
        if (good) mask |= 1 << nt;
    }
    return mask;
}
static void snake_body(uint8_t *ram)
{
    const uint8_t *m = en_mm3();
    int page = R(0x57);
    if (!m || (page != 0x05 && page != 0x0E)) { ram[2] = ram[3] = ram[4] = 0; return; }
    if (ram[4]) return;
    int f = ram[2]++ & 7, cyc = ram[3] & 3;
    if (f > 1) return;
    const uint8_t *idx = m + B9(0x8105), *base = m + B9(0x8135), *col = m + B9(0x8139), *pcol = m + B9(0x813D);
    const uint8_t *hi = m + B9(0x8141), *lo = m + B9(0x8147), *ys = m + B9(0x814D);
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    int nts = ci && len >= 0x800 ? body_nt(ci, m, idx) : 0;
    uint8_t rows[6][8];
    for (int g = 0; g < 4; ++g)
        for (int r = 0; r < 3; ++r) {
            uint8_t id = idx[(base[cyc] + col[g] + r) & 0x3F];
            int c = pcol[g] & 7;
            for (int q = 0; q < 4; ++q) rows[2 * r + (q >> 1)][(c + (q & 1)) & 7] = m[SNAKE_BANK + 0x1B00u + 0x100u * (unsigned)q + id];
        }
    for (int nt = 0; nt < 2; ++nt)
        if (nts >> nt & 1)
            for (int r = 0; r < 6; ++r)
                cyc_mod_ciram_upload((size_t)nt * 0x400u + (((hi[r] << 8 | lo[r]) + (f ? 8 : 0)) & 0x3FF), rows[r], 8);
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        if (!R(O_TYPE + s) || R(O_CLASS + s) != 0x50 || R(O_HITBOX + s) != 0x66 || R(O_XPAGE + s) != page) continue;   /* snake_block $66 */
        int k = (R(O_X + s) - 0x68) >> 4;
        if (k < 0 || k > 7 || (k >= 4) != f) continue;
        W(O_Y + s, ys[cyc * 4 + 3 - (k & 3)]);
    }
    if (f) ram[3] = (uint8_t)(ram[3] + 1);
}

/* Palette animation $00 (bank $09): BG palette 3 = 20 31 21 / 20 21 21, every 9 frames.
 * en_stage_ram: [0] frame counter, [1] step. */
void mm6_tick3_snake(void)
{
    uint8_t *ram = en_stage_ram();
    snake_body(ram);
    if (++ram[0] < 9) return;
    ram[0] = 0; ram[1] ^= 1;
    W(0x036D, 0x20); W(0x036E, ram[1] ? 0x21 : 0x31); W(0x036F, 0x21); W(0x46, 1);
}
