/* MM5 enemies of Star Man's stage (crossover stage 28; mm6_enemies_ai.h, MM5 section;
 * owners of shared types: tools/crossover/enemies/MM6_OBJECT_NOTES.md section 11).
 * Numbers: tools/crossover/mm5/MM5_ENEMIES_4-7.md, checked against the MM5 code (addresses
 * below). Owned here: $38 meteor spawner (+ $39 meteor), $3B capsule jumper (+ $3C shot),
 * $15 drifting mine, $09 water-bob controller (split band), $48 water-bob platforms,
 * $3E catapult (+ $3F ball), $9C crawling cannon (+ $9D shell, its weak point), and the
 * shared $24 bubble spawner (+ $25 bubble block; also Napalm) and $5A wall-burst roller
 * (+ $5B fragments; also Napalm). $60 is gravity's, $54 gyro's.
 *
 * Children are spawned as the parent's kind and told apart by phase >= $80 (roles below);
 * a child whose MM5 type differs from the kind's takes its own MM5 damage (hits5). */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include "mm6_layer4.h"
#include <stddef.h>
#include <stdlib.h>

#define STAR 28
enum { SR_ON, SR_DSUB, SR_D, SR_DIR, SR_TIMER, SR_FRAME = 14 };   /* en_stage_ram() */

/* ---- shared helpers ------------------------------------------------------ */
#define FIXED(a) (0x3C000u + ((unsigned)(a) - 0xC000u))   /* MM5 fixed banks $1E/$1F */
static int pdx(const Obj *o) { int x, y; en_player_pos(&x, &y); return x - px(o->x); }
static int pdy(const Obj *o) { int x, y; en_player_pos(&x, &y); return y - px(o->y); }
static int tick_of(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int solid5(const Obj *o, int dx, int dy) { int c = en4_coll(o->stage, px(o->x) + dx, px(o->y) + dy); return c > 0 && (c & 1); }
static uint8_t frame_ctr(void) { return en_stage_ram()[SR_FRAME]; }
/* ECC2: 16-way angle to the player (0 up, 4 right, 8 down, 12 left), table $ED2B */
static int aim16(const Obj *o)
{
    int dy = pdy(o), dx = pdx(o), f = 0;
    if (dy < 0) { dy = -dy; f |= 4; }
    if (dx < 0) { dx = -dx; f |= 2; }
    if (dx > 255) dx = 255;
    if (dy > 255) dy = 255;
    int maj = dx, mn = dy;
    if (dx < dy) { maj = dy; mn = dx; f |= 1; }
    int sub = (maj >> 2) >= mn ? 0 : ((maj >> 2) << 1) >= mn ? 1 : 2;
    const uint8_t *m = en_mm5();
    return m ? m[FIXED(0xED2B) + f * 4 + sub] & 15 : 0;
}
/* F470: speeds from angle and speed row (MM5 tables $ED4B dir, $F49E / $F4EE magnitudes) */
static void f470(int *vx, int *vy, int angle, int row)
{
    const uint8_t *m = en_mm5();
    angle &= 15;
    if (!m) { *vx = *vy = 0; return; }
    int dir = m[FIXED(0xED4B) + angle], i = (angle & 7) | row, j = i ^ 4;
    int sx = m[FIXED(0xF4EE) + i] << 8 | m[FIXED(0xF49E) + i];
    int sy = m[FIXED(0xF4EE) + j] << 8 | m[FIXED(0xF49E) + j];
    *vx = dir & 1 ? sx : dir & 2 ? -sx : 0;
    *vy = dir & 4 ? sy : dir & 8 ? -sy : 0;
}
static int spawn_role(Obj *o, int role, int x, int y, int right)
{
    int s = en_spawn(o->stage, o->kd->type, x, y, right);
    if (s >= 0) W(O_PHASE + s, role);
    return s;
}
static int child_alive(const Obj *o, int role, int parent)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == role &&
            (parent < 0 || R(O_AUX + s) == parent)) return 1;
    return 0;
}
/* en_take_hits for an MM5 type other than the kind's (1C:809D): hp in *hp (the object's
 * own or its parent's); 0 none, 1 hurt, 2 killed, 3 deleted outright (1C:80B5: Water Wave /
 * Star Crash with bit 7 in the type's table, before the shield and stun checks, at any hp) */
static int hits5(Obj *o, int type, int *hp)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return 0;
    if ((v >> 4) == 0xE && wash5(type)) return 3;
    if ((R(O_CLASS + o->slot) >> 4) == 6 || R(O_CLASS + o->slot) == CLS_DEFLECT) return 0;
    if (R(O_FLAGS + o->slot) & EN5_STUN) return 0;
    const uint8_t *m = en_mm5();
    int w = v >> 4, dmg = w == 1 ? ((v & 0x0F) >= 3 ? 3 : 1) : (v & 0x0F), d5;
    if (v == 0x14) dmg = 2;
    else if (w == 0xE && (d5 = mm6_weapons_mm5_damage(type, v)) >= 0) dmg = d5 & 0x7F;
    if (w == 1 && m && !m[0x800 + type]) dmg = 0;          /* bank 0 $A800: buster table */
    if (!dmg) return 0;
    o->flash = 1; SOUND(0x35);
    W(O_FLAGS + o->slot, R(O_FLAGS + o->slot) | EN5_STUN);
    *hp -= dmg;
    if (*hp <= 0) { *hp = 0; return 2; }
    return 1;
}
static int hits_self(Obj *o, int type)
{
    int r = hits5(o, type, &o->hp);
    if (r == 3) o->fate = 2;
    if (r == 2) {
        if (mm6_weapons_mm5_gravity_kill(o->slot)) { o->phase = EN5_FALL_UP; o->timer = 0; o->vx = o->vy = 0; o->cls = 0; }
        else o->fate = 1;
    }
    return r;
}
/* a projectile of MM5 type t that cannot be shot (shape bit 6 clear): class and Water Wave /
 * Star Crash by t's tables (wiped5 / class5); 1 = deleted (fate 2), the caller returns */
static int shot_body(Obj *o, int t, int contact, int w, int h)
{
    if (wiped5(o, t)) { o->fate = 2; return 1; }
    class5(o, t, contact);
    o->hitbox = (uint8_t)en_hitbox(w, h);
    return 0;
}

/* ---- $38 meteor spawner (1C:$919E) / $39 meteor (1C:$923F) -----------------
 * Invisible; asleep until the player passes its own spawn point (MM5: screen 1 x $40);
 * then x = player x - $70 each frame, and every 10 frames, with fewer than 3 meteors
 * alive, a meteor at its x + r (r = ($E6 += $E4) mod $E0) at the top of the screen,
 * angle (E6 & 3) + 7 capped at 9, speed row $28 (3.0 px/f). MM5 also counts the type
 * $01 explosion effects in that limit (MM6's explosions are not ours: not counted).
 * Meteor: shape $C1 (contact 3, shootable, hp 0: any hit), anim $4B held at phase 0,
 * moves with terrain probes v$17 (y+8, x-7/+7) and h$1C (x+-8, y-7/+7); terrain ->
 * the type $01 explosion (no drop). RAM: spawner phase 1 = awake, timer = delay,
 * vx = the spawn x (px) while asleep. */
enum { MET_SLEEP, MET_AWAKE, METEOR = 0x80 };
static void meteor(Obj *o)
{
    o->cls = 0x10 | 3;
    o->hitbox = (uint8_t)en_hitbox(18, 16);
    if (hits_self(o, 0x39)) return;
    en_anim_hold(o, 0x4B, 0);
    int hx = o->vx > 0 ? 8 : -8;
    o->x += o->vx;
    if (o->vx && (solid5(o, hx, -7) || solid5(o, hx, 7))) { o->fate = 5; return; }
    o->y += o->vy;
    if (solid5(o, -7, 8) || solid5(o, 7, 8)) { o->fate = 5; return; }
    if (px(o->y) >= 0xF0) o->fate = 2;
}
static void meteor_spawner(Obj *o)
{
    if (o->phase == METEOR) { meteor(o); return; }
    o->cls = 0; o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    int x, y; en_player_pos(&x, &y);
    if (o->phase == MET_SLEEP) {
        if (!o->vx) o->vx = px(o->x) ? px(o->x) : 1;
        if (x < o->vx) return;
        o->phase = MET_AWAKE; o->timer = 0;
    }
    o->x = (int32_t)(x - 0x70 < CAM_X + 8 ? CAM_X + 8 : x - 0x70) << 8;   /* kept on screen (MM5's page rule keeps it) */
    if (o->timer && --o->timer) return;
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == METEOR) ++n;
    if (n >= 3) return;
    int r = en_rng4_mix(2, 0, 2);                         /* $E6 += $E4 */
    int a = (r & 3) + 7; if (a >= 10) a = 9;
    if (r >= 0xE0) r -= 0xE0;
    int s = spawn_role(o, METEOR, x - 0x70 + r, px(o->y), 0);
    if (s >= 0) { int vx, vy; f470(&vx, &vy, a, 0x28); en_set_speed(s, vx, vy); }
    o->timer = 10;
}

/* ---- $3B capsule jumper (1D:$A000) / $3C shot ---------------------------------
 * DORMANT (anim $6C) until B is pressed or |dx| < $50; then anim $6D: falls with
 * gravity (E7B7, probe v$21: y+12, x-7/+7) holding phase 0; landed -> phase 1 (9
 * frames), whose last frame sets yvel 9.6F up; airborne, every 180 frames (when its
 * last shot is gone) it faces the player and fires 2 shots $3C (anim $6E, shape $87:
 * contact 3, not shootable: tables 0, shots pass; Water Wave / Star Crash $80 delete it) at the angle to the player +1 / -1, speed row $08 (2.0).
 * RAM: phase 1 = active, aux = anim phase, timer = frames in phase 1, vx = shot delay. */
enum { CJ_DORMANT, CJ_ACTIVE, CJ_SHOT = 0x80 };
static void cj_shot(Obj *o)
{
    if (shot_body(o, 0x3C, 3, 10, 8)) return;
    en_anim_hold(o, 0x6E, 0);
    en_move_free(o);
}
static void capsule_jumper(Obj *o)
{
    static const int8_t k_xs[2] = {-7, 7};
    if (o->phase == CJ_SHOT) { cj_shot(o); return; }
    o->cls = 0x10 | 4;                                    /* shape $C8 */
    o->hitbox = (uint8_t)en_hitbox(26, 24);
    if (en_take_hits(o)) return;
    if (o->phase == CJ_DORMANT) {
        en_anim_hold(o, 0x6C, 0);
        if (!(R(0x42) & 0x40) && abs(pdx(o)) >= 0x50) return;
        o->phase = CJ_ACTIVE; o->aux = 0; o->timer = 0; o->vy = 0x100;
    }
    int d = tick_of(o, 0x6D);
    if (o->aux) {
        en_anim_hold(o, 0x6D, 1);
        if (++o->timer >= d) { o->vy = -0x96F; o->aux = 0; o->timer = 0; }   /* the phase's last frame */
        return;
    }
    en_anim_hold(o, 0x6D, 0);
    int st = o->vx;                                       /* the shot delay ($0468) */
    o->vx = 0;
    if (en_fall4(o, 12, -12, k_xs, 2) == 1) { o->aux = 1; o->timer = 0; o->vx = st; return; }
    if (st && --st) { o->vx = st; return; }
    if (child_alive(o, CJ_SHOT, o->slot)) { o->vx = 0; return; }
    o->vx = 180;
    en_face_player(o);
    int a = aim16(o);
    for (int i = 0; i < 2; ++i) {
        int s = spawn_role(o, CJ_SHOT, px(o->x), px(o->y), o->right);
        if (s < 0) break;
        int vx, vy; f470(&vx, &vy, i ? a - 1 : a + 1, 0x08);
        en_set_speed(s, vx, vy);
        W(O_AUX + s, o->slot);
    }
}

/* ---- $15 drifting mine (1C:$90FB) ------------------------------------------
 * Waits 30 frames, then drifts diagonally toward the player at 1.06 px/f on each
 * axis (x toward him, y up / down), re-aiming so every 30 frames; within 50 px on
 * both axes it homes instead: every 30 frames the 16-way angle, speed row $20 (1.0).
 * Touching the player (contact x < 16, y < 20) stops it for 30 frames. Anim $90.
 * RAM: phase bit 0 = moving, bits 1-5 = the diagonal re-aim count ($0498); timer =
 * the wait ($0468); aux = the homing count ($0480). */
static void mine_diag(Obj *o)
{
    en_face_player(o);
    o->vx = o->right ? 0x10F : -0x10F;
    o->vy = pdy(o) <= 0 ? -0x10F : 0x10F;
}
static void mine(Obj *o)
{
    o->cls = 0x10 | 3;
    o->hitbox = (uint8_t)en_hitbox(22, 20);
    if (en_take_hits(o)) return;
    en_anim(o, 0x90, frame_ctr(), 1);
    int moving = o->phase & 1, c498 = o->phase >> 1 & 31;
    if (!(o->phase & 0x40)) { o->timer = 30; c498 = 30; o->aux = 0; moving = 0; o->phase = 0x40; }
    if (!moving) {
        if (--o->timer > 0) goto out;
        mine_diag(o); moving = 1;
    }
    if (abs(pdx(o)) < 16 && abs(pdy(o)) < 20) {           /* EF87: touched him */
        o->aux = 0; o->timer = 30; c498 = 30; moving = 0;
        goto out;
    }
    o->x += o->vx; o->y += o->vy;
    if (abs(pdx(o)) < 0x32 && abs(pdy(o)) < 0x32) {
        if (!o->aux) o->aux = 30;
        if (!--o->aux) { o->aux = 30; f470(&o->vx, &o->vy, aim16(o), 0x20); }
    } else if (o->aux) { o->aux = 0; mine_diag(o); }
    else if (!--c498) { c498 = 30; mine_diag(o); }
out:
    if (c498 <= 0) c498 = 30;
    o->phase = 0x40 | moving | (c498 & 31) << 1;
}

/* ---- $09 water-bob controller (05:$A070) and the split band -----------------
 * MM5: IRQ mode 1, split at line $9F; the controller's y moves 0.5 px/f, reversing every
 * 128 frames, and is the BG y scroll $FA of the part above the split (nametable $2800,
 * 240-row wrap): the picture above line 160 is pushed DOWN by d = 0..64 px (its top d
 * lines show the screen's bottom rows), from line 160 the stage's own rows from y 162
 * ($2280). Platforms $48 and catapults $3E take y = base + d. The terrain does not
 * move: fixed $C71D adds $FA to the probes only while $46 is set, which only Gyro's lift
 * B does (05:$A0E7). Here: the controller requests the split
 * every frame (top y scroll 240 - d, a split at line d back to row 0, one at 160 to row
 * 162); en_stage_ram SR_D.SR_DSUB = d (8.8), SR_DIR, SR_TIMER. It follows the player's
 * x (MM5 does) and stops when the camera leaves its room (MM5 screens 17-19). */
static int bob_d(void) { const uint8_t *r = en_stage_ram(); return r[SR_ON] ? ((r[SR_D] << 8 | r[SR_DSUB]) + 0xFF) >> 8 : 0; }
static void bob_ctrl(Obj *o)
{
    uint8_t *r = en_stage_ram();
    o->cls = 0; o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    int x, y; en_player_pos(&x, &y);
    if (!o->aux) o->aux = (uint8_t)(px(o->x) >> 8) + 1;   /* its page + 1 (MM5 screen 17) */
    int p0 = o->aux - 1, cp = CAM_X >> 8;
    if (cp < p0 - 1 || cp > p0 + 2) { o->fate = 2; return; }
    o->x = (int32_t)x << 8;
    if (!r[SR_ON]) { r[SR_ON] = 1; r[SR_D] = r[SR_DSUB] = 0; r[SR_DIR] = 0; r[SR_TIMER] = 0x80; }
    int dd = r[SR_D] << 8 | r[SR_DSUB];
    dd += r[SR_DIR] ? -0x80 : 0x80;                       /* EA86: 0.5 px/f */
    if (dd < 0) dd = 0;
    if (dd > 0x4000) dd = 0x4000;
    r[SR_D] = (uint8_t)(dd >> 8); r[SR_DSUB] = (uint8_t)dd;
    if (!--r[SR_TIMER]) { r[SR_TIMER] = 0x80; r[SR_DIR] ^= 1; }
    int d = bob_d();
    Mm6x4Layer l = {0};
    l.screen = -1;
    l.nsplit = 0;
    if (d >= 3) {
        l.y = (uint8_t)(240 - d);
        l.split[l.nsplit++] = (Mm6x4Split){.line = (uint8_t)d, .layer = 0, .y = 0, .cam = 1};
    } else if (d) {
        l.split[l.nsplit++] = (Mm6x4Split){.line = 3, .layer = 0, .y = (uint8_t)(3 - d), .cam = 1};
    }
    l.split[l.nsplit++] = (Mm6x4Split){.line = 160, .layer = 0, .y = 162, .cam = 1};
    mm6x4_layer(STAR, &l);
}

/* ---- $48 water-bob platform (05:$A51F) ---------------------------------------
 * Solid (spawn flags platform type 2), y = spawn y + d; codes $52 / $53 / $54 have
 * contact half-widths 56 / 48 / 40 (told apart here by their spawn x on the screen:
 * 216 = $53, 96 = $54). The player standing on it rides it (en_carry). aux = base y,
 * timer = half-width. */
static void bob_platform(Obj *o)
{
    if (!o->timer) {
        int sx = px(o->x) & 255;
        o->timer = sx == 216 ? 48 : sx == 96 ? 40 : 56;
        o->aux = px(o->y);
    }
    int on = en_rider(o);
    int32_t x0 = o->x, y0 = o->y;
    o->cls = 0x50;
    o->hitbox = (uint8_t)en_hitbox(2 * (o->timer - 8), 16);
    W(O_INBOX + o->slot, 0);
    en_anim_hold(o, 0x62, 0);
    o->y = (int32_t)(o->aux + bob_d()) << 8;
    en_carry(o, on, x0, y0);
}

/* ---- $3E catapult (1C:$9DDB, variant 0) / $3F ball (1D:$A0B2) --------------
 * Visible from its first frame (clears its inert flag). IDLE: anim held, faces the
 * player; when its last ball is gone, anim phase 1 and THROW: the anim runs ($6F: 11
 * phases of 5 frames); at the last frame of phase 7 a ball $3F (anim $70, shape $87:
 * contact 4, not shootable: as $3C's) from y - 16, yvel 5.AB up, xvel by |dx| (1C:$854D: >= 128
 * 3.31, >= 80 2.21, >= 32 1.32, else 0.71) toward its facing; at the last frame of
 * phase 10 -> IDLE (holding that frame). y = base + d (the water bob). Ball: raw move,
 * then gravity (E968), no terrain. RAM: phase = state | anim phase << 2, timer = tick,
 * aux = base y. */
enum { CP_INIT, CP_IDLE, CP_THROW, CP_BALL = 0x80 };
static int lob_vx(const Obj *o)
{
    static const int16_t k[4] = {0x350, 0x235, 0x153, 0x0B5};
    int d = abs(pdx(o)), i = d >= 0x80 ? 0 : d >= 0x50 ? 1 : d >= 0x20 ? 2 : 3;
    return o->right ? k[i] : -k[i];
}
static void ball(Obj *o)
{
    if (shot_body(o, 0x3F, 4, 10, 8)) return;
    en_anim_hold(o, 0x70, 0);
    o->x += o->vx; o->y += o->vy;
    o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
    if (px(o->y) >= 0xF0) o->fate = 2;
}
static void catapult(Obj *o)
{
    if (o->phase == CP_BALL) { ball(o); return; }
    o->cls = 0x10 | 5;                                    /* shape $CD */
    o->hitbox = (uint8_t)en_hitbox(30, 20);
    if (en_take_hits(o)) return;
    int st = o->phase & 3, ap = o->phase >> 2 & 15, d = tick_of(o, 0x6F);
    if (st == CP_INIT) { o->aux = px(o->y); st = CP_IDLE; ap = 0; }
    if (st == CP_IDLE) {
        en_face_player(o);
        if (!child_alive(o, CP_BALL, o->slot)) { st = CP_THROW; ap = 1; o->timer = 0; }
    } else {
        if (o->timer == d - 1) {
            if (ap == 7) {
                int s = spawn_role(o, CP_BALL, px(o->x), px(o->y) - 16, o->right);
                if (s >= 0) { en_set_speed(s, lob_vx(o), -0x5AB); W(O_AUX + s, o->slot); }
            } else if (ap == 10) st = CP_IDLE;
        }
        if (st == CP_THROW && ++o->timer >= d) { o->timer = 0; ap = (ap + 1) % 11; }
    }
    en_anim_hold(o, 0x6F, ap);
    o->phase = st | ap << 2;
    if (o->stage == STAR) o->y = (int32_t)(o->aux + bob_d()) << 8;
}

/* ---- $9C crawling cannon (1C:$947F) / $9D shells / the weak point --------------
 * WAIT (anim $89) while |dx| >= $5A and B is not pressed; then crawls at 0.5 px/f
 * (anim $8A / $8B, 16 phases of 3 frames), turning where the floor ahead ends (probe
 * v$19: y+20 at x+-11), at walls (h$26: x+-12, y -19/-3/13/19) and at x >= $F0 in its
 * screen; its sprite faces the player (the move direction is kept apart), and when he
 * switches sides the anim is mirrored (phase 15 - p, the other anim). In both states:
 * the body (shape $8F) only touches (shots tink; Water Wave and Charge Kick, table 0, pass); the weak point, a box 28 px above
 * (shape $CE: 30 x 16), takes the damage (here a hidden child that hurts the body's hp);
 * every 20 / 20 / 20 / 120 frames a shell $9D (anim $8C + n, shape $87: contact 6; as $3C's) from
 * x +-16, y - 12 at angles 12 11 10 9 (facing left) / 4 5 6 7 (right), row $28 (3.0).
 * MM5 also plays a crawl sound every 16 frames ($47) and $48 per shot: none here.
 * RAM: phase = active | n << 1 | anim $8B << 3 | move right << 4; timer = shot delay;
 * aux = anim phase << 2 | tick. */
enum { CC_SHELL = 0x80, CC_WEAK = 0x81 };
static void cc_weak(Obj *o)
{
    int ps = o->aux;
    if (ps < FIRST_SLOT || ps > LAST_SLOT || R(O_TYPE + ps) != R(O_TYPE + o->slot) || R(O_PHASE + ps) >= 0x80) { o->fate = 2; return; }
    o->hidden = 1;
    o->cls = 0x10 | 8;
    o->hitbox = (uint8_t)en_hitbox(30, 16);
    o->x = en_get_x(ps); o->y = en_get_y(ps) - (28 << 8);
    int hp = (int8_t)R(O_HP + ps);
    if (hits5(o, 0x9C, &hp)) { W(O_HP + ps, hp); o->flash = 0; }
}
static void cc_shell(Obj *o)
{
    if (shot_body(o, 0x9D, 6, 10, 8)) return;
    en_anim_hold(o, o->aux, 0);
    en_move_free(o);
}
static void crawl_cannon(Obj *o)
{
    static const int8_t k_wall[4] = {-19, -3, 13, 19};
    static const uint8_t k_delay[4] = {20, 20, 20, 120}, k_ang[2][4] = {{12, 11, 10, 9}, {4, 5, 6, 7}};
    if (o->phase == CC_SHELL) { cc_shell(o); return; }
    if (o->phase == CC_WEAK) { cc_weak(o); return; }
    if (o->hp <= 0) { o->fate = 1; return; }               /* killed through its weak point */
    class5(o, 0x9C, 8);                                   /* shape $8F: touches; shots tink, pass on 0 */
    o->hitbox = (uint8_t)en_hitbox(30, 44);
    if (mm6_weapons_mm5_index() == 7) o->cls = 0x10 | 8;  /* Gravity Hold hits the body */
    if (en_take_hits(o)) return;
    int act = o->phase & 1, n = o->phase >> 1 & 3, alt = o->phase >> 3 & 1, mr = o->phase >> 4 & 1;
    int ap = o->aux >> 2 & 15, tk = o->aux & 3;
    if (!(o->phase & 0x40)) {                             /* first frame: the weak point */
        en_face_player(o); mr = o->right; o->timer = 0;
        int s = spawn_role(o, CC_WEAK, px(o->x), px(o->y) - 28, o->right);
        if (s >= 0) W(O_AUX + s, o->slot);
    } else if (!child_alive(o, CC_WEAK, o->slot)) {
        int s = spawn_role(o, CC_WEAK, px(o->x), px(o->y) - 28, o->right);
        if (s >= 0) W(O_AUX + s, o->slot);
    }
    if (!act && (abs(pdx(o)) < 0x5A || (R(0x42) & 0x40))) { act = 1; alt = 0; ap = 0; tk = 0; }
    if (act) {
        int fx = mr ? 11 : -11;
        int turn = !solid5(o, fx, 20);
        if (!turn) {
            o->vx = mr ? 0x80 : -0x80;
            if (en_walk4(o, 12, k_wall, 4)) turn = 1;
            else if ((px(o->x) & 255) >= 0xF0) turn = 1;
            o->vx = 0;
        }
        if (turn) { mr ^= 1; alt ^= 1; tk = 0; }
        int was = o->right;
        en_face_player(o);
        if (o->right != was) { ap = 15 - ap; alt ^= 1; tk = 0; }
        en_anim_hold(o, alt ? 0x8B : 0x8A, ap);
        if (++tk >= 3) { tk = 0; ap = (ap + 1) & 15; }
    } else en_anim_hold(o, 0x89, 0);
    /* the shells */
    if (!o->timer || !--o->timer) {
        o->timer = k_delay[n];
        int s = spawn_role(o, CC_SHELL, px(o->x) + (o->right ? 16 : -16), px(o->y) - 12, o->right);
        if (s >= 0) {
            int vx, vy; f470(&vx, &vy, k_ang[o->right][n], 0x28);
            en_set_speed(s, vx, vy);
            W(O_AUX + s, 0x8C + n);
        }
        n = (n + 1) & 3;
    }
    o->phase = 0x40 | act | n << 1 | alt << 3 | mr << 4;
    o->aux = ap << 2 | tk;
}

/* ---- $24 bubble spawner (1C:$977D) / $25 bubble block (1C:$97BB) ------------
 * Invisible; when |dx| < $20 and its last block is gone, a block $25 (shape $D0:
 * contact 1, shootable, hp 10; MM5 damage of $25) that rises 5 px/f for 25 frames
 * holding anim $4F phase 0, then runs the anim; at the last frame of phase 2 it takes
 * anim $51 and sinks 1 px/f for good (no terrain). RAM (block): phase = role | step,
 * timer = frames, aux = the spawner's slot. */
enum { BB_BLOCK = 0x80 };
static void bubble_block(Obj *o)
{
    if (!(o->aux & 0x80)) { o->hp = 10; o->aux |= 0x80; }
    o->cls = 0x10 | 1;
    o->hitbox = (uint8_t)en_hitbox(18, 28);
    if (hits_self(o, 0x25)) return;
    int step = o->vx;                                     /* 0 rise, 1 anim, 2 sink */
    if (step == 0) {
        en_anim_hold(o, 0x4F, 0);
        o->y -= 5 << 8;
        if (++o->timer >= 25) { o->vx = 1; o->timer = 0; }
    } else if (step == 1) {
        int d = tick_of(o, 0x4F), t = d + o->timer;      /* phase 1 starts now */
        en_anim_hold(o, 0x4F, t / d < 3 ? t / d : 2);
        if (t == 3 * d - 1) { o->vx = 2; o->timer = 0; }
        else ++o->timer;
    } else {
        en_anim(o, 0x51, o->timer++, 1);
        o->timer &= 0xFF;
        o->y += 1 << 8;
        if (px(o->y) >= 0xF0) o->fate = 2;
    }
}
static void bubble_spawner(Obj *o)
{
    if (o->phase == BB_BLOCK) { bubble_block(o); return; }
    o->cls = 0; o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == BB_BLOCK && (R(O_AUX + s) & 0x7F) == o->slot) return;
    if (abs(pdx(o)) >= 0x20) return;
    int s = spawn_role(o, BB_BLOCK, px(o->x), px(o->y), o->right);
    if (s >= 0) { en_set_speed(s, 0, 0); W(O_AUX + s, o->slot); W(O_TIMER + s, 0); }
}

/* ---- $5A wall-burst roller (1D:$A498) / $5B fragments ---------------------------
 * Rolls at 2.0 px/f toward the player's side (spawn facing; anim $7E), probe h$0E (x+-6,
 * y-5/+5), no gravity. At a wall: bursts (type $01, no drop) into 3 fragments $5B at
 * the angle to the player -1 / 0 / +1 (anims $80 $81 $82), row $08 (2.0). A shot hitting
 * it (1D:$A4EC tests the overlap itself and runs the damage: hp 1, Beat 0) kills it, and
 * it releases 4 fragments at angles 14 10 6 2 (anims by facing, $A543). Fragments: shape
 * $87 (contact 3, not shootable: tables 0, shots pass), raw straight flight, keeping the parent's facing. */
enum { RL_FRAG = 0x80 };
static void rl_frag(Obj *o)
{
    if (shot_body(o, 0x5B, 3, 10, 8)) return;
    en_anim_hold(o, o->aux, 0);
    o->x += o->vx; o->y += o->vy;
    if (px(o->y) >= 0xF0) o->fate = 2;
}
static void rl_spawn(Obj *o, int angle, int anim)
{
    int s = spawn_role(o, RL_FRAG, px(o->x), px(o->y), o->right);
    if (s < 0) return;
    int vx, vy; f470(&vx, &vy, angle, 0x08);
    en_set_speed(s, vx, vy);
    W(O_AUX + s, anim);
}
static void roller(Obj *o)
{
    static const int8_t k_ys[2] = {-5, 5};
    static const uint8_t k_a543[7] = {0x80, 0x82, 0x81, 0x7F, 0x81, 0x82, 0x80};
    if (o->phase == RL_FRAG) { rl_frag(o); return; }
    if (!o->phase) { en_face_player(o); o->phase = 1; }
    o->cls = 0x10 | 6;
    o->hitbox = (uint8_t)en_hitbox(30, 12);
    en_anim(o, 0x7E, frame_ctr(), 1);
    o->vx = o->right ? 0x200 : -0x200;
    if (en_walk4(o, 6, k_ys, 2)) {
        int a = aim16(o);
        for (int i = 0; i < 3; ++i) rl_spawn(o, a - 1 + i, 0x80 + i);
        o->fate = 5;
        W(O_INBOX + o->slot, 0);
        return;
    }
    if (en_take_hits(o) == 2) {
        if (o->phase == EN5_FALL_UP) return;
        static const uint8_t k_ang[4] = {14, 10, 6, 2};
        for (int i = 0; i < 4; ++i) rl_spawn(o, k_ang[i], k_a543[3 - i + (o->right ? 3 : 0)]);
    }
}

AiFn mm6_ai5_star(uint8_t mm5)
{
    switch (mm5) {
    case 0x38: return meteor_spawner;
    case 0x3B: return capsule_jumper;
    case 0x15: return mine;
    case 0x09: return bob_ctrl;
    case 0x48: return bob_platform;
    case 0x3E: return catapult;
    case 0x9C: return crawl_cannon;
    case 0x24: return bubble_spawner;
    case 0x5A: return roller;
    default: return NULL;
    }
}

/* once per frame while the stage is in play (stage-wide state: en_stage_ram() bytes 0-14) */
void mm6_tick5_star(void)
{
    uint8_t *r = en_stage_ram();
    ++r[SR_FRAME];
}
