#!/usr/bin/env bash
# Usage: scripts/bundle.sh <App.tsx> [out.hbc]
# Bundles the component that App.tsx exports by default as React Native's iOS JavaScript and
# compiles it to Hermes bytecode. The default output is $RNRUNE_BUILD/bundles/<folder>.hbc.
set -euo pipefail
source "$(dirname "$0")/env.sh"
entry=$(realpath "${1:?usage: bundle.sh <App.tsx> [out.hbc]}")
app=$(absolute "$(dirname "$entry")")
entry=$app/$(basename "$entry")
name=$(basename "$app")
out=${2:-$build/bundles/$name.hbc}
mkdir -p "$(dirname "$out")"
out=$(absolute "$(dirname "$out")")/$(basename "$out")
stage=$build/stage/$name
rm -rf "$stage"
mkdir -p "$stage" "$build/tmp"
export TMPDIR=$build/tmp

cp "$root/js/metro.config.js" "$stage/"
echo "module.exports = { presets: ['module:@react-native/babel-preset'] };" >"$stage/babel.config.js"
# React Native's CLI looks for these two in the project's package.json.
cp "$root/package.json" "$stage/package.json"
if [[ $dylib == dll ]]; then  # Git's ln copies; a junction needs no rights, as a link would.
  MSYS_NO_PATHCONV=1 cmd /c mklink /J "$(cygpath -w "$stage/node_modules")" \
    "$(cygpath -w "$root/node_modules")" >/dev/null
else
  ln -s "$root/node_modules" "$stage/node_modules"
fi
relative=$(node -p 'const p = require("path"); p.relative(process.argv[1], process.argv[2]).split(p.sep).join("/")' \
  "$stage" "$entry")
cat >"$stage/index.js" <<EOT
import { AppRegistry } from 'react-native';
import App from './$relative';

AppRegistry.registerComponent('main', () => App);
EOT

(cd "$stage" && RNRUNE_ROOT=$root RNRUNE_APP_DIR=$app node "$root/node_modules/react-native/cli.js" \
  bundle --platform ios --dev false --minify true --entry-file index.js \
  --bundle-output "$stage/bundle.js" --reset-cache)
"$build/native/hermes/bin/hermesc" -emit-binary -O -w -out "$out" "$stage/bundle.js"
echo "wrote $out"
