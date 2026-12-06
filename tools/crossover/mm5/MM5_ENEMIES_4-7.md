# MM5 enemies and stages 4-7 (Star, Charge, Napalm, Crystal)

**Stage order = MM5 stage id order ($26): 4 Star Man, 5 Charge Man, 6 Napalm Man, 7 Crystal Man. The stage bank equals the stage id and is mapped at $A000 (fixed $FF3D/$FF43).**

Machine-readable data: `mm5_stage4-7.json` (same structure and keys as `mm4_stage4-7.json`; differences listed in section 1). ROM: Mega Man 5 (USA).nes (MMC3, 256 KB PRG + 256 KB CHR-ROM). **All file offsets include the 16-byte iNES header**: PRG bank n, CPU address a -> 16 + n*0x2000 + (a & 0x1FFF); fixed banks $1E ($C000-$DFFF) and $1F ($E000-$FFFF). CHR-ROM 1 KB bank k -> 16 + 0x40000 + k*0x400. Bank:address references below are 8 KB PRG banks ("1C:$809D"; "fixed $D0FC" = bank $1E/$1F).

Engine rules (coordinates, y sign, gravity, probes, contact/weapon range tables, damage lookup, tink, i-frames, death, drops, RNG) are in R1's `MM5_ENEMIES_0-3.md` / `mm5_stage0-3.json` engine{}; this file only adds what stages 4-7 need (section 2). Weapon ids and names follow R4's `MM5_WEAPONS.md` section 1.2. Sources: my own disassembly of banks $00, $05, $0A, $0B, $17, $1B, $1C, $1D, the fixed banks and stage banks $04-$07 (the lsmmega disassembly leaves most of these as raw .bin); lsmmega `constants/tsa.asm` and `track.asm` for names.

## 1. Format notes

- **objects**: stage bank $AA00 screen / $AA80 x / $AB00 y / $AB80 code, ended by screen $FF; index = list position (= $0100 killed-bit index). Codes < $C0 select a bank $1B parameter row; codes >= $C0 are commands (type null, see commands). sub_type = spawn anim (kept for MM4 key compatibility).
- **rooms**: rooms = MM5 scroll rooms ($A950[r] config: low 5 bits extra screens, bit5 horizontal, bit6 entered going down, bit7 entered going up; $00 ends). $A968[r] param: bit7 boss shutter room, bit6 may backtrack, low 6 bits = room palette record (bank 0 $809E + (n-1)*8, applied on every room change and at stage start by the stage hook bank0 $8000 via fixed $F32D). bg_palette = BG palette in force after the room record and the room's commands (forward path); bg_palette_on_entry = before its commands. pal_anim = 4 pal-anim slots. sprite_palettes = SP0-SP3 (SP0/SP1 fixed $D4B2; SP2/SP3 colours 1-3 from the room record). bg_chr = MMC3 R0/R1 ($EA/$EB). collision_types = counts of metatile attribute & $F0 over the room screens.
- **types**: keyed by MM5 type id (hex). Children (projectiles/parts) are real MM5 types with parent/parents. weapon_damage: buster = 1 if the bank-0 table byte is nonzero (uncharged/half charge = 1 damage, full charge $5B=$0E = 3 damage; see engine notes); other weapons = weapon id w table byte & $7F, keyed by R4 weapon names (format.weapon_ids, MM5_WEAPONS.md 1.2: $32 ids 1 Water Wave, 2 Gyro Attack, 3 Crystal Eye, 4 Napalm Bomb, 5 Super Arrow, 6 Power Stone, 7 Gravity Hold, 8 Charge Kick, 9 Star Crash, A Rush Coil, B Rush Jet, C Beat); weapon_damage_raw keeps bit 7 (weapon_damage_special says what it means). Damage 0 = tink or pass (R4 deflect rules). hitbox = 2 x buster weapon range = [2*(F0F1[s]-5), 2*(F0B1[s]-10)] (contact_range = [F0F1,F0B1][shape&$3F], strict <).
- **frames**: frames.sequence: one entry per (anim, phase): mm5_anim = anim id in the type's anim bank (fixed $E33B[type]: B at $8000, B+1 at $A000); state = phase; frame_id = sprite record id; duration = descriptor duration+1 frames; sprites x,y = offsets from the object origin in the unflipped (left-facing) layout (facing right = hflip: x -> -8-x, attr EOR $40; vflip likewise for y); tile = file offset of the 16-byte tile; chr = sprite tile id (PPU $1000 + chr*16); hflip/vflip from attr bits 6/7. Tile bank: record byte 0 = the 1 KB bank claimed for the tile group (tile>>6) of the record's first tile; group 3 tiles in a group-2 record use bank+1 (the $EF = $EE+1 default); group-1 tiles are the weapon bank $ED (tile null). end = true for record id 0 (object deleted).
- **Keys that differ from MM4**: `mm5_anim` replaces `mm4_anim` in frames.sequence (gen_enemy_data.py reads `mm3_anim`/`mm4_anim`; it needs `mm5_anim` added). `mm5_id` replaces `mm4_id`. weapon_damage keys are MM5 weapon names. New per-room keys: `param`, `palette_record`, `bg_chr` (MMC3 R0/R1), `chr_anim`, `may_backtrack`. New per-type keys: `weapon_damage_raw`, `weapon_damage_special`, `sprite_chr_banks`, `mm6`, `hitbox_note`. `sub_type` in objects = the spawn anim (MM5 has no sub-type byte; kept so MM4 tooling finds a value).
- **hitbox** = 2 x the buster weapon range = [2*(F0F1[s]-5), 2*(F0B1[s]-10)], s = shape & $3F (fixed $F0F1/$F0B1 contact half-extents vs the player, strict <, minus the buster size $F145/$F131[0] = 5/10). Same definition as the MM4 files.

## 2. Engine facts used by stages 4-7 (read from code)

- **room_palette_hook**: bank 0 $8000 (called through fixed $F32D on every room change: $CB9C right, $CC79 left, $CE93 vertical, and at stage start $D3F0): $A968[room] & $3F = n; if n: record bank0 $809E + (n-1)*8 = [flag, SP2 c1-c3, EB (0 = keep), SP3 c1-c3]; flag bit7 -> load BG set (flag & $0F) = 16 colours from stage $A988 + 20*set and 4 pal-anim programs from $A998 + 20*set (timers reset). Then $0610 = $0620 and $18 = $FF (upload). Stage $0E (Wily) has its own path at $8296.
- **start_visuals**: fixed $D36D-$D39C: BG palette and pal-anim from stage $A988/$A998 (set 0), $EA/$EB from stage $A980/$A981, then the room-0 hook. Sprite palettes from fixed $D4B2; SP0 colours replaced by the weapon palette bank 1 $854B + cursor*4.
- **commands**: spawn codes >= $C0 (bank 1B $9916): see stage.commands; they fire when the spawn window reaches their screen/x like objects (uncertain: re-fire on backtrack).
- **sprite_chr**: $EC-$EF -> MMC3 R2-R5 (1 KB each at $1000/$1400/$1800/$1C00). Every frame $EC/$EE/$EF are freed ($FF); $ED = weapon bank (bank1 $85F1[cursor]). Each drawn record claims the register for its first tile's group with record byte 0; a record whose group register already holds another bank is skipped that frame. After drawing, $EF = $EE+1 if still free; if $74 set, $EE = $28. So sprite CHR is per object, not per room: each type's banks are in types[].sprite_chr_banks.
- **bg_chr**: R0/R1 ($EA/$EB, 2 KB each). Changed by commands with X >= $10 (bank 1B $9E56/$9E57 pairs), room palette records (EB only), checkpoint records, CHR-anim programs (fixed engine, descriptors $DDB3/$DDBB) and the Charge drop (EB = $F0).
- **despawn**: fixed $DFC3 per object per frame: page != camera page -> deleted unless flags bit3 (then kept while |dx| < $30 px); y page > 0 -> deleted; y page < 0 kept only if y >= $80; types $4A $4B $78 $AB $BA are never deleted this way. Deletion sets $0438 = $FF, so the list entry respawns when its screen comes back into the window.
- **killed_flags**: Only items set their bit in $0100 (fixed $F297, called from 1D:$AE1F, B6 pickup). Enemies always respawn.
- **damage**: bank 1C $809D: d = bank(w) $A800[type] (w = $32; w = $0C uses bank 0 unless $10 == 1). Buster (w 0): table nonzero -> damage 1, or 3 when $5B (charge) = $0E; a full-charge shot pierces (is not consumed) if the enemy had < 4 hp before the hit (1C:$81F3). Water Wave (1) / Star Crash (9) with bit7 -> the target (an enemy projectile) is deleted outright. d = 0 -> tink (shot becomes type $46, sound $1E) with exceptions (Water consumed, Gravity Hold/Charge Kick no effect, Napalm consumed only vs $72, Beat returns; R4 MM5_WEAPONS.md). Hit: stun $05B8 = 8, sound $2A, hp -= d; hp <= 0 -> death transform 1C:$87C3[type] or type $B8 explosion (anim $42, sound $2B); a Gravity Hold (7) kill turns it into type $C6 + (anim bank - $12)/2 falling upward (1C:$8257, R4).
- **player_start**: fixed $DE3A: x $80, state $08 (bank 1B $8539): anim $1A, y 0, falls 8 px/f without terrain until y >= $70, then with terrain probe 0; landing sound $2D, state 0.
- **gravity**: $A1 = $40 (0.25 px/f^2) set at fixed $DDED; fixed $E9B7 normal gravity (clamp -7), $E9E1 reversed (clamp +7); player skips gravity while $52 != 0 (water rule).
- **Spawning** (bank 1B $988A): list entries are offered as the camera window passes them (cursor $AD/$AE seeded from stage $AC00[screen]); an entry is skipped if a live slot (8-$17) holds its index ($0438) or its killed bit is set in $0100 (mask fixed $F2B2). Free slot: fixed $F15F/$F16F (scan from 8 up). Parameter row: $0528 = flags & $7F, type, shape $0408, anim (fixed $EA98), face the player (fixed $EC16), hp $0450, x speed from the velocity index, yvel FF.00 (fixed $EA1E), all AI vars 0; flags bit7 clear -> hflip set from the facing (fixed $EC30).
- **Commands** (codes >= $C0, bank 1B $9916): i = code & $3F, X = $9DB2[i], A = $9DE2[i]. X bit7 -> CHR-anim program X&$7F ($05D0). X >= $10 -> BG CHR pair $9E56/$9E57[X] into $EA/$EB. A bit7 -> pal-anim slot X = A. Else record $9E12 + A*4 = [X2, c1, c2, c3]: colours into BG row X>>2 (working $0601+X and base $0621+X); X2 > 0 also loads CHR pair X2, X2 < 0 sets the backdrop colour X2 & $3F.
- **Pal-anim engine** (fixed $DB74): 4 slots $05F0 (program | $80); descriptor $DD21 + $DD01[prog] = [last step, delay, frame ids...]; frame id N writes 3 colours from fixed $DC26 + 3N into BG row = slot (colours 1-3); id 0 stops. **CHR-anim engine**: descriptor $DDBB + $DDB3[k] = [last, delay, register index, banks...] -> $EA + register index.
- **Checkpoints** (bank $17 $9169 + stage*6 + k*3 = [screen, room, restart record]): reached when the max screen $69 >= screen. Restart record (bank $0B, pointer $8194/$81A8[rec]) = [EA, EB, unused, CHR-anim program, 16 BG colours, 4 pal-anim programs]; the room hook runs after it.
- **Gravity / water**: see r2_engine_notes.gravity and the Star Man gimmicks.

### MM6 comparison (what can be reused)

MM5's object engine is NOT MM6's. MM6 (MM6_OBJECT_NOTES section 1) has 23 slots with stride $17 arrays at $03A0, coroutine AI ($0413/$042A resume address), y velocity + = down, class<<4|damage in $0583 and CHR-RAM uploads per page. MM5 has 24 slots with stride $18 arrays at $0300, AI pointers $0588/$05A0 dispatched from bank 1C (bank 1C $86C3/$88C3/$8993), y velocity + = up, damage tables per weapon bank at $A800, and CHR-ROM bank claims per sprite record. A byte search of the MM6 ROM for MM5's object-flag store (9D 28 05) finds nothing. No enemy AI routine of stages 4-7 is byte-identical in MM6, so every type needs a C port.

- Stage geometry: MM5 metatile/attr/block/layout tables (8x8 blocks of 2x2 metatiles, attr high nibble collision) convert like MM4's; collision enum maps 1:1 to MM6 classes except foreground ($60) and the conveyors ($50/$70 at 0.5 px/f).
- Split-screen set pieces (Star water bob, Charge parallax, Napalm band): MM6 split layer (MM6_OBJECT_NOTES section 10) as used for MM4 Dust/Dive/Ring.
- Palette animation and CHR animation: MM5 descriptors are simple (frame lists of 3 colours / 1 KB banks); MM6 is CHR-RAM, so CHR animation becomes tile uploads of the two 1 KB MM5 banks (or two pre-uploaded copies).
- Water physics: MM6 has water; Star Man's whole stage should run the player in MM6 water physics (check that MM6's rule matches gravity-on-1-in-3-frames).
- Sprite frames: MM5 CHR-ROM tiles can be uploaded to MM6's $A0-$FF region per type (each type uses 1-2 1 KB banks, see sprite_chr_banks).

Collision attribute nibble (stage $B100[metatile] & $F0; lsmmega tsa.asm enum) in these stages:

| value | MM5 meaning | MM6 |
|---|---|---|
| $00 | background (air) | air |
| $10 | wall (solid) | wall |
| $20 | ladder | ladder |
| $40 | ladder top (one-way) | ladder top |
| $50 | glide_right = conveyor: player carried right 0.5 px/f (bank 1B $9662: $39 = 1, speed $3B.$3A = 00.80 = 0.5 px/f) | conveyor right |
| $60 | foreground: walkable air, but the player is drawn behind the BG while overlapping it (bank 1B $9795, probes $18/$19 every 4th frame) | air + behind-BG priority |
| $70 | glide_left = conveyor left 0.5 px/f ($39=2) | conveyor left |
| $F0 | spikes (instant death) | spike |

## Stage 4: Star Man (bank $04, music $03 = track_starman)

Star Man: 23 screens (0-22) in 12 rooms. Horizontal start (0-2), a downward-entered horizontal run 3-6 and 8-11, vertical drops, the water-bob section with the bobbing platforms (screens 17-19, controller $09 on screen 17), boss corridor 21 (shutter room 10) and boss room 22 (room 11). Whole-stage water (low) gravity for the player.

Gimmicks:

- Whole-stage water physics: bank 1B $96E5: when $27 (art bank, = $D4C2[stage]) is 4, $10 = $53 = $80 every frame (player "in water") -> fixed $E9B7 skips the player's gravity unless the 3-frame counter $52 is 0, i.e. gravity applies on 1 frame in 3 (avg 0.083 px/f^2 instead of 0.25). Enemies keep normal gravity. No splash (state never changes). The art bank is 4 only in Star Man's stage (and Wily stages reusing its art, not traced).
- Water-bob section (type $09, screen 17): IRQ mode 1 split at line $9F; BG above the split is offset by $FA (object y, 0.5 px/f, reverses every 128 frames). Platforms $48 and catapults $3E add -$FA to their y. Terrain probes add $FA (fixed $C71D adc $FA; uncertain exact probe path).
- Meteor rain (type $38 controller on screen 1): meteors $39 fall at 3.0 px/f, max 3 live.
- BG CHR swap at screen 4 (command $D4: R0/R1 = $90/$F8).
- Bubble blocks: invisible spawners $24 on screens 17-19 lift type $25 blocks (rise 5 px/f for 25 frames, then sink 1 px/f).

Tables (stage bank $04, file offsets): screen->layout $A900 (0x08910); rooms $A950 (0x08960); room param $A968 (0x08978); start BG CHR $A980/$A981 (0x08990); palette sets $A988 + 20*set (0x08998); warps $A9E0 (0x089F0, empty); spawn $AA00/$AA80/$AB00/$AB80 (0x08A10); screen start index $AC00 (0x08C10); metatile tiles $AD00/$AE00/$AF00/$B000 (TL/TR/BL/BR, 0x08D10); metatile attr $B100 (0x09110, low 2 bits palette, high nibble collision); blocks $B200 + 4*block (0x09210, 2x2 metatiles); layouts $B600 + 64*layout (0x09610, 8x8 blocks, row 7 shows its top half); weapon damage slice $A800 (0x08810, this bank = weapon id 4's table).

BG CHR at start: R0 = $90 (file 0x64010), R1 = $92 (file 0x64810) (stage bank $A980/$A981 -> $EA/$EB (MMC3 R0/R1) at stage init (fixed $D394)). Start BG palette 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15; start pal-anim -- -- -- --. Sprite palettes at start: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 37 27 / 0F 0F 20 26 (SP0/SP1 fixed $D4B2, SP0 colours = the weapon palette; SP2/SP3 colours 1-3 from the room-0 palette record).

Start: screen 0, room 0, x $80, $08 teleport in (bank1B $8539); y starts 0, yvel -8 px/f (8 px/f down), no terrain until y >= $70, then terrain probe 0 until landing; landing sound $2D; then state 0. (fixed $DE3A ($0330 = $80, state $30 = 8))

Checkpoint 1: reached at screen 8 -> restart screen 8, room 3, record 7 (bank0B $824D, file 0x1625D): BG CHR $90/$F8, CHR anim $00, BG palette 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15, pal-anim -- -- -- --. Source bank17 $9181 (file 0x2F191); record bank0B $8194/$81A8+7.

Checkpoint 2: reached at screen 21 -> restart screen 21, room 10, record 7 (bank0B $824D, file 0x1625D): BG CHR $90/$F8, CHR anim $00, BG palette 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15, pal-anim -- -- -- --. Source bank17 $9184 (file 0x2F194); record bank0B $8194/$81A8+7.

Boss door: shutter room(s) [10, 11] ($A968 bit7). Open on entry: fixed $D0FC (room entry, $A968 bit7), record fixed $D231 + stage*8 (file 0x3D261): PPU $22DE, attr index 47 pos 3, patterns $C0 $C0 $C1, 3 steps x 4 frames, sound $25. Close after the scroll: fixed $D16B (after the scroll into the room, unless player page == $D301[stage] = 0), record fixed $D2B1 + stage*5 (file 0x3D2D5): PPU $2241, attr index 32 pos 2, pattern $0A. pattern drawing in $D829/$D8C7 not decoded tile by tile (R1 owns the shared door format). Boss room = the last room (param bit7 too; the $B3 intro object sits on its screen).

Warps: none (stage $A9E0 warp list is empty (first byte $FF) for stages 4-7). Terminator ($00 config) after room 11; main path = 23 screens.

### Rooms

| room | screens | config | scroll | param | door | layouts | palette record | BG palette (after commands) | pal-anim | SP2 / SP3 | BG CHR R0/R1 | CHR anim | collision |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-2 | $22 | horizontal | $1D |  | 0 1 2 | #29 00:$817E | 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15 | -- -- -- -- | 0F 0F 37 27 / 0F 0F 20 26 | $90/$92 | -- | $00:572 $10:148 |
| 1 | 3-6 | $63 | horizontal, vertical, entered going down | $2D |  | 3 4 5 6 | #45 00:$81FE | 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15 | -- -- -- -- | 0F 0F 20 29 / 0F 0F 20 16 | $90/$F8 | -- | $00:507 $10:440 $F0:13 |
| 2 | 7-7 | $40 | vertical, entered going down | $1C |  | 7 | #28 00:$8176 | 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 2A | $90/$F8 | -- | $00:138 $10:100 $F0:2 |
| 3 | 8-11 | $63 | horizontal, vertical, entered going down | $1C |  | 8 9 10 11 | #28 00:$8176 | 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 2A | $90/$F8 | -- | $00:352 $10:556 $20:6 $F0:46 |
| 4 | 12-12 | $80 | vertical, entered going up | $0A |  | 12 | #10 00:$80E6 | 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15 | -- -- -- -- | 0F 0F 20 2A / 0F 0F 20 27 | $90/$F8 | -- | $00:109 $10:113 $20:9 $40:1 $F0:8 |
| 5 | 13-13 | $A0 | horizontal, vertical, entered going up | $2D |  | 13 | #45 00:$81FE | 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15 | -- -- -- -- | 0F 0F 20 29 / 0F 0F 20 16 | $90/$F8 | -- | $00:99 $10:125 $20:2 $40:1 $F0:13 |
| 6 | 14-14 | $20 | horizontal | $1F |  | 14 | #31 00:$818E | 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15 | -- -- -- -- | 0F 0F 37 26 / 0F 0F 20 21 | $90/$F8 | -- | $00:212 $10:24 $F0:4 |
| 7 | 15-16 | $21 | horizontal | $1C |  | 15 16 | #28 00:$8176 | 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 2A | $90/$F8 | -- | $00:424 $10:48 $F0:8 |
| 8 | 17-19 | $22 | horizontal | $24 |  | 17 18 19 | #36 00:$81B6 | 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15 | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 10 | $90/$F8 | -- | $00:660 $10:24 $F0:36 |
| 9 | 20-20 | $20 | horizontal | $1F |  | 20 | #31 00:$818E | 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15 | -- -- -- -- | 0F 0F 37 26 / 0F 0F 20 21 | $90/$F8 | -- | $00:142 $10:86 $F0:12 |
| 10 | 21-21 | $20 | horizontal | $80 | y | 21 | -- | 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15 | -- -- -- -- | 0F 0F 37 26 / 0F 0F 20 21 | $90/$F8 | -- | $00:64 $10:176 |
| 11 | 22-22 | $20 | horizontal | $B7 | y | 22 | #55 00:$824E | 0F 20 23 13 / 0F 2C 1C 01 / 0F 20 10 1A / 0F 38 28 15 | -- -- -- -- | 0F 0F 20 28 / 0F 0F 27 17 | $90/$F8 | -- | $00:158 $10:82 |

Room notes: room 1: screen 4 cmd 0xD4 (bg_chr).

Sprite CHR: per object (see each type's sprite_chr_banks), not per room; the weapon bank $ED is R3.

### Commands (codes >= $C0)

| idx | screen | code | kind | effect |
|---|---|---|---|---|
| 4 | 4 | $D4 | bg_chr | BG CHR R0/R1 = 0x90/0xF8 (bank1B $9E56/$9E57+18) |

### Object list

| idx | screen | x | y | code | type | anim | shape | hp | flags | xvel | name | room |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 1 | 64 | 0 | $11 | $38 | $4B | $00 | 0 | $04 | 0.50 | Meteor spawner (invisible) | 0 |
| 1 | 3 | 80 | 80 | $2B | $3B | $6C | $C8 | 3 | $00 | 1.00 | Capsule jumper (Star) | 1 |
| 2 | 3 | 81 | 189 | $3B | $60 | $89 | $CA | 2 | $00 | 1.00 | Pop-up shooter (Star) | 1 |
| 3 | 3 | 208 | 189 | $3B | $60 | $89 | $CA | 2 | $00 | 1.00 | Pop-up shooter (Star) | 1 |
| 4 | 4 | 0 | 0 | $D4 | -- | | | | | | command (bg_chr) | 1 |
| 5 | 4 | 72 | 48 | $2B | $3B | $6C | $C8 | 3 | $00 | 1.00 | Capsule jumper (Star) | 1 |
| 6 | 4 | 144 | 48 | $2B | $3B | $6C | $C8 | 3 | $00 | 1.00 | Capsule jumper (Star) | 1 |
| 7 | 4 | 208 | 189 | $3B | $60 | $89 | $CA | 2 | $00 | 1.00 | Pop-up shooter (Star) | 1 |
| 8 | 4 | 240 | 157 | $3B | $60 | $89 | $CA | 2 | $00 | 1.00 | Pop-up shooter (Star) | 1 |
| 9 | 5 | 32 | 93 | $3B | $60 | $89 | $CA | 2 | $00 | 1.00 | Pop-up shooter (Star) | 1 |
| 10 | 5 | 80 | 125 | $3B | $60 | $89 | $CA | 2 | $00 | 1.00 | Pop-up shooter (Star) | 1 |
| 11 | 5 | 144 | 48 | $2B | $3B | $6C | $C8 | 3 | $00 | 1.00 | Capsule jumper (Star) | 1 |
| 12 | 5 | 208 | 48 | $2B | $3B | $6C | $C8 | 3 | $00 | 1.00 | Capsule jumper (Star) | 1 |
| 13 | 6 | 16 | 173 | $3B | $60 | $89 | $CA | 2 | $00 | 1.00 | Pop-up shooter (Star) | 1 |
| 14 | 6 | 80 | 64 | $2B | $3B | $6C | $C8 | 3 | $00 | 1.00 | Capsule jumper (Star) | 1 |
| 15 | 6 | 144 | 64 | $2B | $3B | $6C | $C8 | 3 | $00 | 1.00 | Capsule jumper (Star) | 1 |
| 16 | 7 | 56 | 112 | $33 | $54 | $77 | $CC | 1 | $80 | 0.50 | Horizontal flier with spread (Star) | 2 |
| 17 | 7 | 80 | 208 | $33 | $54 | $77 | $CC | 1 | $80 | 0.50 | Horizontal flier with spread (Star) | 2 |
| 18 | 9 | 112 | 47 | $8C | $B6 | $7D | $00 | 0 | $80 | 1.00 | Placed item | 3 |
| 19 | 9 | 160 | 112 | $33 | $54 | $77 | $CC | 1 | $80 | 0.50 | Horizontal flier with spread (Star) | 3 |
| 20 | 9 | 240 | 160 | $03 | $15 | $90 | $C0 | 1 | $00 | 1.00 | Drifting mine (Star) | 3 |
| 21 | 10 | 80 | 80 | $03 | $15 | $90 | $C0 | 1 | $00 | 1.00 | Drifting mine (Star) | 3 |
| 22 | 10 | 176 | 96 | $03 | $15 | $90 | $C0 | 1 | $00 | 1.00 | Drifting mine (Star) | 3 |
| 23 | 10 | 240 | 96 | $03 | $15 | $90 | $C0 | 1 | $00 | 1.00 | Drifting mine (Star) | 3 |
| 24 | 11 | 96 | 144 | $03 | $15 | $90 | $C0 | 1 | $00 | 1.00 | Drifting mine (Star) | 3 |
| 25 | 11 | 128 | 96 | $03 | $15 | $90 | $C0 | 1 | $00 | 1.00 | Drifting mine (Star) | 3 |
| 26 | 11 | 144 | 173 | $3B | $60 | $89 | $CA | 2 | $00 | 1.00 | Pop-up shooter (Star) | 3 |
| 27 | 11 | 184 | 109 | $3B | $60 | $89 | $CA | 2 | $00 | 1.00 | Pop-up shooter (Star) | 3 |
| 28 | 12 | 32 | 176 | $37 | $5A | $7E | $A2 | 1 | $00 | 2.00 | Wall-burst roller (Star, Napalm) | 4 |
| 29 | 12 | 48 | 152 | $37 | $5A | $7E | $A2 | 1 | $00 | 2.00 | Wall-burst roller (Star, Napalm) | 4 |
| 30 | 12 | 64 | 128 | $37 | $5A | $7E | $A2 | 1 | $00 | 2.00 | Wall-burst roller (Star, Napalm) | 4 |
| 31 | 13 | 80 | 125 | $3B | $60 | $89 | $CA | 2 | $00 | 1.00 | Pop-up shooter (Star) | 5 |
| 32 | 13 | 112 | 93 | $3B | $60 | $89 | $CA | 2 | $00 | 1.00 | Pop-up shooter (Star) | 5 |
| 33 | 13 | 176 | 157 | $3B | $60 | $89 | $CA | 2 | $00 | 1.00 | Pop-up shooter (Star) | 5 |
| 34 | 13 | 240 | 189 | $3B | $60 | $89 | $CA | 2 | $00 | 1.00 | Pop-up shooter (Star) | 5 |
| 35 | 14 | 208 | 172 | $1E | $9C | $89 | $AF | 5 | $08 | 0.50 | Crawling cannon (Star mid-size) | 6 |
| 36 | 15 | 72 | 48 | $03 | $15 | $90 | $C0 | 1 | $00 | 1.00 | Drifting mine (Star) | 7 |
| 37 | 15 | 120 | 64 | $03 | $15 | $90 | $C0 | 1 | $00 | 1.00 | Drifting mine (Star) | 7 |
| 38 | 15 | 128 | 184 | $84 | $B6 | $74 | $00 | 0 | $80 | 1.00 | Placed item | 7 |
| 39 | 15 | 152 | 112 | $03 | $15 | $90 | $C0 | 1 | $00 | 1.00 | Drifting mine (Star) | 7 |
| 40 | 15 | 168 | 160 | $03 | $15 | $90 | $C0 | 1 | $00 | 1.00 | Drifting mine (Star) | 7 |
| 41 | 16 | 80 | 80 | $03 | $15 | $90 | $C0 | 1 | $00 | 1.00 | Drifting mine (Star) | 7 |
| 42 | 16 | 128 | 176 | $03 | $15 | $90 | $C0 | 1 | $00 | 1.00 | Drifting mine (Star) | 7 |
| 43 | 16 | 224 | 128 | $03 | $15 | $90 | $C0 | 1 | $00 | 1.00 | Drifting mine (Star) | 7 |
| 44 | 17 | 0 | 0 | $47 | $09 | $00 | $00 | 0 | $00 | 1.00 | Water-bob controller (Star) | 8 |
| 45 | 17 | 160 | 224 | $10 | $24 | $4F | $00 | 0 | $84 | 1.00 | Bubble spawner (invisible) | 8 |
| 46 | 17 | 240 | 56 | $52 | $48 | $62 | $1D | 0 | $02 | 1.00 | Water-bob platform (Star) | 8 |
| 47 | 18 | 16 | 40 | $2C | $3E | $6F | $CD | 3 | $04 | 1.00 | Catapult (Star variant) | 8 |
| 48 | 18 | 48 | 224 | $10 | $24 | $4F | $00 | 0 | $84 | 1.00 | Bubble spawner (invisible) | 8 |
| 49 | 18 | 112 | 88 | $52 | $48 | $62 | $1D | 0 | $02 | 1.00 | Water-bob platform (Star) | 8 |
| 50 | 18 | 113 | 72 | $2C | $3E | $6F | $CD | 3 | $04 | 1.00 | Catapult (Star variant) | 8 |
| 51 | 18 | 216 | 40 | $53 | $48 | $62 | $1E | 0 | $02 | 1.00 | Water-bob platform (Star) | 8 |
| 52 | 18 | 240 | 24 | $2C | $3E | $6F | $CD | 3 | $04 | 1.00 | Catapult (Star variant) | 8 |
| 53 | 19 | 16 | 224 | $10 | $24 | $4F | $00 | 0 | $84 | 1.00 | Bubble spawner (invisible) | 8 |
| 54 | 19 | 48 | 224 | $10 | $24 | $4F | $00 | 0 | $84 | 1.00 | Bubble spawner (invisible) | 8 |
| 55 | 19 | 80 | 72 | $2C | $3E | $6F | $CD | 3 | $04 | 1.00 | Catapult (Star variant) | 8 |
| 56 | 19 | 96 | 88 | $54 | $48 | $62 | $1F | 0 | $02 | 1.00 | Water-bob platform (Star) | 8 |
| 57 | 19 | 152 | 224 | $10 | $24 | $4F | $00 | 0 | $84 | 1.00 | Bubble spawner (invisible) | 8 |
| 58 | 19 | 168 | 224 | $10 | $24 | $4F | $00 | 0 | $84 | 1.00 | Bubble spawner (invisible) | 8 |
| 59 | 20 | 208 | 172 | $1E | $9C | $89 | $AF | 5 | $08 | 0.50 | Crawling cannon (Star mid-size) | 9 |
| 60 | 22 | 216 | 0 | $69 | $B3 | $3E | $00 | 0 | $04 | 1.00 | Boss intro shell | 11 |

## Stage 5: Charge Man (bank $05, music $06 = track_chargeman)

Charge Man: 29 screens (0-28) in 9 rooms. Outdoor start 0-3, drop room 4, train roof 5-10 (parallax controller $41, train rumble), drop trigger $04 at screen 10 x 240 into the train interior 11-18 (vertical+horizontal, checkpoint 1), drop room 19, second train roof 20-25 with a second drop trigger at 25, room 26 (entered going down), corridor 27 (shutter) and boss room 28.

Gimmicks:

- Train parallax (type $41 on screens 5 and 20): IRQ mode 4, two scroll bands above the stage (top region scroll $78, band at line $40 for $0F lines scroll $79), accumulators +3.0 / +5.0 px per frame +- player speed.
- Train rumble (bank 1B $9766): stage 5 while the camera page $F9 is 5-$12 (not $13): a counter $57 alternates 20 / 80 frames; on expiry plays sound $33 / $34 and (if no IRQ mode, $99 = 0) sets the BG y offset $FA = 1 / 0 (1-px shake).
- Drop into the train (type $04, screens 10 and 25): player state 9 falls behind the BG through the floor, screen fades out, state 10 loads the interior palette (bank 1B $8EFB) and EB = $F0, fades in at x $30 y 0.
- Column draw skip (fixed $CB3D): in stage 5 the scroll column drawer skips when the screen being drawn ($24) is $0B or $1A (the screens after each drop); uncertain purpose.
- Room palette sets: room 2 (train roof 1) BG set 1, room 5 (train roof 2) BG set 2 (row 2 changes).

Tables (stage bank $05, file offsets): screen->layout $A900 (0x0A910); rooms $A950 (0x0A960); room param $A968 (0x0A978); start BG CHR $A980/$A981 (0x0A990); palette sets $A988 + 20*set (0x0A998); warps $A9E0 (0x0A9F0, empty); spawn $AA00/$AA80/$AB00/$AB80 (0x0AA10); screen start index $AC00 (0x0AC10); metatile tiles $AD00/$AE00/$AF00/$B000 (TL/TR/BL/BR, 0x0AD10); metatile attr $B100 (0x0B110, low 2 bits palette, high nibble collision); blocks $B200 + 4*block (0x0B210, 2x2 metatiles); layouts $B600 + 64*layout (0x0B610, 8x8 blocks, row 7 shows its top half); weapon damage slice $A800 (0x0A810, this bank = weapon id 5's table).

BG CHR at start: R0 = $94 (file 0x65010), R1 = $96 (file 0x65810) (stage bank $A980/$A981 -> $EA/$EB (MMC3 R0/R1) at stage init (fixed $D394)). Start BG palette 0F 20 11 01 / 0F 20 10 00 / 0F 23 13 03 / 0F 2B 1B 0B; start pal-anim -- -- -- --. Sprite palettes at start: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 16 / 0F 0F 20 26 (SP0/SP1 fixed $D4B2, SP0 colours = the weapon palette; SP2/SP3 colours 1-3 from the room-0 palette record).

Start: screen 0, room 0, x $80, $08 teleport in (bank1B $8539); y starts 0, yvel -8 px/f (8 px/f down), no terrain until y >= $70, then terrain probe 0 until landing; landing sound $2D; then state 0. (fixed $DE3A ($0330 = $80, state $30 = 8))

Checkpoint 1: reached at screen 11 -> restart screen 11, room 3, record 8 (bank0B $8265, file 0x16275): BG CHR $94/$F0, CHR anim $00, BG palette 0F 20 11 01 / 0F 20 10 00 / 0F 21 19 09 / 0F 20 27 17, pal-anim -- -- -- --. Source bank17 $9187 (file 0x2F197); record bank0B $8194/$81A8+8.

Checkpoint 2: reached at screen 27 -> restart screen 27, room 7, record 8 (bank0B $8265, file 0x16275): BG CHR $94/$F0, CHR anim $00, BG palette 0F 20 11 01 / 0F 20 10 00 / 0F 21 19 09 / 0F 20 27 17, pal-anim -- -- -- --. Source bank17 $918A (file 0x2F19A); record bank0B $8194/$81A8+8.

Boss door: shutter room(s) [7, 8] ($A968 bit7). Open on entry: fixed $D0FC (room entry, $A968 bit7), record fixed $D231 + stage*8 (file 0x3D269): PPU $22DE, attr index 47 pos 3, patterns $01 $01 $10, 3 steps x 4 frames, sound $25. Close after the scroll: fixed $D16B (after the scroll into the room, unless player page == $D301[stage] = 0), record fixed $D2B1 + stage*5 (file 0x3D2DA): PPU $2241, attr index 32 pos 2, pattern $F8. pattern drawing in $D829/$D8C7 not decoded tile by tile (R1 owns the shared door format). Boss room = the last room (param bit7 too; the $B3 intro object sits on its screen).

Warps: none (stage $A9E0 warp list is empty (first byte $FF) for stages 4-7). Terminator ($00 config) after room 8; main path = 29 screens.

### Rooms

| room | screens | config | scroll | param | door | layouts | palette record | BG palette (after commands) | pal-anim | SP2 / SP3 | BG CHR R0/R1 | CHR anim | collision |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-3 | $23 | horizontal | $38 |  | 0 1 2 3 | #56 00:$8256 | 0F 20 11 01 / 0F 20 10 00 / 0F 23 13 03 / 0F 2B 1B 0B | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 26 | $94/$96 | -- | $00:741 $10:207 $20:12 |
| 1 | 4-4 | $A0 | horizontal, vertical, entered going up | $19 |  | 4 | #25 00:$815E | 0F 20 11 01 / 0F 20 10 00 / 0F 23 13 03 / 0F 2B 1B 0B | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 27 | $94/$96 | -- | $00:234 $10:4 $20:1 $40:1 |
| 2 | 5-10 | $25 | horizontal | $0D |  | 5 6 7 8 9 10 | #13 00:$80FE BG set 1 | 0F 20 11 01 / 0F 20 10 00 / 0F 2A 1A 0A / 0F 20 27 17 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 21 | $94/$96 | -- | $00:1178 $10:262 |
| 3 | 11-18 | $67 | horizontal, vertical, entered going down | $21 |  | 11 12 13 14 15 16 17 18 | #33 00:$819E | 0F 20 11 01 / 0F 20 10 00 / 0F 2A 1A 0A / 0F 20 27 17 | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 25 | $94/$96 | -- | $00:1039 $10:871 $20:10 |
| 4 | 19-19 | $A0 | horizontal, vertical, entered going up | $2D |  | 19 | #45 00:$81FE | 0F 20 11 01 / 0F 20 10 00 / 0F 2A 1A 0A / 0F 20 27 17 | -- -- -- -- | 0F 0F 20 29 / 0F 0F 20 16 | $94/$96 | -- | $00:173 $10:53 $40:1 $F0:13 |
| 5 | 20-25 | $25 | horizontal | $0E |  | 20 21 22 23 24 25 | #14 00:$8106 BG set 2 | 0F 20 11 01 / 0F 20 10 00 / 0F 26 16 06 / 0F 20 27 17 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 21 | $94/$96 | -- | $00:1079 $10:361 |
| 6 | 26-26 | $60 | horizontal, vertical, entered going down | $1A |  | 26 | #26 00:$8166 | 0F 20 11 01 / 0F 20 10 00 / 0F 26 16 06 / 0F 20 27 17 | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 23 | $94/$96 | -- | $00:149 $10:91 |
| 7 | 27-27 | $20 | horizontal | $80 | y | 27 | -- | 0F 20 11 01 / 0F 20 10 00 / 0F 26 16 06 / 0F 20 27 17 | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 23 | $94/$96 | -- | $00:110 $10:130 |
| 8 | 28-28 | $20 | horizontal | $B8 | y | 28 | #56 00:$8256 | 0F 20 11 01 / 0F 20 10 00 / 0F 26 16 06 / 0F 20 27 17 | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 26 | $94/$96 | -- | $00:155 $10:85 |

Sprite CHR: per object (see each type's sprite_chr_banks), not per room; the weapon bank $ED is R3.

### Object list

| idx | screen | x | y | code | type | anim | shape | hp | flags | xvel | name | room |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 1 | 80 | 112 | $07 | $19 | $31 | $D2 | 1 | $00 | 1.20 | Bomb-dropping flier (Charge) | 0 |
| 1 | 2 | 18 | 120 | $07 | $19 | $31 | $D2 | 1 | $00 | 1.20 | Bomb-dropping flier (Charge) | 0 |
| 2 | 2 | 146 | 160 | $07 | $19 | $31 | $D2 | 1 | $00 | 1.20 | Bomb-dropping flier (Charge) | 0 |
| 3 | 3 | 55 | 136 | $07 | $19 | $31 | $D2 | 1 | $00 | 1.20 | Bomb-dropping flier (Charge) | 0 |
| 4 | 3 | 56 | 168 | $07 | $19 | $31 | $D2 | 1 | $00 | 1.20 | Bomb-dropping flier (Charge) | 0 |
| 5 | 3 | 121 | 168 | $07 | $19 | $31 | $D2 | 1 | $00 | 1.20 | Bomb-dropping flier (Charge) | 0 |
| 6 | 3 | 240 | 104 | $07 | $19 | $31 | $D2 | 1 | $00 | 1.20 | Bomb-dropping flier (Charge) | 0 |
| 7 | 3 | 241 | 168 | $07 | $19 | $31 | $D2 | 1 | $00 | 1.20 | Bomb-dropping flier (Charge) | 0 |
| 8 | 5 | 128 | 128 | $4D | $41 | $00 | $00 | 0 | $00 | 1.00 | Train parallax controller (Charge) | 2 |
| 9 | 5 | 192 | 160 | $09 | $1D | $26 | $89 | 1 | $00 | 0.50 | Shelled walker (Charge) | 2 |
| 10 | 6 | 104 | 128 | $09 | $1D | $26 | $89 | 1 | $00 | 0.50 | Shelled walker (Charge) | 2 |
| 11 | 7 | 16 | 32 | $61 | $68 | $92 | $C1 | 1 | $00 | 1.00 | Homing flier (Charge) | 2 |
| 12 | 7 | 17 | 64 | $61 | $68 | $92 | $C1 | 1 | $00 | 1.00 | Homing flier (Charge) | 2 |
| 13 | 7 | 192 | 56 | $61 | $68 | $92 | $C1 | 1 | $00 | 1.00 | Homing flier (Charge) | 2 |
| 14 | 7 | 193 | 216 | $61 | $68 | $92 | $C1 | 1 | $00 | 1.00 | Homing flier (Charge) | 2 |
| 15 | 8 | 112 | 176 | $09 | $1D | $26 | $89 | 1 | $00 | 0.50 | Shelled walker (Charge) | 2 |
| 16 | 8 | 255 | 144 | $09 | $1D | $26 | $89 | 1 | $00 | 0.50 | Shelled walker (Charge) | 2 |
| 17 | 9 | 240 | 160 | $09 | $1D | $26 | $89 | 1 | $00 | 0.50 | Shelled walker (Charge) | 2 |
| 18 | 10 | 80 | 160 | $09 | $1D | $26 | $89 | 1 | $00 | 0.50 | Shelled walker (Charge) | 2 |
| 19 | 10 | 208 | 160 | $09 | $1D | $26 | $89 | 1 | $00 | 0.50 | Shelled walker (Charge) | 2 |
| 20 | 10 | 240 | 192 | $40 | $04 | $00 | $00 | 0 | $00 | 1.00 | Train drop trigger (Charge) | 2 |
| 21 | 12 | 48 | 144 | $39 | $5D | $AE | $D7 | 6 | $00 | 1.00 | Walker launcher (Charge) | 3 |
| 22 | 12 | 128 | 92 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 3 |
| 23 | 13 | 1 | 124 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 3 |
| 24 | 13 | 112 | 128 | $39 | $5D | $AE | $D7 | 6 | $00 | 1.00 | Walker launcher (Charge) | 3 |
| 25 | 14 | 64 | 188 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 3 |
| 26 | 14 | 224 | 128 | $39 | $5D | $AE | $D7 | 6 | $00 | 1.00 | Walker launcher (Charge) | 3 |
| 27 | 15 | 124 | 124 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 3 |
| 28 | 15 | 192 | 156 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 3 |
| 29 | 16 | 32 | 156 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 3 |
| 30 | 16 | 128 | 112 | $39 | $5D | $AE | $D7 | 6 | $00 | 1.00 | Walker launcher (Charge) | 3 |
| 31 | 17 | 72 | 42 | $34 | $56 | $79 | $90 | 1 | $80 | 1.00 | Dormant homing pod (Charge, Napalm) | 3 |
| 32 | 17 | 73 | 188 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 3 |
| 33 | 17 | 200 | 156 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 3 |
| 34 | 17 | 240 | 42 | $34 | $56 | $79 | $90 | 1 | $80 | 1.00 | Dormant homing pod (Charge, Napalm) | 3 |
| 35 | 18 | 48 | 78 | $8D | $B6 | $7E | $00 | 0 | $80 | 1.00 | Placed item | 3 |
| 36 | 18 | 64 | 188 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 3 |
| 37 | 18 | 160 | 156 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 3 |
| 38 | 18 | 184 | 42 | $34 | $56 | $79 | $90 | 1 | $80 | 1.00 | Dormant homing pod (Charge, Napalm) | 3 |
| 39 | 20 | 128 | 128 | $4D | $41 | $00 | $00 | 0 | $00 | 1.00 | Train parallax controller (Charge) | 5 |
| 40 | 20 | 240 | 128 | $09 | $1D | $26 | $89 | 1 | $00 | 0.50 | Shelled walker (Charge) | 5 |
| 41 | 21 | 144 | 112 | $09 | $1D | $26 | $89 | 1 | $00 | 0.50 | Shelled walker (Charge) | 5 |
| 42 | 22 | 16 | 112 | $09 | $1D | $26 | $89 | 1 | $00 | 0.50 | Shelled walker (Charge) | 5 |
| 43 | 22 | 144 | 112 | $16 | $33 | $60 | $CC | 3 | $00 | 1.00 | Catapult (bomb variant) | 5 |
| 44 | 22 | 192 | 96 | $16 | $33 | $60 | $CC | 3 | $00 | 1.00 | Catapult (bomb variant) | 5 |
| 45 | 23 | 128 | 160 | $09 | $1D | $26 | $89 | 1 | $00 | 0.50 | Shelled walker (Charge) | 5 |
| 46 | 23 | 192 | 144 | $09 | $1D | $26 | $89 | 1 | $00 | 0.50 | Shelled walker (Charge) | 5 |
| 47 | 24 | 64 | 160 | $09 | $1D | $26 | $89 | 1 | $00 | 0.50 | Shelled walker (Charge) | 5 |
| 48 | 25 | 48 | 112 | $16 | $33 | $60 | $CC | 3 | $00 | 1.00 | Catapult (bomb variant) | 5 |
| 49 | 25 | 176 | 112 | $16 | $33 | $60 | $CC | 3 | $00 | 1.00 | Catapult (bomb variant) | 5 |
| 50 | 25 | 208 | 96 | $16 | $33 | $60 | $CC | 3 | $00 | 1.00 | Catapult (bomb variant) | 5 |
| 51 | 25 | 240 | 192 | $40 | $04 | $00 | $00 | 0 | $00 | 1.00 | Train drop trigger (Charge) | 5 |
| 52 | 26 | 192 | 176 | $1B | $59 | $61 | $A4 | 5 | $00 | 1.00 | Missile-throwing heavy (Charge, Napalm) | 6 |
| 53 | 28 | 216 | 0 | $63 | $B3 | $20 | $00 | 0 | $04 | 1.00 | Boss intro shell | 8 |

## Stage 6: Napalm Man (bank $06, music $07 = track_napalmman)

Napalm Man: 29 screens (0-28) in 15 rooms. Animated BG (CHR animation $85 on R1 from screen 0), the BG-layer cannon enemy $40 on screen 6, palette animation $9D on BG row 1 from screen 20, conveyors, foreground tiles, corridor 27 and boss room 28.

Gimmicks:

- CHR animation (command $D3 on screen 0, also in both checkpoint records): program $85 swaps MMC3 R1 ($EB) between banks $9A and $6E every 17 frames (BG tiles $80-$FF animate).
- BG-layer enemy (type $40, screen 6): IRQ mode 3 band at line $90, 46 lines; its body is BG drawn in the band, collision via a type $01 solid part (shape $59). Death blacks out BG row 3, explosion, fades back in after 120 frames and it respawns.
- Fixed $D07F: entering room 4 (screen 9) horizontally sets BG row 3 (all 4 bytes, working + base) to $0F; command $D5 on screen 9 then restores 24 14 03.
- Palette commands on screens 16-18 and pal-anim $9D (slot 1) from screen 20 (colours 25 04 0F rotating, 4 steps of 9 frames).
- Room palette sets: room 6 BG set 1 with pal-anim $9B/$9C on rows 0/1 (3-step colour cycles), room 7 BG set 2.
- Conveyors ($50/$70, 0.5 px/f; 6 tiles each, room 6) and foreground tiles ($60, 27 metatile quadrants) - see the rooms table collision column for where.

Tables (stage bank $06, file offsets): screen->layout $A900 (0x0C910); rooms $A950 (0x0C960); room param $A968 (0x0C978); start BG CHR $A980/$A981 (0x0C990); palette sets $A988 + 20*set (0x0C998); warps $A9E0 (0x0C9F0, empty); spawn $AA00/$AA80/$AB00/$AB80 (0x0CA10); screen start index $AC00 (0x0CC10); metatile tiles $AD00/$AE00/$AF00/$B000 (TL/TR/BL/BR, 0x0CD10); metatile attr $B100 (0x0D110, low 2 bits palette, high nibble collision); blocks $B200 + 4*block (0x0D210, 2x2 metatiles); layouts $B600 + 64*layout (0x0D610, 8x8 blocks, row 7 shows its top half); weapon damage slice $A800 (0x0C810, this bank = weapon id 6's table).

BG CHR at start: R0 = $98 (file 0x66010), R1 = $9A (file 0x66810) (stage bank $A980/$A981 -> $EA/$EB (MMC3 R0/R1) at stage init (fixed $D394)). Start BG palette 0F 29 19 0B / 0F 27 17 0B / 0F 39 27 18 / 0F 24 14 03; start pal-anim -- -- -- --. Sprite palettes at start: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 27 / 0F 0F 20 26 (SP0/SP1 fixed $D4B2, SP0 colours = the weapon palette; SP2/SP3 colours 1-3 from the room-0 palette record).

Start: screen 0, room 0, x $80, $08 teleport in (bank1B $8539); y starts 0, yvel -8 px/f (8 px/f down), no terrain until y >= $70, then terrain probe 0 until landing; landing sound $2D; then state 0. (fixed $DE3A ($0330 = $80, state $30 = 8))

Checkpoint 1: reached at screen 16 -> restart screen 16, room 8, record 9 (bank0B $827D, file 0x1628D): BG CHR $98/$9A, CHR anim $85, BG palette 0F 38 27 18 / 0F 27 19 0B / 0F 39 27 18 / 0F 24 14 03, pal-anim -- -- -- --. Source bank17 $918D (file 0x2F19D); record bank0B $8194/$81A8+9.

Checkpoint 2: reached at screen 27 -> restart screen 27, room 13, record 10 (bank0B $8295, file 0x162A5): BG CHR $98/$9A, CHR anim $85, BG palette 0F 38 27 18 / 0F 04 0F 25 / 0F 08 08 09 / 0F 3C 2C 1C, pal-anim -- $9D -- --. Source bank17 $9190 (file 0x2F1A0); record bank0B $8194/$81A8+10.

Boss door: shutter room(s) [13, 14] ($A968 bit7). Open on entry: fixed $D0FC (room entry, $A968 bit7), record fixed $D231 + stage*8 (file 0x3D271): PPU $22DE, attr index 47 pos 3, patterns $50 $50 $51, 3 steps x 4 frames, sound $25. Close after the scroll: fixed $D16B (after the scroll into the room, unless player page == $D301[stage] = 0), record fixed $D2B1 + stage*5 (file 0x3D2DF): PPU $2241, attr index 32 pos 2, pattern $7A. pattern drawing in $D829/$D8C7 not decoded tile by tile (R1 owns the shared door format). Boss room = the last room (param bit7 too; the $B3 intro object sits on its screen).

Warps: none (stage $A9E0 warp list is empty (first byte $FF) for stages 4-7). Terminator ($00 config) after room 14; main path = 29 screens.

### Rooms

| room | screens | config | scroll | param | door | layouts | palette record | BG palette (after commands) | pal-anim | SP2 / SP3 | BG CHR R0/R1 | CHR anim | collision |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-3 | $23 | horizontal | $22 |  | 0 1 2 3 | #34 00:$81A6 | 0F 29 19 0B / 0F 27 17 0B / 0F 39 27 18 / 0F 24 14 03 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 26 | $98/$9A | $85 | $00:734 $10:220 $60:1 $F0:5 |
| 1 | 4-4 | $40 | vertical, entered going down | $22 |  | 4 | #34 00:$81A6 | 0F 29 19 0B / 0F 27 17 0B / 0F 39 27 18 / 0F 24 14 03 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 26 | $98/$9A | $85 | $00:115 $10:125 |
| 2 | 5-5 | $60 | horizontal, vertical, entered going down | $1C |  | 5 | #28 00:$8176 | 0F 29 19 0B / 0F 27 17 0B / 0F 39 27 18 / 0F 24 14 03 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 2A | $98/$9A | $85 | $00:83 $10:157 |
| 3 | 6-8 | $22 | horizontal | $24 |  | 6 7 8 | #36 00:$81B6 | 0F 29 19 0B / 0F 27 17 0B / 0F 39 27 18 / 0F 24 14 03 | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 10 | $98/$9A | $85 | $00:176 $10:544 |
| 4 | 9-9 | $20 | horizontal | $00 |  | 9 | -- | 0F 29 19 0B / 0F 27 17 0B / 0F 39 27 18 / 0F 24 14 03 | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 10 | $98/$9A | $85 | $00:33 $10:196 $20:11 |
| 5 | 10-10 | $A0 | horizontal, vertical, entered going up | $00 |  | 10 | -- | 0F 29 19 0B / 0F 27 17 0B / 0F 39 27 18 / 0F 24 14 03 | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 10 | $98/$9A | $85 | $00:29 $10:182 $20:2 $40:1 $60:26 |
| 6 | 11-14 | $23 | horizontal | $15 |  | 11 12 13 14 | #21 00:$813E BG set 1 | 0F 3C 2C 20 / 0F 1C 10 2C / 0F 39 27 18 / 0F 24 14 03 | $9B $9C -- -- | 0F 0F 20 23 / 0F 0F 20 26 | $98/$9A | $85 | $00:699 $10:231 $20:17 $40:1 $50:6 $70:6 |
| 7 | 15-15 | $80 | vertical, entered going up | $16 |  | 15 | #22 00:$8146 BG set 2 | 0F 38 27 18 / 0F 27 19 0B / 0F 39 27 18 / 0F 24 14 03 | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 21 | $98/$9A | $85 | $00:60 $10:171 $20:8 $40:1 |
| 8 | 16-18 | $A2 | horizontal, vertical, entered going up | $2B |  | 16 17 18 | #43 00:$81EE | 0F 38 27 18 / 0F 27 19 0B / 0F 08 08 09 / 0F 3C 2C 1C | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 2A | $98/$9A | $85 | $00:547 $10:161 $20:2 $40:1 $F0:9 |
| 9 | 19-19 | $40 | vertical, entered going down | $1C |  | 19 | #28 00:$8176 | 0F 38 27 18 / 0F 27 19 0B / 0F 08 08 09 / 0F 3C 2C 1C | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 2A | $98/$9A | $85 | $00:98 $10:142 |
| 10 | 20-22 | $62 | horizontal, vertical, entered going down | $25 |  | 20 21 22 | #37 00:$81BE | 0F 38 27 18 / 0F 27 19 0B / 0F 08 08 09 / 0F 3C 2C 1C | -- $9D -- -- | 0F 0F 20 26 / 0F 0F 25 15 | $98/$9A | $85 | $00:300 $10:417 $F0:3 |
| 11 | 23-23 | $40 | vertical, entered going down | $00 |  | 23 | -- | 0F 38 27 18 / 0F 27 19 0B / 0F 08 08 09 / 0F 3C 2C 1C | -- $9D -- -- | 0F 0F 20 26 / 0F 0F 25 15 | $98/$9A | $85 | $00:59 $10:176 $F0:5 |
| 12 | 24-26 | $62 | horizontal, vertical, entered going down | $24 |  | 24 25 26 | #36 00:$81B6 | 0F 38 27 18 / 0F 27 19 0B / 0F 08 08 09 / 0F 3C 2C 1C | -- $9D -- -- | 0F 0F 20 16 / 0F 0F 20 10 | $98/$9A | $85 | $00:356 $10:364 |
| 13 | 27-27 | $20 | horizontal | $80 | y | 27 | -- | 0F 38 27 18 / 0F 27 19 0B / 0F 08 08 09 / 0F 3C 2C 1C | -- $9D -- -- | 0F 0F 20 16 / 0F 0F 20 10 | $98/$9A | $85 | $00:48 $10:192 |
| 14 | 28-28 | $20 | horizontal | $B9 | y | 28 | #57 00:$825E | 0F 38 27 18 / 0F 27 19 0B / 0F 08 08 09 / 0F 3C 2C 1C | -- $9D -- -- | 0F 0F 20 15 / 0F 0F 27 12 | $98/$9A | $85 | $00:143 $10:97 |

Room notes: room 0: screen 0 cmd 0xD3 (chr_anim); room 4: fixed $D07F on horizontal entry: BG row 3 (4 colours, working+base) set to $0F, then screen 9 cmd $D5 restores it; room 4: screen 9 cmd 0xD5 (bg_palette_row); room 8: screen 16 cmd 0xDF (bg_palette_row); room 8: screen 17 cmd 0xD2 (bg_palette_row); room 8: screen 17 cmd 0xE1 (bg_palette_row); room 8: screen 18 cmd 0xE0 (bg_palette_row); room 10: screen 20 cmd 0xE2 (pal_anim).

Pal-anim programs: $9B ($DDA3, file 0x3DDB3): 3 steps x 9 frames: 3C 2C 20 | 20 3C 2C | 2C 20 3C; $9C ($DDA8, file 0x3DDB8): 3 steps x 9 frames: 1C 10 2C | 2C 1C 10 | 10 2C 1C; $9D ($DDAD, file 0x3DDBD): 4 steps x 9 frames: 25 04 0F | 04 0F 25 | 0F 25 04 | 04 0F 25.

CHR-anim program $85 ($DDD7, file 0x3DDE7): register $EB (R1 BG $0800-$0FFF), 2 steps x 17 frames, banks 0x9A 0x6E (files 0x66810 0x5B810).

Sprite CHR: per object (see each type's sprite_chr_banks), not per room; the weapon bank $ED is R3.

### Commands (codes >= $C0)

| idx | screen | code | kind | effect |
|---|---|---|---|---|
| 0 | 0 | $D3 | chr_anim | CHR anim 0x85 on $EB (R1 BG $0800-$0FFF), banks 0x9A 0x6E, 17 frames per step |
| 13 | 9 | $D5 | bg_palette_row | BG row 3 colours 1-3 = 24 14 03 (bank1B $9E12+32) |
| 30 | 16 | $DF | bg_palette_row | BG row 3 colours 1-3 = 24 14 03 (bank1B $9E12+32) |
| 31 | 17 | $D2 | bg_palette_row | BG row 2 colours 1-3 = 39 27 18 (bank1B $9E12+20) |
| 32 | 17 | $E1 | bg_palette_row | BG row 3 colours 1-3 = 3C 2C 1C (bank1B $9E12+48) |
| 34 | 18 | $E0 | bg_palette_row | BG row 2 colours 1-3 = 08 08 09 (bank1B $9E12+36) |
| 40 | 20 | $E2 | pal_anim | pal-anim slot 1 = 0x9D (4 steps x 9 frames) |

### Object list

| idx | screen | x | y | code | type | anim | shape | hp | flags | xvel | name | room |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0 | 0 | 0 | $D3 | -- | | | | | | command (chr_anim) | 0 |
| 1 | 1 | 32 | 164 | $04 | $16 | $49 | $CB | 3 | $00 | 2.00 | Hopper (Napalm) | 0 |
| 2 | 1 | 224 | 148 | $04 | $16 | $49 | $CB | 3 | $00 | 2.00 | Hopper (Napalm) | 0 |
| 3 | 2 | 112 | 180 | $04 | $16 | $49 | $CB | 3 | $00 | 2.00 | Hopper (Napalm) | 0 |
| 4 | 3 | 1 | 148 | $04 | $16 | $49 | $CB | 3 | $00 | 2.00 | Hopper (Napalm) | 0 |
| 5 | 3 | 168 | 100 | $04 | $16 | $49 | $CB | 3 | $00 | 2.00 | Hopper (Napalm) | 0 |
| 6 | 4 | 88 | 148 | $04 | $16 | $49 | $CB | 3 | $00 | 2.00 | Hopper (Napalm) | 1 |
| 7 | 4 | 193 | 152 | $84 | $B6 | $74 | $00 | 0 | $80 | 1.00 | Placed item | 1 |
| 8 | 5 | 112 | 128 | $08 | $1B | $43 | $93 | 4 | $00 | 1.00 | Pop-up gunner (Napalm) | 2 |
| 9 | 5 | 144 | 72 | $34 | $56 | $79 | $90 | 1 | $80 | 1.00 | Dormant homing pod (Charge, Napalm) | 2 |
| 10 | 5 | 176 | 104 | $34 | $56 | $79 | $90 | 1 | $80 | 1.00 | Dormant homing pod (Charge, Napalm) | 2 |
| 11 | 5 | 208 | 176 | $08 | $1B | $43 | $93 | 4 | $00 | 1.00 | Pop-up gunner (Napalm) | 2 |
| 12 | 6 | 228 | 168 | $4C | $40 | $83 | $A8 | 3 | $88 | 1.00 | Screen-edge BG-layer enemy (Napalm) | 3 |
| 13 | 9 | 0 | 0 | $D5 | -- | | | | | | command (bg_palette_row) | 4 |
| 14 | 10 | 48 | 152 | $81 | $B6 | $72 | $00 | 0 | $80 | 1.00 | Placed item | 5 |
| 15 | 11 | 160 | 152 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 6 |
| 16 | 11 | 255 | 120 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 6 |
| 17 | 12 | 64 | 184 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 6 |
| 18 | 12 | 96 | 24 | $0D | $21 | $3C | $D7 | 4 | $00 | 1.00 | Gunship (Napalm) | 6 |
| 19 | 12 | 160 | 168 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 6 |
| 20 | 12 | 240 | 168 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 6 |
| 21 | 13 | 80 | 40 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 6 |
| 22 | 13 | 160 | 56 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 6 |
| 23 | 13 | 175 | 152 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 6 |
| 24 | 14 | 16 | 72 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 6 |
| 25 | 14 | 48 | 72 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 6 |
| 26 | 14 | 88 | 120 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 6 |
| 27 | 14 | 128 | 120 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 6 |
| 28 | 14 | 192 | 64 | $0D | $21 | $3C | $D7 | 4 | $00 | 1.00 | Gunship (Napalm) | 6 |
| 29 | 15 | 96 | 120 | $80 | $22 | $07 | $00 | 0 | $84 | 1.00 | Eddie (item giver) | 7 |
| 30 | 16 | 0 | 0 | $DF | -- | | | | | | command (bg_palette_row) | 8 |
| 31 | 17 | 0 | 0 | $D2 | -- | | | | | | command (bg_palette_row) | 8 |
| 32 | 17 | 0 | 0 | $E1 | -- | | | | | | command (bg_palette_row) | 8 |
| 33 | 17 | 32 | 176 | $1B | $59 | $61 | $A4 | 5 | $00 | 1.00 | Missile-throwing heavy (Charge, Napalm) | 8 |
| 34 | 18 | 0 | 0 | $E0 | -- | | | | | | command (bg_palette_row) | 8 |
| 35 | 18 | 84 | 128 | $1B | $59 | $61 | $A4 | 5 | $00 | 1.00 | Missile-throwing heavy (Charge, Napalm) | 8 |
| 36 | 18 | 184 | 184 | $8E | $B6 | $7F | $00 | 0 | $80 | 1.00 | Placed item | 8 |
| 37 | 19 | 176 | 176 | $08 | $1B | $43 | $93 | 4 | $00 | 1.00 | Pop-up gunner (Napalm) | 9 |
| 38 | 19 | 177 | 96 | $08 | $1B | $43 | $93 | 4 | $00 | 1.00 | Pop-up gunner (Napalm) | 9 |
| 39 | 19 | 208 | 184 | $83 | $B6 | $78 | $00 | 0 | $80 | 1.00 | Placed item | 9 |
| 40 | 20 | 0 | 0 | $E2 | -- | | | | | | command (pal_anim) | 10 |
| 41 | 21 | 16 | 176 | $37 | $5A | $7E | $A2 | 1 | $00 | 2.00 | Wall-burst roller (Star, Napalm) | 10 |
| 42 | 21 | 112 | 168 | $37 | $5A | $7E | $A2 | 1 | $00 | 2.00 | Wall-burst roller (Star, Napalm) | 10 |
| 43 | 21 | 208 | 152 | $37 | $5A | $7E | $A2 | 1 | $00 | 2.00 | Wall-burst roller (Star, Napalm) | 10 |
| 44 | 21 | 224 | 168 | $37 | $5A | $7E | $A2 | 1 | $00 | 2.00 | Wall-burst roller (Star, Napalm) | 10 |
| 45 | 22 | 32 | 180 | $0C | $20 | $39 | $EE | 13 | $08 | 1.00 | Big jumper (Napalm, Crystal) | 10 |
| 46 | 22 | 208 | 128 | $37 | $5A | $7E | $A2 | 1 | $00 | 2.00 | Wall-burst roller (Star, Napalm) | 10 |
| 47 | 22 | 209 | 144 | $37 | $5A | $7E | $A2 | 1 | $00 | 2.00 | Wall-burst roller (Star, Napalm) | 10 |
| 48 | 22 | 210 | 160 | $37 | $5A | $7E | $A2 | 1 | $00 | 2.00 | Wall-burst roller (Star, Napalm) | 10 |
| 49 | 22 | 240 | 176 | $37 | $5A | $7E | $A2 | 1 | $00 | 2.00 | Wall-burst roller (Star, Napalm) | 10 |
| 50 | 24 | 80 | 224 | $10 | $24 | $4F | $00 | 0 | $84 | 1.00 | Bubble spawner (invisible) | 12 |
| 51 | 24 | 176 | 224 | $10 | $24 | $4F | $00 | 0 | $84 | 1.00 | Bubble spawner (invisible) | 12 |
| 52 | 24 | 224 | 176 | $16 | $33 | $60 | $CC | 3 | $00 | 1.00 | Catapult (bomb variant) | 12 |
| 53 | 25 | 48 | 144 | $16 | $33 | $60 | $CC | 3 | $00 | 1.00 | Catapult (bomb variant) | 12 |
| 54 | 26 | 16 | 224 | $10 | $24 | $4F | $00 | 0 | $84 | 1.00 | Bubble spawner (invisible) | 12 |
| 55 | 26 | 64 | 224 | $10 | $24 | $4F | $00 | 0 | $84 | 1.00 | Bubble spawner (invisible) | 12 |
| 56 | 26 | 112 | 224 | $10 | $24 | $4F | $00 | 0 | $84 | 1.00 | Bubble spawner (invisible) | 12 |
| 57 | 28 | 216 | 0 | $68 | $B3 | $3A | $00 | 0 | $04 | 1.00 | Boss intro shell | 14 |

## Stage 7: Crystal Man (bank $07, music $04 = track_crystalman)

Crystal Man: 29 screens (0-28) in 18 rooms, mostly short vertical rooms. Pal-anim crystals (programs $82/$84 on rows 0/1 from the start), falling crystals $26 (screens 5-10), the diagonal lift $2E on screen 11, corridor 27 and boss room 28.

Gimmicks:

- Crystal shimmer: pal-anim $82 / $84 (4 steps x 9 frames: 20 01 01 / 20 11 01 / 20 1C 11 / 20 01 1C, phase-shifted) on BG rows 0 and 1 from the stage start; room 4 swaps to $94/$97 (BG set 2), rooms 6 and 8 back to $82/$84.
- Falling crystals (type $26): reset to y $30, fall with gravity, random 10/60/120/10-frame delays.
- Diagonal lift (type $2E, screen 11): 2.0 px/f up-left for 56 frames once stood on, then stops 30 frames and falls.
- Room 8 (screen 16) palette record sets EB = $68 (BG CHR R1 swap) and BG set 3.

Tables (stage bank $07, file offsets): screen->layout $A900 (0x0E910); rooms $A950 (0x0E960); room param $A968 (0x0E978); start BG CHR $A980/$A981 (0x0E990); palette sets $A988 + 20*set (0x0E998); warps $A9E0 (0x0E9F0, empty); spawn $AA00/$AA80/$AB00/$AB80 (0x0EA10); screen start index $AC00 (0x0EC10); metatile tiles $AD00/$AE00/$AF00/$B000 (TL/TR/BL/BR, 0x0ED10); metatile attr $B100 (0x0F110, low 2 bits palette, high nibble collision); blocks $B200 + 4*block (0x0F210, 2x2 metatiles); layouts $B600 + 64*layout (0x0F610, 8x8 blocks, row 7 shows its top half); weapon damage slice $A800 (0x0E810, this bank = weapon id 7's table).

BG CHR at start: R0 = $9C (file 0x67010), R1 = $9E (file 0x67810) (stage bank $A980/$A981 -> $EA/$EB (MMC3 R0/R1) at stage init (fixed $D394)). Start BG palette 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 31 21 1C; start pal-anim $82 $84 -- --. Sprite palettes at start: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 16 / 0F 0F 20 10 (SP0/SP1 fixed $D4B2, SP0 colours = the weapon palette; SP2/SP3 colours 1-3 from the room-0 palette record).

Start: screen 0, room 0, x $80, $08 teleport in (bank1B $8539); y starts 0, yvel -8 px/f (8 px/f down), no terrain until y >= $70, then terrain probe 0 until landing; landing sound $2D; then state 0. (fixed $DE3A ($0330 = $80, state $30 = 8))

Checkpoint 1: reached at screen 15 -> restart screen 15, room 7, record 11 (bank0B $82AD, file 0x162BD): BG CHR $9C/$9E, CHR anim $00, BG palette 0F 20 01 1C / 0F 20 11 01 / 0F 23 12 03 / 0F 20 31 21, pal-anim $82 $84 -- --. Source bank17 $9193 (file 0x2F1A3); record bank0B $8194/$81A8+11.

Checkpoint 2: reached at screen 27 -> restart screen 27, room 16, record 12 (bank0B $82C5, file 0x162D5): BG CHR $9C/$68, CHR anim $00, BG palette 0F 20 01 1C / 0F 20 11 01 / 0F 23 12 03 / 0F 20 10 12, pal-anim $82 $84 -- --. Source bank17 $9196 (file 0x2F1A6); record bank0B $8194/$81A8+12.

Boss door: shutter room(s) [16, 17] ($A968 bit7). Open on entry: fixed $D0FC (room entry, $A968 bit7), record fixed $D231 + stage*8 (file 0x3D279): PPU $22DE, attr index 47 pos 3, patterns $0D $05 $00, 3 steps x 4 frames, sound $25. Close after the scroll: fixed $D16B (after the scroll into the room, unless player page == $D301[stage] = 0), record fixed $D2B1 + stage*5 (file 0x3D2E4): PPU $2241, attr index 32 pos 2, pattern $0E. pattern drawing in $D829/$D8C7 not decoded tile by tile (R1 owns the shared door format). Boss room = the last room (param bit7 too; the $B3 intro object sits on its screen).

Warps: none (stage $A9E0 warp list is empty (first byte $FF) for stages 4-7). Terminator ($00 config) after room 17; main path = 29 screens.

### Rooms

| room | screens | config | scroll | param | door | layouts | palette record | BG palette (after commands) | pal-anim | SP2 / SP3 | BG CHR R0/R1 | CHR anim | collision |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-2 | $22 | horizontal | $24 |  | 0 1 2 | #36 00:$81B6 | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 31 21 1C | $82 $84 -- -- | 0F 0F 20 16 / 0F 0F 20 10 | $9C/$9E | -- | $00:500 $10:220 |
| 1 | 3-3 | $40 | vertical, entered going down | $09 |  | 3 | #9 00:$80DE | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 31 21 1C | $82 $84 -- -- | 0F 0F 20 27 / 0F 0F 20 16 | $9C/$9E | -- | $00:118 $10:122 |
| 2 | 4-6 | $62 | horizontal, vertical, entered going down | $10 |  | 4 5 6 | #16 00:$8116 BG set 1 | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 22 12 02 | $82 $84 -- -- | 0F 0F 20 16 / 0F 30 3B 2B | $9C/$9E | -- | $00:413 $10:299 $20:8 |
| 3 | 7-7 | $80 | vertical, entered going up | $1E |  | 7 | #30 00:$8186 | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 22 12 02 | $82 $84 -- -- | 0F 0F 20 16 / 0F 0F 20 21 | $9C/$9E | -- | $00:101 $10:127 $20:11 $40:1 |
| 4 | 8-10 | $A2 | horizontal, vertical, entered going up | $11 |  | 8 9 10 | #17 00:$811E BG set 2 | 0F 20 01 15 / 0F 20 1C 11 / 0F 23 12 03 / 0F 35 25 15 | $94 $97 -- -- | 0F 0F 20 2B / 0F 30 3B 2B | $9C/$9E | -- | $00:443 $10:247 $20:12 $40:1 $F0:17 |
| 5 | 11-11 | $80 | vertical, entered going up | $0A |  | 11 | #10 00:$80E6 | 0F 20 01 15 / 0F 20 1C 11 / 0F 23 12 03 / 0F 35 25 15 | $94 $97 -- -- | 0F 0F 20 2A / 0F 0F 20 27 | $9C/$9E | -- | $00:117 $10:109 $20:7 $40:1 $F0:6 |
| 6 | 12-14 | $A2 | horizontal, vertical, entered going up | $12 |  | 12 13 14 | #18 00:$8126 BG set 0 | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 31 21 1C | $82 $84 -- -- | 0F 0F 20 27 / 0F 0F 20 16 | $9C/$9E | -- | $00:390 $10:327 $20:2 $40:1 |
| 7 | 15-15 | $40 | vertical, entered going down | $02 |  | 15 | #2 00:$80A6 | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 31 21 1C | $82 $84 -- -- | 0F 0F 20 2A / 0F 0F 25 15 | $9C/$9E | -- | $00:146 $10:94 |
| 8 | 16-16 | $40 | vertical, entered going down | $13 |  | 16 | #19 00:$812E BG set 3 EB $68 | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 20 10 12 | $82 $84 -- -- | 0F 0F 20 2A / 0F 0F 00 00 | $9C/$68 | -- | $00:172 $10:68 |
| 9 | 17-19 | $62 | horizontal, vertical, entered going down | $0A |  | 17 18 19 | #10 00:$80E6 | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 20 10 12 | $82 $84 -- -- | 0F 0F 20 2A / 0F 0F 20 27 | $9C/$68 | -- | $00:340 $10:380 |
| 10 | 20-20 | $40 | vertical, entered going down | $00 |  | 20 | -- | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 20 10 12 | $82 $84 -- -- | 0F 0F 20 2A / 0F 0F 20 27 | $9C/$68 | -- | $00:112 $10:128 |
| 11 | 21-21 | $40 | vertical, entered going down | $00 |  | 21 | -- | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 20 10 12 | $82 $84 -- -- | 0F 0F 20 2A / 0F 0F 20 27 | $9C/$68 | -- | $00:132 $10:102 $F0:6 |
| 12 | 22-22 | $40 | vertical, entered going down | $00 |  | 22 | -- | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 20 10 12 | $82 $84 -- -- | 0F 0F 20 2A / 0F 0F 20 27 | $9C/$68 | -- | $00:110 $10:128 $F0:2 |
| 13 | 23-24 | $61 | horizontal, vertical, entered going down | $28 |  | 23 24 | #40 00:$81D6 | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 20 10 12 | $82 $84 -- -- | 0F 0F 20 15 / 0F 0F 20 2B | $9C/$68 | -- | $00:212 $10:268 |
| 14 | 25-25 | $40 | vertical, entered going down | $28 |  | 25 | #40 00:$81D6 | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 20 10 12 | $82 $84 -- -- | 0F 0F 20 15 / 0F 0F 20 2B | $9C/$68 | -- | $00:106 $10:134 |
| 15 | 26-26 | $60 | horizontal, vertical, entered going down | $02 |  | 26 | #2 00:$80A6 | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 20 10 12 | $82 $84 -- -- | 0F 0F 20 2A / 0F 0F 25 15 | $9C/$68 | -- | $00:124 $10:116 |
| 16 | 27-27 | $20 | horizontal | $80 | y | 27 | -- | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 20 10 12 | $82 $84 -- -- | 0F 0F 20 2A / 0F 0F 25 15 | $9C/$68 | -- | $00:84 $10:156 |
| 17 | 28-28 | $20 | horizontal | $BA | y | 28 | #58 00:$8266 | 0F 20 01 01 / 0F 20 1C 11 / 0F 23 12 03 / 0F 20 10 12 | $82 $84 -- -- | 0F 0F 20 2C / 0F 0F 20 1A | $9C/$68 | -- | $00:143 $10:97 |

Pal-anim programs: $82 ($DD2D, file 0x3DD3D): 4 steps x 9 frames: 20 01 01 | 20 11 01 | 20 1C 11 | 20 01 1C; $84 ($DD39, file 0x3DD49): 4 steps x 9 frames: 20 1C 11 | 20 01 1C | 20 01 01 | 20 11 01; $94 ($DD80, file 0x3DD90): 4 steps x 9 frames: 20 01 15 | 20 11 25 | 20 1C 11 | 20 01 1C; $97 ($DD8E, file 0x3DD9E): 4 steps x 9 frames: 20 1C 11 | 20 01 1C | 20 01 15 | 20 11 25.

Sprite CHR: per object (see each type's sprite_chr_banks), not per room; the weapon bank $ED is R3.

### Object list

| idx | screen | x | y | code | type | anim | shape | hp | flags | xvel | name | room |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 1 | 8 | 184 | $00 | $10 | $48 | $80 | 2 | $08 | 0.80 | Rider carrier (Crystal) | 0 |
| 1 | 1 | 120 | 168 | $00 | $10 | $48 | $80 | 2 | $08 | 0.80 | Rider carrier (Crystal) | 0 |
| 2 | 2 | 64 | 152 | $00 | $10 | $48 | $80 | 2 | $08 | 0.80 | Rider carrier (Crystal) | 0 |
| 3 | 2 | 160 | 152 | $00 | $10 | $48 | $80 | 2 | $08 | 0.80 | Rider carrier (Crystal) | 0 |
| 4 | 3 | 80 | 80 | $60 | $67 | $8F | $C0 | 1 | $00 | 1.00 | Walker (Crystal) | 1 |
| 5 | 3 | 112 | 112 | $60 | $67 | $8F | $C0 | 1 | $00 | 1.00 | Walker (Crystal) | 1 |
| 6 | 4 | 160 | 184 | $00 | $10 | $48 | $80 | 2 | $08 | 0.80 | Rider carrier (Crystal) | 2 |
| 7 | 5 | 32 | 184 | $00 | $10 | $48 | $80 | 2 | $08 | 0.80 | Rider carrier (Crystal) | 2 |
| 8 | 5 | 112 | 48 | $0A | $26 | $22 | $96 | 0 | $84 | 1.50 | Falling crystal (Crystal) | 2 |
| 9 | 5 | 176 | 48 | $0A | $26 | $22 | $96 | 0 | $84 | 1.50 | Falling crystal (Crystal) | 2 |
| 10 | 5 | 240 | 48 | $0A | $26 | $22 | $96 | 0 | $84 | 1.50 | Falling crystal (Crystal) | 2 |
| 11 | 6 | 32 | 48 | $0A | $26 | $22 | $96 | 0 | $84 | 1.50 | Falling crystal (Crystal) | 2 |
| 12 | 6 | 80 | 48 | $0A | $26 | $22 | $96 | 0 | $84 | 1.50 | Falling crystal (Crystal) | 2 |
| 13 | 6 | 128 | 48 | $0A | $26 | $22 | $96 | 0 | $84 | 1.50 | Falling crystal (Crystal) | 2 |
| 14 | 6 | 176 | 48 | $0A | $26 | $22 | $96 | 0 | $84 | 1.50 | Falling crystal (Crystal) | 2 |
| 15 | 7 | 48 | 152 | $80 | $22 | $07 | $00 | 0 | $84 | 1.00 | Eddie (item giver) | 3 |
| 16 | 8 | 144 | 162 | $18 | $2A | $4D | $88 | 3 | $00 | 1.00 | Crystal shooter (opens to fire) | 4 |
| 17 | 9 | 112 | 48 | $0A | $26 | $22 | $96 | 0 | $84 | 1.50 | Falling crystal (Crystal) | 4 |
| 18 | 9 | 152 | 98 | $18 | $2A | $4D | $88 | 3 | $00 | 1.00 | Crystal shooter (opens to fire) | 4 |
| 19 | 9 | 192 | 48 | $0A | $26 | $22 | $96 | 0 | $84 | 1.50 | Falling crystal (Crystal) | 4 |
| 20 | 10 | 24 | 50 | $18 | $2A | $4D | $88 | 3 | $00 | 1.00 | Crystal shooter (opens to fire) | 4 |
| 21 | 10 | 144 | 48 | $0A | $26 | $22 | $96 | 0 | $84 | 1.50 | Falling crystal (Crystal) | 4 |
| 22 | 10 | 192 | 82 | $18 | $2A | $4D | $88 | 3 | $00 | 1.00 | Crystal shooter (opens to fire) | 4 |
| 23 | 11 | 80 | 200 | $15 | $31 | $01 | $C8 | 3 | $00 | 0.50 | Triple-shot walker (Crystal) | 5 |
| 24 | 11 | 144 | 176 | $27 | $2E | $52 | $00 | 0 | $89 | 1.00 | Diagonal lift (Crystal) | 5 |
| 25 | 12 | 112 | 152 | $60 | $67 | $8F | $C0 | 1 | $00 | 1.00 | Walker (Crystal) | 6 |
| 26 | 12 | 144 | 120 | $60 | $67 | $8F | $C0 | 1 | $00 | 1.00 | Walker (Crystal) | 6 |
| 27 | 12 | 176 | 88 | $60 | $67 | $8F | $C0 | 1 | $00 | 1.00 | Walker (Crystal) | 6 |
| 28 | 13 | 0 | 56 | $60 | $67 | $8F | $C0 | 1 | $00 | 1.00 | Walker (Crystal) | 6 |
| 29 | 13 | 48 | 56 | $60 | $67 | $8F | $C0 | 1 | $00 | 1.00 | Walker (Crystal) | 6 |
| 30 | 13 | 240 | 82 | $06 | $18 | $23 | $92 | 6 | $00 | 2.00 | Shield walker (Crystal) | 6 |
| 31 | 14 | 112 | 114 | $06 | $18 | $23 | $92 | 6 | $00 | 2.00 | Shield walker (Crystal) | 6 |
| 32 | 14 | 176 | 146 | $06 | $18 | $23 | $92 | 6 | $00 | 2.00 | Shield walker (Crystal) | 6 |
| 33 | 15 | 16 | 96 | $02 | $13 | $27 | $C0 | 1 | $00 | 1.50 | Bomber (Crystal) | 7 |
| 34 | 15 | 48 | 48 | $02 | $13 | $27 | $C0 | 1 | $00 | 1.50 | Bomber (Crystal) | 7 |
| 35 | 15 | 208 | 184 | $81 | $B6 | $72 | $00 | 0 | $80 | 1.00 | Placed item | 7 |
| 36 | 16 | 48 | 128 | $02 | $13 | $27 | $C0 | 1 | $00 | 1.50 | Bomber (Crystal) | 8 |
| 37 | 16 | 192 | 160 | $02 | $13 | $27 | $C0 | 1 | $00 | 1.50 | Bomber (Crystal) | 8 |
| 38 | 16 | 232 | 192 | $02 | $13 | $27 | $C0 | 1 | $00 | 1.50 | Bomber (Crystal) | 8 |
| 39 | 18 | 48 | 200 | $15 | $31 | $01 | $C8 | 3 | $00 | 0.50 | Triple-shot walker (Crystal) | 9 |
| 40 | 18 | 112 | 108 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 9 |
| 41 | 18 | 168 | 104 | $82 | $B6 | $73 | $00 | 0 | $84 | 1.00 | Placed item | 9 |
| 42 | 18 | 240 | 108 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 9 |
| 43 | 19 | 16 | 200 | $15 | $31 | $01 | $C8 | 3 | $00 | 0.50 | Triple-shot walker (Crystal) | 9 |
| 44 | 19 | 112 | 172 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 9 |
| 45 | 19 | 144 | 140 | $05 | $17 | $2E | $D1 | 2 | $00 | 2.00 | Floor roller (Charge, Crystal) | 9 |
| 46 | 22 | 80 | 128 | $8F | $B6 | $80 | $00 | 0 | $80 | 1.00 | Placed item | 12 |
| 47 | 23 | 128 | 184 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 13 |
| 48 | 23 | 192 | 184 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 13 |
| 49 | 24 | 80 | 152 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 13 |
| 50 | 24 | 112 | 152 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 13 |
| 51 | 24 | 144 | 120 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 13 |
| 52 | 24 | 176 | 88 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 13 |
| 53 | 25 | 104 | 120 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 14 |
| 54 | 25 | 168 | 88 | $32 | $53 | $74 | $C0 | 1 | $80 | 2.00 | Rising walker (Napalm, Crystal) | 14 |
| 55 | 26 | 192 | 164 | $0C | $20 | $39 | $EE | 13 | $08 | 1.00 | Big jumper (Napalm, Crystal) | 15 |
| 56 | 28 | 216 | 0 | $66 | $B3 | $1F | $00 | 0 | $04 | 1.00 | Boss intro shell | 17 |

## Enemy types

Weapon damage abbreviations: B buster (1, full charge 3), Wa Water Wave, Gy Gyro Attack, Cr Crystal Eye, Na Napalm Bomb, Ar Super Arrow, St Power Stone, Gr Gravity Hold, Ch Charge Kick, Sc Star Crash, Co Rush Coil, Je Rush Jet, Be Beat. Anims: id: phases x frames shown (record ids).

### $04 Train drop trigger (Charge)

- Stages [5]. AI $0A:$A676 (file 0x14686), anim bank $12. HP 0, contact damage 0 (1C:$85C7 (file 0x385D7)). Shape $00 (no contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x40: flags 0x00, shape 0x00, anim 0x00, hp 0, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 0A:$A676, Charge screens 10 and 25 (x 240, y 192 = the end of each train-roof room). When the player touches it (fixed $EF87) and the object's y >= player y: player state $30 = 9, player x/y = object x/y, player behind-BG flag (bit4) set; the object deletes itself. Player state 9 (bank 1B $85D4): anim 7, raw gravity fall (no terrain) until y > $E0; then flags $24, state 10, y $E8, fade out (fixed $C3F1). State 10 (1B:$8606): loads the 16 BG colours from bank 1B $8EFB (0F 20 11 01 / 0F 20 10 00 / 0F 21 19 09 / 0F 20 27 17), EB = $F0, y 0, fade in (fixed $C3EB), x $30, state 0. The player drops through the roof into the next room (the train interior, entered going down). How the room index advances during state 9/10 was not traced (uncertain).
- States: armed: touch -> player state 9.
- Anims: none (invisible).
- MM6: no MM6 equivalent; needs a scripted player drop + palette/CHR swap.

### $09 Water-bob controller (Star)

- Stages [4]. AI $05:$A070 (file 0x0A080), anim bank $12. HP 0, contact damage 0 (1C:$85CC (file 0x385DC)). Shape $00 (no contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x47: flags 0x00, shape 0x00, anim 0x00, hp 0, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 05:$A070, Star screen 17. Sets $1E = $80 (disables the broken-block bitmap lookups) and $23 = $17, starts IRQ mode 1 (irq.asm _irq_star_wily1_press): $78 = $80, $79 = $22, split scanline $9F. The object's own y moves 0.5 px/f, reversing every 128 frames; each frame $FA = object y and $FD = 2. The BG above the split is drawn shifted by $FA (bobs by up to 64 px); terrain lookups add $FA so collision follows the drawn BG.
- States: bob: y +-0.5 px/f, reverse every 128 frames; $FA = y.
- Anims: none (invisible).
- MM6: IRQ split + moving BG layer: use the MM6 split layer (MM6_OBJECT_NOTES section 10) as for MM4 Dust/Dive.

### $10 Rider carrier (Crystal)

- Stages [7]. AI $1C:$8A65 (file 0x38A75), anim bank $12. HP 2, contact damage 3 (1C:$85D3 (file 0x385E3)). Shape $80 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x00: flags 0x08, shape 0x80, anim 0x48, hp 2, xvel 0.80 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit3: 48 px off-camera margin before despawn (else deleted as soon as its page differs from the camera page). Buster hits: 2.
- Weapons: B 1 Wa 1 Gy 2 Cr 2 Na 2 Ar 2 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 2.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$8A65. Spawns its rider $11 (shape $C1, hp 3, anim $47) 24 px above. Moves at 0.80 px/f, reversing every 60 frames; the carrier itself is not shootable except through its weapon box (shape $80 = contact only).
- States: move (anim $48): 0.8 px/f, reverse every 60.
- Children: $11 (own sections).
- Anims: $48: 4 x9 ($32 $33 $34 $33). Sprite CHR banks (1 KB): $3A.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $11 Rider

- Stages spawned. Parent: $10. AI $1C:$8B12 (file 0x38B22), anim bank $12. HP 3, contact damage 3 (1C:$85D4 (file 0x385E4)). Shape $C1 (contact, shootable, index 1; contact range x<14 y<18, weapon range x<9 y<8, hitbox 18x16).
- Spawn: spawned by code (parent 10). Buster hits: 3.
- Weapons: B 1 Wa 1 Gy 3 Cr 2 Na 3 Ar 3 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 3.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$8B12: rides 24 px above the carrier, bobbing at 2.0 px/f and reversing every 20 frames. When the carrier dies it hops off with yvel 5.A8 and 1.41 px/f.
- Anims: $47: 8 x5 ($4E $4F $50 $51 $52 $53 $6F $70). Sprite CHR banks (1 KB): $3A.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $13 Bomber (Crystal)

- Stages [7]. AI $1C:$8DE5 (file 0x38DF5), anim bank $12. HP 1, contact damage 5 (1C:$85D6 (file 0x385E6)). Shape $C0 (contact, shootable, index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x02: flags 0x00, shape 0xC0, anim 0x27, hp 1, xvel 1.50 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$8DE5. Flies at 1.50 px/f. When over the player (|dx| < 8) it drops a type $14 bomb (anim $2B, y+16) plus a type $01 effect (anim $2A).
- States: fly (anim $27): 1.5 px/f; drop (anim $28): |dx|<8.
- Children: $14 (own sections).
- Anims: $27: 2 x3 ($3B $3C); $28: 12 x3 ($3D $3E $3D $3E $3F $40 $3F $40 $41 $42 $41 $42). Sprite CHR banks (1 KB): $3D.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $14 Bomber bomb

- Stages spawned. Parent: $13. AI $1C:$8E57 (file 0x38E67), anim bank $12. HP 1, contact damage 6 (1C:$85D7 (file 0x385E7)). Shape $C1 (contact, shootable, index 1; contact range x<14 y<18, weapon range x<9 y<8, hitbox 18x16).
- Spawn: spawned by code (parent 13). Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$8E57: falls with gravity; explodes on the ground.
- Anims: $2B: 1 x9 ($47). Sprite CHR banks (1 KB): $3D.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $15 Drifting mine (Star)

- Stages [4]. AI $1C:$90FB (file 0x3910B), anim bank $12. HP 1, contact damage 3 (1C:$85D8 (file 0x385E8)). Shape $C0 (contact, shootable, index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x03: flags 0x00, shape 0xC0, anim 0x90, hp 1, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$90FB. Moves diagonally at 1.0 px/f in x and y toward the player. When within 50 px it homes at speed 1.0 (16-direction aim, fixed $ECC2/$F470), re-aiming every 30 frames. When it touches the player it pauses 30 frames.
- States: drift (anim $90): diagonal 1.0/1.0 toward player; home (anim $90): |d|<50: aim every 30 frames at 1.0; pause (anim $90): 30 frames after touching the player.
- Anims: $90: 6 x4 ($D4 $D5 $D6 $D7 $D8 $D9). Sprite CHR banks (1 KB): $2F.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $16 Hopper (Napalm)

- Stages [6]. AI $1C:$96D6 (file 0x396E6), anim bank $12. HP 3, contact damage 6 (1C:$85D9 (file 0x385E9)). Shape $CB (contact, shootable, index 11; contact range x<20 y<24, weapon range x<15 y<14, hitbox 30x28).
- Spawn: code 0x04: flags 0x00, shape 0xCB, anim 0x49, hp 3, xvel 2.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 3.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 2 Ar 1 St 1 Gr 1 Ch 2 Sc 1 Co 1 Je 1 Be 2.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$96D6. Jumps with sound $45, yvel 4.00, shape $F1 while airborne, 2.0 px/f horizontally (probes $1E vertical, $24 horizontal). After touching the player it rests 90 frames.
- States: rest (anim $49): on ground; jump (anim $37): yvel 4.00, sound $45; land (anim $38): .
- Sounds (immediates passed to fixed $EC5D in the routine): $45.
- Anims: $49: 2 x9 ($96 $B5); $37: 1 x9 ($90); $38: 4 x7 ($94 $95 $96 $96). Sprite CHR banks (1 KB): $1D.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $17 Floor roller (Charge, Crystal)

- Stages [5, 7]. AI $1C:$8F5D (file 0x38F6D), anim bank $12. HP 2, contact damage 3 (1C:$85DA (file 0x385EA)). Shape $D1 (contact, shootable, index 17; contact range x<16 y<16, weapon range x<11 y<6, hitbox 22x12).
- Spawn: code 0x05: flags 0x00, shape 0xD1, anim 0x2E, hp 2, xvel 2.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 2.
- Weapons: B 1 Wa 1 Gy 2 Cr 2 Na 2 Ar 2 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 2.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$8F5D. Rolls at 2.0 px/f along the floor: vertical probe $0B keeps it on the ground, horizontal probe $0C; continues while the floor ahead is solid. At a ledge or wall it waits 30 frames, then reverses.
- States: roll (anim $2E): 2.0 px/f; wait (anim $2E): 30 frames at ledge/wall, then reverse.
- Anims: $2E: 4 x5 ($54 $55 $56 $55). Sprite CHR banks (1 KB): $32.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $18 Shield walker (Crystal)

- Stages [7]. AI $1D:$A43D (file 0x3A44D), anim bank $12. HP 6, contact damage 6 (1C:$85DB (file 0x385EB)). Shape $92 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 18; contact range x<16 y<26, weapon range x<11 y<16, hitbox 22x32).
- Spawn: code 0x06: flags 0x00, shape 0x92, anim 0x23, hp 6, xvel 2.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 6.
- Weapons: B 1 Wa 1 Gy 2 Cr 2 Na 3 Ar 2 St 1 Gr 0 Ch 0 Sc 1 Co 1 Je 1 Be 6. Special: Ch bit7: the player still takes contact damage during Charge Kick.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$A43D. Walks at 2.0 px/f; turns at walls and ledges (anim $24). Only hurt by shots travelling in the direction it faces (i.e. from behind); frontal shots deflect.
- States: walk (anim $23): 2.0 px/f; turn (anim $24): wall/ledge.
- Anims: $23: 2 x3 ($71 $72); $24: 5 x5 ($73 $74 $75 $74 $73). Sprite CHR banks (1 KB): $33.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $19 Bomb-dropping flier (Charge)

- Stages [5]. AI $1C:$8FA0 (file 0x38FB0), anim bank $12. HP 1, contact damage 5 (1C:$85DC (file 0x385EC)). Shape $D2 (contact, shootable, index 18; contact range x<16 y<26, weapon range x<11 y<16, hitbox 22x32).
- Spawn: code 0x07: flags 0x00, shape 0xD2, anim 0x31, hp 1, xvel 1.20 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 1.
- Weapons: B 1 Wa 0 Gy 1 Cr 1 Na 1 Ar 0 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$8FA0. Flies horizontally at 1.20 px/f (spawn velocity index, = 1+$33/256). When the 16-direction angle to the player is 6 or $A (below-right/below-left) it switches to anim $32 and drops bombs of type $1A (shape $CA, hp 1, anim $33, y+20) at anim phases 4, 8 and $C; at phase $D it switches to anim $34 and flies on.
- States: fly (anim $31): 1.20 px/f; bomb (anim $32): phases 4/8/$C: $1A; leave (anim $34): phase $D.
- Children: $1A (own sections).
- Anims: $31: 2 x5 ($5D $5E); $32: 14 x5 ($5D $5E $5F $60 $61 $62 $63 $64 $65 $66 $67 $68 $69 $6A); $34: 2 x5 ($69 $6A). Sprite CHR banks (1 KB): $14.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $1A Flier bomb

- Stages spawned. Parent: $19. AI $1C:$9011 (file 0x39021), anim bank $12. HP 1, contact damage 6 (1C:$85DD (file 0x385ED)). Shape $CA (contact, shootable, index 10; contact range x<14 y<14, weapon range x<9 y<4, hitbox 18x8).
- Spawn: spawned by code (parent 19). Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 0 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$9011: falls with gravity (probe 6); on landing explodes (type $01 effect).
- Anims: $33: 1 x9 ($6B). Sprite CHR banks (1 KB): $14.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $1B Pop-up gunner (Napalm)

- Stages [6]. AI $1C:$8B61 (file 0x38B71), anim bank $12. HP 4, contact damage 4 (1C:$85DE (file 0x385EE)). Shape $93 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 19; contact range x<14 y<28, weapon range x<9 y<18, hitbox 18x36).
- Spawn: code 0x08: flags 0x00, shape 0x93, anim 0x43, hp 4, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 4.
- Weapons: B 1 Wa 1 Gy 2 Cr 2 Na 3 Ar 3 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 4.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$8B61. Hides until |dx| < $50 and |dy| < $20. Rises (y and shape step through tables in 1C:$8Cxx), fires a type $1C shot (shape $C1, anim $46, 2.0 px/f, sound $3C), sinks; waits 60 frames between cycles.
- States: hidden (anim $43): ; rise/fire (anim $44): shot $1C, sound $3C; sink (anim $45): ; rest: 60 frames.
- Children: $1C (own sections).
- Sounds (immediates passed to fixed $EC5D in the routine): $3C.
- Anims: $43: 3 x9 ($29 $2A $2B); $44: 4 x9 ($2E $2F $2F $2E); $45: 6 x5 ($2B $2B $2C $2D $2D $2E). Sprite CHR banks (1 KB): $3B.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $1C Pop-up gunner shot

- Stages spawned. Parent: $1B. AI $1C:$8CBC (file 0x38CCC), anim bank $12. HP 1, contact damage 4 (1C:$85DF (file 0x385EF)). Shape $C1 (contact, shootable, index 1; contact range x<14 y<18, weapon range x<9 y<8, hitbox 18x16).
- Spawn: spawned by code (parent 1B). Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: Straight mover (1C:$8CBC), 2.0 px/f; shootable (hp 1).
- Anims: $46: 1 x9 ($30). Sprite CHR banks (1 KB): $3B.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $1D Shelled walker (Charge)

- Stages [5]. AI $1D:$A832 (file 0x3A842), anim bank $12. HP 1, contact damage 4 (1C:$85E0 (file 0x385F0)). Shape $89 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 9; contact range x<20 y<28, weapon range x<15 y<18, hitbox 30x36).
- Spawn: code 0x09: flags 0x00, shape 0x89, anim 0x26, hp 1, xvel 0.50 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$A832. Walks at 0.5 px/f with shape $89 (contact, not shootable); turns at walls with anim $36. When |dx| < $50 and |dy| < $28 it opens: anim $25, shape $C9 (shootable), sound $3D, xvel 2.00; fires 3 type $55 shots (anim $9D) at 16-direction angles 2/4/6 (facing right) or $A/$C/$E (facing left), speed group $40 = 2.5 px/f, then pauses 60 frames. After 240 frames it becomes the $2F multi-explosion.
- States: walk (anim $26): 0.5 px/f, closed; turn (anim $36): at walls; open (anim $25): shape $C9, sound $3D, 3 shots; pause (anim $25): 60 frames; expire: after 240: -> $2F.
- Children: $55, $2F (own sections).
- Sounds (immediates passed to fixed $EC5D in the routine): $3D.
- Anims: $26: 4 x7 ($8B $8C $8D $8E); $36: 2 x7 ($8F $8F); $25: 4 x7 ($76 $88 $89 $8A). Sprite CHR banks (1 KB): $37.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $20 Big jumper (Napalm, Crystal)

- Stages [6, 7]. AI $1C:$9264 (file 0x39274), anim bank $12. HP 13, contact damage 8 (1C:$85E3 (file 0x385F3)). Shape $EE (contact, shootable, index 46; contact range x<24 y<36, weapon range x<19 y<26, hitbox 38x52).
- Spawn: code 0x0C: flags 0x08, shape 0xEE, anim 0x39, hp 13, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit3: 48 px off-camera margin before despawn (else deleted as soon as its page differs from the camera page). Buster hits: 13.
- Weapons: B 1 Wa 1 Gy 4 Cr 2 Na 4 Ar 3 St 1 Gr 1 Ch 1 Sc 3 Co 1 Je 1 Be 4.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$9264, hp 13. Waits 60 frames, then jumps with xvel 1.C4 and yvel 5.A8 toward the player. If the player is directly below (16-direction angle 8) it hovers 10 frames, then dives at 4.00 px/f. On landing: anim $3A, sound $36, then a 42-frame wait.
- States: wait (anim $39): 60 frames; jump (anim $39): x 1.C4, y 5.A8; hover (anim $39): angle 8: 10 frames; dive (anim $39): 4.00 px/f down; land (anim $3A): sound $36, 42 frames.
- Sounds (immediates passed to fixed $EC5D in the routine): $36.
- Anims: $39: 2 x9 ($77 $78); $3A: 4 x5 ($77 $7E $77 $7E). Sprite CHR banks (1 KB): $18.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $21 Gunship (Napalm)

- Stages [6]. AI $1C:$933E (file 0x3934E), anim bank $12. HP 4, contact damage 4 (1C:$85E4 (file 0x385F4)). Shape $D7 (contact, shootable, index 23; contact range x<18 y<28, weapon range x<13 y<18, hitbox 26x36).
- Spawn: code 0x0D: flags 0x00, shape 0xD7, anim 0x3C, hp 4, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 4.
- Weapons: B 1 Wa 1 Gy 3 Cr 2 Na 3 Ar 2 St 1 Gr 1 Ch 3 Sc 1 Co 1 Je 1 Be 2.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$933E, hp 4. Waits 60 frames, then flies toward the player at speed group $18 = 1.6 px/f for $28 frames. Aim pose anim from $9447[angle] ($3C/$3D/$3E). Fires a $55 shot (shape $86, anim = pose + 3) with velocities from the octant tables $945F/$9467 (x) and $946F/$9477 (y), dir $9457, spawn offset $944F; 8 frames between shots. Then moves vertically to y $40 at 2.66 px/f.
- States: wait (anim $3D): 60 frames; approach (anim $3D): 1.6 px/f for 40 frames; aim/shoot (anim $3C): pose by angle, shot $55; climb (anim $3D): to y $40 at 2.66 px/f.
- Children: $55 (own sections).
- Anims: $3C: 2 x3 ($7F $80); $3D: 2 x3 ($81 $82); $3E: 2 x3 ($83 $84). Sprite CHR banks (1 KB): $19.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $22 Eddie (item giver)

- Stages [6, 7]. AI $1D:$ACC2 (file 0x3ACD2), anim bank $16. HP 0, contact damage 0 (1C:$85E5 (file 0x385F5)). Shape $00 (no contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x80: flags 0x84, shape 0x00, anim 0x07, hp 0, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit7: keep spawn facing (no hflip toward player); bit2: invisible / not drawn. Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 1D:$ACC2, anim bank $16. Walks until |dx| < $20, then drops item type $57 with a random anim from $ADC4 (= $78, $74, $76, $72, $78, $74, $76, $78 by RNG & 7). Waits 80 frames, then flies away with reverse gravity (fixed $E9E1). $5D is incremented when the item is picked up (marks Eddie as used; meaning of $5D otherwise uncertain).
- States: walk (anim $07): until |dx|<$20; give (anim $08): drop $57; wait (anim $04): 80 frames; leave (anim $09): reverse gravity.
- Children: $57 (own sections).
- Anims: $07: 4 x5 ($12 $13 $14 $13); $04: 1 x9 ($0C); $08: 6 x9 ($13 $13 $15 $16 $16 $16); $09: 4 x3 ($19 $17 $18 $17). Sprite CHR banks (1 KB): $23 $3C.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $24 Bubble spawner (invisible)

- Stages [4, 6]. AI $1C:$977D (file 0x3978D), anim bank $12. HP 0, contact damage 0 (1C:$85E7 (file 0x385F7)). Shape $00 (no contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x10: flags 0x84, shape 0x00, anim 0x4F, hp 0, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit7: keep spawn facing (no hflip toward player); bit2: invisible / not drawn. Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 1C:$977D, flags $84 (invisible). When |dx| < $20 and its previous child is gone, spawns type $25 (shape $D0, hp 10, anim $4F) with yvel 5.00 up for 25 frames.
- States: wait: |dx|<$20 and child gone; spawn: $25 hp 10, yvel 5.00 up.
- Children: $25 (own sections).
- Anims: none (invisible).
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $25 Rising/falling bubble block

- Stages spawned. Parent: $24. AI $1C:$97BB (file 0x397CB), anim bank $12. HP 10, contact damage 1 (1C:$85E8 (file 0x385F8)). Shape $D0 (contact, shootable, index 16; contact range x<14 y<24, weapon range x<9 y<14, hitbox 18x28).
- Spawn: spawned by code (parent 24). Buster hits: 10.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 3 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$97BB. Rises at 5.00 px/f for 25 frames (anim $4F), then plays its anim phases; at phase 2 with timer $0A switches to anim $51 and falls 1 px/f forever (raw, no terrain); deleted off-screen.
- States: rise (anim $4F): 5.00 up for 25 frames; fall (anim $51): 1 px/f down forever.
- Anims: $4F: 3 x11 ($97 $98 $99); $51: 2 x6 ($9A $99). Sprite CHR banks (1 KB): $1E.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $26 Falling crystal (Crystal)

- Stages [7]. AI $1D:$A7BE (file 0x3A7CE), anim bank $12. HP 0, contact damage 4 (1C:$85E9 (file 0x385F9)). Shape $96 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 22; contact range x<12 y<18, weapon range x<7 y<8, hitbox 14x16).
- Spawn: code 0x0A: flags 0x84, shape 0x96, anim 0x22, hp 0, xvel 1.50 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit7: keep spawn facing (no hflip toward player); bit2: invisible / not drawn. Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0. Special: Wa bit7: deleted outright by Water Wave (enemy projectile); Sc bit7: deleted outright by Star Crash (enemy projectile).
- Death: n/a (no damage table entry / effect).
- Behaviour: 1D:$A7BE. Resets to y $30 at its spawn x and falls with gravity, no terrain. When y >= $E8 or when destroyed it waits $A82E[RNG&3] = 10, 60, 120 or 10 frames and falls again (invisible while waiting).
- States: fall (anim $22): gravity, no terrain; wait: 10/60/120/10 frames.
- Anims: $22: 12 x4 ($35 $36 $37 $38 $35 $36 $37 $36 $35 $36 $37 $36). Sprite CHR banks (1 KB): $10.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $2A Crystal shooter (opens to fire)

- Stages [7]. AI $1C:$8E61 (file 0x38E71), anim bank $12. HP 3, contact damage 6 (1C:$85ED (file 0x385FD)). Shape $88 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 8; contact range x<18 y<22, weapon range x<13 y<12, hitbox 26x24).
- Spawn: code 0x18: flags 0x00, shape 0x88, anim 0x4D, hp 3, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 3.
- Weapons: B 1 Wa 1 Gy 3 Cr 2 Na 3 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 2.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$8E61. Counts 60 frames, then opens (anim $7D; shootable only while open), fires a type $2D shot (shape $87, anim $5A, 2.0 px/f) and waits 120 frames.
- States: closed (anim $4D): 60 frames; open (anim $7D): shot $2D, then 120 frames.
- Children: $2D (own sections).
- Anims: $4D: 2 x3 ($44 $45); $7D: 5 x5 ($CF $CF $D0 $CF $CF). Sprite CHR banks (1 KB): $11.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $2D Crystal cannon shot

- Stages spawned. Parent: $2A. AI $1C:$8F13 (file 0x38F23), anim bank $12. HP None, contact damage 8 (1C:$85F0 (file 0x38600)). Shape $87 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 7; contact range x<10 y<14, weapon range x<5 y<4, hitbox 10x8).
- Spawn: spawned by code (parent 2A). Buster hits: 1.
- Weapons: B 1 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 1 Gr 0 Ch 0 Sc 0 Co 1 Je 1 Be 0. Special: Wa bit7: deleted outright by Water Wave (enemy projectile); Sc bit7: deleted outright by Star Crash (enemy projectile).
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$8F13: plays its anim, then anim $96/$7C (shape $85); travels at 2.0 px/f while the parent is in anim $7D; explodes if the parent dies.
- Anims: $5A: 6 x3 ($46 $47 $48 $B2 $CA $CB); $96: 2 x5 ($D1 $D2); $7C: 10 x5 ($CC $CD $CE $CC $CD $CE $CB $CC $CD $CE). Sprite CHR banks (1 KB): $11.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $2E Diagonal lift (Crystal)

- Stages [7]. AI $1C:$9649 (file 0x39659), anim bank $12. HP 0, contact damage 0 (1C:$85F1 (file 0x38601)). Shape $00 (no contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x27: flags 0x89, shape 0x00, anim 0x52, hp 0, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit7: keep spawn facing (no hflip toward player); bit3: 48 px off-camera margin before despawn (else deleted as soon as its page differs from the camera page); bits0-1: platform type 1 (solid to the player). Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 1C:$9649, flags $89 (platform). Direction = (spawn code & 7) * 2 as a 16-direction angle (code $27 -> 14 = up-left), speed group $08 = 2.0 px/f; run time $96D4[code&1] = $40 / $38 frames. Waits until the player stands on it (player state 0 and contact 1 px above), then moves raw, carrying the player ($39-$3B = dir/xvel); when the run time ends it stops 30 frames, then falls with gravity (fixed $E968).
- States: wait (anim $52): until stood on; move (anim $52): 2.0 px/f, 56 frames for code $27; stop (anim $52): 30 frames; fall (anim $52): gravity.
- Anims: $52: 4 x5 ($9E $9D $9C $9B). Sprite CHR banks (1 KB): $1C.
- MM6: MM6 has carrying platforms; the diagonal run is custom.

### $2F Multi-explosion (harmless)

- Stages spawned. Parent: $1D, $40. AI $1C:$9066 (file 0x39076), anim bank $12. HP None, contact damage 0 (1C:$85F2 (file 0x38602)). Shape $00 (no contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: spawned by code (parent 1D). Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 1C:$9066: 10 type $01 explosions, sound $2B, contact 0.
- Sounds (immediates passed to fixed $EC5D in the routine): $2B.
- Anims: $42: 6 x3 ($22 $23 $24 $25 $26 $00). Sprite CHR banks (1 KB): $04.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $31 Triple-shot walker (Crystal)

- Stages [7]. AI $1C:$9C08 (file 0x39C18), anim bank $16. HP 3, contact damage 7 (1C:$85F4 (file 0x38604)). Shape $C8 (contact, shootable, index 8; contact range x<18 y<22, weapon range x<13 y<12, hitbox 26x24).
- Spawn: code 0x15: flags 0x00, shape 0xC8, anim 0x01, hp 3, xvel 0.50 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 3.
- Weapons: B 1 Wa 1 Gy 2 Cr 2 Na 2 Ar 3 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 3.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$9C08, anim bank $16. Walks (probes $15 vertical, $16 horizontal). At anim timer 2, every other anim cycle, fires 3 type $32 shots (shape $C7, hp 1, anim 2+n, spawn offset index $55/$56) at angles $9C7D = $0E, $00, $02 (up-left, up, up-right), speed group $10 = 4.0 px/f.
- States: walk (anim $01): ; fire (anim $01): every other cycle: 3x $32.
- Children: $32 (own sections).
- Anims: $01: 12 x3 ($01 $02 $03 $02 $04 $05 $06 $05 $07 $08 $09 $08). Sprite CHR banks (1 KB): $23.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $32 Triple-shot pellet

- Stages spawned. Parent: $31. AI $1C:$9C80 (file 0x39C90), anim bank $16. HP 1, contact damage 3 (1C:$85F5 (file 0x38605)). Shape $C7 (contact, shootable, index 7; contact range x<10 y<14, weapon range x<5 y<4, hitbox 10x8).
- Spawn: spawned by code (parent 31). Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$9C80: raw move up plus horizontal at the given velocity.
- Anims: $02: 1 x9 ($0A); $03: 1 x9 ($0B); $04: 1 x9 ($0C). Sprite CHR banks (1 KB): $23.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $33 Catapult (bomb variant)

- Stages [5, 6]. AI $1C:$9DDB (file 0x39DEB), anim bank $12. HP 3, contact damage 6 (1C:$85F6 (file 0x38606)). Shape $CC (contact, shootable, index 12; contact range x<18 y<24, weapon range x<13 y<14, hitbox 26x28).
- Spawn: code 0x16: flags 0x00, shape 0xCC, anim 0x60, hp 3, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 3.
- Weapons: B 1 Wa 1 Gy 1 Cr 2 Na 2 Ar 2 St 1 Gr 1 Ch 2 Sc 1 Co 1 Je 1 Be 3.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$9DDB (variant v = 1): as $3E with $9EC6[1] = 8 (timer), fire phase $9EC8[1] = 2, cycle end phase $9ECA[1] = 5, child y offset $18, child shape $C1 (shootable). Child type $34 (anim $61).
- States: wait (anim $60): child alive; lob (anim $60): phase 2, timer 8: child $34.
- Children: $34 (own sections).
- Anims: $60: 6 x9 ($C3 $C4 $C5 $C6 $C6 $C7). Sprite CHR banks (1 KB): $25.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $34 Catapult bomb

- Stages spawned. Parent: $33. AI $1C:$9ED0 (file 0x39EE0), anim bank $12. HP 1, contact damage 6 (1C:$85F7 (file 0x38607)). Shape $C1 (contact, shootable, index 1; contact range x<14 y<18, weapon range x<9 y<8, hitbox 18x16).
- Spawn: spawned by code (parent 33). Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$9ED0. Falls along the arc with gravity (fixed $E7B7 probe 7) and horizontal terrain probe $0E. On hitting floor or wall: if its anim is $91 it becomes type $5E (shape $81, anim $92, sound $2B, a lingering fire hazard); otherwise it becomes the type $8C damaging multi-explosion (shape $8B).
- States: fly (anim $61): gravity arc; land: -> $5E (anim $91 case) or $8C explosion.
- Children: $5E, $8C (own sections).
- Sounds (immediates passed to fixed $EC5D in the routine): $2B.
- Anims: $61: 1 x9 ($C8); $91: 6 x5 ($E5 $E6 $E7 $E8 $E9 $EA). Sprite CHR banks (1 KB): $12 $25.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $38 Meteor spawner (invisible)

- Stages [4]. AI $1C:$919E (file 0x391AE), anim bank $12. HP 0, contact damage 0 (1C:$85FB (file 0x3860B)). Shape $00 (no contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x11: flags 0x04, shape 0x00, anim 0x4B, hp 0, xvel 0.50 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit2: invisible / not drawn. Buster hits: 1.
- Weapons: B 1 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 1 Je 1 Be 0.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: Invisible controller (flags $04), 1C:$919E. Inactive until the player is past screen 1 x $40; then each frame x = player x - $70 (follows the camera). Every 10 frames, if fewer than 3 objects of type $39 or $01 exist, spawns a type $39 meteor (shape $C1, hp 0, anim $4B) at its own x + r (r = RNG mod $E0) at the top; angle (r&3)+7 capped at 9 (down-right / down / down-left in 16-direction terms), speed group $28 = 3.0 px/f (fixed $F470).
- States: wait: until player page/x past screen 1 x $40; follow+spawn: x = player x - $70; every 10 frames spawn $39 if count($39,$01) < 3.
- Children: $39 (own sections).
- Anims: none (invisible).
- MM6: no MM6 equivalent (MM6 has no meteor rain); implement as a C controller.

### $39 Falling meteor

- Stages spawned. Parent: $38. AI $1C:$923F (file 0x3924F), anim bank $12. HP 0, contact damage 3 (1C:$85FC (file 0x3860C)). Shape $C1 (contact, shootable, index 1; contact range x<14 y<18, weapon range x<9 y<8, hitbox 18x16).
- Spawn: spawned by code (parent 38). Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: Moves along its spawn vector (3.0 px/f, angle 7-9) with the vertical terrain probe $17 (fixed $EA52-style). On touching ground it turns into type $01 (explosion effect, anim $42) with sound $2B. hp 0 = dies to any damaging hit (buster table 1).
- States: fall (anim $4B): move along vector, vertical probe $17; hit ground: -> type $01 explosion, sound $2B.
- Anims: $4B: 7 x3 ($06 $07 $08 $09 $28 $29 $00). Sprite CHR banks (1 KB): $33.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $3B Capsule jumper (Star)

- Stages [4]. AI $1D:$A000 (file 0x3A010), anim bank $12. HP 3, contact damage 4 (1C:$85FE (file 0x3860E)). Shape $C8 (contact, shootable, index 8; contact range x<18 y<22, weapon range x<13 y<12, hitbox 26x24).
- Spawn: code 0x2B: flags 0x00, shape 0xC8, anim 0x6C, hp 3, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 3.
- Weapons: B 1 Wa 3 Gy 3 Cr 1 Na 1 Ar 3 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 2.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$A000. Dormant (anim $6C) until the player presses B or |dx| < $50; then anim $6D. Falls with gravity (fixed $E7B7, probe $21). On landing enters phase 1; at timer 8 it jumps with yvel 9.6F (+ = up). While airborne, every 180 frames, if its previous shot is gone, it faces the player and fires 2 shots of type $3C (shape $87, anim $6E) at the 16-direction angle to the player +-1 (bank 1D $A089/$A09D), speed group $08 = 2.0 px/f. Star Man's stage has low gravity in its water ($15), which this jump relies on (see gimmicks).
- States: dormant (anim $6C): until B pressed or |dx|<$50; active (anim $6D): gravity fall probe $21; on land wait 8 then yvel 9.6F; shoot every 180 frames.
- Children: $3C (own sections).
- Anims: $6C: 1 x9 ($E1); $6D: 2 x9 ($E2 $E3). Sprite CHR banks (1 KB): $2C.
- MM6: no shared code.

### $3C Capsule jumper shot

- Stages spawned. Parent: $3B. AI $1C:$8CBC (file 0x38CCC), anim bank $12. HP None, contact damage 3 (1C:$85FF (file 0x3860F)). Shape $87 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 7; contact range x<10 y<14, weapon range x<5 y<4, hitbox 10x8).
- Spawn: spawned by code (parent 3B). Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0. Special: Wa bit7: deleted outright by Water Wave (enemy projectile); Sc bit7: deleted outright by Star Crash (enemy projectile).
- Death: n/a (no damage table entry / effect).
- Behaviour: Straight mover (1C:$8CBC: raw x+y move at the parent-given velocity, no terrain). Deleted off-screen.
- Anims: $6E: 1 x9 ($E4). Sprite CHR banks (1 KB): $2C.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $3E Catapult (Star variant)

- Stages [4]. AI $1C:$9DDB (file 0x39DEB), anim bank $12. HP 3, contact damage 5 (1C:$8601 (file 0x38611)). Shape $CD (contact, shootable, index 13; contact range x<20 y<20, weapon range x<15 y<10, hitbox 30x20).
- Spawn: code 0x2C: flags 0x04, shape 0xCD, anim 0x6F, hp 3, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit2: invisible / not drawn. Buster hits: 3.
- Weapons: B 1 Wa 1 Gy 1 Cr 2 Na 2 Ar 3 St 1 Gr 0 Ch 1 Sc 2 Co 1 Je 1 Be 2.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$9DDB (shared with $33; variant v = type & 1 = 0). Faces the player. Waits until its last child is gone; then anim phases run; when the anim timer reaches $9EC6[v] = 4 and phase = $9EC8[v] = 7 it lobs a child of type $3F (= type+1; shape $9ECE[v] = $87, hp 1, anim = own anim + 1 = $70) from y - $9ECC[v] = y-$10 with yvel 5.A8 (+ = up) and an x velocity aimed at the player (bank 1C $854D jump-arc). Phase $9ECA[v] = $0A ends the cycle. On stage 4 its y follows the water bob: y = base - $FA.
- States: wait (anim $6F): child alive; wind-up (anim $6F): anim phases; lob (anim $6F): phase 7, timer 4: child $3F.
- Children: $3F (own sections).
- Anims: $6F: 11 x5 ($E5 $E5 $E5 $E6 $E7 $E8 $E8 $E8 $E9 $EA $E9). Sprite CHR banks (1 KB): $2D.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $3F Catapult ball (Star)

- Stages spawned. Parent: $3E. AI $1D:$A0B2 (file 0x3A0C2), anim bank $12. HP 1, contact damage 4 (1C:$8602 (file 0x38612)). Shape $87 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 7; contact range x<10 y<14, weapon range x<5 y<4, hitbox 10x8).
- Spawn: spawned by code (parent 3E). Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0. Special: Wa bit7: deleted outright by Water Wave (enemy projectile); Sc bit7: deleted outright by Star Crash (enemy projectile).
- Death: n/a (no damage table entry / effect).
- Behaviour: 1D:$A0B2: ballistic (gravity, no terrain) along the arc given by the parent (yvel 5.A8 up, x aimed at the player).
- Anims: $70: 1 x9 ($EC). Sprite CHR banks (1 KB): $2D.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $40 Screen-edge BG-layer enemy (Napalm)

- Stages [6]. AI $0A:$A4E4 (file 0x144F4), anim bank $12. HP 3, contact damage 28 (1C:$8603 (file 0x38613)). Shape $A8 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 40; contact range x<12 y<32, weapon range x<7 y<22, hitbox 14x44).
- Spawn: code 0x4C: flags 0x88, shape 0xA8, anim 0x83, hp 3, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit7: keep spawn facing (no hflip toward player); bit3: 48 px off-camera margin before despawn (else deleted as soon as its page differs from the camera page). Buster hits: 3.
- Weapons: B 1 Wa 3 Gy 3 Cr 3 Na 3 Ar 0 St 3 Gr 0 Ch 0 Sc 3 Co 1 Je 1 Be 0. Special: Ch bit7: the player still takes contact damage during Charge Kick.
- Death: transforms into type $01.
- Behaviour: 0A:$A4E4, Napalm screen 6, hp 3, contact 28. Starts IRQ mode 3 (irq.asm _irq_rolling_drill): split band at line $9B = $90, next IRQ $2E (46) lines later; $78 = $E4 - screen x (the band's scroll). Its body is drawn in the BG band; a type $01 child part (anim $62, shape $59, solid flags) is the collision box. On death (death transform $01): BG row 3 is blacked out ($0F), a $2F multi-explosion spawns, and after 120 frames row 3 fades back in from $A672 (0F 24 14 03) and the enemy respawns.
- States: active (anim $83): band scroll $78 = $E4 - x; dead: row 3 black, 120 frames, fade back, respawn.
- Children: $2F (own sections).
- Anims: $83: 4 x5 ($17 $18 $19 $1A); $62: 1 x9 ($27). Sprite CHR banks (1 KB): $04 $29.
- MM6: MM6 split layer (section 10) for the band; uncertain details of the band draw.

### $41 Train parallax controller (Charge)

- Stages [5]. AI $05:$A414 (file 0x0A424), anim bank $12. HP 0, contact damage 0 (1C:$8604 (file 0x38614)). Shape $00 (no contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x4D: flags 0x00, shape 0x00, anim 0x00, hp 0, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 05:$A414, Charge screens 5 and 20 (start of each train-roof room). IRQ mode 4 (irq.asm _irq_wave_charge): $7A = $0F, $9B = $40. Each frame $78 += 3.0 and $79 += 5.0 (sub-pixel accumulators), +- the player x speed when Right/Left is held. The frame top (above line $40) scrolls by $78, the band from line $40 for $0F lines by $79, then the normal stage scroll resumes: a moving background band (scenery rushing by) above the train.
- States: run: $78 += 3.0, $79 += 5.0 per frame.
- Anims: none (invisible).
- MM6: use the MM6 split layer (section 10) for two scroll bands.

### $48 Water-bob platform (Star)

- Stages [4]. AI $05:$A51F (file 0x0A52F), anim bank $12. HP 0, contact damage 0 (1C:$860B (file 0x3861B)). Shape $1D (no contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 29; contact range x<56 y<20, weapon range x<51 y<10, hitbox 102x20).
- Spawn: code 0x52: flags 0x02, shape 0x1D, anim 0x62, hp 0, xvel 1.00; code 0x53: flags 0x02, shape 0x1E, anim 0x62, hp 0, xvel 1.00; code 0x54: flags 0x02, shape 0x1F, anim 0x62, hp 0, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bits0-1: platform type 2 (solid to the player). Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 05:$A51F. Solid platform (spawn flags $02 = platform type 2; shapes $1D/$1E/$1F = half-widths 56/48/40 for codes $52/$53/$54). Each frame y = spawn y - $FA, where $FA is the Star water-bob offset written by type $09 (so the platform moves with the bobbing BG).
- States: ride (anim $62): y = base - $FA.
- Anims: $62: 1 x9 ($27). Sprite CHR banks (1 KB): $04.
- MM6: MM6 has solid-platform objects; needs the $FA offset from the $09 controller.

### $52 Launched walker

- Stages spawned. Parent: $5D. AI $1D:$A64A (file 0x3A65A), anim bank $12. HP 1, contact damage 3 (1C:$8615 (file 0x38625)). Shape $D6 (contact, shootable, index 22; contact range x<12 y<18, weapon range x<7 y<8, hitbox 14x16).
- Spawn: spawned by code (parent 5D). Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$A64A: walks at 1.00 px/f with probes $17 (vertical) and $1C (horizontal); at a wall it jumps with yvel 5.7A.
- Anims: $88: 4 x5 ($6B $6C $6D $6C). Sprite CHR banks (1 KB): $35.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $53 Rising walker (Napalm, Crystal)

- Stages [6, 7]. AI $1D:$A2B9 (file 0x3A2C9), anim bank $12. HP 1, contact damage 3 (1C:$8616 (file 0x38626)). Shape $C0 (contact, shootable, index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x32: flags 0x80, shape 0xC0, anim 0x74, hp 1, xvel 2.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit7: keep spawn facing (no hflip toward player). Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$A2B9. Dormant until |dx| < $50 and |dy| < $10; rises with anims $75/$76, then walks at 2.0 px/f (probes $13 vertical, $1A horizontal).
- States: dormant (anim $74): ; rise (anim $75): ; walk (anim $76): 2.0 px/f.
- Anims: $74: 2 x5 ($F8 $F9); $75: 3 x5 ($F8 $FA $FB); $76: 3 x5 ($FB $FC $FD). Sprite CHR banks (1 KB): $19.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $54 Horizontal flier with spread (Star)

- Stages [4]. AI $1D:$A31F (file 0x3A32F), anim bank $12. HP 1, contact damage 4 (1C:$8617 (file 0x38627)). Shape $CC (contact, shootable, index 12; contact range x<18 y<24, weapon range x<13 y<14, hitbox 26x28).
- Spawn: code 0x33: flags 0x80, shape 0xCC, anim 0x77, hp 1, xvel 0.50 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit7: keep spawn facing (no hflip toward player). Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$A31F. Flies horizontally at 0.5 px/f (spawn velocity), reversing every 64 frames (first reversal after 32). Every 150 frames (first after 45) fires 2 shots of type $55 (anim $78) from y-4 at the angle to the player +-1, speed 2.0 px/f.
- States: fly (anim $77): 0.5 px/f, reverse every 64 (first 32); shoot (anim $77): every 150 (first 45): 2x $55.
- Children: $55 (own sections).
- Anims: $77: 3 x5 ($4E $4F $50). Sprite CHR banks (1 KB): $1F.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $55 Generic enemy shot

- Stages spawned. Parent: $54, $1D, $56, $21. AI $1C:$8CBC (file 0x38CCC), anim bank $12. HP None, contact damage 3 (1C:$8618 (file 0x38628)). Shape $87 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 7; contact range x<10 y<14, weapon range x<5 y<4, hitbox 10x8).
- Spawn: spawned by code (parent 54). Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 1 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0. Special: Wa bit7: deleted outright by Water Wave (enemy projectile); Sc bit7: deleted outright by Star Crash (enemy projectile).
- Death: n/a (no damage table entry / effect).
- Behaviour: Shared straight-mover shot type (1C:$8CBC, raw move at the parent-given velocity, no terrain; deleted off-screen). Anim and shape are set by the parent: $54 anim $78; $1D anim $9D; $56 anim $7B; $21 anim (pose+3) = $3F/$40/$41, shape $86. Most parents use shape $87.
- Anims: $78: 1 x9 ($51); $9D: 1 x9 ($31); $7B: 1 x9 ($05); $3F: 1 x9 ($85); $40: 1 x9 ($86); $41: 1 x9 ($87). Sprite CHR banks (1 KB): $19 $1F $32 $37.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $56 Dormant homing pod (Charge, Napalm)

- Stages [5, 6]. AI $1D:$A37A (file 0x3A38A), anim bank $12. HP 1, contact damage 4 (1C:$8619 (file 0x38629)). Shape $90 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 16; contact range x<14 y<24, weapon range x<9 y<14, hitbox 18x28).
- Spawn: code 0x34: flags 0x80, shape 0x90, anim 0x79, hp 1, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit7: keep spawn facing (no hflip toward player). Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$A37A. Dormant 120 frames (anim $79), then sound $37. At anim phase 5 it becomes shootable (shape $C1), switches to anim $7A and homes at 0.5 px/f, re-aiming every 32 frames. Every 120 frames fires a $55 shot (anim $7B, y+8) at 2.0 px/f. After touching the player it rises 1 px/f for 60 frames.
- States: dormant (anim $79): 120 frames; wake (anim $79): sound $37, phase 5 -> shape $C1; home (anim $7A): 0.5 px/f, aim every 32, shoot every 120; recoil (anim $7A): after touch: up 1 px/f 60 frames.
- Children: $55 (own sections).
- Anims: $79: 6 x4 ($1C $1D $1D $1D $1E $1E); $7A: 2 x7 ($1F $20). Sprite CHR banks (1 KB): $32.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $57 Eddie's item

- Stages spawned. Parent: $22. AI $1D:$ADCC (file 0x3ADDC), anim bank $14. HP 0, contact damage 0 (1C:$861A (file 0x3862A)). Shape $00 (no contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: spawned by code (parent 22). Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 1D:$ADCC: item object (anim = item kind; see items in Shared). Picking it up increments $5D.
- Anims: $72: 2 x9 ($ED $EC); $74: 2 x9 ($EE $EF); $76: 2 x9 ($F2 $F3); $78: 1 x9 ($F6). Sprite CHR banks (1 KB): $00 $04.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $59 Missile-throwing heavy (Charge, Napalm)

- Stages [5, 6]. AI $1D:$A9E0 (file 0x3A9F0), anim bank $14. HP 5, contact damage 8 (1C:$861C (file 0x3862C)). Shape $A4 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 36; contact range x<24 y<28, weapon range x<19 y<18, hitbox 38x36).
- Hitbox note: head = separate shootable box 24 px above (shape $C1); exact mechanism uncertain.
- Spawn: code 0x1B: flags 0x00, shape 0xA4, anim 0x61, hp 5, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 5.
- Weapons: B 1 Wa 1 Gy 2 Cr 2 Na 5 Ar 3 St 2 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 3.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$A9E0, anim bank $14. Body contact-only; only the head (y-24, shape $C1) is shootable, except that Gravity Hold (weapon id 7, whole-screen effect) also hits the body. Cycles anim $62 with shape index $24/$25. At anim phase $0F, if fewer than 2 type $62 exist, fires a homing missile $62 (shape $C5, hp 1, xvel 1.00, anim $87, spawn offset index $1E/$1F by facing).
- States: cycle (anim $62): shape $24/$25; fire (anim $61): phase $F: $62 if count<2.
- Children: $62 (own sections).
- Anims: $61: 2 x7 ($C4 $C5); $62: 20 x4 ($C6 $C6 $C6 $C6 $C5 $C7 $C7 $C7 $C7 $C7 $C5 $C8 $C9 $CA $CB $CB $CB $CA $C9 $C8). Sprite CHR banks (1 KB): $16.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $5A Wall-burst roller (Star, Napalm)

- Stages [4, 6]. AI $1D:$A498 (file 0x3A4A8), anim bank $12. HP 1, contact damage 6 (1C:$861D (file 0x3862D)). Shape $A2 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 34; contact range x<20 y<16, weapon range x<15 y<6, hitbox 30x12).
- Spawn: code 0x37: flags 0x00, shape 0xA2, anim 0x7E, hp 1, xvel 2.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 0.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$A498. Rolls at 2.0 px/f (horizontal probe $0E). Body not shootable (only Gravity Hold, id 7, which ignores shapes, hits it). At a wall it bursts into 3 type $5B shots (anims from $A543: $80/$82/$81 by index) at angles -1, 0, +1 and is replaced. When killed it releases 4 diagonal $5B shots (anims $82-n).
- States: roll (anim $7E): 2.0 px/f; burst: wall: 3x $5B.
- Children: $5B (own sections).
- Sounds (immediates passed to fixed $EC5D in the routine): $2B.
- Anims: $7E: 3 x5 ($0A $0B $0C). Sprite CHR banks (1 KB): $1F.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $5B Roller fragment

- Stages spawned. Parent: $5A. AI $1D:$A54A (file 0x3A55A), anim bank $12. HP None, contact damage 3 (1C:$861E (file 0x3862E)). Shape $87 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 7; contact range x<10 y<14, weapon range x<5 y<4, hitbox 10x8).
- Spawn: spawned by code (parent 5A). Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 1D:$A54A: straight mover; explodes (type $01, sound $2B) on terrain.
- Sounds (immediates passed to fixed $EC5D in the routine): $2B.
- Anims: $80: 1 x9 ($0E); $81: 1 x9 ($0F); $82: 1 x9 ($10); $7F: 1 x9 ($0D). Sprite CHR banks (1 KB): $1F.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $5D Walker launcher (Charge)

- Stages [5]. AI $1D:$A579 (file 0x3A589), anim bank $12. HP 6, contact damage 7 (1C:$8620 (file 0x38630)). Shape $D7 (contact, shootable, index 23; contact range x<18 y<28, weapon range x<13 y<18, hitbox 26x36).
- Spawn: code 0x39: flags 0x00, shape 0xD7, anim 0xAE, hp 6, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 6.
- Weapons: B 1 Wa 0 Gy 2 Cr 2 Na 3 Ar 2 St 2 Gr 1 Ch 7 Sc 2 Co 1 Je 1 Be 4.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$A579. Stationary body (shape $97 contact-only) with a weak point 12 px above (shape $CD). When fewer than 3 type $52 exist it plays anim $87 and launches a $52 walker (shape $D6, hp 1, anim $88, xvel 1.00); timer $32 (50 frames) between launches.
- States: idle (anim $AE): timer $32; launch (anim $87): if count($52)<3.
- Children: $52 (own sections).
- Anims: $AE: 2 x9 ($68 $69); $87: 1 x9 ($6A). Sprite CHR banks (1 KB): $35.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $5E Ground fire (from catapult bomb)

- Stages spawned. Parent: $34. AI $1C:$9F0A (file 0x39F1A), anim bank $14. HP None, contact damage 5 (1C:$8621 (file 0x38631)). Shape $81 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 1; contact range x<14 y<18, weapon range x<9 y<8, hitbox 18x16).
- Spawn: spawned by code (parent 34). Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 1C:$9F0A = RTS (inert); contact damage 5; only animates (anim $92) until its anim ends or it leaves the screen.
- Anims: $92: 7 x4 ($21 $22 $23 $24 $25 $26 $00). Sprite CHR banks (1 KB): $25.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $60 Pop-up shooter (Star)

- Stages [4]. AI $1D:$A6DA (file 0x3A6EA), anim bank $12. HP 2, contact damage 4 (1C:$8623 (file 0x38633)). Shape $CA (contact, shootable, index 10; contact range x<14 y<14, weapon range x<9 y<4, hitbox 18x8).
- Spawn: code 0x3B: flags 0x00, shape 0xCA, anim 0x89, hp 2, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 2.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$A6DA. Waits hidden while |dx| >= $40 or |dy| >= $10. Then rises in 3 steps of y-4 with shape from $A7BB[phase] = $D1, $C0, $CC (becomes contact/shootable). At anim phase 9 fires type $61 (shape $87, anim $8A, spawn offset index $28/$29 by facing, 2.0 px/f horizontal). At phase $10 it sinks in y+4 steps; at phase $13 waits 30 frames, then resets to the hidden state.
- States: hidden: until |dx|<$40 and |dy|<$10; rise (anim $89): 3 x (y-4), shapes D1/C0/CC; fire (anim $89): phase 9: shot $61; sink (anim $89): phase $10: y+4 steps; rest: phase $13: 30 frames.
- Children: $61 (own sections).
- Anims: $89: 20 x5 ($21 $22 $23 $24 $24 $24 $24 $25 $26 $26 $26 $26 $25 $24 $24 $24 $24 $23 $22 $21). Sprite CHR banks (1 KB): $36.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $61 Pop-up shooter shot

- Stages spawned. Parent: $60. AI $1C:$8CBC (file 0x38CCC), anim bank $12. HP None, contact damage 4 (1C:$8624 (file 0x38634)). Shape $87 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 7; contact range x<10 y<14, weapon range x<5 y<4, hitbox 10x8).
- Spawn: spawned by code (parent 60). Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0. Special: Wa bit7: deleted outright by Water Wave (enemy projectile); Sc bit7: deleted outright by Star Crash (enemy projectile).
- Death: n/a (no damage table entry / effect).
- Behaviour: Straight mover (1C:$8CBC), 2.0 px/f horizontal.
- Anims: $8A: 1 x9 ($27). Sprite CHR banks (1 KB): $36.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $62 Homing missile

- Stages spawned. Parent: $59. AI $1D:$AABD (file 0x3AACD), anim bank $14. HP 1, contact damage 4 (1C:$8625 (file 0x38635)). Shape $C5 (contact, shootable, index 5; contact range x<12 y<16, weapon range x<7 y<6, hitbox 14x12).
- Spawn: spawned by code (parent 59). Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$AABD. Explodes (bank 1D $A54D: type $01, anim $42, sound $2B) if the parent is gone or on another page. Moves raw; every 10 frames rotates its 16-direction angle one step toward the player (fixed $ED5B) and sets speed group $20 = 1.0 px/f; flags from $AAF3[angle] (flip bits) and anim from $AB03[angle] ($88 vertical, $87 horizontal, $64 diagonal).
- Anims: $87: 2 x3 ($0B $0C); $88: 2 x3 ($0D $0E); $64: 2 x3 ($09 $0A). Sprite CHR banks (1 KB): $17.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $67 Walker (Crystal)

- Stages [7]. AI $1D:$AB13 (file 0x3AB23), anim bank $12. HP 1, contact damage 3 (1C:$862A (file 0x3863A)). Shape $C0 (contact, shootable, index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x60: flags 0x00, shape 0xC0, anim 0x8F, hp 1, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$AB13: walks at 1.0 px/f (probes $15, $16), reversing at walls.
- States: walk (anim $8F): 1.0 px/f.
- Anims: $8F: 2 x5 ($33 $34). Sprite CHR banks (1 KB): $23.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $68 Homing flier (Charge)

- Stages [5]. AI $1D:$AB25 (file 0x3AB35), anim bank $12. HP 1, contact damage 2 (1C:$862B (file 0x3863B)). Shape $C1 (contact, shootable, index 1; contact range x<14 y<18, weapon range x<9 y<8, hitbox 18x16).
- Spawn: code 0x61: flags 0x00, shape 0xC1, anim 0x92, hp 1, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: none. Buster hits: 1.
- Weapons: B 1 Wa 1 Gy 1 Cr 1 Na 1 Ar 1 St 1 Gr 1 Ch 1 Sc 1 Co 1 Je 1 Be 1.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1D:$AB25. Homes on the player at 0.5 px/f (speed group $38), re-aiming every 16 frames (16 directions).
- States: home (anim $92): re-aim every 16 frames.
- Anims: $92: 6 x5 ($39 $3A $3B $3C $3D $3E). Sprite CHR banks (1 KB): $1C.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $8C Damaging multi-explosion

- Stages spawned. Parent: $34. AI $1C:$9066 (file 0x39076), anim bank $12. HP None, contact damage 5 (1C:$864F (file 0x3865F)). Shape $8B (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 11; contact range x<20 y<24, weapon range x<15 y<14, hitbox 30x28).
- Spawn: spawned by code (parent 34). Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 1C:$9066 (shared with $2F): spawns 10 type $01 explosion effects (sound $2B) around itself, then disappears. $8C has contact damage 5 ($2F has 0).
- Sounds (immediates passed to fixed $EC5D in the routine): $2B.
- Anims: $42: 6 x3 ($22 $23 $24 $25 $26 $00). Sprite CHR banks (1 KB): $04.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $9C Crawling cannon (Star mid-size)

- Stages [4]. AI $1C:$947F (file 0x3948F), anim bank $14. HP 5, contact damage 8 (1C:$865F (file 0x3866F)). Shape $AF (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 47; contact range x<28 y<32, weapon range x<23 y<22, hitbox 46x44).
- Hitbox note: body shape $8F (contact only); weak point shape $CE 28 px above (uncertain: whether the weak point is a separate slot or a shape swap was not fully traced).
- Spawn: code 0x1E: flags 0x08, shape 0xAF, anim 0x89, hp 5, xvel 0.50 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit3: 48 px off-camera margin before despawn (else deleted as soon as its page differs from the camera page). Buster hits: 5.
- Weapons: B 1 Wa 0 Gy 1 Cr 1 Na 2 Ar 1 St 1 Gr 0 Ch 0 Sc 2 Co 1 Je 1 Be 2. Special: Ch bit7: the player still takes contact damage during Charge Kick.
- Death: type $B8 explosion (anim $42, sound $2B) + drop roll.
- Behaviour: 1C:$947F, anim bank $14. Waits while |dx| >= $5A and B is not pressed. Active: anim $8A/$8B, sound $47 every 16 frames; crawls at 0.5 px/f, turning at ledges, at walls or at x >= $F0, and mirrors its anim phase when the player switches side. The body (shape $8F) is contact-only, not shootable; the weak point is a separate box 28 px above with shape $CE. Volley: 4 shots of type $9D (anim $8C+n, n=0..3, spawn offset index $13/$14, y-12) at angles 12, 11, 10, 9 (facing left) or 4-7 (facing right), speed group $28 = 3.0 px/f, sound $48. Delays between shots 20, 20, 20, then 120 frames.
- States: wait (anim $89): |dx|>=$5A and no B; crawl (anim $8A): 0.5 px/f, turn at ledge/wall/x>=$F0, sound $47 every 16; volley (anim $8B): 4x $9D at 20-frame gaps, then 120.
- Children: $9D (own sections).
- Sounds (immediates passed to fixed $EC5D in the routine): $47 $48.
- Anims: $89: 1 x3 ($D2); $8A: 16 x3 ($D3 $D3 $D3 $D3 $D4 $D5 $D5 $D4 $D6 $D6 $D6 $D6 $D7 $D1 $D1 $D7); $8B: 16 x3 ($D7 $D1 $D1 $D7 $D6 $D6 $D6 $D6 $D4 $D5 $D5 $D4 $D3 $D3 $D3 $D3). Sprite CHR banks (1 KB): $3E.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $9D Crawling cannon shell

- Stages spawned. Parent: $9C. AI $1C:$8CBC (file 0x38CCC), anim bank $14. HP None, contact damage 6 (1C:$8660 (file 0x38670)). Shape $87 (contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 7; contact range x<10 y<14, weapon range x<5 y<4, hitbox 10x8).
- Spawn: spawned by code (parent 9C). Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0. Special: Wa bit7: deleted outright by Water Wave (enemy projectile); Sc bit7: deleted outright by Star Crash (enemy projectile).
- Death: n/a (no damage table entry / effect).
- Behaviour: Straight mover (1C:$8CBC) at 3.0 px/f along its angle; anim $8C+n per shot index.
- Anims: $8C: 1 x3 ($CD); $8D: 1 x3 ($CE); $8E: 1 x3 ($CF); $8F: 1 x3 ($D0). Sprite CHR banks (1 KB): $3F.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $B3 Boss intro shell

- Stages [4, 5, 6, 7]. AI $0A:$A2B3 (file 0x142C3), anim bank $14. HP 0, contact damage 0 (1C:$8676 (file 0x38686)). Shape $00 (no contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x63: flags 0x04, shape 0x00, anim 0x20, hp 0, xvel 1.00; code 0x66: flags 0x04, shape 0x00, anim 0x1F, hp 0, xvel 1.00; code 0x68: flags 0x04, shape 0x00, anim 0x3A, hp 0, xvel 1.00; code 0x69: flags 0x04, shape 0x00, anim 0x3E, hp 0, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit2: invisible / not drawn. Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 0A:$A2B3: boss-room controller (R3 owns bosses and the intro). Placed at x 216 y 0 on the boss screen. If stage < 8 and the boss's bit in $6E is set (weapon already got) it sets player state $10 instead of starting the fight.
- Sounds (immediates passed to fixed $EC5D in the routine): $0A $26.
- Anims: none (invisible).
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

### $B6 Placed item

- Stages [4, 5, 6, 7]. AI $1D:$ADED (file 0x3ADFD), anim bank $14. HP 0, contact damage 0 (1C:$8679 (file 0x38689)). Shape $00 (no contact, not shootable (shots tink if damage>0 for that weapon, else pass), index 0; contact range x<16 y<20, weapon range x<11 y<10, hitbox 22x20).
- Spawn: code 0x81: flags 0x80, shape 0x00, anim 0x72, hp 0, xvel 1.00; code 0x82: flags 0x84, shape 0x00, anim 0x73, hp 0, xvel 1.00; code 0x83: flags 0x80, shape 0x00, anim 0x78, hp 0, xvel 1.00; code 0x84: flags 0x80, shape 0x00, anim 0x74, hp 0, xvel 1.00; code 0x8C: flags 0x80, shape 0x00, anim 0x7D, hp 0, xvel 1.00; code 0x8D: flags 0x80, shape 0x00, anim 0x7E, hp 0, xvel 1.00; code 0x8E: flags 0x80, shape 0x00, anim 0x7F, hp 0, xvel 1.00; code 0x8F: flags 0x80, shape 0x00, anim 0x80, hp 0, xvel 1.00 (bank1B $9A42 flags / $9AD2 type / $9B62 shape / $9BF2 anim / $9C82 hp / $9D12 velocity index -> $9DA2 sub / $9DAA px). Flags: bit7: keep spawn facing (no hflip toward player). Buster hits: None.
- Weapons: B 0 Wa 0 Gy 0 Cr 0 Na 0 Ar 0 St 0 Gr 0 Ch 0 Sc 0 Co 0 Je 0 Be 0.
- Death: n/a (no damage table entry / effect).
- Behaviour: 1D:$ADED. Item; kind = spawn anim: $72-$80 per code ($81-$84 energy/weapon/1-UP kinds; $8C-$8F = Beat letter plates, anims $7D-$80). On pickup sets the killed bit of its spawn index in $0100 (fixed $F297), so it does not respawn. Item effects/table at 1D:$AEB8/$AEC7/$AED6/$AEE5 by anim (R4 owns items and Beat plates).
- Anims: $72: 2 x9 ($ED $EC); $73: 2 x9 ($F7 $EC); $74: 2 x9 ($EE $EF); $78: 1 x9 ($F6); $7D: 1 x9 ($FC); $7E: 1 x9 ($FD); $7F: 1 x9 ($FE); $80: 1 x9 ($FF). Sprite CHR banks (1 KB): $04.
- MM6: no shared code: MM6 object engine differs (see MM6 comparison).

## Shared

- **death_explosion**: type $B8, anim $42, sound $2B (bank 1C $81CE) unless 1C:$87C3[type] gives a transform
- **drops**: type $B8 rolls the item drop (R1 engine rules)
- **items**: type $B6 placed items / $57 Eddie items; kinds by anim $72-$80, effects 1D:$AEB8/$AEC7/$AED6/$AEE5 (R4)
- **sounds**: hit $2A, tink $1E, death $2B, boss door $25, teleport landing $2D, water splash $3A
- **killed_flags**: Only items set their bit in $0100 (fixed $F297, called from 1D:$AE1F, B6 pickup). Enemies always respawn.

## Unknowns and uncertain points

- Type $04 (Charge drop): how the room/screen advances during player states 9/10 was not traced.
- Fixed $CB3D column-draw skip in Charge ($24 = $0B/$1A): purpose not traced.
- $1E / $23 written by the Star water-bob controller $09: read here as BG-row redraw controls; not fully traced.
- Boss door tile patterns ($D829) not decoded tile by tile.
- Hitbox of multi-part enemies ($9C weak point 28 px above, $5D 12 px above, $59 head 24 px above): numbers from the AI, mechanism (shape swap vs separate check) not fully traced.
- Commands (codes >= $C0) assumed to fire once per spawn-window pass like objects; behaviour on backtracking not checked.
- Sprite tile bank for group-3 tiles assumes $EF is still free (= $EE+1); another object claiming $EF first would change it.
- Some behaviours ($15, $54, $16, $1B, $21 climb, $53, $5A, $10/$11, $13, $67) were read once from the AI listings; tables were decoded but timings were not re-traced frame by frame.
- Charge checkpoint palettes match bank 1B $8EFB (the drop palette); Crystal checkpoint 1 record row 3 (20 31 21) differs from the room palette in force; both are data, not bugs (record wins after a restart).

## Verification

All numbers were read from my own disassembly of the ROM and the ROM bytes. Every sprite frame of every listed type was rendered from these tile offsets with the default sprite palettes and checked by eye (frames look correct). Not checked in an emulator: timings, trajectories, scroll behaviour.
