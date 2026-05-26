#!/bin/sh
set -eu

DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
cd "$DIR"

PORT="${PORT:-8080}"
URL="http://127.0.0.1:${PORT}"
DISPLAY_NUM="${DISPLAY:-:0}"
GUI_USER="${GUI_USER:-sunrise}"
BUS_ARG=""

if [ -n "${U2P_I2C_BUS:-}" ]; then
  BUS_ARG="--bus ${U2P_I2C_BUS}"
fi

MANUAL_ARGS=""
[ -n "${U2P_E1_BUS:-}" ] && MANUAL_ARGS="$MANUAL_ARGS --e1-bus ${U2P_E1_BUS}"
[ -n "${U2P_E1_ADDR:-}" ] && MANUAL_ARGS="$MANUAL_ARGS --e1-addr ${U2P_E1_ADDR}"
[ -n "${U2P_E2_BUS:-}" ] && MANUAL_ARGS="$MANUAL_ARGS --e2-bus ${U2P_E2_BUS}"
[ -n "${U2P_E2_ADDR:-}" ] && MANUAL_ARGS="$MANUAL_ARGS --e2-addr ${U2P_E2_ADDR}"
[ -n "${U2P_E3_BUS:-}" ] && MANUAL_ARGS="$MANUAL_ARGS --e3-bus ${U2P_E3_BUS}"
[ -n "${U2P_E3_ADDR:-}" ] && MANUAL_ARGS="$MANUAL_ARGS --e3-addr ${U2P_E3_ADDR}"

python3 app.py --host 0.0.0.0 --port "$PORT" $BUS_ARG $MANUAL_ARGS &
APP_PID=$!
trap 'kill $APP_PID 2>/dev/null || true' INT TERM EXIT
sleep 2

launch_browser() {
  if command -v runuser >/dev/null 2>&1 && id "$GUI_USER" >/dev/null 2>&1; then
    runuser -u "$GUI_USER" -- env DISPLAY="$DISPLAY_NUM" "$@"
  else
    env DISPLAY="$DISPLAY_NUM" "$@"
  fi
}

if command -v chromium-browser >/dev/null 2>&1; then
  launch_browser chromium-browser --noerrdialogs --disable-infobars --kiosk "$URL"
elif command -v chromium >/dev/null 2>&1; then
  launch_browser chromium --noerrdialogs --disable-infobars --kiosk "$URL"
elif command -v google-chrome >/dev/null 2>&1; then
  launch_browser google-chrome --noerrdialogs --disable-infobars --kiosk "$URL"
elif command -v firefox >/dev/null 2>&1; then
  launch_browser firefox --kiosk "$URL"
elif command -v xdg-open >/dev/null 2>&1; then
  launch_browser xdg-open "$URL"
else
  echo "No local browser found. Open this URL manually on the U2P screen: $URL"
  wait $APP_PID
fi
