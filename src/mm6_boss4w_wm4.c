/* [W4b] Mega Man 4's Wily Machine 4 (Wily 3 = crossover 61, MM4 stage $0E, machine room = MM4 screen $0B,
 * MM6 page 14) on the MM4 fortress base (mm6_boss4w.h). Research: tools/crossover/mm4/MM4_ENDGAME_BOSSES.md 3.4,
 * MM4_ENDGAME_STAGES.md 5.6. MM4 code: bank $35 $AA52 ($BC), $ABA6 (layout + scroll), $AC13 ($BF shots),
 * $AC41 / $ACC5 / $AD16 ($C0), $ADD6 / $AE16 ($27 defeat, escape pod), $AE7C (16-way burst); bank $3A $9F85 /
 * $9FE8 ($3B / $3C explosions). Every table (volley intervals $AEDC, nametable strips $AEDF, leg lengths $AF8A,
 * burst velocities $AF94-$AFD3, spawn offsets, the room palette) is read from the player's MM4 ROM at run time.
 *
 * The body is BACKGROUND: MM4 draws stage screen $0C into its spare nametable and shows it in the top 192
 * lines (IRQ mode 9) scrolled so that picture point ($C0, $AF) sits on the base slot. Here mm6_layer4.c's layer
 * nametable holds screen $0C (phase 2: plus MM4's two strips, uploaded into CIRAM, the layer's screen then
 * -1 = left alone); top part y = scroll_y, x = $69, a split to the stage nametable where the picture ends (MM4: $2800 row 239 wraps into $2000 row 0), and a split at
 * line 192 back to the stage's floor rows (MM4: rows 24-29 unscrolled).
 *
 * Objects (MM4 slots in brackets): the list's $BB base [$17] goes to slot 8 (MM6's bar: its O_HP is the bar,
 * class 6 deflects every shot, contact 6); the list's $BC [$16] stays in its higher slot (MM6's shot loop asks
 * it first, as MM4's slot $16 before $17) and is the controller and hit target ($BC, then $C0, then $27 and the
 * escape pod); the two $01 thrusters [$14 / $15] are drawn from the layout
 * (by two $BC-kind children: see ai_part). Children are $BC-kind objects with
 * a role in O_PHASE: $BF shots, $2E fireballs, $3C spawners, $3B chains, $80 blasts.
 *
 * State: Obj fields, and en_stage_ram() bytes 0-13 on Wily 3 while the machine room's objects live (SR_*; the
 * controller resets them on its first frame; nothing else on Wily 3 uses the stage RAM). MM4's position of the
 * controller (y sub / px / screen, x px / sub) lives there, as its y is above the screen during the descent. */
#include "mm6_boss4w.h"
#include "mm6_boss2w.h"
#include "mm6_layer4.h"
#include "mm6_music.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>

#define W3 (MM6X_MM4X_FIRST + 6)
enum { T_BB = 0xBB, T_BC = 0xBC, T_C0 = 0xC0, T_27 = 0x27, T_BF = 0xBF, T_01 = 0x01, T_3B = 0x3B, T_2E = 0x2E };
/* controller states (MM4 behaviour PCs) */
enum { S_GATE, S_REDRAW, S_DESCEND, S_FILL, S_FIGHT, S_BREAK, S_P2, S_PATROL, S_SINK, S_POD, S_POSE, S_OUT };
/* child roles (O_PHASE) */
enum { R_SHOT = 0x80, R_FIRE = 0x90, R_SPAWN = 0xA0, R_CHAIN = 0xB0, R_BLAST = 0xC0, R_PART = 0xD0 };
/* stage RAM */
enum { SR_FL, SR_ST, SR_TICK, SR_YSUB, SR_Y, SR_YSCR, SR_X, SR_XSUB, SR_HPT, SR_V5, SR_V6, SR_DIR, SR_PCLK, SR_PAGE };
enum { FL_PARTS = 1, FL_WHITE = 2, FL_INIT = 0x80 };

#define TRACE(...) do { if (b4w_tracing() || en_trace()) fprintf(stderr, __VA_ARGS__); } while (0)

static uint8_t r35(unsigned a) { return b4w_rd(0x35, a); }
static uint8_t fx(unsigned a) { return b4w_rd(0x3F, a); }
static uint8_t *sr(void) { return en_stage_ram(); }
static void sfx(uint8_t id) { mm6_music_mm4_scene(id); }
static int live(void) { return (sr()[SR_FL] & FL_INIT) != 0; }
static int page_x(void) { return sr()[SR_PAGE] * 256; }

/* ---- MM4 position of the controller (240-line screens) ------------------------------------ */
static int32_t yw(void)                       /* world y in 1/256 px (screen $FF = -240) */
{
    uint8_t *m = sr();
    return ((int32_t)(int8_t)m[SR_YSCR] * 240 + m[SR_Y]) * 256 + m[SR_YSUB];
}
static void set_yw(int32_t v)
{
    uint8_t *m = sr();
    int32_t p = v >> 8, s = (int32_t)((int8_t)(p < 0 ? -((-p + 239) / 240) : p / 240));
    m[SR_YSCR] = (uint8_t)s; m[SR_Y] = (uint8_t)(p - s * 240); m[SR_YSUB] = (uint8_t)(v & 0xFF);
}
static int xpx(void) { return sr()[SR_X]; }
/* L_ABA6: the base slot (sub $30 = phase 1: x+32, y, screen; else x+48, y+8) */
static int phase1_layout(void) { int s = sr()[SR_ST]; return s <= S_FIGHT; }
static void base_pos(int *bx, int *by)       /* MM4 screen px; by in world px (may be < 0) */
{
    int y = (int)(yw() >> 8);
    if (phase1_layout()) { *bx = xpx() + 32; *by = y; }
    else { *bx = (xpx() + 48) & 0xFF; *by = y + 8; }
}
/* scroll_y = $AF - base y (low byte); on borrow -16 */
static int scroll_y(void)
{
    int bx, by; base_pos(&bx, &by);
    int lo = ((by % 240) + 240) % 240;
    if (by < 0) lo = (by + 240) & 0xFF;      /* screen $FF: MM4's y byte */
    int v = 0xAF - lo;
    return v < 0 ? (v + 256 - 16) & 0xFF : v;
}
static int scroll_x(void) { int bx, by; base_pos(&bx, &by); return (0xC0 - bx) & 0xFF; }

/* ---- the layer: screen $0C, scrolled; the floor rows unscrolled ---------------------------- */
static void ask_layer(int k, int patched)
{
    int sy = scroll_y(), x = scroll_x(), w = 240 - sy, n = 0;
    Mm6x4Layer l = {0};
    l.top = 1; l.y = (uint8_t)sy; l.topx = 1; l.top_x = (uint8_t)x;
    l.screen = patched ? -1 : 0x0C;
    if (sy && w >= 3 && w <= 189) { Mm6x4Split s = {(uint8_t)w, 0, 0, 1, 0}; l.split[n++] = s; }
    Mm6x4Split f = {192, 0, 192, 1, 0};
    l.split[n++] = f;
    l.nsplit = (uint8_t)n;
    mm6x4_layer(k, &l);
}
/* $AC41: one $80-terminated strip of $AEDF ([hi lo n-1 tiles...], $FF ends) into the layer nametable */
static unsigned strip(unsigned at)
{
    unsigned i = at;
    while (r35(0xAEDFu + i) != 0xFF && r35(0xAEDFu + i) != 0x80 && i < at + 200) {
        unsigned a = (unsigned)(r35(0xAEDFu + i) << 8 | r35(0xAEDFu + i + 1)) & 0x3FF, n = r35(0xAEDFu + i + 2) + 1u;
        uint8_t buf[32];
        for (unsigned j = 0; j < n && j < 32; ++j) buf[j] = r35(0xAEDFu + i + 3 + j);
        if (!cyc_mod_isolated()) cyc_mod_ciram_upload(0x400u + a, buf, n > 32 ? 32 : n);
        i += 3 + n;
    }
    while (r35(0xAEDFu + i) != 0x80 && i < at + 220) ++i;
    return i + 1;
}

/* ---- palettes: MM4's whiteout (L_DE72) on the boss window's flash frames ------------------- */
static void whiteout(int k)
{
    uint8_t *m = sr();
    int white = b4w_flash_white(), was = (m[SR_FL] & FL_WHITE) != 0;
    if (!white && !was) return;
    unsigned set = b4w_rd(0x2E, 0xB550u + 0x0B), pal = 0xB590u + 20u * set;
    uint8_t c9[9];
    for (int r = 0; r < 3; ++r) for (int i = 0; i < 3; ++i) c9[3 * r + i] = white ? 0x20 : b4w_rd(0x2E, pal + 4u * (unsigned)(r + 1) + 1u + (unsigned)i) & 0x3F;
    b4w_bg_rows(k, c9);
    static const uint16_t k_save[6] = {O_PHASE + 8, O_AUX + 8, O_VXSUB + 8, O_VX + 8, O_VYSUB + 8, O_VY + 8};
    uint8_t save6[6];                                            /* sprite rows 2-3 kept in the base's spare fields */
    for (int i = 0; i < 6; ++i) save6[i] = R(k_save[i]);
    b4w_spr_white(white, save6);
    for (int i = 0; i < 6; ++i) W(k_save[i], save6[i]);
    m[SR_FL] = (uint8_t)(white ? m[SR_FL] | FL_WHITE : m[SR_FL] & ~FL_WHITE);
}

/* ---- children --------------------------------------------------------------------------- */
static void spawn_at(int x, int y, int sel, int *ox, int *oy)   /* entity_spawn_offset (fixed $F50B..) */
{
    *ox = x + (int)(fx(0xF50Bu + (unsigned)sel) | (int8_t)fx(0xF573u + (unsigned)sel) * 256);
    *oy = y + (int)(fx(0xF5DBu + (unsigned)sel) | (int8_t)fx(0xF643u + (unsigned)sel) * 256);
}
static int child(int k, int role, int x, int y)                 /* x MM4 screen px, y screen px */
{
    if (y < 0 || y >= 0xF0) return -1;
    int s = en_spawn(k, T_BC, page_x() + x, y, 0);
    if (s < 0) return -1;
    W(O_PHASE + s, role); W(O_TIMER + s, 0); W(O_AUX + s, 0);
    W(O_VXSUB + s, 0); W(O_VX + s, 0); W(O_VYSUB + s, 0); W(O_VY + s, 0);
    return s;
}
static int anim_phase(Obj *o, int sub, int t)                    /* MM4's anim phase after t renderer steps */
{
    int n = en_anim_frames(o, sub), len = en_anim_len(o, sub);
    if (n <= 0 || len <= 0) return 0;
    int d = len / n; if (d < 1) d = 1;
    return (t / d) % n;
}
static void ai_shot(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    o->cls = (uint8_t)(0x60 | (b4w_contact(T_BF) & 0x0F));         /* shape $8D: contact, deflects every shot */
    o->hitbox = (uint8_t)en_hitbox(2 * (fx(0xF9F4u + 0x0D) - 8), 2 * (fx(0xF9B4u + 0x0D) - 12));
    if (!(o->aux & 1)) {                                         /* $AC13: rides the port until anim phase 7 */
        if (!live() || sr()[SR_ST] >= S_SINK) { o->fate = 2; return; }
        int bx, by; base_pos(&bx, &by);
        o->x = (int32_t)(page_x() + ((bx - 0x28) & 0xFF)) << 8;
        o->y = (int32_t)(((by + 0x10) % 240 + 240) % 240) << 8;
        if (anim_phase(o, 0x95, o->timer) == 7) { o->aux |= 1; o->timer = 0; }
        else { en_anim(o, 0x95, o->timer, 1); o->timer = o->timer < 255 ? o->timer + 1 : 255; return; }
    }
    o->x += o->vx; o->y += o->vy;                                 /* $AC3B: straight on */
    int sx = px(o->x) - CAM_X;
    if (o->y < 0 || o->y >= 0xF0 << 8 || sx < -8 || sx > 263) { o->fate = 2; return; }
    en_anim(o, 0x96, o->timer, 1);
    o->timer = o->timer < 255 ? o->timer + 1 : 255;
}
static void fire_shot(Obj *o, int aimed, int straight)
{
    int bx, by, x, y; base_pos(&bx, &by);
    spawn_at(bx, by, 0x67, &x, &y);
    int s = child(o->stage, R_SHOT, x & 0xFF, y);
    if (s < 0) return;
    int vx, vy;
    if (aimed) b4w_aim(page_x() + (x & 0xFF), y, 0x200, &vx, &vy);
    else if (straight) { vx = -0x200; vy = 0; }
    else { vx = -0x1F6; vy = 0x63; }                              /* phase 1: $01.F6 left, $00.63 down */
    en_set_speed(s, vx, vy);
}
/* L_AE7C: 16 fireballs ($2E sub $19), velocities $AF94 / $AFA4 (x), $AFB4 / $AFC4 (y), music stop + sfx $25 */
static void burst(Obj *o, int x, int y)
{
    SOUND(0xF2);
    sfx(0x25);
    for (int i = 15; i >= 0; --i) {
        int s = child(o->stage, R_FIRE, x, y);
        if (s < 0) break;
        int vx = (int16_t)(r35(0xAFA4u + (unsigned)i) << 8 | r35(0xAF94u + (unsigned)i));
        int vy = (int16_t)(r35(0xAFC4u + (unsigned)i) << 8 | r35(0xAFB4u + (unsigned)i));
        en_set_speed(s, vx, vy);
    }
}
static void ai_fire(Obj *o)
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    if (o->timer) {
        o->x += o->vx; o->y += o->vy;
        int sx = px(o->x) - CAM_X;
        if (o->y < 0 || o->y >= 0xF0 << 8 || sx < 0 || sx > 255) { o->fate = 2; return; }
    }
    en_anim(o, 0x19, o->timer, 1);
    o->timer = o->timer < 255 ? o->timer + 1 : 1;
}
/* $3C ($9FE8): every 6 frames a $3B at offset $A02B[n] (5), sound $28; $3B ($9F85): sound $28, 9 blasts
 * ($80 sub $62) at offsets $9FDF[n], 1 then 2 per wave, waves 2 frames apart; $80: its anim, then gone */
static void ai_boom(Obj *o)
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    int role = o->phase & 0xF0, x = px(o->x) - page_x(), y = px(o->y);
    if (role == R_BLAST) {
        if (o->timer >= en_anim_len(o, 0x62)) { o->fate = 2; return; }
    } else if (role == R_SPAWN) {
        if (o->hp > 0) --o->hp;
        else {
            int cx, cy; spawn_at(x, y, b4w_rd(0x3B, 0xA02Bu + (unsigned)(o->aux & 7)), &cx, &cy);
            int s = child(o->stage, R_CHAIN, cx & 0xFF, cy);
            if (s >= 0) {
                sfx(0x28);
                o->hp = 6;
                if (++o->aux >= 5) { o->fate = 2; return; }
            }
        }
    } else {                                                      /* R_CHAIN */
        if (!(o->phase & 1)) { o->phase |= 1; sfx(0x28); o->hp = 0; }
        int n = -1;
        if (o->hp == 0) n = 1;
        else if (--o->hp == 0) n = 2;
        for (int i = 0; i < n; ++i) {
            int cx, cy; spawn_at(x, y, b4w_rd(0x3A, 0x9FDFu + (unsigned)(o->aux % 9)), &cx, &cy);
            if (child(o->stage, R_BLAST, cx & 0xFF, cy) < 0) { n = -1; break; }
            ++o->aux;
        }
        if (n > 0) { o->hp = 2; if (o->aux >= 9) { o->fate = 2; return; } }
    }
    en_anim(o, 0x62, o->timer, role != R_BLAST);
    o->timer = o->timer < 255 ? o->timer + 1 : 255;
}
static void spawner(Obj *o, int x, int y)
{
    int s = child(o->stage, R_SPAWN, x & 0xFF, y);
    if (s >= 0) W(O_HP + s, 0);
}

/* ---- the controller ---------------------------------------------------------------------- */
static int standing(void) { return R(0x94) != 7; }
static int idle(void) { return R(O_BANK) == 0x38 && R(O_CONT_HI) == 0x80 && R(O_CONT_LO) == 0x55; }   /* 38:8055 */
static void beam_out(void)                                        /* MM6's teleport on slot 0 (as mm6_boss4w.c) */
{
    int air = R(0x05C8) != 0 || R(0x05B1) != 0 || R(0x94) > 2;
    W(0x060D, 0); W(0x0624, 0);
    W(0x05DF, 0); W(0x05F6, 0); W(0x05B1, 0); W(0x05C8, 0);
    W(O_CONT_HI, 0x92); W(O_CONT_LO, air ? 0x08 : 0x3A);
}
static void place(Obj *o, int visible)                           /* the MM6 object at MM4's position */
{
    int y = (int)(yw() >> 8);
    o->x = (int32_t)(page_x() + xpx()) << 8;
    o->y = (int32_t)(y < 0 ? 0 : y > 0xEF ? 0xEF : y) << 8;
    o->hidden = !visible || y < 0;
}
static void move_y(int down, int v) { set_yw(yw() + (down ? v : -v)); }

static void controller(Obj *o)
{
    uint8_t *m = sr();
    int k = o->stage;
    if (!(m[SR_FL] & FL_INIT) || o->phase == 0) {                 /* its first frame: MM4's spawn state */
        for (int i = 0; i < EN_STAGE_RAM; ++i) m[i] = 0;
        m[SR_FL] = FL_INIT;
        m[SR_PAGE] = (uint8_t)(px(o->x) >> 8);
        m[SR_X] = (uint8_t)px(o->x); m[SR_Y] = (uint8_t)px(o->y);
        m[SR_ST] = S_GATE;
        o->phase = 1; o->hp = 0x1B; o->timer = 0; o->aux = 0;
        TRACE("[wm4] frame %u spawned (page %d, slot %d)\n", (unsigned)cyc_ring_frame, m[SR_PAGE], o->slot);
    }
    int st = m[SR_ST], hit = B4W_NONE;
    o->right = 0;
    /* hits (MM4 checks after the behaviours; here first, as the other boss files) */
    if (st == S_FIGHT) hit = b4w_hits(o, T_BC, B4W_WM4_1, 1);
    else if (st == S_PATROL) hit = b4w_hits(o, T_C0, B4W_WM4_2, 1);
    else W(O_INBOX + o->slot, 0);
    if (hit == B4W_KILLED && st == S_FIGHT) {                     /* $BC -> $C0 (L_8382: vars cleared) */
        m[SR_ST] = st = S_BREAK; m[SR_HPT] = 0; m[SR_V5] = 0; m[SR_V6] = 0;
        o->hp = 0x1B; W(O_HP + 8, 0xFF); W(0x0640, 0);
        TRACE("[wm4] frame %u phase 1 down: $C0\n", (unsigned)cyc_ring_frame);
    } else if (hit == B4W_KILLED && st == S_PATROL) {             /* $C0 -> $27 */
        m[SR_ST] = st = S_SINK; m[SR_HPT] = 0; m[SR_V5] = 0; m[SR_V6] = 0;
        o->hp = -1; W(O_HP + 8, 0xFF); W(0x0640, 0);
        TRACE("[wm4] frame %u phase 2 down: $27\n", (unsigned)cyc_ring_frame);
    }
    if (st != S_OUT && st != S_POSE) W(O_HP + 8, st == S_FIGHT || st == S_PATROL ? (uint8_t)o->hp : R(O_HP + 8));
    switch (st) {
    case S_GATE:                                                  /* player_death_freeze: music, state 9 */
        place(o, 0);
        if (!b2w_locked(m[SR_PAGE]) || !en_player_placed() || !idle()) break;   /* MM4: player state 0 */
        b4w_boss_music(k);
        b4w_lock_input(1);
        m[SR_ST] = S_REDRAW; m[SR_HPT] = 16;
        TRACE("[wm4] frame %u gate: redraw screen $0C\n", (unsigned)cyc_ring_frame);
        break;
    case S_REDRAW:                                                /* the deferred redraw (16 frames) */
        b4w_lock_input(1); place(o, 0);
        if (m[SR_HPT]) { --m[SR_HPT]; break; }
        set_yw(((int32_t)-240 + m[SR_Y]) * 256);                   /* y screen $FF, flags $90, 0.5 px/f down */
        m[SR_FL] |= FL_PARTS; m[SR_DIR] = 4; m[SR_ST] = S_DESCEND;
        for (int i = 0; i < 2; ++i) { int c = child(k, R_PART, xpx(), 0); if (c >= 0) W(O_AUX + c, i); }
        break;
    case S_DESCEND:
        b4w_lock_input(1);
        move_y(1, 0x80);
        if (yw() >> 8 == 0x70) {
            m[SR_ST] = S_FILL; m[SR_TICK] = 0;
            W(O_HP + 8, 0xFF); W(0x0642, 1); W(0x0640, 0);
            TRACE("[wm4] frame %u fill\n", (unsigned)cyc_ring_frame);
        } else break;
        /* fall through */
    case S_FILL: {
        b4w_lock_input(1);
        int bar = (int8_t)R(O_HP + 8);
        if (!(m[SR_TICK] & 7)) { ++bar; SOUND(0x31); W(O_HP + 8, (uint8_t)bar); }
        if (bar >= 0x1B) {
            b4w_lock_input(0);
            m[SR_ST] = S_FIGHT; m[SR_HPT] = 0x20; m[SR_V5] = 0x28;
            m[SR_FL] &= (uint8_t)~FL_PARTS;
            TRACE("[wm4] frame %u fight\n", (unsigned)cyc_ring_frame);
        }
        break;
    }
    case S_FIGHT:                                                 /* $AB0C: bob, volleys */
        move_y(m[SR_DIR] & 4, 0x80);
        if (--m[SR_HPT] == 0) {
            m[SR_HPT] = 0x40; m[SR_DIR] ^= 0x0C;
            if (m[SR_DIR] & 8) { m[SR_FL] |= FL_PARTS; m[SR_PCLK] = 0; }
        }
        if (!m[SR_V5]) {
            m[SR_V5] = r35(0xAEDCu + m[SR_V6]);
            fire_shot(o, 0, 0);
            if (++m[SR_V6] == 3) m[SR_V6] = 0;
        }
        --m[SR_V5];
        break;
    case S_BREAK: {                                               /* $AC41: hp pinned, two strips, explosions */
        if (!m[SR_HPT]) spawner(o, xpx(), (int)(yw() >> 8));
        unsigned at = strip(m[SR_HPT]);
        m[SR_HPT] = (uint8_t)at;
        if (++m[SR_V5] == 2) {
            m[SR_X] = (uint8_t)(m[SR_X] - 0x10); move_y(1, 8 << 8);
            m[SR_ST] = S_P2; m[SR_FL] &= (uint8_t)~FL_PARTS;
            W(O_HP + 8, 0xFF);
            TRACE("[wm4] frame %u phase 2\n", (unsigned)cyc_ring_frame);
        }
        break;
    }
    case S_P2:                                                    /* $ACC5: freeze again, settle at $70, refill */
        b4w_lock_input(1);
        if (!(m[SR_V6] & 1)) { if (!standing()) break; m[SR_V6] |= 1; b4w_boss_music(k); }
        if ((yw() >> 8) != 0x70) { move_y((yw() >> 8) < 0x70, 0x100); break; }
        if (!(m[SR_TICK] & 7)) {
            int bar = (int8_t)R(O_HP + 8);
            ++bar; SOUND(0x31); W(O_HP + 8, (uint8_t)bar);
            if (bar >= 0x1B) {
                b4w_lock_input(0);
                m[SR_ST] = S_PATROL; m[SR_DIR] = 2; m[SR_HPT] = 1; m[SR_V5] = 0x28; m[SR_V6] = 0;
                o->hp = 0x1B;
                TRACE("[wm4] frame %u patrol\n", (unsigned)cyc_ring_frame);
            }
        }
        break;
    case S_PATROL: {                                              /* $AD16 */
        if (--m[SR_HPT] == 0) {
            int c = 0;
            for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)          /* entry carry: a $BF ran before it (bank $35) */
                if (s != o->slot && R(O_TYPE + s) && (R(O_PHASE + s) & 0xF0) == R_SHOT && en_slot_kind(s) == T_BC) c = 1;
            unsigned a = en_rng4(0) + en_rng4(3) + (unsigned)c;
            W(EN_RNG4_E7, a & 0xFF);
            m[SR_HPT] = r35(0xAF8Au + (a & 7));
            m[SR_DIR] ^= 3;
        }
        int x = m[SR_X] << 8 | m[SR_XSUB];
        x += (m[SR_DIR] & 1) ? 0x80 : (m[SR_DIR] & 2) ? -0x80 : 0;
        m[SR_X] = (uint8_t)(x >> 8); m[SR_XSUB] = (uint8_t)x;
        if (m[SR_DIR] & 1) { if (m[SR_X] > 0x90) { m[SR_X] = 0x90; m[SR_DIR] ^= 3; } }
        else if (m[SR_X] <= 0x50) { m[SR_X] = 0x50; m[SR_DIR] ^= 3; }
        if (--m[SR_V5] == 0) {
            m[SR_V5] = 0x28;
            int ppx, ppy; en_player_pos(&ppx, &ppy);
            int straight = m[SR_X] < ppx - page_x() || abs(ppy - (int)(yw() >> 8)) < 0x30;
            fire_shot(o, !straight, 1);
        }
        break;
    }
    case S_SINK: {                                                /* $ADD6: 0.2 px/f to y $88, a $3C every 8th */
        move_y(1, 0x33);
        if (!(m[SR_TICK] & 7)) { int bx, by; base_pos(&bx, &by); spawner(o, bx, by); }
        if ((yw() >> 8) < 0x88) break;
        int bx, by; base_pos(&bx, &by);                           /* $AE16: scroll 0, the room cleared, the pod */
        m[SR_ST] = S_POD; m[SR_X] = (uint8_t)bx;
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
            if (s != o->slot && s != 8 && R(O_TYPE + s) && en_slot_kind(s) == T_BC) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF); }
        burst(o, bx, (int)(yw() >> 8));
        TRACE("[wm4] frame %u escape pod\n", (unsigned)cyc_ring_frame);
        /* fall through */
    }
    case S_POD:                                                   /* $AE4F: climbs 1 px/f off the top */
        move_y(0, 0x100);
        if (yw() >= 0) break;
        if (!standing()) { set_yw(-0x100); break; }
        m[SR_ST] = S_POSE; o->aux = 0xFF;
        SOUND(0x13);                                              /* fanfare (MM4 $0C) */
        TRACE("[wm4] frame %u fanfare, victory wait\n", (unsigned)cyc_ring_frame);
        break;
    case S_POSE:                                                  /* state $0B: the $0148 wait, then he teleports */
        b4w_lock_input(1);
        if (o->aux) { --o->aux; break; }
        if (!standing()) break;
        m[SR_ST] = S_OUT;
        W(0x0642, 0);
        b4w_lock_input(0);
        beam_out();
        TRACE("[wm4] frame %u teleport out\n", (unsigned)cyc_ring_frame);
        break;
    default:
        break;
    }
    st = m[SR_ST];
    m[SR_TICK]++;
    if (m[SR_FL] & FL_PARTS) m[SR_PCLK]++;
    /* the picture */
    if (st >= S_DESCEND && st <= S_SINK) ask_layer(k, st >= S_BREAK);
    if (st >= S_FIGHT && st <= S_SINK) whiteout(k);
    /* the object: hit target / pod */
    int sub = st <= S_FIGHT ? 0x30 : st <= S_SINK ? 0x94 : 0x97;
    place(o, st >= S_DESCEND && st <= S_POD);
    if (st == S_FIGHT) {
        o->cls = 0x10 | (b4w_contact(T_BC) & 0x0F);
        o->hitbox = (uint8_t)en_hitbox(2 * (fx(0xF9F4u + 0x30) - 8), 2 * (fx(0xF9B4u + 0x30) - 12));
    } else if (st == S_PATROL || st == S_P2) {
        o->cls = 0x10 | (b4w_contact(T_C0) & 0x0F);
        o->hitbox = (uint8_t)en_hitbox(2 * (fx(0xF9F4u + 0x0D) - 8), 2 * (fx(0xF9B4u + 0x0D) - 12));
    } else o->cls = 0;
    if (!o->hidden) en_anim(o, sub, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
}

/* ---- the base ($BB, slot 8: the bar) and the thrusters ($01) --------------------------------- */
static void ai_base(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    if (o->stage != W3) { o->fate = 2; return; }
    if (o->slot != 8) o->slot = b4w_to_slot8(o->slot);
    o->hp = (int8_t)R(O_HP + 8);                                  /* the controller keeps the bar */
    uint8_t *m = sr();
    int st = live() ? m[SR_ST] : S_GATE;
    if (st < S_DESCEND || st >= S_POD) { o->hidden = 1; o->cls = 0; return; }
    int bx, by; base_pos(&bx, &by);
    o->x = (int32_t)(page_x() + bx) << 8;
    o->y = (int32_t)(by < 0 ? 0 : by) << 8;
    o->hidden = by < 0;
    o->cls = o->hidden ? 0 : 0x60 | (b4w_contact(T_BB) & 0x0F);
    o->hitbox = (uint8_t)en_hitbox(2 * (fx(0xF9F4u + 0x2F) - 8), 2 * (fx(0xF9B4u + 0x2F) - 12));
    if (!o->hidden) en_anim(o, phase1_layout() ? 0x92 : 0x93, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
}
/* the list's $01 pair: MM4's slots $14 / $15 hold them (shape 0, RTS behaviour). Their MM6 kind is the
 * Robot Master stages' generated one (no sub $A0 there), so on Wily 3 they stay hidden and two $BC-kind
 * children (R_PART, made when the descent starts) are drawn instead; any other $01 is mm6_enemies.c's
 * placer (a solid block). */
static void ai_part(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    if (o->stage != W3 || !en_count(W3, T_BC)) {
        o->hidden = 1; o->phase = 1; o->cls = 0x50;
        o->hitbox = (uint8_t)en_hitbox(o->kd->hit_w, o->kd->hit_h);
        return;
    }
    o->cls = 0; o->hidden = 1;
    if (live() && sr()[SR_ST] >= S_BREAK) o->fate = 2;            /* $AC41 deletes them */
}
static void ai_thruster(Obj *o)                                   /* aux: 0 = slot $15 (x+32), 1 = slot $14 (x+60) */
{
    W(O_INBOX + o->slot, 0);
    o->cls = 0;
    uint8_t *m = sr();
    int st = live() ? m[SR_ST] : S_OUT;
    if (st >= S_BREAK) { o->fate = 2; return; }
    if (!(m[SR_FL] & FL_PARTS)) { o->hidden = 1; return; }
    int bx, by; base_pos(&bx, &by);
    int y = by + 48; if (y < 0) y += 240;                         /* MM4: y + 48 across the seam */
    o->x = (int32_t)(page_x() + bx + (o->aux ? 28 : 0)) << 8;
    o->y = (int32_t)(y % 240) << 8;
    o->hidden = 0;
    if (st == S_FIGHT && !o->aux && anim_phase(o, 0xA0, m[SR_PCLK]) == 0x12) m[SR_FL] &= (uint8_t)~FL_PARTS;
    en_anim(o, 0xA0, m[SR_PCLK], 1);
}

/* ---- lookups ------------------------------------------------------------------------------ */
static void ai(Obj *o)
{
    if (o->stage != W3) { o->fate = 2; return; }
    int role = o->phase & 0xF0;
    if (role == R_SHOT) { ai_shot(o); return; }
    if (role == R_FIRE) { ai_fire(o); return; }
    if (role >= R_SPAWN && role <= R_BLAST) { ai_boom(o); return; }
    if (role == R_PART) { ai_thruster(o); return; }
    controller(o);
}
AiFn b4w_wm4_ai(uint8_t type)
{
    if (type == T_BC) return ai;
    if (type == T_BB) return ai_base;
    if (type == T_01) return ai_part;
    return NULL;
}
/* the anims the $BC / $BB kinds show besides their spawn anims (pairs: the MM4 type whose anim bank holds it) */
int b4w_wm4_anims(int type, uint8_t *types, uint8_t *subs, int cap)
{
    static const uint8_t k_bc[][2] = { {T_BC, 0x30}, {T_C0, 0x94}, {T_27, 0x97}, {T_BF, 0x95}, {T_BF, 0x96}, {T_3B, 0x62}, {T_2E, 0x19}, {T_01, 0xA0} };
    static const uint8_t k_bb[][2] = { {T_BB, 0x93} };
    int n = 0;
    if (type == T_BC) for (unsigned i = 0; i < sizeof k_bc / 2 && n < cap; ++i) { types[n] = k_bc[i][0]; subs[n++] = k_bc[i][1]; }
    if (type == T_BB) for (unsigned i = 0; i < sizeof k_bb / 2 && n < cap; ++i) { types[n] = k_bb[i][0]; subs[n++] = k_bb[i][1]; }
    return n;
}
