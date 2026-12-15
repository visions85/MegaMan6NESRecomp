# MM6 boss intro ("boss show"): internals for an MM2 boss in stage slot 0

Sources: `mm6-rl/bank38_3F.asm` (routine at `$3C80C5`), `mm6-lsmmega` (`data/boss_show/*`,
`sprites/*`, `constants/charmap/common.asm`, `constants/oam.asm`), the USA ROM, and headless runs of
`build/MegaManNESRemix` with the Blizzard route from `MM6_SELECT_NOTES.md` (screenshots every 4
frames, memory dump at frame 1900). Addresses are CPU addresses `BB:AAAA`.
**PRG offset** = bank*$2000 + (addr & $1FFF) (no iNES header; this is what
`cyc_mod_set_prg_read_override` and `s_slot_off` in `src/mm6_crossover.c` use); file offset = PRG + $10.

During the intro the far call `CB28 .db $03` maps bank $3C at $8000 and $3D at $A000.

## 1. Flow and timeline

Entry: select `F193` (after its fade-out) -> `F1A8 JSR C9BF` (render off, clear NT) ->
`JSR CB28 .db $03` = **3C:80C5** -> ... -> `3C:8275 RTS` -> back in `F1AF RTS` -> returns to
the caller of `F05E` (3E:CD46), and 3E:CD49 starts stage `$51`.

| addr | what |
|---|---|
| 80C5 | `CAA4` gfxset $01 (32 tiles -> sprite tiles $80-$9F, the "stars"); palette $39; `CB28 $42` reset objects; `E1DD` |
| 80D6 | **`LDY $51 / LDA F20C,y / JSR CAA4`**: boss sprite CHR (rendering is off, `$FD`=0, so the upload is immediate) |
| 80DE | wait 16 frames (`C5F6` A=frames); `$DC=$10` = boss-show music; palette $01 (full 32); `CA89` fade in (sets `$FD`=$1E) |
| 80EF-811B | spawn 16 objects (slots $0F..0, `CB28 $41` Y=anim $4C) with Y/X/... from tables 3C:82DE/82FE/831E/830E/82EE (common, not per boss) |
| 811D | 30 frames: `C62B`, `E41C` (move), `E1DD` (draw): ring of stars converges |
| 812E | free slots 1-15; **`$0458`(slot 0) = $24** (sprite data bank, immediate in code); slot 0 X `$0486`=$80, Y `$04CB`=$78 |
| 8147 | **`LDY $51 / LDA F1FC,y / TAY / JSR E522`**: slot 0 anim = silhouette frameset; `E1DD` |
| 8153 | palette $8A (sprite indices 17-31 all $0F -> black silhouette); wait 1; sound $61; `8276` flash backdrop up (indices $10/$14/$18/$1C += $10 every 4 frames to $30); sound $61; wait 8; `82B2` flash down; wait 1; `CA3D` fade out (render off) |
| 8178 | **`LDY $51 / LDA F214,y / JSR C9EF`**: boss sprite palette set; wait 1 |
| 8185 | **`LDA $51 / TAY / LDA F204,y / TAY / LDX #0 / JSR E522`**: slot 0 anim = pose frameset (same `$0458`, same position) |
| 8191 | start threads X=5 (3F:F1B0: cycles BG palette 13-15 via sets $3A/$3B/$5F, 3 frames each) and X=8 (3F:F1D1: BG 9-11 via $60-$63, 5 frames each) = the blinking frame lights |
| 819B | palette $39 (BG 0-15 only); `CB28 .db $00` A=$13 = nametable list $13 (the whole stats frame, common); gfxset $8F (256 BG tiles, PPU $0000, file 0x2B010); `E1DD`; `CA89` fade in |
| 81B1 | **text pointer** `$05B1/$05B2` = 3C:`8606,y` / `860E,y` (y=`$51`) and the typing loop 81DC-8253 (section 2) |
| 8256 | hold 60 frames (E1DD each), `CA3D` fade out, stop threads 1 and 2 (`C5F0`), RTS |

`C5F6` = yield A frames; `C62B` = yield 1; `E522` = set object X's anim to Y; `E1DD` = draw all objects to OAM.

Observed frames on the Blizzard route (START at 1470): select fade-out 1472-1484; black 1484-1535;
stars 1536-1562; white/grey flash with black silhouette 1564-1606; black 1608-1640; stats screen
fades in 1644-1656; stats typed 1656-~1787; name typed ~1787-1883 (screenshot at 1825 = "BLIZZ");
hold; fade-out 1948-1964; stage fades in from ~1988.

## 2. Per-boss data (all indexed by `$51`, 0..7)

| item | table | PRG offset of entry 0 | format / notes |
|---|---|---|---|
| boss sprite CHR | 3F:F20C | 0x7F20C | gfxset id (bank $37 `$8000+4*id`: [count, PPU tile, src tile, b3], see select notes). All 8 bosses load 73-96 tiles to **PPU $1A00 = sprite tiles $A0-$FF**. Source bank field is 6 bits, so a gfxset can only read stock banks 0-63 |
| silhouette anim | 3F:F1FC | 0x7F1FC | frameset id in sprite bank `$0458`=$24/$25 (Blizzard: lsmmega `oam_frameset_200`, one standing frame held 255) |
| pose anim | 3F:F204 | 0x7F204 | frameset id, same bank (Blizzard: `oam_frameset_207`, 15 frames, last held 255; it animates) |
| sprite palette | 3F:F214 | 0x7F214 | palette set id (loader 3E:C9EF, table bank $37 `$9000+id`/`$9100+id`). Sets indices 25-27 + 29-31 (sprite pal 2, 3); Flame/Knight sets also write 21-23 (pal 1). Pal 0 (17-19) stays black from set $8A |
| text block | 3C:8606 lo / 3C:860E hi | 0x78606 / 0x7860E | pointer to 9 lines (below), texts at 3C:832E-85ED |

**Shared tables, careful**: F1FC, F214 and F204 are also read by 31:98BA/98C4/9933 (fortress
boss-refight teleporter, index `$063D`) and 3B:8A49/8CF8 (cutscene, index `$05B3`). Overriding
entry 0 changes those for "Blizzard" too. 3C:8606/860E and F20C are read only by the intro.
Nothing else is per boss: the NT (list $13), BG CHR ($8F), BG palette ($39 + the two cycling
threads), music ($10), sounds ($61 flash, $27 per typed name letter) and the star ring are common.

### Text
Pointer -> 9 lines in this order, each ended by a byte with bit 7 set (stock uses $FF). Bytes $00-$7F
are BG tile ids written as-is (one VRAM-buffer entry `[01][hi][lo][tile]` per character, appended at
`$47`), and the PPU address increments only its low byte (a line cannot cross a 256-byte page).
After each character the loop waits `delay` frames (drawing objects meanwhile).

| # | field (Blizzard) | PPU addr | row, cols | max chars (stock) | delay/char |
|---|---|---|---|---|---|
| 0 | HEIGHT digits | $206A | 3, 10-12 | 3 | 1 (immediates in code) |
| 1 | WEIGHT | $2079 | 3, 25-27 | 3 | 2 |
| 2 | ATTACK | $20AA | 5, 10-12 | 3 | 2 |
| 3 | DEFENCE | $20B9 | 5, 25-27 | 3 | 2 |
| 4 | MOBILE | $20EA | 7, 10-12 | 3 | 2 |
| 5 | energy ("SOLAR ENERGY") | $20F1 | 7, 17-29 | 13 | 2 |
| 6 | location ("FROZEN ISLAND") | $2126 | 9, 6-25 | 20 | 2 |
| 7 | subtitle ("MASTER OF SNOW") | $22E6 | 23, 6-24 | 19 | 2 |
| 8 | name ("BLIZZARDMAN") | $22AA | 21, 10-21 | 12 | 8, sound $27 for each non-$00 byte |

Lines 1-8 take (lo, hi, delay) from 3C:85F6 / 85FE / 85EE indexed by the remaining-line counter
`$0624` (7 for line 1 ... 0 for the name). Lines are centred by padding with $00; a shorter line just
leaves the frame's blank tiles. Stock blocks are 88 bytes with every field full.
Font (lsmmega charmap): space $00, '0'-'9' $01-$0A, 'A'-'Z' $0B-$24, '.' $25, '-' $26, '?' $28,
'!' $29, "'" $2C, ':' $2D, ',' $2E. Labels HEIGHT/WEIGHT/... are part of list $13.

## 3. The boss sprite

- One object, **slot 0**, X=$80 Y=$78 (screen; scroll 0), flags `$03B7` = 0 (no flip). It is the only
  object drawn from 8130 to the end, so OAM (64 entries) and all four sprite palettes are its own.
  Blizzard's pose used ~26 sprites, tiles $C1-$DE, palettes 2 and 3, 8x8 sprites.
- Sprite CHR free for it after 8130: the whole $1000-$1FFF table (the stars' $80-$9F are gone); the
  native load fills $A0-$FF. Mind 8 sprites per scanline (a 4-tile-wide boss is fine).
- Animation system (3E/3F, `E522` + `E1DD`/`E2A9`): `$0458,x` = even 8 KB bank V; `CBC0` maps
  **V at $8000 (R6) and V+1 at $A000 (R7)** while drawing. In that window:
  - frameset pointers `$8600+id` lo / `$8700+id` hi. Frameset = byte0 = (2*frames) | $80 to use the
    upper sprite table, then `frames` pairs [sprite id, duration in frames]. Loops to the first pair
    after the last (`$0510` index, `$0555` timer, `$04F9` = byte0 & $7F). `E522` starts at pair 0.
  - sprite pointers `$8000+id` lo / `$8200+id` hi (or `$8100`/`$8300` when byte0 bit7). Sprite =
    [count-1][coord list id] then `count` pairs [tile, attr] (attr: bits 0-1 palette, bit5 behind BG,
    bit6 hflip, bit7 vflip; ORed with `$03B7`&$E0).
  - coord pointers `$8400+id` lo / `$8500+id` hi; list = `count` pairs [dy, dx] signed: OAM Y =
    $78+dy, OAM X = $80+dx. Entries that wrap past a screen edge are skipped.
  - Any pointer may point anywhere in $8000-$BFFF (V or V+1).
- Bank $24/$25 has little usable room: frameset ids $90-$FF have free lo bytes but their hi bytes
  ($8790+) hold coord data; free: sprite ptr $80D0-$81FF/$82D0-$83FF, coord ptr $8490-$84FF/$8590-$85FF,
  data $25:B2E7-BFFF (3353 bytes).

## 4. Recommended substitution (MM2 boss when `$51`==0 and `mm6_crossover_current()` >= 0)

CHR cannot be done with data alone (gfxsets read stock banks only, and the free stock CHR banks
$0B-$0E already hold the MM2 stage tiles), so one hook is needed anyway; use it to also switch the
slot's sprite bank to a private appended bank. Two hooks + two read overrides:

1. **Sprite bank (data, at power-on)**: in `install_all` build one 16 KB "boss show" bank pair per
   MM2 boss (or one pair for all 8) in free appended physical banks (>= 112; 96-111 are TSA/map), and
   `cyc_mod_set_prg_alias(V, bank)` / `(V+1, bank+1)` for an unused even alias V (>= $50; $40-$4F
   are taken). Lay it out as in section 3 with framesets at the ids the ROM already uses for entry 0
   (read F1FC[0] and F204[0] from the image rather than hard-coding them), so F1FC/F204 need no
   overrides and the refight/cutscene readers stay stock.
2. **Hook `mm6.intro.sprite` at 3C:8147, crc32 0xD7D333A1** (`LDY $51` right after `STA $0458`, before
   the silhouette `E522`; X = 0): if an MM2 boss is chosen, `cyc_mod_poke(0x0458, V)` and
   `cyc_mod_chr_poke` its tiles into the sprite table (e.g. $1A00-$1FFF; anything except tiles the
   stars still show this frame, i.e. avoid $1800-$19FF here or accept one frame of junk stars).
   Return 0. `$0458` stays V through the pose (8185 reuses slot 0); stage init resets objects.
3. **Hook `mm6.intro.palette` at 3C:8185, crc32 0x8D91E9A8** (after the F214 set loaded, screen faded
   out): write the boss colours to `$0371-$0373`, `$0375-$0377`, `$0379-$037B`, `$037D-$037F` (leave
   `$0370/4/8/C`, the backdrop mirrors used by the flash) and poke `$46`=1. The fade-in at 81AE then
   brings them up.
4. **Text (data + 2 overrides)**: put each MM2 boss's 9-line block (format above) in bank $3D free space
   ($3D:BB2D-BCFF and $3D:BF4E-BFFF, lsmmega `unused_7bb3d`/`unused_7bf5e`; mapped at $A000 during
   the intro) via the existing `cyc_mod_apply_cart_data_payload`, and add 3C:8606 (PRG 0x78606) and
   3C:860E (0x7860E) to the per-choice `s_slot_*` read overrides (compare = stock byte). Only the intro
   reads them. Budget ~650 bytes for 8 blocks (max 88 each): trim padding. Alternative without
   overrides: hook 3C:81C0 (crc32 0x6FF40668, after `STA $05B2`) and poke `$05B1/$05B2`.

Optional sites: 3C:80C5 entry (crc32 0x0EEFD1E5; per-intro reset), 3C:8268 final fade-out
(0xEAF72DEE). Others checked: 3C:8178 0x495EAA18, 3C:8180 0x53024EC1, 3C:80D6 0x934AB12F.
All are in swappable bank $3C, so the crc key makes them fire only while the intro code is mapped;
adding a site needs a reconfigure. The music can be changed by poking `$DC` in the 80C5/8147 hook
if an MM2 track is ever wanted (80E5 writes $10).

Risks: the silhouette and the pose share slot 0 and position; an MM2 frame with more than 8 sprites
on one scanline loses sprites (no flicker rotation here); the fortress refight for index 0 still uses Blizzard's
stock anim/palette (bank $24) since nothing global was overridden.

## 5. MM4 bosses (crossover 16-23)

Same mechanism as MM3 (see `src/mm6_intro.c`):
- **Sprite banks:** boss j (MM4 order bright toad drill pharaoh ring dust dive skull) gets bank pair
  363+2j / 364+2j (`MM6X_MM4_INTRO`), aliases $D0+2j / $D1+2j. Frames, framesets and coords as for MM2/MM3.
- **Pose:** MM4's stage-select intro anim (sub $44+stage, phases 0-5, 9 frames each, held on phase 5), from
  `mm4_bosses.json` `sprite_types[intro_anim]`. Phase 0 is stretched to 20 frames as for MM2/MM3, so the
  whole pose plays after the stats screen has faded in.
- **Tiles:** copied at the 3C:8147 hook from MM4's PRG (CHR-RAM game). The offsets are the boss-room
  stream offsets, which MM4_INTRO.md checked are the intro visual sets' data too. Remapped by file offset
  to $A0+ (30-49 tiles per boss).
- **Palettes:** `room.sprite_palettes` (SP0/SP1 = Mega Man's, SP2/SP3 per boss; Ring Man's unused SP3 is
  all $0F).
- **Sprite position:** MM4 draws the figure at (128, 116), MM6 at (128, 120). The offsets are kept, so the
  figure stands 4 px lower than in MM4.
- **Text:** written for the mod (`k_text` 16-23). Each block is at $BF80 in its own bank pair and is read
  through the same window over the first MM2 block (bank $3D $BB2D, 128 bytes). Bank $3D's free space
  (645 bytes in two runs) is full with the eight MM2 blocks.
- **Music:** `mm6_music.c` already maps request $10 to MM4 track $0F on MM4 stages.
- **Not done:** Ring Man's 8x8 glint prop (sub $0F), and MM4's backdrop and palette programs (MM6's stats
  frame is used, as for MM2/MM3).

## 6. MM5 bosses (crossover 24-31)

Same mechanism as MM4 (§5); see `tools/crossover/mm5/MM5_INTRO.md`.
- **Sprite banks:** boss j (MM5 order gravity wave stone gyro star charge napalm crystal) gets bank pair
  482+2j / 483+2j (`MM6X_MM5_INTRO`). MM4 boss j and MM5 boss j **share** the aliases $D0+2j / $D1+2j:
  `mm6_intro_choose(k)` (called by `mm6_crossover_choose`, so on every stage choice and savestate load)
  points all 16 at the chosen game's pairs when the game changes (`s_alias_game`, host policy like the
  stage TSA aliases $B0-$BF). Install points them at MM4's (MM5's when there is no MM4 ROM).
- **Pose:** MM5's stage-select pose (sub $8DB3[stage], phases 0..$8DBB[stage], 3-9 frames each, held on
  the last; 10-31 phases), from `mm5_bosses.json` `sprite_types[intro_anim]`. Phase 0 stretched to 20.
- **Tiles:** MM5 is CHR-ROM: the offsets are file offsets of 16-byte tiles in each boss's own 2 KB CHR
  pair; copied at the 3C:8147 hook from MM5's CHR (`mm6_crossover_mm5()` + offset - 16). Remapped by
  offset (ids span $80-$FF); at most 71 tiles (Napalm Man) of the 96.
- **Sprite position:** MM5 draws the figure at (128, 104), MM6 at (128, 120). The offsets are kept, so the
  figure stands 16 px lower than in MM5 (it sits on the stats frame's floor like the others).
- **Colours:** the boss room's sprite palettes (= the intro's $8C4A, except Charge Man's SP2 colour 1,
  which his body does not use).
- **Text:** MM5 has no stats; made-up ones in `k_text` (mm6_intro.c). Each block at $BF80 of its bank pair,
  read through the same 128-byte window over the first MM2 block (bank $3D $BB2D). No new bank $3D space.
- **Music:** `mm6_music.c` maps request $10 to MM5 track $0E (boss show) on MM5 stages.
- **Not done:** MM5's star field, teleport-in records and $36 silhouette flicker, Charge Man's smoke puff
  (MM6's intro frame and silhouette are used, as for MM2-MM4).
