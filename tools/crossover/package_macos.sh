#!/bin/bash
# Wrap a macOS build of the crossover into "Mega Man 6 Crossover.app".
# Run on the Mac:  tools/crossover/package_macos.sh [BUILD_DIR] [DEST_DIR]
#   BUILD_DIR  default build-mac (must already be built)
#   DEST_DIR   default ~/Applications
# The app keeps nothing writable inside itself except mods/state.toml (carried
# over on redeploy): settings, save states and crossover progress live in
#   ~/Library/Application Support/Mega Man 6 Crossover
# ROMs are read from ~/mm-roms unless MM6_ROM_DIR is set in the environment
# or a ROMs folder exists in Application Support/Mega Man 6 Crossover.
# The binary still links Homebrew's SDL2/freetype/harfbuzz (this Mac only).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD="$(cd "${1:-$ROOT/build-mac}" && pwd)"
DEST="${2:-$HOME/Applications}"
NAME="Mega Man 6 Crossover"
EXE=MegaMan6Recomp
SUPPORT="$HOME/Library/Application Support/$NAME"
[ "$(uname -s)" = Darwin ] || { echo "run this on macOS" >&2; exit 1; }
[ -x "$BUILD/$EXE" ] || { echo "no $BUILD/$EXE: build first" >&2; exit 1; }

STAGE="$(mktemp -d)"; trap 'rm -rf "$STAGE"' EXIT
APP="$STAGE/$NAME.app"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp "$BUILD/$EXE" "$APP/Contents/MacOS/$EXE"
cp -R "$BUILD/assets" "$APP/Contents/MacOS/assets"
mkdir -p "$APP/Contents/MacOS/mods"
cp -R "$BUILD/mods/packages" "$APP/Contents/MacOS/mods/packages"
# SDL_GetBasePath() inside a bundle is Contents/Resources: shaders and fonts
# are looked up there, and save states go to <base>/saves.
ln -s ../MacOS/assets "$APP/Contents/Resources/assets"
ln -s "$SUPPORT/saves" "$APP/Contents/Resources/saves"

cat > "$APP/Contents/MacOS/launch" <<'EOF'
#!/bin/sh
DIR="$(cd "$(dirname "$0")" && pwd)"
SUPPORT="$HOME/Library/Application Support/Mega Man 6 Crossover"
mkdir -p "$SUPPORT/saves"
if [ -n "$MM6_ROM_DIR" ]; then ROMS="$MM6_ROM_DIR"
elif [ -d "$SUPPORT/ROMs" ]; then ROMS="$SUPPORT/ROMs"
else ROMS="$HOME/mm-roms"; fi
ROM="$ROMS/Mega Man 6 (USA).nes"
# The crossover's own progress file goes to ./saves.
cd "$SUPPORT" || exit 1
export SDL_JOYSTICK_HIDAPI_STEAM=1
if [ ! -f "$ROM" ]; then
    osascript -e "display alert \"Mega Man 6 Crossover\" message \"Mega Man 6 (USA).nes was not found in $ROMS. Put your Mega Man 1-6 (USA) ROMs there (or in $SUPPORT/ROMs).\"" >/dev/null 2>&1
    exit 1
fi
exec "$DIR/MegaMan6Recomp" "$ROM" --mm-rom-dir "$ROMS" --config "$SUPPORT/config.ini" "$@" \
    >>"$SUPPORT/last-run.log" 2>&1
EOF
chmod +x "$APP/Contents/MacOS/launch"

cat > "$APP/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>CFBundleName</key><string>$NAME</string>
  <key>CFBundleDisplayName</key><string>$NAME</string>
  <key>CFBundleIdentifier</key><string>local.megamanrecomp.mm6crossover</string>
  <key>CFBundleExecutable</key><string>launch</string>
  <key>CFBundleIconFile</key><string>AppIcon</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleVersion</key><string>$(date +%Y%m%d.%H%M)</string>
  <key>CFBundleShortVersionString</key><string>0.1</string>
  <key>LSMinimumSystemVersion</key><string>11.0</string>
  <key>LSApplicationCategoryType</key><string>public.app-category.action-games</string>
  <key>NSHighResolutionCapable</key><true/>
</dict></plist>
EOF

# Icon: the box art padded to a square, at every iconset size.
ICONSET="$STAGE/AppIcon.iconset"; mkdir -p "$ICONSET"
sips -s format png "$ROOT/boxart.tga" --out "$STAGE/box.png" >/dev/null
side=$(sips -g pixelHeight "$STAGE/box.png" | awk '/pixelHeight/{print $2}')
sips -p "$side" "$side" --padColor 000000 "$STAGE/box.png" --out "$STAGE/square.png" >/dev/null
for s in 16 32 128 256 512; do
    sips -z $s $s "$STAGE/square.png" --out "$ICONSET/icon_${s}x${s}.png" >/dev/null
    sips -z $((s*2)) $((s*2)) "$STAGE/square.png" --out "$ICONSET/icon_${s}x${s}@2x.png" >/dev/null
done
iconutil -c icns "$ICONSET" -o "$APP/Contents/Resources/AppIcon.icns"

# First run: start from the build folder's settings.
mkdir -p "$SUPPORT/saves"
[ -f "$SUPPORT/config.ini" ] || { [ -f "$BUILD/config.ini" ] && cp "$BUILD/config.ini" "$SUPPORT/config.ini"; } || true

mkdir -p "$DEST"
TARGET="$DEST/$NAME.app"
if [ -f "$TARGET/Contents/MacOS/mods/state.toml" ]; then
    cp "$TARGET/Contents/MacOS/mods/state.toml" "$APP/Contents/MacOS/mods/state.toml"
elif [ -f "$BUILD/mods/state.toml" ]; then
    cp "$BUILD/mods/state.toml" "$APP/Contents/MacOS/mods/state.toml"
fi
codesign --force --sign - "$APP/Contents/MacOS/$EXE" 2>/dev/null || true
rm -rf "$TARGET"
mv "$APP" "$TARGET"
touch "$TARGET"   # refresh Finder/Launchpad's icon cache
echo "BUILT: $TARGET"
echo "DATA:  $SUPPORT"
