#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
here=$(cd "$(dirname "$0")" && pwd)
dock=$(cd "${1:-$here/../fm1-dock}" && pwd)
cd "$dock"
test -f tools/hbmod.py || { echo "Expected an fm1-dock checkout" >&2; exit 1; }
export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}"
stage=$(mktemp -d modules/domenica-XXXXXX)
trap 'rm -rf "$stage"' EXIT
mkdir "$stage/domenica"
cp "$here"/*.c "$here"/*.h "$here/module.cfg" "$stage/domenica/"
python3 tools/hbmod.py "$stage/domenica"
cp build/modules/domenica.dock "$here/"
