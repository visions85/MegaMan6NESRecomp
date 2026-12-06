# Mega Man 4: the eight Robot Master fights (R3)

**Stage order (MM4 stage id):** 0 Bright Man, 1 Toad Man, 2 Drill Man, 3 Pharaoh Man, 4 Ring Man, 5 Dust Man, 6 Dive Man, 7 Skull Man.

Machine-readable data: `mm4_bosses.json` (same keys as `mm3/mm3_bosses.json`). Boss intro / stage-select presentation: `MM4_INTRO.md`.
Wily, Cossack and fortress bosses are out of scope.

Sources: `mm4/src/bank38.asm` (all eight AIs, $A800-$B82D), `bank35.asm` (intro shell $A7F9-$A8ED), `bank3A.asm` (damage), `fixed/*.asm` (renderer, physics, CHR streaming). Every number below was re-read from the **Rev 1** ROM.

## Rev 0 vs Rev 1

I reassembled every PRG bank of the (Rev 0) disassembly with a scratch assembler and compared it with the Rev 1 ROM. Only two places differ:

| where | Rev 0 | Rev 1 | meaning |
|---|---|---|---|
| bank $2C $B74A (file 0x5975A) | $FF | $00 | Flash Stopper table entry of enemy type $4A (not a boss) |
| fixed $FFF0-$FFF1 (file 0x80000-0x80001) | 8B 66 | 8A 67 | header checksum |

No table moved, so every disassembly address is valid for Rev 1. Nothing a boss uses changed.

## Conventions

- **file_offsets**: every file/tile/file_offset is a byte offset into the Rev 1 .nes INCLUDING the 16-byte header. PRG banks are 8 KB: bank n, CPU addr a -> 0x10 + n*0x2000 + (a & 0x1FFF). Fixed bank ($C000-$FFFF) = banks $3E/$3F -> 0x7C010 + (a - $C000). Two-bank CHR sources (bank N at $8000, N+1 at $A000) are contiguous: 0x10 + N*0x2000 + (a - $8000).
- **chr**: MM4 has CHR-RAM. Sprite tiles live at PPU $1000-$1FFF = 16 pages of 16 tiles (page p = tiles (p-$10)*16..+15). A tile's 'tile' value is the file offset of the 16 bytes that are in that slot in the boss room; 'chr_page' = PPU page ($10-$1F).
- **speeds**: whole.sub hex (sub/256) per frame plus decimal. yvel positive = UP. xvel is a magnitude applied in the facing direction (ent_dir bit0 right, bit1 left, bit2 down, bit3 up).
- **gravity**: $99 = $40 subtracted from yvel each frame (0.25 px/f^2), $15 underwater; terminal $F9.00 (-7 px/f). entity_stop_y sets yvel $FF.00.
- **positions**: x 0-255 within the screen, y 0-239; the entity origin. Sprite x/y in frames = OAM offsets from the origin (OAM y convention, add 1 for the drawn line).
- **timers**: frames at 60 Hz. An anim phase lasts ticks+1 frames.
- **hitbox**: shape byte: bit7 = contact damage, bit6 = SHOOTABLE (clear = shots deflect), low 6 bits = box index. Contact: |dx| < W ($F9F4) and |dy| < H ($F9B4, -8 while sliding). Weapon: |dx| < $FB1C + shot size, |dy| < $FADC + shot size. 'hitbox' [w,h] = [2*(W-8), 2*(H-12)] (MM3 file convention).
- **frames**: one sprite type per anim sub: frames.sequence = one entry per anim_state {anim_id, anim_state, frame_id (sprite record id), duration (= ticks+1), sprites[{x, y, tile, chr, chr_page, palette, hflip, vflip}]}. Drawn facing LEFT; facing right uses posset+1 and XORs attr with $40 (mirror x' = -x-8). frame_id 0 / end = the entity deletes itself.
- **weapon_names**: 0 buster, 1 rush_coil, 2 rush_jet, 3 rush_marine, 4 rain_flush, 5 wire, 6 balloon, 7 dive_missile, 8 ring_boomerang, 9 drill_bomb, A dust_crusher, B pharaoh_shot, C flash_stopper, D skull_barrier
- **entity_arrays**: $0300 type, $0318/$0330/$0348 x sub/px/screen, $0360/$0378/$0390 y, $03A8/$03C0 xvel sub/px, $03D8/$03F0 yvel, $0408 shape, $0420 dir, $0450 hp, $0468 timer ('ent_hp'), $0480 var5, $0498 var6, $04B0 angle, $04C8 var1, $04E0 var2, $0528 flags, $0540 anim phase, $0558 sub, $0570 var3 (anim tick), $0588/$05A0 behaviour PC, $05B8 stun

## Common boss engine

- **Boss slot**: $0146 (set by player_death_freeze $FD9C during the intro: it stores X); the boss is an ordinary entity in slots 5-$17
- **Intro**:
  - spawn: stage object list spawn code $79 -> type $B8 (intro shell, behaviour bank35 $A7F9), flags $90, shape 0, sub 0, at (216, 0) of the boss screen. If the stage's bit in bosses_beaten is set the player teleports out (state 8) instead.
  - state0: calls player_death_freeze $FD9C every frame until the player state is $09: queues sound $11 (boss music; $45 on stage $0F), player state $09 (frozen), $0146 = boss slot.
  - drop: sub = $A8AC[boss] = $44+boss (the intro pose anim). Falls with entity_process_y_vel (no collision) until y >= $80, then the gravity mover with probe $A8B4[boss] until it lands.
  - pose: the intro anim runs until anim_phase == 5 and is then held (var3 cleared each frame). Same anim and hold state as the stage-select intro (MM4_INTRO.md).
  - hp_fill: $0132 = $8F (boss meter on), $BF = 0; after the pose, $BF +1 every 8th frame with sound $29 up to 28 (224 frames).
  - morph: type $A8BC, sub $A8C4, shape $A8CC, xvel $A8DE (sub) / $A8E6 (px), hp 28, entity_stop_y (yvel $FF.00), player state 0. The real AI starts from the type's initial PC (bank3A $8683/$8753, bank $85B3 = $38).
  - tables (bank $35, Rev 1 file offsets): intro_sub 0x6A8BC, floor_probe 0x6A8C4, type 0x6A8CC, sub 0x6A8D4, shape 0x6A8DC, boss_rush_order 0x6A8E4, victory_flash_colours 0x6A8EC, xvel_sub 0x6A8EE, xvel_px 0x6A8F6
  - Boss-rush pad order $A8D4 = 2 0 7 6 1 3 4 5; victory flash colours $A8DC = $0F/$20 (type $29 victory sequence, bank35 $A8EE).
- **Damage**:
  - tables: contact: bank3A $8413+type. Weapon w: bank ($20|w) $B700+type (w: 0 buster, 1 Rush Coil, 2 Rush Jet, 3 Rush Marine, 4 Rain Flush, 5 Wire, 6 Balloon, 7 Dive Missile, 8 Ring Boomerang, 9 Drill Bomb, A Dust Crusher, B Pharaoh Shot, C Flash Stopper, D Skull Barrier).
  - hit_rule: bank3A L_8097: A = (shape & $40) | dmg; 0 -> no effect. dmg 0 or shape bit6 clear -> deflect (sound $2B; the shot becomes type $03 moving 4/4 px/f back and up; Ring Boomerang, wire and Skull Barrier do not bounce). bit6 set and dmg > 0 -> damage (sound $26).
  - boss_invulnerability: 48 frames, see each boss invincibility_after_hit
  - flash_stopper: nonzero table entry = freezable (stun $82 refreshed while the stop timer $013C/$013D runs); damage during the freeze from the buster table. Only Pharaoh Man ($FF) is freezable among the eight.
  - rain_flush: screen-wide: every entity with stun 0 takes the Rain Flush table damage once while $013A != 0 and $0145 < $10; its stun is then set to $013A.
  - contact: shape bit7 and the player overlaps the contact box (entity_same_screen $F95D) and the player state < 6 -> bank3A L_81CC: player hp -= $8413[type]; state 6 (hurt).
- **Boss i-frames / hit flash**: bank3A L_830F, for the boss slot while $0132 bit7 is set: stun = (stun & $80) | $30; hits are ignored while stun is $01-$7F or >= $83 (so a Flash-Stopper-frozen boss, stun $80-$82, can still be hit). The renderer decrements stun every frame (fixed_entity_core.asm:285-291) -> 48 frames. While stun is nonzero and bit1 set, the body is not drawn: sprite id $DF (a 24x24 hit spark, $DD5E[stage] = $DF for stages 0-7) is drawn instead (fixed_entity_core.asm:326-347). palette_cycle runs every frame for the boss.
- **Death**: hp 0 -> type = bank3A $84E3[type] = $77 for all eight bosses (boss defeat handler: explosion, weapon get).
- **RNG**: 32-bit LFSR at $E4-$E7, advanced once per frame. Shared picker bank38 L_B71E (faces the player first) / L_B724: index = (($E7 + $E4 + $E5) & 7) + 8 * class, class = 2 if |dx| >= 128, 1 if >= 64, else 0 ($B744).
- **Collision probes** (vertical $D69E/$D6DE (file 0x7D6AE/0x7D6EE), horizontal $D808/$D848 (file 0x7D818/0x7D858): [count-1, offset, first point, steps...]). entity_player_collide $F0F8 is really 'move vertically with gravity + tile collision' (probe Y when falling, Y+1 rising; carry = landed/ceiling). gravity $99 = $40 per frame on yvel (y up positive), terminal $F9.00. entity_horiz_dispatch $F3ED moves x by xvel in the facing direction with wall probe Y (Y+1 moving left); carry = wall.

| probe | kind | offset | points |
|---|---|---|---|
| 0x08 | floor (falling; Y+1 = ceiling) | y +12 | x [-11, 0, 11] |
| 0x0A | floor (falling; Y+1 = ceiling) | y +16 | x [-11, 0, 11] |
| 0x0C | floor (falling; Y+1 = ceiling) | y +12 | x [-11, 0, 11] |
| 0x13 | floor (falling; Y+1 = ceiling) | y +20 | x [-11, 0, 11] |
| 0x0C | wall (moving right; Y+1 = left, mirrored) | x +16 | y [0] |
| 0x0E | wall (moving right; Y+1 = left, mirrored) | x +12 | y [-7, 7] |
| 0x14 | wall (moving right; Y+1 = left, mirrored) | x +12 | y [-11, 0, 11] |
| 0x32 | wall (moving right; Y+1 = left, mirrored) | x +12 | y [-15, 0, 15] |
| 0x34 | wall (moving right; Y+1 = left, mirrored) | x +12 | y [-20, -4, 12, 20] |

- **Spawn offsets** (entity_spawn_offset $F49C, tables $F50B x / $F573 x screen / $F5DB y / $F643 y page, index $10; even = facing left, odd = right): $2B/$2C x -24/+24 y 0; $2D/$2E x -16/+16 y +4; $2F/$30 x -16/+16 y -4; $48/$49 x -8/+8 y -12; $4A/$4B x -28/+28 y +2; $4C/$4D x -12/+12 y +4; $4E/$4F x +8/-8 y +4; $50/$51 x -16/+16 y +8 (y positive = down).
- **Direction table** $F796[16] (16-direction index -> dir byte): 08 09 09 09 01 05 05 05 04 06 06 06 02 0A 0A 0A (0 = up, 4 = right, 8 = down, 12 = left).
- **Speed sets** for entity_set_dir_velocity $FD17: A = 0 -> 2.0 px/f, 8 -> 4.0, $10 -> 6.0 along the 16 directions (tables $FD45/$FD5D).
- **Boss CHR**: on every section change fixed L_CEE1 loads the BG palette set $B550/$B590 of the stage bank and calls stage_load_screen $DA8B with A = $B560[section]. That reads bank $29's directory $B800/$B860[A]: 8 palette bytes (-> $0618-$061F = sprite palettes 2 and 3) then [bank, tile count, src hi, PPU hi] entries, which scroll_update $DABB streams into CHR-RAM 3 tiles (48 bytes) per frame through the $0780 packet (the disassembly calls these 'nametable columns'; they are CHR tiles). So **the boss room's sprite tiles and SP2/SP3 are bank-$29 entry $B560[boss section]**. Pages not in that stream keep what the stage visual set (bank $28, X = stage id) loaded: $10-$19 from bank $00 $8000 (common sprites, + $19 from bank $04 $9300 = HUD).

## Summary

| stage | boss | type | PC (bank38) | hp | contact | shape | contact box W,H | weapon box | weakness | boss room | CHR entry | spawn screen |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | Bright Man | $8B | $B53C | 28 | 8 | 0xE3 | [18, 36] | [12, 26] | rain_flush (4) | section 8 (desc 0x30) | $2D | 26 |
| 1 | Toad Man | $8D | $B747 | 28 | 8 | 0xE3 | [18, 36] | [12, 26] | drill_bomb (4) | section 12 (desc 0x30) | $2E | 27 |
| 2 | Drill Man | $7E | $B045 | 28 | 8 | 0xF6 | [17, 23] | [11, 13] | dive_missile (3) | section 9 (desc 0x30) | $2B | 22 |
| 3 | Pharaoh Man | $84 | $B330 | 28 | 4 | 0xE4 | [18, 28] | [12, 18] | flash_stopper (freeze) / rain_flush 2 / dust_crusher 2 (2) | section 9 (desc 0x30) | $2C | 32 |
| 4 | Ring Man | $75 | $AA6A | 28 | 8 | 0xE3 | [18, 36] | [12, 26] | pharaoh_shot (2) | section 12 (desc 0x30) | $27 | 24 |
| 5 | Dust Man | $79 | $AD28 | 28 | 8 | 0xE3 | [18, 36] | [12, 26] | ring_boomerang (4) | section 8 (desc 0x30) | $29 | 23 |
| 6 | Dive Man | $7C | $AEC6 | 28 | 8 | 0xE4 | [18, 28] | [12, 18] | skull_barrier (4) | section 11 (desc 0x30) | $2A | 24 |
| 7 | Skull Man | $71 | $A800 | 28 | 8 | 0xF6 | [17, 23] | [11, 13] | dust_crusher (4) | section 9 (desc 0x30) | $28 | 26 |

### Weapon damage (Rev 1; bank ($20|w) $B700 + type)

| boss | P | Coil | Jet | Marine | Rain | Wire | Balloon | Dive | Ring | Drill | Dust | Pharaoh | Flash | Skull |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Bright Man ($8B) | 1 | 1 | 1 | 1 | 4 | 1 | 0 | 1 | 1 | 1 | 1 | 1 | 0 | 2 |
| Toad Man ($8D) | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 1 | 1 | 4 | 1 | 1 | 0 | 1 |
| Drill Man ($7E) | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 3 | 1 | 1 | 1 | 1 | 0 | 1 |
| Pharaoh Man ($84) | 1 | 1 | 1 | 1 | 2 | 1 | 0 | 1 | 1 | 1 | 2 | 1 | $FF | 1 |
| Ring Man ($75) | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 1 | 1 | 1 | 1 | 2 | 0 | 1 |
| Dust Man ($79) | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 1 | 4 | 1 | 1 | 1 | 0 | 1 |
| Dive Man ($7C) | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 1 | 1 | 1 | 3 | 1 | 0 | 4 |
| Skull Man ($71) | 1 | 1 | 1 | 1 | 2 | 1 | 0 | 1 | 1 | 1 | 4 | 0 | 0 | 1 |

Flash column: nonzero = can be frozen, not damage. Pharaoh Man's $FF makes him freezable; while frozen the buster table applies. Balloon (6) is 0 everywhere (it is a platform). Projectile rows are in each boss's section.

## 0. Bright Man (type $8B)

### Behaviour

Action cycler. After a 30-frame idle (sub $34) it faces the player and, unless a rage stomp is due, picks an action with the shared range randomizer L_B71E: index = ($E7+$E4+$E5)&7 + 8*range class (x distance <64 / 64-127 / >=128) into $B6C8 (sub $35 = leap, $38 = volley). LEAP: yvel $06.EE, xvel = distance/55 (div16, so it lands on the player), gravity probe $13, wall probe $34; a wall while falling zeroes yvel (drops straight). VOLLEY: pattern p = random 0-7 (($E6+$E7)&7, $E6 updated), 4 shots 20 frames apart, each from pattern row $B6E4[p*4+i] (class 0 = up-diagonal, 1 = straight, 2 = down-diagonal). RAGE STOMP: the first time its OWN hp equals 16, 8 or 4 when the idle ends (var1 remembers the tier) it plays sub $37; at anim phase 8 it sets quake_stun $AD = $FF (the player's whole state machine is skipped for 255 frames, bank3C:L_80DA; being hurt clears it, bank3A:L_81CC) and strobes $0610 (the shared backdrop colour, mirrored as sprite palette 0 entry 0) white ($30) every other 2-frame beat for 18 frames; ends at phase $0C -> idle.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | $B53C init | - | first action = index 0 ($B6C8[0] = $35, leap) | 2 |
| 1 | $B541 idle/chooser | $34 | ent_hp (timer) 30 -> 0; face player; rage check (hp == 4/8/16 and != var1) -> 4; else L_B71E random action | 2 / 3 / 4 |
| 2 | $B58E leap set-up -> $B5BE air | $35 | yvel $06.EE (6.930); xvel = dist/55; each frame gravity probe $13 (carry = landed) then wall probe $34 | 1 (on landing: timer 30, sub $34) |
| 3 | $B5DA volley set-up -> $B5F6 | $38 fire / $34 between shots | 4 shots: at anim phase 1 spawn type $8C (release), at phase 3 next shot after 20 frames (ent_angle delay, sub $34 meanwhile); facing re-evaluated every frame | 1 after 4th shot |
| 4 | $B690 rage stomp | $37 | phase 8: quake_stun $FF + 18-frame flash (var2); phase $0C done | 1 |

### Routines

- $8B: bank38 $B53C Bright Man (bank38.asm:2087-2290)
- $8C: type $8C, bank38 $B718 (Bright spread shot)

### Start (intro shell -> fight)

- Spawn: screen 26, x 216, y 0 (type $B8). Intro anim $44 (held at phase 5), landing probe 0x13 (y +20, x [-11, 0, 11]).
- Morph: type 0x8B, sub $34, shape $E3, xvel $01.80 (1.500 px/f), hp 28, PC $B53C (bank38, from bank3A $8683/$8753).

### Projectiles

- **$8C Bright spread shot**: spawned at offset $50/$51 (x -16/+16, y +8) at anim phase 1 of sub $38; xvel/yvel from the class table, dir = Bright's facing | up/down bits; flies straight (no gravity, no terrain), removed off-screen by the engine. Speeds: $03.EB x + $00.C7 y (diagonal classes) or $04.00 x. Shape 0x8F (contact True, shootable False), contact box [11, 15], weapon box [5, 5], contact damage 4; weapon damage skull_barrier $FF. Anim $08.

### Key numbers

- idle: 30 (frames between actions ($B625 LDA #$1E))
- leap_yvel: $06.EE (6.930 px/f) (bank38 $B58E)
- leap_xvel: x_dist/55 (div16 dividend = |dx|, divisor $37; lands near the player)
- volley_shots: 4 (var6 = 3 then decremented to 0 (4 releases))
- shot_gap: 20 (frames between volley shots ($14))
- rage_hp: [16, 8, 4] (own hp tiers that trigger the stomp once each)
- quake_stun: 255 (frames the player is frozen ($AD = $FF), cleared when the player is hurt)
- flash: 18 (frames of backdrop strobing ($12), white on frames where (timer>>1)&1)

### Tables

- action subs (24, by range class), bank38 $B6C8 (file 0x716D8): near: 35 38 35 38 35 38 35 35 (leap 5/8); mid: 35 38 35 38 38 35 38 35 (4/8); far: 38 35 38 35 38 35 38 38 (leap 3/8). $35 = leap, $38 = volley
- action PC lo/hi by sub&1, bank38 $B6E0 (file 0x716F0): sub&1 = 0 -> $B5DA volley, 1 -> $B58E leap
- shot patterns (8 rows x 4), bank38 $B6E4 (file 0x716F4): velocity class per shot (0 up-diag, 1 straight, 2 down-diag)
- shot velocity by class, bank38 $B704 (file 0x71714): xsub EB 00 EB 00 | xpx 03 04 03 04 | ysub C7 00 C7 00 | ypx 0 | dir OR 08,00,04,00: class0 = 3.918 x, 0.777 up; class1 = 4.000 x; class2 = 3.918 x, 0.777 down

### RNG and player conditions

- RNG: ($E7+$E4+$E5)&7 for the action (L_B724); volley pattern ($E6+$E7+c)&7, result stored back to $E6
- Player conditions: none read (no controller reads); facing re-evaluated before each action and every volley frame

### Hitboxes per state

| state | byte | contact | shootable | contact box W,H (|dx|<W, |dy|<H) | weapon box | MM6 hitbox [w,h] |
|---|---|---|---|---|---|---|
| normal | 0xE3 | True | True | [18, 36] | [12, 26] | [20, 48] |

Changes: none: shape stays $E3 (from the intro shell) for the whole fight. Contact damage 8 (bank3A $8413+$8B, file 0x744AE).

### Anims (pair $0F; tile ids in the boss room)

| sub | descriptor | last state | frames/state | sprite ids | tiles | palettes |
|---|---|---|---|---|---|---|
| $34 | $B693 (file 0x1F6A3) | 0 | 9 | 5B | $A0-$E4 (20 tiles) | [1, 2, 3] |
| $35 | $B696 (file 0x1F6A6) | 0 | 9 | 5E | $A0-$E5 (20 tiles) | [1, 2, 3] |
| $37 | $B69F (file 0x1F6AF) | 12 | 6 | 5A 5A 59 5F 59 5F 60 61 62 62 59 59 59 | $8B-$FF (53 tiles) | [1, 2, 3] |
| $38 | $B6AE (file 0x1F6BE) | 3 | 6 | 5C 63 63 63 | $8C-$E3 (23 tiles) | [1, 2] |
| $44 | $B6FF (file 0x1F70F) | 5 | 9 | 5B 5A 5A 5D 5D 5D | $87-$E4 (45 tiles) | [1, 2, 3] |
| $08 | $B593 (file 0x1F5A3) | 0 | 9 | 14 | $8A-$8A (1 tiles) | [1] |
| $DF (hit spark) | record $995A (file 0x1F96A) | - | 1 | DF | $48 $68 $48 $58 $69 $58 $67 $68 $67 | [1] |

Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON `sprite_types` / `projectile_sprite_types`.

### Arena, boss-room CHR and palettes

- Stage bank 0x20; boss room = section 8, 0x30 (section descriptor $B530[8]: bit4 boss door, bit5 horizontal, length nibble 0 = 1 screen); spawn screen 26.
- CHR entry: stage bank $20 $B560+8 (file 0x41578); bank29 $B800/$B860+0x2D (files 0x5383D / 0x5389D); bank29 $BBC4 (file 0x53BD4): 8 palette bytes -> $0618-$061F (SP2, SP3), then [bank, tile count, src hi, PPU hi]* $FF.
- Stream (in order):
  - bank 0x00 src $9000, 96 tiles -> PPU $1A00 (sprite tiles $A0-$FF), file 0x1010-0x160F
  - bank 0x02 src $B400, 16 tiles -> PPU $1800 (sprite tiles $80-$8F), file 0x7410-0x750F
- Sprite pages at the fight (PPU page: file offset of its 16 tiles):

| tiles | PPU | file | loaded by |
|---|---|---|---|
| $00-$0F | $1000 | 0x10 | stage visual set 0 |
| $10-$1F | $1100 | 0x110 | stage visual set 0 |
| $20-$2F | $1200 | 0x210 | stage visual set 0 |
| $30-$3F | $1300 | 0x310 | stage visual set 0 |
| $40-$4F | $1400 | 0x410 | stage visual set 0 |
| $50-$5F | $1500 | 0x510 | stage visual set 0 |
| $60-$6F | $1600 | 0x610 | stage visual set 0 |
| $70-$7F | $1700 | 0x710 | stage visual set 0 |
| $80-$8F | $1800 | 0x7410 | bank29 entry $2D (section 8) |
| $90-$9F | $1900 | 0x9310 | stage visual set 0 |
| $A0-$AF | $1A00 | 0x1010 | bank29 entry $2D (section 8) |
| $B0-$BF | $1B00 | 0x1110 | bank29 entry $2D (section 8) |
| $C0-$CF | $1C00 | 0x1210 | bank29 entry $2D (section 8) |
| $D0-$DF | $1D00 | 0x1310 | bank29 entry $2D (section 8) |
| $E0-$EF | $1E00 | 0x1410 | bank29 entry $2D (section 8) |
| $F0-$FF | $1F00 | 0x1510 | bank29 entry $2D (section 8) |

- Sprite palettes: SP0 0F 0F 2C 11; SP1 0F 0F 30 37; SP2 0F 0F 20 26; SP3 0F 0F 20 29. SP0/SP1 = fixed $C853 (file 0x7C863), loaded at stage start: SP0 = Mega Man body (colours 2-3 change with the weapon), SP1 = Mega Man face/white, shared by the bosses (palette 1). SP2/SP3 from the boss-room CHR stream. Bosses draw with palettes 1-3.
- boss corridor = section 7, boss room = section 8 (both descriptor $30: boss door, 1 screen); shutter data stage bank $B570-$B589 (see R1).
- Bright Man's room: plain floor. Fight starts when the shell lands; the rage flash darkens/whitens only the backdrop colour.
- Room layout / floor: not decoded by R3: the room is screen 26 of stage 0; use R1/R2's stage JSON for the tiles/collision.

### Uncertainties

- The stomp flash writes $0610 (backdrop colour shared by BG and sprites); the 'sprite palette 0' annotation in the disassembly is misleading.
- quake_stun freezes the player in any state (airborne too); the annotation 'stun a grounded player' is not backed by a ground check in bank3C:L_80DA.

## 1. Toad Man (type $8D)

### Behaviour

Stands (sub $41) facing the player with a 64-frame timer. If the player PRESSES B (joy1_press & $40) while the timer runs it leaps at the player: yvel $06.00, xvel = distance/48 (div16), sub $42, gravity probe $0A, wall probe $32 (wall while falling -> drop straight); the leap anim is held at phase 1 while airborne, phase 3 after landing -> stand. When the timer expires it starts the ACID RAIN summon (sub $43): if any player shot overlaps it (weapon_fire_check) before anim phase 8 the summon is cancelled (back to standing). At phase 8: sub $6E (arms up), rain clock var5 = 128 frames, $0145 = its slot, $013A = 120 (the Rain Flush screen effect globals), and on the 9th frame of the rain (clock == $78) the player takes Toad's contact damage (bank3A $8000 = L_81CC with X = Toad, 8 hp) unless invulnerable ($3C != 0) or already hurt (state >= 6). When the clock runs out -> standing.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | $B747 stand | $41 | timer 64; face player; B press -> 1; timer 0 -> 2 | 1 / 2 |
| 1 | $B7A7 leap | $42 (held at phase 1 in the air) | yvel 6.00, xvel dist/48; gravity probe $0A, wall probe $32; landed -> phase 2..3 | 0 |
| 2 | $B7DA summon | $43 | shot overlap before phase 8 -> 0; phase 8 -> 3 | 0 / 3 |
| 3 | $B804 rain | $6E | 128 frames; damage tick at clock $78 (8 hp to the player) | 0 |

### Routines

- $8D: bank38 $B747 Toad Man (bank38.asm:2320-2440)

### Start (intro shell -> fight)

- Spawn: screen 27, x 216, y 0 (type $B8). Intro anim $45 (held at phase 5), landing probe 0x0A (y +16, x [-11, 0, 11]).
- Morph: type 0x8D, sub $41, shape $E3, xvel $01.80 (1.500 px/f), hp 28, PC $B747 (bank38, from bank3A $8683/$8753).

### Projectiles

None (the attack is not an entity).

### Key numbers

- stand_timer: 64 (frames before the rain summon ($40))
- leap_yvel: $06.00 (6.000 px/f) (dodge leap)
- leap_xvel: x_dist/48 (div16 by $30)
- rain_frames: 128 (rain pose duration ($80))
- rain_effect: 120 ($013A = $78 (screen rain effect timer, shared with Rain Flush))
- rain_damage: 8 (one hit, Toad's contact damage via L_81CC, on rain frame 9)

### RNG and player conditions

- RNG: none (purely reactive)
- Player conditions: joy1_press bit6 (B) -> leap; any shot overlapping during the summon cancels it

### Hitboxes per state

| state | byte | contact | shootable | contact box W,H (|dx|<W, |dy|<H) | weapon box | MM6 hitbox [w,h] |
|---|---|---|---|---|---|---|
| normal | 0xE3 | True | True | [18, 36] | [12, 26] | [20, 48] |

Changes: none (shape $E3 throughout). Contact damage 8 (bank3A $8413+$8D, file 0x744B0).

### Anims (pair $0F; tile ids in the boss room)

| sub | descriptor | last state | frames/state | sprite ids | tiles | palettes |
|---|---|---|---|---|---|---|
| $41 | $B6EB (file 0x1F6FB) | 0 | 9 | 88 | $A0-$FC (18 tiles) | [1, 2, 3] |
| $42 | $B6EE (file 0x1F6FE) | 3 | 7 | 89 8A 89 89 | $A0-$FD (37 tiles) | [1, 2, 3] |
| $43 | $B6F4 (file 0x1F704) | 8 | 6 | 8B 8C 8D 8E 8D 8E 8D 8C 8C | $A0-$FE (61 tiles) | [1, 2, 3] |
| $6E | $B7F3 (file 0x1F803) | 1 | 11 | 8D 8E | $DF-$FE (31 tiles) | [1, 2, 3] |
| $45 | $B707 (file 0x1F717) | 5 | 9 | 88 89 89 8F 8F 8F | $85-$FD (49 tiles) | [1, 2, 3] |
| $DF (hit spark) | record $995A (file 0x1F96A) | - | 1 | DF | $48 $68 $48 $58 $69 $58 $67 $68 $67 | [1] |

Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON `sprite_types` / `projectile_sprite_types`.

### Arena, boss-room CHR and palettes

- Stage bank 0x21; boss room = section 12, 0x30 (section descriptor $B530[12]: bit4 boss door, bit5 horizontal, length nibble 0 = 1 screen); spawn screen 27.
- CHR entry: stage bank $21 $B560+12 (file 0x4357C); bank29 $B800/$B860+0x2E (files 0x5383E / 0x5389E); bank29 $BBD5 (file 0x53BE5): 8 palette bytes -> $0618-$061F (SP2, SP3), then [bank, tile count, src hi, PPU hi]* $FF.
- Stream (in order):
  - bank 0x00 src $9600, 96 tiles -> PPU $1A00 (sprite tiles $A0-$FF), file 0x1610-0x1C0F
  - bank 0x02 src $B700, 16 tiles -> PPU $1800 (sprite tiles $80-$8F), file 0x7710-0x780F
- Sprite pages at the fight (PPU page: file offset of its 16 tiles):

| tiles | PPU | file | loaded by |
|---|---|---|---|
| $00-$0F | $1000 | 0x10 | stage visual set 1 |
| $10-$1F | $1100 | 0x110 | stage visual set 1 |
| $20-$2F | $1200 | 0x210 | stage visual set 1 |
| $30-$3F | $1300 | 0x310 | stage visual set 1 |
| $40-$4F | $1400 | 0x410 | stage visual set 1 |
| $50-$5F | $1500 | 0x510 | stage visual set 1 |
| $60-$6F | $1600 | 0x610 | stage visual set 1 |
| $70-$7F | $1700 | 0x710 | stage visual set 1 |
| $80-$8F | $1800 | 0x7710 | bank29 entry $2E (section 12) |
| $90-$9F | $1900 | 0x9310 | stage visual set 1 |
| $A0-$AF | $1A00 | 0x1610 | bank29 entry $2E (section 12) |
| $B0-$BF | $1B00 | 0x1710 | bank29 entry $2E (section 12) |
| $C0-$CF | $1C00 | 0x1810 | bank29 entry $2E (section 12) |
| $D0-$DF | $1D00 | 0x1910 | bank29 entry $2E (section 12) |
| $E0-$EF | $1E00 | 0x1A10 | bank29 entry $2E (section 12) |
| $F0-$FF | $1F00 | 0x1B10 | bank29 entry $2E (section 12) |

- Sprite palettes: SP0 0F 0F 2C 11; SP1 0F 0F 30 37; SP2 0F 0F 38 29; SP3 0F 0F 27 2C. SP0/SP1 = fixed $C853 (file 0x7C863), loaded at stage start: SP0 = Mega Man body (colours 2-3 change with the weapon), SP1 = Mega Man face/white, shared by the bosses (palette 1). SP2/SP3 from the boss-room CHR stream. Bosses draw with palettes 1-3.
- boss corridor = section 11, boss room = section 12 (both descriptor $30: boss door, 1 screen); shutter data stage bank $B570-$B589 (see R1).
- Toad Man's room (rain stage); the rain attack is a screen effect, not an entity.
- Room layout / floor: not decoded by R3: the room is screen 27 of stage 1; use R1/R2's stage JSON for the tiles/collision.

### Uncertainties

- Toad's rain writes $013A/$0145, the same globals Rain Flush uses. If the player has Rain Flush selected while it rains, bank3A:L_80DB would treat it as an active flush (possible quirk; not tested).
- Which code draws the rain graphics for Toad's attack was not traced (shared Rain Flush effect code, see R4).

## 2. Drill Man (type $7E)

### Behaviour

On its first frame sets weather_split_y = $B8 (sprites below y $B8 are drawn behind the BG, so it sinks into the floor). First action is $B28F[1] = $2A (dive). Afterwards: 30-frame idle (sub $29), then L_B71E random action from $B28F: $30 WALK-SHOOT ($B06E): xvel $01.80, walk 42 frames (wall probe $32), then face the player and fire (sub $31; at phase 1 a walking mine type $7F), restore the old direction and walk 26 more frames, fire again, ... until a wall stops it (-> recover). $2F LEAP ($B104): xvel = (dist+32)/55, yvel $06.EE, gravity probe $0A, wall probe $32, land -> recover. $2A DIVE ($B146): at anim phase 2 it hops in place (sub $2C drilling, shape $B6, yvel $04.E5, no x motion; sub $2D/$2E pose while falling), gravity probe $0C; on hitting the floor it spawns a dirt fountain ($82), waits 16 frames, then sinks 1 px/f with entity_move_down_collide to y $D0, shape 0, and stays hidden 210 frames ($D2). With 30 frames left it records the player's x clamped to $20-$E0; at 0 it reappears at that x, yvel $06.52, sub $2C, shape $F6, another fountain, rises without collision (entity_process_y_vel) and falls with gravity probe $0A (sub $2A at the apex, $2F landing), then recovers.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | $B045 init | - | weather_split_y = $B8; action $2A | 3 |
| 1 | $B04D chooser | $29 | timer 30; L_B71E -> $B28F sub; PC by sub&3 from $B2A7/$B2AB | 2 / 3 / 4 |
| 2 | $B06E/$B087 walk-shoot | $30 walk / $31 fire | 1.5 px/f, 42 frames, fire mine at phase 1, end at phase 3, 26-frame walks between shots; wall -> recover | 5 |
| 3 | $B146 dive -> $B16B -> $B1C8 -> $B1F4 -> $B23C | $2A / $2C / $2D / $2E / $2A / $2F | hop yvel 4.89 in place, land, fountain, 16-frame delay, sink to y $D0, 210 frames hidden, re-emerge under the player (x clamped $20-$E0) at yvel 6.32 | 5 |
| 4 | $B104 leap -> $B137 | $2F | yvel 6.93, xvel (dist+32)/55; probes $0A/$32 | 5 |
| 5 | L_B26D recover | $29 | face player, timer 30 | 1 |

### Routines

- $7E: bank38 $B045 Drill Man (bank38.asm:1500-1775)
- $7F: type $7F, bank38 $B2AF (Drill bomb (walking mine))
- $82: type $82, bank38 $B2E3 (dirt fountain (spawner))
- $83: type $83, bank3B $9F85 (mine explosion (type $83))

### Start (intro shell -> fight)

- Spawn: screen 22, x 216, y 0 (type $B8). Intro anim $46 (held at phase 5), landing probe 0x0A (y +16, x [-11, 0, 11]).
- Morph: type 0x7E, sub $29, shape $F6, xvel $01.80 (1.500 px/f), hp 28, PC $B045 (bank38, from bank3A $8683/$8753).

### Projectiles

- **$7F Drill bomb (walking mine)**: spawned at offset $4A/$4B (x -28/+28, y +2) at phase 1 of sub $31, hp 1, xvel 4.00 in Drill's facing, timer 16 (ent_hp). Walks with wall probe $0E; when the timer hits 0 a 1-in-4 roll (($E5+$E6)&3 == 0) detonates it, otherwise the timer reloads 20; a wall also detonates it. Detonation: becomes type $83 (multi-explosion, sub $62 from anim pair $37, shape $94, contact 2). Only Drill Bomb hurts it (1).. Speeds: $04.00. Shape 0xC0 (contact True, shootable True), contact box [16, 20], weapon box [10, 10], contact damage 3; weapon damage drill_bomb 1. Anim $33.
- **$82 dirt fountain (spawner)**: invisible spawner (ent_hp 2 = 3 bursts): every 8 frames one type $CC particle (sub $2B dirt anim, shape 0, harmless) at x +6/0/-6 ($B32A), y = $C0 - (8/20/4) ($B32D). Pure decoration.. Speeds: static. Shape 0x00 (contact False, shootable False), contact box [16, 20], weapon box [10, 10], contact damage 0; immune to everything. Anim $2B.
- **$83 mine explosion (type $83)**: explosion left by a detonating mine; anim pair $37 sub $62; contact 2. Speeds: -. Shape 0x94 (contact True, shootable False), contact box [24, 28], weapon box [18, 18], contact damage 2; immune to everything. Anim $62 (pair $37).

### Key numbers

- walk_xvel: $01.80 (1.500 px/f) (walk-shoot)
- walk_first: 42 (frames before the first mine ($2A))
- walk_next: 26 (frames between later mines ($1A))
- leap: yvel $06.EE (6.930), xvel (|dx|+32)/55 (leap)
- dive_hop: $04.E5 (4.895 px/f) (vertical hop before drilling in)
- sink_delay: 16 (frames on the floor before sinking)
- sink_speed: 1 px/f to y $D0 (entity_move_down_collide)
- hidden: 210 (frames underground ($D2); player x sampled at 30 left)
- erupt_yvel: $06.52 (6.320 px/f) (re-emergence)
- emerge_x_clamp: [32, 224] ($20-$E0)

### Tables

- action subs (24), bank38 $B28F (file 0x7129F): near: 2F 2A 2F 30 2A 2F 30 2F; mid: 30 2A 30 2F 30 2A 2A 30; far: 2F 2A 2A 30 2F 2F 2A 2A ($2F leap, $2A dive, $30 walk-shoot)
- action PC lo/hi by sub&3, bank38 $B2A7 (file 0x712B7): 0 -> $B06E walk, 1 -> $B06E, 2 -> $B146 dive, 3 -> $B104 leap
- fountain x spread / toss height, bank38 $B32A (file 0x7133A): x +6, 0, -6 ; y = $C0 - (8, 20, 4)

### RNG and player conditions

- RNG: action: L_B71E; mine detonation: ($E5+$E6+c)&3 == 0 every 20 frames
- Player conditions: none (distance only)

### Hitboxes per state

| state | byte | contact | shootable | contact box W,H (|dx|<W, |dy|<H) | weapon box | MM6 hitbox [w,h] |
|---|---|---|---|---|---|---|
| normal | 0xF6 | True | True | [17, 23] | [11, 13] | [18, 22] |
| diving | 0xB6 | True | False | [17, 23] | [11, 13] | [18, 22] |
| underground | 0x00 | False | False | [16, 20] | [10, 10] | [16, 16] |
| erupting | 0xF6 | True | True | [17, 23] | [11, 13] | [18, 22] |

Changes: $F6 normally; $B6 (contact, NOT shootable: shots deflect) from the dive jump until it is underground; $00 (no contact, not shootable) underground; $F6 again on eruption. Contact damage 8 (bank3A $8413+$7E, file 0x744A1).

### Anims (pair $0F; tile ids in the boss room)

| sub | descriptor | last state | frames/state | sprite ids | tiles | palettes |
|---|---|---|---|---|---|---|
| $29 | $B655 (file 0x1F665) | 0 | 9 | 64 | $A0-$AF (16 tiles) | [1, 2, 3] |
| $2A | $B658 (file 0x1F668) | 2 | 5 | 67 67 67 | $BB-$C9 (15 tiles) | [1, 2, 3] |
| $2C | $B66B (file 0x1F67B) | 1 | 5 | 68 69 | $BC-$D8 (16 tiles) | [1, 2, 3] |
| $2D | $B66F (file 0x1F67F) | 1 | 5 | 6A 6A | $DE-$E0 (3 tiles) | [2] |
| $2E | $B673 (file 0x1F683) | 1 | 5 | 6B 6C | $CA-$DD (15 tiles) | [2, 3] |
| $2F | $B677 (file 0x1F687) | 1 | 5 | 66 66 | $A0-$BA (16 tiles) | [1, 2, 3] |
| $30 | $B67B (file 0x1F68B) | 3 | 7 | 6E 6D 6E 6F | $85-$FA (29 tiles) | [1, 2, 3] |
| $31 | $B681 (file 0x1F691) | 3 | 9 | 65 65 65 65 | $A2-$B6 (14 tiles) | [2, 3] |
| $46 | $B70F (file 0x1F71F) | 5 | 9 | 64 65 65 70 70 70 | $A0-$E8 (32 tiles) | [1, 2, 3] |
| $33 | $B68F (file 0x1F69F) | 1 | 3 | 71 72 | $F5-$FF (10 tiles) | [1, 2] |
| $2B | $B65D (file 0x1F66D) | 11 | 3 | 73 73 74 74 74 75 75 76 76 77 77 00 | $F0-$F4 (5 tiles) | [1] |
| $62 | $B322 (file 0x6F332) | 5 | 3 | 78 79 7A 7B 7C 00 | $60-$66 (7 tiles) | [1] |
| $DF (hit spark) | record $995A (file 0x1F96A) | - | 1 | DF | $48 $68 $48 $58 $69 $58 $67 $68 $67 | [1] |

Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON `sprite_types` / `projectile_sprite_types`.

### Arena, boss-room CHR and palettes

- Stage bank 0x22; boss room = section 9, 0x30 (section descriptor $B530[9]: bit4 boss door, bit5 horizontal, length nibble 0 = 1 screen); spawn screen 22.
- CHR entry: stage bank $22 $B560+9 (file 0x45579); bank29 $B800/$B860+0x2B (files 0x5383B / 0x5389B); bank29 $BB9A (file 0x53BAA): 8 palette bytes -> $0618-$061F (SP2, SP3), then [bank, tile count, src hi, PPU hi]* $FF.
- Stream (in order):
  - bank 0x00 src $9C00, 64 tiles -> PPU $1A00 (sprite tiles $A0-$DF), file 0x1C10-0x200F
  - bank 0x00 src $A000, 32 tiles -> PPU $1E00 (sprite tiles $E0-$FF), file 0x2010-0x220F
  - bank 0x02 src $B300, 16 tiles -> PPU $1800 (sprite tiles $80-$8F), file 0x7310-0x740F
- Sprite pages at the fight (PPU page: file offset of its 16 tiles):

| tiles | PPU | file | loaded by |
|---|---|---|---|
| $00-$0F | $1000 | 0x10 | stage visual set 2 |
| $10-$1F | $1100 | 0x110 | stage visual set 2 |
| $20-$2F | $1200 | 0x210 | stage visual set 2 |
| $30-$3F | $1300 | 0x310 | stage visual set 2 |
| $40-$4F | $1400 | 0x410 | stage visual set 2 |
| $50-$5F | $1500 | 0x510 | stage visual set 2 |
| $60-$6F | $1600 | 0x610 | stage visual set 2 |
| $70-$7F | $1700 | 0x710 | stage visual set 2 |
| $80-$8F | $1800 | 0x7310 | bank29 entry $2B (section 9) |
| $90-$9F | $1900 | 0x9310 | stage visual set 2 |
| $A0-$AF | $1A00 | 0x1C10 | bank29 entry $2B (section 9) |
| $B0-$BF | $1B00 | 0x1D10 | bank29 entry $2B (section 9) |
| $C0-$CF | $1C00 | 0x1E10 | bank29 entry $2B (section 9) |
| $D0-$DF | $1D00 | 0x1F10 | bank29 entry $2B (section 9) |
| $E0-$EF | $1E00 | 0x2010 | bank29 entry $2B (section 9) |
| $F0-$FF | $1F00 | 0x2110 | bank29 entry $2B (section 9) |

- Sprite palettes: SP0 0F 0F 2C 11; SP1 0F 0F 30 37; SP2 0F 0F 20 16; SP3 0F 0F 20 10. SP0/SP1 = fixed $C853 (file 0x7C863), loaded at stage start: SP0 = Mega Man body (colours 2-3 change with the weapon), SP1 = Mega Man face/white, shared by the bosses (palette 1). SP2/SP3 from the boss-room CHR stream. Bosses draw with palettes 1-3.
- boss corridor = section 8, boss room = section 9 (both descriptor $30: boss door, 1 screen); shutter data stage bank $B570-$B589 (see R1).
- Drill Man's room. weather_split_y $B8 puts sprites below y $B8 behind the BG (the floor), which is how it drills in; MM6 needs an equivalent (priority or clipping).
- Room layout / floor: not decoded by R3: the room is screen 22 of stage 2; use R1/R2's stage JSON for the tiles/collision.

### Uncertainties

- The dive hop has no horizontal motion code ($B16B only calls the gravity mover), so it drills in where it stands.
- Shape 0 underground: a shot overlapping its 10x10 weapon box would deflect (damage > 0 with bit6 clear). Probably unreachable because it is at y $D0 under the floor.

## 3. Pharaoh Man (type $84)

### Behaviour

Action cycler: 30-frame idle (sub $39), L_B71E random index -> $B4FE -> action 0/1/2, whose parameter block $B516 gives sub, PC, yvel, throw countdown (var5) and hop count (var6); xvel = 2.00. ACTION 0 FIRE ($B387, sub $3A): faces the player every frame; at anim phase $12 fires a fast shot (type $85, 6 px/f straight, offset $2B/$2C); at phase $15 -> idle. ACTION 1 LEAP ($B3C9, sub $3B): xvel = dist/50 (div16), yvel $06.52, throw countdown 24 (cleared if dist < 128), 1 hop. ACTION 2 HOPS (PC $B3F8 directly, sub $3B): xvel stays 2.00, yvel $04.E5, countdown 16, 2 hops. In the air ($B3F8): gravity probe $0A, wall probe $32 (a wall sets hops left = 1). The countdown hitting 0 switches to the throw form (sub+1, even $3C/$3E): at phase 2 it throws an AIMED shot (type $86, 4 px/f toward the player via entity_aim_setup), at phase 4 back to the jump form. While in a jump form it re-checks which side the player is on (L_B476) and swaps $3B <-> $3D (looking back) without changing its travel direction; a throw from $3E goes BEHIND it. Landing: hops left - 1; another hop at yvel $04.E5 with countdown 16, or idle when 0.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | $B330 init | - | ent_angle = 2; action 2 | 3 |
| 1 | $B33A idle/chooser | $39 | face; timer 30; L_B71E -> $B4FE -> block | 2 / 3 |
| 2 | $B387 fire | $3A | phase $12: type $85; phase $15 -> idle | 1 |
| 3 | $B3C9 (action 1) / $B3F8 air | $3B / $3D jump, $3C / $3E throw | gravity $0A, wall $32; countdown -> throw $86 at phase 2; land: hops-1 -> rehop 4.89 or idle | 1 |

### Routines

- $84: bank38 $B330 Pharaoh Man (bank38.asm:1862-2084)
- $85: type $85, bank38 $B52B (Pharaoh fast shot)
- $86: type $86, bank38 $B52E (Pharaoh aimed shot)

### Start (intro shell -> fight)

- Spawn: screen 32, x 216, y 0 (type $B8). Intro anim $47 (held at phase 5), landing probe 0x0A (y +16, x [-11, 0, 11]).
- Morph: type 0x84, sub $39, shape $E4, xvel $02.00 (2.000 px/f), hp 28, PC $B330 (bank38, from bank3A $8683/$8753).

### Projectiles

- **$85 Pharaoh fast shot**: spawned at offset $2B/$2C (x -24/+24, y 0), xvel 6.00 in the facing direction, entity_facing_dispatch only (straight, no terrain). Speeds: $06.00. Shape 0x91 (contact True, shootable False), contact box [16, 24], weapon box [10, 14], contact damage 6; weapon damage flash_stopper $FF, skull_barrier $FF. Anim $3F.
- **$86 Pharaoh aimed shot**: spawned at offset $4C+(dir&1)+(sub&3) (normal: $4C/$4D = x -12/+12, y +4; looking back ($3E): $4E/$4F = x +8/-8, y +4); aimed at the player at 4.00 px/f (entity_aim_setup: major axis 4.00, minor proportional), dir gets the vertical bits; moves with facing+vertical dispatch, removed when y_screen != 0. Speeds: $04.00 (aimed). Shape 0x8F (contact True, shootable False), contact box [11, 15], weapon box [5, 5], contact damage 2; weapon damage flash_stopper $FF, skull_barrier $FF. Anim $40.

### Key numbers

- xvel: $02.00 (set by every action load)
- leap_xvel: dist/50 (action 1 only)
- yvel: ['$06.52 (6.320)', '$04.E5 (4.895)'] (action 1 / action 2 and every re-hop)
- throw_countdown: [24, 16] (frames into the jump before the aimed throw (24 cleared to 0 = no throw if dist < 128))
- hops: [1, 2] (action 1 / 2)
- idle: 30 (frames)
- fast_shot: $06.00 (type $85)
- aimed_shot: $04.00 (type $86, entity_aim_setup)

### Tables

- action remap (24), bank38 $B4FE (file 0x7150E): near: 0 1 0 2 0 1 0 0 (fire 5/8); mid: 2 1 2 0 1 2 0 2; far: 1 0 1 2 1 0 1 1 (leap 5/8)
- parameter blocks, bank38 $B516 (file 0x71526): sub 3A/3B/3B | PC lo 87/C9/F8 | PC hi B3 | yvel sub 00/52/E5 | yvel px 00/06/04 | throw countdown 0/24/16 | hops 0/1/2

### RNG and player conditions

- RNG: L_B71E for the action
- Player conditions: player side relative to Pharaoh while airborne (throw direction); distance >= 128 enables the throw on action 1

### Hitboxes per state

| state | byte | contact | shootable | contact box W,H (|dx|<W, |dy|<H) | weapon box | MM6 hitbox [w,h] |
|---|---|---|---|---|---|---|
| normal | 0xE4 | True | True | [18, 28] | [12, 18] | [20, 32] |

Changes: none (shape $E4 throughout). Contact damage 4 (bank3A $8413+$84, file 0x744A7).

### Anims (pair $0F; tile ids in the boss room)

| sub | descriptor | last state | frames/state | sprite ids | tiles | palettes |
|---|---|---|---|---|---|---|
| $39 | $B6B4 (file 0x1F6C4) | 0 | 9 | 49 | $A0-$AF (16 tiles) | [1, 2, 3] |
| $3A | $B6B7 (file 0x1F6C7) | 21 | 4 | 4D 4E 4D 4E 4D 4E 4D 4E 4D 4E 4D 4E 78 78 7A 7A 79 7B 79 7B 7C 7C | $A0-$E7 (58 tiles) | [1, 2, 3] |
| $3B | $B6D1 (file 0x1F6E1) | 0 | 9 | 7D | $A0-$F5 (16 tiles) | [1, 2, 3] |
| $3C | $B6D4 (file 0x1F6E4) | 4 | 9 | 7E 7F 80 80 80 | $85-$FF (28 tiles) | [1, 2, 3] |
| $3D | $B6DB (file 0x1F6EB) | 0 | 9 | 81 | $A0-$F5 (16 tiles) | [1, 2, 3] |
| $3E | $B6DE (file 0x1F6EE) | 4 | 9 | 82 83 84 84 84 | $85-$FF (28 tiles) | [1, 2, 3] |
| $47 | $B717 (file 0x1F727) | 5 | 9 | 49 7C 7C 85 85 85 | $5A-$E7 (37 tiles) | [1, 2, 3] |
| $3F | $B6E5 (file 0x1F6F5) | 0 | 9 | 86 | $8B-$8E (4 tiles) | [2] |
| $40 | $B6E8 (file 0x1F6F8) | 0 | 9 | 87 | $8F-$8F (1 tiles) | [2] |
| $DF (hit spark) | record $995A (file 0x1F96A) | - | 1 | DF | $48 $68 $48 $58 $69 $58 $67 $68 $67 | [1] |

Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON `sprite_types` / `projectile_sprite_types`.

### Arena, boss-room CHR and palettes

- Stage bank 0x23; boss room = section 9, 0x30 (section descriptor $B530[9]: bit4 boss door, bit5 horizontal, length nibble 0 = 1 screen); spawn screen 32.
- CHR entry: stage bank $23 $B560+9 (file 0x47579); bank29 $B800/$B860+0x2C (files 0x5383C / 0x5389C); bank29 $BBAF (file 0x53BBF): 8 palette bytes -> $0618-$061F (SP2, SP3), then [bank, tile count, src hi, PPU hi]* $FF.
- Stream (in order):
  - bank 0x00 src $A200, 96 tiles -> PPU $1A00 (sprite tiles $A0-$FF), file 0x2210-0x280F
  - bank 0x02 src $B500, 16 tiles -> PPU $1800 (sprite tiles $80-$8F), file 0x7510-0x760F
  - bank 0x02 src $B600, 16 tiles -> PPU $1500 (sprite tiles $50-$5F), file 0x7610-0x770F
- Sprite pages at the fight (PPU page: file offset of its 16 tiles):

| tiles | PPU | file | loaded by |
|---|---|---|---|
| $00-$0F | $1000 | 0x10 | stage visual set 3 |
| $10-$1F | $1100 | 0x110 | stage visual set 3 |
| $20-$2F | $1200 | 0x210 | stage visual set 3 |
| $30-$3F | $1300 | 0x310 | stage visual set 3 |
| $40-$4F | $1400 | 0x410 | stage visual set 3 |
| $50-$5F | $1500 | 0x7610 | bank29 entry $2C (section 9) |
| $60-$6F | $1600 | 0x610 | stage visual set 3 |
| $70-$7F | $1700 | 0x710 | stage visual set 3 |
| $80-$8F | $1800 | 0x7510 | bank29 entry $2C (section 9) |
| $90-$9F | $1900 | 0x9310 | stage visual set 3 |
| $A0-$AF | $1A00 | 0x2210 | bank29 entry $2C (section 9) |
| $B0-$BF | $1B00 | 0x2310 | bank29 entry $2C (section 9) |
| $C0-$CF | $1C00 | 0x2410 | bank29 entry $2C (section 9) |
| $D0-$DF | $1D00 | 0x2510 | bank29 entry $2C (section 9) |
| $E0-$EF | $1E00 | 0x2610 | bank29 entry $2C (section 9) |
| $F0-$FF | $1F00 | 0x2710 | bank29 entry $2C (section 9) |

- Sprite palettes: SP0 0F 0F 2C 11; SP1 0F 0F 30 37; SP2 0F 0F 20 27; SP3 0F 20 2C 11. SP0/SP1 = fixed $C853 (file 0x7C863), loaded at stage start: SP0 = Mega Man body (colours 2-3 change with the weapon), SP1 = Mega Man face/white, shared by the bosses (palette 1). SP2/SP3 from the boss-room CHR stream. Bosses draw with palettes 1-3.
- boss corridor = section 8, boss room = section 9 (both descriptor $30: boss door, 1 screen); shutter data stage bank $B570-$B589 (see R1).
- Pharaoh Man's room (indoors; the stage's quicksand split is off in section 3 and screens >= $0C, fixed $CF6D-$CF93).
- Room layout / floor: not decoded by R3: the room is screen 32 of stage 3; use R1/R2's stage JSON for the tiles/collision.

### Uncertainties

- Flash Stopper table entry $FF: Pharaoh can be frozen; during the freeze buster damage applies and the 48-frame boss i-frames still run (stun becomes $B0).

## 4. Ring Man (type $75)

### Behaviour

Throws, jumps and runs; no randomness except the run-throw trigger. STAND ($AA6A): if fewer than 2 blades (type $76 in slots 8-$17) are out it throws (sub $11: faces the player, release at phase 2, end at phase 4 -> sub $09), then waits 30 frames; then JUMP: yvel $06.52, sub $0C. Phase 1 of the jump anim lifts y by 8; while rising: gravity probe $0C; when falling at phase 2 it switches to the AIR THROW (sub $0D, PC $AB3D): blade at phase 2, back to sub $0C phase 3 at phase 4 (gravity runs throughout). Landing -> phase 4..5; at phase 5 it faces the player and RUNS (sub $0A, xvel 2.00 from the shell, wall probe $14) for (dist+32)/2 frames. During the run each B press counts; on the random trigger count ((E6-E5-borrow)&3, min 1) with < 2 blades out and the player ahead of it, it run-throws (sub $0B: release at phase 6, back to sub $0A phase 3 at phase 8). Run end or wall: 32-frame pause facing the player (sub $09), then back to STAND.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | $AA6A stand | $11 throw / $09 stand | throw if < 2 blades (phase 2 release, phase 4 end); 30 frames | 1 |
| 1 | $AABB jump | $0C | yvel 6.32, lift 8 at phase 1, gravity probe $0C | 2 (falling) / 3 (landed, phase 5) |
| 2 | $AB3D air throw | $0D | blade at phase 2, phase 4 -> back to $0C phase 3 | 1 |
| 3 | $AB63 run | $0A run / $0B run-throw | 2.00 px/f, (dist+32)/2 frames, wall probe $14; B-press trigger throw | 4 |
| 4 | $AB63 pause | $09 | var1 = 32 frames, facing the player | 0 |

### Routines

- $75: bank38 $AA6A Ring Man (bank38.asm:762-1100)
- $76: type $76, bank38 $AC6C (Ring Boomerang (boss))

### Start (intro shell -> fight)

- Spawn: screen 24, x 216, y 0 (type $B8). Intro anim $48 (held at phase 5), landing probe 0x0C (y +12, x [-11, 0, 11]).
- Morph: type 0x75, sub $09, shape $E3, xvel $02.00 (2.000 px/f), hp 28, PC $AA6A (bank38, from bank3A $8683/$8753).

### Projectiles

- **$76 Ring Boomerang (boss)**: spawned at offset $2B/$2C (x -24/+24, y 0), flags |= 8 (wide range), xvel 6.00 straight in Ring's facing (var5 = dir, var6 = owner slot). Out phase: (|dx|+32)/6 + 1 frames (div8), then hovers 8 frames. Return phase ($ACA6): steer toward the owner with entity_distance_from_y + entity_set_dir_velocity speed set $10 (6 px/f); a new aim is skipped if it would reverse an axis it is already moving on; each leg lasts 2*out frames with an 8-frame hover between legs; deleted when within 20 px ($14) of the owner on both axes. No terrain collision.. Speeds: $06.00. Shape 0x80 (contact True, shootable False), contact box [16, 20], weapon box [10, 10], contact damage 4; weapon damage skull_barrier $FF. Anim $10.

### Key numbers

- jump_yvel: $06.52 (6.320 px/f) (jump)
- run_xvel: $02.00 (from the shell ($A8DE/$A8E6))
- run_frames: (|dx|+32)/2 (var5)
- max_blades: 2 (L_ABEC counts type $76 in slots 8-$17)
- stand_wait: 30 (frames after a ground throw)
- pause: 32 (frames after the run)
- blade_speed: $06.00 (outbound and homing return)

### RNG and player conditions

- RNG: run-throw trigger count = ($E6 - $E5 - borrow) & 3, 0 -> 1
- Player conditions: joy1_press B counted while running; run-throw only if the player is ahead (x compare with its facing)

### Hitboxes per state

| state | byte | contact | shootable | contact box W,H (|dx|<W, |dy|<H) | weapon box | MM6 hitbox [w,h] |
|---|---|---|---|---|---|---|
| normal | 0xE3 | True | True | [18, 36] | [12, 26] | [20, 48] |

Changes: none (shape $E3 throughout). Contact damage 8 (bank3A $8413+$75, file 0x74498).

### Anims (pair $0F; tile ids in the boss room)

| sub | descriptor | last state | frames/state | sprite ids | tiles | palettes |
|---|---|---|---|---|---|---|
| $09 | $B596 (file 0x1F5A6) | 0 | 9 | 15 | $A0-$AC (13 tiles) | [1, 2] |
| $0A | $B599 (file 0x1F5A9) | 3 | 5 | 16 17 18 17 | $A0-$C2 (25 tiles) | [1, 2] |
| $0B | $B59F (file 0x1F5AF) | 8 | 5 | 16 17 18 17 19 1A 1B 1B 1B | $A0-$CE (37 tiles) | [1, 2] |
| $0C | $B5AA (file 0x1F5BA) | 5 | 5 | 17 17 1C 1C 17 17 | $A0-$D8 (21 tiles) | [1, 2] |
| $0D | $B5B2 (file 0x1F5C2) | 6 | 5 | 1D 1D 1E 1F 1F 1F 1F | $A0-$DC (31 tiles) | [1, 2] |
| $11 | $B5D9 (file 0x1F5E9) | 4 | 5 | 2A 2B 2C 2C 2C | $A0-$F5 (30 tiles) | [1, 2] |
| $48 | $B71F (file 0x1F72F) | 5 | 9 | 15 20 20 21 21 21 | $A0-$EC (30 tiles) | [1, 2] |
| $10 | $B5D1 (file 0x1F5E1) | 5 | 3 | 26 26 27 28 28 29 | $FA-$FF (6 tiles) | [1] |
| $DF (hit spark) | record $995A (file 0x1F96A) | - | 1 | DF | $48 $68 $48 $58 $69 $58 $67 $68 $67 | [1] |

Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON `sprite_types` / `projectile_sprite_types`.

### Arena, boss-room CHR and palettes

- Stage bank 0x24; boss room = section 12, 0x30 (section descriptor $B530[12]: bit4 boss door, bit5 horizontal, length nibble 0 = 1 screen); spawn screen 24.
- CHR entry: stage bank $24 $B560+12 (file 0x4957C); bank29 $B800/$B860+0x27 (files 0x53837 / 0x53897); bank29 $BB5A (file 0x53B6A): 8 palette bytes -> $0618-$061F (SP2, SP3), then [bank, tile count, src hi, PPU hi]* $FF.
- Stream (in order):
  - bank 0x00 src $A800, 96 tiles -> PPU $1A00 (sprite tiles $A0-$FF), file 0x2810-0x2E0F
- Sprite pages at the fight (PPU page: file offset of its 16 tiles):

| tiles | PPU | file | loaded by |
|---|---|---|---|
| $00-$0F | $1000 | 0x10 | stage visual set 4 |
| $10-$1F | $1100 | 0x110 | stage visual set 4 |
| $20-$2F | $1200 | 0x210 | stage visual set 4 |
| $30-$3F | $1300 | 0x310 | stage visual set 4 |
| $40-$4F | $1400 | 0x410 | stage visual set 4 |
| $50-$5F | $1500 | 0x510 | stage visual set 4 |
| $60-$6F | $1600 | 0x610 | stage visual set 4 |
| $70-$7F | $1700 | 0x710 | stage visual set 4 |
| $80-$8F | $1800 | 0x810 | stage visual set 4 |
| $90-$9F | $1900 | 0x9310 | stage visual set 4 |
| $A0-$AF | $1A00 | 0x2810 | bank29 entry $27 (section 12) |
| $B0-$BF | $1B00 | 0x2910 | bank29 entry $27 (section 12) |
| $C0-$CF | $1C00 | 0x2A10 | bank29 entry $27 (section 12) |
| $D0-$DF | $1D00 | 0x2B10 | bank29 entry $27 (section 12) |
| $E0-$EF | $1E00 | 0x2C10 | bank29 entry $27 (section 12) |
| $F0-$FF | $1F00 | 0x2D10 | bank29 entry $27 (section 12) |

- Sprite palettes: SP0 0F 0F 2C 11; SP1 0F 0F 30 37; SP2 0F 0F 28 16; SP3 0F 0F 0F 0F. SP0/SP1 = fixed $C853 (file 0x7C863), loaded at stage start: SP0 = Mega Man body (colours 2-3 change with the weapon), SP1 = Mega Man face/white, shared by the bosses (palette 1). SP2/SP3 from the boss-room CHR stream. Bosses draw with palettes 1-3.
- boss corridor = section 11, boss room = section 12 (both descriptor $30: boss door, 1 screen); shutter data stage bank $B570-$B589 (see R1).
- Ring Man's room. Note the room's CHR stream sets SP3 to all black ($0F); Ring's frames use palettes 1-2 only.
- Room layout / floor: not decoded by R3: the room is screen 24 of stage 4; use R1/R2's stage JSON for the tiles/collision.

### Uncertainties

- The air throw spawns a blade even with 2 out (the count only decides the anim phase), so up to 3 blades can exist.
- Blade return leg logic summarised; see bank38 $AC87-$AD27 for the exact axis-lock rule.

## 5. Dust Man (type $79)

### Behaviour

Action cycler: first action index 3 ($AE42[3] = $13, fire). Later: 30-frame idle (sub $12), then L_B71E -> $AE42 sub; PC by sub&3 ($AE5A/$AE5E): $13 FIRE ($AD4D): release at phase $18 a type $7A crusher shot (xvel 4, split timer = |dx|/4), end at phase $1C. $14 HOP ($AD92): phase 1 faces the player, lifts y 8, yvel $07.BD; phase 2 held: gravity probe $0C + wall probe $14 at its xvel ($01.99 initially, $01.80 after the first vacuum); landing -> phase 4 -> idle. $15 VACUUM ($ADD6): shape $A3; after phase 0, sub $1C for 240 frames: faces the player and, unless the player state is >= 4, drags the player toward itself 1 px/f with wall collision (entity_collide_as_player with its dir reversed); with player state >= 4 it ends after 16 frames. End: xvel $01.80, shape $E3, idle.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | $AD28 init | - | action 3 (fire) | 2 |
| 1 | $AD2C chooser | $12 | timer 30; L_B71E -> $AE42 | 2 / 3 / 4 |
| 2 | $AD4D fire | $13 | phase $18 release type $7A; phase $1C end | 1 |
| 3 | $AD92 hop | $14 | yvel 7.74, probes $0C/$14 | 1 |
| 4 | $ADD6 vacuum | $15 -> $1C | shape $A3; 240-frame pull 1 px/f | 1 |

### Routines

- $79: bank38 $AD28 Dust Man (bank38.asm:1100-1340)
- $7A: type $7A, bank38 $AE62 (Dust Crusher shot (boss))
- $7B: type $7B, bank38 $AEB8 (Dust shard)

### Start (intro shell -> fight)

- Spawn: screen 23, x 216, y 0 (type $B8). Intro anim $49 (held at phase 5), landing probe 0x0C (y +12, x [-11, 0, 11]).
- Morph: type 0x79, sub $12, shape $E3, xvel $01.99 (1.598 px/f), hp 28, PC $AD28 (bank38, from bank3A $8683/$8753).

### Projectiles

- **$7A Dust Crusher shot (boss)**: spawned at offset $48/$49 (x -8/+8, y -12) at phase $18, xvel 4.00 in the facing direction (hflip bit cleared each frame); after |dx|/4 frames it deletes itself and spawns four type $7B shards at its position. Speeds: $04.00. Shape 0x80 (contact True, shootable False), contact box [16, 20], weapon box [10, 10], contact damage 4; weapon damage skull_barrier $FF. Anim $17.
- **$7B Dust shard**: xvel = yvel = $02.D4 (2.828 px/f), dirs 0A/06/05/09 with subs 1B/1A/19/18 (one per diagonal); straight lines, no terrain. Speeds: $02.D4 diagonal. Shape 0x8F (contact True, shootable False), contact box [11, 15], weapon box [5, 5], contact damage 4; weapon damage skull_barrier $FF. Anim $18.

### Key numbers

- hop_yvel: $07.BD (7.738 px/f) (hop)
- xvel: ['$01.99 (1.598)', '$01.80 (1.500)'] (shell xvel / after any vacuum)
- vacuum: 240 (frames ($F0))
- pull: $01.00 (player drag speed toward Dust)
- shot: $04.00, split after |dx|/4 frames (type $7A)
- shard: $02.D4 (2.828) on both axes (type $7B x4)
- idle: 30 (frames)

### Tables

- action subs (24), bank38 $AE42 (file 0x70E52): near: 14 15 14 13 15 14 14 14 (hop 5/8, vacuum 2/8, fire 1/8); mid: 13 15 13 14 14 13 13 15 (fire 4/8); far: 14 13 15 14 13 14 15 13
- action PC lo/hi by sub&3, bank38 $AE5A (file 0x70E6A): 0 -> $AD92 hop, 1 -> $ADD6 vacuum, 2 -> $ADD6, 3 -> $AD4D fire
- shard subs / dirs, bank38 $AEB0 (file 0x70EC0): subs 18 19 1A 1B; dirs 09 (up-right) 05 (down-right) 06 (down-left) 0A (up-left); spawned from index 3 down to 0

### RNG and player conditions

- RNG: L_B71E
- Player conditions: player_state >= 4 (Rush Marine, wire, hurt, ...) shortens the vacuum

### Hitboxes per state

| state | byte | contact | shootable | contact box W,H (|dx|<W, |dy|<H) | weapon box | MM6 hitbox [w,h] |
|---|---|---|---|---|---|---|
| normal | 0xE3 | True | True | [18, 36] | [12, 26] | [20, 48] |
| vacuum | 0xA3 | True | False | [18, 36] | [12, 26] | [20, 48] |

Changes: $E3; $A3 (contact, NOT shootable: shots deflect) from the start of the vacuum (sub $15) to its end, then $E3. Contact damage 8 (bank3A $8413+$79, file 0x7449C).

### Anims (pair $0F; tile ids in the boss room)

| sub | descriptor | last state | frames/state | sprite ids | tiles | palettes |
|---|---|---|---|---|---|---|
| $12 | $B5E0 (file 0x1F5F0) | 0 | 9 | 2D | $A0-$B2 (19 tiles) | [1, 2, 3] |
| $13 | $B5E3 (file 0x1F5F3) | 28 | 3 | 2E 2E 2E 2E 2E 2E 2E 2E 2F 2E 2F 2E 30 30 30 30 31 31 31 31 32 32 32 32 2E 2E 2E 2E 2E | $A0-$C8 (30 tiles) | [1, 2, 3] |
| $14 | $B602 (file 0x1F612) | 4 | 5 | 2E 2E 33 2E 2E | $A0-$CE (27 tiles) | [1, 2, 3] |
| $15 | $B609 (file 0x1F619) | 1 | 17 | 34 34 | $A0-$D4 (15 tiles) | [1, 2, 3] |
| $1C | $B61F (file 0x1F62F) | 3 | 5 | 35 36 37 38 | $A0-$EA (31 tiles) | [1, 2, 3] |
| $49 | $B727 (file 0x1F737) | 5 | 9 | 2D 34 34 39 39 39 | $A0-$E1 (36 tiles) | [1, 2, 3] |
| $17 | $B610 (file 0x1F620) | 0 | 9 | 3A | $F6-$F9 (4 tiles) | [2] |
| $18 | $B613 (file 0x1F623) | 0 | 9 | 3B | $FA-$FA (1 tiles) | [2] |
| $19 | $B616 (file 0x1F626) | 0 | 9 | 3C | $FB-$FC (2 tiles) | [2] |
| $1A | $B619 (file 0x1F629) | 0 | 9 | 3D | $FD-$FD (1 tiles) | [2] |
| $1B | $B61C (file 0x1F62C) | 0 | 9 | 3E | $FE-$FF (2 tiles) | [2] |
| $DF (hit spark) | record $995A (file 0x1F96A) | - | 1 | DF | $48 $68 $48 $58 $69 $58 $67 $68 $67 | [1] |

Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON `sprite_types` / `projectile_sprite_types`.

### Arena, boss-room CHR and palettes

- Stage bank 0x25; boss room = section 8, 0x30 (section descriptor $B530[8]: bit4 boss door, bit5 horizontal, length nibble 0 = 1 screen); spawn screen 23.
- CHR entry: stage bank $25 $B560+8 (file 0x4B578); bank29 $B800/$B860+0x29 (files 0x53839 / 0x53899); bank29 $BB78 (file 0x53B88): 8 palette bytes -> $0618-$061F (SP2, SP3), then [bank, tile count, src hi, PPU hi]* $FF.
- Stream (in order):
  - bank 0x00 src $AE00, 32 tiles -> PPU $1A00 (sprite tiles $A0-$BF), file 0x2E10-0x300F
  - bank 0x00 src $B000, 64 tiles -> PPU $1C00 (sprite tiles $C0-$FF), file 0x3010-0x340F
- Sprite pages at the fight (PPU page: file offset of its 16 tiles):

| tiles | PPU | file | loaded by |
|---|---|---|---|
| $00-$0F | $1000 | 0x10 | stage visual set 5 |
| $10-$1F | $1100 | 0x110 | stage visual set 5 |
| $20-$2F | $1200 | 0x210 | stage visual set 5 |
| $30-$3F | $1300 | 0x310 | stage visual set 5 |
| $40-$4F | $1400 | 0x410 | stage visual set 5 |
| $50-$5F | $1500 | 0x510 | stage visual set 5 |
| $60-$6F | $1600 | 0x610 | stage visual set 5 |
| $70-$7F | $1700 | 0x710 | stage visual set 5 |
| $80-$8F | $1800 | 0x810 | stage visual set 5 |
| $90-$9F | $1900 | 0x9310 | stage visual set 5 |
| $A0-$AF | $1A00 | 0x2E10 | bank29 entry $29 (section 8) |
| $B0-$BF | $1B00 | 0x2F10 | bank29 entry $29 (section 8) |
| $C0-$CF | $1C00 | 0x3010 | bank29 entry $29 (section 8) |
| $D0-$DF | $1D00 | 0x3110 | bank29 entry $29 (section 8) |
| $E0-$EF | $1E00 | 0x3210 | bank29 entry $29 (section 8) |
| $F0-$FF | $1F00 | 0x3310 | bank29 entry $29 (section 8) |

- Sprite palettes: SP0 0F 0F 2C 11; SP1 0F 0F 30 37; SP2 0F 0F 20 10; SP3 0F 0F 20 21. SP0/SP1 = fixed $C853 (file 0x7C863), loaded at stage start: SP0 = Mega Man body (colours 2-3 change with the weapon), SP1 = Mega Man face/white, shared by the bosses (palette 1). SP2/SP3 from the boss-room CHR stream. Bosses draw with palettes 1-3.
- boss corridor = section 7, boss room = section 8 (both descriptor $30: boss door, 1 screen); shutter data stage bank $B570-$B589 (see R1).
- Dust Man's room (the stage's crusher/press gimmick is outside the room).
- Room layout / floor: not decoded by R3: the room is screen 23 of stage 5; use R1/R2's stage JSON for the tiles/collision.

### Uncertainties

- none beyond the general ones below

## 6. Dive Man (type $7C)

### Behaviour

Opens with a LUNGE. Chooser ($AEC9, after a 30-frame idle sub $24): face the player; a THROW is chosen when the throw streak (var6) is not 3 and (the lunge streak (ent_angle) is 3 or |dx| >= 80) and fewer than 2 chasers (type $7D) exist; otherwise a lunge. THROW: sub $1D, release one homing missile at phase 2, at phase 4 idle 30 frames (var5 = 1 makes it a single throw). LUNGE: shape $C2, sub $1E (crouch); at phase 6 x += -8/+8 ($AFFC) and DASH (sub $26) at its xvel 4.00 for (|dx|+16)/4 frames with wall probe $0C; timer end or wall -> sub $28 recover (5 frames), then sub $24 idle 30 frames, shape $E4.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | $AEC6 | - | lunge | 3 |
| 1 | $AEC9 chooser | $24 | timer 30; streak/distance/chaser-count rule | 2 / 3 |
| 2 | $AF29 throw | $1D | phase 2 spawn $7D; phase 4 -> idle | 1 |
| 3 | $AF94 lunge | $1E -> $26 -> $28 | shape $C2; phase 6 hop 8 px forward, dash 4.00 for (dx+16)/4 frames, probe $0C | 1 |

### Routines

- $7C: bank38 $AEC6 Dive Man (bank38.asm:1290-1500)
- $7D: type $7D, bank38 $AFFE (Dive Missile (boss))

### Start (intro shell -> fight)

- Spawn: screen 24, x 216, y 0 (type $B8). Intro anim $4A (held at phase 5), landing probe 0x0A (y +16, x [-11, 0, 11]).
- Morph: type 0x7C, sub $24, shape $E4, xvel $04.00 (4.000 px/f), hp 28, PC $AEC6 (bank38, from bank3A $8683/$8753).

### Projectiles

- **$7D Dive Missile (boss)**: spawned at offset $2D/$2E (x -16/+16, y +4) at phase 2 of sub $1D, hp 1 (shootable), angle = dir*4|4 (4 = right, 12 = left), var1 = 255 frames of homing. Every 5 frames: entity_track_player turns the angle one 16th toward the player, the pose sub comes from $B035[angle], entity_set_dir_velocity speed set 0 = 2.00 px/f. After 255 frames it flies straight. Deleted when y_screen != 0.. Speeds: $02.00 along the 16-direction. Shape 0xCE (contact True, shootable True), contact box [12, 16], weapon box [6, 6], contact damage 4; weapon damage buster 1, rush_coil 1, rush_jet 1, rush_marine 1, wire 1, drill_bomb 1, dust_crusher 1, skull_barrier $FF. Anim $1F.

### Key numbers

- dash_xvel: $04.00 (shell xvel ($A8DE/$A8E6))
- dash_frames: (|dx|+16)/4 (var5)
- throw_range: 80 (|dx| >= $50 favours throwing)
- streak: 3 (max same action in a row)
- max_chasers: 2 (type $7D count)
- idle: 30 (frames)
- chaser: 2.00 px/f, re-aim every 5 frames for 255 frames (type $7D)

### Tables

- lunge hop, bank38 $AFFC (file 0x7100C): x -8 (facing left) / +8 (facing right)
- chaser pose by angle (16), bank38 $B035 (file 0x71045): subs 20 23 23 23 1F 22 22 22 21 22 22 22 1F 23 23 23 (angle index 0 = up ... 4 = right ... 8 = down ... 12 = left)

### RNG and player conditions

- RNG: none (streaks and distance)
- Player conditions: |dx| (>= 80 throw)

### Hitboxes per state

| state | byte | contact | shootable | contact box W,H (|dx|<W, |dy|<H) | weapon box | MM6 hitbox [w,h] |
|---|---|---|---|---|---|---|
| normal | 0xE4 | True | True | [18, 28] | [12, 18] | [20, 32] |
| lunge | 0xC2 | True | True | [24, 20] | [18, 10] | [32, 16] |

Changes: $E4; $C2 (contact + shootable, wider 24x20 contact / 18x10 weapon box) from the lunge start to its recovery. Contact damage 8 (bank3A $8413+$7C, file 0x7449F).

### Anims (pair $0F; tile ids in the boss room)

| sub | descriptor | last state | frames/state | sprite ids | tiles | palettes |
|---|---|---|---|---|---|---|
| $1D | $B625 (file 0x1F635) | 4 | 11 | 40 41 41 41 41 | $A0-$FF (29 tiles) | [1, 2, 3] |
| $1E | $B62C (file 0x1F63C) | 6 | 5 | 40 40 42 42 42 43 43 | $A0-$FF (44 tiles) | [1, 2, 3] |
| $24 | $B644 (file 0x1F654) | 0 | 9 | 3F | $A0-$FF (19 tiles) | [1, 2, 3] |
| $26 | $B647 (file 0x1F657) | 3 | 5 | 44 45 46 47 | $6F-$FF (38 tiles) | [1, 2, 3] |
| $28 | $B651 (file 0x1F661) | 1 | 5 | 43 43 | $C9-$FC (16 tiles) | [1, 2] |
| $4A | $B72F (file 0x1F73F) | 5 | 9 | 3F 40 40 90 90 90 | $A0-$FF (40 tiles) | [1, 2, 3] |
| $1F | $B635 (file 0x1F645) | 0 | 9 | 48 | $86-$87 (2 tiles) | [3] |
| $20 | $B638 (file 0x1F648) | 0 | 9 | 4A | $8A-$8B (2 tiles) | [3] |
| $21 | $B63B (file 0x1F64B) | 0 | 9 | 4B | $8A-$8B (2 tiles) | [3] |
| $22 | $B63E (file 0x1F64E) | 0 | 9 | 4C | $8C-$8F (4 tiles) | [3] |
| $23 | $B641 (file 0x1F651) | 0 | 9 | 4F | $8C-$8F (4 tiles) | [3] |
| $DF (hit spark) | record $995A (file 0x1F96A) | - | 1 | DF | $48 $68 $48 $58 $69 $58 $67 $68 $67 | [1] |

Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON `sprite_types` / `projectile_sprite_types`.

### Arena, boss-room CHR and palettes

- Stage bank 0x26; boss room = section 11, 0x30 (section descriptor $B530[11]: bit4 boss door, bit5 horizontal, length nibble 0 = 1 screen); spawn screen 24.
- CHR entry: stage bank $26 $B560+11 (file 0x4D57B); bank29 $B800/$B860+0x2A (files 0x5383A / 0x5389A); bank29 $BB89 (file 0x53B99): 8 palette bytes -> $0618-$061F (SP2, SP3), then [bank, tile count, src hi, PPU hi]* $FF.
- Stream (in order):
  - bank 0x02 src $B200, 16 tiles -> PPU $1800 (sprite tiles $80-$8F), file 0x7210-0x730F
  - bank 0x00 src $B400, 96 tiles -> PPU $1A00 (sprite tiles $A0-$FF), file 0x3410-0x3A0F
- Sprite pages at the fight (PPU page: file offset of its 16 tiles):

| tiles | PPU | file | loaded by |
|---|---|---|---|
| $00-$0F | $1000 | 0x10 | stage visual set 6 |
| $10-$1F | $1100 | 0x110 | stage visual set 6 |
| $20-$2F | $1200 | 0x210 | stage visual set 6 |
| $30-$3F | $1300 | 0x310 | stage visual set 6 |
| $40-$4F | $1400 | 0x410 | stage visual set 6 |
| $50-$5F | $1500 | 0x510 | stage visual set 6 |
| $60-$6F | $1600 | 0x610 | stage visual set 6 |
| $70-$7F | $1700 | 0x710 | stage visual set 6 |
| $80-$8F | $1800 | 0x7210 | bank29 entry $2A (section 11) |
| $90-$9F | $1900 | 0x9310 | stage visual set 6 |
| $A0-$AF | $1A00 | 0x3410 | bank29 entry $2A (section 11) |
| $B0-$BF | $1B00 | 0x3510 | bank29 entry $2A (section 11) |
| $C0-$CF | $1C00 | 0x3610 | bank29 entry $2A (section 11) |
| $D0-$DF | $1D00 | 0x3710 | bank29 entry $2A (section 11) |
| $E0-$EF | $1E00 | 0x3810 | bank29 entry $2A (section 11) |
| $F0-$FF | $1F00 | 0x3910 | bank29 entry $2A (section 11) |

- Sprite palettes: SP0 0F 0F 2C 11; SP1 0F 0F 30 37; SP2 0F 0F 20 1C; SP3 0F 0F 20 16. SP0/SP1 = fixed $C853 (file 0x7C863), loaded at stage start: SP0 = Mega Man body (colours 2-3 change with the weapon), SP1 = Mega Man face/white, shared by the bosses (palette 1). SP2/SP3 from the boss-room CHR stream. Bosses draw with palettes 1-3.
- boss corridor = section 10, boss room = section 11 (both descriptor $30: boss door, 1 screen); shutter data stage bank $B570-$B589 (see R1).
- Dive Man's room (underwater stage; gravity $99 = $15 when underwater for the player; the boss uses entity gravity probes as listed).
- Room layout / floor: not decoded by R3: the room is screen 24 of stage 6; use R1/R2's stage JSON for the tiles/collision.

### Uncertainties

- The second throw branch (var5 == 0) is never taken because the throw set-up stores var5 = 1.
- Whether the boss room is flooded (low gravity for the player) depends on the stage's water level data (R2).

## 7. Skull Man (type $71)

### Behaviour

Reads the controller. WATCH ($A800, sub $02): holding left/right -> CROUCH; pressing B -> LEAP; streaks (ent_angle = leaps, var1 = crouches) force the other response after 3 in a row. CROUCH ($A95C, sub $05): fires a shot at anim phases 2, 5 and 8 (each aimed with entity_distance_calc), at phase $0A back to WATCH. LEAP (sub $06): velocity by range class (|dx| >= 0/32/64/128 -> $AA0C-$AA18); the anim's phase 0 (9 frames) is a crouch, at phase 1 it rises 7 px, faces the player and flies (gravity probe $08, wall probe $14, anim held); landed -> phase 3..4 -> STAND (sub $04). STAND: at phase 5 summons the SKULL BARRIER (type $81, sub $01, shape $94, contact 0) on itself; at phase 8 picks a hold time $AA5C[($E4+$E6+c)&7] and stands facing the player (anim held); 30 frames before the end the barrier is removed; at the end it DASHES (sub $03) at 3.00 px/f for |dx|/4 frames (wall probe $14, flips on walls), then BRAKES (sub $02) 32 frames and returns to WATCH.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | $A800 watch | $02 | L/R held -> 1; B pressed -> 2 (streak rule) | 1 / 2 |
| 1 | $A95C crouch | $05 | type $72 at phases 2, 5, 8; phase $0A -> 0 | 0 |
| 2 | $A800 (sub $06) -> $A874 | $06 / $04 | leap by range class, gravity $08, wall $14; landed -> sub $04 | 3 |
| 3 | $A874 stand (sub $04) | $04 | phase 5 summon barrier; phase 8 hold = $AA5C[r] | 4 |
| 4 | $A8E4 hold/dash | $04 held / $03 dash / $02 brake | hold; at 30 left remove barrier; dash 3.00 for |dx|/4 frames; brake 32 frames | 0 |

### Routines

- $71: bank38 $A800 Skull Man (bank38.asm:494-762)
- $72: type $72, bank38 $AA64 (Skull shot)
- $81: type $81, bank3B $8823 (Skull Barrier (boss aide))

### Start (intro shell -> fight)

- Spawn: screen 26, x 216, y 0 (type $B8). Intro anim $4B (held at phase 5), landing probe 0x08 (y +12, x [-11, 0, 11]).
- Morph: type 0x71, sub $02, shape $F6, xvel $01.80 (1.500 px/f), hp 28, PC $A800 (bank38, from bank3A $8683/$8753).

### Projectiles

- **$72 Skull shot**: spawned at offset $2F/$30 (x -16/+16, y -4); velocity from the 16-dir tables toward the player at release; straight, no terrain. Speeds: 4.00 total (see table). Shape 0x8F (contact True, shootable False), contact box [11, 15], weapon box [5, 5], contact damage 4; weapon damage skull_barrier $FF. Anim $08.
- **$81 Skull Barrier (boss aide)**: spawned on Skull at stand phase 5 (entity_init_pos, sub $01 anim = 8 frames of 2 ticks, palette 3); shape $94 = contact bit but contact damage 0, NOT shootable, weapon box 18x18 -> deflects player shots that would hit Skull; deleted 30 frames before the dash (the code deletes the first sub-$01 entity in slots $17..$08, or slot 7 if none). Speeds: static. Shape 0x94 (contact True, shootable False), contact box [24, 28], weapon box [18, 18], contact damage 0; weapon damage buster 1, rush_coil 1, rush_jet 1, rush_marine 1, rain_flush 1, wire 1, dive_missile 1, ring_boomerang 1, drill_bomb 1, dust_crusher 1, pharaoh_shot 1, skull_barrier 1. Anim $01.

### Key numbers

- leap_class_thresholds: [0, 32, 64, 128] ($AA08, |dx|)
- leap_xvel: ['0', '$01.28 (1.156)', '$01.A1 (1.629)', '$02.87 (2.527)'] (by class)
- leap_yvel: ['$06.52 (6.320)', '$03.7A (3.477)', '$04.E5 (4.895)', '$06.52 (6.320)'] (by class)
- stand_up: 7 (px y lift when the leap starts)
- hold: [64, 255, 160, 32, 255, 112, 48, 90] ($AA5C frames (random))
- barrier_off: 30 (frames before the dash)
- dash: $03.00 for |dx|/4 frames (sub $03)
- brake: 32 (frames)
- streak: 3 (same response in a row)

### Tables

- leap thresholds, bank38 $AA08 (file 0x70A18): 0, 32, 64, 128
- leap velocity, bank38 $AA0C (file 0x70A1C): xsub 00 28 A1 87 | xpx 00 01 01 02 | ysub 52 7A E5 52 | ypx 06 03 04 06
- shot velocity by 16-dir, bank38 $AA1C (file 0x70A2C): x/y: idx 0,4,8,12 = 4.00/0 (horizontal), 3,5,11,13 = 3.82/1.52 (22.5 deg), others = 2.83/2.83 (45 deg); dir = $F796[idx], and when that has no horizontal bit (straight up/down) Skull's facing is used -> horizontal
- hold times, bank38 $AA5C (file 0x70A6C): 64 255 160 32 255 112 48 90

### RNG and player conditions

- RNG: hold time ($E4+$E6+carry)&7, result stored to $E6
- Player conditions: joy1_held & 3 (left/right) -> crouch; joy1_press & $40 (B) -> leap

### Hitboxes per state

| state | byte | contact | shootable | contact box W,H (|dx|<W, |dy|<H) | weapon box | MM6 hitbox [w,h] |
|---|---|---|---|---|---|---|
| normal | 0xF6 | True | True | [17, 23] | [11, 13] | [18, 22] |

Changes: none for the body ($F6 from the shell; the 'harden' writes $F6 again). The SKULL BARRIER aide (type $81, shape $94: not shootable) deflects shots around it while it stands. Contact damage 8 (bank3A $8413+$71, file 0x74494).

### Anims (pair $0F; tile ids in the boss room)

| sub | descriptor | last state | frames/state | sprite ids | tiles | palettes |
|---|---|---|---|---|---|---|
| $02 | $B568 (file 0x1F578) | 0 | 9 | 01 | $A0-$AD (14 tiles) | [1, 2, 3] |
| $03 | $B56B (file 0x1F57B) | 3 | 5 | 02 03 04 03 | $A0-$C5 (28 tiles) | [1, 2, 3] |
| $04 | $B571 (file 0x1F581) | 8 | 9 | 01 09 09 09 09 0A 0A 0A 01 | $A0-$F9 (32 tiles) | [1, 2, 3] |
| $05 | $B57C (file 0x1F58C) | 10 | 11 | 0B 07 08 08 07 08 08 07 08 08 08 | $A0-$FC (27 tiles) | [1, 2, 3] |
| $06 | $B589 (file 0x1F599) | 2 (+2 states reached by code) | 9 | 05 05 06 05 05 | $A0-$E3 (22 tiles) | [1, 2, 3] |
| $4B | $B737 (file 0x1F747) | 5 | 9 | 01 07 07 0B 0B 0B | $A0-$FC (35 tiles) | [1, 2, 3] |
| $08 | $B593 (file 0x1F5A3) | 0 | 9 | 14 | $8A-$8A (1 tiles) | [1] |
| $01 | $B55E (file 0x1F56E) | 7 | 2 | 0C 0D 0E 0F 10 11 12 13 | $FD-$FF (3 tiles) | [3] |
| $DF (hit spark) | record $995A (file 0x1F96A) | - | 1 | DF | $48 $68 $48 $58 $69 $58 $67 $68 $67 | [1] |

Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON `sprite_types` / `projectile_sprite_types`.

### Arena, boss-room CHR and palettes

- Stage bank 0x27; boss room = section 9, 0x30 (section descriptor $B530[9]: bit4 boss door, bit5 horizontal, length nibble 0 = 1 screen); spawn screen 26.
- CHR entry: stage bank $27 $B560+9 (file 0x4F579); bank29 $B800/$B860+0x28 (files 0x53838 / 0x53898); bank29 $BB67 (file 0x53B77): 8 palette bytes -> $0618-$061F (SP2, SP3), then [bank, tile count, src hi, PPU hi]* $FF.
- Stream (in order):
  - bank 0x00 src $8800, 16 tiles -> PPU $1800 (sprite tiles $80-$8F), file 0x810-0x90F
  - bank 0x00 src $BA00, 96 tiles -> PPU $1A00 (sprite tiles $A0-$FF), file 0x3A10-0x400F
- Sprite pages at the fight (PPU page: file offset of its 16 tiles):

| tiles | PPU | file | loaded by |
|---|---|---|---|
| $00-$0F | $1000 | 0x10 | stage visual set 7 |
| $10-$1F | $1100 | 0x110 | stage visual set 7 |
| $20-$2F | $1200 | 0x210 | stage visual set 7 |
| $30-$3F | $1300 | 0x310 | stage visual set 7 |
| $40-$4F | $1400 | 0x410 | stage visual set 7 |
| $50-$5F | $1500 | 0x510 | stage visual set 7 |
| $60-$6F | $1600 | 0x610 | stage visual set 7 |
| $70-$7F | $1700 | 0x710 | stage visual set 7 |
| $80-$8F | $1800 | 0x810 | bank29 entry $28 (section 9) |
| $90-$9F | $1900 | 0x9310 | stage visual set 7 |
| $A0-$AF | $1A00 | 0x3A10 | bank29 entry $28 (section 9) |
| $B0-$BF | $1B00 | 0x3B10 | bank29 entry $28 (section 9) |
| $C0-$CF | $1C00 | 0x3C10 | bank29 entry $28 (section 9) |
| $D0-$DF | $1D00 | 0x3D10 | bank29 entry $28 (section 9) |
| $E0-$EF | $1E00 | 0x3E10 | bank29 entry $28 (section 9) |
| $F0-$FF | $1F00 | 0x3F10 | bank29 entry $28 (section 9) |

- Sprite palettes: SP0 0F 0F 2C 11; SP1 0F 0F 30 37; SP2 0F 0F 20 16; SP3 0F 0F 20 10. SP0/SP1 = fixed $C853 (file 0x7C863), loaded at stage start: SP0 = Mega Man body (colours 2-3 change with the weapon), SP1 = Mega Man face/white, shared by the bosses (palette 1). SP2/SP3 from the boss-room CHR stream. Bosses draw with palettes 1-3.
- boss corridor = section 8, boss room = section 9 (both descriptor $30: boss door, 1 screen); shutter data stage bank $B570-$B589 (see R1).
- Skull Man's room.
- Room layout / floor: not decoded by R3: the room is screen 26 of stage 7; use R1/R2's stage JSON for the tiles/collision.

### Uncertainties

- Type $81 behaviour (bank3B $8823) was not traced; the barrier is treated as static at Skull's position.
- Skull's shape is $F6 for the whole fight; the 'hardens' annotation (STA $F6 before the dash) changes nothing.

## General uncertainties / not found

- Floor y and room tiles of each boss room are not decoded here (R1/R2 own the stage format); the boss screens are listed.
- The boss-room CHR was simulated as: stage visual set, then every section's bank-$29 stream in index order up to the boss room. Pages $1A-$1F (and $18 where streamed) are certain because the boss-room stream itself writes them; page $18 for Ring, Dust (not streamed) is bank $00 $8800 from the stage visual set; checkpoint sets $45/$46 do not touch it.
- Type $81 (Skull Barrier aide / intro figure) and $CC (dirt particle) run bank3B $8823, which was not traced (assumed: animate in place).
- Type $77 (boss defeat: explosion + weapon get) was not documented here (R4 covers the weapon get).
- Unique sprite tiles per fight (body + projectiles, excluding the $DF hit spark): Bright Man 103 (7 below $A0); Toad Man 104 (9 below $A0); Drill Man 112 (16 below $A0); Pharaoh Man 108 (13 below $A0); Ring Man 92 (0 below $A0); Dust Man 85 (0 below $A0); Dive Man 104 (9 below $A0); Skull Man 93 (1 below $A0). Several exceed MM6's 96-tile boss budget; the tiles below $A0 are the room's page $18 and the common pages ($10-$17, e.g. the mine explosion), which a port can share or map to MM6's own.
- The intro shell also serves the Wily boss rush (stage >= 8: boss chosen by teleporter pad $AB -> $A8D4); not covered here.
- Shots are removed off-screen by the engine's generic culling; the exact rule was not traced for each projectile.

