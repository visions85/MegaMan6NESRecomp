# MM6 object system: internals for MM2 enemies and platforms in converted stages

Sources: `mm6-rl` (full disassembly; addresses from its `; $BBAAAA` comments), `mm6-lsmmega`
(`constants/objects.asm` type names, `engine/load_enemies.asm`, `ai/objects_ai_pointers.asm`), the USA
ROM, and headless runs of `build/MegaManNESRemix` on the Blizzard route (`MM6_SELECT_NOTES.md`) plus
`RIGHT` held from frame 2050, with QA `POKE` lines in the `--input` schedule (see 8).
Addresses are CPU `BB:AAAA`; **PRG offset** = bank*$2000 + (addr & $1FFF) (no iNES header), as in
`s_slot_off` / `cyc_mod_set_prg_read_override`. Companion notes: `../portraits/MM6_SELECT_NOTES.md`
(far call CB28, gfxsets, palette sets, hook mechanics) and `../portraits/MM6_INTRO_NOTES.md`
(sprite bank `$0458`, frameset / sprite / coord tables, `E522`, `E1DD`).

## 1. Object RAM

23 slots ($00-$16), parallel arrays of stride $17 starting at `$03A0`. Index = slot (X).

| array | meaning |
|---|---|
| `$03A0` | type (0 = free). Names: lsmmega `constants/objects.asm` (enum order = type id) |
| `$03B7` | flags: bit0 hidden this frame (still animates; blink; `81F0` sets 1 and `E522` clears it), bit1 frozen (no anim, no draw), bit5 behind BG, bit6 hflip = facing right, bit7 vflip. ORed into every OAM attr (&$E0) |
| `$03CE` | direction / state. 16 directions for movers: 0 up, 4 right, 8 down, $C left (`E5DF` turns it into flip bits via 3F:E5CF). Many AIs use it as a plain state byte |
| `$03E5` | hp; dead when it goes negative (hp 0 = dies to 1 damage). Player hp = `$03E5` slot 0 (stage start $1B) |
| `$03FC` | stage-list index that spawned it ($FF = none; deleted/exploded objects get $FF) |
| `$0413` / `$042A` | coroutine continuation hi / lo (resume address) |
| `$0441` | AI bank: `CBC0` maps it at $8000 and +1 at $A000 before resuming |
| `$0458` | sprite-data bank (even; V at $8000, V+1 at $A000 while drawing) |
| `$046F` `$0486` `$049D` | X page, X pixel, X subpixel (world coords) |
| `$04B4` `$04CB` `$04E2` | Y page (nonzero = off screen; $FF = above), Y pixel, Y subpixel |
| `$04F9` `$0510` `$0527`/`$053E` `$0555` | anim: 2*frames, pair index (even), frameset pointer hi/lo, frame timer |
| `$056C` | inbox: weapon damage byte written by the shot (weapon id<<4 \| damage), $30 = touched the player, $20 = player stands on / hits it vertically (solid classes), $40 = player pushes it sideways, $14 = Power punch |
| `$0583` | **class<<4 \| contact damage** for enemies; for shots: weapon id<<4 \| damage |
| `$059A` | hitbox id (section 4) |
| `$05B1` `$05C8` | X velocity sub / px (signed); also used as timers by many AIs |
| `$05DF` `$05F6` | Y velocity sub / px (signed, + = down); gravity `ECA4` |
| `$060D` `$0624` | second velocity pair (`EE9A`/`EEC9`) or scratch (metall stores a child offset index) |

`81F0` clears `05DF 05F6 060D 0624 0583 056C 04B4`; `05B1/05C8/03CE/03E5/059A` keep old values
until the AI header (`EBD1`) or the AI sets them. `$063B+x` is NOT a per-slot array (it overlaps
`$0649+`); the last real array is `$0624`.

Globals: `$8F` current slot, `$90` saved SP for the loop, `$56/$57` camera X lo/page, `$F7/$F9`
scroll, `$70` scroll direction (1 right, 2 left), `$0649/$064A` right/left spawn cursors,
`$0650-$065F` "collected/killed for good" bit per list index (mask 3E:DFB1), `$0680` last page whose
enemy CHR was loaded, `$A2` player invincibility timer, `$96` player hit this frame, `$95`
knockback timer, `$DC` sound request, `$DF` random.

**Slots**: 0 player; 1-3 player shots (`E510` finds a free one, 3..1); 4-7 player helpers
(4 Beat / adaptor parts, 5 slide smoke & hurt flash type $07, 6 charge effect, 7 misc);
**$08-$15 enemies, items, enemy shots** (spawns, children and all contact checks use this range);
$16 the stage's current scroll object (type $80).

**Per-frame order** (stage loop 3E:CD52): `CB28 $40` = 3A:8120 spawner -> `JSR 3F:E41C` object
loop -> 3E:D1D4 (camera/screen, draws via E1DD) -> `CB28 $44` = 3A:822F page CHR loader -> wait frame.

**Object loop 3F:E41C**: sets `$99`/`$9A` from the pad, saves SP in `$90`, then for X = $16 down to
0: if `$03A0,x`: `CBC0` with Y=`$0441,x`, `$08/$09` = continuation, `JSR E482` = `JMP ($0008)`.
Enemies therefore run before the player (slot 0 last), so an enemy sees the player's contact
result from the previous frame. Every AI is a **coroutine**: it yields with `JSR E468` (stores its
return address+1 as the continuation, restores SP from `$90`, next slot) or one of the yield helpers
below; `JMP E456` deletes it (type 0, `$03FC`=`$03E5`=$FF). Because SP is restored, a yield inside a
nested JSR drops the outer frames: stock AIs only yield at top level.

## 2. Stage object lists and spawning

Per stage s: list pointer 3A:80BF+s (lo) / 3A:80CF+s (hi), count 3A:80DF+s. Format (count n):
`[FF][page x n][FF][x x n][FF][y x n][FF][type x n][FF]`, sorted by (page, x). The $FF bytes are
sentinels for both scan directions. `3A:8032` (`CB28 $42`, stage load) sets `$74`=pages,
`$76`=pages-1, `$78`=xs, `$7A`=xs-1, `$7C`=ys, `$7E`=types, clears all slots.

Spawner 3A:8120 (every frame): scrolling right, every entry with (page,x) <= camera+$FE is
offered to `81A7` as `$0649` passes it; `$064A` trails at camera+8. Scrolling left mirrors this
(entries >= camera+8 spawn as `$064A` moves back). So an object spawns when its list position
crosses a screen edge, once per crossing.

`3A:81A7` (Y = list index): skip if the `$0650` bit is set; type $80 (scroll object) always goes
to slot $16; otherwise skip if the index is already alive in slots 8-$15 (3F:E590), else take the
highest free slot $15..$08 (3F:E59B; none free = not spawned, the cursor moves on anyway).
Then `$046F`=page, `$0486`=x, `$04CB`=**list y byte (raw)**, `$04B4`=0, `$03FC`=index and
`3A:81F0` (type Y into slot X):

| table (bank 3A) | PRG offset | meaning |
|---|---|---|
| 82C9+type | 0x742C9 | AI entry lo -> `$042A` |
| 83C9+type | 0x743C9 | AI entry hi -> `$0413` |
| 84C9+type | 0x744C9 | AI bank -> `$0441` |
| 85C9+(type>>4) | 0x745C9 | sprite bank -> `$0458` (one per 16 types: $0x-$4x $20, $5x/$6x/$8x $22, $7x $20, $9x-$Bx $24, $Cx/$Dx $22, $Ex/$Fx $24) |

and `$03B7`=1. The list y byte is whatever the AI wants: a Y pixel for most enemies, a scroll
config id for $80 (`mm6_crossover.c`), a timing/Y-table code for appearing blocks ($8F). Objects
with Y >= $F8 die on their first offscreen check.

**AI header** (read by `3F:EBD1`, the first instruction of most AIs, `JSR EBD1` at the entry E):
6 bytes before E: `E-6` anim id (`E522`), `E-5` palette set id (`C9EF`, 0 = none),
`E-4` **enemy CHR gfxset id** (used by the page loader, not by EBD1), `E-3` hitbox -> `$059A`,
`E-2` hp -> `$03E5`, `E-1` class/damage -> `$0583`; also clears `$056C`. Verified in RAM
(au_au $4D: header C4 36 2C 20 04 13 = slot fields 59A=$20, 3E5=$04, 583=$13). Items use their own
init (`JSR 3B:9245`).

Examples: metall $18 (30:8611) A3 C7 0B 07 00 63; count bomb $19 (30:8747) 68 00 10 17 00 20;
au_au $4D (30:9C4C); shield attacker $12 (3B:870A) 4C 0F 09 0A 03 34; jet platform $A0 (29:8C7F)
26 67 3B 55 00 50; appearing block $8F (31:9F2A) 86 C1 68 58 03 00.

**Despawn**: `3F:E485` (called by every yield helper) = offscreen if Y >= $F8, Y page != 0, X page
!= camera page after subtracting, or screen X < 4 -> `E456` delete. Deleted / exploded objects
have `$03FC`=$FF, so they respawn when their list position crosses an edge again, unless their
`$0650` bit is set (3F:ED21 sets it: collected 1-ups, E-tanks, etc.).

**Stage start**: `3A:8250` (`CB28 $46`, Y = start page) puts both cursors on the first entry of
that page and falls into the CHR loader `826F`.

**Unused type ids** (AI entry $0000, not in any stock list, never used as an immediate before a
spawn): **$42, $7B-$7E, $BA-$BF, $CE, $D7, $DB-$DF, $F4-$FF** (30 ids). Their 82C9/83C9/84C9 bytes
are plain table data and can be patched in the image (`cyc_mod_apply_cart_data_payload`); spawning
one unpatched would `JMP ($0000)`. 85C9 is shared per 16 types: set `$0458` per slot from C instead.

## 3. AI dispatch, helpers, hooks

There is no per-frame dispatch table: the type picks the entry once (81F0), afterwards the slot's
continuation is resumed by `3F:E482 JMP ($0008)` (X = `$8F` = slot, `$0441` banks mapped).

Minimal stock AI (type $1A, 30:86F1):
```
JSR EBD1          ; header -> anim, palette, hitbox, hp, class
loop: LDY #6 / JSR E60E   ; move by speed table 6 in direction $03CE
      JSR EA6A            ; yield (ignores hits, deletes when offscreen)
      JMP loop
```

Yield helpers (all end in `JMP E468`, or `E456` when offscreen):

| addr | behaviour |
|---|---|
| E468 | bare yield (no offscreen check) |
| EA6A | clear `$056C`, offscreen check, yield (intangible to damage) |
| EA7C | as EA6A but survives Y page $FF (above the screen) |
| EA95 | ignore hits except `$056C`==$14 (Power punch) -> E9D3; else as EA6A (guarding) |
| **E9D3** | vulnerable: if `$056C`: blink (`$03B7` bit0), `EB72` per-weapon reaction (jump table 3F:EBB1/EBC1 by `$056C>>4`), sound $35, `$03E5` -= `$056C`&$0F, negative -> **becomes type $17** (`LDY #$17 / CB28 $41`) |
| EA1C | as E9D3 but dies into type $25 (explosion, no drop) |
| EAB3 | (A = table) damage by weapon from tables 3F:EB42/EB52/EB62 indexed by `$056C>>4` (boss-style weaknesses); $FF entry = instant kill |

Other helpers (bank 3F): `E522` set anim Y (frameset in bank `$0458`), `E55D` change frameset
keeping the frame index; `E5AB` spawn child type Y (free slot $15..$08 -> X, C=1 if none; parent in
`$8F`); `E8CC`/`E8BC`/`E8FD` place child X relative to parent Y with offset pair A (3F:E943, mirrored
by direction); `E5B6` player side -> `$11` = 4 (right) / $C (left); `EF0C` face player; `EF18` turn
round; `EDA8` `$11`=1 if the player is within (`$00`,`$01`) pixels; `E4CB`/`E4D1`/`E4D3` move by
(`$EB`.`$ED` x, `$EC`.`$EE` y, 8.8 signed); `E60E` move by 16-direction speed table Y (pointers
3F:E646/E655); `EE19`/`EE69` x acceleration, `EE9A`/`EEC9` y; `ECA4` gravity `$00` into `05DF/05F6`
(cap 7 px); `EC0A` (gravity $2A) / `EC06` ($40) then `EC11` = move with terrain: `($08)` -> 16-byte
probe list [right p1 p2, left p1 p2, down p1 p2, up p1 p2] of (dx,dy), snaps on solid, clears y
velocity on landing; `3E:D9CD` terrain type at object + (`$00`,`$01`) -> `$11`; `3F:ECC4` this object
vs slots $15..$08 (C=1, A=`$0583`,y); `CC54` weighted random pick from table `($08)` against `$DF`.

### Recommended plan: one "C-driven" type

1. Pick a free id T (e.g. $F4). Patch 3A:82C9+T = $00, 83C9+T = $80, 84C9+T = $39. **39:8000 is
   `JSR E468 / JMP $8000`**, a stock idle coroutine (types $CF/$D2 use it): no header, no offscreen
   check, no damage handling, never dies by itself.
2. Put T in the converted object lists (y byte = Y pixel, or your own code). The MM2 enemy kind can
   be looked up from (stage, `$03FC` list index) in C, so one type id is enough (or use several).
3. Hook **3F:E482** (`JMP ($0008)`, crc32 **0x36C53FAD**, the bytes already declared for
   `mm6.proto.actor` and `mm6.coop.suspended-body`; add a new id at the same address). In the
   callback: `slot = peek($8F)`; if `$03A0,slot` != T return 0. Otherwise run the AI and
   **return 1**: that RTS returns to E453 -> E477 (SP restored, next slot); the continuation is
   untouched. First-frame init: detect `$042A,slot`==$00 (81F0 sets it) and poke it to $03 once
   initialized, so the "initialized" flag lives in machine RAM.
4. In C per frame, mirror the stock helpers:
   - init: `$0583` (class/damage), `$059A` (hitbox), `$03E5` hp, `$03B7` (clear bit0 or it stays
     invisible), `$0458` = your sprite bank alias V, anim fields as `E522` does: `$0510`=$FE,
     `$0555`=1, `$053E`/`$0527` = frameset ptr from V:$8600+id / $8700+id, `$04F9` = byte0 & $7F
     (read the bytes from your appended bank), palette bytes into `$0371-$037F` + `$46`=1.
   - movement: write `$0486/$046F/$049D`, `$04CB/$04B4/$04E2`; facing via `$03B7` bit6.
   - offscreen: same test as E485, then delete (`$03A0`=0, `$03FC`=$FF, `$03E5`=$FF).
   - damage: if `$056C` is a weapon byte (not $20/$30/$40): hp -= low nibble (or an MM2 weakness
     table by weapon id = high nibble: 1 buster/Power, 5 Yamato, 6 Wind, 7 Blizzard, 8 Flame,
     A Knight, B Tomahawk), `$03B7` |= 1 for one frame, `$DC`=$35, clear `$056C`. Death: do what
     81F0 does for type $17 (`$03A0`=$17, `$042A/$0413` = 82C9/83C9[$17] = $81C7, `$0441`=$30,
     `$0458`=$20, `$03B7`=1, clear 05DF 05F6 060D 0624 0583 056C 04B4): next frame the stock
     explosion + random drop runs. Use $25 instead for no drop.
   - children (MM2 shots): fill a free slot $08-$15 the same way with T (or another free id).
   - keep all AI state in the slot arrays (`$05B1-$0624`, `$03CE`), not in C statics: savestates,
     rewind and netplay then need nothing extra.
5. CHR: hook **3A:826F** (crc32 **0x0E669DA8**, `LDA #$07 / STA $12 ...`, Y = page) and, while a
   converted stage is active, `cyc_mod_chr_poke` the MM2 tiles needed for that page into $1A00-$1FFF
   and return 1 (= the RTS at 82C8; it is reached by JSR from 822F and by fall-through from 8250
   via the far-call JMP, so an early RTS is safe). This also avoids the stock loader reading the
   "gfx byte" at entry-4 of 39:8000, i.e. $7FFC (PRG-RAM / open bus): not verified what that
   returns; any nonzero value would be loaded as a gfxset.

Other hook sites (crc32 of 8 bytes, zlib):

| addr | crc32 | use |
|---|---|---|
| 3F:E482 | 0x36C53FAD | per-object dispatch (above) |
| 3F:E41C | 0xC3AB279B | object loop start (already `mm6.coop.begin`) |
| 3F:E47A | 0x9DA93220 | object loop end (already `mm6.coop.actor-end`) |
| 3A:8120 | 0xA9E0F2DC | spawner entry (`mm6.wide.spawn`) |
| 3A:81A7 | 0x540617F2 | spawn one list entry, Y = index (`mm6.wide.authored`) |
| 3A:81F0 | 0x30EBB500 | create: X slot, Y type, before fields are set (`mm6.proto.created`) |
| 3A:81EA | 0x640C3B1B | after a list spawn's 81F0 (X slot, fields set) |
| 3A:822F | 0xF572F9C4 | per-frame page-change check before the CHR loader |
| 3A:826F | 0x0E669DA8 | page CHR loader, Y = page |
| 38:8EC9 | 0x27CA34FD | player-vs-object result (C=hit, A=`$0583`,y, Y=slot) |
| 38:8FE7 | 0xBC46DFC8 | shot-vs-object result (C=hit, A=`$0583`,y, X shot, Y target) |
| 3F:E9D3 | 0x52458E9D | stock vulnerable yield |
| 3F:E456 | 0x5B38C7C9 | delete current object |
| 39:8000 | 0x6A9123EC | the idle stub itself (fires for every T and $CF/$D2 each frame) |

Several plugins may share an address (E482 has two already); their ordering was not checked.
Alternative without the E482 hook: new 6502 AI code in an appended bank behind an alias used as
the `84C9` bank. Not verified that the recomp's interpreter fallback runs such code; data-only
patches are verified.

## 4. Damage and collision

Hitbox: `$059A` id -> half-width 3F:F7DC+id (PRG 0x7F7DC), half-height 3F:F845+id (0x7F845),
$69 ids. Two objects touch when |dx| <= wA+wB and |dy| <= hA+hB (`3F:F726`), which also leaves the
overlaps in `$EB`/`$EC` and the signed push-out in `$ED`/`$EE`. Some sizes: $00 8x12 (player), $05
8x8, $07 4x8, $0B 4x4 (items), $14 4x4 (buster), $17 8x12, $20 8x8, $0C 16x16, $22 32x16, $5D
32x32, $58 8x8.

**Player vs objects** (38:8E95 player frame -> 8EB9): Y probe = player Y + `$059A` (0), test slots
$15..$08; per hit, class = `$0583`>>4 selects 38:8F46 lo / 8F56 hi (PRG 0x70F46/0x70F56):

| class | handler | effect |
|---|---|---|
| 0, A | 8F71 | none |
| 1, 3, 4, 6, B-F | 8F72 | hurt: if `$A2`==0 and `$96`==0: player hp -= `$0583`&$0F, `$96`++, object `$056C`=$30 if 0 |
| 2, 5, 9 | 8F96 | solid (section 5) |
| 7 | 8F6C | object `$056C`=$20 (items: picked up) |
| 8 | 8F66 | hurt + solid |

Contact damage above 15 (MM2 Force Beam, MM4 $CF spike mine: 28): the class nibble holds 15, and
hook `mm6.enemy.hurt` (38:8F80, after the `AND #$0F`; Y = slot) puts the kind's full `contact` into `$04`.

Then if `$96`: 38:84B0 hurt (palette, anim, `$A2`=$3C = 60 invincibility frames with blink from
`$A2` bit1, `$95`=$1E knockback, slot 5 = type $07). hp < 0 -> 38:8E62 death.

**Shots vs objects** (38:8FDF, run by shots with `$0583` != 0): test slots $15..$08; class of the
target selects 38:8FBF lo / 8FCF hi (0x70FBF/0x70FCF):

| class | handler | effect |
|---|---|---|
| 0 | 9021 | target `$056C` = shot `$0583`, shot continues |
| 1, 9, A, B, E, F | 9067 | target `$056C` = shot byte; shot deleted unless it kills (hp+1 < dmg: pierces) |
| 2, 6, 8 | 90D6 | deflected (shot loses its damage and bounces) |
| 3 | 90A2 | shield in front (hits from behind, or Power/class-5 shots, go through to 9067) |
| 4 | 9028 | special ($94 shots) |
| 5, 7, D | 9027 | intangible |
| C | 9119 | special |

Shot bytes: buster $11, half charge $11, full charge $13, Power $13/$14 (punch), Yamato $52,
Wind $62, Blizzard $72, Flame $84, Knight $A3, Tomahawk $B3 (headers of types 09-0F, 81-8E).

Death -> type $17 (30:81C7): `$03FC`=$FF (respawns later), `$0583`=0, anim 9 (explosion), 10
frames, then `CC54` on 30:8212 (weights $1F/$E0: ~12% drop), item from weights 30:8214-8218 =
24/95/32/88/16 -> types 30:8219-821D = $39 large life, $38 small life, $4A large weapon, $49 small
weapon, $37 1-up; the item is created in the same slot. All data (PRG 0x60212-0x6021D).
Boss hp/flash is different (3F:EF60, `$05DF` flash timer).

## 5. Platforms

Solid classes 2, 5, 9 (`$0583` = $20/$50/$90, damage nibble usually 0). 38:8F96: if x-overlap
>= y-overlap (vertical contact): player y velocity cleared, object `$056C`=$20, player Y+1 (keeps
contact), player pushed out vertically by `$EE`; else object `$056C`=$40 and the player is pushed
out horizontally by `$ED`. $20 is also set when the player bumps it from below, so stock riders
compare `$04CB` (player Y) < object Y to confirm "on top" (count bomb 30:8777).

**Carrying** (jet platform $A0, 29:8C8C): each frame `E60E` moves the platform (leaving the delta in
`$EB-$EE`), then if `$056C`==$20: `LDX #0 / JSR E4D3` moves the player by the same delta. No terrain
check on the player. `$056C` is from the previous frame's player pass (enemies run first). In C:
add the platform's 8.8 delta to `$049D/$0486/$046F` and `$04E2/$04CB/$04B4` of slot 0.

Stock rideables: count bombs $19/$21/$22/$23 (Blizzard; class 2; once stood on, 8+$38+$20
frames then explode into $25), jet platform $A0 (class 5, moving, carries), spike platform $A1
(toggles `$0583` $20/$00), pooker $2B (stages 3/7/10; `mm6_coop.c` treats it and $A0 as
carriers, hook 38:8FAD `mm6.coop.rider-touch` = the `STA $056C,y` of the vertical case), propeller platform $58 (class 9), flip platforms $34/$35, drop block
$8B (class 5), pressure block $6F, push block $CB. Stages with them: 0 count bombs, 1/8/12 flip,
2 spring + propeller, 5 jet + spike, 9 drop block, 10 pressure block, 11 spike + push block,
13 appearing blocks.

**Appearing block** $8F (31:9F2A), the MM2 Heat Man / Wily block analogue: list y byte = bits 4-6
start-delay index (timer 31:9FA8+i, repeat count 31:9FAD+i), bit 7 picks a Y table (pointer
31:9FB2/9FB3 + 2*bit7), low nibble = index into it -> real `$04CB`. Cycle: hidden + intangible
(`$03B7`=1, `$0583`=0) during the delay; then `$0583`=$50 (solid), anim $86, `$03B7`=0, sound $3B,
$78 frames; then hidden again for $B4 frames, repeat. hitbox $58 (8x8), CHR gfxset $68 (tiles
$E0-$EA), palette set $C1. For MM2 blocks the C type can do the same with any timing.

## 6. Sprite CHR, palettes, flicker

Sprite table $1000-$1FFF, 8x8 sprites. Stage start (3E:CDDC) loads gfxset $00 (tiles $00-$7F: Mega
Man, shots, HUD-like parts) and $01 ($80-$9F: items, explosions, common effects). **Enemy tiles
are $A0-$FF (PPU $1A00-$1FFF, 96 tiles)**: almost every enemy gfxset targets that range (a few
use $40-$7F). Loader: 3A:822F, when `$56` is 1-6 (page+1 ahead) or >= $F8 (current page) and
`$0680` != page, runs 3A:826F: for every list entry of that page (type != $80) it reads the gfxset
id at entry-4 in the AI bank (3E:CC67) and queues it with `CAA4` (deduplicated per call). Uploads
are queued while rendering (`$07F0-$07F7`, 1-4 tiles per NMI), so a page's enemies share $A0-$FF
with whatever is still on screen. `cyc_mod_chr_poke` from the 826F hook is immediate. gfxsets can
only read stock banks 0-63, so MM2 CHR must come from C.

Palettes: an enemy's header palette set (loaded when it spawns) writes sprite palettes 2 and 3
(buffer `$0379-$037B`, `$037D-$037F`; some bosses also palette 1). Palette 0 = Mega Man, palette 1
= items/shots (`0F 20 37` in Blizzard). The last enemy spawned wins, so a page should agree on its
colours. From C: write `$0360+i` and set `$46`=1 (fade level `$48` is applied by NMI).

Flicker (`3F:E1DD`): the draw order list `$07D9` is ascending on odd `$F3` frames and descending on
even ones (`$F3` = frame counter), so objects swap OAM priority every frame; there is no
per-scanline rotation inside an object. OAM fills from `$8C`; once 64 entries are used the rest
of that frame's objects are dropped. Objects with Y page != 0 or screen X < 4 are not drawn.
Sprite data format (framesets $8600/$8700, sprites $8000-$8300, coords $8400/$8500 in bank
`$0458`): see `MM6_INTRO_NOTES.md` section 3. Stock sprite banks: $20/$21 (types $00-$4F, $70-$7F),
$22/$23, $24/$25.

## 7. Verification (headless runs, Blizzard route + `2050 RIGHT`)

- Frame 2250: au_au $4D in slot $15 (list index 3, x $016F, y $93, AI bank $30, continuation
  $9C7D, sprite bank $20, hp 4, `$0583`=$13, hitbox $20) and count bomb $19 in slot $14 (index 4,
  `$0583`=$20, hitbox $17): the highest free slot first, header values as in section 2. Earlier
  page-0 entries with y $FA/$FB were spawned and deleted at once (Y >= $F8).
- QA pokes at frame 2260 created a slot $10 object of type $D2 with continuation $8000 bank $39
  (the idle stub), au_au's anim fields, `$0583`=$13, `$059A`=$20, hp 4:
  - on top of the player: next frame player hp $1B -> $18 (3 = `$0583`&$0F), `$A2`=$3C, slot 5 =
    type $07, object `$056C`=$30; the object kept running the stub (continuation $8003) and was
    drawn (screenshot).
  - 0x38 px in front of the player with B pressed: buster in slot 3 (`$0583`=$11, hitbox $14) hit it
    by frame 2270, was deleted, and the object's `$056C`=$11. Nothing subtracted hp: with the stub,
    damage is entirely up to the C hook, as planned.

## 8. Risks

- Enemies run before the player; contact flags in `$056C` are one frame old. C must ignore $20/$30/$40
  when treating `$056C` as damage.
- With the hook disabled (stock build, missing plugin), type T objects are harmless invisible idlers
  only if `$03B7` stays 1; with sprite fields set they would stand still and be unkillable.
- 39:8000 has no header bytes: if 826F is not hooked, its entry-4 read hits $7FFC (unverified value).
- Enemy slots are $08-$15 (14) shared with items, enemy shots and explosions; MM2 rooms with many
  enemies plus shots can starve spawning (stock skips silently).
- 96 enemy tiles per screen and two sprite palettes per page; MM2 stages with more need per-page
  CHR sets and palette sharing.
- New sprite banks for `$0458` must be even alias pairs (V, V+1), as for the boss intro.
- E9D3-style per-weapon reactions (`EB72`: e.g. Blizzard freeze, knockback) are not applied to C
  types unless reimplemented.
- `$0650` bits: if C wants an MM2 item never to respawn, set the bit for its `$03FC` index (3F:ED21 logic).

## 9. MM4 stages (crossover stages 16-23)

Framework: `src/mm6_enemies.c` (worker F); per-stage AIs `src/mm6_enemies4_<stage>.c`, Robot Masters
`src/mm6_boss4_<stage>.c`; data `tools/crossover/enemies/gen_enemy_data.py` -> `src/mm6_enemies_data.h`
(offsets only; tiles, sprites and stage data are read from the player's MM4 PRG at run time). The
programming notes for AI writers are the "MM4 stages" section at the top of `src/mm6_enemies_ai.h`.

- Stages 16-23 = MM4 0-7 (bright toad drill pharaoh ring dust dive skull). Kinds are per (stage, placed
  MM4 type), game 4; every descendant's anims (research `parent` and `parents`) are merged into the
  placed root kind; children are spawned as the parent's type. Sub-types the research never listed for a
  type (forms, splashes, puffs, blasts: Toad $19 $32-$35, $80 $A4 / $07 / $48 / $4A, Pharaoh $14,
  Dust $A7 $61/$62, Dive $91 $64/$65) come from `gen_mm4_extra_anims.py MM4.nes` ->
  `mm4_extra_anims.json` (offsets / tile numbers only), merged the same way. Lookup: `mm6_ai4_<stage>(type)` then `mm6_boss4_<stage>(type)`, first non-NULL
  wins, over all 16 files (so a shared type is written once, in its owner's file, below).
- Rooms = MM4 sections; spawn lists by MM4 screen (MM6 page via `mm6x4_layout(s)->screen[]/page_of[]`).
- Sprite banks: physical 347 + 2j / 348 + 2j, aliases $C0 + 2j / $C1 + 2j (MM4 stage j; `MM6X_MM4_ENEMIES`).
  Tiles come from the MM4 PRG (CHR-RAM game): JSON `tile` offsets include the 16-byte header, the
  generator subtracts it. Each room's kinds are coloured into $A0-$FF; when a room needs more than 96
  tiles (the boss rooms), the boss projectiles and the boss body anims share ids and `show_tiles()`
  re-uploads a frame's tiles whenever CHR-RAM differs. Still over 96 after grouping (ids shared by least
  clash; some frames may show wrong tiles for a frame): Pharaoh room 6 (+9, 105 tiles with the $12
  puff), Ring rooms 4 and 7 (+10, 106 tiles with the pillar's $62 debris).
- Sprite ids: a stage has at most 256. An MM4 kind's frame that repeats an earlier frame of the same
  kind (same pieces) shares its sprite id (`build_stage`, `same_frame`); the boss intro reads its ids
  through the frameset (`SID_OF`). Ring needed it after the pillar debris (259 ids before).
- Palettes: the room's sprite palettes 2-3 from MM4's section palette; BG palettes stay
  `mm6_crossover4.c`'s (its pal-anim programs may also write sprite rows, e.g. Toad's $87).
- Damage: MM4 hp ($7F immune), buster x shot power (charged 3), MM4 weapons via
  `mm6_weapons_mm4_damage(type, shot)` (W; a weak stub returning -1 is in `mm6_enemies.c`). Bosses: row
  `k_mm2_boss[16+s].dmg4[]` by `mm6_weapons_mm4_index()`, the MM6 weakness, 48 frames of invulnerability,
  fate 4 = MM6's death rings, victory and stage end. MM6's weapon-get screen is skipped while
  `mm6_bosses.c` `boss_weapon(k)` is 0 (W).
- Items: $C1 sub $1A / $1B / $1C / $1D / $1E / $1F -> MM6 items $39 / $38 / $4A / $49 / $37 / $1D.
  $C2 (adaptors, Balloon / Wire) are skipped: W's step.
- hp: `build_stage` sets MM3 and MM4 kinds' hp from the kind data (AIs need not set it).
- Checkpoint restart: MM6 makes slot 0 the teleport (type 3, bank $3B, $8DE2) and spawns the page's
  objects in that frame, placing the player only on the next. `en_player_placed()` is 0 until then; a
  fresh MM4 object spawned before it is hidden for that frame, so `en_player_pos` is never stale in AIs.
- Terrain probes (`en_fall4` / `en_walk4` / `solid4`): MM4's own rule, collision nibble bit0 (1 wall,
  3 spike, 7 Drill flood cell, 9 Dust block, C quicksand solid; 4 ladder top, 5 door not), except a
  switched cell (`mm6_crossover_cell_at`) or no MM4 data, where MM6's map decides.
- Boss init: `init_obj` clears phase / timer / aux / speeds only for the intro body in slot 8; other
  objects of the boss kind (children, role in `O_HP`) keep what the spawner set.
- Class `CLS_DEFLECT` ($2F, `mm6_enemies_ai.h`): shots bounce off, no player contact (the oneway hook
  38:8F96 returns 1 for it, `en_take_hits` / `en_boss_hits` ignore it). Skull Man's barrier uses it.
- Despawn: MM4 spawn flags bit3 = 48 px off screen allowed; $20-$23 two screens.
- QA: `MM6_MM4_IDLE=1` spawns the kinds without an AI, standing in their first anim (positions, tiles,
  palettes). Off by default: kinds without an AI are not spawned.
- Reference AIs: Met $50 (`mm6_enemies4_drill.c`), Toad Man (`mm6_boss4_toad.c`).

### Owners of shared MM4 types

A type in several stages (research JSONs `tools/crossover/mm4/mm4_stage*.json`, field `stages`) is
written once, in this file; the other stages use it through the global lookup.

| owner file | types |
|---|---|
| `mm6_enemies4_bright.c` | A7 (also dust) |
| `mm6_enemies4_toad.c` | 70 (also dive) |
| `mm6_enemies4_drill.c` | 50 Met (done), 56 (also dust) and 5C (dust): the Met routine 3B:$A558; 46 (also dust, dive) |
| `mm6_enemies4_pharaoh.c` | 10 (also drill, dust), 8E (also drill, skull) |
| `mm6_enemies4_ring.c` | 42 Eddie (also dust, dive, skull), A1 (also drill), B7 (also dive), 20-23 bridges (one routine) |
| `mm6_enemies4_dust.c` | 48 (also skull) |
| `mm6_enemies4_dive.c` | 6B and 6C (one routine, 3D:$AF2B) |
| framework (`mm6_enemies.c`) | 01, 80: platform placers; C1: items; B8: MM6's intro does it |
| W | C2 (adaptor / weapon items) |

All other types appear in one stage only and belong to that stage's file.

### Terrain gimmicks: what to call

Helpers (declared in `mm6_enemies_ai.h`): `en4_coll(stage, x, y)` raw MM4 collision nibble at a
world px; `en4_metatile(stage, mm4_screen, x16, y16, tiles[4], &pal)` any MM4 screen's metatile (also
screens not in the layout); `en_put_cell(x, y, tiles, pal)` draws a 16x16 cell (4 tiles + its
attribute quadrant) into the nametable that shows world px (x, y) now (graphics only); 
`en_push_player(stage, dx)` moves the player by dx (8.8, + = right) as far as walls allow, not during
knockback; `en4_placers_on(stage)`; `mm6_crossover_switch_at / _switch / _switch_group` and
`mm6x_group_on` (one-way cell switches; MM4 group 2 = Dust's blocks, 4 = Drill's flood cells).

- **Platform placers** (done, framework): $01 (Dive, flags $92) is an invisible solid object (class 5,
  nearest MM6 hitbox to its MM4 box) from its first frame; $80 sub $37 (Toad, flags $96 = inert) stays
  non-solid until Escaroo's AI calls `en4_placers_on(o->stage)` after his intro (MM4 clears their inert
  bit, 3D:A602). MM6's hitboxes are smaller than the MM4 boxes (Dive's is 36 x 244). Any other $80
  sub-type with frames (Dive whale $52's parts $7F / $81 / $83) is a drawn part: class 0, hidden until
  `en4_placers_on`, then shown in its anim (the list entry's sub-type, kept in `secondary`).
- **Toad's wind and currents** (done, `mm6_tick4_toad`): camera screen < 8 pushes the player left 0.50
  px/f; from screen 8 the MM4 collision at the player (y + 8) $80 / $A0 pushes right / left 0.50 px/f,
  $C0 adds $4C/256 to his y speed ($05C8.$05B1, + = down). MM4 skips the wind while he stands on a
  platform (none on those screens).
- **Pharaoh's quicksand** (partial, `mm6_tick4_pharaoh`): the cells stay solid (the stage step; MM6 has no
  sinking floor); the tick keeps MM4's slower walk (pushed back 0.50 px/f while he moves on a $C0 cell).
  The sink (yvel FF.DE) and the "behind the BG" look (weather_split_y $B8) need a player-physics hook in
  MM6's floor check: not done.
- **Escaroo** ($2B, Toad mid-boss; AI owner toad): his intro copies six 32x32 blocks (cols 5-7, rows 3-4
  of the visible screen: x 160-255, y 96-159) from MM4 screen $1C. Call, per 16x16 cell,
  `en4_metatile(o->stage, 0x1C, x16, y16, t, &pal)` then `en_put_cell(cam_x + x16 * 16, y16 * 16, t, pal)`
  (CAM_X is the camera). His body is BG tiles: the collision stays the stage's (air there), so his
  hurt box is the object's. After the intro: `en4_placers_on(o->stage)` and BG palettes 1-2 =
  (0F,20,32,13, 0F,13,29,19) into $0364-$036B, then `W(0x46, 1)`. Erase on death with `en_put_cell`
  of the screen's own cells (`mm6x4_cell(1, page, x16, y16, t, &pal)`).
- **Bright's lights-out** ($1C death -> $4C; $37 death -> $C8 -> bulb $38; AI owner bright): MM4 fades
  the BG palette by $10 every 5 frames ($0360-$036F, each colour minus $10, below $00 -> $0F; then
  `W(0x46, 1)`) and the bulb restores it. Keep the fade state in `en_stage_ram()` (16 bytes, zero on
  stage entry, savestated): e.g. byte 0 = fade level 0-4, byte 1 = frame counter, and darken by the
  level on every frame from the tick `mm6_tick4_bright` (the crossover4 pal-anim may rewrite rows it
  animates: apply the level after it, i.e. every frame, not once). Restore = level 0 (the next frames
  show `mm6_crossover4.c`'s palette).
- **Dive's water line** ($013E water_line_y; types $6B / $6C (3D:$AF2B) raise / lower it, and enemies
  clamp to it): done with the split layer (section 10). The drivers move the layer and keep the line
  in `en_stage_ram()` byte 5 (`DV_LINE`, `DIVE_LAYER_MOVES 1`); the drawn surface moves with it and the
  probe rule `dive_probe` makes every terrain probe above the line air (MM4 L_D61A), so the player's
  water physics follow it. Enemies clamp to `DV_LINE` (the $CF rider rides it).
- **Ring's bridges** ($20-$23, AI owner ring): NOT possible yet. The bridge metatiles $09 / $8C are
  solid, drawn cells (collision 1) in MM6 now: always there. MM4 erases and redraws them block by block.
  Needed in `mm6_crossover.c` (stage step): (1) `mm4_switch_kind`: stage 4, metatile $09 / $8C -> a new
  group 5 (133 such cells on screens 0-19: 6, 11, 8, 12, 5, -, 7, 16, 9 on 0-8, 14, 20, 16 on 14-16, 9 on
  19; one id per cell does not fit MM6's ids, so share ids by (picture, x16, y16) across pages, which
  only switches cells together on pages that are never on screen at once); (2)
  `mm6_crossover_unswitch(k, i)`: clear the $0340 bit and draw the cell back (the inverse of
  `mm6_crossover_switch`). The AI then walks the row with `mm6_crossover_switch_at(k, x, y, 5)` +
  `mm6_crossover_switch` to erase and `mm6_crossover_unswitch` to restore. MM4 also skips the crush
  check on stage 4.

### MM4 RNG, boss hp, sound mapping [G]

- **RNG** (`en_rng4(i)` / `en_rng4_mix(a, b, st)`, `mm6_enemies.c`): MM4's 32-bit LFSR $E4-$E7 (fixed
  $C4D9, run once a frame by the background task): carry = bit1($E4) ^ bit1($E5), then ROR $E4, $E5,
  $E6, $E7 in turn with the carry chained; seed $88 in $E4 when all four are 0 (MM4's power-on value).
  Stepped in `on_frame` before the stage tick on stages 16-23 only, not while MM6's attract demo runs
  ($067D). The AIs read it as MM4 does (`LDA $Ex / ADC $Ey [/ STA $Ez] / AND mask`):
  `en_rng4_mix(x - 0xE4, y - 0xE4, z - 0xE4 or -1) & mask`; L_B724 (the Robot Masters' pick) is
  `(E7 + E4 + E5) & 7`. The carry going into ADC / SBC is not modelled (taken as 0 / 1).
  State: $0670, $0683, $067E, $067F (`EN_RNG4_E4..E7`). Checked free: no absolute operand in MM6's PRG
  reads or writes $0670 or $0683; $067E/$067F are only the attract demo's timer / index (3E:C73F, used
  while $067D != 0, set up again by 3E:CF0C); no other mod uses them (grep of `src/`); a sentinel poked at
  frame 2500 was unchanged at 3999 in four stock stages (irq routes r1, r3, r5, r7).
  MM2 / MM3 AIs keep their own `rnd()`. Escaroo's death blasts (toad) still use `rnd()` for placement
  (MM4 uses the $3C spawner's fixed offsets there).
- **Boss hp 28**: MM6's bar (3E:CF4A / CFCA) draws hp >> 2 full tiles, one tile $81 + (hp & 3), then empty
  ones: it shows hp + 1 units, so $1B fills it (28 units) and $1C would draw an eighth tile over the next
  OAM. MM4 bosses keep MM4 hp - 1 in `O_HP` (start and fill $1B = 28 hp) and die when it goes negative
  (`en_boss_hits`), as MM2's; the fate-4 store writes $FF (empty bar). Code reading a boss's hp as MM4's
  adds 1 (Bright's tiers); "alive" tests are `!(hp & $80)`.
- **Sounds** (no ear needed): both drivers share the directory format at $8A40 (count, instrument
  pointer, big-endian sound pointers at $8A43); MM6's sound data sits in bank $36 at $C000+, MM4's in
  banks $1F / $1D; instruments are 1-based, 8 bytes; rate tables MM4 $8933, MM6 $893A. An MM4 sound is
  mapped to the MM6 sound with the same packets / instruments if there is one, otherwise to the one
  whose simulated per-frame channel envelope (volume and period per channel) is nearest. MM4 $28
  (multi-explosion) = MM6 $36 exactly; MM4 $26 = MM6 $35; MM4 $18 (rain: one frame of full-volume
  noise, period $0B) has no match: nearest is MM6 $53 (one full noise click, then 4 quieter frames at
  period 9).
- **Rain sound** (`mm6_wpn4_rain.c`): MM4 3E:DF5F queues $18 when $013A, decremented, is a multiple of
  8: 8 times for Rain Flush (60 frames), 15 for Toad Man's rain (120).

## 10. Split-screen BG layer (MM4 IRQ set pieces)

`src/mm6_layer4.h` / `src/mm6_layer4.c` (worker L). A second BG layer under its own scroll for MM4's
mid-frame (MMC3 IRQ) set pieces, drawn by **MM6's own NMI / IRQ split machinery**, no new 6502 code.
Used by Dive's water and whale, Dust's press and Ring's pillar. [S] The splits' scroll itself is
written by the mod at MM6's handler $03 through one small engine API, `cyc_mod_io_write` (see
"Mod-written splits" below): every split line is now clean.

### How it works
- **Nametable.** MM6 runs with horizontal mirroring; in a horizontal room ($FA bit 0 = 0) the stage
  is in CIRAM $000 (nametable $2000) and CIRAM $400 ($2800 / $2C00) is unused. The layer lives there.
  `Mm6x4Layer.screen` names an MM4 screen of the stage; it is built from the MM4 PRG at run time
  (bank $20 | stage: $B500 layout, $A900 32x32 blocks, $A500 metatiles, $A000-$A3FF tiles, $A400
  palette) and only the bytes that differ are uploaded (`cyc_mod_ciram_upload`).
- **Split RAM** (read by the NMI at 3E:C04C and the IRQ at 3E:C14C), written by the mod at frame_end,
  right before the NMI:
  - `$F8` = 2 selects nametable $2800 for the top part (`top`), else 0;
  - `$069C` = top part's y scroll (added to `$F9`, which must be 0);
  - `$0677` = first IRQ handler index, `$0672` = first IRQ line (latch), `$F4` = 1 (IRQ on).
  The NMI arms the MMC3 IRQ; each IRQ runs handler `$0676` (copied from `$0677`) and increments it.
- **MM6's handlers usable as a chain** (enum in the header). v = the PPU address the handler loads:
  bit 13 of $2xxx is fine y, so the line after it shows that row **+ 2 px** (MM4's handlers do the
  same: `$21E0`, `$2300`, `$2880` all give fine y 2). "+x" = camera x restored from the next line.

  | enum | index | does | next |
  |---|---|---|---|
  | `MM6_IRQ_B_ROW7` | $01 | v $28E0: layer row 7 (+2), coarse x 0; next latch $0673; $0674 = $8D - $0673 | $02 at +$0673+1 lines |
  | `MM6_IRQ_A_ROW7` | $02 | v $20E0: stage row 7 (+2) +x; runs the sound driver | $03 at +$0674+1 lines |
  | `MM6_IRQ_A_ROW24` | $03 | v $2300: stage row 24 (+2) +x | end |
  | `MM6_IRQ_A_ROW23` | $12 | v $22E0: stage row 23 (+2) +x | end |
  | `MM6_IRQ_A_ROW15` | $15 | (centaur_2) v $21E0: stage row 15 (+2) +x; runs the sound driver | end |

  The rows are fixed: a handler cannot show an arbitrary row. Chain 1-2-3 (Blizzard Man's) puts its
  third IRQ at first line + $8F regardless of $0673.
- **[R] Any row below a moving split: two fields and one hook.** `row` draws the MM4 screen shifted
  by whole tile rows on the layer (MM4 row r at layer row r + row; keep it even so the attribute
  quadrants stay aligned), so handler $01's fixed "layer row 7 + 2" can be any MM4 row (row 3 - row).
  `next` sets $01's latch to the next IRQ (`$0673`; the next IRQ comes next + 1 lines later), and
  `irq2` (hook `mm6.x4.layer-irq`, 3E:C104 = the IRQ's handler dispatch `LDA $0676`) makes that
  second IRQ run any handler instead of $02: e.g. $03 at line 190 = MM4's $BE (stage row 24 + 2), or
  $12 at 184. So: first line = split - (row offset arithmetic), second line fixed. `head_rows` /
  `head` take the screen's first tile rows from another MM4 screen (Ring's ceiling, below).
  Timing used (checked by screenshot): handler $01 at line L shows layer px 58 on line L + 2; $03 /
  $12 at line L show stage px 194 / 186 on line L + 2 (MM4's own $2880 at split S: px 34 on line S + 1).
- **Why not a raster split in the engine:** the runner has two PPU paths (dot-level LLE and the
  native HLE renderer) and the IRQ timing lives in both; a "scroll change at line N" call would be
  neither small nor general, and RAM-side tricks (MM6 handlers $08 / $09 take their address from
  $05C9 / $05E0) collide with object RAM (shot slot 1). Remapping MM6's own handler index costs one
  hook and no engine change; every pixel is still drawn by MM6's own handlers.
- **[S] The coarse-x line was hardware, not the engine.** MM6's row handlers write `$2006` twice
  (v = $2xE0 / $2x00: coarse x 0), then `$2005` = $F7 twice. Counted from the IRQ (MMC3 edge at
  dot ~260 of line $0672 - 1): entry 7 + pushes 13 + `$E000/$E001` 8 + JSR 6 + dispatch 27 + delay
  (LDX #3, JSR $C163, 5 NOPs) 38 + the writes 12 = ~111 cycles, so the second `$2006` lands near
  dot 252-270 of line $0672, the `$2005` x write ~20 dots later. Whether before or after dot 257,
  the horizontal copy takes t's coarse x, which the `$2006` writes just set to 0 (the `$2005`
  comes after the copy): the next line shows coarse x 0 with the new fine x, on a console too.
  The engine shows exactly that (per-line v / fine x from `cyc_frame_lines()`, `MM6_LAYER_TRACE`
  below: in Dust's press line 194 had coarse x 0, line 195 the camera x). MM4's own handlers write
  the coarse x into `$2006` (`$C1E9`: `$23` / x >> 3), so it is a property of MM6's handlers only.
- **[S] Mod-written splits** (the fix; `nsplit` / `split[]` in the API). Engine API
  `cyc_mod_io_write(addr, value)` (nesrecomp `cyc_mod.h`, `.log` in `cyc_mod.log`): a store to a
  PPU (`$2000-$3FFF`) or cartridge (`$8000-$FFFF`) register made as the CPU's own store, one write
  cycle through `hw_cycle_start` / `hw_write` / `hw_cycle_finish` (the path `cpu_write()` takes),
  so the native, HLE and LLE PPUs and the mapper see it at that cycle; it is machine state only
  (savestates, rewind, replay need nothing). Use: every IRQ of the chain runs MM6's handler $03
  (its delay puts the writes in hblank), with two hooks:
  - `mm6.x4.layer-irq` (3E:C104, dispatch): split i = `$0676` - 3; writes the next split's latch
    (`$C000` = next line - line - 1) before this line's counter clock reloads it, sets `$0676` = 3.
  - `mm6.x4.layer-v` (3E:C1EF, handler $03 right after its `$2006` writes, the one new hook):
    `$2006` = nametable << 2, `$2005` = y, `$2005` = x, `$2006` = (y & $38) << 2 | x >> 3 (the
    standard mid-frame sequence: any nametable, any pixel row incl. fine y 4-7, any x; t -> v at
    the last write, ~dot 264-285, after dot 257 and before the next line's fetches at 321), then
    `$E000` for the last split; handled (returns to the IRQ exit, `$0676` = 3 + i so its INC gives
    the next index). The chain's sound: no handler runs the driver, so the NMI does (`snd` forced 0).
  - Calibrated with the trace: `$0672` = first line - 1 shows the written row on that line exactly.
  - The camera x (`cam = 1`) is `$06A7` (the x the NMI applied, `$F7` + `$069D`), as MM4 uses its
    applied scroll: no 1-2 px tear against the top part while scrolling (MM6's handlers use `$F7`).
- **Sound.** The NMI runs the sound driver only when `$F4` = 0 or `$0672` >= $70; below that MM6
  expects a handler to run it. Set `snd = 1` when a handler in your chain runs it ($02, $15): hook
  `mm6.x4.layer-sound` (3E:C0A9) then makes the NMI skip it (no double tempo). With a first line >= $70
  and a chain that does not run it (e.g. $03 alone at $C0), `snd = 0`: the NMI runs it.
- **Collision.** Hook `mm6.x4.layer-probe` (3E:DA11, MM6's terrain probe 3E:D9CD at `LDA $F4`): while
  a layer is shown it clears `$F4` (stage slot 0 is Blizzard Man's: with `$F4` set MM6 would apply
  his split offset `$067B` to probes at y $38-$BF and report air at $38-$3F + `$067B`) and calls the
  stage's probe rule with every probe (player, shots, MM6 objects).
- **When.** A request is valid for one frame. It is applied only when: the crossover stage k is
  current, `$51` = 0 (stage slot 0), `$FA` bit 0 = 0, `$F9` = 0. The second frame in a row nobody
  asks (room change, death, owner gone; at once when paused) MM6's values are put back to "no
  split" (only those still ours). [R] One missing request is kept: frame_end runs every video frame,
  and in a lag frame (MM6's logic still running when the NMI comes) no AI has asked yet; dropping it
  there blanked the layer for one frame (seen with the pillar while shooting). The pause screen
  saves / restores `$F8` itself and the layer comes back on the next frame.
- **State.** RAM + savestate records `"mm6.layer4"` (request + what was written) and [R]
  `"mm6.layer4r"` (row / irq2 / next / head, the applied irq2, the lag counter) and [S]
  `"mm6.layer4s"` (the splits asked / applied, the split in flight between the two hooks); the layer
  nametable is CIRAM. A savestate taken mid-layer reloads frame-exact (verified, screenshots and RAM
  identical; [S] again with the splits: Dust's press moving, Ring's pillar bobbing, 39 frames each).
- **[S] Debug.** `MM6_LAYER_TRACE=1`: per applied frame, v / fine x of the lines around each split
  (from `cyc_frame_lines()`, the picture just drawn: `line:ntN yPX xPX`), and why a frame was not
  applied. `MM6_LAYER_OFF=1`: never apply (A/B pixel checks from one savestate: the lines below a
  split must equal the unsplit picture).

### API (`#include "mm6_layer4.h"`)
```c
typedef struct {
    uint8_t top;     /* 1: nametable $2800 (the layer) above the first IRQ, 0: the stage's */
    uint8_t y;       /* top part's y scroll ($069C); with top: lines 0..239-y show layer rows y..239,
                        then the stage's rows 0.. (pushed down by 240 - y), as MM4 modes 4 / 5 */
    uint8_t irq;     /* first handler, MM6_IRQ_* */
    uint8_t line;    /* first IRQ line ($0672) */
    uint8_t snd;     /* 1: a handler in the chain runs the sound driver */
    int16_t screen;  /* MM4 screen of this stage drawn into the layer nametable, -1 = leave it */
    /* [R] optional, 0 = unused: */
    int8_t row;         /* MM4 row r drawn at layer row r + row (keep even) */
    uint8_t irq2;       /* handler of the SECOND IRQ instead of irq + 1 (hook mm6.x4.layer-irq) */
    uint8_t next;       /* $01's latch to the next IRQ ($0673; $02's $0674) */
    uint8_t head_rows;  /* the screen's tile rows 0..head_rows-1 from MM4 screen head */
    uint8_t head;
    /* [S] mod-written splits: nsplit > 0 replaces irq / line / irq2 / next / snd */
    uint8_t nsplit;                    /* 0..MM6X4_SPLITS (3) */
    Mm6x4Split split[MM6X4_SPLITS];
} Mm6x4Layer;
typedef struct {     /* [S] from screen line `line` (3..238, >= previous + 2) on: */
    uint8_t line;
    uint8_t layer;   /* 1: the layer nametable ($2800), 0: the stage's ($2000) */
    uint8_t y;       /* its pixel row shown on `line` (0-239; y + 1 on the next line ...) */
    uint8_t cam;     /* 1: x = the applied camera x ($06A7), 0: x below */
    uint8_t x;
} Mm6x4Split;
void mm6x4_layer(int k, const Mm6x4Layer *l);         /* call EVERY frame from the owner's AI */
typedef int (*Mm6x4LayerProbe)(int x, int y);         /* x = room x, y = 0-239: -1 = air, else the y to look up */
void mm6x4_layer_probe(int k, Mm6x4LayerProbe fn);    /* once or every frame (a pointer, not state) */
int  mm6x4_layer_shown(void);                         /* 1 while applied */
```
Limits: one layer at a time; one chain per frame (at most 3 splits, 2 lines apart); the top part's x
is the camera's (it wraps inside the 256-px layer nametable, horizontal mirroring), a split's x is
its own (`cam` / `x`); keep the layer's own state (y, timers) in `en_stage_ram()` / RAM, not in C
statics; the probe rule must read only RAM. Hooks: `mm6.x4.layer-probe`, `mm6.x4.layer-sound`, [R]
`mm6.x4.layer-irq` and [S] `mm6.x4.layer-v` (all shared). [S] All four set pieces use splits; the
MM6-handler mode (`irq` / `irq2` / `next`, `row`, `head`) still works but nothing uses it. Gone with
the splits: the coarse-x line, the fixed rows / "+2 px" of MM6's handlers, `row` (any layer row at
any line), Ring's band and head rows, the whale's 8 + 25 lines off MM4's mapping. Left: lines
238-239 under a split that shows px >= 240 read the attribute table, exactly as MM4 (Ring: from
line 192 px 194 = MM4's $2300).

### Example: Dive's water (MM4 game mode 5, split $78; `mm6_enemies4_dive.c`)
```c
/* driver AI, every frame: r = en_stage_ram(); y moves 0.5 px/f, wraps at 240 */
Mm6x4Layer l = {.top = r[DV_Y] != 0, .y = r[DV_Y], .screen = 0x1E,
                .nsplit = 1, .split = {{.line = 122, .layer = 0, .y = 122, .cam = 1}}};
mm6x4_layer(o->stage, &l);
/* tick, every frame */
static int dive_probe(int x, int y) { return r[DV_ON] && y < r[DV_LINE] ? -1 : y; }  /* MM4 L_D61A */
mm6x4_layer_probe(DIVE_STAGE, dive_probe);
```
The top shows screen $1E (sky) for 240 - y lines, then the stage's own rows 0.. (its drawn waves)
pushed down to the surface; from line 122 the stage's own rows (y 122 on line 122) at the camera x.
[S] Verified: with the camera at x 5-8 and 83-86 the lines 122-239 equal the unsplit picture
(`MM6_LAYER_OFF` from the same savestate); before, line 122 had coarse x 0 (handler $15).

### Dust's press ($5E, MM4 game mode 4, split $C0; `mm6_enemies4_dust.c`): done [D]
- Where: section 3 = MM4 screens 12-16 (MM6 pages 12-16, one horizontal room); the driver is
  spawned on screen 12 and shadows the player's x. The "press" is the stage itself: its rows 0-95
  (pillars, ceiling; screen 15 / 16 have a lower step at rows 96-127) and the breakable blocks (rows
  96-191) are pushed down by `$013E` = 240 - Y; screen $18 (solid wall) fills the top; from line $C1
  the stage's own floor (row 24 + 2) stays put. Y: 0 -> $B0 -> 0 at 0.5 px/f, reversing every 128
  frames (0..64 px down).
- Picture: `top = Y != 0`, `y = Y`, `screen = 0x18`, [S] one split `{line 194, stage, y 194, cam}`:
  the floor at its own rows from line 194. [S] Verified at camera x $E5-$E8 (fine x 5 / 7 / 0): lines
  194-239 equal the unsplit picture; before (handler $03 at $C1), line 194 showed coarse x 0.
- Collision: option (b) was not needed. MM4 (fixed L_D552 / L_D3FD) looks every probe up at
  y - `$013E` and forces "solid" for empty probes at screen y >= $C0; here `dust_probe` remaps y < $C0
  to y - line (a probe above the press wraps to the stage's rows 12-15 = solid, as MM4's 8-bit
  wrap) and leaves y >= $C0 alone (the floor rows are solid except screen 12's entry ladder, which
  MM4 exempts). A player standing on a block rides it up and down (MM6's own snap works on the remapped
  y). Shots breaking blocks (`dust_blocks`, crossover4) go through the same rule: `mm6x4_layer_y()`.
- Crush (3A:$8058 -> L_8243): the player (not in knockback / dead) with y < $B5 ($B7 sliding, MM6
  slide = hitbox $03) whose h$3E points (x, y - 4), (x, y + 4) (sliding h$3F: (x, y + 5)) are solid
  in the shifted stage dies (`$03E5` = $80). MM6 itself also kills a player embedded in a wall (a
  probe at (x, y - 5)), which fires at about the same depth.
- Stage RAM bytes `DU_*` (on, Y, sub, dir, timer, line, slot); off outside pages 12-16.

### Ring's pillar ($24-$26, MM4 game mode 1, split at boss y - 36; `mm6_enemies4_ring.c`): done [R]
- MM4's chain: at the split S, v = $2880 (screen $1A redrawn into nametable $2000, row 4 + 2) at x
  `$5E` = 0, then at line $BE v = $2300 (stage row 24 + 2). The top part is the room's own screen (5
  or $0B: the camera's nametable), the machine and pillar are **below** the split.
- Here [S]: `screen = 0x1A` (row 0), two splits `{S + 1, layer, y 34, x 0}`, `{192, stage, y 194,
  x 0}`: MM4's own mapping (line S + 1 px 34 = row 4 + 2; from line 192 stage px 194). The room's
  screen above is untouched, so the old band (`row = 4`: the 8 lines S - 7..S from the layer, the
  ceiling of screen $0B copied in as head rows, 1 px short at S = 32, 1-3 lines wrong at S 33-38)
  is gone. Verified on screen $0B over the whole fight (44 shots, 2800-4950, intro / bob / rises):
  every line 0..S equals the unsplit picture; the trace shows nt2 px 34 on line S + 1 every frame.
- S stays 33..184 in the whole fight (MM4 does not move the split during the drop), so no wrap case.
- Pieces: intro (player frozen, 16-frame redraw wait, rise 0.5 px/f, drop sub $5B, palette $A59D on
  BG palette 0 via `mm6x4_bg_row`, the $80 sub $0D part woken with `en4_placers_on`, bob), fight
  (minions $25 at anim phases 6 / 8, at most 2), five $26 segments (class 5, 20 x 20, invisible; the
  boss scans shot slots 1-3: $A5B5[weapon], +1 for a full charge, 2 -> break shown by a $24 child
  with anim $17, then recycle / raise as 3D:$A4DE / $A525), boss hp 16 (MM4 weapon table), death =
  transform $4B (everything removed, five blasts at the $3C offsets, the layer goes). A segment's true
  y (it can sit below the screen) is kept in its y speed (MM6 deletes objects at y >= $F8).

### Dive's whale ($52, MM4 game mode 2; `mm6_enemies4_dive.c`): drift done [R]
- MM4: v $2100 (row 8 + 2, x 0) at S = y - $2D, then at line $A0 v $2280 (row 20 + 2) + scroll; the
  body is BG of the room's own screen (7 / $11) in BG palettes 2-3 (set at the fight start).
- Here [S]: `screen` = the room's MM4 screen (row 0), two splits `{S + 1, layer, y 66, x 0}` (MM4's
  $2100 = row 8 + 2; above line 3 clamped with y moved along) and `{162, stage, y 162, cam}` (MM4's
  $2280 after the IRQ at $A0 + 1): MM4's mapping on every line (before: lines S + 1..S + 8 and
  161..185 differed, water).
  The boss drifts 0.125 px/f, reversing every 128 frames (not during a big attack's cooldown while the
  player's x < $80), its $80 parts take its y. Collision stays the stage's, as MM4's.

## 11. MM5 stages (crossover stages 24-31) [F]

Framework: `src/mm6_enemies.c` (worker F); per-stage AIs `src/mm6_enemies5_<stage>.c`, Robot Masters
`src/mm6_boss5_<stage>.c` (stage = gravity wave stone gyro star charge napalm crystal = MM5 stage 0-7);
data `gen_enemy_data.py` -> `src/mm6_enemies_data.h` (offsets only; tiles from the player's MM5 CHR-ROM,
everything else from its PRG, at run time via `en_mm5()` = 256 KB PRG then 256 KB CHR, no header). The
programming notes for AI writers are the "MM5 stages" section at the top of `src/mm6_enemies_ai.h`.
MM5 runs MM4's engine at other addresses, so section 9 applies, with these differences:

- Kinds: per (stage, placed MM5 type), game 5, from both research JSONs (`tools/crossover/mm5/
  mm5_stage0-3.json`, `mm5_stage4-7.json`, global type ids, anims unioned); every descendant's anims
  (`parent` / `parents`) merged into the placed root kind by MM5 anim id (= MM5 sub-type). Anim ids are
  per anim bank, so a child's id can clash with the parent's: the generator keeps the parent's and says
  so (Stone $63/$8C/$01 anim $42, $BD/$5E $92; Charge and Napalm $33/$01 $42). Anims the research
  leaves out come from `mm5_extra_anims.json` (made by `gen_mm5_extra_anims.py MM5_ROM`: positions,
  timings, tile offsets only; add a row to its EXTRA list for another one) and are merged into the
  root kind the same way: Wave $44 <- $B5 (the Octoper's shot, type $4E), Crystal $13 <- $29 (the
  bomber's flight after the drop) and $2A (its drop effect, type $01). Lookup:
  `mm6_ai5_<stage>(type)` then `mm6_boss5_<stage>(type)` over all 16 files, then the framework (B6
  plates), first non-NULL wins. Kinds without an AI are not spawned; `MM6_MM5_IDLE=1` shows them
  standing in their first anim (QA: positions, tiles, palettes).
- Not kinds: B3 (the boss intro shell: MM6's intro object does it), B6 items other than the plates
  (mapped to MM6 items, below).
- Rooms = MM5 rooms; spawn lists by MM5 screen; the MM6 page is found by scanning
  `mm6x5_layout(s)->screen[]` (screens go up to 95, so no page_of[]). Screens the layout drops (Wave's
  jet-ski runs: screens 20-34 and 42-62, Stone's two) have no page: their objects never spawn.
- Sprite banks: physical 466 + 2j / 467 + 2j (`MM6X_MM5_ENEMIES`), aliases $C0 + 2j / $C1 + 2j shared
  with MM4's enemies: `mm6_enemies_choose(k)` (called from `mm6_crossover_choose`: stage entry and
  savestate load) points $C0-$CF at MM4's or MM5's banks. Tested MM4 (Toad beaten) -> MM5 (Stone) and
  MM5 (Charge beaten) -> MM4 (Drill) in one process, and an MM5 savestate loaded into a fresh process.
- Tiles: JSON `tile` offsets include the 16-byte header (the generator subtracts it). Rooms over 96
  tiles: ids are shared by tiles used only in different big anims (> 8 tiles) of the same owner, and
  anims over 32 tiles share frame by frame when the type is placed at most once in the room (or is the
  boss); `show_tiles()` re-uploads a frame's tiles when shown. Still over 96 on screen at once (some
  frames may show wrong tiles): Star room 3 (100), Charge room 5 (144: kinds 04 1D 33 41), Charge room 6
  (117: 59), Napalm room 8 (119: 59 B6), Napalm room 12 (101: 24 33). The generator prints the list.
- Palettes: sprite rows 2-3 come from MM5's room palette records (`mm6_crossover5.c`); row 1 is MM6's.
- Damage (`en_take_hits`, game 5; MM5 1C:809D): buster table nonzero = 1, full charge 3, 0 = tink; MM5
  weapons `mm6_weapons_mm5_damage(type, shot)` (W) & $7F; other weapons their own damage. Bit 7 with
  Water Wave (1) / Star Crash (9) (MM5 1C:80B5) = deleted outright before anything else (shield class,
  stun, hp $7F included): fate 2 (no explosion, no drop), checked by `en_take_hits` on `kd->type` only.
  A child spawned as its parent's kind (or a boss projectile) has its own MM5 type: its AI checks it
  itself with `src/mm6_enemies5_shots.h` (shared by every MM5 AI file): `wiped5(o, type)` (Water/Star
  hit with the type's bit 7 -> fate 2, before shield / stun / hp) and `class5(o, type, contact)` for
  states whose shape has bit 6 clear: `wpn_hit` writes no inbox for the shield classes, so while
  Water/Star is selected such an object takes class 1 with hp 0 (9067 then lets the wave go on, as
  MM5's does); else MM5's other rule (1C:809D): the selected weapon's entry (the buster's for non-MM5
  weapons) & $7F zero = the shot passes (class D), nonzero = tink (class 6). Shootable children (shape
  bit 6 set) use the file's `hits5`, which checks `wash5(type)` first. Placed MM5 types with bit-7
  entries: only $26 (falling crystal); children / projectiles, all done: $2C $51 $55 (Stone file),
  $55 (Gyro, Napalm, Charge files), $58 $61 (Gravity), $37 $9B (Wave), $3C $3F $9D (Star), $2D
  (Crystal), bosses' $6A $6C $6F $80 $82 $84 $85 $87 $8A $8B and Star Man's shield $8E (shape bit 6
  set: tinks, class 1 only while Water Wave is selected). After a hit, 8 frames of stun in which hits do
  nothing (`EN5_STUN`, O_FLAGS bits 2-3). hp $7F = immune. Enemies have their real MM5 hp (set by the
  framework). Gravity Hold kills (`mm6_weapons_mm5_gravity_kill(slot)`): `en_take_hits` returns 2 and
  gives the object phase `EN5_FALL_UP` ($FF, reserved): it then falls up off the screen without its AI.
- Contact damage above 15 (MM5 $40, Napalm's BG-layer enemy: 28): the generic `mm6.enemy.hurt` hook
  puts the kind's full contact into $04, as for MM4.
- Spawning: MM5 enemies always respawn (no killed flags); items and plates set killed flags. Despawn:
  48 px margin with spawn flags bit 3 (MM5's fixed $DFC3), never for $4A, $4B, $78, $AB, $BA.
- RNG: MM5's RNG is MM4's LFSR (fixed $DB49, the same bit1 ^ bit1 feedback and ROR chain, seed $88 at
  power-on), so `en_rng4` / `en_rng4_mix` serve; MM5's "$E6 - $E4" (SBC, carry set) is
  `(uint8_t)(en_rng4(2) - en_rng4(0))`. It is stepped once per frame on stages 24-31 (not during the demo).
- Items: B6 sub $72 / $73 (E- / M-tank) -> MM6 $1D, $74 / $75 health -> $39 / $38, $76 / $77 weapon
  energy -> $4A / $49, $78 1-UP -> $37. Beat plates $79-$80 (stage j's letter) are framework kind B6
  (`plate5`): touched within 16 x 20 -> `mm6_weapons_mm5_letter(j)` (W plays the sound), deleted;
  not spawned once `mm6_weapons_mm5_has_letter(j)`.
- Robot Masters: row `k_mm2_boss[24 + s]` (body type, intro anim, land_y probe = 192 - land_y, weakness:
  the MM6 stand-in of MM5's best weapon, `dmg5[13]` by MM5 weapon id 0-12: buster, water, gyro, crystal,
  napalm, arrow, stone, gravity, charge, star, coil, jet, beat). `en_boss_hits` (stage >= 24): buster 1
  / 3, MM5 weapons by dmg5[`mm6_weapons_mm5_index()`], 48 frames of invulnerability, O_HP = hp - 1 (bar
  28 = $1B), death when negative: fate 4 = MM6's death rings, victory, teleport, the weapon get when
  `mm6_bosses.c` `boss_weapon(k)` is nonzero (W; 0 for k 24-31 until then: skipped) and the stage end.
  `mm6_crossover.c` sets v[16..23] (boss type, probe) for k >= 24 as for MM4.
- Reference AIs: hard hat $50 (`mm6_enemies5_stone.c`: hides, opens, fires 3 shots, bursts into 3
  fragments when shot open), Charge Man $6B (`mm6_boss5_charge.c`: stand / charge / walk / coal summon,
  carrier and coals; beaten -> stage end). Children are spawned as the parent's type and told apart
  by phase | $80.

### Owners of shared MM5 types

A type in several stages (research JSONs, field `stages`) is written once, in its owner's file (the
lowest stage); the other stages get it through the global lookup. A child goes with its parent.

| owner file | types |
|---|---|
| `mm6_enemies5_gravity.c` | 20 big jumper (also gyro, napalm, crystal), 23 swinging arm (also wave), 60 pop-up shooter (also star), 66 bobbing diver (also gyro) |
| `mm6_enemies5_wave.c` | 3D surface crawler (also gyro), 64 shot-reactive turret (also gyro) |
| `mm6_enemies5_stone.c` | 50 hard hat (done), 17 floor roller (also charge, crystal), 22 Eddie (also napalm, crystal), 2B cannon + 2C its shot (also gyro), 2E diagonal / drop lift (also gyro, crystal), 53 rising walker (also napalm, crystal), 56 dormant homing pod (also charge, napalm), 68 homing flier (also gyro, charge) |
| `mm6_enemies5_gyro.c` | 54 flier with spread (also star), 5D walker launcher (also charge) |
| `mm6_enemies5_star.c` | 24 invisible bubble spawner (also napalm), 5A wall-burst roller (also napalm) |
| `mm6_enemies5_charge.c` | 33 catapult (also napalm), 59 missile heavy (also napalm) |
| framework (`mm6_enemies.c`) | B6: items and Beat plates; B3: MM6's intro does it |

All other types appear in one stage only and belong to that stage's file.

### Set pieces: what to call

Stage-wide state goes in `en_stage_ram()` bytes 0-14 (byte 15 is the gravity flag); per-frame work goes
in `mm6_tick5_<stage>()` (called every frame while the stage is in play). Platform objects use class 5
(solid) or `CLS_ONEWAY`, as in MM4.

- **Riding (all lifts, the train, bobbing platforms):** `en_rider(o)` = 1 while the player stands on this
  object (call it before `en_take_hits` / `en_oneway`, which clear the inbox); `en_carry(o, on, x0, y0)`
  moves him by the object's move since (x0, y0) (1/256 px; keep the position from before your move),
  with MM6's wall check on x.
- **Gravity flip (Gravity Man):** `en5_flipped()` / `en5_set_flipped(f)` are the stage-wide flag (MM5
  $AF), cleared on stage entry and restart. Zones $06-$08 set it while the player stands in them
  (`mm6_enemies5_gravity.c` should write them as invisible objects calling `en5_set_flipped`), Gravity
  Man's own flip too. Objects: `en_fall5(o, foot, head, xs, n)` = `en_fall4` when `!o->up`, else
  gravity toward the ceiling (cap 7) and landing on it; set `o->up` to the side the object is on.
  Sprites: MM6's O_FLAGS bit 7 mirrors the whole frame vertically (3F:E391: y = y - 8 - dy, as MM5's
  $F8 - dy), so flipped objects of any height draw right with their normal framesets. The PLAYER's
  inverted physics are `src/mm6_gravity5.c` (B1): MM6's player mover mirrored while `en5_flipped()`,
  ceiling landing, sprite flip, scroll up below y $0B, leaving the top = pit death (12 hooks
  `mm6.grav5.*` in game.toml). Not mirrored: standing on class-5 objects or Rush while flipped,
  ladders (disabled while flipped), the jet forms; MM6 still scrolls down at y >= $E3.
- **Split bands (Wave's jet-ski parallax, Gyro's lift A, Star's water bob, Charge's train parallax,
  Napalm's BG-layer enemy band):** `mm6_layer4.h` now takes k 24-31 (`[F5]`): `mm6x4_layer(k, &l)` with
  `l.screen` an MM5 screen (0-95) drawn from MM5's stage bank; `mm6x4_layer_probe(k, fn)` for the
  collision rule; `mm6x5_frame` runs `mm6x4_layer_frame(k)`. Ask every frame from the owner's AI as in
  section 10.
  `l.topx` / `l.top_x` set the top band's x through the NMI ($069D, as MM5's NMI does) instead of an
  early split. Mod-written chains no longer lose frames: `on_sound` (3E:C0A9) lets the split IRQs
  interrupt the NMI's sound-driver tail while a mod chain is shown (they touch only PPU and MMC3 IRQ
  registers); `MM6_LAYER_TRACE=1` prints "MISS frame N" for a frame that did not show its splits.
- **BG palette rows from an AI:** `mm6x5_bg_row(k, row, c[3])` (`mm6_crossover5.h`) sets colours 1-3
  of a BG row in the stage's palette record and stops that row's palette animation; `c = NULL` puts
  the room's own colours back. Used by Wave's Octoper and Napalm's drill.
- **Wave:** spouts ($27) are an ordinary object (rise when the player is within 32 x 24, not
  shootable). The jet-ski run is compressed by 36 screens (the layout repeats one screen); a jet-ski
  set piece needs the player state (MM5 state 4: x += 3 / f, camera 3 px / f) and the parallax band;
  enemies on the dropped screens do not spawn (respawn them from a tick if wanted).
- **Gyro:** lift A ($0A, a BG scroll at up to 4 px / f with a static strip below) = a split band; lift B
  ($0B, solid, 0.5 px / f up across screens) = a class-5 object with `en_rider` / `en_carry`.
- **Charge:** train parallax ($41) = split bands; rumble = a `mm6_tick5_charge` counter (20 / 80
  frames, MM6 sounds) shaking with a 1 px band; the drop into the train ($04) is a player state (fade,
  palette) for the set-piece worker.
- **Napalm:** the BG-layer enemy ($40, IRQ band at line $90, 46 lines) = `mm6x4_layer` with the enemy
  drawn as BG, a solid type-$01 part for collision (class 5), contact 28 (hook above).
- **Crystal:** falling crystals ($26) = ordinary objects (reset to y $30, `en_gravity4`, delays 10 / 60
  / 120 / 10 frames from `en_rng4`).
- **Star:** whole-stage water physics is done (`mm6_crossover5.c`: player gravity 1 frame in 3); the
  water bob ($09, screen 17: BG above line $9F offset by the bob, 0.5 px / f, reversing every 128
  frames) = a split band plus `en_carry` for platforms $48 / catapults $3E (they add -bob to their y).
