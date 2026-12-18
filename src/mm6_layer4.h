/* mm6_layer4.h - a second BG layer under its own scroll for MM4's IRQ-split set
 * pieces (Dive's water, Dust's press, Ring's pillar, Dive's whale), drawn by
 * MM6's own NMI / IRQ split machinery. Notes, handler table and an example:
 * tools/crossover/enemies/MM6_OBJECT_NOTES.md section 10.
 *
 * Picture. MM6 runs with horizontal mirroring: the stage of a horizontal room
 * is in CIRAM $000 (nametable $2000, MM6 $FA bit 0 = 0) and $400 ($2800) is
 * free; the layer lives there. MM6's NMI scrolls the top of the screen by
 * y = $F9 + $069C with nametable bits ($FA & 1) << 1 | $F8, and arms the MMC3
 * IRQ when $F4 != 0 at line $0672 with handler $0677 (3E:C104 table; each IRQ
 * runs the next handler). A request sets those for the next NMI: `top` puts
 * the layer nametable above the first IRQ (y < 240 wraps into the stage's
 * nametable at its row 0, as MM4's game modes 4 / 5 do), and the handler
 * chain switches back to the stage's rows (or into the layer) below.
 *
 * Time. An owner asks once per frame from its object AI (game time); the
 * request is applied at frame_end, right before the NMI, and dropped (MM6's
 * values restored to "no split") the second frame in a row nobody asks (one
 * miss is a lag frame: frame_end runs every video frame) or at once when paused:
 * a room change, the owner gone. State is RAM + the savestate records
 * "mm6.layer4" / "mm6.layer4r"; the layer nametable is CIRAM (machine state).
 *
 * Collision. MM6's terrain probe (3E:D9CD) is hooked where it would apply
 * stage 0's (Blizzard Man's) split offset (3E:DA11, mm6.x4.layer-probe): while
 * a layer is shown that offset is skipped, and the owner's probe rule (if
 * any) sees every probe: player, shots and MM6 objects alike.
 * The second hook (3E:C0A9, mm6.x4.layer-sound) keeps the NMI from running the
 * sound driver when the chain's handler runs it (MM6 does that itself only
 * for a first IRQ above line $70), and makes it run it when no handler does
 * (snd = 0 with a first line above $70). [R] The third (3E:C104,
 * mm6.x4.layer-irq, the IRQ's handler dispatch) lets the second IRQ of a chain
 * run `irq2` instead of the next handler, so a moving first split (handler $01,
 * latch `next`) can be followed by a fixed second one (e.g. $03 at line 190).
 * [S] Mod-written splits (`nsplit` / `split`): every IRQ of the chain runs
 * handler $03; the dispatch hook writes the next split's latch ($C000) and the
 * fourth hook (3E:C1EF, mm6.x4.layer-v, right after $03's $2006 writes) writes
 * $2006 / $2005 / $2005 / $2006 with cyc_mod_io_write (a CPU store's own bus
 * cycle) in the hblank: any nametable, pixel row and x from the split's line on.
 * [S] The NMI runs the sound driver for such a chain with IRQs let in (the sound hook clears the
 * I flag): before that, a long NMI tail held the first IRQ past its line and the frame lost the
 * whole chain (column uploads, sound effects, a player hit).
 * [T] `topx` / `top_x`: the top part's x set by the NMI ($069D), no split needed for it.
 * Debug: MM6_LAYER_TRACE=1 (per-line v around the splits, "MISS" for a frame drawn without the
 * applied splits; =2 dumps that frame's lines), MM6_LAYER_OFF=1. */
#ifndef MM6_LAYER4_H
#define MM6_LAYER4_H
#include <stdint.h>

/* MM6 IRQ handlers (index for $0677). v = the PPU address the handler loads:
 * $2xxx with bit 13 set, so the line after it shows that row + 2 px; "+x" =
 * the camera x ($F7) restored for the rest of the frame; "end" = the last IRQ;
 * "snd" = it runs the sound driver. */
enum {
    MM6_IRQ_B_ROW7   = 0x01,  /* v $28E0: layer row 7 (+2), x coarse 0; latch $0673; $0674 = $8D - $0673; next 0x02 */
    MM6_IRQ_A_ROW7   = 0x02,  /* v $20E0: stage row 7 (+2) +x; latch $0674; snd; next 0x03 */
    MM6_IRQ_A_ROW24  = 0x03,  /* v $2300: stage row 24 (+2) +x; end */
    MM6_IRQ_A_ROW23  = 0x12,  /* v $22E0: stage row 23 (+2) +x; end */
    MM6_IRQ_A_ROW15  = 0x15,  /* v $21E0: stage row 15 (+2) +x; end; snd */
};

/* [S] one split: from screen line `line` on, the picture shows nametable `layer` (1: the layer's,
 * 0: the stage's) from pixel row y (y on `line`, y + 1 on the next ...), scrolled to x. Lines: 3..238,
 * each split at least 2 lines below the previous one. */
#define MM6X4_SPLITS 3
typedef struct {
    uint8_t line;     /* first screen line of the split */
    uint8_t layer;    /* 1: the layer nametable ($2800), 0: the stage's ($2000) */
    uint8_t y;        /* nametable pixel row shown on `line` (0-239) */
    uint8_t cam;      /* 1: x = the camera's ($F7 at the split), 0: x below */
    uint8_t x;
} Mm6x4Split;

typedef struct {
    uint8_t top;      /* 1: the layer nametable above the first IRQ, 0: the stage's */
    uint8_t y;        /* top part's y scroll ($069C); with top, 240 - y lines of the layer's rows y.. then the stage's rows 0.. */
    uint8_t irq;      /* first handler (MM6_IRQ_*) */
    uint8_t line;     /* first IRQ line ($0672) */
    uint8_t snd;      /* 1: a handler in the chain runs the sound driver */
    int16_t screen;   /* MM4 (MM5) screen of this stage drawn into the layer nametable, -1 = leave it */
    /* [R] optional (0 = unused): */
    int8_t row;       /* screen row r drawn at layer row r + row (rows moved out are dropped, rows
                         uncovered get metatile 0); odd values shift attribute quadrants by half */
    uint8_t irq2;     /* the handler run by the SECOND IRQ instead of irq + 1 (hook mm6.x4.layer-irq) */
    uint8_t next;     /* first handler's latch to its next IRQ: $0673 for MM6_IRQ_B_ROW7, $0674 for
                         MM6_IRQ_A_ROW7 (the next IRQ comes next + 1 lines after the first) */
    uint8_t head_rows;   /* the screen's tile rows 0..head_rows-1 come from MM4 screen head instead */
    uint8_t head;
    /* [S] mod-written splits (hook mm6.x4.layer-v): when nsplit > 0 they replace irq / line / irq2 /
     * next / snd. Each IRQ runs MM6's handler $03 for its hblank timing, and the hook writes
     * $2006 / $2005 / $2005 / $2006 there (cyc_mod_io_write): any nametable, any pixel row, any x,
     * from the split's first line on (no "+2 px", no coarse-x-0 line). The NMI runs the sound driver. */
    uint8_t nsplit;      /* 0..MM6X4_SPLITS */
    Mm6x4Split split[MM6X4_SPLITS];
    /* [T] the top part's x: with topx = 1 the lines above the first IRQ scroll to x = top_x instead
     * of the camera's. MM6's NMI applies it ($069D = top_x - $F7: no IRQ needed, as MM5's NMI sets
     * its top band's x); splits with cam = 1 still get the camera's x. */
    uint8_t topx, top_x;
} Mm6x4Layer;

/* Ask for the layer this frame (crossover stage k = 16-23, [F5] or 24-31 for MM5: `screen` is then an
 * MM5 screen 0-95; from the owner's AI). */
void mm6x4_layer(int k, const Mm6x4Layer *l);
/* Collision rule while the layer is shown: called with every MM6 terrain probe
 * (x = absolute room x, y = 0-239 screen y); returns -1 for "air" (the probe
 * reports nothing), else the y to look up (y itself = unchanged). One per
 * stage, registered once (not state: it must read its own state from RAM /
 * en_stage_ram). NULL = no rule. */
typedef int (*Mm6x4LayerProbe)(int x, int y);
void mm6x4_layer_probe(int k, Mm6x4LayerProbe fn);
/* [D5b] A rule may also return r >= 256: look up y = r & 255 on the page (r >> 8) pages right of the probe's
 * (MM6's $4F += r >> 8; MM5 Dark Man 4's crusher shows screens 1-2 of the stage over page 0).
 * [D5b] Cell overrides of an MM5 layer screen: cell(screen, x16, y16, mt) returns the metatile to draw (mt =
 * unchanged); ver() a number that changes whenever an override changes (the drawn picture is cached). Both
 * read their state from RAM. NULL = none. */
typedef int (*Mm6x4LayerCell)(int screen, int x16, int y16, int mt);
typedef int (*Mm6x4LayerVer)(void);
void mm6x4_layer_cells(int k, Mm6x4LayerCell cell, Mm6x4LayerVer ver);
/* 1 while a layer is shown (applied at the last NMI) */
int mm6x4_layer_shown(void);
/* [D] The probe rule applied to a point outside MM6's probe (e.g. a shot
 * breaking a cell): -1 = air, else the y to look up; y itself while no layer
 * of stage k is shown or it has no rule. */
int mm6x4_layer_y(int k, int x, int y);

/* [C3] splits for an outside owner while no layer is shown (mm6_scene3.c: MM3's ending in MM6's
 * castle-map screen). The owner sets $F4 = 1, $0677 = MM6_IRQ_A_ROW24, $0672 = line of split 0 - 1 at
 * frame_end; each IRQ then runs as a mod-written split of the [S] chain: from screen line `line` on,
 * nametable nt (0-3), pixel row y, x. fn returns the splits in effect (n = 0: none), from state the
 * owner keeps (its savestate record). */
typedef struct { uint8_t line, nt, y, x; } Mm6x4ExtSplit;
typedef const Mm6x4ExtSplit *(*Mm6x4ExtSplits)(int *n);
void mm6x4_layer_ext(Mm6x4ExtSplits fn);
/* [H3] a second outside owner, asked when the first returns none (MM3 Wily 3's conveyor strips, Doc
 * Needle's Giant Met: mm6_set3.c); an outside chain may have up to MM6X4_EXT_SPLITS splits. While its
 * splits are in play ($F4 set by the owner) MM6's terrain probe skips Blizzard Man's split offset. */
#define MM6X4_EXT_SPLITS 8
void mm6x4_layer_ext2(Mm6x4ExtSplits fn);
/* [C4] a third outside owner, asked when the first two return none (mm6_scene4.c: MM4's ending) */
void mm6x4_layer_ext3(Mm6x4ExtSplits fn);
/* [C5] a fourth, asked when the first three return none (mm6_scene5.c: MM5's ending) */
void mm6x4_layer_ext4(Mm6x4ExtSplits fn);

/* mm6_crossover4.c */
void mm6x4_layer_frame(int k);   /* frame_end, crossover stage k chosen */
void mm6x4_layer_register(void);
#endif
