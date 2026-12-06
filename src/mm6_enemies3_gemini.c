/* MM3 enemies of Gemini Man's stage (mm6_enemies_ai.h), and the types it owns
 * that other stages share: Mechakkero ($26, Top, Shadow) and the surprise box
 * ($56, Snake).
 *
 * MM3 numbers come from bank1C_1D_entity_ai.asm (speeds whole.sub, timers in
 * frames). MM3 hitbox bytes are mapped by hb3(): bit7 contact, bit6 shootable,
 * bit5 deflects, low 5 bits the shape (MM3's weapon range table, read from the
 * ROM). Children are spawned as their parent's type with phase >= $80. */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

#define MM3_FIX(a) (0x3C000u + ((unsigned)(a) - 0xC000u))   /* fixed bank $C000 -> en_mm3() offset */

/* ---- shared helpers (as in mm6_enemies3_magnet.c) -------------------------- */
static uint8_t hb_shape(int shape)
{
    const uint8_t *r = en_mm3();
    int w = r ? r[MM3_FIX(0xFC23) + (shape & 0x1F)] : 8, h = r ? r[MM3_FIX(0xFC03) + (shape & 0x1F)] : 8;
    return (uint8_t)en_hitbox(2 * w, 2 * h);
}
static int hb3(Obj *o, int b, int dmg)
{
    int c = b & 0x80, s = b & 0x40, d = b & 0x20;
    o->hitbox = hb_shape(b);
    if (d) o->cls = (uint8_t)(0x60 | (c ? dmg : 0));
    else if (s) o->cls = (uint8_t)(c ? 0x10 | dmg : 0xA0);
    else o->cls = (uint8_t)(c ? 0xD0 | dmg : 0);
    return s && !d;
}
static int dir_of(const Obj *o) { return o->right ? 1 : -1; }
static int dist_x(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int solid_at(const Obj *o, int dx, int dy) { return en_solid(en_tile_here(o, dx, dy)); }
static int move_x3(Obj *o, int speed, int wx, const int8_t *ys, int n)
{
    int d = dir_of(o);
    int32_t ox = o->x;
    o->x += d * speed;
    for (int i = 0; i < n; ++i)
        if (solid_at(o, d * wx, ys[i])) { o->x = ox; return 1; }
    return 0;
}
static int fall3(Obj *o, int fy, const int8_t *xs, int n)
{
    o->y += o->vy;
    int y = px(o->y);
    for (int i = 0; i < n; ++i) {
        if (o->vy >= 0 && solid_at(o, xs[i], fy)) {
            o->y = (int32_t)(((y + fy) & ~15) - fy) << 8;
            o->vy = 0x55;
            return 1;
        }
        if (o->vy < 0 && solid_at(o, xs[i], -fy)) {
            o->y = (int32_t)((((y - fy) & ~15) + 16) + fy) << 8;
            o->vy = 0x55;
            return 0;
        }
    }
    en_gravity3(o);
    return 0;
}
/* MM3's [60, 30, 120, 60] random timer (penpen_maker_random_timer) */
static int rand_timer(const Obj *o)
{
    static const uint8_t t[4] = {60, 30, 120, 60};
    return t[(R(0xF3) + o->slot + px(o->x)) & 3];
}
static int frame_t(void) { return R(0xF3); }

static const int8_t k_y0[3] = {-7, 0, 7};
static const int8_t k_x3[2] = {-3, 3};
static const int8_t k_x7[2] = {-7, 7};

/* MM3 part spawner (routines $39 / $56): while anim $71 plays, at the third
 * tick of each of its first four frames a pair of harmful $71 fragments
 * appears around it (8 in all; offsets as MM3's table). t = frames into $71. */
enum { PART = 0xFE };
static void part_spawner(Obj *o, int t, int contact)
{
    static const int8_t dx[8] = {12, -12, -16, 16, -12, 12, 0, 0};
    static const int8_t dy[8] = {-12, 12, 0, 0, -12, 12, -16, 16};
    if (t % 3 != 2 || t >= 12) return;
    for (int i = (t / 3) * 2; i < (t / 3) * 2 + 2; ++i) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x) + dx[i], px(o->y) + dy[i], 0);
        if (s < 0) return;
        W(O_PHASE + s, PART); W(O_AUX + s, contact);
    }
}
/* a fragment: $71 once, contact only (shots pass) */
static void part(Obj *o)
{
    o->hitbox = hb_shape(0); o->cls = (uint8_t)(0xD0 | (o->aux & 15));
    en_anim(o, 0x71, o->timer, 0);
    if (++o->timer >= en_anim_len(o, 0x71)) o->fate = 2;
}

/* ---- $18 Nitron --------------------------------------------------------- */
/* phase 1 approach (0.CC, facing at spawn) until |dx| < 64; 2 the arc: six
 * 13-frame steps (the sixth lasts one frame) dropping bombs; 3 climb at 3.00
 * forever. timer: step delay; aux: step; vx: bomb cooldown; vy: bombs.
 * Bomb (NB_FALL): falls from rest (gravity h$12), on landing $71 then the
 * $80 flame, harmful (hitbox $93, contact 2) until it ends. */
enum { NB_FALL = 0x80, NB_BOOM, NB_FLAME };
static void nitron_bomb(Obj *o)
{
    hb3(o, 0x93, 2);
    if (o->phase == NB_FALL) {
        if (!o->aux) { o->aux = 1; o->vy = 0x55; }
        en_anim(o, 0x81, 0, 1);
        if (fall3(o, 4, k_x3, 2)) { o->phase = NB_BOOM; o->timer = 0; o->vy = 0; }
        return;
    }
    if (o->phase == NB_BOOM) {
        en_anim(o, 0x71, o->timer, 0);
        if (++o->timer >= 12) { o->phase = NB_FLAME; o->timer = 0; }
        return;
    }
    en_anim(o, 0x80, o->timer, 0);
    if (++o->timer >= en_anim_len(o, 0x80)) o->fate = 2;
}
static void nitron(Obj *o)
{
    static const int16_t sx[6] = {0xC3, 0x16A, 0x1D9, 0x200, 0x1D9, 0x16A};
    static const int16_t sy[6] = {0x1D9, 0x16A, 0xC3, 0, -0xC3, -0x16A};
    if (o->phase >= 0x80) { nitron_bomb(o); return; }
    if (!o->phase) { o->phase = 1; en_face_player(o); o->timer = o->aux = 0; o->vx = o->vy = 0; }
    if (hb3(o, 0xC2, o->kd->contact) && en_take_hits(o) == 2) return;
    en_anim(o, 0x53, frame_t(), 1);
    if (o->phase == 1) {
        o->x += dir_of(o) * 0xCC;
        if (dist_x(o) < 0x40) o->phase = 2;
        return;
    }
    if (o->phase == 3) { o->y -= 0x300; return; }
    int step = o->aux ? o->aux - 1 : 0;
    if (o->timer == 0) {
        step = o->aux > 5 ? 5 : o->aux;
        if (++o->aux == 6) { o->phase = 3; o->vx = 26; }
        o->timer = 13;
    }
    --o->timer;
    o->y += sy[step];
    o->x += dir_of(o) * sx[step];
    if (o->vx) { --o->vx; return; }
    int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) + 16, o->right);
    if (s >= 0) W(O_PHASE + s, NB_FALL);
    o->vy++;
    o->vx = o->vy == 2 ? 16 : 26;
}

/* ---- $1A Gyoraibo -------------------------------------------------------- */
/* Swims 2.00 (walls cfg $14/$15); after a wall it sinks 0.80 forever. Once,
 * within 8 px of the player: $33 (stops), then $32 at 4.00 and a torpedo.
 * phase 1 swim, 2 firing; aux bit0 wall hit, bit1 fired; timer anim counter.
 * Torpedo (GT_RISE): rises 2.00 to the ceiling (cfg h$17), buster deflects
 * (damage 0), then $71 with the part spawner (fragments contact 4). One
 * cosmetic bubble ($68) when it rises above y $B4. */
enum { GT_RISE = 0x80, GT_BOOM, GT_BUBBLE };
static void gyoraibo_child(Obj *o)
{
    if (o->phase == GT_BUBBLE) {
        o->cls = 0;
        en_anim(o, 0x68, o->timer, 0);
        if (++o->timer >= en_anim_len(o, 0x68)) o->fate = 2;
        return;
    }
    if (o->phase == GT_BOOM) {
        o->cls = 0xD0 | 2;
        en_anim(o, 0x71, o->timer, 0);
        part_spawner(o, o->timer, 4);
        if (++o->timer >= en_anim_len(o, 0x71)) o->fate = 2;
        return;
    }
    o->hitbox = hb_shape(0); o->cls = 0x60 | 2;              /* $C0, buster damage 0: shots bounce */
    en_anim(o, 0x34, 0, 1);
    o->y -= 0x200;
    if (solid_at(o, 0, -8)) { o->phase = GT_BOOM; o->timer = 0; return; }
    if (!o->aux && px(o->y) < 0xB4) {
        o->aux = 1;
        int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) - 4, o->right);
        if (s >= 0) W(O_PHASE + s, GT_BUBBLE);
    }
}
static void gyoraibo(Obj *o)
{
    static const int8_t ys[3] = {-8, 0, 8};
    if (o->phase == PART) { part(o); return; }
    if (o->phase >= 0x80) { gyoraibo_child(o); return; }
    if (!o->phase) { o->phase = 1; en_face_player(o); o->vx = 0x200; o->aux = 0; }
    if (hb3(o, 0xCA, o->kd->contact) && en_take_hits(o) == 2) return;
    if (o->phase == 2) {
        en_anim(o, 0x33, o->timer, 0);
        if (++o->timer < en_anim_len(o, 0x33)) return;
        o->phase = 1; o->vx = 0x400;
        int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) - 16, o->right);
        if (s >= 0) W(O_PHASE + s, GT_RISE);
    }
    en_anim(o, 0x32, frame_t(), 1);
    if (move_x3(o, o->vx, 16, ys, 3)) o->aux |= 1;
    if (o->aux & 1) { o->y += 0x80; return; }
    if (!(o->aux & 2) && dist_x(o) < 8) { o->aux |= 2; o->phase = 2; o->timer = 0; en_anim(o, 0x33, 0, 0); }
}

/* ---- $1C Penpen Maker ----------------------------------------------------- */
/* Body: hitbox $98 (contact 8, shots pass). MM3 tests weapons 16 px higher
 * with shape 0: a hidden shootable child (PM_SPOT, aux = parent slot) passes
 * its hits to the body. A Penpen every [60,30,120,60] frames: x-8, y+28, 2.80
 * in the body's facing, $93, hitbox $C0, explodes at walls. On spawn it sets
 * BG palette 3 colours 1-3 = 20 10 17. Death: four explosions 10 frames apart
 * with palette swaps, then gone (no drop).
 * Body: phase 1 live, 2 dying; timer spawn timer / death counter; aux weak
 * spot slot + 1. */
enum { PMK_LIVE = 1, PMK_DIE = 2, PMK_SPOT = 0x80, PMK_PEN, PMK_EXPL };
static void set_bg3(int c1, int c2, int c3)
{
    W(0x036D, c1); W(0x036E, c2); W(0x036F, c3); W(0x46, 1);
}
static void penpen_maker_child(Obj *o)
{
    if (o->phase == PMK_EXPL) { o->fate = 5; return; }   /* $71 */
    if (o->phase == PMK_PEN) {
        static const int8_t ys[2] = {-7, 7};
        if (hb3(o, 0xC0, 4) && en_take_hits(o) == 2) return;
        en_anim(o, 0x93, frame_t(), 1);
        if (move_x3(o, 0x280, 8, ys, 2)) o->fate = 5;   /* explodes ($71) */
        return;
    }
    /* weak spot */
    int p = o->aux;
    if (p < FIRST_SLOT || p > LAST_SLOT || R(O_TYPE + p) != R(O_TYPE + o->slot) || R(O_PHASE + p) != PMK_LIVE) { o->fate = 2; return; }
    o->hidden = 1; o->cls = 0xA0; o->hitbox = hb_shape(0);
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (v && v != 0x20 && v != 0x30 && v != 0x40) W(O_INBOX + p, v);
}
static void penpen_maker(Obj *o)
{
    if (o->phase >= 0x80) { penpen_maker_child(o); return; }
    en_anim(o, 0x95, frame_t(), 1);
    if (o->phase == PMK_DIE) {
        static const int8_t ex[4] = {-16, 32, -24, 16}, ey[4] = {-16, 16, 16, -48};
        static const uint8_t pal[4][3] = {{0x20, 0x10, 0x17}, {0x10, 0x00, 0x17}, {0x00, 0x0F, 0x07}, {0x0F, 0x0F, 0x0F}};
        o->cls = 0;
        if (o->timer % 10 == 0) {
            int i = o->timer / 10;
            int s = en_spawn(o->stage, o->kd->type, px(o->x) + ex[i], px(o->y) + ey[i], 0);
            if (s >= 0) W(O_PHASE + s, PMK_EXPL);
            set_bg3(pal[i][0], pal[i][1], pal[i][2]);
            if (i == 3) { o->fate = 2; return; }
        }
        ++o->timer;
        return;
    }
    if (!o->phase) {
        o->phase = PMK_LIVE; en_face_player(o); o->aux = 0;
        set_bg3(0x20, 0x10, 0x17);
        o->timer = rand_timer(o);
    }
    hb3(o, 0x98, o->kd->contact);
    /* the weak spot */
    int c = o->aux - 1;
    if (c < FIRST_SLOT || R(O_TYPE + c) != R(O_TYPE + o->slot) || R(O_PHASE + c) != PMK_SPOT || R(O_AUX + c) != o->slot) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y) - 16, o->right);
        o->aux = 0;
        if (s >= 0) { W(O_PHASE + s, PMK_SPOT); W(O_AUX + s, o->slot); o->aux = s + 1; }
    }
    if (en_take_hits(o) == 2) { o->fate = 0; o->phase = PMK_DIE; o->timer = 0; o->cls = 0; return; }
    if (--o->timer <= 0) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x) - 8, px(o->y) + 28, o->right);
        if (s >= 0) W(O_PHASE + s, PMK_PEN);
        o->timer = rand_timer(o);
    }
}

/* ---- $26 Mechakkero -------------------------------------------------------- */
/* phase 0 air: 2.00 (walls cfg $18/$19), gravity h$18, $2A, hitbox $C3; on
 * landing a random jump speed 04.52 / 05.A8 (stored in vy), $2B, hitbox $CB,
 * phase 1: at $2B's third frame $29; then if timer is 0: timer 60, face the
 * player and jump, else timer--. aux: frames into $2B; phase bit7 unused. */
static void mechakkero(Obj *o)
{
    static const int8_t xs[2] = {-11, 11};
    if (!(o->phase & 0x40)) { o->phase = 0x40; o->timer = 0; o->aux = 0; o->vy = 0; }
    if ((o->phase & 1) == 0) {
        if (hb3(o, 0xC3, o->kd->contact) && en_take_hits(o) == 2) return;
        move_x3(o, 0x200, 12, k_y0, 3);
        int vy = o->vy;
        if (fall3(o, 8, xs, 2) && vy >= 0) {
            o->vy = (R(0xF3) + o->slot) & 1 ? -0x5A8 : -0x452;
            o->phase |= 1; o->aux = 0;
            hb3(o, 0xCB, o->kd->contact);
            en_anim(o, 0x2B, 0, 0);
            return;
        }
        en_anim(o, 0x2A, 0, 1);
        return;
    }
    int jump = o->vy;
    if (hb3(o, 0xCB, o->kd->contact) && en_take_hits(o) == 2) return;
    if (o->aux < 14) { en_anim(o, 0x2B, o->aux++, 0); return; }
    en_anim_hold(o, 0x29, 0);
    if (o->timer == 0) {
        o->timer = 60; en_face_player(o);
        o->phase &= ~1; o->vy = jump;
    } else --o->timer;
}

/* ---- $3B Bomber Pepe ------------------------------------------------------- */
/* Jumps 03.44 at 1.00 (walls cfg $0A/$0B, gravity h$20): $3C in the air; on
 * landing $3D then $3B, rests 30 (later 60) frames, faces the player, jumps
 * again. A bomb every [60,30,120,60] frames at x+-8 ($3E, hitbox $C0, hp 1,
 * contact 3): bounces (yvel, xvel) = (04.9E, 1.00) (03.44, 1.00) (02.4F, 0.80)
 * then explodes ($71, part spawner, fragments contact 6).
 * phase bit0 init, bit1 resting; timer rest; aux bomb timer; vx anim counter. */
enum { PB_BOMB = 0x80, PB_BOOM };
static void pepe_bomb(Obj *o)
{
    static const int16_t by[3] = {-0x49E, -0x344, -0x24F}, bx[3] = {0x100, 0x100, 0x80};
    if (o->phase == PB_BOOM) {
        o->cls = 0xD0 | 3;
        en_anim(o, 0x71, o->timer, 0);
        part_spawner(o, o->timer, 6);
        if (++o->timer >= en_anim_len(o, 0x71)) o->fate = 2;
        return;
    }
    if (hb3(o, 0xC0, 3) && en_take_hits(o) == 2) return;
    en_anim(o, 0x3E, 0, 1);
    if (o->aux >= 3) { o->phase = PB_BOOM; o->timer = 0; o->vx = o->vy = 0; return; }
    o->x += dir_of(o) * o->vx;
    if (fall3(o, 8, k_x7, 2)) {
        o->vy = by[o->aux]; o->vx = bx[o->aux];
        o->aux++;
    }
}
static void bomber_pepe(Obj *o)
{
    static const int8_t ys[2] = {-11, 0};
    if (o->phase == PART) { part(o); return; }
    if (o->phase >= 0x80) { pepe_bomb(o); return; }
    if (!(o->phase & 1)) {
        o->phase = 1; o->vy = -0x344; o->timer = 30; en_face_player(o);
        o->aux = rand_timer(o); o->vx = 0;
    }
    if (hb3(o, 0xC1, o->kd->contact) && en_take_hits(o) == 2) return;
    if (--o->aux <= 0) {
        int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 8 : -8), px(o->y), o->right);
        if (s >= 0) W(O_PHASE + s, PB_BOMB);
        o->aux = rand_timer(o);
    }
    if (!(o->phase & 2)) {
        move_x3(o, 0x100, 12, ys, 2);
        int vy = o->vy;
        if (fall3(o, 16, k_x7, 2) && vy >= 0) {
            o->vy = -0x344; o->phase |= 2; o->vx = 0;
            en_anim(o, 0x3D, 0, 0);
            return;
        }
        en_anim(o, 0x3C, 0, 1);
        return;
    }
    int jump = o->vy;
    if (o->vx < en_anim_len(o, 0x3D)) { en_anim(o, 0x3D, o->vx++, 0); return; }
    en_anim(o, 0x3B, 0, 1);
    if (--o->timer <= 0) {
        en_face_player(o);
        o->phase &= ~2; o->timer = 60; o->vy = jump;
    }
}

/* ---- $56 Surprise box ------------------------------------------------------- */
/* A shot breaks it ($71 where the stage has it) and it becomes a random MM6
 * item: < 5 E-tank, < 15 1-up, < 25 small weapon, < 35 small life, < 65 large
 * life, else large weapon (MM3's thresholds; MM6's own item objects). The
 * break is remembered in MM6's killed bits ($0650) like a collected item.
 * phase 0 whole, 1 breaking; timer anim counter. */
static void become_item(Obj *o)
{
    static const uint8_t thr[6] = {5, 15, 25, 35, 65, 100};
    static const uint8_t item[6] = {0x1D, 0x37, 0x49, 0x38, 0x39, 0x4A};
    size_t n = 0;
    uint8_t *prg = cyc_mod_prg_data_rw(&n);
    if (!prg || n < 0x7E000) { o->fate = 2; return; }
    int r = (R(0xF3) * 7 + o->slot * 13 + R(0x56)) % 100, i = 0;
    while (r >= thr[i]) ++i;
    int t = item[i], s = o->slot;
    W(O_TYPE + s, t);
    W(O_CONT_LO + s, prg[0x742C9 + t]); W(O_CONT_HI + s, prg[0x743C9 + t]);
    W(O_BANK + s, prg[0x744C9 + t]); W(O_SPRBANK + s, prg[0x745C9 + (t >> 4)]);
    W(O_INDEX + s, 0xFF); W(O_INBOX + s, 0);
    o->cls = 0; o->hitbox = 0; o->phase = o->timer = o->aux = 0; o->vx = o->vy = 0;
    o->hidden = 1; o->right = 0; o->fs = -1; o->hp = 0;
}
static void surprise_box(Obj *o)
{
    size_t n = 0;
    if (o->phase == 1) {
        o->cls = 0;
        en_anim(o, 0x71, o->timer, 0);
        if (++o->timer >= 12) become_item(o);
        return;
    }
    o->cls = 0x90; o->hitbox = (uint8_t)en_hitbox(16, 16);
    en_anim(o, 0xFF, frame_t(), 1);
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return;
    int idx = R(O_INDEX + o->slot);
    uint8_t *prg = cyc_mod_prg_data_rw(&n);
    if (idx != 0xFF && prg && n > 0x7DFB9) W(0x0650 + (idx >> 3), R(0x0650 + (idx >> 3)) | prg[0x7DFB1 + (idx & 7)]);
    SOUND(0x3B);
    if (!en_anim_frames(o, 0x71)) { become_item(o); return; }
    o->phase = 1; o->timer = 0; o->cls = 0;
    en_anim(o, 0x71, 0, 0);
}

/* ---- $A1 Gemini block bug -------------------------------------------------- */
/* Spawned by the framework when a shot breaks a block (phase 0): $71, then
 * $92 homing at 00.40 per axis (no terrain), hitbox $C0, hp 1, contact 1. */
static void block_bug(Obj *o)
{
    if (o->phase == 0) {
        o->cls = 0;
        en_anim(o, 0x71, o->timer, 0);
        if (++o->timer >= 12) { o->phase = 1; o->timer = 0; }
        return;
    }
    if (hb3(o, 0xC0, 1) && en_take_hits(o) == 2) return;
    int x, y; en_player_pos(&x, &y);
    int bx = px(o->x), by = px(o->y);
    if (x > bx) { o->x += 0x40; o->right = 1; } else if (x < bx) { o->x -= 0x40; o->right = 0; }
    if (y > by) o->y += 0x40; else if (y < by) o->y -= 0x40;
    en_anim(o, 0x92, frame_t(), 1);
}

AiFn mm6_ai3_gemini(uint8_t mm3)
{
    switch (mm3) {
    case 0x18: return nitron;
    case 0x1A: return gyoraibo;
    case 0x1C: return penpen_maker;
    case 0x26: return mechakkero;
    case 0x3B: return bomber_pepe;
    case 0x56: return surprise_box;
    case 0xA1: return block_bug;
    default: return NULL;
    }
}
void mm6_tick3_gemini(void) {}
