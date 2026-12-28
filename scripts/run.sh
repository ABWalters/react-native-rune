#!/usr/bin/env bash
# Usage: scripts/run.sh <bundle.hbc> [--size WxH] [--title T]
set -euo pipefail
source "$(dirname "$0")/env.sh"
bundle=${1:?usage: run.sh <bundle.hbc> [--size WxH] [--title T]}
shift
RNRUNE_FONTS=$build/fonts exec "$build/native/rnhost" "$build/rune/release/${libprefix}rn_rune.$dylib" \
  "$bundle" "$@"
