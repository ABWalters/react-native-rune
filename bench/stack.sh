#!/usr/bin/env bash
# Usage: NATIVE_EVAL=<checkout> bench/stack.sh <build|exec> <ignored> <list|diff|busy>
# The stress screens of https://github.com/ABWalters/native-eval on this project, in the shape its
# harness/stress/stack.sh has. `build` needs scripts/build.sh to have run.
set -euo pipefail
source "$(dirname "$0")/../scripts/env.sh"
verb=${1:?build or exec} scenario=${3:?list, diff or busy}
name=stress-$scenario
if [[ $verb == exec ]]; then
  exec "$root/scripts/run.sh" "$build/bundles/$name.hbc"
fi
[[ $verb == build ]] || { echo "unknown verb: $verb" >&2; exit 2; }
eval=${NATIVE_EVAL:?set NATIVE_EVAL to a checkout of native-eval}
app=$build/bench/$name
rm -rf "$app"
mkdir -p "$app/node_modules/expo-font" "$app/node_modules/@expo-google-fonts/jetbrains-mono"
cp "$eval"/apps/stress/react/{App,LongList,List,Diff,Busy}.tsx "$app/"
# Where the harness reads the rows from, too.
data=${NATIVE_EVAL_CACHE:-$HOME/.cache/native-eval}/stress-data
python3 -I "$eval/harness/stress/gen.py" "$data"
cp "$data/$scenario.json" "$app/data.json"
cat >"$app/generated.ts" <<EOT
import json from './data.json';
export const scenario: string = '$scenario';
export const data: unknown = json;
EOT
# Stand-ins for the two Expo packages the screens import. The drawing library picks the font.
echo "export const useFonts = () => [true];" >"$app/node_modules/expo-font/index.js"
echo "export const JetBrainsMono_400Regular = 0;" \
  >"$app/node_modules/@expo-google-fonts/jetbrains-mono/400Regular.js"
"$root/scripts/bundle.sh" "$app/App.tsx" "$build/bundles/$name.hbc"
