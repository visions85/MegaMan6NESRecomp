/* MM4 enemies of Dust Man's stage (mm6_enemies_ai.h; owners of shared types:
 * tools/crossover/enemies/MM6_OBJECT_NOTES.md). This file owns $48 (also Skull), $73
 * (with its $74 pieces), $B4 (with its $B2 leaves). The stage's other types are
 * shared ones written elsewhere ($10 pharaoh, $46 / $56 / $5C drill, $42 ring, $A7
 * bright). Numbers: mm4/src bank3B.asm ($48 $A3FD, $B4 / $B2 $B622), bank3D.asm
 * ($73 $AFB7, $74 $B033).
 *
 * $5E (3D:$AEA3), the descending press of section 3 (screens 12-16): see press_driver. */
#include "mm6_enemies_ai.h"
#include "mm6_layer4.h"
#include <stddef.h>
#include <stdlib.h>

static int dx_player(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
static int anim_tick(const Obj *o, int id) { int n = en_anim_frames(o, id); return n ? en_anim_len(o, id) / n : 1; }

/* ---- $48 shield walker (3B:$A3FD) -------------------------------------------
 * Walks its spawn speed (2.00 px/f, toward the player at spawn) in 64-frame legs
 * (h$14: x+-12, y -11/0/+11; no gravity); a wall or the leg's end -> TURN (sub $77,
 * 7 frames x5): at its anim phase 6 it turns round and walks again (sub $76).
 * Shots from the front bounce, from behind they hurt (L_A436): MM6 class 3.
 * phase 0 walk / 1 turn (bit 7: started), timer = leg / anim counter. */
static void shield_walker(Obj *o)
{
    static const int8_t k_ys[3] = {-11, 0, 11};
    if (!(o->phase & 0x80)) { en_face_player(o); o->phase = 0x80; o->timer = 64; }
    o->cls = 0x30 | 4;
    if (o->phase & 1) {
        int t = o->timer++;
        en_anim(o, 0x77, t, 0);
        if (t >= 6 * anim_tick(o, 0x77)) { o->phase &= ~1; o->timer = 64; o->right ^= 1; en_anim(o, 0x76, 0, 1); }
    } else {
        en_anim(o, 0x76, R(0xF3), 1);
        o->vx = o->right ? 0x200 : -0x200;
        if (en_walk4(o, 12, k_ys, 3) || --o->timer <= 0) { o->phase |= 1; o->timer = 0; }
    }
    en_take_hits(o);
}

/* ---- $B4 leaf dropper (3B:$B622) and $B2 leaf (3B:$B66C) ---------------------
 * Invisible. While the player is within 32 px it sends a leaf at once and then every
 * 120 frames (MM4 also stops it while the Flash Stopper runs).
 * Leaf (sub $9E, shape $C0: 1 hp, contact 3): rises 3.00 px/f (entity_move_up_nofacing,
 * no terrain) for $B6DD[rnd & 3] = 42 / 53 / 64 / 53 frames, then flutters down 0.70
 * px/f (stops on the floor) swaying 0.35 px/f, 11 frames a leg, directions $B6E1
 * cycled from index 1 (left first): left, right, right, left, left, ...
 * dropper: timer = drop delay; leaf: phase $80 rising / $81 fluttering, timer =
 * frames left, aux = cycle index. */
enum { LF_RISE = 0x80, LF_FLUTTER };
static void leaf(Obj *o)
{
    static const uint8_t k_rise[4] = {42, 53, 64, 53};
    static const int8_t k_dir[4] = {-1, 1, 1, -1};
    o->cls = 0x10 | 3;
    o->hitbox = (uint8_t)en_hitbox(16, 16);
    en_anim(o, 0x9E, R(0xF3), 1);
    if (o->phase == LF_RISE) {
        if (!o->timer) o->timer = k_rise[en_rng4_mix(2, 3, -1) & 3];   /* ($E6 + $E7) & 3 */
        o->y -= 0x300;
        if (!--o->timer) { o->phase = LF_FLUTTER; o->timer = 11; o->aux = 0; o->vx = -0x59; }
    } else {
        if (!en_solid(en_tile_here(o, 0, 4))) o->y += 0xB3;
        o->x += o->vx;
        if (!--o->timer) {
            o->timer = 11;
            o->aux = (o->aux + 1) & 3;
            o->vx = k_dir[o->aux] * 0x59;
        }
    }
    en_take_hits(o);
}
static void leaf_dropper(Obj *o)
{
    if (o->phase >= LF_RISE) { leaf(o); return; }
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (dx_player(o) >= 32) return;
    if (o->timer) { --o->timer; return; }
    int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), 0);
    if (s < 0) return;
    W(O_PHASE + s, LF_RISE);
    o->timer = 120;
}

/* ---- $73 pillar assembler (3D:$AFB7) and $74 pieces (3D:$B033) ---------------
 * Invisible. 60 frames after it appears it sends four pieces, one every 21 frames
 * (subs $A5-$A8, from x -8 / +8 alternately, from y $E8 up at 2.00 px/f) and goes.
 * Piece i stops at the assembler's y + $B13C[i] (-8, -8, +8, +8), holds $B144[i]
 * (61, 41, 21, 1) frames there and goes, except the last: the CORE (sub $A9 at the
 * assembler's centre, 32x32, solid) whose anim settles at phase 12; 600 frames later
 * it breaks (sub $AA): at its anim phase 2 the four pieces reappear around it
 * ($B13C / $B140 offsets), wait 61 / 41 / 21 / 1 frames and fall 2.00 px/f off the
 * screen. Pieces and core are solid platforms (flags bit1), harmless (shape 0).
 * assembler: timer = start delay, aux = pieces sent, vx = spawn delay; piece: phase
 * $80 + i rising / $90 + i falling, timer = hold / pre-delay, aux = stop y; core:
 * phase $A0 / $A1 (breaking), timer = anim counter, vx = 600-frame countdown. */
enum { PC_RISE = 0x80, PC_FALL = 0x90, PC_CORE = 0xA0, PC_BREAK = 0xA1 };
static const int8_t k_pc_dy[4] = {-8, -8, 8, 8}, k_pc_dx[4] = {-8, 8, -8, 8};
static const uint8_t k_pc_hold[4] = {61, 41, 21, 1};
static void piece(Obj *o)
{
    o->cls = 0x50;
    W(O_INBOX + o->slot, 0);
    if (o->phase >= PC_CORE) {
        o->hitbox = (uint8_t)en_hitbox(32, 32);
        int t = o->timer;
        if (o->phase == PC_CORE) {
            int d = anim_tick(o, 0xA9);
            if (t < 12 * d) { o->timer++; en_anim(o, 0xA9, t, 0); return; }
            en_anim(o, 0xA9, 12 * d, 0);
            if (--o->vx > 0) return;
            o->phase = PC_BREAK; o->timer = 0;
            en_anim(o, 0xAA, 0, 0);
            return;
        }
        o->timer++;
        en_anim(o, 0xAA, t, 0);
        if (t != 2 * anim_tick(o, 0xAA)) return;
        for (int i = 3; i >= 0; --i) {
            int s = en_spawn(o->stage, o->kd->type, px(o->x) + k_pc_dx[i], px(o->y) + k_pc_dy[i], 0);
            if (s < 0) break;
            W(O_PHASE + s, PC_FALL + i); W(O_TIMER + s, k_pc_hold[i]);
        }
        o->fate = 2;
        return;
    }
    o->hitbox = (uint8_t)en_hitbox(16, 16);
    int i = o->phase & 3;
    en_anim(o, 0xA5 + i, 0, 1);
    if (o->phase >= PC_FALL) {
        if (o->timer && --o->timer) return;
        o->y += 0x200;
        return;
    }
    int y = px(o->y);
    if (y > o->aux) { o->y -= 0x200; if (px(o->y) > o->aux) return; }
    o->y = (int32_t)o->aux << 8;
    if (--o->timer > 0) return;
    if (i != 3) { o->fate = 2; return; }
    o->phase = PC_CORE; o->timer = 0; o->vx = 600;
    o->x -= 8 << 8; o->y -= 8 << 8;
    en_anim(o, 0xA9, 0, 0);
}
static void assembler(Obj *o)
{
    if (o->phase >= PC_RISE) { piece(o); return; }
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (o->timer < 60) { ++o->timer; return; }
    if (o->vx > 0) { --o->vx; return; }
    int i = o->aux;
    int s = en_spawn(o->stage, o->kd->type, px(o->x) + (i & 1 ? 8 : -8), 0xE8, 0);
    if (s < 0) { o->fate = 2; return; }
    W(O_PHASE + s, PC_RISE + i); W(O_TIMER + s, k_pc_hold[i]); W(O_AUX + s, px(o->y) + k_pc_dy[i]);
    o->vx = 20;                                           /* $15: 21 frames to the next */
    if (++o->aux == 4) o->fate = 2;
}

/* ---- $5E descending press (3D:$AEA3) --------------------------------------
 * MM4 (game mode 4): the driver redraws screen $18 into nametable B and drives
 * the whole view with its y: scroll_y = Y (nametable B while Y != 0), the IRQ
 * at line $C0 reloads the stage's row 24 + 2 px (handler $C1E9). So the top
 * 240 - Y lines show screen $18 (solid wall), then the stage from its row 0
 * (the pillars, rows 64-95 of ceiling and the breakable blocks below) pushed
 * down by $013E = 240 - Y (the press), and from line $C1 the stage's own
 * floor. Y starts at 0 (spawn y), dir up at 0.5 px/f (entity_vert_dispatch_raw,
 * fixed $F289 / $F269: wraps at 240), reversing every 128 frames: 0 -> $B0 ->
 * 0, the press 0..64 px down. It shadows the player's x (never culled).
 * Collision (fixed L_D552 / L_D3FD): every probe above the floor lines looks
 * up the stage at y - $013E; a probe that wraps above the press reads the
 * stage's bottom rows (solid). Here: dust_probe for every MM6 probe, the
 * same remap (a probe at y >= $C0 is the floor, unshifted: MM4 forces those
 * solid or reads the floor itself, and the floor rows are solid but screen
 * 12's entry ladder, which MM4 exempts from the forced-solid rule).
 * Crush (3A:$8058 -> L_8243): every frame the player (not hurt or dead) with
 * y < $B5 ($B7 sliding) whose probe h$3E (x, y - 4 / y + 4; sliding h$3F:
 * x, y + 5) finds a solid cell in the shifted stage dies.
 * Stage RAM (zero on entry): DU_* below; the layer + crush run while DU_ON. */
#define DUST_STAGE 21
enum { DU_ON, DU_Y, DU_YSUB, DU_UP, DU_TIMER, DU_LINE, DU_SLOT };
static void press_driver(Obj *o)
{
    uint8_t *r = en_stage_ram();
    int x, y; en_player_pos(&x, &y);
    o->hidden = 1; o->cls = 0;
    o->x = (int32_t)x << 8; o->y = 120 << 8;
    W(O_INBOX + o->slot, 0);
    if (!(o->phase & 1)) {
        o->phase = 1;
        r[DU_ON] = 1; r[DU_Y] = 0; r[DU_YSUB] = 0; r[DU_UP] = 1; r[DU_TIMER] = 0x80; r[DU_SLOT] = (uint8_t)(o->slot + 1);
    } else if (r[DU_SLOT] != o->slot + 1 || !r[DU_ON]) {
        return;
    } else {
        int sub = r[DU_YSUB], py = r[DU_Y];
        if (r[DU_UP]) {                                   /* $F289: SBC; underflow -> -$10 */
            sub -= 0x80; if (sub < 0) { sub += 0x100; --py; }
            if (py < 0) py = (py + 0x100 - 0x10) & 0xFF;
        } else {                                          /* $F269: ADC; >= $F0 -> +$10 */
            sub += 0x80; if (sub > 0xFF) { sub -= 0x100; ++py; }
            if (py >= 0xF0) py = (py + 0x10) & 0xFF;
        }
        r[DU_Y] = (uint8_t)py; r[DU_YSUB] = (uint8_t)sub;
        if (!--r[DU_TIMER]) { r[DU_UP] ^= 1; r[DU_TIMER] = 0x80; }
    }
    r[DU_LINE] = r[DU_Y] ? (uint8_t)(0x100 - (r[DU_Y] + 0x10)) : 0;   /* $AF0F: -(Y + 16) */
    /* the picture: screen $18 above, MM6's y scroll = Y (0: the stage alone), then from
     * line 194 the stage's own rows at the camera x (MM4's $C1E9 at line $C0: $2006 with
     * the coarse x, then $2005) as a mod-written split; the NMI runs the sound driver */
    Mm6x4Layer l = {.top = r[DU_Y] != 0, .y = r[DU_Y], .screen = 0x18,
                    .nsplit = 1, .split = {{.line = 194, .layer = 0, .y = 194, .cam = 1}}};
    mm6x4_layer(o->stage, &l);
}
/* fixed L_D552 / L_D3FD for every MM6 terrain probe (y = screen y 0-239) */
static int dust_probe(int x, int y)
{
    (void)x;
    const uint8_t *r = en_stage_ram();
    int line = r[DU_LINE];
    if (!r[DU_ON] || !line || y >= 0xC0) return y;
    y -= line;
    if (y < 0) y += 0x100;                                /* above the press: the stage's rows 12-15 */
    return y > 239 ? 239 : y;
}
/* 3A:$8058: the player inside the shifted stage dies (L_8243) */
static void press_crush(void)
{
    const uint8_t *r = en_stage_ram();
    if (!r[DU_ON] || !r[DU_LINE] || !mm6x4_layer_shown() || R(0x95) || (int8_t)R(O_HP + 0) < 0 || R(O_TYPE + 0) != 0x04) return;
    int x, y; en_player_pos(&x, &y);
    int slide = R(O_HITBOX + 0) == 0x03, lim = slide ? 0xB7 : 0xB5;   /* MM6's slide hitbox */
    if (y >= lim) return;
    static const int8_t k_dy[2][2] = {{-4, 4}, {5, 5}};
    for (int i = 0; i < 2; ++i) {
        int py = dust_probe(x, y + k_dy[slide][i]);
        if (en_solid(en_tile(DUST_STAGE, x, py))) { W(O_HP + 0, 0x80); return; }   /* MM6 runs its death */
    }
}

AiFn mm6_ai4_dust(uint8_t mm4)
{
    switch (mm4) {
    case 0x48: return shield_walker;
    case 0x5E: return press_driver;
    case 0x73: return assembler;
    case 0xB4: return leaf_dropper;
    default: return NULL;
    }
}
void mm6_tick4_dust(void)
{
    int page = R(0x57);                                   /* MM4 screens 12-16 = MM6 pages 12-16 */
    if (page < 12 || page > 16) en_stage_ram()[DU_ON] = 0;   /* MM4 resets $013E on section loads */
    mm6x4_layer_probe(DUST_STAGE, dust_probe);
    press_crush();
}
