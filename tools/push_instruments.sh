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
  PLAY="https://santein.github.io/emuwave/?play=$NAME"     # opens the web app on this instrument
  # every repository opens on a way to play it at once: the README's banner under the title
  grep -q "Try it now in Emuwave]($PLAY)" "$DIR/README.md" || {
    echo "$DIR/README.md: under the title it needs  **▶ [Try it now in Emuwave]($PLAY)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/$REPO/releases/latest)**" >&2; exit 1; }
  # and a clip of it playing under that banner (at most 15 s, landscape): GitHub plays a video in a README only from
  # an upload of its own, so the clip goes in as a github.com/user-attachments/assets/... link on a line by itself
  # (upload it by dropping it in any issue or comment box on github.com, then copy the link without posting)
  grep -q '^https://github.com/user-attachments/assets/[0-9a-f-]*$' "$DIR/README.md" || {
    echo "$DIR/README.md: under the banner it needs its clip: a github.com/user-attachments/assets/... video link on a line by itself" >&2; exit 1; }
  if ! gh repo view "$REPO" >/dev/null 2>&1; then
    # "KILT: the Highland bagpipes for the FM-1 (an fm1-dock module), made for Emuwave." (the README's first line)
    DESC="$(python3 - "$DIR" <<'PY'
import json, re, sys
from pathlib import Path
d = Path(sys.argv[1])
t = json.loads((d / "instrument.json").read_text())["title"].upper()
s = next(p for p in (d / "README.md").read_text().split("\n\n")[1:] if not p.startswith(("**", "https://", "<img"))).split("\n")[0]
s = re.sub(r"\[Emuwave\]\([^)]*\)", "Emuwave", s).split("made for Emuwave")[0] + "made for Emuwave."
print(f"{t}: {s[0].lower()}{s[1:]}")
PY
)"
    gh repo create "$REPO" --public --description "$DESC" --homepage "$PLAY"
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
Try it now without an FM-1 in [Emuwave]($PLAY)."
    fi
  fi
  echo "-> https://github.com/$REPO"
done
