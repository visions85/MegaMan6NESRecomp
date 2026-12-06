# MM4 enemies and stages 4-7 (Ring, Dust, Dive, Skull)

**Stage order = MM4 stage id order: 4 Ring Man, 5 Dust Man, 6 Dive Man, 7 Skull Man (stage bank = stage_id | $20).**

Machine-readable data: `mm4_stage4-7.json` (same structure as R1's `mm4_stage0-3.json`: children are top-level types with parent/parents, hitbox = [w,h], contact_range/weapon_range, frames.anims + frames.sequence with mm4_anim and state; frames are only in the JSON). The format notes below describe this document's tables. ROM: Mega Man 4 (USA) (Rev 1).nes. PRG bank n, CPU address a -> file 16 + n*0x2000 + (a & 0x1FFF); fixed bank $3E/$3F at $C000-$FFFF -> 16 + 0x7C000 + (a - $C000). All offsets checked against Rev 1. Code identical to Rev 0; data differs only at $2C:$B74A (Flash Stopper vs type $4A: Rev 0 $FF, Rev 1 $00) and the fixed-bank checksum bytes $FFF0-$FFF1.

Engine rules (coordinates, y sign, gravity, probes, contact/weapon range tables, damage lookup, deflect, i-frames, death, drops) are in R1's `MM4_ENEMIES_0-3.md`; this file only adds what stages 4-7 need. Sources: mm4/src/bank3A.asm, bank3B.asm, bank3D.asm, bank35.asm (AI); mm4/src/bank38.asm (spawn engine + parameter tables); mm4/src/fixed/*.asm (engine); stage banks $24-$27, visual sets bank $28, CHR streams bank $29, damage banks $20-$2D, anim banks: read from the Rev 1 ROM.

## 1. Format notes used below

- **objects**: per stage: the stage bank spawn table ($B100 screen / $B180 x / $B200 y / $B280 code, ended by screen $FF), in table order. index = spawn index (the killed-bit index in the $0100 bitmap). code = spawn code; codes < $C0 select a parameter row in bank $38 (type $820F, sub $832F, shape $829F, HP $83BF, flags $817F, velocity index $844F); codes >= $C0 are palette commands (type null, see command). room = rooms[] entry holding the screen.
- **rooms**: rooms[] = MM4 scroll sections ($B530[i]). screens = [first,last] (sections run consecutively until the $00 terminator; sections after it are entered by warp and start at the warp's destination screen). config = descriptor: low nibble = screens-1; bit7 (entered_going_up) = vertical, screens advance going up; bit6 (entered_going_down) = vertical, screens advance going down; bit5 (horizontal_scroll) = right edge continues horizontally into the next section when that one is exactly $2x; bit4 (boss_door) = boss shutter section. chr_palette_param = $B550 palette-set index (0 = keep). room_data_index = $B560 CHR-stream index (bank $29). enemy_chr_pages = sprite tiles $A0-$FF after entering this room along the forward path (src = bank:address, file offset of the first tile). sprite_palettes = SP0-1 from fixed $C853, SP2-3 from the latest visual set / stream palette bytes. bg_palettes from $B590+set*20. palette_anim_slots = pal_anim_prog for BG rows 0-3 (bank $20 $B800 engine). collision_types = metatile collision nibble counts over the room's screens.
- **types**: types{} keyed by MM4 type id. hp, shape, flags, velocity and spawn_anim come from the spawn parameter row of the first placement. contact_damage = bank $3A $8413[type]. weapon_damage = $B700[type] in bank $20|weapon (raw in weapon_damage_raw); flash_stopper = freeze / no_freeze (its shots use the buster table); skull_barrier 'kill' = bit 7 set (enemy dies, barrier breaks). Effective rule: shape bit6 clear + damage>0 = deflect; bit6 set + damage 0 = deflect; bit6 clear + 0 = passes through. Charged buster = 3x. hitbox.contact_range = [x,y] half-extents vs the player (fixed $F9F4/$F9B4, strict <, y-8 when sliding); weapon_range = [x,y] entity part (fixed $FB1C/$FADC) to which the weapon's own size ($FACE pairs) is added. children = projectiles/parts with their own MM4 type id (pseudo id = type, parent = spawner).
- **frames**: frames.sequence: one entry per (sub-type anim, phase). anim_id = sub-type; frame_id = sprite record id; duration = frames shown (descriptor duration+1). sprites: x,y offsets from the entity origin (left-facing layout), tile = file offset of the 16-byte tile, chr = sprite tile id ($1000 + chr*16 in PPU), palette, hflip, vflip, behind. def: record pointer and bank (anim bank pair from fixed $DFFA[type]: $A000 half = bank, $8000 half = bank-1), pos_index = position set; facing right uses pos_index+1 and EORs attr with $40 (flipped_layout_is_mirror says if that equals a plain mirror).

Additional engine facts used for these stages (all read from code):

- **Section load** (fixed L_CEE1 $CEE1): runs on every right-edge section change (L_CB1B), every warp and every vertical screen step (L_CDD5). If $B550[section] != 0 it copies the 16 BG colours of that set and seeds the four pal-anim programs ($B5A0; a program equal to the running one is not restarted), then clears $0120-$0123, scroll state, $013A/$013C/$013D, the $0680 block bitmap and game_mode, sets the IRQ counter $88, and calls stage_load_screen ($DA8B) with $B560[section] = bank $29 CHR stream: optional 8 bytes -> sprite palettes 2-3 ($0618/$0638; first byte with bit 7 = none), then [bank, tiles, src page, PPU page] records ended by a byte >= $80, uploaded 3 tiles per frame during scrolling.
- **Stage start** (fixed L_C541): stage_init_visuals(stage) = visual set `stage` in bank $28 ($B800/$B870 pointers; optional 8 sprite-palette bytes then [bank, pages, src page, PPU page] records; src >= $A0 means the bank is mapped at $A000 so the data is in bank+1), then visual set $47 (checkpoint only). BG palette = set $48 (0 at the start; the checkpoint's palette set otherwise) from $B590/$B5A0. The start section's own $B560 stream is NOT applied. Player: x $80 y $64 state $0A (teleport in), lands at y $4C. Sprite palettes 0-1 = fixed $C853 (0F 0F 2C 11 / 0F 0F 30 37).
- **Sprite pattern table**: tiles $00-$9F are the common set (bank $00 $8000, tiles $90-$9F from bank $04 $9300); tiles $A0-$FF are loaded per stage/room (enemy_chr_pages).
- **Checkpoints**: reached when the player screen equals fixed $C88B[stage*2+cp] (cp = current checkpoint 0/1); restart data at fixed $C8A7 + stage*8 + cp*4 (cp = 1 or 2): [screen, section, extra visual set, palette set].
- **Warps** ($B540 records [screen, flags, dest section, dest screen], end = byte >= $80): flags $20 = horizontal (right-edge) warp (fixed L_CACF); flags $80/$40 = going up/down (fixed L_CCD0: direction $08/$04 shifted left 4 and ANDed with flags).
- **Palette commands** (spawn codes >= $C0, bank $38 L_8080): index = code & $3F; slot $84ED[i]; value $851D[i]: bit 7 set = set pal_anim_prog[slot] = value; else stop that row's anim and write BG palette row `slot` from $854D + value*4 (colour 0 only for row 0).
- **Spawning** (bank $38): camera..camera+255 window with cursors $9E/$9F seeded from $B300[screen]; an entry spawns unless a live slot holds its spawn index or its bit is set in $0100-$011F; free slot search $17 -> $08; facing toward the player; yvel FF.00.
- **Despawn** (fixed $DB72): flags bit4 entities are deleted when more than 47 px off-camera, or on another screen unless flags bit3; types $20-$23 survive up to 2 screens away while moving; y_screen > 0 deletes; a descriptor sprite id 0 deletes.

Collision nibbles found in these stages (metatile attribute $A400 & $F0):

| value | meaning | MM6 |
|---|---|---|
| $00 | air | air |
| $10 | solid (wall/floor) | wall |
| $20 | ladder | ladder |
| $30 | spikes (instant death: player probe sets $3D, bank $3A $8003 kills via L_8243) | spike |
| $40 | ladder top (one-way; grabbed with Down; probes at fixed $D4C0 read it as $20) | ladder top |
| $50 | boss shutter tiles (only in boss-door rooms; uncertain, not traced) | wall (shutter) |
| $60 | water (Dive; underwater gravity $15) | water |
| $90 | breakable block (Dust screens 12-16, broken by player shots) | breakable wall |

Ring Man also has the bridge metatiles $09/$8C (collision $10, but passable while their $0680 bit is set: fixed $D599).

## Stage 4: Ring Man (bank $24, music $02)

Ring Man: 25 main screens (0-24) + a side room (screen 25). Starts with an upward climb (sections 0-2), horizontal runs with the self-drawing bridges, the pillar mid-boss on screens 5 and 11 (both inside 1-screen rooms), drops (sections 6-7), the long horizontal run 12-18 (checkpoint 1 at 12), boss corridor 23 and boss room 24. A ladder up from screen 12 warps to the secret room 25 (Eddie); going down from 25 warps back to 12.

Gimmicks:

- Self-drawing tile bridges: types $20-$23 erase and redraw rows of bridge metatiles $09/$8C. Those metatiles are solid unless their bit in the $0680 bitmap is set (fixed $D599); the bitmap is cleared on every section load (fixed $CF59).
- Stage 4 skips the player crush check (bank $3A $8075 CMP #$04), so a re-drawn bridge never kills the player.
- Fixed $D5E6: on stage 4, while $3E is nonzero, metatile positions $D691 (41,42,43,50,58) read as air (not traced who sets $3E).
- Pillar mid-boss ($24) with an IRQ split (game mode 1), screens 5 and $0B.
- No water, wind or conveyors.

Tables: metatile_tiles $24:A000-A3FF (file 0x48010); metatile_attr $24:A400 (file 0x48410); blocks $24:A500 (file 0x48510); layouts $24:A900 (file 0x48910); screen_layout $24:B500 (file 0x49510); spawn $24:B100/B180/B200/B280 (file 0x49110); spawn_start_index $24:B300 (file 0x49310); sections $24:B530 (file 0x49540); warps $24:B540; section_palette_set $24:B550; section_chr_stream $24:B560; boss_door_tiles $24:B570-B589; palette_sets $24:B590 + set*20 (16 colours), $B5A0 + set*20 (4 pal-anim programs).

BG CHR at start: PPU $0000 <- $12:8000 (4096 bytes, file 0x24010).

Start: screen 0, section 0, x $80 y $64, teleport landing y $4C, BG palette set 0, visual set $04.

Checkpoints: cp1 reached at screen 12 -> restart screen 12, section 8, extra visual set $45, palette set 4 ($C8CB); cp2 reached at screen 23 -> restart screen 23, section 11, extra visual set $49, palette set 6 ($C8CF).

Warps: screen 12 flags $80 -> section 14 screen 25; screen 25 flags $40 -> section 8 screen 12. Terminator ($00) at section 13; main path = 25 screens.

Boss door rooms [11, 12]. Open: PPU $22DE tiles $FE $FE $FE $FD, attr index 47 pos 3 bits $80 $08 $80 $08. Close: PPU $2201 tiles $FF $FF $FF $FF, attr index 32 pos 0 bits $00 $00 $00 $00. (fixed L_E682: PPU addr $B570/$B571, 4 tile ids $B572-$B575 written top-down 4 frames apart, attr byte index $B576, bit pos $B577, attr bits $B578-$B57B; sound $2C; fixed L_E751: same layout at $B57C-$B589)

### Rooms (sections)

| room | screens | config | up | down | horiz | door | pal set | stream | BG palettes | SP2 / SP3 | pal-anim | collision |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-1 | $81 | y |  |  |  | $00 | $44 | 21 30 10 0F / 21 30 21 0F / 21 16 25 26 / 21 30 22 0F | 0F 0F 0F 0F / 0F 0F 20 16 | -- $88 $87 -- | $00:285 $10:199 $20:25 $40:3 |
| 1 | 2-2 | $80 | y |  |  |  | $00 | $14 | 21 30 10 0F / 21 30 21 0F / 21 16 25 26 / 21 30 22 0F | 0F 20 28 18 / 0F 0F 20 26 | -- $88 $87 -- | $00:165 $10:78 $20:11 $40:2 |
| 2 | 3-3 | $80 | y |  |  |  | $00 | $44 | 21 30 10 0F / 21 30 21 0F / 21 16 25 26 / 21 30 22 0F | 0F 0F 0F 0F / 0F 0F 20 16 | -- $88 $87 -- | $00:161 $10:86 $20:8 $40:1 |
| 3 | 4-4 | $A0 | y |  | y |  | $00 | $14 | 21 30 10 0F / 21 30 21 0F / 21 16 25 26 / 21 30 22 0F | 0F 20 28 18 / 0F 0F 20 26 | -- $88 $87 -- | $00:204 $10:47 $20:4 $40:1 |
| 4 | 5-5 | $20 |  |  | y |  | $01 | $01 | 21 0F 0F 0F / 21 20 28 18 / 21 16 25 26 / 21 20 22 11 | 0F 0F 22 13 / 0F 0F 35 16 | $89 -- -- -- | $00:192 $10:64 |
| 5 | 6-9 | $23 |  |  | y |  | $02 | $14 | 0F 20 22 13 / 0F 20 28 18 / 0F 16 25 26 / 0F 20 22 11 | 0F 20 28 18 / 0F 0F 20 26 | -- -- $87 -- | $00:718 $10:292 $30:14 |
| 6 | 10-10 | $40 |  | y |  |  | $03 | $11 | 0F 20 22 13 / 0F 20 28 18 / 0F 30 2B 1B / 0F 30 22 11 | 0F 0F 29 19 / 0F 0F 20 16 | -- -- -- -- | $00:116 $10:140 |
| 7 | 11-11 | $60 |  | y | y |  | $05 | $01 | 0F 0F 0F 0F / 0F 20 28 18 / 0F 30 2B 1B / 0F 30 22 11 | 0F 0F 22 13 / 0F 0F 35 16 | -- -- -- -- | $00:164 $10:92 |
| 8 | 12-18 | $26 |  |  | y |  | $04 | $15 | 0F 30 10 1B / 0F 20 28 18 / 0F 30 2B 1B / 0F 30 22 11 | 0F 20 28 18 / 0F 0F 20 26 | -- -- -- -- | $00:1225 $10:558 $20:8 $40:1 |
| 9 | 19-19 | $40 |  | y |  |  | $00 | $14 | 0F 30 10 1B / 0F 20 28 18 / 0F 30 2B 1B / 0F 30 22 11 | 0F 20 28 18 / 0F 0F 20 26 | -- -- -- -- | $00:117 $10:121 $20:6 $30:11 $40:1 |
| 10 | 20-22 | $62 |  | y | y |  | $06 | $11 | 0F 30 10 1B / 0F 20 28 18 / 0F 1B 09 0F / 0F 30 22 11 | 0F 0F 29 19 / 0F 0F 20 16 | -- -- -- -- | $00:344 $10:418 $20:2 $50:4 |
| 11 | 23-23 | $30 |  |  | y | y | $06 | $20 | 0F 30 10 1B / 0F 20 28 18 / 0F 1B 09 0F / 0F 30 22 11 | 0F 0F 29 19 / 0F 0F 20 16 | -- -- -- -- | $00:56 $10:196 $50:4 |
| 12 | 24-24 | $30 |  |  | y | y | $00 | $27 | 0F 30 10 1B / 0F 20 28 18 / 0F 1B 09 0F / 0F 30 22 11 | 0F 0F 28 16 / 0F 0F 0F 0F | -- -- -- -- | $00:140 $10:116 |
| 14 (after terminator) | 25-25 | $A0 | y |  | y |  | $00 | $08 | 0F 30 10 1B / 0F 20 28 18 / 0F 30 2B 1B / 0F 30 22 11 | 0F 0F 20 16 / 0F 0F 0F 0F | -- -- -- -- | $00:120 $10:132 $20:3 $40:1 |

Sprite tiles $A0-$FF per room (bank:address of each 256-byte page $A0,$B0,...,$F0; forward path):

- room 0: $08:8600 unset unset unset $08:8000 $08:8500. [start: visual set only]
- room 1: $08:8600 $03:BF00 $08:8700 unset $08:8000 $08:8500. [stream $14: $08:8600 x16 -> $1A00, $08:8700 x16 -> $1C00, $03:BF00 x16 -> $1B00]
- room 2: $08:8600 $03:BF00 $08:8700 unset $08:8000 $08:8500. [stream $44: $08:8600 x16 -> $1A00, $08:8000 x16 -> $1E00, $08:8500 x16 -> $1F00]
- room 3: $08:8600 $03:BF00 $08:8700 unset $08:8000 $08:8500. [stream $14: $08:8600 x16 -> $1A00, $08:8700 x16 -> $1C00, $03:BF00 x16 -> $1B00]
- room 4: $08:8600 $08:8100 $08:8200 $08:8300 $08:8400 $08:8500. [stream $01: $12:9000 x96 -> $0A00, $08:8100 x64 -> $1B00]
- room 5: $08:8600 $03:BF00 $08:8700 $08:8300 $08:8400 $08:8500. [stream $14: $08:8600 x16 -> $1A00, $08:8700 x16 -> $1C00, $03:BF00 x16 -> $1B00]
- room 6: $08:8800 $08:8900 $08:8A00 $08:8B00 $08:8C00 $08:8D00. [stream $11: $08:8800 x96 -> $1A00]
- room 7: $08:8800 $08:8100 $08:8200 $08:8300 $08:8400 $08:8D00. [stream $01: $12:9000 x96 -> $0A00, $08:8100 x64 -> $1B00]
- room 8: $08:8600 $08:8100 $08:8700 $06:9300 $06:9400 $06:9500. [stream $15: $12:9600 x128 -> $0800, $08:8600 x16 -> $1A00, $08:8700 x16 -> $1C00, $06:9300 x48 -> $1D00]
- room 9: $08:8600 $03:BF00 $08:8700 $06:9300 $06:9400 $06:9500. [stream $14: $08:8600 x16 -> $1A00, $08:8700 x16 -> $1C00, $03:BF00 x16 -> $1B00]
- room 10: $08:8800 $08:8900 $08:8A00 $08:8B00 $08:8C00 $08:8D00. [stream $11: $08:8800 x96 -> $1A00]
- room 11: $08:8800 $08:8900 $08:8A00 $08:8B00 $08:8C00 $08:8D00. [stream $20: $12:9E00 x32 -> $0C00]
- room 12: $01:A800 $01:A900 $01:AA00 $01:AB00 $01:AC00 $01:AD00. [stream $27: $01:A800 x96 -> $1A00]
- room 14: $08:8600 $08:8100 $08:8700 $06:9300 $00:8E00 $00:8F00. [stream $08: $00:8E00 x32 -> $1E00]

### Object list

| idx | screen | x | y | code | type | sub | shape | hp | flags | name | room |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0 | 144 | 87 | $08 | $20 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 0) | 0 |
| 1 | 0 | 224 | 32 | $06 | $1A | $40 | $D0 | 5 | $90 | Aiming turret (wall cannon) | 0 |
| 2 | 1 | 112 | 183 | $08 | $20 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 0) | 0 |
| 3 | 1 | 32 | 128 | $07 | $1A | $40 | $D0 | 5 | $D0 | Aiming turret (wall cannon) | 0 |
| 4 | 1 | 152 | 87 | $09 | $21 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 1) | 0 |
| 5 | 1 | 224 | 72 | $06 | $1A | $40 | $D0 | 5 | $90 | Aiming turret (wall cannon) | 0 |
| 6 | 2 | 160 | 199 | $08 | $20 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 0) | 1 |
| 7 | 2 | 96 | 167 | $09 | $21 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 1) | 1 |
| 8 | 2 | 32 | 128 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 1 |
| 9 | 2 | 144 | 87 | $0A | $22 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 2) | 1 |
| 10 | 2 | 224 | 64 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 1 |
| 11 | 3 | 136 | 183 | $08 | $20 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 0) | 2 |
| 12 | 3 | 64 | 151 | $09 | $21 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 1) | 2 |
| 13 | 3 | 160 | 135 | $0A | $22 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 2) | 2 |
| 14 | 3 | 224 | 74 | $06 | $1A | $40 | $D0 | 5 | $90 | Aiming turret (wall cannon) | 2 |
| 15 | 3 | 120 | 71 | $0B | $23 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 3) | 2 |
| 16 | 3 | 32 | 48 | $07 | $1A | $40 | $D0 | 5 | $D0 | Aiming turret (wall cannon) | 2 |
| 17 | 4 | 136 | 183 | $08 | $20 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 0) | 3 |
| 18 | 5 | 184 | 220 | $18 | $24 | $0C | $D8 | 16 | $94 | Pillar mid-boss (Ring, split-screen) | 4 |
| 19 | 5 | 184 | 68 | $19 | $80 | $0D | $00 | 0 | $94 | effect / boss part | 4 |
| 20 | 5 | 184 | 117 | $1A | $26 | $00 | $00 | 0 | $92 | pillar segment | 4 |
| 21 | 5 | 184 | 133 | $1A | $26 | $00 | $00 | 0 | $92 | pillar segment | 4 |
| 22 | 5 | 184 | 149 | $1A | $26 | $00 | $00 | 0 | $92 | pillar segment | 4 |
| 23 | 5 | 184 | 165 | $1A | $26 | $00 | $00 | 0 | $92 | pillar segment | 4 |
| 24 | 5 | 184 | 181 | $1A | $26 | $00 | $00 | 0 | $92 | pillar segment | 4 |
| 25 | 6 | 176 | 200 | $78 | $B7 | $A9 | $C0 | 3 | $90 | Floor skater | 5 |
| 26 | 6 | 184 | 167 | $08 | $20 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 0) | 5 |
| 27 | 7 | 16 | 148 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 5 |
| 28 | 7 | 24 | 135 | $08 | $20 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 0) | 5 |
| 29 | 7 | 32 | 200 | $78 | $B7 | $A9 | $C0 | 3 | $90 | Floor skater | 5 |
| 30 | 7 | 184 | 167 | $09 | $21 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 1) | 5 |
| 31 | 7 | 208 | 103 | $0A | $22 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 2) | 5 |
| 32 | 7 | 224 | 84 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 5 |
| 33 | 7 | 240 | 200 | $78 | $B7 | $A9 | $C0 | 3 | $90 | Floor skater | 5 |
| 34 | 7 | 248 | 200 | $5A | $C1 | $1A | $00 | 28 | $90 | Placed item | 5 |
| 35 | 8 | 88 | 135 | $08 | $20 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 0) | 5 |
| 36 | 8 | 96 | 32 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 5 |
| 37 | 8 | 200 | 167 | $09 | $21 | $29 | $01 | 0 | $B8 | Self-drawing tile bridge (variant 1) | 5 |
| 38 | 9 | 16 | 72 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 5 |
| 39 | 9 | 80 | 168 | $78 | $B7 | $A9 | $C0 | 3 | $90 | Floor skater | 5 |
| 40 | 9 | 176 | 120 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 5 |
| 41 | 10 | 80 | 136 | $12 | $30 | $52 | $93 | 9 | $90 | Swarm hive | 6 |
| 42 | 11 | 184 | 220 | $18 | $24 | $0C | $D8 | 16 | $94 | Pillar mid-boss (Ring, split-screen) | 7 |
| 43 | 11 | 184 | 68 | $19 | $80 | $0D | $00 | 0 | $94 | effect / boss part | 7 |
| 44 | 11 | 184 | 117 | $1A | $26 | $00 | $00 | 0 | $92 | pillar segment | 7 |
| 45 | 11 | 184 | 133 | $1A | $26 | $00 | $00 | 0 | $92 | pillar segment | 7 |
| 46 | 11 | 184 | 149 | $1A | $26 | $00 | $00 | 0 | $92 | pillar segment | 7 |
| 47 | 11 | 184 | 165 | $1A | $26 | $00 | $00 | 0 | $92 | pillar segment | 7 |
| 48 | 11 | 184 | 181 | $1A | $26 | $00 | $00 | 0 | $92 | pillar segment | 7 |
| 49 | 13 | 16 | 168 | $6B | $A1 | $67 | $CD | 3 | $90 | Charging walker | 8 |
| 50 | 13 | 112 | 120 | $6B | $A1 | $67 | $CD | 3 | $90 | Charging walker | 8 |
| 51 | 13 | 176 | 88 | $6B | $A1 | $67 | $CD | 3 | $90 | Charging walker | 8 |
| 52 | 14 | 32 | 72 | $6B | $A1 | $67 | $CD | 3 | $90 | Charging walker | 8 |
| 53 | 14 | 160 | 167 | $0C | $20 | $2A | $01 | 0 | $B8 | Self-drawing tile bridge (variant 0) | 8 |
| 54 | 14 | 176 | 87 | $0D | $21 | $2A | $01 | 0 | $B8 | Self-drawing tile bridge (variant 1) | 8 |
| 55 | 15 | 16 | 68 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 8 |
| 56 | 15 | 64 | 183 | $0C | $20 | $2A | $01 | 0 | $B8 | Self-drawing tile bridge (variant 0) | 8 |
| 57 | 15 | 112 | 55 | $0D | $21 | $2A | $01 | 0 | $B8 | Self-drawing tile bridge (variant 1) | 8 |
| 58 | 15 | 176 | 36 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 8 |
| 59 | 15 | 192 | 135 | $0E | $22 | $2A | $01 | 0 | $B8 | Self-drawing tile bridge (variant 2) | 8 |
| 60 | 16 | 72 | 168 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 8 |
| 61 | 16 | 80 | 87 | $0C | $20 | $2A | $01 | 0 | $B8 | Self-drawing tile bridge (variant 0) | 8 |
| 62 | 16 | 96 | 36 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 8 |
| 63 | 16 | 160 | 72 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 8 |
| 64 | 16 | 176 | 183 | $0D | $21 | $2A | $01 | 0 | $B8 | Self-drawing tile bridge (variant 1) | 8 |
| 65 | 17 | 49 | 88 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 8 |
| 66 | 18 | 64 | 56 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 8 |
| 67 | 18 | 192 | 152 | $49 | $64 | $97 | $C0 | 1 | $90 | Slow homing drifter | 8 |
| 68 | 19 | 136 | 103 | $0C | $20 | $2A | $01 | 0 | $B8 | Self-drawing tile bridge (variant 0) | 9 |
| 69 | 20 | 160 | 152 | $12 | $30 | $52 | $93 | 9 | $90 | Swarm hive | 10 |
| 70 | 24 | 216 | 0 | $79 | $B8 | $00 | $00 | 0 | $90 | Robot Master intro shell | 12 |
| 71 | 25 | 192 | 184 | $31 | $42 | $5A | $00 | 0 | $90 | Eddie (item giver) | 14 |

## Stage 5: Dust Man (bank $25, music $07)

Dust Man: 24 screens (0-23). Horizontal 0-4, a 6-screen descent 5-10, climb 11 (checkpoint 1), section 3 (config $A4, screens 12-16, vertical, screens advance going up) with the breakable blocks, horizontal 17-18 with the descending press, climb 19, section 6 ($A1, 20-21), boss corridor 22 (checkpoint 2), boss room 23.

Gimmicks:

- Breakable blocks (collision $90) on screens 12-16: any player shot that calls bank $3A L_884B (buster, Dive Missile, Drill Bomb, Ring, Dust Crusher, Pharaoh Shot) breaks the block it touches; the cell lists are fixed $E566 (per screen) -> $E577 (cell, bit) pairs; the bitmap $0680 records broken blocks and fixed L_E4DD blanks the nametable.
- Descending press: type $5E on screen $0C drives a scrolling layer (screen $18 drawn as the press, game mode 4, IRQ split $C0) that drifts 0.5 px/f and reverses every 128 frames.
- Pillar assemblers ($73): rising blocks that build a temporary solid core (600 frames).
- Palette commands $D4 (screen 12) and $D3 (screen 17) rewrite BG palette row 2.

Tables: metatile_tiles $25:A000-A3FF (file 0x4a010); metatile_attr $25:A400 (file 0x4a410); blocks $25:A500 (file 0x4a510); layouts $25:A900 (file 0x4a910); screen_layout $25:B500 (file 0x4b510); spawn $25:B100/B180/B200/B280 (file 0x4b110); spawn_start_index $25:B300 (file 0x4b310); sections $25:B530 (file 0x4b540); warps $25:B540; section_palette_set $25:B550; section_chr_stream $25:B560; boss_door_tiles $25:B570-B589; palette_sets $25:B590 + set*20 (16 colours), $B5A0 + set*20 (4 pal-anim programs).

BG CHR at start: PPU $0000 <- $16:9000 (4096 bytes, file 0x2d010).

Start: screen 0, section 0, x $80 y $64, teleport landing y $4C, BG palette set 0, visual set $05.

Checkpoints: cp1 reached at screen 11 -> restart screen 11, section 2, extra visual set $46, palette set 2 ($C8D3); cp2 reached at screen 22 -> restart screen 22, section 7, extra visual set $00, palette set 1 ($C8D7).

Warps: none. Terminator ($00) at section 9; main path = 24 screens.

Boss door rooms [7, 8]. Open: PPU $22DE tiles $FE $FE $FE $FD, attr index 47 pos 3 bits $C0 $0C $C0 $0C. Close: PPU $2201 tiles $FF $FF $FF $FF, attr index 32 pos 0 bits $00 $00 $00 $00. (fixed L_E682: PPU addr $B570/$B571, 4 tile ids $B572-$B575 written top-down 4 frames apart, attr byte index $B576, bit pos $B577, attr bits $B578-$B57B; sound $2C; fixed L_E751: same layout at $B57C-$B589)

### Rooms (sections)

| room | screens | config | up | down | horiz | door | pal set | stream | BG palettes | SP2 / SP3 | pal-anim | collision |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-4 | $24 |  |  | y |  | $00 | $00 | 0F 30 27 07 / 0F 30 23 06 / 0F 02 0F 02 / 0F 30 22 09 | 0F 0F 20 27 / 0F 0F 20 16 | -- -- $B6 -- | $00:654 $10:626 |
| 1 | 5-10 | $65 |  | y | y |  | $02 | $21 | 0F 30 27 07 / 0F 30 23 06 / 0F 27 05 02 / 0F 30 22 09 | 0F 0F 27 16 / 0F 0F 20 16 | -- -- -- -- | $00:846 $10:658 $20:4 $30:28 |
| 2 | 11-11 | $80 | y |  |  |  | $00 | $08 | 0F 30 27 07 / 0F 30 23 06 / 0F 27 05 02 / 0F 30 22 09 | 0F 0F 20 16 / 0F 0F 0F 0F | -- -- -- -- | $00:84 $10:164 $20:7 $40:1 |
| 3 | 12-16 | $A4 | y |  | y |  | $00 | $1C | 0F 30 27 07 / 0F 30 23 06 / 0F 27 05 02 / 0F 30 22 09 | 0F 0F 20 27 / 0F 0F 20 16 | -- -- -- -- | $00:488 $10:644 $20:3 $40:1 $90:144 |
| 4 | 17-18 | $21 |  |  | y |  | $02 | $4B | 0F 30 27 07 / 0F 30 23 06 / 0F 27 05 02 / 0F 30 22 09 | 0F 0F 10 16 / 0F 0F 20 16 | -- -- -- -- | $00:212 $10:295 $20:5 |
| 5 | 19-19 | $80 | y |  |  |  | $00 | $30 | 0F 30 27 07 / 0F 30 23 06 / 0F 27 05 02 / 0F 30 22 09 | 0F 0F 20 27 / 0F 0F 0F 0F | -- -- -- -- | $00:96 $10:137 $20:12 $30:10 $40:1 |
| 6 | 20-21 | $A1 | y |  | y |  | $01 | $21 | 0F 30 27 07 / 0F 25 05 04 / 0F 26 04 0F / 0F 30 22 09 | 0F 0F 27 16 / 0F 0F 20 16 | -- $90 $91 -- | $00:243 $10:261 $20:3 $40:1 $50:4 |
| 7 | 22-22 | $30 |  |  | y | y | $00 | $00 | 0F 30 27 07 / 0F 25 05 04 / 0F 26 04 0F / 0F 30 22 09 | 0F 0F 27 16 / 0F 0F 20 16 | -- $90 $91 -- | $00:56 $10:196 $50:4 |
| 8 | 23-23 | $30 |  |  | y | y | $00 | $29 | 0F 30 27 07 / 0F 25 05 04 / 0F 26 04 0F / 0F 30 22 09 | 0F 0F 20 10 / 0F 0F 20 21 | -- $90 $91 -- | $00:140 $10:116 |

Sprite tiles $A0-$FF per room (bank:address of each 256-byte page $A0,$B0,...,$F0; forward path):

- room 0: $1C:8000 $1C:8100 $07:B500 $07:B600 unset $1C:8A00. [start: visual set only]
- room 1: $08:9E00 $07:BC00 $06:9200 $07:BD00 $07:BE00 $07:BF00. [stream $21: $08:9E00 x16 -> $1A00, $07:BC00 x16 -> $1B00, $07:BD00 x48 -> $1D00, $06:9200 x16 -> $1C00]
- room 2: $08:9E00 $07:BC00 $06:9200 $07:BD00 $00:8E00 $00:8F00. [stream $08: $00:8E00 x32 -> $1E00]
- room 3: $1C:8000 $1C:8100 $1C:8200 $1C:8300 $00:8E00 $00:8F00. [stream $1C: $1C:8000 x64 -> $1A00]
- room 4: $1C:8000 $09:A000 $1C:8200 $09:A100 $09:A200 $09:A300. [stream $4B: $09:A000 x16 -> $1B00, $09:A100 x48 -> $1D00]
- room 5: $1C:8000 $1C:8100 $1C:8200 $09:A100 $09:A200 $09:A300. [stream $30: $1C:8000 x48 -> $1A00]
- room 6: $08:9E00 $07:BC00 $06:9200 $07:BD00 $07:BE00 $07:BF00. [stream $21: $08:9E00 x16 -> $1A00, $07:BC00 x16 -> $1B00, $07:BD00 x48 -> $1D00, $06:9200 x16 -> $1C00]
- room 7: $08:9E00 $07:BC00 $06:9200 $07:BD00 $07:BE00 $07:BF00. [stream $00: ]
- room 8: $01:AE00 $01:AF00 $01:B000 $01:B100 $01:B200 $01:B300. [stream $29: $01:AE00 x32 -> $1A00, $01:B000 x64 -> $1C00]

### Object list

| idx | screen | x | y | code | type | sub | shape | hp | flags | name | room |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 1 | 1 | 176 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 0 |
| 1 | 1 | 104 | 170 | $3C | $56 | $86 | $A0 | 1 | $90 | Pop-up spread fish | 0 |
| 2 | 1 | 208 | 224 | $73 | $B4 | $00 | $00 | 0 | $94 | Leaf dropper | 0 |
| 3 | 2 | 88 | 170 | $3C | $56 | $86 | $A0 | 1 | $90 | Pop-up spread fish | 0 |
| 4 | 2 | 216 | 224 | $73 | $B4 | $00 | $00 | 0 | $94 | Leaf dropper | 0 |
| 5 | 3 | 96 | 176 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 0 |
| 6 | 3 | 208 | 224 | $73 | $B4 | $00 | $00 | 0 | $94 | Leaf dropper | 0 |
| 7 | 4 | 96 | 144 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 0 |
| 8 | 5 | 48 | 88 | $5A | $C1 | $1A | $00 | 28 | $90 | Placed item | 1 |
| 9 | 7 | 64 | 164 | $33 | $46 | $1F | $D3 | 14 | $90 | Hopping decoy | 1 |
| 10 | 7 | 128 | 160 | $4F | $73 | $00 | $00 | 0 | $94 | Pillar assembler | 1 |
| 11 | 7 | 208 | 144 | $4F | $73 | $00 | $00 | 0 | $94 | Pillar assembler | 1 |
| 12 | 7 | 240 | 48 | $00 | $10 | $01 | $C0 | 2 | $90 | Homing hazard (ground popper) | 1 |
| 13 | 8 | 32 | 160 | $4F | $73 | $00 | $00 | 0 | $94 | Pillar assembler | 1 |
| 14 | 8 | 96 | 112 | $00 | $10 | $01 | $C0 | 2 | $90 | Homing hazard (ground popper) | 1 |
| 15 | 8 | 112 | 144 | $4F | $73 | $00 | $00 | 0 | $94 | Pillar assembler | 1 |
| 16 | 8 | 192 | 176 | $4F | $73 | $00 | $00 | 0 | $94 | Pillar assembler | 1 |
| 17 | 8 | 240 | 144 | $00 | $10 | $01 | $C0 | 2 | $90 | Homing hazard (ground popper) | 1 |
| 18 | 9 | 16 | 160 | $4F | $73 | $00 | $00 | 0 | $94 | Pillar assembler | 1 |
| 19 | 9 | 96 | 160 | $4F | $73 | $00 | $00 | 0 | $94 | Pillar assembler | 1 |
| 20 | 9 | 112 | 96 | $00 | $10 | $01 | $C0 | 2 | $90 | Homing hazard (ground popper) | 1 |
| 21 | 9 | 160 | 128 | $4F | $73 | $00 | $00 | 0 | $94 | Pillar assembler | 1 |
| 22 | 9 | 176 | 128 | $00 | $10 | $01 | $C0 | 2 | $90 | Homing hazard (ground popper) | 1 |
| 23 | 9 | 240 | 176 | $4F | $73 | $00 | $00 | 0 | $94 | Pillar assembler | 1 |
| 24 | 10 | 16 | 144 | $00 | $10 | $01 | $C0 | 2 | $90 | Homing hazard (ground popper) | 1 |
| 25 | 10 | 128 | 112 | $00 | $10 | $01 | $C0 | 2 | $90 | Homing hazard (ground popper) | 1 |
| 26 | 10 | 240 | 64 | $00 | $10 | $01 | $C0 | 2 | $90 | Homing hazard (ground popper) | 1 |
| 27 | 11 | 32 | 88 | $31 | $42 | $5A | $00 | 0 | $90 | Eddie (item giver) | 2 |
| 28 | 12 | 0 | 0 | $D4 | cmd | | | | | BG row 2 <- 36 17 06 (set 13) | 3 |
| 29 | 12 | 0 | 0 | $44 | $5E | $00 | $00 | 0 | $90 | Scrolling layer driver (Dust) | 3 |
| 30 | 13 | 16 | 186 | $3C | $56 | $86 | $A0 | 1 | $90 | Pop-up spread fish | 3 |
| 31 | 13 | 208 | 186 | $3C | $56 | $86 | $A0 | 1 | $90 | Pop-up spread fish | 3 |
| 32 | 14 | 32 | 186 | $3C | $56 | $86 | $A0 | 1 | $90 | Pop-up spread fish | 3 |
| 33 | 15 | 48 | 186 | $3C | $56 | $86 | $A0 | 1 | $90 | Pop-up spread fish | 3 |
| 34 | 16 | 112 | 186 | $3C | $56 | $86 | $A0 | 1 | $90 | Pop-up spread fish | 3 |
| 35 | 17 | 0 | 0 | $D3 | cmd | | | | | BG row 2 <- 27 05 02 (set 12) | 4 |
| 36 | 18 | 16 | 96 | $6E | $A7 | $60 | $EE | 12 | $90 | Two-attack gunner | 4 |
| 37 | 19 | 80 | 106 | $42 | $5C | $86 | $A0 | 3 | $90 | Pop-up triple shooter | 5 |
| 38 | 21 | 80 | 132 | $33 | $46 | $1F | $D3 | 14 | $90 | Hopping decoy | 6 |
| 39 | 23 | 216 | 0 | $79 | $B8 | $00 | $00 | 0 | $90 | Robot Master intro shell | 8 |

## Stage 6: Dive Man (bank $26, music $05)

Dive Man: 25 main screens (0-24) + the Wire side path 25-29. Long water runs (horizontal 0-6, 7, 8-9), climb 10 and section 4 ($A1, 11-12), drop 13, section 6 ($62, 14-16, screens advance going down), horizontal 17-22 with the moving water layer; the mid-boss sits on screens 7 and $11; boss corridor 23, boss room 24. Going down at screen 18 warps to section 13 (screens 25-26) and on down to 27-29 where the Wire adaptor ($C2) sits.

Gimmicks:

- Water: collision $60. Entities use gravity $15 underwater (e.g. L_A870). The water line is $013E (water_line_y).
- Moving water level: types $6B/$6C redraw screen $1E as a moving layer (game mode 5, split $78), drifting with reversal every 144 frames; $CF entities ride the line ($013E+8) as invisible contact hazards.
- Mid-boss $52 (IRQ split, game mode 2) on screens 7 and $11, with invisible solid blocks (type $01, flags $92).
- Palette commands $CD/$CE (screen 8), $CF+$D8 (screen 14, $D8 = pal-anim program $B0 on row 3), $CF+$E0 (screen 18), $CF (screen 21), $E1 (screen 22).
- Wire adaptor item ($C2 sub $51) at screen $1D x136 y184.

Tables: metatile_tiles $26:A000-A3FF (file 0x4c010); metatile_attr $26:A400 (file 0x4c410); blocks $26:A500 (file 0x4c510); layouts $26:A900 (file 0x4c910); screen_layout $26:B500 (file 0x4d510); spawn $26:B100/B180/B200/B280 (file 0x4d110); spawn_start_index $26:B300 (file 0x4d310); sections $26:B530 (file 0x4d540); warps $26:B540; section_palette_set $26:B550; section_chr_stream $26:B560; boss_door_tiles $26:B570-B589; palette_sets $26:B590 + set*20 (16 colours), $B5A0 + set*20 (4 pal-anim programs).

BG CHR at start: PPU $0000 <- $16:8000 (4096 bytes, file 0x2c010).

Start: screen 0, section 0, x $80 y $64, teleport landing y $4C, BG palette set 0, visual set $06.

Checkpoints: cp1 reached at screen 14 -> restart screen 14, section 6, extra visual set $47, palette set 0 ($C8DB); cp2 reached at screen 23 -> restart screen 23, section 10, extra visual set $00, palette set 3 ($C8DF).

Warps: screen 18 flags $40 -> section 13 screen 25. Terminator ($00) at section 12; main path = 25 screens.

Boss door rooms [10, 11]. Open: PPU $22DE tiles $FE $FE $FE $FD, attr index 47 pos 3 bits $80 $08 $80 $08. Close: PPU $2201 tiles $FF $FF $FF $FF, attr index 32 pos 0 bits $00 $00 $00 $00. (fixed L_E682: PPU addr $B570/$B571, 4 tile ids $B572-$B575 written top-down 4 frames apart, attr byte index $B576, bit pos $B577, attr bits $B578-$B57B; sound $2C; fixed L_E751: same layout at $B57C-$B589)

### Rooms (sections)

| room | screens | config | up | down | horiz | door | pal set | stream | BG palettes | SP2 / SP3 | pal-anim | collision |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-6 | $26 |  |  | y |  | $00 | $00 | 11 20 2B 0F / 11 30 21 21 / 11 38 28 0F / 11 20 28 16 | 0F 0F 20 29 / 0F 0F 20 27 | -- $8D -- $B0 | $00:525 $10:449 $30:24 $60:794 |
| 1 | 7-7 | $20 |  |  | y |  | $01 | $17 | 11 20 2B 0F / 11 30 21 21 / 11 11 11 11 / 11 11 11 11 | 0F 0F 22 11 / 0F 0F 20 16 | -- $8D -- -- | $00:32 $10:26 $30:5 $60:193 |
| 2 | 8-9 | $21 |  |  | y |  | $00 | $18 | 11 20 2B 0F / 11 30 21 21 / 11 11 11 11 / 11 11 11 11 | 0F 0F 20 29 / 0F 0F 20 27 | -- $8D -- -- | $00:58 $10:99 $20:4 $30:9 $60:342 |
| 3 | 10-10 | $80 | y |  |  |  | $00 | $08 | 11 20 2B 0F / 11 30 21 21 / 11 11 11 11 / 11 11 11 11 | 0F 0F 20 16 / 0F 0F 0F 0F | -- $8D -- -- | $00:136 $10:110 $20:9 $40:1 |
| 4 | 11-12 | $A1 | y |  | y |  | $00 | $4C | 11 20 2B 0F / 11 30 21 21 / 11 11 11 11 / 11 11 11 11 | 0F 0F 27 16 / 0F 0F 20 16 | -- $8D -- -- | $00:394 $10:114 $20:3 $40:1 |
| 5 | 13-13 | $40 |  | y |  |  | $00 | $00 | 11 20 2B 0F / 11 30 21 21 / 11 11 11 11 / 11 11 11 11 | 0F 0F 27 16 / 0F 0F 20 16 | -- $8D -- -- | $00:168 $10:88 |
| 6 | 14-16 | $62 |  | y | y |  | $00 | $3F | 11 20 2B 0F / 11 30 21 21 / 11 11 11 11 / 11 11 11 11 | 0F 0F 20 29 / 0F 0F 20 27 | -- $8D -- -- | $00:48 $10:176 $30:8 $60:536 |
| 7 | 17-17 | $20 |  |  | y |  | $01 | $17 | 11 20 2B 0F / 11 30 21 21 / 11 11 11 11 / 11 11 11 11 | 0F 0F 22 11 / 0F 0F 20 16 | -- $8D -- -- | $00:18 $10:25 $30:5 $60:208 |
| 8 | 18-20 | $22 |  |  | y |  | $00 | $2F | 11 20 2B 0F / 11 30 21 21 / 11 11 11 11 / 11 11 11 11 | 0F 0F 20 16 / 0F 0F 20 27 | -- $8D -- -- | $00:44 $10:149 $30:19 $60:556 |
| 9 | 21-22 | $21 |  |  | y |  | $00 | $00 | 11 20 2B 0F / 11 30 21 21 / 11 11 11 11 / 11 11 11 11 | 0F 0F 20 16 / 0F 0F 20 27 | -- $8D -- -- | $00:26 $10:104 $30:8 $50:4 $60:370 |
| 10 | 23-23 | $30 |  |  | y | y | $03 | $00 | 11 20 2B 0F / 11 30 21 21 / 11 13 03 0F / 11 20 28 16 | 0F 0F 20 16 / 0F 0F 20 27 | -- $8D -- $B0 | $10:167 $50:4 $60:85 |
| 11 | 24-24 | $30 |  |  | y | y | $00 | $2A | 11 20 2B 0F / 11 30 21 21 / 11 13 03 0F / 11 20 28 16 | 0F 0F 20 1C / 0F 0F 20 16 | -- $8D -- $B0 | $10:84 $60:172 |
| 13 (after terminator) | 25-26 | $41 |  | y |  |  | $00 | $00 | 11 20 2B 0F / 11 30 21 21 / 11 11 11 11 / 11 11 11 11 | 0F 0F 20 16 / 0F 0F 20 27 | -- $8D -- -- | $00:2 $10:110 $30:54 $60:346 |
| 14 (after terminator) | 27-29 | $42 |  | y |  |  | $02 | $49 | 0C 39 1B 0F / 0C 30 21 21 / 0C 38 28 0F / 0C 20 28 16 | 0F 0F 20 29 / 0F 0F 0F 0F | -- $8D -- $B0 | $10:149 $30:76 $60:543 |

Sprite tiles $A0-$FF per room (bank:address of each 256-byte page $A0,$B0,...,$F0; forward path):

- room 0: $09:B500 $03:BF00 $06:8300 $09:B300 $09:B400 $05:BD00. [start: visual set only]
- room 1: $09:BF00 $09:BB00 $09:BC00 $08:8300 $09:BE00 $05:BD00. [stream $17: $15:B500 x80 -> $0B00, $09:BF00 x16 -> $1A00, $09:BB00 x32 -> $1B00, $08:8300 x16 -> $1D00, $09:BE00 x16 -> $1E00]
- room 2: $09:B500 $09:BB00 $09:BC00 $09:B300 $09:B400 $05:BD00. [stream $18: $16:8B00 x32 -> $0B00, $15:BA00 x48 -> $0D00, $09:B500 x16 -> $1A00, $09:B300 x32 -> $1D00, $05:BD00 x16 -> $1F00]
- room 3: $09:B500 $09:BB00 $09:BC00 $09:B300 $00:8E00 $00:8F00. [stream $08: $00:8E00 x32 -> $1E00]
- room 4: $1C:8400 $07:BC00 $1C:8B00 $07:BD00 $07:BE00 $07:BF00. [stream $4C: $1C:8400 x16 -> $1A00, $07:BC00 x16 -> $1B00, $07:BD00 x48 -> $1D00, $1C:8B00 x16 -> $1C00]
- room 5: $1C:8400 $07:BC00 $1C:8B00 $07:BD00 $07:BE00 $07:BF00. [stream $00: ]
- room 6: $09:B500 $07:BC00 $1C:8B00 $09:B600 $09:B700 $05:BD00. [stream $3F: $16:8B00 x80 -> $0B00, $09:B500 x16 -> $1A00, $09:B600 x32 -> $1D00, $05:BD00 x16 -> $1F00]
- room 7: $09:BF00 $09:BB00 $09:BC00 $08:8300 $09:BE00 $05:BD00. [stream $17: $15:B500 x80 -> $0B00, $09:BF00 x16 -> $1A00, $09:BB00 x32 -> $1B00, $08:8300 x16 -> $1D00, $09:BE00 x16 -> $1E00]
- room 8: $09:BF00 $03:BF00 $09:B000 $09:B600 $09:B700 $05:BD00. [stream $2F: $16:8B00 x80 -> $0B00, $03:BF00 x16 -> $1B00, $09:B000 x16 -> $1C00, $09:B600 x32 -> $1D00]
- room 9: $09:BF00 $03:BF00 $09:B000 $09:B600 $09:B700 $05:BD00. [stream $00: ]
- room 10: $09:BF00 $03:BF00 $09:B000 $09:B600 $09:B700 $05:BD00. [stream $00: ]
- room 11: $01:B400 $01:B500 $01:B600 $01:B700 $01:B800 $01:B900. [stream $2A: $03:B200 x16 -> $1800, $01:B400 x96 -> $1A00]
- room 13: $09:BF00 $03:BF00 $09:B000 $09:B600 $09:B700 $05:BD00. [stream $00: ]
- room 14: $09:BF00 $03:BF00 $03:B900 $09:B600 $09:B700 $05:BD00. [stream $49: $03:B900 x16 -> $1C00]

### Object list

| idx | screen | x | y | code | type | sub | shape | hp | flags | name | room |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 1 | 16 | 184 | $78 | $B7 | $A9 | $C0 | 3 | $90 | Floor skater | 0 |
| 1 | 1 | 128 | 144 | $4D | $70 | $98 | $C0 | 1 | $90 | Water leaper | 0 |
| 2 | 1 | 192 | 184 | $78 | $B7 | $A9 | $C0 | 3 | $90 | Floor skater | 0 |
| 3 | 2 | 16 | 144 | $4D | $70 | $98 | $C0 | 1 | $90 | Water leaper | 0 |
| 4 | 2 | 112 | 144 | $4D | $70 | $98 | $C0 | 1 | $90 | Water leaper | 0 |
| 5 | 2 | 240 | 144 | $4D | $70 | $98 | $C0 | 1 | $90 | Water leaper | 0 |
| 6 | 3 | 96 | 144 | $4D | $70 | $98 | $C0 | 1 | $90 | Water leaper | 0 |
| 7 | 3 | 104 | 184 | $4A | $65 | $7C | $A0 | 1 | $90 | Leaping fish | 0 |
| 8 | 3 | 192 | 160 | $45 | $5F | $84 | $C0 | 2 | $90 | Ceiling smasher | 0 |
| 9 | 4 | 16 | 128 | $45 | $5F | $84 | $C0 | 2 | $90 | Ceiling smasher | 0 |
| 10 | 4 | 144 | 96 | $45 | $5F | $84 | $C0 | 2 | $90 | Ceiling smasher | 0 |
| 11 | 5 | 88 | 184 | $4A | $65 | $7C | $A0 | 1 | $90 | Leaping fish | 0 |
| 12 | 5 | 176 | 152 | $4A | $65 | $7C | $A0 | 1 | $90 | Leaping fish | 0 |
| 13 | 5 | 232 | 32 | $45 | $5F | $84 | $C0 | 2 | $90 | Ceiling smasher | 0 |
| 14 | 6 | 112 | 152 | $4A | $65 | $7C | $A0 | 1 | $90 | Leaping fish | 0 |
| 15 | 6 | 232 | 112 | $45 | $5F | $84 | $C0 | 2 | $90 | Ceiling smasher | 0 |
| 16 | 7 | 176 | 0 | $38 | $52 | $5B | $D8 | 14 | $90 | Drifting split-screen mid-boss (Dive) | 1 |
| 17 | 7 | 176 | 111 | $37 | $80 | $7F | $00 | 0 | $94 | effect / boss part | 1 |
| 18 | 7 | 176 | 111 | $39 | $80 | $81 | $00 | 0 | $94 | effect / boss part | 1 |
| 19 | 7 | 176 | 111 | $3A | $80 | $83 | $00 | 0 | $94 | effect / boss part | 1 |
| 20 | 7 | 176 | 120 | $83 | $01 | $00 | $33 | 0 | $92 | Invisible solid block | 1 |
| 21 | 8 | 0 | 0 | $CD | cmd | | | | | BG row 2 <- 20 21 0F (set 6) | 2 |
| 22 | 8 | 0 | 0 | $CE | cmd | | | | | BG row 3 <- 20 29 0F (set 7) | 2 |
| 23 | 9 | 32 | 184 | $4A | $65 | $7C | $A0 | 1 | $90 | Leaping fish | 2 |
| 24 | 9 | 56 | 96 | $45 | $5F | $84 | $C0 | 2 | $90 | Ceiling smasher | 2 |
| 25 | 9 | 96 | 64 | $45 | $5F | $84 | $C0 | 2 | $90 | Ceiling smasher | 2 |
| 26 | 9 | 160 | 128 | $45 | $5F | $84 | $C0 | 2 | $90 | Ceiling smasher | 2 |
| 27 | 10 | 40 | 128 | $31 | $42 | $5A | $00 | 0 | $90 | Eddie (item giver) | 3 |
| 28 | 12 | 16 | 164 | $33 | $46 | $1F | $D3 | 14 | $90 | Hopping decoy | 4 |
| 29 | 14 | 0 | 0 | $CF | cmd | | | | | BG row 2 <- 38 28 0F (set 8) | 6 |
| 30 | 14 | 0 | 0 | $D8 | cmd | | | | | pal-anim row 3 = program $B0 | 6 |
| 31 | 14 | 0 | 0 | $16 | $6B | $00 | $00 | 0 | $90 | Scrolling layer driver (Dive, A) | 6 |
| 32 | 15 | 48 | 80 | $45 | $5F | $84 | $C0 | 2 | $90 | Ceiling smasher | 6 |
| 33 | 15 | 112 | 112 | $5D | $91 | $66 | $E0 | 2 | $90 | Water skimmer | 6 |
| 34 | 15 | 144 | 80 | $45 | $5F | $84 | $C0 | 2 | $90 | Ceiling smasher | 6 |
| 35 | 15 | 176 | 112 | $5D | $91 | $66 | $E0 | 2 | $90 | Water skimmer | 6 |
| 36 | 16 | 48 | 80 | $45 | $5F | $84 | $C0 | 2 | $90 | Ceiling smasher | 6 |
| 37 | 16 | 80 | 112 | $5D | $91 | $66 | $E0 | 2 | $90 | Water skimmer | 6 |
| 38 | 16 | 128 | 112 | $45 | $5F | $84 | $C0 | 2 | $90 | Ceiling smasher | 6 |
| 39 | 16 | 176 | 80 | $45 | $5F | $84 | $C0 | 2 | $90 | Ceiling smasher | 6 |
| 40 | 16 | 240 | 112 | $5D | $91 | $66 | $E0 | 2 | $90 | Water skimmer | 6 |
| 41 | 17 | 176 | 0 | $38 | $52 | $5B | $D8 | 14 | $90 | Drifting split-screen mid-boss (Dive) | 7 |
| 42 | 17 | 176 | 111 | $37 | $80 | $7F | $00 | 0 | $94 | effect / boss part | 7 |
| 43 | 17 | 176 | 111 | $39 | $80 | $81 | $00 | 0 | $94 | effect / boss part | 7 |
| 44 | 17 | 176 | 111 | $3A | $80 | $83 | $00 | 0 | $94 | effect / boss part | 7 |
| 45 | 17 | 176 | 120 | $83 | $01 | $00 | $33 | 0 | $92 | Invisible solid block | 7 |
| 46 | 18 | 0 | 0 | $CF | cmd | | | | | BG row 2 <- 38 28 0F (set 8) | 8 |
| 47 | 18 | 0 | 0 | $E0 | cmd | | | | | BG row 3 <- 20 21 0F (set 21) | 8 |
| 48 | 18 | 0 | 0 | $17 | $6C | $00 | $00 | 0 | $90 | Scrolling layer driver (Dive, B) | 8 |
| 49 | 19 | 16 | 160 | $5D | $91 | $66 | $E0 | 2 | $90 | Water skimmer | 8 |
| 50 | 19 | 32 | 24 | $87 | $CF | $00 | $93 | 0 | $90 | Layer rider | 8 |
| 51 | 19 | 64 | 176 | $5D | $91 | $66 | $E0 | 2 | $90 | Water skimmer | 8 |
| 52 | 19 | 144 | 160 | $77 | $B6 | $A7 | $C0 | 0 | $90 | Floating proximity bomb | 8 |
| 53 | 19 | 176 | 24 | $87 | $CF | $00 | $93 | 0 | $90 | Layer rider | 8 |
| 54 | 19 | 240 | 160 | $5D | $91 | $66 | $E0 | 2 | $90 | Water skimmer | 8 |
| 55 | 20 | 48 | 176 | $5D | $91 | $66 | $E0 | 2 | $90 | Water skimmer | 8 |
| 56 | 20 | 48 | 24 | $87 | $CF | $00 | $93 | 0 | $90 | Layer rider | 8 |
| 57 | 20 | 80 | 128 | $77 | $B6 | $A7 | $C0 | 0 | $90 | Floating proximity bomb | 8 |
| 58 | 20 | 176 | 24 | $87 | $CF | $00 | $93 | 0 | $90 | Layer rider | 8 |
| 59 | 20 | 224 | 176 | $77 | $B6 | $A7 | $C0 | 0 | $90 | Floating proximity bomb | 8 |
| 60 | 21 | 128 | 96 | $77 | $B6 | $A7 | $C0 | 0 | $90 | Floating proximity bomb | 9 |
| 61 | 21 | 192 | 128 | $77 | $B6 | $A7 | $C0 | 0 | $90 | Floating proximity bomb | 9 |
| 62 | 21 | 240 | 176 | $77 | $B6 | $A7 | $C0 | 0 | $90 | Floating proximity bomb | 9 |
| 63 | 21 | 248 | 0 | $CF | cmd | | | | | BG row 2 <- 38 28 0F (set 8) | 9 |
| 64 | 22 | 16 | 144 | $5D | $91 | $66 | $E0 | 2 | $90 | Water skimmer | 9 |
| 65 | 22 | 64 | 128 | $77 | $B6 | $A7 | $C0 | 0 | $90 | Floating proximity bomb | 9 |
| 66 | 22 | 112 | 112 | $5D | $91 | $66 | $E0 | 2 | $90 | Water skimmer | 9 |
| 67 | 22 | 160 | 160 | $77 | $B6 | $A7 | $C0 | 0 | $90 | Floating proximity bomb | 9 |
| 68 | 22 | 192 | 144 | $5D | $91 | $66 | $E0 | 2 | $90 | Water skimmer | 9 |
| 69 | 22 | 255 | 0 | $E1 | cmd | | | | | BG row 2 <- 13 03 0F (set 22) | 9 |
| 70 | 24 | 216 | 0 | $79 | $B8 | $00 | $00 | 0 | $90 | Robot Master intro shell | 11 |
| 71 | 29 | 136 | 184 | $7E | $C2 | $51 | $00 | 0 | $90 | Wire adaptor item | 14 |

## Stage 7: Skull Man (bank $27, music $06)

Skull Man: 27 screens. Horizontal 0-4, climb 5, section 2 ($A4, screens 6-10), climb 11, section 4 ($A3, screens 12-15, items at 15), then the warp records: screen 12 going up -> section 6 at screen 16 (checkpoint 1), screen 16 going down -> section 4 at screen 12. Section 5 is the $00 terminator, so sections 6-9 are reached only through that warp. How the player moves between screens 12-15 and the warp was not traced (see unknowns). Then section 7 ($63, 21-24), boss corridor 25 (checkpoint 2), boss room 26.

Gimmicks:

- No special terrain (no water, spikes or breakables in the collision data).
- Wave flyer generators ($BD) spawn type $BE flyers from the screen edges every 556 frames.
- Palette commands $D5/$D6/$D7 on screen 21 rewrite BG rows 0, 1 and 3.

Tables: metatile_tiles $27:A000-A3FF (file 0x4e010); metatile_attr $27:A400 (file 0x4e410); blocks $27:A500 (file 0x4e510); layouts $27:A900 (file 0x4e910); screen_layout $27:B500 (file 0x4f510); spawn $27:B100/B180/B200/B280 (file 0x4f110); spawn_start_index $27:B300 (file 0x4f310); sections $27:B530 (file 0x4f540); warps $27:B540; section_palette_set $27:B550; section_chr_stream $27:B560; boss_door_tiles $27:B570-B589; palette_sets $27:B590 + set*20 (16 colours), $B5A0 + set*20 (4 pal-anim programs).

BG CHR at start: PPU $0000 <- $17:A000 (4096 bytes, file 0x2e010).

Start: screen 0, section 0, x $80 y $64, teleport landing y $4C, BG palette set 0, visual set $07.

Checkpoints: cp1 reached at screen 16 -> restart screen 16, section 6, extra visual set $48, palette set 0 ($C8E3); cp2 reached at screen 25 -> restart screen 25, section 8, extra visual set $00, palette set 2 ($C8E7).

Warps: screen 12 flags $80 -> section 6 screen 16; screen 16 flags $40 -> section 4 screen 12. Terminator ($00) at section 5; main path = 16 screens.

Boss door rooms [8, 9]. Open: PPU $22DE tiles $FE $FE $FE $FD, attr index 47 pos 3 bits $80 $08 $80 $08. Close: PPU $2201 tiles $FF $FF $FF $FF, attr index 32 pos 0 bits $00 $00 $00 $00. (fixed L_E682: PPU addr $B570/$B571, 4 tile ids $B572-$B575 written top-down 4 frames apart, attr byte index $B576, bit pos $B577, attr bits $B578-$B57B; sound $2C; fixed L_E751: same layout at $B57C-$B589)

### Rooms (sections)

| room | screens | config | up | down | horiz | door | pal set | stream | BG palettes | SP2 / SP3 | pal-anim | collision |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-4 | $24 |  |  | y |  | $00 | $1D | 0F 30 10 11 / 0F 31 21 11 / 0F 22 13 03 / 0F 13 03 11 | 0F 0F 20 16 / 0F 0F 20 29 | -- -- -- -- | $00:569 $10:706 $20:5 |
| 1 | 5-5 | $80 | y |  |  |  | $00 | $1F | 0F 30 10 11 / 0F 31 21 11 / 0F 22 13 03 / 0F 13 03 11 | 0F 0F 20 29 / 0F 0F 20 2C | -- -- -- -- | $00:86 $10:158 $20:11 $40:1 |
| 2 | 6-10 | $A4 | y |  | y |  | $00 | $36 | 0F 30 10 11 / 0F 31 21 11 / 0F 22 13 03 / 0F 13 03 11 | 0F 0F 20 29 / 0F 0F 20 15 | -- -- -- -- | $00:591 $10:678 $20:10 $40:1 |
| 3 | 11-11 | $80 | y |  |  |  | $00 | $08 | 0F 30 10 11 / 0F 31 21 11 / 0F 22 13 03 / 0F 13 03 11 | 0F 0F 20 16 / 0F 0F 0F 0F | -- -- -- -- | $00:69 $10:174 $20:12 $40:1 |
| 4 | 12-15 | $A3 | y |  | y |  | $00 | $1E | 0F 30 10 11 / 0F 31 21 11 / 0F 22 13 03 / 0F 13 03 11 | 0F 0F 20 29 / 0F 0F 20 16 | -- -- -- -- | $00:615 $10:393 $20:16 |
| 6 (after terminator) | 16-20 | $A4 | y |  | y |  | $00 | $31 | 0F 30 10 11 / 0F 31 21 11 / 0F 22 13 03 / 0F 13 03 11 | 0F 0F 20 26 / 0F 0F 20 29 | -- -- -- -- | $00:740 $10:532 $20:6 $40:2 |
| 7 (after terminator) | 21-24 | $63 |  | y | y |  | $00 | $1F | 0F 30 10 11 / 0F 31 21 11 / 0F 22 13 03 / 0F 13 03 11 | 0F 0F 20 29 / 0F 0F 20 2C | -- -- -- -- | $00:727 $10:293 $50:4 |
| 8 (after terminator) | 25-25 | $30 |  |  | y | y | $00 | $00 | 0F 30 10 11 / 0F 31 21 11 / 0F 22 13 03 / 0F 13 03 11 | 0F 0F 20 29 / 0F 0F 20 2C | -- -- -- -- | $00:56 $10:196 $50:4 |
| 9 (after terminator) | 26-26 | $30 |  |  | y | y | $00 | $28 | 0F 30 10 11 / 0F 31 21 11 / 0F 22 13 03 / 0F 13 03 11 | 0F 0F 20 16 / 0F 0F 20 10 | -- -- -- -- | $00:140 $10:116 |

Sprite tiles $A0-$FF per room (bank:address of each 256-byte page $A0,$B0,...,$F0; forward path):

- room 0: $02:9800 $02:9900 $02:9D00 $02:9E00 unset $06:8700. [start: visual set only]
- room 1: $07:B300 $07:B400 $07:B700 $07:B800 $07:B900 $06:8700. [stream $1F: $07:B300 x32 -> $1A00, $07:B700 x48 -> $1C00, $06:8700 x16 -> $1F00]
- room 2: $07:AC00 $07:AF00 $07:B500 $07:B600 $05:A600 $06:8700. [stream $36: $07:AC00 x16 -> $1A00, $07:AF00 x16 -> $1B00, $05:A600 x16 -> $1E00, $07:B500 x32 -> $1C00]
- room 3: $07:AC00 $07:AF00 $07:B500 $07:B600 $00:8E00 $00:8F00. [stream $08: $00:8E00 x32 -> $1E00]
- room 4: $1C:8400 $07:AF00 $07:B500 $07:B600 $05:A600 $00:8F00. [stream $1E: $07:B500 x32 -> $1C00, $05:A600 x16 -> $1E00, $1C:8400 x16 -> $1A00]
- room 6: $07:BA00 $07:AF00 $02:9D00 $02:9E00 $07:BB00 $00:8F00. [stream $31: $02:9D00 x32 -> $1C00, $07:BA00 x16 -> $1A00, $07:BB00 x16 -> $1E00]
- room 7: $07:B300 $07:B400 $07:B700 $07:B800 $07:B900 $06:8700. [stream $1F: $07:B300 x32 -> $1A00, $07:B700 x48 -> $1C00, $06:8700 x16 -> $1F00]
- room 8: $07:B300 $07:B400 $07:B700 $07:B800 $07:B900 $06:8700. [stream $00: ]
- room 9: $01:BA00 $01:BB00 $01:BC00 $01:BD00 $01:BE00 $01:BF00. [stream $28: $00:8800 x16 -> $1800, $01:BA00 x96 -> $1A00]

### Object list

| idx | screen | x | y | code | type | sub | shape | hp | flags | name | room |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 1 | 48 | 132 | $2F | $3E | $64 | $CD | 4 | $D0 | Ball dispenser | 0 |
| 1 | 1 | 128 | 180 | $2E | $3E | $64 | $CD | 4 | $90 | Ball dispenser | 0 |
| 2 | 2 | 48 | 180 | $2E | $3E | $64 | $CD | 4 | $90 | Ball dispenser | 0 |
| 3 | 2 | 48 | 84 | $2E | $3E | $64 | $CD | 4 | $90 | Ball dispenser | 0 |
| 4 | 2 | 160 | 160 | $54 | $BD | $1C | $00 | 0 | $94 | Wave flyer generator | 0 |
| 5 | 3 | 24 | 180 | $2E | $3E | $64 | $CD | 4 | $90 | Ball dispenser | 0 |
| 6 | 3 | 32 | 160 | $54 | $BD | $1C | $00 | 0 | $94 | Wave flyer generator | 0 |
| 7 | 3 | 128 | 160 | $54 | $BD | $1C | $00 | 0 | $94 | Wave flyer generator | 0 |
| 8 | 4 | 16 | 160 | $54 | $BD | $1C | $00 | 0 | $94 | Wave flyer generator | 0 |
| 9 | 4 | 64 | 116 | $2E | $3E | $64 | $CD | 4 | $90 | Ball dispenser | 0 |
| 10 | 5 | 96 | 112 | $48 | $62 | $94 | $CD | 3 | $90 | Dodging thrower | 1 |
| 11 | 7 | 7 | 80 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 2 |
| 12 | 7 | 80 | 40 | $5C | $8E | $69 | $80 | 2 | $90 | Burrowing diver | 2 |
| 13 | 7 | 248 | 160 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 2 |
| 14 | 8 | 40 | 112 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 2 |
| 15 | 8 | 160 | 40 | $5C | $8E | $69 | $80 | 2 | $90 | Burrowing diver | 2 |
| 16 | 8 | 240 | 128 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 2 |
| 17 | 9 | 80 | 40 | $5C | $8E | $69 | $80 | 2 | $90 | Burrowing diver | 2 |
| 18 | 9 | 120 | 184 | $5A | $C1 | $1A | $00 | 28 | $90 | Placed item | 2 |
| 19 | 9 | 192 | 40 | $5C | $8E | $69 | $80 | 2 | $90 | Burrowing diver | 2 |
| 20 | 10 | 80 | 40 | $5C | $8E | $69 | $80 | 2 | $90 | Burrowing diver | 2 |
| 21 | 10 | 96 | 112 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 2 |
| 22 | 11 | 48 | 184 | $31 | $42 | $5A | $00 | 0 | $90 | Eddie (item giver) | 3 |
| 23 | 13 | 64 | 176 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 4 |
| 24 | 13 | 160 | 128 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 4 |
| 25 | 13 | 240 | 80 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 4 |
| 26 | 14 | 80 | 32 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 4 |
| 27 | 14 | 128 | 128 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 4 |
| 28 | 15 | 40 | 88 | $56 | $C1 | $1F | $00 | 28 | $90 | Placed item | 4 |
| 29 | 15 | 48 | 80 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 4 |
| 30 | 15 | 96 | 32 | $34 | $48 | $76 | $D5 | 4 | $90 | Shield walker | 4 |
| 31 | 15 | 112 | 40 | $5A | $C1 | $1A | $00 | 28 | $90 | Placed item | 4 |
| 32 | 17 | 16 | 132 | $46 | $69 | $72 | $D0 | 3 | $90 | Shielded about-face turret | 6 |
| 33 | 17 | 96 | 40 | $68 | $9C | $63 | $C0 | 2 | $94 | Hopping biter | 6 |
| 34 | 17 | 144 | 84 | $4B | $69 | $72 | $D0 | 3 | $D0 | Shielded about-face turret | 6 |
| 35 | 18 | 8 | 200 | $56 | $C1 | $1F | $00 | 28 | $90 | Placed item | 6 |
| 36 | 18 | 48 | 148 | $46 | $69 | $72 | $D0 | 3 | $90 | Shielded about-face turret | 6 |
| 37 | 18 | 80 | 100 | $4B | $69 | $72 | $D0 | 3 | $D0 | Shielded about-face turret | 6 |
| 38 | 18 | 208 | 40 | $68 | $9C | $63 | $C0 | 2 | $94 | Hopping biter | 6 |
| 39 | 18 | 224 | 104 | $68 | $9C | $63 | $C0 | 2 | $94 | Hopping biter | 6 |
| 40 | 19 | 144 | 68 | $4B | $69 | $72 | $D0 | 3 | $D0 | Shielded about-face turret | 6 |
| 41 | 19 | 176 | 40 | $68 | $9C | $63 | $C0 | 2 | $94 | Hopping biter | 6 |
| 42 | 20 | 48 | 120 | $68 | $9C | $63 | $C0 | 2 | $94 | Hopping biter | 6 |
| 43 | 20 | 192 | 40 | $68 | $9C | $63 | $C0 | 2 | $94 | Hopping biter | 6 |
| 44 | 21 | 0 | 0 | $D5 | cmd | | | | | BG row 0 <- 0F 30 10 16 (set 14) | 7 |
| 45 | 21 | 0 | 0 | $D6 | cmd | | | | | BG row 1 <- 36 26 16 (set 15) | 7 |
| 46 | 21 | 0 | 0 | $D7 | cmd | | | | | BG row 3 <- 13 03 16 (set 16) | 7 |
| 47 | 22 | 16 | 128 | $54 | $BD | $1C | $00 | 0 | $94 | Wave flyer generator | 7 |
| 48 | 22 | 144 | 64 | $54 | $BD | $1C | $00 | 0 | $94 | Wave flyer generator | 7 |
| 49 | 22 | 160 | 80 | $48 | $62 | $94 | $CD | 3 | $90 | Dodging thrower | 7 |
| 50 | 23 | 0 | 32 | $48 | $62 | $94 | $CD | 3 | $90 | Dodging thrower | 7 |
| 51 | 23 | 16 | 32 | $54 | $BD | $1C | $00 | 0 | $94 | Wave flyer generator | 7 |
| 52 | 23 | 96 | 80 | $48 | $62 | $94 | $CD | 3 | $90 | Dodging thrower | 7 |
| 53 | 23 | 160 | 112 | $48 | $62 | $94 | $CD | 3 | $90 | Dodging thrower | 7 |
| 54 | 23 | 240 | 160 | $54 | $BD | $1C | $00 | 0 | $94 | Wave flyer generator | 7 |
| 55 | 24 | 112 | 160 | $48 | $62 | $94 | $CD | 3 | $90 | Dodging thrower | 7 |
| 56 | 24 | 136 | 59 | $5B | $C1 | $1B | $00 | 28 | $D0 | Placed item | 7 |
| 57 | 24 | 152 | 59 | $5B | $C1 | $1B | $00 | 28 | $D0 | Placed item | 7 |
| 58 | 24 | 168 | 59 | $5B | $C1 | $1B | $00 | 28 | $D0 | Placed item | 7 |
| 59 | 24 | 184 | 59 | $5B | $C1 | $1B | $00 | 28 | $D0 | Placed item | 7 |
| 60 | 24 | 200 | 59 | $5B | $C1 | $1B | $00 | 28 | $D0 | Placed item | 7 |
| 61 | 24 | 216 | 59 | $5B | $C1 | $1B | $00 | 28 | $D0 | Placed item | 7 |
| 62 | 26 | 216 | 0 | $79 | $B8 | $00 | $00 | 0 | $90 | Robot Master intro shell | 9 |

## Enemy types

Weapon columns: B buster, Co/Je/Ma Rush Coil/Jet/Marine (buster shots fired with that weapon selected use its table), Ra Rain Flush (screen-wide while flush phase < $10), Wi Wire, Ba Balloon, Dv Dive Missile, Ri Ring Boomerang, Dr Drill Bomb, Du Dust Crusher, Ph Pharaoh Shot, Fl Flash Stopper (freeze or not; its shots use the buster table), Sk Skull Barrier (kill = dies and the barrier breaks). Charged buster = 3x and pierces if it kills.

### $01 Invisible solid block

- Stages [6]. AI bank $3A $8823, anim bank $0D. HP 0, contact damage 0. shape $33 (contact no, vulnerable no, index 51, contact range x<24 y<132, weapon range x<18+w y<122+w).
- Spawn flags $92 (renderable, world position (culled off-camera), platform type 2); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $00. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Type $01 with shape $33 and flags $92 (platform type 2), inert behaviour (bank $3B $8823 RTS). Placed next to the Dive mid-boss (screens 7 and $11) as an invisible solid platform.
- Anims (sub: frames x shown-frames (record ids)): none (invisible). CHR context: stage 6 screen 7 room 1.

### $10 Homing hazard (ground popper)

- Stages [5]. AI bank $3A $9000, anim bank $37. HP 2, contact damage 4. shape $C0 (contact yes, vulnerable yes, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $01. Buster hits: 2.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 3 Wi 1 Ba 0 Dv 3 Ri 3 Dr 3 Du 3 Ph 3 Fl freeze Sk 3.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3A $9000. Walks for a random time from $90A2 (24/48/64 frames); then becomes shape $C0 and spawns type $11 (sub $04) which rises 2 px/f. Chases the player re-aiming every 8 frames with the velocity tables $90AA-$90E9; sub 2 when heading up, 3 when down.
- Anims (sub: frames x shown-frames (record ids)): $01: 2 frames x4 ($01 $02); $02: 3 frames x4 ($05 $06 $07); $03: 3 frames x7 ($05 $06 $07). CHR context: stage 5 screen 7 room 1.
- Child $11 rising part (parent $10): spawn by $10, shape $CF, HP 1. HP None, contact 4, shape $CF (contact yes, vulnerable yes, index 15, contact range x<11 y<15, weapon range x<5+w y<5+w). Weapons: B 1 Co 1 Je 1 Ma 1 Ra 1 Wi 1 Ba 0 Dv 1 Ri 1 Dr 1 Du 1 Ph 1 Fl freeze Sk 1. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3A $90EA: rises 2 px/f. Anims: $04: 2 frames x4 ($03 $04).

### $1A Aiming turret (wall cannon)

- Stages [4]. AI bank $3A $97E3, anim bank $37. HP 5, contact damage 4. shape $D0 (contact yes, vulnerable yes, index 16, contact range x<24 y<24, weapon range x<18+w y<14+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $40. Buster hits: 5.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 5 Wi 1 Ba 0 Dv 3 Ri 1 Dr 1 Du 1 Ph 3 Fl freeze Sk 1.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Fixed turret, bank $3A $97E3. Every 8 frames (L_9899) it takes the 16-direction angle to the player (entity_track_player); straight up/down are replaced by aim slots 1/$0F (up) or 7/9 (down) by facing. Pose sub = $98DD[aim] ($3A-$46 in steps of 2). Idle: 60-frame timer (ent_var5 = $3C); when it runs out, LFSR ($E4+$E6) & 3 == 0 fires, else idle again; the 3rd idle in a row forces a volley. Volley size = $98D5[(rnd + $E5) & 7] = 3,3,2,1,3,3,2,3 shots, 60-frame wind-up, then one shot every 30 frames ($1E). Each shot: type $1B, sub $18, shape $8F, velocity by aim from $98ED/$98F1 (sub) and $9901/$9905 (px) = 2.00 px/f along the axis, diagonals (1.76,0.76)/(1.41,1.41)/(0.76,1.76) [table pairs 00/C2/6A/DB with px 0/0/1/1/2]; muzzle offset index $9915[aim] for entity_spawn_offset. On each shot the turret shows pose+1 (INC sub: recoil) and holds it 16 frames.
- Anims (sub: frames x shown-frames (record ids)): $40: 2 frames x5 ($92 $93); $3A: 2 frames x5 ($86 $87); $3B: 2 frames x5 ($88 $89); $3C: 2 frames x5 ($8A $8B); $3D: 2 frames x5 ($8C $8D); $3E: 2 frames x5 ($8E $8F); $3F: 2 frames x5 ($90 $91); $41: 2 frames x5 ($94 $95); $42: 2 frames x5 ($96 $97); $43: 2 frames x5 ($98 $99); $44: 2 frames x5 ($9A $9B); $45: 2 frames x5 ($9C $9D); $46: 2 frames x5 ($9E $9F); $47: 2 frames x5 ($A0 $A1). CHR context: stage 4 screen 0 room 0.
- Child $1B turret shot (parent $1A): spawn entity_spawn_offset at the muzzle ($9915[aim]); shape $8F set by the parent. HP None, contact 2, shape $8F (contact yes, vulnerable no, index 15, contact range x<11 y<15, weapon range x<5+w y<5+w). Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl freeze Sk kill. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3A $9925: entity_facing_dispatch + entity_vert_dispatch_raw = straight line at the parent-given velocity, no terrain. Despawns off-screen. Anims: $18: 1 frames x9 ($41).

### $20 Self-drawing tile bridge (variant 0)

- Stages [4]. AI bank $3D $A000, anim bank $37. HP 0, contact damage 0. shape $01 (contact no, vulnerable no, index 1, contact range x<16 y<19, weapon range x<10+w y<9+w).
- Spawn flags $B8 (renderable, behind BG, world position (culled off-camera), wide range (may live on another screen within 48 px)); initial x speed 01.99 (spawn table velocity index 4 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $29. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3D $A000 (one routine for $20-$23; the type selects the row config: variant = type-$20, config base by screen from $A257, record = base + variant*8 at $A26B). Invisible head that walks a row of breakable bridge metatiles ($09/$8C): sub $4B = retracting. While moving it erases one 16 px block at a time (sets the block's bit in $0680 so fixed $D599 returns passable, and draws metatile 0), at its spawn X speed (codes 08-0B: 01.99 px/f, codes 0C-0E: 02.00 px/f; 4 px/f while off-screen), then walks back restoring them (art $09/$8C), and repeats. Activates when the player stands on/overlaps it from above. While active it is a solid platform (flags bits 0-1). Despawn exemption: types $20-$23 stay alive up to 2 screens away while ent_dir != 0 (fixed $DBA0). Stage 4 skips the player crush ("spike") check (bank $3A $8075) because of these blocks.
- Anims (sub: frames x shown-frames (record ids)): $29: 3 frames x5 ($58 $59 $5A); $2A: 1 frames x9 ($5B); $4B: 1 frames x9 ($B3). CHR context: stage 4 screen 0 room 0.

### $21 Self-drawing tile bridge (variant 1)

- Stages [4]. AI bank $3D $A000, anim bank $37. HP 0, contact damage 0. shape $01 (contact no, vulnerable no, index 1, contact range x<16 y<19, weapon range x<10+w y<9+w).
- Spawn flags $B8 (renderable, behind BG, world position (culled off-camera), wide range (may live on another screen within 48 px)); initial x speed 01.99 (spawn table velocity index 4 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $29. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3D $A000 (one routine for $20-$23; the type selects the row config: variant = type-$20, config base by screen from $A257, record = base + variant*8 at $A26B). Invisible head that walks a row of breakable bridge metatiles ($09/$8C): sub $4B = retracting. While moving it erases one 16 px block at a time (sets the block's bit in $0680 so fixed $D599 returns passable, and draws metatile 0), at its spawn X speed (codes 08-0B: 01.99 px/f, codes 0C-0E: 02.00 px/f; 4 px/f while off-screen), then walks back restoring them (art $09/$8C), and repeats. Activates when the player stands on/overlaps it from above. While active it is a solid platform (flags bits 0-1). Despawn exemption: types $20-$23 stay alive up to 2 screens away while ent_dir != 0 (fixed $DBA0). Stage 4 skips the player crush ("spike") check (bank $3A $8075) because of these blocks.
- Anims (sub: frames x shown-frames (record ids)): $29: 3 frames x5 ($58 $59 $5A); $2A: 1 frames x9 ($5B); $4B: 1 frames x9 ($B3). CHR context: stage 4 screen 1 room 0.

### $22 Self-drawing tile bridge (variant 2)

- Stages [4]. AI bank $3D $A000, anim bank $37. HP 0, contact damage 0. shape $01 (contact no, vulnerable no, index 1, contact range x<16 y<19, weapon range x<10+w y<9+w).
- Spawn flags $B8 (renderable, behind BG, world position (culled off-camera), wide range (may live on another screen within 48 px)); initial x speed 01.99 (spawn table velocity index 4 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $29. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3D $A000 (one routine for $20-$23; the type selects the row config: variant = type-$20, config base by screen from $A257, record = base + variant*8 at $A26B). Invisible head that walks a row of breakable bridge metatiles ($09/$8C): sub $4B = retracting. While moving it erases one 16 px block at a time (sets the block's bit in $0680 so fixed $D599 returns passable, and draws metatile 0), at its spawn X speed (codes 08-0B: 01.99 px/f, codes 0C-0E: 02.00 px/f; 4 px/f while off-screen), then walks back restoring them (art $09/$8C), and repeats. Activates when the player stands on/overlaps it from above. While active it is a solid platform (flags bits 0-1). Despawn exemption: types $20-$23 stay alive up to 2 screens away while ent_dir != 0 (fixed $DBA0). Stage 4 skips the player crush ("spike") check (bank $3A $8075) because of these blocks.
- Anims (sub: frames x shown-frames (record ids)): $29: 3 frames x5 ($58 $59 $5A); $2A: 1 frames x9 ($5B); $4B: 1 frames x9 ($B3). CHR context: stage 4 screen 2 room 1.

### $23 Self-drawing tile bridge (variant 3)

- Stages [4]. AI bank $3D $A000, anim bank $37. HP 0, contact damage 0. shape $01 (contact no, vulnerable no, index 1, contact range x<16 y<19, weapon range x<10+w y<9+w).
- Spawn flags $B8 (renderable, behind BG, world position (culled off-camera), wide range (may live on another screen within 48 px)); initial x speed 01.99 (spawn table velocity index 4 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $29. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3D $A000 (one routine for $20-$23; the type selects the row config: variant = type-$20, config base by screen from $A257, record = base + variant*8 at $A26B). Invisible head that walks a row of breakable bridge metatiles ($09/$8C): sub $4B = retracting. While moving it erases one 16 px block at a time (sets the block's bit in $0680 so fixed $D599 returns passable, and draws metatile 0), at its spawn X speed (codes 08-0B: 01.99 px/f, codes 0C-0E: 02.00 px/f; 4 px/f while off-screen), then walks back restoring them (art $09/$8C), and repeats. Activates when the player stands on/overlaps it from above. While active it is a solid platform (flags bits 0-1). Despawn exemption: types $20-$23 stay alive up to 2 screens away while ent_dir != 0 (fixed $DBA0). Stage 4 skips the player crush ("spike") check (bank $3A $8075) because of these blocks.
- Anims (sub: frames x shown-frames (record ids)): $29: 3 frames x5 ($58 $59 $5A); $2A: 1 frames x9 ($5B); $4B: 1 frames x9 ($B3). CHR context: stage 4 screen 3 room 2.

### $24 Pillar mid-boss (Ring, split-screen)

- Stages [4]. AI bank $3D $A33B, anim bank $37. HP 16, contact damage 4. shape $D8 (contact yes, vulnerable yes, index 24, contact range x<56 y<44, weapon range x<50+w y<34+w).
- Spawn flags $94 (renderable, world position (culled off-camera), inert (no anim/contact until cleared)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $0C. Buster hits: 16.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 3 Wi 1 Ba 0 Dv 2 Ri 1 Dr 1 Du 1 Ph 2 Fl no_freeze Sk 1.
- Death: transforms into type $4B.
- Behaviour: Bank $3D $A33B. Placed with sub $0C at y 220 with $80 (sub $0D) and five $26 segments (x 184, y 117/133/149/165/181) on screens 5 and $0B. Intro: freezes the player (state 9, L_A5C5) and redraws screen $1A into the BG; game mode 1 IRQ split with the split line at boss y-36. Rises 0.5 px/f to y $44; drop form sub $5B then falls with gravity to y $44; landing palette $A59D (0F 20 22 13) and wakes slot $16; bobs, then the fight starts (player unfrozen, L_A5CE). Main pattern ($A416): at anim phases 6 and 8 it spits a type $25 minion if fewer than 2 are out. Damage goes to the pillar segments (slots $11-$15): per-weapon damage from $A5B5 (buster 1, rain 0, wire 1, balloon 0, dive 2, ring 1, drill 1, dust 1, pharaoh 2, flash 1, skull 1) +1 for a charged shot; 2 damage breaks one segment (sub $17 breaking anim); a broken segment recycles: the boss drops 16 px and the pillar rises back 1 px/f after 120 frames. Boss HP $10 (spawn table). See the code for the full state list.
- Anims (sub: frames x shown-frames (record ids)): $0C: 10 frames x17 ($17 $17 $17 $17 $17 $26 $27 $27 $27 $27); $5B: 4 frames x3 ($D8 $D9 $DA $DA); $17: 6 frames x3 ($40 $3F $3E $3D $3C $3C). CHR context: stage 4 screen 5 room 4.
- Child $25 pillar minion (parent $24): spawn $A46D: shape $CE, enemy HP 1, life timer $0140 (320 frames), angle $0C (left), dir left, xvel 02.00. HP None, contact 2, shape $CE (contact yes, vulnerable yes, index 14, contact range x<12 y<16, weapon range x<6+w y<6+w). Weapons: B 1 Co 1 Je 1 Ma 1 Ra 1 Wi 1 Ba 0 Dv 1 Ri 1 Dr 1 Du 1 Ph 1 Fl freeze Sk 1. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3D $A55B. Deleted when culled off-screen. While the 16-bit life timer runs, every 8th frame re-aims (entity_track_player, 16 directions) with entity_set_dir_velocity set 0 and pose sub $A5A5[angle] ($0E-$12); after the timer it keeps its last vector. Moves raw (no terrain). Anims: $0E: 2 frames x5 ($1C $1D); $0F: 2 frames x5 ($1E $1F); $10: 2 frames x5 ($20 $21); $11: 2 frames x5 ($22 $23); $12: 2 frames x5 ($24 $25).
- Child $26 pillar segment (parent $24): spawn spawn list (code $1A, flags $92 = platform type 2, shape 0). HP None, contact 0, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Inert RTS behaviour (bank $3A $8824); driven by the $24 boss (sub $17 = breaking, sub 0 = whole). Solid platform via flags bits 0-1 = 2. Anims: none (invisible).
- Child $80 pillar effect (sub $0D) (parent $24): spawn spawn list code $19 (flags $94). HP None, contact 0, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Generic effect type $80 with an inert behaviour (bank $3B $8823 = RTS); only animates. Anims: $0D: 11 frames x9 ($18 $18 $18 $18 $18 $18 $18 $18 $18 $18 $19).

### $30 Swarm hive

- Stages [4]. AI bank $3A $9B07, anim bank $37. HP 9, contact damage 8. shape $93 (contact yes, vulnerable no, index 19, contact range x<24 y<36, weapon range x<18+w y<26+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $52. Buster hits: None.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 4 Wi 1 Ba 0 Dv 3 Ri 3 Dr 3 Du 1 Ph 3 Fl freeze Sk 1.
- Death: transforms into type $3A.
- Behaviour: Bank $3A $9B07. After 121 frames opens (sub $53) and spawns the type $31 swarm core (sub $54), then goes inert. (numbers from the disassembly routine header; the code was not re-traced line by line)
- Anims (sub: frames x shown-frames (record ids)): $52: 22 frames x9 ($C5 $C6 $C8 $C6 $C9 $C6 $C8 $C6 $C9 $C6 $C8 $C6 $C5 $C7 $C5 $C6 $C5 $C7 $C5 $C6 $C5 $C7); $53: 23 frames x5 ($CB $CC $CC $CB $CC $CC $CC $CC $CC $CC $CC $CC $CC $CC $CC $CC $CC $CC $CC $CC $CB $CC $CC). CHR context: stage 4 screen 10 room 6.
- Child $31 swarm core (parent $30): spawn by the hive. HP None, contact 8, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3A $9B56. At anim frame 4: phase 0 launches six type $32 swarm bits (sub $55) in a fan (tables $9C0F-$9C32) with a random flight duration, then sleeps (PC $9C0E) until the returning swarm wakes it; phase 1 closes the hive back up and retires. (numbers from the disassembly routine header; the code was not re-traced line by line) Anims: $54: 2 frames x5 ($CA $CA).
- Child $32 swarm bit (parent $30): spawn by the core, fan vectors $9C0F-$9C32. HP None, contact 4, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl freeze Sk 0. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3A $9C33. Flies out for its duration, reverses all axes (dir EOR $0F) and flies back for the same duration, then despawns and wakes the core into its phase-1 hive-closing routine. (numbers from the disassembly routine header; the code was not re-traced line by line) Anims: $55: 2 frames x9 ($CD $CD).

### $3E Ball dispenser

- Stages [7]. AI bank $3B $A0DC, anim bank $37. HP 4, contact damage 6. shape $CD (contact yes, vulnerable yes, index 13, contact range x<20 y<24, weapon range x<14+w y<14+w).
- Spawn flags $D0 (renderable, hflip (faces right), world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $64. Buster hits: 4.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 4 Wi 1 Ba 0 Dv 2 Ri 2 Dr 2 Du 2 Ph 2 Fl freeze Sk 2.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $A0DC. Random delay from $A185; active only when |player dy| < 32; max 3 balls out. Releases type $3F (sub $65).
- Anims (sub: frames x shown-frames (record ids)): $64: 3 frames x7 ($7D $7E $49). CHR context: stage 7 screen 1 room 0.
- Child $3F accelerating bouncer (parent $3E): spawn by $3E, shape $CE, HP 1, velocity 01.6A diagonal down. HP None, contact 1, shape $CE (contact yes, vulnerable yes, index 14, contact range x<12 y<16, weapon range x<6+w y<6+w). Weapons: B 1 Co 1 Je 1 Ma 1 Ra 1 Wi 1 Ba 0 Dv 1 Ri 1 Dr 1 Du 1 Ph 1 Fl freeze Sk 1. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3B $A18D: bounces on probes $16/$20 (sub $66 bounce flash), +0.4 px/f per bounce up to 5. Anims: $65: 1 frames x9 ($4A); $66: 2 frames x9 ($F3 $F3).

### $42 Eddie (item giver)

- Stages [4, 5, 6, 7]. AI bank $3B $A2B9, anim bank $37. HP 0, contact damage 0. shape $00 (contact no, vulnerable no, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $5A. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $A2B9. Walks toward the player with probe $22; within 32 px stops and rears up (sub $59). At anim phase 4 tosses a type $44 item (xvel 1, yvel 4, sub picked at random from $A3B5: $1A/$1C/$1E/$1F); after 80 frames sprouts wings (sub $6D) and flies up (sub $58) accelerating 0.25 px/f².
- Anims (sub: frames x shown-frames (record ids)): $5A: 3 frames x5 ($D2 $D3 $D4); $59: 8 frames x3 ($D3 $D6 $D6 $D7 $D7 $D7 $D7 $D7); $58: 11 frames x9 ($D3 $D3 $D3 $D3 $D3 $D3 $D3 $D3 $D3 $D3 $D5); $6D: 5 frames x3 ($FC $FA $FB $FA $FA). CHR context: stage 4 screen 25 room 14.
- Child $44 tossed item (parent $42): spawn by Eddie, xvel 01.00 yvel 04.00. HP None, contact 0, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 4 Du 0 Ph 0 Fl no_freeze Sk 0. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3B $A3D5: arcs forward with gravity (shared fall tail L_BC4A), stops dead on a wall, lands, then is collected like a $C1 item (L_BBDE handlers). Anims: $1A: 2 frames x7 ($A2 $A3); $1C: 2 frames x7 ($A6 $A7); $1E: 1 frames x9 ($AA); $1F: 2 frames x9 ($AB $AC).

### $46 Hopping decoy

- Stages [5, 6]. AI bank $3B $B9F4, anim bank $0B. HP 14, contact damage 7. shape $D3 (contact yes, vulnerable yes, index 19, contact range x<24 y<36, weapon range x<18+w y<26+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $1F. Buster hits: 14.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 4 Wi 1 Ba 0 Dv 2 Ri 2 Dr 4 Du 2 Ph 2 Fl freeze Sk 1.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $B9F4. Every 31 frames a coin flip aims a hop by X-distance class ($BA83 thresholds -> $BA86-$BA91 velocities: X sub/px, Y sub/px); after its hop anim it settles (sub $1F), drifts, and pops to sub $20 when the player touches it (probe $32). (numbers from the disassembly routine header; the code was not re-traced line by line)
- Anims (sub: frames x shown-frames (record ids)): $1F: 2 frames x9 ($65 $62); $20: 3 frames x5 ($64 $63 $63). CHR context: stage 5 screen 7 room 1.

### $48 Shield walker

- Stages [5, 7]. AI bank $3B $A3FD, anim bank $37. HP 4, contact damage 4. shape $D5 (contact yes, vulnerable yes, index 21, contact range x<16 y<28, weapon range x<10+w y<18+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 02.00 (spawn table velocity index 3 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $76. Buster hits: 4.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 4 Wi 1 Ba 0 Dv 2 Ri 2 Dr 4 Du 2 Ph 2 Fl freeze Sk 4.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $A3FD. Walks 64-frame legs (probe $14, speed from spawn: 02.00 px/f), turn anim sub $77. Front shield (L_A436): shots from the front deflect, shots from behind damage.
- Anims (sub: frames x shown-frames (record ids)): $76: 2 frames x3 ($0D $0E); $77: 7 frames x5 ($0D $0F $10 $11 $12 $13 $13). CHR context: stage 5 screen 1 room 0.

### $52 Drifting split-screen mid-boss (Dive)

- Stages [6]. AI bank $3D $AAAF, anim bank $37. HP 14, contact damage 6. shape $D8 (contact yes, vulnerable yes, index 24, contact range x<56 y<44, weapon range x<50+w y<34+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $5B. Buster hits: 14.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 1 Wi 1 Ba 0 Dv 1 Ri 1 Dr 1 Du 1 Ph 1 Fl freeze Sk 1.
- Death: transforms into type $90.
- Behaviour: Bank $3D $AAAF. Falls to y $6F, wakes slots $14-$16, palette $ACFD; game mode 2 IRQ split at y-45. Drifts 0.125 px/f reversing every 128 frames. Attack cooldown 60 frames; LFSR 1-in-4 picks the big attack, forced after 5 shots. Small attack: type $53 homing shot (sub $8A). Big attack: type $54 riser (sub $8D), cooldown 255 frames. HP $0E.
- Anims (sub: frames x shown-frames (record ids)): $5B: 4 frames x3 ($D8 $D9 $DA $DA); $80: 9 frames x9 ($4B $4B $4B $4B $4B $4B $4B $4B $28). CHR context: stage 6 screen 7 room 1.
- Child $53 steering homing shot (parent $52): spawn by $52. HP None, contact 4, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl freeze Sk kill. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3D $AC29: 4 px/f, steers every 5 frames over leftward headings (speed index 8); contact only. Anims: $8A: 2 frames x3 ($42 $43).
- Child $54 rain-column riser (parent $52): spawn by $52; muzzle effect type $80 sub $82. HP None, contact 2, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl freeze Sk kill. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3D $AC6A: rises 4 px/f; on leaving the top it becomes four columns at x $14/$3C/$64/$8C (sub $8E falling form), inert for 10 frames, then falls 1 px/f. Anims: $8D: 1 frames x9 ($48); $8E: 2 frames x9 ($49 $4A).
- Child $80 mid-boss parts (subs $7F/$81/$83) (parent $52): spawn spawn list codes $37/$39/$3A (flags $94). HP None, contact 0, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Effect type $80, inert behaviour; drawn parts of the boss arena. Anims: $7F: 2 frames x5 ($26 $27); $81: 4 frames x13 ($29 $2A $2B $2A); $83: 1 frames x9 ($25); $82: 3 frames x6 ($2C $2D $2E).

### $56 Pop-up spread fish

- Stages [5]. AI bank $3B $A558, anim bank $37. HP 1, contact damage 3. shape $A0 (contact yes, vulnerable no, index 32, contact range x<16 y<17, weapon range x<10+w y<7+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 00.CC (spawn table velocity index 1 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $86. Buster hits: None.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 1 Wi 1 Ba 0 Dv 1 Ri 1 Dr 1 Du 1 Ph 1 Fl freeze Sk 1.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B ($50/$56/$5C shared code). Hidden (sub $86, shape $A0 = contact only) until the player is within 64 px; rises 3 px per anim step (sub $88/$89 out), fires the shared 3-way type $51 spread (shape $8F; 01.80 straight, 01.0F up, 01.0F down). $56 then swims away (sub $87) at 0.8 px/f rising 3.17 or 4 px/f. Then sinks back (sub $8F) and stays hidden 64 frames.
- Anims (sub: frames x shown-frames (record ids)): $86: 5 frames x5 ($34 $35 $36 $37 $38); $87: 5 frames x5 ($37 $39 $3A $3B $37); $88: 4 frames x3 ($3C $3D $3E $3F); $89: 3 frames x7 ($40 $38 $41); $8F: 4 frames x5 ($38 $37 $35 $34). CHR context: stage 5 screen 1 room 0.
- Child $51 spread shot (parent $56): spawn L_A5FE, shape $8F. HP None, contact 2, shape $8F (contact yes, vulnerable no, index 15, contact range x<11 y<15, weapon range x<5+w y<5+w). Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3B $A6CD: flies on its vector (raw). Anims: $18: 1 frames x9 ($41).

### $5C Pop-up triple shooter

- Stages [5]. AI bank $3B $A558, anim bank $37. HP 3, contact damage 3. shape $A0 (contact yes, vulnerable no, index 32, contact range x<16 y<17, weapon range x<10+w y<7+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $86. Buster hits: None.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 1 Wi 1 Ba 0 Dv 1 Ri 1 Dr 1 Du 1 Ph 1 Fl freeze Sk 1.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B ($50/$56/$5C shared code). Hidden (sub $86, shape $A0 = contact only) until the player is within 64 px; rises 3 px per anim step (sub $88/$89 out), fires the shared 3-way type $51 spread (shape $8F; 01.80 straight, 01.0F up, 01.0F down). $5C fires 3 single-shot volleys 40 frames apart. Then sinks back (sub $8F) and stays hidden 64 frames.
- Anims (sub: frames x shown-frames (record ids)): $86: 5 frames x5 ($34 $35 $36 $37 $38); $87: 5 frames x5 ($37 $39 $3A $3B $37); $88: 4 frames x3 ($3C $3D $3E $3F); $89: 3 frames x7 ($40 $38 $41); $8F: 4 frames x5 ($38 $37 $35 $34). CHR context: stage 5 screen 19 room 5.
- Child $51 spread shot (parent $5C): spawn L_A5FE, shape $8F. HP None, contact 2, shape $8F (contact yes, vulnerable no, index 15, contact range x<11 y<15, weapon range x<5+w y<5+w). Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3B $A6CD: flies on its vector (raw). Anims: $18: 1 frames x9 ($41).

### $5E Scrolling layer driver (Dust)

- Stages [5]. AI bank $3D $AEA3, anim bank $37. HP 0, contact damage 0. shape $00 (contact no, vulnerable no, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $00. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3D $AEA3. Invisible. Redraws screen $18 as the moving layer, game mode 4, IRQ split at $C0; drifts 0.5 px/f reversing every 128 frames; drives scroll_y / $013E (water_line_y = layer top).
- Anims (sub: frames x shown-frames (record ids)): none (invisible). CHR context: stage 5 screen 12 room 3.

### $5F Ceiling smasher

- Stages [6]. AI bank $3B $A952, anim bank $37. HP 2, contact damage 4. shape $C0 (contact yes, vulnerable yes, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $84. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $A952. Remembers its spawn y (ent_hp). Waits until the player is within 64 px horizontally, then drops at 02.00 px/f (dir down) with entity_vert_dispatch probe $1F; on hitting the floor it reverses (dir up) at 01.00 px/f and rises until back at the remembered y, clamps and re-arms.
- Anims (sub: frames x shown-frames (record ids)): $84: 4 frames x9 ($2F $30 $31 $30). CHR context: stage 6 screen 3 room 0.

### $62 Dodging thrower

- Stages [7]. AI bank $3B $AACC, anim bank $37. HP 3, contact damage 4. shape $CD (contact yes, vulnerable yes, index 13, contact range x<20 y<24, weapon range x<14+w y<14+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $94. Buster hits: 3.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 0 Wi 1 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 1 Fl freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $AACC. HP pinned at 3 every frame (regenerates). Ducks (sub $95, untouchable) the moment a shot comes near (weapon_fire_check), then rises (sub $94). Otherwise every 64 frames lobs a type $63 arcing shot (sub $96) whose velocity scales with player range ($ABB6 thresholds, $ABBB velocity tables). (numbers from the disassembly routine header; the code was not re-traced line by line)
- Anims (sub: frames x shown-frames (record ids)): $94: 9 frames x4 ($5A $5A $5B $5B $5C $5D $5C $5C $5C); $95: 12 frames x7 ($5E $5F $60 $61 $62 $63 $64 $64 $65 $64 $65 $65). CHR context: stage 7 screen 5 room 1.
- Child $63 lobbed shot (parent $62): spawn by $62. HP None, contact 2, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl freeze Sk kill. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3B $ABCF: entity_facing_dispatch + entity_process_y_vel (gravity, no terrain). Anims: $96: 4 frames x3 ($66 $68 $67 $69).

### $64 Slow homing drifter

- Stages [4]. AI bank $3B $ABD5, anim bank $37. HP 1, contact damage 4. shape $C0 (contact yes, vulnerable yes, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $97. Buster hits: 1.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 1 Wi 1 Ba 0 Dv 1 Ri 1 Dr 1 Du 1 Ph 1 Fl freeze Sk 1.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $ABD5. Frame counter in ent_hp; every 8th frame re-aims with entity_track_player (16 directions); velocity from the quarter-sine tables $AC01 (X sub), $AC05 (Y sub), $AC15/$AC19 (px, all 0) = 0, 0.25, 0.35, 0.43, 0.5 px/f per axis; max 0.5 px/f. Moves raw (entity_facing_dispatch + entity_vert_dispatch_raw), passes through walls.
- Anims (sub: frames x shown-frames (record ids)): $97: 4 frames x7 ($72 $73 $74 $75). CHR context: stage 4 screen 2 room 1.

### $65 Leaping fish

- Stages [6]. AI bank $3B $A729, anim bank $37. HP 1, contact damage 3. shape $A0 (contact yes, vulnerable no, index 32, contact range x<16 y<17, weapon range x<10+w y<7+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $7C. Buster hits: None.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 1 Wi 1 Ba 0 Dv 1 Ri 1 Dr 1 Du 1 Ph 1 Fl freeze Sk 1.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $A729. Emits type $66 bubbles (L_A8F1, intervals $A93D = 120/40 frames alternating). Idle (sub $7C) until the player is within 64 px, then shape $D1, lifts 8 px and leaps: yvel 02.95 up, xvel random from $A8E9/$A8ED [(00.00),(00.CC),(00.00),(00.00)], faces the player, sub $7D. Underwater physics L_A870: gravity $15 while moving, clamps to water_line_y ($013E, not on stage $0C), restores gravity $40. The leap routine ($A762) counts ent_hp down and fires the 3-way $51 spread (L_A5FE) when it reaches 0, unless 6 type-$51 shots are already out (slots 8-$17): 12 frames after the first leap, 32 frames after later ones. When its y velocity goes negative (falling, + = up): if the probe reports solid ($10 & $10) it switches to the splash-down routine $A7E5 (x speed 0, sub $9F); otherwise to the underwater cruise $A805 (anim reset, ent_hp = 12). Cruise: drifts forward with probe $2E; at the surface flag (var1 < 0) it only cruises; otherwise ent_hp counts down and at 0 (L_A8A5) sets 32 frames and a coin flip ((E6+E7)&1 == 0) starts a new leap; on hitting terrain it ducks 8 px (sub $9F). Diving form: after the dive anim (phase 3) sets shape $A0 and a 64-frame settle timer, then restarts at $A729 as sub $7C.
- Anims (sub: frames x shown-frames (record ids)): $7C: 4 frames x11 ($6A $6B $6C $6C); $7D: 4 frames x11 ($6D $6E $6F $6F); $9F: 4 frames x11 ($6C $6B $6A $6A). CHR context: stage 6 screen 3 room 0.
- Child $66 bubble (parent $65): spawn L_A8F1: shape 0 (harmless), offset $42/$43 by facing, yvel 01.00 up. HP None, contact 0, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3B $A93F: rises 1 px/f (entity_move_up probe $23); deleted when it leaves water ($10 != $60) or the screen. Anims: $7E: 2 frames x6 ($70 $71).
- Child $51 spread shot (parent $65): spawn L_A5FE (shared with $56/$5C). HP None, contact 2, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3B $A6CD: straight flight on its vector. Anims: $18: 1 frames x9 ($41).

### $69 Shielded about-face turret

- Stages [7]. AI bank $3B $AC95, anim bank $37. HP 3, contact damage 6. shape $D0 (contact yes, vulnerable yes, index 16, contact range x<24 y<24, weapon range x<18+w y<14+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $72. Buster hits: 3.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 1 Wi 1 Ba 0 Dv 1 Ri 1 Dr 1 Du 1 Ph 2 Fl freeze Sk 1.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $AC95. Uses the $48 front shield (L_A436). When the player slips behind it, plays an about-face cycle ($ACD9, sub $73) that fires a type $6A lobbed shot (sub $18, velocity by range $AD5E) mid-turn, then guards the other way (sub $72). (numbers from the disassembly routine header; the code was not re-traced line by line)
- Anims (sub: frames x shown-frames (record ids)): $72: 2 frames x6 ($92 $93); $73: 10 frames x6 ($94 $A8 $92 $93 $94 $A8 $92 $93 $A9 $AA). CHR context: stage 7 screen 17 room 6.
- Child $6A lobbed shot (parent $69): spawn by $69. HP None, contact 2, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl freeze Sk kill. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3B $AD6A: entity_facing_dispatch + entity_process_y_vel. Anims: $18: 1 frames x9 ($41).

### $6B Scrolling layer driver (Dive, A)

- Stages [6]. AI bank $3D $AF2B, anim bank $37. HP 0, contact damage 0. shape $00 (contact no, vulnerable no, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $00. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3D $AF2B (shared with $6C). Invisible. Redraws screen $1E as the moving water layer, game mode 5, IRQ split $78, drifts reversing every 144 frames, +16 bias; writes water_line_y ($013E).
- Anims (sub: frames x shown-frames (record ids)): none (invisible). CHR context: stage 6 screen 14 room 6.

### $6C Scrolling layer driver (Dive, B)

- Stages [6]. AI bank $3D $AF2B, anim bank $37. HP 0, contact damage 0. shape $00 (contact no, vulnerable no, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $00. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Same code as $6B (bank $3D $AF2B).
- Anims (sub: frames x shown-frames (record ids)): none (invisible). CHR context: stage 6 screen 18 room 8.

### $70 Water leaper

- Stages [6]. AI bank $3B $AE4F, anim bank $37. HP 1, contact damage 4. shape $C0 (contact yes, vulnerable yes, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 02.00 (spawn table velocity index 3 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $98. Buster hits: 1.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 1 Wi 1 Ba 0 Dv 1 Ri 1 Dr 0 Du 1 Ph 1 Fl freeze Sk 1.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $AE4F. Patrols underwater (sub $98) with entity_horiz_dispatch, turning on walls; when the player is within 64 px it leaps (sub $99, 6.3 px/f up), spawning splash effects (type $80 sub $A4) whenever its tile band changes ($60 = water), falls back to its start depth, swims to a wall, and repeats. (numbers from the disassembly routine header; the code was not re-traced line by line)
- Anims (sub: frames x shown-frames (record ids)): $98: 26 frames x5 ($76 $77 $76 $77 $76 $77 $76 $77 $76 $77 $76 $77 $76 $77 $76 $77 $76 $77 $76 $77 $76 $77 $76 $77 $78 $79); $99: 2 frames x5 ($7A $7B). CHR context: stage 6 screen 1 room 0.

### $73 Pillar assembler

- Stages [5]. AI bank $3D $AFB7, anim bank $37. HP 0, contact damage 0. shape $00 (contact no, vulnerable no, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $94 (renderable, world position (culled off-camera), inert (no anim/contact until cleared)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $00. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3D $AFB7. Invisible (flags $94). Counts 60 frames, then launches four type $74 pieces (subs $A5-$A8) from y $E8 at 2 px/f upward, one every 21 frames ($B144 hold delay), each stopping at spawn y + $B13C[i]; then deactivates.
- Anims (sub: frames x shown-frames (record ids)): none (invisible). CHR context: stage 5 screen 7 room 1.
- Child $74 pillar piece (parent $73): spawn by $73. HP None, contact 4, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3D $B033. Rises to its stop height; the top piece becomes the solid core (sub $A9, shape $14) for 600 frames, then breaks apart (sub $AA). Anims: $A5: 1 frames x9 ($9B); $A6: 1 frames x9 ($9C); $A7: 1 frames x9 ($9D); $A8: 1 frames x9 ($9E); $A9: 13 frames x3 ($9F $9F $A0 $A0 $A1 $A1 $A2 $A2 $A3 $A4 $A5 $A2 $A2); $AA: 3 frames x5 ($A2 $9F $9F).

### $8E Burrowing diver

- Stages [7]. AI bank $3B $AFEC, anim bank $0F. HP 2, contact damage 3. shape $80 (contact yes, vulnerable no, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $69. Buster hits: None.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 2 Wi 1 Ba 0 Dv 1 Ri 2 Dr 2 Du 1 Ph 2 Fl freeze Sk 1.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $AFEC. Hides (sub $69, contact only) for a random 60/180 frames, emerges (sub $6A, shape $C0), dives at the player along a quarter-sine 16-dir vector ($B0B1) for 121 frames (sub $6B), then sinks home and burrows again (sub $6C). (numbers from the disassembly routine header; the code was not re-traced line by line)
- Anims (sub: frames x shown-frames (record ids)): $69: 1 frames x9 ($D6); $6A: 3 frames x6 ($D5 $D4 $D4); $6B: 4 frames x6 ($D1 $D2 $D3 $D2); $6C: 3 frames x6 ($D4 $D5 $D6). CHR context: stage 7 screen 7 room 2.

### $91 Water skimmer

- Stages [6]. AI bank $3B $B0D9, anim bank $0F. HP 2, contact damage 6. shape $E0 (contact yes, vulnerable yes, index 32, contact range x<16 y<17, weapon range x<10+w y<7+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $66. Buster hits: 2.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 2 Wi 1 Ba 0 Dv 1 Ri 1 Dr 1 Du 1 Ph 2 Fl freeze Sk 1.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $B0D9. Flies for 48 frames, then dives toward the player; clamps to 8 px below the $013E water line and skims (sub $66); after 48 more frames it levels out (class 4). Velocities and forms via L_B152 (tables $B168-$B197). (numbers from the disassembly routine header; the code was not re-traced line by line)
- Anims (sub: frames x shown-frames (record ids)): $66: 1 frames x9 ($C5). CHR context: stage 6 screen 15 room 6.

### $9C Hopping biter

- Stages [7]. AI bank $3B $B2A3, anim bank $0D. HP 2, contact damage 4. shape $C0 (contact yes, vulnerable yes, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $94 (renderable, world position (culled off-camera), inert (no anim/contact until cleared)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $63. Buster hits: 2.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 2 Wi 1 Ba 0 Dv 1 Ri 2 Dr 2 Du 1 Ph 2 Fl freeze Sk 1.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $B2A3. Spawns inert (flags $94). Sleeps until the player is within 64 px, then clears the inert bit, stops vertical motion and goes to stalk ($B2C5): bite/turn delay; when it expires faces the player and hops ($B2F7). Hop: hitbox by anim phase from $B376 (C0,C0,C0,C0,F9,F9,C0,C0); on sub-frame 4 of odd phases it moves 4 px in its facing; turns at ledges (floor probe) and at walls (probe base $B36E by phase: 0E,0E,24,24,36,36,24,24 + facing). When touching the player (probe $06) it bites: sub $61, 20-frame recovery.
- Anims (sub: frames x shown-frames (record ids)): $63: 1 frames x9 ($C8); $61: 8 frames x5 ($9A $9B $9C $9D $9E $9F $9C $9D). CHR context: stage 7 screen 17 room 6.

### $A1 Charging walker

- Stages [4]. AI bank $3B $B37E, anim bank $0F. HP 3, contact damage 4. shape $CD (contact yes, vulnerable yes, index 13, contact range x<20 y<24, weapon range x<14+w y<14+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $67. Buster hits: 3.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 3 Wi 1 Ba 0 Dv 1 Ri 1 Dr 1 Du 1 Ph 1 Fl freeze Sk 1.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $B37E. Paces at 1 px/f; when the player is within 48 px it winds up and makes two 32-frame dashes at 2 px/f (sub $68 charging) with a 30-frame turnback between them, then calms back down (sub $67). (numbers from the disassembly routine header; the code was not re-traced line by line)
- Anims (sub: frames x shown-frames (record ids)): $67: 8 frames x5 ($C6 $C7 $C8 $C9 $CA $CB $CA $CB); $68: 5 frames x5 ($CC $CD $CE $CF $D0). CHR context: stage 4 screen 13 room 8.

### $A7 Two-attack gunner

- Stages [5]. AI bank $3B $B430, anim bank $0F. HP 12, contact damage 6. shape $EE (contact yes, vulnerable yes, index 46, contact range x<28 y<44, weapon range x<22+w y<34+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $60. Buster hits: 12.
- Weapons: B 1 Co 1 Je 1 Ma 1 Ra 4 Wi 1 Ba 0 Dv 1 Ri 3 Dr 3 Du 2 Ph 2 Fl freeze Sk 1.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $B430. Alternates two attacks (never the same one three times: streak counters, LFSR pick otherwise, table $B57B). A ($B476): throws type $A9 bombs (sub $63) falling 4 px/f whose X speed = player distance / flight time (div16) so they land on the player. B ($B50B): straight type $A8 shots (sub $08) at 4 px/f. Rests 60 frames between modes. (numbers from the disassembly routine header; the code was not re-traced line by line)
- Anims (sub: frames x shown-frames (record ids)): $60: 2 frames x9 ($BB $BC). CHR context: stage 5 screen 18 room 4.
- Child $A9 lobbed bomb (parent $A7): spawn attack A. HP None, contact 2, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3B $B592. Anims: $63: 1 frames x9 ($C2).
- Child $A8 straight shot (parent $A7): spawn attack B. HP None, contact 2, hitbox: set by code. Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3B $B58F. Anims: $08: 1 frames x9 ($14).

### $B4 Leaf dropper

- Stages [5]. AI bank $3B $B622, anim bank $0D. HP 0, contact damage 0. shape $00 (contact no, vulnerable no, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $94 (renderable, world position (culled off-camera), inert (no anim/contact until cleared)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $00. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $B622. Invisible (flags $94). Frozen while the Flash Stopper runs ($013C/$013D). While the player is within 32 px (entity_x_dist_px), drops a type $B2 leaf (sub $9E) every 120 frames.
- Anims (sub: frames x shown-frames (record ids)): none (invisible). CHR context: stage 5 screen 1 room 0.
- Child $B2 falling leaf (parent $B4): spawn at the dropper. HP None, contact 3, hitbox: set by code. Weapons: B 1 Co 1 Je 1 Ma 1 Ra 0 Wi 1 Ba 0 Dv 0 Ri 1 Dr 1 Du 1 Ph 1 Fl freeze Sk kill. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3B $B66C. Falls straight for a random duration ($B6DD), then flutters down in an 11-frame zigzag ($B6E1 direction cycle) until it lands. (numbers from the disassembly routine header; the code was not re-traced line by line) Anims: $9E: 3 frames x2 ($3F $40 $41).

### $B6 Floating proximity bomb

- Stages [6]. AI bank $3B $B6E5, anim bank $0D. HP 0, contact damage 6. shape $C0 (contact yes, vulnerable yes, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $A7. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $B6E5. Bobs vertically at 00.40 px/f (64-frame reversals with 30-frame pauses); when the player stays within 64 px a coin flip lights the fuse (sub $A8, 64 frames) and it detonates into the type $83 multi-explosion (bank $3A $9F85: sound $28, 9 stages of type $80 sub $62 blasts at offsets $9FDF, two per wave, 2 frames apart). HP 0 in the spawn table. (numbers from the disassembly routine header; the code was not re-traced line by line)
- Anims (sub: frames x shown-frames (record ids)): $A7: 1 frames x9 ($66); $A8: 2 frames x5 ($66 $67). CHR context: stage 6 screen 19 room 8.

### $B7 Floor skater

- Stages [4, 6]. AI bank $3B $B780, anim bank $0D. HP 3, contact damage 2. shape $C0 (contact yes, vulnerable yes, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $A9. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 1 Wi 0 Ba 0 Dv 1 Ri 3 Dr 1 Du 2 Ph 1 Fl freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $B780. Every frame: xvel 00.C0 (0.75 px/f); if |player dy| < 8 (entity_y_dist_abs) xvel 02.00. Checks the floor ahead ($45/$46 probe tile, solid bit $10) and turns at ledges; walks with entity_horiz_dispatch probe $18 and turns on walls (dir EOR 3). Contact probe $0E (entity_player_collide). Sprite never flips (flags bit6 cleared every frame).
- Anims (sub: frames x shown-frames (record ids)): $A9: 2 frames x3 ($6D $6E). CHR context: stage 4 screen 6 room 5.

### $B8 Robot Master intro shell

- Stages [4, 5, 6, 7]. AI bank $35 $A7F9, anim bank $0F. HP 0, contact damage 0. shape $00 (contact no, vulnerable no, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $00. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $35 $A7F9. Becomes the stage's Robot Master: $75 Ring, $79 Dust, $7C Dive, $71 Skull (table $A8BC). Covered by MM4_BOSSES.md (R3).
- Anims (sub: frames x shown-frames (record ids)): none (invisible). CHR context: stage 4 screen 24 room 12.

### $BD Wave flyer generator

- Stages [7]. AI bank $3B $B8C4, anim bank $0B. HP 0, contact damage 0. shape $00 (contact no, vulnerable no, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $94 (renderable, world position (culled off-camera), inert (no anim/contact until cleared)); initial x speed 04.00 (spawn table velocity index 6 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $1C. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $B8C4. Invisible (flags $94). Frozen while the Flash Stopper runs. 16-bit countdown (ent_hp:var5); at expiry reloads $022C (556 frames) and spawns type $BE: shape $D1, HP 1, sub $1C, at the player's y, x = camera+248 moving up-left ($BD; odd type) or camera+8 moving up-right ($CE). Velocity 00.80/00.80. The first countdown starts from the spawn table HP (0) and var5, so the first flyer comes almost at once.
- Anims (sub: frames x shown-frames (record ids)): none (invisible). CHR context: stage 7 screen 2 room 0.
- Child $BE wave flyer (parent $BD): spawn by $BD. HP None, contact 4, hitbox: set by code. Weapons: B 1 Co 1 Je 1 Ma 1 Ra 1 Wi 1 Ba 0 Dv 1 Ri 1 Dr 1 Du 1 Ph 1 Fl freeze Sk 1. Death: type $9D explosion (sub $19, sound $27) + drop roll. Behaviour: Bank $3B $B94E: flies raw; every 30 frames the vertical part of dir cycles through $B973 (up, down, down, up) = a zigzag wave at 0.5 px/f per axis. Anims: $1C: 8 frames x13 ($59 $5A $5B $5C $5D $5E $5F $60).

### $C1 Placed item

- Stages [4, 5, 7]. AI bank $3B $BC4A, anim bank $37. HP 28, contact damage 0. shape $00 (contact no, vulnerable no, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $1A. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B: entry $BC7A (seeded PC $BC4A): falls with probe $18 until it lands, then waits at L_BC4A for entity_same_screen overlap. On pickup: entity_timer_bitmask marks the spawn index in the $0100 bitmap (never respawns until game over), deactivates, and runs the item handler by sub: $1A big energy (10 units), $1B small energy (2), $1C big weapon (10), $1D small weapon (2), $1E 1-UP, $1F E-tank. Refill = 1 unit per 3 frames with sound $29; 1-UP/E-tank sound $1F (cap 9). Subs >= $51 are weapon/adaptor items (see $C2).
- Anims (sub: frames x shown-frames (record ids)): $1A: 2 frames x7 ($A2 $A3); $1B: 2 frames x7 ($A4 $A5); $1F: 2 frames x9 ($AB $AC). CHR context: stage 4 screen 7 room 5.

### $C2 Wire adaptor item

- Stages [6]. AI bank $3B $BC44, anim bank $0D. HP 0, contact damage 0. shape $00 (contact no, vulnerable no, index 0, contact range x<16 y<20, weapon range x<10+w y<10+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $51. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3B $BC44: same as $C1 but not collectable while riding Rush Marine (player state 4) and does not set the respawn bit. Sub >= $51: weapon meter $64+sub = $9C (owned + full), sound $3A, ceremony_timer $FF, player state $11 (weapon-get ceremony). Sub $51 -> meter $B5 = Wire. See MM4_WEAPONS.md (R4).
- Anims (sub: frames x shown-frames (record ids)): $51: 2 frames x7 ($EB $EC). CHR context: stage 6 screen 29 room 14.

### $CF Layer rider

- Stages [6]. AI bank $3D $AFA6, anim bank $0D. HP 0, contact damage 28. shape $93 (contact yes, vulnerable no, index 19, contact range x<24 y<36, weapon range x<18+w y<26+w).
- Spawn flags $90 (renderable, world position (culled off-camera)); initial x speed 01.00 (spawn table velocity index 0 ($84DF/$84E6), applied in the facing direction (entity_set_facing toward the player)); spawn sub $00. Buster hits: None.
- Weapons: B 0 Co 0 Je 0 Ma 0 Ra 0 Wi 0 Ba 0 Dv 0 Ri 0 Dr 0 Du 0 Ph 0 Fl no_freeze Sk 0.
- Death: type $9D explosion (sub $19, sound $27) + drop roll.
- Behaviour: Bank $3D $AFA6: y = water_line_y ($013E) + 8 every frame; x stays at its spawn x (the disassembly labels $AFA6/$AFB0 are one routine off: $AFA6 adds 8, $AFB0 = type $6F copies $013E). Shape $93 = contact damage while not vulnerable: an invisible hazard line riding the moving layer.
- Anims (sub: frames x shown-frames (record ids)): none (invisible). CHR context: stage 6 screen 19 room 8.

## Shared

- **death_explosion**: type $9D (sub $19, sound $27) unless bank $3A $84E3[type] gives a transform type
- **drops**: type $9D behaviour bank $3B $BB6C at anim phase 4 (not during a boss: $0132 bit7): roll = LFSR mix mod 50; roll<2: sub $1C big weapon energy; <3: $1E 1-UP; <8: $1B small energy; <10: $1A big energy; <14: $1D small weapon energy; else nothing (72%). Item waits 255 frames, blinks the last 60. Thresholds $BC8D, subs $BC92, shapes $BC97, probes $BC9C.
- **items**: subs: $1A big energy (10), $1B small energy (2), $1C big weapon (10), $1D small weapon (2), $1E 1-UP, $1F E-tank. Amounts $BCA1, handlers $BCA6/$BCAC (bank $3B). Refill sound $29 per unit every 3 frames; 1-UP/E-tank sound $1F.
- **sounds**: enemy hit $26 (bank $3A L_830F), deflect $2B, death $27, multi-explosion $28, weapon get $3A, boss door $2C
- **killed_flags**: Only collected items ($C1 via entity_timer_bitmask $FC9E) set their spawn index bit in $0100-$011F; enemies respawn whenever their entry re-enters the spawn window. The bitmap is cleared only on game over (fixed L_C846 from $C822).

## Unknowns and uncertain points

- Skull Man: section 4 ($A3, screens 12-15) and the warp at screen 12 (flags $80 = going up). In vertical sections the code (L_CC4F) moves screen by screen without consulting $B540, and L_CB1B drops bits 7-6 when a section is entered from the left, so which path reaches 13-15 versus the warp depends on how section 4 is entered; not traced.
- Section descriptor bit 5 inside a vertical section (configs $A0/$A1/$A3/$A4): read here as 'arrives vertically, continues horizontally'; only the bit tests in fixed_game_loop were read (L_C5C4, L_CB11, L_CB1B, L_CC4F), not a full trace.
- Collision $50 (boss shutter) was not traced.
- What sets $3E (Ring position override, fixed $D5E6) was not found.
- CHR state per room assumes the forward path; entering a room backwards re-applies only that room's stream on top of whatever is loaded.
- Several behaviours ($30-$32, $46, $62, $69, $70, $8E, $91, $A1, $A7, $B2, $B6) are described from the disassembly routine headers; the speeds and tables they cite were not re-traced byte by byte.
- Type names follow the disassembly; the sprites show e.g. $56/$5C/$65 as helmeted Met-like enemies and $70 as a fish.
- Timings were not checked in an emulator.

## Rev 0 / Rev 1

The disassembly targets Rev 0. Every table used here was read from the Rev 1 ROM. A byte comparison of all banks found only two differences: bank $2C $B74A (Flash Stopper table entry for type $4A: Rev 0 $FF, Rev 1 $00; no type in stages 4-7) and the fixed-bank bytes $FFF0-$FFF1. 22,143 instructions in banks $35, $38, $39, $3A, $3B, $3C, $3D and the fixed bank were also compared opcode by opcode: no differences. No table moved.
