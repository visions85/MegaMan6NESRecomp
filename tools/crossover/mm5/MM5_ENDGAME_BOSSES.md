# Mega Man 5 endgame bosses for the MM6-engine crossover

Dark Man's castle (stages $08-$0B) and Wily Castle (stages $0C-$0F) bosses, the Wily 3 Robot Master
refights, and Proto Man's appearances. This is the companion to `MM5_BOSSES.md` (the eight Robot Masters)
and `MM5_ENDGAME_STAGES.md` (R5s: the stages, map flow and cutscenes). Its outline follows
`../mm4/MM4_ENDGAME_BOSSES.md`.

**Source.** `Mega Man 5 (USA).nes` (SHA1 1748e9b6…, the ROM lsmmega builds against). The lsmmega
disassembly is partial (boss banks are raw .bin), so every routine here was disassembled from the ROM with
da65 in scratch: banks $02, $03, $04, $09, $0A, $0D, $1B, $1C, $1D and the fixed bank. lsmmega's
`home/irq.asm` / `home/nmi.asm` labels were used for the IRQ modes. Nothing was run in an emulator, no CHR
was rendered, and the native MM5 port was not built.

**What is not copied.** No ROM bytes, tables or palettes are copied here. Tables are cited by CPU address and
file offset. Only scalar constants (speeds, timers, hp, single damage values as evidence) are given.

Items marked **[?]** are inferred but not confirmed.

## 0. Conventions and corrections

### Conventions
Same as `MM5_BOSSES.md` "Conventions" / "Common boss engine". MM5's object engine is MM4's at new addresses:
- **y velocity:** positive = up. Gravity `$A1` = $40 per frame; terminal $F9.00. `$AF` ≠ 0 = reversed gravity.
- **dir** (`$0420`): 1 right, 2 left, 4 down, 8 up.
- **Shape byte** (`$0408`): bit7 = contact damage, **bit6 = shootable** (clear = damaging shots deflect), low 6
  bits = box. Contact half sizes fixed `$F0F1` (W) / `$F0B1` (H); a weapon's box = W − `$F145[kind]`,
  H − `$F131[kind]` (buster: −5 / −10).
- **Entity arrays:** 24 slots, stride $18 at $0300 (type $0300, x $0330/$0348 screen, y $0378, xvel
  $03A8/$03C0 sub/px, yvel $03D8/$03F0, shape $0408, dir $0420, spawn idx $0438, hp $0450, timers $0468 /
  $0480 / $0498 / $04B0 / $04C8 / $04E0, flags $0528, anim phase $0540, sub $0558, tick $0570, PC
  $0588/$05A0, stun $05B8). Slot 0 = the player (`$30` player state, `$B0` player hp).
- **Boss bookkeeping:** `$56` = boss slot, `$2F` bit 7 = meter on, the bar = the boss's `$0450`.
- **RNG:** the 32-bit state `$E4-$E7`. Boss code mixes it as `LDA $E4+a / ADC $E4+b` **without CLC** and often
  stores the sum back; each site below gives its operands and store target.
- **Spawn lists:** stage bank `$AA00` screen / `$AA80` x / `$AB00` y / `$AB80` code; the code indexes 1B:$9A42
  flags, $9AD2 type, $9B62 shape, $9BF2 sub, $9C82 hp, $9D12 velocity index (xvel 1B:$9DA2/$9DAA). Some bosses
  take their speed from this velocity index (noted per boss).
- **The art bank** `$27` = fixed `$D4C2[stage]` (file 0x3D4D2) supplies metatiles/blocks/layouts: stage $0B uses
  bank $08's art, stage $0F bank $0E's, and stage $0E switches per screen (`$D793[screen]`, §3.5). The stage
  bank `$26` (= stage id) supplies the screen→layout table and the spawn list.

**File offsets** include the 16-byte header. PRG bank n, CPU address a → `0x10 + n*0x2000 + (a & 0x1FFF)`;
fixed bank ($C000-$FFFF, banks $1E/$1F) → `0x3C010 + (a − $C000)`. The mod reads the headerless PRG: subtract $10.

| what | address | file offset (type t) |
|---|---|---|
| contact damage | 1C:$85C3+t | `0x385D3 + t` |
| death transform (0 = none) | 1C:$87C3+t | `0x387D3 + t` |
| AI bank / PC lo / PC hi | 1C:$86C3 / $88C3 / $8993 + t | `0x386D3` / `0x388D3` / `0x389A3` + t |
| weapon w damage | bank w $A800+t | `0x10 + w*0x2000 + 0x800 + t` (w=0: `0x810 + t`) |

Weapon index w: 0 buster, 1 Water Wave, 2 Gyro Attack, 3 Crystal Eye, 4 Napalm Bomb, 5 Super Arrow, 6 Power
Stone, 7 Gravity Hold, 8 Charge Kick, 9 Star Crash, A Rush Coil, B Rush Jet, C Beat (bank $0C). In the mod
these are read at run time by `mm6_weapons_mm5_damage` / `wpn5_tbl` (`src/mm6_weapons.c`). Mod weapon k: 33
Gravity, 34 Water, 35 Stone, 36 Gyro, 37 Star, 38 Charge, 39 Napalm, 40 Crystal, 41 Super Arrow, 42 Beat.

### Names (the ROM has none; community names, checked against what the code does)

| stage | boss | type (AI bank:entry) | what the code shows |
|---|---|---|---|
| $08 Dark 1 | **Dark Man 1** | $96 (09:$A2EB) via the RM intro shell | a slow walker that counter-fires an aimed shot whenever it is hit |
| $09 Dark 2 | **Dark Man 2** | $91 (09:$A05C) + 2 × $92 | walks at the player, speeds up as it loses hp; two crossing barrier pieces |
| $0A Dark 3 | **Dark Man 3** | $93 (09:$A12F) | jumps and hovers to fire; paralysing bubbles |
| $0B Dark 4 | **Dark Man 4** (disguised as Proto Man) | $A2 scene (03:$A000) → $98 (09:$A405) + 2 × $99 | the fake Proto Man scene, then a barrier-piece fighter |
| $0C Wily 1 | **Big Pets** [?] | $4F (02:$A000) + 2 × $7A + $71 | BG machine; eye open only while a BG block is pushed out |
| $0D Wily 2 | **Circring Q9** [?] | $7C (02:$A291) + 2 × $B1 + 2 × $7D | BG ring machine flying a figure-8 on a split |
| $0E Wily 3 | 8 refights + **Wily Press** [?] | pads $AF, shells $B3, return pad $B0; $A0 (02:$A61A) + $A1 | refight hub, then a BG crusher with a rising floor |
| $0F Wily 4 | **Wily Machine 5** → **Wily Capsule** | $A5 (04:$A000) → $AA (04:$A325), one slot | BG machine, then the teleporting BG capsule; Wily ($BA) jumps out |

The Wily names rest on lsmmega's IRQ labels (mode 7 `_irq_big_pets_*`, mode 5
`_irq_octoper_oa_circuring_q9_wily_press_wily_machine_5`) plus the behaviour. The Dark Man numbering follows the
stage (Dark Man N ends castle stage N); the type ids are not in stage order.

**Corrections to the task's guesses:**
- **Mega Water S and "Wily Tank"** are not castle bosses in this ROM: no fortress spawn list holds a boss other than
  the ones above, and every boss-room screen was checked. (Mega Water S is not traced here [?]; if it exists it is a
  Robot Master stage mid-boss.) Wily 1 is Big Pets, Wily 2 Circring Q9, Wily 3 the Wily Press.
- **Circring Q9 and Big Pets are Wily bosses, not Dark Man castle bosses.** All four Dark Man stages end with a Dark Man.
- **Wily Machine 5 and the Wily Capsule are one fight**, one slot, one screen (stage $0F screen 7), with a second bar fill.

### Labels and docs that are wrong
- **`MM5_BOSSES.md` "Common boss engine":** the intro-shell table entries 8-11 (types $96 $91 $93 $98, morph subs
  $53 $42 $4B $47) are the **Dark Man fights** (t = stage $08-$0B), not the refights. The refights use t 0-7
  (t = xscreen & 7 on stage $0E). Spawn codes $91/$93/$96/$98 do not exist as shells; the shells are codes $6C (Dark 1),
  $6A (Dark 2), $6B (Dark 3).
- **`MM5_ENEMIES_0-3.md` 1.6 / `MM5_BOSSES.md`:** "1C:$86C3 = the AI bank at $A000". A type whose bank is $1D but whose PC
  is below $A000 runs code in **bank $1C** (the loop bank at $8000): type $71's PC 1C:$8A63 is an RTS stub, type $30's
  1C:$90BA is the explosion spawner.
- **`MM5_ENEMIES_*` "stage bank = stage id":** true for the spawn list and the screen table, not for art (above).
- **fixed $F2C4** (named `delete_spawn_record` in the earlier MM5 docs) is the **entity reset/deactivate**: spawn idx
  $FF, PC hi 0 (the PC is re-seeded from the new type next frame), type, stun, hp, shape and the timers $0468-$0510
  cleared. Code that changes an entity's type calls it first (Dark Man 4's reveal, the refight return pad).
- **`MM5_ENEMIES_4-7.md` (Star $17):** `$1E = $80` is the deferred screen-redraw request/busy flag (fixed
  $DA31/$DA47, screen `$23`); the breakable-block lookup merely skips while it is set.
- **lsmmega `ram/ram.asm`:** `$78/$79` "irq_xcoord_1/2" and `$7A/$7B` "irq_scanline/ycoord": in IRQ mode 5, `$7A/$7B` are
  the PPU address ($2300) of the static floor band and `$78` is the top layer's X scroll.
- **1C:$84A6** (boss freeze) plays music $0A for every boss **except type $AA** (the Wily Capsule: $16).
- **`MM5_MUSIC.md`:** $2F / $30 (Proto Man whistle fake / real) are confirmed: $2F at 03:$A055 (the fake), $30 at
  03:$A126 (the real one, Dark 4) and 0D:$A245 (the ending).

---

## 1. Castle flow and shared machinery

### 1.1 Stage map
Music (fixed `$D4D2[stage]`, file 0x3D4E2): $08 on stages $08-$0B (Dark Man castle), $09 on $0C-$0F (Wily).
Boss music $0A, Wily-fight $16, victory $11 (player state $18).

| stage | art bank | boss | type | boss room (screen; spawn idx) | entry | body |
|---|---|---|---|---|---|---|
| $08 Dark 1 | $08 | Dark Man 1 | shell $B3 code $6C → $96 | scr $16 (216,0); idx 48 | RM intro shell 0A:$A2B3, t 8 | sprites |
| $09 Dark 2 | $09 | Dark Man 2 | shell code $6A → $91 (+$92 ×2) | scr $17 (216,0); idx 60 | shell, t 9 | sprites |
| $0A Dark 3 | $0A | Dark Man 3 | shell code $6B → $93 | scr $1D (216,0); idx 63 | shell, t 10 | sprites |
| $0B Dark 4 | $08 | Dark Man 4 | scene $A2 code $5E → $98 (+$99 ×2) | scr 3 (212,180); idx 1 | own scene + own fill (§2.4) | sprites |
| $0C Wily 1 | $0C | Big Pets [?] | $4F + $7A ×2 + $71 | scr $1B; idx 55-58 | own freeze + redraw + fade/fill | **BG**, IRQ mode 7 |
| $0D Wily 2 | $0D | Circring Q9 [?] | $7C (+$B1 ×2, $7D ×2) | scr $18 (128,88); idx 52 | same | **BG**, IRQ mode 5 |
| $0E Wily 3 | per screen | 8 refights | pads $AF, shells $B3 | hub scr 3; arenas scr 8-$0F | shell, t = xscreen & 7 | sprites |
| $0E Wily 3 | $0E | Wily Press [?] | $A0 + $A1 | scr 4 (128,24); idx 13 | own | **BG**, IRQ mode 5, moving split |
| $0F Wily 4 | $0E | Wily Machine 5 → Wily Capsule | $A5 (+$B2) → $AA | scr 7 (152,135); idx 3 | own (twice) | **BG**, IRQ mode 5 |

### 1.2 What follows each boss (death transforms, 1C:$87C3[type])
When hp reaches 0 the engine sets type = `$87C3[type]` in the same slot; the new type's PC is seeded next frame.

| handler | entry (file) | used by | does |
|---|---|---|---|
| $B4 | 0A:$A129 (0x14139) | the 8 RMs and **all four Dark Men** | `$AF` = 0 and the player's vflip cleared; 1C:$84BF (music $F0, slots 8-$17 except itself deleted); 16 pieces (type $03 sub $19, velocities 1C:$83BC-$83EC); sound $1D. **Stage $0E:** becomes the return pad $B0 (§3.5). Else: 255 f, then once player state 0: 0A:$A276 (sound $F1, SP0 restored, shot slots cleared), **player state $18**, delete |
| $AD | 0A:$A053 (0x14063) | $4F Big Pets, $7C Circring Q9 (and the child of $AC) | §3.3: BG palettes 1-3 black (the BG body vanishes), explosions, backdrop strobe 128 f, 128 f, **player state $18** |
| $AC | 0A:$A000 (0x14010) | $A0 Wily Press | spawns a type $AD child to run the $AD sequence; the head itself waits 60 f and flies off upward at 1.5 px/f |
| $A9 | 04:$A23A (0x0824A) | $A5 Wily Machine 5 | explosions, BG fade-out, 120 f, **same slot → $AA (the capsule)**, bar off |
| $C0 | 0A:$A1F8 (0x14208) | $AA Wily Capsule | Wily ($BA) jumps out; **player state $1C** (the ending; R5s); the $AD tail without state $18 |

**Player state $18** (victory, 1B:$8AE4, file 0x36AF4): lands, plays $11 for `$0468` frames, then ORs `$F2B2[stage & 7]`
(= 1 << n) into `$6E + (stage >> 3)`: **`$6F` holds the castle bits** (bit n = stage $08+n). Then: stage < 8 → state
$0F (weapon get); **stage $0B → state $14** (the Dark 4 aftermath scene, R5s); other castle stages → state $10
(teleport out → castle map, R5s). Stage $0F never reaches state $18 (the capsule's $C0 goes to the ending).

### 1.3 Dispatch
bank $1C $8000 loops over slots 1-$17: an entity whose PC hi (`$05A0`) has bit 7 clear gets its PC from 1C:$88C3/$8993
by type; R7 ($A000) = 1C:$86C3[type] (PCs below $A000 run in bank $1C itself). Helper parts with no code (type $71)
use RTS stubs and are driven by their boss through hard-coded or stored slot numbers. Changing an entity's type does
**not** re-seed its PC unless $F2C4 cleared it first (Dark Man 4's reveal relies on this).

### 1.4 Shared boss helpers (bank $1C, mapped at $8000 for every AI)
- **$84A6 boss_freeze** (0x384B6): if player state `$30` = 0: `$30` = $19 (frozen), music $0A ($16 for type $AA), carry
  clear; else carry set (the caller retries next frame).
- **$8477 meter fill** (0x38487): first call `hp` = 0, `$2F` = $80, `$56` = X; every 4th frame (`$9D & 3`) hp +1 with
  sound $26 until 28 (**112 f**); then `$30` = 0 (player free), carry clear. Same timing as the RM intro shell.
- **$8420 fade_and_fill**: pointer `$00/$01` → a 20-byte palette table, level in `$0468` (start $30): every 4th frame
  BG palettes 1-3 (`$0604-$060F` + master copy `$0624-`) and SP2/SP3 (`$0618-$061F`) = target − level (below 0 → $0F),
  level −= $10 (4 steps, 16 f). When it borrows: flags bit 2 (hidden) cleared on slots 8-$17 (all parts appear),
  then $8477.
- **$84BF clear_field**: music $F0, delete slots 8-$17 except itself.
- **$84D5 split_on** (A = 0): `$9D`, `$78/$79`, the pal-anim slots and the CHR-anim program cleared; `$7A/$7B` = $23/$00,
  `$9B` = $BF (line 191), **`$99` = 5 (IRQ mode 5)**, `$FD` = 2.
- **Deferred redraw**: `$1E` = $80, `$23` = screen → fixed $DA31/$DA47 writes that stage screen into the free nametable
  ($2800) over several frames (attributes last); `$1E` = 0 when done.
- **IRQ mode 5**: above line `$9B` the NMI scrolls X = `$78`, Y = `$FA`, nametable `$FD`; at the line the IRQ sets
  PPUADDR `$7A:$7B` ($2300) and scroll 0,0, so the rows below show nametable 0 from row 24 (the room's floor)
  unscrolled. **This is MM4's game mode 9** (Metall Daddy / Wily Machine 4).
- **Terrain probe offset** (fixed $C6DB): while `$46` ≠ 0, on stage $0E a probe at y ≥ $60 reads y + `$79`; on other
  stages every probe adds `$FA`. Used by the Wily Press's rising floor.
- Small movers used by the Dark Men: $84FC (x + y raw move, flags kept), $850B (face the player's side without changing
  dir), $851A (wall-probed x move, flags kept), $852F (dir ^= 3), $8538 (dir ^= $0C), $8541 (raw x move, flags kept),
  $854D / $8550 (jump: yvel `$857E/$8580[Y]`, xvel by |dx| class `$8582/$858A`; file 0x3858E-0x385A1).

### 1.5 Weapon-hit rules (1C:$809D, as `MM5_BOSSES.md`)
1. A = `(entry & $7F) | (shape & $40)`. **A = 0: no effect, the shot passes through.**
2. Water Wave (w 1) and Star Crash (w 9) with entry bit 7 **delete the target** (projectiles).
3. Not shootable (bit 6 clear) with a non-zero entry: **deflect** (sound $1E), except Water Wave (consumed), Gravity Hold /
   Charge Kick (nothing) and Napalm (special).
4. Shootable: buster entry 0 → deflect, else 1 (3 for a full charge); other weapons entry & $7F = 0 → deflect, else that damage.
5. **Boss slot** (`$56`, while `$2F` bit 7): stun $30 = **48 f** after a hit; hits during it use up the shot and do nothing
   (1C:$818D). Other targets: stun 8.
6. Pierce: a full charge passes through when the target's hp before the hit was < 4 (1C:$81F3).
7. **Hit flash:** Robot Masters and Dark Men blink with the hit-flash record. Types $4F, $7C, $A0, $A5, $AA (and $44) do not
   blink: fixed $E208 **whitens BG palettes 1-3** on alternate stun phases (the BG body flashes, as MM4's BG bosses).
8. **Consequence for barrier pieces** (Dark Man 2's $92, Dark Man 4's $99): their rows are 1 only for the buster and Rush
   Coil/Jet, with shape bit 6 clear. So **only the buster (and Rush) deflects off them; every MM5 weapon passes through**.

Contact (1C:$82C3): shape bit 7, the boss slot not stunned, player state < 6 and the contact box overlapping: player hp −=
`$85C3[type]`.

### 1.6 Invulnerability windows (summary)
| boss | window after a hit | other times shots fail |
|---|---|---|
| every boss slot | 48 f (`stun $30`) | — |
| Dark Man 1 / 3 | 48 f | — |
| Dark Man 2 / 4 | 48 f | the barrier pieces deflect the buster only (rule 8) |
| Dark Man 4 | 48 f | shape 0 (untouchable) during the scene and until its bar is full |
| Big Pets [?] | 48 f | eye closed (shape bit 6 by anim) unless a block is out; the $71 box between deflects everything |
| Circring Q9 [?] | 48 f | eye closed 30-120 f between 90-f openings (always open in the dive); armour $B1 deflects |
| Wily Press [?] | 48 f | shootable only from the hold through the rise (sub $57); underside $A1 always deflects |
| Wily Machine 5 | 48 f | only its own core test (box 0); the front $B2 deflects |
| Wily Capsule | 48 f | hidden = untouchable (about 90 f visible per cycle) |
| RM refights | 48 f | as the stage fights |

---

## 2. Dark Man castle bosses (stages $08-$0B)

Sources: bank $09 $A000-$A66E (types $91-$9A, file 0x12010-0x1267E), bank $0A (intro shell $A2B3, death $B4 $A129),
bank $03 $A000-$A41C (the Dark 4 scene, types $A2-$A4), bank $1B (player states), bank $1C (helpers).

### 2.0 What the four share
- **Rooms:** Dark 1 screen $16, Dark 2 screen $17, Dark 3 screen $1D are the same closed box as an RM boss room:
  ceiling solid to y 31, walls x 0-15 and 240-255, floor top **y 192**, the door gap in the left wall at y 144-191.
  Dark 4's room (screen 3, art bank $08) has a raised ledge on the left (floor top y 144 at x 0-47, y 160 at x 48-79)
  and the main floor at y 192. All four are **sprite bosses**: no split, no NT writes.
- **Intro (Dark 1-3):** the RM intro shell (type $B3, 0A:$A2B3) at (216,0) of the boss screen, t = stage:
  - the "already beaten → teleport out" check is skipped for stage ≥ 8 (0A:$A2D7)
  - player state $19, music $0A, drop with gravity to **y 176** (`$A3B4[t]`, 0x143C4+t), pose held at phase 0
    (`$A3C0[t]` = 0), meter +1 every 4 f with sound $26 (**112 f**)
  - morph (tables 0x143DC/0x143E8/0x143F4 + t): Dark 1 → type **$96**, sub $53, shape **$CB**; Dark 2 → **$91**, sub
    $42, shape **$D2**; Dark 3 → **$93**, sub $4B, shape **$CB**; (entry 11: Dark 4 → **$98**, sub $47, shape **$CC**,
    used only on a retry, §2.4). hp 28. Player state 0.
  - **xvel is not set by the morph**: it is the spawn code's velocity (1B:$9D12+code, 0x37D22+code): code $6C (Dark 1) =
    **0.50 px/f**, codes $6A/$6B = 1.00. Dark Man 1 walks at that speed.
- **Boxes** (fixed $F0F1/$F0B1): $CB = box $0B, contact half 20x24; $D2 = box $12, 16x26; $CC = box $0C, 18x24. A buster
  shot hits within W−5 / H−10.
- **CHR:** anim pair $14/$15 (fixed `$E33B[type]` = $14). Dark Man 1 and 3 claim CHR banks **$5E/$5F** (R4/R5); Dark Man 2
  and 4 **$5C/$5D**. Descriptors: bank $15 $BDC6-$BE33 (file 0x2BDD6-0x2BE43), one per sub below.
- **Hp / damage:** hp 28 each, contact 5. Death `$87C3` = **$B4** for all four (§1.2): 16 pieces, 255 f, player state $18.
  Gravity Hold does nothing to any of them; Charge Kick does nothing to Dark Man 2.

### 2.1 Dark Man 1 (stage $08, screen $16): type $96, 09:$A2EB (file 0x122FB)

What the code shows: a slow walker that keeps turning toward the player, fires one straight shot a second, and **answers
every hit with an aimed shot**. Below 18 hp it walks three times faster.

| PC | behaviour |
|---|---|
| $A2EB init | last-hp `$04B0` = 28, shot timer `$0480` = 60 |
| $A2FF walk | If the turn pause `$0468` runs: wait (nothing else runs); at its end face the player, sub **$53** (walk, 2 phases × 5 f). Shot timer −1; at 0 → straight shot. **If hp ≠ last hp (it was hit):** if hp < 18, xvel = **1.50** (01.80); then an **aimed** shot at once. Else: `move_x_raw` at xvel (spawn 0.50) toward the player; if facing the player changes the direction, sub **$52** (turn) and a **30-f** pause. last hp = hp. |
| $A364 shoot | face the player, sub **$54**; at anim tick 4 spawn type **$97** (shape $87, sub $51) at x ∓24 (spawn offset $40/$41 by facing): **straight 3.00 px/f** in its facing, or if this was a counter-shot, **aimed 16-way at 4.0 px/f** (speed set $10). |
| $A3D1 wait | while any $97 exists in slots 8-$17: wait. Then face the player, shot timer 60, sub $53, back to the walk. |

- Only one shot is ever on screen (the walk waits for it), and the counter-shot fires even mid-walk.
- **Quirk:** the hp < 8 branch at 09:$A32E means to set xvel 0.50 again, but a `BNE` after `LDA #0` falls through, so
  it is 1.50 too.
- **$97** (09:$A2CE): raw x + y move, no terrain, deleted off screen. Contact 4. Row (0x8A7): Water Wave / Star Crash $80
  (destroy it), Power Stone 1 (deflects: not shootable), else 0 (passes).
- **Damage $96** (w=0 file **0x8A6**): buster 1, **Water Wave 3**, **Beat 3**, Gyro/Crystal/Napalm/Super Arrow/Stone/
  Charge/Star/Rush 1, Gravity Hold 0. Best = Water Wave and Beat (3).
- **Weak point:** box $0B at the body (standing y 176): every weapon that travels along the floor reaches it.

#### Reuse verdict (Dark Man 1)
- **Plain MM5 boss file** on the `mm6_boss5_*.c` pattern (`mm6_boss5_charge.c` is the reference): MM6's intro object,
  the body in slot 8, `en_boss_hits` with MM5 rows. The walk is Charge Man's; the counter-shot is a "hp changed" test.

### 2.2 Dark Man 2 (stage $09, screen $17): type $91, 09:$A05C (file 0x1206C)

What the code shows: it walks straight at the player all the time, stopping for 2 s whenever the player passes it, and
gets faster as it is hurt. Two **barrier pieces** ($92) swing back and forth across its body. It fires nothing: the
danger is contact.

- **Set-up** (09:$A000 with `$0D` = $57): two type **$92**, shape **$A0** (contact, not shootable; box $20, half 11x20), sub
  $46 (8 phases × 3 f), flags +8, at x +16 (dir left) and x −16 (dir right), y −6 (spawn offsets $58/$59); xvel **0.50**;
  turn timer 64; `$0480` = the parent's slot.
- **$A06D main** (every frame): `$0480` = own x (the pieces read it as "last x").
  - If the stop timer `$0468` runs: wait; at its end restore the walk sub, face the player.
  - **Speed steps:** table 09:$A0E1 (0x120F1, hp thresholds 26, 23, 20, 17, 14, then 0 = end) and 09:$A0E7 (0x120F7,
    subs). When hp ≤ the next threshold: sub = $43/$43/$44/$44/$45 (the walk anim gets faster: $42 13 f, $43 10 f, $44 7 f,
    $45 4 f per phase), and **xvel +0.25**. Start 1.00 (spawn code $6A) → **2.25 px/f** at hp ≤ 14.
  - `move_x_raw`, then face the player: if that changes the direction, keep the walk sub, sub **$41** (stand) and stop for
    **120 f**.
- **$92 pieces** (09:$A0ED, file 0x120FD): every frame raw x move at 0.50 in their own direction (reversed every **64 f**),
  plus the parent's x change since last frame; deleted if the parent is no longer type $91. So each sweeps 32 px across
  the body: the right one from +16 to −16 and back, the left one mirrored. Contact **5**. Row (0x8A2): buster 1, Rush
  Coil/Jet 1, Charge Kick $80, else 0 → **only the buster and Rush deflect**; every MM5 weapon passes through them (§1.5).
- **Damage $91** (w=0 file **0x8A1**): buster 1, **Beat 3**, Crystal Eye / Napalm Bomb / Super Arrow 2, Water/Gyro/Stone/
  Star/Rush 1, Gravity Hold 0, Charge Kick $80 (no effect).
- **Weak point:** box $12 (half 16x26) at standing height; reachable by anything along the floor, blocked for the buster
  only when a piece is in line.

#### Reuse verdict (Dark Man 2)
- **Plain MM5 boss file** (`mm6_boss5_*` pattern). The two pieces are a fixed-offset pair of part objects that follow the
  body's x delta, as Mothraya's parts in `mm6_boss4w_mothraya.c`. The mod must decide what its own weapons do on the pieces
  (MM5: only the buster bounces).

### 2.3 Dark Man 3 (stage $0A, screen $1D): type $93, 09:$A12F (file 0x1213F)

What the code shows: close in, it fires a spread of three slow bubbles that **paralyse** Mega Man; far away it walks or
jumps. While Mega Man is paralysed it always jumps at him. At the top of each jump it **hangs in the air** and fires four
aimed shots.

| PC | behaviour |
|---|---|
| $A12F | pause `$0498` −1 (16 f after a walk). If the player is paralysed (`$54` ≠ 0) → **jump**. Else face the player; if \|dx\| < $40 → **bubbles**. Else r = (\|dx\| + `$E7` + C) → stored to **`$E6`**, & 3: 0 → **jump**, else **walk**. |
| walk $A238 | sub **$4D**, xvel 1.00, `move_x_probe` (probe $1E; reverses at a wall) for **15 f**, then sub $4B and the 16-f pause. |
| bubbles $A255 | sub **$4E** (10 phases × 5 f), facing the player. At anim tick 4 of phase 8: three type **$95** (shape $06, sub $50) from the body centre, 16-way directions aim−1, aim, aim+1, **2.0 px/f** (speed set $08). Phase 9: sub $4B, wait until no $95 is left, then $A12F. |
| jump $A184 | `$8550` with \|dx\|/2 and Y=1: yvel **7.07** (07.12) up, xvel by \|dx\|/2 class: **1.77** (\|dx\| ≥ 160), **1.06** (≥ 64), **0.56** (else). Sub **$4C** (crouch, 3 phases × 9 f). Rising: gravity + probe $1C, x probe $1E. |
| apex $A1B2 | when yvel turns negative: sub **$4F** (10 phases × 5 f), **no movement** (it hovers), faces the player. At tick 4 of phases 1, 3, 5, 7: type **$94** (shape $86, sub $51) at x ∓16 in front, **aimed 16-way at 4.0 px/f**. Phase 9: sub $4C, falls on. Landing: tick 8 → $A12F. |

- **The paralysis:** a $95 bubble (09:$A2D4, file 0x122E4) moves raw (no terrain); when its own overlap test (fixed $EF87)
  touches the player (state < 6) it calls 09:$A662: **sprite palettes 0-1 colours 2-3 = $20 (white)** and **`$54` = $FF**.
  - Player side (1B:$800C, file 0x3601C): while `$54` ≠ 0 the player's state code does not run (anim held), `$54` −1 per
    frame; at 0 the palette is restored (fixed $F3BF). So **255 f** of paralysis.
  - Getting hurt (1B:$82F1 area) clears `$54`; the pause menu is blocked while it is set (fixed $DE89).
  - Contact damage of $95 is **0**: the bubble only paralyses. Row (0x8A5): Water Wave / Star Crash destroy it, everything
    else passes through.
- **$94** shots (09:$A2CE): contact 4; Water Wave / Star Crash destroy them.
- RNG: 09:$A15B `ADC $E7` onto \|dx\| with carry set (the `CMP #$40` result), stored to `$E6`.
- **Damage $93** (w=0 file **0x8A3**): buster 1, **Beat 3**, Gyro Attack / Super Arrow 2, Water/Crystal/Napalm/Stone/Charge/
  Star/Rush 1, Gravity Hold 0.
- **Weak point:** box $0B (half 20x24); on the floor, or high at the apex: yvel 7.07 with gravity 0.25 peaks about 100 px up, near y 76 [?].

#### Reuse verdict (Dark Man 3)
- **Plain MM5 boss file.** The paralysis needs a player hook: the mod already freezes the player's state machine for
  Bright Man's quake stun and Metall Daddy's quake (`mm6_boss4_bright.c`, `mm6_boss4w_metall.c`): add "255 f or until hurt,
  white palette".

### 2.4 Dark Man 4 (stage $0B, screen 3) and the fake Proto Man scene

**Spawn:** stage $0B idx 1, screen 3 (212,180), code $5E: type **$A2** (03:$A000, file 0x6010), sub $9E (Proto Man
standing), flags $04 (hidden). Anim pair $12/$13 (Proto Man records, CHR bank **$2B**). Stage $0B idx 0 (screen 0, type
$49, 1D:$B876) is the stage's opening scroll set-up (IRQ mode 2), R5s.

#### A. The scene (first visit), all in bank $03
| step (PC) | what happens |
|---|---|
| $A000 | **If `$69` = 4** (the scene was already played this visit): F2C4, sub $47, **type $B3** → the normal intro shell with t 11 → Dark Man 4 (shape $CC, hp 28). Skips the scene. |
| $A01C | unhide. Once player state 0: `$33/$34` = 0, **`$69` = 4**, player sub 1, faces right; slot-0 `$0468` = **saved player hp `$B0`**; player state **$11** (walk right to x 132, then state $12); **sound $2F (fake whistle)**. |
| $A05A | when the player is at x $84: 60 f, sub $A0. |
| $A076 | sub $A1 (walk), the player's sub $0D (turned); walks left (`move_raw_b`) to x **172**, sub $A0, 28 f. |
| $A0B2 | fires type **$A3** (sub $A6, x 164, **4.00 px/f left**). Contact (03:$A26C, own overlap test): sound $1C, the player's sub $11 (hurt), **player hp `$B0` = $81 (1 unit)**. No damage table: it is scripted. 40 f. |
| $A0F0 | walks left to x **164**, sub $A0, 60 f; **sound $30 (the real whistle)**; 60 f; sub $9F (startled), the player's sub $1F; **225 f**. |
| $A157 | spawns **$A4 the real Proto Man** (03:$A2DF, file 0x62EF) at (36,0) facing right; he falls to **y 132** (the ledge, floor top y 144) and takes sub $A4. |
| $A192 | when he has landed: sub $A1, walks right to x **212**, sub $A0, 30 f; fires an $A3 (sub $A6) up-left at him (xvel 4.00, yvel 1.52, dir up-left). Then sub $9E and the PC parks on an RTS (03:$A215). |
| (Proto Man $A300) | when the fake is back at x 212: 60 f, sub $A3, fires an **$A3 sub $A5** (his shot: x 44, xvel 4.00, yvel 1.31, down-right) and hops (yvel 5.18). |
| (his shot $A297) | at x ≥ 208 it hits the fake: the fake's sub → 0 (it despawns); a new entity at the hit point runs **03:$A22E, the reveal**: after 20 f, 4 steps of 8 f alternating Dark Man 4 (type $B5, sub $47, y 176) and the fake (type $A2, sub $9E, y 180) (tables 03:$A260/$A264/$A268, file 0x6270); then F2C4, **type $98**, shape 0 → Dark Man 4's own intro (B). The player faces left. |
| (Proto Man $A35F-$A41C) | lands, hops right (xvel 1.13, yvel 2.83) once the fake slot is type $98; on landing at y 148 he drops a **type $6D sub $63** (2 frames, CHR bank $04: an energy item [?]) at y 152 and stores its slot in the player's `$0480`; 30 f; sub $A2 (beam), reversed gravity up and off the top, deleted. The player: sub 7, yvel 4.49, **state $13**. |
| player state $13 (1B:$88CA, file 0x368DA) | Mega Man hops to x 64, collects (deletes) the item, faces right, then **refills hp +1 every 4 f (sound $26) up to the saved hp** in `$0468`. |

So the fake shot leaves Mega Man at 1 unit, and the real Proto Man's item gives back exactly what he had before the scene.

#### B. Dark Man 4: type $98, 09:$A405 (file 0x12415)
- **Own intro** (when hp ≠ 28, i.e. after the reveal): wait for player state 0 and the player standing on the floor
  (y ≥ $B4), boss_freeze (music $0A), meter fill (112 f, 1C:$8477), then shape **$CC** (until then shape 0: untouchable).
  After a shell morph (retry) hp is 28 and it goes straight to the fight.
- **Set-up** (09:$A000 with `$0D` = $3B): two type **$99** (shape $A0, box $20, contact **6**) at x −32 / +32, y −6 (offsets
  $3C/$3D), xvel 1.00; `$0480` = mode.

| mode / PC | behaviour |
|---|---|
| 0, $A444 | sub $47, face the player for **32 f**. Then `$E5` = `$E5` + `$E6` + C (stored), bit 0: 1 → mode 3 (volley), 0 → mode 1 (jump). |
| 3 volley $A4ED | sub **$49** (8 phases × 16 f): at tick 8 of phases 1, 3, 5 a type **$9A** (shape $87, sub $4A) at x ∓28, y −6 (offsets $51/$52), **straight 4.00 px/f**. Phase 7 → mode 0. |
| 1 jump $A480 | 20 f, face the player, `$854D` Y=1: yvel **7.07**, xvel by \|dx\| class **2.65 / 1.77 / 1.06 / 0.56** (\|dx\| ≥ 128 / 80 / 32 / less). Sub $48. Landing (probe $1C) → mode 2. |
| 2 $A4D7 | sub $47, wait until both pieces report "back" (`$0498` ≠ 0), then mode 0. |

- **$99 barrier pieces** (09:$A545, file 0x12555), deleted if the parent is not type $98:
  - mode 0: raw x move at 1.00 toward the boss (they converge from ±32 over the 32 f).
  - mode 3: xvel 2.00, reversing every 32 f (first leg 16 f): they swing across the body while it fires.
  - mode 1: xvel **4.00 outward**, off the screen; parked at x 16 / 240 of the next screen; reversed.
  - mode 2 (landed): fly back at 4.00 until within 32 px of the boss, then set `$0498` = $FF ("back").
  - Row (0x8A9): buster / Rush Coil / Rush Jet 1, else 0: **only the buster deflects** (§1.5); every MM5 weapon passes.
- **$9A** shots (09:$A65F): contact 6; Water Wave / Star Crash destroy them.
- RNG: 09:$A44C `LDA $E5 / ADC $E6`, stored to `$E5`; the carry-in is whatever the face-the-player calls left [?].
- **Damage $98** (w=0 file **0x8A8**): buster 1, **Beat 3**, Power Stone / Star Crash 2, Water/Gyro/Crystal/Napalm/Arrow/
  Charge/Rush 1, Gravity Hold 0.
- **Death:** $B4 → player state $18 → **state $14** on stage $0B (the castle-collapse/Wily scene: R5s).

#### Reuse verdict (Dark Man 4 + scene)
- **Fight:** plain MM5 boss file; the pieces as Dark Man 2's (shared code: both come from 09:$A000).
- **Scene:** a scripted cutscene with three actors (fake, real Proto Man, his shot/item), player scripted states $11/$12/$13,
  the hp drop to 1 and the refill to the saved value, and two whistles. The mod's scene system (`mm6_scene4.c`, which plays
  MM4's Cossack 4 rescue with Proto Man) is the model. Keep `$69` = 4 semantics: a retry skips the scene and uses the shell.
- **Sprites:** Proto Man's records (anim pair $12/$13, CHR $2B) and Dark Man 4's ($14/$15, CHR $5C/$5D) are both needed for
  the 4-step reveal.

---

## 3. Wily Castle bosses (stages $0C-$0F)

Sources: bank $02 $A000-$A7D4 (types $4F, $7A, $7B, $7C, $7D, $7E, $A0, $A1), bank $03 $A41D-$A4CE ($AF/$B0), bank $04
$A000-$A63F ($A5-$AB, $B2, $47), bank $0A (death handlers), bank $0D ($B9/$BA, only to name them), bank $1B (player states
$15-$17, warp tables $8FBB/$8FE3), bank $1C ($8420-$84F5 helpers, $90BA type $30, $8A63 stub), bank $1D ($B472 type $7F,
$BB3B type $B1), the fixed bank (IRQ/NMI, $DA31 redraw, $E0F0/$E208 hit flash, $EFF8 shot test, $C6DB probe offset).
Weapon row of type t, weapon w: file `0x10 + w*0x2000 + 0x800 + t`; contact `0x385D3 + t`; death `0x387D3 + t`.
The shared helpers (freeze, fade + fill, split_on, redraw, IRQ mode 5) are in §1.4.

### 3.1 Wily 1 (stage $0C, bank $0C, screen $1B): **Big Pets** [?]

What the code shows: a BG machine filling the right side. A small sprite "eye/mouth" (type $4F) high on the
right is the only weak point and is **open only while one of two BG blocks is pushed out**. The two blocks
(type $7A, BG art on two scrolled bands) sit stacked at the right; **shooting a block slides it left across
the room at 4 px/f**, pushing and hurting the player, then it shakes and slides home at 2 px/f. The head
launches 1-2 small zig-zag robots (type $7B) every 210 f. Name: lsmmega labels IRQ mode 7
`_irq_big_pets_1/2`, and the behaviour (a block-stack pet that spits mini pets) fits Big Pets.

#### A.1 Entities (spawn list stage $0C idx 55-58; slots $17 down in list order [?])
| idx | type | entry | at (x,y) | shape | flags | role |
|---|---|---|---|---|---|---|
| 55 | **$4F** | 02:$A000 (0x4010) | (212,82) | $89 (contact, shootable bit toggled) | $04 inert | head / weak point, boss slot; hp 28 by fill |
| 56 | $7A | 02:$A116 (0x4126) | (216,144) | $A1 (contact, not shootable; box $21) | $06 inert + solid platform | upper BG block; drives band 1 (`$78`) |
| 57 | $7A | same | (216,176) | $A1 | $06 | lower BG block; drives band 2 (`$79`) |
| 58 | $71 | 1C:$8A63 (RTS stub, 0x38A73) | (216,112) | $E1 (contact + shootable, row all 0 → **every shot deflects**) | $04 | static deflector box between head and blocks; sprite sub $BF [?neck] |
| spawned | $7B | 02:$A214 (0x4224) | (216,52) | $C0 | from head | mini robot ("Petit Pets" [?]) |

Boxes (fixed $F0F1 W / $F0B1 H, contact thresholds incl. the player): $09 = 20/28, $21 = 32/28, $32 = 36/28
(the blocks' damage box), $00 = 16/20. Buster box = W−5, H−10 (fixed $F145/$F131 index 0).

#### A.2 Room, BG body, IRQ split
- Boss room = room 15 (screen $1B, `$A968` $80 = door room); screen $1A (room 14) is the door corridor.
  Collision of screen $1B (layout $1B): **open, floor top y 192, no walls** (player x clamped 16-240).
- Screen **$1D** is a hidden picture screen (open, floor at 192, outside the room list): the intro redraws
  it into the second nametable (`$23 = $1D`) and shows it (`$FD = 2` = NT $2800). So the whole machine,
  blocks included, is **BG**.
- **IRQ mode 7** (`$99 = 7`, `$9B = $80`; lsmmega `_irq_big_pets_1/2`, `irq_loop_flag` 1 = short delay loop):
  lines 0-127 normal scroll; at line ~128 X scroll = **`$78`**; 32 lines later (latch $1F, line ~160) X scroll
  = **`$79`**, to the bottom of the screen. Only PPUSCROLL is written, so the nametable stays $2800.
- Each block writes its band every frame (02:$A1CE): `$78` (block at y 144) or `$79` (y 176) = `$D8 − x`.
  Home x $D8 → scroll 0. The bottom band includes the floor rows (192-239): they scroll with the lower block,
  which is only invisible if the picture's floor row is horizontally uniform [?].
- The blocks are also the collision: flags bit 1 = solid platform (MM5_ENEMIES_0-3 §"$0528"), box $21
  (about 48x32 px), moving with the band.

#### A.3 CHR / palettes
- BG: the intro sets **R1 (`$EB`) = $E8** (1 KB banks $E8/$E9 → BG tiles $80-$FF; file 0x7A010) for the
  machine art; R0 stays the stage's.
- Sprites: anim pair $12/$13 (fixed $E33B[type] = $12). Records claim 1 KB bank **$4A** (R4, tiles $80-$BF;
  file 0x52810): head subs $C2/$C3 (descriptors 0x27F3D / 0x27F42; 3 phases × 5 f, 4 sprites), mini robot
  $BE (0x27F2C, 8 phases × 7 f), $71's sub $BF (0x27F36: an 11-sprite frame and a 1-sprite frame alternating
  every 2 f [?flicker]). The blocks' sub $62 is a 1-sprite placeholder from CHR bank $04 (not the art).
- Palettes: fade table **02:$A26F (0x427F), 20 bytes** = BG 1-3 then SP2/SP3 (colours: read from the cited
  address).

#### A.4 Intro and AI
1. **$A000**: freeze (1C:$84A6) → `$1E = $80`, `$23 = $1D` → wait for the redraw.
2. **$A017**: `$9D = $78 = $79 = 0`, `$9B = $80`, `$99 = 7`, `$FD = 2`, `$EB = $E8`; fade level $30.
3. **$A040**: fade (16 f) + fill (112 f) via 1C:$8420 with table $A26F. Then `t = 210`, anim phase 2, tick 0.
4. **$A067 main (every frame):**

| step | behaviour |
|---|---|
| volley timer | `t` −1; at 0: `t = 210`; n = (`$E4 + $E7 + C`) & 3 → 0: one robot, else two (not stored). |
| robot spawn | type $7B, sub $BE, at (216,52), yvel **+2.00 (up)**, shape $C0, hp 1. Its target x: `$E4 = $E4 + $E5 + C`, & 7 → 02:$A283 (0x4293, 8 x values); equal to the previous pick → next entry. Stored in the robot's `t`. |
| eye | sub **$C2** (open: phases closed→open, held at phase 2) unless both `$78` and `$79` are 0 or $FF, then sub **$C3** (close, held at phase 2 = closed). `$FF` = the 1-px return jitter at home. |
| shootable bit | shape bit 6 = 02:$A28B[(sub $C3 ? 3 : 0) + phase] (0x429B): set only on $C2 phase 2 and $C3 phase 0 = **while the eye is open**. Otherwise shots deflect (sound $1E). |

5. **Block $7A ($A116)**, only while `$2F` bit 7 (meter on), player state < 8 and weapon `$32` ≠ 7 (Gravity
   Hold): fixed $EFF8 tests player shots (slots 1-3, type ≥ $70) against the block.
   - **Hit:** the shot is deleted (fixed $F2F3; not Beat $79 / $C5), no damage. dir left, xvel **4.00**,
     PC $A14C: slides to **x $20 (32)** (46 f); 30-f stop with a 1-px x jitter in its first 10 f; then right at
     **2.00** to x $D8 (92 f); a 6-f jitter; back to idle. About **168 f** of open eye per pushed block.
   - While moving (02:$A1F6), a player overlapping the block's box one pixel up gets the block's velocity
     as conveyor push (`$39/$3A/$3B`) = carried/pushed.
   - Every frame (02:$A1CE): band scroll, then a contact test with the larger box $32; overlap → 1C:$82B8
     player contact damage **5** (`$85C3[$7A]`). The upper block (y 128-159) misses a standing player; the
     lower one (y 160-191) sweeps the floor: jump onto it or over it.
   - Shots that hit a moving block pass through (row all 0, shape bit 6 clear = no effect).
6. **Mini robot $7B ($A214):** rises raw at 2 px/f until it leaves the top (≈ 27 f), then re-enters at
   y 0 at the picked x with xvel = yvel = **1.41** ($01.6A), dir down-left, and zig-zags down: horizontal
   direction flips every **22 f**. No terrain; removed off screen by the engine. hp 1, contact 2.

RNG: $A073 `$E4 + $E7 + C` (carry from the frame's earlier code; not stored); $A0A2 `$E4 + $E5 + C` → `$E4`.

#### A.5 HP, damage, death
- **HP 28**, boss slot $4F. 48-f i-frames.
- **Weapon row $4F** (w=0 file **0x85F**): buster 1, **Crystal Eye 4 (best)**, Gyro/Napalm/Super Arrow/Power
  Stone/Star Crash/Rush Coil/Rush Jet/Beat 1, **Water Wave 0** (consumed, no damage), Gravity Hold 0 and
  Charge Kick $80 (no effect). Not freezable (MM5 has no freezer).
- $7A row (0x88A) and $71 row (0x881): all 0. $7B row (0x88B): 1 for everything except Gravity Hold 0.
- Contact: $4F **10**, $7A 5, $71 5, $7B 2.
- **Death:** `$87C3[$4F]` (0x38822) = **$AD** (§3.3).

#### A.6 Porting traps
- Weak point only while a block is out: the eye is driven by the band scroll values, not by a timer.
- The blocks are BG bands of one picture (screen $1D) shifted by a two-IRQ split, with entity collision
  (solid platform flag) and push/carry; their own AI consumes the shots.
- Shooting the lower block launches it at the player: the fight is "shoot a block, jump it, shoot the eye".
- Gravity Hold selected disables the blocks; Beat is not consumed by them.
- The $71 box deflects every shot aimed between the eye and the blocks.

#### Reuse verdict (Big Pets [?])
- **Bands:** `mm6_boss4w_square.c` already scrolls MM4 Square Machine's BG blocks in bands with moving
  solid platform objects (`mm6_layer4.h` splits): here only two bands (line 128 / 160), one block each, on a
  256-px picture (screen $1D on the free CIRAM page, as `mm6_boss3w_machine.c`).
- **Base:** an MM5 sibling of `mm6_boss4w.c` (bar fill +1 / 4 f, 112 f; BG whiteout on hits; 48-f window).
- **Carry/push:** the conveyor-carry of MM5 lifts (`mm6_enemies5_stone.c` "WAIT … MOVE (raw, the rider
  carried)").
- **Mini robots:** a two-phase raw mover; trivial.

---

### 3.2 Wily 2 (stage $0D, bank $0D, screen $18): **Circring Q9** [?]

What the code shows: a BG body (picture screen $19) that flies a sideways figure-8 over the room on an IRQ
split, with a sprite core/eye (type $7C) in its centre and two deflecting armour boxes above and below it
(type $B1). It lobs bombs from its top every 60 f while looping, and after each loop dives in a W toward the
player with the eye held open, firing two aimed shots. Two lifts rise from the floor when ridden. Name:
lsmmega's IRQ mode-5 label lists `circuring_q9`; stage $0D = Wily 2.

#### B.1 Entities
| idx / origin | type | entry | at (x,y) | shape | role |
|---|---|---|---|---|---|
| 52 | **$7C** | 02:$A291 (0x42A1) | (128,88) | $A9 closed (contact only, box $29 56/28) / **$F3 open** (contact + shootable, box $33 40/28) | core / eye, boss slot |
| spawned | $B1 ×2 | 1D:$BB3B (0x3BB4B) | core x, core y −28 / +28 | $EA (contact + shootable, row 0 → **deflect**; box $2A 40/24) | armour boxes riding the core |
| spawned | $7D ×2 | 02:$A539 (0x4549) | (52,188) and (196,188) | $22, flags +1 (one-way platform) | lifts |
| spawned | $7E | 02:$A533 (0x4543) | core x, core y −68 | $80 | lobbed bomb |
| spawned | $7F | 1D:$B472 (0x3B482) | core x, core y +20 | $85 | aimed shot |

#### B.2 Room, BG body, IRQ split
- Boss room = room 10 (screen $18): **open, floor top y 192, no walls**. Screen $19 (room 6's second screen,
  no collision at all) is the body picture: redrawn into the second nametable (`$23 = $19`).
- **IRQ mode 5** (1C:$84D5: `$99 = 5`, `$9B = $BF`, `$7A/$7B` = $23/$00, `$FD = 2`; also clears pal-anim
  slot 3 and the CHR anim): above line 192 the NMI uses **X = `$78`** (mode 5 only, lsmmega nmi.asm), Y =
  `$FA`, NT $2800; at line 191 the IRQ sets PPUADDR $2300 + scroll 0 → rows 24-29 of NT $2000 (the room's
  floor) unscrolled. Same layout as MM4's mode 9 (Metall Daddy / WM4).
- Every frame (02:$A458): **`$FA = $98 − y`, `$78 = $80 − x`** → picture point (128,152) of screen $19 is
  drawn at the core. Initial `$FA = $40`.

#### B.3 CHR / palettes
- BG: **R0 (`$EA`) = $EA** (1 KB banks $EA/$EB → BG tiles $00-$7F; file 0x7A810).
- Sprites: anim pair $12/$13, CHR bank **$4A** (R4). Eye sub $BA (0x27F0A): 23 phases × 5 f: phase 0 closed,
  1 opening, 2-17 open, 18 closing, 19-22 closed. Lift $BD (0x27F29), bomb $BB (0x27F23), shot $BC (0x27F26).
- Palettes: fade table **02:$A5A4 (0x45B4), 20 bytes** (BG 1-3, SP2/SP3).

#### B.4 Intro and AI
1. **$A291**: freeze → redraw screen $19 → **$A2A8**: 1C:$84D5 (mode 5), `$EA = $EA`, fade level $30,
   `$FA = $40` → **$A2C6** fade (16 f) + fill (112 f) with table $A5A4.
2. **Set-up**: two lifts (left x $34 dir up-left $0A, right x $C4 dir up-right $09, y $BC, xvel = yvel 0.40
   ($00.66)); two $B1 (offsets −28 / +28); core to (128,88); eye timer `$04E0` = 02:$A5FF[`$E4` & 3]
   (0x460F: **30/60/90/120 f**); loop index $3F, step timer 2, bomb timer 60.

| state | behaviour |
|---|---|
| **loop** $A33E | (60-f pause `$04C8` first if set.) Every 4 f the index (`$0480`) +1 & $3F; direction = 02:$A5B8[i < $20 ? i : i − $10] (0x45C8, 16-way ids), speed set $08 = **2.0 px/f** (fixed $F470), raw move both axes. One lap = 64 steps = **256 f**: a sideways figure-8, simulated x 48-208, y 68-108, starting and ending at (128,88). Every **60 f** a bomb $7E. |
| → dive | at the end of a lap: xvel **1.20** ($01.33), yvel **0.85** ($00.D9), face the player + down; 66-f pause then 4 legs of **66 f** ($42): down-toward, up-away, down-away, up-toward (dir ^= $0C, and ^= 3 on odd legs: 02:$A5E8, 0x45F8) = a **W** through y 88-144, x 128 ± 79. An **aimed shot $7F** after legs 1 and 3. Eye forced open: anim phase from 02:$A603 (0x4613) = 1 or 16, held at 16, shape $F3. After the 4th leg a 60-f pause (02:$A5EC), new eye timer, back to the loop. |
| eye (every frame, $A421) | phase ≥ 19: shape $A9. Phase 0: held, shape $A9, eye timer −1; at 0: new timer 02:$A5FF[(`$E5 = $E4 + $E5 + C`) & 3], phase 1, shape $F3. So **open (shootable) for phases 1-18 = 90 f** after a random 30-120 f closed wait; always open during the dive. |

- **Bomb $7E** (02:$A469): sub $BB, shape $80 (contact, not shootable), spawned 68 px above the core, yvel
  **+3.48** ($03.7A, up), gravity, no terrain (02:$A533 = gravity + raw x). Faces the player; xvel by |dx|
  (thresholds 02:$A5F0 (0x4600; its first entry is never compared) → xvel 02:$A5FA/$A5F5
  (0x460A/0x4605): 1.28 below 96 px, 1.92 from 96, 2.56 from 128, 3.20 from 160, 3.84 from 192). Contact 5.
- **Aimed shot $7F**: 16-way aim (fixed $ECC2), speed set $28 = **3.0 px/f**, straight raw move, deleted off
  screen. Contact 5.
- **Lift $7D** (02:$A539): waits until the player stands on it (fixed $EF87 one pixel up), then moves its
  diagonal at 0.40/0.40 px/f for **130 f** (`$82`) carrying the player in x (not if |dx| ≥ 18), reverses
  both axes, comes back 130 f, snaps to y 188 and waits again. As spawned, both rise **outward** (left one
  toward x 0, right one toward x 248) by about 52 px [?: check by play; it may be intended inward].
- RNG: set-up `$E4 & 3` (plain read); eye `$E5 = $E4 + $E5 + C`.

#### B.5 HP, damage, death
- **HP 28**, boss slot $7C, 48-f i-frames, BG whiteout on hits.
- **Weapon row $7C** (w=0 file **0x88C**): buster 1, **Gyro Attack 4 (best)**, Crystal/Napalm/Super Arrow/
  Power Stone/**Gravity Hold 1**/Star Crash/Rush Coil/Rush Jet/Beat 1, Water Wave 0 (consumed), Charge Kick
  $80 (no effect).
- $B1 row (0x8C1): all 0 → deflect. $7E / $7F rows (0x88E / 0x88F): Water Wave and Star Crash $80 = they
  destroy the projectile; other weapons pass through. $7D row 0.
- Contact: $7C 5 (closed and open), $B1 5, $7E 5, $7F 5, $7D 0.
- **Weak point:** the core box $33 (buster: |dx| < 35, |dy| < 18) at the body position: y 68-108 while
  looping (a jump from the floor or a lift reaches the low half), down to y 144 in the dive; x 48-208.
- **Death:** `$87C3[$7C]` (0x3884F) = **$AD** (§3.3).

#### B.6 Porting traps
- The body is a picture moved by scroll (`$78`/`$FA`) above a fixed 48-line floor band.
- Vulnerability is the eye anim phase (1-18), plus forced open in the dive. The armour boxes deflect
  everything aimed 28 px above/below the core.
- Lift start phase: lifts wait for a rider, so no intro drift.
- Gravity Hold does 1 here (it does 0 on Big Pets).

#### Reuse verdict (Circring Q9 [?])
- **Body:** `mm6_layer4.h` mod-written splits with a top layer scrolled by the boss and a fixed floor band
  from line 192: exactly what `mm6_boss4w_wm4.c` / `mm6_boss4w_metall.c` do for MM4's mode 9. The same
  layer serves Octoper OA (Napalm stage) if `mm6_enemies5_napalm.c`'s BG-layer drill already uses it
  (it includes `mm6_layer4.h`).
- **Path:** data-driven (02:$A5B8 directions read from the ROM).
- **Lifts:** the rider-triggered lift of `mm6_enemies5_stone.c` with a 130-f there-and-back path.
- **Base:** the same MM5 fortress base as Big Pets.

---

### 3.3 Death handler $AD (bank $0A $A053, file 0x14063), used by $4F and $7C
1. 1C:$84BF: music **$F0** (stop), deletes slots 8-$17 except itself (blocks, lifts, armour, shots go).
2. ($A056, the entry `$C0` jumps to) pal-anim slots `$05F0-$05F3` and CHR anim `$05D0` off; sub 0 (sprite
   gone); **BG palettes 1-3 + masters (`$0604-$060F`, `$0624-$062F`) = $0F black** → the BG body vanishes;
   `$18 = $FF`.
3. Spawns **type $30** (1C:$90BA, file 0x390CA) at the boss: 5 explosions (type $2F, sub $42, spawn offsets
   $19-$1D), one every 16 f, sound $2C each, then deletes itself.
4. **$A09C**: 128 f; every 8 f the backdrop `$0610` alternates the two colours at 0A:$A2B1 (0x142C1).
5. **$A0CA**: 128 more frames, then:
   - **type $AD** (these two bosses): wait until player state 0, 0A:$A276 (sound $F1, SP0 restored from
     0A:$A2AD, player-shot slots 1-4 cleared, player xvel 1.4C), **player state $18 (victory)**, delete. The
     IRQ mode (`$99`), `$FD`, `$FA` are **not** reset here (the stage-clear path must) [?].
   - **type $C0** (another boss's handler 0A:$A1F8 jumps into step 2 without changing its type): slot-0 timer
     `$0468 = $78` (120), `$99 = $FD = $FA = 0` (split off, scroll home), delete; no state $18 here.
- Total ≈ 256 f from the kill to the victory state.

### 3.4 Wily Press [?] (stage $0E, screen 4, room 2)

#### Entities
| spawn idx | type | entry (file) | at | shape | hp | role |
|---|---|---|---|---|---|---|
| 13 | **$A0** | 02:$A61A (0x0662A) | (128,24) scr 4, code $5D, sub $55, flags $04 (hidden) | by sub (table 02:$A7D1, 0x047E1): $55/$56 = $89 (contact, **not** shootable), $57 = $C9 (contact + shootable); box 9 = contact half W20 H28 | 28 (filled) | crusher head: sprite parts + hit target; boss slot |
| (spawned) | $A1 | 02:$A7AA (0x077BA) | parent x, parent y + 32 every frame | $DD (box $1D: half W56 H20) | 0 | the head's wide underside: contact 6, every row 0 with bit 6 set → **all shots deflect** |
| (spawned) | $6D sub $5A | — | (boss x, 128) | 0 | — | slam effect at each landing, harmless |

xvel = spawn code $5D's velocity index 7 = **3.00 px/f** (1B:$9D12+$5D → $9DAA/$9DA2).

#### Room, BG body, IRQ
- Room = stage $0E screen 4 (art bank $0E): open, floor top y 192 full width except a 32-px gap at x 112-143 whose
  row y 208 is collision $F [?: kill/pit].
- **Body = BG**: the redraw copies **screen 7** (`$23` = 7) into nametable $2800: rows y 0-63 are a repeating shaft
  pattern, rows y 192-239 the press head (tiles across x 72-191). Collision of screen 7 is not used (the room is
  screen 4).
- Every frame (02:$A781): `$FA = $C8 − y`, `$78 = $80 − x`, **split `$9B = $D7 − y`**, `$79 = $BF − $9B` (= y − 24).
  - The head (NT rows 192-239) therefore shows at screen y−8 .. y+40, centred on x.
  - The floor strip below the split starts at 215 − y. At rest (y 24) it is at 191, its normal place. At the bottom of the
    slam (y 88) it is at 127, which meets the head (y+40 = 128). **Both jaws close: the head comes down 64 px and
    the floor comes up 64 px.**
  - Collision follows: `$46` ≠ 0 on stage $0E makes every terrain probe at y ≥ 96 read y + `$79`, so the floor really
    rises by y − 24 (fixed $C6EF-$C704).
- CHR: no R0/R1 change (the stage's $B8/$B0 at stage $0E $A980/$A981, file 0x1C990). Sprites: anim pair $14/$15
  (fixed $E33B[$A0]), subs $55 (closed), $56 (opening), $57 (open).
- Palettes: fade-in target 02:$A7BD (0x047CD; 20 bytes: BG1-3, SP2-3; colours: read from the cited address).

#### Intro and AI ($A0)
| PC | does |
|---|---|
| $A61A | boss_freeze (music $0A). Then `$1E` = $80, `$23` = 7 (redraw). |
| $A631 | wait for the redraw; split_on (mode 5); `inc $46`; fade level $30; `$FA` = $B0. |
| $A64D | fade_and_fill (pointer $A7BD): 16 f fade, 112 f bar. Then spawn $A1 (sub $62, y 56, shape $DD, `$0468` = boss slot). |
| (pick) | RNG: `$E6 = $E4 + $E6 + C`, &3 → patrol length (16-bit) from 02:$A7D5/$A7D9 (0x047E5/0x047E9) = **300, 300, 200, 150 f**; yvel 2.00. |
| $A69F patrol | sub → $55 once the open anim reaches phase 2. Every 20 f face the player. `move_x_raw` at 3.00 px/f; turn at x ≥ $C8 going right or x < $39 going left (x 57..200). Hflip forced off. When the length runs out: dir = up, hold 50 f, sub $56. |
| $A719 hold | sub $56 → **$57 (open, shootable)** at anim phase 2. After 50 f: dir ^ $0C (down), 32 f. |
| $A743 slam | `vert_dispatch_raw` 2.00 px/f for 32 f: **y 24 → 88 (64 px)**. On arriving at the bottom: hold 20 f, spawn the $6D effect at (x,128), dir ^ $0C → rise 32 f back to y 24. Then the next pick and patrol. |

- One cycle: patrol 150-300 f, hold 50, down 32, hold 20, up 32.
- **Vulnerable** (shape $C9) from the $56→$57 switch in the hold until the patrol's $57→$55 switch. That covers the hold, the
  slam, the rise and the first few patrol frames. Shots tink the rest of the time, and always on $A1.

#### HP, damage
- hp 28 (the meter fill), boss slot = its own slot, 48-f window.
- Weapon row $A0: bank w $A800+$A0 (w=0 file 0x008B0; w: `0x10 + w*0x2000 + 0x8A0`).
  - **Best = Star Crash (4)**; buster 1; Gyro, Crystal, Napalm, Super Arrow, Rush Coil, Rush Jet, Beat 1.
  - Tink (0): Water Wave, Power Stone; Gravity Hold 0 (no effect).
  - Charge Kick $80 (no effect).
- Contact: $A0 6, $A1 6 (1C:$85C3+type, file 0x38653+type).
- **Weak point:** the $A0 origin, box 9 (contact half 20x28). It is at y 24 for the whole patrol and hold, and comes down to y 88
  at the slam bottom, when the floor is at 128. So it is out of reach of a standing straight shot until the slam: a
  jump (or the risen floor) reaches it.

#### Death ($84E3-style transform 1C:$87C3[$A0] = **$AC**, 0A:$A000)
- clear_field.
- A child of type **$AD** (PC 0A:$A056, sub $59) runs the end:
  - all pal-anim slots and the CHR anim stop; **BG palettes 1-3 go black** (the BG head disappears)
  - a type $30 explosion spawner at the boss
  - backdrop `$0610` strobes white/black ($A2B1, 0x142C1) every 8 f for 128 f, then 128 f wait
  - once player state 0: music stop ($F1) and SP0 restore (0A:$A276), then **player state $18** (victory → stage clear, R5s)
- The $A0 sprite itself waits 60 f, then rises at 1.50 px/f (`move_raw_d`) until it leaves the top, and deletes
  itself. The head "flies off".
- `$99`/`$46` are not reset here [?]: the split and the probe offset stay until the stage ends.

#### Porting traps
- Two moving things from one value: the head (BG layer scroll) and the floor (split line + the probe offset `$79`).
  The floor rises everywhere, not just under the head: the player rides up 64 px. The only escape from the head is
  sideways.
- The weak point is only shootable in sub $57. The underside box $A1 deflects everything.
- The progressive redraw of screen 7 must finish before the fight (`$1E`).

#### Reuse verdict
- **Layer.** `mm6_layer4.h` gives the mode-5 split: the head picture on the free CIRAM page, scrolled by
  `$FA/$78`, with the floor strip below a moving split line. This is the same layer job as `mm6_boss4w_wm4.c` /
  `mm6_boss4w_metall.c` (MM4 mode 9).
- **Rising floor.** The layer's owner probe rule (`mm6_layer4.h` "Collision") is the place for the `$79`
  floor offset. MM4's Dust Man press (`mm6_enemies4_*`, layer4 "Dust's press") is the nearest existing crusher.
- **Shell.** The fight shell is `mm6_boss4w.c`'s pattern on MM5 rules (fill +1/4 f, 48-f window, MM5 rows).

---

### 3.5 Robot Master refight hub (stage $0E, screens 2-3 and 8-$0F)

**Pads, type $AF** (03:$A41D, 0x0641D+0x10 = file 0x0642D; code $70, sub $6A, shape $06 = no contact, not shootable):
- When player state = 0 and the player overlaps the pad box (fixed $EF87, box 6):
  - `$33/$34` = 0, player sub $13, facing right, anim phase 4
  - the player snaps to the pad x and pad y | 4
  - **player state $15** (beam out), sound $F1
- The pad's (screen, x, y) is matched against the 10 records at 03:$A47B (0x0648B, 4 bytes each). `$6A` = 4 × record,
  and the pad's spawn record is deleted.
- Destinations come from 1B:$8FBB + `$6A` (0x36FCB: screen, room, x, landing y):

| record | pad (screen, x, y) | goes to |
|---|---|---|
| 0 | scr 2 (208,176) | hub, scr 3 room 1, (128,52) |
| 1 | scr 3 (32,48) | scr 8 arena: Gravity Man |
| 2 | (32,112) | scr 9: Wave Man |
| 3 | (32,176) | scr $0A: Stone Man |
| 4 | (128,112) | scr $0B: Gyro Man |
| 5 | (128,176) | scr $0C: Star Man |
| 6 | (224,48) | scr $0D: Charge Man |
| 7 | (224,112) | scr $0E: Napalm Man |
| 8 | (224,176) | scr $0F: Crystal Man |
| 9 | (128,48) | scr 4 room 2, (32,180): the Wily Press |

- Arena records 1-8 all land at **(32,180)**, room 4.
- **Player state $15** (1B:$89F3): after the beam-up anim, `$F9`/`$29`/x/landing y from that table, then fixed $D460
  loads the screen. **State $16** drops at 8 px/f to the landing y, then state 0.
- **Arenas (screens 8-$0F):**
  - On stage $0E the art bank is `$D793[screen]` (fixed $D758, table 0x3D7A3). Screens 0-7 use bank $0E, **screens
    8-$0F use the Robot Master's own stage bank 0-7**, so each arena is drawn with its boss's tiles.
  - Shape: a closed box. Ceiling and floor are solid, the floor top is y 192, there is a 16-px wall each side, and the left
    wall is open at y 176-191 [?].
  - Gyro's arena ($0B) has a row of collision-6 cells at y 48-63 [?].
- **Shells:** type $B3 at (216,0) of each arena, codes $62-$69. The intro shell 0A:$A2B3 runs with **t = xscreen & 7**
  (0A:$A311), so screen 8 = t 0 Gravity ... $0F = t 7 Crystal. Drop, pose, fill and morph are as the stage fights
  (`MM5_BOSSES.md`).
  - The "already beaten → teleport out" check is skipped for stage ≥ 8 (0A:$A2D7).
  - Gravity Man's arena uses art bank 0, so the shell's `$27 = 0` test still reverses gravity there.
  - AIs, hp 28 and weapon rows are unchanged.
- **Refight death** (`$B4`, 0A:$A129): music stop, clear, 16 pieces, sound $1D. Then **on stage $0E** (0A:$A1B1): delete the
  spawn record, become **type $B0 sub $74** (a pad) at the boss's position, `stop_y`.
- **$B0** (03:$A4A3, 0x064B3): falls with probe $23 to the floor. When landed, player state < 3 and the player touches it:
  - **`$6B |= $F2B2[screen & 7]`** (the beaten bit; fixed $F2B2 = 1 << n)
  - `$0468` (slot 0) = 10
  - **player state $17**, and the pad deletes itself
- **Player state $17** (1B:$8A5E):
  - Refills HP +1 every 4th frame with sound $26, **at most 10 units** or until full (28).
  - Beams up (sound $35, 8 px/f). Off the top, it returns to hub screen 3 room 1 at the pad it left:
    1B:$8FE3[2 × (screen & 7)] (0x36FF3) = the pad's (x, y+4).
  - Then state 0.
- **Weapon energy:** no refill on the way in or out [?: not traced].
- **`$6B` is never read.** Scanning every zero-page opcode on $6B found only 03:$A4BE (the OR above) and 17:$8608 (a
  clear at game/stage start). Consequences:
  - Beaten refight pads keep working and the arena refights again: the shell's beaten check is off for stage ≥ 8, and the
    spawn record is only deleted, not masked. [?]
  - **The exit pad (record 9) has no gate in the pad code or in state $15.** The hub arrival point (128,52) sits on the exit
    pad at (128,48), so an ungated pad would warp the player straight to the Wily Press. A gate must exist elsewhere (room
    hook, pad visibility) or the arrival does not overlap. **Not found; check at run time** [?].

**Porting traps:** pads are identified by exact (screen, x, y); each arena reloads its boss's art bank by screen; the
return pad sits where the boss died and gives at most 10 HP; the beaten mask is write-only in the ROM.

**Reuse verdict:**
- **Hub.** `src/mm6_wily4h.c` (MM4's Wily 3 hub: pads, warp, per-boss CHR at warp time, return to the pad left by)
  is the template.
- **Differences from MM4:**
  - a separate entry pad on screen 2
  - one-screen arenas drawn from the RM's own stage bank
  - a falling return pad
  - a 10-HP refill instead of MM4's energy pickup
  - no beaten-mask read in the ROM: decide the mod's rule (MM4's hub hides beaten pads; the mod's save rule keeps the mask)
- **Fights.** `src/mm6_boss5_*.c` run the eight fights as they are.

---

### 3.6 Wily Machine 5 (stage $0F, screen 7, room 5)

Stage $0F reads its screens ($A900) and spawn list from bank $0F, but its **metatiles/blocks/layouts from art bank
$0E** (`$D4C2[$0F]` = $0E; bank $0F's own $B100 attributes are empty). Room = screen 7: open, floor top y 192.

#### Entities
| type | entry (file) | at | shape | hp | contact | role |
|---|---|---|---|---|---|---|
| **$A5** | 04:$A000 (0x08010) | (152,135) code $5F, flags $04 | own hit test with box 0; player contact box $2B (half W16 H84) | 28 | 6 | core + controller; boss slot |
| $B2 | 04:$A584 (0x08594) | spawned at the core, x = $C0 − `$78` every frame | $EC (box $2C: half W40 H84) | 0 | 6 | the machine's front: row all 0, bit 6 set → **deflects every shot** |
| $A6 | 04:$A16A | core x − 12 | 0 | — | 0 | suction field, 180 f |
| $A7 | 04:$A1AA | core, y 136 | $80 | — | 5 | bouncing ball |
| $A8 | 04:$A1D9 | core x + 8, y 168 | $87 | — | 3 | homing drone |

#### Room, BG body, IRQ
- Intro: boss_freeze (music $0A), `$1E` = $80, `$55` = $80 [?], **redraw screen $0C** → split_on (mode 5, split 191).
  - **R0/R1 = $EC/$EE** (BG CHR for the machine).
  - CHR-anim program $86 (`$05D0`).
- Picture: screen $0C holds the machine at NT x 128-239, y 48-191. **`$78 = $98 − x`** keeps it on the core, so at
  x 152 the picture is unscrolled. `$FA` is never written (stays as the room left it [?]).
- Palettes: fade_and_fill target 04:$A58E (0x0859E; BG1-3, SP2-3).
- Sprites: anim pair $14/$15 for $A5/$A6-$A8 ($E33B), $12/$13 for $B2.

#### AI ($A5)
| PC | does |
|---|---|
| $A01A | after the redraw: split_on, R0/R1, CHR anim, spawn $B2 (x $C0), fade level $30 |
| $A059 | fade_and_fill (16 + 112 f) |
| $A076 idle | shape 0, then fixed **$EFF8** (does a player shot overlap box 0?). If yes: **lunge**, 78 f |
| $A08F lunge | per frame xvel 3 / 1 px alternating with the direction (04:$A5A2/$A5A4, 0x085B2): net **1 px/f left for 78 f, then 1 px/f right for 78 f** (a rumbling 78-px charge and back), then idle |
| every frame | attack timer `$0498`; at 0 pick an attack; then `$78 = $98 − x`; shape 0 → $EFF8 → shape $AB; **if a shot overlaps box 0: `$00` = $40 and JMP 1C:$809D** (the normal damage routine, treating the core as shootable) |

- **Attack pick:** `$E5 = $E4 + $E5` (with CLC), &3. Tables 04:$A5AA-$A5D1 (0x085BA, per attack: reload, sub, type, shape,
  xvel, two params, y, dx):

| r | attack | next attack |
|---|---|---|
| 0 | **$A6 suction** (sub $86, shape 0): rides at core x − 12 for 180 f. While the player is left of it and player state < 6, it sets `$39` = 1 and `$3A/$3B` = $00.CC px/f ($02.4C while player state 1, airborne [?]). A push toward the machine [?: sign of `$39` not traced] | 220 f |
| 1, 2 | **$A7 ball** (sub $81, y 136): xvel $02.E3 or $01.22 (2.89 / 1.13 px/f), gravity. On reaching y 184 it bounces with yvel $05.4B (5.29 up). Off screen: sets the core's timer to 40 and deletes | when it leaves (+40 f) |
| 3 | **$A8 drone** (sub $82, shape $87, y 168, x +8): every 20 f re-aims with fixed $ED5B (dir/sub/flags from 04:$A5D2/$A5D8/$A5DD) at speed set $10 (4.0 px/f). Leaving the screen brings it back at the core (x+8, 168), **3 passes**. Holds the core's timer at $FF while alive; 40 f after the last pass | as left |

- Projectile rows: $A7/$A8 are 0 except **Water Wave and Star Crash $80**: those weapons destroy them (1C:$80BF).
  Everything else passes (shape bit 6 clear).

#### HP, damage
- hp 28, boss slot, 48-f window (via $809D/$818D).
- Row $A5 (w=0 file 0x008B5): **best = Super Arrow (4)**; buster 1; Gyro, Crystal, Napalm, Stone, Star, Rush Coil,
  Rush Jet 1. 0: Water Wave (tink), Gravity Hold (no effect), **Beat 0**; Charge Kick $80 (no effect).
- **Weak point:** only box 0 at the core's origin (contact half 16x20; minus the shot's size for weapons) is ever tested.
  - At rest it is at (152,135). It moves to x 74 and back while lunging.
  - $B2's deflect box (x ±40 around $C0 − `$78`) starts at the core's right edge.
  - y 135 is above a standing shot from the y-192 floor [?]: jump or aim.

#### Death (1C:$87C3[$A5] = **$A9**, 04:$A23A) and the change to the capsule
1. clear_field (music stop).
2. Nine type $2F explosions, one every 8 f, at the offsets 04:$A5EC (0x085FC). After the first one the core rises at
   4.00 px/f (to y 16).
3. BG palettes 1-3 fade to black in 4 steps, one every 8 f.
4. 120-f wait. Then **same slot → type $AA**, sub $62, shape 0. `$FD`/`$FA`/`$78` = 0 and **`$2F` = 0 (bar off)**.

---

### 3.7 Wily Capsule (type $AA, same slot and screen)

- **Intro** (04:$A325, 0x08335):
  - boss_freeze: player state $19 and **music $16** (Wily fight)
  - **R0/R1 = $BC/$BE**, redraw **screen $0D** (a 64x48 picture at NT x 96-159, y 144-191)
  - `$FA` = $40, `$FD` = 2, core at (128,104)
  - fade_and_fill target 04:$A5FE (0x0860E). The bar refills from 0 to 28 (112 f) and `$56` is set again.
  - SP2/SP3 = 04:$A60A (0x0861A)
  - **shape $ED** (contact + shootable, box $2D: half W32 H36)
- **Layer:** every frame `$FA = $A8 − y`, `$78 = $80 − x`. The picture is centred on the core (x−32..x+31, y−24..y+23).
  Split line 191 (mode 5).

| PC | does |
|---|---|
| $A413 | visible 30 f. Then **hide**: flags bit 2 (no draw, no contact, no hits). BG palettes 1-3 fade out by +$10 every 4 f to level $50 (20 f) |
| $A43B | wait until no $AB orb is left |
| $A485 | relocate: `$E6 = $E4 + $E5 + C`, &7 → y = 04:$A612 (0x08622; y 56-152). `$E5 = $E4 + $E6 + C` & mask 04:$A61F[y >> 4] → x from 04:$A61A (0x0862A). Higher spots allow all 8 x (48-208); at y 136-152 only 2 or 4 x. Hidden **120 f** |
| (fade in) | stun 0. BG fades in −$10 every 4 f (16 f). Then visible: flags bit 2 cleared |
| $A3A5 | spawns two **$47 ground shots** (sub $9D, y + 24, 3.00 px/f, one left and one right; 04:$A538: fall with gravity to y 184, then slide). Visible **60 f**. Then **4 $AB orbs** at (0,−32), (−32,0), (0,+32), (+32,0) (04:$A629/$A62D). Then $A413 (30 f) |

- **$AB orbs** (04:$A4FA):
  - 4.0 px/f (speed set $10) in a 16-direction heading.
  - The heading starts at 04:$A631[side + i] and turns by one step after each leg (+1 or −1 by the capsule's facing),
    a spinning spiral.
  - Leg lengths come from 04:$A639 (0x08649); 44 legs, then the orb deletes itself.
  - Contact 6. Water Wave / Star Crash destroy them.
- **Visible (hittable) time per cycle:** about 90 f (60 + 30), plus the fade frames, which are inert.
- **HP, damage:** hp 28, boss slot, 48-f window. Row $AA (w=0 file 0x008BA):
  - **best = Beat (2)**; buster 1; Gyro, Crystal, Napalm, Super Arrow, Star, Rush Coil, Rush Jet 1
  - tink: Water Wave 0, Power Stone 0; Gravity Hold 0 (no effect); Charge Kick $80 (no effect)
  - Contact $AA 3, $AB 6, $47 6.
- **Weak point:** the whole capsule, box $2D (contact half 32x36), at one of the spots x 48-208, y 56-152.
- **Death** (1C:$87C3[$AA] = **$C0**, 0A:$A1F8):
  1. clear_field.
  2. Spawn **type $BA (Wily)** at the capsule (sub $6C, shape 0, hflip off). Wily jumps at yvel $05.A9 (5.66 up), with
     an xvel by div16 so that he lands at **x 212** after T frames (T = 0A:$A3ED[y >> 4], 0x143FD+).
  3. Sprite palettes = 0A:$A3F8 (0x14408); music stop $F1; four objects cleared and the player's xvel reset (0A:$A291).
  4. If player state < 7: **player state $1C** (ending control), then the $AD tail (0A:$A056): BG 1-3 black, backdrop
     strobe 128 f, 128 f wait.
  5. Because the type is $C0: slot-0 timer `$0468` = 120, **`$99` = 0 (split off)**, `$FD` = `$FA` = 0, delete.
  6. No victory state: the ending runs on player states $1C-$22 with $BA, $B9 and $C1 on screen $0A (R5s).
  - Quirk [?]: if the player state is ≥ 7 on the death frame, the handler returns without setting a PC. It reruns next
    frame and would spawn another $BA.

#### Porting traps (WM5 + capsule)
- **WM5's own hit test.** WM5 is never shootable through the engine's normal path. Its shape is $AB (contact only), and the core
  test is its own $EFF8 + $809D with box 0. The front $B2 deflects.
- **Lunge trigger.** A shot that overlaps the core while it is idle starts the 78-px lunge.
- **One slot, two bodies.** Two different BG pictures (screens $0C / $0D) with two CHR sets go through the same mode-5
  layer, and the bar refills for the capsule with the player frozen again.
- **Capsule visibility.** The capsule's visibility is the inert flag plus a BG palette fade (the body is BG, so hiding it =
  fading BG 1-3).
- **Orb wait.** The capsule waits for all $AB orbs to be gone before relocating.

#### Reuse verdict
- **Layer.** One `mm6_layer4.h` mode-5 layer serves Wily Press, WM5 and the capsule (the same split as MM4's WM4 /
  Metall Daddy in `mm6_boss4w_wm4.c` / `mm6_boss4w_metall.c`).
- **Phase change.** The WM5 → capsule change in one slot with a bar refill is the pattern of `mm6_boss3w_gamma.c` and
  `mm6_boss4w_wm4.c`.
- **Capsule.** The capsule's random spots, visible = hittable, and its "wait for the orbs" rule are
  `mm6_boss4w_capsule.c` (MM4's capsule) with a BG body instead of sprites.
- **Ground shots.** $47 slides like the MM5 enemy shots (`mm6_enemies5_shots.h`) [?].
- **Ending.** The ending actors are cutscene work (R5s).

---

---

## 4. Proto Man, mid-bosses and other entities of these stages

### 4.1 Proto Man
- **Dark 4 (stage $0B, screen 3), the only fight-related appearance** (§2.4 A):
  - the **fake** is Dark Man 4 in disguise: type $A2 (03:$A000), Proto Man's sprites (anim pair $12/$13, CHR $2B,
    subs $9E-$A6), **fake whistle $2F** (03:$A055); his shot $A3 sets Mega Man's hp to 1
  - the **real** Proto Man is type $A4 (03:$A2DF): **real whistle $30** (03:$A126, before he appears), drops onto the
    left ledge, shoots the fake (revealing Dark Man 4), leaves an item ($6D sub $63 [?: an energy item]) that refills
    Mega Man to his pre-scene hp (player state $13), and beams out
  - no fight, no dialogue box in this scene [?: R5s for any text]
- **Types $A2/$A3/$A4/$B5** appear in no spawn list except $A2 (stage $0B idx 1). Their creators: $A3 by $A2 and $A4, $A4 by $A2,
  $B5 only as a sprite-bank stand-in during the reveal.
- **The ending:** the real whistle $30 is also queued at 0D:$A245 inside type $BA's ending sequence (Wily's escape after the
  capsule): Proto Man's ending appearance belongs to R5s.
- No other `$2F`/`$30` call site exists in the ROM (all `LDA #$2F/#$30` + `JSR/JMP $EC5D/$EC5B` were scanned).

### 4.2 Mid-bosses and big enemies in the castle stages
There are **no castle-only mid-bosses**. The heavier castle enemies are Robot Master stage enemies already ported:
- Power Muscler **$20** (hp 13; stages $0A, $0D) — `mm6_enemies5_gravity.c` (`muscler`).
- Crawling cannon **$9C** (hp 5; stages $08, $0F) — `mm6_enemies5_star.c` (`crawl_cannon`), `mm6_enemies5_wave.c`.
- Walker dispenser **$5D** (hp 6; stages $0C, $0D) — `mm6_enemies5_gyro.c` (`dispenser`).
- Big Pets' mini robots ($7B) and the Wily 2 lifts ($7D) are boss parts (§3.1/§3.2).

---

## 5. Porting notes

### 5.1 An MM5 fortress base (what to write once)
The MM4 base `src/mm6_boss4w.c/.h` is the model (MM5 is MM4's engine). An MM5 sibling (say `mm6_boss5w.c`) changes only
the MM5 rules:
- **Bar fill:** +1 every **4th** frame (sound $26), **112 f** (MM4: every 8th, 224 f). The Dark Men 1-3 use MM6's intro
  object as the eight `mm6_boss5_*.c` fights do; the BG bosses keep their own freeze → redraw → 16-f fade → fill.
- **Damage:** MM5 rows via `mm6_weapons_mm5_damage` / `wpn5_tbl` with the shape-bit-6 gate (§1.5), the 48-f window
  (stun $30), the full-charge pierce rule (hp < 4), Water Wave / Star Crash deleting projectiles.
- **Themed picks:** a `b5w_themed` reading a new `k_mm5x` block in `mm6_weak.c` (§6.1), with the `b4w_shot_dmg` clamp
  (above the buster entry, below the best MM5 entry).
- **Deaths:** $B4 (RM style, the Dark Men), $AD (BG blackout + strobe), $AC, $A9 → capsule, $C0 → ending (§1.2).
- **Hit flash:** BG-palette whiteout for the five BG bosses (fixed $E208), the hit-flash record for the Dark Men.
- **RNG:** `en_rng4` / `en_rng4_mix` with each site's operands, store target and carry.

### 5.2 BG-drawn and multi-part bosses
| boss | body | split / mode | moving solids / NT writes | parts |
|---|---|---|---|---|
| Dark Man 1-3 | sprites | none | — | Dark Man 2: 2 barrier pieces |
| Dark Man 4 | sprites | none | — | 2 barrier pieces; the scene's 3 actors |
| Big Pets [?] | BG (screen $1D, R1 = $E8) | mode 7: two X bands at lines ~128 / ~160 | 2 blocks = solid-platform entities moving with their band | eye, 2 blocks, deflector $71 |
| Circring Q9 [?] | BG (screen $19, R0 = $EA) | mode 5, line 191 (= MM4 mode 9) | — | eye, armour $B1 ×2, lifts $7D ×2 |
| Wily Press [?] | BG (screen 7) | mode 5 with a **moving split line** ($D7 − y) | floor collision raised by `$79` | head, underside $A1 |
| Wily Machine 5 | BG (screen $0C, R0/R1 $EC/$EE) | mode 5, line 191 | — | core, front $B2 |
| Wily Capsule | BG (screen $0D, R0/R1 $BC/$BE) | mode 5, line 191 | BG palette fade = hiding | capsule, orbs $AB |

**What is already in the mod:**
- **Splits.** `mm6_layer4.h` carries MM4's mode-9 layer (`mm6_boss4w_metall.c`, `mm6_boss4w_wm4.c`) and is already
  included by `mm6_enemies5_napalm.c`: MM5's mode 5 is the same layer. Mode 7 (Big Pets) is two X bands, a subset of
  `mm6_boss4w_square.c`'s three.
- **CIRAM.** Every BG body here is one screen (256 px), so each fits the one free CIRAM page; Wily 4 swaps the picture
  between WM5 and the capsule.
- **Player freeze** (Dark Man 3's paralysis): the quake-stun hook of `mm6_boss4_bright.c` / `mm6_boss4w_metall.c`.
- **Hub:** `mm6_wily4h.c` (MM4's Wily 3 hub). **Scene:** `mm6_scene4.c` (Cossack 4 rescue with Proto Man).
- **Refights:** `mm6_boss5_*.c` unchanged.

### 5.3 Hardest to port (in order)
1. **Wily Press [?]:** a BG head on a split whose line moves, plus a floor whose drawing and collision rise 64 px.
2. **Big Pets [?]:** two BG bands that are also moving solid platforms pushed by shots, eye gated by the band positions.
3. **Wily Machine 5 → Capsule:** two BG pictures with two CHR sets on one layer, its own core hit test, the lunge, the
   second fill with music $16, the capsule's palette-fade hiding, the ending hand-off.
4. **Dark 4 scene:** scripted player states, the hp-to-1 shot and the exact refill, the reveal flicker across two anim banks.
5. **Circring Q9 [?]:** BG figure-8 on the mode-5 layer; data-driven path.

Easy: Dark Men 1-3 (Robot-Master-like sprites with the standard shell), Dark Man 4's fight, the refights.

### 5.4 Other traps
- **Barrier pieces** (Dark Man 2/4) deflect only the buster and Rush: every MM5 weapon passes through them. Decide whether
  the mod's other games' weapons behave as MM5 weapons (pass) or as the buster (deflect).
- **Gravity Hold** does nothing to every castle boss except Circring Q9 (1); with it selected Big Pets' blocks ignore shots.
- **Water Wave** tinks (0, consumed) on Big Pets, Circring Q9, the Wily Press, WM5 and the capsule; it and Star Crash
  destroy most boss projectiles.
- **Beat** is the best weapon on all four Dark Men (3) and the capsule (2), and does 0 to WM5.
- **Music:** $08 / $09 castle stages, $0A bosses, $16 the capsule, $11 victory, $F0/$F1 stops.

### 5.5 Not traced
- what the BG bodies look like (no CHR was rendered); the community names rest on behaviour and lsmmega's IRQ labels
- Dark Man 3's apex height in pixels; Dark Man 4's RNG carry-in; what $6D sub $63 is
- the hub exit-pad gate, the write-only beaten mask `$6B`, weapon energy in the hub (§3.5)
- WM5's suction direction (`$39`), the capsule's death quirk at player state ≥ 7 (§3.6/3.7)
- whether `$99`/`$46`/`$FD` are reset after the Wily Press / Big Pets / Circring Q9 deaths (the stage clear may do it)

---

## 6. Damage rows and weaknesses

**Reading a value at run time:** type t, weapon w: headerless `w*0x2000 + 0x800 + t` (Beat: bank $0C), as `wpn5_tbl`;
file offset = that + $10. Contact: `0x385C3 + t` headerless (`0x385D3 + t` file).

| boss / part | type | w=0 file | best MM5 (evidence) | buster | notes |
|---|---|---|---|---|---|
| Dark Man 1 | $96 | 0x8A6 | Water Wave 3, Beat 3 | 1 | Gravity 0 |
| Dark Man 2 | $91 | 0x8A1 | Beat 3 (Crystal, Napalm, Super Arrow 2) | 1 | Gravity 0, Charge $80; pieces $92 (0x8A2) deflect the buster only |
| Dark Man 3 | $93 | 0x8A3 | Beat 3 (Gyro, Super Arrow 2) | 1 | Gravity 0; bubble $95 (0x8A5) Water/Star destroy |
| Dark Man 4 | $98 | 0x8A8 | Beat 3 (Power Stone, Star Crash 2) | 1 | Gravity 0; pieces $99 (0x8A9) deflect the buster only |
| Big Pets [?] eye | $4F | 0x85F | Crystal Eye 4 | 1 | Water 0 (tink), Gravity 0, Charge $80; blocks $7A / deflector $71 all 0 |
| Circring Q9 [?] core | $7C | 0x88C | Gyro Attack 4 | 1 | Water 0, Charge $80, Gravity 1; armour $B1 all 0 |
| Wily Press [?] head | $A0 | 0x8B0 | Star Crash 4 | 1 | Water 0, Stone 0, Gravity 0, Charge $80; underside $A1 all 0 |
| Wily Machine 5 core | $A5 | 0x8B5 | Super Arrow 4 | 1 | Water 0, Gravity 0, **Beat 0**, Charge $80; front $B2 all 0 |
| Wily Capsule | $AA | 0x8BA | Beat 2 | 1 | Water 0, Stone 0, Gravity 0, Charge $80 |
| RM refights | as `MM5_BOSSES.md` | | | | unchanged |

**Contact:** Dark Men 5; Dark Man 2 pieces 5, Dark Man 4 pieces 6; shots $94/$97 4, $9A 6, bubble $95 0; Big Pets eye 10,
blocks 5, deflector 5, mini robots 2; Circring Q9 5 (all parts); Wily Press 6 (both); WM5 6, front 6; capsule 3, orbs 6.

### 6.1 Proposed chart rows ("MM5 Endgame", the MM4 Endgame rule; for the user's approval)
**The rule** (`WEAKNESS_CHART.md` "MM4 Endgame"):
- **Bold** = the boss's best MM5 weapon(s) in MM5's own rows (read at run time). Every MM5 weapon keeps MM5's damage,
  tinks included.
- The other five are themed picks, kept above the target's buster entry and below its best MM5 entry.
  - Dark Men: buster 1, best 3 (Beat) → **2**.
  - Capsule: buster 1, best 2 → no room, so it **equals 2** (the MM4 rule for best 2 / buster 1).
  - The other four: best 4 → **3**.
- No Time Stopper / Flash Stopper picks. Super Arm is not picked: no room here has liftable blocks.
- Every pick must reach the weak point (the "reach" column). The MM5 column holds the first bold weapon by mod id (33-42);
  Beat (42) and Super Arrow (41) are MM5 weapons whose rows are read like the others.

Weapon k (`mm6_weak.c`): MM1 43 Cutter, 44 Arm, 45 Ice, 46 Bomb, 47 Fire, 48 Thunder; MM2 1-8; MM3 9-16; MM4 23-30;
MM5 33-42; MM6 weapon ids 5-C.

| Boss | MM1 | MM2 | MM3 | MM4 | MM5 | MM6 | themed dmg | reach / theme |
|---|---|---|---|---|---|---|---|---|
| Dark Man 1 (slow walker, weak to water) | Ice Slasher | Bubble Lead | Gemini Laser | Rain Flush | **Water Wave / Beat** | Blizzard Attack | 2 | water and ice for Water Wave (Heat Man's set; Gemini for MM3, which has no water weapon). It walks the floor at standing height: everything reaches, Bubble Lead along the floor, Rain Flush screen-wide |
| Dark Man 2 (shielded walker, weak to Crystal/Napalm) | Hyper Bomb | Metal Blade | Magnet Missile | Dive Missile | **Beat** (Crystal, Napalm, Arrow 2) | Silver Tomahawk | 2 | explosives and homing/arcing shots that come over the crossing pieces. All reach (in MM5 only the buster bounces off the pieces; see 5.4) |
| Dark Man 3 (jumper that hangs in the air, weak to Gyro) | Rolling Cutter | Air Shooter | Shadow Blade | Ring Boomerang | **Beat** (Gyro, Arrow 2) | Wind Storm | 2 | cutters and wind (Crystal Man's set, Wind for Gyro). Air Shooter and Shadow Blade's diagonals reach the apex; Ring Boomerang and Wind Storm on the floor phases (it walks or stands about two thirds of the time) |
| Dark Man 4 (barrier fighter, weak to Stone/Star) | Hyper Bomb | Crash Bomber | Hard Knuckle | Dust Crusher | **Beat** (Stone, Star 2) | Knight Crusher | 2 | heavy crushers for a barrier (Charge Man's set without Super Arm / Time Stopper). Standing height; the pieces leave during its jumps |
| Big Pets [?] (eye at (212,82), open only while a block is out) | Thunder Beam | Metal Blade | Gemini Laser | Pharaoh Shot | **Crystal Eye** | Centaur Flash | 3 | energy and rebounds vs the crystal weakness. The eye (y 64-100, right edge) is above a jump from the floor: Thunder's up beam, 8-way Metal Blade, Gemini's rebounds and Centaur's screen flash reach it; **Pharaoh Shot only from the upper block** (fired diagonally up) [flag]. Centaur Flash must respect the eye state |
| Circring Q9 [?] (flying ring, core y 68-108, 144 in the dive) | Rolling Cutter | Air Shooter | Magnet Missile | Ring Boomerang | **Gyro Attack** | Silver Tomahawk | 3 | anti-air cutters and wind for a flyer weak to Gyro. Air Shooter rises, Magnet homes, Cutter/Tomahawk arc; **Ring Boomerang only in the dive (y 144) or from a lift** [flag] |
| Wily Press [?] (crusher, head y 24, 88 at the bottom) | Thunder Beam | Metal Blade | Hard Knuckle | Pharaoh Shot | **Star Crash** | Silver Tomahawk | 3 | upward shots to crack a press: Thunder's up beam, Metal Blade straight up, Hard Knuckle steered up, Pharaoh diagonal up, Tomahawk's arc. All reach during the open window (hold → rise) |
| Wily Machine 5 (core (152,135), front deflects) | Rolling Cutter | Metal Blade | Needle Cannon | Dive Missile | **Super Arrow** | Yamato Spear | 3 | arrows and spears for Super Arrow. The core is above a standing shot: **Needle Cannon and Yamato Spear need a jump** [flag]; Cutter arcs, Metal Blade aims, Dive Missile homes. A hit starts the lunge |
| Wily Capsule (teleports, x 48-208, y 56-152) | Thunder Beam | Metal Blade | Magnet Missile | Dive Missile | **Beat** | Centaur Flash | 2 (no room: buster 1, best 2) | homing like Beat: Magnet / Dive home on any spot, Thunder covers up/down, Metal Blade 8-way, Centaur screen-wide |

**Notes:**
- **Two Wily 4 rows** (WM5 and the capsule), as MM4's two Wily Machine 4 rows: the two targets have different bests.
- **Refights** keep their Robot Master rows (`WEAKNESS_CHART.md` "MM5 Robot Masters").
- **Dark Men:** the themed damage (2) equals the Dark Men's second-best MM5 weapons; Beat stays the best (3).
- **Proposed `mm6_weak.c` block** (`k_mm5x`, 9 rows, MM5 column = first bold weapon):
  - Dark Man 1 `{45,4,11,24,34,0x7},2`
  - Dark Man 2 `{46,7,10,29,42,0xB},2`
  - Dark Man 3 `{43,2,16,27,42,0x6},2`
  - Dark Man 4 `{46,8,12,28,42,0xA},2`
  - Big Pets `{48,7,11,26,40,0xC},3`
  - Circring Q9 `{43,2,10,27,36,0xB},3`
  - Wily Press `{48,7,12,26,37,0xB},3`
  - Wily Machine 5 `{43,7,9,29,41,0x5},3`
  - Wily Capsule `{48,7,10,29,42,0xC},2`
- **Flags for the boss workers:** Pharaoh Shot on Big Pets (needs the upper block), Ring Boomerang on Circring Q9 (dive or
  lift only), Needle Cannon / Yamato Spear on WM5 (jump). Swap a pick if play shows it cannot reach, and report it.
