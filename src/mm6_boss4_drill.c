/* Mega Man 4's Drill Man in MM6 (see mm6_enemies_ai.h and
 * tools/crossover/mm4/MM4_BOSSES.md section 2). Body: MM4 type $7E, one kind
 * holding every anim of the fight by MM4 sub-type ($29 idle, $2A dive pose,
 * $2C drill, $2D / $2E descent, $2F leap, $30 walk, $31 fire, $33 mine, $2B
 * dirt, $62 blast, $46 the intro pose).
 *
 * bank38 $B045-$B32F:
 * - INIT: weather_split_y = $B8; the first action is $B28F[1] = $2A (dive),
 *   set this frame, run from the next.
 * - IDLE (sub $29): ent_hp 30 -> 0, then L_B71E (face the player, ($E7+$E4+
 *   $E5)&7 + 8 * class of |dx| <64 / <128 / >=128) into $B28F: $30 walk-shoot,
 *   $2F leap, $2A dive (PC by sub & 3).
 * - WALK-SHOOT ($B06E/$B087): 1.80 px/f in its facing, wall probe $32 (x+12,
 *   y -15/0/15). After 42 frames it keeps its direction, faces the player and
 *   fires (sub $31: at phase 1 a walking mine $7F at offset $4A/$4B, x -/+28,
 *   y +2; at phase 3 it turns back and walks 26 more frames). A wall ends it
 *   (RECOVER).
 * - LEAP ($B104/$B137, sub $2F): xvel = ((|dx| + 32) & $FF) / 55, yvel 6.EE;
 *   gravity probe $0A (floor y+16 / ceiling $0B y-8, x -11/0/11), then the
 *   wall probe $32; landed -> RECOVER.
 * - DIVE ($B146..$B26C): at phase 2 of sub $2A it hops in place (sub $2C,
 *   shape $B6 = contact, shots deflect; yvel 4.E5 up), sub $2D once falling,
 *   $2E after $2D's phase 0; gravity probe $0C (floor y+12 / ceiling $0D
 *   y-16). Landed: a dirt fountain ($82), 16 frames, then it sinks 1 px/f to
 *   y $D0: shape 0 (no contact, untouchable), 210 frames underground; with
 *   30 left the player's x clamped to $20-$E0 is the eruption point. Erupt:
 *   x = that point, yvel 6.52 up, sub $2C, shape $F6, another fountain; it
 *   rises with no terrain test (entity_process_y_vel), sub $2A at the apex
 *   (no movement during its phase 0), then sub $2F falling with probe $0A;
 *   landed -> RECOVER.
 * - RECOVER (L_B26D): face the player, timer 30, IDLE.
 * - weather_split_y $B8 draws sprites below line $B8 behind the BG (that is
 *   how it vanishes into the floor). Here the body gets MM6's behind-BG bit
 *   ($03B7 bit 5) while its origin is below the standing height (sinking,
 *   buried, rising out), and it is not drawn while buried.
 *
 * Children (the body's type, slot != 8, told apart by phase): init_obj clears
 * phase / timer / aux / speeds of a boss-kind object on its first frame but
 * keeps its hp, so the body leaves the role in O_HP and the child moves it to
 * its phase on that frame.
 * - MINE $7F ($B2AF): 4.00 px/f in Drill's facing, no gravity, wall probe
 *   $0E (x+12, y -7/7); every 16 then 20 frames a 1-in-4 roll (($E5+$E6)&3)
 *   or a wall detonates it. Shape $C0 (contact 3, shootable, hp 1); its
 *   weapon row is 0 but Drill Bomb (1): other shots deflect.
 * - BLAST $83 (3A:$9F85): the detonated mine, sub $62, shape $94 (contact 2,
 *   shots pass through); 9 debris blasts (type $80 sub $62, harmless) at the
 *   spawn offsets of $9FDF, 1 then 2 per wave, a wave every 2 frames; gone
 *   after the 9th.
 * - FOUNTAIN $82 ($B2E3): invisible; 3 bursts 8 frames apart of a dirt
 *   particle ($CC, sub $2B, harmless) at x +6/0/-6 ($B32A by burst 2/1/0
 *   reversed), y = $C0 - 8/20/4.
 * - DEBRIS / DIRT: play their anim once and vanish.
 *
 * Body RAM: phase = state | WDIR (walk: the saved direction, right); timer =
 * ent_hp (idle) / var5 (walk, underground) / ent_angle (sink delay); aux =
 * frames since the anim started; walk / leap: vx = speed; dive: vx = the
 * current sub (no x motion), underground: vx = the eruption x. */
#include "mm6_enemies_ai.h"
#include "mm6_weapons.h"
#include <stddef.h>
#include <stdlib.h>

enum { TYPE = 0x7E, MINE_TYPE = 0x7F };
enum { D_INIT, D_IDLE, D_WALK, D_LEAP, D_POSE, D_HOP, D_SINK, D_UNDER, D_ERUPT, STATE = 0x0F,
       SETUP = 0x10, WDIR = 0x20 };
enum { MINE = 0x80, BLAST = 0x81, FOUNTAIN = 0x82, DEBRIS = 0x83, DIRT = 0x84 };
#define A_IDLE 0x29
#define A_POSE 0x2A
#define A_DIRT 0x2B
#define A_DRILL 0x2C
#define A_DESC 0x2D
#define A_DESC2 0x2E
#define A_LEAP 0x2F
#define A_WALK 0x30
#define A_FIRE 0x31
#define A_MINE 0x33
#define A_BLAST 0x62
#define CONTACT 8
#define SPLIT_Y 0xB8

static int tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int dist_px(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)) & 0xFF; }
static int body_alive(const Obj *o)
{
    return R(O_TYPE + 8) == R(O_TYPE + o->slot) && R(O_BANK + 8) == 0x39 && !(R(O_HP + 8) & 0x80);
}
static int is_shot(uint8_t in) { return in && in != 0x20 && in != 0x30 && in != 0x40; }
static void behind_bg(const Obj *o, int on)
{
    uint8_t f = R(O_FLAGS + o->slot);
    W(O_FLAGS + o->slot, on ? (f | 0x20) : (f & ~0x20));
}
static int child(const Obj *o, int role, int x, int y, int right)
{
    int s = en_spawn(o->stage, o->kd->type, x, y & 0xFF, right);
    if (s >= 0) W(O_HP + s, role);                      /* the role: init_obj keeps a boss-kind's hp */
    return s;
}

/* ---- children --------------------------------------------------------------- */
/* MM4's weapon damage against a child type for the selected weapon (0: the buster
 * and every non-MM4 weapon, whose rows are 0 for these projectiles) */
static int wpn_dmg(int type, uint8_t shot)
{
    if (mm6_weapons_mm4_index() < 0) return 0;
    int d = mm6_weapons_mm4_damage(type, shot);
    return d < 0 ? 0 : d;
}
static void anim_once(Obj *o, int id)
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    int n = en_anim_frames(o, id), len = en_anim_len(o, id);
    if (o->aux >= len - (n > 1 ? len / n : 0)) { o->fate = 2; return; }   /* last frame = sprite 00: gone */
    en_anim(o, id, o->aux++, 0);
}
static void mine(Obj *o)
{
    static const int8_t k_rows[2] = {-7, 7};
    if (!body_alive(o)) { o->fate = 2; return; }
    uint8_t in = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    int dmg = wpn_dmg(MINE_TYPE, 0xE1);
    if (!(o->phase & 0x40)) {                           /* first frame: hp 1, xvel 4.00, timer 16 */
        o->phase |= 0x40; o->hp = 1; o->timer = 16; o->aux = 0;
        o->vx = o->right ? 0x400 : -0x400; o->vy = 0;
    }
    if (dmg && is_shot(in) && (in >> 4) == 0xE && (R(O_CLASS + o->slot) >> 4) == 1) {
        int d = wpn_dmg(MINE_TYPE, in);
        if (d >= 0x80) { o->fate = 2; return; }
        if (d) { SOUND(0x35); o->hp -= d; if (o->hp <= 0) { o->fate = 5; return; } }
    }
    o->cls = (uint8_t)((dmg ? 0x10 : 0x60) | 3);        /* shape $C0: 0 damage = deflect */
    o->hitbox = (uint8_t)en_hitbox(16, 16);
    en_anim(o, A_MINE, o->aux, 1);
    o->aux = (o->aux + 1) & 0xFF;
    int boom = 0;
    if (--o->timer <= 0) {
        if (!(en_rng4_mix(1, 2, -1) & 3)) boom = 1;      /* ($E5 + $E6) & 3 */
        else o->timer = 20;
    }
    if (!boom && en_walk4(o, 12, k_rows, 2)) boom = 1;
    if (boom) { o->phase = BLAST; o->timer = 0; o->aux = 0; o->vx = 0; o->vy = 0; en_anim(o, A_BLAST, 0, 0); }
}
static void blast(Obj *o)                               /* 3A:$9F85 */
{
    static const int8_t k_dx[9] = {0, 12, -12, -16, 16, -12, 12, 0, 0}, k_dy[9] = {0, -12, 12, 0, 0, -12, 12, -16, 16};
    W(O_INBOX + o->slot, 0);
    o->cls = 0xD0 | 2;                                  /* shape $94: contact 2, shots pass */
    o->hitbox = (uint8_t)en_hitbox(32, 32);
    en_anim(o, A_BLAST, o->aux++, 0);
    if (o->timer && --o->timer) return;                 /* a wave every 2 frames */
    int n = o->vy ? 2 : 1;                              /* the first wave is one blast */
    o->vy = 1;
    for (int i = 0; i < n && o->vx < 9; ++i, ++o->vx)
        child(o, DEBRIS, px(o->x) + k_dx[o->vx], px(o->y) + k_dy[o->vx], 0);
    o->timer = 2;
    if (o->vx >= 9) o->fate = 2;
}
static void fountain(Obj *o)                            /* $B2E3 */
{
    static const int8_t k_dx[3] = {6, 0, -6}, k_toss[3] = {8, 20, 4};
    o->cls = 0; o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    if (!(o->phase & 0x40)) { o->phase |= 0x40; o->hp = 2; o->timer = 0; }
    if (o->timer && --o->timer) return;
    child(o, DIRT, px(o->x) + k_dx[o->hp], 0xC0 - k_toss[o->hp], 0);
    o->timer = 8;
    if (--o->hp < 0) o->fate = 2;
}

/* ---- body ------------------------------------------------------------------- */
static void set_state(Obj *o, int st) { o->phase = (o->phase & WDIR) | st; o->aux = 0; }
static void recover(Obj *o)                             /* L_B26D */
{
    en_face_player(o);
    o->vx = o->vy = 0;
    o->timer = 30;
    o->phase = D_IDLE; o->aux = 0;
    en_anim(o, A_IDLE, 0, 1); o->aux = 1;
}
static int pick(const Obj *o)                           /* L_B71E -> $B28F */
{
    static const uint8_t k_act[24] = {0x2F, 0x2A, 0x2F, 0x30, 0x2A, 0x2F, 0x30, 0x2F,
                                      0x30, 0x2A, 0x30, 0x2F, 0x30, 0x2A, 0x2A, 0x30,
                                      0x2F, 0x2A, 0x2A, 0x30, 0x2F, 0x2F, 0x2A, 0x2A};
    int r = (en_rng4(3) + en_rng4(0) + en_rng4(1)) & 7, d = dist_px(o);   /* L_B724 */
    int c = d >= 0x80 ? 2 : d >= 0x40 ? 1 : 0;
    return k_act[c * 8 + r];
}
static void start(Obj *o, int sub)
{
    set_state(o, sub == A_WALK ? D_WALK : sub == A_LEAP ? D_LEAP : D_POSE);
}
static void fountain_at(const Obj *o) { child(o, FOUNTAIN, px(o->x), px(o->y), 0); }

static void body(Obj *o)
{
    static const int8_t k_feet[3] = {-11, 0, 11}, k_rows[3] = {-15, 0, 15};
    if (en_boss_hits(o) == 2) return;
    int st = o->phase & STATE;
    o->cls = (uint8_t)(0x10 | CONTACT);                 /* shape $F6 */
    o->hidden = 0;
    behind_bg(o, 0);
    switch (st) {
    case D_INIT:                                        /* $B045: action 1 = $2A dive */
        o->phase = 0; o->timer = 0; o->vx = o->vy = 0;
        start(o, A_POSE);
        en_anim(o, A_POSE, 0, 0); o->aux = 1;
        break;
    case D_IDLE:                                        /* $B04D */
        en_anim(o, A_IDLE, o->aux, 1);
        o->aux = (o->aux + 1) & 0xFF;
        if (--o->timer > 0) break;
        o->timer = 0;
        en_face_player(o);
        start(o, pick(o));
        break;
    case D_WALK: {                                      /* $B06E set-up, $B087 */
        if (!(o->phase & SETUP)) { o->phase |= SETUP; o->timer = 42; }
        if (o->timer) {
            if (--o->timer == 0) {                      /* face the player, fire */
                o->phase = (o->phase & ~WDIR) | (o->right ? WDIR : 0);
                en_face_player(o);
                o->aux = 0;
                en_anim(o, A_FIRE, o->aux++, 0);
                break;
            }
            o->vx = o->right ? 0x180 : -0x180;
            en_anim(o, A_WALK, o->aux, 1);
            o->aux = (o->aux + 1) & 0xFF;
            if (en_walk4(o, 12, k_rows, 3)) recover(o);
            break;
        }
        int d = tick(o, A_FIRE), ph = o->aux / d;       /* $B0A2 */
        if (ph == 1) {                                  /* the mine */
            o->aux = 2 * d;
            child(o, MINE, px(o->x) + (o->right ? 28 : -28), px(o->y) + 2, o->right);
        } else if (ph >= 3) {                           /* back to the walk direction */
            o->right = (o->phase & WDIR) != 0;
            o->timer = 26; o->aux = 0;
            en_anim(o, A_WALK, o->aux++, 1);
            break;
        }
        en_anim(o, A_FIRE, o->aux, 0);
        o->aux++;
        break;
    }
    case D_LEAP: {                                      /* $B104 set-up, $B137 air */
        if (!(o->phase & SETUP)) {
            o->phase |= SETUP;
            o->vx = ((dist_px(o) + 32) & 0xFF) * 256 / 55;
            if (!o->right) o->vx = -o->vx;
            o->vy = -0x6EE;
        }
        en_anim(o, A_LEAP, o->aux, 1);
        o->aux = (o->aux + 1) & 0xFF;
        if (en_fall4(o, 16, -8, k_feet, 3) == 1) { recover(o); break; }
        en_walk4(o, 12, k_rows, 3);
        break;
    }
    case D_POSE: {                                      /* $B146: sub $2A until phase 2 */
        if (o->aux / tick(o, A_POSE) < 2) { en_anim(o, A_POSE, o->aux, 0); o->aux++; break; }
        set_state(o, D_HOP);
        o->vx = A_DRILL; o->vy = -0x4E5;
    }   /* fall through: $B16B the same frame */
    /* FALLTHROUGH */
    case D_HOP: {                                       /* $B16B */
        o->cls = 0x60 | CONTACT;                        /* shape $B6: shots deflect */
        if (o->vx == A_DESC) {
            if (o->aux / tick(o, A_DESC) > 0) { o->vx = A_DESC2; o->aux = 0; }
        } else if (o->vx == A_DRILL && o->vy > 0) { o->vx = A_DESC; o->aux = 0; }
        en_anim(o, o->vx, o->aux, 1);
        o->aux = (o->aux + 1) & 0xFF;
        if (en_fall4(o, 12, -16, k_feet, 3) != 1) break;
        set_state(o, D_SINK);                           /* landed: $B1C8, 16 frames, then sink */
        o->timer = 16; o->vy = 0;
        fountain_at(o);
        break;
    }
    case D_SINK:                                        /* $B1C8 */
        o->cls = 0x60 | CONTACT;
        en_anim(o, o->vx, o->aux, 1);
        o->aux = (o->aux + 1) & 0xFF;
        if (o->timer && --o->timer) break;
        o->timer = 0;
        o->y += 0x100;                                  /* entity_move_down_collide, 1.00 */
        behind_bg(o, 1);
        if (px(o->y) > 0xD0) {                          /* buried */
            o->y = (int32_t)0xD0 << 8;
            set_state(o, D_UNDER);
            o->timer = 210;
            o->cls = 0; o->hidden = 1;
        }
        break;
    case D_UNDER:                                       /* $B1F4 */
        o->cls = 0; o->hidden = 1;
        behind_bg(o, 1);
        if (--o->timer > 0) {
            if (o->timer == 30) {                       /* the player's x, clamped $20-$E0 */
                int x, y; en_player_pos(&x, &y);
                x &= 0xFF;
                o->vx = x <= 0x20 ? 0x20 : x > 0xE0 ? 0xE0 : x;
            }
            break;
        }
        o->x = (int32_t)((px(o->x) & ~0xFF) + (o->vx ? o->vx : 0x80)) << 8;   /* erupt under the player */
        o->vy = -0x652;
        set_state(o, D_ERUPT);
        o->vx = A_DRILL;
        o->hidden = 0;
        o->cls = 0x10 | CONTACT;
        fountain_at(o);
        /* fall through: $B23C the same frame */
        /* FALLTHROUGH */
    case D_ERUPT:                                       /* $B23C */
        if (o->vx == A_POSE) {                          /* at the apex: phase 0 stands still */
            if (o->aux / tick(o, A_POSE) == 0) { en_anim(o, A_POSE, o->aux++, 0); behind_bg(o, px(o->y) > 0xB4); break; }
            o->vx = A_LEAP; o->aux = 0;
        } else if (o->vx == A_DRILL && o->vy > 0) { o->vx = A_POSE; o->aux = 0; }
        en_anim(o, o->vx, o->aux, o->vx != A_POSE);
        o->aux = (o->aux + 1) & 0xFF;
        if (o->vy <= 0) { o->y += o->vy; en_gravity4(o); }    /* entity_process_y_vel: no terrain */
        else if (en_fall4(o, 16, -8, k_feet, 3) == 1) { recover(o); break; }
        behind_bg(o, px(o->y) > 0xB4);
        break;
    }
}

static void ai(Obj *o)
{
    if (o->slot == 8) { body(o); return; }
    if (!o->phase) { o->phase = o->hp & 0xFF; o->hp = 1; }     /* first frame: the role the body left in hp */
    switch (o->phase & ~0x40) {
    case MINE: mine(o); break;
    case BLAST: blast(o); break;
    case FOUNTAIN: fountain(o); break;
    case DEBRIS: anim_once(o, A_BLAST); break;
    case DIRT: behind_bg(o, px(o->y) >= SPLIT_Y + 4); anim_once(o, A_DIRT); break;   /* its sprite below $B8 */
    default: o->fate = 2; break;
    }
}

AiFn mm6_boss4_drill(uint8_t mm4)
{
    return mm4 == TYPE ? ai : NULL;
}
