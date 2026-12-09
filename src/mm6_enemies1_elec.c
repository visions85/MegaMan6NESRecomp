/* Mega Man 1 enemies of Elec Man's stage (crossover stage 36, MM1 stage 4): AIs by
 * MM1 type, and the stage tick. Framework and conventions: mm6_enemies_ai.h (MM1
 * section); template: the Met in mm6_enemies1_guts.c; shared types (bullets, the
 * Watcher spark $2B): mm6_enemies1_common.c.
 *
 * Also the MM1 helpers the other E2 files (mm6_enemies1_fire.c, _ice.c, _guts.c) use
 * (mm6e2_*): MM1's renderer step, the multi-spawner records, list-style spawns and the
 * one-frame "ghost" of an object whose MM1 type changes.
 *
 * MM1 changes an object's type in place ($06 Watcher <-> $2A open Watcher, Crazy Razy's
 * parts); here each MM1 type is its own kind (its own anim), so the new type is spawned
 * at the same place with the old one's state, and the old one stays drawn one more frame
 * as a harmless ghost (no gap in the picture whatever the slot order), then goes. */
#include "mm6_enemies_ai.h"
#include "mm6_music.h"
#include <stdlib.h>

/* ---- shared E2 helpers --------------------------------------------------------- */
/* MM1's renderer (fixed $D2F8 advance_anim_counters): anim_frame = slot << 4 | tick; the
 * type's frame list (06:$8770 + 2 * type) starts with (last slot << 4) | rate. The slot
 * shown is the one before the advance; invisible or frozen objects do not advance. */
static unsigned list1(int t) { return en1_rd(6, 0x8770u + 2u * (unsigned)t) | (unsigned)en1_rd(6, 0x8771u + 2u * (unsigned)t) << 8; }
int mm6e2_anim_next(int type, int f)
{
    int b = en1_rd(6, list1(type)), rate = b & 0x0F, last = b & 0xF0;
    if ((f & 0x0F) < rate) return (f + 1) & 0xFF;
    return (f & 0xF0) >= last ? 0 : (f & 0xF0) + 0x10;
}
int mm6e2_anim_draw(Obj *o, int f)
{
    en_hold(o, (f >> 4) & 0x0F);
    return o->hidden || en1_frozen(o) ? f : mm6e2_anim_next(o->kd->type, f);   /* frozen: MM1's renderer holds it */
}
/* MM1 player_dx_and_face (fixed): faces the player (right when he is right of it or level),
 * returns |dx| & $FF as MM1 does */
int mm6e2_face(Obj *o)
{
    int x, y; en_player_pos(&x, &y); (void)y;
    int d = x - px(o->x);
    o->right = d >= 0;
    return abs(d) & 0xFF;
}
/* the player's y as MM1 has it: MM1 stands him 16 px above the floor (platform snap top - $10),
 * MM6 12 (PLAYER_FEET) */
int mm6e2_player_y(void) { int x, y; en_player_pos(&x, &y); (void)x; return y - 4; }
/* An object made as MM1's spawner does it (spawn_init_entity F:$D9D7): the type's flags
 * 06:$A380 (bit6 facing), velocity row 06:$A3C6, anim_ctrl 06:$A40C (O_TIMER), hp 20.
 * The class is the AI's (en_spawn's children are contact-only). -1: no free slot. */
int mm6e2_spawn_listed(int stage, int type, int x, int y)
{
    int f = en1_rd(6, 0xA380u + (unsigned)type);
    int s = en_spawn(stage, (uint8_t)type, x, y, (f & 0x40) != 0);
    if (s < 0) return -1;
    int yv, xv;
    en1_row_raw(en1_rd(6, 0xA3C6u + (unsigned)type), &yv, &xv);
    en_set_speed(s, xv, -yv);
    W(O_TIMER + s, en1_rd(6, 0xA40Cu + (unsigned)type));
    return s;
}
/* MM1 multi-spawner records (y $FF; spawner_record_setup F:$DA4E, multi_spawner_tick
 * F:$DB02): the record's object becomes the spawner (aux bit5, hidden, harmless): MM1's $91
 * countdown in timer, the list offset $8F in phase. Type $06 starts at offset 4 after $7E
 * frames, the others at once; each entry (delay to the next, x from the camera, y) spawns
 * the type as the spawner does (list flags, row, ctrl); delay 0 ends the list (aux bit6:
 * then it only sits there, so the record is not crossed again). No free slot: the entry is
 * retried when the countdown wraps (255 frames), as MM1. The lists: F:$DB53 types, F:$DB57
 * pointers. Returns 1 when o is a spawner (the AI is done). */
int mm6e2_multi_spawner(Obj *o)
{
    if (!(o->aux & 0x20)) {
        if ((px(o->y) & 0xFF) != 0xFF) return 0;
        o->aux = 0x20;
        o->timer = o->kd->type == 0x06 ? 0x7E : 1;
        o->phase = o->kd->type == 0x06 ? 4 : 0;
        o->vx = o->vy = 0;
    }
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (o->aux & 0x40) return 1;
    o->timer = (o->timer - 1) & 0xFF;
    if (o->timer) return 1;
    unsigned list = 0;
    for (unsigned i = 0; i < 4; ++i)
        if (en1_rd(7, 0xDB53u + i) == o->kd->type) list = en1_rd(7, 0xDB57u + 2 * i) | (unsigned)en1_rd(7, 0xDB58u + 2 * i) << 8;
    if (!list) { o->aux |= 0x40; return 1; }
    unsigned a = list + (unsigned)o->phase;
    int delay = en1_rd(7, a), xo = en1_rd(7, a + 1), y = en1_rd(7, a + 2);
    if (mm6e2_spawn_listed(o->stage, o->kd->type, CAM_X + xo, y) < 0) return 1;
    o->phase = (o->phase + 3) & 0xFF;
    o->timer = delay;
    if (!delay) o->aux |= 0x40;
    return 1;
}
/* MM1 changes the type in place: spawn `type` here with o's speeds, facing and sub-pixels
 * (the caller sets its timer / phase / aux after); o becomes a ghost (mm6e2_ghost). -1: no
 * slot (o is left as it was). */
int mm6e2_morph(Obj *o, int type)
{
    int k = en_spawn(o->stage, (uint8_t)type, px(o->x), px(o->y), o->right);
    if (k < 0) return -1;
    en_set_speed(k, o->vx, o->vy);
    W(O_XSUB + k, o->x); W(O_YSUB + k, o->y);
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    return k;
}
/* the ghost: drawn this frame as it was, harmless; gone on its next frame */
int mm6e2_ghost(Obj *o, int marked)
{
    if (!marked) return 0;
    o->cls = 0; o->hidden = 1; o->fate = 2;
    W(O_INBOX + o->slot, 0);
    return 1;
}

/* ---- $06 Watcher (closed) / $2A Watcher (open) ------------------------------------ */
/* aux: $FF = ghost (morphed); bit7 = first frame after a morph: bit6 activated, bits 0-4 hp
 * (the new object's framework init cleared both); bit5 = the multi-spawner (above). */
enum { WA_GHOST = 0xFF, WA_INIT = 0x80, WA_ACT = 0x40 };
static void watcher_init(Obj *o)
{
    if ((o->aux & WA_INIT) && o->aux != WA_GHOST) {
        o->hp = o->aux & 0x1F;
        en1_set_activated(o, (o->aux & WA_ACT) != 0);
        o->aux = 0;
    }
}
static int watcher_morph(Obj *o, int type, int frame)
{
    int k = mm6e2_morph(o, type);
    if (k < 0) return 0;
    W(O_TIMER + k, o->timer); W(O_PHASE + k, frame);
    W(O_AUX + k, WA_INIT | (en1_activated(o) ? WA_ACT : 0) | (o->hp & 0x1F));
    o->aux = WA_GHOST;
    return 1;
}

/* $06 (05:$AD28 ai_riser). Spawned by the multi-spawner records only (screens 3, 4, 9, $0B:
 * list F:$DB6A from offset 4, first after $7E frames, then (cam+$58, 8) +2 (cam+$A8, $E0)
 * +$30 (cam+$38, 8) +$30 (cam+$C8, $E0) +$18 (cam+$50, 8) +$18 (cam+$98, $E0)). Closed (anim
 * slot 0): drifts toward the player's y at 0.625 px/f (rows 05:$AD73); while |dy| >= $28 its
 * anim is held closed, within $28 it opens (slots 0, 1: 9 frames each, rate 8) and at slot 2
 * becomes $2A. Activated (it fled): held closed, it keeps going until a screen edge. Flags
 * $06: floater, shootable (20 = every weapon kills it but the Ice Slasher), contact 4. */
static void ai_watcher(Obj *o)
{
    if (mm6e2_ghost(o, o->aux == WA_GHOST)) return;
    if (mm6e2_multi_spawner(o)) return;
    watcher_init(o);
    int f = o->phase;
    if (!(f & 0xF0)) {
        if (en1_activated(o)) f = 0;                          /* riser_hold */
        else {
            int dy = mm6e2_player_y() - px(o->y), i = dy >= 0 ? 0 : 2;
            int yv = (int16_t)(en1_rd(5, 0xAD73u + (unsigned)i) | en1_rd(5, 0xAD74u + (unsigned)i) << 8);
            o->vy = -yv;
            if (abs(dy) >= 0x28) f = 0;
        }
    }
    o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
    if (en_take_hits(o) == 2) return;
    en1_motion(o, 0, 0, 0);
    if (o->fate) return;
    o->phase = mm6e2_anim_draw(o, f);
    if (f == 0x20 && !watcher_morph(o, 0x2A, 0)) o->phase = f; /* riser_motion: open, become $2A (no slot: retry) */
}

/* $2A (05:$B8AF ai_watcher): faces the player; |dy| >= $28: closes again ($06 at anim slot 3).
 * Its clock (timer, kept from the $06) counts to $10; there, with |dy| < $1C, two $2B sparks
 * at y -20 / +20 run at 4.0 px/f toward its facing, and it flees: y speed reversed and
 * doubled, activated (so it stays closed), as $06 at slot 3. Hitbox 16x48, contact 3. */
static void ai_watcher_open(Obj *o)
{
    if (mm6e2_ghost(o, o->aux == WA_GHOST)) return;
    watcher_init(o);
    mm6e2_face(o);
    int dy = abs(mm6e2_player_y() - px(o->y)) & 0xFF;
    o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
    if (en_take_hits(o) == 2) return;
    en_hold(o, 0);
    if (dy >= 0x28) { watcher_morph(o, 0x06, 0x30); return; }
    if (o->timer == 0x10) {
        if (dy < 0x1C) {
            for (int i = 1; i >= 0; --i) {
                int k = en_spawn(o->stage, 0x2B, px(o->x), px(o->y) + (int8_t)en1_rd(5, 0xB91Fu + (unsigned)i), o->right);
                if (k < 0) break;
                en_set_speed(k, 0x400, 0);
            }
            o->vy = -2 * o->vy;                               /* negate_y_velocity, ASL / ROL */
            en1_set_activated(o, 1);
            watcher_morph(o, 0x06, 0x30);
            return;
        }
    } else o->timer = (o->timer + 1) & 0xFF;
    en1_motion(o, 0, 0, 0);
}

/* ---- $0C / $19 / $24 / $25 beams (05:$B3B0 ai_blinker) ------------------------------ */
/* Spawned invisible (flags $20) with their ctrl as the first delay ($0C / $25 $3F, $24 $20,
 * $19 1); then visible for $3F frames (flags $02: contact 4, shots pass), invisible for $50.
 * On Elec Man's stage the even types ($0C, $24: the long beams) play sound $13 as they
 * appear. $0C is also Fire Man's nozzle beam (mm6_ai1_fire). Phase bit0 = visible; aux =
 * the anim frame (it only advances while drawn). */
static void ai_beam(Obj *o)
{
    int vis = o->phase & 1, snd = 0;
    o->timer = (o->timer - 1) & 0xFF;
    if (!vis) {
        if (!o->timer) { vis = 1; o->timer = 0x3F; snd = !(o->kd->type & 1) && o->stage == 36; }
    } else if (!o->timer) { vis = 0; o->timer = 0x50; }
    o->phase = vis;
    W(O_INBOX + o->slot, 0);
    o->hidden = !vis;
    o->cls = vis ? (uint8_t)(0xD0 | (o->kd->contact & 0x0F)) : 0;
    en1_motion(o, 0, 0, 0);
    if (snd) mm6_music_mm1_sfx(0x13);
    o->aux = mm6e2_anim_draw(o, o->aux);
}

/* ---- $2B Watcher spark (05:$B6C3 motion only) ---------------------------------------- */
/* Contact 3, shots pass; ai_watcher_open sets its speed (4.0 along its facing, no y) and
 * phase 0 (a floater: gone at a screen edge); its anim loops. */
static void ai_spark(Obj *o)
{
    en_loop_all(o);
    W(O_INBOX + o->slot, 0);
    en1_motion(o, o->phase & (EN1_F_GRAVITY | EN1_F_TILE), 0, 0);
}

AiFn mm6_ai1_elec(uint8_t mm1)
{
    switch (mm1) {
    case 0x06: return ai_watcher;
    case 0x2A: return ai_watcher_open;
    case 0x2B: return ai_spark;
    case 0x0C: case 0x19: case 0x24: case 0x25: return ai_beam;
    default: return NULL;
    }
}

void mm6_tick1_elec(void) {}
