#!/usr/bin/env python3
"""Generate the crossover regression routes (tools/crossover/qa/routes/x-<stage>-start.route and
x-<stage>-boss.route) for crossover_regress.sh.

  start: title -> stage select -> the crossover stage in the Blizzard slot (--mm2-stage), hp and lives
         held (a pit death restarts, no game over), then the stock routes' run-right pattern (shoot, jump) to frame 5000.
  boss:  --mm2-checkpoint 2440:PAGE respawns on PAGE; hp held; walk right jumping (through the boss door
         when PAGE is before the boss room), then shoot and jump to frame 5000.

The boss PAGE is picked here, not in the suite: candidates from the stage's last page down are
tried (up to 6) with MM6_ENEMY_TRACE=1 and the first with at least MIN_HITS boss hits is kept (a checkpoint
respawn is always at x $80, which on some pages is a pit or inside a wall). Each route's first
line '# args: ...' holds the command-line options crossover_regress.sh passes.

usage: gen_crossover_routes.py [--bin BUILD/MegaManNESRemix] [--rom-dir DIR] [--only STAGE,...]
Needs the player's ROMs (read at run time only)."""
import argparse, os, re, subprocess
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
ROMS = "/mnt/games/MiSTer/games/NES/1 US - G-Q"
STAGES = ["heat", "air", "wood", "bubble", "quick", "flash", "metal", "crash",
          "needle", "magnet", "gemini", "hard", "top", "snake", "spark", "shadow",
          "bright", "toad", "drill", "pharaoh", "ring", "dust", "dive", "skull",
          "gravity", "wave", "stone", "gyro", "star", "charge", "napalm", "crystal",
          "cut", "ice", "bomb", "fire", "elec", "guts"]
WILY = ["wily1", "wily2", "wily3", "wily4", "wily5", "wily6"]   # MM2 Wily 1-6: start routes only (no bosses yet)
# [S3] MM3's endgame: the Doc stages' boss routes start in the corridor (stage pages - 2: the last three
# rooms are door A's room, the corridor, the boss room) without the hit check (the second Doc Robot is MM6's
# stock boss, which the enemy trace does not count); Break Man (x-break3: one room, the fight) and Wily 1-6:
# start routes only (their bosses are stand-ins).
DOC3 = ["docneedle", "docgemini", "docspark", "docshadow"]
MM3X = ["break3", "wily3-1", "wily3-2", "wily3-3", "wily3-4", "wily3-5", "wily3-6"]
SELECT = ["300 START", "305 -", "600 START", "605 -", "900 A", "905 -", "1200 START", "1205 -",
          "1500 UP", "1505 -", "1530 LEFT", "1535 -", "1600 START", "1605 -"]
FRAMES = 5000
MIN_HITS = 1


def start_route(stage):
    lines = [f"# args: --mm2-stage {stage} --frames {FRAMES}",
             f"# Crossover regression: {stage} from the stage start, hp and lives held, run right shooting and jumping.",
             *SELECT, "2400 HOLD 03E5 1B", "2400 HOLD 00A9 09"]
    for t in range(2400, FRAMES, 120):
        lines += [f"{t} RIGHT+B", f"{t + 30} RIGHT+A+B", f"{t + 60} RIGHT", f"{t + 100} -"]
    return lines


def boss_route(stage, page):
    lines = [f"# args: --mm2-stage {stage} --mm2-checkpoint 2440:{page} --frames {FRAMES}",
             f"# Crossover regression: {stage} boss room (respawn on page {page}), hp held, walk in jumping, shoot both ways and jump.",
             *SELECT, "2450 POKE 03E5 80", "2800 HOLD 03E5 1B"]
    for t in range(2900, 3300, 40):
        lines += [f"{t} RIGHT", f"{t + 20} RIGHT+A"]
    lines += ["3300 -"]
    for t in range(3320, FRAMES, 100):
        lines += [f"{t} RIGHT", f"{t + 2} B", f"{t + 6} -", f"{t + 20} B", f"{t + 24} -", f"{t + 40} A+B",
                  f"{t + 56} -", f"{t + 60} LEFT", f"{t + 62} B", f"{t + 66} -", f"{t + 80} B", f"{t + 84} -"]
    return lines


def write(path, lines):
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


def args_of(path):
    first = open(path).readline()
    assert first.startswith("# args: ")
    return first[8:].split()


def run(binary, rom_dir, route, env=None):
    cmd = [binary, os.path.join(rom_dir, "Mega Man 6 (USA).nes"), "--mm-rom-dir", rom_dir, "--headless",
           "--input", route, *args_of(route)]
    return subprocess.run(cmd, env=dict(os.environ, **(env or {})), capture_output=True, text=True).stderr


def pages_of(binary, rom_dir, stage, tmp):
    """the stage's MM6 page count (MM6_POS_LOG's 'pages N')"""
    write(tmp, [f"# args: --mm2-stage {stage} --frames 2500", *SELECT])
    m = re.findall(r"^\[pos\] .* pages (\d+)$", run(binary, rom_dir, tmp, {"MM6_POS_LOG": "1"}), re.M)
    return int(m[-1])


def pick_boss_page(binary, rom_dir, stage, last, out):
    for page in range(last, max(last - 6, 0), -1):
        write(out, boss_route(stage, page))
        err = run(binary, rom_dir, out, {"MM6_ENEMY_TRACE": "1"})
        hits = err.count("] boss hit ")
        if hits >= MIN_HITS:
            return page, hits
    return None, 0


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--bin", default=os.path.join(ROOT, "build", "MegaManNESRemix"))
    a.add_argument("--rom-dir", default=ROMS)
    a.add_argument("--only", default="")
    a.add_argument("--last", default="", help="STAGE=PAGE,...: the last page to try (default: the stage's last page)")
    o = a.parse_args()
    stages = o.only.split(",") if o.only else STAGES + WILY + DOC3 + MM3X
    last = dict(kv.split("=") for kv in o.last.split(",") if kv)
    routes = os.path.join(HERE, "routes")
    def job(stage):
        write(os.path.join(routes, f"x-{stage}.route" if stage == "break3" else f"x-{stage}-start.route"), start_route(stage))
        if stage in WILY or stage in MM3X:
            return stage, 0, None, 0
        if stage in DOC3:
            tmp = os.path.join(routes, f".pages-{stage}.tmp")
            page = int(last[stage]) if stage in last else pages_of(o.bin, o.rom_dir, stage, tmp) - 2
            if stage not in last: os.remove(tmp)
            write(os.path.join(routes, f"x-{stage}-boss.route"), boss_route(stage, page))
            return stage, page, page, 0
        guess = int(last[stage]) if stage in last else pages_of(o.bin, o.rom_dir, stage, os.path.join(routes, f".pages-{stage}.tmp")) - 1
        if stage not in last: os.remove(os.path.join(routes, f".pages-{stage}.tmp"))
        page, hits = pick_boss_page(o.bin, o.rom_dir, stage, guess, os.path.join(routes, f"x-{stage}-boss.route"))
        if page is None:
            os.remove(os.path.join(routes, f"x-{stage}-boss.route"))
        return stage, guess, page, hits

    with ThreadPoolExecutor(os.cpu_count() or 4) as ex:
        for stage, guess, page, hits in ex.map(job, stages):
            print(f"{stage:8s} last {guess:2d}: " + (f"boss page {page} ({hits} hits)" if page is not None
                                                      else "NO boss page found (no boss route)"))


if __name__ == "__main__":
    main()
