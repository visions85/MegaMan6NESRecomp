/* MM2's Wily Castle intro and Wily map (MM2 bank $0D, wily_map_screen_init 0D:2028 onward),
 * re-implemented in C and shown inside MM6's own castle-map screen (3B:BA9D Wily / 3B:BB06
 * Mr. X; both continue at the common part 3B:BB4C). Design: tools/crossover/mm2/WILY_DESIGN.md
 * "Cutscenes"; MM2 research: tools/crossover/mm2/MM2_WILY.md section 5.2.
 *
 * Taking the screen over. While mm6_wily2_map_pending() (worker F, src/mm6_wily2.c) says 8-13:
 * - hook mm6.scene2.map at 3B:BB4C (JSR CA89, MM6's fade-in): rendering off, MM2's CHR group 1
 *   and the two nametables written (sky at CIRAM $000 = NT $2000, the castle at CIRAM $400 =
 *   NT $2800; horizontal mirroring through MM6's NMI mirroring byte $FB), then the hook "returns"
 *   through a pushed address $BB4E, so MM6 continues at BB4F: LDA #$F0 / JSR C5F6 (wait).
 * - hook mm6.scene2.wait at 3E:C5F6, for that call only (return address $BB53 on the stack):
 *   runs one MM2 frame (everything MM2 does up to its next wait_for_vblank_0D), puts the OAM
 *   into $0200, the palette into MM6's buffer $0360 ($46 = 1: the NMI uploads it, $48 = 0 no
 *   dimming) and the scroll into $F7 / $F9 / $FA, sets A = 1 (wait one frame) and rewrites the
 *   return address to $BB4E, so MM6 comes back to the same LDA / JSR: MM6 is held in its frame
 *   wait, one frame per MM2 frame. When the scene ends, the MM6 bytes it changed are restored,
 *   rendering is off and dark ($FD = 0, $48 = $50, as MM6's own fade-out CA3D leaves them), and
 *   the return address becomes $BB9D: MM6 runs the map routine's RTS at BB9E and loads the stage.
 * The stack edits are machine state, the scene state a savestate record (mm6.scene2), so a
 * savestate taken mid-scene resumes it.
 *
 * Every asset is read from the MM2 ROM at run time (addresses are MM2 bank $0D labels): the
 * CHR group tables through chr_ram_bank_load's own operands (0F:C644), the castle nametable
 * (bank $03 $AC00), the sky fill (wily_nametable_fill_tiles), palettes, entity sprite frames,
 * star / header / route OAM records, the bounce tables and the route lengths.
 *
 * Sound: MM2 tracks $12 (intro) / $11 (map) and sounds $28 / $FD on the mod's MM2 driver
 * (mm6_music_mm2). MM6 is asked for its silent track $1A when the scene starts; MM2 requests are
 * passed on only once MM6's request byte $DC is free, so MM6's own request cannot cancel them. */
#include "mm6_scene2.h"
#include "mm6_ending2.h"
#include "mm6_scene3.h"
#include "mm6_scene4.h"
#include "mm6_scene5.h"   /* [C5] */
#include "mm6_scene1.h"
#include "mm6_crossover.h"
#include "mm6_music.h"
#include "cyc_core.h"
#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_runtime.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))

/* worker F's (src/mm6_wily2.c); weak so this file links before F's lands. */
int mm6_wily2_map_pending(void) __attribute__((weak));

/* ---- MM2 bank $0D labels (bank0D_menus.asm) -------------------------------------- */
enum {
    A_NT_FILL   = 0x9B83,   /* wily_nametable_fill_tiles: 16 tiles, 64 each */
    A_MAP_PAL   = 0x9B93,   /* wily_map_palette_data, 32 */
    A_FLASH_PAL = 0x9BB3,   /* wily_map_flash_palette_data, 32 */
    A_SPR_LO    = 0x9BD3,   /* entity_sprite_ptr_lo, 11 */
    A_SPR_HI    = 0x9BDE,   /* entity_sprite_ptr_hi, 11 */
    A_STARS     = 0x9D6F,   /* star_y_offset / star_tile_1 / star_attr / star_x_offset: 5 records */
    A_BOUNCE_T  = 0x9D83,   /* bounce_entity_type */
    A_ACC_SUB   = 0x9D88,   /* bounce_accel_sub */
    A_ACC_WHOLE = 0x9D8A,   /* bounce_accel_whole */
    A_HEADER    = 0x9D8C,   /* wily_map_header_oam, $24 bytes */
    A_RT_START  = 0x9DA8,   /* wily_map_scroll_start, indexed by current_stage */
    A_RT_END    = 0x9DA9,   /* wily_map_scroll_end, indexed by current_stage */
    A_ROUTE     = 0x9DB7,   /* wily_map_route_oam */
    A_FADE_PAL  = 0x9E87,   /* wily_fade_palette_data, 3 x 32 */
    A_CHR_LOAD  = 0xC644,   /* 0F: chr_ram_bank_load */
};
/* MM6 RAM the scene drives (all restored at the end) */
enum { M_FB = 0xFB, M_FC = 0xFC, M_FA = 0xFA, M_F7 = 0xF7, M_F9 = 0xF9, M_F8 = 0xF8, M_F4 = 0xF4, M_FD = 0xFD,
       M_SY = 0x069C, M_SX = 0x069D };
static const uint16_t k_saved[] = {M_FB, M_FC, M_FA, M_F7, M_F9, M_F8, M_F4, M_SY, M_SX};
#define NSAVED (sizeof k_saved / sizeof k_saved[0])

enum { P_OFF, P_WALK, P_IDLE, P_RISE, P_SHIMMER, P_LAND, P_BOUNCE, P_FALL, P_WAIT62, P_FLASH_INIT, P_FLASH,
       P_PRE, P_GROW, P_HOLD, P_FADE, P_FADEHOLD, P_END, P_EXIT };

/* scene state (savestate record "mm6.scene2") */
typedef struct {
    uint8_t phase, stage, fc, gc, gp, flag, sy, sy_sub, rendering, nsnd;
    uint8_t type[3], xs[3], x[3], y[3], xsub[3], ysub[3], af[3];
    uint8_t anim_id, vel, vel_sub;
    uint8_t snd[6];
    uint8_t saved[NSAVED];
    uint16_t frames;
    uint8_t pal[32];
    uint8_t oam[256];
} Scene;
static Scene S;
static int s_on;

static const uint8_t *mm2(unsigned bank, unsigned addr)
{
    const uint8_t *p = mm6_crossover_mm2();
    return p ? p + bank * 0x4000u + (addr - (bank == 0x0F ? 0xC000u : 0x8000u)) : NULL;
}
static uint8_t d(unsigned addr) { return mm2(0x0D, addr)[0]; }

static int pending(void)
{
    const char *e = getenv("MM6_WILY2_SCENE");      /* QA override */
    if (e && *e) { int v = atoi(e); return v >= 8 && v <= 13 ? v : -1; }
    return mm6_wily2_map_pending ? mm6_wily2_map_pending() : -1;
}

static void sound(uint8_t id) { if (S.nsnd < sizeof S.snd) S.snd[S.nsnd++] = id; }

/* ---- MM2's helpers ----------------------------------------------------------------- */
static void clear_oam(void) { memset(S.oam, 0xF8, sizeof S.oam); }   /* clear_oam_buffer: every byte $F8 */

static void update_anim(void)                                        /* update_animation_frame */
{
    if (++S.af[1] < 6) return;
    S.af[1] = 0;
    if (++S.type[1] >= 4) S.type[1] = 1;
}

static uint8_t s_t00;                                                /* temp_00: OAM write index */
static void draw(int slot)                                           /* entity_update_handler */
{
    uint8_t t = S.type[slot];
    const uint8_t *rec = mm2(0x0D, (unsigned)(d(A_SPR_HI + t) << 8 | d(A_SPR_LO + t)));
    int n = rec[0];
    for (int i = 0; i < n; ++i) {
        const uint8_t *r = rec + 1 + 4 * i;
        S.oam[s_t00] = (uint8_t)(r[0] + S.y[slot]);
        S.oam[(uint8_t)(s_t00 + 1)] = r[1];
        S.oam[(uint8_t)(s_t00 + 2)] = r[2];
        unsigned x = (unsigned)r[3] + S.x[slot];
        if ((uint8_t)(S.xs[slot] + (x >> 8)) != 0) { S.oam[s_t00] = 0xF8; continue; }   /* off screen: slot reused */
        S.oam[(uint8_t)(s_t00 + 3)] = (uint8_t)x;
        s_t00 = (uint8_t)(s_t00 + 4);
    }
}
static void update_all(void) { clear_oam(); s_t00 = 0; for (int i = 0; i < 3; ++i) draw(i); }   /* update_all_entities */

static void apply_gravity(void)                                      /* apply_gravity: the pan */
{
    if (S.sy == 0 && S.flag) return;
    unsigned s = (unsigned)S.sy_sub + 0x80;
    S.sy_sub = (uint8_t)s;
    uint8_t y = (uint8_t)(S.sy + (s >> 8));
    if (y == 0xF0) { S.flag = 2; y = 0; }
    S.sy = y;
}

static void stars(void)                                              /* render_stars_overlay */
{
    uint8_t base;
    if (S.flag) base = 0x6F;
    else {
        if (S.sy <= 0x5F) return;                                    /* $015F - scroll_y >= $100 */
        base = (uint8_t)(0x5F - S.sy);
    }
    for (int i = 0; i < 5; ++i) {
        const uint8_t *r = mm2(0x0D, A_STARS + 4u * (unsigned)i);
        unsigned y = (unsigned)r[0] + base;
        if (y > 0xFF || y >= 0xF0) continue;
        S.oam[0xEC + 4 * i] = (uint8_t)y;
        S.oam[0xED + 4 * i] = r[1];
        S.oam[0xEE + 4 * i] = r[2];
        S.oam[0xEF + 4 * i] = r[3];
    }
}

static void route_render(uint8_t n)                                  /* wily_map_route_render */
{
    clear_oam();
    memcpy(S.oam, mm2(0x0D, A_HEADER), 0x24);
    if (!n) return;
    memcpy(S.oam + 0x24, mm2(0x0D, A_ROUTE), n);
    if (S.fc & 0x08) return;
    if (S.stage < 0x0C) {
        int i = (S.stage - 7) * 4;
        S.oam[i + 1] = 0x73;
        S.oam[i + 2] = 0x03;
    }
    S.oam[0x15] = S.oam[0x19] = 0x77;
    S.oam[0x1D] = S.oam[0x21] = 0x78;
    if (S.stage == 0x0D) {
        S.oam[0xF5] = S.oam[0xE9] = 0x77;
        S.oam[0xED] = S.oam[0xF1] = 0x78;
    }
}

/* wait_for_vblank_0D: this frame's picture goes to MM6's buffers for the next NMI */
static void present(void)
{
    for (int i = 0; i < 256; ++i) W(0x0200 + i, S.oam[i]);
    for (int i = 0; i < 32; ++i) W(0x0360 + i, S.pal[i]);
    W(0x46, 1);
    W(0x48, 0);
    W(M_F7, 0); W(M_SX, 0); W(M_SY, 0); W(M_F8, 0); W(M_F4, 0);
    W(M_F9, S.sy);
    W(M_FA, S.flag ? 1 : 0);                 /* sprite_8x16_flag 2 = PPUCTRL bit 1: NT $2800 */
    W(M_FC, 0x90);                           /* MM2's ppuctrl: BG $1000, sprites $0000, NMI */
    W(M_FB, 1);                              /* horizontal mirroring (MM2: MMC1 control $0F) */
    W(M_FD, S.rendering ? 0x1E : 0);
    S.fc++;
    S.frames++;
}

/* ---- the scene: one call = MM2's work up to its next wait_for_vblank_0D ------------ */
static void step(void)
{
    for (;;) switch (S.phase) {
    case P_WALK: {                                                   /* wily_map_walk_loop */
        unsigned s = (unsigned)S.xsub[0] + 0x40;
        S.xsub[0] = (uint8_t)s;
        unsigned x = (unsigned)S.x[0] + 1 + (s >> 8);
        S.x[0] = S.x[1] = (uint8_t)x;
        S.xs[0] = S.xs[1] = (uint8_t)(S.xs[0] + (x >> 8));
        if (S.xs[0] == 0 && S.x[0] >= 0x68) {                        /* wily_map_walk_stop */
            clear_oam(); s_t00 = 0; draw(0); draw(1);
            S.gc = 0x3E;
            S.phase = P_IDLE;
            continue;
        }
        update_anim(); clear_oam(); s_t00 = 0; draw(0); draw(1);
        present();
        return;
    }
    case P_IDLE:                                                     /* wily_map_idle_loop */
        update_anim(); s_t00 = 0; draw(0); draw(1);
        present();
        if (--S.gc == 0) {
            S.type[2] = 0x04; S.x[2] = 0x6C; S.y[2] = 0x70; S.xs[2] = 0x00;
            S.gc = 0x50;
            S.phase = P_RISE;
        }
        return;
    case P_RISE: {                                                   /* wily_map_jump_up_loop */
        unsigned s = (unsigned)S.ysub[0] - 0x80;
        S.ysub[0] = (uint8_t)s;
        S.y[0] = (uint8_t)(S.y[0] - ((s >> 8) & 1));
        update_anim(); update_all();
        present();
        if (--S.gc == 0) { S.gc = 0xFA; S.phase = P_SHIMMER; }
        return;
    }
    case P_SHIMMER:                                                  /* wily_map_shimmer_loop */
        if (++S.af[2] >= 8) {
            S.af[2] = 0;
            if (++S.type[2] >= 6) S.type[2] = 4;
        }
        update_anim(); update_all();
        present();
        if (--S.gc == 0) { S.gc = 0x50; S.phase = P_LAND; }
        return;
    case P_LAND: {                                                   /* wily_map_land_loop */
        unsigned s = (unsigned)S.ysub[0] + 0x80;
        S.ysub[0] = (uint8_t)s;
        S.y[0] = (uint8_t)(S.y[0] + (s >> 8));
        update_anim(); update_all();
        present();
        if (--S.gc == 0) {
            sound(0xFD);
            S.type[0] = 0x06;                                        /* ENTITY_DEATH_EXPLODE */
            S.anim_id = 1;
            S.gc = 0; S.vel_sub = 0; S.vel = 4;
            S.phase = P_BOUNCE;
        }
        return;
    }
    case P_BOUNCE: {                                                 /* wily_map_bounce_main */
        int reverse = 0;
        if (!S.anim_id) {
            int i = S.x[0] < 0x68;
            unsigned v = (unsigned)(S.vel << 8 | S.vel_sub) + (unsigned)(d(A_ACC_WHOLE + i) << 8 | d(A_ACC_SUB + i));
            S.vel = (uint8_t)(v >> 8); S.vel_sub = (uint8_t)v;
            unsigned p = (unsigned)(S.x[0] << 8 | S.xsub[0]) - (unsigned)(S.vel << 8 | S.vel_sub);
            S.x[0] = (uint8_t)(p >> 8); S.xsub[0] = (uint8_t)p;
            reverse = S.x[0] < 0x18;
        } else {
            int i = S.x[0] >= 0x68;
            unsigned v = (unsigned)(S.vel << 8 | S.vel_sub) + (unsigned)(d(A_ACC_WHOLE + i) << 8 | d(A_ACC_SUB + i));
            S.vel = (uint8_t)(v >> 8); S.vel_sub = (uint8_t)v;
            unsigned p = (unsigned)(S.x[0] << 8 | S.xsub[0]) + (unsigned)(S.vel << 8 | S.vel_sub);
            S.x[0] = (uint8_t)(p >> 8); S.xsub[0] = (uint8_t)p;
            if (S.x[0] >= 0x68) {
                S.type[0] = d(A_BOUNCE_T + S.gc);
                reverse = S.x[0] >= 0xB8;
            }
        }
        if (reverse) {                                               /* wily_map_bounce_reverse */
            S.vel = S.vel_sub = 0;
            int was = S.anim_id;
            S.anim_id ^= 1;
            if (was && ++S.gc == 3) sound(0x11);
        }
        clear_oam(); s_t00 = 0; draw(0);                             /* wily_map_bounce_render */
        if (S.type[0] == 0) { S.x[1] = S.x[0]; update_anim(); draw(1); }
        apply_gravity(); stars();
        present();
        if (S.gc == 5) { S.type[0] = 0x0A; S.phase = P_FALL; }      /* wily_map_fall_init: ENTITY_TANISHI */
        return;
    }
    case P_FALL: {                                                   /* wily_map_fall_loop */
        unsigned v = (unsigned)(S.vel << 8 | S.vel_sub) + 0x18;
        S.vel = (uint8_t)(v >> 8); S.vel_sub = (uint8_t)v;
        unsigned p = (unsigned)(S.x[0] << 8 | S.xsub[0]) - (unsigned)(S.vel << 8 | S.vel_sub);
        S.x[0] = (uint8_t)(p >> 8); S.xsub[0] = (uint8_t)p;
        if (S.x[0] < 0x68) {                                         /* wily_map_fall_done */
            clear_oam(); stars();
            S.gc = 0x3E;
            S.phase = P_WAIT62;
            continue;
        }
        clear_oam(); s_t00 = 0; draw(0); apply_gravity(); stars();
        present();
        return;
    }
    case P_WAIT62:                                                   /* wily_map_wait_loop */
        present();
        if (--S.gc == 0) { clear_oam(); S.phase = P_FLASH_INIT; }
        return;
    case P_FLASH_INIT:                                               /* wily_map_flash_palette */
        memcpy(S.pal, mm2(0x0D, A_FLASH_PAL), 32);
        S.gc = 0x37;
        S.phase = P_FLASH;
        continue;
    case P_FLASH:                                                    /* wily_map_flash_loop */
        S.pal[0x10] = (S.gc & 0x08) ? 0x30 : 0x0F;                   /* palette_sprite ($3F10 = backdrop) */
        present();
        if ((int8_t)--S.gc < 0) {
            S.gc = d(A_RT_START + S.stage);
            S.gp = 0x3E;
            S.phase = P_PRE;
        }
        return;
    case P_PRE:                                                      /* wily_map_route_scroll_start */
        route_render(S.gc);
        present();
        if (--S.gp == 0) S.phase = P_GROW;
        return;
    case P_GROW:                                                     /* wily_map_route_scroll_loop */
        if ((S.fc & 0x03) == 0) {
            sound(0x28);
            S.gc = (uint8_t)(S.gc + 4);
            if (S.gc == d(A_RT_END + S.stage)) { S.gp = 0x7D; S.phase = P_HOLD; continue; }
        }
        route_render(S.gc);
        present();
        return;
    case P_HOLD:                                                     /* wily_map_route_hold_frame */
        route_render(S.gc);
        present();
        if (--S.gp == 0) S.phase = P_END;
        return;
    case P_FADE:                                                     /* wily_intro_fade_loop */
        if (--S.gp != 0) { present(); return; }
        S.gp = 8;
        memcpy(S.pal, mm2(0x0D, A_FADE_PAL + S.gc), 32);
        if (S.gc + 0x20 == 0x60) {                                   /* wily_intro_sound */
            sound(0x11);
            S.gp = 2; S.gc = 0xA0;
            S.phase = P_FADEHOLD;
            continue;
        }
        S.gc = (uint8_t)(S.gc + 0x20);
        present();
        return;
    case P_FADEHOLD:                                                 /* wily_intro_wait_outer / inner */
        present();
        if (--S.gc == 0) {
            if (--S.gp) S.gc = 0xA0;
            else { clear_oam(); S.phase = P_FLASH_INIT; }
        }
        return;
    default:
        return;
    }
}

/* wily_map_screen_init up to its first wait: palette, OAM, the stage 8 entities or the 9-13 fade */
static void scene_init(void)
{
    memcpy(S.pal, mm2(0x0D, A_MAP_PAL), 32);
    clear_oam();
    S.rendering = 1;
    if (S.stage < 9) {                                               /* wily_map_normal_init */
        sound(0x12);
        S.xs[0] = S.xs[1] = 0xFF;
        S.x[0] = S.x[1] = 0xD0;
        S.y[0] = 0x68; S.y[1] = 0x80;
        S.type[0] = 0; S.af[1] = 0;
        S.xsub[0] = S.xsub[1] = S.ysub[0] = S.ysub[1] = 0;
        S.type[1] = 1;
        S.phase = P_WALK;
    } else {                                                         /* wily_intro_palette_clear */
        memset(S.pal, 0x0F, 32);
        S.flag = 2;
        stars();
        S.gc = 0; S.gp = 8;
        S.phase = P_FADE;
    }
}

/* The full screen, with rendering off (MM6 is between frames; no NMI work is queued) */
static int build_screen(void)
{
    const uint8_t *code = mm2(0x0F, A_CHR_LOAD);
    if (!code || code[3] != 0xBD || code[8] != 0xBD || code[0x19] != 0xBD || code[0x1E] != 0xBD || code[0x23] != 0xBD) return 0;
    unsigned t_count = (unsigned)(code[5] << 8 | code[4]), t_start = (unsigned)(code[10] << 8 | code[9]);
    unsigned t_page = (unsigned)(code[0x1B] << 8 | code[0x1A]), t_pages = (unsigned)(code[0x20] << 8 | code[0x1F]);
    unsigned t_bank = (unsigned)(code[0x25] << 8 | code[0x24]);
    const unsigned group = 1;                                        /* wily_map_init_ppu: chr_ram_bank_load #$01 */
    unsigned n = mm2(0x0F, t_count + group)[0], e = mm2(0x0F, t_start + group)[0], at = 0;
    W(M_FD, 0);
    cyc_mod_io_write(0x2001, 0);
    for (unsigned k = 0; k < n; ++k, ++e) {
        unsigned bank = mm2(0x0F, t_bank + e)[0], page = mm2(0x0F, t_page + e)[0], pages = mm2(0x0F, t_pages + e)[0];
        if (bank > 0x0E) return 0;
        const uint8_t *src = mm2(bank, page << 8);
        for (unsigned i = 0; i < pages * 256u && at < 0x2000; ++i) cyc_mod_chr_poke((uint16_t)at++, src[i]);
    }
    uint8_t nt[0x400];
    for (int r = 0; r < 16; ++r) memset(nt + r * 64, d(A_NT_FILL + (unsigned)r), 64);
    cyc_mod_ciram_upload(0x000, nt, sizeof nt);                      /* NT $2000: the sky */
    cyc_mod_ciram_upload(0x400, mm2(0x03, 0xAC00), 0x400);           /* NT $2800: bank $03 $AC00 */
    return 1;
}

static void flush_sounds(void)
{
    if (R(0xDC) != 0xFF) return;                                     /* MM6's own request goes first */
    for (int i = 0; i < S.nsnd; ++i) mm6_music_mm2(S.snd[i]);
    S.nsnd = 0;
}

static void end_scene(void)
{
    for (unsigned i = 0; i < NSAVED; ++i) W(k_saved[i], S.saved[i]);
    for (int i = 0; i < 256; ++i) W(0x0200 + i, 0xF8);
    W(M_FD, 0);
    W(0x48, 0x50);                                                   /* the NMI turns rendering off */
    if (getenv("MM6_SCENE2_DEBUG")) fprintf(stderr, "[scene2] stage %02X done after %u frames\n", S.stage, S.frames);
    S.phase = P_EXIT;
}

/* 3B:BB4C (JSR CA89): start the scene instead of MM6's map */
static int on_map(uint16_t addr)
{
    (void)addr;
    if (mm6_scene3_on_map()) return 1;                               /* MM3's scenes (mm6_scene3.c) */
    if (mm6_scene4_on_map()) return 1;                               /* [C4] MM4's scenes (mm6_scene4.c) */
    if (mm6_scene5_on_map()) return 1;                               /* [C5] MM5's scenes (mm6_scene5.c) */
    if (mm6_scene1_on_map()) return 1;                               /* [C1] MM1's scenes (mm6_scene1.c) */
    if (mm6_ending2_on_map()) return 1;                              /* MM2's ending (mm6_ending2.c) */
    if (cyc_mod_isolated() || !mm6_crossover_has_mm2()) return 0;
    int st = pending();
    if (st < 8 || st > 13) return 0;
    memset(&S, 0, sizeof S);
    S.stage = (uint8_t)st;
    for (unsigned i = 0; i < NSAVED; ++i) S.saved[i] = R(k_saved[i]);
    if (!build_screen()) { memset(&S, 0, sizeof S); return 0; }
    W(0xDC, 0x1A);                                                   /* MM6: its silent track */
    scene_init();
    if (getenv("MM6_SCENE2_DEBUG")) fprintf(stderr, "[scene2] stage %02X starts\n", S.stage);
    CycModRegs r;
    cyc_mod_regs(&r);
    uint8_t s = (uint8_t)(r.s - 2);                                  /* push $BB4E: "return" to BB4F */
    W(0x0100 + (uint8_t)(s + 1), 0x4E);
    W(0x0100 + (uint8_t)(s + 2), 0xBB);
    r.s = s;
    cyc_mod_set_regs(&r);
    return 1;
}

/* 3E:C5F6 (wait A frames), called from BB51 while the scene runs */
static int on_wait(uint16_t addr)
{
    (void)addr;
    if (mm6_scene3_on_wait()) return 0;
    if (mm6_scene4_on_wait()) return 0;                              /* [C4] */
    if (mm6_scene5_on_wait()) return 0;                              /* [C5] */
    if (mm6_scene1_on_wait()) return 0;                              /* [C1] */
    if (mm6_ending2_on_wait()) return 0;
    if (S.phase == P_OFF || cyc_mod_isolated()) return 0;
    CycModRegs r;
    cyc_mod_regs(&r);
    uint16_t lo = (uint16_t)(0x0100 + (uint8_t)(r.s + 1)), hi = (uint16_t)(0x0100 + (uint8_t)(r.s + 2));
    if ((R(lo) | R(hi) << 8) != 0xBB53) return 0;
    flush_sounds();
    if (S.phase == P_END) end_scene();                               /* after the last frame was shown */
    else step();
    flush_sounds();
    if (S.phase == P_EXIT) {
        W(lo, 0x9D); W(hi, 0xBB);                         /* after the wait: BB9E RTS */
        S.phase = P_OFF;
    } else {
        W(lo, 0x4E); W(hi, 0xBB);                         /* after the wait: BB4F again */
        if (S.rendering) cyc_mod_io_write(0x2001, 0x1E);            /* MM2 shows the left 8 pixels */
    }
    r.a = 1;
    cyc_mod_set_regs(&r);
    return 0;
}

int mm6_scene2_active(void) { return S.phase != P_OFF || mm6_ending2_active() || mm6_scene3_active() || mm6_scene4_active() || mm6_scene1_active() || mm6_scene5_active(); }   /* [C5] */

/* ---- savestate ---------------------------------------------------------------------- */
static int ss_get(uint8_t *out, int cap)
{
    if (cap < (int)sizeof S) return -1;
    memcpy(out, &S, sizeof S);
    return (int)sizeof S;
}
static int ss_valid(const uint8_t *in, int len)
{
    if (!len) return 1;
    return in && len == (int)sizeof S && in[0] <= P_EXIT && in[1] <= 13;
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (len) memcpy(&S, in, sizeof S); else memset(&S, 0, sizeof S);
    return 1;
}

void mm6_scene2_enable(int on)
{
    s_on = on != 0;
    if (!s_on) memset(&S, 0, sizeof S);
    int any = s_on || mm6_scene3_wanted() || mm6_scene4_wanted() || mm6_scene1_wanted() || mm6_scene5_wanted();   /* [C5] */   /* MM3's / [C4] MM4's scenes share these hooks */
    nes_mod_set_function_hook_enabled("mm6.scene2.map", any);
    nes_mod_set_function_hook_enabled("mm6.scene2.wait", any);
    mm6_ending2_enable(s_on);
    if (any) nes_mod_set_function_hook_enabled("mm6.ending2.select", 1);
}
NES_MOD_CONSTRUCTOR(register_mm6_scene2)
{
    nes_mod_register_function_entry_plugin("mm6.scene2.map", 0xBB4C, on_map);
    nes_mod_register_function_entry_plugin("mm6.scene2.wait", 0xC5F6, on_wait);
    nes_mod_register_savestate_hook("mm6.scene2", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.scene2", ss_valid);
    nes_mod_set_function_hook_enabled("mm6.scene2.map", 0);
    nes_mod_set_function_hook_enabled("mm6.scene2.wait", 0);
}
