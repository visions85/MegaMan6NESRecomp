/* Mega Man 5's Gyro Man in MM6 (crossover stage 27; see mm6_enemies_ai.h, MM5 section,
 * and tools/crossover/mm5/MM5_BOSSES.md section 3). Body: MM5 type $6E, one kind holding
 * every anim of the fight by MM5 sub-type ($12 stand, $13 throw, $14 / $15 / $16 take-off
 * and flight, $18 gyro blade, $17 dust puff, $0D the intro pose). The reference is
 * mm6_boss5_charge.c.
 *
 * 06:A455 (MM5's code; aux = frames since the sub-type was set = MM5's anim phase / tick):
 * - IDLE (sub $12): face the player; t ($0468, here timer) frames of wait (30 after a
 *   landing); then $E4 = $E7 - $E4 (stored); & 1 == 0 -> THROW, else FLY.
 * - THROW (sub $13, 5 frames a phase, faces the player): phase 1 tick 4 a gyro blade
 *   (x -28 / +28 by facing, y - 6, 3.00 px/f); phase 6 tick 4 sub $12; then waits until
 *   the blade is gone -> IDLE.
 * - FLY: sub $14 until tick 10, sub $15 for 20 frames, sub $16 rising at 3.00 px/f (E780,
 *   ceiling probe $1D: y - 16, x 0); its 8th frame a dust puff ($6D sub $17) at his place.
 *   Blocked (the screen's top: MM5's probe reads the row above the room as a ceiling) -> a
 *   blade from above (4.00 px/f); once it is gone x = the player's x clamped to 32-224,
 *   yvel FF.00 and E7B7 probe $1C (foot +16) down -> sub $12, t = 30, IDLE.
 * - Blade (thrown, 06:A5D3): EA65 3.00 px/f until it passes the player's x, then 20
 *   frames still and 3.00 px/f down (player below) or up. Blade from above (06:A620): down
 *   at 4.00 px/f to the player's y, 20 frames still, faces the player, 4.00 px/f across.
 *   Shape $91: contact 6, not shootable: tables 0, shots pass; Water Wave / Star Crash
 *   ($80) delete it (wiped5 / class5);
 *   no terrain, deleted off screen. Priority: 06:A595 spawns both blades behind the BG ($0528
 *   bit 4 = MM6's O_FLAGS bit 5, kept by the framework); the thrown one clears it when it
 *   turns down (06:A5F6) and stays in front; the one from above stays behind all its life.
 * - Dust puff (1C:8A63 = RTS): anim $17 until its end frames, no contact.
 * Body shape $C8 throughout: contact 5, shootable, [20, 20]. */
#include "mm6_enemies_ai.h"
#include "mm6_enemies5_shots.h"
#include "mm6_weapons.h"
#include <stddef.h>
#include <stdlib.h>

enum { G_IDLE, G_THROW, G_THROW_WAIT, G_TAKEOFF, G_SPIN, G_RISE, G_OVER, G_DROP };
enum { BLADE = 0x81, BLADE_TURN = 0x82, BLADE_GO = 0x83,       /* thrown: across, still, up / down */
       DROP = 0x84, DROP_STILL = 0x85, DROP_GO = 0x86,          /* from above: down, still, across */
       DUST = 0x87 };
#define CONTACT 5

static int tick_len(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }
static int count(const Obj *o, int lo, int hi)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) >= lo && R(O_PHASE + s) <= hi) ++n;
    return n;
}

static int off_screen(const Obj *o)
{
    int sx = px(o->x) - CAM_X, y = px(o->y);
    return sx < -16 || sx > 271 || y < -16 || y >= 0xF8;
}

/* ---- children -------------------------------------------------------------- */
static void dust(Obj *o)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    int n = en_anim_frames(o, 0x17), d = tick_len(o, 0x17);
    if (o->timer >= (n > 2 ? n - 2 : n) * d) { o->fate = 2; return; }   /* the two end frames: deleted */
    en_anim(o, 0x17, o->timer++, 0);
}
static void blade(Obj *o)
{
    int pxp, pyp;
    int t5 = o->phase >= DROP ? 0x80 : 0x6F;
    if (wiped5(o, t5) || off_screen(o)) { o->fate = 2; return; }
    class5(o, t5, 6);                                     /* shape $91: contact 6, not shootable */
    o->hitbox = (uint8_t)en_hitbox(16, 8);
    en_anim(o, 0x18, o->aux++, 1);
    o->aux &= 0xFF;
    en_player_pos(&pxp, &pyp);
    int sp = o->phase >= DROP ? 0x400 : 0x300;
    switch (o->phase) {
    case BLADE: {                                         /* 06:A5D3: EA65, then past the player's x? */
        o->x += o->right ? sp : -sp;
        int x = px(o->x);
        if (o->right ? x < pxp : x >= pxp) break;
        o->vy = px(o->y) >= pyp ? -sp : sp;               /* up (dir 8) / down (dir 4) */
        if (o->vy > 0) W(O_FLAGS + o->slot, R(O_FLAGS + o->slot) & ~0x20);   /* 06:A5F6: down -> in front */
        o->phase = BLADE_TURN; o->timer = 20;
    }   /* fall through */
    case BLADE_TURN:
        if (o->timer) { if (--o->timer == 0) o->phase = BLADE_GO; break; }
        o->phase = BLADE_GO;
        /* fall through */
    case BLADE_GO:
        o->y += o->vy;                                    /* EA86 */
        break;
    case DROP:                                            /* 06:A620: E92A down to the player's y */
        o->y += sp;
        if (px(o->y) < pyp) break;
        o->phase = DROP_STILL; o->timer = 20;
        /* fall through */
    case DROP_STILL:
        if (--o->timer > 0) break;
        en_face_player(o);
        o->phase = DROP_GO;
        /* fall through */
    case DROP_GO:
        o->x += o->right ? sp : -sp;                      /* EA65 */
        break;
    }
}
static void throw_blade(Obj *o, int role)                 /* 06:A595 */
{
    int s = en_spawn(o->stage, o->kd->type, px(o->x) + (o->right ? 28 : -28), px(o->y) - 6, o->right);
    if (s >= 0) { W(O_PHASE + s, role); W(O_FLAGS + s, R(O_FLAGS + s) | 0x20); }   /* 06:A5B6: behind the BG */
}

/* ---- the body ----------------------------------------------------------------- */
static void set(Obj *o, int ph) { o->phase = ph; o->aux = 0; }
static void body(Obj *o)
{
    if (en_boss_hits(o) == 2) return;
    o->cls = 0x10 | CONTACT;                              /* shape $C8: contact 5, shootable */
    o->hitbox = (uint8_t)en_hitbox(20, 20);
    switch (o->phase) {
    case G_IDLE:                                          /* 06:A455 */
        en_face_player(o);
        en_anim_hold(o, 0x12, 0);
        o->vx = o->vy = 0;
        if (o->timer) { o->timer--; break; }
        {
            uint8_t e4 = (uint8_t)(en_rng4(3) - en_rng4(0));   /* $E7 - $E4 (carry set) */
            W(EN_RNG4_E4, e4);
            if (e4 & 1) { set(o, G_TAKEOFF); goto takeoff; }
            set(o, G_THROW);
        }
        /* fall through */
    case G_THROW: {                                       /* A493, sub $13 */
        int d = tick_len(o, 0x13), t = o->aux++;
        en_face_player(o);
        en_anim(o, 0x13, t, 0);
        if (t % d == 4 && t / d == 1) throw_blade(o, BLADE);
        if (t % d == 4 && t / d == 6) { set(o, G_THROW_WAIT); en_anim_hold(o, 0x12, 0); }
        break;
    }
    case G_THROW_WAIT:                                    /* sub $12: wait for no blade */
        en_face_player(o);
        en_anim_hold(o, 0x12, 0);
        if (!count(o, BLADE, BLADE_GO)) set(o, G_IDLE);
        break;
    case G_TAKEOFF:                                       /* A4CF, sub $14 until tick 10 */
    takeoff:
        en_anim(o, 0x14, o->aux, 0);
        if (o->aux++ != 10) break;
        set(o, G_SPIN); o->timer = 20;
        /* fall through */
    case G_SPIN:                                          /* A4E7, sub $15 */
        en_anim(o, 0x15, o->aux++, 1);
        if (--o->timer > 0) break;
        set(o, G_RISE); o->timer = 8;
        o->vy = -0x300;                                   /* yvel 3.00 up */
        /* fall through */
    case G_RISE: {                                        /* A50A, sub $16 */
        en_face_player(o);
        en_anim(o, 0x16, o->aux++, 1);
        if (o->timer && --o->timer == 0) {               /* the dust puff (EAA4: at his place) */
            int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), o->right);
            if (s >= 0) W(O_PHASE + s, DUST);
        }
        o->y += o->vy;                                    /* E780: E94A up, ceiling probe $1D */
        int hy = px(o->y) - 16, c = en4_coll(o->stage, px(o->x), hy);
        if (hy >= 0 && !(c >= 0 && (c & 1))) break;
        o->y = (int32_t)((hy < 0 ? 0 : (hy & ~15) + 16) + 16) << 8;   /* EEDD: against the ceiling */
        o->vy = 0;
        o->phase = G_OVER;
        throw_blade(o, DROP);
        break;
    }
    case G_OVER: {                                        /* A54D: wait for no blade */
        en_anim(o, 0x16, o->aux++, 1);
        if (count(o, DROP, DROP_GO)) break;
        int x, y; en_player_pos(&x, &y); (void)y;
        x &= 0xFF;
        if (x < 0x20) x = 0x20; else if (x > 0xE0) x = 0xE0;
        o->x = (int32_t)((px(o->x) & ~0xFF) + x) << 8;
        o->vy = 0x100;                                    /* EA1E: yvel FF.00 */
        o->phase = G_DROP;
    }   /* fall through */
    case G_DROP: {                                        /* A579: E7B7 probe $1C */
        static const int8_t k_x0[1] = {0};
        en_anim(o, 0x16, o->aux++, 1);
        if (en_fall4(o, 16, -16, k_x0, 1) == 1) {
            o->vy = 0;
            set(o, G_IDLE); o->timer = 30;
            en_anim_hold(o, 0x12, 0);
        }
        break;
    }
    default:
        set(o, G_IDLE);
    }
    o->aux &= 0xFF;
}

static void ai(Obj *o)
{
    if (o->slot == 8) { body(o); return; }
    if (o->phase == DUST) dust(o);
    else if (o->phase >= BLADE && o->phase <= DROP_GO) blade(o);
    else o->fate = 2;
}

AiFn mm6_boss5_gyro(uint8_t mm5)
{
    return mm5 == 0x6E ? ai : NULL;
}
