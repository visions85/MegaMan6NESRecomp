# Mega Man 5: the eight Robot Master fights (R3)

**Stage order (MM5 stage id = stage bank, `$26`):** 0 Gravity Man, 1 Wave Man, 2 Stone Man, 3 Gyro Man, 4 Star Man, 5 Charge Man, 6 Napalm Man, 7 Crystal Man. The stage-select cursor maps to it through bank17 $8DA4 (02 00 07 05 08 06 01 04 03; centre = Mega Man).

Machine-readable data: `mm5_bosses.json` (same keys as `mm4/mm4_bosses.json`, plus `player_effects`, `room.bg_chr`, `common.spawn_offsets`, `common.speed_sets`, `common.jumps`, `common.mm6_mapping`). Boss intro and stage-select presentation: `MM5_INTRO.md`. Dark Man, Wily, Proto Man and the fortress refights are out of scope. Engine rules shared with the enemies (RNG, probes, damage) are R1's section in `MM5_ENEMIES_0-3.md`; this file repeats only what the bosses use.

Sources: the lsmmega disassembly is partial (the boss banks are raw), so every routine here was disassembled from the ROM in scratch: banks 06/07/08 (the AIs), 0A (intro shell $A2B3, death $A129), 1C (behaviour engine, damage, jump helpers), 17 (stage-select intro), fixed 1E/1F. Nothing was checked in an emulator; the sprite records were rendered from the ROM and look right for all eight.

## Conventions

- **file_offsets**: every file/tile/file_offset is a byte offset into the .nes INCLUDING the 16-byte header (same as the MM4 files). PRG bank n (8 KB), CPU addr a -> 0x10 + n*0x2000 + (a & 0x1FFF). Fixed bank ($C000-$FFFF) = banks $1E/$1F -> 0x3C010 + (a - $C000). CHR-ROM 1 KB bank k, tile t -> 0x40010 + k*0x400 + (t & $3F)*16. Addresses are written BANK:ADDR (hex).
- **chr**: MM5 is CHR-ROM with MMC3 1 KB sprite banks. Sprite tiles $00-$3F = R2 ($EC), $40-$7F = R3 ($ED, weapon graphics), $80-$BF = R4 ($EE), $C0-$FF = R5 ($EF). Each frame the renderer resets $EC/$EE/$EF to $FF; the first record drawn whose first tile lies in a quarter claims that register with the record's byte0; a record whose claim conflicts is not drawn; at the end $EF = $EE + 1 if unclaimed. NMI writes R0-R5 from $EA-$EF. 'tile' = file offset of the 16 bytes; 'chr' = tile id; 'chr_page' = the 1 KB CHR bank the tile is read from in the boss room (MM3 convention). Each boss uses a 2 KB pair: R4 = even bank, R5 = odd.
- **speeds**: whole.sub hex (sub/256) per frame plus decimal. yvel positive = UP. xvel is a magnitude in the facing direction ($0420 dir: 1 right, 2 left, 4 down, 8 up).
- **gravity**: $A1 = $40 subtracted from yvel per frame (0.25 px/f^2), $15 underwater; terminal $F9.00. $AF != 0 = reversed gravity (Gravity Man).
- **positions**: x 0-255 within the screen, y 0-239; entity origin. Sprite x/y = OAM offsets from the origin (drawn facing LEFT; facing right x' = -x-8 and attr ^ $40; flags bit6 = upside down, y' = -y-8 and attr ^ $80).
- **timers**: frames at 60 Hz. An anim phase lasts ticks+1 frames.
- **hitbox**: shape byte: bit7 = contact damage, bit6 = SHOOTABLE (clear = shots deflect), low 6 bits = box index. Contact: |dx| < W ($F0F1) and |dy| < H ($F0B1; -7 while the player slides). Weapon: W - $F145[shot kind], H - $F131[shot kind]. 'hitbox' [w,h] = [2*(W-8), 2*(H-12)] (MM3 file convention).
- **frames**: one sprite type per anim sub: frames.sequence = one entry per anim_state {anim_id, anim_state, frame_id (record id), duration (= ticks+1), record_chr_bank, sprites[{x, y, tile, chr, chr_page, palette, hflip, vflip}]}. frame_id 0 / end = the entity deletes itself.
- **weapon_names**: 0 buster, 1 water_wave, 2 gyro_attack, 3 crystal_eye, 4 napalm_bomb, 5 super_arrow, 6 power_stone, 7 gravity_hold, 8 charge_kick, 9 star_crash, A rush_coil, B rush_jet, C beat
- **entity_arrays**: $0300 type, $0318/$0330/$0348 x sub/px/screen, $0360/$0378/$0390 y, $03A8/$03C0 xvel, $03D8/$03F0 yvel, $0408 shape, $0420 dir, $0438 spawn index, $0450 hp, $0468 t, $0480 v5, $0498 v6, $04B0 angle, $04C8 v1, $04E0 v2, $0528 flags (bit7 on-screen, bit6 vflip, bit5 facing right, bit4 behind BG, bit2 hidden), $0540 anim phase, $0558 sub, $0570 anim tick, $0588/$05A0 behaviour PC, $05B8 stun (24 slots, stride $18 = MM4's layout)

## Engine relationship (MM5 vs MM4 vs MM6)

MM5's object engine is MM4's, not MM6's: the same RAM layout (24 slots, stride $18 at $0300), the same behaviour-PC engine, the same probe format, the same per-weapon damage banks. Many fixed-bank routines are byte-identical to MM4's at different addresses (signature match):

| MM5 fixed | MM4 name | MM5 fixed | MM4 name |
|---|---|---|---|
| E968 | entity_process_y_vel | EA1E | entity_stop_y (vy $FF.00) |
| EA52 | vert_dispatch (collision) | EA86 | vert_dispatch_raw |
| EA98 | set_subtype | EAA4 | spawn at parent (init_pos) |
| EAE9 | init_subtype_y | EC16 | set_facing (face player) |
| EC5B / EC5D | queue music / sound | EC76 / EC94 | y_dist / x_dist |
| ECC2 | 16-direction aim | F207 / F22D | div8 / div16 |
| F470 | set_dir_velocity | FF22 | frame_wait |
| FF43 | bankswitch_apply | E8E6/E90C/E92A/E94A | raw moves |
| C298 | nametable_flush | C2E5 | read_controllers |

Against MM6 (the brief expected MM6 to be MM5's engine; for the boss code it is not):

- **object_ram**: MM5 = MM4 layout (24 slots, stride $18 at $0300). MM6 = 23 slots, stride $17 at $03A0 with coroutines. Different.
- **anim_format**: MM5 and MM6 share the table addresses ($8000/$8100/$8200/$8300 records, $8400/$8500 coords, $8600/$8700 framesets) but MM5 records carry a CHR byte and MM5 framesets are [last|flip, ticks, ids...] while MM6's are [id, duration] pairs. Same layout, different format.
- **physics**: MM5 gravity E968 (y up positive, $A1 = $40) vs MM6 ECA4 (y down positive). Different.
- **hitboxes**: MM5 $F0F1/$F0B1 by shape vs MM6 F7DC/F845 via F726. Different tables.
- **spawn**: MM5 object list 1B:9995 vs MM6 3A:81F0. Different.
- **renderer**: MM5 fixed $DF5E (loop DFC3/E08F) vs MM6 E1DD/E522.
- **intro hp fill**: identical timing (MM5 0A:A375, MM6 3F:EF29): +1 every 4 frames to 28 = 112 frames.
- **boss intro**: MM5 0A:A2B3 (type $B3 shell) vs MM6 3F:F946 + object $93 (31:98AA). Same sequence (freeze player, drop, pose, fill, morph), different code.
- **death**: MM5 type $B4 0A:A129 vs MM6 3F:ED3E. **damage**: MM5 1C:809D vs MM6 31:997D (MM6 flashes 60 frames via $0640; MM5 48 frames via stun).

What carries over directly: the sprite *pixels and coordinates* (records decode to plain (x, y, tile, attr) lists), the hp fill timing, the anim table addresses. The AIs themselves must be reimplemented on MM6's object system (as was done for MM4).

## Common boss engine

- **Boss slot**: $56 = the boss slot (set by the intro shell when the pose ends); $2F bit7 = boss meter on ($80). Boss hp lives in $0450,X (meter shows it).
- **Intro**:
  - spawn: stage object list (stage bank $AA00 screen / $AA80 x / $AB00 y / $AB80 code; spawner 1B:9995) -> code tables 1B:$9AD2 type = $B3, $9A42 flags, $9B62 shape, $9BF2 sub, $9C82 hp, $9D12 speed. Codes $62-$69 (one per boss), at (216, 0) of the boss screen. Codes $91/$93/$96/$98 are Dark Man 1-4's first fights (not refights; corrected 2026-12-17, S5: see `MM5_ENDGAME_BOSSES.md`; skipped here).
  - state0: 0A:A2B3: waits for player state 0 ($30). Gravity's stage ($27 == 0) with $AF == 0: sets $AF = 1 and player flags |= $40 (reversed gravity) and returns. Then waits until the player stands (y >= $A0 or y < $40). If the boss is beaten ($F2B2[stage] & $6E): player state $10 (teleport out). Else: player state $19 (frozen), the shell is made visible (flags &= ~4), music $0A (boss fight) via EC5B, t = stage ($26; on stage $0E t = xscreen & 7).
  - drop: falls with E968 (gravity, no terrain), anim tick cleared every frame (held at phase 0) until y >= $A3B4[t] (176 176 172 176 176 172 176 176), then y snaps to it.
  - pose: the intro anim runs until anim_phase == $A3C0[t] (12 16 9 29 30 12 9 21 = the last phase of each intro anim) and is then held (tick cleared).
  - hp_fill: $56 = slot, $2F = $80 (meter on). Every 4th frame ($9D & 3 == 0) hp +1 with sound $26 until 28: 112 frames from 0. Charge Man only: a type $6D sub $21 puff at y $8C when the pose ends.
  - morph: F2C4 deletes the shell's spawn record, then sub $A3CC[t], type $A3D8[t], shape $A3E4[t], hp 28, player state 0. The PC is re-seeded from the type's initial PC (1C:$88C3/$8993, bank 1C:$86C3).
  - tables (bank 0A): land_y 0x143C4, pose_hold_phase 0x143D0, sub 0x143DC, type 0x143E8, shape 0x143F4, note 12 entries each: 0-7 the Robot Masters, 8-11 Dark Man 1-4's first fights (types $96 $91 $93 $98; not refights, corrected 2026-12-17, S5)
  - mm6: MM6 equivalent: boss intro 3F:F946 with object $93 (31:98AA); MM6's hp fill 3F:EF29 also +1 per 4 frames (112 frames). Same idea, different code and addresses.
- **Damage**:
  - tables: contact: 1C:$85C3+type. Weapon w: bank w $A800+type (w: 0 buster, 1 water_wave, 2 gyro_attack, 3 crystal_eye, 4 napalm_bomb, 5 super_arrow, 6 power_stone, 7 gravity_hold, 8 charge_kick, 9 star_crash, A rush_coil, B rush_jet, C beat).
  - hit_rule: 1C:809D: A = (entry & $7F) | (shape & $40). 0 -> no effect (passes). Weapons 1 and 9 with entry bit7 delete the target (1C:80BF). Not shootable -> deflect (sound $1E; the shot becomes type $46, dir ^3 | up, 4.0/4.0) except weapon 1 (consumed), 7/8 (nothing), 4 (special). Shootable, buster: entry 0 -> deflect, else 1 (3 for a full charge). Other weapons: entry & $7F == 0 -> deflect, else that damage. Sound $2A.
  - boss_invulnerability: 1C:818D: normal enemies stun 8; boss slot with $2F bit7: stun $30 (48 frames). Hits are ignored (shot still used up) while stun & $7F != 0.
  - pierce: the shot is deleted after a hit unless the weapon is 7/8, or it is a full charge and the target's hp before the hit was < 4 (1C:81F3).
  - contact: 1C:82C3: shape bit7, the boss slot not stunned, player state < 6 and the contact box overlaps (EF87): player hp ($B0 & $1F) -= 1C:$85C3[type].
  - mm6: MM6: damage yield 31:997D (60-frame flash $0640, tables 31:9A35/9A3D). Different layout: MM6 has no per-weapon bank tables.
- **Death**: hp 0 -> type = 1C:$87C3[type] = $B4 for all eight (0A:A129): clears $AF and the player's vflip, JSR 1C:84BF, 16 explosion pieces (type $03 sub $19, velocities 1C:$83BC/$83CC/$83DC/$83EC), sound $1D, 255-frame wait, player state $18 (victory), sound $F1. MM6: 3F:ED3E.
- **RNG**: 32-bit state $E4-$E7 advanced once per frame (R1 documents the generator); the bosses mix bytes with ADC/SBC and mask (see each boss). MM6 keeps its RNG at $DF.
- **Collision probes** (vertical $C807[i] -> $C837 + value (file 0x3C817 / 0x3C847); horizontal $C8E2[i] -> $C912 + value (file 0x3C8F2 / 0x3C922)). E7B7 = move vertically with gravity + tile probe (Y when falling, Y+1 rising; carry = landed). EA3F = horizontal move in the facing direction with wall probe Y (Y+1 moving left). Format identical to MM4 (count-1, offset, first point, steps). Reversed gravity ($AF != 0) for X == 0 goes to E872.

| probe | kind | offset | points |
|---|---|---|---|
| 0x13 | vertical, falling (Y) | y +4 | x [0] |
| 0x14 | vertical, rising (Y+1) / ceiling | y -4 | x [0] |
| 0x19 | vertical, falling (Y) | y +20 | x [-11, 0, 11] |
| 0x1A | vertical, rising (Y+1) / ceiling | y -20 | x [-11, 0, 11] |
| 0x1C | vertical, falling (Y) | y +16 | x [0] |
| 0x1D | vertical, rising (Y+1) / ceiling | y -16 | x [0] |
| 0x1A | horizontal, moving right (Y) | x +4 | y [0] |
| 0x1B | horizontal, moving left (Y+1) | x -4 | y [0] |
| 0x1E | horizontal, moving right (Y) | x +12 | y [0] |
| 0x1F | horizontal, moving left (Y+1) | x -12 | y [0] |

- **Spawn offsets** (EAF5 (A = sub, $10 = index): x += $EB62[i] (signed, not mirrored), y += $EBBC[i] (positive = down); files 0x3EB72 / 0x3EBCC): $10 x +0 y +0; $11 x +12 y -12; $12 x -12 y +12; $13 x -16 y +0; $14 x +16 y +0; $15 x -12 y -12; $16 x +12 y +12; $17 x +0 y -16; $18 x +0 y +16; $26 x +4 y +4; $27 x +8 y -4; $38 x -24 y +4; $39 x +24 y +4; $3A x -4 y -32; $3B x +4 y -32; $40 x -24 y +0; $41 x +24 y +0; $42 x -30 y +0; $43 x +30 y +0; $46 x -8 y -8; $47 x +8 y -8; $48 x +16 y -16; $49 x +0 y -16; $4A x -16 y -16; $4B x +0 y -16; $51 x -28 y -6; $52 x +28 y -6
- **Speed sets** (F470: Y = 16-direction index (0 up, 4 right, 8 down, 12 left), A = set; components sub $F49E / px $F4EE): $00 = 0.25, $08 = 2.0, $10 = 4.0, $18 = 1.598, $20 = 1.0, $28 = 3.0, $30 = 5.0, $38 = 0.5, $40 = 2.5, $48 = 8.0 px/f. ECC2 returns the 16-direction index toward the player (table $ED2B)
- **Jump helpers** (bank 1C): 854D/8550: yvel 1C:$857E/$8580[Y] (Y0 $05.AB, Y1 $07.12); xvel by |dx| class (>= $80, >= $50, >= $20, else) from $8582/$858A: Y0 3.50 2.35 1.53 0.B5, Y1 2.A6 1.C4 1.0F 0.90 (hex px.sub). 8592: yvel 1C:$85B7/$85BB[Y] (Y0 $05.AB, Y1 $07.7B, Y2 $04.E6, Y3 $07.12); xvel = |dx| / $85BF[Y] (45, 59, 39, 56) via div16 F22D.
- **Hit flash**: anim pair $14 record $54 (CHR bank $01, tiles $8A-$8E, palette 1). Ordinary enemies blink instead.
- **Renderer / CHR**: fixed $DF5E; anim bank pair = fixed $E33B[type] (bosses and their shots $14/$15; explosions and puffs $12/$13). Per-frame sprite CHR claims as in Conventions; with the buster selected R3 = $06 (weapon graphics, bank01 $85F1[cursor], set at 1E:1407 / R4's notes).

## Summary

| stage | boss | type | AI (bank:PC) | hp | contact | shape | contact box W,H | hitbox | weakness | intro sub / hold | morph sub | boss room (section, screen) | sprite CHR (R4/R5) | BG CHR (R0/R1) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | Gravity Man | $81 | 07:A000 | 28 | 5 | 0xCB | [20, 24] | [24, 24] | star_crash (4) | 0x03 / 12 | 0x01 | 11, 21 | $4C/$4D | 0x80/0x82 |
| 1 | Wave Man | $86 | 07:A45B | 28 | 5 | 0xCB | [20, 24] | [24, 24] | charge_kick (4) | 0x30 / 16 | 0x2A | 14, 67 | $56/$57 | 0x84/0x86 |
| 2 | Stone Man | $69 | 06:A000 | 28 | 6 | 0xC9 | [20, 28] | [24, 32] | napalm_bomb (4) | 0x10 / 9 | 0x08 | 20, 33 | $4E/$4F | 0x88/0x8A |
| 3 | Gyro Man | $6E | 06:A455 | 28 | 5 | 0xC8 | [18, 22] | [20, 20] | gravity_hold (4) | 0x0D / 29 | 0x12 | 15, 27 | $50/$51 | 0x8C/0x8E |
| 4 | Star Man | $8D | 08:A1CE | 28 | 5 | 0xC8 | [18, 22] | [20, 20] | water_wave (4) | 0x3E / 30 | 0x3C | 11, 22 | $5A/$5B | 0x90/0x92 |
| 5 | Charge Man | $6B | 06:A1F8 | 28 | 5 | 0xC0 | [16, 20] | [16, 16] | power_stone (4) | 0x20 / 12 | 0x19 | 8, 28 | $52/$53 | 0x94/0x96 |
| 6 | Napalm Man | $89 | 08:A000 | 28 | 5 | 0xCB | [20, 24] | [24, 24] | crystal_eye (3) | 0x3A / 9 | 0x32 | 14, 28 | $58/$59 | 0x98/0x9A |
| 7 | Crystal Man | $83 | 07:A290 | 28 | 5 | 0xCC | [18, 24] | [20, 24] | gyro_attack (4) | 0x1F / 21 | 0x24 | 17, 28 | $54/$55 | 0x9C/0x9E |

### Weapon damage (bank w $A800 + type)

| boss | P | Water | Gyro | Crystal | Napalm | Arrow | Stone | Gravity | Charge | Star | Coil | Jet | Beat |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Gravity Man ($81) | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 0 | 4 | 1 | 1 | 1 |
| Wave Man ($86) | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 4 | 1 | 1 | 1 | 1 |
| Stone Man ($69) | 1 | 1 | 1 | 1 | 4 | 1 | 1 | 1 | 0 | 1 | 1 | 1 | 1 |
| Gyro Man ($6E) | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 4 | 1 | 1 | 1 | 1 | 1 |
| Star Man ($8D) | 1 | 4 | 1 | 1 | 1 | 1 | 1 | 0 | 1 | 1 | 1 | 1 | 1 |
| Charge Man ($6B) | 1 | 1 | 1 | 1 | 1 | 1 | 4 | 0 | 0 | 1 | 1 | 1 | 1 |
| Napalm Man ($89) | 1 | 1 | 1 | 3 | 1 | 1 | 1 | 0 | 0 | 1 | 1 | 1 | 1 |
| Crystal Man ($83) | 1 | 1 | 4 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 |

Gravity Hold 0 = no effect (weapon 7 never deflects). Charge Kick 0 = no effect (weapon 8 never deflects; Gravity/Stone/Charge/Napalm have the raw value $80 = 0 damage). Weapons 5 and A-C are named after R4's ids (5 Super Arrow, A Rush Coil, B Rush Jet, C Beat); Beat's column is bank $0C's table. Projectile rows are in each boss section.

## 0. Gravity Man (type $81)

### Behaviour

Fixed 12-step script (t = step 0-11, wraps). Per step: dir $A245[t], anim sub $A251[t], xvel $A25D/$A269[t], target x $A275[t]; the handler is chosen by sub>>1 from $A281/$A284 (sub 1 -> $A0FF jump, sub 2 -> $A0D0 run, sub 4 -> $A032 gravity flip). Even steps flip gravity (dir 08 = to the ceiling, 04 = to the floor), odd steps move to the target x: run (sub 2, EA65 raw horizontal move, xvel 2.0) or jump (sub 1). GRAVITY FLIP: Gravity toggles $AF (the global 'gravity reversed' flag) and the PLAYER's flags bit6 (upside down), sound $3F; it then flies with vy +1 (floor -> ceiling: sets its own flags bit6 once y < $70, then E9E1 reverse gravity + E999 raw move + ceiling probe $1D) or vy $FF.00 (ceiling -> floor: clears bit6 once y >= $70, then E7B7 with floor probe $1C). On landing: sub 4 is restarted and the script advances. JUMP (sub 1): 20-frame crouch, then sub $31, vy $04.79 (step 5 from the ceiling: $FB.1A, i.e. 'up' is down), xvel by the step; it lands on floor y $B0 / ceiling y $30 and snaps x to the target; then 20 frames. SHOOTING (between moves, state $A1D0): a v6 cadence $A287 (80, 20, 20 frames) -> sub 5; at anim tick 8 one shot type $82 (shape $87, sub 7, spawn offset $40/$41 = x -24/+24) aimed at the player with ECC2 + F470 speed set $10 (4.0 px/f); at tick $10 -> sub $31 and the next move.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | 07:A000 init / step dispatch | by $A251[t] | load dir/sub/xvel/target for step t; handler by sub>>1 | 1 / 2 / 3 |
| 1 | 07:A032 gravity flip | $04 (then $31 airborne) | toggle $AF and player flags bit6, sound $3F; fly to the other surface (probe $1D ceiling / $1C floor) | 4 (shoot) then next step |
| 2 | 07:A0D0 run | $02 | EA65 raw x move at 2.0 until x == target | 4 |
| 3 | 07:A0FF jump | $01 crouch 20 f, $31 air | vy $04.79 (or $FB.1A on the ceiling), lands at y $B0/$30, x = target | 4 |
| 4 | 07:A1D0 shoot | $05 | cadence $A287; tick 8: shot $82 aimed 4.0; tick $10 -> next step | 0 |

### Routines

- 0x81: 07:A000 (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $07) Gravity Man
- 0x82: type $82, 07:A28A

### Start (intro shell -> fight)

Shell type $B3 at screen 21 (216, 0) (0xB3 (spawn code $65, intro shell 0A:A2B3; t = stage 0)). Drop to y 176, pose anim 0x03 held at phase 12, meter fill 112 frames. Morph: type 0x81, sub 0x01, shape 0xCB, hp 28; AI from 07:A000 (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $07).

### Projectiles

- **$82 Gravity shot** (type $82, 07:A28A): spawned by EAF5 with offset $40/$41 (x -24/+24, y 0) at tick 8 of sub 5; ECC2 16-direction angle to the player, F470 speed set $10 (4.0 px/f); 07:A28A = JMP EA86-style straight raw move, no terrain, removed off-screen. Speeds: 4.0 px/f along the aimed direction. Shape 0x87 (contact box [10, 14], hitbox [4, 4]), contact damage 4, shootable False. Weapon table (nonzero): {'water_wave': '0x80', 'star_crash': '0x80'}. Anim $07.

### Key numbers

- **run_xvel**: $02.00 (2.000 px/f) ($A25D/$A269 steps 1, 3, 9, 11)
- **jump_xvel**: ['$03.10 (3.063, step 5)', '$02.3C (2.234, step 7)'] ($A25D/$A269)
- **jump_yvel**: $04.79 (4.473 px/f); $FB.1A from the ceiling (07:A0FF)
- **floor_y**: 176 ($B0 landing y on the floor)
- **ceiling_y**: 48 ($30 landing y on the ceiling)
- **flip_line**: 112 ($70: Gravity's own sprite flips when it crosses y $70)
- **jump_crouch**: 20 (frames before a jump and after landing)
- **shot_speed**: speed set $10 = 4.0 px/f, 16-direction aim (ECC2) (type $82)
- **shoot_cadence**: [80, 20, 20] ($A287: frames before each shot of a cycle)

### Tables

| name | addr | file | values |
|---|---|---|---|
| step dir (12) | 07:$A245 | 0xE255 | 08 02 04 02 08 01 04 02 08 01 04 01: 08 = flip up, 04 = flip down, 01 right, 02 left |
| step anim sub (12) | 07:$A251 | 0xE261 | 04 02 04 02 04 01 04 01 04 02 04 02 (4 flip, 2 run, 1 jump) |
| step xvel sub/px (12+12) | 07:$A25D | 0xE26D | 0 / 2.00 / 0 / 2.00 / 0 / 3.10 / 0 / 2.3C / 0 / 2.00 / 0 / 2.00 |
| step target x (12) | 07:$A275 | 0xE285 | 208 128 128 48 48 168 168 88 88 128 128 208 |
| handler lo/hi by sub>>1 | 07:$A281 | 0xE291 | $A0FF jump, $A0D0 run, $A032 flip |
| shoot cadence (3) | 07:$A287 | 0xE297 | 80 20 20 frames |

### RNG, player conditions and player effects

- RNG: none: the whole fight is scripted (12 steps); only the shot aim depends on the player
- Player conditions: aims at the player; the gravity flips toggle the PLAYER's gravity ($AF, player flags bit6)
- Player effects: GRAVITY FLIP. Every even script step Gravity Man toggles $AF (0 = normal, 1 = reversed) and the player's flags bit6. With $AF set the player's vertical mover takes fixed E7B7 -> E872 (reversed: gravity pulls up, the player stands on the ceiling, the sprite is drawn vflipped, y' = $F8 - y). The boss-intro shell already reverses it once when the player enters ($AF = 1, player bit6 set) and waits for the player to reach the ceiling (y < $40). Death (type $B4) resets $AF = 0 and clears the player's bit6. Sound $3F gravity_switch per flip.

### Hitboxes per state

none: shape $CB from the intro morph for the whole fight

| state | shape | contact | shootable | contact box W,H | buster box | hitbox |
|---|---|---|---|---|---|---|
| normal | 0xCB | True | True | [20, 24] | [15, 14] | [24, 24] |

Contact damage 5 (1C:$85C3+0x81, file 0x38654). I-frames: 48 frames: 1C:818D sets stun = (stun & $80) | $30 for the boss slot (X == $56) while $2F bit7 (meter on) is set; a hit while stun & $7F is nonzero does no damage but still uses up the shot. Render: on frames with stun bit1 set the body is replaced by the hit-flash record (hit_flash_frame).

### Anims (pair $14/$15; tile ids in the boss room)

| sub | frameset (file) | last phase | frames/phase | record ids by phase | tiles | palettes |
|---|---|---|---|---|---|---|
| $03 | $BC02 (0x2BC12) | 12 | 5 | 07 07 05 06 05 06 07 07 05 06 05 06 01 | 57 tiles, CHR banks $4C/$4D | [1, 2, 3] |
| $01 | $BBF9 (0x2BC09) | 0 | 9 | 01 | 16 tiles, CHR banks $4C | [1, 2, 3] |
| $02 | $BBFC (0x2BC0C) | 3 | 7 | 02 03 02 04 | 42 tiles, CHR banks $4C | [1, 2, 3] |
| $04 | $BC11 (0x2BC21) | 1 | 9 | 05 05 | 16 tiles, CHR banks $4C/$4D | [1, 2, 3] |
| $05 | $BC15 (0x2BC25) | 0 | 17 | 09 | 16 tiles, CHR banks $4C/$4D | [1, 2, 3] |
| $31 | $BD50 (0x2BD60) | 0 | 9 | 08 | 17 tiles, CHR banks $4C/$4D | [1, 2, 3] |
| $07 | $BC18 (0x2BC28) | 0 | 9 | 0A | 1 tiles, CHR banks $4D | [3] |

Hit flash: record $54 (0x2A62F, CHR bank 0x01, tiles $8A-$8E palette 1) replaces the body on stun-bit1 frames. Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON.

### Arena, boss-room CHR and palettes

- Gravity Man's room: floor y $B0 and ceiling y $30 are both standing surfaces; walls at the screen edges (targets 48..208).
- Boss room: stage bank 0x00, section 11 (0x20 (section table $A950[11] of the stage bank; R1 documents the section format)), screen 21. Fight start: the intro shell (type $B3) is spawned from the stage object list on screen 21 (code $65) at (216, 0); see common.intro.
- Section CHR/palette entry 0xB3: stage bank 00 $A968+11 (file 0x983) = $B3+stage; bank00 $809E + (($A968 & $3F) - 1) * 8 = $822E (file 0x23E): [BG palette flag, SP2 colours 1-3, R1 override, SP3 colours 1-3]; shared loader bank00 $8000.
- BG CHR: R0 = 0x80 (0x60010 (2 KB, BG $0000-$07FF)), R1 = 0x82 (0x60810 (2 KB, BG $0800-$0FFF)); stage bank $A980/$A981 (files 0x990/0x991) -> $EA/$EB; the boss-room record's R1 byte is 0 for all eight (no override).
- Sprite CHR: $00-$3F R2 ($EC) = bank $00 (0x40010, claimed per frame by Mega Man's record (bank $00, some poses $01)); $40-$7F R3 ($ED) = bank $06 (0x41810, weapon graphics bank bank01 $85F1[menu cursor] ($06 with the buster); the shared explosion tiles $59-$5F are identical in every weapon bank); $80-$BF R4 ($EE) = bank $4C (0x53010, claimed per frame by the boss's first record (record byte0)); $C0-$FF R5 ($EF) = bank $4D (0x53410, claimed by records whose first tile is >= $C0 (byte0 = $4D), else $EE + 1 at the end of the frame).
- Sprite palettes: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 11 / 0F 0F 20 15. SP0/SP1 = fixed $D4B2 (file 0x3D4C2), loaded at stage start (SP0 = Mega Man, colours 2-3 follow the weapon; SP1 = white/skin, used by the bosses as palette 1). SP2/SP3 colours 1-3 come from the boss-room record (written to $0619-$061B and $061D-$061F and the $0638 mirror); colour 0 stays $0F.
- Standing y (origin): 176.

### Uncertainties

- The intro shell flips the player to the ceiling before the drop (0A:A2B3 sets $AF = 1 and player flags |= $40 when $27 == 0 and $AF == 0). Decoded from code, not checked in an emulator.

## 1. Wave Man (type $86)

### Behaviour

Stands (sub $2A) facing the player (850B). At phase 0 tick 2 it records the player's x. At phase 3 it raises a WATER SPOUT (type $88, shape $87, sub $2C) at y $BC (188), x = recorded player x + $A585/$A58D[(E7+E4)&7] (+32, -16, +16, -32, +32, -64, +64, -16), re-rolled until the x is on screen in [$18, $E8). It waits until the spout is gone, then sub $2B: at tick 4 a HARPOON (type $87, shape $8A, offset $42/$43 = x -30/+30, xvel 2.0, sub $2F, raw horizontal). At tick 8 it jumps at the player (1C:854D, Y = $E6 & 1: yvel $05.AB or $07.12, xvel by distance class), sub $29, floor probe $1C, wall probe $1E. Landing: phase 2, 8 frames, back to standing.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | 07:A45B stand | $2A | face player; phase 0 tick 2: remember player x; phase 3: spawn spout $88 | 1 |
| 1 | spout wait | $2A held | until no type $88 exists | 2 |
| 2 | harpoon | $2B | tick 4: harpoon $87 (2.0 px/f); tick 8: jump 854D | 3 |
| 3 | jump | $29 | E7B7 probe $1C, EA3F wall $1E; landed -> phase 2, 8 frames | 0 |

### Routines

- 0x86: 07:A45B (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $07) Wave Man
- 0x88: type $88, 07:A598
- 0x87: type $87, 07:A595

### Start (intro shell -> fight)

Shell type $B3 at screen 67 (216, 0) (0xB3 (spawn code $67, intro shell 0A:A2B3; t = stage 1)). Drop to y 176, pose anim 0x30 held at phase 16, meter fill 112 frames. Morph: type 0x86, sub 0x2A, shape 0xCB, hp 28; AI from 07:A45B (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $07).

### Projectiles

- **$88 Water spout** (type $88, 07:A598): each anim phase y -= 4 and shape = $A605[phase] ($81, $9B, $9C: the column grows); at phase 2 -> sub $2D (full column, 60 frames), then sub $2E: each phase y += 4 and shape $A608[phase] ($81, $87, $00); deleted when the anim ends (frame id 0). Not shootable except by the buster/Crystal/? (see weapon damage). Speeds: grows/shrinks 4 px per anim phase (3 frames). Shape 0x87 (contact box [10, 14], hitbox [4, 4]), contact damage 3, shootable False. Weapon table (nonzero): {'buster': 1, 'charge_kick': '0x80', 'rush_coil': 1, 'rush_jet': 1}. Anim $2C.
- **$87 Harpoon** (type $87, 07:A595): 07:A595 = JMP EA65 (raw horizontal move in the facing direction, no terrain); spawned at offset $42/$43 (x -30/+30) with xvel 2.0. Speeds: 2.0 px/f. Shape 0x8A (contact box [14, 14], hitbox [12, 4]), contact damage 4, shootable False. Weapon table (nonzero): {'water_wave': '0x80', 'star_crash': '0x80'}. Anim $2F.

### Key numbers

- **spout_y**: 188 ($BC: spout spawn y (the floor))
- **spout_x_offsets**: [32, -16, 16, -32, 32, -64, 64, -16] ($A585/$A58D[(E7+E4)&7] added to the player's x)
- **spout_x_range**: [24, 232] (re-rolled until $18 <= x < $E8)
- **harpoon_xvel**: $02.00 (2.000 px/f) (type $87)
- **jump_yvel**: ['$05.AB (5.668)', '$07.12 (7.070)'] (1C:857E/8580 by $E6 & 1)
- **land_pause**: 8 (frames after landing)

### Tables

| name | addr | file | values |
|---|---|---|---|
| spout x offset lo/hi | 07:$A585 | 0xE595 | +32 -16 +16 -32 +32 -64 +64 -16 |
| spout shapes rising | 07:$A605 | 0xE615 | $81 $9B $9C by phase |
| spout shapes sinking | 07:$A608 | 0xE618 | $81 $87 $00 by phase |

### RNG, player conditions and player effects

- RNG: spout x: ($E7 + $E4) & 7; jump height: $E6 & 1
- Player conditions: player x sampled at phase 0 tick 2 for the spout; jump distance from |dx| (1C:854D)
- Player effects: none (the spout only hurts by contact)

### Hitboxes per state

none ($CB)

| state | shape | contact | shootable | contact box W,H | buster box | hitbox |
|---|---|---|---|---|---|---|
| normal | 0xCB | True | True | [20, 24] | [15, 14] | [24, 24] |

Contact damage 5 (1C:$85C3+0x86, file 0x38659). I-frames: 48 frames: 1C:818D sets stun = (stun & $80) | $30 for the boss slot (X == $56) while $2F bit7 (meter on) is set; a hit while stun & $7F is nonzero does no damage but still uses up the shot. Render: on frames with stun bit1 set the body is replaced by the hit-flash record (hit_flash_frame).

### Anims (pair $14/$15; tile ids in the boss room)

| sub | frameset (file) | last phase | frames/phase | record ids by phase | tiles | palettes |
|---|---|---|---|---|---|---|
| $30 | $BD3D (0x2BD4D) | 16 | 5 | 59 59 59 59 5A 5A 5B 5B 5B 5B 5A 5A 60 61 62 5A 5A | 56 tiles, CHR banks $56/$57 | [1, 3] |
| $2A | $BD21 (0x2BD31) | 3 | 9 | 5A 5B 5B 5C | 45 tiles, CHR banks $56/$57 | [1, 3] |
| $2B | $BD27 (0x2BD37) | 0 | 9 | 5E | 16 tiles, CHR banks $56/$57 | [1, 3] |
| $29 | $BD1C (0x2BD2C) | 2 | 9 | 5A 5D 5A | 30 tiles, CHR banks $56/$57 | [1, 3] |
| $2C | $BD2A (0x2BD3A) | 2 | 3 | 63 64 65 | 5 tiles, CHR banks $57 | [2] |
| $2D | $BD2F (0x2BD3F) | 2 | 3 | 66 67 68 | 13 tiles, CHR banks $57 | [2] |
| $2E | $BD34 (0x2BD44) | 3 | 3 | 65 64 63 end | 5 tiles, CHR banks $57 | [2] |
| $2F | $BD3A (0x2BD4A) | 0 | 9 | 5F | 2 tiles, CHR banks $57 | [2] |

Hit flash: record $54 (0x2A62F, CHR bank 0x01, tiles $8A-$8E palette 1) replaces the body on stun-bit1 frames. Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON.

### Arena, boss-room CHR and palettes

- Wave Man's room (screen 67): flat floor; the spout appears at floor level y 188.
- Boss room: stage bank 0x01, section 14 (0x20 (section table $A950[14] of the stage bank; R1 documents the section format)), screen 67. Fight start: the intro shell (type $B3) is spawned from the stage object list on screen 67 (code $67) at (216, 0); see common.intro.
- Section CHR/palette entry 0xB4: stage bank 01 $A968+14 (file 0x2986) = $B3+stage; bank00 $809E + (($A968 & $3F) - 1) * 8 = $8236 (file 0x246): [BG palette flag, SP2 colours 1-3, R1 override, SP3 colours 1-3]; shared loader bank00 $8000.
- BG CHR: R0 = 0x84 (0x61010 (2 KB, BG $0000-$07FF)), R1 = 0x86 (0x61810 (2 KB, BG $0800-$0FFF)); stage bank $A980/$A981 (files 0x2990/0x2991) -> $EA/$EB; the boss-room record's R1 byte is 0 for all eight (no override).
- Sprite CHR: $00-$3F R2 ($EC) = bank $00 (0x40010, claimed per frame by Mega Man's record (bank $00, some poses $01)); $40-$7F R3 ($ED) = bank $06 (0x41810, weapon graphics bank bank01 $85F1[menu cursor] ($06 with the buster); the shared explosion tiles $59-$5F are identical in every weapon bank); $80-$BF R4 ($EE) = bank $56 (0x55810, claimed per frame by the boss's first record (record byte0)); $C0-$FF R5 ($EF) = bank $57 (0x55C10, claimed by records whose first tile is >= $C0 (byte0 = $57), else $EE + 1 at the end of the frame).
- Sprite palettes: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 2C / 0F 0F 27 11. SP0/SP1 = fixed $D4B2 (file 0x3D4C2), loaded at stage start (SP0 = Mega Man, colours 2-3 follow the weapon; SP1 = white/skin, used by the bosses as palette 1). SP2/SP3 colours 1-3 come from the boss-room record (written to $0619-$061B and $061D-$061F and the $0638 mirror); colour 0 stays $0F.
- Standing y (origin): 176.

### Uncertainties

- The spout's t ($0468) is not initialised by Wave (left-over value); it is not read by the spout code we traced.

## 2. Stone Man (type $69)

### Behaviour

Chooser after idle (sub $08): $E4 = E7+E6+$9D (frame counter), dx = |player x - x|. dx >= $71: (&3) == 0 -> LOW JUMP else STONES. dx $50-$70: (&1) == 0 -> low jump; else $E6 & 1 == 0 -> stones, else HIGH JUMP. dx < $50: (&7) < 4 -> high jump (1C:8592 Y1, full dx) else low jump (Y0, dx/2). JUMPS (1C:8592: yvel $05.AB/$07.7B, xvel = dx/45 or dx/59 via div16): sub $0C, floor probe $19, wall probe $1E -> turn around. Low-jump landing: phase 1, 4 frames, idle. High-jump landing: CRUMBLE: sub $0E, shape 0, the screen shakes ($FA = tick & 2) and the body falls apart; at phase $0A -> sub $0F (reassemble); at phase 4 tick 2 shape $C9, sub $08. STONES: sub $09 shape $89 for 30 frames; then sub $0A, y -= 8, shape $99; at tick 5 two stones type $6A (shape $81, offsets $38/$39 = x -24/+24 y +4, sub $11, t 0 and 8); at tick 10 y += 8, t = 60, shape $C9, then a high jump.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | 06:A000 idle/chooser | $08 | random by dx (see behaviour) | 1 / 2 / 3 |
| 1 | low jump | $0C | 8592 Y0 (yvel $05.AB, xvel dx/2/45); probe $19, wall $1E | 0 |
| 2 | high jump | $0C | 8592 Y1 (yvel $07.7B, xvel dx/59); landing -> crumble | 4 |
| 3 | stones | $09 (30 f) -> $0A | tick 5: 2 x type $6A; tick 10: t = 60 | 2 |
| 4 | crumble/reassemble | $0E -> $0F | shape 0, screen shake $FA; phase $0A -> $0F; phase 4 tick 2 -> shape $C9 | 0 |

### Routines

- 0x69: 06:A000 (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $06) Stone Man
- 0x6A: type $6A, 06:A192

### Start (intro shell -> fight)

Shell type $B3 at screen 33 (216, 0) (0xB3 (spawn code $62, intro shell 0A:A2B3; t = stage 2)). Drop to y 172, pose anim 0x10 held at phase 9, meter fill 112 frames. Morph: type 0x69, sub 0x08, shape 0xC9, hp 28; AI from 06:A000 (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $06).

### Projectiles

- **$6A Power stone** (type $6A, 06:A192): shape by phase $A1F2 ($87 small -> $81). From phase 5 it SPIRALS out: F470 with speed set $10 (4.0 px/f) in 16-direction index t, t advanced every v6 frames (v6 starts 3 and grows by 1 every 8 steps), so the circle widens. Two stones start at t 0 and 8 (opposite sides). No terrain; removed off-screen. Speeds: 4.0 px/f along a rotating direction. Shape 0x81 (contact box [14, 18], hitbox [12, 12]), contact damage 4, shootable False. Weapon table (nonzero): {'water_wave': '0x80', 'star_crash': '0x80'}. Anim $11.

### Key numbers

- **jump_yvel**: ['$05.AB (5.668, Y0)', '$07.7B (7.480, Y1)'] (1C:85B7/85BB)
- **jump_xvel**: dx/45 (Y0, low jump uses dx/2) or dx/59 (Y1) (1C:85BF divisors via div16)
- **windup**: 30 (frames in sub $09 before throwing)
- **raise**: 8 (px raised while throwing)
- **stone_count**: 2 (type $6A, offsets $38/$39)
- **shake**: $FA = anim tick & 2 (screen-shake register during the crumble)

### Tables

| name | addr | file | values |
|---|---|---|---|
| stone shapes by phase | 06:$A1F2 | 0xC202 | $87 $86 $85 $81 $81 (the stone grows) |
| jump table 8592 | 1C:$85B7 | 0x385C7 | yvel Y0 $05.AB, Y1 $07.7B, Y2 $04.E6, Y3 $07.12; divisors 45, 59, 39, 56 |

### RNG, player conditions and player effects

- RNG: $E4 = $E7 + $E6 + $9D (frame counter); &3 / &1 / &7 by distance band; a second bit from $E6
- Player conditions: |dx| decides the band; jumps aim at the player's x
- Player effects: screen shake during the crumble ($FA); no other effect

### Hitboxes per state

$C9 normally; $89 during the 30-frame stone wind-up (sub $09: contact, NOT shootable, shots deflect); $99 while raised (sub $0A, y-8, taller box, not shootable); $00 while crumbled (sub $0E/$0F: no contact, shots pass through) until phase 4 tick 2 of sub $0F

| state | shape | contact | shootable | contact box W,H | buster box | hitbox |
|---|---|---|---|---|---|---|
| normal | 0xC9 | True | True | [20, 28] | [15, 18] | [24, 32] |
| windup | 0x89 | True | False | [20, 28] | [15, 18] | [24, 32] |
| raised | 0x99 | True | False | [20, 36] | [15, 26] | [24, 48] |
| crumbled | 0x00 | False | False | [16, 20] | [11, 10] | [16, 16] |

Contact damage 6 (1C:$85C3+0x69, file 0x3863C). I-frames: 48 frames: 1C:818D sets stun = (stun & $80) | $30 for the boss slot (X == $56) while $2F bit7 (meter on) is set; a hit while stun & $7F is nonzero does no damage but still uses up the shot. Render: on frames with stun bit1 set the body is replaced by the hit-flash record (hit_flash_frame).

### Anims (pair $14/$15; tile ids in the boss room)

| sub | frameset (file) | last phase | frames/phase | record ids by phase | tiles | palettes |
|---|---|---|---|---|---|---|
| $10 | $BC60 (0x2BC70) | 9 | 9 | 0C 0C 0C 0D 55 55 55 17 17 17 | 67 tiles, CHR banks $4E/$4F | [2, 3] |
| $08 | $BC1B (0x2BC2B) | 0 | 9 | 0C | 20 tiles, CHR banks $4E | [2, 3] |
| $09 | $BC1E (0x2BC2E) | 1 | 3 | 0D 0E | 23 tiles, CHR banks $4E | [2, 3] |
| $0A | $BC22 (0x2BC32) | 0 | 11 | 0F | 21 tiles, CHR banks $4E/$4F | [2, 3] |
| $0C | $BC28 (0x2BC38) | 1 | 5 | 10 11 | 41 tiles, CHR banks $4E/$4F | [2, 3] |
| $0E | $BC4C (0x2BC5C) | 10 | 5 | 12 12 13 14 14 14 14 14 14 14 14 | 22 tiles, CHR banks $4E/$4F | [2, 3] |
| $0F | $BC59 (0x2BC69) | 4 | 3 | 13 13 12 15 16 | 30 tiles, CHR banks $4E/$4F | [2, 3] |
| $11 | $BC6C (0x2BC7C) | 6 | 2 | 18 19 1A 1B 1C 1B 1B | 14 tiles, CHR banks $4F | [1, 3] |

Hit flash: record $54 (0x2A62F, CHR bank 0x01, tiles $8A-$8E palette 1) replaces the body on stun-bit1 frames. Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON.

### Arena, boss-room CHR and palettes

- Stone Man's room: flat floor, solid walls (wall probe $1E turns him).
- Boss room: stage bank 0x02, section 20 (0x20 (section table $A950[20] of the stage bank; R1 documents the section format)), screen 33. Fight start: the intro shell (type $B3) is spawned from the stage object list on screen 33 (code $62) at (216, 0); see common.intro.
- Section CHR/palette entry 0xB5: stage bank 02 $A968+20 (file 0x498C) = $B3+stage; bank00 $809E + (($A968 & $3F) - 1) * 8 = $823E (file 0x24E): [BG palette flag, SP2 colours 1-3, R1 override, SP3 colours 1-3]; shared loader bank00 $8000.
- BG CHR: R0 = 0x88 (0x62010 (2 KB, BG $0000-$07FF)), R1 = 0x8A (0x62810 (2 KB, BG $0800-$0FFF)); stage bank $A980/$A981 (files 0x4990/0x4991) -> $EA/$EB; the boss-room record's R1 byte is 0 for all eight (no override).
- Sprite CHR: $00-$3F R2 ($EC) = bank $00 (0x40010, claimed per frame by Mega Man's record (bank $00, some poses $01)); $40-$7F R3 ($ED) = bank $06 (0x41810, weapon graphics bank bank01 $85F1[menu cursor] ($06 with the buster); the shared explosion tiles $59-$5F are identical in every weapon bank); $80-$BF R4 ($EE) = bank $4E (0x53810, claimed per frame by the boss's first record (record byte0)); $C0-$FF R5 ($EF) = bank $4F (0x53C10, claimed by records whose first tile is >= $C0 (byte0 = $4F), else $EE + 1 at the end of the frame).
- Sprite palettes: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 16 / 0F 0F 38 27. SP0/SP1 = fixed $D4B2 (file 0x3D4C2), loaded at stage start (SP0 = Mega Man, colours 2-3 follow the weapon; SP1 = white/skin, used by the bosses as palette 1). SP2/SP3 colours 1-3 come from the boss-room record (written to $0619-$061B and $061D-$061F and the $0638 mirror); colour 0 stays $0F.
- Standing y (origin): 172.

### Uncertainties

- The crumble's screen shake writes $FA (scroll y adjust); the exact visual offset was not traced.

## 3. Gyro Man (type $6E)

### Behaviour

Random (E7 - E4) & 1. THROW (sub $13): at phase 1 tick 4 a GYRO BLADE type $6F (shape $91, sub $18, offset $51/$52 = x -28/+28 y -6, flags |= $10 behind BG, speed 3.0); at phase 6 -> sub $12; waits until the blade is gone. FLY: sub $14, at tick 10 -> sub $15 for 20 frames -> sub $16 with vy 3.0 up; after 8 frames a dust puff (type $6D sub $17); flies up with ceiling probe $1D until blocked (off the top), then throws a blade type $80 (speed 4.0) from above; once that is gone: x = player x clamped to [$20, $E0], falls with floor probe $1C, sub $12, t = 30 frames idle.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | 06:A455 chooser | $12 | t frames idle; (E7-E4)&1 | 1 / 2 |
| 1 | throw | $13 | phase 1 tick 4: blade $6F; phase 6 -> $12; wait for no $6F | 0 |
| 2 | take-off | $14 -> $15 (20 f) -> $16 | vy 3.0 up; dust $6D sub $17 after 8 f; ceiling probe $1D | 3 |
| 3 | overhead | $16 | blade $80 (4.0); wait for no $80; x = clamp(player x, 32, 224) | 4 |
| 4 | drop | $12 | fall, floor probe $1C; t = 30 | 0 |

### Routines

- 0x6E: 06:A455 (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $06) Gyro Man
- 0x6F: type $6F, 06:A5D3
- 0x80: type $80, 06:A620
- 0x6D: type $6D, 1C:8A63

### Start (intro shell -> fight)

Shell type $B3 at screen 27 (216, 0) (0xB3 (spawn code $64, intro shell 0A:A2B3; t = stage 3)). Drop to y 176, pose anim 0x0D held at phase 29, meter fill 112 frames. Morph: type 0x6E, sub 0x12, shape 0xC8, hp 28; AI from 06:A455 (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $06).

### Projectiles

- **$6F Gyro blade (thrown)** (type $6F, 06:A5D3): flies horizontally (3.0 px/f) until it passes the player's x, pauses 20 frames, then flies vertically toward the player's side (up or down, 3.0); drawn behind BG (flags bit4) unless moving down. Speeds: 3.0 px/f. Shape 0x91 (contact box [16, 16], hitbox [16, 8]), contact damage 6, shootable False. Weapon table (nonzero): {'water_wave': '0x80', 'star_crash': '0x80'}. Anim $18.
- **$80 Gyro blade (from above)** (type $80, 06:A620): moves down to the player's y, pauses 20 frames, then flies horizontally toward the player (4.0 px/f). Speeds: 4.0 px/f. Shape 0x91 (contact box [16, 16], hitbox [16, 8]), contact damage 6, shootable False. Weapon table (nonzero): {'water_wave': '0x80', 'star_crash': '0x80'}. Anim $18.
- **$6D Dust puff (shared effect)** (type $6D, 1C:8A63): effect type $6D: PC 1C:8A63 is RTS; it only animates and is deleted at frame id 0. Speeds: none. Shape 0x00 (contact box [16, 20], hitbox [16, 16]), contact damage 0, shootable False. Weapon table (nonzero): none. Anim $17.

### Key numbers

- **blade1_speed**: 3.0 px/f (type $6F)
- **blade2_speed**: 4.0 px/f (type $80)
- **fly_vy**: $03.00 up (sub $16)
- **drop_x_clamp**: [32, 224] (x = player x clamped)
- **idle**: 30 (frames after landing)

### RNG, player conditions and player effects

- RNG: (E7 - E4) & 1: throw vs fly
- Player conditions: blade turns at the player's x/y; drop x = player x
- Player effects: none

### Hitboxes per state

none ($C8)

| state | shape | contact | shootable | contact box W,H | buster box | hitbox |
|---|---|---|---|---|---|---|
| normal | 0xC8 | True | True | [18, 22] | [13, 12] | [20, 20] |

Contact damage 5 (1C:$85C3+0x6E, file 0x38641). I-frames: 48 frames: 1C:818D sets stun = (stun & $80) | $30 for the boss slot (X == $56) while $2F bit7 (meter on) is set; a hit while stun & $7F is nonzero does no damage but still uses up the shot. Render: on frames with stun bit1 set the body is replaced by the hit-flash record (hit_flash_frame).

### Anims (pair $14/$15; tile ids in the boss room)

| sub | frameset (file) | last phase | frames/phase | record ids by phase | tiles | palettes |
|---|---|---|---|---|---|---|
| $0D | $BC2C (0x2BC3C) | 29 | 3 | 1D 1D 1D 1D 1D 21 21 21 21 21 22 23 22 21 21 21 21 21 23 22 23 22 23 22 23 22 1D 1D 1D 1D | 58 tiles, CHR banks $50/$51 | [1, 2, 3] |
| $12 | $BC75 (0x2BC85) | 0 | 9 | 1D | 16 tiles, CHR banks $50 | [1, 2, 3] |
| $13 | $BC78 (0x2BC88) | 6 | 5 | 1E 1E 1F 20 20 20 20 | 31 tiles, CHR banks $50/$51 | [1, 2, 3] |
| $14 | $BC81 (0x2BC91) | 0 | 11 | 21 | 16 tiles, CHR banks $50 | [1, 2, 3] |
| $15 | $BC84 (0x2BC94) | 1 | 3 | 22 23 | 30 tiles, CHR banks $50/$51 | [1, 2, 3] |
| $16 | $BC88 (0x2BC98) | 1 | 3 | 24 25 | 33 tiles, CHR banks $50/$51 | [1, 2, 3] |
| $18 | $BC98 (0x2BCA8) | 1 | 3 | 2B 2C | 8 tiles, CHR banks $51 | [3] |
| $17 | $BC8C (0x2BC9C) | 9 | 5 | 26 27 28 28 29 29 2A 2A end end | 8 tiles, CHR banks $50 | [1] |

Hit flash: record $54 (0x2A62F, CHR bank 0x01, tiles $8A-$8E palette 1) replaces the body on stun-bit1 frames. Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON.

### Arena, boss-room CHR and palettes

- Gyro Man's room: open top; Gyro leaves through the ceiling line (probe $1D) and comes down at the player's x. The renderer special-cases type $6E (fixed E260/E270 draw order for the propeller).
- Boss room: stage bank 0x03, section 15 (0x20 (section table $A950[15] of the stage bank; R1 documents the section format)), screen 27. Fight start: the intro shell (type $B3) is spawned from the stage object list on screen 27 (code $64) at (216, 0); see common.intro.
- Section CHR/palette entry 0xB6: stage bank 03 $A968+15 (file 0x6987) = $B3+stage; bank00 $809E + (($A968 & $3F) - 1) * 8 = $8246 (file 0x256): [BG palette flag, SP2 colours 1-3, R1 override, SP3 colours 1-3]; shared loader bank00 $8000.
- BG CHR: R0 = 0x8C (0x63010 (2 KB, BG $0000-$07FF)), R1 = 0x8E (0x63810 (2 KB, BG $0800-$0FFF)); stage bank $A980/$A981 (files 0x6990/0x6991) -> $EA/$EB; the boss-room record's R1 byte is 0 for all eight (no override).
- Sprite CHR: $00-$3F R2 ($EC) = bank $00 (0x40010, claimed per frame by Mega Man's record (bank $00, some poses $01)); $40-$7F R3 ($ED) = bank $06 (0x41810, weapon graphics bank bank01 $85F1[menu cursor] ($06 with the buster); the shared explosion tiles $59-$5F are identical in every weapon bank); $80-$BF R4 ($EE) = bank $50 (0x54010, claimed per frame by the boss's first record (record byte0)); $C0-$FF R5 ($EF) = bank $51 (0x54410, claimed by records whose first tile is >= $C0 (byte0 = $51), else $EE + 1 at the end of the frame).
- Sprite palettes: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 26 / 0F 0F 20 29. SP0/SP1 = fixed $D4B2 (file 0x3D4C2), loaded at stage start (SP0 = Mega Man, colours 2-3 follow the weapon; SP1 = white/skin, used by the bosses as palette 1). SP2/SP3 colours 1-3 come from the boss-room record (written to $0619-$061B and $061D-$061F and the $0638 mirror); colour 0 stays $0F.
- Standing y (origin): 176.

### Uncertainties

- Blade speed 3.0 for $6F comes from the speed argument at the spawn; the exact turn condition (passes player x) was read from 06:A5D3 but not emulator-checked.

## 4. Star Man (type $8D)

### Behaviour

On (re)start it spawns a STAR SHIELD type $8E (sub $40, flags |= $08) cross-linked with the boss through t. FAR (dx >= $50): jump 1C:854D Y0 -> sub $3B, then 20 frames. NEAR: jump with 1C:8592 Y3 (yvel $07.12, xvel dx/56); on the way down a random bit -> sub $3D: the shield is THROWN at anim phase 2 (aimed, F470 speed set $08 = 2.0 px/f); Star hovers holding phase $0C while the shield is still attached. After a near landing with the shield still present: random &3 -> a small hop (vy 2.0) then throw. A new shield is spawned once the old one is gone (state 08:A1CE).

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | 08:A1CE spawn shield | $3C | type $8E sub $40, link via t | 1 |
| 1 | chooser | $3C | dx >= $50 -> far jump; else near jump | 2 / 3 |
| 2 | far jump | $3B | 854D Y0; landing + 20 f | 1 |
| 3 | near jump / throw | $3B / $3D | 8592 Y3; falling + random -> $3D; phase 2 throw shield (2.0, aimed) | 0 when the shield is gone |
| 4 | hop throw | $3D | random &3 after a near landing: vy 2.0 hop, throw | 0 |

### Routines

- 0x8D: 08:A1CE (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $08) Star Man
- 0x8E: type $8E, 08:A35F

### Start (intro shell -> fight)

Shell type $B3 at screen 22 (216, 0) (0xB3 (spawn code $69, intro shell 0A:A2B3; t = stage 4)). Drop to y 176, pose anim 0x3E held at phase 30, meter fill 112 frames. Morph: type 0x8D, sub 0x3C, shape 0xC8, hp 28; AI from 08:A1CE (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $08).

### Projectiles

- **$8E Star shield** (type $8E, 08:A35F): 08:A35F. While linked it copies the boss x/y every frame (the orbiting look is the anim). Sub $40 (forming, shape 0 = no contact, shots pass) until anim phase 2, then sub $3F with shape $E4 (contact 4, shootable: shots whose table entry is 0 tink off it; Water Wave's $80 entry deletes it). When the boss is in sub $3D at phase 2 the shield is THROWN: ECC2 aim + F470 speed set $08 (2.0 px/f), then 1C:8541 + EA86 raw moves each frame (no terrain); deleted off-screen, which lets Star spawn a new one. Speeds: 2.0 px/f when thrown. Shape 0x00 (contact box [16, 20], hitbox [16, 16]), contact damage 4, shootable False. Weapon table (nonzero): {'water_wave': '0x80'}. Anim $40.

### Key numbers

- **far_band**: 80 ($50: |dx| threshold)
- **throw_speed**: speed set $08 = 2.0 px/f, aimed (ECC2) (shield thrown)
- **near_jump**: $07.12 / dx/56 (1C:8592 Y3)
- **hop_vy**: $02.00 (hop before a throw)

### Tables

| name | addr | file | values |
|---|---|---|---|
| jump table 854D | 1C:$857E | 0x3858E | Y0 $05.AB xvel 3.50/2.35/1.53/0.B5 by dx >= 128/80/32/else; Y1 $07.12 xvel 2.A6/1.C4/1.0F/0.90 |

### RNG, player conditions and player effects

- RNG: $E4-$E7 bits for throw-on-fall and the hop (&3)
- Player conditions: |dx| band, aimed throw
- Player effects: Star Shield: around the boss it is an active hazard (contact 4) and deflects buster/most weapon shots (shape $E4, damage entry 0 = tink); Water Wave removes it

### Hitboxes per state

none ($C8); the shield is a separate entity

| state | shape | contact | shootable | contact box W,H | buster box | hitbox |
|---|---|---|---|---|---|---|
| normal | 0xC8 | True | True | [18, 22] | [13, 12] | [20, 20] |

Contact damage 5 (1C:$85C3+0x8D, file 0x38660). I-frames: 48 frames: 1C:818D sets stun = (stun & $80) | $30 for the boss slot (X == $56) while $2F bit7 (meter on) is set; a hit while stun & $7F is nonzero does no damage but still uses up the shot. Render: on frames with stun bit1 set the body is replaced by the hit-flash record (hit_flash_frame).

### Anims (pair $14/$15; tile ids in the boss room)

| sub | frameset (file) | last phase | frames/phase | record ids by phase | tiles | palettes |
|---|---|---|---|---|---|---|
| $3E | $BD9A (0x2BDAA) | 30 | 3 | 7B 7B 7B 7B 7B 7B 7B 7B 7C 7C 7D 7D 7D 7D 84 84 84 84 84 84 84 84 85 86 87 88 86 84 84 84 84 | 68 tiles, CHR banks $5A/$5B | [1, 2, 3] |
| $3C | $BD86 (0x2BD96) | 2 | 9 | 7C 7E 7C | 28 tiles, CHR banks $5A/$5B | [1, 3] |
| $3B | $BD83 (0x2BD93) | 0 | 9 | 7B | 15 tiles, CHR banks $5A/$5B | [1, 3] |
| $3D | $BD8B (0x2BD9B) | 12 | 3 | 7F 7F 7F 7F 80 81 82 83 81 7F 7F 7F 7F | 34 tiles, CHR banks $5A/$5B | [1, 2, 3] |
| $40 | $BDC1 (0x2BDD1) | 2 | 3 | 79 7A 7A | 4 tiles, CHR banks $5B | [3] |
| $3F | $BDBB (0x2BDCB) | 3 | 3 | 89 8A 8B 8C | 8 tiles, CHR banks $5B | [3] |

Hit flash: record $54 (0x2A62F, CHR bank 0x01, tiles $8A-$8E palette 1) replaces the body on stun-bit1 frames. Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON.

### Arena, boss-room CHR and palettes

- Star Man's room (screen 22): flat floor (no water in the room).
- Boss room: stage bank 0x04, section 11 (0x20 (section table $A950[11] of the stage bank; R1 documents the section format)), screen 22. Fight start: the intro shell (type $B3) is spawned from the stage object list on screen 22 (code $69) at (216, 0); see common.intro.
- Section CHR/palette entry 0xB7: stage bank 04 $A968+11 (file 0x8983) = $B3+stage; bank00 $809E + (($A968 & $3F) - 1) * 8 = $824E (file 0x25E): [BG palette flag, SP2 colours 1-3, R1 override, SP3 colours 1-3]; shared loader bank00 $8000.
- BG CHR: R0 = 0x90 (0x64010 (2 KB, BG $0000-$07FF)), R1 = 0x92 (0x64810 (2 KB, BG $0800-$0FFF)); stage bank $A980/$A981 (files 0x8990/0x8991) -> $EA/$EB; the boss-room record's R1 byte is 0 for all eight (no override).
- Sprite CHR: $00-$3F R2 ($EC) = bank $00 (0x40010, claimed per frame by Mega Man's record (bank $00, some poses $01)); $40-$7F R3 ($ED) = bank $06 (0x41810, weapon graphics bank bank01 $85F1[menu cursor] ($06 with the buster); the shared explosion tiles $59-$5F are identical in every weapon bank); $80-$BF R4 ($EE) = bank $5A (0x56810, claimed per frame by the boss's first record (record byte0)); $C0-$FF R5 ($EF) = bank $5B (0x56C10, claimed by records whose first tile is >= $C0 (byte0 = $5B), else $EE + 1 at the end of the frame).
- Sprite palettes: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 28 / 0F 0F 27 17. SP0/SP1 = fixed $D4B2 (file 0x3D4C2), loaded at stage start (SP0 = Mega Man, colours 2-3 follow the weapon; SP1 = white/skin, used by the bosses as palette 1). SP2/SP3 colours 1-3 come from the boss-room record (written to $0619-$061B and $061D-$061F and the $0638 mirror); colour 0 stays $0F.
- Standing y (origin): 176.

### Uncertainties

- Star's state PCs other than $A1CE were not listed; the hop-throw branch probability (&3) was read from code, not emulator-checked.

## 5. Charge Man (type $6B)

### Behaviour

If dx < 61 -> WALK; otherwise stand (sub $19) 30 frames then CHARGE: sub $1B, at tick 6 sub $1C, y += 4, xvel 3.0, shape $80, for dx/3 frames; a smoke puff (type $6D sub $21) each anim cycle; turns at walls; then sub $19, shape $C0, 28-frame wait. WALK: xvel $01.33, sub $1A, 120 frames, re-faces the player every 45 frames. Then random (E6 - E4) & 3 == 0 -> charge, else COAL SUMMON: sub $1D, shape $80; at phase $0A sound $42 and a coal carrier type $6C (shape $87, sub $1E, vy 8.0 up, offset $3A/$3B = x -4/+4, y -32); holds until it is gone; at phase $0E tick 2 -> restart.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | 06:A1F8 chooser | $19 | dx < 61 -> walk; else 30 f stand -> charge | 1 / 2 |
| 1 | charge | $1B -> $1C | xvel 3.0 for dx/3 frames, smoke $6D/$21 per cycle, turn at walls; then 28 f | 0 |
| 2 | walk | $1A | xvel $01.33, 120 f, re-face every 45 f; random &3 | 1 / 3 |
| 3 | coal summon | $1D | phase $0A: sound $42, coal $6C up 8.0; wait; phase $0E tick 2 -> 0 | 0 |

### Routines

- 0x6B: 06:A1F8 (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $06) Charge Man
- 0x6C: type $6C, 06:A3C5
- 0x6D: type $6D, 1C:8A63

### Start (intro shell -> fight)

Shell type $B3 at screen 28 (216, 0) (0xB3 (spawn code $63, intro shell 0A:A2B3; t = stage 5)). Drop to y 172, pose anim 0x20 held at phase 12, meter fill 112 frames. Morph: type 0x6B, sub 0x19, shape 0xD7, hp 28; AI from 06:A1F8 (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $06).

### Projectiles

- **$6C Coal (carrier, then 3 falling coals)** (type $6C, 06:A3C5): rises at 8.0 px/f until y < 8, hides (flags bit2), after 28 frames spawns 3 falling coals (same type, shape $80, sub $22, vy $FF.C0 (EA34), y 8, x from $A43D + 3*((E7-E4)&7)) that fall with gravity; the carrier deletes itself. Speeds: up 8.0; falling coals start at -0.25 and accelerate with gravity ($40/f). Shape 0x87 (contact box [10, 14], hitbox [4, 4]), contact damage 4, shootable False. Weapon table (nonzero): {'water_wave': '0x80', 'star_crash': '0x80'}. Anim $1E.
- **$6D Smoke puff (shared effect)** (type $6D, 1C:8A63): effect only (RTS behaviour), animates and deletes. Speeds: none. Shape 0x00 (contact box [16, 20], hitbox [16, 16]), contact damage 0, shootable False. Weapon table (nonzero): none. Anim $21.

### Key numbers

- **walk_band**: 61 (dx < 61 walks)
- **charge_xvel**: $03.00 (sub $1C)
- **charge_time**: dx/3 frames (computed at the start)
- **walk_xvel**: $01.33 (1.199 px/f) (sub $1A)
- **walk_time**: 120 (frames, re-face every 45)
- **coal_vy**: $08.00 up (type $6C)
- **after_charge**: 28 (frames)

### Tables

| name | addr | file | values |
|---|---|---|---|
| falling coal x (8 rows of 3) | 06:$A43D | 0xC44D | (64,120,176) (40,64,104) (88,176,224) (96,136,176) (32,128,224) (64,120,176) (40,64,104) (96,136,176) |

### RNG, player conditions and player effects

- RNG: (E6 - E4) & 3 == 0 -> charge after a walk; falling-coal row (E7 - E4) & 7
- Player conditions: |dx| band; charge length from |dx|
- Player effects: none (the train-car room has no special player physics in the fight)

### Hitboxes per state

$D7 from the intro morph, replaced by $C0 at the first stand; $80 while charging (sub $1C) and while summoning (sub $1D): contact only, NOT shootable (shots deflect)

| state | shape | contact | shootable | contact box W,H | buster box | hitbox |
|---|---|---|---|---|---|---|
| intro | 0xD7 | True | True | [18, 28] | [13, 18] | [20, 32] |
| normal | 0xC0 | True | True | [16, 20] | [11, 10] | [16, 16] |
| charging | 0x80 | True | False | [16, 20] | [11, 10] | [16, 16] |

Contact damage 5 (1C:$85C3+0x6B, file 0x3863E). I-frames: 48 frames: 1C:818D sets stun = (stun & $80) | $30 for the boss slot (X == $56) while $2F bit7 (meter on) is set; a hit while stun & $7F is nonzero does no damage but still uses up the shot. Render: on frames with stun bit1 set the body is replaced by the hit-flash record (hit_flash_frame).

### Anims (pair $14/$15; tile ids in the boss room)

| sub | frameset (file) | last phase | frames/phase | record ids by phase | tiles | palettes |
|---|---|---|---|---|---|---|
| $20 | $BCDA (0x2BCEA) | 12 | 5 | 2D 56 57 58 57 56 57 2D 3A 3A 3A 3A 3A | 64 tiles, CHR banks $52/$53 | [1, 3] |
| $19 | $BC9C (0x2BCAC) | 0 | 9 | 2D | 16 tiles, CHR banks $52 | [1, 3] |
| $1A | $BC9F (0x2BCAF) | 3 | 7 | 2E 2F 30 2F | 29 tiles, CHR banks $52/$53 | [1, 3] |
| $1B | $BCA5 (0x2BCB5) | 0 | 7 | 34 | 16 tiles, CHR banks $52 | [1, 3] |
| $1C | $BCA8 (0x2BCB8) | 3 | 5 | 31 32 33 32 | 40 tiles, CHR banks $52/$53 | [1, 3] |
| $1D | $BCAE (0x2BCBE) | 14 | 3 | 35 36 35 36 35 36 35 36 35 36 38 37 39 39 39 | 39 tiles, CHR banks $52/$53 | [1, 2, 3] |
| $1E | $BCBF (0x2BCCF) | 0 | 9 | 3C | 2 tiles, CHR banks $53 | [1] |
| $22 | $BCF4 (0x2BD04) | 2 | 5 | 2E 2F 30 | 7 tiles, CHR banks $53 | [3] |
| $21 | $BCE9 (0x2BCF9) | 8 | 3 | 3B 3C 3D 3E 3F 40 40 41 end | 13 tiles, CHR banks $52/$53 | [1] |

Hit flash: record $54 (0x2A62F, CHR bank 0x01, tiles $8A-$8E palette 1) replaces the body on stun-bit1 frames. Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON.

### Arena, boss-room CHR and palettes

- Charge Man's room (screen 28): flat floor; walls turn the charge.
- Boss room: stage bank 0x05, section 8 (0x20 (section table $A950[8] of the stage bank; R1 documents the section format)), screen 28. Fight start: the intro shell (type $B3) is spawned from the stage object list on screen 28 (code $63) at (216, 0); see common.intro.
- Section CHR/palette entry 0xB8: stage bank 05 $A968+8 (file 0xA980) = $B3+stage; bank00 $809E + (($A968 & $3F) - 1) * 8 = $8256 (file 0x266): [BG palette flag, SP2 colours 1-3, R1 override, SP3 colours 1-3]; shared loader bank00 $8000.
- BG CHR: R0 = 0x94 (0x65010 (2 KB, BG $0000-$07FF)), R1 = 0x96 (0x65810 (2 KB, BG $0800-$0FFF)); stage bank $A980/$A981 (files 0xA990/0xA991) -> $EA/$EB; the boss-room record's R1 byte is 0 for all eight (no override).
- Sprite CHR: $00-$3F R2 ($EC) = bank $00 (0x40010, claimed per frame by Mega Man's record (bank $00, some poses $01)); $40-$7F R3 ($ED) = bank $06 (0x41810, weapon graphics bank bank01 $85F1[menu cursor] ($06 with the buster); the shared explosion tiles $59-$5F are identical in every weapon bank); $80-$BF R4 ($EE) = bank $52 (0x54810, claimed per frame by the boss's first record (record byte0)); $C0-$FF R5 ($EF) = bank $53 (0x54C10, claimed by records whose first tile is >= $C0 (byte0 = $53), else $EE + 1 at the end of the frame).
- Sprite palettes: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 16 / 0F 0F 20 26. SP0/SP1 = fixed $D4B2 (file 0x3D4C2), loaded at stage start (SP0 = Mega Man, colours 2-3 follow the weapon; SP1 = white/skin, used by the bosses as palette 1). SP2/SP3 colours 1-3 come from the boss-room record (written to $0619-$061B and $061D-$061F and the $0638 mirror); colour 0 stays $0F.
- Standing y (origin): 172.

### Uncertainties

- The intro shell spawns a $6D sub $21 puff at y $8C for Charge only (0A:A355); harmless decoration.

## 6. Napalm Man (type $89)

### Behaviour

dx < $50 -> BOMBS (sub $35): at phase 0 tick 8 two bombs type $8B (shape $85, sub $36, offsets $48/$49 x +16/0 y -16, or $4A/$4B), thrown with 1C:8550 Y0 at the player (the second with dx - $20 when dx >= $20); at phase 2 it waits until both bombs are gone, then jumps (8592 Y0). Otherwise MISSILES (sub $34): 3 cycles, a missile at phase 5 tick 2 of each (type $8A, shape $A3, sub $39, offset $46/$47 = x -8/+8 y -8, xvel 3.0); then sub $32 and 10 frames, then a jump 8592 Y2 (yvel $04.E6) with dx/2. Landing (sub $33): 8 frames -> choose again.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | 08:A000 chooser | $32 | dx < $50 -> bombs else missiles | 1 / 2 |
| 1 | bombs | $35 | phase 0 tick 8: 2 x $8B via 8550 Y0; phase 2: wait for none; jump 8592 Y0 | 3 |
| 2 | missiles | $34 | 3 cycles: phase 5 tick 2 missile $8A 3.0; then $32 10 f; jump 8592 Y2 dx/2 | 3 |
| 3 | jump/land | $33 | landing: 8 frames | 0 |

### Routines

- 0x89: 08:A000 (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $08) Napalm Man
- 0x8A: type $8A, 08:A18D
- 0x8B: type $8B, 08:A1AA
- 0x8C: type $8C, 1C:9066

### Start (intro shell -> fight)

Shell type $B3 at screen 28 (216, 0) (0xB3 (spawn code $68, intro shell 0A:A2B3; t = stage 6)). Drop to y 176, pose anim 0x3A held at phase 9, meter fill 112 frames. Morph: type 0x89, sub 0x32, shape 0xCB, hp 28; AI from 08:A000 (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $08).

### Projectiles

- **$8A Napalm missile** (type $8A, 08:A18D): straight raw horizontal 3.0 px/f; on player contact it becomes type $8C (shape $80, sub $42 of anim pair $12) = explosion. Speeds: 3.0 px/f. Shape 0xA3 (contact box [11, 14], hitbox [6, 4]), contact damage 5, shootable False. Weapon table (nonzero): {'water_wave': '0x80', 'star_crash': '0x80'}. Anim $39.
- **$8B Napalm bomb** (type $8B, 08:A1AA): thrown arc (gravity), floor probe $13, wall probe $1A; on landing or player contact -> type $BC (shape $8B, sub $42) = explosion. Speeds: arc from 1C:8550 Y0. Shape 0x85 (contact box [12, 16], hitbox [8, 8]), contact damage 5, shootable False. Weapon table (nonzero): {'water_wave': '0x80', 'star_crash': '0x80'}. Anim $36.
- **$8C Napalm explosion** (type $8C, 1C:9066): 1C:9066: sound $2B, spawns 9 puffs type $01 sub $42 at offset indices $10-$18 (0, 12/-12 diagonals, 16 straight) and deletes; type $BC uses the same code with shape $8B. Speeds: none. Shape 0x80 (contact box [16, 20], hitbox [16, 16]), contact damage 5, shootable False. Weapon table (nonzero): none. Anim $42 (pair $12).

### Key numbers

- **near_band**: 80 ($50)
- **missile_xvel**: $03.00 (type $8A)
- **missiles**: 3 (per volley)
- **bomb_throw**: 1C:8550 Y0 (yvel $05.AB, xvel by dx class) (type $8B)
- **jump**: 8592 Y0 ($05.AB, dx/45) after bombs; Y2 ($04.E6, dx/2/39) after missiles ()

### RNG, player conditions and player effects

- RNG: none in the chooser (distance only)
- Player conditions: |dx| band; bombs aimed at the player
- Player effects: none

### Hitboxes per state

none ($CB)

| state | shape | contact | shootable | contact box W,H | buster box | hitbox |
|---|---|---|---|---|---|---|
| normal | 0xCB | True | True | [20, 24] | [15, 14] | [24, 24] |

Contact damage 5 (1C:$85C3+0x89, file 0x3865C). I-frames: 48 frames: 1C:818D sets stun = (stun & $80) | $30 for the boss slot (X == $56) while $2F bit7 (meter on) is set; a hit while stun & $7F is nonzero does no damage but still uses up the shot. Render: on frames with stun bit1 set the body is replaced by the hit-flash record (hit_flash_frame).

### Anims (pair $14/$15; tile ids in the boss room)

| sub | frameset (file) | last phase | frames/phase | record ids by phase | tiles | palettes |
|---|---|---|---|---|---|---|
| $3A | $BD77 (0x2BD87) | 9 | 9 | 69 69 70 6F 6F 72 73 72 73 72 | 71 tiles, CHR banks $58/$59 | [2, 3] |
| $32 | $BD53 (0x2BD63) | 0 | 9 | 69 | 17 tiles, CHR banks $58/$59 | [2, 3] |
| $33 | $BD56 (0x2BD66) | 2 | 9 | 6A 6B 6A | 24 tiles, CHR banks $58/$59 | [2, 3] |
| $34 | $BD5B (0x2BD6B) | 11 | 3 | 6C 6C 6C 6C 6D 6E 6E 6D 6C 6C 6C 6C | 35 tiles, CHR banks $58/$59 | [1, 2, 3] |
| $35 | $BD69 (0x2BD79) | 2 | 9 | 70 71 70 | 19 tiles, CHR banks $58/$59 | [2, 3] |
| $39 | $BD74 (0x2BD84) | 0 | 9 | 78 | 2 tiles, CHR banks $59 | [2] |
| $36 | $BD6E (0x2BD7E) | 3 | 3 | 76 75 74 77 | 6 tiles, CHR banks $59 | [3] |
| $42 | $BC68 (0x27C78) | 5 | 3 | 22 23 24 25 26 end | 7 tiles, CHR banks $06 | [1] |

Hit flash: record $54 (0x2A62F, CHR bank 0x01, tiles $8A-$8E palette 1) replaces the body on stun-bit1 frames. Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON.

### Arena, boss-room CHR and palettes

- Napalm Man's room (screen 28): flat floor.
- Boss room: stage bank 0x06, section 14 (0x20 (section table $A950[14] of the stage bank; R1 documents the section format)), screen 28. Fight start: the intro shell (type $B3) is spawned from the stage object list on screen 28 (code $68) at (216, 0); see common.intro.
- Section CHR/palette entry 0xB9: stage bank 06 $A968+14 (file 0xC986) = $B3+stage; bank00 $809E + (($A968 & $3F) - 1) * 8 = $825E (file 0x26E): [BG palette flag, SP2 colours 1-3, R1 override, SP3 colours 1-3]; shared loader bank00 $8000.
- BG CHR: R0 = 0x98 (0x66010 (2 KB, BG $0000-$07FF)), R1 = 0x9A (0x66810 (2 KB, BG $0800-$0FFF)); stage bank $A980/$A981 (files 0xC990/0xC991) -> $EA/$EB; the boss-room record's R1 byte is 0 for all eight (no override).
- Sprite CHR: $00-$3F R2 ($EC) = bank $00 (0x40010, claimed per frame by Mega Man's record (bank $00, some poses $01)); $40-$7F R3 ($ED) = bank $06 (0x41810, weapon graphics bank bank01 $85F1[menu cursor] ($06 with the buster); the shared explosion tiles $59-$5F are identical in every weapon bank); $80-$BF R4 ($EE) = bank $58 (0x56010, claimed per frame by the boss's first record (record byte0)); $C0-$FF R5 ($EF) = bank $59 (0x56410, claimed by records whose first tile is >= $C0 (byte0 = $59), else $EE + 1 at the end of the frame).
- Sprite palettes: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 15 / 0F 0F 27 12. SP0/SP1 = fixed $D4B2 (file 0x3D4C2), loaded at stage start (SP0 = Mega Man, colours 2-3 follow the weapon; SP1 = white/skin, used by the bosses as palette 1). SP2/SP3 colours 1-3 come from the boss-room record (written to $0619-$061B and $061D-$061F and the $0638 mirror); colour 0 stays $0F.
- Standing y (origin): 176.

### Uncertainties

- Stage 6's object list has an extra match for the boss code at index 121 (screen 2, x 8), probably past the list end; the real spawn is screen 28.

## 7. Crystal Man (type $83)

### Behaviour

Stands (sub $24) until its anim leaves phase 0, faces the player, then jumps: dx >= $50 -> Y0 (yvel $06.ED, xvel $00.B8), else Y1 (yvel $05.A8, xvel $00.E2) (tables $A428-$A433). FAR jump: when falling, if no crystal ($84/$85) exists -> sub $25 (hover, no movement); at phase 8 tick 0 four bouncing crystals type $84 (shape $87, sub $27, t 240, directions 2, 6, 10, 14 = the diagonals, speed set $10 = 4.0); at tick 4 -> sub $24 and falls. NEAR jump: on the way down a random bit ($E6 + $E5) & 1 -> hover and fire one AIMED crystal type $85 (sub $26, 4.0). Up to 3 near hops in a row (v6). Landing: phase 2, after 8 frames -> sub $24.

### State machine

| state | handler | anim | does | next |
|---|---|---|---|---|
| 0 | 07:A290 stand/jump | $24 | phase > 0: face; Y by dx; set yvel/xvel; PC $A2D1 (far) or $A30B (near) | 1 / 2 |
| 1 | 07:A2D1 far air | $24 / $25 | falling and no crystals -> $25; probe $1C, wall $1E | 3 |
| 2 | 07:A30B near air | $24 / $25 | falling: random -> $25 aimed shot; probe $1C, wall $1E (turn) | 3 |
| 3 | 07:A394 hover | $25 | phase 8 tick 0: 4 x $84 (far) or 1 x $85 aimed; tick 4 -> $24 | 1 / 2 |
| 4 | 07:A359 landed | $24 phase 2 | 8 frames; near: up to 3 hops (v6) | 0 |

### Routines

- 0x83: 07:A290 (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $07) Crystal Man
- 0x84: type $84, 07:A434
- 0x85: type $85, 07:A28A

### Start (intro shell -> fight)

Shell type $B3 at screen 28 (216, 0) (0xB3 (spawn code $66, intro shell 0A:A2B3; t = stage 7)). Drop to y 176, pose anim 0x1F held at phase 21, meter fill 112 frames. Morph: type 0x83, sub 0x24, shape 0xCC, hp 28; AI from 07:A290 (type tables 1C:$88C3/$8993, AI bank 1C:$86C3 = $07).

### Projectiles

- **$84 Crystal (bouncing)** (type $84, 07:A434): 4.0 px/f diagonal; bounces off floors/ceilings (vertical probe $13) and walls (horizontal probe $1A) by flipping the dir bits; lives 240 frames; deleted when it hurts the player (1C:82B8). Speeds: 4.0 px/f. Shape 0x87 (contact box [10, 14], hitbox [4, 4]), contact damage 3, shootable False. Weapon table (nonzero): {'water_wave': '0x80', 'star_crash': '0x80'}. Anim $27.
- **$85 Crystal (aimed)** (type $85, 07:A28A): aimed (ECC2) 4.0 px/f, straight, no terrain (same straight mover as Gravity's shot). Speeds: 4.0 px/f. Shape 0x87 (contact box [10, 14], hitbox [4, 4]), contact damage 4, shootable False. Weapon table (nonzero): {'water_wave': '0x80', 'star_crash': '0x80'}. Anim $26.

### Key numbers

- **far_band**: 80 ($50)
- **far_jump**: yvel $06.ED (6.926), xvel $00.B8 (0.719) ($A42C/$A42E, $A430/$A432 Y0)
- **near_jump**: yvel $05.A8 (5.656), xvel $00.E2 (0.883) (Y1)
- **crystal_life**: 240 (t of type $84)
- **crystal_speed**: speed set $10 = 4.0 px/f (both crystal types)
- **near_hops**: 3 (v6 limit)

### Tables

| name | addr | file | values |
|---|---|---|---|
| jump PC/yvel/xvel by Y | 07:$A428 | 0xE438 | PC $A2D1 / $A30B; yvel $06.ED / $05.A8; xvel $00.B8 / $00.E2 |

### RNG, player conditions and player effects

- RNG: ($E6 + $E5) & 1 for the near-hop shot
- Player conditions: |dx| band; aimed crystal
- Player effects: none

### Hitboxes per state

none ($CC)

| state | shape | contact | shootable | contact box W,H | buster box | hitbox |
|---|---|---|---|---|---|---|
| normal | 0xCC | True | True | [18, 24] | [13, 14] | [20, 24] |

Contact damage 5 (1C:$85C3+0x83, file 0x38656). I-frames: 48 frames: 1C:818D sets stun = (stun & $80) | $30 for the boss slot (X == $56) while $2F bit7 (meter on) is set; a hit while stun & $7F is nonzero does no damage but still uses up the shot. Render: on frames with stun bit1 set the body is replaced by the hit-flash record (hit_flash_frame).

### Anims (pair $14/$15; tile ids in the boss room)

| sub | frameset (file) | last phase | frames/phase | record ids by phase | tiles | palettes |
|---|---|---|---|---|---|---|
| $1F | $BCC2 (0x2BCD2) | 21 | 5 | 43 43 43 43 44 44 49 49 49 49 4A 4A 4A 4A 4B 4A 4A 4B 4A 4A 4A 4A | 60 tiles, CHR banks $54/$55 | [1, 2, 3] |
| $24 | $BCFC (0x2BD0C) | 2 | 9 | 44 45 44 | 30 tiles, CHR banks $54 | [1, 2, 3] |
| $25 | $BD01 (0x2BD11) | 8 | 5 | 46 46 46 47 48 47 48 47 48 | 27 tiles, CHR banks $54/$55 | [1, 2, 3] |
| $27 | $BD0F (0x2BD1F) | 7 | 3 | 4E 4E 4E 4E 4F 50 51 52 | 5 tiles, CHR banks $55 | [2] |
| $26 | $BD0C (0x2BD1C) | 0 | 9 | 53 | 1 tiles, CHR banks $55 | [1] |

Hit flash: record $54 (0x2A62F, CHR bank 0x01, tiles $8A-$8E palette 1) replaces the body on stun-bit1 frames. Full per-sprite data (x, y, tile file offset, palette, flips) is in the JSON.

### Arena, boss-room CHR and palettes

- Crystal Man's room (screen 28): flat floor and walls (the bouncing crystals reflect off them).
- Boss room: stage bank 0x07, section 17 (0x20 (section table $A950[17] of the stage bank; R1 documents the section format)), screen 28. Fight start: the intro shell (type $B3) is spawned from the stage object list on screen 28 (code $66) at (216, 0); see common.intro.
- Section CHR/palette entry 0xBA: stage bank 07 $A968+17 (file 0xE989) = $B3+stage; bank00 $809E + (($A968 & $3F) - 1) * 8 = $8266 (file 0x276): [BG palette flag, SP2 colours 1-3, R1 override, SP3 colours 1-3]; shared loader bank00 $8000.
- BG CHR: R0 = 0x9C (0x67010 (2 KB, BG $0000-$07FF)), R1 = 0x9E (0x67810 (2 KB, BG $0800-$0FFF)); stage bank $A980/$A981 (files 0xE990/0xE991) -> $EA/$EB; the boss-room record's R1 byte is 0 for all eight (no override).
- Sprite CHR: $00-$3F R2 ($EC) = bank $00 (0x40010, claimed per frame by Mega Man's record (bank $00, some poses $01)); $40-$7F R3 ($ED) = bank $06 (0x41810, weapon graphics bank bank01 $85F1[menu cursor] ($06 with the buster); the shared explosion tiles $59-$5F are identical in every weapon bank); $80-$BF R4 ($EE) = bank $54 (0x55010, claimed per frame by the boss's first record (record byte0)); $C0-$FF R5 ($EF) = bank $55 (0x55410, claimed by records whose first tile is >= $C0 (byte0 = $55), else $EE + 1 at the end of the frame).
- Sprite palettes: 0F 0F 2C 11 / 0F 0F 20 37 / 0F 0F 20 2C / 0F 0F 20 1A. SP0/SP1 = fixed $D4B2 (file 0x3D4C2), loaded at stage start (SP0 = Mega Man, colours 2-3 follow the weapon; SP1 = white/skin, used by the bosses as palette 1). SP2/SP3 colours 1-3 come from the boss-room record (written to $0619-$061B and $061D-$061F and the $0638 mirror); colour 0 stays $0F.
- Standing y (origin): 176.

## Uncertainties (all bosses)

- Weapon ids 5 and A-C: named from R4's `mm5_weapons.json` (5 Super Arrow, A Rush Coil, B Rush Jet, C Beat). The pause-cursor -> weapon table bank01 $85E1 is 00 01 02 03 04 05 0C 00 06 07 08 09 0A 0B 0C 00.
- R3 ($ED) tiles: only the shared explosion (pair $12, tiles $59-$5F) uses quarter 1; those tiles are identical in every weapon bank ($04-$07, $44-$49), so the offsets given (bank $06) are safe.
- Records whose first tile is in $C0-$FF claim R5 directly; the generator assumes R4 = R5 - 1 for their $80-$BF tiles (true for every boss: each uses an aligned 2 KB pair).
- No emulator verification of timings; numbers come from code and tables.

