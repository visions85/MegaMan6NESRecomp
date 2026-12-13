/* [B1a] Mega Man 1's Yellow Devil (Wily 1, MM1 stage 6, boss mode 6, screen $27): MM1_WILY_BOSSES.md 2.1.
 * MM1 code (mm1-plasticsmoke): devil_intro 7:$F094 (CHR, bar), devil_handler 7:$E6F4 (the hit pin, states 7:$EA69),
 * devil_launch_piece / devil_chunk_draw / devil_chunk_erase / devil_piece_vram_addr (fixed_game_modes.asm), the
 * piece 05:$BCF4 (type $38), the body column 05:$BD83 (type $39). Tables read from the ROM: pieces 7:$E963 (dest x
 * hi nibble, row lo nibble), chunk records 7:$E989 (4 per slot; $FF = wide: tiles 7:$EA21[+1], NT address +2/+3),
 * the eye spots 7:$E81B (x pairs) / $E825 (y), the body colours 7:$E744, columns 05:$BD7B / $BD90. CHR: bank 3
 * $B000-$B7FF to MM1 BG $1800 (64 chunks, one a frame) = MM6 BG tiles $80-$FF.
 * Pattern: mm6_boss3w_devil.c (MM3's MK-II): the body is BG, kept as a mask and redrawn into CIRAM at frame end.
 *
 * Objects:
 *   - the eye (S1's $86, placed in the boss room; MM1 slot 1): slot 8 (the bar). phase = MM1 seq_step (0 wait,
 *     1 CHR, 2 bar, 5-12 MM1's states) | E_PAL (the body colours are in) | E_SHOWN (placed: flags $06, y != $F8);
 *     timer = $44, aux = the eye's anim_frame $0441, vx = $3F (piece counter), vy = CHR chunks sent; x / y = the
 *     eye ($0481 / $0601). One hit per opening: the window is pinned (devil_handler: $56 = 5 while it runs) until
 *     the eye closes; the BG flash starts the frame after a hit (the handler sees the new $56 then).
 *   - a piece (MM1 type $38, its own kind): timer = piece number (MM1 anim_ctrl / 4), aux = anim_frame, phase =
 *     dest x >> 4; Obj.right = flags bit 6; vx = xvel (4.00). Launch at frame $30 (erases the departing chunk: the
 *     mirrored slot), flight to the dest x, frame $70, at $93 the chunk drawn (+ a column), $94 gone.
 *   - a body column (MM1 type $39): timer = its list index; contact only, not drawn; gone when $3F reaches its mark
 *     (checked by the eye after its own update: MM1's handler runs before the entity pass).
 *   - the eye shot: MM1 type $2D (mm6_enemies1_common.c's motion-only AI), aimed at 7.00, contact 4.
 * Stage RAM (Wily 1, while the room is live): bytes 0-4 = the body mask (38 chunk slots: 0-18 the right body,
 * 19-37 the left). */
#include "mm6_boss1w.h"
#include "mm6_enemies1x.h"
#include "mm6_music.h"
#include "cyc_ring.h"
#include <stdio.h>

enum { DEVIL = MM6_EN1X_DEVIL, PIECE = 0x38, COLUMN = 0x39, EYESHOT = 0x2D, MODE = 6, A_EYE = 0x7A, NSLOT = 38 };
enum { ST_WAIT = 0, ST_CHR = 1, ST_BAR = 2, ST_DELAY = 5, ST_FIRST = 6, ST_EYE_IN = 7, ST_EYE = 8, ST_BACK = 9,
       ST_EYE_IN2 = 10, ST_EYE2 = 11, ST_FINAL = 12 };
enum { E_PAL = 0x80, E_SHOWN = 0x40, E_ST = 0x0F, PIN = 5 };

static uint8_t rd7(unsigned a) { return b1w_rd(7, a); }
static int x0_of(const Obj *o) { int p = b1w_boss_page(o->stage); return p < 0 ? 0 : p << 8; }
static int trc(void) { return en_trace() || b1w_tracing(); }

/* ---- the body (stage RAM 0-4) ---- */
static int dest_x(int p) { return rd7(0xE963u + (unsigned)p) & 0xF0; }
static int dest_y(int p) { return (rd7(0xE963u + (unsigned)p) << 4 & 0xF0) | 8; }
static unsigned cell_addr(int x, int y) { return 0x2400u + (unsigned)(y & 0xF0) * 4u + ((unsigned)(x - 8) >> 3); }
static int mirror(int p) { return p >= 19 ? p - 19 : p + 19; }
static int drawn(int j) { return (en_stage_ram()[j >> 3] >> (j & 7)) & 1; }
static void set_drawn(int j, int on)
{
    uint8_t *m = en_stage_ram();
    if (j < 0 || j >= NSLOT) return;
    if (on) m[j >> 3] |= (uint8_t)(1 << (j & 7)); else m[j >> 3] &= (uint8_t)~(1 << (j & 7));
}
static int wide(int j) { return rd7(0xE989u + 4u * (unsigned)j) == 0xFF; }
static void tiles4(unsigned at, uint8_t t[4]) { for (int i = 0; i < 4; ++i) t[i] = rd7(at + (unsigned)i); }
/* the picture of slot j: drawn (its chunk) or not (blank; slots 2 / 21's wide cell: the BG rows $EA61 / $EA65) */
static void draw_slot(int j)
{
    uint8_t t[4];
    unsigned a = cell_addr(dest_x(j), dest_y(j));
    if (!wide(j)) {
        if (drawn(j)) { tiles4(0xE989u + 4u * (unsigned)j, t); b1w_nt_cell(a, t); }
        else b1w_nt_cell(a, NULL);
        return;
    }
    unsigned ea = (unsigned)rd7(0xE98Bu + 4u * (unsigned)j) << 8 | rd7(0xE98Cu + 4u * (unsigned)j);
    int ti = rd7(0xE98Au + 4u * (unsigned)j);
    if (drawn(j)) {
        tiles4(0xEA21u + (unsigned)ti, t); b1w_nt_cell(ea, t);
        tiles4(0xEA21u + (unsigned)(ti | 4), t); b1w_nt_cell(a, t);
        return;
    }
    if (j == 2 || j == 21) { tiles4(0xEA21u + (j == 2 ? 0x40u : 0x44u), t); b1w_nt_cell(ea, t); }
    else b1w_nt_cell(ea, NULL);
    b1w_nt_cell(a, NULL);
}

/* ---- the eye ---- */
static int eye_slot(void) { return R(O_TYPE + 8) && en_slot_kind(8) == DEVIL && R(O_INDEX + 8) != 0xFF ? 8 : -1; }
static int anim_step(int fr, unsigned hdr)
{
    int rate = (int)(hdr & 0x0F), last = (int)(hdr & 0xF0);
    if ((fr & 0x0F) < rate) return fr + 1;
    return (fr & 0xF0) >= last ? 0 : (fr & 0xF0) + 0x10;
}
static unsigned hdr_anim(int id) { unsigned p = b1w_rd(6, 0x8186u + 2u * (unsigned)id) | (unsigned)b1w_rd(6, 0x8187u + 2u * (unsigned)id) << 8; return b1w_rd(6, p); }
static unsigned hdr_type(int t) { unsigned p = b1w_rd(6, 0x8770u + 2u * (unsigned)t) | (unsigned)b1w_rd(6, 0x8771u + 2u * (unsigned)t) << 8; return b1w_rd(6, p); }

static void launch_piece(Obj *o, int first)                       /* devil_launch_piece (+ the first-pass override) */
{
    int p = (int)o->vx;
    int start = first ? 8 : dest_x(mirror(p));                    /* (MM1: $E976 / $E950[p] = the mirrored dest) */
    int s = en_spawn(o->stage, PIECE, x0_of(o) + start, dest_y(p), p < 19);
    if (s < 0) return;                                            /* (MM1: no slot, $3F stays: tried again) */
    W(O_TIMER + s, p); W(O_AUX + s, first ? 0x31 : 0); W(O_PHASE + s, dest_x(p) >> 4);
    W(O_HP + s, 20); W(O_XSUB + s, 0); W(O_YSUB + s, 0);
    W(O_FLAGS + s, (R(O_FLAGS + s) & ~0x40) | (p < 19 ? 0x40 : 0));
    if (first) { int yv, xv; en1_row_raw(0x24, &yv, &xv); en_set_speed(s, xv, -yv); }
    else en_set_speed(s, 0, 0);
    o->vx = p + 1;
    en_run_now(s);                                                /* (MM1's entity pass runs it this frame) */
}
static int cadence(Obj *o)                                        /* $44 counts to $19, launch on the next */
{
    if (o->timer != 0x19) { o->timer++; return 0; }
    o->timer = 0;
    return 1;
}
static void eye_place(Obj *o)                                     /* devil_eye_appear's spot */
{
    b1w_qa_rng();
    int r = en1_random(5), st = o->phase & E_ST;
    int x = rd7(0xE81Bu + 2u * (unsigned)r + (st == ST_EYE_IN ? 0u : 1u)), y = rd7(0xE825u + (unsigned)r);
    int px0, py0; en_player_pos(&px0, &py0);
    o->x = (int32_t)((px0 & ~0xFF) | x) << 8;                     /* ($0461 = the player's screen) */
    o->y = (int32_t)y << 8;
    o->aux = 0;
    o->phase |= E_SHOWN;
    int vx, vy, right; b1w_aim(px(o->x), y, 0x100, &vx, &vy, &right);
    o->right = right;                                             /* boss_face_player */
    if (trc()) fprintf(stderr, "[devil] eye at %d,%d (roll %d)\n", x, y, r);
}
static void eye_fire(Obj *o)
{
    mm6_music_mm1_sfx(0x15);                                      /* (spawn_entity_of_type $2D: the sound first) */
    int x = px(o->x), y = px(o->y) & 0xFF;
    int vx, vy, right;
    b1w_aim(x, y, 0x700, &vx, &vy, &right);
    o->right = right;
    int s = en_spawn(o->stage, EYESHOT, x, y, right);
    if (s < 0) return;
    W(O_PHASE + s, 0); W(O_XSUB + s, 0); W(O_YSUB + s, 0);
    en_set_speed(s, vx, vy);                                      /* (MM1: xvel a magnitude along the facing) */
    W(O_CLASS + s, 0xD0 | (b1w_contact(MODE) & 0x0F));
    W(O_HITBOX + s, en_hitbox(2, 2));
    en_run_now(s);
}
/* returns 1 when the eye closed this frame */
static int eye_cycle(Obj *o)                                      /* devil_eye_cycle */
{
    int f = o->aux;
    if (f == 0) {                                                 /* devil_eye_close */
        o->phase = (o->phase & ~(E_SHOWN | E_ST)) | (((o->phase & E_ST) + 1) & E_ST);
        b1w_pin_window(0);
        return 1;
    }
    if (f < 0x20) return 0;
    if (f == 0x20) { eye_fire(o); o->timer = 0x3F; return 0; }
    if (f >= 0x30) return 0;
    int y = 0x21;
    if (!--o->timer) y = 0x30;
    o->aux = y;
    return 0;
}
static void columns_check(const Obj *o)                           /* ai_devil_dust, after the handler as MM1 */
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (R(O_TYPE + s) && en_slot_kind(s) == COLUMN && R(O_INDEX + s) == 0xFF) {
            int i = R(O_TIMER + s) & 7;
            if ((int)o->vx == b1w_rd(5, 0xBD90u + (unsigned)i)) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); }
        }
}
static void body_colours(int k)
{
    uint8_t c[3] = {rd7(0xE744), rd7(0xE745), rd7(0xE746)};
    b1w_bg_row(k, 1, c);
}
static void eye(Obj *o)
{
    if (b1w_dying(o)) {                                           /* MM1: the eye's anim frozen for the hold, then it */
        int dp = b1w_dying_phase(o);                              /* runs through the orbs (anim frame kept in vy) */
        if (dp == B1W_D_ORBS) o->vy = anim_step((int)o->vy & 0xFF, hdr_anim(A_EYE));
        if (dp == B1W_D_HOLD || dp == B1W_D_ORBS) en_anim_hold(o, A_EYE, ((int)o->vy >> 4) & 0x0F);
        if (b1w_tracing()) fprintf(stderr, "[devil-d] %u %d %02X %d\n", (unsigned)cyc_ring_frame, dp, (int)o->vy & 0xFF, o->hidden);
        return;
    }
    if (b1w_moved_now(o)) return;
    o->cls = 0;
    int st = o->phase & E_ST;
    if (st == ST_WAIT) {
        o->hidden = 1;
        W(O_INBOX + o->slot, 0);
        if (!b1w_room_locked(o)) return;
        uint8_t *m = en_stage_ram();
        for (int i = 0; i < 5; ++i) m[i] = 0;
        o->slot = b1w_to_slot8(o->slot);
        b1w_boss_music();
        b1w_lock_input(1);
        o->phase = ST_CHR; o->timer = 0; o->aux = 0; o->vx = 0; o->vy = 0;
        if (trc()) fprintf(stderr, "[devil] room locked: CHR\n");
        return;
    }
    /* devil_handler: the pin (the window from earlier frames) */
    if (st >= ST_DELAY) {
        int w = b1w_window_left();
        if (w) { if (w != PIN - 1) b1w_flash_start(); b1w_pin_window(PIN); }
    }
    switch (st) {
    case ST_CHR:                                                  /* chr_upload: 64 chunks, one a frame */
        o->hidden = 1;
        b1w_lock_input(1);
        if (++o->vy >= 64) { o->vy = 64; o->phase = ST_BAR; b1w_start_bar(o); }
        break;
    case ST_BAR:
        o->hidden = 1;
        b1w_lock_input(1);
        if (b1w_fill_bar(o)) {
            o->phase = ST_DELAY; o->timer = 0; o->vx = 0x40; o->right = 1;
            b1w_lock_input(0);
        }
        break;
    case ST_DELAY:                                                /* $3F counts 64 frames, then the colours */
        o->hidden = 1;
        if (--o->vx) break;
        o->phase = (o->phase & ~E_ST) | ST_FIRST | E_PAL;
        o->aux = 0; o->timer = 0;
        body_colours(o->stage);
        break;
    case ST_FIRST:
        if (o->vx == 0x13) { o->phase = (o->phase & ~E_ST) | ST_EYE_IN; o->timer = 0x40; break; }
        if (cadence(o)) launch_piece(o, 1);
        break;
    case ST_BACK:
        if (o->vx == 0x26) { o->phase = (o->phase & ~E_ST) | ST_EYE_IN2; o->timer = 0x30; o->vx = 0; break; }
        if (cadence(o)) launch_piece(o, 0);
        break;
    case ST_FINAL:
        if (o->vx == 0x13) { o->timer = 0x30; o->phase = (o->phase & ~E_ST) | ST_EYE_IN; break; }
        if (cadence(o)) launch_piece(o, 0);
        break;
    case ST_EYE_IN: case ST_EYE_IN2:
        if (--o->timer) break;
        o->timer = 0;
        eye_place(o);
        o->phase = (o->phase & ~E_ST) | (st + 1);
        break;
    case ST_EYE: case ST_EYE2:
        eye_cycle(o);
        break;
    }
    if (st >= ST_FIRST) columns_check(o);
    if (b1w_tracing() && st >= ST_DELAY) {
        int nd = 0; for (int j = 0; j < NSLOT; ++j) nd += drawn(j);
        fprintf(stderr, "[devil-e] %u %02X %02X %02X %02X %02X %02X %d\n", (unsigned)cyc_ring_frame, o->phase & E_ST,
                o->timer & 0xFF, (int)o->vx & 0xFF, px(o->x) & 0xFF, (o->phase & E_SHOWN) ? px(o->y) & 0xFF : 0xF8, o->aux & 0xFF, nd);
    }
    /* the boss check (after the handler, as MM1's shot collision) */
    if (o->phase & E_SHOWN) {
        o->cls = (uint8_t)(0x10 | (b1w_contact(MODE) & 0x0F));
        o->hitbox = (uint8_t)en_hitbox(16, 8);
        int r = b1w_hits(o, MODE, B1W_DEVIL);
        if (r == B1W_KILLED) {
            o->vy = o->aux;                                       /* (the eye's anim frame, for the death) */
            b1w_boss_death(o, B1W_DF_PALETTE);
            if (trc()) fprintf(stderr, "[devil] killed\n");
            return;                                               /* (o->aux is the death's now) */
        }
        o->hidden = 0;
        en_anim_hold(o, A_EYE, (o->aux >> 4) & 0x0F);
        o->aux = anim_step(o->aux, hdr_anim(A_EYE));
    } else {
        W(O_INBOX + o->slot, 0);
        o->hidden = 1;
    }
}

/* ---- a piece ---- */
static void piece(Obj *o)
{
    int dead = b1w_death_running(o->stage) != 0;
    if (b1w_dying(o)) return;
    W(O_INBOX + o->slot, 0);
    en1_motion(o, 0, 7, 7);                                       /* motion_tick (a floater) */
    int f = o->aux, tx = (o->phase & 0x0F) << 4, p = o->timer;
    if (f >= 0x30 && f < 0x70) {
        if (f == 0x30) {                                          /* launch: erase the departing chunk, 4.00 */
            o->vx = 0x400;
            set_drawn(mirror(p), 0);
        } else {
            if (f == 0x64) o->aux = f = 0x30;                     /* (the flight anim wraps) */
            int x = px(o->x) & 0xFF;
            if (o->right ? x >= tx : x < tx) {                    /* land at the target */
                o->x = (o->x & ~0xFFFF) | (int32_t)tx << 8;
                o->aux = f = 0x70; o->vx = 0; o->vy = 0;
            }
        }
    } else if (f == 0x93) {                                       /* the chunk (+ a column for the listed slots) */
        for (int i = 7; i >= 0; --i)
            if (b1w_rd(5, 0xBD7Bu + (unsigned)i) == 4 * p) {
                int s = en_spawn(o->stage, COLUMN, px(o->x), 0x78, o->right);
                if (s >= 0) {
                    W(O_TIMER + s, i); W(O_XSUB + s, 0); W(O_YSUB + s, 0); en_set_speed(s, 0, 0);
                    en_run_now(s);
                }
                break;
            }
        set_drawn(p, 1);
    } else if (f == 0x94) { o->fate = 2; return; }
    o->cls = dead ? 0 : (uint8_t)(0xD0 | (b1w_contact(MODE) & 0x0F));
    o->hitbox = (uint8_t)en_hitbox(14, 14);
    o->hidden = 0;
    en_hold(o, (o->aux >> 4) & 0x0F);
    if (b1w_tracing()) fprintf(stderr, "[devil-p] %u %02X %02X %02X\n", (unsigned)cyc_ring_frame, px(o->x) & 0xFF, px(o->y) & 0xFF, o->aux & 0xFF);
    o->aux = anim_step(o->aux, hdr_type(PIECE));
}
/* ---- a body column ---- */
static void column(Obj *o)
{
    if (b1w_death_running(o->stage)) { o->fate = 2; return; }    /* (contact only: gone with the Devil, freeing slots for the orbs) */
    int dead = 0;
    if (b1w_dying(o)) return;
    W(O_INBOX + o->slot, 0);
    o->hidden = 1;
    o->cls = dead ? 0 : (uint8_t)(0xD0 | (b1w_contact(MODE) & 0x0F));
    o->hitbox = (uint8_t)en_hitbox(6, 80);
}

static void ai(Obj *o)
{
    if (o->kd->type == PIECE) { piece(o); return; }
    if (o->kd->type == COLUMN) { column(o); return; }
    if (R(O_INDEX + o->slot) == 0xFF && o->slot != 8) { if (!b1w_dying(o)) o->fate = 2; return; }
    eye(o);
}
AiFn b1w_devil_ai(uint8_t type)
{
    return type == DEVIL || type == PIECE || type == COLUMN ? ai : NULL;
}
int b1w_devil_anims(int type, uint8_t *ids, int cap) { (void)type; (void)ids; (void)cap; return 0; }   /* ($7A is the kind's first) */

/* ---- frame end: CHR, the body into CIRAM, its colours ---- */
void b1w_devil_frame(int k)
{
    int e = eye_slot();
    if (e < 0) return;
    int ph = R(O_PHASE + e), st = ph & E_ST;
    if (st == ST_WAIT && ph < B1W_PH_DEATH) return;
    int sent = ph >= B1W_PH_DEATH || st >= ST_BAR ? 64 : (R(O_VY + e) << 8 | R(O_VYSUB + e));   /* (vy = chunks sent) */
    b1w_chr_upload(3, 0xB0, 0x18, 64, sent);
    if (st < ST_FIRST && ph < B1W_PH_DEATH) return;
    for (int j = 0; j < NSLOT; ++j) draw_slot(j);
    if ((ph & E_PAL) && ph < B1W_PH_DEATH) body_colours(k);
}
