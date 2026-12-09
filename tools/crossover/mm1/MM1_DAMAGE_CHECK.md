# MM1 damage check (polish pass, worker P3)

A test-only check of the damage every MM1 enemy and boss takes in the MM6 port, weapon by weapon, against MM1's own
tables. Nothing was fixed. Build: the tree as of the start of the polish pass (clean, same as commit d4cf439), built
once to a private directory; P1/P2 edits made after that are not covered.

## Method

- **Expected values** come from the ROM (headerless offset `0x1C000 + addr - 0xC000`):
  - enemies: fixed `$FC51 + $3B*weapon + type`, weapon order P C I B F E G (buster, Cutter, Ice, Bomb, Fire, Thunder, Arm);
  - bosses: fixed `$FDEE[mode*8 + w]`;
  - boss iframes: `$C994` (Cut 63, Ice 30, Bomb 30, Fire 30, Elec 63, Guts 30).
- **Static check.** The `dmg1` row of every MM1 kind in the generated `src/mm6_enemies_data.h` equals the ROM row, for all
  MM1 kinds used in the six stages and all six boss rows. There are no static mismatches.
- **Runtime check.** Each run uses the emulator with `--frame-log` and a cheat route:
  - The player is held in place with invincibility held ($00A2), so knockback does not drop weapon presses.
  - Every slot whose `O_TYPE` is the target's MM6 type has its position (shot lane, +$30 px) and hp held. hp is held at
    $64 for enemies and $1B for bosses.
  - Weapons come from the X1:R cycle: one weapon per run, 4 shots, 10 for Mambu. MM2-MM4 weapons are set with
    `POKE 0699`, and the MM5 Super Arrow with L.
  - Every run was checked against the shot kinds in slots 1-7 ($5B1+slot), so a dropped weapon press cannot pass as a
    result.
  - Measured damage is the drop of `O_HP` from the held value on the frame of the hit. Bosses use slot 8 only, because
    their projectiles share the body's type.
  - Settings: `MM6_WPN_BEATEN=FFFFFFFFFFFF` and `MM6_WPN_MAGNET=1`.
- **How to read the cells:**
  - A cell is `expected / measured (hits seen)`.
  - Expected 20 is a one-hit kill in MM1 (20 hp). Measured values are per hit, not a kill, because hp is held.
  - Cutter cells often show 2 hits per throw (one going out, one coming back). That is MM1 behaviour: the `$0580` guard
    limits a shot to one application per overlap, and the boomerang overlaps twice.
  - Ice is 0 in MM1's table for every normal enemy (it freezes instead). Magnet has no enemy collision. A measured 0 for
    both is a pass.

## Per-stage results (normal enemies)

Columns P C I B F E M are buster, Rolling Cutter, Ice Slasher, Hyper Bomb, Fire Storm, Thunder Beam and Magnet Beam.

### Cut Man

| type | name | page | P | C | I | B | F | E | M |
|---|---|---|---|---|---|---|---|---|---|
| 00 | Bunby Heli | 1 | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 02 | Kamadoma | 8 | 20 / 20 (4) | 20 / 20 (12) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 04 | Adhering Suzy (vertical) | 9 | 4 / 4 (4) | 20 / 20 (2) | 0 / 0 | 20 / 20 (2) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 05 | Screw Bomber (floor) | 20 | 7 / 7 (4) | 20 / 20 (5) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 09 | Big Eye | 18 | 1 / 1 (4) | 1 / 1 (8) | 0 / 0 | 4 / 4 (4) | 1 / 1 (4) | 4 / 4 (4) | 0 / 0 |
| 0A | Mambu | 16 | 20 / 20 (1) | 20 / 20 (2 of 10) | 0 / 0 | 20 / 20 (3) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 0B | Blaster (facing left, delayed) | 3 | 20 / 20 (3) | 20 / 20 (3) | 0 / 0 | 20 / 20 (3) | 20 / 20 (2) | 20 / 20 (2) | 0 / 0 |
| 11 | Super Cutter | 7 | 4 / 4 | 4 / 4 | 0 / 0 | 20 / 20 (4) | 4 / 4 | 2 / 2 | 0 / 0 |
| 16 | Screw Bomber (ceiling) | 21 | 7 / 7 (4) | 20 / 20 (4) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 17 | Blaster (facing right, delayed) | 5 | not seen here: covered on Bomb page 7 | | | | | | |
| 1C | Super Cutter launcher | 7 | 2 | 2 | 0 | 20 | 2 | 1 | 0 |
| 21 | Adhering Suzy (horizontal) | 10 | 4 / 4 (4) | 20 / 20 (4) | 0 / 0 | 20 / 20 (4) | 20 / 20 (8) | 20 / 20 (5) | 0 / 0 |
| 22 | Blaster (facing left) | 4 | 20 / 20 (4) | 20 / 20 (2) | 0 / 0 | 20 / 20 (2) | 20 / 20 (3) | 20 / 20 (3) | 0 / 0 |
| 2D | Enemy bullet | - | all 0 | | | | | | |

Notes on the Cut Man table:

- **Super Cutter.** The Super Cutter was tested in flight. Its player was held at 07:60,C4, and every hit to each live
  cutter was 4 / 4 / 0 / 20 / 4 / 2, as the table expects.
- **1C launcher.** The 1C launcher is invisible and not shootable (flags $20). No weapon hit it, and that matches MM1.
- **Mambu.** Mambu clanks while closed: `guarded_hit_clank`, which the port runs through `CLS_DEFLECT`. Only hits in its
  open phase count, which explains the low hit counts.
  - The first Cutter run showed 0 hits, but the frame log showed that the cutter's arc passed 23 px above and 17 px
    below the held target. It was a geometry miss, not a damage miss.
  - With the target moved into the arc, the Cutter hit twice in the open phase for 20 each.
- **Bomb column.** The Bomb was 0 at first on Kamadoma page 8, Blaster page 3 and some others. Each case was a target held
  away from where the bomb comes to rest. Rerun with the target at the bomb's rest point, every one gave 20, as expected.

### Ice Man

| type | name | page | P | C | I | B | F | E | M |
|---|---|---|---|---|---|---|---|---|---|
| 03 | Gabyoall | 5 | 0 / 0 | 20 / 20 (4) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 04 | Adhering Suzy (vertical) | 9 | 4 / 4 (4) | 20 / 20 (4) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 07 | Pepe | 20 | 20 / 20 (4) | 20 / 20 (5) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 09 | Big Eye | 18 | 1 / 1 (4) | 1 / 1 (8) | 0 / 0 | 4 / 4 (4) | 1 / 1 (4) | 4 / 4 (4) | 0 / 0 |
| 10 | Appearing-block generator | 10 | 20 (table) / no hit: not shootable (flags $20), as in MM1 | | | | | | |
| 13 | Foot Holder | 14 | 0 / 0, all weapons (flags $42: not shootable) | | | | | | |
| 14 | Crazy Razy (spawn record) | 2 | 7 / 7 / 0 / 20 / 20 / 20 / 0: **not tested** (see "Untested") | | | | | | |
| 1D | Crazy Razy upper body | 2 | 20 / 20 / 0 / 20 / 20 / 20 / 0: **not tested** | | | | | | |
| 1E | Crazy Razy legs | 2 | 7 / 7 / 0 / 20 / 20 / 20 / 0: **not tested** | | | | | | |
| 1F | Crazy Razy head (flying) | 2 | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 | 20 / 20 (8) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 20 | Crazy Razy shot | - | all 0 | | | | | | |
| 27 | Appearing block | 10 | 0 / 0, all weapons. The only hp changes were the blocks re-spawning at 20 hp. | | | | | | |
| 29 | Crazy Razy legs (dying) | 2 | 4 / 4 / 0 / 20 / 20 / 20 / 0: **not tested** | | | | | | |

### Bomb Man

| type | name | page | P | C | I | B | F | E | M |
|---|---|---|---|---|---|---|---|---|---|
| 02 | Kamadoma | 1 | 20 / 20 (4) | 20 / 20 (15) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (6) | 0 / 0 |
| 03 | Gabyoall | 12 | 0 / 0 | 20 / 20 (4) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 05 | Screw Bomber (floor) | 5 | 7 / 7 (4) | 20 / 20 (4) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 08 | Killer Bomb | 14 | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 0A | Mambu | 15 | same kind as Cut page 16 (above). Here the player died at the checkpoint, so it was not rerun. | | | | | | |
| 0B | Blaster (facing left, delayed) | 10 | same kind as Cut page 3. Weapon presses were dropped here, so only P was measured: 20 / 20. | | | | | | |
| 0D | Bombombomb launcher | 3 | 0 / 0, all weapons (flags $22: not shootable) | | | | | | |
| 12 | Sniper Joe | 17 | 2 / 2 (1) | 4 / 4 (4) | 0 / 0 | 20 / 20 (3) | 4 / 4 (2) | 7 / 7 (2) | 0 / 0 |
| 17 | Blaster (facing right, delayed) | 7 | 20 / 20 (3) | 20 / 20 (1) | 0 / 0 | 20 / 20 (2) | 20 / 20 (3) | 20 / 20 (2) | 0 / 0 |
| 1A | Enemy bullet | - | all 0 | | | | | | |
| 21 | Adhering Suzy (horizontal) | 21 | same kind as Cut page 10. On page 21 the player is on a ladder and cannot fire. | | | | | | |
| 23 | Blaster (facing right) | 7 | 20 / 20 (1) | 20 / 20 (1) | 0 / 0 | 20 / 20 (3) | 20 / 20 (2) | 20 / 20 (2) | 0 / 0 |
| 26 | Bombombomb fragment | 3 | 0 / 0, all weapons | | | | | | |
| 28 | Killer Bomb shrapnel | - | all 0 | | | | | | |

### Fire Man

| type | name | page | P | C | I | B | F | E | M |
|---|---|---|---|---|---|---|---|---|---|
| 03 | Gabyoall | 13 | 0 / 0 | 20 / 20 (4) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 05 | Screw Bomber (floor) | 0 | 7 / 7 (4) | 20 / 20 (5) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 08 | Killer Bomb | 12 | 20 / 20 (4) | 20 / 20 (5) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 0C | "Thrower" beam | 5 | 20 (table) / no hit: not shootable (flags $02 / $20), as in MM1 | | | | | | |
| 0E | Track fireball | 11 | 20 (table) / no hit: not shootable (flags $52) | | | | | | |
| 0F | Flame pillar | 3 | 0 / 0, all weapons (immune in MM1) | | | | | | |
| 16 | Screw Bomber (ceiling) | 16 | 7 / 7 (4) | 20 / 20 (5) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 18 | Fire nozzle flame | 5 | 20 (table) / no hit: not shootable (flags $02) | | | | | | |
| 31 | Changkey | 14 | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 32 | BG palette cycler | - | all 0, no hitbox | | | | | | |

### Elec Man

| type | name | page | P | C | I | B | F | E | M |
|---|---|---|---|---|---|---|---|---|---|
| 02 | Kamadoma | 15 | 20 / 20 (4) | 20 / 20 (6) | 0 / 0 | 20 / 20 (8) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 03 | Gabyoall | 1 | 0 / 0 | 20 / 20 (4) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 06 | Watcher (closed) | 9 | 20 / 20 (4) | 20 / 20 (8) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (8) | 0 / 0 |
| 09 | Big Eye | 19 | 1 / 1 (4) | 1 / 1 (8) | 0 / 0 | 4 / 4 (4) | 1 / 1 (4) | 4 / 4 (4) | 0 / 0 |
| 0C, 24 | Long beams | 2 | 20 (table) / no hit: not shootable (visible flags $02, invisible $20), as in MM1 | | | | | | |
| 10 | Appearing-block generator | 5 | no hit (flags $20) | | | | | | |
| 19, 25 | Short beams | 7 | no hit (flags $02 / $20) | | | | | | |
| 27 | Appearing block | - | all 0 | | | | | | |
| 2A | Watcher (open) | 9 | 20 / 20 / 0 / 20 / 20 / 20 / 0: **not tested** (not caught open in the runs) | | | | | | |
| 2B | Watcher spark | - | all 0 | | | | | | |
| 42 | Magnet Beam pickup | - | an item, not an enemy | | | | | | |

### Guts Man

| type | name | page | P | C | I | B | F | E | M |
|---|---|---|---|---|---|---|---|---|---|
| 00 | Bunby Heli | 5 | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 | 20 / 20 (4) | 20 / 20 (4) | 20 / 20 (4) | 0 / 0 |
| 01 | Met | 0 | 20 / 20 (2) | 20 / 20 (2) | 0 / 0 | 20 / 20 (2) | 20 / 20 (2) | 20 / 20 (2) | 0 / 0 |
| 09 | Big Eye | 13 | 1 / 1 (4) | 1 / 1 (8) | 0 / 0 | 4 / 4 (4) | 1 / 1 (4) | 4 / 4 (4) | 0 / 0 |
| 15 | Pickelman | 7 | 2 / 2 (4) | 2 / 2 (7) | 0 / 0 | 20 / 20 (3) | 20 / 20 (3) | 4 / 4 (3) | 0 / 0 |
| 2C, 2E, 2F, 30 | Lift, pickaxe, lift sound on/off | - | all 0; the pickaxe is a projectile and the others have no hitbox | | | | | | |

### Super Arm (G column)

The Arm was tested in the Cut stage, which has liftable blocks: lift, throw at a held target, and the debris hits.

| target | expected | measured |
|---|---|---|
| Bunby Heli (00), 3 slots | 20 | 20 on each (thrown block) |
| Big Eye (09) | 7 | 7 |

## Bosses

Each cell is expected / measured, per hit. Measured `O_HP` is MM1 hp - 1 (27 = full). Every hit (a 0 included) sets
the boss iframes ($0640), and the measured gaps between hits fit $C994: Cut and Elec take one Cutter hit per throw (63
frames), the others two (30).

| boss | P | C | I | B | F | E | G (Arm) | M | iframes |
|---|---|---|---|---|---|---|---|---|---|
| Cut Man | 3 / 3 | 1 / 1 | 0 / 0 (iframes set) | 2 / 2 | 3 / 3 | 1 / 1 | 14 / 14 | 0 / no hit | 63 |
| Ice Man | 1 / 1 | 2 / 2 | 0 / 0 (iframes set) | 4 / 4 | 1 / 1 | 10 / 10 | 0 / - | 0 / no hit | 30 |
| Bomb Man | 2 / 2 | 2 / 2 | 0 / 0 (iframes set) | 1 / 1 | 4 / 4 | 2 / 2 | 0 / - | 0 / no hit | 30 |
| Fire Man | 2 / 2 | 2 / 2 | 4 / 4 | 1 / 1 | 1 / 1 | 1 / 1 | 0 / - | 0 / no hit | 30 |
| Elec Man | 1 / 1 | 10 / 10 | 0 / 0 (iframes set) | 2 / 2 | 1 / 1 | 1 / 1 | 4 / 4 | 0 / no hit | 63 |
| Guts Man | 2 / 2 | 1 / 1 | 0 / 0 (iframes set) | 10 / 10 | 2 / 2 | 1 / 1 | 1 / 1 | 0 / no hit | 30 |

Notes on the bosses:

- The Arm was tested where the room has blocks: Cut, Elec and Guts. The Ice, Bomb and Fire rooms have no blocks, in MM1
  too.
- In this build the Cut room's block could be lifted only with the player held at 17:18,B4.

## Crossover weapons (the MM1 buster-unit rule)

The rule, from `en_take_hits` in `src/mm6_enemies.c`:

- Weapons from other games do `unit * (v & 0x0F)`.
- `unit` is the type's buster damage, `dmg1[0]`. When the buster entry is 0, it is the first nonzero MM1 weapon entry.
- MM1 values can exceed 20 per hit; in play, anything of 20 or more is a kill.

| target (buster unit) | Super Arrow (MM5) | Metal Blade (MM2) | Needle Cannon (MM3) | Pharaoh Shot (MM4) |
|---|---|---|---|---|
| Bunby Heli, Cut p1 (20) | 40 | 40 | 20 | 20 |
| Gabyoall, Ice p5 (0, so unit = 20 from the Cutter) | 40 | 40 | 20 | 20 |
| Mambu, Cut p16 (20) | 40 | 40 | 20 | 20 |
| Blaster, Cut p3 (20) | 40 | 40 | 20 | 20 |
| Kamadoma, Cut p8 (20) | arrow missed (no overlap) | 40 | 20 | 20 |
| Suzy, Cut p9 (4) | not selected (buster fired) | 8 | 4 | 4 |
| Screw Bomber, Cut p20 / Fire p0 (7) | 14 | 14 | 7 | 7 |
| Super Cutter, Cut p7 (4) | 8 | - | - | - |
| Big Eye, Cut p18 (1) | 2 | 2 | 1 | 1 |
| Sniper Joe, Bomb p17 (2) | 4 | 4 | 2 | 2 |
| Pickelman, Guts p7 (2) | not selected (buster fired) | 4 | 2 | 2 |

Every measured value is 2 units for the Arrow and Metal Blade and 1 unit for the Needle and Pharaoh, so the rule holds.

On bosses (`en_boss_hits`, stage >= 32), weapons from other games do the boss's buster damage, unless the `mm6_weak`
chart picks a themed value. Measured:

| boss | Arrow | Metal | Needle | Pharaoh |
|---|---|---|---|---|
| Cut | 3 | 3 | 3 | 3 |
| Ice | 1 | 1 | 1 | 4 (pick) |
| Bomb | 2 | 2 | 2 | 3 (pick) |
| Fire | 2 | 2 | 2 | 2 |
| Elec | 1 | 4 (pick) | 1 | 1 |
| Guts | 2 | 2 | 2 | 2 |

All of these match the code path.

## Mismatches

**No damage mismatches against MM1's tables were found.** Every tested enemy and every boss/weapon pair took the ROM
table's value. Each non-shootable kind took no hits, as its MM1 flags say. The items below are deviations or nits, each
with its code path:

1. **The charged MM6 buster does 3x the MM1 buster entry, and value $14 does 2x.**
   - Code path: `en_take_hits`, `game == 1`, `src/mm6_enemies.c` ~l.1157-1158, and `en_boss_hits`, ~l.1289-1290.
   - MM1 has no charge shot. This is by design, a crossover rule rather than an MM1 rule; it was seen on Big Eye as 3.
2. **The `unit` comment does not match the code.**
   - Code path: `src/mm6_enemies.c` ~l.1155. The comment says "the smallest MM1 weapon damage when the buster does 0", but
     the loop stops at the first nonzero entry (`i < 7 && !unit`).
   - There is no effect on MM1 data: the only buster-0 kind with nonzero entries is Gabyoall (03), whose entries are all
     20. It is a code nit only.

## Untested or partly tested

- **Crazy Razy 14 / 1D / 1E / 29 (Ice page 2).** These split before the player can shoot them, so they could not be
  tested.
  - Cause: with the player held to the right of the spawn, the record (14) converts at once into legs-dying (29) plus
    the upper body, which becomes the head (1F). This is MM1's own rule in `ai_bomber_convert`, 05:$B1DA: "if it spawns
    facing right, the legs become 29 and the upper body is released at once". It is not a port bug.
  - The head (1F) was tested and matches.
  - Testing these would need the player placed left of the spawn.
- **Watcher open (2A).** The Watcher was never caught open during the runs.
- **Bomb-stage repeats.** Mambu on Bomb page 15, Blaster 0B on Bomb page 10 and Suzy-H on Bomb page 21 were not
  measured. These are the same kinds measured on the Cut stage.
- **Arm on Ice / Bomb / Fire Man.** Their rooms have no blocks.
- **Freeze.** The Ice Slasher freeze (timer $FF) was not measured. Only its 0 damage was.
