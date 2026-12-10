#!/bin/bash
# Emuwave: serves the app on this computer and opens it (Chrome or Edge: they have Web MIDI for the MPK Mini).
cd "$(dirname "$0")/app" || exit 1
PORT=8765
python3 -m http.server $PORT --bind 127.0.0.1 >/dev/null 2>&1 &
SERVER=$!
trap 'kill $SERVER 2>/dev/null' EXIT
sleep 1
URL="http://localhost:$PORT/"
if [ -d "/Applications/Google Chrome.app" ]; then open -a "Google Chrome" "$URL"
elif [ -d "/Applications/Microsoft Edge.app" ]; then open -a "Microsoft Edge" "$URL"
else open "$URL"; echo "Tip: use Chrome or Edge for MIDI (Safari has no Web MIDI)."; fi
echo "Emuwave is running at $URL  (close this window to stop it)"
wait $SERVER
