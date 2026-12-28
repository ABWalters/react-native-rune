#!/usr/bin/env bash
# Usage: scripts/dev.sh <App.tsx> [--size WxH] [--title T]
# Runs the component that App.tsx exports by default from a Metro server, so that saved changes
# show in the running app. Metro listens on this machine only, on $RNRUNE_METRO_PORT or 8081.
set -euo pipefail
source "$(dirname "$0")/env.sh"
source "$root/scripts/stage.sh"
stage_app "${1:?usage: dev.sh <App.tsx> [--size WxH] [--title T]}"
library=$(bash "$root/scripts/addons.sh" "$1")
shift
port=${RNRUNE_METRO_PORT:-8081}
server=http://localhost:$port/status

if curl -sf "$server" >/dev/null; then
  echo "port $port already has a server; set RNRUNE_METRO_PORT to another" >&2
  exit 1
fi
# Metro stops watching files where CI is set.
(cd "$stage" && unset CI && RNRUNE_ROOT=$root RNRUNE_APP_DIR=$app exec node "$root/node_modules/react-native/cli.js" \
  start --host localhost --port "$port" --no-interactive) &
metro=$!
app_pid=
trap 'kill $metro $app_pid 2>/dev/null || true' EXIT
trap 'exit 130' INT TERM
until curl -sf "$server" >/dev/null; do
  kill -0 $metro 2>/dev/null || exit 1
  sleep 0.2
done

RNRUNE_FONTS=$build/fonts "$build/native/rnhost" "$library" \
  index --metro "localhost:$port" "$@" &
app_pid=$!
wait $app_pid
