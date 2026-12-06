# Mega Man 2 Robot Master boss fights (for MM6)

Implementation notes for re-creating MM2's eight Robot Master fights in Mega Man 6's engine. Machine-readable companion: `mm2_bosses.json` (same numbers, plus every sprite frame in the enemy-JSON format, ready for a generator like `../enemies/gen_enemy_data.py`). Source: the labelled MM2 disassembly (`mm2/src`), with sprite/CHR/palette/damage data read from the ROM. Only offsets, numbers and colour indices are recorded; read graphics and tables from the player's ROM.

Stage/boss order (boss_id = stage index): 0 Heat, 1 Air, 2 Wood, 3 Bubble, 4 Quick, 5 Flash, 6 Metal, 7 Crash.

## Conventions

- **file_offsets**: every 'file'/'tile'/'file_offset' value is a byte offset into Mega Man 2 (USA).nes INCLUDING the 16-byte iNES header (same as the enemy JSONs). Bank n ($8000-$BFFF) = 0x10 + n*0x4000 + (addr-$8000); fixed bank $0F ($C000-$FFFF) = addr + 0x30010; bank0B = addr - $8000 + 0x2C010; bank0E = addr - $8000 + 0x38010; bank0A = addr - $8000 + 0x28010.
- **speeds**: whole.sub hex (sub/256 px) per frame plus decimal px/frame. MM2 y velocity positive = UP (physics does y -= y_vel). x velocity is a magnitude applied in the facing direction (flags bit6 set = facing/moving RIGHT).
- **gravity**: flags bit2: y_vel -= (gravity_sub_lo+1 : gravity_sub_hi) after moving each frame = $00.41 (0.254 px/f^2) normally; see Bubble Man for water.
- **positions**: x = pixel within the screen (0-255) + screen byte; y = pixel 0-239; (x,y) is the object's centre/origin. Boss room = one screen; the camera is locked on it.
- **timers**: frames at 60 Hz.
- **hitbox**: [w,h] centred on (x,y), from the MM2 contact range of the behaviour (hitbox) index: player is hit when |dx| < range_x and |dy| < range_y (contact_damage_range_x_tbl $D4E4 / _y_tbl $D584 row 0, 32 entries per row); hitbox = 2*(range_x-6) x 2*(range_y-8) (player hurt box 12x16). Weapon tests use rows 1-4 (row = weapon_range_offset_tbl $D4DF[shot's ent_weapon_type]/32), compared between shot centre and boss centre.
- **frames**: sprite frames use the enemy-JSON format: frames.sequence = one entry per anim_id: {anim_id, frame_id, duration (= ticks+1 frames when free-running), sprites:[{x,y,tile,chr,palette,hflip,vflip}]}. x,y = offset of the 8x8 sprite's top-left from the object origin (OAM y; NES shows it one line lower); tile = file offset of the 16-byte 2bpp tile; chr = MM2 sprite tile number; palette 0-3 indexes room.sprite_palettes. Drawn facing LEFT; facing right: toggle hflip and x' = -x-8 (spr_flip_x_tbl bank0A $8600). frame_id 0 / end=true = the renderer deletes the object. Boss (slot 1) types use sprite_def_ptr_lo/hi $F900/$FA00 and spr_frame_ptr_lo/hi bank0A $8000/$8200; projectiles (slots $10-$1F) use sprite_def_ptr_lo_wpn/hi_wpn $F980/$FA80 and wpn_frame_ptr_lo/hi $8100/$8300 - the same type number means different pictures in the two tables. Renderer: render_entity_normal $CDE7 / render_weapon_normal $CEF9 (bank0F): each frame anim_frame++; when it exceeds ticks, anim_frame=0 and anim_id++ (wraps to 0 after max_anim_id). Boss AIs mostly force/hold anim ids (see anim_usage).
- **weapon_names**: buster, atomic_fire_full/uncharged/mid, air, leaf, bubble, quick, time_stopper, metal, crash (MM2 weapon ids P,H,A,W,B,Q,F,M,C = 0..8)

## Common boss engine (all eight)

- **boss_slot**: The boss is entity slot 1 (boss_* aliases: type $0401, flags $0421, x_screen $0441, x $0461, x_sub $0481, y $04A1, y_sub $04C1, ai_state $04E1, x_vel $0601/$0621, y_vel $0641/$0661, anim_frame $0681, anim_id $06A1, hp $06C1, hitbox index $06E1). boss_phase $B1, boss_action_timer $B2, boss_id $B3 (= stage 0-7), boss_hit_flag $B4, boss_hit_timer $05A8, work vars $05A7/$05A9, boss_hit_count $05AA (death trigger). Boss sprite = boss_type, changed by boss_set_sprite bank0B $A10C (type, anim_id=0, anim_frame=0).
- **ai_entry**: bank0F process_sound_and_bosses $C5A9 -> bank0B boss_ai_frame $8003 every frame while boss_phase != 0: Time Stopper check (below), then enemy_ai_dispatch via enemy_ai_routine_lo/hi[boss_id] -> <boss>_ai, which does dex and jumps through <boss>_phase_lo/hi, so table entry n-1 = boss_phase n. boss_phase >= $80 -> enemy_ai_fallback (death).
- **fight_start**: boss_trigger_entrance (bank0F $C808) runs when the room transition scrolls onto the stage's last screen (stage_max_screen_table bank0E $906F: 23,21,23,21,23,19,21,19): boss_id = current_stage, boss_init (bank0B $A451): x=200 ($C8), y=40 ($28; Wood 48), x_screen=nametable, flags $83 (bit7 active, bit1 shootable, bit0 hurts player; bit6 clear = facing left), type = boss_default_type, hitbox index = boss_default_screen ($01; Air/Wood $09), x_vel 0, y_vel $F8.00 (falls 8 px/frame), hp 0, phase 1. Then boss_fight_frame ($C80C loop) runs whole game frames with controller input forced to 0 until boss_phase >= 2: the player cannot move or shoot during the drop and HP fill.
- **entrance**: boss_entrance_ai bank0B $80D3 (phase 1, shared by all 8). ai_state 0: boss_floor_collision_check (bank0B $A249) with half extents boss_entrance_probe_x_tbl $813E / _y_tbl $8146 (Heat 9,12; Air 12,16; Wood 15,16; Bubble 10,12; Quick 9,12; Flash 9,12; Metal 8,12; Crash 8,12) probing both feet corners (x +- half_x, y + half_y); while no floor: anim_id/frame held 0 and boss_apply_movement_physics (falls 8 px/f, no gravity). On floor: y snapped to the tile top - half_y, y_vel 0, ai_state 1. ai_state 1: the sprite animates freely; when anim_id reaches enemy_state_transition[boss] ($814E: Heat 15, Air 15, Wood 11, Bubble 5, Quick 9, Flash 7, Metal 5, Crash 3) it is held there (anim_frame 0) and HP +1 every 4th frame (frame_counter & 3 == 0) with sound $28 until 28. Then boss_activate_phase $80F9: phase 2, action timer 0, ai_state 0, boss_set_sprite(boss_active_sprite_tbl $8156: $51,$67,$6D,$61,$55,$5C,$64,$6A). HP fill = 28*4 = 112 frames after the pose is reached.
- **movement**: boss_apply_movement_physics bank0B $A14F: boss_contact_damage_check; y -= y_vel (clamped to <= 240); if flags bit2: y_vel -= gravity; x += / -= x_vel by facing bit6; on-screen x clamped to 8..248. No tile collision unless the AI calls boss_floor_collision_check ($A249: probes x+-temp_01 at y-+temp_02 depending on y_vel sign; on solid snaps y to the tile edge, and with gravity on sets y_vel to $FF.C0) or boss_wall_collision_check ($A2D4: probes x+-temp_01 at y on the facing side, snaps x, then does the floor check; temp_03 = wall hit). Solid tile types for bosses: tile_solidity_table $A345 = types 1,3,5,6,7,8 (solid, spike, conveyors, ice, door).
- **contact**: boss_contact_damage_check bank0B $A52D: skipped while game_substate == 0, boss_state_flag != 0 (death), the player is off-screen vertically, or invincibility_timer != 0. If |player_x - boss_x| < range_x[idx] and |player_y - boss_y| < range_y[idx] (row 0, idx = $06E1): player HP -= boss_contact_damage_table[boss] ($A9B2: 8,8,8,4,4,4,6,4; NOT scaled by difficulty), knockback away from the boss (player_damage_knockback $D332), death if HP <= 0.
- **weapon_hit**: weapon_boss_collision_check bank0B $A59D: checks player shot slots 9,7,5,3 on odd frames / 8,6,4,2 on even frames (only flags bit7 and bit0 set). First overlap -> weapon_handler_ptr_lo/hi[current_weapon] ($A930). Each handler: if boss_flags bit3 (shield) or the table value is 0 -> deflect (sound $2D, the shot bounces/turns into a harmless debris type, temp_02=2); value $FF -> boss_restore_full_hp $A91B (HP = 28, shot removed); else damage = value (x2 on Normal via weapon_difficulty_scale $A938, as-is on Difficult), sound $2B, temp_02 = 1, boss_hit_flag++, HP -= damage (<= 0 -> 0 and carry set = killed). Atomic Fire: Heat Man always heals; else ent_state < 2 -> buster value, == 2 -> 3x buster value, > 2 -> atomic table. Most bosses then (in <boss>_update_with_sound) skip the weapon check entirely while boss_hit_timer != 0 and set boss_hit_timer = $12 (18 frames) when temp_02 == 1 -> 18 frames of invulnerability after a damaging hit (deflected hits do not start it). Bosses with their own hit response are described in their sections.
- **hit_flash**: render_begin_oam_write (bank0F): for slot 1 while boss_hit_timer != 0, frames where (frame_counter & 2) == 0 draw frame id $18 (spr_frame_ptr table; per-boss decode in hit_flash_frame) instead of the animation frame; boss_hit_timer is decremented by the renderer each frame (so the 18-frame timer is both the flash and the invulnerability).
- **time_stopper**: boss_ai_frame: while game_mode bit0 is set (player's Time Stopper running) boss_spawn_check runs INSTEAD of the AI: anim_frame forced 0 (frozen), only contact damage is checked. If current_weapon == 6, slot 2 active and boss_phase >= 2: Flash Man -> HP set to 28 every frame (immune); others: boss_spawn_timer++ and every enemy_spawn_timer_table[boss] frames ($0F = 15 for all, Quick $1E = 30) HP -= enemy_spawn_enable_table[boss] (0 for all except Quick = 1). Quick Man therefore loses 1 HP per 30 frames (not doubled on Normal); at 0 the stopper is cancelled (slot 2 off, game_mode 0) and the boss dies.
- **death**: On the killing hit boss_check_weapon_hit increments boss_hit_count; process_sound_and_bosses -> boss_defeated_sequence (bank0F $C1F0): reset_sound_state sets boss_phase=$FE, clears work vars/hit timer/game_mode; boss_state_flag=1 (no contact damage); boss_fight_frame loop (player input forced 0) until boss_phase == $FF. enemy_ai_fallback bank0B $9FD3 (boss_id < 8): explode timer $05A7 0..15: on even ticks spawns 2 x $60 (boss debris/explosion) at boss + explosion_offset tables ($C1D8 y / $C1E0 x: (0,-8),(0,8),(-5,-5),(5,5),(-5,0),(8,0),(-5,5),(5,-5)); at 16: explosion_array_setup_inner (16-piece expanding ring like the player death, speed $60) at the boss, sounds $41 (death) and $FF (music stop). fortress_post_defeat: boss deactivated; timer counts 16..$FD (~237 frames), sound $15 (victory jingle), $FD-frame wait, then $D0 countdown: at $40 Mega Man (slot 0) becomes type $26 (teleport-out sprite), game_substate $0B, sound $3A; when its anim id reaches 3 he rises 8 px/frame until off screen; countdown 0 -> boss_phase $FF -> beaten_bosses bit set, weapon get screen. No item drop.
- **rng**: rng_seed $4A, updated once per NMI (bank0F nmi_rng_and_exit): seed = ((player x_sub $0480 XOR seed) + frame_counter + carry) >> 1. Bosses take seed mod n with divide_8bit ($C84E: temp_01/temp_02 -> quotient temp_03, remainder temp_04) or test bits of it directly.
- **divide_16bit**: divide_16bit bank0F $C874: temp_0A:0B / temp_0C:0D -> 8.8 quotient temp_0E (frac) : temp_0F (whole). Used for aiming (Heat, Quick, Crash, Metal, calc_velocity_toward_player $A38C). It has a bug (remainder byte stored to $09 instead of $0B) - see the per-boss notes for when it matters; reproduce it if exact aim matters.
- **doors**: Each stage has three type-$2F shutter entries pairs in the secondary list ($BA00/$BA40/$BA80/$BAC0 of the stage bank): first shutter at screen S-2 x=248, second at S-1 x=248, and the boss room's left wall at S x=8 (each 2 entries 32 px tall = a 16x64 door; y given per boss). The doors are background tiles with a solid hidden collision entity (collision type 8 triggers the shutter-open scroll); the boss room door stays closed during the fight.
- **chr**: Boss and projectile tiles $A0-$FF come from the boss room's 6 CHR overlay pages (room.chr_pages, uploaded to CHR $0A00-$0FFF on entering the room); tiles $00-$9F are the stage's sprite tiles (Mega Man, shared effects). Every 'tile' offset in the frames is already resolved for the boss room.

## Summary table

| Boss | id | room screen | HP | contact dmg | hitbox (idx) | buster N/D | weakness (base) | heals boss |
|---|---|---|---|---|---|---|---|---|
| Heat Man | 0 | 23 | 28 | 8 | 24x24 (0x01) | 4/2 | bubble 6 | atomic_fire (any charge), crash |
| Air Man | 1 | 21 | 28 | 8 | 32x32 (0x09) | 4/2 | leaf 8 | - |
| Wood Man | 2 | 23 | 28 | 8 | 32x32 (0x09) | 2/1 | atomic_fire_full 14 | leaf |
| Bubble Man | 3 | 21 | 28 | 4 | 24x24 (0x01) | 2/1 | metal 4 | bubble |
| Quick Man | 4 | 23 | 28 | 4 | 24x24 (0x01) | 4/2 | atomic_fire_full 10 | - |
| Flash Man | 5 | 19 | 28 | 4 | 24x24 (0x01) | 4/2 | atomic_fire_full 6 | - |
| Metal Man | 6 | 21 | 28 | 6 | 24x24 (0x01) | 2/1 | metal 14 | - |
| Crash Man | 7 | 19 | 28 | 4 | 24x24 (0x01) | 2/1 | air 10 | - |

Weapon damage per hit (base = Difficult; Normal doubles; `heal` = $FF = boss refilled to 28; 0 = deflected):

| Boss | buster | atomic (unch/mid/full) | air | leaf | bubble | quick | metal | crash | time stopper |
|---|---|---|---|---|---|---|---|---|---|
| Heat Man | 2 | heal (any) | 2 | 0 | 6 | 2 | 1 | heal | frozen, no damage |
| Air Man | 2 | 2/6/6 | 0 | 8 | 0 | 2 | 0 | 0 | frozen, no damage |
| Wood Man | 1 | 1/3/14 | 4 | heal | 0 | 0 | 2 | 2 | frozen, no damage |
| Bubble Man | 1 | 0/0/0 | 0 | 0 | heal | 2 | 4 | 2 | frozen, no damage |
| Quick Man | 2 | 2/6/10 | 2 | 0 | 0 | 0 | 0 | 4 | 1 HP / 30 f |
| Flash Man | 2 | 2/6/6 | 0 | 0 | 2 | 0 | 4 | 3 | immune (HP held at 28) |
| Metal Man | 1 | 1/3/4 | 0 | 0 | 0 | 4 | 14 | 0 | frozen, no damage |
| Crash Man | 1 | 1/3/6 | 10 | 0 | 1 | 1 | 0 | 0 | frozen, no damage |

Tables: weapon_base_damage_table $A942 and per-weapon tables $A950 (atomic), $A95E (air), $A96C (leaf), $A97A (bubble), $A988 (quick), $A996 (crash), $A9A4 (metal), bank0B, 14 entries each indexed by boss_id (file = addr - $8000 + 0x2C010).

---

## Heat Man

Conventions: speeds whole.sub hex = px/frame; y velocity + = up; x velocity is a magnitude in the facing direction (flags bit6 set = right); timers in frames.

### Behaviour

Heat Man never walks or jumps (gravity bit2 is never set in battle; he stays at the floor y=180 he landed on). Phase 2 (stand/throw, sprite $51, 7 frames per anim id): sprite anim runs 0->1->2; on the first frame of anim 2, if no $58 object exists, he faces the player (calc_player_boss_distance, d=|boss_x-player_x|) and throws 3 gravity-affected fireballs ($58, flags $81|$04): shot0 y_vel $07.36 (7.211 up) x_vel=(d+32)/58, shot1 y_vel $05.A8 (5.656) x_vel=d/46, shot2 y_vel $03.76 (3.461) x_vel=max(d-32,0)/28 (8.8 results of divide_16bit, e.g. d=128 -> 2.758/2.781/3.426 px/f). With gravity $41/256 per frame the airtimes are ~58/46/29 frames, so they land ~d+32, ~d, ~d-32 px from him (i.e. 32 px beyond the player, on the player, 32 px short). While any $58 (shot or pillar piece) is alive anim 0 is held; when all are gone the anim resumes and he throws again 14 frames later. On landing each fireball becomes a 5-piece fire pillar (see projectile $58). Phase 2 ends ONLY when a weapon hit registers (boss_check_weapon_hit temp_02==1): phase 4, hit flash $12, sprite $53 (flinch, anim 0 for 19 frames; no weapon check runs in phase 4, so he cannot be hit again). After anim 0 ends: boss_flags = $8B (x>=$80: face left) or $CB (x<$80: face right) i.e. shield bit3 set (all weapons deflect), gravity off; sprite $52 (flame), boss_action_timer = {31,62,93}[rng mod 3], sound $38, phase 3. Phase 3 state 0: flame idle, anims 0-1 looped (anim 2 forced back to 0), wait timer frames. Then: anim 3, hitbox index $11 (48x16 contact box), face the player, timer = d/4+10 (d = distance now), sound $38, state 1. State 1: wind-up anims 3,4,5 (9 frames), from anim 6 on x_vel = $04.00 (4 px/f toward the player, sub stays 0); anims 6-8 looped (9->6); timer decrements every frame, at 0: x_vel 0, hitbox index $01, anim $0A, state 2. Net dash ~ (d/4+1) frames * 4 = d+1..d+4 px: he flies just past where the player stood at dash start (no wall check; generic clamp x 8..248). State 2: reform anims $0A-$0C (9 frames); at anim $0D: sprite $50, boss_flags = $83 (shield off, facing left), face the player, phase 5. Phase 5: sprite $50 anims 0-3 (12 frames) -> boss_activate_phase (phase 2, sprite $51, timers 0). During phases 3 and 5 the weapon check still runs: a registering hit (only possible in phase 5 / after shield drop) restarts the flinch->dash sequence. So the dash is invincible (bit3 deflect) from the end of the flinch until the reform completes; it is triggered by being hit, not by a timer.


### 3-shot arc examples (exact divide_16bit results, d = |boss_x - player_x|)

| d | shot0 x_vel (y 7.211) | shot1 x_vel (y 5.656) | shot2 x_vel (y 3.461) |
|---|---|---|---|
| 16 | $00.D3 (0.824) | $00.59 (0.348) | $00.00 (0.000) |
| 32 | $01.1A (1.102) | $00.B2 (0.695) | $00.00 (0.000) |
| 64 | $01.A7 (1.652) | $01.64 (1.391) | $01.24 (1.141) |
| 96 | $02.34 (2.203) | $02.16 (2.086) | $02.49 (2.285) |
| 128 | $02.C2 (2.758) | $02.C8 (2.781) | $03.6D (3.426) |
| 160 | $03.4F (3.309) | $03.7A (3.477) | $04.92 (4.570) |
| 192 | $03.DC (3.859) | $04.2C (4.172) | $05.B6 (5.711) |
| 208 | $04.23 (4.137) | $04.85 (4.520) | $06.49 (6.285) |

Airtime to return to launch height: ~58 / 46 / 29 frames -> landing ~d+32 / d / d-32 px from Heat Man. For d >= 224 the 8-bit aim wraps (shot0 aim d-224, shot2 aim 0).

### State machine

| phase | ai_state | handler | sprite | anim | does | next |
|---|---|---|---|---|---|---|
| 1 | 0/1 | boss_entrance_ai | $50 | entrance pose anim $0F | shared drop-in/HP fill (coordinator) | phase 2 via boss_activate_phase (sprite $51) |
| 2 | - | heatman_phase2_ai | $51 | 0->1->2->3->0 (7 f each); held at anim 0 (anim_frame forced 0) while any $58 exists | at anim 2 frame 0 with no $58 alive: face player, throw 3 fireballs | weapon hit -> phase 4 (hit timer $12, sprite $53) |
| 4 | - | heatman_phase4_ai | $53 | anim 0 (19 f); ends when anim id becomes 1 | flinch; only boss_apply_movement_physics (no weapon check = no damage); then flags $8B/$CB (shield), ai_state 0, boss_hit_flag 0, timer {31,62,93}[rng%3], sprite $52, sound $38 | phase 3 (dec boss_phase) |
| 3 | 0 | heatman_phase3_ai | $52 | 0,1 loop (anim 2 -> 0), 3 f each | shielded flame idle; timer counts down | timer 0: anim 3, hitbox idx $11, face player, timer=d/4+10, sound $38, ai_state 1 |
| 3 | 1 | heatman_phase3_ai | $52 | 3,4,5 wind-up; 6,7,8 loop (9 -> 6) | from anim>=6 x_vel=$04.00 toward player; timer-- each frame | timer 0: x_vel 0, anim_frame 0, hitbox idx $01, anim $0A, ai_state 2 |
| 3 | 2 | heatman_phase3_ai (heatman_check_death_anim) | $52 | $0A,$0B,$0C (reverse of 5,4,3) | wait for anim $0D | anim $0D: sprite $50, boss_flags $83 (shield off), face player, inc ent_anim_id,X (X=2, see uncertainties), phase 5 |
| 5 | - | heatman_phase5_ai | $50 | 0-3 (3 f each) | weapon check active (can be hit -> phase 4) | anim 4 -> boss_activate_phase -> phase 2 |

### Routines

- heatman_ai (dispatch, X=phase-1): bank0B $80C5 (file 0x2C0D5)
- heatman_phase2_ai (stand/throw): bank0B $815E (file 0x2C16E)
- heatman_spawn_projectile_loop (3-shot): bank0B $8194 (file 0x2C1A4)
- heatman_frame_update (weapon check -> phase 4 on hit): bank0B $81D3 (file 0x2C1E3)
- heatman_phase3_ai (flame wait / dash / reform): bank0B $81FD (file 0x2C20D)
- heatman_phase4_ai (flinch -> flame form): bank0B $8290 (file 0x2C2A0)
- heatman_phase5_ai (reform finish): bank0B $82CC (file 0x2C2DC)
- heatman_phase_lo/hi: bank0B $82D9 (file 0x2C2E9) / bank0B $82DE (file 0x2C2EE)
- heatman_fire_ai ($58): bank0E $B641 (file 0x3B651)
- divide_16bit: fixed $C874 (file 0x3C884)
- calc_player_boss_distance: bank0B $A209 (file 0x2E219)
- spawn_entity_from_boss: bank0B $A352 (file 0x2E362)

### Projectiles

**$58 Heat Man fireball / fire pillar** - bank0E $B641 (file 0x3B651)

- behaviour: ent_parent_slot used as phase. Phase 0 (thrown shot): check_horiz_tile_collision probe x+-3 (facing side) then check_vert_tile_collision probe y+-4, x+-3: wall hit (temp_03) -> despawn (no pillar); floor (or ceiling) hit -> y snapped (floor 192 -> y=188); spawn 4 children $58 at its position with y_vel table[4..1] = $01.06,$00.C4,$00.82,$00.41 up, x_vel 0, ent_parent_slot=1, ent_state=$1F; then itself: flags $81 (gravity off), all velocities 0, ent_state=$1F, phase 1 (decrements once the same frame). Phase 1: ent_state-- each frame; at 0 negate y vel (rise -> sink at same speed), ent_state=$1F, phase 2. Phase 2: ent_state--; at 0 despawn (lsr flags). Result: a column of 5 flames at the landing x (base piece static at y=188, others rise ~8/16/24/32 px over 31 frames, then sink back over 31 frames, then all vanish). Child spawn failure (no free slot) just ends the loop -> fewer pieces.
- speeds: thrown: see behaviour (y up 7.211/5.656/3.461, x = aim/58,/46,/28 px/f, gravity 0.254 px/f^2); pillar children 0.254/0.508/0.766/1.023 px/f up then down
- hitbox: [8, 8]
- contact_damage: 4
- shootable: no (flags $81: bits 1 and 3 clear; weapons pass through); thrown copy has $85 (gravity)
- lifetime: flight until floor/wall (~29-58 f) + pillar 2x31 f (~62 f); despawns at screen x<8/x>=248 or y>=240 via entity_physics_core
- anim_usage: sprite type $58 (weapon table) anims 0,1,2 (frames 180,181,182; 5 f each) loop for all pieces

### Key numbers

- dash_speed: $04.00 = 4 px/f (bank0B $8242, file 0x2C252) - ldy #$04 / sty boss_x_vel when anim>=6
- dash_timer: floor(d/4)+$0A (bank0B $8229 (adc #$0A), file 0x2C239) - d=|boss_x-player_x| at dash start; includes 9 wind-up frames -> ~d/4+1 moving frames
- dash_hitbox_index: $11 (player contact ranges 30/16 -> 48x16); back to $01 (24x24) (bank0B $821C / $8261, file 0x2C22C / 0x2C271) - boss_screen_x $06E1
- shield_flags: $8B (face left, x>=$80) / $CB (face right, x<$80) (bank0B $8297, file 0x2C2A7) - bit3 = weapons deflect for the whole flame form; restored to $83 at reform anim $0D
- flinch_hit_timer: $12 (18 f) (bank0B $81E4, file 0x2C1F4) - set when hit in phases 2/3/5
- aim_offsets: shot0 d+$20, shot1 d, shot2 (d+$20)-$40 clamped at 0 (bank0B $8182 (adc #$20) / $8187 (sbc #$40), file 0x2C192 / 0x2C197) - 8-bit: d>=$E0 wraps shot0 aim to d-224 and makes shot2 0
- gravity: gravity_sub_lo=$40 -> entity/boss physics subtract $41/256 = 0.254 px/f^2 (bank0E $0256 init, file -) - normal gravity in this room

### Tables

- heatman_proj_hitbox_y (really shot y_vel sub) - bank0B $81F4 file 0x2C204, 3 entries: $36, $A8, $76 - stored to ent_hitbox_h_hi = y vel sub; shot index 0,1,2
- heatman_proj_hitbox_mask (really shot y_vel whole) - bank0B $81F7 file 0x2C207, 3 entries: $07, $05, $03 - y vel whole -> 7.211, 5.656, 3.461 px/f up
- heatman_proj_speed_table (divisor) - bank0B $81FA file 0x2C20A, 3 entries: $3A, $2E, $1C - x_vel = aim/divisor as 8.8 (divide_16bit of aim<<8 by div<<8): 58, 46, 28
- heatman_random_delay_table - bank0B $828D file 0x2C29D, 3 entries: 31, 62, 93 - flame idle time before dash, index rng_seed mod 3
- unused bytes before heatman_proj_hitbox_y - bank0B $81EF file 0x2C1FF, 5 entries: $0F, $15, $0F, $0F, $0F - not referenced by Heat Man code
- heatman_fire_vel_table / _hi (pillar child y vel) - bank0E $B6D9 / $B6DE file 0x3B6E9 / 0x3B6EE, 5 entries: $00.00, $00.41, $00.82, $00.C4, $01.06 - index 1-4 used for the 4 child flames: 0.254, 0.508, 0.766, 1.023 px/f up

### RNG

rng_seed mod 3 (divide_8bit remainder) picks the flame idle time 31/62/93 frames before each dash. Nothing else is random.

### Player conditions

Only the player's x: d=|boss_x-player_x| at throw time (aim + facing) and at dash start (facing + dash length). Facing is updated only at those moments and at reform. Being hit by a weapon is the only dash trigger. No reaction to B presses or player y.

### Hitbox / shield

Normal index $01: 24x24 (contact 18/20). Dash (from anim 3 to end of state 1) index $11: player contact ranges (30,16) -> 48x16; weapon rows (28,12),(32,16),(36,20),(40,24). Shield: boss_flags bit3 set from end of flinch (phase 4 -> 3) until reform anim $0D, i.e. flame idle + dash + reform all deflect weapons. During the 19-frame flinch no weapon check is run at all.

### Anim usage

- $50: entrance (pose anim $0F per enemy_state_transition) and post-dash recovery: phase 5 plays anims 0-3 (frames 101,98,98,97; 3 f each) and leaves at anim 4.
- $51: stand/throw: anims 0-3 (frames 96,102,103,103; 7 f each) looping; throw on first frame of anim 2; held on anim 0 while fire objects exist.
- $52: flame form: 0-1 (frames 99,100) idle loop (2->0 forced); 3,4,5 (104,105,106) wind-up; 6,7,8 (107,108,109) dash loop (9->6 forced); $0A,$0B,$0C (106,105,104) reform; $0D (frame 98) = end trigger.
- $53: flinch: anim 0 (frame 98, 19 f) only; anim 1 reached = transition.

### Arena

- doors: {"screen": 23, "x": 8, "y": 111, "type": "2F", "rom": "stage bank 0 STAGE_SPAWN2 index 8 ($BA08/$BA48/$BA88/$BAC8)"}; {"screen": 23, "x": 8, "y": 143, "type": "2F", "rom": "index 9"}; {"note": "preceding shutter pair at screen 22 x=248 y=111/143 (idx 6,7) and screen 21 x=248 (idx 4,5)"}
- floor y (boss origin): 180
- mechanics: Plain closed room: floor top at y=192 (boss origin y=180 = 192-12 probe), side walls x 0-15 and 240-255 (left wall has the door gap y 96-159), ceiling rows y 0-31. No special tiles, no BG changes by the AI.
- fight start: Boss spawns x=200 y=40 flags $83 sprite $50, drops (y_vel -8), entrance pose, HP fill (coordinator). Then phase 2 sprite $51; first throw ~14 frames later.
- notes: Atomic Fire (any charge) and Crash Bomb heal him to full (base.json). Heat Man does no wall/floor collision in battle; the dash relies on the generic x clamp 8..248.

### Uncertainties

- heatman_check_death_anim does 'inc ent_anim_id,x' with X = boss_phase-1 = 2 (left from the dispatcher), so it bumps slot 2's anim id ($06A2, ROM bytes FE A0 06 at bank0B $8284), not the boss's. Probably intended to start sprite $50 at anim 1 (that would shorten phase 5 to 9 frames). Verify in an emulator if timing matters.
- Whether a deflected hit during the shield (bit3) can ever return temp_02==1 (re-trigger phase 4) depends on the per-weapon handlers (coordinator); assumed no.
- Exact frame counts (+-1) depend on whether the animation tick runs before/after the AI in the frame.
- divide_16bit stores the remainder low byte to $09 instead of $0B (ROM bug), results are within 0.005 of aim/div; table of exact values computable with the shift loop.

### Heat Man: ROM-derived data (also in mm2_bosses.json)

- Init: x=200 y=40 flags 0x83 sprite 0x50 -> active sprite 0x51; hitbox index 0x01 -> contact range [18, 20] = hitbox 24x24; weapon ranges {'row1': [16, 16], 'row2': [20, 20], 'row3': [24, 24], 'row4': [28, 28]}; entrance floor probe [9, 12], pose held at anim 15.
- Boss room: screen 23 (room 6, flags 0x00). CHR pages for tiles $A0-$FF: $A0-$AF @ 0x19810, $B0-$BF @ 0x19910, $C0-$CF @ 0x19A10, $D0-$DF @ 0x19B10, $E0-$EF @ 0x19C10, $F0-$FF @ 0x19D10.
- Sprite palettes in the room (NES colours, colour 0 transparent): [[15, 15, 44, 17], [15, 15, 32, 56], [15, 15, 40, 21], [15, 15, 40, 21]].
- Boss sprite types (slot-1 table): $50: def $FC5E (file 0x3FC6E), 16 anims x 3 f, frame ids 65,62,62,61,61,60,63,64,63,64,63,64,63,64,63,60; $51: def $FC70 (file 0x3FC80), 4 anims x 7 f, frame ids 60,66,67,67; $52: def $FC76 (file 0x3FC86), 14 anims x 3 f, frame ids 63,64,63,68,69,6A,6B,6C,6D,6B,6A,69,68,62; $53: def $FC86 (file 0x3FC96), 2 anims x 19 f, frame ids 62,62.
- Projectile types (weapon-slot table): $58: def $FEE9, 3 anims x 5 f, flags 0x81, hitbox [8, 8], contact dmg 4.

---

## Air Man

Conventions: speeds whole.sub hex = px/frame; y velocity + = up; x velocity is a magnitude in the facing direction (flags bit6 set = right); timers in frames.

### Behaviour

Air Man alternates 3 tornado volleys with a 2-jump crossing of the room. He never turns toward the player: his facing (boss_flags bit6) starts LEFT ($83) and is only flipped (eor $40) at the end of each jump sequence, so volleys/wind always go in the direction he faces, and the jumps go that way too. Phase 2 (one frame): wind off (conveyor_type=0, scroll_lock_lo/hi=0). If boss_action_timer==3 -> jump (below). Otherwise p = rng_seed mod 5; boss_ai_state = count[p] = 68/74/66/67/67; spawn 6 tornadoes ($5D) at his own x/y, tornado k of pattern p gets y_vel/x_vel/delay from the 5 tables at index p*6+k (x applied in his facing direction); sound $3F; boss_action_timer++; phase 3; anim 0. Phase 3a (count[p] frames): anim held at 0 (anim_frame forced 0); tornadoes fly out at their velocity and freeze after 'delay' frames (all delays 5..42 < count), forming the pattern. Phase 3b (wind, while any $5D is alive): every frame conveyor_type=1, platform_facing=his facing bit6, wind speed (scroll_lock_hi.lo) += $00.10 per frame capped at $04.00 (64 frames to max), and that speed is written as x_vel of every live tornado -> they accelerate horizontally (y_vel already 0) in their own facing (= his) and despawn at screen x<8 / >=248 (or y>=240). Anim runs 1,2 (anim 3 forced back to 1): fan blowing. When no tornado is left: back to phase 2 (next volley on the next frame). Jump (phase 4) after 3 volleys: sprite $68, gravity on (flags|4), boss_y_vel=$FF (sub 0) so the first frame lands immediately; on every landing (boss_wall_collision_check with half extents x $0B, y $10, which ends in boss_floor_collision_check) the next hop is loaded: hop0 y $04.E6 (4.898 up) x $01.39 (1.223) -> ~40 frames, apex ~50 px, ~49 px forward; hop1 y $07.76 (7.461) x $01.9A (1.602) -> ~60 frames, apex ~113 px, ~96 px forward; third landing loads 0/0 and ends: gravity off, facing flipped, boss_action_timer=0, sprite $67, phase 2. Total ~145 px: from x=200 he lands at ~55 and then faces right; the next crossing returns him to ~200 facing left.


### Tornado patterns (rng_seed mod 5) - all 5 x 6 decoded from ROM

Tables (real addresses from lab.py): y_vel_sub $8383, y_vel $83A1, x_vel_sub $83BF, x_vel $83DD, delay $83FB (bank0B, 30 bytes each, index p*6+k). hover = approx freeze offset from Air Man ((delay-1)*vel), dx in his facing, dy up.

| pattern (wait) | k | y_vel | x_vel | delay | hover dx,dy |
|---|---|---|---|---|---|
| 0 (68 f) | 0 | $04.00 (+4.000) | $00.00 (0.000) | 12 | 0.0, 44.0 |
| 0 (68 f) | 1 | $03.F0 (+3.938) | $00.B1 (0.691) | 22 | 14.5, 82.7 |
| 0 (68 f) | 2 | $03.50 (+3.312) | $02.3C (2.234) | 36 | 78.2, 115.9 |
| 0 (68 f) | 3 | $02.3C (+2.234) | $03.50 (3.312) | 14 | 43.1, 29.0 |
| 0 (68 f) | 4 | $02.00 (+2.000) | $03.76 (3.461) | 36 | 121.1, 70.0 |
| 0 (68 f) | 5 | $00.00 (+0.000) | $04.00 (4.000) | 24 | 92.0, 0.0 |
| 1 (74 f) | 0 | $03.D3 (+3.824) | $01.2B (1.168) | 27 | 30.4, 99.4 |
| 1 (74 f) | 1 | $03.CD (+3.801) | $01.3C (1.234) | 14 | 16.0, 49.4 |
| 1 (74 f) | 2 | $02.68 (+2.406) | $03.31 (3.191) | 30 | 92.6, 69.8 |
| 1 (74 f) | 3 | $02.0F (+2.059) | $03.6B (3.418) | 42 | 140.1, 84.4 |
| 1 (74 f) | 4 | $01.1A (+1.102) | $03.DB (3.855) | 29 | 108.0, 30.8 |
| 1 (74 f) | 5 | $00.00 (+0.000) | $04.00 (4.000) | 12 | 44.0, 0.0 |
| 2 (66 f) | 0 | $03.A7 (+3.652) | $01.A0 (1.625) | 13 | 19.5, 43.8 |
| 2 (66 f) | 1 | $02.68 (+2.406) | $03.31 (3.191) | 10 | 28.7, 21.7 |
| 2 (66 f) | 2 | $02.00 (+2.000) | $03.76 (3.461) | 32 | 107.3, 62.0 |
| 2 (66 f) | 3 | $01.7F (+1.496) | $03.B5 (3.707) | 21 | 74.1, 29.9 |
| 2 (66 f) | 4 | $00.B1 (+0.691) | $03.F0 (3.938) | 34 | 129.9, 22.8 |
| 2 (66 f) | 5 | $FF.A7 (-0.348) | $03.FC (3.984) | 24 | 91.6, -8.0 |
| 3 (67 f) | 0 | $03.88 (+3.531) | $01.E0 (1.875) | 33 | 60.0, 113.0 |
| 3 (67 f) | 1 | $03.50 (+3.312) | $02.3C (2.234) | 21 | 44.7, 66.2 |
| 3 (67 f) | 2 | $02.D4 (+2.828) | $02.D4 (2.828) | 5 | 11.3, 11.3 |
| 3 (67 f) | 3 | $01.D0 (+1.812) | $03.90 (3.562) | 13 | 42.8, 21.8 |
| 3 (67 f) | 4 | $01.D0 (+1.812) | $03.90 (3.562) | 35 | 121.1, 61.6 |
| 3 (67 f) | 5 | $FF.B9 (-0.277) | $03.FD (3.988) | 28 | 107.7, -7.5 |
| 4 (67 f) | 0 | $03.98 (+3.594) | $01.C0 (1.750) | 26 | 43.8, 89.8 |
| 4 (67 f) | 1 | $03.50 (+3.312) | $02.3C (2.234) | 14 | 29.0, 43.1 |
| 4 (67 f) | 2 | $02.3C (+2.234) | $03.50 (3.312) | 28 | 89.4, 60.3 |
| 4 (67 f) | 3 | $01.1A (+1.102) | $03.DB (3.855) | 29 | 108.0, 30.8 |
| 4 (67 f) | 4 | $00.7C (+0.484) | $03.F8 (3.969) | 16 | 59.5, 7.3 |
| 4 (67 f) | 5 | $00.35 (+0.207) | $03.FE (3.992) | 36 | 139.7, 7.2 |

### Wind on the player

Mechanism = the conveyor code. Each frame of wind the boss writes conveyor_type=$01, platform_facing=$40 if facing right else 0, scroll_lock_lo/hi = wind speed (0 -> 4.00 in steps of 1/16). Player side (bank0E): player_set_max_speed ($880D, called by player states 3,4,5,7,8 and by idle 6 when the D-pad is held) loads the state's own x speed into ent_x_vel (walk state 5 = $01.60 = 1.375, state 6 = $01.50, state 4 = $00.20, state 7 = $00.80), then player_check_accel_start: conveyor_type bit7 clear and no ice momentum -> player_handle_conveyor ($889E). Idle state 6 with no D-pad clears x_vel and calls player_handle_conveyor directly. player_handle_conveyor: if (conveyor_type & $0F)!=0: if player facing bit6 == platform_facing -> x_vel += wind, move direction (scroll_dir_flags) = wind dir; else x_vel -= wind: if no borrow the player still moves in his facing at (speed-wind), else x_vel is negated and he moves in the wind direction at (wind-speed). Net: signed velocity = own speed * facing + wind * wind_dir; standing still = pushed at the full wind speed (up to 4 px/f), walking against max wind = pushed back at 2.625 px/f, walking with it = 5.375 px/f. Applies on the ground AND in the air (all normal movement states), not in hurt state 2 or on ladders. conveyor_type is cleared by player_floor_tile_check ($8C6A) inside player_vertical_physics each frame, after the player has already used it, so the boss's per-frame write takes effect on the player's next update (<=1 frame latency) and wind stops immediately when phase 2 clears it. Horizontal tile collision still blocks the player (walls / room edge).

### State machine

| phase | ai_state | handler | sprite | anim | does | next |
|---|---|---|---|---|---|---|
| 1 | 0/1 | boss_entrance_ai | $66 | entrance pose $0F | shared drop-in / HP fill | phase 2, sprite $67 |
| 2 | - | airman_phase2_ai | $67 | sets anim 0 / frame 0 | wind off; if action_timer==3 -> sprite $68, gravity on, y_vel=$FF, phase 4; else rng%5 pattern, ai_state=count[p], spawn 6 tornadoes, sound $3F, action_timer++ | phase 3 (or phase 4) |
| 3 | count..1 | airman_volley_wait | $67 | anim 0 held (anim_frame forced 0) | ai_state-- each frame; tornadoes fly out and stop | ai_state 0 -> wind sub-state |
| 3 | 0 | airman_volley_done -> airman_shield_active | $67 | 1,2 loop (anim 3 -> 1) | wind: conveyor_type=1, platform_facing=facing, speed += $00.10/f cap $04.00, copied to all tornado x_vel | no live $5D -> dec boss_phase (phase 2); ai_state wraps to $FF (ignored) |
| 4 | - | airman_jump_phase | $68 | anim 0 (frame 165) only | physics with gravity; each landing loads hop[action_timer]; action_timer++ | action_timer==3: gravity off, facing flipped, action_timer 0, sprite $67, phase 2 |

### Routines

- airman_ai (dispatch): bank0B $82E3 (file 0x2C2F3)
- airman_phase2_ai (wind off, jump trigger, volley spawn): bank0B $82F1 (file 0x2C301)
- airman_spawn_tornado_loop: bank0B $833C (file 0x2C34C)
- airman_volley_wait (phase 3): bank0B $8419 (file 0x2C429)
- airman_volley_done: bank0B $842A (file 0x2C43A)
- airman_shield_active (really: wind + tornado acceleration): bank0B $8436 (file 0x2C446)
- airman_jump_phase (phase 4): bank0B $8480 (file 0x2C490)
- boss_update_with_sound (hit check unless flashing): bank0B $84D9 (file 0x2C4E9)
- airman_phase_lo/hi: bank0B $84F3 (file 0x2C503) / bank0B $84F7 (file 0x2C507)
- air_tornado_boss_ai ($5D): bank0E $B74B (file 0x3B75B)
- player_set_max_speed: bank0E $880D (file 0x3881D)
- player_check_accel_start: bank0E $882F (file 0x3883F)
- player_handle_conveyor (wind applied here): bank0E $889E (file 0x388AE)
- player_conveyor_forward / _reverse: bank0E $88E4 (file 0x388F4) / bank0E $88CB (file 0x388DB)
- player_state_idle (calls handle_conveyor directly): bank0E $85FB (file 0x3860B)
- player_floor_tile_check (clears conveyor_type each frame): bank0E $8C6A (file 0x38C7A)

### Projectiles

**$5D Air Man tornado** - bank0E $B74B (file 0x3B75B)

- behaviour: ent_state = delay. Each frame: if ent_state!=0: ent_state--; when it reaches 0 set x_vel and y_vel (whole+sub) to 0. Then apply_entity_physics (contact/weapon checks, move: y -= y_vel, x += x_vel in facing dir; no gravity, no tile collision). After freezing it only moves when Air Man's wind code writes its x_vel (= wind speed, accelerating to 4 px/f in Air Man's facing).
- speeds: initial vectors of magnitude ~4 px/f from the pattern table; wind phase 0 -> 4 px/f horizontal (+1/16 per frame)
- hitbox: [16, 16]
- contact_damage: 4
- shootable: no damage: flags $8B (bit1 weapon-collidable + bit3 shield) -> player shots deflect; weapon damage table all 0
- lifetime: until it leaves the screen (screen x<8 or >=248, or y>=240) during the wind; no timer
- anim_usage: weapon sprite type $5D anims 0,1,2 (frames 194,195,196; 2 f each) loop

### Key numbers

- volleys_per_jump: 3 (bank0B $82FB (cmp #$03), file 0x2C30B) - boss_action_timer counts volleys
- wind_accel: +$00.10 per frame (0.0625 px/f^2) (bank0B $8444 (adc #$10), file 0x2C454) - scroll_lock_lo/hi = wind speed
- wind_cap: $04.00 = 4 px/f (reached after 64 frames) (bank0B $844E (cmp #$04), file 0x2C45E) - when hi==4 lo is forced 0
- wind_flags: conveyor_type=$01, platform_facing=boss_flags&$40 (bank0B $8436, file 0x2C446) - re-written every wind frame; phase 2 clears conveyor_type/scroll_lock
- jump_probe: x $0B, y $10 (bank0B $8483, file 0x2C493) - boss_wall_collision_check half extents (wall at y, then floor/ceiling)
- landing_y_vel: $FF.C0 (boss_floor_collision_check bank0B $A249, file 0x2E259) - set on floor contact when gravity on; overwritten by next hop
- gravity: $41/256 = 0.254 px/f^2 (gravity_sub_lo $40, clc/sbc) (-, file -) - normal gravity

### Tables

- airman_tornado_count_tbl - bank0B $837E file 0x2C38E, 5 entries: 68, 74, 66, 67, 67 - frames to wait (boss_ai_state) after spawning before the wind starts, per pattern
- airman_tornado_yvel_sub - bank0B $8383 file 0x2C393, 30 entries: $00, $F0, $50, $3C, $00, $00, $D3, $CD, $68, $0F, $1A, $00, $A7, $68, $00, $7F, $B1, $A7, $88, $50, $D4, $D0, $D0, $B9, $98, $50, $3C, $1A, $7C, $35 - index p*6+k
- airman_tornado_yvel (whole, signed, + = up) - bank0B $83A1 file 0x2C3B1, 30 entries: $04, $03, $03, $02, $02, $00, $03, $03, $02, $02, $01, $00, $03, $02, $02, $01, $00, $FF, $03, $03, $02, $01, $01, $FF, $03, $03, $02, $01, $00, $00 - asm splits this with label airman_tornado_yvel_b at $83B6
- airman_tornado_xvel_sub - bank0B $83BF file 0x2C3CF, 30 entries: $00, $B1, $3C, $50, $76, $00, $2B, $3C, $31, $6B, $DB, $00, $A0, $31, $76, $B5, $F0, $FC, $E0, $3C, $D4, $90, $90, $FD, $C0, $3C, $50, $DB, $F8, $FE - asm label airman_tornado_xvel_sub_b at $83CD is mid-table
- airman_tornado_xvel (whole) - bank0B $83DD file 0x2C3ED, 30 entries: $00, $00, $02, $03, $03, $04, $01, $01, $03, $03, $03, $04, $01, $03, $03, $03, $03, $03, $01, $02, $02, $03, $03, $03, $01, $02, $03, $03, $03, $03 - magnitude, applied in Air Man's facing
- airman_tornado_delay - bank0B $83FB file 0x2C40B, 30 entries: 12, 22, 36, 14, 36, 24, 27, 14, 30, 42, 29, 12, 13, 10, 32, 21, 34, 24, 33, 21, 5, 13, 35, 28, 26, 14, 28, 29, 16, 36 - frames the tornado flies before freezing (stored to ent_state via ent_drop_flag alias)
- airman_jump_yvel_sub / yvel / xvel_sub / xvel - bank0B $84CD / $84D0 / $84D3 / $84D6 file 0x2C4DD / 0x2C4E0 / 0x2C4E3 / 0x2C4E6, 3 entries: hop0 y $04.E6 x $01.39, hop1 y $07.76 x $01.9A, end $00.00 / $00.00 - indexed by boss_action_timer at each landing

### RNG

rng_seed mod 5 (divide_8bit remainder) selects the tornado pattern at every volley. Jumps are not random.

### Player conditions

None. Air Man never reads player position, input or distance; facing only flips after each 3-hop sequence.

### Hitbox / shield

None: behaviour index $09 throughout (32x32, contact 22/24). No shield bit. Hit check every frame except while boss_hit_timer runs (boss_update_with_sound).

### Anim usage

- $66: entrance only (anims 0-15, pose anim $0F).
- $67: battle: anim 0 (frame 166) held during spawn+wait; anims 1,2 (frames 163,164; 4 f each) looped while blowing (anim 3 forced to 1).
- $68: jump: single frame 165 for the whole jump sequence.

### Arena

- doors: {"screen": 21, "x": 8, "y": 79, "type": "2F", "rom": "stage bank 1 STAGE_SPAWN2 index 9 ($BA09/$BA49/$BA89/$BAC9)"}; {"screen": 21, "x": 8, "y": 111, "type": "2F", "rom": "index 10"}; {"note": "preceding shutter pairs at screen 20 x=248 y=79/111 (idx 7,8) and screen 19 x=248 (idx 5,6)"}
- floor y (boss origin): 176
- mechanics: Open-top room: floor top y=192 (Air Man origin y = 192-16 = 176), left wall x 0-15 except door gap y 64-127, right wall x 240-255 full height, no ceiling. No special tiles; the only mechanic is the wind (conveyor variables) during phase 3b.
- fight start: Spawn x=200 y=40 flags $83 (facing left) sprite $66, drop + HP fill; then phase 2 immediately spawns the first volley (blowing left toward the door side).
- notes: Tornadoes are spawned at Air Man's centre (y=176); pattern-2/3 tornado 5 drift ~8 px down (to y~184). spawn_entity_from_boss failure is not checked in the spawn loop (Y would be stale) - with 6 tornadoes + <=3 player shots there are enough slots.

### Uncertainties

- Hover offsets are (delay-1)*vel; whether new tornadoes also move on their spawn frame depends on slot processing order (+-1 frame, <=4 px).
- Player walk/air speeds quoted from max_speed tables by state index; the disassembly's state names (3='air', 6='idle') look swapped, but the wind formula is state-independent.
- Whether the boss AI runs before or after the player each frame (only shifts wind start/stop by one frame).

### Air Man: ROM-derived data (also in mm2_bosses.json)

- Init: x=200 y=40 flags 0x83 sprite 0x66 -> active sprite 0x67; hitbox index 0x09 -> contact range [22, 24] = hitbox 32x32; weapon ranges {'row1': [20, 20], 'row2': [24, 24], 'row3': [28, 28], 'row4': [32, 32]}; entrance floor probe [12, 16], pose held at anim 15.
- Boss room: screen 21 (room 4, flags 0x00). CHR pages for tiles $A0-$FF: $A0-$AF @ 0x16B10, $B0-$BF @ 0x16C10, $C0-$CF @ 0x16D10, $D0-$DF @ 0x1AA10, $E0-$EF @ 0x1AB10, $F0-$FF @ 0x1AC10.
- Sprite palettes in the room (NES colours, colour 0 transparent): [[33, 15, 44, 17], [15, 15, 32, 56], [15, 15, 48, 17], [15, 15, 40, 17]].
- Boss sprite types (slot-1 table): $66: def $FCF8 (file 0x3FD08), 16 anims x 4 f, frame ids A5,A2,A3,A4,A3,A4,A2,A3,A4,A3,A4,A2,A3,A4,A3,A2; $67: def $FD0A (file 0x3FD1A), 4 anims x 4 f, frame ids A6,A3,A4,A3; $68: def $FD10 (file 0x3FD20), 1 anims x 1 f, frame ids A5.
- Projectile types (weapon-slot table): $5D: def $FF01, 3 anims x 2 f, flags 0x8B, hitbox [16, 16], contact dmg 4.

---

## Wood Man (boss_id 2, stage 2, room screen 23)

Conventions: speeds whole.sub hex = px/frame, y velocity positive = UP, boss_phase is 1-based (dispatcher `dex`).
Sprite types: 6C entrance, 6D summon (phase 2), 6F throw (phase 3), 6E jump (phase 4). base.json already has 6C-6F; nothing to regenerate.
Projectiles: $61 Leaf Shield, $62 leaf (rising and falling). No RNG, no B-press reaction.

### Behaviour
An endless 3-step cycle:
1. **Phase 2 (sprite 6D, anims 0/1 loop at 7 f each).** He stands still and faces the player every frame (calc_player_boss_distance).
   - Frame 1: he spawns the Leaf Shield $61 on his centre. Its velocity is 0 and it has a null AI, so it stays where it was spawned.
   - Every 18 f after that he spawns one leaf $62 on his centre, 3 in total (+18/+36/+54 f). Each rises straight up at 4.00 px/f and despawns when its y wraps (y >= $F0, about 45 f).
   - When no $62 is left, he spawns 4 falling leaves at x = 208, 160, 112, 64 ($D0,$A0,$70,$40), y = 32 ($20), with flags $C1, ent_state 1, x vel 2.00 and y vel -2.00. Then he goes to phase 3 with sprite 6F.
2. **Phase 3 (sprite 6F, anims 0-3 at 9 f each).**
   - On tick 0 of anim 2 (18 f in), the shield gets x vel 4.00 in Wood Man's facing. That facing is the direction to the player on the last phase-2 frame. The shield flies straight until it is off-screen.
   - On anim 3 (27 f in): sprite 6E, phase 4.
3. **Phase 4 (sprite 6E).**
   - Anims 0 and 1 (7 f each) are idle.
   - On anim 2 (14 f in) he jumps: y vel 4.00, x vel 1.00 in the current facing (no re-aim), gravity bit set. Anim 2 stays on screen while he is in the air (anim_frame forced to 1).
   - Gravity in his room is normal: gravity_sub_lo $40, applied as $41/256 = 0.254 px/f². The jump lasts 33 f, peaks 33.5 px high and covers about 33 px forward.
   - He lands when y vel < 0 and the floor probe (half-extents x 15, y 16) hits. Landing sets anim 3, zeroes all velocities, ai_state and action_timer, and clears gravity.
   - After anim 3 (7 f), anim 4 is held (anim_frame forced to 0) until no $62 is alive. Then he returns to phase 2 with sprite 6D, and a new shield appears on that frame.
   - The falling leaves take about 208 f, so the whole cycle is about 100 f + 210 f, roughly 5 s.

### State machine
| phase | ai_state | handler | sprite | anim | does | next |
|---|---|---|---|---|---|---|
| 2 | 0 | woodman_phase2_ai $8509 | 6D | 0/1 loop | face player; spawn $61 at boss | ai_state 1 |
| 2 | 1-3 | woodman_inc_timer $8522 | 6D | 0/1 | timer++; at $12: timer=0, state++, spawn rising $62 | state 4 after 3 leaves |
| 2 | 4 | woodman_spawn_multi_tornado $853B | 6D | 0/1 | wait for no $62; spawn 4 falling $62 (a failed spawn skips the rest) | phase 3, sprite 6F |
| 3 | - | woodman_leaf_toss $8583 | 6F | 0..3 | anim 2 tick 0: shield x vel 4.00, facing = boss facing | anim 3: sprite 6E, phase 4 |
| 4 | - | woodman_jump_phase $85BB | 6E | 0,1 idle; 2 air (held); 3 land; 4 held | jump 4.00/1.00 + gravity; land: zero vel, gravity off | anim 4 and no $62: phase 2, sprite 6D |

Hit response: woodman_update_with_sound $8636 sets the standard hit timer of $12 (18 f).

### Projectiles
- **$61 Leaf Shield.** Null AI: kerog_physics_rts bank0E $982B.
  - Flags $8B: active, weapon-collidable, deflect bit3, hurts the player. Hitbox 48x48 (behaviour $12), contact damage 8.
  - It sits on Wood Man with velocity 0 until phase 3, then moves at 4.00 px/f horizontally and despawns off-screen (x < 8 or x >= 248).
  - The "orbit" is only the sprite animation: anims 0-3 (frames 201-204, 4 f each) draw 4 leaves 16x16 at a radius of about 22 px, rotating 22.5° per step.
  - It cannot be destroyed. Every weapon handler tests bit3 first and reflects the shot (buster reflection: facing flipped, x/y vel 5, sound $2D), and all its damage values are 0.
  - While it is held, its weapon range (buster ±27 px) is wider than Wood Man's (row1 ±19 px). In practice it blocks shots.
- **$62 leaf.** wood_tornado_ai, bank0E $B818. Hitbox 16x16, contact damage 4, not shootable.
  - **State 0 (rising):** anim held on 0 (frame 205), y +4.00 px/f from the table, x 0. It despawns when it wraps past the top of the screen.
  - **State 1 (falling):** on every animation-cycle start (anim_id and anim_frame both 0; 5 anims × 3 f = 15 f) it flips facing and sets y vel to -2.00. Every frame y vel += $0020 (0.125), then physics runs.
    - Per 15-frame cycle the leaf falls 15 px (vy -1.875 … -0.125, a leaf-like slowdown) and moves 30 px sideways at 2 px/f.
    - The direction alternates each cycle. The first flip turns the spawn facing (right) to left, so each leaf sways between x0-30 and x0.
    - It despawns at y >= 240, about 14 cycles (about 208 f) after spawning at y 32.

### Key numbers (bank0B unless noted; file offsets include the iNES header)
| name | value | addr | file |
|---|---|---|---|
| leaf spawn interval | $12 = 18 f | $8527 | 0x2C537 |
| falling leaf flags / y / y vel / x vel | $C1 / $20 / $FE.00 / $02.00 | $8552/$8557/$8561/$8566 | 0x2C562/0x2C567/0x2C571/0x2C576 |
| falling leaf x table | $40,$70,$A0,$D0 | $857F | 0x2C58F |
| shield throw x vel | $04.00 | $8599 | 0x2C5A9 |
| jump y vel / x vel | $04.00 / $01.00 | $85CD / $85D2 | 0x2C5DD / 0x2C5E2 |
| wall / floor half-extents | 15 / 16 | $85E8 / $85EC | 0x2C5F8 / 0x2C5FC |
| leaf sway reset vy / accel | $FE.00 / +$0020 per f | bank0E $B837 / $B845 | 0x3B847 / 0x3B855 |
| gravity (room) | $40 (+1) | bank0E $8A6D | 0x38A7D |
| hit timer | $12 | $8649 | 0x2C659 |

### Anim usage
- **6D:** 0/1 loop (177/178).
- **6F:** 0..3 (176, 181, 182, 176). Anim 2 tick 0 throws the shield; reaching anim 3 ends the phase.
- **6E:**
  - 0 and 1 idle (176, 179).
  - 2 jump (180), held in the air.
  - 3 landing (179).
  - 4 (176), held until the leaves are gone.
- **6C:** entrance only; it ends on anim 11.

### Arena
- **Room layout:** stage 2, screen 23. The floor is solid from y 192, so Wood Man stands at y 176.
- **Walls:**
  - Left wall: x 0-15, below y 128. The door opening is at y 64-127.
  - Right wall: x 240-255.
  - Ceiling: solid at y 0-31, with an irregular solid band at y 32-79. Entities ignore tiles.
- **Doors ($2F):**
  - Screen 23: (8, 79) and (8, 111).
  - Corridor pairs: screens 21 and 22 at (248, 79) and (248, 111).
- **No special mechanics.** The shield spawns on the first frame after the HP fill.

### Uncertainties
- **Sway start:** the first sway direction and first-cycle timing assume the entity animation is at (0,0) on its first AI frame.
- **Shot order:** whether a shot reaches Wood Man or the held shield first depends on the order the engine processes entities and the boss weapon check.

### Wood Man: ROM-derived data (also in mm2_bosses.json)

- Init: x=200 y=48 flags 0x83 sprite 0x6C -> active sprite 0x6D; hitbox index 0x09 -> contact range [22, 24] = hitbox 32x32; weapon ranges {'row1': [20, 20], 'row2': [24, 24], 'row3': [28, 28], 'row4': [32, 32]}; entrance floor probe [15, 16], pose held at anim 11.
- Boss room: screen 23 (room 13, flags 0x00). CHR pages for tiles $A0-$FF: $A0-$AF @ 0x1AC10, $B0-$BF @ 0x1AD10, $C0-$CF @ 0x1AE10, $D0-$DF @ 0x1AF10, $E0-$EF @ 0x1B010, $F0-$FF @ 0x1B110.
- Sprite palettes in the room (NES colours, colour 0 transparent): [[15, 15, 44, 17], [15, 15, 32, 56], [15, 15, 48, 41], [15, 15, 54, 23]].
- Boss sprite types (slot-1 table): $6C: def $FD24 (file 0x3FD34), 12 anims x 7 f, frame ids B4,B3,B0,B1,B2,B1,B2,B1,B2,B1,B2,B0; $6D: def $FD32 (file 0x3FD42), 2 anims x 7 f, frame ids B1,B2; $6E: def $FD36 (file 0x3FD46), 5 anims x 7 f, frame ids B0,B3,B4,B3,B0; $6F: def $FD3D (file 0x3FD4D), 4 anims x 9 f, frame ids B0,B5,B6,B0.
- Projectile types (weapon-slot table): $61: def $FF1A, 4 anims x 4 f, flags 0x8B, hitbox [48, 48], contact dmg 8; $62: def $FF20, 5 anims x 3 f, flags 0x81, hitbox [16, 16], contact dmg 4.

---

## Bubble Man (boss_id 3, stage 3, room screen 21)

Conventions: speeds whole.sub hex = px/frame, y velocity positive = UP, boss_phase is 1-based.
Sprite types: 60 entrance, 61 floor (phase 2), 62 swimming (phases 3/4). base.json is complete.
Projectiles: $5B Bubble Lead (bounces), $5A buster pellet.

### Behaviour
**Water.** The fight is always underwater for the player: in player_ground_collision (bank0E $8A84), the check `boss_phase != 0 && boss_id == 3` forces the water parameters without testing the tile. Outside the fight, water is the tile at player y-4 having type 4 (collision class 2 in the Bubble stage). The water parameters are:

| parameter | normal | water |
|---|---|---|
| gravity_sub_lo | $40 | $1E |
| frame_skip_lo | 0 | 4 |
| player jump vel | $04.DF | $05.80 |

The tables are at bank0E $8A6D-$8A74.
- **Player:** gravity is exactly $1E/256 = 0.117 px/f² (normal 0.25), applied with `sec/sbc`.
- **Entities with bit2:** gravity is $1F/256 = 0.121 px/f², applied with `clc/sbc`, so +1.
- **Slowdown:** frame_skip 4 adds one extra video frame after every 4 logic frames, so the whole game runs at 48 Hz in water.
- **Breath bubbles:** the same code spawns a breath bubble (entity $0E) at counter $60 of a 128-frame counter.
- **Bubble Man ignores gravity:** his flags are always $83 (no bit2), and all his motion is linear.

1. **Phase 2, floor (sprite 61, y 180).**
   - Every frame: flags forced to $83 and he faces the player. Anim 0 is held.
   - He waits until |boss_y - player_y| < 3. A player standing on the floor is also at y 180, so this means the player is on the floor; if the player jumps, he keeps waiting.
   - Then he fires n = (rng_seed mod 3) + 1 Bubble Leads $5B: the first immediately, then every 31 ($1F) f, with anim 1 on each.
   - On the frame of the last shot he aims at (player_x, y $50) with speed $01.60 = 1.375 px/f on the major axis; the minor axis gets 1.375·minor/major. He saves his flags (including facing) in boss_ai_state and switches to sprite 62, phase 3.
   - dy is 100 at launch:
     - |dx| ≤ 100: vy = 1.375 and vx = 1.375·dx/100, about 73 f to rise.
     - Otherwise: vx = 1.375 and vy = 137.5/dx.
2. **Phase 3, rise.**
   - Flags are restored from ai_state every frame, so movement keeps the launch direction.
   - Collision checks use half-extents x 9, y 12. A wall only snaps x.
   - When y < 80: y vel $FF.00 (-1.0), x vel 0, phase 4.
3. **Phase 4, sink.** He sinks 1 px/f (about 100 f) until the floor probe hits. Then: y vel 0, ai_state 0, action_timer 0, sprite 61, phase 2.

**Pellets, phases 3 and 4.** Every frame he faces the player (this only affects drawing and shots). If no burst is running and |dy| < 3, a burst of 4 pellets $5A starts:
- shots at 0, 18, 36 and 54 f (interval $12, timer at $05A7);
- anim 3 on each shot;
- the alignment is tested again the frame after the 4th shot.

### State machine
| phase | ai_state | handler | sprite | anim | does | next |
|---|---|---|---|---|---|---|
| 2 | 0 | bubbleman_phase2_ai $8664 | 61 | 0 held | flags $83, face player; if |dy|<3: state = rng%3+1, timer 1 | shots |
| 2 | 1-3 | bubbleman_dec_aim_timer $86A0 | 61 | 1 per shot | timer--; at 0: timer $1F, spawn $5B, state-- | at 0: aim (player_y temporarily set to $50, calc_velocity_toward_player $A38C), ai_state=flags, phase 3, sprite 62 |
| 3 | saved flags | bubbleman_phase3_ai $86EA | 62 | 0/1 swim, 3-5 shooting | linear move; y<80: vy -1, vx 0 | phase 4 |
| 4 | - | bubbleman_phase4_ai $8754 | 62 | same | sink; floor hit | phase 2, sprite 61 |
| 3/4 | - | bubbleman_jump_track $870E | 62 | 3 on shot | 4-pellet bursts when |dy|<3 | - |

Hit response is standard (hit timer $12 at $8786). The hitbox stays index $01 (24x24) and there is no shield.

### Projectiles
- **$5B Bubble Lead.** bubble_shot_ai, bank0E $B720.
  - Table: flags $85 (gravity, hurts the player), x vel 1.00 toward the player, y vel 3.76 (3.461) up.
  - On landing while falling (floor probe 8 px), y vel is set back to $03.76, so it bounces with the same arc every time: about 59 f long, 51 px high and 59 px forward with water gravity. It rests on the floor at y 184.
  - If the horizontal probe hits a solid tile, it despawns (`lsr flags`). It also despawns off-screen.
  - Hitbox 16x16, damage 4, not shootable. Anims 0/1 (190/191, 5 f each).
- **$5A buster pellet.** Null AI.
  - Moves straight horizontally at $04.40 = 4.25 px/f, toward the player's side, with no gravity and no tile collision.
  - Despawns off-screen.
  - Hitbox 16x8, damage 2, not shootable. Anims 0-2 (187-189, 5 f each). It is buster-like, as suspected.

### Key numbers (bank0B unless noted)
| name | value | addr | file |
|---|---|---|---|
| floor flags | $83 | $8665 | 0x2C675 |
| alignment threshold | |dy| < 3 | $8687 / $8723 | 0x2C697 / 0x2C733 |
| lead count | rng mod 3 + 1 | $868F | 0x2C69F |
| lead interval | $1F | $86A5 | 0x2C6B5 |
| aim y / speed | $50 / $01.60 | $86BE / $86C3,$86C7 | 0x2C6CE / 0x2C6D3,0x2C6D7 |
| rise top / sink vel | y < $50 / $FF.00 | $86F7 / $86FB | 0x2C707 / 0x2C70B |
| pellets per burst / interval | 4 / $12 | $872C / $8735 | 0x2C73C / 0x2C745 |
| half-extents x / y | 9 / 12 | $878B / $878F | 0x2C79B / 0x2C79F |
| lead bounce vel | $03.76 | bank0E $B737/$B73C | 0x3B747/0x3B74C |
| water table | $40,$1E / 0,4 / $04,$05 / $DF,$80 | bank0E $8A6D | 0x38A7D |

### Anim usage
- **61:** anim 0 (145) held. Anim 1 (150, shooting) is forced per lead, then wraps to 0.
- **62:** 0/1 swim (148/149, 6 f), with anim 2 reset to 0 by the AI. Anim 3 is forced per pellet and plays 3, 4, 5 (151, 152, 151), then wraps to 0.
- **60:** entrance only; it ends on anim 5.

### Arena
- **Room layout:** stage 3, screen 21. The floor is solid from y 192, so Bubble Man stands at y 180.
  - Water fills x 16-239, y 48-191, plus the door gap at x 0-15, y 64-127.
  - A spike row (class 3) runs along y 32-47 under the solid ceiling at y 0-31.
  - Walls: x 0-15 below y 128, and x 240-255.
- **Ceiling spikes:** a full water jump (5.5 px/f, 0.117 gravity) rises about 129 px and puts the player's head into the spikes. Bubble Man stops at y 79, so he never reaches them.
- **Doors ($2F):**
  - Screen 21: (8, 79) and (8, 111).
  - Corridor pairs: screens 19 and 20 at (248, 79) and (248, 111).
- **Fight start:** nothing special.
- **Note for the MM6 port:** decide whether to emulate the 4/5 water slowdown.

### Uncertainties
- **Bubble Lead probe bug:** bubble_shot_ai writes 7 to temp_00 instead of temp_01. The ROM bytes are `A9 07 85 00`, so the horizontal wall probe uses a stale temp_01. The intended value is probably 7.
- **Anim 2 of sprite 62:** whether it is ever displayed for one frame depends on the AI/renderer order.
- **Wall slide:** in phase 3 a wall only snaps x, so he slides up along the wall. This is inferred from the code, not tested.

### Bubble Man: ROM-derived data (also in mm2_bosses.json)

- Init: x=200 y=40 flags 0x83 sprite 0x60 -> active sprite 0x61; hitbox index 0x01 -> contact range [18, 20] = hitbox 24x24; weapon ranges {'row1': [16, 16], 'row2': [20, 20], 'row3': [24, 24], 'row4': [28, 28]}; entrance floor probe [10, 12], pose held at anim 5.
- Boss room: screen 21 (room 7, flags 0x00). CHR pages for tiles $A0-$FF: $A0-$AF @ 0x1D810, $B0-$BF @ 0x1D910, $C0-$CF @ 0x1DA10, $D0-$DF @ 0x1DB10, $E0-$EF @ 0x1DC10, $F0-$FF @ 0x1DD10.
- Sprite palettes in the room (NES colours, colour 0 transparent): [[17, 15, 44, 17], [15, 15, 32, 56], [15, 15, 48, 25], [15, 15, 48, 25]].
- Boss sprite types (slot-1 table): $60: def $FCD1 (file 0x3FCE1), 6 anims x 9 f, frame ids 91,91,91,91,92,93; $61: def $FCD9 (file 0x3FCE9), 2 anims x 9 f, frame ids 91,96; $62: def $FCDD (file 0x3FCED), 6 anims x 6 f, frame ids 94,95,94,97,98,97.
- Projectile types (weapon-slot table): $5A: def $FEF4, 3 anims x 5 f, flags 0x81, hitbox [16, 8], contact dmg 2; $5B: def $FEF9, 2 anims x 5 f, flags 0x85, hitbox [16, 16], contact dmg 4.

---

## Quick Man (boss_id 4, stage 4)

Conventions: velocities whole.sub hex (sub/256) + px/frame; y_vel positive = up; x_vel is a magnitude applied in the facing direction (boss_flags bit6 = right). Normal gravity: the boss physics subtracts $00.41 (0.254 px/frame²) per frame while flags bit2 is set.

### Behaviour
- **Loop:** 3 jumps (phase 2), then a 62-frame run (phase 5), then 3 jumps again. The next jump starts the frame after landing, with no pause on the ground.
- **Each jump:**
  - `flags=$87`, then face the player (`calc_player_boss_distance`, d = |boss_x - player_x|).
  - Pick the arc: `arc = rng_seed mod 3`. The velocity is x_vel = src/div (`divide_16bit`, 8.8 result).

  | arc | y_vel | src | div | airtime / apex (flat) | lands |
  |---|---|---|---|---|---|
  | 0 | 07.00 | d | $38 (56) | 57 f / 100 px | about on the player |
  | 1 | 08.00 | (d+$20)&$FF | $40 (64) | 65 f / 130 px | about 32 px past the player (src wraps for d ≥ 224, giving a tiny x_vel) |
  | 2 | 04.00 | max(0,(d+$20&$FF)-$40) | $20 (32) | 33 f / 33.5 px | about 32 px short |

  - Examples (arc0/arc1/arc2): d=64 → 01.24/01.80/01.00; d=128 → 02.49/02.80/03.00; d=192 → 03.6D/03.80/05.00.
- **Boomerangs:** these fire only on jump #2 (`boss_action_timer==2`), on the frame y_vel turns negative (the apex).
  - Pose: sprite $55 anim 1 for 7 frames.
  - Count: 3 × type **$59**. Each spawns at the boss position and is aimed by `calc_velocity_toward_player` at speed **04.00 on the major axis**.
  - Targets: (player_x, player_y−24), (player_x, player_y), (player_x, player_y+24). The code does this by temporarily editing the player's `ent_y_px` (−$18, then +$18 per boomerang, then restored).
- **Run (phase 5):**
  - Sprite $58. Faces the player once.
  - x_vel whole = 2. The sub byte is not written: it is left over from the 3rd jump's calculation, so the speed is 2.00–2.FF.
  - Lasts 62 frames, with gravity on and a wall probe. A 16-px step in the room stops him, and he keeps running in place.
  - Then back to the jump cycle with sprite $55.
- **Custom hit response:**
  - A deflected or zero-damage weapon (`boss_check_weapon_hit` returns `temp_02==2`: Leaf, Bubble, Quick Boomerang, Metal Blade) **stuns** him: x_vel 0, y_vel FF.C0 (he falls), sprite $57, phase 4 for 62 frames.
  - Each further deflected hit restarts the stun. After it ends, phase 3 (sprite $56) for one frame re-faces the player, then a fresh 3-jump cycle.
  - Damaging hits (`temp_02==1`) only set `boss_hit_timer=$12`. Crash's deflect path returns 1, so Crash never stuns him.
- **No input checks.** Time Stopper drains 1 HP every 30 frames (coordinator).

### State machine (boss_phase = table index + 1)
| phase | state | handler (bank0B) | sprite | anim | does | next |
|---|---|---|---|---|---|---|
| 1 | – | boss_entrance_ai $80D3 | 54 | 0-9 | entrance | ph2, sprite $55, action_timer 0 |
| 2 | 0 | quickman_phase2_ai $87AC | 55 | 0 held | flags $87, face, arc pick, set velocities, ai_state=1, action_timer++ | state 1 (same frame) |
| 2 | 1 | @skip_2 $8802 + quickman_check_anim $8826 | 55 | 0 held; 1 at the jump-2 apex | wall/floor probe (8,12); apex throw; landing (y_vel<0 before the probe and floor solid) → state 0 | after 3 landings: quickman_phase_transition X=1 → ph5, sprite $58 |
| 5 | 0→1 | quickman_phase5_ai $88C1 | 58 | 0-3 loop (6 f) | flags $87, face, x_vel=2, timer=$3E | after 62 frames: transition X=0 → ph2, sprite $55 (the last frame runs physics twice) |
| 4 | $3E countdown | quickman_phase4_ai $88B8 | 57 | static | stunned, falls | 0 → $88E7: ph3, sprite $56, boss_flip_and_check_wall (11,12) |
| 3 | – | quickman_phase3_ai $8899 | 56 | static | face the player | transition X=0 → ph2, sprite $55 |

The phase table `quickman_phase_lo/hi` ($894C/$8951) **has 5 entries** in the ROM ($80D3, $87AC, $8899, $88B8, $88C1), so phase 5 (run) is real and reachable.

### Projectile $59 – Quick Boomerang (bank0E `quick_boomer_ai` $B6E3, file 0x3B6F3)
- **Sub-states** (stored in `ent_parent_slot`, 0 at spawn):
  - 0: decrement `ent_state` (Quick sets it to $25). It flies 36 frames (144 px on the major axis) and stops on the 37th frame (velocity 0, `ent_state=$1F`).
  - 1: hovers for 31 frames. On the 31st decrement, `calc_entity_velocity` re-aims at the player's *current* position at 04.00 (major axis).
  - 2: straight line at that velocity.
- **Despawn:** off-screen only (x<8, x≥$F8, y≥$F0). It can leave the screen during the first flight. It is not removed when it hits the player.
- **Stats:** hitbox 8×8 (behaviour index 4), contact damage 4. Not shootable (flags $81). No gravity.
- **Animation:** wpn sprite $59, anims 0-3 (fid 183-186), 4 frames each.

### Key numbers (bank0B unless noted; the file offset is the operand byte)
| what | value | addr / file |
|---|---|---|
| jump flags | $87 | $87B2 / 0x2C7C2 (also $88C7) |
| arc modulus | 3 | $87BE / 0x2C7CE |
| +32 / −64 | $20 / $40 | $87CA / 0x2C7DA, $87CF / 0x2C7DF |
| jumps per cycle | 3 | $881E / 0x2C82E |
| throw on jump | 2 | $8840 / 0x2C850 |
| boomerang count | 3 | $885E / 0x2C86E |
| aim y offsets | −$18, +$18 per boomerang | $8859 / 0x2C869, $8886 / 0x2C896 |
| boomerang flight-1 timer | $25 | $8872 / 0x2C882 |
| boomerang speed | 04.00 | $8877 / 0x2C887; bank0E $B716 / 0x3B726 |
| boomerang hover | $1F | bank0E $B6F1 / 0x3B701 |
| run x_vel whole | 2 | $88CF / 0x2C8DF |
| run frames | $3E | $88D4 / 0x2C8E4 |
| stun frames | $3E | $8947 / 0x2C957 |
| stun y_vel | FF.C0 | $8934, $8939 |
| hit timer | $12 | $8925 / 0x2C935 |
| probe half-extents | x 8, y 12 | $8904 / 0x2C914 (phase-2 copy at $8803) |

Tables:
- `quickman_y_vel_table` $8893 (0x2C8A3) = 07, 08, 04
- `quickman_jump_dist_tbl` $8896 (0x2C8A6) = $38, $40, $20
- `quickman_phase_id_table` $88B4 = 2, 5
- `quickman_sound_table` $88B6 = $55, $58. These are really **sprite types** passed to `boss_set_sprite`, not sounds.

### Anim usage
- **54:** entrance.
- **55:** jumping. Anim 0 (fid 124) is held by the AI, which writes `boss_anim_frame=0` every frame while anim_id==0. Anim 1 (fid 123) is the throw pose: 7 frames, then it wraps to 0.
- **56:** one-frame recovery (fid 118).
- **57:** stun (fid 119).
- **58:** run cycle, fid 120/122/121/122, 6 frames each.

### Arena
- **Boss room:** screen 23.
- **Doors in the ROM** (bank4 STAGE_SPAWN2, indices 8-13, type $2F):
  - (21, 248, 79), (21, 248, 111)
  - (22, 248, 79), (22, 248, 111)
  - **(23, 8, 79), (23, 8, 111)**
- **The enemy JSON is missing the last two** (screen 23, x=8). The ROM list ends at index 14.
- **Floor:** tops are y=192 at x 16-47 and 208-239; y=176 at x 48-79, 112-143 and 176-207; y=160 at x 80-111 and 144-175.
  - Boss centre y = top − 12, so 180, 164 or 148.
  - Start x=200 lands on the 176 step (y=164).
- **Walls and ceiling:** walls at x 0-15 (door gap y 64-127) and x 240-255. No ceiling.
- **Tiles:** no special tiles.

### Uncertainties
- The run sub-speed and the double physics step on the run's last frame are frame-exactness quirks.
- The deflect stun is read from the code and has not been checked in an emulator.
- Airtime figures assume a flat landing height.

### Quick Man: ROM-derived data (also in mm2_bosses.json)

- Init: x=200 y=40 flags 0x83 sprite 0x54 -> active sprite 0x55; hitbox index 0x01 -> contact range [18, 20] = hitbox 24x24; weapon ranges {'row1': [16, 16], 'row2': [20, 20], 'row3': [24, 24], 'row4': [28, 28]}; entrance floor probe [9, 12], pose held at anim 9.
- Boss room: screen 23 (room 17, flags 0x00). CHR pages for tiles $A0-$FF: $A0-$AF @ 0x1D010, $B0-$BF @ 0x1D110, $C0-$CF @ 0x1D210, $D0-$DF @ 0x1D310, $E0-$EF @ 0x1D410, $F0-$FF @ 0x1D510.
- Sprite palettes in the room (NES colours, colour 0 transparent): [[15, 15, 44, 17], [15, 15, 32, 56], [15, 15, 48, 40], [15, 15, 40, 21]].
- Boss sprite types (slot-1 table): $54: def $FC8A (file 0x3FC9A), 10 anims x 6 f, frame ids 7C,6E,6F,70,71,72,73,74,75,70; $55: def $FC96 (file 0x3FCA6), 2 anims x 7 f, frame ids 7C,7B; $56: def $FC9A (file 0x3FCAA), 2 anims x 17 f, frame ids 76,76; $57: def $FC9E (file 0x3FCAE), 2 anims x 127 f, frame ids 77,77; $58: def $FCA2 (file 0x3FCB2), 4 anims x 6 f, frame ids 78,7A,79,7A.
- Projectile types (weapon-slot table): $59: def $FEEE, 4 anims x 4 f, flags 0x81, hitbox [8, 8], contact dmg 4.

---

## Flash Man (boss_id 5, stage 5)

Conventions: velocities whole.sub hex + px/frame; y_vel positive = up; x_vel is a magnitude in the facing direction (flags bit6 = right). Normal gravity ($00.41 per frame).

### Behaviour
- **Walk (phase 2, sprite $5C):**
  - Gravity on. x_vel **01.06** (1.023 px/f), rewritten every frame, in his current facing.
  - He never re-faces the player while walking.
  - `boss_action_timer++` every walking frame. At **$BB (187)** he casts Time Stopper. Jumps do not reset the counter; only the end of a Time Stopper does.
- **Jump trigger while walking** (when `temp_03 != 0` after the update):
  - (a) The wall probe (boss_x±9, boss_y) hits a solid tile. In his room the 16-px ice steps count as walls.
  - (b) He takes a **damaging** hit that frame (`temp_02==1`). This happens because `temp_03` is left = boss_flags by `boss_apply_movement_physics` inside `boss_check_weapon_hit`, and the wall probe is skipped on that path.
  - Deflected hits do nothing.
  - There is **no B-press check** anywhere in the code.
- **Jump (phase 5, sprite $5D):**
  - Faces the player. y_vel **04.00**, x_vel **00.80** (0.5 px/f).
  - On flat ground: about 33 frames, apex 33.5 px, about 16 px forward.
  - "`flashman_hit_response`" ($8AD0) is really the jump exit. When `flashman_update_with_sound` returns A≠0 (landed: floor solid while falling; or A=$12 on a damaging hit), he goes back to phase 2 walking. A hit mid-jump makes him "walk" on in mid-air and fall.
- **Time Stopper:**
  1. Phase 2 → 3: x_vel 0, sprite $5A with **anim forced to 3**, sound **$21**.
  2. When the anim reaches **7** (anims 3, 4, 5, 6 × 7 frames = **28 frames**), the trigger fires:
     - Entity slot **$0F** is set to type **$5F** (ent sprite: twinkling star overlay over the whole screen), flags $80, x=y=$80, boss screen, zero velocity.
     - **game_mode=4**.
     - `palette_sprite` ($0366, the $3F10 mirror of the **universal backdrop**) = **$20 white**. Phase 4 writes **$0F** back every frame, so the backdrop is white for exactly one frame.
     - ai_state=6 (shots), action_timer=$1F, phase 4, sprite $5B.
  3. Phase 4 timing:
     - Anim 0 (fid 125) plays naturally for 17 frames.
     - In anim 1 (fid 131, held: AI writes anim_frame=0) he **faces the player every frame**. After **31** frames he fires shot 1, then one every **6** frames, **6 shots** in total.
     - After the 6th shot the AI sets anim_id=2. The next frame: game_mode=0, `lsr ent_flags+$0F`, action_timer=0, ai_state=0, face the player, sprite $5C, walk.
  4. The player's state machine is skipped for about **78 frames**: from trigger frame F28 to release frame F106, counted from the pose start.
- **What game_mode=4 freezes:**
  - `entity_update_dispatch` (bank0E $84EE) returns immediately, so the **whole player state machine** is skipped: input, walking, jumping and gravity, shooting, ladders, knockback motion.
  - The START menu check in the main loop still runs.
  - The player sprite is drawn by `render_entity_special`, so its animation is frozen. `invincibility_timer` is only decremented in `render_entity_normal` for slot 0, so i-frames and flicker are **paused** too.
  - `palette_anim_update` is skipped.
- **What keeps running during the freeze:**
  - The boss, including hits on him.
  - The player's shots already in flight (`update_entity_positions`, slots 2-15).
  - All enemy-slot AIs, including his shots. Only their animation freezes, via `render_weapon_special`.
  - Contact and projectile damage to the player.
- **Early release:** if the player is damaged during the freeze, `player_damage_knockback` (fixed $D332) sets **game_mode=0 and clears slot $0F**, so the freeze ends early. Flash keeps shooting to the end of phase 4. Boss death (`reset_sound_state`) also clears game_mode.
- **Shots:** type **$35** (`ENTITY_GENERIC_PROJ`, confirmed).
  - Spawn: (boss_x+8 when facing right / −8 when facing left, boss_y).
  - Aim: `calc_velocity_set_facing` with speed **08.00**, fixed dx **$60 (96)**. The target y is a *virtual* point, boss_y−$28+r, with r = `rng_seed mod $50`. The code writes it temporarily into the player's `ent_y_px` and restores it afterwards.
  - Result: x_vel 8.00 in the facing direction; y_vel = 8·(40−r)/96 up, in [+3.33 … −3.25] (±22.6°). This is a random vertical spread, **not aimed at the player's height**. Horizontal aim comes only from facing the player.
- **Player's Time Stopper:** refills Flash to 28 HP (coordinator).

### State machine
| phase | state | handler (bank0B) | sprite | anim | does | next |
|---|---|---|---|---|---|---|
| 1 | – | boss_entrance_ai $80D3 | 5A | 0-7 | entrance | ph2, sprite $5C, facing left (init flags $83) |
| 2 | – | flashman_phase2_ai $8964 | 5C | 0/1 (fid 134/135) 9 f loop | gravity, x_vel 01.06, timer++ | timer ≥ $BB → ph3; temp_03≠0 → ph5 |
| 5 | 0→1 | flashman_phase5_ai $8AAD | 5D | fid 132 | face, y 04.00, x 00.80 | land or hit → ph2 ($8AD0) |
| 3 | – | flashman_phase3_ai $89B6 | 5A | forced 3 → 7 (fid 127-130) | stand | anim 7 → freeze setup → ph4 |
| 4 | 6..1 = shots left | flashman_phase4_ai $8A0C | 5B | 0 (17 f), 1 held, 2 = end | backdrop $0F; shoot | anim 2 → ph2, game_mode 0 |

The phase table `flashman_phase_lo/hi` $8B16/$8B1B has 5 entries. The `boss_phase==6` guards are dead code.

### Projectile $35 – Flash buster shot
- **AI:** `kerog_physics_rts` bank0E $982B (file 0x3983B), which is just `apply_entity_physics`. No states.
- **Speed and lifetime:** x 8.00 px/f, y ±3.33 max, no gravity. Despawns off-screen after about 25 frames across the room.
- **Stats:** hitbox 8×8, contact damage **2**. Not shootable (flags $81) and passes through the player.
- **Animation:** wpn sprite $35, fid 149.

### Key numbers (bank0B; the file offset is the operand byte)
| what | value | addr / file |
|---|---|---|
| walk x_vel | 01.06 | $8972 whole / 0x2C982, $896D sub / 0x2C97D |
| Time Stopper period | $BB | $897B / 0x2C98B |
| sound | $21 | $8995 / 0x2C9A5 |
| start anim | 3 | $898D / 0x2C99D |
| trigger anim | 7 | $89C2 / 0x2C9D2 |
| sparkle type | $5F | $89C6 / 0x2C9D6 |
| game_mode | 4 | $89F0 / 0x2CA00 |
| backdrop | $20 then $0F | $89F4 / 0x2CA04, $8A0D / 0x2CA1D |
| shots | 6 | $89F9 / 0x2CA09 |
| first-shot delay | $1F | $89FE / 0x2CA0E |
| shot interval | 6 | $8A42 / 0x2CA52 |
| spread modulus | $50 | $8A4E / 0x2CA5E |
| target offset | −$28 | $8A59 / 0x2CA69 |
| shot speed | 08.00 | $8A71 / 0x2CA81 |
| virtual dx | $60 | $8A90 / 0x2CAA0 |
| jump y / x | 04.00 / 00.80 | $8ABE / 0x2CACE, $8AC3 / 0x2CAD3 |
| hit timer | $12 | $8AF9 / 0x2CB09 |
| probe | x 8, y 12 | $8AFF / 0x2CB0F |

Tables: `flashman_aim_offset_table` $8AAB (0x2CABB) = +8, −8.

### Anim usage
- **5A:** entrance; phase 3 uses anims 3-6 (forced start at 3, end detected at 7).
- **5B:** anim 0 (17 f, natural); anim 1 held while shooting; anim 2 is an end marker set by the AI.
- **5C:** walk loop.
- **5D:** jump, single frame.
- **5F** (ent kind, slot $0F, not slot 1): sparkle overlay, anims 0-8 (fid 136-144), 7 f each, still animating because slot $0F is drawn with `render_entity_normal`.
- **$59 is NOT a Flash sprite:** it is a Quick Man standing pose (fid 124).

### Arena
- **Boss room:** screen 19.
- **Doors** (ROM-verified, matches the JSON): (17, 248, 79/111), (18, 248, 79/111), (19, 8, 79/111).
- **Ice:** every solid tile in the room is metatile class 3, which is **ice ($07)** in Flash's stage. For the player, `floor_tile_eval` bank0E $8C94 sets `conveyor_type=$80`, so the floor is slippery. The boss only checks solidity.
- **Ceiling:** y 16-31.
- **Uneven floor tops:** x16-47: 192 | 48-79: 176 | 80-111: 160 | 112-143: 144 | 144-175: 176 | 176-207: 160 | 208-239: 144.
  - Boss centre y = top − 12.
  - Start x=200 gives y=148.
  - The steps trigger his jumps.

### Uncertainties
- The frozen-frame count and the jump-on-damage quirk are read from the code and have not been checked in an emulator.
- base.json lacks ent sprite $5F frames for the overlay.

### Flash Man: ROM-derived data (also in mm2_bosses.json)

- Init: x=200 y=40 flags 0x83 sprite 0x5A -> active sprite 0x5C; hitbox index 0x01 -> contact range [18, 20] = hitbox 24x24; weapon ranges {'row1': [16, 16], 'row2': [20, 20], 'row3': [24, 24], 'row4': [28, 28]}; entrance floor probe [9, 12], pose held at anim 7.
- Boss room: screen 19 (room 9, flags 0x00). CHR pages for tiles $A0-$FF: $A0-$AF @ 0x19E10, $B0-$BF @ 0x19F10, $C0-$CF @ 0x1D610, $D0-$DF @ 0x1D710, $E0-$EF @ 0x1DE10, $F0-$FF @ 0x1DF10.
- Sprite palettes in the room (NES colours, colour 0 transparent): [[15, 15, 44, 17], [15, 15, 32, 56], [15, 48, 48, 40], [15, 15, 48, 18]].
- Boss sprite types (slot-1 table): $5A: def $FCAC (file 0x3FCBC), 8 anims x 7 f, frame ids 84,7D,7E,7F,80,81,82,7F; $5B: def $FCB6 (file 0x3FCC6), 3 anims x 17 f, frame ids 7D,83,83; $5C: def $FCBB (file 0x3FCCB), 2 anims x 9 f, frame ids 86,87; $5D: def $FCBF (file 0x3FCCF), 1 anims x 1 f, frame ids 84; $5F: def $FCC6 (file 0x3FCD6), 9 anims x 7 f, frame ids 88,89,8A,8B,8C,8D,8E,8F,90.
- Projectile types (weapon-slot table): $35: def $FE63, 1 anims x 1 f, flags 0x81, hitbox [8, 8], contact dmg 2.

---

## Metal Man (boss_id 6, stage 6)

Conventions: speeds are given as whole.sub hex (sub/256) and as px/frame. y_vel positive = up (physics does `y -= y_vel`). x_vel is a magnitude applied in the facing direction (flags bit6 set = right). Gravity is normal in this room: 0x00.41 per frame (0.254 px/f²). All timers are in frames at 60 Hz.

### Behaviour
- **Standing (phase 2).** He stands on the belt floor at y=180 with sprite $64 and flags $87. He always faces the player and the belt never moves him.
- **What he checks each standing frame, in this order:**
  1. If the player pressed **B** this frame (`p1_new_presses & $02`), or `action_timer == $BB` (187 frames after landing or after the fight starts), he does a random jump **n = rng_seed mod 3**.
  2. Otherwise, if `|player_x - boss_x| < $48` (72 px), he does **jump 3** across the room. He goes left if boss_x >= 128 and right otherwise. The player's side does not matter.
- **Jump table** (n = 0/1/2/3):
  - y_vel: 06.ED / 05.A8 / 04.00 / 08.00 (6.926 / 5.656 / 4.0 / 8.0 px/f up)
  - x_vel: 0 / 0 / 0 / 02.20 (2.125 px/f)
  - Jumps 0-2 go straight up and use phase 3. Jump 3 uses phase 4.
- **In the air (phases 3 and 4, sprite $65):**
  - A countdown starts at 2. It goes down by 1 on every frame where y_vel < 0 (falling).
  - When it reaches 0 he hovers: y_vel is reset to 0, anim is forced to 1 (wind-up), and the countdown reloads with **18** (phase 3) or **64** (phase 4).
  - The anim plays 1 → 2, 9 frames each. On the first frame of anim 2 he throws one **Metal Blade $5C** aimed at the player at 4.00 px/f on the major axis, with sound $23.
  - Result: the first blade comes about 9 frames after the apex, then one more every 18 falling frames until he lands.
- **Simulated arcs, starting at y=180:**

  | n | Apex y | Blades | Airtime | Other |
  |---|---|---|---|---|
  | 0 | 82 | 3 | ~79 f | |
  | 1 | 114 | 2 | ~58 f | |
  | 2 | 146 | 1 | ~34 f | |
  | 3 | ~50 | 1 | ~66 f | travels ~140 px; from x=200 he lands near x=59 |

- **Landing:** x_vel=0, sprite $64, action_timer=0, back to phase 2. A phase 4 landing passes through phase 3 for one extra frame.
- **Facing in the air:** movement uses the flags saved when the jump started (boss_ai_state). After physics, his facing is pointed at the player again every frame, so the sprite keeps looking at the player.
- **Conveyor flip:** `metalman_palette_flash` runs on every frame of phases 2-4, including hit-stun frames. It increments a 16-bit counter ($05A7 lo / $05A9 hi). When the counter reaches **$0177 = 375 frames (6.25 s)** it resets to 0, and unless `current_stage == $0C` (the Wily refight stage) it does three things:
  1. XORs `conveyor_face_r ($45)` and `conveyor_face_l ($46)` with $40, which reverses **every** belt.
  2. Rewrites the belt highlight colours.
  3. Writes $30 to `palette_sprite[0]` ($3F10, which mirrors the backdrop) for that one frame: a white "lightning" flash.
- **Fixed stats:**
  - Collision half-extents are x 7 / y 12. He never reaches the ceiling (y<32).
  - HP 28, contact damage 6.
  - Hitbox index 1 (24x24) for the whole fight. No shield.
  - Standard hit response (`boss_hit_timer = $12`).

### State machine
| phase | handler | sprite | anim | does | next |
|---|---|---|---|---|---|
| 1 | boss_entrance_ai (generic) | 63 | pose 5 | drops in, fills HP | 2 (action_timer=0, ai_state=0, sprite $64) |
| 2 | metalman_phase2_ai bank0B $8B2E (0x2CB3E) | 64 | anims 0-3 loop freely (frames 159,160,161,160, 7 f each) | flags=$87, faces player (temp_00=\|dx\|); B or timer==$BB → jump rng%3; else \|dx\|<72 → flags $87 (x>=128) / $C7, jump 3; action_timer++ (jump frame: fire_blade sets 1, then ++ → 2); palette_flash (counter, physics, hit check, wall/floor check) | 3 (n 0-2) / 4 (n 3) |
| 3, 4 | metalman_jump_phase $8BB5 (0x2CBC5) | 65 | anim 0 (156) held; anim 1 (157) forced at each hover; anim 2 (158) throw | flags=ai_state; palette_flash; keeps floor-hit flag; faces player again. If y_vel<0: timer--; when it hits 0: timer=18/64, y_vel=0, anim 1. Floor hit: timer=0, phase--, x_vel=0, sprite $64. Anim 2 frame 0: spawn $5C, aim 4.00, sound $23 | 3→2; 4→3 (1 frame)→2 |

`metalman_fire_blade` ($8B74, file 0x2CB84) actually **starts a jump**: it sets sprite $65, timer=1, velocities and phase from the tables, and `ai_state = flags`. `metalman_aim_at_player` ($8B66) only stores the flags for jump 3. Both names are misleading.

### Metal Blade $5C
- **AI:** `entity_ai_ptr[$5C] = kerog_physics_rts`, bank0E $982B (file 0x3983B). This is the null AI: it only runs `apply_entity_physics`.
- **Spawn:** `spawn_entity_from_boss` places it at the boss's exact position, then `calc_velocity_toward_player` runs once with speed 04.00:
  - The axis with the larger distance gets 4.00. The other axis gets `minor / (major / 4.00)`, computed with two calls to `divide_16bit`.
  - If dy >= dx, the y axis counts as the major one.
  - y_vel points up if the player is above the blade, and down (negated) if the player is level with it or below.
- **Divide bug:** the result is exact when the major distance is a multiple of 4. Otherwise the `stx $09` bug in `divide_16bit` makes the minor speed slightly low. Examples:

  | dx | dy | ROM minor speed | Ideal |
  |---|---|---|---|
  | 81 | 40 | 01.E7 (1.902) | 1.975 |
  | 101 | 30 | 01.27 (1.152) | 1.188 |
  | 150 | 60 | 01.94 (1.578) | 1.600 |

- **Flight:** straight line, no gravity (flags $81), passes through terrain. It despawns when y >= 240 or when its screen x leaves 8..247. It has no lifetime timer.
- **Hitbox and damage:** 16x16 (behaviour 7), contact damage 3.
- **Not shootable:** flags bit1 is clear, so weapons pass through it. It does not deflect them either.
- **Anim:** weapon sprite $5C alternates anims 0 and 1 (frames 192, 193) every 4 frames.
- **Exact `divide_16bit` model:**
  - Start with the register `[t11:B:A:t10] = [0:n:0:0]`.
  - Repeat 16 times: shift the whole register left by 1, then compute `trial = [t11:B] - divisor`.
  - If there is no borrow: `t11 = hi(trial)` and set `t10 |= 1`. The low byte of `trial` is written to $09 (the bug), so **B is not updated**.
  - The result is A:t10 in 8.8.

### Numbers and tables (bank0B; file = addr - $8000 + 0x2C010)
- **Phase 2 triggers:**
  - Auto-jump timer $BB (187): operand at $8B3F (0x2CB4F).
  - B mask $02: $8B39 (0x2CB49).
  - Proximity $48 (72 px): $8B58 (0x2CB68).
  - Room mid $80 (128): $8B61 (0x2CB71).
- **Hover reloads:** 18 at $8BD1 (0x2CBE1), 64 at $8BD9 (0x2CBE9).
- **Blade speed** 04.00: lo $8C2B / hi $8C2F (0x2CC3B / 0x2CC3F).
- **Conveyor flip:** lo compare $77 at $8C5A (0x2CC6A). Wily stage check $0C at $8C68. Flash colour $30 at $8C6C.
- **Collision half-extents:** 7 at $8CAA, 12 at $8CAE.
- **Jump tables:**
  - `metalman_vel_y_sub_table` $8BA1 (0x2CBB1): ED A8 00 00
  - `vel_y_hi` $8BA5 (0x2CBB5): 06 05 04 08
  - `vel_x_sub` $8BA9 (0x2CBB9): 00 00 00 20
  - `vel_x_hi` $8BAD (0x2CBBD): 00 00 00 02
  - `metalman_phase_table` $8BB1 (0x2CBC1): 3 3 3 4
- **`metalman_palette_data`** $8CB5 (0x2CCC5): 10 10 10 15 15 10.
  - After a flip it copies entries 0,2,4 when $46 == 0 (belt moving left), or entries 1,3,5 otherwise.
  - The destination is `palette_anim_frames+5..7` (palette frame 0, BG palette 1, colours 1-3).
- **Phase table** `metalman_phase_lo/hi` $8CBB / $8CBF.

### RNG and player conditions
- **RNG:** only `rng_seed mod 3`, used for B-press and timer jumps.
- **B press:** pressing B while he stands makes him jump straight away. Every shot therefore provokes 1-3 blades. B is ignored while he is in the air.
- **Proximity:** a player within 72 px horizontally triggers jump 3.

### Arena (screen 21, room index 4)
- **Doors:** type $2F at (8,79) and (8,111) on screen 21. These are stage-6 secondary spawn indices 7 and 8 (`$BA07` / `$BA47` / `$BA87` / `$BAC7`, screen byte at file 0x1BA17). The entry shutters sit on screen 20 at x248.
- **Layout:**
  - Floor: the boss stands at y=180. The belt row runs y 192-207, x 16-239, collision type 6 (metatile class 3), with solid tiles below.
  - Walls: x 0-15 and 240-255. The left wall has an opening at y 64-127 (the door).
  - Ceiling: solid at y 0-31.
- **Belt detection (player side, bank0E):**
  - On every gravity step, `player_floor_tile_check` ($8C6A, 0x38C7A) probes the tiles under the feet at x+7 and x-7. When both are belts, the x+7 tile wins.
  - `floor_tile_eval` ($8C94) handles tile types 5, 6 and 7: it sets `conveyor_type = floor_conveyor_type_table[t-5]` ($8CF1: 01 02 80).
  - For belt tiles 5 and 6 it also sets `platform_facing = *($44 + conveyor_type)`, which reads $45 for type 5 and $46 for type 6, and sets the push speed `scroll_lock` = 01.00.
- **Belt push:** `player_handle_conveyor` ($889E, 0x388AE) runs from the idle and walking states.
  - Player facing the belt direction: speed += 1.00.
  - Otherwise: speed -= 1.00. If that underflows, the speed is negated and the player moves in the belt's direction.
  - An idle player is carried at 1.00 px/f.
  - In the air `conveyor_type` = 0, so there is no push.
- **Initial belt directions:** `game_init_respawn` ($80AB) runs on every life and sets $45=$40 (type-5 belts move right) and $46=$00 (type-6 belts move left). **The boss belt therefore starts moving LEFT**, then flips every 375 fight frames.
- **Belt animation:** the stage animates belts by BG palette cycling. Stage bank $BE00 holds 4 palette frames, advancing every 4 frames.
- **Fight start:** the first unprovoked jump comes 187 frames after the fight starts.
- **Flip counter is not reset per fight:** $05A7/$05A9 is cleared only at power-on and after any boss death (`reset_sound_state` $C289). After a player death in the room, the counter carries over from the last attempt, while the belt direction resets to its initial value.

### Anim usage
- **$63:** entrance only.
- **$64:** standing, anims 0-3 looping.
- **$65:** airborne.
  - Anim 0 is held while anim_id == 0.
  - Anim 1 is forced at each hover.
  - The blade spawns on the first frame of anim 2. After anim 2 the anim wraps to 0 and is held there.
- **$5C:** anims 0 and 1 alternate.

### Uncertainties
- **Belt direction labels disagree.** My trace of `player_handle_conveyor` and `player_horiz_movement` (scroll_dir bit6 = right, $46 starts at $00) says the type-6 boss belt moves LEFT at the start. MM2_ENEMIES_4-7 and DATA_REFERENCE label type 6 as "right". One emulator check would settle it.
- **The white flash may not always show.** It reaches the PPU only on frames where `palette_dirty` is set (every 4th frame from the stage palette animation), so it may be visible only sometimes and may last up to 4 frames.
- **Arc frame counts** come from a Python re-simulation, not an emulator trace. They may be off by ±1 frame.

### Metal Man: ROM-derived data (also in mm2_bosses.json)

- Init: x=200 y=40 flags 0x83 sprite 0x63 -> active sprite 0x64; hitbox index 0x01 -> contact range [18, 20] = hitbox 24x24; weapon ranges {'row1': [16, 16], 'row2': [20, 20], 'row3': [24, 24], 'row4': [28, 28]}; entrance floor probe [8, 12], pose held at anim 5.
- Boss room: screen 21 (room 4, flags 0x00). CHR pages for tiles $A0-$FF: $A0-$AF @ 0x0F010, $B0-$BF @ 0x0F110, $C0-$CF @ 0x0F210, $D0-$DF @ 0x0F310, $E0-$EF @ 0x16A10, $F0-$FF @ 0x16B10.
- Sprite palettes in the room (NES colours, colour 0 transparent): [[15, 15, 44, 17], [15, 15, 32, 56], [15, 15, 48, 21], [15, 15, 40, 21]].
- Boss sprite types (slot-1 table): $63: def $FCE5 (file 0x3FCF5), 6 anims x 9 f, frame ids 9C,99,99,99,9A,9B; $64: def $FCED (file 0x3FCFD), 4 anims x 7 f, frame ids 9F,A0,A1,A0; $65: def $FCF3 (file 0x3FD03), 3 anims x 9 f, frame ids 9C,9D,9E.
- Projectile types (weapon-slot table): $5C: def $FEFD, 2 anims x 4 f, flags 0x81, hitbox [16, 16], contact dmg 3.

---

## Crash Man (boss_id 7, stage 7)

Conventions: speeds are whole.sub hex and px/frame. y_vel positive = up. x_vel is a magnitude in the facing direction (bit6 = right). Normal gravity is 0x00.41/frame (0.254 px/f²). Frames at 60 Hz.

### Behaviour
**Walking**
- He paces on the floor at y=180 with sprite $6A and flags $83 (no gravity while walking). Walk speed is **01.47 (1.277 px/f)**.
- He turns when x < 56 while walking left, or when x >= 200 while walking right. At the fight start he is at x=200, walking left.
- He does **not** face the player while walking.

**What starts a jump** (only checked while walking, phase 3)
- The player newly presses **B** (`p1_new_presses & $02`).
- Or the landing countdown runs out. The countdown is `$05A7`, set to **$9C = 156** on every landing and decremented once per walking frame.
- At the fight start the countdown is 0, which means inactive. So **he never jumps until the player first presses B**. After that he jumps at least every 156 walking frames.

**The jump**
- Setup:
  - flags=$87 (gravity on), facing toward the player.
  - Those flags are saved to `crashman_saved_facing` ($05A9).
  - y_vel = **06.ED (6.926 up)**.
- Horizontal speed:
  - t = |dx| + 32, where dx is the player's x distance.
  - If `rng_seed & 1` = 1, then t = t - 64 (that is, |dx| - 32), clamped to 0 when |dx| < 32.
  - **x_vel = t / 55 px/f**, computed as `t*256/$3700` by `divide_16bit`. The divisor's low byte is 0, so the result is exact.
- Result:
  - Airtime from the floor is **56 frames**; the apex is 98 px up, at y=82.
  - With rng bit0 = 0 he lands about **32 px past the player**. With bit0 = 1 he lands about **32 px short** of the player.
- Movement in the air:
  - He switches to sprite $6B, phase 4.
  - Movement uses the saved facing.
  - After physics, his facing is pointed at the player again, so the sprite looks at the player.

**Animation and the bomb throw**
- Anim 0 is held while he rises.
- On the apex frame anim 1 is forced. Anim 2 follows 7 frames later.
- On the first frame of anim 2 he throws one **Crash Bomb $5E**, aimed at the player at **06.24 (6.141 px/f)**. This only happens if he is falling, no $5E is active, and an enemy slot is free.

**Landing** (the floor probe at y+12 finds a solid tile while he is falling)
- phase=2: walking restarts with flags = ai_state | $83, x_vel 01.47 and sprite $6A.
- The countdown resets to 156.
- He resumes the walking direction he had before the jump.

**Collision and stats**
- In the air, the wall and floor probes use half-extents x 11 / y 12. The room has no ceiling.
- HP 28, contact damage 4.
- Hitbox index 1 (24x24), unchanged. No shield.
- Standard hit response.

### State machine
| phase | handler | sprite | anim | does | next |
|---|---|---|---|---|---|
| 1 | boss_entrance_ai | 69 | pose 3 | entrance | 2 |
| 2 | crashman_phase2_ai bank0B $8CD1 (0x2CCE1) | 6A | anim 0 (boss_set_sprite) | flags=ai_state\|$83, y_vel 0, x_vel 01.47, phase++, one walking step | 3 |
| 3 | crashman_phase3_ai $8CF6 (0x2CD06) | 6A | anims 0-3 loop (frames 173,174,175,174, 7 f each) | B → jump (code at $8D06). Else if countdown≠0: countdown--, and jump if it reached 0. Walk turn at 56/200 (toggles bit6 of ai_state and flags). Physics only, no tile checks | 4 on jump |
| 4 | crashman_phase4_ai $8D80 (0x2CD90) | 6B | anim 0 (170) held; anim 1 (171) at apex; anim 2 (172) throw | flags=saved_facing; physics; wall/floor probe 11/12. Falling + floor → phase 2, countdown 156. Falling + anim 2 frame 0 + no $5E → spawn bomb. Rising and y_vel just went <0 → anim 1. Faces player again | 2 |

Misleading labels: `crashman_aim_y_offset` ($8D34) stores the **x** distance target. `crashman_hit_response` ($8DA7) is the falling/landing branch.

### Crash Bomb $5E (crash_bomb_ai bank0E $B767, file 0x3B777)
**State 0: flying**
- The anim is forced to 0.
- It probes with `check_vert_tile_collision` at x±7, and at y+8 when moving down (y_vel < 0), otherwise at y-8. A horizontal bomb therefore probes its **upper** corners. Walls, floor and ceiling are all detected by these corner probes.
- On a hit:
  - y snaps to the tile edge: moving down, y -= probe&15; otherwise y += 16 - (probe&15). For a wall hit this can shift the bomb up to 15 px vertically.
  - Velocity becomes 0, anim 1, sound $2E.
  - The timer is set to **31** and state becomes 1.

**State 1: fuse**
- The timer counts down. At 0 it switches to state 2 with timer=**56** and runs the wave check on the same frame.

**State 2: explosion waves**
- Whenever timer&7 == 0 it plays sound $2B and spawns a wave of $5F blasts. Then the timer is decremented.
- When the timer goes negative, the bomb is deleted.
- This gives **8 waves, 8 frames apart, over 57 frames**.

**Speed and aiming**
- Speed is 06.24 on the major axis, no gravity, flags $81.
- The minor axis is computed with `divide_16bit`, which has a bug. The divisor's low byte is $24, so the bug **always** applies here:

  | dx | dy | ROM result | Ideal |
  |---|---|---|---|
  | 80 | 40 | y 03.55 (3.332) | 3.070 |
  | 82 | 40 | y 02.DB (2.855) | 2.995 |
  | 150 | 60 | y 02.66 (2.398) | 2.456 |
  | 60 | 90 | x 04.00 (4.000) | 4.094 |
  | 40 | 40 | x 06.AA (6.664) | 6.141 |

  The last row shows the minor axis can come out faster than the major one.
- The exact routine is modelled in frag_metal.

**Other properties**
- Hitbox 16x16, contact damage 4. It cannot be shot: weapons pass through.
- It despawns if it leaves the screen first (y >= 240, or screen x outside 8..247). Upward bombs fly out because the room has no ceiling.
- Only one bomb can exist at a time.
- Anims:
  - Flying: anim 0 (frame 197).
  - Stuck: anim 1 (198) for 5 frames, then anims 2 and 3 (199, 200). The AI resets anim 4 to 2, so it blinks 199/200 every 5 frames.

### Explosion $5F (null AI, kerog_physics_rts bank0E $982B)
- It is spawned by `spawn_entity_from_parent` at the bomb position plus a table offset, with zero velocity.
- It **lives 4 frames**: anims 0-3 (frames 121-124) at 1 frame each, then anim 4 has frame 0, which auto-deletes it.
- Hitbox 16x16, contact damage 4. It cannot be shot.

**Wave layout**
- The offset tables are `scatter_offset_y/x_lo/x_hi` in bank0F at $E11F / $E12F / $E13F (files 0x3E12F / 0x3E13F / 0x3E14F). The player's Crash Bomber shares them.
- Each wave starts at index **start = (timer>>1) & $0C**.
- **ROM bug:** the loop count is also `start`, instead of 4 as in the player version (`sta temp_01` stores A; the `ldx #$04` is dead). A count of 0 wraps to 256, which fills every free enemy slot.

Offsets are (dx, dy) from the bomb:

| timer (frames after fuse) | indices | blasts |
|---|---|---|
| 56 (0), 24 (32) | 12-23 | 6 visible: (-16,-16) (16,-8) (-16,8) (8,8) (0,0) (0,16). Indices 16,17,20-23 read past the tables, land on another screen and are deleted on their first update |
| 48 (8), 16 (40) | 8-15 | (0,-16) (0,0) (-8,16) (16,16) (-16,-16) (16,-8) (-16,8) (8,8) |
| 40 (16), 8 (48) | 4-7 | (-8,-8) (16,-8) (-16,8) (8,0) |
| 32 (24), 0 (56) | 0..until no free slot (normally 15 → 0-14) | (-8,-8) (8,-16) (0,8) (16,0) (-8,-8) (16,-8) (-16,8) (8,0) (0,-16) (0,0) (-8,16) (16,16) (-16,-16) (16,-8) (-16,8) |

For the port, reproduce the ROM wave sizes (6 / 8 / 4 / up to 15). Cap the "all" waves at 15 or at the free slots.

### Numbers (bank0B unless noted; operand addresses)
- **Walking:**
  - Walk x_vel 01.47: $8CE2 / $8CE7 (0x2CCF2 / 0x2CCF7).
  - Walk flags \|$83: $8CD5.
  - Turn limits: 56 at $8D63 (0x2CD73), 200 at $8D69 (0x2CD79).
- **Jump triggers:** B mask $02 at $8CF9 (0x2CD09). Countdown $9C at $8DB0 (0x2CDC0).
- **Jump:**
  - Jump y_vel 06.ED: $8D15 / $8D1A (0x2CD25 / 0x2CD2A).
  - Target +32 / -64: $8D22 / $8D2F.
  - Divisor $37 (55): $8D37 (0x2CD47).
  - Air half-extents 11/12: $8D8E / $8D92.
- **Bomb:**
  - Speed 06.24: $8DDA / $8DDE (0x2CDEA / 0x2CDEE).
  - In bank0E: probe 7/8 at $B775 / $B779, fuse 31 at $B79D (0x3B7AD), wave timer 56 at $B7B3 (0x3B7C3).
- **Phase table:** $8E08 / $8E0C.

### RNG and player conditions
- **RNG:** `rng_seed & 1` at jump start chooses whether he overshoots or undershoots the player by 32 px.
- **B press:** pressing B while he walks makes him jump immediately. B is ignored in the air.
- **Player position:** the player's x sets the jump speed, and the player's position aims the bomb.
- **Facing:** he faces the player only while jumping.

### Arena (screen 19, room index 16)
- **Doors:** type $2F at (8,79) and (8,111) on screen 19. These are stage-7 secondary indices 7 and 8 (screen byte $BA07, file 0x1FA17). The entry shutters are at screen 18 x248.
- **Layout:**
  - Floor: solid from y=192, so the boss and player stand at y=180.
  - Walls: x 0-15 and 240-255. The left wall is open at y 64-127 (the door).
  - **No ceiling.**
- **Tiles:** there are no special tiles, and the AI makes no changes to the BG.
- **Fight start:**
  - Generic entrance from (200,40), then he walks left.
  - Countdown $05A7 starts at 0. It is cleared at power-on and on any boss death; it is shared with Metal Man's flip counter. After a player death in this room it may hold a leftover value.

### Anim usage
- **$69:** entrance.
- **$6A:** walk loop.
- **$6B:** anim 0 is held during the rise and again after the throw. Anim 1 is the apex pose for 7 frames. Anim 2 is the throw: the bomb spawns on its first frame.
- **$5E:** 0 while flying; 1, then a 2/3 blink loop when stuck.
- **$5F:** anims 0-3, 1 frame each.

### Uncertainties
- **Blast lifetime:** the 4-frame figure comes from the sprite definition (ticks 0, anim 4 frame 0), not from an emulator trace.
- **Size of the "all" waves:** they depend on how many enemy slots are free. That is normally 15, because the bomb itself takes one.
- **Off-screen blasts:** indices 16, 17 and 20-23 are assumed deleted on their first physics update. I did not verify whether they are drawn for one frame first.
- **Jump numbers:** the 56-frame airtime and the apex come from a Python re-simulation, not an emulator trace.

### Crash Man: ROM-derived data (also in mm2_bosses.json)

- Init: x=200 y=40 flags 0x83 sprite 0x69 -> active sprite 0x6A; hitbox index 0x01 -> contact range [18, 20] = hitbox 24x24; weapon ranges {'row1': [16, 16], 'row2': [20, 20], 'row3': [24, 24], 'row4': [28, 28]}; entrance floor probe [8, 12], pose held at anim 3.
- Boss room: screen 19 (room 16, flags 0x00). CHR pages for tiles $A0-$FF: $A0-$AF @ 0x16E10, $B0-$BF @ 0x16F10, $C0-$CF @ 0x17010, $D0-$DF @ 0x17110, $E0-$EF @ 0x17210, $F0-$FF @ 0x17310.
- Sprite palettes in the room (NES colours, colour 0 transparent): [[15, 15, 44, 17], [15, 15, 32, 56], [15, 15, 48, 48], [15, 15, 48, 22]].
- Boss sprite types (slot-1 table): $69: def $FD13 (file 0x3FD23), 4 anims x 9 f, frame ids AA,A7,A8,A9; $6A: def $FD19 (file 0x3FD29), 4 anims x 7 f, frame ids AD,AE,AF,AE; $6B: def $FD1F (file 0x3FD2F), 3 anims x 7 f, frame ids AA,AB,AC.
- Projectile types (weapon-slot table): $5E: def $FF06, 7 anims x 5 f, flags 0x81, hitbox [16, 16], contact dmg 4; $5F: def $FF0D, 5 anims x 1 f, flags 0x81, hitbox [16, 16], contact dmg 4.

