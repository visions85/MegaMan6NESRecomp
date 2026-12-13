/* [K4b] Mega Man 4's Cockroach Twin (Cossack 3 = crossover 57, MM4 stage $0A, boss room = MM4 screen $10)
 * on the MM4 fortress base (mm6_boss4w.h). Research: tools/crossover/mm4/MM4_ENDGAME_BOSSES.md 2.3,
 * MM4_ENDGAME_STAGES.md 2.3 / 6.3. MM4 code: bank $38 $B82E ($9E), $B9EF ($A2), $BC62 (shots), $BC71 /
 * $BCDA (wall holes); bank $35 $B29E ($49 handoff), $B2EB ($4A defeat), $B32C ($45 collapsing floor).
 * Every table is read from the player's MM4 ROM at run time (b4w_rd); only scalars live here.
 *
 * One object, two roaches (MM4: one slot $17, type $9E then $A2 after the one-frame handoff $49):
 *   - the list's $9E (MM4 flags $9C: inert = not drawn, no contact, no hits) runs from its spawn; once
 *     the camera has settled in the room it walks the player in (MM4 player state $10: right to x $40,
 *     here the pad held right and x snapped at the frame end), then at x == $40 MM4's gate: bar on,
 *     player_death_freeze (music $11, input locked), +1 every 8th frame (entity_tick & 7) to 28;
 *   - the breach: the upper right wall gets 4 hole cells (en_put_cell, 4 frames apart, MM4 sound $2C),
 *     it jumps to x $18 of the hidden screen $11 (MM6: the next page) and marches left 1 px/f to $D8,
 *     the wall is closed again (4 cells), then the ceiling fight ($B8F1): walk (probe h$38/h$39),
 *     volleys of 1 or 2 fan shots ($A0), random walk lengths / directions / speeds (MM4's LFSR sums with
 *     MM4's carries);
 *   - its hp 0 ($9E keeps hp + 14 in the bar: the bar is o->hp + 1, MM4 hp = bar - 14) -> $49: MM4's 16
 *     fireballs ($2E sub $19, no music stop), the same object becomes $A2 at x $18 / screen $11, y $C0,
 *     hp 14 (bar 14), sub $50, the march speed = the $9E's last walk speed (MM4 keeps xvel);
 *   - $A2: lower right wall holes, march, closing holes, the clockwise circuit at 2 px/f on both axes
 *     (vertical probe $BC06[c], horizontal $BC0A[c], corner nudges, turning forms), attacks every 256
 *     ride frames (var5 is never reloaded after the first, as MM4): odd form = one aimed $9F (16-dir
 *     entity_distance_calc, $BC22.. velocities), even form = 4 $A0 fanned away from the wall;
 *   - its hp 0 -> $4A: music stop + 16 fireballs, wait until the other objects are gone and the player
 *     stands, fanfare (MM4 $0C), MM4's 255-frame victory wait, MM6's teleport out ($F0 = 1: mm6_wily4.c
 *     goes on to the Cossack map).
 * The two $45 floors over the outer gaps (MM4 flags $92: solid platform sprites) collapse when the
 * player's x is $40: the 67-byte nametable record 35:$B480 is written (parsed from the ROM), sub $AB
 * for 31 frames, then sub $AC falling with MM4 gravity to y $D0, a puff ($80 sub $62).
 *
 * State: object RAM, and en_stage_ram() bytes 0-11 on Cossack 3 while the boss object lives (SR_*;
 * nothing else uses the stage RAM in this room). MM4 sprite anims are emulated (sub-type, phase,
 * var3 as the renderer fixed $DCB7 steps them) so the AI sees MM4's anim moments. */
#include "mm6_boss4w.h"
#include "mm6_boss2w.h"
#include "mm6_music.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>

#define C3 (MM6X_MM4X_FIRST + 2)
enum { T_R1 = 0x9E, T_R2 = 0xA2, T_AIMED = 0x9F, T_FAN = 0xA0, T_FLOOR = 0x45, T_FIRE = 0x2E, T_PUFF = 0x80 };
/* body phases (MM4 behaviour PCs) */
enum { P_SPAWN, P_INIT, P_WALKIN, P_GATE, P_FILL, P_HOLE_UP, P_MARCH, P_HOLE_DOWN, P_FIGHT, P_VOLLEY,
       P2_HOLE_UP, P2_MARCH, P2_HOLE_DOWN, P2_RIDE, P2_TURN, P2_ATTACK, P_HANDOFF, P_DEAD_WAIT, P_DEAD_POSE, P_DEAD_OUT };
/* children (O_PHASE role, set after en_spawn) */
enum { R_SHOT = 0x80, R_FIRE = 0x90 };
/* stage RAM (Cossack 3, while the boss lives) */
enum { SR_SUB, SR_APH, SR_AV3, SR_VAR6, SR_ROWS, SR_CUR, SR_FL, SR_TICK, SR_PAGE, SR_DIR, SR_STAMP, SR_AIMDIR };
enum { FL_A2 = 1, FL_INERT = 2, FL_WALK = 4, FL_SNAP = 8 };

#define TRACE(...) do { if (b4w_tracing() || en_trace()) fprintf(stderr, __VA_ARGS__); } while (0)

static uint8_t r38(unsigned a) { return b4w_rd(0x38, a); }
static uint8_t r35(unsigned a) { return b4w_rd(0x35, a); }
static uint8_t fx(unsigned a) { return b4w_rd(0x3F, a); }
static uint8_t *sr(void) { return en_stage_ram(); }
static void sfx(uint8_t id) { mm6_music_mm4_scene(id); }

/* ---- MM4 helpers ------------------------------------------------------------------------- */
/* the anim as fixed $DCB7 steps it after the behaviour (anim state in a byte triple) */
static void set_sub(uint8_t *s, int sub) { s[0] = (uint8_t)sub; s[1] = 0; s[2] = 0; }
static void anim_step(Obj *o, uint8_t *s)
{
    int n = en_anim_frames(o, s[0]);
    if (!s[0] || !n) { o->hidden = 1; return; }
    int dur = en_anim_len(o, s[0]) / n;
    int old = s[2] & 0x7F;
    s[2] = (uint8_t)(s[2] + 1);
    if (old == dur - 1) { s[2] &= 0x80; if ((s[1] & 0x7F) == n - 1) s[1] = 0; else s[1]++; }
    en_anim_hold(o, s[0], s[1] & 0x7F);
}
/* MM4 probe config n of the vertical ($D69E) / horizontal ($D808) table: points, fixed, first, steps */
static int probe(int vert, int n, int *fixed_, int pts[8])
{
    unsigned base = vert ? 0xD69Eu : 0xD808u, hib = vert ? 0xD6DEu : 0xD848u;
    unsigned p = fx(base + (unsigned)n) | fx(hib + (unsigned)n) << 8;
    int cnt = fx(p) + 1;
    if (cnt > 8) cnt = 8;
    *fixed_ = (int8_t)fx(p + 1);
    int v = (int8_t)fx(p + 2);
    for (int i = 0; i < cnt; ++i) { pts[i] = v; if (i + 1 < cnt) v += (int8_t)fx(p + 3 + (unsigned)i); }
    return cnt;
}
static int solid4(int stage, int x, int y)
{
    int c = en4_coll(stage, x, y);
    return c >= 0 && (c & 1);
}
/* entity_move_right/left (non-player): move by vx (magnitude), probe h(cfg | left), align; 1 = hit */
static int move_h(Obj *o, int right, int cfg)
{
    o->x += right ? o->vx : -o->vx;
    int f, pts[8], n = probe(0, cfg + !right, &f, pts), hit = 0;
    int x = px(o->x) + f, y = px(o->y);
    for (int i = 0; i < n; ++i) hit |= solid4(o->stage, x, y + pts[i]);
    if (!hit) return 0;
    if (right) o->x -= (int32_t)(x & 15) << 8;                     /* $D99F */
    else o->x += (int32_t)(16 - (x & 15)) << 8;                    /* $D9B7 */
    return 1;
}
/* entity_move_down/up (non-player): move by vy (magnitude), probe v(cfg | up), align; 1 = hit */
static int move_v(Obj *o, int down, int cfg)
{
    o->y += down ? o->vy : -o->vy;
    int f, pts[8], n = probe(1, cfg + !down, &f, pts), hit = 0;
    int x = px(o->x), y = px(o->y) + f;
    for (int i = 0; i < n; ++i) hit |= solid4(o->stage, x + pts[i], y);
    if (!hit) return 0;
    if (down) o->y -= (int32_t)(y & 15) << 8;                      /* $D9E7 */
    else o->y += (int32_t)(16 - (y & 15)) << 8;                    /* $D9CD */
    return 1;
}
/* entity_spawn_offset's position for selector sel (fixed $F50B / $F573 / $F5DB / $F643) */
static void spawn_at(const Obj *o, int sel, int *x, int *y)
{
    *x = px(o->x) + (int)(fx(0xF50Bu + (unsigned)sel) | (int8_t)fx(0xF573u + (unsigned)sel) * 256);
    *y = px(o->y) + (int)(fx(0xF5DBu + (unsigned)sel) | (int8_t)fx(0xF643u + (unsigned)sel) * 256);
}
static int player_x(void) { int x, y; en_player_pos(&x, &y); return x; }
static int player_y(void) { int x, y; en_player_pos(&x, &y); return y; }
static void pad(uint8_t held, uint8_t pressed)                   /* as mm6_boss3w_machine.c */
{
    W(0x40, held); W(0x42, pressed); W(0x41, 0); W(0x43, 0);
    W(0x99, held & 0x0F); W(0x9A, pressed & 0x80); W(0x9E, 0);
}
/* MM4's carry at a behaviour's entry (bank $3A $8044: CMP of its bank $38 with the last mapped one):
 * set when the object that ran before it in MM4's slot order was a shot ($38) or a floor ($35); the
 * fireballs / puffs ($3D / $3B) and an empty field ($3B at the loop start) leave it clear */
static int entry_carry(const Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        if (s == o->slot || !R(O_TYPE + s)) continue;
        int t = en_slot_kind(s);
        if (t == T_FLOOR) return 1;
        if (t == T_R1 && (R(O_PHASE + s) & 0xF0) == R_SHOT) return 1;
    }
    return 0;
}

/* ---- wall holes (L_BC71 up / L_BCDA down): a 2x2-tile cell every 4 entity_ticks ---------------- */
static int hole(Obj *o, int down)
{
    uint8_t *m = sr();
    if (m[SR_ROWS] >= 4) return 1;
    if (m[SR_TICK] & 3) return 0;
    int pick = r38((down ? 0xBD52u : 0xBD4Eu) + m[SR_ROWS]);
    uint8_t t[4] = { r38(0xBD56u + (unsigned)pick), r38(0xBD57u + (unsigned)pick), r38(0xBD58u + (unsigned)pick), r38(0xBD59u + (unsigned)pick) };
    int row = m[SR_CUR];                                          /* nametable row of the cursor (col 30) */
    int pal = 0, x = m[SR_PAGE] * 256 + 240, y = row * 8;
    uint8_t tl[4];
    en4_metatile(o->stage, 0x10, 15, row >> 1, tl, (uint8_t *)&pal);   /* keep the cell's palette */
    en_put_cell(x, y, t, pal & 3);
    m[SR_ROWS]++;
    m[SR_CUR] = (uint8_t)(down ? row + 2 : row - 2);
    sfx(0x2C);
    return m[SR_ROWS] >= 4;
}
static void hole_start(int row) { uint8_t *m = sr(); m[SR_ROWS] = 0; m[SR_CUR] = (uint8_t)row; }

/* ---- shots and fireballs -------------------------------------------------------------------- */
static int child(Obj *o, int role, int x, int y)
{
    int s = en_spawn(o->stage, T_R1, x, y, 0);
    if (s < 0) return -1;
    W(O_PHASE + s, role); W(O_TIMER + s, 0); W(O_AUX + s, 0);
    return s;
}
static void set_vel(int s, int vx, int vy) { en_set_speed(s, vx, vy); }
/* a shot ($9F sub $32 / $A0 sub $08): MM4 dir bits -> signed speeds; aux = sub-type, timer = anim clock */
static int shot(Obj *o, int type, int sub, int sel, int xs, int xp, int ys, int yp, int dir)
{
    int x, y; spawn_at(o, sel, &x, &y);
    int s = child(o, R_SHOT | (type == T_AIMED ? 1 : (sr()[SR_FL] & FL_A2) ? 0 : 2), x, y);
    if (s < 0) return -1;
    int vx = xp << 8 | xs, vy = yp << 8 | ys;
    set_vel(s, (dir & 1) ? vx : (dir & 2) ? -vx : 0, (dir & 4) ? vy : (dir & 8) ? -vy : 0);
    W(O_AUX + s, sub);
    return s;
}
static void ai_shot(Obj *o)
{
    int aimed = o->phase & 1, type = aimed ? T_AIMED : T_FAN;
    int box = aimed ? 0 : (o->phase & 2) ? 0x0F : 0x0E;       /* shapes $80 / $8F ($9E) / $8E ($A2) */
    int w = fx(0xF9F4u + (unsigned)box), h = fx(0xF9B4u + (unsigned)box);
    o->cls = (uint8_t)(0xD0 | (b4w_contact(type) & 0x0F));
    o->hitbox = (uint8_t)en_hitbox(2 * (w - 8) < 8 ? 8 : 2 * (w - 8), 2 * (h - 12) < 8 ? 8 : 2 * (h - 12));
    W(O_INBOX + o->slot, 0);
    if (o->timer) {                                               /* (not on its spawn frame: MM4 runs it next frame) */
        o->x += o->vx; o->y += o->vy;
        if (o->y < 0 || o->y >= 240 << 8) { o->fate = 2; return; }
    }
    en_anim(o, o->aux, o->timer, 1);
    o->timer = o->timer < 255 ? o->timer + 1 : 1;
}
/* L_AE81: 16 fireballs from the boss's position ($AF94 / $AFA4 x, $AFB4 / $AFC4 y: signed 8.8) */
static void burst(Obj *o)
{
    sfx(0x25);
    for (int i = 15; i >= 0; --i) {
        int s = child(o, R_FIRE, px(o->x), px(o->y));
        if (s < 0) break;
        int vx = (int16_t)(r35(0xAFA4u + (unsigned)i) << 8 | r35(0xAF94u + (unsigned)i));
        int vy = (int16_t)(r35(0xAFC4u + (unsigned)i) << 8 | r35(0xAFB4u + (unsigned)i));
        set_vel(s, vx, vy);
    }
}
static void ai_fire(Obj *o)
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    if (o->timer) {
        o->x += o->vx; o->y += o->vy;
        int sx = px(o->x) - sr()[SR_PAGE] * 256;
        if (o->y < 0 || o->y >= 240 << 8 || sx < 0 || sx > 255) { o->fate = 2; return; }
    }
    en_anim(o, 0x19, o->timer, 1);
    o->timer = o->timer < 255 ? o->timer + 1 : 1;
}
static int others_alive(const Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) if (s != o->slot && R(O_TYPE + s)) return 1;
    return 0;
}

/* ---- the body --------------------------------------------------------------------------- */
static void beam_out(void)                                        /* MM6's teleport on slot 0 (as mm6_boss4w.c) */
{
    int air = R(0x05C8) != 0 || R(0x05B1) != 0 || R(0x94) > 2;
    W(0x060D, 0); W(0x0624, 0);
    W(0x05DF, 0); W(0x05F6, 0); W(0x05B1, 0); W(0x05C8, 0);
    W(O_CONT_HI, 0x92); W(O_CONT_LO, air ? 0x08 : 0x3A);
}
/* L_B9AF: a new walk: length, direction, speed */
static void new_walk(Obj *o, int c)
{
    uint8_t *m = sr();
    unsigned a = en_rng4(1) + en_rng4(3) + (unsigned)c;           /* LDA $E5 / ADC $E7 / STA $E5 */
    c = a > 0xFF; a &= 0xFF;
    W(EN_RNG4_E5, a);
    uint8_t len = r38(0xB9D7u + (a & 3));
    o->timer = len;                                               /* var5 */
    a = len + en_rng4(2) + (unsigned)c;                           /* ADC $E6 */
    int y = a & 1;
    m[SR_DIR] = r38(0xB9DBu + (unsigned)y);
    o->vx = r38(0xB9DDu + (unsigned)y) << 8;
}
static void fan9e(Obj *o)                                         /* $B95F: var6 + 1 shots (n = var6 .. 0, stops after 1) */
{
    uint8_t *m = sr();
    for (int n = m[SR_VAR6]; ; ) {
        shot(o, T_FAN, 0x08, 0x54 + n, r38(0xB9E0u + (unsigned)n), r38(0xB9E3u + (unsigned)n), r38(0xB9E6u + (unsigned)n),
             r38(0xB9E9u + (unsigned)n), r38(0xB9ECu + (unsigned)n));
        --n;
        if (n <= 0) break;                                        /* DEC / BMI / BNE: n = 0 ends it too */
    }
}
/* entity_distance_calc: the 16-direction index from the player to o (fixed $F71E + table $F776) */
static int dir16(const Obj *o)
{
    int qx = 0;
    int dy = (player_y() & 0xFF) - (px(o->y) & 0xFF), y = 0;
    if (dy < 0) { dy = -dy; y = 4; }
    int dx = player_x() - px(o->x);
    if (dx < 0) { dx = -dx; y += 2; }
    dx &= 0xFF; dy &= 0xFF;
    int maj = dx, min = dy;
    if (dx < dy) { maj = dy; min = dx; y += 1; }
    if ((maj >> 2) >= min) qx = 0;
    else if (((maj >> 2) << 1) >= min) qx = 1;
    else qx = 2;
    return fx(0xF776u + (unsigned)(y * 4 + qx));
}
static void attack_a2(Obj *o)                                     /* $BB49 */
{
    uint8_t *m = sr();
    int c = o->aux;                                               /* corner (ent_hp) */
    if (m[SR_SUB] & 1) {
        int d = dir16(o);
        shot(o, T_AIMED, 0x32, 0x57 + c, r38(0xBC22u + (unsigned)d), r38(0xBC36u + (unsigned)d), r38(0xBC26u + (unsigned)d),
             r38(0xBC3Au + (unsigned)d), fx(0xF796u + (unsigned)d));
        return;
    }
    for (int i = 3; i >= 0; --i) {
        int xi = ((i & 2) >> 1) + 2 * c;
        shot(o, T_FAN, 0x08, 0x5B + xi, r38(0xBC4Au + (unsigned)i), r38(0xBC4Eu + (unsigned)i), r38(0xBC52u + (unsigned)i),
             r38(0xBC56u + (unsigned)i), r38(0xBC5Au + (unsigned)xi));
    }
}
static void become_a2(Obj *o)                                     /* $49 (35:$B29E), one frame */
{
    uint8_t *m = sr();
    burst(o);
    o->timer = 0; o->aux = 0; m[SR_VAR6] = 0; m[SR_TICK] = 0;
    m[SR_FL] |= FL_A2;
    o->x = (int32_t)((m[SR_PAGE] + 1) * 256 + 0x18) << 8;
    o->y = 0xC0 << 8;
    o->hp = 13;                                                   /* MM4 hp 14 = bar 14 */
    m[SR_DIR] = 2;
    set_sub(m, 0x50);
    hole_start(24);                                               /* $231E: row 24, col 30 */
    o->phase = P2_HOLE_UP;
    TRACE("[roach] frame %u roach 1 down: handoff $49 -> $A2\n", (unsigned)cyc_ring_frame);
}

static void body(Obj *o)
{
    uint8_t *m = sr();
    int page = m[SR_PAGE], x = px(o->x) - page * 256, a2 = (m[SR_FL] & FL_A2) != 0;
    int pxp = player_x() - page * 256;
    m[SR_TICK]++;
    o->right = 0;
    switch (o->phase) {
    case P_HANDOFF:                                               /* $49's frame */
        become_a2(o);
        break;
    case P_INIT:                                                  /* the room settles: MM4's first frame (state $10) */
        if (!b2w_locked(page) || !en_player_placed()) break;
        m[SR_FL] |= FL_WALK;
        o->phase = P_WALKIN;
        TRACE("[roach] frame %u walk-in\n", (unsigned)cyc_ring_frame);
        /* fall through */
    case P_WALKIN:                                                /* $B842: the gate */
        if (m[SR_FL] & FL_WALK) { pad(0x01, 0); break; }
        if (pxp != 0x40) break;
        o->phase = P_FILL;                                        /* (entity_tick runs on: MM4's first notch came 8
                                                                   * frames after the spawn, 6 after the gate) */
        b4w_start_bar(o);
        b4w_boss_music(o->stage);
        TRACE("[roach] frame %u gate: bar (tick %d)\n", (unsigned)cyc_ring_frame, m[SR_TICK]);
        /* fall through */
    case P_FILL:                                                  /* $B858 */
        b4w_lock_input(1);
        if (!b4w_fill_bar(o, m[SR_TICK])) break;
        b4w_lock_input(0);
        o->phase = P_HOLE_UP; m[SR_TICK] = 0;
        hole_start(10);                                           /* $215E: row 10, col 30 */
        TRACE("[roach] frame %u bar full: breach\n", (unsigned)cyc_ring_frame);
        /* fall through */
    case P_HOLE_UP:
        if (!hole(o, 0)) break;
        o->phase = P_MARCH;
        o->x = (int32_t)((page + 1) * 256 + 0x18) << 8;           /* x $18 of screen $11 */
        m[SR_FL] &= (uint8_t)~FL_INERT;
        if (!o->vx) o->vx = 0x100;                                /* the spawn's xvel 1.00 */
        /* fall through */
    case P_MARCH:                                                 /* $B8B2: entity_facing_dispatch (left) */
        o->x -= o->vx;
        if (px(o->x) - page * 256 != 0xD8) break;
        o->phase = P_HOLE_DOWN; m[SR_TICK] = 0;
        hole_start(4);                                            /* $209E */
        m[SR_AV3] = 0;
        /* fall through */
    case P_HOLE_DOWN:
        if (!hole(o, 1)) break;
        o->phase = P_FIGHT;
        TRACE("[roach] frame %u roach 1 fights\n", (unsigned)cyc_ring_frame);
        break;
    case P_FIGHT: {                                               /* $B8F1 */
        if (o->aux) {                                             /* idle (ent_hp) */
            m[SR_AV3] = 0;
            if (--o->aux) break;
            new_walk(o, entry_carry(o));
            break;
        }
        int hit = move_h(o, (m[SR_DIR] & 1) != 0, 0x38);
        if (hit) m[SR_DIR] ^= 3;
        o->timer = (o->timer - 1) & 0xFF;
        if (o->timer) break;
        o->phase = P_VOLLEY;
        int r = (en_rng4(2) + en_rng4(1) + hit) & 1;              /* $E6 + $E5 + C (the wall hit) */
        set_sub(m, 0x5C + r);
        m[SR_VAR6] = r38(0xB9D5u + (unsigned)r);
        break;
    }
    case P_VOLLEY:                                                /* $B93D */
        if (!(m[SR_APH] & 0x7F)) break;
        if (!(m[SR_AV3] & 0x7F)) { TRACE("[roach] frame %u volley sub $%02X ph %d n %d len %d\n", (unsigned)cyc_ring_frame, m[SR_SUB], m[SR_APH], en_anim_frames(o, m[SR_SUB]), en_anim_len(o, m[SR_SUB])); fan9e(o); break; }
        if ((m[SR_AV3] & 0x7F) != 8) break;
        o->aux = 30; o->phase = P_FIGHT; set_sub(m, 0x54);
        break;
    case P2_HOLE_UP:                                              /* $B9EF */
        if (!hole(o, 0)) break;
        o->phase = P2_MARCH;
        /* fall through */
    case P2_MARCH:                                                /* $BA03 */
        o->x -= o->vx;
        if (px(o->x) - page * 256 != 0xD8) break;
        o->phase = P2_HOLE_DOWN; m[SR_TICK] = 0;
        hole_start(18);                                           /* $225E */
        m[SR_AV3] = 0;
        /* fall through */
    case P2_HOLE_DOWN: {
        if (!hole(o, 1)) break;
        o->vx = o->vy = 0x200;
        m[SR_DIR] = 0x06;                                         /* down-left */
        unsigned a = en_rng4(2) + en_rng4(3) + 1;                 /* L_BBF4: C = 1 (the CMP #4 matched) */
        o->timer = r38(0xB9D7u + (a & 3));                        /* -> var5 of slot $17 (its own) */
        o->phase = P2_RIDE;
        TRACE("[roach] frame %u roach 2 rides\n", (unsigned)cyc_ring_frame);
        break;
    }
    case P2_RIDE: {                                               /* $BA5A */
        if (m[SR_VAR6]) { m[SR_AV3] = 0; if (--m[SR_VAR6]) break; }
        int c = o->aux & 3, turn = 0, hit;
        hit = (m[SR_DIR] & 0x0C) ? move_v(o, (m[SR_DIR] & 4) != 0, r38(0xBC06u + (unsigned)c)) : 0;
        if (hit && (c & 1)) turn = 1;
        int carry = 0;
        if (!turn) {
            hit = (m[SR_DIR] & 3) ? move_h(o, (m[SR_DIR] & 1) != 0, r38(0xBC0Au + (unsigned)c)) : 0;
            carry = hit;
            if (hit && !(c & 1)) turn = 1;
        }
        if (turn) {                                               /* L_BA8F */
            o->phase = P2_TURN;
            o->x += (int32_t)(int8_t)r38(0xBC0Eu + (unsigned)c) << 8;
            o->y += (int32_t)(int8_t)r38(0xBC12u + (unsigned)c) << 8;
            m[SR_SUB]++; m[SR_APH] = 0; m[SR_AV3] = 0;
            break;
        }
        o->timer = (o->timer - 1) & 0xFF;                         /* L_BABD: never reloaded */
        if (o->timer) break;
        o->phase = P2_ATTACK;
        set_sub(m, (int)(((en_rng4(2) + en_rng4(0) + carry) & 1) + 8 + m[SR_SUB]) & 0xFF);
        break;
    }
    case P2_TURN: {                                               /* $BAE4 */
        if ((m[SR_AV3] & 0x7F) != 6) break;
        o->phase = P2_RIDE;
        int c = (o->aux + 1) & 3;
        o->aux = c;
        m[SR_DIR] = r38(0xBC02u + (unsigned)c);
        o->x += (int32_t)(int8_t)r38(0xBC16u + (unsigned)c) << 8;
        o->y += (int32_t)(int8_t)r38(0xBC1Au + (unsigned)c) << 8;
        set_sub(m, r38(0xBC1Eu + (unsigned)c));
        break;
    }
    case P2_ATTACK:                                               /* $BB21 */
        if (!(m[SR_APH] & 0x7F)) break;
        if (!(m[SR_AV3] & 0x7F)) { attack_a2(o); break; }
        if ((m[SR_AV3] & 0x7F) != 8) break;
        m[SR_VAR6] = 30; o->phase = P2_RIDE;
        set_sub(m, (m[SR_SUB] - 8) & 0xFE);
        break;
    case P_DEAD_WAIT:                                             /* $B2FD */
        o->hidden = 1; o->cls = 0;
        if (others_alive(o) || R(0x94) == 7) break;
        SOUND(0x13);                                              /* fanfare (MM4 $0C) */
        o->phase = P_DEAD_POSE; o->aux = 0xFF;
        TRACE("[roach] frame %u fanfare, victory wait\n", (unsigned)cyc_ring_frame);
        break;
    case P_DEAD_POSE:                                             /* state $0B: the $0148 wait, then he teleports */
        o->hidden = 1; o->cls = 0;
        b4w_lock_input(1);
        if (o->aux) { --o->aux; break; }
        if (R(0x94) == 7) break;
        o->phase = P_DEAD_OUT;
        W(0x0642, 0);
        b4w_lock_input(0);
        beam_out();
        TRACE("[roach] frame %u teleport out\n", (unsigned)cyc_ring_frame);
        break;
    default:
        o->hidden = 1; o->cls = 0;
        break;
    }
    (void)x; (void)a2;
}

static void ai_body(Obj *o)
{
    uint8_t *m = sr();
    if (o->phase >= P_DEAD_WAIT) { W(O_INBOX + o->slot, 0); body(o); return; }
    if (o->phase == P_SPAWN) {
        /* the list object's first frame: the boss slot, the room's page, MM4's spawn state */
        int s = b4w_to_slot8(o->slot);
        o->slot = s;
        for (int i = 0; i < EN_STAGE_RAM; ++i) m[i] = 0;
        m[SR_PAGE] = (uint8_t)(px(o->x) >> 8);
        m[SR_TICK] = 0xFF;                                        /* entity_tick: 1 on MM4's first behaviour frame
                                                                   * (measured: first notch 8 frames after the spawn) */
        m[SR_FL] = FL_INERT | 0x80;
        m[SR_DIR] = 2;
        set_sub(m, 0x54);
        o->vx = 0x100; o->aux = 0; o->timer = 0;
        o->hp = 0x1B; o->phase = P_INIT;
        TRACE("[roach] frame %u spawned (page %d)\n", (unsigned)cyc_ring_frame, m[SR_PAGE]);
    }
    int a2 = (m[SR_FL] & FL_A2) != 0, inert = (m[SR_FL] & FL_INERT) != 0;
    /* hits (L_8097 runs after the behaviour in MM4; here first, as every boss file does) */
    if (inert || o->phase == P_HANDOFF) W(O_INBOX + o->slot, 0);
    else {
        int r = b4w_hits(o, a2 ? T_R2 : T_R1, B4W_COCKROACH, 1);
        if (!a2 && o->hp < 14) {                                  /* MM4 hp 0 (bar 14): $9E -> $49 -> $A2 */
            o->hp = 13; o->phase = P_HANDOFF;                      /* the transform; $49 runs next frame */
            anim_step(o, m);
            o->cls = (uint8_t)(0x10 | (b4w_contact(T_R1) & 0x0F));
            return;
        }
        if (a2 && r == B4W_KILLED) {                              /* $4A (35:$B2EB) */
            SOUND(0xF2);
            burst(o);
            o->phase = P_DEAD_WAIT; o->hidden = 1; o->cls = 0; o->hp = -1;
            W(O_HP + 8, 0xFF);
            TRACE("[roach] frame %u roach 2 down: $4A\n", (unsigned)cyc_ring_frame);
            return;
        }
    }
    body(o);
    if (o->phase >= P_DEAD_WAIT) return;
    if (inert && !(m[SR_FL] & FL_INERT)) inert = 0;
    o->cls = inert ? 0 : (uint8_t)(0x10 | (b4w_contact(a2 ? T_R2 : T_R1) & 0x0F));
    if (inert) { o->hidden = 1; return; }                         /* MM4: no anim step while inert */
    anim_step(o, m);
}

/* ---- the collapsing floors ($45, 35:$B32C) ------------------------------------------------ */
/* the 67-byte record 35:$B480 (write-buffer packets [hi, lo, n - 1, tiles...], $FF ends) into the
 * nametable of MM4 screen page (MM4 $2000 = the room's page in MM6's horizontal nametable) */
static void stamp(int page)
{
    int dp = page - R(0x57);
    if (dp < 0 || dp > 1 || cyc_mod_isolated()) return;
    size_t nt = (size_t)((R(0xFA) + dp) & 1) * 0x400u;
    unsigned i = 0;
    while (i < 67) {
        uint8_t hi = r35(0xB480u + i);
        if (hi == 0xFF) break;
        unsigned a = (unsigned)(hi << 8 | r35(0xB481u + i)) & 0x3FF, n = r35(0xB482u + i) + 1u;
        uint8_t buf[32];
        for (unsigned j = 0; j < n && j < 32; ++j) buf[j] = r35(0xB483u + i + j);
        cyc_mod_ciram_upload(nt + a, buf, n > 32 ? 32 : n);
        i += 3 + n;
    }
}
static void ai_floor(Obj *o)
{
    /* phase: 0 intact, 1 cracking (timer = MM4 ent_hp), 2 falling; aux = anim clock */
    W(O_INBOX + o->slot, 0);
    int page = px(o->x) >> 8, pxp = player_x() - page * 256;
    if (o->phase == 0 && pxp == 0x40) {
        uint8_t *m = sr();
        if (!(m[SR_STAMP] & 1)) { stamp(page); m[SR_STAMP] |= 1; }
        o->phase = 1; o->timer = 0x1F; o->aux = 0;
        TRACE("[roach] frame %u floor at x %d cracks\n", (unsigned)cyc_ring_frame, px(o->x) & 255);
    } else if (o->phase == 1) {
        if (--o->timer == 0) { o->phase = 2; o->aux = 0; o->vy = 0; }
    }
    if (o->phase == 2) {                                          /* entity_process_y_vel: move, then gravity */
        o->y += o->vy;
        o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        if (px(o->y) >= 0xD0) {                                   /* the puff ($80 sub $62) */
            o->phase = 3; o->aux = 0;
        }
    }
    o->cls = o->phase < 3 ? 0x50 : 0;
    int sub = o->phase == 0 ? 0xAA : o->phase == 1 ? 0xAB : o->phase == 2 ? 0xAC : 0x62;
    if (o->phase == 3 && o->aux >= en_anim_len(o, 0x62)) { o->fate = 2; return; }
    en_anim(o, sub, o->aux, o->phase != 3);
    o->aux = o->aux < 255 ? o->aux + 1 : 255;
}

/* ---- lookups ------------------------------------------------------------------------------ */
static void ai(Obj *o)
{
    if (o->stage != C3) { o->fate = 2; return; }
    int role = o->phase & 0xF0;
    if (o->slot != 8 && role == R_SHOT) { ai_shot(o); return; }
    if (o->slot != 8 && role == R_FIRE) { ai_fire(o); return; }
    ai_body(o);
}
AiFn b4w_roach_ai(uint8_t type)
{
    if (type == T_R1) return ai;
    if (type == T_FLOOR) return ai_floor;
    return NULL;
}
/* the anims the $9E kind shows besides its spawn anim (types whose anim bank $DFFA holds them) */
int b4w_roach_anims(int type, uint8_t *types, uint8_t *subs, int cap)
{
    static const uint8_t k_r1[][2] = {
        {T_R1, 0x5C}, {T_R1, 0x5D}, {T_R2, 0x50}, {T_R2, 0x51}, {T_R2, 0x52}, {T_R2, 0x53}, {T_R2, 0x55},
        {T_R2, 0x56}, {T_R2, 0x57}, {T_R2, 0x58}, {T_R2, 0x59}, {T_R2, 0x5A}, {T_R2, 0x5B}, {T_R2, 0x5E},
        {T_R2, 0x5F}, {T_AIMED, 0x32}, {T_FAN, 0x08}, {T_FIRE, 0x19},
    };
    static const uint8_t k_fl[][2] = { {T_FLOOR, 0xAB}, {T_FLOOR, 0xAC}, {T_PUFF, 0x62} };
    int n = 0;
    if (type == T_R1) for (unsigned i = 0; i < sizeof k_r1 / 2 && n < cap; ++i) { types[n] = k_r1[i][0]; subs[n++] = k_r1[i][1]; }
    if (type == T_FLOOR) for (unsigned i = 0; i < sizeof k_fl / 2 && n < cap; ++i) { types[n] = k_fl[i][0]; subs[n++] = k_fl[i][1]; }
    return n;
}
/* frame end on Cossack 3: the walk-in's x (MM4 state $10 snaps him to $40) */
void b4w_roach_frame(int k)
{
    if (k != C3) return;
    uint8_t *m = sr();
    if (!(m[SR_FL] & 0x80) || !(m[SR_FL] & FL_WALK)) return;
    int page = m[SR_PAGE];
    if (en_slot_kind(8) != T_R1) { m[SR_FL] &= (uint8_t)~FL_WALK; return; }
    if (player_x() - page * 256 > 0x40) {
        W(O_XPAGE, page); W(O_X, 0x40); W(O_XSUB, 0);
        m[SR_FL] &= (uint8_t)~FL_WALK;
        pad(0, 0);
        TRACE("[roach] frame %u walk-in done (x $40)\n", (unsigned)cyc_ring_frame);
    }
}
