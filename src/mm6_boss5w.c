/* [D5a] Mega Man 5's castle bosses: the shared base (see mm6_boss5w.h).
 *
 * MM5 references (bank numbers of the 8 KB PRG banks; MM5_ENDGAME_BOSSES.md 1.2-1.6, 2.0):
 *   - damage rows: bank w $A800 + type (w 0-$C; Beat = bank $0C), contact 1C:$85C3 + type, spawn-code tables
 *     1B:$9A42 / $9AD2 / $9B62 / $9BF2 / $9C82 / $9D12 (xvel 1B:$9DA2 / $9DAA), shape boxes F:$F0F1 / $F0B1;
 *   - weapon hit 1C:$809D, boss window 1C:$818D (stun $30 = 48 frames), the meter fill 1C:$8477
 *     (every 4th frame, sound $26, 28 steps), boss freeze 1C:$84A6 (state $19, music $0A);
 *   - the intro shell, type $B3 (0A:$A2B3): the trigger (player state 0, player y < $40 or >= $A0), state $19,
 *     music $0A, E968 gravity fall to 0A:$A3B4[t], pose phase 0A:$A3C0[t] held, the fill, the morph
 *     (sub 0A:$A3CC[t], type $A3D8[t], shape $A3E4[t], hp 28, state 0);
 *   - the death $B4 (0A:$A129): $AF cleared, 1C:$84BF (music $F0, slots 8-$17 deleted), 16 pieces, sound $1D,
 *     $0468 = 255 counted down (0A:$A2A4), then once player state is 0: state $18 with $0468 = 255
 *     (1B:$8AE4: lands, music $11, counts it down), castle bit, state $10 (teleport out). */
#include "mm6_boss5w.h"
#include "mm6_boss4w.h"
#include "mm6_boss2w.h"
#include "mm6_weapons.h"
#include "mm6_weak.h"
#include "mm6_music.h"
#include "mm6_wily5.h"
#include "mm6_crossover5.h"
#include "mm6_enemies5x.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int b5w_tracing(void) { const char *e = getenv("MM6_B5W_TRACE"); return e && *e == '1'; }
#define TRACE(...) do { if (b5w_tracing() || en_trace()) fprintf(stderr, __VA_ARGS__); } while (0)

/* ---- per-worker hooks (weak: none) ---- */
#define WEAK_AI(w) __attribute__((weak)) AiFn b5w_##w##_ai(uint8_t t) { (void)t; return NULL; } \
                   __attribute__((weak)) void b5w_##w##_frame(int k) { (void)k; }
WEAK_AI(d5a) WEAK_AI(d5b) WEAK_AI(w5a) WEAK_AI(w5b) WEAK_AI(h5)
WEAK_AI(e5)   /* [E5] */

/* ---- MM5 data --------------------------------------------------------------- */
uint8_t b5w_rd(unsigned bank, unsigned addr)
{
    const uint8_t *m = en_mm5();
    if (!m) return 0;
    return addr >= 0xC000 ? m[0x3C000u + (addr - 0xC000u)] : m[(bank & 0x1Fu) * 0x2000u + (addr & 0x1FFFu)];
}
int b5w_row(int w, int type)
{
    if (w < 0 || w > 0xC) return 0;
    return b5w_rd((unsigned)w, 0xA800u + ((unsigned)type & 0xFFu));
}
int b5w_contact(int type) { return b5w_rd(0x1C, 0x85C3u + ((unsigned)type & 0xFFu)); }
static int code_ok(int c) { return c >= 0 && c < 0x90; }
int b5w_code_type(int c) { return code_ok(c) ? b5w_rd(0x1B, 0x9AD2u + (unsigned)c) : -1; }
int b5w_code_shape(int c) { return code_ok(c) ? b5w_rd(0x1B, 0x9B62u + (unsigned)c) : -1; }
int b5w_code_sub(int c) { return code_ok(c) ? b5w_rd(0x1B, 0x9BF2u + (unsigned)c) : -1; }
int b5w_code_hp(int c) { return code_ok(c) ? b5w_rd(0x1B, 0x9C82u + (unsigned)c) : -1; }
int b5w_code_xvel(int c)
{
    if (!code_ok(c)) return -1;
    unsigned v = b5w_rd(0x1B, 0x9D12u + (unsigned)c);
    return b5w_rd(0x1B, 0x9DAAu + v) << 8 | b5w_rd(0x1B, 0x9DA2u + v);
}
void b5w_shape_box(int shape, int *w, int *h)
{
    unsigned b = (unsigned)shape & 0x3F;
    int hw = 2 * (b5w_rd(0x1F, 0xF0F1u + b) - 8), hh = 2 * (b5w_rd(0x1F, 0xF0B1u + b) - 12);
    *w = hw < 8 ? 8 : hw; *h = hh < 8 ? 8 : hh;
}

/* ---- hits --------------------------------------------------------------------- */
int b5w_themed(int tb, uint8_t v)
{
    if (tb < 0 || !mm6_weak_mm5x_hit(tb, v)) return -1;
    return mm6_weak_mm5x_dmg(tb);
}
static int best_mm5(int type)                     /* the best MM5 weapon entry (Water..Star, Beat; not Rush) */
{
    int best = 0;
    for (int w = 1; w <= 0xC; ++w) {
        if (w == 0xA || w == 0xB) continue;
        int e = b5w_row(w, type);
        if (!(e & 0x80) && e > best) best = e;
    }
    return best;
}
int b5w_shot_dmg(int type, uint8_t v, int tb)
{
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return -1;
    int w = v >> 4, bb = (b5w_row(0, type) & 0x7F) ? 1 : 0, d;
    if (v == 0x14) return 2 * bb;                                 /* MM6's power punch */
    if (w == 1) return bb ? ((v & 0x0F) >= 3 ? 3 : 1) : 0;        /* buster 1, a full charge 3 (1C:$809D) */
    int td = b5w_themed(tb, v);
    if (td >= 0) {                                                /* the chart's pick */
        int best = best_mm5(type);
        if (best > bb + 1 && td >= best) td = best - 1;
        if (td <= bb) td = bb + 1;
        if (best <= bb + 1 && td > best) td = best > bb ? best : bb;   /* (no room: the best, the capsule's rule) */
        return td;
    }
    if (w == 0xE) {
        if ((d = mm6_weapons_mm5_damage(type, v)) >= 0) return (d & 0x80) ? 0 : d & 0x7F;   /* MM5's row ($80: nothing) */
        if (mm6_weapons_selected() == 6) return 0;                /* Time Stopper: no shot */
        return bb;                                                /* other games' weapons: the buster */
    }
    return (w == 0x9 || w == 0xC) ? 0 : bb;                       /* MM6: Plant Barrier / Centaur Flash 0 */
}
static int shielded(const Obj *o) { return (o->cls >> 4) == 6 || o->cls == CLS_DEFLECT; }
int b5w_window_left(void) { return R(0x0640); }
int b5w_flash_white(void) { uint8_t t = R(0x0640); return t && (t & 2); }
int b5w_hits(Obj *o, int type, int tb, int shootable)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    uint8_t t = R(0x0640);
    if (t) { W(0x0640, t - 1); o->flash = (t & 2) != 0; return B5W_NONE; }   /* 1C:$818D: the shot is used up */
    o->flash = 0;
    if (o->hp > 0x7F) o->hp -= 0x100;
    if (shielded(o)) return B5W_NONE;
    int d = b5w_shot_dmg(type, v, tb);
    if (d < 0) return B5W_NONE;
    TRACE("[b5w] frame %u type $%02X shot $%02X dmg %d hp %d%s\n", (unsigned)cyc_ring_frame, type, v, d, o->hp, shootable ? "" : " (not shootable)");
    if (!d || !shootable) { SOUND(0x27); return B5W_TINK; }
    SOUND(0x35);
    W(0x0640, 48); W(0x063F, 2); o->flash = 1;
    o->hp -= d;
    if (o->hp < 0) { o->hp = -1; return B5W_KILLED; }
    return B5W_HURT;
}
int b5w_part_hits(Obj *o, int type, int tb, int shootable)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (shielded(o)) return B5W_NONE;
    if (R(O_FLAGS + o->slot) & EN5_STUN) return B5W_NONE;         /* stun 8 (1C:$818D) */
    int d = b5w_shot_dmg(type, v, tb);
    if (d < 0) return B5W_NONE;
    if (!d || !shootable) { SOUND(0x27); return B5W_TINK; }
    SOUND(0x35); o->flash = 1;
    W(O_FLAGS + o->slot, R(O_FLAGS + o->slot) | EN5_STUN);
    o->hp -= d;
    if (o->hp <= 0) { o->hp = 0; return B5W_KILLED; }
    return B5W_HURT;
}

/* ---- barrier pieces ------------------------------------------------------------- */
int b5w_buster_selected(void)
{
    int k = mm6_weapons_selected();
    if (k == 17 || k == 18 || k == 19) return 1;                  /* MM3's Rush (Coil / Jet / Marine) fires the buster */
    return !k && R(0x0699) == 0;                                  /* MM6's buster */
}
void b5w_barrier_class(Obj *o, int contact)
{
    W(O_INBOX + o->slot, 0);
    o->cls = (uint8_t)((b5w_buster_selected() ? 0x60 : 0xD0) | (contact & 0x0F));   /* 6x: shots bounce; Dx: they pass */
}

/* ---- the fight ------------------------------------------------------------------ */
int b5w_to_slot8(int s) { return b4w_to_slot8(s); }
int b5w_moved_now(const Obj *o) { return b4w_moved_now(o); }
void b5w_start_bar(Obj *o) { W(0x0642, 1); W(0x0640, 0); o->hp = -1; }
int b5w_fill_bar(Obj *o, int t)
{
    if (o->hp > 0x7F) o->hp -= 0x100;                             /* (O_HP is a byte: $FF = -1, the empty bar) */
    if (o->hp >= 0x1B) return 1;
    if (!(t & 3)) { ++o->hp; SOUND(0x31); }                       /* MM5 $26 (MM6's own bar tick) */
    if (o->hp >= 0x1B) {
        TRACE("[b5w] frame %u bar full\n", (unsigned)cyc_ring_frame);
        const char *e = getenv("MM6_B5W_SEED");                   /* [G1] QA: MM5's $E4-$E7 at this frame's end (compare runs) */
        static const uint16_t k_rng[4] = {EN_RNG4_E4, EN_RNG4_E5, EN_RNG4_E6, EN_RNG4_E7};
        if (e && strlen(e) == 8)
            for (int i = 0; i < 4; ++i) { char h[3] = {e[2 * i], e[2 * i + 1], 0}; W(k_rng[i], (uint8_t)strtoul(h, NULL, 16)); }
        return 1;
    }
    return 0;
}
void b5w_lock_input(int on) { b2w_lock_input(on); }
void b5w_boss_music(int k) { (void)k; mm6_music_mm5_track(0x0A); }   /* [G3] MM5 $0A straight to MM5's driver: MM6's one-byte $DC request was lost when the player's landing sound wrote it the same frame (DM4) */
int b5w_player_standing(void) { return R(0x94) != 7; }
int b5w_player_free(void)                                         /* MM5 player state 0: not READY / beaming in */
{
    int cont = R(O_CONT_HI) << 8 | R(O_CONT_LO);                  /* (type 3 $8DE2-$8E0A, as mm6_boss4w_mothraya.c) */
    return en_player_placed() && !(R(O_TYPE) == 0x03 && cont >= 0x8DE2 && cont <= 0x8E0A);
}

/* ---- palettes ---------------------------------------------------------------------- */
void b5w_bg_rows(int k, const uint8_t c9[9])
{
    for (int r = 0; r < 3; ++r) {
        const uint8_t *c = c9 + 3 * r;
        uint16_t a = (uint16_t)(0x0360 + 4 * (r + 1) + 1);
        if ((R(a) & 0x3F) != c[0] || (R(a + 1) & 0x3F) != c[1] || (R(a + 2) & 0x3F) != c[2]) mm6x5_bg_row(k, r + 1, c);
    }
}
void b5w_bg_fade(const uint8_t target9[9], int level, uint8_t out9[9]) { b4w_bg_fade(target9, level, out9); }
void b5w_spr_rows(const uint8_t c6[6], int white) { b4w_spr_rows(c6, white); }
void b5w_aim(int ex, int ey, int speed, int *vx, int *vy) { b4w_aim(ex, ey, speed, vx, vy); }

/* ---- the intro shell $B3 ---------------------------------------------------------------
 * Phases: SH_WAIT hidden until the trigger; SH_FALL (in slot 8) the gravity fall; SH_FILL the bar.
 * Fields: vy the fall speed, timer the fill's frame count. */
enum { SH_WAIT = B5W_PH_SHELL, SH_FALL = B5W_PH_SHELL + 1, SH_FILL = B5W_PH_SHELL + 2 };
static int shell_t(int k) { int t = mm6x_mm5_stage(k); return t < 0 || t > 11 ? 8 : t; }
int b5w_shell_sub(int k) { return b5w_rd(0x0A, 0xA3CCu + (unsigned)shell_t(k)); }
int b5w_shell_type(int k) { return b5w_rd(0x0A, 0xA3D8u + (unsigned)shell_t(k)); }
int b5w_shell_shape(int k) { return b5w_rd(0x0A, 0xA3E4u + (unsigned)shell_t(k)); }
static int shell_sub0(const Obj *o)              /* the spawn code's sub-type (what the shell shows) */
{
    int c = mm6_en5x_code_of(o->stage, o->kd->type);
    int s = b5w_code_sub(c);
    return s > 0 ? s : b5w_shell_sub(o->stage);
}
int b5w_shell(Obj *o, AiFn body)
{
    if (o->phase == 0 && o->slot != 8) {                          /* fresh from the list: hidden, waiting */
        o->phase = SH_WAIT; o->vy = 0; o->timer = 0;
    }
    if (o->phase < SH_WAIT || o->phase > SH_FILL) { body(o); return 0; }
    if (b5w_moved_now(o)) return 1;
    W(O_INBOX + o->slot, 0);
    o->cls = 0;
    int k = o->stage, t = shell_t(k);
    int sub = shell_sub0(o);
    switch (o->phase) {
    case SH_WAIT: {                                               /* 0A:$A2CC */
        o->hidden = 1;
        int x, y; en_player_pos(&x, &y);
        y &= 0xFF;
        if (!b5w_player_free() || (y >= 0x40 && y < 0xA0)) return 1;
        o->hidden = 0; o->phase = SH_FALL; o->vx = 0;
        o->y += 0x100; o->vy = 0x140;                             /* [G1] $A317 falls into E968 this frame: the spawn's */
                                                                  /* yvel 1.00 down moves it, then gravity (MM5 port: y 1.00, 2.40, 3.C0 ..) */
        int c = mm6_en5x_code_of(k, o->kd->type), xv = b5w_code_xvel(c);
        o->aux = (uint8_t)(xv < 0 ? 0 : xv >> 4);                 /* the spawn xvel, kept for the morph (1/16 px) */
        b5w_lock_input(1);
        b5w_boss_music(k);
        en_anim_hold(o, sub, 0);
        TRACE("[b5w] frame %u shell t %d: appears (code $%02X, sub $%02X)\n", (unsigned)cyc_ring_frame, t, c, sub);
        int n = b5w_to_slot8(o->slot);
        if (n != o->slot) { o->slot = n; }
        return 1;
    }
    case SH_FALL: {                                               /* 0A:$A31D: E968 until y >= $A3B4[t] */
        b5w_lock_input(1);
        o->y += o->vy;                                            /* [G1] E968: move, then gravity ($A1 = $40, cap 7) */
        o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        int land = b5w_rd(0x0A, 0xA3B4u + (unsigned)t);
        en_anim_hold(o, sub, 0);
        if (px(o->y) < land) return 1;
        o->y = (int32_t)land << 8; o->vy = 0;
        o->phase = SH_FILL; o->timer = 0;
        b5w_start_bar(o);
        TRACE("[b5w] frame %u shell lands at y %d: bar fill\n", (unsigned)cyc_ring_frame, land);
        /* (the landing frame also runs the first fill step: 0A:$A33A falls into $A375) */
    }   /* fall through */
    case SH_FILL: {
        b5w_lock_input(1);
        en_anim_hold(o, sub, b5w_rd(0x0A, 0xA3C0u + (unsigned)t));
        int full = b5w_fill_bar(o, R(0xF3));
        o->timer = (o->timer + 1) & 0xFF;
        if (!full) return 1;
        /* the morph (0A:$A391) */
        b5w_lock_input(0);
        int xv = o->aux << 4;
        o->phase = 0; o->timer = 0; o->aux = 0; o->vy = 0;
        o->vx = xv;
        o->hp = 0x1B;
        en_anim(o, b5w_shell_sub(k), 0, 1);
        TRACE("[b5w] frame %u shell morph -> type $%02X sub $%02X shape $%02X xvel $%03X\n", (unsigned)cyc_ring_frame,
              b5w_shell_type(k), b5w_shell_sub(k), b5w_shell_shape(k), xv);
        return 1;
    }
    }
    return 1;
}

/* ---- the death $B4 (0A:$A129) ------------------------------------------------------------
 * The boss object stays as the controller: phase B5W_PH_DEATH + step, timer / aux counters. */
enum { PH_WAIT = B5W_PH_DEATH + 1, PH_POSE = B5W_PH_DEATH + 2, PH_OUT = B5W_PH_DEATH + 3, PH_PIECE = 0xFE };
/* MM5's 16 pieces (type $03 sub $19, velocities 1C:$83BC / $83CC x, $83DC / $83EC y, index 15..0): MM6 has 13
 * free slots besides the controller. [G1] All 16: pieces 13 / 11 / 15 share the slots of 12 / 10 / 14, shown
 * on alternate frames (MM5 itself flickers its 16 pieces past the 8-sprite line limit). A piece's position is
 * the controller's (slot 8: where they all start, never moved) + (t + 1) x its velocity, so no extra state:
 * aux = its index | (the sharer's index + 1) << 4. Never MM6's fate 4: 31:9A24 runs MM6's stage clear and
 * password screen. */
static const uint8_t k_piece_order[13] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14, 9};
static const int8_t k_piece_pair[13] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, 11, 13, 15, -1};   /* [G1] */
static void piece_v(unsigned e, int *vx, int *vy)
{
    *vx = (int16_t)(b5w_rd(0x1C, 0x83CCu + e) << 8 | b5w_rd(0x1C, 0x83BCu + e));
    *vy = -(int16_t)(b5w_rd(0x1C, 0x83ECu + e) << 8 | b5w_rd(0x1C, 0x83DCu + e));   /* (MM5 yvel + = up) */
}
static int piece_at(unsigned e, int t, int32_t *x, int32_t *y)    /* [G1] 1: on screen */
{
    int vx, vy; piece_v(e, &vx, &vy);
    *x = en_get_x(8) + (int32_t)(t + 1) * vx; *y = en_get_y(8) + (int32_t)(t + 1) * vy;
    int sx = px(*x) - (R(0x57) << 8 | R(0x56)), py = px(*y);
    return sx >= 0 && sx <= 255 && py >= 0 && py <= 0xEF;
}
static void beam_out(void)                                        /* MM6's teleport on slot 0 (as mm6_boss4w.c) */
{
    int air = R(0x05C8) != 0 || R(0x05B1) != 0 || R(0x94) > 2;
    W(0x060D, 0); W(0x0624, 0);
    W(0x05DF, 0); W(0x05F6, 0); W(0x05B1, 0); W(0x05C8, 0);
    W(O_CONT_HI, 0x92); W(O_CONT_LO, air ? 0x08 : 0x3A);
}
void b5w_boss_death(Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)                 /* 1C:$84BF: slots 8-$17 but itself */
        if (s != o->slot && R(O_TYPE + s)) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); }
    W(0x0640, 0);
    SOUND(0xF2);                                                  /* music stop ($F0) */
    mm6_music_mm5_sfx(0x1D);                                      /* 0A:$A196: sound $1D */
    int have = en_anim_len(o, B5W_PIECE_ANIM) > 0;
    for (int i = 0; i < 13; ++i) {
        unsigned e = k_piece_order[i];
        int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), 0);
        if (s < 0) break;
        if (!have) { W(O_PHASE + s, 0xFD); break; }               /* (no piece anim in the kind: MM6's explosion) */
        W(O_PHASE + s, PH_PIECE); W(O_TIMER + s, 0);
        W(O_AUX + s, (uint8_t)(e | (k_piece_pair[i] + 1) << 4));  /* [G1] */
        en_set_speed(s, 0, 0);
    }
    o->phase = PH_WAIT; o->timer = 0; o->aux = 0xFF;
    o->hp = -1; o->cls = 0; o->hidden = 1; o->flash = 0;
    W(O_INBOX + o->slot, 0);
    W(O_HP + 8, 0xFF);
    b5w_lock_input(1);
    TRACE("[b5w] frame %u boss death ($B4): 255-frame wait\n", (unsigned)cyc_ring_frame);
}
void b5w_victory(Obj *o)                                          /* [W5a] PH_WAIT with the 255-frame wait done */
{
    o->phase = PH_WAIT; o->timer = 0; o->aux = 0;
    o->hp = -1; o->cls = 0; o->hidden = 1; o->flash = 0;
    W(O_INBOX + o->slot, 0);
    b5w_lock_input(1);
}
int b5w_death_running(int k)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        uint8_t p = R(O_PHASE + s);
        if (R(O_TYPE + s) && p > B5W_PH_DEATH && p <= PH_OUT && en_slot_kind(s) >= 0) return mm6x_is_mm5x(k);
    }
    return 0;
}
int b5w_dying(Obj *o)
{
    if ((o->phase == PH_PIECE || o->phase == 0xFD) && o->slot != 8) {   /* a piece spawned at the kill (1D:$B833 mover) */
        o->cls = 0; W(O_INBOX + o->slot, 0);
        if (o->phase == 0xFD) { o->fate = 3; return 1; }          /* MM6's big explosion, no drop */
        /* [G1] (1D:$B833's move, from the start: see piece_at); a shared slot shows its two pieces in turn */
        int t = o->timer, e = o->aux & 0x0F, e2 = (o->aux >> 4) - 1;
        int32_t x1, y1, x2 = 0, y2 = 0;
        int on1 = piece_at((unsigned)e, t, &x1, &y1), on2 = e2 >= 0 && piece_at((unsigned)e2, t, &x2, &y2);
        if (!on1 && !on2) { o->fate = 2; return 1; }
        int second = on2 && (!on1 || (t & 1));
        o->x = second ? x2 : x1; o->y = second ? y2 : y1;
        en_anim(o, B5W_PIECE_ANIM, t, 1);
        o->timer = (o->timer + 1) & 0xFF;
        return 1;
    }
    if (o->phase <= B5W_PH_DEATH || o->phase > PH_OUT) return 0;
    o->cls = 0; o->hidden = 1; o->hp = -1;
    W(O_INBOX + o->slot, 0);
    switch (o->phase) {
    case PH_WAIT:                                                 /* 0A:$A1C5: $0468 = 255 counted down */
        b5w_lock_input(1);
        if (o->aux) { --o->aux; break; }
        if (!b5w_player_free() || !b5w_player_standing()) break;  /* (MM5: player state 0) */
        o->phase = PH_POSE; o->aux = 0xFF;
        SOUND(0x13);                                              /* victory ($11) */
        TRACE("[b5w] frame %u victory ($18): 255 frames\n", (unsigned)cyc_ring_frame);
        break;
    case PH_POSE:                                                 /* state $18: $0468 counted down */
        b5w_lock_input(1);
        if (o->aux) { --o->aux; break; }
        o->phase = PH_OUT;
        W(0x0642, 0);
        b5w_lock_input(0);
        beam_out();                                               /* state $10: teleport out; its rise ends the stage */
        mm6_wily5_boss_down(o->stage, 120);                       /* (the flow's clear, if the teleport has not ended it) */
        TRACE("[b5w] frame %u teleport out\n", (unsigned)cyc_ring_frame);
        break;
    default: break;
    }
    return 1;
}

/* ---- lookups, frame ----------------------------------------------------------------- */
AiFn mm6_boss5w(uint8_t type)
{
    AiFn f = b5w_d5a_ai(type);                                    /* [D5a] Dark Man 1 / 2, the shell */
    if (!f) f = b5w_d5b_ai(type);                                 /* [D5b] */
    if (!f) f = b5w_w5a_ai(type);                                 /* [W5a] */
    if (!f) f = b5w_w5b_ai(type);                                 /* [W5b] */
    if (!f) f = b5w_h5_ai(type);                                  /* [H5] */
    if (!f) f = b5w_e5_ai(type);                                  /* [E5] castle-only ordinary enemies */
    return f;
}
void mm6_boss5w_frame(int k)
{
    if (cyc_mod_isolated() || !mm6x_is_mm5x(k)) return;
    mm6_boss2w_frame(k);                                          /* the input lock's frame end */
    b5w_d5a_frame(k);                                             /* [D5a] */
    b5w_d5b_frame(k);                                             /* [D5b] */
    b5w_w5a_frame(k);                                             /* [W5a] */
    b5w_w5b_frame(k);                                             /* [W5b] */
    b5w_h5_frame(k);                                              /* [H5] */
}
