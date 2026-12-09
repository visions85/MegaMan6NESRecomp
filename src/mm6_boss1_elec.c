/* Mega Man 1's Elec Man in MM6 (crossover stage 36, MM1 stage 4; body = pseudo type $84,
 * k_mm2_boss[36]). Conventions: mm6_enemies_ai.h (MM1 section); the MM1 helpers, RAM layout and
 * projectile pass: mm6_boss1_shots.h. MM1 code: 7:E434 (handler), states 7:E55A
 * (tools/crossover/mm1/MM1_BOSSES.md "Elec Man").
 *
 * Every frame: while the hit iframes are >= $1F (the first 33 frames of his 63) the hit reaction
 * runs instead of the state: boss_anim_hop 7:EF16 with anim $59 (once: turn away from the player,
 * hop 1.40 up at 1.20, seq_step 5), then boss_walk_tick. Elec Man ignores MM1's world freeze. States:
 * - 5 guard: anim $48 (set fresh with x speed 2.00); faces and walks toward the position
 *   7:E550[$43 & 3] (176 128 48 128); within 3 px -> 6; a wall, or the player's new B press -> 9.
 * - 6: stop, anim $49 + anim_ctrl $1F (anim $4A drawn for 15 frames) -> 7; boss_walk_tick.
 * - 7: when the anim_ctrl ran out: the Thunder Beam (records 7-11, x speed 1.50 each, $44 += 1
 *   each; a full slot table: again next frame), sound $1E -> 8; boss_walk_tick.
 * - 8: boss_walk_tick; when $44 == 0: the next position, -> 5.
 * - 9: leap: anim $4B, 4.00 up, x 1.E0 toward the player (rng & 3 == 0: away) -> 10.
 * - 10: boss_walk_tick; landed -> 5; the player's new B press -> 11.
 * - 11: the air pose (anim $49 + ctrl, x stops on landing) -> 12; 12: the beam as 7 (x stops on
 *   landing); 13: when $44 == 0 -> 5; boss_walk_tick, x stops on landing.
 * Beam pieces (anims $4C-$53, one-shot 5 states x 2 frames, started at staggered states $40 / $30 /
 * $20 / $10 / $01): they move 1.50 px/f along the facing; at each anim end (react_pickup 05:$99C8)
 * x +-= 05:$9AF4[a - $4C] (+$50 sub facing right), y += 05:$9AFC[..], anim = 05:$9B04[..]: the
 * zigzag; off the screen (either way) $44 -= 1 and gone. Contact 7:FEBB[4] = 10, the body 4.
 * The Rolling Cutter quirk: scatter(). */
#include "mm6_boss1_shots.h"
#include "mm6_crossover1.h"
#include "mm6_weapons.h"

static const uint8_t k_anims[] = {0x23, 0x48, 0x49, 0x4B, 0x59};
#define NANIMS ((int)sizeof k_anims)
enum { A_IDLE = 0x23, A_GUARD = 0x48, A_FIRE = 0x49, A_LEAP = 0x4B, A_FLINCH = 0x59, A_BEAM0 = 0x4C };
#define NES_B 0x40                                           /* MM6 new presses ($42): B */

static int new_b(void) { return (R(0x42) & NES_B) != 0; }

/* The floor over the ladder (MM1 boss_door_open_3, closed before the boss drops in) is drawn
 * by the room runtime, mm6_crossover1.c elec_room, on MM1's timer from the room entry. */

/* ---- the beam pieces (react_pickup 05:$99C8) ------------------------------------ */
static void react(Obj *o, int reason)
{
    if (reason == R1_DONE) {
        int row = o->aux - A_BEAM0;
        if (row >= 0 && row < 8) {
            int sx = px(o->x) - CAM_X, sub = o->x & 0xFF, step = en1_rd(5, 0x9AF4u + (unsigned)row);
            if (o->right) { sub += 0x50; sx += step + (sub >> 8); sub &= 0xFF; }
            else sx -= step;
            if (sx >= 0 && sx <= 255) {
                o->x = (int32_t)(CAM_X + sx) << 8 | sub;
                o->y += (int32_t)(int8_t)en1_rd(5, 0x9AFCu + (unsigned)row) << 8;
                o->aux = en1_rd(5, 0x9B04u + (unsigned)row);
                return;
            }
        }
    }
    b1_dec44();                                               /* pickup_vanish_counter */
    o->fate = 2;
}

/* The Rolling Cutter quirk (player_contact_service 05:$A1E5 contact_hit): the player's touch box
 * (x +-7, y +-11) meets a piece (anims $4C-$53, contact flag) with no iframes while weapon 1 (the
 * Rolling Cutter, crossover weapon 43) is selected: scatter_pickups F:$C7C5 gives the first live
 * piece of each anim, in anim order, the next velocity row of F:$C824 (y sub) / $C829 (y px, + =
 * up) / $C82E (x: hi nibble sub, lo px), turns it round and clears its one-shot flag (no more
 * zigzag: it flies straight until off the screen); the touch still deals the contact's 10.
 * Tested on the piece's position after its move: MM6 checks the touch (and starts the iframes)
 * before the AIs, so this frame's places are next frame's touch, as MM1's contact service runs
 * after its entity pass. */
#define SCATTERED 0x80   /* the body's vx bit 15 (b1_save clears it): one scatter a frame, as
                          * MM1's touch starts the iframes at once and ours a frame later */
static void scatter(Obj *o)
{
    if (o->aux < A_BEAM0 || o->aux > A_BEAM0 + 7 || !(o->phase & F1_CONTACT) || R(0xA2)
        || mm6_weapons_selected() != 43 || (R(O_VX + 8) & SCATTERED))
        return;
    int x, y; en_player_pos(&x, &y);
    int ex = px(o->x), ey = px(o->y), hw = b1_hw(o->aux), hh = b1_hh(o->aux);
    if (ey - hh >= y + 11 || ey + hh < y - 11 || ex - hw >= x + 7 || ex + hw < x - 7) return;
    for (int a = A_BEAM0, row = 0; a <= A_BEAM0 + 7; ++a) {
        int s = b1_find(a, FIRST_SLOT);
        if (s < 0) continue;
        int yv = (int16_t)(en1_rd(7, 0xC824u + (unsigned)row) | en1_rd(7, 0xC829u + (unsigned)row) << 8);
        int xv = en1_rd(7, 0xC82Eu + (unsigned)row);
        ++row;
        xv = (xv & 0x0F) << 8 | (xv & 0xF0);
        if (s == o->slot) {
            o->right = !o->right; o->phase &= ~F1_ONESHOT; o->vx = xv; o->vy = -yv;
        } else {
            W(O_FLAGS + s, R(O_FLAGS + s) ^ 0x40); W(O_PHASE + s, R(O_PHASE + s) & ~F1_ONESHOT);
            en_set_speed(s, xv, -yv);
        }
    }
    W(O_VX + 8, R(O_VX + 8) | SCATTERED);
}

/* thunder_beam_shots 7:EC0B: records 7-11, x speed 1.50; 1 = a slot was missing */
static int beam(Obj *o)
{
    for (int rec = 7; rec < 12; ++rec) {
        int s = b1_spawn(o, rec, px(o->x), R(O_Y + 8), o->right);
        if (s < 0) return 1;
        W(O_VX + s, 0x01); W(O_VXSUB + s, 0x50);
        o->aux = (o->aux + 1) & 0xFF;
    }
    return 0;
}
/* elecman_fire_thunder: returns boss_walk_tick's landed flag */
static int fire_thunder(Obj *o, B1 *b)
{
    if (!b1_ctl_on(o, b) && !beam(o)) { b->seq++; mm6_music_mm1_sfx(0x1E); }
    return b1_walk_tick(o, b) & EN1_LANDED;
}
/* boss_fire_pose: anim $49 fresh, anim_ctrl $1F, -> next; boss_walk_tick */
static int fire_pose(Obj *o, B1 *b)
{
    b1_anim(o, b, A_FIRE, 1, 1);
    b->seq++;
    return b1_walk_tick(o, b) & EN1_LANDED;
}

static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    B1 b;
    b1_load(o, &b, k_anims);
    if (!b.seq) { b.seq = 5; b.anim = A_IDLE; b.ctl = 0; b.dir = 0; b.pat = 0; o->timer = 0; o->aux = 0; o->vy = 0; }
    int it = R(0x0640);
    if (it >= 0x1F) {                                         /* elecman_hit_react */
        if (b.anim != A_FLINCH) {                             /* boss_anim_hop */
            b1_anim(o, &b, A_FLINCH, 1, 0);
            b1_update_facing(o, &b);                          /* boss_turn_hop */
            b.dir = !b.dir;
            o->vy = -0x140; b.spd = 0x120;
            b.ctl = 0;
            b.seq = 5;
        }
        b1_walk_tick(o, &b);
    } else switch (b.seq) {
    case 5: {                                                 /* elecman_guard */
        if (b.anim != A_GUARD) { b1_anim(o, &b, A_GUARD, 1, 0); b.spd = 0x200; }
        int target = en1_rd(7, 0xE550u + (unsigned)b.pat);
        if (b1_face_x(o, b1_px(o->x), target) < 3) b.seq++;
        b1_face_x(o, b1_px(o->x), target);                    /* boss_update_facing (toward the position) */
        b.dir = o->right;
        if ((b1_walk(o, &b) & EN1_WALL) || new_b()) b.seq = 9;
        break;
    }
    case 6:                                                   /* boss_halt_fire */
        b.spd = 0;
        fire_pose(o, &b);
        break;
    case 7:
        fire_thunder(o, &b);
        break;
    case 8:                                                   /* elecman_pattern_step */
        b1_walk_tick(o, &b);
        if (o->aux) break;
        b.pat = (b.pat + 1) & 3;
        b.seq = 5;
        break;
    case 9:                                                   /* elecman_leap */
        b1_anim(o, &b, A_LEAP, 1, 0);
        o->vy = -0x400; b.spd = 0x1E0;
        b1_update_facing(o, &b);
        if (!(en1_rng() & 3)) b.dir = !b.dir;
        b.seq++;
        break;
    case 10:                                                  /* boss_air_counter */
        if (b1_walk_tick(o, &b) & EN1_LANDED) { b.seq = 5; break; }
        if (new_b()) b.seq++;
        break;
    case 11:                                                  /* elecman_air_pose */
        if (fire_pose(o, &b)) b.spd = 0;
        break;
    case 12:                                                  /* elecman_air_thunder */
        if (fire_thunder(o, &b)) b.spd = 0;
        break;
    case 13:                                                  /* elecman_air_land */
        if (!o->aux) b.seq = 5;
        if (b1_walk_tick(o, &b) & EN1_LANDED) b.spd = 0;
        break;
    default:
        b.seq = 5;
        break;
    }
    o->cls = (uint8_t)(0x10 | (o->kd->contact > 15 ? 15 : o->kd->contact));
    b1_show(o, &b);
    b1_save(o, &b, k_anims, NANIMS);
}

static void ai(Obj *o)
{
    if (o->slot == 8 && !(o->phase & P1_MARK)) body(o);
    else if (b1_proj(o, react)) scatter(o);
}

AiFn mm6_boss1_elec(uint8_t type)
{
    return type == 0x84 ? ai : NULL;
}
