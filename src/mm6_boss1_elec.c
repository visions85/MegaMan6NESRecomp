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
 * Not done: MM1's quirk of the pieces scattering when touched with the Rolling Cutter selected. */
#include "mm6_boss1_shots.h"
#include "cyc_core.h"

static const uint8_t k_anims[] = {0x23, 0x48, 0x49, 0x4B, 0x59};
#define NANIMS ((int)sizeof k_anims)
enum { A_IDLE = 0x23, A_GUARD = 0x48, A_FIRE = 0x49, A_LEAP = 0x4B, A_FLINCH = 0x59, A_BEAM0 = 0x4C };
#define NES_B 0x40                                           /* MM6 new presses ($42): B */

static int new_b(void) { return (R(0x42) & NES_B) != 0; }

/* ---- the floor over the ladder (MM1 boss_door_open_3 F:$D02B, door set 3) --------------
 * MM1 closes it as the fight starts (controller phase 2): sound $24, then one entry of the
 * stage's door list every 6 frames (stage $8F80 + F:$D087[4]: a count, then per entry a packed
 * position (bits 7-5 the 32-px column, bits 4-0 the 8-px row) and a strip (stage $8F40 + 4 x id:
 * four 16x16 groups TL BL TR BR, group g = tiles 4g..4g+3; attribute byte $8F70 + id)); the floor
 * cells are solid from the start (override record 18). Here a helper object (phase $C0, timer =
 * frames since the start) draws the entries from the body's first frame and keeps them drawn. */
#define ELEC_STAGE 4
static void door_entry(int i, int page)
{
    unsigned off = en1_rd(7, 0xD087u + ELEC_STAGE), at = 0x8F80u + off + 1u + 2u * (unsigned)i;
    int pos = en1_rd(ELEC_STAGE, at), id = en1_rd(ELEC_STAGE, at + 1);
    int attr = en1_rd(ELEC_STAGE, 0x8F70u + (unsigned)id);
    int x0 = page * 256 + (pos >> 5) * 32, y0 = (pos & 0x1F) * 8;
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    for (int q = 0; q < 4; ++q) {
        int qx = q >> 1, qy = q & 1, g = en1_rd(ELEC_STAGE, 0x8F40u + 4u * (unsigned)id + (unsigned)q) * 4;
        uint8_t t[4] = {(uint8_t)g, (uint8_t)(g + 2), (uint8_t)(g + 1), (uint8_t)(g + 3)};
        int x = x0 + qx * 16, y = y0 + qy * 16, dp = page - R(0x57);
        if (ci && len >= 0x800 && dp >= 0 && dp <= 1) {      /* already drawn: nothing to do */
            size_t a = (size_t)((R(0xFA) + dp) & 1) * 0x400u + (size_t)(y >> 3) * 32u + (size_t)((x & 255) >> 3);
            if (ci[a] == t[0] && ci[a + 1] == t[1] && ci[a + 32] == t[2] && ci[a + 33] == t[3]) continue;
        }
        en_put_cell(x, y, t, (attr >> (qx * 2 + qy * 4)) & 3);
    }
}
static void door(Obj *o)
{
    o->cls = 0; o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    if (!b1_body_alive()) { o->fate = 2; return; }
    int n = en1_rd(ELEC_STAGE, 0x8F80u + en1_rd(7, 0xD087u + ELEC_STAGE)), t = o->timer, page = px(o->x) >> 8;
    if (t == 0) mm6_music_mm1_sfx(0x24);
    for (int i = 0; i < n && i * 6 <= t; ++i) door_entry(i, page);
    if (t < 255) o->timer = t + 1;
}
static void door_start(const Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != 8 && b1_is_boss_kind(s) && R(O_PHASE + s) == P1_HELPER) return;
    int s = en_spawn(o->stage, o->kd->type, px(o->x) & ~0xFF, 0, 0);
    if (s >= 0) { W(O_PHASE + s, P1_HELPER); W(O_TIMER + s, 0); }
}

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
    if (!b.seq) { b.seq = 5; b.anim = A_IDLE; b.ctl = 0; b.dir = 0; b.pat = 0; o->timer = 0; o->aux = 0; o->vy = 0; door_start(o); }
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
    else if (o->phase == P1_HELPER) door(o);
    else b1_proj(o, react);
}

AiFn mm6_boss1_elec(uint8_t type)
{
    return type == 0x84 ? ai : NULL;
}
