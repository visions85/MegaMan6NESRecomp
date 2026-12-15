/* Mega Man 2 enemies: Metal Man's and Crash Man's stages (Pierobot, Press, Blocky, Mole, Met, rail lift, sky palette).
 * Framework and helpers: mm6_enemies_ai.h.
 *
 * Parent/child links: a child's slot is kept in the parent's aux (or the
 * parent's in the child's), together with the linked object's MM6 type id
 * (timer or vx), so a link is valid only while that slot still holds the same
 * kind and points back (a dead object's slot becomes an explosion or item). */
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mm6_music.h"
#include <stdlib.h>

/* MM2 PRG offsets (bank 0E) of tables read at runtime */
#define MM2_RAIL_OFFSETS 0x39B25u      /* rail_platform_path_offset_table[3] */
#define MM2_RAIL_LENS    0x39B3Cu      /* rail_platform_path_len_table[3] */
#define MM2_RAIL_TARGET  0x39B43u      /* rail_platform_path_data: (target, dir) pairs */
#define MM2_RAIL_WILY    0x39BBBu      /* rail_platform_wily_path_data: the same for paths 3-6 */
#define MM2_SKY_PALETTES 0x3B629u      /* stage_palette_entries: 8 bytes per screen $0A-$0C */

static int type_of(int slot) { return R(O_TYPE + slot); }
static void kill_slot(int s) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF); }
/* indestructible: drop weapon hits */
static void ignore_hits(Obj *o) { W(O_INBOX + o->slot, 0); }
static void set_pos(int s, int x, int y)
{
    W(O_XPAGE + s, x >> 8); W(O_X + s, x); W(O_XSUB + s, 0);
    W(O_YPAGE + s, y < 0 ? 0xFF : 0); W(O_Y + s, y); W(O_YSUB + s, 0);
}
/* ---- Metal Man ---------------------------------------------------------- */
/* $29 Gear. phase 0: wait 62 frames, drop a Pierobot (aux = its slot, timer =
 * its type); 1-4: the Pierobot reached it (4 frames); 5: carrying it, falling;
 * 6: rolling at the player; 7 / 8: Pierobot lost, rolls slowly (7 with gravity). */
static int gear_pb_valid(Obj *o)
{
    int pb = o->aux;
    return pb >= FIRST_SLOT && pb <= LAST_SLOT && type_of(pb) == o->timer && R(O_AUX + pb) == o->slot;
}
static void gear_release(Obj *o)
{
    if (o->phase >= 1 && o->phase <= 6 && gear_pb_valid(o)) {
        W(O_PHASE + o->aux, 2);
        en_set_speed(o->aux, 0, -0x2D4);
    }
}
static void ai_gear(Obj *o)
{
    en_loop_all(o);
    if (en_take_hits(o) == 2) { gear_release(o); return; }
    if (o->phase == 0) {
        if (++o->timer >= 62) {
            int j = en_spawn(o->stage, 0x2A, px(o->x), 8, o->right);
            if (j >= 0) {
                W(O_AUX + j, o->slot); W(O_TIMER + j, type_of(o->slot));
                o->aux = j; o->timer = type_of(j); o->phase = 1;
            } else o->timer = 61;
        }
        return;
    }
    if (o->phase <= 6 && !gear_pb_valid(o)) {                 /* Pierobot died or left */
        o->phase = o->phase >= 5 ? 7 : 8;
        o->vx = o->right ? 0xA3 : -0xA3;
    }
    if (o->phase >= 1 && o->phase <= 4) {
        int pb = o->aux;
        if ((uint8_t)(px(o->y) - px(en_get_y(pb))) < 32) { en_set_speed(pb, 0, -0x2D4); o->phase++; }
    }
    if (o->phase == 5 || o->phase == 6) {                     /* the Pierobot rides on top */
        int pb = o->aux;
        set_pos(pb, px(o->x), px(o->y) - 32);
        en_set_speed(pb, 0, 0);
        W(O_PHASE + pb, 1);
    }
    if (o->phase >= 5 && o->phase != 8) en_gravity(o);
    int32_t x0 = o->x;
    int landed = en_move_terrain(o, 15, 14);
    if (o->phase == 5 && landed) {
        en_face_player(o);
        o->vx = o->right ? 0x147 : -0x147;
        o->phase = 6;
    } else if (o->vx && o->x == x0) { o->right = !o->right; o->vx = -o->vx; }
    if (en_offscreen(o)) gear_release(o);
}

/* $2A Pierobot: falls onto its gear (aux = gear slot, timer = gear type);
 * phase 1 = riding (the gear places it), 2 = released (hop and fall). */
static void ai_pierobot(Obj *o)
{
    en_loop_all(o);
    if (en_take_hits(o) == 2) return;
    if (o->phase == 1) {
        int g = o->aux;
        if (g >= FIRST_SLOT && g <= LAST_SLOT && type_of(g) == o->timer) o->right = (R(O_FLAGS + g) & 0x40) != 0;
        else { o->phase = 2; o->vy = -0x2D4; }
        if (o->phase == 1) return;
    }
    en_gravity(o);
    en_move_free(o);
}

/* $30 Press: drops when the player is under it, rests 43 frames (with the
 * shaft collider $52), rises back to the ceiling. */
static void ai_press(Obj *o)
{
    en_shield(o);                                             /* MM2 flags $83, every weapon 0: shots bounce off */
    ignore_hits(o);
    en_hold(o, 0);
    switch (o->phase) {
    case 0: {
        int x, y; en_player_pos(&x, &y);
        en_face_player(o);
        if (abs(x - px(o->x)) < 40) { o->vy = 0x40; o->phase = 1; }
        break;
    }
    case 1:
        en_gravity(o);
        if (en_move_terrain(o, 8, 8)) {
            o->timer = 43; o->phase = 2;
            mm6_music_mm2(0x21);                              /* MM2's landing thud */
            int j = en_spawn(o->stage, 0x52, px(o->x), px(o->y) - 40, 0);
            if (j >= 0) W(O_TIMER + j, 43);
        }
        break;
    case 2:
        if (--o->timer <= 0) { o->vy = -0x62; o->phase = 3; }
        break;
    case 3:
        o->y += o->vy;
        if (en_solid(en_tile(o->stage, px(o->x), px(o->y) - 8))) { o->vy = 0; o->phase = 0; }
        break;
    }
}

/* $52 press shaft collider: invisible, contact only, for `timer` frames. */
static void ai_press_shaft(Obj *o)
{
    ignore_hits(o);
    o->hidden = 1;
    if (--o->timer <= 0) o->fate = 2;
}

/* $31 Blocky: the head of a 4-block stack (feet 40 px below y).
 * phase 0: spawn the stack collider; 1: walk; 2: collapsed (timer 126);
 * 3: waiting for the 3 reassembly blocks (aux counts them). */
static void blocky_debris(Obj *o)
{
    static const int dy[3] = {-16, 16, 32}, sp[3] = {0x300, 0x240, 0x100};
    for (int i = 0; i < 3; ++i) {
        int j = en_spawn(o->stage, 0x33, px(o->x), px(o->y) + dy[i], o->right);
        if (j >= 0) { en_set_speed(j, o->right ? sp[i] : -sp[i], -0x400); W(O_PHASE + j, 0xFF); }
    }
}
static void ai_blocky(Obj *o)
{
    if (o->phase >= 2) ignore_hits(o);                        /* collapsed: shielded */
    int hit = en_take_hits(o);
    if (hit == 2) return;
    switch (o->phase) {
    case 0: {
        int j = en_spawn(o->stage, 0x32, px(o->x), px(o->y) + 8, 0);
        if (j >= 0) { W(O_AUX + j, o->slot); W(O_TIMER + j, type_of(o->slot)); }
        o->phase = 1; o->aux = 0;
        o->vx = o->right ? 0x41 : -0x41;
    }   /* fall through */
    case 1:
        if (hit == 1) {                                       /* collapse */
            en_face_player(o);
            o->vx = 0; o->vy = 0; o->timer = 126; o->phase = 2; o->aux = 0;
            blocky_debris(o);
            break;
        }
        o->cls = (uint8_t)(0x10 | (o->cls & 0x0F));
        o->vx = o->right ? 0x41 : -0x41;
        o->x += o->vx;
        {                                                     /* wall in front of the feet: push back */
            int ex = px(o->x) + (o->right ? 7 : -7);
            if (en_solid(en_tile(o->stage, ex, px(o->y) + 32))) {
                int cell = ex & ~15;
                o->x = (int32_t)(o->right ? cell - 8 : cell + 16 + 7) << 8;
            }
        }
        en_gravity(o);
        o->y += o->vy;
        {
            int foot = px(o->y) + 40;
            if (o->vy > 0 && en_solid(en_tile(o->stage, px(o->x), foot))) {
                o->y = (int32_t)((foot & ~15) - 40) << 8; o->vy = 0;
            }
        }
        en_cycle(o, 0, 11, o->aux);
        if (++o->aux >= 12 * 7) o->aux = 0;
        break;
    case 2:                                                   /* collapsed head: MM2 flags $8F (shield) */
        en_shield(o);
        if (o->aux < 7) { en_hold(o, 13); o->aux++; }
        else en_cycle(o, 14, 15, o->aux++ - 7);
        if (o->aux >= 7 + 14) o->aux = 7;
        en_gravity(o);
        en_move_terrain(o, 7, 8);
        if (--o->timer <= 0) {
            static const int delay[3] = {11, 6, 1};
            o->phase = 3; o->aux = 0; o->timer = 0;
            for (int i = 0; i < 3; ++i) {
                int j = en_spawn(o->stage, 0x33, px(o->x), 224, o->right);
                if (j < 0) { o->aux++; continue; }
                W(O_PHASE + j, 1); W(O_TIMER + j, delay[i]); W(O_AUX + j, o->slot);
                en_set_speed(j, type_of(o->slot), 0);
            }
        }
        break;
    case 3:
        en_shield(o);
        en_cycle(o, 14, 15, o->timer);
        en_gravity(o);
        en_move_terrain(o, 7, 8);
        if (o->aux >= 3 || ++o->timer >= 250) {               /* timer: safety if a block got lost */
            o->y -= 32 << 8; o->vy = 0; o->phase = 0; o->aux = 0; o->timer = 0;
            en_hold(o, 0);
        }
        break;
    }
}

/* $32 Blocky stack collider: follows the walking head (aux = slot, timer = type). */
static void ai_blocky_collider(Obj *o)
{
    ignore_hits(o);
    o->hidden = 1;
    int h = o->aux;
    if (h < FIRST_SLOT || h > LAST_SLOT || type_of(h) != o->timer || R(O_PHASE + h) != 1) { o->fate = 2; return; }
    o->x = en_get_x(h);
    o->y = en_get_y(h) + (8 << 8);
    en_shield(o);                                             /* MM2 flags $AB: shield on every side */
}

/* $33 Blocky block. phase $FF: debris (bounce once, then explode);
 * phase 1: reassembly, hidden `timer` frames; 2: rises at 4 px/f to the head
 * (aux = head slot, vx = head type) and counts itself in the head's aux. */
static void ai_blocky_block(Obj *o)
{
    ignore_hits(o);
    en_hold(o, 0);
    if (o->phase == 0xFF) {
        en_gravity(o);
        if (en_move_terrain(o, 7, 8)) {
            if (o->timer) { o->fate = 5; return; }       /* MM2: its small death explosion $06 (no drop) */
            o->vx = 0; o->vy = -0x200; o->timer = 1;
        }
        return;
    }
    int h = o->aux, head_ok = h >= FIRST_SLOT && h <= LAST_SLOT && type_of(h) == (o->vx & 0xFF) && R(O_PHASE + h) == 3;
    if (!head_ok) { o->fate = 2; return; }
    o->cls = 0;
    if (o->phase == 1) {
        o->hidden = 1;
        if (--o->timer <= 0) o->phase = 2;
        return;
    }
    o->cls = (uint8_t)(0x30 | (o->kd->contact & 0x0F));
    o->y -= 0x400;
    if (px(o->y) < px(en_get_y(h))) { W(O_AUX + h, R(O_AUX + h) + 1); o->fate = 2; }
}

/* $47 Mole controller: one at a time; follows the player's x and every 62
 * frames drills a pair of moles (pattern in aux) while fewer than 6 exist.
 * phase $47 marks an initialised controller (for $4A). */
static void ai_mole_controller(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    ignore_hits(o);
    if (o->phase != 0x47) {
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
            if (s != o->slot && type_of(s) == type_of(o->slot) && R(O_PHASE + s) == 0x47) { o->fate = 2; return; }
        o->phase = 0x47; o->timer = 62; o->aux = 0;
    }
    int x, y; en_player_pos(&x, &y);
    if (x - CAM_X < 0 || x - CAM_X > 255) return;            /* player not placed yet (respawn) */
    o->x = (int32_t)x << 8;
    if (--o->timer > 0) return;
    o->timer = 62;
    if (en_count(o->stage, 0x48) + en_count(o->stage, 0x49) >= 6) return;
    static const int dn[3] = {24, 80, 40}, up[3] = {88, 32, 96};
    int k = o->aux % 3;
    int j = en_spawn(o->stage, 0x49, x + dn[k], 16, 0);
    if (j >= 0) en_set_speed(j, 0, 0x800);
    j = en_spawn(o->stage, 0x48, x + up[k], 208, 0);
    if (j >= 0) en_set_speed(j, 0, -0x800);
    o->aux = (k + 1) % 3;
}

/* $48 / $49 Mole: fast through terrain, slow in the air, faster after 75 frames. */
static void mole(Obj *o, int dir)
{
    if (en_take_hits(o) == 2) return;
    en_loop_all(o);
    int in_rock = en_solid(en_tile(o->stage, px(o->x), px(o->y) + 12 * dir));
    if (o->phase == 0) {
        if (!in_rock) { o->vy = 0x41 * dir; o->timer = 75; o->phase = 1; }
        else o->vy = 0x800 * dir;
    } else {
        if (o->timer) o->timer--;
        if (!o->timer) o->vy = 0xE5 * dir;
        if (in_rock) o->vy = 0x41 * dir;
    }
    o->y += o->vy;
}
static void ai_mole_up(Obj *o) { mole(o, -1); }
static void ai_mole_down(Obj *o) { mole(o, 1); }

/* $4A Mole despawner: removes the running Mole controller, then itself. */
static void ai_mole_despawner(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    ignore_hits(o);
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (R(O_PHASE + s) == 0x47 && R(O_SPRBANK + s) == R(O_SPRBANK + o->slot) && R(O_CONT_LO + s) == 3 && type_of(s) != type_of(o->slot))
            kill_slot(s);
    o->fate = 2;
}

/* ---- Crash Man ---------------------------------------------------------- */
/* $34 Neo Metall: hides (shielded) until the player is near, rises and fires
 * 3 shots, walks 20 frames, hides again. */
void b2w_guts_met(Obj *o);
static void ai_met(Obj *o)
{
    if (o->stage == MM6X_WILY2_FIRST + 2) { b2w_guts_met(o); return; }   /* [B2] MM2's Wily 3 branch: Guts-Dozer's Mets */
    uint8_t dmg = o->cls & 0x0F;
    o->cls = (uint8_t)(0x10 | dmg);
    if (o->phase == 0) en_shield(o);                          /* helmet: MM2 shield (flags bit 3), every side */
    if (en_take_hits(o) == 2) return;
    int standing = o->phase == 2 || (o->phase == 1 && o->aux >= 7);
    en_gravity(o);
    en_move_terrain(o, 7, standing ? 16 : 8);
    switch (o->phase) {
    case 0: {
        int x, y; en_player_pos(&x, &y);
        en_face_player(o);
        en_hold(o, 0);
        if (abs(x - px(o->x)) >= 64) break;
        if (o->timer > 0) { o->timer--; break; }
        o->phase = 1; o->timer = 62; o->aux = 0;
        en_hold(o, 1);
        break;
    }
    case 1:
        if (o->aux < 7) {
            en_hold(o, 1);
            if (++o->aux == 7) {                              /* helmet up: fire */
                static const int sx[3] = {0x1A3, 0x200, 0x1A3}, sy[3] = {0x125, 0, -0x125};
                for (int i = 0; i < 3; ++i) {
                    int j = en_spawn(o->stage, 0x35, px(o->x), px(o->y), o->right);
                    if (j >= 0) en_set_speed(j, o->right ? sx[i] : -sx[i], sy[i]);
                }
                o->y -= 8 << 8;
                en_hold(o, 3);
            }
        } else en_cycle(o, 3, 4, o->aux++ - 7);
        if (--o->timer <= 0) {
            en_face_player(o);
            o->vx = o->right ? 0x200 : -0x200; o->timer = 20; o->phase = 2;
        }
        break;
    case 2:
        en_cycle(o, 3, 4, o->aux++);
        if (--o->timer <= 0) {
            static const uint8_t wait[4] = {31, 62, 155, 31};
            o->vx = 0; o->phase = 0; o->aux = 0;
            o->timer = wait[(R(O_XSUB) ^ R(O_YSUB) ^ o->slot) & 3];
            en_hold(o, 0);
        }
        break;
    }
}

/* $12 Rail lift: follows MM2's waypoint loop for its screen (4-6) at 0.895
 * px/f; phase = byte index of the current (target, dir) pair. Solid platform;
 * carries the player standing on it. Outside Crash Man's stage (Wily 4) MM2 takes
 * path screen - $1B (3-6) from its Wily path table (rail_platform_ai). */
static void ai_rail_lift(Obj *o)
{
    o->cls = 0x50; o->hitbox = 0x4F;                          /* 24x8 box: MM2's 40-px landing range */
    en_loop_all(o);
    const uint8_t *m = en_mm2();
    int wily = mm6x_is_wily2(o->stage);
    int idx = en_mm2_screen(o->stage, px(o->x) >> 8 & 0xFF);
    idx -= wily ? 0x1B : 4;
    if (!m || (wily ? idx < 3 || idx > 6 : idx < 0 || idx > 2)) { o->vx = o->vy = 0; return; }
    unsigned off = m[MM2_RAIL_OFFSETS + idx], len = m[MM2_RAIL_LENS + idx], path = wily ? MM2_RAIL_WILY : MM2_RAIL_TARGET;
    if (o->phase >= (int)len) o->phase = 0;
    int target = m[path + off + o->phase], dir = m[path + off + o->phase + 1] & 3;
    int at = (dir & 1) ? (px(o->x) & 0xFF) == target : px(o->y) == target;
    if (at) {
        o->x &= ~0xFF; o->y &= ~0xFF;
        o->phase += 2;
        if (o->phase >= (int)len) o->phase = 0;
        dir = m[path + off + o->phase + 1] & 3;
    }
    o->vx = dir == 1 ? -0xE5 : dir == 3 ? 0xE5 : 0;
    o->vy = dir == 0 ? 0xE5 : dir == 2 ? -0xE5 : 0;
    o->right = dir == 3;
    int32_t x0 = o->x, y0 = o->y;
    en_move_free(o);
    if (R(O_INBOX + o->slot) == 0x20 && px(en_get_y(0)) < px(y0)) {   /* rider: move by the delta */
        int32_t pxv = en_get_x(0) + (o->x - x0), pyv = en_get_y(0) + (o->y - y0);
        W(O_XPAGE, (uint8_t)(pxv >> 16)); W(O_X, (uint8_t)(pxv >> 8)); W(O_XSUB, (uint8_t)pxv);
        W(O_YPAGE, (uint8_t)(pyv >> 16)); W(O_Y, (uint8_t)(pyv >> 8)); W(O_YSUB, (uint8_t)pyv);
    }
    W(O_INBOX + o->slot, 0);
}

/* $56 Palette changer: darkens the sky (BG palettes 2-3) for its screen 10-12; in Wily 3
 * (MM2 stage $0A) BG palette 3's colours 1-3 go black (neo_metall_flip_ai). */
static void ai_palette_changer(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    ignore_hits(o);
    const uint8_t *m = en_mm2();
    int scr = (px(o->x) >> 8) - 10;
    if (mm6x_mm2_stage(o->stage) == 0x0A) {
        for (int i = 0x0D; i <= 0x0F; ++i) W(0x0360 + i, 0x0F);
        W(0x46, 1);
    } else if (mm6x_is_wily2(o->stage)) {
    } else if (m && scr >= 0 && scr <= 2) {
        for (int i = 0; i < 8; ++i) W(0x0368 + i, m[MM2_SKY_PALETTES + scr * 8 + i]);
        W(0x46, 1);
    }
    o->fate = 2;
}

AiFn mm6_ai_metal(uint8_t mm2)
{
    switch (mm2) {
    case 0x12: return ai_rail_lift;
    case 0x29: return ai_gear;
    case 0x2A: return ai_pierobot;
    case 0x30: return ai_press;
    case 0x31: return ai_blocky;
    case 0x32: return ai_blocky_collider;
    case 0x33: return ai_blocky_block;
    case 0x34: return ai_met;
    case 0x47: return ai_mole_controller;
    case 0x48: return ai_mole_up;
    case 0x49: return ai_mole_down;
    case 0x4A: return ai_mole_despawner;
    case 0x52: return ai_press_shaft;
    case 0x56: return ai_palette_changer;
    default: return NULL;
    }
}
