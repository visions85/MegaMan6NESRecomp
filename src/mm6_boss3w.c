/* [W3a] Mega Man 3's fortress bosses: the shared base (see mm6_boss3w.h).
 *
 * MM3 references (disassembly /home/david/code/mega-mega-man/mm3, bank $1C check_weapon_hit $8102,
 * fixed movement.asm / collision.asm, MM3_ENDGAME_BOSSES.md 1.4-1.6):
 *   - damage rows: bank $0A $A000 + $100 * table + routine (read from the ROM);
 *   - entity tile probes: check_tile_collision (walls: config $ECE1 -> [count-1, x, y0, dy...] at
 *     $ED07) and check_tile_horiz (floors: $EBE2 -> [count-1, y, x0, dx...] at $EC10), a point is
 *     solid when its MM3 collision type has bit 4 ($10 wall, $30 / $50 hazards, $70 breakable: the
 *     converter's T_WALL / T_SPIKE); the snaps use the low nibble of the probe's fixed coordinate;
 *   - entity gravity $00.55 a frame, terminal $F9.00, rest speed $FF.AB (reset_gravity). */
#include "mm6_boss3w.h"
#include "mm6_boss3d.h"
#include "mm6_boss2w.h"
#include "mm6_weapons.h"
#include "mm6_weak.h"
#include "cyc_core.h"
#include "mm6_music.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- MM3 data --------------------------------------------------------------- */
uint8_t b3w_rd(unsigned bank, unsigned addr)
{
    const uint8_t *m = en_mm3();
    if (!m) return 0;
    return addr >= 0xC000 ? m[0x3C000u + (addr - 0xC000u)] : m[(bank & 0x1Fu) * 0x2000u + (addr & 0x1FFFu)];
}
int b3w_row(int table, int routine)
{
    if (table < 0 || table > 9) return 0;
    return b3w_rd(0x0A, 0xA000u + 0x100u * (unsigned)table + ((unsigned)routine & 0xFFu));
}

/* ---- anims of the fortress kinds (mm6_enemies3x.c) --------------------------- */
typedef struct { uint8_t type, bank15, n, id[15]; } Anims;
static const Anims k_anims[] = {
    /* Kamegoro Maker $5E: maker $31 / $4F, turtle $5E $60 $62 $64, bomb $66, splash $67, deaths $59,
     * boss-death pieces $5B (also the Devil's; Holograph's $7A) */
    {0x5E, 1, 10, {0x31, 0x4F, 0x5E, 0x60, 0x62, 0x64, 0x66, 0x67, 0x59, 0x5B}},
    /* current spawner $5F: its own spawn anim (0 = read bank $00 $A300), currents $5C / $5D */
    {0x5F, 1, 3, {0x00, 0x5C, 0x5D}},
    /* Yellow Devil MK-II $81: eye $6F / $70, piece $71 -> $7E -> $7F, eye shot $58 */
    {0x81, 1, 7, {0x6F, 0x70, 0x71, 0x7E, 0x7F, 0x58, 0x5B}},
    /* Holograph $33 (no boss_active: bank $1A / $1B, Mega Man's look): beam $13, stand $04, shoot $05,
     * warp-out $01, shot $73 */
    {0x33, 0, 6, {0x13, 0x04, 0x05, 0x01, 0x73, 0x7A}},
    /* [W3b] Wily Machine 3 (mm6_boss3w_machine.c): controller $82 turret $6B + its children (ball $61,
     * bomb $58, pellet $59, explosion $5B, the Wily 5 scene's figure $6D / $6C / $6E); form-1 target
     * $83 $5F; feet $84 $6A; legs $85 / $86 / $88 / $89 $63; body part $87 $68 */
    {0x82, 1, 8, {0x6B, 0x61, 0x58, 0x59, 0x5B, 0x6D, 0x6C, 0x6E}},
    {0x83, 1, 1, {0x5F}}, {0x84, 1, 1, {0x6A}}, {0x85, 1, 1, {0x63}}, {0x86, 1, 1, {0x63}},
    {0x87, 1, 1, {0x68}}, {0x88, 1, 1, {0x63}}, {0x89, 1, 1, {0x63}},
    /* [W3b] Gamma (mm6_boss3w_gamma.c): $7A body $72, head $6B, shot $58, fist $77, explosions $5B / $7A,
     * Wily $6D / $6C, the Wily 6 scene's debris $7C / $79 / $78 / $7D / $7B; parts $79 $73, $7C $74,
     * $7D $75; the invisible boxes $7B / $7E / $7F / $80 (drawn never: $73's tiles, no extra) */
    {0x7A, 1, 13, {0x72, 0x6B, 0x58, 0x77, 0x5B, 0x7A, 0x6D, 0x6C, 0x7C, 0x79, 0x78, 0x7D, 0x7B}},
    {0x79, 1, 1, {0x73}}, {0x7C, 1, 1, {0x74}}, {0x7D, 1, 1, {0x75}},
    {0x7B, 1, 1, {0x73}}, {0x7E, 1, 1, {0x73}}, {0x7F, 1, 1, {0x73}}, {0x80, 1, 1, {0x73}},
    {0xD4, 0, 1, {0x2C}},                                         /* [W3a] Wily 1's appearing blocks (MM6_EN3X_BLOCKS) */
};
int mm6_boss3w_anims(int type, uint8_t *ids, int cap, int *bank15)
{
    for (unsigned i = 0; i < sizeof k_anims / sizeof k_anims[0]; ++i) {
        const Anims *a = &k_anims[i];
        if (a->type != type) continue;
        int n = 0;
        for (int j = 0; j < a->n && n < cap; ++j) ids[n++] = a->id[j] ? a->id[j] : b3w_rd(0x00, 0xA300u + (unsigned)type);
        if (bank15) *bank15 = a->bank15;
        return n;
    }
    return 0;
}

/* ---- hits --------------------------------------------------------------------- */
int b3w_window(int k) { return mm6x_is_doc3(k) || k == MM6X_WILY3_FIRST + 3 ? 28 : 0; }

/* the chart's themed damage: kept above the routine's buster entry and below its best MM3 entry */
int b3w_themed(int tb, uint8_t v)
{
    if (tb < 0 || !mm6_weak_mm3x_hit(tb, v)) return -1;
    return mm6_weak_mm3x_dmg(tb);
}

int b3w_shot_dmg(int routine, uint8_t v, int tb)
{
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return -1;
    int w = v >> 4, bb = b3w_row(B3W_T_BUSTER, routine);
    if (tb >= B3W_DOC0 && tb < B3W_KAMEGORO) bb = 1;   /* [D3] Docs = Robot Masters: crossover balance (1 a plain shot, HANDOFF) */
    if (v == 0x14) return 2 * bb;                                 /* MM6's power punch */
    if (w == 1) return bb * (v & 0x0F);                           /* buster x power (full charge 3) */
    int td = b3w_themed(tb, v);
    if (td >= 0) {                                                /* the chart's pick */
        int best = 0;
        for (int t = B3W_T_NEEDLE; t <= B3W_T_SHADOW; ++t) { int e = b3w_row(t, routine); if (e != B3W_FREEZE_DMG && e > best) best = e; }
        if (best > bb + 1 && td >= best) td = best - 1;
        if (td <= bb) td = bb + 1;
        return td;
    }
    if (w == 0xE) {
        int k = mm6_weapons_selected();
        if (k >= 9 && k <= 16) return b3w_row(B3W_T_NEEDLE + (k - 9), routine);   /* MM3 weapons: MM3's table */
        if (k == 6) return 0;                                     /* Time Stopper: no shot */
        return bb;                                                /* Rush, other games' weapons: the buster */
    }
    return (w == 0x9 || w == 0xC) ? 0 : bb;                       /* MM6: Plant Barrier / Centaur Flash 0 */
}

static int shielded(const Obj *o) { return (o->cls >> 4) == 6 || o->cls == CLS_DEFLECT; }
int b3w_hits(Obj *o, int routine, int tb)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    int win = b3w_window(o->stage);
    if (win) {
        uint8_t t = R(0x0640);
        if (t) { W(0x0640, t - 1); o->flash = (t & 2) != 0; return B3W_NONE; }
    }
    if (shielded(o)) return B3W_NONE;
    int d = b3w_shot_dmg(routine, v, tb);
    if (d < 0) return B3W_NONE;
    if (en_trace()) fprintf(stderr, "[boss3w] routine $%02X shot $%02X dmg %d hp %d\n", routine, v, d, o->hp);
    if (d == B3W_FREEZE_DMG) { SOUND(0x27); return B3W_FREEZE; }
    if (!d) { SOUND(0x27); return B3W_TINK; }
    SOUND(0x35);
    if (win) { W(0x0640, win); W(0x063F, 2); o->flash = 1; }
    o->hp -= d;
    if (o->hp < 0) { o->hp = -1; return B3W_KILLED; }
    return B3W_HURT;
}
int b3w_part_hits(Obj *o, int routine, int tb)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (shielded(o)) return B3W_NONE;
    int d = b3w_shot_dmg(routine, v, tb);
    if (d < 0) return B3W_NONE;
    if (en_trace()) fprintf(stderr, "[boss3w] part routine $%02X shot $%02X dmg %d hp %d\n", routine, v, d, o->hp);
    if (d == B3W_FREEZE_DMG) return B3W_FREEZE;
    if (!d) { SOUND(0x27); return B3W_TINK; }
    SOUND(0x35); o->flash = 1;
    o->hp -= d;
    if (o->hp <= 0) { o->hp = 0; return B3W_KILLED; }
    return B3W_HURT;
}

/* ---- the fight ------------------------------------------------------------------ */
int b3w_to_slot8(int s) { return b2w_to_slot8(s); }
static const uint16_t k_rng[4];
void b3w_start_bar(Obj *o) { W(0x0642, 1); o->hp = -1; }
/* MM3 player_boss_wait: +1 on frames with ($95 & 3) == 0 once the player stands (MM6's $F3 here),
 * sound on every tick but the first (MM3 $1C; MM6's own bar tick $31) */
int b3w_fill_bar(Obj *o)
{
    if (o->hp >= 0x1B) return 1;
    if (R(0x94) == 7) return 0;                                   /* in the air: MM3 waits for the landing */
    if (!(R(0xF3) & 3)) { ++o->hp; if (o->hp > 0) SOUND(0x31); }
    if (o->hp < 0x1B) return 0;
    const char *e = getenv("MM6_B3W_SEED");                       /* QA: MM3's $E4-$E7 on its bar-full frame */
    if (e && strlen(e) == 8) {
        for (int i = 0; i < 4; ++i) { char h[3] = {e[2 * i], e[2 * i + 1], 0}; W(k_rng[i], (uint8_t)strtoul(h, NULL, 16)); }
        if (b3w_tracing()) fprintf(stderr, "[b3w] seed %s\n", e);
        b3w_kamegoro_qa_sync();
    }
    return 1;
}
void b3w_lock_input(int on) { b2w_lock_input(on); }
void b3w_end_fight(Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)                  /* MM3 $82B8: slots $10-$1F become explosions */
        if (s != o->slot && R(O_TYPE + s)) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); }
    W(O_CONT_HI + SCROLL_SLOT, 0xF9); W(O_CONT_LO + SCROLL_SLOT, 0x5A);   /* MM6's boss-room ending */
    W(0x0640, 0);
    o->hp = -1;
    o->fate = 4;                                                  /* MM6's death rings at the boss */
    SOUND(0xF2);                                                  /* MM3: music stop $F2 */
    if (en_trace()) fprintf(stderr, "[boss3w] fight over: rings, then MM6's ending from 3F:F95A\n");
}

/* ---- a child's spawn frame -----------------------------------------------------------------
 * MM3 gives a child the highest free slot and runs its slots upwards, so a child made by an object
 * in a higher slot has been passed this frame: it first moves next frame (and is drawn where it was
 * made). MM6 runs its slots downwards: a child put below its parent would run at once. b3w_spawned
 * marks such a child (en_stage_ram() bytes 8-9: slot bits, byte 10: the frame counter $F3), and
 * b3w_new_child at the top of its AI skips that first run. */
enum { SR_NEW_LO = 8, SR_NEW_HI = 9, SR_NEW_F = 10 };
void b3w_spawned(const Obj *parent, int s)
{
    if (s < 0 || s >= parent->slot || s < FIRST_SLOT) return;
    uint8_t *m = en_stage_ram();
    if (m[SR_NEW_F] != R(0xF3)) { m[SR_NEW_LO] = m[SR_NEW_HI] = 0; m[SR_NEW_F] = R(0xF3); }
    int b = s - 8;
    m[SR_NEW_LO + (b >> 3)] |= (uint8_t)(1 << (b & 7));
}
int b3w_new_child(Obj *o)
{
    uint8_t *m = en_stage_ram();
    int b = o->slot - 8;
    if (b < 0 || m[SR_NEW_F] != R(0xF3) || !(m[SR_NEW_LO + (b >> 3)] & (1 << (b & 7)))) return 0;
    m[SR_NEW_LO + (b >> 3)] &= (uint8_t)~(1 << (b & 7));
    o->hidden = 1; W(O_INBOX + o->slot, 0);
    return 1;
}

/* ---- MM3's boss death (bank $1C check_weapon_hit_boss_death_sound + player_victory) ---------------
 * Kill frame: music stop $F2 + death sound $17; every enemy slot $1F..$10 becomes a piece (anim $5B
 * with boss_active set, else $7A; routine $10 main_velocity_mover: x / y + the fixed bank's
 * $D7E1/$D7F1/$D801/$D811 + slot velocities, gone when its y screen is no longer 0 or its x screen
 * not the camera's); the player goes to state $0C. Once no slot $10-$1F is active the player's code
 * starts MUSIC_VICTORY $38 the next frame with var1 = $FF (decremented that frame), and when var1
 * reaches 0 (254 frames later) teleports him out (teleport_start_phase_check).
 * Here: slot 8 stays as the controller (hidden), MM6's 13 free slots take 13 of the 16 pieces (the
 * outer ring $10-$17, then the inner ring's axes and three diagonals), and the teleport is MM6's
 * (slot 0 at 38:9208 / 923A; its rise sets $F0 = 1, mm6_wily3.c chains to the map). A piece keeps its
 * true position in its own fields (phase = x px, aux = y px, timer = y sub) and is drawn clamped to
 * MM6's object area, so MM6's off-screen cut (x < 4, y >= $F8) never ends it before MM3 would.
 * State: en_stage_ram() bytes 12-14 (12 state, 13 counter, 14 piece anim). */
enum { SR_DEATH = 12, SR_DCOUNT = 13, SR_DANIM = 14 };
enum { D_PIECES = 1, D_WAIT = 2, D_JINGLE = 3, D_DONE = 4 };
static const uint8_t k_piece_order[13] = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x1A, 0x1C, 0x1E, 0x19};
void b3w_boss_death(Obj *o, int anim)
{
    uint8_t *m = en_stage_ram();
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s)) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); }
    W(0x0640, 0);
    SOUND(0xF2);
    mm6_music_mm3_scene(0xF2); mm6_music_mm3_scene(0x17);
    m[SR_DEATH] = D_PIECES; m[SR_DCOUNT] = 0; m[SR_DANIM] = (uint8_t)anim;
    int x = px(o->x), y = px(o->y) & 0xFF;
    for (int i = 0; i < 13; ++i) {
        unsigned e = k_piece_order[i];
        int s = en_spawn(o->stage, o->kd->type, x, y, 0);
        if (s < 0) break;
        W(O_PHASE + s, (uint8_t)x); W(O_AUX + s, (uint8_t)y); W(O_TIMER + s, 0);
        W(O_XSUB + s, 0); W(O_YSUB + s, 0);
        W(O_VXSUB + s, b3w_rd(0x1E, 0xD7E1u + e)); W(O_VX + s, b3w_rd(0x1E, 0xD7F1u + e));
        W(O_VYSUB + s, b3w_rd(0x1E, 0xD801u + e)); W(O_VY + s, b3w_rd(0x1E, 0xD811u + e));
    }
    o->hp = -1; o->cls = 0; o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    if (en_trace()) fprintf(stderr, "[boss3w] frame %u boss death: MM3's pieces, then MM3's victory wait\n", (unsigned)cyc_ring_frame);
}
static void piece(Obj *o, const uint8_t *m)
{
    W(O_INBOX + o->slot, 0);
    o->cls = 0;
    int vx = (int16_t)o->vx, vy = (int16_t)o->vy;                /* MM3's speeds, kept as they are */
    int x = o->phase << 8 | (o->x & 0xFF), y = o->aux << 8 | (o->timer & 0xFF);
    x += vx; y += vy;                           /* (sign-extended into the screen byte) */
    if (x < 0 || x > 0xFFFF || y < 0 || y > 0xFFFF) { o->fate = 2; return; }
    o->phase = (uint8_t)(x >> 8); o->aux = (uint8_t)(y >> 8); o->timer = (uint8_t)y;
    int dx = x >> 8, dy = y >> 8, page = px(o->x) >> 8;
    int sx = dx < 4 ? 4 : dx, sy = dy > 0xF7 ? 0xF7 : dy;
    o->x = (int32_t)(page << 8 | sx) << 8 | (x & 0xFF);
    o->y = (int32_t)sy << 8;
    o->hidden = dy >= 0xF0;
    if (!o->hidden) b3w_anim_show(o, m[SR_DANIM], m[SR_DCOUNT]);
}
static int pieces_left(void)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) if (s != 8 && R(O_TYPE + s) && R(O_TYPE + s) == R(O_TYPE + 8)) return 1;
    return 0;
}
static void b3w_beam_out(void)                                    /* as mm6_boss3w_machine.c beam_out */
{
    int air = R(0x05C8) != 0 || R(0x05B1) != 0 || R(0x94) > 2;
    W(0x060D, 0); W(0x0624, 0);
    W(0x05DF, 0); W(0x05F6, 0); W(0x05B1, 0); W(0x05C8, 0);
    W(O_CONT_HI, 0x92); W(O_CONT_LO, air ? 0x08 : 0x3A);
}
int b3w_dying(Obj *o)
{
    uint8_t *m = en_stage_ram();
    if (!m[SR_DEATH] || R(O_TYPE + 8) != R(O_TYPE + o->slot)) return 0;
    if (o->slot != 8) { piece(o, m); return 1; }
    o->cls = 0; o->hidden = 1; o->hp = -1;
    W(O_INBOX + 8, 0);
    if (m[SR_DEATH] < D_DONE) b3w_lock_input(1);
    switch (m[SR_DEATH]) {
    case D_PIECES:
        m[SR_DCOUNT] = (uint8_t)(m[SR_DCOUNT] + 1);
        if (!pieces_left()) m[SR_DEATH] = D_WAIT;
        break;
    case D_WAIT:                                                  /* the next frame: $38, var1 $FF - 1 */
        mm6_music_mm3_scene(0x38); SOUND(0x13);
        m[SR_DEATH] = D_JINGLE; m[SR_DCOUNT] = 0xFE;
        if (en_trace()) fprintf(stderr, "[boss3w] frame %u victory music, 254 frames\n", (unsigned)cyc_ring_frame);
        break;
    case D_JINGLE:
        if (!--m[SR_DCOUNT]) {
            m[SR_DEATH] = D_DONE;
            W(0x0642, 0);
            b3w_lock_input(0);
            b3w_beam_out();
            if (en_trace()) fprintf(stderr, "[boss3w] frame %u teleport out\n", (unsigned)cyc_ring_frame);
        }
        break;
    default: break;
    }
    return 1;
}

/* ---- MM3 anims ---------------------------------------------------------------------- */
#include "mm6_enemies3x.h"
static const Mm2Anim *anim3(const Obj *o, int id)
{
    for (unsigned i = 0; i < o->kd->nanims; ++i) {
        const Mm2Anim *a = mm6_en3x_anim(o->kd->anim + i);
        if (a && a->id == id) return a;
    }
    return NULL;
}
int b3w_anim_frames(const Obj *o, int id) { const Mm2Anim *a = anim3(o, id); return a ? a->n : 0; }
int b3w_anim_dur(const Obj *o, int id)
{
    const Mm2Anim *a = anim3(o, id);
    const Mm2Frame *f = a ? mm6_en3x_frame(o->kd->frame + a->first) : NULL;
    return f && f->dur ? f->dur : 1;
}
int b3w_anim_state(const Obj *o, int id, int c)
{
    int n = b3w_anim_frames(o, id);
    return n ? (c / b3w_anim_dur(o, id)) % n : 0;
}
int b3w_anim_show(Obj *o, int id, int c)
{
    const Mm2Anim *a = anim3(o, id);
    if (!a || !a->n) { o->hidden = 1; return 1; }
    int i = ((c + 1) / b3w_anim_dur(o, id)) % a->n;
    const Mm2Frame *f = mm6_en3x_frame(o->kd->frame + a->first + (unsigned)i);
    if (!f || !f->n) { o->hidden = 1; return 0; }
    en_anim_hold(o, id, i);
    return 1;
}
int b3w_hitbox(int shape)
{
    shape &= 0x1F;
    return en_hitbox(2 * b3w_rd(0, 0xFC23u + (unsigned)shape), 2 * b3w_rd(0, 0xFC03u + (unsigned)shape));
}
int b3w_type_speed(int type)
{
    unsigned sid = b3w_rd(0, 0xA500u + ((unsigned)type & 0xFF));
    return b3w_rd(0, 0xA700u + sid) << 8 | b3w_rd(0, 0xA600u + sid);
}

/* ---- MM3 RNG ---------------------------------------------------------------------- */
static const uint16_t k_rng[4] = {EN_RNG4_E4, EN_RNG4_E5, EN_RNG4_E6, EN_RNG4_E7};
uint8_t b3w_rng(int i) { return R(k_rng[i & 3]); }
uint8_t b3w_rng_mix(int a, int b, int st) { return b3w_rng_adc(a, b, st, 0); }
uint8_t b3w_rng_adc(int a, int b, int st, int carry)
{
    uint8_t v = (uint8_t)(b3w_rng(a) + b3w_rng(b) + (carry ? 1 : 0));
    if (st >= 0) W(k_rng[st & 3], v);
    return v;
}
static void rng_step(void)                                        /* fixed shift_register_tick */
{
    uint8_t e[4];
    for (int i = 0; i < 4; ++i) e[i] = b3w_rng(i);
    if (!(e[0] | e[1] | e[2] | e[3])) e[0] = 0x88;                /* (MM3 seeds $E4 = $88 at power-on) */
    unsigned c = ((e[0] ^ e[1]) >> 1) & 1;
    for (int i = 0; i < 4; ++i) { unsigned n = e[i] & 1; e[i] = (uint8_t)(e[i] >> 1 | c << 7); c = n; }
    for (int i = 0; i < 4; ++i) W(k_rng[i], e[i]);
}

/* ---- MM3 entity movement ------------------------------------------------------------ */
static int solid3(int k, int x, int y) { int t = en_tile(k, x, y); return t == 1 || t == 15; }
int b3w_probe_wall(const Obj *o, int cfg, int *probe_x, int *probe_y)
{
    unsigned st = b3w_rd(0, 0xECE1u + (unsigned)cfg), n = b3w_rd(0, 0xED07u + st) + 1u;
    int x = px(o->x) + (int8_t)b3w_rd(0, 0xED08u + st), y = px(o->y) + (int8_t)b3w_rd(0, 0xED09u + st), hit = 0;
    if (y < 0) y = 0;
    if (y > 0xEF) y = 0xEF;
    for (unsigned i = 0; i < n; ++i) {
        if (i) y += (int8_t)b3w_rd(0, 0xED09u + st + i);
        int yy = y < 0 ? 0 : y > 0xEF ? 0xEF : y;
        hit |= solid3(o->stage, x, yy);
    }
    if (probe_x) *probe_x = x;
    if (probe_y) *probe_y = y;
    return hit;
}
int b3w_probe_floor(const Obj *o, int cfg, int *probe_x, int *probe_y)
{
    unsigned st = b3w_rd(0, 0xEBE2u + (unsigned)cfg), n = b3w_rd(0, 0xEC10u + st) + 1u;
    int y = px(o->y) + (int8_t)b3w_rd(0, 0xEC11u + st), x = px(o->x) + (int8_t)b3w_rd(0, 0xEC12u + st), hit = 0;
    if (probe_x) *probe_x = x;
    if (probe_y) *probe_y = y;
    if (y < 0 || y >= 0xF0) return 0;                             /* off the screen: nothing */
    for (unsigned i = 0; i < n; ++i) {
        if (i) x += (int8_t)b3w_rd(0, 0xEC12u + st + i);
        hit |= solid3(o->stage, x, y);
    }
    return hit;
}
int b3w_move_x(Obj *o, int right, int speed, int cfg)
{
    o->right = right;
    o->x += right ? speed : -speed;
    int pxx;
    if (!b3w_probe_wall(o, cfg, &pxx, NULL)) return 0;
    int lo = pxx & 0x0F;
    o->x += (right ? -lo : (lo ^ 0x0F) + 1) * 256;                /* snap_x_to_wall_right / _left */
    return 1;
}
int b3w_move_y(Obj *o, int down, int speed, int cfg)
{
    o->y += down ? speed : -speed;
    int pyy;
    if (!b3w_probe_floor(o, cfg, NULL, &pyy)) return 0;
    int lo = pyy & 0x0F;
    o->y += (down ? -lo : (lo ^ 0x0F) + 1) * 256;                 /* snap_y_to_floor / _ceil */
    return 1;
}
static void gravity3(Obj *o)                                      /* apply_gravity: MM3 yvel -= $55 */
{
    o->vy += 0x55;
    if (o->vy > 0x0700) o->vy = 0x0700;                            /* (terminal $F9.00) */
}
int b3w_gravity_move(Obj *o, int cfg)
{
    int rising = o->vy < 0;
    o->y += o->vy;
    gravity3(o);
    int pyy;
    if (!b3w_probe_floor(o, rising ? cfg + 1 : cfg, NULL, &pyy)) return 0;
    int lo = pyy & 0x0F;
    o->y += (rising ? (lo ^ 0x0F) + 1 : -lo) * 256;
    o->vy = 0x55;                                                 /* reset_gravity: $FF.AB */
    return rising ? 2 : 1;
}
void b3w_apply_y_speed(Obj *o) { o->y += o->vy; gravity3(o); }

/* ---- MM3 calc_homing_velocity ($FC63) and divide_16bit, bit for bit ---- */
static unsigned div16(unsigned num, unsigned den)                 /* (num << 16) / den, 16-bit quotient as MM3 */
{
    unsigned q = 0, r = 0, lo = 0, hi = num & 0xFF;               /* chain $07:$01:$00:$06 = r:hi:lo:q */
    if (!num && !den) return 0;
    for (int i = 0; i < 16; ++i) {
        unsigned c6 = q >> 7 & 1, c0 = lo >> 7 & 1, c1 = hi >> 7 & 1;
        q = (q << 1) & 0xFF; lo = ((lo << 1) | c6) & 0xFF; hi = ((hi << 1) | c0) & 0xFF; r = ((r << 1) | c1) & 0xFF;
        unsigned rem = r << 8 | hi;
        if (rem >= den) { rem -= den; hi = rem & 0xFF; r = rem >> 8 & 0xFF; q |= 1; }
    }
    return lo << 8 | q;
}
int b3w_homing(int ex, int ey, int speed, int *vx, int *vy)
{
    int x, y; en_player_pos(&x, &y);
    int dy = (y & 0xFF) - (ey & 0xFF);
    int right = x >= ex, below = dy >= 0;                         /* (16-bit x with screens; y 8-bit) */
    unsigned ax = (unsigned)abs(x - ex) & 0xFF, ay = (unsigned)(below ? dy : -dy) & 0xFF;
    unsigned a, b;
    if (ay >= ax) { b = (unsigned)speed; a = div16(ax, div16(ay, (unsigned)speed)); }
    else { a = (unsigned)speed; b = div16(ay, div16(ax, (unsigned)speed)); }
    *vx = right ? (int)a : -(int)a;
    *vy = below ? (int)b : -(int)b;
    unsigned minor = ay >= ax ? a : b;                            /* the carry MM3 leaves: its last quotient bit */
    return (right ? 1 : 2) | (below ? 4 : 8) | (minor & 1) << 4;
}

/* ---- QA trace (MM6_B3W_TRACE=1): MM3-shaped entity lines, compared with an MM3 frame log ---- */
int b3w_tracing(void) { const char *e = getenv("MM6_B3W_TRACE"); return e && *e == '1'; }
void b3w_trace(const Obj *o, int rt, int st, int an, int as, int t, int v1, int v2, int v3, int hb, int fc)
{
    if (!b3w_tracing()) return;
    fprintf(stderr, "[b3w]   %02X rt=%02X st=%02X x=%02X y=%02X an=%02X as=%02X t=%02X v=%02X,%02X,%02X hp=%02X hb=%02X fc=%02X fl=%02X\n",
            o->slot, rt & 0xFF, st & 0xFF, px(o->x) & 0xFF, px(o->y) & 0xFF, an & 0xFF, as & 0xFF, t & 0xFF, v1 & 0xFF, v2 & 0xFF,
            v3 & 0xFF, o->hp & 0xFF, hb & 0xFF, fc & 0xFF, o->hidden ? 0x94 : 0x90);
}

int mm6_boss3w_routine(int slot)                                  /* [D3] (W3a: castle bosses here) */
{
    int r = mm6_boss3d_routine(slot);
    if (r < 0) r = b3w_kamegoro_rt(slot);                         /* [W3a] Wily 1-3 */
    if (r < 0) r = b3w_devil_rt(slot);
    if (r < 0) r = b3w_holograph_rt(slot);
    if (r < 0) r = b3w_machine_rt(slot);                          /* [W3b] */
    if (r < 0) r = b3w_gamma_rt(slot);                            /* [W3b] */
    return r;
}
/* ---- lookups, frame ----------------------------------------------------------------- */
AiFn mm6_boss3w(uint8_t type)
{
    AiFn f = b3w_kamegoro_ai(type);
    if (!f) f = b3w_blocks_ai(type);
    if (!f) f = b3w_devil_ai(type);
    if (!f) f = b3w_holograph_ai(type);
    if (!f) f = mm6_boss3d(type);                                  /* [D3] Doc Robots (mm6_boss3d.c) */
    if (!f) f = b3w_machine_ai(type);                             /* [W3b] */
    if (!f) f = b3w_gamma_ai(type);                               /* [W3b] */
    return f;
}
void mm6_boss3w_frame(int k)
{
    if (cyc_mod_isolated() || !mm6x_is_mm3x(k)) return;
    mm6_boss2w_frame(k);                                          /* the input lock's frame end (nothing else on 44-54) */
    if (k == MM6X_WILY3_FIRST) b3w_blocks_frame();                /* [W3a] screen $0D's appearing blocks */
    int play = R(O_TYPE + SCROLL_SLOT) == 0x80 || R(O_TYPE) == 0x03 || R(O_TYPE) == 0x04;
    if (play && !R(0x067D) && R(0x51) == 0) rng_step();
    if (b3w_tracing()) {
        int (*rt)(int) = k == MM6X_WILY3_FIRST ? b3w_kamegoro_rt : k == MM6X_WILY3_FIRST + 1 ? b3w_devil_rt : NULL;   /* (Holograph traces itself) */
        for (int s = LAST_SLOT; rt && s >= FIRST_SLOT; --s) {
            int r = rt(s);
            if (r < 0) continue;
            fprintf(stderr, "[b3w]   %02X rt=%02X st=80 x=%02X y=%02X an=00 as=00 t=%02X v=00,00,00 hp=00 hb=00 fc=00 fl=%02X aux=%02X\n",
                    s, r, R(O_X + s), R(O_Y + s), R(O_TIMER + s), (R(O_FLAGS + s) & 0x20) ? 0x94 : 0x90, R(O_AUX + s));
        }
        int x = 0, y = 0; en_player_pos(&x, &y);
        fprintf(stderr, "[b3w] -- bar=%02X rng=%02X%02X%02X%02X px=%02X py=%02X fr=%u\n", R(0x0642) ? (0x80 + R(O_HP + 8) + 1) & 0xFF : 0,
                b3w_rng(0), b3w_rng(1), b3w_rng(2), b3w_rng(3), x & 0xFF, y & 0xFF, (unsigned)cyc_ring_frame);
    }
    if (k == MM6X_WILY3_FIRST + 1) b3w_devil_frame(k);
    if (k == MM6X_WILY3_FIRST + 4) b3w_machine_frame(k);           /* [W3b] */
    if (k == MM6X_WILY3_FIRST + 5) b3w_gamma_frame(k);             /* [W3b] */
}
