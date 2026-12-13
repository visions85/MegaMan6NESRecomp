/* Mega Man 1 enemies of Fire Man's stage (crossover stage 35, MM1 stage 3): AIs by
 * MM1 type, and the stage tick. Framework and conventions: mm6_enemies_ai.h (MM1
 * section); template: the Met in mm6_enemies1_guts.c; shared types (bullets, Killer Bomb,
 * Screw Bombers, Gabyoall): mm6_enemies1_common.c; the flame pillars $0F: mm6_gimmick1.c;
 * the long beam $0C: mm6_enemies1_elec.c. The BG palette cycler $32 (fixed $F3BD, Fire's
 * lava) is mm6_crossover1.c's frame hook (no object: its kind gets no AI, so no slot). */
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mm6_crossover1.h"

/* the E2 helpers (mm6_enemies1_elec.c) */
int mm6e2_anim_draw(Obj *o, int f);
int mm6e2_multi_spawner(Obj *o);
int mm6e2_spawn_listed(int stage, int type, int x, int y);

/* MM1 screen of the MM6 page under world px x (MM6 page = an MM1 screen, mm6x1_layout) */
static int screen1(const Obj *o, int x)
{
    const M4Layout *L = mm6x1_layout(mm6x_mm1_stage(o->stage));   /* [S1] 0-9 */
    int page = x >> 8;
    return L && page >= 0 && page < L->pages ? L->screen[page] : -1;
}

/* ---- $0E track fireball (05:$B4E6 ai_track_platform) -------------------------------- */
/* Flags $52 (contact 3, not shootable, facing right, gravity on). A path of legs: the leg
 * (anim_ctrl, here timer) indexes the waypoints 05:$B592. Even legs fall (gravity, anim
 * slots 0-2) until y passes the waypoint, then snap to it, turn round and run at 3.0 px/f
 * (row $60, gravity off, slots 3-5) until x passes the next one, then snap and drop (row
 * $68: 3.0 down, gravity on). Leg 4 waits for y $FF: below y $D8 it re-enters at y 4, x
 * 05:$B599[screen - $0A], row $2C (4.0 down), leg 0. On screen $0A it is held at leg 6 (it
 * only falls at x $D0). Screen $0B's multi-spawner record (F:$DB80): four, cam+$B0, y 4,
 * $1F frames apart. phase = anim_frame; aux bit4 = gravity OFF (MM1 flags bit4 clear);
 * aux bit5 = the spawner. */
enum { FB_NOGRAV = 0x10 };
static void ai_fireball(Obj *o)
{
    if (mm6e2_multi_spawner(o)) return;
    int x = px(o->x), scr = screen1(o, x), f = o->phase;
    if (scr == 0x0A) o->timer = 6;
    unsigned wp = 0xB592u + (unsigned)(o->timer & 0xFF);
    if (o->timer & 1) {                                       /* horizontal leg */
        if (!f) f = 0x30;
        int w = en1_rd(5, wp), xs = x & 0xFF;
        if (o->right ? w < xs : w >= xs) {                   /* passed the waypoint x: drop */
            o->x = (int32_t)((x & ~0xFF) | w) << 8 | (o->x & 0xFF);
            f = 0;
            o->aux &= ~FB_NOGRAV;
            en1_row(o, 0x68);
            o->timer = (o->timer + 1) & 0xFF;
        }
    } else {                                                  /* vertical leg */
        if (f == 0x30) f = 0;
        int w = en1_rd(5, wp);
        if (w < px(o->y)) {                                   /* passed the waypoint y: run */
            o->y = (int32_t)w << 8 | (o->y & 0xFF);
            f = 0x30;
            o->right = !o->right;
            o->aux |= FB_NOGRAV;
            en1_row(o, 0x60);
            o->timer = (o->timer + 1) & 0xFF;
        }
    }
    if (px(o->y) >= 0xD8 && scr >= 0x0A) {                   /* fell off: re-enter at the top */
        int nx = en1_rd(5, 0xB599u + (unsigned)(scr - 0x0A));
        o->x = (int32_t)((px(o->x) & ~0xFF) | nx) << 8 | (o->x & 0xFF);
        o->y = 4 << 8 | (o->y & 0xFF);
        o->timer = 0;
        en1_row(o, 0x2C);
    }
    W(O_INBOX + o->slot, 0);
    o->cls = (uint8_t)(0xD0 | (o->kd->contact & 0x0F));
    en1_motion(o, (o->aux & FB_NOGRAV) ? 0 : EN1_F_GRAVITY, 0, 0);
    if (o->fate) return;
    o->phase = mm6e2_anim_draw(o, f);
}

/* ---- $18 nozzle flame (05:$B6AF ai_timed_pickup, flags $02) ------------------------- */
/* A still flame on the nozzles of screen 5: contact 3, shots pass, its anim loops. */
static void ai_flame(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    o->cls = (uint8_t)(0xD0 | (o->kd->contact & 0x0F));
    en1_motion(o, 0, 0, 0);
    if (o->fate) return;
    o->aux = mm6e2_anim_draw(o, o->aux);
}

/* ---- $31 Changkey (05:$BB3F ai_dripper) --------------------------------------------- */
/* The placed one (screens 2, 7-$0A, $0E at y $E0) starts hidden with ctrl (timer) $18: at
 * ctrl $18 and $10 a child rises from it (row $1C, 4.0 up, ctrl 0: motion only, contact 2,
 * shots pass, gone at the top); at ctrl 8 it shows itself (contact only) and rises too; at
 * y < 7 it parks hidden at y 4 (ctrl $83) and counts up to $FE (123 frames); then three
 * shootable children (flags $06, random facing from the rng's bits) drift down from the
 * top at cam + $D2 / $A8 / $7E with row $74 (0.9375 down, 0.34 sideways), and the hidden
 * parent falls with them; at y $DC it parks at y $E0 with ctrl $1B and starts again.
 * phase: bit0 = a child (motion only), bit1 = shootable, bit2 = shown; aux = anim frame. */
enum { CK_CHILD = 1, CK_SHOOT = 2, CK_SHOWN = 4 };
static int changkey_child(Obj *o, int x, int right, int row, int shoot)
{
    int k = en_spawn(o->stage, 0x31, x, px(o->y), right);
    if (k < 0) return -1;
    int yv, xv;
    en1_row_raw(row, &yv, &xv);
    en_set_speed(k, xv, -yv);
    W(O_PHASE + k, CK_CHILD | (shoot ? CK_SHOOT : 0) | CK_SHOWN);
    return k;
}
static void ai_changkey(Obj *o)
{
    if (o->phase & CK_CHILD) {
        int shoot = (o->phase & CK_SHOOT) != 0;
        o->cls = (uint8_t)((shoot ? 0x10 : 0xD0) | (o->kd->contact & 0x0F));
        if (!shoot) W(O_INBOX + o->slot, 0);
        else if (en_take_hits(o) == 2) return;
        en1_motion(o, 0, 0, 0);
        if (o->fate) return;
        o->aux = mm6e2_anim_draw(o, o->aux);
        return;
    }
    int c = o->timer & 0xFF, move = 1;
    if (o->vy > 0) {                                          /* drip_fall: the hidden fall */
        if (px(o->y) >= 0xDC) { o->y = 0xE0 << 8; o->vx = o->vy = 0; o->timer = 0x1B; }
    } else if (c == 0xFF) {                                   /* dripper_rise */
        if (px(o->y) < 7) { o->vx = o->vy = 0; o->y = 4 << 8; o->phase &= ~CK_SHOWN; o->timer = 0x83; }
    } else if (c >= 0x83) {
        if (c == 0xFE) {                                      /* dripper_rank */
            o->vx = 0; o->vy = 0xF0;
            int r = en1_rng();
            for (int i = 2; i >= 0; --i, r >>= 1)
                if (changkey_child(o, CAM_X + en1_rd(5, 0xBBE6u + (unsigned)i), r & 1, 0x74, 1) < 0) break;
            move = 0;                                         /* MM1 returns without motion_tick */
        } else o->timer = c + 1;
    } else if (c == 8) {                                      /* shows itself and rises */
        o->phase |= CK_SHOWN;
        en1_row(o, 0x1C);
        o->timer = 0xFF;
    } else if (c) {
        if (!(c & 7)) changkey_child(o, px(o->x), o->right, 0x1C, 0);
        o->timer = (c - 1) & 0xFF;
    }
    W(O_INBOX + o->slot, 0);
    o->hidden = !(o->phase & CK_SHOWN);
    o->cls = o->hidden ? 0 : (uint8_t)(0xD0 | (o->kd->contact & 0x0F));
    if (move) en1_motion(o, 0, 0, 0);
    if (o->fate) return;
    o->aux = mm6e2_anim_draw(o, o->aux);
}

AiFn mm6_ai1_elec(uint8_t mm1);

AiFn mm6_ai1_fire(uint8_t mm1)
{
    switch (mm1) {
    case 0x0C: return mm6_ai1_elec(0x0C);
    case 0x0E: return ai_fireball;
    case 0x18: return ai_flame;
    case 0x31: return ai_changkey;
    default: return NULL;
    }
}

void mm6_tick1_fire(void) {}
