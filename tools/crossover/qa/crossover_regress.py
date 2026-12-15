#!/usr/bin/env python3
"""Crossover regression: the crossover stages (38 + the 6 MM2 Wily stages) must stay pixel-identical between two builds.

usage: crossover_regress.py NEW_BIN REF_BIN OUT_DIR [--rom-dir DIR] [--only STAGE,...] [-j N] [--keep]

Runs every routes/x-*.route (gen_crossover_routes.py: per stage, a run from the stage start and
one in the boss room; each route's '# args:' line gives its options) on both binaries with a
screenshot every 250 frames and compares the pixels. Prints, per route that differs, the first
frame whose screenshot differs; only differing routes' screenshots are kept (--keep: all).
Exit 0 = all identical.
To check a change: build the reference from the commit before it (git worktree), then run this
with the new build and the reference. Same binary twice must give all identical (determinism).
Needs the player's ROMs (read at run time only)."""
import argparse, glob, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROMS = "/mnt/games/MiSTer/games/NES/1 US - G-Q"
EVERY = 250


def args_of(path):
    first = open(path).readline()
    if not first.startswith("# args: "):
        raise SystemExit(f"{path}: no '# args:' line")
    return first[8:].split()


def env_of(path):
    """optional second line '# env: NAME=VALUE ...' (QA variables such as MM6_WPN_BEATEN)"""
    with open(path) as f:
        f.readline()
        second = f.readline()
    env = dict(os.environ)
    env.setdefault("MM6_SELECT_PAGE", "6")   # routes pick from MM6's select page (the select opens on MM1's)
    if second.startswith("# env: "):
        env.update(v.split("=", 1) for v in second[7:].split() if "=" in v)
    return env


def run(binary, rom_dir, route, out):
    name = os.path.basename(route)[:-6]
    os.makedirs(out, exist_ok=True)
    save = os.path.join(out, name + ".progress")           # '{save}' in '# args:': a fresh save file per run
    if os.path.exists(save): os.remove(save)
    args = [x.replace("{save}", save) for x in args_of(route)]
    cmd = [binary, os.path.join(rom_dir, "Mega Man 6 (USA).nes"), "--mm-rom-dir", rom_dir, "--headless",
           "--input", route, *args, "--screenshot", os.path.join(out, name + ".png"), "--shot-every", str(EVERY)]
    subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=env_of(route))


def main():
    from PIL import Image
    a = argparse.ArgumentParser()
    a.add_argument("new"); a.add_argument("ref"); a.add_argument("out")
    a.add_argument("--rom-dir", default=ROMS)
    a.add_argument("--only", default="")
    a.add_argument("-j", type=int, default=os.cpu_count() or 4)
    a.add_argument("--keep", action="store_true", help="keep the screenshots of identical routes too")
    o = a.parse_args()
    routes = sorted(glob.glob(os.path.join(HERE, "routes", "x-*.route")))
    if o.only:
        keep = set(o.only.split(","))
        routes = [r for r in routes if os.path.basename(r)[2:].rsplit("-", 1)[0] in keep]
    if not routes:
        raise SystemExit("no routes (run gen_crossover_routes.py)")
    jobs = [(b, r, os.path.join(o.out, side)) for r in routes for b, side in ((o.new, "new"), (o.ref, "ref"))]
    with ThreadPoolExecutor(o.j) as ex:
        list(ex.map(lambda j: run(j[0], o.rom_dir, j[1], j[2]), jobs))

    total, bad = 0, []
    for r in routes:
        name = os.path.basename(r)[:-6]
        refs = sorted(glob.glob(os.path.join(o.out, "ref", glob.escape(name) + "_*.png")))
        if not refs:
            bad.append((name, "no screenshots")); continue
        first = None
        for p in refs:
            total += 1
            q = os.path.join(o.out, "new", os.path.basename(p))
            same = os.path.exists(q) and Image.open(q).convert("RGB").tobytes() == Image.open(p).convert("RGB").tobytes()
            if not same and first is None:
                first = os.path.basename(p)[len(name) + 1:-4].lstrip("0") or "0"
        if first is not None:
            bad.append((name, f"first differs at frame {first}"))
        elif not o.keep:                                   # ~8 MB a route: keep only what differs
            for p in refs + [os.path.join(o.out, "ref", name + ".png")]:
                for q in (p, os.path.join(o.out, "new", os.path.basename(p))):
                    if os.path.exists(q): os.remove(q)
    print(f"{len(routes) - len(bad)}/{len(routes)} routes identical ({total} screenshots)")
    for n, why in bad:
        print("DIFF", n, why)
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
