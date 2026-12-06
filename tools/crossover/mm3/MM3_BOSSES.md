# Mega Man 3 Robot Master boss fights (for MM6)

Implementation notes for re-creating MM3's eight Robot Master fights (Needle, Magnet, Gemini, Hard, Top, Snake, Spark, Shadow; not Doc Robot, not Wily) in Mega Man 6's engine. Machine-readable companion: `mm3_bosses.json` (same numbers, plus every boss/projectile sprite frame in the enemy-JSON form, decoded with each boss room's CHR pages). All numbers were read from the ROM and cross-checked with the mm3 disassembly (`/home/david/code/mega-mega-man/mm3/src`); nothing was verified in an emulator.

Stage order (stage index = enemy id - $47): 0 Needle, 1 Magnet, 2 Gemini, 3 Hard, 4 Top, 5 Snake, 6 Spark, 7 Shadow.

## Conventions

- **file_offsets**: every "file"/"tile"/"file_offset" value is a byte offset into Mega Man 3 (USA).nes INCLUDING the 16-byte iNES header. PRG is 32 x 8 KB banks: bank n, CPU addr a -> 0x10 + n*0x2000 + (a & 0x1FFF). Fixed bank ($C000-$FFFF, banks $1E/$1F) -> a + 0x30010. CHR-ROM starts at 0x40010 and is addressed in 1 KB pages: tile t of page p -> 0x40010 + p*0x400 + (t & 0x3F)*16.
- **speeds**: whole.sub hex (sub/256 px) per frame plus decimal px/frame. Boss/projectile y velocity positive = UP for move_vertical_gravity / move_sprite_up (y -= yvel); exceptions are noted (Shadow Blade $C6 and the generic linear mover $43 ADD a signed y velocity, so negative = up there). x velocity is a magnitude applied in the facing direction (ent_facing bit0 = right, bit1 = left; bit2 = down, bit3 = up for 8-way movers).
- **gravity**: process_sprites sets gravity = $00.55 (0.332 px/f^2) every frame. move_vertical_gravity (fixed $F67C): y -= yvel, then yvel -= $00.55, terminal $F9.00 (-7 px/f). On landing it snaps y so the probe touches the tile top, returns C=1 and resets yvel to $FF.AB (reset_gravity). The Y register selects the tile probe (see common.collision_probes).
- **positions**: x = pixel within the screen (0-255); y = pixel 0-239; (x,y) = entity origin (centre). Boss room = one screen, camera locked.
- **timers**: frames at 60 Hz. RNG is the 32-bit LFSR at $E4-$E7, ticked once per frame by the main loop; bosses read it as ($E4 + $E5 or $E6 with leftover carry) & mask.
- **hitbox**: MM3 hitbox byte: bit7 = hurts player on contact, bit6 = shootable, bit5 = reflects shots (tink), low 5 bits = shape. Player contact: |dx| < W and |dy| < H with W/H from tables $FB5B/$FB3B[shape] (H-8 while the player slides). Weapon vs entity: |dx| < w and |dy| < h from $FC23/$FC03[shape]. "hitbox" [w,h] in this file = [2*(W-8), 2*(H-12)], i.e. the MM3 contact range converted to a box that overlaps MM6's 16x24 player box (half 8x12) the same way. Raw ranges are also given.
- **frames**: sprite frames use the enemy-JSON format: one sprite type per MM3 anim id; frames.sequence = one entry per anim_state: {anim_id, anim_state, frame_id (= sprite def id), duration (= ticks+1 frames when free-running), sprites:[{x,y,tile,chr,chr_page,palette,hflip,vflip}]}. x,y = offset of the 8x8 sprite top-left from the origin (OAM y convention, same as the MM2 file); tile = file offset of the 16-byte tile (using this boss room's CHR pages: tiles $00-$3F page 0, $40-$7F page 1, $80-$BF page $EC, $C0-$FF page $ED of the room); chr = MM3 sprite tile number; palette 0-3 indexes room.sprite_palettes. Drawn facing LEFT; facing right (ent_flags bit6): the renderer uses layout+1 and toggles hflip; verified for every def $30-$B8: x' = -x-8. frame_id 0 / end=true = the entity is deleted. Boss-fight anims come from bank $15 (anim ptr lo/hi $8000/$8080, def ptr lo/hi $8100/$8200; def = [count-1 | bit7 alt-offset-bank, layout, (tile,attr)*]; offsets in bank $19 (bit7 clear) or $14 (set) via ptr lo/hi $BE00/$BF00 -> signed (y,x) pairs).
- **weapon_names**: buster, gemini_laser, needle_cannon, hard_knuckle, magnet_missile, top_spin, search_snake, rush_coil, spark_shock, rush_marine, shadow_blade, rush_jet (MM3 weapon ids $00-$0B in that order)
- **entity_arrays**: slot stride $20, slots $10-$1F = enemies/boss: $0300 status (bit7 active, bit6 boss, low nibble = AI state), $0320 routine, $0360 x, $0380 x screen, $03C0 y, $0400/$0420 xvel sub/whole, $0440/$0460 yvel sub/whole, $0480 hitbox, $04A0 facing, $04E0 hp, $0500 timer, $0520 var1, $0540 var2, $0560 var3, $0580 flags (bit6 = sprite faces right), $05A0 anim_state, $05C0 anim_id, $05E0 anim_frame (tick).

## Common boss engine (all eight)

- **boss_slot**: No dedicated boss slot: the Robot Master is an ordinary entity in slots $10-$1F (status bit6 set = boss). AI routine id -> bank by routine>>4: $Cx -> bank 06 ($A000 jump table: $C0 Needle, $C1 Magnet, $C2 Top, $C3 Shadow, $C4 magnet missile, $C5 top, $C6 shadow blade, $C7 Needle headbutt (same code as $C0, own damage row), $C8 Shadow slide (same code as $C3)), $Dx -> bank 07 ($D0 Hard, $D1 hard fist, $D2 Spark, $D4 Snake, $D6 Gemini, $D7 Gemini clone), $Ax -> bank 04 ($AF needle = metal_blade_init), $Bx -> bank 05 ($B8 spark ball, $B9 Gemini laser, $BA search snake), $00-$9F -> bank1C/1D ($40 horizontal linear mover $85C9, $43 signed xy linear mover $9885). Each frame process_sprites runs the routine, then (fake return $8077) check_weapon_hit and check_player_hit for that slot.
- **intro**:
  - **spawn**: The boss is in the stage enemy list (enemy ids $47-$4E = Needle, Magnet, Gemini, Hard, Top, Snake, Spark, Shadow; flags $90; hp 28) and appears at y=0 when its screen loads, facing the player, yvel $FF.AB. Its initial routine is $58+stage (bank1C robot_master_intro).
  - **state0**: init_boss_wait: player state $09 (frozen), boss_hp_display = $80, boss_active = $80 (bank $15 anims), music $0C.
  - **drop**: falls with apply_y_speed (no collision, gravity) until y >= $80, then move_vertical_gravity with the per-boss floor probe (robot_master_intro_gravity_floor = $1E,$1E,$00,$26,$1E,$00,$1E,$1E).
  - **pose**: on the floor the intro anim plays until anim_state == target (Needle 4, Magnet 3, Gemini 5, Hard 6, Top 2, Snake 2, Spark 8, Shadow 3) and is then held (same table as the stage-select sync table $A1C9 in bank03).
  - **hp_fill**: player_boss_wait: boss_hp_display +1 every 4th frame ($95 & 3 == 0, sound $1C) up to 28 -> 112 frames. When full the player is released (state 0) and the boss morphs: status $C0, hp 28, routine = per boss, x velocity and anim = per boss (see each boss init.morph).
- **damage**:
  - **tables**: bank0A $A000 contact damage[routine]; weapon tables $A100 buster, $A200 needle, $A300 magnet, $A400 gemini, $A500 hard, $A600 top, $A700 snake, $A800 spark, $A900 shadow (256 bytes each, indexed by ent_routine). Rush Coil/Marine/Jet ids map to the buster table. No difficulty scaling.
  - **check_weapon_hit**: skipped when (hitbox & $60) == 0. Weapon overlap -> if hitbox bit5: tink (sound $19, shot reversed, yvel -4, hitbox 0, routine $0F). Else damage = table[weapon][routine]; 0 also tinks. Sound $18 on damage.
  - **boss_invulnerability**: if hp & $E0 != 0 the shot is removed but deals nothing. After damage hp |= $E0 (robot master stages); the renderer subtracts $20 from hp every 4th frame ($4F & 3 == 0) -> 28 frames max (7 steps). While hp bit5 is set the body is replaced by def $AF on those frames (hit flash).
  - **gemini_laser_shot**: a Gemini Laser shot that hits removes all 3 of its linked segments.
  - **top_spin**: player anim $A3 touching any entity: tink-flag entities are immune; otherwise ammo -= buster-table value, player recoils (state $0A, 8 f), damage from the Top table.
  - **spark_shock**: Spark Shock damages bosses through the table (it only freezes regular enemies).
  - **hp_display**: boss_hp_display = hp | $80.
- **death**:
  - **trigger**: hp reaches 0 in check_weapon_hit (bank1C)
  - **sequence**: music stop $F2, SFX $17; 16 explosion children overwrite slots $1F..$10 (anim $5B, routine $10 = velocity mover with y + = down, flags $90) at the boss position. Weapons despawned. Hard Man stage also resets scroll_y. Player state $0C (victory): explosion batches, weapon get, teleport (state $0D).
  - **explosion_velocities_xy**: [[0, -3], [2.12, -2.12], [3, 0], [2.12, 2.12], [0, 3], [-2.12, 2.12], [-3, 0], [-2.12, -2.12], [0, -1.5], [1.06, -1.06], [1.5, 0], [1.06, 1.06], [0, 1.5], [-1.06, 1.06], [-1.5, 0], [-1.06, -1.06]]
  - **explosion_velocity_tables**: fixed $D7F1/$D801/$D811/$D821 (x sub/whole, y sub/whole for slots $10-$1F); y positive = down here
- **collision_probes**:
  - **note**: move_vertical_gravity/move_down_collide take a horizontal probe config (falling uses Y, rising uses Y+1); move_right/left_collide a vertical (wall) config. Offsets are from the entity origin. Rest y on a floor = floor_top - probe_y.
  - **floor_ceiling**:
    - **$00**: y+12, x -7/0/+7
    - **$01**: y-12
    - **$12**: y+4, x -3/+3
    - **$13**: y-4
    - **$1E**: y+16, x -15/0/+15
    - **$1F**: y-16
    - **$22**: y+16, x -15/0/+15
    - **$23**: y-26
    - **$26**: y+20, x -16/0/+16
    - **$27**: y-20
  - **walls**:
    - **$00**: x+8, y -11/0/+11
    - **$01**: x-8
    - **$1E**: x+4, y -3/+3
    - **$1F**: x-4
    - **$20**: x+16, y -15/0/+15
    - **$21**: x-16
    - **$22**: x+20, y -20/0/+20
    - **$23**: x-20
    - **$24**: x+16, y -24/0/+24
    - **$25**: x-16
  - **tables**: fixed: horizontal probe start table $EBE2 (46 entries) then count/y/x data; vertical $ECE1 (38 entries).
- **doors**: Boss corridor: stage byte $AA30 = corridor base screen B, boss room = B+2. Door tiles drawn by bank10: $80D3 (labelled "close" in the disassembly but it is the shutter OPENING in front of the player at x=240-255, 4 metatiles bottom-to-top, 4 frames each, sound $1D) and $82B0 (after the 2-screen scroll: shutter CLOSING behind the player at x=8-15, top-to-bottom). The room transition starts when the player x >= $E5. The second screen advance is blocked while slot $1F is active. Labels close/open in bank10 appear swapped.
- **stage_select_intro**: bank03 (stage_transition_entry): blue band y 88-151, the boss sprite is entity slot $10 drawn with the stage-select CHR (hard_stage_chr_bank_table: Needle $25, Magnet $23, Gemini $27, Hard $24, Top $2A, Snake $26, Spark $28, Shadow $29) using the same intro anims ($26,$1F,$32,$2B,$45,$22,$36,$3F) and sync table (4,3,5,6,2,2,8,3); intro sprite palettes SP0 0F 0F 2C 11 / SP1 0F 0F 30 37. Name written 1 tile per 4 frames at PPU $222B (y 136); then 256-frame wait. Boss sprite y/scroll tables in bank03 were not fully decoded.
- **rng**: 32-bit LFSR $E4-$E7 (fixed ppu_utils), one step per frame. Uses: Needle ($E4+$E5)->$E5 &1 throw height, &7 jump; Magnet ($E4+$E5)->$E4 &1; Spark ($E4+$E6)->$E7 &3; Snake ($E4+$E6)&1; Shadow ($E4+$E5)->$E5 &3; Gemini ($E6+$E7)&1.
- **hit_flash_def**: $AF
- **shared_anims**:
  - **$59**: impact/explosion small (B1-B5)
  - **$5A**: dust (Shadow slide)
  - **$5B**: death explosion piece

## Summary table

| Boss | routine | room screen | HP | contact dmg | hitbox (byte) | buster | weakness | immune (tink) |
|---|---|---|---|---|---|---|---|---|
| Needle Man | 0xC0 | 18 | 28 | 4/6 | 32x32 (0xCA) | 1 | gemini_laser 7 | hard_knuckle, spark_shock |
| Magnet Man | 0xC1 | 20 | 28 | 6 | 32x32 (0xCA) | 2 | spark_shock 7 | - |
| Gemini Man | 0xD6 | 29 | 28 | 6/6 | 32x32 (0x8A) | 1 | search_snake 5 | - |
| Hard Man | 0xD0 | 23 | 28 | 6 | 40x40 (0xD0) | 1 | hard_knuckle 4 | needle_cannon, top_spin, search_snake, spark_shock, shadow_blade |
| Top Man | 0xC2 | 21 | 28 | 6 | 32x32 (0xCA) | 2 | hard_knuckle 7 | gemini_laser |
| Snake Man | 0xD4 | 25 | 28 | 6 | 32x32 (0xCA) | 1 | needle_cannon 4 | magnet_missile |
| Spark Man | 0xD2 | 23 | 28 | 4 | 32x32 (0xCA) | 1 | spark_shock 4 | magnet_missile, search_snake |
| Shadow Man | 0xC3 | 22 | 28 | 4/6 | 32x32 (0xCA) | 1 | top_spin 7 | - |

Weapon damage per hit (bank0A tables indexed by the boss routine; 0 = reflected; Rush Coil/Marine/Jet never hit; no difficulty levels in MM3):

| Boss | buster | gemini_laser | needle_cannon | hard_knuckle | magnet_missile | top_spin | search_snake | spark_shock | shadow_blade |
|---|---|---|---|---|---|---|---|---|---|
| Needle Man | 1 | 7 | 4 | 0 | 1 | 1 | 1 | 0 | 2 |
| Needle Man (routine 0xC7) | 1 | 7 | 4 | 0 | 1 | 1 | 1 | 0 | 2 |
| Magnet Man | 2 | 2 | 1 | 2 | 4 | 1 | 1 | 7 | 7 |
| Gemini Man | 1 | 4 | 1 | 2 | 2 | 2 | 5 | 1 | 2 |
| Gemini Man (routine 0xD7) | 1 | 4 | 1 | 2 | 2 | 2 | 5 | 1 | 2 |
| Hard Man | 1 | 1 | 0 | 4 | 4 | 0 | 0 | 0 | 0 |
| Top Man | 2 | 0 | 2 | 7 | 1 | 4 | 1 | 1 | 1 |
| Snake Man | 1 | 1 | 4 | 2 | 0 | 2 | 4 | 1 | 2 |
| Spark Man | 1 | 1 | 2 | 2 | 0 | 1 | 0 | 4 | 4 |
| Shadow Man | 1 | 1 | 1 | 2 | 1 | 7 | 1 | 1 | 4 |
| Shadow Man (routine 0xC8) | 1 | 1 | 1 | 2 | 1 | 7 | 1 | 1 | 4 |

Tables: bank0A $A000 contact, $A100 buster, $A200 needle, $A300 magnet, $A400 gemini, $A500 hard, $A600 top, $A700 snake, $A800 spark, $A900 shadow; file = 0x14010 + (addr - $A000). Entry = table + routine (e.g. Needle buster = $A1C0, file 0x141D0).

---

## Needle Man (stage 0, routine 0xC0, room screen 18)

### Behaviour

Waits up to 120 frames (or until the player presses B) frozen, then does a random-height jump while throwing needle pairs on the way down, lands, then hops toward the player with a random horizontal speed; after the hop he either throws again or performs a head-spike thrust (larger hitbox, contact 6).

### State machine (status & $0F)

| state | does | next |
|---|---|---|
| 0 | timer=120; setup_throw (random yvel $06.88 or $09.3C); boss bit [needle_man_init, anim $29] | 1 |
| 1 | timer-- ; advance when 0 OR on player B press (joy1_press & B) [needle_man_wait_B, anim $29 frozen at state 0] | 2 |
| 2 | rise/fall with gravity probe $1E (no x move). While falling and var2==0: anim $28; needle at anim_state 1 (x+-21) and 3 (x+-2), y+7; after state 3 -> anim $29, var2=16 (another pair can follow if still airborne). Landing: anim $29 state 2, var2=8, face player, setup_jump [needle_man_throw, anim $29 (state 1 rising) / $28 throwing] | 3 |
| 3 | hop: yvel $06.88, x = random of 8 speeds, wall probes $20/$21, floor probe $1E; landing -> face player, pause 8; then var3 != 0 -> headbutt else state 2 + setup_throw [needle_man_jump_player, anim $29 states 1 (air)/2 (ground)] | 2 or 4 |
| 4 | at anim_state 2: hitbox $D2, routine $C7 (contact 6). At anim_state 4 with anim_frame bit3: routine $C0, anim $29, state 3 + setup_jump, hitbox $CA [needle_man_headbutt, anim $2A] | 3 |

### Projectiles

- **$AF Needle** ($AF (bank04 metal_blade_init/metal_blade_move)): on first frame calc_homing_velocity at speed $04.00 toward the player (x/y components + 8-way facing); then flies straight, no gravity, despawns off-screen. Speed $04.00 (4.000 px/f). Hitbox byte 0x8B -> contact range [12, 16], weapon range [5, 4], MM6 box 8x8. Contact damage 3. Shootable: False.

### Key numbers

- start_wait: 120 - frames frozen before first jump (or B press)
- throw_yvel: $06.88 (6.531 px/f), $09.3C (9.234 px/f) - 50/50 throw-jump height
- hop_yvel: $06.88 (6.531 px/f) - hop toward player
- land_pause: 8 - frames
- inter_throw: 16 - frames between needle pairs while airborne
- needle_speed: $04.00 (4.000 px/f) - aimed once at the player (calc_homing_velocity)
- needle_spawn: x +21 (state1) / +2 (state3) in facing dir, y+7

### Tables

- needle_man_throw_vel at bank06 $A19E (file 0xC1AE): $88 $3C $06 $09 - yvel sub[2], whole[2]
- needle_man_jump_vel_x / states at bank06 $A1C8 (file 0xC1D8): $00 $80 $80 $00 $00 $80 $80 $80 $00 $01 $02 $00 $00 $01 $03 $02 $FF $00 $FF $FF $00 $FF $00 $FF - x sub[8], x whole[8] = 0,1.5,2.5,0,0,1.5,3.5,2.5; next-action flag[8] (FF = headbutt after the hop, 00 = throw)
- needle_man_spawn_x_offsets at bank06 $A246 (file 0xC256): $15 $00 $EB $FF $02 $00 $FE $FF - pose1 +21/-21, pose2 +2/-2 (pixel, screen pairs)

### RNG

setup_throw: ($E4 + $E5) -> $E5, &1. setup_jump: ($E4 + $E5) -> $E5, &7 (5 of 8 entries lead to a headbutt).

### Player conditions

B press during the opening wait starts the fight early.

### Hitbox / shield

- normal 0xCA: shape 0xA, contact range [24, 28], weapon range [19, 18], MM6 box 32x32, flags {'contact': True, 'shootable': True, 'reflects_shots': False}
- headbutt 0xD2: shape 0x12, contact range [64, 28], weapon range [19, 18], MM6 box 112x32, flags {'contact': True, 'shootable': True, 'reflects_shots': False}
- changes: $CA normal; $D2 + routine $C7 during the headbutt extension (anim_state 2-4).
- invulnerability: hp |= $E0 after any damage; the renderer subtracts $20 every 4th frame ($4F&3==0) -> 7 steps, 25-28 frames; shots that touch it meanwhile are despawned with no damage and no reflect

### Anim usage

- $26: intro (held at state 4) - 5 states x 9 f, defs 5B,5C,5B,38,39 (seq $83AB, file 0x2A3BB)
- $29: stand/jump: state 0 stand, 1 airborne, 2 landed - 3 states x 9 f, defs 5B,3D,5B (seq $83BB, file 0x2A3CB)
- $28: needle throw (defs 3D,3B,3D,3C) - 4 states x 5 f, defs 3D,3B,3D,3C (seq $83B5, file 0x2A3C5)
- $2A: headbutt - 5 states x 9 f, defs 5B,5C,5D,5C,5B (seq $83C0, file 0x2A3D0)
- $27: needle projectile - 1 states x 9 f, defs 3A (seq $83B2, file 0x2A3C2)

### Arena

- doors: corridor base screen 16, boss room = 18; door rows $2A,$36, door rect y 96-159
- layout: y 224 (tile top); walls x 0-15 and 240-255; ceiling solid to y 31
- mechanics: plain room, no hazards
- fight start: spawned at screen 18 x=192 y=0 (enemy id 0x47), intro anim 0x26 held at anim_state 4, floor probe 0x1E; morph -> routine 0xC0, xvel $01.B3 (1.699 px/f), anim 0x29

### Uncertainties

- metal_blade_move despawn condition not re-read (assumed off-screen).

### Needle Man: ROM-derived data (also in mm3_bosses.json)

- Room: stage bank 0x0, screen 18, room 7, CHR/palette param 0x25 (bank01 $A200+param*2 (file 0x225A); bank01 $A030+param*8 (file 0x2168)).
- Sprite CHR pages: $00-$3F page 0 @ 0x40010; $40-$7F page 1 @ 0x40410; $80-$BF page 42 @ 0x4A810; $C0-$FF page 43 @ 0x4AC10.
- Sprite palettes (NES colours): [[15, 15, 44, 17], [15, 15, 48, 55], [15, 15, 48, 21], [15, 15, 60, 17]]. SP0/SP1 are the player palettes (SP0 = buster colours shown; colours 1-3 of SP0 change with the selected weapon via $0611-$0613); SP2/SP3 from the room param. Boss bodies use palettes 0/1/3 as given per sprite, i.e. part of Mega Man palette 0 changes colour with the equipped weapon in the original.
- Hit flash def $AF: 9 sprites, tiles 9B@0x4a9c0,99@0x4a9a0,9A@0x4a9b0,99@0x4a9a0,97@0x4a980,9A@0x4a9b0,97@0x4a980,98@0x4a990,98@0x4a990.
- Contact damage: routine 0xC0 = 4 (0x140D0); routine 0xC7 = 6 (0x140D7)

---

## Magnet Man (stage 1, routine 0xC1, room screen 20)

### Behaviour

Three hops alternating direction (left/right toggles every cycle), then a 50/50 choice: jump to the ceiling and drop 3 Magnet Missiles that fly horizontally then dive onto the player, or stand and pull the player toward him for up to 240 frames while reflecting all shots.

### State machine (status & $0F)

| state | does | next |
|---|---|---|
| 0 | hop 3x: move by var3 (0 = left, 1 = right) at the xvel set at the previous landing, gravity probe $22; on each landing anim $1F, pause 4, set next hop from table; after 3rd landing yvel $09.3C | 1 |
| 1 | RNG ($E4+$E5)->$E4 &1: 0 -> state 2; 1 -> state 4 with var2=240, anim $1E, face player | 2/4 |
| 2 | rise with gravity (probe $23) from yvel 9.23 until the ceiling flag; then anim $21, timer 6: every 6 frames when anim_state == 1 face player and spawn a missile (sound magnet fire). After 3: var2=30, anim $20, yvel $06.80 | 3 |
| 3 | hang 30 frames at the ceiling, then move_down_collide (probe $1E) at constant 6.5 px/f; landing: anim $1F, reset gravity, var3 ^= 1, state 0 | 0 |
| 4 | pull: if |dx player| < 24 end. Writes $36 = push direction toward Magnet (1 right, 2 left), $37=0, $38=1 -> player is dragged 1 px/f; anim loops states 5-6; hitbox $AA (contact + reflect, NOT shootable). var2-- ; end -> state 3 (already on floor), hitbox $CA | 3 |

### Projectiles

- **$C4 Magnet Missile** ($C4 (bank06 magnet_missile_ai)): flies horizontally at 4 px/f in its facing direction; when |dx player| < 6 switches to anim $51 and moves straight down (move_down_collide probe $12) at its yvel 4 px/f; on floor -> impact anim $59 and stops. Speed $04.00 (4.000 px/f). Hitbox byte 0x80 -> contact range [15, 19], weapon range [11, 10], MM6 box 14x14. Contact damage 3. Shootable: False.

### Key numbers

- hop_vel: y $04.9E (4.617 px/f), $06.88 (6.531 px/f), $06.88 (6.531 px/f); x $01.B3 (1.699 px/f), $02.00 (2.000 px/f), $02.00 (2.000 px/f) - bounce table; set at each landing for the NEXT hop (the very first hop after the intro uses morph xvel 0 and the rest yvel, i.e. it just lands)
- high_jump: $09.3C (9.234 px/f) - to the ceiling
- fire_interval: 6 - frames
- missiles: 3 - per attack
- ceiling_hang: 30 - frames
- drop_speed: $06.80 (6.500 px/f) - constant fall
- pull_time: 240 - frames max
- pull_speed: 1 px/f - player drag
- pull_end_range: 24 - px

### Tables

- magnet_man_bounce tables at bank06 $A419 (file 0xC429): $9E $88 $88 $04 $06 $06 $B3 $00 $00 $01 $02 $02 - yvel sub[3], yvel[3], xvel sub[3], xvel[3]
- magnet_missile_spawn_x_offset_table at bank06 $A470 (file 0xC480): -20 +20 - x -20 (left) / +20 (right)

### RNG

state 1: ($E4 + $E5 + C) -> $E4, &1.

### Player conditions

pull uses the conveyor/push variables $36-$38 (player pushed 1 px/f).

### Hitbox / shield

- normal 0xCA: shape 0xA, contact range [24, 28], weapon range [19, 18], MM6 box 32x32, flags {'contact': True, 'shootable': True, 'reflects_shots': False}
- magnet_pull 0xAA: shape 0xA, contact range [24, 28], weapon range [19, 18], MM6 box 32x32, flags {'contact': True, 'shootable': False, 'reflects_shots': True}
- changes: $CA normally; $AA during the pull (shots reflect, contact still hurts).
- invulnerability: hp |= $E0 after any damage; the renderer subtracts $20 every 4th frame ($4F&3==0) -> 7 steps, 25-28 frames; shots that touch it meanwhile are despawned with no damage and no reflect

### Anim usage

- $1F: intro and landing crouch - 4 states x 9 f, defs 3F,40,43,3E (seq $8389, file 0x2A399)
- $20: airborne - 1 states x 9 f, defs 44 (seq $838F, file 0x2A39F)
- $21: firing at ceiling - 2 states x 9 f, defs 45,46 (seq $8392, file 0x2A3A2)
- $1E: magnet pull (loops anim_state 5-6) - 7 states x 3 f, defs 40,40,40,40,40,41,42 (seq $8380, file 0x2A390)
- $4D: missile flying - 1 states x 9 f, defs 7D (seq $8494, file 0x2A4A4)
- $51: missile diving - 1 states x 9 f, defs 83 (seq $84A2, file 0x2A4B2)

### Arena

- doors: corridor base screen 18, boss room = 20; door rows $00,$00, door rect y 32-95
- layout: floor top y 192; ceiling to y 31; walls x 0-15 / 240-255
- mechanics: plain room; Magnet rises to the ceiling (y 32 ceiling).
- fight start: spawned at screen 20 x=200 y=0 (enemy id 0x48), intro anim 0x1F held at anim_state 3, floor probe 0x1E; morph -> routine 0xC1, xvel $00.00 (0.000 px/f), anim 0x1F

### Uncertainties

- spawn_magnet_missile stores 0 into the BOSS yvel_sub (sta ent_yvel_sub,x) instead of the missile; the missile yvel_sub is left from the previous slot user (fall speed 4.xx).

### Magnet Man: ROM-derived data (also in mm3_bosses.json)

- Room: stage bank 0x1, screen 20, room 11, CHR/palette param 0x23 (bank01 $A200+param*2 (file 0x2256); bank01 $A030+param*8 (file 0x2158)).
- Sprite CHR pages: $00-$3F page 0 @ 0x40010; $40-$7F page 1 @ 0x40410; $80-$BF page 46 @ 0x4B810; $C0-$FF page 40 @ 0x4A010.
- Sprite palettes (NES colours): [[15, 15, 44, 17], [15, 15, 48, 55], [15, 15, 39, 21], [15, 15, 48, 21]]. SP0/SP1 are the player palettes (SP0 = buster colours shown; colours 1-3 of SP0 change with the selected weapon via $0611-$0613); SP2/SP3 from the room param. Boss bodies use palettes 0/1/3 as given per sprite, i.e. part of Mega Man palette 0 changes colour with the equipped weapon in the original.
- Hit flash def $AF: 9 sprites, tiles 9B@0x4b9c0,99@0x4b9a0,9A@0x4b9b0,99@0x4b9a0,97@0x4b980,9A@0x4b9b0,97@0x4b980,98@0x4b990,98@0x4b990.
- Contact damage: routine 0xC1 = 6 (0x140D1)

---

## Gemini Man (stage 2, routine 0xD6, room screen 29)

### Behaviour

Splits into two Gemini Men (original $D6 + clone $D7) that run across the room and shoot a straight pellet whenever the player presses B. They share 28 HP: whichever is hit copies its HP to the other. When HP drops below 15 the one that was hit vanishes and the survivor becomes shootable normally, runs at 1.30 px/f, jumps when the player presses B, and every 180 or 255 frames fires a 3-segment bouncing laser.

### State machine (status & $0F)

| state | does | next |
|---|---|---|
| 0 | yvel $09.3D, anim $33, status -> phase 1; original only (timer==0): spawn clone in a free slot: status $C0 (phase 0), hp 28, hitbox $8A, routine $D7, var1 = linked slot both ways, same x/y/facing, anim $33 at anim_state 1; original timer=1 | 1 |
| 1 | dual: if partner alive, call bank1C $8003 (check_weapon_hit_top_spin_entry) on itself; on damage copy own hp&$1F to partner; if < 15: partner hitbox |= $40, partner timer = $80 (solo flag), own status = 0 (this twin disappears). Movement: anim $35 = run (B press -> face player, anim $34 shoot: at anim_state 1 frame 0 spawn pellet; anim done -> face right, anim $35); otherwise if partner shooting hold; gravity probe $00 then run with wall probes $00/$01; on landing after a jump (anim_state>0, anim_frame 4) anim $35, flip, x = $28; run boundary x >= $D8 -> clamp, flip, anim $33 (jump) | 1 (or 2 for the survivor) |
| 2 | solo: xvel $01.4C, gravity probe $00; on floor: if timer==0 and slot $10 free -> face player, anim $34 and at anim_state 1 spawn 3 laser segments in slots $10-$12; when done face player, timer = random $B4/$FF, anim $35. Else timer--, run, flip on wall; B press -> yvel $05.AB jump (anim $33) | 2 |

### Routines

- **$D7 clone**: phase 0 waits (anim frozen) until the original x < $30, then xvel $03.2D, timer=3, and runs main_gemini_man (same code).

### Projectiles

- **$40 Gemini pellet** ($40 (bank1C $85C9: move in facing direction, no collision)): straight horizontal 4 px/f, spawn x +-13, despawns off-screen. Speed $04.00 (4.000 px/f). Hitbox byte 0x8B -> contact range [12, 16], weapon range [5, 4], MM6 box 8x8. Contact damage 3. Shootable: False.
- **$B9 Gemini Laser (3 segments)** ($B9 (bank05 tornado_diag_main)): 3 entities in slots $10-$12, x aligned to 4 px, speed 3/3, timer 180. Each waits until timer < threshold ($B4,$B2,$B0 read from code bytes at doc_air_tornado_diagonal_anim_threshold+slot -> segments start 0/2/4 frames apart). Moves horizontally (wall probes $1E/$1F) until a wall: reverse x and start moving up (facing bit3); then diagonally 3,3 px/f bouncing off walls (x flip) and floor/ceiling (probes $12/$13, y flip). anim $4B moving down, $4C up. When timer reaches 0 collision is ignored and it flies off-screen.. Speed 3.000 px/f per axis. Hitbox byte 0x8B -> contact range [12, 16], weapon range [5, 4], MM6 box 8x8. Contact damage 6. Shootable: False.

### Key numbers

- run_dual: $03.2D (3.176 px/f) - morph/clone run speed
- run_solo: $01.4C (1.297 px/f)
- jump_dual: $09.3D (9.238 px/f) - initial jump
- jump_solo: $05.AB (5.668 px/f) - on B press
- split_hp: < 15 - twin removal threshold
- x_bounds: right $D8 (216) clamp, left reset to $28 (40) on landing
- laser_timer: 180, 255 - random gap between lasers
- pellet_speed: $04.00 (4.000 px/f) - horizontal

### Tables

- gemini_man_random_timer_table + laser x offsets at bank07 $A96C (file 0xE97C): $B4 $FF $0D $00 $F3 $FF - timer $B4/$FF; projectile x offset +13 / -13

### RNG

solo timer: ($E6 + $E7) & 1.

### Player conditions

B press (joy1_press bit B) makes them shoot (dual) or jump (solo).

### Hitbox / shield

- dual 0x8A: shape 0xA, contact range [24, 28], weapon range [19, 18], MM6 box 32x32, flags {'contact': True, 'shootable': False, 'reflects_shots': False}
- solo 0xCA: shape 0xA, contact range [24, 28], weapon range [19, 18], MM6 box 32x32, flags {'contact': True, 'shootable': True, 'reflects_shots': False}
- changes: both twins $8A (contact only, no shootable bit: hits are processed by the self-call); survivor gets $CA.
- invulnerability: hp |= $E0 after any damage; the renderer subtracts $20 every 4th frame ($4F&3==0) -> 7 steps, 25-28 frames; shots that touch it meanwhile are despawned with no damage and no reflect

### Anim usage

- $32: intro - 6 states x 9 f, defs 70,75,71,72,73,71 (seq $83F7, file 0x2A407)
- $33: jump / run start - 2 states x 5 f, defs 74,71 (seq $83FF, file 0x2A40F)
- $34: shoot - 3 states x 5 f, defs 75,76,77 (seq $8403, file 0x2A413)
- $35: run - 4 states x 5 f, defs 78,79,7A,79 (seq $8408, file 0x2A418)
- $50: pellet - 1 states x 9 f, defs 81 (seq $849F, file 0x2A4AF)
- $4A: laser horizontal - 1 states x 9 f, defs AA (seq $848B, file 0x2A49B)
- $4B: laser moving down - 1 states x 9 f, defs AB (seq $848E, file 0x2A49E)
- $4C: laser moving up - 1 states x 9 f, defs AC (seq $8491, file 0x2A4A1)

### Arena

- doors: corridor base screen 27, boss room = 29; door rows $12, door rect y 128-191
- layout: floor top y 192; ceiling to y 31; walls x 0-15 / 240-255
- mechanics: plain room.
- fight start: spawned at screen 29 x=216 y=0 (enemy id 0x49), intro anim 0x32 held at anim_state 5, floor probe 0x0; morph -> routine 0xD6, xvel $03.2D (3.176 px/f), anim 0x33

### Uncertainties

- which twin survives depends on which was hit last (the hit twin vanishes); not verified in an emulator.
- pellet despawn handled generically (off-screen).

### Gemini Man: ROM-derived data (also in mm3_bosses.json)

- Room: stage bank 0x2, screen 29, room 10, CHR/palette param 0x27 (bank01 $A200+param*2 (file 0x225E); bank01 $A030+param*8 (file 0x2178)).
- Sprite CHR pages: $00-$3F page 0 @ 0x40010; $40-$7F page 1 @ 0x40410; $80-$BF page 50 @ 0x4C810; $C0-$FF page 51 @ 0x4CC10.
- Sprite palettes (NES colours): [[15, 15, 44, 17], [15, 15, 48, 55], [15, 15, 39, 21], [15, 15, 48, 33]]. SP0/SP1 are the player palettes (SP0 = buster colours shown; colours 1-3 of SP0 change with the selected weapon via $0611-$0613); SP2/SP3 from the room param. Boss bodies use palettes 0/1/3 as given per sprite, i.e. part of Mega Man palette 0 changes colour with the equipped weapon in the original.
- Hit flash def $AF: 9 sprites, tiles 9B@0x4c9c0,99@0x4c9a0,9A@0x4c9b0,99@0x4c9a0,97@0x4c980,9A@0x4c9b0,97@0x4c980,98@0x4c990,98@0x4c990.
- Contact damage: routine 0xD6 = 6 (0x140E6); routine 0xD7 = 6 (0x140E7)

---

## Hard Man (stage 3, routine 0xD0, room screen 23)

### Behaviour

Stands facing the player and fires two Hard Knuckles (anim_state 5 and 8 of the 12-state anim), then leaps toward the player with a distance-based speed; when above the player (|dx| < 8) he dives at 5 px/f. Landing stuns the player (state $0F) and shakes the screen for 61 frames, then a small hop releases the player.

### State machine (status & $0F)

| state | does | next |
|---|---|---|
| 0 | timer=var1=var2=0, var3=61, boss bit | 1 |
| 1 | anim $2C; face player every frame (flip sprite); fist at anim_state 5 and 8; at anim_state 11 -> anim $2F, x speed from distance, yvel $08.68, var1=30 | 2 |
| 2 | hold 30 frames (anim $2F state 1); then move x (wall probes $22/$23) and gravity (probe $26); if |dx| < 8: anim $30, yvel $05.00 and from anim_state 3 move_down_collide at 5 px/f (SFX hard stomp); landing either way -> anim $30 state 4, state 3, player state $0F (stunned) unless dead | 3 |
| 3 | shake: var3-- each frame, hitbox $CA, scroll_y +2/-2 alternating, yvel kept $04.9E; when var3 hits 0: move_vertical_gravity (hop of about 32 px, hitbox $D0 while airborne); landing -> player state airborne (released), var2=16 | 4 |
| 4 | cooldown 16 frames (anim $2F); then status $C1, anim $2C, var3 = 61 | 1 |

### Projectiles

- **$D1 Hard Knuckle** ($D1 (bank07 hard_man_fist_main)): init: calc_homing_velocity speed $03.4C toward the player (8-way facing). Flies; despawns if y leaves the screen. When |dx player| < 12 (timer=1) waits 12 frames, then anim $2E (turn) and phase 2: when that anim wraps -> anim $2D, re-aim at the player once and fly straight (no further return). Speed $03.4C (3.297 px/f). Hitbox byte 0x8B -> contact range [12, 16], weapon range [5, 4], MM6 box 8x8. Contact damage 3. Shootable: False.

### Key numbers

- jump_yvel: $08.68 (8.406 px/f)
- air_hold: 30 - frames before moving
- dive_speed: $05.00 (5.000 px/f) - constant down
- dive_trigger: |dx| < 8
- shake: 61 - frames, scroll_y +-2
- shake_hop: $04.9E (4.617 px/f)
- cooldown: 16 - frames
- fist_speed: $03.4C (3.297 px/f) - homing
- fist_spawn: x +4 (right) / -4 (left), y+6

### Tables

- hard_man_jump_xvel tables at bank07 $A219 (file 0xE229): $79 $6A $5B $4C $3D $2E $1F $80 $00 $80 $00 $80 $00 $80 $03 $03 $02 $02 $01 $01 $00 - distance thresholds 121,106,91,76,61,46,31; xvel 3.5,3,2.5,2,1.5,1,0.5 (farther -> faster)
- hard_man_fist offsets at bank07 $A273 (file 0xE283): $04 $00 $FC $FF - x +4/-4

### RNG

none

### Player conditions

landing stuns the player (state $0F) unless dead/already stunned; released (airborne state) after the shake hop.

### Hitbox / shield

- normal 0xD0: shape 0x10, contact range [28, 32], weapon range [23, 22], MM6 box 40x40, flags {'contact': True, 'shootable': True, 'reflects_shots': False}
- landed_shake 0xCA: shape 0xA, contact range [24, 28], weapon range [19, 18], MM6 box 32x32, flags {'contact': True, 'shootable': True, 'reflects_shots': False}
- changes: $D0 normal (shape $10, larger); $CA during the 61-frame shake.
- invulnerability: hp |= $E0 after any damage; the renderer subtracts $20 every 4th frame ($4F&3==0) -> 7 steps, 25-28 frames; shots that touch it meanwhile are despawned with no damage and no reflect

### Anim usage

- $2B: intro - 7 states x 9 f, defs 47,4C,4B,4C,4C,4B,47 (seq $83C7, file 0x2A3D7)
- $2C: stand + fist throws (12 states) - 12 states x 9 f, defs 47,4B,4C,48,48,49,4A,4A,5E,5F,48,4C (seq $83D0, file 0x2A3E0)
- $2F: crouch / jump - 2 states x 9 f, defs 4D,4C (seq $83E4, file 0x2A3F4)
- $30: dive / landed (state 4 held) - 10 states x 9 f, defs 4D,56,57,58,59,5A,58,57,56,4D (seq $83E8, file 0x2A3F8)
- $2D: fist flying - 1 states x 9 f, defs 4E (seq $83DE, file 0x2A3EE)
- $2E: fist turning - 1 states x 9 f, defs 4F (seq $83E1, file 0x2A3F1)

### Arena

- doors: corridor base screen 21, boss room = 23; door rows $06, door rect y 128-191
- layout: floor top y 192; ceiling to y 15; walls x 0-15 / 240-255
- mechanics: screen shake via scroll_y (reset on death).
- fight start: spawned at screen 23 x=200 y=0 (enemy id 0x4A), intro anim 0x2B held at anim_state 6, floor probe 0x26; morph -> routine 0xD0, xvel $01.00 (1.000 px/f), anim 0x2C

### Uncertainties

- the second fist (anim_state 8) and first can be suppressed if no free slot.

### Hard Man: ROM-derived data (also in mm3_bosses.json)

- Room: stage bank 0x3, screen 23, room 12, CHR/palette param 0x24 (bank01 $A200+param*2 (file 0x2258); bank01 $A030+param*8 (file 0x2160)).
- Sprite CHR pages: $00-$3F page 0 @ 0x40010; $40-$7F page 1 @ 0x40410; $80-$BF page 39 @ 0x49C10; $C0-$FF page 41 @ 0x4A410.
- Sprite palettes (NES colours): [[15, 15, 44, 17], [15, 15, 48, 55], [15, 15, 39, 21], [15, 15, 16, 12]]. SP0/SP1 are the player palettes (SP0 = buster colours shown; colours 1-3 of SP0 change with the selected weapon via $0611-$0613); SP2/SP3 from the room param. Boss bodies use palettes 0/1/3 as given per sprite, i.e. part of Mega Man palette 0 changes colour with the equipped weapon in the original.
- Hit flash def $AF: 9 sprites, tiles 9B@0x49dc0,99@0x49da0,9A@0x49db0,99@0x49da0,97@0x49d80,9A@0x49db0,97@0x49d80,98@0x49d90,98@0x49d90.
- Contact damage: routine 0xD0 = 6 (0x140E0)

---

## Top Man (stage 4, routine 0xC2, room screen 21)

### Behaviour

Throws 3 tops that rise diagonally, hover, then each dives at the player; stands, then spins (reflecting shots) and dashes across the room at 4 px/f to the opposite side, turns and repeats.

### State machine (status & $0F)

| state | does | next |
|---|---|---|
| 0 | timer = var1 = 60, boss bit | 1 |
| 1 | hitbox $CA, anim $49: at anim_state 2 (once) spawn 3 tops at y-14 with routine 0 (static); at anim_state 3 when anim_frame bit3 set give every top (spawn_id $10) routine $C5; at anim_state 5 (frame>0) -> anim $44, state 2 | 2 |
| 2 | if tops were spawned: timer-- ; at 0 anim $47 + hitbox $AA (spin). (anim $47 state 2 -> anim $48, var2--.) var1-- ; at 0 -> state 3 with timer = var1 = 120 (first cycle uses 60) | 3 |
| 3 | move by var3 at 4 px/f (move_sprite, no collision) until x >= $D0 (right) or x < $30 (left); then var3 ^= 1, flip facing, anim $49, state 1, var2 = 0 | 1 |

### Projectiles

- **$C5 Top** ($C5 (bank06 top_spin_projectile_ai), routine 0 until released): phase 0: move forward 4 and up 4 px/f each frame for the launch delay; phase 1: hover var1 frames; phase 2: calc_homing_velocity speed $05.33 once, then straight 8-way flight. Speed 4/4 then 5.199. Hitbox byte 0x8B -> contact range [12, 16], weapon range [5, 4], MM6 box 8x8. Contact damage 4. Shootable: False.

### Key numbers

- dash_speed: $04.00 (4.000 px/f) - morph xvel
- stand_time: 60 first, 120 later - frames before spinning
- x_bounds: $30-$D0 (48-208)
- top_launch: 4,4 px/f up and forward for 8/16/24 frames
- top_hover: 50/42/30 frames
- top_dive: $05.33 (5.199 px/f) - homing once

### Tables

- top_spin_launch_delay/orbit tables at bank06 $A625 (file 0xC635): $08 $10 $18 $32 $2A $1E - launch delay [8,16,24], hover [50,42,30]

### RNG

none (deterministic)

### Player conditions

none

### Hitbox / shield

- normal 0xCA: shape 0xA, contact range [24, 28], weapon range [19, 18], MM6 box 32x32, flags {'contact': True, 'shootable': True, 'reflects_shots': False}
- spinning 0xAA: shape 0xA, contact range [24, 28], weapon range [19, 18], MM6 box 32x32, flags {'contact': True, 'shootable': False, 'reflects_shots': True}
- changes: $CA in state 1; $AA (reflect) from the spin start through the dash.
- invulnerability: hp |= $E0 after any damage; the renderer subtracts $20 every 4th frame ($4F&3==0) -> 7 steps, 25-28 frames; shots that touch it meanwhile are despawned with no damage and no reflect

### Anim usage

- $45: intro - 3 states x 9 f, defs 9C,A9,A0 (seq $846A, file 0x2A47A)
- $49: throw tops - 6 states x 9 f, defs A5,A6,A7,A8,A9,A9 (seq $8483, file 0x2A493)
- $44: stand - 1 states x 9 f, defs 9C (seq $8467, file 0x2A477)
- $47: spin start - 4 states x 9 f, defs A0,A0,A0,A9 (seq $8475, file 0x2A485)
- $48: spin - 6 states x 3 f, defs A1,A2,A3,AE,AD,A4 (seq $847B, file 0x2A48B)
- $46: top projectile - 4 states x 3 f, defs 9D,9E,9F,9E (seq $846F, file 0x2A47F)

### Arena

- doors: corridor base screen 19, boss room = 21; door rows $18, door rect y 64-127
- layout: floor top y 192; ceiling to y 31; walls x 0-15 / 240-255
- mechanics: plain room.
- fight start: spawned at screen 21 x=192 y=0 (enemy id 0x4B), intro anim 0x45 held at anim_state 2, floor probe 0x1E; morph -> routine 0xC2, xvel $04.00 (4.000 px/f), anim 0x49

### Uncertainties

- the $48 switch inside state 2 is effectively skipped because var1 and timer expire on the same frame (dash starts with anim $47).

### Top Man: ROM-derived data (also in mm3_bosses.json)

- Room: stage bank 0x4, screen 21, room 12, CHR/palette param 0x2A (bank01 $A200+param*2 (file 0x2264); bank01 $A030+param*8 (file 0x2190)).
- Sprite CHR pages: $00-$3F page 0 @ 0x40010; $40-$7F page 1 @ 0x40410; $80-$BF page 38 @ 0x49810; $C0-$FF page 49 @ 0x4C410.
- Sprite palettes (NES colours): [[15, 15, 44, 17], [15, 15, 48, 55], [15, 15, 39, 21], [15, 15, 48, 38]]. SP0/SP1 are the player palettes (SP0 = buster colours shown; colours 1-3 of SP0 change with the selected weapon via $0611-$0613); SP2/SP3 from the room param. Boss bodies use palettes 0/1/3 as given per sprite, i.e. part of Mega Man palette 0 changes colour with the equipped weapon in the original.
- Hit flash def $AF: 9 sprites, tiles 9B@0x499c0,99@0x499a0,9A@0x499b0,99@0x499a0,97@0x49980,9A@0x499b0,97@0x49980,98@0x49990,98@0x49990.
- Contact damage: routine 0xC2 = 6 (0x140D2)

---

## Snake Man (stage 5, routine 0xD4, room screen 25)

### Behaviour

Walks between waypoints x 128, 40, 128, 216 (direction flips every 2 waypoints). At each waypoint (or on hitting a wall) he jumps: a small forward hop, or (50/50, only if no Search Snake is alive) a high vertical jump that fires Search Snakes while falling.

### State machine (status & $0F)

| state | does | next |
|---|---|---|
| 0 | gravity probe $00; airborne -> anim $23. On ground: landing pose then (after optional pause var2) anim $25 walk with wall probes $00/$01 at 1.30 px/f; wall -> small jump; waypoint passed -> timer=(timer+1)&3, flip every even index, then small jump if a Search Snake exists else RNG | 1 |
| 1 | gravity; anim $23 moves horizontally, anim $24 does not; once yvel < 0 with anim $24: if var1==0 fire Search Snake (anim_state 2, face player, var1=20) else var1--; landing: if $24 pause 26 frames; var1=0; phase 0 | 0 |

### Projectiles

- **$BA Search Snake** ($BA (bank05 $A87D)): falls with gravity from yvel $03.44 (hops up first) until it lands, then crawls at 2 px/f toward the player following floors and walls (climbs walls, crawls along ceilings); destroyed (anim $59) if it hits a ceiling while moving up. Speed 2.000 px/f crawl. Hitbox byte 0xCB -> contact range [12, 16], weapon range [5, 4], MM6 box 8x8. Contact damage 4. Shootable: True. hp is not initialised by the spawn (left over from the slot, usually 0) -> any damaging hit kills it; damage {"buster": 1, "needle_cannon": 1}

### Key numbers

- walk: $01.4C (1.297 px/f) - morph xvel
- small_jump: $05.A8 (5.656 px/f) - anim $23, moves forward
- high_jump: $08.00 (8.000 px/f) - anim $24, vertical
- fire_cooldown: 20 - frames; a 2nd snake can fire if still falling after 20 frames
- land_pause: 26 - frames after a firing jump
- snake_spawn: x +-30 toward player, y-4, yvel $03.44 up

### Tables

- snake_man_waypoint/jump tables at bank07 $A6A4 (file 0xE6B4): $80 $28 $80 $D8 $23 $24 $A8 $00 $05 $08 $1E $00 $E2 $FF - waypoints 128,40,128,216; jump anim $23/$24; yvel $05.A8/$08.00; snake x offset +30/-30

### RNG

($E4 + $E6) & 1 -> 0 small hop, 1 high jump + fire (only when no Search Snake routine $BA exists in slots $11-$1F).

### Player conditions

none

### Hitbox / shield

- normal 0xCA: shape 0xA, contact range [24, 28], weapon range [19, 18], MM6 box 32x32, flags {'contact': True, 'shootable': True, 'reflects_shots': False}
- changes: none
- invulnerability: hp |= $E0 after any damage; the renderer subtracts $20 every 4th frame ($4F&3==0) -> 7 steps, 25-28 frames; shots that touch it meanwhile are despawned with no damage and no reflect

### Anim usage

- $22: intro - 3 states x 9 f, defs 50,52,51 (seq $8396, file 0x2A3A6)
- $25: walk - 4 states x 5 f, defs 37,7B,7C,7B (seq $83A5, file 0x2A3B5)
- $23: small jump / fall / landing - 3 states x 5 f, defs 53,54,52 (seq $839B, file 0x2A3AB)
- $24: high jump fire - 3 states x 9 f, defs 53,54,36 (seq $83A0, file 0x2A3B0)
- $52: snake falling/initial - 2 states x 9 f, defs 85,86 (seq $84A5, file 0x2A4B5)
- $53: snake crawl - 2 states x 9 f, defs 87,88 (seq $84A9, file 0x2A4B9)
- $54: snake crawl alt - 2 states x 9 f, defs 89,8A (seq $84AD, file 0x2A4BD)

### Arena

- doors: corridor base screen 23, boss room = 25; door rows $1E, door rect y 128-191
- layout: floor top y 192 except two pits x 80-111 and 144-175 (pit floor y 208) and a central block x 112-143 with top y 160
- mechanics: two pits x 80-111 and 144-175 (floor y 208) flanking a raised centre block x 112-143 (top y 160).
- fight start: spawned at screen 25 x=208 y=0 (enemy id 0x4C), intro anim 0x22 held at anim_state 2, floor probe 0x0; morph -> routine 0xD4, xvel $01.4C (1.297 px/f), anim 0x22

### Uncertainties

- Search Snake crawl details summarised from bank05 code, not traced frame by frame.
- two snakes per high jump is inferred from the 20-frame cooldown vs ~24-frame fall.

### Snake Man: ROM-derived data (also in mm3_bosses.json)

- Room: stage bank 0x5, screen 25, room 13, CHR/palette param 0x26 (bank01 $A200+param*2 (file 0x225C); bank01 $A030+param*8 (file 0x2170)).
- Sprite CHR pages: $00-$3F page 0 @ 0x40010; $40-$7F page 1 @ 0x40410; $80-$BF page 44 @ 0x4B010; $C0-$FF page 45 @ 0x4B410.
- Sprite palettes (NES colours): [[15, 15, 44, 17], [15, 15, 48, 55], [15, 15, 39, 21], [15, 15, 48, 41]]. SP0/SP1 are the player palettes (SP0 = buster colours shown; colours 1-3 of SP0 change with the selected weapon via $0611-$0613); SP2/SP3 from the room param. Boss bodies use palettes 0/1/3 as given per sprite, i.e. part of Mega Man palette 0 changes colour with the equipped weapon in the original.
- Hit flash def $AF: 9 sprites, tiles 9B@0x4b1c0,99@0x4b1a0,9A@0x4b1b0,99@0x4b1a0,97@0x4b180,9A@0x4b1b0,97@0x4b180,98@0x4b190,98@0x4b190.
- Contact damage: routine 0xD4 = 6 (0x140E4)

---

## Spark Man (stage 6, routine 0xD2, room screen 23)

### Behaviour

Hops between 8 fixed x positions (snapping x on landing), 1-4 hops at a time, then shoots 8 small sparks in all directions and a large spark ball aimed at the player, then waits 100 frames.

### State machine (status & $0F)

| state | does | next |
|---|---|---|
| 0 | cooldown timer (100) -> face player, anim frozen; when it ends anim_state-- . On ground with anim_state 0: anim $37, yvel $06.88, var2 = 1-4 random hops. Airborne: xvel from waypoint table (var1&3), wall probes $20/$21, gravity probe $1E. Landing: x = waypoint[var1], anim_state++, var1 = (var1+1)&7, flip every 4. After the landing anim (anim_frame 8): var2-- ; 0 -> anim $38, phase 1 else jump again | 1 |
| 1 | face player (sprite only). anim $38: at anim_state 3 frame 0 spawn 8 sparks. When $38 wraps -> anim $39: at anim_state 10 frame 0 spawn spark ball. When $39 wraps -> anim $37, anim_state++, timer 100, phase 0 | 0 |

### Projectiles

- **$43 small spark (x8)** ($43 (bank1C $9885 linear mover: y += signed yvel, x by facing)): straight line, 8 directions at 2 px/f; despawn off-screen. Speed 2.000 / 1.414. Hitbox byte 0x8B -> contact range [12, 16], weapon range [5, 4], MM6 box 8x8. Contact damage 2. Shootable: False.
- **$B8 spark ball** ($B8 (bank05 $A796)): calc_homing_velocity speed $02.00 at spawn; straight 8-way flight; despawn off-screen. Speed $02.00 (2.000 px/f). Hitbox byte 0x8A -> contact range [24, 28], weapon range [19, 18], MM6 box 32x32. Contact damage 4. Shootable: False.

### Key numbers

- jump: $06.88 (6.531 px/f)
- hop_speed: $01.6D (1.426 px/f), $01.05 (1.020 px/f), $01.05 (1.020 px/f), $01.6D (1.426 px/f) - by var1&3
- hops: 1-4
- cooldown: 100 - frames
- spark_speed: 2 px/f (diagonals 1.414)
- ball_speed: $02.00 (2.000 px/f) - aimed once
- ball_spawn: x +-32, y+5
- spark_spawn: y-8

### Tables

- spark_man_waypoint tables at bank07 $A4DF (file 0xE4EF): $A8 $80 $58 $20 $58 $80 $A8 $E0 - waypoint x 168,128,88,32,88,128,168,224
- spark_man_waypoint xvel at bank07 $A4E7 (file 0xE4F7): $6D $05 $05 $6D $01 $01 $01 $01 - xvel sub/whole by var1&3
- spark_man_8way tables at bank07 $A4F3 (file 0xE503): $00 $6A $00 $6A $00 $6A $00 $6A $00 $01 $02 $01 $00 $01 $02 $01 $00 $96 $00 $6A $00 $6A $00 $96 $FE $FE $00 $01 $02 $01 $00 $FE $02 $02 $02 $02 $01 $01 $01 $01 - x sub/whole, y sub/whole (signed, ADDED to y: $FE.00 = up 2), facing (2 = left, 1 = right): idx0 up, 1 up-left, 2 left, 3 down-left, 4 down, 5 down-right, 6 right, 7 up-right

### RNG

($E4 + $E6) -> $E7, &3, +1 hops.

### Player conditions

none

### Hitbox / shield

- normal 0xCA: shape 0xA, contact range [24, 28], weapon range [19, 18], MM6 box 32x32, flags {'contact': True, 'shootable': True, 'reflects_shots': False}
- changes: none
- invulnerability: hp |= $E0 after any damage; the renderer subtracts $20 every 4th frame ($4F&3==0) -> 7 steps, 25-28 frames; shots that touch it meanwhile are despawned with no damage and no reflect

### Anim usage

- $36: intro - 9 states x 5 f, defs 65,60,62,67,63,64,63,64,60 (seq $840E, file 0x2A41E)
- $37: jump/land (state 0 jump, 1 landed) - 2 states x 9 f, defs 61,62 (seq $8419, file 0x2A429)
- $38: small spark throw - 6 states x 9 f, defs 62,63,64,65,65,65 (seq $841D, file 0x2A42D)
- $39: big spark - 14 states x 5 f, defs 63,64,63,64,62,66,67,66,68,69,69,69,69,69 (seq $8425, file 0x2A435)
- $3A: small spark - 2 states x 3 f, defs 6A,6B (seq $8435, file 0x2A445)
- $3C: spark ball - 2 states x 5 f, defs 6E,6F (seq $843D, file 0x2A44D)
- $3B: not set by the boss AI (kept for completeness) - 2 states x 3 f, defs 6C,6D (seq $8439, file 0x2A449)

### Arena

- doors: corridor base screen 21, boss room = 23; door rows $24 (first door), $30 (boss door), door rect y 112-175
- layout: stepped: left floor x 16-175 top y 176; platform x 80-175 top y 160; central pillar x 112-143 top y 128; right floor x 176-239 top y 192
- mechanics: stepped floor: left floor top 176, platform x 80-175 top 160, pillar x 112-143 top 128, right floor top 192. Waypoints land Spark on different heights.
- fight start: spawned at screen 23 x=216 y=0 (enemy id 0x4D), intro anim 0x36 held at anim_state 8, floor probe 0x1E; morph -> routine 0xD2, xvel $01.6D (1.426 px/f), anim 0x36

### Uncertainties

- spark ball homing setup is in bank05 code (spawn sets routine $B8; speed from summary of $A796).

### Spark Man: ROM-derived data (also in mm3_bosses.json)

- Room: stage bank 0x6, screen 23, room 12, CHR/palette param 0x28 (bank01 $A200+param*2 (file 0x2260); bank01 $A030+param*8 (file 0x2180)).
- Sprite CHR pages: $00-$3F page 0 @ 0x40010; $40-$7F page 1 @ 0x40410; $80-$BF page 50 @ 0x4C810; $C0-$FF page 48 @ 0x4C010.
- Sprite palettes (NES colours): [[15, 15, 44, 17], [15, 15, 48, 55], [15, 15, 39, 21], [15, 15, 48, 38]]. SP0/SP1 are the player palettes (SP0 = buster colours shown; colours 1-3 of SP0 change with the selected weapon via $0611-$0613); SP2/SP3 from the room param. Boss bodies use palettes 0/1/3 as given per sprite, i.e. part of Mega Man palette 0 changes colour with the equipped weapon in the original.
- Hit flash def $AF: 9 sprites, tiles 9B@0x4c9c0,99@0x4c9a0,9A@0x4c9b0,99@0x4c9a0,97@0x4c980,9A@0x4c9b0,97@0x4c980,98@0x4c990,98@0x4c990.
- Contact damage: routine 0xD2 = 4 (0x140E2)

---

## Shadow Man (stage 7, routine 0xC3, room screen 22)

### Behaviour

Three random jumps toward the player; the third jump's table entry decides the attack: slide along the floor at 4 px/f (contact 6) or throw 2 Shadow Blades (one diagonal up, one straight).

### State machine (status & $0F)

| state | does | next |
|---|---|---|
| 0 | re-init after every attack: timer/var1/var3 = 0, xvel $00.80 (0.5 px/f jump drift), boss bit | 1 |
| 1 | 3 jumps: move by facing (wall probes $24/$25) with gravity probe $22; landing: anim $40 pause 4, random jump yvel from 4-entry table, var2 from table, face player | 2 |
| 2 | var2 != 0 -> slide (state 4) else throw (state 3, anim $41) | 3/4 |
| 3 | at anim_state 0: face player, spawn 2 blades at y-24, timer 20 (pose held), then advance anim on anim_frame bit3 until anim_state 6 -> state 0 | 0 |
| 4 | slide: anim $3E, routine $C8 (contact 6), hitbox $C3, xvel 4, face player, dust (anim $5A) in slot $10 at his position; ends on a wall or 8 frames after passing the player (|dx| < 8) -> anim $3D, hitbox $CA, routine $C3, state 0 | 0 |

### Projectiles

- **$C6 Shadow Blade** ($C6 (bank06 shadow_blade_ai)): anim $42 at y-24 above Shadow until anim_state 6, then anim $43, y += 14, then each frame y += signed yvel (negative = up) and x moves by facing; despawns when it leaves the screen vertically or horizontally. Speed blade0 (3.18 fwd, 3.18 up); blade1 (4.5 fwd, 0). Hitbox byte 0x80 -> contact range [15, 19], weapon range [11, 10], MM6 box 14x14. Contact damage 4. Shootable: False.

### Key numbers

- jump_yvel: $04.9E (4.617 px/f), $06.88 (6.531 px/f), $08.00 (8.000 px/f), $06.88 (6.531 px/f) - random by RNG &3
- jump_x: $00.80 (0.500 px/f) - x speed while jumping
- slide: $04.00 (4.000 px/f)
- blade0: x 3.180 forward, y -3.180 (up) - velocity $03.2E / $FC.D2
- blade1: x 4.500 forward, y 0 - $04.80
- throw_hold: 20 - frames

### Tables

- shadow_man_jump tables at bank06 $A868 (file 0xC878): $9E $88 $00 $88 $04 $06 $08 $06 $00 $01 $00 $01 - yvel sub[4], whole[4], var2 (1 = slide next)
- shadow_blade velocity at bank06 $A8D8 (file 0xC8E8): $D2 $FC $00 $00 $2E $03 $80 $04 - read at index*2: blade0 ysub $D2 y $FC xsub $2E x $03; blade1 ysub $00 y $00 xsub $80 x $04

### RNG

($E4 + $E5 + C) -> $E5, &3 -> jump table index (yvel + slide/throw choice of the next jump; the 3rd landing's pick decides the attack).

### Player conditions

none

### Hitbox / shield

- normal 0xCA: shape 0xA, contact range [24, 28], weapon range [19, 18], MM6 box 32x32, flags {'contact': True, 'shootable': True, 'reflects_shots': False}
- slide 0xC3: shape 0x3, contact range [20, 20], weapon range [15, 10], MM6 box 24x16, flags {'contact': True, 'shootable': True, 'reflects_shots': False}
- changes: $CA normal; $C3 + routine $C8 while sliding.
- invulnerability: hp |= $E0 after any damage; the renderer subtracts $20 every 4th frame ($4F&3==0) -> 7 steps, 25-28 frames; shots that touch it meanwhile are despawned with no damage and no reflect

### Anim usage

- $3F: intro - 4 states x 9 f, defs 8D,8F,90,91 (seq $8447, file 0x2A457)
- $40: jump/land - 2 states x 9 f, defs 92,8F (seq $844D, file 0x2A45D)
- $41: throw - 7 states x 9 f, defs 93,94,95,95,95,95,95 (seq $8451, file 0x2A461)
- $3E: slide - 1 states x 9 f, defs 8E (seq $8444, file 0x2A454)
- $3D: slide end/stand - 1 states x 9 f, defs 8D (seq $8441, file 0x2A451)
- $42: blade appearing (above head) - 7 states x 4 f, defs 96,97,98,99,9A,9A,9A (seq $845A, file 0x2A46A)
- $43: blade spinning - 2 states x 3 f, defs 9A,9B (seq $8463, file 0x2A473)
- $5A: slide dust

### Arena

- doors: corridor base screen 20, boss room = 22; door rows $0C, door rect y 32-95
- layout: floor top y 192; ceiling to y 31; walls x 0-15 / 240-255
- mechanics: plain room.
- fight start: spawned at screen 22 x=192 y=0 (enemy id 0x4E), intro anim 0x3F held at anim_state 3, floor probe 0x1E; morph -> routine 0xC3, xvel $04.00 (4.000 px/f), anim 0x3F

### Uncertainties

- dust child (anim $5A) is always put in slot $10, overwriting whatever was there.

### Shadow Man: ROM-derived data (also in mm3_bosses.json)

- Room: stage bank 0x7, screen 22, room 8, CHR/palette param 0x29 (bank01 $A200+param*2 (file 0x2262); bank01 $A030+param*8 (file 0x2188)).
- Sprite CHR pages: $00-$3F page 0 @ 0x40010; $40-$7F page 1 @ 0x40410; $80-$BF page 46 @ 0x4B810; $C0-$FF page 47 @ 0x4BC10.
- Sprite palettes (NES colours): [[15, 15, 44, 17], [15, 15, 48, 55], [15, 15, 39, 21], [15, 15, 48, 17]]. SP0/SP1 are the player palettes (SP0 = buster colours shown; colours 1-3 of SP0 change with the selected weapon via $0611-$0613); SP2/SP3 from the room param. Boss bodies use palettes 0/1/3 as given per sprite, i.e. part of Mega Man palette 0 changes colour with the equipped weapon in the original.
- Hit flash def $AF: 9 sprites, tiles 9B@0x4b9c0,99@0x4b9a0,9A@0x4b9b0,99@0x4b9a0,97@0x4b980,9A@0x4b9b0,97@0x4b980,98@0x4b990,98@0x4b990.
- Contact damage: routine 0xC3 = 4 (0x140D3); routine 0xC8 = 6 (0x140D8)

---

## Porting notes (MM3 -> MM6 engine)

- **Gemini twins share HP by copying.** Both twins have hitbox $8A (contact, NOT shootable), so the normal post-AI weapon check skips them; each twin
  calls bank1C $8003 on itself every frame while its partner lives. The twin that takes damage copies (hp & $1F) to the partner (this also clears the
  partner's invulnerability bits). When the copied value is < 15 the twin that was hit sets status 0 (vanishes, no explosion), the partner gets the
  shootable bit ($CA) and timer $80 -> solo mode after its next landing/boundary. In MM6 terms: two boss entities, one HP pool, kill-split at 14.
- **Player input drives two bosses.** Needle Man starts early on a B press (wait otherwise 120 f); Gemini twins shoot on B (dual) and jump on B (solo).
  Use the MM6 "new press" of the fire button.
- **Hit invulnerability absorbs shots.** While hp & $E0 != 0 a hit removes the shot without damage (no reflect). Window = 7 renderer steps on every 4th frame
  (25-28 frames). MM6's own boss invulnerability may differ; keep MM3's if feel matters.
- **Reflect states**: Magnet pull ($AA) and Top's spin/dash ($AA) reflect every weapon but still hurt on contact. Damage 0 entries also reflect.
- **Magnet pull** writes the player push variables $36 (direction toward Magnet), $37/$38 (speed 1.00 px/f) - equivalent to a conveyor push in MM6.
- **Hard Man** stuns the player on landing (player state $0F, frozen even in mid-air), shakes the screen via scroll_y +-2 for 61 frames, and releases the
  player (state airborne) after his post-shake hop. Hard Man's normal hitbox is the larger shape $10 (contact 28x32 -> 40x40 box); during the shake $CA.
- **Spark Man** snaps x to waypoints on every landing; the stepped Spark arena changes his landing heights. Recreate the room's floor heights.
- **Snake Man arena** has two pits; Search Snakes crawl along floors/walls/ceilings (needs MM6 tile probes on 4 sides).
- **Needle Man headbutt** uses shape $12 whose contact half-width is 64 px (|dx| < 64, |dy| < 28): a very wide contact zone for anim_state 2-4 of anim $2A.
  This is what the ROM table says; verify in an emulator before copying literally.
- **Velocity sign:** boss bodies use y -= yvel (positive up) like MM6; Shadow Blade ($C6) and small sparks ($43) add a signed y velocity (negative up).
- **Top Spin** against bosses costs ammo equal to the buster-table value of the target (1 or 2) per touch, recoils the player 8 frames.
- **Spark Shock** damages Robot Masters (4 on Spark/Shadow, 7 on Magnet).
- **Palette 0 trap:** several boss sprites use sprite palette 0/1 (Mega Man's palettes); MM3 changes palette 0 colours with the selected weapon, so the
  boss parts drawn with palette 0 change colour with the player's weapon. Pick fixed colours in MM6.
- **Rush items** use the buster table but Rush is excluded from collision, so they never hit.

## Gaps

- Stage-select boss intro: the boss sprite reuses the intro anims and CHR sets listed in common.stage_select_intro, but the bank03 scroll/sprite-y tables
  were not fully decoded.
- Search Snake ($BA) crawl logic and the spark ball / needle aiming routines (bank04/05) were summarised, not traced frame by frame.
- No emulator verification (timings are from code; +-1 frame depending on AI/animation order).

