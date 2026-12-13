/* [E4] AI of Mega Man 4's castle-only enemies (crossover 55-62: Cossack 1-4, Wily 1-4), the types S4's
 * mm6_boss4x_stub.c stood in for: $13 $43 $78 $B5 $B9 $C7 $CA $CE $28 (H4's mm6_set4.c has $5D).
 * Ported from MM4's behaviour code (bank $3A / $3B, the addresses below); every table is read from the
 * player's MM4 PRG at run time (en_mm4()), nothing is copied.
 *
 *   $13 (C1 screens 1-4, C4 $16)  walker, 3A:$91DF / $921E: every 9th frame one step of a pose script
 *        (the anim phase = the pose, held: ent_var3 kept 0); per-pose y / x deltas $9397 / $937F (right)
 *        / $9367 (left), shape $934F; wall probe h$0C/$0D, floor-ahead probes h$08-$0B (three points,
 *        the first solid one = the footing, $9364 its walk pose), turns ($17) at walls and ledges.
 *   $43 (W2 screen 8)  Eddie, standing variant (3B:$A2CD): the player within 32 px -> sub $59, its phase
 *        4 tosses a $44 item ($A3C5[$E7 = $E5 + $E7]: 12 px above, 1.00 px/f forward, 4.00 up, gravity
 *        v$0E, wall h$18), phase 7 -> sub $58 for 80 frames -> sub $6D, rises accelerating $40/256 a frame.
 *   $78 (C3 1-5, C4 4 / $0D)  crawler, 3B:$AF35: circles blocks at its spawn speed ($84DF/$84E6[$844F
 *        [code]]): top (move down v$2A, slide), edge (press h$30/$31, slide vertically), underside (move up
 *        v$2B, slide), turning with dir ^ $0F and a 2 px nudge.
 *   $B5 (C2 7-8, $0E)  blinking blocks, 3B:$B977: solid platforms; sub $84 / $86 hold 90 frames, then run
 *        phases 1-8 (5 / 9 frames), $85 / $87 two phases, the sub steps $84 -> $85 -> $86 -> $87; while the
 *        sub's $B96C entry is a shape, a player overlapping its contact box takes $8413[$B5].
 *   $B9 (C2 3, C4 $10-$11, W2 $0F)  critter hatch, 3B:$B7C5: every 180 frames, with fewer than three $BA
 *        out, opens (sub $10) and drops a $BA 16 px below (hp 1, 1.00 px/f, lifetime 300 frames: then the
 *        $80 sub $62 puff): falls (v$08), one hop of 2.00, faces the player, sub $0F, walks (h$14).
 *   $C7 / $CA (C1 $0F, C2 1 / $0D)  ladder jaws, 3B:$BA92: every 30 frames head toward the player's y on
 *        its ladder (probe v$36 / v$34 + 1 going up: $CC/256 px/f while it reads ladder $20 / $40 and y is
 *        in [8, $E8), else turn) for $BB66[n & 3] frames, then the bite (sub $32 / $31, 10 phases of
 *        3, phase 6 held 60 frames), 4 px toward the ladder at its start, back at its end ($BB6A).
 *   $CE (C1 $0D, C3 7)  flier spawner, 3B:$B8C4 (inert, not drawn): every 556 frames a $BE at the camera's
 *        left edge + 8, the player's y: 0.50 px/f right, 0.50 up / down, the vertical leg turning every 30
 *        frames by $B973.
 *        (The same routine as $BD's, which mm6_enemies4_skull.c's generator runs on C1 / C2: $CE is its own
 *        type, so it is ported here; the odd / even type picks the side.)
 *   $28 (C2 $0D, C4 2 / 6 / $0E / $15)  Drill Bomb block (3B:$8824, no behaviour): solid, hp 0, only
 *        MM4's Drill Bomb (and other games' weapons) breaks it; see dblock.
 * MM4's anim counters (sub, phase, ent_var3) are kept per object and stepped after the AI as MM4's renderer
 * does (fixed $DCB7), so the frame shown is MM4's. Damage: MM4's rules through en_take_hits (children with
 * their own MM4 type's tables); hit boxes from the shape (contact half box [2 (W - 8), 2 (H - 12)] as S4's
 * kinds); deaths: MM6's explosion and drop roll, as the Robot Master stages' MM4 enemies.
 * State: the object's own fields (phase / timer / aux / vx / vy), no C statics. QA: MM6_E4_TRACE=1. */
#include "mm6_enemies_ai.h"
#include "mm6_enemies4x.h"
#include "mm6_crossover.h"
#include "mm6_crossover4.h"
#include "cyc_mod.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- MM4 ROM ------------------------------------------------------------------------------------ */
static const uint8_t *M4(void) { return en_mm4(); }
static uint8_t prg(unsigned bank, unsigned a) { const uint8_t *m = M4(); return m ? m[bank * 0x2000u + (a & 0x1FFFu)] : 0; }
static uint8_t fx(unsigned a) { return prg(a >= 0xE000 ? 0x3Fu : 0x3Eu, a); }
static uint8_t b3a(unsigned a) { return prg(0x3A, a); }        /* bank $3A at $8000 */
static uint8_t b3b(unsigned a) { return prg(0x3B, a); }        /* bank $3B at $A000 */
static uint8_t b38(unsigned a) { return prg(0x38, a); }

static int s_trace = -1;
static int tracing(void) { if (s_trace < 0) s_trace = getenv("MM6_E4_TRACE") != NULL; return s_trace; }
/* the pose shown; traced as MM4's frame log has it ([e4t] type slot x,y anim phase) to compare */
static void hold(Obj *o, int id, int ph)
{
    en_anim_hold(o, id, ph);
    if (tracing()) fprintf(stderr, "[e4t] %02X s%X %04X,%02X a%02X p%02X\n", o->kd->type, o->slot, (unsigned)(o->x >> 8) & 0xFFFF, (unsigned)(o->y >> 8) & 0xFF, id, ph);
}

/* ---- MM4 anim counters (fixed $DC67 / $DCB7) ------------------------------------------------------ */
static int anim_desc(int type, int sub, int *last, int *dur)
{
    unsigned bank = fx(0xDFFAu + (unsigned)type);
    if (!sub || bank < 1 || bank >= 0x40) return 0;
    unsigned lo = 0xBE00u + (unsigned)sub, hi = 0xBF00u + (unsigned)sub;
    unsigned p = prg(bank, lo) | prg(bank, hi) << 8;
    if (p < 0x8000 || p >= 0xC000) return 0;
    unsigned b = p >= 0xA000 ? bank : bank - 1;
    *last = prg(b, p) & 0x7F; *dur = prg(p + 1 >= 0xA000 ? bank : bank - 1, p + 1);
    return 1;
}
/* one renderer step: var3 counts to the duration, then the phase steps (wrapping after the last) */
static void anim_step(int type, int sub, uint8_t *ph, uint8_t *v3)
{
    int last, dur;
    if (!anim_desc(type, sub, &last, &dur)) return;
    int v = *v3 & 0x7F;
    ++*v3;
    if (v != dur) return;
    *v3 &= 0x80;
    int p = *ph & 0x7F;
    ++*ph;
    if (p == last) *ph = 0;
}

/* ---- MM4 terrain probes (fixed $D2FC vertical / $D428 horizontal) ------------------------------- */
static int coll_at(const Obj *o, int x, int y)                  /* MM4 collision type (high nibble) */
{
    int c = en4_coll(o->stage, x, y), on = 0;
    if (c < 0 || (mm6_crossover_cell_at(o->stage, x, y, 0, &on) >= 0 && on)) return en_solid(en_tile(o->stage, x, y)) ? 0x10 : 0;
    return (c & 0x0F) << 4;
}
typedef struct { int flags, max, py, px, pt[8], n; } Probe;
static void probe_tab(unsigned lo, unsigned hi, int n, int *off, int pts[8], int *np)
{
    unsigned p = fx(lo + (unsigned)n) | fx(hi + (unsigned)n) << 8;
    int c = fx(p) + 1;
    if (c > 8) c = 8;
    *off = (int8_t)fx(p + 1);
    pts[0] = (int8_t)fx(p + 2);
    for (int i = 1; i < c; ++i) pts[i] = pts[i - 1] + (int8_t)fx(p + 2 + (unsigned)i);
    *np = c;
}
static int vprobe(const Obj *o, int n, Probe *r)
{
    int off, xs[8], c;
    probe_tab(0xD69E, 0xD6DE, n, &off, xs, &c);
    memset(r, 0, sizeof *r);
    int y = px(o->y) + off;
    r->py = y; r->n = c;
    if (y < 0 || y >= 0xF0) return 0;                            /* off the screen: nothing (L_D337) */
    for (int i = 0; i < c; ++i) {
        int t = coll_at(o, px(o->x) + xs[i], y);
        r->pt[i] = t; r->flags |= t; if (t > r->max) r->max = t;
    }
    return r->flags;
}
static int hprobe(const Obj *o, int n, Probe *r)
{
    int off, ys[8], c;
    probe_tab(0xD808, 0xD848, n, &off, ys, &c);
    memset(r, 0, sizeof *r);
    int x = px(o->x) + off;
    r->px = x; r->n = c;
    for (int i = 0; i < c; ++i) {
        int y = px(o->y) + ys[i];
        if (y < 0) y = 0;
        if (y > 0xEF) y = 0xEF;
        int t = coll_at(o, x, y);
        r->pt[i] = t; r->flags |= t; if (t > r->max) r->max = t;
    }
    return r->flags;
}
/* MM4 speeds are magnitudes (8.8); y + = down here */
static int move_down(Obj *o, int vy, int n)                     /* entity_move_down ($F088), not the player */
{
    Probe r;
    o->y += vy;
    if (!(vprobe(o, n, &r) & 0x10)) return 0;
    o->y -= (int32_t)(r.py & 15) << 8;                           /* L_D9E7 */
    return 1;
}
static int move_up(Obj *o, int vy, int n)                       /* entity_move_up ($F0C1) */
{
    Probe r;
    o->y -= vy;
    if (!(vprobe(o, n, &r) & 0x10)) return 0;
    o->y += (int32_t)(16 - (r.py & 15)) << 8;                    /* entity_align_to_tile */
    return 1;
}
static int horiz(Obj *o, int dir, int vx, int n)               /* entity_horiz_dispatch ($F3ED) */
{
    Probe r;
    if (!(dir & 3)) return 0;
    if (dir & 1) {
        o->right = 1; o->x += vx;
        if (!(hprobe(o, n, &r) & 0x10)) return 0;
        o->x -= (int32_t)(r.px & 15) << 8;                       /* $D99F */
        return 1;
    }
    o->right = 0; o->x -= vx;
    if (!(hprobe(o, n + 1, &r) & 0x10)) return 0;
    o->x += (int32_t)(16 - (r.px & 15)) << 8;                    /* L_D9B7 */
    return 1;
}
static int vert(Obj *o, int dir, int vy, int n, Probe *r)       /* entity_vert_dispatch ($F400), r = its probe */
{
    memset(r, 0, sizeof *r);
    if (!(dir & 0x0C)) return 0;
    if (dir & 4) {
        o->y += vy;
        if (!(vprobe(o, n, r) & 0x10)) return 0;
        o->y -= (int32_t)(r->py & 15) << 8;
        return 1;
    }
    o->y -= vy;
    if (!(vprobe(o, n + 1, r) & 0x10)) return 0;
    o->y += (int32_t)(16 - (r->py & 15)) << 8;
    return 1;
}
static void facing_move(Obj *o, int dir, int vx)                /* entity_facing_dispatch ($F413): raw */
{
    if (!(dir & 3)) return;
    if (dir & 1) { o->right = 1; o->x += vx; } else { o->right = 0; o->x -= vx; }
}
static void vert_raw(Obj *o, int dir, int vy)                  /* entity_vert_dispatch_raw ($F434) */
{
    if (!(dir & 0x0C)) return;
    if (dir & 4) o->y += vy; else o->y -= vy;
}
/* entity_player_collide ($F0F8) for an enemy: yv = MM4 yvel (+ = up, 8.8); 1 landed (falling: ladder tops
 * count above their middle; rising: a ceiling stops it, 0) */
static int gravity_move(Obj *o, int *yv, int n)
{
    Probe r;
    int v = (int16_t)*yv;
    int falling = v < 0;
    o->y -= v;
    v -= 0x40;
    if (v < 0 && v < -0x700) v = -0x700;
    if (falling) {
        vprobe(o, n, &r);
        int solid = (r.flags & 0x10) || (r.max == 0x40 && (r.py & 15) < 8);
        *yv = v;
        if (!solid) return 0;
        o->y -= (int32_t)(r.py & 15) << 8;
        *yv = -0x100;                                            /* entity_stop_y: FF.00 */
        return 1;
    }
    vprobe(o, n + 1, &r);
    *yv = v;
    if (r.flags & 0x10) { o->y += (int32_t)(16 - (r.py & 15)) << 8; *yv = -0x100; }
    return 0;
}

/* ---- helpers ------------------------------------------------------------------------------------- */
static int xdist(const Obj *o) { int x, y; en_player_pos(&x, &y); (void)y; return abs(x - px(o->x)) & 0xFF; }   /* $F6E6 */
static int set_facing(const Obj *o) { int x, y; en_player_pos(&x, &y); (void)y; return px(o->x) < x ? 1 : 2; }   /* $F4DC */
static int hitbox_of(int shape)
{
    int w = fx(0xF9F4u + (unsigned)(shape & 0x3F)), h = fx(0xF9B4u + (unsigned)(shape & 0x3F));
    int hw = 2 * (w - 8), hh = 2 * (h - 12);
    return en_hitbox(hw < 8 ? 8 : hw, hh < 8 ? 8 : hh);
}
/* class from an MM4 shape: bit 7 contact, bit 6 shootable (else shots bounce: MM4's tink) */
static uint8_t cls_of(int shape, int type, int dmg)
{
    int contact = (shape & 0x80) ? prg(0x3A, 0x8413u + (unsigned)type) & 0x0F : 0;
    return (uint8_t)(((shape & 0x40) && dmg ? 0x10 : 0x60) | contact);
}
/* the damage step with MM4 type t's tables (a child spawned as its parent's kind) */
static int hits_as(Obj *o, int t, int hp)
{
    if (o->kd->type == t) return en_take_hits(o);
    Mm2Kind k = *o->kd;
    const Mm2Kind *keep = o->kd;
    k.type = (uint8_t)t; k.buster = prg(0x20, 0xB700u + (unsigned)t); k.hp = (uint8_t)hp;
    o->kd = &k;
    int r = en_take_hits(o);
    o->kd = keep;
    return r;
}
/* the list entry this object came from (its MM4 spawn code), -1 if none */
static int spawn_code(const Obj *o)
{
    if (!mm6_en4x_ready(o->stage)) return -1;
    const M4Layout *L = mm6x4_layout(mm6x_mm4_stage(o->stage));
    int x = px(o->x), y = px(o->y), page = x >> 8;
    if (!L || page < 0 || page >= L->pages) return -1;
    const Mm2Stage *g = mm6_en4x_stage(o->stage);
    for (unsigned i = 0; i < g->nobj; ++i) {
        const Mm2Obj *m = mm6_en4x_obj(o->stage, i);
        if (m->type == o->kd->type && m->screen == (uint8_t)L->screen[page] && m->x == (x & 255) && m->y == y) return mm6_en4x_code(o->stage, i);
    }
    return -1;
}
static int child(Obj *o, int x, int y, int right, int phase)
{
    int s = en_spawn(o->stage, o->kd->type, x, y, right);
    if (s >= 0) W(O_PHASE + s, phase);
    return s;
}
/* bytes packed in the 16-bit speed fields of objects that keep no speed there */
#define LO(v) ((v) & 0xFF)
#define HI(v) (((v) >> 8) & 0xFF)
#define PACK(h, l) ((int)(((h) & 0xFF) << 8 | ((l) & 0xFF)))
#define INIT 0x80                      /* set on the spawn frame, which MM4 only draws (the spawn engine runs
                                          after the behaviours, fixed $C76x): the AI starts the next frame */
#define CHILD 0xC1                     /* a child's phase: (phase & 0xC3) == CHILD, its own bits 2-5 */
#define IS_CHILD(p) (((p) & 0xC3) == CHILD)

/* ---- $13 walker (3A:$91DF / $921E) ------------------------------------------------------------------
 * phase: INIT | $40 walking (PC $921E) | footing (0-2); timer = ent_angle (the 9-frame tick); aux = pose
 * (the anim phase; sub $13 held); right = dir bit 0 (MM4 keeps hflip = dir there). */
#define W13_WALK 0x40
static int w13_dir(const Obj *o) { return o->right ? 1 : 2; }
static void w13_step(Obj *o, int pose)                          /* L_931A */
{
    o->y += (int32_t)(int8_t)b3a(0x9397u + (unsigned)pose) << 8;
    o->x += (int32_t)(int8_t)b3a((o->right ? 0x937Fu : 0x9367u) + (unsigned)pose) << 8;
}
/* L_92C7: wall ahead or no floor ahead -> turn (pose $17); the footing = the first solid floor probe;
 * pose = $9364[footing]; returns the pose before that */
static int w13_probe(Obj *o, int ledge)
{
    Probe r;
    int y = -1;
    if (!(hprobe(o, 0x0C | (o->right ? 0 : 1), &r) & 0x10)) {
        hprobe(o, ledge, &r);
        for (int i = 0; i < 3 && y < 0; ++i) if (r.pt[i] & 0x10) y = i;
    }
    if (y < 0) { o->right ^= 1; o->aux = 0x17; y = 0; }
    o->phase = (o->phase & ~3) | y;
    int old = o->aux;
    o->aux = b3a(0x9364u + (unsigned)y);
    return old;
}
static void walker(Obj *o)
{
    int shape = b3a(0x934Fu + (unsigned)o->aux);                 /* L_92BD: the pose the frame starts with */
    if (!(o->phase & INIT)) { o->phase = INIT; o->timer = 0; o->aux = 0; o->right = set_facing(o) == 1; shape = b38(0x829F + 2); goto show; }
    int ft = o->phase & 3;
    int t = o->timer;
    o->timer = (t + 1) & 0xFF;
    if (t == 8) {
        o->timer = 0;
        if (!(o->phase & W13_WALK)) {                           /* $91DF */
            w13_probe(o, 8 | (o->right ? 0 : 1));
            w13_step(o, (o->phase & 3) ? 0 : 0x12);
            o->phase |= W13_WALK;
        } else {                                                /* $921E */
            int pose = o->aux, y = -1;
            if (pose == 0x0A) y = 8;
            else if (pose == 0x05 || pose == 0x0F) y = 0x0A;
            if (y >= 0) {                                       /* L_9269 */
                int old = ft;
                int st = w13_probe(o, y + (o->right ? 0 : 1));
                int nf = o->phase & 3;
                if (nf == old) {
                    if (nf == 1) o->aux = 0;
                    w13_step(o, st);
                } else if (!nf) w13_step(o, old == 1 ? 0x16 : 0x11);
                else if (!old) { o->aux = 0x11; w13_step(o, 0x14); }
                else if (old == 1) w13_step(o, 0x10);
                else { o->aux = 0x11; w13_step(o, 0x13); }
            } else if (pose == 0x11) {                          /* L_9256 */
                o->aux = b3a(0x9364u + (unsigned)ft);
                w13_step(o, o->aux == 6 ? 6 : 0x15);
            } else { w13_step(o, pose); o->aux = (pose + 1) & 0xFF; }
        }
    }
    (void)w13_dir;
show:
    o->cls = cls_of(shape, 0x13, 1);
    o->hitbox = (uint8_t)hitbox_of(shape);
    hold(o, 0x13, o->aux);
    if (o->cls >> 4 == 1) en_take_hits(o); else W(O_INBOX + o->slot, 0);
    if (tracing()) fprintf(stderr, "[e4] $13 s%X %04X,%02X pose %02X ft %d t %d r %d\n", o->slot, px(o->x), px(o->y), o->aux, o->phase & 3, o->timer, o->right);
}

/* ---- $43 Eddie, standing (3B:$A2CD) + $44 item (3B:$A3D5) --------------------------------------------
 * phase: INIT | state (0 stand $58, 1 rear $59, 2 wait $58, 3 fly $6D); aux = anim phase; vx = var3 |
 * hp << 8 (the wait); vy = MM4 yvel (fly). Item: CHILD, aux = its sub, timer = anim frames, vx / vy. */
enum { ED_STAND, ED_REAR, ED_WAIT, ED_FLY };
#define ED_ITEM CHILD
static const uint8_t k_ed_sub[4] = {0x58, 0x59, 0x58, 0x6D};
static void become_mm6_item(Obj *o, int t)                       /* as mm6_enemies4_ring.c */
{
    size_t n = 0;
    uint8_t *p = cyc_mod_prg_data_rw(&n);
    if (!p || n < 0x7E000) { o->fate = 2; return; }
    int s = o->slot;
    W(O_TYPE + s, t);
    W(O_CONT_LO + s, p[0x742C9 + t]); W(O_CONT_HI + s, p[0x743C9 + t]);
    W(O_BANK + s, p[0x744C9 + t]); W(O_SPRBANK + s, p[0x745C9 + (t >> 4)]);
    W(O_INDEX + s, 0xFF); W(O_INBOX + s, 0);
    o->cls = 0; o->hitbox = 0; o->phase = o->timer = o->aux = 0; o->vx = o->vy = 0;
    o->hidden = 1; o->right = 0; o->fs = -1; o->hp = 0;
}
static void eddie_item(Obj *o)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    en_anim(o, o->aux, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    if (tracing()) fprintf(stderr, "[e4t] 44 s%X %04X,%02X a%02X p00\n", o->slot, px(o->x) & 0xFFFF, px(o->y) & 0xFF, o->aux);
    int t = o->aux == 0x1A ? 0x39 : o->aux == 0x1C ? 0x4A : o->aux == 0x1E ? 0x37 : 0x1D;   /* MM6's large life / weapon, 1-UP, E-tank */
    int x, y; en_player_pos(&x, &y);
    if (abs(x - px(o->x)) < 16 && abs(y - px(o->y)) < 20) { become_mm6_item(o, t); return; }   /* shape 0 */
    int yv = o->vy, dir = o->right ? 1 : 2;
    if (gravity_move(o, &yv, 0x0E)) { become_mm6_item(o, t); return; }   /* landed: an item lying there */
    o->vy = yv;
    if (o->vx && horiz(o, dir, o->vx, 0x18)) o->vx = 0;           /* a wall: dir 0 */
    o->right = dir & 1;
}
static void eddie(Obj *o)
{
    if (IS_CHILD(o->phase)) { eddie_item(o); return; }
    int first = !(o->phase & INIT);
    if (first) { o->phase = INIT | ED_STAND; o->aux = 0; o->vx = 0; o->vy = 0; o->right = 0; o->timer = (uint8_t)set_facing(o); }
    int st = o->phase & 7, dir = o->timer;                        /* timer = ent_dir */
    uint8_t ph = (uint8_t)o->aux, v3 = (uint8_t)LO(o->vx), hp = (uint8_t)HI(o->vx);
    if (first) { }
    else if (st == ED_STAND || st == ED_REAR) {
        o->right = dir & 1;                                      /* entity_facing_to_flags */
        if (st == ED_STAND) {
            if (xdist(o) < 0x20) { st = ED_REAR; ph = 0; v3 = 0; }
        } else if (ph == 4) {                                    /* the toss */
            ph = 5; v3 = 0;
            int s = child(o, px(o->x), px(o->y) - 12, dir & 1, ED_ITEM);
            if (s >= 0) {
                en_set_speed(s, 0x100, 0x400);                   /* MM4: xvel 1.00 along dir, yvel 4.00 up */
                W(O_AUX + s, b3b(0xA3C5u + (en_rng4_mix(1, 3, 3) & 15)));   /* $E7 = $E5 + $E7 */
                W(O_TIMER + s, 0);
                if (s > o->slot) en_run_now(s);                  /* MM4's ascending loop runs it this frame */
            }
        } else if (ph == 7) { st = ED_WAIT; hp = 80; o->vy = 0; ph = 0; v3 = 0; }
    } else if (hp) {                                             /* $A378 */
        if (!--hp) { o->timer = 8; st = ED_FLY; ph = 0; v3 = 0; }
    } else {
        if (ph == 4) v3 = 0;
        o->vy = (o->vy + 0x40) & 0xFFFF;
        o->y -= o->vy;
        if (px(o->y) < 0) { o->fate = 2; return; }
    }
    anim_step(0x43, k_ed_sub[st], &ph, &v3);
    o->phase = INIT | st; o->aux = ph; o->vx = PACK(hp, v3);
    hold(o, k_ed_sub[st], ph);
    o->cls = 0;                                                  /* shape 0: shots pass */
    W(O_INBOX + o->slot, 0);
}

/* ---- $78 crawler (3B:$AF35) ---------------------------------------------------------------------------
 * phase: INIT | PC (0 top $AF57, 1 edge $AF79, 2 underside $AFC9); aux = ent_dir; timer = anim phase << 4 |
 * var3; vx = its x speed (the spawn's), the y speed 1.4C (= x speed index 5's). */
enum { CR_TOP, CR_EDGE, CR_UNDER };
static void crawler(Obj *o)
{
    if (!(o->phase & INIT)) {
        int code = spawn_code(o), vi = code >= 0 ? b38(0x844Fu + (unsigned)code) : 5;
        int fl = code >= 0 ? b38(0x817Fu + (unsigned)code) : 0;
        o->vx = b38(0x84DFu + (unsigned)vi) | b38(0x84E6u + (unsigned)vi) << 8;
        o->aux = ((fl & 0x40) ? 1 : 2) | 8;
        o->right = (fl & 0x40) != 0;
        o->phase = INIT | CR_TOP; o->timer = 0;
        goto show;
    }
    const int vy = 0x14C;
    int dir = o->aux, pc = o->phase & 3;
    if (pc == CR_TOP) {
        if (move_down(o, vy, 0x2A)) { facing_move(o, dir, o->vx); goto done; }
        dir ^= 0x0F; pc = CR_EDGE; o->y += 2 << 8;
    }
    if (pc == CR_EDGE) {
        if (horiz(o, dir, o->vx, 0x30)) { vert_raw(o, dir, vy); goto done; }
        o->x += (dir & 1 ? 2 : -2) << 8;
        if (dir & 8) { pc = CR_TOP; goto done; }
        pc = CR_UNDER;
    }
    if (move_up(o, vy, 0x2B)) facing_move(o, dir, o->vx);      /* $AFC9 */
    else { dir ^= 0x0F; o->y -= 2 << 8; pc = CR_EDGE; }
done:
    o->aux = dir; o->phase = INIT | pc;
show:;
    uint8_t ph = (uint8_t)(o->timer >> 4), v3 = (uint8_t)(o->timer & 15);
    anim_step(0x78, 0xAB, &ph, &v3);
    o->timer = (ph & 15) << 4 | (v3 & 15);
    hold(o, 0xAB, ph);
    o->cls = cls_of(0xCE, 0x78, 0);
    o->hitbox = (uint8_t)hitbox_of(0xCE);
    en_take_hits(o);
    if (tracing()) fprintf(stderr, "[e4] $78 s%X %04X.%02X,%02X.%02X dir %X pc %d\n", o->slot, px(o->x), o->x & 255, px(o->y), o->y & 255, o->aux, o->phase & 3);
}

/* ---- $B5 blinking blocks (3B:$B977) ---------------------------------------------------------------------
 * phase: INIT | PC << 2 (0 $B977, 1 $B9B1) | sub & 3 (sub = $84 + that); aux = anim phase; timer = ent_hp
 * (the 90 frames); vx = var3. The hurt touch: a one-frame contact child at the player (CHILD). */
#define BL_HURT CHILD
static void blocks(Obj *o)
{
    if (IS_CHILD(o->phase)) {
        if (o->timer++) { o->fate = 2; return; }
        o->hidden = 1; W(O_INBOX + o->slot, 0);
        return;
    }
    if (!(o->phase & INIT)) {
        int code = spawn_code(o);
        o->phase = INIT | ((code >= 0 ? b38(0x832Fu + (unsigned)code) : 0x84) & 3);
        o->aux = 0; o->timer = 0; o->vx = 0;
        o->phase |= 0x20;                                        /* the spawn frame */
    }
    int pc = (o->phase >> 2) & 1, sub = 0x84 | (o->phase & 3);
    uint8_t ph = (uint8_t)o->aux, v3 = (uint8_t)o->vx, hp = (uint8_t)o->timer;
    if (o->phase & 0x20) { }
    else if (!pc) {
        if (!ph) {
            if (!hp) hp = 0x5A;
            v3 = 0;
            if (!--hp) ++ph;
        } else if (ph == 8) { sub = 0x84 | ((sub + 1) & 3); v3 = 0; ph = 0; pc = 1; }
    } else if (ph) { pc = 0; sub = 0x84 | ((sub + 1) & 3); ph = 0; v3 = 0; }
    /* $B9CD: the sub's touch shape */
    int shape = (o->phase & 0x20) ? 0 : b3b(0xB96Cu + (unsigned)sub);
    if (shape) {                                                 /* (MM6 keeps its own hurt / invulnerable rules) */
        int x, y; en_player_pos(&x, &y);
        int w = fx(0xF9F4u + (unsigned)(shape & 0x3F)), h = fx(0xF9B4u + (unsigned)(shape & 0x3F));
        if (abs(x - px(o->x)) < w && abs(y - px(o->y)) < h) {
            int s = child(o, x, y, 0, BL_HURT);
            if (s >= 0) { W(O_CLASS + s, 0xD0 | (prg(0x3A, 0x8413u + 0xB5) & 0x0F)); W(O_HITBOX + s, en_hitbox(16, 16)); W(O_TIMER + s, 0); }
        }
    }
    anim_step(0xB5, sub, &ph, &v3);
    o->phase = INIT | pc << 2 | (sub & 3); o->aux = ph; o->vx = v3; o->timer = hp;
    hold(o, sub, ph);
    o->cls = 0x50;                                               /* flags $92: solid (shape 0) */
    o->hitbox = (uint8_t)hitbox_of(0);
    W(O_INBOX + o->slot, 0);
    if (tracing()) fprintf(stderr, "[e4] $B5 s%X %04X,%02X sub %02X ph %d v3 %d hp %d\n", o->slot, px(o->x), px(o->y), sub, ph, v3, hp);
}

/* ---- $B9 critter hatch (3B:$B7C5) + $BA critter (3B:$B860) + puff ($80 sub $62) ---------------------------
 * hatch: phase INIT; aux = anim phase; vx = var3; timer = ent_hp (180). Critter: CHILD | PC << 2 (0 $B860,
 * 1 $B892) | hop flag << 4 (ent_hp) | dir left << 5; vx = lifetime (var5:var6); vy = MM4 yvel; aux / timer
 * anim. Puff: PUFF, aux = anim phase, timer = var3. */
#define CR_KID CHILD
#define PUFF 0xC2
static int count_kids(const Obj *o)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && IS_CHILD(R(O_PHASE + s))) ++n;
    return n;
}
static void puff(Obj *o)
{
    uint8_t ph = (uint8_t)o->aux, v3 = (uint8_t)o->timer;
    o->cls = 0; W(O_INBOX + o->slot, 0);
    if (ph >= 5) { o->fate = 2; return; }                         /* record 0: MM4's renderer deletes it */
    hold(o, 0x62, ph);
    anim_step(0x80, 0x62, &ph, &v3);
    o->aux = ph; o->timer = v3;
}
static void critter(Obj *o)
{
    int pc = (o->phase >> 2) & 1, hop = (o->phase >> 4) & 1, dir = (o->phase & 0x20) ? 2 : 1;
    int life = o->vx & 0xFFFF, yv = (int16_t)o->vy;
    uint8_t ph = (uint8_t)o->aux, v3 = (uint8_t)o->timer;
    int sub = pc ? 0x0F : 0x0E, gone = 0;
    if (!pc) {                                                   /* $B860 */
        if (--life < 0) gone = 1;
        else if (gravity_move(o, &yv, 0x08)) {
            if (!hop) { yv = 0x200; hop = 1; }
            else { dir = set_facing(o); o->right = dir & 1; pc = 1; sub = 0x0F; ph = 0; v3 = 0; }
        }
    } else {                                                     /* $B892 */
        if (gravity_move(o, &yv, 0x08) && horiz(o, dir, 0x100, 0x14)) { dir ^= 3; o->right ^= 1; }
        if (--life < 0) gone = 1;
    }
    if (gone) { o->phase = PUFF; o->aux = 0; o->timer = 0; o->vx = o->vy = 0; puff(o); return; }
    anim_step(0xBA, sub, &ph, &v3);
    o->phase = CR_KID | pc << 2 | hop << 4 | (dir & 2 ? 0x20 : 0);
    o->vx = life & 0xFFFF; o->vy = yv & 0xFFFF; o->aux = ph; o->timer = v3;
    hold(o, sub, ph);
    o->cls = cls_of(0xC0, 0xBA, 1);
    o->hitbox = (uint8_t)hitbox_of(0xC0);
    if (o->hp <= 0 || o->hp > 1) o->hp = 1;
    hits_as(o, 0xBA, 1);
}
static void hatch(Obj *o)
{
    if (o->phase == PUFF) { puff(o); return; }
    if (IS_CHILD(o->phase)) { critter(o); return; }
    int first = !(o->phase & INIT);
    if (first) { o->phase = INIT; o->aux = 0; o->vx = 0; o->timer = 0; }
    uint8_t ph = (uint8_t)o->aux, v3 = (uint8_t)o->vx, hp = (uint8_t)o->timer;
    if (first) { }
    else if (!ph) {
        v3 = 0;
        if (!hp || !--hp) {
            if (count_kids(o) >= 3) hp = 180;
            else {
                ++ph;
                int s = child(o, px(o->x), px(o->y) + 16, o->right, CR_KID | (o->right ? 0 : 0x20));
                if (s >= 0) { en_set_speed(s, 300, 0); W(O_AUX + s, 0); W(O_TIMER + s, 0); W(O_HP + s, 1); if (s > o->slot) en_run_now(s); }
            }
        }
    } else if (!v3 && ph == 3) { ph = 0; v3 = 0; hp = 180; }
    anim_step(0xB9, 0x10, &ph, &v3);
    o->aux = ph; o->vx = v3; o->timer = hp;
    hold(o, 0x10, ph);
    o->cls = cls_of(0xDA, 0xB9, 1);
    o->hitbox = (uint8_t)hitbox_of(0xDA);
    en_take_hits(o);
}

/* ---- $C7 / $CA ladder jaws (3B:$BA92) ------------------------------------------------------------------
 * phase: INIT | PC << 4 (0 wait $BA92, 1 climb $BAD9, 2 bite $BB20) | var6 & 3; timer = ent_hp / var5 (never
 * both in use); aux = anim phase; vx = var3 | dir << 8. */
static void jaws(Obj *o)
{
    int first = !(o->phase & INIT);
    if (first) { o->phase = INIT | 0x30; o->timer = 0; o->aux = 0; o->vx = 0; o->right = 0; }
    int t = o->kd->type, sub = t == 0xC7 ? 0x32 : 0x31;
    int pc = (o->phase >> 4) & 3, n6 = o->phase & 3;
    if (first) pc = 3;                                           /* (no AI on the spawn frame) */
    uint8_t ph = (uint8_t)o->aux, v3 = (uint8_t)LO(o->vx), dir = (uint8_t)HI(o->vx), tm = (uint8_t)o->timer;
    /* $BB6A: the bite's start indexes it by the type's bit 0 (the BNE after LDA ent_type skips the sub load),
     * its end by the sub's: in (+4 / -4), then out */
    int in = (int8_t)b3b(0xBB6Au + (unsigned)(t & 1)), out = (int8_t)b3b(0xBB6Au + (unsigned)(sub & 1));
    if (pc == 0) {                                               /* $BA92 */
        v3 = 0;
        if (!tm) tm = 0x1E;
        if (!--tm) {
            int x, y; en_player_pos(&x, &y);
            dir = px(o->y) >= y ? 8 : 4;
            n6 = (n6 + 1) & 3;
            tm = b3b(0xBB66u + (unsigned)n6);
            pc = 1;
        }
    }
    if (pc == 1 && tm) {                                         /* $BAD9 (the same frame it starts) */
        Probe r;
        v3 = 0;
        vert(o, dir, 0xCC, 0x34 + ((t & 1) << 1), &r);
        int f = r.flags, y = px(o->y);
        if (!((f == 0x20 || f == 0x40) && y >= 8 && y < 0xE8)) dir ^= 0x0C;
        if (!--tm) { pc = 2; ++ph; o->x += in << 8; }
    } else if (pc == 2) {                                        /* $BB20 */
        int go = 1;
        if (tm) { v3 = 0; if (--tm) go = 0; else ++ph; }
        if (go) {
            if (ph == 6) tm = 60;
            else if (ph == 9) { pc = 0; ph = 0; v3 = 0; o->x += out << 8; }
        }
    }
    anim_step(t, sub, &ph, &v3);
    if (pc == 3) pc = 0;
    o->phase = INIT | pc << 4 | n6; o->aux = ph; o->vx = PACK(dir, v3); o->timer = tm;
    hold(o, sub, ph);
    o->cls = cls_of(0xF4, t, 0);
    o->hitbox = (uint8_t)hitbox_of(0xF4);
    en_take_hits(o);
    if (tracing()) fprintf(stderr, "[e4] $%02X s%X %04X,%02X pc %d ph %d tm %d dir %X\n", t, o->slot, px(o->x), px(o->y), pc, ph, tm, dir);
}

/* ---- $CE flier spawner (3B:$B8C4) + $BE flier (3B:$B94E) --------------------------------------------------
 * spawner: phase INIT, vx = ent_hp:var5 (16-bit count-down), hidden (flags $94: inert). Flier: CHILD |
 * (var5 & 3) << 3; aux = ent_dir; timer = ent_hp (30); vx = anim phase << 8 | var3. */
#define FLIER CHILD
static void flier(Obj *o)
{
    int dir = o->aux, n5 = (o->phase >> 3) & 3;
    uint8_t ph = (uint8_t)HI(o->vx), v3 = (uint8_t)LO(o->vx), tm = (uint8_t)o->timer;
    facing_move(o, dir, 0x80);
    vert_raw(o, dir, 0x80);
    if (!--tm) { n5 = (n5 + 1) & 3; dir = (dir & 3) | b3b(0xB973u + (unsigned)n5); tm = 30; }
    anim_step(0xBE, 0x1C, &ph, &v3);
    o->phase = FLIER | n5 << 3; o->aux = dir; o->timer = tm; o->vx = PACK(ph, v3);
    hold(o, 0xF0, ph);                                   /* $BE's sub $1C, renamed (e4x_anim_id) */
    o->cls = cls_of(0xD1, 0xBE, 1);
    o->hitbox = (uint8_t)hitbox_of(0xD1);
    if (o->hp <= 0 || o->hp > 1) o->hp = 1;
    hits_as(o, 0xBE, 1);
}
static void spawner(Obj *o)
{
    if (IS_CHILD(o->phase)) { flier(o); return; }
    o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
    if (!(o->phase & INIT)) { o->phase = INIT; o->vx = 0; return; }
    int c = (o->vx & 0xFFFF) - 1;
    if (c >= 0) { o->vx = c; return; }
    o->vx = 0x022C;
    int x, y; en_player_pos(&x, &y);
    int odd = o->kd->type & 1;
    int s = child(o, CAM_X + (odd ? 0xF8 : 8), y, !odd, FLIER);
    if (s >= 0) { W(O_AUX + s, odd ? 0x0A : 0x09); W(O_TIMER + s, 30); en_set_speed(s, 0, 0); W(O_HP + s, 1); if (s > o->slot) en_run_now(s); }
}

/* ---- $28 Drill Bomb block (3B:$8824: no behaviour) ----------------------------------------------------------
 * C2 $0D, C4 2 / 6 / $0E / $15: a solid block (flags $92, shape $55: 16 x 32) that only MM4's Drill Bomb
 * hurts (its damage tables: 1, hp 0) and other games' weapons by their own damage, as MM4 enemies on the
 * Robot Master stages. MM6 has no solid-and-shootable class, so the block is a platform (class 5) and a
 * hidden contact-free shootable child at its place (class 1, 2 px smaller) takes the hits; the block goes
 * when the child is gone. Block: phase INIT, aux = the child's slot. Child: CHILD, aux = the block's slot.
 * (MM4 tinks a 0-damage shot; MM6's class 1 takes it in.) */
static void dblock(Obj *o)
{
    int box = hitbox_of(0x55);
    if (IS_CHILD(o->phase)) {
        int b = o->aux;
        o->hidden = 1;
        if (R(O_TYPE + b) != R(O_TYPE + o->slot) || (R(O_PHASE + b) & 0xC3) != INIT || R(O_AUX + b) != o->slot) { o->fate = 2; return; }
        o->x = (int32_t)(R(O_XPAGE + b) << 16 | R(O_X + b) << 8); o->y = (int32_t)R(O_Y + b) << 8;
        o->cls = 0x10;                                             /* shootable, contact 0 */
        o->hitbox = (uint8_t)en_hitbox(12, 28);
        if (o->hp < 0 || o->hp > 1) o->hp = 0;
        Mm2Kind k = *o->kd;                                        /* S4's set-piece kind has hp $7F (immune) */
        const Mm2Kind *keep = o->kd;
        k.hp = 0; o->kd = &k;
        en_take_hits(o);
        o->kd = keep;
        if (tracing() && o->fate) fprintf(stderr, "[e4] $28 s%X broken (fate %d)\n", o->slot, o->fate);
        return;
    }
    if (!(o->phase & INIT)) {
        o->phase = INIT; o->aux = 0xFF;
        int s = child(o, px(o->x), px(o->y), 0, CHILD);
        if (s >= 0) { o->aux = (uint8_t)s; W(O_AUX + s, o->slot); W(O_HP + s, 0); W(O_CLASS + s, 0x10); W(O_HITBOX + s, en_hitbox(12, 28)); }
    } else {
        int c = o->aux;
        if (c > LAST_SLOT || R(O_TYPE + c) != R(O_TYPE + o->slot) || !IS_CHILD(R(O_PHASE + c)) || R(O_AUX + c) != o->slot) { o->fate = 2; return; }
    }
    hold(o, 0x21, 0);
    o->cls = 0x50;
    o->hitbox = (uint8_t)box;
    W(O_INBOX + o->slot, 0);
}

/* ---- lookup, anims ------------------------------------------------------------------------------------- */
AiFn mm6_ai4x_enemies(uint8_t t);
AiFn mm6_ai4x_enemies(uint8_t t)
{
    switch (t) {
    case 0x13: return walker;
    case 0x43: return eddie;
    case 0x78: return crawler;
    case 0xB5: return blocks;
    case 0xB9: return hatch;
    case 0xC7: case 0xCA: return jaws;
    case 0xCE: return spawner;
    case 0x28: return dblock;
    default: return NULL;
    }
}
/* the anims these kinds show besides their spawn anim (mm6_boss4x_stub.c's dispatcher) */
int b4w_e4_anims(int type, uint8_t *types, uint8_t *subs, int cap);
int b4w_e4_anims(int type, uint8_t *types, uint8_t *subs, int cap)
{
    static const uint8_t k[][3] = {
        {0x43, 0x43, 0x59}, {0x43, 0x43, 0x6D}, {0x43, 0x44, 0x1A}, {0x43, 0x44, 0x1C}, {0x43, 0x44, 0x1E}, {0x43, 0x44, 0x1F},
        {0xB5, 0xB5, 0x84}, {0xB5, 0xB5, 0x85}, {0xB5, 0xB5, 0x86}, {0xB5, 0xB5, 0x87},
        {0xB9, 0xBA, 0x0E}, {0xB9, 0xBA, 0x0F}, {0xB9, 0x80, 0x62},
        {0xCE, 0xBE, 0x1C},
    };
    int n = 0;
    for (unsigned i = 0; i < sizeof k / sizeof k[0] && n < cap; ++i)
        if (k[i][0] == type) { types[n] = k[i][1]; subs[n] = k[i][2]; ++n; }
    return n;
}
/* anim ids: $BE's sub $1C next to its spawner's own $1C */
int e4x_anim_id(int kind, int type, int sub);
int e4x_anim_id(int kind, int type, int sub) { return kind == 0xCE && type == 0xBE && sub == 0x1C ? 0xF0 : sub; }
/* phases decoded: MM4's AIs step these past the descriptor's own count (the bytes after it are the
 * following descriptor's: $13's poses $12-$17, $B5 sub $86's phases 1-8) */
int e4x_anim_n(int type, int sub, int n);
int e4x_anim_n(int type, int sub, int n)
{
    if (type == 0x13 && sub == 0x13) return 24;
    if (type == 0xB5 && sub == 0x86) return 9;
    return n;
}
