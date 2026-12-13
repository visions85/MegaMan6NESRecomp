/* Internal to mm6_scene3.c / mm6_ending3.c: a small model of MM3's machine for its cutscene code.
 *
 * MM3's cutscene code is transcribed into C against a 2 KB copy of MM3's RAM (M.ram, MM3's own
 * addresses: ent_x_px = $0360 + slot, palette $0600 / target $0620, OAM $0200, PPU queue $0780 ...),
 * with MM3's routines (sprite renderer, fades, metatile fill, text streamer, sound queue) as C
 * functions and its frame yields (task_yield) as returns from a resumable script (the YIELD macro,
 * a protothread: M.pc is where the script resumes). At each yield m3_nmi() does what MM3's NMI
 * would (OAM / palette / PPU queue / scroll / CHR banks / IRQ mode / sound) into a model of MM3's
 * PPU; m3_present() hands it to MM6 (OAM $0200, palette $0360, scroll, PPUCTRL / PPUMASK) and
 * m3_frame_end() uploads nametables and CHR RAM before MM6's NMI.
 * Everything that changes is in M, the savestate record "mm6.scene3". */
#ifndef MM6_SCENE3_INT_H
#define MM6_SCENE3_INT_H
#include <stdint.h>

enum { M3_OFF, M3_PENDING, M3_RUN, M3_END, M3_EXIT, M3_SELECT };

typedef struct {
    uint8_t ram[0x800];         /* MM3 RAM */
    uint8_t ciram[0x800];       /* MM3's nametables (CIRAM, MM3's mirroring) */
    uint8_t mir;                /* MM3 mirroring: 0 vertical, 1 horizontal ($A000) */
    /* the picture MM3's last NMI set up */
    uint8_t oam[256], pal[32], chr[6];
    uint8_t sx, sy, ctrl, mask, mode, line, irq_on;
    uint8_t dirty_nt, dirty_chr;
    /* script */
    uint8_t phase, scene, arg, fin;
    uint16_t pc;
    uint8_t l[16];              /* script locals kept across yields */
    uint32_t frames;
    uint8_t saved[9];           /* MM6 bytes restored at the end */
    uint8_t nsnd, snd[8];       /* MM3 sound ids for the mod's MM3 driver */
    uint16_t pc2;               /* ending: a sub-script's resume point */
    uint8_t l2[16];
    uint8_t sx1, sx2, snt2;     /* MM3's IRQ handlers' x ($69, $6A) and nametable ($6B) at the last NMI */
    uint8_t narm, arm[2][4];    /* the splits armed at the last frame_end (line, nt, y, x): the IRQs of the frame MM6 now shows */
} M3;
extern M3 M;

#define R3(a) (M.ram[(a) & 0x7FF])
#define W3(a, v) (M.ram[(a) & 0x7FF] = (uint8_t)(v))

/* protothread yields: a frame of MM3 (task_yield). Use only directly in a script function body. */
#define M3_YIELD_(n) do { M.pc = (n); return; case (n):; } while (0)
#define M3_YIELD() M3_YIELD_(__COUNTER__ + 1)

const uint8_t *m3_prg(unsigned bank8, unsigned addr);    /* MM3 PRG byte pointer */
uint8_t m3_b(unsigned bank8, unsigned addr);
void m3_snd(uint8_t id);                                  /* submit_sound_ID */
void m3_snd_d9(uint8_t id);                               /* submit_sound_ID_D9 */
void m3_prepare_oam(void);                                /* prepare_oam_buffer */
void m3_clear_entities(void);                             /* clear_entity_table */
void m3_update_sprites(void);                             /* update_entity_sprites */
void m3_reset_anim(int x, uint8_t a);                     /* reset_sprite_anim */
void m3_apply_y_speed(int x);                             /* apply_y_speed */
void m3_metatile_ptr(uint8_t id);                         /* metatile_screen_ptr_by_id */
void m3_metatile_to_chr(void);                          /* metatile_to_chr_tiles ($06C0, $10 attr) */
void m3_fill_nt(void);                                    /* fill_nametable_progressive */
void m3_text_start(uint8_t x);                            /* bank $0E text_stream_start */
void m3_text_tick(void);                                  /* bank $0E text_stream_tick */
void m3_text_clear_pair(int x);                           /* text_clear_rows, one pair of rows */
void m3_fade_step(void);                                  /* fade_start's copy + subtract (amount $0F) */
void m3_fill_nametable(uint8_t hi, uint8_t tile, uint8_t attr);   /* fill_nametable (rendering off) */
void m3_load_ppu_buffer(uint8_t x);                       /* bank $0C load_ppu_write_buffer (bank $0D data) */

/* fade_palette_out / fade_palette_in, 16 frames: locals l[13..15] */
#define M3_FADE(start, step) do {                                                    \
        M.l[15] = (start); M.l[14] = (step);                                        \
        do {                                                                         \
            W3(0x0F, M.l[15]); m3_fade_step();                                       \
            for (M.l[13] = 4; M.l[13]; --M.l[13]) M3_YIELD();                        \
            M.l[15] = (uint8_t)(M.l[15] + M.l[14]);                                  \
        } while (M.l[15] != 0x50 && !(M.l[15] & 0x80));                              \
    } while (0)
#define M3_FADE_OUT() M3_FADE(0x10, 0x10)
#define M3_FADE_IN() M3_FADE(0x30, 0xF0)
/* process_frame_and_yield (oam_ptr as set) */
#define M3_FRAME() do { m3_prepare_oam(); m3_update_sprites(); W3(0xEE, 0); M3_YIELD(); W3(0xEE, R3(0xEE) + 1); } while (0)
/* text_clear_rows: two pairs of rows, a yield after each */
#define M3_TEXT_CLEAR() do { m3_text_clear_pair(0); M3_YIELD(); m3_text_clear_pair(2); M3_YIELD(); } while (0)

/* mm6_ending3.c */
void m3_ending_start(void);
unsigned m3_ending_yields(void);
void m3_ending_step(void);
#endif
