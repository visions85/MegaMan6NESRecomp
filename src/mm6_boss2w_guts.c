/* Mega Man 2's Guts-Dozer (Wily 3, boss_id 10). MM2: tools/crossover/mm2/MM2_WILY.md 3.3;
 * 0B gutsdozer_ai (phases 0B:2486-2698, attacks gutsdozer_spawn_tick 0B:2714), turret 0E
 * gutsdozer_turret_ai, deck 0E boss_body_ai.
 *
 * The tank is BG art in MM2 (bank $0B $B200 CHR into BG tiles $10-$E1; 11 nametable runs from
 * gutsdozer_nt_addr_hi / lo / length (0B:$A9C0 / $A9CB / $A9D6, ids counting up from $10), 8
 * rows of 22 tiles from gutsdozer_nt_tile_data (0B:$A9E1), attributes gutsdozer_attr_data
 * (0B:$AA91)) that MM2 moves with its camera offset. Here it is drawn into the split layer's
 * canvas at its own rows (6-23) and shown in a band of two splits (lines 48 and 192) scrolled to
 * the tank's x; the floor and the rest of the room stay the stage's. The tank's left edge is at
 * screen x T = MM2's camera_x_offset (0 = 256, off screen right).
 *
 * The controller ($8A: the head, MM2's boss sprite $71, in slot 8) is placed on the boss page
 * ($0F = MM2 screen $27) by mm6_enemies.c's Wily build. Phases: P1 draws and fills the bar
 * (input held, music $0B); P2 rolls in left at 0.375 px/f and attaches its parts at T = $D7
 * (turret $69, y $7F), $C7 (the head: hit box), $A7 (the deck $63: a platform 176 px wide,
 * top y $90, that carries the player) and $8C (a front contact box $67, y $68), from
 * gutsdozer_spawn_screen_table (0B:$950D); P3 left to T $30, P4 waits $7D frames, P5 right to
 * $80, P6 waits $7D, back to P3. Every 63 frames: player 56 px or more away: the turret rises
 * and a Neo Metall $34 is launched (at most two out; MM2's Wily 3 Met: b2w_guts_met); nearer: a $35 shell is lobbed (x speed by
 * the distance). Death: the 13-step palette fade of dragon_phase7_ai, then MM6's ending. */
#include "mm6_boss2w.h"
#include "mm6_music.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PAGE = 0x0F, TURRET = 0x69, DECK = 0x63, FRONT = 0x67, MET = 0x34, SHELL = 0x35 };
/* en_stage_ram() bytes (Wily 3) */
enum { SR_FIGHT, SR_BG, SR_OFF, SR_OFFSUB, SR_TURRET_UP, SR_PARTS, SR_PAL_T, SR_PAL_I };
static uint8_t *sr(void) { return en_stage_ram(); }
static int s_ran;
static int tank_x(void) { return sr()[SR_OFF] ? sr()[SR_OFF] : 256; }

/* ---- the art ---- */
static void draw_canvas(int t)
{
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    uint8_t blank = ci && len >= 0x800 ? ci[(size_t)(R(0xFA) & 1) * 0x400u + 2 * 32 + 16] : 0;
    b2w_canvas_clear(blank);
    int ncol = (256 - t + 7) / 8;                             /* the columns on screen (no wrap) */
    unsigned tile = 0x10;
    for (unsigned i = 0; i < 11; ++i) {
        unsigned a = b2w_rd(11, 0xA9C0u + i) << 8 | b2w_rd(11, 0xA9CBu + i), n = b2w_rd(11, 0xA9D6u + i);
        int row = (int)((a - 0x2000u) / 32), col = (int)((a - 0x2000u) % 32);
        for (unsigned j = 0; j < n; ++j, ++tile) if (col + (int)j < ncol) b2w_canvas_put(col + (int)j, row, (uint8_t)tile);
    }
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 22 && c < ncol; ++c) b2w_canvas_put(c, 16 + r, b2w_rd(11, 0xA9E1u + (unsigned)(r * 22 + c)));
    for (int r = 0; r < 5; ++r)
        for (int c = 0; c < 6; ++c) {
            uint8_t v = b2w_rd(11, 0xAA91u + (unsigned)(r * 6 + c));
            for (int q = 0; q < 4; ++q) b2w_canvas_pal(c * 2 + (q & 1), (1 + r) * 2 + (q >> 1), v >> (2 * q) & 3);
        }
}
/* MM2 palette_anim_update (0F:$C427) with the target 2 / counter 4 gutsdozer_phase1_ai sets: every
 * 5th frame the BG palette becomes the next of the stage's two animation frames (the Wily stage
 * palette set at (stage & 7):$BF00, copied by chr_upload_init to $0354: frames at $0376 =
 * $BF22 + 16 i; Guts-Dozer's colours, the treads' greys $00 / $10 swapping). Until the death,
 * whose fade starts from the palette shown (MM2 clears the counter there). */
static void cycle_palette(int k)
{
    uint8_t *m = sr();
    if (++m[SR_PAL_T] <= 4) return;
    m[SR_PAL_T] = 0;
    m[SR_PAL_I] = (uint8_t)((m[SR_PAL_I] + 1) & 1);
    unsigned bank = (unsigned)mm6x_mm2_stage(k) & 7u;
    for (unsigned i = 0; i < 16; ++i) W(0x0360 + i, b2w_rd(bank, 0xBF22u + 16u * m[SR_PAL_I] + i));
    W(0x46, 1);
}

static void upload_chr(void)
{
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    if (!chr || len < 0x1000) return;
    for (unsigned i = 0; i < 0xD20; ++i) {
        uint8_t b = b2w_rd(11, 0xB200u + i);
        if (chr[0x100 + i] != b) cyc_mod_chr_poke((uint16_t)(0x100 + i), b);
    }
}
void b2w_guts_frame(int k)
{
    (void)k;
    if (!s_ran) return;
    s_ran = 0;
    if (!sr()[SR_BG]) return;
    upload_chr();
    draw_canvas(tank_x());
    b2w_canvas_upload(0);                                 /* the stage's nametable stays */
}
static void ask_layer(int k)
{
    Mm6x4Layer l;
    memset(&l, 0, sizeof l);
    l.top = 0; l.screen = -1; l.nsplit = 2;
    l.split[0].line = 48; l.split[0].layer = 1; l.split[0].y = 48; l.split[0].x = (uint8_t)(-tank_x());
    l.split[1].line = 192; l.split[1].layer = 0; l.split[1].y = 192; l.split[1].cam = 1;
    mm6x4_layer(k, &l);
}

/* ---- the head / controller (slot 8) ---- */
enum { P_WAIT, P_DRAW, P_ROLL, P_LEFT, P_PAUSE_L, P_RIGHT, P_PAUSE_R, P_DEATH };
enum { HEAD_DX = 56, HEAD_Y = 0x4B };
static void attack(Obj *o)
{
    if (--o->aux > 0) return;                                 /* every 63 frames */
    o->aux = 0x3F;
    int x, y; en_player_pos(&x, &y);
    int bx = px(o->x), by = px(o->y), d = abs(x - bx);
    if (d >= 0x38) {
        sr()[SR_TURRET_UP] = 1;
        if (en_count(o->stage, MET) >= 2) return;
        int s = en_spawn(o->stage, MET, bx, by + 0x30, 0);
        if (s >= 0) en_set_speed(s, -0x1C4, -0x2D4);         /* MM2: x 1.C4 left, y 2.D4 up */
    } else {
        sr()[SR_TURRET_UP] = 0;
        int v = (d >= 0x10 ? d - 0x10 : 0) * 8;
        int s = en_spawn(o->stage, SHELL, bx, by + 0x10, 0);
        if (s >= 0) en_set_speed(s, -v, -0x400);
        o->timer = 18;                                        /* boss sprite anim 1 (2 x 9 frames) */
    }
}
static void ai_guts(Obj *o)
{
    s_ran = 1;
    o->right = 0;
    int t = tank_x();
    switch (o->phase) {
    case P_WAIT:
        o->hidden = 1; o->cls = 0; o->x = (int32_t)(b2w_cam_x() + 0x80) << 8;
        if (!b2w_locked(PAGE)) return;
        memset(sr(), 0, EN_STAGE_RAM);
        sr()[SR_FIGHT] = 1; sr()[SR_BG] = 1;
        o->slot = b2w_to_slot8(o->slot);
        b2w_start_bar(o);
        SOUND(0x0C);
        o->phase = P_DRAW; o->timer = 0;
        return;
    case P_DRAW:                                              /* MM2: 105 + 11 + 8 + 5 frames */
        b2w_lock_input(1);
        o->hidden = 1; o->cls = 0;
        b2w_fill_bar(o);
        if (++o->timer >= 129 && o->hp >= 0x1B) { o->phase = P_ROLL; o->timer = 0; }
        break;
    case P_ROLL: {
        unsigned off = (unsigned)(sr()[SR_OFF] << 8 | sr()[SR_OFFSUB]);
        off = (off - 0x60) & 0xFFFF;
        sr()[SR_OFF] = (uint8_t)(off >> 8); sr()[SR_OFFSUB] = (uint8_t)off;
        int ot = off >> 8;
        if (ot == 0xD7 && !(sr()[SR_PARTS] & 1)) { sr()[SR_PARTS] |= 1; en_spawn(o->stage, TURRET, b2w_cam_x() + 0xFF, 0x7F, 0); }
        if (ot == 0xA7 && !(sr()[SR_PARTS] & 2)) {
            sr()[SR_PARTS] |= 2;
            int s = en_spawn(o->stage, DECK, b2w_cam_x() + 0xFF - 28, 0xA4, 0);
            if (s >= 0) W(O_AUX + s, 0);
            s = en_spawn(o->stage, DECK, b2w_cam_x() + 0xFF + 28 - 56, 0xA4, 0);
            if (s >= 0) W(O_AUX + s, 1);
        }
        if (ot == 0x8C && !(sr()[SR_PARTS] & 4)) { sr()[SR_PARTS] |= 4; en_spawn(o->stage, FRONT, b2w_cam_x() + 0xFF, 0x68, 0); }
        if (ot == 0x8C) { o->phase = P_LEFT; o->aux = 0x3F; }
        o->hidden = ot > 0xC7 || !ot;                         /* the head attaches at T $C7 */
        break;
    }
    case P_LEFT: case P_RIGHT: {
        int left = o->phase == P_LEFT;
        unsigned off = (unsigned)(sr()[SR_OFF] << 8 | sr()[SR_OFFSUB]);
        off = (left ? off - 0x60 : off + 0x60) & 0xFFFF;
        sr()[SR_OFF] = (uint8_t)(off >> 8); sr()[SR_OFFSUB] = (uint8_t)off;
        if ((off >> 8) == (left ? 0x30 : 0x80)) { o->phase = left ? P_PAUSE_L : P_PAUSE_R; o->timer = 0x7D; }
        o->hidden = 0;
        attack(o);
        break;
    }
    case P_PAUSE_L: case P_PAUSE_R:
        o->hidden = 0;
        if (--o->timer <= 0) o->phase = o->phase == P_PAUSE_L ? P_RIGHT : P_LEFT;
        attack(o);
        break;
    case P_DEATH:
        o->cls = 0; o->hidden = (R(0xF3) & 4) != 0;
        sr()[SR_FIGHT] = 2;
        if (!(R(0xF3) & 0x0F)) {
            for (int i = 0; i < 16; ++i) { int v = R(0x0360 + i) - 0x10; W(0x0360 + i, v < 0 ? 0x0F : v); }
            for (int i = 8; i < 16; ++i) { int v = R(0x0370 + i) - 0x10; W(0x0370 + i, v < 0 ? 0x0F : v); }
            W(0x46, 1);
            if (--o->timer <= 0) { W(0x0642, 0); b2w_end_fight(o); return; }
        }
        break;
    }
    t = tank_x();
    if (o->phase >= P_ROLL && o->phase < P_DEATH && !o->hidden) {
        o->x = (int32_t)(b2w_cam_x() + t + HEAD_DX) << 8; o->y = HEAD_Y << 8;
        o->cls = (uint8_t)(0x10 | 4);
        if (b2w_hits(o, 10) == 2) { o->phase = P_DEATH; o->timer = 0x0D; o->cls = 0; }
        if (o->timer > 0 && o->phase != P_PAUSE_L && o->phase != P_PAUSE_R) --o->timer;
        en_hold(o, o->phase < P_DEATH && o->timer > 0 && o->phase != P_PAUSE_L && o->phase != P_PAUSE_R ? 1 : 0);
    } else if (o->phase < P_ROLL) o->x = (int32_t)(b2w_cam_x() + 0x80) << 8;
    if (o->phase >= P_DRAW && o->phase < P_DEATH) cycle_palette(o->stage);
    if (o->phase >= P_DRAW) ask_layer(o->stage);
}

/* ---- parts: they ride with the tank ---- */
static void ai_turret(Obj *o)
{
    if (sr()[SR_FIGHT] != 1) { o->fate = 2; return; }
    o->x = (int32_t)(b2w_cam_x() + tank_x() + 40) << 8;
    int y = px(o->y);
    if (sr()[SR_TURRET_UP]) { if (y >= 0x68) o->y -= 0x80; }   /* 0.5 px/f between $68 and $7F */
    else if (y < 0x7F) o->y += 0x80;
    o->right = 0;
    en_hold(o, 0);
    o->cls = (uint8_t)(0x60 | 4);
    en_take_hits(o);
}
void b2w_guts_deck(Obj *o)
{
    if (sr()[SR_FIGHT] != 1) { o->fate = 2; return; }
    int32_t x0 = o->x, y0 = o->y;
    int ride = en_rider(o);
    /* two halves 120 px wide (MM6 hit box $53) cover MM2's 176 px deck: centres T + 88 -/+ 28 */
    int sx = tank_x() + 88 + (o->aux ? 28 : -28);
    o->x = (int32_t)(b2w_cam_x() + (sx > 255 ? 255 : sx)) << 8;   /* (kept on screen while it rolls in) */
    o->hidden = 1;
    o->hitbox = 0x53;
    en_oneway(o);
    en_carry(o, ride, x0, y0);
}
void b2w_guts_front(Obj *o)
{
    if (sr()[SR_FIGHT] != 1) { o->fate = 2; return; }
    int sx = tank_x() + 115;
    o->x = (int32_t)(b2w_cam_x() + (sx > 255 ? 255 : sx)) << 8;
    o->hidden = 1;
    o->hitbox = (uint8_t)en_hitbox(80, 64);
    o->cls = (uint8_t)(0xD0 | 4);
}

/* The Neo Metall $34 Guts-Dozer launches: on Wily 3 MM2's $34 AI (0E mecha_fire_ai) jumps to its
 * Wily 3 branch (picopico_wily3_entry 0E:$AB4F), not the stage Met's hide-and-shoot: launched at
 * x 1.C4 left / y 2.D4 up with gravity (flags $87: shootable, not shielded, facing left), it gets a
 * second kick (y speed's whole part set to 3 up, its fraction kept) the first time it is at y >= $80,
 * then on the floor (check_vert_tile_collision, 8 x 16) walks left at 1 px/f (y speed FF.00) for
 * good: it never turns, hides or fires. Anim ids 0-4, then 3-4 looping (id 5 -> 3).
 * mm6_enemies_metal.c's $34 AI hands its Wily 3 objects here. */
void b2w_guts_met(Obj *o)
{
    uint8_t dmg = o->cls & 0x0F;
    o->cls = (uint8_t)(0x10 | dmg);
    o->right = 0;
    if (en_take_hits(o) == 2) return;
    if (o->phase == 0 && px(o->y) >= 0x80 && o->vy > 0) {
        int v = -o->vy;                                       /* MM2's y speed (+ = up) */
        o->vy = -(0x300 | (v & 0xFF));
        o->phase = 1;
    }
    if (o->phase == 1 && o->vy > 0 && en_solid(en_tile(o->stage, px(o->x), px(o->y) + 16))) {
        o->y = (int32_t)(((px(o->y) + 16) & ~15) - 15) << 8;   /* landed (MM2 rests 1 px low: $B1) */
        o->phase = 2;
    }
    if (o->phase == 2) {                                      /* walking: 1 px/f left, y speed FF.00 */
        o->vx = -0x100; o->vy = 0x100;
        o->x += o->vx;
        if (!en_solid(en_tile(o->stage, px(o->x), px(o->y) + 16))) { o->y += o->vy; o->phase = 1; }
    } else { en_move_free(o); en_gravity(o); }
    unsigned def = (unsigned)b2w_rd(15, 0xFA80u + MET) << 8 | b2w_rd(15, 0xF980u + MET);   /* its sprite def */
    int d = b2w_rd(15, def + 1) + 1, t = o->aux < 255 ? ++o->aux : (o->aux = (uint8_t)(3 * d));   /* (frames per id) */
    en_hold(o, t / d < 3 ? t / d : 3 + (t / d - 3) % 2);
    static int tr = -1;
    if (tr < 0) { const char *e = getenv("MM6_B2W_TRACE"); tr = e && *e == '1'; }
    if (tr) fprintf(stderr, "[met] s%X x %02X.%02X y %02X.%02X v %d,%d ph %d id %d\n", o->slot, (px(o->x) - b2w_cam_x()) & 0xFF,
                    o->x & 0xFF, px(o->y) & 0xFF, o->y & 0xFF, o->vx, o->vy, o->phase, t / d < 3 ? t / d : 3 + (t / d - 3) % 2);
}

AiFn b2w_guts_ai(uint8_t type)
{
    switch (type) {
    case B2W_GUTS: return ai_guts;
    case TURRET: return ai_turret;
    default: return NULL;
    }
}
