# Mega Man 1: the six Robot Masters (R3)

Data: `mm1_bosses.json`, which is generated from the ROM. It has the per-boss frames with tile offsets, hitboxes, damage rows, state machines, projectiles and room CHR/palettes. Intro: `MM1_INTRO.md`. Shared engine rules (entity pass, physics and probes, RNG seed, stage/room formats): R1's `MM1_FRAMEWORK.md` / engine notes. This file refers to them rather than repeating them.

**ROM:** `Mega Man (USA).nes`, SHA-1 2f88381557339a14c20428455f6991c1eb902c99, CRC32 5DED683E. UNROM, 8 x 16 KB PRG, CHR-RAM.

**Offsets:** file offsets include the 16-byte header (as in portraits/mm1.json).
- Bank n, $8000-$BFFF: 0x10 + n*0x4000 + (a - $8000).
- Fixed bank 7, $C000-$FFFF: 0x1C010 + (a - $C000).
- Addresses are written BANK:ADDR. The JSON holds decoded values and offsets only, never raw byte dumps.

**Stage order:** 0 Cut, 1 Ice, 2 Bomb, 3 Fire, 4 Elec, 5 Guts (`current_stage` $31; `game_mode` $AC = boss AI selector, set to the stage on boss-room entry).

**Weapon ids** (`current_weapon` $5F): 0 P (buster), 1 C (Rolling Cutter), 2 I (Ice Slasher), 3 B (Hyper Bomb), 4 F (Fire Storm), 5 E (Thunder Beam), 6 G (Super Arm), 7 M (Magnet Beam).

**Source:** decoded from the ROM, with mm1-plasticsmoke (`~/code/mega-mega-man/mm1-plasticsmoke`) as a map. Several of its labels are wrong; see "Label corrections". Every boss and projectile frame was rendered from the decoded data and looks right. Nothing was checked in an emulator.

## MM1 vs MM2 engine (for reuse)

| item | MM1 (address) | MM2 (address, from bosses/mm2_bosses.json) | verdict |
|---|---|---|---|
| entity arrays | 32 slots x $20 at $0400: anim $0400, flags $0420, frame $0440, xscr $0460, x $0480, xsub $04A0, xvel $04C0/$04E0 (px/sub), y $0600, ysub $0620, anim ctrl $0640, yvel $0660/$0680 (sub/px), timer $06A0, hp $06C0, ai $06E0 | 32 x $20 at $0400: type, flags, xscr $0440, x $0460, xsub, y $04A0, ysub, state $04E0, xvel $0600/$0620, yvel $0640/$0660, frame $0680, anim $06A0, hp $06C0, hitbox $06E0 | same shape, different order |
| boss slot | 1 | 1 | same |
| fight start | bank5 scroll_right (room descriptor top 3 bits 0) + controller 7:DB8C | boss_trigger_entrance 0F:C808, boss_init 0B:A451 | different code |
| drop / pose | spawn on the floor (y 180), one-shot intro anim, then idle = anim-1 | drop at 8 px/f from y 40 (0B:80D3), pose held at a fixed frame | different |
| hp fill | 7:F39B: +1 every 2nd frame (56 f), sound $18 every 8 f | +1 every 4th frame (112 f), sound $28 | different rate |
| AI dispatch | seq_step $3E >= 5 -> table at 7:EDAC[mode] -> per-boss handler, pushed return targets | 0B:8003 boss_ai_frame -> <boss>_phase tables | same idea |
| physics | 5:9BC4 vertical_collision: yvel -= 00.40, terminal -12, ground hold FF.40; walls 5:9DF1/9E6F | 0B:A14F: gravity 00.41, no tile collision unless asked (0B:A249 / A2D4) | MM1 closer to MM4's 0.25 (use en_gravity4-style) |
| contact damage | 5:A18B: body 4; other slots $FEBB[mode] | 0B:A52D, table 0B:A9B2 (8 8 8 4 4 4 6 4) | different values |
| weapon hit | 7:C8B2: table 7:FDEE[mode*8+w]; **0 = hit** (no deflect); iframes 7:C994 (30/63) | 0B:A59D: 0 = deflect; 18 iframes; Normal x2 | different |
| hit flash | renderer 7:D131 draws frame record $1A (Guts $75) when ($56 & 2) | renderer draws frame $18 when (frame & 2) == 0 | same idea |
| death | 7:CA2D: wait 32 f, orbs anim $5F, sounds $FF, $12 | 0F:C1F0 / 0B:9FD3 | different |
| RNG | random_mod 7:C5A0 (rng_seed mod n, repeated subtraction); seed update: R1 | rng_seed $4A, divide_8bit 0F:C84E | similar use |
| 8.8 divide | divide_16 7:C5AC | divide_16bit 0F:C874 (has a bug) | similar |
| aim | proportional_velocity 7:F8C6 (dominant axis full speed, other scaled) | calc_velocity_toward_player 0B:A38C | similar |
| y velocity sign | + = up | + = up | same (MM6: + = down) |
| facing | flags bit6 = facing right; bosses also keep $43 bit6 | flags bit6 = facing right | same |

**Reuse:** the frame-level ideas (slot 1, y-up velocities, facing bit, pushed state tables) map directly. The code and tables do not: there is no MM2 routine to reuse as-is. Each boss needs a new `mm6_boss1_<stage>.c` on `mm6_enemies_ai.h`, as was done for the MM2-MM5 bosses.

## Common boss engine

### Entry and controller (7:DB8C)

- **Room entry:** bank5 scroll_right. When the new room descriptor (stage bank $8C71 + screen) has its top 3 bits clear:
  - hit_flash_palette runs, palette_timer $48 = 72, seq_step $3E = 1, seq_frames $3C = $70, `game_mode` = stage.
  - Music $0D ($0B Wily).
  - Scripted walk-in: `demo_input` = $9380[stage] (Bomb $20 Down, Elec $10 Up, others 0), `demo_flag` $A6.
  - palette_tick 7:D60A: when the timer expires, seq_step 1 -> 2.
- **Doors:** on the corridor screen $9F02[stage] the boss BG palette row ($9F0D + stage*16) is loaded and door 1 opens. Door 2 opens at screen $9EF7[stage].
- **Boss screens:** Cut 23, Ice 23, Bomb 23, Fire 19, Elec 23, Guts 18.
- **Phase 2:** seq_frames counts to 0, then boss_door_open_3 closes the door. The boss spawns:
  - velocity row $C4 (yvel FF.C0, xvel 0); init_entity_slot copies the player's screen
  - hp 0
  - anim 7:ED91[mode] = $1C $20 $1E $22 $24 $26
  - x 7:ED9A = 192; y 7:EDA3 = 180 (Guts 176)
  - flags $17, $0441 += 1, $3F = 94, $2F = 1
  - Cut also queues sound $26.
- **Phase 3:** no boss physics.
  - Bomb: at $0441 == $3C, tosses a bomb (record 12, yvel 3.30, $44++).
  - hp fill runs when $3F < $3A. DEC $3F each frame.
  - When $0441 == 0 (the intro anim wrapped): phase 4, anim id - 1 (idle).
- **Phase 4:** boss_hp_fill_tick 7:F39B each frame:
  - +1 hp every even frame up to 28; sound $18 every 8 frames.
  - Once full, it queues $FE every even frame. Bank04 code reads $FE as "clear SFX channels, keep music"; R4 to confirm.
  - DEC $3F; at 0 -> phase 5.
- **Phase >= 5:** `demo_flag` 0. Dispatch through 7:EDAC with Y = (seq_step - 5)*2. Each handler runs its own pre-dispatch, then the state.

### Physics and probes

Bank5; R1 has the details.
- `step_y_velocity`: y -= yvel.
- Gravity (flags bit4): yvel -= 00.40, terminal F4.00. Tile probes only run with flags bit0. A landing snaps to the tile top - hh; a ceiling hit snaps below and sets yvel FF.40.
- After a move:
  - $2A = 1 means the wall probe hit (probe_tile_vertical 7:CB6F).
  - $2B = 1 means landed or hit the ceiling; $FF means it left the screen vertically (probe_tile_horizontal 7:CC2D).

### Boss helpers (fixed bank)

- boss_update_facing 7:EDC2: $43 bit6 = facing.
- boss_face_player 7:EDD5: sets the sprite flip and returns |dx| from the x pixels only.
- boss_walk_tick 7:EDF8 / boss_walk_no_face 7:EDFB:
  - x moves by $43 bit6 with $04C1/$04E1
  - then position_writeback 5:98D8 and vertical_collision
  - returns A = $2B
- spawn_boss_projectile 7:EE17 / _at 7:EE27:
  - 7-byte records at 7:EE98 (file 0x1EEA8): anim, flags, frame, yvel sub, yvel px, dy, dx
  - x = boss x +- dx by facing
  - x speed from entity_xspeed_by_anim 7:C53D (bank6 $8644 -> $864A -> $863A, packed hi = sub, lo = px)
  - slots are searched from $10
- boss_anim_hop 7:EF16 / boss_turn_hop 7:EF36: turn away, yvel 1.40 up, xvel 1.20.
- Utilities:
  - proportional_velocity 7:F8C6: Y sign from the caller's carry
  - random_mod 7:C5A0, divide_16 7:C5AC (X:Y / A -> 8.8)
  - find_entity_by_anim 7:C586, find_free_slot 7:C576
  - load_velocity_row 7:F533 (rows 7:F54C)

### World freeze

$06A1 (slot 1's timer) is the world-freeze counter for refills and teleports (inc_entity_timers 7:C465). All AIs skip their state while it is nonzero, except Elec Man, who does not check it in his normal path (a quirk).

### Damage (7:C8B2 shot_vs_enemy_collision)

- **When:** only while seq_step >= 5 and boss_iframes $56 == 0.
- **Damage** = 7:FDEE[mode*8 + weapon] (file 0x1FDFE).
- **A 0 entry is still a hit:**
  - iframes start
  - spark: anim $19, raised by $C989[stage] = 4 0 0 8 0 4
  - sound $1B, and the shot is consumed
  - Cut and Elec flinch
  - There is no deflect.
- **Iframes** (7:C994, file 0x1C9A4): Cut 63, Ice 30, Bomb 30, Fire 30, Elec 63, Guts 30. While they run, shots pass through the boss.
- **Difficulty:** no scaling.
- **Ice Slasher:** its freeze applies only when seq_step == 0, so it never freezes a boss.
- **Super Arm:** the thrown block hits through shotcoll_guts (slots 5-7) with column 6.

| boss | P | C | I | B | F | E | G | M | weakness |
|---|---|---|---|---|---|---|---|---|---|
| Cut | 3 | 1 | 0 | 2 | 3 | 1 | **14** | 0 | Super Arm |
| Ice | 1 | 2 | 0 | 4 | 1 | **10** | 0 | 0 | Thunder Beam |
| Bomb | 2 | 2 | 0 | 1 | **4** | 2 | 0 | 0 | Fire Storm |
| Fire | 2 | 2 | **4** | 1 | 1 | 1 | 0 | 0 | Ice Slasher |
| Elec | 1 | **10** | 0 | 2 | 1 | 1 | 4 | 0 | Rolling Cutter |
| Guts | 2 | 1 | 0 | **10** | 2 | 1 | 1 | 0 | Hyper Bomb |

This is `bosses[].dmg1`, the framework agreement: indexed by `$5F` 0-7 for `Mm2Boss.dmg1[8]`. hp = 28.

### Contact damage (5:A18B player_contact_service)

- **Boss body:** always 4, only when seq_step >= 5 and player i-frames $55 == 0. Knockback is away from $43.
- **Other slots in a fight:** 7:FEBB[mode] (file 0x1FECB) = Cut 4, Ice 10, Bomb 4, Fire 4, Elec 10, Guts 4.
- **Player after a hit:** state 3 (knockback), 111 i-frames.
- **Overlap test** (hitbox_overlap_test 7:C9BE): bx-hw <= px+7, bx+hw >= px-7, by-hh < py+11, by+hh >= py-11.
- **Hitboxes:** [hw, hh] from 7:FAB5 / 7:FB83 by anim id (file 0x1FAC5 / 0x1FB93).
- **Projectiles:** no boss projectile has flags bit2, so none can be shot.

### Reactions (bank5 $99BB by anim id; reason $53)

- **Reason codes:** 0 one-shot anim ended, 1 left the screen, 3 wall ($2A), 4 vertical ($2B), 5 took a hit.
- $27 bomb: see Bomb Man.
- $32 rock: see Guts Man.
- $36 Fire wave -> $37: see Fire Man.
- $4C-$53 Thunder Beam stepping: see Elec Man.
- $39 shrapnel -> dust $54.
- Default: despawn.

### Hit flash and death

- **Hit flash:** in the renderer 7:D131 / draw_entity 7:D16E, slot 1 with $56 != 0 does DEC $56. On frames where ($56 & 2) is set it draws frame record $1A (Guts: $75) instead of the boss (`hit_flash_frame` in the JSON).
- **Death** (7:CA2D):
  - animate_wait 32 frames
  - death orbs anim $5F, sounds $FF then $12
  - orb entity type $44 in slot $1F at (128, 40), flags $13
  - the boss is hidden
  - In a Wily rematch (mode != stage): +10 x 1000 points and the warp item.

### Anims and CHR

- **Anim directory:** bank6 $8186 + anim*2 -> [last<<4 | rate, frame ids]. Each state lasts rate+1 frames.
- **Frame records:** $8000 + f*2 -> [count, layout, (tile, attr)*]. Layout $82AA -> position codes; y $833A[code], x $843A[code], flipped x $853A[code] (= -x-8). Sprites are drawn facing left.
- **Anim ctrl $0640:** the hi nibble is a variant added to the anim id while drawing; the lo nibble is the frames left.
- **Sprite CHR:** pattern table $0000, 16 pages of 16 tiles.
  - Stage start: pages from the stage bank bulk list $8D00 (load_stage_chr 7:C75B).
  - Every room transition: chr_stream_column_step 7:C6C4 streams pages 8-C from the room's column record ($8D40[screen] -> $8D80 + n, 5 packed refs). This takes 40 steps of 32 bytes, one per frame.
  - Step 40 (the 41st) writes SP2/SP3 colours 1-3 from bytes 5-10.
  - The boss room's pages are therefore in place before the fight.
  - Tiles $D0-$FF are bank2 $B800, bank0 $B600 and bank2 $9700 for every stage.
  - Packed ref: bits 7-2 = page ($8000 + page*$100), bits 1-0 = bank.

| stage | screen | column rec | pages 8-C (bank:addr) | SP2 | SP3 |
|---|---|---|---|---|---|
| Cut | 23 | 66 | 0:9800 0:9900 0:9A00 0:9B00 2:9100 | 0F 30 15 0F | 0F 30 26 0F |
| Ice | 23 | 33 | 0:A800-AB00 2:9100 | 0F 20 21 0F | 0F 30 26 0F |
| Bomb | 23 | 44 | 0:A000-A300 2:9200 | 0F 27 15 0F | 0F 30 26 0F |
| Fire | 19 | 33 | 0:A400 0:A500 0:A600 2:9600 2:9000 | 0F 20 15 0F | 0F 27 15 0F |
| Elec | 23 | 44 | 0:AC00-AF00 2:9400 | 0F 27 15 0F | 0F 30 26 0F |
| Guts | 18 | 33 | 0:9C00-9F00 1:BE00 | 0F 27 15 0F | 0F 37 27 17 |

SP0/SP1 = 0F 2C 11 0F / 0F 20 38 0F (stage block $8CB0). The JSON `room.chr_pages` gives all 16 pages per boss, and every sprite's `tile` (PRG file offset) and `chr_src`.

## Cut Man (stage 0; handler 7:DC8B, table 7:DFC0)

**Behaviour:**
- Walks at the player when far away (|dx| >= 64).
- Jumps at the player over one of three RNG-chosen distances.
- Throws the Rolling Cutter, a boomerang, from stances or in mid-air.
- Flinches (hops) when hit.

**Pre-dispatch:**
- iframes >= $1F: hit react (anim $57 hop, then seq_step $0E).
- While the cutter is out ($44 != 0): anim ctrl $12 shows the armless variant (+1).
  - The cutter turns at y < $18 / >= $D8 or x < $18 / >= $E8 ($44 = 2, speed 2.60).
  - Returning, every 4th frame: speed += 4/256 and it re-aims at the boss.
  - Caught within 8 px on both axes: hidden, $44 = 0.
- World freeze check.

**States** (seq_step):
- 5 retarget: |dx| >= 64 -> 6. Otherwise 7 if level with the player or the player is airborne (anim $09), else 24.
- 6 walk: anim $3F, 1.20 px/f. A wall -> 7.
- 7 jump: anim $41, yvel 6.40.
  - random_mod 6 picks the class: odd = far (dx+32, state 12); 0/4 = mid (dx, state 9); 2 = short (dx-32, state 8).
  - xvel = |adjusted dx| / 50 (divide_16; tables $DFEA / $DFED).
- 8: if random_mod 3 is even and the cutter is home -> 16 ($3F = 8), else 14.
- 9: -> 10, or 18 ($3F = 18).
- 10 descend: landing -> 11. |dx| >= 14 -> 5. Close: re-hop (4.E0 up, 0.C0) or -> 20 ($3F = 18).
- 11: landing -> 5.
- 12: -> 13, or 22 ($3F = 21).
- 13: landing, rng bit0 -> 5 / 14.
- 14 settle: landing:
  - cutter away -> 5
  - not level with the player and the player is grounded -> 24
  - otherwise the throw stance (anim $43, x 0) -> 15
- 15 throw: at $0441 == $10, spawn record 6 aimed at 2.60 px/f from boss y-10, $44 = 1, sound $25. Anim wrap -> 5.
- 16-23: airborne throw pairs (count $3F, anim $43, throw at $10, landing -> 24 or $DF47 = 14 / 10 / 5 / 5).
- 24 wait: anim $46, $3F = 63, x 0, sound $26. Once the timer and height condition holds and the cutter is home -> throw.

**Numbers:**
- hp 28, iframes 63
- hitbox 8x12 in every state; cutter 6x6
- contact 4

**Anims** (+1 = armless):
- idle $1B (frames 22 24, 9 f), intro $1C (22)
- walk $3F/$40, jump $41/$42, throw $43/$44, wait $46/$47, flinch $57/$58
- cutter $45 (69-6C, 5 f each)

## Ice Man (stage 1; 7:E111, table 7:E2A2)

**Behaviour:**
- Walks to the next of four waypoints: 7:E2C8 = 208, 168, 128, 168.
- Creeps, then hops.
- Fires the Ice Slasher on the rise, during a hover with gravity off, and on the way down.
- Gets faster each cycle (counter $44, up to 9; q = $44/3).
- Deterministic (no RNG). No hit reaction.

**States:**
- 5: anim $3B, 1.20 px/f, face the waypoint.
- 6: within 2 px -> anim $3C + ctrl $1F, xvel 0.10.
- 7: creep until ctrl == 0.
- 8: hop, yvel 4.DF, face the player.
- 9 / 11 / 13: falling past y 148 / 164 / 180 ($E1EB): yvel $E2DC[q] (FF.60, FF.50, FF.2C, FE.E0), gravity off.
- 10 / 12 / 14 / 17 / 19 / 21: fire record 5 at xvel $E2CC[q] (1.60, 1.80, 2.00, 2.E0), ctrl $26, sound $2A.
- 15: hover $E2D8[q] (48, 46, 38, 27) frames.
- 16: negate yvel.
- 18 / 20: rise until y < 165 / 149.
- 22: gravity on, yvel 2.C0.
- 23: landing -> $44++, next waypoint -> 5.
- States 14-16 run no physics.
- $E2D4-E2D7 are not referenced.

**Numbers:**
- hp 28, iframes 30
- hitbox 8x12; shot $3A 4x4
- contact 4 (body), 10 (shot)

**Anims:** idle $1F (39), intro $20 (37 37 38, 9 f), walk $3B, stance $3C, variant $3D, fire $3E; shot $3A (67 68).

## Bomb Man (stage 2; 7:DFF0, table 7:E0ED)

**Behaviour:**
- Hops (three variants) and lobs volleys of 1-3 Hyper Bombs.
- A bomb bursts on landing into 12 shrapnel pieces.
- Leaps away when the player comes within 48 px.
- No hit reaction.

**States:**
- 5: face the player; rng bit0 picks the variant (table $E03B):
  - v0: state 13, anim $28, x 2.90, y 7.60
  - v1: state 22, anim $29, x 1.09, y 5.B0
  - v2 (leap away): anim $2A, x 1.09, y 5.B0, used by state 14
- 13 / 22: landing: anim $1D, x 0.
- 12 / 21 roll: random_mod 6 -> 1 throw (odd), 2 throws (0/4) or 3 throws (2).
- Windup: anim $2B + ctrl $1F.
- Throw: record 0 with xvel = (|dx|-24 if that is >= 0, else |dx|) / 51; $44++.
- Land/throw states wait for $44 == 0.
- 6 / 15: wait for the bombs.
- 14: leap away.
- Guard: |dx| < 48 in 7-12 / 16-21 -> 5.

**Bomb** (record 0):
- anim $27 (5A), 8x8, yvel 5.B0, gravity, contact 4.
- Reaction $27: DEC $44. If seq_step >= 5, a 12-way burst of anim $39 (flags | $0A), direction tables 7:F88A/F896/F8A2/F8AE/F8BA, sound $12.
- A full slot table silently drops pieces.
- Shrapnel $39 (8x8) -> dust $54.

**Intro:** at phase 3 tick $3C, record 12 tosses a bomb up with no contact. That is why intro states 4-5 (frame $30) show him without a bomb.

**Numbers:**
- hp 28, iframes 30
- hitbox 8x12
- contact 4

**Anims:** idle $1D (57), intro $1E (57 57 58 58 30 30, 13 f), jumps $28/$29/$2A, windup $2B/$2C.

## Fire Man (stage 3; 7:E2E4, table 7:E41C)

**Behaviour:**
- Keeps |dx| at 95-96: walks away below 95 and toward at 97 or more.
- In range, fires Fire Storm waves.
- A wave $37 passing within 8 px of the player's x leaves a ground flame (record 4) at the wave's x, boss y+4. There is only one flame; it is moved.
- When hit (iframes == $10) he fires at once (state 7).

**States:**
- 5 pace: anim $34, 1.20 px/f. In the band -> 7. A wall -> face the player -> 6.
- 6: walk until |dx| >= 97 or a wall -> 5.
- 7: anim $35, record 1, $44 = 63, despawn the old flame.
- 8 / 10 / 12 / 14 hold: the first 15 frames run unconditionally. After that, leaving the band -> 5; otherwise count down -> fire (9 / 11 / 13 / 15).
- 16: anim $33 at $44 == 0. Resets on leaving the band or on any controller input.

**Wave:** record 1, anim $36 (64 65 66, 8 f), 8x16, 0.125 px/f. Reason 0 -> anim $37 at 5.0625 px/f, sound $2D.

**Ground flame:** anim $38 (5F 5E 5E x4, 11 f), 8x8.

**Numbers:**
- hp 28, iframes 30
- hitbox 8x12
- contact 4

**Anims:** idle $21 = intro $22 (3F 3E 3E, 9 f), $33 (3F 3F 3E), walk $34 (42 44 43 44, 7 f), fire $35.

## Elec Man (stage 4; 7:E434, table 7:E55A)

**Behaviour:**
- Runs at 2.00 px/f between the positions 7:E550 = 176, 128, 48, 128.
- Stops and fires the Thunder Beam: 5 pieces, 10 contact damage.
- Jumps (1.E0 x, 4.00 up) at walls or when the player newly presses B. In the air, B makes him fire.
- Flinch hop when hit (iframes >= $1F, anim $59).
- 1 in 4 jumps face away (rng & 3 == 0).

**States:**
- 5 guard (anim $48): within 3 px -> 6; a wall or B -> 9.
- 6: halt, anim $49 + ctrl $1F.
- 7: records 7-11, $44 += 5, sound $1E.
- 8: wait for $44 == 0, then the next position.
- 9: leap (anim $4B).
- 10: landing -> 5; B -> 11.
- 11-13: air shot; x halts on landing.
- 14: flinch.

**Beam:**
- Records 7-11: anims $4C-$50, frames $40/$30/$20/$10/$01, dy -4/+8/-4/-20/-20, dx 20/24/28/36/44, xvel 1.50.
- Stepping, in reaction $4C-$53 (plasticsmoke "react_pickup"), on reason 0 (each anim is 5 states x 2 f):
  - x +-= $9AF4 = 29 33 33 29 25 29 29 29 (+$50 sub facing right)
  - y += $9AFC = -4 -24 0 28 16 -12 -4 -4
  - anim = $9B04 = 51 52 53 4D 4E 4F 50 51
  - Off screen: DEC $44.
- Hitboxes: $4C 4x8, $4D 8x4, $4E 4x8, $4F 4x8, $50 4x8, $51 8x4, $52 8x4, $53 4x8.
- Quirk: touching a piece with the Rolling Cutter selected scatters the pieces and still deals 10.

**Numbers:**
- hp 28, iframes 63
- hitbox 8x12
- contact 4 (body), 10 (beam)

**Anims:** idle $23 (49), intro $24 (47 47 48, 9 f), guard $48 (4A 4B, 7 f), fire $49/$4A, leap $4B, flinch $59.

## Guts Man (stage 5; 7:E56E, table 7:E6CA)

**Behaviour:**
- Leaps. Every landing shakes the screen and stuns a grounded player.
- After the first leap a rock drops from the ceiling. He catches it and throws it aimed at the player.
- The rock splits into 4 fragments when it hits.
- Then one of three leap patterns.
- No hit reaction.

**States:**
- 5: anim $30, ctrl $1F (15-frame crouch), yvel 4.30 -> 25.
- Air tick (shared by the airborne states):
  - no movement while ctrl != 0
  - moves 3 frames in 4
  - xvel 1.09
  - landing: DEC seq, anim $25, shake $20 (32 f), sound $28
- 25: anim $2D, ceiling rock: record 3 at y $20, frame $19 (unless boss y == 192, which never happens). $44++.
- 24: wait for $44 == 0 (the rock is caught); anim $2E, ctrl $1F; wait for the shake to end.
- 23: ctrl == 0: throw record 2 at 4.00 px/f aimed at player y+12 from boss y-24.
- 22: wait for $44 == 0; random_mod 3 -> 5 / leap toward (15) / leap away (21).
- Chains:
  - 15 -> 14 rehop -> 13 -> 12 rehop -> 11 -> 10 (bit0: 5, or leap away 9 -> 8 -> 7 -> 6 -> 5)
  - 21 -> 20 (bit0 = 1 -> 5, else 19 -> 18 -> 17 -> 16 -> 5)
  - Every landing waits for the shake to end.

**Rock:**
- anim $32 (5B), 14x14, contact 4.
- Ceiling rock (record 3): flags $18, has no contact.
- Reaction $32: DEC $44. With flags bit3 (the ceiling rock): despawn. Otherwise 4 fragments (anim $56, 4x4) from place_block_quarter 7:F826:
  - x +8/+24/+8/+24, y +8/+8/+24/+24 from the rock origin
  - xvel px 4 4 3 3, yvel px 2 0 2 0

**Quake stun** (player effect):
- While shake_timer $20 != 0, the NMI (7:D4A8) shakes the screen.
- On odd shake frames it sets the player's flags low nibble to 2. That is player special state 2:
  - anim $13, 6 states x 8 = 48 frames
  - yvel 00.E0 hop, x 0.125 px/f
- It is skipped when the player's anim is $09 (airborne) or $6F, so only a grounded player is stunned.
- plasticsmoke calls this "palette 2".

**Numbers:**
- hp 28, iframes 30
- hitbox 16x16 in every state
- floor y 176
- contact 4

**Anims:** idle $25 (4F 50, 15 f), intro $26 (4F), land $2D, hold $2E, throw $2F, leap $30/$31.

## Label corrections (mm1-plasticsmoke)

- $2A is the wall flag and $2B the landed/vertical flag; the labels have them backwards. Reaction reasons 3 and 4 are swapped to match.
- Anims $4C-$53 ("pickups") are Elec Man's Thunder Beam pieces.
- $36 ("hyper bomb") is Fire Man's wave, and $38 is the ground flame.
- The NMI "palette 2" during the shake is the player stun (special state 2).
- $06A1 is the world freeze, not a stun.
- Ice Man's flags bit4 clear means gravity off.

## MM6 mapping

- MM6 boss index k = 32 + stage (F, MM1_FRAMEWORK.md section 0).
- `Mm2Boss.dmg1` = `bosses[].dmg1`. hp 28 (the MM6 bar draws hp+1). Iframes = `invincibility_after_hit` (63 for Cut/Elec, 30 for the rest).
- 0 damage still counts as a hit in MM1. en_boss_hits' MM1 arm should not treat 0 as a deflect if it is to be faithful.
- AIs: new `mm6_boss1_<stage>.c`, with the body holding body and projectile anims by MM1 anim id (sprite_types + projectile_sprite_types).
- MM1 y velocities are + = up, so negate them for MM6. MM1 gravity 0.25 px/f² is the same magnitude as en_gravity4. The terminal speed is -12, not 7.

## Uncertainties

- Nothing was checked in an emulator. The frames were rendered from decoded data and look correct.
- $FE, queued after the hp fill: read as "clear SFX, keep music" from bank04; R4 to confirm.
- The scripted walk-in direction for Bomb (Down) and Elec (Up) depends on how those rooms are entered (R1/R2).
- Some sub-states are summarised in the JSON rather than given as exact branch targets:
  - Cut 16-24 conditions
  - Bomb 7-11 / 16-20
  - Elec 11-13
- The stun hop and drift values come from the player special-state tables and were not timed.
- Ice Man $E2D4-E2D7 looks unused.
