/* [W4a] Mega Man 4's Metall Daddy (Wily 1 = crossover 59, MM4 stage $0C, room = screen $14) on the
 * MM4 fortress base (mm6_boss4w.h). Research: tools/crossover/mm4/MM4_ENDGAME_BOSSES.md 3.1; code
 * bank $35 $A02D-$A486 (every table below is read from the player's ROM at run time).
 *
 * MM4 (and here, state by state; "f" = frames):
 *   WAIT    the room is entered and the player stands (player_death_freeze: state 0) -> the input
 *           lock, boss music $11, and the redraw of screen $15 into nametable $2800 (MM4's progressive
 *           writer: 18 f until the setup runs; here drawn at once into the layer nametable, CIRAM $400,
 *           which nothing shows yet).
 *   SETUP   entity_tick = 0, bar on (empty), var6 = 1, scroll_y 8, split line $C0, game mode 9 (the
 *           layer is shown from here: mm6_layer4.h, top part = the layer at x $69 / y scroll_y, from
 *           line $C1 the stage's rows 192.. = the floor band), slot $16 ($67, the upper box) shown,
 *           fade level $30.
 *   FADE    every 8th tick BG palettes 1-2 = $A41E - level (below 0 -> $0F), level -= $10; 4 steps.
 *   BAR     +1 every 8th tick (b4w_fill_bar) to 28, then the player is let go (state 0) and RISE runs
 *           in the same frame.
 *   RISE    after ent_hp frames, every 4th var5: stage var6 = 1..5: scroll_y = $A340[s], slot $16 y =
 *           $A346[s], inert = $A359[s], the 5 body rows L_A27F (blank template $A3D8, then the last k
 *           strips of $A38C via $A34C / $A387, rows $2B32.. = nametable row 25-29, cols 18-27), L_A331
 *           (inert: stun cleared). After stage 5: var6 = 4, shape |= $40 (shootable) -> DELAY.
 *   DELAY   ent_hp = $A354[($E4 += $E5) & 1] (60 / 120), then counts down; 0 -> the aim:
 *           |dx| class by $A356 (3 classes: < $40, < $58, else) -> velocities $A37B/$A37E/$A381/$A384,
 *           facing the player, the launch dust (type $01 sub $7E at y $B4) -> HOP (moves this frame).
 *   HOP     x by xvel (clamp [$28,$D8]), y by yvel then gravity $40 (terminal $F9.00); every frame
 *           $69 = $B8 - x, scroll_y = $D9 - y, slot $16 at (x, y - $26). y > $AB: y = $AB, sub $7C,
 *           ent_hp = $5A, a standing / sliding player gets quake_stun $5A -> QUAKE.
 *   QUAKE   ent_hp >= $1E: split line $BE / $C0 by bit 2 (the shake); below: split $C0, sub $7B and
 *           4 falling Mets (L_A2CA: set ($E4 += $E5) & 3 -> $A377, x $A35F, delay / dir / flags
 *           $A36B / $A36F / $A373); 0 -> SINK.
 *   SINK    shape &= ~$40, stages 4..0 every 4th var5 as RISE; then var6 = 1, ent_hp = $A352[($E4 +=
 *           $E5 + 1) & 1] (180 / 240) -> RISE.
 * The Met minion ($AA, $A42A): inert until its delay ends, falls (gravity) to y $B9, anim $86 runs:
 * phase 1 tick 4: y -= 3, shape $C0 (shootable); phase 4: sub $89 and walks 1 px/f off the screen.
 * Hits: MM4's weapon rows for $A6 (shootable only with shape bit 6: else class 6, shots bounce), the
 * 48-frame window and the BG whiteout of stage $0C (fixed $DD5E[$0C] = 0: BG palettes 1-3 and sprite
 * palettes 2-3 white on the window's frames with bit 1 set). The upper box $67 always deflects
 * (row 0, shape bit 6): class 6. Death: MM4's $29 (b4w_boss_death).
 *
 * RAM (no C statics): the boss (slot 8 from the freeze): phase = state | SHOOT | SLAM, timer = ent_hp,
 * aux = entity_tick, vx = xvel (8.8), right = facing, vy = yvel (MM4 sign, + = up), hp = the bar.
 * The upper box $67 keeps the rest: timer = var5, aux = var6, vx = scroll_y | split offset << 8,
 * vy = the eyes' anim clock, phase = P_SHOWN. Children of the $A6 kind (phase bit 7): R_MET | k
 * (+ MET_LANDED / MET_MARCH / MET_INIT), timer = delay, aux = anim clock, vy = yvel; R_DUST (aux =
 * clock); R_QUAKE (the player's freeze, as mm6_boss4_bright.c's: vx/vy = his saved continuation,
 * timer = frames left, aux = the hurt check). */
#include "mm6_boss4w.h"
#include "mm6_boss2w.h"
#include "mm6_enemies4x.h"
#include "cyc_mod.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BOSS = 0xA6, UPPER = 0x67, MET = 0xAA, MM4_STAGE = 0x0C, BODY_SCREEN = 0x15, B35 = 0x35 };
enum { S_WAIT, S_REDRAW, S_FADE, S_BAR, S_RISE, S_DELAY, S_HOP, S_QUAKE, S_SINK, S_MASK = 0x0F, SHOOT = 0x10, SLAM = 0x20, INERT = 0x40 };
enum { R_MET = 0x80, R_DUST = 0xA0, R_QUAKE = 0xC0, R_MASK = 0xE0,
       MET_K = 0x03, MET_INIT = 0x04, MET_LANDED = 0x08, MET_MARCH = 0x10 };
enum { P_SHOWN = 0x01 };
enum { A_IDLE = 0x7B, A_SLAM = 0x7C, A_UPPER = 0x7D, A_DUST = 0x7E, A_MET = 0x86, A_MARCH = 0x89 };
#define IDLE_BANK 0x39
#define IDLE_HI 0x80
#define IDLE_LO 0x03

static uint8_t rd(unsigned a) { return b4w_rd(B35, a); }
static int tracing(void) { const char *e = getenv("MM6_W4A_TRACE"); return e && *e == '1'; }
static int loc_x(const Obj *o) { return px(o->x) & 0xFF; }
static int page_of(const Obj *o) { return px(o->x) >> 8; }

/* MM6 hitbox of MM4 shape (contact half box $F9F4 / $F9B4, as mm6_enemies4x.c) */
static uint8_t hb4(int shape)
{
    int w = b4w_rd(0x3F, 0xF9F4u + (unsigned)(shape & 0x3F)), h = b4w_rd(0x3F, 0xF9B4u + (unsigned)(shape & 0x3F));
    int hw = 2 * (w - 8), hh = 2 * (h - 12);
    return (uint8_t)en_hitbox(hw < 8 ? 8 : hw, hh < 8 ? 8 : hh);
}

/* ---- the upper box ($67, MM4 slot $16): found by type ---- */
static int upper_slot(void)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) if (en_slot_kind(s) == UPPER) return s;
    return -1;
}
static uint8_t u_get(int s, uint16_t f) { return s < 0 ? 0 : R(f + s); }
static void u_set(int s, uint16_t f, int v) { if (s >= 0) W(f + s, (uint8_t)v); }
/* scroll_y and the split line in the upper box's vx */
static int scroll_y(int u) { return u_get(u, O_VXSUB); }
static int split_line(int u) { return 0xBE + (u_get(u, O_VX) & 2); }   /* $BE + (0 or 2) */
static void set_scroll(int u, int sy, int split) { u_set(u, O_VXSUB, sy); u_set(u, O_VX, (split - 0xBE) & 2); }

/* ---- the layer: screen $15 in CIRAM $400 + the 5 body rows ---- */
static void screen_nt(int screen, uint8_t nt[0x400])
{
    const unsigned b = 0x20u | MM4_STAGE;
    memset(nt, 0, 0x400);
    unsigned lay = b4w_rd(b, 0xB500u + (unsigned)screen);
    for (int r = 0; r < 30; ++r)
        for (int x16 = 0; x16 < 16; ++x16) {
            int y16 = r >> 1;
            uint8_t blk = b4w_rd(b, 0xA900u + lay * 64u + (unsigned)(y16 >> 1) * 8u + (unsigned)(x16 >> 1));
            uint8_t mt = b4w_rd(b, 0xA500u + blk * 4u + (unsigned)(y16 & 1) * 2u + (unsigned)(x16 & 1));
            for (int t = 0; t < 2; ++t) nt[r * 32 + x16 * 2 + t] = b4w_rd(b, 0xA000u + 0x100u * (unsigned)((r & 1) * 2 + t) + mt);
            if (r & 1) continue;
            int sh = ((r & 2) ? 4 : 0) | ((x16 & 1) ? 2 : 0);
            nt[0x3C0 + (r >> 2) * 8 + (x16 >> 1)] |= (uint8_t)((b4w_rd(b, 0xA400u + mt) & 3) << sh);
        }
}
static void draw_screen(void)
{
    uint8_t nt[0x400];
    screen_nt(BODY_SCREEN, nt);
    cyc_mod_ciram_upload(0x400, nt, sizeof nt);
}
/* L_A27F: rows 25-29, cols 18-27 for rise stage s */
static void draw_rows(int s)
{
    uint8_t rows[5][10];
    memset(rows, 0, sizeof rows);                                   /* the blank template $A3D8 */
    unsigned sel = rd(0xA34Cu + (unsigned)s), off = rd(0xA387u + sel);
    for (int k = 0; k < 5; ++k, off += 13) {                       /* records from `off` to the $01 end */
        if (rd(0xA38Cu + off) == 0x01) break;
        for (int i = 0; i < 10; ++i) rows[k][i] = rd(0xA38Cu + off + 3 + (unsigned)i);
    }
    for (int k = 0; k < 5; ++k) {
        unsigned ppu = (unsigned)rd(0xA3CEu + 2u * (unsigned)k) << 8 | rd(0xA3CFu + 2u * (unsigned)k);   /* $2B32.. */
        cyc_mod_ciram_upload(0x400 + (ppu & 0x3FF), rows[k], 10);
    }
}
static void ask_layer(const Obj *o, int u)
{
    int x69 = (0xB8 - loc_x(o)) & 0xFF;
    int line = split_line(u) + 1;
    Mm6x4Layer l = {.top = 1, .y = (uint8_t)scroll_y(u), .screen = -1, .topx = 1, .top_x = (uint8_t)x69,
                    .nsplit = 1, .split = {{.line = (uint8_t)line, .layer = 0, .y = 192, .cam = 1}}};
    mm6x4_layer(o->stage, &l);
}

/* ---- palettes: BG 1-2 = $A41E (- the fade level), BG 3 the room's set; MM4's whiteout ---- */
static void room_row3(uint8_t c[3])
{
    const unsigned b = 0x20u | MM4_STAGE;
    unsigned set = b4w_rd(b, 0xB550u + 7u);                         /* the boss room = section 7 */
    for (int i = 0; i < 3; ++i) c[i] = b4w_rd(b, 0xB590u + 20u * set + 13u + (unsigned)i) & 0x3F;
}
static void palettes(const Obj *o, int level)
{
    uint8_t want[9], t9[9];
    for (int r = 0; r < 2; ++r) for (int i = 0; i < 3; ++i) t9[3 * r + i] = rd(0xA41Eu + 4u * (unsigned)r + 1u + (unsigned)i);
    room_row3(t9 + 6);
    b4w_bg_fade(t9, level, want);
    for (int i = 6; i < 9; ++i) want[i] = t9[i];
    int white = b4w_flash_white();
    if (white) memset(want, 0x20, sizeof want);
    b4w_bg_rows(o->stage, want);
    /* sprite palettes 2-3: white, or the room's (mm6_enemies4x.c's room colours) */
    const Mm2Stage *g = mm6_en4x_ready(o->stage) ? mm6_en4x_stage(o->stage) : NULL;
    for (unsigned r = 0; g && r < g->nrooms; ++r) {
        const Mm2Room *rm = mm6_en4x_room(o->stage, r);
        if (rm->first > 0x14 || rm->last < 0x14) continue;
        int ch = 0;
        for (int p = 0; p < 2; ++p)
            for (int i = 0; i < 3; ++i) {
                uint8_t c = white ? 0x20 : rm->pal[p][i];
                if (R(0x0379 + p * 4 + i) != c) { W(0x0379 + p * 4 + i, c); ch = 1; }
            }
        if (ch) W(0x46, 1);
        break;
    }
}

/* ---- the quake (quake_stun): the player's state machine stops (see mm6_boss4_bright.c) ---- */
static int player_frozen(void) { return R(O_BANK) == IDLE_BANK && R(O_CONT_HI) == IDLE_HI && R(O_CONT_LO) == IDLE_LO; }
static int player_grounded(void)                                 /* (as mm6_boss4w.c: no y / x motion, state <= 2) */
{
    return R(O_TYPE) && !(R(O_HP) & 0x80) && !R(0x05C8) && !R(0x05B1) && R(0x94) <= 2 && !R(0x95) && R(O_BANK) == 0x38;   /* (0x95: hurt knockback; bank $38: his own code, not the beam-in) */
}
static void freeze_player(Obj *h)
{
    if (player_frozen() || (int8_t)R(O_HP) <= 0) return;
    h->vx = (int16_t)(R(O_CONT_HI) << 8 | R(O_CONT_LO));
    h->vy = (int16_t)(R(O_BANK) << 8);
    W(O_BANK, IDLE_BANK); W(O_CONT_HI, IDLE_HI); W(O_CONT_LO, IDLE_LO);
}
static void release_player(Obj *h)
{
    if (player_frozen() && (h->vx || h->vy)) {
        W(O_BANK, (uint8_t)(h->vy >> 8)); W(O_CONT_HI, (uint8_t)(h->vx >> 8)); W(O_CONT_LO, (uint8_t)h->vx);
    }
    h->vx = h->vy = 0;
}
/* MM4's contact while he is frozen (MM6 tests it in his own, stopped, code): the boxes of the fight */
static int touches_player(void)
{
    int x, y; en_player_pos(&x, &y);
    if (R(0xA2)) return 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        int c = R(O_CLASS + s);
        if (!R(O_TYPE + s) || !(c & 0x0F) || (c >> 4) == 0 || (c >> 4) == 5 || (c >> 4) == 7) continue;
        int k = en_slot_kind(s);
        if (k != BOSS && k != UPPER) continue;
        int sh = (k == UPPER || s == 8) ? 0x2D : 0;                 /* the boxes' shape $2D, a Met's 0: contact half W / H */
        int w = b4w_rd(0x3F, 0xF9F4u + (unsigned)sh), hh = b4w_rd(0x3F, 0xF9B4u + (unsigned)sh);
        if (abs(x - px(en_get_x(s))) < w && abs(y - px(en_get_y(s))) < hh) return 1;
    }
    return 0;
}
static void quake_helper(Obj *h)
{
    h->cls = 0; h->hidden = 1;
    W(O_INBOX + h->slot, 0);
    if ((int8_t)R(O_HP) <= 0 || en_slot_kind(8) != BOSS || R(O_PHASE + 8) >= B4W_PH_DEATH) { release_player(h); h->fate = 2; return; }
    if (!(h->phase & 1)) { h->phase |= 1; h->aux = 0; freeze_player(h); }   /* first frame */
    if (h->aux) {                                                   /* let go last frame to be hit */
        int hurt = (int8_t)R(O_HP) < h->aux - 1;
        h->aux = 0;
        if (hurt) { h->vx = h->vy = 0; h->fate = 2; return; }       /* hurt: quake_stun cleared */
        freeze_player(h);
    }
    if (!h->timer) { release_player(h); h->fate = 2; return; }
    --h->timer;
    if (player_frozen() && R(0xA2)) W(0xA2, R(0xA2) - 1);
    if (player_frozen() && touches_player()) { h->aux = R(O_HP) + 1; release_player(h); }
}
static void quake(const Obj *o, int frames)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != 8 && en_slot_kind(s) == BOSS && (R(O_PHASE + s) & R_MASK) == R_QUAKE) { W(O_TIMER + s, frames); return; }
    int s = en_spawn(o->stage, BOSS, px(o->x), px(o->y) & 0xFF, 0);
    if (s < 0) return;
    W(O_PHASE + s, R_QUAKE); W(O_TIMER + s, frames);
}
static void quake_release_all(void)                                 /* the boss dies: give the player back first */
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != 8 && en_slot_kind(s) == BOSS && (R(O_PHASE + s) & R_MASK) == R_QUAKE && player_frozen()) {
            int16_t vx = (int16_t)(R(O_VX + s) << 8 | R(O_VXSUB + s)), vy = (int16_t)(R(O_VY + s) << 8 | R(O_VYSUB + s));
            if (vx || vy) { W(O_BANK, (uint8_t)(vy >> 8)); W(O_CONT_HI, (uint8_t)(vx >> 8)); W(O_CONT_LO, (uint8_t)vx); }
        }
}

/* ---- children ---- */
static void dust(Obj *o)
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    int len = en_anim_len(o, A_DUST);
    if (!len || o->aux >= len) { o->fate = 2; return; }
    en_anim(o, A_DUST, o->aux, 0);
    o->aux++;
}
static void met(Obj *o)
{
    int k = o->phase & MET_K;
    if (!(o->phase & MET_INIT)) {                                   /* first frame: MM4's spawn values */
        o->phase |= MET_INIT; o->hp = 1;
        o->timer = rd(0xA36Bu + (unsigned)k);
        o->right = rd(0xA36Fu + (unsigned)k) & 1;
        o->vy = 0; o->aux = 0; o->vx = 0;
    }
    o->hitbox = hb4(0);
    if (o->timer && --o->timer) { o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0); return; }   /* the drop delay */
    int shoot;
    if (!(o->phase & MET_LANDED)) {
        o->y -= o->vy;                                              /* entity_process_y_vel */
        o->vy -= 0x40; if (o->vy < -0x700) o->vy = -0x700;
        o->aux = 0;                                                 /* anim held */
        if (px(o->y) > 0xB9) { o->y = (int32_t)0xB9 << 8; o->phase |= MET_LANDED; }
    } else if (!(o->phase & MET_MARCH)) {
        int ph = o->aux / 5, v3 = o->aux % 5;
        if (ph == 4) { o->phase |= MET_MARCH; o->aux = 0; }
        else if (ph == 1 && v3 == 4) { o->y -= 0x300; o->vx = 1; }   /* shape $C0: shootable */
    }
    if (o->phase & MET_MARCH) o->x += o->right ? 0x100 : -0x100;
    shoot = o->vx != 0;                                             /* shape $C0 from the hop */
    o->cls = (uint8_t)((shoot ? 0x10 : 0x60) | b4w_contact(MET));
    if (b4w_part_hits(o, MET, -1, shoot) == B4W_KILLED) { o->fate = 5; return; }
    int id = o->phase & MET_MARCH ? A_MARCH : A_MET;
    en_anim(o, id, o->aux, 1);
    o->aux = (o->aux + 1) & 0xFF;
    if (o->phase & MET_MARCH && ((loc_x(o) < 4 && !o->right) || (loc_x(o) > 251 && o->right))) o->fate = 2;
}
static void drop_mets(const Obj *o)                                 /* L_A2CA */
{
    int set = en_rng4_mix(0, 1, 0) & 3;                             /* carry 0 (CMP #$7B before) */
    int xi = rd(0xA377u + (unsigned)set);
    for (int k = 3; k >= 0; --k, --xi) {
        int s = en_spawn(o->stage, BOSS, page_of(o) * 256 + rd(0xA35Fu + (unsigned)xi), 0, 0);
        if (s < 0) return;
        W(O_PHASE + s, R_MET | k);
    }
}
static void launch_dust(const Obj *o)
{
    int s = en_spawn(o->stage, BOSS, px(o->x), 0xB4, 0);
    if (s >= 0) W(O_PHASE + s, R_DUST);
}

/* ---- the boss ---- */
static int inert_stage(int s) { return (rd(0xA359u + (unsigned)s) & 4) != 0; }
static void stage_step(Obj *o, int u, int s)                       /* one RISE / SINK stage */
{
    set_scroll(u, rd(0xA340u + (unsigned)s), split_line(u));
    if (u >= 0) W(O_Y + u, rd(0xA346u + (unsigned)s));
    draw_rows(s);
    o->phase = (o->phase & ~INERT) | (inert_stage(s) ? INERT : 0);
    if (inert_stage(s)) W(0x0640, 0);                               /* L_A331: stun cleared while inert */
}
static int boss_inert(const Obj *o) { return (o->phase & S_MASK) < S_RISE || (o->phase & INERT); }
static void trace(const Obj *o, int u)
{
    if (!tracing()) return;
    int x, y; en_player_pos(&x, &y);
    if (getenv("MM6_W4A_PL")) fprintf(stderr, "[w4a-pl] 94=%02X 5C8=%02X 5B1=%02X A2=%02X cont=%02X:%02X%02X\n", R(0x94), R(0x5C8), R(0x5B1), R(0xA2), R(O_BANK), R(O_CONT_HI), R(O_CONT_LO));
    fprintf(stderr, "[w4a] %u st%d ph%02X x%3d y%3d hp%02X tick%02X v5%02X v6%02X FA%02X 69%02X F1%02X bar%d p%d,%d E4 %02X%02X%02X%02X\n",
            (unsigned)cyc_ring_frame, o->phase & S_MASK, o->phase, loc_x(o), px(o->y) & 0xFF, o->timer, o->aux,
            u_get(u, O_TIMER), u_get(u, O_AUX), scroll_y(u), (0xB8 - loc_x(o)) & 0xFF, split_line(u), o->hp, x & 0xFF, y,
            en_rng4(0), en_rng4(1), en_rng4(2), en_rng4(3));
}
static void boss(Obj *o)
{
    int u = upper_slot();
    int st = o->phase & S_MASK;
    o->hitbox = hb4(0x2D);
    if (st == S_WAIT) {
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        if (!b2w_locked(page_of(o)) || !player_grounded()) return;
        int s0 = o->slot;
        o->slot = b4w_to_slot8(s0);
        b4w_lock_input(1);
        b4w_boss_music(o->stage);
        draw_screen();
        if (tracing()) fprintf(stderr, "[w4a] %u Metall Daddy: the freeze (from slot %d)\n", (unsigned)cyc_ring_frame, s0);
        o->phase = S_REDRAW;
        o->aux = R(0xF3);                                           /* the freeze frame (MM6's frame counter: slot 8 may run again this frame) */
        return;
    }
    if (st == S_REDRAW) {                                           /* MM4's writer: 18 frames */
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        b4w_lock_input(1);
        if (((R(0xF3) - o->aux) & 0xFF) < 18) return;
        o->aux = 0;                                                 /* entity_tick = 0 */
        b4w_start_bar(o);
        u_set(u, O_AUX, 1); u_set(u, O_TIMER, 0);                   /* var6 = 1 */
        set_scroll(u, 8, 0xC0);
        u_set(u, O_PHASE, P_SHOWN); u_set(u, O_VY, 0); u_set(u, O_VYSUB, 0);
        o->timer = 0x30;                                            /* fade level */
        o->phase = S_FADE | INERT; st = S_FADE;
        palettes(o, 0x40);
        ask_layer(o, u);
        o->hidden = 1; o->cls = 0;
        o->aux = (o->aux + 1) & 0xFF;
        trace(o, u);
        return;
    }
    if (st == S_FADE || st == S_BAR) b4w_lock_input(1);
    int level = 0;
    if (st == S_FADE) {
        level = o->timer + 0x10;                                    /* (the last step shown) */
        if (!(o->aux & 7)) {
            level = o->timer;
            if (o->timer < 0x10) { o->timer = 0; o->phase = S_BAR; }
            else o->timer -= 0x10;
        }
        W(O_INBOX + o->slot, 0);
    } else if (st == S_BAR) {
        W(O_INBOX + o->slot, 0);
        if (b4w_fill_bar(o, o->aux)) {
            b4w_lock_input(0);
            o->phase = (o->phase & ~S_MASK) | S_RISE; st = S_RISE; o->timer = 0;   /* (and RISE this frame) */
        }
    }
    palettes(o, st == S_FADE ? level : 0);
    int v5 = u_get(u, O_TIMER), v6 = u_get(u, O_AUX);
    if (st == S_RISE) {
        int go = 1;
        if (o->timer) { if (--o->timer) go = 0; }
        if (go && !(v5++ & 3)) {
            stage_step(o, u, v6);
            if (v6 == 5) { v6 = 4; o->phase = (o->phase & ~S_MASK) | S_DELAY | SHOOT; o->timer = 0; }
            else ++v6;
        }
    } else if (st == S_DELAY) {
        if (!o->timer) o->timer = rd(0xA354u + (en_rng4_mix(0, 1, 0) & 1));   /* $A127 (carry 0, checked against MM4) */
        if (--o->timer == 0) {                                      /* $A140: aim */
            int x, y; en_player_pos(&x, &y); (void)y;
            int d = abs(x - px(o->x)) & 0xFF, c = 2;
            while (c > 0 && d < rd(0xA356u + (unsigned)c)) --c;
            o->vx = rd(0xA37Eu + (unsigned)c) << 8 | rd(0xA37Bu + (unsigned)c);
            o->vy = rd(0xA384u + (unsigned)c) << 8 | rd(0xA381u + (unsigned)c);
            o->right = x > px(o->x);                                /* entity_set_facing: right unless at / right of him */
            launch_dust(o);
            o->phase = (o->phase & ~S_MASK) | S_HOP; st = S_HOP;
        }
    }
    if (st == S_HOP) {                                              /* $A190 */
        o->x += o->right ? o->vx : -o->vx;
        int lx = loc_x(o);
        if (o->right && lx > 0xD8) o->x = (int32_t)(page_of(o) * 256 + 0xD8) << 8 | (o->x & 0xFF);
        if (!o->right && lx < 0x28) o->x = (int32_t)(page_of(o) * 256 + 0x28) << 8 | (o->x & 0xFF);
        o->y -= o->vy;
        o->vy -= 0x40; if (o->vy < -0x700) o->vy = -0x700;
        if ((px(o->y) & 0xFF) > 0xAB) {
            o->y = (int32_t)0xAB << 8 | (o->y & 0xFF);
            o->phase = (o->phase & ~S_MASK) | S_QUAKE | SLAM;
            u_set(u, O_VY, 0); u_set(u, O_VYSUB, 0);
            o->timer = 0x5A;
            if (player_grounded()) quake(o, 0x5A);                  /* (MM4: player state 0 or sliding) */
            if (tracing()) fprintf(stderr, "[w4a] %u landed, player %s\n", (unsigned)cyc_ring_frame, player_grounded() ? "stunned" : "not standing");
        }
        set_scroll(u, (0xD9 - (px(o->y) & 0xFF)) & 0xFF, split_line(u));
        if (u >= 0) { W(O_XPAGE + u, page_of(o)); W(O_X + u, loc_x(o)); W(O_Y + u, (px(o->y) - 0x26) & 0xFF); }
    } else if (st == S_QUAKE) {                                     /* $A203 */
        int a = o->timer;
        if (!a) { o->phase = (o->phase & ~(S_MASK | SHOOT)) | S_SINK; st = S_SINK; }
        else {
            --o->timer;
            if (a >= 0x1E) set_scroll(u, scroll_y(u), 0xBE + ((a & 4) >> 1));
            else if (o->phase & SLAM) {
                set_scroll(u, scroll_y(u), 0xC0);
                o->phase &= ~SLAM; u_set(u, O_VY, 0); u_set(u, O_VYSUB, 0);
                drop_mets(o);
            }
        }
    }
    if (st == S_SINK) {                                             /* $A22A */
        o->phase &= ~SHOOT;
        if (!(v5++ & 3)) {
            stage_step(o, u, v6);
            if (--v6 < 0) {
                v6 = 1;
                o->phase = (o->phase & ~S_MASK) | S_RISE;   /* (still inert: stage 0) */
                uint8_t e4 = (uint8_t)(en_rng4(0) + en_rng4(1) + 1);   /* carry 1 (L_A27F's CMP #$41) */
                W(EN_RNG4_E4, e4);
                o->timer = rd(0xA352u + (e4 & 1u));
            }
        }
    }
    u_set(u, O_TIMER, v5); u_set(u, O_AUX, v6);
    st = o->phase & S_MASK;
    /* drawing, contact, hits */
    int inert = boss_inert(o);
    int shoot = (o->phase & SHOOT) != 0;
    if (inert) { o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0); }
    else {
        o->hidden = 0;
        o->cls = (uint8_t)((shoot ? 0x10 : 0x60) | b4w_contact(BOSS));
        int clk = u_get(u, O_VYSUB) | u_get(u, O_VY) << 8;
        en_anim(o, o->phase & SLAM ? A_SLAM : A_IDLE, clk, 1);
        u_set(u, O_VYSUB, clk + 1); u_set(u, O_VY, (clk + 1) >> 8);
        o->right = 0;                                               /* (hflip cleared) */
        if (st >= S_RISE) {
            int r = b4w_hits(o, BOSS, B4W_METALL, shoot);
            if (r == B4W_KILLED) {
                if (tracing()) fprintf(stderr, "[w4a] %u Metall Daddy killed\n", (unsigned)cyc_ring_frame);
                quake_release_all();
                b4w_boss_death(o);
                return;
            }
        }
    }
    if (st >= S_FADE) ask_layer(o, u);
    trace(o, u);
    o->aux = (o->aux + 1) & 0xFF;
}
static void upper(Obj *o)
{
    o->hitbox = hb4(0x2D);
    W(O_INBOX + o->slot, 0);                                        /* (row 0, shape bit 6: every shot bounces) */
    if (!(o->phase & P_SHOWN)) { o->hidden = 1; o->cls = 0; return; }
    o->hidden = 0;
    o->cls = (uint8_t)(0x60 | b4w_contact(UPPER));
    en_anim(o, A_UPPER, 0, 1);
}

static void ai(Obj *o)
{
    if (b4w_dying(o)) return;
    if (en_slot_kind(o->slot) == UPPER || o->kd->type == UPPER) { upper(o); return; }
    if (o->slot == 8 || R(O_INDEX + o->slot) != 0xFF) { boss(o); return; }
    switch (o->phase & R_MASK) {
    case R_MET: met(o); break;
    case R_DUST: dust(o); break;
    case R_QUAKE: quake_helper(o); break;
    default: o->fate = 2; break;
    }
}

AiFn b4w_metall_ai(uint8_t type) { return type == BOSS || type == UPPER ? ai : NULL; }
int b4w_metall_anims(int type, uint8_t *types, uint8_t *subs, int cap)
{
    static const uint8_t k[][2] = {{BOSS, A_SLAM}, {0x01, A_DUST}, {MET, A_MET}, {MET, A_MARCH}};
    if (type != BOSS || cap < 4) return 0;
    for (int i = 0; i < 4; ++i) { types[i] = k[i][0]; subs[i] = k[i][1]; }
    return 4;
}
