# Mega Man 1: Wily's castle for the MM6-engine crossover (Wily 1-4, refights, Wily Machine, cutscenes)

Sources:

- The MM1 disassemblies (both read-only):
  - `/home/david/code/mega-mega-man/mm1-plasticsmoke`, the main source. Its labels are used here.
  - `/home/david/code/mega-mega-man/mm1-lsmmega`, for cross-checks; it has better names for some flow code.
- Table values were read from "Mega Man (USA).nes" by small scripts in the scratchpad.
- Timings come from headless runs of the native port `MegaMan1NESRecomp`, built in the scratchpad (not in the repo).

File abbreviations:

| Prefix | File (mm1-plasticsmoke/src) |
|---|---|
| `SYS:` | `fixed/fixed_system.asm` (stage-clear tally) |
| `SEQ:` | `fixed/fixed_sequences.asm` (death, respawn routing, checkpoint tables) |
| `CAM:` | `fixed/fixed_camera_scroll.asm` (boss defeat, tile probes) |
| `ENT:` | `fixed/fixed_stage_entities.asm` (boss controller, Foot Holder records) |
| `UTL:` | `fixed/fixed_entity_util.asm` (Wily Machine intro / phase change) |
| `TAIL:` | `fixed/fixed_tail.asm` (game-over screen) |
| `B5:` | `bank05.asm` (main loop, room transitions, AIs) |
| `B6:` | `bank06.asm` (stage select, Wily intro, saucer scene, ending) |

Addresses are written `bank:address` in MM1's own numbering:

- MM1 is UNROM: 8 banks of 16 KB. Banks 0-6 map at $8000 and bank 7 is fixed at $C000.
- An address ≥ $C000 is always bank 7 (written `7:` or just `$Cxxx`).
- The file offset is `16 + bank*$4000 + (address & $3FFF)`.

No ROM bytes or tables are copied here. Where a table matters, this doc gives its address and says what it holds. Things
not confirmed are marked **[?]**.

Out of scope: boss AI. The castle bosses are Yellow Devil (mode 6), Copy Robot (mode 7), CWU-01P (mode 8) and the Wily
Machine (modes 9 / $0A), plus the six Robot Master refights, which reuse `mm6_boss1_*.c`. They belong in a separate
boss document, the way MM1_BOSSES.md covers the RMs, so §3 is left out (as in the MM3 and MM4 documents). This doc does
cover how each boss is started and what happens when it is beaten.

Headless method (all runs in the scratchpad):

- Binary: `build/MegaManRecomp ROM --headless --frames N --input route.txt --frame-log FIFO --screenshot x.png --shot-every K`.
- Route lines: `F BUTTONS`, `F POKE/HOLD/HOLD_MAX addr val`, `F UNHOLD addr`.
- Holding `$5D = $FE` from frame 1 opens the Wily box. From the stage select, six RIGHT presses select it (cursor order 0,5,1,2,3,4,6).
- `POKE 31 0x` during the saucer exit loads Wily stage x instead of Wily 1.
- A forced pit death (`POKE 26 03`) with `$0460` held at $FF during the death orbs gives checkpoint $18.
- Bosses were killed with `HOLD_MAX 06C1 01` and one shot. MM1 checks for a boss death only when a shot hits.

---

## 0. Corrections to existing docs and labels

| Where | Says | Actually |
|---|---|---|
| plasticsmoke `B5:` section headers "Type 2E — wall breaker ($BA6E)", "Type 2F — teleporter room service ($BAD0)", "Types 30/31 — ceiling dripper" | AI types $2E / $2F / $30-$31 | Off by one. The AI pointer table (05:$AA3B, one word per type) gives: $BA6E = **type $2F** (wall breaker, Wily), $BAD0 = **type $30** (teleport-room service), $BB3F = **type $31** (dripper). Type $2E is motion-only (the pickaxe). |
| `MM1_ENEMIES_3-5.md` (and the `MM1_DAMAGE_CHECK.md` row) "$2F Lift sound on (Guts)", "$30 Lift sound off (Guts)" | Guts-only sound triggers | These are the Wily set-piece AIs $2F / $30. On stage 5 each takes a short branch that only queues a sound and despawns ($2F: `wbreak_stage5`, sound $23; $30: `teleport_stage5`, sound $FE). On the Wily stages they do real work (§2.3). `mm6_gimmick1.c` `ai_lift_on` / `ai_lift_off` implement only the stage-5 branch. |
| plasticsmoke `B5:` 6701 "Type 3B — teleporter trigger … stepping on it starts the stored boss fight" | Triggered by stepping on it | The AI has no contact test. It acts on its **first tick**, when its spawn record enters the spawn window, which in practice means when the room is entered. Wily 1's variant spawns two Foot Holders (type $13, the Ice Man / Wily flying platform; plasticsmoke calls them "barrier pillars"). |
| plasticsmoke `SYS:` "spawn tally screen object (type $B7 …)"; `CAM:` machine_defeated "spawn scene objects (types $B9, $B2)" | Entity spawns | All three are `chr_upload` calls (A = source page, X = CHR page, Y = chunks): $B700 → CHR $0B00 (the clear-points font; lsmmega `_tiles_update clear_points_font`), and $B900 → $0900 / $B200 → $0A00 from the bank in `$5C` (= 2) (Wily's kneeling sprites **[?]**). |
| plasticsmoke B6: header "Choosing Wily instead plays the castle map scene (saucer flight, $B978)"; `wily_map_scene`, `wily_map_chr_step` | A castle map | **MM1 has no castle map.** After the Dr. Wily "boss intro" on the select screen, a red and yellow saucer flies in over the same intro screen, picks Wily up and leaves (confirmed on screen). §5.3. |
| plasticsmoke DATA_REFERENCE §6 "Teleporter rematches set the mode to the boss's number" | Rematches in Wily 4 only (implied) | Refights happen in **two** stages: Cut Man and Elec Man mid-way through **Wily 2** (screens $1C / $20), and Bomb, Fire, Ice and Guts in **Wily 4** (screens $1D-$20). `B5:` 6708 and lsmmega `refighting_special_blockset_remove_table` agree. |
| plasticsmoke `CAM:` 98 "mode == 9: final boss — ending ($F28E)" | Ending | $F28E is the **phase change** from Wily Machine phase 1 to phase 2 (mode 9 → $0A). The ending path starts at mode $0A (`machine_defeated`, `CAM:` 210). |
| plasticsmoke `B5:` 6784 "Type 4A — fleeing Wily … at frame $B0 hands control to the score tally" | (the listing below the header) | The bytes after `wily_kneel` are mis-split into the contact-damage code (`contact_mark_damage`…). Only the header text is reliable. The 201-frame run → kneel → tally timing in §5.6 is measured. |
| `mm6_crossover1.c` header "Screens are consecutive, so MM6 page = MM1 screen" | Rooms from 0 | True for stages 0-5 only. A Wily stage shares its bank with an RM stage: its rooms start at index `05:$93A0[stage]` (not 0), its screens at `7:$C2EB[stage]` (not 0), and its palette, CHR list and override records sit at the bank's second-stage addresses (§1.1). |

---

## 1. Stage data

### 1.1 Stage ids, banks, rooms, checkpoints

MM1 `current_stage` ($31) 6-9 = Wily 1-4. Stage $0A is the title resource set and stage $0B is the ending "stage"
(§5.7). The stage bank is `stage - 6` (`fixed_bank_accessors.asm` stage_bank_switch). Wily data lives in the second-stage
slots of that bank. The layout format is the same as for the RM stages, which `mm6_crossover1.c` already reads:

| Item | RM stage (0-5) | Wily stage (6-9) |
|---|---|---|
| Room descriptors | `$8C71 + r`, r from 0 | `$8C71 + r`, r from `05:$93A0[stage]` |
| First screen | 0 | `7:$C2EB[stage]` |
| Screen → grid / grid pointers / metatiles | `$8C00` / `$8C30` / `$8000` / `$8300` (shared by both stages of the bank) | same |
| BG palette (32 bytes) | `$8CA0` | `$8CD0` (`fixed_bank_accessors.asm` 208) |
| Bulk CHR list | `$8D00` | `$8D20` (`fixed_weapons.asm` 228-250) |
| Column records (sprite CHR / palettes per screen) | `$8D40` → `$8D80` | same tables, indexed by screen |
| Override records | header `$8DFF`, count `$8E00`, 6-byte records from `$8E01` | header `$8E9F`, count `$8EA0`, records from `$8EA1` |
| Collision class remap | `7:$CD46 + 4*stage` | same (rows 6-9 exist) |

Room descriptor bits are as in the RM stages: low 5 bits = extra screens; $20 / $40 / $80 = the next room is entered
right / down / up; 0 = the boss room. Music comes from `05:$9394[stage]`, the boss music $0B from `B5:` 841, and the
walk-in demo input from `05:$9380[stage]`.

| Stage | id | Bank | Music | Rooms → screens (descriptor) | Boss room screen | Boss (mode) | Doors |
|---|---|---|---|---|---|---|---|
| Wily 1 | 6 | 0 (Cut Man's) | $0C | r$0E $18-$1E (R, then up) · r$0F $1F (up) · r$10 $20-$21 (down) · r$11 $22 (down) · r$12 $23-$24 (up) · r$13 $25 (up) · r$14 $26 (right) · r$15 $27 boss | $27 | Yellow Devil (6) | none (`$9F02` / `$9EF7` = $FF) |
| Wily 2 | 7 | 1 (Ice Man's) | $0C | r$07 $18-$1B (down) · r$08 $1C (down; **Cut Man refight**) · r$09 $1D-$1F (down) · r$0A $20 (down; **Elec Man refight**) · r$0B $21-$23 · r$0C-r$10 $24-$28, one screen each, all down · r$11 $29 boss | $29 | Copy Robot (7) | none |
| Wily 3 | 8 | 2 (Bomb Man's) | $10 | r$09-r$0C $18-$1B, single screens going down · r$0D $1C-$2E (19 screens, horizontal) · r$0E $2F boss | $2F | CWU-01P (8) | none |
| Wily 4 | 9 | 3 (Fire Man's) | $10 | r$09 $14 (up) · r$0A $15 (up) · r$0B $16-$1C (7 screens, then up) · r$0C-r$0F $1D-$20 (**refights**: Bomb, Fire, Ice, Guts; linked by warp items) · r$10 $21-$22 (right) · r$11 $23 **Wily Machine** | $23 | Wily Machine (9 → $0A) | door 2 only, at screen $22 (`05:$9EF7[9]`; override type 3 on $22) |

Screen counts: W1 16 ($18-$27), W2 18 ($18-$29), W3 24 ($18-$2F), W4 16 ($14-$23). All are within `M4_MAX_PAGES`
(32). Wily 3 is the longest, mostly because of its 19-screen room.

Checkpoints (`SEQ:` 76-91 and `B5:` 460-520). There are three groups, `checkpoint` ($AB) = 0 / $0C / $18. Group 1 is
reached when the player dies at a screen ≥ `$C2D4[stage]`, and group 2 at ≥ `$C2E0[stage]`. The restart screen is
`$C2EB[cp + stage]`, the room index `05:$93A0[cp + stage]`, and the spawn window `05:$93C3[cp + stage]`. Room bounds come
from `05:$93EE` / `$9406`, and the landing Y from `$C51A + 12·(cp/12) + stage`.

| Stage | Group 1: trigger → restart | Group 2: trigger → restart | Notes |
|---|---|---|---|
| W1 | $22 → $22 (room $11) | $27 → $26 (room $14) | Group 2 is reached only by dying in the boss room. The restart is screen $26, the screen before it. |
| W2 | $24 → $24 (room $0C) | $29 → $28 (room $10) | Group 1 is past both refights. Group 2 restarts **through the stage-start entry** (`SEQ:` 118-129), so the override records are reloaded (the refight floors come back, but the restart is past them). |
| W3 | $2F → $2E (room $0D) | $2F → $2E | Both groups are the same: a death in the CWU-01P room restarts on the last screen of the long room, $2E. |
| W4 | $1D → $1D (room $0C) | $21 → $21 (room $10) | Group 1 restarts in the **first refight room** (Bomb Man). Group 2 restarts in the corridor before the machine, through the stage-start entry, which reloads overrides and palette. |

### 1.2 How each Wily stage is reached

| From | To | Path |
|---|---|---|
| Stage select with all six RM weapon bits (`$5D & $7E == $7E`; the Magnet Beam is not needed) | Wily intro → saucer scene → W1 | The Dr. Wily box appears in the centre (B6: select_center_attr), and the cursor map uses its second half (`$BEB0 + 12`). START with `current_stage` = 6 runs the intro (§5.2) and the saucer (§5.3), then returns to bank 5 `stage_entry` ($905A). |
| W1 / W2 / W3 boss beaten | Tally → next stage | `SYS:` tally_exit: `current_stage` 6-8 → `INC current_stage`, checkpoint 0, `JMP bank5_stage_common_chr` ($906A). There is **no stage select, no weapon get and no map**. |
| W4 Wily Machine beaten | Wily begs → tally → ending | Mode $0A tally, then `current_stage` 9 is incremented twice to $0B, and the stage load jumps to the ending (`B5:` 544). |
| Game over → CONTINUE | The same Wily stage from its start | §4.4 |
| Game over → STAGE SELECT, or the end of the ending | Stage select; the Wily box replays from W1 | §4.4, §5.7 |

### 1.3 Engine code keyed on the stage id (Wily only)

| Site | Stage | Effect |
|---|---|---|
| `fixed_bank_accessors.asm` 20, 208, 230; `fixed_weapons.asm` 228, 244 | ≥ 6 | Bank = stage - 6; Wily palette `$8CD0`, override header `$8E9F`, CHR list `$8D20`. |
| `B5:` 443 stage_common_chr | ≥ 6 | `clear_points = 05:$9424[stage]`: W1 100, W2 100, W3 70, W4 200 ticks of 1,000 points. |
| `B5:` 837 boss room entry | ≥ 6 | Boss music $0B instead of $0D. |
| `B5:` 544 | $0B | The stage load jumps to the ending (bank 6 $AB00). |
| `SYS:` 184-206 | 6-8 / 9 | Next Wily stage / skip to $0B. |
| `SEQ:` 118-129 | 7, 9 | Checkpoint group 2 respawns through the stage-start entry (reloads palette and overrides). |
| `CAM:` 115-170 boss_defeated | mode ≠ stage | Rematch: +10,000 points, the boss's override record set to type 0 (`$C14E[mode]` = record offset), and on stage 9 only, a warp item (type $43) at (x 8, y $B0). |
| `CAM:` 189 wily1_boss_defeated | mode = stage = 6 | Patches BG colours 5-7 from `$CB00`, holds $FF frames, then the tally. Modes 7 and 8 take the same path without the palette patch. |
| `ENT:` 644-660 | mode ≥ 6 | Own intros: Yellow Devil `$F094`, Copy Robot `$EF57`, `machine_intro` `$F105` (mode 8 just fills HP; stage 9 runs the full machine assembly). |
| `ENT:` 686-695 | stage 7, mode ≠ 7 | A Wily 2 refight boss is placed at x $40 facing right (it does not drop in at the default x). |
| `UTL:` 515 | 9 | Full Wily Machine assembly only on stage 9. |
| `fixed_render.asm` 42 | 9 | No third boss door on Wily 4. |
| `fixed_render.asm` 445 zone_priority_override | 7 | Entities are drawn **behind the BG** on screens $1B/$1C/$1F/$20 at y ≥ $B9 (the refight-room pits). |
| `fixed_weapons.asm` 538 | 6 | No hit spark on Yellow Devil. |
| `fixed_bank_accessors.asm` 49-95 weapon_menu_enter/return | 6; 9 with mode 9; mode $0A | Camera nudge around the bank 6 weapon menu during a fade, for the BG-drawn bosses. |
| `B5:` 5686 flame_find_record | 6 | Flame columns use the Wily 1 key list `05:$B6A7` (Fire Man's is `05:$B698`). |
| `B5:` 6708 type $3B | 6 / 7 / 9 | W1: spawns two Foot Holders. W2: mode 0 (Cut) on camera screen $1C, else mode 4 (Elec). Stage ≥ 8: mode `05:$BDCA[camera screen]` (screens $1D-$20 = Bomb, Fire, Ice, Guts). |
| `B5:` $2F / $30 AIs | ≠ 5 | Wily 3's push and palette service (§2.3). |
| `ENT:` ~495 Foot Holder setup | ≠ 5 | One lift (type $2C) from the 7-byte record at `$DAE6 + $15` instead of Guts Man's three (§2.4). |

---

## 2. Set pieces and special objects per stage

The MM1 converter (`mm6_crossover1.c` with `mm6_gimmick1.c` and `mm6_enemies1_*.c`) already handles these for stages 0-5:

- room / screen layout
- BG CHR and palette
- column-record sprite palettes
- override records: solid, Guts blocks, appearing-block slots, door triggers
- appearing blocks ($10 / $27)
- flame pillars ($0F)
- Guts lifts ($2C)
- Foot Holders ($13)
- Elec Man's floor

Below is what is new on the Wily stages. Spawn records are 4 bytes (screen, x, y, type) from the list at
`06:$A452[stage]` (W1 $A8C6, W2 $A91B, W3 $A9CC, W4 $AA25).

### 2.1 Wily 1 (stage 6): Guts blocks, flame columns, Foot Holders, Yellow Devil

- **Guts blocks** (override type 2): five on screen $1D and five on screen $21 (records 0-4 and 8-12 of `00:$8EA1`).
  The Super Arm must lift them to get through. These are the same mechanics as Guts Man's stage blocks;
  `mm6x1_guts_block_*` and `guts_paint` are keyed on Guts Man's stage today.
- **Flame columns** (type $0F ×3) on screen $1E, with three flame-pillar slots (override records 5-7 on $1E, zero height).
  They are found through the Wily list `05:$B6A7`. The Ice Slasher freezes them into platforms, as in Fire Man's stage.
  `mm6_gimmick1.c` `ai_pillar` reads Fire Man's list.
- **Foot Holders:** the type $3B record at 23:($E4,$AC) makes two type $13 Foot Holders on its first tick: itself with
  velocity row $CC, plus a second at x $4C (`B5:` 6735-6748). Two more $13 records sit on screen $24 at x $30 / $84.
  These are the riding platforms over the pit **[?]**: the exact placement of the second spawned holder has not been seen.
- **Boss room** $27: a left wall record (13: x 0-$10, y $20-$C0). No door: the camera scrolls in from $26 (room $14,
  "right") and the boss room entry runs the flash, music $0B and walk-in demo input $00.
- **Yellow Devil** (mode 6): its intro streams $40 chunks of CHR from `03:$B000` to CHR $1800. Its 19 body chunks are
  **drawn as BG tiles** (devil_chunk_draw / erase). Defeat: the palette patch `$CB00` and a $FF-frame hold (§5.4).
- Enemies: Big Eye $09, Kamadoma $02, Killer Bomb $08, pickups $3D/$40.

### 2.2 Wily 2 (stage 7): the long descent and the Cut / Elec refights

- Every room after the first goes **down**. The stage is a shaft from $18 to the Copy Robot room at $29.
- **Refight rooms $1C and $20** (single-screen rooms). Each has a type $3B record at ($80,$80):
  1. On room entry the record sets `game_mode` 0 (Cut Man, screen $1C) or 4 (Elec Man, screen $20), sets `seq_step = 2`
     and turns on the walk-in demo.
  2. The RM drops in at x $40, mirrored (`ENT:` 686).
  3. The floor of the room is override record 0 / 1 (type 1, x $20-$40, y $C0-$E0).
  4. When the boss dies, `CAM:` 158-166 rewrites that record to type 0 (free) and does **not** spawn the warp item on
     stage 7. The player continues down through the opened gap. Confirmed in a run: after the Cut Man win (+10,000, no warp item) he
     falls through the floor at x ≈ $32 into $1D, though the floor still looks solid (the hole is invisible). He enters
     $1C through a hole in the floor of a small chamber on $1B and lands on the trigger. The Elec Man room was not run.
- **Behind-BG pits:** sprites go behind the BG at y ≥ $B9 on screens $1B/$1C/$1F/$20.
- Other spawns: Bunby Heli $00, Screw Bombers $05, Bombombomb $0D, Suzy $04/$21, Blasters $0B/$22, a 1UP $41 at
  24:($28,$28), type $17, pickups.
- **Copy Robot** (mode 7, `$EF57`): two silhouettes descend and one becomes the boss. It mimics the player's weapon
  (types $33-$37).

### 2.3 Wily 3 (stage 8): the 19-screen room, wall breaker and push, CWU-01P

- **Collision remap:** the class row `7:$CD46 + 32` maps raw classes 2 and 3 to 0, so Wily 3 has no ladder or spike tiles
  from the metatile classes. The descent $18-$1B uses metatile-free rooms **[?]**.
- **Type $2F, wall breaker** (05:$BA6E; spawn 1D:($80,$80), the first screen after the drop into the long room):
  1. First tick: drill sound $30.
  2. Then one byte per frame: it writes $AA into the attribute table at `$23D8+` / `$23E0+` (rows alternate, address
     from its progress counter). That repaints a band of the screen to palette 2. Plasticsmoke describes this as
     "chewing a hole", but only attributes are written.
  3. At step $0A it releases four type $00 bots (anim $7B, 1.0 px/f right) from one screen left, stacked down the gap.
  4. From step $10 on, every frame it sets `$9C/$9D = $80/$01` and `$9E = $C0`. That is the moving-platform carry:
     **the player is pushed right at 1.5 px/f** (1.80 hex) while it lives. A run on $2E showed it: standing still, he
     slides right in the standing pose with no water or conveyor art, is carried through the $2E → $2F scroll, and the push
     ends ($9E = 0) at x $19 in the CWU-01P room. The $1D start of the wall breaker was not reached in the run.
- **Type $30, teleport-room service** (05:$BAD0; spawn 2E:($80,$80), the last screen before the boss):
  - It copies 3 colours from `05:$BAF6` into BG palette entries 5-7 and despawns.
  - On a checkpoint return (`checkpoint ≠ 0`) it instead turns itself into a $2F with progress $20, so the push resumes
    at once after a death at checkpoint $2E.
- **Spawn tricks** in the long room: type $07 at 20:($01,$80); a y = $FE "activate" record for type $07 at 24:$E0; a
  CHR upload record (type $FF) at 25:($E0,$0C); Killer Bomb $08 at 28. Screw Bombers $16, Suzy $04/$21 in the descent.
- **Boss room $2F:** left wall (record 0) and four type 2 records at x $60-$C0, y $80-$C0. These are Guts blocks by the
  converter's reading of type 2 **[?]**; in the CWU-01P room they may act as plain solid blocks.
- **CWU-01P** (mode 8, `cwu_handler` `$EC4F`): bubble units fight one at a time on a countdown. `machine_intro` for mode
  8 just fills HP.

### 2.4 Wily 4 (stage 9): the Guts lift, the refight chain, the Wily Machine

1. **Climb:** $14 and $15 are single rooms going up (a y = $FF multi-spawner of type $06 risers on each), then the 7-screen room $16-$1C.
2. **Guts lift:** the record 16:($10,$FF) type $2C is a list spawn. On stage ≠ 5 it makes **one** lift from fixed
   `$DAE6 + $15`: x $78, screen $1B, y $87, rail path 3 (`ENT:` ~495, `foot_holder_single`). Screen $16 also has a column
   of three Guts blocks (override records 0-2, x $80-$A0, y $60-$C0) and a large weapon pickup $3F.
3. **Teleporter into the refights:** a warp item (type $43, "yashichi"-like, AI motion-only) sits at 1C:($D8,$30).
   Collecting it sets the transition code `$26 = 1` with `$B0` set. The main loop then plays the beam-up (anim $14,
   `B5:` warp_teleport_out) and runs `scroll_right` into the next room, whatever the room's descriptor says.
   After the scroll the player reappears at (x $10, y $B4) facing right (`B5:` 866-878), next to the arrival
   room's left-edge record.
4. **Refight rooms $1D, $1E, $1F, $20** (rooms $0C-$0F), one screen each:
   - Each has a type $3B record at ($80,$80). The mode comes from `05:$BDCA[camera screen]`: $1D Bomb Man (2), $1E Fire
     Man (3), $1F Ice Man (1), $20 Guts Man (5).
   - The boss drops in with its normal RM intro.
   - Each room has a solid record at its left edge (records 3-6, x 0-$10, y $A0-$C0).
   - When the refight is won:
     1. 10 × 1,000 points are added.
     2. The room's record (`$C14E[mode]`) becomes type 0.
     3. A **warp item** (type $43) appears at (x 8, y $B0) in slot $1F, with velocity row 8, so it falls.
     4. Taking it beams the player out and scrolls into the next room.
   - After Guts Man, the warp leads into the corridor $21-$22.
   - So MM1's "teleporter room" is a **linear chain** of four one-screen arenas joined by warp items, not a hub with a
     choice of pads.
5. **Door 2** at the right edge of $22 (override type 3, x $E0-$FF, y $80-$C0), then $23.
6. **Wily Machine room $23:**
   - Stage 9 runs the full assembly (`UTL:` $F105):
     1. CHR `03:$B800` → $1900 (56 chunks) and `02:$BB00` → $1200 (16 chunks).
     2. BG palette black.
     3. **12 VRAM strings from `05:$8EA1`**, one per frame, draw the machine body into the nametable.
     4. Tread entities (anims $74/$75) drive right to x $AC.
     5. Four part entities (anims $80/$81/$82/$7F).
     6. A 128-frame palette flash (rows `$F262`, one every 32 frames). Wily (anim $7E) appears in slot 1 at frame $60,
        at ($84,$87).
     7. HP fill.
   - Phase change (`$F28E`):
     1. HP refilled.
     2. 7 VRAM strings from `$F348` draw the damaged machine.
     3. 7 debris entities (anim $84).
     4. Palette patch `$F398`.
     5. `game_mode` → $0A; the cockpit (anim $85, slot 1) and pod (anim $83, slot $11) are exposed.
   - Phase 2 handler: `$ED45`.

---

## 4. Flow: progress, deaths, game over, score, ending

### 4.1 Progress variables

| Address | Name | Meaning |
|---|---|---|
| $31 | `current_stage` | 6-9 = Wily 1-4, $0B = ending. **It is the whole castle progress**: MM1 keeps no separate cleared-stage bits. |
| $AC | `game_mode` | Boss AI selector. Equal to the stage, except in refights (0-5) and Wily Machine phase 2 ($0A). |
| $5D | `weapons_owned` | `& $7E == $7E` opens the Wily box. |
| $AB | `checkpoint` | 0 / $0C / $18 |
| $3D | `clear_points` | Tally ticks (Wily: `05:$9424`) |
| $AE | `bonus_pearls` | Bonus ticks at the tally (cleared at each stage start) |
| $72-$78 | `score` | 7 digits, low first |
| $A6 | `lives` | 2 spare at start |
| $BC | continue choice | 1 CONTINUE, 0 STAGE SELECT |
| $0720+ (RAM copy of the override records) | refight state | A refight won sets that boss's record to type 0. This is the only memory of refights. It is reloaded from ROM by `load_stage_palette_aux` at every stage start and at group-2 respawns on W2/W4. |

There is no refight bitmask like MM4's `$AC`.

**Dying inside the Wily 4 refight chain:**

- Group 1 restarts at screen $1D through `bank5_respawn_checkpoint`, which keeps the RAM override copy.
- But the spawn window and live-record list are reset, so the $3B record on $1D spawns again and **Bomb Man's refight
  restarts** even if already won. Confirmed: a death in the Fire Man fight respawned at $1D, and Bomb Man was fought again.
- In MM1, then, a death in the chain sends the player back to the first refight. Whether the later rooms' won state
  matters is moot, because each room is reached only through the previous one.

### 4.2 After each boss

| Boss | Path | Result |
|---|---|---|
| W1 Yellow Devil, W2 Copy Robot, W3 CWU-01P | `CAM:` boss_defeated: 32-frame hold, death orbs (anim $5F), sounds $FF + $12, then `wily1_boss_defeated` (palette patch on W1 only), $FF-frame hold, `stage_clear_tally` | Next Wily stage |
| Refight (mode ≠ stage) | +10,000 points, record cleared, warp item on W4 only; back to the main loop | Continue the stage |
| Wily Machine phase 1 (mode 9) | `machine_phase_transition` `$F28E` | Phase 2 |
| Wily Machine phase 2 (mode $0A) | `machine_defeated` (§5.6), then the tally with jingle $00 | Ending |

The tally (`SYS:` $C05A):

1. Victory jingle $04; jingle $00 for mode $0A.
2. Clear-points font upload.
3. Waits of $80 + $FF frames (mode $0A adds 2 × $FF).
4. `clear_points` ticks, each +1,000 points with the tick sound $21 every 4 frames.
5. $40 frames.
6. The bonus-pearl ticks.
7. $FF + $80 frames.

There is **no weapon get** for Wily bosses. The weapon-bit OR runs only for stages < 6.

### 4.3 Death

- `SEQ:` player_death_sequence: death orbs, `lives - 1`, CHR reload, checkpoint chosen by the screen reached, the
  respawn screen redrawn column by column, then READY and the teleport.
- **HP** is refilled at READY (`B5:` 548). **Weapon energy is not refilled** by a death.
- **Energy between Wily stages:** the tally path enters at `$906A` (stage_common_chr), **after** `stage_fill_energy`.
  HP is refilled at READY, but weapon energy carries over from Wily 1 to Wily 4. Only an entry from the stage select or a
  CONTINUE (`$905A`) fills every bar.

### 4.4 Game over and continue (no passwords)

- **Entry:** `lives < 0` → `bank5_title_return` ($9038).
  - `current_stage` is saved into `game_mode`, and stage $0A (title resources) is loaded.
  - `title_score_screen` (`TAIL:` $F956) draws GAME OVER: fill $A0/$AA, red accent colour $11, text from the stage
    bank's `$8EA1` strings, the score in tiles $D0+, jingle $03.
  - The menu offers **CONTINUE / STAGE SELECT**. SELECT toggles and START confirms. The default is CONTINUE (`$BC = 1`).
- **After the menu:**
  - The **score is cleared** and lives are set to 2 spare.
  - The stage is restored, then `stage_entry`: all energy is filled.
  - `$BC = 1` (CONTINUE): the same stage restarts **from its start** (checkpoint 0). On a Wily stage this means the Wily
    stage reached, so W4 restarts at $14 and redoes all four refights.
  - `$BC = 0` (STAGE SELECT): `load_common_chr` ends in the stage select. Choosing the Wily box replays from **Wily 1**.
- **Passwords:** MM1 has none and no save. Progress is `weapons_owned` + `current_stage` in RAM only.

### 4.5 Score

- The score is 7 decimal digits; the last two are always 0 (`add_score` takes BCD hundreds).
- Points come from enemies (per-type table, MM1_ENEMIES_0-2 §1.7), bonus pearls (type $3C) and the tallies:
  - RM stages: "CLEAR POINTS" = (name letters + 5) × 10 × 1,000, shown on the select intro.
  - Wily stages: `05:$9424`: W1 100,000; W2 100,000; W3 70,000; W4 200,000.
  - Refights: 10,000 each.
- The Wily intro's own "CLEAR POINTS 200000" is the intro's letter count (15 + 5) × 10. `stage_common_chr` then
  overwrites `clear_points` from `$9424` for Wily 1, so the shown figure is not the one paid **[?]** (code reading; the
  tally after Wily 1 counted 100 ticks in the run, which matches $9424).
- The score is reset by game over. It survives the ending (START returns to the select with the score kept).

### 4.6 Ending

Machine phase 2 beaten → Wily begs → tally → stage $0B → bank 6 $AB00 (§5.7) → START → `tally_exit_to_stage_select`:
stage 0 and HUD mode 1, back to the select. The Wily box is still open, so the castle can be replayed.

---

## 5. Cutscenes, in play order

| # | Scene | Bank / entry | Trigger | Measured length |
|---|---|---|---|---|
| 5.1 | Wily box on the stage select | B6: stage_select_main $B547 | `$5D & $7E == $7E` | — |
| 5.2 | Dr. Wily "boss intro" (drop-in, pose, name, clear points) | B6: select_start_pressed (stage 6) | START on the Wily box | 406 f |
| 5.3 | Saucer pick-up (no map) | B6: wily_map_scene | After 5.2 | 680 f, + 11 to READY |
| 5.4 | Wily 1-3 stage ends (orbs, hold, tally) | `CAM:` $CA2D, `SYS:` $C05A | Boss beaten | W1 1,248 f from the hit to W2 visible |
| 5.5 | Wily Machine assembly / phase change | `UTL:` $F105 / $F28E | Room $23 / phase 1 beaten | Phase change 106 f |
| 5.6 | Wily Machine defeat: Wily begs | `CAM:` machine_defeated, B5: type $4A, tally mode $0A | Phase 2 beaten | 1,941 f from the hit to the ending |
| 5.7 | Ending and credits | B6: ending_main $AB00 (stage $0B, bank 5 data) | Tally after 5.6 | 5,534 f to the card, then waits for START |

### 5.1 Stage select with the Wily box

- The select is drawn with rendering off, using bank 6 data:
  - box addresses `$BE87`, frame tiles `$BE1B`, Wily face `$BE3F`, boss faces `$BE63`;
  - names `$BF6F`;
  - attributes `$BE95` / `$BEAA`.
- With all six bits set, the loop draws 7 boxes. The centre box (Dr. Wily) never blanks, and the "CLEAR POINTS" card
  strings (`$BFAC`) are left out.
- The cursor map is `$BEB0`, offset by 12 once Wily is open. The cursor blinks every 16 frames, with sound $1F on a move.
- The eight-box queue size changes ($86 vs $8A, B6: select_cursor_attr).

### 5.2 Dr. Wily intro (B6: select_start_pressed with `current_stage` 6)

Steps, all measured from the START press:

1. Sounds $1C + $02 (boss intro theme). `camera_screen + 1`: the intro plays on nametable 1.
2. Palette flash queue `$BDCB` / `$BE0B`, `palette_timer` $48.
3. **Drop-in, 64 frames:** Wily (anim `$BF02[6]`) falls with the velocity / x / y / flags from `$BEE6 + 24` / `$BECB + 24`.
4. **Landing, 3 frames** (anim `$BF09[6]`).
5. **Pose, 120 frames:** pose program `$BF1E[6]` (anim, frames). Each frame also runs `wily_map_chr_step`, which streams
   the saucer's CHR (source `$B9F0` → CHR $07F0, per its setup) **[?]**.
6. **Letter-row fade, 95 frames:** `letter_fade_rows`, 7 + 12 attribute steps, 5 frames each (rows `$BF5B`).
7. **Name spell, 40-56 frames** (random: `frame_counter & $0F` + $28): letter sprites tick in with sound $21 every
   4 frames. Wily's final row shows "DR.WILY" (the special $F0 / $F2 codes).
8. **Clear points:** (15 + 5) × 10 = 200 → "200000".
9. **Hold, 72 frames** ($48).

On screen: Wily drops onto a white screen and poses. A dark band across the blue screen then spells "DrWILY" and
"CLEAR POINTS 200000".

### 5.3 Saucer pick-up (B6: wily_map_scene, 680 frames)

1. All entities are cleared. Map palette `$BDEB` (both queues, dest $20, timer 1).
2. The saucer (slot 2, anim $73) is parked at ($60,$74). **96-frame beat** (`mini_render`).
3. Slot 0 is set to ($E4,$48) with anim $74, slot 1 to anim $75 (the saucer pose pair, flying in from the right), with
   teleport sound $11.
4. **Legs**, using velocity pairs (`saucer_move_cull_right` / `_left`):
   - left at 1.60 px/f to x $60;
   - down at 0.80 to y $6C;
   - hover pose ($76);
   - rise 0.80 to y $50.
   These take 219 frames.
5. **Hover:** 64 frames, bobbing ±2 px every 8.
6. **Drop-off pose:** 32 frames (slot 2 at y $70, anim $72).
7. **Descend:** 0.80 to y $6C (~56 frames). The saucer leaves alone (slot 2 hidden, slot 1 anim $75).
8. **Exit:** up-right until y < $48 (~74 frames), then right at 1.60 to x ≈ $1C (~137 frames, wrapping).
9. `select_exit`: stop music ($FE, $FF), 2 frames, screen off, back to bank 5.
10. Then 11 frames to the first Wily 1 frame. READY holds $C0 frames, then the teleport.

On screen: the same blue intro screen with the dark band. A red and yellow saucer flies in from the right, hovers over
Wily, picks him up and flies off up and to the right.

**Total from START to the first visible Wily 1 frame: 1,097 frames.**

### 5.4 Wily 1-3 stage ends

Yellow Devil, measured from the killing hit:

| Step | Frames |
|---|---|
| Hold (`animate_wait_frames` $20) | 32 |
| Orbs | ~12 |
| `$FF` hold | 255 |
| Tally ($C05A) | 938 |
| Screen off → the first Wily 2 frame | 11 |
| **Total** | **1,248** |

The tally's 938 frames are the $80 wait + 8, $FF, a 100-tick count-up, $40, $FF and $80.

- W2 and W3 take the same path without the palette patch. W3's count-up is 70 ticks, so it is 30 frames shorter
  **[?]** (not measured).
- No other scene plays between Wily stages. The next stage starts with READY and the teleport.

### 5.5 Wily Machine assembly and phase change (in-stage)

The order of steps is in §2.4 item 6.

- **Assembly:** strings 1 per frame (12), treads drive in, the parts appear, then a 128-frame flash (one row every 32
  frames), with Wily appearing at the flash frame $60. Then the HP fill.
- **Phase change** (measured): 106 frames from the hit to `$AC = $0A`. That is the 32-frame hold, the orbs, 7 string
  steps and the HP refill at 2 frames a unit.

### 5.6 Wily Machine defeat: Wily begs (1,941 frames from the hit to the ending)

1. A 32-frame hold, then the orbs (28 frames).
2. `machine_defeated`:
   - a 12-way ring burst from slot $10;
   - slots 1 / $10 / $12-$15 hidden;
   - BG palette all black ($0F) except entries 5 and 9 ($00);
   - CHR uploads from bank 2: $B900 → $0900 and $B200 → $0A00 (8 chunks each);
   - **128-frame hold**.
3. **Fleeing Wily**, type $4A in slot $11, flags $11, yvel 2. `demo_flag` makes the player's input scripted. Wily runs
   until he hits the wall (`$2B`), then **kneels** (anim frame $10, `scatter_pickups`). At anim frame $B0 the tally
   starts. That is 201 frames from his spawn to the tally.
4. **Tally, mode $0A, 1,540 frames:**
   - jingle $00 (lsmmega `track_wily_defeated`);
   - entities stay visible: Wily kneels beside Mega Man for $FF + $FF + $80 + $FF = 893 frames;
   - entities hidden, player y $F8, then the 200-tick count-up;
   - $40, $FF, $80.
5. Stage $0B: 11 frames to the first ending frame.

On screen: orbs burst around the wireframe machine, then Wily kneels and begs beside Mega Man while the score tallies.
**He does not escape.** The ending follows straight on.

### 5.7 Ending and credits (B6: ending_main $AB00)

`current_stage = $0B` loads as a stage from bank 5's second-stage slots:

- CHR list `05:$8D20`, palette `05:$8CD0`;
- screens $14-$1E (start screen `$C2EB[$0B]` = $1E, room `$93A0[$0B]` = 7);
- music `$9394[$0B]` = **$0E** (ending theme).

`B5:` 544 then jumps to bank 6. Frame numbers below count from the first visible frame.

1. **Clouds:** four cloud sprites (anim $8B, slots 1-4, y $77, x $30 + $40·i). Wait 1 time unit (61 frames; one `$BE`
   unit ≈ 62 frames).
2. **Three epilogue text pages**, 496 frames each:
   - lines from `06:$AEBB` (length, PPU address, characters), one line per frame;
   - text colour fades in through `06:$AB8D`, one step every 8 frames;
   - held 8 units;
   - faded out;
   - 5 rows wiped with tile $04 from PPU $2242.
   - On screen: "HOWEVER THE NEVER ENDING BATTLE…" on the black lower half, under orange mountains and green grass.
3. **Teleport-in and landing:** 17 frames (`ending_teleport_in`, y 4).
4. **Walk home**, right to left from screen $1E to $14: 3,722 frames, ≈ 372 a screen.
   - Mega Man walks at 0.B0 px/f; the clouds drift right at +0.B0.
   - The cast list `06:$AE4B` is keyed on the camera position:
     - palette rows into the shadow;
     - CHR-stream requests: 3 tile sets via `$C0` / `$93`;
     - fliers $FE / $FD (anims $8F / $90 at y $64);
     - the enemy rank $FF (anims $8C-$8E in slots 5-7, drifting down-left).
   - At each scroll stop (`camera_x == seq_frames`, $FE, $FC, …) the next credit line is queued. These are the staff
     credits.
   - On screen: a pink sunset, a city, cameo characters.
5. **Leap:** anim $91, yvel 4.DF, gravity 0.40 per frame, until falling (19 frames).
6. **Closing card:** two text blocks from `06:$B0AB`, one character every 8 frames (205 frames): "PRESENTED BY / CAPCOM
   U.S.A.".
7. **Wait for START** (no time-out), then back to the stage select.

**Total from the first ending frame to the card complete: 5,534 frames.**

---

## 6. Porting notes

### 6.1 Numbering and ids

- **Proposed numbering:** k **63-66** = Wily 1-4 (MM1 stages 6-9). `MM6X_STAGES` 63 → **67**.
  - MM4's endgame ends at k 62 and `MM6X_STAGES` is 63 (`mm6_crossover.h:112`). Check that nothing for MM5's endgame
    claims 63+ **[?]**.
- **Helpers**, in the pattern of the MM4 ones:
  - `MM6X_WILY1_FIRST 63`, `mm6x_is_wily1(k)`;
  - `mm6x_mm1_stage(k)`: 32-37 → 0-5, 63-66 → 6-9.
  - `mm6x_game_of` already falls through to 1 for k ≥ 32 not claimed by another range. Make MM1 explicit so the order
    no longer matters.
- **Names** for `--mm2-stage`: `wily1-1`..`wily1-4` (MM2 has `wily1`.. already).
- **Systemic hazard:** many MM1 sites test `k >= 32` and index by `k - 32` (MM1_FRAMEWORK.md §1). Examples:
  - `mm6_crossover.c:1132` TSA bank `MM6X_MM1_TSA_FIRST + 2(k-32)`;
  - `:1158` beam Y;
  - `:1209` lists;
  - `:1223` / `:1404` static CHR;
  - `mm6_enemies.c:91/290/1311`, `mm6_intro.c:105`, `mm6_bosses.c:42`;
  - `mm6x1_frame` (`s = k - 32`, `NST 6`).
  With k 63-66, `k - 32` = 31-34 runs past every 6-entry MM1 array. Audit every one, as WILY4_DESIGN.md asked for MM4.

### 6.2 Converter (`mm6_crossover1.c`) changes

The Wily data is already in the cartridge: the whole MM1 PRG sits at banks 500-515. What does not fit today:

| Today | Needed for Wily |
|---|---|
| Rooms from index 0 (`build_stage` reads `$8C71 + r`, r = 0..) | Start at `05:$93A0[stage]`; the first screen is `7:$C2EB[stage]` |
| MM6 page = MM1 screen (`L->page_of[sc]`, `cp_trigger = screen`) | Page = screen - first screen ($18, or $14 on W4). Convert checkpoints, spawn screens (`mm6_enemies.c` "MM6 page = MM1 screen") and override screens the same way |
| Overrides `$8E00` / `$8E01` | `$8EA0` / `$8EA1` |
| Palette `$8CA0`; boss palette `05:$9F0D[stage]` after door 1 | Palette `$8CD0`; **no boss-palette swap** (door 1 is $FF) |
| BG CHR from `$8D00` | `$8D20` |
| `build_stage` fails without door 1 (`S->a < 0`) or with a door row outside 1-10 | W1-W3 have **no boss doors**: the boss room is entered by a plain scroll (MM6 door 3 = boss list object, as for MM4's W3/W4 in `mm6_crossover4.c`). W4 has **door 2 only** (screen $22, type 3 record) → MM6 door B before the machine room; there is no door A |
| `NST 6` arrays (`s_lay`, `s_chr`, `s_ov[NST][M4_MAX_PAGES]…`) | 10 entries, or a separate set for the four Wily stages. `s_ov` is about 8 KB per stage |
| Shutter-skip rule (`o[0]==1 && x 0-16` behind door 1/2) | Keep the left-wall records of the boss rooms (W1 #13, W3 #0, W4 #8): with no MM6 door in W1-W3 they are the only wall |
| `from_above` ceiling rule | W2's boss room $29 is entered from above: check that its ceiling is open |

Page counts: W1 16, W2 18, W3 24, W4 16 (≤ 32).

### 6.3 Set pieces the converter / gimmicks do not have

| Stage | Set piece | What is needed |
|---|---|---|
| W1, W3?, W4 | Guts blocks (override type 2) | Generalise `mm6x1_guts_block_*` / `guts_paint` / the open-cell metatile (`$CE31/$CE3D/$CE49` are 12-entry tables and cover stages 6-9) from "stage 5" to "any stage with type 2 records" |
| W1 | Flame columns $0F with the Wily key list `05:$B6A7` | `ai_pillar`'s record lookup by stage |
| W1 | $3B trigger → two Foot Holders | A $3B AI (`mm6_ai1_*`); $13 already exists (`mm6_enemies1_ice.c`) |
| W2 / W4 | $3B refight trigger: mode by screen, `seq_step = 2`, walk-in | A refight starter that spawns the existing `mm6_boss1_*` RM in the arena, with MM1's intro (drop at x $40 mirrored on W2). Rematch end: +10,000 points, override record → free (switch cells), no weapon get and no stage end; on W4 the warp item |
| W4 | Warp item $43 → beam-up → scroll into the next room | Like an MM6 scroll object with a teleport: beam anim, then a `$F0 = 2`-style reload or a forced page change to the next page (the `mm6_wily3h.c` reload trick) |
| W2 | Behind-BG pits on screens $1B/$1C/$1F/$20 at y ≥ $B9 | A sprite-priority rule (MM6 OAM attribute bit 5) per page |
| W3 | $2F wall breaker: attribute band repaint, four bots, the constant **right push** 1.5 px/f | A player push hook. The MM4 C1 wind or MM5 conveyors may serve; check what `mm6_layer4` / H4 built for Cossack 1's wind |
| W3 | $30 palette service, colours `05:$BAF6` | `mm6x1_frame` palette write keyed on page |
| W4 | One Guts lift from `$DAE6 + $15` (path 3) | `ai_lift` reads Guts Man's three records: add the stage ≠ 5 single-record branch |
| All | Death in the W4 chain, group 1 → screen $1D | The MM6 restart page and refight re-run as MM1 (§4.1) |

### 6.4 BG-drawn bosses

| Boss | Drawing | Crossover support |
|---|---|---|
| Yellow Devil (W1) | 19 body chunks drawn into the nametable from CHR `03:$B000` (→ $1800); BG chunks move across the room | A BG canvas, like `b2w_canvas` in `mm6_boss2w.c` or MM3's machine. The chunk tables are in the fixed bank near `devil_chunk_draw` |
| Wily Machine (W4) | 12 VRAM strings `05:$8EA1`, damage strings `$F348`, CHR from banks 3 / 2 | A BG canvas plus the two phases; the `mm6_boss2w_machine.c` pattern |
| Copy Robot, CWU-01P | Sprites | Ordinary boss objects |

None of them uses a split. MM1 has no IRQ.

### 6.5 Flow differences from the other castles

| Point | MM1 | Notes for the crossover |
|---|---|---|
| Entry | The Wily box on the select; a Wily "boss intro", then the saucer | MM1 page centre cell (`mm6_select.c` `k_mm1_stage[4] = -1` today) → unlock when the six MM1 RMs are beaten (crossover rule: the RM cells stay choosable) |
| Between stages | Tally only; no map, no weapon get | Re-implement the tally (clear points + score)? MM6 has no score: **decide with the user** whether to show MM1's clear-points tally as a scene or drop the score (the castle rule says every cutscene is kept; the tally is MM1's "stage end") |
| Energy | HP refilled each stage / respawn; **weapons carry over** W1 → W4; full refill only on entry / continue | Unlike MM4 (all refilled). Decide per the user's per-game energy rule; MM1's own rule is "carry weapons" |
| Refights | W2: Cut, Elec mid-stage; W4: chain of four; a death restarts the chain | Keep the refight-won state in the save (user's rule), as for MM3/MM4 |
| Game over | CONTINUE = the same Wily stage from its start; STAGE SELECT → replay from W1 | Matches "continue resumes the stage reached" |
| Saving | MM1 has no passwords or save | Save v14: the Wily stage reached (2 bits), the castle cleared, W2/W4 refights won (6 bits) |
| Last boss | Wily begs (no escape), tally, ending, START → select | `$F0 = 4` ending path as MM3/MM4; after the ending, return to the MM1 select page with the centre marked beaten |

### 6.6 Budget

- **Hooks:** 217 of 256 are used (`game.toml`). Add **none** for flow: dispatch from the existing castle hooks.
  - `mm6.wily4.result` / `new-stage` / `loaded` sit on CD84 / CE58 / CE29, the same points every castle uses. Give
    `mm6_wily4.c`'s handlers (or a shared castle dispatcher) a call into a new `mm6_wily1.c` first.
  - Scenes go through `mm6_scene2.c`'s on_map / on_wait dispatch, as C3/C4 did.
  - The ending goes through `mm6_ending2.c`'s select hook.
  - Possibly 1-2 hooks for the W3 player push and the W2 sprite priority, if no existing player hook can carry them.
- **Savestate records:** check the count against the 64 maximum. Expected: `mm6.wily1`, `mm6.scene1`, and the MM1 castle
  boss state.
- **Banks:** `MM6X_TOTAL_BANKS` is 680 with 677-679 free. Needs:
  - 4 stages × (2 TSA + 2 enemy banks);
  - one list bank;
  - Wily BG CHR (4 KB each, 2 banks);
  - CHR for the scenes, which is read at run time.
  That is about 20 banks, so raise the total to ~700 **[?]** (check the cart-size code paths that assume 680).

### 6.7 Cutscene re-implementation list

Re-implement in C, with assets read from the MM1 ROM at run time.

| # | Scene | Source | Assets read from the ROM | Effort |
|---|---|---|---|---|
| 1 | Wily box on the MM1 select page | B6: $B547 | Wily face tiles `$BE3F`, frame `$BE1B`, attributes; select CHR | Small (`mm6_select` centre draw, like `mm6_scene4_centre_draw`) |
| 2 | Dr. Wily intro (drop, pose, name, clear points) | B6: select_start_pressed, stage 6 | `$BEE6/$BECB/$BF02/$BF09/$BF1E/$BF5B`, letter codes, palettes `$BDCB/$BE0B`, the bank 6 sprite frames | Medium. `mm6_intro.c` already re-plays the MM1 RM intro (MM1_INTRO.md): extend it with stage 6 |
| 3 | Saucer pick-up | B6: wily_map_scene | Palette `$BDEB`, saucer / pose anims $71-$76, CHR via `wily_map_chr_step` (`$B9F0`) | Small-medium: fixed legs, frame-exact from the code |
| 4 | Stage-end tally (W1-W3, refights' +10,000) | `CAM:` $CA2D, `SYS:` $C05A | Clear-points font `$B700`, digit tiles $F0-$F9, objects `$C153/$C158/$C15D` | Small, if the score is kept (§6.5) |
| 5 | Yellow Devil defeat palette patch | `CAM:` $CB00 | 3 colours | Part of the boss port |
| 6 | Wily Machine assembly and phase change | `UTL:` $F105 / $F28E | Strings `05:$8EA1`, `$F348`; CHR `03:$B800`, `02:$BB00`; flash rows `$F262` | Part of the boss port |
| 7 | Wily begs (black room, kneel, tally with jingle $00) | `CAM:` machine_defeated; B5: $BE26 | CHR `02:$B900` / `$B200`; Wily anims | Medium (in-stage) |
| 8 | Ending (clouds, 3 text pages, walk home with the cast and credits, leap, closing card) | B6: $AB00-$B0xx, stage $0B (bank 5 layout $14-$1E) | Ending stage screens / CHR `05:$8D20` / palette `05:$8CD0`, text `06:$AEBB`, cast `06:$AE4B`, card `06:$B0AB`, colours `06:$AB8D` | Large: a scrolling stage with entity cameos and text. Replaying bank 6 in an MM1 core may be cheaper **[?]** |

**Music used** (MM1 ids, through the MM1 driver in `mm6_music.c`):

| Track | Use |
|---|---|
| $02 | Wily intro (boss intro theme), with jingle $1C |
| $0C | W1 / W2 |
| $10 | W3 / W4 |
| $0B | Wily boss rooms |
| $04 | Victory (tally) |
| $00 | Wily defeated (mode $0A tally) |
| $03 | Game over |
| $0E | Ending |

Refight music: the trigger path queues no track (code reading, not heard), so the stage theme most likely keeps playing **[?]**.

**Sfx used:**

| Sfx | Use |
|---|---|
| $11 | Teleport / saucer |
| $12 | Death orbs |
| $21 | Tally tick / letters |
| $1F | Cursor |
| $30 | Drill (wall breaker) |
| $FE / $FF | Stop music / stop all |
