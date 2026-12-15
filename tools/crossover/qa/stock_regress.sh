#!/usr/bin/env bash
# Stock MM6 regression: the eight MM6 stages must stay pixel-identical between two builds.
# usage: stock_regress.sh NEW_BIN REF_BIN OUT_DIR [ROM_DIR]
# Runs every routes/mm6-*.route for 4000 frames on both binaries (screenshot every 200
# frames, 21 per route, 168 in all) and compares the pixels. Exit 0 = all identical.
# The routes pick from MM6's select page, which the select opens on with MM6_SELECT_PAGE=6 (default MM1's).
set -euo pipefail
new=${1:?new binary}; ref=${2:?reference binary}; out=${3:?output dir}
roms=${4:-"/mnt/games/MiSTer/games/NES/1 US - G-Q"}
here=$(cd "$(dirname "$0")" && pwd)
mm6="$roms/Mega Man 6 (USA).nes"
mkdir -p "$out/new" "$out/ref"
run() {  # bin dir route
    local name; name=$(basename "$3" .route)
    MM6_SELECT_PAGE=${MM6_SELECT_PAGE:-6} "$1" "$mm6" --mm-rom-dir "$roms" --headless --frames 4000 --input "$3" \
        --screenshot "$2/$name.png" --shot-every 200 >/dev/null 2>&1
}
for r in "$here"/routes/mm6-*.route; do
    run "$new" "$out/new" "$r" &
    run "$ref" "$out/ref" "$r" &
done
wait
python3 - "$out" <<'EOF'
import sys, glob, os
from PIL import Image
out = sys.argv[1]
names = sorted(os.path.basename(p) for p in glob.glob(f"{out}/ref/mm6-*.png"))
bad = [n for n in names
       if not os.path.exists(f"{out}/new/{n}")
       or Image.open(f"{out}/new/{n}").convert("RGB").tobytes() != Image.open(f"{out}/ref/{n}").convert("RGB").tobytes()]
print(f"{len(names) - len(bad)}/{len(names)} identical")
for n in bad: print("DIFF", n)
sys.exit(1 if bad or not names else 0)
EOF
