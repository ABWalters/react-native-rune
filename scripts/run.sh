#!/usr/bin/env bash
# Usage: scripts/run.sh <bundle.hbc> [--size WxH] [--title T]
# For an app with add-ons, set RNRUNE_LIBRARY to what scripts/addons.sh prints.
set -euo pipefail
source "$(dirname "$0")/env.sh"
bundle=${1:?usage: run.sh <bundle.hbc> [--size WxH] [--title T]}
shift
library=${RNRUNE_LIBRARY:-$build/rune/release/${libprefix}rn_rune.$dylib}
RNRUNE_FONTS=$build/fonts exec "$build/native/rnhost" "$library" \
  "$bundle" "$@"
