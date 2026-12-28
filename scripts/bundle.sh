#!/usr/bin/env bash
# Usage: scripts/bundle.sh <App.tsx> [out.hbc]
# Bundles the component that App.tsx exports by default as React Native's iOS JavaScript and
# compiles it to Hermes bytecode. The default output is $RNRUNE_BUILD/bundles/<folder>.hbc; files
# the app `require`s go to assets/ beside it, and go with it.
set -euo pipefail
source "$(dirname "$0")/env.sh"
source "$root/scripts/stage.sh"
stage_app "${1:?usage: bundle.sh <App.tsx> [out.hbc]}"
out=${2:-$build/bundles/$name.hbc}
mkdir -p "$(dirname "$out")"
out=$(absolute "$(dirname "$out")")/$(basename "$out")

(cd "$stage" && RNRUNE_ROOT=$root RNRUNE_APP_DIR=$app node "$root/node_modules/react-native/cli.js" \
  bundle --platform ios --dev false --minify true --entry-file index.js \
  --bundle-output "$stage/bundle.js" --assets-dest "$(dirname "$out")" --reset-cache)
"$build/native/hermes/bin/hermesc" -emit-binary -O -w -out "$out" "$stage/bundle.js"
echo "wrote $out"
