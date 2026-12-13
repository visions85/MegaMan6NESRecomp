/* [D3] Mega Man 3's Doc Robots: lookup, intro, morph, hits, exits, CHR / palette, Flash's time
 * stop and Air's wind (see mm6_boss3d.h).
 *
 * MM3 (bank $1D main_doc_robot_intro, MM3_ENDGAME_BOSSES.md 2.0):
 *   - the Doc is a spawn-list entry (anim $01, no hitbox); its first frame is init_boss_wait (player
 *     state $09, bar at 0, boss music $0C), the mini figure (routine $61: x = the Doc's, y $10, 0.5
 *     px/f down until it reaches the Doc's y; anim doc_robot_intro_sprite_anim[i], 1D:$B7F3), sprite
 *     CHR $ED = doc_robot_intro_chr_bank[i] (1D:$B803) and SP3 = $0F,$0F + the pair at 1D:$B80B + 2i;
 *     the body is held on anim $01's first frame (ent_anim_frame = 0 each frame);
 *   - while the figure lives the bar is held at 0; then player_boss_wait fills it (+1 every 4th
 *     frame, b3w_fill_bar) and when it is full the Doc morphs: routine $B7FB[i], hitbox $CA, hp 28,
 *     xvel $B84B/$B843[i], reset_gravity, $ED = $B81B[i], SP3 = 1D:$B823 + 4i; the player is free;
 *   - hits: check_weapon_hit with the routine's bank $0A rows, 28-frame window (b3w_hits);
 *   - death: MM3's boss death (b3w_boss_death: every slot a piece $5B, the player in state $0C). The
 *     first Doc (camera screen < $18): the frame after the last piece the player is free and the
 *     stage music plays again (no jingle, no weapon); the second: MUSIC_VICTORY $38, 254 frames,
 *     the teleport, and the stage is beaten ($F0 = 1: mm6_wily3.c).
 * Mod choices: the CHR swaps are uploads into sprite tiles $A0-$FF (the Doc kinds' tiles are MM3's
 * own tile numbers: mm6_enemies3x.c), checked every frame against the PPU (cheap; restores them
 * after a room reload). QA: MM6_DOC3_HP=n gives a Doc n hp at the morph. MM3 shows no boss intro screen before a Doc stage (bank $18
 * robot_master_intro jumps to stage_loading_entry for stages >= $08): MM6's (3C:80C5) is skipped. */
#include "mm6_boss3d.h"
#include "mm6_enemies.h"
#include "cyc_ring.h"
#include "mm6_enemies3x.h"
#include "mm6_music.h"
#include "cyc_core.h"
#include "mod_function_hooks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint8_t *d3_sr(void) { return en_stage_ram(); }
static int doc_index(const Obj *o) { return (o->kd->type - 0x68) & 7; }
static int routine_of(int i) { return b3w_rd(0x1D, 0xB7FBu + (unsigned)i); }
static int s_on;   /* hooks enabled (not game state) */
static uint8_t s_qa_hb[0x18];   /* QA trace only (MM6_B3W_TRACE): each slot's last MM3 hitbox byte */

/* ---- MM3 entity primitives --------------------------------------------------------------- */
static unsigned seq_ptr(int id)
{
    unsigned i = (unsigned)id & 0x7F;
    return b3w_rd(0x15, 0x8000u + i) | (unsigned)b3w_rd(0x15, 0x8080u + i) << 8;
}
void d3_anim(int id) { uint8_t *sr = d3_sr(); sr[D3_SR_AID] = (uint8_t)id; sr[D3_SR_AST] = 0; sr[D3_SR_ATK] = 0; }
int d3_anim_looped(void) { return !(d3_sr()[D3_SR_AST] | d3_sr()[D3_SR_ATK]); }
void d3_anim_force(void) { d3_sr()[D3_SR_AST] = 1; d3_sr()[D3_SR_ATK] = 0; }
/* the renderer's tick (fixed sprites.asm): after the AI, before drawing */
static void anim_tick(void)
{
    uint8_t *sr = d3_sr();
    unsigned p = seq_ptr(sr[D3_SR_AID]);
    if (p < 0x8000 || p >= 0xA000) return;
    uint8_t old = sr[D3_SR_ATK];
    sr[D3_SR_ATK] = (uint8_t)(old + 1);
    if (old != b3w_rd(0x15, p + 1)) return;
    sr[D3_SR_ATK] = 0;
    uint8_t st = sr[D3_SR_AST];
    sr[D3_SR_AST] = (uint8_t)(st + 1);
    if (st == b3w_rd(0x15, p)) sr[D3_SR_AST] = 0;
}
int d3_face(void) { return d3_sr()[D3_SR_FACE]; }
void d3_set_face(int f) { d3_sr()[D3_SR_FACE] = (uint8_t)f; }
void d3_face_player(Obj *o)
{
    int x, y; en_player_pos(&x, &y);
    d3_set_face(px(o->x) >= x ? D3_FACE_L : D3_FACE_R);
}
void d3_hflip(Obj *o) { o->right = d3_face() & D3_FACE_R; }
int d3_move_facing(Obj *o, int collide)
{
    int right = d3_face() & D3_FACE_R;
    if (collide) return b3w_move_x(o, right, o->vx, right ? 0x20 : 0x21);
    o->x += right ? o->vx : -o->vx;
    return 0;
}
int d3_xdist(const Obj *o, int *right)
{
    int x, y; en_player_pos(&x, &y);
    int d = x - px(o->x);
    if (right) *right = d >= 0;
    return abs(d) & 0xFF;
}
int d3_ydist(const Obj *o, int *below)
{
    int x, y; en_player_pos(&x, &y);
    int d = (y & 0xFF) - (px(o->y) & 0xFF);
    if (below) *below = d >= 0;
    return abs(d) & 0xFF;
}
uint16_t d3_div16(uint8_t hi, uint8_t lo, uint16_t d)
{
    if (!(hi | lo | d)) return 0;
    unsigned q = 0, n0 = lo, n1 = hi, r7 = 0;
    for (int i = 0; i < 16; ++i) {
        unsigned c = q >> 7; q = (q << 1) & 0xFF;
        unsigned c2 = n0 >> 7; n0 = ((n0 << 1) | c) & 0xFF;
        unsigned c3 = n1 >> 7; n1 = ((n1 << 1) | c2) & 0xFF;
        r7 = ((r7 << 1) | c3) & 0xFF;
        int lo2 = (int)n1 - (int)(d & 0xFF), hi2 = (int)r7 - (int)(d >> 8) - (lo2 < 0);
        if (hi2 >= 0) { n1 = (unsigned)lo2 & 0xFF; r7 = (unsigned)hi2; q |= 1; }
    }
    return (uint16_t)(n0 << 8 | q);
}
uint8_t d3_div8(uint8_t n, uint8_t d, uint8_t *rem)
{
    unsigned q = 0, a = n, r = 0;
    if (n | d)
        for (int i = 0; i < 8; ++i) {
            unsigned c = q >> 7; q = (q << 1) & 0xFF;
            unsigned c2 = a >> 7; a = ((a << 1) | c) & 0xFF;
            r = ((r << 1) | c2) & 0xFF;
            if (r >= d) { r -= d; q++; }
        }
    if (rem) *rem = (uint8_t)r;
    return (uint8_t)q;
}
int d3_homing(Obj *o, int speed, int tx, int ty)
{
    int dxw = tx - px(o->x), ax = abs(dxw) & 0xFF, ay = ((ty & 0xFF) - (px(o->y) & 0xFF));
    int right = dxw >= 0, below = ay >= 0;
    ay = abs(ay) & 0xFF;
    int vx, vy;
    if (ay >= ax) { vy = speed; vx = d3_div16((uint8_t)ax, 0, d3_div16((uint8_t)ay, 0, (uint16_t)speed)); }
    else { vx = speed; vy = d3_div16((uint8_t)ay, 0, d3_div16((uint8_t)ax, 0, (uint16_t)speed)); }
    o->vx = right ? vx : -vx;
    o->vy = below ? vy : -vy;
    return (right ? 1 : 2) | (below ? 4 : 8);
}
void d3_box(Obj *o, uint8_t hb, int routine)
{
    unsigned shape = hb & 0x1F;
    int w = b3w_rd(0, 0xFC23u + shape), h = b3w_rd(0, 0xFC03u + shape), c = b3w_row(B3W_T_CONTACT, routine);
    if (c > 15) c = 15;
    if (!(hb & 0x80)) c = 0;
    o->hitbox = (uint8_t)en_hitbox(2 * w, 2 * h);
    if (o->slot >= 0 && o->slot < 0x18) s_qa_hb[o->slot] = hb;
    o->cls = (uint8_t)((hb & 0x40) ? 0x10 | c : (hb & 0x20) ? 0x60 | c : c ? 0xD0 | c : 0);
}
static int body_alive(void)
{
    uint8_t ph = R(O_PHASE + 8);
    return R(O_TYPE + 8) && R(O_BANK + 8) == 0x39 && (ph == 1 || (ph & 0xC0) == 0x40);
}
int d3_child(Obj *o, int role, int x, int y)
{
    int f = LAST_SLOT;                                            /* the slot en_spawn takes (highest free, as MM3's */
    while (f >= FIRST_SLOT && R(O_TYPE + f)) --f;                 /* find_enemy_freeslot_y from $1F) */
    uint8_t xs = f >= FIRST_SLOT ? R(O_XSUB + f) : 0, ys = f >= FIRST_SLOT ? R(O_YSUB + f) : 0;
    int s = en_spawn(o->stage, o->kd->type, x, y, o->right);
    if (s >= 0) {
        W(O_PHASE + s, D3_CHILD | role);
        if (role != R_FIGURE) { W(O_XSUB + s, xs); W(O_YSUB + s, ys); }   /* MM3's spawns keep the slot's old sub-pixels */
    }
    if (s >= 0 && role != R_FIGURE && b3w_tracing()) {           /* QA: MM3 shows a new object where it spawned */
        static const uint8_t k_hb[] = {[R_FLASH_SHOT] = 0x8B, [R_WOOD_SHIELD] = 0xAD, [R_WOOD_UP] = 0x8B, [R_WOOD_FALL] = 0x8B,
            [R_CRASH_BOMB] = 0x80, [R_METAL_BLADE] = 0x80, [R_HEAT_FIRE] = 0x80, [R_BUBBLE_LEAD] = 0x80, [R_BUBBLE_PELLET] = 0x80,
            [R_QUICK_BOOM] = 0x80, [R_AIR_TORNADO] = 0xA0};
        Obj c = *o;
        c.slot = s; c.x = (int32_t)x << 8; c.y = (int32_t)y << 8; c.fate = 0; c.hidden = 0; c.timer = 0; c.aux = role == R_QUICK_BOOM ? 0x25 : 0;
        b3w_trace(&c, mm6_boss3d_routine(s), 0x80, 0, 0, 0, c.aux, 0, 0, role < (int)sizeof k_hb ? k_hb[role] : 0, 0);
    }
    return s;
}
int d3_entry_carry(const Obj *o)
{
    (void)o;
    uint8_t r = d3_sr()[D3_SR_RUNC];
    return r == 0x81;
}
static void note_run(const Obj *o)                                /* a child's run, for d3_entry_carry */
{
    uint8_t *m = d3_sr();
    if (doc_index(o) == D3_FLASH || m[D3_SR_RUNC]) return;      /* (only the first child run counts) */
    if ((o->phase & 0x0F) == R_HEAT_FIRE && (o->phase & 0x20)) return;   /* (gone in MM3: heat_fire FLAG2) */
    int rt = mm6_boss3d_routine(o->slot);
    m[D3_SR_RUNC] = rt >= 0xA0 && rt < 0xE0 ? 0x81 : 0x80;
}
int d3_children(const Obj *o, int role)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + 8) && R(O_BANK + s) == 0x39 && (R(O_PHASE + s) & 0x8F) == (D3_CHILD | role)) ++n;
    return n;
}

/* ---- Flash's time stop: the player parked at MM6's idle loop 39:8003 (as mm6_boss_flash.c) ----- */
static int parked(void) { return R(O_BANK) == 0x39 && R(O_CONT_HI) == 0x80 && R(O_CONT_LO) == 0x03; }
void d3_freeze(int on)
{
    uint8_t *sr = d3_sr();
    if (on) {
        if (!sr[D3_SR_STARS]) { sr[D3_SR_STARS] = 1; sr[D3_SR_STAR_T] = 30; sr[D3_SR_STAR_N] = 0; }
        if (parked() || (int8_t)R(O_HP) <= 0 || !R(O_TYPE)) return;
        sr[D3_SR_PARK_B] = R(O_BANK); sr[D3_SR_PARK_H] = R(O_CONT_HI); sr[D3_SR_PARK_L] = R(O_CONT_LO);
        W(O_BANK, 0x39); W(O_CONT_HI, 0x80); W(O_CONT_LO, 0x03);
        if (en_trace()) fprintf(stderr, "[boss3d] time stop: player parked\n");
        return;
    }
    if (sr[D3_SR_STARS] && parked() && sr[D3_SR_PARK_B]) {
        W(O_BANK, sr[D3_SR_PARK_B]); W(O_CONT_HI, sr[D3_SR_PARK_H]); W(O_CONT_LO, sr[D3_SR_PARK_L]);
    }
    if (sr[D3_SR_STARS] && en_trace()) fprintf(stderr, "[boss3d] time stop over\n");
    sr[D3_SR_STARS] = 0; sr[D3_SR_PARK_B] = 0;
}
int d3_frozen(void) { return d3_sr()[D3_SR_STARS] && parked(); }

/* ---- CHR and SP3 ---------------------------------------------------------------------------- */
static void show_chr(int ec, int ed)
{
    const uint8_t *m = en_mm3();
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    if (!m || !chr || len < 0x2000) return;
    for (int t = 0xA0; t <= 0xFF; ++t) {
        const uint8_t *src = m + 0x40000u + (unsigned)(t < 0xC0 ? ec : ed) * 0x400u + (unsigned)(t & 0x3F) * 16u;
        unsigned at = 0x1000u + (unsigned)t * 16u;
        if (memcmp(chr + at, src, 16))
            for (int b = 0; b < 16; ++b) cyc_mod_chr_poke((uint16_t)(at + b), src[b]);
    }
}
static void show_sp3(uint8_t c1, uint8_t c2, uint8_t c3)
{
    if (R(0x037D) == c1 && R(0x037E) == c2 && R(0x037F) == c3) return;
    W(0x037D, c1); W(0x037E, c2); W(0x037F, c3); W(0x46, 1);
}
static void show_look(int i, int fight)
{
    if (fight) {
        show_chr(0x20, b3w_rd(0x1D, 0xB81Bu + (unsigned)i));
        unsigned p = 0xB823u + 4u * (unsigned)i;
        show_sp3(b3w_rd(0x1D, p + 1), b3w_rd(0x1D, p + 2), b3w_rd(0x1D, p + 3));
    } else {
        show_chr(0x20, b3w_rd(0x1D, 0xB803u + (unsigned)i));
        show_sp3(0x0F, b3w_rd(0x1D, 0xB80Bu + 2u * (unsigned)i), b3w_rd(0x1D, 0xB80Cu + 2u * (unsigned)i));
    }
}
static void room_sp3(int k)
{
    const Mm2Stage *g = mm6_en3x_stage(k);
    int page = R(0x57);
    for (unsigned r = 0; r < g->nrooms; ++r) {
        const Mm2Room *rm = mm6_en3x_room(k, r);
        if (page >= rm->first && page <= rm->last) { show_sp3(rm->pal[1][0], rm->pal[1][1], rm->pal[1][2]); return; }
    }
}

/* ---- the body ------------------------------------------------------------------------------- */
static const D3Fight k_fight[8] = {d3_flash, d3_bubble, d3_quick, d3_wood, d3_crash, d3_air, d3_metal, d3_heat};

static void intro_start(Obj *o, int i)
{
    uint8_t *sr = d3_sr();
    memset(sr, 0, EN_STAGE_RAM);
    sr[D3_SR_ST] = 1;
    d3_face_player(o);                                            /* (the spawn's face_player) */
    o->slot = b3w_to_slot8(o->slot);
    b3w_start_bar(o);
    SOUND(0x0C);                                                  /* init_boss_wait: music $0C */
    int s = d3_child(o, R_FIGURE, px(o->x), 0x10);
    if (s >= 0) { W(O_AUX + s, (uint8_t)px(o->y)); W(O_TIMER + s, 0); }
    d3_anim(0x01);
    o->phase = 1; o->timer = 0; o->vx = 0; o->vy = 0;
    if (en_trace()) fprintf(stderr, "[boss3d] Doc %d ($%02X): intro, figure slot %d\n", i, o->kd->type, s);
}
static void morph(Obj *o, int i)
{
    uint8_t *sr = d3_sr();
    o->phase = 0x40;                                              /* status $C0: the routine's state 0 */
    o->hp = 0x1B; o->timer = 0;
    o->vx = b3w_rd(0x1D, 0xB84Bu + (unsigned)i) << 8 | b3w_rd(0x1D, 0xB843u + (unsigned)i);
    o->vy = 0x55;                                                 /* reset_gravity */
    sr[D3_SR_ST] = 2;
    d3_box(o, 0xCA, routine_of(i));                               /* (MM3: hitbox $CA from this frame) */
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)                 /* spawns keep a slot's old sub-pixels (d3_child): */
        if (!R(O_TYPE + s)) { W(O_XSUB + s, 0); W(O_YSUB + s, 0); }   /* none at the start (as MM3 shows) */
    const char *qa = getenv("MM6_DOC3_HP");                       /* QA: a short fight */
    if (qa && *qa) o->hp = atoi(qa) - 1;
    b3w_lock_input(0);
    if (en_trace()) fprintf(stderr, "[boss3d] frame %u Doc %d: morph, routine $%02X\n", (unsigned)cyc_ring_frame, i, routine_of(i));
}
static void die(Obj *o, int i)
{
    uint8_t *sr = d3_sr();
    d3_freeze(0);                                                 /* (before: bytes 12-14 become the death's) */
    sr[D3_SR_WIND] = 0;
    int second = o->kd->type == mm6_en3x_stage_boss(o->stage);
    sr[D3_SR_ST] = second ? 4 : 3;
    b3w_boss_death(o, 0x5B);                                      /* MM3's boss death (boss_active set: $5B) */
    if (en_trace()) fprintf(stderr, "[boss3d] Doc %d defeated (%s)\n", i, second ? "second: stage clear" : "first: stage goes on");
}
/* the first Doc (camera screen < $18): when the pieces are gone, player_victory skips the music and
 * teleport_start_phase_check sends the player back to state 0 with the stage music. The frame after
 * the last piece (b3w_boss_death's D_WAIT, en_stage_ram() bytes 12-14) is that frame. */
static int first_doc_over(Obj *o)
{
    uint8_t *sr = d3_sr();
    if (o->slot != 8 || sr[D3_SR_ST] != 3 || sr[12] != 2) return 0;
    int k = mm6_crossover_current();
    sr[12] = sr[13] = sr[14] = 0;
    b3w_lock_input(0);
    W(0x0642, 0);
    mm6_music_mm3(b3w_rd(0, 0xCD0Cu + (unsigned)mm6x_mm3_stage(k)));   /* the stage music again */
    room_sp3(k);
    sr[D3_SR_ST] = 0;
    o->fate = 2;
    if (en_trace()) fprintf(stderr, "[boss3d] frame %u first Doc: stage continues\n", (unsigned)cyc_ring_frame);
    return 1;
}
static void body(Obj *o)
{
    int i = doc_index(o), rt = routine_of(i);
    uint8_t *sr = d3_sr();
    if (o->phase == 0) intro_start(o, i);
    if (o->phase == 1) {                                          /* main_doc_robot_intro state 1 */
        b3w_lock_input(1);
        W(O_INBOX + o->slot, 0);
        o->cls = 0; o->hitbox = (uint8_t)en_hitbox(8, 8);
        show_look(i, 0);
        sr[D3_SR_ATK] = 0;
        if (!d3_children(o, R_FIGURE) && b3w_fill_bar(o)) { morph(o, i); show_look(i, 1); }
    } else {
        uint8_t v = R(O_INBOX + o->slot);
        int touched = v && v != 0x20 && v != 0x30 && v != 0x40;
        int r = b3w_hits(o, rt, B3W_DOC0 + i);
        if (r == B3W_KILLED) { die(o, i); return; }
        show_look(i, 1);
        d3_box(o, 0xCA, rt);
        k_fight[i](o, touched);
        if (o->fate) return;
    }
    anim_tick();
    en_anim_hold(o, sr[D3_SR_AID], sr[D3_SR_AST]);
}

/* ---- children ------------------------------------------------------------------------------- */
static void figure(Obj *o)
{
    int i = doc_index(o);
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    o->y += 0x80;                                                 /* main_shutter_descend: $00.80 */
    if (px(o->y) == o->aux) { o->fate = 2; return; }
    en_anim(o, b3w_rd(0x1D, 0xB7F3u + (unsigned)i), o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
}
/* QA (MM6_B3W_TRACE=1): one MM3-shaped line per Doc object for tools/crossover/mm3/m3cmp.py. Body: MM3's
 * ent_timer / var1-3 / anim id and state; children: position, routine, hitbox (their timers differ) */
static void trace(const Obj *o)
{
    if (!b3w_tracing() || o->fate || ((o->phase & D3_CHILD) && o->hidden)) return;
    uint8_t *sr = d3_sr();
    int rt = mm6_boss3d_routine(o->slot), hb = o->slot < 0x18 ? s_qa_hb[o->slot] : 0;
    if (!(o->phase & D3_CHILD)) rt = o->phase <= 1 ? 0x61 : routine_of(doc_index(o));   /* (RAM is written after the AI) */
    else if (px(o->x) >> 8 != px(en_get_x(FIRST_SLOT)) >> 8) return;   /* off the Doc's screen: MM3 has deactivated it */
    if (!(o->phase & D3_CHILD))
        b3w_trace(o, rt, 0xC0 | (o->phase & 0x0F), sr[D3_SR_AID], sr[D3_SR_AST], o->timer, sr[D3_SR_V1], sr[D3_SR_V2], sr[D3_SR_V3],
                  o->phase == 1 ? 0 : hb, d3_face());
    else {
        Obj c = *o;
        if (px(c.y) < 0) c.y -= 0x1000;                            /* (MM3's y above the screen: wrapped by $10) */
        b3w_trace(&c, rt, 0x80, 0, 0, o->timer, o->aux, 0, 0, hb, (o->phase & 0x40) ? 1 : 2);
    }
}
static void ai(Obj *o)
{
    if (d3_sr()[D3_SR_ST] >= 3) {                                 /* MM3's boss death (b3w_boss_death) */
        if (first_doc_over(o)) return;
        if (b3w_dying(o)) return;
    }
    if (!(o->phase & D3_CHILD)) {
        if (o->slot != 8 && o->phase) { o->fate = 2; return; }    /* (a stray copy) */
        body(o);
        if (doc_index(o) != D3_FLASH) d3_sr()[D3_SR_RUNC] = 0;   /* (the body runs after its children) */
        trace(o);
        return;
    }
    if (!body_alive()) { o->fate = 2; return; }                    /* the body is gone (death, restart) */
    if ((o->phase & 0x0F) == R_FIGURE) { figure(o); trace(o); return; }
    note_run(o);
    int i = doc_index(o);
    if (i == D3_FLASH || i == D3_WOOD || i == D3_CRASH || i == D3_METAL) d3_child_a(o);
    else d3_child_b(o);
    if (!o->fate) {                                               /* MM3's renderer (process_entity_display, child */
        int y = px(o->y);                                          /* flags $90): gone off its x screen or below $F0; */
        if ((px(o->x) >> 8) != (px(en_get_x(FIRST_SLOT)) >> 8) || y >= 0xF0) o->fate = 2;   /* above: kept, undrawn */
    }
    if (o->fate == 2) { W(O_XSUB + o->slot, (uint8_t)o->x); W(O_YSUB + o->slot, (uint8_t)o->y); }   /* what MM3's slot keeps */
    trace(o);
}

AiFn mm6_boss3d(uint8_t type) { return type >= 0x68 && type <= 0x6F ? ai : NULL; }

int mm6_boss3d_anims(int type, uint8_t *ids, int cap)
{
    static const uint8_t k_body[] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x1C, 0x1D};
    static const uint8_t k_extra[8][4] = {
        {0x58},                 /* Flash: shot */
        {0x11, 0x58},           /* Bubble: Bubble Lead, pellet */
        {0x0F},                 /* Quick: boomerang */
        {0x12, 0x1B},           /* Wood: leaf, Leaf Shield */
        {0x0B, 0x0C, 0x0D},     /* Crash: bomb, blast */
        {0x10},                 /* Air: tornado */
        {0x0E},                 /* Metal: blade */
        {0x08, 0x09, 0x0A},     /* Heat: dash, fire */
    };
    /* + $5B, the death pieces (bank $1A: mm6_enemies3x.c; its tile $CD from the Doc's own CHR, as MM3) */
    if (type < 0x68 || type > 0x6F || !en_mm3()) return 0;
    int i = type - 0x68, n = 0;
    for (unsigned a = 0; a < sizeof k_body && n < cap; ++a) ids[n++] = k_body[a];
    if (n < cap) ids[n++] = b3w_rd(0x1D, 0xB7F3u + (unsigned)i);   /* the intro figure */
    for (int a = 0; a < 4 && k_extra[i][a] && n < cap; ++a) ids[n++] = k_extra[i][a];
    if (n < cap) ids[n++] = 0x5B;
    return n;
}

/* ---- once a frame on a Doc stage ------------------------------------------------------------ */
void mm6_boss3d_frame(int k)
{
    if (!mm6x_is_doc3(k) || cyc_mod_isolated()) return;
    uint8_t *sr = d3_sr();
    if ((sr[D3_SR_ST] == 1 || sr[D3_SR_ST] == 2) && !body_alive()) {   /* the player died: back to nothing */
        d3_freeze(0); sr[D3_SR_ST] = 0; sr[D3_SR_WIND] = 0;
    }
    mm6_boss3d_door_frame(k);                                     /* MM3's shutters (mm6_boss3d_door.c) */
    if (sr[D3_SR_ST] <= 2 && sr[D3_SR_WIND] && R(O_TYPE) && (int8_t)R(O_HP) > 0) {   /* Air: the prelude's platform push ($36-$38) */
        int d = sr[D3_SR_WSPD] << 4;
        en_push_player(k, sr[D3_SR_WIND] & 1 ? d : -d);
    }
    if (sr[D3_SR_ST] <= 2 && sr[D3_SR_STARS]) {
        if (!parked() && sr[D3_SR_PARK_B]) d3_freeze(0);          /* hurt, dead, restarted: the freeze is over */
        else if (--sr[D3_SR_STAR_T] == 0) { sr[D3_SR_STAR_T] = 30; sr[D3_SR_STAR_N] = (uint8_t)((sr[D3_SR_STAR_N] + 1) % 3); }
    }
}

/* the MM3 routine a Doc object in slot runs now (weapons' deflect test: mm6_boss3w_routine) */
int mm6_boss3d_routine(int slot)
{
    int t = mm6_enemies_mm3_kind_type(slot);
    uint8_t ph = R(O_PHASE + slot);
    if (t < 0x68 || t > 0x6F || R(O_BANK + slot) != 0x39) return -1;
    if (!(ph & D3_CHILD)) return ph <= 1 ? 0x61 : routine_of(t - 0x68);
    static const uint8_t k_rt[] = {[R_FIGURE] = 0x61, [R_FLASH_SHOT] = 0xA4, [R_WOOD_SHIELD] = 0xA9, [R_WOOD_UP] = 0xA5,
        [R_WOOD_FALL] = 0xA6, [R_CRASH_BOMB] = 0xA7, [R_METAL_BLADE] = 0xA8, [R_HEAT_FIRE] = 0xB4,
        [R_BUBBLE_LEAD] = 0xB5, [R_BUBBLE_PELLET] = 0x41, [R_QUICK_BOOM] = 0xB6, [R_AIR_TORNADO] = 0xB7};
    int role = ph & 0x0F;
    if (role == R_WOOD_SHIELD && R(O_TIMER + slot)) return 0x3C;   /* released */
    return role < (int)sizeof k_rt && k_rt[role] ? k_rt[role] : -1;
}

/* ---- hooks ---------------------------------------------------------------------------------- */
/* 3F:E1E1, the sprite pass ($8C = OAM index): Flash's 27 stars first (MM3 keeps OAM 0-26 for them) */
static int on_sprites(uint16_t addr)
{
    (void)addr;
    int k = mm6_crossover_current();
    if (!s_on || cyc_mod_isolated() || !mm6x_is_doc3(k) || !d3_sr()[D3_SR_STARS]) return 0;
    int n = d3_sr()[D3_SR_STAR_N];
    for (unsigned e = 0; e < 27; ++e) {
        unsigned a = 0xA1E4u + 4u * e;
        int i = R(0x8C);
        if (i >= 0xFC) break;
        uint8_t t = b3w_rd(4, a + 1);
        t = (uint8_t)(0xF7 + (t - 0xF7 + n) % 3);
        W(0x0200 + i, b3w_rd(4, a)); W(0x0201 + i, t); W(0x0202 + i, b3w_rd(4, a + 2)); W(0x0203 + i, b3w_rd(4, a + 3));
        W(0x8C, i + 4);
    }
    return 0;
}
/* 3C:80C5, MM6's boss intro screen: none before a Doc stage (MM3 robot_master_intro, stages >= $08) */
static int on_boss_show(uint16_t addr)
{
    (void)addr;
    return s_on && !cyc_mod_isolated() && mm6x_is_doc3(mm6_crossover_current()) && R(0x51) == 0;   /* RTS */
}
static const char *const k_hooks[] = {"mm6.boss3d.sprites", "mm6.boss3d.boss-show"};
void mm6_boss3d_enable(int on)
{
    s_on = on;
    for (unsigned i = 0; i < sizeof k_hooks / sizeof k_hooks[0]; ++i) nes_mod_set_function_hook_enabled(k_hooks[i], on);
    mm6_boss3d_door_enable(on);
}
void mm6_boss3d_register(void)
{
    mm6_boss3d_door_register();
    nes_mod_register_function_entry_plugin("mm6.boss3d.sprites", 0xE1E1, on_sprites);
    nes_mod_register_function_entry_plugin("mm6.boss3d.boss-show", 0x80C5, on_boss_show);
}
