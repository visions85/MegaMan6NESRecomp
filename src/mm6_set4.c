/* [H4] Mega Man 4's castle set pieces (see mm6_set4.h).
 *
 * Cossack 3's autoscroll (MM4 stage $0A, crossover MM6X_COSSACK4_FIRST + 2; fixed L_C98F): once the
 * camera has left the start of its section (progress $2E > 0 or camera x != 0) the camera follows no
 * one: every odd frame (entity_tick bit 0) it moves 1 px right (0.5 px/f) up to the section's end;
 * on those frames the player is first pushed back to camera + $F0 when further right, and to
 * camera + $10 when further left (the left wall). Sections 0 and 2 (MM4 screens 0-6 and 8-14) are the
 * only ones longer than a screen. Here: MM6's camera follow (38:8C09, called by mm6_jetski5.c's hook,
 * which runs it with a fake player x as its jet-ski autoscroll does) is given a player 1 px right of
 * the scroll point on odd frames ($F3 bit 0) and is skipped on even ones; MM6's own scroll locks
 * end it at the section's last page. The real x is back at 38:8EF7.
 *
 * Wily 1's beam platforms (type $C3, 35:$B3FD; W1 screens $0D and $0E, the shaft up): the sequencer is
 * hidden; 180 frames after it appears it walks its screen's script (base 35:$B4C3[screen - $0D], 3-byte
 * records at $B4C5: y, x, flag) spawning a beam (type $60 sub $11, flags $92: solid, harmless, shape 0)
 * at (x, y) of its screen with MM4 sound $39: flag > 0 spawns the next one at once, 0 pauses 61 frames,
 * < 0 pauses and moves the cursor to the byte after the record (the loop). No free slot: it tries again
 * the next frame. The beam is anim $11 of type $60 (here an extra anim of the $C3 kind, b4w_h4_anims):
 * 31 phases of 4 frames (materialising, then the beam) and a blank 32nd, where MM4's renderer deletes it
 * (fixed $DD3A: frame id 0): 124 frames. Solid as MM4's platform test (fixed L_F7D8 / L_F843 with shape
 * 0: |dx| < $10, |dy| < $14): MM6 class 5, hitbox [16, 16] (the converter's [2 (W - 8), 2 (H - 12)]).
 *
 * Cossack 1's snowfield (MM4 stage 8, crossover MM6X_COSSACK4_FIRST): MM4's solid test is the type's
 * bit 4, so the deep snow ($C0, row 9 of screens 0-5) is not solid (he stands in it, on row 10, y $94)
 * and the snow mounds ($B0) are: mm6_crossover.c maps them so. Then (bank $3C):
 *   - the snow line (fixed L_C6F3): weather_split_y = $90 while the camera is on screens 0-5: every
 *     entity sprite below line $90 is drawn behind the BG (here: the object pass's sprites, at its end);
 *   - deep snow (L_92E7, from the physics core L_82C8 -> L_92C5 every frame on the ground or in the air):
 *     with the line on and the cell under him (probe $10) $C0 his x speed is 0.5 px/f (2 px/f sliding);
 *   - the mounds (L_82C8 sets $A4 = $B0 when a probe cell at his feet is $B0 and he is not rising):
 *     landing (L_946E) carries the held direction ($A3) and the walk speed into the momentum $A7:$A8, with
 *     a speed $A5:$A6 of $1A (nothing held: all cleared, speed 1); walking on $B0 (L_93DB) with the
 *     carried direction (or none) adds the speed to the momentum every 2nd frame, the speed growing by 1
 *     until the momentum caps at the walk speed; against it the momentum loses the speed every frame and
 *     the speed 1 (floor 1); gone: cleared, no move that frame. Standing (L_938F): every 4th frame the
 *     momentum loses the speed and the speed 1 (floor 1); gone: cleared. In both the momentum moves him
 *     in $A3 (L_9458 -> L_92C5) instead of the walk.
 * Here at the end of each frame: his x move of the frame (MM6's walk 1.375 px/f, slide 2.5) is replaced
 * by the MM4 one (clamped in deep snow; the momentum on mounds, stopped by walls). Record "mm6.set4".
 *
 * Cossack 3's float platform (type $5D, 35:$B383; flags $96: inert until woken, then a solid platform,
 * shape 2): asleep (its anim running) until the player is within $60 px; then its anim runs on to phase
 * $0B (frame 12 of 12, 3 frames each) and holds there; once ridden it floats: 0.5 px/f down under the
 * rider, 1.5 px/f up without him (no terrain). MM6: class 5 once woken, hitbox [32, 16], carrying him. */
#include "mm6_set4.h"
#include "mm6_wily4h.h"
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mm6_crossover4.h"
#include "mm6_music.h"
#include "mm6_enemies4x.h"
#include "cyc_mod.h"
#include "mod_savestate.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#undef R
#undef W
#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define C3 (MM6X_COSSACK4_FIRST + 2)

static int cur(void) { return mm6_crossover_current(); }
static int playing(void) { return R(0x51) == 0 && R(0xF0) == 0 && !cyc_mod_isolated(); }

/* ---- Cossack 3's autoscroll -------------------------------------------------------- */
static uint8_t s_fake, s_realx;          /* transient: inside one call of 38:8C09 */
static int autoscroll_on(void)
{
    if (cur() != C3 || !playing() || R(0x03A0) != 0x04 || R(0x04B4)) return 0;
    const M4Layout *L = mm6x4_layout(mm6x_mm4_stage(C3));
    int page = R(0x57);
    if (!L || page >= L->pages) return 0;
    int first = page, last = page;
    while (first > 0 && L->section[first - 1] == L->section[page]) --first;
    while (last + 1 < L->pages && L->section[last + 1] == L->section[page]) ++last;
    if (first == last) return 0;
    return page > first || R(0x56) != 0;
}
int mm6_set4_cam(void)
{
    s_fake = 0;
    if (!autoscroll_on()) return -1;
    s_realx = R(0x0486);
    if (!(R(0xF3) & 1)) { W(0x9F, s_realx); return 1; }    /* even frame: no scroll, no push */
    int cam = R(0x57) << 8 | R(0x56), x = R(0x046F) << 8 | R(0x0486), d = x - cam;
    if (d > 0xF0) x = cam + 0xF0;
    else if (d < 0x10) x = cam + 0x10;
    W(0x046F, x >> 8); W(0x0486, x); s_realx = (uint8_t)x;
    uint8_t fx = (uint8_t)(R(0x56) + 0x81);
    W(0x0486, fx); W(0x9F, fx - 1); s_fake = 1;
    return 0;
}
void mm6_set4_cam_end(void)
{
    if (s_fake) { W(0x0486, s_realx); W(0x9F, s_realx); s_fake = 0; }
}

/* ---- Wily 1's beam platforms ($C3) ---------------------------------------------------- */
#define BEAM 0x80                         /* O_PHASE of a beam (the sequencer's are 0 / 1) */
static int m4b(unsigned bank, unsigned a)
{
    const uint8_t *m = mm6_crossover_mm4();
    return m ? m[bank * 0x2000u + (a & 0x1FFFu)] : 0;
}
static int screen_of(int k, int page)
{
    const M4Layout *L = mm6x4_layout(mm6x_mm4_stage(k));
    return L && page >= 0 && page < L->pages ? L->screen[page] : -1;
}
static void beam(Obj *o)
{
    o->cls = 0x50; o->hitbox = (uint8_t)en_hitbox(16, 18);   /* MM4 stands him $14 above it */
    if (o->timer >= 124) { o->fate = 2; return; }
    en_anim(o, 0x11, o->timer, 0);
    o->timer++;
}
static void beams(Obj *o)
{
    if (o->phase & BEAM) { beam(o); return; }
    o->hidden = 1; o->cls = 0;
    if (o->phase == 0) {
        if (++o->timer < 180) return;
        int sc = screen_of(o->stage, px(o->x) >> 8);
        o->phase = 1; o->timer = 0;
        o->aux = m4b(0x35, 0xB4C3u + (unsigned)(sc - 0x0D));
    } else if (o->timer) { o->timer--; return; }
    for (int n = 0; n < 16; ++n) {
        unsigned c = (unsigned)o->aux;
        int s = en_spawn(o->stage, o->kd->type, (px(o->x) & ~0xFF) | m4b(0x35, 0xB4C6 + c), m4b(0x35, 0xB4C5 + c), 0);
        if (s < 0) return;                                   /* no free slot: again next frame */
        W(O_PHASE + s, BEAM); W(O_TIMER + s, 0);
        mm6_music_mm4_scene(0x39);
        int flag = (int8_t)m4b(0x35, 0xB4C7 + c);
        o->aux = (o->aux + 3) & 0xFF;
        if (flag > 0) continue;
        if (flag < 0) o->aux = m4b(0x35, 0xB4C5u + (unsigned)o->aux);
        o->timer = 0x3D - 1;
        return;
    }
}
/* ---- Cossack 3's float platform ($5D) -------------------------------------------------- */
static void floater(Obj *o)
{
    const Mm2Anim *a = o->kd->nanims ? mm6_en4x_anim(o->kd->anim) : NULL;
    int id = a ? a->id : 0, px0, py0, rider = 0;
    en_player_pos(&px0, &py0);
    /* MM4 shape 2 = reach $18 (half 16 + his 8), stands him $15 above it; MM6 has no 32x20
     * box: 24x20 keeps the standing height ($15) and loses 4 px of reach each side */
    o->hitbox = (uint8_t)en_hitbox(24, 20);
    if (o->phase == 0) {                                     /* asleep: folded (MM4 holds anim phase 0) */
        o->cls = 0; o->timer = 0;
        if (a) en_anim_hold(o, id, 0);
        if (abs(px0 - px(o->x)) >= 0x60) return;
        o->phase = 1;                                        /* woken: unfolds from phase 0 (MM4: 34 frames) */
    }
    if (o->phase < 2) {                                      /* unfolding: the anim runs */
        o->cls = 0x50;
        if (a) en_anim(o, id, o->timer, 1);
        o->timer = (o->timer + 1) & 0xFF;
        if (o->phase == 1 && a && en_anim_frames(o, id) > 11 && (o->timer / (en_anim_len(o, id) / en_anim_frames(o, id))) % en_anim_frames(o, id) == 11)
            o->phase = 2;
        return;
    }
    o->cls = 0x50;
    if (a) en_anim_hold(o, id, 11);
    rider = en_rider(o);
    if (o->phase == 2) { if (rider) o->phase = 3; return; }
    int32_t y0 = o->y;
    o->y += rider ? 0x80 : -0x180;
    en_carry(o, rider, o->x, y0);
}

/* the beam's anim for the $C3 kind (mm6_boss4x_stub.c's lister) */
int b4w_h4_anims(int type, uint8_t *types, uint8_t *subs, int cap);
int b4w_h4_anims(int type, uint8_t *types, uint8_t *subs, int cap)
{
    if (type != 0xC3 || cap < 1) return 0;
    types[0] = 0x60; subs[0] = 0x11;
    return 1;
}

/* ---- Cossack 1's snowfield ---------------------------------------------------------- */
#define C1 MM6X_COSSACK4_FIRST
#define WALK 0x0160                       /* MM6's walk speed (1.375 px/f) */
#define M4WALK 0x014C                     /* MM4's ($01:$4C, bank 3C L_83D3): the mound momentum's cap and landing value */
static struct {
    uint8_t version, valid, page, x, sub, air;
    uint8_t a3, a4;                       /* carried direction (1 right, 2 left), on a mound ($B0) */
    uint16_t a5, a7;                      /* speed, momentum (1/256 px) */
} N;
#define N_VERSION 1
static int s_trace = -1;                  /* QA: MM6_SET4_TRACE=1 (the snowfield's momentum per frame) */
static int snow_line(void) { int sc = screen_of(C1, R(0x57)); return sc >= 0 && sc < 6; }
static int nib(int wx, int y)
{
    if (wx < 0 || y < 0 || y >= 240) return 0;
    return mm6x4_cell(mm6x_mm4_stage(C1), wx >> 8, (wx & 255) >> 4, y >> 4, NULL, NULL);
}
static int wall_at(int wx, int y) { int t = mm6_crossover_mm2_tile(C1, wx, y); return t == 1 || t == 5; }
static void momentum_clear(void) { N.a3 = 0; N.a7 = 0; N.a5 = 1; }
static void snow_frame(void)
{
    if (cur() != C1 || !playing() || R(0x03A0) != 0x04 || R(0x04B4) || R(0x0441) != 0x38) { N.valid = 0; return; }
    int32_t X = (int32_t)R(0x046F) << 16 | R(0x0486) << 8 | R(0x049D);
    int32_t P = (int32_t)N.page << 16 | N.x << 8 | N.sub;
    int32_t dx = X - P;
    int air = R(0x94) > 2, y = R(0x04CB), wx = R(0x046F) << 8 | R(0x0486);
    int held = R(0x40) & 3, dir = held == 1 ? 1 : held == 2 ? 2 : 0;
    if (!N.valid || abs(dx) > 0x400) goto keep;
    /* $A4: a mound cell at his feet (probes x - 7, x, x + 7) while not rising */
    N.a4 = 0;
    if (!air || (int8_t)R(0x05F6) <= 0)
        for (int o = -7; o <= 7; o += 7) if (nib(wx + o, y + 12) == 0x0B) N.a4 = 1;
    if (N.air && !air) {                                     /* landing: L_946E */
        if (dir) { N.a3 = (uint8_t)dir; N.a7 = M4WALK; N.a5 = 0x1A; } else momentum_clear();
    }
    int32_t mv = dx;                                         /* MM6's own move */
    if (!air && N.a4) {
        int push = 0;
        if (dir) {                                           /* L_93DB */
            if (!N.a3 || N.a3 == dir) {
                N.a3 = (uint8_t)dir;
                if (R(0xF3) & 1) {
                    N.a7 = (uint16_t)(N.a7 + N.a5);
                    if (N.a7 > M4WALK) N.a7 = M4WALK; else N.a5++;
                }
                push = 1;
            } else if (N.a7 < N.a5) { momentum_clear(); mv = 0; }
            else { N.a7 = (uint16_t)(N.a7 - N.a5); if (N.a5 > 1) N.a5--; push = 1; }
        } else if (N.a3) {                                   /* L_938F */
            if (!(R(0xF3) & 3)) {
                if (N.a7 < N.a5) momentum_clear();
                else { N.a7 = (uint16_t)(N.a7 - N.a5); if (N.a5 > 1) N.a5--; }
            }
            push = N.a3 != 0;
        }
        if (push) mv = N.a3 == 2 ? -(int32_t)N.a7 : (int32_t)N.a7;
    } else if (!air && !dir) momentum_clear();
    else if (!air && !N.a4) momentum_clear();
    /* deep snow: L_92E7 (the cell under him $C0, the line on) */
    if (snow_line() && nib(wx, y + 8) == 0x0C) {
        int32_t cap = abs(dx) > WALK + 0x10 ? 0x200 : 0x80;
        if (mv > cap) mv = cap;
        if (mv < -cap) mv = -cap;
    }
    if (mv != dx) {
        int32_t nx = P + mv;
        int nwx = (int)(nx >> 8), side = mv > 0 ? 7 : -8;
        if (mv && (wall_at(nwx + side, y - 8) || wall_at(nwx + side, y + 4))) nx = P;   /* a wall stops the push */
        W(0x046F, nx >> 16); W(0x0486, nx >> 8); W(0x049D, nx);
        X = nx;
    }
    if (s_trace < 0) s_trace = getenv("MM6_SET4_TRACE") != NULL;
    if (s_trace) fprintf(stderr, "[set4] x %02X:%02X.%02X y %02X air %d dir %d a3 %d a4 %d a5 %X a7 %X\n", R(0x046F), R(0x0486), R(0x049D), y, air, dir, N.a3, N.a4, N.a5, N.a7);
keep:
    N.valid = 1; N.air = (uint8_t)air;
    N.page = (uint8_t)(X >> 16); N.x = (uint8_t)(X >> 8); N.sub = (uint8_t)X;
}
static void snow_split(void)
{
    if (cur() != C1 || R(0x51) != 0 || !snow_line()) return;
    for (int i = R(0x06F1) & 0xFC; i < 256; i += 4)
        if (R(0x0200 + i) > 0x90) W(0x0202 + i, R(0x0202 + i) | 0x20);
}

void mm6_set4_frame(void)
{
    if (cyc_mod_isolated()) return;
    snow_frame();
}
void mm6_set4_sprites(uint16_t addr)
{
    if (addr == 0xE27A) mm6_wily4h_sprites();
    snow_split();
}

static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof N) return -1;
    N.version = N_VERSION;
    memcpy(out, &N, sizeof N);
    return (int)sizeof N;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof N && in[0] == N_VERSION); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    memset(&N, 0, sizeof N);
    if (len) memcpy(&N, in, sizeof N);
    s_fake = 0;
    return 1;
}
void mm6_set4_register(void)
{
    nes_mod_register_savestate_hook("mm6.set4", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.set4", ss_valid);
}
AiFn mm6_set4_ai(uint8_t t);
AiFn mm6_set4_ai(uint8_t t)
{
    return t == 0xC3 ? beams : t == 0x5D ? floater : NULL;      /* MM4 ids only the castle places (looked up at install too) */
}
