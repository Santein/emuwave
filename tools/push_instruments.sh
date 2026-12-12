#!/bin/sh
# Publish Emuwave's own instruments to their own repositories, github.com/Santein/fm1-<name>, as the other fm1-dock
# authors have theirs (fm1-monk, fm1-gator...). instruments/<name>/ is the repository: git subtree splits its history
# out of Emuwave's and pushes it to the repository's main. The same commits split the same way every time, so a push
# after a change here is a fast-forward there.
#   tools/push_instruments.sh                 every instrument
#   tools/push_instruments.sh kilt nastro     only these
#   RELEASE=1 tools/push_instruments.sh kilt  also a release v<version> (instrument.json) with <name>.dock, if there
#                                             is none yet for that version: bump "version" (and module.cfg) first
# Commit first: only what is committed is pushed. Needs gh, signed in as Santein.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
OWNER=Santein
[ $# -gt 0 ] || set -- $(ls instruments)
for NAME in "$@"; do
  DIR="instruments/$NAME"
  REPO="$OWNER/fm1-$NAME"
  [ -f "$DIR/module.cfg" ] || { echo "$DIR: not an instrument" >&2; exit 1; }
  if ! gh repo view "$REPO" >/dev/null 2>&1; then
    # "KILT: the Highland bagpipes for the FM-1 (an fm1-dock module), made for Emuwave." (the README's first line)
    DESC="$(python3 - "$DIR" <<'PY'
import json, re, sys
from pathlib import Path
d = Path(sys.argv[1])
t = json.loads((d / "instrument.json").read_text())["title"].upper()
s = (d / "README.md").read_text().split("\n")[2]
s = re.sub(r"\[Emuwave\]\([^)]*\)", "Emuwave", s).split("made for Emuwave")[0] + "made for Emuwave."
print(f"{t}: {s[0].lower()}{s[1:]}")
PY
)"
    gh repo create "$REPO" --public --description "$DESC" --homepage "https://santein.github.io/emuwave/"
    gh repo edit "$REPO" --add-topic fm1 --add-topic m-vave --add-topic fm1-dock --add-topic synthesizer \
      --add-topic emuwave >/dev/null
  fi
  SPLIT="$(git subtree split --prefix="$DIR" 2>/dev/null)"
  git push "https://github.com/$REPO.git" "$SPLIT:refs/heads/main"
  if [ -n "$RELEASE" ]; then
    VER="$(python3 -c "import json,sys;print(json.load(open(sys.argv[1]))['version'])" "$DIR/instrument.json")"
    if gh release view "v$VER" -R "$REPO" >/dev/null 2>&1; then
      echo "$REPO: v$VER is out already"
    else
      TITLE="$(python3 -c "import json,sys;print(json.load(open(sys.argv[1]))['title'])" "$DIR/instrument.json")"
      gh release create "v$VER" "$DIR/$NAME.dock" -R "$REPO" --target "$SPLIT" --title "$TITLE $VER" --notes \
"$TITLE for the M-VAVE FM-1, an fm1-dock module (fm1-dock 1.1 or later).

Drop \`$NAME.dock\` on the console's **Deploy a module** on [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), or \`python3 tools/dock.py deploy $NAME.dock\` from an fm1-dock checkout. Then hold HOME and pick $TITLE.

Built from this tag with \`./build.sh\`. Played in the emulator only so far: reports from a real FM-1 are welcome.
Try it without an FM-1 in [Emuwave](https://santein.github.io/emuwave/)."
    fi
  fi
  echo "-> https://github.com/$REPO"
done
