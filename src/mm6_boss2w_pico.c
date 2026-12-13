/* Mega Man 2's Picopico-kun (Wily 2, boss_id 9). MM2: tools/crossover/mm2/MM2_WILY.md 3.2;
 * boss 0B picopico_ai (phases 0B:2295 / 2315 / 2434, death 0B:2445), halves 0E
 * picopico_phase_check (0E:7055).
 *
 * The controller ($89, in slot 8 for the bar; never hit, no contact) is placed on the boss page
 * ($11 = MM2 screen $27) by mm6_enemies.c's Wily build. Once the camera is locked there it
 * fills the bar (input held, music $0B), then every 31 frames (first after $6F) while no
 * Picopico is alive it sends wave 0-13: two halves $6A from picopico_spawn_idx_tbl /
 * picopico_spawn_data (0B:$92DD / $933F: y speed, x speed, flags, timer per half) at
 * picopico_x_pos_table / picopico_y_pos_table (0B:$9307 / $92EB) with speed tier
 * picopico_phase_id_table (0B:$9323), and erases the wall cell each came out of. The halves
 * slide (shielded) for the record's timer; the right-facing one then becomes the robot 8 px on,
 * the other is gone. The robot rests $0F frames, then flies at the player (tier speed 1.0 /
 * 1.41 / 2.0 / 2.5 px/f for $3E / $1F / $1F / $1F frames, picopico_timer_table and
 * picopico_target 0E) until the time is up or it leaves x $30-$CF / y $30-$BF, rests 62
 * frames, and so on. Each robot destroyed takes 2 from the bar; at 0 the boss flashes 187
 * frames (sound $2B), then MM6's ending. */
#include "mm6_boss2w.h"
#include "mm6_music.h"
#include <stdlib.h>
#include <string.h>

enum { PAGE = 0x11, PICO = 0x6A };
enum { SR_FIGHT, SR_ERASED_LO, SR_ERASED_HI, SR_BLANK, SR_BLANK_PAL };
static uint8_t *sr(void) { return en_stage_ram(); }

/* ---- the controller (slot 8) ---- */
enum { P_WAIT, P_FILL, P_SPAWN, P_LAST, P_DEATH };
static uint8_t blank_tile(void)
{
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    size_t nt = (size_t)(R(0xFA) & 1) * 0x400u;
    return ci && len >= 0x800 ? ci[nt + 14 * 32 + 16] : 0;   /* the room's middle: empty */
}
static void erase(int x, int y)
{
    uint8_t t = sr()[SR_BLANK], tiles[4] = {t, t, t, t};
    en_put_cell(b2w_cam_x() + (x & 0xF0), y, tiles, sr()[SR_BLANK_PAL]);
}
static void reerase(void)                                    /* the erased cells stay erased */
{
    unsigned m = sr()[SR_ERASED_LO] | sr()[SR_ERASED_HI] << 8;
    for (unsigned w = 0; w < 14; ++w)
        if (m >> w & 1)
            for (unsigned j = 0; j < 2; ++j) erase(b2w_rd(11, 0x9307u + 2 * w + j), b2w_rd(11, 0x92EBu + 2 * w + j));
}
static void spawn_wave(Obj *o, unsigned w)
{
    unsigned rec = b2w_rd(11, 0x92DDu + w);
    for (unsigned j = 0; j < 2; ++j) {
        unsigned i = 2 * w + j;
        int x = b2w_rd(11, 0x9307u + i), y = b2w_rd(11, 0x92EBu + i);
        int vy = (int8_t)b2w_rd(11, 0x933Fu + rec + j), vx = b2w_rd(11, 0x933Fu + rec + 2 + j);
        uint8_t fl = b2w_rd(11, 0x933Fu + rec + 4 + j), t = b2w_rd(11, 0x933Fu + rec + 6 + j);
        int right = (fl & 0x40) != 0;
        int s = en_spawn(o->stage, PICO, b2w_cam_x() + x, y, right);
        if (s < 0) continue;
        en_set_speed(s, right ? vx << 8 : -(vx << 8), -vy * 256);   /* MM2 y speed + = up */
        W(O_TIMER + s, t);
        W(O_AUX + s, b2w_rd(11, 0x9323u + i));                /* speed tier */
    }
    unsigned m = (sr()[SR_ERASED_LO] | sr()[SR_ERASED_HI] << 8) | 1u << w;
    sr()[SR_ERASED_LO] = (uint8_t)m; sr()[SR_ERASED_HI] = (uint8_t)(m >> 8);
}
static void ai_pico(Obj *o)
{
    o->cls = 0; o->hidden = 1; o->right = 0;
    o->x = (int32_t)(b2w_cam_x() + 0x80) << 8;
    switch (o->phase) {
    case P_WAIT:
        if (!b2w_locked(PAGE)) return;
        memset(sr(), 0, EN_STAGE_RAM);
        sr()[SR_FIGHT] = 1; sr()[SR_BLANK] = blank_tile();
        o->slot = b2w_to_slot8(o->slot);                      /* (the framework stores o into o->slot) */
        b2w_start_bar(o);
        SOUND(0x0C);                                          /* MM2 $0B */
        o->phase = P_FILL;
        return;
    case P_FILL:
        b2w_lock_input(1);                                    /* input held while the bar fills */
        if (b2w_fill_bar(o)) { o->phase = P_SPAWN; o->timer = 0x6F; o->aux = 0; }
        break;
    case P_SPAWN: case P_LAST:
        W(0x71, 0);
        reerase();
        if (o->phase == P_SPAWN && --o->timer <= 0) {
            o->timer = 0x1F;
            if (!en_count(o->stage, PICO)) {
                spawn_wave(o, (unsigned)o->aux);
                if (++o->aux == 14) o->phase = P_LAST;
            }
        }
        o->hp = (int8_t)R(O_HP + o->slot);                    /* (the robots take from it) */
        if (o->hp < 0) { o->phase = P_DEATH; o->timer = 187; sr()[SR_FIGHT] = 2; }
        break;
    case P_DEATH:
        reerase();
        if (!(R(0xF3) & 7)) { W(0x0360, 0x30); mm6_music_mm2(0x2B); } else W(0x0360, 0x0F);
        W(0x46, 1);
        if (--o->timer <= 0) { W(0x0360, 0x0F); W(0x0642, 0); b2w_end_fight(o); }
        break;
    }
}

/* ---- a half / the robot ($6A) ---- */
enum { H_SLIDE, H_REST, H_FLY };
static void ai_half(Obj *o)
{
    if (sr()[SR_FIGHT] != 1) { o->fate = 2; return; }
    if (o->phase == H_SLIDE) {
        en_shield(o); o->cls = (uint8_t)(0x60 | 8);
        en_hold(o, 0);
        en_move_free(o);
        if (--o->timer > 0) { en_take_hits(o); return; }
        if (!o->right) { o->fate = 2; return; }
        o->x += 0x800;
        o->vx = o->vy = 0; o->phase = H_REST; o->timer = 0x0F; o->aux &= 3;
    }
    o->cls = (uint8_t)(0x10 | 8);
    if (o->phase == H_FLY) {                                  /* 0E:picopico_main_ai */
        int sx = px(o->x) - b2w_cam_x(), y = px(o->y);
        if (--o->timer <= 0 || sx < 0x30 || sx >= 0xD0 || y < 0x30 || y >= 0xC0) { o->phase = H_REST; o->timer = 0x3E; }
    }
    if (o->phase == H_REST) {                                 /* picopico_stop_vel */
        o->vx = o->vy = 0;
        if (--o->timer <= 0) {
            int t = o->aux & 3;
            static const int speed[4] = {0x100, 0x168, 0x200, 0x280}, time[4] = {0x3E, 0x1F, 0x1F, 0x1F};
            int x, y; en_player_pos(&x, &y);
            y = b2w_player_y_now();                           /* (MM2: the player moved first) */
            b2w_aim(px(o->x), px(o->y), x, y, speed[t], &o->vx, &o->vy);
            o->right = o->vx > 0;
            o->timer = time[t]; o->phase = H_FLY;
        }
    }
    en_move_free(o);                                          /* apply_entity_physics, every frame */
    /* anims 1-3 assemble, then 4-5 loop (MM2's anim id 6 -> 4), MM2's duration per id; the
     * count is in aux bits 2-7 (bits 0-1: the speed tier) */
    int d = mm6_boss2w_frm(o->kd->frame + 1u)->dur, c = o->aux >> 2;
    if (d < 1 || d > 12) d = 6;
    int id = 1 + c / d;
    while (id >= 6) id -= 2;
    en_hold(o, id);
    if (++c >= 5 * d) c = 3 * d;
    o->aux = (o->aux & 3) | c << 2;
    if (en_take_hits(o) == 2) {
        int hp = (int8_t)R(O_HP + 8) - 2;
        W(O_HP + 8, (uint8_t)(hp < -1 ? -1 : hp));
    }
}

AiFn b2w_pico_ai(uint8_t type)
{
    switch (type) {
    case B2W_PICO: return ai_pico;
    case PICO: return ai_half;
    default: return NULL;
    }
}
