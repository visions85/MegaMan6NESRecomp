/* Mega Man 2's Alien (Wily 6, boss_id 13) and the Alien-to-Wily reveal. MM2:
 * tools/crossover/mm2/MM2_WILY.md 3.6 / 5.5 / 5.6; 0B alien_ai (0B:3400), phases 1-2
 * (0B:3409 / 3541), the death and reveal phases 3-11 (alien_phase3_ai ... 0B:3624-3960); the
 * stars are 0E alien_body_ai ($70).
 *
 * The boss slot ($8D, MM2's boss sprite $77; mm6_boss2w.c's kind) is placed on the boss page (9 =
 * MM2 screen $1F) at boss_default_x_px / y_px. Its other sprites ($75, $76, Wily's $78-$7B) and
 * the weapon-slot presets of the scenes ($0F: type $74 the descending beam, $10: $79 the
 * projector, $11: $7C the lens) are kinds of their own (B2W_A_*); the boss slot shows them by
 * spawning a "form" object that follows it (SR_FORM), and the presets are props.
 *
 * Intro (boss_phase 1, input held): the beam comes down from (B4,08) at preset $0F's speed
 * (projectile_yvel tables 0F:$D4BB / $D4A9); the boss shows (sprite $75) once it passes y $90
 * and the beam is gone at y $E0; $7D frames later sprite palette 2 takes alien_palette_table
 * (0B:$9C50) and the boss forms (sprite $76): with its anim at 3 the palettes 2-3 cycle through
 * that table until a counter reaches $FD, then sprite $77 slides to x $D8 at 0.5 px/f while the bar
 * fills. Then BG palette 2 colour 1 = $30 and the 13 stars start (alien_part_y_table /
 * alien_part_x_flags_table 0B:$9C36 / $9C43: x = high nibble | 4, low nibble = anim id = speed
 * index into alien_body_x_adjust_tbl 0E:$BBAB, moving right and wrapping). MM6 has 14 object slots,
 * so the stars are drawn straight into the OAM at the end of MM6's sprite pass (3F:E27A, hook
 * "mm6.boss2w.stars"), from the frames of sprite def $70.
 * Fight (boss_phase 2): every $1C frames the next step of the 8-step orbit (alien_move_* 0B:$9CB8 /
 * $9CC0 / $9CC8 / $9CD0; bit 3 of the step = moving right), the BG scrolls by MM2's camera offset
 * (+$01.60 a frame: here the split layer shows a copy of the room, x scroll = -offset), every $3E
 * frames shot $6F aimed at the player at 4 px/f; the boss faces the player; 20 contact damage.
 * Damage: Bubble Lead its table damage (1 a hit, MM2's Difficult values as the other MM2 bosses
 * here: 28 hits); the weakness chart's themed picks from the other games (mm6_weak.c, Ice
 * Slasher, Gemini Laser, Rain Flush, Crystal Eye, Blizzard Attack: b2w_themed, 1 a hit, as
 * Bubble Lead: there is nothing between 1 and the buster's refill); every other weapon, the
 * buster and the other MM2 weapons refill its health (the $FF entries, boss_restore_full_hp
 * 0B:5173); while Time Stopper (or any freeze) holds it, its bar is held full (boss_spawn_check
 * 0B:104).
 * Reveal (input held): music off; 128 frames of the CHR upload and 48 of the sprite overlay and 64
 * of the room columns while the BG palettes flash ($0F / $30, sound $2B); then the real room: BG
 * tiles from bank $08 $9400 (4 KB into MM6's BG tiles), the room from bank $04's layout screen $20
 * (metatiles $8000, attributes $8400) into the layer, BG palettes alien_stage_palette (0B:$9E30),
 * sprite tiles and palettes of bank $05 room $0F's overlay record ($B42C / $B460), the props at
 * (E0,A7) and (80,37), Wily (sprite $78) at (D8,80), sound $2A. Wily flies the orbit for $24 steps
 * (sprite palette 2 colour 2 blinking), falls and bounces twice (alien_vel_y_data 0B:$9EEF /
 * $9EF1), is in the projector at (E0,A7) (sprite $79; stars and props gone), the backdrop flashes
 * 62 frames, BG palette 3 fades through alien_fade_palette_data (0B:$9E7B), he jumps out (sprite
 * $7A), lands, faces the player and begs (sprite $7B, music $16); $FD + 128 + 256 frames later the
 * stage ends ($F0 = 1), which mm6_wily2.c turns into the castle clear and MM2's ending.
 * State: the boss slot (phase, timer = boss_action_timer, aux = anim, speeds) and en_stage_ram(). */
#include "mm6_boss2w.h"
#include "mm6_music.h"
#include "mm6_weapons.h"
#include "mm6_weak.h"
#include "mod_function_hooks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WILY6 (MM6X_WILY2_FIRST + 5)
enum { PAGE = 0x09, SHOT = 0x6F, BOSS_ID = 13, HP_FULL = 0x1B };
/* en_stage_ram() (Wily 6) */
enum { SR_FIGHT, SR_FORM, SR_FANIM, SR_SUB, SR_CAM_SUB, SR_CAM, SR_SHOT, SR_PAT, SR_COUNT, SR_REPEAT,
       SR_STARS, SR_T, SR_BEAM, SR_PROPS, SR_BG };
enum { BG_STARS = 1, BG_REVEAL = 2, BG_SPRITES = 4 };
enum { A_WAIT, A_INTRO, A_FIGHT, A_DEAD, A_OVER };
static uint8_t *sr(void) { return en_stage_ram(); }

static int sx(const Obj *o) { return px(o->x) - b2w_cam_x(); }
static void put(Obj *o, int x, int y) { o->x = (int32_t)(b2w_cam_x() + x) << 8; o->y = (int32_t)y << 8; }
static void pal(int i, uint8_t c) { if (R(0x0360 + i) != c) { W(0x0360 + i, c); W(0x46, 1); } }
static void backdrop(uint8_t c) { pal(0, c); pal(0x10, c); }
static void hold_input(void) { b2w_lock_input(1); }

/* MM2 calc_velocity_toward_player: the longer axis gets `speed` (1/256 px, + = right / down) */
static void mm2_aim(int fx, int fy, int tx, int ty, int speed, int *vx, int *vy)
{
    int dx = tx - fx, dy = ty - fy, ax = abs(dx), ay = abs(dy);
    if (ax > ay) { *vx = dx < 0 ? -speed : speed; *vy = ax ? speed * ay / ax * (dy < 0 ? -1 : 1) : 0; }
    else { *vy = dy < 0 ? -speed : speed; *vx = ay ? speed * ax / ay * (dx < 0 ? -1 : 1) : 0; }
}

/* ---- the shown sprite: the boss slot's own ($77) or a form object's ---- */
static const Mm2Kind *kind_of_type(uint8_t t)
{
    for (unsigned i = 0; i < mm6_boss2w_nkinds(); ++i)
        if (mm6_boss2w_kind(i)->type == t) return mm6_boss2w_kind(i);
    return NULL;
}
/* MM2's boss anim: the id advances after its def's duration and loops; aux = id | count << 3 */
static int anim(Obj *o, uint8_t type)
{
    const Mm2Kind *kd = kind_of_type(type);
    if (!kd || !kd->frames) return 0;
    int id = o->aux & 7, c = o->aux >> 3;
    if (id >= kd->frames) id = 0;
    int cur = id, d = mm6_boss2w_frm(kd->frame + (unsigned)id)->dur;
    if (d < 1) d = 1;
    if (++c >= d) { c = 0; if (++id >= kd->frames) id = 0; }
    o->aux = id | (c & 31) << 3;
    return cur;
}
static void set_form(Obj *o, uint8_t type)
{
    if (sr()[SR_FORM] == type) return;
    sr()[SR_FORM] = type; sr()[SR_FANIM] = 0; o->aux = 0;
}
static void show(Obj *o, uint8_t type, int id)
{
    if (type == B2W_ALIEN) { sr()[SR_FORM] = 0; o->hidden = 0; en_hold(o, id); return; }
    o->hidden = 1;
    sr()[SR_FORM] = type; sr()[SR_FANIM] = (uint8_t)id;
    if (type && !en_count(o->stage, type)) en_spawn(o->stage, type, px(o->x), px(o->y), o->right);
}

/* ---- movement (boss_apply_velocity / boss_floor_collision_check) ---- */
static void apply(Obj *o, int right, int grav)
{
    o->y += o->vy;
    if (px(o->y) >= 0xF0 || o->y < 0) o->y = 0xF0 << 8;
    if (grav) en_gravity(o);
    o->x += right ? o->vx : -o->vx;
    int x = sx(o);
    if (x < 8) put(o, 8, px(o->y));
    else if (x >= 0xF8) put(o, 0xF8, px(o->y));
}
static int floor_hit(Obj *o, int ox, int oy)
{
    int down = o->vy > 0, py = px(o->y) + (down ? oy : -oy), x = px(o->x);
    if (!en_solid(en_tile(o->stage, x + ox, py)) && !en_solid(en_tile(o->stage, x - ox, py))) return 0;
    int y = down ? px(o->y) - (py & 15) : px(o->y) + (15 - (py & 15)) + 1;
    o->y = (int32_t)y << 8;
    o->vy = 0x40;                                             /* MM2 $FF.C0 */
    return 1;
}
/* alien_advance_timer / alien_movement_pattern: step SR_PAT every $1C frames; 1 = moving right */
static int orbit(Obj *o)
{
    if (--o->timer <= 0) { sr()[SR_PAT]++; o->timer = 0x1C; }
    unsigned i = sr()[SR_PAT] & 7u;
    o->vy = -(int)(int16_t)(b2w_rd(11, 0x9CC0u + i) << 8 | b2w_rd(11, 0x9CB8u + i));   /* MM2 + = up */
    o->vx = (int)(int16_t)(b2w_rd(11, 0x9CD0u + i) << 8 | b2w_rd(11, 0x9CC8u + i));
    return (sr()[SR_PAT] & 8) != 0;
}

/* ---- damage (weapon_boss_collision_check with the Alien's row) ---- */
static int hits(Obj *o)
{
    uint8_t v = R(O_INBOX + o->slot), t = R(0x0640);
    W(O_INBOX + o->slot, 0);
    if (t) { W(0x0640, t - 1); o->flash = (t & 2) != 0; }
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return 0;
    int d = (v >> 4) == 0xE && mm6_weapons_selected() == 4 ? mm6_weapons_mm2_damage(-1, BOSS_ID, v) : -1;
    int td = b2w_themed(BOSS_ID, v);                          /* the weakness chart's themed picks */
    if (td >= 0) d = td;
    if (en_trace()) fprintf(stderr, "[boss2w] Alien shot $%02X dmg %d hp %d\n", v, d, o->hp);
    if (d <= 0) { o->hp = HP_FULL; return 0; }               /* $FF / not Bubble Lead or a pick: full health */
    if (t) return 0;
    SOUND(0x35); W(0x0640, 18); W(0x063F, 2); o->flash = 1;
    o->hp -= d;
    if (o->hp < 0) { o->hp = -1; return 2; }
    return 1;
}

/* ---- the reveal's palettes ---- */
static void flash_bg(void)                                    /* alien_palette_flash_tick */
{
    if (!(R(0xF3) & 0x0F)) mm6_music_mm2(0x2B);
    uint8_t c = (R(0xF3) & 4) ? 0x0F : 0x30;
    for (int i = 0; i < 16; ++i) pal(i, c);
    pal(0x10, c);
}
static void flash_spr(void) { pal(0x1A, (R(0xF3) & 4) ? 0x2C : 0x00); }   /* alien_sprite_flash */
static void spr_pal_room(void)                                /* scroll_col_load_palette, bank $05 room $0F */
{
    unsigned rec = 0xB46Cu + b2w_rd(5, 0xB42Cu + 0x0F);
    for (int i = 0; i < 3; ++i) { pal(0x19 + i, b2w_rd(5, rec + (unsigned)i)); pal(0x1D + i, b2w_rd(5, rec + 3u + (unsigned)i)); }
}

/* ---- the boss slot ---- */
static void start_fight(Obj *o)                              /* end of phase 1 */
{
    o->phase = A_FIGHT;
    o->timer = 0x0E; sr()[SR_SHOT] = 0x3E; sr()[SR_PAT] = 0;
    pal(0x09, 0x30);
    sr()[SR_STARS] = 1; sr()[SR_T] = 0;
    sr()[SR_BG] = BG_STARS;
}
static void intro(Obj *o)
{
    hold_input();
    o->cls = 0;
    switch (sr()[SR_SUB]) {
    case 1:                                                   /* the beam */
        if (sr()[SR_BEAM] >= 2) show(o, B2W_A_APPEAR, anim(o, B2W_A_APPEAR)); else o->hidden = 1;
        if (sr()[SR_BEAM] < 3) break;
        if (--o->timer > 0) break;
        for (int i = 0; i < 3; ++i) pal(0x19 + i, b2w_rd(11, 0x9C50u + (unsigned)i));
        sr()[SR_SUB] = 2; o->aux = 0; o->timer = 0;
        show(o, B2W_A_FORM, 0);
        break;
    case 2: {                                                 /* forming, palettes cycling */
        int id = o->aux & 7;
        if (id != 3) { show(o, B2W_A_FORM, anim(o, B2W_A_FORM)); break; }
        o->aux = 3;                                           /* anim 3 held */
        show(o, B2W_A_FORM, 3);
        int x = o->timer < 0x7D ? 0x0A : 0x12;
        if (o->timer & 4) x += 8;
        for (int y = 7; y >= 0; --y, --x) pal(0x18 + y, b2w_rd(11, 0x9C50u + (unsigned)x));
        if (++o->timer >= 0xFD) { sr()[SR_SUB] = 3; o->aux = 0; o->timer = 0; }
        break; }
    case 3:                                                   /* alien_movement_update */
        if (sx(o) != 0xD8) o->x += 0x80;
        show(o, B2W_ALIEN, anim(o, B2W_ALIEN));
        if (b2w_fill_bar(o)) start_fight(o);
        break;
    }
}
static void fight(Obj *o)
{
    int right = orbit(o);
    int h = hits(o);
    if (h == 2) {                                             /* alien_phase3_ai's set-up */
        mm6_music_mm2(0xFF);
        o->phase = A_DEAD; sr()[SR_SUB] = 1; o->timer = 0x80; sr()[SR_FIGHT] = 2;
        o->hidden = 1; o->cls = 0; sr()[SR_FORM] = 0;
        backdrop(0x0F);
        if (en_trace()) fprintf(stderr, "[boss2w] Alien destroyed: the reveal\n");
        return;
    }
    backdrop(h == 1 ? 0x30 : 0x0F);
    o->cls = (uint8_t)(0x10 | 15);                            /* 20 contact damage (the kind's, mm6.enemy.hurt) */
    apply(o, right, 0);
    int c = sr()[SR_CAM_SUB] + 0x60;                          /* camera offset += $01.60 */
    sr()[SR_CAM_SUB] = (uint8_t)c; sr()[SR_CAM] = (uint8_t)(sr()[SR_CAM] + 1 + (c >> 8));
    int x, y; en_player_pos(&x, &y);
    o->right = x > px(o->x);                                  /* calc_player_boss_distance */
    if (--sr()[SR_SHOT] == 0) {
        sr()[SR_SHOT] = 0x3E;
        int s = en_spawn(o->stage, SHOT, px(o->x), px(o->y), o->right);
        if (s >= 0) { int vx, vy; mm2_aim(px(o->x), px(o->y), x, y, 0x400, &vx, &vy); en_set_speed(s, vx, vy); }
    }
    show(o, B2W_ALIEN, anim(o, B2W_ALIEN));
}
static void reveal(Obj *o)
{
    hold_input();
    o->cls = 0;
    switch (sr()[SR_SUB]) {
    case 1:                                                   /* P4: the CHR upload */
        flash_bg();
        if (o->timer > 0) { --o->timer; break; }
        sr()[SR_SUB] = 2; sr()[SR_COUNT] = 0;
        break;
    case 2:                                                   /* P5: the sprite overlay */
        flash_bg();
        spr_pal_room();
        if (sr()[SR_COUNT] < 0x60) { sr()[SR_COUNT] += 2; break; }
        sr()[SR_BG] |= BG_SPRITES;
        sr()[SR_SUB] = 3; sr()[SR_COUNT] = 1;
        break;
    case 3: {                                                 /* P6: the room's 64 columns, then the scene */
        flash_bg();
        if (++sr()[SR_COUNT] & 0x3F) break;
        sr()[SR_BG] = (uint8_t)((sr()[SR_BG] & ~BG_STARS) | BG_REVEAL);
        sr()[SR_CAM] = sr()[SR_CAM_SUB] = 0;
        for (int i = 0; i < 16; ++i) pal(i, b2w_rd(11, 0x9E30u + (unsigned)i));
        pal(0x10, b2w_rd(11, 0x9E30u + 16));
        int s = en_spawn(o->stage, B2W_A_MACHINE, b2w_cam_x() + 0xE0, 0xA7, 0);
        if (s >= 0) W(O_PHASE + s, 0x80);
        s = en_spawn(o->stage, B2W_A_LENS, b2w_cam_x() + 0x80, 0x37, 0);
        if (s >= 0) W(O_PHASE + s, 0x81);
        sr()[SR_PROPS] = 3;
        put(o, 0xD8, 0x80); o->vx = o->vy = 0;
        o->timer = 0x0E; sr()[SR_PAT] = 0; sr()[SR_REPEAT] = 0;
        o->right = 0;
        show(o, B2W_A_WILY, 0);
        mm6_music_mm2(0x2A);
        sr()[SR_SUB] = 4;
        break; }
    case 4:                                                   /* P7: Wily flies the orbit */
        flash_spr();
        if (sr()[SR_PAT] != 0x24) {
            int right = orbit(o);
            o->right = right;
            apply(o, right, 0);
        } else { o->timer = 0; o->vx = o->vy = 0; sr()[SR_SUB] = 5; }
        show(o, B2W_A_WILY, anim(o, B2W_A_WILY));
        break;
    case 5:                                                   /* P8: falls, bounces twice */
        flash_spr();
        apply(o, 0, 1);
        if (floor_hit(o, 4, 4)) {
            if (o->timer == 2) {                              /* alien_deactivate_sprites */
                put(o, 0xE0, 0xA7); o->vx = o->vy = 0; o->right = 0;
                sr()[SR_PROPS] = 0; sr()[SR_STARS] = 0;       /* the projector shows him: it becomes his sprite */
                set_form(o, B2W_A_MACHINE);
                o->timer = 0x3E; sr()[SR_COUNT] = 0;
                pal(0x1E, 0x30); pal(0x1F, 0x15);
                sr()[SR_SUB] = 6;
                show(o, B2W_A_MACHINE, anim(o, B2W_A_MACHINE));
                break;
            }
            unsigned i = (unsigned)o->timer;
            o->vy = -(int)(b2w_rd(11, 0x9EF1u + i) << 8 | b2w_rd(11, 0x9EEFu + i));
            ++o->timer;
        }
        show(o, B2W_A_WILY, anim(o, B2W_A_WILY));
        break;
    case 6:                                                   /* P9: backdrop flash, BG palette 3 fades */
        show(o, B2W_A_MACHINE, anim(o, B2W_A_MACHINE));
        if (o->timer > 0) {
            if (!(R(0xF3) & 7)) mm6_music_mm2(0x2B);
            backdrop((R(0xF3) & 4) ? 0x0F : 0x30);
            --o->timer;
            break;
        }
        backdrop(0x0F);
        if (++sr()[SR_COUNT] == 0x41) {                       /* alien_advance_phase: he jumps */
            o->vx = 0x50; o->vy = -0x653;
            set_form(o, B2W_A_JUMP);
            show(o, B2W_A_JUMP, 0);
            sr()[SR_SUB] = 7;
            break;
        }
        for (int i = 0, x = (sr()[SR_COUNT] >> 2) & 0x1C; i < 4; ++i) pal(0x0C + i, b2w_rd(11, 0x9E7Bu + (unsigned)(x + i)));
        break;
    case 7:                                                   /* P10: lands, begs */
        apply(o, 0, 1);
        show(o, B2W_A_JUMP, 0);
        if (!floor_hit(o, 12, 12)) break;
        {
            int x, y; en_player_pos(&x, &y);
            W(O_FLAGS, (R(O_FLAGS) & ~0x40) | (x - b2w_cam_x() < 0xB0 ? 0x40 : 0));   /* Mega Man faces him */
        }
        o->vx = o->vy = 0;
        set_form(o, B2W_A_BEG);
        sr()[SR_COUNT] = 0xFD; sr()[SR_PAT] = 0x80; sr()[SR_REPEAT] = 2;
        mm6_music_mm2(0x16);
        sr()[SR_SUB] = 8;
        show(o, B2W_A_BEG, 0);
        break;
    case 8: {                                                 /* P11 */
        int x, y; en_player_pos(&x, &y);
        o->right = x > px(o->x);
        if (sr()[SR_COUNT]) { --sr()[SR_COUNT]; show(o, B2W_A_BEG, anim(o, B2W_A_BEG)); break; }
        o->aux = 0;
        show(o, B2W_A_BEG, 0);
        if (--sr()[SR_PAT]) break;
        if (--sr()[SR_REPEAT]) break;
        o->phase = A_OVER;
        W(0x0642, 0);
        W(0xF0, 1);                                           /* boss_phase $FF: the castle is cleared (mm6_wily2.c) */
        if (en_trace()) fprintf(stderr, "[boss2w] Wily 6 over: stage clear\n");
        break; }
    }
}
static void ai_alien(Obj *o)
{
    switch (o->phase) {
    case A_WAIT:
        o->hidden = 1; o->cls = 0;
        if (!b2w_locked(PAGE)) return;
        memset(sr(), 0, EN_STAGE_RAM);
        sr()[SR_FIGHT] = 1; sr()[SR_SUB] = 1; sr()[SR_BEAM] = 1;
        o->slot = b2w_to_slot8(o->slot);                      /* (the framework stores o into o->slot) */
        b2w_start_bar(o);
        SOUND(0x0C);                                          /* MM2 $0B */
        put(o, b2w_rd(11, 0xA4BDu + BOSS_ID), b2w_rd(11, 0xA4CBu + BOSS_ID));
        {   /* weapon_spawn_projectile preset $0F (the beam) in slot $0E at (B4,08) */
            int s = en_spawn(o->stage, B2W_A_BEAM, b2w_cam_x() + 0xB4, 0x08, 0);
            int vy = (int16_t)(b2w_rd(15, 0xD4BBu + 0x0F) << 8 | b2w_rd(15, 0xD4A9u + 0x0F));
            if (s >= 0) en_set_speed(s, 0, -vy);
        }
        o->timer = 0x7D; o->aux = 0;
        o->phase = A_INTRO;
        hold_input();
        return;
    case A_INTRO: intro(o); break;
    case A_FIGHT: fight(o); break;
    case A_DEAD: reveal(o); break;
    default: hold_input(); o->hidden = 1; o->cls = 0; return;
    }
    if (sr()[SR_STARS]) sr()[SR_T]++;
    if (sr()[SR_BG] & (BG_STARS | BG_REVEAL)) b2w_layer(o->stage, 0, (uint8_t)-(int)sr()[SR_CAM]);
}

/* ---- the forms and props (B2W_A_*): drawn where the boss slot is ---- */
static void ai_form(Obj *o)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (o->phase & 0x80) {                                    /* a prop: preset $10 (bit 0) / $11 (bit 1) */
        if (sr()[SR_FIGHT] && (sr()[SR_PROPS] >> (o->phase & 1) & 1)) { en_loop_all(o); return; }
        if (sr()[SR_FIGHT] && sr()[SR_FORM] == o->kd->type) o->phase = 0;   /* it goes on as the boss's sprite */
        else { o->fate = 2; return; }
    }
    if (!sr()[SR_FIGHT] || sr()[SR_FORM] != o->kd->type) { o->fate = 2; return; }
    o->x = en_get_x(8); o->y = en_get_y(8);
    o->right = (R(O_FLAGS + 8) & 0x40) != 0;
    en_hold(o, sr()[SR_FANIM]);
}
/* preset $0F: the beam the Alien comes down in */
static void ai_beam(Obj *o)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (!sr()[SR_FIGHT] || !sr()[SR_BEAM] || sr()[SR_BEAM] == 3) { o->fate = 2; return; }
    en_move_free(o);
    if (px(o->y) >= 0x90 && sr()[SR_BEAM] == 1) sr()[SR_BEAM] = 2;
    if (px(o->y) >= 0xE0) { sr()[SR_BEAM] = 3; o->fate = 2; return; }
    en_loop_all(o);
}
/* $6F: 6 damage, cannot be shot */
static void ai_shot(Obj *o)
{
    o->cls = (uint8_t)(0xD0 | (o->kd->contact & 0x0F));
    W(O_INBOX + o->slot, 0);
    en_hold(o, 0);
    en_move_free(o);
}

AiFn b2w_alien_ai(uint8_t type)
{
    switch (type) {
    case B2W_ALIEN: return ai_alien;
    case B2W_A_BEAM: return ai_beam;
    case B2W_A_APPEAR: case B2W_A_FORM: case B2W_A_WILY: case B2W_A_MACHINE: case B2W_A_JUMP: case B2W_A_BEG: case B2W_A_LENS:
        return ai_form;
    case SHOT: return ai_shot;
    default: return NULL;
    }
}

/* ---- per frame (frame_end): the layer's picture, the reveal's tiles, Time Stopper ---- */
static uint8_t s_nt[0x400];                                   /* (rebuilt every frame: not state) */
static void upload_nt(const uint8_t *want)
{
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800) return;
    for (int r = 0; r < 32; ++r)
        if (memcmp(ci + 0x400 + r * 32, want + r * 32, 32)) cyc_mod_ciram_upload(0x400 + (size_t)r * 32, want + r * 32, 32);
}
static void reveal_nt(void)                                   /* bank $04 layout screen $20 (MM2 reads it at $8D00) */
{
    memset(s_nt, 0, sizeof s_nt);
    for (unsigned col = 0; col < 8; ++col)
        for (unsigned row = 0; row < 8; ++row) {
            unsigned mt = b2w_rd(4, 0x8500u + 0x20u * 0x40u + col * 8u + row);
            s_nt[0x3C0 + row * 8 + col] = b2w_rd(4, 0x8400u + mt);
            for (unsigned q = 0; q < 4; ++q) {
                unsigned qx = q >> 1, qy = q & 1, g = b2w_rd(4, 0x8000u + mt * 4u + q) & 0x3Fu;
                unsigned tr = row * 4 + qy * 2, tc = col * 4 + qx * 2;
                uint8_t t[4] = {(uint8_t)(g * 4), (uint8_t)(g * 4 + 2), (uint8_t)(g * 4 + 1), (uint8_t)(g * 4 + 3)};   /* TL TR BL BR */
                for (unsigned i = 0; i < 4; ++i) {
                    unsigned r = tr + (i >> 1), c = tc + (i & 1);
                    if (r < 30) s_nt[r * 32 + c] = t[i];
                }
            }
        }
}
static void poke_chr(uint16_t at, const uint8_t *chr, uint8_t b) { if (chr[at] != b) cyc_mod_chr_poke(at, b); }
/* the selected weapon is one of the chart's themed picks for the Alien (mm6_weak.c) */
static int themed_selected(void)
{
    int k = mm6_weapons_selected();
    for (int g = 1; g <= 5; ++g)
        if (g != 2 && k && mm6_weak_fortress_pick(BOSS_ID, g) == k) return 1;
    return 0;
}
void b2w_alien_frame(int k)
{
    if (k != WILY6 || !sr()[SR_FIGHT] || !en_count(k, B2W_ALIEN)) return;
    if (sr()[SR_FIGHT] == 1 && R(O_PHASE + 8) == A_FIGHT && mm6_weapons_freezes(8) && !themed_selected())
        W(O_HP + 8, HP_FULL);                                 /* Time Stopper (and any freeze but a themed pick's: Rain Flush) */
    uint8_t bg = sr()[SR_BG];
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    if (bg & BG_REVEAL) {
        if (chr && len >= 0x2000)
            for (unsigned i = 0; i < 0x1000; ++i) poke_chr((uint16_t)i, chr, b2w_rd(8, 0x9400u + i));
        reveal_nt();
        upload_nt(s_nt);
    } else if (bg & BG_STARS) {
        const uint8_t *ci = cyc_ppu_ciram(&len);
        if (ci && len >= 0x800) { memcpy(s_nt, ci, 0x400); upload_nt(s_nt); }
    }
    chr = cyc_chr_ram(&len);
    if ((bg & BG_SPRITES) && chr && len >= 0x2000) {          /* bank $05 room $0F's overlay record */
        unsigned rec = 0xB460u + b2w_rd(5, 0xB42Cu + 0x0F);
        for (unsigned p = 0; p < 6; ++p) {
            unsigned pg = b2w_rd(5, rec + 2 * p), b = b2w_rd(5, rec + 2 * p + 1);
            if (pg < 0x80 || pg >= 0xC0 || b >= 0x0F) continue;
            for (unsigned i = 0; i < 256; ++i) poke_chr((uint16_t)(0x1A00 + p * 256 + i), chr, b2w_rd(b, (pg << 8) + i));
        }
    }
}

/* 3F:E27A (MM6's sprite pass, after the objects): the 13 stars after the objects' sprites */
static int on_sprites(uint16_t addr)
{
    (void)addr;
    if (cyc_mod_isolated() || R(0x51) != 0 || mm6_crossover_current() != WILY6) return 0;
    if (!sr()[SR_FIGHT] || !sr()[SR_STARS] || !en_count(WILY6, B2W_ALIEN)) return 0;
    unsigned p = b2w_rd(15, 0xF980u + 0x70) | b2w_rd(15, 0xFA80u + 0x70) << 8;   /* sprite def $70 */
    if (p < 0xC000) return 0;
    for (unsigned i = 0; i < 13; ++i) {
        unsigned xf = b2w_rd(11, 0x9C43u + i), n = xf & 0x0F;
        int y = b2w_rd(11, 0x9C36u + i);
        int x = (int)(((xf & 0xF0) | 4) + b2w_rd(14, 0xBBABu + (n & 1)) * sr()[SR_T]) & 0xFF;
        unsigned f = b2w_rd(15, p + 2 + n);
        if (!f) continue;
        unsigned q = b2w_rd(10, 0x8100u + f) | b2w_rd(10, 0x8300u + f) << 8, oid = b2w_rd(10, q + 1);
        unsigned op = b2w_rd(10, 0x8400u + oid) | b2w_rd(10, 0x8500u + oid) << 8;
        int dy = (int8_t)b2w_rd(10, op + 2), dx = (int8_t)b2w_rd(10, op + 3);
        int sy = y + dy, sxp = x + dx, o = R(0x8C);
        if (o >= 0xFC) return 0;                                /* (the OAM is full) */
        if (sxp < 0 || sxp > 0xFF || sy < 0 || sy >= 0xEF) continue;
        W(0x0200 + o, sy); W(0x0201 + o, b2w_rd(10, q + 2)); W(0x0202 + o, b2w_rd(10, q + 3) & 0xC3); W(0x0203 + o, sxp);
        W(0x8C, o + 4);
    }
    return 0;
}
void b2w_alien_register(void)
{
    if (!nes_mod_register_function_entry_plugin("mm6.boss2w.stars", 0xE27A, on_sprites) ||
        !nes_mod_set_function_hook_enabled("mm6.boss2w.stars", 1))
        fprintf(stderr, "[boss2w] hook mm6.boss2w.stars not registered\n");
}
