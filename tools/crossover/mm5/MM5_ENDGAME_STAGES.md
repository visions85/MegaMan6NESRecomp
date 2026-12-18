# Mega Man 5: endgame stages for the MM6-engine crossover (Dark Man 1-4, Wily 1-4, cutscenes)

Source: the Mega Man 5 (USA) ROM, disassembled with da65 per bank in the scratchpad (no
disassembly is kept in the repo). Checked in headless runs of the native port
`MegaMan5NESRecomp` (`build-r5/MegaMan5Recomp`, Release).

**Addresses** are `bank:address` in MM5's own numbering: 32 PRG banks of 8 KB.
- Bank $17 runs at $8000 (game flow, maps, cutscenes).
- Banks $1B (player states), $1C (object dispatch, enemy AI) and $1D (enemy AI) run at $8000 or $A000 as the MM5 docs give them.
- A stage bank runs at $A000.
- Banks $1E/$1F are fixed at $C000/$E000.
- Code addresses in $C000-$FFFF are written `F:$xxxx` (or `Lxxxx`).

**File offsets:**
- File offset = `0x10 + bank*0x2000 + (address & 0x1FFF)`.
- For the fixed banks, the file offset is `0x3C010 + (address - $C000)`.
- A 1 KB CHR bank k is at `0x40010 + k*0x400`.

These are the same rules as MM5_ENEMIES_0-3.md and MM5_BOSSES.md.

No ROM bytes or tables are copied here. Where a table matters, this doc gives its address and says
what it holds. Things not confirmed are marked **[?]**.

**Out of scope:** boss AI. The bosses below belong in MM5_ENDGAME_BOSSES.md:
- Dark Man 1-4;
- Big Pets;
- Circring Q9;
- the Wily Press;
- Wily Machine 5;
- the Wily Capsule.

§3 is left out, as in the MM3 and MM4 documents. This doc does cover how each boss room is set up
and what each boss signals when it is beaten.

**Headless method** (all runs live in the scratchpad):
- Run command: `SDL_VIDEODRIVER=dummy MegaMan5Recomp ROM --frames N --input in.txt --no-save --screenshot d/s.png --shot-every K --frame-log FIFO [--load-state F] [--save-state FRAME:F]`.
- Cheats:
  - `HOLD 006E FF` makes all 8 Robot Masters beaten. START on frames 300, 600, 900 and 1200 then lands on the Dark Man map.
  - `HOLD 00BF 02` holds lives.
  - `HOLD_MIN 00B0 9C` holds HP.
  - Poking `$6F` on a castle map picks the next fortress stage.
- To move to a screen: `HOLD 00F9 scr`, `HOLD 0029 room`, `POKE 0030 07`, `POKE 0468 10`, `POKE 0480 00`. This is a death, and the restart lands on that screen and room.
- To beat a boss: `POKE 03xx <death type>` and `POKE 05Ax 00` (PC reset) on the boss slot.
- Frame numbers below come from those runs. They include the cheat boot, so only differences between them matter.

---

## 0. Corrections to existing docs and labels

| Where | Says | Actually |
|---|---|---|
| MM5_BOSSES.md §spawn: "Codes $91/$93/$96/$98 are the fortress refights (skipped)" | Refights | $96/$91/$93/$98 are the **types the $B3 intro shell becomes for Dark Man 1/2/3/4** (intro tables 0A:$A3B4 etc., entries 8-$B). They are first fights, not refights. Each sits in its own Dark Man stage. The real refights are in Wily 3 and use the Robot Master codes $62-$69 unchanged (§2.7). |
| `mm6_crossover5.c` `SB(s) = s` (every stage table read from bank `s`) | One bank per stage | MM5 reads stage data from **two banks**. `$26` (stage bank) holds $A900 screen→layout, the rooms $A950/$A968, the warps, the spawn list, the $A980 CHR and the $A988 palettes. `$27` = F:$D4C2[stage] holds the layout blocks ($B600), the metatiles ($B200) and attrs/collision ($AD00-$B100). For stages 0-$0A, $0C and $0D the two are the same bank. They differ for **$0B (bank $26=$0B, $27=8)** and **$0F ($0F / $0E)**. For **$0E**, F:$D758 overrides `$27` per screen from F:$D793: screens 0-7 → $0E, screens 8-15 → banks 0-7 (each Robot Master's own boss room). |
| `mm6_crossover5.c` `rooms()` "the rooms end at the boss room (second of two $A968 bit-7 rooms)" | Works for 0-7 | **Wily 1** has 7 junk rooms after its boss pair (rooms 16-22, with $00 descriptors and nonsense lengths). **Wily 3** and **Wily 4** have no bit-7 pair at all. **Dark Man 4** has one boss room (room 3, parm $B0) and no corridor. |
| MM5_MUSIC.md "$15 Wily defeated / $4A escape" | Labels | Observed order after the Wily Capsule: $4A when Mega Man walks off (state $1C→$1D), $15 when Dr. Light's cage comes down, and $4A again at the lights-out (state $1F). The labels fit **[?]**. |
| MM5_ENEMIES_0-3.md type list: $B5 "bank 03 routine A000 (not decoded)" | — | Not used in the endgame. Bank 03 $A000-$A4xx holds the endgame scene actors $A2/$A3/$A4 (fake Proto Man, his shot, real Proto Man), the pad $AF and the return orb $B0 (§2). |
| Type $B9 (0D:$A000) | (not labelled anywhere; easy to take for the Wily Capsule, since it is the last boss-slot object in W4) | **$B9 is Dr. Light's cage** in Wily 4's last room. The Wily Capsule is type **$AA** (phase 2 of the Wily Machine 5 fight, in the same room). |

---

## 1. Stage data

### 1.1 Stage ids, banks, rooms, checkpoints

**Stage → banks/music:**
- Bank26 = $26 (rooms, spawns).
- Bank27 = F:$D4C2[stage] (file 0x3D4D2), the blocks.
- Music = F:$D4D2[stage]: $08 is the Dark Man stage theme and $09 the Wily stage theme.
- Rooms are `$A950` descriptor / `$A968` parm, with screens by running total.
- A checkpoint is 17:$9169 + 6×stage: two triples [screen, room, palette record]. Screen 0 = unused.

| Stage | Name | Bank26 | Bank27 | Screens | Rooms | Boss room (screen) | Checkpoints (screen/room) |
|---|---|---|---|---|---|---|---|
| $08 | Dark Man 1 | 8 | 8 | 23 | 10 | room 9 (22), corridor room 8 (21) | $0E/4, $15/8 |
| $09 | Dark Man 2 | 9 | 9 | 24 | 13 | room 12 (23), corridor room 11 (22) | $0F/8, $16/$0B |
| $0A | Dark Man 3 | $0A | $0A | 30 | 14 | room 13 (29), corridor room 12 (28) | $0E/7, $1C/$0C |
| $0B | Dark Man 4 | $0B | **8** | 4 (+2 drawn by code) | 4 | room 3 (3), no corridor | none |
| $0C | Wily 1 | $0C | $0C | 28 | 16 (+7 junk) | room 15 (27), corridor room 14 (26) | $0D/9, $1A/$0E |
| $0D | Wily 2 | $0D | $0D | 25 | 11 | room 10 (24), corridor room 9 (23) | $0D/4, $17/9 |
| $0E | Wily 3 | $0E | $0E / 0-7 | 5 walked + 8 arenas | 5 (room 3 = $00) | Press: room 2 (4); arenas screens 8-15 | hub only: screen 3/room 1 |
| $0F | Wily 4 | $0F | **$0E** | 11 | 7 | Machine room 5 (7); last room 6 (8-10) | none |

Each checkpoint is a triple [screen, room, palette record]; for example, Dark Man 2 is ($0F, 8, $0E),
($16, $0B, $0E). Every checkpoint's screen falls inside its room by the running total.

**Room descriptor and parm bits** (as for the Robot Master stages, MM5_ENEMIES_0-3.md 1.4/1.13):
- Descriptor bits 0-4 = screen count − 1 (0 = one screen). $00 is no screen.
- Descriptor bit 5 = horizontal.
- Descriptor $40/$80 = vertical down/up links.
- Parm bit 7 = shutter/boss room; bits 0-5 = palette record.

**Per-stage room lists** (the converter can recompute these from $A950/$A968; listed here for checking):

**Dark Man 1:**

| Room | Screens | Note |
|---|---|---|
| 0 | 0-5 | Horizontal |
| 1 | 6 | Up |
| 2 | 7-12 | |
| 3 | 13 | Down |
| 4 | 14-16 | |
| 5 | 17 | Up |
| 6 | 18 | Up |
| 7 | 19-20 | |
| 8 | 21 | Corridor |
| 9 | 22 | Boss, parm $BD |

**Dark Man 2:**

| Room | Screens | Note |
|---|---|---|
| 0 | 0 | |
| 1 | 1 | Up |
| 2 | 2-5 | |
| 3 | 6 | Down |
| 4 | 7-9 | |
| 5 | 10 | Up |
| 6 | 11-13 | |
| 7 | 14 | Down, palette 0 |
| 8 | 15-17 | |
| 9 | 18 | Up |
| 10 | 19-21 | |
| 11 | 22 | Corridor |
| 12 | 23 | Boss, $BB |

**Dark Man 3:**

| Room | Screens | Note |
|---|---|---|
| 0 | 0-3 | |
| 1 | 4 | Up |
| 2 | 5 | |
| 3 | 6 | |
| 4 | 7 | Up |
| 5 | 8-12 | |
| 6 | 13 | Up |
| 7 | 14-18 | |
| 8 | 19 | Down |
| 9 | 20-22 | |
| 10 | 23 | Up |
| 11 | 24-27 | |
| 12 | 28 | Corridor |
| 13 | 29 | Boss, $BC |

**Dark Man 4** (layouts $17-$1A of bank 8):
- Room 0: screen 0 (desc $80).
- Room 1: screen 1 ($80).
- Room 2: screen 2 ($A0).
- Room 3: screen 3, desc $20 parm $B0 (boss).
- Screens 4 and 5 (layouts $17/$1A) are not in any room. They are drawn by code (§2.4).

**Wily 1:**

| Room | Screens | Note |
|---|---|---|
| 0 | 0 | |
| 1-4 | 1, 2, 3, 4 | Down, one screen each |
| 5 | 5-7 | |
| 6 | 8 | Up |
| 7 | 9-11 | |
| 8 | 12 | Up |
| 9 | 13-16 | |
| 10 | 17-21 | Descriptor $24: five screens, horizontal |
| 11 | 22 | |
| 12 | 23 | Up |
| 13 | 24-25 | |
| 14 | 26 | Corridor, parm $80 |
| 15 | 27 | Boss, parm $80 |
| 16-22 | — | Junk; must be ignored |

**Wily 2:**

| Room | Screens | Note |
|---|---|---|
| 0 | 0-2 | |
| 1 | 3 | Down |
| 2 | 4-11 | Water, §2.6 |
| 3 | 12 | Up |
| 4 | 13-15 | |
| 5 | 16-18 | |
| 6 | 19-20 | |
| 7 | 21 | Up |
| 8 | 22 | |
| 9 | 23 | Corridor |
| 10 | 24 | Boss |

**Wily 3:**
- Room 0: screens 0-2.
- Room 1: screen 3, the **hub**.
- Room 2: screen 4, the **Wily Press**, parm $0F.
- Room 3: $00 (no screens).
- Room 4: desc $20 parm $80, by running total screen 5. It is really used with screens **8-15**, the arenas (§2.7).
- The bank $0E $A900 table gives layouts for screens 0-15. Layouts for screens 8-15 are indexes into the **Robot Master banks'** $B600, read through D793.

**Wily 4** (blocks from bank $0E):
- Room 0: screens 0-1.
- Room 1: screen 2, down.
- Room 2: screen 3, down.
- Room 3: screens 4-5 ($61).
- Room 4: screen 6 ($20/$80).
- Room 5: screen 7 ($20/$80): Wily Machine 5 and the Wily Capsule.
- Room 6: screens 8-10, desc $22: the cage and the collapse.
- Screen $0B is drawn by code during the collapse (§2.8).

**Warps:** my dump found no $A9E0 warp entries in stages 8-$0F **[?]**: the table may start with its terminator, or the dumper may stop early.

**Visual set and palette:** $A980 (CHR) and $A988 (palette records) come from bank26. The initial
BG CHR pairs read by stage.py are:

| Stage | CHR pair |
|---|---|
| DM1 | $A0/$A2 |
| DM2 | $A4/$A6 |
| DM3 | $A8/$AA |
| DM4 | $A0/$AE |
| W2 | $B4/$B6 |
| W3 | $B8/$B0 |

The others are read the same way. Room palettes come from the parm's palette record, as for the Robot Master stages.

### 1.2 How each endgame stage is reached

The game-flow manager is bank $17 at $8000, entered from the fixed thread around F:$DDE8 (which also
sets `$F9 = 0`, `$29 = 0`).

17:$8000 dispatches on the player state `$30`:
- 7 → L859C, death / checkpoint restart (17:$9169; restart at the last checkpoint with `$69 >= cp screen`).
- $10 → L8860, stage end.
- $23 → bank $0E $A000, the ending.
- Anything else → title.

L8860 dispatches on `$6C`, the stage just played:
- < 8 → weapon get (L887B).
- 8, 9, $0A → **L9272**, the Dark Man (Proto) castle map.
- $0B → **L9331**, the Wily reveal scene, which ends in the Wily map.
- ≥ $0C → **L92CD**, the Wily castle map.

**Entry points:**
- **Stage select centre** (17:L81CD region): stage = $8DA4[cursor] = 8. The castle is reached only if `$6E == $FF` (all 8 Robot Masters beaten); otherwise the centre is refused. It then jumps to L9272.
  - With `$6E == $FF`, the select screen first runs L8AF1: 16 backdrop flashes (xor $3F, 2 frames each), then draws the centre portrait (nametable 17:$8E8F, OAM 17:$8EB1).
- **The castle maps pick the stage from `$6F`:**
  - The Dark Man map counts the consecutive set low bits of `$6F` (bits 0-3) and adds that count to 8. The result is `$26 = $6C`.
  - The Wily map does the same with the high nibble: stage = $0C + count.
  - So there is no stage choice. The castle stages run in order DM1 → DM2 → DM3 → DM4 → W1 → W2 → W3 → W4.
- **Wily 3's arenas** (screens 8-15) are reached only by the hub's teleporter pads (§2.7), not by scrolling.
- **The Wily Machine room** in W4 is reached by walking.

### 1.3 Engine code keyed on the stage id (endgame only)

| Where | Stage | What |
|---|---|---|
| F:$D4C2 | all | Bank27 (block bank) per stage: $0B → 8, $0F → $0E. |
| F:$D758 / $D793 | $0E | Block bank per drawn screen (`$47`): screens 8-15 → Robot Master banks 0-7. |
| F:$D16B / $D301 / $D2B1 | all, $0E special | Boss shutter record: 5-byte record D2B1[stage]. It is skipped when the player's screen equals D301[stage] (endgame entries: $0C → $1B, $0D → $18, $0F → $07, all boss screens) **[?]**. For $0E the record of the arena's Robot Master (`D793[$F9]`) is used, and `$27` is set to it. |
| F:$D231 | $0B | The door-row record for stage $0B differs from the other stages' (one row, other PPU address). This is Dark Man 4's lone shutter. |
| F:$CD25 → $CF5D, tables F:$D0CC / $D0DC / $D0EC | $03, $0B | "Scroll-lift room": when `$29` equals D0CC[stage] (stage 3 = Gyro's shaft, stage $0B = $80 = DM4 room 0), the camera is driven by the lift routine (counter `$24`, limits D0DC/D0EC). DM4's crusher uses this (§2.4). |
| F:$C6DB | $0E, $0C | Object y relative to the IRQ layer (`$46` set): stage $0E adds `$79` to y below line $60 (the Press). Stage $0C uses the object's own screen (the W1 ceiling). |
| F:$C7AA / $C7E7 / $C7F7 | $03, $0B, $0C | Collision against the IRQ (lower) layer: below line C7E7[stage], use screen C7F7[stage]. Endgame entries: $0B ($C0), $0C ($D0, $FF). |
| F:$D311 end (around F:$D443) | $0E | Stage $0E with `$F9 == 3` (hub) calls bank $0B $8000: close the pads already won and open the exit (§2.7). |
| F:$D474 | $0B | Stage $0B with `$69 == 4` (boss reached): apply the nametable patch records 1B:$8F7F (bank $1B switched in). These are the scene's broken-wall tiles after a retry (§2.4). |
| 1B:$8B15 (player victory, state $18) | all | Sets bit $F2B2[stage & 7] in `$6E[stage >> 3]`: `$6E` for Robot Masters, `$6F` for the castles. Next state: Robot Master → $0F, fortress → $10, stage **$0B → $14**. |
| 0A:$A129 (death $B4) | $0E | On stage $0E a beaten refight boss becomes the return orb $B0 sub $74 instead of the weapon-get sequence (§2.7). |

---

## 2. Set pieces and special objects per stage

Each stage's enemies are ordinary MM5 types already documented in MM5_ENEMIES_0-3/4-7.md. They are
listed here only by type, so the converter's type coverage can be checked. **Endgame-only types are in bold.**

### 2.1 Dark Man 1 ($08)

**Enemies:** $16, $19, $3D, $53, $54, $63, $64, $9C (the Star mid-size crawling cannon, screen $10), and placed items $B6.

**Set pieces:**
- **$4C** (1D:$BA7D), screens $11 and $12, one per screen at (80,80): an appearing-block controller. It spawns timed block objects over a spike floor and plays sfx $39 (appearing block). Seen on screen; the block sub/pattern table is at 1D:$BAF6 onward **[?]**.
- **$5C** (1D:$9C8A), screen $14, two of them: an object that probes the tiles under it and reshapes itself. Not identified **[?]**.

**Boss:** shell code $6C on screen $16 → type **$96 Dark Man 1**. Room 9 parm $BD.

**Runs:** boss killed at 3833, state $10 at 4088 (`$6F = 1`), Dark Man map at 4196, DM2 start at 5090.

### 2.2 Dark Man 2 ($09)

**Enemies:** $13, $16, $1B, $1D, $28, $2A, $2B, $3B, $3D, $54, $66, $B6. No endgame-only types.

**Boss:** shell code $6A on screen $17 → type **$91 Dark Man 2**.

### 2.3 Dark Man 3 ($0A)

**Enemies:** $12, $13, $1B, $20, $21, $2B, $2E (diagonal lifts, screens 6-7), $3B, $53, $56, $63, $66, $68, $B6.

**$4A/$4B pair** (05:$A53D / $A5FE), screens $0F and $19, at (38,E8) and (68,E8):
- Spawned at y $E8 (below the screen).
- They keep a list at $06C0 of [screen, x, y, $9C] records and call the metatile writer (F:$D8A2 with Y = $9C or 0) as they move.
- So this is a **moving platform drawn into the BG**, carrying its tile with it as it rises and falls by a speed table at 05:$A77D **[?, not seen on screen]**.
- Treat it as a converter gap: tile-writing objects.

**Boss:** shell code $6B on screen $1D → type **$93 Dark Man 3**.

### 2.4 Dark Man 4 ($0B): the crusher, the fake Proto Man, and Dark Man 4

Dark Man 4 is the shortest stage: four one-screen rooms, upward then across, with no checkpoints.

**Screen 0: the crusher** (type **$49**, 1D:$B876, at (80,C8)):
- **Drawing the crusher:**
  - It sets `$1E = $80`, `$23 = 4`, so the engine draws screen 4 (layout $17) into the other nametable a column at a time.
  - It then runs an IRQ split, mode 2 at line $BF (`$99 = 2`, `$9B = $BF`).
  - The upper part of the screen is a spiked structure held up by yellow pillars.
- **Shooting a pillar:**
  - Shooting a yellow pillar (breakable block routine around 1D:$B039, block tables 1D:$B9BB/$B9BE) sets a bit in `$05DC`-`$05DF`.
  - The crusher then lowers the upper layer: `$FA` steps from $00 to $EF, then to $E0, then to $D0, about 16 px per pillar with an ease-in.
  - This is driven by the fixed scroll-lift path (§1.3, room `$29 = $80` = D0CC[$0B]).
- **The kill:** in the run, two pillars brought the spikes onto Mega Man and he died at frame 2379.
- **Open question:** the intended solution (which pillars, and whether the lowered structure is a bridge to the right-hand ladder) is **[?]**: not played through.
- **On restart:** `$05DC` is cleared.
- **The BG layer:** it is screen 4, with collision through C7E7/C7F7[$0B] (below line $C0 use screen 4 **[?]**).

**Screens 1-2:** plain climb.

**Screen 3: the boss room and the Proto Man scene.** The first visit runs about 2460 → 3660 frames:

1. Type **$A2** (03:$A000) at (D4,B4) is the **fake Proto Man**:
   - He sets `$69 = 4` and puts the player in state **$11**: walk to x $84, then state **$12**.
   - He whistles (sfx $2F) **[?]** and shoots: type **$A3** (03:$A26C). Its hit sets `$B0 = $81`, i.e. HP 1.
2. Type **$A4** (03:$A2DF) is the **real Proto Man**:
   - He drops in at the left (sfx $30 **[?]**).
   - Player state **$13** refills HP.
   - It also patches the nametable from the 1B:$8F7F records (the wall breaks), with type $42 explosions and sfx $2B.
3. The fake turns into the $B3 boss shell and then type **$98 Dark Man 4**. Music $0A.

**On a retry** with `$69 == 4` (fixed restart into room 3):
- Type $A2's init sees `$69 == 4` and becomes the $B3 shell at once (sub $47).
- F:$D474 re-applies the 1B:$8F7F wall patches.
- So the scene plays once per visit.

**After Dark Man 4 dies:**
1. Victory state $18 → **$14** (1B:$898B): walk to x $38, then state $10, then thread restart.
2. → L8860 with `$6C = $0B` → **L9331**, the Wily reveal scene (§5.3).

### 2.5 Wily 1 ($0C)

**Enemies:** $1B, $2B, $31, $3D, $3E, $56, $5D, $60, $66, $68, $B6.

**Screen $11: the descending ceiling** (type **$0F**, 05:$A37C):
- It sets `$1E = $80`, `$23 = $1C`: the engine draws screen $1C (a pink-machinery ceiling) into the other nametable.
- It then turns on an IRQ split at line $CF (`$99 = 1`, `$78/$79 = $40/$23`).
- From then on the upper layer (the ceiling with pistons) moves vertically over the static floor of room 10 (screens $11-$15, a five-screen horizontal room).
- In the run (teleported to screen $11) the layer was visibly moving up and down **[?: exact pattern — it may follow the camera]**.
- F:$C6DB and F:$C7AA have stage-$0C cases for this layer.

**Boss: Big Pets**, on screen $1B (room 15):
- Types **$4F** (02:$A000), **$71** and two **$7A**.
- IRQ mode 7, line $80.
- Death type **$AD** (0A:$A053):
  - BG palettes go black;
  - a $30 explosion spawner runs;
  - the sprite palette strobes for 128 frames;
  - then victory state $18 → $10.
- Big Pets ignores buster hits on the HP clamp in my runs. The type poke was used instead.

**Runs:** victory at 9754, W2 start at 11068.

### 2.6 Wily 2 ($0D)

**Enemies:** $17, $20, $3D, $50, $56, $5D, $63, and **$9E** (1D:$99FE, 12 of them on screens 5-$0E). $9E waits until the player is within $40 px, then becomes the next state and/or type $9F (1D:$8CBC). On screen these are spiked mines on magenta valve wheels in the flooded pipe room 2 (screens 4-11).

**Room 2 is underwater:** bubbles and lower gravity. As in Wave Man's stage this is a tile attribute, not an object **[?]**.

**Boss: Circring Q9**, type **$7C** (02), on screen $18:
- IRQ mode 5, line $BF.
- Death type $AD as for Big Pets.

**Runs:** victory at 12154, W3 start at 13380.

### 2.7 Wily 3 ($0E): approach, the teleporter hub, the refights, the Wily Press

**Room 0** (screens 0-2) is a short walk:
- Placed items $B6 sub $72/$73 on screen 0.
- A turret $64.
- A **pad** (type **$AF**, 03:$A41D) on screen 2 at (D0,B0) that sends the player to the hub.

**Pads (type $AF, code $70, sub $6A):**
- When touched, a pad stores its index × 4 in `$6A` and puts the player in state **$15** (1B:$89F3): teleport out.
- The destination comes from 1B:$8FBB[`$6A`]: screen, room, x, landing y.
- State **$16** (1B:$8A39) then drops the player in.
- The pad positions come from 03:$A47B: [screen, x, y] per pad.

**The hub** is room 1, screen 3. It has 9 pads:

| x \ y | $30 | $70 | $B0 |
|---|---|---|---|
| $20 | Gravity | Wave | Stone |
| $80 | **Exit** (Wily Press) | Gyro | Star |
| $E0 | Charge | Napalm | Crystal |

- Pads 1-8 lead to **arenas** on screens 8-15, room 4, x $20, landing y $B4.
- Each arena is drawn from its Robot Master bank's boss room: block bank D793[screen] = 0-7, layout from bank $0E's $A900.
- Each arena has a $B3 shell with the Robot Master's own code $62-$69 at (D8,00).
- The arena-to-boss mapping follows the pads (screen 8 + pad − 1): code $65 on screen 8, $67 on 9, $62 on $0A, $64 on $0B, $69 on $0C, $63 on $0D, $68 on $0E, $66 on $0F.
- Music $0A, as in the original fights.

**Refight end:**
- On stage $0E a beaten refight boss's death $B4 (0A:$A129) does not give a weapon. It turns into the **return orb**, type **$B0** sub $74 (03:$A4A3).
- Touching the orb sets `$6B |= $F2B2[screen & 7]` and puts the player in state **$17** (1B:$8A5E): HP refill to $9C with sfx $26.
- The player then beams back to the hub, at the position from 1B:$8FE3/$8FE4[screen & 7], through F:$D460.

**Hub load** (F:$D311's end, stage $0E and `$F9 == 3`) calls bank $0B $8000:
- For every set bit of `$6B` it writes nametable packets that close that pad (template 0B:$80AB, PPU addresses 0B:$80CD) and sets its bit in the spawn bitmap `$0100`, so the pad does not spawn.
- When `$6B == $FF` it opens the exit:
  - nametable packets 0B:$80E5;
  - solid/patch records 0B:$812C written to `$06BF`.

**The Wily Press:**
- The exit pad (x $80, y $30) goes to screen 4, room 2: the **Wily Press**, type **$A0** (02:$A61A) at (80,18).
- IRQ mode 5, line $BF. Object y is offset by `$79` (F:$C6DB).
- Death type **$AC** (0A:$A000) spawns $AD, then victory → state $10.
- In my runs the Press crushed the player as soon as the fight started. I did not finish it legitimately.
- Death in the Press room restarts at the hub (checkpoint 2 = screen 3, room 1, record $12).
- The checkpoint record keeps the pads already won, because `$6B` survives death. `$6B` is cleared only by game over (§4.4).

**Runs:**
- Pad on screen 2 at 14023; hub at 14035.
- Charge Man's pad at 14168, then the arena with music $0A.

### 2.8 Wily 4 ($0F): Wily Machine 5, the Wily Capsule, Dr. Light's cage, the collapse

**Rooms 0-4** (screens 0-6) are a short approach: crawling cannons $9C on screens 1 and 5, and a turret $64 on screen 2.

**Room 5 = screen 7: Wily Machine 5**, type **$A5** (04:$A000) at (98,87):
- Its own intro freezes the player (state $19). Part $B2 is in slot 9.
- IRQ mode 5, line $BF.
- **The death chain**, all in the same room:
  1. $A5 → **$A9** (04:$A23A): the machine breaks up and explodes. Frame 14130 in the run.
  2. **$AA**, the **Wily Capsule** (Wily's dome craft, slot 8): it fades in, the player is frozen (state $19) and refilled, music **$16**. Frame 14318; the fight starts around 14458.
  3. On the Capsule's defeat → **$C0** (0A:$A1F8):
     - it spawns type **$BA** (0D:$A09C), the kneeling Wily **[?]**;
     - it loads the white-flash sprite palette 0A:$A3F8 with sfx $F1;
     - it sets player state **$1C**.

**Room 6 = screens 8-10: the final sequence.** These are player states run by bank $1B, about 2440 frames from the Capsule's death to the ending:

| State | Code | What (run frame) |
|---|---|---|
| $1C | 1B:$8B64 | Wily begs at the right on a black screen. Mega Man walks to x $2C. Then: room 6 (`$29 = $26`, `$2A = 3`), palette 1B:$8FF3, `$05F3 = $9A`, music $4A (14470 → 14844). |
| $1D | 1B:$8C03 | Mega Man walks right through the green room to screen $0A x $80. Wily runs ahead. Dr. Light's cage (type **$B9**, 0D:$A000, slot 8) comes down at the right (15452), music $15 (15502). |
| $1E | 1B:$8C59 | Mega Man jumps up to the cage (15757). |
| $1F | 1B:$8D04 | Lights out: the BG fades to dark (15811), music $4A. When the light returns, Dr. Light stands beside Mega Man and Wily is on the floor at the right. Then it draws screen $0B (`$23 = $0B`) into the other nametable. Spawns 12 type $2F explosions (positions 1B:$9007). IRQ mode 5 at $BF with `$7A = $23` (16108). |
| $20 | 1B:$8D7B | The castle collapses: the ceiling layer scrolls down over the room with a shake. Waits for the object at `$04F8` (16108 → 16701). |
| $21 | 1B:$8DEE | Nametable patches from 1B:$901F with type $C1 debris and sfx $2B (16701 → 16790). |
| $22 | 1B:$8E96 | Mega Man walks. When slot `$0510` is empty → state $23 (16906). |
| $23 | 1B:$8ED0 | Goes to the ending: 17:$8000 → bank $0E $A000. Pseudo-stage `$26 = $10` from 17046. |

The roles of the actors in $1E-$22 (who frees whom; whether Proto Man appears to hold the ceiling, as in the
original story) were not checked frame by frame **[?]**. The table gives what the screenshots show.

---

## 4. Flow: deaths, game over, passwords, ending

### 4.1 Progress variables

| RAM | Meaning |
|---|---|
| `$6E` | Robot Masters beaten (bit per stage 0-7). The castle opens at $FF. |
| `$6F` | Castle progress. Bits 0-3 = Dark Man 1-4, bits 4-7 = Wily 1-4. Bit for stage s = `$F2B2[s & 7]`. `$6F = $0F` means Dark Man done; `$7F` means only W4 is left. |
| `$6B` | Wily 3 refight bits: bit = `$F2B2[screen & 7]` of the arena. `$FF` opens the exit. |
| `$6A` | Last pad index × 4 (teleport destination). |
| `$6C` | Stage being played (flow); `$26` is the stage for data. |
| `$69` | Furthest screen reached (checkpoints). DM4 uses `$69 = 4` as "Proto Man scene done". |
| `$68` | Checkpoint record. |
| `$BF` | Lives. |
| `$B0` | HP (bit 7 + 28 = $9C). |

### 4.2 After each boss

| Boss | Signal | Next |
|---|---|---|
| DM1-3 | Death → player state $18 sets the `$6F` bit → $10 (teleport out) | L8860 → Dark Man map (L9272) → next stage |
| DM4 | $18 → **$14** (walk to x $38) → $10 | L8860 `$6C = $0B` → Wily reveal scene (L9331) → Wily map |
| Big Pets, Circring Q9 | $AD palette blackout + explosions → $18 → $10 | Wily map → next stage |
| Refight (W3 arenas) | $B4 → return orb $B0 → state $17 | Hub (`$6B` bit set) |
| Wily Press | $AC → $AD → $18 → $10 | Wily map → W4 |
| Wily Machine 5 | $A9 → $AA (Capsule) in place | — |
| Wily Capsule | $C0 → player state $1C … $23 | Ending (bank $0E) |

### 4.3 Death

Death is player state 7 (a 16-bit timer at `$0468/$0480`). Then:
- One life is taken.
- 17:L859C restarts at the furthest checkpoint of 17:$9169 + 6×stage whose screen ≤ `$69`, otherwise at the stage start.
- DM4 and W4 have no checkpoints: restart from screen 0.
- W3's checkpoint is the hub.

### 4.4 Game over and continue

17:L85E2 runs game over: music $12, then the password/continue screen (L866A, L87B9). On a fortress stage
(≥ 8) the menu has CONTINUE only (cursor x = 4); there is no stage select. Checked in a run from DM4:
- **CONTINUE** restarts **the same stage from its start**: `$69 = 0`, `$6F` kept.
- **`$6B` is cleared.** Every Wily 3 refight must be fought again after a game over (seen: `$6B` $55 → $00).
- L865A refills owned weapon meters to $9C.

### 4.5 Passwords

The password screen is shown at game over (17:L866A/L87B9, music $13). I did not decode what it stores.
It very likely holds `$6E` and the Beat/E-tank items only, with no castle progress, as in MM4 **[?]**. A
password entered at the title would then give stage select with the centre open, and DM1 from the
start.

### 4.6 Ending

Player state $23 → 17:$8000 → bank **$0E $A000**, the ending program. It uses pseudo-stage `$26 = $10`.

| Frame | Event |
|---|---|
| 17046 | Desert scene: Mega Man and Dr. Light (and a third figure, white, Proto Man **[?]**) stand on the sand. Wily's skull dome sits on a mesa, then lifts off as a saucer. A red/pink object sits at the bottom right **[?]**. |
| ~17800 | Fade to black. |
| 17818 | Music $0C (ending). A starfield with a blue "window" band starts the cast roll. |
| 18014 → 23814 | `$6C` counts credit pages 0 → $0B, about 460-560 frames each. The cast is "STAFF", then each Robot Master (DWN-033 Gravity Man … DWN-040 Crystal Man) drawn in the window, beamed in, then named with its designer. Then staff names in the window. |
| ~26100 → 27240 | `$6C` → $28: vertical text crawl (planner, object designer, scroll designer, adviser, sound composer …). |
| 27240 → | "PRESENTED BY CAPCOM" with a small Mega Man icon. It stays on screen to the end of the run (34000). |

---

## 5. Cutscenes, in play order

| # | Scene | Where | Frames (run) | Assets |
|---|---|---|---|---|
| 1 | Centre flash on stage select | 17:L8AF1 | 32 | 16 backdrop xor-$3F flashes; centre nametable 17:$8E8F, OAM 17:$8EB1 |
| 2 | Dark Man castle map | 17:L9272 | ~900 to stage load | See §5.1 |
| 3 | Dark Man 4 fake/real Proto Man | Stage $0B screen 3, types $A2/$A3/$A4, player states $11-$13 | ~1200 | §2.4. Actor sprites from MM5's anim banks. Wall patches 1B:$8F7F |
| 4 | Wily reveal (text + saucer + castle) | 17:L9331 | ~3380 | §5.2 |
| 5 | Wily castle map | 17:L92CD / L92FD | ~890 | §5.3 |
| 6 | Wily 1/2 stage end | $AD death | 128 strobe + teleport out | In-stage |
| 7 | Hub pad transit / return orb | Player states $15/$16/$17 | Short | In-stage |
| 8 | Wily Machine 5 → Capsule | $A9 → $AA, state $19 | ~330 | In-stage (boss doc) |
| 9 | Capsule defeat → Wily begs → Dr. Light's cage → lights out → collapse | $C0, player states $1C-$23 | ~2440 | §2.8. Palette 1B:$8FF3, explosions 1B:$9007, patches 1B:$901F, screen $0B of stage $0F |
| 10 | Ending and credits | Bank $0E $A000 | ~10,000 to the final screen | §4.6 |

### 5.1 Dark Man castle map (17:L9272)

1. Palette set via L968A (y = 0). Draw the map screen (DAFC with `$23 = 1`). Music **$0F**.
2. **First visit only** (from stage select; L965D):
   - two 256-frame holds (FF24 with 0);
   - then 8 backdrop flashes (xor $3F) with sfx **$17** (lightning).
3. `$26 = $6C = 8`. OAM from L96CA.
4. L97A3 walks the consecutive low bits of `$6F`. For each one it increments `$26` and draws the leg already travelled (path data 17:$99D6/$99DE).
5. It then switches to the blue map palette 17:$98B6.
6. L9601/L9614: a 60-frame hold with the head-marker animation (tables 17:$9B22/$9B42/$9B43/$9B50).
7. L97EA draws the next leg, 4 dots with sfx **$18** (route) each.
8. A 180-frame hold, then the stage loads.

In the run the map shows in full colour for about 570 frames on the first visit, then blue with the path. From
DM1's end to DM2's start took 4196 → 5090.

### 5.2 Wily reveal after Dark Man 4 (17:L9331; ~4437 → 7820)

1. Black screen, Mega Man standing.
2. Three Wily messages are typed out by L96DB:
   - text pointers 17:$9B7A/$9B7D;
   - PPU $28E4;
   - L9754 is a 60-frame wait after each message, and L976F clears the box.

   The text, read on screen:
   - "You've done well, Mega Man! I never expected you to defeat my powerful Darkman robot!"
   - "Until now I have managed to frame Protoman for my crimes, but now the real Protoman has appeared and spoiled my plan!!"
   - "Dr. Light is a captive in my lab. Come if you dare!! Ha, ha, ha"
3. Wily's saucer (slots 1-3, type $6D) appears and lifts off: the L9400 loop with sfx **$19** (Wily UFO) every 16 frames via L95B6, following the movement script 17:$9935.
4. Vertical scroll: `$FA += 2` up to $F0, revealing the Wily skull castle.
5. L958A → the Wily map (L92FD).

### 5.3 Wily castle map (17:L92CD / L92FD)

- Palette L968A with y = $12. Music **$10**.
- The leg count comes from the high nibble of `$6F`; stage = `$0C` + count.
- Leg drawing and holds are as in §5.1.
- About 890 frames.
- From L9331 the entry is L92FD, which skips the first-visit part.

---

## 6. Porting notes (for `src/mm6_crossover5.c`, or a new `src/mm6_crossover5x.c` as MM4's endgame lives in `mm6_crossover4.c`)

### 6.1 Stage range and ids

- `mm6_crossover5.c` handles stages 24-31 = MM5 0-7. Its per-stage arrays (`s_lay[8]`, `s_chr0[8]`, …) are indexed by `s = k - 24`, range 0-7.
- The endgame needs MM5 stages 8-$0F, so either:
  - grow the arrays to 16 and map k → 8-15, as `mm6x_mm4_stage(k)` does for MM4; or
  - add a separate set.
- **Numbering:** 0-66 are taken, and 67 is the boss rematch room (`MM6X_HUB`).
  - The natural range is **k 68-75** = DM1, DM2, DM3, DM4, W1, W2, W3, W4, with `MM6X_STAGES` 68 → 76 **[?: the coordinator decides]**.
  - Check that nothing assumes `MM6X_HUB` is the last stage.

### 6.2 What `sections()` / `rooms()` and the converter rules break

1. **Two banks per stage.** Every read of $B600/$B200/$AD00-$B100 must use bank27 = F:$D4C2[stage], not `SB(s)`. Rooms, $A900, spawns, $A980 and $A988 stay on bank26.
   - DM4 ($0B → 8) and W4 ($0F → $0E) get garbage tiles otherwise.
   - DM4's layouts $17-$1A are layout numbers *inside bank 8*.
2. **Per-screen bank on W3.** Screens 8-15 take their blocks from banks 0-7 (F:$D793). Their layouts are in bank $0E's $A900[8..15] and index those banks' $B600. The converter's per-page tile fetch needs a per-screen bank.
3. **Boss-pair detection.**
   - W1: stop at room 15 and ignore rooms 16-22 (junk with $00 and odd descriptors).
   - DM4: one boss room, no corridor. Shutter record F:$D231[$0B] has its own layout.
   - W3: no bit-7 rooms at all, and room 3 is $00.
   - W4: no bit-7 rooms. The Machine room is room 5 and the final room 6.
   - Like MM4's Wily 3/4: no MM6 boss doors (`door_page -1`), and a hand-written page plan.
4. **Screens not in any room:**
   - DM4 screens 4/5: the crusher layer and one more.
   - W1 screen $1C: the ceiling layer.
   - W4 screen $0B: the collapse layer.

   These are drawn into the second nametable by objects. MM6 has no second-nametable layer. These must be rebuilt as MM6 layer effects (§6.3) or as sprite overlays.
5. **W3's arenas** use screens 8-15 with room 4 (descriptor $20 parm $80, one screen). The running total says screen 5. Arenas are reached only by pad (`$F9` set by 1B:$8FBB), as in MM4's Wily 3.
6. **No warps** were found in stages 8-$0F **[?]**.
7. Checkpoint triples for DM4, W3 (first) and W4 are zero. Restart from the stage start, except W3's second triple, which is the hub.
8. Within `M4_MAX_PAGES` = 32 the largest stages are:
   - DM3: 30 screens;
   - W1: 28 screens, plus pad/junk;
   - W3: 5 + 8 arenas = 13.

   No stage needs more than 32 pages.

### 6.3 Set pieces the converter does not have

| Set piece | Stage | MM5 mechanism | MM6 port idea |
|---|---|---|---|
| Crusher with breakable pillars | DM4 screen 0 | Type $49: second nametable + IRQ split at $BF + scroll-lift path, `$05DC` bits | A BG layer moved by mod code, or a hand-drawn page with a descending sprite/tile crusher. Needs the intended solution first **[?]** |
| Fake/real Proto Man scene | DM4 screen 3 | Types $A2/$A3/$A4, player states $11-$13, wall patches 1B:$8F7F | New in-stage scene actors (as MM4's Cossack 4 rescue) |
| Appearing blocks over spikes | DM1 $11-$12 | Type $4C | MM6 has appearing-block objects; map to them if the timing table fits **[?]** |
| BG-tile moving platforms | DM3 $0F/$19 | Types $4A/$4B write metatiles | A sprite platform |
| Descending ceiling | W1 screen $11 room 10 | Type $0F: second nametable + IRQ split at $CF | Layer effect, as MM4's Cossack 1 split / MM6's own raised-floor code **[?]** |
| Underwater pipes and wheel mines | W2 room 2 | Tile water; type $9E | MM6 water tiles; mines as an enemy |
| Teleporter hub, pads, return orb | W3 | $AF, $B0, states $15-$17, 0B:$8000 hub patch | Reuse the MM4 Wily 3 hub port (MM4 doc §6.5) with MM5's pad table |
| Wily Press | W3 screen 4 | $A0, IRQ mode 5 | Boss doc |
| Machine → Capsule in one room | W4 screen 7 | $A5 → $A9 → $AA → $C0 | Boss doc; the room must stay loaded between the two fights |
| Cage, lights out, collapse | W4 screens 8-$0B | Player states $1C-$22 | Cutscene (§6.6) |

### 6.4 IRQ effects

| Stage | Mode / line | Purpose |
|---|---|---|
| DM4 screen 0 | Mode 2, $BF | Crusher layer |
| W1 screen $11 | Mode 1 (`$99 = 1`), $CF | Ceiling layer |
| W1 boss | Mode 7, $80 | Big Pets |
| W2 boss | Mode 5, $BF | Circring Q9 |
| W3 Press | Mode 5, $BF | Press, y offset `$79` |
| W4 Machine | Mode 5, $BF | Wily Machine 5 |
| W4 collapse | Mode 5, $BF, `$7A = $23` | Collapse layer |

The `$99` modes index the IRQ handler table described in MM5_ENEMIES_0-3.md 1.12.

### 6.5 Wily 3: the refight hub

- It works like MM4's Wily 3 hub (MM4 doc §6.5), with these MM5 data points:
  - pad positions 03:$A47B;
  - destinations 1B:$8FBB;
  - return points 1B:$8FE3/$8FE4;
  - close/open packets 0B:$80AB/$80CD/$80E5/$812C;
  - `$6B` bits from $F2B2.
- Arenas reuse each Robot Master's boss room from banks 0-7. Those are the same rooms `mm6_crossover5.c` already builds as the last page of stages 24-31.
- The crossover could therefore point each pad at the existing boss-room page data instead of converting it again.
- The crossover already has its own rematch room (`MM6X_HUB`, mm6_hub.c), which also covers MM5's Robot Masters. Whether W3 keeps its own pad hub or routes through the shared one is a design choice for the coordinator **[?]**. In the original, only W3's hub refights count towards opening the Press.
- Game over clears `$6B` (§4.4).

### 6.6 Cutscene re-implementation list

| # | Scene | Source | Assets read from the ROM at run time | Effort |
|---|---|---|---|---|
| 1 | Centre flash (stage select) | 17:L8AF1 | 17:$8E8F, $8EB1 | Small, on the MM6 select hook |
| 2 | Dark Man map | 17:L9272/L965D/L97A3/L97EA | Map screen (DAFC `$23 = 1` in the flow bank's stage set), palettes via L968A (y = 0) and 17:$98B6, path 17:$99D6/$99DE, marker tables 17:$9B22-$9B50, OAM L96CA | Medium |
| 3 | DM4 Proto Man scene | 03:$A000/$A26C/$A2DF, 1B states $11-$13 | Actor anims, patches 1B:$8F7F | Medium-large |
| 4 | Wily reveal | 17:L9331/L96DB/L9400 | Font + text 17:$9B7A/$9B7D, saucer type $6D sprites, script 17:$9935, castle screen | Large (teletype + saucer + vertical scroll) |
| 5 | Wily map | 17:L92CD/L92FD | Palette L968A (y = $12) | Medium (shares 2) |
| 6 | Capsule defeat → cage → collapse | 0A:$A1F8 ($C0), 0D:$A000 ($B9), 0D:$A09C ($BA), 1B:$8B64-$8ED0 | Palettes 0A:$A3F8, 1B:$8FF3; explosions 1B:$9007; patches 1B:$901F; stage $0F screen $0B | Large: in-stage actors + second-nametable collapse |
| 7 | Ending + credits | Bank $0E $A000 (pseudo-stage $10) | Its own CHR/screens/credit tables (not traced) | Large. Replaying bank $0E in an MM5 core may be cheaper than rewriting it **[?]** |

**Music** (track names from MM5_MUSIC.md):

| Track | Use |
|---|---|
| $08 | Dark Man stages |
| $09 | Wily stages |
| $0A | Bosses and refights |
| $0F | Dark Man map |
| $10 | Wily map |
| $16 | Wily fight (Capsule) |
| $4A | Escape (after the Capsule, collapse) |
| $15 | Dr. Light's cage |
| $0C | Ending |
| $12 | Game over |
| $13 | Password |

**Sfx:**

| Sfx | Use |
|---|---|
| $17 | Lightning (map) |
| $18 | Route dot |
| $19 | Wily UFO |
| $2B | Destroyed (wall patches, debris) |
| $26 | Refill (return orb) |
| $2F/$30 | Proto Man whistles **[?]** |
| $39 | Appearing block |
| $F1 | Capsule death flash **[?: $F1 is in the stop range; may be a stop command]** |

### 6.7 Budget notes

- **PRG banks:** all 32 MM5 PRG banks are already in the cart (MM6X_MM5_FIRST, 381-412), so stage data and scene code are reachable at run time.
- **New converted banks:** the endgame stages need new TSA/map and BG CHR banks, like the Robot Master stages (`MM6X_MM5_TSA_FIRST`/`MM6X_MM5_STCHR_FIRST` cover stages 0-7 only).
- **Hooks:** about 4 scene hooks (two maps, reveal, final scene) + DM4 scene + pad transit + ending.

---

## Unconfirmed items

- Whether stages 8-$0F have any $A9E0 warps.
- DM4 crusher solution. Also what screen 5 (layout $1A) is for.
- Type $5C (DM1).
- The motion pattern of the $4A/$4B platforms (DM3) and of the W1 ceiling.
- Whether W2 water is by tile.
- D301 meaning.
- Who is who in the final sequence ($1E-$22) and in the ending's first scene.
- Password content.
- The bank $0E ending program's internals.
- The sfx ids of the Proto Man whistles.
- The Wily Press was never beaten legitimately in a run (it crushed the player at once). W3 → W4 was reached by poking `$6F = $7F`.
