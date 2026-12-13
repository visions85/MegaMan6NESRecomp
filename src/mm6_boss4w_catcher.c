/* [K4b] Mega Man 4's Cossack Catcher (Cossack 4 = crossover 58, MM4 stage $0B, boss room = MM4 screen $13,
 * MM6 page 21) and the rescue scene that ends the stage, on the MM4 fortress base (mm6_boss4w.h).
 * Research: tools/crossover/mm4/MM4_ENDGAME_BOSSES.md 2.4 (B.1-B.9); code bank $3D $B65D-$BA8B (the
 * boss), bank $3C $8850 / $8895 / $891A (player states $0C grabbed, $0D walk, $0E dialogue), bank $35
 * $A000 / $A971 / $A9B6 (Wily, Kalinka, Proto Man), bank $3A $9FE8 (the $3C explosion spawner). Every
 * table, palette, text and screen below is read from the player's MM4 ROM at run time.
 *
 * MM4 (and here):
 *   - The list's $92 (the base: hit target, contact 8) goes to slot 8; the list's $93 (claw) and $01
 *     (body sprite) are replaced by children of the $92 kind (R_CLAW, R_BODY), which the base keeps at
 *     (X, Y + 40) and (X, Y) every frame (L_B9C1).
 *   - Intro: the player stands (player_death_freeze) -> input lock, music $11, screen $14 into the
 *     layer nametable (CIRAM $400; MM4's progressive redraw: 17 frames), then "mode 6": the layer above
 *     line 144 at x = $C0 - X, y = $2F - Y (the machine body is BG), the room's own rows from 144 on.
 *     BG palettes 2-3 fade in from $BA60 - $30, +$10 every 16 ticks; then the bar fills (+1 / 8 ticks);
 *     the player is let go, the first hover is 240 frames (the fade counter's leftover).
 *   - Fight: hover / climb to a random height ($BA70) / patrol ($BA74, bounce at $28 / $E0) / dive at
 *     the player (1 in 8 within 16 px) / three $94 shots ($BA76 interval, $BA78-$BA89) / the grab
 *     (player under the claw: carried up to Y $2F, held 60 frames, dropped; 6 damage on landing).
 *   - hp floor 2 (3A:$833A on this screen): the bar never empties. At bar 2, the player not grabbed:
 *     bar off, palettes restored, the machine flees to ($C0, $2F), the split ends, the player walks to
 *     x $2C (state $0D) and 60 frames later Proto Man beams in with Kalinka; Kalinka walks to $88 and
 *     opens the text box (mode 8: split at line 184, the layer's rows 23-29 below it); three messages
 *     print one character a frame and wait for A / B; their end actions: Cossack jumps out (sub $76),
 *     the BG goes black and Wily ($A5) drops in while the machine explodes ($3C: five $3B), the player
 *     teleports out. mm6_wily4.c then runs the saucer scene (C4 -> saucer -> Wily 1).
 *
 * State (no C statics): en_stage_ram() bytes 0-15 on Cossack 4 while the base lives (SR_*), the base
 * (slot 8: phase = MM4 behaviour PC, timer = ent_hp, aux = redraw count, hp = bar) and the children of
 * the $92 kind (O_PHASE role R_*; aux = MM4 sub-type, timer = anim var3, hp = anim phase, vx / vy as
 * noted per role). The text box is drawn into the layer nametable (CIRAM: machine state). */
#include "mm6_boss4w.h"
#include "mm6_boss2w.h"
#include "mm6_music.h"
#include "mm6_layer4.h"
#include "mm6_enemies4x.h"
#include "mm6_crossover.h"
#include "cyc_mod.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define C4 (MM6X_MM4X_FIRST + 3)
enum { T_BASE = 0x92, T_CLAW = 0x93, T_BODY = 0x01, T_SHOT = 0x94, T_KAL = 0xA3, T_PROTO = 0xA4, T_WILY = 0xA5,
       MM4_STAGE = 0x0B, BODY_SCREEN = 0x14, ROOM_SECTION = 10 };
/* the base's behaviour PCs */
enum { P_SPAWN, P_FREEZE, P_REDRAW, P_FADE, P_FILL, P_HOVER, P_CLIMB, P_PATROL, P_DIVE, P_RECOVER, P_CARRY_GRIP,
       P_CARRY_UP, P_CARRY_HOLD, P_DROP, P_FLEE, P_EXIT };
/* children roles (O_PHASE) */
enum { R_CLAW = 0x81, R_BODY, R_SHOT, R_PROTO, R_KAL, R_WILY, R_SPAWN, R_EXPL, R_DEBRIS };
/* stage RAM (Cossack 4, while the base lives) */
enum { SR_FL, SR_TICK, SR_ANG, SR_VAR5, SR_VAR6, SR_DIR, SR_SUB, SR_APH, SR_AV3, SR_MODE, SR_PST, SR_4F8, SR_MSG,
       SR_CUR, SR_COL, SR_GRAB };
enum { FL_SHOWN = 1, FL_OVER = 2, FL_BLACK = 4, FL_INIT = 0x80 };
enum { M_ROOM = 0, M_SPLIT = 6, M_FLAT = 1, M_TEXT = 8 };        /* MM4 game_mode 0 (before), 6, 0 (after), 8 */
enum { PS_FREE = 0, PS_GRAB = 0x0C, PS_WALK = 0x0D, PS_TALK = 0x0E, PS_OUT = 0x08 };
enum { G_NONE, G_HELD, G_FALL };
#define IDLE_BANK 0x39
#define IDLE_HI 0x80
#define IDLE_LO 0x03

#define TRACE(...) do { if (b4w_tracing() || en_trace()) fprintf(stderr, __VA_ARGS__); } while (0)

static uint8_t r3d(unsigned a) { return b4w_rd(0x3D, a); }
static uint8_t r3c(unsigned a) { return b4w_rd(0x3C, a); }
static uint8_t fx(unsigned a) { return b4w_rd(0x3F, a); }
static uint8_t *sr(void) { return en_stage_ram(); }
static void sfx(uint8_t id) { mm6_music_mm4_scene(id); }
static int loc_x(const Obj *o) { return px(o->x) & 0xFF; }
static int page_of(const Obj *o) { return px(o->x) >> 8; }
static int loc_y(const Obj *o) { return px(o->y) & 0xFF; }
static void set_loc(Obj *o, int x, int y)
{
    if (x >= 0) o->x = ((page_of(o) << 8) + (x & 0xFF)) << 8 | (o->x & 0xFF);
    if (y >= 0) o->y = (y & 0xFF) << 8 | (o->y & 0xFF);
}
static void player_pos(int *x, int *y) { en_player_pos(x, y); }

/* MM6 hitbox of MM4 shape (contact half box $F9F4 / $F9B4, as mm6_enemies4x.c) */
static uint8_t hb4(int shape)
{
    int w = fx(0xF9F4u + (unsigned)(shape & 0x3F)), h = fx(0xF9B4u + (unsigned)(shape & 0x3F));
    int hw = 2 * (w - 8), hh = 2 * (h - 12);
    return (uint8_t)en_hitbox(hw < 8 ? 8 : hw, hh < 8 ? 8 : hh);
}
static void pad(uint8_t held, uint8_t pressed)                   /* as mm6_boss3w_machine.c */
{
    W(0x40, held); W(0x42, pressed); W(0x41, 0); W(0x43, 0);
    W(0x99, held & 0x0F); W(0x9A, pressed & 0x80); W(0x9E, 0);
}

/* ---- MM4 anims: (sub, phase, var3) as the renderer fixed $DCB7 steps them ---- */
static void anim_step3(Obj *o, uint8_t *sub, uint8_t *ph, uint8_t *v3)
{
    int n = en_anim_frames(o, *sub);
    if (!*sub || !n) { o->hidden = 1; return; }
    int dur = en_anim_len(o, *sub) / n;
    int old = *v3;
    *v3 = (uint8_t)(*v3 + 1);
    if (old >= dur - 1) { *v3 = 0; *ph = (uint8_t)(*ph >= n - 1 ? 0 : *ph + 1); }
    if (*ph >= n) *ph = 0;
    en_anim_hold(o, *sub, *ph);
}
/* a child's anim: aux = sub, timer = var3, hp = phase */
static void c_anim(Obj *o)
{
    uint8_t sub = o->aux, ph = (uint8_t)o->hp, v3 = (uint8_t)o->timer;
    anim_step3(o, &sub, &ph, &v3);
    o->hp = ph; o->timer = v3;
}
static void c_sub(Obj *o, int sub) { o->aux = (uint8_t)sub; o->hp = 0; o->timer = 0; }   /* entity_set_subtype */

/* ---- children ---- */
static int child(Obj *o, int role, int x, int y)
{
    int s = en_spawn(o->stage, T_BASE, x, y, 0);
    if (s < 0) return -1;
    W(O_PHASE + s, role); W(O_TIMER + s, 0); W(O_AUX + s, 0); W(O_HP + s, 0);
    en_set_speed(s, 0, 0);
    return s;
}
static int find_role(int role)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != 8 && R(O_TYPE + s) && en_slot_kind(s) == T_BASE && R(O_PHASE + s) == role) return s;
    return -1;
}
static void kill_slot(int s) { if (s >= 0) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF); } }
static void put(int s, int page, int x, int y)
{
    if (s < 0) return;
    W(O_XPAGE + s, page); W(O_X + s, x); W(O_XSUB + s, 0); W(O_YPAGE + s, 0); W(O_Y + s, y); W(O_YSUB + s, 0);
}
static uint8_t claw_sub(void) { int s = find_role(R_CLAW); return s < 0 ? 0 : R(O_AUX + s); }
static void set_claw(int sub)
{
    int s = find_role(R_CLAW);
    if (s < 0) return;
    W(O_AUX + s, sub); W(O_HP + s, 0); W(O_TIMER + s, 0);
}

/* ---- the layer (CIRAM $400): MM4's nametable A above the split = the room, screen $13, rows 0-17 (the
 * machine), and B's rows under it = screen $14 (the cable) rows 18-29, so the top part wraps from B's
 * last rows into A's first as MM4's scroll_y does when the machine is below Y $2F ---- */
static void screen_rows(uint8_t nt[0x400], int screen, int r0, int r1)
{
    const unsigned b = 0x20u | MM4_STAGE;
    unsigned lay = b4w_rd(b, 0xB500u + (unsigned)screen);
    for (int r = r0; r < r1; ++r)
        for (int x16 = 0; x16 < 16; ++x16) {
            int y16 = r >> 1;
            uint8_t blk = b4w_rd(b, 0xA900u + lay * 64u + (unsigned)(y16 >> 1) * 8u + (unsigned)(x16 >> 1));
            uint8_t mt = b4w_rd(b, 0xA500u + blk * 4u + (unsigned)(y16 & 1) * 2u + (unsigned)(x16 & 1));
            for (int t = 0; t < 2; ++t) nt[r * 32 + x16 * 2 + t] = b4w_rd(b, 0xA000u + 0x100u * (unsigned)((r & 1) * 2 + t) + mt);
            if (r & 1) continue;
            int sh = ((r & 2) ? 4 : 0) | ((x16 & 1) ? 2 : 0);
            nt[0x3C0 + (r >> 2) * 8 + (x16 >> 1)] &= (uint8_t)~(3 << sh);
            nt[0x3C0 + (r >> 2) * 8 + (x16 >> 1)] |= (uint8_t)((b4w_rd(b, 0xA400u + mt) & 3) << sh);
        }
}
static void draw_screen(void)
{
    uint8_t nt[0x400];
    memset(nt, 0, sizeof nt);
    screen_rows(nt, 0x13, 0, 18);
    screen_rows(nt, BODY_SCREEN, 18, 30);
    cyc_mod_ciram_upload(0x400, nt, sizeof nt);
}
static void text_box(void)                                        /* mode 8: B's rows 0-6 = screen $14's (blank) */
{
    uint8_t z[7 * 32];
    memset(z, 0, sizeof z);
    cyc_mod_ciram_upload(0x400 + 23 * 32, z, sizeof z);
    cyc_mod_ciram_upload(0x400 + 0x3E8, z, 24);
}
/* MM4's B nametable $2800 + off (the text box: rows 0-6 from line 184) = layer row 23 + */
static void text_put(unsigned off, uint8_t tile) { cyc_mod_ciram_upload(0x400 + 23 * 32 + (off & 0xFF), &tile, 1); }
static void ask_layer(const Obj *o)
{
    uint8_t *m = sr();
    if (m[SR_MODE] == M_ROOM) return;
    int split = m[SR_MODE] == M_SPLIT;
    int d = split ? loc_y(o) - 0x2F : 0;
    int xs = split ? (0xC0 - loc_x(o)) & 0xFF : 0;
    if (d < 0) d = 0;
    Mm6x4Layer l;
    memset(&l, 0, sizeof l);
    l.top = 1; l.screen = -1; l.topx = 1; l.top_x = (uint8_t)xs;
    int n = 0;
    if (d) {                                                      /* MM4: scroll_y = $2F - Y wraps into B's blank rows */
        l.y = (uint8_t)(240 - d);
        int line = d < 3 ? 3 : d;
        l.split[n++] = (Mm6x4Split){.line = (uint8_t)line, .layer = 1, .y = (uint8_t)(line - d), .cam = 0, .x = (uint8_t)xs};
    }
    l.split[n++] = (Mm6x4Split){.line = 144, .layer = 0, .y = 144, .cam = 1, .x = 0};   /* mode 6's IRQ $C235 */
    if (m[SR_MODE] == M_TEXT) l.split[n++] = (Mm6x4Split){.line = 184, .layer = 1, .y = 184, .cam = 0, .x = 0};   /* mode 8 */
    l.nsplit = (uint8_t)n;
    mm6x4_layer(o->stage, &l);
}

/* ---- palettes: BG 1 the room's, BG 2-3 $BA60 (- the fade level); SP 2-3 $BA68; MM4's whiteout ---- */
static void room_row(int row, uint8_t c[3])
{
    const unsigned b = 0x20u | MM4_STAGE;
    unsigned set = b4w_rd(b, 0xB550u + ROOM_SECTION);
    for (int i = 0; i < 3; ++i) c[i] = b4w_rd(b, 0xB590u + 20u * set + 4u * (unsigned)row + 1u + (unsigned)i) & 0x3F;
}
static void palettes(const Obj *o, int level)
{
    uint8_t *m = sr();
    uint8_t t9[9], want[9], c6[6];
    room_row(1, t9);
    for (int r = 0; r < 2; ++r) for (int i = 0; i < 3; ++i) t9[3 + 3 * r + i] = r3d(0xBA60u + 4u * (unsigned)r + 1u + (unsigned)i);
    b4w_bg_fade(t9, level, want);
    for (int i = 0; i < 3; ++i) want[i] = t9[i];
    int white = (m[SR_FL] & FL_OVER) ? 0 : b4w_flash_white();
    if (white) memset(want, 0x20, sizeof want);
    if (m[SR_FL] & FL_BLACK) memset(want, 0x0F, sizeof want);
    b4w_bg_rows(o->stage, want);
    for (int r = 0; r < 2; ++r) for (int i = 0; i < 3; ++i) c6[3 * r + i] = r3d(0xBA68u + 4u * (unsigned)r + 1u + (unsigned)i);
    b4w_spr_rows(c6, white);
}

/* ---- the player: grab (state $0C), walk (state $0D), dialogue (state $0E) ---- */
static int player_parked(void) { return R(O_BANK) == IDLE_BANK && R(O_CONT_HI) == IDLE_HI && R(O_CONT_LO) == IDLE_LO; }
static void park(void)
{
    int s = find_role(R_CLAW);
    if (s < 0 || player_parked()) return;
    int cont = R(O_CONT_HI) << 8 | R(O_CONT_LO);
    W(O_VXSUB + s, cont & 0xFF); W(O_VX + s, cont >> 8); W(O_VYSUB + s, 0); W(O_VY + s, R(O_BANK));
    W(O_BANK, IDLE_BANK); W(O_CONT_HI, IDLE_HI); W(O_CONT_LO, IDLE_LO);
}
static void unpark(void)
{
    int s = find_role(R_CLAW);
    if (s >= 0 && player_parked() && R(O_VY + s)) {
        W(O_BANK, R(O_VY + s)); W(O_CONT_HI, R(O_VX + s)); W(O_CONT_LO, R(O_VXSUB + s));
    }
    if (s >= 0) { W(O_VX + s, 0); W(O_VXSUB + s, 0); W(O_VY + s, 0); }
}
/* L_B9E3: claw X, base Y + 40 (pixels only: MM4 keeps both sub-pixels). The grab set his yvel to $FC.00
 * (4 down), which state $0C leaves alone while the claw is shut: kept in his (parked) O_VY / O_VYSUB, + = down */
static void pin_player(const Obj *o)
{
    W(O_XPAGE, page_of(o)); W(O_X, loc_x(o));
    W(O_YPAGE, 0); W(O_Y, (loc_y(o) + 0x28) & 0xFF);
    W(O_VXSUB, 0); W(O_VX, 0); W(O_VYSUB, 0); W(O_VY, 4);
}
/* MM4's solid bit at a world pixel (as mm6_enemies.c's entity probes: a switched cell reads as MM6's map) */
static int solid_at(int stage, int x, int y)
{
    int c = en4_coll(stage, x, y), on = 0;
    if (c < 0 || (mm6_crossover_cell_at(stage, x, y, 0, &on) >= 0 && on)) return en_solid(en_tile(stage, x, y));
    return c & 1;
}
static int player_free(void) { return sr()[SR_PST] == PS_FREE && sr()[SR_GRAB] == G_NONE; }   /* MM4 player_state < 2 */
/* state $0C (3C:$8850) once the claw is open: entity_player_collide with the player's probe 0 (fixed $D69E[0]:
 * y + $0C at x -7 / 0 / +7): y by yvel, then gravity $40 (cap 7). He stays parked meanwhile (MM6 neither
 * steers nor lands him: MM4 doesn't). On contact: pixel snapped to the tile (sub kept, as MM4), unparked, and
 * state $06 with 6 damage = a one-frame contact object of damage 6 at him (MM6's own hurt and knockback). */
static void grab_fall(Obj *o)
{
    uint8_t *m = sr();
    int32_t y24 = (int32_t)(R(O_Y) << 8 | R(O_YSUB)) + (int32_t)((int8_t)R(O_VY) << 8 | R(O_VYSUB));
    int x, y; player_pos(&x, &y);
    int ny = y24 >> 8, hit = 0;
    if (ny >= 0xF0) { unpark(); m[SR_GRAB] = G_NONE; return; }    /* (off the screen: MM6's own pit death) */
    W(O_Y, ny); W(O_YSUB, y24 & 0xFF);
    for (int i = -1; i <= 1 && !hit; ++i) hit = solid_at(o->stage, x + 7 * i, ny + 0x0C);
    if (!hit) {
        int vy = (int8_t)R(O_VY) << 8 | R(O_VYSUB);
        vy = vy + 0x40 > 0x700 ? 0x700 : vy + 0x40;
        W(O_VY, vy >> 8); W(O_VYSUB, vy & 0xFF);
        return;
    }
    W(O_Y, ((ny + 0x0C) & ~15) - 0x0C);
    W(O_VY, 0); W(O_VYSUB, 0);
    unpark();
    player_pos(&x, &y);
    int s = child(o, R_SHOT, x, y);
    if (s >= 0) { W(O_AUX + s, 0xFF); W(O_CLASS + s, 0xD6); W(O_HITBOX + s, en_hitbox(16, 16)); }
    m[SR_GRAB] = G_NONE;
    TRACE("[catcher] frame %u dropped player lands: 6 damage\n", (unsigned)cyc_ring_frame);
}
static void walk_player(Obj *o)                                   /* state $0D (3C:$8895) */
{
    uint8_t *m = sr();
    int x, y; player_pos(&x, &y);
    int lx = x - page_of(o) * 256;
    if (lx != 0x2C && !(m[SR_FL] & 0x40)) {
        if (abs(lx - 0x2C) > 2) { pad(lx < 0x2C ? 0x01 : 0x02, 0); return; }
        W(O_X, 0x2C); W(O_XSUB, 0); W(O_XPAGE, page_of(o));
    }
    if (!(m[SR_FL] & 0x40)) {                                     /* arrived: stand facing right */
        if (R(0x94) == 7) { pad(0, 0); return; }
        m[SR_FL] |= 0x40;
        pad(0, 0);
        W(O_FLAGS, R(O_FLAGS) | 0x40);
        TRACE("[catcher] frame %u player at $2C\n", (unsigned)cyc_ring_frame);
    }
    pad(0, 0);
    b2w_lock_input(1);
    if (!m[SR_4F8] || --m[SR_4F8]) return;
    int s = child(o, R_PROTO, page_of(o) * 256 + 0xD8, 0);     /* slot $13: $A4 sub $78 at ($D8, 0) */
    if (s < 0) { m[SR_4F8] = 1; return; }
    W(O_AUX + s, 0x78);
    en_set_speed(s, 0, -0x40);                                    /* MM4 runs his first fall step (0 px) in this frame */
    TRACE("[catcher] frame %u Proto Man drops in\n", (unsigned)cyc_ring_frame);
}
static void end_action(Obj *o, int msg)
{
    uint8_t *m = sr();
    if (msg == 0) {                                               /* $89E5: Cossack jumps out */
        if (m[SR_SUB] <= 0x76) return;
        m[SR_SUB] = 0x76; m[SR_APH] = 0; m[SR_AV3] = 0;
        o->right = 0;
        o->vy = 0x02D4;
        TRACE("[catcher] frame %u msg 0 done: Cossack jumps out\n", (unsigned)cyc_ring_frame);
    } else if (msg == 1) {                                        /* $8A04: black BG, Wily drops in, the machine explodes */
        int c = find_role(R_CLAW);
        if (c < 0 || R(O_AUX + c) != 0x6E) return;
        m[SR_FL] |= FL_BLACK;
        W(O_PHASE + c, R_WILY); W(O_AUX + c, 0x78); W(O_HP + c, 0); W(O_TIMER + c, 0);
        put(c, page_of(o), 0x68, 0); en_set_speed(c, 0, 0);
        int b = find_role(R_BODY);
        if (b >= 0) { W(O_PHASE + b, R_SPAWN); W(O_AUX + b, 0); W(O_HP + b, 0); W(O_TIMER + b, 0); en_set_speed(b, 0, 0); }
        TRACE("[catcher] frame %u msg 1 done: Wily, explosions\n", (unsigned)cyc_ring_frame);
    } else if (msg == 2) {                                        /* $8A5B: teleport out */
        m[SR_PST] = PS_OUT; m[SR_4F8] = 0;
        b2w_lock_input(0);
        W(0xF0, 1);                                               /* MM4: state $08 with transition timer 1 = the stage
                                                                   * ends next frame (no beam seen): mm6_wily4.c chains on */
        TRACE("[catcher] frame %u msg 2 done: teleport out\n", (unsigned)cyc_ring_frame);
    }
}
static void talk(Obj *o)                                          /* state $0E (3C:$891A) */
{
    uint8_t *m = sr();
    b2w_lock_input(1);
    unsigned msg = m[SR_MSG] > 2 ? 2 : m[SR_MSG];
    unsigned ptr = r3c(0x95F2u + msg) | (unsigned)r3c(0x95F5u + msg) << 8;
    if (!m[SR_CUR]) m[SR_COL] = 0x44;
    else m[SR_COL]++;
    for (;;) {
        uint8_t c = r3c(ptr + m[SR_CUR]);
        if (!(c & 0x80)) { text_put(m[SR_COL], c); m[SR_CUR]++; return; }
        if (c == 0xFD) { m[SR_COL] = 0x84; m[SR_CUR]++; continue; }
        if (c == 0xFE) {
            if (!(R(0x42) & 0xC0)) { text_put(0xAF, (m[SR_TICK] & 8) ? 0x2F : 0x00); return; }
            for (unsigned i = 0; i < 24; ++i) { text_put(0x44 + i, 0); text_put(0x84 + i, 0); }
            text_put(0xAF, 0);
            m[SR_CUR]++; m[SR_COL] = 0x44;
            continue;
        }
        end_action(o, (int)msg);
        return;
    }
}

/* ---- the base ---- */
static void face_player(Obj *o)                                   /* entity_set_facing */
{
    int x, y; player_pos(&x, &y);
    sr()[SR_DIR] = (uint8_t)((sr()[SR_DIR] & ~3) | (x >= px(o->x) ? 1 : 2));
}
/* LDA $E4 / ADC $E5 (carry c in, *co out) / STA $E4 (st 0) or $E5 (st 1); MM4's carry at each site noted there */
/* (measured against MM4's RAM: its behaviours see $E4-$E7 before this frame's LFSR step, which MM6's
 * framework has already made: the step is undone, the sum stored, the step made again) */
static uint8_t rnd(int mask, int st, int c, int *co)
{
    static const uint16_t k[4] = {EN_RNG4_E4, EN_RNG4_E5, EN_RNG4_E6, EN_RNG4_E7};
    uint8_t v[4], p[4];
    for (int i = 0; i < 4; ++i) v[i] = en_rng4(i);
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v[i] << 1 | (i < 3 ? v[i + 1] >> 7 : 0));
    unsigned a = p[0] + p[1] + (unsigned)c;
    p[st ? 1 : 0] = (uint8_t)a;
    int fb = ((p[0] >> 1) ^ (p[1] >> 1)) & 1;
    v[0] = (uint8_t)(fb << 7 | p[0] >> 1);
    for (int i = 1; i < 4; ++i) v[i] = (uint8_t)((p[i - 1] & 1) << 7 | p[i] >> 1);
    for (int i = 0; i < 4; ++i) W(k[i], v[i]);
    if (co) *co = a > 0xFF;
    return (uint8_t)(a & (unsigned)mask);
}
static void shots(Obj *o, int c)                                  /* L_B7CE (c: the carry MM4 arrives with) */
{
    uint8_t *m = sr();
    if (--m[SR_ANG]) return;
    m[SR_ANG] = r3d(0xBA76u + rnd(1, 0, c, NULL));
    uint8_t old = m[SR_DIR];
    face_player(o);
    uint8_t facing = m[SR_DIR];
    m[SR_DIR] = old;
    int sel = 0x52 | (facing & 1);
    for (int i = 2; i >= 0; --i) {
        int x = px(o->x) + (int)(fx(0xF50Bu + (unsigned)sel) | (int8_t)fx(0xF573u + (unsigned)sel) * 256);
        int y = px(o->y) + (int)(fx(0xF5DBu + (unsigned)sel) | (int8_t)fx(0xF643u + (unsigned)sel) * 256);
        int s = child(o, R_SHOT, x, y);
        if (s < 0) break;
        int vx = r3d(0xBA81u + (unsigned)i) << 8 | r3d(0xBA7Eu + (unsigned)i);
        int vy = r3d(0xBA87u + (unsigned)i) << 8 | r3d(0xBA84u + (unsigned)i);
        int dir = (facing & r3d(0xBA7Bu + (unsigned)i)) | r3d(0xBA78u + (unsigned)i);
        en_set_speed(s, (dir & 1) ? vx : (dir & 2) ? -vx : 0, (dir & 4) ? vy : (dir & 8) ? -vy : 0);
        W(O_AUX + s, 0x18);
    }
}
/* the base's own MM4 shape: bank $38 $829F[code] for the spawn code whose type ($820F[code]) is $92 ($EC on
 * the US Rev 1 ROM: extents h $2C / w $28) */
static int base_shape(void)
{
    for (unsigned c = 0; c < 0xC0; ++c)
        if (b4w_rd(0x38, 0x820Fu + c) == T_BASE) return b4w_rd(0x38, 0x829Fu + c) & 0x3F;
    return 0;
}
/* entity_same_screen (fixed $F95D) with the claw probe at Y + 40: L_B83D (patrol) forces shape 0, the dive's
 * check ($B88E) keeps the base's own shape. (MM4's height check is 8 less while the player slides.) */
static int grab_test(const Obj *o, int shape)
{
    int x, y; player_pos(&x, &y);
    int w = fx(0xF9F4u + (unsigned)shape), h = fx(0xF9B4u + (unsigned)shape);
    return abs(x - px(o->x)) < w && abs(y - ((loc_y(o) + 0x28) & 0xFF)) < h;
}
static void grab(Obj *o)                                          /* L_B8A9 */
{
    uint8_t *m = sr();
    o->timer = 0x1E; o->phase = P_CARRY_GRIP;
    set_claw(0x6C);
    m[SR_GRAB] = G_HELD;
    park();
    /* player sub 7 (MM4's jump / fall pose): MM6's own jump anim, as his code sets it at a jump (anim pointer
     * $B6D9, 2 frames long, frame 0; the timer runs down from $FF), as mm6_boss2w_machine.c */
    W(O_ANIM_HI, 0xB6); W(O_ANIM_LO, 0xD9); W(O_ANIM_LEN, 0x02); W(O_ANIM_PAIR, 0); W(O_ANIM_TIMER, 0xFF);
    W(O_VXSUB, 0); W(O_VX, 0); W(O_VYSUB, 0); W(O_VY, 4);         /* yvel $FC.00; pinned from the next frame */
    TRACE("[catcher] frame %u grab\n", (unsigned)cyc_ring_frame);
}
static int grab_check(Obj *o)                                     /* L_B83D: 1 = grabbed */
{
    if (!player_free()) return 0;
    if (grab_test(o, 0)) { grab(o); return 1; }
    return 0;
}
static void hp_floor_end(Obj *o)                                  /* L_B94C */
{
    uint8_t *m = sr();
    if (o->hp != 1 || !player_free() || (m[SR_FL] & FL_OVER)) return;
    W(0x0642, 0);
    m[SR_FL] |= FL_OVER;
    o->phase = P_FLEE;
    m[SR_PST] = PS_WALK;
    m[SR_4F8] = 60;
    o->cls = 0;
    int x, y; player_pos(&x, &y);
    W(O_FLAGS, (x - page_of(o) * 256) <= 0x2C ? R(O_FLAGS) | 0x40 : R(O_FLAGS) & ~0x40);
    TRACE("[catcher] frame %u hp floor: fight over, flee\n", (unsigned)cyc_ring_frame);
}
static void sync_parts(Obj *o)                                    /* L_B9C1 */
{
    put(find_role(R_BODY), page_of(o), loc_x(o), loc_y(o));
    put(find_role(R_CLAW), page_of(o), loc_x(o), (loc_y(o) + 0x28) & 0xFF);
}
static void move_y(Obj *o)                                        /* entity_process_y_vel: + = up (the move, then gravity:
                                                                   * Cossack's jump and Proto Man's drop take MM4's frames) */
{
    o->y -= o->vy;
    o->vy -= 0x40;
    if (o->vy < -0x0700) o->vy = -0x0700;
}

static void base(Obj *o)
{
    uint8_t *m = sr();
    int st = o->phase;
    switch (st) {
    case P_FREEZE:                                                /* player_death_freeze: wait for him standing */
        if (R(0x94) == 7) break;
        b4w_lock_input(1);
        b4w_boss_music(o->stage);
        draw_screen();
        o->phase = P_REDRAW; o->aux = 0;
        TRACE("[catcher] frame %u freeze: redraw screen $14\n", (unsigned)cyc_ring_frame);
        break;
    case P_REDRAW:                                                /* MM4's progressive writer: 17 frames */
        b4w_lock_input(1);
        if (++o->aux < 18) break;                           /* (aux 1 on the freeze frame's successor: 17 frames) */
        m[SR_TICK] = 0; m[SR_MODE] = M_SPLIT; o->timer = 0x30; o->phase = P_FADE;
        TRACE("[catcher] frame %u mode 6 (split $90)\n", (unsigned)cyc_ring_frame);
        /* fall through: the fade step at tick 0 */
    case P_FADE:
        b4w_lock_input(1);
        if (m[SR_TICK] & 0x0F) break;
        if (o->timer >= 0x10) { o->timer -= 0x10; break; }
        o->timer = (uint8_t)(o->timer - 0x10);                    /* $F0: the first hover */
        m[SR_ANG] = 0x78;
        b4w_start_bar(o);
        m[SR_TICK] = 0;
        m[SR_FL] |= FL_SHOWN;
        o->phase = P_FILL;
        TRACE("[catcher] frame %u faded in: bar\n", (unsigned)cyc_ring_frame);
        break;
    case P_FILL:
        b4w_lock_input(1);
        if (!b4w_fill_bar(o, m[SR_TICK])) break;
        b4w_lock_input(0);
        o->phase = P_HOVER;
        TRACE("[catcher] frame %u bar full: fight\n", (unsigned)cyc_ring_frame);
        /* fall through */
    case P_HOVER:                                                 /* $B702 */
        if (o->timer) {
            if (--o->timer == 0 && claw_sub() != 0x6E) set_claw(0x6E);
            break;
        }
        m[SR_VAR5] = r3d(0xBA70u + rnd(3, 1, 1, NULL));          /* (the entry carry: set, as measured) */
        if (m[SR_VAR5] != loc_y(o)) {
            m[SR_DIR] = (uint8_t)((m[SR_DIR] & 3) | (m[SR_VAR5] < loc_y(o) ? 8 : 4));
            o->phase = P_CLIMB;
            /* fall through to $B742 */
        } else goto patrol_pick;
        /* fall through */
    case P_CLIMB:                                                 /* $B742 */
        if (m[SR_VAR5] != loc_y(o)) {
            int c = loc_y(o) >= m[SR_VAR5];                       /* CMP ent_var5 */
            set_loc(o, -1, (m[SR_DIR] & 8) ? loc_y(o) - 1 : loc_y(o) + 1);
            shots(o, c);
            if (grab_check(o)) break;
            hp_floor_end(o);
            break;
        }
    patrol_pick:
        m[SR_VAR6] = r3d(0xBA74u + rnd(1, 1, 1, NULL));          /* C = 1: the CMP that matched */
        face_player(o);
        o->phase = P_PATROL;
        /* fall through */
    case P_PATROL: {                                              /* $B778 */
        int x = loc_x(o) + ((m[SR_DIR] & 1) ? 1 : (m[SR_DIR] & 2) ? -1 : 0);
        set_loc(o, x, -1);
        x = loc_x(o);
        if ((x >= 0xE0 && (m[SR_DIR] & 1)) || (x < 0x28 && (m[SR_DIR] & 2))) m[SR_DIR] ^= 3;
        int c = x >= 0x28;                                        /* CMP #$E0 / #$28 */
        if (--m[SR_VAR6] == 0) { o->timer = 0x78; o->phase = P_HOVER; }
        else {
            int px_, py_; player_pos(&px_, &py_);
            c = 1;                                                /* CMP #$10: out of range */
            if (abs(px_ - px(o->x)) < 0x10 && rnd(7, 0, 0, &c) == 0) { o->phase = P_DIVE; break; }
        }
        shots(o, c);
        if (grab_check(o)) break;
        hp_floor_end(o);
        break;
    }
    case P_DIVE: {                                                /* $B865 */
        set_loc(o, -1, loc_y(o) + 4);
        int floor = loc_x(o) < 0x58 ? 0x77 : 0x5F;
        if (loc_y(o) <= floor) { hp_floor_end(o); break; }
        set_loc(o, -1, floor);
        if (player_free() && grab_test(o, base_shape())) { grab(o); hp_floor_end(o); break; }
        o->phase = P_RECOVER;
        hp_floor_end(o);
        break;
    }
    case P_RECOVER:                                               /* $B93A */
        if (loc_y(o) == m[SR_VAR5]) { o->timer = 0x3C; o->phase = P_HOVER; }
        else set_loc(o, -1, loc_y(o) > m[SR_VAR5] ? loc_y(o) - 1 : loc_y(o) + 1);
        hp_floor_end(o);
        break;
    case P_CARRY_GRIP:                                            /* $B8DB */
        if (o->timer) { pin_player(o); o->timer--; hp_floor_end(o); break; }
        o->phase = P_CARRY_UP;
        /* fall through */
    case P_CARRY_UP:
        set_loc(o, -1, loc_y(o) - 1);
        pin_player(o);
        if (loc_y(o) <= 0x2F) { set_loc(o, -1, 0x2F); o->timer = 0x3C; o->phase = P_CARRY_HOLD; }
        hp_floor_end(o);
        break;
    case P_CARRY_HOLD:                                            /* $B90A */
        if (o->timer) { pin_player(o); o->timer--; hp_floor_end(o); break; }
        o->phase = P_DROP;
        /* fall through */
    case P_DROP:                                                  /* $B915 */
        if (claw_sub() != 0x6D) {
            set_claw(0x6D);
            if (m[SR_GRAB] == G_HELD) m[SR_GRAB] = G_FALL;        /* (still parked: grab_fall moves him) */
        }
        set_loc(o, -1, loc_y(o) + 4);
        if (loc_y(o) == 0x37) { o->timer = 0x3C; o->phase = P_HOVER; }
        hp_floor_end(o);
        break;
    case P_FLEE:                                                  /* $B9F3 */
        if (loc_y(o) != 0x2F) { set_loc(o, -1, loc_y(o) - 1); m[SR_4F8] = 60; break; }
        if (loc_x(o) != 0xC0) { set_loc(o, loc_x(o) < 0xC0 ? loc_x(o) + 1 : loc_x(o) - 1, -1); m[SR_4F8] = 60; break; }
        if (m[SR_MODE] == M_SPLIT) { m[SR_MODE] = M_FLAT; TRACE("[catcher] frame %u flee done: mode 0\n", (unsigned)cyc_ring_frame); }
        if (m[SR_SUB] == 0x76) o->phase = P_EXIT;
        break;
    case P_EXIT:                                                  /* $BA36 */
        if (loc_y(o) == 0x80) break;
        move_y(o);
        set_loc(o, loc_x(o) - 1, -1);
        if (loc_y(o) < 0x80) break;
        set_loc(o, -1, 0x80);
        if (!m[SR_MSG]) { m[SR_CUR] = 0; m[SR_MSG] = 1; TRACE("[catcher] frame %u Cossack down: msg 1\n", (unsigned)cyc_ring_frame); }
        break;
    default: break;
    }
}

static void ai_base(Obj *o)
{
    uint8_t *m = sr();
    if (o->phase == P_SPAWN) {                                    /* the list object's first frame */
        o->slot = b4w_to_slot8(o->slot);
        memset(m, 0, EN_STAGE_RAM);
        m[SR_FL] = FL_INIT;
        m[SR_SUB] = 0x7A; m[SR_DIR] = 2;
        o->vx = 0; o->vy = 0; o->timer = 0; o->aux = 0;
        o->hp = 0x1B;
        o->phase = P_FREEZE;
        child(o, R_CLAW, px(o->x), (loc_y(o) + 0x28) & 0xFF);
        child(o, R_BODY, px(o->x), loc_y(o));
        int c = find_role(R_CLAW), b = find_role(R_BODY);
        if (c >= 0) W(O_AUX + c, 0x6E);
        if (b >= 0) W(O_AUX + b, 0x83);
        TRACE("[catcher] frame %u spawned (page %d)\n", (unsigned)cyc_ring_frame, page_of(o));
    }
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {               /* the list's claw / body: replaced by children */
        int k = R(O_TYPE + s) ? en_slot_kind(s) : -1;
        if (k == T_CLAW || k == T_BODY) kill_slot(s);
    }
    m[SR_TICK]++;
    /* the player's states */
    if ((m[SR_GRAB] == G_HELD || m[SR_GRAB] == G_FALL) && !player_parked()) m[SR_GRAB] = G_NONE;   /* (died) */
    if (m[SR_GRAB] == G_FALL) grab_fall(o);
    if (m[SR_PST] == PS_WALK) walk_player(o);
    else if (m[SR_PST] == PS_TALK) talk(o);
    /* hits: the base is always shootable; hp floor 2 (bar 2 = o->hp 1) */
    if (o->phase >= P_HOVER && !(m[SR_FL] & FL_OVER)) {
        b4w_hits(o, T_BASE, B4W_CATCHER, 1);
        if (o->hp < 1) o->hp = 1;
    } else W(O_INBOX + o->slot, 0);
    base(o);
    if (o->phase != P_EXIT) sync_parts(o);                       /* (MM4's $BA36 skips L_B9A7: the parts stay) */
    if (o->phase == P_FADE) palettes(o, o->timer + 0x10);
    else if (o->phase >= P_FILL) palettes(o, 0);
    ask_layer(o);
    /* the base sprite (sub $7A; $76 Cossack jumping out) and its box */
    int shown = (m[SR_FL] & FL_SHOWN) != 0;
    o->cls = (!shown || (m[SR_FL] & FL_OVER)) ? 0 : (uint8_t)(0x10 | (m[SR_GRAB] != G_NONE ? 0 : (b4w_contact(T_BASE) & 0x0F)));
    o->hidden = !shown;
    if (shown) {
        uint8_t sub = m[SR_SUB], ph = m[SR_APH], v3 = m[SR_AV3];
        anim_step3(o, &sub, &ph, &v3);
        m[SR_APH] = ph; m[SR_AV3] = v3;
    }
}

/* ---- children ---- */
static void ai_shot(Obj *o)
{
    if (o->aux == 0xFF) {                                         /* the drop's 6 damage: one frame */
        if (o->timer++) { o->fate = 2; return; }
        o->cls = 0xD6; o->hidden = 1; W(O_INBOX + o->slot, 0);
        return;
    }
    o->cls = (uint8_t)(0xD0 | (b4w_contact(T_SHOT) & 0x0F));
    o->hitbox = hb4(0x0E);
    W(O_INBOX + o->slot, 0);
    if (o->timer) {
        o->x += o->vx; o->y += o->vy;
        if (o->y < 0 || o->y >= 240 << 8) { o->fate = 2; return; }
    }
    en_anim(o, 0x18, o->timer, 1);
    o->timer = o->timer < 255 ? o->timer + 1 : 1;
}
static void ai_part(Obj *o)                                       /* claw $93 / body $01: drawn, no box */
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    if (!(sr()[SR_FL] & FL_SHOWN)) { o->hidden = 1; return; }
    c_anim(o);
}
static void ai_proto(Obj *o)                                      /* $A4 (35:$A9B6) */
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    int pc = (o->vx >> 8) & 0xFF;
    if (pc == 0) {
        if (o->hp == 0) {                                         /* falling: anim held */
            o->timer = 0;
            move_y(o);
            if (px(o->y) > 0x84 && o->vy < 0) { o->y = 0x84 << 8; o->hp = 1; TRACE("[catcher] frame %u Proto Man lands\n", (unsigned)cyc_ring_frame); }
        }
        if (o->hp == 4 && o->aux == 0x78) {                       /* landed: stand, Kalinka */
            c_sub(o, 0x79);
            int k = find_role(R_KAL);
            kill_slot(k);
            int s = child(o, R_KAL, (px(o->x) & ~0xFF) + 0xC8, 0x84);
            if (s >= 0) { W(O_AUX + s, 0x74); en_set_speed(s, 60, 0); }
            o->vx = 1 << 8 | 60; o->vy = 0;
            TRACE("[catcher] frame %u Proto Man lands: Kalinka\n", (unsigned)cyc_ring_frame);
        }
    } else {                                                      /* $AA15 */
        int t = o->vx & 0xFF;
        if (t) {
            o->vx = 1 << 8 | (t - 1);
            if (t - 1 == 0) { c_sub(o, 0x78); o->hp = 4; }
        }
        if (!(o->vx & 0xFF) && o->hp == 2) {                      /* lift-off: accelerate up */
            o->timer = 0;
            o->vy += 0x40;
            o->y -= o->vy;
            if (o->y < 0) { o->fate = 2; return; }
        }
    }
    c_anim(o);
}
static void ai_kal(Obj *o)                                        /* $A3 (35:$A971): vx = the entrance delay */
{
    uint8_t *m = sr();
    o->cls = 0; W(O_INBOX + o->slot, 0);
    if (o->vx) { o->timer = 0; o->vx--; if (o->vx) { c_anim(o); return; } }
    if ((px(o->x) & 0xFF) != 0x88) o->x -= 0x100;
    else {
        o->timer = 0;
        if (m[SR_MODE] != M_TEXT) {
            m[SR_MODE] = M_TEXT; text_box(); m[SR_MSG] = 0; m[SR_CUR] = 0; m[SR_PST] = PS_TALK;
            TRACE("[catcher] frame %u Kalinka at $88: dialogue\n", (unsigned)cyc_ring_frame);
        }
        if (m[SR_MSG] == 1) o->right = 1;
    }
    if (m[SR_MSG] == 2) o->right = 0;                             /* Wily landed: her flip cleared */
    c_anim(o);
}
static void ai_wily(Obj *o)                                       /* $A5 (35:$A000) */
{
    uint8_t *m = sr();
    o->cls = 0; W(O_INBOX + o->slot, 0);
    if (o->aux == 0x78) {
        move_y(o);
        if (px(o->y) <= 0xA4) o->timer = 0;
        else {
            o->y = 0xA4 << 8;
            if (o->hp == 4) {
                c_sub(o, 0x71);
                m[SR_CUR] = 0; m[SR_MSG] = 2;
                TRACE("[catcher] frame %u Wily lands: msg 2\n", (unsigned)cyc_ring_frame);
            }
        }
    }
    c_anim(o);
}
static int spawn_offset(const Obj *o, int role, int sel)        /* entity_spawn_offset */
{
    int x = px(o->x) + (int)(fx(0xF50Bu + (unsigned)sel) | (int8_t)fx(0xF573u + (unsigned)sel) * 256);
    int y = px(o->y) + (int)(fx(0xF5DBu + (unsigned)sel) | (int8_t)fx(0xF643u + (unsigned)sel) * 256);
    return child((Obj *)o, role, x, y);
}
static void ai_spawn(Obj *o)                                      /* $3C (3A:$9FE8): vx = delay, hp = count */
{
    o->cls = 0; o->hidden = 1; W(O_INBOX + o->slot, 0);
    if (o->vx) { o->vx--; return; }
    int s = spawn_offset(o, R_EXPL, b4w_rd(0x3B, 0xA02Bu + (unsigned)(o->hp % 5)));
    if (s < 0) return;
    sfx(0x28);
    o->vx = 6;
    if (++o->hp >= 5) o->fate = 2;
}
static void ai_expl(Obj *o)                                       /* $3B (3A:$9F85): 9 debris blasts, 2 a wave, 2 frames
                                                                   * apart (vx = wave timer, hp = chain stage) */
{
    o->cls = 0; o->hidden = 1; W(O_INBOX + o->slot, 0);
    if (!o->timer) { o->timer = 1; sfx(0x28); }
    int n;
    if (!o->vx) n = 1;
    else { if (--o->vx) return; n = 2; }
    while (n--) {
        int s = spawn_offset(o, R_DEBRIS, b4w_rd(0x3A, 0x9FDFu + (unsigned)(o->hp % 9)));
        if (s < 0) break;
        W(O_AUX + s, 0x62);
        o->hp++;
    }
    o->vx = 2;
    if (o->hp >= 9) o->fate = 2;
}
static void ai_debris(Obj *o)                                     /* $80 sub $62: the anim once */
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    int ph = o->hp;
    c_anim(o);
    if (o->hp < ph) o->fate = 2;
}
static void ai(Obj *o)
{
    if (!mm6x_is_mm4x(o->stage) || o->stage != C4) { o->hidden = 1; return; }
    if (o->slot == 8 || o->phase < 0x80) { ai_base(o); return; }
    if (o->hp < 0 || o->hp >= 0x10) o->hp = 0;                   /* a child's first frame: the framework wrote the kind's hp */
    switch (o->phase) {
    case R_CLAW: case R_BODY: ai_part(o); break;
    case R_SHOT: ai_shot(o); break;
    case R_PROTO: ai_proto(o); break;
    case R_KAL: ai_kal(o); break;
    case R_WILY: ai_wily(o); break;
    case R_SPAWN: ai_spawn(o); break;
    case R_EXPL: ai_expl(o); break;
    case R_DEBRIS: ai_debris(o); break;
    default: o->fate = 2; break;
    }
}

AiFn b4w_catcher_ai(uint8_t type) { return type == T_BASE ? ai : NULL; }
int b4w_catcher_anims(int type, uint8_t *types, uint8_t *subs, int cap)
{
    static const uint8_t k[][2] = {
        {T_BASE, 0x76}, {T_CLAW, 0x6C}, {T_CLAW, 0x6D}, {T_CLAW, 0x6E}, {T_BODY, 0x83}, {T_SHOT, 0x18},
        {T_KAL, 0x74}, {T_PROTO, 0x78}, {T_PROTO, 0x79}, {T_WILY, 0x71}, {0x80, 0x62},
    };
    int n = 0;
    if (type == T_BASE) for (unsigned i = 0; i < sizeof k / 2 && n < cap; ++i) { types[n] = k[i][0]; subs[n++] = k[i][1]; }
    return n;
}
/* frame end on Cossack 4: the grabbed player stays pinned under the claw */
/* MM4 turns the player's meters off with the boss bar at the hp floor ($0130 / $0131 = 0, L_B94C) and they
 * stay off to the stage end. MM6 draws them every frame (3E:CF4A from D1D4: CFCA, 7 tiles $81-$84 / $9F from
 * y $48 up; life at x $18, the weapon bar at x $10): taken off the OAM page here (frame end: the page the next
 * NMI sends, as mm6_boss2w_machine.c edits it) */
static void hide_meters(void)
{
    for (int i = 0; i < 256; i += 4) {
        int y = R(0x0200 + i), t = R(0x0201 + i), x = R(0x0203 + i);
        if ((x == 0x10 || x == 0x18) && y >= 0x10 && y <= 0x48 && ((t >= 0x81 && t <= 0x84) || t == 0x9F)) W(0x0200 + i, 0xF8);
    }
}
void b4w_catcher_frame(int k)
{
    if (k != C4) return;
    uint8_t *m = sr();
    if (!(m[SR_FL] & FL_INIT)) return;
    if (m[SR_FL] & FL_OVER) hide_meters();
    /* MM4 shows mode 8 (the text box at 184) through its 17-frame stage-end fade; MM6's objects stop when $F0
     * is written, so the frame end keeps asking for it (SR_4F8 counts: the walk's countdown is over by then) */
    if (m[SR_PST] == PS_OUT && m[SR_MODE] == M_TEXT && m[SR_4F8] < 17) {
        Mm6x4Layer l;
        memset(&l, 0, sizeof l);
        l.top = 1; l.screen = -1; l.topx = 1;
        l.split[0] = (Mm6x4Split){.line = 144, .layer = 0, .y = 144, .cam = 1, .x = 0};
        l.split[1] = (Mm6x4Split){.line = 184, .layer = 1, .y = 184, .cam = 0, .x = 0};
        l.nsplit = 2;
        mm6x4_layer(k, &l);
        TRACE("[catcher] frame %u stage end: mode 8 kept (%d)\n", (unsigned)cyc_ring_frame, m[SR_4F8]);
        m[SR_4F8]++;
    }
    if (en_slot_kind(8) != T_BASE) return;
    if (m[SR_GRAB] == G_HELD && player_parked() && !(R(O_PHASE + 8) == P_CARRY_GRIP && R(O_TIMER + 8) == 0x1E)) {   /* (not the grab frame) */
        W(O_X, R(O_X + 8)); W(O_XPAGE, R(O_XPAGE + 8));
        W(O_Y, (R(O_Y + 8) + 0x28) & 0xFF);
    }
}
