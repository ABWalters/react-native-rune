#!/usr/bin/env bash
# Usage: scripts/addons.sh <App.tsx>
# Prints the drawing library for that app: the one scripts/build.sh made, or, where the app has
# add-ons, one built with them.
set -euo pipefail
source "$(dirname "$0")/env.sh"
app=$(absolute "$(dirname "$(realpath "${1:?usage: addons.sh <App.tsx>}")")")
crate=$build/addons/$(basename "$app")
rm -rf "$crate"
node "$root/scripts/addons.js" "$app" "$crate"
if [ ! -d "$crate" ]; then
  echo "$build/rune/release/${libprefix}rn_rune.$dylib"
  exit
fi
mkdir -p "$build/tmp"
# From the root, for the Rust version pinned there.
(cd "$root" && TMPDIR=$build/tmp CARGO_TARGET_DIR=$build/rune \
  cargo build --release --manifest-path "$crate/Cargo.toml" >&2)
echo "$build/rune/release/${libprefix}rn_rune_app.$dylib"
