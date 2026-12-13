/* [H3] Set pieces of Mega Man 3's endgame stages that are not bosses (MM3_ENDGAME_STAGES.md 0 / 2.5).
 *
 * Wily 3's conveyor rows (crossover stage MM6X_WILY3_FIRST + 2, MM3 stage $0E screens 9-10):
 *   - the pushers $8B / $8C / $8D (routine $EC, bank $12 $B210 "teleporter_pos_check_y"): invisible
 *     solid platforms (flags $92) on rows y $38 / $68 / $98; every frame x + 1 (x - 1 on the row at
 *     y $68), x wrapping inside its screen (only ent_x_px changes); a player standing on one (MM3's
 *     check_player_collision at y - 1, shapes $1A / $0F / $17: |dx| < 40 / 24 / 16, |dy| < 20) is
 *     pushed 1 px/f its way ($36-$38). Here: MM6 class 5 (solid) boxes 64 / 32 / 16 x 16 px (MM3's
 *     ranges less the player's 8 / 12 px half sizes; $8B as two 32-px halves, MM6 having no
 *     64 x 16 hitbox) centred on the pusher, the rider carried 1 px/f with MM6's wall check (en_carry);
 *   - the rows' picture (bank $09 wily_camera_y_check: game mode $09, IRQ irq_wave_set_strip /
 *     irq_wave_advance, fixed bank): three 14-line strips at lines $30 / $60 / $90 scrolled by
 *     -$69 + 1 / $69 / -$69 + 1 ($69 + 1 a frame), so the drawn platforms move with the pushers.
 *     Here the same three strips as mm6_layer4.c outside-owner splits (six: each strip and the line
 *     after it), scrolled by the row's own pushers' travel (en_stage_ram bytes SR_ROW..+2, written by
 *     the pushers on the camera's page; SR_SEEN = the frame they last ran), so picture and
 *     collision cannot drift apart; only while the camera stands still on such a page.
 * State: the pushers' own object RAM and en_stage_ram bytes 9-14; no C statics. */
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mm6_layer4.h"
#include "mm6_set3.h"
#include "mm6_boss3w.h"
#include "mm6_boss2w.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WILY3 (MM6X_WILY3_FIRST + 2)
enum { SR_ARMED = 9, SR_ROW = 10, SR_PAGE = 13, SR_SEEN = 14 };
enum { SR_GMON = 10, SR_GMPAGE = 11, SR_GMY = 12 };   /* Doc Needle (its own stage RAM) */   /* en_stage_ram bytes (Wily 3; 0-7 are W3a's on Wily 2) */
static const uint8_t k_row_y[3] = {0x38, 0x68, 0x98};

static int row_of(int y) { for (int r = 0; r < 3; ++r) if (y == k_row_y[r]) return r; return -1; }

/* ---- $8B-$8D: the pushers ------------------------------------------------------------------- */
static void pusher(Obj *o)
{
    uint8_t *ram = en_stage_ram();
    int type = o->kd->type, page = px(o->x) >> 8;
    if (o->phase == 0) {
        o->phase = 1;
        o->timer = px(o->y);                              /* its row's y */
        if (type == 0x8B) {                               /* 64 px: two 32-px boxes, this one the left half */
            int sx = (px(o->x) & 0xFF) + 16;
            int c = en_spawn(o->stage, (uint8_t)type, page * 256 + (sx & 0xFF), o->timer, 0);
            if (c >= 0) { W(O_PHASE + c, 2); W(O_TIMER + c, o->timer); W(O_AUX + c, sx & 0xFF); }
            o->x = ((int32_t)(page * 256 + ((px(o->x) - 16) & 0xFF)) << 8);
        }
        o->aux = px(o->x) & 0xFF;                         /* its spawn x: the row's travel is x - aux */
    }
    int w = type == 0x8D ? 16 : 32;
    o->y = (int32_t)(o->timer - 1) << 8;                  /* 1 px up: he stands 2 px above the strip's top as in MM3 */
    o->cls = 0x50; o->hitbox = (uint8_t)en_hitbox(w, 16); o->hidden = 1;
    int on = en_rider(o), qx, qy;
    en_player_pos(&qx, &qy);
    int rel = qx - px(o->x);
    if (rel < -w / 2 || rel >= w / 2) on = 0;
    W(O_INBOX + o->slot, 0);
    int dx = o->timer == 0x68 ? -1 : 1;                   /* teleporter_pos_check_y */
    int nx = ((px(o->x) & 0xFF) + dx) & 0xFF;             /* inc / dec ent_x_px: wraps in its screen */
    o->x = ((int32_t)(page * 256 + nx) << 8) | (o->x & 0xFF);
    en_carry(o, on, o->x - (dx << 8), o->y);              /* 1 px his way, also across the wrap */
    int r = row_of(o->timer);
    if (r >= 0 && page == R(0x57)) {
        ram[SR_ROW + r] = (uint8_t)(nx - o->aux);
        ram[SR_PAGE] = (uint8_t)(page + 1);
        ram[SR_SEEN] = R(0xF3);
    }
}


/* ---- $57: Doc Needle's Giant Met (routine $FC, bank $12 giant_met_init $B474) ---------------------
 * MM3: screens $15 / $1A of Doc Needle (stage $08) place it at (x $BC, y $D0). The art is BG: bank $09
 * docrobot_gemini_prep fills nametable 2 with layout $1F of bank $08 (fill_nametable_progressive, one
 * 32x32 cell a frame: 64 frames, then the attributes) and sets game mode 3 (IRQ irq_gameplay_ntswap at
 * line $5E = y - $21: nametable 2 from its row 0; at line $B0 irq_gameplay_vscroll: the stage's row $B0).
 * The AI waits for mode 3; it calls the weapon check with hitbox 0 (shape 0 at its x / y: the only
 * place shots hit it, routine $FC's damage row, hp 10) while its own hitbox $98 (contact 8, shape $18,
 * not shootable) touches the player. Then: 0.5 px/f up / down between y $48 and $80, turning at the
 * ends and when its timer (first 240, then [$1E,$3C,$3C,$5A][rng]) runs out, which also re-picks the
 * timer and sets the 30-frame spawn delay: rng bit 0 = 1 three pellets ($6F, routine $0F, contact 2,
 * left at y + $30 with [0.71,1,0.71] x / [-0.71,0,+0.71] y), else three Mets ($1D, routine $6D,
 * hp 1, contact 4, 30 frames apart: fall, bounce 3.27 px/f up facing the player on the first landing,
 * then walk 2 px/f on the ground). While the delay runs it stands. hp 0: mode 0 (the art goes), three
 * explosions $71 at (0,0) (-16,+16) (+16,+16), the 16 BG colours of giant_met_pal_table.
 * Here: the body is the contact box (class $D: hurts, shots pass), a child at its place the shot box
 * (class 1); the art is the layer (mm6_layer4.c, CIRAM $400 canvas, three bands as W3b's machine).
 * State: body phase = role | P_*, timer = ent_timer, aux = var1, vx = var2, vy = fill count | down << 8. */
#define DOC_NEEDLE MM6X_DOC3_FIRST
enum { R_BODY = 0x00, R_WEAK = 0x10, R_MET = 0x20, R_PELLET = 0x30, R_EXPL = 0x40, R_ROLE = 0x70 };
enum { P_FILL = 1, P_INIT = 2, P_RUN = 3, P_DEAD = 4 };
enum { GM_FILL = 65 };
static uint8_t rd12(unsigned a) { return b3w_rd(0x12, a); }
enum { A_TIMER = 0xB63E, A_PA = 0xB642, A_PB = 0xB645, A_PC = 0xB648, A_PD = 0xB64B, A_PAL = 0xB654 };   /* bank $12 */
static int gm_spawn(Obj *o, int role, int x, int y)
{
    int c = en_spawn(o->stage, 0x57, x, y, 0);
    if (c >= 0) W(O_PHASE + c, role);
    return c;
}
static void gm_pellets(Obj *o)
{
    for (int i = 2; i >= 0; --i) {
        int c = gm_spawn(o, R_PELLET, px(o->x), px(o->y) + 0x30);
        if (c < 0) return;
        int vx = rd12(A_PB + i) << 8 | rd12(A_PA + i), vy = (int16_t)(rd12(A_PD + i) << 8 | rd12(A_PC + i));
        W(O_VX + c, (uint8_t)((-vx) >> 8)); W(O_VXSUB + c, (uint8_t)(-vx));      /* facing left */
        W(O_VY + c, (uint8_t)((-vy) >> 8)); W(O_VYSUB + c, (uint8_t)(-vy));      /* MM3 + = up */
    }
}
static void gm_met(Obj *o)
{
    int c = gm_spawn(o, R_MET, px(o->x), px(o->y) + 0x30);
    if (c < 0) return;
    W(O_VY + c, 0x00); W(O_VYSUB + c, 0x55);          /* MM3 yvel $FF.AB: 0.33 down */
}
static void gm_body(Obj *o)
{
    uint8_t *ram = en_stage_ram();
    int ph = o->phase & 0x0F;
    o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    if (ph == 0) {                                    /* placed: its shot box, the fill */
        int c = gm_spawn(o, R_WEAK, px(o->x), px(o->y));
        if (c >= 0) W(O_AUX + c, o->slot);
        ph = P_FILL; o->vy = 0; o->vx = 0; o->aux = 0; o->timer = 0;
        ram[SR_GMPAGE] = (uint8_t)(px(o->x) >> 8);
    }
    if (ph == P_DEAD) {                               /* giant_met_init's death */
        ram[SR_GMON] = 0;
        static const int8_t ex[3] = {0, -16, 16}, ey[3] = {0, 16, 16};
        for (int i = 2; i >= 0; --i) gm_spawn(o, R_EXPL, px(o->x) + ex[i], px(o->y) + ey[i]);
        for (int i = 0; i < 16; ++i) W(0x0360 + i, rd12(A_PAL + i));
        W(0x46, 1);
        o->fate = 2;
        return;
    }
    o->cls = 0xD0 | 8; o->hitbox = (uint8_t)b3w_hitbox(0x18);
    if (ph == P_FILL) {
        int n = o->vy & 0xFF;
        if (R(0x57) == ram[SR_GMPAGE] && ++n >= GM_FILL) { ph = P_INIT; ram[SR_GMON] = 1; }
        o->vy = (o->vy & 0x100) | n;
        o->phase = (o->phase & 0xF0) | ph;
        return;
    }
    int down = (o->vy >> 8) & 1, carry = 1;
    if (o->aux) {                                     /* the spawn delay */
        if (!--o->aux && o->vx && --o->vx) { o->aux = 0x1E; gm_met(o); }
        goto line;
    }
    if (ph == P_INIT) { ph = P_RUN; down = 0; o->timer = 0xF0; }
    else if (!o->timer) {
        down ^= 1;
        o->timer = rd12(A_TIMER + (b3w_rng_adc(0, 1, 1, 1) & 3));
        /* (camera_x_lo = 0: MM3 snaps its camera to the screen here; MM6's camera follows him) */
    }
    if (!down) {
        o->y -= 0x80;
        if (px(o->y) <= 0x48) { o->y = 0x48 << 8; down = 1; carry = 1; } else carry = 0;
    } else {
        o->y += 0x80;
        if (px(o->y) > 0x80) { o->y = 0x80 << 8; down = 0; carry = 0; } else carry = 1;
    }
    if (!--o->timer) {
        o->aux = 0x1E;
        if (b3w_rng_adc(0, 2, 0, carry) & 1) gm_pellets(o);
        else { o->vx = 3; gm_met(o); }
    }
line:
    o->vy = (o->vy & 0xFF) | down << 8;
    o->phase = (o->phase & 0xF0) | ph;
    ram[SR_GMY] = (uint8_t)px(o->y);
}
static void gm_weak(Obj *o)
{
    int p = o->aux;
    o->hidden = 1;
    if (p < FIRST_SLOT || p > LAST_SLOT || R(O_TYPE + p) != R(O_TYPE + o->slot) || (R(O_PHASE + p) & R_ROLE) != R_BODY) { o->fate = 2; return; }
    if (!o->timer) {                                  /* QA: MM6_GMET_HP=n */
        const char *e = getenv("MM6_GMET_HP");
        o->timer = 1; o->hp = e ? atoi(e) : o->kd->hp;
    }
    o->x = en_get_x(p); o->y = en_get_y(p);
    o->cls = 0x10; o->hitbox = (uint8_t)b3w_hitbox(0);
    if (b3w_part_hits(o, 0xFC, -1) == B3W_KILLED) {
        W(O_PHASE + p, (R(O_PHASE + p) & 0xF0) | P_DEAD);
        o->fate = 2;
    }
}
static void gm_child_met(Obj *o)                      /* routine $6D */
{
    o->cls = 0x10 | b3w_row(B3W_T_CONTACT, 0x6D); o->hitbox = (uint8_t)b3w_hitbox(0);
    if (!o->timer) { o->timer = 1; o->hp = 1; }
    en_anim(o, 0x1D, o->aux++ & 0xFF, 1);
    if (b3w_part_hits(o, 0x6D, -1) == B3W_KILLED) { o->fate = 1; return; }
    int landed = b3w_gravity_move(o, 0) == 1;
    if (!landed) return;
    if (!(o->phase & 0x0F)) {
        o->phase = (o->phase & 0xF0) | 1;
        o->vy = -0x344;
        en_face_player(o);
        return;
    }
    o->x += o->right ? 0x200 : -0x200;
}
static void gm_pellet(Obj *o)                         /* routine $0F */
{
    o->cls = 0xD0 | b3w_row(B3W_T_CONTACT, 0x0F); o->hitbox = (uint8_t)b3w_hitbox(0);
    W(O_INBOX + o->slot, 0);
    en_anim(o, 0x6F, o->aux++ & 0xFF, 1);
    en_move_free(o);
}
static void giant_met(Obj *o)
{
    if (o->stage != DOC_NEEDLE) { o->fate = 2; return; }
    switch (o->phase & R_ROLE) {
    case R_BODY: gm_body(o); break;
    case R_WEAK: gm_weak(o); break;
    case R_MET: gm_child_met(o); break;
    case R_PELLET: gm_pellet(o); break;
    default:                                          /* $71 (routine $19): its anim once, then gone */
        o->cls = 0; W(O_INBOX + o->slot, 0);
        if (o->aux >= en_anim_len(o, 0x71)) { o->hidden = 1; o->fate = 2; break; }
        en_anim(o, 0x71, o->aux++, 0);
        break;
    }
}
/* the art: layout $1F of bank $08 in the CIRAM $400 canvas; bands as MM3's mode 3 */
static void gm_frame(void)
{
    uint8_t *ram = en_stage_ram();
    int k = DOC_NEEDLE;
    if (!ram[SR_GMON] || R(0x57) != ram[SR_GMPAGE]) { mm6x4_layer_frame(k); return; }
    int line = (ram[SR_GMY] - 0x21) & 0xFF;
    if (line + 2 <= 0xB0 && line >= 3) {
        b2w_canvas_clear(0);
        for (int r = 0; r < 30; ++r)
            for (int c = 0; c < 32; ++c) {
                unsigned mt = b3w_rd(0x08, 0xAF00u + 0x1Fu * 64u + (unsigned)((r >> 2) * 8 + (c >> 2)));
                unsigned sub = b3w_rd(0x08, 0xB700u + mt * 4u + (unsigned)(((r >> 1) & 1) * 2 + ((c >> 1) & 1)));
                b2w_canvas_put(c, r, b3w_rd(0x08, 0xBB00u + 0x100u * (unsigned)((r & 1) * 2 + (c & 1)) + sub));
                if (!(r & 1) && !(c & 1)) b2w_canvas_pal(c >> 1, r >> 1, b3w_rd(0x08, 0xBF00u + sub) & 3);
            }
        b2w_canvas_upload(0);
        Mm6x4Layer l;
        memset(&l, 0, sizeof l);
        l.screen = -1; l.nsplit = 2;
        l.split[0].line = (uint8_t)line; l.split[0].layer = 1; l.split[0].y = 0; l.split[0].cam = 1;
        l.split[1].line = 0xB0; l.split[1].layer = 0; l.split[1].y = 0xB0; l.split[1].cam = 1;
        mm6x4_layer(k, &l);
    }
    mm6x4_layer_frame(k);
}

AiFn mm6_set3_ai(uint8_t t)
{
    return t >= 0x8B && t <= 0x8D ? pusher : t == 0x57 ? giant_met : NULL;
}

/* ---- the strips (frame_end, from mm6_set3_frame; splits read in mm6_layer4.c's callback) ------ */
static int strips_live(void)
{
    if (mm6_crossover_current() != WILY3 || R(0x51) != 0 || cyc_mod_isolated()) return 0;
    const uint8_t *ram = en_stage_ram();
    int seen = (uint8_t)(R(0xF3) - ram[SR_SEEN]);
    return ram[SR_PAGE] == R(0x57) + 1 && seen <= 2 && R(0xF9) == 0 && R(0x56) == 0 && R(0x069C) == 0;
}
static const Mm6x4ExtSplit *strips(int *n)
{
    static Mm6x4ExtSplit sp[6];                           /* rebuilt from RAM on each call (no state) */
    *n = 0;
    if (!strips_live()) return NULL;
    const uint8_t *ram = en_stage_ram();
    uint8_t nt = (uint8_t)((R(0xFA) & 1) << 1);
    for (int r = 0; r < 3; ++r) {
        int top = k_row_y[r] - 8;
        sp[2 * r] = (Mm6x4ExtSplit){(uint8_t)top, nt, (uint8_t)top, (uint8_t)-ram[SR_ROW + r]};
        sp[2 * r + 1] = (Mm6x4ExtSplit){(uint8_t)(top + 14), nt, (uint8_t)(top + 14), 0};
    }
    *n = 6;
    return sp;
}
/* frame_end: MM6's split bytes for the coming NMI; SR_ARMED (en_stage_ram, saved with the stage RAM)
 * remembers that this module wrote them, so it alone takes them back */
void mm6_set3_frame(void)
{
    if (cyc_mod_isolated()) return;
    if (mm6_crossover_current() == DOC_NEEDLE && R(0x51) == 0) { gm_frame(); return; }
    if (mm6_crossover_current() != WILY3) return;
    uint8_t *ram = en_stage_ram();
    if (strips_live() && !(getenv("MM6_SET3_OFF") && *getenv("MM6_SET3_OFF"))) {
        W(0xF4, 1); W(0x0677, MM6_IRQ_A_ROW24); W(0x0672, k_row_y[0] - 8 - 1);
        ram[SR_ARMED] = 1;
    } else if (ram[SR_ARMED]) {
        if (R(0x0677) == MM6_IRQ_A_ROW24) { W(0xF4, 0); W(0x0677, 0); W(0x0672, 0); }
        ram[SR_ARMED] = 0;
    }
}
void mm6_set3_enable(int on)
{
    mm6x4_layer_ext2(on ? strips : NULL);
}
