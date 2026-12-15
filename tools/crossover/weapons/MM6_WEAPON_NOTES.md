# MM6 weapons, weapon menu, firing: internals for a page of MM2 weapons

Sources: `mm6-rl` (addresses from its `; $BBAAAA` comments; all code below is `bank38_3F.asm`
unless noted), lsmmega `constants/objects.asm` (type names), the USA ROM (table dumps), and headless
runs of `build/MegaManNESRemix` (section 9). Conventions as in `../enemies/MM6_OBJECT_NOTES.md` and
`../bosses/MM6_BOSS_NOTES.md`: `BB:AAAA`, **PRG offset = bank*$2000 + (addr & $1FFF)**, slot arrays
`$03A0+slot`. "Verified" = seen in RAM / screenshots; the rest is from reading code.

**Summary.** `$0699` is NOT the weapon id: it is the menu position 0-9 (0 buster, 1 Yamato, 2 Wind,
3 Blizzard, 4 Flame, 5 Plant, 6 Knight, 7 Tomahawk, 8 Centaur, 9 Beat). Weapon id (shot byte high
nibble) = `$0699`+4 for 1-8. Energy = `$0688+$0699` (`$80` = not owned). Ownership is derived at each
stage start from the defeat bits `$0692-$0695`. Every frame the player AI calls the fire dispatch
**38:856A** (`JMP (8556/8560 [$0699])`), so **any `$0699` outside 0-9 jumps to garbage at once**
(verified: poking `$0699`=$28 breaks the frame). Everything else indexed by `$0699` is listed in 7.

## 1. RAM

| RAM | meaning |
|---|---|
| `$0699` | selected menu position 0-9 (table above). 0 also while a Rush form is used. Reset to 0 at every stage (re)start (3E:CE32) and whenever the menu's form or tank row gets the cursor |
| `$0688+i` | energy of position i, 0..$1B (27 = full; MM2's 28 units), `$80` = not owned, negative = empty. `$0688` (buster) is forced to $1B at each menu open (38:92D5). `$0691` = Beat |
| `$0692-$0695` | defeat / item bits, 3 per byte (table below). The only weapon state in the password |
| `$0696` | Energy Balancer (nonzero = owned; set by Proto Man 30:9F8F) |
| `$0697` | (stage scroll, not weapons) |
| `$9B` | Mega Man form: 0 normal, 1 Jet, 2 Power. Selecting any weapon sets it to 0 |
| `$9C` / `$A5` | Jet fuel / Power (and buster) charge meter, shown in the weapon-bar place when `$0699`=0 and `$9B`!=0 |
| `$9E` | buster charge counter (`$06AB` threshold: 9614[`$9B`] = $5A/$3C/$3C; stage start $5A) |
| `$AE` | **palette set id of Mega Man** (sprite palette 0); reloaded with `LDA $AE / JSR C9EF` after hurt (38:84B0), after a charged shot (38:8684), on teleport (38:9159), 39:91AA, 39:9AD5 |
| `$06A1` | E-tanks (+1 at 3B:93DE); `$A9` lives |
| `$06A2` / `$06A3` / `$06A4` | menu column 0/1, row 0-4, section (0 forms, 1 weapons, 2 tanks); the section is where the cursor starts at the next open. All reset at stage (re)start |
| `$0624-$0626` | menu scratch: form available (0 / $FF) for normal/Jet/Power (only while the menu runs) |

Defeat bits (3F:F4E7 writes them; 3B:BA79/BA85/BA91 = PRG 0x77A79/0x77A85/0x77A91 turn them into energy):

| byte | bit0 (main boss room) | bit1 | bit2 (alternate room, also gives a BEAT letter) |
|---|---|---|---|
| `$0692` | Blizzard (stage 0) -> pos 3 | Tomahawk (5) -> pos 7 | Tomahawk alt -> pos 7 |
| `$0693` | Wind (1) -> 2 | Yamato (4) -> 1 | Yamato alt -> 1 |
| `$0694` | Flame (3) -> 4, **Power adaptor** | Centaur (7) -> 8 | Centaur alt -> 8 |
| `$0695` | Plant (2) -> 5, **Jet adaptor** | Knight (6) -> 6 | Knight alt -> 6 |

All four bit2 set -> Beat (`$0691`=$1B). The menu shows JET if `$0695` bit0, POW if `$0694` bit0.

**Lifecycle.**
- New game (3E:CD2E): `$0688-$0691` = $80, `$06A1`=0, `$A9`=2.
- Stage entry (3E:CE58, from stage select and after game over; calls `CB28 $47` = **3B:BA3F**): every
  owned weapon is refilled to $1B (BA5D `STA $0688,x`), Beat if all letters. Stage (re)start incl.
  death restart (3E:CDC3 -> CE29): `$AE`=$09 + palette $09, `$0699`=`$0642`=`$06A2-$06A4`=`$0682`=0,
  `$06AB`=$5A. **Death does not refill weapons** (`$F0`=2 -> CD4C skips CE58).
- Password: decode 3F:F3CC (6x6 dots `$0300-$0323`; the 4 corner dots pick variant 0-3 via F56F;
  tables at F58F/F61F + F57F[v] give, per dot, the byte `$0692+x` and its value; `$0696` = F583[v]).
  Encode 3F:F473 (variant = (`$F3`&2) | `$0696`). Only `$0692-$0695` and the balancer are saved; no
  energies, E-tanks or lives. MM2 ownership cannot go in it without extending the grid.
- Weapon capsules (3B:949C/94F6): refill `$0688+$0699` (+1 per 4 frames, sound $31) when
  `$0699`!=0; with `$0699`=0 and the balancer, the owned weapon (index 9..1) with the lowest energy.
  **This uses `$0688,y` with y=`$0699` unbounded** (see 7: a free-RAM energy array works natively).

## 2. Pause / weapon menu (38:924D-9A84)

**Open**: 38:924D (`JSR` from the player frame 38:8E95) when `$42`&$10 (Start): sound $34, DEBD,
fade out, freeze all objects (`$03B7` bit1), push `$06A0 $F4 $FB $0672 $069C $069D $F1 $FA $F8`, scroll
0, **delete slots 1-7** (9624: all player shots/helpers), DEA3, rendering off (C9BF), palette set
**$21**, `CB28 $00` lists **$10** (nametable $2000) and **$11** (`$F1`=4: $2400), gfxsets **$88** (BG
$0000-$0FFF, 256 tiles, bank $11 $9000) and **$1E** (46 sprite tiles at $1000), 9A09 life bar, 9A85
counters, `$0688`=$1B, then **3899E7 for y = 9..0** (owned weapons: list `$37+y` = icon + name +
empty bar, then the bar), `$0696` -> list $46 (balancer icon), BEAT letter plates (sprites, slots
4-1 type $50, only if Beat is not owned), form availability (`$0624-6`, lists $89 JET / $8A POW),
slot 7 = type 1 anim $9C, `$04` = form at open, E1DD, fade in (CA89), **38:9366** `JMP (9376/9379
[$06A4])` -> 9386 forms / 9439 weapons / 94FC tanks.

**Screen** (nametable $2000, `$FB`=0 vertical mirroring -> CIRAM 0x000; verified dump):
- rows 3-6: NOR/JET/POW labels + forms (BG tiles $40-$65); LIFE label row 5 cols 22-25, life bar
  row 6 cols 21-27 (`$20D5`).
- **Weapons, rows 10-19**: position i in column c (0 left, 1 right) and row r (0-4): icon 2x2 at
  cols 4-5 / 18-19, rows 10+2r..11+2r; name at row 10+2r, cols 7.. / 21.. (up to 8 chars); energy bar
  row 11+2r, **cols 7-13 / 21-27** (9A71 lo / 9A7B hi = PRG 0x71A71/0x71A7B: $2167 $21A7 $21E7 $2227
  $2267 / $2175 $21B5 $21F5 $2235 $2275).
  Layout: left M.BUSTER, Y.SPEAR, W.STORM, B.ATTACK, F.BLAST; right PLANT.B, KNIGHT.C, SILVER.T,
  C.FLASH, BEAT.
- rows 22-26 bottom boxes: E-tank icon ($4E/$4F/$5E/$5F) + count `$2327/$2328` (= `$06A1`+1), balancer
  icon E8 E9/F8 F9 at `$230F`, Mega Man head + lives `$233A/$233B` (`$A9`+1).
- Menu font (BG): `'0'-'9'` = $01-$0A, `A-Z` = $20-$39, `.` = $46, space $00. Bar tiles: $0F full (4
  units), $0C+(e&3) partial, $0B empty; 9A2A builds `07 hi lo` + 7 tiles into the VRAM queue `$0780`
  (negative energy -> 7 x $0B). Icons: buster 70 71/72 73, Yamato 6E 6F/7E 7F, Wind 6C 6D/7C 7D,
  Blizzard 48 49/58 59, Flame 4C 4D/5C 5D, Plant 68 69/78 79, Knight 66 67/76 77, Tomahawk 6A 6B/7A
  7B, Centaur 4A 4B/5A 5B, Beat 74 75/E6 E7.
- **Free BG tiles in the menu CHR**: with everything owned the screen uses only $00-$7F (minus
  some), E6-E9, F8-F9; **$80-$E5 never appear** (gfx $88 reloads all BG CHR at every open, the stage
  BG is reloaded at close), so page-2 icons can be `cyc_mod_chr_poke`d to e.g. $80-$9F while it is open.
- Palettes (set $21): BG0 `0F 20 10 00` (text, icons, bars), BG1 `0F 20 37 2C`, **BG2 `0F 38 2C 11`
  = highlight (yellow)**, BG3 `0F 20 23 13`; SPR0 `0F 0F 2C 11`.
- Lists (`CB28 $00` = 3C:8631, pointers 3C:8787+n lo / 3C:882F+n hi = PRG 0x78787/0x7882F; < $A000
  bank $3C, else $3D): $20+i = **highlight position i** = attribute writes (pos 0 `$23D1-3`=AF; 1
  `$23D9-B`=0A; 2 `$23D9-B`=A0; 3 `$23E1-3`=0A; 4 `$23E1-3`=A0; 5 `$23D4-6`=AF+`$23D7`=EF; 6
  `$23DC-E`=0A+`$23DF`=CE; 7 A0/EC; 8 `$23E4-6`=0A+`$23E7`=CE; 9 A0/EC), **$2A = un-highlight all**
  (`$23D0`=FF, D1-D6 0F, D7 CF, D8 FF, D9-DE 00, DF CC, E0 FF, E1-E6 00, E7 CC), $2B/$2C E-tank blink
  (`$23F1` FE/FC), $38-$40 weapon 1-9 icon/name/empty bar (3C:97E8.. 989B), $46 balancer, $89/$8A.
  The icon shares its 16x16 attribute block with the name, so icons are drawn for BG0 and BG2.
- Sprites: none for the weapon cursor (highlight = attributes). Slot 6 = form cursor (type 1, anim
  $9F+`$9B`, x 96CD[`$9B`] = $2C/$54/$7C, y $2B) only in the forms row; slot 7 anim $9C; BEAT plates.

**Navigation.** Buttons `$42` (new) / `$40` (held): bit0 R, 1 L, 2 D, 3 U, 4 Start, 5 Select, 6 B,
7 A; masks FF58.. (`FF59`=$40 B, `FF5C`=$08 Up, `FF5D`=$04 Down). B and **Select are ignored in all
three sections** (verified: Select changes nothing).
- Forms 9386 (`$0699`=0, `$06A4`=0; frame loop **9391**): Down -> weapons row 0; Up -> tanks; L/R
  -> `$9B` +-1 wrapped by F222 to owned forms (refused with sound $38 when `$94`==3); A/Start: same
  form as at open -> close; normal -> close; Jet/Power -> transformation scene (977A/9866/98FF/997B)
  then close.
- **Weapons 9439/9441** (`$06A4`=1): **`$0699` = 94F8[`$06A2`] + `$06A3`** (94F8 = {0,5}); if
  `$0688,y` == $80 the entry is skipped by re-applying the same move (horizontal moves become Up);
  else list $2A + list $20+`$0699`, then wait loop **38:9465** (`JSR C62B` / 9468 `LDA $42`). A/Start
  (9477): 9617 (charge reset), `$9B`=0, `$06A4`=0 if position 0, -> 958A (sound $33) -> close.
  Up/Down: row = (row + F22A)&7 through **94F0** = `00 01 02 03 04 06 00 05` (6 = below row 4 -> tanks
  section, 5 = above row 0 -> forms); L/R toggle `$06A2`. Sound $32 per move. Verified: poking
  `$068A`=$80 while the menu is open makes Down skip W.STORM (ownership is read live).
- Tanks 94FC (`$0699`=0, `$06A4`=2; loop 950F): A uses an E-tank (refill hp 1 per 4 frames, sound
  $31, 953D); Up -> weapons row 4 (only in normal form), Down -> forms.

**Close 958A/958E** (A/Start anywhere): sound $33, fade, clear, slots 1-7 deleted, scroll/IRQ
state popped, objects unfrozen, `$0682` list, **`$06AB`=9614[`$9B`], gfxset 96C7[`$9B`]** (00/02/03 =
Mega Man sprites $1000-$17FF per form), **palette 96CA[`$9B`]** (09/0A/0A) -> `$AE`; then **95E2:
if `$0699`: 9617, gfxset F708[`$0699`], palette 962F[`$0699`] -> `$AE`**; **95F8** `$03A1`=0, pop
`$06A0`, E0FD player anim, E1DD, **CF4A HUD**, fade in, JMP DF11.

## 3. Firing

**Dispatch 38:856A** (`LDY $0699 / JMP (8556,y lo / 8560,y hi)`, PRG 0x70556/0x70560, 10 entries),
called **every frame** from the player states (38:8084, 8284, 83B9, 83F4, 86D2 when `$9E`>=0); each
routine tests `$42`&$40 (B) itself:

| `$0699` | routine | behaviour |
|---|---|---|
| 0 | 862C | buster: charge (`$9E`, `$06AB`, $24 = half), shot type 854A[`$9B`*4 + level]: normal 09/0A/0B, Power 0C/0E/0F; free slot 3..1 (E510) |
| 1, 2, 4 | 8582 | X=3: type `$80+$0699` in a free slot **3..1** (E512) |
| 6, 7 | 857E/857A | X=2: free slot **2..1** (at most 2 shots) |
| 3, 5, 8 | 85D9 | only if slots 1-4 are all empty: type `$80+$0699` in **slot 1** |
| 9 | 85AE | Beat: type $0D in slot 4 (sound $2E) if slot 4 empty and `$0691`>=0, else a buster shot |

Common: **8605** can-shoot check (`$96` = E12C[`$9B`*8 + `$94`], negative = not in this state),
`$05B1,x` = held buttons (aim), **8615** shot `$03CE` = player direction, `$97`=$10 / `$98`=$18
shooting-pose timers, `$9E`=0, then **E55D** player frameset `$96` (shooting pose).
E55D only reads tables of sprite bank `$0458`(+1): frameset lo/hi at `$8600+y`/`$8700+y`, sets
`$053E/$0527`, `$04F9` = first byte&$7F, `$0555`=1 if that is smaller than before (all RAM, C can do it).

**Shot objects** (types 81-88 -> AI 38:9AC1.., sprite bank 85C9[8] = $22; 3A:82C9/83C9/84C9 tables):
header (6 bytes before the AI, read by EBD1) = anim, palette set (0 = none), -, hitbox, hp, `$0583`.

| type | weapon | AI | `$0583` | cost (9E8E arg) | notes |
|---|---|---|---|---|---|
| 09/0A/0B | buster / half / full | 8C9D/8CBC/8CD0 | $11/$11/$13 | - | |
| 0C/0E/0F | Power punch levels | 8D28/8D13/8CFE | $12/$13/$14 | - | $14 = punch (special in many AIs) |
| 81 | Yamato spear | 9AC1 | $52 | 1 | straight mover loop **9AF7**: `$05C8` x px, `$05DF`/`$05F6` y, E4D1, 8FDF, loop |
| 82 | Wind storm | 9B22 | $62 | 1 | $62 = lifts weak enemies (9043, EB87) |
| 83 | Blizzard | 9B8D | - | 3 | spawns 4 x $8E ($72) in slots 1-4 |
| 84 | Flame blast | 9C28 | $84 | 1 | pillar on the ground |
| 85 | Plant barrier | 9D08 | - | 4 | 4 x $8D ($94, orbit, slots 1-4) |
| 86 | Knight crusher | 9DB1 | $A3 | 1 | |
| 87 | Silver tomahawk | 9E26 | $B3 | 1 | |
| 88 | Centaur flash | 9E52 | - | 4 | writes `$C4` into the inbox of every object in slots 8-$15 with class 1, 3 or F |
| 0D | Beat | 9EB8 | $DF | target hp+1 per hit (9097) | |

Energy: **38:9E8E** (A = -cost): if `$0688+$0699` >= 0: add, result >= $1C -> $FF; else the shot
deletes itself (unless `$0583`=$DF). So a shot is allowed at energy 0 (then $FF = empty).
Position: **38:8C43** (sound $23, flip bits from the player, `$05C8` = 8C3D[player `$03CE`] = +4/-4,
E8CC offset pair 4 from slot 0). Shots call **38:8FDF** each frame: hit test vs slots $15..$08
(ECC4), per target class 8FBF/8FCF: 0 -> inbox = shot byte; 1/9/A/B/E/F -> inbox = shot byte, shot
deleted unless dmg > hp+1 (pierce), special cases `$DF` (Beat), `$94` (Plant: deletes target, kills
the barrier), `$62` (Wind); 2/6/8 deflect (shot loses `$0583`, bounces, sound $27); 3 shield (front
deflects; `$5x` Yamato and $14 punch pass); 5/7/D intangible; 4/C special. No hit: E485 offscreen
check, yield (E468) or delete (E456).

**Damage on the target** (inbox `$056C` = weapon id<<4 | damage):
- E9D3 / EA1C (normal enemies): any nonzero inbox: EB72 reaction (jump table 3F:EBB1/EBC1, 16
  entries, all RTS except id 6 Wind -> EB87), hp -= low nibble.
- EAB3 (boss-like enemies, A = table 0-2): tables **3F:EB42 / EB52 / EB62** (16 bytes each, by id;
  0 immune, $80 kill; table 0 ignores id 1):
  `EB42 = 00 00 00 00 00 00 00 80 00 00 00 00 00 00 00 00`
  `EB52 = 00 00 00 00 00 02 02 01 80 03 03 04 04 03 00 00`
  `EB62 = 00 00 00 00 00 02 02 80 01 03 03 03 04 03 00 00` (ids E/F = 0 = immune).
- Robot Masters 31:997D: 31:9A45 + 16*boss, by id; **ids 0-4 and D-F are $FF = 15 damage** (id 1
  uses its own nibble).
- Fortress bosses 3F:EF60 (`$51`>=8): **3F:EFE0[id*8 + `$51`-8]**; the table is 14 rows: ids E/F
  read past it (`00 F0 10 00 FF 00 84 84` / `84 84 81 80 82 83 20 28`) = random damage.
- Individual AIs test exact bytes: $13, $14 (punch, ~20 places), $20/$30/$40 (contact codes),
  `AND #$F0` = $70 (29:995A), $C0/$D0 (3B:8281), $10.

**Ids in use**: 1 buster/Power, 5-C weapons, D Beat ($DF). High nibbles 2/3/4 are the contact codes.
**Free ids: E and F** (0 is "no hit"). Each needs 31:9A45 (+$E/$F, 8 bosses: PRG 0x63A53.. step 16)
and EFE0 rows $70-$7F overridden; EB42-EB62/EBB1 already cover them.

**HUD** 3E:CF4A (every frame from 3E:D1D4, and from blocking loops): sprites from `$8C`; boss bar
(`$03ED`, x $28, pal 3) if `$0642`; life `$03E5` x $18 pal 1; **`LDX $0699 / BEQ / LDA $0688,x`** ->
weapon bar x $10 **pal 0 (Mega Man's palette, so it takes the weapon colour)**; `$0699`=0: Jet `$9C` /
Power `$A5` gauge, nothing for the normal form. CFCA: tiles from y $48 upward, $84 full, $81+(e&3),
$9F empty, 7 tiles. Verified with Knight: 6 x $84 + $83 at x $10 attr 0. (The coop HUD in
`src/mm6_hud.c` draws its own copy and only for `$0699` 1-9.)

## 4. Mega Man's palette and the weapon-get screen

Palette loader 3E:C9EF (A = set; table 37:9000+id lo / 9100+id hi, PRG 0x6F000/0x6F100; data =
start index, values, bit6 = emit $0F first, bit7 = last; `$06A0`!=0 uses bank $28; sets `$46`).
All 256 ids are used (only 69-6C and DD/DE share data). Mega Man = sprite palette 0 (`$0370-$0373`):

| set | colours | | set | colours |
|---|---|---|---|---|
| $09 normal | 0F 2C 11 (+ pal1 0F 20 37) | | $B3 Flame | 0F 37 26 |
| $0A Jet/Power | 0F 20 16 (+ pal1) | | $B4 Plant | 0F 20 25 |
| $B0 Yamato | 0F 20 24 | | $B5 Knight | 0F 10 11 |
| $B1 Wind | 0F 20 00 | | $B6 Tomahawk | 0F 36 17 |
| $B2 Blizzard | 0F 20 21 | | $B7 Centaur | 0F 20 1B |

(each starts at $10: `0F 0F c1 c2`). 962F = `09 B0 B1 B2 B3 B4 B5 B6 B7 09` by `$0699`.
Shot tiles: gfxset **F708[`$0699`]** = `00 57 5D 58 59 5A 5C 5B 00 29` (gfxset table 37:8000+4*id,
PRG 0x6E000: [count, PPU tile, src tile, b3: bit7 $1000 half, bits6-1 bank 0-$3F]); they all write
sprite tiles **$71-$7F (`$1710-$17FF`)**, the weapon area (MM2 enemy tiles use $A0-$FF). Unused
(all-zero) gfxset ids: 7C-7F, DF-FB (but the bank field cannot reach appended banks). Loads are
immediate with rendering off, else queued (`$07F0-$07F7`, NMI streams them; idle when `$07F8`==`$07F9`).

**Weapon get** `CB28 $4A` = **3B:BD1B** (from 3E:CDA6 via F6FB; skipped if `$06A5`<0):
gfx $8F/$C8/$6C, palette $DC, big Mega Man (slots 8/9, anims $78-$7A), **BDBA `$0699` = F700[`$51`]**
(F700 = `03 02 05 04 01 07 06 08`, PRG 0x7F700), palette **`$F7+$0699`** (sets $F8-$FF, BG palette 1
flash), text list **`$60+$51+$06A5`** (3D:A938.., typing effect `$069F`=1, `$06AC`=4; list $60 =
`07 21 85` "YOU GET" `08 7B` 8 letters `00`; this font: A=$0B..Z=$24, '.'=$25, at `$2185`/`$21C7`),
3B:BF10 flash, list $47, palette $09 then **`$AF+$0699`** (= $B0+), **BE34 `$0688,y`=$1B** (the grant),
**F708[y]** gfxset, then the **demo**: slot 0 = player type $04 at x $A0 y $74 page 7, the normal
object loop runs $F0 frames with B "pressed" whenever (`$05B9` + BEAA[`$51`]) & $3F == 0 - i.e. the
real fire code with the real `$0699` (verified: B.ATTACK flakes, Blizzard palette). Ends with fade.
The mod currently skips the screen for MM2 stages (`mm6.boss.weapon-get`, 3F:F6FB -> RTS).

## 5. What must change for MM2 weapons

**Choice of `$0699` values: use $28-$2F** for MM2 weapons 1-8 (Heat, Air, Wood, Bubble, Quick, Flash,
Metal, Crash). Then `$0688+$0699` = **`$06B0-$06B7`**, which no stock code uses, so the HUD bar,
weapon capsules, the weapon-get grant (BE39) and 9E8E all work natively on MM2 energy. Values $0A-$27
would alias `$0692+` (defeat bits) and must not be used.

Stock code indexed by `$0699` that then needs handling (everything else treats it as "nonzero =
weapon", which is what we want: no charge, weapon bar shown):

| site | reads | fix |
|---|---|---|
| 38:856A fire dispatch (every frame) | 8556/8560+y | **function hook, mandatory**: C fires, return 1 (RTS) |
| 38:95E2 menu close | F708,x gfx / 962F,x palette | keep `$0699`=0 until 95F8, then set it (hooks 958E / 95F8) |
| 39:9AC4 after stage scenes | F708,x gfx | hook 9AC4: `$0699`=0; hook 9AE5 (its RTS): restore |
| 3B:BD1B weapon get | F700/`$F7+v`/`$AF+v`/F708 | see 6 |
| 3E:C9EF via `$AE` | palette set | C9EF entry hook substitutes MM2 colours (below) |
| 3B:94AF balancer | loop 9..1 only | MM2 weapons never chosen by the balancer (or hook 949C) |
| 31:9377 | `CMP #2` | harmless |

**Shot byte**: id **E** for all MM2 weapons (or E/F) with the MM2 damage nibble; C knows which MM2
weapon fired from its own state (shots die when the menu opens, 9624). Override 31:9A45+16*b+$E
(stock $FF) and EFE0+$70.. to sensible values while MM2 weapons exist, or MM6 bosses take 15 per hit.

**Mega Man palette**: set `$AE` to a stock weapon set (e.g. $B0) and hook **3E:C9EF**: if A ==
`$AE` and `$0699` in $28-$2F, poke `$0370-$0373` = `0F 0F c1 c2` of the MM2 weapon, `$46`=1, return 1
(C9EF does nothing else that matters; skipping it leaves the banks untouched).

**Shot tiles**: `cyc_mod_chr_poke` the MM2 projectile tiles into sprite tiles $71-$7F (15 tiles)
whenever an MM2 weapon is selected and the gfx queue is idle; re-check every frame (cheap compare),
because menu close, 39:9AC4, deaths and teleports reload gfxset $00/$02/$03 over them.

**Shot objects**: all 30 zero-pointer type ids are taken by `mm6_enemies.c`. Use a stock shot type
as the carrier, e.g. **$81** (AI bank $38, sprite bank $22), recognised in the E482 hook as "slot 1-3
and an MM2 weapon selected". Either run the whole AI in C (return 1; do your own hit test against
slots 8-$15 and write `$056C,y` = shot byte), or set continuation `$0413/$042A` = **$9A/$F7**
(38:9AF7, Yamato's mover) and return 0 after updating `$05C8`/`$05DF`/`$05F6` each frame: MM6 then
moves, hit-tests (8FDF, all class rules, piercing, deflect) and deletes offscreen. Set `$0583` to
the shot byte and `$0458` to an alias bank with MM2 shot framesets (as `mm6_enemies.c`/`mm6_intro.c`).

## 6. Weapon-get screen with an MM2 weapon

Possible with the stock screen if `$0699` stays a harmless stand-in (0) through BE3F:
- F6FB hook (exists): for an MM2 stage, set a C flag and return 0 instead of 1; qualified PRG read
  override **3F:F700** (PRG 0x7F700, stock 03) -> 00 for the duration.
- C9EF hook: with the flag, A == $F7 -> poke BG palette 1 flash colours (`$0364-$0367`), A == $AF ->
  poke MM2 Mega Man colours (sprite palette 0); return 1.
- Text: qualified overrides on list $60's 8 letters (3D:A944-A94B, PRG 0x7A944.., this screen's font)
  and, for other lengths, its count byte 3D:A942 (A938 for line 1); MM2 names fit in 8.
- BE39 writes `$0688` (buster, harmless). Hook **3B:BE42** (after `JSR CAA4`, a return point): set
  `$0699`=$28+k, `$06B0+k`=$1B, poke the MM2 shot tiles; the demo then fires through the 856A hook.
- Remove the overrides and the flag when BD1B returns (e.g. at 3E:CDA9). The big-Mega-Man anims
  ($78-$7A) and the backdrop stay MM6's.

## 7. Bounds summary (`$0699` / weapon id beyond stock)

- `$0699` 0-9 only: 8556/8560 (every frame!), F708, 962F, 94F8+row, 3899E7 loop, BA91 grant table,
  3B:94AF (loop 9..1), `$0688,y` (aliases `$0692+` for $0A-$11). Coop RAM lists `$0688-$0691` and
  `$0699` per seat (`src/mm6_coop.c`), the coop HUD only 1-9.
- Palette ids `$F7+v`, `$AF+v` and type `$80+v` wrap into unrelated sets / types.
- Weapon id (16 entries everywhere): EBB1/EBC1, EB42/52/62 fine; 31:9A45 ids D-F = $FF (15 dmg);
  3F:EFE0 rows E/F garbage; ids 2-4 collide with the contact codes $2x/$3x/$4x.
- Beat ($DF), Plant ($94), Wind ($62), punch ($14) are special-cased by value in 8FDF/9067 and AIs.

## 8. Free RAM

Unreferenced by any stock instruction (absolute or indexed; arrays checked: `$03A0-$063A` slot
arrays, `$0650+x` <= $066F, `$0688+y` <= $0691, `$0692+x` <= $0695): **`$06AF-$06FF`** (81 bytes),
also `$0683`, `$0698`. No `src/` mod uses `$06AF+`. Suggested: `$06B0-$06B7` MM2 energies (forced by
the `$0699`=$28+k choice), `$06B8` menu page, `$06B9` pending selection / swap flag, `$06BA-$06C2`
saved page-1 ownership bytes, `$06C3+` Time Stopper timer etc. (CPU RAM is in savestates.)

## 9. Verification runs (stock MM6 Blizzard stage, `sel/bliz.txt`, gameplay from ~2000)

- Pokes at 2150 (`$0689-$0691`=$1B except `$068A`=$14, `$0694/$0695/$0696`=1, `$06A1`=3), Start 2200,
  Down, Down, Right, A: menu screenshot = section 2 layout; dump at 2390: `$0699`=6 `$06A2/3/4`=1/1/1,
  Knight row attributes 0A (pal 2), Wind bar `0F x5 0C 0B`, NT as in section 2.
- After close (2480): `$0699`=6, `$AE`=$B5, `$0370-3` = `0F 0F 10 11`. B at 2500 -> slot 2 = $86,
  `$0585`=$A3, `$068E` $1B -> $1A. HUD: weapon bar x $10 attr 0.
- Ownership skip: `$068A`=$80 poked while in the menu, Down from Y.SPEAR lands on B.ATTACK (`$06A3`=3);
  Select: no change.
- Weapon get (boss-notes route + kill at 2950): 3840-4440 screenshots: flash, "YOU GET B.ATTACK", demo
  firing Blizzard; `$0699`=3 during it, `$068B`=$1B.
- `$0699` poked to $28 in gameplay (no hook): frame breaks (dispatch through garbage), no weapon bar;
  $0A happened to survive and drew `$0692` as the bar (CF82 reads `$0688,x` for any x).

## 10. Recommended implementation plan

State (all in CPU RAM for savestates/netplay): `$06B0-$06B7` MM2 energies ($80 = not owned),
`$06B8` page (0/1), `$06B9` flags. MM2 ownership from `mm6_bosses_beaten()` (C, savestate only).

1. **Ownership / refills** (data only): hook 3B:BA3F (`CB28 $47`, stage entry; crc32 0x3B5089BD) or
   the existing BA5D site: owned MM2 weapons -> $1B, others $80. New game 3E:CD32 (existing hook
   site): `$06B0-$06B7` = $80. Death keeps energy, as stock.
2. **Fire** (new hook **38:856A**, crc32 0x68A9FA14, a real JSR target): if `$0699` in $28-$2F: on B
   (`$42`&$40, or held for Metal/Quick/Bubble autofire like MM2): can-shoot check E12C[`$9B`*8+`$94`]
   >= 0, energy (MM2 cost; `$06B0+k` -> negative = empty), free slot 3..1 (2..1 / 1 for weapons
   with MM2 limits), spawn carrier type $81 by pokes as 3A:81F0 does (type, `$042A`/`$0413`/`$0441`
   from 3A:82C9/83C9/84C9+$81, `$0458`, `$03B7`=1, clear `05DF 05F6 060D 0624 0583 056C 04B4`), set
   position (8C43 logic), `$0583` = $E0|damage, sound `$DC`=$23, pose (`$96`, `$97`=$10, `$98`=$18,
   `$9E`=0, frameset as E55D). Return 1. Otherwise return 0.
3. **Shots** in the existing E482 hook: carrier in slots 1-3 with an MM2 weapon selected -> C AI (MM2
   physics from `mm2/` bank0F), then return 0 with continuation 38:9AF7 for MM6 collision, or 1 with
   C collision. Leaf Shield = orbit (like $8D); Time Stopper = no object: E482 hook returns 1 for slots
   8-$15 while `$06C3` > 0 (enemies frozen, still drawn), energy drains per tick.
4. **Palette**: hook 3E:C9EF (crc32 0xE4D757E5) as in 5; `$AE`=$B0 while an MM2 weapon is selected.
   **Tiles**: per-frame check of sprite tiles $71-$7F (only when `$07F8`==`$07F9`).
5. **Menu page 2** (layout identical to page 1, so the stock cursor code, ownership skip and
   highlight lists work unchanged): position 0 = M.BUSTER on both pages, 1-8 = MM2 weapons in the
   same cells (left: buster, H, A, W, B; right: Q, F, M, C), 9 = empty or MM2 items.
   - Flip key **Select** (ignored by all stock sections): hook 38:9465 (exists as
     `mm6.menu.weapon-loop`, crc32 0x5DE7E867; on the iteration after the press `$42` still holds
     $20) or 9468 (0x98D353FB, fresh `$42`). Optionally also 9391/950F.
   - Flip = toggle `$06B8`; **swap `$0689-$0691`** with the page's ownership/energy view (page 2:
     `$06B0-$06B7` and $80 for pos 9; save page 1's bytes in `$06BA+`), because 9441 reads
     `$0688,y` live; upload rows 10-19 (cols 4-28) with `cyc_mod_ciram_upload` (offset 0 = $2000 in the
     menu): icons (poke MM2 icon CHR to BG $80-$9F first), names in the menu font, bars (tiles as
     9A2A); page 1 = snapshot of the same rows taken before the first flip. If the cursor's cell is
     not owned on the new page, set `$06A2`=`$06A3`=`$0699`=0 and write list-$20 attributes
     (`$23D1-3`=AF after the list-$2A values). Sound `$DC`=$32.
   - Open (38:9366 `mm6.menu.open`, crc32 0x19844E7A, before the section dispatch): if an MM2 weapon is
     selected, apply page 2 first (`$06A2/$06A3` still point at its cell), so the stock 9441 highlights it.
   - Close (38:958E `mm6.menu.close`, crc32 0x56BA580B): restore the swapped bytes; if page 2 and
     `$0699` in 1-8 remember k and set `$0699`=0 (so 95E2 skips F708/962F); hook **38:95F8**
     (0x33C3E276, a branch target): `$0699` = $27+k, `$AE`=$B0, palette + tiles. CF4A at 960B then draws
     the MM2 bar.
   - Coop: `src/mm6_menu.c` runs the native menu for the other seat in an isolated scope and copies
     `$0688-$0691`/`$0699` per seat (`src/mm6_coop.c`); add `$06B0-$06C2` there and make the swap
     happen after its 9366 capture, or disable page 2 in coop at first.
6. **Scene restore**: hooks 39:9AC4 (0x2C68694E) / 39:9AE5 (0xC13AC1BE) as in 5.
7. **Bosses / enemies**: override 31:9A45+16*b+$E and 3F:EFE0+$70..$77 (id E vs MM6 bosses); MM2
   bosses (`en_boss_hits`) take MM2 weakness by the selected MM2 weapon when the inbox id is E, and by
   MM6 id otherwise (already). Enemies via E9D3 take the damage nibble.
8. **Weapon get** for MM2 bosses: section 6 (hook F6FB returns 0 with overrides; 3B:BE42 crc32
   0x4E86990D). Until then, set `$06B0+k`=$1B at the defeat (F4E7 hook) instead.

## Implementation (done)

- Framework `src/mm6_weapons.c`, API `src/mm6_weapons_ai.h`, one file per weapon `src/mm6_wpn_<boss>.c`,
  sprite data generated by `gen_weapon_data.py` (`src/mm6_weapons_data.h`).
- Extra hooks added after the weapon workers:
  - `mm6.wpn.menu-block` 38:924D: Start does not open the menu while Time Stopper runs (MM2).
  - `mm6.wpn.tough-hit` 3F:EAB3: MM6's table-damage enemies (EB42/EB52/EB62 have id E = immune) get an
    MM2 shot as the buster (id 1) with the shot's nibble; table 0 stays immune as to the buster.
  - MM2 zero-damage deflect (`mm2_deflect` in the shot hook): the first target 8FDF would test, when it is
    an MM2 enemy whose MM2 damage for the weapon is 0, gets MM6's 90D6 deflect (positive `$05C8`,
    `$05DF`=$FC, facing flipped, `$03CE` from 38:9117, sound $27) instead of being deleted. Crash Bomber
    is left out (MM2 attaches it).
- Known differences: Air deflect puff and Crash frame 3s dropped (tile budget); the screen still scrolls during
  Time Stopper (as in MM2: its game_mode 1 freezes objects only, the MM2 recomp scrolls while frozen); Leaf Shield's falling leaf ($3B) on deflect not shown (MM6 bounces it); MM6 sounds
  instead of MM2's for charge/fire/bursts; piercing through MM2 enemies decided by the shot nibble;
  Crash Bomber attaches to MM6 shields but not to MM2 zero-damage enemies;
  MM2 weapon ownership comes from the beaten-boss record (no save yet); coop hides page 2.

## Items 1-3 and the platform framework (loose-ends pass)

- Items are weapons 20-22 (`src/mm6_wpn_items.c`), owned with Heat / Air / Flash (beaten bits 0, 1, 5),
  energies at `$06AF+k` = $06C3-$06C5 (MM6's HUD, capsules and refills work; refilled at stage entry like
  the other MM2 weapons, not in the save file). Room was made by dropping the per-shot S_LAST array
  (deflects are now told by `$05DF`=$FC, 38:90D6) and moving W_TIMER/W_COUNTER/W_CHARGE to $06F2-$06F4;
  W_PLAT $06F5-$06F8 holds Rush's on-Rush flag, the Marine-tiles-loaded flag and Item-3's counter.
- Menu: MM2's own menu lists the items after the weapons, so they get their own page right after the
  MM2 page (cells 1-3). Cell 9 of a page is MM6's Beat cell: `$0691` is Beat's energy (MM6's fire code
  38:85xx summons Beat from it) and the menu draws the BEAT plate boxes there as sprites.
- Platforms (Rush 17-19, items 20-22) are enemy-slot objects (type $81, continuation 38:8D95) run every
  frame from the E482 object hook through `WpnDef.platform`; `wpn_plat_solid` turns class $50 on only
  for a Mega Man above the top and not rising; `wpn_plat_carry` puts him on a top that moved (a relative
  carry is undone by MM6's 0x40 gravity sink). The menu does not open while an item is out (MM2
  `weapon_menu_wait_clear`); Start, the menu and a weapon change remove Rush at once.
- Rush Marine shows MM3's combined sprite ($DA-$DC, CHR bank 5): its 36 tiles are loaded over Mega
  Man's body tiles $10-$33 while he rides (he is hidden) and gfxset 0 is copied back after. The draw
  hook is 3F:E1E1 (`mm6.wpn.sprites`): the stage loop calls E1E1 directly, E1DD only elsewhere.
- Not done: the items' weapon-get screen; MM3's Marine damage frame $B1 (MM6's blink instead).

## MM4 weapons 23-32 (MM4 pass)

- Weapons: 23 Flash Stopper, 24 Rain Flush, 25 Drill Bomb, 26 Pharaoh Shot, 27 Ring Boomerang, 28 Dust
  Crusher, 29 Dive Missile, 30 Skull Barrier, 31 Wire, 32 Balloon (`src/mm6_wpn4_<name>.c`; behaviour,
  numbers and MM4 references at the top of each file; data in `tools/crossover/mm4/mm4_weapons.json`).
- Selection `$0699` = $45 + k ($5C-$65), energy `$0688+$0699` =
  `$06E4-$06ED`. To make room the per-shot sprite kind and aux moved into MM6's own slot fields that the
  carrier (38:9AF7, 8FDF, 3F:E4D1) never touches: S_KIND = `$05B1+slot`, S_AUX = `$03E5+slot` (slots
  1-7). `$06EF-$06F0` = Rain Flush's hit mask (slots 8-$15); `$06EE`, `$06F1` still free. W_FROZEN 2 =
  Flash Stopper. Energies are not in the save file (as MM2/MM3): ownership comes from the beaten mask.
- Ownership: MM4 boss j (beaten bit 16 + j: bright toad drill pharaoh ring dust dive skull) gives
  weapon 23 + j (`boss_weapon`, mm6_bosses.c). The adaptors are items lying in MM4's Dive Man (Wire)
  and Pharaoh Man (Balloon) stages; here they come with those bosses (bits 22, 19). Rush is not
  duplicated: MM4's Rush Coil/Jet/Marine are MM3's 17-19.
- Menu: page MM4 (cells 1-8 = 23-30) after MM3's; Wire and Balloon in cells 4-5 of the Rush page.
- Graphics: MM4 is CHR-RAM, so tiles come from the player's MM4 PRG (the weapon's `$90-$9F` page or
  bank 0 offsets; gen_weapon_data.py records offsets only). MM2 + MM3 fill the first sprite bank pair's
  256 framesets, so MM4's kinds (WPN_KINDS4_FIRST on) are in a second pair, physical banks 379/380
  (MM6X_WEAPONS4), aliases `$E0/$E1`. Explosions (Drill, Balloon pop) use MM6's own small explosion
  (type $17's frameset 9 of sprite bank $20); `wpn_explosion_at` shows one in a free shot slot
  (S_AUX = $FE marks it, not counted by wpn_count). Rain drops and the Wire rope are extra sprites
  written into MM6's OAM buffer from the 3F:E1E1 hook (`WpnDef.draw`, `wpn_oam`).
- Damage: shot byte $E0 | nibble. MM4 objects (`mm6_enemies_mm4_type(slot)` >= 0, bosses included)
  take MM4's table (bank $20|id, $B700 + type) through `mm6_weapons_mm4_damage(type, shot)`; Pharaoh's
  full shot (nibble 3) does 3 times the table value (cap $7F); Flash Stopper's pellets use the buster
  table; Skull values >= $80 mean "destroy" (mm6_enemies.c). `mm6_weapons_mm4_index()` = the MM4 weapon
  id (4 Rain, 5 Wire, 6 Balloon, 7 Dive, 8 Ring, 9 Drill, A Dust, B Pharaoh, C Flash, D Skull) or -1.
  MM6/MM2/MM3 objects take the nibble: Rain 2, Wire 1, Ring 1, Dive 2, Drill explosion 2, Dust 1,
  Pharaoh 1/2/3, Flash pellets 1, Skull 2. Shields (class 2/3/6/8) tink for the self-hitting weapons
  (`wpn_hit`); MM4 zero-damage targets deflect ordinary shots (`mm2_deflect`, Skull excepted).
- Freezing: `mm6_weapons_freezes` (object hook, also called by mm6_enemies.c) stops slots 8-$15 for
  Flash Stopper (MM4 objects per MM4's bank $2C table; others unless a Robot Master) while letting a
  pending hit land; Rain Flush hits each object once ($E2) and keeps it stopped while the rain lasts.
  Neither runs during the weapon-get screen or on platform objects; MM2's Time Stopper (W_FROZEN 1) is
  unchanged.
- Known differences: sounds are MM6's ($23 fire, $36 explosion / pop, $58 Flash Stopper, $27 tink; no
  rain loop sound); the charging Pharaoh ball is harmless; Wire's Mega Man keeps MM6's falling pose
  while pulled and A still jumps while the hook rises; turning arcs of the Dive Missile use 22.5-degree
  steps with MM6 sine speeds; Balloon flicker is every other frame.

## MM5 weapons 33-42 (MM5 pass)

- Weapons: 33 Gravity Hold, 34 Water Wave, 35 Power Stone, 36 Gyro Attack, 37 Star Crash, 38 Charge
  Kick, 39 Napalm Bomb, 40 Crystal Eye (MM5 stage order), 41 Super Arrow, 42 Beat
  (`src/mm6_wpn5_<name>.c`; behaviour, numbers and MM5 references at the top of each file; data in
  `tools/crossover/mm5/mm5_weapons.json`). Rush Coil / Jet are not duplicated (MM3's 17-18).
- RAM: `$0688-$0787` has no free byte left ($0700-$077F is the sound driver, $0780+ the PPU buffer,
  $06AF-$06FF all used), so the ten MM5 weapons share ONE `$0699` value, `$3E` (VAL5), whose energy
  byte `$0688+$3E` = `$06C6` (W5_LIVE) is the selected MM5 weapon's live energy. Which MM5 weapon it is
  (`s5_cur`, 1-10), the other nine energies (`s5_en`) and the Beat letters are C state in the
  savestate record `mm6.weapons` (24 bytes; 11-byte records of older states still load). `$06C6` was
  the old W_STASH (the `$0699` kept over a scene reload): that moved into the same record (`s_stash`).
  `sel5(k)` swaps energies whenever another MM5 weapon is selected (menu, weapon get, host cycling).
- Ownership: MM5 boss j (beaten bit 24 + j: gravity wave stone gyro star charge napalm crystal) gives
  weapon 33 + j (`boss_weapon`, mm6_bosses.c; weapon-get screen as MM4, name from
  mm6_crossover.c's slot data). Star Man also gives Super Arrow (as MM5). Beat: all eight letter
  plates (M E G A M A N V) picked up, as MM5; mm6_enemies.c places the plates and calls
  `mm6_weapons_mm5_letter(j)` / `_has_letter(j)`; the mask is in the savestate record and in the
  progress save (mm6_save.c version 5: one more byte; versions 1-4 still load). QA: env
  `MM6_WPN_BEATEN=<hex mask>` / `MM6_WPN_LETTERS=<hex>` count bosses / plates as done at stage entry.
- Menu: page MM5 (cells 1-8 = 33-40) after MM4's (Select order MM6, MM2, items, MM3, MM4, MM5, Rush);
  Super Arrow and Beat in cells 6-7 of the Rush page. Mega Man's colours come from the MM5 ROM at run
  time (01:$854B + 4 * MM5 menu cursor; WpnInfo.pal_off). Icons: MM5 draws its menu icons as BG tiles
  of the menu screen (not decoded), so each icon is one of the weapon's own frames (Star Crash: one
  star); Gravity Hold's only sprite is a blank tile, so its cell has no icon.
- Graphics: MM5 is CHR-ROM; tiles are read from the player's MM5 CHR (offsets only). MM5's kinds
  (WPN_KINDS5_FIRST on) are in a third sprite bank pair, physical banks 498/499 (MM6X_WEAPONS5),
  aliases `$E2/$E3`. Tile budget ($71-$7F, 15 tiles): a weapon may have several TILE SETS that never
  show together; `WpnDef.tileset()` names the one to load (poked by the frame hook and again from the
  E1E1 draw hook after the objects ran): Gyro Attack one set per propeller frame, Crystal Eye eye /
  shards, Charge Kick one set per kick frame; Beat's blink frame is merged into frame 0.
- Charge Kick has no shot: while selected, each MM6 slide ($94 = 3) is a kick (cost 1 when it
  starts): MM6's Mega Man is hidden for the frame ($03B7 bit 0) and MM5's kick frame is drawn into OAM
  (`wpn_draw_frame`), and a box at Mega Man hits each target once. MM6's slide keeps its length/speed.
- Damage: shot byte $E0 | nibble. MM5 objects (mm6_enemies.c) take MM5's table (bank w, $A800 + type,
  bit 7 kept: with Water Wave / Star Crash it deletes projectiles) through
  `mm6_weapons_mm5_damage(type, shot)`; Beat's pellets (nibble 1, B while Beat is out) use MM5's
  buster table as 1/0. `mm6_weapons_mm5_index()` = MM5's weapon id (1 Wave, 2 Gyro, 3 Crystal,
  4 Napalm, 5 Arrow, 6 Stone, 7 Gravity, 8 Charge, 9 Star, C Beat) or -1.
  `mm6_weapons_mm5_gravity_kill(slot)`: an MM5 enemy killed during Gravity Hold falls upward.
  MM6/MM2/MM3/MM4 objects take the nibble: Gravity 3 (whole screen, once each), Wave 2, Stone 2,
  Gyro 2, Star 2, Charge 2, Napalm explosion 3, Crystal 2 / shards 1, Arrow 2, Beat 2 / pellet 1.
  MM2 zero-damage targets deflect MM5 shots too (`mm2_deflect`, Water Wave excepted); MM5 objects'
  own deflection is mm6_enemies.c's. `mm6_enemies_mm5_type(slot)` (MM5 type in a slot, -1 none; used
  by Star Crash's projectile absorbing and the deflect test) is a weak stub here until
  mm6_enemies.c defines it.
- Host controls (mm6_host.c, L/R cycling and the buster button): `mm6_weapons_busy`, `_cycle`,
  `_leave`, `_equip`. MM5 weapons are named `$A0 + j` in the cycle (distinct values for `equip`), as
  `$0699` alone cannot tell them apart.
- Known differences: sounds are MM6's ($23 fire, $36 explosion, $58 Gravity Hold); Gravity Hold's
  white flash only in MM6/MM2/MM3 stages (MM4/MM5 stage palette runtimes own `$0360`); Charge Kick
  leaves contact damage MM6's; Super Arrow's stuck end and the shards' end are no puff; the menu
  icons are sprite frames, not MM5's BG icons.

## Scrolling weapon menu (replaces the Select pages)

- The menu is one strip of 5-row columns, two on the screen at a time (MM6's ten cells): **MM1 (2
  columns), MM2 (2), MM3 (2), MM4 (2), MM5 (2), MM6 (2), Rush + items (2)**. Rush + items = Rush
  Coil / Jet / Marine, MM4 Wire / Balloon | MM2 Items 1-3, MM5 Super Arrow, MM5 Beat. Select does nothing
  again (stock). The sections above that describe pages flipped with Select are history.
- Left on the left column / Right on the right column scrolls one column (hook `mm6.wpn.menu-move`
  38:9477, after the new press is read and before MM6 toggles `$06A2`: the view changes and `$06A2` is
  pre-toggled, so MM6's own toggle, `$80` skip and highlight (38:9441) run unchanged). A column with
  nothing owned is left out of the strip, except MM6's two; navigation steps over MM6's right column
  when it is empty. At the strip's ends the press does nothing. Row 9 (blank inside the weapon box)
  names each column's game (MM1 .. MM6, RUSH, ITEMS); not drawn while the strip is only MM6's own.
- While the menu is open `$0688-$0691` hold the shown cells' energies; MM6's own ten are kept in `s_nat`
  while another entry shows (`mm6_weapons_page()` != 0, used by the M-tank / full refills). Icons of
  crossover weapons go to BG tiles `$B0-$D7` (4 per cell). The BEAT letter plates (slots 1-4 type $50,
  drawn once at the open) are hidden while the cells are not MM6's own (their OAM entries and `$03B7`
  bit 0).
- Open (38:9366): the selected crossover weapon's game columns, cursor on it (`$06A4` = 1). A / Start
  at 38:9477 records the cell (`s_pick`); the close (38:958E) restores MM6's bytes and applies it (MM6's
  own: `$0699` = its position, so 95E2 loads it; a crossover weapon: after the close, 38:95F8).
- The MM1 column starts with MM6's buster (`NAT(0)`), as the user asked (2026-12-15): M.BUSTER, Cutter,
  Arm, Ice, Bomb | Fire, Thunder, Magnet. The buster also stays first in MM6's own column (the native
  view must stay stock, and the MM1 column is only in the strip once an MM1 weapon is owned).
- The L / R weapon cycle (mm6_host.c) follows the strip's order; the buster is listed once, first.
- Savestate record `mm6.weapons`: 88 bytes (+ view, swapped flag, pick, strip length, MM6's energies, the
  strip). 11/24/32/60-byte records still load; one saved with an old page shown keeps that page until
  the close, which applies the cell under the cursor.
- Coop (`mm6_coop_ready()`): no crossover cells in the menu, as before.
