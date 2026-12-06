# Mega Man 4 sound engine (for `src/mm6_music.c`)

MM4 stage order (stage id `$22`): 0 Bright, 1 Toad, 2 Drill, 3 Pharaoh, 4 Ring, 5 Dust, 6 Dive, 7 Skull.

These notes let `src/mm6_music.c` run MM4's own music driver in isolation, the way it already runs MM2's and MM3's.

- **Sources:** the disassembly `mm4/src/bank1E.asm` (the driver), `fixed/fixed_system.asm` (the queue and the dispatcher), `fixed/fixed_game_loop.asm` (stage music), and the music call sites in banks $35, $38, $39 and $3D.
- **Checked against Rev 1:** every address here was checked against the player's Rev 1 ROM. Banks $1D/$1E/$1F and the fixed sound code are identical in Rev 0 and Rev 1.
- **Not run:** nothing here was run in an emulator.

**Conventions**
- File offsets include the 16-byte iNES header: bank n, address a → `0x10 + n*0x2000 + (a & $1FFF)`.
- "PRG offset" (as in `mm6_music.c`'s `op_off`) means without the header: `n*0x2000 + (a & $1FFF)`.

## Summary: it is the same driver family as MM3's

MM4's driver matches MM3's closely enough that the existing `Driver` struct takes it unchanged:

| | MM3 (current `k_drv[1]`) | MM4 |
|---|---|---|
| code bank at $8000 | $16 | **$1E** |
| data bank at $A000 | $17 | **$1F** |
| extra data bank (read through a virtual $C000-$DFFF window, swapped into $A000) | $18 | **$1D** |
| tick / command entries | $8000 / $8003 | **$8000 / $8003** (`JMP L_806C` / `JMP L_80FE`) |
| zero page | $C0-$D8 | **$C0-$D8** (25 bytes) |
| work RAM | $0700-$077F | **$0700-$077F** (128 bytes) |
| immediate bank operands inside the driver | bank-relative $0052 (#$18), $005F (#$17) | bank-relative **$0052 (#$1D), $005F (#$1F)** |
| stop command | $F0 | **$F0** |
| fade command | $F1 | **$F6, but it needs Y = $14** (see below) |

Proposed entry (`MM4_BANK(b)` = where the crossover loader puts MM4 PRG bank b):

```c
{0x78 /* alias, free pair: pick per mm6_crossover */, MM4_BANK(0x1E), 0x7A, MM4_BANK(0x1D), 0xC0, 0x19, 0x0700, 0x80, 0xF0, 0xF6,
 {MM4_BANK(0x1E) * 0x2000u + 0x52u, MM4_BANK(0x1E) * 0x2000u + 0x5Fu}, {0x1D, 0x1F}, {0x7A, 0x79}},
```

- `alias` + 1 must map MM4 bank **$1F**: MM6's C8C1 maps `alias` at $8000 and `alias+1` at $A000.
- `extra_alias` must map MM4 bank **$1D**.
- The `op_val` → `op_alias` pairs are #$1D → extra alias and #$1F → alias + 1.
- Pick alias numbers that do not collide with the MM2 ($72-$73) and MM3 ($74-$76) aliases.
- The shadow size `SHADOW_N = 0x19 + 0x80` already fits.

## Entry points and how a request reaches them

### In MM4 itself
- **Queueing a sound:** game code calls one of two routines.
  - `queue_sound` = `$F6BE` (fixed, file 0x7D6CE): A = id.
  - `queue_sound_param` = `$F6BC`: first stores A in `$D9`, then queues it. `$D9` is the id of the last *music* track. Game code compares against it (`CMP $D9`) to avoid restarting a track that already plays, e.g. at `$FDA4/$FDB0` and 3C:`$8AED`. The driver itself never reads `$D9`.
- **The ring buffer:** 8 entries at `$DC-$E3`. `$DA` is the write index and `$DB` the read index. `$88` marks a free slot. When the buffer is full, the request is dropped.
- **The dispatcher** `L_FF5C` runs from `bankswitch_apply` (`$FF37`) whenever `bank_pending` is set (the NMI sets it):
  1. Maps bank $1E at $8000 and bank $1F at $A000 (MMC3 R6/R7).
  2. Drains the ring. For each queued byte it sets `A` = the byte (and `Y` = $14 when the byte is `$F6`), then does `JSR $8003`.
  3. Does `JSR $8000` once (the tick), clears `bank_pending`, and restores the game banks.
  - Re-entrant calls only increment `bank_pending`.
- **Effect:** one tick per frame, and any number of commands before it, all in the same frame.

### Under `mm6_music.c`
- MM6's C8C1 (3E:C8C1) does `LDA $B0,X / JSR $8003` (at most one command per call), then `JSR $8000`. MM4's `$8003` takes the id in **A**, which matches.
- **Y:**
  - Song and effect starts and commands $F0-$F4 ignore Y.
  - Commands $F5, $F6 and $F7 take their parameter in **Y** (`L_81AE: STY $C3`). C8C1 does not touch Y, and `call_driver` currently passes `r.y = 0`.
  - MM4's fade is `$F6` with Y = $14 (the dispatcher forces it at `$FF90`). With Y = 0, `$F6` sets fade rate 0 and level 0, which means **no fade**.
  - Fix, if the fade matters: set `r.y = 0x14` in `call_driver` when `cmd == 0xF6` for MM4. Setting Y = $14 on every MM4 call is also harmless, because the other paths load Y themselves.
  - Otherwise use `fade = 0xF0` (an immediate stop).
- **MM6's own zero page:** C8C1 uses $B0+, $D9, $DA and $DB. The MM4 driver touches none of these, because its RAM ends at $D8. So, like MM3, there is no clash with MM6's queue bytes.

## RAM used by the driver (all of it is in the shadow)

| RAM | Use (from `bank1E.asm`) |
|---|---|
| `$C0` | bit 0 = command in progress (the tick returns at once while it is set: `$806C`); bit 1 = paused; bits 4-7 = fade accumulator |
| `$C1-$C6` | scratch / pointer for `L_803A`, the multiply and the dispatch |
| `$C7-$CA` | tempo: `$C7` ticks this frame, `$C8` fraction, `$C9.$CA` rate (a song start sets it to $01.99) |
| `$CB` | music transpose |
| `$CC` / `$CD` | master fade rate / level |
| `$CE` | priority of the effect that is playing |
| `$CF` | channel-active bits of the driver's own effects (bit 3 = SQ1 … bit 0 = noise) |
| `$D0/$D1` | effect stream pointer |
| `$D2-$D5` | effect delay and state |
| `$D6/$D7` | effect mode (bit 7 = loops) / id of the looping effect |
| `$D8` | global transpose (command $F7 = -param) |
| `$0700-$0727` | effect voices: index 0-3 per channel, stride 4 |
| `$0728-$077B` | music channels (the same arrays at +$28) |
| `$0750-$0753` / `$0754-$0757` | music track pointer lo / hi per channel |
| `$077C-$077F` | channel state flags ($FF = restart pending) |

- **APU:** the driver writes $4000-$400F (through `SQ1_VOL,Y`), $4001/$4005 (sweep off = $08), and $4015 = $0F.
- **No other RAM, no IRQ, no fixed-bank code:** it never writes $4017 or touches IRQ registers, and it calls nothing in the fixed bank (no `JSR`/`JMP` leaves $8000-$9FFF).

## How a track is requested and ticked

### Command `$8003` (`L_80FE`)
1. `INC $C0`, then `L_8106`, then `DEC $C0`.
2. **A ≥ $F0 — control command** (`$81AE`). The handler is chosen by `A & 7` through the RTS table at `$81B5`, with Y = the parameter.

   | cmd | effect |
   |---|---|
   | $F0 | clear all 4 track pointers, then "stop all" (MM4 sends it before a jingle or on death: fixed `$DC25`, 3A:`$8247`, 39:`$8084/$8148/$913A`) |
   | $F1 | stop all: effect priority, stream and loop cleared, transpose 0, active channels muted, APU reset |
   | $F2 | clear the music track pointers only |
   | $F3 | pause: `$C0` bit 1 set, channels muted |
   | $F4 | resume |
   | $F5 | fade flag: param bit 7 → `$C3` bit 7, then like $F6 |
   | $F6 | start a master fade: `$CC` = param. Param 0 means level 0 |
   | $F7 | transpose `$D8` = -param |

3. **A < $F0 — start a song or effect.** The id is first reduced modulo the count `$8A40` (= $47).
   - **Directory:** `$8A43 + 2*id` holds the **high** byte and `$8A44 + 2*id` the **low** byte. A null pointer means the id does not exist.
   - **Where the pointer points:**
     - below $A000: bank $1E itself (songs $00-$05);
     - $A000-$BFFF: bank $1F;
     - $C000-$DFFF: bank $1D, read through `L_803A`.
   - **First byte 0 = music.** Then follow 4 × (track pointer hi, lo), stored in channel order 3..0. The song start:
     - sets the tempo to $01.99;
     - clears the transpose and the fade;
     - clears `$0728-$077B`;
     - runs the APU reset `L_81F1`, which mutes the channels not held by an effect and flags the rest for restart.
   - **First byte non-zero = effect.** The byte is the priority, and bit 7 means the effect loops.
     - If its priority is lower than the one playing (`$CE`), it is ignored.
     - Otherwise the stream starts at header + 1 and `$0700-$0727` is cleared.

### Tick `$8000` (`L_806C`)
1. Returns at once if `$C0` bit 0 is set.
2. Runs the effect stream (`L_8252`) if `$D0/$D1` is set.
3. Adds the tempo, `$C8 += $CA` (carry into `$C9`), to get `$C7` = the ticks to run this frame.
4. Then, for channels 3..0:
   - it ticks the effect voice (`$82DE`) and the music channel (`$8393`);
   - a channel held by an effect (`$CF`) keeps the music running silently underneath it.
5. Finally it steps the master fade.

### Track format
This is reference only; the driver interprets it.
- Events below $20 are commands (25-entry table `$84A7`). Other bytes are `dddnnnnn` notes.
- Duration tables: `$8915` (triplet) and `$891C`.
- Pitch table: `$8923`.
- Instruments: pointer at `$8A41/$8A42` → `$8AD1`, 8 bytes each.

## Bank switching inside the driver

**One place switches banks.** `L_803A` (`$803A`) reads one track byte at A(hi):Y(lo).
- **Pointers below $C000** are read directly.
- **Pointers from $C000 to $DFFF:**
  1. Subtract $20 from the high byte.
  2. `LDA #$07 / STA $8000 / LDA #$1D / STA $8001` maps bank $1D at $A000.
  3. Read the byte.
  4. `LDA #$07 / STA $8000 / LDA #$1F / STA $8001` maps $1F back.
- **The immediate operands:**

  | operand | address | bank-relative offset | Rev 1 file offset |
  |---|---|---|---|
  | `#$1D` | `$8052` | $0052 | 0x3C062 |
  | `#$1F` | `$805F` | $005F | 0x3C06F |

  These are the same bank-relative offsets as MM3's driver (`0x52`/`0x5F`), so the existing `op_off` override mechanism works as it does for MM3.
- **No other `STA $8001`** appears in the driver code: the only two `8D 01 80` stores in bank $1E are these.

## Track ids

### Music
From `$C85B` (fixed bank, file 0x7C86B) and the call sites. The id is the value given to `queue_sound(_param)`; the addresses are those of the `LDA #id`.

| Use | MM4 id | Source |
|---|---|---|
| Bright Man stage (stage 0) | $00 | `$C85B[0]` |
| Toad Man stage (1) | $01 | `$C85B[1]` |
| Drill Man stage (2) | $03 | `$C85B[2]` |
| Pharaoh Man stage (3) | $04 | `$C85B[3]` |
| Ring Man stage (4) | $02 | `$C85B[4]` |
| Dust Man stage (5) | $07 | `$C85B[5]` |
| Dive Man stage (6) | $05 | `$C85B[6]` |
| Skull Man stage (7) | $06 | `$C85B[7]` |
| **Boss fight** | **$11** | see below |
| Boss intro (stage-select boss presentation) | $0F | 39:`$9050` (`LDA #$0F / JSR queue_sound_param`) |
| Weapon get | $14 | 39:`$8D3B` |
| Boss defeated (victory fanfare / stage clear) | $0C | 35:`$895F`, `$8E6A`, `$9071`, `$931A` |
| Game over | $0E | 39:`$8F00` |
| Password screen | $0D | 39:`$8E82`, `$8F0D`, `$9675` |
| Item / adaptor collected (jingle) | $3A | 3B:`$9C6B` |
| Final-stage boss fight (stage $0F) | $45 | `$FDA2` |
| Cossack / Wily maps | $3C / $3B | 39:`$81B8`, `$838A` / `$842D` |

**The boss fight track is $11.**
- **Where it is started:** `player_death_freeze` (`$FD9C`, fixed) is misnamed in the disassembly.
  - Every boss calls it when it appears: the Robot Master handler at 35:`$880D`, the other bosses at 35:`$802D/$8487/$8A52/$8CC5/$94EB`, 38:`$9858` and 3D:`$9148/$965D/$9A91` (addresses of the `JSR $FD9C`).
  - It queues **$11** with `queue_sound_param` (or $45 on stage $0F), unless `$D9` already equals it.
  - It also puts the player in state $09, the freeze while the boss meter fills.
- **It is not the death jingle:**
  - player death plays `$F0` followed by effect `$25` (3A:`$8247`, fixed `$DC25`);
  - the boss code calls `$FD9C` and then fills the meter with sound $29.
- The disassembly's tables call $11 "death jingle". That label is wrong.

### Other notes
- **Which ids are music:** every id from $06 to $16 is music (first byte 0). $00-$05 are music too, stored in bank $1E.
  - Ids $17-$43 are effects, except $3A, $3B, $3C, $3F and $43, which are music.
  - $45 and $46 are music; $44 is empty.
- **Ids $10, $12, $13** are music. $13 is the ending cast recap (LDA at 1B:`$8364`). $10 and $12 have no call site in the ROM (unused or unnamed, **unverified**).

### Proposed `mm4_track_for` (MM6 request id → MM4 track)

```c
static const uint8_t k_mm4_stage_track[8] = {0x00, 0x01, 0x03, 0x04, 0x02, 0x07, 0x05, 0x06};  /* $C85B */
static int mm4_track_for(uint8_t id, int stage)
{
    if (id <= 0x07) return k_mm4_stage_track[stage];
    switch (id) {
    case 0x0C: return 0x11;     /* boss fight */
    case 0x10: return 0x0F;     /* boss intro */
    case 0x13: return 0x0C;     /* boss defeated: victory fanfare */
    case 0x14: return 0x0E;     /* game over */
    case 0x16: return 0x14;     /* weapon get */
    default: return -1;
    }
}
```

**MM4 sound effects on MM6 ids.**
- The hook passes MM6's effect ids ($23-$EF) to MM6's own driver, as before.
- For an MM4 stage's own entity sounds, the MM4 effect ids are listed in `MM4_WEAPONS.md` (weapons). For enemies, see R1/R2.
- MM4 effects share `$CF` with MM4 music inside the shadow, exactly like MM3.

## Uncertainties

1. **Track ids $10 and $12:** no call site was found, so what they are is unknown.
2. **The $F6 fade under C8C1:** whether it sounds right with Y forced to $14 has not been checked by ear.
3. **Effect priorities:** MM4 effects started inside the isolated driver (if the port ever queues them) obey the `$CE` priority rule. This was read from the code only.
