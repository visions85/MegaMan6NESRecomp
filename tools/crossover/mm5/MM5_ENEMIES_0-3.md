# MM5 enemies and stages 0-3 (Gravity, Wave, Stone, Gyro) + shared engine rules

Worker R1. Companion JSON: `mm5_stage0-3.json` (same keys as `mm4/mm4_stage0-3.json`). Stages 4-7: R2 (`MM5_ENEMIES_4-7.md`), bosses: R3 (`MM5_BOSSES.md`), weapons/items/sound: R4 (`MM5_WEAPONS.md`, `MM5_MUSIC.md`).

**Stage order** = MM5 stage id = stage bank: 0 Gravity Man, 1 Wave Man, 2 Stone Man, 3 Gyro Man (this file); 4 Star, 5 Charge, 6 Napalm, 7 Crystal. Checked: fixed $D4C2[stage] = stage id; the stage bank is $26 mapped at $A000 (fixed D364); music fixed $D4D2[stage].

**Offsets**: file offsets INCLUDE the 16-byte iNES header (as the MM4 files and R4): PRG bank n, CPU addr A -> `0x10 + n*0x2000 + (A & $1FFF)`; fixed $C000-$FFFF (banks $1E/$1F) -> `0x3C010 + (A-$C000)`; CHR-ROM 1 KB bank b -> `0x40010 + b*0x400`. Addresses are `BB:AAAA` (bank:CPU address) or "fixed AAAA". ROM: Mega Man 5 (USA), MMC3, 256 KB PRG + 256 KB CHR-ROM. Not checked in an emulator.

Sources: own disassembly of banks $00, $01, $17, $1B, $1C, $1D and the fixed bank (the lsmmega disassembly leaves them mostly as raw .bin); lsmmega `constants/tsa.asm`, `audio/track_pointers.asm`; MM4 annotated disassembly to match routines; MM6 notes (`enemies/MM6_OBJECT_NOTES.md`, `portraits/MM6_INTRO_NOTES.md`) for the MM6 comparison.

## 0. Summary for the implementers

- MM5 runs the MM4 engine, not MM6's. Entity RAM, the per-slot PC AI loop, the stage data layout, the spawner, the shape (hitbox) tables, the damage path and the helpers are MM4's with shifted addresses (see mm4_to_mm5_address_map). MM6 shares only the lower layers with MM5: the MMC3 CHR register shadows $EA-$EF, the anim data format at $8000-$87FF of the anim bank (different headers), the NMI/IRQ split idea and the sound request queue. MM6 objects (stride $17 at $03A0, coroutines, class/hitbox ids) are a different design: no MM5 enemy AI runs unchanged in MM6.
- **The stage converter is `mm6_crossover4.c` with an address map** (section 1.13): same metatile / block / layout / room / warp / spawn-list formats as MM4, new addresses; BG CHR comes from CHR-ROM banks (R0/R1) instead of CHR-RAM uploads; per-room palette records replace MM4 palette sets.
- **Enemy AIs**: no MM5 enemy shares code with MM6 (MM6 objects are coroutines with a different RAM layout). Several are MM4-like (noted per type); the MM4 C ports in `mm6_enemies4_*.c` are the closest models.
- **Sprite frames**: MM5's anim tables have the same pointer layout as MM6's ($8600/$8700 framesets, $8000-$8300 records with the bit7 alt table, $8400/$8500 coords as [dy, dx]); only the frameset header and the record's leading CHR-bank byte differ (1.10). Tiles are CHR-ROM: `frames.sequence[].sprites[].tile` is the file offset.
- **JSON keys that differ from MM4**: `mm5_anim` replaces `mm4_anim` in frames.sequence (sequence entries also carry `anim_id` (int) and `frame_index`, which gen_enemy_data.py already reads); `mm5_id` replaces `mm4_id`; weapon_damage keys are R4's weapon names; per room: `a968`, `back_allowed`, `palette_record`, `bg_chr` (R0/R1), `bg_chr_anim`; per stage: `boss_door_data`, `initial_bg_chr`, `collision_metatile_quadrant_counts`.

## 1. Engine rules (shared with stages 4-7)

Each rule says how it compares with MM4 and MM6. "MM4 identical" = same algorithm and data layout, different addresses.

### 1.2 Bank windows

MMC3 R6 ($8000) / R7 ($A000) shadows $F5 / $F6; FF43 applies them; FF3D maps A at $8000 and A+1 at $A000 (anim banks). Stage bank = stage id at $A000 (fixed D364). Player code bank $1B, object AI loop bank $1C, both at $8000; per-type AI bank at $A000 (1C:$86C3). MM6: same R6/R7 shadow idea, MM6 maps the AI bank pair with CBC0. Different addresses.

### 1.3 Coordinates

x = screen:px:sub, y = px:sub with y screen ($0390; 0 = play screen). Positions are the object centre the sprite offsets are relative to. Same as MM4. MM6: same idea, arrays at $046F/$0486/$049D and $04B4/$04CB/$04E2.

### 1.4 Y sign

yvel + = UP for the gravity move E7B7, E9B7 (gravity) and the raw y move E968; EA86 (raw vertical) uses the magnitude with dir bit2/bit3. MM4 identical (F0F8, F434). MM6: + = DOWN ($05DF/$05F6) - invert when porting.

### 1.5 Gravity

fixed E9B7: yvel -= $A1 per frame, clamp F9.00 (7 px/f down). $A1 = $40 (0.25 px/f^2, fixed DDED), $15 under water (1C:9B19 sets it for the player in water tiles). Reverse gravity E9E1: yvel += $A1, clamp +7.00 (Gravity stage flipped player, flipping enemies). Spawned enemies start with yvel FF.00 (EA1E). MM4 identical ($99 there). MM6: gravity ECA4, + = down; MM6 has no reverse gravity for the player.

### 1.6 AI dispatch

bank 1C $8000 loop over slots $01..$17: for a nonzero type, map the type's AI bank at $A000 (1C:$86C3[type]), and JMP to the slot's PC ($0588/$05A0); the first frame the PC comes from 1C:$88C3/$8993[type] (types $00-$CF). The AI returns with RTS to $805B. Same as MM4 (3A:8000 loop). MM6: coroutines (3F:E41C), different.

### 1.7 Spawn and despawn

Spawner 1B:$988A every frame: two cursors over the stage list (sorted by screen, x) like MM4. An entry is processed at 1B:990A: codes >= $C0 are stage commands (stages[].commands); others spawn at 1B:9995: skipped if its index is alive in slots $08-$17 or its bit in the $0100 bitmap is set (mask fixed $F2B2[index&7], byte index>>3). Only collected items set that bit (fixed F297, R2); enemies always respawn; free slot F15F; then tables by code: 1B:$9A42 flags, $9AD2 type, $9B62 shape, $9BF2 sub-type (EA98 = set anim), $9C82 hp, $9D12 velocity index -> xvel 1B:$9DA2 (sub) / $9DAA (px). EC16 faces the player (dir 1 if the player is right of it, 2 if left), EC30 sets hflip unless flags bit7, EA1E yvel FF.00. Despawn: fixed DFC3/E057, an object whose position leaves the camera window is deleted (48 px margin with flags bit3); exempt types $4A, $4B, $78, $AB, $BA. Deleting sets $0438 = $FF, so the entry respawns when it re-enters the window. MM4: identical structure (bank38 $8000, $817F.. tables, fixed $DB72). MM6: different list format ([FF][page..][FF][x..]..) and coroutine init (3A:81A7/81F0).

### 1.8 Room transitions, scroll, mirroring

$29 = room | flags (bit5 h-scroll, bit6 down, bit7 up), $2A extra screens, $2B screen in room, $F9 camera screen, $FC scroll x. Going right past the last screen: fixed CB5F; going left/back: CC49, only if $A968[room] bit6. Vertical: CD10/CD74 when the player y >= $E8 (down) or < $08 (up; only while climbing, state 3, or $37 set). With gravity flipped ($AF) the up/down rule is inverted (CD33). Player x clamped to $10-$F0. Special room hooks: fixed $D0CC/$D0DC/$D0EC (Gyro room $29 -> LCF5D). Same scheme as MM4 (sections $B530). MM6: room configs via the scroll object $80, different.

Stage start (fixed D3CF-D3E3): FFB7(1) for an h-scroll start room, FFB7(0) otherwise (MMC3 $A000 mirroring; polarity of FFB7's argument uncertain). Gyro's lift sets FFB7(0) during the shaft.

### 1.9 Boss doors

Entering a room with $A968 bit7 closes the door behind (fixed D16B, close data $D2B1+5*stage, PPU address + metatiles); reaching the boss door opens it (fixed D0FC, data $D231+8*stage, sound $25). $D301[stage] = screen on which closing is skipped. Same as MM4 ($B530 bit4 + fixed tables). MM6: doors are objects, different.

### 1.10 Animation format

Anim bank = fixed $E33B[type] ($12/$14/$16), mapped by FF3D at $8000/$A000. Descriptor ptr $8600/$8700[sub]: byte0 = last phase | bit7 (use $8100/$8300 record tables), byte1 = duration (each phase shows duration+1 frames), then one frame id per phase; frame id 0 = despawn (fixed E140). Record ptr $8000/$8200[id] (alt $8100/$8300): [CHR 1 KB bank][count-1][position set] then count x [tile, attr]. Positions ptr $8400/$8500[set]: count x [dy, dx] signed. Flags bit5 (hflip): dx' = -8-dx and attr ^= $40; bit6 (vflip): dy' = -8-dy, attr ^= $80; bit4: attr |= $20 (behind). Stun blink: fixed E0F0 (some boss types flash the palette, E208). MM6 (MM6_INTRO_NOTES 3): SAME pointer tables ($8600/$8700, $8000-$8300 with the same bit7 alt, $8400/$8500 coords as [dy, dx]); differences: MM6 framesets are [sprite id, duration] pairs, MM6 records have no CHR-bank byte ([count-1][coord id]). So MM5 frames convert to MM6 framesets nearly 1:1 once the CHR bank byte is dropped and the tiles are placed in MM6 CHR-RAM.

Sprite CHR is chosen per object per frame (fixed DF5E/E08F/E165): $EC, $EE, $EF reset to $FF each frame (if $74 != 0, $EE = $28 for Gyro's parallax). For each drawn object the first tile of its record selects slot tile>>6: 0 -> R2 ($EC, PPU $1000), 1 -> R3 ($ED, $1400; the weapon page, fixed per weapon: 01:$85F1[cursor], record bank ignored), 2 -> R4 ($EE, $1800), 3 -> R5 ($EF, $1C00). An unassigned slot takes record byte 0; a slot already holding a different bank = the object is not drawn this frame. After all objects: if R5 is still unassigned it becomes R4+1 (fixed DFB8). Tile file offset = 0x40010 + bank*0x400 + (tile & $3F)*16. MM6: CHR-RAM, enemy tiles uploaded into $A0-$FF per page (different; the crossover must upload MM5 tiles).

BG CHR = R0 ($EA, PPU $0000, 2 KB) and R1 ($EB, $0800, 2 KB). Stage start: stage $A980/$A981; then stage commands (bg_chr, bg_chr_anim); Gravity's main-loop R0 animation. MM6 also keeps $EA-$EF as the MMC3 R0-R5 shadows (same RAM; MM6 is CHR-RAM for sprites but the register shadow and NMI write-out are the same idea).

### 1.11 Palettes and palette animation

BG palette $0620-$062F (copied to the PPU buffer $0600), sprites $0630-$063F ($0610). Stage start: BG = stage $A988, sprites = fixed $D4B2 with row 0 colours 1-3 = 01:$854B + 4*weapon (Mega Man). $0600-$061F is the faded working copy.

fixed DB6C: 4 slots $05F0 (bit7 active, program = value & $7F), phase $05F4, tick $05F8. desc base y = $DD01[p]: $DD21+y last index, $DD22+y delay; colour id = $DD23+y+index; index incremented before use; id 0 stops the slot. Colours $DC26 + 3*id -> BG row (slot) colours 1-3. MM4 uses the same 4-slot scheme (bank20 $B800). MM6: palette sets via C9EF (different).

fixed DB97: one program $05D0 (bit7 active). y = $DDB3[p]: $DDBB+y last index, $DDBC+y delay, $DDBD+y target register (0 = R0 $EA, 1 = R1 $EB, ...), banks $DDBE+y+index.

spawn codes >= $C0 (1B:990A): y = code & $3F, x = 1B:$9DB2[y]. x bit7 -> BG CHR anim program x. x >= $10 -> R0/R1 = 1B:$9E56[x]/$9E57[x] (stops the CHR anim). Else a = 1B:$9DE2[y]: bit7 -> pal-anim slot x = program a; else BG row x/4 colours 1-3 = 1B:$9E13..$9E15[4a], that slot's pal anim stops, and $9E12[4a]: bit7 -> backdrop colour (BG and sprite colour 0) = value & $3F; nonzero positive e -> R0/R1 = $9E56[e]/$9E57[e]. MM4 had codes >= $C0 for palette commands with a different table set.

### 1.12 Checkpoints, start, camera, IRQ, sound

bank 17 $9169 + 6*stage: 2 x [screen, room, value for $68]; on death the stage restarts at the later checkpoint whose screen <= $69 (furthest screen reached). The use of the third byte ($68) was not found (uncertain).

stage start: room 0, screen 0 (or the checkpoint room/screen); player xvel init 1.4C (fixed D3AD), music fixed $D4D2[stage]. The teleport-in landing x/y is set by the player state code (1B:8045/$8069 state table) and was not traced (uncertain).

fixed C9DD each frame after the player code; $FC/$F9 scroll; $69 = max screen reached (checkpoints).

NMI writes the MMC3 IRQ from zirq_index ($99) and line ($9B): index 2 = Gyro lift strip, 4 = Wave/Charge horizontal bands, 5 = BG-drawn bosses (Wave mid-boss $44). MM6 has the same handler-chain idea (MM6_OBJECT_NOTES 10, $0677/$0672) at different addresses; the mod's split layer can host these.

sound/music request: EC5B (music) / EC5D (sound) into the queue at $DC (R4: MM5_MUSIC.md). Ids follow audio/track_pointers.asm.

### Entity RAM (identical to MM4; MM6 differs)

24 slots ($00-$17), parallel arrays of stride $18 (identical to MM4). MM6: 23 slots of stride $17 at $03A0 (different). slot 0 player; 1-3 player shots (types >= $70; only these hit enemies, fixed EFF8); 4-7 effects/helpers (5 = hurt effect); enemies, items and enemy shots $08-$17 (free slot F15F/F16F searches $08..$17).

| array | meaning |
|---|---|
| `$0300` | type (0 free) |
| `$0318/$0330/$0348` | x sub / px / screen |
| `$0360/$0378/$0390` | y sub / px / screen (0 = on the play screen) |
| `$03A8/$03C0` | xvel sub / px (magnitude; direction from $0420) |
| `$03D8/$03F0` | yvel sub / px, signed, + = UP |
| `$0408` | shape (bit7 contact, bit6 shootable, bits0-5 size index) |
| `$0420` | dir: bit0 right, bit1 left, bit2 down, bit3 up |
| `$0438` | spawn list index ($FF none) |
| `$0450` | hp |
| `$0468-$04F8` | 7 AI vars |
| `$0510` | spawn code |
| `$0528` | flags: bit7 on screen this frame, bit6 vflip, bit5 hflip, bit4 behind BG, bit3 wide despawn, bit2 inert, bit1 solid platform, bit0 one-way platform |
| `$0540` | anim phase (bit7 = hold) |
| `$0558` | anim sub-type |
| `$0570` | anim tick |
| `$0588/$05A0` | behaviour PC lo/hi |
| `$05B8` | stun / hit-flash timer (bit7 kept) |

Spawn velocity table (1B:$9DA2/$9DAA by index 0-7): 1.000, 0.797, 1.199, 2.000, 1.500, 0.500, 4.000, 3.000 px/f.

### Shapes, contact and weapon ranges

shape byte $0408: bit7 contact with the player, bit6 shootable, bits0-5 size index s. Contact (fixed EF87): |dx| < $F0F1[s] and |dy| < $F0B1[s] (dy limit 7 smaller while the player slides). Weapon (fixed EFF8): |dx| < $F0F1[s] - $F145[w] and |dy| < $F0B1[s] - $F131[w], w = weapon size index $5B (buster 0: 5/10). types[].contact_range = [dx, dy] limits, weapon_range = buster limits, hitbox = 2*weapon_range. MM4 identical (shape tables at fixed $F7xx). MM6: hitbox ids $059A with half sizes 3F:F7DC/F845 and |d| <= wA+wB (different).

### Damage, invulnerability, tink

1C:809D: map damage bank = weapon $32 (Beat $0C uses bank 0 while $10 != 1), table $A800+type. Water Wave (1) / Star Crash (9) with table bit7: target deleted outright. Buster (0): table nonzero -> damage 1, or 3 with a full charge ($5B >= $0E); zero -> tink. Other weapons: damage = value & $7F, zero -> tink. Invulnerability: no damage while $05B8 & $7F != 0; a hit sets $05B8 = 8 (boss slot $56 while $2F bit7: $30), sound $2A. Shot after a hit: Gravity Hold (7) and Charge Kick (8) never consumed; Beat ($79) returns (1C:8218); full charge passes through if the target had < 4 hp; otherwise the shot is deleted (type $72 Napalm becomes $C2 explosion). MM4 3A:8097 has the same structure. MM6: inbox byte $056C, class table, different.

Tink: shot -> type $46, dir ^ 3 | 8 (back and up), xvel 4.00, yvel 4.00, sound $1E; full charge sub $A9 -> $A8. Not deflected: Water (1), Gravity (7), Charge (8), Napalm (4) except vs type $72. (1C:8113-815E)

### Death and drops

hp reaches 0: if 1C:$87C3[type] nonzero, the slot becomes that type in place (hp kept, shape 0, 1C:822C); else delete self, sound $2B, slot becomes type $B8 sub $42 (explosion), yvel FF.00, flags 0. Gravity Hold kill: type $C6 + (anim bank - $12)/2 (1C:8257). MM6: type $17 explosion, different code.

Drop roll: r = $E7 mod 50 at explosion anim phase 4 unless $2F bit7; first match scanning i=4..0 of r<thr. Table: 0-1 (2/50) -> $76 large weapon energy (10); 2 (1/50) -> $78 1-UP; 3-7 (5/50) -> $75 small health (2); 8-9 (2/50) -> $74 large health (10); 10-13 (4/50) -> $77 small weapon energy (2); 14-49 (36/50) -> - none. Source 1D:$AE59 (fork D). MM6 drops: 30:8212 weights, different.

Pickups: amount 1D:$AEB8[sub], sound $AEC7[sub]. $72 E-tank ($BD+1, cap $89, snd $24); $73 M-tank ($BE, placed $73 deleted unless $BE==$80); $74 HP+10, $75 HP+2 (player $B0); $76 wpn+10, $77 wpn+2 (current weapon $B0+$32, none for buster); $78 1-UP ($BF cap 9, snd $24); $79-$80 Beat letters M,E,G,A,M,A,N,V -> bits $F239[sub] in $6D, all 8 -> $BC=$9C. Refill: +1/unit, snd $26, 3-frame wait, game frozen ($95).

Contact damage to the player: 1C:82C3 per frame: skip if player invulnerable (L83FC: $B0 sub/table bit7) or $17&$40. hp ($B0&$1F) -= 1C:$85C3[type]; <=0 -> death L8332 (music $F0, sound $1D, state 7, $0468=$2C, 16 orbs type $03 sub $19); else hurt: state $30=6, knockback, player sub $11 (or $21 from state 4), effect slot5 sub $12, sound $1C. MM6: class nibble of $0583 + 60-frame $A2 invincibility (different).

### RNG

$E6=$E6+$E7+$00+C-$9D; $E7=$E6+$01-$E5+$92 (NMI frame counter). Only used here for drop roll (1D:$AE59). Zero-page $E4-$E7 like MM4, but the MM5 update (fixed, per frame) is the add/sub mix above, not MM4's LFSR; MM6's random byte is $DF (different).

### Helpers (fixed bank)

| addr | what |
|---|---|
| EA1E | yvel = FF.00 |
| EA29 | yvel = 01.00 |
| EA34 | child yvel FF.C0 |
| EA3F | terrain-checked horizontal move by dir |
| EA52 | terrain-checked vertical move (E747 down / E780 up) |
| EA65 | raw horizontal move by dir, sets hflip (MM4 F413) |
| EA86 | raw vertical move by dir (MM4 F434) |
| EA98 | set anim sub-type (MM4 F446) |
| EAA4 | spawn child at parent (MM4 F452) |
| EAE9 | set sub of slot Y |
| EAF5 | spawn child at offset index ($EB62 dx / $EBBC dy) |
| EC16 | face player (MM4 F4DC) |
| EC30 | dir -> hflip |
| EC4A | turn round |
| EC76 | |dy| to player (MM4 F6D7) |
| EC94 | |dx| to player (MM4 F6E6) |
| ECC2 | 16-way angle to player (0 up, 4 right, 8 down, 12 left; $ED2B) |
| F470 | velocity from angle Y and speed row A ($F49E/$F4EE, dir $ED4B) |
| E7B7 | gravity + floor move (MM4 F0F8) |
| E968 | raw y move then gravity |
| E9B7 | gravity |
| E9E1 | reverse gravity |
| F15F/F16F | free slot $08..$17 |
| F2C4 | delete self |
| F2FE | delete slot Y |
| FF22 | wait a frame |
| EF87 | player overlap test |
| EFF8 | player-shot overlap test |
| EC5B/EC5D | music / sound |
| note | MM4 equivalents from matching the fixed banks; type $01 (and $00, $1E, $6D, $71) has AI = RTS (pure anim effect). |

### Collision types (metatile attribute $B100 high nibble)

metatile attribute byte (stage bank $B100+metatile) high nibble; constants/tsa.asm. bit4 of the probed value = solid (the terrain probes AND $10). Under the player: type >= $D0 sets $36; $F0 = instant death (1C L8332); $D0-$EF damage path via dec $B0 (1C:82A5). Dynamic overrides: list $06BC (4 bytes: screen, block, quadrant, metatile; length $43) read by fixed C74E; bitmap $0680 (2 screens x 32 bytes) toggles solid<->air (fixed C77C). MM4 uses the same high-nibble scheme (stage $A400 attribute).

| nibble | MM5 | MM6 mapping |
|---|---|---|
| 0 | air | MM6 air |
| 1 | wall (solid) | MM6 solid |
| 2 | ladder | MM6 ladder |
| 3 | special (stage-specific) | stage-specific: check per stage (not used in stages 0-3 counts unless listed) |
| 4 | ladder top (solid from above) | MM6 ladder top |
| 5 | conveyor right (0.5 px/f, per R2) | MM6 conveyor right |
| 6 | foreground (air; the player is drawn behind the BG) | MM6 air (foreground priority is a BG attribute matter) |
| 7 | conveyor left (0.5 px/f, per R2) | MM6 conveyor left |
| 8 | water | MM6 water |
| F | spikes (instant death) | MM6 spikes |

### Terrain probe configs

fixed C4A1 = vertical probe (config Y: $C807[Y] -> k; $C837+k = n-1 then n (dy, dx) points), C5AA = horizontal probe ($C8E2[Y] -> k; $C912+k = n-1 then n (dx, dy)). Results OR-ed; bit4 = solid. Decoded in terrain_probe_configs. MM4: same format (fixed $Cxxx tables, see MM4 doc). MM6: different (tile lookups per point in 3F).

vertical (fixed $C807[Y] -> k; $C837+k = n-1, then n (dy, dx) pairs): 0x00 (12,-7) (7,7) (1,-10); 0x01 (-10,-7) (14,2); 0x02 (-14,-14) (14,14) (2,12); 0x03 (12,-14) (14,14) (2,10); 0x04 (10,-14) (14,14) (2,-8); 0x05 (-8,-14) (14,14) (0,0); 0x06 (0,0); 0x07 (6,-5) (10,1); 0x08 (-6,-5) (10,2); 0x09 (16,-11) (11,11) (2,-16); 0x0A (-16,-11) (11,11) (1,4); 0x0B (4,-7) (14,1); 0x0C (-4,-7) (14,2); 0x0D (16,-15) (15,15) (2,-16); 0x0E (-16,-15) (15,15) (2,28); 0x0F (28,-15) (15,15) (2,-28); 0x10 (-28,-15) (15,15) (1,20); 0x11 (20,-7) (14,1); 0x12 (-20,-7) (14,0); 0x13 (4,0); 0x14 (-4,0); 0x15 (12,-11) (11,11) (2,-12); 0x16 (-12,-11) (11,11) (1,8); 0x17 (8,-7) (14,1); 0x18 (-8,-7) (14,2); 0x19 (20,-11) (11,11) (2,-20); 0x1A (-20,-11) (11,11) (1,0); 0x1B (0,-7) (14,0); 0x1C (16,0); 0x1D (-16,0); 0x1E (12,-15) (15,15) (2,-12); 0x1F (-12,-15) (15,15) (0,54); 0x20 (54,0); 0x21 (12,-7) (14,1); 0x22 (-12,-7) (14,0); 0x23 (8,0); 0x24 (-8,0); 0x25 (-6,-7) (14,1); 0x26 (5,-7) (14,0); 0x27 (12,0); 0x28 (-12,0); 0x29 (5,10); 0x2A (5,10); 0x2B (5,10); 0x2C (5,10); 0x2D (5,10); 0x2E (5,10); 0x2F (5,10)

horizontal (fixed $C8E2[Y] -> k; $C912+k = n-1, then n (dx, dy) pairs): 0x00 (8,-9) (9,11) (2,-8); 0x01 (-8,-9) (9,11) (2,0); 0x02 (0,-11) (11,5) (2,0); 0x03 (0,-5) (5,11) (1,15); 0x04 (15,-5) (14,1); 0x05 (-15,-5) (14,1); 0x06 (15,-7) (0,1); 0x07 (-15,-7) (0,0); 0x08 (15,4); 0x09 (-15,4); 0x0A (12,-15) (15,15) (2,-12); 0x0B (-12,-15) (15,15) (1,8); 0x0C (8,-3) (6,1); 0x0D (-8,-3) (6,1); 0x0E (6,-5) (10,1); 0x0F (-6,-5) (10,2); 0x10 (16,-15) (15,15) (2,-16); 0x11 (-16,-15) (15,15) (4,16); 0x12 (16,-27) (15,15) (15,9) (4,-16) (-27,15); 0x13 (-16,-27) (15,15) (15,9) (3,8) (-19,16); 0x14 (8,-19) (16,16) (6,3) (-8,-19); 0x15 (-8,-19) (16,16) (6,2) (12,-11); 0x16 (12,-11) (11,11) (2,-12); 0x17 (-12,-11) (11,11) (2,7); 0x18 (7,-11) (11,11) (2,-7); 0x19 (-7,-11) (11,11) (0,4); 0x1A (4,0); 0x1B (-4,0); 0x1C (8,-7) (14,1); 0x1D (-8,-7) (14,0); 0x1E (12,0); 0x1F (-12,0); 0x20 (16,0) (12,1); 0x21 (-15,0) (12,0); 0x22 (20,0); 0x23 (-20,0); 0x24 (16,-11) (11,11) (2,-16); 0x25 (-16,-11) (11,11) (3,12); 0x26 (12,-19) (16,16) (6,3) (-12,-19); 0x27 (-12,-19) (16,16) (6,2) (8,-11); 0x28 (8,-11) (11,11) (2,-8); 0x29 (-8,-11) (11,11) (0,8); 0x2A (8,0); 0x2B (-8,0); 0x2C (0,-6) (8,0); 0x2D (0,5); 0x2E (38,-55) (1,-48) (78,-91) (41,41) (31,-55) (8,-16) (4,-55) (10,-48) (66,-91) (-103,-48) (16,-123) (120,-123) (121,-87) (79,-123) (122,-87) (64,-123) (-101,-87) (4,-123) (-103,-83) (48,3) (24,105) (3,-115) (48,3) (-83,72) (3,105) (0,-115) (72,3) (-91,-4) (-48,12) (-123,17) (-91,-7) (-55,35) (-16,14) (-55,63) (-16,10) (-26,120) (-26,121) (-26,121) (-87,3) (-123,17) (76,-76) (-54,-91) (48,-55) (34,-48) (1,96) (-91,41) (41,-64) (-48,27) (-83,48) (3,56) (-27,-4) (-123,16) (-83,48) (3,56) (-27,60) (-123,17) (-83,72) (3,-27) (61,5) (17,-112) (5,-48) (75,76) (16,-51) (-91,16) (-55,-127) (-80,-9) (-91,17) (73,-1) (105,1) (-55,8) (-112,2) (-87,8) (-123,17) (-91,-4) (56,-27) (17,-123) (-4,8) (-91,-7) (-123,17) (-23,0) (-123,-7) (40,-91) (43,-23) (0,-123) (43,-80) (23,-87) (0,-123) (-4,-123) (43,-91) (17,-123) (-7,-87) (16,-51) (48,3) (-112,6) (-115,48) (3,76) (73,-52) (-87,2) (-48,69) (-16,64) (-91,16) (-55,-128) (-112,58) (-87,8) (-59,17) (-80,2) (-123,17) (-91,-4) (24,101) (17,-123) (-4,8) (-91,-7) (105,0) (-123,-7) (40,-91) (43,105) (0,-123) (43,-59) (42,-48) (21,-87) (0,-123) (-4,-87) (-16,-51) (48,3) (-80,10) (-115,48) (3,-87) (0,-123) (-4,76) (95,-53) (-87,1) (-48,3) (76,16) (-51,-123) (16,-123) (-84,-91) (-4,56) (-27,68) (16,5) (73,-1) (24,105) (1,-123) (17,-16) (-23,-91) (16,41) (1,-16) (5,-91) (68,76) (12,-53) (-91,68) (73,-1) (41,7) (24,101) (17,74) (74,74) (-16,70) (-91,16) (-59,40) (-123,40) (8,41) (1,-88) (40,-48) (14,-91) (37,24) (121,-58) (-48,-55); 0x2F (38,-55) (1,-48) (78,-91) (41,41) (31,-55) (8,-16) (4,-55) (10,-48) (66,-91) (-103,-48) (16,-123) (120,-123) (121,-87) (79,-123) (122,-87) (64,-123) (-101,-87) (4,-123) (-103,-83) (48,3) (24,105) (3,-115) (48,3) (-83,72) (3,105) (0,-115) (72,3) (-91,-4) (-48,12) (-123,17) (-91,-7) (-55,35) (-16,14) (-55,63) (-16,10) (-26,120) (-26,121) (-26,121) (-87,3) (-123,17) (76,-76) (-54,-91) (48,-55) (34,-48) (1,96) (-91,41) (41,-64) (-48,27) (-83,48) (3,56) (-27,-4) (-123,16) (-83,48) (3,56) (-27,60) (-123,17) (-83,72) (3,-27) (61,5) (17,-112) (5,-48) (75,76) (16,-51) (-91,16) (-55,-127) (-80,-9) (-91,17) (73,-1) (105,1) (-55,8) (-112,2) (-87,8) (-123,17) (-91,-4) (56,-27) (17,-123) (-4,8) (-91,-7) (-123,17) (-23,0) (-123,-7) (40,-91) (43,-23) (0,-123) (43,-80) (23,-87) (0,-123) (-4,-123) (43,-91) (17,-123) (-7,-87) (16,-51) (48,3) (-112,6) (-115,48) (3,76) (73,-52) (-87,2) (-48,69) (-16,64) (-91,16) (-55,-128) (-112,58) (-87,8) (-59,17) (-80,2) (-123,17) (-91,-4) (24,101) (17,-123) (-4,8) (-91,-7) (105,0) (-123,-7) (40,-91) (43,105) (0,-123) (43,-59) (42,-48) (21,-87) (0,-123) (-4,-87) (-16,-51) (48,3) (-80,10) (-115,48) (3,-87) (0,-123) (-4,76) (95,-53) (-87,1) (-48,3) (76,16) (-51,-123) (16,-123) (-84,-91) (-4,56) (-27,68) (16,5) (73,-1) (24,105) (1,-123) (17,-16) (-23,-91) (16,41) (1,-16) (5,-91) (68,76) (12,-53) (-91,68) (73,-1) (41,7) (24,101) (17,74) (74,74) (-16,70) (-91,16) (-59,40) (-123,40) (8,41) (1,-88) (40,-48) (14,-91) (37,24) (121,-58) (-48,-55)

### Shape table (index = shape & $3F): [dx, dy] limits; weapon reduce by size index $5B

0x00 [16,20]; 0x01 [14,18]; 0x02 [16,116]; 0x03 [120,20]; 0x04 [16,60]; 0x05 [12,16]; 0x06 [11,15]; 0x07 [10,14]; 0x08 [18,22]; 0x09 [20,28]; 0x0A [14,14]; 0x0B [20,24]; 0x0C [18,24]; 0x0D [20,20]; 0x0E [16,18]; 0x0F [20,32]; 0x10 [14,24]; 0x11 [16,16]; 0x12 [16,26]; 0x13 [14,28]; 0x14 [14,32]; 0x15 [14,36]; 0x16 [12,18]; 0x17 [18,28]; 0x18 [14,40]; 0x19 [20,36]; 0x1A [16,14]; 0x1B [10,18]; 0x1C [10,24]; 0x1D [56,20]; 0x1E [48,20]; 0x1F [40,20]; 0x20 [11,20]; 0x21 [32,28]; 0x22 [20,16]; 0x23 [11,14]; 0x24 [24,28]; 0x25 [24,52]; 0x26 [72,28]; 0x27 [48,76]; 0x28 [12,32]; 0x29 [56,28]; 0x2A [40,24]; 0x2B [16,84]; 0x2C [40,84]; 0x2D [32,36]; 0x2E [24,36]; 0x2F [28,32]; 0x30 [14,20]; 0x31 [32,20]; 0x32 [36,28]; 0x33 [40,28]; 0x34 [8,12]; 0x35 [8,12]; 0x36 [8,12]; 0x37 [8,12]; 0x38 [8,12]; 0x39 [8,12]; 0x3A [8,12]; 0x3B [8,12]; 0x3C [8,12]; 0x3D [8,12]; 0x3E [8,12]; 0x3F [8,12]

Weapon reduce ($F145 dx / $F131 dy, signed): 0x00 [5,10]; 0x01 [6,8]; 0x02 [-4,8]; 0x03 [5,4]; 0x04 [0,8]; 0x05 [-4,10]; 0x06 [0,4]; 0x07 [-120,-108]; 0x08 [5,10]; 0x09 [-12,-8]; 0x0A [5,10]; 0x0B [5,10]; 0x0C [4,8]; 0x0D [2,6]; 0x0E [0,0]; 0x0F [4,8]; 0x10 [6,4]; 0x11 [6,0]; 0x12 [6,-4]; 0x13 [-4,0]

### Spawn offsets (EAF5 index: [dx, dy])

0x00 [-15,-1]; 0x01 [16,-1]; 0x02 [-12,8]; 0x03 [12,8]; 0x04 [16,14]; 0x05 [10,20]; 0x06 [0,24]; 0x07 [-10,20]; 0x08 [-16,14]; 0x09 [0,0]; 0x0A [-16,8]; 0x0B [16,8]; 0x0C [0,20]; 0x0D [0,-20]; 0x0E [-12,4]; 0x0F [12,4]; 0x10 [0,0]; 0x11 [12,-12]; 0x12 [-12,12]; 0x13 [-16,0]; 0x14 [16,0]; 0x15 [-12,-12]; 0x16 [12,12]; 0x17 [0,-16]; 0x18 [0,16]; 0x19 [-16,16]; 0x1A [16,-12]; 0x1B [-20,-16]; 0x1C [12,16]; 0x1D [0,0]; 0x1E [-7,0]; 0x1F [7,0]; 0x20 [-4,-4]; 0x21 [-8,4]; 0x22 [4,-4]; 0x23 [8,4]; 0x24 [-4,4]; 0x25 [-8,-4]; 0x26 [4,4]; 0x27 [8,-4]; 0x28 [-12,-4]; 0x29 [12,-4]; 0x2A [-20,-4]; 0x2B [20,-4]; 0x2C [-12,2]; 0x2D [-8,-6]; 0x2E [2,-12]; 0x2F [12,-8]; 0x30 [14,2]; 0x31 [14,-2]; 0x32 [12,8]; 0x33 [2,12]; 0x34 [-8,6]; 0x35 [-12,-2]; 0x36 [-20,-1]; 0x37 [20,-1]; 0x38 [-24,4]; 0x39 [24,4]; 0x3A [-4,-32]; 0x3B [4,-32]; 0x3C [-32,-6]; 0x3D [32,-6]; 0x3E [-15,8]; 0x3F [16,8]; 0x40 [-24,0]; 0x41 [24,0]; 0x42 [-30,0]; 0x43 [30,0]; 0x44 [-24,12]; 0x45 [24,12]; 0x46 [-8,-8]; 0x47 [8,-8]; 0x48 [16,-16]; 0x49 [0,-16]; 0x4A [-16,-16]; 0x4B [0,-16]; 0x4C [0,-32]; 0x4D [-24,16]; 0x4E [24,16]; 0x4F [-8,-24]; 0x50 [8,-24]; 0x51 [-28,-6]; 0x52 [28,-6]; 0x53 [-12,-2]; 0x54 [12,-2]; 0x55 [-4,-12]; 0x56 [4,-12]; 0x57 [16,4]; 0x58 [-16,-6]; 0x59 [16,-6]

### 1.13 MM4 -> MM5 address map (clone `mm6_crossover4.c`)

| item | MM4 -> MM5 |
|---|---|
| stage weapon damage | MM4 bank $20|w $B700 -> MM5 bank w $A800 |
| screen -> layout | $B500 -> $A900 |
| sections/rooms | $B530 -> $A950 (+ $A968 second flag byte) |
| spawn list screen/x/y/code | $B100/$B180/$B200/$B280 -> $AA00/$AA80/$AB00/$AB80 (128 entries) |
| screen start index | $B310 -> $AC00 |
| metatiles TL/TR/BL/BR/attr | $A000/$A100/$A200/$A300/$A400 -> $AD00/$AE00/$AF00/$B000/$B100 |
| 32x32 blocks | $A500 -> $B200 |
| layouts (8x8 blocks) | $A900 -> $B600 |
| warps | $B540 -> $A9E0 |
| BG palette | palette sets $B590 -> single $A988 + commands |
| BG CHR | CHR-RAM streams -> R0/R1 $A980/$A981 + commands |
| spawn param tables | bank38 $817F.. -> 1B:$9A42 flags/$9AD2 type/$9B62 shape/$9BF2 sub/$9C82 hp/$9D12 vel |
| AI tables | bank3A $85B3/$8683/$8753 -> 1C:$86C3 bank/$88C3 lo/$8993 hi; contact $8423 -> $85C3; death $87C3 |

mm6_crossover4.c (MM4 converter) can be cloned for MM5 by swapping these constants; the MM5 metatile/attribute/block/layout formats are the same, only the CHR side differs (CHR-ROM banks instead of CHR-RAM uploads).

### 1.14 MM6 comparison at a glance

| MM5 item | MM6 | verdict |
|---|---|---|
| entity RAM 24 x stride $18 at $0300 | 23 x stride $17 at $03A0 | different |
| AI: PC per slot, 1C:$8000 loop, RTS | coroutines 3F:E41C, yield JSR E468 | different |
| stage list $AA00.. (screen/x/y/code, 128) | [FF][page..][FF][x..].. 3A:80BF | different format, same sorted-by-(screen,x) idea |
| spawn param tables by code 1B:$9A42.. | AI header 6 bytes before entry (EBD1) | different |
| shape -> F0F1/F0B1 limits | hitbox id -> 3F:F7DC/F845 half sizes | different |
| damage table bank w $A800+type | shot byte -> $056C inbox, class table | different |
| anim tables $8600/$8700, $8000-$8300, $8400/$8500 | same pointer tables (MM6_INTRO_NOTES 3) | same layout; MM5 frameset = one duration + ids, MM6 = [id, duration] pairs; MM5 record has a leading CHR-bank byte |
| CHR shadows $EA-$EF = MMC3 R0-R5 | same zero-page shadows | same RAM, MM6 sprites are CHR-RAM |
| sound request EC5B/EC5D -> $DC | $DC sound request | same queue byte (R4 for the driver) |
| IRQ split via $99 index / $9B line | handler chain $0677/$0672 | same idea, different handlers; the mod split layer (MM6_OBJECT_NOTES 10) applies |
| gravity + = up, $A1 = $40 | gravity ECA4, + = down | invert sign |
| metatile/block/layout stage format | MM6 stage format | not compared byte for byte; the crossover converts at run time anyway |

## 2. Stage format

- **rooms**: rooms = stage bank $A950[r] until a $00 terminator: low 5 bits extra screens, bit5 horizontal scroll, bit6 down (screens advance downward), bit7 up. screens [first,last] inclusive, numbered consecutively over the rooms. a968 = $A968[r]: bit7 boss door on entering (door closes behind), bit6 going back left allowed; low bits not read by any code found (uncertain). layouts = $A900[screen] (layout = 64 block ids at $B600+64*layout, row-major 8x8; row 7 shows its top half). Block = 4 metatile ids at $B200+4*block (TL, TR, BL, BR); metatile = 4 tiles $AD00/$AE00/$AF00/$B000 + attribute $B100 (bits0-1 palette, high nibble collision).
- **palettes**: bg_palette = palette in force on entering the room: stage $A988, then BG palette commands whose screen <= the room's first screen (applied in list order). pal_anim[row] = decoded program or 0. sprite_palettes = SP0-SP3 (fixed $D4B2; SP0 colours from 01:$854B for the buster). Objects may write their own sprite colours (see types).
- **chr**: bg_chr = R0/R1 in force on entering (1 KB bank numbers; each register maps 2 KB = 128 tiles from that bank). bg_chr_anim = CHR animation running (Gravity: main loop; others: commands). Sprite CHR is per object (types[].frames, chr_bank_1k per sprite).
- **objects**: per stage, the full spawn list ($AA00 screen, $AA80 x, $AB00 y, $AB80 code; max 128, screen $FF ends), with the parameters looked up by code (1B tables). y is the screen y pixel. list is always "primary" (MM5 has one list).
- **commands**: spawn-list entries with code >= $C0, decoded (engine.stage_commands).
- **frames**: types[].frames.anims[sub] = decoded anim descriptors; frames.sequence = flat list for gen_enemy_data.py: anim_id (int sub-type), mm5_anim (hex), state/frame_index (phase), duration (frames), sprites x/y (offsets from the object centre, unflipped: the art as stored; hflip mirrors as -8-x), tile (file offset incl. header), chr (PPU sprite tile id; R2-R5 depend on the slot), palette, hflip, vflip, behind.
- **room palette record** (bank 0 $8000, called through fixed F32D at stage start (D3F0) and on every room change (CB9C, CC79, CE93)): n = $A968[room] & $3F; 0 = nothing; else record bank 0 $809E + 8*(n-1): byte0 bit7 -> load BG palette set (byte0 & $0F): 16 colours $A988+20*set and 4 pal-anim programs $A998+20*set; byte4 nonzero -> R1 ($EB); bytes 1-3 -> SP2 colours 1-3, bytes 5-7 -> SP3 colours 1-3. In the JSON: rooms[].palette_record.
- **$A968 bits**: bit7 boss door room, bit6 back-scrolling allowed, bits 0-5 palette record. In the boss room the value is $B3 + stage (bit7 + record).
- **Stage bank map ($A000-$BFFF)**: $A000-$A7FF code/data of other users of the bank; $A800 weapon damage table of weapon (bank) id; $A900 screen->layout (80); $A950 rooms (24); $A968 room flags 2 (24); $A980/$A981 initial R0/R1; $A988 BG palette sets (20 bytes each: 16 colours + 4 pal-anim at $A998); $A9E0 warps (4 bytes [screen, dir $80 up / $40 down, dest screen, dest room], bit7 in the first byte ends); $AA00/$AA80/$AB00/$AB80 spawn list; $AC00 screen -> first list index; $AD00/$AE00/$AF00/$B000 metatile TL/TR/BL/BR tiles; $B100 metatile attribute; $B200 blocks (4 metatiles); $B600 layouts (64 blocks).
- **Rooms with descriptor $00** have no screens (Stone uses them to separate warp-connected parts). The JSON lists rooms up to the boss room.

## 3. Stage 0: Gravity Man (bank 0x00, music 0x00)

Initial BG CHR R0/R1 = 0x80 / 0x82 (stage $A980/$A981; files 0x60010, 0x60810). Sprite palettes at start: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 2B / 0F 0F 20 16. Screens: 22. Boss door data: open fixed $D231 (8 bytes, file 0x3D241), close fixed $D2B1 (5 bytes, file 0x3D2C1), no-close screen 0.

| room | screens | desc | scroll | $A968 | door | back | layouts | pal record | BG palette on entry | pal-anim | SP2 / SP3 | R0 / R1 | CHR anim |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-1 | 0x21 | h-scroll | 0x2A |  |  | 0 1 | #42 | 0F 16 20 00 / 0F 2C 1C 0C / 0F 20 27 17 / 0F 06 1B 0B | -- -- -- 0x80 | 0F 0F 20 2B / 0F 0F 20 16 | $80 / $82 | R0 ($EA) 0x80/0xF4/0xF6/0xF2 ($9D >> 3) & 3 (frame counter: 8 frames per step) |
| 1 | 2-3 | 0x61 | h-scroll | 0x2A |  |  | 2 3 | #42 | 0F 16 20 00 / 0F 2C 1C 0C / 0F 20 27 17 / 0F 06 1B 0B | -- -- -- 0x80 | 0F 0F 20 2B / 0F 0F 20 16 | $80 / $82 | R0 ($EA) 0x80/0xF4/0xF6/0xF2 ($9D >> 3) & 3 (frame counter: 8 frames per step) |
| 2 | 4-5 | 0xA1 | h-scroll | 0x23 |  |  | 4 5 | #35 | 0F 16 20 00 / 0F 2C 1C 0C / 0F 20 27 17 / 0F 06 1B 0B | -- -- -- 0x80 | 0F 0F 20 27 / 0F 0F 20 21 | $80 / $82 | R0 ($EA) 0x80/0xF4/0xF6/0xF2 ($FC >> 1) & 3 (follows horizontal scroll) |
| 3 | 6-7 | 0xA1 | h-scroll | 0x2A |  |  | 6 7 | #42 | 0F 16 20 00 / 0F 2C 1C 0C / 0F 20 27 17 / 0F 06 1B 0B | -- -- -- 0x80 | 0F 0F 20 2B / 0F 0F 20 16 | $80 / $82 | R0 ($EA) 0x80/0xF4/0xF6/0xF2 ($FC >> 1) & 3 (follows horizontal scroll) |
| 4 | 8-8 | 0x40 | v-scroll down | 0x2A |  |  | 8 | #42 | 0F 16 20 00 / 0F 2C 1C 0C / 0F 20 27 17 / 0F 06 1B 0B | -- -- -- 0x80 | 0F 0F 20 2B / 0F 0F 20 16 | $80 / $82 | R0 ($EA) 0x80/0xF4/0xF6/0xF2 ($9D >> 3) & 3 (frame counter: 8 frames per step) |
| 5 | 9-10 | 0x61 | h-scroll | 0x02 |  |  | 9 10 | #2 | 0F 16 20 00 / 0F 2C 1C 0C / 0F 20 27 17 / 0F 06 1B 0B | -- -- -- 0x80 | 0F 0F 20 2A / 0F 0F 25 15 | $80 / $82 | R0 ($EA) 0x80/0xF4/0xF6/0xF2 ($9D >> 3) & 3 (frame counter: 8 frames per step) |
| 6 | 11-13 | 0x62 | h-scroll | 0x02 |  |  | 11 12 13 | #2 | 0F 16 20 00 / 0F 2C 1C 0C / 0F 20 27 17 / 0F 06 1B 0B | -- -- -- 0x80 | 0F 0F 20 2A / 0F 0F 25 15 | $80 / $82 | R0 ($EA) 0x80/0xF4/0xF6/0xF2 ($9D >> 3) & 3 (frame counter: 8 frames per step) |
| 7 | 14-17 | 0x23 | h-scroll | 0x2A |  |  | 14 15 16 17 | #42 | 0F 16 20 00 / 0F 2C 1C 0C / 0F 20 27 17 / 0F 06 1B 0B | -- -- -- 0x80 | 0F 0F 20 2B / 0F 0F 20 16 | $80 / $82 | R0 ($EA) 0x80/0xF4/0xF6/0xF2 ($9D >> 3) & 3 (frame counter: 8 frames per step) |
| 8 | 18-18 | 0x80 | v-scroll up | 0x2A |  |  | 18 | #42 | 0F 16 20 00 / 0F 2C 1C 0C / 0F 20 27 17 / 0F 06 1B 0B | -- -- -- 0x80 | 0F 0F 20 2B / 0F 0F 20 16 | $80 / $82 | R0 ($EA) 0x80/0xF4/0xF6/0xF2 ($9D >> 3) & 3 (frame counter: 8 frames per step) |
| 9 | 19-19 | 0xA0 | h-scroll | 0x02 |  |  | 19 | #2 | 0F 16 20 00 / 0F 2C 1C 0C / 0F 20 27 17 / 0F 06 1B 0B | -- -- -- 0x80 | 0F 0F 20 2A / 0F 0F 25 15 | $80 / $82 | R0 ($EA) 0x80/0xF4/0xF6/0xF2 ($9D >> 3) & 3 (frame counter: 8 frames per step) |
| 10 | 20-20 | 0x20 | h-scroll | 0x80 | Y |  | 20 | - | 0F 16 20 00 / 0F 2C 1C 0C / 0F 20 27 17 / 0F 06 1B 0B | -- -- -- 0x80 | 0F 0F 20 2A / 0F 0F 25 15 | $80 / $82 | R0 ($EA) 0x80/0xF4/0xF6/0xF2 ($9D >> 3) & 3 (frame counter: 8 frames per step) |
| 11 | 21-21 | 0x20 | h-scroll | 0xB3 | Y |  | 21 | #51 | 0F 16 20 00 / 0F 2C 1C 0C / 0F 20 27 17 / 0F 06 1B 0B | -- -- -- 0x80 | 0F 0F 20 11 / 0F 0F 20 15 | $80 / $82 | R0 ($EA) 0x80/0xF4/0xF6/0xF2 ($FC >> 1) & 3 (follows horizontal scroll) |

Pal-anim program 0x80 ($DD21): 4 frames, every 9 frames: id 1 06 1B 0B, id 2 16 1B 0B, id 3 26 1B 0B, id 49 36 1B 0B. index is incremented before use: the first frame shown is sequence[1], then wraps to [0]

Warps: none.

Checkpoints (bank 17 $9169 + 6*stage): cp1 at screen 9 (room 5, $68 value 1); cp2 at screen 20 (room 10, $68 value 1).

Spawn-list commands: none.

Collision nibbles used (metatile quadrants over all screens): 0x00: 2645, 0x01: 2957, 0x02: 13, 0x04: 2, 0x0F: 15.

Objects (index: screen x,y $type/sub [code]):

0: 1 32,180 $36/0A [19], 1: 1 160,148 $36/0A [19], 2: 1 208,96 $28/53 [12], 3: 2 48,212 $36/0A [19], 4: 2 64,64 $06/00 [42], 5: 2 88,84 $3A/67 [2A], 6: 2 160,64 $07/00 [43], 7: 2 192,180 $3A/67 [2A], 8: 2 240,180 $36/0A [19], 9: 3 32,112 $06/62 [44], 10: 3 96,100 $36/0A [19], 11: 3 184,200 $B6/78 [83], 12: 3 231,196 $3A/67 [2A], 13: 4 176,108 $23/4C [0F], 14: 5 152,131 $23/4C [0E], 15: 6 64,180 $3A/67 [2A], 16: 6 192,68 $3A/67 [2A], 17: 7 32,68 $36/0A [19], 18: 7 112,68 $3A/67 [2A], 19: 7 128,96 $08/00 [46], 20: 7 200,100 $3A/67 [2A], 21: 9 208,189 $60/89 [3B], 22: 10 16,189 $60/89 [3B], 23: 10 80,125 $60/89 [3B], 24: 10 144,93 $60/89 [3B], 25: 10 224,120 $B6/76 [86], 26: 11 48,120 $B6/74 [84], 27: 11 144,157 $60/89 [3B], 28: 12 16,173 $60/89 [3B], 29: 12 144,157 $60/89 [3B], 30: 13 32,173 $60/89 [3B], 31: 13 152,148 $20/39 [0C], 32: 13 224,173 $60/89 [3B], 33: 14 160,120 $06/62 [44], 34: 14 208,128 $28/53 [12], 35: 14 240,164 $36/0A [19], 36: 15 80,141 $60/89 [3B], 37: 15 128,128 $28/53 [12], 38: 15 160,120 $07/00 [45], 39: 15 176,63 $B6/79 [88], 40: 15 240,58 $36/0A [1A], 41: 16 40,173 $60/89 [3B], 42: 16 96,120 $06/62 [44], 43: 16 144,180 $36/0A [19], 44: 16 192,120 $07/00 [45], 45: 16 224,42 $36/0A [1A], 46: 17 8,88 $28/53 [12], 47: 17 80,173 $60/89 [3B], 48: 17 96,120 $06/62 [44], 49: 17 160,189 $60/89 [3B], 50: 17 184,136 $28/53 [12], 51: 18 56,32 $66/86 [3F], 52: 18 88,152 $66/86 [3F], 53: 19 144,189 $60/89 [3B], 54: 19 176,120 $07/00 [45], 55: 20 160,168 $06/00 [42], 56: 21 216,0 $B3/03 [65].

## 4. Stage 1: Wave Man (bank 0x01, music 0x02)

Initial BG CHR R0/R1 = 0x84 / 0x86 (stage $A980/$A981; files 0x61010, 0x61810). Sprite palettes at start: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 23 / 0F 0F 20 26. Screens: 68. Boss door data: open fixed $D239 (8 bytes, file 0x3D249), close fixed $D2B6 (5 bytes, file 0x3D2C6), no-close screen 0.

| room | screens | desc | scroll | $A968 | door | back | layouts | pal record | BG palette on entry | pal-anim | SP2 / SP3 | R0 / R1 | CHR anim |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-3 | 0x23 | h-scroll | 0x18 |  |  | 0 1 2 3 | #24 | 0F 20 10 11 / 0F 20 27 18 / 0F 20 2C 1C / 0F 10 00 08 | -- -- 0x89 -- | 0F 0F 20 23 / 0F 0F 20 26 | $84 / $86 | - |
| 1 | 4-4 | 0x40 | v-scroll down | 0x18 |  |  | 4 | #24 | 0F 20 10 11 / 0F 20 27 18 / 0F 20 2C 1C / 0F 10 00 08 | -- -- 0x89 -- | 0F 0F 20 23 / 0F 0F 20 26 | $84 / $86 | - |
| 2 | 5-5 | 0x40 | v-scroll down | 0x18 |  |  | 5 | #24 | 0F 20 10 11 / 0F 20 27 18 / 0F 20 2C 1C / 0F 10 00 08 | -- -- 0x89 -- | 0F 0F 20 23 / 0F 0F 20 26 | $84 / $86 | - |
| 3 | 6-7 | 0x61 | h-scroll | 0x18 |  |  | 6 7 | #24 | 0F 20 10 11 / 0F 20 27 18 / 0F 20 2C 1C / 0F 10 00 08 | -- -- 0x89 -- | 0F 0F 20 23 / 0F 0F 20 26 | $84 / $86 | - |
| 4 | 8-8 | 0x20 | h-scroll | 0x04 |  |  | 8 | #4 | 0F 20 10 11 / 0F 20 27 18 / 0F 20 2C 1C / 0F 10 00 08 | -- -- 0x90 -- | 0F 30 3B 2B / 0F 0F 20 29 | $84 / $86 | - |
| 5 | 9-9 | 0x80 | v-scroll up | 0x04 |  |  | 9 | #4 | 0F 20 10 11 / 0F 20 27 18 / 0F 20 2C 1C / 0F 10 00 08 | -- -- 0x90 -- | 0F 30 3B 2B / 0F 0F 20 29 | $84 / $86 | - |
| 6 | 10-10 | 0xA0 | h-scroll | 0x04 |  |  | 10 | #4 | 0F 20 10 11 / 0F 20 27 18 / 0F 20 2C 1C / 0F 10 00 08 | -- -- 0x90 -- | 0F 30 3B 2B / 0F 0F 20 29 | $84 / $86 | - |
| 7 | 11-13 | 0x22 | h-scroll | 0x17 |  |  | 11 12 13 | #23 set 1 R1=0x7A | 0F 20 10 11 / 0F 20 1C 21 / 0F 10 1C 0C / 0F 10 00 08 | -- -- -- -- | 0F 30 3B 2B / 0F 0F 20 29 | $84 / $7A | - |
| 8 | 14-35 | 0x35 | h-scroll | 0x05 |  |  | 14 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 | #5 | 0F 20 10 11 / 0F 20 1C 21 / 0F 10 1C 0C / 0F 10 00 08 | -- -- -- 0x91 | 0F 0F 20 26 / 0F 0F 20 29 | $84 / $7A | - |
| 9 | 36-36 | 0x20 | h-scroll | 0x04 |  |  | 15 | #4 | 0F 20 10 11 / 0F 20 1C 21 / 0F 10 1C 0C / 0F 10 00 08 | -- -- -- 0x91 | 0F 30 3B 2B / 0F 0F 20 29 | $84 / $7A | - |
| 10 | 37-63 | 0x3A | h-scroll | 0x05 |  |  | 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 15 17 | #5 | 0F 20 10 11 / 0F 20 1C 21 / 0F 10 1C 0C / 0F 10 00 08 | -- -- -- 0x91 | 0F 0F 20 26 / 0F 0F 20 29 | $84 / $7A | - |
| 11 | 64-64 | 0x20 | h-scroll | 0x05 |  |  | 18 | #5 | 0F 20 10 11 / 0F 20 1C 21 / 0F 10 1C 0C / 0F 10 00 08 | -- -- -- 0x91 | 0F 0F 20 26 / 0F 0F 20 29 | $84 / $7A | - |
| 12 | 65-65 | 0x20 | h-scroll | 0x2D |  |  | 19 | #45 | 0F 20 10 11 / 0F 20 1C 21 / 0F 10 1C 0C / 0F 10 00 08 | -- -- -- -- | 0F 0F 20 29 / 0F 0F 20 16 | $84 / $7A | - |
| 13 | 66-66 | 0x20 | h-scroll | 0x80 | Y |  | 20 | - | 0F 20 10 11 / 0F 20 27 18 / 0F 10 1C 0C / 0F 10 00 08 | -- -- 0x89 -- | 0F 0F 20 29 / 0F 0F 20 16 | $84 / $86 | - |
| 14 | 67-67 | 0x20 | h-scroll | 0xB4 | Y |  | 21 | #52 | 0F 20 10 11 / 0F 20 27 18 / 0F 10 1C 0C / 0F 10 00 08 | -- -- 0x89 -- | 0F 0F 20 2C / 0F 0F 27 11 | $84 / $86 | - |

Pal-anim program 0x89 ($DD3F): 2 frames, every 12 frames: id 30 20 2C 1C, id 31 2C 20 1C. index is incremented before use: the first frame shown is sequence[1], then wraps to [0]

Pal-anim program 0x90 ($DD6B): 3 frames, every 7 frames: id 41 21 11 01, id 42 11 01 21, id 43 01 21 11. index is incremented before use: the first frame shown is sequence[1], then wraps to [0]

Pal-anim program 0x91 ($DD70): 3 frames, every 5 frames: id 44 11 31 21, id 45 31 21 11, id 46 21 11 31. index is incremented before use: the first frame shown is sequence[1], then wraps to [0]

Warps: none.

Checkpoints (bank 17 $9169 + 6*stage): cp1 at screen 11 (room 7, $68 value 2); cp2 at screen 66 (room 13, $68 value 3).

Spawn-list commands: #14 scr 6 x 255 0xC8: pal_anim row 2 program 0x89; #19 scr 7 x 255 0xC9: pal_anim row 2 program 0x90; #23 scr 12 x 0 0xEA: bg_palette row 3 colours 10 00 08; #24 scr 13 x 0 0xEB: pal_anim row 3 program 0x91; #73 scr 65 x 0 0xEA: bg_palette row 3 colours 10 00 08; #75 scr 66 x 0 0xCE: bg_palette row 1 colours 20 27 18, then R0/R1 0x84/0x86; #76 scr 66 x 0 0xC8: pal_anim row 2 program 0x89.

Collision nibbles used (metatile quadrants over all screens): 0x00: 8697, 0x01: 8679, 0x0F: 32.

Objects (index: screen x,y $type/sub [code]):

0: 1 96,129 $27/59 [13], 1: 1 112,64 $23/4C [0E], 2: 1 232,192 $27/59 [13], 3: 1 255,129 $23/4C [0E], 4: 2 112,176 $27/59 [13], 5: 2 172,172 $23/4C [0F], 6: 3 136,144 $05/00 [41], 7: 3 168,112 $05/00 [41], 8: 3 208,88 $B6/74 [84], 9: 5 144,152 $B6/78 [83], 10: 5 176,160 $27/59 [13], 11: 6 192,150 $3D/06 [30], 12: 6 200,144 $27/59 [13], 13: 6 240,144 $27/59 [13], 15: 7 88,176 $3D/06 [30], 16: 7 144,214 $3D/06 [30], 17: 7 152,208 $27/59 [13], 18: 7 240,182 $3D/06 [30], 20: 8 128,176 $0E/00 [4A], 21: 9 128,240 $0E/00 [4A], 22: 10 128,240 $0E/00 [4A], 25: 13 216,132 $42/10 [4E], 26: 15 240,140 $1F/35 [0B], 27: 16 208,140 $1F/35 [0B], 28: 17 144,140 $1F/35 [0B], 29: 18 232,140 $1F/35 [0B], 30: 19 128,140 $35/50 [17], 31: 20 224,140 $1F/35 [0B], 32: 21 152,140 $1F/35 [0B], 33: 22 16,140 $35/50 [28], 34: 23 144,140 $1F/35 [0B], 35: 24 240,140 $1F/35 [0B], 36: 25 112,140 $35/50 [28], 37: 26 208,140 $1F/35 [0B], 38: 27 224,136 $5F/93 [3A], 39: 28 160,136 $5F/93 [3A], 40: 29 48,140 $1F/35 [0B], 41: 29 208,140 $35/50 [28], 42: 31 240,128 $5F/93 [3A], 43: 32 224,136 $5F/93 [3A], 44: 33 112,136 $5F/93 [3A], 45: 34 0,140 $1F/35 [0B], 46: 36 192,160 $44/62 [50], 47: 38 120,48 $5F/93 [3A], 48: 40 16,140 $35/50 [28], 49: 41 80,128 $5F/93 [3A], 50: 42 176,112 $5F/93 [3A], 51: 43 88,140 $35/50 [28], 52: 44 184,112 $5F/93 [3A], 53: 45 224,128 $5F/93 [3A], 54: 46 192,96 $5F/93 [3A], 55: 47 48,140 $35/50 [28], 56: 47 160,128 $5F/93 [3A], 57: 49 16,140 $35/50 [17], 58: 49 240,140 $35/50 [28], 59: 52 64,140 $35/50 [28], 60: 52 112,96 $5F/93 [3A], 61: 54 16,48 $5F/93 [3A], 62: 56 112,136 $5F/93 [3A], 63: 56 144,128 $5F/93 [3A], 64: 56 176,88 $B6/7A [89], 65: 57 16,140 $35/50 [17], 66: 57 240,48 $5F/93 [3A], 67: 59 16,128 $5F/93 [3A], 68: 60 176,136 $5F/93 [3A], 69: 61 16,128 $5F/93 [3A], 70: 62 16,140 $35/50 [17], 71: 62 240,48 $5F/93 [3A], 72: 63 32,140 $5F/93 [3A], 74: 65 224,180 $64/96 [1D], 77: 67 216,0 $B3/30 [67].

## 5. Stage 2: Stone Man (bank 0x02, music 0x01)

Initial BG CHR R0/R1 = 0x88 / 0x8A (stage $A980/$A981; files 0x62010, 0x62810). Sprite palettes at start: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 27 / 0F 0F 20 25. Screens: 34. Boss door data: open fixed $D241 (8 bytes, file 0x3D251), close fixed $D2BB (5 bytes, file 0x3D2CB), no-close screen 0.

| room | screens | desc | scroll | $A968 | door | back | layouts | pal record | BG palette on entry | pal-anim | SP2 / SP3 | R0 / R1 | CHR anim |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-3 | 0x23 | h-scroll | 0x06 |  |  | 0 1 2 3 | #6 | 0F 39 27 17 / 0F 19 09 06 / 0F 21 14 12 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 25 | $88 / $8A | - |
| 1 | 4-4 | 0xA0 | h-scroll | 0x06 |  |  | 4 | #6 | 0F 39 27 17 / 0F 19 09 06 / 0F 21 14 12 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 25 | $88 / $8A | - |
| 2 | 5-5 | 0x20 | h-scroll | 0x07 |  |  | 5 | #7 | 0F 39 27 17 / 0F 19 09 06 / 0F 21 14 12 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 2B | $88 / $8A | - |
| 3 | 6-6 | 0x20 | h-scroll | 0x40 |  | Y | 6 | - | 0F 39 27 17 / 0F 19 09 06 / 0F 21 14 12 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 2B | $88 / $8A | - |
| 5 | 7-7 | 0x20 | h-scroll | 0x06 |  |  | 7 | #6 | 0F 39 27 17 / 0F 19 09 06 / 0F 21 14 12 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 25 | $88 / $8A | - |
| 6 | 8-10 | 0x22 | h-scroll | 0x08 |  |  | 8 9 10 | #8 | 0F 39 27 17 / 0F 19 09 06 / 0F 21 14 12 / 0F 20 21 12 | -- -- -- -- | 0F 0F 37 27 / 0F 0F 20 2A | $88 / $8A | - |
| 7 | 11-11 | 0xA0 | h-scroll | 0x1C |  |  | 11 | #28 | 0F 39 27 17 / 0F 19 09 06 / 0F 21 14 12 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 2A | $88 / $8A | - |
| 8 | 12-14 | 0x22 | h-scroll | 0x06 |  |  | 12 13 14 | #6 | 0F 39 27 17 / 0F 19 09 06 / 0F 21 14 12 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 25 | $88 / $8A | - |
| 9 | 15-15 | 0xA0 | h-scroll | 0x1C |  |  | 15 | #28 | 0F 39 27 17 / 0F 19 09 06 / 0F 21 14 12 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 2A | $88 / $8A | - |
| 10 | 16-16 | 0x20 | h-scroll | 0x48 |  | Y | 16 | #8 | 0F 39 27 17 / 0F 19 09 06 / 0F 21 14 12 / 0F 20 21 12 | -- -- -- -- | 0F 0F 37 27 / 0F 0F 20 2A | $88 / $8A | - |
| 12 | 17-21 | 0x24 | h-scroll | 0x0B |  |  | 17 18 19 20 21 | #11 R1=0xFA | 0F 39 27 17 / 0F 19 09 06 / 0F 21 14 12 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 2A | $88 / $FA | - |
| 13 | 22-22 | 0xA0 | h-scroll | 0x1C |  |  | 22 | #28 | 0F 39 27 17 / 0F 1C 0C 05 / 0F 20 26 16 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 2A | $88 / $FA | - |
| 14 | 23-25 | 0x22 | h-scroll | 0x4A |  | Y | 23 24 25 | #10 | 0F 39 27 17 / 0F 1C 0C 05 / 0F 20 26 16 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 2A / 0F 0F 20 27 | $88 / $FA | - |
| 15 | 26-26 | 0xA0 | h-scroll | 0x1E |  |  | 26 | #30 | 0F 39 27 17 / 0F 1C 0C 05 / 0F 20 26 16 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 21 | $88 / $FA | - |
| 16 | 27-27 | 0x20 | h-scroll | 0x40 |  | Y | 27 | - | 0F 39 27 17 / 0F 1C 0C 05 / 0F 20 26 16 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 16 / 0F 0F 20 21 | $88 / $FA | - |
| 18 | 28-31 | 0x23 | h-scroll | 0x1C |  |  | 28 29 30 31 | #28 | 0F 39 27 17 / 0F 1C 0C 05 / 0F 20 26 16 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 2A | $88 / $FA | - |
| 19 | 32-32 | 0x20 | h-scroll | 0x80 | Y |  | 32 | - | 0F 39 27 17 / 0F 1C 0C 05 / 0F 20 26 16 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 27 / 0F 0F 20 2A | $88 / $FA | - |
| 20 | 33-33 | 0x20 | h-scroll | 0xB5 | Y |  | 33 | #53 | 0F 39 27 17 / 0F 1C 0C 05 / 0F 20 26 16 / 0F 20 21 12 | -- -- -- -- | 0F 0F 20 16 / 0F 0F 38 27 | $88 / $FA | - |

Warps: screen 5 up -> room 5 screen 7; screen 7 down -> room 2 screen 5; screen 15 up -> room 12 screen 17; screen 17 down -> room 9 screen 15; screen 26 up -> room 18 screen 28; screen 28 down -> room 15 screen 26.

Checkpoints (bank 17 $9169 + 6*stage): cp1 at screen 17 (room 12, $68 value 4); cp2 at screen 32 (room 19, $68 value 5).

Spawn-list commands: #37 scr 15 x 0 0xEF: bg_chr R0/R1 = 0x88/0x8A; #43 scr 17 x 32 0xC6: bg_palette row 1 colours 19 09 06; #46 scr 18 x 32 0xD6: bg_palette row 2 colours 20 26 16; #47 scr 18 x 32 0xC7: bg_palette row 1 colours 1C 0C 05.

Collision nibbles used (metatile quadrants over all screens): 0x00: 4267, 0x01: 4303, 0x02: 83, 0x03: 5, 0x04: 10, 0x06: 18, 0x0F: 18.

Objects (index: screen x,y $type/sub [code]):

0: 1 32,186 $50/72 [31], 1: 1 192,154 $50/72 [31], 2: 2 112,106 $50/72 [31], 3: 3 48,27 $56/79 [34], 4: 3 104,27 $56/79 [34], 5: 4 72,155 $56/79 [34], 6: 4 208,108 $50/72 [31], 7: 4 232,43 $56/79 [34], 8: 5 112,184 $53/74 [32], 9: 5 144,92 $50/72 [31], 10: 5 216,120 $53/74 [32], 11: 6 176,200 $B6/7B [8A], 12: 7 80,92 $50/72 [31], 13: 7 128,43 $56/79 [34], 14: 7 224,59 $56/79 [34], 15: 8 176,107 $56/79 [34], 16: 8 232,72 $56/79 [34], 17: 9 16,176 $BD/90 [35], 18: 9 80,75 $56/79 [34], 19: 9 128,42 $56/79 [34], 20: 10 48,42 $56/79 [34], 21: 10 144,192 $BD/90 [35], 22: 11 40,49 $63/1D [1C], 23: 11 80,88 $B6/74 [84], 24: 11 160,123 $50/72 [31], 25: 11 185,49 $63/1D [1C], 26: 12 112,188 $17/2E [05], 27: 12 128,90 $56/79 [34], 28: 12 240,74 $56/79 [34], 29: 13 16,172 $17/2E [05], 30: 13 111,42 $56/79 [34], 31: 13 113,216 $B6/74 [84], 32: 13 176,188 $17/2E [05], 33: 13 240,42 $56/79 [34], 34: 14 80,58 $56/79 [34], 35: 14 160,42 $56/79 [34], 36: 14 160,155 $50/72 [31], 38: 15 48,129 $63/1D [1C], 39: 15 144,33 $63/1D [1C], 40: 16 104,49 $63/1D [1C], 41: 16 168,144 $BD/90 [35], 42: 16 216,152 $B6/73 [82], 44: 18 2,64 $68/92 [61], 45: 18 4,128 $68/92 [61], 48: 18 96,144 $2B/56 [14], 49: 18 150,96 $68/92 [61], 50: 18 151,128 $68/92 [61], 51: 18 152,168 $2E/52 [21], 52: 19 48,144 $2B/56 [14], 53: 19 128,64 $68/92 [61], 54: 19 129,112 $68/92 [61], 55: 19 144,176 $2B/56 [14], 56: 19 224,80 $68/92 [61], 57: 19 225,112 $68/92 [61], 58: 20 144,160 $2B/56 [14], 59: 20 174,80 $68/92 [61], 60: 20 175,112 $68/92 [61], 61: 20 240,144 $2B/56 [14], 62: 21 32,48 $68/92 [61], 63: 21 33,96 $68/92 [61], 64: 21 34,64 $68/92 [61], 65: 21 184,128 $2B/56 [14], 66: 22 48,88 $B6/78 [83], 67: 23 96,168 $2E/52 [21], 68: 23 97,32 $68/92 [61], 69: 23 136,64 $68/92 [61], 70: 23 192,96 $68/92 [61], 71: 24 16,32 $68/92 [61], 72: 24 17,64 $68/92 [61], 73: 24 136,128 $68/92 [61], 74: 24 160,200 $2E/52 [20], 75: 25 24,24 $B6/72 [81], 76: 25 64,88 $2E/52 [22], 77: 25 80,200 $2E/52 [22], 78: 25 192,144 $2E/52 [26], 79: 26 80,152 $22/07 [80], 80: 27 144,168 $B6/76 [86], 81: 27 176,184 $B6/74 [84], 82: 29 32,106 $50/72 [31], 83: 29 176,122 $68/92 [61], 84: 29 240,48 $68/92 [61], 85: 30 16,154 $50/72 [31], 86: 30 64,74 $50/72 [31], 87: 30 112,32 $68/92 [61], 88: 30 144,138 $68/92 [61], 89: 31 120,90 $68/92 [61], 90: 31 121,154 $50/72 [31], 91: 33 216,0 $B3/10 [62].

## 6. Stage 3: Gyro Man (bank 0x03, music 0x05)

Initial BG CHR R0/R1 = 0x8C / 0x8E (stage $A980/$A981; files 0x63010, 0x63810). Sprite palettes at start: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 23 / 0F 0F 20 26. Screens: 28. Boss door data: open fixed $D249 (8 bytes, file 0x3D259), close fixed $D2C0 (5 bytes, file 0x3D2D0), no-close screen 0.

| room | screens | desc | scroll | $A968 | door | back | layouts | pal record | BG palette on entry | pal-anim | SP2 / SP3 | R0 / R1 | CHR anim |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-0 | 0x20 | h-scroll | 0x18 |  |  | 0 | #24 | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 23 / 0F 0F 20 26 | $8C / $8E | R1 ($EB) 0x8E/0xFC/0xFE every 5 f |
| 1 | 1-1 | 0x20 | h-scroll | 0x18 |  |  | 1 | #24 | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 23 / 0F 0F 20 26 | $8C / $8E | R1 ($EB) 0x8E/0xFC every 5 f |
| 2 | 2-4 | 0x22 | h-scroll | 0x1A |  |  | 2 3 4 | #26 | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 16 / 0F 0F 20 23 | $8C / $8E | R1 ($EB) 0x8E/0xFC every 5 f |
| 3 | 5-5 | 0x80 | v-scroll up | 0x20 |  |  | 5 | #32 | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 15 / 0F 0F 20 23 | $8C / $8E | R1 ($EB) 0x8E/0xFC every 5 f |
| 4 | 6-9 | 0xA3 | h-scroll | 0x19 |  |  | 6 7 8 9 | #25 | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 16 / 0F 0F 20 27 | $8C / $8E | R1 ($EB) 0x8E/0xFC every 5 f |
| 5 | 10-10 | 0x80 | v-scroll up | 0x1A |  |  | 10 | #26 | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 16 / 0F 0F 20 23 | $8C / $8E | R1 ($EB) 0x8E/0xFC every 5 f |
| 6 | 11-13 | 0xA2 | h-scroll | 0x38 |  |  | 11 12 13 | #56 | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 16 / 0F 0F 20 26 | $8C / $8E | R1 ($EB) 0x8E/0xFC/0xFE every 5 f |
| 7 | 14-14 | 0x80 | v-scroll up | 0x25 |  |  | 14 | #37 | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 26 / 0F 0F 25 15 | $8C / $8E | R1 ($EB) 0x8E/0xFC/0xFE every 5 f |
| 8 | 15-18 | 0xA3 | h-scroll | 0x1B |  |  | 15 16 17 18 | #27 | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 26 / 0F 0F 20 2B | $8C / $8E | R1 ($EB) 0x8E/0xFC/0xFE every 5 f |
| 9 | 19-19 | 0x20 | h-scroll | 0x00 |  |  | 19 | - | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 26 / 0F 0F 20 2B | $8C / $8E | R1 ($EB) 0x8E/0xFC/0xFE every 5 f |
| 10 | 20-20 | 0x80 | v-scroll up | 0x00 |  |  | 20 | - | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 26 / 0F 0F 20 2B | $8C / $8E | R1 ($EB) 0x8E/0xFC/0xFE every 5 f |
| 11 | 21-21 | 0xA0 | h-scroll | 0x00 |  |  | 21 | - | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 26 / 0F 0F 20 2B | $8C / $8E | R1 ($EB) 0x8E/0xFC/0xFE every 5 f |
| 12 | 22-24 | 0x22 | h-scroll | 0x1C |  |  | 22 23 24 | #28 | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 27 / 0F 0F 20 2A | $8C / $8E | R1 ($EB) 0x8E/0xFC/0xFE every 5 f |
| 13 | 25-25 | 0x60 | h-scroll | 0x09 |  |  | 25 | #9 | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 27 / 0F 0F 20 16 | $8C / $8E | R1 ($EB) 0x8E/0xFC/0xFE every 5 f |
| 14 | 26-26 | 0x20 | h-scroll | 0x80 | Y |  | 26 | - | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 27 / 0F 0F 20 16 | $8C / $8E | R1 ($EB) 0x8E/0xFC/0xFE every 5 f |
| 15 | 27-27 | 0x20 | h-scroll | 0xB6 | Y |  | 27 | #54 | 21 30 28 0F / 21 30 2B 0F / 21 30 27 0F / 21 30 3C 2C | -- -- -- 0x81 | 0F 0F 20 26 / 0F 0F 20 29 | $8C / $8E | R1 ($EB) 0x8E/0xFC/0xFE every 5 f |

Pal-anim program 0x81 ($DD27): 4 frames, every 9 frames: id 5 30 3C 2C, id 6 30 30 3C, id 7 30 30 30, id 6 30 30 3C. index is incremented before use: the first frame shown is sequence[1], then wraps to [0]

Warps: none.

Checkpoints (bank 17 $9169 + 6*stage): cp1 at screen 15 (room 8, $68 value 6); cp2 at screen 26 (room 14, $68 value 6).

Spawn-list commands: #0 scr 0 x 0 0xD0: bg_chr_anim program 0x80: R1 ($EB) banks 0x8E/0xFC/0xFE every 5 frames ($DDBB); #2 scr 1 x 128 0xD1: bg_chr_anim program 0x81: R1 ($EB) banks 0x8E/0xFC every 5 frames ($DDC1); #26 scr 10 x 0 0xD1: bg_chr_anim program 0x81: R1 ($EB) banks 0x8E/0xFC every 5 frames ($DDC1); #31 scr 11 x 0 0xD0: bg_chr_anim program 0x80: R1 ($EB) banks 0x8E/0xFC/0xFE every 5 frames ($DDBB).

Collision nibbles used (metatile quadrants over all screens): 0x00: 4044, 0x01: 1537, 0x02: 71, 0x03: 33, 0x04: 8, 0x06: 1425, 0x0F: 50.

Objects (index: screen x,y $type/sub [code]):

1: 1 128,128 $0A/00 [48], 3: 2 208,160 $2B/56 [14], 4: 3 79,56 $66/1C [36], 5: 3 112,128 $2B/56 [14], 6: 3 224,56 $66/1C [36], 7: 3 240,160 $2B/56 [14], 8: 4 48,128 $2B/56 [14], 9: 4 160,80 $66/1C [36], 10: 4 176,48 $66/1C [36], 11: 4 240,80 $2B/56 [14], 12: 5 49,134 $3D/06 [2F], 13: 5 112,166 $3D/06 [2E], 14: 5 160,88 $B6/76 [86], 15: 6 232,72 $68/92 [61], 16: 6 240,24 $68/92 [61], 17: 7 96,72 $B6/74 [84], 18: 7 160,112 $5D/AE [39], 19: 8 49,184 $B6/78 [83], 20: 8 208,200 $2E/52 [20], 21: 8 240,24 $68/92 [61], 22: 9 8,24 $68/92 [61], 23: 9 16,184 $2E/52 [20], 24: 9 64,120 $2E/52 [23], 25: 9 224,32 $68/92 [61], 27: 10 32,176 $66/1C [36], 28: 10 64,102 $3D/06 [2D], 29: 10 65,32 $66/1C [36], 30: 10 240,80 $66/1C [36], 32: 13 32,100 $64/96 [1D], 33: 13 64,32 $68/92 [61], 34: 13 112,176 $68/92 [61], 35: 13 128,36 $64/96 [1D], 36: 13 208,164 $64/96 [1D], 37: 13 224,96 $68/92 [61], 38: 14 32,132 $20/39 [0C], 39: 16 24,88 $12/2F [01], 40: 16 40,104 $12/2F [01], 41: 16 56,120 $12/2F [01], 42: 17 96,24 $12/2F [01], 43: 17 208,40 $12/2F [01], 44: 17 216,215 $B6/7C [8B], 45: 18 72,40 $12/2F [01], 46: 18 88,56 $12/2F [01], 47: 19 128,128 $0B/62 [49], 48: 22 120,80 $54/77 [33], 49: 22 208,88 $54/77 [33], 50: 23 40,80 $54/77 [33], 51: 23 176,128 $54/77 [33], 52: 24 80,96 $54/77 [33], 53: 24 144,64 $54/77 [33], 54: 24 216,144 $54/77 [33], 55: 25 208,180 $64/96 [1D], 56: 27 216,0 $B3/0D [64].

## 7. Stage gimmicks

Fork notes, each traced in code. For each: how MM5 does it and how far MM6's engine has it.

### gravity_flip

- **stage**: 0
- **source**: zones types $06/$07/$08 (05:A000/A035); $AF flag; player gravity fixed E7B7 (E872 path when $AF), E9E1; camera 1E:CD33; pit death 1F:E003-E041; reset 1F:F406-F417; player code bank 1B ($809D-$84E9, $8836, $95FA-$9613 read $AF)
- **rule**: Global flag $AF (0 normal, 1 flipped) + player flags $0528 bit6 (vflip: OAM vertical flip, y offsets mirrored as $F8-dy in the sprite builder) are set by the switch zones $06/$07/$08 while the player stands in them (side of a vertical line or above/below a horizontal line; sound $3F only when $AF changes). Player physics (E7B7 with X=0): when $AF != 0 it uses E872: yvel += $A1 each frame (gravity 0.25 px/f^2 toward the ceiling, terminal +7.00 = 7 px/f upward), "landing" is on ceilings (probe above), landing sets yvel 01.00 (EA29) instead of FF.00; the player code in bank 1B inverts jump/ladder handling (not fully traced). Camera/screen transitions (1E:CD33): normally y >= $E8 moves down a screen and y < $08 moves up only while climbing ($30==3) or with $37 set; when flipped, y < $08 always moves UP (the player falls upward through the room descriptors flagged $80, e.g. Gravity rooms 2,3 $A1), and y >= $E8 moves down only while climbing. Pit death (1F:E003): normally when the player goes below the screen; when flipped, when he goes above it (y_screen negative): state 7, sound $1D, music $F0. $AF and bit6 are cleared at stage/life start (1F:F406-F417) and by player code 1B:8836 (teleport/ladder exit, uncertain which). 1F:E440 toggles bit6 and $AF from a controller-2 input path (debug, uncertain). Enemies follow the player's state themselves: $36 and $28 compare their own flags bit6 with the player's and turn over (and $36 travels floor<->ceiling); $29 falls toward the side its pod faces; other Gravity enemies ignore it. Gravity Man's own flip (bank $0A code at 0A:A129/A2B7 writes $AF) is R3's. MM6: no gravity flip in MM6's engine as far as known (MM6 objects have a vflip flag bit7 in $03B7 for drawing only; no inverted player physics); the crossover would need its own player-gravity inversion.

### gravity_bg_anim

- **stage**: 0
- **source**: 1E:DEF9-DF18 (main loop)
- **rule**: Stage 0 only: each frame BG CHR R0 ($EA) is set from $DF4F[y] ($80,$F4,$F6,$F2): y = ($9D>>3)&3 (cycles every 8 frames, 32-frame loop) in rooms whose $DF53[room] is 0, or y = (camera x $FC >> 1) & 3 (follows the scroll) in rooms 2 and 3 ($DF53 = $FF). (Found while tracing; R1 owns the room/CHR section.)

### wave_pipes

- **stage**: 1
- **source**: 0A:A69F, 1B:862E, 1B:$8F0B
- **rule**: type $05 trigger puts player in state $0B: behind BG, 4 px/f along waypoint table, sound $1F per turn, exit with yvel FC.00

### wave_bubble_platforms

- **stage**: 1
- **source**: 05:A2EA/A216/A284
- **rule**: type $0E spawns rising one-way bubble platforms type $0D every 81 f, pop on ceiling or 30 f after being stood on

### wave_water_spout

- **stage**: 1
- **source**: 1D:AB3F
- **rule**: type $27 rises when player within 32x24, unshootable

### wave_jetski_autoscroll

- **stage**: 1
- **source**: fixed $C9DD, 05:A4AC, 1B:83DF/8696/86E3
- **rule**: rooms 8 (scr14-35) and 10 (scr37-63): IRQ index 4, player x+=3/f, camera 3 px/f, parallax $78+=1 $79+=2; stops at fine x 0 on screens $23/$3F; jet ski player state 4

### wave_irq_parallax

- **stage**: 1
- **source**: _irq_wave_charge (IRQ index 4)
- **rule**: NMI top band X=$78; IRQ at scanline $9B=$40 sets X=$79, next latch $7A=$4F, then normal camera X: three-band parallax

### wave_palette_anim

- **stage**: 1
- **source**: fixed D07F, spawn cmds $C8/$C9/$CE/$EA/$EB
- **rule**: room $29 -> pal-anim $8A/$8B/$8C, room $2A -> $8D/$8E/$8F; $C8 slot0 prog $89, $C9 prog $90, $EB prog $91; $CE BG pal row1 [20 27 18], $EA row3 [10 00 08]; init $A998 [0,0,$89,0]

### wave_midboss_bg

- **stage**: 1
- **source**: 03:A4CF
- **rule**: mid-boss $44 drawn as BG via IRQ index 5 split; scroll X/Y follow object position

### stone_drop_lifts

- **stage**: 2
- **source**: type $2E (1C:9649), platform scan fixed $ED8F/$EDF6
- **rule**: Spawn flags $89: bit0 one-way platform (the player lands on it only while falling; fixed $ED8F scans flags bit0/bit1 of slots $17..$01, push clamped to 8 px), bit3 wide despawn margin. The spawn code (kept in $0510) selects the path: c = code & 7; travel time $0468 = $96D4[c & 1] = 64 frames (even c) / 56 frames (odd c); direction angle c*2 with F470 speed row $08 = 2.0 px/f (diagonals 1.414,1.414). Codes in the lists: $20 up, $21 up-right, $22 right, $23 down-right, $26 left. WAIT (1C:966A): still until the player stands on it (player state $30 == 0 and EF87 overlap with its box shifted 1 px up). MOVE (1C:9683): raw move along the vector every frame (EA65+EA86, no terrain), hflip cleared; while the player stands on it the player is carried horizontally ($39 = dir, $3A/$3B = xvel: the player's conveyor variables). After the travel time: 30 frames still ($0480 = 30), then entity_stop_y (yvel FF.00) and FALL (1C:96D0): raw y move + gravity 0.25 px/f^2, no terrain, until it leaves the screen.

### stone_spawn_commands

- **stage**: 2
- **source**: 1B:990A command handler (tables 1B $9DB2/$9DE2/$9E12/$9E56)
- **rule**: Stone list commands: #37 scr 15 $EF = BG CHR R0=$88 R1=$8A; #43 scr 17 $C6 = BG palette row 1 colours [19,09,06]; #46 scr 18 $D6 = row 2 [20,26,16]; #47 scr 18 $C7 = row 1 [1C,0C,05] (decoded from the 1B tables; R1 owns the generic decode).

### stone_no_breakable_blocks

- **stage**: 2
- **source**: stage 2 spawn list
- **rule**: No breakable/crumbling-block object type is placed in Stone Man's list; the stage-specific moving terrain is the $2E drop lift. Any crumbling effect must come from collision types in the metatile attributes (R1 checks). Eddie ($22) is the other stage-specific object.

### gyro_lift_A

- **stage**: 3
- **source**: type $0A bank $0A:$A408; IRQ $99=2 line $BF
- **rule**: BG vertical scroll $FA moves at up to 4 px/f while IRQ split keeps lower strip static; parallax sprites at 2x

### gyro_lift_B

- **stage**: 3
- **source**: type $0B bank $05:$A0E3; fixed LCF5D tables $D0CC/$D0DC/$D0EC
- **rule**: solid platform rising 0.5 px/f across screens $14->$15->$1D streaming rows; then room $29->$2B

### bg_chr_animation

- **stage**: 3
- **source**: spawn cmds $D0/$D1 -> $05D0=$80/$81; fixed DB97, program index $DDB3 -> $DDBB
- **rule**: prog0 R1 banks $8E,$FC,$FE every 5 frames; prog1 R1 $8E,$FC every 5. Gyro list: #0 scr0 D0, #2 scr1 D1, #26 scr10 D1, #31 scr11 D0

## 8. Enemy types

Damage columns use R4's weapon ids: B buster (table value is a gate: nonzero = 1, 3 with a full charge), Water, Gyro, Crystal, Napalm, Arrow, Stone, Gravity, Charge, Star, Beat (bank $0C). Value = raw table byte; bit7 ($80+) with Water / Star = destroyed outright, otherwise damage = value & $7F. 0 = tink when shootable. contact = damage to Mega Man on touch (1C:$85C3). Ranges: contact [dx, dy] limits, weapon [dx, dy] buster limits (hitbox = 2 x weapon). Frames: art as stored (hflip mirrors as -8-x); tiles are CHR-ROM file offsets.

### $05 pipe entrance trigger

- stages [1]; routine 0x0A:$A69F (file 0x146AF; fork: 0A:A69F); anim bank 0x12
- hp 0; contact 0; shape 0x00 (no contact, not shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags 0x00 (none); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 1 code 0x41: flags 0x00, shape 0x00, sub 0x00, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: On player overlap: player x,y = object, player flags bit4 (behind BG), delete self, player state $30=$0B, xvel=yvel=4.00, dir right; path index $0468 = 0 if player y==$90 else $20. Player state $0B (1B:862E): sub 7, raw move 4 px/f by dir, waypoints 1B:$8F0B [x screen,x,y,new dir]; sound $1F at each turn. Path0: (3,$B0,$90)->down,(4,$B0,$30)->left,(4,$30,$30)->down,(4,$30,$50)->right,(4,$50,$50)->down,(4,$50,$70)->right,(4,$70,$70)->down,(4,$70,$A8)->exit. Path1: (3,$D0,$70)->down,(4,$D0,$70)->left,(4,$B0,$70)->down,(4,$B0,$B0)->right,(4,$D0,$B0)->down,(5,$D0,$38)->exit. Exit: bit4 cleared, state 0, xvel 1.297, yvel FC.00.
- timing: {"speed": 4.0}
- sounds: ["1F"]
- gimmick: wave_pipes
- MM4: None; MM6: None
- uncertain: ["dir codes 4=down? (bit2 down per EA86) - path1 vertical dir after (4,$D0,$B0) ends going up to y $38 so dir byte semantics partly inferred", "type $04 (0A:A676) is a sibling trigger -> player state 9 (other stage)"]

### $06 gravity switch zone, vertical boundary: player right of it = FLIPPED, left = normal

- stages [0]; routine 0x05:$A000 (file 0x0A010; fork: 05:A000); anim bank 0x12
- hp 0; contact 0; shape 0x04 (no contact, not shootable (size index $04)) contact [16, 60] weapon [11, 50] hitbox [22, 100]; spawn flags 0x00 (none); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 0 code 0x42: flags 0x00, shape 0x04, sub 0x00, hp 0, xvel 1.00; stage 0 code 0x44: flags 0x00, shape 0x02, sub 0x62, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Gravity switch zone. Spawn codes $42 (type $06, sub $00 = invisible, shape $04), $43 ($07, sub 0, shape $04), $44 ($06, sub $62 = visible anim, shape $02), $45 ($07, sub 0, shape $02), $46 ($08, sub 0, shape $03); flags $00, hp 0, never killed. Code in Charge Man's stage bank 05 (mapped at $A000 while it runs). Each frame, only while the player overlaps its shape box (EF87; the zone must be on screen, flags bit7): type $06: new player flags bit6 = $40 and new $AF = 1 (table $A066[type] / $A068[type]); if the player x < zone x (player on the left) both are inverted (bit6 cleared, $AF = 0). If the new $AF differs from the old one: $AF = new and sound $3F (gravity_switch). The player flags bit6 (vflip) is written every overlapping frame.
- states: zone [anim 00/62] sub 0 = invisible
- sounds: ["3F"]
- gimmick: gravity_flip
- MM4: None; MM6: none
- anims: 0x62 $BD17 1 x 9 f ids [39], CHR 1K [4]

### $07 gravity switch zone, vertical boundary: player right of it = normal, left = FLIPPED

- stages [0]; routine 0x05:$A000 (file 0x0A010; fork: 05:A000); anim bank 0x12
- hp 0; contact 0; shape 0x04 (no contact, not shootable (size index $04)) contact [16, 60] weapon [11, 50] hitbox [22, 100]; spawn flags 0x00 (none); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 0 code 0x43: flags 0x00, shape 0x04, sub 0x00, hp 0, xvel 1.00; stage 0 code 0x45: flags 0x00, shape 0x02, sub 0x00, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Gravity switch zone. Spawn codes $42 (type $06, sub $00 = invisible, shape $04), $43 ($07, sub 0, shape $04), $44 ($06, sub $62 = visible anim, shape $02), $45 ($07, sub 0, shape $02), $46 ($08, sub 0, shape $03); flags $00, hp 0, never killed. Code in Charge Man's stage bank 05 (mapped at $A000 while it runs). Each frame, only while the player overlaps its shape box (EF87; the zone must be on screen, flags bit7): type $07: new bit6 = 0, $AF = 0 when the player x >= zone x; inverted (bit6 = $40, $AF = 1) when the player is left of it. Sound $3F on change.
- states: zone [anim 00] invisible
- sounds: ["3F"]
- gimmick: gravity_flip
- MM4: None; MM6: none

### $08 gravity switch zone, horizontal boundary: player above = FLIPPED, below = normal

- stages [0]; routine 0x05:$A035 (file 0x0A045; fork: 05:A035); anim bank 0x12
- hp 0; contact 0; shape 0x03 (no contact, not shootable (size index $03)) contact [120, 20] weapon [115, 10] hitbox [230, 20]; spawn flags 0x00 (none); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 0 code 0x46: flags 0x00, shape 0x03, sub 0x00, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Gravity switch zone. Spawn codes $42 (type $06, sub $00 = invisible, shape $04), $43 ($07, sub 0, shape $04), $44 ($06, sub $62 = visible anim, shape $02), $45 ($07, sub 0, shape $02), $46 ($08, sub 0, shape $03); flags $00, hp 0, never killed. Code in Charge Man's stage bank 05 (mapped at $A000 while it runs). Each frame, only while the player overlaps its shape box (EF87; the zone must be on screen, flags bit7): type $08 (05:A035): player y >= zone y -> bit6 cleared, $AF = 0 (normal); player y < zone y -> bit6 = $40, $AF = 1 (flipped). Sound $3F on change.
- states: zone [anim 00] invisible
- sounds: ["3F"]
- gimmick: gravity_flip
- MM4: None; MM6: none

### $0A Gyro lift shaft controller (scroll-lift A)

- stages [3]; routine 0x0A:$A408 (file 0x14418; fork: bank $0A:$A408); anim bank 0x12
- hp 0; contact 0; shape 0x02 (no contact, not shootable (size index $02)) contact [16, 116] weapon [11, 106] hitbox [22, 212]; spawn flags 0x00 (none); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 3 code 0x48: flags 0x00, shape 0x02, sub 0x00, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Invisible controller (Gyro screen 1, spawn code $48, shape $02). Init: $74=$FF so fixed E2E7 draws 10 parallax sprites (tile $A8, attr $21 behind BG, sprite CHR $EE=$28; x=$04 and $F4; y=$28/$58/$88/$B8/$E8 minus $76); $75=$76=0. Waits until player x >= $80. Then $1E=$80,$55=$80,$23=$1C (full-nametable redraw of layout screen $1C via fixed DA31 job). When $1E==0: yvel=0, FFB7(0) (MMC3 mirroring vertical), IRQ $9B=$BF,$99=2 (gyro split: below scanline 191 shows nametable $2300 rows static = lift floor), inc $FD, $0468=$68, sound $31. State A459: yvel += $10/256 per frame up to 4.00; hold 104 frames ($68); sound $32; state A484: yvel -= $10/256 to 0, then 1.00 px/f until $FA==0 -> $55=0, FFB7(1), delete. Each frame $FA (screen y scroll) -= yvel (wraps mod 240) and $75/$76 -= 2*yvel (parallax at twice speed). Net effect: rising-lift illusion; player stands on static IRQ strip while BG shaft repeats.
- timing: {"trigger_player_x": "$80", "accel_per_frame": "0x10/256 px/f^2", "max_speed": "4.00 px/f", "hold_frames": 104, "final_speed": "1.00 px/f until scroll y 0"}
- states: wait_x [anim None] player x<$80; redraw [anim None] wait $1E==0; A459 accel [anim None] ; hold [anim None] 104 f; A484 decel [anim None] ; settle [anim None] 1 px/f to $FA=0, delete
- sounds: ["$31 lift start", "$32 lift decel"]
- gimmick: gyro_lift_A
- MM4: None; MM6: none (MM6 has IRQ splits; emulate with split layer §10 + BG scroll)
- uncertain: ["exact IRQ handler semantics named _irq_gyro_dark4 taken from label, not fully traced"]

### $0B Gyro elevator platform (scroll-lift B)

- stages [3]; routine 0x05:$A0E3 (file 0x0A0F3; fork: bank $05:$A0E3); anim bank 0x12
- hp 0; contact 0; shape 0x02 (no contact, not shootable (size index $02)) contact [16, 116] weapon [11, 106] hitbox [22, 212]; spawn flags 0x00 (none); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 3 code 0x49: flags 0x00, shape 0x02, sub 0x62, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Gyro screen 19, code $49, shape $02. Init $74=$FF,$46=$FF. Waits contact overlap (EF87, shape 2: |dx|<16,|dy|<116). Then $FB=0, FFB7(0), $1E=$80,$23=$1D, shape 3, y=$C8, flags|=2 (solid platform). When $1E==0: IRQ index 2 line $BF, $25=$1D, $24=$14. State A141: $FA -= 0.5 px/f (sub-step $80), $76=$FA; fixed LCF5D (stage 3: $D0CC[3]=$29 room, $D0DC=$16, $D0EC=$1D) streams rows upward of screens $14,$15 then $1D (clears $0680-$06BF when switching to $1D). When $FA==0 and $24==$1D: $24=$16, room $29->$2B, $28=1, $F9=$15, player screen=$15, FFB7(1), PC $A18F (RTS idle).
- timing: {"speed": "0.5 px/f", "distance": "2 screens (~960 frames)"}
- states: wait_touch [anim None] ; redraw [anim None] ; A141 rise [anim None] ; A18F idle [anim None] forever
- gimmick: gyro_lift_B
- MM4: None; MM6: none; needs custom scroll + split
- anims: 0x62 $BD17 1 x 9 f ids [39], CHR 1K [4]

### $0E bubble platform spawner

- stages [1]; routine 0x05:$A2EA (file 0x0A2FA; fork: 05:A2EA); anim bank 0x12
- hp 0; contact 0; shape 0x00 (no contact, not shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags 0x00 (none); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 1 code 0x4A: flags 0x00, shape 0x00, sub 0x00, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Placed at scr 8/9/10 (x128, y176/240). Start index from $A371[screen] (scr8->0, 9/10->2). First spawn after 80 f, then every 81 f spawns type $0D at parent y, cycling i 0..4: sub [$65,$63,$65,$65,$63], x px [$E8,$B8,$88,$58,$28], shape [$05,0,$05,$05,0], PC [A284,A216,A284,A284,A216]; shape-0 kind starts at anim phase 4 if screen != 8.
- timing: {"first": 80, "period": 81}
- child $0D sub 63/64/5C/84: spawn kind A (PC 05:A216); velocity yvel 0.50 up; behaviour wait until anim phase 4 then sub $64, y-=20, one-way platform (flags+1), rises probe $18; on ceiling -> sub $84 and becomes type $01 pop effect; rider (EF87 at y-1, >=16 px below player) -> $37=slot, sub $5C; shape 00; src 05:A216
- child $0D sub 65/66/5D: spawn kind B (PC 05:A284); velocity yvel 1.00 up; behaviour sub $66, y-=4, one-way platform, probe $14; solid hit -> pop (type $01 sub $5D); stood on (>=8 px) pops 30 f later; shape 05; src 05:A284
- gimmick: wave_bubble_platforms
- MM4: None; MM6: None
- uncertain: ["fixed LD04F moves $0D during vertical transitions (y+=3.5/f, delete y>=$F0)"]

### $12 Gyro flyer that drops on player (Kouker-like dive)

- stages [3]; routine 0x1C:$901B (file 0x3902B; fork: 1C:$901B); anim bank 0x12
- hp 1; contact 4; shape 0xC0 (contact, shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 1, Napalm 1, Arrow 1, Stone 1, Gravity 1, Charge 1, Star 1, Beat 1
- spawn: stage 3 code 0x01: flags 0x00, shape 0xC0, sub 0x2F, hp 1, xvel 1.20 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Screens 16-18, code $01 sub $2F shape $C0 hp1 vel idx2. Flies horizontally raw (EA65) at spawn xvel. When ECC2 16-dir angle to player is 7 or 9 (just below-diagonal): PC $9038 stop, sub $30. When anim phase 2 and var3==8: PC $905D, shape $CC, yvel FF.00, sound $3B, then raw fall with gravity (E968), no terrain, until offscreen.
- states: fly [anim $2F] EA65; stop [anim $30] angle 7/9; drop [anim $30] E968 gravity, shape $CC
- sounds: ["$3B"]
- MM4: None; MM6: None
- anims: 0x2F $BC0D 2 x 3 f ids [87, 88], CHR 1K [19]; 0x30 $BC11 3 x 9 f ids [87, 89, 90], CHR 1K [19]
- uncertain: ["name guessed"]

### $17 ledge-careful walker (Stone; name not identified)

- stages [2]; routine 0x1C:$8F5D (file 0x38F6D; fork: 1C:8F5D); anim bank 0x12
- hp 2; contact 3; shape 0xD1 (contact, shootable (size index $11)) contact [16, 16] weapon [11, 6] hitbox [22, 12]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 2, Crystal 2, Napalm 2, Arrow 2, Stone 1, Gravity 1, Charge 1, Star 1, Beat 2
- spawn: stage 2 code 0x05: flags 0x00, shape 0xD1, sub 0x2E, hp 2, xvel 2.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: WALK (1C:8F5D): every frame yvel = 1.004 (sub 01, px 01) and terrain-checked downward move (E747 probe $0B, constant 1 px/f fall, no acceleration). Then the tile type under the leading foot ($48 if facing left, $49 if facing right, from that probe) must be solid (bit4): then terrain-checked horizontal move (EA3F probe $0C) at the spawn xvel 2.00 px/f (velocity index 3). If there is no floor ahead or it hits a wall: WAIT (1C:8F8D) 30 frames ($1E) standing, then turn round (EC4A) and walk again. No attack.
- timing: {"walk_speed": 2.0, "fall_speed": 1.0, "pause_at_edge": 30}
- states: walk [anim 2E] ; pause [anim 2E] anim keeps running
- MM4: None; MM6: None
- anims: 0x2E $BC07 4 x 5 f ids [84, 85, 86, 85], CHR 1K [50]

### $1F floating mine/buoy (jet-ski section)

- stages [1]; routine 0x1C:$90FA (file 0x3910A; fork: 1C:90FA (RTS)); anim bank 0x12
- hp 3; contact 4; shape 0xC0 (contact, shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 1 code 0x0B: flags 0x00, shape 0xC0, sub 0x35, hp 3, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: No AI: static animated object on the water surface (y 140) in the jet-ski autoscroll; touch damage only, shootable hp 3.
- states: static [anim 35] 3x5f
- gimmick: wave_jetski_autoscroll
- MM4: None; MM6: None
- anims: 0x35 $BC31 3 x 5 f ids [108, 109, 110], CHR 1K [21]
- uncertain: ["name"]

### $20 Power Muscler (big hopping robot; sound $36 power_muscler)

- stages [0, 3]; routine 0x1C:$9264 (file 0x39274; fork: 1C:9264); anim bank 0x12
- hp 13; contact 8; shape 0xEE (contact, shootable (size index $2E)) contact [24, 36] weapon [19, 26] hitbox [38, 52]; spawn flags 0x08 (bit3 wide despawn (48 px)); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 4, Crystal 2, Napalm 4, Arrow 3, Stone 1, Gravity 1, Charge 1, Star 3, Beat 4
- spawn: stage 0 code 0x0C: flags 0x08, shape 0xEE, sub 0x39, hp 13, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: WAIT (1C:9264): var1=$3C (60) frames with the anim held (var3=0), then JUMP (1C:9278): xvel 1.C4 (1.766 px/f), yvel 5.A8 (+5.656, up), face the player (EC16+EC30), PC=$92A1, anim phase 1 (held). AIRBORNE (1C:92A1): each frame ECC2 = 16-way angle to the player; if it is exactly 8 (player in the narrow cone straight below: |dx| < about |dy|/4) -> STOMP. Else E7B7 gravity+floor move (probe $0F, gravity 0.25 px/f^2) -> landed -> LAND; and EA3F terrain-checked horizontal move (probe $12); a wall turns it round (EC4A). STOMP (1C:92CF): hangs in the air (anim held) with timer $0480=10: when the timer value is 4 it spawns an effect type $01 sub $3B at its position (type $01 = RTS, anim only); when the timer ends yvel = 4.00 and it drops with E747 (terrain-checked downward move by |yvel| = 4 px/f, no gravity) until it lands. LAND (1C:9307): sub $3A, sound $36, PC=$931B; when the anim reaches phase 3 at var3 4 -> sub $39, var1=$2A (42) -> WAIT (so later waits are 42 frames).
- timing: {"first_wait": 60, "wait": 42, "jump_xvel": 1.766, "jump_yvel": 5.656, "gravity": 0.25, "stomp_hang": 10, "stomp_speed": 4.0}
- states: wait/jump [anim 39] phase 0 standing, phase 1 airborne (held); land [anim 3A] 4+ phases; stomp effect [anim 3B] type $01 child
- child $01 sub 3B: spawn EAA4 at parent position, 4 frames before the stomp drop; velocity none; behaviour type $01 routine 1C:8A63 = RTS: plays anim $3B, despawns when the anim reaches id 0; shape as slot (not set); hp 0; src 1C:92DE-92EE
- sounds: ["36"]
- MM4: None; MM6: none known (Power Muscler is not in MM6)
- anims: 0x39 $BC43 2 x 9 f ids [119, 120], CHR 1K [24]; 0x3A $BC47 4 x 5 f ids [119, 126, 119, 126], CHR 1K [24]
- uncertain: the stomp effect anim content

### $22 Eddie (Flip-Top): walks, drops a random item, flies away (Stone)

- stages [2]; routine 0x1D:$ACC2 (file 0x3ACD2; fork: 1D:ACC2); anim bank 0x16
- hp 0; contact 0; shape 0x00 (no contact, not shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags 0x84 (bit7 skip initial facing flip (EC30 not called); bit2 inert (not drawn / no contact)); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 2 code 0x80: flags 0x84, shape 0x00, sub 0x07, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Spawn flags $84 (inert) - cleared at init. If $5D != 0 (an Eddie item was already collected, see $57) it deletes itself. WALK (1D:ACDB): gravity+floor (E7B7 probe $21); on the floor terrain-checked horizontal move (EA3F probe $28) at the spawn xvel 1.00 px/f (velocity index 0), turning at walls. When |dx| < 32: sub $08, PC $AD02. OPEN (1D:AD02), on frames with var3 == 8: phase 3 -> item: child type $57 with sub = $ADC4[rand & 7] (rand: $E7 = $E5 + $E7 + C) = $78,$74,$76,$72,$78,$74,$76,$78 (pickup sub-types, same ids as type $B6), shape 0, yvel 4.00 up, xvel 1.00 in Eddie's dir, y - 12, the item inherits Eddie's spawn index ($0438); phase 5 -> sub $07, held 80 frames ($0468=$50), then sub $09; when that anim reaches phase 2 (var3==2): LEAVE (1D:ADB1): yvel starts 0 and accelerates UPWARD by the gravity constant each frame (E9E1: yvel += $A1, cap 7) with E94A up moves; deleted once off the top (y screen != 0).
- timing: {"walk_speed": 1.0, "trigger_dx": 32, "wait_after_item": 80, "item_yvel_up": 4.0, "item_xvel": 1.0}
- states: walk [anim 07] spawn sub; open/give [anim 08] ; closed wait [anim 07] 80 frames; fly off [anim 09] 
- child $57 sub 72/74/76/78 (random): spawn Eddie position, y-12; velocity yvel 4.00 up with gravity, xvel 1.00; behaviour see 57; shape $00; hp 0; src 1D:AD2C-AD7A
- MM4: MM4 has Eddie too (not in MM4 stages 0-3 research); MM6: MM6 Eddie (mm6-lsmmega ai/objects_eddie_ai.bin): same role; MM6 drives it with its own coroutine AI and item ids, so map to MM6 Eddie rather than port
- anims: 0x07 $90EC 4 x 5 f ids [18, 19, 20, 19], CHR 1K [60]; 0x08 $90F2 6 x 9 f ids [19, 19, 21, 22, 22, 22], CHR 1K [60]; 0x09 $90FA 4 x 3 f ids [25, 23, 24, 23], CHR 1K [60]
- uncertain: Item sub-type meanings ($72-$78) belong to the B6 pickup table (documented with the engine/items). $5D reset point not traced (likely stage start / death).

### $23 wall/ceiling-mounted swinging arm hazard (sound teckyun) (name not identified)

- stages [0, 1]; routine 0x1C:$95A8 (file 0x395B8; fork: 1C:95A8); anim bank 0x12
- hp 0; contact 4; shape 0x01 (no contact, not shootable (size index $01)) contact [14, 18] weapon [9, 8] hitbox [18, 16]; spawn flags 0xC8 (bit7 skip initial facing flip (EC30 not called); bit6 vflip; bit3 wide despawn (48 px)); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 0 code 0x0F: flags 0xC8, shape 0x01, sub 0x4C, hp 0, xvel 1.00; stage 0 code 0x0E: flags 0x88, shape 0x01, sub 0x4C, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Indestructible device (spawn shape $01: no contact bit, not shootable, hp 0; codes $0E flags $88, $0F flags $C8 = mounted upside down). Every frame (1C:95A8): when var3==8 in anim phase 9 it toggles hflip (flags bit5) so successive anim cycles swing to the other side; at phase 2 var3 0 it plays sound $38 (teckyun). Damage: it moves its own position temporarily by the phase tables dy=$9635[p] = 52,36,8,8,8,8,8,8,8,36 (added downward when upright, subtracted when vflipped) and dx=$963F[p] = 0,28,44,44,44,44,44,44,44,28 (to the right when hflip set, to the left otherwise), tests the player overlap with its shape (EF87: |dx|<contact table, |dy|<...) and if overlapping calls 1C:82B8 (contact damage to the player from slot X: amount = contact table 1C:$85C3[$23]), then restores the position. So the hurt point travels along the arm tip: below the base at 52 px, swinging out to 44 px sideways 8 px down, and back.
- timing: {"hit_point_dy": [52, 36, 8, 8, 8, 8, 8, 8, 8, 36], "hit_point_dx": [0, 28, 44, 44, 44, 44, 44, 44, 44, 28], "side_switch": "every anim cycle (phase 9)"}
- states: swing [anim 4C] 10 phases looping
- sounds: ["38"]
- MM4: None; MM6: none known
- anims: 0x4C $BCA8 10 x 9 f ids [145, 146, 147, 147, 147, 147, 147, 147, 147, 146], CHR 1K [26]
- uncertain: name; exact anim duration from the descriptor (R1)

### $27 water-spout hazard (rising column)

- stages [1]; routine 0x1D:$AB3F (file 0x3AB4F; fork: 1D:AB3F); anim bank 0x12
- hp 0; contact 4; shape 0x00 (no contact, not shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags 0x80 (bit7 skip initial facing flip (EC30 not called)); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 1 code 0x13: flags 0x80, shape 0x00, sub 0x59, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Hidden (anim held, var3=0) until |dx|<32, |dy|<24 and cooldown $0498=0. Emerge PC AB66 sub $59 (4 phases x3f): when anim var3==2 each phase y -= [8,8,0,0], shape [$9B,$9C,$9C,$9C]. Phase 3 -> PC AB98 sub $95 (4x3f) looped 7 times (counter $0468=7, ~84 f). Then PC ABC8 sub $91 (6x5f): shape $A0, y-=4; per phase at var3==4 y -= [7,1,0,0,0,-28], shape [$A3,$A3,$A3,0,0,0]. Phase 5 -> back to AB3F sub $59, cooldown 60 f. Never shootable (shape bit6 clear).
- timing: {"trigger_dx": 32, "trigger_dy": 24, "rise_loops": 7, "cooldown_frames": 60}
- states: hidden [anim 59] held; emerge [anim 59] rise 16 px; spout [anim 95] x7 loops; retract [anim 91] net y back +20
- gimmick: wave_water_spout
- MM4: None; MM6: None
- anims: 0x59 $BCF4 4 x 3 f ids [221, 222, 223, 224], CHR 1K [18]; 0x95 $BE2D 4 x 3 f ids [225, 226, 227, 228], CHR 1K [18]; 0x91 $BE13 6 x 5 f ids [229, 230, 231, 232, 233, 234], CHR 1K [18]
- uncertain: ["identity as water spout inferred from behaviour/placement", "contact damage per shape from $85C3 table only (4)"]

### $28 ceiling/floor pod that drops one blob at a time and flips with the player's gravity (name not identified)

- stages [0]; routine 0x1C:$9875 (file 0x39885; fork: 1C:9875); anim bank 0x12
- hp 3; contact 4; shape 0xD0 (contact, shootable (size index $10)) contact [14, 24] weapon [9, 14] hitbox [18, 28]; spawn flags 0x80 (bit7 skip initial facing flip (EC30 not called)); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 3, Crystal 2, Napalm 3, Arrow 3, Stone 1, Gravity 1, Charge 1, Star 1, Beat 3
- spawn: stage 0 code 0x12: flags 0x80, shape 0xD0, sub 0x53, hp 3, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Every frame (1C:9875): var3=0 (anim held on its phase). If own flags bit6 (vflip) == player flags bit6: keep one child: if var1 ($0468) holds a slot whose type is still $29 nothing happens; otherwise (F16F free slot) spawn type $29 (shape $C7, hp 1) with EAF5 sub $54 at offset index $0C (0,+20) when upright or $0D (0,-20) when flipped, copy the vflip bit to the child, var1 = child slot. If the vflip bits differ (the player switched gravity): PC=$98D0, anim phase=1, wait until var3 reaches 8 (anim runs), toggle own vflip, back to $9875. Never moves.
- timing: {"child_offset_px": "(0,+20) upright, (0,-20) flipped", "flip_anim_ticks": 8}
- states: hold [anim 53] anim held; flip [anim 53] phase 1, 8 ticks, then vflip toggled
- child $29 sub 54: spawn EAF5 offset $0C (0,+20) or $0D (0,-20); child flags |= parent vflip; velocity upright: yvel FF.00 then gravity (falls); flipped: yvel +1.00 with reverse gravity (falls upward); behaviour see type 29; shape $C7 (contact, shootable); hp 1; src 1C:9896-98CF
- MM4: None; MM6: none known
- anims: 0x53 $BCD7 2 x 9 f ids [159, 160], CHR 1K [27]
- uncertain: name; only one child alive at a time per pod

### $2B stationary cannon with rear armour (Stone, Gyro; name not identified)

- stages [2, 3]; routine 0x1C:$9950 (file 0x39960; fork: 1C:9950); anim bank 0x12
- hp 2; contact 5; shape 0xCC (contact, shootable (size index $0C)) contact [18, 24] weapon [13, 14] hitbox [26, 28]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 1, Napalm 1, Arrow 3, Stone 1, Gravity 1, Charge 1, Star 1, Beat 1
- spawn: stage 2 code 0x14: flags 0x00, shape 0xCC, sub 0x56, hp 2, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Never turns: its dir/flip come from the spawn engine (facing the player at spawn). IDLE (1C:9950): anim held on phase 0, $0480 counts up; at 120 ($78): anim phase 1, shape |= $40 (shootable), PC $996E. FIRE (1C:996E): on the frame var3 == 8 in phase 3 it fires one shot type $2C sub $57 shape $87 at spawn offset $0E (-12,+4) facing left / $0F (+12,+4) facing right, xvel 2.00, same dir; in phase 6 (var3 == 8) back to IDLE with $0480 = 0. ARMOUR (1C:99CB, run while idle and on the other frames of phase 6): unless the selected weapon $32 is 7 (Gravity Hold), if a player shot overlaps it (EFF8) and comes from behind (from the left while it faces right, or from the right while it faces left), its shootable bit is cleared, so that shot tinks; the bit is only set again at the next firing cycle. Shots from the front hit normally (spawn shape $CC is shootable).
- timing: {"fire_cycle": 120, "shot_speed": 2.0}
- states: idle [anim 56] held on phase 0, 120 frames; fire [anim 56] phases 1-6, shot at phase 3
- child $2C sub 57: spawn spawn offset $0E (-12,+4) / $0F (+12,+4) by facing (EAF5); velocity xvel 2.00, dir = parent dir; behaviour raw horizontal flight (1D:8DE2 = JMP EA65), no terrain; shape $87; hp 0; src 1C:999F-99CA
- MM4: None; MM6: None
- anims: 0x56 $BCE8 7 x 9 f ids [174, 175, 176, 176, 176, 176, 175], CHR 1K [32]; 0x57 $BCF1 1 x 9 f ids [177], CHR 1K [32]
- uncertain: The armour test reads only the shot position vs its facing; the exact intent (shield on the back) is inferred.

### $2E drop lift: rides a fixed vector once the player stands on it, pauses, then falls (Stone, Gyro)

- stages [2, 3]; routine 0x1C:$9649 (file 0x39659; fork: 1C:9649); anim bank 0x12
- hp 0; contact 0; shape 0x00 (no contact, not shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags 0x89 (bit7 skip initial facing flip (EC30 not called); bit3 wide despawn (48 px); bit0 one-way platform); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 2 code 0x21: flags 0x89, shape 0x00, sub 0x52, hp 0, xvel 1.00; stage 2 code 0x20: flags 0x89, shape 0x00, sub 0x52, hp 0, xvel 1.00; stage 2 code 0x22: flags 0x89, shape 0x00, sub 0x52, hp 0, xvel 1.00; stage 2 code 0x26: flags 0x89, shape 0x00, sub 0x52, hp 0, xvel 1.00; stage 3 code 0x23: flags 0x89, shape 0x00, sub 0x52, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Spawn flags $89: bit0 one-way platform (the player lands on it only while falling; fixed $ED8F scans flags bit0/bit1 of slots $17..$01, push clamped to 8 px), bit3 wide despawn margin. The spawn code (kept in $0510) selects the path: c = code & 7; travel time $0468 = $96D4[c & 1] = 64 frames (even c) / 56 frames (odd c); direction angle c*2 with F470 speed row $08 = 2.0 px/f (diagonals 1.414,1.414). Codes in the lists: $20 up, $21 up-right, $22 right, $23 down-right, $26 left. WAIT (1C:966A): still until the player stands on it (player state $30 == 0 and EF87 overlap with its box shifted 1 px up). MOVE (1C:9683): raw move along the vector every frame (EA65+EA86, no terrain), hflip cleared; while the player stands on it the player is carried horizontally ($39 = dir, $3A/$3B = xvel: the player's conveyor variables). After the travel time: 30 frames still ($0480 = 30), then entity_stop_y (yvel FF.00) and FALL (1C:96D0): raw y move + gravity 0.25 px/f^2, no terrain, until it leaves the screen.
- timing: {"travel_frames_even_code": 64, "travel_frames_odd_code": 56, "speed": 2.0, "pause_before_fall": 30}
- states: wait [anim 52] ; move [anim 52] ; fall [anim 52] 
- gimmick: stone_drop_lifts
- MM4: like MM4 $2F (ride-on platform that moves once then drops); MM6: MM6 has rideable platforms (flip/drop/jet platforms, MM6_OBJECT_NOTES section 5) but none with this exact path; C-driven platform needed
- anims: 0x52 $BCD1 4 x 5 f ids [158, 157, 156, 155], CHR 1K [28]

### $35 jet-ski section flyer (two codes)

- stages [1]; routine 0x1C:$9D59 (file 0x39D69; fork: 1C:9D59); anim bank 0x12
- hp 2; contact 4; shape 0xCD (contact, shootable (size index $0D)) contact [20, 20] weapon [15, 10] hitbox [30, 20]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 1
- spawn: stage 1 code 0x17: flags 0x00, shape 0xCD, sub 0x50, hp 2, xvel 1.00; stage 1 code 0x28: flags 0xA4, shape 0xCD, sub 0x50, hp 2, xvel 4.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: dir=(spawncode&1)+1, hflip via EC30, then dir forced right. Code $17 (flags 00, vel idx0 1.0): drifts right raw 1.0 px/f facing left; slower than 3 px/f autoscroll so it approaches the player. Code $28 (flags $A4, vel idx6 4.0): clears inert bit, x = camera left edge, moves right 4.0 px/f facing right (overtakes from behind); every 60 f fires child $37.
- timing: {"fire_period": 60, "speed_code17": 1.0, "speed_code28": 4.0}
- states: fly [anim 50] 4x5f
- child $37 sub 5B: spawn code $28 only, every 60 f, offset $57 (+16,+4), dir right; velocity xvel 8.00; behaviour straight raw (1C:8DE2); shape 87; src 1C:9D59
- gimmick: wave_jetski_autoscroll
- MM4: None; MM6: None
- anims: 0x50 $BCC7 4 x 5 f ids [190, 191, 192, 193], CHR 1K [36]

### $36 floor/ceiling double-shot turret that flips with the player's gravity (common MM5 name not identified)

- stages [0]; routine 0x1C:$8CC2 (file 0x38CD2; fork: 1C:8CC2 (type table: bank 1D, PC $8CC2 -> bank 1C)); anim bank 0x16
- hp 3; contact 4; shape 0xF0 (contact, shootable (size index $30)) contact [14, 20] weapon [9, 10] hitbox [18, 20]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 2, Napalm 1, Arrow 2, Stone 1, Gravity 1, Charge 3, Star 1, Beat 3
- spawn: stage 0 code 0x19: flags 0x00, shape 0xF0, sub 0x0A, hp 3, xvel 1.00; stage 0 code 0x1A: flags 0x40, shape 0xF0, sub 0x0A, hp 3, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: INIT (1C:8CC2 -> 8DCA): var1 $0468 = player flags & $40 (player gravity state seen), PC=$8CC5, timer $0480=$3C (60). IDLE (1C:8CC5): every frame face the player (EC16 + EC30). If |dx| >= $60 (96) or |dy| >= $20 (32) the timer is reloaded to 60; then timer-- ; at 0 -> FIRE. So it fires once the player has stayed inside 96x32 px for 60 frames, then every ~60 frames + the fire anim while he stays. Each idle frame it also compares (player flags & $40) with var1: if different -> FLIP: PC=$8D71, sub $0D, yvel = +1.00 (UP, EA29) if it is currently upright (own flags bit6 clear, on the floor) or FF.00 (down, EA1E) if it is currently upside down (on the ceiling). FIRE (1C:8D0A): sub $0C, PC=$8D19; on the frame where var3==4: in anim phase 0 it spawns 2 shots (type $58 sub $0E, shape $87) via EAF5: loop $0E=1,0 -> offset index $0E+$13: $14 (+16,0) moving right (dir 1) and $13 (-16,0) moving left (dir 2), xvel 2.00; in phase 1 it returns to IDLE (sub $0A, timer 60). FLIP (1C:8D71): on var3==8 in phase 0 it toggles its own flags bit6 (vflip, drawn upside down); on var3==8 in phase 1 -> sub $0A, PC=$8D97. Every frame of FLIP/$8D97 it moves: yvel<0: E7B7 gravity + floor move with vertical probe $21 (gravity $40/256 per frame toward the floor) until it lands; yvel>=0: E9E1 (yvel += $A1 = +0.25/f^2, i.e. reverse gravity, terminal +7.00) then E999 (raw up move) and E7A8 ceiling probe $22. On contact (floor or ceiling) -> LAND: PC=$8DC0, sub $0B; when the anim leaves phase 0 -> sub $0A and re-INIT (stores the player gravity again, timer 60). Spawn code $19 places it upright (flags $00); code $1A (flags $40) places it already upside down on a ceiling.
- timing: {"reaction_box_px": [96, 32], "fire_delay": 60, "shot_speed": 2.0, "flip_initial_yvel": "+1.00 up / -1.00 down", "gravity": "0.25 px/f^2 toward floor (normal) or ceiling (flipped, E9E1)"}
- states: idle [anim 0A] faces player, timer; fire [anim 0C] shots at phase 0 var3 4; flip (turning over) [anim 0D] vflip toggled at phase 0 var3 8; land [anim 0B] after reaching floor/ceiling
- child $58 sub 0E: spawn EAF5 offset $14 (+16,0) right / $13 (-16,0) left (fixed $EB62/$EBBC); velocity xvel 2.00, dir 1 (right) or 2 (left); raw horizontal only; behaviour type $58 routine 1C:8DE2 = JMP EA65 (raw horizontal move by dir, no terrain, no gravity) until it leaves the screen; shape $87 (contact, not shootable); hp 0; src 1C:8D39-8D6E
- MM4: None; MM6: none known
- anims: 0x0A $9100 1 x 3 f ids [26], CHR 1K [27]; 0x0B $9103 2 x 5 f ids [27, 26], CHR 1K [27]; 0x0C $9107 2 x 5 f ids [28, 29], CHR 1K [27]; 0x0D $910B 2 x 9 f ids [30, 30], CHR 1K [27]
- uncertain: name; the shot does not inherit the vflip flag explicitly (EAF5 copies parent flags & $60, so it is drawn flipped like the parent)

### $3A walker that stops and stretches up/down (hitbox grows) (name not identified)

- stages [0]; routine 0x1C:$97F6 (file 0x39806; fork: 1C:97F6); anim bank 0x12
- hp 4; contact 4; shape 0xC0 (contact, shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 3, Gyro 1, Crystal 2, Napalm 2, Arrow 3, Stone 1, Gravity 1, Charge 1, Star 1, Beat 3
- spawn: stage 0 code 0x2A: flags 0x00, shape 0xC0, sub 0x67, hp 4, xvel 0.50 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: INIT (1C:97F6): PC=$9805, walk timer var1 = $30 (48). WALK (1C:9805): raw horizontal move EA65 at the spawn xvel (vel index 5 = 0.50 px/f) in the spawn facing (toward the player at spawn); no gravity, no terrain. var1--; at 0 -> STRETCH (later walks reload var1 to $60 = 96 frames because it is 0 on re-entry). STRETCH (1C:9826, sub $68): on each frame with var3==4: phase p: if p==$10 -> back to WALK: sub $67, shape $C0, turn round (EC4A: dir ^= 3, hflip toggled). Else on odd phases (p=1,3,...,15) i=p>>1: y += $9865[i] (-4,-4,-4,-4,+4,+4,+4,+4) and shape = $986D[i] ($C0,$D0,$D3,$D4,$D5,$D4,$D3,$D0): the origin rises 16 px in 4 steps (taller hitbox) and comes back down.
- timing: {"walk_speed": 0.5, "first_walk": 48, "walk": 96, "stretch_dy": [-4, -4, -4, -4, 4, 4, 4, 4], "stretch_shapes": ["C0", "D0", "D3", "D4", "D5", "D4", "D3", "D0"]}
- states: walk [anim 67] raw move; stretch [anim 68] 17 phases, step on var3==4
- MM4: None; MM6: none known
- anims: 0x67 $BD31 4 x 9 f ids [212, 213, 212, 214], CHR 1K [38]; 0x68 $BD37 17 x 5 f ids [212, 215, 216, 217, 218, 219, 220, 221, 222, 222, 221, 220, 219, 218, 217, 216, 215], CHR 1K [38]
- uncertain: name; walks through walls/off ledges (raw move) - placed on flat ground

### $3D surface crawler

- stages [1, 3]; routine 0x1D:$A1E6 (file 0x3A1F6; fork: 1D:A1E6); anim bank 0x16
- hp 1; contact 6; shape 0xC1 (contact, shootable (size index $01)) contact [14, 18] weapon [9, 8] hitbox [18, 16]; spawn flags 0x88 (bit7 skip initial facing flip (EC30 not called); bit3 wide despawn (48 px)); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 128, Star 0, Beat 1
- spawn: stage 1 code 0x30: flags 0x88, shape 0xC1, sub 0x06, hp 1, xvel 0.50; stage 3 code 0x2F: flags 0xA8, shape 0xC1, sub 0x06, hp 1, xvel 1.00; stage 3 code 0x2E: flags 0x88, shape 0xC1, sub 0x06, hp 1, xvel 1.00; stage 3 code 0x2D: flags 0xA8, shape 0xC1, sub 0x06, hp 1, xvel 0.50 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: yvel=xvel=0.5 (vel idx5); dir=(hflip?1:2)|4. DOWN (A20F): move down speed+1 px probe 7; floor -> horizontal; else y+=2, reverse horizontal, PC A228. HORIZ (A228): move horiz probe $0E; no wall -> toggle vertical (dir^=$0C), x +-2 toward new dir, choose DOWN/UP by bit3; wall -> vertical move probe 7, collision reverses horizontal. UP (A266): move up probe 8; no ceiling -> reverse horiz, y-=2; ceiling -> horizontal. Net: crawls around block edges.
- timing: {"speed": 0.5}
- states: down [anim 06] ; horizontal [anim 06] ; up [anim 06] 
- MM4: None; MM6: None
- anims: 0x06 $90E7 3 x 5 f ids [61, 62, 63], CHR 1K [60]
- uncertain: ["exact edge-wrapping path", "anim from bank 16"]

### $42 jet-ski start

- stages [1]; routine 0x05:$A4AC (file 0x0A4BC; fork: 05:A4AC); anim bank 0x16
- hp 0; contact 0; shape 0x00 (no contact, not shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags 0xA0 (bit7 skip initial facing flip (EC30 not called); bit5 hflip); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 1 code 0x4E: flags 0xA0, shape 0x00, sub 0x10, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Code $4E at scr13 x216 y132 flags $A0. If player state 0: sound $F1, player state $0D, delete slots 1-4, weapon $32=0, $50=$38=$2E=0, sprite CHR R3 ($ED)=6, sprite palette 0 = [0F 0F 2C 11], player xvel 1.297. PC A4F3: on overlap player sub $1D, position = object, delete self. Player state $0D (1B:8696): auto-walk right 1.297 with gravity, jump 5.00 at x>=$A0; when sub $1D rides right, at x screen $0E -> state 4. State 4 (1B:83DF) jet-ski control: gravity, A jumps yvel 5.00 (sub $1F, else $1E), release cuts yvel, right 1.297 / left 1.0 (1B:$8F43), always faces right, buster via $90E3. Landing at screen $40 -> state $0E (1B:86E3): x>$4C spawns type $1E (sub $10, abandoned jet ski) and player jumps (sub 7, yvel 5.00); screen $41 -> state 0.
- timing: {"jump_yvel": 5.0, "right": 1.297, "left": 1.0}
- child $1E sub 10: spawn player state $0E at screen $40 x>$4C; behaviour left-behind jet ski effect; src 1B:86E3
- sounds: ["F1"]
- gimmick: wave_jetski_autoscroll
- MM4: None; MM6: None
- anims: 0x1D $9173 1 x 3 f ids [67], CHR 1K [57]; 0x07 $90EC 4 x 5 f ids [18, 19, 20, 19], CHR 1K [60]; 0x1E $9176 1 x 3 f ids [66], CHR 1K [57]; 0x1F $9179 3 x 4 f ids [65, 64, 66], CHR 1K [57]; 0x04 $90DF 1 x 9 f ids [12], CHR 1K [35]; 0x10 $9112 2 x 5 f ids [59, 60], CHR 1K [7]
- uncertain: ["sound $F1 likely a music/sound command", "sub_types listed are player anim subs"]

### $44 Wave mid-boss (BG-drawn large enemy, IRQ split)

- stages [1]; routine 0x03:$A4CF (file 0x064DF; fork: 03:A4CF); anim bank 0x12
- hp 20; contact 4; shape 0xA7 (contact (size index $27)) contact [48, 76] weapon [43, 66] hitbox [86, 132]; spawn flags 0x00 (none); death transform 0xAE; drop: death transform -> $AE
- damage: B 1, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 1 code 0x50: flags 0x00, shape 0xA7, sub 0x62, hp 20, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Code $50 scr36 x192 y160, sub $62, shape $A7, hp 20, contact 4, death transform $AE. Waits until palette-anim slots $05F0-$05F2 are 0; sets $1E=$55=$80, $23=$44 (likely boss music/bar), waits $1E==0. Setup: $78=0, $7A=$22, $7B=$40, $9B=$8F, IRQ index $99=5, $FD=2, BG CHR $EA=$7C $EB=$7E. Fade-in: every 8 f writes 12 colours from 03:$A64A minus $0480 (starts $30, -$10 per step, <0 -> $0F) to $0600/$0620, until 4 steps done. Move (PC A582): xvel 1.00, yvel 0.25 ($00.40), dir $0A (left|down) raw (EA65+EA86). Every 80 f: spawn child + flip vertical (dir^=$0C). 16-bit counter 320 f: spawn child + flip horizontal (dir^=3). Body drawn as BG: $FA = $A0 - y (IRQ split Y), $78 = $C0 - x (split X). Hit test: temporarily x-=$20, y-=8, shape 0, EFF8; on hit jmp $809D with $00=$40 (common damage handler, other bank).
- timing: {"fade_step_frames": 8, "vflip_period": 80, "hflip_period": 320, "xvel": 1.0, "yvel": 0.25}
- states: wait_palanim [anim 62] ; fade_in [anim 62] ; move [anim 62] box bounce
- child $B5 sub None: spawn A60E: only if y<$59; at parent, y+$28, x-$38, $0300=$4E, shape $80; velocity aimed: ECC2 angle to player, F470 speed index $28; behaviour bank 03 routine A000 (not decoded); shape 80; src 03:A60E
- gimmick: wave_midboss_bg
- MM4: None; MM6: None
- anims: 0x62 $BD17 1 x 9 f ids [39], CHR 1K [4]
- uncertain: ["identity (Moby-like whale?)", "$809D handler bank", "$23/$1E/$55 semantics", "child $B5 behaviour", "$0300 meaning"]

### $50 hiding hard-hat that opens and fires a 3-way spread; shot while open it bursts into 3 bouncing fragments (Stone; Metall-like, name not identified)

- stages [2]; routine 0x1D:$A0B8 (file 0x3A0C8; fork: 1D:A0B8 (stage-independent bank 1D)); anim bank 0x12
- hp 1; contact 4; shape 0x81 (contact (size index $01)) contact [14, 18] weapon [9, 8] hitbox [18, 16]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 1, Napalm 1, Arrow 1, Stone 1, Gravity 1, Charge 1, Star 1, Beat 1
- spawn: stage 2 code 0x31: flags 0x00, shape 0x81, sub 0x72, hp 1, xvel 0.50 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: HIDE (1D:A0B8): every frame face the player (EC16/EC30). Anim held on phase 0 (var3=0). If the cooldown $0468 is nonzero it counts down (starts 0 at spawn, 60 after each cycle). When |dx|<80 ($50) and |dy|<20 ($14): anim phase 1, y -= 3, shape $C1 (shootable+contact), PC $A0FB. OPEN (1D:A0FB): each frame it tests weapon overlap itself (EFF8, before the damage engine runs): if a player shot touches it, the shot is deleted (F2F3; Gravity Hold $C5 and Beat $79 are kept), it explodes (A54D: becomes type $01 sub $42, sound $2B) and spawns 3 fragments type $C4. Otherwise on the frame the anim timer (var3) reaches 4: phase 3 -> fires 3 shots type $51 sub $85 shape $86 (F470 speed row $18 = 1.6 px/f) at angles 2,4,6 (up-right 45, right, down-right) when facing right, 10,12,14 (down-left, left, up-left) when facing left; phase 8 -> closes: y += 3, shape $81 (contact, NOT shootable: buster tinks), cooldown $0468=60, back to HIDE.
- timing: {"detect_dx": 80, "detect_dy": 20, "reopen_cooldown": 60, "shot_speed": 1.6, "shots": 3, "fragment_life": 240}
- states: hidden/closed [anim 72] anim held on phase 0; open (phases 1-8 of sub $72) [anim 72] fires at phase 3, closes at phase 8
- child $51 sub 85: spawn at parent position (EAA4); velocity F470 row $18: 1.6 px/f along angle 2/4/6 (facing right) or 10/12/14 (facing left); 45-degree shots 1.129,1.129; behaviour raw straight flight (1C:8CBC = EA65 + EA86), no terrain; leaves via despawn; shape $86 (contact, not shootable); hp 0; src 1D:A16D-A1A3
- child $C4 sub 73: spawn 3 at parent position when the open hard-hat is shot; dir 2 (left), 1 (right), 0 (none); velocity yvel FF.C0 at spawn (falls), xvel 0; first landing sets xvel 0.344 or 0.281 px/f and yvel up 2.83 or 3.47 (rand&1); behaviour see type C4; shape $C6 (shootable+contact); hp 1; src 1D:A103-A13C
- sounds: ["$2B destroyed (when burst)"]
- MM4: close to MM4 $50 (hiding hard-hat walker, 3-way spread) but static and with the burst rule; MM6: MM6 Metall ($18) is a different coroutine AI; no direct reuse
- anims: 0x72 $BD6F 9 x 5 f ids [240, 241, 242, 243, 243, 243, 243, 242, 241], CHR 1K [47]; 0x73 $BD7A 4 x 7 f ids [244, 245, 246, 245], CHR 1K [47]; 0x85 $BDD3 1 x 9 f ids [247], CHR 1K [47]
- uncertain: Whether the damage engine could also kill it the same frame is moot: the AI test runs first and removes the shot.

### $53 dormant rock that wakes into a fast walker (Stone; name not identified)

- stages [2]; routine 0x1D:$A2B9 (file 0x3A2C9; fork: 1D:A2B9); anim bank 0x12
- hp 1; contact 3; shape 0xC0 (contact, shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags 0x80 (bit7 skip initial facing flip (EC30 not called)); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 1, Napalm 1, Arrow 1, Stone 1, Gravity 1, Charge 1, Star 1, Beat 1
- spawn: stage 2 code 0x32: flags 0x80, shape 0xC0, sub 0x74, hp 1, xvel 2.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: IDLE (1D:A2B9): waits (spawn anim sub $74) until |dx|<80 ($50) and |dy|<16 ($10); then sub $75 (wake) and PC $A2D7. WAKE: on frames where var3 == 4: phase 0 -> y += 4, shape $D1 (shootable+contact); phase 2 -> sub $76, face the player once (EC16/EC30), PC $A30A. WALK (1D:A30A): gravity+floor move (E7B7 probe $13); only when standing: terrain-checked horizontal move (EA3F probe $1A) at the spawn xvel 2.00 px/f (velocity index 3); hflip is cleared every frame (8526: the sprite is never mirrored); a wall turns it round (EC4A). No attack; it never stops.
- timing: {"detect_dx": 80, "detect_dy": 16, "walk_speed": 2.0}
- states: dormant [anim 74] ; waking [anim 75] ; walking [anim 76] 
- MM4: None; MM6: None
- anims: 0x74 $BD80 2 x 5 f ids [248, 249], CHR 1K [25]; 0x75 $BD84 3 x 5 f ids [248, 250, 251], CHR 1K [25]; 0x76 $BD89 3 x 5 f ids [251, 252, 253], CHR 1K [25]

### $54 Gyro patrol shooter

- stages [3]; routine 0x1D:$A31F (file 0x3A32F; fork: 1D:$A31F); anim bank 0x12
- hp 1; contact 4; shape 0xCC (contact, shootable (size index $0C)) contact [18, 24] weapon [13, 14] hitbox [26, 28]; spawn flags 0x80 (bit7 skip initial facing flip (EC30 not called)); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 1, Napalm 1, Arrow 1, Stone 1, Gravity 1, Charge 1, Star 1, Beat 1
- spawn: stage 3 code 0x33: flags 0x80, shape 0xCC, sub 0x77, hp 1, xvel 0.50 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Screens 22-24, code $33 sub $77 flags $80 shape $CC hp1 vel5. timer1 $20 first, then $40: raw horizontal patrol (EA65; hflip cleared by 1C:8526), reversing on each expiry. timer2 first $2D (45) then $96 (150): fires two type $55 at parent pos y-4, angles a+1 and a-1 where a=ECC2 angle to player, speed group $08 (2 px/f).
- timing: {"patrol_first": 32, "patrol": 64, "fire_first": 45, "fire": 150, "shot_speed": "2.0 px/f"}
- MM4: None; MM6: None
- anims: 0x77 $BD8E 3 x 5 f ids [78, 79, 80], CHR 1K [31]

### $56 ceiling pod that wakes, homes slowly on the player and fires aimed shots (Stone; plays sfx "taban" - possibly the enemy Taban, guess)

- stages [2]; routine 0x1D:$A37A (file 0x3A38A; fork: 1D:A37A); anim bank 0x12
- hp 1; contact 4; shape 0x90 (contact (size index $10)) contact [14, 24] weapon [9, 14] hitbox [18, 28]; spawn flags 0x80 (bit7 skip initial facing flip (EC30 not called)); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 1, Napalm 1, Arrow 1, Stone 1, Gravity 1, Charge 1, Star 1, Beat 1
- spawn: stage 2 code 0x34: flags 0x80, shape 0x90, sub 0x79, hp 1, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: DORMANT (1D:A37A): anim held on phase 0; $0468 counts up every frame; at 120 ($78): anim phase 1, sound $37 (taban). Anim then runs; when phase 5 and var3 == 3: sub $7A, shape $C1, $0480=0, PC $A3BD, and aims at once. HOMING (1D:A3BD): if the player touches it (EF87 contact test, C=0): yvel 1.00, PC $A431 = RISE: moves straight up 1 px/f (E94A) for 60 frames ($04B0=$3C), then resumes HOMING (1D:A3AB). Otherwise $0480 += 1 and every 32nd frame re-aims: 16-direction angle to the player (ECC2, quantised by |dy| vs |dx|/4 and |dx|/2) -> F470 speed row $38 = 0.5 px/f. Moves raw (EA65+EA86, no terrain). SHOOT: $0468 counts down from 120 (the value reached while dormant); at 0 it reloads 120 and fires one shot type $55 sub $7B shape $87 at its position y+8, aimed (ECC2 angle) at F470 row $08 = 2.0 px/f.
- timing: {"wake_delay": 120, "reaim_interval": 32, "home_speed": 0.5, "shot_interval": 120, "shot_speed": 2.0, "rise_after_touch": 60, "rise_speed": 1.0}
- states: dormant/waking [anim 79] held 120 frames, then wake anim to phase 5; homing [anim 7A] 
- child $55 sub 7B: spawn parent position, y+8 (EAA4); velocity aimed, F470 row $08 = 2.0 px/f (diagonals 1.414,1.414); behaviour straight raw flight (1C:8CBC); shape $87 (contact, not shootable); hp 0; src 1D:A3FA-A42E
- sounds: ["$37 taban (wake)"]
- MM4: None; MM6: None
- anims: 0x79 $BD96 6 x 4 f ids [28, 29, 29, 29, 30, 30], CHR 1K [50]; 0x7A $BD9E 2 x 7 f ids [31, 32], CHR 1K [50]; 0x7B $BDA2 1 x 9 f ids [5], CHR 1K [50]
- uncertain: Name; spawn flags $80 mean the spawn engine skips EC30 (no initial flip).

### $5D Gyro dispenser (spawns walkers)

- stages [3]; routine 0x1D:$A579 (file 0x3A589; fork: 1D:$A579); anim bank 0x12
- hp 6; contact 7; shape 0xD7 (contact, shootable (size index $17)) contact [18, 28] weapon [13, 18] hitbox [26, 36]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 0, Gyro 2, Crystal 2, Napalm 3, Arrow 2, Stone 2, Gravity 1, Charge 7, Star 2, Beat 4
- spawn: stage 3 code 0x39: flags 0x00, shape 0xD7, sub 0xAE, hp 6, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Screen 7, code $39 sub $AE shape $D7 hp6. Every frame A620 tests weapon hit with hitbox shape $CD at y-12 (EFF8); on hit calls damage 1C:809D with $00=$40 and skips AI. Body shape $97 is contact only (shots tink). Idle: face player; cooldown $0468; on frames with $9D&7==0 and fewer than 3 type $52 alive: sub $87, PC A5BE; at var3==4 spawn $52 (shape $D6 hp1 dir=parent, offset idx 2+(dir&1), sub $88, xvel 1.00, yvel FF.C0), cooldown 50; at var3==8 back to sub $AE.
- timing: {"cooldown": 50, "check_every": 8, "max_children": 3}
- MM4: None; MM6: None
- anims: 0xAE $BEAB 2 x 9 f ids [104, 105], CHR 1K [53]; 0x87 $BDDA 1 x 9 f ids [106], CHR 1K [53]

### $5F hopper

- stages [1]; routine 0x1D:$A68C (file 0x3A69C; fork: 1D:A68C); anim bank 0x12
- hp 1; contact 4; shape 0xCE (contact, shootable (size index $0E)) contact [16, 18] weapon [11, 8] hitbox [22, 16]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 1 code 0x3A: flags 0x00, shape 0xCE, sub 0x93, hp 1, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: xvel 0.707 ($00.B5) in spawn facing (toward player at spawn, never re-aims). Jump yvel 5.656 ($05.A8). Airborne: anim held, gravity+floor E7B7 probe $17, raw horizontal. Landing -> anim phase 1 runs; at var3==4 and phase 2 jumps again (PC A699).
- timing: {"xvel": 0.707, "jump_yvel": 5.656}
- states: air [anim 93] held; ground [anim 93] 3x5f then jump
- MM4: None; MM6: None
- anims: 0x93 $BE23 3 x 5 f ids [63, 64, 65], CHR 1K [36]

### $60 pop-up gun that hides in the floor (name not identified)

- stages [0]; routine 0x1D:$A6DA (file 0x3A6EA; fork: 1D:A6DA); anim bank 0x12
- hp 2; contact 4; shape 0xCA (contact, shootable (size index $0A)) contact [14, 14] weapon [9, 4] hitbox [18, 8]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 1, Napalm 1, Arrow 1, Stone 1, Gravity 1, Charge 1, Star 1, Beat 1
- spawn: stage 0 code 0x3B: flags 0x00, shape 0xCA, sub 0x89, hp 2, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: HIDDEN (1D:A6DA): var3=0 (anim held). Waits until |dx|<$40 (64) and |dy|<$10 (16). Then RISE: PC=$A6FC, var3=4; each frame faces the player (EC16+EC30); on each var3==4 step: shape = $A7BB[phase] (phase 0 $D1, 1 $C0, 2 $C4) and y -= 4; at phase 2 -> ATTACK (1D:A729): on var3==4 steps: phase 9 -> fire one shot type $61 (shape $87) with EAF5 sub $8A at offset $28 (-12,-4) facing left or $29 (+12,-4) facing right, dir = own dir, xvel 2.00; phase $10 -> SINK (1D:A767): var1=2; on var3==4 steps until phase $13: y += 4 and shape = $A7BA[var1] ($C0, $D1, $CA as var1 goes 2,1,0); at phase $13 timer $0480 = $1E; then 30 frames with the anim held, then back to HIDDEN.
- timing: {"trigger_box_px": [64, 16], "rise_px": 12, "shot_speed": 2.0, "rest_after_sink": 30, "shapes_rise": ["D1", "C0", "C4"], "shapes_sink": ["C0", "D1", "CA"]}
- states: hidden [anim 89] held; rise/attack/sink [anim 89] one anim, phases 0-2 rise, 9 shot, $10-$13 sink
- child $61 sub 8A: spawn EAF5 offset $28 (-12,-4) / $29 (+12,-4); velocity xvel 2.00, dir from parent (left/right); behaviour type $61 routine 1C:8CBC: EA65 + EA86 raw move by dir (horizontal only here) until off screen; shape $87 (contact, not shootable); hp 0; src 1D:A73B-A766
- MM4: None; MM6: none known
- anims: 0x89 $BDE3 20 x 5 f ids [33, 34, 35, 36, 36, 36, 36, 37, 38, 38, 38, 38, 37, 36, 36, 36, 36, 35, 34, 33], CHR 1K [54]
- uncertain: name; does not handle gravity (always rises toward -y)

### $63 ceiling dropper that runs and blows up at walls (Stone; plays sfx "kouker_q" when triggered - possibly Kouker, guess)

- stages [2]; routine 0x1D:$A90A (file 0x3A91A; fork: 1D:A90A); anim bank 0x16
- hp 1; contact 5; shape 0xC1 (contact, shootable (size index $01)) contact [14, 18] weapon [9, 8] hitbox [18, 16]; spawn flags 0x40 (bit6 vflip); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 1, Napalm 1, Arrow 1, Stone 1, Gravity 1, Charge 1, Star 1, Beat 1
- spawn: stage 2 code 0x1C: flags 0x40, shape 0xC1, sub 0x1D, hp 1, xvel 2.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: HANG: spawned upside-down (spawn flags $40 = vflip) with sub $1D; nothing happens until |dx|<48 ($30). Then sub $1E, sound $3B. FALL: gravity+floor move (E7B7 probe $17). On landing: sub $1F, vflip cleared, face the player (EC16/EC30), PC $A944. RUN (1D:A944): gravity+floor (probe $17); when on the floor terrain-checked horizontal move (EA3F probe $1C) at the spawn xvel 2.00 px/f (velocity index 3). On hitting a wall it blows up: type $8C (multi-explosion, see 8C), sub $42, shape $8B (contact).
- timing: {"trigger_dx": 48, "run_speed": 2.0}
- states: hang [anim 1D] ; fall [anim 1E] ; run [anim 1F] 
- child $8C sub 42: spawn transform in place on a wall hit; velocity none; behaviour see 8C; shape $8B (contact); hp 0; src 1D:A952-A963
- sounds: ["$3B kouker_q"]
- MM4: None; MM6: None
- anims: 0x1D $9173 1 x 3 f ids [67], CHR 1K [57]; 0x1E $9176 1 x 3 f ids [66], CHR 1K [57]; 0x1F $9179 3 x 4 f ids [65, 64, 66], CHR 1K [57]; 0x42 $F0FF 8 x 33 f ids [60, 60, 32, 56, 36, 56, 36, 7], CHR 1K [5, 7, 10, 35, 42]

### $64 shot-reactive turret

- stages [1, 3]; routine 0x1D:$AC0F (file 0x3AC1F; fork: 1D:AC0F); anim bank 0x14
- hp 2; contact 2; shape 0xC8 (contact, shootable (size index $08)) contact [18, 22] weapon [13, 12] hitbox [26, 24]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 1, Napalm 1, Arrow 1, Stone 1, Gravity 1, Charge 1, Star 1, Beat 1
- spawn: stage 1 code 0x1D: flags 0x00, shape 0xC8, sub 0x96, hp 2, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Faces player every frame (EC16). Each frame tests player shots (EFF8) against enlarged box shape $E6 (temporarily set): on hit-box overlap -> sub $97 (6x6f); at end of phase 0 fires child $65; end of phase 5 -> sub $96 (2x11f). Independently timer $0468 counts to 120: if previous $65 child (slot in $0480) is gone, spawns child $9B.
- timing: {"idle_timer": 120}
- states: idle [anim 96] 2x11f; react [anim 97] 6x6f, fires $65
- child $65 sub 9E: spawn end of react phase 0, offset $53 (-12,-2) left / $54 (+12,-2) right; velocity xvel 4.00, facing dir; behaviour straight raw flight (1C:8DE2 = JMP EA65); shape C7; hp 1; src 1D:AC0F
- child $9B sub 9F: spawn every 120 f if $65 gone, offset $02 (-12,+8)/$03 (+12,+8); velocity xvel 2.00; behaviour straight raw flight (1C:8DE2); shape 87; src 1D:AC0F
- MM4: None; MM6: None
- anims: 0x96 $BF50 2 x 11 f ids [16, 17], CHR 1K [16]; 0x97 $BF54 6 x 6 f ids [16, 15, 16, 16, 17, 17], CHR 1K [16]
- uncertain: ["$9B hp not decoded"]

### $66 bobbing flier that dives at the player (name not identified)

- stages [0, 3]; routine 0x1D:$A965 (file 0x3A975; fork: 1D:A965); anim bank 0x12
- hp 2; contact 3; shape 0xD1 (contact, shootable (size index $11)) contact [16, 16] weapon [11, 6] hitbox [22, 12]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 2, Crystal 2, Napalm 1, Arrow 2, Stone 1, Gravity 2, Charge 2, Star 2, Beat 2
- spawn: stage 0 code 0x3F: flags 0x00, shape 0xD1, sub 0x86, hp 2, xvel 1.00; stage 3 code 0x36: flags 0x00, shape 0xD1, sub 0x1C, hp 2, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: HOVER (1D:A965): yvel 0.80 (0.5 px/f) with dir $08 (up), var1=8, $0480=8, shape $D1, anim phase 0 and held (var3=0 each frame). Each frame EA86 raw vertical move 0.5 px/f; every 8 frames the vertical dir is reversed (1C:8538: dir ^= $0C), so it bobs 4 px up and down; after 8 reversals (64 frames) -> DIVE: ECC2 16-way angle to the player, F470 with speed set $18 (1.598 px/f along the angle: components 0/1.598, 0.609/1.477, 1.129/1.129 ...), $0498 = $20 (32 frames), PC=$A9CF, anim phase 1, shape $C0. DIVE (1D:A9CF): raw move (EA65 + EA86) for 32 frames, then back to HOVER (new bob centre where it stopped). No terrain.
- timing: {"bob_speed": 0.5, "bob_half_period": 8, "hover_frames": 64, "dive_speed": 1.598, "dive_frames": 32}
- states: hover [anim 86] phase 0 held (Gyro stage code $36 uses sub $1C); dive [anim 86] phase 1 held
- MM4: None; MM6: none known
- anims: 0x86 $BDD6 2 x 9 f ids [49, 50], CHR 1K [57]; 0x1C $BB8A 2 x 9 f ids [47, 48], CHR 1K [57]
- uncertain: name

### $68 slow homing flier (Stone, Gyro; name not identified)

- stages [2, 3]; routine 0x1D:$AB25 (file 0x3AB35; fork: 1D:AB25); anim bank 0x12
- hp 1; contact 2; shape 0xC1 (contact, shootable (size index $01)) contact [14, 18] weapon [9, 8] hitbox [18, 16]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 1, Napalm 1, Arrow 1, Stone 1, Gravity 1, Charge 1, Star 1, Beat 1
- spawn: stage 2 code 0x61: flags 0x00, shape 0xC1, sub 0x92, hp 1, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Every 16 frames ($0468 & $0F == 0, first frame included) aims at the player: 16-way angle (ECC2) -> F470 speed row $38 = 0.5 px/f (diagonal 0.352,0.352). Moves raw every frame (EA65+EA86), no terrain, no attack. Often placed in vertical pairs/triplets.
- timing: {"reaim_interval": 16, "speed": 0.5}
- states: home [anim 92] 
- MM4: like the chase phase of MM4 $10 (re-aim on a timer); MM6: None
- anims: 0x92 $BE1B 6 x 5 f ids [57, 58, 59, 60, 61, 62], CHR 1K [28]

### $B3 Boss shell / boss-room controller

- stages [0, 1, 2, 3]; routine 0x0A:$A2B3 (file 0x142C3; fork: bank $0A:$A2B3); anim bank 0x14
- hp 0; contact 0; shape 0x00 (no contact, not shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags 0x04 (bit2 inert (not drawn / no contact)); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 0 code 0x65: flags 0x04, shape 0x00, sub 0x03, hp 0, xvel 1.00; stage 1 code 0x67: flags 0x04, shape 0x00, sub 0x30, hp 0, xvel 1.00; stage 2 code 0x62: flags 0x04, shape 0x00, sub 0x10, hp 0, xvel 1.00; stage 3 code 0x64: flags 0x14, shape 0x00, sub 0x0D, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: Gyro code $64 sub $0D flags $14 (behind BG, inert). Not traced in this pass; see R3 bosses.
- MM4: None; MM6: None
- uncertain: ["behaviour not traced"]

### $B6 Placed item

- stages [0, 1, 2, 3]; routine 0x1D:$ADED (file 0x3ADFD; fork: 1D:$ADED); anim bank 0x14
- hp 0; contact 0; shape 0x00 (no contact, not shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags 0x80 (bit7 skip initial facing flip (EC30 not called)); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- spawn: stage 0 code 0x83: flags 0x80, shape 0x00, sub 0x78, hp 0, xvel 1.00; stage 0 code 0x86: flags 0x80, shape 0x00, sub 0x76, hp 0, xvel 1.00; stage 0 code 0x84: flags 0x80, shape 0x00, sub 0x74, hp 0, xvel 1.00; stage 0 code 0x88: flags 0x80, shape 0x00, sub 0x79, hp 0, xvel 1.00; stage 1 code 0x89: flags 0x80, shape 0x00, sub 0x7A, hp 0, xvel 1.00; stage 2 code 0x8A: flags 0x80, shape 0x00, sub 0x7B, hp 0, xvel 1.00; stage 2 code 0x82: flags 0x84, shape 0x00, sub 0x73, hp 0, xvel 1.00; stage 2 code 0x81: flags 0x80, shape 0x00, sub 0x72, hp 0, xvel 1.00; stage 3 code 0x8B: flags 0x80, shape 0x00, sub 0x7C, hp 0, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: No gravity; clears inert bit; collected if player state<6 and EF87 overlap. Placed items set $0100 bitmap bit (F297: byte idx>>3, bit 1<<(idx&7)) so they do not respawn. Subs $72-$80 see _engine.pickups.
- MM4: None; MM6: None
- anims: 0x72 $BEC0 2 x 9 f ids [237, 236], CHR 1K [4]; 0x73 $BEC4 2 x 9 f ids [247, 236], CHR 1K [4]; 0x74 $BEC8 2 x 9 f ids [238, 239], CHR 1K [4]; 0x75 $BECC 2 x 9 f ids [240, 241], CHR 1K [4]; 0x76 $BED0 2 x 9 f ids [242, 243], CHR 1K [0, 4]; 0x77 $BED4 2 x 9 f ids [244, 245], CHR 1K [0, 4]; 0x78 $BED8 1 x 9 f ids [246], CHR 1K [4]; 0x79 $BEDB 1 x 9 f ids [248], CHR 1K [4]; 0x7A $BEDE 1 x 9 f ids [249], CHR 1K [4]; 0x7B $BEE1 1 x 9 f ids [250], CHR 1K [4]; 0x7C $BEE4 1 x 9 f ids [251], CHR 1K [4]; 0x7D $BEE7 1 x 9 f ids [252], CHR 1K [4]; 0x7E $BEEA 1 x 9 f ids [253], CHR 1K [4]; 0x7F $BEED 1 x 9 f ids [254], CHR 1K [4]; 0x80 $BEF0 1 x 9 f ids [255], CHR 1K [4]

### $BD rock thrower: lobs a rock that shatters on impact (Stone; routine shared with types $33/$3E)

- stages [2]; routine 0x1C:$9DDB (file 0x39DEB; fork: 1C:9DDB (variant v = type & 1 = 1)); anim bank 0x14
- hp 3; contact 6; shape 0xCC (contact, shootable (size index $0C)) contact [18, 24] weapon [13, 14] hitbox [26, 28]; spawn flags 0x00 (none); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 3, Crystal 2, Napalm 6, Arrow 3, Stone 1, Gravity 1, Charge 1, Star 1, Beat 4
- spawn: stage 2 code 0x35: flags 0x00, shape 0xCC, sub 0x90, hp 3, xvel 1.00 (1B:$9A42/$9AD2/$9B62/$9BF2/$9C82/$9D12)
- behaviour: INIT: clears inert bit, stores its y in $0480. IDLE (1C:9DF3): anim held (var3=0), faces the player every frame (EC16/EC30). When its previous rock (slot $0498) no longer holds type $BE: anim phase 1, PC $9E27. THROW (1C:9E27), variant 1 tables ($9EC6+v etc.): on frames with var3 == 8: phase 2 -> throws; phase 5 -> back to IDLE. Throw: child type $BE (own type+1), sub $91 (own sub+1), shape $C1 (shootable+contact), hp 2 (because the parent's sub is $90; 1 otherwise), same dir as the parent, y = parent y - 24; yvel 5.67 up ($857E/$8580 index 0) and xvel by |dx| to the player (1C:854D): >=128 px 3.31, >=80 2.21, >=32 1.32, else 0.71 px/f. Only one rock in flight at a time. (Stage 4 only: y follows the vertical scroll $FA, 1C:9EB2.)
- timing: {"throw_phase": 2, "end_phase": 5, "event_var3": 8, "rock_yvel_up": 5.67, "rock_xvel_by_dx": {">=128": 3.313, ">=80": 2.207, ">=32": 1.324, "<32": 0.707}, "rock_y_offset": -24}
- states: idle [anim 90] held on phase 0; throw [anim 90] phases 1-5
- child $BE sub 91: spawn parent x, y-24 (EAA4 then y adjust); velocity yvel 5.67 up, xvel 3.31/2.21/1.32/0.71 by |dx|; behaviour see type BE; shape $C1; hp 2; src 1C:9E4C-9EB0
- MM4: None; MM6: None
- anims: 0x90 $BF3C 6 x 9 f ids [28, 29, 30, 31, 31, 32], CHR 1K [37]; 0x91 $BF44 1 x 3 f ids [33], CHR 1K [37]; 0x92 $BF47 7 x 4 f ids [33, 34, 35, 36, 37, 38, 0], CHR 1K [37]

### $01 type $01 routine 1C:8A63 = RTS: plays anim $3B, despawns when the anim reaches i

- stages []; routine 0x1C:$8A63 (file 0x38A73; fork: None); anim bank 0x12; spawned by $20, $8C
- hp 0; contact 0; shape 0x00 (no contact, not shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- MM4: None; MM6: None
- anims: 0x3B $BC4D 4 x 2 f ids [121, 122, 123, 0], CHR 1K [24]; 0x42 $BC68 6 x 3 f ids [34, 35, 36, 37, 38, 0], CHR 1K [4]

### $0D wait until anim phase 4 then sub $64, y-=20, one-way platform (flags+1), rises p

- stages []; routine 0x05:$A216 (file 0x0A226; fork: None); anim bank 0x12; spawned by $0E
- hp None; contact 0; shape 0x00 (no contact, not shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- MM4: None; MM6: None
- anims: 0x63 $BD1A 5 x 13 f ids [202, 205, 206, 207, 207], CHR 1K [40]; 0x64 $BD21 4 x 9 f ids [208, 74, 208, 75], CHR 1K [40]; 0x5C $BD05 1 x 9 f ids [209], CHR 1K [40]; 0x84 $BDCF 2 x 5 f ids [27, 0], CHR 1K [40]; 0x65 $BD27 2 x 13 f ids [202, 202], CHR 1K [40]; 0x66 $BD2B 4 x 9 f ids [203, 76, 203, 77], CHR 1K [40]; 0x5D $BD08 2 x 5 f ids [204, 0], CHR 1K [40]

### $1E left-behind jet ski effect

- stages []; routine 0x1C:$8A63 (file 0x38A73; fork: None); anim bank 0x16; spawned by $42
- hp None; contact 0; shape None (None) contact None weapon None hitbox None; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- MM4: None; MM6: None
- anims: 0x10 $9112 2 x 5 f ids [59, 60], CHR 1K [7]

### $29 blob dropped by pod $28

- stages [0]; routine 0x1C:$98F9 (file 0x39909; fork: 1C:98F9); anim bank 0x12; spawned by $28
- hp 1; contact 3; shape 0xC7 (contact, shootable (size index $07)) contact [10, 14] weapon [5, 4] hitbox [10, 8]; spawn flags None (None); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 1, Napalm 1, Arrow 3, Stone 1, Gravity 1, Charge 1, Star 1, Beat 1
- behaviour: 1C:98F9: upright (flags bit6 clear): yvel FF.00, PC=$990D: each frame var3=0 (anim held) and E7B7 gravity+floor move with vertical probe $13 (gravity 0.25 px/f^2, terminal 7) until it lands; flipped: yvel +1.00, PC=$992E: E9E1 (yvel += 0.25, reverse gravity) + E999 raw up move + ceiling probe $14. While airborne it is deleted (F2C4) if it leaves the screen vertically (y_screen != 0). On landing/ceiling contact: PC=$98F8 (RTS: no more behaviour), anim phase=1 (anim then runs). It ignores later gravity switches and just sits until shot or scrolled away.
- timing: {"gravity": "0.25 px/f^2"}
- states: fall [anim 54] anim held; sit [anim 54] phase 1, animating
- MM4: None; MM6: None
- anims: 0x54 $BCDB 5 x 5 f ids [166, 163, 164, 165, 0], CHR 1K [27]
- uncertain: what it does after landing: no code beyond RTS was found (pure obstacle)

### $2C cannon shot

- stages [2, 3]; routine 0x1C:$8DE2 (file 0x38DF2; fork: 1D:8DE2 (JMP EA65)); anim bank 0x12; spawned by $2B
- hp 0; contact 4; shape 0x87 (contact (size index $07)) contact [10, 14] weapon [5, 4] hitbox [10, 8]; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 128, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 128, Beat 0
- behaviour: raw horizontal flight at 2.00 px/f; no terrain
- timing: {"speed": 2.0}
- states: fly [anim 57] 
- MM4: None; MM6: None
- anims: 0x57 $BCF1 1 x 9 f ids [177], CHR 1K [32]

### $37 straight raw (1C:8DE2)

- stages []; routine 0x1C:$8DE2 (file 0x38DF2; fork: None); anim bank 0x12; spawned by $35
- hp None; contact 2; shape 0x87 (contact (size index $07)) contact [10, 14] weapon [5, 4] hitbox [10, 8]; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 128, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 128, Beat 0
- MM4: None; MM6: None
- anims: 0x5B $BD02 1 x 9 f ids [201], CHR 1K [36]

### $46 Tinked (deflected) shot

- stages []; routine 0x1D:$B472 (file 0x3B482; fork: 1D:$B472 (shared with $4E/$7F)); anim bank 0x12
- hp None; contact 0; shape None (None) contact None weapon None hitbox None; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- behaviour: Player shot converted by tink 1C:8113: direction ^3 |8 (up), xvel 4.00, yvel 4.00, sub $A8 if was $A9; flies diagonally up-back until offscreen.
- sounds: ["$1E"]
- MM4: None; MM6: None
- uncertain: ["routine $B472 body not traced; motion inferred from tink setup"]

### $51 hard-hat spread shot

- stages [2]; routine 0x1C:$8CBC (file 0x38CCC; fork: 1C:8CBC (shared straight-flight routine: EA65 raw horizontal + EA86 raw vertical by dir)); anim bank 0x12; spawned by $50
- hp 0; contact 3; shape 0x86 (contact (size index $06)) contact [11, 15] weapon [6, 5] hitbox [12, 10]; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 128, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 1, Gravity 0, Charge 0, Star 128, Beat 0
- behaviour: straight flight at the F470 velocity set by the parent (1.6 px/f), no terrain, no gravity; removed by the despawn rules
- timing: {"speed": 1.6}
- states: fly [anim 85] 
- MM4: None; MM6: None
- anims: 0x85 $BDD3 1 x 9 f ids [247], CHR 1K [47]

### $52 Dispenser walker

- stages [3]; routine 0x1D:$A64A (file 0x3A65A; fork: 1D:$A64A); anim bank 0x12; spawned by $5D
- hp None; contact 3; shape None (None) contact None weapon None hitbox None; spawn flags None (None); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 1, Napalm 1, Arrow 1, Stone 1, Gravity 1, Charge 1, Star 1, Beat 1
- behaviour: Falls (E7B7 probe $17) without x motion until landed; then walks EA3F probe $1C at 1.00 px/f; at a wall jumps yvel 5.7A ($057A); landing against a wall turns around (EC4A).
- MM4: None; MM6: None
- anims: 0x88 $BDDD 4 x 5 f ids [107, 108, 109, 108], CHR 1K [53]

### $55 Gyro shooter bullet

- stages [3]; routine 0x1C:$8CBC (file 0x38CCC; fork: 1C:$8CBC); anim bank 0x12; spawned by $54, $56
- hp 0; contact 3; shape 0x87 (contact (size index $07)) contact [10, 14] weapon [5, 4] hitbox [10, 8]; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 128, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 1, Gravity 0, Charge 0, Star 128, Beat 0
- behaviour: Shape $87 sub $78; straight raw motion (EA65+EA86), no terrain.
- MM4: None; MM6: None
- anims: 0x78 $BD93 1 x 9 f ids [81], CHR 1K [31]; 0x7B $BDA2 1 x 9 f ids [5], CHR 1K [50]

### $57 Eddie's item

- stages [2]; routine 0x1D:$ADCC (file 0x3ADDC; fork: 1D:ADCC); anim bank 0x14; spawned by $22
- hp 0; contact 0; shape 0x00 (no contact, not shootable (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- behaviour: Gravity+floor move with the vertical probe held in $0468 ($23); after the first landing PC $ADED. Terrain-checked horizontal move (EA3F probe $2A) at 1.00 px/f until a wall (then dir 0, stops); hflip cleared each frame. Sub $73 is deleted at once if $BE == $80. Collected on player contact (state < 6, EF87): sets $5D (no more Eddie), plays the item's sound $AEC7[sub] and jumps to the shared pickup handler $AED6/$AEE5[sub] (same code as type $B6).
- timing: {"xvel": 1.0}
- states: item [anim 72-78] 
- sounds: ["item sound from $AEC7[sub]"]
- MM4: None; MM6: MM6 item pickups
- anims: 0x72 $BEC0 2 x 9 f ids [237, 236], CHR 1K [4]; 0x74 $BEC8 2 x 9 f ids [238, 239], CHR 1K [4]; 0x76 $BED0 2 x 9 f ids [242, 243], CHR 1K [0, 4]; 0x78 $BED8 1 x 9 f ids [246], CHR 1K [4]

### $58 straight shot of $36

- stages [0]; routine 0x1C:$8DE2 (file 0x38DF2; fork: 1C:8DE2); anim bank 0x16; spawned by $36
- hp 0; contact 2; shape 0x87 (contact (size index $07)) contact [10, 14] weapon [5, 4] hitbox [10, 8]; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 128, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 128, Beat 0
- behaviour: JMP EA65 every frame: raw horizontal move at xvel (2.00 from the parent) in dir; no terrain, no gravity; despawns off screen.
- states: fly [anim 0E] 
- MM4: None; MM6: None
- anims: 0x0E $910F 1 x 5 f ids [31], CHR 1K [27]

### $5E rock shatter effect (contact)

- stages [2]; routine 0x1C:$9F0A (file 0x39F1A; fork: 1C:9F0A (RTS)); anim bank 0x14; spawned by $BE
- hp 0; contact 5; shape 0x81 (contact (size index $01)) contact [14, 18] weapon [9, 8] hitbox [18, 16]; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- behaviour: no behaviour; plays sub $92 and despawns at anim id 0; shape $81 hurts on contact
- states: shatter [anim 92] 
- MM4: None; MM6: None
- anims: 0x92 $BF47 7 x 4 f ids [33, 34, 35, 36, 37, 38, 0], CHR 1K [37]

### $61 straight shot (generic raw mover)

- stages [0]; routine 0x1C:$8CBC (file 0x38CCC; fork: 1C:8CBC); anim bank 0x12; spawned by $60
- hp 0; contact 4; shape 0x87 (contact (size index $07)) contact [10, 14] weapon [5, 4] hitbox [10, 8]; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 128, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 128, Beat 0
- behaviour: 1C:8CBC: JSR EA65 (raw horizontal by dir, sets hflip) + JMP EA86 (raw vertical by dir); no terrain/gravity. Shared routine: types $1C,$3C,$51,$55,$61,$9D,$9F also point at 1C:8CBC.
- states: fly [anim 8A] 
- MM4: None; MM6: None
- anims: 0x8A $BDF9 1 x 9 f ids [39], CHR 1K [54]

### $65 straight raw flight (1C:8DE2 = JMP EA65)

- stages []; routine 0x1C:$8DE2 (file 0x38DF2; fork: None); anim bank 0x14; spawned by $64
- hp 1; contact 2; shape 0xC7 (contact, shootable (size index $07)) contact [10, 14] weapon [5, 4] hitbox [10, 8]; spawn flags None (None); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 1, Napalm 1, Arrow 1, Stone 1, Gravity 0, Charge 1, Star 1, Beat 1
- MM4: None; MM6: None
- anims: 0x9E $BF7B 1 x 3 f ids [18], CHR 1K [16]

### $8C multi-explosion blast (contact)

- stages [2]; routine 0x1C:$9066 (file 0x39076; fork: 1C:9066 (shared by $2F/$8C/$BC/$C2)); anim bank 0x12; spawned by $63
- hp 0; contact 5; shape 0x8B (contact (size index $0B)) contact [20, 24] weapon [15, 14] hitbox [30, 28]; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- behaviour: Sound $2B; keeps its own sub $42 explosion anim (despawns at id 0) with contact shape $8B. Every 2 frames it spawns explosion puffs (type $01, sub $42, shape 0, hp 0) at spawn-offset indices $10..$18 in order: (0,0),(12,-12),(-12,12),(-16,0),(16,0),(-12,-12),(12,12),(0,-16),(0,16) (dx,dy px, + = down), 9 in total, then stops.
- timing: {"puffs": 9, "puff_interval": 2}
- states: blast [anim 42] 
- child $01 sub 42: spawn offsets $10-$18; velocity none; behaviour explosion anim only; shape $00; hp 0; src 1C:9075-90B9
- sounds: ["$2B"]
- MM4: like MM4 $3B multi-explosion; MM6: None
- anims: 0x42 $BC68 6 x 3 f ids [34, 35, 36, 37, 38, 0], CHR 1K [4]

### $9B straight raw flight (1C:8DE2)

- stages []; routine 0x1C:$8DE2 (file 0x38DF2; fork: None); anim bank 0x14; spawned by $64
- hp None; contact 2; shape 0x87 (contact (size index $07)) contact [10, 14] weapon [5, 4] hitbox [10, 8]; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 128, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 128, Beat 0
- MM4: None; MM6: None
- anims: 0x9F $BF7E 1 x 3 f ids [19], CHR 1K [16]

### $B5 bank 03 routine A000 (not decoded)

- stages []; routine 0x03:$A000 (file 0x06010; fork: None); anim bank 0x14; spawned by $44
- hp None; contact 0; shape 0x80 (contact (size index $00)) contact [16, 20] weapon [11, 10] hitbox [22, 20]; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- MM4: None; MM6: None

### $B7 Dropped item

- stages []; routine 0x1D:$AE59 (file 0x3AE69; fork: 1D:$ADCC); anim bank 0x14; spawned by $B8
- hp None; contact 0; shape None (None) contact None weapon None hitbox None; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- behaviour: E7B7 gravity with probe $0468; on landing PC $ADED (collect logic of $B6). Lifetime $0480 from 255; blinks when <60; deleted at 0.
- MM4: None; MM6: None
- anims: 0x74 $BEC8 2 x 9 f ids [238, 239], CHR 1K [4]; 0x75 $BECC 2 x 9 f ids [240, 241], CHR 1K [4]; 0x76 $BED0 2 x 9 f ids [242, 243], CHR 1K [0, 4]; 0x77 $BED4 2 x 9 f ids [244, 245], CHR 1K [0, 4]; 0x78 $BED8 1 x 9 f ids [246], CHR 1K [4]

### $B8 Enemy explosion + drop roll

- stages []; routine 0x1D:$AE59 (file 0x3AE69; fork: 1D:$AE59); anim bank 0x12
- hp None; contact 0; shape None (None) contact None weapon None hitbox None; spawn flags None (None); death transform None; drop: none
- damage: B 0, Water 0, Gyro 0, Crystal 0, Napalm 0, Arrow 0, Stone 0, Gravity 0, Charge 0, Star 0, Beat 0
- behaviour: Set by death path (type $B8 sub $42, yvel FF.00). When anim phase==4 and $2F bit7 clear: RNG roll r (see _engine.rng) mod 50; thresholds 1D:$AF1B [14,10,8,3,2] scanned i=4..0, first r<thr selects sub $AF20 [77,74,75,78,76] and probe $AF25 [13,23,13,23,23]; none -> delete. Else becomes type $B7 (PC $ADCC), $0480=$FF lifetime, shape 0, dir 0, yvel FF.00.
- sounds: ["$2B on kill (from damage path)"]
- MM4: same structure as MM4 explosion/drop; MM6: None
- anims: 0x42 $BC68 6 x 3 f ids [34, 35, 36, 37, 38, 0], CHR 1K [4]

### $BE thrown rock

- stages [2]; routine 0x1C:$9ED0 (file 0x39EE0; fork: 1C:9ED0); anim bank 0x14; spawned by $BD
- hp 2; contact 6; shape 0xC1 (contact, shootable (size index $01)) contact [14, 18] weapon [9, 8] hitbox [18, 16]; spawn flags None (None); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 2, Gyro 2, Crystal 2, Napalm 2, Arrow 2, Stone 2, Gravity 2, Charge 2, Star 2, Beat 2
- behaviour: Gravity+floor move (E7B7 probe $07, 0.25 px/f^2); while airborne terrain-checked horizontal move (EA3F probe $0E). On landing or hitting a wall: sub $91 -> it shatters: type $5E, shape $81 (contact, not shootable), sound $2B, sub $92 (type $5E has no behaviour: 1C:9F0A RTS; the anim ends in id 0 = despawn). (Other subs, used by $33/$3E elsewhere: become the blast type $8C with shape $8B via 1D:A56C.)
- timing: {"gravity": 0.25}
- states: flying [anim 91] ; shatter (type 5E) [anim 92] contact damage while shown
- child $5E sub 92: spawn transform in place; velocity none; behaviour anim only (RTS), contact shape $81; shape $81; hp 0; src 1C:9EDE-9EFB
- sounds: ["$2B destroyed"]
- MM4: None; MM6: None
- anims: 0x91 $BF44 1 x 3 f ids [33], CHR 1K [37]; 0x92 $BF47 7 x 4 f ids [33, 34, 35, 36, 37, 38, 0], CHR 1K [37]

### $C4 hard-hat fragment (bouncing)

- stages [2]; routine 0x1D:$A1A4 (file 0x3A1B4; fork: 1D:A1A4); anim bank 0x12; spawned by $50
- hp 1; contact 3; shape 0xC6 (contact, shootable (size index $06)) contact [11, 15] weapon [6, 5] hitbox [12, 10]; spawn flags None (None); death transform None; drop: standard (explosion $B8 sub $42 rolls on death, see engine.item_drop)
- damage: B 1, Water 1, Gyro 1, Crystal 2, Napalm 6, Arrow 1, Stone 1, Gravity 1, Charge 1, Star 1, Beat 1
- behaviour: Lifetime counter $0468 = 240 at spawn; at 0 it explodes (A54D: type $01 sub $42, sound $2B). Each frame gravity+floor move (E7B7, vertical probe $13, gravity 0.25 px/f^2). While airborne: if dir has a horizontal bit, terrain-checked horizontal move (EA3F probe $1A) at its xvel; a wall turns it round (EC4A). On each landing: r = ($E6 += $E7 + C) & 1; xvel sub = $A1E4[r] ($58,$48 = 0.344/0.281 px/f, px byte stays 0), yvel = $A1E2[r].$A1E0[r] = 2.83 (r=0) or 3.47 (r=1) up: it keeps bouncing. The fragment with dir 0 only bounces vertically.
- timing: {"life": 240, "bounce_yvel": [2.83, 3.47], "xvel": [0.344, 0.281]}
- states: bounce [anim 73] 
- sounds: ["$2B on expiry"]
- MM4: None; MM6: None
- anims: 0x73 $BD7A 4 x 7 f ids [244, 245, 246, 245], CHR 1K [47]

## 9. Verification and caveats

- Nothing here was run in an emulator. Tables were decoded from the ROM; behaviours were read from code (R1 and four fork readers, one per stage).
- Player start / teleport landing position was not traced (player state code 1B:8045/$8069).
- Checkpoint byte 3 (written to $68): no reader found.
- Sprite CHR: frames resolve tiles by the record's bank for the first tile's slot, R3 = the buster weapon page (1 KB bank 6) for tiles $40-$7F, and R5 = R4+1. A record whose other tiles fall in a slot it does not assign would depend on other objects; none occur in these types.
- Common enemy names are mostly not identified (the ROM has none); names are descriptive.
- Type $B5 (Wave mid-boss child, bank 03 $A000) and the bodies of $46 / $B3 were not decoded here ($B3 = boss shell: R3).
- gen_enemy_data.py reads `mm3_anim`/`mm4_anim`; MM5 sequence entries carry `mm5_anim` plus `anim_id`/`frame_index` (the fallback path). Add `mm5_anim` there.
- The `chr` value of a sprite is the PPU sprite tile id; because MM5 swaps R2-R5 per object, two types can use the same id for different art: key by `tile` (file offset), not by `chr`.
