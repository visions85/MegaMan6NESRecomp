/* Mega Man 2 enemies: Wood Man's stage (Pipi is in mm6_enemies_air.c).
 * Framework and helpers: mm6_enemies_ai.h. */
#include "mm6_enemies_ai.h"
#include <stdlib.h>

/* the kind's normal class byte (hurts + contact damage), as the framework sets it */
static uint8_t base_cls(const Obj *o)
{
    int c = o->kd->contact;
    return (uint8_t)(c ? 0x10 | (c > 15 ? 15 : c) : 0);
}

/* MM2 calc_entity_velocity: the larger axis gets sp, the other sp * minor / major */
static void aim(int dx, int dy, int sp, int *vx, int *vy)
{
    int ax = abs(dx), ay = abs(dy);
    int x = ax >= ay ? sp : (ay ? sp * ax / ay : 0), y = ay > ax ? sp : (ax ? sp * ay / ax : 0);
    *vx = dx < 0 ? -x : x; *vy = dy < 0 ? -y : y;
}

/* move x freely, then y with MM2's vertical tile probe (no wall check); 1 = landed */
static int move_vert(Obj *o, int hx, int hy)
{
    int vx = o->vx;
    o->x += vx; o->vx = 0;
    int landed = en_move_terrain(o, hx, hy);
    o->vx = vx;
    return landed;
}

/* another live object of the same MM6 type as o (slot), or -1 */
static int same_type_slot(const Obj *o, int want_phase)
{
    uint8_t t = R(O_TYPE + o->slot);
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == t && (want_phase < 0 || R(O_PHASE + s) == want_phase)) return s;
    return -1;
}

/* ---- $16 Batton ----------------------------------------------------------
 * phase 0 first frame, 1 hanging (timer), 2 unfolding, 3 flying (aux = anim
 * counter, re-aims every 15 frames), 4 retreating up after hurting the player. */
static void ai_batton(Obj *o)
{
    uint8_t in = R(O_INBOX + o->slot);
    if (o->phase <= 1) {                                      /* folded: MM2 shield (flags bit 3), every side */
        o->cls = base_cls(o); en_shield(o);
        W(O_INBOX + o->slot, 0);                              /* bounced: no damage */
    } else {
        o->cls = base_cls(o);
        if (en_take_hits(o) == 2) return;
    }
    switch (o->phase) {
    case 0:
        o->timer = (R(0xDF) & 1) ? 0x9C : 0x3E;
        o->phase = 1;
        /* fall through */
    case 1:
        en_hold(o, 0);
        if (--o->timer <= 0) { o->phase = 2; o->aux = 0; }
        break;
    case 2:                                                   /* ids 0..4 once, 5 frames each */
        en_cycle(o, 0, 4, o->aux);
        if (++o->aux >= 25) { o->phase = 3; o->aux = 0; }
        break;
    case 3:
    case 4:
        en_cycle(o, 5, 7, o->aux);
        if (++o->aux >= 15) {
            o->aux = 0;
            if (o->phase == 3) {
                int x, y; en_player_pos(&x, &y);
                int dx = x - px(o->x), dy = y - px(o->y);
                aim(dx, dy, 0x83, &o->vx, &o->vy);
                o->right = dx > 0;
            }
        }
        if (o->phase == 3 && in == 0x30) {                    /* hurt the player: retreat */
            o->vx = 0; o->vy = -0x200; o->phase = 4;
        }
        if (o->phase == 4) {
            int x = px(o->x), y = px(o->y) - 8;
            if (en_solid(en_tile(o->stage, x - 4, y)) || en_solid(en_tile(o->stage, x + 4, y))) {
                o->y = (int32_t)((y & ~15) + 16 + 8) << 8;
                o->vy = 0; o->phase = 1; o->timer = 0x3E; o->right = 0;
                en_hold(o, 0);
                break;
            }
        }
        en_move_free(o);
        break;
    }
}

/* ---- $17 Robbit / $18 carrot ---------------------------------------------
 * phase 0 sitting (timer), 1 airborne, 2-4 sitting and shooting; aux = anim
 * counter for the crouch frames. */
static void ai_robbit(Obj *o)
{
    if (en_take_hits(o) == 2) return;
    if (o->phase == 0 && o->timer == 0) {                     /* jump */
        en_face_player(o);
        o->vy = -0x4C0; o->vx = o->right ? 0xC0 : -0xC0;
        o->phase = 1; o->aux = 0;
    }
    if (o->phase >= 2 && o->timer == 0) {                     /* shoot */
        en_face_player(o);
        int j = en_spawn(o->stage, 0x18, px(o->x), px(o->y), o->right);
        if (j >= 0) {
            int x, y, vx, vy; en_player_pos(&x, &y);
            aim(x - px(o->x), y - px(o->y), 0x20C, &vx, &vy);
            en_set_speed(j, vx, vy);
        }
        o->timer = 0x3E;
        if (++o->phase == 5) o->phase = 0;
    }
    if (o->timer > 0) o->timer--;
    int falling = o->vy > 0;
    en_gravity(o);
    int landed = en_move_terrain(o, 12, 16);
    if (o->phase == 1 && falling && landed) {
        o->vx = 0; o->phase = 2; o->timer = 0x3E - 1; o->aux = 0;
    }
    /* anims: 1 at take-off then 2 held in the air; 3 on landing then 0 */
    if (o->phase == 1) en_hold(o, o->aux < 5 ? 1 : 2);
    else en_hold(o, o->phase == 2 && o->aux < 5 ? 3 : 0);
    if (o->aux < 255) o->aux++;
}

static void ai_carrot(Obj *o)
{
    W(O_INBOX + o->slot, 0);                                  /* not shootable */
    en_move_free(o);
    en_hold(o, 0);
}

/* ---- Friender (Hot Dog): $1C controller, $19 head, $1A tail, $1B fireball -
 * The dog's 64x64 body is BG tiles (MM2 friender_tile_data, 8 blocks of 4x4
 * tile ids at bank0E $A274): blocks 0-3 = the dog, 4-7 = erased. */
#define FRIENDER_TILES 0x3A274u
#define FRIENDER_XOFF  0x3A10Eu                               /* death explosion scatter */
#define FRIENDER_YOFF  0x3A122u
enum { FD_FALL, FD_LAND, FD_ALIVE, FD_ERASE };

static void friender_block(const Obj *o, int b, int erase)
{
    static const int8_t yo[4] = {-16, 0, -16, 0}, xo[4] = {0, 0, 32, 32};
    int wx = px(o->x) + xo[b], y = (px(o->y) + yo[b]) & 0xE0;
    /* MM6 runs with horizontal mirroring: CIRAM $000 / $400 are the camera page's
     * nametable ($FA bit 0, PPUCTRL $2800 select) and the next one */
    int nt = (R(0xFA) + (wx >> 8) - R(0x57)) & 1, col = (wx & 0xE0) >> 3, row = y >> 3;
    const uint8_t *t = en_mm2() + FRIENDER_TILES + (unsigned)(b + (erase ? 4 : 0)) * 16;
    for (int r = 0; r < 4 && row + r < 30; ++r) cyc_mod_ciram_upload((size_t)(nt * 0x400 + (row + r) * 32 + col), t + r * 4, 4);
}

/* $1C: phase FD_*, aux = block drawn this frame (0-3), timer = erase frames */
static void ai_friender(Obj *o)
{
    static const uint8_t floor_y[3] = {0x88, 0x68, 0x48};
    W(O_INBOX + o->slot, 0);
    o->cls = 0;
    if (o->phase == FD_FALL) {
        int p = (px(o->x) >> 8) - 6, thr = floor_y[p < 0 ? 0 : p > 2 ? 2 : p];
        en_hold(o, 0);
        o->y += 8 << 8;
        if (px(o->y) >= thr) { o->y = (int32_t)thr << 8; o->phase = FD_LAND; o->aux = 0; }
        return;
    }
    if (!en_mm2()) { o->hidden = 1; return; }
    friender_block(o, o->aux, o->phase == FD_ERASE);
    if (o->phase == FD_LAND) {
        en_hold(o, 0);
        if (o->aux == 3) {
            int j = en_spawn(o->stage, 0x19, px(o->x), px(o->y), 0);
            if (j >= 0) {
                int r = R(0xDF) & 3;
                W(O_TIMER + j, 8); W(O_AUX + j, r == 0 ? 3 : r == 2 ? 9 : 6);
                en_set_speed(j, R(O_TYPE + o->slot), o->slot);      /* parent: type, slot */
            }
            j = en_spawn(o->stage, 0x1A, px(o->x) + 47, px(o->y) - 12, 0);
            if (j >= 0) en_set_speed(j, R(O_TYPE + o->slot), o->slot);
            o->phase = FD_ALIVE;
        }
    }
    if (o->phase != FD_LAND) o->hidden = 1;
    if (o->phase == FD_ERASE && ++o->timer >= 8) o->fate = 2;
    o->aux = (o->aux + 1) & 3;
}

/* parent slot stored by the controller in vx (its type) / vy (its slot) */
static int friender_parent(const Obj *o)
{
    int s = o->vy;
    if (s < FIRST_SLOT || s > LAST_SLOT || R(O_TYPE + s) != (uint8_t)o->vx) return -1;
    return s;
}

static void friender_palette(int hit)
{
    static const uint8_t pal[2][3] = {{0x08, 0x2C, 0x12}, {0x08, 0x20, 0x20}};
    int ch = 0;
    for (int i = 0; i < 3; ++i)
        if (R(0x036D + i) != pal[hit][i]) { W(0x036D + i, pal[hit][i]); ch = 1; }
    if (ch) W(0x46, 1);
}

/* $19 head: phase 0 breathing fire (aux = fireballs left, timer = spacing),
 * 1 pause (anim ids 1-8; timer = counter), $80+ dying (aux = round, timer = cooldown). */
static void ai_friender_head(Obj *o)
{
    int parent = friender_parent(o);
    if (o->phase >= 0x80) {
        o->cls = 0; W(O_INBOX + o->slot, 0);
        en_hold(o, 0);
        if (o->timer > 0) { o->timer--; return; }
        const uint8_t *xo = en_mm2() + FRIENDER_XOFF, *yo = en_mm2() + FRIENDER_YOFF;
        for (int i = 0; i < 5; ++i) {
            int k = ((o->aux & 3) * 5 + i) % 20;
            int j = en_spawn(o->stage, 0x1B, px(o->x) + (int8_t)xo[k], px(o->y) + (int8_t)yo[k], 0);
            if (j >= 0) W(O_PHASE + j, 0xEE);                 /* explode at once */
        }
        o->timer = 7;
        if (++o->aux >= 8) {
            if (parent >= 0) { W(O_PHASE + parent, FD_ERASE); W(O_TIMER + parent, 0); }
            o->fate = 1;                                      /* explosion + MM2's item drop roll */
        }
        return;
    }
    int r = en_take_hits(o);
    o->flash = 0;                                             /* MM2 flashes BG palette 3 instead */
    if (r != 2) friender_palette(r == 1);
    else {
        o->fate = 0; o->hp = 0;
        o->phase = 0x80; o->aux = o->timer > 2 ? 2 : o->timer; o->timer = 0;
        return;
    }
    if (o->phase == 0) {
        en_hold(o, 1);
        if (o->timer > 0) o->timer--;
        else {
            int j = en_spawn(o->stage, 0x1B, px(o->x), px(o->y) + 12, 0);
            if (j >= 0) en_set_speed(j, -0x380, 0x400);
            o->timer = 2;
            if (--o->aux <= 0) { o->phase = 1; o->timer = 0; }
        }
    } else {
        en_cycle(o, 1, 8, o->timer);
        if (++o->timer >= 8 * 7) {
            int rr = R(0xDF) & 3;
            o->phase = 0; o->aux = rr == 0 ? 3 : rr == 2 ? 9 : 6; o->timer = 2;
        }
    }
}

/* $1A tail: ids 1-6 (5 frames each) every 111 frames, else id 0. */
static void ai_friender_tail(Obj *o)
{
    int parent = friender_parent(o);
    W(O_INBOX + o->slot, 0);
    o->cls = 0;
    if (parent < 0 || R(O_PHASE + parent) == FD_ERASE) { o->fate = 2; return; }
    if (o->aux == 0) o->aux = 0x6E;
    int t = 0x6E - o->aux;
    if (t < 30) en_cycle(o, 1, 6, t); else en_hold(o, 0);
    o->aux--;
}

/* $1B fireball: 3.5 px/f forward, dives at 4 px/f and curves up (+0.25/f). */
static void ai_fireball(Obj *o)
{
    if (o->phase == 0xEE) { o->fate = 5; return; }            /* Friender death explosion (MM2 $06) */
    W(O_INBOX + o->slot, 0);
    o->vy -= 0x40;
    en_move_free(o);
    en_loop_all(o);
}

/* $2E: invisible solid 16x32 block (part of the dog's body); gone once the
 * Friender's controller is gone (killed). */
static void ai_friender_block(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    o->hidden = 1;
    if (o->phase == 0) {
        o->x = (int32_t)((px(o->x) & ~15) + 8) << 8;
        o->y = (int32_t)((px(o->y) & ~31) + 16) << 8;
        o->phase = 1;
    }
    if (!en_count(o->stage, 0x1C)) { o->fate = 2; return; }
    o->cls = 0x50;
    en_hold(o, 0);
}

/* ---- $1D Monking ---------------------------------------------------------
 * phase 0 hidden below the branch, 1 rising, 2 hanging (aux = anim counter,
 * timer = hang time), 3 crouching on the branch / ground (timer), 4 leaping. */
static void ai_monking(Obj *o)
{
    en_face_player(o);
    int x, y; en_player_pos(&x, &y);
    int dx = abs(x - px(o->x));
    if (o->phase == 0) {
        W(O_INBOX + o->slot, 0);
        o->hidden = 1; o->cls = 0;
        if (dx >= 0x50) return;
        o->phase = 1; o->vy = -0x400; o->aux = 0;
    }
    o->cls = base_cls(o);
    if (en_take_hits(o) == 2) return;
    switch (o->phase) {
    case 1:
        en_hold(o, 0);
        o->y += o->vy;
        if (en_solid(en_tile(o->stage, px(o->x) - 7, px(o->y) - 1)) || en_solid(en_tile(o->stage, px(o->x) + 7, px(o->y) - 1))) {
            o->y = (int32_t)(((px(o->y) - 1) & ~15) + 16 + 1) << 8;
            o->vy = 0; o->phase = 2; o->aux = 0; o->timer = 0;
        }
        break;
    case 2: {
        int a = o->aux < 11 ? 1 : 3 + ((o->aux - 11) / 11) % 4;  /* grab, then swing 3-6 */
        if (o->aux == 11) o->y += 5 << 8;                      /* id 2: drop into the hang pose */
        en_hold(o, a);
        o->aux++;
        o->timer++;
        if (dx < 0x20 || o->timer >= 0x7D) {                  /* let go: climb onto the branch */
            o->y -= 32 << 8;
            o->phase = 3; o->timer = 2; o->vx = 0;
        }
        break;
    }
    case 3:
        en_hold(o, 8);
        en_gravity(o);
        move_vert(o, 8, 16);
        if (--o->timer <= 0) {
            o->vy = -0x376; o->phase = 4;
        }
        break;
    case 4: {
        en_hold(o, 9);
        o->vx = o->right ? 0x17B : -0x17B;
        int up = o->vy < 0;
        en_gravity(o);
        int landed = move_vert(o, 8, 16);
        if (landed || (up && o->vy == 0)) { o->phase = 3; o->timer = 0x32; o->vx = 0; }
        break;
    }
    }
}

/* ---- Kukku: $1E spawner, $1F chicken, $20 despawner ----------------------- */
/* $1E: phase 0 first frame, 1 master (only one runs), timer = spawn period */
static void ai_kukku_spawner(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    if (o->phase == 0) {
        if (same_type_slot(o, 1) >= 0) { o->fate = 2; return; }
        o->phase = 1;
    }
    if (en_count(o->stage, 0x20)) { o->fate = 2; return; }    /* the despawner ends the zone */
    int x, y; en_player_pos(&x, &y);
    o->x = (int32_t)x << 8;
    if (o->timer == 0) {
        if (en_count(o->stage, 0x1F) < 1) {
            int sy = y - 0x2C; if (sy < 0) sy = 8;
            en_spawn(o->stage, 0x1F, x + 0x78, sy, 0);
        }
        o->timer = 0x1F;
    }
    o->timer--;
}

/* $1F: runs left at 1.66 px/f; hops every 19 grounded frames (timer). */
static void ai_kukku(Obj *o)
{
    if (en_take_hits(o) == 2) return;
    o->vx = -0x1A9;
    en_gravity(o);
    if (move_vert(o, 8, 20)) {
        if (o->timer == 0x13) { o->vy = -0x478; o->timer = 0; }
        o->timer++;
        en_cycle(o, 0, 3, o->aux++);
    } else en_hold(o, 2);
}

/* $20: lives two frames so every $1E sees it, then goes. */
static void ai_kukku_despawner(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    if (++o->timer >= 2) o->fate = 2;
}

AiFn mm6_ai_wood(uint8_t mm2)
{
    switch (mm2) {
    case 0x16: return ai_batton;
    case 0x17: return ai_robbit;
    case 0x18: return ai_carrot;
    case 0x19: return ai_friender_head;
    case 0x1A: return ai_friender_tail;
    case 0x1B: return ai_fireball;
    case 0x1C: return ai_friender;
    case 0x1D: return ai_monking;
    case 0x1E: return ai_kukku_spawner;
    case 0x1F: return ai_kukku;
    case 0x20: return ai_kukku_despawner;
    case 0x2E: return ai_friender_block;
    default: return NULL;
    }
}
