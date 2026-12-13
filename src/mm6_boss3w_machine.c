/* [W3b] Mega Man 3's Wily Machine 3 (Wily 5, MM3 stage $10 screen 1) and the scene after it, on the
 * MM3 fortress-boss base (mm6_boss3w.h). Research: tools/crossover/mm3/MM3_ENDGAME_BOSSES.md 5.5,
 * MM3_ENDGAME_STAGES.md 5.7; MM3 disassembly bank12_fortress_bosses.asm (wily_machine_a / _b).
 *
 * Objects (the room's spawn list, MM3 slots in brackets): $82 controller [$1F] (the turret, hidden in
 * form 1, the form-2 target; it takes MM6 slot 8 for the bar), $83 form-1 target [$1E], $84 feet
 * [$1A/$1B] (invisible contact boxes), $88/$85 left legs [$1D/$19], $89/$86 right legs [$1C/$18],
 * $87 body part [$17]. Children are spawned as $82 and told apart by O_PHASE (ROLE_*): the ball
 * ($E4), the bomb ($E6), the target's pellets, explosions, the turret's contact box (hitbox $18 at
 * y + 24) and the scene's figure ($EE). Each part keeps its MM3 var3 (the x it had at the intro) in
 * O_AUX and its leg anim state in O_TIMER; the controller publishes the move handler it ran this
 * frame (SR_MV / SR_MV1 / SR_CR) and each part applies its own share of it (MM3 writes the parts'
 * fields from the controller; same arithmetic). Screen x = var3 + $100 - offset (hidden when that
 * is off the screen, as wily_machine_a's post block).
 *
 * The body is BG art 512 px wide: virtual nametable 0 blank, virtual nametable 1 = metatile screen
 * $1A of geometry bank $0D (read from the ROM: $AF00 grid, $B700 metatiles, $BB00 tiles, $BF00
 * palettes). MM6 has one free CIRAM page ($400): b3w_machine_frame draws the 33 visible virtual
 * columns there as a ring (virtual column v at page column v & 31) and the layer shows it with three
 * bands (mm6_layer4.c mod-written splits): the stage above line $5E; from line $5E the page from
 * pixel row 58 at x = offset & 255 (MM3: NT $6B, row 58, fine x $6A); from line 174 the stage's
 * row 22 at x 0 (irq_cutscene_secondary). The form-1 NT patch (wily_machine_b_nt_data) is applied
 * to the virtual image once the target is down.
 *
 * Stage RAM (Wily 5: all 16 bytes): see SR_*. Tables read at run time from bank $12 (ROM offsets
 * $24000 + addr - $A000): A_* below. */
#include "mm6_boss3w.h"
#include "mm6_enemies.h"
#include "mm6_boss2w.h"
#include "mm6_layer4.h"
#include "mm6_music.h"
#include "cyc_core.h"
#include "cyc_mod.h"
#include "cyc_ring.h"   /* trace only: the frame number */
#include <stdio.h>
#include <string.h>

enum { T_CTRL = 0x82, T_TARGET = 0x83, T_FOOT = 0x84, T_LEG2L = 0x85, T_LEG2R = 0x86, T_BODY = 0x87,
       T_LEG1L = 0x88, T_LEG1R = 0x89 };
enum {                                   /* bank $12 */
    A_NT = 0xAD4D,                       /* wily_machine_b_nt_data: [hi, lo, n-1, tiles...] .. $FF */
    A_YSUB = 0xAD8E, A_YPIX = 0xAD9E,    /* the ball's turning vector: y = YPIX.YSUB (names swapped in the */
    A_XSUB = 0xADAE, A_XPIX = 0xADBE,    /* disassembly), x = XPIX.XSUB, 16 steps */
    A_DELAY = 0xADCE, A_BOMBX = 0xADD4,  /* bomb delays 50/60/.., x offsets -32/+32 */
    A_PELX = 0xADDA, A_PELY = 0xADDD,    /* the 3 pellets' offsets */
};
enum { GEO_BANK = 0x0D, BODY_SCREEN = 0x1A };
enum { SR_ST, SR_OFFL, SR_OFFH, SR_LINE, SR_H, SR_V1, SR_V2, SR_SAVEH, SR_K, SR_FORM, SR_MV, SR_MV1,
       SR_CR, SR_PAGE, SR_T, SR_SC };
enum { ST_WAIT, ST_BAR, ST_FIGHT, ST_DYING, ST_SCENE, ST_DONE };
enum { FORM1 = 1, FORM_REFILL = 2, FORM2 = 3 };
enum { ROLE_CTRL = 1, ROLE_BALL = 0x10, ROLE_BOMB = 0x20, ROLE_PELLET = 0x30, ROLE_EXPL = 0x40,
       ROLE_FIG = 0x50, ROLE_BOX = 0x60, ROLE_BURST = 0x70 };
enum { MV_NONE = 0xFF };

static uint8_t *sr(void) { return en_stage_ram(); }
static int s_ran;                      /* the boss AI ran this frame (frame-local, not state) */
static int off_now(void) { return sr()[SR_OFFL] | (sr()[SR_OFFH] & 1) << 8; }
static void off_set(int v) { v &= 0x1FF; sr()[SR_OFFL] = (uint8_t)v; sr()[SR_OFFH] = (uint8_t)(v >> 8); }
static int page_x(void) { return sr()[SR_PAGE] << 8; }
static int player_sx(void) { int x, y; en_player_pos(&x, &y); return x - page_x(); }
static int player_y(void) { int x, y; en_player_pos(&x, &y); return y; }
static uint8_t rd12(unsigned a) { return b3w_rd(0x12, a); }
static int hitbox_of(int hb)              /* MM3 hitbox index -> the MM6 hitbox id (fixed $FC23 w, $FC03 h) */
{
    return en_hitbox(2 * b3w_rd(0x1F, 0xFC23u + (unsigned)(hb & 0x1F)), 2 * b3w_rd(0x1F, 0xFC03u + (unsigned)(hb & 0x1F)));
}
/* screen x of MM3 var3 v at the current offset, -1 when off the screen */
static int screen_x(int v) { int s = v + 0x100 - off_now(); return s >= 0 && s <= 0xFF ? s : -1; }
static void place(Obj *o, int sx) { o->x = (int32_t)((px(o->x) & ~0xFF) + (sx < 0 ? 0x80 : sx)) << 8; }   /* (its own page) */

/* ---- the layer and the canvas ---------------------------------------------------------- */
static uint8_t geo(unsigned a) { return b3w_rd(GEO_BANK, a); }
static void body_cell(int row, int col, uint8_t *tile, uint8_t *pal)
{
    unsigned mt = geo(0xAF00u + BODY_SCREEN * 64u + (unsigned)((row >> 2) * 8 + (col >> 2)));
    unsigned sub = geo(0xB700u + mt * 4u + (unsigned)(((row >> 1) & 1) * 2 + ((col >> 1) & 1)));
    *tile = geo(0xBB00u + 0x100u * (unsigned)((row & 1) * 2 + (col & 1)) + sub);
    *pal = geo(0xBF00u + sub) & 3;
}
void b3w_machine_frame(int k)
{
    (void)k;
    if (!s_ran) return;                                           /* (the stage RAM is ours only then) */
    s_ran = 0;
    uint8_t *m = sr();
    int play = R(O_TYPE + SCROLL_SLOT) == 0x80 || R(O_TYPE) == 0x03 || R(O_TYPE) == 0x04;
    if (play && m[SR_ST] == ST_SCENE && m[SR_V1]) {               /* the scene's x (1 px a frame, as MM3) */
        W(O_X, m[SR_K]); W(O_XSUB, 0); W(O_XPAGE, m[SR_PAGE]);
        return;
    }
    if (!play || m[SR_ST] < ST_FIGHT || m[SR_ST] > ST_DYING) return;
    static uint8_t nt[30][32], pl[15][16];          /* the virtual NT1, rebuilt each frame (not state) */
    for (int r = 0; r < 30; ++r)
        for (int c = 0; c < 32; ++c) { uint8_t t, p; body_cell(r, c, &t, &p); nt[r][c] = t; pl[r >> 1][c >> 1] = p; }
    if (m[SR_FORM] >= FORM_REFILL)                  /* the broken front */
        for (unsigned i = 0; i < 128;) {
            uint8_t hi = rd12(A_NT + i);
            if (hi == 0xFF) break;
            unsigned a = (unsigned)hi << 8 | rd12(A_NT + i + 1), n = rd12(A_NT + i + 2) + 1u;
            int r = (int)((a - 0x2400u) / 32), c = (int)((a - 0x2400u) % 32);
            for (unsigned j = 0; j < n; ++j)
                if (r >= 0 && r < 30 && c + (int)j < 32) nt[r][c + (int)j] = rd12(A_NT + i + 3 + j);
            i += 3 + n;
        }
    b2w_canvas_clear(0);
    int c0 = off_now() >> 3, f = off_now() & 7;
    for (int j = 0; j <= 32; ++j) {                  /* j = 32 last: the right edge's column wins */
        int v = (c0 + j) & 63, pc = v & 31;
        for (int r = 7; r < 22; ++r) {
            b2w_canvas_put(pc, r, v < 32 ? 0 : nt[r][v - 32]);
            if (pc & 1) continue;
            /* with c0 even the 33rd column's 16 px cell is the left column's (c0 + 1, x 8..15 - f: the
             * first 8 px are masked): the ring has one attribute for both, so the cell that shows more
             * non-blank pixels keeps its palette (MM3 has two nametables and no such clash) */
            if (j == 32 && !(c0 & 1) && (r & 1) == 0) {
                int vl = (c0 + 1) & 63, nl = 0, nr = 0;
                for (int rr = r; rr < r + 2 && rr < 22; ++rr) {
                    nl += vl >= 32 && nt[rr][vl - 32] ? 8 - f : 0;
                    nr += v >= 32 && nt[rr][v - 32] ? f : 0;
                }
                if (nl > nr) continue;
            } else if (j == 32 && !(c0 & 1)) continue;
            b2w_canvas_pal(pc >> 1, r >> 1, v < 32 ? 0 : pl[r >> 1][(v - 32) >> 1]);
        }
    }
    b2w_canvas_upload(0);
}
static void ask_layer(int k)
{
    Mm6x4Layer l;
    memset(&l, 0, sizeof l);
    l.top = 0; l.screen = -1; l.nsplit = 2;
    l.split[0].line = sr()[SR_LINE]; l.split[0].layer = 1; l.split[0].y = 58; l.split[0].x = (uint8_t)off_now();
    l.split[1].line = 174; l.split[1].layer = 0; l.split[1].y = 176; l.split[1].cam = 1;
    mm6x4_layer(k, &l);
}

/* ---- helpers ------------------------------------------------------------------------------ */
static int spawn(Obj *o, int role, int sx, int y, int right)
{
    int s = en_spawn(o->stage, T_CTRL, page_x() + (sx & 0xFF), y, right);
    if (s >= 0) W(O_PHASE + s, role);
    return s;
}
static void bg_black(void) { for (int i = 4; i < 16; ++i) W(0x0360 + i, 0x0F); W(0x46, 1); }
/* the scene's input: MM6 runs the player (slot 0) after the objects, from held $40 / new $42 and what
 * 3F:E41C derived from them before the loop (direction $99 = $40 & $0F, jump press $9A = $42 & $80) */
static void pad(uint8_t held, uint8_t pressed)
{
    W(0x40, held); W(0x42, pressed); W(0x41, 0); W(0x43, 0);
    W(0x99, held & 0x0F); W(0x9A, pressed & 0x80); W(0x9E, 0);
}
static int airborne(void) { return R(0x94) == 7; }

/* ---- the controller ($E3) ---------------------------------------------------------------- */
/* one move handler (wily_machine_b_routine_ptr h0-h9): the offset / line part here, the parts' share
 * published in SR_MV / SR_MV1 / SR_CR */
static void move(Obj *o)
{
    uint8_t *m = sr();
    int h = m[SR_H], v1 = m[SR_V1], even = !(v1 & 1);
    m[SR_MV] = (uint8_t)h; m[SR_MV1] = (uint8_t)v1; m[SR_CR] = 0;
    if (h == 8) {                                                 /* crouch */
        if (m[SR_LINE] != 0x5A) {
            m[SR_LINE] += 2; m[SR_CR] = 2;
            if (m[SR_LINE] == 0x5A) m[SR_V1] = 0x1E;
            o->y += 2 << 8;
        }
        if (!--m[SR_V1]) m[SR_H] = 9;
        return;
    }
    if (h == 9) {                                                 /* rise */
        o->y -= 2 << 8;
        m[SR_LINE] -= 2; m[SR_CR] = (uint8_t)-2;
        if (m[SR_LINE] == 0x3A) { m[SR_V1] = 0x40; m[SR_H] = m[SR_SAVEH]; }
        return;
    }
    if (h == 1 && even) off_set(off_now() + 1);
    if (h == 5 && even) off_set(off_now() - 1);
    /* wily_machine_a_move_timer_dec */
    if (--m[SR_V1]) return;
    m[SR_V1] = 0x40;
    h = (h + 1) & 7;
    if (h == 0) { if (off_now() != 0xC0) h = 4; }
    else if (h == 4) { if (off_now() != 0x140) h = 0; }
    else { m[SR_H] = (uint8_t)h; return; }
    m[SR_H] = (uint8_t)h;
    if (m[SR_FORM] == FORM2) { m[SR_SAVEH] = (uint8_t)h; m[SR_H] = 8; }   /* $1E gone: crouch */
}
static void fire(Obj *o)
{
    uint8_t *m = sr();
    int sx = screen_x(0x80) >= 0 ? screen_x(0x80) : px(o->x) - page_x(), dx = player_sx() - sx;
    if (dx < 0) dx = -dx;
    if (m[SR_FORM] != FORM2) {                                    /* $1E active */
        if (m[SR_FORM] != FORM1 || screen_x(0x80) < 0) return;   /* $1E drawn (its var3 $80; hidden once its hp ran out) */
        if (m[SR_V2]) { --m[SR_V2]; return; }
        if (dx < 0x48) return;
        int s = spawn(o, ROLE_BALL, sx, 0xA8, 0);
        if (s < 0) return;
        m[SR_V2] = 0xB4;
        int vx, vy, px_, py_;
        en_player_pos(&px_, &py_);
        b2w_aim(page_x() + sx, 0xA8, px_, py_, 0x100, &vx, &vy);
        en_set_speed(s, vx, vy);
        W(O_AUX + s, 2); W(O_TIMER + s, 0);                      /* var1 = 2; var2 (O_HP) on its first frame */
        --m[SR_V2];
        return;
    }
    if (m[SR_V2]) { --m[SR_V2]; return; }
    int k = m[SR_K] % 6;
    int bx = (sx + (int8_t)rd12(A_BOMBX + (unsigned)k)) & 0xFF;
    int s = spawn(o, ROLE_BOMB, bx, px(o->y) + 12, 0);
    m[SR_V2] = rd12(A_DELAY + (unsigned)k);
    m[SR_K] = (uint8_t)((k + 1) % 6);
    if (s < 0) return;
    int d = player_sx() - bx, right = d > 0;
    if (d < 0) d = -d;
    int v = d * 256 / 36;                                         /* divide_16bit: there in 36 frames */
    en_set_speed(s, right ? v : -v, -0x400);
    W(O_FLAGS + s, R(O_FLAGS + s) | (right ? 0x40 : 0));
}
static void start_fight(Obj *o)
{
    uint8_t *m = sr();
    m[SR_ST] = ST_FIGHT; m[SR_LINE] = 0x3A; m[SR_V1] = 0x40; m[SR_V2] = 0x32; m[SR_H] = 0;
    m[SR_FORM] = FORM1; m[SR_K] = 0; m[SR_MV] = MV_NONE;
    off_set(0x40);
    spawn(o, ROLE_BOX, 0x80, 0x80, 0);
    if (en_trace()) fprintf(stderr, "[wm3] fight starts\n");
}
/* the boss death (bank $1C check_weapon_hit_boss_death_sound): slots $1F..$10 become explosions $5B
 * from the boss at the fixed bank's velocities ($D7E1/$D7F1/$D801/$D811 + slot: an outer ring of 3.00
 * ($10-$17) and an inner one of 1.50 ($18-$1F), moved as they are, routine $10); WM3's death branch
 * then makes slot $10's anim $6D: Wily's figure, going straight up. MM6 has 13 free slots for 16:
 * the outer ring and the figure first, then the inner ring's axes, then its diagonals as room allows */
static void burst(Obj *o, int sx, int sy, int fig)
{
    static const uint8_t k_order[16] = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
                                        0x18, 0x1A, 0x1C, 0x1E, 0x19, 0x1B, 0x1D, 0x1F};
    for (int i = 0; i < 16; ++i) {
        unsigned y = k_order[i];
        if (y == 0x10 && !fig) continue;
        int s = spawn(o, ROLE_BURST | (int)(y & 15), sx, sy, 0);
        if (s < 0) break;
        int vx = (int8_t)b3w_rd(0x1E, 0xD7F1u + y) * 256 + b3w_rd(0x1E, 0xD7E1u + y);
        int vy = (int8_t)b3w_rd(0x1E, 0xD811u + y) * 256 + b3w_rd(0x1E, 0xD801u + y);
        en_set_speed(s, vx, vy);
    }
}
/* MM3's wait for the explosion pieces (routine $10: x / y + speed, gone when either leaves 0-255): the
 * frames until the last of entries first..last leaves, from (x, y). MM6 cannot hold all 16 pieces and
 * lags with the ones it has, so the waits count MM3's pieces, not the drawn ones */
static int pieces_time(int x, int y, int first, int last)
{
    int worst = 0;
    for (int e = first; e <= last; ++e) {
        unsigned i = 0x10u + (unsigned)e;
        int vx = (int8_t)b3w_rd(0x1E, 0xD7F1u + i) * 256 + b3w_rd(0x1E, 0xD7E1u + i);
        int vy = (int8_t)b3w_rd(0x1E, 0xD811u + i) * 256 + b3w_rd(0x1E, 0xD801u + i);
        int px_ = x << 8, py_ = y << 8, t = 0;
        while (t < 255 && px_ >= 0 && px_ < 0x10000 && py_ >= 0 && py_ < 0x10000) { px_ += vx; py_ += vy; ++t; }
        if (t > worst) worst = t;
    }
    return worst;
}
static int bursting(void) __attribute__((unused));
static int bursting(void)                                         /* victory_explosion_check: any left */
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (R(O_TYPE + s) == R(O_TYPE + 8) && s != 8 && (R(O_PHASE + s) & 0xF0) == ROLE_BURST) return 1;
    return 0;
}
static void die(Obj *o)
{
    uint8_t *m = sr();
    m[SR_ST] = ST_DYING; m[SR_T] = 0; m[SR_SC] = 0; m[SR_MV] = MV_NONE; m[SR_V2] = 0;
    o->hp = 0; o->cls = 0;
    bg_black();
    SOUND(0xF2);                                                  /* MM3: music stop */
    mm6_music_mm3_scene(0xF2); mm6_music_mm3_scene(0x17);         /* MM3 driver: stop, SFX_DEATH $17 (as b3w_boss_death) */
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)                 /* the parts' slots become the explosions */
        if (s != o->slot && R(O_TYPE + s)) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); }
    int bx = screen_x(o->aux) < 0 ? 0x80 : screen_x(o->aux);
    burst(o, bx, px(o->y), 1);
    m[SR_T] = (uint8_t)pieces_time(bx, px(o->y), 0, 15);
    if (en_trace()) fprintf(stderr, "[wm3] frame %u form 2 down at (%d,%d): pieces gone in %d\n", (unsigned)cyc_ring_frame, bx, px(o->y), m[SR_T]);
}
/* MM6's teleport out on slot 0 (as mm6_enemies3_magnet.c's break_beam_out / mm6_wily2.c's beam_out):
 * MM3 player state $0D; its rise ends with $F0 = 1, which mm6_wily3.c chains to the map */
static void beam_out(void)
{
    int air = R(0x05C8) != 0 || R(0x05B1) != 0 || R(0x94) > 2;
    W(0x060D, 0); W(0x0624, 0);
    W(0x05DF, 0); W(0x05F6, 0); W(0x05B1, 0); W(0x05C8, 0);
    W(O_CONT_HI, 0x92); W(O_CONT_LO, air ? 0x08 : 0x3A);
}
/* player_auto_walk (state $14). MM3 moves him 1 px a frame (inc / dec ent_x_px): his x is kept in
 * SR_K and written over MM6's own walk at the frame's end (b3w_machine_frame); the pad gives the anims */
enum { SR_PX = SR_K, SR_FORCE = SR_V1 };
static void scene(Obj *o)
{
    uint8_t *m = sr();
    static int s_last = -1;                                       /* (trace only) */
    if (!m[SR_FORCE]) { m[SR_FORCE] = 1; m[SR_PX] = (uint8_t)player_sx(); }
    int x = m[SR_PX];
    if (en_trace() && s_last != m[SR_SC]) { s_last = m[SR_SC]; fprintf(stderr, "[wm3] frame %u scene step %d player x %d\n", (unsigned)cyc_ring_frame, m[SR_SC], x); }
    switch (m[SR_SC]) {
    case 0:                                                       /* to x $50 */
        if (x != 0x50) { pad(x < 0x50 ? 0x01 : 0x02, 0); m[SR_PX] = (uint8_t)(x < 0x50 ? x + 1 : x - 1); }
        if (m[SR_PX] == 0x50) { m[SR_SC] = 1; m[SR_T] = 120; spawn(o, ROLE_FIG, 0xC0, 0, 0); }
        break;
    case 1:                                                       /* 120 f, facing right (HFLIP) */
        pad(m[SR_T] == 120 ? 0x01 : 0, 0);
        if (!--m[SR_T]) m[SR_SC] = 3;
        break;
    case 3:                                                       /* 1 px a frame to x $A0 */
        pad(0x01, 0); m[SR_PX] = (uint8_t)(x + 1);
        if (m[SR_PX] == 0xA0) { m[SR_SC] = 4; m[SR_T] = 60; }   /* the figure's $6E */
        break;
    case 4:                                                       /* 60 f, then the jump */
        pad(0, 0);
        if (!--m[SR_T]) { m[SR_SC] = 6; pad(0x82, 0x80); m[SR_MV] = (uint8_t)player_y(); m[SR_CR] = 0; m[SR_PX] = (uint8_t)(x - 1); }
        break;
    case 6:                                                       /* drifting left 1 px a frame until he lands */
        pad(0x82, 0); m[SR_PX] = (uint8_t)(x - 1);
        if (player_y() < m[SR_MV] - 4) m[SR_CR] = 1;
        else if (m[SR_CR] && player_y() >= m[SR_MV]) { m[SR_SC] = 7; m[SR_T] = 120; pad(0, 0); }
        break;
    case 7:                                                       /* 120 f, then teleport ($0D) */
        pad(0, 0);
        if (!--m[SR_T]) {
            m[SR_ST] = ST_DONE; m[SR_FORCE] = 0;
            W(0x0642, 0);
            beam_out();
            if (en_trace()) fprintf(stderr, "[wm3] Wily 5 ends: teleport out\n");
        }
        break;
    }
}
static void ai_ctrl(Obj *o)
{
    s_ran = 1;
    uint8_t *m = sr();
    if (o->phase == 0) {                                          /* (list spawn / restart) */
        memset(m, 0, EN_STAGE_RAM);
        m[SR_PAGE] = (uint8_t)(px(o->x) >> 8); m[SR_MV] = MV_NONE;
        o->phase = ROLE_CTRL; o->aux = 0x80;
    }
    o->right = 0;
    o->hidden = 1; o->cls = 0;
    int sx = screen_x(o->aux);
    switch (m[SR_ST]) {
    case ST_WAIT: {
        int x, y; en_player_pos(&x, &y);
        place(o, -1);
        if ((x >> 8) != m[SR_PAGE] || airborne() || y < 0x20) return;
        o->slot = b3w_to_slot8(o->slot);
        b3w_start_bar(o);
        mm6_music_mm3(0x0D);
        m[SR_ST] = ST_BAR;
        if (en_trace()) fprintf(stderr, "[wm3] bar\n");
        return;
    }
    case ST_BAR:
        place(o, -1);
        b3w_lock_input(1);
        if (b3w_fill_bar(o)) { b3w_lock_input(0); start_fight(o); }
        return;
    case ST_FIGHT:
        move(o);
        if (m[SR_ST] != ST_FIGHT) return;
        fire(o);
        sx = screen_x(o->aux);
        place(o, sx);
        if (m[SR_FORM] == FORM_REFILL) {                          /* wily_machine_b_fire_delay */
            if (!(m[SR_T]++ & 3)) {
                SOUND(0x31);
                if (++o->hp >= 0x1B) { o->hp = 0x1B; m[SR_FORM] = FORM2; if (en_trace()) fprintf(stderr, "[wm3] form 2\n"); }
            }
        } else if (m[SR_FORM] == FORM2 && sx >= 0) {
            o->hidden = 0;
            o->cls = 0x10; o->hitbox = (uint8_t)hitbox_of(0x02);
            int h = b3w_hits(o, 0xE3, B3W_WM3);
            if (h == B3W_KILLED) { die(o); break; }
        }
        if (!o->hidden) en_anim(o, 0x6B, R(0xF3), 1);
        break;
    case ST_DYING:                                                /* player_victory (state $0C) */
        place(o, sx);
        o->hidden = 1;
        /* Wily 5+: colour 0 ($0610) ^ $2F every 8 frames until the music starts, then until it is $0F */
        if (!(R(0xF3) & 7) && (!m[SR_V2] || R(0x0360) != 0x0F)) { W(0x0360, R(0x0360) ^ 0x2F); W(0x46, 1); }
        if (!m[SR_V2]) {
            if (!--m[SR_T]) {                                     /* MUSIC_VICTORY, 255 f */
                mm6_music_mm3(0x38); m[SR_V2] = 1; m[SR_T] = 0xFF;
                if (en_trace()) fprintf(stderr, "[wm3] frame %u explosions gone: victory music\n", (unsigned)cyc_ring_frame);
            }
        } else if (!--m[SR_T]) {
            m[SR_ST] = ST_SCENE; m[SR_SC] = 0; m[SR_T] = 0; m[SR_V1] = 0;   /* (the empty bar stays, as MM3's) */
        }
        break;
    case ST_SCENE:
        place(o, -1);
        scene(o);
        break;
    default:
        place(o, -1);
        return;
    }
    if (m[SR_ST] == ST_FIGHT || m[SR_ST] == ST_DYING) ask_layer(o->stage);
}

/* ---- children ----------------------------------------------------------------------------- */
static void ai_child(Obj *o)
{
    uint8_t *m = sr();
    int role = o->phase & 0xF0;
    if (m[SR_ST] >= ST_DYING && role != ROLE_EXPL && role != ROLE_FIG && role != ROLE_BURST) { o->fate = 2; return; }
    switch (role) {
    case ROLE_BALL: {                                             /* $E4 */
        if (!(o->phase & 1)) { o->phase |= 1; o->hp = 2; }        /* (init_obj sets O_HP on the first frame) */
        o->cls = 0xD4; o->hitbox = (uint8_t)hitbox_of(0x80);
        o->x += o->vx; o->y += o->vy;
        int s = o->timer & 15;
        o->y += (int8_t)rd12(A_YPIX + (unsigned)s) * 256 + rd12(A_YSUB + (unsigned)s);
        o->x += (int8_t)rd12(A_XPIX + (unsigned)s) * 256 + rd12(A_XSUB + (unsigned)s);
        if (!--o->aux) {
            o->timer = (o->timer + 1) & 15;
            if (!o->timer) o->hp = (o->hp + 1) & 0xFF;
            o->aux = o->hp;
        }
        if (o->y < 0 || o->y >= 0xF0 << 8) { o->fate = 2; return; }
        en_anim(o, 0x61, R(0xF3), 1);
        break;
    }
    case ROLE_BOMB:                                               /* $E6: apply_y_speed, x at xvel */
        o->cls = 0xD4; o->hitbox = (uint8_t)hitbox_of(0x80);
        o->y += o->vy; en_gravity3(o);
        o->x += o->vx;
        if (o->y >= 0xF0 << 8) { o->fate = 2; return; }
        en_anim(o, 0x58, 0, 0);
        break;
    case ROLE_PELLET: case ROLE_EXPL: {                           /* anim $59 / $5B once */
        int id = role == ROLE_PELLET ? 0x59 : 0x5B;
        o->cls = 0;
        if (o->timer >= en_anim_len(o, id) - 1) { o->fate = 2; return; }
        en_anim(o, id, o->timer++, 0);
        break;
    }
    case ROLE_BURST:                                              /* routine $10: on at its speed (off screen: gone) */
        o->cls = 0;
        o->x += o->vx; o->y += o->vy;
        if (o->y < 0 || o->y >= 0xF8 << 8) { o->fate = 2; return; }
        en_anim(o, (o->phase & 15) == 0 ? 0x6D : 0x5B, o->timer++, 1);
        break;
    case ROLE_FIG:                                                /* $EE break_man_descend */
        o->cls = 0;
        if (o->aux == 0) {
            o->y += 4 << 8;
            if (px(o->y) >= 0xA8) { o->y = 0xA8 << 8; o->aux = 1; }
            en_anim(o, 0x6D, 0, 0);
        } else if (m[SR_SC] >= 4) {                               /* $6E: 16 f on frame 0, then it plays */
            if (o->aux == 1) { o->aux = 2; o->timer = 0; }
            if (o->aux == 2 && ++o->timer >= 16) { o->aux = 3; o->timer = 0; }
            en_anim(o, 0x6E, o->aux == 2 ? 0 : o->timer++, 0);
        } else en_anim(o, 0x6C, R(0xF3), 1);
        break;
    case ROLE_BOX: {                                              /* the turret's contact box (hitbox $18 at y + 24) */
        o->hidden = 1;
        int sx = screen_x(0x80);
        if (m[SR_ST] != ST_FIGHT || sx < 0) { o->cls = 0; place(o, -1); o->y = 0x80 << 8; break; }
        place(o, sx);
        o->y = R(O_Y + 8) << 8; o->y += 24 << 8;
        o->cls = (uint8_t)(0xD0 | (b3w_row(B3W_T_CONTACT, 0xE3) & 15)); o->hitbox = (uint8_t)hitbox_of(0x18);
        break;
    }
    default: o->fate = 2; break;
    }
}
static void ai_82(Obj *o) { if (o->phase >= 0x10) ai_child(o); else ai_ctrl(o); }

/* ---- the parts ---------------------------------------------------------------------------- */
static int left_part(const Obj *o, int t) { return t == T_LEG1L || t == T_LEG2L || (t == T_FOOT && o->aux < 0x80); }
static void ai_part(Obj *o)
{
    uint8_t *m = sr();
    int t = o->kd->type, leg = t == T_LEG1L || t == T_LEG2L || t == T_LEG1R || t == T_LEG2R;
    if (!(o->phase & 0x80)) { o->aux = px(o->x) & 0xFF; o->phase = 0x80; o->timer = 0; }
    o->right = t == T_LEG1R || t == T_LEG2R;
    if (m[SR_ST] >= ST_DYING) {                                   /* the generic death: explosions */
        o->fate = !o->hidden && screen_x(o->aux) >= 0 && t != T_FOOT ? 5 : 2;
        return;
    }
    /* this frame's move (the controller ran first) */
    if (m[SR_ST] == ST_FIGHT && m[SR_MV] != MV_NONE) {
        int h = m[SR_MV], v1 = m[SR_MV1], even = !(v1 & 1), mid = v1 == 0x20, L = left_part(o, t), foot = t == T_FOOT;
        int dx = 0, dy = 0, da = 0;
        switch (h) {
        case 0: if (L) { dx = -even; if (foot) dy = -1; if (leg && mid) da = 1; } break;
        case 1: if (leg || foot) dx = even; if (foot && L) dy = 1; if (leg && mid) da = L ? -1 : 1; break;
        case 2: if (!L && (leg || foot)) { dx = -even; if (foot) dy = -1; if (leg && mid) da = -1; } break;
        case 3: if (!L && foot) dy = 1; break;
        case 4: if (!L && (leg || foot)) { dx = even; if (foot) dy = -1; if (leg && mid) da = 1; } break;
        case 5: if (leg || foot) dx = -even; if (foot && !L) dy = 1; if (leg && mid) da = L ? 1 : -1; break;
        case 6: if (L && (leg || foot)) { dx = even; if (foot) dy = -1; if (leg && mid) da = -1; } break;
        case 7: if (L && foot) dy = 1; break;
        default: if (!foot) dy = (int8_t)m[SR_CR]; break;
        }
        o->aux = (o->aux + dx) & 0xFF; o->y += dy * 256; o->timer = (o->timer + da) & 0xFF;
    }
    int sx = m[SR_ST] >= ST_FIGHT ? screen_x(o->aux) : -1;
    place(o, sx);
    o->hidden = sx < 0;
    o->cls = 0;
    if (t == T_FOOT) {                                            /* the pole: behind the BG (flags $B4), contact 4 */
        W(O_FLAGS + o->slot, R(O_FLAGS + o->slot) | 0x20);
        if (!o->hidden) { o->cls = (uint8_t)(0xD0 | (b3w_row(B3W_T_CONTACT, 0xED) & 15)); o->hitbox = (uint8_t)hitbox_of(0x94); }
        en_anim_hold(o, 0x6A, 0);
        return;
    }
    if (leg) {                                                    /* $88 / $89 on even frames, $85 / $86 on odd ($90 / $94) */
        if (!o->hidden) o->hidden = (R(0xF3) & 1) != (unsigned)(t == T_LEG2L || t == T_LEG2R);
        en_anim_hold(o, 0x63, o->timer & 1);
        return;
    }
    if (t == T_BODY) { en_anim_hold(o, 0x68, 0); return; }
    /* $83, the form-1 target ($E5) */
    if (m[SR_FORM] != FORM1 || m[SR_ST] != ST_FIGHT) {
        if (m[SR_FORM] == FORM2) { o->fate = 2; return; }         /* deactivated at the refill's end */
        if (m[SR_FORM] >= FORM_REFILL) o->hidden = 1;
        if (m[SR_ST] < ST_FIGHT) o->hp = 0x1B;
        en_anim(o, 0x5F, R(0xF3), 1);
        return;
    }
    if (!o->hidden) {
        o->cls = (uint8_t)(0x10 | (b3w_row(B3W_T_CONTACT, 0xE5) & 15)); o->hitbox = (uint8_t)hitbox_of(0x80);
        int h = b3w_hits(o, 0xE5, B3W_WM3);
        if (h == B3W_KILLED) {
            m[SR_FORM] = FORM_REFILL; m[SR_T] = 0;
            W(O_HP + 8, 0xFF);                                    /* the bar: empty, refilled by the controller */
            for (int i = 2; i >= 0; --i) {                        /* wily_machine_b_spawn_pellet */
                int s = en_spawn(o->stage, T_CTRL, page_x() + ((sx + (int8_t)rd12(A_PELX + (unsigned)i)) & 0xFF),
                                 px(o->y) + (int8_t)rd12(A_PELY + (unsigned)i), 0);
                if (s >= 0) W(O_PHASE + s, ROLE_PELLET);
            }
            o->hidden = 1; o->cls = 0;
            if (en_trace()) fprintf(stderr, "[wm3] form 1 down: refill\n");
            return;
        }
    }
    if (o->hp < 0) o->hp = 0;
    W(O_HP + 8, (uint8_t)o->hp);                                  /* boss_hp_display = hp */
    en_anim(o, 0x5F, R(0xF3), 1);
}

AiFn b3w_machine_ai(uint8_t type)
{
    if (type == T_CTRL) return ai_82;
    return type >= T_TARGET && type <= T_LEG1R ? ai_part : NULL;
}
/* the live MM3 routine of a Wily Machine 3 hit box (the weapons' deflect test; -1 none) */
int b3w_machine_rt(int slot)
{
    int t = mm6_enemies_mm3_kind_type(slot);
    if ((R(O_CLASS + slot) >> 4) != 1) return -1;
    return t == T_CTRL ? 0xE3 : t == T_TARGET ? 0xE5 : -1;
}
