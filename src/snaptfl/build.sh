#!/usr/bin/env bash
# Builds device/files/libsnap_aidl-snaptfl.so (arm64, bionic) with the Android NDK: My FanCam's stand-in for the SNAP
# client, installed by the fancam tweak as Video Editor's libsnap_aidl.snap.samsung.so (see snaptfl.c).
#   NDK=~/Library/Android/sdk/ndk/<ver> src/snaptfl/build.sh
set -euo pipefail
D=$(cd "$(dirname "$0")" && pwd)
NDK=${NDK:-$( (ls -d "$HOME"/Library/Android/sdk/ndk/* "$HOME"/Android/Sdk/ndk/* 2>/dev/null || true) | sort -V | tail -n 1)}
CC=$(ls "$NDK"/toolchains/llvm/prebuilt/*/bin/aarch64-linux-android33-clang | head -n 1)
OUT=$D/../../device/files/libsnap_aidl-snaptfl.so
"$CC" -O2 -shared -fPIC -s -Wall -Wextra -Wno-unused-parameter -Wl,-soname,libsnap_aidl.snap.samsung.so \
  -o "$OUT" "$D/snaptfl.c" -llog -ldl -lm
# .comment names the compiler build, which differs between the NDK's Linux and macOS hosts; dropping it
# makes the binary the same on both (tools/ci-build.sh compares the committed copy with a CI build)
"$(dirname "$CC")/llvm-objcopy" --remove-section=.comment "$OUT"
echo "Built device/files/libsnap_aidl-snaptfl.so"
