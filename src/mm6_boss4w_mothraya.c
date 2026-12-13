/* [K4a] Mega Man 4's Cossack 1 boss, type $87 "Mothraya" [?] (MM4 stage $08 screen $12), on the MM4
 * fortress-boss base (mm6_boss4w.h). Research: tools/crossover/mm4/MM4_ENDGAME_BOSSES.md 2.1; MM4
 * disassembly bank3D.asm $B148-$B65C (behaviour), bank3B.asm $A29F (the $8F shards).
 *
 * Objects (the room's spawn list): $87 the core (MM4 slot $17; here moved to slot 8 for the bar), $88 the
 * spike ($16, behind the BG) and $89 the body plate ($15: the goggles sprite + the big body contact
 * box). Children are spawned as $87 and told apart by O_PHASE (R_*): the aimed orb $8A, the slam's
 * explosion ($3B sub $62) and four shards ($8F subs $4C-$4F).
 * The core (slot 8, run last in MM6's descending object loop) drives everything, as MM4's $17 does: it
 * writes the parts' x / y / class / hidden straight into object RAM after their own (inert) AIs ran, so
 * the draw pass (3E:D1D4, after the loop) shows them where MM4 has them this frame.
 *
 * RAM (MM4 field -> MM6): core phase = MM4 behaviour PC (S_*), timer = entity_tick (the intro), aux =
 * ent_dir, vx / vy bytes = the breakable bitmap $0696 / $0697 / $0698 / $0699 (kept through the death:
 * the collision rule reads it); spike O_PHASE = leg timer (ent_hp; the fade level in the intro),
 * O_TIMER = leg phase (var6), O_AUX = turn pause (var5), O_HP = attack-check timer (ent_angle),
 * O_XSUB = shot timer (var1), O_YSUB = slam timer (var2); plate O_PHASE = slam target x ($0510),
 * O_TIMER = rest height ($04F8), O_AUX = column ($03D6) | strip ($03BE), O_HP = mask index ($047E).
 *
 * The body: BG art in the room's own MM4 screen $12 (stage $08: rows 2-7; MM4 redraws its neighbour
 * nametable with the blank screen $14 so its x scroll shows nothing beside it), drawn on the split layer (mm6_layer4.h) 6 tile rows down
 * (so MM4's 240-line wrap of scroll_y never happens); the layer's top part scrolls to x = $80 - x,
 * y = $6C - y + 48 (MM4 L_B2EE / L_B319), and from line 160 the stage's rows (MM4 IRQ mode 3).
 * Collision: MM4 makes a broken block passable through the bitmap (fixed $D5DA); here the layer's probe
 * rule (mm6x4_layer_probe) answers "air" for those cells while the layer is shown (the whole fight and
 * the death), and the cells are stamped with MM4's damaged-block tiles ($B5EB) via en_put_cell.
 * Tables are read from the MM4 ROM at run time (bank $3D: A_* below). */
#include "mm6_boss4w.h"
#include "mm6_layer4.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { T_CORE = 0x87, T_SPIKE = 0x88, T_PLATE = 0x89, T_ORB = 0x8A, T_SHARD = 0x8F, T_EXPL = 0x3B };
enum {                                     /* bank $3D */
    A_PAL = 0xB5D2, A_STEP = 0xB5DE, A_PPU = 0xB5E8, A_STRIP = 0xB5EB, A_TX = 0xB60B, A_COL = 0xB60F,
    A_MBASE = 0xB613, A_MIRROR = 0xB617, A_MASK = 0xB621,
    A_DYS = 0xB639, A_DY = 0xB63E, A_DXS = 0xB643, A_DX = 0xB648, A_DDIR = 0xB64D, A_DSUB = 0xB652, A_DTYPE = 0xB657,
};
enum { SP_BANK = 0x29, SP_ADDR = 0xBB28 };  /* section 7's sprite colours (SP2, SP3) */
enum { S_INIT, S_WAIT, S_REDRAW, S_FADE, S_BAR, S_WALK, S_SINK, S_HOLD, S_RISE, S_WIND, S_SHAKE, S_DROP, S_LIFT };
enum { R_ORB = 0x40, R_SHARD = 0x50, R_EXPL = 0x60 };
enum { BODY_SCREEN = 0x12, LAYER_ROWS = 6 };

static uint8_t rd(unsigned a) { return b4w_rd(0x3D, a); }
static int slot_of(int type)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) if (R(O_TYPE + s) && en_slot_kind(s) == type) return s;
    return -1;
}
static int box(int shape)                                  /* MM4 contact box (fixed $F9F4 / $F9B4) -> MM6 hitbox */
{
    int w = 2 * (b4w_rd(0x3F, 0xF9F4u + (unsigned)(shape & 0x3F)) - 8), h = 2 * (b4w_rd(0x3F, 0xF9B4u + (unsigned)(shape & 0x3F)) - 12);
    return en_hitbox(w < 4 ? 4 : w, h < 4 ? 4 : h);
}
static int tracing(void) { return b4w_tracing(); }

/* ---- the parts' fields (written by the core) ---------------------------------------------- */
static int s_spike = -1, s_plate = -1;     /* frame-local slot cache (found again every frame) */
#define SPV(f) R((f) + s_spike)
#define PLV(f) R((f) + s_plate)
#define SPW(f, v) W((f) + s_spike, (v))
#define PLW(f, v) W((f) + s_plate, (v))
enum { LEG = O_PHASE, LPH = O_TIMER, PAUSE = O_AUX, ANG = O_HP, V1 = O_XSUB, V2 = O_YSUB };       /* spike */
enum { TGT = O_PHASE, REST = O_TIMER, COLS = O_AUX, MIDX = O_HP };                               /* plate */
static int bm(const Obj *o, int i) { return i < 2 ? (o->vx >> (8 * i)) & 0xFF : (o->vy >> (8 * (i - 2))) & 0xFF; }
static void bm_set(Obj *o, int i, int v)
{
    if (i < 2) o->vx = (int)(((unsigned)o->vx & ~(0xFFu << (8 * i)) & 0xFFFF) | ((unsigned)v & 0xFF) << (8 * i));
    else o->vy = (int)(((unsigned)o->vy & ~(0xFFu << (8 * (i - 2))) & 0xFFFF) | ((unsigned)v & 0xFF) << (8 * (i - 2)));
}
static int part_x(int s) { return R(O_X + s); }
static int part_y(int s) { return R(O_Y + s); }
static void part_pos(int s, int page, int x, int y)
{
    W(O_XPAGE + s, page); W(O_X + s, x & 0xFF); W(O_YPAGE + s, 0); W(O_Y + s, y & 0xFF);
}
static void part_show(int s, int on, uint8_t cls)
{
    W(O_FLAGS + s, on ? (R(O_FLAGS + s) & ~1) : (R(O_FLAGS + s) | 1));
    W(O_CLASS + s, on ? cls : 0);
}

/* ---- the layer and its collision rule ---------------------------------------------------- */
static int probe(int x, int y)
{
    if (y < 176 || y >= 208) return y;
    int s = -1;
    for (int i = FIRST_SLOT; i <= LAST_SLOT; ++i) if (R(O_TYPE + i) && en_slot_kind(i) == T_CORE && R(O_PHASE + i) >= S_FADE && R(O_PHASE + i) < R_ORB) { s = i; break; }
    if (s < 0) for (int i = FIRST_SLOT; i <= LAST_SLOT; ++i)
        if (R(O_TYPE + i) && en_slot_kind(i) == T_CORE && R(O_PHASE + i) > B4W_PH_DEATH && R(O_PHASE + i) < 0xFF) { s = i; break; }
    if (s < 0 || (x >> 8) != R(O_XPAGE + s)) return y;
    int sx = x & 0xFF, i = (y >> 4) * 2 + (sx >> 7) - 22;
    uint8_t b = i == 0 ? R(O_VXSUB + s) : i == 1 ? R(O_VX + s) : i == 2 ? R(O_VYSUB + s) : R(O_VY + s);
    return (b >> ((sx >> 4) & 7)) & 1 ? -1 : y;
}
static void ask_layer(const Obj *o)
{
    Mm6x4Layer l;
    memset(&l, 0, sizeof l);
    int x = px(o->x) & 0xFF, y = px(o->y) & 0xFF, ly = 0x6C - y + 8 * LAYER_ROWS;
    l.top = 1; l.y = (uint8_t)(ly < 0 ? 0 : ly > 80 ? 80 : ly);
    l.screen = BODY_SCREEN; l.row = LAYER_ROWS;
    l.topx = 1; l.top_x = (uint8_t)(0x80 - x);
    l.nsplit = 1;
    l.split[0].line = 160; l.split[0].layer = 0; l.split[0].y = 160; l.split[0].cam = 1;
    mm6x4_layer(o->stage, &l);
    mm6x4_layer_probe(o->stage, probe);
}

/* ---- palettes ------------------------------------------------------------------------------ */
static void colours(const Obj *o, int level, int white)
{
    uint8_t t[9], c[9], sp[6];
    for (int r = 0; r < 3; ++r) for (int i = 0; i < 3; ++i) t[3 * r + i] = rd(A_PAL + 4u * (unsigned)r + 1u + (unsigned)i);
    b4w_bg_fade(t, level, c);
    if (white) memset(c, 0x20, sizeof c);
    b4w_bg_rows(o->stage, c);
    for (int r = 0; r < 2; ++r) for (int i = 0; i < 3; ++i) sp[3 * r + i] = b4w_rd(SP_BANK, SP_ADDR + 4u * (unsigned)r + 1u + (unsigned)i);
    b4w_spr_rows(sp, white);
}

/* ---- children ------------------------------------------------------------------------------ */
static int spawn(const Obj *o, int role, int x, int y)
{
    int s = en_spawn(o->stage, T_CORE, (px(o->x) & ~0xFF) + (x & 0xFF), y, 0);
    if (s >= 0) { W(O_PHASE + s, role); W(O_TIMER + s, 0); W(O_AUX + s, 0); }
    return s;
}
static void orb(Obj *o, int x, int y)                     /* $B2C6: type $8A sub $32 at the core, 2.00 aimed */
{
    int s = spawn(o, R_ORB, x, y);
    if (s < 0) return;
    int vx, vy;
    b4w_aim((px(o->x) & ~0xFF) + x, y, 0x200, &vx, &vy);
    en_set_speed(s, vx, vy);
}
static void debris(Obj *o)                                /* $B3CF: 5 entities, index 4 down to 0, at y $B0 */
{
    for (int i = 4; i >= 0; --i) {
        int s = spawn(o, i ? R_SHARD | (rd(A_DSUB + (unsigned)i) & 0x0F) : R_EXPL, px(o->x) & 0xFF, 0xB0);
        if (s < 0) break;
        int dir = rd(A_DDIR + (unsigned)i);
        int vx = rd(A_DX + (unsigned)i) << 8 | rd(A_DXS + (unsigned)i), vy = rd(A_DY + (unsigned)i) << 8 | rd(A_DYS + (unsigned)i);
        en_set_speed(s, (dir & 2) ? -vx : vx, -vy);       /* MM4 yvel + = up */
    }
}
static void child(Obj *o)
{
    int role = o->phase & 0xF0;
    if (role == R_ORB) {                                  /* $B5C8: facing + raw vertical move, no terrain */
        uint8_t v = R(O_INBOX + o->slot);                 /* only what MM4's table lets hurt it (Skull Barrier) */
        W(O_INBOX + o->slot, 0);
        if (v && b4w_shot_dmg(T_ORB, v, -1) > 0) { o->fate = 5; return; }
        o->cls = (uint8_t)(0xD0 | (b4w_contact(T_ORB) & 15)); o->hitbox = (uint8_t)box(0x80);
        o->x += o->vx; o->y += o->vy;
        if (o->y < 0 || o->y >= 0xF0 << 8) { o->fate = 2; return; }
        en_anim(o, 0x32, o->timer++, 1);
        return;
    }
    o->cls = 0; W(O_INBOX + o->slot, 0);
    if (role == R_EXPL) {                                 /* type $3B sub $62, in place */
        int n = en_anim_len(o, 0x62);
        if (n <= 0) { o->fate = 5; return; }
        if (o->timer >= n) { o->fate = 2; return; }
        en_anim(o, 0x62, o->timer++, 0);
        return;
    }
    if (role == R_SHARD) {                                /* $8F (3B:$A29F): gravity + floor / ceiling, walls: pop */
        static const int8_t xs[1] = {0}, ys[1] = {0};
        if (en_fall4(o, 4, -4, xs, 1)) { o->fate = 2; return; }
        if (en_walk4(o, 4, ys, 1)) { o->fate = 2; return; }
        o->right = 0;
        en_anim(o, 0x40 | (o->phase & 0x0F), o->timer++, 1);
        return;
    }
    o->fate = 2;
}

/* ---- the slam target (L_B4C4) and the turn toward it (L_B588) ------------------------------- */
static void head_out(Obj *o, int y)                       /* L_B588 */
{
    PLW(MIDX, y);
    int x = px(o->x) & 0xFF, t = PLV(TGT), want = 1;
    if (x == t) return;
    if (x > t) want = 2;
    if (o->aux & want) return;
    o->aux ^= 0x0F;
    int ph = SPV(LPH);
    SPW(LEG, (uint8_t)(rd(A_STEP + (unsigned)ph) - SPV(LEG)));
    SPW(LPH, rd(A_MIRROR + (unsigned)ph));
}
static int mask_hit(const Obj *o, int y, int lower)       /* (bitmap & masks) of the upper / lower pair */
{
    int b0 = lower ? 2 : 0;
    return (bm(o, b0) & rd(A_MASK + (unsigned)y)) | (bm(o, b0 + 1) & rd(A_MASK + 1u + (unsigned)y));
}
static void pick(Obj *o)
{
    int px_, py_; en_player_pos(&px_, &py_);
    int strip = 0, q = (px_ & 0xFF) >> 6, carry = ((px_ & 0xFF) >> 5) & 1;
    PLW(COLS, PLV(COLS) & 0x0F);                          /* default strip 0 */
    if (q == 0 || q == 3) {                               /* $B4E0 / $B567 */
        int y = q ? 0x10 : 0, b0 = q ? 1 : 0;
        if (bm(o, b0) & 0x18) {
            y += 4;
            if (bm(o, b0 + 2) & 0x18) { SPW(V2, 0xFF); return; }   /* both broken: later */
            strip = 0x10;
        }
        PLW(COLS, (q ? 2 : 0) | strip);
        PLW(TGT, q ? 0xBF : 0x41);
        head_out(o, y);
        return;
    }
    int pair = q == 1 ? 0 : 2;                            /* $B50A / $B510: LDA $E4 / ADC $E6 / STA $E6 */
    uint8_t r = (uint8_t)(en_rng4(0) + en_rng4(2) + carry);
    W(EN_RNG4_E6, r);
    int choice = (r & 1) | pair, y = rd(A_MBASE + (unsigned)choice);
    if (mask_hit(o, y, 0)) {
        strip = 0x10; y += 4;
        if (mask_hit(o, y, 1)) { PLW(COLS, PLV(COLS) | 0x10); SPW(V2, 0xFF); return; }
    }
    PLW(TGT, rd(A_TX + (unsigned)choice));
    PLW(COLS, rd(A_COL + (unsigned)choice) | strip);
    head_out(o, y);
}
static void stamp(Obj *o)                                 /* $B41B: the broken column into the NT and the bitmap */
{
    int col = PLV(COLS) & 0x0F, strip = PLV(COLS) & 0x10, y = PLV(MIDX);
    int x0 = (rd(A_PPU + (unsigned)col) & 0x1F) * 8, page = px(o->x) >> 8;
    for (int cy = 0; cy < 2; ++cy)
        for (int cx = 0; cx < 2; ++cx) {
            uint8_t t[4], pal = 0;
            for (int j = 0; j < 4; ++j) {
                int r = 2 * cy + (j >> 1), c = 2 * cx + (j & 1);
                t[j] = rd(A_STRIP + (unsigned)(4 * r + strip + c));
            }
            en4_metatile(o->stage, 0x12, (x0 >> 4) + cx, 11 + cy, NULL, &pal);
            en_put_cell(page * 256 + x0 + 16 * cx, 176 + 16 * cy, t, pal);
        }
    for (int i = 0; i < 4; ++i) bm_set(o, i, bm(o, i) | rd(A_MASK + (unsigned)(y + i)));
    if (tracing()) fprintf(stderr, "[moth] frame %u stamp column %d strip %02X bitmap %02X%02X%02X%02X\n", (unsigned)cyc_ring_frame, col, strip,
                           bm(o, 0), bm(o, 1), bm(o, 2), bm(o, 3));
}

/* ---- the core ------------------------------------------------------------------------------- */
static void sync(Obj *o)                                  /* L_B2EE: the parts follow the core */
{
    int page = px(o->x) >> 8, x = px(o->x) & 0xFF, y = (px(o->y) - 0x1C) & 0xFF;
    part_pos(s_spike, page, x, y);
    part_pos(s_plate, page, x, y);
}
static void walk(Obj *o)                                  /* $B218 */
{
    int carry = 1, x;
    if (SPV(PAUSE)) goto pause;                           /* (carry: the dispatcher's CMP of the bank, equal) */
    o->x += (o->aux & 1) ? 0x80 : -0x80;                  /* entity_facing_dispatch, 0.80 */
    if (o->aux & 4) { o->y += 0x40; carry = 0; }          /* entity_vert_dispatch_raw, 0.40 (down: C clear) */
    else if (o->aux & 8) { o->y -= 0x40; carry = 1; }
    SPW(LEG, SPV(LEG) - 1);
    if (SPV(LEG)) goto mid;
    SPW(LPH, SPV(LPH) + 1 == 10 ? 0 : SPV(LPH) + 1);
    SPW(LEG, rd(A_STEP + SPV(LPH)));
    o->aux ^= 0x0C;
    x = px(o->x) & 0xFF;
    if (o->aux & 1) { carry = x >= 0xC0; if (x != 0xC0) goto attack; }
    else { carry = x >= 0x40; if (x != 0x40) goto attack; }
    o->aux ^= 0x03;
    SPW(PAUSE, 0x15);
    carry = 1;
pause:
    SPW(PAUSE, SPV(PAUSE) - 1);
    goto attack;
mid:
    if (SPV(V2)) {
        SPW(V2, SPV(V2) - 1);
        if (SPV(V2)) goto attack;
        pick(o);
    }
    if ((px(o->x) & 0xFF) == PLV(TGT)) { o->phase = S_WIND; SPW(V2, 0x1E); }   /* L_B27C */
    sync(o);
    return;
attack:                                                   /* L_B296 */
    SPW(ANG, SPV(ANG) - 1);
    if (!SPV(ANG)) {
        SPW(ANG, 0x78);
        if (!((en_rng4(0) + en_rng4(1) + carry) & 3)) { o->phase = S_SINK; SPW(ANG, 0x10); sync(o); return; }
    }
    SPW(V1, SPV(V1) - 1);                                 /* L_B2BA */
    if (!SPV(V1)) { SPW(V1, 0x5A); orb(o, px(o->x) & 0xFF, px(o->y) & 0xFF); }
    sync(o);
}
static void fight(Obj *o)
{
    switch (o->phase) {
    case S_WALK: walk(o); break;
    case S_SINK:                                          /* $B326 */
        o->y += 0x200;
        SPW(ANG, SPV(ANG) - 1);
        if (!SPV(ANG)) { SPW(ANG, 0x1E); o->phase = S_HOLD; }
        sync(o); break;
    case S_HOLD:                                          /* $B342 */
        SPW(ANG, SPV(ANG) - 1);
        if (!SPV(ANG)) { SPW(ANG, 0x10); o->phase = S_RISE; }
        sync(o); break;
    case S_RISE:                                          /* $B358 */
        o->y -= 0x200;
        SPW(ANG, SPV(ANG) - 1);
        if (!SPV(ANG)) { o->phase = S_WALK; SPW(ANG, 0x78); }
        sync(o); break;
    case S_WIND:                                          /* $B37B (no sync from here on) */
        SPW(V2, SPV(V2) - 1);
        if (SPV(V2)) break;
        o->phase = S_SHAKE;
        W(O_X + s_spike, part_x(s_spike) - 1);
        SPW(V2, 0x1F);
        /* fall through: $B392 runs this frame */
    case S_SHAKE:                                         /* $B392 */
        W(O_X + s_spike, part_x(s_spike) + ((SPV(V2) & 1) ? 2 : -2));
        SPW(V2, SPV(V2) - 1);
        if (SPV(V2)) break;
        W(O_X + s_spike, part_x(s_spike) - 1);
        o->phase = S_DROP;
        PLW(REST, part_y(s_spike));
        /* fall through: $B3C0 */
    case S_DROP: {
        int y = (part_y(s_spike) + 4) & 0xFF;
        W(O_Y + s_spike, y);
        if (y < 0x80) break;
        debris(o);
        o->phase = S_LIFT;
        SPW(V2, 0x14);
        stamp(o);
        break;
    }
    case S_LIFT:                                          /* $B49C */
        if (SPV(V2)) { SPW(V2, SPV(V2) - 1); if (SPV(V2)) break; }
        W(O_Y + s_spike, part_y(s_spike) - 4);
        if (part_y(s_spike) == PLV(REST)) { o->phase = S_WALK; SPW(V2, 0xFF); }
        break;
    default: break;
    }
}
static void trace(const Obj *o)
{
    if (!tracing()) return;
    fprintf(stderr, "[moth] f%u st=%d x=%02X y=%02X hp=%02X v6=%02X v5=%02X an=%02X v1=%02X v2=%02X dir=%02X bar=%02X sp_y=%02X tgt=%02X rng=%02X%02X%02X%02X\n",
            (unsigned)cyc_ring_frame, o->phase, px(o->x) & 0xFF, px(o->y) & 0xFF, SPV(LEG), SPV(LPH), SPV(PAUSE), SPV(ANG), SPV(V1), SPV(V2), o->aux,
            o->hp + 1, part_y(s_spike), PLV(TGT), en_rng4(0), en_rng4(1), en_rng4(2), en_rng4(3));
}
static void parts_show(const Obj *o, int on)
{
    W(O_FLAGS + s_spike, R(O_FLAGS + s_spike) | 0x20);    /* $B0: behind the BG */
    part_show(s_spike, on, (uint8_t)(0xD0 | (b4w_contact(T_SPIKE) & 15)));
    part_show(s_plate, on, (uint8_t)(0xD0 | (b4w_contact(T_PLATE) & 15)));
    W(O_HITBOX + s_spike, (uint8_t)box(0xA5)); W(O_HITBOX + s_plate, (uint8_t)box(0xB0));   /* MM4 shapes */
    (void)o;
}
static void core(Obj *o)
{
    s_spike = slot_of(T_SPIKE); s_plate = slot_of(T_PLATE);
    if (tracing() && o->phase < S_BAR) fprintf(stderr, "[moth] f%u intro ph=%d t=%d slot=%d parts %d %d\n", (unsigned)cyc_ring_frame, o->phase, o->timer, o->slot, s_spike, s_plate);
    if (o->phase == 0xFF || b4w_dying_phase(o)) {         /* the death ($29) */
        int st = b4w_dying_phase(o);
        if (b4w_dying(o)) {
            if (st && st < B4W_D_OUT) ask_layer(o);
            return;
        }
    }
    if (s_spike < 0 || s_plate < 0) { o->hidden = 1; o->cls = 0; return; }   /* (a part not spawned yet) */
    o->right = 0;
    o->timer = (o->timer + 1) & 0xFF;                     /* entity_tick */
    int x, y; en_player_pos(&x, &y);
    switch (o->phase) {
    case S_INIT:
        o->phase = S_WAIT; o->vx = o->vy = 0;
        /* fall through */
    case S_WAIT:                                          /* player_death_freeze: once he stands in the room */
        o->hidden = 1; o->cls = 0; parts_show(o, 0);
        {
            int cont = R(O_CONT_HI) << 8 | R(O_CONT_LO);     /* not while READY / beaming in (type 3 $8DE2-$8E0A) */
            int ready = R(O_TYPE) == 0x03 && cont >= 0x8DE2 && cont <= 0x8E0A;
            if (ready || !en_player_placed() || (x >> 8) != (px(o->x) >> 8) || R(0x94) == 7 || y < 0x20) return;
        }
        o->slot = b4w_to_slot8(o->slot);
        s_spike = slot_of(T_SPIKE); s_plate = slot_of(T_PLATE);
        b4w_lock_input(1);
        b4w_boss_music(o->stage);
        o->phase = S_REDRAW; o->timer = 0xFF;            /* (slot 8 runs again this frame: tick 0) */
        if (tracing()) fprintf(stderr, "[moth] frame %u freeze (boss music)\n", (unsigned)cyc_ring_frame);
        return;
    case S_REDRAW:                                        /* MM4 redraws screen $14 (16 frames) */
        o->hidden = 1; o->cls = 0; parts_show(o, 0);
        b4w_lock_input(1);
        if (o->timer < 16) return;
        o->phase = S_FADE; o->timer = 0; SPW(LEG, 0x30);
        /* fall through: $B163 */
    case S_FADE:                                          /* $B17D: every 16th frame, level - $10 */
        o->hidden = 1; o->cls = 0; parts_show(o, 0);
        b4w_lock_input(1);
        ask_layer(o);
        colours(o, SPV(LEG) >= 0x30 ? 0x40 : SPV(LEG) + 0x10, 0);
        if (o->timer & 0x0F) return;
        colours(o, SPV(LEG), 0);
        if (SPV(LEG) >= 0x10) { SPW(LEG, SPV(LEG) - 0x10); return; }
        /* $B1A7: the fight's setup */
        o->phase = S_BAR; o->timer = 0;
        o->aux = 0x09;
        SPW(LEG, 0x20); SPW(ANG, 0x78); SPW(V1, 0x5A); SPW(V2, 0xFF); SPW(PAUSE, 0); SPW(LPH, 0);
        PLW(TGT, 0); PLW(REST, 0); PLW(COLS, 0); PLW(MIDX, 0);
        b4w_start_bar(o);
        sync(o);
        parts_show(o, 1);
        if (tracing()) fprintf(stderr, "[moth] frame %u setup: bar\n", (unsigned)cyc_ring_frame);
        break;
    case S_BAR:                                           /* $B1F7 */
        b4w_lock_input(1);
        if (!b4w_fill_bar(o, o->timer)) break;
        b4w_lock_input(0);
        o->phase = S_WALK;
        if (tracing()) fprintf(stderr, "[moth] frame %u fight\n", (unsigned)cyc_ring_frame);
        /* fall through: $B218 this frame */
    default:
        if (b4w_hits(o, T_CORE, B4W_MOTHRAYA, 1) == B4W_KILLED) {
            b4w_boss_death(o);
            uint8_t sp[6];
            for (int r = 0; r < 2; ++r) for (int i = 0; i < 3; ++i) sp[3 * r + i] = b4w_rd(SP_BANK, SP_ADDR + 4u * (unsigned)r + 1u + (unsigned)i);
            b4w_spr_rows(sp, 0);
            ask_layer(o);
            return;
        }
        fight(o);
        break;
    }
    /* drawn from the setup on: core (contact 0: harmless, shootable), spike, plate */
    o->hidden = 0;
    o->cls = (uint8_t)(0x10 | (b4w_contact(T_CORE) & 15)); o->hitbox = (uint8_t)box(0xCE);
    en_anim(o, 0x0E, R(0xF3), 1);
    parts_show(o, 1);
    ask_layer(o);
    colours(o, 0, o->phase >= S_WALK && b4w_flash_white());
    trace(o);
}
static void part(Obj *o)                                  /* $B65C: RTS; the core moves / shows it */
{
    W(O_INBOX + o->slot, 0);
    int c = slot_of(T_CORE), on = 0;
    for (int i = FIRST_SLOT; i <= LAST_SLOT; ++i)     /* the core (not a child): shown from its setup on */
        if (R(O_TYPE + i) && en_slot_kind(i) == T_CORE && R(O_PHASE + i) < R_ORB) { c = i; on = R(O_PHASE + i) >= S_BAR; break; }
    (void)c;
    o->hidden = !on;
    en_anim(o, o->kd->type == T_SPIKE ? 0x16 : 0x07, 0, 0);
}
static void ai(Obj *o)
{
    if (o->phase == 0xFF && b4w_dying(o)) return;
    if (o->phase >= R_ORB && o->phase < B4W_PH_DEATH) { child(o); return; }
    core(o);
}

AiFn b4w_mothraya_ai(uint8_t type)
{
    return type == T_CORE ? ai : type == T_SPIKE || type == T_PLATE ? part : NULL;
}
/* At MM6's frame end (sprites drawn, OAM not yet sent): MM4's renderer special-cases type $88 (fixed
 * L_DDFB): its sprites at or above the core's y + 3 are not drawn (the pole stays inside the body), and
 * slot $16's flags $B0 put it behind the BG. MM6 draws the spike's whole frame: here its pole column
 * (x - 4, the pole tile) is cut at that line (OAM y <= core y + 3, as MM4 compares) and the spike's
 * sprites keep the behind-BG bit. */
void b4w_mothraya_frame(int k)
{
    (void)k;
    int sp = slot_of(T_SPIKE), c = -1;
    for (int i = FIRST_SLOT; i <= LAST_SLOT; ++i)
        if (R(O_TYPE + i) && en_slot_kind(i) == T_CORE && R(O_PHASE + i) < R_ORB) { c = i; break; }
    if (sp < 0 || c < 0 || (R(O_FLAGS + sp) & 1) || R(O_XPAGE + sp) != R(0x57) || R(0x56)) return;
    int sx = R(O_X + sp), sy = R(O_Y + sp), cut = R(O_Y + c) + 3, pole = -1;
    for (int i = 0; i < 256; i += 4)                      /* the pole tile: the column's sprite just above the tip */
        if (R(0x0200 + i + 3) == ((sx - 4) & 0xFF) && R(0x0200 + i) == sy + 32) { pole = R(0x0201 + i); break; }
    if (pole < 0) return;
    static const int8_t k_tip[6][2] = {{-12, 40}, {-4, 40}, {4, 40}, {-8, 48}, {0, 48}, {-4, 56}};
    for (int i = 0; i < 256; i += 4) {
        int y = R(0x0200 + i), x = R(0x0203 + i), mine = 0;       /* (OAM y = object y + dy here) */
        if (y >= 0xF0) continue;
        if (x == ((sx - 4) & 0xFF) && R(0x0201 + i) == pole) {
            if (y <= cut) { W(0x0200 + i, 0xF8); continue; }
            mine = 1;
        }
        for (int t = 0; t < 6 && !mine; ++t) if (x == ((sx + k_tip[t][0]) & 0xFF) && y == sy + k_tip[t][1]) mine = 1;
        if (mine) W(0x0202 + i, R(0x0202 + i) | 0x20);
    }
}

/* the extra MM4 anims of the core's kind (mm6_boss4x_stub.c mm6_boss4x_anims): the orb, the shards, the
 * slam's explosion; [K4a] Square Machine's are listed in mm6_boss4w_square.c */
int b4w_square_anims(int type, uint8_t *types, uint8_t *subs, int cap);
int b4w_k4a_anims(int type, uint8_t *types, uint8_t *subs, int cap)
{
    static const uint8_t k_t[6] = {T_ORB, T_SHARD, T_SHARD, T_SHARD, T_SHARD, T_EXPL}, k_s[6] = {0x32, 0x4C, 0x4D, 0x4E, 0x4F, 0x62};
    int n = 0;
    if (type == T_CORE) for (int i = 0; i < 6 && n < cap; ++i) { types[n] = k_t[i]; subs[n] = k_s[i]; ++n; }
    return n + b4w_square_anims(type, types + n, subs + n, cap - n);
}
