# MM5 sound engine, for `src/mm6_music.c`

Source: `Mega Man 5 (USA).nes` (SHA1 1748e9b6...). Addresses `bank:$addr` (8 KB banks, hex); file offsets
include the 16-byte header: `0x10 + bank*0x2000 + (addr & $1FFF)`. Track names from the lsmmega
disassembly's `constants/track.asm`, checked against the driver directory. Not checked in an emulator.

Stage order (stage id `$26`): 0 Gravity, 1 Wave, 2 Stone, 3 Gyro, 4 Star, 5 Charge, 6 Napalm, 7 Crystal.

## Summary

| | MM5 | MM4 (Rev 1) | MM3 | MM6 |
|---|---|---|---|---|
| code bank ($8000) | **$18** | $1E | $16 | $34 |
| data bank ($A000) | **$19** | $1F | $17 | $35 |
| extra data bank (read through the $A000 swap, pointers ≥ $C000) | **$1A** | $1D | $18 | $36 |
| code | - | **$8000-$8A1A byte-identical** | $8000-$8A2A identical except the 2 bank operands | 2 small differences + tables moved |
| entries | $8000 tick, $8003 command | same | same | same |
| RAM | $C0-$D8, $0700-$077F | same | same | same |
| stop / fade | $F0 / $F6 with Y = rate (or $F0) | $F0 / $F6 (Y = $14) | $F0 / $F1 | |

**MM5's driver is the MM3/MM4 driver.** Its code is byte-identical to MM4 Rev 1's from $8000 to $8A1A, and to
MM3's except the two immediate bank operands. So MM4_MUSIC.md's description of the command set, the RAM map
and the stream format applies unchanged; only the bank numbers and the track ids differ.

**MM6's driver** (bank $34) is the same driver with two changes: an equivalent rewrite of the effect-pointer
increment, and a frequency-zero guard (`ORA $C1 / BNE / INC $C2`) in the pitch-slide code near $8883. Its
internal tables are moved by a few bytes (e.g. the rate table: MM4/MM5 $8933, MM6 $893A). The directory
format at $8A40 is shared. MM6's driver could in principle play MM5's data, but MM5's directory and
instrument table live in MM5's code bank, so the simplest path is the same as for MM3/MM4: **run MM5's own
driver** through the existing `Driver` struct.

## Proposed `Driver` entry

```c
#define MM5_BANK(b) (MM6X_MM5_FIRST + (b))
/* aliases: any free triple; MM2 uses $72-$73, MM3 $74-$76, MM4 $78-$7A. $7C-$7E shown as an example. */
{0x7C, MM5_BANK(0x18), 0x7E, MM5_BANK(0x1A), 0xC0, 0x19, 0x0700, 0x80, 0xF0, 0xF0,
 {MM5_BANK(0x18) * 0x2000u + 0x52u, MM5_BANK(0x18) * 0x2000u + 0x5Fu}, {0x1A, 0x19}, {0x7E, 0x7D}, 0},
```

- Code alias = `alias`, data alias = `alias + 1` ($19), extra = $1A.
- Bank operands inside the driver: `LDA #$1A` at 18:$8051 (operand bank offset $0052, file 0x30062) maps the extra
  bank into $A000; `LDA #$19` at 18:$805E (operand $005F, file 0x3006F) maps the data bank back.
- Fade: MM5's game code never queues $F5/$F6 (only $F0/$F1 were found), so `fade = 0xF0` (immediate stop) is
  faithful. `$F6` with Y = $14 works like MM4's if a fade is wanted (then set `y = 0x14`).

## Entry points (bank $18 at $8000, $19 at $A000)

| entry | does |
|---|---|
| 18:$8000 `JMP $806C` | tick: run all channels one frame |
| 18:$8003 `JMP $80FE` | command: A = id; ids ≥ $F0 are control commands (Y = parameter), others start track A (A mod `$8A40` count) |
| 18:$803A | byte reader: pointers ≥ $C000 subtract $2000, map bank $1A at $A000, read, map $19 back |

Control commands (18:$81AE, RTS table 18:$81B5 by A & 7): $F0 clear track pointers + stop all; $F1 stop all;
$F2 clear the music track pointers; $F3 pause; $F4 resume; $F5 fade with flag; $F6 fade (Y = rate);
$F7 transpose (= -Y). Same as MM4 (see `mm4/MM4_MUSIC.md`).

## RAM
Zero page $C0-$D8 and $0700-$077F (same map as MM4/MM3: `$C0` flags/pause, `$C1/$C2` stream pointer,
`$C3` command param, `$CE` current effect priority, `$CF` channels held by effects, `$D0/$D1` music pointer,
`$D8` transpose, `$0700-$077F` channel state). `$D9` (outside the driver) = last music id requested by
the game (`queue_sound_param`); game code compares with it to avoid restarting a track.

## Request and tick (game side)

- `queue_sound_param` F:$EC5B (`STA $D9`, then falls into) `queue_sound` F:$EC5D: A = id is put in the
  8-entry ring `$DC-$E3` at write index `$DA` if that entry is free ($88); otherwise dropped.
- The dispatcher F:$FF68 (bankswitch tail F:$FF63 when `$F8` is pending, and from the NMI path F:$C147 →
  JSR $FF68): if a bankswitch is in progress (`$F7` ≠ 0) it only sets `$F8` and returns; else it maps $18/$19
  (MMC3 R6/R7), drains the ring (read index `$DB`, entry reset to $88) with JSR $8003 per id (Y = the
  caller's Y, not forced), then JSR $8000 once, clears `$F8` and restores the game's banks (F:$FF43).
- MM6: request 3E:C8B2 / NMI call 3E:C8C1 (16-entry ring at `$B0`, one command per frame): same role,
  **different code**. MM4's dispatcher (F:$FF5C) is the MM5 design.
- Directory: count 18:$8A40 (= 76), instrument pointer 18:$8A41/$8A42 (→ $8ADB), big-endian pointers
  (hi, lo) at 18:$8A43 + 2*id.

## Track ids (76, $00-$4B)

| id | track | id | track |
|---|---|---|---|
| $00 | Gravity Man | $0C | ending |
| $01 | Stone Man | $0D | stage select |
| $02 | Wave Man | $0E | boss show (pre-stage boss intro) |
| $03 | Star Man | $0F | Dark Man castle |
| $04 | Crystal Man | $10 | Wily castle |
| $05 | Gyro Man | $11 | boss defeated |
| $06 | Charge Man | $12 | game over |
| $07 | Napalm Man | $13 | password |
| $08 | Dark Man | $14 | get weapon |
| $09 | Wily | $15 | Wily defeated |
| $0A | boss fight | $16 | Wily fight |
| $0B | opening | $49 / $4A | title / escape |

Effects: $17 lightning, $18 route, $19 Wily UFO, $1A buster, $1B landing, $1C hit, $1D death, $1E tink,
$1F pipe, $20 half charge, $21 full charge, $22 charging, $23 Charge Kick, $24 1-up, $25 door, $26 refill,
$27 select, $28 confirm, $29 menu open, $2A enemy hit, $2B destroyed, $2C explosion, $2D teleport in,
$2E error, $2F/$30 Proto Man whistle (fake / real), $31-$34 lifts / train, $35 teleport out, $36-$3D enemy
sounds (power muscler, taban, teckyun, appearing block, splash, kouker, metall cannon, metall k1000),
$3E Beat, $3F gravity switch, $40 Water Wave, $41 Gyro Attack, $42 Charge Man launch, $43 Power Stone,
$44 Gravity Hold, $45-$48 enemy sounds, $4B weapon energy.

### Where the game requests them
- Stage music: F:$D4D2[stage] (file 0x3D4E2) = stage 0-7 → **$00 $02 $01 $05 $03 $06 $07 $04**; stages 8-11 → $08,
  12-15 → $09.
- Boss fight $0A: 0A:$82FD (bank base unverified). Boss defeated $11: 1B:$8B06 (`LDA #$11 / CMP $D9 /
  BEQ / JSR $EC5B`). Weapon get $14: 17:$88F9. Boss show $0E: 17:$8279. Stage select $0D: 17:$812C. Password
  $13: 17:$83C8/$8546/$862E. Game over $12: 17:$85FA. Castles $0F/$10: 17:$929A/$92FD. Wily defeated / escape
  $15/$4A: 1B:$8C23/$8BFD. (Bank $17 assumed at $8000.)

## Proposed `mm5_track_for`

```c
static const uint8_t k_mm5_stage_track[8] = {0x00, 0x02, 0x01, 0x05, 0x03, 0x06, 0x07, 0x04};
static int mm5_track_for(uint8_t id, int stage)
{
    if (id <= 0x07) return k_mm5_stage_track[stage];
    switch (id) {
    case 0x0C: return 0x0A;     /* boss fight */
    case 0x10: return 0x0E;     /* boss intro: boss show */
    case 0x13: return 0x11;     /* boss defeated */
    case 0x14: return 0x12;     /* game over */
    case 0x16: return 0x14;     /* weapon get */
    default: return -1;
    }
}
```

## Uncertain
- The bank of the $0A boss-fight call site (0A:$82FD) and bank $17 running at $8000 are inferred from the code
  making sense, not from a traced bankswitch.
- The NMI path (F:$C147 → $FF68) is read from the code; not traced in an emulator.
- Effect vs music classification of $17-$19 (lightning, route, UFO) not checked.
