#!/usr/bin/env bash
# Builds the module's native binaries from in-tree source with the Android NDK, as CI does (Linux or macOS).
#   NDK=<ndk dir> tools/ci-native.sh [<base commit>]   build them all and compare with the committed copies
#   tools/ci-native.sh --list                           print the files it builds
# With NDK 28.2.13676358 a build is byte-identical on Linux and macOS (the build scripts drop .comment). A committed copy that differs
# from its source build is an error when it changed since <base commit> (a binary that doesn't match its
# source), and a warning otherwise (the copy is stale; release zips are built from the CI build anyway).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd); cd "$ROOT"
# src/<dir>/build.sh : the file it writes
TARGETS="hidemnt:device/files/hidemnt omcdec:device/files/omcdec efstool:device/files/efstool c2pashim:device/files/libC2paDps-shim.so"
if [ "${1:-}" = --list ]; then for t in $TARGETS; do echo "${t#*:}"; done; exit 0; fi
BASE=${1:-}
[ -n "${NDK:-}" ] && [ -d "$NDK" ] || { echo "::error::NDK must name an Android NDK directory"; exit 1; }
fail=0
for t in $TARGETS; do
  src=${t%%:*}; out=${t#*:}
  bash "src/$src/build.sh"
  if git diff --quiet -- "$out"; then echo "$out: matches the committed copy"; continue; fi
  if [ -n "$BASE" ] && ! git diff --quiet "$BASE...HEAD" -- "$out"; then
    echo "::error file=$out::$out is changed here but doesn't match what src/$src/build.sh builds with NDK ${NDK##*/}"; fail=1
  else
    echo "::warning file=$out::$out is stale against src/$src (release zips use the CI build)"
  fi
done
exit $fail
