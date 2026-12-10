#!/bin/sh
# Build one of Emuwave's own fm1-dock modules (instruments/<name>) into instruments/<name>/<name>.dock.
# Needs JieLi's toolchain (vendor/fm1-dock/tools/get_toolchain.sh) and, on a Mac, Docker running.
#   tools/build_instrument.sh robotique
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
NAME="${1:?usage: tools/build_instrument.sh NAME}"
DOCK="$ROOT/vendor/fm1-dock"
export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}"
# the toolchain runs in a container that sees fm1-dock's tree only: build from a copy inside it
rm -rf "$DOCK/modules/$NAME"
cp -R "$ROOT/instruments/$NAME" "$DOCK/modules/$NAME"
rm -f "$DOCK/modules/$NAME/"*.dock
cd "$DOCK"
python3 tools/hbmod.py "modules/$NAME"
cp "build/modules/$NAME.dock" "$ROOT/instruments/$NAME/$NAME.dock"
echo "-> instruments/$NAME/$NAME.dock"
