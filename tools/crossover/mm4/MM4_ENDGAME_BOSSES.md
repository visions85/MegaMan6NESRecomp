# Mega Man 4 endgame bosses for the MM6-engine crossover

Cossack Citadel (stages $08-$0B) and Wily Castle (stages $0C-$0F) bosses, the Wily 3 Robot Master
refights, and Proto Man's one appearance. This is the companion to `MM4_BOSSES.md` (the eight Robot
Masters) and `MM4_ENDGAME_STAGES.md` (the stages themselves). Its outline follows
`../mm3/MM3_ENDGAME_BOSSES.md`.

**Source.** The MM4 ca65 disassembly (`/home/david/code/mega-mega-man/mm4`, Rev 0 labels). Every number
was re-read from `Mega Man 4 (USA) (Rev 1).nes` with read-only scripts. No disassembly address moved
between Rev 0 and Rev 1 (`MM4_BOSSES.md` "Rev 0 vs Rev 1"). Nothing was run in an emulator, and the
disassembly was not assembled.

**What is not copied.** No ROM bytes, tables or palettes are copied here. Tables are cited by label, CPU
address or file offset. Only scalar constants (speeds, timers, hp) and a single damage value quoted
as evidence are given. Palette rows were replaced with "(colours: read from the cited address)".

Items marked **[?]** are inferred but not confirmed.

## 0. Conventions and corrections

### Conventions
Same as `MM4_BOSSES.md` "Conventions" and "Common boss engine":
- **y velocity:** positive = up.
- **Gravity:** `$99` = $40 subtracted per frame; terminal $F9.00.
- **Shape byte** (`ent_shape` $0408): bit7 = contact damage, **bit6 = shootable** (clear = shots deflect),
  low 6 bits = box index.
  - Contact box: half sizes `$F9F4`/`$F9B4`.
  - Weapon box: `$FB1C`/`$FADC`, plus the shot's size.
- **Entity arrays:** 24 slots, stride $18. Enemy slots are $08-$17.
  - The spawn engine (bank $38 L_80DB) takes `find_free_slot_x` ($FB5C), which scans **$17 down**.
  - A boss room's spawn entries therefore land in $17, $16, $15... in list order, and much of the boss
    code **hard-codes those slot numbers**.
- **`ent_flags` bit 2 = inert:** not drawn, no contact, no weapon check. The behaviour still runs.
- **RNG:** the 32-bit LFSR at `$E4-$E7`, advanced once a frame. Boss code reads it as
  `LDA $E4+a / ADC $E4+b` **without CLC**, often storing the sum back into one of the four bytes. Each site
  below gives its operands. The mod's `en_rng4_mix` (`mm6_enemies_ai.h`) is this exact operation, but its
  carry-in is 0: check sites where the carry matters.
- **Spawn lists:** stage bank `$20|stage`, `$B100` screen / `$B180` x / `$B200` y / `$B280` code.
  - The code indexes the parameter tables in bank $38: `$820F` type, `$829F` shape, `$832F` sub, `$83BF` hp,
    `$817F` flags.
  - "idx" below is the spawn-list index.

**File offsets.** PRG bank n, CPU address a → `0x10 + n*0x2000 + (a & 0x1FFF)`.
- The fixed bank $C000-$FFFF → `0x7C010 + (a - $C000)`.
- The mod reads the **headerless** PRG (`mm6_crossover_mm4()`): subtract $10.

| what | address | file offset (type t) |
|---|---|---|
| contact damage | bank $3A $8413+t | `0x74423 + t` |
| death transform (0 = generic explosion $9D) | bank $3A $84E3+t | `0x744F3 + t` |
| weapon w damage | bank ($20\|w) $B700+t | `0x10 + ($20+w)*0x2000 + $1700 + t` (w=0: `0x41710 + t`) |

Weapon index w: 0 buster, 1 Rush Coil, 2 Rush Jet, 3 Rush Marine, 4 Rain Flush, 5 Wire, 6 Balloon, 7 Dive
Missile, 8 Ring Boomerang, 9 Drill Bomb, A Dust Crusher, B Pharaoh Shot, C Flash Stopper (non-zero =
freezable, not damage), D Skull Barrier.
- In the mod, `mm6_weapons_mm4_damage(type, shot)` (`src/mm6_weapons.c`) already reads these rows at run
  time (`wpn4_tbl`). It also applies Flash Stopper's buster pellets and the full-charge Pharaoh Shot x3.

### Names (the ROM has none; community names, checked against what the code does)
The ROM holds no names for these bosses: the ending recap names only the Robot Masters. The names below
are the community names that fit what the code draws and does. They are marked [?] where the match rests
on behaviour alone.

| stage | boss | type | what the code shows |
|---|---|---|---|
| $08 Cossack 1 | **Mothraya** [?] | $87 (+$88 spike, $89 plate) | BG body hovering, a tiny sprite core, a spike rammed into the floor |
| $09 Cossack 2 | **Square Machine** [?] | $95 (+$96 lifts, $99 solids) | three scrolling bands of BG blocks, a 16x16 core |
| $0A Cossack 3 | **Cockroach Twin** | $9E → $49 → $A2 | two roaches, one after the other, one bar |
| $0B Cossack 4 | **Cossack Catcher** | $92 (+$93 claw, $01 body) | BG claw machine; it cannot die (hp floor 2) |
| $0C Wily 1 | **Metall Daddy** [?] | $A6 (+$67 upper box) | giant BG Met: it hops, makes quakes and drops Mets |
| $0D Wily 2 | **Tako Trash** [?] | $AB (+$AC boxes, $AF platforms) | static BG machine; the core lobs bombs |
| $0E Wily 3 | 8 refights + **Wily Machine 4** | $B3/$B8 hub; $BC → $C0 → $27 | the boss-rush hall, then a two-phase BG machine |
| $0F Wily 4 | **Wily Capsule** | $C4 (+$C5 shot, $4D orbs) | teleporting capsule; ending driver $CB |

**Corrections to the task's guesses:**
- "Mets/Moby whale boss" is not a fortress boss. The whale-like drifting split-screen boss ($52) is the
  **Dive Man stage mid-boss** (already ported: `mm6_enemies4_dive.c`). The Met boss is Metall Daddy (Wily 1).
- "Metonger Z" is not in MM4 [?].
- "Square Machine" is Cossack 2, not a Wily boss.
- "Tackle Fire" and the "Mecha-Dragon-like Wily 1 boss" are not in MM4. Wily 1 is Metall Daddy and Wily 2
  is Tako Trash.
- Proto Man does not whistle anywhere (§4.1).

### Labels and docs that are wrong
Trust the code over these. Each boss section also lists its own corrections.
- **Shape bit 6 means SHOOTABLE** (bank $3A L_8097 builds `(shape & $40) | dmg`; dmg > 0 with bit 6 clear
  deflects). The comments that call it "shot-invulnerable" are inverted: DATA_REFERENCE §10, ENGINE §11,
  bank $3A, and bank $35 $A121/$A22D/$A47A.
- **fixed L_DE72** (the boss whiteout): $0604-$060F are **BG palettes 1-3**, and $0618/$061C are SP2/SP3.
  `$0610` is the backdrop colour, not "sprite palette 0".
- **bank $3C L_8AF7 / fixed_game_loop.asm:248-276:** the type $B3 spawned when all 8 refights are won is the
  **exit teleporter pad**, not the "Wily Machine/final boss".
- **bank $35 L_ABA6:** the phase-1/phase-2 layout branches are labelled the wrong way round (sub $30 = phase 1).
- **bank $35 $BC header:** the two type $01 parts do not shield the Wily Machine (shape 0, purely visual).
  `$C0`'s shape $CD is shootable.
- **bank $3D type $92 is "likely the Cossack Catcher":** confirmed by the 2-HP floor and the rescue scene.
- **bank $3D L_B4E0/L_B567/L_B514:** the "blocks left?/gone" comments are inverted ($0696-$0699 bit set = broken).
- **bank $38 $9E header:** the fan is 1 or 2 shots, not 1-3.
- **DATA_REFERENCE §6:**
  - Type $9E is a boss (Cockroach Twin 1), not a "fortress door guard".
  - $C3 is an appearing-block sequencer, not a teleport-beam show.
  - $87/$95/$A6/$AB are the Cossack 1/2 and Wily 1/2 bosses.
  - Collision $30 in the Cossack 3 room is spikes [?], not a ladder.
- **MM4_MUSIC.md:** tracks $10 and $12 are used: bank $39 L_8495 plays `$8879[screen]`, which makes $12 the
  title menu and $10 stage select.
- **Comment positions:** bank $3A's "Contact damage ($8413)" label sits 2 bytes early in the listing. The
  table is read as `$8413 + type`: these values match the ROM.

---

## 1. Castle flow and shared machinery

### 1.1 Stage map
`stage_id` $22; stage data bank = `stage_id | $20`. Stage music (fixed `$C85B`): $08 Cossack 1-2, $15 Cossack
3-4, $09 Wily 1-2, $16 Wily 3-4.

**Every fortress boss intro calls `player_death_freeze` ($FD9C):**
- It acts only once player state is 0.
- It clears `$69/$6A`, sets player state $09 and `$0146` = the boss slot.
- It queues music **$11** (boss), or **$45** on stage $0F.

The bar (`$0132 = $8F`, `$BF` from 0) then fills **+1 every 8th frame** with sound $29, up to 28 (224 f). The
player is released when it is full. MM3 fills every 4th frame; MM4 is slower.

| stage | boss | type (behaviour bank:entry) | room: screen, (x,y), spawn idx | body |
|---|---|---|---|---|
| $08 Cossack 1 | Mothraya [?] | $87 (3D:$B148) + $88 idx 33 + $89 idx 34 | scr $12, (128,108), idx 32 | **BG**, IRQ mode 3 |
| $09 Cossack 2 | Square Machine [?] | $95 (3D:$BA91) + $96 ×2 + $99 ×8 | scr $10, (128,55), idx 40 | **BG**, IRQ mode 7 |
| $0A Cossack 3 | Cockroach Twin | $9E (38:$B82E) → $A2 (38:$B9EF) | scr $10, (192,48), idx 36 | sprites, NT wall holes |
| $0B Cossack 4 | Cossack Catcher | $92 (3D:$B65D) + $93 idx 37 + $01 idx 38 | scr $13, (192,47), idx 36 | **BG**, IRQ mode 6 |
| $0C Wily 1 | Metall Daddy [?] | $A6 (35:$A02D) + $67 idx 35 | scr $14, (184,171), idx 34 | **BG**, IRQ mode 9 |
| $0D Wily 2 | Tako Trash [?] | $AB (35:$A487) + $AC ×2 + $AF ×2 | scr $15, (172,78), idx 26 | **BG** (static, palette fade) |
| $0E Wily 3 | 8 RM refights | pads $B3 (35:$A797), shells $B8 (35:$A7F9) | hub scr 9; arenas $0A/$0D/$0E | sprites (as `MM4_BOSSES.md`) |
| $0E Wily 3 | Wily Machine 4 | $BC (35:$AA52) → $C0 (35:$AC41) → $27 | scr $0B, (160,192), idx 33 (+$BB idx 32) | **BG**, IRQ mode 9 |
| $0F Wily 4 | Wily Capsule | $C4 (35:$B4EB) | scr 6, (128,128), idx 6 | sprites |

### 1.2 Order and what follows each boss
- **Clearing a stage.** Stage clear (bank $39 ~L_8C95) ORs `1 << (stage & 7)` into `$AA` (fortress_progress:
  low nibble Cossack, high nibble Wily). The Cossack map (music $3C) or the Wily map (bank $39 L_83E8, music
  $3B) then picks the next stage.
- **Cossack 4** has no fanfare. The rescue scene (§2.4) ends in a teleport-out, then the mid-game story scene
  (bank $39 $90C7) and the Wily map.
- **Wily 4** has no stage clear: the capsule's death type $CB runs the ending.
- **Which handler runs after each death** (`$84E3[type]`, bank $35):

| handler | entry | used by | does |
|---|---|---|---|
| $29 victory | 35:$A8EE | $87, $95, $A6, $AB | BG palettes 1-3 go black (this hides a BG body); slots 8-$16 cleared; $3C explosions; backdrop strobe 144 f; split/scroll/game_mode reset; fanfare $0C; player state $0B |
| $49 handoff | 35:$B29E | $9E | 16-way burst (no music stop); becomes $A2 in the same slot |
| $4A | 35:$B2EB | $A2 | burst, wait for empty slots; fanfare; state $0B |
| $77 | 35:$AFD4 | the 8 RMs | stage < 8: weapon get. Stage ≥ 8: energy pickup + exit pad (§3.3) |
| $27 | 35:$ADD6 | $C0 (WM4 phase 2) | sink, escape pod, fanfare (§3.4) |
| $CB | 35:$B697 | $C4 | ending (§3.5) |
| 0 | — | $92 Cossack Catcher | never dies: the hp floor (§1.4) |

**The death transform** (bank $3A L_8382):
- At hp 0: `entity_deactivate`, then type = `$84E3[type]`.
- shape, hp and the vars are cleared. x/y, velocities, sub and flags are kept.
- The behaviour PC is re-seeded for the new type, so the handler runs in the boss's own slot.

### 1.3 Dispatch (the behaviour trampoline)
- Bank $3A $8003 loops over slots 1-$17 every frame. Each entity owns a resumable PC (`$0588/$05A0`); bit 7
  of the high byte clear = seed it from bank $3A `$8683`/`$8753` (PC) and `$85B3` (bank) by type.
- Bosses live in banks $3D (Cossack 1, 2, 4), $38 (Cossack 3) and $35 (Wily).
- Helper parts with no code ($67, $88, $89, $93, $99, $AC, $BB, the $01 sprites) run the RTS stub
  bank $3A $8823/$8824. Their boss writes their fields **by absolute slot address**.
- `ent_stun` bit 7 pauses a behaviour (intro freeze `$81`, Flash Stopper `$82`). Inert flags do not.

### 1.4 Weapon-hit rules (bank $3A, from L_8097)
1. **Gate.** A = `(shape & $40) | table[type]`.
   - A = 0: no effect (the shot passes through).
   - dmg 0, or bit 6 clear with dmg > 0: **deflect** (sound $2B; the shot becomes type $03). Ring Boomerang,
     the wire and Skull Barrier never bounce.
2. **Specials** (L_82A4):
   - Dust Crusher's shatter (sub $4A) hits once per touch.
   - Ring Boomerang (w 8) passes through and keeps flying. Drill Bomb (w 9) turns into its blast (type
     $3B, sub $62) at the hit point. Both skip a target whose `ent_stun` ≠ 0, so the blast does not hit twice.
   - Charged shots (subs $20/$23, full Pharaoh $49) pierce when hp < 3×dmg.
   - Everything else is consumed.
3. **Apply** (L_830F):
   - sound $26; hp −= dmg, clamped at 0.
   - **Boss slot** (`$0146`, while `$0132` bit 7) ignores the hit while `ent_stun` is $01-$7F or ≥ $83. A Flash
     Stopper freeze ($80-$82) can still be hit.
4. **The Cossack Catcher floor** (L_833A): on stage $0B, camera screen $13, hp is floored at **2** for any entity.
5. **Stun:**
   - Every hit target gets `stun = (stun & $80) | 8`.
   - **The boss slot** gets `| $30` instead: **48 frames of invulnerability** (the renderer decrements it every
     frame), and `$BF = hp`.
6. **Cockroach Twin's bar:** for type $9E only, `$BF = hp + 14` (L_830F, after the `$BF` write), so roach 1 drains 28 → 14 and
   roach 2 ($A2, 14 hp) drains 14 → 0.
7. **Hit flash:**
   - Bosses on stages 0-7 show the hit-spark sprite (`$DD5E[stage]`) on flash frames.
   - **The BG-body rooms whiten the BG palettes instead** (fixed_entity_core.asm:336-349 → L_DE72): stages
     $08/$09 and stage $0E screen $0B (WM4). `palette_cycle` restores them.
   - Stage $0F uses hit sprite $8B [?].
8. **Rain Flush:** screen-wide. Every entity with stun 0 takes its Rain Flush entry once, while
   `$013A ≠ 0` and `$0145 < $10`.
9. **Flash Stopper:** non-zero entry = freezable. No castle boss is: every boss's Flash entry is 0.

**Contact** (bank $3A L_81CC): the player takes `$8413[type]` when shape bit 7 is set, the player overlaps the
contact box (`entity_same_screen` $F95D) and player state < 6. Several boss cores have contact 0: the body
damage comes from separate invisible boxes.

### 1.5 Invulnerability windows (summary)
| boss | window after a hit | other times shots fail |
|---|---|---|
| all bosses (boss slot) | 48 f (`stun $30`) | — |
| Mothraya [?] | 48 f | never: the core is always shootable once set up |
| Square Machine [?] | 48 f | core hidden (inert) except the 255-f window at strip offset 256 |
| Cockroach Twin | 48 f | during the march-in (inert until it enters) |
| Cossack Catcher | 48 f | — (hp floor 2: it cannot die) |
| Metall Daddy [?] | 48 f | shape bit 6 cleared from the sink until the next full rise; inert while buried; the upper box ($67) always tinks |
| Tako Trash [?] | 48 f | inert during the fade |
| Wily Machine 4 | 48 f | the base ($BB) always deflects around the target |
| Wily Capsule | 48 f | invisible = inert = untouchable; only visible 60/90 f per teleport |
| RM refights | 48 f | as the stage fights |

### 1.6 Generic boss death
Unlike MM3, there is no single generic death. Each boss's `$84E3` handler (table in §1.2) does its own:
- explosion bursts: L_AE7C, 16 type $2E fireballs from slot $17; double speed on stage $0F
- music stop $F0 (not $49)
- clearing slots
- the fanfare $0C and player state $0B, then `ceremony_timer` ($0148) = $FF → stage clear

The BG-body bosses rely on $29 blacking out BG palettes 1-3 to hide their body.

### 1.7 Corrections found while tracing (per area)

Cossack 1-2 (bank $3D):
- bank3D L_B4E0/L_B567/L_B514 comments "blocks left? / gone" are inverted: $0696-$0699 bit set = block broken.
- Types $88/$89 "do nothing" is true for their code only: they are the spike and body plate, driven by $87.
- $BD65 "direction by slot (code bytes!)": it reads the deliberate $BD59/$BD5A pair ($08/$04), not code.
- fixed L_DE72 comments: $0604/$0608/$060C are BG palettes 1-3 (and $0618/$061C are SP2/SP3), not sprite palettes 1-3.
- $0610 writes ("sprite palette 0") change the backdrop colour.
- bank3A "Contact damage ($8413)" label sits 2 bytes early in the listing: ROM $8413-$8416 are 00.

Cossack 3-4, Proto Man:
- 38:$B82E header: the fan is 1 or 2 shots, not 1-3. The header label sits one instruction late: the entry
  is `LDA #$00` at $B82E.
- 3D, just before the $B6E1 meter state: the comment "$B7CE: 3-shot spread" is misplaced inside the intro code. The `LDA #$78`
  there is the initial shot timer.
- 3D grab code (L_B8A9): player yvel $FC is not "hoisted upward". It is only the fall speed after release, because the boss pins the player while gripped.
- DATA_REFERENCE §6: type $01 here is an inert sprite (RTS), not a player effect. Collision $30 is spikes [?], not a ladder.

Wily 1-2 (bank $35):

- **Shape bit 6 means SHOOTABLE** (bank3A L_8141: `(shape & $40) | dmg`; dmg > 0 with bit 6 clear makes the shot deflect). So these comments are inverted:
  - $A121 `ORA #$40` "shot-invulnerable body": it makes the boss shootable at full height.
  - $A22D `AND #$BF` "vulnerable while sinking": shots tink while it sinks.
  - $A47A / bank3B $B5AD `$C0` "contact + invulnerable": this means contact + shootable.
  - bank3A's own "bit 6 = shot-invulnerable" comments are wrong in the same way.
- Some PC-target comments sit one instruction late:
  - $A127 is the `LDA $E4` (random hop delay).
  - $A203 is `LDA ent_hp,X` (the quake loop). The landing code runs inline from the hop.
  - `L_A2CA` is the `LDA $E4` before the minion spawn.
- The .byte lines from $A340 to $A429 are grouped wrongly. Real layout:
  - $A41E fade palette = BG1 (colours: read from the cited address), BG2 (colours: read from the cited address).
  - $A426-$A429 ((colours: read from the cited address)) is unused.
  - The blank template ends with `$FF` at $A419.
- The giant drops **4** minions, not a trio.
- Of the leap thresholds at $A356, the first ($28) is never compared. There are 3 classes: < $40, $40-$57, >= $58.
- Type $AD bomb ($A577) and A7's $A9 bomb (bank3B $B4DC): yvel $04.00 is **UP** (yvel positive = up), not "4 px/frame down". They are lobbed.
- `entity_move_left_collide` ($F24B) has no tile collision. `entity_player_collide` ($F0F8) is "gravity + floor probe", as in MM4_BOSSES.
- `player_death_freeze` ($FD9C) is the boss-intro freeze. It queues sound $11 (boss music), sets player state 9 and $0146 = boss slot. It also **zeroes $69/$6A**.
- The $AB header "wakes slots $13/$14" means the two type $AF circuit platforms.
- The $AB bomb's "upper level" test (player y < $68) means a player riding a platform high. The room's step is at y 144.
- Type $C3 is not a teleport-beam show. It spawns type $60 timed solid blocks (appearing blocks); see §3.1 A.6.

Wily 3-4:
1. bank3C L_8AF7 / fixed_game_loop.asm:248-276: spawned "Wily Machine/final boss" type $B3 = exit teleporter pad.
2. bank35 L_ABA6: phase labels swapped (sub $30 = phase 1 four-slot layout).
3. $BC header: the parts do not shield it; they are visual, shape 0.
4. $C0 shape $CD is shootable (not "invuln").
5. fixed L_DE72: $0604-$060F are BG palettes 1-3; $0618/$061C sprite palettes 2/3.
6. Type $BB and type $01 behaviours are RTS stubs (bank3A $8823/$8824); everything is driven from $BC/$C0.

### 1.8 Common notes from the Wily 3/4 trace

All addresses Rev 0 disassembly = Rev 1 ROM. File offsets include the 16-byte header.
bank35 a -> 0x6A010 + (a - $A000); bank3C a -> 0x78010 + (a - $8000); fixed a -> 0x7C010 + (a - $C000).
Weapon row for type t, w=0: bank $20 $B700+t = file 0x41710+t (bank ($20|w) for other w). Contact: bank3A $8413+t = 0x74423+t. Death transform: bank3A $84E3+t = 0x744F3+t.
Hitbox notation as MM4_BOSSES.md: contact |dx|<W ($F9F4), |dy|<H ($F9B4); weapon box ($FB1C/$FADC).

#### Fortress flow and the generic after-boss handlers

- **Stage order:** stage clear (bank39 ~L_8C95) ORs `$FCBF[stage&7]` (= 1<<n) into `$AA` (fortress_progress: low nibble Cossack $08-$0B, high nibble Wily $0C-$0F). After $0E is cleared `$AA` = $7F; the Wily map (bank39 L_83E8, visual set $3F, music $3B) uses the big skull-castle sprite set when `$AA == $7F`, draws the path from the high nibble and sets `stage_id = next node + 8` -> $0F. Stage $0F has no stage-clear: type $CB runs the ending.
- **Death transform** (bank3A L_830F/L_8382): hp 0 -> `entity_deactivate`, then type = `$84E3[type]` (shape/hp/var fields cleared, **velocities, x/y, sub, flags kept**, PC re-seeded from bank3A $8683/$8753, bank $85B3). 0 -> generic explosion $9D.

| handler | entry | used by (type -> handler) | does |
|---|---|---|---|
| $77 | bank35 $AFD4 (0x6AFE4) | the 8 RMs $71/$75/$79/$7C/$7E/$84/$8B/$8D, both in their stages and in the Wily-3 refights | clear slots 6-$17 except itself, 16-way burst L_AE7C (music stop $F0, sfx $25), meter off ($0132=0), $0610 := $0620. stage < 8: wait for a clear field, fanfare $0C, player state $0B, victory orbs ($2A). **stage >= 8 (refight): see section A** |
| $29 | bank35 $A8EE (0x6A8FE) | $87 (st $08), $95 (st $09), $A6 (st $0C), $AB (st $0D) | BG pals 1-3 + fade target black, kill slots 8-$16, spawn $3C/sub $62, strobe $0610 $0F/$20 every 4 f for 144 f, then (player state 0) `scanline_counter=$88`, $69/$6A/camera_x_hi/game_mode/scroll_y = 0, fanfare $0C, `$0148=$FF`, state $0B |
| $49 | bank35 $B29E (0x6B2AE) | $9E (st $0A, Cockroach Twin 1) | 16-way burst w/o music stop, becomes type $A2 (bank38 $B9EF) at (x $18, screen $11, y $C0), 14 hp, shape $D4, sub $50 |
| $4A | bank35 $B2EB (0x6B2FB) | $A2 (st $0A second form) | 16-way burst, wait until slots 5-$16 empty and player state 0, fanfare $0C, state $0B, $0148=$FF |
| $27 | bank35 $ADD6 (0x6ADE6) | $C0 (Wily Machine phase 2) | own sequence, §3.4 |
| $CB | bank35 $B697 (0x6B6A7) | $C4 (Wily Capsule) | ending, §3.5 |

- Fortress boss-defeat chain: Wily 3 RMs -> $77; Wily Machine $BC -> $C0 -> $27; Wily Capsule $C4 -> $CB.
- L_AE7C 16-way burst: 16 type $2E (bank3D $A8C3) fireballs sub $19 from slot $17 (!) using velocity tables $AF94/$AFA4/$AFB4/$AFC4 (0x6AFA4..); speed doubled (ASL/ROL) on stage $0F. Uses `find_free_slot_y_ext` (slots $17..$04).
- `player_death_freeze` $FD9C (all fortress intros): only acts when player state == 0 (waits otherwise), clears $69/$6A, state 9, `$0146 = X` (boss slot), music $11 (stage $0F: $45).


---

## 2. Cossack Citadel bosses

Sources: mm4/src/bank3D.asm (types $87-$8A, $95-$97), bank3B.asm ($8F, $46), bank35.asm ($29), bank3A.asm (damage, contact),
fixed/fixed_nmi_irq.asm (IRQ modes), fixed/fixed_system.asm (platforms). Rev 1 ROM bytes read with read-only scripts.
Conventions as MM4_BOSSES.md (yvel + = up, shape bit7 contact / bit6 shootable, file offsets include the 16-byte header).
Spawn slots below assume the room's spawns are taken by find_free_slot_x ($FB5C, scans $17 down) in list order. The code
hard-codes these slots, and the $95 part table lines up exactly with that assumption (checked).

---------------------------------------------------------------------------------------------------------------------

### 2.1 Cossack 1 boss: type $87 "giant background boss" (community name probably Mothraya [?])

What the code shows: a large body drawn in the **background** that hovers left and right with an 8 px bob. Its hit target is a
small blinking sprite "core". A long **downward spike** (sprite, behind the BG) hangs below the body. The boss picks
a floor block column near the player, hovers over it, shakes, and rams the spike down. Each slam destroys one of two stacked
floor blocks in that column, leaving a 32 px wide hole after the second slam. It also fires aimed orbs and sometimes sinks 32 px
(body-slam). The disassembly calls this "walking/legs". The motion (0.5 px/f horizontal, 0.25 px/f bob) is equally a hover,
which fits a moth.

#### 1. Entry, spawn, helpers
- Type $87 behaviour bank $3D $B148 (file 0x7B158). Init PC from bank3A $8683/$8753, bank $85B3 = $3D.
- Stage $08 (bank $28), spawn idx 32, screen $12, (128,108), code $57, sub $0E, shape $CE, hp 28, flags $94. Boss room = section 7
  (descriptor $30, 1 screen). Corridor = section 6 (screen $11).
- Helpers on the same screen (both type behaviour $B65C = RTS; the boss positions them every frame):

| idx | slot | type | sub | shape | flags | what it is |
|---|---|---|---|---|---|---|
| 32 | $17 | $87 | $0E | $CE | $94 -> $90 | core = hit target (8x8 sprite blinking tile $A8 pal3 / $6F pal0, 9 f each). Contact dmg 0 |
| 33 | $16 | $88 | $16 | $A5 | $B4 -> $B0 | spike: 13-tile shaft (tile $A9) y-64..+40 + 3/2/1-tile point at y+40..+64, pal 2, **behind BG** (flags bit5). Contact 7 |
| 34 | $15 | $89 | $07 | $B0 | $94 -> $90 | body plate: 32x16 sprite (tiles $A0-$A7 pal 3) + the **big body contact box** (shape $30: contact half-box 40x60 incl. player, ~68x100 real). Contact 7, not shootable |

- Both helpers start inert (flags bit2: not drawn, no contact) until fight setup writes $053D=$90, $053E=$B0.
- Body sync (L_B2EE, every walk/crouch frame): slots $15/$16 x = slot $17 x; y = slot $17 y - 28.

#### 2. Room, BG body, IRQ split
- Intro redraws hidden screen $14 (stage $08 section 10 = screens 19-20, desc $01) into the nametable ($1C=$14, $1B=$80 progressive
  redraw). That screen holds the boss body art, centred so that it matches the boss origin at (128,108).
- game_mode 3, scanline_counter $A0. NMI uses $69/$6A as scroll X and nametable for modes 3/6/7 (fixed $C04C). IRQ mode 3 = $C1E0:
  at line 160 it sets PPUADDR $2280 and scroll 0,0, so rows 20-29 of nametable 0 (the floor) are static and the top 160 lines are the
  scrolling "boss layer".
- Boss position drives the layer (L_B2EE/L_B319): `scroll_y = $6C - y` (if negative: -$10 more and camera_x_hi = 2, the 240-line
  wrap into nametable select 2); `$69 = $80 - x`; `$6A = camera_x_hi`.
- Hover range (simulated from the code): x 64..192 (turns only at a step boundary when x == $40 or $C0, then pauses 21 frames);
  y 100..116.
- Floor: three breakable columns, 4 tiles (32 px) wide, rows 22-25 (y 176-207). PPU $22C6/$22CE/$22D6 (= x 48-79, 112-143,
  176-207; table $B5E8 file 0x7B5F8). Each column = upper block + lower block in the breakable bitmap $0696-$0699 (part of $0680,
  **bit set = broken / passable**, see fixed_tile_collision ring_man_breakable_check). Masks $B621 (file 0x7B631): column 1
  straddles bytes ($0696 bit7 + $0697 bit0).
- Damaged-block tile strips $B5EB (file 0x7B5FB): strip 0 = upper block broken (rows 22-23 hollow, lower block tiles kept);
  strip $10 = both broken (all 4 rows hollow). Written as four 4-tile rows through the $0780 buffer, nametable_dirty.

#### 3. CHR / palette
- Section 7 CHR entry: stage bank $28 $B560+7 (file 0x51577) = $25 -> bank $29 dir $B800/$B860+$25 (files 0x53835/0x53895) ->
  $BB28 (file 0x53B38).
  - SP2 = (colours: read from the cited address), SP3 = (colours: read from the cited address).
  - Stream: bank $18 $A000, 128 tiles -> PPU $0800 = **BG tiles $80-$FF (the body art)**, file 0x32010-0x3280F; bank $02 $8000,
    16 tiles -> sprite $A0-$AF (file 0x4010); bank $02 $8200, 16 tiles -> sprite $B0-$BF (file 0x4210).
  - The shot uses tiles $63-$66 and the core's blink tile is $6F (stage visual set).
- Anim bank for $87-$8A, $8F = $0F ($DFFA). Subs: $0E core, $16 spike, $07 plate, $32 shot (ids 95-98, 4 f), $4C-$4F debris.
- BG palettes 1-3 fade in from black: target table $B5D2 (file 0x7B5E2) = (colours: read from the cited address). The colours are
  written to both $0604+ (live) and $0624+ (master, used by palette_cycle to restore after a hit flash). $B5CE (4 bytes) is
  unreferenced.
- Hit flash: $DD5E[8] = 0, so during i-frames L_DE72 whites out **BG palettes 1-3 and SP2/SP3**. The disassembly comments call
  $0604.. "sprite palettes"; they are BG palettes. So the BG body itself flashes.

#### 4. Intro and AI
- Freeze: player_death_freeze $FD9C each frame until player state 9 (boss music $11, $0146 = 23 = slot $17). Then the screen $14
  redraw.
- $B163: when $1B == 0: entity_tick = 0, split $A0, game_mode 3, fade level ent_hp = $30, init $69/$6A. Every 16th frame: BG pal
  1-3 = target - level (clamped to $0F), level -= $10. That gives 4 writes (frames 0, 16, 32, 48), then setup.
- $B1A7 setup: xvel 0.80 (0.5 px/f), yvel 0.40 (0.25), leg timer 32, dir $09 (up+right), attack-check 120, shot timer 90, slam
  timer 255, flags, $0132 = $8F, $BF = 0.
- $B1F7: +1 meter notch every 8th frame (sound $29) to 28 (224 f), then player_state = 0 and fight.

| state (PC) | behaviour |
|---|---|
| hover $B218 | Move x 0.5 px/f and y 0.25 px/f (entity_facing_dispatch + entity_vert_dispatch_raw). Leg timer (ent_hp) expires: phase ent_var6 = (phase+1) mod 10, timer = $B5DE[phase] (64/32-frame steps, file 0x7B5EE; full cycle 512 f), vertical direction flips (bob), turn check at x $40/$C0 (21-frame pause ent_var5). |
| (mid-step frames) | slam timer ent_var2 -1. When it hits 0: L_B4C4 picks a target. While a target is set, each mid-step frame checks x == target ($0510) and **skips the crouch/shot timers**. Reached: wind-up 30 f, PC $B37B. |
| attack checks (L_B296) | Run on boundary/pause frames and while the slam timer is still counting. Every 120 frames: if ($E4+$E5+C)&3 == 0 -> crouch. Every 90 frames: aimed shot. |
| crouch $B326/$B342/$B358 | Sink 2 px/f for 16 f (32 px; the whole BG body and contact plate come down), hold 30 f, rise 16 f, back to hover, attack-check 120. |
| slam $B37B/$B392/$B3C0 | Body frozen (no sync). Wind-up 30 f. Shake 31 f: spike x +/-2 alternating. Spike (slot $16 y) down 4 px/f until y >= $80 (tip at about 192). Then debris, BG stamp, bitmap update. |
| recover $B49C | Pause 20 f, lift spike 4 px/f back to its saved rest y ($04F8), slam timer = 255, hover. |

- Target pick L_B4C4: quadrant = player x >> 6 (pointers $B5C0/$B5C4).
  - Q0: column 0 (target x $41).
  - Q1: column 0 or 1 at random.
  - Q2: column 1 or 2 at random. Random = ($E4+$E6+C) stored back to $E6, bit0.
  - Q3: column 2 (x $BF).
  - Middle column target x = $80.
  - Upper block first, then lower. If both are broken: slam timer = 255 and retry later.
  - Quirk [?]: on that retry frame, x is still compared to the stale $0510. A match re-stamps strip 0 over an existing hole
    (visual only).
- Turning toward the target (L_B588) reverses both direction bits and mirrors the leg phase ($B617) and the remaining step time,
  so the bob stays continuous.
- Bookkeeping lives in **slot $16's unused fields**: $03BE (xvel_sub[$16]) = strip, $03D6 (xvel[$16]) = column, $047E
  (ent_hp[$16]) = mask index.

#### 5. Children
- $8A aimed orb ($B5C8 file 0x7B5D8: facing + raw vertical move): sub $32 (16x16, 4-frame pulse), spawned at the core, 2.00
  px/f aimed (entity_aim_setup), shape $80 (contact, not shootable), contact 4. Only Skull Barrier destroys it ($FF). No terrain,
  flies until off-screen.
- Slam debris (tables $B639-$B65B, file 0x7B649): spawned at boss x, y $B0 (176).
  - Index 0: type $3B explosion (sub $62), stationary.
  - Four type $8F flying shards (bank3B $A29F; subs $4C-$4F = small 8x8/8x16 bits, tiles $B0-$B4 pal3): launched up 2.0-4.9
    px/f with gravity, 0.4-1.1 px/f sideways (3 left, 1 right). They pop on landing, ceiling or wall. Shape 0, harmless.

#### 6. HP
- ent_enemy_hp 28 (spawn table $83BF). On hit $BF = hp (bank3A L_8350), stun $30 (48 f i-frames). No multi-part sharing: only
  slot $17 is shootable.

#### 7. Damage
- Weapon rows for type $87: bank ($20|w) $B700+$87 (w=0: file 0x41797; w: 0x10 + (0x20|w)*0x2000 + 0x1787).
- **Best = Ring Boomerang (4)**; Drill Bomb and Dust Crusher 2; buster, Rush and Wire 1, Pharaoh 1.
- Tink (0): Rain Flush, Balloon, Dive Missile, Flash Stopper (not freezable), Skull Barrier.
- Contact damage $8413 (file 0x74423): core 0, spike 7, body plate 7, orb 4.
- Shootable at all times after setup (core shape bit6 never toggles). Weapon box index $0E = 6x6 half (+ shot size), tiny target.

#### 8. Death
- $84E3[$87] (file 0x744F3) = $29: bank35 $A8EE victory sequence.
  - Blacks out BG pal 1-3 (the body vanishes), deactivates slots 8-$16 (spike, plate, shots), spawns type $3C (sub $62) at the boss.
  - Strobes $0610 (backdrop) with $A8DC (0F/20) for 144 frames.
  - Then scanline $88, $69/$6A/camera_x_hi/scroll_y = 0, game_mode 0, fanfare $0C, player state $0B (boss victory) -> stage end.

#### 9. Porting traps
- Boss body = BG nametable art (screen $14 + 128 BG tiles at $0800). Its position is expressed as scroll ($69 = $80 - x,
  scroll_y = $6C - y) above a line-160 split, with the floor static below. In C: draw the body as a big layer at (x-128, y-108)
  clipped to lines 0-159.
- The floor holes are real collision changes ($0696-$0699 bits) plus nametable stamps. Upper block, then lower block. Bit set =
  broken.
- Hard slots: base $17, spike $16, plate $15 ($0345-$0347, $038D-$038F, $053D/$053E written directly).
- The spike is behind-BG priority: it shows only where body pixels are colour 0. The plate draws in front.
- The BG palette (not just sprites) flashes white on hits ($DD5E[8] = 0).
- Timers: the attack/shot timers do not run while hunting a target. The slam timer only runs on mid-step frames.

---------------------------------------------------------------------------------------------------------------------


#### Reuse verdict (Mothraya [?])
- **New boss file** (say `mm6_boss4w_moth.c`) on an MM4 fortress base (§5.1).
- **BG body on a split layer.** `mm6_layer4.h` (`mm6x4_layer` with mod-written splits, as
  `mm6_enemies4_dive.c`'s `whale_layer` for the $52 mid-boss and `mm6_enemies4_ring.c`'s pillar $24) gives
  mode 3: line 160, `$69 = $80 − x`, `scroll_y = $6C − y`.
  - The body picture is a stage screen: draw it once onto the free CIRAM page, as
    `mm6_boss3w_machine.c` / `mm6_boss3w_gamma.c` do.
- **Floor breaks.** Stamp the broken floor cells with `en_put_cell` (as Escaroo's blocks,
  `mm6_enemies4_toad.c`) and keep the `$0696-$0699` bitmap as collision.
  - The "NT buffer busy → retry" rule from `mm6_boss3w_devil.c` applies if the stamps must be frame-exact.
- **Sprites.** Core, spike and plate are three plain sprite objects at fixed offsets from the boss.
  - The aimed orb $8A: `b3w_homing`-style aim at 2 px/f.
- **Whiteout.** The BG-palette whiteout on hits is new code (MM6's own flash is sprite-only).

### 2.2 Cossack 2 boss: type $95 "scrolling wall boss" (community name probably Square Machine [?])

What the code shows: the room becomes three horizontal **bands of BG blocks that slide in opposite directions**. The top and
bottom bands move one way, the middle band the other. The visible blocks are BG tiles; their collision comes from 8 invisible
solid entities (type $99) plus 2 rideable one-way lift blocks (type $96), all repositioned every frame. The bands loop over a
512 px strip (room screen $10 + hidden screen $11). When the strip reaches the "assembled" offset (256, screen $11 aligned in all
bands) after its lap count, it stops. A 16x16 core sprite then appears at (128,55) and is shootable for 255 frames while it fires
aimed shots. After that it slides back. Blocks push the player and can pin them at the arena edge.

#### 1. Entry, spawn, helpers
- Type $95 behaviour bank $3D $BA91 (file 0x7BAA1). Stage $09 (bank $29), spawn idx 40, screen $10, (128,55), code $61, sub $90,
  shape $C0, hp 28, flags $94. Boss room = section 8 (screen $10). Corridor = section 7. Hidden section 11 = screen $11 (wall art).
- The boss's own x/y never change. ent_x_sub = scroll fraction, $69 = scroll px, ent_angle = page.
- Parts (L_BC41 anchors part p in slot $0D+p; X offsets $BD5B, file 0x7BD6B, equal to the spawn x of each):

| part | slot | idx | type | home (x,y) | shape | collision size (real) | band / moves |
|---|---|---|---|---|---|---|---|
| 0 | $0D | 50 | $99 | 128,167 | $2A | 132x20 (floor bar) | bottom, x = off - $69 |
| 1 | $0E | 49 | $99 | 200,159 | $15 | 20x36 | bottom, - |
| 2 | $0F | 48 | $99 | 56,159 | $15 | 20x36 | bottom, - |
| 3 | $10 | 47 | $99 | 128,23 | $2A | 132x20 (ceiling bar) | top, - |
| 4 | $11 | 46 | $99 | 200,39 | $16 | 20x52 | top, - |
| 5 | $12 | 45 | $99 | 56,39 | $16 | 20x52 | top, - |
| 6 | $13 | 44 | $99 | 200,103 | $29 | 20x84 pillar | middle, x = off + $69 |
| 7 | $14 | 43 | $99 | 56,103 | $29 | 20x84 pillar | middle, + |
| 8 | $15 | 42 | $96 | 160,128 | $00 | 16x16 lift | middle, + |
| 9 | $16 | 41 | $96 | 96,80 | $00 | 16x16 lift | middle, + |

- Sizes = 2 x ($F9F4/$F9B4 minus player half 6/10); these are approximate as real block extents.
- Part screen = $11 -/+ page (+borrow). Even results are forced to $10. So a part is in the room exactly where its band shows
  screen-$11 content, and off-screen (screen $11 or $0F) otherwise. At strip offset 0 (room as entered) all parts are out of the
  room. At offset 256 every part sits at its home position.
- **$99** = type behaviour bank3A $8824 (RTS). Sub 0 (never drawn). Flags $92 (platform type 2 = fully solid: walls + floor via
  L_F7D8/L_F843). Shape bit7/bit6 clear: no contact, deflects shots. So it is the invisible collision of the BG blocks.
- **$96** ($BD65 file 0x7BD75) = rideable lift block. Sub $8F (16x16, tiles $A0/$A1 pal 2). Flags $95 (inert + one-way platform)
  until the meter fills, then $91. Shape 0, no damage.
  - It drifts vertically 0.5 px/f and reverses every 96 f (48 px travel).
  - Initial dir = $BD44,X = $BD59/$BD5A = $08 (up) for slot $15 and $04 (down) for slot $16, so the two lifts see-saw. The "code
    bytes" comment is wrong: $BD59 is the pair labelled "(unused)".
  - The lifts start moving at spawn, so their phase at fight start depends on intro length.

#### 2. Room / IRQ
- Intro: MMC3_MIRRORING = 0 (**vertical** mirroring: nametables side by side = the 512 px loop), $69/$6A = 0, $2B |= $80, redraw
  screen $11. Then game_mode 7, scanline_counter $40.
- IRQ mode 7 chain (fixed $C252 -> $C281 -> $C242). Line numbers approximate (MMC3 latch +/-1):
  - lines 0-63: scroll X = $69 / NT $6A (top band)
  - ~64-143: scroll X = -$69 with the NT bit flipped (middle band, opposite direction)
  - ~144-191: $69 again (bottom band)
  - ~192+: X scroll 0 (static floor; no PPUADDR write, so only X resets)
- Push/crush (L_BC41, each part each frame): if the player overlaps (|dy| < $F9B4[shape], 8 less when sliding; |dx| <=
  $F9F4[shape]), shove the player away by min(overlap, 8) px. This knocks them off Wire. Player x is clamped to 16..240. If the push
  would go past an edge, the player is pinned there and gets bank3A $8000 contact damage (unless $3C i-frames or state >= 6).
  - **Quirk**: X still holds the part's *hitbox index* when $8000 is called, so damage = $8413[$0300 + shape&$7F].
  - Shapes $15/$16 read slots $15/$16 = type $96 -> 4 damage.
  - $29/$2A read $0329/$032A (x_sub of slots $11/$12, always 0) -> $8413[0] = 0, i.e. pinned but unharmed.
  - Lifts (shape 0) read the player's own type -> 0 [?].

#### 3. CHR / palette
- Section 8 entry: stage bank $29 $B560+8 (file 0x53578) = $32 -> bank $29 dir +$32 (files 0x53842/0x538A2) -> $BC21 (file 0x53C31).
  - SP2 = (colours: read from the cited address), SP3 = (colours: read from the cited address).
  - Stream: bank $1C $8C00, 16 tiles -> sprite $A0-$AF (file 0x38C10).
  - No BG CHR load: the wall art uses stage BG tiles, laid out in screen $11.
- Anim bank $0D ($DFFA[$95..$97]): sub $90 core (16x16 tiles $A2-$A4 pal3, 2 frames x 6 f), $8F lift, $91 shot (16x16 tiles
  $A5/$A6 pal 3, 2 frames x 8 f spin).
- Hit flash: $DD5E[9] = 0, so the BG palettes 1-3 + SP2/SP3 whiteout applies here too.

#### 4. Intro and AI
- player_death_freeze until state 9 (music $11, $0146 = $17).
- $BABD: when the redraw is done: entity_tick = 0, $BF = 0, split $40, mode 7, dir = right, $0132 = $8F, pick the first speed
  class (L_BB94).
- L_BADE: meter +1 every 8 f to 28 (224 f), then slots $15/$16 flags = $91 (lifts on), player_state = 0, PC $BB08.
- **Scroll $BB08**: 24-bit position (page:$69:sub) +/- xvel. $6A = page bit0 (page clamped to 0 when even).
  - At position 0 (near end): passes-left (ent_hp) -1.
  - When it goes negative: new direction = $BD57[($E6+$E5+C) -> stored in $E4, bit0] (right/left). New class = $BD4F[($E4+$E6+C)
    -> stored in $E6, &7].
  - Class weights 0:1/8, 1:3/8, 2:4/8. Speed $BD49/$BD4C (file 0x7BD59) = 1, 2, 4 px/f. ent_hp = class = extra 512 px laps.
  - At position 256 ($69 = 0, $6A = 1) with ent_hp == 0: stop and open the window. Otherwise keep going.
  - So each cycle travels 256 + 512*class px: about 256 / 384 / 320 frames for classes 0/1/2. After the window it returns 256 px
    to position 0 at the same speed, then re-picks.
- **Window $BBB3** (255 f, ent_var5):
  - Flags bit2 cleared: core drawn, shootable, contactable.
  - $0610 (backdrop colour) = white $30 for the first 4 frames, then black $0F. White again for the last 4 frames.
  - Aimed shot at frames 0, 90, 180 (ent_var6 reload 90).
  - At the end: palette_cycle, stun 0, inert again (core hidden, invulnerable), direction reversed, PC $BB08.
- RNG writes back into $E4/$E6 (perturbs the LFSR).

#### 5. Children
- $97 aimed shot ($BA8B, shared with $94): sub $91, spawned at the core (128,55), 2.00 px/f aimed, shape $80, contact 4. Only
  Skull Barrier destroys it. No terrain.

#### 6. HP
- 28, $BF = ent_enemy_hp on hit, 48 f i-frames. Only hittable during windows (inert bit2 makes weapon_fire_check $FA34 and
  entity_same_screen skip it, and the renderer skips drawing).

#### 7. Damage
- Type $95 rows: bank ($20|w) $B700+$95 (w=0: file 0x417A5).
- **Best = Dust Crusher (4)**, Drill Bomb 2, buster/Rush/Wire 1.
- Tink (0): Ring Boomerang, Pharaoh, Rain Flush, Balloon, Dive, Flash Stopper (not freezable), Skull.
- Core contact (window only) 6. Shape $C0 box 0 (weapon half 10x10).

#### 8. Death
- $84E3[$95] = $29: same victory sequence as C1. Slots 8-$16 cleared, so all blocks and lifts vanish. Split and scroll reset.
- [?] Mirroring is not restored by $29 (it stays vertical until the next stage load), and $2B bit7 stays set.

#### 9. Porting traps
- Three bands scroll in opposite directions off one 24-bit position. Collision is entities, not tiles: rebuild as 8 solid boxes
  + 2 one-way lifts moved by +/- position, each visible only where its band shows the screen-$11 half of the strip.
- Fixed slots $0D-$16 in spawn order (part table $BD5B is indexed by slot - $0D). Crush damage depends on the index-as-slot quirk
  above: only the two small top and two small bottom blocks hurt (4).
- The core never moves. Vulnerability is only at strip offset 256 when the lap counter is 0.

---------------------------------------------------------------------------------------------------------------------


#### Reuse verdict (Square Machine [?])
- **New file.** The closest model is `mm6_boss3w_machine.c`: a 512-px BG picture shown through mod-written
  splits, with a ring canvas on the one free CIRAM page.
- **Bands.** Square Machine needs **three bands**, the middle one scrolling the opposite way. That is three
  `Mm6x4ExtSplit`s with independent x, all reading the same 512-px strip (screens $10/$11 of stage $09).
  - The strip is only redrawn at the ring edge, as WM3's.
- **Collision.** The eight $99 solid boxes and the 10-part push-out make the BG blocks solid. Port them as
  invisible solid objects moved with the band offsets: MM6 objects with platform flags, as the $26 pillar
  segments in `mm6_enemies4_ring.c`.
  - Keep the crush-damage quirk (only the four small blocks hurt) or drop it deliberately.
- **Other parts.** The core and the $97 shot are ordinary. The two $96 lifts can reuse the MM4 platform
  movers already in `mm6_enemies4_*` (the platform placers, `en4_placers_on`).
- **Hardest of the Cossack four**: mirroring change, opposite-direction bands, moving solids.

Conventions follow MM4_BOSSES.md. Shape bit7 = contact, bit6 = shootable. yvel positive = up.
`ent_dir` bits: 1 = R, 2 = L, 4 = down, 8 = up. File offset = 0x10 + bank*0x2000 + (addr & 0x1FFF).
Spawn slots: the spawn engine (bank $38 L_80DB) takes `find_free_slot_x` ($FB5C), which scans
$17 down to $08. A boss room's entries therefore land in $17, $16, $15... in spawn-index order,
if those slots are free. The code below hard-codes those slot numbers.

---------------------------------------------------------------------------------------------
### 2.3 Cossack 3 boss (stage $0A, bank $2A, screen $10): two roaches, one after the other ("Cockroach Twin" [?])

There are two bodies, and they never share the screen. The ceiling roach is type **$9E** with 14 HP.
When it dies it changes into handoff type **$49**, which on its first frame becomes the
perimeter-riding roach **$A2** (14 HP) **in the same slot ($17)**. One 28-unit bar covers both.

#### A.1 Entities
| type | role | behaviour entry | file | spawn |
|---|---|---|---|---|
| $9E | roach 1 (ceiling) | 38:$B82E | 0x7183E | idx 36, scr $10 (192,48), code $69, shape $D4, hp 14, flags $9C (inert), sub $54 -> slot $17 |
| $49 | handoff (one frame) | 35:$B29E | 0x6B2AE | death transform of $9E ($84E3[$9E] = $49) |
| $A2 | roach 2 (perimeter) | 38:$B9EF | 0x719FF | made by $49: X=$18 **scr $11**, Y=$C0, hp 14, shape $D4, dir L, sub $50 |
| $4A | defeat handler | 35:$B2EB | 0x6B2FB | death transform of $A2 |
| $9F | aimed shot ($A2) | 38:$BC62 | 0x71C72 | shape $80, contact 6 |
| $A0 | fan shot ($9E and $A2) | 38:$BC62 | 0x71C72 | shape $8F ($9E) / $8E ($A2), contact 4 |
| $45 | collapsing floor ×2 | 35:$B32C | 0x6B33C | idx 37 (32,136) and idx 38 (224,136), sub $AA, flags $92 = **solid platform** (flags & 3 = 2) |

Contact damage (bank $3A $8413+type): $9E 8, $A2 8, $9F 6, $A0 4.

#### A.2 Room (stage $0A, screen $10, layout $10; section 4, descriptor $30 = 1-screen boss room)
- Walls are solid at x<16 and x≥240. The ceiling is solid down to y=32. The bottom row y=208-223 is
  collision type **$30**: spikes [?]. It sets the `$3D` latch; the disassembly calls $30 "ladder",
  but DATA_REFERENCE gives $40 as the ladder.
- There are three solid 32-px ledges at y=128-143: x 48-79, 112-143 and 176-207. The outer gaps
  (x 16-47, 208-239) have **no tile collision**. The two $45 entities cover them as solid-platform
  sprites, so the player enters on fake floor.
- $45: when the player X is **exactly $40**, it copies a 67-byte nametable record (bank $35 $B480,
  0x6B490) and cracks (sub $AB) for 31 frames. Then it falls as sub $AC under gravity and puffs out at
  Y=$D0 (type $80 sub $62). Both floors trigger on the same frame that starts the fight, which leaves
  two pits over the spikes.
- Auto-scroll (fixed L_C98F, ½ px/frame) belongs to the long first corridor section. The boss room is a
  locked 1-screen section [?].
- Both roaches are sprites. No IRQ split, game_mode 0. The wall holes are **nametable writes**
  (L_BC71 upward / L_BCDA downward, 38:$BC71/$BCDA): a 2×2-tile segment every 4 frames, 4 segments,
  sound $2C each. They use the template at $BD43 and tile pairs at $BD56 (row pick $BD4E).
  The PPU addresses are hard-coded:
  - $9E: $215E upward, then $209E downward. That is columns 30-31, rows 4-11 = the upper right wall, y 32-95.
  - $A2: $231E upward, then $225E downward. That is rows 18-25 = the lower right wall, y 144-207.
- Screen $11 (layout $00, section 5, descriptor $00) is the hidden screen behind the right wall. Each
  roach is moved there (X=$18, 24 px past the room's right edge) and walks **left** into the room to X=$D8.

#### A.3 CHR / palette
- Boss section 4 gives stage bank $2A $B560[4] = **$39** (0x55574). That is bank $29 directory
  $B800/$B860[$39] -> stream at $BCA4 (0x53CB4).
  - SP2 = (colours: read from the cited address), SP3 = (colours: read from the cited address).
  - $60 tiles from bank $02 $8400 go to PPU $1A00-$1FFF.
- Anim bank $DFFA[type] is the same for $9E and $A2. **Their sub-type sets are shared:**
  - $A2 riding forms by wall ($BC1E): $50 floor, $52 left wall, $54 ceiling, $56 right wall.
  - Each form +1 = turning form; +8 / +9 = attack forms.
  - $9E only uses the ceiling forms: $54 walk, $5C/$5D fire. So $9E is the same roach locked to the ceiling.
- No mid-fight palette change.

#### A.4 Intro and $9E AI (38:$B82E)
1. **Init frame:** $32/$33 = 0, **player_state = $10** (walk-in, bank $3C $8C49: walks right
   to X=$40, then state 0). The boss forces the walk-in itself.
2. **Gate $B842:** waits for player X == $40. Then $0132 = $8F (meter on).
3. **$B858:** `player_death_freeze` ($FD9C) queues music $11, sets player state 9, and stores
   $0146 = this slot. After that the bar fills by 1 every 8 frames with sound $29, up to $BF = 28 (224 f).
   The bar is not zeroed first [?].
4. **At full:** player_state = 0. **The player is free before the roach appears.** Then the breach:
   upward hole rows from $215E (4 × 4 f).
5. **Teleport:** X=$18 scr $11, flags $98 (inert cleared). It marches with `entity_facing_dispatch`
   (spawn xvel 1.0, spawn facing = L) to X=$D8 (64 f). Then the downward hole from $209E (4 × 4 f).
6. **Fight ($B8F1):** Y stays at 48 (hanging under the ceiling). There is no gravity.
   - **Walk:** `entity_horiz_dispatch` probe $38. It reverses at walls. The sprite flip is forced off.
   - The volley timer `var5` counts down. The first walk has var5 = 0 from spawn, so it runs **256 frames** [?].
   - **Volley:** r = ($E6 + $E5) & 1. Sub $5C + r. Fan size $B9D5[r] = 2 / 0.
   - **Release:** at anim phase ≠ 0 with sub-frame 0. Then it waits until sub-frame 8, sets `ent_hp` = 30
     (idle, anim held) and goes back to sub $54.
   - **When idle ends:** L_B9AF with r1 = ($E5 + $E7) & 3 (stored to $E5) sets the walk/volley timer
     $B9D7[r1] = 60/90/120/90 f. r2 = (prev + $E6) & 1 sets dir $B9DB = R/L and speed $B9DD:
     **right 1 px/f, left 2 px/f**.
7. **Fan shots $A0:** spawn offset $54+n, sub $08, velocity tables $B9E0-$B9EE.
   - Size 0: **one** shot straight down at 1.0 px/f.
   - Size 2: **two** shots, down-left and down-right at ≈0.71/0.71 px/f.
   - The header comment "1-3 shot fans" is wrong. The loop exits after n = 1, so it fires 1 or 2.

#### A.5 Handoff $49 (35:$B29E), one frame
Sound $25 and a 16-way burst (L_AE81) at the dead ceiling roach. Then `entity_deactivate`
(spawn_idx -> $FF, PC cleared; **xvel is kept**). It sets type $A2, X=$18 scr $11, Y=$C0,
hp 14, dir L, shape $D4, sub $50, entity_tick = 0, and the hole cursor var1/var2 = $1E/$23 ($231E).
There is no pause: roach 2 starts drilling on the next frame.

#### A.6 $A2 AI (38:$B9EF)
1. **Upward hole** from $231E. Then it marches left with `entity_facing_dispatch`. The speed is the
   leftover xvel of $9E (1 or 2 px/f [?]). It stops at X=$D8 and digs the downward hole from $225E.
2. **Circuit set-up:** xvel = yvel = 2.0 px/f, dir $06 (down-left), corner c = `ent_hp` = 0.
   L_BBF4 writes a random $B9D7 value (60/90/120/90) to **$0497 = var5 of slot $17**.
   That slot is hard-coded; it is the roach's own slot only because it spawned in $17.
3. **Ride ($BA5A):** it moves on both axes every frame. One axis presses into the surface, the other slides.
   - Vertical probe $BC06[c] ($2E/$30); a hit turns the corner when c is odd.
   - Horizontal probe $BC0A[c] ($38/$3A); a hit turns the corner when c is even.
   - Legs ($BC02): c0 floor going left ($06), c1 left wall going up ($0A), c2 ceiling going right ($09),
     c3 right wall going down ($05). That is a clockwise loop around the room, clear of the ledges.
4. **Corner:** nudge by $BC0E/$BC12 (±8, ±8). Sub +1 (turning form) and wait for anim sub-frame 6.
   Then c = (c+1) & 3, nudge by $BC16/$BC1A (±4 on one axis), new dir $BC02[c], riding form $BC1E[c].
5. **Attack:** `var5`-- on ride frames (not during turns). At 0: sub += 8 + (($E6 + $E4) & 1).
   It fires at anim sub-frame 0, ends at sub-frame 8, sets `var6` = 30 (the pause before the next leg)
   and sets sub = (sub-8) & $FE.
   - **var5 is never reloaded.** After the first attack it wraps, so later attacks come every **≈256 ride frames** [?].
   - **Odd form = aimed $9F:** 16-dir `entity_distance_calc`, velocities $BC22/$BC36 (X), $BC26/$BC3A (Y),
     ≈2 px/f. dir from $F796. Spawn offset $57+c.
   - **Even form = 4× $A0, away from the wall it is on.** Two diagonals ($BC5A[2c], [2c+1]), two shots
     on each, at ≈22° and ≈68° off the axis. Velocity pairs (0.38, 0.92) / (0.92, 0.38) px/f
     ($BC4A-$BC59). Spawn offset $5B+i.
6. **$9F/$A0 ($BC62):** they fly on their vector and are removed when `ent_y_screen` ≠ 0.

#### A.7 HP / bar
- The boss slot is $0146 = $17, for both roaches.
- bank $3A L_830F (0x7431F): on a boss hit `$BF = hp`. **If the type is $9E: `$BF = hp + 14`** (3A:$837E).
  So roach 1 drains 28 -> 14, and roach 2 drains 14 -> 0.
- Hits give 48-frame i-frames (stun $30).

#### A.8 Damage
- $9E and $A2 have identical rows (bank ($20|w) $B700+type; w=0 at 0x417AE / 0x417B2).
- **Best = Ring Boomerang (2), Drill Bomb (2).** Buster 1. Tink (0): Rain Flush, Balloon, Skull Barrier.
- Flash Stopper = 0, so neither roach can be frozen.
- $9F/$A0: 0 to everything; Skull Barrier $FF destroys them.
- Both roaches are shootable all the time (shape $D4 is never changed). While digging they sit behind
  the right wall, at scr $11.

#### A.9 Death
- $9E -> $49 (above).
- $A2 -> $4A (35:$B2EB): 16-way burst (L_AE7C), sprite cleared. It waits until slots $05-$16 are all empty and
  player_state = 0. Then: fanfare $0C, player_state $0B (victory), `ceremony_timer` = $FF, weapons cleared.
- State $0B teleports out (state $08). bank $39 L_8C85 sets the fortress bit in $AA and returns to the Cossack map.

#### A.10 Porting traps
- One slot, two types. Meter offset +14 only for type $9E. $0146 must stay on the slot through the transform.
- L_BBF4 writes slot $17's var5 by absolute address.
- The holes are hard-coded nametable addresses, and the roach steps through the hidden screen $11.
- The fake floors are solid-platform entities that fall at the frame the walk-in ends (X == $40).
- The $A2 attack timer is never reloaded; keep it frame-exact or decide on purpose.
- The march speed of $A2 is the leftover $9E xvel.

---------------------------------------------------------------------------------------------

#### Reuse verdict (Cockroach Twin)
- **Easiest Cossack boss.** It is all sprites, game_mode 0, with no split.
- **One file, two forms.** The ceiling walker ($9E) and the perimeter rider ($A2) share one bar. Use the
  existing MM4 boss shell (`mm6_boss4_*.c` pattern: body in slot 8, `en_boss_hits`, 48-frame window).
  - Mirror the $49 handoff by switching the object's form in place, without a new spawn.
  - Show the bar as hp + 14 while in form 1.
- **Wall holes.** These are four 2×2-tile NT writes per breach: `en_put_cell` with the bank $38 $BD43/$BD56
  templates, read from the ROM.
- **Collapsing floors.** The two $45 floors are an MM4 enemy type. Check `mm6_enemies4_*` for an owner
  [?]; otherwise it is a small solid-platform object.
- **Walk-in.** The forced walk-in (player state $10 to x $40) maps onto the mod's boss-door walk.

### 2.4 Cossack 4 boss (stage $0B, bank $2B, screen $13): "Cossack Catcher", claw machine, cannot be killed

#### B.1 Entities
| slot | type | role | entry / file | spawn |
|---|---|---|---|---|
| $17 | $92 | machine base (the boss; hit and contact) | 3D:$B65D / 0x7B66D | idx 36 (192,47), code $5E, sub $7A, shape **$EC**, hp **28**, flags $94 |
| $16 | $93 | claw sprite (no AI: RTS) | 3D:$BA8A / 0x7BA9A | idx 37 (192,87) = base+40, sub $6E (claw idle), shape 0 |
| $15 | $01 | extra body sprite (behaviour RTS at 3A:$8823; DATA_REFERENCE's "player effect" label does not fit here) | — | idx 38 (192,47), sub $83, shape 0 |
| any | $94 | claw shot (moves only) | 3D:$BA8B / 0x7BA9B | shape $8E, contact 2 |

- Contact damage: $92 8; $93 and $01 0.
- The base writes the flags of slots $15/$16 ($053D/$053E) and syncs them every frame (L_B9C1):
  slot $15 = base X/Y; claw slot $16 = base X, base Y+40.

#### B.2 Room (layout $15; section 10, descriptor $30)
- Tile floor: x 0-127 at y=176; a raised step at x 128-255 at y=144.
- **The machine body is BACKGROUND.**
  - Intro: `$1C` = $14, `$1B` = $80 redraws hidden screen $14 (section 11, descriptor $00, layout $16 =
    empty collision) into the other nametable.
  - Then **IRQ game_mode 6, split line $90**. Above the line, NMI uses `$69/$6A` for X and `scroll_y`;
    the IRQ handler $C235 at line 144 switches to PPU $2240 with scroll 0,0, so the floor is static.
  - The boss drives the layer every frame (L_B9A7):
    - `scroll_y` = $2F − baseY. On borrow it subtracts $10 more and sets `camera_x_hi` bit 1 (nametable B).
    - `$69` = $C0 − baseX, `$6A` = `camera_x_hi`.
  - So baseX=$C0, Y=$2F is the home position, where the layer scroll is 0.
- Motion limits: hover heights $BA70 = $2F/$3F/$3F/$4F. Patrol bounces at X<$28 / X≥$E0.
  Dive floor: baseY $77 if X<$58, else $5F.

#### B.3 CHR / palette
- $B560[10] = **$26** (0x5757A) gives the bank $29 stream at $BB3D (0x53B4D). SP2 = (colours: read from the cited address), SP3 = (colours: read from the cited address).
  Streams:
  - bank $18 $AC00 ×$30 tiles -> PPU $0B00 (BG)
  - bank $24 $B800 ×$80 -> $0000 (BG: machine art [?])
  - bank $02 $8B00 ×$20 -> $1A00
  - bank $02 $8F00 ×$10 -> $1C00
  - bank $02 $A000 ×$30 -> $1D00
- The intro fades **BG palettes 2-3** ($0608-$060F and fade copy $0628) to $BA60 (0x7BA70):
  (colours: read from the cited address). It starts at −$30 and steps +$10 every 16 frames (4 steps); colours below 0 clamp to $0F.
- The end restores BG 2-3 from $BA60 and **sprite 2-3** from $BA68 (= the stream palette).

#### B.4 Intro and AI state machine (behaviour PC values in bank $3D)
| PC | behaviour |
|---|---|
| entry | `player_death_freeze`: music $11, state 9, $0146 = $17. Waits for state 9. Then the redraw of screen $14. |
| $B678 | Waits for the redraw. Then entity_tick = 0, split $90, game_mode 6, fade level $30, init $69. Fades in 4 steps. Then shot timer `ent_angle` = 120, $0132 = $8F, entity_tick = 0, **$BF = 0**, flags $90 on $15/$16/$17. |
| $B6E1 | Meter +1 every 8 f with sound $29, up to 28. Then player_state = 0 and fall-through to hover. **First hover delay = `ent_hp` = $F0 (240 f)**, the leftover of the fade counter. |
| $B702 hover | `ent_hp`--. Nothing else runs here: **no shots, no grab check, no HP-floor check**. At 0 the claw goes back to sub $6E. |
| $B719 | r = ($E4 + $E5) & 3 (stored to $E5). Target Y = $BA70[r]. dir up/down. |
| $B742 | Moves 1 px/f to the target Y, then shots and grab check. |
| $B75C | r = ($E4 + $E5) & 1. Patrol length $BA74 = 180/120 f. Faces the player. |
| $B778 patrol | Moves at xvel 1.0 (spawn), bounces at $28/$E0. If \|dx\| < 16: r = ($E4 + $E5) & 7 (stored to **$E4**); r = 0 -> **dive** ($B865). At the end of the patrol: hover 120 f. |
| L_B7CE shots | `ent_angle`--. At 0 it reloads $BA76 (90/120 by ($E4 + $E5) & 1) and fires three $94 (sub $18, offset $52/$53 by facing; table $BA78-$BA89): **ahead** 2.0 px/f, **straight down** 2.0, **diagonal down-forward** 1.39/1.39. |
| L_B83D grab check | Runs on climb/patrol frames. If player_state < 2, it moves baseY by +40 (to the claw), sets shape 0 and calls `entity_same_screen` (player overlap test [?]). Carry clear -> **GRAB**. So touching the claw grabs you, without a dive. |
| $B865 dive | +4 px/f down to the dive floor ($77/$5F), then the same grab test. A miss goes to $B93A: climb back 1 px/f to the hover Y, then hover 60. |
| GRAB L_B8A9 | `ent_hp` = 30. Claw sub **$6C** (closed). **player_state $0C**, player sub 7, $32/$33 = 0, player yvel = $FC.00. |
| $B8DB | Pins the player at the claw (L_B9E3: claw X, base Y+40) for 30 f. Then rises 1 px/f to Y=$2F, then holds 60 f. |
| $B90A/$B915 | Claw sub **$6D** (open) drops the player. The base settles +4 px/f to Y=$37, then hovers 60. |
| L_B94C | HP-floor end check. It runs after every non-hover state (see B.6). |

**Player state $0C (bank $3C $8850, 0x78860):**
- While the claw sub is $6C nothing happens; the boss moves the player.
- Once it opens, `entity_player_collide` runs until landing. On landing: sub $11, **state $06 (hurt), −6 HP** (not from the contact table).
- If HP reaches 0: $B0 = $80, `$3D` = $FF (kill latch), state 0.

#### B.5 Children
- **$94:** shape $8E (contact, not shootable), hp 0, no death type. It flies straight with
  `entity_facing_dispatch` + `entity_vert_dispatch_raw` and has no despawn of its own [?].

#### B.6 HP and the 2-HP floor
- The bar is ent_enemy_hp itself ($BF = hp on each boss hit, L_830F, 48-frame i-frames).
- **bank $3A 3A:$833A (0x7434A):** if stage_id = $0B and `camera_screen` = $13, any damaged entity's HP is clamped
  to **≥2**. The fight therefore takes 26 damage, and the boss never dies from damage. $84E3[$92] = 0 is never used.
- **L_B94C:** when hp == 2 and player_state < 2:
  - $0130/$0131/$0132 = 0 (all meters off), `ent_stun` = 0.
  - Restores the palettes.
  - Boss PC -> **$B9F3 flee**.
  - player_state **$0D**, weapon slots cleared (`entity_deactivate_y_x4`), `$04F8` = 60.
  - Player faces left, or right if X ≤ $2C.
- The claw is always sub $6E when this fires: grab/drop states run with player state ≥ 2, and hover sets $6E.

#### B.7 Damage
- Row $92 (w=0 at 0x417A2).
- **Best = Dust Crusher (2).** Buster / Rush / Wire / Ring = 1.
- Tink (0): Rain Flush, Balloon, Dive Missile, Drill Bomb, Pharaoh Shot, Skull Barrier.
- Flash Stopper = 0 (cannot be frozen).
- The base is always shootable (shape $EC is never toggled). Claw and body sprites are not hit targets.
- $94: 0 to everything; Skull Barrier $FF.

#### B.8 The end: Proto Man / Kalinka / Cossack scene (no death, no fanfare)
1. **Flee ($B9F3):** climbs 1 px/f to Y=$2F, then slides 1 px/f to X=$C0. Every frame it writes `$04F8` = 60,
   which holds the player's countdown. At $C0/$2F the layer scroll is 0, so leaving split mode does not jump.
   game_mode = 0 (unless it is already 8). Then it waits for sub $76.
2. **Player state $0D** (3C:$8895, 0x788A5): walks to X=$2C, stands facing right, and counts `$04F8` down.
   At 0: slot $13 = **type $A4 (Proto Man)**, sub $78, X=$D8, Y=0, flags & $A0.
3. **$A4** (35:$A9B6, 0x6A9C6):
   - Falls with gravity (anim held) to Y=$84 and plays the landing anim. At phase 4: sub $79 (standing).
   - Clears slot $14 and spawns **type $A3 (Kalinka)**, sub $74, at ($C8,$84) with entrance delay 60.
   - Proto Man holds 60 f, then sub $78 (beam) with phase forced to 4. At phase 2 he accelerates up
     (+$40 sub/frame) and is removed off the top.
   - **No sound is queued: no whistle, no teleport SFX. The music ($11) is not changed** [?].
4. **$A3 Kalinka** (35:$A971, 0x6A981):
   - After the delay she walks left 1 px/f to X=$88.
   - Then: split line **$B8**, **game_mode 8** (IRQ $C2A0: PPU $2800, nametable 1, scroll 0,0 below line 184),
     `$6C` = `$6D` = 0, **player_state $0E**.
   - She faces right once `$6C` = 1.
5. **Dialogue state $0E** (3C:$891A, 0x7892A):
   - Message `$6C` (pointers $95F2/$95F5, 0x79602; text from 3C:$94D1, 0x794E1) prints 1 char per frame
     at PPU $2844 / $2884.
   - $FD = newline. $FE = wait for A/B with a blinking cursor at $28AF, then both rows are cleared.
   - The end byte runs action $8A6A/$8A6D[`$6C`] every frame. **Each action is gated so it runs once.**
   - **msg 0 (Kalinka's plea) -> action 0 ($89E5):** only if slot $17 sub > $76. It sets slot $17 sub **$76**
     (Dr. Cossack jumping out), faces it left, yvel = +2.83.
     The boss then runs $BA36: gravity, drifting left 1 px/f, down to Y=$80. Then `$6D` = 0 and `$6C` = 1.
   - **msg 1 (Cossack: "OH, KALINKA... MEGAMAN, FORGIVE ME!") -> action 1 ($8A04):** only while slot $16
     (the claw) is sub $6E.
     - BG palettes 1-3 go black.
     - Slot $16 -> **type $A5**, sub $78, X=$68, Y=0.
     - Slot $15 -> **type $3C** (5 type $3B explosions, 6 f apart, sound $28).
   - **$A5** (35:$A000, 0x6A010): falls to Y=$A4. At landing phase 4: sub $71, `$6D` = 0, `$6C` = 2, and
     slot $14 (Kalinka) hflip is cleared.
     - The text is "YOU BETRAYED ME, PROTOMAN!! I'M GONNA BREAK YOU, MEGAMAN!!", so $A5 is the speaker:
       Dr. Wily (hologram?) [?]. The sprite was not checked.
   - **msg 2 -> action 2 ($8A5B):** player_state **$08** (teleport out, sound $41), transition timer = 1.
6. **Stage end:** bank $39 L_8C85 sets bit 3 of $AA. If $AA = $0F, it runs the **mid-game story scene**
   (39:$90C7, visual set $40 on pseudo-stage $12). Otherwise it returns to the Cossack map.
   There is no victory fanfare and no state $0B for this stage.

#### B.9 Porting traps
- The body is BG on a split layer driven by the boss's X/Y (mode 6, $69/$6A/`scroll_y`, nametable flip on wrap).
  The flee must finish at $C0/$2F before the split is dropped.
- Hard-coded slots: base $17, claw $16 (its sub $6C/$6D/$6E is read by player state $0C and by dialogue
  action 1), body $15. The cutscene uses $13 (Proto Man) and $14 (Kalinka), and reuses $15/$16.
- The HP floor sits in the shared damage routine and is keyed on stage+screen, not on type.
- There is no HP check during hover, so the end scene waits for the next non-hover frame with the player grounded or airborne.
- The grab is an overlap test every climb/patrol frame, not only on a dive. The drop damage (6) is applied on landing.
- The first hover is 240 f (leftover fade counter).
- The scene runs on the `$6C/$6D` handshake between four actors and the player-state handlers. The
  dialogue actions rely on sub-type latches to run only once.

---------------------------------------------------------------------------------------------

#### Reuse verdict (Cossack Catcher)
- **Body.** A BG body above an IRQ split (mode 6, line $90, the upper layer scrolled by the boss) is the same
  layer technique as Mothraya [?]: a mod-written split with the hidden screen $14 picture on the free page.
- **Grab.** The grab (player state $0C: carried, held 60 f, dropped, 6 damage on landing) needs a
  player-control hook. The MM6 engine has no grab state; the nearest existing code is the MM3 Wily 1
  current push [?]. This is new work.
- **No death.** The hp-2 floor and the scripted ending mean no death handler. The rescue scene (§2.4 B.8) is
  a cutscene:
  - dialogue box on an IRQ split at $B8
  - three messages
  - the Proto Man / Kalinka / Cossack / Wily actors

  The mod can play it with its own scene system (`mm6_scene3.c` did MM3's scenes) or skip it.
- **The fight itself is moderate. The scene is most of the work.**

---

## 3. Wily Castle bosses


Sources: `mm4/src/bank35.asm` $A02D-$A796, $B3FD-$B4EA; `bank3B.asm` $B430-$B597 and $B780; `bank3A.asm` (damage);
fixed IRQ/NMI code. Every number was re-read from the Rev 1 ROM. File offsets include the 16-byte header.

### 3.1 Metall Daddy [?]: Wily 1 (stage $0C, bank $2C, screen $14)

#### A.1 Entities

| idx | type | entry | at (x,y) | shape | hp | flags | role |
|---|---|---|---|---|---|---|---|
| 34 | **$A6** | bank35 $A02D (file 0x6A03D) | (184,171) | $ED | 28 | $94 | boss (body hitbox + eye sprites); boss slot |
| 35 | **$67** | bank3A $8824 = RTS stub | (184,171) | $ED | 0 | $94 | upper body hitbox, driven by $A6 through hard-coded **slot $16** |
| (spawned) | $AA | bank35 $A42A (file 0x6A43A) | ceiling | $80 | 1 | table | falling Met minions |
| (spawned) | $01 sub $7E | effect | (x, $B4) | 0 | - | - | launch dust, harmless |

- Slots are filled from $17 down (`find_free_slot_x` $FB5C), so the boss lands in $17 and $67 in $16.
- The code writes $053E/$0346/$038E (slot $16 flags/x/y) directly.
- The victory sequence ($29) clears slots 8-$16, which assumes it runs in slot $17.
- Port: fixed slots, boss = $17, upper hitbox = $16.
- Hitbox $2D: contact half sizes W 48 / H 32, weapon 42 / 22 (tables $F9F4/$F9B4/$FB1C/$FADC).
  - Two of them stacked: $A6 at the body origin, $67 at origin y - 38.

#### A.2 Room and the BG body (IRQ mode 9)

- **Body: mostly BACKGROUND.**
  - Room screen $14 (layout $14) is in NT $2000: backdrop, floor blocks at layout rows 6-7 (y >= 192).
  - At the intro the boss redraws **screen $15** (`$1C=$15`, `$1B=$80`, progressive writer $E35C) into **NT $2800**. That writer uses $28xx in horizontal sections, and the stage uses horizontal mirroring, so $2800 = $2C00 and is separate from $2000.
  - Screen $15 is blank except blocks $D2-$DA (layout rows 5-7, cols 4-6, about 96x80 px at x 128-223, y 160-239): the giant helmet/body.
- **Split, game_mode 9** (IRQ handler $C2BF):
  - Above scanline $C0, the NMI uses `scroll_x = $69`, NT = `$6A` (= 2), `scroll_y` (modes >= 9 take the alternate scroll).
  - At line $C0 the IRQ sets PPUADDR $2300 with scroll 0: NT $2000 rows 24-29 (the floor), unscrolled.
  - **The boss moves by scrolling the whole upper layer:** `$69 = $B8 - x`, `scroll_y = $D9 - y` every hop frame ($A1E3). The upper layer must therefore contain nothing but the body.
- **Rising** ("Met stands up"), 6 stages, one every 4 frames (var5 & 3):
  - `scroll_y = $A340[s]` = 8,$10,$18,$20,$28,$30.
  - Slot $16 y = `$A346[s]` = $AB..$83 (8 px per stage).
  - L_A27F rewrites NT $2800 rows 25-29, cols 18-27 (PPU $2B32/$2B52/$2B72/$2B92/$2BB2, 10 tiles each) through the $0780 buffer:
    - first a blank template ($A3D8), then the **last k strips** of the 5-row strip table $A38C (selector $A34C = 0,4,3,2,1,0 -> offsets $A387) copied to the top k rows
    - row PPU addresses re-stamped from $A3CE
  - Net effect: the helmet (layout rows 20-24) stays put relative to the layer. A new body row is inserted below it each step, while the bottom (foot) row stays on the floor line (screen y 184-191).
  - At stage 0 (buried) all 5 rows are drawn but sit below the split, so only the helmet shows.
- **Sprites:**
  - $A6 draws a 4-sprite overlay (sub $7B idle / $7C slam), tiles $F0/$F1, palette 1, about 20 px above the origin [?eyes].
    - $7C (33 phases, 2 f each) jitters between frames $D7-$DA.
    - The overlay only shows when $A6 is not inert (stages 4-5 and later).
  - $67 draws sub $7D (frame $DB, tile $F2, palette 3) [?].
  - Anim bank $0D for both (`$DFFA`).
- Arena limits are hard-coded: x clamp [$28,$D8], landing y $AB, minion floor $B9, dust y $B4. There is no tile collision.

#### A.3 CHR / palettes

- Boss room = **section 7** (stage $0C descriptors $B530: lengths 3,5,1,4,2,4,1,1 -> section 7 = screen $14, descriptor $30). Corridor = section 6 (screen $13, B560 = 0).
- `$B560[7]` (file 0x59577) = **$42** -> bank $29 entry $42, ptr $BD51 (file 0x53D61):
  - SP2 (colours: read from the cited address), SP3 (colours: read from the cited address)
  - bank $1C $8000, 32 tiles -> PPU $1A00 (file 0x38010)
  - bank $1C $8300, 16 tiles -> $1D00 (file 0x38310)
  - bank $02 $A300, 16 tiles -> $1F00 (file 0x6310; holds the boss overlay tiles $F0-$F2)
- `$B550[7]` = 1 (BG palette set 1, $B590 + 20).
- The BG body tiles ($B1-$FF in the strips and layout blocks) come from the stage BG CHR [?].
- Mid-fight palette:
  - The intro fades BG1-2 ($0604-$060B and $0624 copy) from $A41E minus $30/$20/$10/$00, one step per 8 frames.
  - L_A331 calls `palette_cycle` and clears stun whenever the boss is inert, which cancels the hit flash while it is buried.

#### A.4 Intro and AI

- **Freeze:** $A02D calls `player_death_freeze` until player state = 9 (boss music $11). It then starts the screen-$15 redraw and falls through.
- **$A046 setup** (once the redraw cursor is 0):
  - `entity_tick = $BF = 0`, var6 = 1, `scroll_y = 8`
  - `$6A = 2`, split `$C0`, `game_mode = 9`
  - slot $16 flags $90, `$0132 = $8F` (meter on), fade level `ent_hp = $30`
- **$A07B fade:** 4 steps x 8 f.
- **$A0B4 meter:** +1 every 8 f with sound $29, to 28 (224 f). Then player state 0.
- **$A0D5 rise:**
  - Waits `ent_hp` frames (0 the first time; 180/240 after a burial).
  - Then stages var6 = 1..5, every 4th frame.
  - Each stage sets scroll_y and slot-$16 y, sets flags inert bit from `$A359[s]` (inert for s 0-3), redraws the strips, and calls L_A331.
  - After stage 5: var6 = 4, `shape |= $40` (shootable).
- **$A127 hop delay:** `$E4 += $E5 + C` (written back to $E4), bit 0 -> `$A354` = **60 or 120 f**.
- **$A140 aim:** `entity_x_dist_px` picks the class:

| class | \|dx\| | xvel | yvel (up) | airtime about |
|---|---|---|---|---|
| 0 | < $40 | $01.05 | $04.E5 | 39 f |
| 1 | $40-$57 | $01.6A | $05.A9 | 45 f |
| 2 | >= $58 | $01.BD | $06.52 | 50 f |

  - Faces the player (`entity_set_facing`).
  - Spawns the dust (type $01 sub $7E at y $B4, shape 0).
- **$A190 hop:**
  - `entity_facing_dispatch`, hflip cleared, x clamped to [$28,$D8].
  - `entity_process_y_vel` (gravity $40).
  - Scroll/slot-$16 follow every frame: $0346 = x, $038E = y - $26.
- **Landing** (y > $AB, clamp $AB):
  - sub $7C, `ent_hp = $5A` (90 f).
  - If the player state is 0 (standing) or 2 (sliding): **`quake_stun ($AD) = $5A`** (90 f). An airborne player is safe; this is checked on the landing frame only.
- **$A203 quake:**
  - While `ent_hp >= $1E`: split line = $BE / $C0, alternating every 4 f (screen shake).
  - At < 30 f left: split back to $C0, sub $7B, and **drop 4 minions** (L_A2CA).
  - When `ent_hp = 0` -> $A22A.
- **$A22A sink:**
  - `shape &= ~$40` (shots tink).
  - Stages 4,3,2,1,0, every 4 f, same tables (stages 0-3 inert).
  - Then var6 = 1, rest = `$A352[($E4 += $E5 + C) & 1]` = **180 or 240 f**, PC $A0D5.
  - The body stays at the x where it landed (`$69` is kept), and the next hop starts from there.
- Cycle: rise (20 f) -> wait 60/120 -> hop -> 90 f quake (minions at 60 f) -> sink (20 f) -> buried 180/240 -> rise...

#### A.5 Minion $AA (falling Met), L_A2CA / $A42A

- **Set pick:** `$E4 += $E5 + C`, & 3 -> `$A377` = 3,7,11,3. Minions k = 3..0 take X = `$A35F[set - (3 - k)]`, which gives three possible sets:
  - x 38/68/98/C8
  - x 18/58/A8/E8
  - x 50/70/90/B0
- **Per k** (delay `$A36B` / dir `$A36F` / flags `$A373`):

| k | position | delay | walks | flags |
|---|---|---|---|---|
| 0 | leftmost | 16 f | left | $94, inert |
| 1 | | 0 | left | $90 |
| 2 | | 0 | right | $D0 |
| 3 | rightmost | 16 f | right | $D4, inert |

  - The outer pair is inert until its delay ends.
- **Spawn values:** y 0, hp 1, shape $80 (contact only; shots pass through), xvel 1.00, yvel 0.
- **Behaviour:** falls with gravity, anim held, to y $B9 (185).
  - Then anim sub $86 (5 phases x 5 f). At phase 1, tick 4: y -= 3 and shape $C0 (now shootable).
  - At phase 4: sub $89 and walks 1 px/f in its direction with no wall check, off screen.
- Contact 3. Dies to anything that does damage (row $AA: 1 for all but Balloon). Flash Stopper $FF = freezable.

#### A.6 Wily 1 mid-stage: types $C3 and $B7

- **$C3 (idx 24 scr $0D, idx 25 scr $0E; entry bank35 $B3FD, file 0x6B40D): an appearing-block sequencer** for a pit section.
  - After 180 f it walks a script picked by screen: `$B4C3[scr - $0D]` -> 3-byte records at $B4C5 (Y, X, flag).
  - Each record spawns a type **$60** (behaviour = RTS stub) with sub $11, flags **$92 (renderable + solid platform)**, shape 0, and sound $39.
  - Sub $11 anim: 32 phases x 5 f, then frame 0 = delete, so each block lives about **160 f** (4 materialize frames, then hold).
  - Flag > 0 spawns the next record in the same frame; 0 waits 60 f; < 0 jumps the cursor to the byte after the record (loops).
  - Screen $0D: 5 blocks in turn, then loop. Screen $0E: a pair, then 5 singles, then loop.
  - Port: Yoku-style timed blocks, about 2-3 visible at once.
- **$B7 (bank3B $B780): a regular enemy** (floor skater, probably Garyoby [?]), also used in other stages.
  - Cruises at 0.75 px/f, rushes at 2 px/f when |dy| < 8, turns at walls and ledges.
  - hp 3, contact 2. Buster 0 = tink; best Ring 3.

#### A.7 HP, damage, death

- **HP:** $A6 is the boss slot ($0146 is set by its own freeze call). It has `ent_enemy_hp` 28; L_830F copies hp to `$BF` and gives 48 f i-frames (stun $30).
  - Stun does not count down while inert (the renderer skips inert entities). L_A331 clears it each stage.
- **Weapon rows:** $A6 = bank ($20|w) $B700+$A6 (w=0: file 0x417B6). $67 = +$67 (0x41777).
  - $67's row is all 0 with bit 6 set, so **every shot tinks off the upper box**. Only the lower box ($A6) takes damage.
  - Best = **Ring Boomerang (2)** and **Dust Crusher (2)**; buster 1.
  - Tink (0): Balloon, Dive, Drill, Skull. Rain Flush 0 does nothing.
  - Flash Stopper 0: not freezable.
- **Hit windows:** $A6 must be non-inert (rise stages 4-5, waiting, hopping, quake, first sink step) and have shape bit 6 set:
  - set from spawn ($ED) and after each full rise
  - cleared from the start of each sink until the next full rise
  - so shots tink during the sink and during the following rise
- **Contact:** $A6 7 and $67 7 (bank3A $8413+type, file 0x74423+type).
  - **$67 stays live while buried:** slot $16 flags $90, at y $AB = 171 over the burial spot. Standing near the helmet costs 7.
  - $A6 contact only applies when it is not inert.
- **Death:** hp 0 -> type `$84E3[$A6]` (file 0x744F3+type) = **$29** (bank35 $A8EE victory sequence):
  - BG palettes 1-3 go black (hiding the BG body)
  - slots 8-$16 are cleared
  - sub 0
  - type $3C spawned
  - sprite palette 0 strobes for 144 f
  - then split line $88, `$69=$6A=camera_x_hi=game_mode=scroll_y=0`, fanfare $0C, player state $0B, `ceremony_timer = $FF`

#### A.8 Porting traps

- **Body = BG layer scrolled by an IRQ split.** In the MM6 engine, a 96x80 BG-tile object (layout blocks + 5 rewritten rows) has to move as a unit with the boss x/y, with a fixed floor band below line 192. Options:
  - reproduce the split, or
  - redraw the body as big sprites / a BG patch
- The rise is not a scroll reveal: the helmet is fixed and the rows are re-ordered. Port the "last k strips" rule.
- The hitboxes are two huge contact boxes (96x64 each), 38 px apart. The upper one is always a tink box and stays live while buried.
- Hard-coded slots: boss $17, upper box $16 ($0346/$038E/$053E).
- The RNG writes back to $E4 (`ADC` without `CLC`), so outcomes depend on carry.
- Quake stun only affects state 0/2 on the landing frame. The screen shake is a split-line wobble ($BE/$C0), not a camera move.

---


#### Reuse verdict (Metall Daddy [?])
- **Body.** A BG body on a mode-9 split (above line 192 scrolled as one layer, the floor band fixed). This is
  the same split as Wily Machine 4: write the layer code once for both.
- **Rise and sink.** The 5-row strip re-ordering is new NT code, small enough for `en_put_cell`.
- **Minions.** The falling Mets ($AA) are a wave spawner like `mm6_boss3w_kamegoro.c`'s turtles. Their walk
  is the MM4 Met family already in `mm6_enemies4_drill.c` ($50/$56/$5C) [?].
- **Quake stun.** The quake stun (`$AD`, 90 f for a grounded player) matches Bright Man's rage stomp, which
  the mod already does (`mm6_boss4_bright.c`).
- **Two hitboxes.** The always-tink upper box ($67) must be an invisible contact object at y − 38 that stays
  live while buried.

### 3.2 Tako Trash [?]: Wily 2 (stage $0D, bank $2D, screen $15)

#### B.1 Entities

| idx | type | entry | at (x,y) | shape | hp | flags | role / likely slot |
|---|---|---|---|---|---|---|---|
| 26 | **$AB** | bank35 $A487 (file 0x6A497) | (172,78) | $C0 | 28 | $94 | boss core (weak point); slot $17 |
| 27 | $AC | RTS stub (bank $35 $8824) | (200,52) | $ED | 0 | $90 | invisible upper body contact box (sub 0 = no sprite) |
| 28 | $AC | RTS stub | (200,120) | $D8 | 0 | $90 | invisible lower body contact box |
| 29 | **$AF** | bank35 $A5C0 (file 0x6A5D0) | (50,128) | $2B | 0 | $95 | circuit platform A, slot $14 |
| 30 | $AF | same | (98,64) | $2B | 0 | $95 | circuit platform B, slot $13 |
| (spawned) | $AD | $A5A8 (file 0x6A5B8) | (172,36) | $8D | - | - | lobbed bomb |
| (spawned) | $AE | $A5BD (file 0x6A5CD) | (148,108) | $9A | - | - | straight "ram" shot |

- $AB's own box 0: contact W16/H20 (but contact damage 0), weapon 10/10, so the target is about 20x20 around (172,78).
- $AC boxes:
  - $2D (W48/H32) covers x 152-248, y 20-84.
  - $18 (W56/H44) covers x 144-256, y 76-164.
  - Together they make the machine's right half solid-to-touch. Contact 8.
- **The machine is BACKGROUND.**
  - Screen $15 layout $15 has blocks $D8-$F4 across layout rows 1-5, cols 1-7.
  - Collision: floor top y 192 full width, plus a solid step x 144-255 from y 144.
  - No nametable writes and no split. The art just fades in through BG palettes 1-3.
  - The core is a 13-sprite part (sub $9B, frame $3C, anim bank $0D). It is hidden while the flags are $94 (inert) and shown from the end of the fade ($90).

#### B.2 CHR / palettes

- Boss room = **section 11** (descriptor lengths 3,2,3,1,1,4,1,1,1,3,1,1). Corridor = section 10 (screen $14).
- `$B560[11]` (file 0x5B57B) = $00 -> bank-$29 entry 0 is empty (`FF FF`), so **the boss room loads no CHR and no sprite palettes**. Everything comes from the corridor's entry `$B560[10]` = $40 (ptr $BD27, file 0x53D37):
  - SP2 (colours: read from the cited address), SP3 (colours: read from the cited address)
  - bank $22 $B900, 80 tiles -> PPU $0900 (BG tiles $90-$DF; machine art [?])
  - bank $08 $8E00, 32 tiles -> $1A00 (file 0x10E10)
- `$B550[11]` = 1 (BG set 1).
- **Intro fade** ($A487): every 8 f, BG1/BG2/BG3 (+$0624 copies) are loaded from rows $A6EB/$A6F7/$A703, 3 steps.
  - Final: BG1 (colours: read from the cited address), BG2 (colours: read from the cited address), BG3 (colours: read from the cited address).

#### B.3 Intro and AI

- **Fade and wake** ($A487): freeze (boss music $11), then the fade (`ent_hp` counter, 3 steps = 24 f). Then:
  - `ent_hp = $50`, `$BF = 0`, `entity_tick = 0`, `$0132 = $8F`
  - own flags $90 (visible and hittable)
  - **slots $14/$13 flags = $91** (the platforms become visible and solid)
- **$A4FB meter:** +1 per 8 f (sound $29) to 28, then player state 0.
- **$A51C attack loop:** every **80 f**, if a slot is free: `$E6 = $E4 + $E6 + C`, bit 0 picks the attack.
  - **0 -> ram shot $AE** (sub $9D):
    - fixed (148,108), shape $9A (box $1A W16/H16), contact 6
    - moves **left 2.00 px/f** forever: `entity_move_left_collide`, no tile collision, despawns off screen [?]
    - its height (y 108) only threatens a player who is up on a platform or jumping
  - **1 -> bomb $AD** (sub $9C):
    - fixed (172,36), shape $8D (W20/H24), contact 4
    - yvel **+4.00 (up)**, gravity $40, terminal -7
    - xvel = `|dx| / T` via `div16` (16-bit 8.8 quotient), with T = 58 f, or **40 f if the player y < $68**
    - **always moves left** (`entity_move_left_collide`), even if the player is right of x 172 [quirk]
    - each frame `entity_player_collide` probe $11 (gravity + floor). On a tile hit: `entity_deactivate`, sub $62, type **$3B** (multi-explosion, contact 0)
- No RNG beyond that coin flip. The core does not move.

#### B.4 Circuit platforms $AF ($A5C0)

- Waypoint set: x < $40 -> set 0, else set 4. Tables: `$A70F` waypoint y / `$A717` waypoint x.
- They move one step every other frame.
- The loop: descend to waypoint, then path 1 `$A71F` (29 dy,dx steps, a rounded corner, net 16 px left), climb 64 px, then return path 2 `$A759` (31 steps, net 16 px right), and repeat.
- **Platform A:** first drops 128 -> 152, then loops over x 34-50, y 88-152 (period 376 f).
- **Platform B:** first drops 64 -> 120, then loops over x 82-98, y 56-120.
- **Rider carry** (L_A6D1): if the player overlaps the platform box one pixel up (`entity_same_screen`), player x += path dx. Vertical carry comes from the engine's platform flag (flags bit 0).
- Shape $2B (W20/H15), no contact; row all 0 (shots pass through).
- **Spawned inert ($95):** invisible and intangible, but their behaviour runs from spawn (the interpreter ignores the inert bit). So their phase at fight start depends on how long the intro took [?].

#### B.5 HP, damage, death

- **HP:** the core $AB is the boss slot, hp 28 -> `$BF`, 48 f i-frames.
- **Weapon row:** bank ($20|w) $B700+$AB (w=0 file 0x417BB).
  - Best = **Ring Boomerang (4)**; buster 1.
  - Tink (0): Balloon, Dive, Pharaoh. Flash 0 (not freezable).
- **$AC boxes:** row (0x417BC) is 0 except **Drill Bomb 2**.
  - Other shots tink (bit 6 set).
  - A Drill Bomb hit takes the box's hp 0 -> 0 and **destroys the contact box** (generic explosion $9D, sound $27). That is a ROM quirk: drilling removes the machine's touch damage for that box.
- **Projectiles:**
  - $AD/$AE rows (0x417BD/0x417BE) are 0 except **Skull Barrier $FF**: the barrier destroys them and breaks. Their shape bit 6 is clear, so other shots pass through with no tink.
  - Contact: $AB 0, $AC 8, $AD 4, $AE 6.
- **Death:** hp 0 -> `$84E3[$AB]` = **$29** (same victory sequence as A.7). The blackout of BG 1-3 erases the BG machine, and slots 8-$16 are cleared (boxes and platforms).

#### B.6 Porting traps

- The machine is static BG revealed by a palette fade. The only sprite is the core.
- Touch damage is two invisible entities with huge boxes. Drill Bomb can delete them; decide whether to keep that.
- The platforms are slot-addressed ($053B/$053C) and move during the intro while invisible.
- The bomb always flies left and its 8.8 x-speed comes from `div16`. The flight-time choice keys on player y < $68.


#### Reuse verdict (Tako Trash [?])
- **Simplest Wily boss.**
  - The machine is static stage BG revealed by a 3-step BG palette fade, and erased by the $29 blackout.
  - Only the core is a sprite.
  - The two $AC contact boxes are invisible objects.
- **Platforms.** The circuit platforms ($AF) follow waypoint/path tables (bank $35 $A70F-$A759, read from
  the ROM) and carry the rider in x. They are like the MM4 platform movers already ported in `mm6_enemies4_*` [?].
- **Bombs.** Port the bomb's 8.8 x-speed (`div16`) and its always-left quirk as is.
- **Gunner.** The $A7 gunner on the way is already ported (`mm6_enemies4_bright.c`, "$A7 two-attack gunner").

### 3.3 Wily 3 Robot Master refights (stage $0E, bank $2E)

**Entities**
- Teleporter pad type $B3, bank35 $A797 (0x6A7A7), spawn code $74: sub $73, shape $1C (no contact, not shootable; box W11 H26), flags $90. Grounded player (state 0) inside the box -> clears $32/$33, player state $0F, player snapped to pad x,y, player sub $32. If `camera_screen == 9`: `$0149 = ent_spawn_idx`, `$AB` = index of (y,x) in the pad list $A7E7 (0x6A7F7; 9 pairs, no terminator).
- Intro shell type $B8, bank35 $A7F9 (0x6A809), code $79, (216,0) of screens $0A (idx 31), $0D (idx 36), $0E (idx 37). For stage >= 8 the boss is `$A8D4[$AB]` (L_A89F). Everything else identical to the stage fights (MM4_BOSSES.md "Common boss engine"): drop, pose, 28-notch fill, morph to type $A8BC[boss] with 28 hp.
- The RM AIs (bank38 $A800-) contain no stage checks: AI, hp 28, speeds, weapon rows identical to the stage fights.

**Hub (screen 9, section 9).** Pads (x,y) from spawn idx 23-30 = $A7E7 order; boss from $A8D4:

| $AB | pad (x,y) | idx | boss | arena screen / section | arena CHR ($E67A) |
|---|---|---|---|---|---|
| 0 | (32,68) | 23 | Drill Man | $0E / $0D | $2B |
| 1 | (32,132) | 24 | Bright Man | $0A / $0A | $2D |
| 2 | (32,196) | 25 | Skull Man | $0A / $0A | $28 |
| 3 | (112,196) | 26 | Dive Man | $0D / $0C | $2A |
| 4 | (144,196) | 27 | Toad Man | $0A / $0A | $2E |
| 5 | (224,68) | 28 | Pharaoh Man | $0A / $0A | $2C |
| 6 | (224,132) | 29 | Ring Man | $0A / $0A | $27 |
| 7 | (224,196) | 30 | Dust Man | $0A / $0A | $29 |
| 8 | (128,68) | - | exit -> Wily Machine | $0B / $0B | (section $41) |

- Pad idx 20 at screen 5 (80,52) is an ordinary pad (not in the hall): section 5 warps to screen 6 / section 7 at (64,64).
- Hall extras: behind-BG zones (bank3C L_8B38, tables $8C28/$8C33/$8C3E): player drawn behind BG within 24x16 px of each alcove; zone 10 (the exit) only once $AC=$FF. Bridge tiles (fixed L_D661, table $D696): 4 metatiles on screen 9 become solid once $AC=$FF.

**Warp (player state $0F, bank3C $8A70 = 0x78A80).** At player anim phase 4: fade out, `entity_clear_all`, destination by current section from $8B8D (screen) / $8BA3 (section) / $8BB9,$8BC7 (x,y). Section 9 -> screen code $0A = remap: screen/section = entry `$0E + $AB` (pad 0 -> $0E/$0D, pad 3 -> $0D/$0C, else $0A/$0A); x,y stay from entry 9 = **(32,176)**. Section 9 with $AB = 8 -> entry 11 = screen $0B / section $0B at (24,176). Arena sections $0A/$0C/$0D -> screen 9 / section 9, then L_8AF7 puts the player on the pad he left by ($8BD5/$8BDD = pad x, pad y-4). `section_warp_load` $E5C8 then for camera screens $0A/$0D/$0E calls `stage_load_screen($E67A[$AB])` (fixed 0x7E68A) = the same bank-$29 CHR+SP2/SP3 entry as the stage boss room (entries match MM4_BOSSES.md). Then teleport-in (state $0A, player sub $13), fade in, music $16 (Wily) unless playing.

**Arenas** (row-major 32 px block decode of bank $2E layouts): $0A and $0E: ceiling y 0-31, left wall x 0-31, floor top y 192, open to the right screen edge, 1-screen sections (descriptor $40, no boss door). $0D: same shape but the interior is collision type 6 (water) -> Dive Man refight is underwater like his stage room. The shell drops at x 216; the player arrives at x 32.

**Differences from the stage fights**
- Music: teleport-in plays $16, the shell's freeze switches to boss music $11 (same as stages).
- No boss door/corridor, no weapon get, no victory pose/fanfare, no orbs.
- Defeat ($77, stage >= 8 branch): slot 5 is cleared and gets a **type $C6 pickup sub $1A (large energy [?])** at the boss's position; the $77 entity itself becomes a **type $B3 exit pad** (sub $73, shape $1C, flags $90) at **(32,180)**; its `ent_spawn_idx = $0149` and `entity_timer_bitmask` sets that bit in the $0100 spawn bitmap -> the hall pad of a beaten boss never respawns; `$AC |= $FCBF[$AB]`.
- Weapon energy not refilled; player hp only via the pickup.
- Death with lives left keeps $AC and the $0100 bitmap (beaten refights stay beaten); game over clears both (fixed L_C846).
- Hall exit: when the player arrives in the hall (L_8AF7) or (re)starts the stage on screen 9 (fixed_game_loop.asm:248-276) with `$AC == $FF`: copy the $43-byte nametable packet list $8BE5 (bank3C) / $C92B (fixed 0x7C93B, same data) to $0780 (draws the centre exit alcove: 4 tiles x 8 rows at $208E-$216E + 2 attribute writes), spawn slot $17 = type $B3, sub $73, shape $1C at (128,68). Stepping on it gives $AB = 8.

**Corrections:** bank3C L_8AF7 and fixed_game_loop.asm:248-276 call that spawned type $B3 the "Wily Machine"/"final boss": it is the exit teleporter (pad 8).

**Porting traps:** pad identity is by exact (y,x) match against $A7E7; the boss comes from pad order, not from the arena; 6 bosses share arena $0A, so per-boss CHR must be reloaded at warp time ($E67A), not by section.


#### Reuse verdict (refights)
- **Fights.** `src/mm6_boss4_*.c` run the eight fights unchanged (same AI, hp, rows).
- **New:**
  - the hall: 8 pads plus the exit pad, behind-BG alcoves, and the bridge that turns solid when `$AC = $FF`
  - the warp: fade, arena pick by pad, `stage_load_screen($E67A[$AB])` CHR per boss
  - the stage ≥ 8 `$77` branch: energy pickup, return pad at (32,180), the spawn bitmap
- **Dive Man's arena ($0D) is underwater.** The MM6 port's water handling from Dive Man's stage applies.
- **Model.** `src/mm6_wily3h.c` (MM3's Wily 4 hub and refights: pods, the refight mask, warp destinations)
  is the template. MM4 differs in three ways:
  - pad identity is an exact (y,x) match against bank $35 $A7E7
  - 6 of the 8 bosses share arena $0A, so the CHR is chosen by pad at warp time
  - the beaten boss's arena exit pad returns the player to the pad he left by

### 3.4 Wily Machine 4 (stage $0E screen $0B, section $0B)

**Spawns (screen $0B), slot assignment by spawn order (find_free_slot_x scans $17 down; room is empty after the warp):**

| idx | pos | type | slot | role |
|---|---|---|---|---|
| 32 | (192,192) | $BB sub $92 shape $AF flags $94 | $17 | base sprite. Behaviour = bank3A $8824 (RTS stub). Contact 6, shape bit6 clear -> all shots deflect; box W56 H60 |
| 33 | (160,192) | $BC sub $30 shape $F0 hp 28 flags $94 | $16 | phase-1 controller and hit target (code hard-codes X=$16) |
| 34 | (192,0) | $01 sub $A0 shape 0 | $15 | visual part (behaviour bank3A $8823 RTS stub) |
| 35 | (220,0) | $01 sub $A0 shape 0 | $14 | visual part |

**Room / rendering.** Body is BACKGROUND. On freeze, $BC queues a full deferred redraw of stage screen **$0C** (`$1C=$0C`, `$1B=$80`; screen $0C has no collision, it is the machine picture) into the off-screen nametable (strips later go to $2800-$2BFF, so $2800 [?]); waits until done, then `$69=$6A=0`, `scanline_counter=$C0`, **game_mode 9**. NMI uses $69 (X) / $6A (nametable) / scroll_y for modes >= 9; IRQ mode 9 ($C2BF) at line 192 sets PPUADDR $2300 + scroll 0,0 -> the bottom 48 lines show nametable rows 24-29 unscrolled (floor). Room collision = screen $0B: open, floor top y 192, no walls.
- Scroll sync L_ABA6 (every frame): `$69 = $C0 - base.x`, `scroll_y = $AF - base.y`; on borrow `scroll_y -= $10` and `$6A = 2` ($6A is never set back in L_ABA6, so after the descent it stays 2). I.e. nametable pixel ($C0,$AF) is drawn at the base slot's screen position.
- Layout by `ent_sub_type` of slot $16: **sub $30 (phase 1)**: base = (x+32, y), base screen = own; parts $15 = (x+32, y+48), $14 = (x+60, y+48) (+16 if y+48 crosses $F0). **Other sub (phase 2, $94)**: base = (x+48, y+8). *(Disassembly comments have the two branches swapped.)*
- Hit flash: fixed_entity_core.asm:336-349: stage $0E + camera screen $0B -> boss hits use the whiteout L_DE72 (colours 1-3 of BG palettes 1-3 and sprite palettes 2-3 = $20) instead of the hit-spark sprite. (Comment there mislabels $0604-$060F as sprite palettes.)

**CHR / palettes.** Section $0B: BG palette set `$B550[$0B]=4` -> stage bank $B590+4*20: BG0 (colours: read from the cited address), BG1 (colours: read from the cited address), BG2 (colours: read from the cited address), BG3 (colours: read from the cited address). CHR entry `$B560[$0B] = $41` (bank $2E 0x5D57B) -> bank29 $BD38 (0x53D48): SP2 (colours: read from the cited address), SP3 (colours: read from the cited address); stream: bank $32 src $9800 128 tiles -> PPU $0000 (0x65810), bank $32 src $B800 128 tiles -> $0800 (0x67810) (= the whole BG pattern table: machine tiles), bank 2 src $BA00 80 tiles -> $1A00 (0x7A10), bank 2 src $A300 16 tiles -> $1F00 (0x6310).

**Phase 1 ($BC, bank35 $AA52 = 0x6AA62)**
1. Freeze gate ($0146 = $16, music $11) -> redraw (above).
2. Setup: slot $16 and $17 y_screen = $FF (above the screen), flags $90 for $16/$17/$15/$14 (parts visible), yvel = xvel = 0.5 px/f ($00.80), dir down.
3. Descend: `entity_move_down_collide` 0.5 px/f until y_screen 0 and y = $70 (~320 f from y $C0 of screen -1).
4. Fill: $0132=$8F, $BF += 1 every 8th frame (sfx $29) to 28 (224 f). Then player state 0, bob timer 32, volley timer 40, parts flags $94 (hidden).
5. Fight ($AB0C): `entity_vert_dispatch_raw` 0.5 px/f; timer: first leg 32 f (down, y $70->$80), then 64 f legs alternating -> y oscillates $60..$80 (x fixed 160). Each time a leg starts upward the parts become visible ($90) with anim phase/tick reset; when slot $15's anim phase reaches $12 both are hidden again. Parts are shape 0 + RTS behaviour: purely visual (thrusters? [?]); **they do not gate damage** (the disassembly's "front parts shield it" is wrong).
6. Volley (same loop): when var5 hits 0 -> reload from $AEDC[var6] (0x6AEEC; 41, 41, 81 f cycle), spawn type $BF.
- Hit target: slot $16 itself, shape $F0 always (contact + shootable), box contact W40 H60 (contact dmg 0 = harmless), weapon W34 H50 around (160, y). Slot $16 is processed before the base ($17), so a shot inside $BC's box damages it; outside it but in the base box deflects.
- Damage type $BC: best = Ring Boomerang (3); 0 (tink) for Rain Flush, Balloon, Dive, Flash, Skull. Buster 1. Not freezable.
- hp 28; `$BF` follows `ent_enemy_hp` via L_830F (boss slot $16). 48-f i-frames as usual.

**$BF machine shot (bank35 $AC13 = 0x6AC23)**: spawned with offset $67 (x -40, y +16) from slot $17, sub $95, shape $8D (contact; box W20 H24, not shootable), flags $90. Rides (base.x-40, base.y+16) until anim phase 7, then sub $96, PC $AC3B: straight line (facing + vertical dispatch, no gravity, no terrain); culled off-screen by the engine. Phase 1 velocity: x 1.96 ($01.F6) left, y 0.39 ($00.63) down (dir $06). Contact 4. Deflects everything; Skull Barrier ($FF) destroys it.

**Phase transition ($BC hp 0 -> type $C0, bank35 $AC41 = 0x6AC51)**: same slot $16, $0146 unchanged. Runs from $AC41 each frame until both strips are drawn (2 frames): hp pinned 28, shape 0; frame 1 spawns one $3C explosion spawner (sub $62); each frame copies one $80-terminated nametable strip from $AEDF (0x6AEEF) into $0780 (strip 1: $2A10-$2AF0 rows, strip 2: $2B10-$2B70 + attributes $2BE4/$2BEC/$2BF4) = the broken-front BG. Then: slot $17 sub $93 (broken base), own sub $94, x -= 16, y += 8, shape $CD (contact + **shootable**; disasm says "invuln"), `$BF = 0`, slots $14/$15 deleted.
**Phase 2 (PC $ACC5)**: freeze gate again (state 9; $6A = 2), y moves 1 px/f to $70, then refill $BF to 28 (224 f, sfx $29), state 0, dir left, leg timer 1, shot timer 40.
- Patrol ($AD16): horizontal only, speed 0.5 px/f (xvel left over from the phase-1 intro; never rewritten). Leg end: `$E7 = $E4 + $E7 + C`, leg = $AF8A[$E7 & 7] (0x6AF9A; 32-128 f), reverse. Bounds x $50..$90: clamp + reverse. With base = x+48, `$69 = $90 - x` (0..$40), scroll_y $37 at y $70.
- Shot every 40 f (offset $67 from the base): if boss.x < player.x (player behind) or |dy| < $30 -> straight left 2.0 px/f; else aimed at the player at 2.0 px/f (`entity_aim_setup`). Type $BF, shape $8D, same riding/charge start.
- Target: slot $16 shape $CD: contact W20 H24 (dmg 6), weapon W14 H14. Base still deflects around it. Damage type $C0: best = Drill Bomb (4); tink Rain, Balloon, Dive, Pharaoh, Flash, Skull; buster 1. hp 28 (pinned value), bar refilled visually 0->28.

**Defeat ($C0 hp 0 -> $27)**: sink 0.2 px/f ($00.33) with `entity_move_down_collide`, scroll sync continues, $3C explosion spawner at the base every 8th frame, until y = $88 (~120 f). Then $69/$6A/scroll_y = 0 (**game_mode stays 9, split line $C0 stays**), slot $17 and slots 8-$15 deleted, own sub $97 (escape pod) at x = old base x, climbs 1 px/f; 16-way burst (music stop). Off the top and player state < 3 -> delete, fanfare $0C, state $0B, $0148=$FF -> stage clear -> Wily map -> stage $0F. $0132 is not cleared here.

**Porting traps:** BG-drawn body with a scrolled upper split and fixed bottom 48 lines; slots $14-$17 hard-coded (and $BC must be slot $16: `LDX #$16` after every spawn); the layout-branch test uses sub $30; whiteout flash on BG palettes; game_mode 9 left on after the defeat.


#### Reuse verdict (Wily Machine 4)
- **Body.** The BG body on a mode-9 split is shared with Metall Daddy [?]. The picture is stage screen $0C,
  with 256 px of BG CHR streamed from bank $32.
- **Phase change.** The phase-1 → phase-2 change patches two NT strips (bank $35 $AEDF) and re-lays the
  parts. It is a smaller version of what `mm6_boss3w_machine.c` (form-1 NT patch) and `mm6_boss3w_gamma.c`
  (two phases, one slot, bar refill with the player free) already do.
- **Model on WM3:** the target in slot 8 for the bar, a fixed object table for the base and the two parts,
  and the scroll sync from the base position each frame.
- **Escape pod.** The $27 sink and escape pod are a short scripted tail.

### 3.5 Wily Capsule (stage $0F, bank $2F, screen 6)

- Sections (descriptor $B530): 0 = screens 0-1, 1 = 2-5 ($63), 2 = screen 6 ($30, boss door), 3 = screen 7 (the ending redraw screen). Spawns: idx 6 type $C4 at (128,128) screen 6, code $7F, sub $16, shape $F2, hp 28, flags $94 (invisible/intangible). Assumed in slot $17 (type $C5 writes `$053F` / `LDY #$17`).
- Room: screen 6 floor top at y 160 by the layout decode (screen 5 corridor floor also y 160). Several spot/formation centres have y 188-208, i.e. below that line [?] - verify in an emulator before porting the spot table.
- CHR: section 2 `$B550 = 0` (no BG palette change), `$B560[2] = 3` (0x5F572) -> bank29 $B8D8 (0x538E8): SP2 (colours: read from the cited address), SP3 (colours: read from the cited address), bank 4 src $AA00 96 tiles -> PPU $1A00-$1FFF (0xAA10). Hit-flicker sprite: `$DD5E[$0F] = $8B` (drawn instead of the body on flash frames [?]).
- Flags bit 2 ("inert"): renderer skips the entity (not drawn), and contact (`entity_same_screen`) and weapon checks ignore it. The capsule's visibility = this bit.

**AI ($C4, bank35 $B4EB = 0x6B4FB)**
1. Freeze gate ($0146 = slot, music $45), fill $BF 28 (224 f), player state 0. The capsule stays invisible.
2. Teleport ($B529): `$E4 = $E4+$E5+C`; spot = $B8AA[$E4 & $0F] (0x6B8BA; 8 spots, 2/16 each) -> (y,x) from $B890 (0x6B8A0). `$E5 = $E4+$E6+C`; formation = $B8BA[$E5 & 7] (0x6B8CA; formations 0-4, 1-2/8 each). Spawn type $C5 (sub $18, shape $8D, flags $94) at the formation centre $B8A0 (0x6B8B0), and 4 type $4D orbs (sub $17, shape 0) from the 4-byte records $B8C2 (0x6B8D2: y screen, y, x screen, x) = the centre +-56 px corners, variants $B916 (0x6B926). Visible time = $B912[$E4&1] (60/90 f), hidden time = $B914[$E5&1] (60/150 f).
3. Hold ($B5EF): while hidden with visible time > 0 it does nothing (it is made visible by $C5). Visible: count down, then flags $94 (vanish), count the hidden time, back to step 2. Damageable only while visible.
- Damage type $C4: best = Pharaoh Shot (2); Ring 1; everything else 0 (buster tinks; shape bit6 set so 0 = deflect). Contact 6, box contact W28 H28, weapon W22 H18.

**$4D path orbs** (bank35 $B0F4 = 0x6B104, shared with the $2A victory orbs): one scripted (dy,dx) pair per frame from $B188 (path A, 0x6B198) or $B213 (path B, 0x6B223), negated when variant bit1; 69 steps each; they end in a ring 14 px from the centre and delete themselves. Shape 0, harmless.
**$C5 core shot** (bank35 $B615 = 0x6B625): waits until slots 8-$16 hold nothing but itself (orbs gone; any other entity also delays it), then flags $90, aims at the player at 4.0 px/f, `$0610 = $20` (backdrop flash) for 21 f, slot $17 sub $16 (firing pose), stun 0, flags $90 (capsule appears). At 16 f left: slot $17 sub $30 (closing). After 21 f `$0610 = $0F`, flies straight until off-screen. Contact 8, shape $8D (W20 H24), not shootable; Skull Barrier destroys it.

**Defeat ($C4 -> $CB, bank35 $B697)**: shape 0, 16-way burst (double speed on $0F), sub $19, climbs 4 px/f; off the top -> deferred redraw of screen 7; wait for empty slots 5-$16 and player state < 3; player state $12 (final cutscene), meters $0130-$0132 off. Scene: palette $B924 faded in 4 steps of 16 f, camera_x_hi = 2; entity at ($C0, 0) with pal_anim program $AD and 5 type $60 beams (sub $1D) at $B91A/$B91F; lands (probe 0) -> sub $1A + jingle $46, 512 f; 60 f; sub $1B to anim phase $0C; hidden 60 f; sub $1E at ($80,$27) with sfx $36 every 8 f and $0610 red/black every 16 f for 150 f; then player state $13, transition_timer 120 -> the ending.

**Stage $0F enemies:** 6 x type $9C (bank3B $B2A3, "hopping biter") on screens 3-5 (y 136): hp 2, contact 4, flags $94 (hidden/intangible until the player is within 64 px), then faces the player and steps 4 px on odd anim poses (pose-dependent shape table $B376), turns at ledges/walls, bites (sub $61) on contact. Best = 2 (Rain, Ring, Drill, Pharaoh); Flash-freezable.

**Porting traps:** capsule slot assumed $17 by $C5; the core waits for ALL of slots 8-$16 to be empty; invisibility = intangibility; the screen flash writes the shared backdrop $0610.


#### Reuse verdict (Wily Capsule)
- **Model.** All sprites. The model is `mm6_boss3w_holograph.c`: random warp spots, visible = hittable.
- **Spot and formation tables:** bank $35 $B890-$B916, read from the ROM. Verify the y values first (§3.5 [?]).
- **Orbs.** The $4D orbs are scripted paths (bank $35 $B188/$B213): data-driven and simple.
- **The core shot waits until slots 8-$16 are empty.** Keep that rule with the mod's own object list.
- **Ending.** The ending ($CB, player state $12/$13) is a cutscene. The mod already ends MM3 with its own
  scene code; do the same here or cut to the mod's ending.

---

## 4. Proto Man, mid-bosses and other entities of these stages

### 4.1 Proto Man

- **Only one appearance: the Cossack 4 rescue scene (B.8 step 3).** Stage $0B, screen $13.
  - The trigger is the 2-HP floor -> player state $0D -> `$04F8` countdown.
  - He beams in at X=$D8, lands at Y=$84, brings Kalinka (spawns $A3), waits 60 f and beams out before the dialogue.
  - No fight, no item, no dialogue line of his own. Message 2 addresses him after he has left.
- **Types $A3/$A4/$A5 are never in any spawn list.** No spawn-param code in bank $38 $820F maps to them.
  Their only creators:
  - $A4: player state $0D (3C:$88E8 area)
  - $A3: spawned by $A4
  - $A5: dialogue action 1
  - Nothing in the Robot Master stages, the Wily stages or the other Cossack stages.
- **No whistle call site.**
  - I scanned the whole ROM for `LDA #imm` followed by `queue_sound` ($F6BE), `queue_sound_param` ($F6BC)
    or the driver ($8003). The only music id outside the known list is $43, at 1B:$9148 (0x37158), which
    is the intro story prologue.
  - $A4 queues no sound.
  - **Music $3F** (header $D3D1 through bank $1D; only track 1 has data, ≈66 bytes) has no call site.
    It is a short single-voice track, so it may be an unused whistle [?]. It has not been checked by ear.
- **Correction for MM4_MUSIC.md:** $10 and $12 **do** have a call site. bank $39 menu drawer L_8495 plays
  $8879[screen] (0x72889) = $F0, $12, $10, $F0 for screens 0-3, which gives **$12 = title menu** (screen 1)
  and **$10 = stage select** (screen 2).


### 4.2 Mid-bosses and big enemies in the fortress stages

There are **no fortress-only mid-bosses** in MM4. The big MM4 mid-bosses are all in Robot Master stages and are already ported: the Ring pillar $24 and the Dive whale $52 (split layers), and Toad's Escaroo $2B (BG blocks). The fortress stages use these heavier enemies instead:

- **Stage $08 idx 31, type $46 (scr $10, 176,148), hp 14, contact 7**: not a mid-boss. It is the ordinary "large hopper" already
  documented in MM4_ENEMIES_0-3.md / 4-7.md (bank3B $B9F4; 40x56 sprite, 31/61-frame hop delays, best Rain Flush / Drill 4),
  placed in the screen before the boss corridor.
- **Stage $09 idx 36, type $28 (scr $0D, 120,32)**: a Drill-Bomb-only breakable block. Inert (bank3A $8824 RTS), flags $92
  (fully solid platform), sub $21 (bank $37: 16x32 column of tiles $EE/$EF pal 2), shape $55 (shootable, no contact), hp 0, so
  one Drill Bomb hit (1) kills it. Death clears the solid bit and leaves a $9D explosion. Every other weapon tinks.

- **Stage $0C** $C3 appearing blocks and $B7 skaters: see §3.1 A.6 ($B7 is ported in `mm6_enemies4_ring.c`).
- **Stage $0D** $A7 gunner (hp 12): see §3.2 B.7 (ported as "$A7 two-attack gunner" in `mm6_enemies4_bright.c`).
- **Stage $0F** six $9C hopping biters: see §3.5 (ported in `mm6_enemies4_skull.c`).
- **Stage $08** $46 big hopper: ported in `mm6_enemies4_drill.c`.

---

## 5. Porting notes

### 5.1 An MM4 fortress base (what to write once)
The MM3 base `src/mm6_boss3w.c/.h` (on top of `mm6_boss2w.c`) gives most of what these fights need:
- slot 8 + bar (`b3w_to_slot8`, `b3w_start_bar`, `b3w_fill_bar`)
- input lock (`b3w_lock_input`) and `b3w_end_fight`
- the move/probe helpers, anim stepping, `b3w_homing`
- spawn bookkeeping

An MM4 sibling (say `mm6_boss4w.c`) should change only the MM4 rules:
- **Bar fill:** +1 every **8th** frame (sound $29), 224 f. The player is released at 28.
- **Damage:**
  - MM4 rows via `mm6_weapons_mm4_damage` / `wpn4_tbl` (§0), with the shape-bit-6 gate.
  - **48-frame window** after every hit (`stun $30`). MM3's castle has none.
  - The Ring Boomerang / Drill blast "skip while stunned" rule.
  - Buster x shot power, as `en_boss_hits` does for the Robot Masters (`mm6_enemies_ai.h`).
- **Themed picks:** a `b4w_themed` with the same clamp as `b3w_shot_dmg`: above the buster entry, below the
  best MM4 entry. It reads a new `k_mm4x` block in `mm6_weak.c` (§6.1).
- **Death:** per-boss handlers (§1.2). For $29, black out BG palettes 1-3 to hide the body.
- **BG whiteout** on hits for the BG-body rooms (§1.4 rule 7).
- **RNG:** `en_rng4` / `en_rng4_mix`, with the per-site operands, store target and carry (§0).

### 5.2 BG-drawn and multi-part bosses
| boss | body | split / mode | moving solids / NT writes | parts (fixed slots) |
|---|---|---|---|---|
| Mothraya [?] | BG | mode 3, line 160; layer x/y from the boss | floor columns broken (bitmap $0696-$0699 + NT stamps) | core $17, spike $16, plate $15 |
| Square Machine [?] | BG, 512-px strip | mode 7: 3 bands, middle reversed; vertical mirroring | 8 solid $99 boxes + push-out | core, 2 lifts, 8 solids ($0D-$16) |
| Cockroach Twin | sprites | none | wall holes (NT writes), 2 collapsing floors | one slot, two forms |
| Cossack Catcher | BG | mode 6, line $90 | — | base $17, claw $16, body sprite $15 |
| Metall Daddy [?] | BG | mode 9, line 192 (+ shake $BE/$C0) | 5 body rows rewritten per rise step | boss $17, upper box $16 |
| Tako Trash [?] | BG (static) | none; palette fade | — | core $17, 2 boxes, platforms $13/$14 |
| Wily Machine 4 | BG | mode 9, line 192 | 2 NT strips at the phase change | base $17, target $16, parts $14/$15 |
| Wily Capsule | sprites | none | — | capsule $17, shot, 4 orbs |

**What is already in the mod:**
- **Splits.** `mm6_layer4.h` mod-written splits already carry two MM4 BG mid-bosses on split layers: the
  Dive whale ($52, mode 2) and the Ring pillar ($24, mode 1). The same mechanism covers modes 3/6/9.
- **Mode 7.** Mode 7 (three bands) is the one new layout. It is like WM3's three bands in
  `mm6_boss3w_machine.c`, plus an opposite-direction middle band.
- **CIRAM.** MM6 has one free CIRAM page. Every BG boss here fits in 256 px, except Square Machine (512 px
  strip: use a ring canvas, as WM3).

### 5.3 Hardest to port (in order)
1. **Square Machine [?]:** three opposite-scrolling bands over a 512-px strip, eight moving solid boxes with
   push-out, and the mirroring change.
2. **Cossack Catcher + rescue scene:** the BG claw, a player-grab state the MM6 engine lacks, the
   unkillable hp floor, and a three-message dialogue scene with four actors.
3. **Wily Machine 4:** a BG body, two phases with an NT patch and a bar refill, and four hard-coded slots.
4. **Metall Daddy [?]:** the BG body with the row-reordering rise, two stacked giant boxes, quake stun and
   the minion waves.
5. **Mothraya [?]:** the BG hover and floor-column destruction that changes collision.

Easy: Cockroach Twin (sprites), Tako Trash (static BG), Wily Capsule (sprites; Holograph-like), and the
refights (existing boss files + a hub).

### 5.4 Other traps
- **Weak points are small:**
  - Mothraya's core box is 6x6 (half) plus the shot.
  - Square Machine's core is at y 55 and only open 255 f per lap.
  - The Catcher hovers at y 47-79.
  - Tako Trash's core is at (172,78).
  - WM4 phase 2's target is 14x14 (half).
  - Choose themed picks that can reach (§6.1).
- **Some shots deflect off huge invisible boxes.** These are the WM4 base ($BB), Metall Daddy's upper box
  ($67) and the Square Machine solids ($99). A port that drops these boxes changes the fights.
- **Drill Bomb deletes Tako Trash's contact boxes** (row $AC). This is a ROM quirk; decide whether to keep it.
- **Music:**
  - $11 boss theme ($45 on stage $0F), $0C fanfare, $16 the Wily 3 hall
  - $3C / $3B the Cossack / Wily maps; $46 the ending jingle
  - Use the mod's MM4 music path (`MM4_MUSIC.md`).

### 5.5 Not traced
- what the BG bodies look like: no CHR was rendered. The names marked [?] rest on behaviour.
- whether Square Machine's death restores the mirroring
- the Wily Capsule spot/formation y values below the floor line (§3.5)
- the exact anim timings of the WM4 / capsule subs
- music $3F: a possible unused whistle, not heard

---

## 6. Damage-row offsets and weaknesses

**How to read a value at run time.** For type t and weapon w:
- headerless PRG offset `($20+w)*0x2000 + $1700 + t`, as `wpn4_tbl` does
- file offset = that + $10

Contact is `0x74413 + t` headerless (`0x74423 + t` file).

The rows that matter for each boss (the target type, not the body parts):

| boss / part | target type | w=0 file offset | best MM4 (evidence) | buster | notes |
|---|---|---|---|---|---|
| Mothraya [?] core | $87 | 0x41797 | Ring Boomerang (4) | 1 | Drill, Dust 2; several tink (Rain, Balloon, Dive, Flash, Skull) |
| spike / plate | $88 / $89 | 0x41798 / 0x41799 | — | 0 | contact 7, row empty |
| Square Machine [?] core | $95 | 0x417A5 | Dust Crusher (4) | 1 | Drill 2; Ring and Pharaoh tink |
| Cockroach Twin 1 / 2 | $9E / $A2 | 0x417AE / 0x417B2 | Ring Boomerang, Drill Bomb (2) | 1 | same row for both |
| Cossack Catcher base | $92 | 0x417A2 | Dust Crusher (2) | 1 | hp floor 2 |
| Metall Daddy [?] | $A6 | 0x417B6 | Ring Boomerang, Dust Crusher (2) | 1 | upper box $67 (0x41777) always tinks |
| Tako Trash [?] core | $AB | 0x417BB | Ring Boomerang (4) | 1 | boxes $AC: only Drill 2 (deletes them) |
| Wily Machine 4 phase 1 | $BC | 0x417CC | Ring Boomerang (3) | 1 | base $BB deflects (shape bit 6 clear) |
| Wily Machine 4 phase 2 | $C0 | 0x417D0 | Drill Bomb (4) | 1 | |
| Wily Capsule | $C4 | 0x417D4 | Pharaoh Shot (2) | **0** | Ring 1; everything else tinks |
| RM refights | as `MM4_BOSSES.md` | | | | unchanged |

**Contact damage:** Mothraya core 0, spike/plate 7, orb 4; Square Machine core 6; roaches 8; Catcher 8;
Metall Daddy 7 (both boxes); Tako Trash core 0, boxes 8; WM4 base 6, phase-1 target 0, phase-2 target 6;
capsule 6. Each section gives the projectiles.

### 6.1 Chart rows ("MM4 Endgame", same rule as MM3's; approved by the user 2026-12-12 — boss workers may swap a pick that cannot reach its target in the room, and must report it)
**The rule** (`WEAKNESS_CHART.md` "MM3 Endgame"):
- **Bold** = the boss's best MM4 weapon(s) in MM4's own rows (read at run time). Every MM4 weapon keeps
  MM4's damage, tinks included.
- The other five are themed picks, kept above the target's buster entry and below its best MM4 entry, with
  the same clamp as `b3w_shot_dmg`.
- With best 2 and buster 1 the clamp leaves no room in between, so the themed damage **equals 2**. With the
  capsule's buster 0 and best 2 it is **1**.
- No Time Stopper / Flash Stopper picks. Super Arm is not picked: no room here has liftable blocks.
- Every pick must reach the weak point (the "reach" column).

Weapon k (`mm6_weak.c`): MM1 43 Cutter, 44 Arm, 45 Ice, 46 Bomb, 47 Fire, 48 Thunder; MM2 1-8; MM3 9-16;
MM4 23-30; MM5 33-40; MM6 weapon ids 5-C.

| Boss | MM1 | MM2 | MM3 | MM4 | MM5 | MM6 | themed dmg | reach / theme |
|---|---|---|---|---|---|---|---|---|
| Mothraya [?] (moth, core on a hovering BG body) | Thunder Beam | Metal Blade | Shadow Blade | **Ring Boomerang** | Gyro Attack | Silver Tomahawk | 3 | blades for a winged body. All can be aimed up at a high, tiny core (Thunder's up beam, 8-way Metal Blade, Shadow Blade's diagonals, Gyro's turn, Tomahawk's arc) |
| Square Machine [?] (blocks, core at y 55) | Hyper Bomb | Crash Bomber | Hard Knuckle | **Dust Crusher** | Power Stone | Knight Crusher | 3 | heavy block-breakers (Skull Man's row minus Super Arm). Bombs lob; Knuckle steers; Stones spiral up; Knight aims; Crash from a lift |
| Cockroach Twin (bugs on the ceiling and walls) | Thunder Beam | Metal Blade | Search Snake | **Ring Boomerang / Drill Bomb** | Crystal Eye | Silver Tomahawk | 2 (clamp) | weapons that reach a ceiling/wall crawler: Snake climbs walls, Crystal rebounds, the rest aim up |
| Cossack Catcher (crane claw, hovers high) | Thunder Beam | Metal Blade | Magnet Missile | **Dust Crusher** | Power Stone | Knight Crusher | 2 (clamp) | magnet vs a crane; all reach y 47-79. It still cannot die (hp floor 2 ends the fight) |
| Metall Daddy [?] (giant Met, hard hat) | Hyper Bomb | Crash Bomber | Hard Knuckle | **Ring Boomerang / Dust Crusher** | Power Stone | Yamato Spear | 2 (clamp) | helmet crackers; the body is low and huge, so anything reaches. Only while rising/up (bit 6), as MM4 |
| Tako Trash [?] (octopus machine, core at (172,78)) | Thunder Beam | Metal Blade | Spark Shock | **Ring Boomerang** | Gyro Attack | Silver Tomahawk | 3 | electricity vs a sea creature; blades as Ring. Core reached from the platforms or by aiming up. Spark Shock does damage here, not MM3's freeze |
| Wily Machine 4 phase 1 (armoured machine) | Thunder Beam | Quick Boomerang | Shadow Blade | **Ring Boomerang** | Gyro Attack | Silver Tomahawk | 2 (clamp: buster 1, best 3 → 2) | cutters through armour; the target box is large (weapon half W34 H50) |
| Wily Machine 4 phase 2 (broken, exposed core) | Hyper Bomb | Crash Bomber | Magnet Missile | **Drill Bomb** | Power Stone | Knight Crusher | 3 | explosives into the breach. The target is small and high (y about 112), so pick lobbing/homing/aimable weapons. **Not Napalm** (it rolls on the floor) |
| Wily Capsule (teleporting energy capsule) | Thunder Beam | Atomic Fire | Gemini Laser | **Pharaoh Shot** | Crystal Eye | Centaur Flash | 1 (buster 0, best 2) | energy vs energy. Picks that reach random spots: Gemini/Crystal rebound, Centaur Flash is screen-wide, Thunder covers up/down. Atomic Fire matches Pharaoh's charged fireball but needs a jump at high spots [?] |

**Notes:**
- **Two WM4 rows.** Wily Machine 4 gets two rows because its two targets have different bests (Ring 3 /
  Drill 4). MM3's WM3 had one row because both forms shared Hard Knuckle. A single row is possible
  (Ring/Drill bold, one themed set) if the user prefers fewer rows.
- **Refights.** The eight refights keep their Robot Master rows (`WEAKNESS_CHART.md` "MM4 Robot Masters").
- **Cockroach Twin.** One row for both roaches: they share one MM4 row.
- **Cossack Catcher** cannot be killed. The picks only shorten the fight to the 2-hp scene trigger.
- **Mid-boss / enemy rows** are not proposed: the $46 hopper, the $A7 gunner, the $9C biters and the $B7
  skaters use the generic enemy rules.
- **Proposed `mm6_weak.c` block** (`k_mm4x`, 9 rows, for the user's approval):
  - Mothraya `{48,7,16,27,36,0xB},3`
  - Square `{46,8,12,28,35,0xA},3`
  - Cockroach `{48,7,14,27,40,0xB},2`
  - Catcher `{48,7,10,28,35,0xA},2`
  - Metall Daddy `{46,8,12,27,35,0x5},2`
  - Tako `{48,7,15,27,36,0xB},3`
  - WM4-1 `{48,5,16,27,36,0xB},2`
  - WM4-2 `{46,8,10,25,35,0xA},3`
  - Capsule `{48,1,11,26,40,0xC},1`
  - The MM4 column holds the first bold weapon (Ring 27, Dust 28, Drill 25, Pharaoh 26). The others stay
    original through MM4's own rows.
