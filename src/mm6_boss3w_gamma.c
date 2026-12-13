/* [W3b] Mega Man 3's Gamma (Wily 6, MM3 stage $11 screen 2) and the debris scene after it, on the MM3
 * fortress-boss base (mm6_boss3w.h). Research: tools/crossover/mm3/MM3_ENDGAME_BOSSES.md 5.6,
 * MM3_ENDGAME_STAGES.md 5.8; MM3 disassembly bank12_fortress_bosses.asm (gamma_b_* / gamma_f_*, the
 * debris $F9-$FB), fixed player_warp.asm (player_screen_scroll, player_auto_walk_2).
 *
 * Objects (the room's spawn list): $7A Gamma (slot 8 for the bar; MM3 routine $E7 intro, $E8 phase 1,
 * $E9 phase 2, one hp: MM6 hp = MM3 hp - 1), $79 / $7C / $7D part sprites, $7B an invisible box (no
 * AI in MM3), $7E / $80 the phase-2 kill zones and $7F the carrying platform (routine $EA). Children
 * are spawned as $7A and told apart by O_PHASE (ROLE_*).
 *
 * BG. Gamma's body is BG art: the intro puts MM3 CHR $6C / $6E in the BG pattern table (b3w_gamma_frame
 * writes the 4 KB into CHR-RAM $0000 while SR_CHR is set; MM6's restart loads the stage's set again).
 * Phase 2 (MM3 game mode $0B, fixed irq.asm): lines 0-81 show metatile screen $04 of geometry bank
 * $11 (MM3 draws it into NT1 in player state $10) at y = scroll_y; from line 82 the room's own
 * nametable from row 10 (x 0); from line 158 a 512-px strip (the room's rows, then screen $04's: the
 * hand and the spike block) scrolled to x = $6A. The layer page (CIRAM $400) holds screen $04's rows
 * 0-20 (0-10 once the slide is over) and, rows 19-29, the strip as a ring of the 33 visible columns.
 * The kill zones / platform use the same $6A (x = base + 256 - $6A while it borrows).
 *
 * Stage RAM (Wily 6, all 16 bytes): SR_*. Tables read at run time: bank $12 $AE81 / $AE8D (the intro
 * fade, gamma_b_pal_hi / lo_table), fixed $D7E9 / $D7F9 / $D809 / $D819 (explosion velocities by
 * slot); CHR from the MM3 ROM ($6C * $400). */
#include "mm6_boss3w.h"
#include "mm6_enemies.h"
#include "mm6_boss2w.h"
#include "mm6_layer4.h"
#include "mm6_music.h"
#include "mm6_scene3.h"
#include "cyc_core.h"
#include "cyc_mod.h"
#include "cyc_ring.h"   /* trace only: the frame number */
#include <stdio.h>
#include <string.h>

enum { T_PART73 = 0x79, T_GAMMA = 0x7A, T_BOX = 0x7B, T_PART74 = 0x7C, T_PART75 = 0x7D, T_KILL1 = 0x7E,
       T_PLAT = 0x7F, T_KILL2 = 0x80 };
enum { A_PAL_HI = 0xAE81, A_PAL_LO = 0xAE8D };
enum { GEO_BANK = 0x11, HEAD_SCREEN = 0x04 };
enum { SR_ST, SR_T, SR_6A, SR_69, SR_SPDL, SR_SPDH, SR_V1, SR_V2, SR_SCY, SR_PAGE, SR_SC, SR_N, SR_DX,
       SR_CHR, SR_FADE, SR_T2 };
enum { SR_PX = SR_SPDL, SR_FORCE = SR_SPDH, SR_HID = SR_V1 };   /* (scroll bytes, free after the fight) */
enum { ST_WAIT, ST_INTRO, ST_P1, ST_BOOM, ST_SLIDE, ST_P2, ST_DYING, ST_SCENE, ST_DONE };
enum { ROLE_GAMMA = 1, ROLE_BOMB = 0x10, ROLE_SHOT = 0x20, ROLE_EXPL = 0x30, ROLE_FIST = 0x40,
       ROLE_WILY = 0x50, ROLE_DEBRIS = 0x60, ROLE_FRAG = 0x70, ROLE_OBJ = 0x80 };

static uint8_t *sr(void) { return en_stage_ram(); }
static int s_ran;                      /* the boss AI ran this frame (frame-local, not state) */
static int page_x(void) { return sr()[SR_PAGE] << 8; }
static int player_sx(void) { int x, y; en_player_pos(&x, &y); return x - page_x(); }
static int player_y(void) { int x, y; en_player_pos(&x, &y); return y; }
static int hitbox_of(int hb) { return en_hitbox(2 * b3w_rd(0x1F, 0xFC23u + (unsigned)(hb & 0x1F)), 2 * b3w_rd(0x1F, 0xFC03u + (unsigned)(hb & 0x1F))); }
static int half_w(int hb) { return b3w_rd(0x1F, 0xFC23u + (unsigned)(hb & 0x1F)); }
static int half_h(int hb) { return b3w_rd(0x1F, 0xFC03u + (unsigned)(hb & 0x1F)); }
static int contact(int routine) { int c = b3w_row(B3W_T_CONTACT, routine); return c > 15 ? 15 : c; }
static int spawn(Obj *o, int role, int sx, int y, int right)
{
    int s = en_spawn(o->stage, T_GAMMA, page_x() + (sx & 0xFF), y, right);
    if (s >= 0) W(O_PHASE + s, role);
    return s;
}
static void pad(uint8_t held, uint8_t pressed)   /* (see mm6_boss3w_machine.c) */
{
    W(0x40, held); W(0x42, pressed); W(0x41, 0); W(0x43, 0);
    W(0x99, held & 0x0F); W(0x9A, pressed & 0x80); W(0x9E, 0);
}
static void bg_black(void) { for (int i = 4; i < 16; ++i) W(0x0360 + i, 0x0F); W(0x46, 1); }

/* ---- CHR, the layer and the canvas (frame end) --------------------------------------------------- */
static uint8_t geo(unsigned a) { return b3w_rd(GEO_BANK, a); }
static void head_cell(int row, int col, uint8_t *tile, uint8_t *pal)
{
    unsigned mt = geo(0xAF00u + HEAD_SCREEN * 64u + (unsigned)((row >> 2) * 8 + (col >> 2)));
    unsigned sub = geo(0xB700u + mt * 4u + (unsigned)(((row >> 1) & 1) * 2 + ((col >> 1) & 1)));
    *tile = geo(0xBB00u + 0x100u * (unsigned)((row & 1) * 2 + (col & 1)) + sub);
    *pal = geo(0xBF00u + sub) & 3;
}
static void upload_chr(void)
{
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len), *m = en_mm3();
    if (!chr || len < 0x1000 || !m) return;
    for (unsigned h = 0; h < 2; ++h) {                            /* $E8 = $6C, $E9 = $6E (2 KB each) */
        const uint8_t *src = m + 0x40000u + (h ? 0x6Eu : 0x6Cu) * 0x400u;
        for (unsigned i = 0; i < 0x800; ++i)
            if (chr[h * 0x800 + i] != src[i]) cyc_mod_chr_poke((uint16_t)(h * 0x800 + i), src[i]);
    }
}
/* string 10 ("WHERE'S DR. WILEY? ..."), bank $0E's streamer format: [PPU hi, lo], tiles, $FE hi lo (new
 * row), $FF end; the first n tiles shown. MM3 shows it in the text window (game mode $11: below line $D0
 * the BG uses CHR $66 / $72): here the layer page rows 26-29 from line $D0, the font tiles put in tile
 * numbers the stage rows above do not use (as mm6_scene3.c does for its text rows) */
enum { STR_ID = 10, A_STR_LO = 0xA0A5, A_STR_HI = 0xA0B3, TEXT_LINE = 0xD0 };
static int text_len(void)
{
    unsigned p = b3w_rd(0x0E, A_STR_LO + STR_ID) | b3w_rd(0x0E, A_STR_HI + STR_ID) << 8, n = 0;
    for (unsigned i = 2; i < 200; ++i) {
        uint8_t c = b3w_rd(0x0E, p + i);
        if (c == 0xFF) break;
        if (c == 0xFE) { i += 2; continue; }
        ++n;
    }
    return (int)n;
}
static void draw_text(int n)
{
    size_t len = 0, clen = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len), *chr = cyc_chr_ram(&clen), *mm = en_mm3();
    if (!ci || len < 0x800 || !chr || clen < 0x1000 || !mm) return;
    uint8_t used[256] = {0}, map[256], have[256] = {0};
    for (int i = 0; i < 26 * 32; ++i) used[ci[i]] = 1;
    unsigned p = b3w_rd(0x0E, A_STR_LO + STR_ID) | b3w_rd(0x0E, A_STR_HI + STR_ID) << 8;
    unsigned at = (unsigned)b3w_rd(0x0E, p) << 8 | b3w_rd(0x0E, p + 1);
    int next = 0xFF;
    b2w_canvas_clear(0);
    for (int r = 26; r < 30; ++r) for (int c = 0; c < 32; ++c) b2w_canvas_put(c, r, 0);   /* (re-mapped below) */
    uint8_t want[4][32];
    memset(want, 0, sizeof want);
    for (unsigned i = 2; i < 200 && n > 0; ++i) {
        uint8_t c = b3w_rd(0x0E, p + i);
        if (c == 0xFF) break;
        if (c == 0xFE) { at = (unsigned)b3w_rd(0x0E, p + i + 1) << 8 | b3w_rd(0x0E, p + i + 2); i += 2; continue; }
        unsigned off = at - 0x2000u;
        int r = (int)(off / 32) - 26, col = (int)(off % 32);
        if (r >= 0 && r < 4 && col < 32) want[r][col] = c;
        ++at; --n;
    }
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 32; ++c) {
            uint8_t t = want[r][c];
            if (!have[t]) {                                       /* a free tile number for font tile t */
                while (next > 0 && used[next]) --next;
                map[t] = (uint8_t)next; have[t] = 1; used[next] = 1;
                const uint8_t *src = mm + 0x40000u + (t < 0x80 ? 0x66u * 0x400u + t * 16u : 0x72u * 0x400u + (t - 0x80u) * 16u);
                for (int b = 0; b < 16; ++b) if (chr[map[t] * 16 + b] != src[b]) cyc_mod_chr_poke((uint16_t)(map[t] * 16 + b), src[b]);
            }
            b2w_canvas_put(c, 26 + r, map[t]);
        }
    for (int c = 0; c < 16; ++c) { b2w_canvas_pal(c, 13, 0); b2w_canvas_pal(c, 14, 0); }
    b2w_canvas_upload(0);
}
void b3w_gamma_frame(int k)
{
    (void)k;
    if (!s_ran) return;                                           /* (the stage RAM is ours only then) */
    s_ran = 0;
    uint8_t *m = sr();
    int play = R(O_TYPE + SCROLL_SLOT) == 0x80 || R(O_TYPE) == 0x03 || R(O_TYPE) == 0x04;
    if (!play || mm6_scene3_active() || (m[SR_ST] == ST_DONE && !m[SR_T2])) return;   /* (the ending's screen is not ours) */
    if (m[SR_CHR]) upload_chr();
    if (m[SR_ST] == ST_SCENE && m[SR_FORCE] && !m[SR_HID] && m[SR_SC] == 0) {   /* the walk: 1 px a frame */
        W(O_X, m[SR_PX]); W(O_XSUB, 0); W(O_XPAGE, m[SR_PAGE]);
    }
    if ((m[SR_ST] == ST_SCENE && m[SR_SC] == 5) || (m[SR_ST] == ST_DONE && m[SR_T2])) { draw_text(m[SR_T2]); return; }
    int head = m[SR_ST] == ST_SLIDE || m[SR_ST] == ST_P2 || (m[SR_ST] == ST_DYING && !m[SR_V2]);
    if (!head) return;
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800) return;
    b2w_canvas_clear(0);
    int top = m[SR_ST] == ST_SLIDE ? 21 : 11;
    for (int r = 0; r < top; ++r)
        for (int c = 0; c < 32; ++c) {
            uint8_t t, p; head_cell(r, c, &t, &p);
            b2w_canvas_put(c, r, t);
            if (!(r & 1) && !(c & 1)) b2w_canvas_pal(c >> 1, r >> 1, p);
        }
    if (m[SR_ST] != ST_SLIDE) {                                   /* (dying: $6A = 0) */
        int c0 = m[SR_6A] >> 3;
        for (int j = 0; j <= 32; ++j) {                           /* j = 32 last: the right edge's column wins */
            int v = (c0 + j) & 63, pc = v & 31;
            for (int r = 19; r < 30; ++r) {
                uint8_t t, p;
                if (v < 32) {                                     /* the room as MM6 shows it */
                    t = ci[(size_t)(r * 32 + v)];
                    uint8_t a = ci[0x3C0 + (size_t)((r >> 2) * 8 + (v >> 2))];
                    p = a >> (((r >> 1) & 1) * 4 + ((v >> 1) & 1) * 2) & 3;
                } else head_cell(r, v - 32, &t, &p);
                b2w_canvas_put(pc, r, t);
                if (!(pc & 1)) b2w_canvas_pal(pc >> 1, r >> 1, p);
            }
        }
    }
    b2w_canvas_upload(0);
}
static void ask_layer(int k)
{
    uint8_t *m = sr();
    Mm6x4Layer l;
    memset(&l, 0, sizeof l);
    l.top = 1; l.y = m[SR_SCY]; l.screen = -1; l.topx = 1; l.top_x = 0;
    l.nsplit = 2;
    l.split[0].line = 83; l.split[0].layer = 0; l.split[0].y = 83; l.split[0].cam = 1;
    l.split[1].line = 160; l.split[1].y = 160;                    /* (MM3: each band shows page row = line) */
    if (m[SR_ST] != ST_SLIDE) { l.split[1].layer = 1; l.split[1].x = m[SR_6A]; }
    else { l.split[1].layer = 0; l.split[1].cam = 1; }
    mm6x4_layer(k, &l);
}

/* ---- Gamma ------------------------------------------------------------------------------------ */
static void fade_step(int t)                                      /* gamma_b_phase_handler */
{
    for (int i = 0; i < 12; ++i) { int v = b3w_rd(0x12, A_PAL_HI + (unsigned)i) - t; W(0x0364 + i, v < 0 ? 0x0F : v); }
    for (int i = 0; i < 8; ++i) { int v = b3w_rd(0x12, A_PAL_LO + (unsigned)i) - t; W(0x0378 + i, v < 0 ? 0x0F : v); }
    W(0x46, 1);
}
static void phase1(Obj *o)
{
    uint8_t *m = sr();
    int sx = px(o->x) - page_x(), dx = player_sx() - sx, dy = player_y() - px(o->y);
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    /* the bomb (routine $0C) */
    if (o->timer) --o->timer;
    else if (dx < 0x50) {
        en_face_player(o);
        int s = spawn(o, ROLE_BOMB, sx, px(o->y) - 16, o->right);
        if (s >= 0) {
            static const int k_v[4] = {0x200, 0x180, 0x100, 0x080};   /* gamma_b_xvel_table by |dx| */
            int i = dx < 0x1F ? 3 : dx < 0x2E ? 2 : dx < 0x3D ? 1 : 0;
            en_set_speed(s, o->right ? k_v[i] : -k_v[i], -0x400);
        }
        o->timer = 0x1F - 1;
    }
    /* the shot pairs ($51) */
    if (m[SR_N] || dy < 0x30) {
        if (!o->aux) {
            for (int i = 0; i < 2; ++i) {
                int s = spawn(o, ROLE_SHOT, sx + (o->right ? 15 : -15), px(o->y), o->right);
                if (s >= 0) en_set_speed(s, o->right ? 0x180 : -0x180, 0);
                o->right = !o->right;
            }
            o->aux = 0x1F;
            if (++m[SR_N] >= 3) { o->aux = 0x79; m[SR_N] = 0; }
        }
        --o->aux;
    }
}
/* the explosion pieces (MM3 routine $10, moved as they are, gone off the screen) from the fixed bank's
 * velocities: slot y takes $D7E1/$D7F1/$D801/$D811 + y, i.e. entry y - $10 of a 16-entry table: an outer
 * ring at 3.00 (0-7) and an inner one at 1.50 (8-15). MM6 has fewer free slots than MM3's 16: the outer
 * ring first, then the inner ring's axes, then its diagonals as room allows */
static void pieces(Obj *o, int sx, int sy, int first, int last, int (*anim_5b)(int e))
{
    static const uint8_t k_order[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14, 9, 11, 13, 15};
    for (int i = 0; i < 16; ++i) {
        int e = k_order[i];
        if (e < first || e > last) continue;
        int s = spawn(o, ROLE_EXPL | (anim_5b(e) ? 1 : 0), sx, sy, 0);
        if (s < 0) break;
        unsigned y = 0x10u + (unsigned)e;
        int vx = (int8_t)b3w_rd(0x1E, 0xD7F1u + y) * 256 + b3w_rd(0x1E, 0xD7E1u + y);
        int vy = (int8_t)b3w_rd(0x1E, 0xD811u + y) * 256 + b3w_rd(0x1E, 0xD801u + y);
        en_set_speed(s, vx, vy);
    }
}
static int boom_5b(int e) { return e >= 8; }                     /* gamma_b_spawn_mine: slots $10-$17 $5B, $08-$0F $7A */
static int death_5b(int e) { (void)e; return 1; }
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
static int pieces_left(void) __attribute__((unused));
static int pieces_left(void)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != 8 && R(O_TYPE + s) == R(O_TYPE + 8) && (R(O_PHASE + s) & 0xF0) == ROLE_EXPL) return 1;
    return 0;
}
static void start_boom(Obj *o)                                     /* gamma_b_spawn_mine */
{
    uint8_t *m = sr();
    pieces(o, px(o->x) - page_x(), px(o->y), 0, 15, boom_5b);
    int w = pieces_time(px(o->x) - page_x(), px(o->y), 0, 15);
    m[SR_ST] = ST_BOOM; m[SR_T] = (uint8_t)(w > 0x41 ? w : 0x41); m[SR_6A] = 0; m[SR_69] = 0; m[SR_SPDL] = 0; m[SR_SPDH] = 0;
    m[SR_V1] = 0xF0; m[SR_V2] = 2; m[SR_SCY] = 0x50;
    o->timer = 0xB4;
    if (en_trace()) fprintf(stderr, "[gamma] frame %u phase 2 transition\n", (unsigned)cyc_ring_frame);
}
static void scroll(void)                                          /* gamma_f_main's floor */
{
    uint8_t *m = sr();
    int old = m[SR_6A];
    if (m[SR_V1]) { --m[SR_V1]; m[SR_DX] = 0; return; }
    int pos = m[SR_6A] << 8 | m[SR_69], spd = m[SR_SPDH] << 8 | m[SR_SPDL];
    if (!(m[SR_V2] & 1)) {
        pos += spd;
        if ((pos >> 8) >= 0xA0) { pos = 0xA0 << 8 | (pos & 0xFF); spd = 0x180; m[SR_V2] = 1; }
        else { spd += 0x10; if ((spd >> 8) == 3) spd = 0x300; }
    } else {
        pos -= spd;
        if (pos < 0) { pos = 0; spd = 0; m[SR_V1] = 0xF1 - 1; m[SR_V2] = 2; }
    }
    m[SR_6A] = (uint8_t)(pos >> 8); m[SR_69] = (uint8_t)pos; m[SR_SPDH] = (uint8_t)(spd >> 8); m[SR_SPDL] = (uint8_t)spd;
    m[SR_DX] = (uint8_t)(m[SR_6A] - old);
}
static void die(Obj *o)                                           /* gamma_f's death + the boss death */
{
    uint8_t *m = sr();
    m[SR_ST] = ST_DYING; m[SR_T] = 0; m[SR_6A] = 0; m[SR_V2] = 0;
    bg_black();
    o->cls = 0; o->hp = 0;
    SOUND(0xF2);
    mm6_music_mm3_scene(0xF2); mm6_music_mm3_scene(0x17);         /* MM3 driver: stop, SFX_DEATH $17 (as b3w_boss_death) */
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)                 /* slots $10-$1F become the explosions */
        if (s != o->slot && R(O_TYPE + s)) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); }
    int sx = px(o->x) - page_x(), sy = px(o->y);
    int s = spawn(o, ROLE_WILY, sx, sy, 1);                       /* slot $10: $EF, anim $6D, y speed 4.A3 up */
    if (s >= 0) en_set_speed(s, 0, -0x4A3);
    pieces(o, sx, sy, 1, 15, death_5b);                           /* $11-$1F */
    m[SR_T] = (uint8_t)pieces_time(sx, sy, 1, 15);
    if (en_trace()) fprintf(stderr, "[gamma] frame %u down\n", (unsigned)cyc_ring_frame);
}
static void text_layer(int k)                                     /* game mode $11: the window from line $D0 */
{
    Mm6x4Layer l;
    memset(&l, 0, sizeof l);
    l.screen = -1; l.nsplit = 1;
    l.split[0].line = TEXT_LINE; l.split[0].layer = 1; l.split[0].y = TEXT_LINE;
    mm6x4_layer(k, &l);
}
static void beam_out(void)                                        /* (see mm6_boss3w_machine.c) */
{
    int air = R(0x05C8) != 0 || R(0x05B1) != 0 || R(0x94) > 2;
    W(0x060D, 0); W(0x0624, 0);
    W(0x05DF, 0); W(0x05F6, 0); W(0x05B1, 0); W(0x05C8, 0);
    W(O_BANK, 0x38); W(O_CONT_HI, 0x92); W(O_CONT_LO, air ? 0x08 : 0x3A);   /* (bank: he was parked in $39) */
}
/* player_auto_walk_2 (state $15): to x $68 a pixel a frame (his x kept in SR_PX, written over MM6's walk
 * at the frame's end), then his timer counts: at its wrap ($100 frames) and every $40 after (reset to
 * $C0), a falling block $7C (routine $F9, var1 $C4, timer = its index) at x E0/30/B0/68 */
static void scene(Obj *o)
{
    uint8_t *m = sr();
    static int s_last = -1;                                       /* (trace only) */
    if (!m[SR_FORCE]) { m[SR_FORCE] = 1; m[SR_PX] = (uint8_t)player_sx(); m[SR_T] = 0; m[SR_N] = 0; }
    int x = m[SR_PX];
    if (en_trace() && s_last != m[SR_SC]) { s_last = m[SR_SC]; fprintf(stderr, "[gamma] frame %u scene step %d\n", (unsigned)cyc_ring_frame, m[SR_SC]); }
    switch (m[SR_SC]) {
    case 0:
        if (x != 0x68) {
            pad(x < 0x68 ? 0x01 : 0x02, 0); m[SR_PX] = (uint8_t)(x < 0x68 ? x + 1 : x - 1);
            if (en_trace() && m[SR_PX] == 0x68) fprintf(stderr, "[gamma] frame %u at x $68\n", (unsigned)cyc_ring_frame);
            break;
        }
        pad(0, 0);
        if (++m[SR_T]) break;
        m[SR_T] = 0xC0;
        if (m[SR_N] < 4) {
            static const uint8_t k_x[4] = {0xE0, 0x30, 0xB0, 0x68};
            int s = spawn(o, ROLE_DEBRIS | m[SR_N], k_x[m[SR_N]], 0, 0);
            if (s >= 0) en_set_speed(s, 0, 0);
            if (en_trace()) fprintf(stderr, "[gamma] frame %u block %d falls\n", (unsigned)cyc_ring_frame, m[SR_N]);
            ++m[SR_N];
        }
        break;
    case 5:                                                       /* game mode $11: the text window from $D0 */
        pad(0, 0);
        text_layer(o->stage);
        break;
    case 6:                                                       /* the block gone: unfrozen, state $0D */
        m[SR_ST] = ST_DONE; m[SR_FORCE] = 0; m[SR_CHR] = 0;
        W(O_FLAGS, R(O_FLAGS) & ~1);
        W(0x0642, 0);
        beam_out();
        if (en_trace()) fprintf(stderr, "[gamma] Wily 6 ends: teleport out\n");
        break;
    }
    if (m[SR_ST] == ST_SCENE && m[SR_HID]) {                      /* under block 3 (player flags bit 2) */
        pad(0, 0);
        W(O_BANK, 0x39); W(O_CONT_HI, 0x80); W(O_CONT_LO, 0x03);  /* (mm6_boss2w_machine.c's park_player) */
        W(O_VX, 0); W(O_VXSUB, 0); W(O_VY, 0); W(O_VYSUB, 0);
        W(O_FLAGS, R(O_FLAGS) | 1);
    }
}
static void ai_gamma(Obj *o)
{
    s_ran = 1;
    uint8_t *m = sr();
    if (o->phase == 0) {
        memset(m, 0, EN_STAGE_RAM);
        m[SR_PAGE] = (uint8_t)(px(o->x) >> 8);
        o->phase = ROLE_GAMMA; o->timer = 0; o->aux = 0;
    }
    o->cls = 0;
    switch (m[SR_ST]) {
    case ST_WAIT: {
        int x, y; en_player_pos(&x, &y);
        o->hidden = 1;
        if ((x >> 8) != m[SR_PAGE] || R(0x94) == 7 || y < 0x20) return;
        o->slot = b3w_to_slot8(o->slot);
        b3w_start_bar(o);
        mm6_music_mm3(0x0D);
        m[SR_ST] = ST_INTRO; m[SR_FADE] = 0x30; m[SR_T] = 0; m[SR_CHR] = 1;
        if (en_trace()) fprintf(stderr, "[gamma] frame %u intro\n", (unsigned)cyc_ring_frame);
        return;
    }
    case ST_INTRO:
        b3w_lock_input(1);
        o->hidden = 0;
        if (!(m[SR_FADE] & 0x80)) {
            if (!(m[SR_T]++ & 15)) { fade_step(m[SR_FADE]); m[SR_FADE] -= 0x10; }
            o->hp = -1;
        } else if (b3w_fill_bar(o)) {
            b3w_lock_input(0);
            m[SR_ST] = ST_P1; o->timer = 0; o->aux = 0; m[SR_N] = 0;
            if (en_trace()) fprintf(stderr, "[gamma] frame %u phase 1\n", (unsigned)cyc_ring_frame);
        }
        en_anim(o, 0x72, R(0xF3), 1);
        return;
    case ST_P1: {
        o->hidden = 0;
        o->cls = (uint8_t)(0x10 | contact(0xE8)); o->hitbox = (uint8_t)hitbox_of(0xCA);
        phase1(o);
        int h = b3w_hits(o, 0xE8, B3W_GAMMA1);
        if (o->hp < 14) start_boom(o);                            /* MM3 hp < 15 */
        (void)h;
        en_anim(o, 0x72, R(0xF3), 1);
        break;
    }
    case ST_BOOM:                                                 /* the explosion: the player frozen */
        o->hidden = 1;
        b3w_lock_input(1);
        /* player_screen_scroll: screen 4 drawn a column a frame (fill_nametable_progressive, $40 + the
         * attributes), then it waits for slots $08-$17 to be empty: the pieces off the screen */
        if (!--m[SR_T]) {
            m[SR_ST] = ST_SLIDE; m[SR_T] = 0;
            if (en_trace()) fprintf(stderr, "[gamma] frame %u pieces gone: slide\n", (unsigned)cyc_ring_frame);
        }
        break;
    case ST_SLIDE:                                                /* scroll_y $50 -> 0, 3 a frame */
        o->hidden = 0x3F - m[SR_SCY] < 0;                         /* the head ($6B: Wily in the dome) as it comes on */
        b3w_lock_input(1);
        m[SR_SCY] = m[SR_SCY] > 3 ? (uint8_t)(m[SR_SCY] - 3) : 0;
        o->y = (0x3F - m[SR_SCY] < 0 ? 0 : 0x3F - m[SR_SCY]) << 8;   /* (hidden; kept on the screen)  */
        if (!m[SR_SCY]) { b3w_lock_input(0); m[SR_ST] = ST_P2; if (en_trace()) fprintf(stderr, "[gamma] frame %u phase 2\n", (unsigned)cyc_ring_frame); }
        en_anim(o, 0x6B, R(0xF3), 1);
        break;
    case ST_P2: {
        o->hidden = 0;                                            /* the head sprite $6B (MM3's slide shows $1C-$1F) */
        o->y = 0x3F << 8;
        en_anim(o, 0x6B, R(0xF3), 1);
        if (o->timer) --o->timer;
        else {
            int s = spawn(o, ROLE_FIST, px(o->x) - page_x(), px(o->y) + 0x38, 0);
            if (s >= 0) {
                int vx, vy, tx, ty; en_player_pos(&tx, &ty);
                b2w_aim(px(o->x), px(o->y) + 0x38, tx, ty, 0x400, &vx, &vy);
                en_set_speed(s, vx, vy);
                W(O_FLAGS + s, R(O_FLAGS + s) | (vx > 0 ? 0x40 : 0));
            }
            o->timer = 0xB5 - 1;
        }
        scroll();
        o->cls = (uint8_t)(0x10 | contact(0xE9)); o->hitbox = (uint8_t)hitbox_of(0x8A);
        if (b3w_hits(o, 0xE9, B3W_GAMMA2) == B3W_KILLED || o->hp < 0) die(o);   /* (hp < 0: also a QA poke of $FF) */
        break;
    }
    case ST_DYING:                                                /* player_victory (state $0C) */
        o->hidden = 1;
        /* Wily 5+: colour 0 ^ $2F every 8 frames until the music starts, then until it is $0F again */
        if (!(R(0xF3) & 7) && (!m[SR_V2] || R(0x0360) != 0x0F)) { W(0x0360, R(0x0360) ^ 0x2F); W(0x46, 1); }
        if (!m[SR_V2]) {                                          /* (Wily 6: slot $10, Wily, not waited for) */
            if (!--m[SR_T]) {
                mm6_music_mm3(0x37); m[SR_V2] = 1; m[SR_T] = 0xFF; /* MUSIC_WILY_VICTORY, 255 f */
                if (en_trace()) fprintf(stderr, "[gamma] frame %u pieces gone: music\n", (unsigned)cyc_ring_frame);
            }
        } else if (!--m[SR_T]) { m[SR_ST] = ST_SCENE; m[SR_SC] = 0; m[SR_T] = 0; m[SR_FORCE] = 0; m[SR_HID] = 0; }
        break;
    case ST_SCENE:
        o->hidden = 1;
        scene(o);
        break;
    default:                                                      /* (done: the text stays while he goes, as MM3) */
        if (m[SR_ST] == ST_DONE && m[SR_T2] && !mm6_scene3_active()) text_layer(o->stage);
        o->hidden = 1;
        break;
    }
    /* (dying: the split stays, $6A = 0, until the pieces are gone and game mode $0B ends: MM3 shows
     * the head band's drills that long) */
    if (m[SR_ST] == ST_SLIDE || m[SR_ST] == ST_P2 || (m[SR_ST] == ST_DYING && !m[SR_V2])) ask_layer(o->stage);
}

/* ---- children ---------------------------------------------------------------------------------- */
/* wily_machine_c_var1_init: 4 blocks $78 (routine $FA) at x -8/+8, y $A8/$A8/$B8/$B8, x speed 2/2/1/1
 * left/right/left/right, y speed 3.44 up */
static void frags(Obj *o)
{
    static const int8_t k_dx[4] = {-8, 8, -8, 8};
    static const uint8_t k_y[4] = {0xA8, 0xA8, 0xB8, 0xB8};
    static const int k_vx[4] = {-0x200, 0x200, -0x100, 0x100};
    for (int i = 3; i >= 0; --i) {
        int s = spawn(o, ROLE_FRAG, px(o->x) - page_x() + k_dx[i], k_y[i], 0);
        if (s >= 0) en_set_speed(s, k_vx[i], -0x344);
    }
}
static int on_floor(const Obj *o, int dy) { return en_solid(en_tile(o->stage, px(o->x), px(o->y) + dy)); }
static void ai_child(Obj *o)
{
    uint8_t *m = sr();
    int role = o->phase & 0xF0, idx = o->phase & 0x0F;
    if (m[SR_ST] >= ST_DYING && role < ROLE_WILY && role != ROLE_EXPL) { o->fate = 2; return; }
    switch (role) {
    case ROLE_BOMB:                                               /* $0C main_shotman_bullet */
        o->cls = (uint8_t)(0xD0 | contact(0x0C)); o->hitbox = (uint8_t)hitbox_of(0x8B);
        o->x += o->vx; o->y += o->vy; en_gravity3(o);
        if (o->vy > 0 && on_floor(o, 4)) { o->fate = 2; return; }
        en_anim(o, 0x58, 0, 0);
        break;
    case ROLE_SHOT: case ROLE_FIST:                               /* $51 / $50: straight */
        o->cls = (uint8_t)(0xD0 | contact(role == ROLE_SHOT ? 0x51 : 0x50)); o->hitbox = (uint8_t)hitbox_of(0x80);
        o->x += o->vx; o->y += o->vy;
        if (role == ROLE_SHOT) en_anim(o, 0x58, 0, 0); else en_anim(o, 0x77, o->timer++, 1);
        break;
    case ROLE_EXPL:                                               /* routine $10: anim $7A / $5B, on until off the screen */
        o->cls = 0;
        o->x += o->vx; o->y += o->vy;
        if (o->y < 0 || o->y >= 0xF0 << 8) { o->fate = 2; return; }
        if (idx) en_anim(o, 0x5B, o->timer++, 1); else en_anim(o, 0x7A, 0, 0);
        break;
    case ROLE_WILY:                                               /* $EF teleporter_fall: gravity, x + 1 in the air */
        o->cls = 0;
        if (o->aux) { en_anim(o, 0x6C, R(0xF3), 1); break; }
        o->y += o->vy; en_gravity3(o); o->x += 0x100;
        if (o->vy > 0 && on_floor(o, 12)) {
            o->aux = 1; o->y &= ~0xFF;
            if (en_trace()) fprintf(stderr, "[gamma] frame %u Wily lands at x %d\n", (unsigned)cyc_ring_frame, px(o->x) & 0xFF);
        }
        en_anim(o, 0x6D, 0, 0);
        break;
    case ROLE_DEBRIS: {                                           /* $F9: apply_y_speed, clamped below $B0 */
        o->cls = 0;
        if (idx == 3 && (m[SR_SC] == 6 || m[SR_ST] == ST_DONE)) { o->fate = 2; return; }   /* var3: despawned at the end */
        en_anim(o, o->right ? 0x79 : 0x7C, 0, 0);                 /* ($79: block 3 after its 120 f) */
        if (o->right) break;                                      /* (routine 0: stays) */
        o->y += o->vy; en_gravity3(o);
        if (px(o->y) <= 0xB0) break;
        o->y = 0xB0 << 8 | (o->y & 0xFF);                         /* (y speed kept: below $B0 every frame) */
        if (idx < 2) { frags(o); o->fate = 2; return; }           /* despawn, 4 blocks $78 */
        if (idx == 2) {                                           /* clear slot $10: Wily goes */
            for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
                if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && (R(O_PHASE + s) & 0xF0) == ROLE_WILY) {
                    W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF);
                }
            break;
        }
        /* block 3 (wily_machine_c_set_flags): the player frozen and hidden; var1 from $C4: at its wrap
         * (60 f) the falling $7D, at $3C (120 f) anim $79 at y $B4 and 4 blocks */
        if (!m[SR_HID]) { m[SR_HID] = 1; m[SR_SCY] = 0xC4; if (en_trace()) fprintf(stderr, "[gamma] frame %u block 3 on him\n", (unsigned)cyc_ring_frame); }
        if (m[SR_SCY] == 0x3C) {
            o->right = 1; o->y = 0xB4 << 8;
            frags(o);
            break;
        }
        if (!(m[SR_SCY] = (uint8_t)(m[SR_SCY] + 1))) {   /* (var1 in SR_SCY: free after the fight) */
            int s = spawn(o, ROLE_OBJ, px(o->x) - page_x(), 0, 1);
            if (s >= 0) en_set_speed(s, 0, 0);
        }
        break;
    }
    case ROLE_FRAG:                                               /* $FA: apply_y_speed; gone at y >= $B8 */
        o->cls = 0;
        o->y += o->vy; en_gravity3(o);
        if (px(o->y) >= 0xB8) { o->fate = 2; return; }
        o->x += o->vx;
        en_anim(o, 0x78, 0, 0);
        break;
    case ROLE_OBJ: {                                              /* $FB wily_machine_c_block_y_update */
        o->cls = 0;
        o->y += o->vy; en_gravity3(o);
        int anim = o->aux ? o->aux : 0x7D;
        if (o->right == 0) {                                      /* facing left (bit 1): the launch */
            if (px(o->y) > 0xB4) {
                m[SR_SC] = 6; m[SR_HID] = 0;
                for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)     /* var3's block 3 goes too */
                    if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && R(O_PHASE + s) == (ROLE_DEBRIS | 3)) {
                        W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF);
                    }
                o->fate = 2; return;
            }
            o->x -= o->vx;                                        /* (move_sprite_left at x speed 2.9B) */
            en_anim(o, 0x7B, 0, 0);
            break;
        }
        if (px(o->y) <= 0x94) {                                   /* above $94: frame 0, on right */
            o->x += o->vx;
            en_anim(o, anim, 0, 0);
            break;
        }
        o->y = 0x94 << 8 | (o->y & 0xFF);                         /* (y speed kept: below $94 every frame) */
        if (anim == 0x7A) {                                       /* timer to 60, then string 10, a tile a frame */
            if (o->timer < 0x3C) { ++o->timer; en_anim(o, 0x7A, 0, 0); break; }
            en_anim(o, 0x7A, 0, 0);
            if (m[SR_SC] != 5) { m[SR_SC] = 5; m[SR_T2] = 0; if (en_trace()) fprintf(stderr, "[gamma] frame %u string 10\n", (unsigned)cyc_ring_frame); break; }
            if (m[SR_T2] < text_len()) { ++m[SR_T2]; break; }
            o->vy = -0x4A3; o->right = 0;                         /* launch: 4.A3 up, $7B, facing left */
            o->x -= o->vx;
            en_anim(o, 0x7B, 0, 0);
            break;
        }
        if (anim == 0x7B) { o->aux = 0x7A; o->timer = 0; en_anim(o, 0x7A, 0, 0); break; }
        /* $7D: plays until its 5th frame (anim_state 4), then $7B: 4.A3 up, x 2.9B right */
        if (b3w_anim_state(o, 0x7D, o->timer) >= 4) {
            o->aux = 0x7B; o->vy = -0x4A3; o->vx = 0x29B;
            o->x += o->vx;
            en_anim(o, 0x7B, 0, 0);
            break;
        }
        en_anim(o, 0x7D, o->timer++, 0);
        break;
    }
    default:
        o->hidden = 1;
        break;
    }
}
static void ai_7a(Obj *o) { if (o->phase >= 0x10) ai_child(o); else ai_gamma(o); }

/* ---- the parts and the floor objects ($EA) --------------------------------------------------------- */
static void ai_part(Obj *o)
{
    uint8_t *m = sr();
    int t = o->kd->type;
    if (!(o->phase & 0x80)) { o->aux = px(o->y) & 0xFF; o->phase = 0x80; }
    o->cls = 0;
    if (m[SR_ST] >= ST_DYING) { o->hidden = 1; return; }
    if (t == T_PART73) { o->hidden = m[SR_ST] < ST_INTRO; en_anim_hold(o, 0x73, 0); return; }
    if (t == T_BOX) { o->hidden = 1; return; }
    /* $7C / $7D: phase 2 (MM3 shows them as they come on screen in the slide; $7C at its end) */
    int y = o->aux - (m[SR_ST] == ST_SLIDE ? m[SR_SCY] : 0);
    o->y = y << 8;
    o->hidden = m[SR_ST] < ST_SLIDE || y < 0 || (t == T_PART74 && m[SR_ST] != ST_P2);
    if (y < 0) o->y = 0;
    en_anim_hold(o, t == T_PART74 ? 0x74 : 0x75, 0);
}
static void ai_floor(Obj *o)                                      /* gamma_f_collision_check */
{
    uint8_t *m = sr();
    int t = o->kd->type;
    if (!(o->phase & 0x80)) { o->aux = px(o->x) & 0xFF; o->phase = 0x80; }
    o->hidden = 1; o->cls = 0;
    int base = o->aux, sx = base - m[SR_6A];
    if (m[SR_ST] != ST_P2 || sx >= 0) { o->x = (int32_t)((px(o->x) & ~0xFF) + 0x80) << 8; return; }
    sx += 0x100;
    o->x = (int32_t)((px(o->x) & ~0xFF) + sx) << 8;
    if (R(O_TYPE) != 0x04 || (int8_t)R(O_HP) < 0) return;
    int hb = t == T_KILL1 ? 0x19 : 0x18, x, y;
    en_player_pos(&x, &y);
    int ox = px(o->x), oy = px(o->y);
    if (!(x + 8 > ox - half_w(hb) && x - 8 < ox + half_w(hb) && y + 1 + 12 > oy - half_h(hb) && y + 1 - 12 < oy + half_h(hb))) return;
    if (m[SR_DX]) en_push_player(o->stage, -(int8_t)m[SR_DX] * 256);   /* he rides the scroll */
    if (t != T_PLAT && !R(0x95)) {
        W(O_HP, 0x80);                                            /* player state $0E: MM6 runs its death */
        if (en_trace()) fprintf(stderr, "[gamma] kill zone $%02X\n", t);
    }
}

AiFn b3w_gamma_ai(uint8_t type)
{
    switch (type) {
    case T_GAMMA: return ai_7a;
    case T_PART73: case T_BOX: case T_PART74: case T_PART75: return ai_part;
    case T_KILL1: case T_PLAT: case T_KILL2: return ai_floor;
    default: return NULL;
    }
}
/* the live MM3 routine of a Gamma hit box (the weapons' deflect test reads MM3's table row; -1 none) */
int b3w_gamma_rt(int slot)
{
    if (mm6_enemies_mm3_kind_type(slot) != T_GAMMA || (R(O_CLASS + slot) >> 4) != 1) return -1;
    return sr()[SR_ST] == ST_P1 ? 0xE8 : sr()[SR_ST] == ST_P2 ? 0xE9 : -1;
}
