# MM6 stage select: internals for a paged (MM1..MM6) select

Sources: `mm6-rl/bank38_3F.asm` (full disassembly, addresses in its `; $BBAAAA` comments),
`mm6-lsmmega` (labels: `ram/ram.asm`, `home/nmi.asm`, `home/screen_tiles.asm`, `data/gfx.asm`),
the USA ROM, and headless runs of `build/MegaManNESRemix` (memory dumps at the select screen).
All addresses below are CPU addresses; `3F:F05E` = bank $3F (fixed, $E000-$FFFF). File offsets
include the 16-byte iNES header.

Boot route verified: `300 START / 305 / 600 START / 605 / 900 A / 905 / 1200 START / 1205`
(one per line) reaches the select with the screen fully faded in by frame ~1350. Then
`UP`, `LEFT`, ... work as button names (cursor starts on the CENTER cell).

## 1. How the screen is built (3F:F05E)

`F05E` is called from 3E:CD46 (main game loop; after it returns, CD49 starts the stage in `$51`).

| addr | what |
|---|---|
| F05E | `JSR CB28 .db $42` = far call bank $3A entry 2 (3A:8032): reset object tables |
| F062 | `JSR C9BF`: rendering off, clear $2000-$2BFF |
| F065 | `LDA #$25 / JSR C9EF`: load palette set $25 into the buffer $0360-$037F |
| F06A | `LDA #$12 / JSR CB28 .db $00` = 3C:8631 draw "nametable list" $12 (whole screen) |
| F070-F081 | `JSR CAA4` with gfxsets $8A, $1D, $79, $7A (CHR uploads, immediate because rendering is off) |
| F084 | `$DC=$0F` (music: stage select), scroll $F7/$F9/$FA = 0 |
| F090 | `LDY #1 / CB28 .db $41` + `LDY #$99 / JSR E522`: object slot 0 = cursor (anim $99) |
| F09B | `$0C/$0D=$F28E / JSR F258`: spawn the 9 portrait overlay objects (table below) |
| F0A6 | cursor `$04=$05=1` (centre), cursor obj X `$0486=$80`, Y `$04CB=$6F`, `$05C8=8` |
| F0BB-F0F0 | beaten loop, Y=7..0 (see section 3) |
| F0F2 | if `$05C8==0` (all 8 beaten) and `$51&8`: `JMP F193` (skip the select, go to fortress) |
| F100 | `JSR E1DD` (draw objects), `JSR CA89` (fade in) |
| F106-F121 | only if all 8 beaten: flash backdrop (`F6D9` x2), palette $E0, list $45, `$03AE=0` |
| F124 | cursor reposition from ($04,$05) |
| F134 | **main loop**: `JSR C62B` (wait 1 frame), `JSR E1DD` (objects -> OAM), `LDA $42` (F13A) ... |

Helpers: `3E:CB28` = far call: inline byte b; bits 7-6 pick bank pair {00:$3C/$3D, 40:$3A/$3B,
80:$38/$39, C0:$36/$37}; the bank's $8000 dispatches on b&$3F. `3E:C62B` = yield one frame
(thread scheduler). `3E:CA3D` fade out, `3E:CA89` fade in. `3F:E522` set object X's animation to Y.

### Nametable (list $12 at 3C:8DF8)
Format of 3C:8631 lists (pointer lo `3C:8787+n`, hi `3C:882F+n`): repeated
`H [B2 [lo]] data`, 0 = end. count = H&$3F. H&$40: continue at the running address (no address).
Else B2: if B2&$40 skip (B2&$3F) bytes from the running address, else PPU address
hi = (B2&$3F)|`$F1` (=$20), lo = next byte. Then H&$80: an incrementing run (one start byte);
else B2&$80: fill (one byte); else `count` literal bytes. Output goes to the VRAM buffer
(section 4). My decoder reproduces the dumped nametable byte-for-byte.

Layout (rows/cols in tiles, nametable $2000, BG pattern table $0000, `$FC=$88`, sprites at $1000, 8x8):

- Title "PRESS START": row 2, cols 11-21 (`$204B`, 11 tiles).
- 3x3 frames 6x6 tiles at rows 3-8 / 11-16 / 19-24, cols 3-8 / 13-18 / 23-28 (frame tiles $01-$1F, palette 0).
- **Portrait interiors: 4x4 tiles at rows 4/12/20, cols 4/14/24**, sequential tile ids:

| cell | boss (stage #) | NT top-left | tiles (4 rows, +$10 per row) | attr byte(s) | BG pal |
|---|---|---|---|---|---|
| 0 | Blizzard (0) | $2084 | $80-$83 | $23C9 (all) | 3 |
| 1 | Wind (1) | $208E | $84-$87 | $23CB right half + $23CC left half | 2 |
| 2 | Flame (3) | $2098 | $88-$8B | $23CE | 1 |
| 3 | Plant (2) | $2184 | $8C-$8F | $23D9 | 1 |
| 4 | Mega Man | $218E | $4C-$4F,$5C-$5F,$6C-$6F,$7C,00,00,$7F | $23DB/$23DC halves | 0 |
| 5 | Tomahawk (5) | $2198 | $C0-$C3 | $23DE | 3 |
| 6 | Yamato (4) | $2284 | $C4-$C7 | $23E9 | 3 |
| 7 | Knight (6) | $228E | $C8-$CB | $23EB/$23EC halves | 3 |
| 8 | Centaur (7) | $2298 | $CC-$CF | $23EE | 2 |

Cells are 16x16-aligned, so attributes can be set per 16x16 block; middle-column cells share
their attr bytes with frame tiles (those quadrants must stay palette 0).
- Names: two lines under each frame, rows 9-10 / 17-18 / 25-26 ("MAN" on the 2nd line, ending at
  cols 8 / 18 / 28; 1st line within cols 2-9 / 11-19 / 21-29; centre column row 17-18 empty).
- Font (BG tiles): '0'-'9' = $20-$29, '.' = $2A, 'A'-'Z' = $2B-$44, space/fill = $10, solid black = $00.

### CHR
gfxset table = bank $37 $8000 + 4*id: [count (0=256), PPU tile, src tile lo, b3]; b3 bit7 = PPU $1000,
bits 6-1 = 8 KB bank, bit0 = src $9000 half. On this screen:

| set | tiles | PPU | source (file offset) |
|---|---|---|---|
| $8A | 256 | $0000-$0FFF (whole BG table) | bank $11 $8000, **0x22010** |
| $1D | 64 | $1000-$13FF (sprite tiles $00-$3F) | bank $03 $8400, **0x6410** |
| $79 | 11 | $1630 | bank $03 $8A30, 0x6A40 |
| $7A | 2 | $1970 | bank $00 $8970, 0x980 |

So BG tile t = file 0x22010 + 16*t (verified against the dumped CHR-RAM for all 256 tiles).
**The 8 portraits use exactly BG tiles $80-$FF (8 x 16 = 128 tiles, CHR $0800-$0FFF).** There is no
other free BG space: $00-$47 font/frame, $48-$4B/$58-$5B/$68-$6B/$78-$7B the Mr. X icon (only used
when all 8 are beaten), $4C-$7F Mega Man. A page therefore needs <= 16 unique tiles per portrait
(MM1 pages leave 32 spare) — or reuse the 16 Mr. X tiles on pages where they are not shown.

### Palettes
Buffer `$0360-$037F` (32 bytes, uploaded by NMI when `$46` != 0, minus fade level `$48`).
Set loader `3E:C9EF` (A=id; table bank $37 `$9000+id` lo / `$9100+id` hi, `$06A0`!=0 uses bank $28):
first byte = start index, then values; bit6 = emit $0F first, bit7 = last.
Set $25 (file 0x6F327): BG `0F 20 21 11 | 0F 20 27 16 | 0F 20 26 1A | 0F 20 22 16`,
SPR `0F 0F 2C 1C | 0F 27 37 26 | 0F 0F 20 37 | (30 30 30 kept)`.
BG0 = frame + Mega Man (keep), **BG1-3 free per page** (MM6 shares colour 1 = $20 white in all).
Set $E0 (all-beaten) only writes index 7 = $15.

### Sprites
- Cursor: object slot 0 (`$0486`=X, `$04CB`=Y; X from `F21C` {30,80,D0}, Y from `F21F` {2F,6F,AF}),
  anim $99: 6 sprites around the frame, alternating every 10 frames between tile $3F (pal 0) and
  tiles $07/$08 (pal 2); the animation restarts on each move.
- Portrait overlays (8x8 sprites, palette 1 = skin `27 37 26`) are objects spawned by `F258` from
  `F28E` triples (x, y, anim) into slots $16..$0E: $43 Blizzard (slot $16), $44 Wind ($15), $46 Plant
  ($14), $45 Flame ($13), $48 Yamato ($12), $47 Tomahawk ($11), $49 Knight ($10), $4A Centaur ($0F),
  $4E Mega Man face (slot $0E, x=$80 y=$73). Slot for boss y = $16 - y. They are static (verified
  over 100 frames). 2-10 sprites per portrait; included in `mm6.json` under `sprites`.
- Mega Man does NOT look toward the cursor in MM6 (face sprites tiles $00-$06 never change).

## 2. Portrait data (`mm6.json`)
`tools/crossover/portraits/mm6.json`: per boss 16 tile offsets (0x22010+16*t), attr (all four blocks
the same palette), `palettes` = the 4 BG palettes (attr indexes them), plus optional `stage`
(MM6 boss number) and `sprites` [{x,y (px from the cell's top-left), tile (file offset), palette,
hflip, vflip, behind}], `center` (Mega Man) and `frame_palette`.
`render_portraits.py json rom out.png [scale]` renders a 3x3 sheet (stdlib only, sprites drawn).
The render matches the real select screenshot.

## 3. Cursor / selection logic
- RAM: `$04` cursor column 0-2, `$05` row 0-2; `$42` new presses (bit0 Right, 1 Left, 2 Down,
  3 Up, 4 Start, 5 Select, 6 B, 7 A); `$40` held; `$51` chosen stage; `$05C8` bosses remaining
  (8 - beaten); `$06A9` loop counter; `$DC` sound/music request.
- Input (F13A): if `$42&$0F`: col += `F22A[$42&3]` (0,+1,-1,0), row += `F22A[($42>>2)&3]`, each
  through `F222` = {0,1,2,0,0,0,0,2} i.e. **wraps** (Right on col 2 -> col 0, Left on col 0 -> col 2);
  sound $32; `JMP F124` (re-place cursor). Diagonals move both.
- Select (F16D): if `$42&$90` (A or Start): sound $38, Y = row*4+col, A = `F22E[Y]`:
  `00 01 03 FF / 02 FF 05 FF / 04 06 07` (FF = centre). Centre is refused unless `$05C8==0`, then
  A=8. `STA $51` (F18A), sound $33, fade out (CA3D), F193: if `$51&8` -> fortress
  (`$51&4` ? `CB28 $48` : `CB28 $49`), else clear screen, `CB28 .db $03` (3C:80C5 boss intro), RTS.
  Select is ignored natively.
- Beaten bosses: boss y beaten if `$0692[F6AF[y]] & F6B7[y]` (F6AF = 0,1,3,2,1,0,3,2;
  F6B7 = 1 x4, 2 x4). For each beaten: `$05C8--`; if a second flag `& F6BF[y]` (1 x4, 4 x4 — for
  bosses 4-7 most likely the Beat letter) is clear the overlay slot is freed, else its anim becomes
  `F056[y]` (84,84,84,84,81,80,82,83 — letter objects for 4-7); and list `F6C7[y]` ($30-$37) fills the
  4x4 cell with tile $00 (black). Beaten cells stay selectable (re-fight).
- All 8 beaten: backdrop flashes white ($0370=$30/$0F, 4x, sound $61, routine F6D9 run twice),
  list $45 puts the Mr. X icon in the centre (+attr $23DB/$23DC -> palette 1), face overlay removed.

## 4. Hooking plan
### How `[[mod_function_hook]]` works (cycle backend)
- game.toml: `id`, `addr`, `length` (=8) + `crc32` of the 8 ROM bytes at addr (zlib CRC32, same as
  `nes_crc32`). Codegen turns the address into an instruction boundary on every path (compiled
  banks, RAM views, interpreter) — adding a site needs a reconfigure. The bytes key means a site in a
  swappable bank fires only while those bytes are mapped.
- C: `nes_mod_register_function_entry_plugin(id, addr, cb)` at startup (see `src/mm6_host.c:288`,
  `src/mm6_view.c:266`); hooks start disabled: `nes_mod_set_function_hook_enabled(id,1)`.
  A plugin for an id not declared in game.toml refuses to start.
- `int cb(uint16_t addr)` runs BEFORE the instruction at addr with the live machine. It may
  `cyc_mod_peek/poke` RAM, `cyc_mod_regs/cyc_mod_set_regs` (A,X,Y,S,P; PC read-only),
  `cyc_mod_chr_poke` (CHR-RAM), `cyc_mod_ciram_upload` (nametable/attr; offset into CIRAM, $2000 = 0),
  and run game routines in isolation (`cyc_mod_isolate_begin/call/end`, as `src/mm6_menu.c`).
  Return 0 = continue at addr; nonzero = return from the current subroutine as its RTS would
  (pulls the return address — at F13A that would leave the select entirely, so don't).
- Per-frame: `CycHostExtras.frame_end` -> `end()` in mm6_host.c -> `mm6_crossover_frame()`.
  Savestate: `nes_mod_register_savestate_hook` for the current page (netplay/rewind).
- Data patches: `cyc_mod_apply_cart_data_payload` refuses any changed opcode/operand used by
  generated code — table data (e.g. F22E, F28E, lists) may change, code may not; appended banks
  (64+) via `cyc_mod_set_prg_alias` hold new data.

### Recommended sites (all in fixed bank $3F; crc32 over 8 bytes, verified convention)

| id (suggested) | addr | crc32 | use |
|---|---|---|---|
| mm6.select.ready | 0xF100 | 0xC8E65A98 | screen built, overlays spawned, still black: apply the remembered page (if not MM6) |
| mm6.select.input | 0xF13A | 0x9D549CBB | once per frame before input: page flip, filter A/Start on empty cells |
| mm6.select.choose | 0xF18A | 0xB031D64A | `STA $51`: A = MM6 stage; remap with `cyc_mod_set_regs` + record (game,boss) |
| (entry) | 0xF05E | 0xE2184EC2 | select entered (reset per-visit state) |
| (exit) | 0xF193 | 0x3850F3C6 | after fade-out, before boss intro / fortress dispatch |

(b) Page flip at F13A: read `$42`, `$04`. If (Right && $04==2) or (Left && $04==0) or Select:
change page and redraw, and leave `$42` as is — the native wrap already moves the cursor to the
opposite column of the same row, plays the move sound and restarts the cursor (F124). For Select,
just flip (native ignores bit5). For A/Start on an empty cell (MM1 page, cleared cells if you want)
or the centre on non-MM6 pages, poke `$42 &= ~$90`.

(a) Redraw a page = 128 tiles CHR ($0800-$0FFF) + 8 cells' nametable (16 bytes each: the sequential
ids, or $00 for a cleared portrait) + attr quadrants + BG palettes 1-3 (`$0361-$037F` + `INC $46`,
or the palette RAM) + names (rows 9,10,17,18,25,26) + title (row 2). Overlay sprites: on non-MM6
pages set `$03A0+slot` = 0 for slots $0F-$16 (save the values; restore them when returning to page
MM6 — objects are static), or reuse those slots with your own anims.

### VRAM budget
- Native paths: VRAM buffer `$0780`, end index `$47`, entries `[len|$80 vertical][hi][lo][len bytes]`,
  flushed by NMI (`_screen_tiles`) — only ~$30 bytes per frame (list writer waits while `$47>=$31`);
  CHR streaming via the gfxset queue `$07F0-$07F7` (write idx `$07F9`, read `$07F8`), 1-4 tiles per
  NMI. A full page natively would take ~32+ frames of CHR alone.
- Recommended: write directly from C (no vblank cost in the recomp): in the F13A callback or in
  `frame_end`, `cyc_mod_chr_poke` 2048 bytes, `cyc_mod_ciram_upload` the cell/attr/name bytes,
  palette via `$0360` + `$46`. Doing it at frame_end avoids a torn frame. These are machine state
  (saved), so drive them only from deterministic game state (page in a mod savestate).

## Risks
- Only 3 free BG palettes per page and colour 0 = $0F, colour 1 = whatever; other games' portraits
  (MM3-5 use several palettes per face) must be reduced to BG1-3 per page, plus optional sprite
  overlays (sprite palette 1 = skin `27 37 26`; mind 8 sprites/scanline with the cursor's 3).
- 16 unique tiles per portrait maximum unless the Mr. X tiles ($48-$7B group) are borrowed.
- Beaten state for non-MM6 bosses must be the mod's own; native beaten handling only runs at F0BB
  for MM6 flags, and its black-cell patches must be undone when showing another page (rewrite all
  8 cells' nametable each redraw).
- `$51` feeds the boss intro (3C:80C5, MM6 names/sprites) and the stage loader; a non-MM6 choice needs
  its own intro/stage mapping (the crossover's stage-slot mechanism).
- F0F2 shortcut (all 8 beaten and `$51&8`) skips the select entirely; F106-F121 runs only on the
  all-beaten visit — keep the centre cell MM6-only.
- `$05B1`/`$05C8` are object-array slot 0 entries reused as scalars here; don't clear object slot 0 arrays.
