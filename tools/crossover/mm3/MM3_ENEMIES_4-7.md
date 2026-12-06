# Mega Man 3: enemies and gimmicks of Top, Snake, Spark and Shadow Man stages (4-7)

Source: the MM3 disassembly in `mm3/` and the US ROM (read-only). Companion data: `mm3_stage4-7.json` (same directory) holds the placements, room CHR/palettes, every number below and all sprite frames as ROM file offsets. Doc Robot and Wily stages are excluded; Robot Masters are only listed as spawns.

Conventions: speeds are px/frame written whole.sub in hex (sub/256); `y_vel` positive = UP unless a line says "+ = down"; timers are frames at 60 Hz; HP is out of 28; "routine $xx" is the AI index (`ent_routine`), which is also the index into the damage tables. Addresses are bank:CPU; file offset = 16 + bank*0x2000 + (addr & 0x1FFF).

## Engine rules that every enemy relies on

- **coordinates**: Objects live in 32 slots (0 = Mega Man, $01-$0F weapons, $10-$1F enemies/items; children are put in the first free slot $10-$1F). Position = x screen + x pixel (0-255) and y pixel (0-239) with y screen 0; the spawn table gives (screen, x, y) = the object's origin (sprite offsets are relative to it). Placement y values of 0-4 mean 'top of screen' (falls/drifts in), 240 means just below the bottom.
- **velocity_sign**: Most movement helpers use y_vel with + = UP (move_sprite_up/down, move_vertical_gravity, apply_y_speed subtract y_vel). Exceptions: the linear projectile routine $0F (Met bullets, Elec'n sparks) and the raw y adds in Bomb Flier / Parasyu / Elec'n flight ADD y_vel to y, so there + = DOWN. x_vel is a magnitude applied in the facing direction (ent_facing bit0 = right, bit1 = left); routine $8F aimed shots use facing bit3 = up.
- **gravity**: Entities: y_vel -= $00.55 (0.332 px/f^2) per frame while airborne (process_sprites stores $55 in the shared gravity byte each frame), terminal y_vel F9.00 (-7 px/f). The rest value after landing / reset_gravity is FF.AB (falls 0.33 px/f the next frame). The player uses $00.40 and rest FF.C0.
- **terrain_probes**: move_*_collide / move_vertical_gravity take Y = a probe-config index (right/down = even, left/up = odd). hprobe (floor/ceiling: y offset, x points): H00 (12,[-7,0,7]) H01 (-12,[-7,7]) H08 (8,[-7,7]) H09 (-8,[-7,7]) H0A (16,[-11,0,11]) H12 (4,[-3,3]) H18 (8,[-11,11]) H19 (-8,[-11,0,11]) H1A (12,[-7,7]) H1E (16,[-15,0,15]) H2A (28,[-11,0,11]); vprobe (walls: x offset, y points): V00 (8,[-11,0,11]) V08 (8,[-7,7]) V0A (12,[-11,0]) V10 (12,[-27,-11,0,16,27]) V18 (12,[-7,0,7]) V1A (12,[-7,0,7]) V1C (12,[-7,0,7]) V1E (4,[-3,3]); odd indexes mirror the even ones. move_vertical_gravity returns C=1 on landing (or ceiling); move_*_collide returns C=1 on a wall hit. move_sprite_* (no _collide) ignore terrain.
- **contact**: Every frame, for each enemy slot: if routine != 0 the weapon check runs; if hitbox bit7 is set the player contact check runs: |dx| < W[shape] and |dy| < H[shape] (H - 8 while the player slides), skipped while the entity is invisible (flags bit2), the player has i-frames, or is already in damage/death/victory. Damage = contact table (bank $0A $A000) indexed by ent_ROUTINE, not by type; a 0 entry still knocks the player back (PSTATE_DAMAGE) without HP loss. After the knockback the player gets 60 frames of invincibility. Player HP is 28.
- **hitbox_byte**: ent_hitbox: bit7 = hurts player on contact, bit6 = can be damaged by weapons, bit5 = reflects shots (tink), bits0-4 = shape. Player-contact range table (W,H per shape, $FB5B/$FB3B): W = 0F 14 14 14 10 20 18 14 10 18 18 0C 14 20 10 18 1C 14 40 0C 0C 0F 0C 10 28 18 28 2C 08 08 08 08; H = 13 1C 18 14 1C 28 16 1C 18 18 1C 10 24 24 34 14 20 0E 1C 1C 3C 1C 2C 14 2C 2C 14 34 0C 0C 0C 0C. Weapon range table ($FC23/$FC03): W = 0B 0F 0D 0F 0B 13 13 13 0B 13 13 05 0F 1B 0B 13 17 0F 13 07 07 0A 07 0B 23 0F 03 27 03 03 03 03; H = 0A 12 0E 0A 12 1E 0C 16 0E 0E 12 04 1A 1A 2A 0A 16 04 12 2E 32 12 22 0A 22 06 02 2A 02 02 02 02. These are centre-to-centre limits (|d| < value), already including the player's / shot's own half size.
- **weapon_damage**: check_weapon_hit (bank $1C): needs hitbox bit5 or bit6 (except routines that call the top-spin entry directly: Big Snakey, Tama A, Hologran). Shot vs bit5 (tink) or a 0 table entry: SFX $19, the shot bounces back (facing reversed, y_vel FC.00 = 4 px/f up, harmless). Otherwise SFX $18 and HP -= table[weapon][routine]; Spark Shock entries of $58 freeze the target instead of damaging it. The shot is removed (Top Spin is not). A surviving normal enemy gets hit-ack bit5 in ent_hp: no second hit that frame and it is not drawn for one frame (1-frame blink, no palette flash). Tables: bank $0A $A100 buster, $A200 needle, $A300 magnet, $A400 gemini, $A500 hard, $A600 top, $A700 snake, $A800 spark, $A900 shadow; there is no difficulty scaling in MM3.
- **death**: HP 0 (non-boss): anim $71 (explosion, 6 frames x 3 ticks, last def 0 deletes the object), hitbox 0, flags $90, routine $7A (Bolton: routine $00, i.e. no drop). Routine $7A at anim_state 4 rolls r = ((RNG $E7 = $E6+$E7+C) mod 100): r < 1 1-up (anim $FE, routine $69), < 10 small HP ($FA/$65), < 12 large HP ($F9/$64), < 27 small weapon ($FC/$67), < 29 large weapon ($FB/$66), else nothing (71%); no drop at all while boss_active bit7 is set. The dropped item keeps the slot, y_vel 0, timer 240 (vanishes), falls with gravity.
- **items**: Pickups: large HP +10, small HP +2, large weapon +10, small weapon +2, 1-up +1 (BCD, max 99), E-tank +1 (max 9). Item tiles $85/$87/$88/$BF exist identically in every $EC page used by these stages, so dropped items look right in every room.
- **spawning**: check_new_enemies: when the camera scrolls right, every spawn-table entry whose (screen,x) reaches camera_x+255 is spawned (when scrolling left, at the left edge); pointers $9E/$9F walk the table, which is sorted by screen (not always by x within a screen). How entries are spawned on vertical room transitions was not traced (unknown). spawn_enemy: status $80, flags/routine/hitbox/anim/HP from the bank $00 tables ($A000/$A100/$A200/$A300/$A400), x_vel from speed id ($A500 -> $A600 sub/$A700 whole), facing = toward the player (face_player), y_vel FF.AB, timer/var1-3 cleared. An entry is not spawned while a slot $10-$1F (even an inactive one that still holds it) has the same spawn id.
- **despawn**: Each frame (process_entity_display): an object whose x screen differs from the camera's is deleted (status 0, spawn id $FF) unless flags bit3 is set, in which case it may be up to 72 px off screen; y screen != 0 also deletes. Deleted enemies respawn when their spawn point scrolls in again; only collected placed items and opened surprise boxes set the killed bitmask ($0150, 32 bytes), which is cleared only when the stage is (re)started, not on death/checkpoint.
- **flags_byte**: ent_flags: bit7 active/drawn, bit6 hflip = facing right, bit5 behind BG, bit4 world coordinates, bit3 wide off-screen margin, bit2 invisible (also disables contact and weapon collision), bit1 SOLID platform (blocks the player horizontally and can be stood on), bit0 ONE-WAY platform (can be stood on only from above while falling). Platform tests use the same W/H shape table as contact (standing snaps with an 8 px overlap tolerance). Routine $14 (cloud) platforms also copy their velocity into the player's push vars $36 (bit0 right/bit1 left), $37/$38 (speed); the Top Man platform writes those directly (conveyor).
- **sprites**: anim id < $80 -> PRG bank $1A, >= $80 -> bank $1B (id&$7F), both mapped at $8000: sequence pointer lo $8000+i / hi $8080+i -> [last frame index, ticks, def ids...]; each frame shows for ticks+1 frames; a def id of 0 deletes the object. Def pointer lo $8100+d / hi $8200+d -> [count-1 (bit7: offsets in bank $14 instead of $19), layout L, (tile, attr) x count]. Offsets: bank $19/$14 pointer $BE00+L / $BF00+L -> (dy, dx) signed pairs; facing right uses layout L+1 and attr ^= $40. OAM y = object y + dy (the NES shows it one line lower). Boss slots use bank $15 instead.
- **chr_and_palettes**: Sprite CHR: tiles $00-$3F page 0 and $40-$7F page 1 (Mega Man / weapons / common items), $80-$BF = 1 KB page $EC and $C0-$FF = page $ED, set per room from bank $01 $A200 + param*2. Tile file offset = 0x40010 + page*0x400 + (tile&$3F)*16. Sprite palettes: SP0 = Mega Man's palette ($0F $0F $2C $11 for the buster; it CHANGES with the selected weapon, so enemy sprites drawn with palette 0 change colour too), SP1 = $0F $0F $30 $37 (fixed), SP2/SP3 = 8 bytes from bank $01 $A030 + param*8 (pointer high byte +1 when param*8 >= $100). Entry 0 of every palette is the backdrop colour (room BG palette entry 0).
- **room_table**: Stage bank (= stage id) $AA40 room config: bit7 = this room is entered by going UP from the previous one, bit6 = entered going DOWN, bit5 = horizontal scrolling, bits0-4 = number of extra screens. Rooms are consecutive in screen numbers. $AA60 = (CHR/palette param, room-data index) per room; $AA80/$AA81 = BG CHR pages; $AA82 + index*20 = 16 BG palette bytes + 4 palette-animation slots (bit7 active, bits0-6 animation id; the disassembly calls them 'connections'). Boss doors are BG metatiles handled by bank $10, not objects.
- **palette_animation**: Bank $09 palette_anim_update (paused during fades): each active slot steps through its sequence every N frames and writes 3 colours into the BG palette. Ids used here: $0B (Top, rooms with data index 1): BG pal 3 colours 1-3 = (31 31 21)(31 36 21)(31 39 21)(31 30 21), every 5 frames. $00 (Snake): BG pal 3 = (20 31 21)(20 21 21) every 9 frames. $07 (Spark): BG pal 1 = (20 32 26)(20 32 0F) every 3 frames; $08: BG pal 2 = (20 32 0F)(20 32 26) every 3 frames; $09: BG pal 3 = (1B 1B 0F)(1B 0F 1B) every 5 frames. $0A (Shadow): BG pal 1 = (26 16 06)(16 06 26)(06 26 16) every 9 frames.
- **rng**: Several AIs read the shared RNG bytes $E4-$E7 with adc chains (results depend on global state); treat their choices as uniformly random.

## Stage 4: Top Man (screens 0-21)

Top Man: 22 screens. Horizontal start (screens 0-3), then a run of single-screen vertical rooms going DOWN (4-6), horizontal 7-9, more drops (10, 11), Tama rooms 11 and 14 (a 2-screen room 12-13 between them), screen 15 entered going UP, the spinning-top room 16-19 (entered going up, scrolls horizontally), 20, boss 21.

BG CHR pages $58 $5A. Rooms:

| room | screens | cfg | scroll | param | $EC/$ED page (file) | SP2 | SP3 | BG pal 3 | pal anim |
|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-3 | $23 | horiz | $02 | 0C (0x43010) / 0D (0x43410) | 0F 0F 30 15 | 0F 0F 30 11 | 0F 31 21 21 | $0B |
| 1 | 4 | $40 | down | $31 | 08 (0x42010) / 35 (0x4D410) | 0F 0F 27 15 | 0F 0F 30 15 | 0F 27 17 00 | - |
| 2 | 5 | $40 | down | $0A | 08 (0x42010) / 19 (0x46410) | 0F 0F 30 19 | 0F 0F 30 15 | 0F 27 17 00 | - |
| 3 | 6 | $40 | down | $02 | 0C (0x43010) / 0D (0x43410) | 0F 0F 30 15 | 0F 0F 30 11 | 0F 27 17 00 | - |
| 4 | 7-9 | $62 | down horiz | $2D | 0C (0x43010) / 0D (0x43410) | 0F 0F 30 27 | 0F 0F 10 27 | 0F 31 21 21 | $0B |
| 5 | 10 | $40 | down | $00 | 08 (0x42010) / 09 (0x42410) | 0F 0F 30 27 | 0F 0F 30 15 | 0F 0F 0F 0F | - |
| 6 | 11 | $40 | down | $2B | 24 (0x49010) / 25 (0x49410) | 0F 0F 37 17 | 0F 0F 30 15 | 0F 0F 0F 0F | - |
| 7 | 12-13 | $61 | down horiz | $31 | 08 (0x42010) / 35 (0x4D410) | 0F 0F 27 15 | 0F 0F 30 15 | 0F 0F 0F 0F | - |
| 8 | 14 | $20 | horiz | $2B | 24 (0x49010) / 25 (0x49410) | 0F 0F 37 17 | 0F 0F 30 15 | 0F 0F 0F 0F | - |
| 9 | 15 | $80 | up | $00 | 08 (0x42010) / 09 (0x42410) | 0F 0F 30 27 | 0F 0F 30 15 | 0F 0F 0F 0F | - |
| 10 | 16-19 | $A3 | up horiz | $31 | 08 (0x42010) / 35 (0x4D410) | 0F 0F 27 15 | 0F 0F 30 15 | 0F 31 21 21 | $0B |
| 11 | 20 | $20 | horiz | $31 | 08 (0x42010) / 35 (0x4D410) | 0F 0F 27 15 | 0F 0F 30 15 | 0F 31 21 21 | $0B |
| 12 | 21 | $20 | horiz | $2A | 26 (0x49810) / 31 (0x4C410) | 0F 0F 27 15 | 0F 0F 30 26 | 0F 31 21 21 | $0B |

Gimmicks:

- Tama (giant cat mini-boss) on screens $0B (room 6) and $0E (room 8): objects $77 (drop-in), $72/$75 (static sprite parts), $73 (Tama A, yarn balls, the shootable 10-HP part) and $76 (Tama B, fleas). The cat body is BACKGROUND art in BG palette 3, which these rooms load as $0F $0F $0F $0F (black); init_tama writes 20 37 17 into it when it lands (floor y $48 on screen $0B, $78 on $0E) and Tama A's death fades it back to black. The fight does not lock the screen in the object code (screen locking, if any, is not in these routines: unknown).
- Spinning-top platforms ($27) on screens $11-$13: one-way platforms that loop vertically (spawn y 240 -> move up, y 4 -> move down, 1 px/f, wrapping through the screen), push a standing player sideways at 1 px/f with the direction reversing every 16 frames of contact, and down-movers drag the rider down.
- Bolton & Nutton ($20) on screens 1-3 and 6; only fire from the right half of the screen, at most 3 at a time.
- Komasaburo ($62) on screens 4, $0D, $10; Pickelman Bull ($12) on 8-9; Mechakkero ($26) on 1-3; Met ($09) on $0A, $0F.
- Palette animation $0B (BG palette 3 glitter, every 5 frames) in rooms using room data 1 (screens 0-3, 7-9, 16-21).
- Placed items: large HP screen 3 and $09, $0F; small HP x3 + large weapon on screen 5; 1-up on screen 9 (only killed-bit items never return).

Placements:

| # | screen | x | y | type | name | room |
|---|---|---|---|---|---|---|
| 0 | $01 | 24 | 136 | $20 | Bolton & Nutton | 0 |
| 1 | $01 | 72 | 120 | $20 | Bolton & Nutton | 0 |
| 2 | $01 | 184 | 136 | $20 | Bolton & Nutton | 0 |
| 3 | $01 | 248 | 184 | $26 | Mechakkero (hopping frog robot) | 0 |
| 4 | $02 | 88 | 184 | $26 | Mechakkero (hopping frog robot) | 0 |
| 5 | $02 | 184 | 72 | $20 | Bolton & Nutton | 0 |
| 6 | $02 | 216 | 136 | $26 | Mechakkero (hopping frog robot) | 0 |
| 7 | $03 | 40 | 184 | $26 | Mechakkero (hopping frog robot) | 0 |
| 8 | $03 | 72 | 40 | $20 | Bolton & Nutton | 0 |
| 9 | $03 | 88 | 136 | $20 | Bolton & Nutton | 0 |
| 10 | $03 | 136 | 72 | $26 | Mechakkero (hopping frog robot) | 0 |
| 11 | $03 | 184 | 72 | $50 | Large health energy (placed) | 0 |
| 12 | $04 | 62 | 48 | $62 | Komasaburo (top-spinning robot) | 1 |
| 13 | $05 | 151 | 90 | $51 | Small health energy (placed) | 2 |
| 14 | $05 | 152 | 152 | $52 | Large weapon energy (placed) | 2 |
| 15 | $05 | 168 | 90 | $51 | Small health energy (placed) | 2 |
| 16 | $05 | 184 | 90 | $51 | Small health energy (placed) | 2 |
| 17 | $06 | 152 | 104 | $20 | Bolton & Nutton | 3 |
| 18 | $08 | 72 | 164 | $12 | Pickelman Bull (bulldozer) | 4 |
| 19 | $09 | 40 | 68 | $12 | Pickelman Bull (bulldozer) | 4 |
| 20 | $09 | 104 | 88 | $55 | 1-up (placed) | 4 |
| 21 | $09 | 152 | 88 | $50 | Large health energy (placed) | 4 |
| 22 | $09 | 168 | 164 | $12 | Pickelman Bull (bulldozer) | 4 |
| 23 | $0A | 56 | 84 | $09 | Met (Metall) | 5 |
| 24 | $0A | 104 | 116 | $09 | Met (Metall) | 5 |
| 25 | $0B | 160 | 0 | $77 | Tama drop-in (init_tama) | 6 |
| 26 | $0B | 137 | 67 | $72 | Tama part (static sprite A) | 6 |
| 27 | $0B | 140 | 83 | $73 | Tama A (giant cat head: yarn ball thrower) | 6 |
| 28 | $0B | 199 | 63 | $75 | Tama part (static sprite B) | 6 |
| 29 | $0B | 172 | 47 | $76 | Tama B (giant cat paw: flea launcher) | 6 |
| 30 | $0D | 128 | 80 | $62 | Komasaburo (top-spinning robot) | 7 |
| 31 | $0E | 160 | 0 | $77 | Tama drop-in (init_tama) | 8 |
| 32 | $0E | 137 | 115 | $72 | Tama part (static sprite A) | 8 |
| 33 | $0E | 140 | 131 | $73 | Tama A (giant cat head: yarn ball thrower) | 8 |
| 34 | $0E | 199 | 111 | $75 | Tama part (static sprite B) | 8 |
| 35 | $0E | 172 | 95 | $76 | Tama B (giant cat paw: flea launcher) | 8 |
| 36 | $0F | 152 | 100 | $09 | Met (Metall) | 9 |
| 37 | $0F | 200 | 72 | $50 | Large health energy (placed) | 9 |
| 38 | $10 | 184 | 48 | $62 | Komasaburo (top-spinning robot) | 10 |
| 39 | $11 | 208 | 240 | $27 | Top Man stage rising/falling platform (spinning top) | 10 |
| 40 | $12 | 24 | 4 | $27 | Top Man stage rising/falling platform (spinning top) | 10 |
| 41 | $12 | 88 | 240 | $27 | Top Man stage rising/falling platform (spinning top) | 10 |
| 42 | $12 | 152 | 4 | $27 | Top Man stage rising/falling platform (spinning top) | 10 |
| 43 | $12 | 232 | 240 | $27 | Top Man stage rising/falling platform (spinning top) | 10 |
| 44 | $13 | 48 | 4 | $27 | Top Man stage rising/falling platform (spinning top) | 10 |
| 45 | $15 | 192 | 0 | $4B | Top Man (boss spawn / intro) | 12 |

## Stage 5: Snake Man (screens 0-25)

Snake Man: 26 screens. Horizontal 0-3, vertical climb (rooms entered going UP: 4, 5 = Big Snakey, 11-13, 14 = Big Snakey again, 18), horizontal 6-7, 8-10 (entered going DOWN), 15-17, cloud section 19-23, 24, boss 25.

BG CHR pages $40 $42. Rooms:

| room | screens | cfg | scroll | param | $EC/$ED page (file) | SP2 | SP3 | BG pal 3 | pal anim |
|---|---|---|---|---|---|---|---|---|---|
| 0 | 0-3 | $23 | horiz | $15 | 0A (0x42810) / 10 (0x44010) | 0F 0F 30 16 | 0F 0F 39 19 | 0F 20 31 21 | $00 |
| 1 | 4 | $80 | up | $15 | 0A (0x42810) / 10 (0x44010) | 0F 0F 30 16 | 0F 0F 39 19 | 0F 20 31 21 | $00 |
| 2 | 5 | $A0 | up horiz | $2C | 24 (0x49010) / 25 (0x49410) | 0F 0F 30 15 | 0F 39 19 15 | 0F 20 31 21 | $00 |
| 3 | 6-7 | $21 | horiz | $15 | 0A (0x42810) / 10 (0x44010) | 0F 0F 30 16 | 0F 0F 39 19 | 0F 20 31 21 | $00 |
| 4 | 8-10 | $62 | down horiz | $01 | 0A (0x42810) / 19 (0x46410) | 0F 0F 30 16 | 0F 0F 39 19 | 0F 20 31 21 | $00 |
| 5 | 11 | $80 | up | $17 | 13 (0x44C10) / 0B (0x42C10) | 0F 0F 30 16 | 0F 0F 30 19 | 0F 20 31 21 | $00 |
| 6 | 12 | $80 | up | $17 | 13 (0x44C10) / 0B (0x42C10) | 0F 0F 30 16 | 0F 0F 30 19 | 0F 20 31 21 | $00 |
| 7 | 13 | $80 | up | $17 | 13 (0x44C10) / 0B (0x42C10) | 0F 0F 30 16 | 0F 0F 30 19 | 0F 20 31 21 | $00 |
| 8 | 14 | $A0 | up horiz | $2C | 24 (0x49010) / 25 (0x49410) | 0F 0F 30 15 | 0F 39 19 15 | 0F 20 31 21 | $00 |
| 9 | 15-17 | $22 | horiz | $0C | 08 (0x42010) / 19 (0x46410) | 0F 0F 30 26 | 0F 0F 30 15 | 0F 20 31 21 | $00 |
| 10 | 18 | $80 | up | $06 | 13 (0x44C10) / 14 (0x45010) | 0F 0F 30 15 | 0F 0F 30 26 | 0F 20 31 21 | $00 |
| 11 | 19-23 | $A4 | up horiz | $06 | 13 (0x44C10) / 14 (0x45010) | 0F 0F 30 15 | 0F 0F 30 26 | 0F 20 31 21 | $00 |
| 12 | 24 | $20 | horiz | $06 | 13 (0x44C10) / 14 (0x45010) | 0F 0F 30 15 | 0F 0F 30 26 | 0F 20 31 21 | $00 |
| 13 | 25 | $20 | horiz | $26 | 2C (0x4B010) / 2D (0x4B410) | 0F 0F 27 15 | 0F 0F 30 29 | 0F 20 31 21 | $00 |

Gimmicks:

- Big Snakey mini-boss twice: screen 5 (room 2) and screen $0E (room 8), identical object sets: $71 head at (216,63) (10 HP, aimed 4 px/f shots in bursts of 2-4), $70 static sprite piece, eight invisible SOLID blocks $66 (shape $15) along the body at y 136-152 and one $67 (shape $14) at (228,80): the BG-drawn snake body is made standable/blocking by these invisible objects. While the head lives, bank $09 animates the BG body every 8 frames (nametable columns $21EC-$228C); its death clears 8 head metatiles with explosions.
- Cloud platforms ($0B) on screens $14-$17: invisible triggers at their placed positions; touching one starts a cloud that rises from the bottom of the screen (y $E8) at 0.8 px/f while zig-zagging at 0.5 px/f, respawning a copy every 180 frames. Bomb Fliers ($06) fly among them.
- Petit Snakey turrets ($60/$61) in the pipe sections (screens 1-2, 4, 6-7): aimed 3.4 px/f shots when the player is in their 7/16-turn firing arc.
- Two surprise boxes ($56) on screen $0D (room 7, solid until shot).
- Hammer Joe ($03) screens $0B-$0C, Bubukan ($04) screens 9-10 and $0F-$11, Jamacy ($05) screen $12, Potton ($01) screens 6-10, Dada ($00) screens 1-3. Large HP on screens 7 (x2) and $11.
- Palette animation $00: BG palette 3 colour 2 flickers 31/21 every 9 frames in every room.

Placements:

| # | screen | x | y | type | name | room |
|---|---|---|---|---|---|---|
| 0 | $01 | 40 | 112 | $00 | Dada (bouncing robot) | 0 |
| 1 | $01 | 72 | 84 | $60 | Petit Snakey (wall snake head, facing variant A) | 0 |
| 2 | $01 | 232 | 176 | $00 | Dada (bouncing robot) | 0 |
| 3 | $02 | 24 | 148 | $60 | Petit Snakey (wall snake head, facing variant A) | 0 |
| 4 | $02 | 168 | 116 | $60 | Petit Snakey (wall snake head, facing variant A) | 0 |
| 5 | $02 | 248 | 80 | $00 | Dada (bouncing robot) | 0 |
| 6 | $03 | 184 | 176 | $00 | Dada (bouncing robot) | 0 |
| 7 | $04 | 88 | 84 | $60 | Petit Snakey (wall snake head, facing variant A) | 1 |
| 8 | $04 | 120 | 116 | $60 | Petit Snakey (wall snake head, facing variant A) | 1 |
| 9 | $04 | 152 | 148 | $60 | Petit Snakey (wall snake head, facing variant A) | 1 |
| 10 | $05 | 104 | 144 | $66 | invisible solid block (Big Snakey body, wide) | 2 |
| 11 | $05 | 120 | 152 | $66 | invisible solid block (Big Snakey body, wide) | 2 |
| 12 | $05 | 136 | 144 | $66 | invisible solid block (Big Snakey body, wide) | 2 |
| 13 | $05 | 152 | 136 | $66 | invisible solid block (Big Snakey body, wide) | 2 |
| 14 | $05 | 168 | 144 | $66 | invisible solid block (Big Snakey body, wide) | 2 |
| 15 | $05 | 184 | 152 | $66 | invisible solid block (Big Snakey body, wide) | 2 |
| 16 | $05 | 200 | 144 | $66 | invisible solid block (Big Snakey body, wide) | 2 |
| 17 | $05 | 216 | 136 | $66 | invisible solid block (Big Snakey body, wide) | 2 |
| 18 | $05 | 228 | 80 | $67 | invisible solid block (Big Snakey neck, tall) | 2 |
| 19 | $05 | 208 | 39 | $70 | Big Snakey static sprite piece | 2 |
| 20 | $05 | 216 | 63 | $71 | Big Snakey (head) | 2 |
| 21 | $06 | 168 | 40 | $01 | Potton (propeller bomber) | 3 |
| 22 | $06 | 200 | 104 | $61 | Petit Snakey (variant B) | 3 |
| 23 | $06 | 232 | 136 | $61 | Petit Snakey (variant B) | 3 |
| 24 | $07 | 72 | 56 | $50 | Large health energy (placed) | 3 |
| 25 | $07 | 120 | 152 | $01 | Potton (propeller bomber) | 3 |
| 26 | $07 | 136 | 56 | $50 | Large health energy (placed) | 3 |
| 27 | $07 | 168 | 180 | $60 | Petit Snakey (wall snake head, facing variant A) | 3 |
| 28 | $07 | 216 | 136 | $01 | Potton (propeller bomber) | 3 |
| 29 | $09 | 144 | 56 | $01 | Potton (propeller bomber) | 4 |
| 30 | $09 | 176 | 180 | $04 | Bubukan (pole vaulter) | 4 |
| 31 | $09 | 224 | 72 | $01 | Potton (propeller bomber) | 4 |
| 32 | $0A | 48 | 104 | $01 | Potton (propeller bomber) | 4 |
| 33 | $0A | 80 | 180 | $04 | Bubukan (pole vaulter) | 4 |
| 34 | $0A | 160 | 72 | $01 | Potton (propeller bomber) | 4 |
| 35 | $0B | 168 | 128 | $03 | Hammer Joe | 5 |
| 36 | $0C | 108 | 96 | $03 | Hammer Joe | 6 |
| 37 | $0D | 152 | 184 | $56 | Surprise box (? box) | 7 |
| 38 | $0D | 184 | 184 | $56 | Surprise box (? box) | 7 |
| 39 | $0E | 104 | 144 | $66 | invisible solid block (Big Snakey body, wide) | 8 |
| 40 | $0E | 120 | 152 | $66 | invisible solid block (Big Snakey body, wide) | 8 |
| 41 | $0E | 136 | 144 | $66 | invisible solid block (Big Snakey body, wide) | 8 |
| 42 | $0E | 152 | 136 | $66 | invisible solid block (Big Snakey body, wide) | 8 |
| 43 | $0E | 168 | 144 | $66 | invisible solid block (Big Snakey body, wide) | 8 |
| 44 | $0E | 184 | 152 | $66 | invisible solid block (Big Snakey body, wide) | 8 |
| 45 | $0E | 200 | 144 | $66 | invisible solid block (Big Snakey body, wide) | 8 |
| 46 | $0E | 216 | 136 | $66 | invisible solid block (Big Snakey body, wide) | 8 |
| 47 | $0E | 228 | 80 | $67 | invisible solid block (Big Snakey neck, tall) | 8 |
| 48 | $0E | 208 | 39 | $70 | Big Snakey static sprite piece | 8 |
| 49 | $0E | 216 | 63 | $71 | Big Snakey (head) | 8 |
| 50 | $0F | 232 | 116 | $04 | Bubukan (pole vaulter) | 9 |
| 51 | $10 | 56 | 116 | $04 | Bubukan (pole vaulter) | 9 |
| 52 | $11 | 40 | 40 | $50 | Large health energy (placed) | 9 |
| 53 | $11 | 72 | 180 | $04 | Bubukan (pole vaulter) | 9 |
| 54 | $11 | 216 | 180 | $04 | Bubukan (pole vaulter) | 9 |
| 55 | $12 | 120 | 80 | $05 | Jamacy (vertical bobbing spike) | 10 |
| 56 | $14 | 24 | 184 | $0B | Cloud platform | 11 |
| 57 | $14 | 120 | 152 | $0B | Cloud platform | 11 |
| 58 | $14 | 216 | 88 | $0B | Cloud platform | 11 |
| 59 | $15 | 56 | 184 | $0B | Cloud platform | 11 |
| 60 | $15 | 88 | 72 | $06 | Bomb Flier | 11 |
| 61 | $15 | 152 | 56 | $0B | Cloud platform | 11 |
| 62 | $15 | 184 | 152 | $06 | Bomb Flier | 11 |
| 63 | $15 | 216 | 104 | $06 | Bomb Flier | 11 |
| 64 | $15 | 248 | 120 | $0B | Cloud platform | 11 |
| 65 | $16 | 24 | 40 | $06 | Bomb Flier | 11 |
| 66 | $16 | 88 | 72 | $06 | Bomb Flier | 11 |
| 67 | $16 | 136 | 104 | $06 | Bomb Flier | 11 |
| 68 | $16 | 184 | 184 | $0B | Cloud platform | 11 |
| 69 | $17 | 56 | 168 | $06 | Bomb Flier | 11 |
| 70 | $17 | 88 | 72 | $06 | Bomb Flier | 11 |
| 71 | $17 | 120 | 104 | $06 | Bomb Flier | 11 |
| 72 | $17 | 152 | 104 | $06 | Bomb Flier | 11 |
| 73 | $17 | 200 | 136 | $06 | Bomb Flier | 11 |
| 74 | $19 | 208 | 0 | $4C | Snake Man (boss spawn / intro) | 13 |

## Stage 6: Spark Man (screens 0-23)

Spark Man: 24 screens. Screen 0 (entered going up), horizontal 1-4 (entered going up), 5 (up), 6-8 (up, horizontal), 9 (up), 10-11 (up), single screens 12-14 going DOWN, 15-17 (down, horizontal), 18-21 (down, horizontal), 22, boss 23.

BG CHR pages $54 $56. Rooms:

| room | screens | cfg | scroll | param | $EC/$ED page (file) | SP2 | SP3 | BG pal 3 | pal anim |
|---|---|---|---|---|---|---|---|---|---|
| 0 | 0 | $80 | up | $08 | 15 (0x45410) / 17 (0x45C10) | 0F 0F 30 19 | 0F 0F 30 16 | 0F 1B 1B 0F | $07,$08,$09 |
| 1 | 1-4 | $A3 | up horiz | $1A | 0C (0x43010) / 16 (0x45810) | 0F 0F 30 27 | 0F 0F 30 11 | 0F 1B 1B 0F | $07,$08,$09 |
| 2 | 5 | $80 | up | $17 | 13 (0x44C10) / 0B (0x42C10) | 0F 0F 30 16 | 0F 0F 30 19 | 0F 1B 1B 0F | $07,$08,$09 |
| 3 | 6-8 | $A2 | up horiz | $03 | 0C (0x43010) / 0E (0x43810) | 0F 0F 30 15 | 0F 0F 30 11 | 0F 1B 1B 0F | $07,$08,$09 |
| 4 | 9 | $80 | up | $2D | 0C (0x43010) / 0D (0x43410) | 0F 0F 30 27 | 0F 0F 10 27 | 0F 1B 1B 0F | $07,$08,$09 |
| 5 | 10-11 | $A1 | up horiz | $08 | 15 (0x45410) / 17 (0x45C10) | 0F 0F 30 19 | 0F 0F 30 16 | 0F 1B 1B 0F | $07,$08,$09 |
| 6 | 12 | $40 | down | $00 | 08 (0x42010) / 09 (0x42410) | 0F 0F 30 27 | 0F 0F 30 15 | 0F 1B 1B 0F | $07,$08,$09 |
| 7 | 13 | $40 | down | $00 | 08 (0x42010) / 09 (0x42410) | 0F 0F 30 27 | 0F 0F 30 15 | 0F 1B 1B 0F | $07,$08,$09 |
| 8 | 14 | $40 | down | $00 | 08 (0x42010) / 09 (0x42410) | 0F 0F 30 27 | 0F 0F 30 15 | 0F 20 10 16 | $07,$08 |
| 9 | 15-17 | $62 | down horiz | $32 | 08 (0x42010) / 3B (0x4EC10) | 0F 0F 30 10 | 0F 16 30 10 | 0F 20 10 16 | $07,$08 |
| 10 | 18-21 | $63 | down horiz | $02 | 0C (0x43010) / 0D (0x43410) | 0F 0F 30 15 | 0F 0F 30 11 | 0F 1B 1B 0F | $07,$08,$09 |
| 11 | 22 | $20 | horiz | $00 | 08 (0x42010) / 09 (0x42410) | 0F 0F 30 27 | 0F 0F 30 15 | 0F 1B 1B 0F | $07,$08,$09 |
| 12 | 23 | $20 | horiz | $28 | 32 (0x4C810) / 30 (0x4C010) | 0F 0F 27 15 | 0F 0F 30 26 | 0F 1B 1B 0F | $07,$08,$09 |

Gimmicks:

- Electric Gabyoall pairs ($64 short, $65 tall) on screens 1, 3 and 8: two-node electrodes sliding at 0.5 px/f along the floor; the nodes always hurt, and the gap between them is electrified during the zap animation.
- Spark elevators ($2D) on screens 6-7 and $13-$15: one-way platforms that rise (accelerating to 3 px/f) when stood on, stop at y $3A, then sink back home at 1 px/f.
- Junk block droppers ($63) on screens $10-$11: invisible sources that stack solid, destructible 8-HP blocks (y $90 then $70) every 91 frames while the player is within 60 px horizontally.
- Elec'n ($24) screens 2-4, Peterchy ($36) screens 0, $0A, $0B, Bolton & Nutton ($20) screens $13-$15, Hammer Joe screen 5, Pickelman Bull screen 9; small weapon energy x4 on screen $12.
- Palette animations $07/$08 (BG palettes 1 and 2 colour 3 flash 26/0F every 3 frames: electricity) and $09 (BG palette 3, every 5 frames); rooms with room data 1 (screens 14-17) run only $07/$08.

Placements:

| # | screen | x | y | type | name | room |
|---|---|---|---|---|---|---|
| 0 | $00 | 72 | 88 | $36 | Peterchy (walking eye) | 0 |
| 1 | $01 | 168 | 112 | $64 | Electric Gabyoall pair (short, Spark stage) | 1 |
| 2 | $02 | 144 | 84 | $24 | Elec'n | 1 |
| 3 | $03 | 16 | 84 | $24 | Elec'n | 1 |
| 4 | $03 | 104 | 128 | $65 | Electric Gabyoall pair (tall, Spark stage) | 1 |
| 5 | $03 | 144 | 84 | $24 | Elec'n | 1 |
| 6 | $03 | 232 | 128 | $65 | Electric Gabyoall pair (tall, Spark stage) | 1 |
| 7 | $04 | 16 | 84 | $24 | Elec'n | 1 |
| 8 | $05 | 112 | 80 | $03 | Hammer Joe | 2 |
| 9 | $06 | 248 | 200 | $2D | Spark Man stage elevator (rising platform) | 3 |
| 10 | $07 | 56 | 152 | $2D | Spark Man stage elevator (rising platform) | 3 |
| 11 | $07 | 104 | 216 | $2D | Spark Man stage elevator (rising platform) | 3 |
| 12 | $07 | 152 | 136 | $2D | Spark Man stage elevator (rising platform) | 3 |
| 13 | $08 | 120 | 112 | $64 | Electric Gabyoall pair (short, Spark stage) | 3 |
| 14 | $08 | 216 | 112 | $64 | Electric Gabyoall pair (short, Spark stage) | 3 |
| 15 | $09 | 56 | 164 | $12 | Pickelman Bull (bulldozer) | 4 |
| 16 | $09 | 104 | 88 | $50 | Large health energy (placed) | 4 |
| 17 | $09 | 152 | 88 | $52 | Large weapon energy (placed) | 4 |
| 18 | $0A | 208 | 152 | $36 | Peterchy (walking eye) | 5 |
| 19 | $0B | 16 | 152 | $36 | Peterchy (walking eye) | 5 |
| 20 | $0B | 72 | 152 | $36 | Peterchy (walking eye) | 5 |
| 21 | $0B | 118 | 152 | $36 | Peterchy (walking eye) | 5 |
| 22 | $10 | 80 | 64 | $63 | Junk block dropper (Spark stage) | 9 |
| 23 | $10 | 240 | 64 | $63 | Junk block dropper (Spark stage) | 9 |
| 24 | $11 | 144 | 64 | $63 | Junk block dropper (Spark stage) | 9 |
| 25 | $12 | 200 | 188 | $53 | Small weapon energy (placed) | 10 |
| 26 | $12 | 216 | 188 | $53 | Small weapon energy (placed) | 10 |
| 27 | $12 | 232 | 188 | $53 | Small weapon energy (placed) | 10 |
| 28 | $12 | 248 | 188 | $53 | Small weapon energy (placed) | 10 |
| 29 | $13 | 200 | 184 | $2D | Spark Man stage elevator (rising platform) | 10 |
| 30 | $13 | 216 | 72 | $20 | Bolton & Nutton | 10 |
| 31 | $14 | 8 | 144 | $2D | Spark Man stage elevator (rising platform) | 10 |
| 32 | $14 | 24 | 56 | $20 | Bolton & Nutton | 10 |
| 33 | $14 | 104 | 88 | $20 | Bolton & Nutton | 10 |
| 34 | $14 | 152 | 152 | $2D | Spark Man stage elevator (rising platform) | 10 |
| 35 | $14 | 184 | 56 | $20 | Bolton & Nutton | 10 |
| 36 | $14 | 248 | 104 | $20 | Bolton & Nutton | 10 |
| 37 | $15 | 8 | 200 | $2D | Spark Man stage elevator (rising platform) | 10 |
| 38 | $15 | 40 | 72 | $20 | Bolton & Nutton | 10 |
| 39 | $15 | 104 | 104 | $20 | Bolton & Nutton | 10 |
| 40 | $17 | 216 | 0 | $4D | Spark Man (boss spawn / intro) | 12 |

## Stage 7: Shadow Man (screens 0-22)

Shadow Man: 23 screens. Single screens 0-2 going DOWN, 3-4 (down, horizontal), Proto Man screen 5 (down), 6-12 (down, 7 screens horizontal), 13-20 (8 screens horizontal), 21, boss 22.

BG CHR pages $5C $5E. Rooms:

| room | screens | cfg | scroll | param | $EC/$ED page (file) | SP2 | SP3 | BG pal 3 | pal anim |
|---|---|---|---|---|---|---|---|---|---|
| 0 | 0 | $40 | down | $06 | 13 (0x44C10) / 14 (0x45010) | 0F 0F 30 15 | 0F 0F 30 26 | 0F 30 28 07 | $0A |
| 1 | 1 | $40 | down | $06 | 13 (0x44C10) / 14 (0x45010) | 0F 0F 30 15 | 0F 0F 30 26 | 0F 30 28 07 | $0A |
| 2 | 2 | $40 | down | $06 | 13 (0x44C10) / 14 (0x45010) | 0F 0F 30 15 | 0F 0F 30 26 | 0F 30 28 07 | $0A |
| 3 | 3-4 | $61 | down horiz | $2D | 0C (0x43010) / 0D (0x43410) | 0F 0F 30 27 | 0F 0F 10 27 | 0F 30 28 07 | $0A |
| 4 | 5 | $40 | down | $0E | 1D (0x47410) / 1F (0x47C10) | 0F 0F 10 15 | 0F 0F 00 00 | 0F 30 28 07 | $0A |
| 5 | 6-12 | $66 | down horiz | $08 | 15 (0x45410) / 17 (0x45C10) | 0F 0F 30 19 | 0F 0F 30 16 | 0F 30 28 07 | $0A |
| 6 | 13-20 | $67 | down horiz | $30 | 08 (0x42010) / 0D (0x43410) | 0F 0F 30 15 | 0F 0F 30 11 | 0F 30 28 07 | $0A |
| 7 | 21 | $20 | horiz | $00 | 08 (0x42010) / 09 (0x42410) | 0F 0F 30 27 | 0F 0F 30 15 | 0F 30 28 07 | $0A |
| 8 | 22 | $20 | horiz | $29 | 2E (0x4B810) / 2F (0x4BC10) | 0F 0F 27 15 | 0F 0F 30 11 | 0F 30 28 07 | $0A |

Gimmicks:

- Lights out: Holograns ($3A) at y 32 on screens 8-$0C. When one comes within 97 px it fades the BG palette to black in 5 steps (every 4 frames) and starts 12 scrolling 'star' overlay sprites; the lights come back only when that Hologran dies or leaves the screen. Sprites keep their colours. This is the stage's darkness gimmick.
- Proto Man ($3E) on screen 5: whistle cutscene (player frozen 180 frames), 28-HP fight; when he leaves, metatiles $31/$32 of the screen (x 32-95, y 192-223) are cleared: a hole opens in the floor (the way on).
- Walking Bombs ($37) screens 8-$0B explode into a 9-part blast (6 damage) when shot.
- Parasyu ($38) screens $10-$12 (spawn at y 4, invisible until the player is within 100 px), Yambow ($08) screens $13-$14, Peterchy ($36) screens 6-$0C, Mechakkero ($26) 3, $0D-$0F, $12, New Shotman ($02) screen 1, Pickelman Bull ($12) screen 4, four small weapon energies on screen $0D.
- Palette animation $0A: BG palette 1 cycles 26/16/06 every 9 frames.

Placements:

| # | screen | x | y | type | name | room |
|---|---|---|---|---|---|---|
| 0 | $01 | 128 | 132 | $02 | New Shotman | 1 |
| 1 | $03 | 148 | 152 | $26 | Mechakkero (hopping frog robot) | 3 |
| 2 | $03 | 244 | 184 | $26 | Mechakkero (hopping frog robot) | 3 |
| 3 | $04 | 168 | 132 | $12 | Pickelman Bull (bulldozer) | 3 |
| 4 | $05 | 48 | 0 | $3E | Proto Man (Shadow stage encounter) | 4 |
| 5 | $06 | 208 | 120 | $36 | Peterchy (walking eye) | 5 |
| 6 | $07 | 16 | 120 | $36 | Peterchy (walking eye) | 5 |
| 7 | $07 | 144 | 184 | $36 | Peterchy (walking eye) | 5 |
| 8 | $07 | 176 | 152 | $36 | Peterchy (walking eye) | 5 |
| 9 | $07 | 208 | 104 | $36 | Peterchy (walking eye) | 5 |
| 10 | $08 | 16 | 104 | $36 | Peterchy (walking eye) | 5 |
| 11 | $08 | 40 | 32 | $3A | Hologran (lights-out hologram) | 5 |
| 12 | $08 | 168 | 116 | $37 | Walking Bomb (Shadow stage bomb walker) | 5 |
| 13 | $08 | 208 | 120 | $36 | Peterchy (walking eye) | 5 |
| 14 | $09 | 72 | 32 | $3A | Hologran (lights-out hologram) | 5 |
| 15 | $09 | 104 | 116 | $37 | Walking Bomb (Shadow stage bomb walker) | 5 |
| 16 | $09 | 240 | 88 | $36 | Peterchy (walking eye) | 5 |
| 17 | $0A | 104 | 84 | $37 | Walking Bomb (Shadow stage bomb walker) | 5 |
| 18 | $0A | 136 | 32 | $3A | Hologran (lights-out hologram) | 5 |
| 19 | $0A | 168 | 116 | $37 | Walking Bomb (Shadow stage bomb walker) | 5 |
| 20 | $0B | 112 | 120 | $36 | Peterchy (walking eye) | 5 |
| 21 | $0B | 200 | 32 | $3A | Hologran (lights-out hologram) | 5 |
| 22 | $0B | 240 | 116 | $37 | Walking Bomb (Shadow stage bomb walker) | 5 |
| 23 | $0C | 16 | 88 | $36 | Peterchy (walking eye) | 5 |
| 24 | $0C | 176 | 120 | $36 | Peterchy (walking eye) | 5 |
| 25 | $0C | 200 | 32 | $3A | Hologran (lights-out hologram) | 5 |
| 26 | $0D | 80 | 92 | $53 | Small weapon energy (placed) | 6 |
| 27 | $0D | 112 | 92 | $53 | Small weapon energy (placed) | 6 |
| 28 | $0D | 144 | 92 | $53 | Small weapon energy (placed) | 6 |
| 29 | $0D | 176 | 92 | $53 | Small weapon energy (placed) | 6 |
| 30 | $0D | 208 | 184 | $26 | Mechakkero (hopping frog robot) | 6 |
| 31 | $0E | 120 | 184 | $26 | Mechakkero (hopping frog robot) | 6 |
| 32 | $0E | 168 | 152 | $26 | Mechakkero (hopping frog robot) | 6 |
| 33 | $0F | 40 | 120 | $26 | Mechakkero (hopping frog robot) | 6 |
| 34 | $0F | 232 | 88 | $26 | Mechakkero (hopping frog robot) | 6 |
| 35 | $10 | 184 | 4 | $38 | Parasyu (parachute bomb) | 6 |
| 36 | $10 | 232 | 4 | $38 | Parasyu (parachute bomb) | 6 |
| 37 | $11 | 72 | 4 | $38 | Parasyu (parachute bomb) | 6 |
| 38 | $11 | 136 | 4 | $38 | Parasyu (parachute bomb) | 6 |
| 39 | $11 | 232 | 4 | $38 | Parasyu (parachute bomb) | 6 |
| 40 | $12 | 56 | 4 | $38 | Parasyu (parachute bomb) | 6 |
| 41 | $12 | 136 | 4 | $38 | Parasyu (parachute bomb) | 6 |
| 42 | $12 | 248 | 152 | $26 | Mechakkero (hopping frog robot) | 6 |
| 43 | $13 | 232 | 24 | $08 | Yambow (dragonfly) | 6 |
| 44 | $14 | 136 | 24 | $08 | Yambow (dragonfly) | 6 |
| 45 | $16 | 192 | 0 | $4E | Shadow Man (boss spawn / intro) | 8 |

## Types

Ranges are centre-to-centre limits: contact when |dx| < W and |dy| < H. Damage columns: buster / needle / magnet / gemini / hard / top / snake / spark / shadow ("frz" = Spark Shock freezes it, 0 = the shot tinks).

### $00 Dada (bouncing robot)

- stages: 5; HP 1; contact damage 2 (table 2)
- flags $90 (active/drawn, world coords); hitbox $C1 shape $01, contact range [20, 28], weapon range [15, 18]
- weapon damage: 1 / 1 / 1 / 1 / 1 / 1 / 1 / frz / 1; buster hits: 1
- initial x speed 01.80 (1.5 px/f); routine $02, AI main_dada (routine $02, bank $1D $8AFB); spawn anim $21
- animations: $21 4 fr x 3 (defs $35 $36 $37 $38)
- anim usage: bounce $21
- tile offsets computed for stage 5 room 0 ($EC=0A, $ED=10)

Walks in its facing direction at its spawn x speed 01.80 (1.5 px/f) with wall probes $0A/$0B (stops at walls but never turns on a wall hit) and falls with gravity (floor probe $0A). Every landing re-launches it with y_vel from a 3-step table: 03.44, 03.44, 07.EA (+ = up; two small hops then a big jump, repeating). A counter starting at 3 is decremented each landing; when it reaches 0 the Dada re-faces the player (face_player) and the counter resets to 3, so it turns toward Mega Man on every third landing. It never changes animation (anim $21 free-runs).

### $01 Potton (propeller bomber)

- stages: 5; HP 1; contact damage 2 (table 2)
- flags $90 (active/drawn, world coords); hitbox $C0 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 1 / 1 / 1 / 1 / 1 / 1 / 1 / frz / 1; buster hits: 1
- initial x speed 01.00 (1.0 px/f); routine $03, AI main_potton (routine $03, bank $1D $8B58); spawn anim $22
- animations: $22 2 fr x 3 (defs $39 $3A); $23 7 fr x 3 (defs $3F $4B $40 $4C $41 $4D $4D); $24 2 fr x 3 (defs $3B $3C); $25 2 fr x 3 (defs $3D $3E)
- anim usage: fly $22; stop $23; open $24; child: Copipi (dropped bomb) $25
- tile offsets computed for stage 5 room 3 ($EC=0A, $ED=10)

Flies horizontally at 01.00 px/f (wall probes $08/$09, reverses on wall hit), no gravity. State 0: when |dx| to player < 4 px it switches to anim $23 (stops moving while anim $23 is shown). When anim $23 reaches anim_state 6 it drops one Copipi and switches to anim $24; with anim $24 it resumes flying (same speed, still reversing on walls) and never drops again (state stays 1).

- child **Copipi (dropped bomb)**: anim $25, routine $04 main_copipi, hitbox $C0, HP 1, contact 4; spawn: at parent x, parent y+17 ($11), parent facing. reset_gravity then falls (gravity probe $08, no horizontal motion). On landing becomes the explosion anim $71 with routine $00. Its hitbox ($C0) is NOT cleared, so while the explosion plays it still touches the player with routine $00 = contact damage 0 (the player is still knocked back, PSTATE_DAMAGE, but loses no HP). Weapon damage table for routine $04: 1 for every weapon, Spark = freeze.

### $02 New Shotman

- stages: 7; HP 3; contact damage 4 (table 4)
- flags $90 (active/drawn, world coords); hitbox $C2 shape $02, contact range [20, 24], weapon range [13, 14]
- weapon damage: 1 / 1 / 2 / 2 / 3 / 3 / 1 / frz / 3; buster hits: 3
- initial x speed 00.00 (0.0 px/f); routine $05, AI main_new_shotman (routine $05, bank $1D $9DB4); spawn anim $59
- animations: $59 2 fr x 9 (defs $97 $98); $5A 2 fr x 9 (defs $99 $98); $73 1 fr x 9 (defs $F8)
- anim usage: idle $59; shoot $5A; child: lobbed shot $73; child: horizontal bullet $73
- tile offsets computed for stage 7 room 1 ($EC=13, $ED=14)

Stationary. Two independent timers. (1) Lob shots: in shoot state (status bit1 clear), when |dx| < 80 ($50) and the shot cooldown var2 = 0: anim $5A, face player, spawn a lobbed shot, cooldown 30 frames. Each time the cooldown expires the shot count increments; after 2 lobs it sets a 120-frame ($78) walk-state wait (no lobs) and then returns to the shoot state. Lob x speed by |dx| at the moment of firing: < 31 -> 00.80, < 46 -> 01.00, < 61 -> 01.80, otherwise 02.00. (2) Horizontal pair: a timer starting at 30 fires a pair of bullets (one left, one right) every 30 frames; after 3 pairs the next wait is 90 frames ($5A) instead of 30. Anim $5A returns to $59 when its sequence completes.

- child **lobbed shot**: anim $73, routine $0C main_shotman_bullet, hitbox $8B, HP 0, contact 2; spawn: parent x, parent y-16, parent facing; y_vel 04.00 (+ = up). Gravity probe $12 (falls with entity gravity 00.55/f^2), moves horizontally with wall probes $1E/$1F; on floor or wall contact becomes explosion anim $71. Contact only, cannot be shot.
- child **horizontal bullet**: anim $73, routine $1B straight mover, hitbox $8B, HP 0, contact 2; spawn: parent x +/-15 ($0F / $F1 by facing), parent y-4; x_vel 01.80. Straight horizontal flight at 01.80, no terrain check; despawns off screen.

### $03 Hammer Joe

- stages: 5, 6; HP 8; contact damage 4 (table 4)
- flags $90 (active/drawn, world coords); hitbox $A1 shape $01, contact range [20, 28], weapon range [15, 18]
- weapon damage: 1 / 1 / 4 / 4 / 8 / 0 / 0 / 0 / 2; buster hits: 8
- initial x speed 00.00 (0.0 px/f); routine $06, AI main_hammer_joe (routine $06, bank $1D $8BFD); spawn anim $26
- animations: $26 4 fr x 3 (defs $42 $43 $44 $45); $27 25 fr x 3 (defs $46 $47 $8A $8B $8C $47 $8A $8B $8C $47 $48 $48 $48 $48 $48 $48 $48 $48 $48 $48 $48 $48 $48 $48 $48); $28 2 fr x 3 (defs $49 $4A)
- anim usage: guard $26; throw $27; child: hammer $28
- tile offsets computed for stage 5 room 5 ($EC=13, $ED=0B)

Stationary. Hitbox $A1 while guarding (contact + tink: shots reflect). Faces the player; after a 30-frame shield timer it plays anim $27 and its hitbox is xored with $60 (-> $C1: contact + vulnerable). At anim_state $0A with anim_frame 0 it throws one hammer. When anim $27 finishes it returns to anim $26 and becomes invulnerable again; the cycle repeats.

- child **hammer**: anim $28, routine $2D straight mover, hitbox $C0, HP 1, contact 2; spawn: parent x +/-19 by facing, parent y-6; x_vel 03.33. Straight horizontal flight at 03.33 (3.2 px/f), no terrain check; shootable (1 HP).

### $04 Bubukan (pole vaulter)

- stages: 5; HP 4; contact damage 4 (table 4)
- flags $98 (active/drawn, world coords, wide 72px despawn margin); hitbox $A2 shape $02, contact range [20, 24], weapon range [13, 14]
- weapon damage: 1 / 1 / 0 / 2 / 0 / 4 / 1 / frz / 4; buster hits: 4
- initial x speed 02.00 (2.0 px/f); routine $08, AI main_bubukan (routine $08, bank $1D $8CD3); spawn anim $69
- animations: $69 4 fr x 9 (defs $DA $DB $DC $DB); $6A 3 fr x 9 (defs $DD $DE $DE); $6B 4 fr x 9 (defs $DF $E0 $E1 $E2); $6D 4 fr x 9 (defs $E4 $E5 $E6 $E5); $6C 1 fr x 9 (defs $E3)
- anim usage: run $69; crouch $6A; vault $6B; land $6D; child: dropped pole $6C
- tile offsets computed for stage 5 room 4 ($EC=0A, $ED=19)

Runs toward its facing at 02.00 px/f with terrain collision (wall probes $00/$01, gravity). Hitbox $A2 (tink: shots reflect off the pole). When |dx| < 64 it crouches (anim $6A); then vaults: anim $6B, hitbox xor $60 -> $C2 (vulnerable), y-16, y_vel 07.4D up, and drops the pole as a child. On landing: anim $6D, faces the player, pauses 16 frames, then runs again at 02.00 (no further vault).

- child **dropped pole**: anim $6C, routine $09 (apply_y_speed), hitbox $C2, HP -, contact 2; spawn: parent x +/-32, y_vel 03.44. Arcs with entity gravity via apply_y_speed, no terrain collision; falls off screen.

### $05 Jamacy (vertical bobbing spike)

- stages: 5; HP 1; contact damage 2 (table 2)
- flags $90 (active/drawn, world coords); hitbox $C0 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 1 / 1 / 1 / 1 / 1 / 1 / 1 / frz / 1; buster hits: 1
- initial x speed 00.00 (0.0 px/f); routine $15, AI main_jamacy (routine $15, bank $1D $8DCB); spawn anim $4F
- animations: $4F 2 fr x 9 (defs $9E $9F)
- anim usage: idle $4F
- tile offsets computed for stage 5 room 10 ($EC=13, $ED=14)

Moves vertically only, y speed 00.C0 (0.75 px/f), no terrain checks. Facing bit0 = moving up. The first half-period is 96 frames ($60 from the jamacy table for routine $15); on each timer expiry it reverses and the timer is set to 192 frames, so it oscillates over 72 px around a point 36 px from its spawn.

### $06 Bomb Flier

- stages: 5; HP 3; contact damage 2 (table 2)
- flags $90 (active/drawn, world coords); hitbox $83 shape $03, contact range [20, 20], weapon range [15, 10]
- weapon damage: 1 / 1 / 3 / 3 / 3 / 3 / 3 / frz / 3; buster hits: 3
- initial x speed 01.00 (1.0 px/f); routine $0A, AI main_bomb_flier (routine $0A, bank $1D $8E14); spawn anim $47
- animations: $47 4 fr x 3 (defs $8D $8E $8F $90); $48 4 fr x 5 (defs $93 $91 $92 $94); $49 2 fr x 3 (defs $95 $96)
- anim usage: fly $47; hit $48 $49
- tile offsets computed for stage 5 room 11 ($EC=13, $ED=14)

Flies a looping wave: a 14-step velocity table, each step held 5 frames (indexes 9,A,B,C,D,E,F,1,2,3,4,5,6,7 of 16-entry tables). y table (raw add, + = DOWN): FE.CD FE.E5 FF.27 FF.8B 00.00 00.75 00.D9 01.1B 01.33 01.1B 00.D9 00.75 00.00 FF.8B FF.27 FE.E5; x table (absolute value applied in the facing direction): 00.00 00.75 00.D9 01.1B 01.33 01.1B 00.D9 00.75 00.00 FF.8B FF.27 FE.E5 FE.CD FE.E5 FF.27 FF.8B. Spawn hitbox $83 = contact only; its own code checks weapon collision: the first weapon hit is absorbed (weapon removed), it switches to state 2: x_vel 02.80, anim $48 then $49, hitbox |= $C3 (now vulnerable), and flies straight horizontally (no wave). HP 3.

### $08 Yambow (dragonfly)

- stages: 7; HP 3; contact damage 3 (table 3)
- flags $94 (active/drawn, world coords, invisible, no collision); hitbox $C8 shape $08, contact range [16, 24], weapon range [11, 14]
- weapon damage: 1 / 1 / 3 / 3 / 3 / 3 / 0 / frz / 3; buster hits: 3
- initial x speed 04.00 (4.0 px/f); routine $0D, AI main_yambow (routine $0D, bank $1D $96C5); spawn anim $74
- animations: $74 2 fr x 3 (defs $25 $26)
- anim usage: fly $74
- tile offsets computed for stage 7 room 6 ($EC=08, $ED=0D)

Spawns invisible (flags $94, bit2). Activates when |dx| < 81 ($51): faces player, becomes visible. State 1: descends with gravity (apply_y_speed, rest y_vel FF.AB = falling) until the player is above it or less than 77 ($4D) px below it. Each later state change sets a 20-frame timer, reset_gravity, face_player. During the timer of EVEN states (2 and 4) it flaps up: y_vel += 00.10 per frame up to 02.00 up. State 2 (after the timer): swoops horizontally at x_vel 04.00 toward and past the player until it is 41 ($29) px beyond him. State 3: 20-frame hover, then falls with gravity until within 9 px of the player's height (or the player is above). State 4: 20-frame flap up, then flies straight in its facing direction at 04.00 forever (despawns off screen).

### $09 Met (Metall)

- stages: 4; HP 1; contact damage 4 (table 4)
- flags $90 (active/drawn, world coords); hitbox $A3 shape $03, contact range [20, 20], weapon range [15, 10]
- weapon damage: 1 / 1 / 1 / 1 / 1 / 1 / 1 / 0 / 1; buster hits: 1
- initial x speed 02.19 (2.0977 px/f); routine $0E, AI main_met (routine $0E, bank $1D $9783); spawn anim $1C
- animations: $1C 3 fr x 5 (defs $27 $28 $29); $1D 4 fr x 5 (defs $29 $2A $29 $2B); $73 1 fr x 9 (defs $F8)
- anim usage: hide_peek $1C; walk $1D; child: Met bullet $73
- tile offsets computed for stage 4 room 5 ($EC=08, $ED=09)

Hides under its helmet with hitbox $A3 (contact + tink). While its hide timer runs the animation is frozen on frame 0. In state 0 it faces the player; when the anim is about to advance and |dx| < 65 ($41) it becomes vulnerable (hitbox $C3) and lets anim $1C play; at anim_state 2 (helmet open) it fires 3 bullets, sets a 60-frame timer (frozen, open) and then walks 19 frames toward its facing (anim $1D, 02.19 px/f, wall probes $00/$01, gravity probe $00). Then anim $1C, state 0, hitbox $A3, and a random hide time from {30, 60, 150, 60} frames (index (RNG $E5+$E6)&3).

- child **Met bullet**: anim $73, routine $0F linear projectile, hitbox $8B, HP 0, contact 2; spawn: Met x, Met y+4, Met facing; velocities x 00.FB/01.33/00.FB, y FF.50/00.00/00.B0 (+ = DOWN: up-diagonal, straight, down-diagonal). Linear projectile: y += y_vel each frame (+ = down), x moves by x_vel in its facing direction; no terrain; despawns when y_scr != 0 or off screen.

### $0B Cloud platform

- stages: 5; HP invincible ($FF); contact damage 0 (table 0)
- flags $B5 (active/drawn, behind BG, world coords, invisible, no collision, one-way platform); hitbox $0F shape $0F, contact range [24, 20], weapon range [19, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.80 (0.5 px/f); routine $14, AI main_cloud_platform (routine $14, bank $1D $8F8A); spawn anim $70
- animations: $70 2 fr x 3 (defs $ED $EE)
- anim usage: cloud $70
- tile offsets computed for stage 5 room 11 ($EC=13, $ED=14)

TERRAIN OBJECT. Flags $B5: one-way platform (bit0), behind BG, invisible at spawn; hitbox $0F has no contact bit, HP $FF. Waits as an invisible trigger until the player overlaps its shape $0F box (check_player_collision_hitbox at its placed position). Then: y = $E8 (bottom of the screen), visible, x snapped to (x&$F0)|8 and saved, rises at 00.CC px/f (0.80) and moves horizontally at 00.80: first 16 frames left, then 14-frame legs R, R, L, L, R, R... (table L,R,R,L). While it is still overlapping solid BG (tile check at y+6, flag bit5 set) it rises without moving sideways. 180 frames after activation it spawns an identical replacement (anim $70, routine $14, status $81 = already active, flags |= $21, hitbox $0F) back at the saved start x and y $E8. It despawns when it rises off the top (y_scr != 0). Standing on it carries the player: routine $14 platforms copy their velocity into the player push vars $36/$37/$38.

### $12 Pickelman Bull (bulldozer)

- stages: 4, 6, 7; HP 3; contact damage 6 (table 6)
- flags $98 (active/drawn, world coords, wide 72px despawn margin); hitbox $CC shape $0C, contact range [20, 36], weapon range [15, 26]
- weapon damage: 1 / 1 / 2 / 6 / 6 / 0 / 0 / 0 / 2; buster hits: 3
- initial x speed 01.00 (1.0 px/f); routine $20, AI main_pickelman_bull (routine $20, bank $1D $9C56); spawn anim $31
- animations: $31 2 fr x 9 (defs $61 $62)
- anim usage: drive $31
- tile offsets computed for stage 4 room 4 ($EC=0C, $ED=0D)

Body hitbox $AC (contact + tink: shots reflect off the vehicle); the rider is checked separately as a weapon target at y-23 with hitbox $C3, so only shots at the driver hurt it. HP 3. Init: y_vel 4.00 (used as the downward stick speed), random drive count from {16, 32, 48, 16}, stop timer 30. Drives at 01.00 with wall probes $10/$11 and stays glued to the floor with move_down_collide (probe $2A, 4 px/f); turns around at walls or ledge edges. Between drives it stops for 30 frames, jittering x by +/-1 px every 3 frames.

### $20 Bolton & Nutton

- stages: 4, 6; HP 1; contact damage 2 (table 2)
- flags $94 (active/drawn, world coords, invisible, no collision); hitbox $A3 shape $03, contact range [20, 20], weapon range [15, 10]
- weapon damage: 1 / 1 / 1 / 1 / 1 / 1 / 0 / frz / 1; buster hits: 1
- initial x speed 00.66 (0.3984 px/f); routine $30, AI main_bolton_and_nutton (routine $30, bank $1D $AB5B); Nutton child routine $31 ($AC82); spawn anim $30
- animations: $30 6 fr x 9 (defs $5B $5C $5D $5E $5F $60); $2F 1 fr x 9 (defs $5A); $2E 6 fr x 9 (defs $54 $55 $56 $57 $58 $59)
- anim usage: bolt_waiting $30; bolt_homing $2F; child: Nutton $2E
- tile offsets computed for stage 4 room 0 ($EC=0C, $ED=0D)

Spawns invisible (flags $94). Trigger: |dx| < 68, the bolt is in the right half of the screen, fewer than 3 other routine-$30 objects exist and a free slot exists; if it is in the left half (or 3 others exist) it despawns itself instead. On trigger it becomes visible, y_vel 00.66, and spawns the Nutton at camera_x+4 (left screen edge), parent y; Nutton flies right at 04.00 to target parent_x-8. While waiting the bolt blinks (invisible when frame_counter&4) with its anim frozen. When the Nutton docks (SFX $25, it steps x+1 per anim tick for 8 steps then disappears; parent timer 8), the bolt becomes anim $2F, hitbox $C0, HP 1 and homes on the player 8-way at 00.66 px/f per axis, passing through walls. Killed bolts use routine $00 (not $7A): no item drop.

- child **Nutton**: anim $2E, routine $31, hitbox (inherits, harmless), HP -, contact 0; spawn: camera_x+4, parent y. Flies right at 04.00 to parent x-8, then screws in for 8 anim ticks and vanishes. Routine $31 has 0 in every damage table.

### $24 Elec'n

- stages: 6; HP 1; contact damage 4 (table 4)
- flags $94 (active/drawn, world coords, invisible, no collision); hitbox $CA shape $0A, contact range [24, 28], weapon range [19, 18]
- weapon damage: 1 / 1 / 0 / 1 / 1 / 0 / 1 / 0 / 1; buster hits: 1
- initial x speed 01.00 (1.0 px/f); routine $35, AI main_elecn (routine $35, bank $1D $B352); spawn anim $55
- animations: $55 3 fr x 5 (defs $AE $AF $B0); $56 1 fr x 17 (defs $B1); $57 2 fr x 4 (defs $B2 $B3)
- anim usage: fly $55; discharge $56; child: Elec'n spark $57
- tile offsets computed for stage 6 room 1 ($EC=0C, $ED=16)

Spawns invisible (flags $94). When |dx| < 97 ($61) it becomes visible, faces/flips. It falls with apply_y_speed (gravity) until y >= $78, then flies: x 01.00 in its facing direction, y += {FF.80, 00.80, 00.80, FF.80}[phase&3] per frame (raw add, + = DOWN) with the phase advancing every 17 frames (a 68-frame up/down wobble of 8.5 px). Once the player is behind it (passed), it discharges once: SFX $26, anim $56, 8 sparks; anim $56 returns to $55 at anim_frame 0.

- child **Elec'n spark**: anim $57, routine $0F linear projectile, hitbox $80, HP -, contact 2; spawn: parent x, parent y-12; 8 directions: x 00.00,01.6A,02.00,01.6A,00.00,01.6A,02.00,01.6A; y FE.00,FE.96,00.00,01.6A,02.00,01.6A,00.00,FE.96 (+ = DOWN); facing 2,2,2,2,1,1,1,1 (right half then left half). 8-way burst at 2 px/f (diagonals 1.41/axis). Contact only; despawns off screen.

### $26 Mechakkero (hopping frog robot)

- stages: 4, 7; HP 1; contact damage 3 (table 3)
- flags $90 (active/drawn, world coords); hitbox $C0 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 1 / 1 / 1 / 1 / 1 / 1 / 1 / frz / 1; buster hits: 1
- initial x speed 02.00 (2.0 px/f); routine $37, AI main_mechakkero (routine $37, bank $1D $B1BD); spawn anim $29
- animations: $29 2 fr x 9 (defs $4E $50); $2A 1 fr x 9 (defs $51); $2B 4 fr x 7 (defs $4E $4F $4E $4F)
- anim usage: stand $29; air $2A; land $2B
- tile offsets computed for stage 4 room 0 ($EC=0C, $ED=0D)

State 0 (airborne): moves at x 02.00 (wall probes $18/$19) with gravity (probe $18), hitbox $C3, anim $2A. On landing: picks y_vel 04.52 or 05.A8 (index (RNG $E4+$E5)&1), state 1, hitbox $CB, anim $2B. When $2B reaches anim_state 2 it shows anim $29 and waits 60 frames, then faces the player and hops (back to state 0).

### $27 Top Man stage rising/falling platform (spinning top)

- stages: 4; HP invincible ($FF); contact damage 0 (table 0)
- flags $91 (active/drawn, world coords, one-way platform); hitbox $0F shape $0F, contact range [24, 20], weapon range [19, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 01.00 (1.0 px/f); routine $38, AI main_top_man_platform (routine $38, bank $1D $B23E); spawn anim $91
- animations: $91 3 fr x 3 (defs $D5 $D6 $D7)
- anim usage: spin $91
- tile offsets computed for stage 4 room 10 ($EC=08, $ED=35)

TERRAIN OBJECT. Flags $91: one-way platform (stand from above while falling), shape $0F (W 24, H 20), HP $FF, no contact damage. Init: speed 1.00, direction by spawn y: y >= $88 -> moves UP, y < $88 -> moves DOWN. Facing starts right, conveyor timer 16. Conveyor: while the player is within |dx| < 22 and |dy| < 21 it pushes him horizontally at 01.00 px/f ($36=1 right, $36=2 left; $37/$38 speed), and every 16 frames of contact the direction reverses (it is a spinning top). Up-movers: y -= 1 per frame; y_scr is clamped back to 0, so y_px wraps 0 -> 255 and the platform re-enters from the bottom (256-frame loop, never despawns vertically). Down-movers: y += 1 per frame, same wrap; additionally, if the player overlaps it from above (test at y-1) and is above it, the player is pushed down 2 px (wrapping to the next screen below $F0) and snapped to a solid floor if he lands in one - i.e. a rider is dragged down.

### $2D Spark Man stage elevator (rising platform)

- stages: 6; HP invincible ($FF); contact damage 0 (table 0)
- flags $91 (active/drawn, world coords, one-way platform); hitbox $00 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $3E, AI main_spark_falling_platform (routine $3E, bank $1D $85C9-area, label main_spark_falling_platform); spawn anim $19
- animations: $19 1 fr x 9 (defs $21)
- anim usage: platform $19
- tile offsets computed for stage 6 room 3 ($EC=0C, $ED=0E)

TERRAIN OBJECT. Flags $91 (one-way platform), hitbox shape $00 (W 15, H 19 for standing), HP $FF, harmless. Despite the disassembly name it RISES. Idle at its spawn y (saved). When the player is within |dy| < 21 ($15) and |dx| < 10 ($0A) (i.e. standing on it) it starts rising: move_sprite_up with y_vel starting 01.00 and growing by 00.10 every frame up to 03.00. When y < $3A it stops and returns: moves DOWN at 1 px/f (same routine as the Top platform down-mover, so a rider is dragged with it) until back at its home y. It then waits until the player is within |dy| < 22 and |dx| < 9 again and repeats.

### $36 Peterchy (walking eye)

- stages: 6, 7; HP 3; contact damage 4 (table 4)
- flags $98 (active/drawn, world coords, wide 72px despawn margin); hitbox $C2 shape $02, contact range [20, 24], weapon range [13, 14]
- weapon damage: 1 / 1 / 2 / 2 / 3 / 3 / 1 / frz / 2; buster hits: 3
- initial x speed 00.80 (0.5 px/f); routine $07, AI main_peterchy (routine $07, bank $1D $B47C); spawn anim $50
- animations: $50 5 fr x 5 (defs $A0 $A1 $A2 $A3 $A4)
- anim usage: walk $50
- tile offsets computed for stage 6 room 0 ($EC=15, $ED=17)

Walks at 00.80 (0.5 px/f) with wall probes $1A/$1B (reverses on walls) and gravity (probe $08). Flags $98 (wide despawn margin). State 0 -> 1 when |dx| < 16 (it walks through/over the player's position); in state 1, once |dx| >= 48 it turns around and goes back to state 0, so it paces back and forth across the player.

### $37 Walking Bomb (Shadow stage bomb walker)

- stages: 7; HP 1; contact damage 4 (table 4)
- flags $90 (active/drawn, world coords); hitbox $82 shape $02, contact range [20, 24], weapon range [13, 14]
- weapon damage: 1 / 1 / 1 / 1 / 1 / 1 / 1 / frz / 1; buster hits: 1
- initial x speed 01.00 (1.0 px/f); routine $34, AI main_walking_bomb (routine $34, bank $1D $B4C4); explosion routine $39; spawn anim $51
- animations: $51 4 fr x 5 (defs $A5 $A7 $A6 $A7); $52 1 fr x 9 (defs $A8); $71 6 fr x 3 (defs $EF $F0 $F1 $F2 $F3 $00, deletes)
- anim usage: walk $51; bounce $52; child: explosion piece $71
- tile offsets computed for stage 7 room 5 ($EC=15, $ED=17)

Hitbox $82 = contact only, but it does its own weapon check: any weapon hit (SFX $18, weapon removed) turns it into an explosion (anim $71, routine $39). Walks at 01.00 with wall probes $1C/$1D and gravity probe $1A. On the ground, a wall hit makes it hop (anim $52, y_vel 05.29 up) instead of turning; the 4th consecutive wall bounce reverses it. Back on open ground it returns to anim $51 and the bounce count resets. Explosion (routine $39, contact damage 6, hitbox $82 still active): at every anim tick where anim_frame = 2 it spawns 2 more explosion pieces until 8 exist, at offsets (dx,dy) (12,-12), (-12,12), (-16,0), (16,0), (-12,-12), (12,12), (0,-16), (0,16); each piece is anim $71, hitbox $80, routine $55 (inert, contact damage 6). The blast is dangerous.

- child **explosion piece**: anim $71, routine $55 (no AI), hitbox $80, HP -, contact 6; spawn: see offsets above. Static explosion sprite, 6 contact damage until its anim ends (def 0 deactivates).

### $38 Parasyu (parachute bomb)

- stages: 7; HP 3; contact damage 4 (table 4)
- flags $94 (active/drawn, world coords, invisible, no collision); hitbox $CA shape $0A, contact range [24, 28], weapon range [19, 18]
- weapon damage: 1 / 1 / 3 / 3 / 3 / 3 / 0 / frz / 3; buster hits: 3
- initial x speed 02.00 (2.0 px/f); routine $49, AI main_parasyu (routine $49, bank $1D $B5CC); spawn anim $4C
- animations: $4C 1 fr x 9 (defs $B7); $4D 4 fr x 9 (defs $B8 $B8 $B8 $B9)
- anim usage: chute $4C; swoop $4D
- tile offsets computed for stage 7 room 6 ($EC=08, $ED=0D)

Spawns invisible (flags $94) near the top (y 4). Init y speed 03.00 down (move_sprite_down). When |dx| < 100 ($64) it picks a delay {34, 42, 38, 46}[rng&3], toggles visible and falls at 3 px/f during the delay. Then anim $4D and repeated swoops: 7 velocity steps x 5 frames using Bomb Flier table entries 9..F (|x| applied in the facing direction, y raw + = down), reverse facing, then 16 frames of gentle fall at 00.80 down, and repeat.

### $3A Hologran (lights-out hologram)

- stages: 7; HP 3; contact damage 3 (table 3)
- flags $98 (active/drawn, world coords, wide 72px despawn margin); hitbox $C2 shape $02, contact range [20, 24], weapon range [13, 14]
- weapon damage: 1 / 1 / 2 / 2 / 3 / 0 / 3 / 0 / 3; buster hits: 3
- initial x speed 00.80 (0.5 px/f); routine $4B, AI main_hologran (routine $4B, bank $1D $B540); spawn anim $B2
- animations: $B2 3 fr x 5 (defs $87 $88 $89)
- anim usage: hologram $B2
- tile offsets computed for stage 7 room 5 ($EC=15, $ED=17)

Flags $98 (wide margin; bit3 re-set every frame). Drifts horizontally at 00.80 with no terrain checks, anim held on its first (invisible-pose) frame. When |dx| < 97 ($61) (once only): shows its visible pose, 60-frame timer, slows to 00.40, and STARTS THE LIGHTS-OUT EFFECT: $1C=$FF, $1D=$10, $1E=$10 -> every 4th frame (palette_fade_tick) the BG palette ($0600-$060F only, sprites unaffected) is set to the room palette minus $1D (clamped to $0F black) and $1D += $10; at $1D=$50 the fade stops (BG black) and $71 is set, which loads 12 'star' overlay sprites into OAM 0-11 (tiles $F1/$F2, palette 2) that scroll left (6 at 1 px/f, 6 at 0.5 px/f) for as long as $72 != 0. When the Hologran is killed or leaves the screen it sets $1D=$30, $1E=$F0: the BG fades back in ($30,$20,$10,$00 subtracted) and when $1D reaches $F0 the overlay stops ($72=0). It only does contact damage (3); it does not shoot. Overlay sprite (y, tile, x): (88,F1,40) (224,F1,40) (184,F1,112) (32,F1,160) (104,F1,208) (216,F1,208) fast; (144,F2,16) (64,F2,88) (208,F2,88) (120,F2,128) (40,F2,216) (168,F2,216) slow; attr 2.

### $3E Proto Man (Shadow stage encounter)

- stages: 7; HP 28; contact damage 4 (table 4)
- flags $94 (active/drawn, world coords, invisible, no collision); hitbox $C2 shape $02, contact range [20, 24], weapon range [13, 14]
- weapon damage: 1 / 1 / 2 / 1 / 4 / 0 / 0 / 0 / 2; buster hits: 28
- initial x speed 01.00 (1.0 px/f); routine $52, AI main_proto_man (routine $52, bank $1D $9FF7); spawn anim $99
- animations: $83 4 fr x 7 (defs $1C $1D $1E $1D); $85 2 fr x 7 (defs $23 $24); $86 1 fr x 9 (defs $25); $88 2 fr x 7 (defs $26 $27); $99 5 fr x 3 (defs $55 $56 $55 $57 $57); $18 1 fr x 9 (defs $20)
- anim usage: walk $83; shoot $85; jump $86; teleport $88; beam $99; child: Proto Man shot $18
- tile offsets computed for stage 7 room 4 ($EC=1D, $ED=1F)

Spawned at Shadow screen 5 (y 0). Whistle cutscene: player frozen 180 frames, music $11, then stage music; Proto Man drops in, then walks/jumps (jump y_vel 05.A8), turning at x $2A/$D6, and shoots when within 96 px. HP 28. When defeated he beams out and proto_man_flag ($68) bit7 is set: the bank $09 per-frame subsystem then replaces metatiles $31 and $32 of the current screen (32x32 metatile index = row*8+col -> row 6, columns 1-2: x 32-95, y 192-223) with blank, spawning explosion anim $71 (routine $19, bursts into 8 harmless copies) at (24,192) and (40,208): a hole opens in the floor.

- child **Proto Man shot**: anim $18, routine $1B straight mover, hitbox $8B, HP -, contact 2; spawn: x +/-13 by facing; x_vel 04.00. Straight horizontal shot.

### $4B Top Man (boss spawn / intro)

- stages: 4; HP 28; contact damage 0 (table 0)
- flags $90 (active/drawn, world coords); hitbox $CA shape $0A, contact range [24, 28], weapon range [19, 18]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 03.00 (3.0 px/f); routine $5C, AI main_robot_master_intro (routine $5C, bank $1D $B853); spawn anim $45

Robot Master placement in the boss room. Bosses are out of scope for this document (sprites use bank $15 while boss_active). Recorded only so the spawn list is complete.

### $4C Snake Man (boss spawn / intro)

- stages: 5; HP 28; contact damage 0 (table 0)
- flags $90 (active/drawn, world coords); hitbox $CA shape $0A, contact range [24, 28], weapon range [19, 18]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 01.4C (1.2969 px/f); routine $5D, AI main_robot_master_intro (routine $5D, bank $1D $B853); spawn anim $22

Robot Master placement in the boss room. Bosses are out of scope for this document (sprites use bank $15 while boss_active). Recorded only so the spawn list is complete.

### $4D Spark Man (boss spawn / intro)

- stages: 6; HP 28; contact damage 0 (table 0)
- flags $90 (active/drawn, world coords); hitbox $CA shape $0A, contact range [24, 28], weapon range [19, 18]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $5E, AI main_robot_master_intro (routine $5E, bank $1D $B853); spawn anim $36

Robot Master placement in the boss room. Bosses are out of scope for this document (sprites use bank $15 while boss_active). Recorded only so the spawn list is complete.

### $4E Shadow Man (boss spawn / intro)

- stages: 7; HP 28; contact damage 0 (table 0)
- flags $90 (active/drawn, world coords); hitbox $CA shape $0A, contact range [24, 28], weapon range [19, 18]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 04.00 (4.0 px/f); routine $5F, AI main_robot_master_intro (routine $5F, bank $1D $B853); spawn anim $3F

Robot Master placement in the boss room. Bosses are out of scope for this document (sprites use bank $15 while boss_active). Recorded only so the spawn list is complete.

### $50 Large health energy (placed)

- stages: 4, 5, 6; HP invincible ($FF); contact damage 0 (table 0)
- flags $90 (active/drawn, world coords); hitbox $00 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $64, AI main_item_pickup large (routine $64); spawn anim $F9
- animations: $F9 2 fr x 7 (defs $3B $3C)
- anim usage: item $F9
- tile offsets computed for stage 4 room 0 ($EC=0C, $ED=0D)

Placed pickup: +10 HP. Collected placed items set the killed bit and never respawn this stage visit.

### $51 Small health energy (placed)

- stages: 4; HP invincible ($FF); contact damage 0 (table 0)
- flags $90 (active/drawn, world coords); hitbox $00 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $65, AI routine $65; spawn anim $FA
- animations: $FA 2 fr x 7 (defs $3D $3E)
- anim usage: item $FA
- tile offsets computed for stage 4 room 2 ($EC=08, $ED=19)

+2 HP.

### $52 Large weapon energy (placed)

- stages: 4, 6; HP 28; contact damage 0 (table 0)
- flags $90 (active/drawn, world coords); hitbox $00 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $66, AI routine $66; spawn anim $FB
- animations: $FB 2 fr x 7 (defs $3F $40)
- anim usage: item $FB
- tile offsets computed for stage 4 room 2 ($EC=08, $ED=19)

+10 weapon energy.

### $53 Small weapon energy (placed)

- stages: 6, 7; HP 28; contact damage 0 (table 0)
- flags $90 (active/drawn, world coords); hitbox $00 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $67, AI routine $67; spawn anim $FC
- animations: $FC 2 fr x 7 (defs $41 $42)
- anim usage: item $FC
- tile offsets computed for stage 6 room 10 ($EC=0C, $ED=0D)

+2 weapon energy.

### $55 1-up (placed)

- stages: 4; HP invincible ($FF); contact damage 0 (table 0)
- flags $90 (active/drawn, world coords); hitbox $00 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $69, AI routine $69; spawn anim $FE
- animations: $FE 1 fr x 9 (defs $44)
- anim usage: item $FE
- tile offsets computed for stage 4 room 4 ($EC=0C, $ED=0D)

+1 life (BCD, max 99).

### $56 Surprise box (? box)

- stages: 5; HP invincible ($FF); contact damage 0 (table 0)
- flags $92 (active/drawn, world coords, solid platform); hitbox $00 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $6A, AI main_surprise_box (routine $6A, bank $1D $BED2); spawn anim $FF
- animations: $FF 2 fr x 9 (defs $B1 $B2); $71 6 fr x 3 (defs $EF $F0 $F1 $F2 $F3 $00, deletes)
- anim usage: box $FF; break $71
- tile offsets computed for stage 5 room 7 ($EC=13, $ED=0B)

TERRAIN OBJECT until opened: flags $92 = solid platform; hitbox $00 (contact none), checks weapon collision itself with shape $00. On a weapon hit: sets its killed bit (never returns), removes the weapon, plays anim $71. At anim_state 4: r = (RNG $E5 += $E6+carry) mod 100; r < 5 E-tank ($FD, routine $68), < 15 1-up ($FE/$69), < 25 small weapon ($FC/$67), < 35 small HP ($FA/$65), < 65 large HP ($F9/$64), else large weapon ($FB/$66). The box object itself becomes the item (flags bits0-1 cleared: no longer solid) with a 240-frame vanish timer.

### $60 Petit Snakey (wall snake head, facing variant A)

- stages: 5; HP 2; contact damage 4 (table 4)
- flags $90 (active/drawn, world coords); hitbox $C1 shape $01, contact range [20, 28], weapon range [15, 18]
- weapon damage: 1 / 1 / 2 / 1 / 2 / 0 / 2 / 0 / 2; buster hits: 2
- initial x speed 00.00 (0.0 px/f); routine $4E, AI main_petit_snakey (routine $4E, bank $1D $95E4); spawn anim $D1
- animations: $D1 12 fr x 9 (defs $CF $CF $CF $CF $CF $CF $CF $CF $CF $CF $CF $D1); $D2 1 fr x 9 (defs $D0); $73 1 fr x 9 (defs $F8)
- anim usage: idle $D1; fire $D2; child: Petit Snakey shot $73
- tile offsets computed for stage 5 room 0 ($EC=0A, $ED=10)

Stationary turret built into the snake-pipe scenery. Init: hflip from facing, face player, idle timer 36. When the idle timer expires it checks calc_direction_to_player (16 directions): if the player is within its 7-step firing arc on its facing side it switches to its attack anim ($D2 for type $60, $D5 for $61), fires one aimed shot and sets a 16-frame attack cooldown (anim reverts to $D1/$D4 when it ends); otherwise it just reloads the idle timer. After a shot or a failed check the idle timer is 120 frames.

- child **Petit Snakey shot**: anim $73, routine $8F raw mover, hitbox $8B, HP 0, contact 2; spawn: parent x +4 (facing right) / -4 (left), parent y; aimed with calc_homing_velocity at speed 03.66. Aimed shot: x/y speeds split proportionally toward the player (total 3.4 px/f along the major axis); facing bit0 = right, bit3 = up; raw movement, no terrain.

### $61 Petit Snakey (variant B)

- stages: 5; HP 2; contact damage 4 (table 4)
- flags $90 (active/drawn, world coords); hitbox $C1 shape $01, contact range [20, 28], weapon range [15, 18]
- weapon damage: 1 / 1 / 2 / 1 / 2 / 0 / 2 / 0 / 2; buster hits: 2
- initial x speed 00.00 (0.0 px/f); routine $4E, AI main_petit_snakey (routine $4E); spawn anim $D4
- animations: $D4 12 fr x 9 (defs $D2 $D2 $D2 $D2 $D2 $D2 $D2 $D2 $D2 $D2 $D2 $D4); $D5 1 fr x 9 (defs $D3)
- anim usage: idle $D4; fire $D5
- tile offsets computed for stage 5 room 3 ($EC=0A, $ED=10)

Same AI as $60; uses anims $D4/$D5 (other orientation).

### $62 Komasaburo (top-spinning robot)

- stages: 4; HP 6; contact damage 6 (table 6)
- flags $90 (active/drawn, world coords); hitbox $CA shape $0A, contact range [24, 28], weapon range [19, 18]
- weapon damage: 1 / 1 / 2 / 6 / 2 / 6 / 1 / frz / 2; buster hits: 6
- initial x speed 00.00 (0.0 px/f); routine $47, AI main_komasaburo (routine $47, bank $1D $B07F); top routine $42 ($B156); spawn anim $C6
- animations: $C6 2 fr x 5 (defs $A3 $A4); $D6 2 fr x 5 (defs $A5 $A4); $E2 4 fr x 3 (defs $A6 $A7 $A8 $A7)
- anim usage: idle $C6; fire $D6; child: spinning top $E2
- tile offsets computed for stage 4 room 1 ($EC=08, $ED=35)

Stationary, HP 6. Init: hflip, timer 54, var1 16. Every 54 frames: anim $D6, launches a spinning top (child), 16 frames frozen-anim firing pose, back to $C6. After 3 tops it waits until one of its $E2 tops is gone (rechecked every 56 frames) before firing again.

- child **spinning top**: anim $E2, routine $42, hitbox $C0, HP 1, contact 2; spawn: parent x, parent y+4, flags $98; x_vel 02.00 toward facing, timer 240. Falls with gravity (probe $08); only while grounded does it move horizontally (probes 8/9), reversing on walls. Timer 240; when it reaches 180 with var1=0 it is refilled to 240 once (about 300 frames of life). At timer 0 it becomes anim $71 with routine $00 (hitbox kept: a zero-damage knockback touch during the explosion).

### $63 Junk block dropper (Spark stage)

- stages: 6; HP 8; contact damage 8 (table 8)
- flags $B6 (active/drawn, behind BG, world coords, invisible, no collision, solid platform); hitbox $CA shape $0A, contact range [24, 28], weapon range [19, 18]
- weapon damage: 1 / 1 / 2 / 2 / 4 / 0 / 0 / 0 / 2; buster hits: 8
- initial x speed 00.00 (0.0 px/f); routine $6C, AI main_junk_block (routine $6C, bank $1D $952F); falling block routine $62 ($9593); spawn anim $94
- animations: $94 1 fr x 9 (defs $C3)
- anim usage: block $94
- tile offsets computed for stage 6 room 9 ($EC=08, $ED=3B)

TERRAIN SOURCE. The placed object (flags $B6: invisible, solid, behind BG; hitbox $CA; HP 8) is a hidden dropper. It activates when |dx| < 60. Whenever its cooldown is 0 and no visible object stands at its x with y = $70, it spawns a block (anim $94, routine $62, flags $B2 = visible SOLID platform behind BG, hitbox copied ($CA), HP 8, y_vel FF.AB) at its own position and sets a 91-frame ($5B) cooldown. Blocks fall with gravity (probe $1E) until they land; a block that has fallen to y >= $70 while another block sits at y = $90 in the same column stops at y = $70. So each dropper builds a stack of up to two 32-px blocks (y $90 then $70) (32 px apart) that are solid terrain, hurt on contact (8) and can be destroyed (8 HP).

### $64 Electric Gabyoall pair (short, Spark stage)

- stages: 6; HP 1; contact damage 0 (table 4)
- flags $90 (active/drawn, world coords); hitbox $00 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 1 / 0 / 0 / 0; buster hits: -
- initial x speed 00.80 (0.5 px/f); routine $78, AI main_electric_gabyoall (routine $78, bank $1D $945F); spawn anim $C3
- animations: $C3 2 fr x 3 (defs $D8 $D9); $C4 4 fr x 7 (defs $DA $D9 $DA $D9); $C5 16 fr x 3 (defs $DB $DC $DB $DC $DB $DC $DB $DC $DB $DC $DB $DC $DB $DC $DB $DC)
- anim usage: idle $C3; warn $C4; zap $C5
- tile offsets computed for stage 6 room 1 ($EC=0C, $ED=16)

Two electrode nodes (top and bottom) drawn by one sprite, sliding horizontally as a unit at 00.80 px/f. Hitbox byte is $00 (no automatic contact, not shootable: weapon checks need bit5/6), but the routine calls check_player_hit itself: once with y moved to y-40 (top node) and once at y+40 (bottom node), each with shape $00 (|dx| < 15, |dy| < 19), contact damage 4. Movement is done while y = y-40 (wall probes $08/$09 at the top node, reverses on walls); gravity/floor (probe $08) is done at y+40 (bottom node) and it reverses at ledges (tile_at_feet in the facing direction empty). Electric cycle: anim $C3 for 60 frames, then $C4 (one full cycle of the anim), then $C5 (zap, one cycle), then back to $C3 with a new 60-frame timer. While anim $C5 is shown, the hitbox shape becomes $16 and a third contact check at its centre y covers the gap between the nodes (|dx| < 12, |dy| < 44). Never facing-flipped (hflip cleared every frame). Top Spin damage table entry is 1, every other weapon 0; it is effectively indestructible.

### $65 Electric Gabyoall pair (tall, Spark stage)

- stages: 6; HP 1; contact damage 0 (table 4)
- flags $90 (active/drawn, world coords); hitbox $00 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 1 / 0 / 0 / 0; buster hits: -
- initial x speed 00.80 (0.5 px/f); routine $79, AI main_electric_gabyoall (routine $79, bank $1D $945F); spawn anim $DF
- animations: $DF 2 fr x 3 (defs $DD $DE); $E0 4 fr x 7 (defs $DF $DE $DF $DE); $E1 16 fr x 3 (defs $E0 $E1 $E0 $E1 $E0 $E1 $E0 $E1 $E0 $E1 $E0 $E1 $E0 $E1 $E0 $E1)
- anim usage: idle $DF; warn $E0; zap $E1
- tile offsets computed for stage 6 room 1 ($EC=0C, $ED=16)

Same as $64 with the nodes at y-56 and y+56 and zap shape $14 (|dx| < 12, |dy| < 60); anims $DF/$E0/$E1.

### $66 invisible solid block (Big Snakey body, wide)

- stages: 5; HP 0; contact damage 0 (table 0)
- flags $92 (active/drawn, world coords, solid platform); hitbox $15 shape $15, contact range [15, 28], weapon range [10, 18]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $00, AI none (routine $00); spawn anim $00

TERRAIN OBJECT. Flags $92 = solid platform (blocks horizontally, can be stood on from either side), anim 0 = never drawn, hitbox shape $15 (half-extents for the player test: |dx| < 15, |dy| < 28), no damage, not shootable. Eight of them trace Big Snakey's BG-drawn body (y 136-152) on Snake screens 5 and $0E.

### $67 invisible solid block (Big Snakey neck, tall)

- stages: 5; HP 0; contact damage 0 (table 0)
- flags $92 (active/drawn, world coords, solid platform); hitbox $14 shape $14, contact range [12, 60], weapon range [7, 50]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $00, AI none (routine $00); spawn anim $00

TERRAIN OBJECT. Like $66 with shape $14 (|dx| < 12, |dy| < 60): the vertical neck under the head.

### $70 Big Snakey static sprite piece

- stages: 5; HP 0; contact damage 0 (table 0)
- flags $90 (active/drawn, world coords); hitbox $00 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $00, AI none (routine $00); spawn anim $B9
- animations: $B9 12 fr x 9 (defs $17 $17 $17 $17 $17 $17 $17 $17 $17 $17 $15 $16)
- anim usage: piece $B9
- tile offsets computed for stage 5 room 2 ($EC=24, $ED=25)

Decoration sprite (anim $B9) at the head (208,39) on Snake screens 5/$0E; hitbox $00, harmless, never moves.

### $71 Big Snakey (head)

- stages: 5; HP 10; contact damage 8 (table 8)
- flags $90 (active/drawn, world coords); hitbox $8A shape $0A, contact range [24, 28], weapon range [19, 18]
- weapon damage: 1 / 1 / 2 / 2 / 5 / 0 / 1 / 0 / 3; buster hits: 10
- initial x speed 00.00 (0.0 px/f); routine $89, AI main_big_snakey (routine $89, bank $1D $BA6C); shots routine $8F ($BB34); spawn anim $B8
- animations: $B8 2 fr x 9 (defs $14 $13); $BA 4 fr x 2 (defs $18 $19 $1A $A1)
- anim usage: head $B8; child: Big Snakey shot $BA
- tile offsets computed for stage 5 room 2 ($EC=24, $ED=25)

Mini-boss; the body and head graphics are mostly BACKGROUND tiles. Hitbox $8A (contact 8, shape $0A); bits 5/6 are clear but it calls the bank $1C weapon check directly (check_weapon_hit_top_spin_entry), so it IS damaged by weapons. HP 10. State 0: picks a burst size from {3, 3, 4, 2} (index (RNG $E4+$E6)&3) and waits 120 frames. State 1: opens its mouth (anim_state bit0 set; anim_frame is held at 0 every frame so the anim never free-runs) and fires aimed shots 18 frames apart until the burst is done, then closes (anim_state 0) and returns to state 0. On death: despawns itself and every enemy slot with y < $80, and sets $55 = $80: the bank $09 per-frame code (Snake stage, screens 5 and $0E only) then clears 8 metatiles of the head (32x32 metatiles $05,$06,$07,$0D,$0E,$0F,$17,$1F = columns 5-7 of rows 0-1 plus column 7 of rows 2-3) one per frame, each with an explosion anim $71 at (B0,10) (D0,10) (F0,10) (B0,30) (D0,30) (F0,30) (F0,50) (F0,70), SFX_PLATFORM on every 4th; each explosion uses routine $19 (part spawner), which bursts into 8 harmless copies of itself. While alive ($55 = 0) the same subsystem animates the BG body every 8 frames (rewrites 6 nametable columns at $21EC-$228C from CHR-table data in the stage bank and shifts them right 8 px: scales scrolling along the body).

- child **Big Snakey shot**: anim $BA, routine $8F raw mover, hitbox $80, HP -, contact 2; spawn: head x, head y; aimed with calc_homing_velocity at speed 04.00. Aimed straight shot (facing bit0 right, bit3 up), no terrain, contact only.

### $72 Tama part (static sprite A)

- stages: 4; HP 0; contact damage 0 (table 0)
- flags $94 (active/drawn, world coords, invisible, no collision); hitbox $00 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $00, AI none (routine $00); spawn anim $CA
- animations: $CA 1 fr x 9 (defs $75)
- anim usage: part $CA
- tile offsets computed for stage 4 room 6 ($EC=24, $ED=25)

Decoration sprite of Tama (Top Man stage giant cat). Spawned invisible (flags $94); made visible when init_tama ($77) finishes its drop-in. Harmless.

### $73 Tama A (giant cat head: yarn ball thrower)

- stages: 4; HP 10; contact damage 8 (table 8)
- flags $94 (active/drawn, world coords, invisible, no collision); hitbox $C3 shape $03, contact range [20, 20], weapon range [15, 10]
- weapon damage: 1 / 1 / 2 / 2 / 3 / 0 / 1 / 0 / 2; buster hits: 10
- initial x speed 00.00 (0.0 px/f); routine $8A, AI main_tama_A (routine $8A, bank $1D $BBBE); yarn routine $8D ($BD65); spawn anim $CB
- animations: $CB 4 fr x 9 (defs $76 $77 $78 $77); $CF 1 fr x 9 (defs $80)
- anim usage: head $CB; child: yarn ball $CF
- tile offsets computed for stage 4 room 6 ($EC=24, $ED=25)

Mini-boss in TOP MAN's stage (screens $0B and $0E). Its huge body is BACKGROUND graphics in BG palette 3, which the room loads as all-black ($0F x4) so the cat is invisible until init_tama reveals it. Spawned invisible (flags $94); does nothing while flags bit2 is set. Hitbox $C3, HP 10, weapon check via the bank $1C top-spin entry. Turn logic shared with Tama B through flag $54: state 0 waits until no yarn ball ($CF) or flea ($D0) exists and $54 = 0; state 1: immediately counts one volley and waits 60 frames (anim frozen), then lets its anim run and at anim_state 2/anim_frame 0 throws a yarn ball; when the anim wraps it returns to state 0 and sets $54 (Tama B's turn). Death (HP 0): hitbox 0, every enemy slot cleared, then routine $63 (penpen_maker explosion code) spawns 4 explosions 11 frames apart (routine $19: each bursts into 8 harmless debris copies) at (dx,dy) (-16,-16) (+32,+16) (-24,+16) (+16,-48) while rewriting BG palette 3 to 0F 20 37 17, 0F 10 27 07, 0F 0F 17 0F, 0F 0F 0F 0F (the cat fades to black), then despawns.

- child **yarn ball**: anim $CF, routine $8D, hitbox $C0, HP 8, contact 3; spawn: head x/y, facing = Tama's facing after face_player; x_vel 01.00, y_vel 04.00 up. Bounces forever: gravity probe $08, every landing re-launches it with y_vel 03.44; moves at 01.00 with wall probes $08/$09 and reverses on walls. Must be shot (8 HP) before the cat continues.

### $75 Tama part (static sprite B)

- stages: 4; HP 0; contact damage 0 (table 0)
- flags $94 (active/drawn, world coords, invisible, no collision); hitbox $00 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $00, AI none (routine $00); spawn anim $CD
- animations: $CD 2 fr x 9 (defs $7B $7C)
- anim usage: part $CD
- tile offsets computed for stage 4 room 6 ($EC=24, $ED=25)

As $72 (anim $CD).

### $76 Tama B (giant cat paw: flea launcher)

- stages: 4; HP 0; contact damage 0 (table 0)
- flags $94 (active/drawn, world coords, invisible, no collision); hitbox $00 shape $00, contact range [15, 19], weapon range [11, 10]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $8C, AI main_tama_B (routine $8C, bank $1D $BCA8); fleas routine $8E ($BD95) then $8D-style ground hop; spawn anim $CE
- animations: $CE 3 fr x 9 (defs $7D $7E $7F); $D0 2 fr x 9 (defs $81 $82)
- anim usage: paw $CE; child: flea $D0
- tile offsets computed for stage 4 room 6 ($EC=24, $ED=25)

Not shootable (hitbox $00). Spawned invisible; inactive while flags bit2 is set. State 0 waits until no $CF/$D0 objects exist and $54 != 0 (Tama A finished). State 1: when its anim reaches anim_state 2 (frame 0) it faces the player and launches 3 fleas, then clears $54; when its anim wraps it returns to state 0.

- child **flea**: anim $D0, routine $8E, hitbox $CB, HP 1, contact 2; spawn: paw x/y, anim_state 1; (x_vel, y_vel up) = (01.8C, 05.2A), (01.55, 04.00), (01.39, 03.44) toward the player; timer 30, var1 30. For 30 frames: apply_y_speed (gravity arc) with raw horizontal movement. Then ground phase: gravity probe $12, horizontal probes $1E/$1F; each frame it is on the ground var1 counts down (30 at first); at 0 it jumps y_vel 05.A8 up, x_vel 00.F1 toward the player and var1 = 60; it sits still between jumps (anim_state 0 grounded, 1 airborne).

### $77 Tama drop-in (init_tama)

- stages: 4; HP 0; contact damage 0 (table 0)
- flags $92 (active/drawn, world coords, solid platform); hitbox $98 shape $18, contact range [40, 44], weapon range [35, 34]
- weapon damage: 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0; buster hits: -
- initial x speed 00.00 (0.0 px/f); routine $4F, AI init_tama (routine $4F, bank $1D $BB55); spawn anim $B0
- animations: $B0 3 fr x 3 (defs $83 $84 $85)
- anim usage: drop $B0
- tile offsets computed for stage 4 room 6 ($EC=24, $ED=25)

Spawned at y 0 with flags $92 (solid platform) and hitbox $98 (contact, shape $18) but routine $4F's contact damage is 0 (touch = knockback, no HP loss). Falls with apply_y_speed until y reaches the floor value ($48 on screen $0B, $78 otherwise), where it is clamped with its anim held. When its anim reaches anim_state 2/anim_frame 2 it writes BG palette 3 = (bg) 20 37 17 (the BG-drawn cat appears), sets its anim to 0 (vanishes) and clears flags bit2 on every enemy slot, activating Tama A/B and the part sprites.

## Porting notes

- Objects that are terrain: $66/$67 (invisible solid blocks forming Big Snakey's body), $27 (spinning tops: one-way, looping, conveyor push, drag riders down), $2D (Spark elevators, one-way), $0B (clouds, one-way, carry the player), $56 (surprise box, solid until shot), $63 children (stacked solid junk blocks with 8 HP), $77 (Tama drop-in, solid). MM6 needs a solid-platform class plus a one-way class with rider carry.
- Mini-bosses are mostly background: Big Snakey's body and Tama's body are BG tiles. Tama is hidden by a black BG palette 3 until init_tama recolours it; Big Snakey's BG body is animated by a per-frame nametable writer and its head metatiles are erased on death. Porting needs BG edits/palette writes, not just sprites.
- Lights-out (Hologran) fades only the BG palette and adds 12 scrolling overlay sprites reserved at OAM 0-11.
- Proto Man on Shadow screen 5 removes two floor metatiles when he leaves (the route continues through the hole).
- Y sign: gravity movers use + = up, linear projectiles and raw adds use + = down.
- Contact damage is indexed by routine, so a child or a dying object that keeps hitbox bit7 with routine $00 gives a 0-damage knockback (Copipi and Komasaburo-top explosions).
- Sprites with palette 0 use Mega Man's palette, which changes with the equipped weapon.
- Electric Gabyoall has hitbox $00 yet hurts: its AI calls the contact check itself at the two nodes (and the beam while zapping).

## Unknowns

- Whether Tama / Big Snakey rooms lock scrolling (not in their object code).
- How spawn entries are handled on vertical room transitions (only the horizontal check_new_enemies path was traced).
- Robot Master boss AIs (out of scope).
- The exact name of type $3A: the disassembly calls routine $4B 'Hologran'; the behaviour (lights out) fits Shadow Man's Hologran.
- Whether the invisible junk-block dropper ($63, flags $B6 incl. solid) blocks the player while invisible (platform code skips invisible objects? not traced).
