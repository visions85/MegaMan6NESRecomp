# Mega Man 3 weapons (for the MM6 crossover)

These notes are for re-creating MM3's eight Robot Master weapons and Rush Coil / Marine / Jet in C, fired by MM6's Mega Man in MM6's engine, the same way the MM2 weapons were done (`../weapons/MM2_WEAPONS.md`, `src/mm6_weapons.c`).

- Machine-readable companion: `mm3_weapons.json`. It has the same numbers, the enemy list with per-id damage for every weapon, and every weapon sprite frame in the `../weapons/mm2_weapons.json` frame format (tiles resolved to file offsets), so a copy of `gen_weapon_data.py` can read it.
- Sources: the labelled disassembly `mm3/src` (it rebuilds byte-identical to `Mega Man 3 (USA).nes`), mainly `fixed/player_states.asm`, `fixed/collision.asm`, `fixed/movement.asm`, `bank1C_1D_entity_ai.asm` and `bank02` (menu). Labels and addresses below are from that source.
- Sprite, CHR, palette and table data were read from the ROM. Only offsets and small numbers are recorded here; read graphics and tables from the player's ROM at runtime.
- Nothing here was checked in an emulator. Statements are from code reading; doubtful points are marked **(unverified)**.

## Conventions

- **file offsets** INCLUDE the 16-byte iNES header.
  - MM3 is MMC3 with 32 PRG banks of 8 KB: bank n, address a → `file = 0x10 + n*0x2000 + (a & $1FFF)`.
  - Fixed $C000-$FFFF (banks $1E/$1F): `file = a + 0x30010`.
  - Entity AI pair $1C/$1D at $8000-$BFFF: `file = 0x38010 + (a - $8000)`.
  - **CHR-ROM** (128 KB) starts at file `0x40010`. 1 KB CHR bank b = `0x40010 + b*0x400`; tile t of that bank = `+ (t & $3F)*16`.
- **speeds**: `whole.sub` hex (sub/256 px per frame).
  - x speed is a magnitude applied in the direction of `ent_facing` (1 = right, 2 = left; bit 3 = moving down, used by the weapon AIs for vertical direction).
  - The directional movers (`move_sprite_up/down`) also use y speed as a magnitude.
  - The gravity movers use **y speed positive = UP** (`y -= y_vel`), like MM2.
- **gravity**: entities `y_vel -= $00.55` per frame (0.332 px/f²), clamped at `$F9.00` (-7) except anim $13 (teleport beam, unclamped). Player gravity is $00.40.
- **timing**: frames at 60 Hz. Animation `duration = ticks+1`.
- **positions**: entity (x, y) is the object's origin. Shots spawn at **Mega Man's y exactly** and x ± offset (+$0F right / -$10 left; Rush +$17 / -$18).
- **frames** (JSON): same as the MM2 file: x, y = offset of the 8x8 sprite's top-left from the origin, drawn facing LEFT; facing right toggles hflip and uses `x' = -x-8`. MM3 stores a separate pre-mirrored offset set (layout id + 1); it was checked to equal `-x-8` for every frame here. A sequence entry with `end:true` (sprite def 0) deletes the object.
- **energy units**: MM3 weapon energy is 0-28 units, the same scale as MM2. MM6 stores 0-27 (`$1B` full).

## Engine overview (shared by all weapons)

### RAM

| What | Where |
|---|---|
| current weapon | `$A0`: 0 P, 1 Gemini, 2 Needle, 3 Hard, 4 Magnet, 5 Top, 6 Snake, 7 Rush Coil, 8 Spark, 9 Rush Marine, 10 Shadow, 11 Rush Jet |
| energy | `$A2 + id` (`$A2` itself is Mega Man's HP): $A3 GE, $A4 NE, $A5 HA, $A6 MA, $A7 TO, $A8 SN, $A9 RC, $AA SP, $AB RM, $AC SH, $AD RJ. Value = `$80 | units` (`$9C` = full 28); **`$00` = not owned** (bit 7 = owned). |
| fractional cost counter | `$B5`, shared by all weapons; reset to 0 when a different weapon is chosen in the menu |
| Needle autofire | `$1F`: $E0 while B is up, +$20 per frame while held; wrapping to 0 with Needle selected injects a B press |
| shot parity | `$3B`: +1 per shot spawned by `init_weapon` (Needle's y offset alternates on it) |
| Spark freeze | `$5B` / `$5C`: enemy slot frozen by the Spark in weapon slot 1 / 2 |
| menu | page `$B4` (0 / 6), cursor `$A1` |

Weapon slots are entity slots **1-3**; slot 0 is Mega Man. Enemies use $10-$1F.

### Ownership and refills

- New game: only Rush Coil is owned.
- Beating a Robot Master gives his weapon; **Needle Man also gives Rush Jet, Shadow Man gives Rush Marine**.
- Stage select (and stage start) refills every owned weapon to 28.
- Weapon energy pickups (small +2, large +10) fill the current weapon, 1 unit per 4 frames.

### Weapon menu

- Two pages of six, two columns:

  | page 1 | | page 2 | |
  |---|---|---|---|
  | P | GE | SN | RC |
  | NE | HA | SP | RM |
  | MA | TO | SH | RJ |

- Labels are two menu-font tiles each (font: '0'-'9' = $00-$09, 'A'-'Z' = $0A-$23), from `$A5D8`/`$A5E4` bank 02 (file 0x045E8 / 0x045F4): P, GE, NE, HA, MA, TO, SN, RC, SP, RM, SH, RJ.
- Icons are **sprites**, two blink frames per weapon (`weapon*2 + (frame_counter & 8 ? 1 : 0)`), pointers `$A690`/`$A6AE` bank 02, records `(y, tile, attr, x)` ending at y ≥ $80. Tiles come from the menu sprite banks: $EA = CHR $74, $EB = $0B, $EC = $12, $ED = $1C. Every weapon icon is 4 sprites (a 16x16 picture); the three Rush entries share one 11-sprite Rush head (`$A856`, file 0x04866). Icon sprites with resolved tile offsets are in the JSON (`menu_icon`).
- Start with a Rush weapon selected removes Rush (slot 1) and opens the menu. Otherwise the pause is refused while any weapon slot 1-3 is active.

### Firing

`weapon_fire` $D0DA (file 0x3D0EA), on a new B press (Needle: also autofire):

1. If the current weapon's energy `& $1F` is 0 → nothing.
2. Find a free slot from `weapon_max_shots[w]` ($D33D) down to 1. None free → nothing.
3. `decrease_ammo` $DECE (cost, below).
4. Jump to the weapon's init (`$D303`/`$D30F`).

Shared `init_weapon` $D103 (file 0x3D113):

- shoot-pose timer 16 frames; player OAM id + 1 (shooting pose; Shadow uses +2, the throwing pose);
- sound `weapon_fire_sound[w]` ($D349): P $15, GE $2B, NE $15, HA $15, MA $2A, TO $2C, SN $15, SP $2D, SH $2E, Rush $15;
- entity flags `$90 | hflip`, anim `weapon_OAM_ID[w]` ($D323), routine `weapon_main_ID[w]` ($D32F), x speed 04.00, y speed 0, facing = Mega Man's;
- x = player x + $0F / - $10, y = player y; `$3B`++.

| w | max shots ($D33D) | anim ($D323) | routine ($D32F) | slots |
|---|---|---|---|---|
| P | 3 | $18 | $01 | 3,2,1 |
| GE | 1 (but fills 1-3) | $9F | $84 | 1 (+2,3 overwritten) |
| NE | 3 | $A2 | $01 | 3,2,1 |
| HA | 1 | $AC | $85 | 1 |
| MA | 2 | $97 | $83 | 2,1 |
| TO | 0 | - | - | none (no shot) |
| SN | 3 | $A5 | $86 | 3,2,1 |
| SP | 2 | $9C | $87 | 2,1 |
| SH | 1 | $9E | $88 | 1 |
| RC/RM/RJ | 3 | (Rush in slot 1, else buster $18) | | |

### Energy cost

`decrease_ammo` $DECE: `$B5`++; when `$B5` reaches `weapon_framerate[w]` ($DF27, file 0x3DF37) it is reset and `weapon_cost[w]` ($DF1B, file 0x3DF2B) units are taken (clamped at 0).

| weapon | cost | per | i.e. |
|---|---|---|---|
| Gemini Laser | 2 | 1 shot | 2 / shot (14 shots) |
| Needle Cannon | 1 | 4 shots | ¼ / shot (112 shots) |
| Hard Knuckle | 2 | 1 shot | 2 / shot (14) |
| Magnet Missile | 2 | 1 shot | 2 / shot (14) |
| Top Spin | 0 at activation | | drained per contact (see Top Spin) |
| Search Snake | 1 | 2 shots | ½ / shot (56) |
| Spark Shock | 1 | 1 shot | 1 / shot (28) |
| Shadow Blade | 1 | 2 shots | ½ / shot (56) |
| Rush Coil | 3 | 1 bounce | free to summon; 3 per bounce (9 bounces) |
| Rush Marine | 1 | 30 frames | free to summon; 1 per 30 f while ridden (14 s) |
| Rush Jet | 1 | 30 frames | free to summon; 1 per 30 f while standing on it (14 s) |

- Rush ids (odd ids 7/9/11) skip the charge at fire time; the Rush handlers call `decrease_ammo_tick` themselves.
- When a Rush weapon runs dry: Jet → slot 1 deleted (Rush gone, Mega Man falls); Marine → Mega Man dismounts (`$EB`=2, anim $01, state 0), slot 1 deleted.

### Per-frame update

`process_sprites` runs each slot's routine (bank $1C/$1D). Shots are deleted when:

- their x is on a different screen than the camera (`ent_x_scr != camera screen`, **no off-screen margin**), or their y screen byte is nonzero;
- the animation reaches sprite def 0;
- they hit something (always, see below).

### Hitting enemies

`check_weapon_hit` $8102 bank $1C (file 0x38112), called for every enemy:

- Only **weapon slots 1-3** are tested (`check_sprite_weapon_collision` $FB7B). Slots with routine $0F (deflected) or anim $13 / $D7-$D9 (Rush) are skipped.
- The shot is a **point**. Hit if `|shot.x - enemy.x| < width` and `|shot.y - enemy.y| < height`, with width/height from `hitbox_weapon_widths` $FC23 / `hitbox_weapon_heights` $FC03 indexed by the target's `ent_hitbox & $1F`. Shot size does not matter (a 24x24 Spark spark hits exactly like an 8x8 pellet).
- The target needs `ent_hitbox & $60`: bit 6 = can be damaged, bit 5 = always tinks. AIs flip these bits at run time (Met, Hammer Joe, shields).
- Damage = `damage_table[w][target ent_routine]` (bank $0A, below). Damage is by **routine**, not by enemy id; ids sharing a routine share damage.
- **0 → tink**: sound $19, the shot becomes routine $0F (`main_linear_projectile`), facing flipped (keeps its x speed), y speed $FC.00 (4 px/f up), hitbox 0. It flies off screen.
- Otherwise: hp -= damage, hit sound, and **the shot is always deleted — even on a kill. MM3 has no piercing weapon.** For Gemini Laser all three slots are deleted.
- After a hit the enemy is ignored for the hit ack time: `ent_hp` bits 5-7 = $20 (one frame; the enemy is not drawn that frame) for normal enemies; on Robot Master / Doc Robot fights $E0, decaying by $20 every 4th frame (~28 frames of invulnerability).
- No difficulty scaling.
- Spark table value `$58` means **freeze**, not damage (see Spark Shock).
- Mega Man's contact damage to enemies does not exist except Top Spin.

### Damage tables

Bank $0A, 256 bytes each, indexed by `ent_routine`. Pointer table `$83AF`/`$83BB` bank $1C.

| table | addr | file |
|---|---|---|
| contact damage to Mega Man | $A000 | 0x14010 |
| Mega Buster (also used while Rush is selected) | $A100 | 0x14110 |
| Needle | $A200 | 0x14210 |
| Magnet | $A300 | 0x14310 |
| Gemini | $A400 | 0x14410 |
| Hard | $A500 | 0x14510 |
| Top | $A600 | 0x14610 |
| Snake | $A700 | 0x14710 |
| Spark | $A800 | 0x14810 |
| Shadow | $A900 | 0x14910 |

Enemy tables (bank $00, indexed by global enemy id): flags $A000, routine $A100 (file 0x00110), hitbox/shape $A200, anim $A300, hp $A400, speed $A500.

**Robot Masters** (refight routines in brackets; MM3 uses different routines in the stage fight and the Wily refight but the damage bytes are equal):

| target | routine | P | NE | MA | GE | HA | TO | SN | SP | SH |
|---|---|---|---|---|---|---|---|---|---|---|
| Needle Man | $C0 ($C7) | 1 | 4 | 1 | 7 | 0 | 1 | 1 | 0 | 2 |
| Magnet Man | $C1 | 2 | 1 | 4 | 2 | 2 | 1 | 1 | 7 | 7 |
| Gemini Man | $D6/$D7 | 1 | 1 | 2 | 4 | 2 | 2 | 5 | 1 | 2 |
| Hard Man | $D0 | 1 | 0 | 4 | 1 | 4 | 0 | 0 | 0 | 0 |
| Top Man | $C2 | 2 | 2 | 1 | 0 | 7 | 4 | 1 | 1 | 1 |
| Snake Man | $D4 | 1 | 4 | 0 | 1 | 2 | 2 | 4 | 1 | 2 |
| Spark Man | $D2 | 1 | 2 | 0 | 1 | 2 | 1 | 0 | 4 | 4 |
| Shadow Man | $C3 ($C8) | 1 | 1 | 1 | 1 | 2 | 7 | 1 | 1 | 4 |

(Top Spin's value is per contact; Hard Man's Top Spin 0 means the spin tinks and costs nothing.)

**Doc Robots** and **fortress bosses**:

| target | routine | P | NE | MA | GE | HA | TO | SN | SP | SH |
|---|---|---|---|---|---|---|---|---|---|---|
| Doc Flash | $A0 | 1 | 4 | 1 | 4 | 0 | 1 | 1 | 0 | 2 |
| Doc Wood | $A1 | 1 | 4 | 0 | 1 | 2 | 2 | 4 | 1 | 2 |
| Doc Crash | $A2 | 2 | 2 | 1 | 0 | 7 | 4 | 1 | 1 | 1 |
| Doc Metal | $A3 | 1 | 0 | 4 | 1 | 4 | 0 | 0 | 2 | 2 |
| Doc Bubble | $B0 | 1 | 2 | 0 | 1 | 2 | 1 | 0 | 4 | 4 |
| Doc Heat | $B1 | 1 | 2 | 1 | 1 | 2 | 7 | 1 | 1 | 4 |
| Doc Quick | $B2 | 1 | 1 | 2 | 4 | 1 | 1 | 4 | 1 | 2 |
| Doc Air | $B3 | 2 | 1 | 4 | 2 | 2 | 1 | 1 | 4 | 0 |
| Yellow Devil | $E0 | 1 | 1 | 1 | 1 | 5 | 0 | 0 | 0 | 3 |
| Wily Machine A | $E3 | 1 | 1 | 2 | 1 | 7 | 0 | 4 | 0 | 2 |
| Wily Machine B | $E5 | 1 | 0 | 1 | 0 | 7 | 0 | 4 | 7 | 2 |
| Gamma body | $E8 | 0 | 0 | 0 | 0 | 4 | 0 | 0 | 0 | 2 |
| Gamma head | $E9 | 0 | 0 | 0 | 0 | 0 | 2 | 2 | 0 | 0 |
| Kamegoro Maker | $F0 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 1 |
| Kamegoro (shell) | $F1 | 1 | 1 | 1 | 1 | 6 | 6 | 6 | frz | 3 |
| Kamegoro (F2) | $F2 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 1 |

**Regular enemies**, by global enemy id. `rt` = routine, `shape` = `ent_hitbox` at spawn (bit 6 hittable, bit 5 always tinks; many AIs change these bits later), HP at spawn, `touch` = contact damage to Mega Man, `frz` = Spark freeze ($58). Ids whose every entry is 0 (platforms, pickups, markers, intro/stage-select bosses) are left out; the JSON has all ids.

| id | enemy | rt | shape | HP | touch | P | NE | MA | GE | HA | TO | SN | SP | SH |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 00 | Dada | 02 | C1 | 1 | 2 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | frz | 1 |
| 01 | Potton | 03 | C0 | 1 | 2 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | frz | 1 |
| 02 | New Shotman | 05 | C2 | 3 | 4 | 1 | 1 | 2 | 2 | 3 | 3 | 1 | frz | 3 |
| 03 | Hammer Joe | 06 | A1 | 8 | 4 | 1 | 1 | 4 | 4 | 8 | 0 | 0 | 0 | 2 |
| 04 | Bubukan | 08 | A2 | 4 | 4 | 1 | 1 | 0 | 2 | 0 | 4 | 1 | frz | 4 |
| 05 | Jamacy | 15 | C0 | 1 | 2 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | frz | 1 |
| 06 | Bomb Flier | 0A | 83 | 3 | 2 | 1 | 1 | 3 | 3 | 3 | 3 | 3 | frz | 3 |
| 08 | Yambow | 0D | C8 | 3 | 3 | 1 | 1 | 3 | 3 | 3 | 3 | 0 | frz | 3 |
| 09 | Met | 0E | A3 | 1 | 4 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 1 |
| 0A | Cannon | 12 | A9 | 3 | 6 | 1 | 1 | 3 | 2 | 3 | 0 | 3 | 0 | 3 |
| 0C | Giant Metall Met | 17 | C0 | 1 | 2 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | frz | 1 |
| 0D | Giant Metall Met | 18 | C0 | 1 | 2 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | frz | 1 |
| 0E | Gyoraibo | 1E | CA | 2 | 6 | 1 | 1 | 2 | 2 | 2 | 2 | 2 | 0 | 2 |
| 0F | Mag Fly | 1A | C4 | 1 | 4 | 1 | 1 | 0 | 1 | 1 | 1 | 0 | 0 | 1 |
| 11 | Junk Golem | 1F | CA | 6 | 4 | 1 | 1 | 2 | 2 | 2 | 6 | 1 | frz | 2 |
| 12 | Pickelman Bull | 20 | CC | 3 | 6 | 1 | 1 | 2 | 6 | 6 | 0 | 0 | 0 | 2 |
| 13 | Bikky | 21 | A5 | 6 | 8 | 1 | 1 | 0 | 0 | 6 | 0 | 0 | frz | 2 |
| 15 | Jamacy | 16 | C0 | 1 | 2 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | frz | 1 |
| 17 | Junk Block Thrown | 24 | C0 | 6 | 4 | 1 | 1 | 2 | 2 | 2 | 6 | 1 | frz | 2 |
| 18 | Nitron | 25 | C2 | 1 | 4 | 1 | 1 | 1 | 1 | 1 | 0 | 0 | frz | 1 |
| 19 | Block Debris | 27 | C0 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 1 | frz | 1 |
| 1A | Gyoraibo | 28 | CA | 2 | 6 | 1 | 1 | 2 | 2 | 2 | 2 | 2 | 0 | 2 |
| 1B | Hari Harry | 2A | C6 | 6 | 6 | 1 | 1 | 2 | 6 | 2 | 6 | 1 | frz | 2 |
| 1C | Penpen Maker | 2B | 98 | 10 | 8 | 1 | 1 | 2 | 0 | 4 | 0 | 1 | 0 | 2 |
| 1D | Returning Monking | 2C | C7 | 8 | 3 | 1 | 1 | 2 | 2 | 8 | 8 | 2 | frz | 2 |
| 1E | Block Breaker | 2D | C7 | 1 | 2 | 0 | 0 | 1 | 1 | 1 | 1 | 1 | frz | 1 |
| 1F | Have 'Su' Bee | 2E | CA | 3 | 6 | 1 | 1 | 1 | 3 | 3 | 0 | 0 | frz | 3 |
| 20 | Bolton & Nutton | 30 | A3 | 1 | 2 | 1 | 1 | 1 | 1 | 1 | 1 | 0 | frz | 1 |
| 21 | Wanaan | 32 | 83 | 255 | 4 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | frz | 0 |
| 22 | Needle Press | 33 | 80 | 255 | 4 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | frz | 0 |
| 23 | Needle Press (variant) | 33 | 80 | 255 | 4 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | frz | 0 |
| 24 | Elec'n | 35 | CA | 1 | 4 | 1 | 1 | 0 | 1 | 1 | 0 | 1 | 0 | 1 |
| 26 | Mechakkero | 37 | C0 | 1 | 3 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | frz | 1 |
| 2A | Chibee | 3B | 80 | 1 | 3 | 1 | 1 | 1 | 1 | 1 | 0 | 0 | frz | 1 |
| 2C | Bomb Flier (variant) | 3D | C0 | 1 | 4 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 1 |
| 33 | Holograph | F5 | C1 | 28 | 6 | 1 | 1 | 0 | 1 | 4 | 7 | 7 | 0 | 2 |
| 34 | Needle Press | 33 | 80 | 255 | 4 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | frz | 0 |
| 36 | Peterchy | 07 | C2 | 3 | 4 | 1 | 1 | 2 | 2 | 3 | 3 | 1 | frz | 2 |
| 37 | Walking Bomb | 34 | 82 | 1 | 4 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | frz | 1 |
| 38 | Parasyu | 49 | CA | 3 | 4 | 1 | 1 | 3 | 3 | 3 | 3 | 0 | frz | 3 |
| 39 | Hologran | 4A | C2 | 3 | 3 | 1 | 1 | 2 | 2 | 3 | 0 | 3 | 0 | 3 |
| 3A | Hologran | 4B | C2 | 3 | 3 | 1 | 1 | 2 | 2 | 3 | 0 | 3 | 0 | 3 |
| 3B | Bomber Pepe | 4C | C1 | 6 | 6 | 1 | 1 | 2 | 2 | 6 | 0 | 2 | 0 | 2 |
| 3C | Metall DX (walk) | 4D | A3 | 1 | 4 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 1 |
| 3E | Proto Man | 52 | C2 | 28 | 4 | 1 | 1 | 2 | 1 | 4 | 0 | 0 | 0 | 2 |
| 57 | Giant Met (Doc Needle mid-boss, bank $12 AI) | FC | 98 | 10 | 8 | 1 | 1 | 0 | 2 | 3 | 0 | 3 | 0 | 2 |
| 5C | Giant Springer | 73 | CA | 8 | 6 | 1 | 1 | 2 | 4 | 2 | 0 | 2 | 0 | 2 |
| 5E | Kamegoro Maker (Wily 1 boss) | F0 | AA | 1 | 8 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 1 |
| 60 | Petit Snakey (idle right/left) | 4E | C1 | 2 | 4 | 1 | 1 | 2 | 1 | 2 | 0 | 2 | 0 | 2 |
| 61 | Petit Snakey (idle right/left) | 4E | C1 | 2 | 4 | 1 | 1 | 2 | 1 | 2 | 0 | 2 | 0 | 2 |
| 62 | Komasaburo | 47 | CA | 6 | 6 | 1 | 1 | 2 | 6 | 2 | 6 | 1 | frz | 2 |
| 63 | Junk Block (routine $6C) | 6C | CA | 8 | 8 | 1 | 1 | 2 | 2 | 4 | 0 | 0 | 0 | 2 |
| 64 | Electric Gabyoall (routines $78/$79) | 78 | 00 | 1 | 4 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| 65 | Electric Gabyoall (routines $78/$79) | 79 | 00 | 1 | 4 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| 71 | Big Snakey (Snake Man mid-boss, routine $89) | 89 | 8A | 10 | 8 | 1 | 1 | 2 | 2 | 5 | 0 | 1 | 0 | 3 |
| 73 | Tama phase A (routine $8A) | 8A | C3 | 10 | 8 | 1 | 1 | 2 | 2 | 3 | 0 | 1 | 0 | 2 |
| 81 | Yellow Devil | E0 | 00 | 28 | 8 | 1 | 1 | 1 | 1 | 5 | 0 | 0 | 0 | 3 |
| 82 | Wily Machine (phase A) | E3 | 00 | 28 | 8 | 1 | 1 | 2 | 1 | 7 | 0 | 4 | 0 | 2 |
| 83 | Wily Machine (phase B) | E5 | 80 | 28 | 4 | 1 | 0 | 1 | 0 | 7 | 0 | 4 | 7 | 2 |

### Graphics

**CHR layout** (MMC3 1 KB sprite banks):

| PPU | sprite tiles | register | content |
|---|---|---|---|
| $1000-$13FF | $00-$3F | R2 `$EA` | CHR bank 0 (file 0x40010): Mega Man |
| $1400-$17FF | $40-$7F | R3 `$EB` | **per weapon**: `weapon_chr_bank_table` $A634 bank 02 (file 0x04644) = `01 02 07 03 01 07 01 04 06 02 06 03` (index = weapon id). $40-$5F are Mega Man body tiles (the pose set that goes with the weapon), $60-$7F the weapon's art |
| $1800-$1BFF | $80-$BF | R4 `$EC` | the room's enemy bank; $80-$9F hold common tiles in almost every room bank, including the **buster pellet $89** (bank $08 was used for the JSON) |

So MM3 also swaps weapon art per weapon (like MM2's page streaming), but by bank switching: the same tile number is a different picture for each weapon.

| bank | file | weapons using it | weapon tiles |
|---|---|---|---|
| 1 | 0x40410 | P (default), Magnet, Snake | MA $70,$71,$73,$74; SN $7A-$7D,$7F |
| 2 | 0x40810 | Gemini, Marine (Rush art $70-$7C) | GE $7D,$7E |
| 3 | 0x40C10 | Hard, Jet | HA $60-$66,$6F (fist opening), $7A-$7D (fist), $7E,$7F (launch); RJ $70-$79 |
| 4 | 0x41010 | Coil | RC $70-$7E |
| 5 | 0x41410 | (Marine ride: `$EB`=5 while mounted) | Mega Man in Rush Marine $40-$5F, $70-$7D |
| 6 | 0x41810 | Spark, Shadow | SP $70-$7B, SH $7C-$7F |
| 7 | 0x41C10 | Needle, Top | NE $70,$71; TO $72-$7F (spin body) |

**Sprite definitions**: animation sequences in bank $1A (anim < $80) / $1B, pointers `$8000`/`$8080`: `[count, ticks, def × count]`. A def (pointers `$8100`/`$8200`) is `[n-1 | bit7, layout, (tile, attr) × n]`; layout points at `(dy, dx)` offset pairs in bank $19 (`$BE00`/`$BF00`), or bank $14 when bit 7 is set. All frames are resolved in the JSON.

**Palettes**: `weapon_palette_color_table` $A641 bank 02 (file 0x04651), 4 bytes per weapon, bytes 0-2 → `$0611-$0613` (sprite palette 0 colours 1-3, Mega Man):

P 0F 2C 11 · GE 0F 30 21 · NE 0F 30 17 · HA 0F 10 01 · MA 0F 10 16 · TO 0F 36 00 · SN 0F 30 19 · RC 0F 30 15 · SP 0F 30 26 · RM 0F 30 15 · SH 0F 34 14 · RJ 0F 30 15

- Weapon shots are drawn in **palette 0** (the weapon colours), except the Shadow Blade, the Hard Knuckle opening puff and the buster pellet, which use **palette 1** = `0F 0F 30 37` (black/white/tan; `$C898`, same in all stages). Rush, the Top Spin body and the punch poses mix palette 0 and 1 (1 = face/skin).
- The JSON gives each sprite's palette bit; frame attrs are as stored.

## The weapons

### Mega Buster (id 0)

- 3 shots (slots 3,2,1), 04.00 forward, anim $18 = one 8x8 sprite, tile $89 from the room bank, palette 1. It is the shared reference; MM3 has no charge shot.
- Also what B fires while a Rush weapon is selected (anim $18, buster damage table) when Rush cannot be summoned or is already out.

### Gemini Laser (id 1)

Code: `init_gemini_laser` $D212 (file 0x3D222), `main_gemini_laser` $8888 bank $1C (file 0x38898). Routine $84.

**Firing**
- Needs slot 1 free (max shots 1). Then the shot is copied into **slots 1, 2 and 3** (any shot in 2/3 is overwritten).
- x is rounded down to a multiple of 4 (`& $FC`). All three share the timer `$B4` = 180 frames.
- The three start moving at timer thresholds $B4/$B2/$B0, i.e. slot 2 two frames and slot 3 four frames after slot 1: three segments in a row.
- Sound $2B. Cost 2.

**Flight**
1. Horizontal at 04.00 with wall probes (`vert $1E/$1F`: x±4, y±3).
2. First wall hit: speeds become x 03.00 / y 03.00, x direction reversed, and it starts moving **up** (diagonal).
3. Then it bounces: walls reverse x, floors and ceilings (`horiz $12/$13`: y±4, x±3) reverse y.
4. When the 180-frame timer runs out the segments keep flying with no terrain collision until they leave the screen.
- Anims: $9F horizontal (tile $7E), $A0 diagonal down (tile $7D), $A1 diagonal up ($7D vflipped). One 8x8 sprite each, a single static frame. CHR bank 2.
- Hitting: each segment hits as a point; a hit **deletes all three segments**.
- **(unverified)** The colour cycling of the laser seen in the game was not found in this code path.

### Needle Cannon (id 2)

Code: `init_needle_cannon` $D1FB (file 0x3D20B); flies with routine $01 (straight mover, `main_block_breaker` $85C9 bank $1C).

- 3 shots. Straight 04.00. Spawn y = player y - 2 or + 2, alternating on `$3B` parity (`needle_y` $D33B: FE 02).
- **Autofire**: holding B fires one shot every 8 frames (counter `$1F`).
- Cost 1 per 4 shots (`$B5` counter).
- Probe `horiz $06` at the shot's point: breaks the Gemini-stage breakable blocks (tile type $70) — same as the buster.
- Anim $A2: 16x8, tiles $70,$71 (CHR bank 7), palette 0.

### Hard Knuckle (id 3)

Code: `init_hard_knuckle` $D24D (file 0x3D25D), `main_hard_knuckle` $8947 bank $1C (file 0x38957), player state $0B `player_weapon_recoil` $D9BE.

**Firing**
- 1 shot (slot 1). Refused when `player_state` ≥ 4 or sliding (pose table $D293 = AA AB 00 AD by state: ground / air / - / ladder). **The 2 units are charged even when the init refuses** (state check is after `decrease_ammo`) **(unverified in play)**.
- Mega Man takes the punch pose ($AA ground, $AB air, $AD ladder) and enters state $0B for **16 frames**: no gravity, no movement — he hangs in mid-air if fired while jumping. Then the previous state and pose (`$D297`: 01 07 00 0A) are restored and the shoot timer is cleared.

**Flight**
1. Launch: anim $AC (tile $7E; $AE tile $7F from a ladder), x speed 0. It waits until the anim tick counter wraps (~8 frames).
2. Opening: anim $71 (the generic explosion sequence, drawn with Hard's CHR bank: tiles $60-$66,$6F, palette 1), 3 frames each; at frame 4 (~12 frames) it switches to:
3. Flying fist, anim $AF (16x16, tiles $7A-$7D): x speed starts at 0 and gains 00.20 per frame up to 03.00 (24 frames).
- y wobbles ±1 px every other frame (`$95` parity).
- **Steering**: Up/Down on the pad move it 00.80 px/f (its `y_vel`) for its whole flight.
- No terrain collision; deleted at y screen ≠ 0 or off the side.

### Magnet Missile (id 4)

Code: `init_weapon` (no special init), `main_magnet_missile` $87DD bank $1C (file 0x387ED). Routine $83.

- 2 shots. Cost 2. Sound $2A.
- Horizontal at 04.00. Each frame it scans enemy slots $1F→$10 for an active enemy with `ent_hitbox & $40` and `|dx| < 8`.
- On the first match: it turns vertical (only once): y speed = its x speed (04.00), **up** if missile.y ≥ enemy.y else down; it then accelerates 00.20 per frame up to 06.00.
- No terrain collision. Deleted at y screen ≠ 0.
- Anims: $97 horizontal (16x16, tiles $70,$71), $9A up, $9B down ($73,$74). CHR bank 1.

### Top Spin (id 5)

Code: `init_top_spin` $D29F (file 0x3D2AF), state $0A `player_top_spin` $D991 (file 0x3D9A1).

- Works only when airborne (`player_state` 1) and the spin anim $A3 is not already running. No shot object; costs nothing at activation. Sound $2C.
- Mega Man plays anim $A3 (4 frames of 3, looping: the spinning body). It uses CHR bank 7 tiles $40-$52, $72-$7F and bank 0 tiles — **24 different tiles**.
- Contact check (player hitbox vs enemy, the same box test as contact damage) with an enemy whose `ent_hitbox & $60` is set:
  - bit 5 (always tinks) → nothing happens.
  - Otherwise: **Top energy -= the enemy's Mega Buster table value** (clamped at 0; charged even if the enemy is in its hit-ack time), damage = Top table value, and Mega Man enters state $0A: recoil for 8 frames moving backward at walking speed (01.30) with gravity.
  - If the enemy survives, Mega Man's normal contact damage check runs afterwards, so **he usually gets hurt too**.
- The spin ends after the recoil (airborne state sets anim $07) or on landing.

### Search Snake (id 6)

Code: `init_search_snake` $D2B4 (file 0x3D2C4), `main_search_snake` $89C2 bank $1C (file 0x389D2). Routine $86.

- 3 shots. Cost 1 per 2 shots.
- Init: y speed 03.44 up, x speed 01.00, timer 19 frames.
- **Hop (state 0)**: gravity fall with floor probe (`horiz $12`); for 19 frames it moves 1 px/f horizontally (no wall check), then straight down.
- On landing: x and y speed 03.00, state 1 = **crawl**.
  - Floor: horizontal 3 px/f with wall probe; a wall → climbs it (direction flipped to up).
  - Walls: vertical with collision; reaching the top edge of a wall wraps onto the floor above via the probe; a ceiling while climbing → deleted.
  - Walking off a ledge it follows the edge down **(unverified)**.
- Deleted at y screen ≠ 0.
- Anims (2 frames of 9 ticks+1 = 9 frames each, 2 sprites, CHR bank 1): $A5 horizontal (also the hop; tiles $7A,$7B), $A6 on a wall going down, $A7 going up (tiles $7C,$7D,$7F).

### Spark Shock (id 8)

Code: `init_weapon`, `main_spark_shock` $8A79 bank $1C (file 0x38A89). Routine $87.

- 2 shots. Cost 1. Sound $2D. Straight 04.00, anim $9C (2 frames of 3, 4 sprites = 16x16, tiles $70-$73).
- Damage table value `$58` = **freeze** (the other values are ordinary damage):
  - The spark becomes anim $9D (24x24 electric shock, tiles $74-$7B) at the enemy's position; enemy status |= 1; `$5B`/`$5C` (for spark slot 1/2) = the enemy's slot; spark timer from 0.
  - The frozen enemy skips its AI and **`check_weapon_hit` (it is invulnerable while frozen)**, but still hurts Mega Man on contact.
  - After 256 frames (timer wrap) the spark is deleted and the enemy unfreezes.
- CHR bank 6.

### Shadow Blade (id 10)

Code: `init_shadow_blade` $D2D3 (file 0x3D2E3), `main_shadow_blade` $8A98 bank $1C (file 0x38AA8). Routine $88.

- **1 shot** (max shots 1). Cost 1 per 2 shots. Sound $2E. Throwing pose (OAM + 2).
- Spawns at Mega Man's **x, y exactly** (no x offset).
- Direction = pad bits `& $0B` (Up, Left, Right; **no Down**) at the moment of throwing; nothing held → facing. Speed 04.00 on each moving axis (diagonals are 4/4, not normalised).
- 20 frames out, then reverses both axes for 20 frames back, then deleted. No terrain collision.
- Anim $9E: 16x16 shuriken, 2 frames of 3, tiles $7C-$7F, **palette 1**, CHR bank 6.

### Rush (ids 7 Coil, 9 Marine, 11 Jet)

Code: `init_rush` $D1A6 (file 0x3D1B6); beam-in = routine $80 `item_drop` $86A4 bank $1C; wait = routine $81 `item_wait` $871E; Rush handlers via player ground code when standing on slot 1 (`$5D` == 1): pointer table `$CCEF`/`$CCF2` + anim: $D7 → $CF66 (Jet), $D8 → $CE61 (Coil), $D9 → $CFE0 (Marine).

**Summon** (B with a Rush weapon selected):
- Needs player anim < $D7 (not already riding), Mega Man drawn, slot 1 free; otherwise B fires a normal buster pellet (`init_weapon`, anim $18, buster table).
- Slot 1 = Rush: anim $13 (teleport beam, Mega Man's beam tiles $33-$37, palette 0), y = 0 (top of screen), x = player x + $17 / - $18, hitbox $11, routine $80, y speed FF.AB. No sound, no pose, **no energy** (odd ids skip the cost).
- Beam-in (`item_drop`): state 0 falls with gravity (no clamp, no collision) until y + 16 ≥ player y; state 1 falls with gravity and floor probe `horiz $00` (y+12, x-7/0/+7). **Rush always lands on ground, Jet included.**
- On landing it waits for beam anim frame 4, then routine $81 and:
  - wall probe `horiz $03` (x±7) hits a wall → beams out;
  - Marine: needs a water tile ($80) under it, else beams out;
  - otherwise flags |= 1 (**one-way platform**, platform box width $14 / height $0E from the hitbox tables at index $11) and anim $D8 Coil / $D9 Marine / $D7 Jet.
- Waiting (`item_wait`): timer counts 0 → 255 frames; flickers in the last part (timer ≥ $88); then beams up (anim $13 frames 4→2, accelerating up) and is deleted at y screen ≠ 0. Pressing Start with Rush selected removes it at once.
- Rush itself never damages anything and cannot be hit.

#### Rush Coil

- Landing on Coil (handler $CE61): Mega Man y speed = 06.EE and `force_full_jump` (a full-height jump without holding A): with player gravity 00.40 that is about 96 px, twice the height of a normal jump (04.E5, about 48 px).
- Rush's anim state ++ (frame 1 = sprung), its timer is set to 60 frames, then it beams out; the platform bit is cleared → **one bounce per summon**.
- Cost 3 per bounce.
- Anim $D8: 2 frames (normal / sprung), the frame is frozen (no anim tick), tiles $70-$7E CHR bank 4.

#### Rush Jet

Handler $CF66 (file 0x3CF76; **mislabelled as dead code** in the disassembly — it is reached through the $CCEF pointer table).

- Each frame Mega Man stands on it:
  - 1 unit per 30 frames.
  - Slot 1 routine becomes $82 (chaser): Rush follows Mega Man's x at min(|dx|, 3) px/f with wall probes (`vert $08/$09`, x±8, y±7) and copies his facing; Rush's y = player y + 14.
  - L/R: Mega Man walks at 01.30 with wall collision (Rush follows under him). Up/Down: 01.80 (1.5 px/f) with collision, top clamp y ≥ $0C.
  - A: normal jump (04.E5). B: buster.
  - Gravity is reset each frame.
- **No automatic forward flight** (unlike MM4-6 Rush Jet / MM6's Jet adaptor): it only moves when pushed.
- After jumping off, Rush keeps hovering and following Mega Man's x with no drain and no timeout **(unverified: the 255-frame wait timer is not run in routine $82)**; it is removed by pausing or when energy hits 0.
- Anim $D7: 2 frames of 5, tiles $70-$79 CHR bank 3.

#### Rush Marine

Handler $CFE0 (file 0x3CFF0), player state $08 `player_rush_marine` $D858 (file 0x3D868).

- Landing on it: Mega Man takes Rush's x, y; slot 1 is cleared; `$EB` = 5 (CHR bank 5 holds Mega Man-in-Marine tiles); state $08; anim $DA (mount) until frame 3, then $DB (on land) or $DC (in water).
- Drains 1 unit per 30 frames all the time while mounted.
- On land: gravity, A = jump 04.E5, L/R walk 01.30.
- In water (feet probe `horiz $06` = tile type $80): no gravity; L/R 01.30; Up/Down 1.5 px/f (snaps to the surface); A when the tile above is not water = jump out **(unverified)**.
- B fires buster pellets (pose restored after).
- Dismount: energy 0 (or death); Rush is not re-spawned.
- Ridden frames are big: up to 18 sprites per frame and 55 tiles over the whole set (JSON `D9`/`DA`/`DB`/`DC`).

#### Compared with MM6's adaptors

| | MM3 Rush | MM6 |
|---|---|---|
| Coil | summoned dog, one bounce 06.EE, 3 units | none (MM6 has no Rush Coil weapon) |
| Jet | summoned platform, manual 8-way steering, 1 unit/30 f only while standing on it, follows when you jump off | Jet adaptor: Mega Man transforms (`$9B`=1), hovers with its own fuel `$9C`, selected in the menu forms row, no separate object |
| Marine | summoned vehicle, water only, Mega Man is replaced by a combined sprite (CHR bank 5) | none |
| Power | — | Power adaptor (`$9B`=2), charged punch |

So none maps onto an MM6 feature: each Rush needs its own object (a one-way-platform entity) and, for Jet/Marine, a player-control state. Selecting a crossover weapon sets MM6's `$9B` to 0, so the adaptors and the MM3 Rush weapons do not conflict.

## Porting notes for MM6

- **No piercing in MM3.** Every hit deletes the shot (including kills; Gemini deletes all three segments). MM6's rule "deleted unless dmg > hp+1" must be bypassed for MM3 shots.
- **Point hitboxes**: MM3 shots are a single point tested against the target box. A 24x24 Spark or 16x16 fist is no wider than a pellet. MM6's shot boxes are bigger; pick one rule and keep it.
- Only slots 1-3 can hit in MM3; Gemini uses all three, so in MM6 it needs three shot objects (or one object that tests three points).
- **Top Spin** is a player state, not a shot: it needs MM6 player-contact hooks, an energy drain equal to the enemy's buster damage, the 8-frame backward recoil and the usual contact damage afterward. Its 24 body tiles do not fit in MM6's 15 weapon tiles ($71-$7F); use MM6's own Mega Man jump frame rotated/flipped, or swap a whole sprite bank.
- **Hard Knuckle** freezes Mega Man for 16 frames (even mid-air) and is steerable with Up/Down; the fist opening uses the generic explosion tiles from bank 3 (8 tiles) + 4 fist tiles + 2 launch tiles — 14 tiles fit in $71-$7F if the player pose tiles are left to MM6.
- **Spark freeze** makes the enemy invulnerable while frozen (256 frames) but still harmful. MM6 enemies need a "frozen" flag that skips AI; bosses have Spark values (Magnet Man 7) that are damage, not freeze — only `$58` freezes.
- **Shadow Blade** is limited to 1 on screen, 8-way except down, and returns.
- **Needle** autofire and alternating y; **Snake** wall-crawling needs MM6 tile probes for floor/wall/ceiling at the offsets above.
- Energy: MM3 units 0-28 map to MM6's 0-27 like the MM2 port; costs are in the table above. The shared fractional counter `$B5` resets on weapon change.
- Tiles per weapon (excluding Mega Man poses): GE 2, NE 2, HA 14, MA 4, SN 5, SP 12, SH 4, Coil 15, Jet 10 (+ beam 5), Marine 13 (+ ridden set). All except the Rush ones fit MM6's $71-$7F; Rush needs beam tiles plus its art (Coil 15 + 5 > 15), so drop or merge the teleport beam (use MM6's own beam) or borrow more tiles.
- MM3 damage indices are MM3 routines; MM6 enemies need new columns, the MM3 tables are only a reference for relative strength.
- Palettes: shots use palette 0 (the weapon colours) except Shadow Blade / Hard Knuckle puff (palette 1 = black, white, tan). Map palette 1 to MM6's Mega Man skin/white palette.

## Uncertainties

1. Hard Knuckle: exact frames before the fist flies (tick-counter wait + 4 frames of $71), and whether the 2 units are lost when it is refused (state ≥ 4).
2. Gemini Laser: the colour flicker seen in the game was not found in this code.
3. Search Snake: behaviour at ledges and outer corners.
4. Rush Marine: jumping out of water (tile-above test) and the surface snap.
5. Rush Jet after Mega Man leaves it: no wait timer seen, so it should stay until pause or energy 0.
6. Top Spin: energy is charged at contact even when the enemy is in its hit-ack time — read from code, not checked.
7. Room bank for the buster pellet: tile $89 is in nearly all room banks; bank $08 was used for the JSON offsets.
8. Hitbox widths/heights per target class are in the ROM tables ($FC03/$FC23) but not listed per enemy here.
