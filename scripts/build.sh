#!/usr/bin/env bash
# Usage: scripts/build.sh
# Builds the host, the Rune drawing library and the null library into $RNRUNE_BUILD (./build).
set -euo pipefail
source "$(dirname "$0")/env.sh"
mkdir -p "$build/tmp" "$build/fonts"
export TMPDIR=$build/tmp

[ -d "$root/node_modules" ] || (cd "$root" && npm ci --no-audit --no-fund)

generator=()
if [ ! -f "$build/native/CMakeCache.txt" ] && command -v ninja >/dev/null; then
  generator=(-G Ninja)
fi
cmake -S "$root" -B "$build/native" "${generator[@]}" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
cmake --build "$build/native" -j "${JOBS:-$(nproc 2>/dev/null || getconf _NPROCESSORS_ONLN)}" ${KEEP_GOING:+-- -k 0}

CARGO_TARGET_DIR=$build/rune cargo build --release --locked --manifest-path "$root/rune/Cargo.toml"

# The fonts the Rune library loads: the families Inter and JetBrains Mono.
cp "$root"/node_modules/@expo-google-fonts/inter/{400Regular,500Medium,600SemiBold,700Bold}/*.ttf \
  "$root"/node_modules/@expo-google-fonts/jetbrains-mono/{400Regular,500Medium}/*.ttf \
  "$build/fonts/"
