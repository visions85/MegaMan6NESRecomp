/* Mega Man 2's Boobeam Trap (Wily 4, boss_id 11). MM2: tools/crossover/mm2/MM2_WILY.md 2.4 / 3.4;
 * boss 0B boobeam_ai (boobeam_phase1_ai 0B:2842, then picopico_phase3_ai; death: the Picopico
 * fallback 0B:2443), turret 0E boobeam_turret_ai (0E:7170), shot $6E.
 *
 * The boss slot is invisible and inert: the controller ($8B, mm6_boss2w.c's kind) is placed on the
 * boss page ($10 = MM2 screen $26) by mm6_enemies.c's Wily build. Once the camera is locked there it
 * fills the bar (input held, music $0B), then spawns the five turrets $6D at
 * boobeam_turret_x_table / _y_table / _flags_table (0B:$96AD / $96B2 / $96B7; flags bit 6 =
 * facing right). Each turret counts its x velocity down by 1/256 a frame (starting value: its type's
 * spawn velocity, entity_init_from_type: bank $0F $DA01 / $DA02 by $D885 + type = $0177, 375
 * frames); below $3E it plays the charge anims 4-5, otherwise the idle anims 0-3; at 0 it fires
 * $6E aimed at the player at 8 px/f (calc_entity_velocity: the major axis gets the speed) and starts
 * again. The five start together, so they fire together.
 *
 * Damage: a turret takes what MM2's per-type tables give type $6D (bank $0F weapon_dmg_*_tbl,
 * read through mm6_weapons_mm2_damage): Crash Bomber, one bomb; and the weakness chart's themed
 * picks from the other games (mm6_weak.c, b2w_part_themed: two hits); the buster, the other MM2
 * weapons and every other weapon do nothing. A turret destroyed takes
 * 6 from the boss's 28 (boss_hp -= 6 in boobeam_turret_ai: five of them empty the bar). No ammo is
 * given (MM2 gives none: weapon energy is refilled only before Wily 1 and on continue).
 * At 0 the boss flashes 187 frames (sound $2B), then MM6's boss-room ending runs (MM2's fortress
 * victory: jingle $15, teleport out, $F0 = 1), which mm6_wily2.c chains to the map and Wily 5. */
#include "mm6_boss2w.h"
#include "mm6_music.h"
#include "mm6_weapons.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PAGE = 0x10, TURRET = 0x6D, SHOT = 0x6E };
enum { SR_FIGHT };                                        /* en_stage_ram() (Wily 4) */
static uint8_t *sr(void) { return en_stage_ram(); }

/* MM2 calc_entity_velocity (0F:6128): the longer axis gets `speed`, the other speed * short / long
 * (1/256 px, + = right / down) */
static void mm2_aim(int fx, int fy, int tx, int ty, int speed, int *vx, int *vy)
{
    int dx = tx - fx, dy = ty - fy, ax = abs(dx), ay = abs(dy);
    if (ax > ay) { *vx = dx < 0 ? -speed : speed; *vy = ax ? speed * ay / ax * (dy < 0 ? -1 : 1) : 0; }
    else { *vy = dy < 0 ? -speed : speed; *vx = ay ? speed * ax / ay * (dx < 0 ? -1 : 1) : 0; }
}

/* ---- the boss slot (slot 8) ---- */
enum { P_WAIT, P_FILL, P_FIGHT, P_DEATH };
static void spawn_turrets(const Obj *o)
{
    unsigned w = b2w_rd(15, 0xD885u + TURRET);            /* entity_hitbox_width_idx_tbl: x velocity record */
    unsigned count = b2w_rd(15, 0xDA01u + w) << 8 | b2w_rd(15, 0xDA02u + w);
    for (int i = 4; i >= 0; --i) {
        int x = b2w_rd(11, 0x96ADu + (unsigned)i), y = b2w_rd(11, 0x96B2u + (unsigned)i);
        int right = (b2w_rd(11, 0x96B7u + (unsigned)i) & 0x40) != 0;
        int s = en_spawn(o->stage, TURRET, b2w_cam_x() + x, y, right);
        if (s < 0) continue;
        W(O_PHASE + s, count >> 8); W(O_TIMER + s, count);
    }
}
static void ai_boobeam(Obj *o)
{
    o->cls = 0; o->hidden = 1; o->right = 0;
    o->x = (int32_t)(b2w_cam_x() + 0x80) << 8;
    switch (o->phase) {
    case P_WAIT:
        if (!b2w_locked(PAGE)) return;
        memset(sr(), 0, EN_STAGE_RAM);
        sr()[SR_FIGHT] = 1;
        o->slot = b2w_to_slot8(o->slot);                      /* (the framework stores o into o->slot) */
        b2w_start_bar(o);
        SOUND(0x0C);                                          /* MM2 $0B */
        o->phase = P_FILL;
        return;
    case P_FILL:
        b2w_lock_input(1);                                    /* boss_phase 1: input held */
        if (b2w_fill_bar(o)) { spawn_turrets(o); o->phase = P_FIGHT; }
        break;
    case P_FIGHT:                                             /* picopico_phase3_ai: wait for hp 0 */
        o->hp = (int8_t)R(O_HP + o->slot);                    /* (the turrets take from it) */
        if (o->hp < 0) { o->phase = P_DEATH; o->timer = 187; sr()[SR_FIGHT] = 2; }
        break;
    case P_DEATH:                                             /* fortress_fallback_picopico_ai */
        if (!(R(0xF3) & 7)) { W(0x0360, 0x30); mm6_music_mm2(0x2B); } else W(0x0360, 0x0F);
        W(0x46, 1);
        if (--o->timer <= 0) { W(0x0360, 0x0F); W(0x0642, 0); b2w_end_fight(o); }
        break;
    }
}

/* ---- a turret ($6D) ----
 * phase:timer = MM2's x velocity (the countdown), aux = anim id | frame count << 3, bit 6: hit
 * by a themed pick this frame, bit 7: one themed hit taken (a turret has a single hp unit here,
 * so the chart's two themed hits are counted in these bits; Crash Bomber still takes it at once) */
enum { HIT_NOW = 0x40, CRACKED = 0x80 };
static void anim_step(Obj *o, int id, int last)
{
    int d = mm6_boss2w_frm(o->kd->frame + (unsigned)id)->dur, c = ((o->aux >> 3) & 7) + 1;
    if (d < 1 || d > 7) d = d < 1 ? 1 : 7;
    if (c >= d) { c = 0; if (++id > last) id = 0; }
    o->aux = (o->aux & (CRACKED | HIT_NOW)) | id | c << 3;
}
static void ai_turret(Obj *o)
{
    if (sr()[SR_FIGHT] != 1) { o->fate = 5; return; }
    o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
    int id = o->aux & 7;
    unsigned c = ((unsigned)o->phase << 8 | (unsigned)o->timer) - 1u;
    c &= 0xFFFF;
    if (c >> 8) { if (id == 4) id = 0; }                      /* dead_boss_check_state */
    else if (!c) {                                            /* dead_boss_spawn_projectile */
        unsigned w = b2w_rd(15, 0xD885u + TURRET);
        c = b2w_rd(15, 0xDA01u + w) << 8 | b2w_rd(15, 0xDA02u + w);
        int s = en_spawn(o->stage, SHOT, px(o->x), px(o->y), o->right);
        if (s >= 0) {
            int x, y, vx, vy; en_player_pos(&x, &y);
            mm2_aim(px(o->x), px(o->y), x, y, 0x800, &vx, &vy);
            en_set_speed(s, vx, vy);
        }
        if (id == 4) id = 0;
    } else if (c >= 0x3E) { if (id == 4) id = 0; }
    else if (id == 6) id = 4;                                 /* charging: anims 4-5 */
    o->phase = (int)(c >> 8); o->timer = (int)(c & 0xFF);
    o->aux = (o->aux & ~7) | id;
    en_hold(o, id);
    anim_step(o, id, o->kd->frames - 1);
    /* only what MM2's tables let hurt it (an MM2 weapon with damage for type $6D) and the weakness
     * chart's themed picks (b2w_part_themed: mm6_enemies.c applies it) */
    uint8_t v = R(O_INBOX + o->slot);
    if (v && v != 0x20 && v != 0x30 && v != 0x40 && b2w_part_themed(TURRET, v) < 0
        && !((v >> 4) == 0xE && mm6_weapons_mm2_damage(TURRET, -1, v) > 0))
    {
        if (en_trace()) fprintf(stderr, "[boss2w] Boobeam turret: shot $%02X does nothing\n", v);
        W(O_INBOX + o->slot, 0);
    }
    int killed = 0;
    v = R(O_INBOX + o->slot);
    if (v && v != 0x20 && v != 0x30 && v != 0x40 && b2w_part_themed(TURRET, v) >= 0) {
        W(O_INBOX + o->slot, 0);
        if (!(o->aux & HIT_NOW)) {
            if (o->aux & CRACKED) killed = 1;
            else { o->aux |= CRACKED; o->flash = 1; SOUND(0x35); }
            if (en_trace()) fprintf(stderr, "[boss2w] Boobeam turret: themed shot $%02X, hit %d of 2\n", v, killed + 1);
        }
        o->aux |= HIT_NOW;
    } else o->aux &= ~HIT_NOW;
    if (killed || en_take_hits(o) == 2) {
        o->fate = 5;                                          /* MM2: no item drop while a boss fights */
        int hp = (int8_t)R(O_HP + 8) - 6;
        W(O_HP + 8, (uint8_t)(hp < -1 ? -1 : hp));
        if (en_trace()) fprintf(stderr, "[boss2w] Boobeam turret down: bar %d\n", hp + 1);
    }
}

/* ---- its shot ($6E): 4 damage, cannot be shot ---- */
static void ai_shot(Obj *o)
{
    o->cls = (uint8_t)(0xD0 | (o->kd->contact & 0x0F));
    en_hold(o, 0);
    en_move_free(o);
}

AiFn b2w_boobeam_ai(uint8_t type)
{
    switch (type) {
    case B2W_BOOBEAM: return ai_boobeam;
    case TURRET: return ai_turret;
    case SHOT: return ai_shot;
    default: return NULL;
    }
}
