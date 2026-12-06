# MM4 enemies and stages 0-3 (Bright, Toad, Drill, Pharaoh) + shared engine rules

**Stage order = MM4 stage id order: 0 Bright Man, 1 Toad Man, 2 Drill Man, 3 Pharaoh Man** (this file); 4 Ring, 5 Dust, 6 Dive, 7 Skull are in `MM4_ENEMIES_4-7.md`. Stage bank = stage_id | $20, mapped at $A000.

Machine-readable data: `mm4_stage0-3.json` (same top-level keys as `mm3_stage0-3.json`: rom, format, sources, engine, stages, types, gimmicks; plus stage_order). Sprite frames, resolved CHR runs, probe tables and the full object lists are only in the JSON. ROM: Mega Man 4 (USA) (Rev 1).nes. Every offset below is a Rev 1 file offset (incl. the 16-byte header) or bank:address.

Sources: `/home/david/code/mega-mega-man/mm4/src` (bank3A/3B/3D behaviours, bank38 spawn engine, bank20 pal-anim engine, bank28/29 CHR directories, fixed/*.asm engine). Tables were read from the Rev 1 ROM with a small parser that matched every disassembly byte against the ROM. Nothing was run in an emulator.

## Rev 0 / Rev 1

The whole 512 KB PRG of the Rev 0 disassembly matches Rev 1 except 3 bytes: bank $2C $B74A (file 0x59F5A, Flash Stopper damage table entry for type $4A: Rev 0 $FF, Rev 1 $00, so type $4A is no longer frozen by Flash Stopper) and fixed $FFF0-$FFF1 (file 0x7FFF0, checksum-like bytes). No table moved; every address in the disassembly is valid for Rev 1.

## 1. Engine rules (shared with stages 4-7)

**File offsets.** bank N, CPU addr A (< $C000): file = 0x10 + N*0x2000 + (A & 0x1FFF). Fixed banks $3E/$3F at $C000-$FFFF: file = 0x10 + 0x7C000 + (A - $C000). Stage data is bank (stage_id|$20) mapped at $A000. CHR source windows (bank28 sets / bank29 streams) map bank N at $8000 and N+1 at $A000, so a source address >= $A000 is in bank N+1.

**Coordinates.** x = screen:px (ent_x_screen/ent_x_px), y = ent_y_px with ent_y_screen (0 = on the play screen). y grows downward. Velocities are px.sub (sub/256).

**Y sign.** ent_yvel: + = UP for entity_process_y_vel ($F2A7), the gravity move entity_player_collide ($F0F8, which for X != 0 is the generic enemy gravity+floor move, misnamed in the disassembly) and entity_move_up. entity_vert_dispatch_raw ($F434) uses the magnitude with the direction from ent_dir bit2 (down) / bit3 (up).

**Gravity.** $99 = $40 (0.25 px/f^2) for the player and all entities (set at fixed $C5xx, fixed_game_loop.asm:76); $15 under water (Dive). Terminal yvel F9.00 (-7 px/f). entity_stop_y sets yvel FF.00 (-1 +0/256: falling at 1 px/f before gravity). Spawned enemies start with yvel FF.00.

**Slots.** slot 0 player, 1-4 player weapons (only these hit enemies), 5-7 effects, enemies $08-$17 (free slot search $17 down to $08, fixed $FB6C). Damage/contact processing runs for slots >= 5 (3A:8097).

**Entity flags.** ent_flags: bit7 renderable/active, bit6 hflip = facing right (art faces LEFT), bit5 behind BG, bit4 world/screen-checked despawn, bit3 wide despawn margin, bit2 inert (not drawn, not animated, no AI tick, no contact or platform), bit1 solid platform (pushes the player out on all sides, push clamped to 8 px; fixed L_F843), bit0 one-way top platform (only while the player falls; fixed L_F7D8). Either of bits0-1 makes the object a floor.

**Spawn and despawn.** Spawn engine bank38 $8000, run each frame. Two cursors ($9E right, $9F left) over the stage list (sorted by screen, x); the window is camera .. camera+255. Entries entering the window are processed (L_8080): codes >= $C0 are BG palette / pal-anim commands (see stages[].commands), codes < $C0 spawn from the parameter tables bank38 $817F flags, $820F type, $829F shape, $832F sub-type (anim), $83BF HP, $844F velocity index -> xvel sub $84DF / px $84E6. Skipped if an active slot $08-$17 has ent_spawn_idx == this entry, or its bit in the $0100 bitmap is set (collected items). After init: entity_set_facing (dir 1 if left of the player else 2), entity_stop_y. Despawn (fixed $DB72): objects with flags bit4 on another screen are removed unless bit3, which allows 48 px ($30) beyond the screen edge; types $20-$23 get 2 screens; exempt: sub-types $55/$71, types $26,$96,$99,$BB,$BC,$4D. Any object below the screen (y_screen != 0) is removed. Removal sets ent_spawn_idx = $FF so the list entry can spawn again when it re-enters the window (killed enemies come back; collected items do not because of the $0100 bit).

**Sections, scroll locks and transitions.** Each section is a scroll lock; the camera only leaves it at its ends. Right edge of a section (camera screen-aligned, fixed L_CD24/L_CAFF): if the next descriptor & $E0 == $20 it is entered horizontally: L_CEE1 loads its palette set ($B550) and CHR stream ($B560), ALL entities are cleared (entity_clear_all), then a scripted scroll moves the camera 2 px/f and the player 0.5 px/f until screen-aligned (L_CB6E). Otherwise the $B540 table is searched for an entry at this screen with flag $20 (rightward warp). Vertical (top y < $08 while climbing, bottom y >= $E8): inside a vertical section the screen steps; at the section end the next descriptor bit7 (up) / bit6 (down) must match the direction, else the $B540 table is searched for this screen with flag $80 (up) / $40 (down) (L_CCD0), which jumps to dest section / dest screen. Vertical moves scroll 2 px/f (L_CDD5) and also run L_CEE1. Going back into the previous section is allowed (L_CCB1). Spawn cursors are reseeded from $B300[screen] on warps.

**Boss doors.** A section with descriptor bit4 is a boss-door section. On entry the door opens (L_E682: sound $2C, 4 rows replaced bottom-up every 4 frames with the metatiles listed at stage bank $B572-$B575 at PPU address $B570/$B571, attribute $B576-$B57B), the player keeps behind-BG off, weather_split_y = 0, then the scripted scroll above runs and the door closes behind (L_E751, data $B57C-$B589, sound $2C). Each Robot Master stage has two such sections (corridor, boss room). Collision type $50 marks the 8 shutter metatiles (2 doors x 4) on the screens before them; it is not solid (bit4 clear) - its own meaning was not found in code (uncertain).

**Checkpoints.** $C88B[stage*2 + $1F]: when the player reaches this screen the checkpoint index $1F advances (max 2). Restart at checkpoint c (1/2) reads fixed $C8A7 + stage*8 + c*4: start screen, start section, extra bank28 visual set (uploaded after the stage set if nonzero), BG palette set.

**Player start / teleport landing.** Stage start: screen 0, section 0, player x $80, flags $90, state $0A teleport-in: beam (sub $13) starts at y 0 and falls with gravity; it keeps falling while y < $40 or while the probe below hits solid, then lands (sound $33). Stage music $C85B[stage].

**Camera.** player clamped to x $10-$F0 at a scroll lock; vertical transition when y >= $E8 (down) or y < $08 while climbing (up); scroll 2 px/f.

**Shape byte, contact and weapon ranges.** ent_shape: bit7 deals contact damage, bit6 SHOOTABLE (the disassembly calls it invulnerable - wrong, see damage), low 6 bits = shape index. contact: player overlaps when |dx| < $F9F4[shape] and |dy| < $F9B4[shape] (8 less tall while sliding) (entity_same_screen $F95D). Weapon: |dx| < $FB1C[shape] + weapon X and |dy| < $FADC[shape] + weapon Y, weapon (Y,X) pairs at $FACE: (0,0),(2,6),(6,6),(14,14),(2,2),(10,10),(22,22). So the enemy half-box is ($FB1C,$FADC) and hitbox = twice that; contact = half-box + player half-box (6,10).

**Damage lookup, tink, invulnerability.** 3A:8097 per enemy each frame. Weapon hit test weapon_fire_check $FA34 over weapon slots 1..$FABE[weapon] (3,3,3,3,0,4,0,1,1,1,4,3,3,1). Damage d = bank($20|weapon):$B700[type]. If (shape & $40) == 0 and d == 0: the shot passes through. If d == 0 or shape bit6 clear: TINK (sound $2B) - the shot is replaced by type $03 bouncing back (xvel 4, yvel 4, horizontally reversed and up); Ring Boomerang (8), the wire (type $0B) and type $3B do not bounce; Skull Barrier just breaks. Otherwise (L_82A4): Ring passes through; Drill Bomb (9) turns into the explosion; charged buster shots (sub $20/$23) and Pharaoh full charge (sub $49) deal 3*d and keep flying if that kills; other shots are consumed. Apply (L_830F): sound $26, HP -= d (clamp 0), ent_stun = 8 (sprite flickers 8 frames; behaviour keeps running; NO invulnerability for normal enemies - every hit counts). Boss slot $0146: stun $30 and i-frames.

**Rain Flush, Flash Stopper, Skull Barrier.** Rain Flush (4): while the rain timer $013A runs and phase $0145 < $10, every unstunned enemy with nonzero $24:$B700 damage takes it once and is stunned for the rain duration. Flash Stopper ($C): while time-stop $013C/$013D runs, every non-inert enemy with nonzero $2C:$B700 entry gets stun $82 (frozen; behaviour stops), and shots use the buster table. Skull Barrier ($D): table value with bit7 kills the enemy outright; the barrier breaks on contact-damage enemies.

**Death.** HP 0: death-transform table 3A:$84E3[type]; nonzero -> the slot becomes that type (e.g. $1C -> $4C lights out, $37 -> $C8 bulb, $2B -> $2D). Otherwise the slot becomes type $9D sub $19 (explosion, sound $27, shape 0), which rolls the item drop.

**Contact damage to the player.** Player touch (shape bit7, player state < 6, not during anim-freeze $3C): HP -= 3A:$8413[type]; sound $24; state 6 (hurt, knockback); at 0 HP: death (sound $25, 300-frame timer, 16 orbs type $2E). Contact is skipped while player_state >= 6 (hurt and later states); post-hurt blink invulnerability was not traced here.

**Pickups.** Placed pickups are type $C1 (marks $0100 bit: never respawn) or $C2 (adaptor/weapon items, sub >= $51 -> weapon-get ceremony, no bit). Sub-types: $1A large HP 10, $1B small HP 2, $1C large weapon 10, $1D small weapon 2, $1E 1-UP, $1F E-tank. No gravity, never expire.

**Animation and sprites.** fixed $DC67: anim bank = $DFFA[type] at $A000 with bank-1 at $8000. Descriptor ($BE00/$BF00)[sub-type] = [last phase | bit7 alt-tables, duration, sprite ids...]; (last+1) phases, each shown duration+1 frames, looping; id 0 = despawn. Sprite record ($B800/$BA00)[id] (bit7 -> $B900/$BB00) = [count-1, position set, (tile, attr)*count]; positions ($BC00/$BD00)[posset + hflip] point 2 bytes before [dy, dx] pairs (a mirrored set exists for hflip). OAM attr = attr EOR $40 when facing right, OR $20 when flags bit5 or the sprite is below weather_split_y. Sprites are 8x8, sprite pattern table $1000: tile t is PPU $1000 + 16t. ent_stun low bits make the sprite blink.

**RNG.** LFSR-like bytes $E4-$E7 updated by ADC chains in the behaviours (carry not cleared); treat as uniform random.

**Item drops** (type $9D, bank3B $BB6C). Roll: 3B:BB6C-BB99, on the first frame of explosion phase 4. If $0132 bit7 (boss meter active) -> no drop. Else: A = $E6 + $E7 + C - entity_tick - borrow; $E6 = A; A = A - $E5 - borrow + frame_counter + C; $E7 = A; r = A mod 50 (div8 with divisor $32, remainder temp_03). Thresholds $BC8D = 0E,0A,08,03,02 scanned from index 4 down: the first index with r < threshold wins.

| r = roll mod 50 | chance | sub | item |
|---|---|---|---|
| 0-1 | 2/50 | $1C | large weapon energy (10 units) |
| 2 | 1/50 | $1E | 1-UP |
| 3-7 | 5/50 | $1B | small health (2 units) |
| 8-9 | 2/50 | $1A | large health (10 units) |
| 10-13 | 4/50 | $1D | small weapon energy (2 units) |
| 14-49 | 36/50 | - | nothing |

Drop setup: sub = $BC92[i] (1D,1A,1B,1E,1C), shape = $BC97[i] = 0, ent_hp = vertical probe $BC9C[i] (14,2D,14,2D,2D: v$14 = one point at y+4, v$2D = one point at y+8), var5 = $FF lifetime, entity_stop_y (yvel FF.00), PC $BBC3 (3B:BB9E-BBBF).

Drop behaviour: 3B:BBC3: entity_player_collide with probe ent_hp (falls with gravity $40/256, terminal 7 px/f, lands on solid ground), then entity_same_screen (shape 0: |dx|<16, |dy|<20): overlap -> collect. Else if var5 < 60 -> ent_stun = var5 (sprite flickers through the stun-flicker path); var5--; at 0 -> deactivate. Total life 255 frames, blinking for the last 59.

Collect: 3B:BBDE: entity_deactivate, then JMP (($BC92+sub)<<8 | $BC8C+sub): sub $1A,$1B -> $BC11 (player HP, meter X=0); $1C,$1D -> $BC15 (current weapon meter; nothing if current_weapon == 0, the buster); $1E -> $BBF1 (sound $1F, lives+1 unless 9); $1F -> $BC01 (sound $1F, e_tanks+1 unless 9). Refill amount $BC87+sub: $1A 10, $1B 2, $1C 10, $1D 2. Refill loop: refill_freeze = amount; per unit: stop at $9C (full), meter+1, entity_tick_frame, sound $29, frame_wait 3 frames; refill_freeze nonzero freezes all entity animation (fixed:$DCA1 (refill_freeze check before the stun/phase update at $DCA5)).

**Engine helpers** (names as in the disassembly; several are misnamed there):

- `entity_player_collide ($F0F8)`: MISNAMED in the disassembly: for X!=0 it is the generic gravity vertical move. If yvel<0 (falling) moves down with probe Y, else moves up with probe Y+1, then applies gravity; returns C=1 on floor/ceiling contact (snapped, yvel=FF.00 via entity_stop_y). The bank3B comments that read it as "player touching?/hit the player?" are wrong; read BCS as "landed". fixed_entity_physics.asm:242-330
- `entity_horiz_dispatch ($F3ED)`: dir bit0 -> entity_move_right with probe Y, bit1 -> entity_move_left with probe Y+1 (terrain collision, sets/clears hflip), C=1 wall. fixed_entity_physics.asm:785
- `entity_facing_dispatch ($F413)`: sets hflip from dir, moves by xvel WITHOUT terrain collision (entity_move_*_collide $F22D/$F24B are raw adds). fixed_entity_physics.asm:827
- `entity_vert_dispatch_raw ($F434)`: dir bit2 down / bit3 up by yvel magnitude, no terrain. fixed_entity_physics.asm (L_F434)
- `entity_process_y_vel ($F2A7)`: raw y move by signed yvel then gravity, no terrain.
- `entity_move_up ($F0C1)`: raw up move by yvel then terrain probe Y (vertical table), C=1 on ceiling.
- `entity_set_facing ($F4DC)`: dir = 1 (right) if entity x < player x (16-bit), else 2 (left).
- `entity_x_dist_px ($F6E6)`: |player.x - entity.x| low byte only (screen byte only used for sign), so distances wrap at 256.
- `entity_spawn_offset ($F49C)`: child pos = parent + (dx,dy) from fixed $F50B/$F573 (x px/screen) and $F5DB/$F643 (y px/page) indexed by $10; child flags = parent hflip | $90, timers/vars zeroed, sub-type set.
- `entity_init_pos ($F452)`: child at parent position, same init as above.
- `entity_track_player ($F7A6)`: computes 16-way target angle; ent_angle rotates ONE step toward it per call (or stays if equal); returns Y=angle (the target when equal); ent_dir = $F796[angle].
- `anim hold`: many states write ent_var3=0 each frame, which freezes the anim on its current phase; ent_var3 is the per-frame duration counter, ent_anim_phase the frame index (ENGINE.md section 10).
- `flags bit2 ($04)`: inert/invisible: entity not drawn (fixed_entity_core.asm L_DC55). Spawn flag $94 on type $40.

**Spawn offset table** (entity_spawn_offset index -> (dx, dy)): $02 (0, -16), $04 (12, -20), $0F (0, 16), $1A (-16, 2), $1B (16, 2), $11 (-36, 4), $12 (36, 4), $1C (0, 0), $1D (-8, 8), $1E (16, 16), $_src fixed $F50B/$F573 (dx lo/hi), $F5DB/$F643 (dy lo/hi), read from the Rev 1 ROM; [dx,dy] in px, +dy = down, $33 (-4, -8), $34 (4, -8), $39 (-8, 0), $3A (8, 0), $63 (8, -28), $64 (-8, -28), $65 (-8, 28), $66 (8, 28), $1C (0, 0), $1F (12, -12), $20 (-12, 12), $21 (-16, 0), $22 (16, 0), $23 (-12, -12), $24 (12, 12), $02 (0, -16), $0F (0, 16), $25 (-16, 16), $26 (16, -12), $27 (-20, -16), $28 (12, 16). fixed $F50B/$F573 (dx lo/hi) and $F5DB/$F643 (dy lo/hi), index passed in $10 to entity_spawn_offset $F49C (not mirrored by facing).

**Homing velocity table** (entity_track_player angle -> velocity): bank3A:$90AA xsub,$90BA xpx,$90CA ysub,$90DA ypx; dir from fixed:$F796; angle 0=up, 4=right, 8=down, 12=left (clockwise); 0: x 0.000 y 1.199 dir $08, 1: x 0.500 y 1.031 dir $09, 2: x 0.707 y 0.852 dir $09, 3: x 0.859 y 0.598 dir $09, 4: x 1.000 y 0.000 dir $01, 5: x 0.859 y 0.398 dir $05, 6: x 0.707 y 0.566 dir $05, 7: x 0.500 y 0.688 dir $05, 8: x 0.000 y 0.797 dir $04, 9: x 0.500 y 0.688 dir $06, 10: x 0.707 y 0.566 dir $06, 11: x 0.859 y 0.398 dir $06, 12: x 1.000 y 0.000 dir $02, 13: x 0.750 y 0.598 dir $0A, 14: x 0.707 y 0.852 dir $0A, 15: x 0.500 y 1.031 dir $0A.

### Collision types (metatile attribute $A400 high nibble)

| nibble | MM4 meaning | MM6 mapping |
|---|---|---|
| $00 | air | air |
| $10 | solid wall/floor | wall |
| $20 | ladder | ladder |
| $30 | spikes / instant death (solid; touching kills) | spike |
| $40 | ladder top (solid from above, climbable down; horizontal probes read it as ladder) | ladder top |
| $50 | boss shutter tiles (8 per stage, not solid; see boss_door) | air (door graphic) |
| $60 | water (Toad sewer end, Dive): Rush Marine water, the player spawns bubble effect type $66 sub $7E (bank3C L_948C; the disassembly calls it quicksand) | water |
| $70 | Drill stage hidden blocks: read as $0670[screen]&$F0 (air until the $5B trigger on that screen sets it, then $70 = solid) | wall once triggered (else air) |
| $80 | Toad screens >= 8: current pushing right 0.5 px/f | conveyor/current right (air) |
| $A0 | Toad screens >= 8: current pushing left 0.5 px/f | conveyor/current left (air) |
| $C0 | Toad screens >= 8: downdraft (yvel -= $4C/256 each frame); Pharaoh (stage 3): quicksand (solid, the player sinks at FF.DE and walks slower: xvel = word $37/$38 - $0080, unverified meaning of $37/$38) | stage 1: air with downward pull; stage 3: quicksand (wall + sink) |
| $90 | breakable block (not used in stages 0-3) | - |
| $B0 | Cossack wind (not used here) | - |
| bit4 | set = solid for every probe | - |

Counts over the reachable screens: stage 0: $00 4270, $10 2970, $20 52, $30 134, $40 6, $50 8; stage 1: $00 3873, $10 2229, $30 28, $50 8, $60 144 (screens 22-25), $80 89, $A0 43, $C0 306; stage 2: $00 2484, $10 2690, $20 40, $30 57, $40 5, $50 8, $70 236 (screens 16-19); stage 3: $00 4440, $10 2995, $30 81, $50 8, $C0 396 (screens 0-10).

### Terrain probe configs

vNN = vertical probe table fixed $D69E (lo) / $D6DE (hi): one y offset, several x points (used by entity_move_down/up and the gravity move entity_player_collide; Y = probe for falling, Y+1 for rising). hNN = horizontal probe table $D808/$D848: one x offset, several y points (entity_move_right with Y, entity_move_left with Y+1). Offsets are signed px from the entity origin; points = number of tiles tested. Entries v3B+ do not exist (the vertical pointer table ends where the horizontal one starts). The full decoded tables v00-v3A and h00-h3F are in engine.terrain_probe_configs. Ones used by the enemies here:

- v06: y +8, x [-11, 0, 11]
- v08: y +12, x [-11, 0, 11]
- v0A: y +16, x [-11, 0, 11]
- v0C: y +12, x [-11, 0, 11]
- v0D: y -16, x [-11, 0, 11]
- v11: y +0, x [0]
- v13: y +20, x [-11, 0, 11]
- v14: y +4, x [0]
- v15: y +0, x [-15, 0, 15]
- v2D: y +8, x [0]
- h0E: x +12, y [-7, 7]
- h10: x +12, y [-7, 0, 11]
- h12: x +12, y [-7, 0, 15]
- h14: x +12, y [-11, 0, 11]
- h1E: x +4, y [0]
- h1F: x -4, y [0]

### Shape table (index = shape & $3F): contact [|dx|,|dy|] / weapon half-box [x,y]

00 [16, 20]/[10, 10], 01 [16, 19]/[10, 9], 02 [24, 20]/[18, 10], 03 [32, 20]/[26, 10], 04 [40, 20]/[34, 10], 05 [48, 20]/[42, 10], 06 [56, 20]/[50, 10], 07 [64, 20]/[58, 10], 08 [72, 20]/[66, 10], 09 [80, 20]/[74, 10], 0A [32, 16]/[26, 6], 0B [24, 18]/[18, 8], 0C [32, 20]/[26, 10], 0D [20, 24]/[14, 14], 0E [12, 16]/[6, 6], 0F [11, 15]/[5, 5], 10 [24, 24]/[18, 14], 11 [16, 24]/[10, 14], 12 [12, 20]/[6, 10], 13 [24, 36]/[18, 26], 14 [24, 28]/[18, 18], 15 [16, 28]/[10, 18], 16 [16, 36]/[10, 26], 17 [16, 44]/[10, 34], 18 [56, 44]/[50, 34], 19 [56, 52]/[50, 42], 1A [16, 16]/[10, 6], 1B [20, 22]/[14, 12], 1C [11, 26]/[5, 16], 1D [20, 14]/[14, 4], 1E [20, 21]/[14, 11], 1F [24, 60]/[18, 50], 20 [16, 17]/[10, 7], 21 [16, 14]/[10, 4], 22 [32, 24]/[26, 14], 23 [18, 36]/[12, 26], 24 [18, 28]/[12, 18], 25 [12, 76]/[6, 66], 26 [56, 28]/[50, 18], 27 [12, 28]/[6, 18], 28 [12, 24]/[6, 14], 29 [16, 52]/[10, 42], 2A [72, 20]/[66, 10], 2B [20, 15]/[14, 5], 2C [40, 44]/[34, 34], 2D [48, 32]/[42, 22], 2E [28, 44]/[22, 34], 2F [56, 60]/[50, 50], 30 [40, 60]/[34, 50], 31 [28, 20]/[22, 10], 32 [28, 28]/[22, 18], 33 [24, 132]/[18, 122], 34 [14, 20]/[8, 10], 35 [248, 140]/[242, 130], 36 [17, 23]/[11, 13], 37 [32, 36]/[26, 26], 38 [16, 22]/[10, 12], 39 [18, 20]/[12, 10]

## 2. Stage format

Stage bank (stage_id|$20) at $A000:

- $A000/$A100/$A200/$A300: metatile top-left/top-right/bottom-left/bottom-right BG tile ids (256 metatiles of 16x16).
- $A400: metatile attribute: bits 0-1 palette, high nibble collision type.
- $A500 + 4*block: 32x32 block = 4 metatiles in order TL, TR, BL, BR.
- $A900 + 64*layout: screen layout, 8x8 blocks row-major (index = row*8 + col); row 7 shows only its top half (screen = 256x240).
- $B100/$B180/$B200/$B280: spawn list screen / x / y / code, $FF-terminated, max 128. $B300[screen]: first list index for that screen (seeds the cursors).
- $B500[screen]: layout index of each screen.
- $B530[16]: section descriptors (see format.rooms). $B540: warps, 4 bytes [screen, flags, dest section, dest screen], first byte >= $80 ends; flags $40 down, $80 up, $20 rightward warp.
- $B550[section]: BG palette set (0 = keep). $B560[section]: bank29 CHR stream. $B570-$B589: boss door open/close data. $B590 + 20*set: 16 BG colours, then 4 pal-anim program bytes for BG rows 0-3.
- $B700: not stage data (weapon damage tables live at $B700 of banks $20-$2D).

**CHR-RAM.** BG pattern table $0000-$0FFF, sprites $1000-$1FFF (8x8). Stage start uploads bank28 visual set number = stage id; each section entered later runs its bank29 stream (48 bytes per frame while scrolling), which may also replace sprite palettes 2-3. A checkpoint restart uploads the stage set, then the checkpoint's extra set. The JSON lists for every section the resolved tile runs (`bg_chr`, `sprite_chr`: PPU address, tile slots, count, file offset, source). Common sprite tiles $00-$8F come from bank $00 $8000 (file 0x00010) and $90-$9F from bank $04 $9300 (file 0x09310) in every stage.

**Palette animation** (bank $20 $B800, every frame, 4 slots = BG rows 0-3): a slot with bit7 set runs program p&$7F: descriptor ($BD2C/$BD6C)[p] = [count, step delay, frame ids...]; each step lasts delay+1 frames; frame id N writes the 3 colours at $B8C7+3N into that row (value >= $40 keeps the colour, bit7 writes the backdrop); id 0 ends the program and clears the slot. Program $87 also copies rows 2-3 into sprite palettes. Programs are started by the section palette set ($B5A0) or by spawn-list commands. Every program used in stages 0-3 is decoded in the JSON (rooms[].pal_anim, stages[].commands).

## 3. Stage 0: Bright Man (bank 0x20, music 0x00)

Start visual set 0x00 (bank28 $B8E0): SP2/SP3 [15, 15, 58, 25, 15, 15, 32, 22]; uploads: bank 0x10 $8000 -> PPU $0000 (4096 bytes, file 0x20010); bank 0x00 $8000 -> PPU $1000 (2560 bytes, file 0x00010); bank 0x04 $9300 -> PPU $1900 (256 bytes, file 0x09310); bank 0x04 $A000 -> PPU $1A00 (1024 bytes, file 0x0A010); bank 0x04 $A600 -> PPU $1E00 (256 bytes, file 0x0A610); bank 0x04 $A700 -> PPU $1F00 (256 bytes, file 0x0A710).

| section | screens | descriptor | scroll | pal set | stream | sprite tiles $A0-$FF after entry |
|---|---|---|---|---|---|---|
| 0 | 0-3 | 0x23 | h-scroll | - | 0x00 (not run, start section) | $A0-$DF 0x0A010, $E0-$FF 0x0A610 |
| 1 | 4-6 | 0x22 | h-scroll | - | 0x06 | $A0-$BF 0x0A010, $C0-$DF 0x0A810, $E0-$FF 0x0A410 |
| 2 | 7-7 | 0x80 | single screen / vertical, entered going up | - | 0x4B | $A0-$AF 0x0A010, $B0-$BF 0x12010, $C0-$CF 0x0A810, $D0-$FF 0x12110 |
| 3 | 8-10 | 0xA2 | h-scroll, entered going up | - | 0x1A | $A0-$BF 0x38710, $C0-$EF 0x11810, $F0-$FF 0x12310 |
| 4 | 11-15 | 0x24 | h-scroll | 1 | 0x06 | $A0-$BF 0x38710, $C0-$DF 0x0A810, $E0-$FF 0x0A410 |
| 5 | 16-16 | 0x80 | single screen / vertical, entered going up | - | 0x1A | $A0-$BF 0x38710, $C0-$EF 0x11810, $F0-$FF 0x0A510 |
| 6 | 17-24 | 0xA7 | h-scroll, entered going up | - | 0x13 | $A0-$DF 0x0A010, $E0-$FF 0x0A610 |
| 7 | 25-25 | 0x30 (boss door) | h-scroll | - | 0x00 | $A0-$DF 0x0A010, $E0-$FF 0x0A610 |
| 8 | 26-26 | 0x30 (boss door) | h-scroll | - | 0x2D | $A0-$FF 0x01010 |
| 10 | 27-30 | 0x63 | h-scroll, entered going down | - | 0x07 | $A0-$BF 0x38710, $C0-$DF 0x0A810, $E0-$EF 0x0A610, $F0-$FF 0x0A510 |

Warps: screen 11 down -> section 10 screen 27; screen 27 up -> section 4 screen 11.

Checkpoints: cp1 reached at screen 11 -> restart screen 11 section 4, extra set 0x42, palette set 1; cp2 reached at screen 25 -> restart screen 25 section 7, extra set 0x00, palette set 2. weather_split_y at start: $00.

Spawn-list commands: #29 scr 17 x 32: pal_anim row 0 program 0x85; #30 scr 17 x 32: bg_palette row 2 colours [15, 48, 23, 7]; #31 scr 18 x 48: pal_anim row 0 program 0x86; #32 scr 18 x 48: bg_palette row 2 colours [15, 40, 23, 7]; #46 scr 23 x 120: pal_anim row 0 program 0x86; #47 scr 23 x 120: bg_palette row 2 colours [15, 40, 23, 7]; #50 scr 24 x 136: bg_palette row 0 colours [15, 17, 1, 7]; #51 scr 24 x 136: pal_anim row 0 program 0x85; #54 scr 28 x 0: pal_anim row 0 program 0x86; #55 scr 28 x 0: bg_palette row 2 colours [15, 40, 23, 7].

Objects (index: screen x,y type sub):

0: 1 48,180 $37/2B, 1: 1 128,136 $1C/4C, 2: 1 208,116 $37/2B, 3: 2 192,88 $1C/4C, 4: 2 208,116 $37/2B, 5: 3 96,112 $1C/4C, 6: 3 176,148 $37/2B, 7: 3 240,116 $37/2B, 8: 5 16,176 $4E/79, 9: 5 56,197 $16/63, 10: 5 232,176 $4E/79, 11: 6 8,197 $16/63, 12: 7 64,112 $A7/60, 13: 8 216,184 $C1/1A, 14: 8 112,48 $3D/09, 15: 8 176,48 $3D/09, 16: 9 208,48 $3D/09, 17: 10 32,48 $3D/09, 18: 10 112,80 $3D/09, 19: 12 112,197 $16/63, 20: 13 32,197 $16/63, 21: 13 112,165 $16/63, 22: 14 24,144 $4E/79, 23: 14 48,165 $16/63, 24: 14 204,197 $16/63, 25: 15 128,176 $4E/79, 26: 15 160,197 $16/63, 27: 16 112,88 $C1/1C, 28: 16 160,48 $3D/09, 33: 18 210,129 $2F/2E, 34: 18 240,88 $1C/4C, 35: 19 114,129 $C9/AC, 36: 19 240,104 $1C/4C, 37: 19 242,97 $2F/2E, 38: 20 146,129 $2F/2E, 39: 20 224,56 $1C/4C, 40: 21 50,129 $C9/AC, 41: 21 208,104 $60/26, 42: 22 18,97 $2F/2E, 43: 22 144,72 $1C/4C, 44: 22 178,129 $2F/2E, 45: 23 128,72 $1C/4C, 48: 23 176,116 $37/2B, 49: 24 64,116 $37/2B, 52: 24 192,88 $1C/4C, 53: 26 216,0 $B8/00, 56: 28 50,97 $2F/2E, 57: 28 210,97 $2F/2E, 58: 29 114,97 $2F/2E, 59: 30 18,97 $C9/AC, 60: 30 192,88 $C1/1F, 61: 30 208,88 $C1/1E.

## 4. Stage 1: Toad Man (bank 0x21, music 0x01)

Start visual set 0x01 (bank28 $B901): SP2/SP3 [15, 32, 22, 41, 15, 48, 39, 18]; uploads: bank 0x10 $9000 -> PPU $0000 (4096 bytes, file 0x21010); bank 0x00 $8000 -> PPU $1000 (2560 bytes, file 0x00010); bank 0x04 $9300 -> PPU $1900 (256 bytes, file 0x09310); bank 0x04 $BE00 -> PPU $1A00 (512 bytes, file 0x0BE10); bank 0x06 $8000 -> PPU $1C00 (768 bytes, file 0x0C010); bank 0x04 $BD00 -> PPU $1F00 (256 bytes, file 0x0BD10).

| section | screens | descriptor | scroll | pal set | stream | sprite tiles $A0-$FF after entry |
|---|---|---|---|---|---|---|
| 0 | 0-7 | 0x27 | h-scroll | - | 0x00 (not run, start section) | $A0-$EF 0x0BE10, $F0-$FF 0x0BD10 |
| 1 | 8-8 | 0x40 | single screen / vertical, entered going down | - | 0x00 | $A0-$EF 0x0BE10, $F0-$FF 0x0BD10 |
| 2 | 9-14 | 0x65 | h-scroll, entered going down | 1 | 0x09 | $A0-$EF 0x0B810, $F0-$FF 0x0BD10 |
| 3 | 15-15 | 0x60 | h-scroll, entered going down | - | 0x00 | $A0-$EF 0x0B810, $F0-$FF 0x0BD10 |
| 4 | 16-17 | 0x21 | h-scroll | - | 0x00 | $A0-$EF 0x0B810, $F0-$FF 0x0BD10 |
| 6 | 18-18 | 0x60 | h-scroll, entered going down | - | 0x05 | $A0-$BF 0x0C410, $C0-$CF 0x0BA10, $D0-$DF 0x10310, $E0-$EF 0x0C810, $F0-$FF 0x0BD10 |
| 7 | 19-19 | 0x20 | h-scroll | 1 | 0x00 | $A0-$BF 0x0C410, $C0-$CF 0x0BA10, $D0-$DF 0x10310, $E0-$EF 0x0C810, $F0-$FF 0x0BD10 |
| 8 | 20-20 | 0x40 | single screen / vertical, entered going down | - | 0x0A | $A0-$EF 0x0B810, $F0-$FF 0x0BD10 |
| 9 | 21-21 | 0x60 | h-scroll, entered going down | - | 0x05 | $A0-$BF 0x0C410, $C0-$CF 0x0BA10, $D0-$DF 0x10310, $E0-$EF 0x0C810, $F0-$FF 0x0BD10 |
| 10 | 22-25 | 0x23 | h-scroll | 1 | 0x0C | $A0-$AF 0x0C410, $B0-$BF 0x07F10, $C0-$CF 0x0C310, $D0-$DF 0x10310, $E0-$EF 0x0C810, $F0-$FF 0x0BD10 |
| 11 | 26-26 | 0x30 (boss door) | h-scroll | 2 | 0x00 | $A0-$AF 0x0C410, $B0-$BF 0x07F10, $C0-$CF 0x0C310, $D0-$DF 0x10310, $E0-$EF 0x0C810, $F0-$FF 0x0BD10 |
| 12 | 27-27 | 0x30 (boss door) | h-scroll | - | 0x2E | $A0-$FF 0x01610 |

Warps: screen 15 down -> section 6 screen 18.

Checkpoints: cp1 reached at screen 19 -> restart screen 19 section 7, extra set 0x54, palette set 1; cp2 reached at screen 26 -> restart screen 26 section 11, extra set 0x00, palette set 2. weather_split_y at start: $00.

Spawn-list commands: #3 scr 1 x 248: pal_anim row 2 program 0x81; #7 scr 3 x 0: pal_anim row 2 program 0x82; #10 scr 3 x 248: pal_anim row 2 program 0x82; #13 scr 5 x 0: pal_anim row 2 program 0x83.

Objects (index: screen x,y type sub):

0: 1 16,32 $18/30, 1: 1 24,8 $35/5C, 2: 1 192,8 $35/5C, 4: 2 16,48 $18/30, 5: 2 64,8 $35/5C, 6: 2 224,8 $35/5C, 8: 3 16,64 $18/30, 9: 3 176,8 $35/5C, 11: 4 16,64 $18/30, 12: 4 144,8 $35/5C, 14: 5 16,64 $18/30, 15: 5 96,8 $35/5C, 16: 6 16,64 $18/30, 17: 6 16,8 $35/5C, 18: 6 224,8 $35/5C, 19: 7 16,64 $18/30, 20: 7 112,8 $35/5C, 21: 10 16,116 $1F/51, 22: 10 144,37 $61/90, 23: 11 16,116 $1F/51, 24: 11 192,116 $1F/51, 25: 12 16,116 $1F/51, 26: 12 112,37 $61/90, 27: 13 64,139 $C1/1B, 28: 13 80,139 $C1/1B, 29: 13 96,139 $C1/1B, 30: 13 112,84 $1F/51, 31: 14 24,21 $61/90, 32: 14 96,148 $1F/51, 33: 18 208,0 $2B/5B, 34: 18 208,127 $CD/38, 35: 18 244,107 $80/37, 36: 18 168,152 $CD/00, 37: 20 112,180 $1F/51, 38: 21 208,0 $2B/5B, 39: 21 208,127 $CD/38, 40: 21 244,107 $80/37, 41: 21 168,152 $CD/00, 42: 23 16,164 $70/98, 43: 23 128,164 $70/98, 44: 24 64,164 $70/98, 45: 24 240,164 $70/98, 46: 25 64,164 $70/98, 47: 27 216,0 $B8/00.

## 5. Stage 2: Drill Man (bank 0x22, music 0x03)

Start visual set 0x02 (bank28 $B922): SP2/SP3 [15, 15, 32, 39, 15, 15, 48, 22]; uploads: bank 0x10 $A000 -> PPU $0000 (4096 bytes, file 0x22010); bank 0x00 $8000 -> PPU $1000 (2560 bytes, file 0x00010); bank 0x04 $9300 -> PPU $1900 (256 bytes, file 0x09310); bank 0x1C $8000 -> PPU $1A00 (512 bytes, file 0x38010); bank 0x06 $9200 -> PPU $1C00 (256 bytes, file 0x0D210); bank 0x1C $8300 -> PPU $1D00 (256 bytes, file 0x38310).

| section | screens | descriptor | scroll | pal set | stream | sprite tiles $A0-$FF after entry |
|---|---|---|---|---|---|---|
| 0 | 0-1 | 0x21 | h-scroll | - | 0x3E (not run, start section) | $A0-$BF 0x38010, $C0-$CF 0x0D210, $D0-$DF 0x38310 |
| 1 | 2-2 | 0x80 | single screen / vertical, entered going up | - | 0x4C | $A0-$AF 0x38410, $B0-$BF 0x0FC10, $C0-$CF 0x38B10, $D0-$FF 0x0FD10 |
| 2 | 3-4 | 0xA1 | h-scroll, entered going up | - | 0x3E | $A0-$BF 0x38010, $C0-$CF 0x0D210, $D0-$DF 0x38310, $E0-$FF 0x0FE10 |
| 3 | 5-6 | 0x41 | single screen / vertical, entered going down | - | 0x48 | $A0-$AF 0x0EC10, $B0-$BF 0x0EF10, $C0-$DF 0x0A210, $E0-$EF 0x0FE10, $F0-$FF 0x0A710 |
| 4 | 7-9 | 0x62 | h-scroll, entered going down | - | 0x19 | $A0-$AF 0x0D010, $B0-$BF 0x0EF10, $C0-$CF 0x0D210, $D0-$DF 0x0A310, $E0-$EF 0x0FE10, $F0-$FF 0x0A710 |
| 5 | 10-10 | 0x80 | single screen / vertical, entered going up | - | 0x4C | $A0-$AF 0x38410, $B0-$BF 0x0FC10, $C0-$CF 0x38B10, $D0-$FF 0x0FD10 |
| 6 | 11-13 | 0xA2 | h-scroll, entered going up | - | 0x10 | $A0-$AF 0x38410, $B0-$BF 0x0D110, $C0-$CF 0x38B10, $D0-$FF 0x0D310 |
| 7 | 14-20 | 0x26 | h-scroll | - | 0x12 | $A0-$AF 0x0D010, $B0-$BF 0x0D110, $C0-$EF 0x0D610, $F0-$FF 0x0D510 |
| 8 | 21-21 | 0x30 (boss door) | h-scroll | 1 | 0x00 | $A0-$AF 0x0D010, $B0-$BF 0x0D110, $C0-$EF 0x0D610, $F0-$FF 0x0D510 |
| 9 | 22-22 | 0x30 (boss door) | h-scroll | - | 0x2B | $A0-$FF 0x01C10 |

Checkpoints: cp1 reached at screen 11 -> restart screen 11 section 6, extra set 0x43, palette set 0; cp2 reached at screen 21 -> restart screen 21 section 8, extra set 0x00, palette set 0. weather_split_y at start: $00.

Spawn-list commands: #33 scr 14 x 0: bg_palette row 2 colours [15, 15, 15, 15].

Objects (index: screen x,y type sub):

0: 1 16,112 $10/01, 1: 1 24,186 $50/86, 2: 1 136,154 $50/86, 3: 1 160,128 $10/01, 4: 1 216,122 $50/86, 5: 2 72,164 $46/1F, 6: 3 144,122 $56/86, 7: 3 240,122 $56/86, 8: 4 16,112 $10/01, 9: 4 64,122 $56/86, 10: 4 128,64 $10/01, 11: 4 192,128 $10/01, 12: 5 160,28 $8E/69, 13: 5 48,40 $C1/1A, 14: 5 48,76 $8E/69, 15: 5 112,156 $8E/69, 16: 6 144,28 $8E/69, 17: 6 96,172 $8E/69, 18: 6 208,184 $C1/1E, 19: 8 16,136 $10/01, 20: 8 112,120 $10/01, 21: 8 192,176 $10/01, 22: 9 16,168 $10/01, 23: 9 144,120 $10/01, 24: 10 144,133 $B0/9F, 25: 10 80,85 $B0/9F, 26: 10 48,181 $B0/9F, 27: 11 48,72 $C1/1F, 28: 12 32,176 $A1/67, 29: 12 160,112 $A1/67, 30: 12 224,80 $A1/67, 31: 13 32,48 $A1/67, 32: 13 192,144 $A1/67, 34: 14 144,72 $40/00, 35: 15 32,112 $6D/9A, 36: 15 112,72 $40/00, 37: 15 128,96 $6D/9A, 38: 15 192,64 $6D/9A, 39: 16 16,40 $40/00, 40: 16 88,96 $5B/71, 41: 16 128,64 $6D/9A, 42: 16 224,96 $6D/9A, 43: 17 40,160 $5B/71, 44: 17 80,72 $40/00, 45: 17 96,96 $6D/9A, 46: 17 208,72 $40/00, 47: 17 224,48 $6D/9A, 48: 18 40,144 $5B/71, 49: 18 112,72 $40/00, 50: 18 192,64 $6D/9A, 51: 18 240,40 $40/00, 52: 19 8,96 $5B/71, 53: 19 80,96 $6D/9A, 54: 19 176,104 $40/00, 55: 20 80,112 $6D/9A, 56: 22 216,0 $B8/00.

## 6. Stage 3: Pharaoh Man (bank 0x23, music 0x04)

Start visual set 0x03 (bank28 $B943): SP2/SP3 [15, 15, 32, 41, 15, 15, 48, 21]; uploads: bank 0x10 $B000 -> PPU $0000 (4096 bytes, file 0x23010); bank 0x00 $8000 -> PPU $1000 (2560 bytes, file 0x00010); bank 0x04 $9300 -> PPU $1900 (256 bytes, file 0x09310); bank 0x06 $A800 -> PPU $1A00 (512 bytes, file 0x0E810); bank 0x06 $AD00 -> PPU $1D00 (512 bytes, file 0x0ED10); bank 0x02 $B900 -> PPU $1C00 (256 bytes, file 0x07910).

| section | screens | descriptor | scroll | pal set | stream | sprite tiles $A0-$FF after entry |
|---|---|---|---|---|---|---|
| 0 | 0-6 | 0x26 | h-scroll | - | 0x00 (not run, start section) | $A0-$BF 0x0E810, $C0-$CF 0x07910, $D0-$EF 0x0ED10 |
| 1 | 7-10 | 0x23 | h-scroll | - | 0x00 | $A0-$BF 0x0E810, $C0-$CF 0x07910, $D0-$EF 0x0ED10 |
| 3 | 11-11 | 0x40 | single screen / vertical, entered going down | 1 | 0x00 | $A0-$BF 0x0E810, $C0-$CF 0x07910, $D0-$EF 0x0ED10 |
| 4 | 12-17 | 0x65 | h-scroll, entered going down | - | 0x0F | $A0-$BF 0x0E110, $C0-$CF 0x0D210, $D0-$FF 0x0E310 |
| 5 | 18-23 | 0x65 | h-scroll, entered going down | - | 0x3D | $A0-$AF 0x0EC10, $B0-$BF 0x0EF10, $C0-$CF 0x0E010, $D0-$FF 0x0E310 |
| 6 | 24-24 | 0x40 | single screen / vertical, entered going down | 2 | 0x00 | $A0-$AF 0x0EC10, $B0-$BF 0x0EF10, $C0-$CF 0x0E010, $D0-$FF 0x0E310 |
| 7 | 25-30 | 0x65 | h-scroll, entered going down | - | 0x04 | $A0-$BF 0x0E110, $C0-$CF 0x0E010, $D0-$FF 0x0E310 |
| 8 | 31-31 | 0x30 (boss door) | h-scroll | - | 0x00 | $A0-$BF 0x0E110, $C0-$CF 0x0E010, $D0-$FF 0x0E310 |
| 9 | 32-32 | 0x30 (boss door) | h-scroll | - | 0x2C | $A0-$FF 0x02210 |

Warps: screen 6 down -> section 3 screen 11.

Checkpoints: cp1 reached at screen 18 -> restart screen 18 section 5, extra set 0x44, palette set 3; cp2 reached at screen 31 -> restart screen 31 section 8, extra set 0x00, palette set 2. weather_split_y at start: $B8.

Spawn-list commands: #11 scr 5 x 0: bg_palette row 2 colours [15, 48, 38, 7]; #12 scr 5 x 0: bg_palette row 3 colours [15, 56, 23, 7]; #17 scr 10 x 0: bg_palette row 2 colours [15, 48, 38, 7]; #18 scr 10 x 0: bg_palette row 3 colours [15, 56, 23, 7]; #30 scr 18 x 0: bg_palette row 2 colours [15, 25, 9, 8].

Objects (index: screen x,y type sub):

0: 1 16,202 $15/00, 1: 1 128,48 $33/56, 2: 1 160,202 $15/00, 3: 2 16,202 $15/00, 4: 2 208,202 $15/00, 5: 3 32,80 $33/56, 6: 3 48,202 $15/00, 7: 3 224,202 $15/00, 8: 4 96,202 $15/00, 9: 4 160,202 $15/00, 10: 5 32,202 $15/00, 13: 6 16,64 $33/56, 14: 7 240,64 $33/56, 15: 9 16,202 $15/00, 16: 9 208,202 $15/00, 19: 10 208,168 $C2/52, 20: 13 32,128 $10/01, 21: 13 192,160 $10/01, 22: 14 96,128 $10/01, 23: 14 224,96 $10/01, 24: 15 48,128 $10/01, 25: 15 192,176 $9A/98, 26: 16 32,80 $9A/98, 27: 16 160,144 $9A/98, 28: 17 192,80 $9A/98, 29: 17 216,88 $C1/1F, 31: 19 16,108 $8E/69, 32: 19 240,108 $8E/69, 33: 20 48,176 $12/05, 34: 20 144,92 $8E/69, 35: 20 176,160 $12/05, 36: 21 64,160 $12/05, 37: 21 144,76 $8E/69, 38: 21 208,128 $12/05, 39: 22 80,96 $12/05, 40: 22 240,44 $8E/69, 41: 23 64,44 $8E/69, 42: 23 144,44 $8E/69, 43: 23 192,44 $8E/69, 44: 26 80,144 $12/05, 45: 26 224,80 $9A/98, 46: 27 48,128 $12/05, 47: 27 224,144 $9A/98, 48: 28 80,128 $12/05, 49: 28 208,160 $12/05, 50: 29 128,144 $9A/98, 51: 29 224,80 $9A/98, 52: 32 216,0 $B8/00.

## 7. Stage gimmicks

**bright_lights_out** (stage 0; 3D:AA86 (type $4C), 3A:9EE6/9F1D (types $C8/$38)): Killing a $1C flier turns it into $4C: explosion, and if no fade is running the BG palette fades to dark (fade_state 1, amount $10, every 5 frames). Killing a $37 walker turns it into $C8, which releases a bulb $38 that rises, then makes 3 blasts; the lights come back. See types 4C, C8, 38 for exact values.

**toad_rain** (stage 1; fixed $CFA1, L_CF93/L_C6C7): weather_split_y = $CFA1[section] (1 in sections 1,2,3,7,8, else 0): every sprite below that line is drawn behind the BG (rain layer). No gameplay effect.

**toad_wind** (stage 1; bank3C L_92C5): camera screen < 8: the player is pushed left 0.5 px/f (terrain-checked, slide probe while sliding) unless standing on a platform.

**toad_currents** (stage 1; bank3C L_9314): camera screen >= 8: tile under the player (probe $10) $80 -> push right 0.5 px/f, $A0 -> push left 0.5 px/f, $C0 -> yvel -= $4C/256 each frame (pulled down).

**toad_crush** (stage 1; bank3C): crush check: horizontal probe $3E/$3F (slide box) solid -> death; skipped in stage 4, or if y >= $B5/$B7 (from earlier reading; low confidence).

**drill_hidden_blocks** (stage 2; type $5B (3D:AD0C), fixed $D60E/$D230): IDLE: while anim phase == 0 and the player is not in its contact box (entity_same_screen, shape $21) the anim is held at phase 0 (L_ADC5 writes var3 = 0).
TRIGGER (player touches it, ent_hp == 0, L_ADD0): ent_hp = 1, var5 = 1, anim phase = 1, var3 = 0; pal_anim_prog+2 ($06F2) = $8E (BG palette row 2 runs pal-anim program $0E; the disassembly comment calling this a CHR upload is wrong), $06FA and $06F6 (row-2 delay and frame) = 0; $0670[this screen] = $70.
After that the sub-$71 anim runs; when it reaches phase 2: ent_hp = 2, anim held; then each frame while var5 != 0: wait until $06F2 == 0 (program finished), set $0670[screen] = $7F; if the screen == camera_screen: var5 = 0, set attribute buffer $0640[cell] = $55 (all four quadrants palette 1) for each cell of the list at $AE61 + $AE49[screen] (screen $10 -> 17 cells $23,$24,$25,$2B-$2E,$33-$37,$3B-$3F; $11 and $12 -> 22 cells $25-$27,$2B-$2F,$31-$37,$39-$3F; $13 -> 13 cells $2D,$2E,$32-$36,$3A-$3E), then $1E = $FF (attribute flush). If not on camera it retries every frame.
EFFECT ON TERRAIN: fixed:$D60E: in stage 2 a metatile with collision nibble $70 reads as ($0670[screen] & $F0): $00 (air) until triggered, $70 afterwards (bit4 set = solid for every probe; no other code compares against $70). fixed:$D230: when drawing such a metatile and ($0670[screen] & $0F) != 0, its attribute palette is forced to 1.
Pal-anim program $0E (bank $20 $BBA2): count 5, delay 8 (9 frames per step), frame ids 44,45,49,50,51 then 0 = end; shown colours of row 2: (07,0F,0F), (16,07,0F), (26,16,06), (37,26,16), then the slot clears (about 45 frames).

**pharaoh_quicksand** (stage 3; fixed L_F1C4 (fixed_entity_physics.asm:380-397), $C87B, L_CF7B): Stage 3 only: when the player falls onto a $C0 tile it is treated as floor but the player sinks: yvel = FF.DE (sinks ~0.13 px/f), xvel = word($38:$37) - $0080, landing carry set (can jump). weather_split_y starts at $B8 (sprites below y $B8 drawn behind BG = sinking look); cleared from camera screen $0C on and in section 3, and at checkpoints >= 1.

**pharaoh_sand_blocks** (stage 3; type $12 / $15): see types 12 (sinking push block with sand jets) and 15 (spawner of rising sand creatures $14).

## 8. Enemy types

Damage columns: B buster (charged 3x), Rain, Dive, Ring, Drill, Dust, Phar(aoh), Flash (255 = frozen by Flash Stopper, 0 = immune), Skull (255 = killed outright). Rush/Wire are 1 where nonzero; Balloon is 0 for all. A 0 means tink, or pass-through when the shape is not shootable (engine rules). contact = damage to Mega Man on touch. Ranges: contact [|dx|,|dy|], weapon half-box [x,y].

### $10 walker that turns into a homing flier (stages 2 Drill and 3 Pharaoh; common name not identified)

- stages [2, 3]; routine 0x3A:$9000 (bank3A.asm:1710); anim bank 0x37
- hp 2; contact 4 (table 4); shape 0xC0 (contact, shootable) contact [16, 20] weapon [10, 10]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 3, Dive 3, Ring 3, Drill 3, Dust 3, Phar 3, Flash 255, Skull 3 (Rush/Wire 1)
- spawn xvel 1.00
- spawn: code $00: flags $90, shape $C0 (shootable+contact, hitbox 0: contact |dx|<16 |dy|<20), sub $01, hp 2, xvel 1.00 (bank38 $817F/$829F/$832F/$83BF/$844F)
- behaviour: State WALK (PC $9000): if ent_hp==0 pick walk time $90A2[rand&7] = 24,48,64,48,24,48,64,24 frames (rand = $E4+$E6, 3A:9006). Every frame entity_facing_dispatch: raw horizontal move at 1.00 px/f in the spawn facing (toward the player at spawn); no gravity, no terrain. When the timer reaches 0 (3A:9017): PC=$9063, shape=$C0 (unchanged value), aim once (L_9073), reset anim, and spawn child type $11 (riser). State CHASE (PC $9063, bank3A.asm:1753): raw horizontal + raw vertical move by current velocity every frame; ent_hp counts up and every 8th frame (hp&7==0) re-aims: entity_track_player turns ent_angle ONE step (of 16) toward the player's direction (fixed $F7A6; angle 0=up, 4=right, 8=down, 12=left; dir byte from $F796), then velocities from 16-entry tables $90AA/$90BA (x) and $90CA/$90DA (y) indexed by the angle. Speeds by angle 0..15 (x, y): (0,1.199) (0.5,1.031) (0.707,0.852) (0.859,0.598) (1,0) (0.859,0.398) (0.707,0.566) (0.5,0.688) (0,0.797) (0.5,0.688) (0.707,0.566) (0.859,0.398) (1,0) (0.75,0.598) (0.707,0.852) (0.5,1.031): upward components are faster than downward (balloon-like); angle 13 x=0.75 is a table asymmetry (ROM data, kept). Sprite: sub $02 when dir has the up bit (angles 13-15, 0-3), else sub $03 (3A:908E). Never stops; leaves via despawn rules.
- timing: {"walk_time_choices": [24, 48, 64, 48, 24, 48, 64, 24], "walk_speed": 1.0, "reaim_interval": 8, "angle_step_per_reaim": 1}
- states: walk [anim 01] ids 01 02, 4 ticks each; chase up [anim 02] ids 05 06 07, 4 ticks; chase down [anim 03] ids 05 06 07, 7 ticks
- children: $11 sub 04: spawn_offset offset idx 2 = (0,-16); velocity dir up ($08), yvel 2.00, raw vertical (3A:90EA = JMP entity_vert_dispatch_raw), no terrain; shape $CF (shootable+contact, hitbox $0F: contact |dx|<11 |dy|<15); contact_damage 4; hp 1
- anims: 0x01 $B0E2 2 x 4 f ids [1, 2]; 0x02 $B0E6 3 x 4 f ids [5, 6, 7]; 0x03 $B0EB 3 x 7 f ids [5, 6, 7] (tiles from stage 2 section 0)
- source: bank3A.asm:1710, bank3A.asm:1753, bank3A.asm:1781, bank3A.asm:1792

### $12 pressure block / sinking sand block that emits sand jets and, once stood on, slides right carrying the player (stage 3 Pharaoh; name not identified)

- stages [3]; routine 0x3A:$90ED (bank3A.asm:1800); anim bank 0x37
- hp 0; contact 0 (table 0); shape 0x1B (no contact, not shootable) contact [20, 22] weapon [14, 12]; spawn flags 0x92 (world coords (despawn checks), solid platform (all sides)); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 255, Skull 0 (Rush/Wire 0)
- spawn xvel 0.CC
- spawn: code $01: flags $92, shape $1B (no contact, not shootable; hitbox $1B |dx|<20 |dy|<22), sub $05, hp 0, xvel 0.CC (0.797 px/f)
- behaviour: IDLE (PC $90ED): overlap test with the box 1 px higher (entity_same_screen); if the player overlaps -> TRIGGER: PC=$9124, ent_hp=14, sub $08. Otherwise, when anim phase==3 and var3==0 (once per anim loop of sub $05: 4 ids x 31 ticks = every 124 frames, at tick 93) it emits two children via $91A7 with emitter index 2 then 1: type $39 sub $18 at offset $1A (-16,+2) moving left, and type $39 sub $18 at offset $1B (+16,+2) moving right. TRIGGER (PC $9124): each frame DEC ent_hp; if 0 -> RELEASE. While ent_hp>=8 (values 13..8): y += 1 (sinks 1 px/f, 6 frames); at exactly 8 it also emits emitter 0 = type $80 sub $07 at offset $0F (0,+16). While ent_hp 7..1: y -= 1 (rises 1 px/f, 7 frames) and sub set to $06 every frame (frozen on id 0A). RELEASE (sets PC $9155, dir=1 right): each frame: rider = player overlapping box shifted 1 px up; gravity + vertical move with probe v13 (bottom y+20, x -11/0/+11) (entity_player_collide); if the player overlaps, player y = block y - 23 ($17) and entity_tile_collision; if the block is not on the ground: done (no horizontal move while airborne). On ground: if rider, entity_check_ladder (fixed $F32F: pushes the player along by the block's xvel when overlap >= 4 px); then terrain-checked horizontal move right at 0.797 px/f with probe h14 (x+12, y -11/0/+11). On a wall: becomes type $80 (no behaviour) sub $62 (debris anim, ends in id 0 -> despawn).
- timing: {"idle_emit_period": 124, "trigger_frames": 14, "sink_frames": 6, "rise_frames": 7, "release_speed": 0.797, "rider_y_offset": -23}
- states: idle [anim 05] ids 08 09 0A 33, 31 ticks each; pressed [anim 08] id 0E; pressed deep / sliding [anim 06] id 0A; shattered (type $80) [anim 62] ids 78 79 7A 7B 7C then 0 (despawn), 3 ticks each
- children: $39 sub 18: spawn_offset $1A (-16,+2) for the left one, $1B (+16,+2) for the right one; velocity xvel 2.00, dir 2 (left) / 1 (right); raw horizontal only (3A:91DC JMP entity_facing_dispatch), no gravity/terrain; shape $8F (contact, not shootable, hitbox $0F |dx|<11 |dy|<15); contact_damage 1; hp 0 | $80 sub 07: spawn_offset $0F (0,+16); velocity xvel 2.00 set but type $80 has no behaviour (RTS at 3A:8823), so it does not move; shape $8F (contact bit set; contact table $3A:8413[$80]=0, so no damage - uncertain whether 0 means no hit); contact_damage 0; hp 0
- anims: 0x05 $B0F4 4 x 31 f ids [8, 9, 10, 51]; 0x08 $B103 1 x 9 f ids [14]; 0x06 $B0FA 1 x 31 f ids [10]; 0x62 $B322 6 x 3 f ids [120, 121, 122, 123, 124, 0] (tiles from stage 3 section 5)
- source: bank3A.asm:1800, bank3A.asm:1826, bank3A.asm:1850, bank3A.asm:1883, bank3A.asm:1891

### $15 invisible spawner of rising sand creatures (type $14) (stage 3 Pharaoh; creature name not identified)

- stages [3]; routine 0x3A:$93AF (bank3A.asm:2143); anim bank 0x37
- hp 0; contact 0 (table 0); shape 0x00 (no contact, not shootable) contact [16, 20] weapon [10, 10]; spawn flags 0x94 (world coords (despawn checks), inert/invisible); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- spawn xvel 1.00
- spawn: code $03: flags $94 (bit2 = inert: no contact, not hittable), shape $00, sub $00 (no sprite), hp 0; placed at y 202
- behaviour: Does nothing while the Flash Stopper time-stop timer $013C/$013D is nonzero. 16-bit timer (var5:hp) starts at 0, so it spawns on its first frame, then every 556 ($022C) frames. Spawn: type $14 sub $15 at the spawner's x, y = $D8 (216), flags |= $20 (drawn behind BG), shape $95, enemy hp 4, dir up, yvel 1.00, xvel 1.00 + (rand&1) (1 or 2 px/f), var5 (children to emit) = 3.
- timing: {"respawn_period": 556}
- states: spawner [anim 00] invisible
- children: $14 sub 15: spawn_offset same x, y=216; velocity rise: yvel 1.00 raw vertical; drift: xvel 1 or 2 px/f; shape $95 while rising/sinking (contact, NOT shootable, hitbox $15 |dx|<16 |dy|<28); $D5 while drifting (shootable); contact_damage 4; hp 4 | $80 sub 48: spawn_offset x = parent x + $94DF[n] (+6, 0, -6 for n=2,1,0), y = $C0 - $94DC[n] ($B8, $AC, $BC); velocity none; shape $00 (inherits nothing: shape not written - init leaves previous slot value? uncertain); contact_damage 0; hp 0
- source: bank3A.asm:2143, bank3A.asm:2202, bank3A.asm:2231, bank3A.asm:2256, bank3A.asm:2285

### $16 hopping platform that wakes when stood on (stage 0 Bright; rideable)

- stages [0]; routine 0x3A:$94E6 (bank3A.asm:2296); anim bank 0x37
- hp 0; contact 0 (table 0); shape 0x0B (no contact, not shootable) contact [24, 18] weapon [18, 8]; spawn flags 0xD2 (hflip, world coords (despawn checks), solid platform (all sides)); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- spawn xvel 1.00
- spawn: code $04: flags $D2, shape $0B (no contact, not shootable; hitbox $0B |dx|<24 |dy|<18), sub $63, hp 0
- behaviour: Anim is frozen every frame (var3=0); ent_anim_phase is the hop phase and selects the sprite id from sub $63 (ids 46 45 46 47 48 45). SLEEP (PC $94E6): when the player overlaps the box shifted 1 px up -> dir=1 (always starts moving RIGHT), ent_hp=20, PC $9516, roll pattern = rand&7 (var5), hops = $95F6[pattern], xvel=0. ACTIVE (PC $9516): rider flag = player overlaps box shifted 1 px up. Phase timer ent_hp counts down; at 0 the phase advances (0..5, wraps to 0), y += $962A[phase] (0,+3,0,0,-8,+8) and ent_hp = $9630[phase] (20,6,6,6,0,6). Phase 4 = launch: velocities from the pattern, sound $31, hops-1; its duration 0 means it lasts until landing. Phase 5 entry: if no hops are left, reload the hop count (same pattern) and flip direction. Each frame: gravity + vertical move with probe $961E[phase] (v08,v06,v08,v0A,v0A,v06). On landing while in phase 4: ent_hp=1 (phase 5 next frame), xvel=0. While airborne: terrain-checked horizontal move with probe $9624[phase] (h10,h0E,h10,h12,h12,h0E); on a wall: xvel=0, flip direction and roll a new random pattern. Rider: if the player overlaps, player y = platform y - 19 ($13), entity_check_ladder (moves the player with the platform's xvel), entity_tile_collision. Patterns 0-7: hops 3,2,2,2,3,2,3,3; X speed 1.3125 (1.50 hex) for patterns 0,4,6,7 else 1.629 (1.A1); Y launch 4.00 for patterns 0,4,6,7 else 4.895 (4.E5) up.
- timing: {"wake_delay": 20, "phase_durations": [20, 6, 6, 6, "until landing", 6], "phase_y_adjust": [0, 3, 0, 0, -8, 8], "hops_per_pattern": [3, 2, 2, 2, 3, 2, 3, 3], "hop_x": [1.3125, 1.629, 1.629, 1.629, 1.3125, 1.629, 1.3125, 1.3125], "hop_y_up": [4.0, 4.895, 4.895, 4.895, 4.0, 4.895, 4.0, 4.0], "gravity": 0.25}
- states: phase 0-5 [anim 63] phase n shows id [46,45,46,47,48,45][n]; anim frozen
- sounds: [{"id": "31", "meaning": "hop launch (3A:95EF)"}]
- anims: 0x63 $B32A 6 x 7 f ids [70, 69, 70, 71, 72, 69] (tiles from stage 0 section 1)
- source: bank3A.asm:2296, bank3A.asm:2316, bank3A.asm:2393, bank3A.asm:2417, bank3A.asm:2422, bank3A.asm:2424, bank3A.asm:2425

### $18 swooping flier leader with 3 followers (stage 1 Toad; name not identified)

- stages [1]; routine 0x3A:$96A2 (bank3A.asm:2485); anim bank 0x37
- hp 2; contact 4 (table 4); shape 0xCC (contact, shootable) contact [32, 20] weapon [26, 10]; spawn flags 0x98 (world coords (despawn checks), wide despawn range); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 2, Dive 2, Ring 1, Drill 2, Dust 1, Phar 2, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.33
- spawn: code $05: flags $98 (bit3 = wide despawn range), shape $CC (shootable+contact, hitbox $0C |dx|<32 |dy|<20), sub $30, hp 2, xvel 1.33 hex = 1.199 px/f; placed at x 16, y 32-64
- behaviour: First frame (ent_hp==0): yvel = 1.F0 (1.9375), swoop timer 66, follower interval 16, followers 3, cruise height var1 = current y. SWOOP (66 frames): raw horizontal move at 1.199 px/f in the spawn facing; vertical is integrated by hand (y += yvel, so here POSITIVE = DOWN) with yvel -= $10/256 (0.0625) every frame: dives down, turns around after 31 frames, climbs back (L_973E, bank3A.asm:2552). Every 16 frames while followers remain: spawn type $19 (follower). When the swoop timer reaches 0: xvel = 3.00, sub $2F, PC $9762 = raw horizontal flight at 3 px/f forever (straight dash off-screen). Only one swoop happens (the re-arm branch only runs while ent_hp==0, i.e. on the first frame).
- timing: {"swoop_frames": 66, "dive_yvel_start": 1.9375, "arc_decel_per_frame": 0.0625, "follower_interval": 16, "followers": 3, "dash_speed": 3.0, "cruise_speed": 1.199}
- states: swoop [anim 30] ids 6C 6D, 3 ticks; dash [anim 2F] ids 6C 6D, 3 ticks
- note: Type $17 (thrower, 3A:9636) also creates a type $18 at a random height ($30,$48,$68,$88) with shape $CC, hp 2; not placed in stages 0-3.
- children: $19 sub 31: spawn_offset y = leader's cruise height var1; x = camera_x + 1 if the leader moves right, camera_x + 255 if left (enters at the screen edge); velocity xvel 1.33 hex (1.199), yvel 1.F0; same dir as the leader; shape $CE (shootable+contact, hitbox $0E |dx|<12 |dy|<16); contact_damage 3; hp 1
- anims: 0x30 $B1D1 2 x 3 f ids [108, 109]; 0x2F $B1CD 2 x 3 f ids [108, 109] (tiles from stage 1 section 0)
- source: bank3A.asm:2485, bank3A.asm:2552, bank3A.asm:2566, bank3A.asm:2573, bank3A.asm:2599, bank3A.asm:2602

### $1C flying egg-dropper whose death turns the lights out (stage 0 Bright; name not identified)

- stages [0]; routine 0x3A:$992B (bank3A.asm:2749); anim bank 0x37
- hp 1; contact 6 (table 6); shape 0xC0 (contact, shootable) contact [16, 20] weapon [10, 10]; spawn flags 0x90 (world coords (despawn checks)); death transform 0x4C; drop: death transform 0x4C
- damage: B 1, Rain 1, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.33
- spawn: code $10: flags $90, shape $C0 (shootable+contact, hitbox 0 |dx|<16 |dy|<20), sub $4C, hp 1, xvel 1.33 hex (1.199 px/f)
- behaviour: FLY (PC $992B): counts completed anim loops in ent_hp (incremented whenever phase==0 and var3==0, including the very first frame). At anim phase 9, var3 0 (once per loop) spawns a puff (type $80 sub $4E at offset 2 (0,-16), hflip = bird moving right). While loops < 2: raw horizontal move at 1.199 px/f in the spawn facing, then clears hflip (the sprite is never mirrored). No vertical motion. When ent_hp reaches 2 (after one full loop: sub $4C = 12 ids x 3 ticks = 36 frames): sub+1 = $4D (without anim reset), PC $9988. DROP (PC $9988): hovers (no movement). At phase 1, var3 0: spawns egg type $1D. At phase 3, var3 2: back to FLY with ent_hp=0 and sub $4C (set_subtype). Death: death-transform table $3A:84E3[$1C] = $4C -> the slot becomes type $4C (lights out, see that entry).
- timing: {"fly_frames_per_cycle": 36, "speed": 1.199}
- states: fly [anim 4C] ids B4 B5 B6 B5 B4 B5 B6 B5 B4 B7 B8 B5, 3 ticks; drop [anim 4D] ids B4 B7 B8 B5, 3 ticks
- children: $80 sub 4E: spawn_offset offset 2 (0,-16); velocity none; shape not set (child init does not write shape - uncertain, effect); contact_damage 0; hp 0 | $1D sub 4F: spawn_offset offset 2 (0,-16); velocity xvel 0, yvel 4.00 (UP: entity_process_y_vel, + = up) with gravity 0.25/f^2, no terrain; the disassembly comment says 'falls fast' but by the engine's sign it is tossed up first (apex after 16 frames, ~32 px); shape $CE (shootable+contact, hitbox $0E |dx|<12 |dy|<16); contact_damage 4; hp 2 | $1E sub 50: spawn_offset at the egg; velocity 5-way fan, index 0..4: (x 1.5 dir right), (1.059,1.059 down-right), (y 1.5 down), (1.059,1.059 down-left), (x 1.5 left) - tables $9A57-$9A6F; shape $8F (contact, NOT shootable, hitbox $0F |dx|<11 |dy|<15); contact_damage 2; hp 0 | $4C sub 62: spawn_offset death transform in place; velocity none; shape inherited; contact_damage 0; hp n/a
- anims: 0x4C $B266 12 x 3 f ids [180, 181, 182, 181, 180, 181, 182, 181, 180, 183, 184, 181]; 0x4D $B274 4 x 3 f ids [180, 183, 184, 181] (tiles from stage 0 section 0)
- source: bank3A.asm:2749, bank3A.asm:2795, bank3A.asm:2844, bank3A.asm:2891, bank3A.asm:2898

### $1F hopping frog-like chaser (stage 1 Toad; probably Kerone - guess)

- stages [1]; routine 0x3A:$9A76 (bank3A.asm:2905); anim bank 0x37
- hp 2; contact 4 (table 4); shape 0xCD (contact, shootable) contact [20, 24] weapon [14, 14]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 2, Dive 2, Ring 2, Drill 2, Dust 2, Phar 2, Flash 255, Skull 2 (Rush/Wire 1)
- spawn xvel 1.00
- spawn: code $11: flags $90, shape $CD (shootable+contact, hitbox $0D |dx|<20 |dy|<24), sub $51, hp 2
- behaviour: INIT (first frame only): face the player (only time it re-faces). HOP SETUP (L_9A7C): yvel from $9AFF/$9B03[rand&3] = 4.797, 4.00, 3.426, 4.00 (up); xvel 1.00; ent_hp=32; PC $9AAA. CROUCH: 32 frames with the anim frozen at phase 0, then anim phase 1 (runs normally, 10 ticks). PHASE 2 (airborne, anim frozen): gravity + vertical move with probe v0C (bottom y+12, x -11/0/+11); while not landed: terrain-checked horizontal move with probe h14 at 1 px/f; hitting a wall sets xvel=0. On landing: phase 3. PHASE 3: anim runs; at var3==9 (end of phase 3): if xvel==0 (hit a wall) flip direction; phase 0 and a new random hop.
- timing: {"crouch_frames": 32, "hop_x": 1.0, "hop_y_choices": [4.797, 4.0, 3.426, 4.0], "anim_ticks": 10, "gravity": 0.25}
- states: crouch/hop/land [anim 51] ids C1 C2 C3 C4 = phases 0-3, 10 ticks each when running
- anims: 0x51 $B289 4 x 10 f ids [193, 194, 195, 196] (tiles from stage 1 section 2)
- source: bank3A.asm:2905, bank3A.asm:2927, bank3A.asm:2968

### $2B Toad stage mid-boss built from background tiles plus a sprite (guess: Escaroo, the giant snail)

- stages [1]; routine 0x3D:$A602 (bank3D.asm:736); anim bank 0x37
- hp 16; contact 4 (table 4); shape 0xC2 (contact, shootable) contact [24, 20] weapon [18, 10]; spawn flags 0x90 (world coords (despawn checks)); death transform 0x2D; drop: death transform 0x2D
- damage: B 1, Rain 0, Dive 2, Ring 3, Drill 1, Dust 1, Phar 2, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.00
- behaviour: INTRO (PC $A602): freeze the player (player_state = 9 if it was 0; 3D:A5C5). entity_process_y_vel (starts at yvel FF.00 from the spawn, gravity, terminal 7 px/f) until y > $7F, then y = $7F. While falling, or while a block draw is pending, var3 = 0 (anim held). After landing, the sub-$5B anim runs until phase 3; on phase 3, whenever $1D bit7 is clear: $1C = $1C and $1D = $A806[ent_hp++] (one 32x32 background block per request). The six commands $9D,$9E,$9F,$A5,$A6,$A7 = bit7 | block index: blocks (col 5-7, row 3) and (col 5-7, row 4) of the visible nametable, i.e. x 160-255, y 96-159, copied from stage screen $1C's layout (deferred writer fixed:$E262 reads $1C as the source screen). After 6 blocks: sub $36, x = $B0, PC $A67D, player_state = 0, clear inert on slots $16 and $15 ($053E/$053D), ent_hp = 140, var5 = var6 = 0, BG palettes 1-2 ($0604-$060B and fade targets $0624-) = $A822 (0F,20,32,13, 0F,13,29,19), palette_dirty = $FF (3D:A602-A675). VULNERABILITY (L_A7CD, called every frame in MAIN and FLIGHT): shape |= $40 (shootable), then if anim phase < $0B: shape &= ~$40. Sub $36 = 21 phases x 7 frames: phases 0-9 id 128, phase 10 id 127, phases 11-20 id 242, so it is shootable only on phases $0B-$14 (70 of every 147 frames). The disassembly comment says the opposite because it reads bit6 as invulnerable. MAIN (PC $A67D): ent_hp-- until 0. Then $E4 = $E4 + $E5 + C; if ($E4 & 3) == 0 -> FLY branch, else THROW branch (3D:A689-A691). Run limit (var5 = last action, 0 throw / 1 fly; var6 = run length & 3): THROW branch: if last was fly -> var6 = 0, throw; else var6 = (var6+1)&3 and if that is 0 -> fly instead (so max 3 throws in a row... the 4th roll flies). FLY branch: if last was throw -> var6 = 0, fly; else var6 = (var6+1)&3, if 0 -> throw instead. THROW (3D:A6AC): var5 = 0, ent_hp = 140; spawn type $2C via entity_init_pos then x = $D4, y = $60 (same screen), sub $39, shape $CE (contact + shootable, hitbox $0E), enemy_hp 2, yvel 4.E5 UP, dir = 2 (left), xvel by |dx| to the player: <$41 -> 1.A1, <$61 -> 2.72, else 3.43 ($A81C/$A81F). FLY (3D:A721): var5 = 1; d = entity_distance_calc; launch dir = $A80C[d] (d 9-11 -> $06 down-left, 12 -> $02 left, 13-15 -> $0A up-left, others 0). If 0: nothing happens and ent_hp stays 0, so it re-rolls next frame. Else ent_dir = it, k = d - 9, yvel = $A831[k].$A82A[k], xvel = $A83F[k].$A838[k]: k0..6 Y = 3.B2,2.D4,1.87,0,1.87,2.D4,3.B2 and X = 1.87,2.D4,3.B2,4.00,3.B2,2.D4,1.87 (about 4 px/f); PC $A75F, ent_hp = 0. FLIGHT (PC $A75F): if ent_hp > 0: ent_hp-- and hold (bounce pause). Else facing_dispatch + vert_dispatch_raw (no terrain), flags hflip cleared. Heading left (dir bit0 clear): if x <= $10 -> x = $10, bounce; else if y <= $10 -> y = $10, bounce; else if y > $D0 -> y = $D0, bounce. Bounce: ent_hp = 20 (pause), dir ^= $0F (both axes reversed). Heading right: only check x > $B0 -> x = $B0, y = $80, ent_hp = 140, PC $A67D, sub $36 (anim reset = closed again) (3D:A75F-A7CA).
- timing: {"pattern_delay_frames": 140, "fly_chance": "1/4 per roll ((LFSR & 3)==0)", "max_same_action_run": "3 then forced switch", "bounce_pause_frames": 20, "arena_bounds": {"left_x": 16, "ceiling_y": 16, "floor_y": 208, "perch": [176, 128], "landing_y": 127}, "bomb_spawn": [212, 96], "open_phase_window": "phases $0B-$14 of sub $36 (7 frames each)"}
- states: intro fall + draw [anim 5B] player frozen; perched main [anim 36] shootable on phases >= $0B; ricochet flight [anim 36] same anim keeps running
- spawn flags set in code: clears inert on slots $15/$16 after the intro; shape bit6 toggled every frame
- children: $2C sub 39: spawn_offset absolute (x $D4, y $60) on the parent's screen; velocity yvel +4.E5 (up) with gravity; xvel 1.A1/2.72/3.43 leftward by player distance; shape $CE (contact + shootable, hitbox $0E); contact_damage 2; hp 2 | $83 sub 62: shape $B7; contact_damage 2 (3A:8413+$83); hp 0 | $80 sub 62: shape 0; contact_damage 0 | $2D sub None: shape 0; contact_damage 0 | $3C sub 62: shape 0; contact_damage 0 | $3B sub 62: shape 0; contact_damage 0
- sounds: ["$28 bomb burst / death blasts", "$26 hit, damage engine"]
- anims: 0x5B $B2ED 4 x 3 f ids [216, 217, 218, 218]; 0x36 $B1E9 21 x 7 f ids [128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 127, 242, 242, 242, 242, 242, 242, 242, 242, 242, 242] (tiles from stage 1 section 6)
- uncertain: Name is a guess. The woken slots $15/$16 are assumed to be the $CD sub $38 and $80 sub $37 helpers spawned on the same screen (spawn entries are placed from slot $17 downward); their behaviour is not covered here. Slot $16's leftover ent_hp/var5 when it becomes $3C is not cleared.
- source: bank3D.asm:725-1029; bank3A.asm:3531-3601; bank3B.asm:9-35

### $2F ride-on platform that swings along a U-shaped arc once and then drops (Bright stage)

- stages [0]; routine 0x3D:$A90D (bank3D.asm:1108); anim bank 0x37
- hp 0; contact 0 (table 0); shape 0x02 (no contact, not shootable) contact [24, 20] weapon [18, 10]; spawn flags 0x92 (world coords (despawn checks), solid platform (all sides)); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- spawn xvel 1.4C
- behaviour: WAIT (PC $A90D): y-1, entity_same_screen, y+1: if the player is not in the contact box (shape 2: |dx|<24, |dy|<20 around (x, y-1)), stay put. Otherwise PC $A927, dir = 1 (right) and run RIDE this frame. RIDE (PC $A927): var5 = carry of the same test (0 = rider aboard). If ent_hp (arc cursor) != $48: entity_facing_dispatch at xvel 1.4C (no terrain), hflip cleared, y += $AA1F[ent_hp++]; at cursor $47 xvel = 0. If ent_hp == $48: entity_process_y_vel (free fall from yvel FF.00, gravity $40, terminal 7) with no horizontal motion. If a rider is aboard: player y = platform y - 20 ($14), entity_check_ladder, entity_tile_collision (3D:A96B-A97C). Arc $AA1F (72 signed y steps, +down): 6,5,4,4,2,2,3,2,1,2,1,1,1,2,0,1,2,0,1,1,0,1,0,1,1,0,0,1,0,0,0,1,0,0,0,0,0,0,0,0,-1,0,0,0,-1,0,0,-1,0,-1,-1,0,-1,-1,0,-1,-1,-1,-1,-2,-1,-1,-1,-2,-2,-1,-4,-2,-2,-6,-5,-6 (sum 0, max depth 46 px).
- timing: {"arc_steps": 72, "arc_depth_px": 46, "x_speed": "1.4C (1.297 px/f) for 72 frames, about 93 px", "after_arc": "free fall"}
- states: idle [anim 2E] ; arc [anim 2E] ; fall [anim 2E] 
- spawn flags set in code: none (platform bit $02 comes from the spawn flags)
- anims: 0x2E $B1C9 2 x 5 f ids [106, 107] (tiles from stage 0 section 6)
- source: bank3D.asm:1108-1162, 1240-1247

### $33 patrolling bomber dropping bombs (stage 3 Pharaoh; name not identified)

- stages [3]; routine 0x3A:$9CA2 (bank3A.asm:3170); anim bank 0x37
- hp 1; contact 4 (table 4); shape 0xC0 (contact, shootable) contact [16, 20] weapon [10, 10]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 1, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.00
- spawn: code $13: flags $90, shape $C0 (shootable+contact, hitbox 0), sub $56, hp 1; placed at y 48-80
- behaviour: INIT: face the player, cruise speed by facing ($9D65/$9D67 indexed by dir&1): moving left 2.50 px/f, moving right 4.00 px/f; warm-up 40 frames; PC $9CB7. PATROL: raw horizontal move. Screen x = x - camera_x: moving left and screen x < 16, or moving right and screen x >= 240 -> U-turn (flip + new cruise speed), at most 2 U-turns (ent_angle), after that it flies off. Bombing: ent_hp counts down (warm-up 40, then 60 between runs); at 0: run size $9D5B[rand&7] = 1,2,1,3,1,2,3,1 bombs, the first drops at once; then one every $9D63[dir&1] frames (14 when moving left, 8 when moving right); after the last bomb of a run ent_hp = 60.
- timing: {"warmup": 40, "pause_between_runs": 60, "bombs_per_run": [1, 2, 1, 3, 1, 2, 3, 1], "drop_interval_left": 14, "drop_interval_right": 8, "speed_left": 2.5, "speed_right": 4.0, "edge_margin": 16, "max_uturns": 2}
- states: fly [anim 56] ids CE CF D0 CF, 2 ticks
- children: $34 sub 57: spawn_offset bomber x, y+12; velocity dir 4 (down), yvel 2.00, raw vertical (3A:9D69), passes through terrain; shape $8F (contact, not shootable, hitbox $0F); contact_damage 2; hp not written (enemy hp left over from the slot; not shootable anyway)
- anims: 0x56 $B2C8 4 x 2 f ids [206, 207, 208, 207] (tiles from stage 3 section 0)
- source: bank3A.asm:3170, bank3A.asm:3178, bank3A.asm:3247, bank3A.asm:3256, bank3A.asm:3262

### $35 ceiling lurker that drops, unfolds, launches one minion and becomes a crawler (stage 1 Toad; name not identified)

- stages [1]; routine 0x3A:$9D6C (bank3A.asm:3271); anim bank 0x37
- hp 4; contact 4 (table 4); shape 0xD5 (contact, shootable) contact [16, 28] weapon [10, 18]; spawn flags 0x94 (world coords (despawn checks), inert/invisible); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 4, Dive 4, Ring 4, Drill 2, Dust 4, Phar 4, Flash 255, Skull 4 (Rush/Wire 1)
- spawn xvel 1.00
- spawn: code $14: flags $94 (inert: no contact, not hittable while lurking), shape $D5 (shootable+contact, hitbox $15 |dx|<16 |dy|<28), sub $5C, hp 4, xvel 1.00; placed at y 8
- behaviour: LURK: while inert, when |player x - x| < 60 px: clear inert, yvel 1.80 (1.5 px/f). DROP: entity_move_down with probe v0A (bottom y+16, x -11/0/+11) at a constant 1.5 px/f (no gravity). On landing: sub $5D, face the player, PC $9DAA. UNFOLD: when anim phase >= 7 (8 ids x 5 ticks): sub $60, yvel 0, PC $9DC9. ACTIVE (sub $60): at phase 8, var3 2 spawns minion type $36; at phase 9, var3 2: y += 8, shape $C0, sub $5F (crawler). CRAWLER (sub $5F): gravity + vertical move with probe v0E (bottom y+8, x -7/+7); when on the ground, terrain-checked horizontal move with probe h18 (x +-8, y -7/+7) at 1 px/f; flips at walls.
- timing: {"wake_range_x": 60, "drop_speed": 1.5, "crawl_speed": 1.0, "settle_y": 8}
- states: lurk [anim 5C] ids DB DC DD DE EE EF F0 F1, 4 ticks; landed [anim 5D] ids DB DF DB E0 E0 E1 E1 E1, 5 ticks; unfold [anim 60] ids E1 E1 E7 E8 E7 E8 E9 EA EB ED, 3 ticks; crawler [anim 5F] ids E5 E6 E5 E4, 3 ticks
- children: $36 sub 61: spawn_offset $12 (+36,+4) if moving right, $11 (-36,+4) if left; velocity xvel 2.00, parent's dir; raw horizontal (3A:9E3C), no gravity/terrain; shape $DA (shootable+contact, hitbox $1A |dx|<16 |dy|<16); contact_damage 2; hp 1
- anims: 0x5C $B2F3 8 x 4 f ids [219, 220, 221, 222, 238, 239, 240, 241]; 0x5D $B2FD 8 x 5 f ids [219, 223, 219, 224, 224, 225, 225, 225]; 0x60 $B313 10 x 3 f ids [225, 225, 231, 232, 231, 232, 233, 234, 235, 237]; 0x5F $B30D 4 x 3 f ids [229, 230, 229, 228] (tiles from stage 1 section 0)
- source: bank3A.asm:3271, bank3A.asm:3299, bank3A.asm:3312, bank3A.asm:3340, bank3A.asm:3364

### $37 walker that curls/hops; its death releases the light-restoring bulb (stage 0 Bright; name not identified)

- stages [0]; routine 0x3A:$9E3F (bank3A.asm:3371); anim bank 0x37
- hp 1; contact 4 (table 4); shape 0xD1 (contact, shootable) contact [16, 24] weapon [10, 14]; spawn flags 0x90 (world coords (despawn checks)); death transform 0xC8; drop: death transform 0xC8
- damage: B 1, Rain 1, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.00
- spawn: code $15: flags $90, shape $D1 (shootable+contact, hitbox $11 |dx|<16 |dy|<24), sub $2B, hp 1, xvel 1.00
- behaviour: If sub==$2C and anim phase is even, the whole behaviour is skipped this frame (no movement, no gravity; anim keeps running). L_9E9A: gravity + vertical move with probe v08 (bottom y+12, x -11/0/+11). Airborne: freeze anim; if not already airborne-flagged (ent_hp==0): xvel=0, ent_hp=1, sub $2C, phase 1 (walking off a ledge -> drops straight down). Landed with ent_hp!=0: phase 0/1 -> set phase 2; phase 3 -> ent_hp=0, sub $2B, xvel 1.00 (resume). Then terrain-checked horizontal move with probe h14 (x +-12, y -11/0/+11). On a wall: if ent_hp==0 -> hop: sub $2C, yvel 4.145 (4.25 hex) up, ent_hp=1 (the 9-frame phase-0 windup is skipped by the even-phase rule, then it rises); if already hopping and yvel<0 (falling): reverse dir and xvel=0. Walking normally: every 64 frames (var5&63) re-face the player.
- timing: {"walk_speed": 1.0, "hop_yvel": 4.145, "reface_interval": 64, "curl_phase_ticks": 9}
- states: walk [anim 2B] ids 65 66 65 67, 9 ticks; hop/curl [anim 2C] ids 68 69 68 68, 9 ticks; even phases skip behaviour
- children: $C8 sub 62: spawn_offset death transform in place ($3A:84E3[$37]=$C8); velocity none; shape -; contact_damage 0; hp - | $38 sub 49: spawn_offset at the $C8 position; velocity yvel 6.00 UP with gravity (entity_process_y_vel), no terrain; disassembly comment says 'falls' but the sign makes it rise; apex after 24 frames (~72 px); shape $00 (no collision); contact_damage 2; hp -
- anims: 0x2B $B1BD 4 x 9 f ids [101, 102, 101, 103]; 0x2C $B1C3 4 x 9 f ids [104, 105, 104, 104] (tiles from stage 0 section 0)
- source: bank3A.asm:3371, bank3A.asm:3414, bank3A.asm:3453, bank3A.asm:3484, bank3A.asm:3497

### $3D Dormant ceiling popper -> walker (MM4 name unknown)

- stages [0]; routine 0x3B:$A030 (bank3B.asm:36); anim bank 0x37
- hp 0; contact 4 (table 4); shape 0x9C (contact) contact [11, 26] weapon [5, 16]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: none (not killable)
- damage: B 1, Rain 2, Dive 0, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.00
- spawn: {'code': '$2D', 'sub_type': '$09', 'flags': '$90', 'hp_spawn': 0, 'xvel': 1.0, 'src': 'bank38 param tables via spawn.py'}
- behaviour: State DORMANT (sub $09, shape $9C = contact, NOT shootable, hitbox $1C, enemy hp 0): every frame if entity_x_dist_px < $50 (80 px) -> POP (3B:A067-A06C). Else weapon_fire_check: if a player shot overlaps and the shot y_px < our y_px (shot above us) the shot is deleted (entity_deactivate_y) and it POPs; shots level/below are ignored here (3B:A06E-A07D). POP (3B:A080): sub $0A, enemy hp 2, shape $C0 (contact + shootable, hitbox 0), y += 8; spawns child type $80 sub $62 (puff) at our position then puff y -= 8 (i.e. at the original y). State POPPED (sub $0A): gravity fall with probe v$0E (falling) / v$0F (rising) (3B:A036). While airborne anim is frozen (var3=0). When landed the anim plays; when ent_anim_phase reaches 8: ent_hp=20, PC=$A0BD, yvel=0, sub $0B (walking form) (3B:A044-A064). State WALK (PC $A0BD, sub $0B): if ent_hp>0: decrement, and on reaching 0 face the player once (entity_set_facing); no movement during these 20 frames. Then each frame gravity move probe v$06/v$07; if airborne do nothing else; if grounded walk horizontally at the spawn xvel 1.0 px/f with probe h$1C/h$1D (entity_horiz_dispatch) and flip direction on a wall (entity_flip_direction). Never re-aims after the first facing.
- timing: {"pop_range_px": 80, "popped_hp": 2, "pop_y_shift": 8, "walk_start_delay_frames": 20, "pop_to_walk_anim_phase": 8, "walk_speed": 1.0}
- states: dormant [anim $09] hidden, contact only; popped/falling [anim $0A] anim frozen while airborne; walk [anim $0B] walks, flips at walls
- probes: ["v$0E(y=8,x=[-7, 7])", "v$0F(y=-8,x=[-7, 7])", "v$06(y=8,x=[-11, 0, 11])", "v$07(y=-8,x=[-11, 0, 11])", "h$1C(x=12,y=[-7, 7])", "h$1D(x=-12,y=[-7, 7])"]
- hitbox spawn: {"shape": "$9C", "shootable": false, "contact": true, "hitbox_index": "$1C", "contact_range": "|dx|<11 |dy|<26", "contact_damage": 4}
- hitbox popped: {"shape": "$C0", "shootable": true, "contact": true, "hitbox_index": "$00", "contact_range": "|dx|<16 |dy|<20", "contact_damage": 4}
- spawn flags set in code: shape $C0, hp 2 on pop (3B:A080-A08B); walker velocity zeroed on transition (3B:A05A-A060)
- children: $80 sub 62: spawn_offset same position (entity_init_pos), y -8 after the parent moved +8 = parent original y; velocity none; shape $00; contact_damage 0; hp 0
- anims: 0x09 $B106 2 x 9 f ids [15, 16]; 0x0A $B10A 9 x 5 f ids [17, 18, 19, 19, 19, 19, 19, 19, 19]; 0x0B $B115 4 x 5 f ids [19, 20, 21, 22] (tiles from stage 0 section 3)
- source: bank3B.asm:35-117

### $40 Invisible dropper (spawns falling breakable blocks $98) (MM4 name unknown)

- stages [2]; routine 0x3B:$A1DE (bank3B.asm:257); anim bank 0x37
- hp 1; contact 0 (table 0); shape 0xC0 (contact, shootable) contact [16, 20] weapon [10, 10]; spawn flags 0x94 (world coords (despawn checks), inert/invisible); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 255, Skull 0 (Rush/Wire 0)
- spawn xvel 1.00
- spawn: {'code': '$30', 'sub_type': '$00 (no sprite)', 'flags': '$94 (bit2 = invisible/inert render)', 'hp_spawn': 1}
- behaviour: If Flash Stopper timer ($013C|$013D) nonzero: do nothing (3B:A1DE). If entity_x_dist_px >= 32: ent_hp=0 and return. Else if ent_hp>0: decrement and return; when ent_hp==0: ent_hp=120 and spawn child $98 at our position (shape $C0, hp 1, yvel 0.0, sub $67) (3B:A1F3-A21F). So the first drop happens on the first frame the player is within 32 px horizontally, then one every 121 frames while in range; leaving range resets the timer so re-entering drops immediately. UNCERTAIN: spawn shape $C0 makes it nominally shootable/contact with contact damage 0; it has no sprite (sub $00, flags bit2).
- timing: {"range_px": 32, "drop_period_frames": 121, "reload_value": 120}
- states: armed [anim $00] invisible
- probes: ["v$0C(y=12,x=[-11, 0, 11])", "v$0D(y=-16,x=[-11, 0, 11])", "v$14(y=4,x=[0])", "v$15(y=0,x=[-15, 0, 15])", "h$1E(x=4,y=[0])", "h$1F(x=-4,y=[0])"]
- spawn flags set in code: child $98: type $98, shape $C0, hp 1, yvel 0 (3B:A204-A21F); shards: shape $CF, hp 1 (3B:A24E-A256)
- children: $98 sub 67: spawn_offset same position; velocity yvel 0.0 then gravity; shape $C0; contact_damage 6; hp 1 | $41 sub None: spawn_offset parent position; velocity [{"index": 0, "yvel_up": 2.8281, "xvel": 1.0586, "dir": "$02", "dir_meaning": "left", "sub_type": "$68"}, {"index": 1, "yvel_up": 4.8945, "xvel": 0.4062, "dir": "$02", "dir_meaning": "left", "sub_type": "$6A"}, {"index": 2, "yvel_up": 2.0, "xvel": 0.5, "dir": "$02", "dir_meaning": "left", "sub_type": "$6B"}, {"index": 3, "yvel_up": 3.4531, "xvel": 1.1484, "dir": "$01", "dir_meaning": "right", "sub_type": "$69"}]; shape $CF; contact_damage 4; hp 1
- source: bank3B.asm:252-360

### $46 Large hopper, 14 HP, anim bank $0B (MM4 name unknown; guess: a big hopping mid-size enemy)

- stages [2]; routine 0x3B:$B9F4 (bank3B.asm:3214); anim bank 0x0B
- hp 14; contact 7 (table 7); shape 0xD3 (contact, shootable) contact [24, 36] weapon [18, 26]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 4, Dive 2, Ring 2, Drill 4, Dust 2, Phar 2, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.00
- spawn: {'code': '$33', 'sub_type': '$1F', 'flags': '$90', 'hp_spawn': 14}
- behaviour: IDLE (PC $B9F4, sub $1F): every frame face the player (entity_set_facing + hflip), anim frozen (var3=0). ent_hp is the hop delay: if 0 it is set to 31; then decrement; when it reaches 0 -> HOP. Initial delay is therefore 31 frames; after a landing it is 61 (set at 3B:BA60) so 60 more frames of idle. HOP (3B:BA0E): class = 0; RNG ($E5 + $E7 + carry, not stored back) bit0: if 1 then class chosen by entity_x_dist_px: >= $30 (48) -> class 2, >= $20 (32) -> class 1, else 0 (threshold $BA83[0]=$18 is never used). Velocities from $BA86 tables (below); direction = facing toward the player; ent_anim_phase += 1 (hop frame); PC = $BA4B. AIR (PC $BA4B) while sub is $1F: anim frozen; gravity move probe v$32 (falling)/v$33 (rising). If airborne: horizontal move with terrain probe h$3C/h$3D (stops at walls, no flip). On landing: sub $20 (landing anim). While sub $20: wait until ent_anim_phase == 2, then PC=$B9F4, ent_hp=61, sub $1F.
- timing: {"first_hop_delay_frames": 31, "post_land_delay_frames": 61, "class1_min_dist": 32, "class2_min_dist": 48}
- states: idle [anim $1F] phase 0 held; airborne [anim $1F] phase 1 held; landing [anim $20] until phase 2
- probes: ["v$32(y=28,x=[-15, 0, 15])", "v$33(y=-28,x=[-15, 0, 15])", "h$3C(x=16,y=[-27, -11, 5, 21, 27])", "h$3D(x=-16,y=[-27, -11, 5, 21, 27])"]
- hop classes: [{"xvel": 1.0586, "yvel_up": 2.8281, "class": 0}, {"xvel": 0.8906, "yvel_up": 4.4688, "class": 1}, {"xvel": 1.2227, "yvel_up": 4.8945, "class": 2}]
- spawn flags set in code: none
- anims: 0x1F $A0EE 2 x 9 f ids [101, 98]; 0x20 $A0F2 3 x 5 f ids [100, 99, 99] (tiles from stage 2 section 1)
- uncertain: RNG uses ADC with whatever carry is set; the result is not stored to $E7, so successive rolls depend on other code advancing $E5/$E7.
- source: bank3B.asm:3207-3286

### $4E Totem pole with 4 spitting faces (MM4: Totem Polen, fairly confident: Bright Man stage, tall hitbox, mouths at y-24/-8/+8/+24)

- stages [0]; routine 0x3B:$A46D (bank3B.asm:577); anim bank 0x37
- hp 8; contact 6 (table 6); shape 0xD7 (contact, shootable) contact [16, 44] weapon [10, 34]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 8, Dive 2, Ring 1, Drill 1, Dust 1, Phar 3, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.00
- spawn: {'code': '$36', 'sub_type': '$79', 'flags': '$90', 'hp_spawn': 8}
- behaviour: WATCH ($A46D/$A477): if ent_hp==0 set it to 20 (only on the $A46D entry). Each frame: anim frozen, face the player (dir + hflip). If entity_x_dist_px < 4 -> LEAP: yvel = 5.66 up (05.A9), PC $A534. Else decrement ent_hp; on 0: RNG ($E5+$E7 -> $E7) & 3: 0 -> stay (ent_hp = 64); 1-3 -> ent_anim_phase += 1, PC $A4BD (ACT). ACT ($A4BD), anim running: if sub == $79: when ent_anim_phase reaches 5 -> sub $7A and ent_anim_phase = random 0-7 (($E6+$E4)->$E4 &7) which selects the face that will spit. If sub == $7A: when ent_var3 == $10 SPIT; when ent_var3 == $20 -> sub $79, PC $A477 (watch). SPIT: child type $4F, shape $8F, xvel 2.0, yvel unchanged, dir = our dir, sub $7B, spawn offset index $A54D[anim_phase] + (dir&1); then ent_hp = 64 (next decision 64 frames after returning to watch). LEAP ($A534): anim frozen, gravity move probe v$1C (falling, y+36) / v$1D (rising); on landing -> PC $A477 and ent_hp = 64.
- timing: {"first_decision_frames": 20, "decision_period_frames": 64, "act_chance": "3/4", "leap_trigger_dist_px": 4, "leap_yvel": 5.6602, "spit_at_var3": 16, "return_at_var3": 32, "spit_speed": 2.0}
- states: watch [anim $79] phase frozen; open [anim $79] anim plays to phase 5; spit [anim $7A] random phase = mouth; leap [anim (unchanged)] gravity
- probes: ["v$1C(y=36,x=[-7, 7])", "v$1D(y=9,x=[-7, 7])"]
- mouth offsets: [{"anim_phase": 0, "offset_left": {"index": "$33", "dx": -4, "dy": -8, "src": "fixed:$F50B/$F5DB+$33"}, "offset_right": {"index": "$34", "dx": 4, "dy": -8, "src": "fixed:$F50B/$F5DB+$34"}}, {"anim_phase": 1, "offset_left": {"index": "$35", "dx": -4, "dy": 8, "src": "fixed:$F50B/$F5DB+$35"}, "offset_right": {"index": "$36", "dx": 4, "dy": 8, "src": "fixed:$F50B/$F5DB+$36"}}, {"anim_phase": 2, "offset_left": {"index": "$31", "dx": -4, "dy": -24, "src": "fixed:$F50B/$F5DB+$31"}, "offset_right": {"index": "$32", "dx": 4, "dy": -24, "src": "fixed:$F50B/$F5DB+$32"}}, {"anim_phase": 3, "offset_left": {"index": "$35", "dx": -4, "dy": 8, "src": "fixed:$F50B/$F5DB+$35"}, "offset_right": {"index": "$36", "dx": 4, "dy": 8, "src": "fixed:$F50B/$F5DB+$36"}}, {"anim_phase": 4, "offset_left": {"index": "$37", "dx": -4, "dy": 24, "src": "fixed:$F50B/$F5DB+$37"}, "offset_right": {"index": "$38", "dx": 4, "dy": 24, "src": "fixed:$F50B/$F5DB+$38"}}, {"anim_phase": 5, "offset_left": {"index": "$35", "dx": -4, "dy": 8, "src": "fixed:$F50B/$F5DB+$35"}, "offset_right": {"index": "$36", "dx": 4, "dy": 8, "src": "fixed:$F50B/$F5DB+$36"}}, {"anim_phase": 6, "offset_left": {"index": "$33", "dx": -4, "dy": -8, "src": "fixed:$F50B/$F5DB+$33"}, "offset_right": {"index": "$34", "dx": 4, "dy": -8, "src": "fixed:$F50B/$F5DB+$34"}}, {"anim_phase": 7, "offset_left": {"index": "$33", "dx": -4, "dy": -8, "src": "fixed:$F50B/$F5DB+$33"}, "offset_right": {"index": "$34", "dx": 4, "dy": -8, "src": "fixed:$F50B/$F5DB+$34"}}]
- spawn flags set in code: child shape $8F (3B:A501)
- children: $4F sub 7B: spawn_offset see mouth_offsets; velocity x 2.0 px/f along parent facing, no gravity, no terrain (entity_facing_dispatch); shape $8F; contact_damage 2; hp 0
- anims: 0x79 $B396 6 x 7 f ids [28, 29, 30, 29, 28, 28]; 0x7A $B39E 8 x 33 f ids [32, 33, 31, 33, 34, 33, 32, 32] (tiles from stage 0 section 1)
- uncertain: If no free slot at SPIT, ent_hp is not reloaded and the next WATCH decrement wraps 0->255 (255-frame pause). The sub $7A anim must hold a frame for >= $20 ticks; frame durations come from the anim descriptor (not decoded here).
- source: bank3B.asm:570-683

### $50 Hiding hard-hat (helmet) walker that fires a 3-way spread (MM4 name unknown; Met-like, guess)

- stages [2]; routine 0x3B:$A558 (bank3B.asm:686); anim bank 0x37
- hp 1; contact 3 (table 3); shape 0xA0 (contact) contact [16, 17] weapon [10, 7]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: none (not killable)
- damage: B 1, Rain 1, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.33
- spawn: {'code': '$3B', 'sub_type': '$86', 'flags': '$90', 'hp_spawn': 1, 'xvel': 1.1992}
- behaviour: HIDDEN ($A558, sub $86, anim phase 0): anim frozen, hflip from dir. If entity_x_dist_px < 64: ent_anim_phase=1, shape $C0 (now shootable), entity_stop_y. RISE (phase != 0, anim running): on the frame ent_var3 == 4: phase 1 -> y -= 3 (once); phase 4 -> fire the 3-way spread (L_A5FE), then PC $A69D, ent_hp = 64, sub $89. WALK ($A69D): gravity move probe v$1D/v$1E; if airborne nothing else. Grounded: horizontal move probe h$2A/h$2B at spawn xvel 1.2 px/f (01.33); wall -> RETRACT immediately. Else decrement ent_hp; at 0: face the player, fire another 3-way spread, then RETRACT. RETRACT (L_A6B9): PC $A649, shape $A0 (not shootable), sub $8F. On ent_var3 == 4: phase 1 -> y += 3; phase 3 -> shape $80, ent_var5 = 64, sub $86. HIDDEN HOLD ($A649 with var5 != 0): anim frozen, decrement var5; at 0 -> PC $A558 and face the player (then waits for range again).
- timing: {"trigger_range_px": 64, "rise_px": 3, "walk_frames": 64, "hide_frames": 64, "walk_speed": 1.1992}
- states: hidden [anim $86] helmet, not shootable; rising [anim $86] phases 1-4; walk [anim $89] shootable; retract [anim $8F] not shootable
- probes: ["v$1D(y=9,x=[-7, 7])", "v$1E(y=-9,x=[-7, 7])", "h$2A(x=8,y=[-8, 0, 8])", "h$2B(x=-8,y=[-8, 0, 8])"]
- hitbox hidden: {"shape": "$A0", "shootable": false, "contact": true, "hitbox_index": "$20", "contact_range": "|dx|<16 |dy|<17", "contact_damage": 3}
- hitbox out: {"shape": "$C0", "shootable": true, "contact": true, "hitbox_index": "$00", "contact_range": "|dx|<16 |dy|<20", "contact_damage": 3}
- spawn flags set in code: shape $C0 on rise, $A0 on retract, $80 when hidden again
- children: $51 sub 18: spawn_offset [{"index": "$39", "dx": -8, "dy": 0, "src": "fixed:$F50B/$F5DB+$39"}, {"index": "$3A", "dx": 8, "dy": 0, "src": "fixed:$F50B/$F5DB+$3A"}]; velocity [{"index": 0, "speed": 1.5, "dir_or": "none (straight)"}, {"index": 1, "speed": 1.0586, "dir_or": "$08 up"}, {"index": 2, "speed": 1.0586, "dir_or": "$04 down"}]; shape $8F; contact_damage 2; hp 0
- anims: 0x86 $B3DF 5 x 5 f ids [52, 53, 54, 55, 56]; 0x89 $B3F3 3 x 7 f ids [64, 56, 65]; 0x8F $B40B 4 x 5 f ids [56, 55, 53, 52] (tiles from stage 2 section 0)
- source: bank3B.asm:686-866

### $56 Hiding hard-hat that jumps away (MM4 name unknown; guess Met variant)

- stages [2]; routine 0x3B:$A558 (bank3B.asm:686); anim bank 0x37
- hp 1; contact 3 (table 3); shape 0xA0 (contact) contact [16, 17] weapon [10, 7]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: none (not killable)
- damage: B 1, Rain 1, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 0.CC
- spawn: {'code': '$3C', 'sub_type': '$86', 'flags': '$90', 'hp_spawn': 1, 'xvel': 0.7969}
- behaviour: Same HIDDEN and RISE as $50 (spread fired at phase 4). Then JUMP setup (3B:A5B2): PC $A6D3, RNG (($E6+$E5)->$E5)&1 picks yvel 3.17 (03.2C) or 4.0 (04.00) up, xvel 0.8 (00.CC) along current dir, sub $87. JUMP ($A6D3): while ent_anim_phase == 0 do nothing (anim plays the take-off frame). If (phase & 3) != 0: gravity move probe v$1D/v$1E; airborne -> anim frozen and horizontal move probe h$2A/h$2B (no flip on wall); on landing -> var3 = 0, phase = 4. When phase&3 == 0 and phase != 0 (after landing): when ent_var3 == 4 -> RETRACT (same as $50: sub $8F, sink 3 px, hide 64 frames, then re-arm).
- timing: {"trigger_range_px": 64, "jump_xvel": 0.7969, "hide_frames": 64}
- states: hidden [anim $86] ; jump [anim $87] ; retract [anim $8F] 
- probes: ["v$1D(y=9,x=[-7, 7])", "v$1E(y=-9,x=[-7, 7])", "h$2A(x=8,y=[-8, 0, 8])", "h$2B(x=-8,y=[-8, 0, 8])"]
- hitbox hidden: {"shape": "$A0", "shootable": false, "contact": true, "hitbox_index": "$20", "contact_range": "|dx|<16 |dy|<17", "contact_damage": 3}
- hitbox out: {"shape": "$C0", "shootable": true, "contact": true, "hitbox_index": "$00", "contact_range": "|dx|<16 |dy|<20", "contact_damage": 3}
- jump yvel choices: [3.1719, 4.0]
- spawn flags set in code: as $50
- children: $51 sub None: 
- anims: 0x86 $B3DF 5 x 5 f ids [52, 53, 54, 55, 56]; 0x87 $B3E6 5 x 5 f ids [55, 57, 58, 59, 55]; 0x8F $B40B 4 x 5 f ids [56, 55, 53, 52] (tiles from stage 2 section 2)
- source: bank3B.asm:686-890

### $5B Drill stage trigger that turns on hidden blocks (collision type $70) and fades in their palette (the disassembly calls it a water switch; nothing water-like happens in code)

- stages [2]; routine 0x3D:$AD0C (bank3D.asm:1597); anim bank 0x37
- hp 0; contact 0 (table 0); shape 0x21 (no contact, not shootable) contact [16, 14] weapon [10, 4]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- spawn xvel 1.00
- behaviour: IDLE: while anim phase == 0 and the player is not in its contact box (entity_same_screen, shape $21) the anim is held at phase 0 (L_ADC5 writes var3 = 0). TRIGGER (player touches it, ent_hp == 0, L_ADD0): ent_hp = 1, var5 = 1, anim phase = 1, var3 = 0; pal_anim_prog+2 ($06F2) = $8E (BG palette row 2 runs pal-anim program $0E; the disassembly comment calling this a CHR upload is wrong), $06FA and $06F6 (row-2 delay and frame) = 0; $0670[this screen] = $70. After that the sub-$71 anim runs; when it reaches phase 2: ent_hp = 2, anim held; then each frame while var5 != 0: wait until $06F2 == 0 (program finished), set $0670[screen] = $7F; if the screen == camera_screen: var5 = 0, set attribute buffer $0640[cell] = $55 (all four quadrants palette 1) for each cell of the list at $AE61 + $AE49[screen] (screen $10 -> 17 cells $23,$24,$25,$2B-$2E,$33-$37,$3B-$3F; $11 and $12 -> 22 cells $25-$27,$2B-$2F,$31-$37,$39-$3F; $13 -> 13 cells $2D,$2E,$32-$36,$3A-$3E), then $1E = $FF (attribute flush). If not on camera it retries every frame. EFFECT ON TERRAIN: fixed:$D60E: in stage 2 a metatile with collision nibble $70 reads as ($0670[screen] & $F0): $00 (air) until triggered, $70 afterwards (bit4 set = solid for every probe; no other code compares against $70). fixed:$D230: when drawing such a metatile and ($0670[screen] & $0F) != 0, its attribute palette is forced to 1. Pal-anim program $0E (bank $20 $BBA2): count 5, delay 8 (9 frames per step), frame ids 44,45,49,50,51 then 0 = end; shown colours of row 2: (07,0F,0F), (16,07,0F), (26,16,06), (37,26,16), then the slot clears (about 45 frames).
- timing: {"trigger": "touch (contact box 16x14)", "palette_fade_steps": 4, "frames_per_step": 9, "anim_phase_frames": 7}
- states: idle [anim 71] phase 0 held; triggered [anim 71] runs to phase 2 then held
- spawn flags set in code: none
- anims: 0x71 $B35A 3 x 7 f ids [2, 3, 4] (tiles from stage 2 section 7)
- uncertain: Whether $0670 is cleared at stage start/checkpoint was not traced. In-game meaning (blocks appearing vs. lighting) is inferred from the code only.
- source: bank3D.asm:1585-1760; fixed_tile_collision.asm:350-365, 1150-1170 (L_D1C5/L_D230, L_D60E); bank20.asm:428-520

### $60 static decoration

- stages [0]; routine 0x3A:$8823 (bank3A.asm:681); anim bank 0x0B
- hp 0; contact 0 (table 0); shape 0x00 (no contact, not shootable) contact [16, 20] weapon [10, 10]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- spawn xvel 1.00
- behaviour: static decoration: anim only, no behaviour (3A:8823 is RTS), shape 0 (no contact, not shootable); Bright Man stage screen $15
- anims: 0x26 $A10E 1 x 9 f ids [118] (tiles from stage 0 section 6)

### $61 Ceiling crawler that drops to the floor and back (MM4 name unknown)

- stages [1]; routine 0x3B:$A9A7 (bank3B.asm:1246); anim bank 0x37
- hp 2; contact 4 (table 4); shape 0xC0 (contact, shootable) contact [16, 20] weapon [10, 10]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 2, Dive 2, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 2 (Rush/Wire 1)
- spawn xvel 0.CC
- spawn: {'code': '$47', 'sub_type': '$90', 'flags': '$90', 'hp_spawn': 2, 'xvel': 0.7969}
- behaviour: PATROL on ceiling ($A9A7, sub $90): if entity_x_dist_px < 64 -> ATTACK setup: PC $AA11, entity_stop_y, dir = $04 (down), sub $91. Else if ent_hp > 0: decrement; entity_move_up with probe v$22 at yvel (1.0 px/f up) to stay pressed to the ceiling; check the ceiling tile above the leading edge ($45 for left / $47 for right = the outer points of v$22); if not solid reverse dir (EOR 3); else crawl with horizontal probe h$2C/h$2D at 0.8 px/f, wall -> reverse. Always clears hflip. When ent_hp == 0: yvel = 1.0, ent_hp = 20; if currently moving sideways -> dir = 0 (pause 20 frames), else face the player (crawl 20 frames). So it alternates 20 frames crawling toward the player and 20 frames still. ATTACK ($AA11): phase 0 -> anim plays. Phase 1: body flips 8 px (y += 8 if dir == down, else y -= 8), phase -> 2. Phase 2 (anim frozen): if dir == down: gravity move probe v$21 (falling)/v$22 (rising), on landing phase -> 3; if dir == up: entity_move_up probe v$22 at yvel, on ceiling contact phase -> 3. Phase 3 anim plays; at phase 4: if dir == down -> FLOOR: PC $AA8D, face the player, sub $92; else -> PATROL: PC $A9A7, yvel 1.0, sub $90. FLOOR ($AA8D): if entity_x_dist_px >= 64 -> go back up: PC $AA11, yvel = 2.0 up, dir = $08, sub $93. Else gravity move probe v$21/v$22; if grounded crawl h$2C/h$2D at 0.8 px/f, reverse at walls; clears hflip.
- timing: {"trigger_range_px": 64, "crawl_speed": 0.7969, "leg_frames": 20, "flip_px": 8, "cling_yvel": 1.0, "return_yvel": 2.0}
- states: ceiling patrol [anim $90] ; drop [anim $91] ; floor crawl [anim $92] ; return up [anim $93] 
- probes: ["v$21(y=5,x=[-11, 0, 11])", "v$22(y=-5,x=[-11, 0, 11])", "h$2C(x=12,y=[-2])", "h$2D(x=-12,y=[-2])"]
- spawn flags set in code: none
- anims: 0x90 $B411 4 x 9 f ids [76, 77, 78, 79]; 0x91 $B417 5 x 17 f ids [80, 80, 81, 82, 82]; 0x92 $B41E 4 x 9 f ids [83, 84, 85, 86]; 0x93 $B424 5 x 9 f ids [87, 87, 88, 89, 89] (tiles from stage 1 section 2)
- uncertain: $45/$47 interpretation (per-point tile results of the last probe) is inferred from use; entity_stop_y sets yvel FF.00 so the drop starts at 1 px/f down then accelerates with gravity.
- source: bank3B.asm:1238-1352

### $6D Homing flyer that lands and becomes a turret (MM4 name unknown)

- stages [2]; routine 0x3B:$AD70 (bank3B.asm:1719); anim bank 0x37
- hp 1; contact 4 (table 4); shape 0xD1 (contact, shootable) contact [16, 24] weapon [10, 14]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 1, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.00
- spawn: {'code': '$4C', 'sub_type': '$9A', 'flags': '$90', 'hp_spawn': 1}
- behaviour: CHASE (sub $9A): if ent_hp == 0: ent_hp = 8, entity_track_player (ent_angle turns one 1/16 step toward the player), set xvel/yvel from the homing table (bank3A $90AA.., see _notes.homing_velocity_table), return without moving. Else decrement ent_hp, move vertically raw (entity_vert_dispatch_raw), probe v$28 with tile_collision_detect (points x=-6/+6, 48 px below): if both points solid -> LAND setup (PC $ADC3, yvel = 0); else move horizontally raw (entity_facing_dispatch, sets hflip). LAND ($ADC3) sub $9A: gravity move probe v$29 (falling)/v$2A (rising); on landing sub $9B (unfold). Sub $9B: when ent_anim_phase reaches 6 -> PC $ADF1, ent_var5 = 31, sub $9C. TURRET ($ADF1): face the player every frame. Sub $9C (idle): decrement var5; at 0 -> sub $9D. Sub $9D: at ent_anim_phase 3 fire one type $6E shot (phase is bumped to 4 so only one per burst); at phase 8 -> var5 = 80, sub $9C.
- timing: {"reaim_period_frames": 8, "land_check_depth_px": 48, "first_burst_delay_frames": 31, "burst_period_frames": 80, "shot_speed": 2.0}
- states: chase/drop [anim $9A] ; unfold [anim $9B] ; idle [anim $9C] ; fire [anim $9D] 
- probes: ["v$28(y=48,x=[-6, 6])", "v$29(y=12,x=[-6, 6])", "v$2A(y=6,x=[-5, 5])"]
- spawn flags set in code: child shape $8F
- children: $6E sub 18: spawn_offset [{"index": "$33", "dx": -4, "dy": -8, "src": "fixed:$F50B/$F5DB+$33"}, {"index": "$34", "dx": 4, "dy": -8, "src": "fixed:$F50B/$F5DB+$34"}]; velocity x 2.0 px/f along facing, straight, no terrain; shape $8F; contact_damage 2; hp 0
- anims: 0x9A $B470 2 x 3 f ids [124, 125]; 0x9B $B474 7 x 5 f ids [126, 127, 128, 128, 129, 130, 130]; 0x9C $B47D 14 x 9 f ids [131, 131, 131, 131, 131, 131, 131, 131, 131, 131, 132, 131, 131, 132]; 0x9D $B48D 9 x 5 f ids [133, 134, 135, 135, 135, 135, 134, 133, 133] (tiles from stage 2 section 7)
- uncertain: tile_collision_detect is assumed to index the vertical probe table ($D69E) as in the gravity routines; ent_angle start value assumed 0 (cleared at spawn not verified).
- source: bank3B.asm:1713-1820

### $70 Underwater walker that leaps out of the water (MM4 name unknown)

- stages [1]; routine 0x3B:$AE4F (bank3B.asm:1821); anim bank 0x37
- hp 1; contact 4 (table 4); shape 0xC0 (contact, shootable) contact [16, 20] weapon [10, 10]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 1, Dive 1, Ring 1, Drill 0, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 2.00
- spawn: {'code': '$4D', 'sub_type': '$98', 'flags': '$90', 'hp_spawn': 1, 'xvel': 2.0}
- behaviour: PATROL ($AE4F, sub $98): horizontal move with terrain probe h$1C/h$1D at xvel (2.0 at spawn); wall -> flip; then face the player (so it effectively always walks toward the player and stalls at walls). No gravity; y stays fixed. If entity_x_dist_px < 64 -> LEAP: yvel = 6.32 up (06.52), xvel = 1.2 (01.33), PC $AE94, ent_hp = $60 (current tile band = water), var5 = start y, sub $99. LEAP ($AE94): entity_process_y_vel (raw, gravity 0.25) + entity_facing_dispatch (raw). If var6 == 0: tile at the centre (probe v$02) & $E0 = band; if it differs from ent_hp: remember it and spawn a splash (type $80, sub $A4, at our x, y & $F0, no flip); if the new band is $60 (re-entering water) -> PC $AEFC (DIVE); else (leaving water) splash y += 16. If the band did not change and y > start y -> var6 = 1 (stop checking). DIVE ($AEFC): entity_process_y_vel; when y > start y: y = start y, sub $98, PC $AF19. SWIM ($AF19): horizontal move with probe h$1C/h$1D at the current xvel (1.2) in the leap direction until a wall, then xvel = 2.0 and PC $AE4F (PATROL).
- timing: {"trigger_range_px": 64, "leap_yvel": 6.3203, "leap_xvel": 1.1992, "patrol_speed": 2.0, "water_band": "$60"}
- states: patrol [anim $98] ; leap [anim $99] ; swim back [anim $98] 
- probes: ["h$1C(x=12,y=[-7, 7])", "h$1D(x=-12,y=[-7, 7])", "v$02(y=0,x=[0])"]
- spawn flags set in code: splash shape $00
- children: $80 sub A4: spawn_offset parent x; y snapped to tile row (y & $F0), +16 when leaving water; velocity none; shape $00; contact_damage 0; hp 0
- sounds: ["none called directly"]
- anims: 0x98 $B450 26 x 5 f ids [118, 119, 118, 119, 118, 119, 118, 119, 118, 119, 118, 119, 118, 119, 118, 119, 118, 119, 118, 119, 118, 119, 118, 119, 120, 121]; 0x99 $B46C 2 x 5 f ids [122, 123] (tiles from stage 1 section 10)
- uncertain: The leap uses raw movement, so it ignores terrain while airborne.
- source: bank3B.asm:1821-1930

### $80 generic effect type

- stages [1]; routine 0x3A:$8823 (bank3A.asm:681); anim bank 0x37
- hp 0; contact 0 (table 0); shape 0x33 (no contact, not shootable) contact [24, 132] weapon [18, 122]; spawn flags 0x96 (world coords (despawn checks), inert/invisible, solid platform (all sides)); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- spawn xvel 1.00
- behaviour: generic effect type (behaviour RTS at 3A:8823; anim only, despawns at anim id 0). Placed in Toad stage as part of the mid-boss set-up (sub $37, flags $96 = inert + solid platform, shape $33); the mid-boss $2B clears the inert flag of slots $15/$16 when its intro ends (see $2B)
- anims: 0x37 $B200 2 x 7 f ids [129, 130] (tiles from stage 1 section 6)

### $8E ceiling bat that hides, drops at the player and returns to the ceiling (guess: Battonton)

- stages [2, 3]; routine 0x3B:$AFEC (bank3B.asm:2020); anim bank 0x0F
- hp 2; contact 3 (table 3); shape 0x80 (contact) contact [16, 20] weapon [10, 10]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: none (not killable)
- damage: B 1, Rain 2, Dive 1, Ring 2, Drill 2, Dust 1, Phar 2, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.00
- behaviour: HIDE (PC $AFEC, sub $69, shape $80 = contact only, not shootable): if ent_hp==0 pick hide time = 60 ($3C) or 180 ($B4) by ((LFSR $E6 - $E5 - !C) & 1) (3B:B00A-B017; LFSR not written back); else ent_hp-- and when it reaches 0: shape $C0 (contact + shootable, hitbox 0), sub $6A, PC $B01B (3B:AFF6-B007). No player range check: it drops on the timer alone. EMERGE (PC $B01B): wait until sub-$6A anim phase == 2 (2 phases x 6 frames = 12 frames), then sub $6B (3B:B01B-B02B). FLY: when var5==0: dir16 = entity_distance_calc; xvel = $B0C5[d].$B0B1[d], yvel = $B0C9[d].$B0B5[d], ent_dir = $F796[d], var5 = $79 (3B:B02E-B057). The four tables overlap; resulting speed per axis (X sub, Y sub; px bytes are all 0): d0 (0,$80) d1 ($40,$6E) d2 ($5A,$5A) d3 ($6E,$40) d4 ($80,0) d5 ($6E,$40) d6 ($5A,$5A) d7 ($40,$6E) d8 (0,$80) d9 ($40,$6E) d10 ($5A,$5A) d11 ($6E,$40) d12 ($80,0) d13 ($6E,$40) d14 ($5A,$5A) d15 ($40,$6E) => 0.5 px/f total toward the player. var5-- every frame (3B:B05A), so it re-aims every 121 frames. Moves with entity_facing_dispatch + entity_vert_dispatch_raw (no terrain, passes through walls). Each frame entity_same_screen: if the player overlaps its contact box (shape 0: |dx|<16, |dy|<20) -> yvel = 2.00, PC $B07D (3B:B063-B079). It only retreats after touching the player. RETREAT (PC $B07D): entity_move_up with vertical probe $3A (one point at y-12, x+0) at 2 px/f until blocked by a ceiling tile (C=1), then sub $6C; when its anim phase == 2 (12 frames): PC $AFEC, ent_hp=0, var5=0, shape $80, sub $69 (back to HIDE with a new random 60/180 timer) (3B:B07D-B0AE). xvel is not cleared but not applied while retreating.
- timing: {"hide_frames": [60, 180], "hide_rng": "(($E6 - $E5 - borrow) & 1) ? 180 : 60 (3B:B00A)", "emerge_frames": 12, "reaim_period": 121, "fly_speed_px_f": 0.5, "retreat_speed_px_f": 2.0, "burrow_frames": 12}
- states: hide [anim 69] shape $80; emerge [anim 6A] shape $C0 from here; fly [anim 6B] aimed 0.5 px/f; retreat_burrow [anim 6C] set after the ceiling is reached
- spawn flags set in code: shape $80 hidden <-> $C0 active
- anims: 0x69 $B7D2 1 x 9 f ids [214]; 0x6A $B7D5 3 x 6 f ids [213, 212, 212]; 0x6B $B7DA 4 x 6 f ids [209, 210, 211, 210]; 0x6C $B7E0 3 x 6 f ids [212, 213, 214] (tiles from stage 2 section 3)
- uncertain: Name is a guess.
- source: bank3B.asm:2015-2121 (the '$91 water skimmer' header at line 2071 is misplaced inside the $8E code; $B05D-$B0B0 are still $8E)

### $9A buried gun emplacement that opens when the player comes within 128 px and fires one aimed heavy shot (name unknown)

- stages [3]; routine 0x3B:$B198 (bank3B.asm:2199); anim bank 0x0D
- hp 6; contact 6 (table 6); shape 0x95 (contact) contact [16, 28] weapon [10, 18]; spawn flags 0x94 (world coords (despawn checks), inert/invisible); death transform None; drop: none (not killable)
- damage: B 1, Rain 2, Dive 6, Ring 2, Drill 2, Dust 2, Phar 6, Flash 255, Skull 2 (Rush/Wire 1)
- spawn xvel 1.00
- behaviour: WATCH (PC $B198): if ent_hp>0: ent_hp-- and return (rest). If flags bit2 (inert, i.e. invisible/no contact) set: if |player x - x| (entity_x_dist_px, 16-bit) < $80 -> clear bit2, shape $D5 (contact + shootable, hitbox $15), anim phase/var3 = 0 (3B:B1BA-B1D3). While inert: not drawn, no contact (shape $95 has no shootable bit either). OPENING: once flags bit2 clear and anim phase >= 6 -> PC $B1D7 (3B:B1A1-B1B9). ATTACK (PC $B1D7): every frame entity_set_facing + facing_to_flags. If var5 (pause) > 0: var3=0 (hold), var5--, when it hits 0 anim phase++ (3B:B1DD-B1EC). Only acts on the first frame of a phase (var3==0): phase $15 -> fire; phase $1F -> var5 = $40 (64-frame hold); phase $26 -> close: flags |= 4 (inert/invisible again), shape $95, PC $B198, ent_hp = 30 (3B:B1EF-B21F). FIRE (3B:B226): d = entity_distance_calc; class = d>>1; ent_dir = own horizontal facing | vertical bits of $F796[d]; spawn type $9B in a free slot: shape $8E, enemy_hp 3, dir = parent dir, offset $33 (facing left: -4,-8) / $34 (right: +4,-8), sub $99; velocities by class from $B27D-$B29C: X px.sub = [1.6A,1.6A,1.6A,1.D9,2.00,1.D9,1.6A,1.6A], Y = [1.6A,1.6A,1.6A,0.C3,0.00,0.C3,1.6A,1.6A]. The Y speed is applied only if $F796[d] has a vertical bit (dir16 4 and 12 are pure horizontal). Note class = d>>1 mixes left/right halves (e.g. d 8,9 = below -> class 4 = X 2.00, Y 0), reproduced literally.
- timing: {"wake_range_x_px": 128, "phase_frames": 3, "open_to_attack_frames": 18, "fire_at_frame_after_wake": 63, "pause_at_frame": 93, "pause_frames": 64, "close_after_pause_frames": 21, "rest_frames": 30, "shots_per_cycle": 1}
- states: dormant (inert, invisible) [anim 98] shape $95; open/attack [anim 98] 39-phase cycle, shape $D5
- spawn flags set in code: flags bit2 (inert) cleared on wake, set on close
- children: $9B sub 99: spawn_offset $33 (-4,-8) facing left / $34 (+4,-8) facing right; velocity see FIRE (class table $B27D/$B285/$B28D/$B295); shape $8E (contact, NOT shootable, hitbox $0E: contact |dx|<12 |dy|<16); contact_damage 2 (3A:8413+$9B); hp 3 written to ent_enemy_hp (3B:B249) but shape lacks bit6, so weapon hits tink/pass (per the damage engine)
- anims: 0x98 $A9FA 39 x 3 f ids [40, 40, 41, 41, 42, 42, 43, 43, 44, 44, 44, 44, 44, 45, 45, 46, 47, 48, 47, 46, 47, 49, 49, 50, 50, 51, 51, 52, 52, 52, 52, 52, 53, 53, 54, 54, 55, 55, 55] (tiles from stage 3 section 4)
- uncertain: Whether weapons can hit an inert entity is decided by the damage engine (not re-checked here).
- source: bank3B.asm:2193-2312

### $A1 walker that charges twice when the player is within 48 px (name unknown)

- stages [2]; routine 0x3B:$B37E (bank3B.asm:2420); anim bank 0x0F
- hp 3; contact 4 (table 4); shape 0xCD (contact, shootable) contact [20, 24] weapon [14, 14]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 3, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.00
- behaviour: WALK (PC $B37E, ent_hp==0): entity_player_collide with vertical probe $08 (y+12, x -11/0/11): gravity + floor; if still airborne return (3B:B3BB). Else entity_horiz_dispatch probe $14/$15 (x +-12, y -11/0/11) at xvel 1.00; wall -> entity_flip_direction (3B:B3C2-B3C9). If |dx to player| < $30 -> ent_hp = 10 (3B:B3CC-B3D5). WIND-UP (ent_hp>0): var3=0 (anim hold), no movement or gravity; ent_hp--; at 0: PC $B3D9, angle = 1 (one extra dash), xvel 2.00, shape $8D (contact, NOT shootable, hitbox $0D), var5 = 32, entity_set_facing, sub $68 (3B:B37E-B3B8). DASH (PC $B3D9): if var6 > 0 (turnback pause): var6--, when 0: var5 = 32 and entity_flip_direction (then continues the same frame). Gravity probe $08 (airborne -> return), horizontal probe $14/$15 at 2 px/f, wall -> flip (that frame skips the leg timer). var5--; at 0: angle--; if angle >= 0 -> var6 = 30 (stand still 30 frames, then dash back the other way); else back to WALK: xvel 1.00, shape $CD, entity_set_facing, sub $67 (3B:B3D9-B42C).
- timing: {"trigger_range_x_px": 48, "windup_frames": 10, "dash_speed": 2.0, "dash_leg_frames": 32, "dashes": 2, "turnback_pause_frames": 30, "walk_speed": 1.0}
- states: walk [anim 67] shape $CD shootable; wind-up [anim 67] anim held; dash [anim 68] shape $8D not shootable
- spawn flags set in code: shape $CD <-> $8D
- anims: 0x67 $B7C1 8 x 5 f ids [198, 199, 200, 201, 202, 203, 202, 203]; 0x68 $B7CB 5 x 5 f ids [204, 205, 206, 207, 208] (tiles from stage 2 section 6)
- source: bank3B.asm:2414-2498

### $A7 stationary two-attack enemy: lobs bombs from its top, fires straight shots from its bottom (guess: Totem Polen)

- stages [0]; routine 0x3B:$B430 (bank3B.asm:2508); anim bank 0x0F
- hp 12; contact 6 (table 6); shape 0xEE (contact, shootable) contact [28, 44] weapon [22, 34]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 4, Dive 1, Ring 3, Drill 3, Dust 2, Phar 2, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.00
- behaviour: CHOOSE (PC $B434; $B430-$B432 is a dead LDY/BEQ): if ent_hp>0 -> ent_hp-- (rest) and return. Wait until anim phase == 0 and var3 == 0. Pick Y: 1 (attack B) if var6 == 2; else 0 (attack A) if angle == 2; else Y = ($E6 + $E7 + C) & 1 (LFSR not stored). PC = ($B57F[Y] << 8) | $B57D[Y] (A: $B475, B: $B50A), var5 = $B581[Y] (A: 3, B: 2), sub-type = $B57B[Y] written directly (A: $61, B: $62; no anim reset) (3B:B434-B471). var6 counts consecutive A attacks, angle counts consecutive B attacks, so neither runs 3 times in a row (the disassembly comments swap the names). ATTACK A (PC $B475, lob x3): entity_set_facing each frame. If ent_hp>0: ent_hp--, at 0 sub-type++ ($60 -> $61, anim phase not reset). On anim phase 3: phase = 4 and spawn bomb. On phase 5: sub $60 (anim reset), var5--; if var5>0 -> ent_hp = 32 (wait); else angle = 0, var6++, go to REST (3B:B475-B4AB). BOMB (3B:B4AE): type $A9, shape $8F, enemy_hp 0, dir = parent dir, offset $63 (facing left: +8,-28) / $64 (facing right: -8,-28), sub $63, yvel 4.00 UP, xvel = |dx to player| / T in 8.8 (div16) with T = 40 frames if |dx| < 96 else 50 (3B:B4D7-B505). ATTACK B (PC $B50A, shoot x2): entity_set_facing each frame. On phase 9: phase = $0A and spawn shot; on phase $0F: var5--; if >0 restart the anim (phase 0, var3 0); else var6 = 0, angle++, go to REST (3B:B50A-B52E). SHOT (3B:B545): type $A8, shape $8F, enemy_hp 0, dir = parent dir, offset $65 (left: -8,+28) / $66 (right: +8,+28), sub $08, xvel 4.00. Quirk: the path ends with LDX temp_0F although this path never stores temp_0F, so X returned to the bank3A loop is stale for that frame's weapon-hit check (3B:B578); the loop reloads X from $EB afterwards (3A:L_8052). REST (L_B531): PC $B434, ent_hp = 60, sub $60 (3B:B531-B542).
- timing: {"rest_frames": 60, "attackA_throws": 3, "attackA_between_throws_frames": 32, "attackA_anim": "$61 6 phases x 9 frames; bomb at start of phase 3, phase 5 ends a throw", "attackB_shots": 2, "attackB_anim": "$62 16 phases x 5 frames; shot at start of phase 9, phase $0F ends a shot", "bomb_flight_T": "40 if |dx|<96 else 50", "bomb_yvel_up": 4.0, "shot_speed": 4.0, "never_same_attack_3x": true}
- states: rest/choose [anim 60] ; attack A (lob) [anim 61] back to $60 between throws; attack B (shoot) [anim 62] 
- spawn flags set in code: none
- children: $A9 sub 63: spawn_offset $63 (+8,-28) when parent faces left / $64 (-8,-28) when facing right; velocity yvel +4.00 (up), gravity $40/256 per frame; xvel = |dx|/T (T 40 or 50) along the parent's facing; shape $8F (contact, not shootable, hitbox $0F: |dx|<11 |dy|<15); contact_damage 2; hp 0 | $A8 sub 08: spawn_offset $65 (-8,+28) facing left / $66 (+8,+28) facing right; velocity xvel 4.00 along the parent's facing; shape $8F; contact_damage 2; hp 0
- anims: 0x60 $B797 2 x 9 f ids [187, 188]; 0x61 $B79B 6 x 9 f ids [187, 188, 187, 189, 189, 189]; 0x62 $B7A3 16 x 5 f ids [187, 187, 188, 188, 190, 191, 192, 192, 193, 193, 193, 192, 192, 191, 190, 190] (tiles from stage 0 section 2)
- uncertain: Name is a guess. The bomb's 'lands on the player' intent is approximate (y(t) = 4t - t^2/8 from the head).
- source: bank3B.asm:2499-2672

### $B0 wall/floor turret that opens on a random 60/90-frame timer and fires one straight shot (name unknown)

- stages [2]; routine 0x3B:$B598 (bank3B.asm:2673); anim bank 0x0D
- hp 1; contact 4 (table 4); shape 0x80 (contact) contact [16, 20] weapon [10, 10]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: none (not killable)
- damage: B 1, Rain 1, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- spawn xvel 1.00
- behaviour: WATCH (PC $B598): entity_facing_to_flags (facing is the spawn-time facing toward the player; never re-aimed). If ent_hp>0: var3=0 (hold anim), ent_hp--, and if still >0 return. When ent_hp is 0 (also on the very first frame, since ent_hp starts at 0): anim phase++ (opens), shape $C0 (contact + shootable, hitbox 0), PC $B5BD (3B:B59B-B5B9). OPEN (PC $B5BD): act only when var3 == 6 (the last frame of a phase): phase 1 -> fire; phase 3 -> close: ent_hp = $B61D[($E7 + $E5 + C) & 1] = 60 or 90, PC $B598, shape $80 (contact only, not shootable) (3B:B5BD-B5EB). The anim tick in the same frame wraps phase 3 -> 0 (closed). FIRE (3B:B5EC): type $B1, shape $8F, enemy_hp 0, dir = parent dir, offset $39 (facing left: -8,0) / $3A (right: +8,0), sub $08, xvel 1.80 (1.5 px/f).
- timing: {"phase_frames": 7, "first_open": "immediately at spawn", "fire_after_open_frames": 7, "close_after_open_frames": 21, "closed_delay_frames": [60, 90], "shot_speed": 1.5}
- states: closed [anim 9F] phase 0 held, shape $80; open [anim 9F] phases 1-3, shape $C0
- spawn flags set in code: shape $80 <-> $C0
- children: $B1 sub 08: spawn_offset $39 (-8,0) / $3A (+8,0); velocity xvel 1.80 along the parent's facing; shape $8F; contact_damage 2; hp 0
- anims: 0x9F $AA3B 4 x 7 f ids [66, 67, 68, 68] (tiles from stage 2 section 5)
- source: bank3B.asm:2673-2754 (the $B9/$B2 headers at lines 2698/2708 are misplaced inside this routine)

### $B8 Robot Master intro shell

- stages [0, 1, 2, 3]; routine 0x35:$A7F9 (bank35.asm:892); anim bank 0x0F
- hp 0; contact 0 (table 0); shape 0x00 (no contact, not shootable) contact [16, 20] weapon [10, 10]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- spawn xvel 1.00
- behaviour: Robot Master intro shell (35:A7F9). Spawned in the boss room; becomes the boss of the stage ($A8BC: stage 0-3 -> $8B,$8D,$7E,$84). Covered by R3 (MM4_BOSSES.md).

### $C1 placed item pickup (stays where placed, no gravity)

- stages [0, 1, 2, 3]; routine 0x3B:$BC4A (bank3B.asm:3504); anim bank 0x37
- hp 28; contact 0 (table 0); shape 0x00 (no contact, not shootable) contact [16, 20] weapon [10, 10]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- spawn xvel 1.00
- behaviour: Every frame entity_same_screen (shape 0: |dx|<16, |dy|<20). On overlap: entity_timer_bitmask (fixed:$FC9E) sets bit spawn_idx in the $0100 bitmap so the spawn entry is never placed again; entity_deactivate; sub < $51 -> collect handler by sub (see _item_drop.handlers); sub >= $51 -> $0064+sub ($B0+weapon) = $9C (owned, full), queue_sound_param $3A, ceremony_timer = $FF, player_state = $11 (item-get ceremony) (3B:BC4A-BC77).
- sounds: ["$1F 1-UP/E-tank", "$29 per refill unit", "$3A weapon/adaptor"]
- anims: 0x1A $B17A 2 x 7 f ids [162, 163]; 0x1C $B182 2 x 7 f ids [166, 167]; 0x1F $B18D 2 x 9 f ids [171, 172]; 0x1E $B18A 1 x 9 f ids [170]; 0x1B $B17E 2 x 7 f ids [164, 165]; 0x1D $B186 2 x 7 f ids [168, 169] (tiles from stage 0 section 3)
- source: bank3B.asm:3500-3534

### $C2 placed adaptor/weapon item that is not marked collected (Balloon adaptor in Pharaoh's stage)

- stages [3]; routine 0x3B:$BC44 (bank3B.asm:3500); anim bank 0x0D
- hp 0; contact 0 (table 0); shape 0x00 (no contact, not shootable) contact [16, 20] weapon [10, 10]; spawn flags 0x90 (world coords (despawn checks)); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- spawn xvel 1.00
- behaviour: If player_state == 4 (riding Rush Marine) it cannot be collected. Otherwise as C1 but skips the $0100 killed-bitmap write. Sub $52 -> $0064+$52 = $B6 = weapon 6 (Balloon) meter = $9C, sound $3A, ceremony (player_state $11). Weapon meter mapping from include/zeropage.inc:75-83 ($B5 Wire, $B6 Balloon).
- sounds: ["$3A"]
- anims: 0x52 $A8B4 2 x 7 f ids [237, 238] (tiles from stage 3 section 1)
- uncertain: How it avoids reappearing after collection (no bitmap write) was not traced; probably the spawn or the item code checks the owned bit.
- source: bank3B.asm:3500-3526

### $C9 ride-on platform that swings back and forth along the same U-shaped arc (Bright stage)

- stages [0]; routine 0x3D:$A980 (bank3D.asm:1163); anim bank 0x37
- hp 0; contact 0 (table 0); shape 0x02 (no contact, not shootable) contact [24, 20] weapon [18, 10]; spawn flags 0x92 (world coords (despawn checks), solid platform (all sides)); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- spawn xvel 1.4C
- behaviour: WAIT: same 'player in contact box at y-1' test as $2F; on trigger PC $A99A, dir = 1. SWING (PC $A99A): if var6 > 0: var6-- and return (end pause; the rider code is skipped during it). Rider flag as $2F. entity_facing_dispatch at 1.4C, hflip cleared. Moving right: y += $AA1F[ent_hp++]; when the step used was $47 -> turn. Moving left: y -= $AA1F[ent_hp--] (same steps in reverse); when the step used was 0 -> turn. Turn: ent_hp = step index ($47 or 0), dir ^= 3, var6 = 10. Rider: player y = y - 20, entity_check_ladder, entity_tile_collision. Keeps swinging forever once triggered.
- timing: {"arc_steps": 72, "end_pause_frames": 10, "x_speed": "1.4C", "period_frames": "about 164 (72+10+72+10)"}
- states: idle/swing [anim AC] 
- spawn flags set in code: none
- anims: 0xAC $B4E6 2 x 5 f ids [171, 172] (tiles from stage 0 section 6)
- source: bank3D.asm:1163-1247

### $CD helper with no behaviour

- stages [1]; routine 0x3A:$8824 (bank3A.asm:683); anim bank 0x37
- hp 0; contact 4 (table 4); shape 0xAC (contact) contact [40, 44] weapon [34, 34]; spawn flags 0x94 (world coords (despawn checks), inert/invisible); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- spawn xvel 1.00
- behaviour: helper with no behaviour (3A:8824 RTS). Toad stage: code $1F = sub $38 inert body part of the mid-boss (shape $AC, cleared to active by $2B); code $86 = sub 0 (not drawn) shape $80: an invisible contact-damage zone (contact 4) at x168 y152 on the mid-boss screens
- anims: 0x38 $B204 1 x 9 f ids [131] (tiles from stage 1 section 6)

### $11 rising shot (from walker $10)

- spawned by $10; routine 0x3A:$90EA (bank3A.asm:1792); anim bank 0x37
- hp 1; contact 4 (table 4); shape 0xCF (contact, shootable) contact [11, 15] weapon [5, 5]; spawn flags None (None); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 1, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- behaviour: rises 2 px/f until it leaves the screen (despawn rules)
- spawn by parent: spawn_offset offset idx 2 = (0,-16); velocity dir up ($08), yvel 2.00, raw vertical (3A:90EA = JMP entity_vert_dispatch_raw), no terrain; shape $CF (shootable+contact, hitbox $0F: contact |dx|<11 |dy|<15); contact_damage 4; hp 1; anim sub $04 ids 03 04, 4 ticks each; src bank3A.asm:1727-1750
- anims: 0x04 $B0F0 2 x 4 f ids [3, 4] (tiles from stage 2 section 0)

### $14 sand creature rising from the floor

- spawned by $15; routine 0x3A:$942B (bank3A.asm:2202); anim bank 0x37
- hp 4; contact 4 (table 4); shape 0x95 (contact) contact [16, 28] weapon [10, 18]; spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 1, Rain 4, Dive 2, Ring 2, Drill 0, Dust 2, Phar 2, Flash 255, Skull 2 (Rush/Wire 1)
- behaviour: RISE (PC $942B): emits 3 splash children (one every 9 frames, first immediately: var6 reloads to 8 and counts down), moves raw vertically 1 px/f up. When y < $B0 (176) after ~40 frames: DRIFT (PC $9470): face the player, drift time = $94E2[rand&3] = 120,80,48,80 frames, sub $14, shape $D5 (shootable+contact). Each frame terrain-checked horizontal move (probe h14) at xvel; on a wall or when the timer ends: SINK: dir=4 (down), PC back to $942B, 3 more splash children, shape $95 (not shootable), sub $15; sinks 1 px/f and deactivates when y >= $D0 (208).
- spawn by parent: spawn_offset same x, y=216; velocity rise: yvel 1.00 raw vertical; drift: xvel 1 or 2 px/f; shape $95 while rising/sinking (contact, NOT shootable, hitbox $15 |dx|<16 |dy|<28); $D5 while drifting (shootable); contact_damage 4; hp 4; anim sub $15 (rise/sink) ids 36 36 37 38 38 37, 2 ticks each; sub $14 (drift) ids 39 3A, 3 ticks; src bank3A.asm:2165-2290
- anims: 0x15 $B160 6 x 2 f ids [54, 54, 55, 56, 56, 55] (tiles from stage 3 section 0)

### $19 follower flier

- spawned by $18; routine 0x3A:$9766 (bank3A.asm:2573); anim bank 0x37
- hp 1; contact 3 (table 3); shape 0xCE (contact, shootable) contact [12, 16] weapon [6, 6]; spawn flags None (None); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 1, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- behaviour: Timer = leader's remaining swoop time at spawn. SWOOP like the leader (same arc code L_973E) until the timer ends, i.e. ends together with the leader. Then AIM once: entity_distance_calc 16-dir angle a; dir = $97C3[a], sprite = $97D3[a], velocity index a&7 into overlapping tables: x (0,0.914,1.699,2.211,2.398,2.211,1.699,0.914), y (2.398,2.211,1.699,0.914,0,0.914,1.699,2.211) -> about 2.4 px/f toward the player. Then straight raw flight (PC $97A5) until despawn.
- spawn by parent: spawn_offset y = leader's cruise height var1; x = camera_x + 1 if the leader moves right, camera_x + 255 if left (enters at the screen edge); velocity xvel 1.33 hex (1.199), yvel 1.F0; same dir as the leader; shape $CE (shootable+contact, hitbox $0E |dx|<12 |dy|<16); contact_damage 3; hp 1; anim sub $31 ids 6E 6F; aimed sprites by angle 0..15: 34 35 35 35 31 33 33 33 32 33 33 33 31 35 35 35 (sub $32 ids 70 71, $33 ids 72 73, $34 ids 74 75, $35 ids 76 77; all 3 ticks); src bank3A.asm:2509-2620
- anims: 0x31 $B1D5 2 x 3 f ids [110, 111] (tiles from stage 1 section 0)

### $1D egg (hatches into 5 hatchlings)

- spawned by $1C; routine 0x3A:$99ED (bank3A.asm:2844); anim bank 0x37
- hp 2; contact 4 (table 4); shape 0xCE (contact, shootable) contact [12, 16] weapon [6, 6]; spawn flags None (None); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 2, Dive 2, Ring 2, Drill 2, Dust 2, Phar 2, Flash 255, Skull 2 (Rush/Wire 1)
- behaviour: EGG (3A:99ED): moves with gravity (no terrain). Min 32 frames (var5). Then every 8th frame (ent_hp&7==0) a coin flip (rand&1==0) cracks it: deactivate and spawn 5 type $1E. 
- spawn by parent: spawn_offset offset 2 (0,-16); velocity xvel 0, yvel 4.00 (UP: entity_process_y_vel, + = up) with gravity 0.25/f^2, no terrain; the disassembly comment says 'falls fast' but by the engine's sign it is tossed up first (apex after 16 frames, ~32 px); shape $CE (shootable+contact, hitbox $0E |dx|<12 |dy|<16); contact_damage 4; hp 2; anim sub $4F ids BD BE, 5 ticks; src bank3A.asm:2809-2880
- anims: 0x4F $B281 2 x 5 f ids [189, 190] (tiles from stage 0 section 0)

### $1E hatchling

- spawned by $1D; routine 0x3A:$9A70 (bank3A.asm:2898); anim bank 0x37
- hp 0; contact 2 (table 2); shape 0x8F (contact) contact [11, 15] weapon [5, 5]; spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 255, Skull 255 (Rush/Wire 0)
- behaviour: hatchling: straight raw flight (3A:9A70) until despawn
- spawn by parent: spawn_offset at the egg; velocity 5-way fan, index 0..4: (x 1.5 dir right), (1.059,1.059 down-right), (y 1.5 down), (1.059,1.059 down-left), (x 1.5 left) - tables $9A57-$9A6F; shape $8F (contact, NOT shootable, hitbox $0F |dx|<11 |dy|<15); contact_damage 2; hp 0; anim sub $50 ids BF C0, 5 ticks; src bank3A.asm:2865-2900
- anims: 0x50 $B285 2 x 5 f ids [191, 192] (tiles from stage 0 section 0)

### $2C mid-boss bomb

- spawned by $2B; routine 0x3D:$A7E5 (bank3D.asm:961); anim bank 0x37
- hp 2; contact 2 (table 2); shape 0xCE (contact, shootable) contact [12, 16] weapon [6, 6]; spawn flags None (None); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 0, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- behaviour: 3D:A7E5: entity_player_collide with vertical probe $11 (single point at the centre): gravity + floor; if it lands (C=1) -> burst. Else entity_horiz_dispatch probe $1A/$1B (single point) -> wall hit -> burst. Burst: entity_deactivate, sub $62, type $83, shape $B7 (contact, not shootable, hitbox $37: |dx|<32 |dy|<36).
- spawn by parent: spawn_offset absolute (x $D4, y $60) on the parent's screen; velocity yvel +4.E5 (up) with gravity; xvel 1.A1/2.72/3.43 leftward by player distance; shape $CE (contact + shootable, hitbox $0E); contact_damage 2; hp 2; anim 37:B207 2 phases dur 3 ids [132,133]
- anims: 0x39 $B207 2 x 4 f ids [132, 133] (tiles from stage 1 section 6)

### $2D death transform of $2B: restores background, clears enemies

- spawned by $2B; routine 0x3D:$A846 (bank3D.asm:1006); anim bank 0x37
- hp None; contact 0 (table 0); shape None (None); spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 2, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- behaviour: 3D:A846: each frame with $1D free: $1C = camera_screen, $1D = $A806[ent_hp++] (redraws the same 6 blocks from the real screen's layout, erasing the machine graphic). After 6: deactivate slots $17..$06 (all enemies, including itself), then slot $16 = type $3C, sub $62 (entity_init_subtype_y; slot $16's ent_hp/var5 are not cleared).
- spawn by parent: shape 0; contact_damage 0

### $34 dropped bomb

- spawned by $33; routine 0x3A:$9D69 (bank3A.asm:3262); anim bank 0x37
- hp None; contact 2 (table 2); shape 0x8F (contact) contact [11, 15] weapon [5, 5]; spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 255, Skull 255 (Rush/Wire 0)
- behaviour: falls straight at 2 px/f until despawn below the screen
- spawn by parent: spawn_offset bomber x, y+12; velocity dir 4 (down), yvel 2.00, raw vertical (3A:9D69), passes through terrain; shape $8F (contact, not shootable, hitbox $0F); contact_damage 2; hp not written (enemy hp left over from the slot; not shootable anyway); anim sub $57 id D1; src bank3A.asm:3203-3236
- anims: 0x57 $B2CE 1 x 9 f ids [209] (tiles from stage 3 section 0)

### $36 slider minion

- spawned by $35; routine 0x3A:$9E3C (bank3A.asm:3364); anim bank 0x37
- hp 1; contact 2 (table 2); shape 0xDA (contact, shootable) contact [16, 16] weapon [10, 6]; spawn flags None (None); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 1, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- behaviour: slides straight until despawn
- spawn by parent: spawn_offset $12 (+36,+4) if moving right, $11 (-36,+4) if left; velocity xvel 2.00, parent's dir; raw horizontal (3A:9E3C), no gravity/terrain; shape $DA (shootable+contact, hitbox $1A |dx|<16 |dy|<16); contact_damage 2; hp 1; anim sub $61 id EC; src bank3A.asm:3340-3364
- anims: 0x61 $B31F 1 x 9 f ids [236] (tiles from stage 1 section 0)

### $38 light bulb (relights the room)

- spawned by $C8; routine 0x3A:$9F1D (bank3A.asm:3484); anim bank 0x37
- hp None; contact 0 (table 2); shape 0x00 (no contact, not shootable) contact [16, 20] weapon [10, 10]; spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- behaviour: 3A:9F1D: rises until yvel turns negative, then goes inert (flags bit2) and makes 3 blasts (type $80 sub $4A, shape 0, offsets $1C (0,0), $1D (-8,+8), $1E (+16,+16)) 10 frames apart; after the third it deactivates and, if the screen is dark or fading out (fade_state 1..$7F), starts the fade-in: fade_delay 0, fade_amount $30, fade_state $80 (lights come back).
- spawn by parent: spawn_offset at the $C8 position; velocity yvel 6.00 UP with gravity (entity_process_y_vel), no terrain; disassembly comment says 'falls' but the sign makes it rise; apex after 24 frames (~72 px); shape $00 (no collision); contact_damage 2; hp -; anim sub $49 ids 5C 5D, 5 ticks; blast sub $4A ids 5E 5F 60 61 62 61 62 63 64 B2 B2 then 0, 3 ticks; src bank3A.asm:3484-3527
- anims: 0x49 $B251 2 x 5 f ids [92, 93] (tiles from stage 0 section 0)

### $39 sand jet

- spawned by $12; routine 0x3A:$91DC (bank3A.asm:1914); anim bank 0x37
- hp 0; contact 1 (table 1); shape 0x8F (contact) contact [11, 15] weapon [5, 5]; spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 255 (Rush/Wire 0)
- behaviour: sand jet / particle sliding sideways until off-screen
- spawn by parent: spawn_offset $1A (-16,+2) for the left one, $1B (+16,+2) for the right one; velocity xvel 2.00, dir 2 (left) / 1 (right); raw horizontal only (3A:91DC JMP entity_facing_dispatch), no gravity/terrain; shape $8F (contact, not shootable, hitbox $0F |dx|<11 |dy|<15); contact_damage 1; hp 0; anim sub $18 id 41 (9 ticks, loops); src bank3A.asm:1883-1914
- anims: 0x18 $B170 1 x 9 f ids [65] (tiles from stage 3 section 5)

### $3B multi-explosion

- spawned by $3C; routine 0x3A:$9F85 (bank3A.asm:3539); anim bank 0x37
- hp None; contact 0 (table 0); shape None (None); spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- behaviour: same code as $83 (3A:9F85): sound $28 and 9 debris blasts; shape 0 so harmless
- spawn by parent: shape 0; contact_damage 0
- anims: 0x62 $B322 6 x 3 f ids [120, 121, 122, 123, 124, 0] (tiles from stage 1 section 6)

### $3C delayed blast spawner

- spawned by $2D; routine 0x3A:$9FE8 (bank3A.asm:3591); anim bank 0x37
- hp None; contact 0 (table 0); shape None (None); spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- behaviour: 3A:9FE8 (continues into 3B:A000): if ent_hp>0 ent_hp--; else spawn type $3B (shape 0, sub $62) at offset $A02B[var5] = $25,$26,$27,$28,$1C, sound $28, ent_hp = 6, var5++; deactivates after 5.
- spawn by parent: shape 0; contact_damage 0
- anims: 0x62 $B322 6 x 3 f ids [120, 121, 122, 123, 124, 0] (tiles from stage 1 section 6)

### $41 block shard

- spawned by $98; routine 0x3B:$A29F (bank3B.asm:350); anim bank 0x37
- hp 1; contact 4 (table 4); shape 0xCF (contact, shootable) contact [11, 15] weapon [5, 5]; spawn flags None (None); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 1, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- behaviour: Each frame: gravity move probe v$14 (falling)/v$15 (rising); on landing (C=1) -> deactivate. Else horizontal move with probe h$1E/h$1F (terrain); wall -> deactivate. Then clears hflip (sprite never flipped). (3B:A29F-A2B7)
- spawn by parent: spawn_offset parent position; velocity [{"index": 0, "yvel_up": 2.8281, "xvel": 1.0586, "dir": "$02", "dir_meaning": "left", "sub_type": "$68"}, {"index": 1, "yvel_up": 4.8945, "xvel": 0.4062, "dir": "$02", "dir_meaning": "left", "sub_type": "$6A"}, {"index": 2, "yvel_up": 2.0, "xvel": 0.5, "dir": "$02", "dir_meaning": "left", "sub_type": "$6B"}, {"index": 3, "yvel_up": 3.4531, "xvel": 1.1484, "dir": "$01", "dir_meaning": "right", "sub_type": "$69"}]; shape $CF; contact_damage 4; hp 1
- anims: 0x68 $B341 1 x 9 f ids [245]; 0x6A $B347 1 x 9 f ids [247]; 0x6B $B34A 1 x 9 f ids [248]; 0x69 $B344 1 x 9 f ids [246] (tiles from stage 2 section 7)

### $4C death transform of $1C: explosion + lights out

- spawned by $1C; routine 0x3D:$AA86 (bank3D.asm:1275); anim bank 0x37
- hp None; contact 0 (table 0); shape None (None); spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- behaviour: 3D:AA86 (bank3D.asm:1271): sets sub $62 (explosion ids 78-7C then 0 = despawn); if no palette fade is running (fade_state&$7F==0): fade_delay=0, fade_amount=$10, fade_state=1 (BG palette fades to dark: every 5 frames subtract amount from all 16 BG colours, amount += $10 until $50, then fade_state=$40) and lights-out timer $0143/$0144 = $0258 = 600 frames. Bank3C:13-35: in stage 0, while fade_state==$40 the timer counts down; at 0 fade-in starts (amount $30, fade_state $80, -$10 every 5 frames).
- spawn by parent: spawn_offset death transform in place; velocity none; shape inherited; contact_damage 0; hp n/a; src bank3D.asm:1271-1295, bank3C.asm:13-35, fixed_nametable_update.asm:470-540
- anims: 0x62 $B322 6 x 3 f ids [120, 121, 122, 123, 124, 0] (tiles from stage 0 section 0)

### $4F spit shot

- spawned by $4E; routine 0x3B:$A555 (bank3B.asm:685); anim bank 0x37
- hp 0; contact 2 (table 2); shape 0x8F (contact) contact [11, 15] weapon [5, 5]; spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 255, Skull 255 (Rush/Wire 0)
- behaviour: JMP entity_facing_dispatch every frame; despawns offscreen
- spawn by parent: spawn_offset see mouth_offsets; velocity x 2.0 px/f along parent facing, no gravity, no terrain (entity_facing_dispatch); shape $8F; contact_damage 2; hp 0
- anims: 0x7B $B3A8 2 x 5 f ids [35, 36] (tiles from stage 0 section 1)

### $51 3-way spread shot

- spawned by $50; routine 0x3B:$A6CD (bank3B.asm:867); anim bank 0x37
- hp 0; contact 2 (table 2); shape 0x8F (contact) contact [11, 15] weapon [5, 5]; spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- behaviour: entity_facing_dispatch + entity_vert_dispatch_raw each frame: straight line, no terrain, no gravity
- spawn by parent: spawn_offset [{"index": "$39", "dx": -8, "dy": 0, "src": "fixed:$F50B/$F5DB+$39"}, {"index": "$3A", "dx": 8, "dy": 0, "src": "fixed:$F50B/$F5DB+$3A"}]; velocity [{"index": 0, "speed": 1.5, "dir_or": "none (straight)"}, {"index": 1, "speed": 1.0586, "dir_or": "$08 up"}, {"index": 2, "speed": 1.0586, "dir_or": "$04 down"}]; shape $8F; contact_damage 2; hp 0
- anims: 0x18 $B170 1 x 9 f ids [65] (tiles from stage 2 section 0)

### $6E turret shot

- spawned by $6D; routine 0x3B:$AE4C (bank3B.asm:1820); anim bank 0x37
- hp 0; contact 2 (table 2); shape 0x8F (contact) contact [11, 15] weapon [5, 5]; spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 255, Skull 255 (Rush/Wire 0)
- behaviour: entity_facing_dispatch each frame
- spawn by parent: spawn_offset [{"index": "$33", "dx": -4, "dy": -8, "src": "fixed:$F50B/$F5DB+$33"}, {"index": "$34", "dx": 4, "dy": -8, "src": "fixed:$F50B/$F5DB+$34"}]; velocity x 2.0 px/f along facing, straight, no terrain; shape $8F; contact_damage 2; hp 0
- anims: 0x18 $B170 1 x 9 f ids [65] (tiles from stage 2 section 7)

### $83 bomb burst

- spawned by $2C; routine 0x3A:$9F85 (bank3A.asm:3539); anim bank 0x37
- hp 0; contact 2 (table 2); shape 0xB7 (contact) contact [32, 36] weapon [26, 26]; spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- behaviour: 3A:9F85: sound $28, then PC $9F94: spawns type $80 debris (shape 0, sub $62) via entity_spawn_offset at offsets $9FDF[var5] = $1C,$1F,$20,$21,$22,$23,$24,$02,$0F; first wave 1 blast (ent_hp=0 makes the counter 0), then 2 per wave every 2 frames; deactivates after the 9th. The $83 itself keeps shape $B7 contact damage 2 until then (about 8 frames).
- spawn by parent: shape $B7; contact_damage 2 (3A:8413+$83); hp 0
- anims: 0x62 $B322 6 x 3 f ids [120, 121, 122, 123, 124, 0] (tiles from stage 1 section 6)

### $98 falling breakable block / bomb

- spawned by $40; routine 0x3B:$A223 (bank3B.asm:289); anim bank 0x37
- hp 1; contact 6 (table 6); shape 0xC0 (contact, shootable) contact [16, 20] weapon [10, 10]; spawn flags None (None); death transform None; drop: standard (explosion type $9D rolls on death, see engine.item_drop)
- damage: B 1, Rain 1, Dive 1, Ring 1, Drill 1, Dust 1, Phar 1, Flash 255, Skull 1 (Rush/Wire 1)
- behaviour: Sub $67: each frame gravity move probe v$0C (falling)/v$0D (rising) (3B:A227). Airborne: nothing else. On landing: sub $6C (burst anim). Sub $6C: when ent_var3 >= 5 (5 frames into the first burst frame) it deactivates and spawns 4 type $41 shards at its position (loop index 3,2,1,0) (3B:A236-A284). Shot down before landing: normal death, no shards.
- spawn by parent: spawn_offset same position; velocity yvel 0.0 then gravity; shape $C0; contact_damage 6; hp 1
- anims: 0x67 $B33E 1 x 9 f ids [244]; 0x6C $B34D 1 x 9 f ids [249] (tiles from stage 2 section 7)

### $9B heavy shot

- spawned by $9A; routine 0x3B:$B29D (bank3B.asm:2311); anim bank 0x0D
- hp None; contact 2 (table 2); shape 0x8E (contact) contact [12, 16] weapon [6, 6]; spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 255 (Rush/Wire 0)
- behaviour: 3B:B29D: entity_facing_dispatch + entity_vert_dispatch_raw every frame; straight line, no terrain, no gravity; despawns off screen by the generic despawn rules
- spawn by parent: spawn_offset $33 (-4,-8) facing left / $34 (+4,-8) facing right; velocity see FIRE (class table $B27D/$B285/$B28D/$B295); shape $8E (contact, NOT shootable, hitbox $0E: contact |dx|<12 |dy|<16); contact_damage 2 (3A:8413+$9B); hp 3 written to ent_enemy_hp (3B:B249) but shape lacks bit6, so weapon hits tink/pass (per the damage engine); anim 0D:AA23 count $81 -> 2 phases dur 4 ids [56,57]
- anims: 0x99 $AA23 2 x 5 f ids [56, 57] (tiles from stage 3 section 4)

### $9D enemy death explosion, which may become a dropped item

- spawned by $engine; routine 0x3B:$BB6C (bank3B.asm:3396); anim bank 0x37
- hp None; contact 0 (table 0); shape None (None); spawn flags None (None); death transform None; drop: see item drops
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- behaviour: Explosion anim sub $19 (37:B173: 5 phases dur 2 ids [120..124], 3 frames each). On anim phase 4 (12 frames in) it rolls a drop once (see _item_drop); no drop -> entity_deactivate. Drop -> becomes a falling pickup (still type $9D) with PC $BBC3.
- anims: 0x19 $B173 5 x 3 f ids [120, 121, 122, 123, 124]; 0x1A $B17A 2 x 7 f ids [162, 163]; 0x1B $B17E 2 x 7 f ids [164, 165]; 0x1C $B182 2 x 7 f ids [166, 167]; 0x1D $B186 2 x 7 f ids [168, 169]; 0x1E $B18A 1 x 9 f ids [170] (tiles from stage 0 section 0)
- source: bank3B.asm:3396-3456; bank3A.asm:494-524

### $A8 straight shot

- spawned by $A7; routine 0x3B:$B58F (bank3B.asm:2670); anim bank 0x0F
- hp 0; contact 2 (table 2); shape 0x8F (contact) contact [11, 15] weapon [5, 5]; spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- behaviour: 3B:B58F: entity_facing_dispatch only; no terrain
- spawn by parent: spawn_offset $65 (-8,+28) facing left / $66 (+8,+28) facing right; velocity xvel 4.00 along the parent's facing; shape $8F; contact_damage 2; hp 0; anim 0F:B593 1 phase id [20]
- anims: 0x08 $B593 1 x 9 f ids [20] (tiles from stage 0 section 2)

### $A9 lobbed bomb

- spawned by $A7; routine 0x3B:$B592 (bank3B.asm:2671); anim bank 0x0F
- hp 0; contact 2 (table 2); shape 0x8F (contact) contact [11, 15] weapon [5, 5]; spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- behaviour: 3B:B592: entity_process_y_vel then entity_facing_dispatch; no terrain collision, never explodes; leaves via the bottom-of-screen despawn
- spawn by parent: spawn_offset $63 (+8,-28) when parent faces left / $64 (-8,-28) when facing right; velocity yvel +4.00 (up), gravity $40/256 per frame; xvel = |dx|/T (T 40 or 50) along the parent's facing; shape $8F (contact, not shootable, hitbox $0F: |dx|<11 |dy|<15); contact_damage 2; hp 0; anim 0F:B7B5 1 phase id [194]
- anims: 0x63 $B7B5 1 x 9 f ids [194] (tiles from stage 0 section 2)

### $B1 turret shot

- spawned by $B0; routine 0x3B:$B61F (bank3B.asm:2754); anim bank 0x0F
- hp 0; contact 2 (table 2); shape 0x8F (contact) contact [11, 15] weapon [5, 5]; spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 255, Skull 255 (Rush/Wire 0)
- behaviour: 3B:B61F: entity_facing_dispatch only, no terrain
- spawn by parent: spawn_offset $39 (-8,0) / $3A (+8,0); velocity xvel 1.80 along the parent's facing; shape $8F; contact_damage 2; hp 0; anim 0F:B593 1 phase id [20] (anim bank $0F)
- anims: 0x08 $B593 1 x 9 f ids [20] (tiles from stage 2 section 5)

### $C8 death transform of $37: debris + spawns bulb $38

- spawned by $37; routine 0x3A:$9EE6 (bank3A.asm:3453); anim bank 0x37
- hp None; contact 0 (table 0); shape None (None); spawn flags None (None); death transform None; drop: none (not killable)
- damage: B 0, Rain 0, Dive 0, Ring 0, Drill 0, Dust 0, Phar 0, Flash 0, Skull 0 (Rush/Wire 0)
- behaviour: 3A:9EE6: deactivates, becomes type $80 sub $62 (debris ids 78-7C then 0 = despawn) and spawns type $38
- spawn by parent: spawn_offset death transform in place ($3A:84E3[$37]=$C8); velocity none; shape -; contact_damage 0; hp -; src bank3A.asm:3453-3482
- anims: 0x62 $B322 6 x 3 f ids [120, 121, 122, 123, 124, 0] (tiles from stage 0 section 0)

## 9. Verification and caveats

- Static reading only (Rev 1 ROM + disassembly); nothing was run in an emulator. Sprite frames were spot-checked by rendering the decoded tiles as text (types $37, $4E, $1C, $A7, $8E look coherent with the section CHR used).
- The disassembly mislabels several helpers: entity_player_collide ($F0F8) called for an enemy is the gravity + floor move (C=1 = landed); shape bit6 means shootable (the comments say invulnerable). All behaviour text here uses the corrected meaning.
- Enemy names are descriptive; the common MM4 names are not in the code (Totem Polen for $4E is likely; the others are guesses).
- CHR state per section assumes every section change and every warp runs the section stream, in path order (main chain, then the warp chain from its source section). Returning through a warp (Bright screen 27 -> section 4) re-runs section 4's stream; the JSON lists each section once with the forward-path state.
- Collision $50 (shutter tiles) handling was not found; quicksand x speed uses the zero-page word $37/$38 whose value during play was not traced. The Toad crush rule is from an early reading and has low confidence.
- Effect children made with entity_init_pos/spawn_offset sometimes do not get their shape written (they keep the previous slot value); harmless because their contact table entry is 0, unverified.
- Type $B8 (boss intro shell) and the Robot Masters are documented by R3 (MM4_BOSSES.md).
