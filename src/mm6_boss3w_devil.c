/* [W3a] Mega Man 3's Yellow Devil MK-II (Wily 2, MM3 stage $0D screen $0A = MM6 page 10). MM3: bank
 * $12 yellow_devil_dispatch $A058 (the eye, routine $E0, MM3 hard-codes slot $1F), $A364 (routine $E1:
 * a flying piece), $A424 ($E2: a column piece); MM3_ENDGAME_BOSSES.md 5.2. Tables read from the ROM
 * (bank $12 label addresses below).
 *
 * The body is BG: 24 16x16 blocks on the right (x $A8-$E8) or the left (x $18-$58) of the room, y
 * $58-$98. MM3 writes one block per frame into the nametable (one buffer, $0780, flagged by
 * nametable_dirty and sent at the NMI): a piece that finds the buffer busy holds its anim frame and
 * tries again the next frame; the eye's erase does the same. Here: which blocks stand is kept in
 * stage RAM (two 24-bit masks over the 48 entries of yellow_devil_chr_even/odd_table: 0-23 the right
 * body, 24-47 the left one); the AIs change the masks (one block a frame: stage RAM byte 6 = busy
 * this frame) and b3w_devil_frame redraws the difference into CIRAM at the end of every frame of the
 * fight (MM6 rewrites the nametables on its own, so the picture is rebuilt from the masks). A
 * column erase (state 4: MM3's nt_column_dirty, a separate buffer, not tested) clears a column.
 *
 * Objects (type $81 for all, MM3 kind of mm6_enemies3x.c; anims $6F/$70 eye, $71/$7E/$7F piece,
 * $58 eye shot):
 *   - the eye: slot 8 once the camera locks on page 10; phase = MM3 state (0-4) | E_* bits, timer =
 *     ent_timer ($051F: pieces write it), aux = anim counter, vx = var1, phase bit 7 = facing right.
 *     Hit only in state 2 while shown (row $E0, no window). Body contact (shape $18 at y + $20,
 *     contact 8) in state 2: a child (R_BODY) that follows the eye.
 *   - a flying piece $E1 (R_FLY): timer = piece index, aux = anim counter ($71 / $7F; $7E loops on
 *     the frame counter), 4 px/f to its block, then $7F, at anim state 3 writes the block.
 *   - a column piece $E2 (R_COL): timer = order (0 = the bottom block) or the rebuild index, aux =
 *     anim counter while $71 / $7F, else var1 (the bottom block's delay) then var3 (hop count,
 *     then the rebuild index); hp = var2 (target x; both set when $71 ends:
 *     the framework sets hp on the first frame); vx / vy the hop speeds.
 *   - the eye shot (R_SHOT): $8F, 8-way straight at 4.00 aimed at the player (calc_homing_velocity).
 * Death: BG palettes 2-3 black (MM3 $0608 / $0628 rows: MM6's $0368-$036F), then MM3's boss death (b3w_boss_death). */
#include "mm6_boss3w.h"
#include "mm6_music.h"
#include "mm6_boss2w.h"
#include <stdio.h>
#include <stdlib.h>

enum { PAGE = 10, DEVIL = 0x81, RT_EYE = 0xE0, RT_PIECE = 0xE1, RT_SHOT = 0x8F };
enum { A_EYE_L = 0x6F, A_EYE_R = 0x70, A_DETACH = 0x71, A_FLY = 0x7E, A_LAND = 0x7F, A_SHOT = 0x58 };
/* bank $12 tables (label addresses of the disassembly) */
enum { T_PAL = 0xA59B, T_Y = 0xA59D, T_XL = 0xA5B5, T_XR = 0xA5E5, T_OFF = 0xA5FD, T_NEXT = 0xA5FE,
       T_TIME = 0xA601, T_IDX = 0xA631, T_ODD = 0xA661, T_EVEN = 0xA691, T_COMP = 0xA6C1, T_EVEN2 = 0xA6D9,
       T_COLHI = 0xA6F1, T_COLLO = 0xA6F6, T_COLX = 0xA6FB, T_TGT = 0xA700, T_DELAY = 0xA705,
       T_REB = 0xA70A, T_SEQ = 0xA70F, T_NTE = 0xA728, T_NTO = 0xA741, T_TILES = 0xA75A };
static uint8_t rd(unsigned a) { return b3w_rd(0x12, a); }

/* ---- the body (stage RAM 0-5 masks, 6 busy, 7 = the kind's MM6 object type) ---- */
static int entry_of(unsigned addr, int side)                      /* the mask entry at NT address addr */
{
    for (int i = 0; i < 24; ++i) {
        unsigned e = (unsigned)side * 24u + (unsigned)i;
        if ((rd(T_EVEN + e) << 8 | rd(T_ODD + e)) == addr) return (int)e;
    }
    return -1;
}
static void set_bit(int e, int on)
{
    uint8_t *m = en_stage_ram();
    if (e < 0) return;
    if (on) m[e >> 3] |= (uint8_t)(1 << (e & 7)); else m[e >> 3] &= (uint8_t)~(1 << (e & 7));
}
static int nt_busy(void) { return en_stage_ram()[6] != 0; }
/* a block write through MM3's buffer: addr = NT address, tile = the tile set (index, -1 = erase) */
static void nt_block(unsigned addr, int tile)
{
    int e = entry_of(addr, 0);
    if (e < 0) e = entry_of(addr, 1);
    if (e < 0) { if (en_trace()) fprintf(stderr, "[devil] block $%04X not in the body\n", addr); }
    else if (tile >= 0 && rd(T_IDX + (unsigned)e) != tile && en_trace())
        fprintf(stderr, "[devil] block $%04X tiles %d, body table %d\n", addr, tile, rd(T_IDX + (unsigned)e));
    set_bit(e, tile >= 0);
    en_stage_ram()[6] = 1;
    if (en_trace()) fprintf(stderr, "[devil] f%u block $%04X entry %d %s\n", R(0xF3), addr, e, tile >= 0 ? "set" : "erased");
}

/* ---- shared ---- */
enum { R_EYE = 0x00, R_FLY = 0x20, R_COL = 0x40, R_SHOT = 0x60, R_BODY = 0x80 };
enum { SUB = 0x10, AN_MASK = 0x0C, AN_71 = 0x00, AN_7E = 0x04, AN_7F = 0x08, HOP = 0x02 };   /* piece phase bits */
static int anim_of(int ph) { return (ph & AN_MASK) == AN_7E ? A_FLY : (ph & AN_MASK) == AN_7F ? A_LAND : A_DETACH; }
static void set_anim(Obj *o, int an) { o->phase = (o->phase & ~AN_MASK) | an; o->aux = 0; }
static void set_xy(int s, int x, int y)
{
    W(O_X + s, (uint8_t)x); W(O_XSUB + s, 0); W(O_Y + s, (uint8_t)y); W(O_YSUB + s, 0); W(O_YPAGE + s, 0);
}
static int child(const Obj *o, int x, int y, uint8_t phase, int right)
{
    int page = PAGE;
    int s = en_spawn(o->stage, DEVIL, page * 256 + x, y, right);
    if (s < 0) return -1;
    b3w_spawned(o, s);
    W(O_XPAGE + s, page); set_xy(s, x, y);
    W(O_PHASE + s, phase);
    /* MM3 draws a child of the eye ($1F) in its spawn frame (it moves from the next), and drawing ticks
     * its anim once; MM6 first draws it next frame: that tick here */
    if ((phase & 0xE0) == R_FLY || (phase & 0xE0) == R_COL) W(O_AUX + s, 1);
    return s;
}
static int px8(int32_t v) { return px(v) & 0xFF; }

/* ---- the eye ---- */
enum { E_LIVE = 0x10, E_HIDE = 0x20, E_RIGHTEYE = 0x40, E_FACER = 0x80 };   /* E_FACER: ent_facing right */
static void spawn_piece(Obj *o, int from_left)                    /* yellow_devil_spawn_piece */
{
    int i = (int)o->vx;
    int s = child(o, from_left ? 4 : rd(T_XR + (unsigned)i), rd(T_Y + (unsigned)i),
                  (uint8_t)(R_FLY | (from_left ? AN_7E : AN_71)), from_left);
    if (s >= 0) W(O_TIMER + s, i);
    o->timer = rd(T_TIME + (unsigned)(from_left ? i : i + 0x18));
    o->vx++;
    if (!o->timer) {
        o->phase ^= E_FACER;
        o->phase = (o->phase & 0xF0) | 2;
        o->timer = 0x78; o->vx = 3; o->aux = 0;
    }
}
static void hold_closed(Obj *o)                                   /* anim state 0: anim_frame = 0 */
{
    int id = o->phase & E_RIGHTEYE ? A_EYE_R : A_EYE_L;
    if (!b3w_anim_state(o, id, o->aux)) o->aux = 0;
}
static void eye_state2(Obj *o)                                    /* (MM3 $8E07-$8E7C) */
{
    int id = o->phase & E_RIGHTEYE ? A_EYE_R : A_EYE_L;
    if (!o->timer) {
        if (b3w_anim_state(o, id, o->aux) != 2) return;
        int s = child(o, px8(o->x), px8(o->y), R_SHOT, 0);
        if (s < 0) return;                                        /* (no free slot: no timer either) */
        int vx, vy;                                               /* calc_homing_velocity at 4.00 */
        b3w_homing(px(o->x), px(o->y), 0x400, &vx, &vy);
        en_set_speed(s, vx, vy);
        o->timer = 0x15;
        if (!--o->vx) {
            o->phase = (o->phase & 0xF0) | (rd(T_NEXT + (o->phase & E_FACER ? 0u : 2u)) & 0x0F);
            o->timer = 0x1E; o->vx = 0; o->aux = 0;
            return;
        }
    }
    o->timer--;                                                   /* yellow_devil_piece_update (also on a shot frame) */
    hold_closed(o);
}
static void body_contact(Obj *o)                                  /* the body hitbox: a child */
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && (R(O_PHASE + s) & 0xE0) == R_BODY) return;
    child(o, px8(o->x), px8(o->y) + 0x20, R_BODY, 0);
}
static void eye(Obj *o)
{
    o->cls = 0; o->hidden = 1;
    if (!(o->phase & E_LIVE)) {
        W(O_INBOX + o->slot, 0);
        if (!b2w_locked(PAGE)) return;
        uint8_t *m = en_stage_ram();
        for (int i = 0; i < 8; ++i) m[i] = 0;
        m[7] = R(O_TYPE + o->slot);                               /* MM6's object type of the kind */
        o->slot = b3w_to_slot8(o->slot);
        b3w_start_bar(o);
        mm6_music_mm3(0x0D);   /* MM3 bank $12: MUSIC_BOSS $0D, started on MM3's driver: MM6's one-byte $DC request was lost to a sound the same frame */
        o->phase = E_LIVE | E_HIDE | E_RIGHTEYE; o->timer = 0; o->vx = 0; o->aux = 0;
    }
    int st = o->phase & 0x0F;
    switch (st) {
    case 0:                                                       /* intro: the bar */
        W(O_INBOX + o->slot, 0);
        b3w_lock_input(1);
        if (!b3w_fill_bar(o)) break;
        o->phase = (uint8_t)((o->phase & ~E_FACER) | 1); o->timer = 0xFF;   /* facing L, and on into state 1 */
        /* fall through */
    case 1:                                                       /* build from the left */
        W(O_INBOX + o->slot, 0);
        if (o->timer) o->timer--; else spawn_piece(o, 1);
        break;
    case 2:
        body_contact(o);
        eye_state2(o);
        break;
    case 3:                                                       /* fly left */
        W(O_INBOX + o->slot, 0);
        if (!o->timer) {
            o->phase |= E_HIDE;
            o->x = (o->x & ~0xFFFF) | 0x3800;
            if (nt_busy()) o->timer++;
            else nt_block((unsigned)(rd(T_EVEN2 + (unsigned)o->vx) << 8 | rd(T_COMP + (unsigned)o->vx)), -1);
        }
        hold_closed(o);
        if (o->timer) o->timer--; else spawn_piece(o, 0);
        break;
    case 4:                                                       /* columns */
        W(O_INBOX + o->slot, 0);
        if (o->timer) { o->timer--; hold_closed(o); break; }
        o->phase |= E_HIDE;
        {
            int col = (int)o->vx, lo = rd(T_COLLO + (unsigned)col);        /* NT $2100 + lo: 2 columns, 10 rows */
            for (int e = 24; e < 48; ++e) {
                int a = rd(T_EVEN + (unsigned)e) << 8 | rd(T_ODD + (unsigned)e);
                if (((a & 0x1F) & ~1) == (lo & 0x1E)) set_bit(e, 0);
            }
            int x = rd(T_COLX + (unsigned)col);
            for (int ord = 0, y = 0x98; ord < 5; ++ord, y -= 0x10) {
                int s = child(o, x, y, R_COL | AN_71, 0);
                if (s < 0) break;
                W(O_TIMER + s, ord);
                (void)0;                                          /* (the bottom one's var1 / var2: column()) */
            }
            o->timer = 0x14;
            if (++o->vx == 5) {
                o->phase ^= E_FACER; o->phase = (o->phase & 0xF0) | 2;
                o->x = (o->x & ~0xFFFF) | 0xC800;
                o->timer = 0xF0; o->vx = 3; o->aux = 0;
            }
        }
        break;
    }
    if (st == 2 && !(o->phase & E_HIDE)) {
        o->cls = 0x10; o->hitbox = (uint8_t)b3w_hitbox(0);
            int r = b3w_hits(o, RT_EYE, B3W_DEVIL);
        if (r == B3W_KILLED) {
            for (int i = 8; i < 16; ++i) W(0x0360 + i, 0x0F);      /* BG palettes 2-3 black */
            W(0x46, 1);
            b3w_boss_death(o, 0x5B);                              /* (boss_active set: $5B) */
            return;
        }
    } else W(O_INBOX + o->slot, 0);
    if (!(o->phase & E_HIDE)) {
        o->hidden = 0;
        o->right = 0;
        b3w_anim_show(o, o->phase & E_RIGHTEYE ? A_EYE_R : A_EYE_L, o->aux);
        o->aux = (o->aux + 1) & 0xFF;                             /* (MM3 ticks an anim only when drawn) */
    }
}
/* the eye in slot 8 (pieces write its timer / flags / anim as MM3's write slot $1F) */
static void eye_show(int anim_right)
{
    uint8_t ph = R(O_PHASE + 8);
    ph &= (uint8_t)~(E_HIDE | E_RIGHTEYE);
    if (anim_right) ph |= E_RIGHTEYE;
    W(O_PHASE + 8, ph); W(O_TIMER + 8, 0);
}

/* ---- pieces ---- */
static void piece_common(Obj *o, int contact)
{
    W(O_INBOX + o->slot, 0);
    o->cls = (uint8_t)(0xD0 | contact); o->hitbox = (uint8_t)b3w_hitbox(0);
}
static void show(Obj *o)
{
    int an = anim_of(o->phase);
    b3w_anim_show(o, an, an == A_FLY ? R(0xF3) : o->aux);
    if (an != A_FLY) o->aux = (o->aux + 1) & 0xFF;
}
static void fly(Obj *o)                                           /* $E1 */
{
    piece_common(o, b3w_row(B3W_T_CONTACT, RT_PIECE));
    int an = anim_of(o->phase);
    if (an == A_DETACH) {
        if (b3w_anim_state(o, A_DETACH, o->aux) == 2) set_anim(o, AN_7E);
        show(o); return;
    }
    unsigned i = (unsigned)(o->right ? 0 : 0x18) + (unsigned)o->timer;
    if (!(o->phase & SUB)) {
        o->x += o->right ? 0x400 : -0x400;
        if (px8(o->x) != rd(T_XL + i)) { show(o); return; }
        o->phase |= SUB; set_anim(o, AN_7F);
    }
    if (b3w_anim_state(o, A_LAND, o->aux) != 3) { show(o); return; }
    if (!nt_busy()) {
        nt_block((unsigned)(rd(T_EVEN + i) << 8 | rd(T_ODD + i)), rd(T_IDX + i));
        if (o->timer == 0x17) eye_show(rd(T_PAL + (R(O_PHASE + 8) & E_FACER ? 1u : 0u)) == A_EYE_R);
        o->fate = 2; return;
    }
    b3w_anim_show(o, A_LAND, o->aux);                             /* (MM3: anim_frame held: retry next frame) */
}
static void split(Obj *o)                                         /* yellow_devil_piece_fall_split: var3-- */
{
    o->aux = (o->aux - 1) & 0xFF;
    if (o->aux & 0x80) { o->vy = -0x687; o->vx = 0x272; }
    else { o->vy = -0x4A3; o->vx = 0x1BD; }
}
static void column(Obj *o)                                        /* $E2 */
{
    piece_common(o, b3w_row(B3W_T_CONTACT, RT_PIECE));
    int an = anim_of(o->phase);
    if (an == A_DETACH) {
        if (b3w_anim_state(o, A_DETACH, o->aux) == 2) {
            set_anim(o, AN_7E);
            if (!o->timer) {                                      /* the bottom block: var2 = target x, var1 = delay */
                unsigned col = 0;                                 /* (its column by its x: yellow_devil_y_step_table) */
                while (col < 4 && rd(T_COLX + col) != px8(o->x)) ++col;
                o->hp = rd(T_TGT + col); o->aux = rd(T_DELAY + col);
            }
        }
        show(o); return;
    }
    if (an == A_LAND) {                                           /* rebuild child */
        W(O_TIMER + 8, 0x3C);
        if (b3w_anim_state(o, A_LAND, o->aux) != 3) { show(o); return; }
        if (nt_busy()) { b3w_anim_show(o, A_LAND, o->aux); return; }
        unsigned k = (unsigned)o->timer;
        int t = rd(T_SEQ + k);
        if (!(t & 0x80)) {
            nt_block((unsigned)(rd(T_NTE + k) << 8 | rd(T_NTO + k)), t);
            if (k == 0x14) eye_show(1);
        }
        o->fate = 2; return;
    }
    if (o->timer) {                                               /* orders 1-4: fall, gone at the floor */
        o->y += 0x400;
        if (px8(o->y) == 0x98) { o->fate = 2; return; }
        show(o); return;
    }
    if (!(o->phase & SUB)) {
        if (!(o->phase & HOP)) {                                  /* var1: the delay */
            o->aux = (o->aux - 1) & 0xFF;
            if (o->aux) { show(o); return; }
            o->phase |= HOP; o->aux = 2;
            split(o); show(o); return;
        }
        b3w_apply_y_speed(o);
        if (px8(o->y) > 0x98) {                                   /* the floor: the next hop */
            o->y = (o->y & ~0xFFFF) | 0x9800;
            split(o); show(o); return;
        }
        o->x += o->vx;
        int tx = o->hp & 0xFF;
        if (px8(o->x) <= tx) { show(o); return; }
        o->x = (o->x & ~0xFFFF) | tx << 8;
        o->aux = rd(T_REB + (unsigned)((tx - 0xA0) >> 4));       /* var3 = the rebuild index */
        o->y = (o->y & ~0xFFFF) | 0x5800;
        o->vy = 0x400;
        o->phase |= SUB;
    }
    if ((px8(o->y) & 0x0F) == 8) {                                /* drop a rebuild child */
        int s = child(o, px8(o->x), px8(o->y), R_COL | AN_7F, 0);
        if (s < 0) { show(o); return; }                           /* (no slot: MM3 waits) */
        W(O_TIMER + s, o->aux); W(O_AUX + s, 0);
        o->aux = (o->aux + 1) & 0xFF;
        if (px8(o->y) == 0x98) { o->fate = 2; return; }
    }
    o->y += 0x400;
    show(o);
}
static void shot(Obj *o)
{
    piece_common(o, b3w_row(B3W_T_CONTACT, RT_SHOT));
    o->x += o->vx; o->y += o->vy;
    int y = px(o->y), sx = px(o->x) - CAM_X;
    if (y < 0 || y >= 0xF0 || sx < 0 || sx > 255) { o->fate = 2; return; }
    b3w_anim_show(o, A_SHOT, R(0xF3));
}
static void body(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    if (R(O_TYPE + 8) != R(O_TYPE + o->slot) || (R(O_PHASE + 8) & 0x0F) != 2 || !(R(O_PHASE + 8) & E_LIVE)) { o->fate = 2; return; }
    o->x = (int32_t)(R(O_XPAGE + 8) << 16 | R(O_X + 8) << 8);
    o->y = (int32_t)((R(O_Y + 8) + 0x20) << 8);
    o->cls = (uint8_t)(0xD0 | b3w_row(B3W_T_CONTACT, RT_EYE));
    o->hitbox = (uint8_t)b3w_hitbox(0x18);
    o->hidden = 1;
}

static void ai(Obj *o)
{
    if (b3w_dying(o)) return;
    if (b3w_new_child(o)) return;
    if (o->slot == 8 || R(O_INDEX + o->slot) != 0xFF) { eye(o); return; }
    switch (o->phase & 0xE0) {
    case R_FLY: fly(o); break;
    case R_COL: column(o); break;
    case R_SHOT: shot(o); break;
    case R_BODY: body(o); break;
    default: o->fate = 2; break;
    }
}
/* The MM3 routine of the object in slot (deflect test via mm6_boss3w_routine, QA trace), -1 = not one of
 * Wily 2's (the body box is MM6's: -1) */
int b3w_devil_rt(int s)
{
    if (s < FIRST_SLOT || s > LAST_SLOT || R(0x51) || mm6_crossover_current() != MM6X_WILY3_FIRST + 1) return -1;
    if (en_slot_kind(s) != DEVIL) return -1;
    if (s == 8 || R(O_INDEX + s) != 0xFF) return RT_EYE;
    int r = R(O_PHASE + s) & 0xE0;
    return r == R_FLY ? RT_PIECE : r == R_COL ? 0xE2 : r == R_SHOT ? RT_SHOT : -1;
}
AiFn b3w_devil_ai(uint8_t type) { return type == DEVIL ? ai : NULL; }

/* ---- frame end: the body into CIRAM, the buffer free again ---- */
void b3w_devil_frame(int k)
{
    (void)k;
    uint8_t *m = en_stage_ram();
    m[6] = 0;
    if (!m[7] || R(O_TYPE + 8) != m[7] || !(R(O_PHASE + 8) & E_LIVE) || !b2w_locked(PAGE) || cyc_mod_isolated()) return;
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800) return;
    size_t nt = (size_t)(R(0xFA) & 1) * 0x400u;
    for (unsigned e = 0; e < 48; ++e) {
        unsigned a = (unsigned)(rd(T_EVEN + e) << 8 | rd(T_ODD + e)) - 0x2000u;
        uint8_t t[4] = {0, 0, 0, 0};
        if (m[e >> 3] & (1 << (e & 7))) {
            unsigned i = 4u * rd(T_IDX + e);
            for (unsigned j = 0; j < 4; ++j) t[j] = rd(T_TILES + i + j);
        }
        for (unsigned r = 0; r < 2; ++r) {
            size_t off = nt + a + r * 32u;
            if (off + 1 < len && (ci[off] != t[2 * r] || ci[off + 1] != t[2 * r + 1]))
                cyc_mod_ciram_upload(off, t + 2 * r, 2);
        }
    }
}
