/* MM3 enemies of Spark Man's stage (mm6_enemies_ai.h).
 *
 * Elec'n ($24), the rising elevator ($2D), the junk block dropper ($63) and
 * the Electric Gabyoall pairs ($64 short, $65 tall). Numbers are MM3's
 * (main_elecn, main_spark_falling_platform, main_junk_block,
 * main_electric_gabyoall in bank $1C/$1D). */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

/* MM3's player-contact test of a shape: |dx| < w and |dy| < h (MM3 positions = ours) */
static int touching(const Obj *o, int dy, int w, int h)
{
    int x, y;
    en_player_pos(&x, &y);
    return abs(x - px(o->x)) < w && abs(y - (px(o->y) + dy)) < h;
}
static int dist_x(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int dist_y(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(y - px(o->y)); }

/* ---- $24 Elec'n ---------------------------------------------------------- */
/* phase: WAIT invisible until the player is within 97 px; FALL with entity
 * gravity until y >= $78; FLY at 1 px/f in its facing with a 68-frame wobble
 * (y += -0.5/+0.5/+0.5/-0.5 per frame, 17 frames each); once the player is
 * behind it, it discharges 8 sparks (anim $56, frozen 16 frames) once.
 * FLY: timer = 17-frame step, aux bits 0-1 = wobble step, bit 2 = fired,
 * vx = anim counter, vy = frames of discharge left. */
enum { EL_WAIT, EL_FALL, EL_FLY, EL_SPARK = 0x80 };
static void elecn_spark(Obj *o)
{
    o->cls = 0xD0 | 2; o->hitbox = 0x2A;                 /* hitbox $80: contact only, shots pass */
    W(O_INBOX + o->slot, 0);
    en_anim(o, 0x57, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_move_free(o);
}
static void elecn(Obj *o)
{
    if (o->phase == EL_SPARK) { elecn_spark(o); return; }
    int x, y;
    en_player_pos(&x, &y);
    switch (o->phase) {
    case EL_WAIT:
        o->hidden = 1; o->cls = 0;
        W(O_INBOX + o->slot, 0);
        en_anim_hold(o, 0x55, 0);
        if (dist_x(o) < 0x61) { o->phase = EL_FALL; o->vy = 0x55; en_face_player(o); }
        return;
    case EL_FALL:
        en_anim(o, 0x55, o->vx++ & 0xFF, 1);
        o->y += o->vy;                                    /* apply_y_speed: move, then gravity */
        en_gravity3(o);
        if (px(o->y) >= 0x78) { o->phase = EL_FLY; o->timer = 0x11; o->aux = 3; o->vy = 0; }
        break;
    case EL_FLY: {
        if (o->vy > 0) {                                  /* discharging: anim $56 frozen in place */
            o->vy--;
            en_anim_hold(o, 0x56, 0);
            break;
        }
        o->vx = (o->vx + 1) & 0xFF;
        en_anim(o, 0x55, o->vx, 1);
        if (--o->timer <= 0) { o->timer = 0x11; o->aux = (o->aux & ~3) | ((o->aux + 1) & 3); }
        o->y += ((o->aux & 3) == 0 || (o->aux & 3) == 3) ? -0x80 : 0x80;
        int behind = o->right ? x < px(o->x) : x >= px(o->x);
        if (!(o->aux & 4) && behind) {
            static const int16_t k_v[8][2] = {{0, -0x200}, {0x16A, -0x16A}, {0x200, 0}, {0x16A, 0x16A},
                                              {0, 0x200}, {0x16A, 0x16A}, {0x200, 0}, {0x16A, -0x16A}};
            for (int i = 7; i >= 0; --i) {                /* 0-3 go left, 4-7 right */
                int s = en_spawn(o->stage, 0x24, px(o->x), px(o->y) - 12, i >= 4);
                if (s < 0) break;
                en_set_speed(s, i >= 4 ? k_v[i][0] : -k_v[i][0], k_v[i][1]);
                W(O_PHASE + s, EL_SPARK);
            }
            o->aux |= 4; o->vy = 16;
            en_anim_hold(o, 0x56, 0);
            break;
        }
        o->x += o->right ? 0x100 : -0x100;
        break;
    }
    }
    en_take_hits(o);
}

/* ---- $2D elevator --------------------------------------------------------- */
/* One-way 16x16 platform (MM3 flags bit0: CLS_ONEWAY). IDLE: home y saved in
 * aux; when the player stands on it (|dy| < 21, |dx| < 10) it RISES from
 * 1 px/f, +1/16 per frame up to 3; at y < $3A it RETURNS down at 1 px/f to
 * its home y, then WAITS for the player again (|dy| < 22, |dx| < 9). The
 * player standing on it is carried. */
enum { EV_IDLE, EV_RISE, EV_RETURN, EV_WAIT };
static void elevator(Obj *o)
{
    o->cls = CLS_ONEWAY; o->hitbox = 0x05;                /* one-way, 8x8 half-size: the 16x16 sprite */
    en_anim_hold(o, 0x19, 0);
    int32_t y0 = o->y;
    switch (o->phase) {
    case EV_IDLE:
        o->vy = 0x100; o->aux = px(o->y);
        if (dist_y(o) >= 0x15 || dist_x(o) >= 0x0A) break;
        o->phase = EV_RISE;
        /* fall through */
    case EV_RISE:
        o->y -= o->vy;
        o->vy += 0x10;
        if (o->vy >= 0x300) o->vy = 0x300;
        if (px(o->y) < 0x3A) { o->phase = EV_RETURN; o->vy = 0x100; }
        break;
    case EV_RETURN:
        o->y += 0x100;
        if (px(o->y) < o->aux) break;
        o->phase = EV_WAIT;
        /* fall through */
    case EV_WAIT:
        if (dist_y(o) < 0x16 && dist_x(o) < 0x09) o->phase = EV_RISE;
        break;
    }
    /* carry the rider (inbox $20 from the previous frame's player pass) */
    if (R(O_INBOX + o->slot) == 0x20 && px(en_get_y(0)) < px(y0) && o->y != y0) {
        int32_t py = en_get_y(0) + (o->y - y0);
        W(O_YPAGE, (uint8_t)(py >> 16)); W(O_Y, (uint8_t)(py >> 8)); W(O_YSUB, (uint8_t)py);
    }
    W(O_INBOX + o->slot, 0);
}

/* ---- $63 junk block dropper ---------------------------------------------- */
/* The placed object is an invisible source (intangible here). Once the player
 * is within 60 px it drops a block every 91 frames while no block of its
 * column sits at y $70. Blocks (phase JB_BLOCK) fall with gravity; one that
 * reaches y $70 over a block at $90 stops there. Blocks are solid, behind the
 * BG, 8 HP, and hurt (8) when they land on the player. */
enum { JB_WAIT, JB_ACTIVE, JB_BLOCK = 0x80 };
static int junk_at(const Obj *o, int y)
{
    uint8_t type = R(O_TYPE + o->slot);
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == type && R(O_PHASE + s) == JB_BLOCK &&
            R(O_X + s) == (uint8_t)px(o->x) && R(O_Y + s) == y)
            return 1;
    return 0;
}
static void junk_block(Obj *o)
{
    o->hitbox = 0x0C;                                     /* 16x16 half-size: the 32x32 block */
    W(O_FLAGS + o->slot, R(O_FLAGS + o->slot) | 0x20);    /* behind the BG */
    en_anim_hold(o, 0x94, 0);
    en_gravity3(o);
    o->vx = 0;
    if (!en_move_terrain(o, 15, 16) && px(o->y) >= 0x70 && junk_at(o, 0x90))
        o->y = 0x70 << 8;
    if (en_take_hits(o) == 2) return;
    /* MM3's contact range is |dx| < 24, |dy| < 28: only a block landing on the player
     * overlaps him; then hurt + solid for this frame, else solid and shootable */
    o->cls = touching(o, 0, 24, 28) ? 0x80 | 8 : 0x90 | 8;
}
static void junk_dropper(Obj *o)
{
    if (o->phase == JB_BLOCK) { junk_block(o); return; }
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (o->phase == JB_WAIT) {
        if (dist_x(o) >= 0x3C) return;
        o->phase = JB_ACTIVE;
    }
    if (o->timer) { o->timer--; return; }
    if (junk_at(o, 0x70)) return;
    int s = en_spawn(o->stage, 0x63, px(o->x), px(o->y), 0);
    if (s < 0) return;
    W(O_PHASE + s, JB_BLOCK);
    en_set_speed(s, 0, 0x55);                             /* y speed FF.AB (+ up): 0.33 down */
    o->timer = 0x5B - 1;
}

/* ---- $64 / $65 Electric Gabyoall ----------------------------------------- */
/* Two electrode nodes drawn by one sprite, at y -/+40 (short) or -/+56 (tall),
 * sliding at 0.5 px/f: walls are probed at the top node, the floor at the
 * bottom node, and it turns at walls and ledges. Never flipped. Electric
 * cycle: idle anim 60 frames, warn anim once, zap anim once. The nodes always
 * hurt (4); while zapping the gap between them hurts too. Shots pass through.
 * The node hitboxes are two invisible children (phase GB_NODE + 0/1, aux =
 * parent slot); the parent carries the beam hitbox while zapping.
 * Parent: phase 0 init / 1 idle / 2 warn / 3 zap; timer = idle countdown,
 * then frames into the warn / zap anim; aux bit0 = moving right, bits 1-2 =
 * children spawned. */
enum { GB_INIT, GB_IDLE, GB_WARN, GB_ZAP, GB_NODE = 0x80 };
static int gab_off(const Obj *o) { return o->kd->type == 0x65 ? 56 : 40; }
static int gab_anim(const Obj *o, int i) { return (o->kd->type == 0x65 ? 0xDF : 0xC3) + i; }
static void gabyoall_node(Obj *o)
{
    int p = o->aux, bottom = o->phase & 1;
    W(O_INBOX + o->slot, 0);
    if (p < FIRST_SLOT || p > LAST_SLOT || p == o->slot || R(O_TYPE + p) != R(O_TYPE + o->slot) ||
        R(O_PHASE + p) >= GB_NODE || R(O_PHASE + p) == GB_INIT) { o->fate = 2; return; }
    int off = gab_off(o), zap = R(O_PHASE + p) == GB_ZAP;
    o->hidden = 1;
    o->cls = 0xD0 | 4;                                    /* hurts, shots pass through */
    o->hitbox = 0x2A;                                     /* 7x7: MM3's |dx| < 15, |dy| < 19 */
    /* zapping, the tall pair's beam is longer than one MM6 box: the node boxes
     * move 8 px inwards and grow to cover the rest of it */
    if (zap && off == 56) { off = 48; o->hitbox = 0x23; }
    o->x = en_get_x(p);
    o->y = en_get_y(p) + (bottom ? off : -off) * 256;
}
static void gabyoall(Obj *o)
{
    if (o->phase >= GB_NODE) { gabyoall_node(o); return; }
    int off = gab_off(o);
    W(O_INBOX + o->slot, 0);
    o->right = 0;                                         /* hflip cleared every frame */
    if (o->phase == GB_INIT) {
        int x, y; en_player_pos(&x, &y);
        o->aux = x > px(o->x);
        o->phase = GB_IDLE; o->timer = 0x3C; o->vy = 0;
    }
    for (int i = 0; i < 2; ++i) {                         /* the node hitboxes */
        if (o->aux & (2 << i)) continue;
        int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), 0);
        if (s < 0) break;
        W(O_PHASE + s, GB_NODE + i); W(O_AUX + s, o->slot);
        o->aux |= 2 << i;
    }
    /* move at the top node: walls (probe 8, y -/+7) */
    int dir = (o->aux & 1) ? 1 : -1, ty = px(o->y) - off;
    int32_t nx = o->x + dir * 0x80;
    int edge = px(nx) + dir * 8;
    if (en_solid(en_tile(o->stage, edge, ty - 7)) || en_solid(en_tile(o->stage, edge, ty + 7))) {
        o->aux ^= 1;
    } else {
        o->x = nx;
        /* gravity at the bottom node (probe 8); turn at a ledge */
        o->y += off << 8; o->vx = 0;
        en_gravity3(o);
        int landed = en_move_terrain(o, 7, 8);
        o->y -= off << 8;
        if (landed && !en_solid(en_tile(o->stage, px(o->x) + dir * 7, px(o->y) + off + 9))) o->aux ^= 1;
    }
    /* electric cycle */
    switch (o->phase) {
    case GB_IDLE:
        en_anim(o, gab_anim(o, 0), 0x3C - o->timer, 1);
        if (--o->timer <= 0) { o->phase = GB_WARN; o->timer = 0; }
        break;
    case GB_WARN:
        en_anim(o, gab_anim(o, 1), o->timer, 1);
        if (++o->timer >= en_anim_len(o, gab_anim(o, 1))) { o->phase = GB_ZAP; o->timer = 0; }
        break;
    case GB_ZAP:
        en_anim(o, gab_anim(o, 2), o->timer, 1);
        if (++o->timer >= en_anim_len(o, gab_anim(o, 2))) { o->phase = GB_IDLE; o->timer = 0x3C; }
        break;
    }
    /* the beam: MM3 shape $16 / $14 = |dx| < 12, |dy| < 44 / 60 at the centre */
    if (o->phase == GB_ZAP) { o->cls = 0xD0 | 4; o->hitbox = 0x42; }
    else o->cls = 0;
}

AiFn mm6_ai3_spark(uint8_t mm3)
{
    switch (mm3) {
    case 0x24: return elecn;
    case 0x2D: return elevator;
    case 0x63: return junk_dropper;
    case 0x64: case 0x65: return gabyoall;
    default: return NULL;
    }
}
void mm6_tick3_spark(void) {}
