# Mega Man 4: endgame stages for the MM6-engine crossover (Cossack 1-4, Wily 1-4, Wily Capsule, cutscenes)

Source: the MM4 disassembly in `/home/david/code/mega-mega-man/mm4` (read-only), checked against
the Rev 1 ROM ("Mega Man 4 (USA) (Rev 1).nes") in headless runs of the native port
`MegaMan4NESRecomp/build/MegaMan4Recomp`. File abbreviations:

| Prefix | File |
|---|---|
| `GL:` | `src/fixed/fixed_game_loop.asm` |
| `NT:` | `src/fixed/fixed_nametable_update.asm` |
| `TC:` | `src/fixed/fixed_tile_collision.asm` |
| `EC:` | `src/fixed/fixed_entity_core.asm` |
| `SY:` | `src/fixed/fixed_system.asm` |
| `1B:` | `src/bank1B.asm` (story cinematics: title intro, ending) |
| `35:` | `src/bank35.asm` (fortress behaviours: hub, Wily Machine, Capsule, scene actors) |
| `38:` | `src/bank38.asm` (spawn tables, some boss behaviours) |
| `39:` | `src/bank39.asm` (title, stage select, castle maps, stage-end handler, passwords) |
| `3A:` | `src/bank3A.asm` (per-type tables, damage) |
| `3B:` | `src/bank3B.asm` |
| `3C:` | `src/bank3C.asm` (player states) |
| `3D:` | `src/bank3D.asm` (Cossack Catcher and other bosses) |

A number after a file prefix is a source line number. Every other address is written
`bank:address` in MM4's own numbering: 64 PRG banks of 8 KB. The fixed banks are $3E ($C000) and
$3F ($E000); a stage bank is `stage_id | $20` mapped at $A000. The file offset in the .nes is
`16 + bank*$2000 + (address & $1FFF)`. Rev 0 and Rev 1 do not differ anywhere in this document
(MM4_BOSSES.md has the one Rev difference).

No ROM bytes or tables are copied here. Where a table matters, this doc gives its address and says
what it holds. Things not confirmed are marked **[?]**.

Out of scope: boss AI. The bosses are Mothraya, Square Machine, Cockroach Twin, Cossack Catcher,
Metall Daddy, Tako Trash, Wily Machine 4 and Wily Capsule. They belong in a separate boss document,
the way MM4_BOSSES.md covers the Robot Masters. §3 is left out, as in the MM3 document. This doc
does cover how each boss is set up and what each boss signals when it is beaten.

Headless method used for the checks (all runs live in the scratchpad, not in the repo):

- Run command: `SDL_VIDEODRIVER=dummy build/MegaMan4Recomp ROM --frames N --input in.txt --no-save --screenshot d/s.png --shot-every K`.
  Add `--mm4-qa-entry stage,page,section,art,palette,checkpoint` for direct entry.
- Cheats used: `HOLD 00A9 FF`, `HOLD 00AA xx`, and `HOLD_MIN 00B0 9A` for HP.
- To reach stage select, press START on frames 300, 600, 900 and 1200.

---

## 0. Corrections to existing docs and labels

| Where | Says | Actually |
|---|---|---|
| `GL:` stage-entry block for stage $0E screen 9 with `$AC == $FF` (spawns type $B3 in slot $17 at $80,$44); also the matching code in `3C:` state $0F, L_8AF7 | "final boss" / "Wily Machine" spawn | Type $B3 is the **exit teleporter pad** of the refight hub (35:$A797). It appears once all 8 refights are won. The Wily Machine is a different stage object: types $BB/$BC on screen $0B. |
| `GL:492` L_C83C, the player state $13 branch to bank $1B $8003 | "reward screen" | This is **the ending** (1B: entry 2). State $13 is set by the Wily Capsule's defeat script (35:$B87F). |
| `GL:472` L_C822 | "Game Over" | This is the shared exit for both game over **and stage clear**. Teleport-out (state $08) also passes through it: it sets `$1F = 0` and calls 39:$8003, the stage-end handler, which itself decides whether this was a game over or a clear. |
| `35:1061/1112/15` types $A3/$A4/$A5 | "dialogue-scene actor", "scene actor pair", "cutscene actor drop-in" | Verified on screen: **$A3 = Kalinka**, **$A4 = Proto Man** (arrives carrying Kalinka, then beams up), **$A5 = Dr. Wily** (drops in at the end of the Cossack 4 scene). Cossack himself is the fleeing Cossack Catcher (3D: type $92, sub $76 on its way down). |
| `39:1725` L_90C7 | (no name) | This is the **"Wily escapes in his saucer" scene** between Cossack 4 and the Wily castle map: a blue saucer in a starfield, with Wily popping out of the dome. |
| `35:2252` type $C4 "likely the Wily Capsule"; `35:1174` type $BC "likely the Wily Machine" | likely | Confirmed by runs. $BB/$BC/$C0/$27 = Wily Machine 4 on stage $0E screen $0B. $C4 = Wily Capsule on stage $0F screen 6. |
| `35:2173` type $C3 "teleport-beam sequencer" | (no stage named) | Placed only in **Wily 1** ($0C), on screens $0D and $0E. Its script table base is indexed by `screen - $0D`. It spawns type $60 sub $11 "beams" flagged solid ($92), so they behave as appearing platforms (an appearing-block section) **[?]** (seen only in code, not on screen). |
| `39:525` L_83E8, the Wily map's first hold | 256+256 frames like the Cossack map | The code loads **A**, not X, before one of the `frame_wait_x` calls. The real length of that hold therefore depends on X left over from earlier code **[?]**. In the run, the Wily map took about 1,100 frames from fade-in to stage load. |
| `mm6_crossover4.c` `sections()` / `nscreens(0) = 0` | Screens are the running total of section lengths, and a $00 descriptor takes 0 screens | MM4 does not give screens to sections by running total. The camera moves forward screen by screen through the next section. A **$00 descriptor ends the walk.** Sections listed after it are reached only by warp, and the warp names an explicit screen. Example: in Cossack 4, the running total puts section 12 at screens 20-21, but the warp table sends the player to screens $15-$16 (21-22). This only matters for stages with $00 descriptors in the middle of the list, which are Cossack 4 and Wily 3 (see §6.2). |
| DATA_REFERENCE.md "$AA fortress progress (low nibble Cossack, high Wily)" | correct | The bit for stage s is `$FCBF[s & 7]`, a fixed-bank power-of-two table. Cossack 1-4 are bits 0-3 and Wily 1-4 are bits 4-7. `$AA == $0F` means all four Cossack stages are done. `$AA == $7F` means Wily 1-3 are done (only Wily 4 is left). |
| Boss names | Comments use generic names ("machine boss", "wall boss") | Mapping by stage, from runs: C1 Mothraya (type $87), C2 Square Machine ($95), C3 Cockroach Twin ($9E, which becomes $49 and then $A2), C4 Cossack Catcher ($92), W1 Metall Daddy ($A6), W2 Tako Trash ($AB), W3 Wily Machine 4 ($BC → $C0 → $27), W4 Wily Capsule ($C4 → $CB). The type ids are certain. The C1 and C3 names are confirmed only by how the bosses look on screen **[?]**. |

---

## 1. Stage data

### 1.1 Stage ids, banks, rooms, checkpoints

All eight stages use the ordinary MM4 stage format (R1 layout: metatiles $A000, blocks $A500,
screens $A900, spawns $B100-$B300, screen→layout $B500, sections $B530, warps $B540, palettes
$B550/$B590, CHR streams $B560, doors $B570). The converter already reads this format.

In the section ranges below, screens are given as the engine really walks them. Descriptor bits
work as in the RM stages:

- low nibble = screens - 1
- $20 = horizontal
- $40/$80 = vertical down/up
- $10 = boss door

Stage music comes from `$3E:$C85B[stage]`.

| id | Stage | Bank | Music | Sections → screens (boss door pair last) | Boss room screen | Boss (type) | Checkpoint 1 (`$C88B` trigger screen; `$C8A7` restart) |
|---|---|---|---|---|---|---|---|
| $08 | Cossack 1 | $28 | $08 | s0 0-5 (horizontal), s1 6 (vertical), s2 7-12, s3 13-14 (vertical), s4 15, s5 16, s6 17 (door/corridor), s7 18 (boss) | $12 | $87 Mothraya (+ parts $88/$89) | trigger at screen 7; restart screen 7, section 2 |
| $09 | Cossack 2 | $29 | $08 | s0 0-1, s1 2-6, s2 7-8, s3 9-11, s4 12, s5 13, s6 14, s7 15 corridor, s8 16 boss; s9 $00 ends | $10 | $95 Square Machine (+ $96 ×2, $99 ×8) | screen 9; section 3 |
| $0A | Cossack 3 | $2A | $15 | s0 0-6 (horizontal, **autoscroll**), s1 7 (vertical up), s2 8-14, s3 15 corridor, s4 16 boss; s5 $00 | $10 | $9E Cockroach Twin (+ collapsing floor $45 ×2) | screen 8; section 2 |
| $0B | Cossack 4 | $2B | $15 | s0 0-2, s1 3-5, s2 6, s3 7-9, s4 10, s5 11, s6 12-14, s7 15, s8 16-17, s9 18 corridor, s10 19 boss; s11 $00; **s12 = screens $15-$16, a side detour reached only by warp** | $13 | $92 Cossack Catcher (+ $93, $01 sub $83) | screen $10; section 8 |
| $0C | Wily 1 | $2C | $09 | s0 0-2 (vertical up), s1 3-7, s2 8 (down), s3 9-12, s4 13-14 (up), s5 15-18, s6 19 corridor, s7 20 boss | $14 | $A6 Metall Daddy (+ $67) | screen 8; section 2 |
| $0D | Wily 2 | $2D | $09 | s0 0-2, s1 3-4, s2 5-7, s3 8, s4 9, s5 10-13, s6 14, s7 15, s8 16, s9 17-19, s10 20 corridor, s11 21 boss | $15 | $AB Tako Trash (+ $AC, $AF circuit platforms ×2) | screen $0A; section 5 |
| $0E | Wily 3 | $2E | $16 | s0-s4 = screens 0-4 (single vertical screens), s5 = 5 ($30, teleporter pad), s6 $00, s7 6-7, s8 8, **s9 9 = refight hub**, s10 $0A arena, s11 $0B **Wily Machine**, s12 $0C, s13 $0D arena, s14 $00, s15 → arena $0E **[?]** | $0B (machine); arenas $0A/$0D/$0E | 8 RM refights ($B8 shells), then $BB/$BC Wily Machine 4 | screen 9 = hub (section 9, art 0, palette set 6) |
| $0F | Wily 4 | $2F | $16 | s0 0-1 (vertical down), s1 2-5, s2 6 ($30, capsule room), s3 7 ($40, the final-cutscene room), s4 $00 | 6 | $C4 Wily Capsule | none |

Other notes on the table:

- **C1 wind:** C1 also has type $B4 objects ×8 on screens 8-$0C (wind/snow blowers **[?]**).
- **C4 detour:** the warps for Cossack 4 are 2B:$B540 (screen 5 going down → section 12, screen $15) and
  screen $16 going right → section 6, screen $0C. Its enemies sit on screens $15/$16.
- **W3 entry warp:** the only warp in Wily 3 is screen 5 going down → section 4, screen 6. The pad on
  screen 5 (spawn at x $50, y $34) moves the player into the screen 6-7 shaft, which leads down to
  the hub.
- **Spawn commands:** the hub has spawn commands $DE/$DF on screen 9 (palette / pal-anim
  commands, ≥ $C0).
- **W4 contents:** six type $9C enemies on screens 3-5, and the capsule spawn at screen 6, (x $80, y $80).

Checkpoints:

- Only one mid-stage checkpoint exists per fortress stage. The second one in `$C88B` is
  "none" for $08-$0D.
- **W3:** stage $0E indexes past the end of the 16-entry `$C88B` row, so its checkpoint triggers at
  screen 9. Its `$C8A7` restart entry is screen 9 / section 9 / art 0 / palette set 6. Dying
  in a refight or in the Wily Machine room therefore restarts at the hub.
- **W4:** stage $0F has no checkpoint. A death in the capsule fight restarts at screen 0.

Visual sets: the checkpoint restart art ids are $4E-$53 for C1-W2, from the `$C8A7` entries. These
are entries in the bank $28 visual-set directory ($B800/$B870), the same as for the RM stages.
Sections pick CHR through the per-section streams at $B560 (bank $29 $B800/$B860).

### 1.2 How each endgame stage is reached

| From | To | Path |
|---|---|---|
| Stage select, all 8 RMs beaten (`$A9 == $FF`) | Cossack map → C1 | The centre cell (value 8, 39:$8870) unlocks. On the first visit, the all-beaten reveal 39:L_82FF plays (§5.1). Choosing the cell runs 39:L_80FE. Because `$AA < $0F`, it goes to the Cossack map first entry 39:L_8107 (§5.2), which ends with `stage_id = next node + 8`. |
| C1/C2/C3 clear | Cossack map return → next C stage | The stage-end handler 39:L_8C85 sets the `$AA` bit. With `$AA` below $0F it jumps to 39:L_833C (§5.2b). |
| C4 clear | Rescue scene → saucer scene → Wily map → W1 | The C4 boss starts the in-stage scene (§5.3). Its last message sets state $08. The stage-end handler sets bit 3, so `$AA == $0F`, and runs 39:L_90C7 (§5.4). That scene ends by jumping to 39:L_83E8 (§5.5). |
| W1/W2/W3 clear | Wily map → next W stage | Stage-end: `$AA > $0F` → 39:L_83E8, then `stage = node + 8`. From W3 the map shows the larger skull-castle sprite set, because `$AA == $7F`. |
| Stage select centre after a reset or a continue | Cossack map or Wily map | 39:L_80FE: `$AA >= $0F` → Wily map, else Cossack map. The map then draws the path from the cleared bits. |
| W4 Capsule beaten | Final cutscene (state $12) → ending (state $13 → 1B:$8003) | §5.7 and §5.8. |

Fortress stages never pass through the robot-master intro (39:L_8F93) or the weapon-get screen.
The stage-end handler sends only stages < 8 to the weapon-get screen at 39:$8CBC.

### 1.3 Engine code keyed on the stage id (endgame only)

| Site | Stage | Effect |
|---|---|---|
| GL: L_C541 stage entry | $0E | At camera screen 9 with `$AC == $FF`: copies the `$3E:$C92B` nametable packets (the opened exit area) and spawns the exit pad $B3 sub $73 (shape $1C) in slot $17 at (x $80, y $44). |
| GL: around 1542 (L_CF6x, section/stage load) | $08 | Clears `weather_split_y` (the snow split is set per frame instead, see the next row). |
| GL:310 L_C6F3 main loop | $08 | `weather_split_y = $90` (snowfall split) while camera screen < 6, else 0. |
| GL:620 L_C98F | $0A | Cossack 3 autoscroll (§2.3). |
| GL: `$C87B` per-stage split table | all | Sets `weather_split_y` at entry. |
| NT:689 `section_warp_load` ($E5C8) | camera screens $0A/$0D/$0E (in practice only stage $0E uses them) | After a warp, it loads the layout id `$3F:$E67A[$AB]` onto the arena screen through `stage_load_screen`. Each refight arena takes the look of the boss chosen at its hub pad. Layouts $27-$2E are kept in the Wily 3 bank for this. |
| TC:1113 L_D5DA | $08 | Solid tiles check the breakable-block bitmap at $0680, so C1 has breakable blocks. |
| TC:1242 L_D661 | $0E | On screen 9 with `$AC == $FF`, four positions ($3E:$D696, 2-byte entries) become solid: a **bridge to the exit pad appears**. |
| TC: L_D5E6 | game_mode $05 | Clamps to a scroll boundary. Which endgame scene sets mode 5 is unknown **[?]**. |
| EC: around $DD5E (stage whiteout table) | $0E screen $0B | Special handling in the Wily Machine room **[?]** (not traced). |
| SY: L_FD9C | $0F | Uses death sound $45 instead of $11 (the Capsule stage's own death sound **[?]**, possibly the explosion of the final room). |
| 3A:$833A | $0B screen $13 | Enemy HP never drops below 2: Cossack Catcher cannot die. It runs the flee script at 2 HP instead (§5.3). |
| 3B: around 1086 | $0C | A swimming enemy ignores the water line on stage $0C (Wily 1 water section **[?]**). |
| 3C:393, 2476, 2584, 2636 | $08 | **Wind** (§2.1). |
| 3C:945 (state $0A teleport-in) | $0E | The hub arrival position for the teleport-in is x $68. |
| 3C:1064 (state $0B victory) | ≥ $08 | Fortress victory has no walk to the centre and no jump: the player teleports out (state $08) once standing. |
| 3C:1516 L_8B38 | $0E | Behind-BG zones: the player is drawn behind the BG near 11 points ($3C:$8C28/$8C33/$8C3E = screen/X/Y), which are the teleporter pad frames. The 11th point counts only once `$AC == $FF`. |
| 3C:3074 | $0E screen $0B | After the pause menu, the palette restore is special-cased while the Wily Machine (slot $16) is alive, because the machine owns BG palettes. |
| 35:1721 (L_AE7C 16-way burst) | $0F | Burst fragments fly at double speed on the final stage. |
| 35:1784 (type $77 boss defeat) | ≥ $08 | On a fortress stage, the beaten refight boss turns into an exit pad instead of ending the stage (§2.6). |
| 35: type $B8 intro shell | ≥ $08 | The boss is chosen by `$35:$A8D4[$AB]` (pad → boss), not by stage id. |

---

## 2. Set pieces and special objects per stage

The MM4 converter (`mm6_crossover4.c`) already handles these for stages 0-7:

- section/screen layout
- CHR streams
- palettes and pal-anim
- spawn commands ≥ $C0
- the boss door pair
- 2 checkpoints

Below is only what is new in the endgame.

### 2.1 Cossack 1 ($08): snowfield split, wind, breakable blocks

- **Snow split:** `weather_split_y = $90` on screens 0-5 (GL: L_C6F3). It is the same IRQ weather split as Toad
  Man's rain or Pharaoh's quicksand, and it scrolls the lower band (snow drift) separately **[?]**
  (see ENGINE.md, weather split). `mm6_layer4.c` already does mod-written splits and can take this.
- **Wind:**
  - The wind lives in the player code in bank $3C:
    - L_82C8 sets `$A4 = $B0` when a falling player is on a wind-region tile, $B0.
    - L_92CF derives the push from the stage rules.
    - L_938F decays carried momentum every 4 frames (`$A7:$A8` reduced by `$A5:$A6`).
    - L_93DB builds momentum every 2 frames, capped at walk speed, while walking with the wind.
  - Wind direction is carried in `$A3`.
  - MM6 has no equivalent, so this is a new player hook (horizontal push, the same kind as
    Toad Man's sewer current, which uses the same L_92CF switch).
- **Breakable blocks:** TC: L_D5DA plus the $0680 bitmap. These are like Ring/Dust blocks. Check whether the
  converter's Dust-block path (`s == 5`) can be reused by keying it on a flag instead of the stage.
- **Type $B4 ×8** on screens 8-$0C, and type $62 (sub $94) repeated on screens 8-$0C. These are ordinary
  enemies / generators for the enemy port **[?]**.
- **Boss Mothraya ($87):** a large orange machine drawn in the BG. It hovers and slams the floor, and uses
  IRQ mode 3 **[?]** (mode seen in code, not checked frame by frame). Its death transform is
  $29 victory.

### 2.2 Cossack 2 ($09)

- **Boss Square Machine ($95):**
  - It is a square frame drawn in the BG that drifts around the room, with IRQ mode 7 and the layer scroll in `$69/$6A`.
  - The two $96 drifters and eight $99 parts are sprites.
  - Death transform: $29.
- Apart from the boss, the stage uses only the ordinary RM-stage machinery (doors, vertical sections).

### 2.3 Cossack 3 ($0A): autoscroll

- **Scroll and push:**
  - GL:620 L_C98F runs while `$2E > 0` or `camera_x_lo != 0` on stage $0A.
  - The camera moves 1 px every other frame (0.5 px/f).
  - The player is pushed to stay within camera $10..$F0, and the left edge is a wall.
- **When it stops:** in practice the autoscroll covers section 0 (screens 0-6) and ends when the vertical
  section 1 starts **[?]**. The exact stop condition is the `$2E` count; the code that sets it was not traced.
- **MM6 support:** MM6 has autoscroll in its own stages, but the crossover has none for MM4. This needs a camera
  hook. The MM5 crossover's train stage (`mm6_train5.c`) may already have a usable camera driver.
- **Boss Cockroach Twin:**
  - It is built as a 3-part chain: $9E (bank $38, boss meter = HP + $0E), then $49 (handoff, spawns $A2 at
    screen $11, x $18, y $C0, 14 HP), then $A2, whose death transform is $4A (fanfare, state $0B).
  - Two collapsing floors, type $45, drop the player into a spike pit. Their nametable record is 35:$B480.
  - Seen on screen as a ceiling crawler over spikes with small platforms.

### 2.4 Cossack 4 ($0B): the detour, Cossack Catcher, and the rescue scene

- **Detour:** a 2-screen side room, section 12 (screens $15-$16), reached by the warp at screen 5 going down. Its exit
  warp at screen $16 going right returns the player to screen $0C. The converter's `sections()` gives
  this section the wrong screens (§6.2).
- **Cossack Catcher (3D: type $92 at $B65D):**
  - **Intro:**
    - redraws screen $14 progressively (`$1C/$1B`);
    - IRQ mode 6, split line $90;
    - palette fade-in from 3D:$BA60, one step every 16 frames;
    - meter fill.
  - **Fight:**
    - The boss body is BG-drawn and driven by `scroll_y` and `$69/$6A`. Body sprites sit in slots $15-$17.
    - A grab puts the player in state $0C (−6 HP).
  - **Defeat / flee:**
    - At 2 HP (forced by 3A:$833A) with player state < 2, it runs L_B94C:
      - meters off;
      - palettes restored ($BA60/$BA68);
      - player state $0D (the scripted walk), with `$04F8 = 60` and facing set;
      - behaviour PC set to the flee script at $B9F3.
    - The flee script:
      - climbs to y $2F and centres on x $C0;
      - leaves mode 6;
      - waits for sub $76;
      - drops to y $80 drifting left, then does `INC $6C` to signal the scene.
  - The rest of the scene is §5.3. **The stage has no victory pose.** It ends when dialogue message 2
    sets player state $08 (teleport out).
- **IRQ mode 8, the text window:** the scene uses mode 8 with its split at $B8 for a 2-row text box at the bottom
  of the screen. Text goes to nametable $2844/$2884 (§5.3).

### 2.5 Wily 1 ($0C) and Wily 2 ($0D)

- **Wily 1:**
  - Mostly ordinary sections, plus a water section (3B: around 1086).
  - Screens $0D/$0E have the **$C3 beam sequencer**, which spawns solid beams in a scripted, looping order:
    - The script is 35:$B4C3 (base by screen) with 3-byte (Y, X, flag) records at $B4C5.
    - Sound $39 plays as each beam appears.
    - The sequencer waits 180 frames before the first beam, and pauses 61 frames between beams.
    - In effect it is an appearing-block puzzle **[?]**. The crossover needs a set-piece driver for it (MM3's appearing
      blocks in `mm6_set3.c` are the closest model).
  - Boss Metall Daddy ($A6) uses IRQ mode 9, a screen quake; death transform $29.
- **Wily 2:** an ordinary layout. Boss Tako Trash ($AB) comes with $AC and two type $AF moving
  "circuit" platforms. Tako Trash is drawn partly in the BG **[?]** (IRQ mode not traced).

### 2.6 Wily 3 ($0E): the teleporter hub and the refights

This is MM4's version of the refight capsule room. Unlike MM3's Wily 4 hub (WILY3_DESIGN.md), it is
**inside one stage**. The hub, three arena screens, and the Wily Machine room are all screens of
stage $0E, linked by teleporter pads rather than by scrolling.

1. **Approach:** screens 0-4 are single-screen vertical sections. The pad on screen 5 takes the player
   to the shaft at screens 6-7, which leads to the hub.
2. **The hub, screen 9 (section 9):**
   - The hub has nine pads, all type $B3 sub $73, spawn code $74; the hub spawn list starts at index $17.
   - Eight are boss pads, at x $20/$70/$90/$E0 and y $44/$84/$C4.
   - The ninth is the exit pad at (x $80, y $44). It is not in the spawn list; it is added by code once `$AC == $FF` (GL: L_C541 / 3C: L_8AF7).
   - The pad position list is 35:$A7E7 (9 Y,X pairs, exit last).
   - Pad → boss is `35:$A8D4[pad]`, read from the ROM:

     | Pad position | Boss |
     |---|---|
     | left column, top | Drill Man |
     | left column, middle | Bright Man |
     | left column, bottom | Skull Man |
     | bottom row, x $70 | Dive Man |
     | bottom row, x $90 | Toad Man |
     | right column, top | Pharaoh Man |
     | right column, middle | Ring Man |
     | right column, bottom | Dust Man |

   - Boss → real type is `35:$A8BC[boss]`, the same RM types as in MM4_BOSSES.md.
3. **Stepping on a pad:**
   - Pad behaviour, 35:$A797: a grounded player standing on it gets player state $0F, is snapped
     to the pad, and switches to sub $32 (beam).
   - On screen 9 the pad records `$0149 = spawn index` and `$AB = pad index`.
4. **Transit:**
   - State $0F (3C: L_8A70) waits for anim frame 4, then fades out and clears entities.
   - It then looks up the destination by section: tables 3C:$8B8D (screen), $8BA3 (section), $8BB9 (X), $8BC7 (Y).
   - Destination screen value $0A means an arena: the destination comes from entry `$AB + $0E` instead,
     so different pads lead to different arena screens ($0A, $0D or $0E).
   - The exit pad (`$AB == 8`) goes to entry 11 = screen $0B, the Wily Machine room.
   - `section_warp_load` (NT: $E5C8) draws the screen, then swaps in arena layout `$E67A[$AB]` on screens $0A/$0D/$0E.
   - Then state $0A (teleport in), fade in, music $16.
5. **Refight:**
   - Each arena has a type $B8 intro shell (35:$A7F9), spawn code $79 at (x $D8, y 0).
   - The shell picks the boss from `$A8D4[$AB]`, freezes the player, then leaps in and poses.
   - The meter fills one step every 8 frames (sfx $29) up to 28. The shell then becomes the real RM type with 28 HP.
   - The music during the refight was not traced **[?]**.
6. **Refight won:**
   - The RM's death goes through type $77 (35:$AFD4). On a fortress stage it plays the 16-way burst, drops a large energy pickup (type $C6 sub $1A), and
     **turns itself into an exit pad** (type $B3 sub $73) at (x $20, y $B4) in the arena.
   - The new pad's spawn index is `$0149`. Its bit in `entity_timer_bitmask` is set, so the used hub pad does not respawn.
   - It sets `$AC |= $FCBF[$AB]`.
   - Riding that pad goes back to the hub. Hub arrival (3C: L_8AF7) places the player at the pad they left from
     (3C:$8BD5/$8BDD by `$AB`).
7. **All 8 won (`$AC == $FF`):**
   - Arrival at the hub draws 3C:$8BE5 nametable packets and spawns the exit pad at ($80, $44).
   - TC: L_D661 makes four bridge tiles solid so the player can reach it.
   - The behind-BG zone list gains its 11th point.
   - The exit pad leads to screen $0B.
8. **Wily Machine room, screen $0B:**
   - Contents: type $BB, $BC phase 1 (35:$AA52), two type $01 sub $A0 objects (parts/blockers **[?]**).
   - **Phase 1 ($BC):**
     - The body is BG-drawn: it redraws screen $0C progressively, IRQ mode 9, split at $C0.
     - It descends with its parts (slots $14/$15/$17), then fills the meter.
     - It bobs and fires 3-shot volleys of type $BF. The volley intervals are at $AEDC.
     - The front shield opens at the top of each bob.
   - **Phase change (type $C0, $AC41):**
     - It stamps two damage strips into the nametable (35:$AEDF) and spawns explosions.
     - It shows the inner machine with a **second health bar**, then patrols x $50-$90.
   - **Defeat (type $27, $ADD6):**
     - The wreck sinks slowly and spews explosions.
     - At y $88 it resets the scroll and clears slots 8-$17.
     - The escape pod (sub $97) climbs off the top during the 16-way burst.
     - Then the victory fanfare ($0C) and player state $0B, which on a fortress stage becomes a teleport out.
     - That clears W3 and sets `$AA = $7F`.
9. **What `$AC` is:** the refight bitmask, `boss_rush_clear`. It is cleared by GL: L_C846 on game over and on stage clear. It is **not**
   cleared by a death inside the stage, so refights won earlier stay won after a death at the hub checkpoint **[?]**
   (inferred from L_C846 being the only clear site found).

### 2.7 Wily 4 ($0F): the Wily Capsule and the final room

- Screens 0-1 are a descending shaft and screens 2-5 a corridor with six $9C enemies. Screen 6 is the capsule
  room and screen 7 is the final-cutscene room.
- **Wily Capsule ($C4, 35:$B4EB):**
  - Freeze-gated meter fill, then a loop:
    - It teleports to one of 16 spots (35:$B8AA picks → $B890 Y,X pairs).
    - It picks a formation ($B8BA) and fires a type $C5 core shot ($B8A0) plus three type $4D orbs ($B8C2 records, $B916 variants).
    - It stays visible a random time ($B912), vanishes for a random time ($B914), and repeats.
  - All of these are sprites; the room itself is static.
- **Capsule defeat ($C4 → $CB, 35:$B697):**
  1. 16-way burst at double speed (stage $0F). The wreck (sub $19) climbs off the top at 4 px/f.
  2. Then it **redraws screen 7** into the other nametable (`$1C = 7`, `$1B = $80`). Screen 7 is never scrolled to; it is drawn in place.
  3. It waits until slots 5-$16 are empty and the player is in a state below 3.
  4. It then sets **player state $12** and continues with the final cutscene (§5.7).
- Seen in the run (capsule killed by cheat):
  - Frames 3000-3240: burst on a black screen.
  - Frame 3300: the screen 7 room (Wily's lab, with the computer bank) appears dim and fades up.

---

## 4. Flow: deaths, game over, passwords, ending

### 4.1 Progress variables

| Address | Name | Meaning |
|---|---|---|
| $A9 | `bosses_beaten` | RM bits; `$FF` unlocks the centre |
| $AA | `fortress_progress` | Bit `$FCBF[stage & 7]`: bits 0-3 = C1-C4, bits 4-7 = W1-W4. `$0F` = Cossack done (saucer scene, then the Wily map); `$7F` = only W4 left. |
| $AB | `boss_rush_pad_idx` | Hub pad last used (0-7 boss, 8 exit) |
| $AC | `boss_rush_clear` | Refight bitmask (`$FF` = exit open) |
| $0147 | `resume_stage` | Set to the current stage on each transition (GL: L_C7F6); continue uses it |
| $0149 | `teleport_pad_id` | Spawn index of the pad used (the arena's exit pad inherits it) |
| $0148 | `ceremony_timer` | Victory delay; $FF from type $29/$27/$77 |
| $1F | checkpoint index | Reset to 0 on stage clear / game over |
| $6C / $6D | scene message / cursor | C4 dialogue handshake (§5.3) |
| $0100 | spawn bitmap | Cleared with `$AC` by GL: L_C846 |

### 4.2 After each boss

- **C1, C2, W1, W2:** the boss's death transform is type $29 (35:$A8EE):
  1. BG palettes 1-3 go black and slots 8-$16 are cleared.
  2. Sprite palette 0 strobes for 144 frames.
  3. The split and scroll are reset.
  4. Fanfare $0C, `ceremony_timer = $FF`, then player state $0B.
  5. Fortress stages skip the walk: once the player stands, state $08 teleports out (3C: L_865D: sub $32, sfx $41,
     accelerating from anim frame 4, `transition_timer = $78`).
  6. GL: L_C7F6 → L_C822 → 39:$8003 → L_8C85 sets the `$AA` bit and routes to the map.
- **C3:** $9E → $49 → $A2 → $4A (fanfare, state $0B), then the same as above.
- **C4:** no victory. The scene ends in state $08 (§5.3), then the stage-end handler runs, then the saucer scene (`$AA == $0F`).
- **W3:** $77 per refight (an exit pad, not a stage end). After the machine, $27 → state $0B → teleport-out → Wily map.
- **W4:** $CB → state $12 → state $13 → ending. The stage-end handler never runs for W4.
- No weapon-get and no password screen after any fortress boss. Only RM stages reach the password screen L_8E78.

### 4.3 Death

- State $07 with lives left re-enters the same stage at the current checkpoint `$1F` (GL: L_C7F6).
- Energy is refilled at stage entry (GL: L_C541).
- `$AA` is kept. `$AC` is kept [?] (§2.6 item 9).
- Restart points:
  - W3 restarts at the hub, screen 9.
  - W4 restarts at screen 0.
  - Each C/W stage restarts at screen 0 or its one checkpoint.

### 4.4 Game over and continue

- **Entry:** player state $07 with no lives goes to GL: L_C822 (`$1F = 0`), then 39:$8003, then L_8C85. With `player_state == 7` it runs
  39: L_8EF7.
- **Game over screen:**
  - lives = 2;
  - text set 4, jingle $0E;
  - the **password** is shown (encoder L_9886);
  - 256-frame hold, then music $0D;
  - `stage_id = resume_stage`.
- **Menu on fortress stages (≥ 8):** **CONTINUE only** (text block 2, cursor at y $B7). Continue refills the
  owned meters (L_8EDE: $9C) and re-enters **the same fortress stage from its start** (`$1F = 0`).
  - It does not go back to the map.
  - `$AC` is cleared by L_C846, so W3's refights restart after a game over.
- **Menu on RM stages:** CONTINUE / STAGE SELECT.
- This matches the crossover rule "continue resumes the stage reached".

### 4.5 Passwords

- Decoder 39: L_9672, encoder L_9886.
- The password holds the RM bits and items only. Applying a password writes `$A9`, and **`$AA` from scratch** (bank39:2331-2333), so fortress progress is lost.
  A password taken at a fortress game over therefore returns the player to stage select with the centre open, and the
  game restarts at Cossack 1.
- MM6's own password also has no fortress progress (FORTRESS_FLOW.md), so this matches. The
  crossover save must store `$AA`-equivalent progress itself (§6.6).

### 4.6 Ending

- Player state $13, set by the Capsule's final script at 35:$B87F, with `transition_timer = $78`.
- GL: L_C7F6 → L_C83C → bank $1B $8003.
- The ending never returns: the finale loops until reset (§5.8).

---

## 5. Cutscenes, in play order

| # | Scene | Bank / entry | Trigger |
|---|---|---|---|
| 5.1 | Stage select reveal of the centre | 39: L_82FF | Stage select with `$A9 == $FF` |
| 5.2 | Cossack castle map (first, with storm / return) | 39: L_8107 / L_833C | Centre chosen with `$AA < $0F`; C1-C3 clears |
| 5.3 | Cossack 4 rescue scene (Proto Man, Kalinka, Cossack, Wily) | in-stage: 3D $92 flee, 3C states $0D/$0E, 35 $A3/$A4/$A5 | Cossack Catcher at 2 HP |
| 5.4 | Wily escapes in his saucer | 39: L_90C7 | Stage-end with `$AA == $0F` |
| 5.5 | Wily castle map | 39: L_83E8 | After 5.4; W1-W3 clears; centre with `$AA >= $0F` |
| 5.6 | Wily 1-3 stage ends | type $29 / $27, 3C state $0B/$08 | Boss beaten |
| 5.7 | Wily Capsule defeat and final cutscene (Wily begs, escapes) | 35: $CB ($B697), 3C state $12 | Capsule beaten |
| 5.8 | Ending and credits | 1B:$8003 | Player state $13 |

### 5.1 Stage select → Cossack (39: L_82FF, called from L_809D)

1. When the stage-select screen comes up with `$A9 == $FF`, the centre portrait does a **40-frame flash**:
   sprite palette 0 is swapped from 39:$889F every 4 frames.
2. The centre sprite then becomes Cossack's face (OAM from 39:$88D7), and the nametable is patched from
   39:$887D.
3. In the run, the centre showed a "Dr." emblem and then Cossack's face.
4. Choosing the centre goes to L_80FE → L_8107 (no RM intro).

### 5.2 Cossack castle map

**(a) First entry, 39: L_8107.** In the run this took about 1,250 frames from the choice to C1's fade-in.

1. Fade out. Visual set $3E, pseudo-stage `stage_id = $12` (bank $32), `$2A = 0` (screen 0 of the map
   pseudo-stage). Stream 32 columns, one per frame.
2. Copy the approach sprites ($A0 bytes of OAM from 39:$88F7). Music stop ($F0).
3. **Storm**, 96 frames in the dark. Every 32 frames, 3 lightning frames use the lit palette set
   (+$10 from 39:$87EE), with THUNDER sfx $1C at each flash.
4. The map palette (39:$87CE) is loaded into the fade target. Sprites from OAM $30 on are hidden. Fade in.
5. Music $3C (Cossack map). Hold 256 + 256 frames.
6. L_821A **castle blink**: 6 blinks × 10 frames, sprite palette 0 from $889F.
7. Path palette (L_87AE). Castle-door sprites from 39:$8997. `oam_cursor = $50`.
8. L_8627 draws the cleared path from `$AA & $0F`: dot lists via 39:$8B53/$8B5B.
9. L_86B7: 180-frame wait (START skips it) while the current-node marker blinks every 8 frames
   (records 39:$86FC, tiles $871C).
10. `stage_id = next node + 8`. L_866B draws the next leg dot by dot: sfx $1D, 4 frames per dot.
11. Wait 240 frames, then RTS. The stage loads.

**(b) Return after C1-C3, 39: L_833C.** Same as (a) without the storm and with $30 bytes of
sprites:

- music $3C, 256 + 256 hold;
- blink;
- path;
- 180-frame wait, then the next leg, then 180 frames.

### 5.3 Cossack 4: the rescue scene (in-stage, about 1,200 frames)

Everything runs in the boss room on screen $13 with the normal entity engine. The steps below are
in order, as seen in the run.

1. **Catcher flees** (§2.4). Player state $0D (3C:$8895) walks the player to x $2C. When `$04F8`
   (60 frames) has counted down, the state spawns **Proto Man** ($A4 sub $78) in slot $13 at
   (x $D8, y 0).
2. **Proto Man** (35:$A9B6):
   - He drops to y $84 carrying Kalinka (sub $79).
   - After a 60-frame delay he spawns **Kalinka** ($A3 sub $74) in slot $14 at ($C8, $84).
   - He poses for 60 frames, switches to sub $78, and flies up, accelerating by +$40 sub-px per frame, until he
     is gone.
3. **Kalinka** (35:$A971):
   - She waits out her entrance delay, then walks left to x $88.
   - She sets **IRQ mode 8, split line $B8** (the text box).
   - She sets `$6C = $6D = 0` and switches the player to **state $0E (dialogue)**.
   - She faces right when `$6C == 1`.
4. **Dialogue engine** (3C:$891A, state $0E):
   - Message `$6C` comes from the pointer pair 3C:$95F2/$95F5. It prints one character per frame to PPU
     $2844 (row 1) and $2884 (row 2), 24 columns.
   - Control codes:
     - $FD = new line.
     - $FE = wait for A or B with a blinking cursor (tile $2F at $28AF), then clear both rows.
     - Any other byte with bit 7 set ends the message and runs an action from 3C:$8A6A/$8A6D.
   - Each message's text and its action:

     | Message | Text | Action at the end |
     |---|---|---|
     | 0 | Kalinka begs Mega Man not to hurt her father: Wily took her hostage to force him | $89E5: slot $17 (Cossack) switches to sub $76 and is launched up (yvel $02.D4). He drops back down next to Kalinka. |
     | 1 | Cossack and Kalinka reunite; Cossack asks Mega Man's forgiveness | $8A04: waits for slot $16 sub $6E, then **blacks out BG palettes 1-3** (the room goes dark; seen as an explosion flash), spawns **Wily** ($A5 sub $78) in slot $16 at (x $68, y 0), and type $3C (explosion spawner) in slot $15 |
     | 2 | Wily calls Cossack a traitor and threatens Mega Man | $8A5B: player state $08 (teleport out), timer 1 |

   - Wily drop-in (35:$A000): he lands at y $A4, switches to sub $71, sets `$6D = 0`, and does `INC $6C` to start message 2.
5. Pacing: each $FE waits for a button. In the headless run, A was pressed every 90 frames from frame 4,500. Proto
   Man arrived at about frame 4,250, and the teleport-out came at about 5,450.

### 5.4 Wily escapes in his saucer (39: L_90C7, about 900 frames)

1. Fade out. Visual set $40, pseudo-stage $12 with `$2A = 1` (map pseudo-stage screen 1), palette
   39:$9391.
2. Slot 0 is the saucer: the player entity with sub $8A, at x $80, y $F0. Star sprites go to OAM
   (39:$965E, $14 bytes). `MMC3_MIRRORING = 1`. Music stop. Fade in.
3. **Rise:** 1 px every other frame up to y $80 (about 224 frames), with whoosh sfx $40 every 8 px.
4. **Ride:**
   - The BG scrolls horizontally with acceleration: velocity `$47/$48`, acceleration `$46`, capped at 4 px/f.
   - Whoosh sfx every 16 frames.
   - The stars scroll at 2× through L_9254, a parallax effect.
   - The ride lasts as long as the `$45` counter, starting from 0, so 256 frames **[?]**.
   - At the end the scroll slows to a stop.
5. **Wily appears:**
   - The saucer switches to sub $8C.
   - Slot 1 (sub $8B, Wily) rises out of the dome until y $50.
   - 180-frame beat (L_9272).
   - He sinks back to y $80 and is removed.
6. **Leave:** saucer sub $8A for 60 frames, then sub $89 flies it off until `ent_type == 0`.
7. `JMP L_83E8` to the Wily map.

### 5.5 Wily castle map (39: L_83E8)

- **Setup:**
  - Visual set $3F, pseudo-stage $12, `$2A = 2`.
  - Palette 39:$880E.
  - Music $3B (Wily map).
- **Sequence:**
  1. Hold. The length is uncertain, see §0 **[?]**.
  2. Castle blink.
  3. Path palette 39:$882E.
  4. Skull-castle sprites 39:$89DF: $2C bytes when `$AA == $7F` (the bigger final-approach set), else $1C bytes.
  5. `oam_cursor = $54`.
  6. Path from the high nibble of `$AA`, drawn from node 4.
  7. 180-frame wait, then the next leg, then 180 frames.
  8. `stage = node + 8` (Wily 1-4 = $0C-$0F).
- **The storm:** none, on either the first or a later visit.
- **In the run:** skull castle, hold, blink, path, then Wily 1 at about frame 7,500. The whole map took about 1,100 frames.

### 5.6 Wily 1-3 stage ends

- **W1 and W2:**
  - Type $29: strobe and fanfare, then a teleport-out with no walk.
  - Stage-end handler, then the Wily map.
- **W3:** the machine's $27 sequence (§2.6 item 8):
  - The pod flies off.
  - Fanfare and state $0B, then a teleport-out.
  - Then the Wily map with the final-approach sprites.
- No other scene.

### 5.7 Wily Capsule defeat → final cutscene (35:$B697 type $CB, player state $12)

In the run with a cheat kill at frame 3000, the ending started at about frame 4,440.

1. **Burst and redraw** (§2.7). Screen 7 is redrawn into nametable B, and `camera_x_hi = 2` shows it.
2. **Player into the scene:**
   - The player faces the wreck spot and goes to **state $12** (3C: drop in, then walk to x $3C).
   - Weapon slots are cleared, and all meters ($0130-$0132) are hidden.
3. **Fade-in:** once the player is at x $3C, the scene palette 35:$B924 fades in from black. One step of $10
   every 16 frames, 4 steps, written to both the BG palette and the fade target.
4. **Wily appears:**
   - Wily appears at (x $C0, y 0). Pal-anim program $AD starts.
   - **Five teleport beams** (type $60 sub $1D) spawn at 35:$B91A (Y) / $B91F (X): the lab's teleporters flashing **[?]**.
   - Wily then falls to the floor.
5. **Begging:**
   - When the player touches Wily, he switches to sub $1A (begging) and **jingle $46** plays.
   - Beat of 256 frames, counted on every other frame from 0, so about 512 frames **[?]**.
6. **Kneel:** sub $1B (kneeling), 60-frame beat, bow animation to phase $0C.
7. **Escape:**
   - Sub 0 for 60 frames, then sub $1E, the **escape craft**, at ($80, $27).
   - **Siren** for 150 frames: sfx $36 every 8 frames, and sprite palette 0 colour 0 strobes black/red ($0F/$16, every 16 frames).
8. **End:** the entity is removed. Player state $13 with `transition_timer = $78` (120 frames), then the
   ending.

In the run, the lab room (screen 7) was visible from frame 3,300 to frame 4,380. The cheat kill skipped
some of the wait for player contact. The ending fade-out came at frame 4,440.

### 5.8 Ending and credits (bank $1B, entry 2 at $8003, 1B: lines 16-795)

Frame numbers are from the run with the cheat kill (state $13 at about 4,380).

1. **Launch scene**, about frames 4,440-6,200:
   - Fade out. CHR set 0, visual set $4B, palette set 0 (1B:$8875 + $00).
   - Shows Wily's skull castle on a snowy mountain, with slot 1 an actor of type $60 sub $12.
   - Steps:
     1. Hold 180 frames.
     2. A small craft (sub $27, slot 2) rises with a sway (L_87C9, every 4 frames, 1 px) to y $20, drifts left to x $88, then floats off the top.
     3. The castle switches to sub $13 (rumble, sfx $28 every 32 frames) for 256 frames.
     4. A second object (sub $28) launches upward at 2 px/f.
     5. The castle switches to sub $14 until anim frame $3B, then sfx $37 and sub $15 (the explosion).
     6. 256 frames.
   - In the run: the castle flashes and a pink skull-shaped explosion cloud rises.
2. **Credits flight**, about frames 6,240-12,400:
   - Fade out. CHR set $0C, visual set $4C, palette set $20.
   - Mega Man (sub $25) drops in and lands at y $54, then switches to sub $23.
   - Clouds in slots 0 and 2 glide right at 8 px/f and are recycled by L_87A1.
   - The 11-screen backdrop is pre-streamed. `MMC3_MIRRORING = 0`. **Music $0B** (ending theme).
   - The flight runs with **IRQ split at line $60, game_mode $0A**. On even frames the split layer scrolls
     (`$69/$6A`, `$2A = 11` screens) and new columns stream in (L_882C). On odd frames the credits teletype runs (L_871F, script at 1B:$8AEE,
     PPU start 1B:$8AEC). The sky palette steps 20 times through L_86DB (triggers 1B:$8975/$8989, sets 1B:$899D).
   - Seen in the run: Mega Man rides on top of a long blue vehicle. The staff roles and names appear in its
     window panel. The sky goes day → dusk → night city → morning hills, and finally a sunrise (1B:$8A8D palette,
     $8AAD sprite overlay, caption strips 1B:$8E14/$8E1D). Rush and a companion run alongside near the end.
3. **Boss recap roll**, about frames 12,540-16,900:
   - After a music fade (sfx $F6) and a wait: CHR set 2, palette set $40, **music $13**.
   - For each of the 8 RMs:
     1. The stage's recap screen is drawn (ids 1B:$8C93).
     2. Its palette (1B:$8C53 + 8·n, shared row $8C4B) fades in, 10 frames per step.
     3. The RM's pose sprite is shown with a name plate: robot number, name, and designer credit, teletyped from 1B:$8E26/$8E2E.
   - The OAM block is 1B:$8BFB, and the plate swap strip is 1B:$8DE1.
   - Seen in the run: horizontal colour bands per boss, with "NO. 25 BRIGHT MAN" and the rest.
4. **Staff crawl**, about frames 16,920-18,600:
   - Music fade, then CHR set $0D, visual set $4D, palette set $60.
   - Starfield; `scroll_y` rises 1 px on even frames, so the names crawl up.
5. **Finale**, about frame 18,600 onward:
   - "PRESENTED BY CAPCOM" stays on the starfield.
   - A figure walks in from the right and launches six fireworks (tables 1B:$865F-$8671, music stop $F0, sfx $23).
   - This **loops forever** until reset.

The credit texts, recap plates and palettes all live in bank $1B and in the visual sets $4B-$4D. The
crossover must re-implement or replay them and must not copy them (§6.8).

---

## 6. Porting notes (what `src/mm6_crossover4.c` and `src/mm6_layer4.c` do not handle today)

### 6.1 Stage range and ids

- `mm6x4_frame(k)` and the loader use `s = k - 16` with a 0-7 range check (`mm6_crossover4.c:171/490/529`).
  `s_lay[8]` and `s_chr[8][8][$1000]` are sized for 8 stages.
- `mm6_layer4.c` accepts k 16-31 plus the Wily/Doc ids from the other games, and `s_probe[16]` covers k 16-31.
- The endgame needs MM4 stage ids $08-$0F. These are banks $28-$2F, which the existing reader already
  understands because they use the same format.
- Static CHR grows by 8 × 8 × 4 KB = 256 KB if the same `s_chr` layout is kept. Check the alias-set
  budget before committing to that (§6.7).

### 6.2 `sections()` rules break on the endgame stages

- **$00 descriptors:** the converter counts a $00 descriptor as 0 screens and gives screens by running total. MM4 ends the
  walk at $00 and places warp-only sections at the warp's explicit screen. The concrete failures:
  - **Cossack 4:** section 12 is really screens $15-$16 (warp destination), but the running total gives 20-21.
    Sections 11 and 13 are $00. The fix: take each warp-only section's first screen from the warp record (dest
    screen), not from the running total.
  - **Wily 3:** two $00 descriptors (s6 and s14). The arenas $0D/$0E and the hub are all reached by teleporter (player state $0F
    tables in bank $3C), not by warps in $B540. The converter's "reachable by next-entry bits and
    warps" walk will **not reach** the hub, arenas or machine room. Wily 3 needs a hand-written page plan
    (§6.5).
- **Boss door pair:** `build_stage` orders the boss door / corridor / boss room last by finding d1 and d1+1 with bit
  $10. That holds for C1-C4 and W1-W2 ($30 pairs). W3 has no door pair before the machine: its
  boss room is reached by pad. W4's capsule room is a single $30 section with no corridor before it.
- **Page budget:** `M4_MAX_PAGES` is 32. Every endgame stage fits (W2 is the longest at 22 screens). With the
  C4 detour, C4 reaches 22.

### 6.3 Set pieces the converter does not have

| Stage | Set piece | What is needed |
|---|---|---|
| C1 | Snow split (`$90`, screens 0-5) | A `MM6X4_SPLITS` entry or a layer ext owner |
| C1 | Wind regions (tile $B0, momentum `$A3-$A8`) | A new player push hook. The model is MM4 bank $3C L_92CF-L_9419 |
| C1 | Breakable blocks ($0680 bitmap) | Generalize the Dust-block path |
| C3 | Autoscroll 0.5 px/f with a player push and a left wall | Camera hook; reuse the MM5 train / MM6 autoscroll if possible |
| C3 | Collapsing floors over spikes (type $45, nametable record 35:$B480) | Boss-room set piece (part of the boss port) |
| C4 | Warp detour (screen 5 → $15, $16 → $0C) | Converter warp support with explicit screens |
| W1 | $C3 appearing-beam platforms (script 35:$B4C3) | Set-piece driver (like MM3 appearing blocks in `mm6_set3.c`) |
| W3 | Teleporter pads, hub, arena layout swap, bridge tiles, behind-BG zones, exit pad | §6.5 |
| W4 | Screen 7 drawn in place for the final cutscene | Scene code (§6.8) |

### 6.4 IRQ effects and BG-drawn bosses

Every Cossack boss and both Wily Machines draw their bodies in the BG and move them with the second
layer (`$69/$6A` and `scroll_y`) on an IRQ split. `mm6_layer4.c` already provides a second BG layer on MM6's IRQ
split, mod-written splits and ext owners. These are the needed modes:

| Boss | IRQ mode | Split | Notes |
|---|---|---|---|
| Mothraya (C1) | 3 **[?]** | — | Floor slam |
| Square Machine (C2) | 7 | — | The frame drifts in X/Y |
| Cossack Catcher (C4) | 6, then 8 for the text box | $90 / $B8 | Redraws screen $14; palette fade 3D:$BA60 |
| Metall Daddy (W1) | 9 | — | Quake |
| Tako Trash (W2) | **[?]** | — | |
| Wily Machine 4 (W3) | 9 | $C0 | Redraws screen $0C; damage strips 35:$AEDF |
| Capsule (W4) | none | — | Sprites only |

The text window of the C4 scene (mode 8, line $B8) is a split under a still playfield. MM6 has its own
dialogue boxes in its cutscenes, but this one sits inside a live stage.

### 6.5 Wily 3: the refight hub

**How MM4 does it:**

- One stage, with teleporter player state $0F and destination tables in bank $3C.
- The arena look is swapped per pad (`$E67A[$AB]`).
- The beaten boss becomes the return pad (type $77).
- An `$AC` bitmask, plus the exit pad and the bridge once it is $FF.

**What the crossover already has:** the MM3 crossover solved the same problem (`mm6_wily3h.c`):

- guest RMs in arenas;
- the `$F0 = 2` reload trick to jump to a page;
- refight bits in the save.

**Port plan:**

- Pages:
  - hub (screen 9);
  - one arena page per pad, or one shared arena page with the layout swapped per boss, as MM4 itself does;
  - the machine room (screen $0B).
- Approach shaft: screens 0-8 as a normal scrolling run, linked by the screen 5 pad.
- Pads (type $B3) become a mod object:
  - a grounded player on one starts the beam-out;
  - then a fade and a reload to the destination page;
  - then a beam-in at the pad's position (3C:$8BD5/$8BDD).
- Behind-BG zones (3C: L_8B38) can be dropped if pad frames are drawn as sprites **[?]**.
- `$AC` should be saved per the user's save rule (MM4 itself clears it on game over).

### 6.6 Flow differences from the MM2 and MM3 castles

| Point | MM4 | Notes for the crossover |
|---|---|---|
| Two castles | Cossack 1-4, then Wily 1-4. Two map screens (Cossack with a storm on the first visit, Wily) | Two castle-map scenes. Extend MM6's castle-map hook (3B:BB4C path) or use custom scenes (`mm6_scene2/3` model) |
| Between castles | In-stage rescue scene plus the saucer scene | Two new scenes (§6.8) |
| Fortress game over | CONTINUE only; same stage from its start; `$AC` cleared | Matches "continue resumes the stage reached" |
| Passwords | No fortress progress | Save must store `$AA` (8 bits) and `$AC` (8 bits); there is room in save v12+ **[?]** (check free bytes) |
| Energy | Refilled at every stage entry and continue | MM6's fortress carries energy over (FORTRESS_FLOW.md); decide per game, as with MM2/MM3 |
| Weapon get | None after fortress bosses | — |
| Victory | No walk to the centre; teleport out once standing | MM6 `$F0 = 1` path with the fortress flag |
| Last boss | Capsule → in-stage final cutscene → ending, with no stage-clear handler | `$F0 = 4` ending path, as in MM3 (`mm6_ending3`) |

### 6.7 Numbering and budget

- **Proposed numbering:** k **55-62** = C1, C2, C3, C4, W1, W2, W3, W4 (MM4 stage $08-$0F). `MM6X_STAGES`
  goes from 55 to **63**. Check that nothing planned for MM5's endgame already claims 55+ **[?]**.
- Each new stage needs:
  - an entry in the music and boss-weakness tables (one themed weapon per castle boss, per the user rule);
  - `mm6x_is_*` predicates for the layer.
- **Hooks:** about 171 of 256 are used. The MM4 endgame needs roughly:
  - map/scene entry points (about 4);
  - C1 wind (1-2);
  - the C3 camera (1);
  - pad transit (1-2);
  - the C4 dialogue / IRQ text window (1);
  - capsule-defeat → ending (1).
  That is well within the budget. Savestate hooks: max 64 (raised for MM3); count before adding.
- **Banks:** MM3 used up to bank 639. MM4's 8 stages × 8 CHR variants follows the RM pattern. The 4 new
  scenes need their CHR (visual sets $3E/$3F/$40 for maps/saucer, $4B-$4D for the ending, and the
  pseudo-stage $12 screens in bank $32) read from the ROM at run time, as the existing loader does.

### 6.8 Cutscene re-implementation list

| # | Scene | Source | Assets read from the ROM at run time | Effort |
|---|---|---|---|---|
| 1 | Centre reveal (40-frame flash, Cossack face) | 39: L_82FF | OAM 39:$88D7, nametable patch $887D, palettes $889F | Small, on the MM6 select hook |
| 2 | Cossack map (storm first, return) | 39: L_8107 / L_833C | Visual set $3E, pseudo-stage $12 screen 0, palettes $87CE/$87EE, sprites $88F7/$8997, path dots $8B53/$8B5B, marker $86FC/$871C | Medium |
| 3 | C4 rescue scene | 3D $92 flee; 3C $0D/$0E/$8A04; 35 $A3/$A4/$A5 | Actor sprites (MM4 anim banks via `$DFFA`), message text via 3C:$95F2/$95F5, font in the stage CHR | Large: in-stage actors, text box split, 3 messages, Wily drop-in, palette blackout |
| 4 | Saucer escape | 39: L_90C7 | Visual set $40, pseudo-stage $12 screen 1, palette $9391, stars $965E | Medium: horizontal scroll ride plus star parallax |
| 5 | Wily map | 39: L_83E8 | Visual set $3F, palettes $880E/$882E, skull sprites $89DF | Medium (shares code with 2) |
| 6 | Wily Machine defeat (pod escape) | 35: $27 | In-stage | Part of the boss port |
| 7 | Capsule defeat → final cutscene (Wily begs, siren) | 35: $CB, 3C $12 | Screen 7 of bank $2F, palette $B924, beams $B91A/$B91F, Wily subs $1A/$1B/$1E | Medium |
| 8 | Ending (launch, credits flight, sunrise, boss recap, staff crawl, finale loop) | 1B: $8003 | Visual sets $4B/$4C/$4D, palettes 1B:$8875 sets, credit script $8AEE, recap tables $8BFB-$8E2E | Large: split-layer scroll with column streaming and a teletype. Replaying bank $1B in an MM4 core (the way MM6's ending is replayed) may be cheaper than re-implementing it **[?]** |

**Music used:**

| Track | Use |
|---|---|
| $08 | C1/C2 |
| $15 | C3/C4 |
| $09 | W1/W2 |
| $16 | W3/W4 and hub arrival |
| $3C | Cossack map |
| $3B | Wily map |
| $0C | Fanfare |
| $0E | Game-over jingle |
| $0D | Password / continue |
| $46 | Wily begging |
| $0B | Ending theme |
| $13 | Cast recap |

**Sfx used:**

| Sfx | Use |
|---|---|
| $1C | Thunder |
| $1D | Path dot |
| $40 | Whoosh |
| $35 | Text blip |
| $36 | Siren |
| $39 | Beam |
| $41 | Teleport |
| $28 | Rumble |
| $37 | Launch |
| $23 | Firework |
| $45 | Stage $0F death |

MM4_MUSIC.md covers the map tracks.
