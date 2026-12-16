#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
here=$(cd "$(dirname "$0")" && pwd)
dock=$(cd "${1:-$here/../fm1-dock}" && pwd)
cd "$dock"
test -f tools/hbmod.py || { echo "Expected an fm1-dock checkout" >&2; exit 1; }
export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}"
stage=$(mktemp -d modules/voltsquad-XXXXXX)
trap 'rm -rf "$stage"' EXIT
mkdir "$stage/voltsquad"
cp "$here"/*.c "$here"/*.h "$here/module.cfg" "$stage/voltsquad/"
python3 tools/hbmod.py "$stage/voltsquad"
cp build/modules/voltsquad.dock "$here/"
