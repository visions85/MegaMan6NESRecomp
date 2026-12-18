/* [K4a] Mega Man 4's fortress bosses: the shared base (see mm6_boss4w.h).
 *
 * MM4 references (disassembly /home/david/code/mega-mega-man/mm4; MM4_ENDGAME_BOSSES.md 1.4-1.6):
 *   - damage rows: bank ($20|w) $B700 + type (read from the ROM), contact bank $3A $8413 + type,
 *     spawn hp bank $38 $83BF + type;
 *   - weapon hit (bank $3A L_8097 / L_830F): the boss slot ($0146 while $0132 bit 7) ignores hits while
 *     its stun is 1..$7F; a hit sets stun $30. The renderer (fixed $DCA5) decrements stun before it
 *     draws, and whitens BG palettes 1-3 + sprite palettes 2-3 (L_DE72) when bit 1 of the new value is
 *     set on stages $08 / $09 / $0E screen $0B. So: hit frame stun $2F after the draw, 47 frames of
 *     invulnerability after the hit frame. Here $0640 holds MM4's stun after the draw (47 on the hit
 *     frame), decremented by b4w_hits at the top of each later frame.
 *   - victory handler $29 (bank $35 $A8EE) and player state $0B (bank $3C $87A7: fortress stages
 *     teleport out once the $0148 = $FF wait ends and he stands). */
#include "mm6_boss4w.h"
#include "mm6_boss2w.h"
#include "mm6_weapons.h"
#include "mm6_weak.h"
#include "mm6_music.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int b4w_tracing(void) { const char *e = getenv("MM6_B4W_TRACE"); return e && *e == '1'; }
#define TRACE(...) do { if (b4w_tracing() || en_trace()) fprintf(stderr, __VA_ARGS__); } while (0)

/* ---- MM4 data --------------------------------------------------------------- */
uint8_t b4w_rd(unsigned bank, unsigned addr)
{
    const uint8_t *m = en_mm4();
    if (!m) return 0;
    return addr >= 0xC000 ? m[0x7C000u + (addr - 0xC000u)] : m[(bank & 0x3Fu) * 0x2000u + (addr & 0x1FFFu)];
}
int b4w_row(int w, int type)
{
    if (w < 0 || w > 0xD) return 0;
    return b4w_rd(0x20u | (unsigned)w, 0xB700u + ((unsigned)type & 0xFFu));
}
int b4w_contact(int type) { return b4w_rd(0x3A, 0x8413u + ((unsigned)type & 0xFFu)); }
int b4w_hp(int type) { return b4w_rd(0x38, 0x83BFu + ((unsigned)type & 0xFFu)); }

/* ---- hits --------------------------------------------------------------------- */
int b4w_themed(int tb, uint8_t v)
{
    if (tb < 0 || !mm6_weak_mm4x_hit(tb, v)) return -1;
    return mm6_weak_mm4x_dmg(tb);
}
static int best_mm4(int type)                     /* the best MM4 weapon entry (Rain..Skull, not Flash's freeze flag) */
{
    int best = 0;
    for (int w = 4; w <= 0xD; ++w) {
        if (w == 0xC) continue;
        int e = b4w_row(w, type);
        if (e < 0x80 && e > best) best = e;
    }
    return best;
}
int b4w_shot_dmg(int type, uint8_t v, int tb)
{
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return -1;
    int w = v >> 4, bb = b4w_row(0, type), d;
    if (bb >= 0x80) bb = 0;
    if (v == 0x14) return 2 * bb;                                 /* MM6's power punch */
    if (w == 1) return bb * (v & 0x0F);                           /* buster x power (full charge 3) */
    int td = b4w_themed(tb, v);
    if (td >= 0) {                                                /* the chart's pick */
        int best = best_mm4(type);
        if (best > bb + 1 && td >= best) td = best - 1;
        if (td <= bb) td = bb + 1;
        if (best <= bb) td = bb;                                  /* (nothing above the buster: the buster's) */
        return td;
    }
    if (w == 0xE) {
        int i4 = mm6_weapons_mm4_index();
        if (i4 >= 0 && (d = mm6_weapons_mm4_damage(type, v)) >= 0) return d >= 0x80 ? 0 : d;   /* MM4's row */
        if (mm6_weapons_selected() == 6) return 0;                /* Time Stopper: no shot */
        return bb;                                                /* Rush, other games' weapons: the buster */
    }
    return (w == 0x9 || w == 0xC) ? 0 : bb;                       /* MM6: Plant Barrier / Centaur Flash 0 */
}
static int shielded(const Obj *o) { return (o->cls >> 4) == 6 || o->cls == CLS_DEFLECT; }
int b4w_window_left(void) { return R(0x0640); }
int b4w_flash_white(void) { uint8_t t = R(0x0640); return t && (t & 2); }
int b4w_hits(Obj *o, int type, int tb, int shootable)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    uint8_t t = R(0x0640);
    if (t) { W(0x0640, t - 1); o->flash = 0; return B4W_NONE; }
    if (shielded(o)) return B4W_NONE;
    int d = b4w_shot_dmg(type, v, tb);
    if (d < 0) return B4W_NONE;
    TRACE("[b4w] frame %u type $%02X shot $%02X dmg %d hp %d%s\n", (unsigned)cyc_ring_frame, type, v, d, o->hp, shootable ? "" : " (not shootable)");
    if (!d || !shootable) { SOUND(0x27); return B4W_TINK; }
    SOUND(0x35);
    W(0x0640, 47); W(0x063F, 2);
    o->hp -= d;
    if (o->hp < 0) { o->hp = -1; return B4W_KILLED; }
    return B4W_HURT;
}
int b4w_part_hits(Obj *o, int type, int tb, int shootable)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (shielded(o)) return B4W_NONE;
    int d = b4w_shot_dmg(type, v, tb);
    if (d < 0) return B4W_NONE;
    if (!d || !shootable) { SOUND(0x27); return B4W_TINK; }
    SOUND(0x35); o->flash = 1;
    o->hp -= d;
    if (o->hp <= 0) { o->hp = 0; return B4W_KILLED; }
    return B4W_HURT;
}

/* ---- the fight ------------------------------------------------------------------ */
/* frame of the last move (only compared within that frame: not play state, nothing to save) */
static uint32_t s_moved_frame = 0xFFFFFFFFu;
int b4w_to_slot8(int s)
{
    int n = b2w_to_slot8(s);
    if (n != s) s_moved_frame = cyc_ring_frame;
    return n;
}
int b4w_moved_now(const Obj *o) { return o->slot == 8 && s_moved_frame == cyc_ring_frame; }
void b4w_start_bar(Obj *o) { W(0x0642, 1); W(0x0640, 0); o->hp = -1; }
int b4w_fill_bar(Obj *o, int t)
{
    if (o->hp >= 0x1B) return 1;
    if (!(t & 7)) { ++o->hp; SOUND(0x31); }                       /* MM4 $29 (MM6's own bar tick) */
    if (o->hp >= 0x1B) {
        TRACE("[b4w] frame %u bar full\n", (unsigned)cyc_ring_frame);
        const char *e = getenv("MM6_B4W_SEED");                   /* QA: MM4's $E4-$E7 on this frame */
        static const uint16_t k_rng[4] = {EN_RNG4_E4, EN_RNG4_E5, EN_RNG4_E6, EN_RNG4_E7};
        if (e && strlen(e) == 8)
            for (int i = 0; i < 4; ++i) { char h[3] = {e[2 * i], e[2 * i + 1], 0}; W(k_rng[i], (uint8_t)strtoul(h, NULL, 16)); }
        return 1;
    }
    return 0;
}
void b4w_lock_input(int on) { b2w_lock_input(on); }
void b4w_boss_music(int k)
{
    if (k == MM6X_MM4X_FIRST + 7) mm6_music_mm4_scene(0x45);      /* Wily 4: the capsule's theme */
    else mm6_music_mm4_track(0x11);                               /* [final] MM4's boss fight $11 straight to MM4's driver (was SOUND($0C): lost when another sound wrote $DC the same frame) */
}

/* ---- palettes ---------------------------------------------------------------------- */
void mm6x4_bg_row(int k, int row, const uint8_t c[3]);           /* mm6_crossover4.c */
void b4w_bg_rows(int k, const uint8_t c9[9])
{
    for (int r = 0; r < 3; ++r) {
        const uint8_t *c = c9 + 3 * r;
        uint16_t a = (uint16_t)(0x0360 + 4 * (r + 1) + 1);
        if ((R(a) & 0x3F) != c[0] || (R(a + 1) & 0x3F) != c[1] || (R(a + 2) & 0x3F) != c[2]) mm6x4_bg_row(k, r + 1, c);
    }
}
void b4w_bg_fade(const uint8_t target9[9], int level, uint8_t out9[9])
{
    for (int i = 0; i < 9; ++i) { int v = target9[i] - level; out9[i] = v < 0 ? 0x0F : (uint8_t)v; }
}
void b4w_spr_rows(const uint8_t c6[6], int white)
{
    int ch = 0;
    for (int r = 0; r < 2; ++r)
        for (int i = 0; i < 3; ++i) {
            uint16_t a = (uint16_t)(0x0379 + 4 * r + i);
            uint8_t want = white ? 0x20 : c6[3 * r + i];
            if (R(a) != want) { W(a, want); ch = 1; }
        }
    if (ch) W(0x46, 1);
}
void b4w_spr_white(int on, uint8_t *save6)
{
    if (!save6) return;
    int ch = 0;
    for (int r = 0; r < 2; ++r)
        for (int i = 0; i < 3; ++i) {
            uint16_t a = (uint16_t)(0x0379 + 4 * r + i);
            uint8_t want = on ? 0x20 : save6[3 * r + i];
            if (on && R(a) != 0x20) save6[3 * r + i] = R(a);
            if (R(a) != want) { W(a, want); ch = 1; }
        }
    if (ch) W(0x46, 1);
}

/* ---- MM4's aim (fixed $FB8C entity_aim_setup with div16 $FC3A, bit for bit) ---------------- */
static unsigned div16(unsigned hi, unsigned lo, unsigned den)    /* (hi:lo) << 16 / den as MM4's 16 steps */
{
    unsigned t0 = lo & 0xFF, t1 = hi & 0xFF, t6 = 0, t7 = 0, d2 = den & 0xFF, d3 = (den >> 8) & 0xFF;
    if (!(t0 | t1 | d2 | d3)) return 0;
    for (int i = 0; i < 16; ++i) {
        unsigned c6 = t6 >> 7, c0 = t0 >> 7, c1 = t1 >> 7;
        t6 = (t6 << 1) & 0xFF; t0 = ((t0 << 1) | c6) & 0xFF; t1 = ((t1 << 1) | c0) & 0xFF; t7 = ((t7 << 1) | c1) & 0xFF;
        int l = (int)t1 - (int)d2, b = l < 0; l &= 0xFF;
        int h = (int)t7 - (int)d3 - b;
        if (h >= 0) { t1 = (unsigned)l; t7 = (unsigned)h; t6 |= 1; }
    }
    return t0 << 8 | t6;
}
void b4w_aim(int ex, int ey, int speed, int *vx, int *vy)
{
    int x, y; en_player_pos(&x, &y);
    int right = x >= ex, below = (y & 0xFF) >= (ey & 0xFF);
    unsigned ax = (unsigned)abs(x - ex) & 0xFF, ay = (unsigned)abs((y & 0xFF) - (ey & 0xFF)) & 0xFF;
    unsigned a, b;
    if (ay >= ax) { b = (unsigned)speed; a = div16(ax, 0, div16(ay, 0, (unsigned)speed)); }
    else { a = (unsigned)speed; b = div16(ay, 0, div16(ax, 0, (unsigned)speed)); }
    *vx = right ? (int)a : -(int)a;
    *vy = below ? (int)b : -(int)b;
}

/* ---- the victory handler $29 (bank $35 $A8EE) + player state $0B ($87A7) --------------------
 * The boss object stays as the controller: phase B4W_PH_DEATH + step, timer = MM4's entity_tick (0 on
 * the kill frame), aux = the pose wait ($0148). */
enum { PH_STROBE = B4W_PH_DEATH + B4W_D_STROBE, PH_POSE = B4W_PH_DEATH + B4W_D_POSE, PH_OUT = B4W_PH_DEATH + B4W_D_OUT };
void b4w_boss_death(Obj *o)
{
    static const uint8_t k_black[9] = {0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F};
    b4w_bg_rows(o->stage, k_black);                               /* BG 1-3 + the fade target black */
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)                 /* slots 8-$16: every other enemy */
        if (s != o->slot && R(O_TYPE + s)) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); }
    W(0x0640, 0);
    o->phase = PH_STROBE; o->timer = 0; o->aux = 0;
    o->hp = -1; o->cls = 0; o->hidden = 1;                        /* (vx / vy are the boss file's: kept) */
    W(O_INBOX + o->slot, 0);
    W(O_HP + 8, 0xFF);                                            /* the bar: empty (MM4 $BF = 0) */
    SOUND(0xF2);                                                  /* (the boss music stops with the death) */
    int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), 0);   /* $3C sub $62: MM6's big explosion */
    if (s >= 0) { W(O_PHASE + s, 0xFF); W(O_TIMER + s, 0); }
    b4w_lock_input(1);
    TRACE("[b4w] frame %u boss death ($29): strobe 144 frames\n", (unsigned)cyc_ring_frame);
}
int b4w_dying_phase(const Obj *o) { return o->phase > B4W_PH_DEATH && o->phase <= PH_OUT ? o->phase - B4W_PH_DEATH : 0; }
int b4w_death_running(int k)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        uint8_t p = R(O_PHASE + s);
        if (R(O_TYPE + s) && p > B4W_PH_DEATH && p <= PH_OUT && en_slot_kind(s) >= 0) return mm6x_is_mm4x(k);
    }
    return 0;
}
static void beam_out(void)                                        /* MM6's teleport on slot 0 (as mm6_boss3w.c) */
{
    int air = R(0x05C8) != 0 || R(0x05B1) != 0 || R(0x94) > 2;
    W(0x060D, 0); W(0x0624, 0);
    W(0x05DF, 0); W(0x05F6, 0); W(0x05B1, 0); W(0x05C8, 0);
    W(O_CONT_HI, 0x92); W(O_CONT_LO, air ? 0x08 : 0x3A);
}
int b4w_dying(Obj *o)
{
    if (o->phase == 0xFF && o->slot != 8) {                       /* the explosion spawned at the kill */
        o->cls = 0; W(O_INBOX + o->slot, 0);
        o->fate = 3;                                              /* MM6's big explosion, no drop */
        return 1;
    }
    int st = b4w_dying_phase(o);
    if (!st) return 0;
    o->cls = 0; o->hidden = 1; o->hp = -1;
    W(O_INBOX + o->slot, 0);
    int t = o->timer;
    switch (st) {
    case B4W_D_STROBE: {                                          /* $A927: backdrop $0F / $20 every 4 frames */
        b4w_lock_input(1);
        uint8_t c = (t >> 2) & 1 ? 0x20 : 0x0F;
        if (R(0x0360) != c) { W(0x0360, c); W(0x46, 1); }
        if (t >= 0x90 && R(0x94) != 7) {                          /* 144 frames, the player standing (state 0) */
            o->phase = PH_POSE; o->aux = 0xFF;
            SOUND(0x13);                                          /* fanfare (MM4 $0C) */
            TRACE("[b4w] frame %u victory fanfare, pose wait 255\n", (unsigned)cyc_ring_frame);
        }
        break;
    }
    case B4W_D_POSE:                                              /* state $0B: $0148 counts down, then he teleports */
        b4w_lock_input(1);
        if (o->aux) { --o->aux; break; }
        if (R(0x94) == 7) break;                                  /* (standing first) */
        o->phase = PH_OUT;
        W(0x0642, 0);
        b4w_lock_input(0);
        beam_out();
        TRACE("[b4w] frame %u teleport out\n", (unsigned)cyc_ring_frame);
        break;
    default: break;
    }
    o->timer = (o->timer + 1) & 0xFF;
    if (st == B4W_D_STROBE && t == 0xFF) o->timer = 0xFF;
    return 1;
}

/* ---- lookups, frame ----------------------------------------------------------------- */
AiFn mm6_boss4w(uint8_t type)
{
    AiFn f = b4w_mothraya_ai(type);                               /* [K4a] Cossack 1 */
    if (!f) f = b4w_square_ai(type);                              /* [K4a] Cossack 2 */
    if (!f) f = b4w_metall_ai(type);                              /* [W4a] Wily 1 */
    if (!f) f = b4w_tako_ai(type);                                /* [W4a] Wily 2 */
    if (!f) f = b4w_roach_ai(type);                               /* [K4b] Cossack 3 */
    if (!f) f = b4w_catcher_ai(type);                             /* [K4b] Cossack 4 */
    if (!f) f = b4w_wm4_ai(type);                                 /* [W4b] Wily 3 */
    if (!f) f = b4w_capsule_ai(type);                             /* [W4b] Wily 4 */
    return f;
}
void mm6_boss4w_frame(int k)
{
    if (cyc_mod_isolated() || !mm6x_is_mm4x(k)) return;
    mm6_boss2w_frame(k);                                          /* the input lock's frame end (nothing else on 55-62) */
    if (k == MM6X_MM4X_FIRST) b4w_mothraya_frame(k);              /* [K4a] */
    if (k == MM6X_MM4X_FIRST + 1) b4w_square_frame(k);            /* [K4a] */
    if (k == MM6X_MM4X_FIRST + 5) b4w_tako_frame(k);              /* [W4a] */
    if (k == MM6X_MM4X_FIRST + 2) b4w_roach_frame(k);             /* [K4b] */
    if (k == MM6X_MM4X_FIRST + 3) b4w_catcher_frame(k);           /* [K4b] */
}
