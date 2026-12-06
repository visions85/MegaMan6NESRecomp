# Mega Man 5: boss intro and stage-start presentation (R3)

**Stage order (MM5 stage id = stage bank):** 0 Gravity Man, 1 Wave Man, 2 Stone Man, 3 Gyro Man, 4 Star Man, 5 Charge Man, 6 Napalm Man, 7 Crystal Man.

All offsets are byte offsets into `Mega Man 5 (USA).nes` **including** the 16-byte header (PRG bank n, addr a -> 0x10 + n*0x2000 + (a & 0x1FFF); CHR 1 KB bank k -> 0x40010 + k*0x400). Addresses are written BANK:ADDR. Decoded from the ROM (the lsmmega disassembly leaves bank $17's intro and bank $0A raw); not checked in an emulator.

MM5 has two presentations, both using the **same pose anim** per boss (bank17 $8DB3[stage] = the intro shell's spawn sub: 03 30 10 0D 3E 20 3A 1F) held at the **same phase** (bank17 $8DBB = bank0A $A3C0: 12 16 9 29 30 12 9 21, the last phase of each anim):

1. the **stage-select intro** (bank $17): the Robot Master teleports in over a moving star field and his name is typed;
2. the **in-stage intro** (bank $0A type $B3): the boss drops into his room, poses, and the meter fills.

MM5 has no stats text (height/weight); MM6's intro text has to be written for the mod, as for MM2-MM4.

## 1. Stage-select intro: bank17 $81D0-$83B9 (file 0x2E1E0)

Bank $17 runs at $8000 (code and tables both $8xxx).

1. Stage = $8DA4[cursor] (file 0x2EDB4: 02 00 07 05 08 06 01 04 03; cursor 4 = centre). Sound $28 (confirm). Stage 8 (centre) branches to the fortress ($9272).
2. **Flash**: 8 times: backdrop $0610 ^= $3F, 8 frames each. Then a 6-step fade using $8C8A (R0 per step) / $8C90 (colour subtract), 8 frames each; all palettes $0F.
3. If the boss is already beaten ($F2B2[stage] & $6E): return (no intro).
4. **Scene**: rendering off (C2D1), $10 = 0, $23 = 3, DAFC (loads the intro backdrop; nametable format = R1's), rendering on. **Music $0E** (boss_show) via EC5B.
5. **Palettes** (targets $0620-$063F): $8C32 (file 0x2EC42, 32 bytes: BG 0F 20 2C 1C / 0F 31 1C 27 / 0F 31 1C 01 / 0F 20 0F 0F, sprites from $8C42 = 0F 0F 2C 11 / 0F 0F 20 37 then the intro SP2/SP3 rows).
6. **BG CHR**: $EA/$EB = $C8/$CA (R0 = 1 KB bank $C8 -> file 0x72010, R1 = $CA -> file 0x72810). Scroll-in: $FA (scroll y) from $57 and $9B from $CE, both -3 per frame until $FA = 0 (29 frames); $99 = 6, $05F1 = $96 (IRQ split set-up; R1's split notes).
7. **Teleport-in**: slots 0 and 1 = type $6D (effect, RTS behaviour) at x 128, y 104 ($68), sub $8E50[x] (slot 0 $5B: 7 phases x 3 frames, slot 1 $5C: 1 phase, 13 frames), records in CHR bank $0B (tiles $E6-$F9). Star field: 16 OAM sprites copied from $8FE0 (file 0x2EFF0) to $02C0-$02FF, R3 ($ED) = $49; 8A4A moves them diagonally every frame (y+1, x-1; the first 8 twice as fast) and runs F391 (entity frame).
8. When slot 0 reaches phase 6: $9D = 0, slot 0 sub = the pose sub $8DB3[stage] (file 0x2EDC3), slot 1 removed. **Silhouette flicker**: sprite colours $0611-$061F all = $36; anim held at phase 0 while flags bit2 (hidden) follows $8DC3[($9D >> 1) & 7] (00 04 00 04 00 00 04 00) for 14 frames.
9. **Sprite palettes**: SP0/SP1 from $8C42 (file 0x2EC52) -> $0610; SP2/SP3 from $8C4A + stage*8 (file 0x2EC5A) -> $0618 and $0638.
10. The pose anim runs until phase == $8DBB[stage] (file 0x2EDCB). **Charge Man only**: a smoke puff (type $6D sub $21) in slot 1 at y 72 ($48), the intro waits until it is gone.
11. **Name**: buffer $0780 = $8DCB (file 0x2EDDB: PPU $2A0A, 1 byte, $FF) and one character per column from $8DD0 + 16*stage (file 0x2EDE0), for PPU columns $0A-$16 (13 characters, ASCII; the BG CHR holds the font at the ASCII codes). A letter every 8 frames (8A7D: wait with the anim held); spaces advance without waiting.
12. Hold 180 frames ($B4, anim held), return; the stage loads.

The figure is drawn by the normal entity renderer (anim pair $14/$15, the same records as the fight). Its records claim R4/R5 with the boss's own 2 KB CHR pair, so **the tile offsets in `mm5_bosses.json` are valid for the intro too**.

### Per boss

| stage | name | text (file) | pose sub | hold phase | record ids by phase | phases x frames | unique tiles | palettes used | intro SP2 / SP3 ($8C4A) | room SP2 / SP3 |
|---|---|---|---|---|---|---|---|---|---|---|
| 0 | GRAVITY MAN | 0x2EDE0 | $03 | 12 | 07 07 05 06 05 06 07 07 05 06 05 06 01 | 13 x 5 f = 65 f | 57 (max 18 sprites/frame) | [1, 2, 3] | 0F 0F 20 11 / 0F 0F 20 15 | 0F 0F 20 11 / 0F 0F 20 15 |
| 1 | WAVE MAN | 0x2EDF0 | $30 | 16 | 59 59 59 59 5A 5A 5B 5B 5B 5B 5A 5A 60 61 62 5A 5A | 17 x 5 f = 85 f | 56 (max 19 sprites/frame) | [1, 3] | 0F 0F 20 2C / 0F 0F 27 11 | 0F 0F 20 2C / 0F 0F 27 11 |
| 2 | STONE MAN | 0x2EE00 | $10 | 9 | 0C 0C 0C 0D 55 55 55 17 17 17 | 10 x 9 f = 90 f | 67 (max 28 sprites/frame) | [2, 3] | 0F 0F 20 16 / 0F 0F 38 27 | 0F 0F 20 16 / 0F 0F 38 27 |
| 3 | GYRO MAN | 0x2EE10 | $0D | 29 | 1D 1D 1D 1D 1D 21 21 21 21 21 22 23 22 21 21 21 21 21 23 22 23 22 23 22 23 22 1D 1D 1D 1D | 30 x 3 f = 90 f | 58 (max 17 sprites/frame) | [1, 2, 3] | 0F 0F 20 26 / 0F 0F 20 29 | 0F 0F 20 26 / 0F 0F 20 29 |
| 4 | STAR MAN | 0x2EE20 | $3E | 30 | 7B 7B 7B 7B 7B 7B 7B 7B 7C 7C 7D 7D 7D 7D 84 84 84 84 84 84 84 84 85 86 87 88 86 84 84 84 84 | 31 x 3 f = 93 f | 68 (max 21 sprites/frame) | [1, 2, 3] | 0F 0F 20 28 / 0F 0F 27 17 | 0F 0F 20 28 / 0F 0F 27 17 |
| 5 | CHARGE MAN | 0x2EE30 | $20 | 12 | 2D 56 57 58 57 56 57 2D 3A 3A 3A 3A 3A | 13 x 5 f = 65 f | 64 (max 19 sprites/frame) | [1, 3] | 0F 0F 10 16 / 0F 0F 20 26 | 0F 0F 20 16 / 0F 0F 20 26 |
| 6 | NAPALM MAN | 0x2EE40 | $3A | 9 | 69 69 70 6F 6F 72 73 72 73 72 | 10 x 9 f = 90 f | 71 (max 18 sprites/frame) | [2, 3] | 0F 0F 20 15 / 0F 0F 27 12 | 0F 0F 20 15 / 0F 0F 27 12 |
| 7 | CRYSTAL MAN | 0x2EE50 | $1F | 21 | 43 43 43 43 44 44 49 49 49 49 4A 4A 4A 4A 4B 4A 4A 4B 4A 4A 4A 4A | 22 x 5 f = 110 f | 60 (max 17 sprites/frame) | [1, 2, 3] | 0F 0F 20 2C / 0F 0F 20 1A | 0F 0F 20 2C / 0F 0F 20 1A |

Only Charge Man's palettes differ: the intro SP2 is 0F 0F 10 16, the room's 0F 0F 20 16. Charge Man's body uses palettes 1 and 3 only, so the difference is invisible. For MM6 take SP2/SP3 from `room.sprite_palettes` (or $8C4A).

## 2. In-stage intro (the fight start)

Type $B3, bank0A $A2B3 (file 0x142C3). Details and tables in MM5_BOSSES.md 'Common boss engine'. Summary:

1. The shell is in the stage object list on the boss screen at (216, 0) (codes $62-$69). It waits for player state 0.
2. **Gravity Man's stage only**: if gravity is normal ($AF = 0) it reverses it ($AF = 1, player flags bit6), so the player falls to the ceiling.
3. It waits until the player stands (y >= $A0 on the floor, or y < $40 on the ceiling). Beaten boss: player state $10 (teleport out).
4. Player state $19 (frozen), the shell becomes visible, **music $0A** (boss fight).
5. Drop: E968 gravity without terrain, anim held at phase 0, until y >= $A3B4[stage] (176 176 172 176 176 172 176 176); snap.
6. Pose: anim to phase $A3C0[stage], then held. $56 = boss slot, $2F = $80 (meter on). Charge Man: smoke puff at y $8C.
7. hp +1 every 4th frame with sound $26 to 28 (112 frames).
8. Morph: type $A3D8, sub $A3CC, shape $A3E4, hp 28, player state 0; the AI starts from the type's initial PC.

MM6 comparison: MM6's in-stage intro is 3F:F946 with object $93 (31:98AA) and its meter fill 3F:EF29 also adds 1 every 4 frames (112 frames). The order of events matches; the code does not.

## 3. What the MM6 intro screen needs (src/mm6_intro.c, tools/crossover/portraits/gen_intro_data.py)

- **Pose frames**: `bosses[i].sprite_types[init.intro.intro_anim].frames.sequence`, states 0..`pose_hold_anim_state` (the whole anim; durations in the table). The same code as for MM3/MM4 in gen_intro_data.py works unchanged (same keys).
- **Origin**: MM5 draws the figure at (128, 104); MM6's intro object is at ($80, $78) = (128, 120). Keep the offsets (the figure then sits 16 px lower than in MM5) or subtract 16 from y.
- **Tiles**: `tile` = file offset (header included) of each 16-byte tile, read from the boss's own 1 KB CHR pair (Gravity $4C/$4D, Wave $56/$57, Stone $4E/$4F, Gyro $50/$51, Star $5A/$5B, Charge $52/$53, Napalm $58/$59, Crystal $54/$55). Unique tiles per pose are in the table; Napalm Man needs 71, all under MM6's 96-tile budget. Remap by file offset, not by id (ids span $80-$FF).
- **Palettes**: palettes 1-3 are used; palette 1 = SP1 = 0F 0F 20 37 (Mega Man's white/skin) shared by every boss. SP2/SP3 per boss from the table.
- **Name text**: GRAVITY MAN, WAVE MAN, STONE MAN, GYRO MAN, STAR MAN, CHARGE MAN, NAPALM MAN, CRYSTAL MAN (MM6 style without the space fits the 12-character field).
- **Stats** (height, weight, energy, subtitle): none in MM5; write them for the mod.
- **Music**: track $0E (boss_show) for the stage-select intro, $0A (boss_fighting) at the in-stage intro; see MM5_MUSIC.md (R4).
- **Effects** (optional): the teleport-in records (sub $5B/$5C, CHR bank $0B), the $36 silhouette flicker, the star field (16 sprites, CHR bank $49).
- **Stage-select portraits**: already in `tools/crossover/portraits/mm5.json` (not R3's).

## Uncertainties

- The intro backdrop (DAFC with $23 = 3) and the star-field sprite data ($8FE0) were not decoded beyond what is listed (layout formats are R1's).
- The fade tables $8C8A/$8C90 were not decoded value by value.
- The Gravity-stage player flip in step 2 is read from code (0A:A2B7-A2CB), not checked in an emulator.
