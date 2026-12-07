# MM1 sound engine, for `src/mm6_music.c`

Source: `Mega Man (USA).nes` (CRC32 5DED683E, SHA-1 2f883815...; UNROM, 8 x 16 KB PRG, CHR-RAM), read directly;
names from the plasticsmoke disassembly (`mm1-plasticsmoke/src/bank04.asm`) where it has them, and corrected where
the code says otherwise. Not checked in an emulator.

**Addresses** are `bank:$addr` with **16 KB** banks (`04:$9003`), `F:` = the fixed bank 7 ($C000-$FFFF).
**File offsets include the 16-byte header**: bank n `0x10 + n*0x4000 + (addr - $8000)`; fixed
`0x1C010 + (addr - $C000)`. In the mod's 8 KB banks (MM1_FRAMEWORK.md section 2.1) MM1 16 KB bank n is
`MM6X_MM1_FIRST + 2n` ($8000-$9FFF) and `+ 2n + 1` ($A000-$BFFF).

**Stage order** (`current_stage` $31): 0 Cut, 1 Ice, 2 Bomb, 3 Fire, 4 Elec, 5 Guts, 6-9 Wily 1-4.

## Summary

| | MM1 | MM2 (port `k_drv[0]`) | MM6 |
|---|---|---|---|
| bank | **04** (16 KB; $8000-$8FFF is Elec Man's stage data) | $0C (8 KB view) | $34/$35 |
| code | **04:$9000-$9980** | $8000-... | $8000-... |
| data | 04:$9981-$BFFF (song pointers up to $BDBD) | same bank | $35/$36 |
| entries | **$9000 tick, $9003 submit** (A = id, Y = $FD parameter) | $8000 tick, $8003 submit | $8000 / $8003 |
| RAM | ZP $E0-$F5, $0500-$057B (4 x $1F channel blocks), $057C/$057D instrument pointer | **same** | $C0-$D8, $0700-$077F |
| reads game RAM | **$41 bit 0** (pause: music streams skipped) | (MM2 equivalent: see below) | |
| commands | $FC tempo, $FD fade (Y), **$FE stop SFX, $FF stop music** | **same** | $F0-$F7 |
| bankswitching inside | none (all JSR/JMP local; one `JMP ($00F4)` to a local table) | none | yes |

**MM1's driver is the MM2 driver's ancestor.** The submit entry (04:$9003, the `$FC/$FD/$FE/$FF` checks,
the `$E4` busy flag and `$EC` slot reset) is the same code as MM2's `bank0C_sound_engine.asm` lines 55-85,
the song header format is the same (byte 0 = priority; low nibble ≠ 0 = music with 4 stream pointers and an
instrument pointer; 0 = SFX with high nibble priority and a channel mask), and the RAM map is the same.
An aligned byte comparison of the two code blocks gave **2148 of 2433 bytes equal**; the differences are mostly
operands relocated by the $9000 base, plus an extra guard in the fade code. So the port's existing MM2 entry
is the model: **run MM1's own driver** through the `Driver` struct, with its own song table (04:$9A60,
51 entries). MM2's driver cannot play MM1's data directly (MM1's song table and instrument pointers are
absolute addresses inside bank 4).

## Proposed `Driver` entry

```c
/* MM1 bank 4 = 8 KB banks MM6X_MM1_FIRST+8 ($8000-$9FFF: stage 4 data + driver) and +9 (music data) */
{0xE6, MM6X_MM1_FIRST + 8u, 0, 0, 0xE0, 0x16, 0x0500, 0x80, 0xFF, 0xFF,
 {0x7C8E0u, 0x7C8EAu}, {0x80, 0x80}, {0x90, 0x90}, 0},
```

- Alias pair: `$E6/$E7` (MM1_FRAMEWORK.md section 2.2 proposes `$E6`; any free pair works). Code at alias,
  music data at alias + 1: both halves are needed, the song pointers run from $9AC6 to $BDBD.
- **Entry points differ from every other driver**: MM6's `C8C1` does `JSR $8003` and `JSR $8000`. MM1's are
  `$9003` / `$9000`. The two existing `op_off` overrides can patch the **high bytes of those JSR operands in
  MM6's own fixed bank** from $80 to $90 while the MM1 driver is called:
  - `JSR $8003` is at $C8DD, operand high byte at PRG **0x7C8E0**;
  - `JSR $8000` is at $C8E7, operand high byte at PRG **0x7C8EA**
  (offsets in the same space as `OP_LO 0x7C8C7`/`OP_HI 0x7C8D1`; read from the stock MM6 ROM bytes:
  `0x7C8DE-0x7C8E0` = `20 03 80`, `0x7C8E8-0x7C8EA` = `20 00 80`).
  **Correction to MM1_FRAMEWORK.md section 7**, which gives 0x7C8DF (that is the low byte, $03).
  `op_off/op_val/op_alias` are generic (offset, expected byte, replacement), so no struct change is needed.
- `stop = 0xFF`: $FF stops the music and keeps SFX (as MM2). `fade`: MM1's game code **never queues $FD**
  (no `LDA #$FD`; `$A7` is set to $AF at 05:$92D6 but nothing queues $FD), so `0xFF` is faithful. `$FD` works with
  Y = rate if a fade is wanted (then set `y`).
- **`$41` pause flag**: the tick reads game RAM `$41` at **04:$9270** (`LDA $41 / LSR / BCC`, file 0x11280); bit 0
  set = skip every music stream (SFX keep running). In MM6 `$41` is unrelated game RAM, so either clear it
  around the call (`call_driver` is isolated; poke 0, restore after), or add a PRG read override on the
  operand byte at file 0x11281 → mod offset `(MM6X_MM1_FIRST + 8) * 0x2000 + 0x1271`, replacing $41 with a ZP
  byte inside the driver's shadow that is always even (none is guaranteed; the poke is simpler). Pausing in
  MM6 already goes through `S.paused` (no tick), so the flag is not needed for pause.
- **`GAMES 4` → 5** and the `on_request` game selector: see MM1_FRAMEWORK.md section 7.

## Entry points (bank 04)

| entry | does | MM2 |
|---|---|---|
| 04:$9000 `JMP sound_tick_main` | tick: all 4 channels, SFX stream first, then music unless `$41` bit 0 | $8000 |
| 04:$9003 `sound_submit` | A = id. $FC tempo boost, $FD fade (Y = rate), $FE stop SFX, $FF stop music, else start song A | $8003 (same code) |
| 04:$9A60 | song pointer table, 51 x 2 bytes (little-endian) | MM2 `sound_header_ptr_lo/hi` |
| 04:$9981 / $99A1 | note-length table (normal + dotted rows) / 88-entry period table | same layout |

Submit details: song header byte 0 low nibble = music priority (all MM1 music uses $0F, ids $00-$10; checked
from the ROM: exactly ids $00-$10 have a non-zero low nibble). A new song is rejected if its priority is lower
than the playing one (`$E0` low nibble). SFX: header high nibble = priority, must be ≥ the current SFX's.

**Command names**: plasticsmoke labels `$FE` "stop music" and `$FF` "stop everything" (also in DATA_REFERENCE
section 11 and MM1_FRAMEWORK.md section 7). The code says otherwise: `$FE` (04:`stop_music`, really stop-SFX)
keeps the `$E0` music nibble, clears the SFX priority and the SFX channel mask `$E1`, and only silences channels
whose music track is gone; `$FF` (04:`stop_all`) stops the music streams. This matches MM2's
`sound_cmd_sfx_off` ($FE) / `sound_cmd_music_off` ($FF) exactly. The game always queues them as a pair
($FE is queued at F:$C05E, F:$C219, F:$D0FC, F:$F3B7; several sites queue $FE then $FF), so the swap never showed.

## RAM

ZP `$E0` priorities (low = music, high = SFX), `$E1` SFX channel mask, `$E2/$E3` header pointer, `$E4` busy,
`$E5/$E6` loop counters / APU offset, `$EC/$ED` channel block pointer, `$EF` SFX ownership mask,
`$F4/$F5` inline-dispatch vector; `$0500-$057B` = 4 channel blocks of $1F bytes; `$057C/$057D` instrument table
pointer. Total ZP span $E0-$F5 = `zp_n 0x16`, RAM `$0500` x `$80` (same numbers as MM2's entry). `$0580-$058F`
is the game's request queue, **not** driver RAM.

## Request and tick (game side)

- `queue_sound` F:$C477 (file 0x1C487): A = id appended to `$0580 + $45` if fewer than 16 are pending, else dropped.
  34 call sites in banks 5/6 and the fixed bank.
- NMI F:`nmi_sound_tick` (`fixed_nmi_io.asm`): maps bank 4 (`STA $C004`, UNROM bus-conflict-safe table),
  **JSR $9000 first**, then drains the **whole** queue in the same NMI, **last-in first-out** (`LDA $057F,X` with
  X = count, counting down): ids `$FD-$FF` are submitted (`$FD` with Y = `$A7`), ids `$33-$FC` are discarded,
  ids `< $33` submitted. Then it restores the game's bank. Runs on lag frames too.
- MM2: same queue idea (bank0F NMI); MM6: ring at `$B0`, one command per frame via C8B2/C8C1 (different).
- The port's `mm6_music_frame` already does "commands then tick" through C8C1; ordering differs by one frame at
  most and does not matter.

## Track ids (51, $00-$32)

| id | track | id | track |
|---|---|---|---|
| $00 | short jingle (plasticsmoke: "weapon-get"; only queued by the mode-$0A tally) | $09 | Elec Man |
| $01 | stage select | $0A | Guts Man |
| $02 | boss intro (stage-select START) | $0B | boss battle (Wily stages) |
| $03 | game over | $0C | Wily 1/2 |
| $04 | victory (boss defeated) | $0D | boss battle (Robot Masters) |
| $05 | Cut Man | $0E | ending |
| $06 | unused duplicate slot | $0F | Ice Man |
| $07 | Fire Man | $10 | Wily 3/4 |
| $08 | Bomb Man | | |

SFX `$11-$32` (names partly wrong in the disassembly; these are from the call sites):
$11 teleport, $12 Hyper Bomb burst / victory sting (F:camera_scroll), $13 Magnet Beam, $14 buster,
$16 player hit, $17 Super Arm lift / block break, $18 energy refill tick, $1A item get (Magnet Beam),
$1B enemy hit, $1C (with $02 on stage-select START), $1D clank (`deflect_clank`, specific AIs only), $1E Thunder
Beam, $1F menu cursor, $21 tally tick, $22 pause, $23 clank, $24 boss door, $25 Rolling Cutter, $2A Ice Slasher,
$2E Fire Storm, $31 player death, $32 1UP.

### Where the game requests them
- Stage music: 05:$9394[stage] (file 0x153A4) = stage 0-5 → **$05 $0F $08 $07 $09 $0A**; Wily 1-2 → $0C,
  Wily 3-4 → $10. Read at 05:$9106 (`LDA $9394,X`).
- Boss battle: 05:$932F / 05:$9333 (`$0D` for stage < 6, `$0B` for Wily).
- Boss defeated: F:$C05A `stage_clear_tally`: `$FE` at F:$C05E, then `$04` at F:$C071 (or `$00` at F:$C069 in game mode `$0A`).
- Stage select `$01`: 06:$B6DA; boss intro: SFX `$1C` at 06:$B775 then `$02` at 06:$B77A.
- Game over `$03`: F:$FAAD.
- MM1 has **no weapon-get screen** (MM1_WEAPONS.md section 5.3).

## Proposed `mm1_track_for`

```c
/* MM1 05:$9394: stage 0-5 (cut ice bomb fire elec guts) -> track */
static const uint8_t k_mm1_stage_track[6] = {0x05, 0x0F, 0x08, 0x07, 0x09, 0x0A};
static int mm1_track_for(uint8_t id, int stage)
{
    if (id <= 0x07) return k_mm1_stage_track[stage];
    switch (id) {
    case 0x0C: return 0x0D;     /* boss fight: Robot Master battle */
    case 0x10: return 0x02;     /* boss intro */
    case 0x13: return 0x04;     /* boss defeated: victory */
    case 0x14: return 0x03;     /* game over */
    case 0x16: return 0x00;     /* weapon get: MM1 has none; $00 is the nearest jingle (uncertain), or -1 */
    default: return -1;
    }
}
```

## Uncertain
- What game mode `$0A` is (the only user of track `$00`); the "weapon-get jingle" name is plasticsmoke's. If it is
  a long tune, map MM6 `$16` to `$04` or -1 instead.
- The aligned-diff count (2148/2433) came from a byte comparison of the two code blocks with MM1's $9000 base vs
  MM2's $8000; the per-routine equivalence was checked by reading the submit, stop and tick paths, not every routine.
- Whether poking `$41` from the port is safe inside `cyc_mod_isolate_begin` (it should be, as the isolation
  restores RAM) was not tested.
- Not run in an emulator or in the port.
