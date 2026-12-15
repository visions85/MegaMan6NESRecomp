#!/usr/bin/env python3
"""Hit probe: respawn on a crossover stage page and drop a shot byte into every enemy slot's
inbox ($056C + slot, slots 8-$15) every PERIOD frames, then print the MM6_ENEMY_TRACE hit lines
(en_take_hits "hit", en_boss_hits "boss hit", MM5 children "hit5") that match FILTER.

usage: hit_probe.py STAGE PAGE [--shot 11] [--start 2900] [--frames 1500] [--period 20]
                    [--filter TEXT] [--input "FRAME BUTTONS" ...] [--env K=V ...]
  STAGE   an --mm2-stage name (heat..crash, needle..shadow, bright..skull, gravity..crystal, cut..guts)
  --shot  inbox byte: 11 plain buster, 13 full charge, E1 the equipped crossover weapon
          (with --env MM6_WPN_BEATEN=FFFFFFFFFFFF --env MM6_WPN_EQUIP=<1-49>)
  --input extra route lines, e.g. "2900 RIGHT" to walk into enemies that spawn on scroll
Boss fights: PAGE = the stage's last page, --period 40 (bosses ignore hits ~28 frames).
Caveat: --mm2-checkpoint respawns at x $80, which on some pages is a pit or a wall (the player
dies even with hp held, and the run goes back to an earlier checkpoint).
"""
import argparse, os, subprocess, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
ROMS = "/mnt/games/MiSTer/games/NES/1 US - G-Q"
# title -> stage select -> the crossover slot; --mm2-checkpoint kills the player at 2450 (the
# respawn lands on PAGE), then hp is held full
BASE = ["300 START", "305 -", "600 START", "605 -", "900 A", "905 -", "1200 START", "1205 -",
        "1500 UP", "1505 -", "1530 LEFT", "1535 -", "1600 START", "1605 -",
        "2450 POKE 03E5 80", "2800 HOLD 03E5 1B"]

a = argparse.ArgumentParser()
a.add_argument("stage"); a.add_argument("page", type=int)
a.add_argument("--shot", default="11"); a.add_argument("--start", type=int, default=2900)
a.add_argument("--frames", type=int, default=1500); a.add_argument("--period", type=int, default=20)
a.add_argument("--filter", default=""); a.add_argument("--input", action="append", default=[])
a.add_argument("--env", action="append", default=[])
a.add_argument("--bin", default=os.path.join(ROOT, "build", "MegaManNESRemix"))
a.add_argument("--rom-dir", default=ROMS); a.add_argument("--screenshot")
o = a.parse_args()

lines = BASE + o.input + [f"{t} POKE {0x56C + s:04X} {o.shot}"
                          for t in range(o.start, o.start + o.frames, o.period) for s in range(8, 0x16)]
lines.sort(key=lambda l: int(l.split()[0]))
env = dict(os.environ, MM6_ENEMY_TRACE="1", **dict(e.split("=", 1) for e in o.env))
with tempfile.NamedTemporaryFile("w", suffix=".route") as f:
    f.write("\n".join(lines) + "\n"); f.flush()
    cmd = [o.bin, os.path.join(o.rom_dir, "Mega Man 6 (USA).nes"), "--mm-rom-dir", o.rom_dir, "--headless",
           "--frames", str(o.start + o.frames + 20), "--input", f.name,
           "--mm2-stage", o.stage, "--mm2-checkpoint", f"2440:{o.page}"]
    if o.screenshot: cmd += ["--screenshot", o.screenshot]
    err = subprocess.run(cmd, env=env, capture_output=True, text=True).stderr
for l in err.splitlines():
    if l.startswith("[enemies] ") and (" hit " in l or " hit5 " in l) and o.filter.lower() in l.lower():
        print(l[10:])
