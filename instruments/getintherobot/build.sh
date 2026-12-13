#!/bin/sh
# Build getintherobot.dock, an fm1-dock module, with fm1-dock's own tools.
#   ./build.sh [FM1_DOCK]      FM1_DOCK: an fm1-dock checkout (default ../fm1-dock)
# Needs JieLi's toolchain (fm1-dock's tools/get_toolchain.sh, to ~/.jieli/toolchain) and, on a Mac, Docker running.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
DOCK="$(cd "${1:-$HERE/../fm1-dock}" && pwd)"
export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}"
# the toolchain runs in a container that sees fm1-dock's tree only: build from a copy of the sources inside it
rm -rf "$DOCK/modules/getintherobot"
mkdir -p "$DOCK/modules/getintherobot"
for f in "$HERE"/*.c "$HERE"/*.h "$HERE/module.cfg"; do [ -e "$f" ] && cp "$f" "$DOCK/modules/getintherobot/"; done
cd "$DOCK"
python3 tools/hbmod.py "modules/getintherobot"
cp "build/modules/getintherobot.dock" "$HERE/getintherobot.dock"
rm -rf "$DOCK/modules/getintherobot"                # leave fm1-dock's tree as it was
echo "-> getintherobot.dock"
