# Mega Man 1 Wily Castle bosses for the MM6-engine crossover

Wily stages 1-4 (MM1 stages 6-9): the Yellow Devil, the Copy Robot, CWU-01P, the six Robot Master refights
and the Wily Machine (two phases). This is the companion to `MM1_BOSSES.md` (the six Robot Masters),
`MM1_WEAPONS.md` and `MM1_FRAMEWORK.md`. The outline follows `../mm4/MM4_ENDGAME_BOSSES.md` and
`../mm3/MM3_ENDGAME_BOSSES.md`.

**Source.** `Mega Man (USA).nes` (SHA-1 2f883815…, the ROM both disassemblies build), read with read-only
scripts. Maps: `mm1-plasticsmoke` (labels used below) and `mm1-lsmmega` (better object names). Neither was
assembled, and nothing was run in an emulator. The MM1 recomp was not built.

**What is not copied.** No ROM bytes, tables or palettes. Tables are cited by CPU address and file offset.
Only scalar constants (speeds, timers, positions, hp) are given. A single damage value is quoted as evidence
where a pick depends on it.

Items marked **[?]** are inferred but not confirmed.

## 0. Conventions and corrections

### Conventions
Same as `MM1_BOSSES.md` "Common boss engine" and `MM1_WEAPONS.md` §0:
- **Addresses** `bank:$addr` with 16 KB banks ($8000-$BFFF). `F:` / `7:` = the fixed bank ($C000-$FFFF).
- **File offsets include the 16-byte header.**
  - Bank n: `0x10 + n*0x4000 + (a − $8000)`.
  - Fixed: `0x1C010 + (a − $C000)`.
  - The mod reads the headerless PRG (`en1_rd`, `mm6_weapons_mm1_tbl`): subtract $10.
- **y velocity:** + = up (`y −= yvel`). Gravity $00.40 per frame. MM6 is + = down.
- **Entities:** 32 slots, stride $20. Slot 0 player, **slot 1 the boss**, 2-15 shots/items, $10-$1F enemies.
  - `ent_flags` bit 1 = contact class, bit 2 = can be shot, bit 5 = no collision (not drawn), bit 6 = facing right.
  - y = $F8 means hidden: the overlap test misses it.
- **Fight sub-state:** `seq_step` $3E. ≥ 5 = fight on; the mode handler gets Y = (seq_step − 5)·2.
  - `game_mode` $AC picks the handler (table 7:$EDAC). Stage = `current_stage` $31.
- **Boss iframes:** `$56` (plasticsmoke `boss_iframes`). Set from F:$C994[mode] on a hit, decremented by the
  renderer when it draws slot 1 (7:fixed_render `draw` path, `DEC boss_iframes`).
- **RNG:** `random_mod` 7:$C5A0 (rng_seed mod n), and `rng_seed & 3` in `boss_leap_common`.
- **Velocity rows:** `load_velocity_row` 7:$F533, 4-byte rows at 7:$F54C (y sub/px, x sub/px). They are cited
  as "row $nn".

### Names and order (from the code)
The ROM holds no names. The mode list in plasticsmoke's `fixed_game_modes.asm` header matches what the code
does. lsmmega's file names (`load_yellow_devil.asm`, `load_copy_robot.asm`, `cwu_01p.asm`,
`load_cwu_01p_wily_machine_1.asm`) agree.

| stage | boss | mode (handler) | boss room (screen) |
|---|---|---|---|
| 6 Wily 1 | **Yellow Devil** | 6 (7:$E6F4) | 39 ($27), a 1-screen room (room 21 of bank 0) |
| 7 Wily 2 | **Copy Robot** | 7 (7:$EA79) | 41 ($29) (room 17 of bank 1) |
| 7 Wily 2 | refights **Cut Man**, **Elec Man** | 0, 4 | screens 28 ($1C), 32 ($20) |
| 8 Wily 3 | **CWU-01P** | 8 (7:$EC4F) | 47 ($2F) (room 14 of bank 2) |
| 9 Wily 4 | refights **Bomb, Fire, Ice, Guts** (in that order) | 2, 3, 1, 5 | screens 29-32 ($1D-$20) |
| 9 Wily 4 | **Wily Machine 1** phase 1 / phase 2 | 9 (7:$EC7C) / $0A (7:$ED45) | 35 ($23) (room 17 of bank 3) |

- **How the rooms were found.** The rooms were walked from the start screen F:$C2EB[stage] and room index
  05:$93A0[stage] through the descriptors at stage bank $8C71+room (width = low 5 bits).
  - The boss room is the first descriptor with its top 3 bits clear (05 `scroll_right`, "boss room entered").
  - The same walk gives the six Robot Master screens of `MM1_BOSSES.md` (Cut 23 … Guts 18), which checks it.
- **Stage banks.** Wily stages reuse stage banks 0-3 (F `stage_bank_switch`: stage − 6). Wily 1 = Cut's bank,
  Wily 2 = Ice's, Wily 3 = Bomb's, Wily 4 = Fire's.
- **Refight screens.** They come from the type $3B trigger (05:$BD98):
  - Wily 2: screen $1C → mode 0, any other screen → mode 4. lsmmega's object list puts the triggers on
    $1C and $20.
  - Wily 3+: the mode is 05:$BDCA[camera screen], which gives modes 2/3/1/5 for screens $1D-$20.
    Only Wily 4's object list has triggers there.

### Labels and docs that are wrong (trust the code)
- **plasticsmoke `machine_attack_ai` 7:$F3FC (type $3A) is CWU-01P's bubble, not the Wily Machine.** The
  related labels are wrong the same way:
  - `machine_spawn_flames` (7:$F4A6) spawns the next bubble.
  - `machine_damage_phase` (7:$F4D8) is the bubble-killed step.
  - The "flame positions / palette shades" tables are the bubble spawn points and colours.
  - lsmmega `cwu_01p.asm` names them correctly. The plasticsmoke mode-8 header ("flame volleys") is wrong
    for the same reason.
- **`load_cwu_01p_wily_machine_1`:** `machine_intro` (7:$F105) is shared. Mode 8 only fills the bar; the
  machine assembly runs only on stage 9.
- **Type $39 "devil transfer dust" (05:$BD83) is the Yellow Devil's invisible body hurt-box.**
  - It is a tall column: half 3×40 (F:$FB38/$FC06+$39), flags $22 (contact, not drawn).
  - Each column lives until the piece counter reaches its mark.
- **Type $13 is the Foot Holder** (lsmmega enum). The stage-6 variant of the $3B trigger turns into two Foot
  Holders, not "barrier pillars". plasticsmoke's type $13 "bobber" is the same object. Its type $2C
  "Foot Holder" is lsmmega's `track_platform` (Guts' lift).
- **`copy_cant_fire` sets seq_step 8 = the cooldown state, not "jump instead".**
- **Type $33 (mimic Rolling Cutter) homes back to the Copy Robot, not to the player.** It swaps the boss's
  position into the player's before `player_dx_and_face` / `aim_velocity_at_player`, and it is caught within
  12 px of the boss.
- **`$0611` in `machine_phase2_handler` is slot $11's y, not its anim.** It pins Wily's pod at y $73.
  `INC $06B1` (phase 1) bumps slot $11's timer.
- **The Wily Machine "scroll lock" does not hold the machine at screen x $AC.**
  - BG scroll = $AC − x(slot $10). The nametable drawing (made at x $AC) therefore moves with the sprite
    parts.
  - The whole BG layer slides, floor included (the floor is uniform). See §3.5.
- **Mode $0A shot pair:** type $49 is an invisible carrier (record $11: anim $FF, flags $20 = no collision)
  aimed at 2.00. Type $48 is the visible ball (contact) that orbits it. lsmmega's names for these two are
  swapped.
- **`$C994` comment "($3F/$1E/$09 frames)":** the Wily modes use 9 (Devil, Machine) and 63 (Copy). The
  Devil's 9 is overridden (§2.1.6).
- **`MM1_WEAPONS.md` §1.1** calls `$56` "boss invulnerability timer". It is also the hit-flash timer, and
  the Yellow Devil handler pins it (§2.1.6).

---

## 1. Castle flow and shared machinery

### 1.1 Stage map and music
- **Order.** Wily stages run 6 → 7 → 8 → 9 with no castle map in between: `stage_clear_tally` (F:$C05A)
  "next stage for Wily stages".
- **Energy.** Weapon energy is refilled only at stage entry (05:$905A, `MM1_WEAPONS.md` 1.2). The Wily 4 hub
  has the Yashichi (item $45, all energies full) at screen $1C, x $B8.
- **Stage music** (05:$9394[stage]): Wily 1/2 $0C, Wily 3/4 $10.
- **Boss music** $0B. It is queued when a descriptor-0 room is entered (05 `scroll_right`), so the Devil,
  Copy, CWU and Wily Machine rooms get it.
  - The refight rooms are not descriptor-0 rooms. The $3B trigger path queues no music, so the refights keep
    the stage music [?].
- **Doors.** The corridor tables 05:$9F02 / $9EF7 hold $FF for stages 6-8, so no boss palette row and no
  scripted door pair. Stage 9 has a second-door screen (34).
- **Walk-in** (05:$9380[stage]): Wily 2 uses demo input $20 (Down) [?]. The other Wily rooms use none.

### 1.2 What follows each boss (`boss_defeated` F:$CA2D)
All paths except CWU first hold 32 frames (`animate_wait_frames`), then burst the death orbs (anim $5F) from
slot 1.

| boss | path after the orbs | next |
|---|---|---|
| Yellow Devil (mode 6 = stage 6) | sounds $FF, $12; `wily1_boss_defeated`: BG row-1 colours 1-3 from 7:$CB00 (this hides the body), hold 255 f | `stage_clear_tally` → Wily 2 |
| Copy Robot (mode 7 = stage 7) | sounds $FF, $12; same path without the palette | tally → Wily 3 |
| CWU-01P (mode 8) | **does not go through `boss_defeated`**. The bar reaches 0 by the −4 steps; `cwu_handler` sees hp 0 and jumps to `stage_clear_tally` | tally → Wily 4 |
| refight (mode ≠ stage) | +10×1000 points; override record F:$C14E[mode] set to 0 ("teleporter cleared"); on Wily 4 the warp item $43 at (8, 176), flags $22; on Wily 2 nothing | warp: `warp_teleport_out` 05:$942F → scroll right to the next screen |
| Wily Machine phase 1 (mode 9) | `machine_phase_transition` 7:$F28E (§3.5.6) | phase 2 |
| Wily Machine phase 2 (mode $0A) | `machine_defeated` (§3.5.8): Wily flees, type $4A | tally with jingle $00 → ending |

### 1.3 Dispatch
- `boss_fight_controller` (7:$DB8C), seq_step 2: modes < 6 → `boss_rm_spawn`. Mode 6 → `devil_intro`
  (7:$F094). Mode 7 → `copy_robot_intro` (7:$EF57). Modes 8/9 → `machine_intro` (7:$F105).
- Each Wily intro is a blocking loop. It renders and waits frames itself, then sets seq_step 5 directly.
- seq_step ≥ 5: handler 7:$EDAC[mode] (mode 6 $EDB8 … $0A $EDC0) with Y = (seq_step − 5)·2.
  - Each handler loads its own state table: Devil 7:$EA69, Copy 7:$EC3B.
  - CWU and the Machine branch on seq_step inline.
- **World freeze** `$06A1`: the Devil handler ignores it but zeroes it on a hit. Copy honours it only in the
  hit-reaction gate. CWU and the Machine ignore it.

### 1.4 Weapon-hit rules (`shot_vs_enemy_collision` F:$C8B2)
1. **Boss check.** Only while seq_step ≥ 5 and `$56` = 0. Slot 1 needs flags bit 2 and y ≠ $F8.
   - Boxes: AABB of per-anim half sizes F:$FAB5 / $FB83 (or per-AI-type F:$FB38 / $FC06 when anim = $FF),
     against the shot's own box.
2. **Damage** = F:$FDEE[mode·8 + `$5F`] (file `0x1FDFE + mode*8 + w`; w: 0 P, 1 C, 2 I, 3 B, 4 F, 5 E, 6 G,
   7 M). Subtracted directly. Exactly 0 or below → `boss_defeated`.
3. **A 0 entry is still a hit.** It starts the iframes, plays sound $1B, and uses up the shot unless the
   shot pierces (shot flags bit 2: Cutter, Ice, Fire wave, Thunder, Super Arm quarters). **No deflect.**
4. **Hit spark** (anim $19, raised by F:$C989[stage]) except on stages 6 and 9. The Devil and the Machine
   flash the palette instead (`hit_flash_palette`).
5. **Iframes** `$56` = F:$C994[mode] (file `0x1C9A4 + mode`): Devil 9 (then pinned, §2.1.6), Copy 63,
   CWU 30 (unused: slot 1 is not the target), Machine 9 / 9.
6. **Enemy check** (slots $10+, alternate parity each frame): flags bit 7 = damage pending.
   - The enemy's `motion_tick` (05:$BE49 → `apply_weapon_damage` 05:$BEC2) subtracts
     F:(05:$BF44 pointer for w)[ai_type], once per continuous overlap (the `$0580,X` guard).
   - This is how **CWU-01P's bubbles** take damage (type $3A). The mod already reads these rows with
     `mm6_weapons_mm1_tbl(id, 0x3A)`.
7. **Ice Slasher's freeze** applies only when seq_step = 0 (05:$A2B1), so it freezes nothing in any of these
   fights. The mod's `mm6_weapons_mm1_freeze` must not fire on a boss or a bubble.
8. **Super Arm** hits through `shotcoll_guts` (05:$A318, slots 5-7) with column 6. Only the CWU room has
   liftable blocks (§2.3.2).

**Contact** (`player_contact_service` 05:$A18B):
- Slot 1 (contact bit, outside player iframes `$55`): always **4**, knockback away from `$43`.
- Any slot $10+ while seq_step ≠ 0: **F:$FEBB[mode]** (file `0x1FECB + mode`), which is 4 for all five
  Wily modes. Per-type contact F:$FE89 applies only outside a fight.
  - So in the castle fights every piece, bubble, shot and body box does 4, whatever its type entry says.
    (Copy's cutter and fire flame have 10 there: unused in the fight.)
- Player after a hit: knockback state 3, 111 iframes.

### 1.5 Invulnerability windows and MM1 quirks
| boss | window after a hit | other times shots fail or pass |
|---|---|---|
| Yellow Devil | **until the eye closes** (`$56` pinned at 5/4; `devil_eye_close` clears it) | eye hidden ($F8) or not yet placed; the body and the pieces have no shootable bit |
| Copy Robot | 63 f | — |
| CWU-01P | per bubble: the `$0580` once-per-overlap guard | between bubbles (126 f after a kill + spawn) |
| Wily Machine 1/2 | 9 f | parts ($10-$15) have flags $02: contact only, shots pass through |
| refights | 63 (Cut, Elec) / 30 | as the stage fights |

**Quirks: which to keep.**
- **0 damage still counts as a hit.** Keep it: it costs the Devil fight an eye opening (Hyper Bomb, Ice,
  Super Arm, Magnet). `mm6_enemies.c` `boss_hits` already does this for the MM1 Robot Masters.
- **Pause trick.** Do **not** keep it.
  - `$56` is decremented in the renderer. The pause loop (05 `pause_start` → `render_only_frame`) keeps
    rendering slot 1, so `$56` runs out while the world is frozen. The refill service does the same.
  - The Devil handler, which pins `$56`, does not run while paused. A piercing shot still inside the eye
    hits again on unpause: the well-known Thunder Beam pause trick on the Yellow Devil.
  - `MM1_WEAPONS.md` §4 already says not to reproduce it. MM6's pause stops the whole world, so a port gets
    this right by default.
- **Thunder Beam / Rolling Cutter multi-hits.** Keep them where the window allows: they are MM1's rules.
  - Thunder Beam is seven piercing pieces in slots 5-11. Each runs the boss check on its own, and each piece
    jumps every 10 frames.
  - With the Machine's 9-frame window, a beam or a returning cutter that is still overlapping hits again.
  - On the Devil the pinned window stops it (one hit per opening). On the Copy Robot the 63-frame window
    stops it.
- **One hit per eye opening** (the Devil). Keep: it is the fight's design.

### 1.6 Generic death
None is shared beyond the 32-frame hold + orbs (§1.2). Each Wily path ends in `stage_clear_tally`. That
routine resets the stack (TXS) and never returns: in C it is a "fight over → tally" state.

---

## 2. Wily 1-3 bosses

### 2.1 Yellow Devil (Wily 1, stage 6, mode 6, screen 39)

#### 2.1.1 Entities
| slot | what | type / anim | flags | box (half) |
|---|---|---|---|---|
| 1 | the eye (the hit target) | anim $7A | $40 while hidden; **$06** when placed (contact + shootable) | 8×4 (F:$FAB5/$FB83+$7A) |
| $10+ | flying pieces | type $38 (05:$BCF4) | $42 (first pass, flying right) / $02 (return, left): contact only | 7×7 |
| $10+ | body hurt columns | type $39 (05:$BD83) | $22 (contact, not drawn) | 3×40, at y 120 |
| $10+ | eye shot | type $2D (motion only) | spawned with sound $15 | 1×1 |

The body itself is **background tiles** in nametable 1 ($2400 area). It has no collision of its own: the
columns ($39) make it hurt.

#### 2.1.2 Room, BG body, nametable writes
- 1-screen room 39. No override records in the room besides the right wall (`wily1_special_blockset`,
  screen $27). No Super Arm blocks.
- **Body layouts.** Two layouts of 19 chunks: the right body (piece targets x 160-224) and the left body
  (x 32-96). Both span y 88-152 (chunk centres, rows of 16 px).
- **Chunk records** 7:$E989, 4 bytes per slot, 38 slots (19 per layout). The slot = piece number·4.
  - A record holds 4 tile ids (a 16×16 cell), or `$FF` + an explicit NT address for a **wide chunk**:
    2 cells, the second from 7:$EA21.
  - Eight records are wide (4 per layout). Two of them (slots $08 and $54) restore background tiles on
    erase (7:$EA61/$EA65 rows) instead of blanking.
- **Piece tables.** 7:$E963 is a packed byte per piece: high nibble = destination x, low nibble = row
  (y = row·16 + 8). 7:$E976 / 7:$E950 (= $E963 ± 19) give the start x for the first and return passes.
- **NT writes** (`devil_queue_write`, the column-mode VRAM buffer, `$AA` = entries this frame):
  - Each launch erases the departing chunk (`devil_chunk_erase` 7:$E8C5, plus the mirrored slot ±$4C).
  - Each landing draws the new one (`devil_chunk_draw` 7:$E873).
  - Several writes can queue in one frame (`$AA` counts them). MM3's MK-II has one buffer and retries
    instead.
  - Address = $2400 + (y & $F0)·4 + (x − 8)/8 (`devil_piece_vram_addr`).

#### 2.1.3 CHR / palette
- **BG.** `devil_intro` uploads bank 3 $B000-$B7FF to CHR $1800 (`chr_upload` 7:$F0BE: 64 chunks of 32 bytes,
  one per frame) = BG tiles $80-$FF (lsmmega `yellow_devil.chr`).
- **Sprites.** Room column record: stage bank 0 $8D40[39] → $8DCD (file 0xDDD). Pages 8-C = 3:$B700, then
  3:$B800 four times [? filler; the piece and eye tiles are on 3:$B700]. SP2/SP3 = record bytes 5-10 (read
  from the address).
- **Palette.** `devil_materialize` writes BG row 1 colours 1-3 from 7:$E744 (`$03D5`). Death overwrites them
  from 7:$CB00 to hide the body.

#### 2.1.4 Intro and AI (states = seq_step; table 7:$EA69)
- **Intro** (7:$F094): wait for the palette effect, then the CHR upload (64 f) and the bar fill
  (`boss_hp_fill`, +1 every 2nd frame, 56 f). Then seq 5, `$0421` = $40, `$3F` = $40.

| seq | state | behaviour |
|---|---|---|
| 5 | `devil_intro_delay` | `$3F` −1 per frame (64 f). Then the palette in, slot 1 on the player's screen, anim $7A, `$44` = 0 → 6 |
| 6 | `devil_transfer` (first pass) | Every 26th frame (`$44` counts to $19 = 25, launch on the next): launch piece `$3F`. **First-pass override:** x = 8, anim frame $31 (skips the erase), row $24 = 4.00 right, so the body assembles on the right from pieces flying in from the left wall. After 19 pieces (`$3F` = $13): `$44` = $40 → 7 |
| 7 / 10 | `devil_eye_appear` | `$44` −1 (64 f the first time, 48 f later). Spot = `random_mod 5`. x = 7:$E81B[2·r] (+1 if seq ≠ 7: the other side), y = 7:$E825[r]. Spots: right x 179-184, left x 67-72, y 85-108. Flags $06, frame 0, face the player → next |
| 8 / 11 | `devil_eye_cycle` | Eye anim frame (hi nibble of `$0441`). Opening until $20. At $20: **fire** type $2D, aimed with `aim_velocity_at_player` at **7.00 px/f** on the dominant axis (`proportional_velocity` 7:$F8C6), `$44` = $3F. Then held at $21 while `$44` counts 63 f, then set to $30 (closing). Frame 0 → `devil_eye_close`: next state, y = $F8, **`$56` = 0** |
| 9 | `devil_transfer_back` | Same cadence, pieces `$3F` = $13-$25 fly left (flags $02, start x from $E950). At `$3F` = $26: `$44` = $30, `$3F` = 0 → 10 |
| 12 | `devil_final_pieces` | Pieces 0-18 again (first-pass tables, no x = 8 override: they leave the left body and fly right). At $13: `$44` = $30, seq = 7 |

- **Loop.** After the first build it runs 7, 8, 9, 10, 11, 12, 7, …: eye on the right, move left, eye on the
  left, move right.
- **Piece** (05:$BCF4), by its anim frame (hi nibble):
  - 0-2: waiting (the chunk is still drawn).
  - **3**: launch (erase the chunk, x speed 4).
  - 3-6: flight, wrapping $64 → $30.
  - Target x reached (by direction): snap to the target, frame $70, zero velocity.
  - Frame $93: draw the chunk. A slot listed in 05:$BD7B (8 slots) also spawns a type $39 column at the
    piece x, y 120 (`$0640` = list index).
  - $94: despawn.
- **Columns** despawn when `$3F` equals 05:$BD90[index]: as the departing pieces take that part of the body
  away [? exact pass alignment].
- **RNG:** only the eye spot (`random_mod 5`).

#### 2.1.5 Children
- **Eye shot** $2D: aimed once at 7.00 px/f (the major axis), straight, no terrain. Contact 4 (fight).
- **Pieces:** contact 4, cannot be shot. **Columns:** contact 4.

#### 2.1.6 HP and the hit rule
- hp 28 (bar fill). Only slot 1 is hit, and only while the eye is placed (flags $06, y ≠ $F8).
- **The hit pin** (`devil_handler` 7:$E6F4): while `$56` ≠ 0:
  - If it is not 4: `hit_flash_palette`, `palette_timer` = 8, `$06A1` = 0.
  - Then `$56` = 5 every frame. The renderer takes it to 4 and the handler puts it back to 5.
  - So after the first hit the eye ignores shots until `devil_eye_close` zeroes `$56`. **One hit per eye
    opening**, whatever the weapon (0-damage hits included).
- Hits needed = ⌈28 / damage⌉ openings.

#### 2.1.7 Damage (mode 6)
- Row F:$FDEE + $30 (file **0x1FE2E**, + w).
- **Best = Thunder Beam:** 4 (file 0x1FE33). The buster entry is lower.
- Hyper Bomb, Ice, Super Arm and Magnet are 0, which still use up the opening.

#### 2.1.8 Death
- `boss_defeated`: 32 f, orbs, sounds $FF/$12.
- `wily1_boss_defeated`: the BG row-1 patch hides the body, hold 255 f (`sequence_tick`), then
  `stage_clear_tally`.

#### 2.1.9 Porting traps
- The body is BG: 19 chunks per side, some 32×16. The writes are frame-exact with the pieces' anim, and the
  erase uses the mirrored slot.
- The first pass is different (pieces from x 8, no erase).
- Contact comes from 8 invisible columns, not from the picture.
- The eye shot is fast (7 px/f).
- The one-hit-per-opening pin.

#### Reuse verdict (Yellow Devil)
**High: base it on `src/mm6_boss3w_devil.c`** (MM3's Yellow Devil MK-II).
- **What carries over:**
  - The body kept as a block mask, redrawn into CIRAM at frame end (MM6 rewrites the nametables itself).
  - Flying pieces at 4 px/f that write their block on landing, an eye with a shot, a body-contact child,
    death by blacking a BG row.
- **What changes:**
  - **Masks:** MM1 has 2×19 chunk slots (wide chunks write 2 cells), not 2×24 blocks. There is no column
    phase ($E2) and no per-frame "busy" retry.
  - **Timing:** a fixed 26-frame cadence (MM3 has a time table), and the special first pass.
  - **Eye:** 5 random spots per side (`random_mod 5`); the shot is aimed at 7.00 (MM3: 8-way 4.00).
  - **Hit rule:** one hit per opening (MM3: hit in state 2, no window).
  - **Body contact:** the 8 timed columns.
  - **Tables:** read through `en1_rd` (bank 7 + bank 5).
- A new `mm6_boss1w_devil.c` on an MM1 castle base (§5.1), sharing the mask/CIRAM drawing with the MM3 file
  if it is factored out.

### 2.2 Copy Robot (Wily 2, stage 7, mode 7, screen 41)

#### 2.2.1 Entities
- **Slot 1:** the copy. It is spawned by `boss_rm_spawn` from inside the intro:
  - anim 7:$ED91[7] = 0 (the player's stand anim), x 7:$ED9A[7] = 176, y 7:$EDA3[7] = 180.
  - flags $17 (tiles, contact, shootable, gravity), row $C4.
- **It uses the player's own anims:** 0 stand, 6 walk, 9 jump, $6E / $6F shoot poses (Cutter, Bomb),
  1 stand-shoot, $12 flinch. `boss_fire_pose` briefly writes Elec Man's $49 (overwritten at once). The box is
  8×12 for all of them.
- **Shots** in slots $10+ (and $16+ for record spawns). See §2.2.5.

#### 2.2.2 Room
- 1-screen room 41, no override records (`wily2_special_blockset` has only the two refight walls on $1C/$20).
- **Sprite CHR:** column record bank 1 $8D40[41] → $8DB7 (file 0x4DC7). Pages 8-C = 3:$9800, 2:$9100,
  2:$9200, 2:$9000, 2:$9400.
  - These are **the weapon art pages** (`MM1_WEAPONS.md` 1.5: Cutter/Ice/Magnet $91, Bomb $92, Fire $90,
    Thunder $94). The room preloads every weapon the copy can mimic.
- **Palette:** `copy_robot_intro` writes SP3 colours 1-3 from 7:$F069 (`$03ED`). Which palette the copy's
  sprites use (the player's SP0, whose suit colour follows `$5F`, or SP3) was not traced [?].

#### 2.2.3 Intro (7:$EF57, blocking)
1. Wait for the player to land (anim 0) and the palette effects.
2. Walk the player right 1 px/f to x $50.
3. Hold 128 f.
4. Two silhouettes (anim $79, slots $10/$11) at x $50 / $B0 descend from y 8 at 1 px/f to y $98. Hold 48 f.
5. Two risers (anim $77, slots $12/$13) at y $B0. 128 f of BG palette cycling (`bg_palette_cycle` 7:$F3BD
   via 7:$F06C).
6. `boss_rm_spawn`, 128 f more, hide the risers, bar fill.
7. The silhouettes rise back to y 8. Clear slots 2-$1F, SP3 patch, hold 16 f, flush input, seq 5.

#### 2.2.4 AI (states 7:$EC3B; it is Elec Man's engine)
- **Hit reaction.** While `$56` ≥ $1F (the first 33 frames of 63), unless `$06A1` is set, Y is forced to $12
  = `copy_hit_react`: `boss_anim_hop` with anim $12 (turn away, hop 1.40 up at 1.20, seq 5).

| seq | state | behaviour |
|---|---|---|
| 5 | `copy_walk` | `boss_set_anim_fresh` anim 6, which falls into **Elec Man's** guard-walk (7:$E434 code): walk toward 7:$E550[`$43` & 3]. Within 3 px → 6. A wall, or the **player's new B press** → 9. Then the x speed is overwritten to 1.60 |
| 6 | `copy_stop_shoot` | weapon ready? → `boss_halt_fire` + stand pose ($6E for Cutter/Bomb, else 1) → 7. Not ready → **8** |
| 7 | `copy_fire` | `copy_fire_mimic`: success → `$3F` = 8; failure → 0. → 8 |
| 8 | `copy_cooldown` | `boss_walk_tick`. `$3F` = 0 → `boss_pattern_step` (next of 4 positions, seq 5) |
| 9 | `copy_jump` | `boss_leap_common` anim 9: 4.00 up, x 1.E0 toward the player; **`rng_seed & 3` = 0 → away** → 10 |
| 10 | `copy_airborne` | `boss_air_counter`: landed → 5; the player's new B press → 11 |
| 11 | `copy_air_shot` | ready? → fire pose (jump-shot $6F for Cutter/Bomb, else 9; x stops if it lands) → 12. Not ready → 13 |
| 12 | `copy_air_fire` | as 7 |
| 13 | `copy_air_land` | `boss_walk_tick`; on landing halt, `$3F` countdown → 5 |

#### 2.2.5 The mimic (`copy_weapon_ready` / `copy_fire_mimic`, table 7:$EC2B by `$5F`)
- **Ammo gate.** It needs the **player's energy** for the selected weapon (`player_hp,X` with X = `$5F`; for
  the buster X = 0 reads the player's HP). It **never spends it**. Super Arm (6) and Magnet (7): never ready.
- **One at a time.** Cutter and Bomb fire only when no live shot of type $33 / $35 exists
  (`find_entity_by_type` 7:$F516).

| `$5F` | mimic | details |
|---|---|---|
| 0 buster | record $0D (anim $1A, the buster pellet) | x 4.00, dx 16 |
| 1 Cutter | type $33 (05:$BC01), row $78 (2.00 up, 2.00 x) | rises 42 ticks (y vel −$1A sub per tick), then **homes back to the copy** at 2.80 +0.08/tick with a decaying kick; caught within 12 px |
| 2 Ice | type $34 (motion only), row $24 | 4.00 straight |
| 3 Bomb | type $35 (05:$BCA5), row $7C (3.00 up, 1.50 x) | flags facing + $11; fuse $90 (anim ctrl); bounces (y speed from the decaying `$49` = 3, x halves); at fuse end the 12-way ring burst (`ring_burst_12way`) |
| 4 Fire | type $36 (row $24, 4.00) + type $37 (05:$BCC8) | the shield orbits the copy for $20 ticks with the player's Fire Storm ring offsets 05:$A4FA/$A502/$A50A |
| 5 Thunder | records 7-$0B (anims $4C-$50, x 1.50) **plus records $0E/$0F** (anims $77/$78, 6.00 up / down, x 0) | the Elec Man zigzag pieces plus two vertical beams: the player's three-way shape. Mode 7 only |
| 6, 7 | none | carry set → state 8 / 13 |

- Contact: the copy 4. All its shots 4 (the fight rule, §1.4).

#### 2.2.6 HP, damage, death
- hp 28, iframes 63. Hit flash: the renderer's frame-record $1A blink (stage ≠ 5).
- **Row** F:$FDEE + $38 (file **0x1FE36**, + w). **Best = Hyper Bomb / Fire Storm / Thunder Beam**, all equal:
  e.g. Hyper Bomb 2 (file 0x1FE39). Buster below. Ice, Super Arm and Magnet empty.
- Death: orbs, sounds $FF/$12, hold 255 f, tally.

#### 2.2.7 Crossover weapons and the copy
MM1's rule is "fire what Mega Man has selected, if he has energy for it". The crossover has ~50 weapons.
Proposal (for the user):
1. **The gate stays faithful.** It reads the energy of the selected crossover weapon (the mod's own energy for
   that weapon) and never spends it. No energy (or a weapon with no energy bar) → "not ready", as MM1's
   Super Arm.
2. **The six MM1 weapons** (43-48) and **any buster** (MM6's, MM2-MM5's plain shot; a charge shot as the plain
   pellet [?]) use MM1's mimic exactly. Super Arm (44) and Magnet Beam (49): not ready.
3. **User decision (2026-12-12): Copy Robot copies every weapon.** Whatever the player has selected, from any
   game, the Copy Robot fires that weapon itself (its own behaviour and art), as MM1's copy does with MM1's six.
   This needs the crossover weapons to run with a hostile owner (the Copy Robot) — design it once, generically,
   in the weapon framework (`mm6_weapons.c` and the `mm6_wpn*` files), not per weapon in the boss file.
   Weapons with no projectile (Time Stopper, Flash Stopper, Gravity Hold, Top Spin, Charge Kick, shields,
   Rush, items, Wire, Balloon, Beat, Super Arrow…) copy their effect where that makes sense against the player
   (e.g. a shield around the Copy Robot, a Charge Kick slide); where no sensible copy exists, behave as MM1's
   Super Arm (walk and jump only) — list each such case in HANDOFF.
4. The plain buster (any game's) uses MM1's buster mimic exactly.
5. The mimic shots do 4 on contact (MM1's in-fight rule), whatever is mapped.

#### Reuse verdict (Copy Robot)
**High: base it on `src/mm6_boss1_elec.c`.**
- The copy is literally Elec Man's state engine: the guard walk to 7:$E550, the B-press counter leap,
  `boss_air_counter`, `boss_pattern_step`. Its "fire" states call the mimic dispatcher instead of the ring.
- New `mm6_boss1w_copy.c` on `mm6_boss1_kit.h` / `mm6_boss1_shots.h`.
- **Mimic shots:**
  - Thunder: from Elec's file (records 7-$0B) plus records $0E/$0F.
  - Cutter: Cut Man's returning cutter in `mm6_boss1_cut.c` (a different curve: use the $33 code above).
  - Bomb: the 12-way burst as the player's Hyper Bomb (`mm6_wpn1_bomb.c`).
  - Ice and Fire: small new entities.
- **Looks:** the player-look-alike frames come from MM1's player anims (MM1 PRG, CHR-RAM tiles), as
  `mm6_boss3w_holograph.c` does with MM3's look-alikes.
- The intro (silhouettes, player walk) is new, blocking-free C.

### 2.3 CWU-01P (Wily 3, stage 8, mode 8, screen 47)

#### 2.3.1 Entities
- **Slot 1 is not used.** `machine_intro` for mode 8 only fills the bar. The boss row (file 0x1FE3E) is all
  empty: shots that somehow hit slot 1 would do nothing.
  - What slot 1 holds in this room was not traced [?]. A port should keep it absent.
- **Bubbles:** type $3A (`machine_attack_ai` 7:$F3FC = lsmmega `_enemies_cwu_01p`), one at a time, in slots
  $10+.
  - hp **20** (the `init_entity_slot` default, 7:$F67B). Box 30×30 half (F:$FB38/$FC06+$3A).
  - Flags $06 (contact + shootable), timer $DE.
- **Bubble shots:** spawned as type 0 with anim $7C (box 3×4), aimed at 2.00.

#### 2.3.2 Room
- 1-screen room 47 (preceded by the 19-screen room 28-46).
- **Override records on screen $2F** (`wily3_special_blockset`): a left wall and **4 liftable blocks** (type 2
  = Super Arm / Thunder Beam blocks) at x $60-$C0, y $80-$C0. **Super Arm is usable here.**
- Wily 3 objects: type $30 on screen $2E ("palette change", lsmmega) [?]; type $2F on $1D ("enable flood" /
  "wall breaker") [?]. These are stage gimmicks.
- **Sprite CHR:** column record bank 2 $8D40[47] → $8DB7 (file 0x8DC7). Pages 8-C = 2:$9200, 2:$9A00,
  2:$9B00, 2:$9D00, 2:$B600 (lsmmega `cwu_01p_*.chr` live in bank 2). SP2/SP3 = record bytes 5-10.
- **Per-bubble colour:** on each kill SP2 colour 2 (`$03EA`) = 7:$F50F[kills] (6 entries at $F510-$F515).

#### 2.3.3 Intro and the controller (`cwu_handler` 7:$EC4F)
- Intro: bar fill (56 f), `$44` = $3F, seq 5.

| seq | behaviour |
|---|---|
| 5 | `$44` −1 (63 f), then seq 6 and the first bubble (`machine_spawn_flames` 7:$F4A6) |
| 6 | a bubble is alive: nothing |
| 7 | after a kill: hp = 0 → `stage_clear_tally`. Else `$3F` −1 (126 f), then spawn the next bubble (no slot → retry next frame), seq 6 |

- **Spawn:** `random_mod 3` → point 7:$F50A/$F50D[r]: (128, 16) top, (16, 112) left, (240, 112) right.
  - Top: starts moving down. Left: starts moving right. Right: starts moving left.
  - The bubble's own timer is set to $DE.

#### 2.3.4 Bubble AI (7:$F3FC)
- **Path.** A clockwise rectangle around x $30-$D0, y $40-$A0, by velocity rows:
  - Moving up and y < $40 → flags right, horizontal row (rightwards).
  - Moving right and x ≥ $D0 → down row.
  - Moving down and y ≥ $A0 → flags left, horizontal row (leftwards).
  - Moving left and x < $30 → up row.
- **Speed by kills** (`$44`, 0-6): rows 7:$F4F5 / $F4FC / $F503[`$44`] give 1.28, 1.28, 1.60, 1.60, 2.40, 3.20,
  4.00 px/f.
- **Shots.** The timer counts down from $DE. At timer $40, $20 and $00 it fires a shot aimed at the player at
  2.00 (3 shots), then reloads $DE: a 3-shot burst every ~223 frames.
  - Skipped while its freeze timer is set; Ice cannot set it in the fight.
- **Death.** Generic enemy death turns it into type $1B (explosion). The bubble's own code sees type $1B
  (lsmmega `_check_cwu_01p_killed`) and runs `machine_damage_phase` 7:$F4D8:
  - `$44` +1, seq +1 (→ 7), SP2 colour, `$3F` = $7E.
  - **boss hp −4** (no clamp: 7 × 4 = 28).
- **RNG:** only the spawn point.

#### 2.3.5 HP and damage
- **Bar:** 28 = 7 bubbles × 4. Weapons never touch the bar directly.
- **Bubble row** = MM1's enemy tables for ai_type $3A: F:(05:$BF44 pointer for w) + $3A. For w = 0 that is
  F:$FC51 + $3A = file 0x1FC9B; generally `0x1C010 + (ptr_w − $C000) + $3A`.
  - Read at run time with `mm6_weapons_mm1_tbl(id, 0x3A)` (already in `mm6_weapons.c`).
- **Best = Super Arm: 20, a one-hit kill** (file 0x1FDFD). Hyper Bomb is next. The buster is the floor; Ice
  is empty. The Magnet Beam has no collision.
- Once-per-overlap guard: a piercing shot hits a bubble once per pass.

#### 2.3.6 Death
The last kill → hp 0 → `stage_clear_tally` from `cwu_handler`. There are no orbs (the bubble's own
explosion only).

#### Reuse verdict (CWU-01P)
**Medium. Model the controller on `src/mm6_boss2w_boobeam.c`** (MM2's Boobeam Trap: an invisible
controller, the bar drained by parts dying, −6 per turret).
- **Controller:** spawn timer, 3 spawn points, kill count, −4 per bubble.
- **Bubble:** an MM1 enemy kind (the `mm6_enemies1_*` framework). Damage comes from the type-$3A row
  (`mm6_weapons_mm1_damage(0x3A, shot)`), which the framework already supports for MM1 enemies.
- **New:** the 60×60 sprite (CHR from the room pages), the rectangle path, the 3-shot burst, per-kill speed
  and colour.
- **Room:** the 4 liftable blocks (override type 2) through `mm6_crossover1.c`'s Guts-block support, so Super
  Arm (and Thunder Beam's block break) work.

---

## 3. Wily 4: refights and the Wily Machine

### 3.1 Wily 2 refights (Cut Man, Elec Man)
- **In-stage, not a hub.** A type $3B trigger at (128, 128) on screen $1C (Cut) / $20 (Elec) sets
  `game_mode` and seq_step 2, then is consumed (05:$BD98).
- `boss_rm_spawn` runs as in the stage fight. **On stage 7 a refight boss is put at x $40 and faces right**
  (`boss_rematch_check`).
- Each room has an override record (type 1, x $20-$40, y $C0-$E0: `cutman_ / elecman_refighting_…_pointer`).
  The win clears it through F:$C14E[mode] [? it opens the way on].
- No warp item on Wily 2.
- **Room CHR:** column records give Cut Man's pages on screen 28 and Elec Man's on screen 32 (record 66 / 77,
  the same pages as the stage rooms).

### 3.2 Wily 4 refights (Bomb → Fire → Ice → Guts)
- **Hub** screen $1C (room 11, screens 22-28): 1UP (104, 152), Yashichi (184, 152), and the invisible
  teleporter trigger (item $43, `$26` = 1, `$B0` = 1) at (216, 48).
- Touching the trigger → `warp_teleport_out` 05:$942F: the beam-up anim, then `scroll_right` into the next
  screen. The player reappears at (16, 180) because `$B0` is set.
- **Rooms** $1D-$20 (rooms 12-15, one screen each), each with a $3B trigger at (128, 128): modes 2, 3, 1, 5.
  The rooms' own override record is type 1 at x 0-$10, y $A0-$C0.
- **After each win:** the warp item $43 appears at (8, 176) → the same warp → the next room. After Guts:
  rooms 16 (33-34) → 35, the Wily Machine.
  - So in MM1 the four refights are a **fixed sequence**, not a choice.
- **Differences from the stage fights:**
  - +10×1000 points, no orb, no weapon.
  - Music unchanged [?].
  - The boss iframes, rows and AIs are the same (mode = the RM's stage).

#### Reuse verdict (refights)
**High: the six `src/mm6_boss1_<stage>.c` files as they are.**
- **New:** the trigger (spawn by screen, Wily 2's x $40 mirror), the rematch death path (no weapon get; warp
  item → next room), and the Wily 4 sequence.
- The MM3/MM4 hub code (`mm6_boss4w.c` refight pads, MM3's capsules) does more than needed. MM1 needs only
  "beam out → next screen".
- **Rows:** the refights keep their `WEAKNESS_CHART.md` "MM1 Robot Masters" rows.

### 3.3 Wily Machine 1: entities and slots
| slot | role | anim | box (half) | flags |
|---|---|---|---|---|
| 1 | **phase-1 target** (x $84, y $87 at spawn) | $7E | 10×10 | $06 |
| 1 | **phase-2 target** (cockpit, x + 4, y − 16) | $85 | 8×8 | $06 (rewritten every frame) |
| $10 | tread / lead part (its x drives the scroll) | $74 | 24×1 | $02 |
| $11 | tread in the intro; hidden (y pinned $F8) in phase 1; **Wily's pod** in phase 2 (anim $83, y $73) | $75 / $83 | 24×1 / 8×8 | $02 |
| $12-$15 | machine parts | $80, $81, $82, $7F | 11×49, 1×1, 4×12, 4×12 | $02 |

- Parts' y are pinned every frame from 7:$ED3F (slots $10-$15).
- The parts are contact only (4): shots pass through them.

### 3.4 Wily Machine 1: intro (7:$F105, stage 9 only)
1. CHR: bank 3 $B800 → CHR $1900 (56 chunks = BG tiles $90-$FF) and bank 2 $BB00 → CHR $1200 (16 chunks = BG
   tiles $20-$3F). One chunk per frame.
2. BG palettes black.
3. **12 VRAM strings** from bank 5 $8EA1 (one per frame): the machine picture in the nametable.
4. Treads: slots $10/$11 (anims $74/$75, x 8, y from 7:$F260), row $94 (1.60 right). The entity pass runs
   until slot $10 reaches x $AB, then both are pinned at x $AC and stopped.
5. Parts $12-$15 from 7:$F282 (anims) / $F286 (x) / $F28A (y), flags $02.
6. **Flash sequence** 128 f: every 32 f a BG palette row from 7:$F262 (indexed by frame/4). At frame $60
   Wily appears: slot 1, anim $7E, (x $84, y $87), hp 0, flags $06.
7. Hide slot $11, then `machine_fight_start`: bar fill, `$44` = $3F, seq 5.

- **Room CHR (sprites):** column record bank 3 $8D40[35] → $8DE3 (file 0xCDF3). Pages 8-C = 2:$BA00, 2:$BB00,
  2:$BC00, 3:$BE00, 3:$BF00.

### 3.5 Wily Machine 1: the fight
#### 3.5.1 Drive (`machine_drive` 7:$ECB8, both phases)
- **Velocity by seq_step** from 7:$ED34/$ED36/$ED38: seq 5 = −0.32 px/f (sub/px/screen 24-bit), seq 6 =
  +0.32 px/f.
- Moves slot 1 and slots $10-$15 together and pins the parts' y.
- **Bounce:** seq 5 (left) → 6 when slot $10's x < $6C. Seq 6 → 5 when x ≥ $EC. That is 128 px, ~400 f a
  leg.
- **Scroll:** `scroll_override_x` = $AC − x($10) (page = camera screen − borrow), override on. The BG picture
  (drawn at NT x ≈ $AC) moves with the sprite parts.
- **Hit flash:** when `$56` = 4 (5 frames after the hit), `hit_flash_palette`, palette timer 8.

#### 3.5.2 Phase 1 (`machine_phase1_handler` 7:$EC7C)
- `INC $06B1`, drive.
- Every 32 f (`$44`, first after 63): a **lobbed shell**, record $10 (anim $86, flags $12 = gravity + contact,
  y 4.89 up, dy −8, dx 8), spawned from slot $16 up.
  - x speed = (|Δx| − 8) / 51 px/f (`divide_16`): sized to land near the player.
- No RNG.

#### 3.5.3 Phase 1 HP and damage
- hp 28, iframes 9. Target slot 1 (anim $7E, 20×20, at y 135).
- **Row** F:$FDEE + $48 (file **0x1FE46**, + w). **Best = Fire Storm: 4** (file 0x1FE4A). Every other weapon
  sits at the buster's level; Magnet empty.
- 9-frame window: piercing Thunder / Cutter can hit twice (§1.5).

#### 3.5.4 Reach (both phases; floor assumed at y 192 as in the RM rooms [?])
- The player stands at y ≈ 180. Jump 4.DF ≈ 47 px, so the peak is y ≈ 131. The buster flies at the
  player's y.
- **Phase 1** target y 125-145: hit by any straight shot from a jump.
- **Phase 2** cockpit at y ≈ 119 (box 111-127): a buster shot overlaps it **only at the very top of a
  jump** (1-2 px). Thunder Beam's up beam reaches it easily. Picks for phase 2 must aim up, home, or
  cover the screen (§6.1).

#### 3.5.5 Children
- **Phase-1 shell** (record $10): contact 4.
- **Phase-2 pair** (`machine_phase2_handler` 7:$ED45), every 126 f (`$44`, first after 128):
  - Carrier type $49: record $11, invisible, no collision, aimed at 2.00 from the cockpit.
  - Orbiter type $48 (05:$BDEB): its hp field = the carrier's slot. It circles the carrier on the Fire Storm
    ring offsets (05:$A4FA/$A502/$A50A, 8 steps, one per 4 ticks). Contact 4.

#### 3.5.6 Phase change (`machine_phase_transition` 7:$F28E)
- After the 32-frame hold and the orbs: the bar refills to 28.
- 7 VRAM strings from 7:$F348 (the broken machine), one per frame. Each frame also spawns a debris entity
  (anim $84, flags $50) at the boss + offsets 7:$F383/$F38A with a row from 7:$F391.
- BG row-1 colours 1-3 from 7:$F398.
- `game_mode` = $0A.
- Cockpit: slot 1 = anim $85 at x + 4, y − 16. Pod: slot $11 = anim $83 at x + $20, y − 20 (then pinned
  at $73).
- `$44` = $80, seq 5, **stack reset and re-entry to the bank-5 main loop** (05:$915E).

#### 3.5.7 Phase 2 HP and damage
- hp 28, iframes 9. Target slot 1 (anim $85, 16×16).
- **Row** F:$FDEE + $50 (file **0x1FE4E**, + w): **flat**. Every weapon that hurts does the buster's 1
  (file 0x1FE4E). Ice and Magnet are empty.
- In practice the fast piercing weapons (Thunder, Cutter) win through the 9-frame window.

#### 3.5.8 Death (`machine_defeated`, F)
1. 12-way ring burst from slot $10 (`bank5_ring_burst_12way`). Hide slots 1, $10, $12-$15.
2. BG palette black except two entries. CHR uploads (bank 2 $B900 → $0900, $B200 → $0A00, 8 chunks each:
   Wily's sprites).
3. Hold 128 f.
4. Slot $11 = type $4A (fleeing Wily, 05:$BE26): flags $11, y speed 2. Demo input on.
   - He runs to the wall and kneels; at frame $B0 he hands over to the tally (jingle $00, "everything
     hidden") → ending.

#### Reuse verdict (Wily Machine 1)
**Medium-high: base it on `src/mm6_boss2w_machine.c`** (MM2's Wily Machine 2).
- **What carries over:** the MM2 file already draws a machine into the split-layer canvas and scrolls a band
  by the machine's offset. It also has a two-form NT patch and a hidden body box.
- **MM1 inputs:**
  - BG CHR: 2 uploads.
  - The picture: 12 strings at 5:$8EA1, and the damage strings at 7:$F348.
  - The 128-frame palette flash rows 7:$F262.
- **Motion:** the whole-BG scroll = machine x − $AC (one band; MM1 scrolls the floor too, but it is uniform).
- **Parts:** sprites at pinned y, with contact boxes.
- **Phase 2:** the carrier + orbiter pair. The orbit reuses MM1 Fire Storm's ring (`mm6_wpn1_fire.c`).
- **Ending:** Wily's flight is new; the rest is the MM1 tally + ending.
- `mm6_boss4w_wm4.c` (two phases, refill between) is the second reference.

---

## 4. Mid-bosses and other entities of these stages
- **No mid-bosses.** None of the four Wily stages has a mid-boss.
- **Big enemies and gimmicks in the object lists** (lsmmega `wily{1-4}_objects_set.asm`):
  - **Wily 1:** Big Eye ×3 (screens $19, $1A, $1C; type $09, already in `MM1_ENEMIES_*`), flame pillars, Kamadoma,
    Killer Bomb, Foot Holders on $24, and the $3B trigger on $23 that becomes two more Foot Holders (§0).
  - **Wily 2:** Bunby Heli swarms, Screw Bombers, Bombombomb, Suzy, Blasters, two refight triggers.
  - **Wily 3:** Suzy, Screw Bombers, Pepe, Killer Bomb, the $2F / $30 stage scripts, the `spawn_tiles` record.
  - **Wily 4:** Watchers, the Guts-style track platform ($2C), Screw Bombers, the hub items, the 4 refight
    triggers.
- None needs a weakness row: they use the generic MM1 enemy rules.

---

## 5. Porting notes

### 5.1 An MM1 castle base (what to write once)
- **Bar.** Slot 8 + bar, the input lock and the end of the fight: reuse `mm6_boss3w.c` / `mm6_boss2w.c`
  (`b3w_to_slot8`, `b3w_start_bar`, `b3w_lock_input`, `b3w_end_fight`).
  - MM1 fill rate: +1 every 2nd frame (56 f), sound $18 every 8 f.
- **Damage.** A `b1w_hits` on top of `mm6_enemies.c` `boss_hits`' MM1 arm, with:
  - Rows read at run time: F:$FDEE + mode·8 + MM1 id (`mm6_weapons_mm1_index`). Do not use generated
    `dmg1` arrays for the castle rows.
  - A 0 entry still a hit. Iframes F:$C994[mode]. The Devil's pin.
  - No spark on stages 6 and 9; a palette flash for the Devil and the Machine.
  - Themed picks from a new `k_mm1x` in `mm6_weak.c` (§6.1), with `b3w_shot_dmg`'s clamp (above the
    buster entry, below the best MM1 entry).
- **Contact.** 4 for everything in a fight (§1.4).
- **Endings.** The tally exit for Wily 1-3; the ending for phase 2.

### 5.2 BG-drawn and multi-part bosses
| boss | body | split / scroll | NT writes | parts |
|---|---|---|---|---|
| Yellow Devil | **BG** (NT 1) | none | 2×19 chunk slots, erase + draw per piece | eye slot 1, pieces, 8 hurt columns |
| Copy Robot | sprites (player anims) | none | — | one slot + mimic shots |
| CWU-01P | sprites (60×60 bubble) | none | — | invisible controller, 1 bubble at a time |
| Wily Machine 1 | **BG** | whole-BG X scroll = machine x − $AC | 12 strings (build), 7 strings (break) | target slot 1, 6 sprite parts, pod |
| refights | sprites | none | — | as the stage fights |

### 5.3 Hardest to port (in order)
1. **Yellow Devil:** frame-exact BG chunk transfer with wide chunks and two mirrored layouts, timed hurt
   columns, the one-hit pin. Eased a lot by `mm6_boss3w_devil.c`.
2. **Wily Machine 1:** BG picture + whole-layer scroll, intro assembly and flash, phase change with NT
   strings and debris, the orbiting shot pair, the flight/ending scene.
3. **Copy Robot:** easy AI (Elec's), but the crossover mimic table and the look-alike sprites are design work.
4. **CWU-01P:** a simple controller + one enemy kind; the room needs its 4 Super Arm blocks.

Easy: the refights (existing files + trigger/warp).

### 5.4 Other traps
- **Small, high targets:** the Devil's eye (16×8 at y 85-108, about 60-80 px above a standing player) and
  the phase-2 cockpit (16×16 at y ≈ 119). Picks must reach (§6.1).
- **0-damage hits waste a Devil opening.**
- **The Ice Slasher freeze** must stay off in all these fights.
- **Contact is 4** for every piece, bubble, shot and part.
- **The stack-reset exits** (`boss_defeated`, `machine_phase_transition`, `stage_clear_tally`) become
  explicit state changes in C.
- **Music:** $0B boss, $0C / $10 stages, $04 victory jingle, $00 for the final tally (`MM1_MUSIC.md`).

### 5.5 Not traced
- what the bodies look like (no CHR rendered)
- the piece and eye anim rates (bank 6 anim directory)
- the exact pass alignment of the Devil's hurt-column marks
- slot 1's state in the CWU room
- the copy's palette
- refight music
- the Wily Machine room's floor y (assumed 192)
- the ending after type $4A

---

## 6. Damage-row offsets and weaknesses

**How to read a value at run time.**
- **Bosses:** `F:$FDEE + mode*8 + w`, file `0x1FDFE + mode*8 + w`, headerless `0x1FDEE + mode*8 + w`.
  - w = MM1 weapon id (`mm6_weapons_mm1_index()`: 0 P, 1 C, 2 I, 3 B, 4 F, 5 E, 6 G, 7 M).
- **CWU bubbles:** `mm6_weapons_mm1_tbl(id, 0x3A)` (headerless `0x1FC51 + 0x3B*id + 0x3A`).
- **Iframes:** file `0x1C9A4 + mode`. **In-fight contact:** file `0x1FECB + mode`.

| boss / part | mode / type | w = 0 file offset | best MM1 (evidence) | notes |
|---|---|---|---|---|
| Yellow Devil eye | mode 6 | 0x1FE2E | Thunder Beam (4 @ 0x1FE33) | one hit per eye opening; 0-damage weapons waste it |
| Copy Robot | mode 7 | 0x1FE36 | Hyper Bomb / Fire Storm / Thunder Beam (2 @ 0x1FE39) | iframes 63 |
| CWU-01P (boss row) | mode 8 | 0x1FE3E | — (row empty: not a target) | |
| CWU-01P bubble | type $3A | 0x1FC9B (buster) | Super Arm (20 @ 0x1FDFD: one hit) | hp 20; bar −4 per bubble |
| Wily Machine phase 1 | mode 9 | 0x1FE46 | Fire Storm (4 @ 0x1FE4A) | iframes 9 |
| Wily Machine phase 2 | mode $0A | 0x1FE4E | none: flat (1 @ 0x1FE4E) | iframes 9; Ice/Magnet empty |
| refights | modes 0-5 | `MM1_BOSSES.md` | unchanged | |

### 6.1 Chart rows ("MM1 Wily Castle", same rule as "MM4 Endgame" / "MM3 Endgame"; approved by the user 2026-12-12, with 2 damage for the Wily Machine phase-2 picks; Copy Robot copies EVERY weapon (user, 2026-12-12): it fires the actual weapon the player has selected, from any game, not the nearest MM1 copy shot; pause trick dropped)
**The rule** (`WEAKNESS_CHART.md` "MM4 Endgame"):
- **Bold** = the boss's best MM1 weapon(s) in MM1's own row (read at run time). Every MM1 weapon keeps MM1's
  damage, zeros included.
- The other five are themed picks. Their damage is kept above the target's buster entry and below its best
  MM1 entry (`b3w_shot_dmg`'s clamp).
- Other weapons do the buster's damage (Time Stopper / Plant Barrier / Centaur Flash nothing unless picked).
- No Time Stopper / Flash Stopper picks.
- Super Arm only where the room has blocks (CWU only).
- Every pick must reach the weak point.

Weapon k (`mm6_weak.c`): MM1 43 Cutter, 44 Arm, 45 Ice, 46 Bomb, 47 Fire, 48 Thunder; MM2 1-8; MM3 9-16;
MM4 23-30; MM5 33-40; MM6 weapon ids 5-C.

| Boss | MM1 | MM2 | MM3 | MM4 | MM5 | MM6 | themed dmg | reach / theme |
|---|---|---|---|---|---|---|---|---|
| Yellow Devil (blocks; eye high, one hit per opening) | **Thunder Beam** | Crash Bomber | Hard Knuckle | Dust Crusher | Power Stone | Knight Crusher | 3 (buster 2, best 4) | block-breakers, as Yellow Devil MK-II's row (Hard Knuckle is MK-II's own weakness). Reach a 16×8 eye 60-80 px up: Crash, Dust from a jump; Knuckle steered; Knight aimed up; Power Stone's spiral when standing close [?] |
| Copy Robot (a fake Mega Man) | **Hyper Bomb / Fire Storm / Thunder Beam** | Quick Boomerang | Search Snake | Dive Missile | Crystal Eye | Centaur Flash | 2 (clamp: buster 1, best 2) | Holograph Mega Man's row (the other "copy"); Snake hits it while it walks, Dive homes onto its counter-jumps, Centaur is screen-wide |
| CWU-01P (bubbles, hp 20 each) | **Super Arm** | Metal Blade | Needle Cannon | Ring Boomerang | Gyro Attack | Yamato Spear | 10 per bubble = 2 hits (buster 2, best 20) | sharp things pop bubbles. The 60×60 bubble passes y 130-190 on its bottom leg (straight shots from the floor) and y 34-94 on top (Metal Blade's up angles, Gyro steered up). Super Arm uses the room's 4 blocks |
| Wily Machine phase 1 (tank, target y ~135) | **Fire Storm** | Atomic Fire | Spark Shock | Pharaoh Shot | Power Stone | Flame Blast | 3 (buster 1, best 4) | fire, as Fire Storm (WM2's row). **Not Napalm** (it rolls on the floor, cannot reach y 125-145). Straight shots from a jump reach; Spark does damage, not MM3's freeze. Flame Blast's reach not checked [?] |
| Wily Machine phase 2 (exposed cockpit, y ~119) | — (flat row) | Metal Blade | Magnet Missile | Dive Missile | Gyro Attack | Knight Crusher | 1 by the clamp (buster 1 = best 1); **proposed 2** as an exception | aimable or homing weapons that reach a 16×16 target above jump height; straight weapons (Crash, Drill, Needle) only graze it at the jump's peak |

**Notes:**
- **Copy Robot and the picks.** The copy mimics whatever is selected (§2.2.7). Using a themed pick makes it
  fire that pick's MM1 archetype (e.g. Dive Missile → its returning-cutter mimic).
- **CWU-01P.** The picks act on the bubbles (as Boobeam's turrets and Picopico-kun's robots).
  - Each bubble still takes 4 off the bar, whatever kills it.
  - A themed 10 = 2 hits a bubble, against Super Arm's 1 and the buster's 10. Hyper Bomb (MM1, 3 hits) keeps
    MM1's value.
- **Phase 2.** MM1 gives the cockpit no weakness. With buster = best = 1 the clamp leaves the picks at the
  buster's damage, which makes them no picks at all. The user should choose one of:
  - (a) allow 2 for this row (proposed)
  - (b) one machine row: phase 1's bold and picks for both phases (as MM3's WM3)
  - (c) keep 1.
- **Refights** keep the "MM1 Robot Masters" rows. No mid-boss rows.
- **Proposed `mm6_weak.c` block** (`k_mm1x`, 5 rows; the MM1 column holds the first bold weapon, MM1's own row
  decides its damage):
  - Yellow Devil `{48,8,12,28,35,0xA},3`
  - Copy Robot `{46,5,14,29,40,0xC},2`
  - CWU bubble `{44,7,9,27,36,0x5},10`
  - WM1-1 `{47,1,15,26,35,0x8},3`
  - WM1-2 `{0,7,10,29,36,0xA},2` (0 = no MM1 pick; 2 only if (a) is approved)
