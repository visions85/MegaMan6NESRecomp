/* Mega Man 1 enemies of Ice Man's stage (crossover stage 33, MM1 stage 1): AIs by
 * MM1 type, and the stage tick. Framework and conventions: mm6_enemies_ai.h (MM1
 * section); template: the Met in mm6_enemies1_guts.c; shared types (bullets, Gabyoall,
 * Suzy, Big Eye): mm6_enemies1_common.c; the appearing blocks $10 / $27: mm6_gimmick1.c.
 * E2 helpers (mm6e2_*): mm6_enemies1_elec.c. */
#include "mm6_enemies_ai.h"
#include "mm6_music.h"
#include "mm6_weapons.h"
#include "mm6_enemies.h"
#include <stdlib.h>

int mm6e2_anim_draw(Obj *o, int f);
int mm6e2_face(Obj *o);
int mm6e2_player_y(void);
int mm6e2_morph(Obj *o, int type);
int mm6e2_ghost(Obj *o, int marked);
int en1x_burst(const Obj *o, int x, int y, int af);   /* mm6_enemies1_common.c: the explosion $1B */

/* ---- $07 Pepe (05:$AD77 ai_sine_flyer) ------------------------------------------------ */
/* Flags $06 (shootable, contact 4), row $C0 (2.0 down, 1.125 along its facing). It flies
 * a sine: each frame yvel += 1/16 up while its clock (timer) is < $40, 1/16 down while < $80,
 * at $80 the clock restarts. MM1's endless respawn (death_convert_check 05:$AEA6): leaving
 * the camera's screen (or the top / bottom) it comes back at once at camera + $F8, 16 px
 * above the player, row $40 (2.0 down, 1.125 left); killed (explosion and drop as any
 * death), a hidden husk of its type is left that waits $48 frames parked at the player's x,
 * y $D8, then appears the same way. The husk keeps the dead one's list record (MM1 restores
 * weapon_energy: the record is not spawned again while it lives). Activated ($FE records
 * on screens 8, 16, 22): it dies or leaves for good, a husk just goes. phase: 0 flying,
 * 1 a new husk (aux = the record to keep), 2 husk. */
enum { PE_FLY, PE_HUSK_NEW, PE_HUSK };
static void pepe_enter(Obj *o)                                /* respawn_service + sine_respawn */
{
    o->x = (int32_t)(CAM_X + 0xF8) << 8 | (o->x & 0xFF);
    o->y = (int32_t)((mm6e2_player_y() - 0x10) & 0xFF) << 8 | (o->y & 0xFF);
    en1_row(o, 0x40);
    o->right = 0;
    o->timer = 0;
    o->hp = o->kd->hp;
    o->phase = PE_FLY;
    o->hidden = 0;
}
static void ai_pepe(Obj *o)
{
    if (o->phase != PE_FLY) {
        o->hidden = 1; o->cls = 0;
        W(O_INBOX + o->slot, 0);
        if (o->phase == PE_HUSK_NEW) {
            if (o->aux != 0xFF) W(O_INDEX + o->slot, o->aux);
            o->phase = PE_HUSK;
        }
        if (en1_activated(o)) { o->fate = 2; return; }        /* respawn_die */
        o->timer = (o->timer - 1) & 0xFF;
        if (o->timer) {                                       /* respawn_park */
            int x, y; en_player_pos(&x, &y); (void)y;
            o->x = (int32_t)x << 8 | (o->x & 0xFF);
            o->y = 0xD8 << 8;
            return;
        }
        pepe_enter(o);
    } else {
        o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
        if (en_take_hits(o) == 2) {
            if (!en1_activated(o)) {                          /* husk_respawn: ctrl $48 */
                int x, y; en_player_pos(&x, &y); (void)y;
                int k = en_spawn(o->stage, 0x07, x, 0xD8, 0);
                if (k >= 0) {
                    W(O_PHASE + k, PE_HUSK_NEW); W(O_TIMER + k, 0x48);
                    W(O_AUX + k, R(O_INDEX + o->slot));
                }
            }
            return;
        }
        int m = en1_motion(o, 0, 0, 0), sx = px(o->x) - CAM_X;
        if ((m & EN1_GONE) || sx < 0 || sx > 255) {           /* despawned: husk_short_wait */
            if (en1_activated(o)) { o->fate = 2; return; }
            o->fate = 0;
            pepe_enter(o);
        } else {
            int t = o->timer;                                 /* the sine ($ADB1: +$0010 / -$0010) */
            if (t >= 0x80) t = 0;
            o->vy += t < 0x40 ? -0x10 : 0x10;
            o->timer = (t + 1) & 0xFF;
        }
    }
    en_loop_all(o);
}

/* ---- $13 Foot Holder (05:$B117 ai_bobber) -------------------------------------------- */
/* Flags $42 (contact 3, not shootable: shots pass; facing right), row $CC (0.5 along its
 * facing). Every $40 frames a y speed from 05:$B1A2 / $B1A5 by rng mod 3 (0, 0.375 up,
 * 0.375 down; above y $58 never up, below $C0 never down); every $80 (the first frame too)
 * it turns round and fires two $2D (row $D0, 2.0, sound $15): one to the right from x - 12
 * and one to the left from x + 12 (05:$B1A8 flags, $B1AA offsets). A platform (MM1
 * register_platform: top y - 8, 40 px wide, the rider carried): CLS_ONEWAY while the player
 * is above its top, else it hurts (MM1's contact box). */
static void ai_foot_holder(Obj *o)
{
    int32_t x0 = o->x, y0 = o->y;
    int on = en_rider(o);
    W(O_INBOX + o->slot, 0);
    if (!(o->timer & 0x3F)) {
        int r = en1_random(3), y = px(o->y) & 0xFF;
        if (y < 0x58) { if (r != 2) r <<= 1; }
        else if (y >= 0xC0) { if (r != 1) r >>= 1; }
        o->vy = -(int16_t)(en1_rd(5, 0xB1A2u + (unsigned)r) << 8 | en1_rd(5, 0xB1A5u + (unsigned)r));
        if (!o->timer) {
            o->timer = 0x80;
            o->right = !o->right;
            for (int i = 1; i >= 0; --i) {
                int fl = en1_rd(5, 0xB1A8u + (unsigned)i);
                int dx = (int16_t)(en1_rd(5, 0xB1AAu + (unsigned)i) | en1_rd(5, 0xB1ACu + (unsigned)i) << 8);
                mm6_music_mm1_sfx(0x15);
                int k = en_spawn(o->stage, 0x2D, px(o->x) + dx, px(o->y), (fl & 0x40) != 0);
                if (k < 0) break;
                int yv, xv;
                en1_row_raw(0xD0, &yv, &xv);
                en_set_speed(k, xv, -yv);
            }
        }
    }
    o->timer = (o->timer - 1) & 0xFF;
    en1_motion(o, 0, 0, 0);
    if (o->fate) return;
    int x, y; en_player_pos(&x, &y); (void)x;
    if (y < px(o->y) - 8) { o->cls = CLS_ONEWAY; o->hitbox = (uint8_t)en_hitbox(40, 16); }
    else { o->cls = (uint8_t)(0xD0 | (o->kd->contact & 0x0F)); o->hitbox = (uint8_t)en_hitbox(o->kd->hit_w, o->kd->hit_h); }
    en_carry(o, on, x0, y0);
    en_loop_all(o);
}

/* ---- Crazy Razy: $14 (the record), $1E legs, $1D upper body, $1F flying head, $20 its
 * shot, $29 legs about to blow up (05:$B1DA, $B756, $B70F, $B80A, $B868, $B8A8) ----------- */
/* The placed $14 turns into legs $1E (y + 4) carrying the upper body $1D 16 px above; if the
 * player is already to its right the legs are $29 (ctrl $1F) and the body is let go at once.
 * Legs and body are linked (MM1: by the record; here aux = the partner's slot + 1).
 * phase bit7 (legs) = killed by its body this frame (MM1 calls enemy_death on it), bit6 =
 * ghost (morphed). */
enum { RZ_KILL = 0x80, RZ_GHOST = 0x40 };
static int rz_partner(const Obj *o, int type)
{
    int s = o->aux - 1;
    return o->aux && s >= FIRST_SLOT && s <= LAST_SLOT && mm6_enemies_mm1_type(s) == type && R(O_AUX + s) == o->slot + 1 ? s : -1;
}
static void rz_release(int b)                                 /* carrier_drop_bomb: ctrl 9, 4.0 up */
{
    W(O_TIMER + b, 9);
    en_set_speed(b, 0, -0x400);
}
static void ai_razy(Obj *o)
{
    int right = (mm6e2_face(o), o->right), x = px(o->x), y = px(o->y) + 4;
    int l = en_spawn(o->stage, right ? 0x29 : 0x1E, x, y, right);
    if (l < 0) { o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0); return; }   /* (MM1 always converts: retry) */
    int b = en_spawn(o->stage, 0x1D, x, y - 16, right);
    if (b < 0) {                                              /* bomber_no_slot: the Razy is gone */
        W(O_TYPE + l, 0); W(O_INDEX + l, 0xFF);
        o->fate = 2;
        return;
    }
    en_set_speed(l, o->vx, o->vy);
    W(O_TIMER + l, right ? 0x1F : o->timer);
    W(O_AUX + l, b + 1); W(O_AUX + b, l + 1);
    if (right) rz_release(b);
    o->fate = 2; o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
}
/* $1E: faces the player and walks toward him (1.125, gravity, tile collision; flags $17:
 * shootable, contact 3). The body rides 16 px above (freeze shared both ways). When the
 * player is to its right it turns into $29 (flags $17: facing left) and lets the body go.
 * Every $3F frames a $1A bullet (row $24: 4.0 along its facing) from y - 12, sound $15.
 * Killed: the body is let go too. */
static void ai_razy_legs(Obj *o)
{
    if (mm6e2_ghost(o, o->phase & RZ_GHOST)) return;
    if (o->phase & RZ_KILL) { o->fate = 7; o->cls = 0; W(O_INBOX + o->slot, 0); return; }
    int b = rz_partner(o, 0x1D);
    mm6e2_face(o);
    o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
    if (o->right) {
        o->right = 0;                                         /* flags = $17 */
        int k = mm6e2_morph(o, 0x29);
        if (k >= 0) {
            W(O_TIMER + k, 0x1F);
            W(O_PHASE + k, 0x80 | (o->hp & 0x1F));
            if (b >= 0) rz_release(b);
            o->phase |= RZ_GHOST;
            en_loop_all(o);
            return;
        }
        o->right = 1;
    }
    if (b >= 0 && mm6_weapons_mm1_frozen(b)) mm6_weapons_mm1_freeze(o->slot, mm6_weapons_mm1_frozen(b));
    if (en_take_hits(o) == 2) { if (b >= 0) rz_release(b); return; }
    en1_motion(o, EN1_F_TILE | EN1_F_GRAVITY, 0, 0);
    if (o->fate) return;
    if (b >= 0) {                                             /* carrier_sync_bomb */
        int32_t bx = o->x, by = o->y - (16 << 8);
        W(O_XPAGE + b, bx >> 16); W(O_X + b, bx >> 8); W(O_Y + b, by >> 8);
    }
    o->timer = (o->timer + 1) & 0xFF;
    if (o->timer == 0x3F) {                                   /* carrier_grenade */
        o->timer = 0;
        mm6_music_mm1_sfx(0x15);
        int k = en_spawn(o->stage, 0x1A, px(o->x), px(o->y) - 12, o->right);
        if (k >= 0) { int yv, xv; en1_row_raw(0x24, &yv, &xv); en_set_speed(k, xv, -yv); }
    }
    en_loop_all(o);
}
/* $1D: rides the legs (flags: facing | $06, contact 3, 20 hp). Killed while on them: the
 * legs die too (score and drop). Let go (ctrl 9): rises 4.0 for 9 frames, then becomes the
 * flying head $1F (1.125 along its facing). */
static void ai_razy_body(Obj *o)
{
    if (mm6e2_ghost(o, o->phase & RZ_GHOST)) return;
    int c = rz_partner(o, 0x1E);
    if (c >= 0 && mm6_weapons_mm1_frozen(c)) mm6_weapons_mm1_freeze(o->slot, mm6_weapons_mm1_frozen(c));
    o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
    if (en_take_hits(o) == 2) {
        if (c >= 0) W(O_PHASE + c, R(O_PHASE + c) | RZ_KILL);
        return;
    }
    en1_motion(o, 0, 0, 0);
    if (o->fate) return;
    en_loop_all(o);
    if (o->timer && !(o->timer = (o->timer - 1) & 0xFF)) {   /* bomb_release */
        o->vx = 0x120; o->vy = 0;
        int k = mm6e2_morph(o, 0x1F);
        if (k >= 0) o->phase |= RZ_GHOST;
        else o->timer = 1;
    }
}
/* $1F (flags $06: floater, shootable, contact 3): MM1's swooper (05:$AAD1) with an opening:
 * at clock 0 it faces the player and glides (1.125); within 40 px in x it dives: y speed
 * |dy| / 24 toward him, clock $33, x speed from 0 (+$18/256 a frame down to $1B, then the y
 * speed reverses at $1A and +$04/256); at clock 0 it glides level again. At clock $32 it
 * opens (anim slot 1, 16 frames), and through slot 2 each frame a $20 shot appears 16 px
 * below, 11 px toward its facing. Activated ($FE on screen 4: yvel 4.0 up): it just flies on.
 * phase = anim frame. */
static void ai_razy_head(Obj *o)
{
    o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
    int f = o->phase;
    if (en1_activated(o)) {
        if (en_take_hits(o) == 2) return;
        en1_motion(o, 0, 0, 0);
        if (!o->fate) o->phase = mm6e2_anim_draw(o, 0);
        return;
    }
    if (!o->timer && mm6e2_face(o) < 0x28) {                  /* swooper_dive_setup */
        int d = mm6e2_player_y() - px(o->y), below = d >= 0;
        int v = ((abs(d) & 0xFF) << 8) / 0x18;                 /* divide_16 */
        o->vy = below ? v : -v;
        o->timer = 0x33;
        o->vx = 0;
    }
    if (o->timer) {                                           /* swooper_curve */
        if (o->timer >= 0x1B) o->vx += 0x18;
        else { if (o->timer == 0x1A) o->vy = -o->vy; o->vx += 4; }
        o->timer = (o->timer - 1) & 0xFF;
        if (!o->timer) { o->vy = 0; o->vx = 0x120; }
    }
    if (en_take_hits(o) == 2) return;
    en1_motion(o, 0, 0, 0);
    if (o->fate) return;
    if (o->timer == 0x32) f = 0x10;
    if (!(f & 0xF0)) f = 0;
    else if ((f & 0xF0) == 0x20) {
        int i = o->right;
        int dx = (int16_t)(en1_rd(5, 0xB866u + (unsigned)i) | en1_rd(5, 0xB864u + (unsigned)i) << 8);
        en_spawn(o->stage, 0x20, px(o->x) + dx, px(o->y) + 16, o->right);
    }
    o->phase = mm6e2_anim_draw(o, f);
}
/* $20 (05:$B868 ai_oneshot_hide): drawn once, gone when its anim ticks (contact 3; MM1 does
 * not set its speed: it keeps the slot's old one, here 0). */
static void ai_razy_shot(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    if (o->phase) { o->fate = 2; o->hidden = 1; o->cls = 0; return; }
    o->cls = (uint8_t)(0xD0 | (o->kd->contact & 0x0F));
    en1_motion(o, 0, 0, 0);
    if (!o->fate) { mm6e2_anim_draw(o, 0); o->phase = 1; }
}
/* $29 (05:$B8A8 ai_icicle_former): flags $17 (shootable: buster 4, contact 3), walks on
 * along its facing; after its ctrl ($1F) it bursts (breaker_explode 05:$B88A: it becomes
 * the explosion $1B, which hurts; sound $12; no score, no drop). */
static void ai_razy_fall(Obj *o)
{
    if (o->phase & 0x80) { o->hp = o->phase & 0x1F; o->phase = 0; }   /* hp kept from the legs */
    o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
    o->timer = (o->timer - 1) & 0xFF;
    if (!o->timer) {
        W(O_INBOX + o->slot, 0);
        mm6_music_mm1_sfx(0x12);
        en1x_burst(o, px(o->x), px(o->y), 1);
        o->fate = 2; o->hidden = 1; o->cls = 0;
        return;
    }
    if (en_take_hits(o) == 2) return;
    en1_motion(o, EN1_F_TILE | EN1_F_GRAVITY, 0, 0);
    if (!o->fate) en_loop_all(o);
}

AiFn mm6_ai1_ice(uint8_t mm1)
{
    switch (mm1) {
    case 0x07: return ai_pepe;
    case 0x13: return ai_foot_holder;
    case 0x14: return ai_razy;
    case 0x1D: return ai_razy_body;
    case 0x1E: return ai_razy_legs;
    case 0x1F: return ai_razy_head;
    case 0x20: return ai_razy_shot;
    case 0x29: return ai_razy_fall;
    default: return NULL;
    }
}

void mm6_tick1_ice(void) {}
