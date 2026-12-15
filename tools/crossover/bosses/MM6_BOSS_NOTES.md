# MM6 Robot Master boss fight: internals for MM2 bosses in converted stages

Sources: `mm6-rl` (addresses from its `; $BBAAAA` comments; boss code is in `bank30_31.asm` 31:9890-9B26,
fixed-bank code in `bank38_3F.asm`), lsmmega `constants/objects.asm` (type names), the USA ROM, and
headless runs of the stock game (section 8). Conventions as in `../enemies/MM6_OBJECT_NOTES.md` (read
that first): `BB:AAAA`, PRG offset = bank*$2000 + (addr & $1FFF), slot arrays at `$03A0 + slot`.
"Verified" = seen in RAM/screenshots; everything else is from reading code.

**Summary.** A Robot Master is not in the stage's object list. The boss room is a *scroll object*
whose config has an init routine (3F:F946) that runs as a coroutine in slot $16 and drives the
whole fight: boss music + walk-in, spawn the intro object $93 ("boss_out") in **slot 8**, wait until
slot 8 is empty, then victory, defeat bit, teleport, `$F0`=1. Doors are BG tiles drawn by the
previous rooms' scroll configs (frame routine 3E:D441). The boss AI itself is per-boss code in bank
$31 that calls a shared per-frame yield **31:997D** (flash timer `$0640`, per-weapon table
31:9A35/9A3D) and dies through **3F:ED3E** (explosion rings) + `JMP E456`.
`3F:EF60` / `$05DF` / `EAB3` are NOT used by Robot Masters (EF60 is the fortress-boss handler, EAB3
the generic enemy weakness helper).

## 1. Placement, boss room, doors, camera lock

Stage 0 (Blizzard Man) object list 3A:85D8, 71 entries (dump in section 7). The end of the stage:

| idx | page | x | type | y = scroll config id | config (bank 39 unless noted) |
|---|---|---|---|---|---|
| 62 | $15 | $40 | $80 | $19 | 39:8533 `00 00 00 05 00 00 03 00 00 00`: locked, exit kind 5 (right edge), back kind 3 |
| 66 | $16 | $C0 | $80 | $1A | 39:853D `00 84 80 00`: locked, **frame routine 39:8480** (door A), no kinds |
| 69 | $17 | $C0 | $80 | $0B | 39:848A `00 84 8E 00`: locked, **frame routine 39:848E** (door B) |
| 70 | $18 | $80 | $80 | $0A | **3F:F943** `F9 46 00`: **init routine 3F:F946**, `$71`=0 (locked), no frame routine |

There is no `$90` (Blizzard Man) entry and no door object anywhere.

**Scroll config format** (scroll object $80, AI 39:824D; config pointer 39:82EB+id lo / 836B+id hi):
`[init hi, init lo]` (only if the first byte is negative; JSR'd once with X=$16 via `JSR E482`, so
it may yield with E468 and then *becomes* slot $16's coroutine) `[flags -> $71]` `[frame hi, frame
lo]` (0,0 = none; JSR'd every frame while the scroll object lives) `[kind, $73, $72, (opt)]*` `[00]`.
Kinds 1-6 -> 39:9A88/9A8F: 1 D583, 2 D60E, 3 D53C, 4 D5CD, 5 D64F, 6 D6AF. `$71`: 0 camera locked,
1 may scroll right, 2 left (the camera lock is only this byte).

**Doors** (3E:D441, called by 39:8480 `LDY $51 / LDA 9A96,y / STA $80 / JMP D441`; 39:848E uses
9AA6,y). 9A96 = `20 10 30 04 40 30 04 10 4C D8 60 78 14 28`, 9AA6 = `24 14 34 08 44 34 08 14 50 DD
65 7D 18 2D 00 05` (index = `$51`). D441:
- returns unless player `$0486` >= $F0 (player X lo; in a locked room = screen X). The right clamp
  of the player is $F4 (38:8F37), so the door cells must be passable for the player to get there.
- `$A8`=$19 (player's minimum screen X, 38:8F31; stock $10) so the player cannot walk back into
  the closed door; sound `$DC`=$30.
- opens: 4 steps, metatile cells at screen x=$F0, y=$90,$80,$70,$60 (bottom first), each drawn with
  door table entry `$80` (then `$80`++), `C5F6` sleep 8 frames between steps (the whole game
  thread sleeps: everything is frozen). Draw = 3E:D8AB (screen pos `$4D`/`$4E` -> PPU address) +
  3E:D92E: tiles from **`$9B00+$80`, `$9C00`, `$9D00`, `$9E00`** (TL TR BL BR) and palette bits from
  `$9F00` in bank **`$6E`** = the stage TSA bank (3E:DF51+stage, stage 0: $2E), into the VRAM queue
  `$0780` and attribute shadow `$0300`. No collision change.
- `$70`=1, **3E:D71C** scrolls one page right ($71=1 temporarily, camera/screen draw, player
  pushed right by 0.26 px x 128 frames).
- if `$80` bit 0 was 0: close behind: 4 steps at x=$00, y=$60..$90 with entry **$FF** (the closed
  shutter cell), sound $30. Then `D430(1)` (input = Right held for the walk-in).
- Stage-0 door table in bank $2E: entries $20-$23 = `6A 6B 6A 6B` pal 1 x3 and `00 00 4A 4B`;
  $24-$27 the same; $FF = `1E 1F 1E 1F` pal 3. (Verified in RAM/ROM: `$6E`=$2E on page $17.)
- Kind 5 (3E:D64F) is the same right-edge trigger without door graphics, plus optional
  `$73`/`$72` CHR/palette changes and destination page `$0697`.

**How MM6 knows the player is in the boss room**: only by the page-$18 scroll object having run
F946 (slot $16 continuation in F95x/F97x/F99x), `$06A5`=$80 (set by F946), `$0642`!=0 once the bar
is up, and the checkpoint `$0684` = boss page - 1 (set by FA03).

## 2. Boss room init and intro (3F:F946, verified timeline in section 8)

```
F946  $06A5=$80; Y=$51; JSR F523 -> C=1 if already beaten -> skip to F99C (teleport out at once, verified)
F954  JSR FA03   boss music $DC=$0C ($18 if $51=$0F); checkpoint $0684=$57-1, $0685=$064F, $0686=$069E;
                 auto-walk: D430(1)=hold Right, yield (E468) until player x >= $40; release input
F957  JSR FA5F   DE59 (backup $0360-$037F -> $0380, darken BG palettes $0360-$036F twice, sleep 2x8);
                 CAA4 gfxset FA57[$063D] (stage 0: $36, Blizzard tiles -> $A0-$FF);
                 C5F6 sleep $3C frames (frozen);
                 LDX #8 / LDY #$93 / CB28 $41 -> slot 8 = type $93 at ($57, x $C0, y $00)
F95A  yield until $03A8 (slot 8 type) == 0 ......... the fight
F964  wait $F0 frames ($3C if $51 >= 8), and while player hp $03E5 < 0
F97E  $DC=$13 (victory jingle); $F0 frames with no input ($40=0)
F999  JSR F4E7   record the defeat (section 4)
F99C  if $51&8 == 0: F9C6 walk player to x $80; then wait (no input) until player Y >= $B4 (!)
F9B4  player continuation $0413/$042A = $9145 (38:9145 teleport-out); delete slot $16
```
`$063D` = `$51 & 7` (3E:DBDD at stage load): the per-boss index used by every table below.
Boss index -> final type 31:9D43 = `90 99 B2 9C 98 9F 95 9B` (0 Blizzard $90, 1 Wind $99, 2 Plant $B2,
3 Flame $9C, 4 Yamato $98, 5 Tomahawk $9F, 6 Knight $95, 7 Centaur $9B).

**Intro object $93 "boss_out"** (AI 31:98AA, slot 8; it runs its own frame loop, so the player
and every other object are frozen until it ends):
- 31:9890 resets `$05B9`=$FF, `$05D0 $0641 $063F $0640`=0; creates **$94 "boss_damaged" in slot 9**
  (31:9958: follows slot 8's position, hidden `$03B7`=1, deletes itself when `$03A8`==0).
- anim `F1FC[$063D]` (stage 0: $00, the falling/silhouette frameset) from slot 8's sprite bank
  (`$0458`=85C9[9]=$24), palette set `F214[$063D]` ($64) via `C9EF`.
- loop: random backdrop flash (`$0370`=$30 + sound $61, restored to $0F next frame); fall with
  `E61A`/`EC11` (probe list 31:9B82/9B8A[$063D]) until landed (`$11`&1); `$03ED`=`$0642`=$FF;
  `E1DD` (draw), `CF4A` (HUD), `C62B` (1 frame).
- landed: **DE7A** restore BG palette from `$0380` (4 steps x 8 frames); anim `F204[$063D]` ($07,
  the "ready" pose); **3F:EF29 HP fill**: `$0642`=1, `$03ED`=$FF, `$DC`=$F1, then every 4 frames
  `$03ED`++ with sound $31 until $1B (verified: +1 per 4 frames, 112 frames).
- `LDX #8 / LDY 9D43[$063D] / CB28 $41` (= 3A:81F0 create) turns slot 8 into the boss type;
  `$0477`=`$57`; `JMP E477`. 81F0 keeps position and `$03E5` (so hp stays $1B), sets
  continuation/bank/`$0458` from the type tables and `$03B7`=1.
- the real boss AI (Blizzard 31:8006) starts with `JSR EBD1`: header `00 64 36 2B 1B F5` = anim 0,
  palette $64, gfx $36, hitbox $2B, **hp $1B**, **class/damage $F5** (class F = hurts, 5 damage).

**HP bars**: `CF4A` (called from 3E:D1D4 each frame and by the blocking loops) draws, as sprites,
the boss bar from **`$03ED`** (= `$03E5` of slot 8) at x $28 when **`$0642`** != 0, the player bar from
`$03E5` at x $18, and the weapon bar `$0688+$0699` when `$0699` (selected weapon) != 0. Full = $1B.
`$0642` is cleared at stage (re)start (3E:CE35). Nothing else is needed for the bar: write `$03ED`.

## 3. Damage (31:997D, the per-frame yield of every Robot Master; X = `$8F` = 8)

Boss RAM is absolute (slot 8 only): `$058B`=class/damage, `$0574`=inbox, `$03ED`=hp, `$03BF`=flags,
`$05B9`/`$05D0`/`$0615`/`$062C` AI scratch; globals `$063D` boss index, `$063E` (nonzero = Power punch
can hit; also knockback state), `$063F` blink period counter, **`$0640` invincibility/flash timer**,
`$0641` (punch knockback flag).
```
if $0640: every 2 frames toggle $03BF bit0 (boss hidden) and copy to $03C0 (slot 9);
          $0640--; while nonzero -> clear inbox, yield (all hits ignored); at 0 show boss again
if ($058B & $F0) == $A0 -> ignore hits (invulnerable phase)
A = $056C,x; 0 or $30 (touched player) -> ignore
$14 (Power punch) -> 31:9AD6: only if $063E != 0: 2 damage, same flash/sound/death path
if ($058B & $F0) == $60 -> ignore
weapon = A>>4; if weapon != 1 (buster): A = table[$063D][weapon]; 0 = immune; inbox = A
damage = A & $0F; $063F=2, $0640=$3C (60 frames), $DC=$35, inbox=0, $03E5,x -= damage
negative -> (index 7 Centaur: JSR 31:8F74) JSR 3F:ED3E; JMP 3F:E456          (31:9A1A-9A27)
JMP E468 (yield)
```
Tables 31:9A35 lo / 9A3D hi -> 16 bytes per boss at 31:9A45 + 16*index, indexed by weapon id
(1 buster/Power, 5 Yamato, 6 Wind, 7 Blizzard, 8 Flame, 9 Plant, A Knight, B Tomahawk, C Centaur):

| idx | boss | 5 | 6 | 7 | 8 | 9 | A | B | C |
|---|---|---|---|---|---|---|---|---|---|
| 0 | Blizzard | 1 | 1 | 1 | **4** | 0 | 1 | 1 | 0 |
| 1 | Wind | 1 | 1 | 1 | 1 | 0 | 1 | 1 | 4 |
| 2 | Plant | 1 | 1 | 4 | 2 | 0 | 1 | 1 | 0 |
| 3 | Flame | 1 | 4 | 1 | 1 | 0 | 1 | 1 | 0 |
| 4 | Yamato | 1 | 1 | 1 | 1 | 0 | 1 | 4 | 0 |
| 5 | Tomahawk | 1 | 1 | 1 | 1 | 4 | 1 | 1 | 0 |
| 6 | Knight | 4 | 1 | 1 | 1 | 0 | 1 | 1 | 0 |
| 7 | Centaur | 1 | 1 | 1 | 1 | 0 | 4 | 1 | 0 |

(ids 0-4 and D-F are $FF; buster ignores the table: $11 = 1, full charge $13 = 3.)
Verified on Blizzard Man: inbox $84 (Flame) -> hp $1B->$17 and `$0640`=$3C; $11 during the 60
frames -> no change; $72 (Blizzard) -> -1; $13 -> -3. Blink = `$03BF` bit0 2 frames on/2 off.
The weapon id is only known from the shot byte in the inbox (`$056C` high nibble, from the shot's
`$0583`); the selected weapon is `$0699` (energy `$0688+x`).
Shots vs class F use 38:9067 (shot deleted unless it kills), also while the boss is flashing.

## 4. Death, victory, defeat record, return to stage select

**3F:ED3E** (X = boss slot): `$DC`=$F0 (stop music), 1 frame (`C62B`), `$DC`=$26 (boss explosion),
1 frame, then rings: from slot $15 downward, each free slot gets type **$08** (death_object, same
as Mega Man's death) via `CB28 $41`: `$05DF`=`$F3`, `$05C8` speed (8 objects with 5, then 8 with 9),
`$03CE`=2*k (16 directions), position = boss X/Y, `$046F` = player's page, `$04B4`=0. Returns; the
caller does `JMP E456` (slot 8 type 0). Verified: rings on screen, slot 8 empty 2 frames after the
killing hit. **The trigger for everything after is just `$03A8` (slot 8 type) == 0** while F95A runs.

**3F:F4E7 defeat record** (Y=`$51`, only < 8): X = F6AF[y] = `00 01 03 02 01 00 03 02`,
`$0692+X |= F6B7[y]` (`01 01 01 01 02 02 02 02`); stages 4-7 with camera page == F514[y]
(`1D 1F 1A 17`, the alternate boss room) also OR F6BF[y] (4) and set `$06A5`=4, else `$06A5`=0.
**Stage slot 0: `$0692` bit 0** (verified: $00 -> $01 at F4E7). F523/F52F test the same bits
(C=1 beaten). Note: the MM2 stage in slot 0 shares this bit with Blizzard Man.

**Teleport out** 38:9145 (player continuation): if `$06A5` bit 7 (boss already beaten) or `$51`&8:
straight to 38:9208. Else `$DC`=$3A, victory jump to Y $78 (`$DC`=$5F), 4 type-$01 objects
(anim 9) in slots 8-11 (energy absorb), $DC frames, `$DC`=$F0; 38:9208 fall to the ground, DB6D,
**3E:DFB9** (gfxset $2A, sound $3A, beam-up anim $66 until Y < 8), **`$F0`=1**, delete player.

**Stage loop** 3E:CD52-CD65 (`CB28 $40` spawner, `E41C` objects, `D1D4` screen, `CB28 $44` page
CHR, `C62B`) until `$F0` != 0. `$F0`: 1 = cleared, 2 = restart from checkpoint `$0684` without
reset (CD4C), 3 = other. For 1 with `$51`&8 == 0: `F6FB` (= `CB28 $4A`, weapon-get screen
"YOU GET B.ATTACK", driven by `$51`), `F2B4` (`CB28 $42` reset objects, `CB28 $4C` password /
"STAGE SELECT / CONTINUE" screen, F473, `CB28 $02`), then `$11`==0 -> CD41 stage select (F05E),
else CD49 (not traced; probably "continue"). Verified by screenshots up to the password screen.

**For C after an MM2 boss dies**: do not set `$F0` yourself (that skips F4E7, the victory jingle
and the teleport). Empty slot 8 instead, ideally through ED3E (rings + sounds): see section 6.

## 5. Contact damage and collision

Nothing boss-specific: slot 8 is an ordinary object in the $08-$15 contact range. Player vs boss =
38:8E95 -> class `$058B>>4` = F -> 38:8F72 hurt by `$058B & $0F` (Blizzard 5), `$A2`=$3C, knockback.
Hitbox `$05A2` (Blizzard $2B; AIs change it per pose, e.g. $54). Bosses switch class to make
themselves immune ($A0 = ignore all hits, $60 = only the punch, 31:99AE/99C7).

## 6. Recipe: a C-driven MM2 boss on MM6's machinery

Keep MM6's boss room, intro, fill, victory and stage-clear code; replace only the boss body.

1. **Boss room**: in `convert_stage`, give the last MM2 room (exit 0) scroll config id **$0A**
   (3F:F943: init F946, locked, no kinds) instead of a matched stock config. Its entry must be on
   the boss page, x $80 (as stock), so it spawns when the camera arrives.
2. **Doors** (optional; without them the room transition stays kind 5): the scroll config of the
   room(s) before the boss uses frame routine **39:8480** (door A, `$80`=9A96[0]=$20) / **39:848E**
   (door B, $24); stock configs **$1A** (39:853D) / **$0B** (39:848A) are "locked + door". For a
   multi-page corridor a new config `02 84 80 [back kind 3 bytes] 00` is needed (flags 2, door).
   Write door graphics into the converted TSA bank (alias `$6E`) at offsets $1B00/$1C00/$1D00/$1E00
   + index (tiles TL TR BL BR) and $1F00 + index (palette): entries $20-$27 = what the opened cells
   show (bottom row first), $FF = closed shutter cell (MM2 shutter tiles). The door column cells
   must not be solid in the converted collision (trigger needs player x >= $F0). The door always
   goes to page+1.
3. **Boss type**: free id T with the 39:8000 idle stub (as for enemies). Qualified PRG read override
   **31:9D43** (PRG 0x63D43, stock $90) -> T while an MM2 stage is in slot 0. boss_out then creates T
   in slot 8 after the fill; position, `$03E5`=$1B and the pose stay.
4. **Intro sprite** (boss_out is stock and blocking; let it run): in the E482 hook, when slot 8 is
   type **$93** and its continuation is still $98AA (first resume), poke `$0458`(slot 8) =
   `BANK_ALIAS(k)` from `mm6_intro.c` (its framesets are already at F1FC[0]=$00 silhouette and
   F204[0]=$07 pose, the same ids boss_out uses) and `cyc_mod_chr_poke` the boss tiles to
   $1A00-$1FFF (the gfxset $36 upload queued by FA5F has drained after its 60-frame sleep:
   unverified). Return 0. Fix colours after boss_out's `C9EF($64)`: poke sprite palettes 2/3
   (`$0379-$037F`) + `$46`=1 while slot 8 is $93 (not verified which frame wins). Delete slot 9 ($94)
   or leave it (hidden, harmless, deletes itself).
5. **Fight (slot 8 = T, hook returns 1)**, first frame: clear `$03BF` bit 0 (81F0 hid it), set
   `$0458` again (81F0 set 85C9[T>>4]), anim fields, `$058B` = $F0|contact damage, `$05A2` hitbox.
   Every frame, mirror 997D: `$0640` timer + `$03BF` bit0 blink every 2 frames, ignore `$0574` while
   it runs; else on a weapon byte (not 0/$30/$14): damage = buster low nibble, or the MM2 weakness
   by MM6 weapon id; `$0640`=$3C, `$063F`=2, `$DC`=$35, `$03ED` -= damage; clear `$0574`. `$03ED` is
   the bar (MM2's 28 HP = MM6 $1B with "dead when negative"). Keep `$0642`=1.
6. **Death**: when `$03ED` < 0: poke slot 8 `$0441`=$31, `$0413`=$9A, `$042A`=$24 and return 1.
   Next frame the hook must return 0 for it (test `$0441,x`==$39 before handling T): the loop maps
   bank $31 and runs 31:9A24 `JSR ED3E / JMP E456` (rings, music stop, sound $26, slot 8 freed).
   F95A then does jingle, `$0692` bit 0, teleport, weapon get, password screen, stage select.
   (Alternative without rings: `$03A8`=0.) C cannot `cyc_mod_call` ED3E/EF29/DE7A: they sleep the
   game thread (`C62B`/`C5F6`), which an isolated/committed call cannot do.
7. Keep all state in slot-8 arrays / `$0640`-`$0641` so savestates need nothing extra.

Not covered by the stock path (open): weapon-get screen and text are Blizzard's (`CB28 $4A` by
`$51`); the defeat bit is Blizzard's; boss music is MM6's $0C; F9A5 waits for the player to stand
at Y >= $B4 (MM6's boss floor) after F9C6 walks him to x $80 - an MM2 room with a higher floor or a
pit/wall at x $80 hangs or misbehaves there; boss_out drops the boss at x $C0 from y 0 with
Blizzard's probe list (9B82[0]); `mm6_enemies.c` on_frame forces `$0370`=`$0360` (kills boss_out's
backdrop flash) and reloads room CHR on room change; restart after death uses checkpoint `$0684` =
boss page - 1 (converted stage must start cleanly there: unverified).

**Option B** (MM2-style intro, not MM6's): hook 3A:81F0 for X=8, Y=$93 and create T instead; C
then does fall/pose/fill itself, but the player and enemies are no longer frozen (stock freezes by
running boss_out's own frame loop), F95A still works unchanged.

Hook sites (crc32 of 8 bytes): 31:98AA boss_out entry 0x027DEEE7; 31:997D RM yield 0x0937FE93;
31:9A24 death tail 0x6C99F186; 3F:F946 boss room init 0x210B3861; 3F:FA5F intro spawn 0x713E93FB;
3F:F4E7 defeat record 0xBDC35E29; 3F:ED3E rings 0x10A6639F; 3F:EF29 fill 0x05A51F89; 3E:D441 door
0x094E942F.

## 7. Stage 0 list and the converted MM2 lists

Stock stage 0 (3A:85D8, 71 entries, index: page x y type): 0 00 40 00 80 | 1 00 98 FA 4D | 2 00 9F
FB 19 | ... | 44 0D 80 05 80 (checkpoint page $0D, 39:8411) | 45 0E 40 00 80 | ... | 62 15 40 19 80 |
63 15 DA 67 10 | 64 16 68 93 19 | 65 16 A8 AA 19 | **66 16 C0 1A 80 (door A)** | 67 16 D4 56 21 |
68 16 D7 6A 19 | **69 17 C0 0B 80 (door B)** | **70 18 80 0A 80 (boss room, F943)**. Blizzard Man
($90) is not in it; he comes from F946 -> $93 -> 9D43[0].

Converted MM2 lists (`mm6_crossover.c` `convert_stage` + `install_all`): scroll objects per MM2
room (`mm2_rooms`, exit $20/$40/$80/0) + `mm6_enemies_entries`. The last (boss) room gets flags 0,
exit 0 and a matched stock config with no init/frame pointer (`stock_config` rejects any config
with c[1]/c[2] != 0) or a new one in 39:9FA0+; room transitions use kinds 5/1/2/3/4. So **no boss
entry, no F946, no door routine**: the converted boss room is a locked dead end. Doors/pillars are
explicitly not converted (`gen_enemy_data.py` NOT_DRAWN). MM2's shutter graphics are whatever the
MM2 map has; their collision class after conversion was not checked.

## 8. Verification runs (stock MM6, `build/MegaManNESRemix`)

Route `sel/bliz.txt` (gameplay from frame ~2000) + `2100 POKE 0684 17` + `2100 POKE 00F0 02`
(restart at checkpoint page $17, i.e. MM6's own death-restart path) + `2250 RIGHT`, `2600` release,
`--frame-log` for RAM per frame. Observed: 2337 player x $F0, door opens (`$A8`=$19); 2369-2497 scroll
to page $18; 2531 scroll object = F946 (`$06A5`=$80); to 2562 walk-in to x $40; 2639 slot 8 = $93,
slot 9 = $94; 2786 fill starts; 2898 slot 8 = $90 (`$03ED`=$1B). Kill by `2950 POKE 03ED 00` +
`POKE 0574 11`: 2952 slot 8 empty; 3199 jingle wait; 3439 `$0692`=01; 3494 player -> 38:918B;
3816 `$F0`=1; then weapon get and password screen (screenshots). `POKE 0692 01` before entering:
F946 skips the boss and teleports at once (`$06A5`=$80, no victory jump).

## Fixes in the mod (MM2 stages only)
- Victory walk: `mm6.boss.victory-walk` (3F:F9C6 entry -> RTS) skips the walk to x $80, and the
  `CMP #$B4` operand at 3F:F9B1 is overridden to 0, so the player teleports out where he stands
  (MM2 rooms have steps; Quick Man's room hung here).
- Intro landing: the intro's down probes 31:9BAA-9BAD (Blizzard's list 31:9BA2, (-16,+20)/(+16,+20),
  lands at floor-21) are overridden per stage to MM2's entrance probe (-hx, hy-1)/(+hx, hy-1) from
  bank0B $813E/$8146, so the boss poses and starts at MM2's height (floor - hy).
- Beaten check: F523's JSR returns to F950 and F52F's (stage load) to CDFD; `on_beaten` matches
  those. A beaten MM2 boss's room teleports out at once, like a beaten MM6 boss.
