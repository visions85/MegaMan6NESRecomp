/* [H5] Set pieces of Mega Man 5's Dark Man stages (crossover 68-71), registered with D5a's castle framework
 * (en5x_h5_kind, mm6_enemies5x.h; b5w_h5_ai, mm6_boss5w.h). Wily 3's hub is mm6_wily5h.c (its pads and the
 * return orb are drawn there, not kinds: en5x_h5_kind answers -1 for $AF / $B0 / $B3).
 *
 * Dark Man 3 ($0A, k 70): the block snake $4A (05:$A53D) / $4B (05:$A5FE), screens $0F and $19 at
 * (38,E8) / (68,E8). MM5's head writes metatile $9C (F:$D8A2) into its 16x16 cell every 16 frames, records
 * it in the $06C0 list (collision) and steps 16 px along the path 05:$A77D (count, direction: 8 up, 1 right,
 * 4 down, 0 end; index 0 on screen $0F, $26 elsewhere). The tail waits 160 frames and walks the same path,
 * erasing (metatile 0). Measured in the MM5 port (frame log, screen $0F): head spawned at frame f, block n
 * written at f + 17 + 16n, erased at f + 160 + 16n (each block lives 143 frames). Here each block is a child
 * object of the head (type $4A, phase SN_BLOCK, class 0), hidden, solid TERRAIN through MM6's probe
 * (mm6_set5_probe from 3E:DA11, mm6.x4.layer-probe: as MM5's $06C0 list, for the player, enemies and shots;
 * class-5 objects were tried first: the player stands 1 px into such a box, so the next block of a row
 * stopped him like a wall, and the row under Dark Man 3's pipes, screen $0F, caught his head), its cell drawn into the
 * nametable every frame (metatile $9C of the screen's tile bank), the stage's own cell drawn back when its
 * 143 frames are up. The tail ($4B) does nothing (the blocks time themselves). The framework never culls
 * $4A / $4B off the screen (MM5 fixed $E057), so the snake runs on while the player lags behind.
 *
 * Dark Man 1 ($08, k 68): the appearing blocks $4C (1D:$BA7D), screens $11 / $12 at (80,80). 60 frames
 * after it appears the controller starts a 60-frame cycle (first group 120 frames after it appeared): each
 * cycle spawns a group of blocks from the table 1D:$BAF6 (x, y, flag: 1 = the next entry is in the same
 * group, 0 = the group ends, $FF = it ends and the table starts again; start index 1D:$BAE3 + screen), each
 * with sound $39. A block is MM5 type $01 (AI: RTS, 1C:$8A63), anim $B9, flags $82 (solid), shape 0; it is
 * gone 119 frames after it appeared (MM5 port frame log). Here: children of the controller (type $4C, phase
 * BL_BLOCK) with that anim, class 5.
 *
 * Dark Man 1's $5C (1C:$9C8A, screen $14) is an enemy (it homes in on the player and circles him), not a set
 * piece: left to E5 (ordinary castle enemies).
 *
 * State: the objects' own fields (phase, timer, aux, hp, vy) in NES RAM; nothing here is static. */
#include "mm6_enemies5x.h"
#include "mm6_boss5w.h"
#include "mm6_crossover4.h"
#include "mm6_crossover5.h"
#include "mm6_music.h"
#include "mm6_set5.h"
#include "cyc_mod.h"
#include "cyc_core.h"
#include <stddef.h>

enum { K_DM1 = MM6X_DARK5_FIRST, K_DM3 = MM6X_DARK5_FIRST + 2 };
enum { SN_INIT = 0, SN_RUN = 1, SN_DONE = 2, SN_RUN0 = 3, SN_BLOCK = 0x40 };   /* [G1] SN_RUN0: on its first cell */
enum { SN_EARLY = 10 };   /* [G1] a cell is solid 10 frames before its BG block: the head ($02 at arrival + 6) */
enum { BL_INIT = 0, BL_WAIT = 1, BL_CYCLE = 2, BL_BLOCK = 0x40 };
enum { SN_LIFE = 144, BL_LIFE = 120 };   /* counted down from the spawn frame: present 143 / 119 frames as MM5 */

int en5x_h5_kind(int k, int type, En5xAnim *extra, int cap)
{
    if (k == K_DM3 && (type == 0x4A || type == 0x4B)) return 0;              /* BG art: no sprite */
    if (k == K_DM1 && type == 0x4C) {                                          /* the blocks: type $01's anim $B9 */
        if (cap < 1) return 0;
        extra[0].type = 0x01; extra[0].sub = 0xB9; extra[0].id = 0xB9;
        return 1;
    }
    return -1;
}

static int mm5_screen(const Obj *o)
{
    const M4Layout *l = mm6x5_layout(mm6x_mm5_stage(o->stage));
    int page = px(o->x) >> 8;
    return l && page >= 0 && page < l->pages ? l->screen[page] : -1;
}

/* ---- Dark Man 3: the block snake ---- */
/* [G1] the cells: en_put_cell (it now writes a next-page cell where MM6 shows it; H5 had its own copy here) */
static void snake_cell(const Obj *o, int block)
{
    int x = px(o->x), y = px(o->y), s = mm6x_mm5_stage(o->stage);
    uint8_t tiles[4], pal = 0;
    if (block) {
        int tb = mm6x5_block_bank(s, mm5_screen(o));
        if (tb < 0) return;
        for (int t = 0; t < 4; ++t) tiles[t] = b5w_rd((unsigned)tb, 0xAD00u + 0x100u * (unsigned)t + 0x9Cu);   /* metatile $9C */
        pal = b5w_rd((unsigned)tb, 0xB100u + 0x9Cu) & 3;
    } else if (mm6x5_cell(s, x >> 8, (x & 255) >> 4, y >> 4, tiles, &pal) < 0) return;
    en_put_cell(x, y, tiles, pal);
}
/* [G1] Traced in the MM5 port (screen $0F, the player put on the tail's cell under the head): the head ($4A) is
 * a solid object from 6 frames after it arrives on a cell (05:$A5E6: anim phase 2 -> flags $0528 | $02) until it
 * leaves (16 frames after arriving), when it writes the BG block there (05:$A57D). A player standing on the cell
 * below rises onto it from the frame after: y = its top - 12 + 9, + 4, + 0 on three frames (D4 -> CD -> C8 -> C4,
 * and again C4 -> BD -> B8 -> B4 at the next cell; MM5 yvel $FD.00 meanwhile). Here: the block child is spawned
 * at arrival + 6 (SN_EARLY frames before its picture), and while the player's body is in it from above, it is not
 * terrain to MM6 (its snap / crush check would act) and puts him at those offsets (aux = the step). */
static int lift(Obj *b)                    /* 1: not solid (aux 1-2 pushed, 4 entered from below; 3 done) */
{
    int x, y, bx = px(b->x), by = px(b->y);
    en_player_pos(&x, &y);
    int feet = y + 12, head = y - 12;
    if (R(0x03A0) == 0 || x < bx - 8 - 7 || x > bx + 7 + 7 || feet <= by - 8 || head > by + 7) { b->aux = 0; return 0; }
    if (y >= by && (!b->aux || b->aux == 4)) { b->aux = 4; return 1; }   /* (came in from below: not pushed, not solid) */
    static const int8_t k_off[3] = {9, 4, 0};                      /* measured, see above */
    int k = b->aux < 3 ? b->aux : 2;
    W(O_Y, (uint8_t)(by - 8 - 12 + k_off[k])); W(O_YSUB, 0);
    W(0x05C8, 0); W(0x05B1, 0);                                    /* (MM6's fall speed: he is put there) */
    b->aux = k + 1;
    return k < 2;
}
static void snake_load(Obj *o)                     /* 05:$A5BE: the next (count, direction) */
{
    o->hp = b5w_rd(0x05, 0xA77Du + (unsigned)o->aux);
    o->vy = b5w_rd(0x05, 0xA77Eu + (unsigned)o->aux);
    o->aux += 2;
    if (o->vy == 0) o->phase = SN_DONE;
}
static void snake(Obj *o)
{
    o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
    if (o->stage != K_DM3) return;
    if (o->phase == SN_BLOCK) {
        o->cls = 0; o->hitbox = (uint8_t)en_hitbox(16, 16);  /* terrain: mm6_set5_probe */
        if (--o->timer <= 0) { snake_cell(o, 0); o->fate = 2; return; }
        lift(o);                                               /* [G1] (aux: mm6_set5_probe) */
        if (o->timer <= SN_LIFE) snake_cell(o, 1);             /* [G1] the BG block from the head's leaving */
        return;
    }
    if (o->kd->type != 0x4A || o->phase == SN_DONE) return;   /* the tail: the blocks time themselves */
    if (o->phase == SN_INIT) {
        o->aux = mm5_screen(o) == 0x0F ? 0 : 0x26;
        o->timer = 17; o->phase = SN_RUN0;
        snake_load(o);
        o->x = (int32_t)((px(o->x) & ~15) + 8) << 8; o->y = (int32_t)((px(o->y) & ~15) + 8) << 8;
        return;
    }
    if (--o->timer == SN_EARLY + (o->phase == SN_RUN0)) {     /* [G1] arrival + 6 (first cell: the spawn + 6) */
        int j = en_spawn(o->stage, 0x4A, px(o->x), px(o->y), 0);
        if (j >= 0) { W(O_PHASE + j, SN_BLOCK); W(O_TIMER + j, SN_LIFE + SN_EARLY); W(O_AUX + j, 0); }
    }
    if (o->timer > 0) return;
    o->timer = 16; o->phase = SN_RUN;
    int d = o->vy;
    if (d & 8) o->y -= 16 << 8;
    if (d & 4) o->y += 16 << 8;
    if (d & 1) o->x += 16 << 8;
    if (d & 2) o->x -= 16 << 8;
    if (--o->hp <= 0) snake_load(o);
}

/* ---- Dark Man 1: the appearing blocks ---- */
static void blocks(Obj *o)
{
    if (o->phase == BL_BLOCK) {
        int w, h;
        b5w_shape_box(0, &w, &h);
        o->cls = 0x50; o->hitbox = (uint8_t)en_hitbox(w, h); W(O_INBOX + o->slot, 0);
        en_anim(o, 0xB9, BL_LIFE - o->timer, 0);
        if (--o->timer <= 0) o->fate = 2;
        return;
    }
    o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
    if (o->stage != K_DM1) return;
    if (o->phase == BL_INIT) {
        int sc = mm5_screen(o);
        o->aux = sc >= 0 ? b5w_rd(0x1D, 0xBAE3u + (unsigned)sc) : 0;
        o->hp = o->aux;                              /* the table's start ($0498) */
        o->timer = 60; o->phase = BL_WAIT;
        return;
    }
    if (--o->timer > 0) return;
    o->timer = 60;
    if (o->phase == BL_WAIT) { o->phase = BL_CYCLE; return; }
    for (int n = 0; n < 16; ++n) {                   /* 1D:$BAA7 */
        unsigned i = (unsigned)(uint8_t)o->aux;
        int x = b5w_rd(0x1D, 0xBAF6u + i), y = b5w_rd(0x1D, 0xBAF7u + i), f = b5w_rd(0x1D, 0xBAF8u + i);
        int j = en_spawn(o->stage, 0x4C, (px(o->x) & ~255) + x, y, 0);
        if (j >= 0) { W(O_PHASE + j, BL_BLOCK); W(O_TIMER + j, BL_LIFE); mm6_music_mm5_sfx(0x39); }
        o->aux = (int)i + 3;
        if (f == 0) break;
        if (f & 0x80) { o->aux = (uint8_t)o->hp; break; }
    }
}

/* a block: phase SN_BLOCK, class 0, timer > 0, at a cell centre (the head snaps itself to one) */
int mm6_set5_probe(void)
{
    if (mm6_crossover_current() != K_DM3 || cyc_mod_isolated()) return 0;
    int x = R(0x4F) << 8 | R(0x4D), y = R(0x4E);
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        if (!R(O_TYPE + s) || R(O_PHASE + s) != SN_BLOCK || R(O_CLASS + s) != 0 || !R(O_TIMER + s)) continue;
        if (R(O_AUX + s) == 1 || R(O_AUX + s) == 2 || R(O_AUX + s) == 4) continue;   /* [G1] the player in it (lift) */
        int bx = R(O_XPAGE + s) << 8 | R(O_X + s), by = R(O_Y + s);
        if ((bx & 15) != 8 || (by & 15) != 8 || R(O_YPAGE + s)) continue;
        if ((x >> 4) == (bx >> 4) && (y >> 4) == (by >> 4)) {
            if (R(0x11) < 1) W(0x11, 1);
            W(0x13, 0);
            return 1;
        }
    }
    return 0;
}

AiFn b5w_h5_ai(uint8_t type)
{
    if (type == 0x4A || type == 0x4B) return snake;
    if (type == 0x4C) return blocks;
    return NULL;
}
