#!/usr/bin/env bash
# Builds device/files/libsnap_tfl.so (arm64, Android 34) with the Android NDK.
# The SNAP-session -> TFLite bridge used by the `fancam` tweak. It dlopens the
# phone's own libtensorflowlite_c.camera.samsung.so and runs the S23's Photo
# Editor HumanDetector.tflite, so no TFLite or model binary is shipped here.
#   NDK=~/Android/Sdk/ndk/<ver> src/snaptfl/build.sh
set -euo pipefail
D=$(cd "$(dirname "$0")" && pwd)
NDK=${NDK:-$( (ls -d "$HOME"/Library/Android/sdk/ndk/* "$HOME"/Android/Sdk/ndk/* 2>/dev/null || true) | sort -V | tail -n 1)}
CC=$(ls "$NDK"/toolchains/llvm/prebuilt/*/bin/aarch64-linux-android34-clang | head -n 1)
cd "$D"   # the Windows-hosted NDK clang can't resolve /mnt/<drive> style paths
"$CC" -O2 -fPIC -shared -s -Wall -Wextra -o ../../device/files/libsnap_tfl.so libsnap_tfl.c -static-libstdc++ -ldl -lm -llog
# .comment names the compiler build, which differs between the NDK's Linux and macOS hosts;
# dropping it makes the CI build byte-identical to a local one (tools/ci-build.sh).
OBJCOPY=$(ls "$(dirname "$CC")"/llvm-objcopy* | head -n 1)
"$OBJCOPY" --remove-section=.comment ../../device/files/libsnap_tfl.so
echo "Built device/files/libsnap_tfl.so"
