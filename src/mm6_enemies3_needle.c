/* MM3 enemies of Needle Man's stage (mm6_enemies_ai.h).
 *
 * Met ($09) is the reference for the MM3 AI files: phases in RAM, MM3 anims
 * by id, a child (its bullet) spawned as the parent's type and told apart by
 * phase, MM3 speeds converted to ours (+ = right / down).
 *
 * Also here (owner of the shared types): Hammer Joe $03, Yambow $08, Cannon
 * $0A, Bikky $13, Hari Harry $1B, Needle Press $23. Numbers are from
 * bank1C_1D_entity_ai.asm (main_<name>). */
#include "mm6_enemies_ai.h"
#include <stddef.h>
#include <stdlib.h>

/* ---- shared helpers ------------------------------------------------------ */
static int solid_at(const Obj *o, int dx, int dy) { return en_solid(en_tile_here(o, dx, dy)); }
/* MM3 move_*_collide: x by vx; a wall at x +- hx (rows ys) stops it. 1 = wall hit */
static int move_x_walls(Obj *o, int hx, const int8_t *ys, int n)
{
    if (!o->vx) return 0;
    int32_t ox = o->x;
    o->x += o->vx;
    int edge = o->vx > 0 ? hx : -hx;
    for (int i = 0; i < n; ++i)
        if (solid_at(o, edge, ys[i])) { o->x = ox; return 1; }
    return 0;
}
/* MM3 move_vertical_gravity (our + = down): y by vy, floor probe at +foot,
 * ceiling at head (x -w, 0, +w); snaps and rests (FF.AB = +0x55) on contact,
 * else entity gravity. 1 = landed, 2 = ceiling. */
static int move_y_gravity(Obj *o, int foot, int head, int w)
{
    o->y += o->vy;
    int y = px(o->y);
    if (o->vy > 0 && (solid_at(o, -w, foot) || solid_at(o, 0, foot) || solid_at(o, w, foot))) {
        o->y = (int32_t)(((y + foot) & ~15) - foot) << 8;
        o->vy = 0x55;
        return 1;
    }
    if (o->vy < 0 && (solid_at(o, -w, head) || solid_at(o, 0, head) || solid_at(o, w, head))) {
        o->y = (int32_t)((((y + head) & ~15) + 16) - head) << 8;
        o->vy = 0x55;
        return 2;
    }
    o->vy += 0x55; if (o->vy > 0x700) o->vy = 0x700;
    return 0;
}
static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static void no_hits(Obj *o) { W(O_INBOX + o->slot, 0); }   /* deflecting / intangible phase */
/* MM6 writes the inbox from the class the object had last frame (even class 6
 * when a shot starts inside it): take hits only if it was shootable then */
static int was_shootable(const Obj *o) { return (o->cls >> 4) == 1; }
static void hits_if(Obj *o, int vul) { if (vul) en_take_hits(o); else no_hits(o); }
static int rnd(const Obj *o) { return R(0xF3) + o->slot + (int)(o->x >> 8); }

/* ---- $09 Met ------------------------------------------------------------ */
enum { MET_INIT, MET_HIDE, MET_OPEN, MET_WALK, MET_BULLET = 0x80 };
static void met_bullet(Obj *o)
{
    /* linear: speeds set by the parent; despawns off screen (framework) */
    o->cls = 0x10 | 2; o->hitbox = (uint8_t)en_hitbox(10, 8);
    en_anim(o, 0x73, o->timer++ & 0xFF, 1);
    en_move_free(o);
}
static void met(Obj *o)
{
    if (o->phase == MET_BULLET) { met_bullet(o); return; }
    int x, y;
    en_player_pos(&x, &y);
    switch (o->phase) {
    case MET_INIT:                                        /* spawn: hidden for 60 frames */
        o->timer = 60; o->phase = MET_HIDE;
        /* fall through */
    case MET_HIDE:
        o->cls = 0x60 | 4;                                /* helmet: every shot bounces */
        en_anim_hold(o, 0x1C, 0);
        en_face_player(o);
        if (o->timer) --o->timer;
        else if (abs(x - px(o->x)) < 65) { o->phase = MET_OPEN; o->aux = 0; }
        break;
    case MET_OPEN: {
        o->cls = 0x10 | 4;
        int t = o->aux++;
        en_anim(o, 0x1C, t, 0);
        if (t == 10) {                                    /* anim state 2 (3 states x 5 frames) */
            static const int16_t k_v[3][2] = {{0x00FB, -0x00B0}, {0x0133, 0}, {0x00FB, 0x00B0}};
            for (int i = 0; i < 3; ++i) {
                int s = en_spawn(o->stage, 0x09, px(o->x), px(o->y) + 4, o->right);
                if (s < 0) break;
                en_set_speed(s, o->right ? k_v[i][0] : -k_v[i][0], k_v[i][1]);
                W(O_PHASE + s, MET_BULLET);
            }
        }
        if (t >= en_anim_len(o, 0x1C)) { o->phase = MET_WALK; o->timer = 19; o->aux = 0; }
        break;
    }
    case MET_WALK:
        o->vx = o->right ? 0x219 : -0x219;
        en_gravity3(o);
        en_move_terrain(o, 8, 8);
        en_anim(o, 0x1D, o->aux++, 1);
        if (--o->timer <= 0) {
            static const uint8_t k_hide[4] = {30, 60, 150, 60};
            o->vx = 0; o->phase = MET_HIDE; o->timer = k_hide[(R(0xF3) + o->slot) & 3];
        }
        break;
    }
    en_take_hits(o);
}

/* ---- $03 Hammer Joe ------------------------------------------------------ */
/* Guard (anim $26, hitbox $A1: shots bounce) for 30 frames, then anim $27
 * (hitbox $C1, shootable); at state $0A (frame 30) throws a hammer, when $27
 * ends back to guard. Faces the player throughout. */
enum { HJ_INIT, HJ_GUARD, HJ_OPEN, HJ_HAMMER = 0x80 };
static void hammer(Obj *o)
{
    /* routine $2D: straight at 03.33 by facing, no terrain; buster damage 0 */
    o->cls = 0x60 | 2; o->hitbox = (uint8_t)en_hitbox(22, 20);
    en_anim(o, 0x28, o->timer++ & 0xFF, 1);
    en_move_free(o);
    no_hits(o);
}
static void hammer_joe(Obj *o)
{
    if (o->phase == HJ_HAMMER) { hammer(o); return; }
    int vul = was_shootable(o);
    switch (o->phase) {
    case HJ_INIT:
        o->timer = 30; o->aux = 0; o->phase = HJ_GUARD;
        /* fall through */
    case HJ_GUARD:
        o->cls = 0x60 | o->kd->contact;
        en_face_player(o);
        en_anim(o, 0x26, o->aux, 1);
        if (o->timer) --o->timer;
        else if (o->aux == 0) { o->phase = HJ_OPEN; o->aux = 0; en_anim(o, 0x27, 0, 0); o->cls = 0x10 | o->kd->contact; break; }
        o->aux = (o->aux + 1) % en_anim_len(o, 0x26);
        hits_if(o, vul);
        return;
    case HJ_OPEN: {
        o->cls = 0x10 | o->kd->contact;
        en_face_player(o);
        int t = ++o->aux;
        en_anim(o, 0x27, t, 0);
        if (t == 30) {                                    /* anim state $0A, tick 0 */
            int s = en_spawn(o->stage, 0x03, px(o->x) + (o->right ? 19 : -19), px(o->y) - 6, o->right);
            if (s >= 0) {
                en_set_speed(s, o->right ? 0x333 : -0x333, 0);
                W(O_PHASE + s, HJ_HAMMER); W(O_HP + s, 1);
            }
        }
        if (t >= en_anim_len(o, 0x27)) { o->phase = HJ_GUARD; o->timer = 30; o->aux = 0; }
        break;
    }
    }
    en_take_hits(o);
}

/* ---- $08 Yambow ---------------------------------------------------------- */
/* Invisible until |dx| < 81. 1: falls (gravity) until the player is above or
 * < 77 px below; 2: (20-frame flap up) swoops at 4.00 until 41 px past the
 * player; 3: (20-frame hover) falls until within 9 px of his height; 4:
 * (20-frame flap) flies on at 4.00 forever. MM3 y_vel + = up; ours + = down. */
static void yambow_next(Obj *o) { o->timer = 20; o->phase++; o->vy = 0x55; en_face_player(o); }
static void yambow_fall(Obj *o) { o->y += o->vy; o->vy += 0x55; if (o->vy > 0x700) o->vy = 0x700; }
static void yambow(Obj *o)
{
    int x, y;
    en_player_pos(&x, &y);
    int ox = px(o->x), oy = px(o->y), vul = was_shootable(o);
    if (o->phase == 0) {
        o->hidden = 1; o->cls = 0;
        no_hits(o);
        if (abs(x - ox) >= 81) return;
        en_face_player(o); o->phase = 1; o->hidden = 0;
        return;
    }
    o->cls = 0x10 | o->kd->contact;
    en_anim(o, 0x74, R(0xF3), 1);
    if (o->timer) {
        --o->timer;
        if (!(o->phase & 1) && o->vy > -0x200) { o->vy -= 0x10; o->y += o->vy; }
    } else switch (o->phase) {
    case 1:
        if (y < oy || y - oy < 77) yambow_next(o); else yambow_fall(o);
        break;
    case 2:
        if ((o->right ? x < ox : x >= ox) && abs(x - ox) >= 41) yambow_next(o);
        else o->x += o->right ? 0x400 : -0x400;
        break;
    case 3:
        if (y < oy || y - oy < 9) yambow_next(o); else yambow_fall(o);
        break;
    default:
        o->x += o->right ? 0x400 : -0x400;
        break;
    }
    hits_if(o, vul);
}

/* ---- $0A Cannon (Needle turret) ----------------------------------------- */
/* Closed (frozen, hitbox $A9: shots bounce) until |dx| < 81; then anim $6E
 * (26 states x5, hitbox $C9), shells at states 9 and $12; at the end closed
 * again for 60 or 120 frames. Shell: y_vel 04.00 up, x by distance, gravity,
 * explodes on the floor or a wall. */
enum { CN_CLOSED, CN_OPEN, CN_SHELL = 0x80, CN_BOOM };
static void cannon_shell(Obj *o)
{
    if (o->phase == CN_BOOM) {
        o->cls = 0; no_hits(o);
        int t = o->timer++;
        en_anim(o, 0x71, t, 0);
        if (t >= en_anim_len(o, 0x71)) o->fate = 2;
        return;
    }
    o->cls = 0x10 | 2; o->hitbox = (uint8_t)en_hitbox(22, 20);
    en_anim_hold(o, 0x6F, 0);
    static const int8_t k_wall[2] = {-7, 7};
    int hit = move_y_gravity(o, 8, -8, 7) == 1;
    if (!hit) hit = move_x_walls(o, 8, k_wall, 2);
    if (hit) { o->phase = CN_BOOM; o->timer = 0; o->cls = 0; en_anim(o, 0x71, 0, 0); no_hits(o); return; }
    en_take_hits(o);
}
static void cannon(Obj *o)
{
    if (o->phase >= CN_SHELL) { cannon_shell(o); return; }
    int vul = was_shootable(o);
    if (o->phase == CN_CLOSED) {
        o->cls = 0x60 | o->kd->contact;
        en_anim_hold(o, 0x6E, 0);
        hits_if(o, vul);
        if (o->timer) { --o->timer; return; }
        if (dx_player(o) >= 81) return;
        vul = 0;
        o->phase = CN_OPEN; o->aux = 0;
    }
    o->cls = 0x10 | o->kd->contact;
    en_face_player(o);
    int t = o->aux++;
    en_anim(o, 0x6E, t, 0);
    if (t == 9 * 5 || t == 0x12 * 5) {
        int d = dx_player(o);
        int vx = d < 0x1F ? 0x080 : d < 0x2E ? 0x100 : d < 0x3D ? 0x180 : 0x200;
        int s = en_spawn(o->stage, 0x0A, px(o->x) + (o->right ? 12 : -12), px(o->y) - 12, o->right);
        if (s >= 0) {
            en_set_speed(s, o->right ? vx : -vx, -0x400);
            W(O_PHASE + s, CN_SHELL); W(O_HP + s, 1);
        }
    }
    if (t + 1 >= en_anim_len(o, 0x6E)) {
        o->phase = CN_CLOSED; o->timer = (rnd(o) & 1) ? 120 : 60;
    }
    hits_if(o, vul);
}

/* ---- $13 Bikky ----------------------------------------------------------- */
/* On the ground (hitbox $A5: shots bounce) plays anim $72 states 0-7 (9 frames
 * each); at state 8 jumps (y_vel 05.A8 up), faces the player and becomes
 * shootable ($C5). In the air moves at 01.33 (walls +-16), anim frozen. aux
 * = anim time (state * 9 + tick). */
static void bikky(Obj *o)
{
    static const int8_t k_wall[5] = {-23, -7, 0, 16, 23};
    int vul = was_shootable(o);
    if (!o->phase) { o->phase = 1; o->cls = 0x60 | o->kd->contact; vul = 0; }   /* spawn hitbox $A5 */
    int t = o->aux;
    int landed = move_y_gravity(o, 24, -24, 15) == 1;
    if (!landed) {
        o->vx = o->right ? 0x133 : -0x133;
        move_x_walls(o, 16, k_wall, 5);
        o->vx = 0;
        t = (t / 9) * 9 + 1;                              /* anim frozen in the air */
    } else if (t / 9 == 8) {
        if (t % 9 == 0) {
            o->vy = -0x5A8;
            en_face_player(o);
            o->cls = 0x10 | o->kd->contact;
            ++t;
        } else t = 0;                                     /* landing: restart the stomp */
    } else {
        o->cls = 0x60 | o->kd->contact;
        ++t;
    }
    o->aux = t;
    en_anim_hold(o, 0x72, t / 9);
    hits_if(o, vul);
}

/* ---- $1B Hari Harry ------------------------------------------------------ */
/* Hides 60 frames (anim $76 frozen, hitbox $C6), then anim $76 with a 5-needle
 * volley at states 1 and 3; pause 16; rolls (anim $77, hitbox $AA: shots
 * bounce) 90 frames at 01.B3 toward the player, reversing at walls. Then it
 * alternates: curl (one volley at state 1) / pause / roll 90, and the full
 * two-volley sequence / pause / roll 90 (MM3's var3 flag; the 255-frame
 * curl timer is overwritten by the walk timer). */
enum { HH_INIT, HH_HIDE, HH_FIRE, HH_PAUSE, HH_WALK, HH_CURL, HH_RETRACT = 0x40, HH_NEEDLE = 0x80 };
static void hh_needle(Obj *o)
{
    o->cls = 0x10 | 2; o->hitbox = (uint8_t)en_hitbox(10, 8);
    static const uint8_t k_anim[5] = {0x40, 0x79, 0x78, 0x78, 0x79};
    en_anim_hold(o, k_anim[o->aux % 5], 0);
    en_move_free(o);
    en_take_hits(o);
}
static void hh_volley(Obj *o)
{
    /* routine $36 linear: (x by facing, y + = down) */
    static const int16_t k_v[5][2] = {{0, -0x300}, {-0x21F, -0x21F}, {-0x300, 0}, {0x300, 0}, {0x21F, -0x21F}};
    for (int i = 0; i < 5; ++i) {
        int s = en_spawn(o->stage, 0x1B, px(o->x), px(o->y), k_v[i][0] > 0);
        if (s < 0) break;
        en_set_speed(s, k_v[i][0], k_v[i][1]);
        W(O_PHASE + s, HH_NEEDLE); W(O_AUX + s, i); W(O_HP + s, 1);
    }
}
static void hari_harry(Obj *o)
{
    if (o->phase == HH_NEEDLE) { hh_needle(o); return; }
    int st = o->phase & 0x3F, flag = o->phase & HH_RETRACT, vul = was_shootable(o);
    o->cls = 0x10 | o->kd->contact;
    switch (st) {
    case HH_INIT:
        en_face_player(o); o->timer = 60; st = HH_HIDE;
        /* fall through */
    case HH_HIDE:
        en_anim_hold(o, 0x76, 0);
        if (--o->timer <= 0) { st = HH_FIRE; o->aux = 0; }
        break;
    case HH_FIRE: {
        int t = o->aux++;
        en_anim(o, 0x76, t, 0);
        if (t == 14 || t == 40) hh_volley(o);             /* states 1 and 3, tick 1 */
        if (t >= 54) { st = HH_PAUSE; o->timer = 16; }    /* state 4, tick 2 */
        break;
    }
    case HH_CURL: {
        int t = o->aux++;
        en_anim(o, 0x76, t, 0);
        if (t == 15) { hh_volley(o); st = HH_PAUSE; o->timer = 16; }   /* state 1, tick 2 */
        break;
    }
    case HH_PAUSE:
        en_anim_hold(o, 0x76, 0);
        if (--o->timer <= 0) { st = HH_WALK; o->timer = 90; o->aux = 0; en_face_player(o); }
        break;
    case HH_WALK: {
        static const int8_t k_wall[3] = {-7, 0, 7};
        en_anim(o, 0x77, o->aux++ & 0xFF, 1);
        if (move_y_gravity(o, 12, -12, 11) == 1) {
            o->cls = 0x60 | o->kd->contact;               /* $AA on the floor */
            o->vx = o->right ? 0x1B3 : -0x1B3;
            if (move_x_walls(o, 12, k_wall, 3)) o->right = !o->right;
            o->vx = 0;
        }
        if (--o->timer <= 0) {
            o->aux = 0; o->cls = 0x10 | o->kd->contact;
            if (!flag) { st = HH_CURL; flag = HH_RETRACT; }
            else { st = HH_FIRE; flag = 0; }
        }
        break;
    }
    }
    o->phase = st | flag;
    hits_if(o, vul);
}

/* ---- $23 Needle Press ---------------------------------------------------- */
/* Retracted = invisible, no collision, until |dx| < 97. Anim $96 (4 states x9):
 * entering state 0 retracts (hold 30), state 2 (extended, hitbox $AE) holds
 * 30 frames, other states $A4; the anim is frozen during the holds. Never
 * hurt (buster 0): the extended states bounce shots. phase bit0 = out;
 * aux = anim time (state * 9 + tick). */
static void needle_press(Obj *o)
{
    o->right = 0;
    int t = o->aux, frozen = 0;
    if (o->timer && --o->timer) frozen = 1;
    else if (!(o->phase & 1)) {
        if (dx_player(o) < 97) o->phase |= 1; else frozen = 1;
    } else if (t % 9 == 0) {
        int s = t / 9;
        if (s == 0) { o->phase &= ~1; o->timer = 30; frozen = 1; }
        else if (s == 2) { o->timer = 30; frozen = 1; }
    }
    if (frozen) t = (t / 9) * 9 + 1;
    else t = (t + 1) % 36;
    o->aux = t;
    int s = t / 9;
    if (!(o->phase & 1)) { o->hidden = 1; o->cls = 0; }
    else if (s == 0) { o->cls = 0xD0 | o->kd->contact; o->hitbox = (uint8_t)en_hitbox(22, 20); }   /* $80 */
    else if (s == 2) { o->cls = 0x60 | o->kd->contact; o->hitbox = (uint8_t)en_hitbox(22, 84); }   /* $AE */
    else { o->cls = 0x60 | o->kd->contact; o->hitbox = (uint8_t)en_hitbox(22, 36); }               /* $A4 */
    en_anim_hold(o, 0x96, s);
    no_hits(o);
}

AiFn mm6_ai3_needle(uint8_t mm3)
{
    switch (mm3) {
    case 0x03: return hammer_joe;
    case 0x08: return yambow;
    case 0x09: return met;
    case 0x0A: return cannon;
    case 0x13: return bikky;
    case 0x1B: return hari_harry;
    case 0x23: return needle_press;
    default: return NULL;
    }
}
void mm6_tick3_needle(void) {}
