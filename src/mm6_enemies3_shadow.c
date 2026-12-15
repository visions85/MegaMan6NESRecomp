/* MM3 enemies of Shadow Man's stage (mm6_enemies_ai.h).
 *
 * Walking Bomb ($37), Parasyu ($38) and Hologran ($3A) with its lights-out
 * gimmick (BG palette fade, run by the stage tick). Numbers are MM3's
 * (main_walking_bomb, main_part_spawner, main_parasyu, main_hologran,
 * palette_fade_tick). */
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mod_function_hooks.h"
#include <stddef.h>
#include <stdlib.h>

static int dist_x(const Obj *o) { int x, y; en_player_pos(&x, &y); return abs(x - px(o->x)); }
/* a weapon hit in the inbox (not the player's touch / stand / push codes) */
static int weapon_hit(const Obj *o)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    return v && v != 0x20 && v != 0x30 && v != 0x40;
}

/* ---- $37 Walking Bomb ----------------------------------------------------- */
/* Walks at 1 px/f (sign of vx = direction; the art is never flipped) with
 * entity gravity. On the ground, a wall makes it hop (anim $52, 5.16 px/f
 * up); the 4th hop in a row turns it round instead; open ground resets the
 * count. Any weapon hit (the shot is used up) turns it into a blast: anim $71
 * with 6 contact damage that puts out 8 more blast pieces, two per anim frame,
 * at (12,-12) (-12,12) (-16,0) (16,0) (-12,-12) (12,12) (0,-16) (0,16).
 * phase: WALK; BLAST (timer = pieces out, aux = anim time); PIECE (aux = anim
 * time). WALK: timer = hop count, aux bit7 = hop anim shown, bits 0-6 = walk
 * anim time. */
enum { WB_INIT, WB_WALK, WB_BLAST, WB_PIECE = 0x80 };
static void walking_bomb_blast(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    o->cls = 0xD0 | 6;                                    /* contact only, shots pass through */
    o->hitbox = o->phase == WB_PIECE ? 0x2A : 0x44;       /* $80: |dx| < 15, |dy| < 19; $82: < 20, < 24 */
    int t = o->aux;
    if (t >= en_anim_len(o, 0x71) - 3) { o->fate = 2; return; }   /* the 6th frame is def 0: gone */
    en_anim(o, 0x71, t, 0);
    if (o->phase == WB_BLAST && t % 3 == 2 && o->timer < 8) {
        static const int8_t k_off[8][2] = {{12, -12}, {-12, 12}, {-16, 0}, {16, 0}, {-12, -12}, {12, 12}, {0, -16}, {0, 16}};
        for (int k = 0; k < 2 && o->timer < 8; ++k) {
            int s = en_spawn(o->stage, 0x37, px(o->x) + k_off[o->timer][0], px(o->y) + k_off[o->timer][1], 0);
            if (s < 0) break;
            W(O_PHASE + s, WB_PIECE);
            o->timer++;
        }
    }
    o->aux = t + 1;
}
static void walking_bomb(Obj *o)
{
    if (o->phase >= WB_BLAST) { walking_bomb_blast(o); return; }
    o->right = 0;
    if (o->phase == WB_INIT) {
        int x, y; en_player_pos(&x, &y);
        o->vx = x > px(o->x) ? 0x100 : -0x100;
        o->phase = WB_WALK; o->timer = 0; o->aux = 0;
    }
    o->cls = 0x10 | 4;                                    /* hitbox $82: contact, its own weapon check */
    if (weapon_hit(o)) {
        SOUND(0x35);
        o->phase = WB_BLAST; o->timer = 0; o->aux = 1; o->vx = o->vy = 0;
        o->cls = 0xD0 | 6; o->hitbox = 0x44;
        en_anim(o, 0x71, 0, 0);
        return;
    }
    en_gravity3(o);
    int32_t x0 = o->x;
    int landed = en_move_terrain(o, 12, 12);              /* walls probe x+-12, floor y+12 */
    int wall = o->x == x0;
    if (landed) {
        if (wall) {
            o->aux |= 0x80;
            if (++o->timer == 4) { o->vx = -o->vx; o->timer = 0; o->aux = 0; }
            else o->vy = -0x529;
        } else {
            if (o->aux & 0x80) o->aux = 0;
            o->timer = 0;
        }
    }
    if (o->aux & 0x80) en_anim_hold(o, 0x52, 0);
    else {
        en_anim(o, 0x51, o->aux, 1);
        o->aux = (o->aux + 1) % en_anim_len(o, 0x51);
    }
}

/* ---- $38 Parasyu ----------------------------------------------------------- */
/* Invisible at the top of the screen until the player is within 100 px; then
 * it shows and drops at 3 px/f for 34/42/38/46 frames, sheds the chute
 * (anim $4D, held on its last frame after 2 frames) and swoops: 7 speed steps
 * of 5 frames (Bomb Flier table entries 9-15: y + = down, |x| in its
 * direction), turns round, drifts down at 0.5 px/f for 16 frames, repeats.
 * Direction = sign of vx (never 0). phase: INIT, WAIT, CHUTE (aux = delay),
 * SWOOP (timer bit7 = anim locked, bits 4-6 = step, bits 0-3 = frames held;
 * aux = anim time until locked), DRIFT (aux = frames left). */
enum { PA_INIT, PA_WAIT, PA_CHUTE, PA_SWOOP, PA_DRIFT };
static void parasyu(Obj *o)
{
    static const int16_t k_y[7] = {0x011B, 0x00D9, 0x0075, 0x0000, -0x0075, -0x00D9, -0x011B};
    static const int16_t k_x[7] = {0x0075, 0x00D9, 0x011B, 0x0133, 0x011B, 0x00D9, 0x0075};
    if (o->phase == PA_INIT) {
        int x, y; en_player_pos(&x, &y);
        o->vx = x > px(o->x) ? 1 : -1;
        o->phase = PA_WAIT;
    }
    if (o->phase == PA_WAIT) {
        o->hidden = 1; o->cls = 0;
        W(O_INBOX + o->slot, 0);
        en_anim_hold(o, 0x4C, 0);
        if (dist_x(o) >= 0x64) return;
        static const uint8_t k_delay[4] = {0x22, 0x2A, 0x26, 0x2E};
        o->aux = k_delay[(R(0xF3) + o->slot) & 3];
        o->phase = PA_CHUTE;
        return;
    }
    o->right = 0;
    o->cls = 0x10 | 4;
    if (en_take_hits(o) == 2) return;
    int dir = o->vx >= 0 ? 1 : -1;
    switch (o->phase) {
    case PA_CHUTE:
        en_anim_hold(o, 0x4C, 0);
        if (o->aux) { o->aux--; o->y += 0x300; break; }
        o->phase = PA_SWOOP; o->timer = 0; o->aux = 0;
        en_anim_hold(o, 0x4D, 0);
        break;
    case PA_SWOOP: {
        int step = (o->timer >> 4) & 7, hold = o->timer & 15, lock = o->timer & 0x80;
        if (!lock) {
            int t = o->aux++;
            en_anim_hold(o, 0x4D, t < 18 ? t / 9 : 3);
            if (t >= 18) lock = 0x80;
        } else en_anim_hold(o, 0x4D, 3);
        if (hold == 0) {
            o->vy = k_y[step];
            o->vx = dir * k_x[step];
            if (++step == 7) { o->vx = -o->vx; dir = -dir; o->phase = PA_DRIFT; o->aux = 16; step = 0; }
            hold = 5;
        }
        hold--;
        o->timer = lock | step << 4 | hold;
        o->y += o->vy;
        o->x += dir * abs(o->vx);
        break;
    }
    case PA_DRIFT:
        en_anim_hold(o, 0x4D, 3);
        /* back to the swoop with the last step's x speed and frames left (MM3 keeps
         * them), y speed is this 0.5 px/f until the next step loads */
        if (--o->aux <= 0) { o->phase = PA_SWOOP; o->aux = 16; o->timer |= 0x80; }
        o->vy = 0x80;
        o->y += o->vy;
        break;
    }
}

/* ---- $3A Hologran ----------------------------------------------------------- */
/* Drifts at 0.5 px/f (sign of vx; not flipped) on its first anim frame. When
 * the player comes within 97 px (once): its anim plays frames 1-2 once, it
 * stops for 60 frames, then drifts on at 0.25 px/f, and the lights go out
 * (the stage tick fades the BG palette while a triggered Hologran lives).
 * Contact 3, shootable (3 HP). phase: INIT, DRIFT, LIT (aux = anim time). */
enum { HG_INIT, HG_DRIFT, HG_LIT };
enum { SR_DARK_KEEP, SR_LEVEL, SR_STEP, SR_STARS, SR_FAST, SR_SLOW, SR_PA_T, SR_PA_STEP, SR_PA_LIT };   /* en_stage_ram() bytes */
static void hologran(Obj *o)
{
    if (o->phase == HG_INIT) {
        int x, y; en_player_pos(&x, &y);
        o->vx = x > px(o->x) ? 0x80 : -0x80;
        o->phase = HG_DRIFT;
    }
    o->right = 0;
    if (en_take_hits(o) == 2) return;
    if (o->phase == HG_LIT) {
        en_stage_ram()[SR_DARK_KEEP] = 2;
        int t = o->aux < 10 ? o->aux++ : 10;
        en_anim_hold(o, 0xB2, t < 5 ? 1 : t < 10 ? 2 : 0);
    } else en_anim_hold(o, 0xB2, 0);
    if (o->timer) { o->timer--; return; }
    o->x += o->vx;
    if (o->phase == HG_DRIFT && dist_x(o) < 0x61) {
        o->phase = HG_LIT; o->aux = 0; o->timer = 0x3C - 1;
        o->vx = o->vx > 0 ? 0x40 : -0x40;
        en_stage_ram()[SR_DARK_KEEP] = 2;
        en_anim_hold(o, 0xB2, 1);
    }
}

AiFn mm6_ai3_shadow(uint8_t mm3)
{
    switch (mm3) {
    case 0x37: return walking_bomb;
    case 0x38: return parasyu;
    case 0x3A: return hologran;
    default: return NULL;
    }
}

/* The stars (MM3 prepare_oam_buffer, $71 / $72): when the fade reaches full
 * dark, 12 sprites are copied from overlay_sprite_data ($C6D8: y, tile, attr,
 * x; tiles $F1 / $F2 of MM3 sprite CHR page $17, palette 2) to OAM 0-11, ahead
 * of every entity sprite; each frame sprites 0-5 move 1 px left and 6-11 1 px
 * on even frames (x wraps). They go when the fade back in is complete. Here
 * the stage tick keeps the two x offsets (SR_FAST, SR_SLOW; SR_STARS = STARS_ON
 * while shown) and the hook at 3F:E1E1 (MM6's object sprite pass, $8C = next
 * OAM byte) puts the 12 sprites first. Their two tiles go to sprite tile ids
 * in $A0-$FF that no enemy of the room uses. */
#define SHADOW_STAGE 15
#define STARS_ON 0x5A
#define STAR_DATA 0x3C6D8u                                 /* fixed bank $C6D8 */
#define STAR_CHR (0x40000u + 0x17u * 0x400u)               /* MM3 CHR page $17: sprite tiles $C0-$FF */
static int star_tiles(uint8_t ids[2])
{
    const Mm2Stage *g = &k_mm2_stage[SHADOW_STAGE];
    int page = R(0x57), n = 0;
    uint8_t used[0x60] = {0};
    for (unsigned i = 0; i < g->nrooms; ++i) {
        const Mm2Room *rm = &k_mm2_room[g->room + i];
        if (page < rm->first || page > rm->last) continue;
        for (unsigned t = 0; t < rm->ntiles; ++t)
            if (k_mm2_tile[rm->tiles + t].tile >= 0xA0) used[k_mm2_tile[rm->tiles + t].tile - 0xA0] = 1;
    }
    for (int id = 0xFF; id >= 0xA0 && n < 2; --id)
        if (!used[id - 0xA0]) ids[n++] = (uint8_t)id;
    return n == 2;
}
static int stars_shown(void)
{
    return !cyc_mod_isolated() && en_mm3() && mm6_crossover_current() == SHADOW_STAGE && R(0x51) == 0 &&
           en_stage_ram()[SR_STARS] == STARS_ON;
}
static void stars_tiles(void)
{
    uint8_t ids[2];
    const uint8_t *m = en_mm3();
    if (!star_tiles(ids)) return;
    for (int t = 0; t < 2; ++t)
        for (int i = 0; i < 16; ++i)
            cyc_mod_chr_poke((uint16_t)(0x1000 + ids[t] * 16 + i), m[STAR_CHR + ((0xF1u + (unsigned)t) & 0x3Fu) * 16u + (unsigned)i]);
}
static int on_sprites(uint16_t addr)
{
    (void)addr;
    uint8_t ids[2];
    if (!stars_shown() || !star_tiles(ids)) return 0;
    const uint8_t *m = en_mm3(), *r = en_stage_ram();
    int at = R(0x8C);
    if (at > 0x100 - 4 * 12) return 0;
    for (int i = 0; i < 12; ++i, at += 4) {
        const uint8_t *sp = m + STAR_DATA + 4u * (unsigned)i;
        W(0x0200 + at, sp[0]);
        W(0x0201 + at, sp[1] == 0xF1 ? ids[0] : ids[1]);
        W(0x0202 + at, sp[2]);
        W(0x0203 + at, sp[3] + (i < 6 ? r[SR_FAST] : r[SR_SLOW]));
    }
    W(0x8C, at);
    return 0;
}
void mm6_shadow_stars_register(void) { nes_mod_register_function_entry_plugin("mm6.shadow.stars", 0xE1E1, on_sprites); }
void mm6_shadow_stars_enable(int on) { nes_mod_set_function_hook_enabled("mm6.shadow.stars", on); }

/* Palette animation $0A (bank $09 palette_anim_update, every room): BG palette 1 colours 1-3 cycle
 * 26 16 06 / 16 06 26 / 06 26 16, one step every 9 frames (tick rate 8). MM3 skips it while a fade
 * is active ($1C) and runs it again once the lights are fully out ($1C cleared at $1D = $50), writing
 * the colours undimmed into both palette buffers ($0600 / $0620), so the next fade starts from them.
 * en_stage_ram: SR_PA_T frame counter, SR_PA_STEP colour set 0-2, SR_PA_LIT = palette 1 was
 * written undimmed in the dark (cleared when the fade moves again). */
static const uint8_t k_pa[3][3] = {{0x26, 0x16, 0x06}, {0x16, 0x06, 0x26}, {0x06, 0x26, 0x16}};

/* Lights out (MM3 palette_fade_tick): while a triggered Hologran lives, every
 * 4 frames the BG palette becomes the room palette minus $10, $20, $30, $40
 * (below 0: $0F black); when none is left it comes back from minus $30 in the
 * same steps. Sprites keep their colours. The room palette is MM3's (the one
 * the crossover loads for the stage), read from the MM3 ROM, with palette 1's
 * animated colours. At full dark the stars come on; they go when the palette
 * is whole again. */
void mm6_tick3_shadow(void)
{
    uint8_t *r = en_stage_ram();
    const uint8_t *m = en_mm3();
    if (!m) return;
    if (r[SR_STARS] == STARS_ON) {                        /* scroll_overlay_sprites */
        r[SR_FAST]--;
        if (!(R(0xF3) & 1)) r[SR_SLOW]--;
        stars_tiles();
    } else r[SR_STARS] = 0;
    int want = r[SR_DARK_KEEP] ? 4 : 0, lv = r[SR_LEVEL], fading = lv != want;
    if (r[SR_DARK_KEEP]) r[SR_DARK_KEEP]--;
    if (!fading && ++r[SR_PA_T] >= 9) {                   /* palette_anim_tick */
        r[SR_PA_T] = 0;
        r[SR_PA_STEP] = (uint8_t)(r[SR_PA_STEP] >= 2 ? 0 : r[SR_PA_STEP] + 1);
        r[SR_PA_LIT] = (uint8_t)(lv != 0);
        for (int i = 0; i < 3; ++i) W(0x0365 + i, k_pa[r[SR_PA_STEP]][i]);
        W(0x46, 1);
    }
    if (!fading) { r[SR_STEP] = 0; if (!lv) return; }
    else if (++r[SR_STEP] >= 4) {
        r[SR_STEP] = 0;
        r[SR_PA_LIT] = 0;
        if (want > lv) lv++;
        else lv = lv > 3 ? 3 : lv - 1;                   /* fade-in starts at minus $30 */
        r[SR_LEVEL] = (uint8_t)lv;
        if (lv == 4) { r[SR_STARS] = STARS_ON; r[SR_FAST] = r[SR_SLOW] = 0; stars_tiles(); }   /* $71: load */
        if (lv == 0) r[SR_STARS] = 0;                     /* $1D = $F0: $72 = 0 */
    } else if (!lv) return;
    /* stage bank 7: room palette index $AA61, palettes $AA82 + 20 * index; palette 1 animated */
    const uint8_t *pal = m + 7 * 0x2000 + ((0xAA82u + 20u * m[7 * 0x2000 + 0x0A61]) & 0x1FFF);
    int dirty = 0;
    for (int i = 0; i < 16; ++i) {
        int base = i >= 5 && i <= 7 ? k_pa[r[SR_PA_STEP]][i - 5] : pal[i] & 0x3F;
        int c = i >= 5 && i <= 7 && r[SR_PA_LIT] ? base : base - lv * 0x10;
        uint8_t v = (uint8_t)(c < 0 ? 0x0F : c);
        if (R(0x0360 + i) != v) { W(0x0360 + i, v); dirty = 1; }
    }
    if (dirty) W(0x46, 1);
}
