#!/bin/sh
# Build one of Emuwave's own fm1-dock modules (instruments/<name>) into instruments/<name>/<name>.dock, with the
# module's own build.sh (each instrument is also its own repository, github.com/Santein/fm1-<name>).
# Needs JieLi's toolchain (vendor/fm1-dock/tools/get_toolchain.sh) and, on a Mac, Docker running.
#   tools/build_instrument.sh robotique
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
NAME="${1:?usage: tools/build_instrument.sh NAME}"
exec "$ROOT/instruments/$NAME/build.sh" "$ROOT/vendor/fm1-dock"
