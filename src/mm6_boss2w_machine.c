/* Mega Man 2's Wily Machine 2 (Wily 5, boss_id 12) and its death scene (worker M).
 * MM2: tools/crossover/mm2/MM2_WILY.md 3.5 / 5.4; bank $0B wilymachine_ai (0B:2877), phases
 * wilymachine_phase1_ai (0B:2885, falls into the shared fortress drawing code at boobeam_fill_
 * palette_loop), _phase2/3_ai (0B:3052 / 3125, wily_machine_apply_facing), _phase4_ai (0B:3134),
 * _phase7_ai (0B:3230), wily_machine_hit_check (0B:3310); ball $6B bank $0E picopico_gravity /
 * picopico_late_vert_check, shot $6C kerog_physics_rts, body box $56 wily4_enemy_shared_ai.
 *
 * Room. mm6_wily2.c reloads Wily 5 at page 2 (MM2 screen $29, black with a floor) and places the
 * boss ($8C = MM6_WILY2_MACHINE, MM2's boss sprite $72) at boss_default_x/y_px (78,77).
 *
 * Art. MM2 draws the machine into the room's own nametable and moves the whole BG with its
 * camera offset. Here the room's nametable is copied into the split layer's canvas (CIRAM $400,
 * mm6_boss2w.c), the machine drawn over it (bank 8 $B000 CHR, $A40 bytes = 82 frames of 32,
 * into BG tiles $5C-$FF: banked_column_copy steps the address by 32 before the NMI writes, so
 * MM2's first frame lands at $15C0, checked on MM2's CHR; strips fortress_nt_addr_hi / lo / len 0B:$9A8C / $9AA2 / $9AB8 entries
 * 0-$0D with tile ids from $5C; attributes fortress_attr_data 0B:$9ACE bytes 0-$13 at $27D3 +
 * 8 r; form 2: bytes $14-$27 and strips $0E-$15 with wilymachine_tile_data 0B:$9AF6), and a band
 * of the screen (lines 64-175, the machine's rows 8-21) shows the canvas scrolled by the
 * machine's offset dx = boss x - $78; the floor stays the stage's (MM2 scrolls it too, but it is
 * a uniform pattern). MM6 hides the left 8 px, which hides the canvas's wrap there.
 *
 * Fight (o->phase): P_WAIT until Mega Man is in play; P_DRAW = MM2 phase 1, input held (Mega Man
 * parked by the shared b2w_lock_input, his own continuation restored at the bar's end): BG
 * palettes 1-3 black, CHR, attributes, strips, 5 palette blend steps toward boobeam_target_
 * palette (0B:$97C0, every 4 frames), then the bar fills; the hidden body box ($56 in MM2: x $B0,
 * y $80, contact 10, every shot deflected) is spawned. P_LEFT / P_RIGHT = phases 2 / 3: patrol
 * x $38-$98 at boss_default_x_vel 0B:$A503/$A4F5 (0.77 px/f), every $3E frames a ball $6B from
 * (x + $28, y + $36) at |dx| / 26 px/f toward Mega Man with its type's y speed (bank $0F
 * $D901 / $DA21: an arc down and back up, + 0.25 px/f per frame). Form 1's death -> P_CHANGE =
 * phase 4 (no hits, no contact): sprite $73 (the companion $B1 draws it), the form 2 art, a
 * harmless $6C from (x + rnd 24, y - 24 + rnd 48) every 12 frames, the bar refills to 28; then
 * P_LEFT2 / P_RIGHT2 at 0.64 px/f, balls fall at 1.12 px/f with gravity and bounce off the floor
 * (4.47 px/f up). Weapons: MM2's fortress tables (b2w_hits, boss 12); form 1 deflects Air
 * Shooter and Quick Boomerang, form 2 Atomic Fire (the selected weapon, as MM2's current_weapon).
 *
 * Death (P_DEATH = wilymachine_phase7_ai): the companion $B2 draws sprite $74 at (x + $28, $57)
 * rising 0.5 px/f until y 0; the backdrop flashes white every 8 frames with MM2 sound $2B;
 * every frame a death explosion at x = rng rotated 4 | 8, y $C8 + rng % 32 (here an object that
 * explodes at once: MM6's small burst), for 240 frames; then every BG colour black and Mega Man
 * falls 2 px/f to y $E0 in his jump pose (MM2 shows its jump sprite; his coroutine parked on MM6's
 * idle loop 39:8000, so his own code neither lands him nor takes input), is hidden, and 62 frames later the stage ends with
 * $F0 = 1 and no teleport out: mm6_wily2.c's CD84 hook runs the castle map and Wily 6.
 *
 * State: Obj fields, en_stage_ram() bytes SR_* (Wily 5 uses no other). */
#include "mm6_boss2w.h"
#include "mm6_music.h"
#include "mm6_weapons.h"
#include "mm6_proto.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PAGE = 2, BALL = 0x6B, SHOT = 0x6C, BOSS_ID = 12, X0 = 0x78, BAND0 = 64, BAND1 = 176 };
/* en_stage_ram() bytes (Wily 5) */
enum { SR_FIGHT, SR_CHR, SR_ATTR, SR_STRIP, SR_ATTR2, SR_STRIP2, SR_DX, SR_LATE, SR_SHOW };
enum { SHOW_72 = 0, SHOW_73, SHOW_74, SHOW_NONE };
static uint8_t *sr(void) { return en_stage_ram(); }
static int s_ran;                      /* the machine's AI ran this frame (frame-local, not state) */

static int sx(const Obj *o) { return px(o->x) - b2w_cam_x(); }
static int dx_now(void) { return (int8_t)sr()[SR_DX]; }

/* ---- the art (frame_end) -------------------------------------------------- */
static void draw_canvas(void)
{
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800) return;
    size_t nt = (size_t)(R(0xFA) & 1) * 0x400u;          /* the room as MM6 shows it */
    for (int r = 0; r < 30; ++r)
        for (int c = 0; c < 32; ++c) b2w_canvas_put(c, r, ci[nt + (size_t)(r * 32 + c)]);
    for (int i = 0; i < 64; ++i) {
        uint8_t v = ci[nt + 0x3C0 + (size_t)i];
        for (int q = 0; q < 4; ++q) {
            int r16 = (i / 8) * 2 + (q >> 1);
            if (r16 < 15) b2w_canvas_pal((i % 8) * 2 + (q & 1), r16, v >> (2 * q) & 3);
        }
    }
    uint8_t *m = sr();
    for (int f = 0; f < 2; ++f) {
        int na = f ? m[SR_ATTR2] : m[SR_ATTR];
        /* fortress_attr_data: boobeam_tile_row_copy adds 8 to the address before the NMI writes
         * the row, so row r lands at $27D3 + 8 r (attribute rows 2-5, checked on MM2's CIRAM) */
        for (int r = 0; r < na && r < 4; ++r)
            for (int c = 0; c < 5; ++c) {
                uint8_t v = b2w_rd(11, 0x9ACEu + (unsigned)(f * 20 + r * 5 + c));
                for (int q = 0; q < 4; ++q) b2w_canvas_pal((3 + c) * 2 + (q & 1), (2 + r) * 2 + (q >> 1), v >> (2 * q) & 3);
            }
        int ns = f ? m[SR_STRIP2] : m[SR_STRIP];
        unsigned tile = 0x5C, ti = 0;                         /* form 1: ids from $5C; form 2: wilymachine_tile_data */
        for (int i = 0; i < ns && i < (f ? 8 : 14); ++i) {
            unsigned e = (unsigned)(f ? 0x0E + i : i);
            unsigned a = b2w_rd(11, 0x9A8Cu + e) << 8 | b2w_rd(11, 0x9AA2u + e), n = b2w_rd(11, 0x9AB8u + e);
            int row = (int)((a - 0x2400u) / 32), col = (int)((a - 0x2400u) % 32);
            for (unsigned j = 0; j < n; ++j)
                b2w_canvas_put(col + (int)j, row, f ? b2w_rd(11, 0x9AF6u + ti++) : (uint8_t)tile++);
        }
    }
}
static void upload_chr(void)
{
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    if (!chr || len < 0x1000) return;
    unsigned n = (unsigned)sr()[SR_CHR] * 32u;
    if (n > 0xA40) n = 0xA40;
    for (unsigned i = 0; i < n; ++i) {                        /* MM2 PPU $15C0 = BG tile $5C */
        uint8_t b = b2w_rd(8, 0xB000u + i);
        if (chr[0x5C0 + i] != b) cyc_mod_chr_poke((uint16_t)(0x5C0 + i), b);
    }
}
void b2w_machine_frame(int k)
{
    (void)k;
    if (!s_ran) return;
    s_ran = 0;
    if (!sr()[SR_FIGHT]) return;
    upload_chr();
    draw_canvas();
    b2w_canvas_upload(0);                                     /* CIRAM $400 only: the stage's stays */
}
static void ask_layer(int k)
{
    Mm6x4Layer l;
    memset(&l, 0, sizeof l);
    l.top = 0; l.screen = -1; l.nsplit = 2;
    l.split[0].line = BAND0; l.split[0].layer = 1; l.split[0].y = BAND0; l.split[0].x = (uint8_t)(-dx_now());
    l.split[1].line = BAND1; l.split[1].layer = 0; l.split[1].y = BAND1; l.split[1].cam = 1;
    mm6x4_layer(k, &l);
}

/* ---- helpers ---------------------------------------------------------------- */
static void backdrop(uint8_t c) { if (R(0x0360) != c) { W(0x0360, c); W(0x46, 1); } }
/* boobeam_palette_blend: palette_ram[lo+1..hi] toward target[t-(hi-lo-1)..t] */
static void blend(int lo, int t, int hi)
{
    for (int x = hi, y = t; x != lo; --x, --y) {
        uint16_t a = (uint16_t)(0x0360 + x);
        uint8_t tg = b2w_rd(11, 0x97C0u + (unsigned)y), c = R(a);
        if (c == 0x0F) c = tg & 0x0F;
        else { c = (uint8_t)(c + 0x10); if (c != tg && c > tg) continue; }
        W(a, c);
    }
    W(0x46, 1);
}
/* the selected weapon as MM2's current_weapon (1 Atomic ... 8 Crash), else 0 */
static int mm2_weapon(void) { int w = mm6_weapons_selected(); return w >= 1 && w <= 8 ? w : 0; }
static int contact(const Obj *o) { int c = o->kd->contact; return c > 15 ? 15 : c; }

/* ---- the machine (slot 8) ---------------------------------------------------- */
enum { P_WAIT, P_DRAW, P_LEFT, P_RIGHT, P_CHANGE, P_LEFT2, P_RIGHT2, P_DEATH };
enum { D_RISE, D_FALL, D_GONE };
static void fire(Obj *o)
{
    int x, y; en_player_pos(&x, &y);
    int bx = px(o->x) + 0x28, by = px(o->y) + 0x36;          /* calc_player_boss_distance with x + $28 */
    int d = abs(bx - x), right = x > bx;
    int s = en_spawn(o->stage, BALL, bx, by, right);
    if (s < 0) return;
    int vx, vy;
    if (o->phase >= P_CHANGE) { vx = 0x011E; vy = 0; W(O_PHASE + s, 1); }   /* gravity, falls */
    else {
        vx = d * 256 / 0x1A;                                  /* divide_16bit: d / 26 px/f */
        unsigned hi = b2w_rd(15, 0xD901u + BALL);             /* its type's y speed (MM2 + = up) */
        vy = -(int16_t)(b2w_rd(15, 0xDA21u + hi) << 8 | b2w_rd(15, 0xDA22u + hi));
    }
    en_set_speed(s, right ? vx : -vx, vy);
}
static void debris(Obj *o)
{
    int r = b2w_rng();
    int s = en_spawn(o->stage, SHOT, px(o->x) + r % 0x18, px(o->y) - 0x18 + r % 0x30, 0);
    if (s < 0) return;
    unsigned wi = b2w_rd(15, 0xD885u + SHOT);                 /* its type's x speed, to the left */
    en_set_speed(s, -(int)(b2w_rd(15, 0xDA01u + wi) << 8 | b2w_rd(15, 0xDA02u + wi)), 0);
}
/* the object in slot s moved to slot t (every per-slot array swapped, as b2w_to_slot8) */
static void to_slot(int s, int t)
{
    if (s < FIRST_SLOT || s > LAST_SLOT || s == t) return;
    for (uint16_t a = O_TYPE; a <= O_TIMER; a = (uint16_t)(a + 0x17)) { uint8_t v = R(a + t); W(a + t, R(a + s)); W(a + s, v); }
}
/* ---- the death scene's floor explosions (MM2 DEATH_EXPLODE $06 in the enemy slots) ----------
 * MM2 spawns one every frame into the highest free of its 16 enemy slots (find_empty_entity_slot,
 * none free: none spawned) and draws them in render_all_sprites (0F:1940): on even frames after
 * the player, the boss and the shots, slots ascending; on odd frames first (after the bars),
 * descending, then the shots, the boss and the player; it stops when the OAM is full, and an
 * entity it does not reach neither shows nor animates that frame (the animation steps in
 * render_weapon_normal). Up to 16 x 4 sprites: MM2's own sprite cycling is what shows them all.
 * Here: a pool (state record mm6.boss2w.machine) drawn at 3F:E27A (E283: the OAM full) after
 * MM6's objects (MM6 alternates their order on $F3 as MM2 does on its frame counter); on odd
 * frames the explosions
 * take the OAM room MM2 gives them first: the tail of MM6's object sprites (in MM6's odd order
 * the player's, then the saucer's: the ones MM2 drops) is overwritten. Art: MM2's sprite def
 * (bank $0F wpn $F980 / $FA80 type $06: 4 frames, 3 frames each) and frames (bank $0A $8100 /
 * $8300, offsets $8400 / $8500), tile ids + $10 = MM6's own small burst tiles $93-$96, which
 * are the same 16 x 16 quarter-circle frames and the 8 x 8 last frame. Positions: MM2's
 * rng_seed, emulated: every frame (its NMI, 0F:nmi_rng_and_exit) seed = ((player x sub ^ seed)
 * + frame counter + 1) / 2 (8 bits; the carry is set there, checked on MM2's own frames). */
enum { NEXPL = 16, EXPL_TYPE = 0x06, MM6_BURST_TILE = 0x10, SAUCER_SPRITES = 28 };
typedef struct {
    uint8_t ver, on, seed, bars;                        /* bars: the bars' OAM bytes, last even frame */
    uint8_t x[NEXPL], y[NEXPL], id[NEXPL], frm[NEXPL];   /* id bit 7: in use */
} Expl;
static Expl s_ex;
static void expl_clear(void) { memset(&s_ex, 0, sizeof s_ex); s_ex.ver = 1; }
static void expl_rng(void)
{
    s_ex.seed = (uint8_t)(((unsigned)((R(O_XSUB) ^ s_ex.seed) + R(0xF3) + 1) & 0xFF) >> 1);
}
static void explosion(Obj *o)
{
    int used = en_count(o->stage, BALL), s = -1;              /* MM2's balls take enemy slots too */
    for (int i = NEXPL - 1; i >= 0; --i) { if (s_ex.id[i] & 0x80) ++used; else if (s < 0) s = i; }
    if (s < 0 || used >= NEXPL) return;
    int r = s_ex.seed, a = r, c = r >> 7;                     /* asl; lda; rol x4; ora #8 */
    for (int i = 0; i < 4; ++i) { int nc = a >> 7; a = ((a << 1) | c) & 0xFF; c = nc; }
    s_ex.x[s] = (uint8_t)(a | 8); s_ex.y[s] = (uint8_t)(0xC8 + r % 0x20);
    s_ex.id[s] = 0x80; s_ex.frm[s] = 0;
}
/* MM2's sprite def of the type: its last anim id, frames per id - 1, frame of id i */
static unsigned expl_def(void) { return b2w_rd(15, 0xF980u + EXPL_TYPE) | b2w_rd(15, 0xFA80u + EXPL_TYPE) << 8; }
static int expl_nspr(unsigned f) { if (!f) return 0; return b2w_rd(10, b2w_rd(10, 0x8100u + f) | b2w_rd(10, 0x8300u + f) << 8); }
static int on_sprites(uint16_t addr)
{
    int full = addr == 0xE283;                                /* MM6's objects filled the OAM (E283 then INCs $8C) */
    if (cyc_mod_isolated() || R(0x51) != 0 || mm6_crossover_current() != MM6X_WILY2_FIRST + 4) return 0;
    if (!s_ex.on || sr()[SR_FIGHT] != 2) return 0;
    unsigned p = expl_def();
    if (p < 0xC000) return 0;
    unsigned last = b2w_rd(15, p), dur = b2w_rd(15, p + 1);
    int hud = R(0x06F1) & 0xFC, n0 = full ? 256 : R(0x8C), end = n0, odd = R(0xF3) & 1;   /* $06F1: where MM6's object pass began */
    if (n0 & 3) return 0;
    /* MM6 draws its bars (3E:CF4A, from 3E:D1D4) before the objects on even $F3 and after them on
     * odd $F3, MM2 (render_hp_bars) after the entities on even frames and before them on odd ones:
     * so on odd frames the explosions leave the bars the room they took on the last even frame */
    if (!odd) s_ex.bars = (uint8_t)hud;
    int bars = odd && !mm6_proto_enabled() ? s_ex.bars : 0;
    if (odd && !mm6_proto_enabled()) {                        /* (Proto Man's view maps the OAM by index: append only) */
        int need = bars;
        for (int i = 0; i < NEXPL; ++i) {
            if (!(s_ex.id[i] & 0x80)) continue;
            unsigned id = s_ex.id[i] & 0x7F;
            need += expl_nspr(id <= last ? b2w_rd(15, p + 2 + id) : 0) * 4;
        }
        int keep = 256 - need;
        if (keep < hud) keep = hud;
        if (end > keep) end = keep;
    }
    /* even frames: MM2 draws the bars after the entities, only if room is left, so past the OAM's
     * end the explosions take the HUD's entries (from index 0) */
    int limit = 256 + (!odd && !mm6_proto_enabled() ? hud : 0) - bars;
    /* even frames: MM2 writes all 28 sprites of the saucer's frame (sprite $74), the rows above
     * the screen too (y wrapped, not shown), before the explosions; MM6's own pass skips those
     * rows, so their entries are taken here (hidden), as the explosions after them do in MM2
     * (the saucer in slot 9 shown: not in the kill frame, which still draws form 2's art) */
    if (!odd && !mm6_proto_enabled() && sr()[SR_SHOW] == SHOW_74 && R(O_TYPE + 9) && !(R(O_FLAGS + 9) & 1)) {
        int vis = 0;
        for (int i = hud; i < n0 && i < 256; i += 4) { uint8_t t = R(0x0201 + i); vis += t >= 0xD8 && t <= 0xEB; }
        for (int j = vis ? vis : SAUCER_SPRITES; j < SAUCER_SPRITES && end < limit; ++j) { W(0x0200 + (end & 0xFF), 0xF8); end += 4; }
    }
    for (int k = 0; k < NEXPL; ++k) {
        int i = odd ? NEXPL - 1 - k : k;
        if (!(s_ex.id[i] & 0x80)) continue;
        if (end >= limit) break;                              /* OAM full: MM2 stops here */
        unsigned id = s_ex.id[i] & 0x7F, now = id;            /* render_weapon_normal */
        if (++s_ex.frm[i] > dur) { s_ex.frm[i] = 0; if (++id > last) id = 0; }
        s_ex.id[i] = (uint8_t)(0x80 | id);
        unsigned f = now <= last ? b2w_rd(15, p + 2 + now) : 0;
        if (!f) { s_ex.id[i] = 0; continue; }
        unsigned q = b2w_rd(10, 0x8100u + f) | b2w_rd(10, 0x8300u + f) << 8, n = b2w_rd(10, q), oid = b2w_rd(10, q + 1);
        unsigned op = b2w_rd(10, 0x8400u + oid) | b2w_rd(10, 0x8500u + oid) << 8;
        for (unsigned j = 0; j < n && end < limit; ++j) {
            int x = s_ex.x[i] + (int8_t)b2w_rd(10, op + 3 + 2 * j);
            if (x < 0 || x > 0xFF) continue;                  /* (MM2: off screen, the entry is reused) */
            uint16_t a = (uint16_t)(0x0200 + (end & 0xFF));
            W(a, (uint8_t)(s_ex.y[i] + b2w_rd(10, op + 2 + 2 * j)));
            W(a + 1, (uint8_t)(b2w_rd(10, q + 2 + 2 * j) + MM6_BURST_TILE));
            W(a + 2, b2w_rd(10, q + 3 + 2 * j));
            W(a + 3, (uint8_t)x);
            end += 4;
        }
    }
    for (int i = end; i < n0; i += 4) W(0x0200 + i, 0xF0);   /* MM6's sprites the explosions displaced */
    W(0x8C, (end >= 256 ? 1 : end) - full);                   /* (1: full, as MM6's own full pass leaves it;
                                                                 even: 3E:D1E4 then draws the bars) */
    return 0;
}
static int expl_ss_get(uint8_t *out, int cap)
{
    if (!s_ex.on) return 0;
    if (cap < (int)sizeof s_ex) return -1;
    memcpy(out, &s_ex, sizeof s_ex);
    return (int)sizeof s_ex;
}
static int expl_ss_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof s_ex && in[0] == 1); }
static int expl_ss_set(const uint8_t *in, int len)
{
    if (!expl_ss_valid(in, len)) return 0;
    expl_clear();
    if (len) memcpy(&s_ex, in, sizeof s_ex);
    return 1;
}
void b2w_machine_register(void)
{
    nes_mod_register_savestate_hook("mm6.boss2w.machine", expl_ss_get, expl_ss_set);
    nes_mod_register_savestate_validator("mm6.boss2w.machine", expl_ss_valid);
    if (!nes_mod_register_function_entry_plugin("mm6.boss2w.machine", 0xE27A, on_sprites) ||
        !nes_mod_set_function_hook_enabled("mm6.boss2w.machine", 1) ||
        !nes_mod_register_function_entry_plugin("mm6.boss2w.machine-full", 0xE283, on_sprites) ||
        !nes_mod_set_function_hook_enabled("mm6.boss2w.machine-full", 1))
        fprintf(stderr, "[boss2w] hook mm6.boss2w.machine not registered\n");
}
/* Mega Man parked for good (the stage ends): his coroutine on MM6's idle loop 39:8000 (resumes at
 * $8003), so his own code takes no input and does not move him (the intro's lock, which gives
 * him back, is b2w_lock_input) */
static void park_player(void)
{
    W(O_BANK, 0x39); W(O_CONT_HI, 0x80); W(O_CONT_LO, 0x03);
    W(O_VX, 0); W(O_VXSUB, 0); W(O_VY, 0); W(O_VYSUB, 0);
}
/* phase 7, every frame: the saucer rises 0.5 px/f until y 0 (then hidden), and a floor explosion */
static void rise(Obj *o)
{
    if (px(o->y) > 0) { o->y -= 0x80; if (px(o->y) <= 0) { o->y = 0; sr()[SR_SHOW] = SHOW_NONE; } }
    expl_rng();
    explosion(o);
}
static void form_hits(Obj *o, int form)
{
    int w = mm2_weapon();
    int shield = form == 1 ? (w == 2 || w == 5) : w == 1;
    o->cls = (uint8_t)((shield ? 0x60 : 0x10) | contact(o));
    int h = b2w_hits(o, BOSS_ID);
    backdrop(h == 1 ? 0x30 : 0x0F);                           /* MM2: a hit flashes the backdrop */
    if (h != 2) return;
    o->cls = 0;
    if (form == 1) {                                          /* -> phase 4 */
        o->phase = P_CHANGE; o->aux = 0x0C; o->timer = 0;
        sr()[SR_LATE] = 1; sr()[SR_SHOW] = SHOW_73;
        to_slot(en_spawn(o->stage, B2W_M_FORM2, px(o->x), px(o->y), 0), 9);
        if (en_trace()) fprintf(stderr, "[machine] form 1 down: form change\n");
    } else {                                                  /* -> phase 7 */
        backdrop(0x0F);
        o->phase = P_DEATH; o->aux = D_RISE; o->timer = 0x0C;  /* $0D, less the shot timer's dec after the hit check */
        expl_clear(); s_ex.on = 1; s_ex.seed = R(0xDF);
        o->x += 0x28 << 8; o->y = 0x57 << 8;
        sr()[SR_FIGHT] = 2; sr()[SR_SHOW] = SHOW_74;
        rise(o);                                              /* MM2 runs phase 7 in the kill frame too (its y $56, */
                                                              /* explosions from that frame), the timer excepted */
        int s = en_spawn(o->stage, B2W_M_SAUCER, px(o->x), px(o->y), 0);
        to_slot(s, 9);                                        /* drawn right after slot 8 */
        /* MM2 draws the saucer from the kill frame: form 2's art (now in slot s, already run this
         * frame) hidden, and the saucer's first update run now (MM6's loop is past slot 9), at
         * slot 8's new position (stored ahead of the framework, which stores it again) */
        if (s >= FIRST_SLOT && s != 9) W(O_FLAGS + s, R(O_FLAGS + s) | 1);
        W(O_XPAGE + 8, (uint8_t)(o->x >> 16)); W(O_X + 8, (uint8_t)(o->x >> 8)); W(O_XSUB + 8, (uint8_t)o->x);
        W(O_YPAGE + 8, (uint8_t)(o->y >> 16)); W(O_Y + 8, (uint8_t)(o->y >> 8)); W(O_YSUB + 8, (uint8_t)o->y);
        en_run_now(9);
        if (en_trace()) fprintf(stderr, "[machine] form 2 down: Wily escapes\n");
    }
}
static void patrol(Obj *o, int form)
{
    int left = o->phase == P_LEFT || o->phase == P_LEFT2;
    int x = sx(o);
    if (left && x < 0x38) o->phase++;                         /* the turn applies from the next frame */
    else if (!left && x >= 0x98) o->phase--;
    int v = form == 1 ? (b2w_rd(11, 0xA503u + BOSS_ID) << 8 | b2w_rd(11, 0xA4F5u + BOSS_ID)) : 0xA3;
    o->x += left ? -v : v;
    sr()[SR_DX] = (uint8_t)(sx(o) - X0);
    form_hits(o, form);
    if (o->phase != P_LEFT && o->phase != P_RIGHT && o->phase != P_LEFT2 && o->phase != P_RIGHT2) return;
    if (--o->timer <= 0) { o->timer = 0x3E; fire(o); }
}
static void ai_machine(Obj *o)
{
    s_ran = 1;
    o->right = 0;
    uint8_t *m = sr();
    switch (o->phase) {
    case P_WAIT:
        o->hidden = 1; o->cls = 0;
        if (!b2w_locked(PAGE) || R(O_BANK) != 0x38 || R(O_YPAGE) != 0 || R(O_VY) || R(O_VYSUB)) { o->timer = 0; return; }
        if (++o->timer < 32) return;                          /* (his beam-in landing pose over) */
        memset(m, 0, EN_STAGE_RAM);
        m[SR_FIGHT] = 1; m[SR_SHOW] = SHOW_72;
        o->slot = b2w_to_slot8(o->slot);
        b2w_start_bar(o);
        b2w_lock_input(1);                                    /* MM2's input lock (parked) */
        for (int i = 4; i < 16; ++i) W(0x0360 + i, 0x0F);    /* BG palettes 1-3 black */
        W(0x46, 1);
        o->phase = P_DRAW; o->aux = 0; o->timer = 0;
        expl_clear();
        if (en_trace()) fprintf(stderr, "[machine] fight starts\n");
        break;
    case P_DRAW:                                              /* boss_ai_state 1-3 */
        o->hidden = 0; o->cls = 0;
        b2w_lock_input(1);
        if (o->aux == 0) { if (++m[SR_CHR] >= 82) { o->aux = 1; o->timer = 0; } }
        else if (o->aux == 1) { if (++m[SR_ATTR] >= 4) o->aux = 2; }
        else if (o->aux == 2) { o->aux = 3; o->timer = 0; }  /* (the frame that sets tile $5C) */
        else if (o->timer < 0x0E) { m[SR_STRIP] = (uint8_t)++o->timer; }
        else if (o->timer < 0x13) {
            if (!(R(0xF3) & 3)) { blend(0x04, 0x0B, 0x0F); blend(0x18, 0x13, 0x1F); ++o->timer; }
        } else if (b2w_fill_bar(o)) {
            o->phase = P_LEFT; o->timer = 0x3E;
            b2w_lock_input(0);                                /* input back */
            int s = en_spawn(o->stage, B2W_M_BODY, b2w_cam_x() + 0xB0, 0x80, 0);
            if (en_trace()) fprintf(stderr, "[machine] bar full: body box slot %d\n", s);
        }
        break;
    case P_LEFT: case P_RIGHT:
        o->hidden = 0;
        patrol(o, 1);
        break;
    case P_CHANGE:                                            /* phase 4 */
        o->hidden = 1; o->cls = 0;
        b2w_fill_bar(o);
        if (--o->aux <= 0) { o->aux = 0x0C; debris(o); }
        if (m[SR_ATTR2] < 4) ++m[SR_ATTR2];
        else if (m[SR_STRIP2] < 8) ++m[SR_STRIP2];
        else if (o->hp >= 0x1B) { o->phase = P_LEFT2; o->timer = 0x3E; }
        break;
    case P_LEFT2: case P_RIGHT2:
        o->hidden = 1;
        patrol(o, 2);
        break;
    case P_DEATH:
        o->hidden = 1; o->cls = 0;
        if (o->aux == D_RISE) {
            /* MM2's boss_defeated_sequence runs boss_fight_frame, which zeroes the pad every frame */
            b2w_lock_input(1);
            /* picopico_palette_flash (frame counter & 7 == 0). MM2 shows the flash with an OAM it
             * built on an even frame (player and saucer first); MM6 shows a palette one frame later
             * than the OAM the same frame builds, so the flash here is one frame early: $F3 & 7 == 7 */
            int fl = (R(0xF3) & 7) == 7;
            if (o->timer < 0xFC) backdrop(fl ? 0x30 : 0x0F);  /* (after the black palette: no more) */
            if (fl) mm6_music_mm2(0x2B);
            rise(o);
            if (++o->timer == 0xFC) {                          /* (the palette a frame early, as the flash) */
                for (int i = 0; i < 16; ++i) W(0x0360 + i, 0x0F);
                W(0x0370, 0x0F); W(0x46, 1);
            }
            if (o->timer >= 0xFD) {
                m[SR_SHOW] = SHOW_NONE;
                o->aux = D_FALL; o->timer = 0x3E;
                b2w_lock_input(0);                            /* (the lock's own park ends: parked for good) */
                park_player();
                /* MM6's own jump anim, as his code sets it at a jump (anim pointer $B6D9, 2 frames
                 * long, frame 0; the timer runs down from $FF): MM2's falling pose */
                W(O_ANIM_HI, 0xB6); W(O_ANIM_LO, 0xD9); W(O_ANIM_LEN, 0x02); W(O_ANIM_PAIR, 0); W(O_ANIM_TIMER, 0xFF);
                if (en_trace()) fprintf(stderr, "[machine] black: Mega Man falls\n");
            }
        } else if (o->aux == D_FALL) {
            park_player();
            int y = R(O_Y);
            if (y < 0xE0) W(O_Y, y + 2);
            else { W(O_FLAGS, R(O_FLAGS) | 1); o->aux = D_GONE; --o->timer; }   /* (MM2 counts this frame) */
        } else {
            park_player();
            W(O_FLAGS, R(O_FLAGS) | 1);
            if (--o->timer <= 0) {
                W(0x0642, 0);
                W(0xF0, 1);                                   /* stage clear, no teleport: CD84 chains */
                o->fate = 2;
                if (en_trace()) fprintf(stderr, "[machine] Wily 5 ends\n");
                return;
            }
        }
        break;
    }
    if (m[SR_SHOW] == SHOW_72 && !o->hidden) en_loop_all(o);
    if (o->phase >= P_DRAW) ask_layer(o->stage);
}

/* ---- the others ------------------------------------------------------------ */
/* $B1 / $B2: the boss sprite $73 / $74 where the machine (slot 8) is */
static void ai_look(Obj *o)
{
    int want = o->kd->type == B2W_M_FORM2 ? SHOW_73 : SHOW_74;
    if (!sr()[SR_FIGHT] || sr()[SR_SHOW] != want) { o->fate = 2; return; }
    o->x = en_get_x(8); o->y = en_get_y(8);
    /* MM6's object loop runs the slots descending: slot 8 moves after this one, so the saucer
     * takes the step slot 8 is about to take (rise()), as MM2 draws it at the boss's new y */
    if (o->kd->type == B2W_M_SAUCER && R(O_PHASE + 8) == P_DEATH && R(O_AUX + 8) == D_RISE) {
        if (px(o->y) > 0) o->y -= 0x80;
        if (px(o->y) <= 0) { o->fate = 2; return; }
    }
    o->right = 0; o->cls = 0; o->hidden = 0;
    en_loop_all(o);
}
/* $B0: MM2's hidden $56, contact 10, every shot deflected; it moves with the art */
static void ai_body(Obj *o)
{
    if (sr()[SR_FIGHT] != 1) { o->fate = 2; return; }
    o->x = (int32_t)(b2w_cam_x() + 0xB0 + dx_now()) << 8; o->y = 0x90 << 8;   /* (MM6's largest box, 64 x 64, 16 px lower: it reaches the floor as MM2's 112 px tall range) */
    o->hidden = 1; o->right = 0;
    o->cls = (uint8_t)(0x60 | 10);
    o->hitbox = (uint8_t)en_hitbox(64, 96);
    W(O_INBOX + o->slot, 0);
}
/* $6B: form 1 (phase 0) rises back at + 0.25 px/f per frame; once the machine is in phase 4 or
 * later it bounces off the floor; phase 1 = MM2's gravity flag */
static void ai_ball(Obj *o)
{
    /* (the boss beaten: MM2's boss_state_flag, set by boss_defeated_sequence, turns off every
     * enemy's contact damage in check_player_collision; the balls keep bouncing) */
    o->cls = sr()[SR_FIGHT] == 2 ? 0 : (uint8_t)(0xD0 | contact(o));
    if (!sr()[SR_LATE]) o->vy -= 0x40;
    else {
        int below = o->vy > 0, yy = px(o->y) + (below ? 8 : -8);
        if (en_solid(en_tile(o->stage, px(o->x) + 7, yy)) || en_solid(en_tile(o->stage, px(o->x) - 7, yy))) o->vy = -0x478;
    }
    o->y += o->vy;
    if (o->phase & 1) en_gravity(o);
    o->x += o->vx;
    if (px(o->y) >= 0xF0 || px(o->y) < 0) o->fate = 2;
    en_loop_all(o);
}
/* $6C: harmless, flies left */
static void ai_shot(Obj *o)
{
    o->cls = 0;
    en_move_free(o);
    en_loop_all(o);
}

AiFn b2w_machine_ai(uint8_t type)
{
    switch (type) {
    case B2W_MACHINE: return ai_machine;
    case B2W_M_FORM2: case B2W_M_SAUCER: return ai_look;
    case B2W_M_BODY: return ai_body;
    case BALL: return ai_ball;
    case SHOT: return ai_shot;
    default: return NULL;
    }
}
