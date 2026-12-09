/* Mega Man 1 types shared by several MM1 stages (crossover stages 32-37), and the MM1
 * engine pieces mm6_enemies1_cut.c / _bomb.c use (en1x_*). Conventions: mm6_enemies_ai.h
 * (MM1 section); the template is the Met in mm6_enemies1_guts.c. Every number below that
 * is a table in MM1 is read from the MM1 PRG at run time (en1_rd / en1_row); the
 * constants are MM1's instruction operands.
 *
 * Shared types here: $00 Bunby Heli (and its y $FF multi-spawner, Guts), $02 Kamadoma /
 * $09 Big Eye (the jumper), $03 Gabyoall, $04 / $21 Adhering Suzy, $05 / $16 Screw
 * Bombers, $08 Killer Bomb (+ $28 shrapnel), $0A Mambu, $0B / $17 Blasters (the turret
 * routine; Cut's $22 and Bomb's $23 use it through mm6_ai1_common), the plain movers, and
 * $1B, the damaging explosion some AIs leave (en1x_burst).
 *
 * MM1's anim_frame (high nibble = anim slot, low = tick) is kept in an Obj field by each
 * AI and advanced as MM1's renderer does (advance_anim_counters F:$D2F8, after the AI,
 * only while visible): several MM1 AIs read it as their state (turrets, Suzy, Screw
 * Bombers, Sniper Joe). Frame i of a kind = MM1 anim slot i.
 *
 * ai_motion_only (05:$B6C3) is MM1's routine of the straight shots $1A / $2D (Cut, Ice,
 * Bomb, Fire, Guts), the Watcher spark $2B (Elec) and the pickaxe $2E (Guts): motion_tick
 * and nothing else. Their parent sets the speeds (en_spawn + en_set_speed: vx = MM1's
 * xvel magnitude along the facing, vy = -yvel) and, in phase, the MM1 motion flags
 * (EN1_F_GRAVITY / EN1_F_TILE; 0 = a floater: the bullets). They hurt on contact (MM1
 * child flags $02: class $D, shots pass), loop their anim, and go at a screen edge
 * (en1_motion) or off the camera's screen (the framework). */
#include "mm6_enemies_ai.h"
#include "mm6_music.h"
#include "mm6_weapons.h"
#include <stdlib.h>

/* ---- MM1 engine pieces (also used by mm6_enemies1_cut.c / _bomb.c) ---------------- */
int en1x_contact(const Obj *o) { return o->kd->contact > 15 ? 15 : o->kd->contact; }
/* advance_anim_counters (F:$D2F8): the type's frame list 06:$8770[type] starts with
 * (last slot << 4) | ticks-1; the tick counts up to it, then the slot steps (wrapping) */
int en1x_anim_next(const Obj *o, int af)
{
    unsigned t = o->kd->type, p = en1_rd(6, 0x8770u + 2 * t) | (unsigned)en1_rd(6, 0x8771u + 2 * t) << 8;
    int b = en1_rd(6, p), rate = b & 0x0F, last = b & 0xF0;
    af &= 0xFF;
    if ((af & 0x0F) < rate) return af + 1;
    return (af & 0xF0) >= last ? 0 : (af & 0xF0) + 0x10;
}
/* the renderer: draws slot af >> 4, then advances the counters (not while invisible, nor
 * while frozen: F:$D25A skips the advance when ent_timer != 0) */
int en1x_draw(Obj *o, int af)
{
    en_hold(o, (af >> 4) & 0x0F);
    return o->hidden || en1_frozen(o) ? af & 0xFF : en1x_anim_next(o, af);
}
/* frozen_check (05:$B2FB): while frozen only motion_tick (the damage step; no move) runs,
 * the anim held. 1 = the caller returns. */
static int frozen_check(Obj *o)
{
    if (!en1_frozen(o)) return 0;
    en_take_hits(o);
    if (!o->fate) en1_motion(o, 0, 0, 0);
    return 1;
}
/* player_dx_and_face (F:$F63B): faces the player (right when he is at or right of it),
 * returns |dx| (MM1 keeps the low byte) */
int en1x_face(Obj *o)
{
    int x, y; en_player_pos(&x, &y); (void)y;
    int d = x - px(o->x);
    o->right = d >= 0;
    return abs(d) & 0xFF;
}
/* motion_tick's screen check (05:$BE49 / the framework's en_offscreen): 1 when it went */
static int gone1(const Obj *o) { int sx = px(o->x) - CAM_X; return o->fate == 2 || sx < 0 || sx > 255; }

/* MM1's explosion $1B with flags $02 (it hurts: contact F:$FE89[$1B]), as the Bombombomb's
 * apex burst (05:$AFB5, anim_frame 1) and breaker_explode (05:$B88A: the fragments $26 and
 * Razy's bursting legs $29 turn into it) leave it: its own kind (ai_explosion below; the
 * death explosion is MM6's). af = its first anim_frame. -1 = no kind / slot. */
int en1x_burst(const Obj *o, int x, int y, int af)
{
    int s = en_spawn(o->stage, 0x1B, x, y, o->right);
    if (s < 0) return -1;
    W(O_PHASE + s, af);
    return s;
}

/* ---- the plain movers -------------------------------------------------------- */
static void ai_motion_only(Obj *o)
{
    en_loop_all(o);
    W(O_INBOX + o->slot, 0);
    en1_motion(o, o->phase & (EN1_F_GRAVITY | EN1_F_TILE), 0, 0);
}

/* ---- $00 Bunby Heli (ai_swooper 05:$AAD1) ------------------------------------------
 * Gliding (anim_ctrl = timer 0): faces the player every frame; within $28 px (|dx|) it
 * dives: yvel = |dy| / 24 toward him (divide_16), xvel 0, ctrl $33. The curve: ctrl >=
 * $1B xvel += $18 / 256, below xvel += 4 / 256, at ctrl $1A yvel is negated; at ctrl 0
 * the glide again (yvel 0, xvel $0120). A floater (flags $06). phase = MM1 anim_frame.
 * The y $FF record (Guts screens $0A / $0B) is MM1's multi-part spawner (F:$DB02): from
 * the list of the type ($DB53 -> $DB57) one Bunby per entry at camera x + offset, the
 * entry's y, after the entry's delay (first at once); as spawn_init_entity, a full list
 * init (flags $A380, row $A3C6, ctrl $A40C), marked aux $80 for its first frame. */
static void bunby_spawner(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (o->phase == 0) { o->phase = 1; o->aux = 0; o->timer = 1; }   /* spawner_record_setup: $8F 0, $91 1 */
    if (o->phase != 1) return;
    o->x = (int32_t)(CAM_X + 0x80) << 8;                             /* MM1's spawner is global: keep it */
    o->timer = (o->timer - 1) & 0xFF;                                 /* multi_spawner_tick: DEC $91 */
    if (o->timer) return;
    int y = 3;
    while (y > 0 && en1_rd(7, 0xDB53u + (unsigned)y) != o->kd->type) --y;
    unsigned list = en1_rd(7, 0xDB57u + 2u * (unsigned)y) | (unsigned)en1_rd(7, 0xDB58u + 2u * (unsigned)y) << 8;
    unsigned a = list + (unsigned)o->aux;
    int delay = en1_rd(7, a), xo = en1_rd(7, a + 1), yy = en1_rd(7, a + 2);
    int s = en_spawn(o->stage, o->kd->type, CAM_X + xo, yy, 0);
    if (s < 0) return;                                                /* no free slot: $91 stays 0 */
    W(O_AUX + s, 0x80);
    o->aux = (o->aux + 3) & 0xFF;
    o->timer = delay;
    if (!delay) o->phase = 2;                                         /* delay 0 ends the list */
}
static void ai_bunby(Obj *o)
{
    if ((px(o->y) & 0xFF) == 0xFF) { bunby_spawner(o); return; }
    if (o->aux & 0x80) {                                              /* multi-spawned: spawn_init_entity */
        int f = o->kd->sflags, c = en1x_contact(o);
        o->cls = (uint8_t)((f & 0x04) ? 0x10 | ((f & 0x02) ? c : 0) : (f & 0x02) ? 0xD0 | c : 0);
        en1_row(o, en1_rd(6, 0xA3C6u + o->kd->type));
        o->timer = en1_rd(6, 0xA40Cu + o->kd->type);
        o->right = (f & 0x40) != 0;
        o->aux = 0;
    }
    if (o->timer == 0) {
        if (en1x_face(o) < 0x28) {                                    /* swooper_dive_setup */
            int x, y; en_player_pos(&x, &y); (void)x;
            int py = y & 0xFF, ey = px(o->y) & 0xFF, below = py >= ey, d = below ? py - ey : ey - py;
            int v = (d << 8) / 0x18;                                  /* divide_16: |dy| / 24 */
            o->vy = below ? v : -v;                                   /* MM1 yvel negated when he is below */
            o->timer = 0x33;
            o->vx = 0;
        }
    }
    if (o->timer) {                                                   /* swooper_curve */
        if (o->timer >= 0x1B) o->vx += 0x18;
        else {
            if (o->timer == 0x1A) o->vy = -o->vy;
            o->vx += 0x04;
        }
        o->timer = (o->timer - 1) & 0xFF;
        if (!o->timer) { o->vy = 0; o->vx = 0x120; }
    }
    en_take_hits(o);
    if (o->fate) return;
    en1_motion(o, 0, 0, 0);
    if (o->fate) return;
    o->phase = en1x_draw(o, o->phase);
}

/* ---- $02 Kamadoma / $09 Big Eye (ai_jumper 05:$ABF6 / ai_big_jumper $ABF2) -----------
 * anim_frame (phase) < $10 = on the ground, else airborne. Airborne it moves on 3 frames
 * of 4 (frame_counter & 3; on the 4th not even a hit lands); landing while falling: ctrl
 * $0F, xvel 0 (Big Eye: sound $29). On the ground ctrl counts down; at 0 it faces the
 * player and leaps with velocity row base + (rng & 1) * 4 (Kamadoma 0 / 4, Big Eye $6C /
 * $70). Gravity and tile collision (flags $17). */
static void ai_jumper(Obj *o)
{
    int base = o->kd->type == 0x09 ? 0x6C : 0x00, af = o->phase;
    if (af >= 0x10) {
        if ((R(0xF3) & 3) == 0) { o->phase = en1x_draw(o, af); return; }
        int falling = o->vy > 0;                                      /* MM1 yvel_px negative */
        en_take_hits(o);
        if (o->fate) return;
        int r = en1_motion(o, EN1_F_GRAVITY | EN1_F_TILE, 0, 0);
        if (o->fate) return;
        if (falling && (r & EN1_LANDED)) {
            if (o->kd->type == 0x09) mm6_music_mm1_sfx(0x29);
            o->timer = 0x0F;
            o->vx = 0;
            af = 0;
        } else af = 0x10;
    } else {
        af = 0;
        o->timer = (o->timer - 1) & 0xFF;
        if (!o->timer) {
            en1x_face(o);
            en1_row(o, base + (en1_rng() & 1) * 4);
            af = 0x10;
        }
        en_take_hits(o);
        if (o->fate) return;
        en1_motion(o, EN1_F_GRAVITY | EN1_F_TILE, 0, 0);
        if (o->fate) return;
    }
    o->phase = en1x_draw(o, af);
}

/* ---- $03 Gabyoall (ai_tracking_flyer 05:$AC5E) -------------------------------------
 * Any weapon hit (the buster does 0 damage) stops it for $7E frames (MM1 ent_timer: no
 * motion, no anim; here phase); the Ice Slasher's freeze too (it writes the same ent_timer,
 * which the hit then sets to $7E). Speed $ACC6/$ACC8: fast when its y - 8 is the player's y
 * (on his floor), else slow. A wall turns it; else the probe 16 px ahead at y + 6 (two
 * points at +-7, classes 1 / 4: probe_tile_horizontal) must find ground or it turns.
 * Gravity + tile collision (flags $17). aux = MM1 anim_frame. */
static int ground14(int stage, int x, int y)
{
    int a = en1_class(stage, x - 7, y), b = en1_class(stage, x + 7, y);
    return a == 1 || a == 4 || b == 1 || b == 4;
}
static void ai_gabyoall(Obj *o)
{
    uint8_t v = R(O_INBOX + o->slot);
    if (v && v != 0x20 && v != 0x30 && v != 0x40) o->phase = 0x7E;
    if (mm6_weapons_mm1_frozen(o->slot) > 0x7E) {             /* the Ice Slasher's $FF is its ent_timer too: */
        mm6_weapons_mm1_freeze(o->slot, 0);                    /* the hit then sets it to $7E (MM1's stun) */
        o->phase = 0x7E;
    }
    int x, y; en_player_pos(&x, &y); (void)x;
    int i = ((px(o->y) - 8) & 0xFF) == (y & 0xFF);
    o->vx = en1_rd(5, 0xACC8u + (unsigned)i) << 8 | en1_rd(5, 0xACC6u + (unsigned)i);
    en_take_hits(o);
    if (o->fate) return;
    int r = 0;
    if (!o->phase) {
        r = en1_motion(o, EN1_F_GRAVITY | EN1_F_TILE, 0, 0);
        if (o->fate) return;
    }
    if (r & EN1_WALL) o->right = !o->right;
    else {
        unsigned k = o->right ? 0 : 2;
        int off = (int16_t)(en1_rd(5, 0xACC2u + k) << 8 | en1_rd(5, 0xACC3u + k));
        if (!ground14(o->stage, px(o->x) + off, px(o->y) + 6)) o->right = !o->right;
    }
    if (o->phase) { --o->phase; o->hidden = 0; en_hold(o, (o->aux >> 4) & 0x0F); }   /* stopped: anim held */
    else o->aux = en1x_draw(o, o->aux);
}

/* ---- $04 / $21 Adhering Suzy (ai_patroller 05:$ACCA) -------------------------------
 * Moves on its spawn row ($04 up 2.0, $21 right / left 2.0) with tile collision and no
 * gravity (flags $07); its yvel survives the collision (px kept, sub 0). Blocked (wall or
 * floor / ceiling): anim slot 1 (closing), a pause of $AD26[rng & 1] frames; at its end
 * slot 3 (opening), the facing and yvel reverse. Slot 1 / 3 animate, slots 0 / 2 hold. */
static void ai_suzy(Obj *o)
{
    int ypx = (int16_t)(-o->vy) >> 8, af = o->phase;                  /* MM1 yvel_px */
    en_take_hits(o);
    if (o->fate) return;
    int r = en1_motion(o, EN1_F_TILE, 0, 0);
    if (o->fate) return;
    o->vy = -(ypx * 256);
    if (o->timer) {
        o->timer = (o->timer - 1) & 0xFF;
        if (!o->timer) {
            o->right = !o->right;
            o->vy = -o->vy;                                           /* negate_y_velocity */
            o->phase = en1x_draw(o, 0x30);
            return;
        }
    } else if (r & (EN1_WALL | EN1_LANDED)) {
        af = 0x10;
        o->timer = en1_rd(5, 0xAD26u + (en1_rng() & 1));
    }
    if (!(af & 0x10)) af &= 0xF0;
    o->phase = en1x_draw(o, af);
}

/* ---- $05 / $16 Screw Bombers (ai_popup_shooter 05:$B2CA / _shooter2 $B2D6) ---------
 * Hidden (slots 0, still shootable) while resting (ctrl); then, the player within $50
 * px, it pops 8 px out of the floor (ceiling: down) for ctrl $60: the anim runs slots
 * 1-4, slot 5 sends it back to 2 (the screw spins); at ctrl & $1F == 0 a fan of 5 $2D
 * shots from y -+ 4 (rows $B391 / flags $B39B, indices 8 6 4 2 0 or 9 7 5 3 1); at ctrl
 * 0 it rests $B38E[rng mod 3] frames, slots 5-6 (closing), at slot 6 back in by 8 px.
 * Always faces left. A floater (flags $06). phase = MM1 anim_frame. */
static void ai_screw(Obj *o)
{
    int floor = o->kd->type == 0x05, d = floor ? 8 : -8, idx = floor ? 8 : 9, off = floor ? 4 : -4;
    if (frozen_check(o)) return;
    int af = o->phase;
    if (af == 0 || af == 1) {
        if (o->timer) { af = 0; goto settle; }
        int dx = en1x_face(o);
        o->right = 0;
        if (dx >= 0x50) { af = 0; goto motion; }
        af = 0x10;                                                   /* popup_rise */
        o->y -= (int32_t)d << 8;
        o->timer = 0x60;
        goto settle;
    }
    {
        int ge = af >= 0x50;
        if (af == 0x50) af = 0x20;
        if (ge) goto settle;
    }
    if (!o->timer) {                                                  /* popup_rest */
        o->timer = en1_rd(5, 0xB38Eu + (unsigned)en1_random(3));
        af = 0x50;
        goto settle;
    }
    if (!(o->timer & 0x1F)) {                                         /* the volley */
        for (int i = idx; i >= 0; i -= 2) {
            mm6_music_mm1_sfx(0x15);
            int f = en1_rd(5, 0xB39Bu + (unsigned)i);
            int s = en_spawn(o->stage, 0x2D, px(o->x), px(o->y) - off, (f & 0x40) != 0);
            if (s < 0) break;
            int yv, xv;
            en1_row_raw(en1_rd(5, 0xB391u + (unsigned)i), &yv, &xv);
            en_set_speed(s, xv, -yv);
        }
    }
    goto clock;
settle:
    if (af == 0x60) o->y += (int32_t)d << 8;
clock:
    o->timer = (o->timer - 1) & 0xFF;
motion:
    en_take_hits(o);
    if (o->fate) return;
    en1_motion(o, 0, 0, 0);
    if (o->fate) return;
    o->phase = en1x_draw(o, af);
}

/* ---- respawners: $08 Killer Bomb (ai_sine_flyer 05:$AD77), $0A Mambu ($AE11) -------
 * death_convert_check (05:$AEA6): killed, a hidden husk takes over (a new slot, ctrl
 * $48, hp 20, the record index kept, so the list entry does not spawn again); the
 * Killer Bomb first bursts into 12 $28 pieces (ring_burst_12way, sound $12). Leaving the
 * screen it re-enters at once. respawn_service: the husk waits parked at the player's x
 * (y $D8), then appears at camera x + $F8 facing left (flags 6). Activated (EN1_ACT, a $FE
 * record) they die plainly. Husk = phase bit 7 (MM1 flags bit 5), aux = the record index. */
enum { HUSK = 0x80 };
static void husk_spawn(Obj *o, int idx)
{
    int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), 0);
    if (s < 0) return;                                                /* husk_no_slot: no respawn */
    W(O_PHASE + s, HUSK); W(O_TIMER + s, 0x48); W(O_AUX + s, idx);
}
/* respawn_service: 1 = still waiting (or gone), 0 = it appears now (the caller sets y / speeds) */
static int husk_service(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    if (o->aux != 0xFF) W(O_INDEX + o->slot, o->aux);                 /* the record stays alive */
    if (en1_activated(o)) { o->fate = 2; return 1; }                  /* respawn_die */
    o->timer = (o->timer - 1) & 0xFF;
    if (o->timer) {                                                   /* respawn_park */
        int x, y; en_player_pos(&x, &y); (void)y;
        o->x = (int32_t)x << 8 | (o->x & 0xFF);
        o->y = (int32_t)0xD8 << 8;
        o->hidden = 1; o->cls = 0;
        return 1;
    }
    o->phase &= ~HUSK;
    o->hidden = 0;
    o->cls = (uint8_t)(0x10 | en1x_contact(o));
    o->right = 0;
    o->x = (int32_t)(CAM_X + 0xF8) << 8 | (o->x & 0xFF);
    return 0;
}
/* the killed / despawned cases of death_convert_check; 1 = the caller stops */
static int husk_check(Obj *o, int idx)
{
    if (en1_activated(o)) return o->fate != 0 || gone1(o);           /* plain death / despawn */
    if (o->fate && o->fate != 2) {                                    /* killed */
        husk_spawn(o, idx);
        if (o->kd->type == 0x08) {                                    /* ring_burst_12way */
            for (int i = 11; i >= 0; --i) {
                unsigned k = (unsigned)i;
                int fl = en1_rd(7, 0xF8BAu + k);
                int s = en_spawn(o->stage, 0x28, px(o->x), px(o->y), (fl & 0x40) != 0);
                if (s < 0) break;
                int xv = en1_rd(7, 0xF896u + k) << 8 | en1_rd(7, 0xF88Au + k);
                int yv = (int16_t)(en1_rd(7, 0xF8AEu + k) << 8 | en1_rd(7, 0xF8A2u + k));
                en_set_speed(s, xv, -yv);
                W(O_PHASE + s, 0x10);                                 /* starts at slot 1 */
            }
            mm6_music_mm1_sfx(0x12);
        }
        return 1;
    }
    if (gone1(o)) {                                                   /* husk_short_wait: ctrl 1, hp 20 */
        o->fate = 0;
        o->hp = o->kd->hp;
        o->timer = 1;
        o->aux = idx;
        o->phase |= HUSK;
        return 2;
    }
    return 0;
}
static void ai_killer_bomb(Obj *o)
{
    int idx = R(O_INDEX + o->slot);
    if (!(o->phase & HUSK)) {
        o->cls = (uint8_t)(0x10 | en1x_contact(o));
        en_take_hits(o);
        if (!o->fate) en1_motion(o, 0, 0, 0);
        int h = husk_check(o, idx);
        if (h == 1) return;
        if (h == 0) {                                                 /* the sine: $ADB1 steps, $40-frame halves */
            unsigned k = 0;
            if (o->timer >= 0x80) o->timer = 0;
            else if (o->timer >= 0x40) k = 2;
            o->vy -= (int16_t)(en1_rd(5, 0xADB2u + k) << 8 | en1_rd(5, 0xADB1u + k));
            o->timer = (o->timer + 1) & 0xFF;
            o->phase = (o->phase & HUSK) | en1x_draw(o, o->phase & 0x7F);
            return;
        }
    }
    if (husk_service(o)) return;                                      /* sine_respawn */
    int x, y; en_player_pos(&x, &y); (void)x;
    o->y = (int32_t)((y - (o->kd->type == 0x07 ? 0x10 : 0x16)) & 0xFF) << 8;
    en1_row(o, 0x40);
    en_hold(o, 0);
}
/* Mambu: clock ctrl (timer) counts up; closed (slot 0) shots clank. At $38 it stops and
 * opens (slot 1), at $48 a ring of 8 $2D shots (rows $1C-$38, those from $30 flipped), at
 * $58 it closes and glides on at $0120 (flags $06, a floater). Respawn at y $80. */
static void ai_mambu(Obj *o)
{
    int idx = R(O_INDEX + o->slot);
    if (frozen_check(o)) return;
    if (!(o->phase & HUSK)) {
        o->timer = (o->timer + 1) & 0xFF;
        int af = o->phase & 0x7F;
        o->cls = (uint8_t)(0x10 | en1x_contact(o));
        if (!(af & 0xF0)) en1_clank(o);                               /* guarded_hit_clank */
        else en_take_hits(o);
        if (!o->fate) en1_motion(o, 0, 0, 0);
        int h = husk_check(o, idx);
        if (h == 1) return;
        if (h == 0) {
            int t = o->timer;
            if (t < 0x38) af &= 0xF0;
            else if (t == 0x38) { o->vx = 0; af = 0x10; }
            else if (t < 0x48) af &= 0xF0;
            else if (t == 0x48) {                                     /* the ring */
                for (int row = 0x1C; row < 0x3C; row += 4) {
                    mm6_music_mm1_sfx(0x15);
                    int s = en_spawn(o->stage, 0x2D, px(o->x), px(o->y), o->right ^ (((row + 0x10) & 0x40) != 0));
                    if (s < 0) break;
                    int yv, xv;
                    en1_row_raw(row, &yv, &xv);
                    en_set_speed(s, xv, -yv);
                }
            } else if (t < 0x58) af &= 0xF0;
            else { o->vx = 0x120; o->timer = 0; af = 0; }
            o->phase = en1x_draw(o, af);
            return;
        }
    }
    if (husk_service(o)) return;                                      /* rvolley_respawn */
    o->y = (int32_t)0x80 << 8;
    o->vx = 0x120;
    o->vy = 0;
    o->phase = 0;
    en_hold(o, 0);
}

/* ---- $28 Killer Bomb shrapnel (ai_brief_flash 05:$B898) -----------------------------
 * A ring piece: moves on its ring speeds (a floater), anim from slot 1, gone after $0E
 * frames (anim_ctrl = timer). */
static void ai_shrapnel(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    o->timer = (o->timer + 1) & 0xFF;
    if (o->timer == 0x0E) { o->fate = 2; return; }
    en1_motion(o, 0, 0, 0);
    if (o->fate) return;
    o->phase = en1x_draw(o, o->phase);
}

/* ---- $1B explosion (ai_explosion 05:$B6C7) -------------------------------------------
 * Gone when its anim has wrapped to slot 0 (anim_frame 0), else motion only (a floater, no
 * speed). It hurts (flags $02: contact F:$FE89[$1B]); shots pass. phase = anim_frame. */
static void ai_explosion(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    if (!(o->phase & 0xFF)) { o->fate = 2; return; }
    int c = en1_rd(7, 0xFE89u + 0x1B);
    o->cls = (uint8_t)(0xD0 | (c > 15 ? 15 : c));
    en1_motion(o, 0, 0, 0);
    if (o->fate) return;
    o->phase = en1x_draw(o, o->phase);
}

/* ---- $0B / $17 / $22 / $23 Blasters (ai_interval_turret 05:$AF26) -------------------
 * The clock ctrl (timer) counts up. Closed (slot 0, shots clank) until $4D; then the anim
 * opens it (slots 1-2); at slot 3 the clock restarts and every $20 ticks (0 $20 $40 $60)
 * a $2D shot from x -+ 7 along its facing, rows $0C $10 $14 $18; after the 4th the anim
 * closes it (slots 4-5), slot 6 resets. Facing from the spawn flags. phase = anim_frame. */
static void ai_blaster(Obj *o)
{
    int af = o->phase;
    if (frozen_check(o)) return;
    o->cls = (uint8_t)(0x10 | en1x_contact(o));
    if (!(af & 0xF0)) en1_clank(o);                                   /* guarded_hit_clank */
    else en_take_hits(o);
    if (o->fate) return;
    en1_motion(o, 0, 0, 0);
    if (o->fate) return;
    o->timer = (o->timer + 1) & 0xFF;
    if (af >= 0x40) {
        if (af >= 0x60) { af = 0; o->timer = 0; }
    } else if (af >= 0x30) {
        if (af == 0x30) o->timer = 0;
        int t = o->timer;
        af = 0x31;
        if (!(t & 0x1F)) {
            mm6_music_mm1_sfx(0x15);
            int s = en_spawn(o->stage, 0x2D, px(o->x) + (o->right ? 7 : -7), px(o->y), o->right);
            if (s >= 0) {
                int yv, xv;
                en1_row_raw((t >> 3) + 0x0C, &yv, &xv);
                en_set_speed(s, xv, -yv);
            }
            if (t == 0x60) af = 0x40;
        }
    } else if (o->timer < 0x4D) af = 0;
    o->phase = en1x_draw(o, af);
}

AiFn mm6_ai1_common(uint8_t mm1)
{
    switch (mm1) {
    case 0x00: return ai_bunby;
    case 0x02: case 0x09: return ai_jumper;
    case 0x03: return ai_gabyoall;
    case 0x04: case 0x21: return ai_suzy;
    case 0x05: case 0x16: return ai_screw;
    case 0x08: return ai_killer_bomb;
    case 0x0A: return ai_mambu;
    case 0x0B: case 0x17: return ai_blaster;
    case 0x28: return ai_shrapnel;
    case 0x1B: return ai_explosion;
    case 0x1A: case 0x2D: return ai_motion_only;   /* $2B spark: _elec.c, $2E pickaxe: _guts.c */
    default: return NULL;
    }
}
