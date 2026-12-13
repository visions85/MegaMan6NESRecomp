/* Internal to mm6_scene1.c / mm6_ending1.c: a small model of MM1's machine for its cutscene code.
 *
 * MM1's bank 6 cutscene code (the Dr. Wily intro and saucer at the stage select, the ending) and the
 * fixed-bank / bank 5 routines it calls are transcribed into C against a 2 KB copy of MM1's RAM
 * (Q1.ram, MM1's own addresses: OAM $0200, nametable buffer $0300, VRAM buffer $0380, entities
 * $0400-$06FF, palette shadow $03D0, sound queue $0580), with next_frame_input as a return from a
 * resumable script (a protothread: Q1.pc is where it resumes). At each frame m1_nmi() does what MM1's
 * NMI does (OAM DMA, nametable buffer, palette tick, VRAM buffer, scroll, PPUCTRL / PPUMASK, sound
 * queue) into a model of MM1's PPU (nametables Q1.ciram with MM1's vertical mirroring, CHR RAM Q1.chr:
 * MM1 is UNROM with CHR RAM); the host hands the picture to MM6. Everything that changes is in Q1, the
 * savestate record "mm6.scene1". MM1 labels and addresses are mm1-plasticsmoke's. */
#ifndef MM6_SCENE1_INT_H
#define MM6_SCENE1_INT_H
#include <stdint.h>

enum { M1_OFF, M1_PENDING, M1_RUN, M1_SELECT };

typedef struct {
    uint8_t ram[0x800];         /* MM1 RAM */
    uint8_t ciram[0x800];       /* MM1's nametables ($2000 page 0, $2400 page 1: vertical mirroring) */
    uint8_t chr[0x2000];        /* MM1's CHR RAM */
    uint8_t oam[256], pal[32];  /* the picture MM1's last NMI set up */
    uint8_t sx, sy, ctrl, mask;
    uint8_t dirty_nt, dirty_chr;
    uint8_t phase, scene, arg, fin;
    uint16_t pc;
    uint8_t l[16];              /* script locals kept across yields */
    uint8_t c;                  /* the 6502 carry where MM1's code reads one it did not set (ending) */
    uint32_t frames;
    uint8_t saved[9];           /* MM6 bytes restored at the end */
    uint8_t nsnd, snd[24];      /* MM1 sound ids for the mod's MM1 driver */
    uint8_t pad;                /* MM6 new presses this frame (ending: START returns) */
    uint8_t dark;               /* MM1 turns the screen off before the next picture (the NMI mask hook) */
} M1;
extern M1 Q1;

#define R1(a) (Q1.ram[(a) & 0x7FF])
#define W1(a, v) (Q1.ram[(a) & 0x7FF] = (uint8_t)(v))

/* MM1 RAM (include/zeropage.inc, ram.inc) */
enum {
    Z_GEN = 0x00, Z_GEN_HI = 0x01, Z_T02 = 0x02, Z_T03 = 0x03, Z_JP = 0x04, Z_JP_HI = 0x05, Z_T06 = 0x06, Z_T07 = 0x07,
    Z_T0C = 0x0C, Z_T0D = 0x0D, Z_T0E = 0x0E, Z_T0F = 0x0F,
    Z_PAD = 0x14, Z_PAD_PREV = 0x16, Z_PRESS = 0x18,
    Z_CAMX = 0x1A, Z_CAMS = 0x1B, Z_NTBUF = 0x1C, Z_CAMY = 0x1E, Z_VBL = 0x1F, Z_FRAME = 0x23,
    Z_STAGE = 0x31, Z_PDEST = 0x34, Z_PSRC = 0x35, Z_PTIMER = 0x37, Z_PQ1 = 0x38, Z_PQ2 = 0x3A,
    Z_SEQF = 0x3C, Z_CLEARPTS = 0x3D, Z_SEQSTEP = 0x3E, Z_BANK = 0x42, Z_SNDN = 0x45, Z_RNG = 0x46, Z_SHAKE = 0x47,
    Z_BIFR = 0x56, Z_VRAMN = 0x5E, Z_DEMO = 0x68, Z_INDIS = 0x95,
    Z_SOVR_X = 0xB2, Z_SOVR_P = 0xB3, Z_SOVR_ON = 0xB4, Z_MASK = 0xFE, Z_CTRL = 0xFF,
    OAM = 0x200, NTBUF = 0x300, VRAMBUF = 0x380, PALSH = 0x3D0, SNDQ = 0x580,
    E_ANIM = 0x400, E_FLAGS = 0x420, E_FRAME = 0x440, E_XS = 0x460, E_X = 0x480, E_XSUB = 0x4A0,
    E_XV = 0x4C0, E_XVSUB = 0x4E0, E_Y = 0x600, E_YSUB = 0x620, E_CTRL = 0x640, E_YVSUB = 0x660, E_YV = 0x680,
    E_TIMER = 0x6A0, E_HP = 0x6C0, E_AI = 0x6E0,
};

/* protothread yield: one MM1 frame (next_frame_input). Use only directly in a script function body. */
#define M1_YIELD_(n) do { Q1.pc = (n); return; case (n):; } while (0)
#define M1_YIELD() M1_YIELD_(__COUNTER__ + 1)

/* MM1 PRG (16 KB bank b at $8000, fixed bank 7 at $C000) */
uint8_t m1_b(unsigned bank, unsigned addr);
void m1_snd(uint8_t id);                                  /* queue_sound C477 */
void m1_hide_sprites(unsigned y, unsigned n);             /* hide_sprites D478 */
void m1_ppu_write(unsigned a, uint8_t v);                 /* a PPU data write with rendering off */
uint8_t m1_ppu_read(unsigned a);
int m1_draw_entity(int slot);                             /* draw_entity D16E (bank 6 data); OAM cursor $0D; 0 = OAM full */
void m1_flush_nt(void);                                   /* process_nt_buffer D673 (by hand, rendering off) */
void m1_nmi(void);                                        /* the full NMI D4A8 */

/* mm6_ending1.c */
void m1_ending_start(void);                               /* the stage $0B load (rendering off) */
void m1_ending_step(void);                                /* one frame of the ending script */
#endif
