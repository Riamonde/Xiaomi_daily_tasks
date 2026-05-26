#!/bin/sh
set -eu

DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
cd "$DIR"

PORT="${PORT:-8092}"
URL="http://127.0.0.1:${PORT}/"
DISPLAY_NUM="${DISPLAY:-:0}"
GUI_USER="${GUI_USER:-sunrise}"

python3 app.py --host 0.0.0.0 --port "$PORT" &
APP_PID=$!
trap 'kill $APP_PID 2>/dev/null || true' INT TERM EXIT
sleep 1

launch_browser() {
  if command -v runuser >/dev/null 2>&1 && id "$GUI_USER" >/dev/null 2>&1; then
    runuser -u "$GUI_USER" -- env DISPLAY="$DISPLAY_NUM" "$@"
  else
    env DISPLAY="$DISPLAY_NUM" "$@"
  fi
}

if command -v chromium-browser >/dev/null 2>&1; then
  launch_browser chromium-browser --noerrdialogs --disable-infobars --autoplay-policy=no-user-gesture-required --kiosk "$URL"
elif command -v chromium >/dev/null 2>&1; then
  launch_browser chromium --noerrdialogs --disable-infobars --autoplay-policy=no-user-gesture-required --kiosk "$URL"
elif command -v google-chrome >/dev/null 2>&1; then
  launch_browser google-chrome --noerrdialogs --disable-infobars --autoplay-policy=no-user-gesture-required --kiosk "$URL"
elif command -v firefox >/dev/null 2>&1; then
  launch_browser firefox --kiosk "$URL"
else
  echo "No local browser found. Open this URL manually on the U2P screen: $URL"
  wait "$APP_PID"
fi
