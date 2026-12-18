/* [W5b] Mega Man 5's Wily Machine 5 and the Wily Capsule (Wily 4 = crossover 75, MM5 stage $0F, the machine room =
 * MM5 screen 7: the list's $A5 at (152, 135), code $5F). Research: tools/crossover/mm5/MM5_ENDGAME_BOSSES.md 3.6 /
 * 3.7. MM5 code: bank 04 $A000 ($A5: intro, idle $A076, lunge $A08F, attacks $A0D1, the core test $A14B), $A16A ($A6
 * suction), $A1AA ($A7 ball), $A1D9 ($A8 drone), $A23A ($A9 death), $A325 ($AA capsule: intro, $A3A5 visible, $A413
 * hide, $A43B orb wait, $A485 relocate / fade in), $A4FA ($AB orbs), $A538 ($47 ground shots), $A584 ($B2 front);
 * 0A:$A1F8 ($C0: the capsule's death, Wily $BA jumps out), 0A:$A056 (its blackout tail); fixed $ECC4 / $ED5B (16-way
 * aim), $F470 (16-way speed set), $E968 (gravity), $EAF5 (spawn offsets). Every table (attack tables 04:$A5A2-$A5DD,
 * explosion offsets $A5EC, palettes $A58E / $A5FE / $A60A, capsule spots $A612 / $A61A / $A61F, orb offsets and
 * headings $A629-$A631, legs $A639, Wily's flight times 0A:$A3ED, sprite palettes 0A:$A3F8) is read from the
 * player's MM5 ROM.
 *
 * Both bodies are BACKGROUND in the layer (mm6_layer4.h): the machine = screen $0C (BG CHR R0/R1 $EC/$EE, CHR-anim
 * program $86) with `$78 = $98 - x`; the capsule = screen $0D (R0/R1 $BC/$BE: a 64x48 picture) with `$FA = $A8 - y`,
 * `$78 = $80 - x`. Mode 5: the top part shows the layer, a split at line 192 shows the room's floor rows.
 *
 * Objects: the list's $A5 is the controller in slot 8 (MM6's bar), first Wily Machine 5 (class $D: its contact box
 * $2B hurts, shots pass), then the capsule (the same object: MM5 turns the slot into $AA; class 1, box $2D, hidden
 * = no contact / hits). Children are $A5-kind objects with a role in O_PHASE (high nibble; the low nibble is the
 * child's own): the core (box 0: MM5's own hit test $EFF8 + 1C:$809D, the only shootable part of the machine; a
 * touch also starts the lunge), the front $B2 (box $2C, every shot bounces), the attacks $A6 / $A7 / $A8, the
 * explosions $2F, the orbs $AB and the ground shots $47. Wily ($BA) is his own kind (mm6_boss5w_scene.c).
 *
 * State: Obj fields, and en_stage_ram() bytes 0-14 on Wily 4 while the machine room's objects live (SR_*; the
 * controller sets them on its first frame; the scene reuses them after the capsule; nothing else on Wily 4 uses
 * the stage RAM). QA: MM6_B5W_TRACE=1; MM6_WM5_HP=n / MM6_CAPSULE_HP=n (the bar set to n when it is full). */
#include "mm6_boss5w_w5b.h"
#include "mm6_crossover5.h"
#include "mm6_layer4.h"
#include "mm6_music.h"
#include "mm6_wily5.h"
#include "mm6_enemies5_shots.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>

#define TRACE(...) do { if (w5b_tracing()) fprintf(stderr, __VA_ARGS__); } while (0)

enum { T_A5 = 0xA5, T_B2 = 0xB2, T_A6 = 0xA6, T_A7 = 0xA7, T_A8 = 0xA8, T_AA = 0xAA, T_AB = 0xAB, T_47 = 0x47,
       T_2F = 0x2F, T_C0 = 0xC0, T_BA = 0xBA };
/* controller states (o->phase, slot 8) */
enum { C_INIT, C_WAIT, C_REDRAW, C_FADE, C_FILL, C_IDLE, C_LUNGE, C_KILLED, C_DEATH, C_DEATH2,
       K_WAIT, K_REDRAW, K_FADE, K_FILL, K_VISIBLE, K_HIDE, K_ORBS, K_RELOC, K_KILLED, K_TAIL, K_TAIL2, K_END };
/* child roles (O_PHASE high nibble) */
enum { R_CORE = 0x20, R_FRONT = 0x30, R_SUCK = 0x40, R_BALL = 0x50, R_DRONE = 0x60, R_BOOM = 0x70, R_ORB = 0x80,
       R_GSHOT = 0x90 };
/* stage RAM (Wily 4) */
enum { SR_FL, SR_PAGE, SR_CLK, SR_LVL, SR_T80, SR_T98, SR_TB0, SR_TC8, SR_FA, SR_78, SR_SAVX, SR_SAVY, SR_BOOMS,
       SR_TAIL, SR_SCENE };
enum { FL_INIT = 0x80, FL_LAYER = 1, FL_WHITE = 2, FL_CORE = 4, FL_KILL = 8, FL_CAPS = 0x10, FL_HIDE = 0x20,
       FL_TAIL2 = 0x40 };

static uint8_t *sr(void) { return en_stage_ram(); }
static uint8_t r04(unsigned a) { return b5w_rd(0x04, a); }
static uint8_t r0a(unsigned a) { return b5w_rd(0x0A, a); }
static uint8_t fx(unsigned a) { return b5w_rd(0x1F, a); }
static int page_x(void) { return sr()[SR_PAGE] * 256; }
static int xs(const Obj *o) { return px(o->x) - page_x(); }      /* MM5 screen x */
int b5w_player_free(void);       /* mm6_boss5w.c (D5a): MM5 player state 0, not READY / beaming in */

/* ---- shared W5b helpers ------------------------------------------------------------------------- */
int w5b_tracing(void) { return b5w_tracing() || en_trace(); }
int w5b_put_anims(const uint8_t (*a)[3], int n, En5xAnim *extra, int cap)
{
    int c = 0;
    for (int i = 0; i < n && c < cap; ++i) {
        int dup = 0;
        for (int j = 0; j < c; ++j) if (extra[j].id == a[i][2]) dup = 1;
        if (dup) continue;
        extra[c].type = a[i][0]; extra[c].sub = a[i][1]; extra[c].id = a[i][2]; ++c;
    }
    return c;
}
void w5b_beam_out(void)
{
    int air = R(0x05C8) != 0 || R(0x05B1) != 0 || R(0x94) > 2;
    W(0x060D, 0); W(0x0624, 0);
    W(0x05DF, 0); W(0x05F6, 0); W(0x05B1, 0); W(0x05C8, 0);
    W(O_CONT_HI, 0x92); W(O_CONT_LO, air ? 0x08 : 0x3A);
}

/* ---- MM5 helpers -------------------------------------------------------------------------------- */
/* F:$ECC4: the 16-way index from (ex, ey) toward (tx, ty) (screen px) */
static int aim16(int ex, int ey, int tx, int ty)
{
    int y = 0, dy = ty - ey, dx;
    if (dy < 0) { dy = -dy; y = 4; }
    dy &= 0xFF;
    dx = tx - ex;
    if (dx < 0) { dx = -dx; y += 2; }
    dx &= 0xFF;
    int big = dx, small = dy;
    if (big < small) { big = dy; small = dx; ++y; }
    int q = 0, a = big >> 2;
    if (a < small) { ++q; a <<= 1; if ((a & 0xFF) < small) ++q; }
    return fx(0xED2Bu + (unsigned)(y * 4 + q));
}
/* F:$F470: heading h (0-15) at speed set `set`: the dir bits ($ED4B) and the speeds (lo $F49E / hi $F4EE) */
static void speed16(int h, int set, int *dir, int *vx, int *vy)
{
    unsigned i = (unsigned)((h & 7) | set), j = i ^ 4;
    int d = fx(0xED4Bu + (unsigned)(h & 0x0F));
    int sx = fx(0xF4EEu + i) << 8 | fx(0xF49Eu + i), sy = fx(0xF4EEu + j) << 8 | fx(0xF49Eu + j);
    *dir = d;
    *vx = (d & 1) ? sx : (d & 2) ? -sx : 0;
    *vy = (d & 4) ? sy : (d & 8) ? -sy : 0;
}
/* palette targets: 20 bytes [BG1 BG2 BG3 SP2 SP3] */
static void pal_rows(unsigned at, int level, uint8_t c9[9], uint8_t c6[6])
{
    for (int r = 0; r < 3; ++r) for (int i = 0; i < 3; ++i) {
        int v = (r04(at + 4u * (unsigned)r + 1u + (unsigned)i) & 0x3F) - level;
        c9[3 * r + i] = v < 0 ? 0x0F : (uint8_t)v;
    }
    for (int r = 0; r < 2; ++r) for (int i = 0; i < 3; ++i) {
        int v = (r04(at + 12u + 4u * (unsigned)r + 1u + (unsigned)i) & 0x3F) - level;
        c6[3 * r + i] = v < 0 ? 0x0F : (uint8_t)v;
    }
}
static unsigned pal_at(void) { return (sr()[SR_FL] & FL_CAPS) ? 0xA5FEu : 0xA58Eu; }
static void fade_step(int k, int level, int sprites)             /* 1C:$8420 / 04:$A55C: target - level */
{
    uint8_t c9[9], c6[6];
    pal_rows(pal_at(), level, c9, c6);
    b5w_bg_rows(k, c9);
    if (sprites) b5w_spr_rows(c6, 0);
}
static void whiteout(int k)                                       /* F:$E208 on the window's flash frames */
{
    uint8_t *m = sr();
    int white = b5w_flash_white(), was = (m[SR_FL] & FL_WHITE) != 0;
    if (!white && !was) return;
    uint8_t c9[9], c6[6];
    pal_rows(pal_at(), 0, c9, c6);
    if (white) for (int i = 0; i < 9; ++i) c9[i] = 0x30;
    b5w_bg_rows(k, c9);
    m[SR_FL] = (uint8_t)(white ? m[SR_FL] | FL_WHITE : m[SR_FL] & ~FL_WHITE);
}
static void ask_layer(int k)
{
    uint8_t *m = sr();
    Mm6x4Layer l = {0};
    l.top = 1; l.y = m[SR_FA]; l.topx = 1; l.top_x = m[SR_78];
    l.screen = (m[SR_FL] & FL_CAPS) ? 0x0D : 0x0C;
    Mm6x4Split s = {192, 0, 192, 1, 0};                            /* $9B = $BF: the floor rows */
    l.split[0] = s; l.nsplit = 1;
    mm6x4_layer(k, &l);
}
static void clear_field(const Obj *o)                             /* 1C:$84BF: music $F0, the other slots */
{
    SOUND(0xF2);
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s)) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); }
}
static int child(const Obj *o, int role, int x, int y)           /* x, y MM5 screen px */
{
    int s = en_spawn(o->stage, T_A5, page_x() + (x & 0xFF), y & 0xFF, 0);
    if (s < 0) return -1;
    W(O_PHASE + s, role); W(O_TIMER + s, 0); W(O_AUX + s, 0);
    W(O_VXSUB + s, 0); W(O_VX + s, 0); W(O_VYSUB + s, 0); W(O_VY + s, 0);
    return s;
}
static int count_role(int role)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != 8 && R(O_TYPE + s) && en_slot_kind(s) == T_A5 && (R(O_PHASE + s) & 0xF0) == role) ++n;
    return n;
}
/* MM6's off-screen rule comes after the AI (en_offscreen: x < 4 or > 255, y < 0 or >= $F8): a child that MM5
 * deletes when it leaves the camera's screen does its own exit first */
static int gone(const Obj *o) { int sx = px(o->x) - CAM_X, y = px(o->y); return sx < 4 || sx > 255 || y < 0 || y >= 0xF8; }

/* ---- the children -------------------------------------------------------------------------------- */
static void ai_core(Obj *o)                                       /* box 0 at the machine's origin */
{
    uint8_t *m = sr();
    if (R(O_TYPE + 8) == 0 || R(O_PHASE + 8) < C_IDLE || R(O_PHASE + 8) > C_LUNGE) {
        W(O_INBOX + o->slot, 0);
        if (R(O_TYPE + 8) == 0 || R(O_PHASE + 8) > C_LUNGE) o->fate = 2;
        o->cls = 0; o->hidden = 1;
        return;
    }
    o->x = en_get_x(8); o->y = en_get_y(8);
    o->hidden = 1;
    int w, h; b5w_shape_box(0x00, &w, &h);
    o->hitbox = (uint8_t)en_hitbox(w, h);
    o->cls = (uint8_t)(0x10 | (b5w_contact(T_A5) & 0x0F));
    if (R(O_INBOX + o->slot)) m[SR_FL] |= FL_CORE;               /* $EFF8: a shot overlaps box 0 (the lunge) */
    o->hp = (int8_t)R(O_HP + 8);
    int r = b5w_hits(o, T_A5, B5W_WM5, 1);                        /* $809D with $00 = $40: shootable */
    W(O_HP + 8, (uint8_t)o->hp);
    if (r == B5W_KILLED) m[SR_FL] |= FL_KILL;
    o->flash = 0;
}
static void ai_front(Obj *o)                                      /* $B2 (04:$A584): x = $C0 - $78 */
{
    W(O_INBOX + o->slot, 0);
    if (R(O_TYPE + 8) == 0 || R(O_PHASE + 8) > C_LUNGE) { o->fate = 2; return; }
    o->x = (int32_t)(page_x() + ((0xC0 - sr()[SR_78]) & 0xFF)) << 8;
    int w, h; b5w_shape_box(0xEC, &w, &h);
    o->hitbox = (uint8_t)en_hitbox(w, h);
    o->cls = (uint8_t)(0x60 | (b5w_contact(T_B2) & 0x0F));
    en_anim(o, 0x62, o->timer, 1);
}
static void ai_suck(Obj *o)                                       /* $A6 (04:$A16A) */
{
    W(O_INBOX + o->slot, 0);
    o->cls = 0;
    if (R(O_TYPE + 8) == 0) { o->fate = 2; return; }
    int ppx, ppy; en_player_pos(&ppx, &ppy);
    if (ppx < px(o->x) && R(0x95) == 0) {                         /* MM5 player state < 6 (not hurt / frozen) */
        int v = R(0x94) == 7 ? 0x24C : 0x0CC;                     /* $02.4C in the air (state 1), else $00.CC */
        en_push_player(o->stage, v);                              /* $39 = 1: toward the machine */
    }
    o->x = en_get_x(8) - (12 << 8);
    en_anim(o, 0x86, o->timer, 1);
    if (++o->timer >= 0xB4) { o->fate = 2; return; }              /* 180 f */
}
static void parent_timer(int v) { if (R(O_TYPE + 8) && R(O_PHASE + 8) >= C_IDLE && R(O_PHASE + 8) <= C_LUNGE) sr()[SR_T98] = (uint8_t)v; }
static void ai_ball(Obj *o)                                       /* $A7 (04:$A1AA): gravity, bounce at y $B8 */
{
    if (wiped5(o, T_A7)) { o->fate = 2; return; }                 /* Water Wave / Star Crash (1C:$80BF) */
    int r = o->phase & 0x0F;
    class5(o, T_A7, b5w_contact(T_A7) & 0x0F);                    /* shape $80: other shots pass */
    int w, h; b5w_shape_box(r04(0xA5B6u + (unsigned)r), &w, &h);
    o->hitbox = (uint8_t)en_hitbox(w, h);
    o->y += o->vy;                                                /* F:$E968: move, then gravity (MM5's $A1 $40) */
    o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
    if (px(o->y) > 0xB8) { o->y = 0xB8 << 8; o->vy = -(r04(0xA5C6u + (unsigned)r) << 8 | r04(0xA5C2u + (unsigned)r)); }
    o->x -= r04(0xA5BEu + (unsigned)r) << 8 | r04(0xA5BAu + (unsigned)r);   /* F:$E90C: always left */
    if (gone(o)) { parent_timer(0x28); o->fate = 2; return; }
    en_anim(o, r04(0xA5AEu + (unsigned)r), o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
}
static void ai_drone(Obj *o)                                      /* $A8 (04:$A1D9): 3 passes, re-aims every 20 f */
{
    if (wiped5(o, T_A8)) { o->fate = 2; return; }
    int passes = o->phase & 0x0F;
    if (gone(o)) {
        if (--passes <= 0) { parent_timer(0x28); o->fate = 2; return; }
        o->phase = R_DRONE | passes;
        o->y = 0xA8 << 8;
        o->x = en_get_x(8) + (8 << 8);
        o->timer = 0; o->aux = 0x0C;
    }
    if (o->timer == 0) {                                          /* $ED5B: one notch toward the player */
        o->timer = 20;
        int ppx, ppy; en_player_pos(&ppx, &ppy);
        int want = aim16(xs(o), px(o->y), ppx - page_x(), ppy), cur = o->aux & 0x0F;
        int d = ((cur + 8) & 0x0F) - want;
        d = ((d & 0x0F) - 8);
        if (d < 0) cur = (cur + 1) & 0x0F; else if (d > 0) cur = (cur - 1) & 0x0F;
        int h = r04(0xA5D2u + (unsigned)cur);
        o->aux = (uint8_t)h;
        int dir; speed16(h, 0x10, &dir, &o->vx, &o->vy);
        o->right = (r04(0xA5DDu + (unsigned)h) & 0x20) != 0;
    }
    o->x += o->vx; o->y += o->vy;
    --o->timer;
    parent_timer(0xFF);
    class5(o, T_A8, b5w_contact(T_A8) & 0x0F);
    int w, h; b5w_shape_box(0x87, &w, &h);
    o->hitbox = (uint8_t)en_hitbox(w, h);
    en_anim(o, r04(0xA5D8u + (unsigned)(o->aux & 0x0F)), cyc_ring_frame & 0xFF, 1);
}
/* The explosion $2F (1C:$9066): sound $2B, its own sub $42 once, and 9 type-$01 pieces (sub $42, F:$EAF5 offsets
 * $10-$18): 1 on its first frame, then 2 every other frame. Phase low nibble 0 = the $2F, 1 = a piece. */
void w5b_boom(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    o->cls = 0; o->right = 0;
    if (!(o->phase & 1)) {
        if (o->timer == 0) mm6_music_mm5_sfx(0x2B);
        int n = o->aux;
        if (n < 9 && !(o->timer & 1)) {
            for (int c = o->timer ? 2 : 1; c > 0 && n < 9; --c, ++n) {
                int dx = (int8_t)fx(0xEB62u + 0x10u + (unsigned)n), dy = (int8_t)fx(0xEBBCu + 0x10u + (unsigned)n);
                int s = en_spawn(o->stage, o->kd->type, px(o->x) + dx, px(o->y) + dy, 0);
                if (s < 0) continue;
                W(O_PHASE + s, (o->phase & 0xF0) | 1); W(O_TIMER + s, 0); W(O_AUX + s, 0);
                en_run_now(s);
            }
            o->aux = n;
        }
    }
    if (o->timer + 1 >= en_anim_len(o, 0x42)) { if ((o->phase & 1) || o->aux >= 9) { o->fate = 2; return; } o->hidden = 1; }
    else en_anim(o, 0x42, o->timer + 1, 0);
    o->timer = (o->timer + 1) & 0xFF;
}
static void ai_boom(Obj *o) { w5b_boom(o); }
static void ai_orb(Obj *o)                                        /* $AB (04:$A4FA): 44 legs of a 16-way spiral */
{
    if (wiped5(o, T_AB)) { o->fate = 2; return; }
    int legs = (int8_t)o->hp;                                     /* $04B0: legs left (kept in the hp byte) */
    if (o->timer == 0) {
        int dir; speed16(o->aux & 0x0F, 0x10, &dir, &o->vx, &o->vy);
        if (--legs < 0) { o->fate = 2; return; }
        o->timer = r04(0xA639u + (unsigned)(legs + 1));
        o->aux = (uint8_t)(((o->aux & 0x0F) + ((o->phase & 1) ? 1 : -1)) & 0x0F) | (o->aux & 0xF0);
    }
    o->x += o->vx; o->y += o->vy;
    --o->timer;
    class5(o, T_AB, b5w_contact(T_AB) & 0x0F);
    if (!wash5(T_AB)) o->hp = legs;                                /* (class5 zeroes hp for a wash: the orb goes) */
    int w, h; b5w_shape_box(0x80, &w, &h);
    o->hitbox = (uint8_t)en_hitbox(w, h);
    if (gone(o)) { o->fate = 2; return; }
    en_anim(o, 0x9D, cyc_ring_frame & 0xFF, 1);
}
static void ai_gshot(Obj *o)                                      /* $47 (04:$A538): fall to y $B8, then slide */
{
    if (wiped5(o, T_47)) { o->fate = 2; return; }
    if (!(o->phase & 8)) {
        o->y += o->vy; o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        if (px(o->y) > 0xB8) { o->y = 0xB8 << 8; o->phase |= 8; o->x += (o->phase & 1) ? 0x300 : -0x300; }
    } else o->x += (o->phase & 1) ? 0x300 : -0x300;
    class5(o, T_47, b5w_contact(T_47) & 0x0F);
    int w, h; b5w_shape_box(0x80, &w, &h);
    o->hitbox = (uint8_t)en_hitbox(w, h);
    if (gone(o)) { o->fate = 2; return; }
    o->right = (o->phase & 1) != 0;
    en_anim(o, 0x9D, cyc_ring_frame & 0xFF, 1);
}

/* ---- the controller: Wily Machine 5 ------------------------------------------------------------- */
static void spawn_attack(Obj *o)                                  /* $A0D1 */
{
    uint8_t *m = sr();
    int r = en_rng4_mix(0, 1, 1) & 3;                             /* $E5 = $E4 + $E5 (CLC) */
    int sub = r04(0xA5AEu + (unsigned)r);
    int s = child(o, 0, xs(o) + (int8_t)r04(0xA5CEu + (unsigned)r), r04(0xA5CAu + (unsigned)r));
    if (s < 0) return;                                            /* (F16F found no slot: no reload, no dec) */
    int t = r04(0xA5B2u + (unsigned)r);
    if (t == T_A6) W(O_PHASE + s, R_SUCK);
    else if (t == T_A7) { W(O_PHASE + s, R_BALL | r); W(O_VYSUB + s, 0x40); W(O_VY + s, 0); }   /* yvel $FF.C0 (0.25 down) */
    else { W(O_PHASE + s, R_DRONE | 3); W(O_TIMER + s, r04(0xA5C2u + (unsigned)r)); W(O_AUX + s, 0x0C); }
    en_run_now(s);
    m[SR_T98] = r04(0xA5AAu + (unsigned)r);
    TRACE("[wm5] frame %u attack %d ($%02X sub $%02X) slot %d\n", (unsigned)cyc_ring_frame, r, t, sub, s);
}
static void machine(Obj *o)                                       /* idle / lunge, then the attacks, then $A14B */
{
    uint8_t *m = sr();
    if (o->phase == C_IDLE && (m[SR_FL] & FL_CORE)) {             /* $A076: a shot on the core -> the lunge */
        o->phase = C_LUNGE; o->timer = 78; m[SR_T80] = 0;
        TRACE("[wm5] frame %u lunge\n", (unsigned)cyc_ring_frame);
    }
    if (o->phase == C_LUNGE && o->timer) {                        /* $A08F */
        int i = (o->timer & 1) | m[SR_T80];
        int v = r04(0xA5A2u + (unsigned)i) << 8 | (b5w_code_xvel(0x5F) & 0xFF), d = r04(0xA5A4u + (unsigned)i);
        if (d & 1) o->x += v; else if (d & 2) o->x -= v;
        if (--o->timer == 0) {
            m[SR_T80] ^= 4;
            if (m[SR_T80]) o->timer = 78; else o->phase = C_IDLE;
        }
    }
    m[SR_FL] &= (uint8_t)~FL_CORE;
    if (m[SR_T98] == 0) spawn_attack(o);
    if (m[SR_T98]) --m[SR_T98];
    m[SR_78] = (uint8_t)(0x98 - xs(o));
}
static void machine_death(Obj *o)                                 /* $A9 (04:$A23A) */
{
    int k = o->stage;
    uint8_t *m = sr();
    if (o->phase == C_KILLED) {
        clear_field(o);
        m[SR_SAVX] = (uint8_t)xs(o); m[SR_SAVY] = (uint8_t)px(o->y);
        o->vy = 0x400; m[SR_TB0] = 0; m[SR_T98] = 0; m[SR_TC8] = 4;
        o->aux = 0;                                               /* dir 0: not moving yet */
        mm6x5_bg_chr(k, -1, -1, 0);                               /* $05D0 = 0 */
        o->phase = C_DEATH;
        TRACE("[wm5] frame %u death ($A9)\n", (unsigned)cyc_ring_frame);
    }
    if (o->phase == C_DEATH) {                                    /* $A26B */
        if (m[SR_T98] == 0) {
            int i = m[SR_TB0];
            int s = child(o, R_BOOM, m[SR_SAVX] + r04(0xA5ECu + (unsigned)i), m[SR_SAVY] + r04(0xA5EDu + (unsigned)i));
            if (s < 0) return;
            en_run_now(s);
            m[SR_T98] = 8;
            m[SR_TB0] = (uint8_t)(i + 2);
            if (m[SR_TB0] == 0x12) { o->phase = C_DEATH2; o->timer = 119; return; }
            if (m[SR_TB0] == 2) o->aux = 8;                       /* dir 8: up at 4.00 */
        }
        --m[SR_T98];
        if (o->aux & 8) o->y -= o->vy;
        if (px(o->y) <= 0x10) {
            o->y = 0x10 << 8;
            if (!(m[SR_CLK] & 7) && m[SR_TC8]) {                  /* BG rows 1-3 - $10 */
                uint8_t c9[9];
                for (int r = 0; r < 3; ++r) for (int i = 0; i < 3; ++i) {
                    int v = (R(0x0360 + 4 * (r + 1) + 1 + i) & 0x3F) - 0x10;
                    c9[3 * r + i] = v < 0 ? 0x0F : (uint8_t)v;
                }
                b5w_bg_rows(k, c9);
                --m[SR_TC8];
            }
        }
        return;
    }
    if (o->phase == C_DEATH2) {                                   /* $A305: 120 f, then the slot becomes $AA */
        if (o->timer) { --o->timer; return; }
        m[SR_FA] = 0; m[SR_78] = 0;                               /* $FD / $FA / $78 = 0, $2F = 0 (bar off) */
        m[SR_FL] |= FL_CAPS;
        o->phase = K_WAIT; o->timer = 0;
        W(0x0642, 0);
        TRACE("[wm5] frame %u -> the capsule ($AA)\n", (unsigned)cyc_ring_frame);
    }
}

/* ---- the controller: the capsule ------------------------------------------------------------------ */
static void capsule_fade(int k, int step)                         /* 04:$A55C: on ($9D & 3) == 0 */
{
    uint8_t *m = sr();
    if (m[SR_CLK] & 3) return;
    fade_step(k, (int8_t)m[SR_LVL] < 0 ? 0 : m[SR_LVL], 0);
    m[SR_LVL] = (uint8_t)(m[SR_LVL] + step);
}
static void relocate(Obj *o)                                      /* $A43B -> $A485 */
{
    uint8_t *m = sr();
    int e4 = en_rng4(0), e5 = en_rng4(1);
    int a = e4 + e5 + 1;                                          /* (carry set by the orb loop's CPY) */
    int e6 = a & 0xFF, c = a > 0xFF;
    (void)c;
    int y = r04(0xA612u + (unsigned)(e6 & 7));
    int mask = r04(0xA61Fu + (unsigned)(y >> 4));
    int b = e4 + e6 + ((y >> 3) & 1);                             /* (carry = bit 3 of y after the 4 LSRs) */
    int e5n = b & 0xFF;
    W(EN_RNG4_E6, e6); W(EN_RNG4_E5, e5n);
    int x = r04(0xA61Au + (unsigned)(e5n & mask));
    o->x = (int32_t)(page_x() + x) << 8; o->y = (int32_t)y << 8;
    o->timer = 120; m[SR_LVL] = 0x30;
    o->phase = K_RELOC;
    TRACE("[capsule] frame %u relocate to (%d, %d)\n", (unsigned)cyc_ring_frame, x, y);
}
static void capsule(Obj *o)
{
    int k = o->stage;
    uint8_t *m = sr();
    switch (o->phase) {
    case K_VISIBLE:                                               /* $A3A5: 60 f, then 4 orbs */
        if (o->timer && --o->timer) break;
        {
            int ppx, ppy; en_player_pos(&ppx, &ppy);
            int right = xs(o) < ppx - page_x();
            for (int i = 3; i >= 0; --i) {
                int s = child(o, R_ORB | (right ? 1 : 0), xs(o) + (int8_t)r04(0xA629u + (unsigned)i), px(o->y) + (int8_t)r04(0xA62Du + (unsigned)i));
                if (s < 0) continue;
                W(O_AUX + s, r04(0xA631u + (unsigned)((right ? 4 : 0) | i)));
                W(O_HP + s, 0x2B);
                W(O_TIMER + s, 0);
                en_run_now(s);
            }
            o->phase = K_HIDE; o->timer = 30; m[SR_LVL] = 0;
            --o->timer;
        }
        break;
    case K_HIDE:                                                  /* $A413: 30 f, then hidden + fade out */
        if (o->timer && --o->timer) break;
        m[SR_FL] |= FL_HIDE;
        capsule_fade(k, 0x10);
        if (m[SR_LVL] != 0x50) break;
        o->phase = K_ORBS;
        /* fall through */
    case K_ORBS:                                                  /* $A43B: no $AB left */
        if (count_role(R_ORB)) break;
        relocate(o);
        --o->timer;
        break;
    case K_RELOC:                                                 /* $A485: 120 f hidden, then the fade in */
        if (o->timer && --o->timer) break;
        if (m[SR_LVL] == 0x30) W(0x0640, 0);                      /* stun 0 */
        capsule_fade(k, -0x10);
        if (!(m[SR_LVL] & 0x80)) break;
        o->timer = 60; o->phase = K_VISIBLE;
        m[SR_FL] &= (uint8_t)~FL_HIDE;
        for (int d = 2; d >= 1; --d) {                            /* two $47: y + $18, 3.00 px/f, left then right */
            int s = child(o, R_GSHOT | (d == 1 ? 1 : 0), xs(o), px(o->y) + 0x18);
            if (s < 0) break;
            W(O_VYSUB + s, 0x40); W(O_VY + s, 0);                  /* yvel $FF.C0 */
            en_run_now(s);
        }
        TRACE("[capsule] frame %u visible\n", (unsigned)cyc_ring_frame);
        break;
    default: break;
    }
    m[SR_FA] = (uint8_t)(0xA8 - px(o->y));
    m[SR_78] = (uint8_t)(0x80 - xs(o));
}
/* the capsule's death $C0 (0A:$A1F8), then the $AD tail (0A:$A056) in this object */
static void capsule_death(Obj *o)
{
    int k = o->stage;
    uint8_t *m = sr();
    if (o->phase == K_KILLED) {
        clear_field(o);
        int s = en_spawn(k, T_BA, px(o->x), px(o->y), 0);         /* Wily (sub $6C), yvel $05.A9 up */
        int T = r0a(0xA3EDu + (unsigned)(px(o->y) >> 4)), xv = T ? ((0xD4 - xs(o)) << 8) / T : 0;
        if (s >= 0) {
            W(O_PHASE + s, 0); W(O_TIMER + s, 0); W(O_AUX + s, 0);
            en_set_speed(s, xv, -0x5A9);
        }
        uint8_t c6[6];                                            /* sprite palettes 0A:$A3F8 (rows 2-3 here) */
        for (int r = 0; r < 2; ++r) for (int i = 0; i < 3; ++i) c6[3 * r + i] = r0a(0xA3F8u + 8u + 4u * (unsigned)r + 1u + (unsigned)i) & 0x3F;
        b5w_spr_rows(c6, 0);
        w5b_scene_begin(k, s);                                    /* player state $1C */
        /* $A056: CHR anim off, BG rows 1-3 black, the spawner */
        mm6x5_bg_chr(k, -1, -1, 0);
        static const uint8_t k_black[9] = {0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F};
        b5w_bg_rows(k, k_black);
        m[SR_SAVX] = (uint8_t)xs(o); m[SR_SAVY] = (uint8_t)px(o->y);
        m[SR_BOOMS] = 0; m[SR_TAIL] = 0x80; m[SR_FL] &= (uint8_t)~FL_TAIL2;
        o->phase = K_TAIL; o->timer = 0;
        TRACE("[capsule] frame %u death ($C0): Wily slot %d xvel $%03X\n", (unsigned)cyc_ring_frame, s, xv);
        return;
    }
    if (m[SR_BOOMS] < 5 && (o->timer & 15) == 0) {                /* the $30 spawner (1C:$90BA) */
        int i = 0x19 + m[SR_BOOMS];
        mm6_music_mm5_sfx(0x2C);
        int s = child(o, R_BOOM, m[SR_SAVX] + (int8_t)fx(0xEB62u + (unsigned)i), m[SR_SAVY] + (int8_t)fx(0xEBBCu + (unsigned)i));
        if (s >= 0) en_run_now(s);
        ++m[SR_BOOMS];
    }
    if (!(m[SR_FL] & FL_TAIL2)) {                                 /* the strobe, 128 f */
        if (!(m[SR_TAIL] & 7)) {
            uint8_t c16[16];
            for (int i = 0; i < 16; ++i) c16[i] = R(0x0360 + i) & 0x3F;
            c16[0] = r0a(0xA2B1u + ((m[SR_TAIL] >> 3) & 1u)) & 0x3F;
            mm6x5_bg_set(k, c16, -1);
        }
        if (--m[SR_TAIL] == 0) { m[SR_FL] |= FL_TAIL2; m[SR_TAIL] = 0x80; }
    } else if (m[SR_TAIL] && --m[SR_TAIL]) {
    } else {                                                      /* type $C0: the scene's 120 f, split off */
        m[SR_FL] &= (uint8_t)~FL_LAYER;
        m[SR_SCENE] = 120;
        o->phase = K_END; o->hidden = 1; o->cls = 0;
        TRACE("[capsule] frame %u tail done: split off\n", (unsigned)cyc_ring_frame);
    }
    if (o->timer < 255) ++o->timer;
}

/* ---- the intro (both bodies): freeze, redraw, split_on, fade_and_fill ------------------------------ */
static void intro(Obj *o)
{
    int k = o->stage;
    uint8_t *m = sr();
    int caps = (m[SR_FL] & FL_CAPS) != 0;
    switch (o->phase) {
    case C_WAIT: case K_WAIT:                                     /* boss_freeze: player state 0 */
        if (!b5w_player_free() || !b5w_player_standing()) return;
        b5w_lock_input(1);
        if (caps) { mm6_music_mm5_scene(0x16); mm6x5_bg_chr(k, 0xBC, 0xBE, -1); }
        else b5w_boss_music(k);
        o->phase = caps ? K_REDRAW : C_REDRAW; o->timer = 0;
        TRACE("[%s] frame %u freeze, redraw screen $%02X\n", caps ? "capsule" : "wm5", (unsigned)cyc_ring_frame, caps ? 0x0D : 0x0C);
        return;
    case C_REDRAW: case K_REDRAW:                                 /* 16 frames */
        b5w_lock_input(1);
        if (++o->timer < 17) return;
        if (!caps) {                                              /* split_on, R0/R1, CHR anim $86, the front */
            m[SR_CLK] = 0; m[SR_FA] = 0; m[SR_78] = 0;
            mm6x5_bg_chr(k, 0xEC, 0xEE, 0x86);
            int s = child(o, R_FRONT, 0xC0, px(o->y));
            if (s >= 0) en_run_now(s);
        } else {                                                  /* $FA = $40, the core at (128, 104) */
            o->x = (int32_t)(page_x() + 0x80) << 8; o->y = 0x68 << 8;
            m[SR_FA] = 0x40; m[SR_78] = 0;
        }
        m[SR_FL] |= FL_LAYER;
        m[SR_LVL] = 0x30;
        o->phase = caps ? K_FADE : C_FADE;
        /* fall through: the first fade step this frame */
    case C_FADE: case K_FADE:
        b5w_lock_input(1);
        if (o->phase == C_FADE || o->phase == K_FADE) {
            if (m[SR_CLK] & 3) return;
            fade_step(k, m[SR_LVL], 1);
            if (m[SR_LVL] >= 0x10) { m[SR_LVL] -= 0x10; return; }
            o->phase = caps ? K_FILL : C_FILL;
            b5w_start_bar(o);
        }
        /* fall through */
    case C_FILL: case K_FILL: {
        b5w_lock_input(1);
        if (!b5w_fill_bar(o, m[SR_CLK])) return;
        const char *e = getenv(caps ? "MM6_CAPSULE_HP" : "MM6_WM5_HP");
        if (e && *e) { int v = atoi(e); if (v >= 1 && v <= 28) { o->hp = v - 1; W(O_HP + o->slot, (uint8_t)o->hp); } }
        b5w_lock_input(0);
        if (!caps) {
            int s = child(o, R_CORE, xs(o), px(o->y));
            if (s >= 0) en_run_now(s);
            o->phase = C_IDLE; o->timer = 0; m[SR_T98] = 0;
            TRACE("[wm5] frame %u bar full: idle\n", (unsigned)cyc_ring_frame);
        } else {
            uint8_t c9[9], c6[6];                                 /* SP2 / SP3 = 04:$A60A */
            pal_rows(0xA5FE, 0, c9, c6);
            b5w_spr_rows(c6, 0);
            o->phase = K_HIDE; o->timer = 30; m[SR_LVL] = 0;
            --o->timer;
            TRACE("[capsule] frame %u bar full\n", (unsigned)cyc_ring_frame);
        }
        return;
    }
    default: return;
    }
}

static void controller(Obj *o)
{
    int k = o->stage;
    uint8_t *m = sr();
    if (b5w_moved_now(o)) return;
    o->right = 0;
    if (o->phase == C_INIT) {
        for (int i = 0; i < 15; ++i) m[i] = 0;
        m[SR_FL] = FL_INIT;
        m[SR_PAGE] = (uint8_t)(px(o->x) >> 8);
        o->phase = C_WAIT; o->timer = 0; o->aux = 0; o->vx = o->vy = 0;
        if (o->slot != 8) { o->slot = b5w_to_slot8(o->slot); return; }
    }
    int st = o->phase;
    if (st <= C_FILL || (st >= K_WAIT && st <= K_FILL)) intro(o);
    else if (st == C_IDLE || st == C_LUNGE) machine(o);
    else if (st >= C_KILLED && st <= C_DEATH2) machine_death(o);
    else if (st >= K_VISIBLE && st <= K_RELOC) capsule(o);
    else if (st >= K_KILLED && st < K_END) capsule_death(o);
    else if (st == K_END) { o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0); return; }
    if (o->fate) return;
    st = o->phase;
    if (m[SR_FL] & FL_LAYER) {
        ask_layer(k); m[SR_CLK]++;
        /* R0 (and the capsule's R1, CHR anim off) again each frame: a palette-record restart puts the room's back */
        if (m[SR_FL] & FL_CAPS) mm6x5_bg_chr(k, 0xBC, 0xBE, 0);
        else mm6x5_bg_chr(k, 0xEC, -1, o->phase < C_KILLED ? -1 : 0);   /* (the death: $05D0 = 0) */
    }
    /* contact / hits */
    int w, h;
    if (st == C_IDLE || st == C_LUNGE || (st >= C_WAIT && st <= C_FILL)) {   /* the machine: contact box $2B, shots pass */
        b5w_shape_box(0xAB, &w, &h);
        o->hitbox = (uint8_t)en_hitbox(w, h);
        o->cls = (uint8_t)(0xD0 | (b5w_contact(T_A5) & 0x0F));
        W(O_INBOX + o->slot, 0);
        if (st >= C_IDLE) {
            o->hp = (int8_t)R(O_HP + 8);
            whiteout(k);
            if (m[SR_FL] & FL_KILL) {
                m[SR_FL] &= (uint8_t)~(FL_KILL | FL_WHITE);
                o->phase = C_KILLED; o->cls = 0; W(0x0640, 0);
                TRACE("[wm5] frame %u killed\n", (unsigned)cyc_ring_frame);
            }
        }
    } else if (st >= K_VISIBLE && st <= K_RELOC && !(m[SR_FL] & FL_HIDE)) {   /* the capsule: box $2D, shootable */
        b5w_shape_box(0xED, &w, &h);
        o->hitbox = (uint8_t)en_hitbox(w, h);
        o->cls = (uint8_t)(0x10 | (b5w_contact(T_AA) & 0x0F));
        int r = b5w_hits(o, T_AA, B5W_CAPSULE, 1);
        whiteout(k);
        if (r == B5W_KILLED) {
            o->phase = K_KILLED; o->cls = 0; W(0x0640, 0);
            m[SR_FL] &= (uint8_t)~FL_WHITE;
            TRACE("[capsule] frame %u killed\n", (unsigned)cyc_ring_frame);
        }
    } else {
        o->cls = 0;
        W(O_INBOX + o->slot, 0);
    }
    if (o->hp > 0x7F) o->hp -= 0x100;
    o->flash = 0;
    /* the sprites: the machine's own sub; the capsule shows none (sub $62) */
    o->hidden = st >= K_WAIT;
    if (!o->hidden) en_anim(o, b5w_code_sub(0x5F), o->timer, 1);
}

static void ai(Obj *o)
{
    if (o->stage != W5B_W4) { o->fate = 2; return; }
    if (w5b_scene_role(o)) return;                                /* the final scene's director / debris / explosions */
    if (o->slot != 8 && o->phase >= R_CORE && o->phase < 0xD0) {
        switch (o->phase & 0xF0) {
        case R_CORE: ai_core(o); return;
        case R_FRONT: ai_front(o); return;
        case R_SUCK: ai_suck(o); return;
        case R_BALL: ai_ball(o); return;
        case R_DRONE: ai_drone(o); return;
        case R_BOOM: ai_boom(o); return;
        case R_ORB: ai_orb(o); return;
        case R_GSHOT: ai_gshot(o); return;
        default: o->fate = 2; return;
        }
    }
    if (o->slot != 8 && o->phase != C_INIT) { o->fate = 2; return; }
    if (o->phase == C_INIT && w5b_scene_running()) { o->fate = 2; return; }   /* (a list respawn after the capsule) */
    controller(o);
}

/* ---- registration and dispatch (D5a's hooks: mm6_enemies5x.h, mm6_boss5w.h) ------------------------- */
int en5x_w5b_kind(int k, int type, En5xAnim *extra, int cap)
{
    int n = w5b_press_kind(k, type, extra, cap);
    if (n >= 0) return n;
    n = w5b_scene_kind(k, type, extra, cap);
    if (n >= 0) return n;
    if (k != W5B_W4 || type != T_A5) return -1;
    uint8_t a[24][3];
    int c = 0;
    a[c][0] = T_B2; a[c][1] = 0x62; a[c][2] = 0x62; ++c;          /* the front; the capsule's sub $62 is the same */
    for (int r = 0; r < 4; ++r) { a[c][0] = r04(0xA5B2u + (unsigned)r); a[c][1] = a[c][2] = r04(0xA5AEu + (unsigned)r); ++c; }
    for (int i = 0x0A; i <= 0x0E; ++i) { a[c][0] = T_A8; a[c][1] = a[c][2] = r04(0xA5D8u + (unsigned)i); ++c; }   /* the drone's headings */
    a[c][0] = T_2F; a[c][1] = 0x42; a[c][2] = 0x42; ++c;          /* explosions */
    a[c][0] = T_AB; a[c][1] = 0x9D; a[c][2] = 0x9D; ++c;          /* the orbs and the ground shots ($47: the same sub) */
    return w5b_put_anims((const uint8_t (*)[3])a, c, extra, cap);
}
int en5x_w5b_types(int k, En5xType *out, int cap) { return w5b_scene_types(k, out, cap); }
AiFn b5w_w5b_ai(uint8_t type)
{
    AiFn f = w5b_press_ai(type);
    if (f) return f;
    f = w5b_scene_ai(type);
    if (f) return f;
    return type == T_A5 ? ai : NULL;
}
void b5w_w5b_frame(int k)
{
    w5b_press_frame(k);
    w5b_scene_frame(k);
}
